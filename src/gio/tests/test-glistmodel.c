/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GListModel/GListStore compatibility test (DTK and system GLib/GIO
 * 2.90): GListModel interface vfunc dispatch, items-changed signal,
 * GListStore append/insert/insert_sorted/sort/splice/remove/remove_all,
 * find/find_with_equal_func/find_with_equal_func_full, refcount/finalize
 * behavior, out-of-range get_item, properties and invalid-argument paths.
 */
#include <gio/gio.h>
#include <gio/glistmodel.h>
#include <gio/gliststore.h>

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Test item GObject                                                   */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_ITEM (test_item_get_type())
G_DECLARE_FINAL_TYPE(TestItem, test_item, TEST, ITEM, GObject)

struct _TestItem {
	GObject parent_instance;
	gint value;
};

G_DEFINE_FINAL_TYPE(TestItem, test_item, G_TYPE_OBJECT)

static gint item_finalized;

static void test_item_finalize(GObject *object)
{
	item_finalized++;
	G_OBJECT_CLASS(test_item_parent_class)->finalize(object);
}

static void test_item_class_init(TestItemClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = test_item_finalize;
}

static void test_item_init(TestItem *self)
{
	self->value = 0;
}

static TestItem *test_item_new(gint value)
{
	TestItem *item = g_object_new(TEST_TYPE_ITEM, NULL);
	item->value = value;
	return item;
}

/* ------------------------------------------------------------------ */
/* Custom GObject implementing GListModel                              */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_MODEL (test_model_get_type())
G_DECLARE_FINAL_TYPE(TestModel, test_model, TEST, MODEL, GObject)

struct _TestModel {
	GObject parent_instance;
	GPtrArray *items;
};

static void test_model_list_model_init(GListModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(TestModel, test_model, G_TYPE_OBJECT,
			      G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL,
						    test_model_list_model_init))

static GType test_model_get_item_type(GListModel *list)
{
	(void)list;
	return TEST_TYPE_ITEM;
}

static guint test_model_get_n_items(GListModel *list)
{
	TestModel *self = (TestModel *)list;
	return self->items->len;
}

static gpointer test_model_get_item(GListModel *list, guint position)
{
	TestModel *self = (TestModel *)list;
	if (position >= self->items->len)
		return NULL;
	return g_object_ref(g_ptr_array_index(self->items, position));
}

static void test_model_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = test_model_get_item_type;
	iface->get_n_items = test_model_get_n_items;
	iface->get_item = test_model_get_item;
}

static void test_model_dispose(GObject *object)
{
	TestModel *self = (TestModel *)object;
	if (self->items) {
		g_ptr_array_unref(self->items);
		self->items = NULL;
	}
	G_OBJECT_CLASS(test_model_parent_class)->dispose(object);
}

static void test_model_class_init(TestModelClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = test_model_dispose;
}

static void test_model_init(TestModel *self)
{
	self->items = g_ptr_array_new_with_free_func(g_object_unref);
}

static void test_model_append(TestModel *self, TestItem *item)
{
	guint position = self->items->len;
	g_ptr_array_add(self->items, g_object_ref(item));
	g_list_model_items_changed(G_LIST_MODEL(self), position, 0, 1);
}

/* ------------------------------------------------------------------ */
/* Holder object with a GListModel-typed property                      */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_HOLDER (test_holder_get_type())
G_DECLARE_FINAL_TYPE(TestHolder, test_holder, TEST, HOLDER, GObject)

struct _TestHolder {
	GObject parent_instance;
	GListModel *model;
};

G_DEFINE_FINAL_TYPE(TestHolder, test_holder, G_TYPE_OBJECT)

enum {
	HOLDER_PROP_0,
	HOLDER_PROP_MODEL
};

