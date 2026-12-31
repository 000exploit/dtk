/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK internal object layouts and cross-layer hooks. */
#ifndef DTK_GDK_PRIVATE_H
#define DTK_GDK_PRIVATE_H

#include <gdk/gdk.h>
#include "paint-private.h"
#include "gsk-private.h"
#include "gdk-backend.h"
#include "dtk-renderer.h"

G_BEGIN_DECLS

void dtk_snapshot_append_text_style(GdkSnapshot *snapshot, const char *text,
				    const GdkRGBA *color, float x, float y,
				    const DtkTextStyle *style);
void dtk_snapshot_append_text_style_scaled(GdkSnapshot *snapshot, const char *text,
					   const GdkRGBA *color, float x, float y,
					   const DtkTextStyle *style,
					   float scale_x, float scale_y);

typedef gboolean (*DtkGdkEventHandler)(GdkEvent *event, gpointer user_data);

/* GdkTexture internal hooks (gdktexture.c). */
GdkTexture *dtk_texture_new_from_surface(DtkPaintSurface *surface);
DtkPaintSurface *dtk_texture_get_surface(GdkTexture *self);

struct _GdkDisplay {
	GObject parent_instance;
	const DtkGdkBackend *backend;
	char *name;
	GdkSeat *seat;
	GdkMonitor *monitor;
	GList *extra_monitors; /* strong references to additional GdkMonitor */
	GList *surfaces; /* strong references to live GdkSurface */
	GdkClipboard *clipboard; /* owned; optional */
	GdkClipboard *primary_clipboard; /* owned; optional */
	gboolean closed;
	guint frame_source_id;
	gboolean frame_source_timed;
	gboolean advancing;
	gboolean handler_installed;
	DtkGdkEventHandler event_handler;
	gpointer event_data;
	guint32 event_time;
	gpointer backend_data;
};

struct _GdkSurface {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed; display owns a reference to us */
	GdkFrameClock *frame_clock; /* owned */
	GskRenderer *renderer; /* borrowed from GtkWindow */
	DtkRendererSession *renderer_session; /* borrowed from GtkWindow */
	gchar *title;
	int width;
	int height;
	int scale;
	double scale_double;
	gboolean mapped;
	gboolean destroyed;
	gboolean is_toplevel;
	gboolean is_popup;
	gboolean popup_autohide;
	gboolean popup_done;
	gpointer backend_data;
	GdkToplevelState state;
	gboolean decorated;
	/* Effective client-side decoration state and shadow margins in logical
	 * pixels.  GTK sets these before presenting; backends use them for
	 * window geometry, opaque regions and ARGB buffer selection. */
	gboolean csd_enabled;
	int shadow_left;
	int shadow_top;
	int shadow_right;
	int shadow_bottom;
	int csd_radius;
	gboolean resizable;
	gboolean modal;
	gboolean hide_on_close;
	GdkSurface *transient_for; /* borrowed */
	GdkCursor *cursor; /* owned */
	int min_width, min_height, max_width, max_height;
	int popup_width, popup_height;
	int popup_x, popup_y;
	int popup_offset_x, popup_offset_y;
	GdkRectangle popup_anchor_rect;
	GdkGravity popup_rect_anchor;
	GdkGravity popup_surface_anchor;
	GdkAnchorHints popup_anchor_hints;
	DtkRegion damage;
	DtkRegion last_damage;
	double pointer_x;
	double pointer_y;
	GdkModifierType pointer_modifiers;
	gboolean pointer_inside;
};

struct _GdkFrameClock {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed */
	GdkSurface *surface; /* borrowed */
	guint requested_phases;
	gint64 frame_counter;
	gint64 frame_time;
	gboolean updating;
	gboolean explicit_update; /* UPDATE requested directly (animation/timer) */
	gboolean virtual_time; /* deterministic frame time set by tests */
	gint64 advance_step_us; /* test/sync synthetic frame step, 0 = real time */
};

