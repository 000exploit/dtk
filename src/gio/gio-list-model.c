/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO list models: the GListModel interface and GListStore in-memory
 * list model implementation.
 */
#include "gio-private.h"

#include <string.h>

/* ------------------------------------------------------------------ */
/* GListModel interface                                                */
/* ------------------------------------------------------------------ */

static guint dtk_list_model_changed_signal;

static void g_list_model_default_init(GListModelInterface *iface)
{
	(void)iface;
	dtk_list_model_changed_signal = g_signal_new("items-changed", G_TYPE_LIST_MODEL,
						     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
						     G_TYPE_NONE, 3, G_TYPE_UINT, G_TYPE_UINT,
						     G_TYPE_UINT);
}

G_DEFINE_INTERFACE(GListModel, g_list_model, G_TYPE_OBJECT)

GType g_list_model_get_item_type(GListModel *list)
{
	g_return_val_if_fail(G_IS_LIST_MODEL(list), G_TYPE_NONE);
	GListModelInterface *iface = G_LIST_MODEL_GET_IFACE(list);
	return iface && iface->get_item_type ? iface->get_item_type(list) : G_TYPE_NONE;
}

guint g_list_model_get_n_items(GListModel *list)
{
	g_return_val_if_fail(G_IS_LIST_MODEL(list), 0);
	GListModelInterface *iface = G_LIST_MODEL_GET_IFACE(list);
	return iface && iface->get_n_items ? iface->get_n_items(list) : 0;
}

gpointer g_list_model_get_item(GListModel *list, guint position)
{
	g_return_val_if_fail(G_IS_LIST_MODEL(list), NULL);
	GListModelInterface *iface = G_LIST_MODEL_GET_IFACE(list);
	return iface && iface->get_item ? iface->get_item(list, position) : NULL;
}

GObject *g_list_model_get_object(GListModel *list, guint position)
{
	g_return_val_if_fail(G_IS_LIST_MODEL(list), NULL);
	gpointer item = g_list_model_get_item(list, position);
	return item ? G_OBJECT(item) : NULL;
}

void g_list_model_items_changed(GListModel *list, guint position, guint removed, guint added)
{
	g_return_if_fail(G_IS_LIST_MODEL(list));
	if (G_UNLIKELY(dtk_list_model_changed_signal == 0)) {
		gpointer iface = g_type_default_interface_ref(G_TYPE_LIST_MODEL);
		if (iface)
			g_type_default_interface_unref(iface);
	}
	if (G_UNLIKELY(dtk_list_model_changed_signal == 0))
		return;
	g_signal_emit(list, dtk_list_model_changed_signal, 0, position, removed, added);
}

/* ------------------------------------------------------------------ */
/* GListStore                                                          */
/* ------------------------------------------------------------------ */

struct _GListStore {
	GObject parent_instance;
	GType item_type;
	gpointer *items; /* strong references to GObject items */
	guint n_items;
	guint alloc;
};

enum {
	PROP_0,
	PROP_ITEM_TYPE,
	PROP_N_ITEMS,
	N_PROPERTIES
};

static GParamSpec *dtk_list_store_properties[N_PROPERTIES];

static void g_list_store_list_model_init(GListModelInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GListStore, g_list_store, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL,
					      g_list_store_list_model_init))

static void g_list_store_ensure_capacity(GListStore *store, guint need)
{
	if (need <= store->alloc)
		return;
	guint n = store->alloc ? store->alloc : 8;
	while (n < need) {
		if (n > G_MAXUINT / 2) {
			n = need;
			break;
		}
		n *= 2;
	}
	store->items = g_realloc_n(store->items, n, sizeof(gpointer));
	store->alloc = n;
}

static void g_list_store_items_changed(GListStore *store, guint position, guint removed,
				       guint added)
{
	g_list_model_items_changed(G_LIST_MODEL(store), position, removed, added);
	if (removed != added)
		g_object_notify_by_pspec(G_OBJECT(store), dtk_list_store_properties[PROP_N_ITEMS]);
}