static void test_holder_set_property(GObject *object, guint property_id,
				     const GValue *value, GParamSpec *pspec)
{
	TestHolder *self = (TestHolder *)object;
	(void)pspec;
	switch (property_id) {
	case HOLDER_PROP_MODEL: {
		GListModel *model = g_value_get_object(value);
		if (model == self->model)
			break;
		if (model)
			g_object_ref(model);
		if (self->model)
			g_object_unref(self->model);
		self->model = model;
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec);
		break;
	}
}

static void test_holder_get_property(GObject *object, guint property_id, GValue *value,
				     GParamSpec *pspec)
{
	TestHolder *self = (TestHolder *)object;
	(void)pspec;
	switch (property_id) {
	case HOLDER_PROP_MODEL:
		g_value_set_object(value, self->model);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec);
		break;
	}
}

static void test_holder_finalize(GObject *object)
{
	TestHolder *self = (TestHolder *)object;
	if (self->model) {
		g_object_unref(self->model);
		self->model = NULL;
	}
	G_OBJECT_CLASS(test_holder_parent_class)->finalize(object);
}

static void test_holder_class_init(TestHolderClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = test_holder_set_property;
	object_class->get_property = test_holder_get_property;
	object_class->finalize = test_holder_finalize;
	g_object_class_install_property(object_class, HOLDER_PROP_MODEL,
					g_param_spec_object("model", NULL, NULL,
							    G_TYPE_LIST_MODEL,
							    G_PARAM_READWRITE |
							    G_PARAM_STATIC_STRINGS));
}

static void test_holder_init(TestHolder *self)
{
	self->model = NULL;
}

/* ------------------------------------------------------------------ */
/* Change log helpers                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	guint position;
	guint removed;
	guint added;
} ChangeEvent;

#define MAX_EVENTS 128

typedef struct {
	ChangeEvent events[MAX_EVENTS];
	guint n_events;
	gint n_items_notify;
} ChangeLog;

static void change_log_clear(ChangeLog *log)
{
	log->n_events = 0;
	log->n_items_notify = 0;
}

static void on_items_changed(GListModel *model, guint position, guint removed, guint added,
			     gpointer data)
{
	ChangeLog *log = data;
	assert(model != NULL);
	assert(G_IS_LIST_MODEL(model));
	assert(log->n_events < MAX_EVENTS);
	log->events[log->n_events].position = position;
	log->events[log->n_events].removed = removed;
	log->events[log->n_events].added = added;
	log->n_events++;
}

static void on_n_items_notify(GObject *object, GParamSpec *pspec, gpointer data)
{
	ChangeLog *log = data;
	assert(object != NULL);
	assert(pspec != NULL);
	assert(strcmp(g_param_spec_get_name(pspec), "n-items") == 0);
	log->n_items_notify++;
}

static void assert_single_event(ChangeLog *log, guint position, guint removed, guint added)
{
	assert(log->n_events == 1);
	assert(log->events[0].position == position);
	assert(log->events[0].removed == removed);
	assert(log->events[0].added == added);
}

static void assert_single_change(ChangeLog *log, guint position, guint removed, guint added)
{
	assert_single_event(log, position, removed, added);
	assert(log->n_items_notify == (removed != added ? 1 : 0));
}

static void attach_log(GListStore *store, ChangeLog *log)
{
	memset(log, 0, sizeof(*log));
	g_signal_connect(store, "items-changed", G_CALLBACK(on_items_changed), log);
	g_signal_connect(store, "notify::n-items", G_CALLBACK(on_n_items_notify), log);
}

static guint store_n_items(GListStore *store)
{
	return g_list_model_get_n_items(G_LIST_MODEL(store));
}

static gint store_value_at(GListStore *store, guint position)
{
	TestItem *item = g_list_model_get_item(G_LIST_MODEL(store), position);
	assert(item != NULL);
	assert(TEST_IS_ITEM(item));
	gint value = item->value;
	g_object_unref(item);
	return value;
}

static void assert_store_values(GListStore *store, const gint *values, guint n)
{
	assert(store_n_items(store) == n);
	for (guint i = 0; i < n; i++)
		assert(store_value_at(store, i) == values[i]);
}

static void store_append_new(GListStore *store, gint value)
{
	TestItem *item = test_item_new(value);
	g_list_store_append(store, item);
	g_object_unref(item);
}

static void store_insert_new(GListStore *store, guint position, gint value)
{
	TestItem *item = test_item_new(value);
	g_list_store_insert(store, position, item);
	g_object_unref(item);
}

static void assert_store_object_at(GListStore *store, guint position, gpointer expected)
{
	GObject *object = g_list_model_get_object(G_LIST_MODEL(store), position);
	assert(object == expected);
	g_object_unref(object);
}

/* ------------------------------------------------------------------ */
/* Tests                                                               */
/* ------------------------------------------------------------------ */

