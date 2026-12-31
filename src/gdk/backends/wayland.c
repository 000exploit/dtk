/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK Wayland backend.
 *
 * Wraps the standalone DTK Wayland wire-protocol client (dtk/wayland,
 * dtw_* API) behind the internal DtkGdkBackend vtable.  It links no
 * libwayland-client: the display fd is dispatched through a standard
 * GSource using g_source_add_unix_fd().
 *
 * Connection resources (DtwDisplay, registry/globals, protocol surfaces,
 * seat/input, keymap, cursor, wl_shm buffers/pools, frame callbacks and the
 * fd GSource) are owned by a disposable WaylandConnection.  GDK surfaces,
 * GtkWindow/widget state and desired window properties live in
 * GdkSurface/WaylandDisplay and survive connection loss; on reconnect the
 * protocol objects are recreated from that retained state.
 *
 * XKB keymap/state, axis/scroll translation, cursors, xdg-decoration,
 * popups/positioners, subsurfaces, viewporter/fractional scale,
 * clipboard/data-device and output/seat hotplug are handled through the
 * transport.
 *
 * Rendering model: GTK/GSK renders directly into a wl_shm drawable
 * acquired from dtw_surface_begin_paint() and commits it.  Per-drawable
 * content generations track whether a recycled double-buffer twin holds
 * the previous complete frame (copy its logical damage from the latest
 * complete buffer before partial rendering) or is new/stale (force a full
 * render).  When acquire fails before configure or with EAGAIN (both
 * buffers in flight), GtkWindow falls back to the owned GSK target and
 * presentation is deferred and replayed from frame/buffer-release/configure
 * callbacks.
 */
#include "../gdk-private.h"

#include "dtk-wayland.h"
#include "dtk-profiler.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define DTK_WL_APP_ID "org.dtk.App"
#define DTK_WL_MAX_TOUCHES 16
/* Reconnect backoff: 100 ms doubling up to 5 s; handshake bounded to 3 s. */
#define DTK_WL_RECONNECT_MIN_MS 100u
#define DTK_WL_RECONNECT_MAX_MS 5000u
#define DTK_WL_CONNECT_TIMEOUT_MS 3000u

typedef struct WaylandDisplay WaylandDisplay;
typedef struct WaylandConnection WaylandConnection;

typedef struct {
	gboolean active;
	gint32 id;
	GdkEventSequence sequence;
	GdkSurface *surface; /* owned while active */
	double x;
	double y;
} WaylandTouch;

typedef struct {
	GdkSurface *surface; /* borrowed, lives while backend_data lives */
	DtwSurface *dtw; /* connection-bound; NULL while disconnected */
	gboolean shown;
	gboolean configured;
	gboolean in_configure;
	gboolean pending_present;
	guint presented;
	guint configures;
	guint frames;
	guint releases;
	uint32_t last_popup_token;
	DtkRegion pending_damage;

	/* Direct presentation into a wl_shm drawable. */
	DtkPaintSurface direct_surface; /* borrowed wrapper over direct_drawable */
	gboolean direct_active;
	gboolean direct_preserve;
	DtwDrawable *direct_drawable; /* current drawable for an active frame */
	DtwDrawable *last_complete; /* last successfully presented drawable */
	DtkRegion last_presented_damage; /* logical damage of last present */
	/* Per-drawable content generation: 0 = unknown/never presented in this
	 * serial, 1..frame_generation = complete frame version it contains. */
	struct {
		DtwDrawable *drawable;
		guint64 generation;
	} known[4];
	guint n_known;
	guint64 frame_generation;
	guint direct_frames;
	guint direct_partial_frames;
	guint direct_full_frames;
	guint sync_copies;
	guint64 sync_pixels;
	guint fallback_frames;

	/* CSD protocol state: window geometry, opaque region and ARGB format. */
	gboolean geometry_sent;
	int32_t geom_x;
	int32_t geom_y;
	int32_t geom_w;
	int32_t geom_h;
	gboolean opaque_valid;
	DtwRect opaque[8];
	guint n_opaque;
	guint opaque_updates;
	gboolean alpha;
} WaylandSurface;

typedef enum {
	DTK_WL_STATE_DISCONNECTED = 0,
	DTK_WL_STATE_CONNECTING,
	DTK_WL_STATE_CONNECTED,
} WaylandConnState;

/* Disposable per-connection state.  Everything reached through a DtwDisplay
 * pointer (and the input/clipboard serials tied to it) lives here and is
 * released on loss. */
struct WaylandConnection {
	WaylandDisplay *wd;

	DtwDisplay *dtw;
	GSource *source;
	guint source_id;
	GSource *connect_source;
	guint connect_source_id;
	gboolean in_dispatch;
	gboolean pending_loss;
	char pending_loss_msg[192];

	guint32 modifiers; /* raw XKB modifier mask from wl_keyboard */

	/* key repeat (active state; rate/delay settings are retained in wd) */
	guint repeat_source_id;
	gboolean repeat_active;
	GdkSurface *repeat_surface; /* owned */
	guint repeat_keyval;
	guint repeat_keycode;
	guint32 repeat_unicode;
	GdkModifierType repeat_state;
	GdkModifierType repeat_consumed;
	guint repeat_layout;
	guint repeat_level;
	gboolean repeat_is_modifier;

	/* scroll accumulation between axis events and pointer.frame */
	double scroll_dx;
	double scroll_dy;
	gboolean scroll_has_cont;
	double scroll_disc_dx;
	double scroll_disc_dy;
	double scroll_v120_dx;
	double scroll_v120_dy;
	gboolean scroll_has_disc;
	gboolean scroll_has_v120;
	gboolean scroll_stop_x;
	gboolean scroll_stop_y;
	guint32 scroll_source;
	gboolean scroll_has_source;

	/* touch slots with per-touch sequence lifetime (connection lifetime) */
	WaylandTouch touches[DTK_WL_MAX_TOUCHES];

	/* clipboard/data-device selection tied to the connection */
	uint32_t clipboard_source_id;
	uint32_t selection_offer_id;

	/* Active input serials for xdg_toplevel.move/resize. */
	uint32_t pointer_button_serial;
	guint pointer_buttons_down;
	uint32_t touch_down_serial;
	uint32_t keyboard_key_serial;
	guint keyboard_keys_down;
};

/* Persistent state retained across connection loss. */
struct WaylandDisplay {
	GdkDisplay *display; /* borrowed */
	WaylandConnection *conn; /* NULL while disconnected */
	char *socket_name; /* saved reconnect target, NULL if unreachable */
	gboolean reconnectable;
	WaylandConnState state;
	guint retry_attempt;
	guint retry_source_id;

	int32_t output_width;
	int32_t output_height;
	int32_t output_scale;

	/* retained key repeat configuration */
	gint32 repeat_rate;
	gint32 repeat_delay;

	/* desired clipboard text owned by the application */
	char *clipboard_own_text;

	guint disconnect_count;
	guint connect_count;
	guint failed_attempts;
	guint64 epoch;

	/* retained capability bits while disconnected */
	gboolean has_argb;
	gboolean has_decoration_manager;
};

typedef struct {
	GSource source;
	WaylandConnection *wc;
	gpointer fd_tag;
	gboolean reading;
	gboolean pending;
	gboolean failed;
} WaylandSource;

typedef struct {
	GSource source;
	WaylandConnection *wc;
	gpointer fd_tag;
	gboolean failed;
	gint64 deadline_ms;
} WaylandConnectSource;

static WaylandDisplay *wd_from_display(GdkDisplay *display)
{
	if (!display || !display->backend ||
	    strcmp(display->backend->name, "wayland") != 0)
		return NULL;
	return display->backend_data;
}

static WaylandSurface *ws_from_surface(GdkSurface *surface)
{
	if (!surface || !surface->display || !surface->display->backend ||
	    strcmp(surface->display->backend->name, "wayland") != 0)
		return NULL;
	return surface->backend_data;
}

static GdkSurface *gdk_surface_for_dtw(GdkDisplay *display, DtwSurface *dtw)
{
	if (!display || !dtw)
		return NULL;
	for (GList *l = display->surfaces; l; l = l->next) {
		GdkSurface *surface = l->data;
		WaylandSurface *ws = surface ? surface->backend_data : NULL;

		if (ws && ws->dtw == dtw)
			return surface;
	}
	return NULL;
}

static GdkModifierType map_modifiers(guint32 raw)
{
	GdkModifierType m = 0;

	if (raw & DTW_MOD_SHIFT)
		m |= GDK_SHIFT_MASK;
	if (raw & DTW_MOD_CAPS)
		m |= GDK_LOCK_MASK;
	if (raw & DTW_MOD_CTRL)
		m |= GDK_CONTROL_MASK;
	if (raw & DTW_MOD_ALT)
		m |= GDK_ALT_MASK;
	if (raw & DTW_MOD_NUM)
		m |= GDK_MOD2_MASK;
	if (raw & DTW_MOD_LOGO)
		m |= GDK_SUPER_MASK;
	return m;
}

static guint32 wd_effective_modifiers(WaylandConnection *wc)
{
	if (wc && wc->dtw)
		return dtw_display_get_modifiers(wc->dtw);
	return wc ? wc->modifiers : 0;
}

static gint64 wayland_now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (gint64)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* Forward declarations for functions defined later in this file. */
static void ws_reset_direct_tracking(WaylandSurface *ws);
static gboolean wayland_ensure_surface(GdkSurface *surface);
static void wayland_apply_cursor(WaylandSurface *ws, GdkCursor *cursor);
static void wayland_sync_monitors(GdkDisplay *display);
static void wayland_reconnect_start(WaylandDisplay *wd);
static const DtwCallbacks wayland_callbacks;

/* ------------------------------------------------------------------ */
/* Connection GSource integration                                      */
/* ------------------------------------------------------------------ */

static gboolean wayland_source_prepare(GSource *source, gint *timeout)
{
	WaylandSource *ws = (WaylandSource *)source;

	if (timeout)
		*timeout = -1;
	if (ws->failed || !ws->wc || !ws->wc->dtw)
		return FALSE;
	/* A previous prepare_read must always be paired with read/cancel. */
	if (ws->reading) {
		dtw_display_cancel_read(ws->wc->dtw);
		ws->reading = FALSE;
	}
	int r = dtw_display_prepare_read(ws->wc->dtw);

	if (r > 0) {
		ws->pending = TRUE;
		return TRUE;
	}
	if (r < 0) {
		ws->failed = TRUE;
		ws->pending = TRUE;
		return TRUE;
	}
	ws->reading = TRUE;
	ws->pending = FALSE;
	return FALSE;
}

static gboolean wayland_source_check(GSource *source)
{
	WaylandSource *ws = (WaylandSource *)source;

	if (ws->failed || ws->pending)
		return TRUE;
	if (!ws->reading || !ws->wc || !ws->wc->dtw)
		return FALSE;
	GIOCondition revents = g_source_query_unix_fd(source, ws->fd_tag);

	if (revents & (G_IO_IN | G_IO_HUP | G_IO_ERR)) {
		ws->reading = FALSE;
		if (dtw_display_read_events(ws->wc->dtw) < 0) {
			ws->failed = TRUE;
		} else {
			ws->pending = TRUE;
		}
		return TRUE;
	}
	dtw_display_cancel_read(ws->wc->dtw);
	ws->reading = FALSE;
	return FALSE;
}

static void wayland_connection_lost(WaylandDisplay *wd, const char *reason);
static void wayland_connection_failed(WaylandConnection *wc, const char *reason);
static void wayland_connection_restore(WaylandConnection *wc);