static void g_list_store_dispose(GObject *object)
{
	GListStore *store = G_LIST_STORE(object);
	if (store->items) {
		for (guint i = 0; i < store->n_items; i++)
			if (store->items[i])
				g_object_unref(store->items[i]);
		g_free(store->items);
		store->items = NULL;
	}
	store->n_items = 0;
	store->alloc = 0;
	G_OBJECT_CLASS(g_list_store_parent_class)->dispose(object);
}

static void g_list_store_get_property(GObject *object, guint property_id, GValue *value,
				      GParamSpec *pspec)
{
	GListStore *store = G_LIST_STORE(object);
	(void)pspec;
	switch (property_id) {
	case PROP_ITEM_TYPE:
		g_value_set_gtype(value, store->item_type);
		break;
	case PROP_N_ITEMS:
		g_value_set_uint(value, store->n_items);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec);
		break;
	}
}

static void g_list_store_set_property(GObject *object, guint property_id, const GValue *value,
				      GParamSpec *pspec)
{
	GListStore *store = G_LIST_STORE(object);
	(void)pspec;
	switch (property_id) {
	case PROP_ITEM_TYPE: {
		GType item_type = g_value_get_gtype(value);
		if (item_type == 0)
			break;
		if (!g_type_is_a(item_type, G_TYPE_OBJECT)) {
			g_warning("g_list_store: item-type must be a GObject-derived type");
			break;
		}
		store->item_type = item_type;
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec);
		break;
	}
}

static void g_list_store_class_init(GListStoreClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = g_list_store_dispose;
	object_class->get_property = g_list_store_get_property;
	object_class->set_property = g_list_store_set_property;

	dtk_list_store_properties[PROP_ITEM_TYPE] =
		g_param_spec_gtype("item-type", NULL, NULL, G_TYPE_OBJECT,
				   G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE |
				   G_PARAM_STATIC_STRINGS);
	dtk_list_store_properties[PROP_N_ITEMS] =
		g_param_spec_uint("n-items", NULL, NULL, 0, G_MAXUINT, 0,
				  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	g_object_class_install_properties(object_class, N_PROPERTIES,
					  dtk_list_store_properties);
}

static void g_list_store_init(GListStore *store)
{
	store->item_type = G_TYPE_OBJECT;
	store->items = NULL;
	store->n_items = 0;
	store->alloc = 0;
}

static GType g_list_store_get_item_type_vfunc(GListModel *list)
{
	GListStore *store = G_LIST_STORE(list);
	return store->item_type;
}

static guint g_list_store_get_n_items_vfunc(GListModel *list)
{
	GListStore *store = G_LIST_STORE(list);
	return store->n_items;
}

static gpointer g_list_store_get_item_vfunc(GListModel *list, guint position)
{
	GListStore *store = G_LIST_STORE(list);
	if (position >= store->n_items)
		return NULL;
	return g_object_ref(store->items[position]);
}

static void g_list_store_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = g_list_store_get_item_type_vfunc;
	iface->get_n_items = g_list_store_get_n_items_vfunc;
	iface->get_item = g_list_store_get_item_vfunc;
}

static gboolean g_list_store_item_is_valid(GListStore *store, gpointer item)
{
	if (!item || !G_IS_OBJECT(item))
		return FALSE;
	return g_type_is_a(G_OBJECT_TYPE(item), store->item_type);
}

GListStore *g_list_store_new(GType item_type)
{
	g_return_val_if_fail(g_type_is_a(item_type, G_TYPE_OBJECT), NULL);
	GListStore *store = g_object_new(G_TYPE_LIST_STORE, NULL);
	if (!store)
		return NULL;
	store->item_type = item_type;
	return store;
}

static void g_list_store_insert_at(GListStore *store, guint position, gpointer item)
{
	g_list_store_ensure_capacity(store, store->n_items + 1);
	if (position < store->n_items) {
		memmove(store->items + position + 1, store->items + position,
			(gsize)(store->n_items - position) * sizeof(gpointer));
	}
	gpointer ref = g_object_ref(item);
	store->items[position] = ref;
	store->n_items++;
}

