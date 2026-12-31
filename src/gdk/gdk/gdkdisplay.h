/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK display object. */
#ifndef __GDK_DISPLAY_H__
#define __GDK_DISPLAY_H__

#include <gdk/gdktypes.h>
#include <gdk/gdkevents.h>
#include <gdk/gdkseat.h>
#include <gdk/gdkmonitor.h>
#include <gdk/gdkapplaunchcontext.h>

/**
 * SECTION:gdkdisplay
 * @title: Displays
 * @short_description: Display connections and backend selection
 *
 * Display connections and backend selection
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_DISPLAY:
 *
 * Gets the #GType of #GdkDisplay.
 *
 * Since: 4.0
 */
#define GDK_TYPE_DISPLAY (gdk_display_get_type())
/**
 * gdk_display_get_type:
 *
 * Returns the #GType identifier for #GdkDisplay.
 *
 * Returns: the #GType of #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_display_get_type(void);
/**
 * GdkDisplay:
 *
 * Represents a connection to a display backend.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkDisplay, gdk_display, GDK, DISPLAY, GObject)

/**
 * gdk_display_open:
 * @display_name: (nullable) the backend name or %NULL for automatic selection
 *
 * Opens a display using the selected GDK backend.
 *
 * @display_name is a comma-separated backend candidate list or %NULL to use
 * the environment/default policy. The first usable compiled-in backend wins;
 * returns %NULL (with a warning) when none is usable.
 *
 * Returns: (transfer full) (nullable) a new #GdkDisplay, or %NULL on failure
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_display_open(const char *display_name);
/**
 * gdk_display_get_default:
 *
 * Returns the default #GdkDisplay, opening one on first use.
 *
 * Returns: (transfer none) (nullable) the default #GdkDisplay, or %NULL
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_display_get_default(void);
/**
 * gdk_display_get_name:
 * @display: a #GdkDisplay
 *
 * Returns the backend name of @display.
 *
 * Returns: (transfer none) the pending frames value
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gdk_display_get_name(GdkDisplay *display);
/**
 * gdk_display_supports_shadow_width:
 * @display: a #GdkDisplay
 *
 * Returns whether @display can support client-side window shadows and
 * transparent shadow margins (Wayland and opted-in headless windows).
 * DRM/recovery displays always return %FALSE.
 *
 * Returns: %TRUE if client-side shadow margins are supported
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_display_supports_shadow_width(GdkDisplay *display);
/**
 * gdk_display_get_default_cursor_size:
 * @display: a #GdkDisplay
 *
 * Returns the default cursor size in pixels.
 *
 * The DTK implementation always returns 24.
 *
 * Returns: the default cursor size
 *
 * Since: 4.24
 */
DTK_PUBLIC int gdk_display_get_default_cursor_size(GdkDisplay *display);
/**
 * gdk_display_get_maximal_cursor_size:
 * @display: a #GdkDisplay
 * @width: (out) return location for the maximal width
 * @height: (out) return location for the maximal height
 *
 * Returns the maximal cursor size supported by @display.
 *
 * The DTK implementation always reports 64x64.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_display_get_maximal_cursor_size(GdkDisplay *display, int *width,
						    int *height);
/**
 * gdk_display_get_clipboard:
 * @display: a #GdkDisplay
 *
 * Returns the clipboard object of @display.
 *
 * Returns: (transfer none) the #GdkClipboard of @display
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkClipboard *gdk_display_get_clipboard(GdkDisplay *display);
/**
 * gdk_display_get_primary_clipboard:
 * @display: a #GdkDisplay
 *
 * Returns the primary selection clipboard object of @display.
 *
 * Returns: (transfer none) the primary #GdkClipboard of @display
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkClipboard *gdk_display_get_primary_clipboard(GdkDisplay *display);
/**
 * gdk_display_get_app_launch_context:
 * @display: a #GdkDisplay
 *
 * Returns a new application launch context for @display.
 *
 * Returns: (transfer full): a new #GdkAppLaunchContext
 */
DTK_PUBLIC GdkAppLaunchContext *gdk_display_get_app_launch_context(GdkDisplay *display);
/* Returns display-specific settings; DTK has no backend setting store yet. */
DTK_PUBLIC gboolean gdk_display_get_setting(GdkDisplay *display, const char *name, GValue *value);
/**
 * gdk_display_flush:
 * @display: a #GdkDisplay
 *
 * Flushes pending backend requests for @display.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_display_flush(GdkDisplay *display);
/**
 * gdk_display_sync:
 * @display: a #GdkDisplay
 *
 * Flushes and synchronously advances all pending frame callbacks.
 *
 * This is a deterministic test-friendly helper: pending frames are completed
 * immediately instead of waiting for the backend frame loop.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_display_sync(GdkDisplay *display);
/**
 * gdk_display_close:
 * @display: a #GdkDisplay
 *
 * Closes @display and releases its surfaces and backend resources.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_display_close(GdkDisplay *display);
/**
 * gdk_display_is_closed:
 * @display: a #GdkDisplay
 *
 * Returns whether @display has been closed.
 *
 * Returns: %TRUE if @display is closed, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_display_is_closed(GdkDisplay *display);
/**
 * gdk_display_get_default_seat:
 * @display: a #GdkDisplay
 *
 * Returns the default #GdkSeat of @display.
 *
 * Returns: (transfer none) (nullable) the pending frames value
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSeat *gdk_display_get_default_seat(GdkDisplay *display);
/**
 * gdk_display_get_monitors:
 * @self: the instance
 *
 * Returns a newly allocated list of monitors attached to @display.
 *
 * Unlike upstream GDK this returns a #GList of borrowed #GdkMonitor pointers
 * rather than a #GListModel.
 *
 * Returns: (transfer none) the pending frames value
 *
 * Since: 4.0
 */
DTK_PUBLIC GList *gdk_display_get_monitors(GdkDisplay *self);
/**
 * gdk_display_get_monitor_at_surface:
 * @display: a #GdkDisplay
 * @surface: a #GdkSurface
 *
 * Returns the monitor containing @surface, or the first monitor as fallback.
 *
 * Returns: (transfer none) (nullable) the pending frames value
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkMonitor *gdk_display_get_monitor_at_surface(GdkDisplay *display,
							  GdkSurface *surface);
/**
 * gdk_display_put_event:
 * @display: a #GdkDisplay
 * @event: a #GdkEvent
 *
 * Emits @event through the display event handler.
 *
 * This is a direct synchronous dispatch used by backends and tests; there is
 * no event queue delay.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_display_put_event(GdkDisplay *display, GdkEvent *event);
/**
 * gdk_display_has_pending_frames:
 * @display: a #GdkDisplay
 *
 * Returns whether @display has frame callbacks queued.
 *
 * Returns: %TRUE if frames are pending, %FALSE otherwise
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_display_has_pending_frames(GdkDisplay *display);

G_END_DECLS

#endif /* __GDK_DISPLAY_H__ */