struct _GdkSeat {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed */
	GdkDevice *pointer;
	GdkDevice *keyboard;
	GdkDevice *touch;
	GdkSeatCapabilities capabilities;
};

struct _GdkDevice {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed */
	GdkSeat *seat; /* borrowed */
	char *name;
	GdkInputSource source;
	GdkInputMode mode;
	gboolean has_cursor;
	GdkSeatCapabilities capabilities;
};

struct _GdkMonitor {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed */
	GdkRectangle geometry;
	int scale_factor;
	char *model;
};

struct _GdkEventSequence {
	int dummy;
};

struct _GdkEvent {
	gint ref_count;
	GdkEventType type;
	GdkSurface *surface; /* strong ref while event lives */
	GdkDisplay *display; /* borrowed */
	GdkSeat *seat; /* borrowed */
	GdkDevice *device; /* borrowed */
	GdkEventSequence *sequence; /* static sentinel for touch */
	guint32 time;
	double x;
	double y;
	guint button;
	guint keyval;
	guint keycode;
	guint32 unicode;
	GdkModifierType state;
	GdkModifierType consumed_modifiers;
	guint key_layout;
	guint key_level;
	gboolean key_is_modifier;
	GdkScrollDirection direction;
	GdkScrollUnit scroll_unit;
	double delta_x;
	double delta_y;
	gboolean scroll_is_stop;
	gboolean emulated;
};

/* Internal decoded cursor bitmap (native 0xAARRGGBB, premultiplied). */
typedef struct DtkCursorPixels {
	int width;
	int height;
	int hotspot_x;
	int hotspot_y;
	guint8 *pixels; /* owned by caller (g_free) */
} DtkCursorPixels;

/* Append an internal cached-layer render node (DTK animation compositor). */
G_GNUC_INTERNAL void dtk_snapshot_append_layer_internal(GdkSnapshot *snapshot,
							DtkLayer *layer, float x, float y,
							float sx, float sy, float opacity);
/* Append a slice of a cached layer surface stretched into a destination rect. */
G_GNUC_INTERNAL void dtk_snapshot_append_layer_slice(GdkSnapshot *snapshot, DtkLayer *layer,
						     int src_x, int src_y, int src_w,
						     int src_h, float x, float y,
						     float w, float h);

/* --- display internals --- */
G_GNUC_INTERNAL void dtk_gdk_display_set_event_handler(GdkDisplay *display,
						       DtkGdkEventHandler handler,
						       gpointer data);
