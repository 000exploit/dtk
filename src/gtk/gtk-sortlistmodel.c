/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSortListModel — stable sorted view of a GListModel using a
 * GtkSorter. Handles model changes and sorter changes with minimal
 * items-changed ranges.
 */
#include "gtk-private.h"

#include <gtk/gtksortlistmodel.h>

#include <string.h>

struct _GtkSortListModel {
	GObject parent_instance;
};

typedef struct {
	GListModel *model; /* owned */
	gulong model_handler;
	GtkSorter *sorter; /* owned */
	gulong sorter_handler;
	GtkSorter *section_sorter; /* owned */
	GArray *items; /* gpointer items, each owns a ref for GObject items */
	gboolean incremental;
	gboolean updating;
} GtkSortListModelPrivate;

enum {
	PROP_SORT_0 = 0,
	PROP_SORT_MODEL,
	PROP_SORT_SORTER,
	PROP_SORT_SECTION_SORTER,
	PROP_SORT_INCREMENTAL,
	PROP_SORT_PENDING,
	PROP_SORT_ITEM_TYPE,
	PROP_SORT_N_ITEMS,
	N_SORT_PROPS
};

static GParamSpec *sort_props[N_SORT_PROPS];

static void sort_list_model_iface_init(GListModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(
	GtkSortListModel, gtk_sort_list_model, G_TYPE_OBJECT,
	G_ADD_PRIVATE(GtkSortListModel)
		G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, sort_list_model_iface_init))

static GtkSortListModelPrivate *sort_priv(GtkSortListModel *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SORT_LIST_MODEL);
}

static gpointer item_ref(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		return g_object_ref(item);
	return item;
}

static void item_unref(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		g_object_unref(item);
}

/* Stable merge sort of an array of item pointers. */
static void stable_sort_items(GtkSorter *sorter, gpointer *items, guint n)
{
	if (!sorter || n < 2)
		return;
	gpointer *tmp = g_new(gpointer, n);
	gpointer *src = items;
	gpointer *dst = tmp;
	for (guint width = 1; width < n; width *= 2) {
		for (guint i = 0; i < n; i += 2 * width) {
			guint left = i;
			guint mid = i + width < n ? i + width : n;
			guint right = i + 2 * width < n ? i + 2 * width : n;
			guint a = left, b = mid, k = left;
			while (a < mid && b < right) {
				GtkOrdering ord = gtk_sorter_compare(sorter, src[a], src[b]);
				if (ord <= GTK_ORDERING_EQUAL)
					dst[k++] = src[a++];
				else
					dst[k++] = src[b++];
			}
			while (a < mid)
				dst[k++] = src[a++];
			while (b < right)
				dst[k++] = src[b++];
		}
		gpointer *swap = src;
		src = dst;
		dst = swap;
	}
	if (src != items)
		memcpy(items, src, sizeof(gpointer) * n);
	g_free(tmp);
}

static void sort_diff_and_replace(GtkSortListModel *self, GArray *new_items, gboolean emit)
{
	GtkSortListModelPrivate *priv = sort_priv(self);
	GArray *old_items = priv->items;
	guint old_n = old_items ? old_items->len : 0;
	guint new_n = new_items ? new_items->len : 0;
	guint prefix = 0;
	while (prefix < old_n && prefix < new_n &&
	       g_array_index(old_items, gpointer, prefix) ==
	       g_array_index(new_items, gpointer, prefix))
		prefix++;
	guint old_suffix = old_n;
	guint new_suffix = new_n;
	while (old_suffix > prefix && new_suffix > prefix &&
	       g_array_index(old_items, gpointer, old_suffix - 1) ==
	       g_array_index(new_items, gpointer, new_suffix - 1)) {
		old_suffix--;
		new_suffix--;
	}
	guint removed = old_suffix - prefix;
	guint added = new_suffix - prefix;
	priv->items = new_items;
	if (old_items) {
		for (guint i = 0; i < old_n; i++)
			item_unref(g_array_index(old_items, gpointer, i));
		g_array_unref(old_items);
	}
	if (emit && (removed > 0 || added > 0)) {
		priv->updating = TRUE;
		g_list_model_items_changed(G_LIST_MODEL(self), prefix, removed, added);
		priv->updating = FALSE;
	}
	if (old_n != new_n)
		g_object_notify_by_pspec(G_OBJECT(self), sort_props[PROP_SORT_N_ITEMS]);
}

