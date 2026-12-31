/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkScale slider widget. */
#ifndef __GTK_SCALE_H__
#define __GTK_SCALE_H__

#include <gtk/gtkrange.h>

/**
 * SECTION:gtkscale
 * @title: Scale
 * @short_description: Slider widget
 *
 * Slider widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SCALE:
 *
 * Gets the #GType of #GtkScale.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SCALE (gtk_scale_get_type())
/**
 * gtk_scale_get_type:
 *
 * Returns the #GType identifier for #GtkScale.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_scale_get_type(void);
/**
 * GtkScale:
 *
 * Slider widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkScale, gtk_scale, GTK, SCALE, GtkRange)

/**
 * GtkScaleClass:
 * @parent_class: parent class
 * @get_layout_offsets: compute value-label offsets
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkScale.
 *
 * Since: 4.0
 */
struct _GtkScaleClass {
	GtkRangeClass parent_class;

	void (*get_layout_offsets)(GtkScale *scale, int *x, int *y);

	gpointer padding[8];
};

/**
 * gtk_scale_new:
 * @orientation: the #GtkOrientation
 * @adjustment: (nullable) a #GtkAdjustment
 *
 * Creates a new #GtkScale using @adjustment, or a default adjustment when
 * %NULL.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_scale_new(GtkOrientation orientation, GtkAdjustment *adjustment);
/**
 * gtk_scale_new_with_range:
 * @orientation: the #GtkOrientation
 * @min: the minimum value
 * @max: the maximum value
 * @step: the step increment
 *
 * Creates a new #GtkScale with a freshly created adjustment for the given
 * range.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_scale_new_with_range(GtkOrientation orientation, double min,
					      double max, double step);
/**
 * gtk_scale_set_digits:
 * @scale: a #GtkScale
 * @digits: the number of digits
 *
 * Sets the number of digits of @scale.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scale_set_digits(GtkScale *scale, int digits);
/**
 * gtk_scale_get_digits:
 * @scale: a #GtkScale
 *
 * Gets the number of digits of @scale.
 *
 * Returns: the number of digits
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_scale_get_digits(GtkScale *scale);
/**
 * gtk_scale_set_draw_value:
 * @scale: a #GtkScale
 * @draw_value: whether to draw the value
 *
 * Sets the draw-value flag of @scale.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scale_set_draw_value(GtkScale *scale, gboolean draw_value);
/**
 * gtk_scale_get_draw_value:
 * @scale: a #GtkScale
 *
 * Gets the draw-value flag of @scale.
 *
 * Returns: the draw-value setting of @scale
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_scale_get_draw_value(GtkScale *scale);
/**
 * gtk_scale_set_has_origin:
 * @scale: a #GtkScale
 * @has_origin: whether to draw the origin
 *
 * Sets the has-origin flag of @scale.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scale_set_has_origin(GtkScale *scale, gboolean has_origin);
/**
 * gtk_scale_get_has_origin:
 * @scale: a #GtkScale
 *
 * Gets the has-origin flag of @scale.
 *
 * Returns: %TRUE if @scale draws the origin, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_scale_get_has_origin(GtkScale *scale);
/**
 * gtk_scale_get_layout_offsets:
 * @scale: a #GtkScale
 * @x: (nullable) (out) the x coordinate
 * @y: (nullable) (out) the y coordinate
 *
 * Retrieves the offsets of the value label of @scale.
 *
 * DTK returns fixed compatibility offsets (4, 2).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scale_get_layout_offsets(GtkScale *scale, int *x, int *y);

G_END_DECLS

#endif /* __GTK_SCALE_H__ */
