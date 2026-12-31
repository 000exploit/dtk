/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK display, backend registry/selection and frame scheduling.
 *
 * Backend selection is controlled by DTK_GDK_BACKEND or GDK_BACKEND as an
 * ordered, comma-separated list of names ("headless", "wayland", "drm").
 * The first backend whose probe() succeeds is opened. With no override,
 * wayland is tried when WAYLAND_DISPLAY is set and drm when /dev/dri/card0
 * exists, then headless is always tried last.
 */
#include "gdk-private.h"
#include "dtk-profiler.h"

#include <stdlib.h>
#include <string.h>

#define DTK_MAX_BACKENDS 16

static const DtkGdkBackend *registered_backends[DTK_MAX_BACKENDS];
static guint n_registered_backends;

static GdkDisplay *default_display;

G_DEFINE_TYPE(GdkDisplay, gdk_display, G_TYPE_OBJECT)

/* ------------------------------------------------------------------ */
/* Backend registry                                                    */
/* ------------------------------------------------------------------ */

const DtkGdkBackend *dtk_gdk_backend_lookup(const char *name)
{
	if (!name)
		return NULL;
	for (guint i = 0; i < n_registered_backends; i++) {
		if (registered_backends[i] && strcmp(registered_backends[i]->name, name) == 0)
			return registered_backends[i];
	}
	return NULL;
}

void dtk_gdk_backend_register(const DtkGdkBackend *backend)
{
	g_return_if_fail(backend != NULL && backend->name != NULL);
	for (guint i = 0; i < n_registered_backends; i++) {
		if (strcmp(registered_backends[i]->name, backend->name) == 0) {
			registered_backends[i] = backend;
			return;
		}
	}
	g_return_if_fail(n_registered_backends < DTK_MAX_BACKENDS);
	registered_backends[n_registered_backends++] = backend;
}

/* ------------------------------------------------------------------ */
/* Selection                                                           */
/* ------------------------------------------------------------------ */

static gchar *default_backend_list(void)
{
	GString *s = g_string_new(NULL);
#ifdef DTK_GFX_ENABLE_WAYLAND
	/* Default order only probes wayland/drm when compiled in and the
	 * environment suggests a device exists; headless is always last. */
	const char *wayland_display = getenv("WAYLAND_DISPLAY");
	if (wayland_display && *wayland_display)
		g_string_append(s, "wayland,");
#endif
#ifdef DTK_GFX_ENABLE_DRM
	if (g_file_test("/dev/dri/card0", G_FILE_TEST_EXISTS))
		g_string_append(s, "drm,");
#endif
	g_string_append(s, "headless");
	return g_string_free(s, FALSE);
}

static gchar *trim_token(gchar *token)
{
	while (*token == ' ' || *token == '\t')
		token++;
	gsize len = strlen(token);
	while (len > 0 && (token[len - 1] == ' ' || token[len - 1] == '\t' ||
			   token[len - 1] == '\n'))
		token[--len] = '\0';
	return token;
}

static const DtkGdkBackend *select_backend(const char *requested_list, GString *log_out,
					   GError **error)
{
	dtk_gdk_backends_register_builtin();

	gchar *list = NULL;
	const char *source = "default";
	if (requested_list && *requested_list) {
		list = g_strdup(requested_list);
		source = "requested";
	} else {
		const char *env = getenv("DTK_GDK_BACKEND");
		if (env && *env) {
			list = g_strdup(env);
			source = "DTK_GDK_BACKEND";
		} else if ((env = getenv("GDK_BACKEND")) && *env) {
			list = g_strdup(env);
			source = "GDK_BACKEND";
		} else {
			list = default_backend_list();
		}
	}

	if (log_out)
		g_string_append_printf(log_out, "backend list (%s): %s\n", source, list);

	gchar **tokens = g_strsplit(list, ",", -1);
	const DtkGdkBackend *selected = NULL;
	for (guint i = 0; tokens && tokens[i] && !selected; i++) {
		gchar *name = trim_token(tokens[i]);
		if (!*name)
			continue;
		const DtkGdkBackend *backend = dtk_gdk_backend_lookup(name);
		if (!backend) {
			gboolean known_disabled = strcmp(name, "wayland") == 0 ||
						  strcmp(name, "drm") == 0;
			if (known_disabled) {
				g_warning("gdk_display_open: backend '%s' is not compiled into "
					  "this build", name);
				if (log_out)
					g_string_append_printf(log_out,
							       "  %s: not compiled in\n", name);
			} else {
				g_warning("gdk_display_open: unknown GDK backend '%s'", name);
				if (log_out)
					g_string_append_printf(log_out,
							       "  %s: unknown backend\n", name);
			}
			continue;
		}
		GError *probe_error = NULL;
		if (backend->probe && !backend->probe(&probe_error)) {
			const char *msg = probe_error ? probe_error->message : "unavailable";
			g_warning("gdk_display_open: backend '%s' unavailable: %s", name, msg);
			if (log_out)
				g_string_append_printf(log_out, "  %s: unavailable: %s\n", name,
						       msg);
			g_clear_error(&probe_error);
			continue;
		}
		g_clear_error(&probe_error);
		selected = backend;
		if (log_out)
			g_string_append_printf(log_out, "  %s: selected\n", name);
	}
	g_strfreev(tokens);
	g_free(list);

	if (!selected) {
		gchar *msg = log_out ? g_strdup(log_out->str) : g_strdup("no usable backend");
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "Could not open GDK display: %s", msg);
		g_free(msg);
	}
	return selected;
}

