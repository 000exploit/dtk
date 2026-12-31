/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkFlattenListModel — flattens a GListModel of GListModel instances.
 */
#include "gtk-private.h"

#include <gtk/gtkflattenlistmodel.h>

struct _GtkFlattenListModel {
	GObject parent_instance;
};

typedef struct {
	GListModel *model; /* owned outer model */
	gulong model_handler;
	GPtrArray *models; /* owned nested GListModel refs */
	GArray *model_handlers; /* gulong parallel to models */
	GArray *items; /* owned flat items (ref for GObject items) */
	GArray *item_models; /* guint index into models for each flat item */
	gboolean updating;
} GtkFlattenListModelPrivate;

enum {
	PROP_FLATTEN_0 = 0,
	PROP_FLATTEN_MODEL,
	PROP_FLATTEN_ITEM_TYPE,
	PROP_FLATTEN_N_ITEMS,
	N_FLATTEN_PROPS
};

static GParamSpec *flatten_props[N_FLATTEN_PROPS];

static void flatten_list_model_iface_init(GListModelInterface *iface);
static void flatten_nested_sections_changed(GtkSectionModel *model, guint position,
					    guint n_items, gpointer data);
static void flatten_section_model_iface_init(GtkSectionModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(
	GtkFlattenListModel, gtk_flatten_list_model, G_TYPE_OBJECT,
	G_ADD_PRIVATE(GtkFlattenListModel)
		G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, flatten_list_model_iface_init)
		G_IMPLEMENT_INTERFACE(GTK_TYPE_SECTION_MODEL,
				      flatten_section_model_iface_init))

static GtkFlattenListModelPrivate *flatten_priv(GtkFlattenListModel *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_FLATTEN_LIST_MODEL);
}

static gpointer flatten_item_ref(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		return g_object_ref(item);
	return item;
}

static void flatten_item_unref(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		g_object_unref(item);
}

static guint flatten_items_len(GtkFlattenListModel *self)
{
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	return priv->items ? priv->items->len : 0;
}

static void flatten_models_clear(GtkFlattenListModelPrivate *priv)
{
	if (priv->models) {
		for (guint i = 0; i < priv->models->len; i++) {
			GListModel *model = g_ptr_array_index(priv->models, i);
			gulong handler = g_array_index(priv->model_handlers, gulong, i);
			if (model && handler)
				g_signal_handler_disconnect(model, handler);
			if (model)
				g_object_unref(model);
		}
		g_ptr_array_set_size(priv->models, 0);
	}
	if (priv->model_handlers)
		g_array_set_size(priv->model_handlers, 0);
}

static void flatten_rebuild_flat(GtkFlattenListModel *self, gboolean emit)
{
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	guint old_n = flatten_items_len(self);
	GArray *new_items = g_array_new(FALSE, FALSE, sizeof(gpointer));
	GArray *new_models = g_array_new(FALSE, FALSE, sizeof(guint));

	if (priv->models) {
		for (guint m = 0; m < priv->models->len; m++) {
			GListModel *model = g_ptr_array_index(priv->models, m);
			guint n = model ? g_list_model_get_n_items(model) : 0;
			for (guint i = 0; i < n; i++) {
				gpointer item = g_list_model_get_item(model, i);
				gpointer stored = flatten_item_ref(item);
				if (item && G_IS_OBJECT(item))
					g_object_unref(item);
				g_array_append_val(new_items, stored);
				g_array_append_val(new_models, m);
			}
		}
	}

	if (priv->items) {
		for (guint i = 0; i < priv->items->len; i++)
			flatten_item_unref(g_array_index(priv->items, gpointer, i));
		g_array_unref(priv->items);
	}
	if (priv->item_models)
		g_array_unref(priv->item_models);
	priv->items = new_items;
	priv->item_models = new_models;

	guint new_n = new_items->len;
	if (old_n != new_n && !priv->updating)
		g_object_notify_by_pspec(G_OBJECT(self), flatten_props[PROP_FLATTEN_N_ITEMS]);
	if (emit && (old_n > 0 || new_n > 0)) {
		priv->updating = TRUE;
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, new_n);
		priv->updating = FALSE;
	}
}

static void flatten_nested_changed(GListModel *model, guint position, guint removed,
				   guint added, gpointer data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(data);
	if (flatten_priv(self)->updating)
		return;
	flatten_rebuild_flat(self, TRUE);
}

