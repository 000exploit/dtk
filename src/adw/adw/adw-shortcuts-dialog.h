/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-shortcuts-dialog header. */
#ifndef __ADW_ADW_SHORTCUTS_DIALOG_H__
#define __ADW_ADW_SHORTCUTS_DIALOG_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-dialog.h"
#include "adw-shortcuts-section.h"

/**
 * SECTION:adw-shortcuts-dialog
 * @title: AdwShortcutsDialog
 * @short_description: A dialog listing keyboard shortcuts
 *
 * A dialog listing keyboard shortcuts
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SHORTCUTS_DIALOG:
 *
 * Gets the #GType of #AdwShortcutsDialog.
 *
 * Since: 1.8
 */
#define ADW_TYPE_SHORTCUTS_DIALOG (adw_shortcuts_dialog_get_type())
/**
 * adw_shortcuts_dialog_get_type:
 *
 * Returns the #GType of #AdwShortcutsDialog.
 *
 * Returns: the #GType
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 GType adw_shortcuts_dialog_get_type(void);
/**
 * AdwShortcutsDialog:
 *
 * A dialog showing sections of keyboard shortcuts.
 *
 * Since: 1.8
 */
G_DECLARE_FINAL_TYPE(AdwShortcutsDialog, adw_shortcuts_dialog, ADW, SHORTCUTS_DIALOG, AdwDialog)
/**
 * adw_shortcuts_dialog_new:
 *
 * Creates a new #AdwShortcutsDialog.
 *
 * Returns: (transfer none): a new floating dialog
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 AdwDialog *adw_shortcuts_dialog_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_shortcuts_dialog_add:
 * @self: parameter
 * @section: parameter
 *
 * Adds a shortcuts section, taking ownership of @section.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_dialog_add(AdwShortcutsDialog *self, AdwShortcutsSection *section);

G_END_DECLS

#endif /* __ADW_ADW_SHORTCUTS_DIALOG_H__ */