static gboolean wayland_source_dispatch(GSource *source, GSourceFunc callback,
					gpointer user_data)
{
	(void)callback;
	(void)user_data;
	WaylandSource *ws = (WaylandSource *)source;
	WaylandConnection *wc = ws->wc;
	DTK_PROFILER_SCOPE("GDK", "wayland.dispatch", "dispatch pending");

	ws->pending = FALSE;
	if (!wc || !wc->dtw || !wc->wd) {
		ws->failed = TRUE;
		return G_SOURCE_REMOVE;
	}
	if (ws->failed || !wc->dtw) {
		char msg[256];

		snprintf(msg, sizeof(msg), "%s",
			 wc->dtw ? (dtw_display_get_error_message(wc->dtw) ?: "unknown error") :
				   "connection closed");
		wayland_connection_lost(wc->wd, msg);
		return G_SOURCE_REMOVE;
	}
	WaylandDisplay *wd = wc->wd;

	wc->in_dispatch = TRUE;
	int n = dtw_display_dispatch_pending(wc->dtw);

	wc->in_dispatch = FALSE;
	if (n < 0) {
		char msg[256];

		snprintf(msg, sizeof(msg), "%s",
			 dtw_display_get_error_message(wc->dtw) ?: "unknown error");
		wayland_connection_lost(wd, msg);
		return G_SOURCE_REMOVE;
	}
	if (wc->pending_loss) {
		char msg[sizeof(wc->pending_loss_msg)];

		snprintf(msg, sizeof(msg), "%s", wc->pending_loss_msg);
		wayland_connection_lost(wd, msg);
		return G_SOURCE_REMOVE;
	}
	if (dtw_display_flush(wc->dtw) < 0 && errno != EAGAIN) {
		char msg[256];

		snprintf(msg, sizeof(msg), "%s",
			 dtw_display_get_error_message(wc->dtw) ?: "socket error");
		wayland_connection_lost(wd, msg);
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void wayland_source_finalize(GSource *source)
{
	WaylandSource *ws = (WaylandSource *)source;

	if (ws->reading && ws->wc && ws->wc->dtw) {
		dtw_display_cancel_read(ws->wc->dtw);
		ws->reading = FALSE;
	}
	ws->wc = NULL;
}

static GSourceFuncs wayland_source_funcs = {
	.prepare = wayland_source_prepare,
	.check = wayland_source_check,
	.dispatch = wayland_source_dispatch,
	.finalize = wayland_source_finalize,
};

/* Nonblocking reconnect handshake source. */
static gboolean wayland_connect_source_prepare(GSource *source, gint *timeout)
{
	WaylandConnectSource *cs = (WaylandConnectSource *)source;

	if (timeout)
		*timeout = -1;
	if (cs->failed || !cs->wc || !cs->wc->dtw)
		return FALSE;
	gint64 now = wayland_now_ms();
	gint64 remain = cs->deadline_ms > now ? cs->deadline_ms - now : 0;

	if (timeout)
		*timeout = remain > G_MAXINT ? G_MAXINT : (gint)remain;
	if (remain <= 0)
		return TRUE;
	return FALSE;
}

static gboolean wayland_connect_source_check(GSource *source)
{
	WaylandConnectSource *cs = (WaylandConnectSource *)source;

	if (cs->failed || !cs->wc || !cs->wc->dtw)
		return FALSE;
	if (wayland_now_ms() >= cs->deadline_ms)
		return TRUE;
	GIOCondition revents = g_source_query_unix_fd(source, cs->fd_tag);

	return (revents & (G_IO_IN | G_IO_OUT | G_IO_HUP | G_IO_ERR | G_IO_NVAL)) != 0;
}

static gboolean wayland_connect_source_dispatch(GSource *source, GSourceFunc callback,
					       gpointer user_data)
{
	(void)callback;
	(void)user_data;
	WaylandConnectSource *cs = (WaylandConnectSource *)source;
	WaylandConnection *wc = cs->wc;

	if (!wc || !wc->dtw) {
		cs->failed = TRUE;
		return G_SOURCE_REMOVE;
	}
	if (wayland_now_ms() >= cs->deadline_ms) {
		char msg[256] = "connection handshake timed out";

		wayland_connection_failed(wc, msg);
		return G_SOURCE_REMOVE;
	}
	bool need_write = false;
	int r = dtw_display_connect_step(wc->dtw, &need_write);

	if (r == 1) {
		wayland_connection_restore(wc);
		return G_SOURCE_REMOVE;
	}
	if (r < 0) {
		char msg[256];

		snprintf(msg, sizeof(msg), "%s",
			 dtw_display_get_error_message(wc->dtw) ?: "connection failed");
		wayland_connection_failed(wc, msg);
		return G_SOURCE_REMOVE;
	}
	GIOCondition events = G_IO_IN | G_IO_HUP | G_IO_ERR;

	if (need_write)
		events |= G_IO_OUT;
	g_source_modify_unix_fd(source, cs->fd_tag, events);
	return G_SOURCE_CONTINUE;
}

static void wayland_connect_source_finalize(GSource *source)
{
	WaylandConnectSource *cs = (WaylandConnectSource *)source;

	cs->wc = NULL;
}

static GSourceFuncs wayland_connect_source_funcs = {
	.prepare = wayland_connect_source_prepare,
	.check = wayland_connect_source_check,
	.dispatch = wayland_connect_source_dispatch,
	.finalize = wayland_connect_source_finalize,
};

static void wayland_cancel_retry(WaylandDisplay *wd)
{
	if (wd->retry_source_id) {
		g_source_remove(wd->retry_source_id);
		wd->retry_source_id = 0;
	}
}

static guint wayland_retry_delay_ms(WaylandDisplay *wd)
{
	guint shift = wd->retry_attempt > 6 ? 6 : wd->retry_attempt;
	guint delay = DTK_WL_RECONNECT_MIN_MS << shift;

	if (delay > DTK_WL_RECONNECT_MAX_MS)
		delay = DTK_WL_RECONNECT_MAX_MS;
	return delay;
}

static gboolean wayland_retry_timeout(gpointer data)
{
	WaylandDisplay *wd = data;

	wd->retry_source_id = 0;
	if (wd->state != DTK_WL_STATE_DISCONNECTED)
		return G_SOURCE_REMOVE;
	wayland_reconnect_start(wd);
	return G_SOURCE_REMOVE;
}

static void wayland_schedule_retry(WaylandDisplay *wd)
{
	if (!wd->reconnectable || !wd->socket_name)
		return;
	if (wd->state != DTK_WL_STATE_DISCONNECTED || wd->retry_source_id)
		return;
	guint delay = wayland_retry_delay_ms(wd);

	wd->retry_source_id = g_timeout_add(delay, wayland_retry_timeout, wd);
}

static void wayland_connection_teardown(WaylandDisplay *wd, const char *reason,
					gboolean log_loss)
{
	WaylandConnection *wc = wd->conn;

	if (!wc)
		return;
	wd->conn = NULL;
	wd->state = DTK_WL_STATE_DISCONNECTED;
	if (wc->connect_source) {
		WaylandConnectSource *cs = (WaylandConnectSource *)wc->connect_source;

		cs->wc = NULL;
		g_source_destroy(wc->connect_source);
		g_source_unref(wc->connect_source);
		wc->connect_source = NULL;
		wc->connect_source_id = 0;
	}
	if (wc->source) {
		WaylandSource *src = (WaylandSource *)wc->source;

		src->wc = NULL;
		g_source_destroy(wc->source);
		g_source_unref(wc->source);
		wc->source = NULL;
		wc->source_id = 0;
	}
	if (wc->repeat_source_id) {
		g_source_remove(wc->repeat_source_id);
		wc->repeat_source_id = 0;
	}
	wc->repeat_active = FALSE;
	g_clear_object(&wc->repeat_surface);
	for (guint i = 0; i < DTK_WL_MAX_TOUCHES; i++) {
		g_clear_object(&wc->touches[i].surface);
		wc->touches[i].active = FALSE;
	}
	/* Detach GDK surfaces from the disposable protocol objects before the
	 * DtwDisplay (and its DtwSurfaces) is destroyed. */
	if (wd->display) {
		for (GList *l = wd->display->surfaces; l; l = l->next) {
			GdkSurface *surface = l->data;
			WaylandSurface *ws = surface ? surface->backend_data : NULL;

			if (!ws)
				continue;
			DtkRendererSession *session =
				dtk_gdk_surface_get_renderer_session(surface);
			if (session)
				dtk_renderer_session_connection_lost(session);
			if (ws->dtw) {
				ws_reset_direct_tracking(ws);
				ws->dtw = NULL;
			}
			ws->configured = FALSE;
			ws->in_configure = FALSE;
			ws->alpha = FALSE;
			ws->geometry_sent = FALSE;
			ws->opaque_valid = FALSE;
			ws->n_opaque = 0;
			ws->last_popup_token = 0;
			if (ws->shown)
				ws->pending_present = TRUE;
		}
	}
	if (wc->dtw) {
		dtw_display_disconnect(wc->dtw);
		wc->dtw = NULL;
	}
	wc->clipboard_source_id = 0;
	wc->selection_offer_id = 0;
	g_free(wc);
	wd->disconnect_count++;
	wd->epoch++;
	if (log_loss) {
		if (wd->reconnectable && wd->socket_name)
			g_warning("wayland: connection lost (%s); will reconnect",
				  reason ? reason : "unknown error");
		else
			g_warning("wayland: connection lost (%s)",
				  reason ? reason : "unknown error");
	}
}

/* Per-window DtkRendererSession objects receive connection_lost in
 * wayland_connection_teardown() and connection_restored after each surface is
 * recreated in wayland_restore_surfaces(), with the new connection epoch as
 * the surface serial, so presentation resources are released/recreated
 * without touching widget or GtkWindow state. */
static void wayland_connection_lost(WaylandDisplay *wd, const char *reason)
{
	if (!wd || !wd->conn)
		return;
	char msg[256];

	snprintf(msg, sizeof(msg), "%s", reason ? reason : "unknown error");
	wayland_connection_teardown(wd, msg, TRUE);
	wd->retry_attempt = 0;
	wayland_schedule_retry(wd);
}

/* Flush a connected WaylandConnection.  Fatal write errors mark the
 * connection lost; while dispatching DtwDisplay events the teardown is
 * deferred to the outer GSource dispatch so the transport never frees its
 * object/live-surface tables inside a callback iteration. */
static gboolean wayland_flush_or_lose(WaylandConnection *wc, const char *context)
{
	if (!wc || !wc->dtw)
		return TRUE;
	int r = dtw_display_flush(wc->dtw);

	if (r == 0 || (r < 0 && errno == EAGAIN))
		return TRUE;
	char msg[sizeof(wc->pending_loss_msg)];

	snprintf(msg, sizeof(msg), "%s: %s", context ? context : "Wayland flush failed",
		 dtw_display_get_error_message(wc->dtw) ?: "socket error");
	if (wc->in_dispatch) {
		wc->pending_loss = TRUE;
		snprintf(wc->pending_loss_msg, sizeof(wc->pending_loss_msg), "%s", msg);
	} else if (wc->wd) {
		wayland_connection_lost(wc->wd, msg);
	}
	return FALSE;
}

static void wayland_connection_failed(WaylandConnection *wc, const char *reason)
{
	if (!wc)
		return;
	WaylandDisplay *wd = wc->wd;

	if (wd->conn == wc)
		wd->conn = NULL;
	wd->state = DTK_WL_STATE_DISCONNECTED;
	if (wc->connect_source) {
		WaylandConnectSource *cs = (WaylandConnectSource *)wc->connect_source;

		cs->wc = NULL;
		g_source_destroy(wc->connect_source);
		g_source_unref(wc->connect_source);
		wc->connect_source = NULL;
		wc->connect_source_id = 0;
	}
	if (wc->dtw) {
		dtw_display_disconnect(wc->dtw);
		wc->dtw = NULL;
	}
	g_free(wc);
	wd->failed_attempts++;
	wd->retry_attempt++;
	if (wd->retry_attempt <= 1)
		g_message("wayland: reconnect attempt failed: %s",
			  reason ? reason : "unknown error");
	else
		g_debug("wayland: reconnect attempt failed: %s",
			reason ? reason : "unknown error");
	wayland_schedule_retry(wd);
}

static void wayland_restore_surfaces(WaylandDisplay *wd)
{
	GdkDisplay *display = wd->display;
	WaylandConnection *wc = wd->conn;
	guint restored = 0;

	if (!display || !wc || !wc->dtw)
		return;
	/* Recreate toplevels before popups so xdg_popup parents exist. */
	for (int pass = 0; pass < 2; pass++) {
		for (GList *l = display->surfaces; l; l = l->next) {
			GdkSurface *surface = l->data;

			if (!surface || surface->destroyed)
				continue;
			WaylandSurface *ws = surface->backend_data;

			if (!ws || !ws->shown)
				continue;
			if (surface->is_popup != (pass == 1))
				continue;
			if (!wayland_ensure_surface(surface)) {
				g_warning("wayland: failed to restore surface '%s'",
					  surface->title ? surface->title : "");
				continue;
			}
			if (surface->is_popup)
				surface->popup_done = FALSE;
			ws->pending_present = TRUE;
			int w = surface->width > 0 ? surface->width :
				(surface->is_popup ? surface->popup_width : 640);
			int h = surface->height > 0 ? surface->height :
				(surface->is_popup ? surface->popup_height : 480);

			if (w > 0 && h > 0)
				dtk_region_add_xywh(&ws->pending_damage, 0, 0, w, h);
			if (surface->cursor)
				wayland_apply_cursor(ws, surface->cursor);
			DtkRendererSession *session =
				dtk_gdk_surface_get_renderer_session(surface);
			if (session) {
				DtkRendererSurfaceInfo info = {
					.display = surface->display,
					.surface = surface,
					.serial = wd->epoch,
				};
				GError *session_error = NULL;
				if (!dtk_renderer_session_connection_restored(
					    session, &info, &session_error)) {
					g_debug("wayland: renderer session restore failed: %s",
						session_error ? session_error->message : "unknown");
					g_clear_error(&session_error);
				}
			}
			gdk_surface_request_layout(surface);
			gdk_surface_queue_render(surface);
			restored++;
		}
	}
	if (wc->dtw)
		(void)dtw_display_flush(wc->dtw);
	g_message("wayland: connection restored (%u surface%s)", restored,
		  restored == 1 ? "" : "s");
}

static void wayland_connection_install_source(WaylandConnection *wc)
{
	WaylandSource *source =
		(WaylandSource *)g_source_new(&wayland_source_funcs, sizeof(WaylandSource));

	source->wc = wc;
	source->fd_tag = g_source_add_unix_fd((GSource *)source,
					      dtw_display_get_fd(wc->dtw),
					      G_IO_IN | G_IO_HUP | G_IO_ERR);
	wc->source = (GSource *)source;
	wc->source_id = g_source_attach(wc->source, NULL);
}

static void wayland_connection_restore(WaylandConnection *wc)
{
	WaylandDisplay *wd = wc->wd;
	GdkDisplay *display = wd->display;

	if (wc->connect_source) {
		WaylandConnectSource *cs = (WaylandConnectSource *)wc->connect_source;

		cs->wc = NULL;
		g_source_destroy(wc->connect_source);
		g_source_unref(wc->connect_source);
		wc->connect_source = NULL;
		wc->connect_source_id = 0;
	}
	wd->state = DTK_WL_STATE_CONNECTED;
	wd->retry_attempt = 0;
	wd->connect_count++;
	wd->epoch++;
	dtw_display_set_callbacks(wc->dtw, &wayland_callbacks, display);
	wd->has_argb = dtw_display_has_format(wc->dtw, DTW_FORMAT_ARGB8888);
	wd->has_decoration_manager = dtw_surface_has_decoration_manager(wc->dtw);
	wayland_connection_install_source(wc);
	wayland_sync_monitors(display);
	dtk_gdk_wayland_sync_seat(display);
	if (dtw_display_get_output_count(wc->dtw) > 0) {
		DtwOutput *out = dtw_display_get_output(wc->dtw, 0);

		if (out) {
			wd->output_width = dtw_output_get_width(out);
			wd->output_height = dtw_output_get_height(out);
			wd->output_scale = dtw_output_get_scale(out);
			if (wd->output_scale < 1)
				wd->output_scale = 1;
		}
	}
	/* Restore may fail mid-way if the new compositor drops us again; defer
	 * teardown until all protocol recreations have unwound. */
	wc->in_dispatch = TRUE;
	wayland_restore_surfaces(wd);
	wc->in_dispatch = FALSE;
	if (wc->pending_loss) {
		char msg[sizeof(wc->pending_loss_msg)];

		snprintf(msg, sizeof(msg), "%s", wc->pending_loss_msg);
		wayland_connection_lost(wd, msg);
	}
}

static void wayland_reconnect_start(WaylandDisplay *wd)
{
	char errbuf[256] = { 0 };

	if (!wd || wd->conn || wd->state != DTK_WL_STATE_DISCONNECTED)
		return;
	if (!wd->reconnectable || !wd->socket_name)
		return;
	wayland_cancel_retry(wd);
	DtwDisplay *dtw = dtw_display_connect_begin(wd->socket_name, errbuf,
						    sizeof(errbuf));

	if (!dtw) {
		wd->failed_attempts++;
		wd->retry_attempt++;
		if (wd->retry_attempt <= 1)
			g_message("wayland: reconnect attempt failed: %s",
				  errbuf[0] ? errbuf : "unknown error");
		else
			g_debug("wayland: reconnect attempt failed: %s",
				errbuf[0] ? errbuf : "unknown error");
		wayland_schedule_retry(wd);
		return;
	}
	WaylandConnection *wc = g_new0(WaylandConnection, 1);

	wc->wd = wd;
	wc->dtw = dtw;
	wd->conn = wc;
	wd->state = DTK_WL_STATE_CONNECTING;
	bool need_write = false;
	int r = dtw_display_connect_step(wc->dtw, &need_write);

	if (r == 1) {
		wayland_connection_restore(wc);
		return;
	}
	if (r < 0) {
		char msg[256];

		snprintf(msg, sizeof(msg), "%s",
			 dtw_display_get_error_message(wc->dtw) ?: "connection failed");
		wayland_connection_failed(wc, msg);
		return;
	}
	WaylandConnectSource *cs =
		(WaylandConnectSource *)g_source_new(&wayland_connect_source_funcs,
						     sizeof(WaylandConnectSource));
	GIOCondition events = G_IO_IN | G_IO_HUP | G_IO_ERR;

	if (need_write)
		events |= G_IO_OUT;
	cs->wc = wc;
	cs->deadline_ms = wayland_now_ms() + DTK_WL_CONNECT_TIMEOUT_MS;
	cs->fd_tag = g_source_add_unix_fd((GSource *)cs, dtw_display_get_fd(wc->dtw),
					  events);
	wc->connect_source = (GSource *)cs;
	wc->connect_source_id = g_source_attach(wc->connect_source, NULL);
}

/* ------------------------------------------------------------------ */
/* Public internal test/debug lifecycle hooks                          */
/* ------------------------------------------------------------------ */

void dtk_gdk_wayland_connection_drop(GdkDisplay *display, gboolean schedule_reconnect)
{
	WaylandDisplay *wd = wd_from_display(display);

	if (!wd || !wd->conn)
		return;
	wayland_cancel_retry(wd);
	wayland_connection_teardown(wd, "application request", TRUE);
	wd->retry_attempt = 0;
	if (schedule_reconnect)
		wayland_schedule_retry(wd);
}

gboolean dtk_gdk_wayland_connection_reconnect(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);

	if (!wd)
		return FALSE;
	if (wd->state == DTK_WL_STATE_CONNECTED)
		return TRUE;
	wayland_reconnect_start(wd);
	return wd->state != DTK_WL_STATE_DISCONNECTED;
}

gboolean dtk_gdk_wayland_connection_is_connected(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);

	return wd && wd->state == DTK_WL_STATE_CONNECTED && wd->conn &&
	       wd->conn->dtw;
}

