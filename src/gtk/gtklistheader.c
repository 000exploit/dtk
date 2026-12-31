/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkListHeader — section header binding object. */
#include "dtk-listbase-private.h"

#include <gtk/gtklistheader.h>

struct _GtkListHeader {
	GObject parent_instance;
};

typedef struct {
	gpointer item;
	gboolean item_is_object;
	guint start;
	guint end;
	GtkWidget *child;
	GtkWidget *parent_widget;
	gboolean own_child;
} GtkListHeaderPrivate;

enum {
	PROP_LH_0 = 0,
	PROP_LH_ITEM,
	PROP_LH_START,
	PROP_LH_END,
	PROP_LH_N_ITEMS,
	PROP_LH_CHILD,
	N_LH_PROPS
};

static GParamSpec *lh_props[N_LH_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkListHeader, gtk_list_header, G_TYPE_OBJECT)

static GtkListHeaderPrivate *lh_priv(GtkListHeader *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LIST_HEADER);
}

static void lh_set_property(GObject *object, guint prop_id, const GValue *value,
			    GParamSpec *pspec)
{
	(void)pspec;
	GtkListHeader *self = GTK_LIST_HEADER(object);
	if (prop_id == PROP_LH_CHILD)
		gtk_list_header_set_child(self, g_value_get_object(value));
}

static void lh_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkListHeader *self = GTK_LIST_HEADER(object);
	GtkListHeaderPrivate *priv = lh_priv(self);
	switch (prop_id) {
	case PROP_LH_ITEM:
		g_value_set_object(value, priv->item_is_object ? priv->item : NULL);
		break;
	case PROP_LH_START:
		g_value_set_uint(value, priv->start);
		break;
	case PROP_LH_END:
		g_value_set_uint(value, priv->end);
		break;
	case PROP_LH_N_ITEMS:
		g_value_set_uint(value, priv->end >= priv->start ?
				 priv->end - priv->start : 0);
		break;
	case PROP_LH_CHILD:
		g_value_set_object(value, priv->child);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void lh_dispose(GObject *object)
{
	GtkListHeader *self = GTK_LIST_HEADER(object);
	GtkListHeaderPrivate *priv = lh_priv(self);
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		if (priv->parent_widget && gtk_widget_get_parent(child) == priv->parent_widget)
			gtk_widget_unparent(child);
		else if (priv->own_child)
			g_object_unref(child);
		priv->own_child = FALSE;
	}
	if (priv->item && priv->item_is_object)
		g_object_unref(priv->item);
	priv->item = NULL;
	priv->item_is_object = FALSE;
	G_OBJECT_CLASS(gtk_list_header_parent_class)->dispose(object);
}

static void gtk_list_header_class_init(GtkListHeaderClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = lh_set_property;
	object_class->get_property = lh_get_property;
	object_class->dispose = lh_dispose;
	lh_props[PROP_LH_ITEM] = g_param_spec_object("item", "Item", "Model item",
						     G_TYPE_OBJECT, G_PARAM_READABLE);
	lh_props[PROP_LH_START] = g_param_spec_uint("start", "Start", "Section start", 0,
						    G_MAXUINT, 0, G_PARAM_READABLE);
	lh_props[PROP_LH_END] = g_param_spec_uint("end", "End", "Section end", 0,
						  G_MAXUINT, 0, G_PARAM_READABLE);
	lh_props[PROP_LH_N_ITEMS] = g_param_spec_uint("n-items", "N items", "Section size", 0,
						      G_MAXUINT, 0, G_PARAM_READABLE);
	lh_props[PROP_LH_CHILD] = g_param_spec_object("child", "Child", "Header child",
						      GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_LH_PROPS, lh_props);
}

static void gtk_list_header_init(GtkListHeader *self)
{
	GtkListHeaderPrivate *priv = lh_priv(self);
	priv->item = NULL;
	priv->item_is_object = FALSE;
	priv->start = GTK_INVALID_LIST_POSITION;
	priv->end = GTK_INVALID_LIST_POSITION;
	priv->child = NULL;
	priv->parent_widget = NULL;
	priv->own_child = FALSE;
}