const DtkGdkBackend *dtk_gdk_backend_select(const char *requested_list, GError **error)
{
	return select_backend(requested_list, NULL, error);
}

const char *dtk_gdk_backend_select_for_test(const char *requested_list, char **log_out)
{
	GString *log = g_string_new(NULL);
	GError *error = NULL;
	const DtkGdkBackend *backend = select_backend(requested_list, log, &error);
	g_clear_error(&error);
	if (log_out)
		*log_out = g_string_free(log, FALSE);
	else
		g_string_free(log, TRUE);
	return backend ? backend->name : NULL;
}

/* ------------------------------------------------------------------ */
/* Display lifecycle                                                   */
/* ------------------------------------------------------------------ */

GdkDisplay *gdk_display_open(const char *display_name)
{
	GError *error = NULL;
	const DtkGdkBackend *backend = dtk_gdk_backend_select(display_name, &error);
	if (!backend) {
		g_warning("gdk_display_open: %s",
			  error ? error->message : "no usable backend");
		g_clear_error(&error);
		return NULL;
	}

	GdkDisplay *display = g_object_new(GDK_TYPE_DISPLAY, NULL);
	display->backend = backend;
	display->name = g_strdup(backend->name);
	display->event_time = 0;

	if (backend->display_open) {
		if (!backend->display_open(display, display_name, &error)) {
			g_warning("gdk_display_open: backend '%s' failed to initialize: %s",
				  backend->name, error ? error->message : "unknown error");
			g_clear_error(&error);
			g_object_unref(display);
			return NULL;
		}
	}
	display->seat = dtk_gdk_seat_new(display);
	display->monitor = dtk_gdk_monitor_new(display);
#ifdef DTK_GFX_ENABLE_WAYLAND
	dtk_gdk_wayland_sync_monitors(display);
	dtk_gdk_wayland_sync_seat(display);
#endif
	dtk_display_manager_display_opened(display);
	return display;
}

GdkDisplay *gdk_display_get_default(void)
{
	if (!default_display) {
		default_display = gdk_display_open(NULL);
	}
	return default_display;
}

const char *gdk_display_get_name(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	return display->name;
}

