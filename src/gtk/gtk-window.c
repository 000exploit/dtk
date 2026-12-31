/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkWindow — toplevel widget, GDK surface owner and event dispatcher.
 *
 * gtk_window_present() realizes the window (GDK surface + GSK CPU renderer
 * + frame clock connections), maps the widget tree, and schedules a frame.
 * Frames run from the GLib main loop (or deterministically via
 * gdk_display_sync()): the "layout" phase allocates the widget tree, the
 * "paint" phase snapshots it, renders through GSK and presents to GDK.
 * Pointer/touch events are dispatched synchronously from GDK to the picked
 * widget chain; widgets with pointer hooks (GtkButton) handle press,
 * release and hover.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtkeventcontroller-private.h"
#include "gtk-popover-private.h"
#include "gtk-widgets-private.h"
#include "gtkcss-private.h"
#include "gtk-overlay-host.h"
#include "gtk-native-private.h"
#include "dtk-profiler.h"

#include <inttypes.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

DTK_PROFILER_COUNTER_DECL(dtk_gtk_frames_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gtk_damage_pixels_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gtk_damage_rects_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gtk_layouts_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gtk_buffers_acquired_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gtk_buffers_committed_counter);

static void gtk_window_root_iface_init(GtkRootInterface *iface);
static void gtk_window_native_iface_init(GtkNativeInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkWindow, gtk_window, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkWindow)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_NATIVE, gtk_window_native_iface_init)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ROOT, gtk_window_root_iface_init))

typedef enum {
	PROP_WINDOW_0 = 100,
	PROP_WINDOW_TITLE,
	PROP_WINDOW_DEFAULT_WIDTH,
	PROP_WINDOW_DEFAULT_HEIGHT,
	PROP_WINDOW_CHILD,
	PROP_WINDOW_RESIZABLE,
	PROP_WINDOW_DELETABLE,
	PROP_WINDOW_DECORATED,
	PROP_WINDOW_MODAL,
	PROP_WINDOW_HIDE_ON_CLOSE,
	PROP_WINDOW_APPLICATION,
	PROP_WINDOW_MAXIMIZED,
	PROP_WINDOW_FULLSCREENED,
	PROP_WINDOW_IS_ACTIVE,
	PROP_WINDOW_ICON_NAME,
	PROP_WINDOW_LAST
} WindowProp;

typedef enum {
	SIG_CLOSE_REQUEST,
	SIG_FORCE_CLOSE,
	N_WINDOW_SIGNALS
} WindowSignal;

static GParamSpec *window_props[PROP_WINDOW_LAST];
static guint window_signals[N_WINDOW_SIGNALS];
static GSList *window_list; /* raw pointers to realized GtkWindow instances */

/* ------------------------------------------------------------------ */
/* CSD state / geometry helpers                                        */
/* ------------------------------------------------------------------ */

#define DTK_RESIZE_HANDLE_SIZE 12
#define DTK_RESIZE_CORNER_SIZE 24

static gboolean window_backend_is(GtkWindow *window, const char *name)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	GdkDisplay *display = wp->surface ? wp->surface->display : wp->display;

	if (!display && !(display = gdk_display_get_default()))
		return FALSE;
	return display->backend && g_strcmp0(display->backend->name, name) == 0;
}

static int window_csd_env_force(void)
{
	const char *val = getenv("DTK_CSD");

	if (!val || !*val)
		val = getenv("GTK_CSD");
	if (!val || !*val)
		return -1;
	if (strcmp(val, "0") == 0)
		return 0;
	if (strcmp(val, "1") == 0)
		return 1;
	return -1;
}

static void window_state_class(GtkWidget *widget, const char *name, gboolean active)
{
	if (active)
		gtk_widget_add_css_class(widget, name);
	else
		gtk_widget_remove_css_class(widget, name);
}

static void window_sync_state_bits(GtkWindow *window)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface)
		return;
	GdkToplevelState st = wp->surface->state;

	wp->maximized = (st & GDK_TOPLEVEL_STATE_MAXIMIZED) != 0;
	wp->fullscreen = (st & GDK_TOPLEVEL_STATE_FULLSCREEN) != 0;
	wp->tiled = (st & (GDK_TOPLEVEL_STATE_TILED | GDK_TOPLEVEL_STATE_TOP_TILED |
			   GDK_TOPLEVEL_STATE_RIGHT_TILED |
			   GDK_TOPLEVEL_STATE_BOTTOM_TILED |
			   GDK_TOPLEVEL_STATE_LEFT_TILED)) != 0;
	wp->focused = (st & GDK_TOPLEVEL_STATE_FOCUSED) != 0;
}

/* Recompute effective CSD state, classes and shadow margins.  Returns TRUE
 * when CSD activation, margins or the corner radius changed. */
static gboolean window_sync_csd(GtkWindow *window, int *out_old_left, int *out_old_top,
				int *out_old_right, int *out_old_bottom)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	GtkWidget *widget = GTK_WIDGET(window);
	int old_l = wp->shadow_left;
	int old_t = wp->shadow_top;
	int old_r = wp->shadow_right;
	int old_b = wp->shadow_bottom;
	gboolean old_active = wp->csd_active;
	int old_radius = wp->csd_radius;

	window_sync_state_bits(window);
	GdkDisplay *display = wp->surface ? wp->surface->display :
					      (wp->display ? wp->display :
							     gdk_display_get_default());
	gboolean csd = FALSE;
	int force = window_csd_env_force();

	if (display && wp->decorated && force != 0 &&
	    dtk_gdk_display_supports_csd(display) && dtk_gdk_display_supports_rgba(display)) {
		csd = TRUE;
		if (display->backend && strcmp(display->backend->name, "wayland") == 0 &&
		    force != 1 && dtk_gdk_display_has_decoration_manager(display)) {
			if (wp->surface)
				csd = !dtk_gdk_surface_is_server_decorated(wp->surface);
			else
				csd = FALSE; /* assume server-side until negotiated */
		}
	}

	/* Window state classes and backdrop state flag drive the CSD CSS rules. */
	window_state_class(widget, "csd", csd);
	window_state_class(widget, "maximized", wp->maximized);
	window_state_class(widget, "fullscreen", wp->fullscreen);
	window_state_class(widget, "tiled", wp->tiled);
	window_state_class(widget, "backdrop", !wp->focused);
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_BACKDROP, wp->focused);

	int l = 0, t = 0, r = 0, b = 0;
	int radius = 0;
	if (csd) {
		const DtkCssStyle *style = dtk_widget_get_css_style(widget);
		radius = style->radius > 0.0f ? (int)lrintf(style->radius) : 0;
		if (!wp->maximized && !wp->fullscreen && !wp->tiled) {
			int sl = 0, st = 0, sr = 0, sb = 0;
			dtk_css_shadow_extents(style, &sl, &st, &sr, &sb);
			if (sl < DTK_RESIZE_HANDLE_SIZE)
				sl = DTK_RESIZE_HANDLE_SIZE;
			if (st < DTK_RESIZE_HANDLE_SIZE)
				st = DTK_RESIZE_HANDLE_SIZE;
			if (sr < DTK_RESIZE_HANDLE_SIZE)
				sr = DTK_RESIZE_HANDLE_SIZE;
			if (sb < DTK_RESIZE_HANDLE_SIZE)
				sb = DTK_RESIZE_HANDLE_SIZE;
			l = sl;
			t = st;
			r = sr;
			b = sb;
		} else {
			radius = 0;
		}
	}
	wp->csd_active = csd;
	wp->shadow_left = l;
	wp->shadow_top = t;
	wp->shadow_right = r;
	wp->shadow_bottom = b;
	wp->csd_radius = radius;
	if (wp->surface)
		dtk_gdk_surface_set_csd_geometry(wp->surface, csd, l, t, r, b, radius);
	if (out_old_left)
		*out_old_left = old_l;
	if (out_old_top)
		*out_old_top = old_t;
	if (out_old_right)
		*out_old_right = old_r;
	if (out_old_bottom)
		*out_old_bottom = old_b;
	return old_active != csd || old_l != l || old_t != t || old_r != r ||
	       old_b != b || old_radius != radius;
}

#define DTK_COMPACT_MAX_WIDTH 320
#define DTK_COMPACT_MAX_HEIGHT 360

/* Automatic compact density for small logical surfaces.  GTK4 applications
 * cannot express width media queries; adding the documented .compact style
 * class to the toplevel makes existing theme tokens shrink the whole UI.
 * Windows manually carrying .compact keep it regardless of size. */
static void window_update_compact(GtkWindow *window, int width, int height)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	GtkWidget *widget = GTK_WIDGET(window);
	if (!wp->auto_compact_enabled) {
		if (wp->auto_compact) {
			gtk_widget_remove_css_class(widget, "compact");
			wp->auto_compact = FALSE;
		}
		return;
	}
	gboolean want = width > 0 && height > 0 &&
			(width <= DTK_COMPACT_MAX_WIDTH ||
			 height <= DTK_COMPACT_MAX_HEIGHT);
	if (want) {
		if (!gtk_widget_has_css_class(widget, "compact")) {
			gtk_widget_add_css_class(widget, "compact");
			wp->auto_compact = TRUE;
		}
	} else if (wp->auto_compact) {
		gtk_widget_remove_css_class(widget, "compact");
		wp->auto_compact = FALSE;
	}
}

DTK_PUBLIC void dtk_window_set_auto_compact_enabled(GtkWindow *window, gboolean enabled)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	enabled = enabled != FALSE;
	if (wp->auto_compact_enabled == enabled)
		return;
	wp->auto_compact_enabled = enabled;
	if (!enabled && wp->auto_compact) {
		gtk_widget_remove_css_class(GTK_WIDGET(window), "compact");
		wp->auto_compact = FALSE;
	}
	if (enabled)
		dtk_window_request_layout(window);
}

DTK_PUBLIC gboolean dtk_window_is_csd_active(GtkWindow *window)
{
	if (!window || !GTK_IS_WINDOW(window))
		return FALSE;
	return dtk_window_get_priv(window)->csd_active;
}

static void window_resize_after_csd(GtkWindow *window, int old_l, int old_t, int old_r,
				    int old_b, int content_w, int content_h)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	GdkSurface *surface = wp->surface;
	if (!surface || gdk_surface_is_destroyed(surface))
		return;
	int sw = gdk_surface_get_width(surface);
	int sh = gdk_surface_get_height(surface);
	int old_cw = content_w > 0 ? content_w : sw - old_l - old_r;
	int old_ch = content_h > 0 ? content_h : sh - old_t - old_b;
	if (old_cw < 1)
		old_cw = 1;
	if (old_ch < 1)
		old_ch = 1;
	int nw = old_cw + (wp->csd_active ? wp->shadow_left + wp->shadow_right : 0);
	int nh = old_ch + (wp->csd_active ? wp->shadow_top + wp->shadow_bottom : 0);
	if (nw < 1)
		nw = 1;
	if (nh < 1)
		nh = 1;
	if (nw != sw || nh != sh) {
		dtk_gdk_surface_configure(surface, nw, nh);
		GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, nw, nh);
		dtk_gdk_surface_add_damage(surface, &full);
	}
}