gboolean dtk_gdk_wayland_connection_is_connecting(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);

	return wd && wd->state == DTK_WL_STATE_CONNECTING;
}

void dtk_gdk_wayland_connection_get_stats(GdkDisplay *display, guint *disconnects,
					  guint *connects, guint *failed_attempts,
					  guint64 *epoch)
{
	WaylandDisplay *wd = wd_from_display(display);

	if (disconnects)
		*disconnects = wd ? wd->disconnect_count : 0;
	if (connects)
		*connects = wd ? wd->connect_count : 0;
	if (failed_attempts)
		*failed_attempts = wd ? wd->failed_attempts : 0;
	if (epoch)
		*epoch = wd ? wd->epoch : 0;
}

/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* Surface presentation                                                */
/* ------------------------------------------------------------------ */

static void ws_merge_damage(WaylandSurface *ws, const DtkRegion *damage)
{
	if (damage)
		dtk_region_union(&ws->pending_damage, damage);
}

static void ws_clear_damage(WaylandSurface *ws)
{
	dtk_region_clear(&ws->pending_damage);
}

static int ws_build_dtw_damage_region(const DtkRegion *region, int width, int height,
				      DtwRect **out)
{
	*out = NULL;
	if (!region || region->n_rects == 0 || region->n_rects > 16)
		return 0; /* full-surface damage */
	if (width <= 0 || height <= 0)
		return 0;
	DtwRect *rects = g_new0(DtwRect, region->n_rects);
	int count = 0;

	for (guint i = 0; i < region->n_rects; i++) {
		DtkRect r = region->rects[i];
		DtkRect bounds = { 0, 0, width, height };
		DtkRect clipped;

		if (!dtk_rect_intersect(&r, &bounds, &clipped))
			continue;
		rects[count].x = clipped.x;
		rects[count].y = clipped.y;
		rects[count].width = clipped.width;
		rects[count].height = clipped.height;
		count++;
	}
	if (count == 0) {
		g_free(rects);
		return 0;
	}
	*out = rects;
	return count;
}

static gboolean ws_drawable_valid(const DtwDrawable *drawable, int width, int height)
{
	if (!drawable || !drawable->data || width <= 0 || height <= 0)
		return FALSE;
	if (drawable->width != (uint32_t)width || drawable->height != (uint32_t)height)
		return FALSE;
	if (drawable->stride < (uint32_t)width * 4u)
		return FALSE;
	if ((uint64_t)drawable->stride * (uint64_t)drawable->height > (uint64_t)SIZE_MAX)
		return FALSE;
	return TRUE;
}

static guint64 ws_copy_drawable_region(DtwDrawable *dst, const DtwDrawable *src,
				       const DtkRegion *region, int width, int height)
{
	if (!ws_drawable_valid(dst, width, height) ||
	    !ws_drawable_valid(src, width, height) || !region || region->n_rects == 0)
		return 0;
	DtkPaintSurface d = {
		.width = (int)dst->width,
		.height = (int)dst->height,
		.stride = (int)dst->stride,
		.pixels = dst->data,
		.format = DTK_PAINT_XRGB8888,
	};
	DtkPaintSurface s = {
		.width = (int)src->width,
		.height = (int)src->height,
		.stride = (int)src->stride,
		.pixels = src->data,
		.format = DTK_PAINT_XRGB8888,
	};
	DtkRect bounds = { 0, 0, width, height };
	guint64 pixels = 0;

	for (guint i = 0; i < region->n_rects; i++) {
		DtkRect clip;

		if (!dtk_rect_intersect(&region->rects[i], &bounds, &clip))
			continue;
		dtk_paint_surface_copy(&d, &s, &clip);
		pixels += (guint64)clip.width * (guint64)clip.height;
	}
	return pixels;
}

static void ws_reset_direct_tracking(WaylandSurface *ws)
{
	if (!ws)
		return;
	if (ws->surface) {
		GskRenderer *renderer = dtk_gdk_surface_get_renderer(ws->surface);

		if (renderer &&
		    dtk_gsk_renderer_get_target(renderer) == &ws->direct_surface)
			dtk_gsk_renderer_detach_external_target(renderer);
	}
	ws->direct_active = FALSE;
	ws->direct_preserve = FALSE;
	ws->direct_drawable = NULL;
	ws->last_complete = NULL;
	ws->n_known = 0;
	ws->frame_generation = 0;
	memset(ws->known, 0, sizeof(ws->known));
	memset(&ws->direct_surface, 0, sizeof(ws->direct_surface));
	dtk_region_clear(&ws->last_presented_damage);
}

static gboolean ws_want_alpha(WaylandSurface *ws, GdkSurface *surface)
{
	if (!ws || !ws->dtw || !surface)
		return FALSE;
	if (!surface->csd_enabled)
		return FALSE;
	DtwDisplay *dtw_display = dtw_surface_get_display(ws->dtw);
	return dtw_display_has_format(dtw_display, DTW_FORMAT_ARGB8888);
}

static void ws_sync_alpha(WaylandSurface *ws, GdkSurface *surface)
{
	if (!ws || !ws->dtw || surface->is_popup)
		return;
	gboolean want = ws_want_alpha(ws, surface);
	if (want == ws->alpha)
		return;
	if (!dtw_surface_set_alpha(ws->dtw, want))
		return;
	ws->alpha = want;
	ws_reset_direct_tracking(ws);
}

static void ws_build_opaque_rects(const GdkSurface *surface, DtwRect *rects,
				  guint *n_rects)
{
	int sw = surface->width;
	int sh = surface->height;
	int l = surface->csd_enabled ? surface->shadow_left : 0;
	int t = surface->csd_enabled ? surface->shadow_top : 0;
	int r = surface->csd_enabled ? surface->shadow_right : 0;
	int b = surface->csd_enabled ? surface->shadow_bottom : 0;
	int x = l;
	int y = t;
	int w = sw - l - r;
	int h = sh - t - b;
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;
	int radius = surface->csd_enabled ? surface->csd_radius : 0;
	*n_rects = 0;
	if (radius > 0 && w > 2 * radius && h > 2 * radius) {
		/* Approximate the rounded body with three opaque bands; pixels in
		 * the anti-aliased corners and outside the shadow stay transparent. */
		int band = radius;
		rects[(*n_rects)++] = (DtwRect){ x + band, y, w - 2 * band, band };
		rects[(*n_rects)++] = (DtwRect){ x, y + band, w, h - 2 * band };
		rects[(*n_rects)++] =
			(DtwRect){ x + band, y + h - band, w - 2 * band, band };
	} else {
		rects[(*n_rects)++] = (DtwRect){ x, y, w, h };
	}
}

static void ws_update_csd_protocol(WaylandSurface *ws, GdkSurface *surface)
{
	if (!ws || !ws->dtw || !surface || surface->is_popup || surface->destroyed)
		return;
	int sw = surface->width;
	int sh = surface->height;
	if (sw <= 0 || sh <= 0)
		return;
	int l = surface->csd_enabled ? surface->shadow_left : 0;
	int t = surface->csd_enabled ? surface->shadow_top : 0;
	int r = surface->csd_enabled ? surface->shadow_right : 0;
	int b = surface->csd_enabled ? surface->shadow_bottom : 0;
	int gx = l;
	int gy = t;
	int gw = sw - l - r;
	int gh = sh - t - b;
	if (gw < 1) {
		gx = 0;
		gw = sw;
	}
	if (gh < 1) {
		gy = 0;
		gh = sh;
	}
	if (!ws->geometry_sent || ws->geom_x != gx || ws->geom_y != gy ||
	    ws->geom_w != gw || ws->geom_h != gh) {
		if (dtw_surface_set_window_geometry(ws->dtw, gx, gy, gw, gh)) {
			ws->geometry_sent = TRUE;
			ws->geom_x = gx;
			ws->geom_y = gy;
			ws->geom_w = gw;
			ws->geom_h = gh;
		}
	}
	DtwRect rects[8];
	guint n = 0;
	if (surface->csd_enabled) {
		ws_build_opaque_rects(surface, rects, &n);
	} else {
		n = 0;
	}
	gboolean changed = n != ws->n_opaque;
	if (!changed) {
		for (guint i = 0; i < n; i++) {
			if (rects[i].x != ws->opaque[i].x || rects[i].y != ws->opaque[i].y ||
			    rects[i].width != ws->opaque[i].width ||
			    rects[i].height != ws->opaque[i].height) {
				changed = TRUE;
				break;
			}
		}
	}
	if (changed) {
		if (n > 0) {
			if (dtw_surface_set_opaque_region(ws->dtw, rects, n)) {
				memcpy(ws->opaque, rects, n * sizeof(DtwRect));
				ws->n_opaque = n;
				ws->opaque_valid = TRUE;
				ws->opaque_updates++;
			}
		} else if (ws->opaque_valid) {
			if (dtw_surface_set_opaque_region(ws->dtw, NULL, 0)) {
				ws->n_opaque = 0;
				ws->opaque_valid = FALSE;
				ws->opaque_updates++;
			}
		}
	}
}

static int ws_track_find(WaylandSurface *ws, DtwDrawable *drawable, gboolean add)
{
	if (!ws || !drawable)
		return -1;
	for (guint i = 0; i < ws->n_known; i++) {
		if (ws->known[i].drawable == drawable)
			return (int)i;
	}
	if (!add || ws->n_known >= G_N_ELEMENTS(ws->known))
		return -1;
	ws->known[ws->n_known].drawable = drawable;
	ws->known[ws->n_known].generation = 0;
	return (int)ws->n_known++;
}

static void ws_track_mark_presented(WaylandSurface *ws, DtwDrawable *drawable)
{
	if (!ws || !drawable)
		return;
	int idx = ws_track_find(ws, drawable, TRUE);
	ws->frame_generation++;
	if (ws->frame_generation == 0)
		ws->frame_generation = 1;
	if (idx >= 0)
		ws->known[idx].generation = ws->frame_generation;
	ws->last_complete = drawable;
}

static void ws_track_invalidate(WaylandSurface *ws, DtwDrawable *drawable)
{
	if (!ws || !drawable)
		return;
	int idx = ws_track_find(ws, drawable, FALSE);
	if (idx >= 0)
		ws->known[idx].generation = 0;
}

static void wayland_flush_pending(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->pending_present || !ws->dtw || !ws->shown ||
	    !ws->configured || !dtw_surface_is_configured(ws->dtw))
		return;
	if (ws->direct_active)
		return;
	DTK_PROFILER_SCOPE("GDK", "wayland.present", "wl_shm present");
	if (!dtk_region_is_empty(&surface->damage))
		ws_merge_damage(ws, &surface->damage);

	ws_sync_alpha(ws, surface);
	DTK_PROFILER_SCOPE_DECL(acquire_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(acquire_scope, "GDK", "wayland.buffer_acquire",
				  "size=%dx%d", surface->width, surface->height);
	DtwDrawable *drawable = dtw_surface_begin_paint(ws->dtw);
	DTK_PROFILER_SCOPE_END(acquire_scope);

	if (!drawable) {
		/* Both buffers in flight or surface not ready yet; retry on
		 * frame/buffer release/configure. */
		return;
	}

	GskRenderer *renderer = dtk_gdk_surface_get_renderer(surface);
	DtkPaintSurface *target = dtk_gsk_renderer_get_target(renderer);

	if (target && target->pixels && drawable->data) {
		DtkPaintSurface dst = {
			.width = (int)drawable->width,
			.height = (int)drawable->height,
			.stride = (int)drawable->stride,
			.pixels = drawable->data,
			.format = ws->alpha ? DTK_PAINT_ARGB8888 : DTK_PAINT_XRGB8888,
		};

		dtk_paint_surface_copy(&dst, target, NULL);
	}

	ws_update_csd_protocol(ws, surface);
	DtwRect *damage = NULL;
	int ndamage = ws_build_dtw_damage_region(
		&ws->pending_damage,
		drawable ? (int)drawable->width : surface->width,
		drawable ? (int)drawable->height : surface->height, &damage);

	DTK_PROFILER_SCOPE_DECL(commit_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(commit_scope, "GDK", "wayland.buffer_commit",
				  "rects=%d", ndamage);
	int present_r = dtw_surface_present(ws->dtw, damage, (size_t)ndamage);
	DTK_PROFILER_SCOPE_END(commit_scope);
	if (present_r < 0) {
		g_free(damage);
		g_warning("wayland: present failed: %s",
			  dtw_display_get_error_message(dtw_surface_get_display(ws->dtw))
				  ?: "unknown error");
		return;
	}
	/* Update the double-buffer tracking state from the damage actually
	 * passed to the compositor (0 rects means full-surface damage). */
	ws_track_mark_presented(ws, drawable);
	dtk_region_clear(&ws->last_presented_damage);
	if (ndamage > 0 && damage) {
		for (int i = 0; i < ndamage; i++)
			dtk_region_add_xywh(&ws->last_presented_damage, damage[i].x,
					    damage[i].y, damage[i].width,
					    damage[i].height);
	} else if (drawable->width > 0 && drawable->height > 0) {
		dtk_region_add_xywh(&ws->last_presented_damage, 0, 0,
				    (int)drawable->width, (int)drawable->height);
	}
	g_free(damage);
	ws->pending_present = FALSE;
	ws_clear_damage(ws);
	ws->presented++;
	ws->fallback_frames++;

	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc)
		(void)wayland_flush_or_lose(wc, "present flush");
}