gboolean gdk_display_get_setting(GdkDisplay *display, const char *name, GValue *value)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), FALSE);
	g_return_val_if_fail(name != NULL, FALSE);
	g_return_val_if_fail(value != NULL, FALSE);
	/* Minimal backend-independent defaults used by GTK/libadwaita. */
	if (g_strcmp0(name, "gtk-theme-name") == 0 && G_VALUE_HOLDS_STRING(value)) {
		g_value_set_string(value, "Adwaita");
		return TRUE;
	}
	if (g_strcmp0(name, "gtk-icon-theme-name") == 0 && G_VALUE_HOLDS_STRING(value)) {
		g_value_set_string(value, "Adwaita");
		return TRUE;
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Backend capabilities / CSD helpers                                  */
/* ------------------------------------------------------------------ */

gboolean dtk_gdk_display_supports_csd(GdkDisplay *display)
{
	if (!display || !display->backend || !display->backend->supports_csd)
		return FALSE;
	const char *force = getenv("DTK_CSD");
	if (!force || !*force)
		force = getenv("GTK_CSD");
	if (force && strcmp(force, "0") == 0)
		return FALSE;
	if (strcmp(display->backend->name, "headless") == 0)
		return dtk_gdk_headless_csd_enabled();
	if (strcmp(display->backend->name, "drm") == 0)
		return FALSE;
	return TRUE;
}

gboolean gdk_display_supports_shadow_width(GdkDisplay *display)
{
	return dtk_gdk_display_supports_csd(display) &&
	       dtk_gdk_display_supports_rgba(display);
}

gboolean dtk_gdk_display_supports_rgba(GdkDisplay *display)
{
	if (!display || !display->backend)
		return FALSE;
	if (strcmp(display->backend->name, "headless") == 0)
		return TRUE;
	if (strcmp(display->backend->name, "drm") == 0)
		return FALSE;
#ifdef DTK_GFX_ENABLE_WAYLAND
	if (strcmp(display->backend->name, "wayland") == 0)
		return dtk_gdk_wayland_display_supports_argb(display);
#endif
	return display->backend->supports_csd != FALSE;
}

gboolean dtk_gdk_display_has_decoration_manager(GdkDisplay *display)
{
	if (!display || !display->backend)
		return FALSE;
#ifdef DTK_GFX_ENABLE_WAYLAND
	if (strcmp(display->backend->name, "wayland") == 0)
		return dtk_gdk_wayland_display_has_decoration_manager(display);
#endif
	return FALSE;
}

gboolean dtk_gdk_surface_is_server_decorated(GdkSurface *surface)
{
	if (!surface || !surface->display || !surface->display->backend)
		return FALSE;
#ifdef DTK_GFX_ENABLE_WAYLAND
	if (strcmp(surface->display->backend->name, "wayland") == 0)
		return dtk_gdk_wayland_surface_is_server_decorated(surface);
#endif
	return FALSE;
}

void dtk_gdk_surface_set_csd_geometry(GdkSurface *surface, gboolean enabled, int left,
				      int top, int right, int bottom, int radius)
{
	if (!surface)
		return;
	surface->csd_enabled = enabled != FALSE;
	surface->shadow_left = enabled && left > 0 ? left : 0;
	surface->shadow_top = enabled && top > 0 ? top : 0;
	surface->shadow_right = enabled && right > 0 ? right : 0;
	surface->shadow_bottom = enabled && bottom > 0 ? bottom : 0;
	surface->csd_radius = enabled && radius > 0 ? radius : 0;
}

void dtk_gdk_toplevel_set_maximized(GdkSurface *surface, gboolean maximized)
{
	if (!surface || surface->destroyed || !surface->is_toplevel)
		return;
	GdkToplevelState old = surface->state;
	if (maximized)
		surface->state |= GDK_TOPLEVEL_STATE_MAXIMIZED;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_MAXIMIZED;
	const DtkGdkBackend *backend = surface->display ? surface->display->backend : NULL;
	if (old != surface->state && backend && backend->toplevel_set_maximized &&
	    surface->mapped)
		backend->toplevel_set_maximized(surface, maximized != FALSE);
	if (surface->display) {
		gdk_surface_request_layout(surface);
		gdk_surface_queue_render(surface);
	}
}

void dtk_gdk_toplevel_set_fullscreen(GdkSurface *surface, gboolean fullscreen)
{
	if (!surface || surface->destroyed || !surface->is_toplevel)
		return;
	GdkToplevelState old = surface->state;
	if (fullscreen)
		surface->state |= GDK_TOPLEVEL_STATE_FULLSCREEN;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_FULLSCREEN;
	const DtkGdkBackend *backend = surface->display ? surface->display->backend : NULL;
	if (old != surface->state && backend && backend->toplevel_set_fullscreen &&
	    surface->mapped)
		backend->toplevel_set_fullscreen(surface, fullscreen != FALSE);
	if (surface->display) {
		gdk_surface_request_layout(surface);
		gdk_surface_queue_render(surface);
	}
}

void gdk_display_flush(GdkDisplay *display)
{
	g_return_if_fail(GDK_IS_DISPLAY(display));
	DTK_PROFILER_SCOPE("GDK", "display.flush", "flush backend");
	if (display->backend && display->backend->display_flush)
		display->backend->display_flush(display);
}

gboolean gdk_display_has_pending_frames(GdkDisplay *display)
{
	if (!display)
		return FALSE;
	for (GList *l = display->surfaces; l; l = l->next) {
		GdkSurface *surface = l->data;
		if (surface->frame_clock &&
		    dtk_frame_clock_get_requested(surface->frame_clock) != 0)
			return TRUE;
	}
	return FALSE;
}

gboolean dtk_gdk_display_advance_frames(GdkDisplay *display)
{
	if (!display || display->advancing)
		return FALSE;
	display->advancing = TRUE;
	GList *copy = g_list_copy(display->surfaces);
	for (GList *l = copy; l; l = l->next)
		g_object_ref(l->data);

	gboolean advanced = FALSE;
	for (GList *l = copy; l; l = l->next) {
		GdkSurface *surface = l->data;
		if (!surface->destroyed && surface->frame_clock &&
		    dtk_frame_clock_get_requested(surface->frame_clock) != 0) {
			dtk_frame_clock_advance(surface->frame_clock);
			advanced = TRUE;
		}
	}
	for (GList *l = copy; l; l = l->next)
		g_object_unref(l->data);
	g_list_free(copy);
	display->advancing = FALSE;
	return advanced;
}

void gdk_display_sync(GdkDisplay *display)
{
	DTK_PROFILER_SCOPE("GDK", "display.sync", "sync frames");
	g_return_if_fail(GDK_IS_DISPLAY(display));
	if (display->backend && display->backend->display_sync)
		display->backend->display_sync(display);
	/* Drive pending frames to completion deterministically.  While syncing
	 * (headless tests and explicit sync callers), advance each clock by a
	 * fixed 60 Hz step instead of wall time so multi-frame animations and
	 * transitions settle without busy-waiting on the wall clock.  Idle /
	 * main-loop frame dispatch keeps using real monotonic frame times. */
	GList *copy = g_list_copy(display->surfaces);
	GArray *prev_steps = g_array_new(FALSE, FALSE, sizeof(gint64));
	for (GList *l = copy; l; l = l->next) {
		GdkSurface *surface = l->data;
		gint64 prev = 0;
		if (surface && surface->frame_clock) {
			prev = surface->frame_clock->advance_step_us;
			if (prev == 0)
				surface->frame_clock->advance_step_us = 16667;
		}
		g_array_append_val(prev_steps, prev);
	}
	for (int i = 0; i < 256 && dtk_gdk_display_advance_frames(display); i++)
		;
	guint idx = 0;
	for (GList *l = copy; l; l = l->next, idx++) {
		GdkSurface *surface = l->data;
		if (surface && surface->frame_clock)
			surface->frame_clock->advance_step_us =
				g_array_index(prev_steps, gint64, idx);
	}
	g_array_free(prev_steps, TRUE);
	g_list_free(copy);
	if (display->frame_source_id && !gdk_display_has_pending_frames(display)) {
		g_source_remove(display->frame_source_id);
		display->frame_source_id = 0;
		display->frame_source_timed = FALSE;
	}
}

static gboolean frame_idle_cb(gpointer data)
{
	GdkDisplay *display = data;
	display->frame_source_id = 0;
	display->frame_source_timed = FALSE;
	dtk_gdk_display_advance_frames(display);
	if (gdk_display_has_pending_frames(display))
		dtk_gdk_display_schedule_frames(display);
	return G_SOURCE_REMOVE;
}

/* Real frame pacing: run at most one frame per ~60 Hz instead of spinning
 * on an idle source while animations/timers continuously request frames. */
#define DTK_GDK_FRAME_INTERVAL_MS 16u

static gboolean display_has_update_frames(GdkDisplay *display)
{
	for (GList *l = display->surfaces; l; l = l->next) {
		GdkSurface *surface = l->data;
		if (surface && surface->frame_clock && surface->frame_clock->explicit_update)
			return TRUE;
	}
	return FALSE;
}

void dtk_gdk_display_schedule_frames(GdkDisplay *display)
{
	if (!display || display->closed)
		return;
	/* One-shot paint/layout requests (input, damage, relayout) are serviced
	 * immediately via an idle callback so input latency stays low.  Clock
	 * driven animation/timers (UPDATE phase) are paced at ~60 Hz so that a
	 * continuously animating widget cannot peg the CPU in a spin loop. */
	gboolean animated = display_has_update_frames(display);
	if (display->frame_source_id) {
		if (!animated || display->frame_source_timed)
			return;
		/* A paint-only idle source was already pending when an UPDATE
		 * request arrived this frame: upgrade it to paced timing. */
		g_source_remove(display->frame_source_id);
		display->frame_source_id = 0;
		display->frame_source_timed = FALSE;
	}
	if (animated) {
		display->frame_source_id = g_timeout_add(DTK_GDK_FRAME_INTERVAL_MS,
							 frame_idle_cb, display);
		display->frame_source_timed = TRUE;
	} else {
		display->frame_source_id = g_idle_add(frame_idle_cb, display);
		display->frame_source_timed = FALSE;
	}
}

void gdk_display_close(GdkDisplay *display)
{
	g_return_if_fail(GDK_IS_DISPLAY(display));
	if (display->closed)
		return;
	display->closed = TRUE;
	g_signal_emit_by_name(display, "closed", FALSE);
	if (display->frame_source_id) {
		g_source_remove(display->frame_source_id);
		display->frame_source_id = 0;
		display->frame_source_timed = FALSE;
	}
	/* Destroy surfaces; gdk_surface_destroy removes each from the list. */
	while (display->surfaces)
		gdk_surface_destroy(display->surfaces->data);
	if (display->backend && display->backend->display_close)
		display->backend->display_close(display);
	g_clear_object(&display->clipboard);
	g_clear_object(&display->primary_clipboard);
	g_clear_object(&display->seat);
	g_clear_object(&display->monitor);
	for (GList *l = display->extra_monitors; l; l = l->next)
		g_object_unref(l->data);
	g_clear_pointer(&display->extra_monitors, g_list_free);
	if (default_display == display) {
		default_display = NULL;
		g_object_unref(display);
	}
	dtk_display_manager_display_closed(display);
}

gboolean gdk_display_is_closed(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), TRUE);
	return display->closed;
}

