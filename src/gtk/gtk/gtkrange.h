/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkRange base widget for sliders and scroll controls. */
#ifndef __GTK_RANGE_H__
#define __GTK_RANGE_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkadjustment.h>

/**
 * SECTION:gtkrange
 * @title: Range
 * @short_description: Base widget for sliders and scroll controls
 *
 * Base widget for sliders and scroll controls
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_RANGE:
 *
 * Gets the #GType of #GtkRange.
 *
 * Since: 4.0
 */
#define GTK_TYPE_RANGE (gtk_range_get_type())
/**
 * gtk_range_get_type:
 *
 * Returns the #GType identifier for #GtkRange.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_range_get_type(void);
/**
 * GtkRange:
 *
 * Base widget for sliders and scroll controls.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkRange, gtk_range, GTK, RANGE, GtkWidget)

/**
 * GtkRangeClass:
 * @parent_class: parent class
 * @value_changed: class handler for the ::value-changed signal
 * @adjust_bounds: class handler for the ::adjust-bounds signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkRange.
 *
 * Since: 4.0
 */
struct _GtkRangeClass {
	GtkWidgetClass parent_class;

	void (*value_changed)(GtkRange *range);
	void (*adjust_bounds)(GtkRange *range, double new_value);

	gpointer padding[8];
};

/**
 * gtk_range_set_adjustment:
 * @range: a #GtkRange
 * @adjustment: a #GtkAdjustment
 *
 * Sets the #GtkAdjustment of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_adjustment(GtkRange *range, GtkAdjustment *adjustment);
/**
 * gtk_range_get_adjustment:
 * @range: a #GtkRange
 *
 * Returns the #GtkAdjustment of @range.
 *
 * Returns: (transfer none) the #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_range_get_adjustment(GtkRange *range);
/**
 * gtk_range_set_inverted:
 * @range: a #GtkRange
 * @setting: whether to enable the setting
 *
 * Sets the inverted flag of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_inverted(GtkRange *range, gboolean setting);
/**
 * gtk_range_get_inverted:
 * @range: a #GtkRange
 *
 * Gets the inverted flag of @range.
 *
 * Returns: the inverted setting of @range
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_range_get_inverted(GtkRange *range);
/**
 * gtk_range_set_flippable:
 * @range: a #GtkRange
 * @flippable: whether the widget is flippable
 *
 * Sets the flippable flag of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_flippable(GtkRange *range, gboolean flippable);
/**
 * gtk_range_get_flippable:
 * @range: a #GtkRange
 *
 * Gets the flippable flag of @range.
 *
 * Returns: the flippable setting of @range
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_range_get_flippable(GtkRange *range);
/**
 * gtk_range_set_slider_size_fixed:
 * @range: a #GtkRange
 * @size_fixed: whether the slider size is fixed
 *
 * Sets the fixed slider size flag of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_slider_size_fixed(GtkRange *range, gboolean size_fixed);
/**
 * gtk_range_get_slider_size_fixed:
 * @range: a #GtkRange
 *
 * Gets the fixed slider size flag of @range.
 *
 * Returns: the slider-size-fixed setting of @range
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_range_get_slider_size_fixed(GtkRange *range);
/**
 * gtk_range_get_range_rect:
 * @range: a #GtkRange
 * @range_rect: (out) return location for the range rectangle
 *
 * Retrieves the rectangle of the slider track of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_get_range_rect(GtkRange *range, GdkRectangle *range_rect);
/**
 * gtk_range_get_slider_range:
 * @range: a #GtkRange
 * @slider_start: (nullable) (out) return location for the slider start
 * @slider_end: (nullable) (out) return location for the slider end
 *
 * Retrieves the pixel range of the slider of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_get_slider_range(GtkRange *range, int *slider_start,
					   int *slider_end);
/**
 * gtk_range_set_increments:
 * @range: a #GtkRange
 * @step: the step increment
 * @page: the page increment
 *
 * Sets the step and page increments of the adjustment of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_increments(GtkRange *range, double step, double page);
/**
 * gtk_range_set_range:
 * @range: a #GtkRange
 * @min: the minimum value
 * @max: the maximum value
 *
 * Sets the lower and upper bounds of the adjustment of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_range(GtkRange *range, double min, double max);
/**
 * gtk_range_set_value:
 * @range: a #GtkRange
 * @value: the value
 *
 * Sets the value of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_value(GtkRange *range, double value);
/**
 * gtk_range_get_value:
 * @range: a #GtkRange
 *
 * Returns the value of @range.
 *
 * Returns: the value
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_range_get_value(GtkRange *range);
/**
 * gtk_range_set_show_fill_level:
 * @range: a #GtkRange
 * @show_fill_level: whether to show the fill level
 *
 * Sets the show-fill-level flag of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_show_fill_level(GtkRange *range, gboolean show_fill_level);
/**
 * gtk_range_get_show_fill_level:
 * @range: a #GtkRange
 *
 * Gets the show-fill-level flag of @range.
 *
 * Returns: the show-fill-level setting of @range
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_range_get_show_fill_level(GtkRange *range);
/**
 * gtk_range_set_restrict_to_fill_level:
 * @range: a #GtkRange
 * @restrict_to_fill_level: whether to restrict to the fill level
 *
 * Sets the restrict-to-fill-level flag of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_restrict_to_fill_level(GtkRange *range,
						     gboolean restrict_to_fill_level);
/**
 * gtk_range_get_restrict_to_fill_level:
 * @range: a #GtkRange
 *
 * Gets the restrict-to-fill-level flag of @range.
 *
 * Returns: the restrict-to-fill-level setting of @range
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_range_get_restrict_to_fill_level(GtkRange *range);
/**
 * gtk_range_set_fill_level:
 * @range: a #GtkRange
 * @fill_level: the fill level
 *
 * Sets the fill level of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_fill_level(GtkRange *range, double fill_level);
/**
 * gtk_range_get_fill_level:
 * @range: a #GtkRange
 *
 * Gets the fill level of @range.
 *
 * Returns: the fill level
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_range_get_fill_level(GtkRange *range);
/**
 * gtk_range_set_round_digits:
 * @range: a #GtkRange
 * @round_digits: the round digits
 *
 * Sets the rounding digits of @range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_range_set_round_digits(GtkRange *range, int round_digits);
/**
 * gtk_range_get_round_digits:
 * @range: a #GtkRange
 *
 * Gets the rounding digits of @range.
 *
 * Returns: the rounding digits
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_range_get_round_digits(GtkRange *range);

G_END_DECLS

#endif /* __GTK_RANGE_H__ */