static void test_store_basic_and_lifecycle(void)
{
	item_finalized = 0;
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	assert(store != NULL);
	assert(G_IS_LIST_STORE(store));
	assert(G_IS_LIST_MODEL(store));
	GListModel *model = G_LIST_MODEL(store);
	assert(G_IS_LIST_MODEL(model));
	assert(g_list_model_get_item_type(model) == TEST_TYPE_ITEM);
	assert(g_list_model_get_n_items(model) == 0);
	assert(g_list_model_get_item(model, 0) == NULL);
	assert(g_list_model_get_object(model, 0) == NULL);

	GType item_type = G_TYPE_NONE;
	g_object_get(store, "item-type", &item_type, NULL);
	assert(item_type == TEST_TYPE_ITEM);
	guint n_items = 77;
	g_object_get(store, "n-items", &n_items, NULL);
	assert(n_items == 0);

	ChangeLog log;
	attach_log(store, &log);

	change_log_clear(&log);
	store_append_new(store, 10);
	assert_single_change(&log, 0, 0, 1);
	assert(g_list_model_get_n_items(model) == 1);
	assert(store_value_at(store, 0) == 10);

	change_log_clear(&log);
	store_append_new(store, 20);
	assert_single_change(&log, 1, 0, 1);
	assert(store_n_items(store) == 2);

	change_log_clear(&log);
	store_insert_new(store, 1, 15);
	assert_single_change(&log, 1, 0, 1);
	const gint values1[] = { 10, 15, 20 };
	assert_store_values(store, values1, 3);
	assert(item_finalized == 0);

	g_object_get(store, "n-items", &n_items, NULL);
	assert(n_items == 3);

	/* get_item returns a new reference; out-of-range returns NULL silently. */
	TestItem *got = g_list_model_get_item(model, 1);
	assert(got != NULL && TEST_IS_ITEM(got) && got->value == 15);
	g_object_unref(got);
	GObject *got_obj = g_list_model_get_object(model, 1);
	assert(got_obj != NULL && TEST_IS_ITEM(got_obj));
	g_object_unref(got_obj);
	assert(g_list_model_get_item(model, 3) == NULL);
	assert(g_list_model_get_item(model, G_MAXUINT) == NULL);
	assert(g_list_model_get_object(model, 3) == NULL);
	assert(g_list_model_get_object(model, G_MAXUINT) == NULL);

	/* Removing drops the store's reference and emits (pos, 1, 0). */
	gint finalized_before = item_finalized;
	change_log_clear(&log);
	g_list_store_remove(store, 1);
	assert_single_change(&log, 1, 1, 0);
	const gint values2[] = { 10, 20 };
	assert_store_values(store, values2, 2);
	assert(item_finalized == finalized_before + 1);

	/* remove_all emits one event and finalizes every remaining item. */
	store_insert_new(store, 0, 5);
	assert_store_values(store, (const gint[]){ 5, 10, 20 }, 3);
	gint before_all = item_finalized;
	change_log_clear(&log);
	g_list_store_remove_all(store);
	assert_single_change(&log, 0, 3, 0);
	assert(store_n_items(store) == 0);
	assert(item_finalized == before_all + 3);

	change_log_clear(&log);
	g_list_store_remove_all(store);
	assert(log.n_events == 0 && log.n_items_notify == 0);

	/* Store remains usable after remove_all; unref finalizes contents. */
	store_append_new(store, 30);
	assert(item_finalized == before_all + 3);
	gint before_unref = item_finalized;
	g_object_unref(store);
	assert(item_finalized == before_unref + 1);
}