static void window_after_state_change(GtkWindow *window, gboolean auto_resize)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface)
		return;
	/* On Wayland the compositor configure event determines the size of
	 * maximized/fullscreen/tiled windows; on headless/DRM resize locally. */
	gboolean skip_resize = window_backend_is(window, "wayland") &&
			       (wp->maximized || wp->fullscreen || wp->tiled);
	if (auto_resize && !skip_resize) {
		int old_l = 0, old_t = 0, old_r = 0, old_b = 0;
		int old_sw = gdk_surface_get_width(wp->surface);
		int old_sh = gdk_surface_get_height(wp->surface);
		int old_cw = old_sw - wp->shadow_left - wp->shadow_right;
		int old_ch = old_sh - wp->shadow_top - wp->shadow_bottom;
		if (!wp->csd_active) {
			old_cw = old_sw;
			old_ch = old_sh;
		}
		if (old_cw < 1)
			old_cw = 1;
		if (old_ch < 1)
			old_ch = 1;
		window_sync_csd(window, &old_l, &old_t, &old_r, &old_b);
		window_resize_after_csd(window, old_l, old_t, old_r, old_b, old_cw, old_ch);
	} else {
		window_sync_csd(window, NULL, NULL, NULL, NULL);
	}
	wp->layout_dirty = TRUE;
	wp->needs_paint = TRUE;
	dtk_window_request_layout(window);
	dtk_window_request_paint(window);
}

/* ------------------------------------------------------------------ */
/* Sizing and frame phases                                             */
/* ------------------------------------------------------------------ */

static void gtk_window_compute_size(GtkWindow *window, int *out_w, int *out_h)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	int nat_w = 0, nat_h = 0;
	if (wp->child && gtk_widget_should_layout(wp->child)) {
		int min_w = 0;
		/* Measuring the window itself includes window CSS padding and
		 * min-width/min-height through the generic widget measure. */
		gtk_widget_measure(GTK_WIDGET(window), GTK_ORIENTATION_HORIZONTAL, -1, &min_w,
				   &nat_w, NULL, NULL);
		gtk_widget_measure(GTK_WIDGET(window), GTK_ORIENTATION_VERTICAL, -1, &min_w,
				   &nat_h, NULL, NULL);
	}
	int w = wp->default_width > 0 ? wp->default_width : nat_w;
	int h = wp->default_height > 0 ? wp->default_height : nat_h;
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;
	if (out_w)
		*out_w = w;
	if (out_h)
		*out_h = h;
}

void dtk_window_request_layout(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	wp->layout_dirty = TRUE;
	if (!wp->destroyed && wp->surface && !gdk_surface_is_destroyed(wp->surface))
		gdk_surface_request_layout(wp->surface);
}

void dtk_window_request_paint(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed)
		return;
	wp->needs_paint = TRUE;
	if (wp->surface && !gdk_surface_is_destroyed(wp->surface))
		gdk_surface_queue_render(wp->surface);
}

typedef struct {
	GtkWidget *widget;
	GdkRectangle rect; /* absolute surface coordinates before layout */
} WindowAllocSnapshot;

static void collect_alloc_snapshot(GtkWidget *widget, GArray *out)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	WindowAllocSnapshot item = {
		.widget = widget,
		.rect = GDK_RECTANGLE_INIT(ox, oy, priv->allocation.width,
					   priv->allocation.height),
	};
	g_array_append_val(out, item);
	for (GList *l = priv->children; l; l = l->next)
		collect_alloc_snapshot(l->data, out);
}

static void diff_alloc_snapshot(GtkWidget *widget, GArray *snapshot, guint *idx,
				GdkSurface *surface, gboolean *mismatch)
{
	if (*mismatch)
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (*idx >= snapshot->len) {
		*mismatch = TRUE;
		return;
	}
	WindowAllocSnapshot *old = &g_array_index(snapshot, WindowAllocSnapshot, *idx);
	if (old->widget != widget) {
		*mismatch = TRUE;
		return;
	}
	(*idx)++;
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	GdkRectangle now = GDK_RECTANGLE_INIT(ox, oy, priv->allocation.width,
					      priv->allocation.height);
	if (now.x != old->rect.x || now.y != old->rect.y || now.width != old->rect.width ||
	    now.height != old->rect.height) {
		if (old->rect.width > 0 && old->rect.height > 0)
			dtk_gdk_surface_add_damage(surface, &old->rect);
		if (now.width > 0 && now.height > 0)
			dtk_gdk_surface_add_damage(surface, &now);
	}
	for (GList *l = priv->children; l; l = l->next)
		diff_alloc_snapshot(l->data, snapshot, idx, surface, mismatch);
}

/* ------------------------------------------------------------------ */
/* Internal renderer session hooks (GtkWindow/GDK/GSK integration)     */
/* ------------------------------------------------------------------ */

struct _WindowFrame {
	DtkPaintSurface *direct; /* borrowed acquired direct target */
	gboolean direct_active;
	GskRenderNode *root; /* borrowed for the duration of session_render */
};

static void window_session_request_redraw(gpointer data)
{
	GtkWindow *window = data;
	if (!window || !GTK_IS_WINDOW(window))
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed || !wp->surface || gdk_surface_is_destroyed(wp->surface))
		return;
	wp->needs_paint = TRUE;
	gdk_surface_queue_render(wp->surface);
}

static void window_session_connection_lost(gpointer data)
{
	GtkWindow *window = data;
	if (!window || !GTK_IS_WINDOW(window))
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->frame_ctx) {
		/* A Wayland flush failure can happen inside present; do not touch
		 * the in-flight frame context, let the session dispatch finish. */
		return;
	}
	if (wp->renderer)
		dtk_gsk_renderer_detach_external_target(wp->renderer);
}

static gboolean window_session_connection_restored(gpointer data, int width,
						   int height, int scale,
						   GError **error)
{
	(void)error;
	GtkWindow *window = data;
	if (!window || !GTK_IS_WINDOW(window))
		return TRUE;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->renderer && wp->surface) {
		dtk_gsk_renderer_detach_external_target(wp->renderer);
		dtk_gsk_renderer_set_viewport(wp->renderer, width, height, scale);
	}
	wp->needs_paint = TRUE;
	if (wp->surface && !gdk_surface_is_destroyed(wp->surface))
		gdk_surface_request_layout(wp->surface);
	return TRUE;
}

static gboolean window_session_render_frame(gpointer user_data, GskRenderNode *root,
					    const DtkRegion *damage, gboolean full_frame,
					    GError **error)
{
	(void)error;
	GtkWindow *window = user_data;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->renderer) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "window has no GSK renderer");
		return FALSE;
	}
	gint64 _t0 = g_get_monotonic_time();
	DTK_PROFILER_SCOPE_DECL(render_scope);
	DTK_PROFILER_SCOPE_BEGIN(render_scope, "GTK", "frame.render",
				 "render frame");
	dtk_gsk_renderer_render(wp->renderer, root,
				full_frame ? NULL : damage);
	DTK_PROFILER_SCOPE_END(render_scope);
	if (g_getenv("DTK_FRAME_LOG"))
		g_printerr("DTK_FRAME render=%" G_GINT64_FORMAT "us full=%d rects=%u\n",
			   g_get_monotonic_time() - _t0, full_frame,
			   damage ? damage->n_rects : 0u);
	return TRUE;
}

static gboolean window_session_present_frame(gpointer user_data,
					     const DtkRegion *damage,
					     gboolean full_frame, GError **error)
{
	(void)damage;
	GtkWindow *window = user_data;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	WindowFrame *ctx = wp->frame_ctx;
	GdkSurface *surface = wp->surface;
	if (!surface || gdk_surface_is_destroyed(surface) || !wp->renderer)
		return FALSE;
	gint64 _pt0 = g_get_monotonic_time();
	if (!ctx) {
		if (error && *error == NULL)
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "window present without frame context");
		return FALSE;
	}
	GdkDisplay *display = surface->display;
	const DtkGdkBackend *backend = display ? display->backend : NULL;
	gboolean force_full = full_frame;
	if (ctx->direct_active && ctx->direct) {
		const DtkRegion *effective =
			dtk_gsk_renderer_get_damage(wp->renderer);
		DTK_PROFILER_SCOPE_DECL(present_scope);
		DTK_PROFILER_SCOPE_BEGIN(present_scope, "GTK", "frame.present",
					 "direct commit");
		DTK_PROFILER_SCOPE_DECL(commit_scope) = { 0 };
		DTK_PROFILER_SCOPE_BEGINF(commit_scope, "GDK", "buffer.commit",
					  "direct rects=%u",
					  effective ? effective->n_rects : 0);
		gboolean ok = backend && backend->surface_commit_direct &&
			      backend->surface_commit_direct(surface, effective);
		DTK_PROFILER_SCOPE_END(commit_scope);
		DTK_PROFILER_COUNTER_ENSURE(dtk_gtk_buffers_committed_counter,
					    "GDK", "buffer_commits",
					    "cumulative direct buffer commits");
		DTK_PROFILER_COUNTER_ADD(dtk_gtk_buffers_committed_counter, 1);
		DTK_PROFILER_SCOPE_END(present_scope);
		dtk_gsk_renderer_detach_external_target(wp->renderer);
		ctx->direct = NULL;
		ctx->direct_active = FALSE;
		if (ok) {
			dtk_gdk_surface_presented_direct(surface, effective);
			return TRUE;
		}
		if (backend && backend->surface_cancel_direct)
			backend->surface_cancel_direct(surface);
		/* Commit failed: re-snapshot full and render into the
		 * renderer-owned target so no stale pixels survive. */
		if (!ctx->root)
			return FALSE;
		DTK_PROFILER_SCOPE_DECL(snapshot_scope);
		DTK_PROFILER_SCOPE_BEGIN(snapshot_scope, "GTK", "frame.snapshot",
					 "snapshot widget tree");
		dtk_widget_set_snapshot_damage(NULL);
		GtkSnapshot *snapshot = gtk_snapshot_new();
		dtk_widget_snapshot(GTK_WIDGET(window), snapshot);
		GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
		dtk_widget_set_snapshot_damage(NULL);
		DTK_PROFILER_SCOPE_END(snapshot_scope);
		int sw = gdk_surface_get_width(surface);
		int sh = gdk_surface_get_height(surface);
		int scale = gdk_surface_get_scale_factor(surface);
		dtk_gsk_renderer_set_viewport(wp->renderer, sw, sh, scale);
		DTK_PROFILER_SCOPE_DECL(render_scope);
		DTK_PROFILER_SCOPE_BEGIN(render_scope, "GTK", "frame.render",
					 "render frame");
		dtk_gsk_renderer_render(wp->renderer, node, NULL);
		DTK_PROFILER_SCOPE_END(render_scope);
		gsk_render_node_unref(node);
		force_full = TRUE;
	}
	{
		if (force_full) {
			/* The owned target was fully re-rendered (first frame,
			 * redraw request or direct commit fallback); make sure
			 * damage-aware backends update the whole scanout. */
			GdkRectangle full_rect = { 0, 0, gdk_surface_get_width(surface),
						   gdk_surface_get_height(surface) };
			if (full_rect.width > 0 && full_rect.height > 0)
				dtk_gdk_surface_add_damage(surface, &full_rect);
		}
		DTK_PROFILER_SCOPE_DECL(present_scope);
		DTK_PROFILER_SCOPE_BEGIN(present_scope, "GTK", "frame.present",
					 "present damage");
		dtk_gdk_surface_present_damage(surface);
		DTK_PROFILER_SCOPE_END(present_scope);
	}
	if (g_getenv("DTK_FRAME_LOG"))
		g_printerr("DTK_FRAME present=%" G_GINT64_FORMAT "us\n",
			   g_get_monotonic_time() - _pt0);
	return TRUE;
}

