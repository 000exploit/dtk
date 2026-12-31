/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkCustomSorter.
 */
#include "gtk-private.h"

#include <gtk/gtkcustomsorter.h>

struct _GtkCustomSorter {
	GtkSorter parent_instance;
};

typedef struct {
	GCompareDataFunc sort_func;
	gpointer user_data;
	GDestroyNotify user_destroy;
} GtkCustomSorterPrivate;

G_DEFINE_FINAL_TYPE_WITH_CODE(
	GtkCustomSorter, gtk_custom_sorter, GTK_TYPE_SORTER,
	G_ADD_PRIVATE(GtkCustomSorter))

static GtkCustomSorterPrivate *custom_priv(GtkCustomSorter *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_CUSTOM_SORTER);
}

static GtkOrdering custom_sorter_compare(GtkSorter *sorter, gpointer item1, gpointer item2)
{
	GtkCustomSorterPrivate *priv = custom_priv(GTK_CUSTOM_SORTER(sorter));
	if (!priv->sort_func)
		return GTK_ORDERING_EQUAL;
	int result = priv->sort_func(item1, item2, priv->user_data);
	return gtk_ordering_from_cmpfunc(result);
}

static GtkSorterOrder custom_sorter_get_order(GtkSorter *sorter)
{
	GtkCustomSorterPrivate *priv = custom_priv(GTK_CUSTOM_SORTER(sorter));
	return priv->sort_func ? GTK_SORTER_ORDER_PARTIAL : GTK_SORTER_ORDER_NONE;
}

static void gtk_custom_sorter_finalize(GObject *object)
{
	GtkCustomSorterPrivate *priv = custom_priv(GTK_CUSTOM_SORTER(object));
	if (priv->user_destroy) {
		priv->user_destroy(priv->user_data);
		priv->user_destroy = NULL;
	}
	priv->user_data = NULL;
	G_OBJECT_CLASS(gtk_custom_sorter_parent_class)->finalize(object);
}

static void gtk_custom_sorter_class_init(GtkCustomSorterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkSorterClass *sorter_class = GTK_SORTER_CLASS(klass);
	object_class->finalize = gtk_custom_sorter_finalize;
	sorter_class->compare = custom_sorter_compare;
	sorter_class->get_order = custom_sorter_get_order;
}

static void gtk_custom_sorter_init(GtkCustomSorter *self)
{
	(void)self;
}

GtkCustomSorter *gtk_custom_sorter_new(GCompareDataFunc sort_func, gpointer user_data,
				       GDestroyNotify user_destroy)
{
	GtkCustomSorter *self = g_object_new(GTK_TYPE_CUSTOM_SORTER, NULL);
	GtkCustomSorterPrivate *priv = custom_priv(self);
	priv->sort_func = sort_func;
	priv->user_data = user_data;
	priv->user_destroy = user_destroy;
	return self;
}

void gtk_custom_sorter_set_sort_func(GtkCustomSorter *self, GCompareDataFunc sort_func,
				     gpointer user_data, GDestroyNotify user_destroy)
{
	g_return_if_fail(GTK_IS_CUSTOM_SORTER(self));
	GtkCustomSorterPrivate *priv = custom_priv(self);
	if (priv->user_destroy)
		priv->user_destroy(priv->user_data);
	priv->sort_func = sort_func;
	priv->user_data = user_data;
	priv->user_destroy = user_destroy;
	gtk_sorter_changed(GTK_SORTER(self), GTK_SORTER_CHANGE_DIFFERENT);
}