static void test_store_splice(void)
{
	item_finalized = 0;
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	assert(store != NULL);
	ChangeLog log;
	attach_log(store, &log);
	for (gint v = 1; v <= 4; v++)
		store_append_new(store, v);

	TestItem *a = test_item_new(10);
	TestItem *b = test_item_new(20);
	TestItem *c = test_item_new(30);
	gpointer additions[3] = { a, b, c };
	gint finalized_before = item_finalized;
	change_log_clear(&log);
	g_list_store_splice(store, 1, 2, additions, 3);
	assert_single_change(&log, 1, 2, 3);
	g_object_unref(a);
	g_object_unref(b);
	g_object_unref(c);
	const gint expected1[] = { 1, 10, 20, 30, 4 };
	assert_store_values(store, expected1, 5);
	assert(item_finalized == finalized_before + 2);

	/* Remove-only splice with NULL additions and n_additions == 0. */
	change_log_clear(&log);
	g_list_store_splice(store, 2, 1, NULL, 0);
	assert_single_change(&log, 2, 1, 0);
	const gint expected2[] = { 1, 10, 30, 4 };
	assert_store_values(store, expected2, 4);
	assert(item_finalized == finalized_before + 3);

	/* No-op splice emits nothing. */
	change_log_clear(&log);
	g_list_store_splice(store, 0, 0, NULL, 0);
	assert(log.n_events == 0 && log.n_items_notify == 0);
	assert_store_values(store, expected2, 4);

	/* Append multiple items with a splice at the end. */
	TestItem *d = test_item_new(50);
	TestItem *e = test_item_new(60);
	gpointer tail_additions[2] = { d, e };
	change_log_clear(&log);
	g_list_store_splice(store, store_n_items(store), 0, tail_additions, 2);
	assert_single_change(&log, 4, 0, 2);
	g_object_unref(d);
	g_object_unref(e);
	const gint expected3[] = { 1, 10, 30, 4, 50, 60 };
	assert_store_values(store, expected3, 6);

	g_object_unref(store);
}

static gint compare_items(gconstpointer a, gconstpointer b, gpointer data)
{
	const TestItem *ia = a;
	const TestItem *ib = b;
	gint direction = GPOINTER_TO_INT(data);
	if (direction == 0)
		direction = 1;
	return (ia->value - ib->value) * direction;
}

