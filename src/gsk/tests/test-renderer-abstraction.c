/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Tests for the internal renderer/presentation abstraction:
 * - renderer result domain helpers;
 * - CPU backend adapter with the real paint/GSK rasterizer, target resize,
 *   partial damage, connection restart and a real headless widget snapshot;
 * - mock GPU backend: normal path, transient swapchain results, first fatal
 *   fallback with one recovery attempt, permanent CPU fallback after the
 *   second fatal failure with one warning, stale generation/epoch callbacks,
 *   compositor restart and buffer acquire/release ordering.
 */
#include "dtk-renderer.h"
#include "gsk-private.h"

#include <gdk/gdk.h>
#include <gdk/gdkheadless.h>
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>

/* Internal widget snapshot hook used by GtkWindow's own paint path. */
void dtk_widget_snapshot(GtkWidget *widget, GtkSnapshot *snapshot);

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

typedef struct {
	int warnings;
	int criticals;
	char last[512];
} LogCapture;

static LogCapture log_capture;

static void capture_log(const gchar *domain, GLogLevelFlags level, const gchar *message,
			gpointer user_data)
{
	(void)domain;
	LogCapture *capture = user_data;
	if (level & G_LOG_LEVEL_CRITICAL)
		capture->criticals++;
	if (level & G_LOG_LEVEL_WARNING)
		capture->warnings++;
	g_strlcpy(capture->last, message ? message : "", sizeof(capture->last));
}

static void capture_reset(void)
{
	log_capture.warnings = 0;
	log_capture.criticals = 0;
	log_capture.last[0] = '\0';
}

static guint32 pixel_at(const DtkPaintSurface *surface, int x, int y)
{
	return *(const guint32 *)(const void *)(surface->pixels +
					       (gsize)y * surface->stride + (gsize)x * 4);
}

static gboolean surfaces_equal(const DtkPaintSurface *a, const DtkPaintSurface *b)
{
	if (!a || !b || a->width != b->width || a->height != b->height ||
	    a->stride != b->stride)
		return FALSE;
	return memcmp(a->pixels, b->pixels, (gsize)a->stride * a->height) == 0;
}

static DtkPaintSurface *reference_render(GskRenderNode *root, int width, int height)
{
	DtkPaintSurface *surface = dtk_paint_surface_new(width, height, DTK_PAINT_ARGB8888);
	if (!surface)
		return NULL;
	dtk_paint_surface_clear(surface, 0);
	DtkRect rect = { 0, 0, width, height };
	DtkPaintCanvas canvas;
	dtk_canvas_init_with_clip(&canvas, surface, &rect);
	dtk_gsk_render_node_draw(root, &canvas);
	return surface;
}

static GskRenderNode *make_scene(float width, float height, gboolean with_blue)
{
	GdkRGBA red = { 0.9f, 0.1f, 0.2f, 1.0f };
	GdkRGBA blue = { 0.1f, 0.2f, 0.9f, 1.0f };
	GskRenderNode *background = gsk_color_node_new(&red,
		&GRAPHENE_RECT_INIT(0, 0, width, height));
	if (!with_blue)
		return background;
	GskRenderNode *accent = gsk_color_node_new(&blue, &GRAPHENE_RECT_INIT(10, 10, 8, 8));
	GskRenderNode *children[] = { background, accent };
	GskRenderNode *container = gsk_container_node_new(children, 2);
	gsk_render_node_unref(background);
	gsk_render_node_unref(accent);
	return container;
}

/* ------------------------------------------------------------------ */
/* CPU backend probe + adapter tests                                   */
/* ------------------------------------------------------------------ */

typedef struct {
	int present_calls;
	int lost_calls;
	int restored_calls;
	DtkPaintSurface *captured;
	gboolean last_full;
	int last_width;
	int last_height;
	int last_scale;
	int last_damage_rects;
	gboolean fail_present;
	gboolean fail_restore;
} CpuProbe;

static gboolean cpu_probe_present(gpointer user_data, DtkPaintSurface *target,
				  const DtkRegion *damage, gboolean full_frame,
				  GError **error)
{
	CpuProbe *probe = user_data;
	probe->present_calls++;
	probe->last_full = full_frame;
	probe->last_width = target->width;
	probe->last_height = target->height;
	probe->last_scale = 1;
	probe->last_damage_rects = damage ? (int)damage->n_rects : 0;
	if (probe->fail_present) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock CPU present failure");
		return FALSE;
	}
	if (probe->captured)
		dtk_paint_surface_free(probe->captured);
	probe->captured = dtk_paint_surface_new(target->width, target->height,
						DTK_PAINT_ARGB8888);
	DtkRect full = { 0, 0, target->width, target->height };
	dtk_paint_surface_copy(probe->captured, target, &full);
	return TRUE;
}

static void cpu_probe_lost(gpointer user_data)
{
	CpuProbe *probe = user_data;
	probe->lost_calls++;
}

static gboolean cpu_probe_restored(gpointer user_data, int width, int height,
				   int scale, GError **error)
{
	CpuProbe *probe = user_data;
	probe->restored_calls++;
	probe->last_width = width;
	probe->last_height = height;
	probe->last_scale = scale;
	if (probe->fail_restore) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock CPU connection restore failure");
		return FALSE;
	}
	return TRUE;
}

static DtkRendererCpuHooks cpu_probe_hooks(CpuProbe *probe)
{
	DtkRendererCpuHooks hooks = {
		.present = cpu_probe_present,
		.connection_lost = cpu_probe_lost,
		.connection_restored = cpu_probe_restored,
	};
	(void)probe;
	return hooks;
}

static void cpu_probe_clear_capture(CpuProbe *probe)
{
	if (probe->captured) {
		dtk_paint_surface_free(probe->captured);
		probe->captured = NULL;
	}
}