void g_list_store_insert(GListStore *store, guint position, gpointer item)
{
	g_return_if_fail(G_IS_LIST_STORE(store));
	g_return_if_fail(g_list_store_item_is_valid(store, item));
	g_return_if_fail(position <= store->n_items);

	g_list_store_insert_at(store, position, item);
	g_list_store_items_changed(store, position, 0, 1);
}

void g_list_store_append(GListStore *store, gpointer item)
{
	g_return_if_fail(G_IS_LIST_STORE(store));
	g_return_if_fail(g_list_store_item_is_valid(store, item));

	guint position = store->n_items;
	g_list_store_insert_at(store, position, item);
	g_list_store_items_changed(store, position, 0, 1);
}

guint g_list_store_insert_sorted(GListStore *store, gpointer item,
				 GCompareDataFunc compare_func, gpointer user_data)
{
	g_return_val_if_fail(G_IS_LIST_STORE(store), 0);
	g_return_val_if_fail(g_list_store_item_is_valid(store, item), 0);
	g_return_val_if_fail(compare_func != NULL, 0);

	/* Upper bound: insert after existing equal items (stable order). */
	guint lo = 0, hi = store->n_items;
	while (lo < hi) {
		guint mid = lo + (hi - lo) / 2;
		if (compare_func(store->items[mid], item, user_data) <= 0)
			lo = mid + 1;
		else
			hi = mid;
	}
	g_list_store_insert_at(store, lo, item);
	g_list_store_items_changed(store, lo, 0, 1);
	return lo;
}

static void g_list_store_sort_array(gpointer *items, guint n, GCompareDataFunc compare_func,
				    gpointer user_data)
{
	if (n < 2)
		return;
	gpointer *tmp = g_new(gpointer, n);
	gpointer *src = items;
	gpointer *dst = tmp;
	for (gsize width = 1; width < n; width *= 2) {
		for (gsize left = 0; left < n; left += 2 * width) {
			gsize mid = left + width < n ? left + width : n;
			gsize end = mid + width < n ? mid + width : n;
			gsize l = left, r = mid, out = left;
			while (l < mid && r < end) {
				if (compare_func(src[l], src[r], user_data) <= 0)
					dst[out++] = src[l++];
				else
					dst[out++] = src[r++];
			}
			while (l < mid)
				dst[out++] = src[l++];
			while (r < end)
				dst[out++] = src[r++];
		}
		gpointer *swap = src;
		src = dst;
		dst = swap;
		if (width > (gsize)n / 2)
			break;
	}
	if (src != items)
		memcpy(items, src, (gsize)n * sizeof(gpointer));
	g_free(tmp);
}

void g_list_store_sort(GListStore *store, GCompareDataFunc compare_func, gpointer user_data)
{
	g_return_if_fail(G_IS_LIST_STORE(store));
	g_return_if_fail(compare_func != NULL);

	guint n_items = store->n_items;
	if (n_items > 1)
		g_list_store_sort_array(store->items, n_items, compare_func, user_data);
	g_list_store_items_changed(store, 0, n_items, n_items);
}

void g_list_store_remove(GListStore *store, guint position)
{
	g_return_if_fail(G_IS_LIST_STORE(store));
	g_return_if_fail(position < store->n_items);

	gpointer removed = store->items[position];
	if (position + 1 < store->n_items) {
		memmove(store->items + position, store->items + position + 1,
			(gsize)(store->n_items - position - 1) * sizeof(gpointer));
	}
	store->n_items--;
	store->items[store->n_items] = NULL;
	g_object_unref(removed);
	g_list_store_items_changed(store, position, 1, 0);
}

void g_list_store_remove_all(GListStore *store)
{
	g_return_if_fail(G_IS_LIST_STORE(store));
	guint n_items = store->n_items;
	if (n_items == 0)
		return;
	store->n_items = 0;
	for (guint i = 0; i < n_items; i++) {
		gpointer item = store->items[i];
		store->items[i] = NULL;
		g_object_unref(item);
	}
	g_list_store_items_changed(store, 0, n_items, 0);
}

