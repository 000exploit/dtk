/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkColumnViewSorter — sorter reflecting the primary sort column and
 * direction chosen in a GtkColumnView.
 */
#include "gtk-private.h"
#include "dtk-listbase-private.h"

#include <gtk/gtkcolumnviewsorter.h>

struct _GtkColumnViewSorter {
	GtkSorter parent_instance;
};

typedef struct {
	GtkColumnViewColumn *primary_column; /* owned ref */
	GtkSorter *primary_sorter; /* owned ref to column sorter */
	gulong sorter_handler;
	GtkSortType primary_order;
} GtkColumnViewSorterPrivate;

enum {
	PROP_CVS_0 = 0,
	PROP_CVS_PRIMARY_COLUMN,
	PROP_CVS_PRIMARY_ORDER,
	N_CVS_PROPS
};

static GParamSpec *cvs_props[N_CVS_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkColumnViewSorter, gtk_column_view_sorter,
				 GTK_TYPE_SORTER)

static GtkColumnViewSorterPrivate *cvs_priv(GtkColumnViewSorter *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   GTK_TYPE_COLUMN_VIEW_SORTER);
}

static GtkOrdering cvs_compare(GtkSorter *sorter, gpointer item1, gpointer item2)
{
	GtkColumnViewSorterPrivate *priv = cvs_priv(GTK_COLUMN_VIEW_SORTER(sorter));
	if (!priv->primary_sorter)
		return GTK_ORDERING_EQUAL;
	GtkOrdering ord = gtk_sorter_compare(priv->primary_sorter, item1, item2);
	if (priv->primary_order == GTK_SORT_DESCENDING) {
		if (ord == GTK_ORDERING_SMALLER)
			return GTK_ORDERING_LARGER;
		if (ord == GTK_ORDERING_LARGER)
			return GTK_ORDERING_SMALLER;
	}
	return ord;
}

static GtkSorterOrder cvs_get_order(GtkSorter *sorter)
{
	GtkColumnViewSorterPrivate *priv = cvs_priv(GTK_COLUMN_VIEW_SORTER(sorter));
	if (!priv->primary_sorter)
		return GTK_SORTER_ORDER_NONE;
	return gtk_sorter_get_order(priv->primary_sorter);
}

static void cvs_sorter_changed(GtkSorter *column_sorter, GtkSorterChange change, gpointer data)
{
	(void)column_sorter;
	(void)change;
	GtkColumnViewSorter *self = GTK_COLUMN_VIEW_SORTER(data);
	gtk_sorter_changed(GTK_SORTER(self), GTK_SORTER_CHANGE_DIFFERENT);
}

static void cvs_set_primary_internal(GtkColumnViewSorter *self, GtkColumnViewColumn *column,
				     GtkSortType order, gboolean notify)
{
	GtkColumnViewSorterPrivate *priv = cvs_priv(self);
	column = column ? g_object_ref(column) : NULL;
	GtkSorter *new_sorter = column ? gtk_column_view_column_get_sorter(column) : NULL;
	if (new_sorter)
		g_object_ref(new_sorter);
	if (priv->primary_column == column && priv->primary_sorter == new_sorter &&
	    priv->primary_order == order) {
		if (column)
			g_object_unref(column);
		if (new_sorter)
			g_object_unref(new_sorter);
		return;
	}
	if (priv->primary_sorter) {
		if (priv->sorter_handler)
			g_signal_handler_disconnect(priv->primary_sorter,
						    priv->sorter_handler);
		priv->sorter_handler = 0;
		g_object_unref(priv->primary_sorter);
	}
	if (priv->primary_column)
		g_object_unref(priv->primary_column);
	priv->primary_column = column;
	priv->primary_sorter = new_sorter;
	priv->primary_order = order;
	if (priv->primary_sorter) {
		priv->sorter_handler = g_signal_connect(priv->primary_sorter, "changed",
							G_CALLBACK(cvs_sorter_changed),
							self);
	}
	if (notify) {
		g_object_notify_by_pspec(G_OBJECT(self), cvs_props[PROP_CVS_PRIMARY_COLUMN]);
		g_object_notify_by_pspec(G_OBJECT(self), cvs_props[PROP_CVS_PRIMARY_ORDER]);
		gtk_sorter_changed(GTK_SORTER(self), GTK_SORTER_CHANGE_DIFFERENT);
	}
}