static DtkPaintSurface *wayland_surface_acquire_direct(GdkSurface *surface, int width,
						       int height, int scale,
						       gboolean *out_preserve_pixels)
{
	if (out_preserve_pixels)
		*out_preserve_pixels = FALSE;
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->dtw || !ws->shown || !ws->configured ||
	    !dtw_surface_is_configured(ws->dtw))
		return NULL;
	if (scale != 1 || width <= 0 || height <= 0 || ws->direct_active)
		return NULL;
	if (surface->is_popup && surface->popup_done)
		return NULL;

	ws_sync_alpha(ws, surface);
	DTK_PROFILER_SCOPE_DECL(acquire_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(acquire_scope, "GDK", "wayland.buffer_acquire",
				  "size=%dx%d", width, height);
	DtwDrawable *drawable = dtw_surface_begin_paint(ws->dtw);
	DTK_PROFILER_SCOPE_END(acquire_scope);

	if (!ws_drawable_valid(drawable, width, height))
		return NULL;

	gboolean preserve = FALSE;
	gboolean force_full = ws->pending_present ||
			      !dtk_region_is_empty(&ws->pending_damage);

	int track_idx = ws_track_find(ws, drawable, TRUE);
	guint64 drawable_generation =
		track_idx >= 0 ? ws->known[track_idx].generation : 0;
	if (!force_full && ws->last_complete && ws->frame_generation > 0) {
		if (ws->last_complete == drawable &&
		    drawable_generation == ws->frame_generation) {
			/* Same buffer still holds the last complete frame. */
			preserve = TRUE;
		} else if (ws->frame_generation > 1 &&
			   drawable_generation == ws->frame_generation - 1 &&
			   ws_drawable_valid(ws->last_complete, width, height)) {
			/* Double buffering: the recycled back buffer holds the
			 * immediately previous complete frame.  Copy only the
			 * previous frame's logical damage from the latest
			 * complete buffer so non-damaged pixels match it before
			 * GSK renders the new partial damage directly into this
			 * buffer. */
			guint64 copied = ws_copy_drawable_region(
				drawable, ws->last_complete, &ws->last_presented_damage,
				width, height);
			ws->sync_copies++;
			ws->sync_pixels += copied;
			preserve = TRUE;
		}
	}

	ws->direct_surface.width = (int)drawable->width;
	ws->direct_surface.height = (int)drawable->height;
	ws->direct_surface.stride = (int)drawable->stride;
	ws->direct_surface.pixels = drawable->data;
	ws->direct_surface.format = ws->alpha ? DTK_PAINT_ARGB8888 : DTK_PAINT_XRGB8888;
	ws->direct_active = TRUE;
	ws->direct_preserve = preserve;
	ws->direct_drawable = drawable;
	if (out_preserve_pixels)
		*out_preserve_pixels = preserve;
	return &ws->direct_surface;
}

static gboolean wayland_surface_commit_direct(GdkSurface *surface,
					      const DtkRegion *damage)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->direct_active || !ws->direct_drawable || !ws->dtw) {
		if (ws) {
			ws->direct_active = FALSE;
			ws->direct_preserve = FALSE;
			ws->direct_drawable = NULL;
		}
		return FALSE;
	}
	DtwDrawable *drawable = ws->direct_drawable;
	DTK_PROFILER_SCOPE("GDK", "wayland.commit_direct", "commit wl_shm drawable");

	ws->direct_active = FALSE;
	ws->direct_drawable = NULL;
	ws_update_csd_protocol(ws, surface);
	DtwRect *rects = NULL;
	int nrects = ws_build_dtw_damage_region(damage, (int)drawable->width,
						(int)drawable->height, &rects);
	DTK_PROFILER_SCOPE_DECL(commit_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(commit_scope, "GDK", "wayland.buffer_commit",
				  "rects=%d direct=1", nrects);
	int present_r = dtw_surface_present(ws->dtw, rects, (size_t)nrects);
	DTK_PROFILER_SCOPE_END(commit_scope);
	if (present_r < 0) {
		g_free(rects);
		g_warning("wayland: present failed: %s",
			  dtw_display_get_error_message(dtw_surface_get_display(ws->dtw))
				  ?: "unknown error");
		ws->direct_preserve = FALSE;
		ws_track_invalidate(ws, drawable);
		ws->last_complete = NULL;
		dtk_region_clear(&ws->last_presented_damage);
		return FALSE;
	}

	gboolean full_frame = TRUE;
	if (nrects > 0 && rects) {
		full_frame = FALSE;
		if (nrects == 1 && rects[0].x <= 0 && rects[0].y <= 0 &&
		    rects[0].x + rects[0].width >= (int)drawable->width &&
		    rects[0].y + rects[0].height >= (int)drawable->height)
			full_frame = TRUE;
	}
	ws_track_mark_presented(ws, drawable);
	dtk_region_clear(&ws->last_presented_damage);
	if (nrects > 0 && rects) {
		for (int i = 0; i < nrects; i++)
			dtk_region_add_xywh(&ws->last_presented_damage, rects[i].x,
					    rects[i].y, rects[i].width, rects[i].height);
	} else if (drawable->width > 0 && drawable->height > 0) {
		dtk_region_add_xywh(&ws->last_presented_damage, 0, 0,
				    (int)drawable->width, (int)drawable->height);
	}
	g_free(rects);
	ws->pending_present = FALSE;
	ws_clear_damage(ws);
	ws->presented++;
	ws->direct_frames++;
	if (full_frame)
		ws->direct_full_frames++;
	else
		ws->direct_partial_frames++;
	ws->direct_preserve = FALSE;

	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc)
		(void)wayland_flush_or_lose(wc, "direct present flush");
	return TRUE;
}

static void wayland_surface_cancel_direct(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return;
	ws_track_invalidate(ws, ws->direct_drawable);
	ws->direct_active = FALSE;
	ws->direct_preserve = FALSE;
	ws->direct_drawable = NULL;
}

/* ------------------------------------------------------------------ */
/* Cursor helper                                                       */
/* ------------------------------------------------------------------ */

static void wayland_apply_cursor(WaylandSurface *ws, GdkCursor *cursor)
{
	if (!ws || !ws->surface || !ws->surface->display)
		return;
	WaylandDisplay *wd = wd_from_display(ws->surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return;
	if (!cursor) {
		(void)dtw_display_set_cursor(wc->dtw, NULL);
		return;
	}
	DtkCursorPixels pix;
	int size = gdk_display_get_default_cursor_size(ws->surface->display);
	int scale = ws->surface->scale > 0 ? ws->surface->scale : 1;

	if (!dtk_gdk_cursor_get_pixels(cursor, size, scale, &pix))
		return;
	DtwCursorImage img = {
		.width = (uint32_t)pix.width,
		.height = (uint32_t)pix.height,
		.hotspot_x = (uint32_t)pix.hotspot_x,
		.hotspot_y = (uint32_t)pix.hotspot_y,
		.pixels = pix.pixels,
	};

	(void)dtw_display_set_cursor(wc->dtw, &img);
	g_free(pix.pixels);
}

void dtk_gdk_wayland_surface_set_cursor(GdkSurface *surface, GdkCursor *cursor)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return;
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	wayland_apply_cursor(ws, cursor);
	if (wc)
		(void)wayland_flush_or_lose(wc, "cursor flush");
}

void dtk_gdk_wayland_surface_set_decorated(GdkSurface *surface, gboolean decorated)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->dtw || surface->is_popup)
		return;
	/* Request server-side decorations only when the window is decorated and
	 * not drawing client-side decorations itself. */
	gboolean want_server = decorated != FALSE && !surface->csd_enabled;
	dtw_surface_set_decorated(ws->dtw, want_server);
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc)
		(void)wayland_flush_or_lose(wc, "decoration flush");
}

/* ------------------------------------------------------------------ */
/* Scroll / output / seat helpers                                      */
/* ------------------------------------------------------------------ */

static GdkScrollDirection scroll_direction_for(double dx, double dy, gboolean stop_x,
					       gboolean stop_y)
{
	if (dy != 0.0) {
		if (fabs(dy) >= fabs(dx) || dx == 0.0)
			return dy > 0.0 ? GDK_SCROLL_DOWN : GDK_SCROLL_UP;
	}
	if (dx != 0.0)
		return dx > 0.0 ? GDK_SCROLL_RIGHT : GDK_SCROLL_LEFT;
	if (stop_y)
		return GDK_SCROLL_DOWN;
	if (stop_x)
		return GDK_SCROLL_RIGHT;
	return GDK_SCROLL_DOWN;
}

static void wayland_flush_scroll(WaylandDisplay *wd, GdkSurface *surface)
{
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (!wc || !surface || surface->destroyed) {
		if (wc) {
			wc->scroll_dx = wc->scroll_dy = 0.0;
			wc->scroll_disc_dx = wc->scroll_disc_dy = 0.0;
			wc->scroll_v120_dx = wc->scroll_v120_dy = 0.0;
			wc->scroll_has_cont = wc->scroll_has_disc = wc->scroll_has_v120 = FALSE;
			wc->scroll_stop_x = wc->scroll_stop_y = FALSE;
		}
		return;
	}
	double dx = 0.0, dy = 0.0;

	if (wc->scroll_has_cont) {
		dx = wc->scroll_dx;
		dy = wc->scroll_dy;
	} else if (wc->scroll_has_v120) {
		dx = wc->scroll_v120_dx;
		dy = wc->scroll_v120_dy;
	} else if (wc->scroll_has_disc) {
		dx = wc->scroll_disc_dx;
		dy = wc->scroll_disc_dy;
	}
	GdkScrollUnit unit = GDK_SCROLL_UNIT_CONTINUOUS;

	if (wc->scroll_has_source) {
		if (wc->scroll_source == DTW_POINTER_AXIS_SOURCE_WHEEL ||
		    wc->scroll_source == DTW_POINTER_AXIS_SOURCE_WHEEL_TILT)
			unit = GDK_SCROLL_UNIT_WHEEL;
		else if (wc->scroll_source == DTW_POINTER_AXIS_SOURCE_FINGER)
			unit = GDK_SCROLL_UNIT_FINGER;
		else
			unit = GDK_SCROLL_UNIT_CONTINUOUS;
	} else if ((wc->scroll_has_disc || wc->scroll_has_v120) && !wc->scroll_has_cont) {
		unit = GDK_SCROLL_UNIT_WHEEL;
	}
	if (dx != 0.0 || dy != 0.0) {
		GdkScrollDirection dir = scroll_direction_for(dx, dy, FALSE, FALSE);
		GdkEvent *event = dtk_gdk_event_new_scroll(
			wd->display, surface, surface->pointer_x, surface->pointer_y,
			map_modifiers(wd_effective_modifiers(wc)), dir, dx, dy, FALSE, unit);

		dtk_gdk_event_emit(wd->display, event);
		gdk_event_unref(event);
	}
	if (wc->scroll_stop_x || wc->scroll_stop_y) {
		if (wc->scroll_stop_y) {
			GdkScrollDirection dir =
				dy > 0.0 ? GDK_SCROLL_DOWN : (dy < 0.0 ? GDK_SCROLL_UP :
							      GDK_SCROLL_DOWN);
			GdkEvent *event = dtk_gdk_event_new_scroll(
				wd->display, surface, surface->pointer_x,
				surface->pointer_y,
				map_modifiers(wd_effective_modifiers(wc)), dir, 0.0, 0.0,
				TRUE, unit);

			dtk_gdk_event_emit(wd->display, event);
			gdk_event_unref(event);
		}
		if (wc->scroll_stop_x) {
			GdkScrollDirection dir =
				dx > 0.0 ? GDK_SCROLL_RIGHT : (dx < 0.0 ? GDK_SCROLL_LEFT :
								GDK_SCROLL_RIGHT);
			GdkEvent *event = dtk_gdk_event_new_scroll(
				wd->display, surface, surface->pointer_x,
				surface->pointer_y,
				map_modifiers(wd_effective_modifiers(wc)), dir, 0.0, 0.0,
				TRUE, unit);

			dtk_gdk_event_emit(wd->display, event);
			gdk_event_unref(event);
		}
	}
	wc->scroll_dx = wc->scroll_dy = 0.0;
	wc->scroll_disc_dx = wc->scroll_disc_dy = 0.0;
	wc->scroll_v120_dx = wc->scroll_v120_dy = 0.0;
	wc->scroll_has_cont = wc->scroll_has_disc = wc->scroll_has_v120 = FALSE;
	wc->scroll_stop_x = wc->scroll_stop_y = FALSE;
	wc->scroll_has_source = FALSE;
	wc->scroll_source = 0;
}

static void wayland_sync_monitors(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw || !display->monitor)
		return;
	size_t n = dtw_display_get_output_count(wc->dtw);

	if (n == 0)
		return;
	DtwOutput *out0 = dtw_display_get_output(wc->dtw, 0);

	if (out0) {
		GdkRectangle r = { dtw_output_get_x(out0), dtw_output_get_y(out0),
				   dtw_output_get_width(out0), dtw_output_get_height(out0) };

		if (r.width <= 0 || r.height <= 0)
			r = (GdkRectangle){ 0, 0, wd->output_width > 0 ? wd->output_width : 1280,
					    wd->output_height > 0 ? wd->output_height : 720 };
		dtk_gdk_monitor_set_info(display->monitor, &r,
					 dtw_output_get_scale(out0), dtw_output_get_model(out0));
	}
	/* Maintain extra monitors for outputs beyond the primary. */
	size_t extras_wanted = n > 1 ? n - 1 : 0;
	while ((size_t)g_list_length(display->extra_monitors) < extras_wanted) {
		GdkMonitor *mon = dtk_gdk_monitor_new(display);

		display->extra_monitors = g_list_append(display->extra_monitors, mon);
	}
	while ((size_t)g_list_length(display->extra_monitors) > extras_wanted) {
		GList *last = g_list_last(display->extra_monitors);
		gpointer data = last ? last->data : NULL;

		display->extra_monitors = g_list_delete_link(display->extra_monitors, last);
		g_clear_object(&data);
	}
	for (size_t i = 1; i < n; i++) {
		DtwOutput *out = dtw_display_get_output(wc->dtw, i);
		GdkMonitor *mon = g_list_nth_data(display->extra_monitors, (guint)(i - 1));

		if (!out || !mon)
			continue;
		GdkRectangle r = { dtw_output_get_x(out), dtw_output_get_y(out),
				   dtw_output_get_width(out), dtw_output_get_height(out) };

		if (r.width <= 0 || r.height <= 0)
			continue;
		dtk_gdk_monitor_set_info(mon, &r, dtw_output_get_scale(out),
					 dtw_output_get_model(out));
	}
}

void dtk_gdk_wayland_sync_monitors(GdkDisplay *display)
{
	wayland_sync_monitors(display);
}

void dtk_gdk_wayland_sync_seat(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw || !display->seat)
		return;
	uint32_t caps = dtw_display_get_seat_capabilities(wc->dtw);
	GdkSeatCapabilities gcaps = GDK_SEAT_CAPABILITY_NONE;

	if (caps & DTW_SEAT_CAPABILITY_POINTER)
		gcaps |= GDK_SEAT_CAPABILITY_POINTER;
	if (caps & DTW_SEAT_CAPABILITY_KEYBOARD)
		gcaps |= GDK_SEAT_CAPABILITY_KEYBOARD;
	if (caps & DTW_SEAT_CAPABILITY_TOUCH)
		gcaps |= GDK_SEAT_CAPABILITY_TOUCH;
	dtk_gdk_seat_set_capabilities(display->seat, gcaps);
}

/* ------------------------------------------------------------------ */
/* Wayland callbacks                                                   */
/* ------------------------------------------------------------------ */