static void test_result_helpers(void)
{
	CHECK(g_strcmp0(dtk_renderer_result_to_string(DTK_RENDERER_RESULT_OK), "OK") == 0);
	CHECK(dtk_renderer_result_is_transient(DTK_RENDERER_RESULT_OUT_OF_DATE));
	CHECK(dtk_renderer_result_is_transient(DTK_RENDERER_RESULT_SUBOPTIMAL));
	CHECK(dtk_renderer_result_is_transient(DTK_RENDERER_RESULT_SURFACE_LOST));
	CHECK(!dtk_renderer_result_is_transient(DTK_RENDERER_RESULT_DEVICE_LOST));
	CHECK(!dtk_renderer_result_is_transient(DTK_RENDERER_RESULT_INIT_FAILED));
	CHECK(!dtk_renderer_result_is_transient(DTK_RENDERER_RESULT_PRESENT_FAILED));
	CHECK(dtk_renderer_result_is_fatal(DTK_RENDERER_RESULT_DEVICE_LOST));
	CHECK(dtk_renderer_result_is_fatal(DTK_RENDERER_RESULT_INIT_FAILED));
	CHECK(dtk_renderer_result_is_fatal(DTK_RENDERER_RESULT_PRESENT_FAILED));
	CHECK(!dtk_renderer_result_is_fatal(DTK_RENDERER_RESULT_OUT_OF_DATE));
	CHECK(!dtk_renderer_result_is_fatal(DTK_RENDERER_RESULT_OK));
	CHECK(g_strcmp0(dtk_renderer_state_to_string(DTK_RENDERER_STATE_GPU_ACTIVE),
			"GPU_ACTIVE") == 0);
	CHECK(g_strcmp0(dtk_renderer_backend_kind_to_string(
			DTK_RENDERER_BACKEND_KIND_CPU), "CPU") == 0);
}

static void test_cpu_adapter(void)
{
	CpuProbe probe = { 0 };
	DtkPaintSurface *reference = NULL;
	GskRenderNode *scene1 = make_scene(64, 48, FALSE);
	GskRenderNode *scene2 = make_scene(64, 48, TRUE);
	DtkRendererCpuHooks hooks = cpu_probe_hooks(&probe);
	DtkRendererBackend *cpu = dtk_renderer_cpu_backend_new(&hooks, &probe, NULL);
	DtkRendererSession *session = dtk_renderer_session_new(NULL, cpu, 64, 48, 1,
							       NULL, NULL);
	DtkRendererSurfaceInfo surface = { .display = (gpointer)0x1000,
					   .surface = (gpointer)0x2000, .serial = 7 };
	CHECK(session != NULL);
	CHECK(dtk_renderer_session_start(session, &surface, NULL));
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_CPU_FALLBACK);
	CHECK(dtk_renderer_session_get_active_kind(session) ==
	      DTK_RENDERER_BACKEND_KIND_CPU);
	CHECK(dtk_renderer_session_needs_full_redraw(session));

	CHECK(dtk_renderer_session_render(session, scene1, NULL, NULL));
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(session, &stats);
	CHECK(stats.frames_presented == 1 && stats.cpu_frames == 1 &&
	      stats.full_frames == 1 && stats.gpu_frames == 0);
	CHECK(probe.present_calls == 1 && probe.last_full);
	CHECK(probe.last_width == 64 && probe.last_height == 48);
	reference = reference_render(scene1, 64, 48);
	CHECK(surfaces_equal(probe.captured, reference));
	dtk_paint_surface_free(reference);
	reference = NULL;

	/* Partial damage keeps untouched pixels and matches a full render. */
	DtkRegion damage;
	dtk_region_init(&damage);
	dtk_region_add_xywh(&damage, 10, 10, 8, 8);
	CHECK(dtk_renderer_session_render(session, scene2, &damage, NULL));
	dtk_renderer_session_get_stats(session, &stats);
	CHECK(stats.frames_presented == 2 && stats.full_frames == 1);
	CHECK(probe.present_calls == 2 && !probe.last_full &&
	      probe.last_damage_rects == 1);
	reference = reference_render(scene2, 64, 48);
	CHECK(surfaces_equal(probe.captured, reference));
	dtk_paint_surface_free(reference);
	reference = NULL;
	CHECK(dtk_renderer_session_render(session, scene1, NULL, NULL));
	dtk_renderer_session_get_stats(session, &stats);
	CHECK(stats.frames_presented == 3 && stats.full_frames == 2);

	/* Resize reconfigures the CPU target and forces a full frame. */
	CHECK(dtk_renderer_session_configure(session, 40, 30, 1, NULL));
	CHECK(dtk_renderer_session_needs_full_redraw(session));
	CHECK(dtk_renderer_session_render(session, scene1, &damage, NULL));
	CHECK(probe.last_width == 40 && probe.last_height == 30 && probe.last_full);
	reference = reference_render(scene1, 40, 30);
	CHECK(surfaces_equal(probe.captured, reference));
	dtk_paint_surface_free(reference);
	reference = NULL;

	/* Connection resources are disposable; UI/render nodes are retained. */
	dtk_renderer_session_connection_lost(session);
	CHECK(probe.lost_calls == 1);
	CHECK(dtk_renderer_session_get_state(session) ==
	      DTK_RENDERER_STATE_DISCONNECTED);
	int presents_before = probe.present_calls;
	CHECK(dtk_renderer_session_render(session, scene2, NULL, NULL));
	CHECK(probe.present_calls == presents_before);
	CHECK(dtk_renderer_session_needs_full_redraw(session));
	/* Configure while disconnected applies when the connection returns. */
	CHECK(dtk_renderer_session_configure(session, 48, 32, 1, NULL));
	/* Restore failure keeps DISCONNECTED and is not a fatal GPU failure. */
	probe.fail_restore = TRUE;
	GError *error = NULL;
	CHECK(!dtk_renderer_session_connection_restored(session, &surface, &error));
	CHECK(error != NULL);
	g_clear_error(&error);
	CHECK(dtk_renderer_session_get_state(session) ==
	      DTK_RENDERER_STATE_DISCONNECTED);
	probe.fail_restore = FALSE;
	DtkRendererSurfaceInfo surface2 = { .display = (gpointer)0x1001,
					    .surface = (gpointer)0x2001, .serial = 8 };
	CHECK(dtk_renderer_session_connection_restored(session, &surface2, NULL));
	CHECK(probe.restored_calls == 2);
	CHECK(probe.last_width == 48 && probe.last_height == 32);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_CPU_FALLBACK);
	CHECK(dtk_renderer_session_render(session, scene2, &damage, NULL));
	CHECK(probe.last_full && probe.last_width == 48 && probe.last_height == 32);
	reference = reference_render(scene2, 48, 32);
	CHECK(surfaces_equal(probe.captured, reference));
	dtk_paint_surface_free(reference);
	reference = NULL;
	dtk_renderer_session_get_stats(session, &stats);
	CHECK(stats.connection_losses == 1 && stats.connection_restores == 1);
	CHECK(stats.fatal_failures == 0 && !stats.warning_logged);

	/* CPU presentation failure returns FALSE with an error, no crash. */
	probe.fail_present = TRUE;
	error = NULL;
	CHECK(!dtk_renderer_session_render(session, scene1, NULL, &error));
	CHECK(error != NULL);
	g_clear_error(&error);
	probe.fail_present = FALSE;

	dtk_renderer_session_free(session);
	dtk_region_free(&damage);
	cpu_probe_clear_capture(&probe);
	gsk_render_node_unref(scene1);
	gsk_render_node_unref(scene2);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
}

