/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-preferences-dialog header. */
#ifndef __ADW_ADW_PREFERENCES_DIALOG_H__
#define __ADW_ADW_PREFERENCES_DIALOG_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-dialog.h"
#include "adw-navigation-view.h"
#include "adw-preferences-page.h"
#include "adw-toast.h"

/**
 * SECTION:adw-preferences-dialog
 * @title: AdwPreferencesDialog
 * @short_description: A dialog presenting preferences pages
 *
 * A dialog presenting preferences pages
 */

G_BEGIN_DECLS
/**
 * ADW_TYPE_PREFERENCES_DIALOG:
 *
 * Gets the #GType of #AdwPreferencesDialog.
 *
 * Since: 1.5
 */
#define ADW_TYPE_PREFERENCES_DIALOG (adw_preferences_dialog_get_type())
/**
 * adw_preferences_dialog_get_type:
 *
 * Returns the #GType of #AdwPreferencesDialog.
 *
 * Returns: the #GType
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GType adw_preferences_dialog_get_type(void);
/**
 * AdwPreferencesDialog:
 *
 * A dialog showing preferences pages in a navigation view.
 *
 * Since: 1.5
 */
G_DECLARE_DERIVABLE_TYPE(AdwPreferencesDialog, adw_preferences_dialog, ADW, PREFERENCES_DIALOG, AdwDialog)

/**
 * AdwPreferencesDialogClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwPreferencesDialog.
 *
 * Since: 1.5
 */
struct _AdwPreferencesDialogClass {
	AdwDialogClass parent_class;

	gpointer padding[4];
};
/**
 * adw_preferences_dialog_new:
 *
 * Creates a new #AdwPreferencesDialog.
 *
 * Returns: (transfer none): a new floating dialog
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_preferences_dialog_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_preferences_dialog_add:
 * @self: parameter
 * @page: parameter
 *
 * Adds a preferences page.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_add(AdwPreferencesDialog *self, AdwPreferencesPage *page);
/**
 * adw_preferences_dialog_remove:
 * @self: parameter
 * @page: parameter
 *
 * Removes a preferences page.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_remove(AdwPreferencesDialog *self, AdwPreferencesPage *page);
/**
 * adw_preferences_dialog_get_visible_page:
 * @self: parameter
 *
 * Gets the visible page.
 *
 * Returns: (transfer none) (nullable): the page
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwPreferencesPage *adw_preferences_dialog_get_visible_page(AdwPreferencesDialog *self);
/**
 * adw_preferences_dialog_set_visible_page:
 * @self: parameter
 * @page: parameter
 *
 * Sets the visible page.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_set_visible_page(AdwPreferencesDialog *self, AdwPreferencesPage *page);
/**
 * adw_preferences_dialog_get_visible_page_name:
 * @self: parameter
 *
 * Gets the visible page name.
 *
 * Returns: (transfer none) (nullable): the page name
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_preferences_dialog_get_visible_page_name(AdwPreferencesDialog *self);
/**
 * adw_preferences_dialog_set_visible_page_name:
 * @self: parameter
 * @name: parameter
 *
 * Sets the visible page by name.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_set_visible_page_name(AdwPreferencesDialog *self, const char *name);
/**
 * adw_preferences_dialog_get_search_enabled:
 * @self: parameter
 *
 * Gets whether search is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_preferences_dialog_get_search_enabled(AdwPreferencesDialog *self);
/**
 * adw_preferences_dialog_set_search_enabled:
 * @self: parameter
 * @search_enabled: parameter
 *
 * Sets whether search is enabled.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_set_search_enabled(AdwPreferencesDialog *self, gboolean search_enabled);
/**
 * adw_preferences_dialog_push_subpage:
 * @self: parameter
 * @page: parameter
 *
 * Pushes a subpage.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_push_subpage(AdwPreferencesDialog *self, AdwNavigationPage *page);
/**
 * adw_preferences_dialog_pop_subpage:
 * @self: parameter
 *
 * Pops the current subpage.
 *
 * Returns: %TRUE if a page was popped
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_preferences_dialog_pop_subpage(AdwPreferencesDialog *self);
/**
 * adw_preferences_dialog_add_toast:
 * @self: parameter
 * @toast: parameter
 *
 * Adds a toast, taking ownership of @toast.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_preferences_dialog_add_toast(AdwPreferencesDialog *self, AdwToast *toast);

G_END_DECLS

#endif /* __ADW_ADW_PREFERENCES_DIALOG_H__ */
