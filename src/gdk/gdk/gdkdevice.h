/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK device. */
#ifndef __GDK_DEVICE_H__
#define __GDK_DEVICE_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkdevice
 * @title: Input Devices
 * @short_description: Input device representation
 *
 * Input device representation
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_DEVICE:
 *
 * Gets the #GType of #GdkDevice.
 *
 * Since: 4.0
 */
#define GDK_TYPE_DEVICE (gdk_device_get_type())
/**
 * gdk_device_get_type:
 *
 * Returns the #GType identifier for #GdkDevice.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_device_get_type(void);
/**
 * GdkDevice:
 *
 * Represents an input device.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkDevice, gdk_device, GDK, DEVICE, GObject)

/**
 * gdk_device_get_name:
 * @device: a #GdkDevice
 *
 * Gets the name of @device.
 *
 * Returns: (transfer none) the #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gdk_device_get_name(GdkDevice *device);
/**
 * gdk_device_get_display:
 * @device: a #GdkDevice
 *
 * Gets the display of @device.
 *
 * Returns: (transfer none) the #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_device_get_display(GdkDevice *device);
/**
 * gdk_device_get_seat:
 * @device: a #GdkDevice
 *
 * Gets the seat of @device.
 *
 * Returns: (transfer none) the #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSeat *gdk_device_get_seat(GdkDevice *device);
/**
 * gdk_device_get_source:
 * @device: a #GdkDevice
 *
 * Gets the input source of @device.
 *
 * Returns: (transfer none) the input source
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkInputSource gdk_device_get_source(GdkDevice *device);
/**
 * gdk_device_get_mode:
 * @device: a #GdkDevice
 *
 * Returns the input mode of @device.
 *
 * This is a DTK extension.
 *
 * Returns: (transfer none) the mode
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkInputMode gdk_device_get_mode(GdkDevice *device);
/**
 * gdk_device_get_has_cursor:
 * @device: a #GdkDevice
 *
 * Returns whether @device has an associated cursor.
 *
 * Returns: %TRUE if @device has a cursor, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_device_get_has_cursor(GdkDevice *device);
DTK_PUBLIC gboolean gdk_device_get_caps_lock_state(GdkDevice *device);
/**
 * gdk_device_get_surface_at_position:
 * @device: a #GdkDevice
 * @win_x: (out) (nullable) return location for the win x
 * @win_y: (out) (nullable) return location for the win y
 *
 * Returns the surface under the pointer for @device and stores its coordinates
 * in @win_x and @win_y.
 *
 * Returns: (transfer none) (nullable) the #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSurface *gdk_device_get_surface_at_position(GdkDevice *device, double *win_x,
							  double *win_y);

G_END_DECLS

#endif /* __GDK_DEVICE_H__ */
