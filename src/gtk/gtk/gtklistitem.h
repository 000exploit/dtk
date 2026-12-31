/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkListItem. */
#ifndef __GTK_LIST_ITEM_H__
#define __GTK_LIST_ITEM_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtklistitem
 * @title: List Item
 * @short_description: Item representation passed to list item factories
 *
 * #GtkListItem objects are managed by list widgets and their factories.
 * They hold the model item, its position, selection state and the widget
 * created by the factory for the item.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_LIST_ITEM:
 *
 * Gets the #GType of #GtkListItem.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LIST_ITEM (gtk_list_item_get_type())
/**
 * gtk_list_item_get_type:
 *
 * Returns the #GType identifier for #GtkListItem.
 *
 * Returns: the #GType of #GtkListItem
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_list_item_get_type(void);
/**
 * GtkListItem:
 *
 * Item representation used by list item factories.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkListItem, gtk_list_item, GTK, LIST_ITEM, GObject)

/**
 * gtk_list_item_get_item:
 * @self: a #GtkListItem
 *
 * Returns the model item of @self.
 *
 * Returns: (transfer none) (nullable) (type GObject): the item
 *
 * Since: 4.0
 */
DTK_PUBLIC gpointer gtk_list_item_get_item(GtkListItem *self);
/**
 * gtk_list_item_get_position:
 * @self: a #GtkListItem
 *
 * Returns the position of @self in its model.
 *
 * Returns: the position, or %GTK_INVALID_LIST_POSITION
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_list_item_get_position(GtkListItem *self);
/**
 * gtk_list_item_get_selected:
 * @self: a #GtkListItem
 *
 * Returns whether the item is selected.
 *
 * Returns: %TRUE if selected
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_item_get_selected(GtkListItem *self);
/**
 * gtk_list_item_get_selectable:
 * @self: a #GtkListItem
 *
 * Returns whether the item is selectable.
 *
 * Returns: %TRUE if selectable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_item_get_selectable(GtkListItem *self);
/**
 * gtk_list_item_set_selectable:
 * @self: a #GtkListItem
 * @selectable: whether the item is selectable
 *
 * Sets whether the item is selectable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_item_set_selectable(GtkListItem *self, gboolean selectable);
/**
 * gtk_list_item_get_activatable:
 * @self: a #GtkListItem
 *
 * Returns whether the item is activatable.
 *
 * Returns: %TRUE if activatable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_item_get_activatable(GtkListItem *self);
/**
 * gtk_list_item_set_activatable:
 * @self: a #GtkListItem
 * @activatable: whether the item is activatable
 *
 * Sets whether the item is activatable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_item_set_activatable(GtkListItem *self, gboolean activatable);
/**
 * gtk_list_item_get_focusable:
 * @self: a #GtkListItem
 *
 * Returns whether the item is focusable.
 *
 * Returns: %TRUE if focusable
 *
 * Since: 4.12
 */
DTK_PUBLIC gboolean gtk_list_item_get_focusable(GtkListItem *self);
/**
 * gtk_list_item_set_focusable:
 * @self: a #GtkListItem
 * @focusable: whether the item is focusable
 *
 * Sets whether the item is focusable.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_item_set_focusable(GtkListItem *self, gboolean focusable);
/**
 * gtk_list_item_set_child:
 * @self: a #GtkListItem
 * @child: (nullable): the child widget
 *
 * Sets the child widget displayed for @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_item_set_child(GtkListItem *self, GtkWidget *child);
/**
 * gtk_list_item_get_child:
 * @self: a #GtkListItem
 *
 * Returns the child widget of @self.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_list_item_get_child(GtkListItem *self);
/**
 * gtk_list_item_set_accessible_description:
 * @self: a #GtkListItem
 * @description: (nullable): the accessible description
 *
 * Sets the accessible description of @self.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_item_set_accessible_description(GtkListItem *self,
							 const char *description);
/**
 * gtk_list_item_get_accessible_description:
 * @self: a #GtkListItem
 *
 * Returns the accessible description of @self.
 *
 * Returns: (transfer none) (nullable): the accessible description
 *
 * Since: 4.12
 */
DTK_PUBLIC const char *gtk_list_item_get_accessible_description(GtkListItem *self);
/**
 * gtk_list_item_set_accessible_label:
 * @self: a #GtkListItem
 * @label: (nullable): the accessible label
 *
 * Sets the accessible label of @self.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_item_set_accessible_label(GtkListItem *self, const char *label);
/**
 * gtk_list_item_get_accessible_label:
 * @self: a #GtkListItem
 *
 * Returns the accessible label of @self.
 *
 * Returns: (transfer none) (nullable): the accessible label
 *
 * Since: 4.12
 */
DTK_PUBLIC const char *gtk_list_item_get_accessible_label(GtkListItem *self);

G_END_DECLS

#endif /* __GTK_LIST_ITEM_H__ */
