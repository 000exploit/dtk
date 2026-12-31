/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwPreferencesRow base row widget. */
#ifndef __ADW_PREFERENCES_ROW_H__
#define __ADW_PREFERENCES_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-preferences-row
 * @title: AdwPreferencesRow
 * @short_description: Base row widget for preferences
 *
 * Base row widget for preferences.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_PREFERENCES_ROW:
 *
 * Gets the #GType of #AdwPreferencesRow.
 *
 * Since: 1.0
 */
#define ADW_TYPE_PREFERENCES_ROW (adw_preferences_row_get_type())
/**
 * adw_preferences_row_get_type:
 *
 * Returns the #GType of #AdwPreferencesRow.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_preferences_row_get_type(void);
/**
 * AdwPreferencesRow:
 *
 * Base class for preference rows. Part 1 provides the title, underline,
 * selectable and markup properties; rich row layouts arrive in part 2.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwPreferencesRow, adw_preferences_row, ADW, PREFERENCES_ROW,
			 GtkListBoxRow)

/**
 * AdwPreferencesRowClass:
 * @parent_class: the parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwPreferencesRow.
 *
 * Since: 1.0
 */
struct _AdwPreferencesRowClass {
	GtkListBoxRowClass parent_class;

	gpointer padding[4];
};

/**
 * adw_preferences_row_new:
 *
 * Creates a new #AdwPreferencesRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_preferences_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_preferences_row_get_title:
 * @self: an #AdwPreferencesRow
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_preferences_row_get_title(AdwPreferencesRow *self);
/**
 * adw_preferences_row_set_title:
 * @self: an #AdwPreferencesRow
 * @title: (nullable): the title
 *
 * Sets the title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_row_set_title(AdwPreferencesRow *self,
							 const char *title);
/**
 * adw_preferences_row_get_use_underline:
 * @self: an #AdwPreferencesRow
 *
 * Gets whether the title uses underlines for mnemonics.
 *
 * Returns: %TRUE if underlines are used
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_preferences_row_get_use_underline(AdwPreferencesRow *self);
/**
 * adw_preferences_row_set_use_underline:
 * @self: an #AdwPreferencesRow
 * @use_underline: whether to use underlines
 *
 * Sets whether the title uses underlines for mnemonics.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_row_set_use_underline(AdwPreferencesRow *self,
								 gboolean use_underline);
/**
 * adw_preferences_row_get_title_selectable:
 * @self: an #AdwPreferencesRow
 *
 * Gets whether the title is selectable.
 *
 * Returns: %TRUE if selectable
 *
 * Since: 1.1
 */
ADW_AVAILABLE_IN_1_1 gboolean
adw_preferences_row_get_title_selectable(AdwPreferencesRow *self);
/**
 * adw_preferences_row_set_title_selectable:
 * @self: an #AdwPreferencesRow
 * @title_selectable: whether the title is selectable
 *
 * Sets whether the title is selectable (stored only in part 1).
 *
 * Since: 1.1
 */
ADW_AVAILABLE_IN_1_1 void adw_preferences_row_set_title_selectable(AdwPreferencesRow *self,
								     gboolean title_selectable);
/**
 * adw_preferences_row_get_use_markup:
 * @self: an #AdwPreferencesRow
 *
 * Gets whether the title is interpreted as markup.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_preferences_row_get_use_markup(AdwPreferencesRow *self);
/**
 * adw_preferences_row_set_use_markup:
 * @self: an #AdwPreferencesRow
 * @use_markup: whether to use markup
 *
 * Sets whether the title is interpreted as markup (stored only in part 1).
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_preferences_row_set_use_markup(AdwPreferencesRow *self,
							      gboolean use_markup);

G_END_DECLS

#endif /* __ADW_PREFERENCES_ROW_H__ */