static void test_store_insert_sorted_and_sort(void)
{
	GListStore *sorted = g_list_store_new(TEST_TYPE_ITEM);
	assert(sorted != NULL);
	ChangeLog log;
	attach_log(sorted, &log);

	TestItem *o0 = test_item_new(2);
	TestItem *o1 = test_item_new(1);
	TestItem *o2 = test_item_new(2);
	TestItem *o3 = test_item_new(1);

	guint position;
	change_log_clear(&log);
	position = g_list_store_insert_sorted(sorted, o0, compare_items, NULL);
	assert(position == 0);
	assert_single_change(&log, 0, 0, 1);

	change_log_clear(&log);
	position = g_list_store_insert_sorted(sorted, o1, compare_items, NULL);
	assert(position == 0);
	assert_single_change(&log, 0, 0, 1);
	assert_store_object_at(sorted, 0, o1);
	assert_store_object_at(sorted, 1, o0);

	change_log_clear(&log);
	position = g_list_store_insert_sorted(sorted, o2, compare_items, NULL);
	assert(position == 2);
	assert_single_change(&log, 2, 0, 1);
	assert_store_object_at(sorted, 1, o0);
	assert_store_object_at(sorted, 2, o2);

	change_log_clear(&log);
	position = g_list_store_insert_sorted(sorted, o3, compare_items, NULL);
	assert(position == 1);
	assert_single_change(&log, 1, 0, 1);
	assert_store_object_at(sorted, 0, o1);
	assert_store_object_at(sorted, 1, o3);
	assert_store_object_at(sorted, 2, o0);
	assert_store_object_at(sorted, 3, o2);

	g_object_unref(o0);
	g_object_unref(o1);
	g_object_unref(o2);
	g_object_unref(o3);
	g_object_unref(sorted);

	/* Stable sort with duplicate values and user_data direction. */
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	assert(store != NULL);
	attach_log(store, &log);
	TestItem *a = test_item_new(2); /* 2a */
	TestItem *b = test_item_new(1); /* 1a */
	TestItem *c = test_item_new(2); /* 2b */
	TestItem *d = test_item_new(1); /* 1b */
	g_list_store_append(store, a);
	g_list_store_append(store, b);
	g_list_store_append(store, c);
	g_list_store_append(store, d);

	change_log_clear(&log);
	g_list_store_sort(store, compare_items, NULL);
	assert_single_change(&log, 0, 4, 4);
	assert_store_object_at(store, 0, b);
	assert_store_object_at(store, 1, d);
	assert_store_object_at(store, 2, a);
	assert_store_object_at(store, 3, c);

	change_log_clear(&log);
	g_list_store_sort(store, compare_items, GINT_TO_POINTER(-1));
	assert_single_change(&log, 0, 4, 4);
	assert_store_object_at(store, 0, a);
	assert_store_object_at(store, 1, c);
	assert_store_object_at(store, 2, b);
	assert_store_object_at(store, 3, d);

	g_object_unref(a);
	g_object_unref(b);
	g_object_unref(c);
	g_object_unref(d);
	g_object_unref(store);

	/* Sorting an empty store still emits items-changed(0, 0, 0). */
	GListStore *empty = g_list_store_new(TEST_TYPE_ITEM);
	assert(empty != NULL);
	attach_log(empty, &log);
	g_list_store_sort(empty, compare_items, NULL);
	assert_single_change(&log, 0, 0, 0);
	g_object_unref(empty);
}

static gboolean equal_item_value(gconstpointer a, gconstpointer b)
{
	const TestItem *ia = a;
	const TestItem *ib = b;
	if (ib == NULL)
		return FALSE;
	assert(TEST_IS_ITEM((gpointer)ia));
	assert(TEST_IS_ITEM((gpointer)ib));
	return ia->value == ib->value;
}

typedef struct {
	gint target;
	gpointer expected_second;
	gint calls;
} EqualFullData;

static gboolean equal_full_cb(gconstpointer a, gconstpointer b, gpointer user_data)
{
	EqualFullData *data = user_data;
	const TestItem *ia = a;
	data->calls++;
	assert(b == data->expected_second);
	assert(TEST_IS_ITEM((gpointer)ia));
	return ia->value == data->target;
}

