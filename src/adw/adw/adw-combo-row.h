/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw combo row.h header. */
#ifndef __ADW_ADW_COMBO_ROW_H__
#define __ADW_ADW_COMBO_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-action-row.h"

/**
 * SECTION:adw-combo-row
 * @title: AdwComboRow
 * @short_description: A preferences row with a drop-down selection
 *
 * A preferences row with a drop-down selection
 */

G_BEGIN_DECLS
/**
 * ADW_TYPE_COMBO_ROW:
 *
 * Gets the #GType of #AdwComboRow.
 *
 * Since: 1.0
 */
#define ADW_TYPE_COMBO_ROW (adw_combo_row_get_type())
/**
 * adw_combo_row_get_type:
 *
 * Returns the #GType of #AdwComboRow.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_combo_row_get_type(void);
/**
 * AdwComboRow:
 *
 * An action row with a model-backed drop-down.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwComboRow, adw_combo_row, ADW, COMBO_ROW, AdwActionRow)

/**
 * AdwComboRowClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwComboRow.
 *
 * Since: 1.0
 */
struct _AdwComboRowClass {
	AdwActionRowClass parent_class;

	gpointer padding[4];
};
/**
 * adw_combo_row_new:
 *
 * Creates a new #AdwComboRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_combo_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_combo_row_get_model:
 * @self: parameter
 *
 * Gets the model.
 *
 * Returns: (transfer none) (nullable): the model
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GListModel *adw_combo_row_get_model(AdwComboRow *self);
/**
 * adw_combo_row_set_model:
 * @self: parameter
 * @model: parameter
 *
 * Sets the model.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_combo_row_set_model(AdwComboRow *self, GListModel *model);
/**
 * adw_combo_row_get_selected:
 * @self: parameter
 *
 * Gets the selected position.
 *
 * Returns: the selected position
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_combo_row_get_selected(AdwComboRow *self);
/**
 * adw_combo_row_set_selected:
 * @self: parameter
 * @position: parameter
 *
 * Sets the selected position.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_combo_row_set_selected(AdwComboRow *self, guint position);
/**
 * adw_combo_row_get_selected_item:
 * @self: parameter
 *
 * Gets the selected item.
 *
 * Returns: (transfer none) (nullable): the selected item
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gpointer adw_combo_row_get_selected_item(AdwComboRow *self);
/**
 * adw_combo_row_get_factory:
 * @self: parameter
 *
 * Gets the factory.
 *
 * Returns: (transfer none) (nullable): the factory
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkListItemFactory *adw_combo_row_get_factory(AdwComboRow *self);
/**
 * adw_combo_row_set_factory:
 * @self: parameter
 * @factory: parameter
 *
 * Sets the factory.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_combo_row_set_factory(AdwComboRow *self, GtkListItemFactory *factory);
/**
 * adw_combo_row_get_header_factory:
 * @self: parameter
 *
 * Gets the header factory.
 *
 * Returns: (transfer none) (nullable): the factory
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkListItemFactory *adw_combo_row_get_header_factory(AdwComboRow *self);
/**
 * adw_combo_row_set_header_factory:
 * @self: parameter
 * @factory: parameter
 *
 * Sets the header factory.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_combo_row_set_header_factory(AdwComboRow *self, GtkListItemFactory *factory);
/**
 * adw_combo_row_get_list_factory:
 * @self: parameter
 *
 * Gets the list factory.
 *
 * Returns: (transfer none) (nullable): the factory
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkListItemFactory *adw_combo_row_get_list_factory(AdwComboRow *self);
/**
 * adw_combo_row_set_list_factory:
 * @self: parameter
 * @factory: parameter
 *
 * Sets the list factory.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_combo_row_set_list_factory(AdwComboRow *self, GtkListItemFactory *factory);
/**
 * adw_combo_row_get_expression:
 * @self: parameter
 *
 * Gets the expression.
 *
 * Returns: (transfer none) (nullable): the expression
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkExpression *adw_combo_row_get_expression(AdwComboRow *self);
/**
 * adw_combo_row_set_expression:
 * @self: parameter
 * @expression: parameter
 *
 * Sets the expression.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_combo_row_set_expression(AdwComboRow *self, GtkExpression *expression);
/**
 * adw_combo_row_get_use_subtitle:
 * @self: parameter
 *
 * Gets whether subtitles are used.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_combo_row_get_use_subtitle(AdwComboRow *self);
/**
 * adw_combo_row_set_use_subtitle:
 * @self: parameter
 * @use_subtitle: parameter
 *
 * Sets whether subtitles are used.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_combo_row_set_use_subtitle(AdwComboRow *self, gboolean use_subtitle);
/**
 * adw_combo_row_get_enable_search:
 * @self: parameter
 *
 * Gets whether search is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_combo_row_get_enable_search(AdwComboRow *self);
/**
 * adw_combo_row_set_enable_search:
 * @self: parameter
 * @enable_search: parameter
 *
 * Sets whether search is enabled.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_combo_row_set_enable_search(AdwComboRow *self, gboolean enable_search);
/**
 * adw_combo_row_set_search_match_mode:
 * @self: parameter
 * @search_match_mode: parameter
 *
 * Sets the search match mode.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_combo_row_set_search_match_mode(AdwComboRow *self, GtkStringFilterMatchMode search_match_mode);
/**
 * adw_combo_row_get_search_match_mode:
 * @self: parameter
 *
 * Gets the search match mode.
 *
 * Returns: the #GtkStringFilterMatchMode
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkStringFilterMatchMode adw_combo_row_get_search_match_mode(AdwComboRow *self);

G_END_DECLS

#endif /* __ADW_ADW_COMBO_ROW_H__ */