static void cb_surface_configure(void *user_data, DtwSurface *dtw, uint32_t width,
				 uint32_t height, uint32_t states)
{
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	WaylandSurface *ws = surface->backend_data;

	if (!ws)
		return;

	if (surface->is_popup && surface->popup_done) {
		ws_reset_direct_tracking(ws);
		return;
	}
	if (states & DTW_STATE_MAXIMIZED)
		surface->state |= GDK_TOPLEVEL_STATE_MAXIMIZED;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_MAXIMIZED;
	if (states & DTW_STATE_FULLSCREEN)
		surface->state |= GDK_TOPLEVEL_STATE_FULLSCREEN;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_FULLSCREEN;
	if (states & DTW_STATE_ACTIVATED)
		surface->state |= GDK_TOPLEVEL_STATE_FOCUSED;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_FOCUSED;
	if (states & (DTW_STATE_TILED_LEFT | DTW_STATE_TILED_RIGHT |
		      DTW_STATE_TILED_TOP | DTW_STATE_TILED_BOTTOM))
		surface->state |= GDK_TOPLEVEL_STATE_TILED;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_TILED;
	if (states & DTW_STATE_SUSPENDED)
		surface->state |= GDK_TOPLEVEL_STATE_SUSPENDED;
	else
		surface->state &= ~GDK_TOPLEVEL_STATE_SUSPENDED;

	int w = (int)width;
	int h = (int)height;

	if (w <= 0 || h <= 0) {
		w = (int)dtw_surface_get_width(dtw);
		h = (int)dtw_surface_get_height(dtw);
	}
	/* xdg_toplevel configure sizes are in window-geometry coordinates
	 * (content, excluding client-side shadow margins). Add CSD margins to
	 * obtain the buffer/surface size; state-only/fallback configures already
	 * use the requested surface size. */
	if (w > 0 && h > 0 && surface->csd_enabled &&
	    dtw_surface_configure_had_size(dtw) &&
	    (surface->shadow_left || surface->shadow_top || surface->shadow_right ||
	     surface->shadow_bottom)) {
		w += surface->shadow_left + surface->shadow_right;
		h += surface->shadow_top + surface->shadow_bottom;
		if (w != (int)dtw_surface_get_width(dtw) ||
		    h != (int)dtw_surface_get_height(dtw))
			(void)dtw_surface_set_size(dtw, (uint32_t)w, (uint32_t)h);
	}
	gboolean size_changed = !ws->configured || w != surface->width ||
				h != surface->height;
	if (size_changed)
		ws_reset_direct_tracking(ws);
	ws->configured = TRUE;
	ws->configures++;
	ws->in_configure = TRUE;
	if (w > 0 && h > 0)
		dtk_gdk_surface_configure(surface, w, h);
	ws->in_configure = FALSE;
	if (size_changed)
		ws_clear_damage(ws);

	if (ws->shown && !surface->destroyed) {
		gdk_surface_request_layout(surface);
		gdk_surface_queue_render(surface);
	}
	if (ws->pending_present)
		wayland_flush_pending(surface);
}

static void cb_surface_decoration(void *user_data, DtwSurface *dtw, uint32_t mode)
{
	(void)mode;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed || !surface->mapped)
		return;
	/* GTK re-reads the effective decoration state during layout and
	 * switches CSD margins on or off as appropriate. */
	gdk_surface_request_layout(surface);
	gdk_surface_queue_render(surface);
}

static void cb_surface_close(void *user_data, DtwSurface *dtw)
{
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	GdkEvent *event = dtk_gdk_event_new_delete(surface);

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static void cb_surface_frame(void *user_data, DtwSurface *dtw, uint32_t time_ms)
{
	(void)time_ms;
	GdkSurface *surface = gdk_surface_for_dtw(user_data, dtw);
	WaylandSurface *ws = ws_from_surface(surface);

	if (ws && !surface->destroyed) {
		ws->frames++;
		DTK_PROFILER_MARKF("GDK", "wayland.frame_callback",
				   "frame=%u time_ms=%u", ws->frames, time_ms);
		wayland_flush_pending(surface);
	}
}

static void cb_surface_buffer_release(void *user_data, DtwSurface *dtw)
{
	GdkSurface *surface = gdk_surface_for_dtw(user_data, dtw);
	WaylandSurface *ws = ws_from_surface(surface);

	if (ws && !surface->destroyed) {
		ws->releases++;
		DTK_PROFILER_MARKF("GDK", "wayland.buffer_release", "releases=%u",
				   ws->releases);
		wayland_flush_pending(surface);
	}
}

static void cb_pointer_enter(void *user_data, DtwSurface *dtw, uint32_t serial,
			     uint32_t time_ms, double x, double y)
{
	(void)serial;
	(void)time_ms;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	surface->pointer_x = x;
	surface->pointer_y = y;
	surface->pointer_inside = TRUE;
	WaylandDisplay *wd = display->backend_data;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc && wc->dtw)
		wc->modifiers = dtw_display_get_modifiers(wc->dtw);
	WaylandSurface *ws = ws_from_surface(surface);

	if (ws && surface->cursor)
		wayland_apply_cursor(ws, surface->cursor);
	GdkEvent *event = dtk_gdk_event_new_pointer(
		display, GDK_ENTER_NOTIFY, surface, x, y, 0, map_modifiers(wd_effective_modifiers(wc)));

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static void cb_pointer_leave(void *user_data, DtwSurface *dtw, uint32_t serial,
			     uint32_t time_ms)
{
	(void)serial;
	(void)time_ms;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	surface->pointer_inside = FALSE;
	WaylandDisplay *wd = display->backend_data;
	WaylandConnection *wc = wd ? wd->conn : NULL;
	GdkEvent *event = dtk_gdk_event_new_pointer(
		display, GDK_LEAVE_NOTIFY, surface, -1.0, -1.0, 0,
		map_modifiers(wd_effective_modifiers(wc)));

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static void cb_pointer_motion(void *user_data, DtwSurface *dtw, uint32_t time_ms,
			      double x, double y)
{
	(void)time_ms;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	WaylandDisplay *wd = display->backend_data;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	surface->pointer_x = x;
	surface->pointer_y = y;
	surface->pointer_inside = TRUE;
	GdkEvent *event = dtk_gdk_event_new_pointer(
		display, GDK_MOTION_NOTIFY, surface, x, y, 0,
		map_modifiers(wd_effective_modifiers(wc)));

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static guint map_button(uint32_t button)
{
	switch (button) {
	case DTW_BTN_LEFT:
		return GDK_BUTTON_PRIMARY;
	case DTW_BTN_MIDDLE:
		return GDK_BUTTON_MIDDLE;
	case DTW_BTN_RIGHT:
		return GDK_BUTTON_SECONDARY;
	case DTW_BTN_SIDE:
		return 8;
	case DTW_BTN_EXTRA:
		return 9;
	default:
		return button;
	}
}

static void cb_pointer_button(void *user_data, DtwSurface *dtw, uint32_t serial,
			      uint32_t time_ms, uint32_t button, uint32_t state)
{
	(void)time_ms;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	WaylandDisplay *wd = display->backend_data;
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (wd) {
		if (state == DTW_BUTTON_STATE_PRESSED) {
			wc->pointer_button_serial = serial;
			if (wc->pointer_buttons_down < G_MAXUINT)
				wc->pointer_buttons_down++;
		} else if (state == DTW_BUTTON_STATE_RELEASED && wc->pointer_buttons_down > 0) {
			wc->pointer_buttons_down--;
			if (wc->pointer_buttons_down == 0)
				wc->pointer_button_serial = 0;
		}
	}
	GdkEvent *event = dtk_gdk_event_new_pointer(
		display,
		state == DTW_BUTTON_STATE_PRESSED ? GDK_BUTTON_PRESS : GDK_BUTTON_RELEASE,
		surface, surface->pointer_x, surface->pointer_y, map_button(button),
		map_modifiers(wd_effective_modifiers(wc)));

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static void cb_pointer_axis(void *user_data, DtwSurface *dtw, uint32_t time_ms, uint32_t axis,
			    double value)
{
	(void)time_ms;
	(void)dtw;
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd)
		return;
	if (axis == DTW_POINTER_AXIS_VERTICAL_SCROLL)
		wc->scroll_dy += value;
	else if (axis == DTW_POINTER_AXIS_HORIZONTAL_SCROLL)
		wc->scroll_dx += value;
	else
		return;
	wc->scroll_has_cont = TRUE;
}

static void cb_pointer_axis_source(void *user_data, DtwSurface *surface, uint32_t source)
{
	(void)surface;
	WaylandDisplay *wd = user_data ? ((GdkDisplay *)user_data)->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd)
		return;
	wc->scroll_source = source;
	wc->scroll_has_source = TRUE;
}

static void cb_pointer_axis_stop(void *user_data, DtwSurface *surface, uint32_t time_ms,
				 uint32_t axis)
{
	(void)surface;
	(void)time_ms;
	WaylandDisplay *wd = user_data ? ((GdkDisplay *)user_data)->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd)
		return;
	if (axis == DTW_POINTER_AXIS_VERTICAL_SCROLL)
		wc->scroll_stop_y = TRUE;
	else if (axis == DTW_POINTER_AXIS_HORIZONTAL_SCROLL)
		wc->scroll_stop_x = TRUE;
}

static void cb_pointer_axis_discrete(void *user_data, DtwSurface *surface, uint32_t axis,
				     int32_t discrete)
{
	(void)surface;
	WaylandDisplay *wd = user_data ? ((GdkDisplay *)user_data)->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd)
		return;
	if (!wc->scroll_has_disc) {
		wc->scroll_has_disc = TRUE;
		wc->scroll_disc_dx = 0.0;
		wc->scroll_disc_dy = 0.0;
	}
	if (axis == DTW_POINTER_AXIS_VERTICAL_SCROLL)
		wc->scroll_disc_dy += (double)discrete;
	else if (axis == DTW_POINTER_AXIS_HORIZONTAL_SCROLL)
		wc->scroll_disc_dx += (double)discrete;
}

static void cb_pointer_axis_value120(void *user_data, DtwSurface *surface, uint32_t axis,
				     int32_t value120)
{
	(void)surface;
	WaylandDisplay *wd = user_data ? ((GdkDisplay *)user_data)->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd)
		return;
	if (!wc->scroll_has_v120) {
		wc->scroll_has_v120 = TRUE;
		wc->scroll_v120_dx = 0.0;
		wc->scroll_v120_dy = 0.0;
	}
	double v = (double)value120 / 120.0;

	if (axis == DTW_POINTER_AXIS_VERTICAL_SCROLL)
		wc->scroll_v120_dy += v;
	else if (axis == DTW_POINTER_AXIS_HORIZONTAL_SCROLL)
		wc->scroll_v120_dx += v;
}

static void cb_pointer_frame(void *user_data, DtwSurface *dtw)
{
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);
	WaylandDisplay *wd = display ? display->backend_data : NULL;

	if (!wd)
		return;
	if (!surface)
		surface = NULL;
	wayland_flush_scroll(wd, surface);
}

static gboolean key_is_modifier_keyval(guint keyval)
{
	switch (keyval) {
	case 0xffe1: /* Shift_L */
	case 0xffe2: /* Shift_R */
	case 0xffe3: /* Control_L */
	case 0xffe4: /* Control_R */
	case 0xffe5: /* Caps_Lock */
	case 0xffe6: /* Shift_Lock */
	case 0xffe7: /* Meta_L */
	case 0xffe8: /* Meta_R */
	case 0xffe9: /* Alt_L */
	case 0xffea: /* Alt_R */
	case 0xffeb: /* Super_L */
	case 0xffec: /* Super_R */
	case 0xffed: /* Hyper_L */
	case 0xffee: /* Hyper_R */
	case 0xff7f: /* Num_Lock */
	case 0xff14: /* Scroll_Lock */
	case 0xfe03: /* ISO_Level3_Shift */
	case 0xfe11: /* ISO_Level5_Shift */
		return TRUE;
	default:
		return FALSE;
	}
}

static gboolean repeat_fire(gpointer data)
{
	GdkDisplay *display = data;
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return G_SOURCE_REMOVE;
	wc->repeat_source_id = 0;
	if (!wc->repeat_active || !wc->repeat_surface || wc->repeat_surface->destroyed ||
	    wc->repeat_surface->display != display) {
		wc->repeat_active = FALSE;
		g_clear_object(&wc->repeat_surface);
		return G_SOURCE_REMOVE;
	}
	GdkEvent *event = dtk_gdk_event_new_key_full(
		display, TRUE, wc->repeat_surface, wc->repeat_keyval, wc->repeat_keycode,
		wc->repeat_state, wc->repeat_unicode, wc->repeat_consumed, wc->repeat_layout,
		wc->repeat_level, wc->repeat_is_modifier);

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
	if (wc->repeat_active && wd->repeat_rate > 0) {
		int interval = 1000 / wd->repeat_rate;

		if (interval < 1)
			interval = 1;
		wc->repeat_source_id = g_timeout_add((guint)interval, repeat_fire, display);
	}
	return G_SOURCE_REMOVE;
}

static void repeat_stop(WaylandDisplay *wd)
{
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (!wc)
		return;
	if (wc->repeat_source_id) {
		g_source_remove(wc->repeat_source_id);
		wc->repeat_source_id = 0;
	}
	wc->repeat_active = FALSE;
	g_clear_object(&wc->repeat_surface);
}

static void repeat_start(GdkDisplay *display, GdkSurface *surface, guint keyval, guint keycode,
			 GdkModifierType state, guint32 unicode, GdkModifierType consumed,
			 guint layout, guint level, gboolean is_modifier)
{
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return;
	repeat_stop(wd);
	wc->repeat_keyval = keyval;
	wc->repeat_keycode = keycode;
	wc->repeat_state = state;
	wc->repeat_unicode = unicode;
	wc->repeat_consumed = consumed;
	wc->repeat_layout = layout;
	wc->repeat_level = level;
	wc->repeat_is_modifier = is_modifier;
	if (wd->repeat_rate <= 0 || surface->destroyed)
		return;
	wc->repeat_active = TRUE;
	wc->repeat_surface = g_object_ref(surface);
	guint delay = wd->repeat_delay > 0 ? (guint)wd->repeat_delay : 400u;

	wc->repeat_source_id = g_timeout_add(delay, repeat_fire, display);
}

static void cb_keyboard_keymap(void *user_data, uint32_t format, int fd, uint32_t size)
{
	(void)user_data;
	(void)format;
	(void)fd;
	(void)size;
	/* The Wayland transport installs the keymap into its DtwKeymap state. */
}

static void cb_keyboard_key(void *user_data, DtwSurface *dtw, uint32_t serial,
			    uint32_t time_ms, uint32_t keycode, uint32_t state)
{
	(void)time_ms;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	WaylandDisplay *wd = display->backend_data;
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (!wc)
		return;
	if (wc) {
		if (state == DTW_KEY_STATE_PRESSED) {
			wc->keyboard_key_serial = serial;
			if (wc->keyboard_keys_down < G_MAXUINT)
				wc->keyboard_keys_down++;
		} else if (state == DTW_KEY_STATE_RELEASED && wc->keyboard_keys_down > 0) {
			wc->keyboard_keys_down--;
			if (wc->keyboard_keys_down == 0)
				wc->keyboard_key_serial = 0;
		}
	}
	uint32_t utf8 = 0;
	uint32_t keyval = dtw_display_key_get_keysym(wc->dtw, keycode, &utf8);

	if (keyval == 0) {
		uint32_t mods = wd_effective_modifiers(wc);

		keyval = dtw_keycode_to_keysym(keycode, (mods & DTW_MOD_SHIFT) != 0);
		if (keyval == 0)
			keyval = keycode;
	}
	DtwKeymap *km = dtw_display_get_keymap(wc->dtw);
	uint32_t consumed = dtw_keymap_get_consumed_modifiers(km, keycode);
	uint32_t layout = dtw_keymap_get_layout(km, keycode);
	uint32_t level = dtw_keymap_get_level(km, keycode);
	GdkModifierType gstate = map_modifiers(wd_effective_modifiers(wc));
	gboolean is_modifier = key_is_modifier_keyval(keyval);
	guint gdk_keycode = keycode + 8u; /* evdev -> XKB keycode */

	GdkEvent *event = dtk_gdk_event_new_key_full(
		display, state == DTW_KEY_STATE_PRESSED, surface, keyval, gdk_keycode, gstate,
		utf8, map_modifiers(consumed), layout, level, is_modifier);

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
	if (state == DTW_KEY_STATE_PRESSED) {
		if (!is_modifier)
			repeat_start(display, surface, keyval, gdk_keycode, gstate, utf8,
				     map_modifiers(consumed), layout, level, is_modifier);
		else
			repeat_stop(wd);
	} else if (wc->repeat_active && wc->repeat_keycode == gdk_keycode) {
		repeat_stop(wd);
	}
}

