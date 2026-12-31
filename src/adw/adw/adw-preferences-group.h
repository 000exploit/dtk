/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw preferences group.h header. */
#ifndef __ADW_ADW_PREFERENCES_GROUP_H__
#define __ADW_ADW_PREFERENCES_GROUP_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-preferences-group
 * @title: AdwPreferencesGroup
 * @short_description: A group of preference rows with a header
 *
 * A group of preference rows with a header
 */

G_BEGIN_DECLS
/**
 * ADW_TYPE_PREFERENCES_GROUP:
 *
 * Gets the #GType of #AdwPreferencesGroup.
 *
 * Since: 1.0
 */
#define ADW_TYPE_PREFERENCES_GROUP (adw_preferences_group_get_type())
/**
 * adw_preferences_group_get_type:
 *
 * Returns the #GType of #AdwPreferencesGroup.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_preferences_group_get_type(void);
/**
 * AdwPreferencesGroup:
 *
 * A titled group of preference rows in a boxed list.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwPreferencesGroup, adw_preferences_group, ADW, PREFERENCES_GROUP, GtkWidget)

/**
 * AdwPreferencesGroupClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwPreferencesGroup.
 *
 * Since: 1.0
 */
struct _AdwPreferencesGroupClass {
	GtkWidgetClass parent_class;

	gpointer padding[4];
};
/**
 * adw_preferences_group_new:
 *
 * Creates a new #AdwPreferencesGroup.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_preferences_group_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_preferences_group_add:
 * @self: parameter
 * @child: parameter
 *
 * Adds a row widget to the group.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_group_add(AdwPreferencesGroup *self, GtkWidget *child);
/**
 * adw_preferences_group_remove:
 * @self: parameter
 * @child: parameter
 *
 * Removes a row widget from the group.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_group_remove(AdwPreferencesGroup *self, GtkWidget *child);
/**
 * adw_preferences_group_get_row:
 * @self: parameter
 * @index: parameter
 *
 * Gets the row at @index.
 *
 * Returns: (transfer none) (nullable): the row
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 GtkWidget *adw_preferences_group_get_row(AdwPreferencesGroup *self, guint index);
/**
 * adw_preferences_group_get_title:
 * @self: parameter
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_preferences_group_get_title(AdwPreferencesGroup *self);
/**
 * adw_preferences_group_set_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_group_set_title(AdwPreferencesGroup *self, const char *title);
/**
 * adw_preferences_group_get_description:
 * @self: parameter
 *
 * Gets the description.
 *
 * Returns: (transfer none): the description
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_preferences_group_get_description(AdwPreferencesGroup *self);
/**
 * adw_preferences_group_set_description:
 * @self: parameter
 * @description: parameter
 *
 * Sets the description.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_group_set_description(AdwPreferencesGroup *self, const char *description);
/**
 * adw_preferences_group_get_header_suffix:
 * @self: parameter
 *
 * Gets the header suffix widget.
 *
 * Returns: (transfer none) (nullable): the widget
 *
 * Since: 1.1
 */
ADW_AVAILABLE_IN_1_1 GtkWidget *adw_preferences_group_get_header_suffix(AdwPreferencesGroup *self);
/**
 * adw_preferences_group_set_header_suffix:
 * @self: parameter
 * @suffix: parameter
 *
 * Sets the header suffix widget.
 *
 * Since: 1.1
 */
ADW_AVAILABLE_IN_1_1 void adw_preferences_group_set_header_suffix(AdwPreferencesGroup *self, GtkWidget *suffix);
/**
 * adw_preferences_group_get_separate_rows:
 * @self: parameter
 *
 * Gets whether rows are visually separate.
 *
 * Returns: %TRUE if separate
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 gboolean adw_preferences_group_get_separate_rows(AdwPreferencesGroup *self);
/**
 * adw_preferences_group_set_separate_rows:
 * @self: parameter
 * @separate_rows: parameter
 *
 * Sets whether rows are visually separate.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_preferences_group_set_separate_rows(AdwPreferencesGroup *self, gboolean separate_rows);
/**
 * adw_preferences_group_bind_model:
 * @self: parameter
 * @model: parameter
 * @create_row_func: parameter
 * @user_data: parameter
 * @user_data_free_func: parameter
 *
 * Binds a list model to the group.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_preferences_group_bind_model(AdwPreferencesGroup *self, GListModel *model, GtkListBoxCreateWidgetFunc create_row_func, gpointer user_data, GDestroyNotify user_data_free_func);

G_END_DECLS

#endif /* __ADW_ADW_PREFERENCES_GROUP_H__ */
