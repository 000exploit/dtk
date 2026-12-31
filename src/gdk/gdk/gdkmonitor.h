/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK monitor. */
#ifndef __GDK_MONITOR_H__
#define __GDK_MONITOR_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkmonitor
 * @title: Monitors
 * @short_description: Display monitor geometry and scale
 *
 * Display monitor geometry and scale
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_MONITOR:
 *
 * Gets the #GType of #GdkMonitor.
 *
 * Since: 4.0
 */
#define GDK_TYPE_MONITOR (gdk_monitor_get_type())
/**
 * gdk_monitor_get_type:
 *
 * Returns the #GType identifier for #GdkMonitor.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_monitor_get_type(void);
/**
 * GdkMonitor:
 *
 * Represents a display monitor.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkMonitor, gdk_monitor, GDK, MONITOR, GObject)

/**
 * gdk_monitor_get_display:
 * @monitor: a #GdkMonitor
 *
 * Returns the #GdkDisplay of @monitor.
 *
 * Returns: (transfer none) the #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_monitor_get_display(GdkMonitor *monitor);
/**
 * gdk_monitor_get_geometry:
 * @monitor: a #GdkMonitor
 * @geometry: (out) return location for the geometry
 *
 * Retrieves the geometry of @monitor in application pixels.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_monitor_get_geometry(GdkMonitor *monitor, GdkRectangle *geometry);
/**
 * gdk_monitor_get_width:
 * @monitor: a #GdkMonitor
 *
 * Returns the width of @monitor in pixels.
 *
 * This is a DTK extension.
 *
 * Returns: the width
 *
 * Since: 4.24
 */
DTK_PUBLIC int gdk_monitor_get_width(GdkMonitor *monitor);
/**
 * gdk_monitor_get_height:
 * @monitor: a #GdkMonitor
 *
 * Returns the height of @monitor in pixels.
 *
 * This is a DTK extension.
 *
 * Returns: the height
 *
 * Since: 4.24
 */
DTK_PUBLIC int gdk_monitor_get_height(GdkMonitor *monitor);
/**
 * gdk_monitor_get_scale_factor:
 * @monitor: a #GdkMonitor
 *
 * Returns the integer scale factor of @monitor.
 *
 * Returns: the scale factor
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_monitor_get_scale_factor(GdkMonitor *monitor);
/**
 * gdk_monitor_get_model:
 * @monitor: a #GdkMonitor
 *
 * Returns the model name of @monitor, or %NULL.
 *
 * Returns: (transfer none) (nullable) the model name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gdk_monitor_get_model(GdkMonitor *monitor);
/**
 * gdk_monitor_is_valid:
 * @monitor: a #GdkMonitor
 *
 * Returns whether @monitor is valid.
 *
 * Returns: %TRUE if @monitor is valid
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_monitor_is_valid(GdkMonitor *monitor);

G_END_DECLS

#endif /* __GDK_MONITOR_H__ */