static void cb_keyboard_modifiers(void *user_data, DtwSurface *dtw, uint32_t serial,
				  uint32_t depressed, uint32_t latched, uint32_t locked,
				  uint32_t group)
{
	(void)dtw;
	(void)serial;
	(void)group;
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc) {
		wc->modifiers = depressed | latched | locked;
		if (wc->dtw)
			wc->modifiers = dtw_display_get_modifiers(wc->dtw);
	}
}

static void cb_keyboard_repeat_info(void *user_data, int32_t rate, int32_t delay)
{
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;

	if (!wd)
		return;
	wd->repeat_rate = rate;
	wd->repeat_delay = delay;
	if (rate <= 0)
		repeat_stop(wd);
}

static void cb_touch_clear(GdkSurface *surface);

static WaylandTouch *touch_slot_find(WaylandDisplay *wd, gint32 id)
{
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return NULL;
	for (guint i = 0; i < DTK_WL_MAX_TOUCHES; i++) {
		if (wc->touches[i].active && wc->touches[i].id == id)
			return &wc->touches[i];
	}
	return NULL;
}

static WaylandTouch *touch_slot_alloc(WaylandDisplay *wd, gint32 id)
{
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return NULL;
	WaylandTouch *t = touch_slot_find(wd, id);

	if (t)
		return t;
	for (guint i = 0; i < DTK_WL_MAX_TOUCHES; i++) {
		if (!wc->touches[i].active) {
			t = &wc->touches[i];
			memset(t, 0, sizeof(*t));
			t->active = TRUE;
			t->id = id;
			return t;
		}
	}
	return NULL;
}

static void cb_touch_down(void *user_data, DtwSurface *dtw, uint32_t serial,
			  uint32_t time_ms, int32_t id, double x, double y)
{
	(void)time_ms;
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !surface || surface->destroyed)
		return;
	WaylandTouch *t = touch_slot_alloc(wd, id);

	if (!t)
		return;
	wc->touch_down_serial = serial;
	if (t->surface)
		g_object_unref(t->surface);
	t->surface = g_object_ref(surface);
	t->x = x;
	t->y = y;
	GdkEvent *event = dtk_gdk_event_new_touch_ex(display, GDK_TOUCH_BEGIN, surface, x, y,
						     map_modifiers(wd_effective_modifiers(wc)),
						     &t->sequence, FALSE);

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static void cb_touch_up(void *user_data, DtwSurface *dtw, uint32_t serial, uint32_t time_ms,
			int32_t id)
{
	(void)serial;
	(void)time_ms;
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return;
	WaylandTouch *t = touch_slot_find(wd, id);

	if (!t)
		return;
	GdkSurface *surface = t->surface ? t->surface :
					     (dtw ? gdk_surface_for_dtw(display, dtw) : NULL);

	wc->touch_down_serial = 0;
	if (!surface || surface->destroyed) {
		g_clear_object(&t->surface);
		t->active = FALSE;
		return;
	}
	GdkEvent *event = dtk_gdk_event_new_touch_ex(display, GDK_TOUCH_END, surface, t->x, t->y,
						     map_modifiers(wd_effective_modifiers(wc)),
						     &t->sequence, FALSE);

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
	g_clear_object(&t->surface);
	t->active = FALSE;
}

static void cb_touch_motion(void *user_data, DtwSurface *dtw, uint32_t time_ms, int32_t id,
			    double x, double y)
{
	(void)time_ms;
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd || !wc)
		return;
	WaylandTouch *t = touch_slot_find(wd, id);

	if (!t)
		return;
	GdkSurface *surface = t->surface ? t->surface :
					     (dtw ? gdk_surface_for_dtw(display, dtw) : NULL);

	if (!surface || surface->destroyed)
		return;
	t->x = x;
	t->y = y;
	GdkEvent *event = dtk_gdk_event_new_touch_ex(
		display, GDK_TOUCH_UPDATE, surface, x, y,
		map_modifiers(wd_effective_modifiers(wc)), &t->sequence, FALSE);

	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static void cb_touch_cancel(void *user_data)
{
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return;
	wc->touch_down_serial = 0;
	for (guint i = 0; i < DTK_WL_MAX_TOUCHES; i++) {
		WaylandTouch *t = &wc->touches[i];

		if (!t->active)
			continue;
		if (t->surface && !t->surface->destroyed) {
			GdkEvent *event = dtk_gdk_event_new_touch_ex(
				display, GDK_TOUCH_CANCEL, t->surface, t->x, t->y,
				map_modifiers(wd_effective_modifiers(wc)), &t->sequence, FALSE);

			dtk_gdk_event_emit(display, event);
			gdk_event_unref(event);
		}
		g_clear_object(&t->surface);
		t->active = FALSE;
	}
}

static void cb_touch_frame(void *user_data)
{
	(void)user_data;
}

static void cb_keyboard_enter(void *user_data, DtwSurface *dtw, uint32_t serial,
			      const uint32_t *keys, size_t nkeys)
{
	(void)user_data;
	(void)dtw;
	(void)serial;
	(void)keys;
	(void)nkeys;
}

static void cb_keyboard_leave(void *user_data, DtwSurface *dtw, uint32_t serial)
{
	(void)dtw;
	(void)serial;
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return;
	wc->keyboard_key_serial = 0;
	wc->keyboard_keys_down = 0;
}

static void cb_seat_capabilities(void *user_data, uint32_t caps)
{
	GdkDisplay *display = user_data;
	GdkSeatCapabilities gcaps = GDK_SEAT_CAPABILITY_NONE;

	if (!display || !display->seat)
		return;
	if (caps & DTW_SEAT_CAPABILITY_POINTER)
		gcaps |= GDK_SEAT_CAPABILITY_POINTER;
	if (caps & DTW_SEAT_CAPABILITY_KEYBOARD)
		gcaps |= GDK_SEAT_CAPABILITY_KEYBOARD;
	if (caps & DTW_SEAT_CAPABILITY_TOUCH)
		gcaps |= GDK_SEAT_CAPABILITY_TOUCH;
	dtk_gdk_seat_set_capabilities(display->seat, gcaps);
	WaylandDisplay *wd = display->backend_data;
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (wc) {
		if (!(caps & DTW_SEAT_CAPABILITY_POINTER)) {
			wc->pointer_button_serial = 0;
			wc->pointer_buttons_down = 0;
		}
		if (!(caps & DTW_SEAT_CAPABILITY_TOUCH))
			wc->touch_down_serial = 0;
		if (!(caps & DTW_SEAT_CAPABILITY_KEYBOARD)) {
			wc->keyboard_key_serial = 0;
			wc->keyboard_keys_down = 0;
			repeat_stop(wd);
		}
	}
}

static void cb_seat_name(void *user_data, const char *name)
{
	(void)user_data;
	(void)name;
}

static void cb_seat_removed(void *user_data)
{
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	repeat_stop(wd);
	if (wc) {
		wc->pointer_button_serial = 0;
		wc->pointer_buttons_down = 0;
		wc->touch_down_serial = 0;
		wc->keyboard_key_serial = 0;
		wc->keyboard_keys_down = 0;
	}
	if (display && display->seat)
		dtk_gdk_seat_set_capabilities(display->seat, GDK_SEAT_CAPABILITY_NONE);
}

static void cb_output_added(void *user_data, DtwOutput *output)
{
	(void)output;
	wayland_sync_monitors(user_data);
}

static void cb_output_changed(void *user_data, DtwOutput *output)
{
	(void)output;
	wayland_sync_monitors(user_data);
}

static void cb_output_removed(void *user_data, DtwOutput *output)
{
	(void)output;
	wayland_sync_monitors(user_data);
}

static void cb_popup_configure(void *user_data, DtwSurface *dtw, int32_t x, int32_t y,
			       uint32_t width, uint32_t height)
{
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed || !surface->is_popup)
		return;
	WaylandSurface *ws = surface->backend_data;

	if (!ws)
		return;
	surface->popup_x = x;
	surface->popup_y = y;
	gboolean size_changed = !ws->configured ||
				((width > 0 && height > 0) &&
				 ((int)width != surface->width ||
				  (int)height != surface->height));
	if (size_changed)
		ws_reset_direct_tracking(ws);
	ws->configured = TRUE;
	ws->configures++;
	if (width > 0 && height > 0) {
		ws->in_configure = TRUE;
		dtk_gdk_surface_configure(surface, (int)width, (int)height);
		ws->in_configure = FALSE;
	}
	if (size_changed)
		ws_clear_damage(ws);
	if (ws->shown) {
		gdk_surface_request_layout(surface);
		gdk_surface_queue_render(surface);
	}
	if (ws->pending_present)
		wayland_flush_pending(surface);
}

static void cb_popup_done(void *user_data, DtwSurface *dtw)
{
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	surface->popup_done = TRUE;
	if (surface->popup_autohide)
		gdk_surface_hide(surface);
}

static void cb_popup_repositioned(void *user_data, DtwSurface *dtw, uint32_t token)
{
	(void)user_data;
	(void)dtw;
	(void)token;
}

static void cb_surface_preferred_scale(void *user_data, DtwSurface *dtw, uint32_t scale120)
{
	GdkDisplay *display = user_data;
	GdkSurface *surface = gdk_surface_for_dtw(display, dtw);

	if (!surface || surface->destroyed)
		return;
	if (scale120 >= 120) {
		int int_scale = (int)((scale120 + 60) / 120);

		if (int_scale >= 1 && int_scale != surface->scale) {
			surface->scale = int_scale;
			if (display->monitor)
				display->monitor->scale_factor = int_scale;
		}
	}
}

static void cb_data_offer(void *user_data, uint32_t offer_id)
{
	(void)user_data;
	(void)offer_id;
}

static void cb_data_offer_mime(void *user_data, uint32_t offer_id, const char *mime_type)
{
	(void)user_data;
	(void)offer_id;
	(void)mime_type;
}

static void cb_data_selection(void *user_data, uint32_t offer_id)
{
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return;
	if (wc->selection_offer_id && wc->selection_offer_id != offer_id) {
		dtw_data_offer_destroy(wc->dtw, wc->selection_offer_id);
	}
	wc->selection_offer_id = offer_id;
}

static void cb_data_source_send(void *user_data, uint32_t source_id, const char *mime_type,
				int fd)
{
	(void)mime_type;
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || source_id != wc->clipboard_source_id || !wd->clipboard_own_text || fd < 0)
		return;
	const char *p = wd->clipboard_own_text;
	size_t left = strlen(p);

	while (left > 0) {
		ssize_t n = write(fd, p, left);

		if (n > 0) {
			p += n;
			left -= (size_t)n;
			continue;
		}
		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
			struct pollfd pfd = { .fd = fd, .events = POLLOUT };
			int pr = poll(&pfd, 1, 1000);

			if (pr <= 0)
				break;
			continue;
		}
		break;
	}
}

static void cb_data_source_cancelled(void *user_data, uint32_t source_id)
{
	GdkDisplay *display = user_data;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return;
	if (source_id == wc->clipboard_source_id) {
		dtw_data_source_destroy(wc->dtw, source_id);
		wc->clipboard_source_id = 0;
	}
}

static const DtwCallbacks wayland_callbacks = {
	.surface_configure = cb_surface_configure,
	.surface_close = cb_surface_close,
	.surface_frame = cb_surface_frame,
	.surface_buffer_release = cb_surface_buffer_release,
	.pointer_enter = cb_pointer_enter,
	.pointer_leave = cb_pointer_leave,
	.pointer_motion = cb_pointer_motion,
	.pointer_button = cb_pointer_button,
	.pointer_frame = cb_pointer_frame,
	.pointer_axis = cb_pointer_axis,
	.pointer_axis_source = cb_pointer_axis_source,
	.pointer_axis_stop = cb_pointer_axis_stop,
	.pointer_axis_discrete = cb_pointer_axis_discrete,
	.pointer_axis_value120 = cb_pointer_axis_value120,
	.keyboard_keymap = cb_keyboard_keymap,
	.keyboard_enter = cb_keyboard_enter,
	.keyboard_leave = cb_keyboard_leave,
	.keyboard_key = cb_keyboard_key,
	.keyboard_modifiers = cb_keyboard_modifiers,
	.keyboard_repeat_info = cb_keyboard_repeat_info,
	.touch_down = cb_touch_down,
	.touch_up = cb_touch_up,
	.touch_motion = cb_touch_motion,
	.touch_frame = cb_touch_frame,
	.touch_cancel = cb_touch_cancel,
	.seat_capabilities = cb_seat_capabilities,
	.seat_name = cb_seat_name,
	.seat_removed = cb_seat_removed,
	.output_added = cb_output_added,
	.output_changed = cb_output_changed,
	.output_removed = cb_output_removed,
	.popup_configure = cb_popup_configure,
	.popup_done = cb_popup_done,
	.popup_repositioned = cb_popup_repositioned,
	.surface_preferred_scale = cb_surface_preferred_scale,
	.surface_decoration = cb_surface_decoration,
	.data_offer = cb_data_offer,
	.data_offer_mime = cb_data_offer_mime,
	.data_selection = cb_data_selection,
	.data_source_send = cb_data_source_send,
	.data_source_cancelled = cb_data_source_cancelled,
};

/* ------------------------------------------------------------------ */
/* Clipboard hooks                                                     */
/* ------------------------------------------------------------------ */

gboolean dtk_gdk_wayland_clipboard_set_text(GdkDisplay *display, const char *text)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wd)
		return FALSE;
	if (!text)
		text = "";
	if (!wc || !wc->dtw || !dtw_display_has_data_device(wc->dtw)) {
		/* Keep the desired text; selection is restored on the next copy. */
		g_free(wd->clipboard_own_text);
		wd->clipboard_own_text = g_strdup(text);
		return FALSE;
	}
	uint32_t source = dtw_display_create_data_source(wc->dtw);

	if (!source)
		return FALSE;
	dtw_data_source_offer(wc->dtw, source, "text/plain;utf8");
	dtw_data_source_offer(wc->dtw, source, "text/plain");
	dtw_data_source_offer(wc->dtw, source, "UTF8_STRING");
	if (wc->clipboard_source_id && wc->clipboard_source_id != source)
		dtw_data_source_destroy(wc->dtw, wc->clipboard_source_id);
	g_free(wd->clipboard_own_text);
	wd->clipboard_own_text = g_strdup(text);
	wc->clipboard_source_id = source;
	uint32_t serial = dtw_display_get_last_serial(wc->dtw);

	if (dtw_display_set_selection(wc->dtw, source, serial) < 0) {
		dtw_data_source_destroy(wc->dtw, source);
		wc->clipboard_source_id = 0;
		return FALSE;
	}
	(void)wayland_flush_or_lose(wc, "clipboard flush");
	return TRUE;
}