GdkSeat *gdk_display_get_default_seat(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	return display->seat;
}

GList *gdk_display_get_monitors(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	GList *list = NULL;

	if (display->monitor)
		list = g_list_append(list, display->monitor);
	for (GList *l = display->extra_monitors; l; l = l->next)
		list = g_list_append(list, l->data);
	return list;
}

GdkMonitor *gdk_display_get_monitor_at_surface(GdkDisplay *display, GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	(void)surface;
	return display->monitor;
}

void dtk_gdk_display_set_event_handler(GdkDisplay *display, DtkGdkEventHandler handler,
				       gpointer data)
{
	g_return_if_fail(GDK_IS_DISPLAY(display));
	display->event_handler = handler;
	display->event_data = data;
	display->handler_installed = handler != NULL;
}

gboolean dtk_gdk_display_has_event_handler(GdkDisplay *display)
{
	return display && display->event_handler != NULL;
}

DtkGdkEventHandler dtk_gdk_display_get_event_handler(GdkDisplay *display, gpointer *data)
{
	if (data)
		*data = display ? display->event_data : NULL;
	return display ? display->event_handler : NULL;
}

void gdk_display_put_event(GdkDisplay *display, GdkEvent *event)
{
	g_return_if_fail(GDK_IS_DISPLAY(display));
	g_return_if_fail(event != NULL);
	dtk_gdk_event_emit(display, event);
}