static GArray *sort_build_from_source(GtkSortListModel *self)
{
	GtkSortListModelPrivate *priv = sort_priv(self);
	GArray *items = g_array_new(FALSE, FALSE, sizeof(gpointer));
	if (!priv->model)
		return items;
	guint n = g_list_model_get_n_items(priv->model);
	g_array_set_size(items, n);
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(priv->model, i);
		g_array_index(items, gpointer, i) = item_ref(item);
		if (item && G_IS_OBJECT(item))
			g_object_unref(item);
	}
	if (n > 1)
		stable_sort_items(priv->sorter, (gpointer *)(void *)items->data, n);
	return items;
}

static void sort_list_model_resort(GtkSortListModel *self, gboolean emit)
{
	GtkSortListModelPrivate *priv = sort_priv(self);
	if (priv->updating)
		return;
	if (!priv->sorter) {
		GArray *new_items = sort_build_from_source(self);
		sort_diff_and_replace(self, new_items, emit);
		return;
	}
	guint n = priv->items ? priv->items->len : 0;
	GArray *new_items = g_array_sized_new(FALSE, FALSE, sizeof(gpointer), n);
	if (n > 0) {
		g_array_set_size(new_items, n);
		for (guint i = 0; i < n; i++)
			g_array_index(new_items, gpointer, i) =
				item_ref(g_array_index(priv->items, gpointer, i));
		if (n > 1)
			stable_sort_items(priv->sorter, (gpointer *)(void *)new_items->data, n);
	}
	sort_diff_and_replace(self, new_items, emit);
}

static void sort_model_changed(GListModel *model, guint position, guint removed, guint added,
			       gpointer data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	GtkSortListModel *self = GTK_SORT_LIST_MODEL(data);
	if (sort_priv(self)->updating)
		return;
	GArray *new_items = sort_build_from_source(self);
	sort_diff_and_replace(self, new_items, TRUE);
}

static void sort_sorter_changed(GtkSorter *sorter, GtkSorterChange change, gpointer data)
{
	(void)sorter;
	(void)change;
	GtkSortListModel *self = GTK_SORT_LIST_MODEL(data);
	sort_list_model_resort(self, TRUE);
}

static gboolean sort_set_sorter_internal(GtkSortListModel *self, GtkSorter *sorter,
					 GParamSpec *pspec)
{
	GtkSortListModelPrivate *priv = sort_priv(self);
	if (priv->sorter == sorter)
		return FALSE;
	if (priv->sorter) {
		if (priv->sorter_handler)
			g_signal_handler_disconnect(priv->sorter, priv->sorter_handler);
		priv->sorter_handler = 0;
		g_object_unref(priv->sorter);
		priv->sorter = NULL;
	}
	priv->sorter = sorter ? g_object_ref(sorter) : NULL;
	if (priv->sorter) {
		priv->sorter_handler = g_signal_connect(priv->sorter, "changed",
							G_CALLBACK(sort_sorter_changed), self);
	}
	if (pspec)
		g_object_notify_by_pspec(G_OBJECT(self), pspec);
	return TRUE;
}

static void sort_set_model_internal(GtkSortListModel *self, GListModel *model,
				    GParamSpec *pspec)
{
	GtkSortListModelPrivate *priv = sort_priv(self);
	guint old_n = priv->items ? priv->items->len : 0;
	GType old_type = priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
	if (priv->model == model) {
		if (pspec)
			g_object_notify_by_pspec(G_OBJECT(self), pspec);
		return;
	}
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
						       G_CALLBACK(sort_model_changed), self);
	}
	GArray *new_items = sort_build_from_source(self);
	(void)old_n;
	sort_diff_and_replace(self, new_items, TRUE);
	if (pspec)
		g_object_notify_by_pspec(G_OBJECT(self), pspec);
	GType new_type = priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
	if (old_type != new_type)
		g_object_notify_by_pspec(G_OBJECT(self), sort_props[PROP_SORT_ITEM_TYPE]);
}

/* ------------------------------------------------------------------ */
/* GListModel                                                          */
/* ------------------------------------------------------------------ */

static GType sort_get_item_type(GListModel *list)
{
	GtkSortListModelPrivate *priv = sort_priv(GTK_SORT_LIST_MODEL(list));
	return priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
}

static guint sort_get_n_items(GListModel *list)
{
	GtkSortListModelPrivate *priv = sort_priv(GTK_SORT_LIST_MODEL(list));
	return priv->items ? priv->items->len : 0;
}

