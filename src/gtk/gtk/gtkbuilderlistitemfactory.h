/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBuilderListItemFactory — templates for list item widgets. */
#ifndef __GTK_BUILDER_LIST_ITEM_FACTORY_H__
#define __GTK_BUILDER_LIST_ITEM_FACTORY_H__

#include <gtk/gtklistitemfactory.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_BUILDER_LIST_ITEM_FACTORY:
 *
 * Gets the #GType of #GtkBuilderListItemFactory.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_builder_list_item_factory_get_type(void);

#define GTK_TYPE_BUILDER_LIST_ITEM_FACTORY (gtk_builder_list_item_factory_get_type())

/**
 * GtkBuilderListItemFactory:
 *
 * Creates widgets by instantiating #GtkBuilder UI templates.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkBuilderListItemFactory, gtk_builder_list_item_factory, GTK,
		     BUILDER_LIST_ITEM_FACTORY, GtkListItemFactory)

/**
 * gtk_builder_list_item_factory_new_from_bytes:
 * @scope: (nullable) (transfer none): a #GtkBuilderScope
 * @bytes: the UI definition bytes
 *
 * Creates a factory instantiating templates from @bytes.
 *
 * Returns: (transfer full): a new factory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_builder_list_item_factory_new_from_bytes(
	GtkBuilderScope *scope, GBytes *bytes);

/**
 * gtk_builder_list_item_factory_new_from_resource:
 * @scope: (nullable) (transfer none): a #GtkBuilderScope
 * @resource_path: resource path of the UI definition
 *
 * Creates a factory instantiating templates from a resource.
 *
 * Returns: (transfer full): a new factory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_builder_list_item_factory_new_from_resource(
	GtkBuilderScope *scope, const char *resource_path);

/**
 * gtk_builder_list_item_factory_get_bytes:
 * @self: a #GtkBuilderListItemFactory
 *
 * Gets the template data.
 *
 * Returns: (transfer none): the #GBytes
 *
 * Since: 4.0
 */
DTK_PUBLIC GBytes *gtk_builder_list_item_factory_get_bytes(
	GtkBuilderListItemFactory *self);

/**
 * gtk_builder_list_item_factory_get_resource:
 * @self: a #GtkBuilderListItemFactory
 *
 * Gets the resource path, if any.
 *
 * Returns: (transfer none) (nullable): the resource path
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_builder_list_item_factory_get_resource(
	GtkBuilderListItemFactory *self);

/**
 * gtk_builder_list_item_factory_get_scope:
 * @self: a #GtkBuilderListItemFactory
 *
 * Gets the builder scope.
 *
 * Returns: (transfer none) (nullable): the scope
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBuilderScope *gtk_builder_list_item_factory_get_scope(
	GtkBuilderListItemFactory *self);

G_END_DECLS

#endif /* __GTK_BUILDER_LIST_ITEM_FACTORY_H__ */
