/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK seat. */
#ifndef __GDK_SEAT_H__
#define __GDK_SEAT_H__

#include <gdk/gdktypes.h>
#include <gdk/gdkdevice.h>

/**
 * SECTION:gdkseat
 * @title: Seats
 * @short_description: Input device groups
 *
 * Input device groups
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_SEAT:
 *
 * Gets the #GType of #GdkSeat.
 *
 * Since: 4.0
 */
#define GDK_TYPE_SEAT (gdk_seat_get_type())
/**
 * gdk_seat_get_type:
 *
 * Returns the #GType identifier for #GdkSeat.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_seat_get_type(void);
/**
 * GdkSeat:
 *
 * Groups related input devices.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkSeat, gdk_seat, GDK, SEAT, GObject)

/**
 * gdk_seat_get_display:
 * @seat: a #GdkSeat
 *
 * Returns the #GdkDisplay of @seat.
 *
 * Returns: (transfer none) the #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_seat_get_display(GdkSeat *seat);
/**
 * gdk_seat_get_capabilities:
 * @seat: a #GdkSeat
 *
 * Returns the capabilities of @seat.
 *
 * Returns: (transfer none) the capabilities
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSeatCapabilities gdk_seat_get_capabilities(GdkSeat *seat);
/**
 * gdk_seat_get_pointer:
 * @seat: a #GdkSeat
 *
 * Returns the pointer device of @seat, or %NULL.
 *
 * Returns: (transfer none) (nullable) the pointer #GdkDevice
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDevice *gdk_seat_get_pointer(GdkSeat *seat);
/**
 * gdk_seat_get_keyboard:
 * @seat: a #GdkSeat
 *
 * Returns the keyboard device of @seat, or %NULL.
 *
 * Returns: (transfer none) (nullable) the keyboard #GdkDevice
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDevice *gdk_seat_get_keyboard(GdkSeat *seat);
/**
 * gdk_seat_get_devices:
 * @seat: a #GdkSeat
 * @capabilities: the capabilities
 *
 * Returns a newly allocated list of devices matching @capabilities.
 *
 * The returned #GList stores borrowed #GdkDevice pointers.
 *
 * Returns: (transfer container) a newly allocated #GList of borrowed #GdkDevice pointers
 *
 * Since: 4.0
 */
DTK_PUBLIC GList *gdk_seat_get_devices(GdkSeat *seat, GdkSeatCapabilities capabilities);

G_END_DECLS

#endif /* __GDK_SEAT_H__ */
