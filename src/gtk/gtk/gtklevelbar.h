/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkLevelBar level indicator widget. */
#ifndef __GTK_LEVEL_BAR_H__
#define __GTK_LEVEL_BAR_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtklevelbar
 * @title: Level Bar
 * @short_description: Bar widget showing a level within an interval
 *
 * #GtkLevelBar displays a value between a minimum and maximum bound, either
 * continuously or as discrete blocks, with optional inverted drawing and
 * named offset values.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_LEVEL_BAR_OFFSET_LOW:
 *
 * Name of the stock low offset value (0.25).
 *
 * Since: 4.0
 */
#define GTK_LEVEL_BAR_OFFSET_LOW "low"
/**
 * GTK_LEVEL_BAR_OFFSET_HIGH:
 *
 * Name of the stock high offset value (0.75).
 *
 * Since: 4.0
 */
#define GTK_LEVEL_BAR_OFFSET_HIGH "high"
/**
 * GTK_LEVEL_BAR_OFFSET_FULL:
 *
 * Name of the stock full offset value (1.0).
 *
 * Since: 4.0
 */
#define GTK_LEVEL_BAR_OFFSET_FULL "full"

/**
 * GTK_TYPE_LEVEL_BAR:
 *
 * Gets the #GType of #GtkLevelBar.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LEVEL_BAR (gtk_level_bar_get_type())
/**
 * gtk_level_bar_get_type:
 *
 * Returns the #GType identifier for #GtkLevelBar.
 *
 * Returns: the #GType of #GtkLevelBar
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_level_bar_get_type(void);
/**
 * GtkLevelBar:
 *
 * Bar widget displaying a value in an interval.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkLevelBar, gtk_level_bar, GTK, LEVEL_BAR, GtkWidget)

/**
 * gtk_level_bar_new:
 *
 * Creates a new #GtkLevelBar with the default 0..1 interval.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_level_bar_new(void);
/**
 * gtk_level_bar_new_for_interval:
 * @min_value: the minimum value
 * @max_value: the maximum value
 *
 * Creates a new #GtkLevelBar with the given interval.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_level_bar_new_for_interval(double min_value, double max_value);
/**
 * gtk_level_bar_set_mode:
 * @self: a #GtkLevelBar
 * @mode: the #GtkLevelBarMode
 *
 * Sets continuous or discrete rendering.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_set_mode(GtkLevelBar *self, GtkLevelBarMode mode);
/**
 * gtk_level_bar_get_mode:
 * @self: a #GtkLevelBar
 *
 * Returns the rendering mode.
 *
 * Returns: the #GtkLevelBarMode
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkLevelBarMode gtk_level_bar_get_mode(GtkLevelBar *self);
/**
 * gtk_level_bar_set_value:
 * @self: a #GtkLevelBar
 * @value: the new value
 *
 * Sets the displayed value, clamped to the interval.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_set_value(GtkLevelBar *self, double value);
/**
 * gtk_level_bar_get_value:
 * @self: a #GtkLevelBar
 *
 * Returns the current value.
 *
 * Returns: the value
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_level_bar_get_value(GtkLevelBar *self);
/**
 * gtk_level_bar_set_min_value:
 * @self: a #GtkLevelBar
 * @value: the minimum value
 *
 * Sets the interval minimum.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_set_min_value(GtkLevelBar *self, double value);
/**
 * gtk_level_bar_get_min_value:
 * @self: a #GtkLevelBar
 *
 * Returns the interval minimum.
 *
 * Returns: the minimum
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_level_bar_get_min_value(GtkLevelBar *self);
/**
 * gtk_level_bar_set_max_value:
 * @self: a #GtkLevelBar
 * @value: the maximum value
 *
 * Sets the interval maximum.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_set_max_value(GtkLevelBar *self, double value);
/**
 * gtk_level_bar_get_max_value:
 * @self: a #GtkLevelBar
 *
 * Returns the interval maximum.
 *
 * Returns: the maximum
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_level_bar_get_max_value(GtkLevelBar *self);
/**
 * gtk_level_bar_set_inverted:
 * @self: a #GtkLevelBar
 * @inverted: whether to draw from the end
 *
 * Sets whether the bar fills from the end.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_set_inverted(GtkLevelBar *self, gboolean inverted);
/**
 * gtk_level_bar_get_inverted:
 * @self: a #GtkLevelBar
 *
 * Returns whether the bar is inverted.
 *
 * Returns: %TRUE if inverted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_level_bar_get_inverted(GtkLevelBar *self);
/**
 * gtk_level_bar_add_offset_value:
 * @self: a #GtkLevelBar
 * @name: the offset name
 * @value: the offset value
 *
 * Adds or updates a named offset value.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_add_offset_value(GtkLevelBar *self, const char *name,
					       double value);
/**
 * gtk_level_bar_remove_offset_value:
 * @self: a #GtkLevelBar
 * @name: (nullable): the offset name
 *
 * Removes a named offset value. A %NULL name is ignored.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_level_bar_remove_offset_value(GtkLevelBar *self, const char *name);
/**
 * gtk_level_bar_get_offset_value:
 * @self: a #GtkLevelBar
 * @name: the offset name
 * @value: (out) (optional): return location for the value
 *
 * Looks up a named offset value.
 *
 * Returns: %TRUE if the offset exists
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_level_bar_get_offset_value(GtkLevelBar *self, const char *name,
						   double *value);

G_END_DECLS

#endif /* __GTK_LEVEL_BAR_H__ */
