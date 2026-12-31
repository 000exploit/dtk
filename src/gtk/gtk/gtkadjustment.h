/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkAdjustment scrollable range model. */
#ifndef __GTK_ADJUSTMENT_H__
#define __GTK_ADJUSTMENT_H__

#include <gtk/gtktypes.h>

/**
 * SECTION:gtkadjustment
 * @title: Adjustments
 * @short_description: Scrollable range model
 *
 * Scrollable range model
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_ADJUSTMENT:
 *
 * Gets the #GType of #GtkAdjustment.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ADJUSTMENT (gtk_adjustment_get_type())
/**
 * gtk_adjustment_get_type:
 *
 * Returns the #GType identifier for #GtkAdjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_adjustment_get_type(void);
/**
 * GtkAdjustment:
 *
 * Scrollable range model.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkAdjustment, gtk_adjustment, GTK, ADJUSTMENT, GInitiallyUnowned)

/**
 * GtkAdjustmentClass:
 * @parent_class: parent class
 * @changed: class handler for the ::changed signal
 * @value_changed: class handler for the ::value-changed signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkAdjustment.
 *
 * Since: 4.0
 */
struct _GtkAdjustmentClass {
	GInitiallyUnownedClass parent_class;

	void (*changed)(GtkAdjustment *adjustment);
	void (*value_changed)(GtkAdjustment *adjustment);

	gpointer padding[4];
};

/**
 * gtk_adjustment_new:
 * @value: the value
 * @lower: the lower bound
 * @upper: the upper bound
 * @step_increment: the step increment
 * @page_increment: the page increment
 * @page_size: the page size
 *
 * Creates a new #GtkAdjustment.
 *
 * Returns: (transfer none) a new floating #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_adjustment_new(double value, double lower, double upper,
					     double step_increment, double page_increment,
					     double page_size);
/**
 * gtk_adjustment_clamp_page:
 * @adjustment: a #GtkAdjustment
 * @lower: the lower bound
 * @upper: the upper bound
 *
 * Clamps the value of @adjustment so the page between @lower and @upper stays
 * visible.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_clamp_page(GtkAdjustment *adjustment, double lower,
					  double upper);
/**
 * gtk_adjustment_get_value:
 * @adjustment: a #GtkAdjustment
 *
 * Gets the value of @adjustment.
 *
 * Returns: the value
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_value(GtkAdjustment *adjustment);
/**
 * gtk_adjustment_set_value:
 * @adjustment: a #GtkAdjustment
 * @value: the value
 *
 * Sets the value of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_set_value(GtkAdjustment *adjustment, double value);
/**
 * gtk_adjustment_get_lower:
 * @adjustment: a #GtkAdjustment
 *
 * Gets the lower bound of @adjustment.
 *
 * Returns: the lower bound
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_lower(GtkAdjustment *adjustment);
/**
 * gtk_adjustment_set_lower:
 * @adjustment: a #GtkAdjustment
 * @lower: the lower bound
 *
 * Sets the lower bound of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_set_lower(GtkAdjustment *adjustment, double lower);
/**
 * gtk_adjustment_get_upper:
 * @adjustment: a #GtkAdjustment
 *
 * Gets the upper bound of @adjustment.
 *
 * Returns: the upper bound
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_upper(GtkAdjustment *adjustment);
/**
 * gtk_adjustment_set_upper:
 * @adjustment: a #GtkAdjustment
 * @upper: the upper bound
 *
 * Sets the upper bound of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_set_upper(GtkAdjustment *adjustment, double upper);
/**
 * gtk_adjustment_get_step_increment:
 * @adjustment: a #GtkAdjustment
 *
 * Gets the step increment of @adjustment.
 *
 * Returns: the step increment
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_step_increment(GtkAdjustment *adjustment);
/**
 * gtk_adjustment_set_step_increment:
 * @adjustment: a #GtkAdjustment
 * @step: the step increment
 *
 * Sets the step increment of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_set_step_increment(GtkAdjustment *adjustment, double step);
/**
 * gtk_adjustment_get_page_increment:
 * @adjustment: a #GtkAdjustment
 *
 * Gets the page increment of @adjustment.
 *
 * Returns: the page increment
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_page_increment(GtkAdjustment *adjustment);
/**
 * gtk_adjustment_set_page_increment:
 * @adjustment: a #GtkAdjustment
 * @page: the page increment
 *
 * Sets the page increment of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_set_page_increment(GtkAdjustment *adjustment, double page);
/**
 * gtk_adjustment_get_page_size:
 * @adjustment: a #GtkAdjustment
 *
 * Gets the page size of @adjustment.
 *
 * Returns: the page size
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_page_size(GtkAdjustment *adjustment);
/**
 * gtk_adjustment_set_page_size:
 * @adjustment: a #GtkAdjustment
 * @page_size: the page size
 *
 * Sets the page size of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_set_page_size(GtkAdjustment *adjustment, double page_size);
/**
 * gtk_adjustment_configure:
 * @adjustment: a #GtkAdjustment
 * @value: the value
 * @lower: the lower bound
 * @upper: the upper bound
 * @step_increment: the step increment
 * @page_increment: the page increment
 * @page_size: the page size
 *
 * Reconfigures all bounds and increments of @adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_adjustment_configure(GtkAdjustment *adjustment, double value, double lower,
					 double upper, double step_increment,
					 double page_increment, double page_size);
/**
 * gtk_adjustment_get_minimum_increment:
 * @adjustment: a #GtkAdjustment
 *
 * Returns the smaller of the step and page increments of @adjustment.
 *
 * Returns: the minimum increment
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_adjustment_get_minimum_increment(GtkAdjustment *adjustment);

G_END_DECLS

#endif /* __GTK_ADJUSTMENT_H__ */