static void test_cpu_headless_widget_snapshot(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Renderer abstraction");
	gtk_window_set_default_size(GTK_WINDOW(window), 120, 80);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_append(GTK_BOX(box), gtk_label_new("Renderer"));
	gtk_box_append(GTK_BOX(box), gtk_button_new_with_label("Fallback"));
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *gdk_surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(gdk_surface != NULL);
	if (!gdk_surface) {
		gtk_window_destroy(GTK_WINDOW(window));
		return;
	}
	GdkDisplay *display = gdk_surface_get_display(gdk_surface);
	gdk_display_sync(display);
	int width = gdk_surface_get_width(gdk_surface);
	int height = gdk_surface_get_height(gdk_surface);
	CHECK(width > 0 && height > 0);

	GtkSnapshot *snapshot = gtk_snapshot_new();
	dtk_widget_snapshot(GTK_WIDGET(window), snapshot);
	GskRenderNode *root = gtk_snapshot_free_to_node(snapshot);
	CHECK(root != NULL);

	CpuProbe probe = { 0 };
	DtkRendererCpuHooks hooks = cpu_probe_hooks(&probe);
	DtkRendererBackend *cpu = dtk_renderer_cpu_backend_new(&hooks, &probe, NULL);
	DtkRendererSession *session = dtk_renderer_session_new(NULL, cpu, width, height,
							       1, NULL, NULL);
	DtkRendererSurfaceInfo info = { .display = display, .surface = gdk_surface,
					.serial = 1 };
	CHECK(dtk_renderer_session_start(session, &info, NULL));
	CHECK(dtk_renderer_session_render(session, root, NULL, NULL));
	CHECK(probe.last_full && probe.present_calls == 1);
	CHECK(probe.captured != NULL);
	if (probe.captured) {
		DtkPaintSurface *reference = reference_render(root, width, height);
		CHECK(surfaces_equal(probe.captured, reference));
		dtk_paint_surface_free(reference);
		/* Compare with the real headless front buffer produced by the
		 * existing GtkWindow -> GskRenderer -> headless present path. */
		const guint8 *pixels = NULL;
		int fw = 0, fh = 0, stride = 0;
		if (gdk_headless_surface_get_pixels(gdk_surface, &pixels, &fw, &fh, &stride) &&
		    fw == probe.captured->width && fh == probe.captured->height) {
			gboolean same = TRUE;
			for (int y = 0; y < fh && same; y++) {
				if (memcmp(pixels + (gsize)y * stride,
					   probe.captured->pixels +
					   (gsize)y * probe.captured->stride,
					   (gsize)fw * 4) != 0)
					same = FALSE;
			}
			CHECK(same);
		}
		gboolean non_zero = FALSE;
		for (int i = 0; i < width * height; i++)
			if (pixel_at(probe.captured, i % width, i / width) != 0) {
				non_zero = TRUE;
				break;
			}
		CHECK(non_zero);
	}
	dtk_renderer_session_free(session);
	cpu_probe_clear_capture(&probe);
	gsk_render_node_unref(root);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
}