static void test_store_find(void)
{
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	assert(store != NULL);
	TestItem *i0 = test_item_new(5);
	TestItem *i1 = test_item_new(7);
	TestItem *i2 = test_item_new(5);
	TestItem *i3 = test_item_new(9);
	g_list_store_append(store, i0);
	g_list_store_append(store, i1);
	g_list_store_append(store, i2);
	g_list_store_append(store, i3);

	guint position = 123;
	assert(g_list_store_find(store, i1, &position) == TRUE);
	assert(position == 1);
	position = 123;
	assert(g_list_store_find(store, i2, &position) == TRUE);
	assert(position == 2);
	position = 123;
	assert(g_list_store_find(store, NULL, &position) == FALSE);
	assert(position == 123);

	TestItem *missing = test_item_new(99);
	position = 77;
	assert(g_list_store_find(store, missing, &position) == FALSE);
	assert(position == 77);
	position = 77;
	assert(g_list_store_find_with_equal_func(store, missing, equal_item_value, &position) ==
	       FALSE);
	assert(position == 77);
	TestItem *query = test_item_new(5);
	position = 77;
	assert(g_list_store_find_with_equal_func(store, query, equal_item_value, &position) ==
	       TRUE);
	assert(position == 0);
	query->value = 7;
	position = 77;
	assert(g_list_store_find_with_equal_func(store, query, equal_item_value, &position) ==
	       TRUE);
	assert(position == 1);
	g_object_unref(query);
	g_object_unref(missing);

	EqualFullData data = { 7, NULL, 0 };
	position = 77;
	assert(g_list_store_find_with_equal_func_full(store, NULL, equal_full_cb, &data,
						      &position) == TRUE);
	assert(position == 1);
	assert(data.calls == 2);

	data.target = 999;
	data.expected_second = NULL;
	data.calls = 0;
	position = 77;
	assert(g_list_store_find_with_equal_func_full(store, NULL, equal_full_cb, &data,
						      &position) == FALSE);
	assert(position == 77);
	assert(data.calls == 4);

	data.target = 9;
	data.expected_second = i3;
	data.calls = 0;
	position = 77;
	assert(g_list_store_find_with_equal_func_full(store, i3, equal_full_cb, &data,
						      &position) == TRUE);
	assert(position == 3);
	assert(data.calls == 4);

	g_object_unref(store);
	g_object_unref(i0);
	g_object_unref(i1);
	g_object_unref(i2);
	g_object_unref(i3);
}

static void test_custom_model_and_properties(void)
{
	item_finalized = 0;
	TestModel *model = g_object_new(TEST_TYPE_MODEL, NULL);
	assert(model != NULL);
	assert(G_IS_LIST_MODEL(model));
	assert(G_IS_OBJECT(model));
	GListModelInterface *iface = G_LIST_MODEL_GET_IFACE(model);
	assert(iface != NULL);
	assert(iface->get_item_type != NULL);
	assert(iface->get_n_items != NULL);
	assert(iface->get_item != NULL);

	ChangeLog log;
	memset(&log, 0, sizeof(log));
	g_signal_connect(model, "items-changed", G_CALLBACK(on_items_changed), &log);
	TestItem *item = test_item_new(123);
	test_model_append(model, item);
	assert_single_event(&log, 0, 0, 1);
	assert(g_list_model_get_item_type(G_LIST_MODEL(model)) == TEST_TYPE_ITEM);
	assert(g_list_model_get_n_items(G_LIST_MODEL(model)) == 1);
	TestItem *got = g_list_model_get_item(G_LIST_MODEL(model), 0);
	assert(got == item && got->value == 123);
	g_object_unref(got);
	assert(g_list_model_get_item(G_LIST_MODEL(model), 1) == NULL);
	assert(g_list_model_get_object(G_LIST_MODEL(model), 1) == NULL);

	GListStore *store = g_list_store_new(G_TYPE_OBJECT);
	assert(store != NULL);
	assert(g_list_model_get_item_type(G_LIST_MODEL(store)) == G_TYPE_OBJECT);
	store_append_new(store, 4);
	GObject *plain = g_object_new(G_TYPE_OBJECT, NULL);
	g_list_store_append(store, plain);
	assert(store_n_items(store) == 2);
	assert(store_value_at(store, 0) == 4);
	assert_store_object_at(store, 1, plain);
	gpointer item0 = g_list_model_get_item(G_LIST_MODEL(store), 0);
	assert(item0 != NULL);
	g_object_unref(item0);
	g_object_unref(plain);

	TestHolder *holder = g_object_new(TEST_TYPE_HOLDER, NULL);
	assert(holder != NULL);
	g_object_set(holder, "model", store, NULL);
	GListModel *bound = NULL;
	g_object_get(holder, "model", &bound, NULL);
	assert(bound == G_LIST_MODEL(store));
	assert(G_IS_LIST_MODEL(bound));
	g_object_unref(bound);
	g_object_unref(holder);

	/* Constructing a store through its item-type property also works. */
	GListStore *constructed = g_object_new(G_TYPE_LIST_STORE, "item-type",
					       TEST_TYPE_ITEM, NULL);
	assert(constructed != NULL);
	assert(g_list_model_get_item_type(G_LIST_MODEL(constructed)) == TEST_TYPE_ITEM);
	g_object_unref(constructed);

	/* Interface item types accept any implementing GObject subclass. */
	GListStore *interface_store = g_list_store_new(G_TYPE_LIST_MODEL);
	assert(interface_store != NULL);
	GListStore *child_store = g_list_store_new(TEST_TYPE_ITEM);
	g_list_store_append(interface_store, child_store);
	assert(store_n_items(interface_store) == 1);
	GObject *child_item = g_list_model_get_object(G_LIST_MODEL(interface_store), 0);
	assert(child_item == G_OBJECT(child_store));
	g_object_unref(child_item);
	g_object_unref(child_store);
	g_object_unref(interface_store);

	g_object_unref(item);
	g_object_unref(store);
	g_object_unref(model);
}