static void window_free_session(GtkWindow *window)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->surface)
		dtk_gdk_surface_set_renderer_session(wp->surface, NULL);
	wp->frame_ctx = NULL;
	if (wp->session) {
		dtk_renderer_session_free(wp->session);
		wp->session = NULL;
	}
}

static gboolean window_ensure_session(GtkWindow *window)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->session)
		return TRUE;
	if (!wp->surface || !wp->renderer)
		return FALSE;
	const DtkRendererCpuHooks hooks = {
		.present = NULL,
		.connection_lost = window_session_connection_lost,
		.connection_restored = window_session_connection_restored,
		.render_frame = window_session_render_frame,
		.present_frame = window_session_present_frame,
	};
	DtkRendererBackend *cpu =
		dtk_renderer_cpu_backend_new(&hooks, window, NULL);
	int sw = gdk_surface_get_width(wp->surface);
	int sh = gdk_surface_get_height(wp->surface);
	int scale = gdk_surface_get_scale_factor(wp->surface);
	wp->session = dtk_renderer_session_new(NULL, cpu, sw, sh, scale,
					       window_session_request_redraw,
					       window);
	if (!wp->session)
		return FALSE;
	DtkRendererSurfaceInfo info = {
		.display = gdk_surface_get_display(wp->surface),
		.surface = wp->surface,
		.serial = 1,
	};
	GError *error = NULL;
	if (!dtk_renderer_session_start(wp->session, &info, &error)) {
		g_warning("gtk_window: renderer session start failed: %s",
			  error ? error->message : "unknown error");
		g_clear_error(&error);
		dtk_renderer_session_free(wp->session);
		wp->session = NULL;
		return FALSE;
	}
	dtk_gdk_surface_set_renderer_session(wp->surface, wp->session);
	return TRUE;
}

static void window_sync_session(GtkWindow *window, int width, int height,
				int scale)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->session)
		return;
	GError *error = NULL;
	if (!dtk_renderer_session_configure(wp->session, width, height, scale,
					    &error)) {
		g_warning("gtk_window: renderer session configure failed: %s",
			  error ? error->message : "unknown error");
		g_clear_error(&error);
	}
}

G_GNUC_INTERNAL DtkRendererSession *dtk_window_get_renderer_session(GtkWindow *window)
{
	if (!window || !GTK_IS_WINDOW(window))
		return NULL;
	return dtk_window_get_priv(window)->session;
}

G_GNUC_INTERNAL void dtk_window_get_renderer_stats(GtkWindow *window,
						   DtkRendererStats *out_stats)
{
	if (!out_stats)
		return;
	if (!window || !GTK_IS_WINDOW(window)) {
		dtk_renderer_session_get_stats(NULL, out_stats);
		return;
	}
	dtk_renderer_session_get_stats(dtk_window_get_priv(window)->session,
				       out_stats);
}

void dtk_window_layout(GtkWindow *window)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed || !wp->surface || !wp->renderer || wp->in_layout)
		return;
	DTK_PROFILER_SCOPE("GTK", "frame.layout", "allocate widget tree");
	DTK_PROFILER_COUNTER_ENSURE(dtk_gtk_layouts_counter, "GTK", "layouts",
				    "cumulative layout passes");
	DTK_PROFILER_COUNTER_ADD(dtk_gtk_layouts_counter, 1);
	/* The frame clock only emits a layout phase when layout (or a
	 * backend configure) was requested. Always allocate then; this keeps
	 * external size changes (Wayland/DRM configure) working even when no
	 * GTK-level content change set layout_dirty. */
	wp->in_layout = TRUE;
	GdkSurface *surface = wp->surface;
	int old_l = 0, old_t = 0, old_r = 0, old_b = 0;
	gboolean margin_changed =
		window_sync_csd(window, &old_l, &old_t, &old_r, &old_b);
	int sw = gdk_surface_get_width(surface);
	int sh = gdk_surface_get_height(surface);
	GArray *old_allocs =
		g_array_sized_new(FALSE, FALSE, sizeof(WindowAllocSnapshot), 64);
	collect_alloc_snapshot(GTK_WIDGET(window), old_allocs);
	if (margin_changed && sw > 0 && sh > 0) {
		gboolean wayland = window_backend_is(window, "wayland");
		if (!wayland || (!wp->maximized && !wp->fullscreen && !wp->tiled)) {
			int old_cw = sw - old_l - old_r;
			int old_ch = sh - old_t - old_b;
			if (old_cw < 1)
				old_cw = 1;
			if (old_ch < 1)
				old_ch = 1;
			int desired_w = old_cw + wp->shadow_left + wp->shadow_right;
			int desired_h = old_ch + wp->shadow_top + wp->shadow_bottom;
			if (desired_w != sw || desired_h != sh) {
				dtk_gdk_surface_configure(surface, desired_w, desired_h);
				sw = desired_w;
				sh = desired_h;
			}
		}
	}
	if (!wp->maximized && !wp->fullscreen && !wp->tiled &&
	    (wp->default_width <= 0 || wp->default_height <= 0)) {
		int cw = 0, ch = 0;
		gtk_window_compute_size(window, &cw, &ch);
		int desired_w = cw + wp->shadow_left + wp->shadow_right;
		int desired_h = ch + wp->shadow_top + wp->shadow_bottom;
		if (desired_w < 1)
			desired_w = 1;
		if (desired_h < 1)
			desired_h = 1;
		if (desired_w != sw || desired_h != sh) {
			dtk_gdk_surface_configure(surface, desired_w, desired_h);
			sw = desired_w;
			sh = desired_h;
		}
	}
	int content_w = sw;
	int content_h = sh;
	if (wp->csd_active) {
		content_w = sw - wp->shadow_left - wp->shadow_right;
		content_h = sh - wp->shadow_top - wp->shadow_bottom;
		if (content_w < 1)
			content_w = 1;
		if (content_h < 1)
			content_h = 1;
	}
	window_update_compact(window, content_w, content_h);
	GdkRectangle alloc = GDK_RECTANGLE_INIT(wp->csd_active ? wp->shadow_left : 0,
						wp->csd_active ? wp->shadow_top : 0,
						content_w, content_h);
	gtk_widget_size_allocate(GTK_WIDGET(window), &alloc, -1);
	/* Damage only the old/new rectangles of widgets whose absolute
	 * allocation changed.  A relayout that keeps every allocation stable
	 * (e.g. a hover state repaint) does not force a full-window redraw;
	 * the widget's own queue_draw damage is used instead. */
	guint idx = 0;
	gboolean mismatch = FALSE;
	diff_alloc_snapshot(GTK_WIDGET(window), old_allocs, &idx, surface, &mismatch);
	g_array_free(old_allocs, TRUE);
	if (mismatch) {
		GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, sw, sh);
		dtk_gdk_surface_add_damage(surface, &full);
	}
	/* Position/allocate overlays (modal sheets, popovers, tooltips) in
	 * the root overlay manager. */
	if (wp->overlay)
		dtk_overlay_host_layout(wp->overlay, content_w, content_h);
	wp->layout_dirty = FALSE;
	if (!dtk_region_is_empty(&surface->damage))
		wp->needs_paint = TRUE;
	int scale = gdk_surface_get_scale_factor(surface);
	dtk_gsk_renderer_set_viewport(wp->renderer, sw, sh, scale);
	window_sync_session(window, sw, sh, scale);
	wp->in_layout = FALSE;
}

void dtk_window_paint(GtkWindow *window)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed || !wp->surface || !wp->renderer || !wp->needs_paint)
		return;
	DTK_PROFILER_SCOPE("GTK", "frame.paint", "paint frame");
	GdkSurface *surface = wp->surface;
	int sw = gdk_surface_get_width(surface);
	int sh = gdk_surface_get_height(surface);
	if (sw <= 0 || sh <= 0) {
		wp->needs_paint = FALSE;
		return;
	}
	wp->needs_paint = FALSE;
	int scale = gdk_surface_get_scale_factor(surface);
	if (dtk_region_is_empty(&surface->damage)) {
		GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, sw, sh);
		dtk_gdk_surface_add_damage(surface, &full);
	}
	gboolean full_damage = surface->damage.n_rects == 1 &&
			       surface->damage.rects[0].x == 0 &&
			       surface->damage.rects[0].y == 0 &&
			       surface->damage.rects[0].width >= sw &&
			       surface->damage.rects[0].height >= sh;
#ifdef DTK_ENABLE_SYSPROF
	if (DTK_PROFILER_IS_ACTIVE()) {
		guint64 damage_px = 0;
		for (guint i = 0; i < surface->damage.n_rects; i++) {
			const DtkRect *r = &surface->damage.rects[i];
			if (r->width > 0 && r->height > 0)
				damage_px += (guint64)r->width * (guint64)r->height;
		}
		DTK_PROFILER_COUNTER_ENSURE(dtk_gtk_frames_counter, "GTK", "frames",
					    "cumulative painted frames");
		DTK_PROFILER_COUNTER_ENSURE(dtk_gtk_damage_pixels_counter, "GTK",
					    "damage_pixels",
					    "cumulative presented damage pixels");
		DTK_PROFILER_COUNTER_ENSURE(dtk_gtk_damage_rects_counter, "GTK",
					    "damage_rects",
					    "cumulative damage rectangles");
		DTK_PROFILER_COUNTER_ADD(dtk_gtk_frames_counter, 1);
		DTK_PROFILER_COUNTER_ADD(dtk_gtk_damage_pixels_counter,
					 (int64_t)damage_px);
		DTK_PROFILER_COUNTER_ADD(dtk_gtk_damage_rects_counter,
					 (int64_t)surface->damage.n_rects);
		DTK_PROFILER_MARKF("GTK", "frame.damage",
				   "rects=%u pixels=%" PRIu64 " full=%d size=%dx%d",
				   surface->damage.n_rects, damage_px, full_damage ? 1 : 0,
				   sw, sh);
	}