static void flatten_rebuild_models(GtkFlattenListModel *self, gboolean emit)
{
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	GType old_item_type = g_list_model_get_item_type(G_LIST_MODEL(self));

	flatten_models_clear(priv);

	if (priv->model) {
		guint n = g_list_model_get_n_items(priv->model);
		for (guint i = 0; i < n; i++) {
			gpointer item = g_list_model_get_item(priv->model, i);
			GListModel *nested = NULL;
			if (item && G_IS_LIST_MODEL(item))
				nested = G_LIST_MODEL(item); /* transfer full from get_item */
			else if (item && G_IS_OBJECT(item))
				g_object_unref(item);
			if (!nested)
				continue;
			g_ptr_array_add(priv->models, nested);
			gulong handler = g_signal_connect(nested, "items-changed",
							  G_CALLBACK(flatten_nested_changed),
							  self);
			g_array_append_val(priv->model_handlers, handler);
			if (G_TYPE_CHECK_INSTANCE_TYPE(nested, GTK_TYPE_SECTION_MODEL))
				g_signal_connect_object(nested, "sections-changed",
					G_CALLBACK(flatten_nested_sections_changed), self, 0);
		}
	}

	flatten_rebuild_flat(self, emit);

	GType new_item_type = g_list_model_get_item_type(G_LIST_MODEL(self));
	if (old_item_type != new_item_type)
		g_object_notify_by_pspec(G_OBJECT(self), flatten_props[PROP_FLATTEN_ITEM_TYPE]);
}

static void flatten_nested_sections_changed(GtkSectionModel *model, guint position,
					    guint n_items, gpointer data)
{
	(void)model;
	(void)position;
	(void)n_items;
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(data);
	if (flatten_priv(self)->updating)
		return;
	gtk_section_model_sections_changed(GTK_SECTION_MODEL(self), 0,
					   flatten_items_len(self));
}

static void flatten_model_changed(GListModel *model, guint position, guint removed,
				  guint added, gpointer data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(data);
	if (flatten_priv(self)->updating)
		return;
	flatten_rebuild_models(self, TRUE);
}

/* GListModel interface */
static GType flatten_list_model_get_item_type(GListModel *model)
{
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(model);
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	if (priv->models) {
		for (guint i = 0; i < priv->models->len; i++) {
			GListModel *nested = g_ptr_array_index(priv->models, i);
			if (nested)
				return g_list_model_get_item_type(nested);
		}
	}
	return G_TYPE_OBJECT;
}

static guint flatten_list_model_get_n_items(GListModel *model)
{
	return flatten_items_len(GTK_FLATTEN_LIST_MODEL(model));
}

static gpointer flatten_list_model_get_item(GListModel *model, guint position)
{
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(model);
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	gpointer item;
	if (!priv->items || position >= priv->items->len)
		return NULL;
	item = g_array_index(priv->items, gpointer, position);
	return flatten_item_ref(item);
}

static void flatten_list_model_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = flatten_list_model_get_item_type;
	iface->get_n_items = flatten_list_model_get_n_items;
	iface->get_item = flatten_list_model_get_item;
}

static void flatten_list_model_get_section(GtkSectionModel *model, guint position,
					   guint *out_start, guint *out_end)
{
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(model);
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	guint n = flatten_items_len(self);
	if (position >= n) {
		*out_start = n;
		*out_end = G_MAXUINT;
		return;
	}
	guint start = 0;
	if (priv->models) {
		for (guint m = 0; m < priv->models->len; m++) {
			GListModel *nested = g_ptr_array_index(priv->models, m);
			guint len = nested ? g_list_model_get_n_items(nested) : 0;
			if (position < start + len) {
				*out_start = start;
				*out_end = start + len;
				return;
			}
			start += len;
		}
	}
	*out_start = 0;
	*out_end = n;
}

static void flatten_section_model_iface_init(GtkSectionModelInterface *iface)
{
	iface->get_section = flatten_list_model_get_section;
}

static void gtk_flatten_list_model_dispose(GObject *object)
{
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(object);
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_clear_object(&priv->model);
	}
	flatten_models_clear(priv);
	if (!priv->updating) {
		priv->updating = TRUE;
		flatten_rebuild_flat(self, FALSE);
		priv->updating = FALSE;
	}
	G_OBJECT_CLASS(gtk_flatten_list_model_parent_class)->dispose(object);
}

static void gtk_flatten_list_model_finalize(GObject *object)
{
	GtkFlattenListModelPrivate *priv = flatten_priv(GTK_FLATTEN_LIST_MODEL(object));
	if (priv->items) {
		for (guint i = 0; i < priv->items->len; i++)
			flatten_item_unref(g_array_index(priv->items, gpointer, i));
		g_array_unref(priv->items);
		priv->items = NULL;
	}
	if (priv->item_models) {
		g_array_unref(priv->item_models);
		priv->item_models = NULL;
	}
	if (priv->models) {
		g_ptr_array_unref(priv->models);
		priv->models = NULL;
	}
	if (priv->model_handlers) {
		g_array_unref(priv->model_handlers);
		priv->model_handlers = NULL;
	}
	G_OBJECT_CLASS(gtk_flatten_list_model_parent_class)->finalize(object);
}

