/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkNoSelection — selection model wrapper that never selects anything.
 */
#include "gtk-private.h"

#include <gtk/gtknoselection.h>

struct _GtkNoSelection {
	GObject parent_instance;
};

typedef struct {
	GListModel *model; /* owned */
	gulong model_handler;
} GtkNoSelectionPrivate;

enum {
	PROP_NS_0 = 0,
	PROP_NS_MODEL,
	PROP_NS_ITEM_TYPE,
	PROP_NS_N_ITEMS,
	N_NS_PROPS
};

static GParamSpec *ns_props[N_NS_PROPS];

static void no_selection_list_model_init(GListModelInterface *iface);
static void no_selection_model_iface_init(GtkSelectionModelInterface *iface);
static void no_selection_section_model_iface_init(GtkSectionModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(
	GtkNoSelection, gtk_no_selection, G_TYPE_OBJECT,
	G_ADD_PRIVATE(GtkNoSelection)
		G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, no_selection_list_model_init)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_SELECTION_MODEL,
					      no_selection_model_iface_init)
		G_IMPLEMENT_INTERFACE(GTK_TYPE_SECTION_MODEL,
				      no_selection_section_model_iface_init))

static GtkNoSelectionPrivate *ns_priv(GtkNoSelection *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_NO_SELECTION);
}

static guint ns_n_items(GtkNoSelection *self)
{
	GtkNoSelectionPrivate *priv = ns_priv(self);
	return priv->model ? g_list_model_get_n_items(priv->model) : 0;
}

static void no_selection_items_changed(GListModel *model, guint position, guint removed,
				       guint added, gpointer data)
{
	(void)model;
	GtkNoSelection *self = GTK_NO_SELECTION(data);
	GtkNoSelectionPrivate *priv = ns_priv(self);
	guint new_n = priv->model ? g_list_model_get_n_items(priv->model) : 0;
	guint old_n = new_n + removed >= added ? new_n + removed - added : 0;
	g_list_model_items_changed(G_LIST_MODEL(self), position, removed, added);
	if (old_n != new_n)
		g_object_notify_by_pspec(G_OBJECT(self), ns_props[PROP_NS_N_ITEMS]);
}

static void no_selection_sections_changed(GtkSectionModel *inner, guint position,
					  guint n_items, gpointer data)
{
	(void)inner;
	gtk_section_model_sections_changed(GTK_SECTION_MODEL(data), position, n_items);
}

static void no_selection_set_model_internal(GtkNoSelection *self, GListModel *model,
					    GParamSpec *pspec)
{
	GtkNoSelectionPrivate *priv = ns_priv(self);
	if (priv->model == model) {
		if (pspec)
			g_object_notify_by_pspec(G_OBJECT(self), pspec);
		return;
	}
	guint old_n = ns_n_items(self);
	GType old_item_type = priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	priv->model = model ? g_object_ref(model) : NULL;
	if (priv->model) {
		priv->model_handler = g_signal_connect(priv->model, "items-changed",
						       G_CALLBACK(no_selection_items_changed),
						       self);
		if (G_TYPE_CHECK_INSTANCE_TYPE(priv->model, GTK_TYPE_SECTION_MODEL))
			g_signal_connect_object(priv->model, "sections-changed",
				G_CALLBACK(no_selection_sections_changed), self, 0);
	}
	guint new_n = ns_n_items(self);
	GType new_item_type = priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
	if (old_n != 0 || new_n != 0)
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, new_n);
	if (pspec)
		g_object_notify_by_pspec(G_OBJECT(self), pspec);
	g_object_notify_by_pspec(G_OBJECT(self), ns_props[PROP_NS_N_ITEMS]);
	if (old_item_type != new_item_type)
		g_object_notify_by_pspec(G_OBJECT(self), ns_props[PROP_NS_ITEM_TYPE]);
}

/* GListModel */
static GType ns_get_item_type(GListModel *list)
{
	GtkNoSelectionPrivate *priv = ns_priv(GTK_NO_SELECTION(list));
	return priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
}

static guint ns_get_n_items(GListModel *list)
{
	return ns_n_items(GTK_NO_SELECTION(list));
}

static gpointer ns_get_item(GListModel *list, guint position)
{
	GtkNoSelectionPrivate *priv = ns_priv(GTK_NO_SELECTION(list));
	if (!priv->model)
		return NULL;
	return g_list_model_get_item(priv->model, position);
}

static void no_selection_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = ns_get_item_type;
	iface->get_n_items = ns_get_n_items;
	iface->get_item = ns_get_item;
}

/* GtkSelectionModel: nothing can ever be selected. */
static gboolean ns_is_selected(GtkSelectionModel *model, guint position)
{
	(void)model;
	(void)position;
	return FALSE;
}

static GtkBitset *ns_get_selection_in_range(GtkSelectionModel *model, guint position,
					    guint n_items)
{
	(void)model;
	(void)position;
	(void)n_items;
	return gtk_bitset_new_empty();
}

static gboolean ns_select_item(GtkSelectionModel *model, guint position, gboolean unselect_rest)
{
	(void)model;
	(void)position;
	(void)unselect_rest;
	return FALSE;
}

