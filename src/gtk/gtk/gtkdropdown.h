/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDropDown searchable selection widget. */
#ifndef __GTK_DROP_DOWN_H__
#define __GTK_DROP_DOWN_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkexpression.h>
#include <gtk/gtklistitemfactory.h>
#include <gtk/gtkstringfilter.h>
#include <gio/gio.h>

/**
 * SECTION:gtkdropdown
 * @title: Drop Down
 * @short_description: Choice among a list of objects
 *
 * #GtkDropDown displays a model item and opens an in-window #GtkPopover list
 * when clicked. Items are displayed from their #GtkStringObject string, from
 * a property expression, or from a "string" object property. Factories are
 * stored and notified but custom factory rendering is not implemented.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_DROP_DOWN:
 *
 * Gets the #GType of #GtkDropDown.
 *
 * Since: 4.0
 */
#define GTK_TYPE_DROP_DOWN (gtk_drop_down_get_type())
/**
 * gtk_drop_down_get_type:
 *
 * Returns the #GType identifier for #GtkDropDown.
 *
 * Returns: the #GType of #GtkDropDown
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_drop_down_get_type(void);
/**
 * GtkDropDown:
 *
 * Selection widget backed by a #GListModel.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkDropDown, gtk_drop_down, GTK, DROP_DOWN, GtkWidget)

/**
 * gtk_drop_down_new:
 * @model: (nullable) (transfer full): the #GListModel to display
 * @expression: (nullable) (transfer full): the #GtkExpression for items
 *
 * Creates a new #GtkDropDown, consuming the references to @model and
 * @expression.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_drop_down_new(GListModel *model, GtkExpression *expression);
/**
 * gtk_drop_down_new_from_strings:
 * @strings: (array zero-terminated=1): the strings to display
 *
 * Creates a #GtkDropDown containing @strings.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_drop_down_new_from_strings(const char *const *strings);
/**
 * gtk_drop_down_set_model:
 * @self: a #GtkDropDown
 * @model: (nullable) (transfer none): the #GListModel
 *
 * Sets the model of @self and resets the selection.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_drop_down_set_model(GtkDropDown *self, GListModel *model);
/**
 * gtk_drop_down_get_model:
 * @self: a #GtkDropDown
 *
 * Returns the model of @self.
 *
 * Returns: (transfer none) (nullable): the #GListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_drop_down_get_model(GtkDropDown *self);
/**
 * gtk_drop_down_set_selected:
 * @self: a #GtkDropDown
 * @position: the position, or %GTK_INVALID_LIST_POSITION
 *
 * Selects the item at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_drop_down_set_selected(GtkDropDown *self, guint position);
/**
 * gtk_drop_down_get_selected:
 * @self: a #GtkDropDown
 *
 * Returns the selected position or %GTK_INVALID_LIST_POSITION.
 *
 * Returns: the selected position
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_drop_down_get_selected(GtkDropDown *self);
/**
 * gtk_drop_down_get_selected_item:
 * @self: a #GtkDropDown
 *
 * Returns the selected item. The returned item is owned by the drop-down and
 * remains valid until the selection or model changes.
 *
 * Returns: (transfer none) (nullable): the selected item
 *
 * Since: 4.0
 */
DTK_PUBLIC gpointer gtk_drop_down_get_selected_item(GtkDropDown *self);
/**
 * gtk_drop_down_set_factory:
 * @self: a #GtkDropDown
 * @factory: (nullable) (transfer none): a #GtkListItemFactory
 *
 * Sets the factory used for the selected item display. DTK stores the factory
 * without invoking its callbacks.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_drop_down_set_factory(GtkDropDown *self, GtkListItemFactory *factory);
/**
 * gtk_drop_down_get_factory:
 * @self: a #GtkDropDown
 *
 * Returns the factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_drop_down_get_factory(GtkDropDown *self);
/**
 * gtk_drop_down_set_list_factory:
 * @self: a #GtkDropDown
 * @factory: (nullable) (transfer none): a #GtkListItemFactory
 *
 * Sets the factory used for list rows. DTK stores the factory without
 * invoking its callbacks.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_drop_down_set_list_factory(GtkDropDown *self,
					       GtkListItemFactory *factory);
/**
 * gtk_drop_down_get_list_factory:
 * @self: a #GtkDropDown
 *
 * Returns the list factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_drop_down_get_list_factory(GtkDropDown *self);
/**
 * gtk_drop_down_set_header_factory:
 * @self: a #GtkDropDown
 * @factory: (nullable) (transfer none): a #GtkListItemFactory
 *
 * Sets the header factory. DTK stores the factory without invoking it.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_drop_down_set_header_factory(GtkDropDown *self,
						 GtkListItemFactory *factory);
/**
 * gtk_drop_down_get_header_factory:
 * @self: a #GtkDropDown
 *
 * Returns the header factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkListItemFactory *gtk_drop_down_get_header_factory(GtkDropDown *self);
/**
 * gtk_drop_down_set_expression:
 * @self: a #GtkDropDown
 * @expression: (nullable) (transfer none): a #GtkExpression
 *
 * Sets the expression used to derive item display text.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_drop_down_set_expression(GtkDropDown *self, GtkExpression *expression);
/**
 * gtk_drop_down_get_expression:
 * @self: a #GtkDropDown
 *
 * Returns the expression of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_drop_down_get_expression(GtkDropDown *self);
/**
 * gtk_drop_down_set_enable_search:
 * @self: a #GtkDropDown
 * @enable_search: whether search is enabled
 *
 * Stores whether search is enabled in the drop-down popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_drop_down_set_enable_search(GtkDropDown *self, gboolean enable_search);
/**
 * gtk_drop_down_get_enable_search:
 * @self: a #GtkDropDown
 *
 * Returns whether search is enabled.
 *
 * Returns: %TRUE if search is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_drop_down_get_enable_search(GtkDropDown *self);
/**
 * gtk_drop_down_set_show_arrow:
 * @self: a #GtkDropDown
 * @show_arrow: whether to show the arrow
 *
 * Sets whether the drop-down arrow is shown.
 *
 * Since: 4.6
 */
DTK_PUBLIC void gtk_drop_down_set_show_arrow(GtkDropDown *self, gboolean show_arrow);
/**
 * gtk_drop_down_get_show_arrow:
 * @self: a #GtkDropDown
 *
 * Returns whether the drop-down arrow is shown.
 *
 * Returns: %TRUE if the arrow is shown
 *
 * Since: 4.6
 */
DTK_PUBLIC gboolean gtk_drop_down_get_show_arrow(GtkDropDown *self);
/**
 * gtk_drop_down_set_search_match_mode:
 * @self: a #GtkDropDown
 * @search_match_mode: the #GtkStringFilterMatchMode
 *
 * Sets the search matching mode (stored; popover search is not implemented).
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_drop_down_set_search_match_mode(GtkDropDown *self,
						    GtkStringFilterMatchMode search_match_mode);
/**
 * gtk_drop_down_get_search_match_mode:
 * @self: a #GtkDropDown
 *
 * Returns the search matching mode.
 *
 * Returns: the #GtkStringFilterMatchMode
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkStringFilterMatchMode
gtk_drop_down_get_search_match_mode(GtkDropDown *self);

G_END_DECLS

#endif /* __GTK_DROP_DOWN_H__ */
