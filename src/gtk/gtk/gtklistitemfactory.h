/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkListItemFactory base class. */
#ifndef __GTK_LIST_ITEM_FACTORY_H__
#define __GTK_LIST_ITEM_FACTORY_H__

#include <glib-object.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtklistitemfactory
 * @title: List Item Factory
 * @short_description: Factory creating and binding list item widgets
 *
 * #GtkListItemFactory is the abstract base class for factories used by
 * #GtkListView and #GtkColumnView. Subclasses implement the setup, bind,
 * unbind and teardown virtual functions; #GtkSignalListItemFactory is the
 * signal-based implementation.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_LIST_ITEM_FACTORY:
 *
 * Gets the #GType of #GtkListItemFactory.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LIST_ITEM_FACTORY (gtk_list_item_factory_get_type())
/**
 * gtk_list_item_factory_get_type:
 *
 * Returns the #GType identifier for #GtkListItemFactory.
 *
 * Returns: the #GType of #GtkListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_list_item_factory_get_type(void);

/**
 * GtkListItemFactory:
 *
 * Abstract base class for list item factories.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkListItemFactory, gtk_list_item_factory, GTK, LIST_ITEM_FACTORY,
			 GObject)

/**
 * GtkListItemFactoryClass:
 * @parent_class: parent class
 * @setup: creates the list item widget
 * @bind: binds a list item to its model item
 * @unbind: unbinds a list item
 * @teardown: destroys the list item widget
 *
 * The virtual function table for #GtkListItemFactory.
 *
 * Since: 4.0
 */
struct _GtkListItemFactoryClass {
	GObjectClass parent_class;

	void (*setup)(GtkListItemFactory *self, GObject *item);
	void (*bind)(GtkListItemFactory *self, GObject *item);
	void (*unbind)(GtkListItemFactory *self, GObject *item);
	void (*teardown)(GtkListItemFactory *self, GObject *item);
};

G_END_DECLS

#endif /* __GTK_LIST_ITEM_FACTORY_H__ */