static void gtk_flatten_list_model_get_property(GObject *object, guint prop_id, GValue *value,
						GParamSpec *pspec)
{
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_FLATTEN_MODEL:
		g_value_set_object(value, flatten_priv(self)->model);
		break;
	case PROP_FLATTEN_ITEM_TYPE:
		g_value_set_gtype(value, g_list_model_get_item_type(G_LIST_MODEL(self)));
		break;
	case PROP_FLATTEN_N_ITEMS:
		g_value_set_uint(value, flatten_items_len(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_flatten_list_model_set_property(GObject *object, guint prop_id,
						const GValue *value, GParamSpec *pspec)
{
	GtkFlattenListModel *self = GTK_FLATTEN_LIST_MODEL(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_FLATTEN_MODEL:
		gtk_flatten_list_model_set_model(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_flatten_list_model_class_init(GtkFlattenListModelClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);

	object_class->dispose = gtk_flatten_list_model_dispose;
	object_class->finalize = gtk_flatten_list_model_finalize;
	object_class->get_property = gtk_flatten_list_model_get_property;
	object_class->set_property = gtk_flatten_list_model_set_property;

	flatten_props[PROP_FLATTEN_MODEL] =
		g_param_spec_object("model", "Model", "The model of models to flatten",
				    G_TYPE_LIST_MODEL,
				    G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
					    G_PARAM_STATIC_STRINGS);
	flatten_props[PROP_FLATTEN_ITEM_TYPE] =
		g_param_spec_gtype("item-type", "Item type", "The type of items in the model",
				   G_TYPE_OBJECT, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	flatten_props[PROP_FLATTEN_N_ITEMS] =
		g_param_spec_uint("n-items", "N items", "The number of items", 0, G_MAXUINT, 0,
				  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	g_object_class_install_properties(object_class, N_FLATTEN_PROPS, flatten_props);
}

static void gtk_flatten_list_model_init(GtkFlattenListModel *self)
{
	GtkFlattenListModelPrivate *priv = flatten_priv(self);
	priv->model = NULL;
	priv->model_handler = 0;
	priv->models = g_ptr_array_new();
	priv->model_handlers = g_array_new(FALSE, FALSE, sizeof(gulong));
	priv->items = g_array_new(FALSE, FALSE, sizeof(gpointer));
	priv->item_models = g_array_new(FALSE, FALSE, sizeof(guint));
	priv->updating = FALSE;
}

GtkFlattenListModel *gtk_flatten_list_model_new(GListModel *model)
{
	GtkFlattenListModel *self = g_object_new(GTK_TYPE_FLATTEN_LIST_MODEL, NULL);
	if (model) {
		gtk_flatten_list_model_set_model(self, model);
		g_object_unref(model);
	}
	return self;
}

void gtk_flatten_list_model_set_model(GtkFlattenListModel *self, GListModel *model)
{
	GtkFlattenListModelPrivate *priv;
	g_return_if_fail(GTK_IS_FLATTEN_LIST_MODEL(self));
	priv = flatten_priv(self);
	if (priv->model == model)
		return;
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_clear_object(&priv->model);
	}
	if (model) {
		priv->model = g_object_ref(model);
		priv->model_handler = g_signal_connect(model, "items-changed",
						       G_CALLBACK(flatten_model_changed), self);
	}
	flatten_rebuild_models(self, TRUE);
	g_object_notify_by_pspec(G_OBJECT(self), flatten_props[PROP_FLATTEN_MODEL]);
}

GListModel *gtk_flatten_list_model_get_model(GtkFlattenListModel *self)
{
	g_return_val_if_fail(GTK_IS_FLATTEN_LIST_MODEL(self), NULL);
	return flatten_priv(self)->model;
}

GListModel *gtk_flatten_list_model_get_model_for_item(GtkFlattenListModel *self, guint position)
{
	GtkFlattenListModelPrivate *priv;
	guint model_index;
	g_return_val_if_fail(GTK_IS_FLATTEN_LIST_MODEL(self), NULL);
	priv = flatten_priv(self);
	if (!priv->item_models || position >= priv->item_models->len)
		return NULL;
	model_index = g_array_index(priv->item_models, guint, position);
	if (!priv->models || model_index >= priv->models->len)
		return NULL;
	return g_ptr_array_index(priv->models, model_index);
}