#endif
	if (!wp->session && !window_ensure_session(window)) {
		wp->needs_paint = FALSE;
		return;
	}
	window_sync_session(window, sw, sh, scale);
	if (dtk_renderer_session_get_state(wp->session) ==
	    DTK_RENDERER_STATE_DISCONNECTED) {
		/* Presentation is skipped while the compositor connection is
		 * gone; widget state and surface damage are retained and a full
		 * redraw is requested on restore. */
		return;
	}
	GdkDisplay *display = surface->display;
	const DtkGdkBackend *backend = display ? display->backend : NULL;
	WindowFrame ctx = { 0 };
	DtkPaintSurface *direct = NULL;
	gboolean direct_preserve = FALSE;
	if (backend && backend->surface_acquire_direct && backend->surface_commit_direct) {
		DTK_PROFILER_SCOPE_DECL(acquire_scope) = { 0 };
		DTK_PROFILER_SCOPE_BEGINF(acquire_scope, "GDK", "buffer.acquire",
					  "direct size=%dx%d scale=%d", sw, sh, scale);
		direct = backend->surface_acquire_direct(surface, sw, sh, scale,
							 &direct_preserve);
		DTK_PROFILER_SCOPE_END(acquire_scope);
		if (direct) {
			DTK_PROFILER_COUNTER_ENSURE(dtk_gtk_buffers_acquired_counter,
						    "GDK", "buffer_acquires",
						    "cumulative direct buffer acquires");
			DTK_PROFILER_COUNTER_ADD(dtk_gtk_buffers_acquired_counter, 1);
		}
		if (direct &&
		    !dtk_gsk_renderer_set_direct_target(wp->renderer, direct, sw, sh, scale,
							direct_preserve)) {
			if (backend->surface_cancel_direct)
				backend->surface_cancel_direct(surface);
			direct = NULL;
			direct_preserve = FALSE;
		}
	}
	if (!direct)
		dtk_gsk_renderer_set_viewport(wp->renderer, sw, sh, scale);
	gboolean session_full = dtk_renderer_session_needs_full_redraw(wp->session);
	gboolean renderer_content = dtk_gsk_renderer_has_content(wp->renderer);
	gboolean session_content = dtk_renderer_session_has_content(wp->session);
	gboolean partial = direct ? (direct_preserve && !full_damage && !session_full)
				  : (!full_damage && !session_full &&
				     renderer_content && session_content);
	ctx.direct = direct;
	ctx.direct_active = direct != NULL;
	{
		DTK_PROFILER_SCOPE_DECL(snapshot_scope);
		DTK_PROFILER_SCOPE_BEGIN(snapshot_scope, "GTK", "frame.snapshot",
					 "snapshot widget tree");
		dtk_widget_set_snapshot_damage(partial ? &surface->damage : NULL);
		GtkSnapshot *snapshot = gtk_snapshot_new();
		dtk_widget_snapshot(GTK_WIDGET(window), snapshot);
		GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
		dtk_widget_set_snapshot_damage(NULL);
		DTK_PROFILER_SCOPE_END(snapshot_scope);
		ctx.root = node;
		wp->frame_ctx = &ctx;
		GError *error = NULL;
		gboolean ok = dtk_renderer_session_render(wp->session, node,
							  partial ? &surface->damage : NULL,
							  &error);
		wp->frame_ctx = NULL;
		ctx.root = NULL;
		gsk_render_node_unref(node);
		if (!ok) {
			g_warning("gtk_window: renderer failed to present frame: %s",
				  error ? error->message : "unknown error");
			g_clear_error(&error);
			if (ctx.direct_active && backend &&
			    backend->surface_cancel_direct) {
				backend->surface_cancel_direct(surface);
				dtk_gsk_renderer_detach_external_target(wp->renderer);
			}
		}
	}
}

static void on_clock_layout(GdkFrameClock *clock, gpointer user_data)
{
	(void)clock;
	dtk_window_layout(GTK_WINDOW(user_data));
}

static void on_clock_paint(GdkFrameClock *clock, gpointer user_data)
{
	(void)clock;
	dtk_window_paint(GTK_WINDOW(user_data));
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void gtk_window_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	GtkWindow *window = GTK_WINDOW(object);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	switch (prop_id) {
	case PROP_WINDOW_TITLE:
		gtk_window_set_title(window, g_value_get_string(value));
		break;
	case PROP_WINDOW_DEFAULT_WIDTH:
		gtk_window_set_default_size(window, g_value_get_int(value), wp->default_height);
		break;
	case PROP_WINDOW_DEFAULT_HEIGHT:
		gtk_window_set_default_size(window, wp->default_width, g_value_get_int(value));
		break;
	case PROP_WINDOW_CHILD:
		gtk_window_set_child(window, g_value_get_object(value));
		break;
	case PROP_WINDOW_RESIZABLE:
		gtk_window_set_resizable(window, g_value_get_boolean(value));
		break;
	case PROP_WINDOW_DELETABLE:
		gtk_window_set_deletable(window, g_value_get_boolean(value));
		break;
	case PROP_WINDOW_DECORATED:
		gtk_window_set_decorated(window, g_value_get_boolean(value));
		break;
	case PROP_WINDOW_MODAL:
		gtk_window_set_modal(window, g_value_get_boolean(value));
		break;
	case PROP_WINDOW_HIDE_ON_CLOSE:
		gtk_window_set_hide_on_close(window, g_value_get_boolean(value));
		break;
	case PROP_WINDOW_APPLICATION:
		gtk_window_set_application(window, g_value_get_pointer(value));
		break;
	case PROP_WINDOW_MAXIMIZED:
		if (g_value_get_boolean(value))
			gtk_window_maximize(window);
		else
			gtk_window_unmaximize(window);
		break;
	case PROP_WINDOW_FULLSCREENED:
		if (g_value_get_boolean(value))
			gtk_window_fullscreen(window);
		else
			gtk_window_unfullscreen(window);
		break;
	case PROP_WINDOW_ICON_NAME:
		gtk_window_set_icon_name(window, g_value_get_string(value));
		break;
	case PROP_WINDOW_IS_ACTIVE:
		break;
	default:
		G_OBJECT_CLASS(gtk_window_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_window_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	GtkWindow *window = GTK_WINDOW(object);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	switch (prop_id) {
	case PROP_WINDOW_TITLE:
		g_value_set_string(value, wp->title);
		break;
	case PROP_WINDOW_DEFAULT_WIDTH:
		g_value_set_int(value, wp->default_width);
		break;
	case PROP_WINDOW_DEFAULT_HEIGHT:
		g_value_set_int(value, wp->default_height);
		break;
	case PROP_WINDOW_CHILD:
		g_value_set_object(value, wp->child);
		break;
	case PROP_WINDOW_RESIZABLE:
		g_value_set_boolean(value, wp->resizable);
		break;
	case PROP_WINDOW_DELETABLE:
		g_value_set_boolean(value, wp->deletable);
		break;
	case PROP_WINDOW_DECORATED:
		g_value_set_boolean(value, wp->decorated);
		break;
	case PROP_WINDOW_MODAL:
		g_value_set_boolean(value, wp->modal);
		break;
	case PROP_WINDOW_HIDE_ON_CLOSE:
		g_value_set_boolean(value, wp->hide_on_close);
		break;
	case PROP_WINDOW_APPLICATION:
		g_value_set_pointer(value, wp->application);
		break;
	case PROP_WINDOW_MAXIMIZED:
		g_value_set_boolean(value, gtk_window_is_maximized(window));
		break;
	case PROP_WINDOW_FULLSCREENED:
		g_value_set_boolean(value, wp->fullscreen);
		break;
	case PROP_WINDOW_ICON_NAME:
		g_value_set_string(value, wp->icon_name);
		break;
	case PROP_WINDOW_IS_ACTIVE:
		g_value_set_boolean(value, gtk_window_is_active(window));
		break;
	default:
		G_OBJECT_CLASS(gtk_window_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Widget vfuncs                                                       */
/* ------------------------------------------------------------------ */

static void gtk_window_realize(GtkWidget *widget)
{
	GtkWindow *window = GTK_WINDOW(widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->surface)
		return;
	GdkDisplay *display = gdk_display_get_default();
	if (!display)
		display = gdk_display_open(NULL);
	if (!display) {
		g_warning("gtk_window_realize: no GDK display available");
		return;
	}
	wp->display = display;
	/* DRM/recovery is always content-only opaque: no CSD and no shadow
	 * margins, regardless of the decorated property. */
	if (display->backend && g_strcmp0(display->backend->name, "drm") == 0)
		wp->decorated = FALSE;
	window_sync_csd(window, NULL, NULL, NULL, NULL);
	int w = 0, h = 0;
	gtk_window_compute_size(window, &w, &h);
	int surface_w = w + (wp->csd_active ? wp->shadow_left + wp->shadow_right : 0);
	int surface_h = h + (wp->csd_active ? wp->shadow_top + wp->shadow_bottom : 0);
	if (surface_w < 1)
		surface_w = 1;
	if (surface_h < 1)
		surface_h = 1;
	GdkSurface *surface = gdk_surface_new_toplevel(display);
	if (!surface)
		return;
	dtk_gdk_surface_configure(surface, surface_w, surface_h);
	wp->surface = surface;
	dtk_gdk_surface_set_csd_geometry(surface, wp->csd_active, wp->shadow_left,
					 wp->shadow_top, wp->shadow_right,
					 wp->shadow_bottom, wp->csd_radius);
	dtk_gtk_install_event_handler(display);

	GskRenderer *renderer = gsk_renderer_new_for_surface(surface);
	GError *error = NULL;
	if (!gsk_renderer_realize(renderer, surface, &error)) {
		g_warning("gtk_window_realize: failed to realize renderer: %s",
			  error ? error->message : "unknown error");
		g_clear_error(&error);
	}
	wp->renderer = renderer;
	dtk_gdk_surface_set_renderer(surface, renderer);
	if (display->backend && display->backend->surface_acquire_direct &&
	    display->backend->surface_commit_direct)
		dtk_gsk_renderer_set_direct_capable(renderer, TRUE);
	dtk_gsk_renderer_set_viewport(renderer, surface_w, surface_h,
				      gdk_surface_get_scale_factor(surface));
	if (!window_ensure_session(window))
		g_warning("gtk_window_realize: failed to start renderer session");
	gdk_toplevel_set_title(GDK_TOPLEVEL(surface), wp->title ? wp->title : "");
	gdk_toplevel_set_resizable(GDK_TOPLEVEL(surface), wp->resizable);
	gdk_toplevel_set_decorated(GDK_TOPLEVEL(surface), wp->decorated);
	gdk_toplevel_set_modal(GDK_TOPLEVEL(surface), wp->modal);

	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	wp->clock_layout_handler =
		g_signal_connect(clock, "layout", G_CALLBACK(on_clock_layout), window);
	wp->clock_paint_handler =
		g_signal_connect(clock, "paint", G_CALLBACK(on_clock_paint), window);
	dtk_native_register(GTK_NATIVE(window), surface);
	if (!g_slist_find(window_list, window))
		window_list = g_slist_prepend(window_list, window);
	wp->layout_dirty = TRUE;
	wp->needs_paint = TRUE;
	wp->csd_syncing = FALSE;
}

static void gtk_window_unrealize(GtkWidget *widget)
{
	GtkWindow *window = GTK_WINDOW(widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->surface) {
		dtk_native_unregister(GTK_NATIVE(window), wp->surface);
		GdkFrameClock *clock = gdk_surface_get_frame_clock(wp->surface);
		if (clock) {
			if (wp->clock_layout_handler)
				g_signal_handler_disconnect(clock, wp->clock_layout_handler);
			if (wp->clock_paint_handler)
				g_signal_handler_disconnect(clock, wp->clock_paint_handler);
		}
		wp->clock_layout_handler = 0;
		wp->clock_paint_handler = 0;
		window_free_session(window);
		dtk_gdk_surface_set_renderer(wp->surface, NULL);
		gdk_surface_destroy(wp->surface);
		g_object_unref(wp->surface);
		wp->surface = NULL;
	}
	window_free_session(window);
	g_clear_object(&wp->renderer);
	wp->display = NULL;
	if (wp->overlay)
		dtk_overlay_host_unrealize(wp->overlay);
	window_list = g_slist_remove(window_list, window);
	wp->layout_dirty = TRUE;
	wp->needs_paint = TRUE;
}

static void gtk_window_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(widget));
	int min = 0, nat = 0;
	int min_b = -1, nat_b = -1;
	if (wp->child && gtk_widget_should_layout(wp->child))
		gtk_widget_measure(wp->child, orientation, for_size, &min, &nat, &min_b,
				   &nat_b);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = style->padding_left + style->padding_right;
		floor_size = style->min_width;
	} else {
		pad = style->padding_top + style->padding_bottom;
		floor_size = style->min_height;
	}
	min += pad;
	nat += pad;
	if (min < floor_size)
		min = floor_size;
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = min_b;
	if (natural_baseline)
		*natural_baseline = nat_b;
}

static gboolean gtk_window_contains(GtkWidget *widget, double x, double y)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(widget));
	if (!wp->csd_active || wp->csd_radius <= 0)
		return TRUE;
	double w = (double)gtk_widget_get_width(widget);
	double h = (double)gtk_widget_get_height(widget);
	double r = (double)wp->csd_radius;
	if (r * 2.0 > w)
		r = w * 0.5;
	if (r * 2.0 > h)
		r = h * 0.5;
	if (r <= 0.0)
		return TRUE;
	double dx = 0.0, dy = 0.0;
	if (x < r && y < r) {
		dx = r - x;
		dy = r - y;
	} else if (x > w - r && y < r) {
		dx = x - (w - r);
		dy = r - y;
	} else if (x < r && y > h - r) {
		dx = r - x;
		dy = y - (h - r);
	} else if (x > w - r && y > h - r) {
		dx = x - (w - r);
		dy = y - (h - r);
	} else {
		return TRUE;
	}
	return dx * dx + dy * dy <= r * r;
}

