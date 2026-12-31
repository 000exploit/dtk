/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK surface object. */
#ifndef __GDK_SURFACE_H__
#define __GDK_SURFACE_H__

#include <gdk/gdktypes.h>
#include <gdk/gdkdisplay.h>
#include <gdk/gdkframeclock.h>

/**
 * SECTION:gdksurface
 * @title: Surfaces
 * @short_description: Native surfaces and windowing operations
 *
 * Native surfaces and windowing operations
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_SURFACE:
 *
 * Gets the #GType of #GdkSurface.
 *
 * Since: 4.0
 */
#define GDK_TYPE_SURFACE (gdk_surface_get_type())
/**
 * gdk_surface_get_type:
 *
 * Returns the #GType identifier for #GdkSurface.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_surface_get_type(void);
/**
 * GdkSurface:
 *
 * Represents a native surface.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkSurface, gdk_surface, GDK, SURFACE, GObject)

/**
 * gdk_surface_new_toplevel:
 * @display: a #GdkDisplay
 *
 * Creates a new toplevel surface for @display.
 *
 * Returns: (transfer full) a new #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSurface *gdk_surface_new_toplevel(GdkDisplay *display);
/**
 * gdk_surface_new_popup:
 * @parent: the parent widget or surface, or %NULL
 * @autohide: whether the popup autohides
 *
 * Creates a new popup surface attached to @parent.
 *
 * Returns: (transfer full) a new popup #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSurface *gdk_surface_new_popup(GdkSurface *parent, gboolean autohide);
/**
 * gdk_surface_set_cursor:
 * @surface: a #GdkSurface
 * @cursor: (nullable) a #GdkCursor
 *
 * Sets the cursor used on @surface.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_set_cursor(GdkSurface *surface, GdkCursor *cursor);
/**
 * gdk_surface_get_cursor:
 * @surface: a #GdkSurface
 *
 * Returns the cursor currently set on @surface, or %NULL.
 *
 * Returns: (transfer none) (nullable) the cursor of @surface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkCursor *gdk_surface_get_cursor(GdkSurface *surface);
/**
 * gdk_surface_set_device_cursor:
 * @surface: a #GdkSurface
 * @device: a #GdkDevice
 * @cursor: a #GdkCursor
 *
 * Sets the cursor used for @device on @surface.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_set_device_cursor(GdkSurface *surface, GdkDevice *device,
					      GdkCursor *cursor);
/**
 * gdk_surface_get_device_cursor:
 * @surface: a #GdkSurface
 * @device: a #GdkDevice
 *
 * Returns the cursor set for @device on @surface, or %NULL.
 *
 * Returns: (transfer none) (nullable) the cursor of @device
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkCursor *gdk_surface_get_device_cursor(GdkSurface *surface, GdkDevice *device);
/**
 * gdk_surface_destroy:
 * @surface: a #GdkSurface
 *
 * Destroys @surface and removes it from its display.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_destroy(GdkSurface *surface);
/**
 * gdk_surface_is_destroyed:
 * @surface: a #GdkSurface
 *
 * Returns whether @surface has been destroyed.
 *
 * Returns: %TRUE if @surface is destroyed, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_surface_is_destroyed(GdkSurface *surface);
/**
 * gdk_surface_get_display:
 * @surface: a #GdkSurface
 *
 * Returns the #GdkDisplay of @surface.
 *
 * Returns: (transfer none) the #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_surface_get_display(GdkSurface *surface);
/**
 * gdk_surface_hide:
 * @surface: a #GdkSurface
 *
 * Hides @surface and updates its mapped state.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_hide(GdkSurface *surface);
/**
 * gdk_surface_get_mapped:
 * @surface: a #GdkSurface
 *
 * Returns whether @surface is mapped.
 *
 * Returns: the mapped state of @surface
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_surface_get_mapped(GdkSurface *surface);
/**
 * gdk_surface_get_width:
 * @surface: a #GdkSurface
 *
 * Returns the width of @surface in logical pixels.
 *
 * Returns: the width
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_surface_get_width(GdkSurface *surface);
/**
 * gdk_surface_get_height:
 * @surface: a #GdkSurface
 *
 * Returns the height of @surface in logical pixels.
 *
 * Returns: the height
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_surface_get_height(GdkSurface *surface);
/**
 * gdk_surface_get_scale_factor:
 * @surface: a #GdkSurface
 *
 * Returns the integer scale factor of @surface. Backends with fractional
 * output scaling that upscale at presentation (such as DRM) report 1 here
 * and expose the effective factor through gdk_surface_get_scale().
 *
 * Returns: the scale factor
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_surface_get_scale_factor(GdkSurface *surface);
/**
 * gdk_surface_get_scale:
 * @surface: a #GdkSurface
 *
 * Returns the fractional scale factor of @surface as a double. Equal to
 * gdk_surface_get_scale_factor() on backends without fractional scaling.
 *
 * Returns: the scale
 *
 * Since: 4.12
 */
DTK_PUBLIC double gdk_surface_get_scale(GdkSurface *surface);
/**
 * gdk_surface_translate_coordinates:
 * @from: a #GdkSurface
 * @to: a #GdkSurface
 * @x: (inout) coordinates to translate in place
 * @y: (inout) coordinates to translate in place
 *
 * Translates logical coordinates from @from to @to.
 *
 * Returns: %TRUE if the coordinates were translated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_surface_translate_coordinates(GdkSurface *from, GdkSurface *to,
						      double *x, double *y);
/**
 * gdk_surface_get_device_position:
 * @surface: a #GdkSurface
 * @device: a #GdkDevice
 * @x: (out) (nullable) return location for the x coordinate
 * @y: (out) (nullable) return location for the y coordinate
 * @mask: (out) (nullable) return location for the modifier mask
 *
 * Queries the pointer position of @device on @surface.
 *
 * Returns: %TRUE if the pointer is over @surface
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_surface_get_device_position(GdkSurface *surface, GdkDevice *device,
						    double *x, double *y,
						    GdkModifierType *mask);
/**
 * gdk_surface_queue_render:
 * @surface: a #GdkSurface
 *
 * Schedules a render for @surface on its frame clock.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_queue_render(GdkSurface *surface);
/**
 * gdk_surface_request_layout:
 * @surface: a #GdkSurface
 *
 * Requests layout of @surface on its frame clock.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_request_layout(GdkSurface *surface);
/**
 * gdk_surface_get_frame_clock:
 * @surface: a #GdkSurface
 *
 * Returns the #GdkFrameClock of @surface.
 *
 * Returns: (transfer none) the #GdkFrameClock
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkFrameClock *gdk_surface_get_frame_clock(GdkSurface *surface);
/**
 * gdk_surface_set_input_region:
 * @surface: a #GdkSurface
 * @region: (nullable) a #cairo_region_t
 *
 * Sets the input region of @surface.
 *
 * DTK accepts the argument for API compatibility; the current backends treat
 * the whole surface as input area.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_surface_set_input_region(GdkSurface *surface, cairo_region_t *region);
/**
 * gdk_surface_get_modal_hint:
 * @surface: a #GdkSurface
 *
 * Returns whether @surface was created as a modal surface.
 *
 * This is a DTK extension; upstream GDK tracks modality on #GdkToplevel.
 *
 * Returns: the modal-hint state of @surface
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_surface_get_modal_hint(GdkSurface *surface);

G_END_DECLS

#endif /* __GDK_SURFACE_H__ */