static uint64_t monotonic_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

char *dtk_gdk_wayland_clipboard_get_text(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return wd && wd->clipboard_own_text ? g_strdup(wd->clipboard_own_text) : NULL;
	if (!wc->selection_offer_id) {
		return wd->clipboard_own_text ? g_strdup(wd->clipboard_own_text) : NULL;
	}
	uint32_t offer = wc->selection_offer_id;
	const char *mime = NULL;
	size_t n_mimes = dtw_data_offer_get_mime_count(wc->dtw, offer);
	const char *preferred[] = { "text/plain;utf8", "text/plain", "UTF8_STRING", "TEXT" };

	for (size_t p = 0; p < G_N_ELEMENTS(preferred) && !mime; p++) {
		for (size_t i = 0; i < n_mimes; i++) {
			const char *m = dtw_data_offer_get_mime(wc->dtw, offer, i);

			if (m && strcmp(m, preferred[p]) == 0) {
				mime = m;
				break;
			}
		}
	}
	if (!mime)
		return wd->clipboard_own_text ? g_strdup(wd->clipboard_own_text) : NULL;
	int fds[2];

	if (pipe(fds) < 0)
		return NULL;
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);
	fcntl(fds[1], F_SETFD, FD_CLOEXEC);
	int flags = fcntl(fds[0], F_GETFL, 0);

	if (flags >= 0)
		fcntl(fds[0], F_SETFL, flags | O_NONBLOCK);
	if (dtw_data_offer_receive(wc->dtw, offer, mime, fds[1]) < 0) {
		close(fds[0]);
		close(fds[1]);
		return NULL;
	}
	close(fds[1]);
	(void)dtw_display_flush(wc->dtw);
	GString *out = g_string_new(NULL);
	uint64_t deadline = monotonic_ms() + 2000u;
	gboolean eof = FALSE;

	while (!eof && monotonic_ms() < deadline) {
		char buf[4096];
		for (;;) {
			ssize_t n = read(fds[0], buf, sizeof(buf));

			if (n > 0) {
				g_string_append_len(out, buf, n);
				continue;
			}
			if (n == 0) {
				eof = TRUE;
				break;
			}
			if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
				eof = TRUE;
			break;
		}
		if (eof)
			break;
		int pr = dtw_display_prepare_read(wc->dtw);

		if (pr > 0) {
			(void)dtw_display_dispatch_pending(wc->dtw);
			continue;
		}
		if (pr < 0)
			break;
		struct pollfd pfds[2] = {
			{ .fd = fds[0], .events = POLLIN },
			{ .fd = dtw_display_get_fd(wc->dtw), .events = POLLIN },
		};
		int ready = poll(pfds, 2, 100);

		if (ready < 0) {
			dtw_display_cancel_read(wc->dtw);
			if (errno == EINTR)
				continue;
			break;
		}
		if (pfds[1].revents & POLLIN) {
			if (dtw_display_read_events(wc->dtw) < 0) {
				/* prepare token consumed */
				break;
			}
			(void)dtw_display_dispatch_pending(wc->dtw);
		} else {
			dtw_display_cancel_read(wc->dtw);
		}
		if (pfds[0].revents & (POLLHUP | POLLERR))
			eof = TRUE;
	}
	close(fds[0]);
	char *result = out->len > 0 || eof ? g_string_free(out, FALSE) : NULL;

	if (!result)
		g_string_free(out, TRUE);
	return result;
}

/* ------------------------------------------------------------------ */
/* Backend vtable                                                      */
/* ------------------------------------------------------------------ */

static gboolean wayland_probe(GError **error)
{
	const char *socket = getenv("WAYLAND_SOCKET");
	const char *display = getenv("WAYLAND_DISPLAY");

	if (socket && *socket) {
		/* Do not consume the inherited WAYLAND_SOCKET fd during a
		 * probe; display_open() will adopt it. */
		return TRUE;
	}
	if (!display || !*display) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "WAYLAND_DISPLAY is not set");
		return FALSE;
	}
	char errbuf[256] = { 0 };
	DtwDisplay *probe = dtw_display_connect(NULL, errbuf, sizeof(errbuf));

	if (!probe) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "cannot connect to Wayland compositor: %s",
			    errbuf[0] ? errbuf : "unknown error");
		return FALSE;
	}
	dtw_display_disconnect(probe);
	return TRUE;
}

static gboolean wayland_display_open(GdkDisplay *display, const char *display_name,
				     GError **error)
{
	(void)display_name;
	char errbuf[256] = { 0 };
	DtwDisplay *dtw = dtw_display_connect(NULL, errbuf, sizeof(errbuf));

	if (!dtw) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "Wayland connect failed: %s",
			    errbuf[0] ? errbuf : "unknown error");
		return FALSE;
	}
	WaylandDisplay *wd = g_new0(WaylandDisplay, 1);

	wd->display = display;
	wd->state = DTK_WL_STATE_CONNECTED;
	wd->output_scale = 1;
	wd->repeat_rate = 25;
	wd->repeat_delay = 400;
	const char *sock = dtw_display_get_socket_name(dtw);

	if (sock && strncmp(sock, "WAYLAND_SOCKET=", 15) != 0) {
		wd->socket_name = g_strdup(sock);
		wd->reconnectable = TRUE;
	} else {
		/* An inherited WAYLAND_SOCKET fd cannot be reconnected after it
		 * is closed; stay disconnected on loss. */
		wd->socket_name = NULL;
		wd->reconnectable = FALSE;
	}
	if (dtw_display_get_output_count(dtw) > 0) {
		DtwOutput *out = dtw_display_get_output(dtw, 0);

		if (out) {
			wd->output_width = dtw_output_get_width(out);
			wd->output_height = dtw_output_get_height(out);
			wd->output_scale = dtw_output_get_scale(out);
			if (wd->output_scale < 1)
				wd->output_scale = 1;
		}
	}
	WaylandConnection *wc = g_new0(WaylandConnection, 1);

	wc->wd = wd;
	wc->dtw = dtw;
	wd->conn = wc;
	wd->has_argb = dtw_display_has_format(dtw, DTW_FORMAT_ARGB8888);
	wd->has_decoration_manager = dtw_surface_has_decoration_manager(dtw);
	display->backend_data = wd;
	dtw_display_set_callbacks(dtw, &wayland_callbacks, display);
	wayland_connection_install_source(wc);
	wd->connect_count = 1;
	return TRUE;
}

static void wayland_display_close(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);

	if (!wd)
		return;
	wayland_cancel_retry(wd);
	wayland_connection_teardown(wd, "display close", FALSE);
	g_free(wd->clipboard_own_text);
	wd->clipboard_own_text = NULL;
	g_free(wd->socket_name);
	wd->socket_name = NULL;
	display->backend_data = NULL;
	g_free(wd);
}

static void wayland_display_flush(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw || wc->in_dispatch)
		return;
	DTK_PROFILER_SCOPE("GDK", "wayland.flush", "flush connection");
	(void)wayland_flush_or_lose(wc, "display flush");
}

static void wayland_display_sync(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return;
	if (wc->in_dispatch)
		return;
	DTK_PROFILER_SCOPE("GDK", "wayland.roundtrip", "dispatch pending and flush");
	int n = dtw_display_dispatch_pending(wc->dtw);

	if (n < 0) {
		char msg[256];

		snprintf(msg, sizeof(msg), "%s",
			 dtw_display_get_error_message(wc->dtw) ?: "unknown error");
		wayland_connection_lost(wd, msg);
		return;
	}
	wayland_sync_monitors(display);
	dtk_gdk_wayland_sync_seat(display);
	(void)wayland_flush_or_lose(wc, "display sync flush");
}

static uint32_t anchor_to_dtw(GdkGravity gravity)
{
	switch (gravity) {
	case GDK_GRAVITY_NORTH_WEST:
	case GDK_GRAVITY_STATIC:
		return DTW_POPUP_TOP_LEFT;
	case GDK_GRAVITY_NORTH:
		return DTW_POPUP_TOP;
	case GDK_GRAVITY_NORTH_EAST:
		return DTW_POPUP_TOP_RIGHT;
	case GDK_GRAVITY_WEST:
		return DTW_POPUP_LEFT;
	case GDK_GRAVITY_CENTER:
		return DTW_POPUP_NONE;
	case GDK_GRAVITY_EAST:
		return DTW_POPUP_RIGHT;
	case GDK_GRAVITY_SOUTH_WEST:
		return DTW_POPUP_BOTTOM_LEFT;
	case GDK_GRAVITY_SOUTH:
		return DTW_POPUP_BOTTOM;
	case GDK_GRAVITY_SOUTH_EAST:
		return DTW_POPUP_BOTTOM_RIGHT;
	default:
		return DTW_POPUP_NONE;
	}
}

static uint32_t hints_to_constraints(GdkAnchorHints hints)
{
	uint32_t c = 0;

	if (hints & GDK_ANCHOR_FLIP_X)
		c |= DTW_POPUP_CONSTRAINT_FLIP_X;
	if (hints & GDK_ANCHOR_FLIP_Y)
		c |= DTW_POPUP_CONSTRAINT_FLIP_Y;
	if (hints & GDK_ANCHOR_SLIDE_X)
		c |= DTW_POPUP_CONSTRAINT_SLIDE_X;
	if (hints & GDK_ANCHOR_SLIDE_Y)
		c |= DTW_POPUP_CONSTRAINT_SLIDE_Y;
	if (hints & GDK_ANCHOR_RESIZE_X)
		c |= DTW_POPUP_CONSTRAINT_RESIZE_X;
	if (hints & GDK_ANCHOR_RESIZE_Y)
		c |= DTW_POPUP_CONSTRAINT_RESIZE_Y;
	return c;
}

static void wayland_surface_to_popup_config(GdkSurface *surface, DtwPopupConfig *cfg)
{
	uint32_t w = surface->popup_width > 0 ? (uint32_t)surface->popup_width :
					       (uint32_t)(surface->width > 0 ? surface->width : 1);
	uint32_t h = surface->popup_height > 0 ? (uint32_t)surface->popup_height :
					       (uint32_t)(surface->height > 0 ? surface->height : 1);

	dtw_popup_config_init(cfg, w, h);
	cfg->anchor_x = surface->popup_anchor_rect.x;
	cfg->anchor_y = surface->popup_anchor_rect.y;
	cfg->anchor_width = surface->popup_anchor_rect.width > 0 ?
				    (uint32_t)surface->popup_anchor_rect.width : 1u;
	cfg->anchor_height = surface->popup_anchor_rect.height > 0 ?
				     (uint32_t)surface->popup_anchor_rect.height : 1u;
	cfg->anchor = anchor_to_dtw(surface->popup_rect_anchor);
	cfg->gravity = anchor_to_dtw(surface->popup_surface_anchor);
	cfg->offset_x = surface->popup_offset_x;
	cfg->offset_y = surface->popup_offset_y;
	cfg->constraint_adjustment = hints_to_constraints(surface->popup_anchor_hints);
}

gboolean dtk_gdk_wayland_popup_present(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->dtw || !surface->is_popup)
		return FALSE;
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return FALSE;
	DtwPopupConfig cfg;

	wayland_surface_to_popup_config(surface, &cfg);
	ws->last_popup_token++;
	if (dtw_popup_reposition(ws->dtw, &cfg, ws->last_popup_token) < 0)
		return FALSE;
	ws->pending_present = TRUE;
	if (surface->width > 0 && surface->height > 0)
		dtk_region_add_xywh(&ws->pending_damage, 0, 0, surface->width,
				    surface->height);
	(void)wayland_flush_or_lose(wc, "popup flush");
	return TRUE;
}

static gboolean wayland_ensure_surface(GdkSurface *surface)
{
	WaylandSurface *ws = surface->backend_data;

	if (!ws)
		return FALSE;
	if (ws->dtw)
		return TRUE;
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw)
		return FALSE;
	char errbuf[256] = { 0 };

	if (surface->is_popup) {
		GdkSurface *parent = surface->transient_for;

		if (!parent || parent->destroyed) {
			g_warning("wayland: popup has no live parent surface");
			return FALSE;
		}
		/* Ensure the parent exists on the compositor. */
		if (!wayland_ensure_surface(parent)) {
			g_warning("wayland: failed to ensure parent surface for popup");
			return FALSE;
		}
		WaylandSurface *pws = parent->backend_data;

		if (!pws || !pws->dtw) {
			g_warning("wayland: parent has no Wayland surface");
			return FALSE;
		}
		DtwPopupConfig cfg;

		wayland_surface_to_popup_config(surface, &cfg);
		ws->dtw = dtw_surface_new_popup(wc->dtw, pws->dtw, &cfg, errbuf,
						sizeof(errbuf));
		if (!ws->dtw) {
			g_warning("wayland: failed to create xdg_popup: %s",
				  errbuf[0] ? errbuf : "unknown error");
			return FALSE;
		}
		ws->last_popup_token = 0;
	} else {
		gboolean alpha = surface->csd_enabled &&
				 dtw_display_has_format(wc->dtw, DTW_FORMAT_ARGB8888);
		DtwSurfaceConfig cfg = {
			.title = surface->title && *surface->title ? surface->title : "DTK",
			.app_id = DTK_WL_APP_ID,
			.width = surface->width > 0 ? (uint32_t)surface->width : 640u,
			.height = surface->height > 0 ? (uint32_t)surface->height : 480u,
			.alpha = alpha,
			.server_decorations = surface->decorated != FALSE &&
					      !surface->csd_enabled,
		};

		ws->dtw = dtw_surface_new(wc->dtw, &cfg, errbuf, sizeof(errbuf));
		if (!ws->dtw) {
			g_warning("wayland: failed to create xdg_toplevel: %s",
				  errbuf[0] ? errbuf : "unknown error");
			return FALSE;
		}
		ws->alpha = alpha;
		ws->geometry_sent = FALSE;
		ws->opaque_valid = FALSE;
		ws->n_opaque = 0;
		if (surface->min_width > 0 || surface->min_height > 0)
			dtw_surface_set_min_size(ws->dtw, surface->min_width, surface->min_height);
		if (surface->max_width > 0 || surface->max_height > 0)
			dtw_surface_set_max_size(ws->dtw, surface->max_width, surface->max_height);
		if (surface->state & GDK_TOPLEVEL_STATE_MAXIMIZED)
			dtw_surface_set_maximized(ws->dtw, true);
		if (surface->state & GDK_TOPLEVEL_STATE_FULLSCREEN)
			dtw_surface_set_fullscreen(ws->dtw, true);
	}
	if (!wayland_flush_or_lose(wc, "surface create flush"))
		return FALSE;
	return TRUE;
}