static void gtk_window_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(widget));
	if (wp->child && gtk_widget_should_layout(wp->child)) {
		const DtkCssStyle *style = dtk_widget_get_css_style(widget);
		int cw = width - style->padding_left - style->padding_right;
		int ch = height - style->padding_top - style->padding_bottom;
		if (cw < 0)
			cw = 0;
		if (ch < 0)
			ch = 0;
		dtk_widget_layout_child(widget, wp->child, style->padding_left,
					style->padding_top, cw, ch, -1);
	}
}

static void window_draw_csd_outline(GtkSnapshot *snapshot, const DtkCssStyle *style,
				    float w, float h, float radius)
{
	if (!style || style->outline_width <= 0 || style->outline_color == 0 ||
	    w <= 0.0f || h <= 0.0f)
		return;
	float off = (float)style->outline_offset;
	float ox = -off;
	float oy = -off;
	float ow = w + 2.0f * off;
	float oh = h + 2.0f * off;
	float orad = radius + (off > 0.0f ? off : 0.0f);
	float t = (float)style->outline_width;
	if (ow <= 0.0f || oh <= 0.0f)
		return;
	if (t > ow * 0.5f)
		t = ow * 0.5f;
	if (t > oh * 0.5f)
		t = oh * 0.5f;
	GdkRGBA c = dtk_rgba_from_argb(style->outline_color);
	GskRoundedRect outer = GSK_ROUNDED_RECT_INIT(ox, oy, ow, oh);
	GskRoundedRect rrect = outer;
	graphene_size_t corner = GRAPHENE_SIZE_INIT(orad, orad);
	rrect.corner[0] = rrect.corner[1] = rrect.corner[2] = rrect.corner[3] =
		(graphene_size_t)corner;
	gtk_snapshot_push_rounded_clip(snapshot, &rrect);
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(ox, oy, ow, t));
	gtk_snapshot_append_color(snapshot, &c,
				  &GRAPHENE_RECT_INIT(ox, oy + oh - t, ow, t));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(ox, oy, t, oh));
	gtk_snapshot_append_color(snapshot, &c,
				  &GRAPHENE_RECT_INIT(ox + ow - t, oy, t, oh));
	gtk_snapshot_pop(snapshot);
}

static void gtk_window_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	float opacity = style->opacity;
	if (opacity <= 0.0f)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(widget));
	if (opacity < 1.0f)
		gtk_snapshot_push_opacity(snapshot, opacity);
	float win_w = (float)gtk_widget_get_width(widget);
	float win_h = (float)gtk_widget_get_height(widget);
	if (wp->csd_active) {
		float radius = style->radius > 0.0f ? style->radius : 0.0f;
		float ox = (float)wp->shadow_left;
		float oy = (float)wp->shadow_top;
		gtk_snapshot_save(snapshot);
		gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(ox, oy));
		dtk_widget_paint_background_ex(widget, snapshot, 0.0f, FALSE);
		if (win_w > 0.0f && win_h > 0.0f) {
			GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(0.0f, 0.0f, win_w, win_h);
			graphene_size_t corner = GRAPHENE_SIZE_INIT(radius, radius);
			clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
				(graphene_size_t)corner;
			gtk_snapshot_push_rounded_clip(snapshot, &clip);
			dtk_widget_snapshot_children(widget, snapshot);
			gtk_snapshot_pop(snapshot);
			window_draw_csd_outline(snapshot, style, win_w, win_h, radius);
		}
		gtk_snapshot_restore(snapshot);
		if (wp->overlay && win_w > 0.0f && win_h > 0.0f) {
			GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(ox, oy, win_w, win_h);
			graphene_size_t corner = GRAPHENE_SIZE_INIT(radius, radius);
			clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
				(graphene_size_t)corner;
			gtk_snapshot_save(snapshot);
			gtk_snapshot_push_rounded_clip(snapshot, &clip);
			dtk_overlay_host_snapshot(wp->overlay, snapshot);
			gtk_snapshot_pop(snapshot);
			gtk_snapshot_restore(snapshot);
		}
	} else {
		dtk_widget_paint_background(widget, snapshot, 0.0f);
		dtk_widget_snapshot_children(widget, snapshot);
		if (wp->overlay)
			dtk_overlay_host_snapshot(wp->overlay, snapshot);
	}
	if (opacity < 1.0f)
		gtk_snapshot_pop(snapshot);
}

static void gtk_window_dispose(GObject *object)
{
	GtkWindow *window = GTK_WINDOW(object);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (gtk_widget_get_realized(GTK_WIDGET(window)))
		gtk_widget_unrealize(GTK_WIDGET(window));
	if (wp->overlay)
		dtk_overlay_host_clear(wp->overlay);
	if (wp->child) {
		GtkWidget *child = wp->child;
		wp->child = NULL;
		gtk_widget_unparent(child);
	}
	window_list = g_slist_remove(window_list, window);
	G_OBJECT_CLASS(gtk_window_parent_class)->dispose(object);
}

static void gtk_window_finalize(GObject *object)
{
	GtkWindow *window = GTK_WINDOW(object);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	g_free(wp->title);
	g_free(wp->icon_name);
	dtk_region_free(&wp->damage);
	if (wp->layout)
		gdk_toplevel_layout_unref(wp->layout);
	window_free_session(window);
	if (wp->overlay)
		dtk_overlay_host_free(wp->overlay);
	wp->overlay = NULL;
	G_OBJECT_CLASS(gtk_window_parent_class)->finalize(object);
}