GtkListHeader *dtk_list_header_new_internal(void)
{
	return g_object_new(GTK_TYPE_LIST_HEADER, NULL);
}

void dtk_list_header_set_parent_widget(GtkListHeader *self, GtkWidget *parent_widget)
{
	g_return_if_fail(GTK_IS_LIST_HEADER(self));
	lh_priv(self)->parent_widget = parent_widget;
}

void dtk_list_header_update_internal(GtkListHeader *self, gpointer item, guint start,
				     guint end)
{
	g_return_if_fail(GTK_IS_LIST_HEADER(self));
	GtkListHeaderPrivate *priv = lh_priv(self);
	GObject *obj = item && G_IS_OBJECT(item) ? G_OBJECT(item) : NULL;
	gboolean same_item = (priv->item_is_object ? priv->item : NULL) == obj;
	gboolean same_range = priv->start == start && priv->end == end;
	if (priv->item && priv->item_is_object)
		g_object_unref(priv->item);
	priv->item = obj ? g_object_ref(obj) : NULL;
	priv->item_is_object = obj != NULL;
	priv->start = start;
	priv->end = end;
	if (!same_item)
		g_object_notify_by_pspec(G_OBJECT(self), lh_props[PROP_LH_ITEM]);
	if (!same_range) {
		g_object_notify_by_pspec(G_OBJECT(self), lh_props[PROP_LH_START]);
		g_object_notify_by_pspec(G_OBJECT(self), lh_props[PROP_LH_END]);
		g_object_notify_by_pspec(G_OBJECT(self), lh_props[PROP_LH_N_ITEMS]);
	}
}

gpointer gtk_list_header_get_item(GtkListHeader *self)
{
	g_return_val_if_fail(GTK_IS_LIST_HEADER(self), NULL);
	GtkListHeaderPrivate *priv = lh_priv(self);
	return priv->item_is_object ? priv->item : NULL;
}

guint gtk_list_header_get_start(GtkListHeader *self)
{
	g_return_val_if_fail(GTK_IS_LIST_HEADER(self), GTK_INVALID_LIST_POSITION);
	return lh_priv(self)->start;
}

guint gtk_list_header_get_end(GtkListHeader *self)
{
	g_return_val_if_fail(GTK_IS_LIST_HEADER(self), GTK_INVALID_LIST_POSITION);
	return lh_priv(self)->end;
}

guint gtk_list_header_get_n_items(GtkListHeader *self)
{
	g_return_val_if_fail(GTK_IS_LIST_HEADER(self), 0);
	GtkListHeaderPrivate *priv = lh_priv(self);
	return priv->end >= priv->start ? priv->end - priv->start : 0;
}

GtkWidget *gtk_list_header_get_child(GtkListHeader *self)
{
	g_return_val_if_fail(GTK_IS_LIST_HEADER(self), NULL);
	return lh_priv(self)->child;
}

void gtk_list_header_set_child(GtkListHeader *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_LIST_HEADER(self));
	GtkListHeaderPrivate *priv = lh_priv(self);
	if (child && !GTK_IS_WIDGET(child)) {
		g_warning("gtk_list_header_set_child: child is not a widget");
		return;
	}
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (priv->parent_widget && gtk_widget_get_parent(old) == priv->parent_widget)
			gtk_widget_unparent(old);
		else if (priv->own_child)
			g_object_unref(old);
		priv->own_child = FALSE;
	}
	if (child) {
		if (priv->parent_widget) {
			if (gtk_widget_get_parent(child)) {
				g_warning("gtk_list_header_set_child: child already has a parent");
				return;
			}
			gtk_widget_set_parent(child, priv->parent_widget);
			priv->child = child;
			priv->own_child = FALSE;
		} else {
			priv->child = g_object_ref_sink(child);
			priv->own_child = TRUE;
		}
	}
	g_object_notify_by_pspec(G_OBJECT(self), lh_props[PROP_LH_CHILD]);
	gtk_widget_queue_resize(priv->parent_widget ? priv->parent_widget : priv->child);
}
