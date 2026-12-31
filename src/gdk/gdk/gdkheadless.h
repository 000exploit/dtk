/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK headless GDK backend hooks (DTK extension, not upstream GTK API).
 *
 * Included explicitly by tests/apps that want to drive the headless
 * backend: synthetic pointer/touch/key injection, direct pixel access and
 * PNG/PPM screenshot capture. The headless backend is selected through
 * `GDK_BACKEND=headless` (or the DTK_GDK_BACKEND override) or by calling
 * gdk_display_open("headless").
 */
#ifndef __GDK_HEADLESS_H__
#define __GDK_HEADLESS_H__

#include <gdk/gdk.h>

/**
 * SECTION:gdkheadless
 * @title: Headless Backend Hooks
 * @short_description: Synthetic input, pixel access and screenshots (DTK extension)
 *
 * Synthetic input, pixel access and screenshots (DTK extension)
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gdk_headless_display_open:
 *
 * Opens the headless in-memory GDK backend directly.
 *
 * Returns: (transfer full) a new headless #GdkDisplay
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkDisplay *gdk_headless_display_open(void);

/* Synthetic input, in logical surface coordinates. */
/**
 * gdk_headless_inject_pointer_motion:
 * @surface: a #GdkSurface
 * @x: the x coordinate
 * @y: the y coordinate
 *
 * Injects a synthetic pointer motion event at logical surface coordinates.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_pointer_motion(GdkSurface *surface, double x, double y);
/**
 * gdk_headless_inject_pointer_button:
 * @surface: a #GdkSurface
 * @button: the button
 * @press: the press flag
 *
 * Injects a synthetic pointer button press or release event.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_pointer_button(GdkSurface *surface, guint button,
						   gboolean press);
/**
 * gdk_headless_inject_touch:
 * @surface: a #GdkSurface
 * @type: the #GdkEventType
 * @x: the x coordinate
 * @y: the y coordinate
 *
 * Injects a synthetic touch event.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_touch(GdkSurface *surface, GdkEventType type, double x,
					  double y);
/**
 * gdk_headless_inject_key:
 * @surface: a #GdkSurface
 * @press: the press flag
 * @keyval: the keyval
 *
 * Injects a synthetic key press or release event.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_key(GdkSurface *surface, gboolean press, guint keyval);
/**
 * gdk_headless_inject_key_full:
 * @surface: a #GdkSurface
 * @press: the press flag
 * @keyval: the keyval
 * @state: the #GdkModifierType state for the event
 *
 * Injects a synthetic key press or release event with explicit modifier
 * state (DTK test extension; e.g. %GDK_ALT_MASK + %GDK_KEY_Left).
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_key_full(GdkSurface *surface, gboolean press,
					     guint keyval, GdkModifierType state);
/**
 * gdk_headless_inject_scroll:
 * @surface: a #GdkSurface
 * @delta_x: the delta x
 * @delta_y: the delta y
 *
 * Injects a synthetic scroll event with the given deltas.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_scroll(GdkSurface *surface, double delta_x, double delta_y);
/**
 * gdk_headless_inject_scroll_ex:
 * @surface: a #GdkSurface
 * @x: the x coordinate
 * @y: the y coordinate
 * @delta_x: the horizontal delta
 * @delta_y: the vertical delta
 * @direction: the #GdkScrollDirection
 * @unit: the #GdkScrollUnit
 * @is_stop: whether this is a scroll stop event
 *
 * Injects a synthetic scroll event with explicit position, direction, unit
 * and stop flag (DTK test extension).
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_scroll_ex(GdkSurface *surface, double x, double y,
					      double delta_x, double delta_y,
					      GdkScrollDirection direction, GdkScrollUnit unit,
					      gboolean is_stop);
/**
 * gdk_headless_inject_touch_full:
 * @surface: a #GdkSurface
 * @type: the #GdkEventType
 * @x: the x coordinate
 * @y: the y coordinate
 * @sequence: (nullable): the touch sequence, or %NULL for the default sequence
 * @emulated: whether the touch emulates a pointer
 *
 * Injects a synthetic touch event with an explicit sequence and pointer
 * emulation flag (DTK test extension).
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_inject_touch_full(GdkSurface *surface, GdkEventType type,
					       double x, double y,
					       GdkEventSequence *sequence,
					       gboolean emulated);
/**
 * gdk_headless_advance_time:
 * @surface: a #GdkSurface
 * @delta_ms: milliseconds to add to the display event timestamp
 *
 * Advances the display event clock used for subsequent synthetic events
 * (DTK test extension; deterministic event timestamps without sleeping).
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_advance_time(GdkSurface *surface, guint32 delta_ms);
/**
 * gdk_headless_set_time:
 * @surface: a #GdkSurface
 * @time_ms: the new display event timestamp in milliseconds
 *
 * Sets the display event clock used for subsequent synthetic events
 * (DTK test extension).
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_set_time(GdkSurface *surface, guint32 time_ms);

/* Screenshot / buffer access. The returned pixel pointer is borrowed and is
 * valid until the next present or resize of the surface. Pixels are native
 * endian 0xAARRGGBB (premultiplied ARGB8888). */
