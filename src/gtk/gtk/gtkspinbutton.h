/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSpinButton numeric spin entry widget. */
#ifndef __GTK_SPIN_BUTTON_H__
#define __GTK_SPIN_BUTTON_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkeditable.h>
#include <gtk/gtkadjustment.h>

/**
 * SECTION:gtkspinbutton
 * @title: SpinButton
 * @short_description: Numeric entry with spin buttons
 *
 * #GtkSpinButton is a numeric entry backed by a #GtkAdjustment.  It
 * implements #GtkEditable over its text field and supports keyboard and
 * pointer spinning, decimal digit formatting and custom ::input/::output
 * conversion signals.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_INPUT_ERROR:
 *
 * Value returned from a #GtkSpinButton::input handler when the conversion
 * failed.
 *
 * Since: 4.0
 */
#define GTK_INPUT_ERROR -1

/**
 * GTK_TYPE_SPIN_BUTTON:
 *
 * Gets the #GType of #GtkSpinButton.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SPIN_BUTTON (gtk_spin_button_get_type())
/**
 * gtk_spin_button_get_type:
 *
 * Returns the #GType identifier for #GtkSpinButton.
 *
 * Returns: the #GType of #GtkSpinButton
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_spin_button_get_type(void);
/**
 * GtkSpinButton:
 *
 * Numeric spin entry widget implementing #GtkEditable.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSpinButton, gtk_spin_button, GTK, SPIN_BUTTON, GtkWidget)

/**
 * gtk_spin_button_configure:
 * @spin_button: a #GtkSpinButton
 * @adjustment: (nullable): a #GtkAdjustment or %NULL to keep the current one
 * @climb_rate: the new climb rate
 * @digits: the number of decimal places
 *
 * Changes the adjustment, climb rate and number of digits of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_configure(GtkSpinButton *spin_button,
					  GtkAdjustment *adjustment, double climb_rate,
					  guint digits);
/**
 * gtk_spin_button_new:
 * @adjustment: (nullable): the #GtkAdjustment to use
 * @climb_rate: the climb rate
 * @digits: the number of decimal places
 *
 * Creates a new #GtkSpinButton.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_spin_button_new(GtkAdjustment *adjustment, double climb_rate,
					  guint digits);
/**
 * gtk_spin_button_new_with_range:
 * @min: minimum value
 * @max: maximum value
 * @step: step increment
 *
 * Creates a spin button with an adjustment covering @min..@max.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_spin_button_new_with_range(double min, double max, double step);
/**
 * gtk_spin_button_set_activates_default:
 * @spin_button: a #GtkSpinButton
 * @activates_default: whether Enter activates the default widget
 *
 * Sets whether activating the spin button activates the default widget.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gtk_spin_button_set_activates_default(GtkSpinButton *spin_button,
						      gboolean activates_default);
/**
 * gtk_spin_button_get_activates_default:
 * @spin_button: a #GtkSpinButton
 *
 * Returns whether activating the spin button activates the default widget.
 *
 * Returns: %TRUE if the default widget is activated
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gtk_spin_button_get_activates_default(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_adjustment:
 * @spin_button: a #GtkSpinButton
 * @adjustment: (nullable): a #GtkAdjustment
 *
 * Replaces the adjustment of @spin_button. A default adjustment is created
 * when @adjustment is %NULL.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_adjustment(GtkSpinButton *spin_button,
					       GtkAdjustment *adjustment);
/**
 * gtk_spin_button_get_adjustment:
 * @spin_button: a #GtkSpinButton
 *
 * Returns the adjustment of @spin_button.
 *
 * Returns: (transfer none): the #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_spin_button_get_adjustment(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_digits:
 * @spin_button: a #GtkSpinButton
 * @digits: the number of decimal places
 *
 * Sets the number of decimal places displayed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_digits(GtkSpinButton *spin_button, guint digits);
/**
 * gtk_spin_button_get_digits:
 * @spin_button: a #GtkSpinButton
 *
 * Returns the number of decimal places.
 *
 * Returns: the number of digits
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_spin_button_get_digits(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_increments:
 * @spin_button: a #GtkSpinButton
 * @step: the step increment
 * @page: the page increment
 *
 * Sets the step and page increments of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_increments(GtkSpinButton *spin_button, double step,
					       double page);
/**
 * gtk_spin_button_get_increments:
 * @spin_button: a #GtkSpinButton
 * @step: (out) (optional): return location for the step increment
 * @page: (out) (optional): return location for the page increment
 *
 * Gets the step and page increments of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_get_increments(GtkSpinButton *spin_button, double *step,
					       double *page);
/**
 * gtk_spin_button_set_range:
 * @spin_button: a #GtkSpinButton
 * @min: minimum value
 * @max: maximum value
 *
 * Sets the allowed range of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_range(GtkSpinButton *spin_button, double min, double max);
/**
 * gtk_spin_button_get_range:
 * @spin_button: a #GtkSpinButton
 * @min: (out) (optional): return location for the minimum
 * @max: (out) (optional): return location for the maximum
 *
 * Gets the allowed range of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_get_range(GtkSpinButton *spin_button, double *min,
					  double *max);
/**
 * gtk_spin_button_get_value:
 * @spin_button: a #GtkSpinButton
 *
 * Returns the current numeric value.
 *
 * Returns: the value
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_spin_button_get_value(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_get_value_as_int:
 * @spin_button: a #GtkSpinButton
 *
 * Returns the current value rounded to an integer.
 *
 * Returns: the value as an integer
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_spin_button_get_value_as_int(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_value:
 * @spin_button: a #GtkSpinButton
 * @value: the new value
 *
 * Sets the numeric value of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_value(GtkSpinButton *spin_button, double value);
/**
 * gtk_spin_button_set_update_policy:
 * @spin_button: a #GtkSpinButton
 * @policy: the #GtkSpinButtonUpdatePolicy
 *
 * Sets the update policy of @spin_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_update_policy(GtkSpinButton *spin_button,
						  GtkSpinButtonUpdatePolicy policy);
/**
 * gtk_spin_button_get_update_policy:
 * @spin_button: a #GtkSpinButton
 *
 * Returns the update policy of @spin_button.
 *
 * Returns: the #GtkSpinButtonUpdatePolicy
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSpinButtonUpdatePolicy
gtk_spin_button_get_update_policy(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_numeric:
 * @spin_button: a #GtkSpinButton
 * @numeric: whether only numeric input is allowed
 *
 * Sets whether only numeric input is accepted.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_numeric(GtkSpinButton *spin_button, gboolean numeric);
/**
 * gtk_spin_button_get_numeric:
 * @spin_button: a #GtkSpinButton
 *
 * Returns whether only numeric input is accepted.
 *
 * Returns: %TRUE if input is numeric
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_spin_button_get_numeric(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_spin:
 * @spin_button: a #GtkSpinButton
 * @direction: the #GtkSpinType direction
 * @increment: custom increment for %GTK_SPIN_USER_DEFINED
 *
 * Changes the value according to @direction.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_spin(GtkSpinButton *spin_button, GtkSpinType direction,
				     double increment);
/**
 * gtk_spin_button_set_wrap:
 * @spin_button: a #GtkSpinButton
 * @wrap: whether to wrap around at the bounds
 *
 * Sets whether spinning wraps around at the range bounds.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_wrap(GtkSpinButton *spin_button, gboolean wrap);
/**
 * gtk_spin_button_get_wrap:
 * @spin_button: a #GtkSpinButton
 *
 * Returns whether spinning wraps around.
 *
 * Returns: %TRUE if wrapping is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_spin_button_get_wrap(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_snap_to_ticks:
 * @spin_button: a #GtkSpinButton
 * @snap_to_ticks: whether to snap to the step increment
 *
 * Sets whether typed values are snapped to the nearest step.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_snap_to_ticks(GtkSpinButton *spin_button,
						  gboolean snap_to_ticks);
/**
 * gtk_spin_button_get_snap_to_ticks:
 * @spin_button: a #GtkSpinButton
 *
 * Returns whether typed values snap to ticks.
 *
 * Returns: %TRUE if snapping is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_spin_button_get_snap_to_ticks(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_set_climb_rate:
 * @spin_button: a #GtkSpinButton
 * @climb_rate: the acceleration rate
 *
 * Sets the acceleration rate for repeated spinning.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_set_climb_rate(GtkSpinButton *spin_button, double climb_rate);
/**
 * gtk_spin_button_get_climb_rate:
 * @spin_button: a #GtkSpinButton
 *
 * Returns the acceleration rate for repeated spinning.
 *
 * Returns: the climb rate
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_spin_button_get_climb_rate(GtkSpinButton *spin_button);
/**
 * gtk_spin_button_update:
 * @spin_button: a #GtkSpinButton
 *
 * Parses the text of @spin_button and commits it to the value, applying the
 * update policy and snap-to-ticks setting.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spin_button_update(GtkSpinButton *spin_button);

G_END_DECLS

#endif /* __GTK_SPIN_BUTTON_H__ */