static void wayland_destroy_dtw_surface(WaylandSurface *ws, GdkDisplay *display)
{
	if (!ws || !ws->dtw)
		return;
	WaylandDisplay *wd = display ? display->backend_data : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	ws_reset_direct_tracking(ws);
	dtw_surface_destroy(ws->dtw);
	ws->dtw = NULL;
	ws->configured = FALSE;
	ws->alpha = FALSE;
	ws->geometry_sent = FALSE;
	ws->opaque_valid = FALSE;
	ws->n_opaque = 0;
	if (wc && wc->dtw)
		(void)dtw_display_flush(wc->dtw);
}

static gboolean wayland_surface_create(GdkSurface *surface, GError **error)
{
	(void)error;
	WaylandSurface *ws = g_new0(WaylandSurface, 1);

	ws->surface = surface;
	dtk_region_init(&ws->pending_damage);
	dtk_region_init(&ws->last_presented_damage);
	surface->backend_data = ws;
	return TRUE;
}

static void cb_touch_clear(GdkSurface *surface)
{
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc)
		return;
	for (guint i = 0; i < DTK_WL_MAX_TOUCHES; i++) {
		if (wc->touches[i].active && wc->touches[i].surface == surface) {
			g_clear_object(&wc->touches[i].surface);
			wc->touches[i].active = FALSE;
		}
	}
	if (wc->repeat_surface == surface)
		repeat_stop(wd);
}

static void wayland_surface_destroy(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return;
	cb_touch_clear(surface);
	wayland_destroy_dtw_surface(ws, surface->display);
	ws_reset_direct_tracking(ws);
	dtk_region_free(&ws->pending_damage);
	dtk_region_free(&ws->last_presented_damage);
	surface->backend_data = NULL;
	g_free(ws);
}

static void wayland_surface_show(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return;
	ws->shown = TRUE;
	surface->popup_done = FALSE;
	ws->pending_present = TRUE;
	int w = surface->width > 0 ? surface->width : (surface->is_popup ? surface->popup_width : 640);
	int h = surface->height > 0 ? surface->height : (surface->is_popup ? surface->popup_height : 480);

	if (w > 0 && h > 0)
		dtk_region_add_xywh(&ws->pending_damage, 0, 0, w, h);
	if (!wayland_ensure_surface(surface))
		return;
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc && wc->dtw)
		(void)dtw_display_flush(wc->dtw);
}

static void wayland_surface_hide(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return;
	ws->shown = FALSE;
	ws->pending_present = FALSE;
	ws_clear_damage(ws);
	wayland_destroy_dtw_surface(ws, surface->display);
}

static gboolean wayland_surface_resize(GdkSurface *surface, int width, int height)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return FALSE;
	if (surface->is_popup)
		return TRUE;
	/* While unconfigured, GTK's initial layout may still resize the
	 * window (default size or auto-size); recreate the xdg surface with
	 * the final requested size so the first commit carries it. */
	if (!ws->in_configure && ws->shown && ws->dtw && !ws->configured &&
	    (width > 0 && height > 0)) {
		wayland_destroy_dtw_surface(ws, surface->display);
		ws_clear_damage(ws);
		if (wayland_ensure_surface(surface)) {
			ws->pending_present = TRUE;
			dtk_region_add_xywh(&ws->pending_damage, 0, 0, width, height);
		}
	} else if (!ws->in_configure && ws->shown && ws->dtw && ws->configured &&
		   width > 0 && height > 0 &&
		   ((int)dtw_surface_get_width(ws->dtw) != width ||
		    (int)dtw_surface_get_height(ws->dtw) != height)) {
		/* Client-side geometry change (for example CSD margins toggling):
		 * attach a differently sized buffer without waiting for a
		 * compositor configure event. */
		ws_reset_direct_tracking(ws);
		if (dtw_surface_set_size(ws->dtw, (uint32_t)width, (uint32_t)height)) {
			ws->pending_present = TRUE;
			dtk_region_add_xywh(&ws->pending_damage, 0, 0, width, height);
			gdk_surface_queue_render(surface);
		}
	}
	return TRUE;
}

static void wayland_surface_set_title(GdkSurface *surface, const char *title)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->dtw || surface->is_popup)
		return;
	dtw_surface_set_title(ws->dtw, title ? title : "");
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc)
		(void)wayland_flush_or_lose(wc, "title flush");
}

static void wayland_surface_present(GdkSurface *surface, const DtkRegion *damage)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws)
		return;
	ws_merge_damage(ws, damage);
	ws->pending_present = TRUE;
	wayland_flush_pending(surface);
}

static int wayland_surface_get_scale(GdkSurface *surface)
{
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;

	return wd && wd->output_scale > 0 ? wd->output_scale : 1;
}

static uint32_t wayland_input_serial(WaylandDisplay *wd, GdkDevice *device,
				     GdkSurface *surface)
{
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (!wc)
		return 0;
	if (device) {
		if (gdk_device_get_display(device) != surface->display)
			return 0;
		GdkInputSource source = gdk_device_get_source(device);

		if (source == GDK_SOURCE_TOUCHSCREEN)
			return wc->touch_down_serial;
		if (source == GDK_SOURCE_KEYBOARD)
			return wc->keyboard_key_serial;
		if (source == GDK_SOURCE_MOUSE || source == GDK_SOURCE_PEN ||
		    source == GDK_SOURCE_TOUCHPAD || source == GDK_SOURCE_TRACKPOINT) {
			if (wc->pointer_button_serial)
				return wc->pointer_button_serial;
			if (wc->touch_down_serial)
				return wc->touch_down_serial;
			return wc->keyboard_key_serial;
		}
	}
	if (wc->pointer_button_serial)
		return wc->pointer_button_serial;
	if (wc->touch_down_serial)
		return wc->touch_down_serial;
	return wc->keyboard_key_serial;
}

static uint32_t wayland_edge_to_dtw(GdkSurfaceEdge edge)
{
	switch (edge) {
	case GDK_SURFACE_EDGE_NORTH_WEST:
		return DTW_RESIZE_EDGE_TOP_LEFT;
	case GDK_SURFACE_EDGE_NORTH:
		return DTW_RESIZE_EDGE_TOP;
	case GDK_SURFACE_EDGE_NORTH_EAST:
		return DTW_RESIZE_EDGE_TOP_RIGHT;
	case GDK_SURFACE_EDGE_WEST:
		return DTW_RESIZE_EDGE_LEFT;
	case GDK_SURFACE_EDGE_EAST:
		return DTW_RESIZE_EDGE_RIGHT;
	case GDK_SURFACE_EDGE_SOUTH_WEST:
		return DTW_RESIZE_EDGE_BOTTOM_LEFT;
	case GDK_SURFACE_EDGE_SOUTH:
		return DTW_RESIZE_EDGE_BOTTOM;
	case GDK_SURFACE_EDGE_SOUTH_EAST:
		return DTW_RESIZE_EDGE_BOTTOM_RIGHT;
	default:
		return DTW_RESIZE_EDGE_NONE;
	}
}

static void wayland_flush_toplevel_request(WaylandDisplay *wd)
{
	WaylandConnection *wc = wd ? wd->conn : NULL;
	if (!wc || !wc->dtw)
		return;
	(void)wayland_flush_or_lose(wc, "toplevel flush");
}

static gboolean wayland_toplevel_begin_move(GdkSurface *surface, GdkDevice *device, int button,
					    double x, double y, guint32 timestamp)
{
	(void)button;
	(void)x;
	(void)y;
	(void)timestamp;
	WaylandSurface *ws = ws_from_surface(surface);
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!surface || surface->destroyed || !surface->is_toplevel || surface->is_popup)
		return FALSE;
	if (!ws || !ws->dtw || !wd || !wc->dtw)
		return FALSE;
	uint32_t serial = wayland_input_serial(wd, device, surface);

	if (!serial)
		return FALSE;
	if (!dtw_surface_move(ws->dtw, serial))
		return FALSE;
	wayland_flush_toplevel_request(wd);
	return TRUE;
}

static gboolean wayland_toplevel_begin_resize(GdkSurface *surface, GdkSurfaceEdge edge,
					      GdkDevice *device, int button, double x,
					      double y, guint32 timestamp)
{
	(void)button;
	(void)x;
	(void)y;
	(void)timestamp;
	WaylandSurface *ws = ws_from_surface(surface);
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!surface || surface->destroyed || !surface->is_toplevel || surface->is_popup)
		return FALSE;
	if (!ws || !ws->dtw || !wd || !wc->dtw)
		return FALSE;
	uint32_t edges = wayland_edge_to_dtw(edge);

	if (edges == DTW_RESIZE_EDGE_NONE)
		return FALSE;
	uint32_t serial = wayland_input_serial(wd, device, surface);

	if (!serial)
		return FALSE;
	if (!dtw_surface_resize(ws->dtw, serial, edges))
		return FALSE;
	wayland_flush_toplevel_request(wd);
	return TRUE;
}

static void wayland_toplevel_set_maximized(GdkSurface *surface, gboolean maximized)
{
	WaylandSurface *ws = ws_from_surface(surface);
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!ws || !ws->dtw || !wd || !wc->dtw || surface->is_popup)
		return;
	dtw_surface_set_maximized(ws->dtw, maximized != FALSE);
	wayland_flush_toplevel_request(wd);
}

static void wayland_toplevel_set_fullscreen(GdkSurface *surface, gboolean fullscreen)
{
	WaylandSurface *ws = ws_from_surface(surface);
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!ws || !ws->dtw || !wd || !wc->dtw || surface->is_popup)
		return;
	dtw_surface_set_fullscreen(ws->dtw, fullscreen != FALSE);
	wayland_flush_toplevel_request(wd);
}

static gboolean wayland_toplevel_minimize(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);
	WaylandDisplay *wd = surface && surface->display ?
				      wd_from_display(surface->display) : NULL;
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!ws || !ws->dtw || !wd || !wc->dtw || surface->is_popup)
		return FALSE;
	dtw_surface_set_minimized(ws->dtw);
	wayland_flush_toplevel_request(wd);
	return TRUE;
}

const DtkGdkBackend dtk_gdk_backend_wayland = {
	.name = "wayland",
	.supports_csd = TRUE,
	.probe = wayland_probe,
	.display_open = wayland_display_open,
	.display_close = wayland_display_close,
	.display_flush = wayland_display_flush,
	.display_sync = wayland_display_sync,
	.surface_create = wayland_surface_create,
	.surface_destroy = wayland_surface_destroy,
	.surface_show = wayland_surface_show,
	.surface_hide = wayland_surface_hide,
	.surface_resize = wayland_surface_resize,
	.surface_set_title = wayland_surface_set_title,
	.surface_present = wayland_surface_present,
	.surface_acquire_direct = wayland_surface_acquire_direct,
	.surface_commit_direct = wayland_surface_commit_direct,
	.surface_cancel_direct = wayland_surface_cancel_direct,
	.surface_get_buffer = NULL,
	.surface_get_scale = wayland_surface_get_scale,
	.toplevel_begin_move = wayland_toplevel_begin_move,
	.toplevel_begin_resize = wayland_toplevel_begin_resize,
	.toplevel_set_maximized = wayland_toplevel_set_maximized,
	.toplevel_set_fullscreen = wayland_toplevel_set_fullscreen,
	.toplevel_minimize = wayland_toplevel_minimize,
};

gboolean dtk_gdk_wayland_display_has_decoration_manager(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc && wc->dtw)
		return dtw_surface_has_decoration_manager(wc->dtw);
	return wd && wd->has_decoration_manager;
}

gboolean dtk_gdk_wayland_display_supports_argb(GdkDisplay *display)
{
	WaylandDisplay *wd = wd_from_display(display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (wc && wc->dtw)
		return dtw_display_has_format(wc->dtw, DTW_FORMAT_ARGB8888);
	return wd && wd->has_argb;
}

gboolean dtk_gdk_wayland_surface_is_server_decorated(GdkSurface *surface)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !ws->dtw || !surface || !surface->display)
		return FALSE;
	WaylandDisplay *wd = wd_from_display(surface->display);
	WaylandConnection *wc = wd ? wd->conn : NULL;

	if (!wc || !wc->dtw || !dtw_surface_has_decoration_manager(wc->dtw))
		return FALSE;
	return dtw_surface_get_decorated(ws->dtw);
}

void dtk_gdk_wayland_get_csd_stats(GdkSurface *surface, gboolean *geometry_sent,
				   int *geometry_x, int *geometry_y, int *geometry_w,
				   int *geometry_h, guint *opaque_updates,
				   guint *opaque_rects, gboolean *alpha_buffer)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (geometry_sent)
		*geometry_sent = ws ? ws->geometry_sent : FALSE;
	if (geometry_x)
		*geometry_x = ws ? ws->geom_x : 0;
	if (geometry_y)
		*geometry_y = ws ? ws->geom_y : 0;
	if (geometry_w)
		*geometry_w = ws ? ws->geom_w : 0;
	if (geometry_h)
		*geometry_h = ws ? ws->geom_h : 0;
	if (opaque_updates)
		*opaque_updates = ws ? ws->opaque_updates : 0;
	if (opaque_rects)
		*opaque_rects = ws ? ws->n_opaque : 0;
	if (alpha_buffer)
		*alpha_buffer = ws ? ws->alpha : FALSE;
}

/* Internal diagnostic hook for GDK/Wayland tests. */
void dtk_gdk_wayland_get_stats(GdkSurface *surface, guint *presented, guint *configures,
			       guint *frames, guint *releases)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (presented)
		*presented = ws ? ws->presented : 0;
	if (configures)
		*configures = ws ? ws->configures : 0;
	if (frames)
		*frames = ws ? ws->frames : 0;
	if (releases)
		*releases = ws ? ws->releases : 0;
}

void dtk_gdk_wayland_get_direct_stats(GdkSurface *surface, guint *direct_frames,
				     guint *direct_partial, guint *direct_full,
				     guint *sync_copies, guint64 *sync_pixels,
				     guint *fallback_frames)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (direct_frames)
		*direct_frames = ws ? ws->direct_frames : 0;
	if (direct_partial)
		*direct_partial = ws ? ws->direct_partial_frames : 0;
	if (direct_full)
		*direct_full = ws ? ws->direct_full_frames : 0;
	if (sync_copies)
		*sync_copies = ws ? ws->sync_copies : 0;
	if (sync_pixels)
		*sync_pixels = ws ? ws->sync_pixels : 0;
	if (fallback_frames)
		*fallback_frames = ws ? ws->fallback_frames : 0;
}

gboolean dtk_gdk_wayland_snapshot_last(GdkSurface *surface, DtkPaintSurface *dst)
{
	WaylandSurface *ws = ws_from_surface(surface);

	if (!ws || !dst || !dst->pixels || dst->width <= 0 || dst->height <= 0 ||
	    dst->stride < dst->width * 4)
		return FALSE;
	if (!ws->last_complete ||
	    !ws_drawable_valid(ws->last_complete, (int)ws->last_complete->width,
			       (int)ws->last_complete->height))
		return FALSE;
	DtkPaintSurface src = {
		.width = (int)ws->last_complete->width,
		.height = (int)ws->last_complete->height,
		.stride = (int)ws->last_complete->stride,
		.pixels = ws->last_complete->data,
		.format = ws->alpha ? DTK_PAINT_ARGB8888 : DTK_PAINT_XRGB8888,
	};

	dtk_paint_surface_copy(dst, &src, NULL);
	return TRUE;
}
