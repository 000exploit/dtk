/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw action row.h header. */
#ifndef __ADW_ADW_ACTION_ROW_H__
#define __ADW_ADW_ACTION_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-preferences-row.h"

/**
 * SECTION:adw-action-row
 * @title: AdwActionRow
 * @short_description: A row with a title, subtitle, prefixes and suffixes
 *
 * A row with a title, subtitle, prefixes and suffixes
 */

G_BEGIN_DECLS
/**
 * ADW_TYPE_ACTION_ROW:
 *
 * Gets the #GType of #AdwActionRow.
 *
 * Since: 1.0
 */
#define ADW_TYPE_ACTION_ROW (adw_action_row_get_type())
/**
 * adw_action_row_get_type:
 *
 * Returns the #GType of #AdwActionRow.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_action_row_get_type(void);
/**
 * AdwActionRow:
 *
 * A preferences row with title, subtitle and prefix/suffix widgets.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwActionRow, adw_action_row, ADW, ACTION_ROW, AdwPreferencesRow)

/**
 * AdwActionRowClass:
 * @parent_class: parent class
 * @activate: default activation handler
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwActionRow.
 *
 * Since: 1.0
 */
struct _AdwActionRowClass {
	AdwPreferencesRowClass parent_class;

	void (*activate)(AdwActionRow *self);

	gpointer padding[4];
};
/**
 * adw_action_row_new:
 *
 * Creates a new #AdwActionRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_action_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_action_row_add_prefix:
 * @self: parameter
 * @widget: parameter
 *
 * Adds a widget at the start of the row.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_add_prefix(AdwActionRow *self, GtkWidget *widget);
/**
 * adw_action_row_add_suffix:
 * @self: parameter
 * @widget: parameter
 *
 * Adds a widget at the end of the row.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_add_suffix(AdwActionRow *self, GtkWidget *widget);
/**
 * adw_action_row_remove:
 * @self: parameter
 * @widget: parameter
 *
 * Removes a prefix or suffix widget from the row.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_remove(AdwActionRow *self, GtkWidget *widget);
/**
 * adw_action_row_get_subtitle:
 * @self: parameter
 *
 * Gets the subtitle.
 *
 * Returns: (transfer none): the subtitle
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_action_row_get_subtitle(AdwActionRow *self);
/**
 * adw_action_row_set_subtitle:
 * @self: parameter
 * @subtitle: parameter
 *
 * Sets the subtitle.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_set_subtitle(AdwActionRow *self, const char *subtitle);
/**
 * adw_action_row_get_icon_name:
 * @self: parameter
 *
 * Gets the deprecated prefix icon name.
 *
 * Returns: (transfer none): the icon name
 *
 * Since: 1.0
 */
ADW_DEPRECATED_IN_1_3_FOR(adw_action_row_add_prefix) const char *adw_action_row_get_icon_name(AdwActionRow *self);
/**
 * adw_action_row_set_icon_name:
 * @self: parameter
 * @icon_name: parameter
 *
 * Sets the deprecated prefix icon name.
 *
 * Since: 1.0
 */
ADW_DEPRECATED_IN_1_3_FOR(adw_action_row_add_prefix) void adw_action_row_set_icon_name(AdwActionRow *self, const char *icon_name);
/**
 * adw_action_row_get_activatable_widget:
 * @self: parameter
 *
 * Gets the widget activated when the row is activated.
 *
 * Returns: (transfer none) (nullable): the widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_action_row_get_activatable_widget(AdwActionRow *self);
/**
 * adw_action_row_set_activatable_widget:
 * @self: parameter
 * @widget: parameter
 *
 * Sets the widget activated when the row is activated.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_set_activatable_widget(AdwActionRow *self, GtkWidget *widget);
/**
 * adw_action_row_get_title_lines:
 * @self: parameter
 *
 * Gets the number of title lines.
 *
 * Returns: the line count
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int adw_action_row_get_title_lines(AdwActionRow *self);
/**
 * adw_action_row_set_title_lines:
 * @self: parameter
 * @title_lines: parameter
 *
 * Sets the number of title lines.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_set_title_lines(AdwActionRow *self, int title_lines);
/**
 * adw_action_row_get_subtitle_lines:
 * @self: parameter
 *
 * Gets the number of subtitle lines.
 *
 * Returns: the line count
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int adw_action_row_get_subtitle_lines(AdwActionRow *self);
/**
 * adw_action_row_set_subtitle_lines:
 * @self: parameter
 * @subtitle_lines: parameter
 *
 * Sets the number of subtitle lines.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_set_subtitle_lines(AdwActionRow *self, int subtitle_lines);
/**
 * adw_action_row_get_subtitle_selectable:
 * @self: parameter
 *
 * Gets whether the subtitle is selectable.
 *
 * Returns: %TRUE if selectable
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 gboolean adw_action_row_get_subtitle_selectable(AdwActionRow *self);
/**
 * adw_action_row_set_subtitle_selectable:
 * @self: parameter
 * @subtitle_selectable: parameter
 *
 * Sets whether the subtitle is selectable.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_action_row_set_subtitle_selectable(AdwActionRow *self, gboolean subtitle_selectable);
/**
 * adw_action_row_activate:
 * @self: parameter
 *
 * Activates the row.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_action_row_activate(AdwActionRow *self);

G_END_DECLS

#endif /* __ADW_ADW_ACTION_ROW_H__ */