static gpointer sort_get_item(GListModel *list, guint position)
{
	GtkSortListModelPrivate *priv = sort_priv(GTK_SORT_LIST_MODEL(list));
	if (!priv->items || position >= priv->items->len)
		return NULL;
	return item_ref(g_array_index(priv->items, gpointer, position));
}

static void sort_list_model_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = sort_get_item_type;
	iface->get_n_items = sort_get_n_items;
	iface->get_item = sort_get_item;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

static void gtk_sort_list_model_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkSortListModel *self = GTK_SORT_LIST_MODEL(object);
	switch (prop_id) {
	case PROP_SORT_MODEL:
		sort_set_model_internal(self, g_value_get_object(value),
					sort_props[PROP_SORT_MODEL]);
		break;
	case PROP_SORT_SORTER:
		if (sort_set_sorter_internal(self, g_value_get_object(value), NULL))
			sort_list_model_resort(self, TRUE);
		g_object_notify_by_pspec(object, sort_props[PROP_SORT_SORTER]);
		break;
	case PROP_SORT_SECTION_SORTER:
		gtk_sort_list_model_set_section_sorter(self, g_value_get_object(value));
		break;
	case PROP_SORT_INCREMENTAL:
		gtk_sort_list_model_set_incremental(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_sort_list_model_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	GtkSortListModel *self = GTK_SORT_LIST_MODEL(object);
	GtkSortListModelPrivate *priv = sort_priv(self);
	switch (prop_id) {
	case PROP_SORT_MODEL:
		g_value_set_object(value, priv->model);
		break;
	case PROP_SORT_SORTER:
		g_value_set_object(value, priv->sorter);
		break;
	case PROP_SORT_SECTION_SORTER:
		g_value_set_object(value, priv->section_sorter);
		break;
	case PROP_SORT_INCREMENTAL:
		g_value_set_boolean(value, priv->incremental);
		break;
	case PROP_SORT_PENDING:
		g_value_set_uint(value, 0);
		break;
	case PROP_SORT_ITEM_TYPE:
		g_value_set_gtype(value, sort_get_item_type(G_LIST_MODEL(self)));
		break;
	case PROP_SORT_N_ITEMS:
		g_value_set_uint(value, priv->items ? priv->items->len : 0);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_sort_list_model_dispose(GObject *object)
{
	GtkSortListModel *self = GTK_SORT_LIST_MODEL(object);
	GtkSortListModelPrivate *priv = sort_priv(self);
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_clear_object(&priv->model);
	}
	if (priv->sorter) {
		if (priv->sorter_handler)
			g_signal_handler_disconnect(priv->sorter, priv->sorter_handler);
		priv->sorter_handler = 0;
		g_clear_object(&priv->sorter);
	}
	g_clear_object(&priv->section_sorter);
	if (priv->items) {
		for (guint i = 0; i < priv->items->len; i++)
			item_unref(g_array_index(priv->items, gpointer, i));
		g_array_unref(priv->items);
		priv->items = NULL;
	}
	G_OBJECT_CLASS(gtk_sort_list_model_parent_class)->dispose(object);
}

static void gtk_sort_list_model_class_init(GtkSortListModelClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_sort_list_model_set_property;
	object_class->get_property = gtk_sort_list_model_get_property;
	object_class->dispose = gtk_sort_list_model_dispose;

	sort_props[PROP_SORT_MODEL] =
		g_param_spec_object("model", "Model", "The model to sort", G_TYPE_LIST_MODEL,
				    G_PARAM_READWRITE);
	sort_props[PROP_SORT_SORTER] =
		g_param_spec_object("sorter", "Sorter", "The sorter", GTK_TYPE_SORTER,
				    G_PARAM_READWRITE);
	sort_props[PROP_SORT_SECTION_SORTER] =
		g_param_spec_object("section-sorter", "Section sorter", "Section sorter",
				    GTK_TYPE_SORTER, G_PARAM_READWRITE);
	sort_props[PROP_SORT_INCREMENTAL] =
		g_param_spec_boolean("incremental", "Incremental", "Incremental sorting",
				     FALSE, G_PARAM_READWRITE);
	sort_props[PROP_SORT_PENDING] =
		g_param_spec_uint("pending", "Pending", "Pending items", 0, G_MAXUINT, 0,
				  G_PARAM_READABLE);
	sort_props[PROP_SORT_ITEM_TYPE] =
		g_param_spec_gtype("item-type", "Item type", "Type of items", G_TYPE_OBJECT,
				   G_PARAM_READABLE);
	sort_props[PROP_SORT_N_ITEMS] =
		g_param_spec_uint("n-items", "N items", "Number of items", 0, G_MAXUINT, 0,
				  G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_SORT_PROPS, sort_props);
}

static void gtk_sort_list_model_init(GtkSortListModel *self)
{
	GtkSortListModelPrivate *priv = sort_priv(self);
	priv->items = g_array_new(FALSE, FALSE, sizeof(gpointer));
	priv->incremental = FALSE;
}

GtkSortListModel *gtk_sort_list_model_new(GListModel *model, GtkSorter *sorter)
{
	GtkSortListModel *self = g_object_new(GTK_TYPE_SORT_LIST_MODEL, NULL);
	GtkSortListModelPrivate *priv = sort_priv(self);
	if (model) {
		priv->model = g_object_ref(model);
		priv->model_handler = g_signal_connect(priv->model, "items-changed",
						       G_CALLBACK(sort_model_changed), self);
	}
	if (sorter) {
		priv->sorter = g_object_ref(sorter);
		priv->sorter_handler = g_signal_connect(priv->sorter, "changed",
							G_CALLBACK(sort_sorter_changed), self);
	}
	GArray *new_items = sort_build_from_source(self);
	sort_diff_and_replace(self, new_items, FALSE);
	if (model)
		g_object_unref(model);
	if (sorter)
		g_object_unref(sorter);
	return self;
}

void gtk_sort_list_model_set_sorter(GtkSortListModel *self, GtkSorter *sorter)
{
	g_return_if_fail(GTK_IS_SORT_LIST_MODEL(self));
	if (sort_set_sorter_internal(self, sorter, sort_props[PROP_SORT_SORTER]))
		sort_list_model_resort(self, TRUE);
}

GtkSorter *gtk_sort_list_model_get_sorter(GtkSortListModel *self)
{
	g_return_val_if_fail(GTK_IS_SORT_LIST_MODEL(self), NULL);
	return sort_priv(self)->sorter;
}

void gtk_sort_list_model_set_section_sorter(GtkSortListModel *self, GtkSorter *sorter)
{
	g_return_if_fail(GTK_IS_SORT_LIST_MODEL(self));
	GtkSortListModelPrivate *priv = sort_priv(self);
	if (priv->section_sorter == sorter)
		return;
	if (priv->section_sorter)
		g_object_unref(priv->section_sorter);
	priv->section_sorter = sorter ? g_object_ref(sorter) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), sort_props[PROP_SORT_SECTION_SORTER]);
}

