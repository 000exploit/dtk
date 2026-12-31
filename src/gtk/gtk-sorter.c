/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSorter abstract base class.
 */
#include "gtk-private.h"

#include <gtk/gtksorter.h>

static guint sorter_changed_signal;

static GtkOrdering gtk_sorter_default_compare(GtkSorter *self, gpointer item1, gpointer item2)
{
	(void)self;
	(void)item1;
	(void)item2;
	return GTK_ORDERING_EQUAL;
}

static GtkSorterOrder gtk_sorter_default_get_order(GtkSorter *self)
{
	(void)self;
	return GTK_SORTER_ORDER_PARTIAL;
}

static void gtk_sorter_class_init(GtkSorterClass *klass)
{
	klass->compare = gtk_sorter_default_compare;
	klass->get_order = gtk_sorter_default_get_order;
	sorter_changed_signal =
		g_signal_new("changed", GTK_TYPE_SORTER, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 1, GTK_TYPE_SORTER_CHANGE);
}

static void gtk_sorter_init(GtkSorter *self)
{
	(void)self;
}

G_DEFINE_ABSTRACT_TYPE(GtkSorter, gtk_sorter, G_TYPE_OBJECT)

GtkOrdering gtk_sorter_compare(GtkSorter *self, gpointer item1, gpointer item2)
{
	g_return_val_if_fail(GTK_IS_SORTER(self), GTK_ORDERING_EQUAL);
	GtkSorterClass *klass = GTK_SORTER_GET_CLASS(self);
	if (!klass || !klass->compare)
		return GTK_ORDERING_EQUAL;
	return klass->compare(self, item1, item2);
}

GtkSorterOrder gtk_sorter_get_order(GtkSorter *self)
{
	g_return_val_if_fail(GTK_IS_SORTER(self), GTK_SORTER_ORDER_NONE);
	GtkSorterClass *klass = GTK_SORTER_GET_CLASS(self);
	if (!klass || !klass->get_order)
		return GTK_SORTER_ORDER_PARTIAL;
	return klass->get_order(self);
}

void gtk_sorter_changed(GtkSorter *self, GtkSorterChange change)
{
	g_return_if_fail(GTK_IS_SORTER(self));
	if (sorter_changed_signal == 0)
		gtk_sorter_get_type();
	if (sorter_changed_signal == 0)
		return;
	g_signal_emit(self, sorter_changed_signal, 0, change);
}