/* ------------------------------------------------------------------ */
/* Mock GPU backend                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	int init_calls;
	int recover_calls;
	int deactivate_calls;
	int destroy_calls;
	int configure_calls;
	int device_lost_calls;
	int connection_lost_calls;
	int connection_restored_calls;
	int suspend_calls;
	int resume_calls;
	int begin_calls;
	int render_calls;
	int present_calls;
	int cancel_calls;
	int cancel_without_acquire;
	int acquired;
	int released;
	int outstanding;
	int max_outstanding;
	int order_errors;
	int retained_bytes;
	int device_bytes;
	int swapchain_bytes;
	gboolean reused_cache;
	DtkRendererResult init_result;
	DtkRendererResult recover_result;
	DtkRendererResult configure_result;
	DtkRendererResult begin_result;
	DtkRendererResult render_result;
	DtkRendererResult connection_restored_result;
	DtkRendererResult present_results[8];
	int n_present_results;
	int next_present_result;
	guint64 last_generation;
	guint64 last_epoch;
	guint64 last_surface_serial;
	gpointer last_display;
	gpointer last_surface;
	gboolean last_full_frame;
	int last_width;
	int last_height;
	int last_scale;
	DtkRegion last_damage;
} MockState;

typedef struct {
	DtkRendererBackend parent;
	MockState *state;
} MockBackend;

static void mock_push_present(MockState *state, DtkRendererResult result)
{
	if (state->n_present_results < (int)G_N_ELEMENTS(state->present_results))
		state->present_results[state->n_present_results++] = result;
}

static DtkRendererResult mock_next_present(MockState *state)
{
	if (state->next_present_result < state->n_present_results)
		return state->present_results[state->next_present_result++];
	return DTK_RENDERER_RESULT_OK;
}

static void mock_release_outstanding(MockState *state)
{
	if (state->outstanding > 0) {
		state->released += state->outstanding;
		state->outstanding = 0;
	}
}

static DtkRendererResult mock_init(DtkRendererBackend *backend, DtkRendererSession *session,
				   int width, int height, int scale,
				   const DtkRendererSurfaceInfo *surface, GError **error)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->init_calls++;
	if (s->retained_bytes == 0)
		s->retained_bytes = 1024;
	if (surface)
		s->last_surface_serial = surface->serial;
	if (s->init_result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU init failed (%s)",
			    dtk_renderer_result_to_string(s->init_result));
		return s->init_result;
	}
	s->device_bytes = 4096;
	s->swapchain_bytes = 512;
	s->last_width = width;
	s->last_height = height;
	s->last_scale = scale;
	return DTK_RENDERER_RESULT_OK;
}

static void mock_deactivate(DtkRendererBackend *backend, DtkRendererSession *session)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	mb->state->deactivate_calls++;
	mb->state->device_bytes = 0;
	mb->state->swapchain_bytes = 0;
	mock_release_outstanding(mb->state);
}

static void mock_destroy(DtkRendererBackend *backend)
{
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->destroy_calls++;
	s->device_bytes = 0;
	s->swapchain_bytes = 0;
	s->retained_bytes = 0;
	mock_release_outstanding(s);
	g_free(mb);
}

static DtkRendererResult mock_configure(DtkRendererBackend *backend,
					DtkRendererSession *session, int width,
					int height, int scale, GError **error)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->configure_calls++;
	if (s->configure_result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU configure failed (%s)",
			    dtk_renderer_result_to_string(s->configure_result));
		return s->configure_result;
	}
	s->last_width = width;
	s->last_height = height;
	s->last_scale = scale;
	s->swapchain_bytes = 512;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult mock_begin_frame(DtkRendererBackend *backend,
					  DtkRendererSession *session,
					  const DtkRendererFrame *frame, GError **error)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->begin_calls++;
	s->last_generation = frame->generation;
	s->last_epoch = frame->epoch;
	s->last_display = frame->display;
	s->last_surface = frame->surface;
	s->last_surface_serial = frame->surface_serial;
	s->last_full_frame = frame->full_frame;
	s->last_width = frame->width;
	s->last_height = frame->height;
	s->last_scale = frame->scale;
	dtk_region_clear(&s->last_damage);
	if (frame->damage) {
		for (guint i = 0; i < frame->damage->n_rects; i++)
			dtk_region_add(&s->last_damage, &frame->damage->rects[i]);
	}
	if (s->begin_result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU begin_frame failed (%s)",
			    dtk_renderer_result_to_string(s->begin_result));
		return s->begin_result;
	}
	s->acquired++;
	s->outstanding++;
	if (s->outstanding > s->max_outstanding)
		s->max_outstanding = s->outstanding;
	if (s->outstanding != 1)
		s->order_errors++;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult mock_render(DtkRendererBackend *backend,
				     DtkRendererSession *session,
				     GskRenderNode *root,
				     const DtkRendererFrame *frame, GError **error)
{
	(void)session;
	(void)root;
	(void)frame;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->render_calls++;
	if (s->outstanding != 1)
		s->order_errors++;
	if (s->render_result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU render failed (%s)",
			    dtk_renderer_result_to_string(s->render_result));
		return s->render_result;
	}
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult mock_present(DtkRendererBackend *backend,
				      DtkRendererSession *session,
				      const DtkRendererFrame *frame, GError **error)
{
	(void)session;
	(void)frame;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->present_calls++;
	if (s->outstanding != 1)
		s->order_errors++;
	DtkRendererResult result = mock_next_present(s);
	if (result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU present failed (%s)",
			    dtk_renderer_result_to_string(result));
		return result;
	}
	if (s->outstanding <= 0) {
		s->order_errors++;
	} else {
		s->outstanding--;
		s->released++;
	}
	return DTK_RENDERER_RESULT_OK;
}

static void mock_cancel_frame(DtkRendererBackend *backend, DtkRendererSession *session,
			      const DtkRendererFrame *frame)
{
	(void)session;
	(void)frame;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->cancel_calls++;
	if (s->outstanding > 0) {
		s->outstanding--;
		s->released++;
	} else {
		s->cancel_without_acquire++;
	}
}

static void mock_device_lost(DtkRendererBackend *backend, DtkRendererSession *session)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->device_lost_calls++;
	/* Device/swapchain resources are disposable; CPU-side caches remain. */
	s->device_bytes = 0;
	s->swapchain_bytes = 0;
	mock_release_outstanding(s);
}

static DtkRendererResult mock_recover(DtkRendererBackend *backend,
				      DtkRendererSession *session, int width, int height,
				      int scale, const DtkRendererSurfaceInfo *surface,
				      GError **error)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->recover_calls++;
	s->reused_cache = s->retained_bytes > 0;
	if (s->recover_result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU recover failed (%s)",
			    dtk_renderer_result_to_string(s->recover_result));
		return s->recover_result;
	}
	if (surface)
		s->last_surface_serial = surface->serial;
	s->device_bytes = 4096;
	s->swapchain_bytes = 512;
	s->last_width = width;
	s->last_height = height;
	s->last_scale = scale;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult mock_suspend(DtkRendererBackend *backend,
				      DtkRendererSession *session)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	mb->state->suspend_calls++;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult mock_resume(DtkRendererBackend *backend,
				     DtkRendererSession *session,
				     const DtkRendererSurfaceInfo *surface,
				     GError **error)
{
	(void)session;
	(void)surface;
	(void)error;
	MockBackend *mb = (MockBackend *)backend;
	mb->state->resume_calls++;
	return DTK_RENDERER_RESULT_OK;
}

static void mock_connection_lost(DtkRendererBackend *backend, DtkRendererSession *session)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->connection_lost_calls++;
	/* Only disposable swapchain/presentation state is released. */
	s->swapchain_bytes = 0;
	mock_release_outstanding(s);
}

static DtkRendererResult mock_connection_restored(DtkRendererBackend *backend,
						  DtkRendererSession *session,
						  const DtkRendererSurfaceInfo *surface,
						  GError **error)
{
	(void)session;
	MockBackend *mb = (MockBackend *)backend;
	MockState *s = mb->state;
	s->connection_restored_calls++;
	if (s->connection_restored_result != DTK_RENDERER_RESULT_OK) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "mock GPU connection restore failed (%s)",
			    dtk_renderer_result_to_string(s->connection_restored_result));
		return s->connection_restored_result;
	}
	if (surface)
		s->last_surface_serial = surface->serial;
	s->swapchain_bytes = 2048;
	return DTK_RENDERER_RESULT_OK;
}

static const DtkRendererBackendClass mock_gpu_class = {
	.name = "mock-vulkan",
	.kind = DTK_RENDERER_BACKEND_KIND_GPU,
	.init = mock_init,
	.deactivate = mock_deactivate,
	.destroy = mock_destroy,
	.configure = mock_configure,
	.begin_frame = mock_begin_frame,
	.render = mock_render,
	.present = mock_present,
	.cancel_frame = mock_cancel_frame,
	.device_lost = mock_device_lost,
	.recover = mock_recover,
	.suspend = mock_suspend,
	.resume = mock_resume,
	.connection_lost = mock_connection_lost,
	.connection_restored = mock_connection_restored,
};