GtkSorter *gtk_sort_list_model_get_section_sorter(GtkSortListModel *self)
{
	g_return_val_if_fail(GTK_IS_SORT_LIST_MODEL(self), NULL);
	return sort_priv(self)->section_sorter;
}

void gtk_sort_list_model_set_model(GtkSortListModel *self, GListModel *model)
{
	g_return_if_fail(GTK_IS_SORT_LIST_MODEL(self));
	sort_set_model_internal(self, model, sort_props[PROP_SORT_MODEL]);
}

GListModel *gtk_sort_list_model_get_model(GtkSortListModel *self)
{
	g_return_val_if_fail(GTK_IS_SORT_LIST_MODEL(self), NULL);
	return sort_priv(self)->model;
}

void gtk_sort_list_model_set_incremental(GtkSortListModel *self, gboolean incremental)
{
	g_return_if_fail(GTK_IS_SORT_LIST_MODEL(self));
	GtkSortListModelPrivate *priv = sort_priv(self);
	incremental = incremental != FALSE;
	if (priv->incremental == incremental)
		return;
	priv->incremental = incremental;
	g_object_notify_by_pspec(G_OBJECT(self), sort_props[PROP_SORT_INCREMENTAL]);
}

gboolean gtk_sort_list_model_get_incremental(GtkSortListModel *self)
{
	g_return_val_if_fail(GTK_IS_SORT_LIST_MODEL(self), FALSE);
	return sort_priv(self)->incremental;
}

guint gtk_sort_list_model_get_pending(GtkSortListModel *self)
{
	g_return_val_if_fail(GTK_IS_SORT_LIST_MODEL(self), 0);
	return 0;
}