static void gtk_window_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(widget));
	if (wp->child) {
		if (dtk_widget_compute_expand(wp->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(wp->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void window_action_close(GtkWidget *widget, const char *action_name,
				GVariant *parameter)
{
	(void)action_name;
	(void)parameter;
	gtk_window_close(GTK_WINDOW(widget));
}

static void window_action_minimize(GtkWidget *widget, const char *action_name,
				   GVariant *parameter)
{
	(void)action_name;
	(void)parameter;
	GtkWindow *window = GTK_WINDOW(widget);
	GdkSurface *surface = dtk_window_get_surface(window);
	if (surface && GDK_IS_SURFACE(surface) && !gdk_surface_is_destroyed(surface))
		gdk_toplevel_minimize(GDK_TOPLEVEL(surface));
}

static void window_action_toggle_maximized(GtkWidget *widget, const char *action_name,
					   GVariant *parameter)
{
	(void)action_name;
	(void)parameter;
	dtk_window_toggle_maximize(GTK_WINDOW(widget));
}

static void gtk_window_map(GtkWidget *widget)
{
	GtkWindow *window = GTK_WINDOW(widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->session && dtk_renderer_session_has_content(wp->session))
		dtk_renderer_session_request_full_redraw(wp->session);
	if (wp->session && !dtk_renderer_session_has_content(wp->session) &&
	    !dtk_renderer_session_needs_full_redraw(wp->session))
		dtk_renderer_session_discard_frame(wp->session);
}

static void gtk_window_unmap(GtkWidget *widget)
{
	GtkWindow *window = GTK_WINDOW(widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->renderer)
		dtk_gsk_renderer_detach_external_target(wp->renderer);
	if (wp->session)
		dtk_renderer_session_discard_frame(wp->session);
}

static gboolean gtk_window_default_close_request(GtkWindow *window) { (void)window; return FALSE; }
static void gtk_window_default_force_close(GtkWindow *window) { (void)window; }

static void gtk_window_class_init(GtkWindowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_window_set_property;
	object_class->get_property = gtk_window_get_property;
	object_class->dispose = gtk_window_dispose;
	object_class->finalize = gtk_window_finalize;
	klass->close_request = gtk_window_default_close_request;
	klass->force_close = gtk_window_default_force_close;
	widget_class->realize = gtk_window_realize;
	widget_class->unrealize = gtk_window_unrealize;
	widget_class->map = gtk_window_map;
	widget_class->unmap = gtk_window_unmap;
	widget_class->measure = gtk_window_measure;
	widget_class->size_allocate = gtk_window_size_allocate;
	widget_class->snapshot = gtk_window_snapshot;
	widget_class->compute_expand = gtk_window_compute_expand;
	widget_class->contains = gtk_window_contains;
	gtk_widget_class_set_css_name(widget_class, "window");
	gtk_widget_class_set_accessible_role(widget_class, GTK_ACCESSIBLE_ROLE_WINDOW);
	gtk_widget_class_install_action(widget_class, "window.close", NULL,
					window_action_close);
	gtk_widget_class_install_action(widget_class, "window.minimize", NULL,
					window_action_minimize);
	gtk_widget_class_install_action(widget_class, "window.toggle-maximized", NULL,
					window_action_toggle_maximized);

	window_props[PROP_WINDOW_TITLE] = g_param_spec_string("title", "Title", "Window title",
							      NULL, G_PARAM_READWRITE);
	window_props[PROP_WINDOW_DEFAULT_WIDTH] =
		g_param_spec_int("default-width", "Default width", "Default width", -1, 100000, 0,
				 G_PARAM_READWRITE);
	window_props[PROP_WINDOW_DEFAULT_HEIGHT] =
		g_param_spec_int("default-height", "Default height", "Default height", -1, 100000,
				 0, G_PARAM_READWRITE);
	window_props[PROP_WINDOW_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	window_props[PROP_WINDOW_RESIZABLE] = g_param_spec_boolean("resizable", "Resizable",
								   "Resizable", TRUE,
								   G_PARAM_READWRITE);
	window_props[PROP_WINDOW_DELETABLE] = g_param_spec_boolean("deletable", "Deletable",
								   "Deletable", TRUE,
								   G_PARAM_READWRITE);
	window_props[PROP_WINDOW_DECORATED] = g_param_spec_boolean("decorated", "Decorated",
								   "Decorated", TRUE,
								   G_PARAM_READWRITE);
	window_props[PROP_WINDOW_MODAL] = g_param_spec_boolean("modal", "Modal", "Modal", FALSE,
							       G_PARAM_READWRITE);
	window_props[PROP_WINDOW_HIDE_ON_CLOSE] =
		g_param_spec_boolean("hide-on-close", "Hide on close", "Hide on close", FALSE,
				     G_PARAM_READWRITE);
	window_props[PROP_WINDOW_MAXIMIZED] = g_param_spec_boolean(
		"maximized", "Maximized", "Whether the window is maximized", FALSE,
		G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	window_props[PROP_WINDOW_FULLSCREENED] = g_param_spec_boolean(
		"fullscreened", "Fullscreened", "Whether the window is fullscreen", FALSE,
		G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	window_props[PROP_WINDOW_IS_ACTIVE] = g_param_spec_boolean(
		"is-active", "Is active", "Whether the window is active", FALSE,
		G_PARAM_READABLE);
	window_props[PROP_WINDOW_APPLICATION] = g_param_spec_pointer("application", "Application",
								     "Application pointer",
								     G_PARAM_READWRITE);
	window_props[PROP_WINDOW_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, PROP_WINDOW_LAST, window_props);

	window_signals[SIG_CLOSE_REQUEST] =
		g_signal_new("close-request", GTK_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
			     (guint)G_STRUCT_OFFSET(GtkWindowClass, close_request), NULL, NULL,
			     NULL, G_TYPE_BOOLEAN, 0);
	window_signals[SIG_FORCE_CLOSE] =
		g_signal_new("force-close", GTK_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
			     (guint)G_STRUCT_OFFSET(GtkWindowClass, force_close), NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
}

static void gtk_window_init(GtkWindow *self)
{
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(GTK_WIDGET(self));
	GtkWindowPrivate *wp = dtk_window_get_priv(self);
	/* Toplevels start hidden; gtk_window_present() shows them. */
	wpriv->flags &= ~DTK_WIDGET_FLAG_VISIBLE;
	wp->resizable = TRUE;
	wp->deletable = TRUE;
	wp->decorated = TRUE;
	wp->modal = FALSE;
	wp->focus_visible = TRUE;
	wp->auto_compact_enabled = TRUE;
	wp->overlay = dtk_overlay_host_new(GTK_WIDGET(self));
	wp->layout_dirty = TRUE;
	wp->needs_paint = TRUE;
}

/* ------------------------------------------------------------------ */
/* GtkRoot / GtkNative interface implementations                       */
/* ------------------------------------------------------------------ */

static GdkSurface *gtk_window_native_get_surface_iface(GtkNative *self)
{
	if (!self || !GTK_IS_WINDOW(self))
		return NULL;
	return dtk_window_get_priv(GTK_WINDOW(self))->surface;
}

static GskRenderer *gtk_window_native_get_renderer_iface(GtkNative *self)
{
	if (!self || !GTK_IS_WINDOW(self))
		return NULL;
	return dtk_window_get_priv(GTK_WINDOW(self))->renderer;
}

static void gtk_window_native_get_surface_transform_iface(GtkNative *self, double *x, double *y)
{
	double dx = 0.0, dy = 0.0;
	if (self && GTK_IS_WINDOW(self)) {
		GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(self));
		if (wp->csd_active) {
			dx = (double)wp->shadow_left;
			dy = (double)wp->shadow_top;
		}
	}
	if (x)
		*x = dx;
	if (y)
		*y = dy;
}

static void gtk_window_native_layout_iface(GtkNative *self, int width, int height)
{
	(void)self;
	(void)width;
	(void)height;
}

static GdkDisplay *gtk_window_root_get_display_iface(GtkRoot *self)
{
	if (!self || !GTK_IS_WINDOW(self))
		return gdk_display_get_default();
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(self));
	if (wp->surface)
		return gdk_surface_get_display(wp->surface);
	return wp->display ? wp->display : gdk_display_get_default();
}

static GtkWidget *gtk_window_root_get_focus_iface(GtkRoot *self)
{
	if (!self || !GTK_IS_WINDOW(self))
		return NULL;
	return dtk_window_get_priv(GTK_WINDOW(self))->focus_widget;
}

static void gtk_window_root_set_focus_iface(GtkRoot *self, GtkWidget *focus)
{
	if (self && GTK_IS_WINDOW(self))
		gtk_window_set_focus(GTK_WINDOW(self), focus);
}

static void gtk_window_native_iface_init(GtkNativeInterface *iface)
{
	iface->get_surface = gtk_window_native_get_surface_iface;
	iface->get_renderer = gtk_window_native_get_renderer_iface;
	iface->get_surface_transform = gtk_window_native_get_surface_transform_iface;
	iface->layout = gtk_window_native_layout_iface;
}

static void gtk_window_root_iface_init(GtkRootInterface *iface)
{
	iface->get_display = gtk_window_root_get_display_iface;
	iface->get_focus = gtk_window_root_get_focus_iface;
	iface->set_focus = gtk_window_root_set_focus_iface;
}

DtkOverlayHost *dtk_window_get_overlay(GtkWindow *window)
{
	if (!window || !GTK_IS_WINDOW(window))
		return NULL;
	return dtk_window_get_priv(window)->overlay;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_window_new(void)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_WINDOW, NULL);
	/* GTK4 toplevels are returned non-floating with one caller reference. */
	g_object_ref_sink(widget);
	return widget;
}

void gtk_window_set_title(GtkWindow *window, const char *title)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (g_strcmp0(wp->title, title) == 0)
		return;
	g_free(wp->title);
	wp->title = g_strdup(title);
	if (wp->surface)
		gdk_toplevel_set_title(GDK_TOPLEVEL(wp->surface), wp->title ? wp->title : "");
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_TITLE]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
	gtk_widget_queue_resize(GTK_WIDGET(window));
}

const char *gtk_window_get_title(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return dtk_window_get_priv(window)->title;
}

void gtk_window_set_icon_name(GtkWindow *window, const char *name)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (g_strcmp0(wp->icon_name, name) == 0)
		return;
	g_free(wp->icon_name);
	wp->icon_name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_ICON_NAME]);
}

const char *gtk_window_get_icon_name(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return dtk_window_get_priv(window)->icon_name;
}

void gtk_window_set_default_size(GtkWindow *window, int width, int height)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	wp->default_width = width > 0 ? width : 0;
	wp->default_height = height > 0 ? height : 0;
	if (wp->surface && !wp->destroyed) {
		int cw = 0, ch = 0;
		gtk_window_compute_size(window, &cw, &ch);
		int sw = cw + (wp->csd_active ? wp->shadow_left + wp->shadow_right : 0);
		int sh = ch + (wp->csd_active ? wp->shadow_top + wp->shadow_bottom : 0);
		if (sw < 1)
			sw = 1;
		if (sh < 1)
			sh = 1;
		if (((!wp->maximized && !wp->fullscreen && !wp->tiled) ||
		     !window_backend_is(window, "wayland")) &&
		    dtk_gdk_surface_configure(wp->surface, sw, sh)) {
			GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, sw, sh);
			dtk_gdk_surface_add_damage(wp->surface, &full);
			wp->layout_dirty = TRUE;
			wp->needs_paint = TRUE;
			gdk_surface_request_layout(wp->surface);
		}
	}
}

void gtk_window_get_default_size(GtkWindow *window, int *width, int *height)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (width)
		*width = wp->default_width;
	if (height)
		*height = wp->default_height;
}

void gtk_window_set_child(GtkWindow *window, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->child == child)
		return;
	if (wp->child) {
		GtkWidget *old = wp->child;
		wp->child = NULL;
		gtk_widget_unparent(old);
	}
	wp->child = child;
	if (child)
		gtk_widget_set_parent(child, GTK_WIDGET(window));
	gtk_widget_queue_resize(GTK_WIDGET(window));
	gtk_widget_queue_draw(GTK_WIDGET(window));
}

GtkWidget *gtk_window_get_child(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return dtk_window_get_priv(window)->child;
}

void dtk_window_set_application_internal(GtkWindow *window, GtkApplication *application)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->application == application)
		return;
	wp->application = application;
	dtk_widget_action_context_changed(GTK_WIDGET(window));
}

void gtk_window_set_application(GtkWindow *window, GtkApplication *application)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->application == application)
		return;
	if (wp->application)
		gtk_application_remove_window(wp->application, window);
	dtk_window_set_application_internal(window, application);
	if (wp->application)
		gtk_application_add_window(wp->application, window);
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_APPLICATION]);
}

GtkApplication *gtk_window_get_application(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return dtk_window_get_priv(window)->application;
}

void gtk_window_present(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed)
		return;
	GtkWidget *widget = GTK_WIDGET(window);
	gtk_widget_set_visible(widget, TRUE);
	if (!gtk_widget_get_realized(widget)) {
		gtk_widget_realize(widget);
		gtk_widget_map(widget);
	} else {
		gtk_widget_map(widget);
	}
	if (!wp->surface)
		return;
	gdk_toplevel_set_title(GDK_TOPLEVEL(wp->surface), wp->title ? wp->title : "");
	if (!wp->layout)
		wp->layout = gdk_toplevel_layout_new();
	gdk_toplevel_layout_set_resizable(wp->layout, wp->resizable);
	gdk_toplevel_layout_set_maximized(wp->layout, wp->maximized);
	gdk_toplevel_layout_set_fullscreen(wp->layout, wp->fullscreen, NULL);
	gdk_toplevel_present(GDK_TOPLEVEL(wp->surface), wp->layout);
	wp->layout_dirty = TRUE;
	wp->needs_paint = TRUE;
	GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, gdk_surface_get_width(wp->surface),
					       gdk_surface_get_height(wp->surface));
	dtk_gdk_surface_add_damage(wp->surface, &full);
	gdk_surface_request_layout(wp->surface);
	gdk_surface_queue_render(wp->surface);
	if (wp->display)
		gdk_display_flush(wp->display);
}

void gtk_window_present_with_time(GtkWindow *window, guint32 timestamp)
{
	(void)timestamp;
	gtk_window_present(window);
}

void gtk_window_destroy(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed)
		return;
	wp->destroyed = TRUE;
	GtkWidget *widget = GTK_WIDGET(window);
	g_signal_emit_by_name(widget, "destroy");
	if (wp->overlay)
		dtk_overlay_host_clear(wp->overlay);
	gtk_widget_set_visible(widget, FALSE);
	if (gtk_widget_get_realized(widget))
		gtk_widget_unrealize(widget);
	if (wp->child) {
		GtkWidget *child = wp->child;
		wp->child = NULL;
		gtk_widget_unparent(child);
	}
	wp->focus_widget = NULL;
	/* Like GTK4, destroy drops the reference returned by gtk_window_new(). */
	g_object_unref(window);
}