static void test_autoptr(void)
{
	item_finalized = 0;
	{
		g_autoptr(GListStore) store = g_list_store_new(TEST_TYPE_ITEM);
		assert(store != NULL);
		TestItem *item = test_item_new(7);
		g_list_store_append(store, item);
		g_object_unref(item);
		g_autoptr(GListModel) model = G_LIST_MODEL(g_object_ref(store));
		assert(g_list_model_get_n_items(model) == 1);
		assert(item_finalized == 0);
	}
	assert(item_finalized == 1);
}

static gboolean child_wrong_type_insert(gpointer data)
{
	(void)data;
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	if (!store)
		return FALSE;
	GObject *plain = g_object_new(G_TYPE_OBJECT, NULL);
	g_list_store_append(store, plain);
	gboolean ok = store_n_items(store) == 0;
	g_list_store_insert(store, 0, plain);
	ok = ok && store_n_items(store) == 0;
	guint pos = 99;
	ok = ok && !g_list_store_find(store, plain, &pos);
	GListStore *bad = g_list_store_new(G_TYPE_INT);
	ok = ok && bad == NULL;
	GListStore *bad_interface = g_list_store_new(G_TYPE_INTERFACE);
	ok = ok && bad_interface == NULL;
	g_object_unref(plain);
	g_object_unref(store);
	return ok;
}

static gboolean child_null_compare(gpointer data)
{
	(void)data;
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	if (!store)
		return FALSE;
	store_append_new(store, 1);
	store_append_new(store, 2);
	g_list_store_sort(store, NULL, NULL);
	gboolean ok = store_value_at(store, 0) == 1 && store_value_at(store, 1) == 2;
	TestItem *item = test_item_new(3);
	guint pos = g_list_store_insert_sorted(store, item, NULL, NULL);
	ok = ok && pos == 0 && store_n_items(store) == 2;
	g_object_unref(item);
	g_object_unref(store);
	return ok;
}

static gboolean fork_child_quiet(gboolean (*func)(gpointer), gpointer data)
{
	pid_t pid = fork();
	assert(pid >= 0);
	if (pid == 0) {
		int devnull = open("/dev/null", O_WRONLY);
		if (devnull >= 0) {
			dup2(devnull, STDOUT_FILENO);
			dup2(devnull, STDERR_FILENO);
			close(devnull);
		}
		_exit(func(data) ? 0 : 1);
	}
	int status = 0;
	pid_t waited = waitpid(pid, &status, 0);
	assert(waited == pid);
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void test_invalid_arguments(void)
{
	assert(fork_child_quiet(child_wrong_type_insert, NULL));
	assert(fork_child_quiet(child_null_compare, NULL));
}

int main(void)
{
	test_store_basic_and_lifecycle();
	test_store_splice();
	test_store_insert_sorted_and_sort();
	test_store_find();
	test_custom_model_and_properties();
	test_autoptr();
	test_invalid_arguments();
	printf("test-glistmodel: OK\n");
	return 0;
}