static void gdk_display_dispose(GObject *object)
{
	GdkDisplay *display = GDK_DISPLAY(object);
	if (display->frame_source_id) {
		g_source_remove(display->frame_source_id);
		display->frame_source_id = 0;
		display->frame_source_timed = FALSE;
	}
	while (display->surfaces)
		gdk_surface_destroy(display->surfaces->data);
	if (default_display == display) {
		default_display = NULL;
		/* Drop the singleton reference outside dispose via idle-safe path:
		 * simply clear it here; caller still holds a reference. */
	}
	g_clear_object(&display->clipboard);
	g_clear_object(&display->primary_clipboard);
	g_clear_object(&display->seat);
	g_clear_object(&display->monitor);
	for (GList *l = display->extra_monitors; l; l = l->next)
		g_object_unref(l->data);
	g_clear_pointer(&display->extra_monitors, g_list_free);
	G_OBJECT_CLASS(gdk_display_parent_class)->dispose(object);
}

static void gdk_display_finalize(GObject *object)
{
	GdkDisplay *display = GDK_DISPLAY(object);
	g_free(display->name);
	g_list_free(display->surfaces);
	G_OBJECT_CLASS(gdk_display_parent_class)->finalize(object);
}

static void gdk_display_class_init(GdkDisplayClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = gdk_display_dispose;
	object_class->finalize = gdk_display_finalize;
	g_signal_new("setting-changed", GDK_TYPE_DISPLAY, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
	g_signal_new("closed", GDK_TYPE_DISPLAY, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_BOOLEAN);
}

static void gdk_display_init(GdkDisplay *self)
{
	(void)self;
}

GdkFrameClock *dtk_gdk_display_get_clock_for_surface(GdkSurface *surface)
{
	return surface ? surface->frame_clock : NULL;
}

