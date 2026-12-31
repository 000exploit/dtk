/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Real-window integration test for DtkRendererSession wiring:
 *  - a realized headless GtkWindow creates and starts a CPU session;
 *  - full, partial-damage, forced-redraw and resize frames are driven by the
 *    session with consistent stats/damage/full-frame accounting;
 *  - the headless direct-to-front-buffer fast path remains active (no owned
 *    renderer target is left behind) and pixels stay correct;
 *  - hide/unmap discards session content and show/present repaints full;
 *  - destroy/unrealize releases the session and clears the surface link.
 */
#include "gtk-private.h"

#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <string.h>

static int failures;
static int warnings;
static int criticals;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static void log_handler(const gchar *domain, GLogLevelFlags level, const gchar *message,
			gpointer data)
{
	(void)domain;
	(void)message;
	(void)data;
	if (level & G_LOG_LEVEL_CRITICAL)
		criticals++;
	if (level & G_LOG_LEVEL_WARNING)
		warnings++;
}

static void stats_for(GtkWidget *window, DtkRendererStats *stats)
{
	memset(stats, 0, sizeof(*stats));
	dtk_window_get_renderer_stats(GTK_WINDOW(window), stats);
}

int main(void)
{
	g_log_set_handler(NULL, G_LOG_LEVEL_CRITICAL | G_LOG_LEVEL_WARNING, log_handler, NULL);
	setenv("GDK_BACKEND", "headless", 1);
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("DTK_HEADLESS_CSD");
	setenv("GSK_RENDERER", "cpu", 1);
	if (!gtk_init_check()) {
		fprintf(stderr, "test-renderer-wiring: gtk_init_check failed\n");
		return 1;
	}
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Renderer wiring");
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 140);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *label = gtk_label_new("Session driven");
	GtkWidget *button = gtk_button_new_with_label("Button");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(surface != NULL);
	GdkDisplay *display = gdk_surface_get_display(surface);
	CHECK(display != NULL);
	gdk_display_sync(display);

	DtkRendererSession *session = dtk_window_get_renderer_session(GTK_WINDOW(window));
	CHECK(session != NULL);
	CHECK(dtk_gdk_surface_get_renderer_session(surface) == session);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_CPU_FALLBACK);
	CHECK(dtk_renderer_session_get_active_kind(session) == DTK_RENDERER_BACKEND_KIND_CPU);
	CHECK(!dtk_renderer_session_needs_full_redraw(session));
	CHECK(dtk_renderer_session_has_content(session));

	DtkRendererStats stats;
	stats_for(window, &stats);
	CHECK(stats.frames_presented >= 1);
	CHECK(stats.cpu_frames == stats.frames_presented);
	CHECK(stats.gpu_frames == 0);
	CHECK(stats.full_frames == stats.frames_presented);
	CHECK(stats.fatal_failures == 0 && stats.transient_retries == 0);
	CHECK(stats.connection_losses == 0 && stats.connection_restores == 0);

	/* Headless direct path: committed frame leaves no owned renderer target. */
	GskRenderer *renderer = dtk_gdk_surface_get_renderer(surface);
	CHECK(renderer != NULL);
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);

	/* Real frame bytes landed in the headless front buffer. */
	const guint8 *pixels = NULL;
	int fw = 0, fh = 0, stride = 0;
	CHECK(gdk_headless_surface_get_pixels(surface, &pixels, &fw, &fh, &stride));
	CHECK(pixels != NULL && fw == gdk_surface_get_width(surface) &&
	      fh == gdk_surface_get_height(surface) && stride == fw * 4);
	guint32 bg = *(const guint32 *)(const void *)(pixels + (gsize)(fh - 2) * stride + 4);
	CHECK((bg >> 24) == 0xff);

	/* Partial damage: prelight state change on the button only. */
	DtkRendererStats before_partial = stats;
	int full_before = (int)before_partial.full_frames;
	int frames_before = (int)before_partial.frames_presented;
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	stats_for(window, &stats);
	CHECK((int)stats.frames_presented == frames_before + 1);
	CHECK((int)stats.full_frames == full_before);
	CHECK(stats.cpu_frames == stats.frames_presented);
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);

	/* Explicit full draw request. */
	gtk_widget_queue_draw(window);
	gdk_display_sync(display);
	stats_for(window, &stats);
	CHECK((int)stats.frames_presented == frames_before + 2);
	CHECK((int)stats.full_frames == full_before + 1);
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);

	/* Resize/configure: session configure marks full redraw and bumps epoch. */
	guint64 epoch_before = dtk_renderer_session_get_epoch(session);
	full_before = (int)stats.full_frames;
	frames_before = (int)stats.frames_presented;
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 200);
	gdk_display_sync(display);
	CHECK(gdk_surface_get_width(surface) == 320);
	CHECK(gdk_surface_get_height(surface) == 200);
	CHECK(dtk_renderer_session_get_epoch(session) > epoch_before);
	stats_for(window, &stats);
	CHECK((int)stats.frames_presented == frames_before + 1);
	CHECK((int)stats.full_frames == full_before + 1);
	CHECK(!dtk_renderer_session_needs_full_redraw(session));
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);

	/* Hide/unmap discards content; show/present repaints a full frame. */
	frames_before = (int)stats.frames_presented;
	full_before = (int)stats.full_frames;
	gtk_widget_set_visible(window, FALSE);
	CHECK(dtk_renderer_session_needs_full_redraw(session));
	CHECK(!dtk_renderer_session_has_content(session));
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_CPU_FALLBACK);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	CHECK(dtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(dtk_window_get_renderer_session(GTK_WINDOW(window)) == session);
	stats_for(window, &stats);
	CHECK((int)stats.frames_presented == frames_before + 1);
	CHECK((int)stats.full_frames == full_before + 1);
	CHECK(!dtk_renderer_session_needs_full_redraw(session));
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);

	/* A session-level forced full redraw is honoured on the next frame. */
	frames_before = (int)stats.frames_presented;
	full_before = (int)stats.full_frames;
	dtk_renderer_session_request_full_redraw(session);
	CHECK(dtk_renderer_session_needs_full_redraw(session));
	gdk_display_sync(display);
	stats_for(window, &stats);
	CHECK((int)stats.frames_presented == frames_before + 1);
	CHECK((int)stats.full_frames == full_before + 1);
	CHECK(!dtk_renderer_session_needs_full_redraw(session));

	/* Destroy/unrealize: session is freed and surface link cleared. */
	g_object_ref(window);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(!gtk_widget_get_realized(window));
	CHECK(dtk_window_get_renderer_session(GTK_WINDOW(window)) == NULL);
	stats_for(window, &stats);
	CHECK(stats.frames_presented == 0);
	g_object_unref(window);

	CHECK(warnings == 0 && criticals == 0);
	if (failures) {
		fprintf(stderr, "test-renderer-wiring: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-renderer-wiring: all checks passed\n");
	return 0;
}
