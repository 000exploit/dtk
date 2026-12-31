/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw switch row.h header. */
#ifndef __ADW_ADW_SWITCH_ROW_H__
#define __ADW_ADW_SWITCH_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-action-row.h"

/**
 * SECTION:adw-switch-row
 * @title: AdwSwitchRow
 * @short_description: A preferences row with a switch
 *
 * A preferences row with a switch
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SWITCH_ROW:
 *
 * Gets the #GType of #AdwSwitchRow.
 *
 * Since: 1.4
 */
#define ADW_TYPE_SWITCH_ROW (adw_switch_row_get_type())
/**
 * adw_switch_row_get_type:
 *
 * Returns the #GType of #AdwSwitchRow.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_switch_row_get_type(void);
/**
 * AdwSwitchRow:
 *
 * An action row with an integrated switch.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwSwitchRow, adw_switch_row, ADW, SWITCH_ROW, AdwActionRow)
/**
 * adw_switch_row_new:
 *
 * Creates a new #AdwSwitchRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_switch_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_switch_row_get_active:
 * @self: parameter
 *
 * Gets whether the switch is active.
 *
 * Returns: %TRUE if active
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_switch_row_get_active(AdwSwitchRow *self);
/**
 * adw_switch_row_set_active:
 * @self: parameter
 * @is_active: parameter
 *
 * Sets whether the switch is active.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_switch_row_set_active(AdwSwitchRow *self, gboolean is_active);

G_END_DECLS

#endif /* __ADW_ADW_SWITCH_ROW_H__ */
