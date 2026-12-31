/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw expander row.h header. */
#ifndef __ADW_ADW_EXPANDER_ROW_H__
#define __ADW_ADW_EXPANDER_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-preferences-row.h"

/**
 * SECTION:adw-expander-row
 * @title: AdwExpanderRow
 * @short_description: A preferences row that expands to show child rows
 *
 * A preferences row that expands to show child rows
 */

G_BEGIN_DECLS
/**
 * ADW_TYPE_EXPANDER_ROW:
 *
 * Gets the #GType of #AdwExpanderRow.
 *
 * Since: 1.0
 */
#define ADW_TYPE_EXPANDER_ROW (adw_expander_row_get_type())
/**
 * adw_expander_row_get_type:
 *
 * Returns the #GType of #AdwExpanderRow.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_expander_row_get_type(void);
/**
 * AdwExpanderRow:
 *
 * A preferences row with expandable child rows.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwExpanderRow, adw_expander_row, ADW, EXPANDER_ROW, AdwPreferencesRow)

/**
 * AdwExpanderRowClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwExpanderRow.
 *
 * Since: 1.0
 */
struct _AdwExpanderRowClass {
	AdwPreferencesRowClass parent_class;

	gpointer padding[4];
};
/**
 * adw_expander_row_new:
 *
 * Creates a new #AdwExpanderRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_expander_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_expander_row_add_action:
 * @self: parameter
 * @widget: parameter
 *
 * Deprecated alias for adding a suffix widget.
 *
 * Since: 1.0
 */
ADW_DEPRECATED_IN_1_4_FOR(adw_expander_row_add_suffix) void adw_expander_row_add_action(AdwExpanderRow *self, GtkWidget *widget);
/**
 * adw_expander_row_add_prefix:
 * @self: parameter
 * @widget: parameter
 *
 * Adds a prefix widget.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_add_prefix(AdwExpanderRow *self, GtkWidget *widget);
/**
 * adw_expander_row_add_suffix:
 * @self: parameter
 * @widget: parameter
 *
 * Adds a suffix widget.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_expander_row_add_suffix(AdwExpanderRow *self, GtkWidget *widget);
/**
 * adw_expander_row_add_row:
 * @self: parameter
 * @child: parameter
 *
 * Adds a child row shown when expanded.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_add_row(AdwExpanderRow *self, GtkWidget *child);
/**
 * adw_expander_row_remove:
 * @self: parameter
 * @child: parameter
 *
 * Removes a prefix, suffix or child row.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_remove(AdwExpanderRow *self, GtkWidget *child);
/**
 * adw_expander_row_get_subtitle:
 * @self: parameter
 *
 * Gets the subtitle.
 *
 * Returns: (transfer none): the subtitle
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_expander_row_get_subtitle(AdwExpanderRow *self);
/**
 * adw_expander_row_set_subtitle:
 * @self: parameter
 * @subtitle: parameter
 *
 * Sets the subtitle.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_set_subtitle(AdwExpanderRow *self, const char *subtitle);
/**
 * adw_expander_row_get_icon_name:
 * @self: parameter
 *
 * Gets the deprecated prefix icon name.
 *
 * Returns: (transfer none): the icon name
 *
 * Since: 1.0
 */
ADW_DEPRECATED_IN_1_3_FOR(adw_expander_row_add_prefix) const char *adw_expander_row_get_icon_name(AdwExpanderRow *self);
/**
 * adw_expander_row_set_icon_name:
 * @self: parameter
 * @icon_name: parameter
 *
 * Sets the deprecated prefix icon name.
 *
 * Since: 1.0
 */
ADW_DEPRECATED_IN_1_3_FOR(adw_expander_row_add_prefix) void adw_expander_row_set_icon_name(AdwExpanderRow *self, const char *icon_name);
/**
 * adw_expander_row_get_expanded:
 * @self: parameter
 *
 * Gets whether the row is expanded.
 *
 * Returns: %TRUE if expanded
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_expander_row_get_expanded(AdwExpanderRow *self);
/**
 * adw_expander_row_set_expanded:
 * @self: parameter
 * @expanded: parameter
 *
 * Sets whether the row is expanded.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_set_expanded(AdwExpanderRow *self, gboolean expanded);
/**
 * adw_expander_row_get_enable_expansion:
 * @self: parameter
 *
 * Gets whether expansion is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_expander_row_get_enable_expansion(AdwExpanderRow *self);
/**
 * adw_expander_row_set_enable_expansion:
 * @self: parameter
 * @enable_expansion: parameter
 *
 * Sets whether expansion is enabled.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_set_enable_expansion(AdwExpanderRow *self, gboolean enable_expansion);
/**
 * adw_expander_row_get_show_enable_switch:
 * @self: parameter
 *
 * Gets whether the enable switch is shown.
 *
 * Returns: %TRUE if shown
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_expander_row_get_show_enable_switch(AdwExpanderRow *self);
/**
 * adw_expander_row_set_show_enable_switch:
 * @self: parameter
 * @show_enable_switch: parameter
 *
 * Sets whether the enable switch is shown.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_expander_row_set_show_enable_switch(AdwExpanderRow *self, gboolean show_enable_switch);
/**
 * adw_expander_row_get_title_lines:
 * @self: parameter
 *
 * Gets the number of title lines.
 *
 * Returns: the line count
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 int adw_expander_row_get_title_lines(AdwExpanderRow *self);
/**
 * adw_expander_row_set_title_lines:
 * @self: parameter
 * @title_lines: parameter
 *
 * Sets the number of title lines.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_expander_row_set_title_lines(AdwExpanderRow *self, int title_lines);
/**
 * adw_expander_row_get_subtitle_lines:
 * @self: parameter
 *
 * Gets the number of subtitle lines.
 *
 * Returns: the line count
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 int adw_expander_row_get_subtitle_lines(AdwExpanderRow *self);
/**
 * adw_expander_row_set_subtitle_lines:
 * @self: parameter
 * @subtitle_lines: parameter
 *
 * Sets the number of subtitle lines.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_expander_row_set_subtitle_lines(AdwExpanderRow *self, int subtitle_lines);

G_END_DECLS

#endif /* __ADW_ADW_EXPANDER_ROW_H__ */