G_GNUC_INTERNAL gboolean dtk_gdk_display_has_event_handler(GdkDisplay *display);
G_GNUC_INTERNAL void dtk_gdk_display_schedule_frames(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_display_advance_frames(GdkDisplay *display);
G_GNUC_INTERNAL GdkFrameClock *dtk_gdk_display_get_clock_for_surface(GdkSurface *surface);
G_GNUC_INTERNAL void dtk_gdk_display_remove_surface(GdkDisplay *display, GdkSurface *surface);
G_GNUC_INTERNAL DtkGdkEventHandler dtk_gdk_display_get_event_handler(GdkDisplay *display,
								     gpointer *data);

/* --- event internals --- */
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_pointer(GdkDisplay *display, GdkEventType type,
						  GdkSurface *surface, double x, double y,
						  guint button, GdkModifierType state);
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_touch(GdkDisplay *display, GdkEventType type,
						GdkSurface *surface, double x, double y,
						GdkModifierType state);
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_touch_ex(GdkDisplay *display,
						     GdkEventType type,
						     GdkSurface *surface, double x, double y,
						     GdkModifierType state,
						     GdkEventSequence *sequence,
						     gboolean emulated);
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_key(GdkDisplay *display, gboolean press,
					      GdkSurface *surface, guint keyval,
					      GdkModifierType state);
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_key_full(GdkDisplay *display, gboolean press,
						     GdkSurface *surface, guint keyval,
						     guint keycode, GdkModifierType state,
						     guint32 unicode,
						     GdkModifierType consumed,
						     guint layout, guint level,
						     gboolean is_modifier);
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_scroll(GdkDisplay *display, GdkSurface *surface,
						   double x, double y,
						   GdkModifierType state,
						   GdkScrollDirection direction,
						   double delta_x, double delta_y,
						   gboolean is_stop, GdkScrollUnit unit);
G_GNUC_INTERNAL GdkEvent *dtk_gdk_event_new_delete(GdkSurface *surface);
G_GNUC_INTERNAL void dtk_gdk_event_emit(GdkDisplay *display, GdkEvent *event);

/* --- toplevel request observer (headless test hook) --- */
G_GNUC_INTERNAL void dtk_gdk_headless_notify_toplevel_request(GdkSurface *surface,
							      gboolean resize,
							      GdkSurfaceEdge edge,
							      GdkDevice *device, int button,
							      double x, double y,
							      guint32 timestamp);

/* --- surface internals --- */
G_GNUC_INTERNAL void dtk_gdk_surface_set_renderer(GdkSurface *surface, GskRenderer *renderer);
G_GNUC_INTERNAL GskRenderer *dtk_gdk_surface_get_renderer(GdkSurface *surface);
G_GNUC_INTERNAL void dtk_gdk_surface_set_renderer_session(GdkSurface *surface,
							  DtkRendererSession *session);
G_GNUC_INTERNAL DtkRendererSession *dtk_gdk_surface_get_renderer_session(
							GdkSurface *surface);
G_GNUC_INTERNAL gboolean dtk_gdk_surface_configure(GdkSurface *surface, int width, int height);
G_GNUC_INTERNAL void dtk_gdk_surface_add_damage(GdkSurface *surface, const GdkRectangle *rect);
G_GNUC_INTERNAL void dtk_gdk_surface_present_damage(GdkSurface *surface);
/* Finish bookkeeping for a frame presented directly by a backend: clamp
 * @damage to surface bounds into last_damage and clear pending damage. */
G_GNUC_INTERNAL void dtk_gdk_surface_presented_direct(GdkSurface *surface,
						       const DtkRegion *damage);
G_GNUC_INTERNAL DtkPaintSurface *dtk_gdk_surface_get_buffer(GdkSurface *surface);
G_GNUC_INTERNAL void dtk_gdk_surface_mark_mapped(GdkSurface *surface, gboolean mapped);
G_GNUC_INTERNAL void dtk_gdk_surface_init_backend_scale(GdkSurface *surface);

/* --- frame clock internals --- */
G_GNUC_INTERNAL GdkFrameClock *dtk_gdk_frame_clock_new(GdkSurface *surface);
DTK_PUBLIC void dtk_frame_clock_advance(GdkFrameClock *clock);
DTK_PUBLIC void dtk_frame_clock_advance_by(GdkFrameClock *clock, gint64 delta_us);
DTK_PUBLIC void dtk_frame_clock_set_test_timestep(GdkFrameClock *clock, gint64 step_us);
DTK_PUBLIC void dtk_frame_clock_set_time(GdkFrameClock *clock, gint64 time_us);
G_GNUC_INTERNAL guint dtk_frame_clock_get_requested(GdkFrameClock *clock);
G_GNUC_INTERNAL void dtk_frame_clock_clear_requested(GdkFrameClock *clock);

/* --- seat/monitor construction --- */
G_GNUC_INTERNAL GdkSeat *dtk_gdk_seat_new(GdkDisplay *display);
G_GNUC_INTERNAL GdkMonitor *dtk_gdk_monitor_new(GdkDisplay *display);
G_GNUC_INTERNAL GdkDevice *dtk_gdk_seat_get_touch(GdkSeat *seat);
G_GNUC_INTERNAL GdkDevice *dtk_gdk_seat_get_keyboard(GdkSeat *seat);
G_GNUC_INTERNAL void dtk_gdk_monitor_set_info(GdkMonitor *monitor, const GdkRectangle *geometry,
					      int scale, const char *model);
G_GNUC_INTERNAL void dtk_gdk_seat_set_capabilities(GdkSeat *seat,
						   GdkSeatCapabilities capabilities);

/* --- CSD capability / window geometry internals --- */
G_GNUC_INTERNAL void dtk_display_manager_display_opened(GdkDisplay *display);
G_GNUC_INTERNAL void dtk_display_manager_display_closed(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_display_supports_csd(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_display_supports_rgba(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_display_has_decoration_manager(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_surface_is_server_decorated(GdkSurface *surface);
G_GNUC_INTERNAL void dtk_gdk_surface_set_csd_geometry(GdkSurface *surface,
						      gboolean enabled, int left, int top,
						      int right, int bottom, int radius);
G_GNUC_INTERNAL void dtk_gdk_toplevel_set_maximized(GdkSurface *surface,
						    gboolean maximized);
G_GNUC_INTERNAL void dtk_gdk_toplevel_set_fullscreen(GdkSurface *surface,
						     gboolean fullscreen);
G_GNUC_INTERNAL gboolean dtk_gdk_headless_csd_enabled(void);

/* --- cursor internals --- */
G_GNUC_INTERNAL gboolean dtk_gdk_cursor_get_pixels(GdkCursor *cursor, int size, int scale,
						   DtkCursorPixels *out);

/* --- popup internals --- */
G_GNUC_INTERNAL void dtk_gdk_surface_set_popup_layout(GdkSurface *surface, int width,
						      int height, const GdkRectangle *anchor_rect,
						      GdkGravity rect_anchor,
						      GdkGravity surface_anchor,
						      GdkAnchorHints hints, int offset_x,
						      int offset_y);

#ifdef DTK_GFX_ENABLE_WAYLAND
G_GNUC_INTERNAL void dtk_gdk_wayland_get_stats(GdkSurface *surface, guint *presented,
					       guint *configures, guint *frames,
					       guint *releases);
G_GNUC_INTERNAL void dtk_gdk_wayland_sync_monitors(GdkDisplay *display);
G_GNUC_INTERNAL void dtk_gdk_wayland_sync_seat(GdkDisplay *display);
G_GNUC_INTERNAL void dtk_gdk_wayland_surface_set_cursor(GdkSurface *surface,
							GdkCursor *cursor);
G_GNUC_INTERNAL void dtk_gdk_wayland_surface_set_decorated(GdkSurface *surface,
							  gboolean decorated);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_display_has_decoration_manager(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_display_supports_argb(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_surface_is_server_decorated(GdkSurface *surface);
G_GNUC_INTERNAL void dtk_gdk_wayland_get_csd_stats(GdkSurface *surface,
						   gboolean *geometry_sent,
						   int *geometry_x, int *geometry_y,
						   int *geometry_w, int *geometry_h,
						   guint *opaque_updates,
						   guint *opaque_rects,
						   gboolean *alpha_buffer);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_popup_present(GdkSurface *surface);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_clipboard_set_text(GdkDisplay *display,
							const char *text);
G_GNUC_INTERNAL char *dtk_gdk_wayland_clipboard_get_text(GdkDisplay *display);
G_GNUC_INTERNAL void dtk_gdk_wayland_get_direct_stats(GdkSurface *surface,
						      guint *direct_frames,
						      guint *direct_partial,
						      guint *direct_full,
						      guint *sync_copies,
						      guint64 *sync_pixels,
						      guint *fallback_frames);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_snapshot_last(GdkSurface *surface,
						       DtkPaintSurface *dst);
G_GNUC_INTERNAL void dtk_gdk_wayland_connection_drop(GdkDisplay *display,
						   gboolean schedule_reconnect);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_connection_reconnect(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_connection_is_connected(GdkDisplay *display);
G_GNUC_INTERNAL gboolean dtk_gdk_wayland_connection_is_connecting(GdkDisplay *display);
G_GNUC_INTERNAL void dtk_gdk_wayland_connection_get_stats(GdkDisplay *display,
							  guint *disconnects,
							  guint *connects,
							  guint *failed_attempts,
							  guint64 *epoch);
#endif

G_END_DECLS

#endif /* DTK_GDK_PRIVATE_H */
