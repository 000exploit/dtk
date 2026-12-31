/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwButtonRow widget. */
#ifndef __ADW_BUTTON_ROW_H__
#define __ADW_BUTTON_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include "adw-preferences-row.h"

/**
 * SECTION:adw-button-row
 * @title: AdwButtonRow
 * @short_description: Row behaving as a button
 *
 * Row behaving as a button.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_BUTTON_ROW:
 *
 * Gets the #GType of #AdwButtonRow.
 *
 * Since: 1.6
 */
#define ADW_TYPE_BUTTON_ROW (adw_button_row_get_type())
/**
 * adw_button_row_get_type:
 *
 * Returns the #GType of #AdwButtonRow.
 *
 * Returns: the #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_button_row_get_type(void);
/**
 * AdwButtonRow:
 *
 * A row that looks like a button with a title, optional start/end icons
 * and an `activated` signal. CSS class `button-row` is added.
 *
 * Since: 1.6
 */
G_DECLARE_FINAL_TYPE(AdwButtonRow, adw_button_row, ADW, BUTTON_ROW, AdwPreferencesRow)

/**
 * adw_button_row_new:
 *
 * Creates a new #AdwButtonRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkWidget *adw_button_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_button_row_get_start_icon_name:
 * @self: an #AdwButtonRow
 *
 * Gets the start icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 const char *adw_button_row_get_start_icon_name(AdwButtonRow *self);
/**
 * adw_button_row_set_start_icon_name:
 * @self: an #AdwButtonRow
 * @icon_name: (nullable): the icon name
 *
 * Sets the start icon name.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_button_row_set_start_icon_name(AdwButtonRow *self,
							      const char *icon_name);
/**
 * adw_button_row_get_end_icon_name:
 * @self: an #AdwButtonRow
 *
 * Gets the end icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 const char *adw_button_row_get_end_icon_name(AdwButtonRow *self);
/**
 * adw_button_row_set_end_icon_name:
 * @self: an #AdwButtonRow
 * @icon_name: (nullable): the icon name
 *
 * Sets the end icon name.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_button_row_set_end_icon_name(AdwButtonRow *self,
							    const char *icon_name);

G_END_DECLS

#endif /* __ADW_BUTTON_ROW_H__ */