static gboolean ns_unselect_item(GtkSelectionModel *model, guint position)
{
	(void)model;
	(void)position;
	return FALSE;
}

static gboolean ns_select_range(GtkSelectionModel *model, guint position, guint n_items,
				gboolean unselect_rest)
{
	(void)model;
	(void)position;
	(void)n_items;
	(void)unselect_rest;
	return FALSE;
}

static gboolean ns_unselect_range(GtkSelectionModel *model, guint position, guint n_items)
{
	(void)model;
	(void)position;
	(void)n_items;
	return FALSE;
}

static gboolean ns_select_all(GtkSelectionModel *model)
{
	(void)model;
	return FALSE;
}

static gboolean ns_unselect_all(GtkSelectionModel *model)
{
	(void)model;
	return FALSE;
}

static gboolean ns_set_selection(GtkSelectionModel *model, GtkBitset *selected, GtkBitset *mask)
{
	(void)model;
	(void)selected;
	(void)mask;
	return FALSE;
}

static void no_selection_model_iface_init(GtkSelectionModelInterface *iface)
{
	iface->is_selected = ns_is_selected;
	iface->get_selection_in_range = ns_get_selection_in_range;
	iface->select_item = ns_select_item;
	iface->unselect_item = ns_unselect_item;
	iface->select_range = ns_select_range;
	iface->unselect_range = ns_unselect_range;
	iface->select_all = ns_select_all;
	iface->unselect_all = ns_unselect_all;
	iface->set_selection = ns_set_selection;
}

static void ns_get_section(GtkSectionModel *model, guint position, guint *out_start,
			   guint *out_end)
{
	GtkNoSelectionPrivate *priv = ns_priv(GTK_NO_SELECTION(model));
	guint n = ns_n_items(GTK_NO_SELECTION(model));
	if (priv->model &&
	    G_TYPE_CHECK_INSTANCE_TYPE(priv->model, GTK_TYPE_SECTION_MODEL)) {
		gtk_section_model_get_section(GTK_SECTION_MODEL(priv->model), position,
					      out_start, out_end);
		return;
	}
	if (position >= n) {
		*out_start = n;
		*out_end = G_MAXUINT;
	} else {
		*out_start = 0;
		*out_end = n;
	}
}

static void no_selection_section_model_iface_init(GtkSectionModelInterface *iface)
{
	iface->get_section = ns_get_section;
}

/* GObject plumbing */
static void gtk_no_selection_dispose(GObject *object)
{
	GtkNoSelection *self = GTK_NO_SELECTION(object);
	GtkNoSelectionPrivate *priv = ns_priv(self);
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_clear_object(&priv->model);
	}
	G_OBJECT_CLASS(gtk_no_selection_parent_class)->dispose(object);
}

static void gtk_no_selection_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	GtkNoSelection *self = GTK_NO_SELECTION(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_NS_MODEL:
		g_value_set_object(value, ns_priv(self)->model);
		break;
	case PROP_NS_ITEM_TYPE:
		g_value_set_gtype(value, g_list_model_get_item_type(G_LIST_MODEL(self)));
		break;
	case PROP_NS_N_ITEMS:
		g_value_set_uint(value, ns_n_items(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_no_selection_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkNoSelection *self = GTK_NO_SELECTION(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_NS_MODEL:
		gtk_no_selection_set_model(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_no_selection_class_init(GtkNoSelectionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = gtk_no_selection_dispose;
	object_class->get_property = gtk_no_selection_get_property;
	object_class->set_property = gtk_no_selection_set_property;

	ns_props[PROP_NS_MODEL] =
		g_param_spec_object("model", "Model", "The model to wrap", G_TYPE_LIST_MODEL,
				    G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
					    G_PARAM_STATIC_STRINGS);
	ns_props[PROP_NS_ITEM_TYPE] =
		g_param_spec_gtype("item-type", "Item type", "The type of items", G_TYPE_OBJECT,
				   G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	ns_props[PROP_NS_N_ITEMS] =
		g_param_spec_uint("n-items", "N items", "The number of items", 0, G_MAXUINT, 0,
				  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	g_object_class_install_properties(object_class, N_NS_PROPS, ns_props);
}

static void gtk_no_selection_init(GtkNoSelection *self)
{
	(void)self;
}

GtkNoSelection *gtk_no_selection_new(GListModel *model)
{
	GtkNoSelection *self = g_object_new(GTK_TYPE_NO_SELECTION, NULL);
	no_selection_set_model_internal(self, model, NULL);
	if (model)
		g_object_unref(model);
	return self;
}

GListModel *gtk_no_selection_get_model(GtkNoSelection *self)
{
	g_return_val_if_fail(GTK_IS_NO_SELECTION(self), NULL);
	return ns_priv(self)->model;
}

void gtk_no_selection_set_model(GtkNoSelection *self, GListModel *model)
{
	g_return_if_fail(GTK_IS_NO_SELECTION(self));
	no_selection_set_model_internal(self, model, ns_props[PROP_NS_MODEL]);
}
