/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw spin row.h header. */
#ifndef __ADW_ADW_SPIN_ROW_H__
#define __ADW_ADW_SPIN_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-action-row.h"

/**
 * SECTION:adw-spin-row
 * @title: AdwSpinRow
 * @short_description: A preferences row with a spin button
 *
 * A preferences row with a spin button
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SPIN_ROW:
 *
 * Gets the #GType of #AdwSpinRow.
 *
 * Since: 1.4
 */
#define ADW_TYPE_SPIN_ROW (adw_spin_row_get_type())
/**
 * adw_spin_row_get_type:
 *
 * Returns the #GType of #AdwSpinRow.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_spin_row_get_type(void);
/**
 * AdwSpinRow:
 *
 * An action row with an integrated spin button implementing #GtkEditable.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwSpinRow, adw_spin_row, ADW, SPIN_ROW, AdwActionRow)
/**
 * adw_spin_row_new:
 * @adjustment: parameter
 * @climb_rate: parameter
 * @digits: parameter
 *
 * Creates a new spin row.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_spin_row_new(GtkAdjustment *adjustment, double climb_rate, guint digits) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_spin_row_new_with_range:
 * @min: parameter
 * @max: parameter
 * @step: parameter
 *
 * Creates a new spin row with a range adjustment.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_spin_row_new_with_range(double min, double max, double step) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_spin_row_configure:
 * @self: parameter
 * @adjustment: parameter
 * @climb_rate: parameter
 * @digits: parameter
 *
 * Configures the spin button.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_configure(AdwSpinRow *self, GtkAdjustment *adjustment, double climb_rate, guint digits);
/**
 * adw_spin_row_get_adjustment:
 * @self: parameter
 *
 * Gets the adjustment.
 *
 * Returns: (transfer none): the #GtkAdjustment
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkAdjustment *adw_spin_row_get_adjustment(AdwSpinRow *self);
/**
 * adw_spin_row_set_adjustment:
 * @self: parameter
 * @adjustment: parameter
 *
 * Sets the adjustment.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_adjustment(AdwSpinRow *self, GtkAdjustment *adjustment);
/**
 * adw_spin_row_get_climb_rate:
 * @self: parameter
 *
 * Gets the climb rate.
 *
 * Returns: the climb rate
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double adw_spin_row_get_climb_rate(AdwSpinRow *self);
/**
 * adw_spin_row_set_climb_rate:
 * @self: parameter
 * @climb_rate: parameter
 *
 * Sets the climb rate.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_climb_rate(AdwSpinRow *self, double climb_rate);
/**
 * adw_spin_row_get_digits:
 * @self: parameter
 *
 * Gets the number of decimal digits.
 *
 * Returns: the digit count
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 guint adw_spin_row_get_digits(AdwSpinRow *self);
/**
 * adw_spin_row_set_digits:
 * @self: parameter
 * @digits: parameter
 *
 * Sets the number of decimal digits.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_digits(AdwSpinRow *self, guint digits);
/**
 * adw_spin_row_get_numeric:
 * @self: parameter
 *
 * Gets whether numeric input is enforced.
 *
 * Returns: %TRUE if numeric
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_spin_row_get_numeric(AdwSpinRow *self);
/**
 * adw_spin_row_set_numeric:
 * @self: parameter
 * @numeric: parameter
 *
 * Sets whether numeric input is enforced.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_numeric(AdwSpinRow *self, gboolean numeric);
/**
 * adw_spin_row_get_snap_to_ticks:
 * @self: parameter
 *
 * Gets whether snapping to ticks is enabled.
 *
 * Returns: %TRUE if snapping
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_spin_row_get_snap_to_ticks(AdwSpinRow *self);
/**
 * adw_spin_row_set_snap_to_ticks:
 * @self: parameter
 * @snap_to_ticks: parameter
 *
 * Sets whether snapping to ticks is enabled.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_snap_to_ticks(AdwSpinRow *self, gboolean snap_to_ticks);
/**
 * adw_spin_row_get_update_policy:
 * @self: parameter
 *
 * Gets the update policy.
 *
 * Returns: the #GtkSpinButtonUpdatePolicy
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkSpinButtonUpdatePolicy adw_spin_row_get_update_policy(AdwSpinRow *self);
/**
 * adw_spin_row_set_update_policy:
 * @self: parameter
 * @policy: parameter
 *
 * Sets the update policy.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_update_policy(AdwSpinRow *self, GtkSpinButtonUpdatePolicy policy);
/**
 * adw_spin_row_get_value:
 * @self: parameter
 *
 * Gets the value.
 *
 * Returns: the value
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double adw_spin_row_get_value(AdwSpinRow *self);
/**
 * adw_spin_row_set_value:
 * @self: parameter
 * @value: parameter
 *
 * Sets the value.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_value(AdwSpinRow *self, double value);
/**
 * adw_spin_row_get_wrap:
 * @self: parameter
 *
 * Gets whether wrapping is enabled.
 *
 * Returns: %TRUE if wrapping
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_spin_row_get_wrap(AdwSpinRow *self);
/**
 * adw_spin_row_set_wrap:
 * @self: parameter
 * @wrap: parameter
 *
 * Sets whether wrapping is enabled.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_wrap(AdwSpinRow *self, gboolean wrap);
/**
 * adw_spin_row_update:
 * @self: parameter
 *
 * Commits pending text to the value.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_update(AdwSpinRow *self);
/**
 * adw_spin_row_set_range:
 * @self: parameter
 * @min: parameter
 * @max: parameter
 *
 * Sets the value range.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_spin_row_set_range(AdwSpinRow *self, double min, double max);

G_END_DECLS

#endif /* __ADW_ADW_SPIN_ROW_H__ */