void dtk_column_view_sorter_set_primary(GtkColumnViewSorter *self,
					GtkColumnViewColumn *column, GtkSortType order)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_SORTER(self));
	cvs_set_primary_internal(self, column, order, TRUE);
}

void dtk_column_view_sorter_column_changed(GtkColumnViewSorter *self,
					   GtkColumnViewColumn *column)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_SORTER(self));
	GtkColumnViewSorterPrivate *priv = cvs_priv(self);
	if (!column || priv->primary_column != column)
		return;
	/* Reconnect to the column's current sorter and notify listeners. */
	cvs_set_primary_internal(self, column, priv->primary_order, TRUE);
}

static void gtk_column_view_sorter_set_property(GObject *object, guint prop_id,
						const GValue *value, GParamSpec *pspec)
{
	(void)value;
	(void)pspec;
	G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_column_view_sorter_get_property(GObject *object, guint prop_id,
						GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkColumnViewSorter *self = GTK_COLUMN_VIEW_SORTER(object);
	GtkColumnViewSorterPrivate *priv = cvs_priv(self);
	switch (prop_id) {
	case PROP_CVS_PRIMARY_COLUMN:
		g_value_set_object(value, priv->primary_column);
		break;
	case PROP_CVS_PRIMARY_ORDER:
		g_value_set_enum(value, (int)priv->primary_order);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_column_view_sorter_dispose(GObject *object)
{
	GtkColumnViewSorterPrivate *priv =
		cvs_priv(GTK_COLUMN_VIEW_SORTER(object));
	if (priv->primary_sorter) {
		if (priv->sorter_handler)
			g_signal_handler_disconnect(priv->primary_sorter,
						    priv->sorter_handler);
		priv->sorter_handler = 0;
		g_clear_object(&priv->primary_sorter);
	}
	g_clear_object(&priv->primary_column);
	G_OBJECT_CLASS(gtk_column_view_sorter_parent_class)->dispose(object);
}

static void gtk_column_view_sorter_class_init(GtkColumnViewSorterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkSorterClass *sorter_class = GTK_SORTER_CLASS(klass);
	object_class->set_property = gtk_column_view_sorter_set_property;
	object_class->get_property = gtk_column_view_sorter_get_property;
	object_class->dispose = gtk_column_view_sorter_dispose;
	sorter_class->compare = cvs_compare;
	sorter_class->get_order = cvs_get_order;

	cvs_props[PROP_CVS_PRIMARY_COLUMN] =
		g_param_spec_object("primary-sort-column", "Primary sort column",
				    "Primary sort column", GTK_TYPE_COLUMN_VIEW_COLUMN,
				    G_PARAM_READABLE);
	cvs_props[PROP_CVS_PRIMARY_ORDER] =
		g_param_spec_enum("primary-sort-order", "Primary sort order",
				  "Primary sort order", GTK_TYPE_SORT_TYPE,
				  GTK_SORT_ASCENDING, G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_CVS_PROPS, cvs_props);
}

static void gtk_column_view_sorter_init(GtkColumnViewSorter *self)
{
	GtkColumnViewSorterPrivate *priv = cvs_priv(self);
	priv->primary_column = NULL;
	priv->primary_sorter = NULL;
	priv->sorter_handler = 0;
	priv->primary_order = GTK_SORT_ASCENDING;
}

GtkColumnViewColumn *
gtk_column_view_sorter_get_primary_sort_column(GtkColumnViewSorter *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_SORTER(self), NULL);
	return cvs_priv(self)->primary_column;
}

GtkSortType gtk_column_view_sorter_get_primary_sort_order(GtkColumnViewSorter *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_SORTER(self), GTK_SORT_ASCENDING);
	return cvs_priv(self)->primary_order;
}

guint gtk_column_view_sorter_get_n_sort_columns(GtkColumnViewSorter *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_SORTER(self), 0);
	return cvs_priv(self)->primary_column ? 1 : 0;
}

GtkColumnViewColumn *
gtk_column_view_sorter_get_nth_sort_column(GtkColumnViewSorter *self, guint position,
					   GtkSortType *sort_order)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_SORTER(self), NULL);
	GtkColumnViewSorterPrivate *priv = cvs_priv(self);
	if (position != 0 || !priv->primary_column)
		return NULL;
	if (sort_order)
		*sort_order = priv->primary_order;
	return priv->primary_column;
}