static MockState *mock_state_new(void)
{
	MockState *state = g_new0(MockState, 1);
	state->init_result = DTK_RENDERER_RESULT_OK;
	state->recover_result = DTK_RENDERER_RESULT_OK;
	state->configure_result = DTK_RENDERER_RESULT_OK;
	state->begin_result = DTK_RENDERER_RESULT_OK;
	state->render_result = DTK_RENDERER_RESULT_OK;
	state->connection_restored_result = DTK_RENDERER_RESULT_OK;
	dtk_region_init(&state->last_damage);
	return state;
}

static void mock_state_free(MockState *state)
{
	dtk_region_free(&state->last_damage);
	g_free(state);
}

static DtkRendererBackend *mock_backend_new(MockState *state)
{
	MockBackend *mb = g_new0(MockBackend, 1);
	mb->parent.klass = &mock_gpu_class;
	mb->parent.user_data = state;
	mb->state = state;
	return &mb->parent;
}

static void count_redraw(gpointer user_data)
{
	int *count = user_data;
	(*count)++;
}

typedef struct {
	DtkRendererSession *session;
	MockState *mock;
	CpuProbe probe;
	GskRenderNode *scene1;
	GskRenderNode *scene2;
	int redraws;
	DtkRendererSurfaceInfo surface;
} GpuFixture;

static gboolean gpu_fixture_init(GpuFixture *f, int width, int height)
{
	memset(f, 0, sizeof(*f));
	f->mock = mock_state_new();
	f->scene1 = make_scene(width, height, FALSE);
	f->scene2 = make_scene(width, height, TRUE);
	f->surface = (DtkRendererSurfaceInfo){
		.display = (gpointer)0x1000,
		.surface = (gpointer)0x2000,
		.serial = 1,
	};
	DtkRendererCpuHooks hooks = cpu_probe_hooks(&f->probe);
	DtkRendererBackend *gpu = mock_backend_new(f->mock);
	DtkRendererBackend *cpu = dtk_renderer_cpu_backend_new(&hooks, &f->probe, NULL);
	f->session = dtk_renderer_session_new(gpu, cpu, width, height, 1,
					      count_redraw, &f->redraws);
	if (!f->session)
		return FALSE;
	return dtk_renderer_session_start(f->session, &f->surface, NULL);
}

static void gpu_fixture_clear(GpuFixture *f)
{
	dtk_renderer_session_free(f->session);
	cpu_probe_clear_capture(&f->probe);
	gsk_render_node_unref(f->scene1);
	gsk_render_node_unref(f->scene2);
	mock_state_free(f->mock);
}

static void test_gpu_normal_path(void)
{
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	CHECK(dtk_renderer_session_get_active_kind(f.session) ==
	      DTK_RENDERER_BACKEND_KIND_GPU);
	CHECK(f.mock->init_calls == 1 && f.mock->device_bytes > 0 &&
	      f.mock->retained_bytes > 0);
	/* CPU backend resources are lazy: no CPU present while GPU is active. */
	CHECK(f.probe.present_calls == 0);

	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.frames_presented == 1 && stats.gpu_frames == 1 &&
	      stats.cpu_frames == 0 && stats.full_frames == 1);
	CHECK(f.mock->begin_calls == 1 && f.mock->render_calls == 1 &&
	      f.mock->present_calls == 1);
	CHECK(f.mock->acquired == 1 && f.mock->released == 1 &&
	      f.mock->outstanding == 0 && f.mock->max_outstanding == 1 &&
	      f.mock->order_errors == 0);
	CHECK(f.mock->last_full_frame && f.mock->last_width == 64 &&
	      f.mock->last_height == 48 && f.mock->last_scale == 1);
	CHECK(f.mock->last_surface_serial == 1 &&
	      f.mock->last_display == (gpointer)0x1000 &&
	      f.mock->last_surface == (gpointer)0x2000);
	CHECK(f.probe.present_calls == 0);

	DtkRegion damage;
	dtk_region_init(&damage);
	dtk_region_add_xywh(&damage, 4, 6, 10, 8);
	CHECK(dtk_renderer_session_render(f.session, f.scene1, &damage, NULL));
	CHECK(!f.mock->last_full_frame);
	CHECK(f.mock->last_damage.n_rects == 1);
	CHECK(f.mock->outstanding == 0 && f.mock->acquired == f.mock->released);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.full_frames == 1 && stats.frames_presented == 2);

	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	CHECK(f.mock->last_full_frame);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.full_frames == 2 && stats.frames_presented == 3);
	CHECK(!dtk_renderer_session_try_recover(f.session, NULL));
	CHECK(f.mock->recover_calls == 0);

	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(f.mock->destroy_calls == 1 && f.mock->retained_bytes == 0 &&
	      f.mock->outstanding == 0);
	CHECK(f.mock->acquired == f.mock->released &&
	      f.mock->cancel_without_acquire == 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	dtk_region_free(&damage);
	gpu_fixture_clear(&f);
}