void gtk_window_close(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_object_ref(window);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed) {
		g_object_unref(window);
		return;
	}
	gboolean has_handler = g_signal_has_handler_pending(G_OBJECT(window),
							      window_signals[SIG_CLOSE_REQUEST], 0,
							      TRUE);
	gboolean handled = FALSE;
	g_signal_emit(window, window_signals[SIG_CLOSE_REQUEST], 0, &handled);
	if (wp->destroyed) {
		g_object_unref(window);
		return;
	}
	/* If a handler is connected, keep DTK's existing policy of treating the
	 * close request as handled (the handler can call gtk_window_destroy() or
	 * gtk_window_set_hide_on_close()). */
	if (handled || has_handler) {
		g_object_unref(window);
		return;
	}
	if (wp->hide_on_close) {
		gtk_widget_set_visible(GTK_WIDGET(window), FALSE);
		if (wp->surface)
			gdk_surface_hide(wp->surface);
		g_object_unref(window);
		return;
	}
	gtk_window_destroy(window);
	g_object_unref(window);
}

void gtk_window_set_hide_on_close(GtkWindow *window, gboolean hide_on_close)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	dtk_window_get_priv(window)->hide_on_close = hide_on_close != FALSE;
}

gboolean gtk_window_get_hide_on_close(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return dtk_window_get_priv(window)->hide_on_close;
}

void gtk_window_set_resizable(GtkWindow *window, gboolean resizable)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	resizable = resizable != FALSE;
	if (wp->resizable == resizable)
		return;
	wp->resizable = resizable;
	if (wp->surface)
		gdk_toplevel_set_resizable(GDK_TOPLEVEL(wp->surface), wp->resizable);
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_RESIZABLE]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
}

gboolean gtk_window_get_resizable(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return dtk_window_get_priv(window)->resizable;
}

void gtk_window_set_deletable(GtkWindow *window, gboolean setting)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	setting = setting != FALSE;
	if (wp->deletable == setting)
		return;
	wp->deletable = setting;
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_DELETABLE]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
}

gboolean gtk_window_get_deletable(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return dtk_window_get_priv(window)->deletable;
}

void gtk_window_set_decorated(GtkWindow *window, gboolean setting)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	wp->decorated = setting != FALSE;
	if (window_backend_is(window, "drm"))
		wp->decorated = FALSE;
	int old_l = 0, old_t = 0, old_r = 0, old_b = 0;
	gboolean changed = window_sync_csd(window, &old_l, &old_t, &old_r, &old_b);
	if (wp->surface) {
		GdkSurface *surface = wp->surface;
		gdk_toplevel_set_decorated(GDK_TOPLEVEL(surface), wp->decorated);
		if (changed)
			window_resize_after_csd(window, old_l, old_t, old_r, old_b, 0, 0);
		wp->layout_dirty = TRUE;
		wp->needs_paint = TRUE;
		dtk_window_request_layout(window);
		dtk_window_request_paint(window);
	}
}

gboolean gtk_window_get_decorated(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return dtk_window_get_priv(window)->decorated;
}

void gtk_window_maximize(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	wp->maximized = TRUE;
	if (wp->surface)
		dtk_gdk_toplevel_set_maximized(wp->surface, TRUE);
	window_after_state_change(window, TRUE);
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_MAXIMIZED]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
}

void gtk_window_unmaximize(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	wp->maximized = FALSE;
	if (wp->surface)
		dtk_gdk_toplevel_set_maximized(wp->surface, FALSE);
	window_after_state_change(window, TRUE);
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_MAXIMIZED]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
	if (wp->surface)
		g_object_notify(G_OBJECT(window), "is-active");
}

gboolean gtk_window_is_maximized(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->surface)
		return (wp->surface->state & GDK_TOPLEVEL_STATE_MAXIMIZED) != 0;
	return wp->maximized;
}

void gtk_window_fullscreen(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->fullscreen)
		return;
	if (wp->surface) {
		int sw = gdk_surface_get_width(wp->surface);
		int sh = gdk_surface_get_height(wp->surface);
		int cw = sw - (wp->csd_active ? wp->shadow_left + wp->shadow_right : 0);
		int ch = sh - (wp->csd_active ? wp->shadow_top + wp->shadow_bottom : 0);
		wp->pre_fullscreen_content_w = cw > 0 ? cw : 1;
		wp->pre_fullscreen_content_h = ch > 0 ? ch : 1;
	}
	wp->fullscreen = TRUE;
	if (wp->surface)
		dtk_gdk_toplevel_set_fullscreen(wp->surface, TRUE);
	window_after_state_change(window, FALSE);
	g_object_notify(G_OBJECT(window), "fullscreened");
	if (wp->surface && !window_backend_is(window, "wayland")) {
		int mw = 1280, mh = 720;
		GdkDisplay *display = wp->surface->display;
		if (display && display->monitor) {
			GdkRectangle geom;
			gdk_monitor_get_geometry(display->monitor, &geom);
			if (geom.width > 0 && geom.height > 0) {
				mw = geom.width;
				mh = geom.height;
			}
		}
		int sw = mw + wp->shadow_left + wp->shadow_right;
		int sh = mh + wp->shadow_top + wp->shadow_bottom;
		if (dtk_gdk_surface_configure(wp->surface, sw, sh)) {
			GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, sw, sh);
			dtk_gdk_surface_add_damage(wp->surface, &full);
			dtk_window_request_layout(window);
		}
	}
}

void gtk_window_unfullscreen(GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->fullscreen && !(wp->surface &&
				 (wp->surface->state & GDK_TOPLEVEL_STATE_FULLSCREEN)))
		return;
	wp->fullscreen = FALSE;
	if (wp->surface)
		dtk_gdk_toplevel_set_fullscreen(wp->surface, FALSE);
	window_after_state_change(window, FALSE);
	g_object_notify(G_OBJECT(window), "fullscreened");
	if (wp->surface && !window_backend_is(window, "wayland") &&
	    wp->pre_fullscreen_content_w > 0 && wp->pre_fullscreen_content_h > 0) {
		window_resize_after_csd(window, wp->shadow_left, wp->shadow_top,
					wp->shadow_right, wp->shadow_bottom,
					wp->pre_fullscreen_content_w,
					wp->pre_fullscreen_content_h);
		dtk_window_request_layout(window);
		wp->pre_fullscreen_content_w = 0;
		wp->pre_fullscreen_content_h = 0;
	}
}

gboolean gtk_window_is_fullscreen(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->surface)
		return (wp->surface->state & GDK_TOPLEVEL_STATE_FULLSCREEN) != 0;
	return wp->fullscreen;
}

gboolean gtk_window_is_active(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed)
		return FALSE;
	if (wp->surface)
		return gtk_widget_get_mapped(GTK_WIDGET(window)) &&
		       (wp->focused || gdk_surface_get_mapped(wp->surface));
	return wp->focused || gtk_widget_get_mapped(GTK_WIDGET(window));
}

DTK_PUBLIC void dtk_window_toggle_maximize(GtkWindow *window)
{
	if (!window || !GTK_IS_WINDOW(window))
		return;
	if (gtk_window_is_maximized(window))
		gtk_window_unmaximize(window);
	else
		gtk_window_maximize(window);
}

DTK_PUBLIC void dtk_window_toggle_fullscreen(GtkWindow *window)
{
	if (!window || !GTK_IS_WINDOW(window))
		return;
	if (gtk_window_is_fullscreen(window))
		gtk_window_unfullscreen(window);
	else
		gtk_window_fullscreen(window);
}

void gtk_window_set_modal(GtkWindow *window, gboolean modal)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	modal = modal != FALSE;
	if (wp->modal == modal)
		return;
	wp->modal = modal;
	if (wp->surface)
		gdk_toplevel_set_modal(GDK_TOPLEVEL(wp->surface), wp->modal);
	g_object_notify_by_pspec(G_OBJECT(window), window_props[PROP_WINDOW_MODAL]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
}

gboolean gtk_window_get_modal(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return dtk_window_get_priv(window)->modal;
}

GtkWidget *gtk_window_get_focus(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return dtk_window_get_priv(window)->focus_widget;
}

static void window_update_focus_visible_flag(GtkWindow *window, gboolean visible)
{
	if (!window || !GTK_IS_WINDOW(window))
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	visible = visible != FALSE;
	if (wp->focus_visible == visible)
		return;
	wp->focus_visible = visible;
	GtkWidget *focus = wp->focus_widget;
	if (!focus)
		return;
	for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
		if (visible)
			gtk_widget_set_state_flags(w, GTK_STATE_FLAG_FOCUS_VISIBLE, FALSE);
		else
			gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_FOCUS_VISIBLE);
	}
}

void gtk_window_set_focus(GtkWindow *window, GtkWidget *focus)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->focus_widget == focus)
		return;
	GtkWidget *old_focus = wp->focus_widget;
	if (old_focus) {
		for (GtkWidget *w = old_focus; w; w = gtk_widget_get_parent(w)) {
			gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_FOCUS_WITHIN);
			gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_FOCUS_VISIBLE);
			if (w == old_focus)
				gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_FOCUSED);
		}
		for (GtkWidget *w = old_focus; w && w != GTK_WIDGET(window); ) {
			GtkWidget *parent = gtk_widget_get_parent(w);
			if (parent && gtk_widget_get_focus_child(parent) == w)
				gtk_widget_set_focus_child(parent, NULL);
			w = parent;
		}
	}
	wp->focus_widget = focus;
	if (focus) {
		for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
			gtk_widget_set_state_flags(w, GTK_STATE_FLAG_FOCUS_WITHIN, FALSE);
			if (wp->focus_visible)
				gtk_widget_set_state_flags(w, GTK_STATE_FLAG_FOCUS_VISIBLE,
							   FALSE);
			if (w == focus)
				gtk_widget_set_state_flags(w, GTK_STATE_FLAG_FOCUSED,
							   FALSE);
		}
		for (GtkWidget *w = focus; w && w != GTK_WIDGET(window); ) {
			GtkWidget *parent = gtk_widget_get_parent(w);
			if (parent)
				gtk_widget_set_focus_child(parent, w);
			w = parent;
		}
	}
	dtk_event_controllers_focus_changed(old_focus, focus);
}

GdkSurface *gtk_window_get_surface(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return dtk_window_get_priv(window)->surface;
}

GdkSurface *dtk_window_get_surface(GtkWindow *window)
{
	return window ? dtk_window_get_priv(window)->surface : NULL;
}

/* ------------------------------------------------------------------ */
/* Event dispatch                                                      */
/* ------------------------------------------------------------------ */

GtkWindow *dtk_gtk_window_for_surface(GdkSurface *surface)
{
	for (GSList *l = window_list; l; l = l->next) {
		GtkWindow *window = l->data;
		GtkWindowPrivate *wp = dtk_window_get_priv(window);
		if (wp->surface == surface && !wp->destroyed)
			return window;
	}
	return NULL;
}

void dtk_window_refresh_cursor(GtkWindow *window)
{
	if (!window || !GTK_IS_WINDOW(window))
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->overlay)
		dtk_overlay_host_refresh_cursor(wp->overlay);
}

void dtk_window_tooltip_changed(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->overlay)
		dtk_overlay_host_tooltip_changed(wp->overlay, widget);
}

