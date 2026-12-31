/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw password entry row.h header. */
#ifndef __ADW_ADW_PASSWORD_ENTRY_ROW_H__
#define __ADW_ADW_PASSWORD_ENTRY_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-entry-row.h"

/**
 * SECTION:adw-password-entry-row
 * @title: AdwPasswordEntryRow
 * @short_description: A preferences row for password entry
 *
 * A preferences row for password entry
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_PASSWORD_ENTRY_ROW:
 *
 * Gets the #GType of #AdwPasswordEntryRow.
 *
 * Since: 1.2
 */
#define ADW_TYPE_PASSWORD_ENTRY_ROW (adw_password_entry_row_get_type())
/**
 * adw_password_entry_row_get_type:
 *
 * Returns the #GType of #AdwPasswordEntryRow.
 *
 * Returns: the #GType
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GType adw_password_entry_row_get_type(void);
/**
 * AdwPasswordEntryRow:
 *
 * An entry row that hides its text and offers a visibility toggle.
 *
 * Since: 1.2
 */
G_DECLARE_FINAL_TYPE(AdwPasswordEntryRow, adw_password_entry_row, ADW, PASSWORD_ENTRY_ROW, AdwEntryRow)
/**
 * adw_password_entry_row_new:
 *
 * Creates a new #AdwPasswordEntryRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget *adw_password_entry_row_new(void) G_GNUC_WARN_UNUSED_RESULT;

G_END_DECLS

#endif /* __ADW_ADW_PASSWORD_ENTRY_ROW_H__ */