static void test_gpu_transient_swapchain_errors(void)
{
	const DtkRendererResult transients[] = {
		DTK_RENDERER_RESULT_OUT_OF_DATE,
		DTK_RENDERER_RESULT_SUBOPTIMAL,
		DTK_RENDERER_RESULT_SURFACE_LOST,
	};
	for (guint i = 0; i < G_N_ELEMENTS(transients); i++) {
		GpuFixture f;
		CHECK(gpu_fixture_init(&f, 64, 48));
		CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
		CHECK(f.mock->configure_calls == 0);
		DtkRegion damage;
		dtk_region_init(&damage);
		dtk_region_add_xywh(&damage, 10, 10, 8, 8);
		mock_push_present(f.mock, transients[i]);
		CHECK(dtk_renderer_session_render(f.session, f.scene2, &damage, NULL));
		DtkRendererStats stats;
		dtk_renderer_session_get_stats(f.session, &stats);
		CHECK(dtk_renderer_session_get_state(f.session) ==
		      DTK_RENDERER_STATE_GPU_ACTIVE);
		CHECK(stats.fatal_failures == 0 && !stats.warning_logged);
		CHECK(stats.transient_retries == 1);
		CHECK(stats.gpu_frames == 2 && stats.cpu_frames == 0);
		CHECK(f.mock->configure_calls == 1);
		CHECK(f.mock->present_calls == 3);
		CHECK(f.mock->cancel_calls == 1);
		CHECK(f.mock->outstanding == 0 &&
		      f.mock->acquired == f.mock->released);
		CHECK(f.mock->order_errors == 0);
		/* Retried frame after swapchain recreation is a full frame. */
		CHECK(f.mock->last_full_frame);
		CHECK(f.probe.present_calls == 0);
		CHECK(f.mock->recover_calls == 0 && f.mock->device_lost_calls == 0);
		dtk_renderer_session_free(f.session);
		f.session = NULL;
		CHECK(f.mock->outstanding == 0 &&
		      f.mock->cancel_without_acquire == 0);
		CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
		dtk_region_free(&damage);
		gpu_fixture_clear(&f);
	}

	/* Repeated transient results never become a fatal GPU failure. */
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	mock_push_present(f.mock, DTK_RENDERER_RESULT_OUT_OF_DATE);
	mock_push_present(f.mock, DTK_RENDERER_RESULT_OUT_OF_DATE);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	CHECK(stats.fatal_failures == 0 && stats.cpu_frames == 0);
	CHECK(stats.transient_retries == 1);
	CHECK(stats.frames_presented == 1);
	CHECK(dtk_renderer_session_needs_full_redraw(f.session));
	CHECK(f.mock->outstanding == 0 &&
	      f.mock->acquired == f.mock->released);
	/* Next frame presents normally and is full because content was lost. */
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	CHECK(f.mock->last_full_frame);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.frames_presented == 2 && stats.gpu_frames == 2 &&
	      stats.fatal_failures == 0);
	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	gpu_fixture_clear(&f);
}

static void test_gpu_first_fatal_fallback_and_retry_success(void)
{
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(f.redraws == 0);

	/* First fatal GPU present failure: same root is rendered full on CPU. */
	mock_push_present(f.mock, DTK_RENDERER_RESULT_DEVICE_LOST);
	DtkRegion damage;
	dtk_region_init(&damage);
	dtk_region_add_xywh(&damage, 10, 10, 8, 8);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, &damage, NULL));
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);
	CHECK(dtk_renderer_session_get_active_kind(f.session) ==
	      DTK_RENDERER_BACKEND_KIND_CPU);
	CHECK(stats.fatal_failures == 1 && stats.recovery_attempts == 0);
	CHECK(stats.cpu_frames == 1 && stats.gpu_frames == 1);
	CHECK(!stats.warning_logged);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	CHECK(f.mock->device_lost_calls == 1);
	CHECK(f.mock->device_bytes == 0 && f.mock->retained_bytes > 0);
	CHECK(f.mock->outstanding == 0 && f.mock->cancel_calls == 1);
	CHECK(f.mock->recover_calls == 0);
	CHECK(f.redraws >= 1);
	CHECK(f.probe.present_calls == 1 && f.probe.last_full);
	DtkPaintSurface *reference = reference_render(f.scene2, 64, 48);
	CHECK(surfaces_equal(f.probe.captured, reference));
	dtk_paint_surface_free(reference);

	/* Next render performs exactly one quick recovery and returns to GPU
	 * with a full frame, even though the caller passed partial damage. */
	CHECK(dtk_renderer_session_render(f.session, f.scene2, &damage, NULL));
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	CHECK(dtk_renderer_session_get_active_kind(f.session) ==
	      DTK_RENDERER_BACKEND_KIND_GPU);
	CHECK(stats.fatal_failures == 1 && stats.recovery_attempts == 1);
	CHECK(stats.gpu_frames == 2 && stats.cpu_frames == 1);
	CHECK(f.mock->recover_calls == 1 && f.mock->reused_cache);
	CHECK(f.mock->device_bytes > 0 && f.mock->retained_bytes > 0);
	CHECK(f.mock->last_full_frame);
	CHECK(f.mock->outstanding == 0 && f.mock->acquired == f.mock->released);
	CHECK(f.probe.present_calls == 1);
	CHECK(!stats.warning_logged);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);

	/* Subsequent partial frame is incremental on GPU again. */
	CHECK(dtk_renderer_session_render(f.session, f.scene2, &damage, NULL));
	CHECK(!f.mock->last_full_frame);
	CHECK(f.mock->recover_calls == 1);
	CHECK(!dtk_renderer_session_try_recover(f.session, NULL));
	CHECK(f.mock->recover_calls == 1);

	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(f.mock->outstanding == 0 &&
	      f.mock->acquired == f.mock->released &&
	      f.mock->cancel_without_acquire == 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	dtk_region_free(&damage);
	gpu_fixture_clear(&f);
}

static void test_gpu_init_failure_fallback(void)
{
	GpuFixture f;
	memset(&f, 0, sizeof(f));
	f.mock = mock_state_new();
	f.mock->init_result = DTK_RENDERER_RESULT_INIT_FAILED;
	f.scene1 = make_scene(64, 48, FALSE);
	f.scene2 = make_scene(64, 48, TRUE);
	f.surface = (DtkRendererSurfaceInfo){
		.display = (gpointer)0x10,
		.surface = (gpointer)0x20,
		.serial = 3,
	};
	DtkRendererCpuHooks hooks = cpu_probe_hooks(&f.probe);
	DtkRendererBackend *gpu = mock_backend_new(f.mock);
	DtkRendererBackend *cpu = dtk_renderer_cpu_backend_new(&hooks, &f.probe, NULL);
	f.session = dtk_renderer_session_new(gpu, cpu, 64, 48, 1, count_redraw,
					      &f.redraws);
	CHECK(f.session != NULL);
	CHECK(dtk_renderer_session_start(f.session, &f.surface, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);
	CHECK(dtk_renderer_session_get_active_kind(f.session) ==
	      DTK_RENDERER_BACKEND_KIND_CPU);
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.fatal_failures == 1 && stats.recovery_attempts == 0);
	CHECK(f.mock->device_lost_calls == 1 && f.mock->retained_bytes > 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);

	/* Recovery attempt succeeds and renders the pending full frame on GPU. */
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	CHECK(stats.recovery_attempts == 1 && stats.gpu_frames == 1 &&
	      stats.cpu_frames == 0);
	CHECK(f.mock->recover_calls == 1 && f.mock->reused_cache);
	CHECK(f.mock->last_full_frame);
	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	gpu_fixture_clear(&f);
}

