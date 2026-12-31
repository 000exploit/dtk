/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSignalListItemFactory. */
#ifndef __GTK_SIGNAL_LIST_ITEM_FACTORY_H__
#define __GTK_SIGNAL_LIST_ITEM_FACTORY_H__

#include <gtk/gtklistitemfactory.h>

/**
 * SECTION:gtksignallistitemfactory
 * @title: Signal List Item Factory
 * @short_description: List item factory emitting signals for lifecycle
 *
 * #GtkSignalListItemFactory is a #GtkListItemFactory that emits the
 * ::setup, ::bind, ::unbind and ::teardown signals with the
 * #GtkListItem being processed.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY:
 *
 * Gets the #GType of #GtkSignalListItemFactory.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY (gtk_signal_list_item_factory_get_type())
/**
 * gtk_signal_list_item_factory_get_type:
 *
 * Returns the #GType identifier for #GtkSignalListItemFactory.
 *
 * Returns: the #GType of #GtkSignalListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_signal_list_item_factory_get_type(void);
/**
 * GtkSignalListItemFactory:
 *
 * List item factory emitting lifecycle signals.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSignalListItemFactory, gtk_signal_list_item_factory, GTK,
		     SIGNAL_LIST_ITEM_FACTORY, GtkListItemFactory)

/**
 * gtk_signal_list_item_factory_new:
 *
 * Creates a new #GtkSignalListItemFactory.
 *
 * Returns: (transfer full): a new #GtkSignalListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_signal_list_item_factory_new(void);

G_END_DECLS

#endif /* __GTK_SIGNAL_LIST_ITEM_FACTORY_H__ */