/**
 * gdk_headless_surface_get_pixels:
 * @surface: a #GdkSurface
 * @pixels: (out) return location for the pixel buffer pointer
 * @width: the width
 * @height: the height
 * @stride: (out) return location for the row stride in bytes
 *
 * Returns the headless front-buffer pixels of @surface.
 *
 * The returned pointer is borrowed and stays valid until the next present or
 * resize. Pixels are native-endian premultiplied 0xAARRGGBB.
 *
 * Returns: %TRUE on success, %FALSE if @surface is not a valid headless surface
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_headless_surface_get_pixels(GdkSurface *surface, const guint8 **pixels,
						    int *width, int *height, int *stride);
/**
 * gdk_headless_surface_write_png:
 * @surface: a #GdkSurface
 * @path: a filesystem path
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Writes the content of @surface as an uncompressed PNG file.
 *
 * Returns: %TRUE on success, %FALSE with @error set on failure
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_headless_surface_write_png(GdkSurface *surface, const char *path,
						   GError **error);
/**
 * gdk_headless_surface_write_ppm:
 * @surface: a #GdkSurface
 * @path: a filesystem path
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Writes the content of @surface as a binary PPM file.
 *
 * Returns: %TRUE on success, %FALSE with @error set on failure
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_headless_surface_write_ppm(GdkSurface *surface, const char *path,
						   GError **error);
/**
 * gdk_headless_surface_encode_png:
 * @surface: a #GdkSurface
 *
 * Encodes the content of @surface as an uncompressed PNG into a #GBytes.
 *
 * Returns: (transfer full) (nullable) a #GBytes containing the PNG, or %NULL on failure
 *
 * Since: 4.24
 */
DTK_PUBLIC GBytes *gdk_headless_surface_encode_png(GdkSurface *surface);

/**
 * GdkHeadlessToplevelRequestFunc:
 * @surface: the target #GdkSurface
 * @resize: %TRUE for a resize request, %FALSE for a move request
 * @edge: the requested #GdkSurfaceEdge when @resize is %TRUE
 * @device: (nullable): the device passed to the request
 * @button: the button passed to the request
 * @x: the surface x coordinate passed to the request
 * @y: the surface y coordinate passed to the request
 * @timestamp: the event timestamp passed to the request
 * @user_data: the data passed to gdk_headless_set_toplevel_request_func()
 *
 * Observer callback for interactive toplevel move and resize requests.
 *
 * Since: 4.24
 */
typedef void (*GdkHeadlessToplevelRequestFunc)(GdkSurface *surface, gboolean resize,
					       GdkSurfaceEdge edge, GdkDevice *device,
					       int button, double x, double y,
					       guint32 timestamp, gpointer user_data);
/**
 * gdk_headless_set_toplevel_request_func:
 * @func: (nullable): callback invoked for move and resize requests, or %NULL
 * @user_data: user data passed to @func
 *
 * Installs or clears a test observer for interactive toplevel move and
 * resize requests on the headless backend.
 *
 * The headless backend cannot move or resize real windows, so requests are
 * no-ops; the observer lets tests verify that widgets such as
 * #GtkWindowHandle and AdwHeaderBar issued the expected request arguments.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_set_toplevel_request_func(GdkHeadlessToplevelRequestFunc func,
						       gpointer user_data);

/**
 * gdk_headless_set_csd_enabled:
 * @enabled: whether headless windows may enable client-side decorations
 *
 * Overrides the headless CSD opt-in normally controlled by the
 * `DTK_HEADLESS_CSD=1` environment variable. Headless windows are
 * content-only opaque by default; enabling this lets decorated windows
 * allocate transparent shadow margins and alpha corners for CSD pixel and
 * geometry tests. `DTK_CSD=0` still forces CSD off.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_headless_set_csd_enabled(gboolean enabled);
/**
 * gdk_headless_get_csd_enabled:
 *
 * Returns the current headless CSD opt-in state (test hook override or the
 * `DTK_HEADLESS_CSD=1` environment value).
 *
 * Returns: %TRUE when headless CSD is enabled
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_headless_get_csd_enabled(void);

/* The damage region reported by the last present (union bounds). */
/**
 * gdk_headless_surface_get_last_damage:
 * @surface: a #GdkSurface
 * @out_damage: (out) return location for the last damage rectangle
 *
 * Retrieves the union bounds of the damage region reported by the last
 * present.
 *
 * Returns: %TRUE if a damage rectangle was available, %FALSE otherwise
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_headless_surface_get_last_damage(GdkSurface *surface,
							 GdkRectangle *out_damage);

G_END_DECLS

#endif /* __GDK_HEADLESS_H__ */