static void test_gpu_second_fatal_disables_forever(void)
{
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));

	mock_push_present(f.mock, DTK_RENDERER_RESULT_DEVICE_LOST);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);

	f.mock->recover_result = DTK_RENDERER_RESULT_INIT_FAILED;
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_DISABLED);
	CHECK(dtk_renderer_session_get_active_kind(f.session) ==
	      DTK_RENDERER_BACKEND_KIND_CPU);
	CHECK(stats.fatal_failures == 2 && stats.recovery_attempts == 1);
	CHECK(stats.warning_logged);
	CHECK(log_capture.warnings == 1 && log_capture.criticals == 0);
	CHECK(strstr(log_capture.last, "GPU renderer disabled") != NULL);
	CHECK(strstr(log_capture.last, "INIT_FAILED") != NULL);
	CHECK(f.mock->recover_calls == 1);
	CHECK(f.mock->outstanding == 0 &&
	      f.mock->acquired == f.mock->released);
	/* Fallback frame for the failing render was produced on CPU full. */
	CHECK(f.probe.present_calls == 2 && f.probe.last_full);
	DtkPaintSurface *reference = reference_render(f.scene2, 64, 48);
	CHECK(surfaces_equal(f.probe.captured, reference));
	dtk_paint_surface_free(reference);
	CHECK(stats.cpu_frames == 2);

	/* Further frames stay on CPU permanently; no retries or warnings. */
	for (int i = 0; i < 4; i++) {
		DtkRegion damage;
		dtk_region_init(&damage);
		dtk_region_add_xywh(&damage, 0, 0, 4, 4);
		CHECK(dtk_renderer_session_render(f.session, f.scene1, &damage, NULL));
		dtk_region_free(&damage);
	}
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_DISABLED);
	CHECK(stats.recovery_attempts == 1 && stats.fatal_failures == 2);
	CHECK(stats.cpu_frames == 6 && stats.gpu_frames == 1);
	CHECK(f.mock->recover_calls == 1 && f.mock->init_calls == 1);
	CHECK(log_capture.warnings == 1 && log_capture.criticals == 0);
	CHECK(!dtk_renderer_session_try_recover(f.session, NULL));
	CHECK(f.mock->recover_calls == 1);

	/* Compositor restart while GPU is disabled keeps CPU permanent and
	 * recreates only presentation resources, then redraws full. */
	dtk_renderer_session_connection_lost(f.session);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_DISCONNECTED);
	CHECK(f.probe.lost_calls == 1);
	int presents = f.probe.present_calls;
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(f.probe.present_calls == presents);
	DtkRendererSurfaceInfo new_surface = { .display = (gpointer)0x3000,
					       .surface = (gpointer)0x4000,
					       .serial = 9 };
	CHECK(dtk_renderer_session_connection_restored(f.session, &new_surface, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_DISABLED);
	CHECK(f.probe.restored_calls == 1);
	CHECK(f.mock->recover_calls == 1 && f.mock->connection_restored_calls == 0);
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(f.probe.last_full && f.probe.present_calls == presents + 1);
	reference = reference_render(f.scene1, 64, 48);
	CHECK(surfaces_equal(f.probe.captured, reference));
	dtk_paint_surface_free(reference);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.warning_logged && log_capture.warnings == 1);

	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(f.mock->outstanding == 0 &&
	      f.mock->cancel_without_acquire == 0);
	CHECK(log_capture.warnings == 1 && log_capture.criticals == 0);
	capture_reset();
	gpu_fixture_clear(&f);
}

static void test_gpu_second_fatal_after_successful_retry(void)
{
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	mock_push_present(f.mock, DTK_RENDERER_RESULT_DEVICE_LOST);
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.recovery_attempts == 1 && stats.fatal_failures == 1);

	/* GPU fails again later: no second recovery; permanently CPU. */
	mock_push_present(f.mock, DTK_RENDERER_RESULT_PRESENT_FAILED);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_DISABLED);
	CHECK(stats.fatal_failures == 2 && stats.recovery_attempts == 1);
	CHECK(f.mock->recover_calls == 1);
	CHECK(log_capture.warnings == 1 && log_capture.criticals == 0);
	CHECK(strstr(log_capture.last, "PRESENT_FAILED") != NULL);
	CHECK(f.probe.present_calls == 2);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	CHECK(f.probe.present_calls == 3);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.cpu_frames == 3 && stats.gpu_frames == 2);
	CHECK(f.mock->recover_calls == 1);
	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(log_capture.warnings == 1 && log_capture.criticals == 0);
	capture_reset();
	gpu_fixture_clear(&f);
}

static void test_stale_generation_callbacks(void)
{
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	guint64 old_generation = f.mock->last_generation;
	guint64 old_epoch = f.mock->last_epoch;
	CHECK(old_generation > 0);
	CHECK(old_epoch == dtk_renderer_session_get_epoch(f.session));

	/* Connection restart invalidates frame callbacks from the old epoch. */
	dtk_renderer_session_connection_lost(f.session);
	DtkRendererSurfaceInfo new_surface = { .display = (gpointer)0x5000,
					       .surface = (gpointer)0x6000,
					       .serial = 2 };
	CHECK(dtk_renderer_session_connection_restored(f.session, &new_surface, NULL));
	CHECK(dtk_renderer_session_get_epoch(f.session) != old_epoch);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	CHECK(f.mock->last_surface_serial == 2);
	CHECK(f.mock->last_display == (gpointer)0x5000 &&
	      f.mock->last_surface == (gpointer)0x6000);
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.fatal_failures == 0 && stats.stale_callbacks_ignored == 0);

	/* Delayed fatal callback from the previous connection is ignored. */
	dtk_renderer_session_frame_complete(f.session, old_generation,
					    DTK_RENDERER_RESULT_DEVICE_LOST,
					    "stale device lost");
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.stale_callbacks_ignored == 1);
	CHECK(stats.fatal_failures == 0);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);

	/* Failure and fallback also invalidate the in-flight generation. */
	guint64 current_generation = f.mock->last_generation;
	mock_push_present(f.mock, DTK_RENDERER_RESULT_DEVICE_LOST);
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);
	dtk_renderer_session_frame_complete(f.session, current_generation,
					    DTK_RENDERER_RESULT_DEVICE_LOST,
					    "stale after fallback");
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.stale_callbacks_ignored == 2);
	CHECK(stats.fatal_failures == 1);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);
	CHECK(f.mock->recover_calls == 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	gpu_fixture_clear(&f);
}