void g_list_store_splice(GListStore *store, guint position, guint n_removals,
			 gpointer *additions, guint n_additions)
{
	g_return_if_fail(G_IS_LIST_STORE(store));
	g_return_if_fail(position + n_removals >= position);
	g_return_if_fail(position + n_removals <= store->n_items);
	g_return_if_fail(n_additions == 0 || additions != NULL);

	if (n_removals == 0 && n_additions == 0)
		return;

	if (n_removals) {
		for (guint i = 0; i < n_removals; i++) {
			gpointer item = store->items[position + i];
			store->items[position + i] = NULL;
			g_object_unref(item);
		}
		if (position + n_removals < store->n_items) {
			memmove(store->items + position, store->items + position + n_removals,
				(gsize)(store->n_items - position - n_removals) *
					sizeof(gpointer));
		}
		store->n_items -= n_removals;
	}

	if (n_additions) {
		if (n_additions > G_MAXUINT - store->n_items) {
			g_critical("%s: too many additions for GListStore", G_STRFUNC);
			return;
		}
		g_list_store_ensure_capacity(store, store->n_items + n_additions);
		for (guint i = 0; i < n_additions; i++) {
			gpointer addition = additions[i];
			if (!g_list_store_item_is_valid(store, addition)) {
				const gchar *actual = (addition && G_IS_OBJECT(addition)) ?
							      G_OBJECT_TYPE_NAME(addition) : "NULL";
				const gchar *expected = g_type_name(store->item_type);
				g_critical("%s: item %u is a %s instead of a %s.  GListStore is now in an undefined state.",
					   G_STRFUNC, i, actual, expected ? expected : "?");
				return;
			}
			if (position + i < store->n_items) {
				memmove(store->items + position + i + 1,
					store->items + position + i,
					(gsize)(store->n_items - position - i) *
						sizeof(gpointer));
			}
			gpointer ref = g_object_ref(addition);
			store->items[position + i] = ref;
			store->n_items++;
		}
	}

	g_list_store_items_changed(store, position, n_removals, n_additions);
}

static gboolean g_list_store_find_internal(GListStore *store, gpointer item,
					   GEqualFuncFull equal_func, gpointer user_data,
					   guint *position)
{
	for (guint i = 0; i < store->n_items; i++) {
		if (equal_func(store->items[i], item, user_data)) {
			if (position)
				*position = i;
			return TRUE;
		}
	}
	return FALSE;
}

gboolean g_list_store_find(GListStore *store, gpointer item, guint *position)
{
	return g_list_store_find_with_equal_func(store, item, g_direct_equal, position);
}

typedef struct {
	GEqualFunc equal_func;
} DTKListStoreSimpleEqual;

static gboolean dtk_list_store_simple_equal(gconstpointer a, gconstpointer b,
					     gpointer user_data)
{
	DTKListStoreSimpleEqual *closure = user_data;
	return closure->equal_func(a, b);
}

gboolean g_list_store_find_with_equal_func(GListStore *store, gpointer item,
					   GEqualFunc equal_func, guint *position)
{
	g_return_val_if_fail(equal_func != NULL, FALSE);
	DTKListStoreSimpleEqual closure = { equal_func };
	return g_list_store_find_with_equal_func_full(store, item,
						       dtk_list_store_simple_equal,
						       &closure, position);
}

gboolean g_list_store_find_with_equal_func_full(GListStore *store, gpointer item,
						 GEqualFuncFull equal_func, gpointer user_data,
						 guint *position)
{
	g_return_val_if_fail(G_IS_LIST_STORE(store), FALSE);
	if (item != NULL) {
		g_return_val_if_fail(G_IS_OBJECT(item), FALSE);
		g_return_val_if_fail(g_type_is_a(G_OBJECT_TYPE(item), store->item_type),
				     FALSE);
	}
	g_return_val_if_fail(equal_func != NULL, FALSE);

	return g_list_store_find_internal(store, item, equal_func, user_data, position);
}