void dtk_window_trigger_tooltip(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window || !gtk_widget_get_mapped(widget))
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->overlay)
		dtk_overlay_host_trigger_tooltip(wp->overlay, widget);
}

void dtk_window_set_sheet_key_handler(GtkWidget *sheet, DtkSheetKeyHandler handler,
				      gpointer data, GDestroyNotify destroy)
{
	dtk_overlay_host_set_sheet_key_handler(sheet, handler, data, destroy);
}

void dtk_window_present_sheet(GtkWindow *window, GtkWidget *sheet)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_return_if_fail(GTK_IS_WIDGET(sheet));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	dtk_overlay_host_present_sheet(wp->overlay, sheet);
}

void dtk_window_dismiss_sheet(GtkWindow *window, GtkWidget *sheet)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_return_if_fail(GTK_IS_WIDGET(sheet));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	dtk_overlay_host_dismiss_sheet(wp->overlay, sheet);
}

void dtk_window_sheet_unparented(GtkWindow *window, GtkWidget *sheet)
{
	if (!window || !sheet)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	dtk_overlay_host_sheet_unparented(wp->overlay, sheet);
}

static gboolean window_csd_edge_at(GtkWindow *window, double x, double y,
				   GdkSurfaceEdge *out_edge)
{
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	GdkSurface *surface = wp->surface;
	if (!wp->csd_active || !surface || surface->destroyed || !wp->resizable ||
	    wp->maximized || wp->fullscreen || wp->tiled)
		return FALSE;
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(GTK_WIDGET(window));
	int left = wpriv->allocation.x;
	int top = wpriv->allocation.y;
	int right = left + wpriv->allocation.width;
	int bottom = top + wpriv->allocation.height;
	int sw = gdk_surface_get_width(surface);
	int sh = gdk_surface_get_height(surface);
	if (x < 0.0 || y < 0.0 || x > (double)sw || y > (double)sh)
		return FALSE;
	int hl = wp->shadow_left > 0 ? wp->shadow_left : DTK_RESIZE_HANDLE_SIZE;
	int ht = wp->shadow_top > 0 ? wp->shadow_top : DTK_RESIZE_HANDLE_SIZE;
	int hr = wp->shadow_right > 0 ? wp->shadow_right : DTK_RESIZE_HANDLE_SIZE;
	int hb = wp->shadow_bottom > 0 ? wp->shadow_bottom : DTK_RESIZE_HANDLE_SIZE;
	int corner = DTK_RESIZE_CORNER_SIZE;
	int edge = -1;
	if (x < (double)left && x >= (double)left - (double)hl) {
		if (y < (double)(top + corner))
			edge = GDK_SURFACE_EDGE_NORTH_WEST;
		else if (y > (double)(bottom - corner))
			edge = GDK_SURFACE_EDGE_SOUTH_WEST;
		else
			edge = GDK_SURFACE_EDGE_WEST;
	} else if (x > (double)right && x <= (double)right + (double)hr) {
		if (y < (double)(top + corner))
			edge = GDK_SURFACE_EDGE_NORTH_EAST;
		else if (y > (double)(bottom - corner))
			edge = GDK_SURFACE_EDGE_SOUTH_EAST;
		else
			edge = GDK_SURFACE_EDGE_EAST;
	} else if (y < (double)top && y >= (double)top - (double)ht) {
		if (x < (double)(left + corner))
			edge = GDK_SURFACE_EDGE_NORTH_WEST;
		else if (x > (double)(right - corner))
			edge = GDK_SURFACE_EDGE_NORTH_EAST;
		else
			edge = GDK_SURFACE_EDGE_NORTH;
	} else if (y > (double)bottom && y <= (double)bottom + (double)hb) {
		if (x < (double)(left + corner))
			edge = GDK_SURFACE_EDGE_SOUTH_WEST;
		else if (x > (double)(right - corner))
			edge = GDK_SURFACE_EDGE_SOUTH_EAST;
		else
			edge = GDK_SURFACE_EDGE_SOUTH;
	} else if (x >= (double)left && x <= (double)right && y >= (double)top &&
		   y <= (double)bottom && wp->csd_radius > 0) {
		double r = (double)wp->csd_radius;
		double cx0 = (double)left + r;
		double cy0 = (double)top + r;
		double cx1 = (double)right - r;
		double cy1 = (double)bottom - r;
		double dx = 0.0, dy = 0.0;
		if (x < cx0 && y < cy0) {
			dx = cx0 - x; dy = cy0 - y;
			if (dx * dx + dy * dy > r * r)
				edge = GDK_SURFACE_EDGE_NORTH_WEST;
		} else if (x > cx1 && y < cy0) {
			dx = x - cx1; dy = cy0 - y;
			if (dx * dx + dy * dy > r * r)
				edge = GDK_SURFACE_EDGE_NORTH_EAST;
		} else if (x < cx0 && y > cy1) {
			dx = cx0 - x; dy = y - cy1;
			if (dx * dx + dy * dy > r * r)
				edge = GDK_SURFACE_EDGE_SOUTH_WEST;
		} else if (x > cx1 && y > cy1) {
			dx = x - cx1; dy = y - cy1;
			if (dx * dx + dy * dy > r * r)
				edge = GDK_SURFACE_EDGE_SOUTH_EAST;
		}
	}
	if (edge < 0)
		return FALSE;
	if (out_edge)
		*out_edge = (GdkSurfaceEdge)edge;
	return TRUE;
}

static gboolean dtk_gtk_handle_event(GdkEvent *event, gpointer user_data)
{
	(void)user_data;
	GdkSurface *surface = gdk_event_get_surface(event);
	if (!surface)
		return FALSE;
	GtkWindow *window = dtk_gtk_window_for_surface(surface);
	if (!window)
		return FALSE;
	g_object_ref(window);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	GdkEventType type = gdk_event_get_event_type(event);
	gboolean handled = TRUE;
	double x = 0, y = 0;
	gboolean has_pos = gdk_event_get_position(event, &x, &y);

	if (type == GDK_KEY_PRESS) {
		window_update_focus_visible_flag(window, TRUE);
	} else if (type == GDK_BUTTON_PRESS || type == GDK_TOUCH_BEGIN) {
		window_update_focus_visible_flag(window, FALSE);
	}
	if (type == GDK_DELETE) {
		gtk_window_close(window);
	} else if (type == GDK_KEY_PRESS || type == GDK_KEY_RELEASE) {
		if (wp->overlay && dtk_overlay_host_handle_key(wp->overlay, event))
			handled = TRUE;
		else if (dtk_event_controllers_handle_key(window, event))
			handled = TRUE;
		else
			handled = dtk_keyboard_handle_key(window, event);
	} else if (!has_pos) {
		handled = FALSE;
	} else {
		DtkOverlayHost *overlay = wp->overlay;
		if (type == GDK_BUTTON_PRESS &&
		    gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY) {
			GdkSurfaceEdge edge;
			if (window_csd_edge_at(window, x, y, &edge)) {
				gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), edge,
							  event->device, GDK_BUTTON_PRIMARY,
							  x, y, event->time);
				g_object_unref(window);
				return TRUE;
			}
		}
		switch (type) {
		case GDK_MOTION_NOTIFY:
			if (overlay)
				dtk_overlay_host_pointer_motion_event(overlay, event, x, y);
			break;
		case GDK_BUTTON_PRESS:
			if (overlay)
				dtk_overlay_host_pointer_press_event(overlay, event, x, y);
			break;
		case GDK_BUTTON_RELEASE:
			if (overlay)
				dtk_overlay_host_pointer_release_event(overlay, event, x, y);
			break;
		case GDK_TOUCH_BEGIN:
			if (overlay)
				dtk_overlay_host_pointer_press_event(overlay, event, x, y);
			break;
		case GDK_TOUCH_UPDATE:
			if (overlay)
				dtk_overlay_host_pointer_motion_event(overlay, event, x, y);
			break;
		case GDK_TOUCH_END:
			if (overlay) {
				if (gdk_event_get_event_sequence(event) &&
				    overlay->touch_sequence &&
				    gdk_event_get_event_sequence(event) != overlay->touch_sequence)
					break;
				dtk_overlay_host_pointer_release_event(overlay, event, x, y);
			}
			break;
		case GDK_TOUCH_CANCEL:
			if (overlay)
				dtk_overlay_host_pointer_cancel_event(overlay, event, x, y);
			break;
		case GDK_ENTER_NOTIFY:
			if (overlay)
				dtk_overlay_host_pointer_hover_event(overlay, event, x, y);
			break;
		case GDK_LEAVE_NOTIFY:
			if (overlay)
				dtk_overlay_host_pointer_hover_event(overlay, event, -1.0, -1.0);
			break;
		case GDK_SCROLL:
			if (overlay)
				dtk_overlay_host_scroll_event(overlay, event, x, y);
			break;
		default:
			handled = type != GDK_KEY_PRESS && type != GDK_KEY_RELEASE;
			break;
		}
	}
	(void)wp;
	g_object_unref(window);
	return handled;
}

void dtk_gtk_install_event_handler(GdkDisplay *display)
{
	if (!display)
		return;
	if (!dtk_gdk_display_has_event_handler(display))
		dtk_gdk_display_set_event_handler(display, dtk_gtk_handle_event, NULL);
}

/* ------------------------------------------------------------------ */
/* Offscreen screenshot capture (DTK extension)                        */
/* ------------------------------------------------------------------ */

GdkTexture *dtk_window_screenshot_texture(GtkWindow *window, GError **error)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->destroyed || !wp->surface || !wp->renderer) {
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
			    "window is not realized");
		return NULL;
	}
	int width = gdk_surface_get_width(wp->surface);
	int height = gdk_surface_get_height(wp->surface);
	if (width <= 0 || height <= 0) {
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
			    "window has no surface size");
		return NULL;
	}
	if (wp->layout_dirty)
		dtk_window_layout(window);
	const DtkRegion *old_damage = dtk_widget_get_snapshot_damage();
	dtk_widget_set_snapshot_damage(NULL);
	GtkSnapshot *snapshot = gtk_snapshot_new();
	dtk_widget_snapshot(GTK_WIDGET(window), snapshot);
	GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
	dtk_widget_set_snapshot_damage(old_damage);
	if (!node) {
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
			    "failed to create window snapshot");
		return NULL;
	}
	graphene_rect_t viewport =
		GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)width, (float)height);
	GdkTexture *texture = gsk_renderer_render_texture(wp->renderer, node, &viewport);
	gsk_render_node_unref(node);
	if (!texture) {
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
			    "failed to render window screenshot");
		return NULL;
	}
	return texture;
}

gboolean dtk_window_screenshot(GtkWindow *window, const char *path, GError **error)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	g_return_val_if_fail(path != NULL, FALSE);
	GdkTexture *texture = dtk_window_screenshot_texture(window, error);
	if (!texture)
		return FALSE;
	DtkPaintSurface *surface = dtk_texture_get_surface(texture);
	gboolean ok = surface != NULL &&
		      dtk_paint_surface_write_png(surface, path, error);
	if (!ok && error && !*error)
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
			    "failed to write screenshot");
	g_object_unref(texture);
	return ok;
}

void gtk_window_set_default_icon_name(const char *name)
{
	(void)name;
}