static void test_connection_restart_gpu(void)
{
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(f.redraws == 0);

	dtk_renderer_session_connection_lost(f.session);
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_DISCONNECTED);
	CHECK(stats.connection_losses == 1);
	CHECK(f.mock->connection_lost_calls == 1);
	CHECK(f.mock->swapchain_bytes == 0);
	CHECK(dtk_renderer_session_needs_full_redraw(f.session));
	int presents = f.mock->present_calls;
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(f.mock->present_calls == presents);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_DISCONNECTED);
	CHECK(f.mock->suspend_calls == 0 && f.mock->resume_calls == 0);

	/* Failed restore is a connection problem, not a GPU fatal failure. */
	f.mock->connection_restored_result = DTK_RENDERER_RESULT_PRESENT_FAILED;
	GError *error = NULL;
	DtkRendererSurfaceInfo new_surface = { .display = (gpointer)0x7000,
					       .surface = (gpointer)0x8000,
					       .serial = 4 };
	CHECK(!dtk_renderer_session_connection_restored(f.session, &new_surface,
							&error));
	CHECK(error != NULL);
	g_clear_error(&error);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_DISCONNECTED);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.fatal_failures == 0 && stats.connection_restores == 0);
	CHECK(f.mock->device_lost_calls == 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);

	f.mock->connection_restored_result = DTK_RENDERER_RESULT_OK;
	CHECK(dtk_renderer_session_connection_restored(f.session, &new_surface, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.connection_restores == 1 && stats.fatal_failures == 0);
	CHECK(f.mock->connection_restored_calls == 2);
	CHECK(f.mock->swapchain_bytes > 0);
	CHECK(dtk_renderer_session_needs_full_redraw(f.session));
	CHECK(f.redraws == 1);
	CHECK(f.mock->last_surface_serial == 4);

	/* Same snapshots/UI node; presentation recreated and full redraw. */
	DtkRegion damage;
	dtk_region_init(&damage);
	dtk_region_add_xywh(&damage, 2, 2, 3, 3);
	CHECK(dtk_renderer_session_render(f.session, f.scene2, &damage, NULL));
	CHECK(f.mock->last_full_frame);
	CHECK(f.mock->last_display == (gpointer)0x7000 &&
	      f.mock->last_surface == (gpointer)0x8000 &&
	      f.mock->last_surface_serial == 4);
	CHECK(f.mock->acquired == f.mock->released &&
	      f.mock->outstanding == 0 && f.mock->order_errors == 0);
	CHECK(f.probe.present_calls == 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);

	/* Next frame can be incremental again after the full redraw. */
	CHECK(dtk_renderer_session_render(f.session, f.scene2, &damage, NULL));
	CHECK(!f.mock->last_full_frame);

	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(f.mock->outstanding == 0 &&
	      f.mock->cancel_without_acquire == 0);
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	dtk_region_free(&damage);
	gpu_fixture_clear(&f);
}

static void test_gpu_begin_and_render_failures(void)
{
	/* begin_frame transient failure does not acquire or cancel a buffer. */
	GpuFixture f;
	CHECK(gpu_fixture_init(&f, 64, 48));
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	f.mock->begin_result = DTK_RENDERER_RESULT_OUT_OF_DATE;
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	DtkRendererStats stats;
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_ACTIVE);
	CHECK(stats.fatal_failures == 0 && stats.transient_retries == 1);
	CHECK(f.mock->acquired == 1 && f.mock->released == 1 &&
	      f.mock->outstanding == 0 && f.mock->cancel_calls == 0);
	f.mock->begin_result = DTK_RENDERER_RESULT_OK;
	CHECK(dtk_renderer_session_render(f.session, f.scene2, NULL, NULL));
	dtk_renderer_session_get_stats(f.session, &stats);
	CHECK(stats.frames_presented == 2);
	CHECK(f.mock->acquired == 2 && f.mock->released == 2 &&
	      f.mock->outstanding == 0 && f.mock->order_errors == 0);
	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	gpu_fixture_clear(&f);

	/* Fatal render failure cancels the acquired buffer once and falls back. */
	CHECK(gpu_fixture_init(&f, 64, 48));
	f.mock->render_result = DTK_RENDERER_RESULT_DEVICE_LOST;
	CHECK(dtk_renderer_session_render(f.session, f.scene1, NULL, NULL));
	CHECK(dtk_renderer_session_get_state(f.session) ==
	      DTK_RENDERER_STATE_GPU_RECOVERING);
	CHECK(f.mock->acquired == 1 && f.mock->cancel_calls == 1 &&
	      f.mock->released == 1 && f.mock->cancel_without_acquire == 0);
	CHECK(f.mock->present_calls == 0);
	CHECK(f.mock->outstanding == 0 && f.probe.present_calls == 1);
	CHECK(f.probe.last_full);
	dtk_renderer_session_free(f.session);
	f.session = NULL;
	CHECK(log_capture.warnings == 0 && log_capture.criticals == 0);
	gpu_fixture_clear(&f);
}

int main(void)
{
	guint log_handler_id = g_log_set_handler(NULL,
						 G_LOG_LEVEL_WARNING |
						 G_LOG_LEVEL_CRITICAL,
						 capture_log, &log_capture);
	capture_reset();

	test_result_helpers();
	test_cpu_adapter();
	test_cpu_headless_widget_snapshot();
	test_gpu_normal_path();
	test_gpu_transient_swapchain_errors();
	test_gpu_first_fatal_fallback_and_retry_success();
	test_gpu_init_failure_fallback();
	test_gpu_second_fatal_disables_forever();
	test_gpu_second_fatal_after_successful_retry();
	test_stale_generation_callbacks();
	test_connection_restart_gpu();
	test_gpu_begin_and_render_failures();

	/* Nothing in the suite should leave unexpected GLib warnings/criticals. */
	if (log_capture.warnings != 0 || log_capture.criticals != 0) {
		fprintf(stderr, "unexpected log output: warnings=%d criticals=%d last=%s\n",
			log_capture.warnings, log_capture.criticals, log_capture.last);
		failures++;
	}
	g_log_remove_handler(NULL, log_handler_id);
	if (failures)
		fprintf(stderr, "test-renderer-abstraction: %d failure(s)\n", failures);
	return failures ? 1 : 0;
}
