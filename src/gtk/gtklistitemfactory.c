/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkListItemFactory abstract base class and virtual call helpers.
 */
#include "dtk-listbase-private.h"

#include <gtk/gtklistitemfactory.h>

static void gtk_list_item_factory_class_init(GtkListItemFactoryClass *klass)
{
	(void)klass;
}

static void gtk_list_item_factory_init(GtkListItemFactory *self)
{
	(void)self;
}

G_DEFINE_ABSTRACT_TYPE(GtkListItemFactory, gtk_list_item_factory, G_TYPE_OBJECT)

void dtk_list_item_factory_setup(GtkListItemFactory *self, GObject *list_item)
{
	if (!self || !GTK_IS_LIST_ITEM_FACTORY(self))
		return;
	GtkListItemFactoryClass *klass = GTK_LIST_ITEM_FACTORY_GET_CLASS(self);
	if (klass && klass->setup)
		klass->setup(self, list_item);
}

void dtk_list_item_factory_bind(GtkListItemFactory *self, GObject *list_item)
{
	if (!self || !GTK_IS_LIST_ITEM_FACTORY(self))
		return;
	GtkListItemFactoryClass *klass = GTK_LIST_ITEM_FACTORY_GET_CLASS(self);
	if (klass && klass->bind)
		klass->bind(self, list_item);
}

void dtk_list_item_factory_unbind(GtkListItemFactory *self, GObject *list_item)
{
	if (!self || !GTK_IS_LIST_ITEM_FACTORY(self))
		return;
	GtkListItemFactoryClass *klass = GTK_LIST_ITEM_FACTORY_GET_CLASS(self);
	if (klass && klass->unbind)
		klass->unbind(self, list_item);
}

void dtk_list_item_factory_teardown(GtkListItemFactory *self, GObject *list_item)
{
	if (!self || !GTK_IS_LIST_ITEM_FACTORY(self))
		return;
	GtkListItemFactoryClass *klass = GTK_LIST_ITEM_FACTORY_GET_CLASS(self);
	if (klass && klass->teardown)
		klass->teardown(self, list_item);
}
