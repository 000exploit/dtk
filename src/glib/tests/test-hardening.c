/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK-only memory-safety/hardening regression test.
 *
 * Exercises invalid arguments, integer overflow paths, refcount guards,
 * GValue type safety, container invariants and lifetime edge cases.  The
 * test intentionally triggers warning paths; it must exit 0 without any
 * memory error under ASan/UBSan.
 */
#include <glib.h>
#include <glib-object.h>
#include <gio/gio.h>

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Allocation overflow                                                 */
/* ------------------------------------------------------------------ */

static void test_alloc_overflow(void)
{
	assert(g_try_malloc_n(G_MAXSIZE / 2, 4) == NULL);
	assert(g_try_malloc0_n(G_MAXSIZE / 2, 4) == NULL);
	gpointer p = g_try_malloc_n(8, 16);
	assert(p != NULL);
	g_free(p);
	assert(g_memdup2(NULL, 16) == NULL);
	assert(g_memdup2("x", 0) == NULL);
	gchar *copy = g_memdup2("abc", 3);
	assert(copy != NULL && memcmp(copy, "abc", 3) == 0);
	g_free(copy);
}

/* ------------------------------------------------------------------ */
/* GArray / GPtrArray / GByteArray / GString constraints               */
/* ------------------------------------------------------------------ */

static void test_arrays(void)
{
	GArray *arr = g_array_new(FALSE, TRUE, sizeof(gint));
	assert(arr != NULL);
	gint vals[5] = { 0, 1, 2, 3, 4 };
	assert(g_array_append_vals(arr, vals, 5) == arr);
	assert(arr->len == 5);

	/* NULL data with len>0 is rejected without changing the array. */
	assert(g_array_append_vals(arr, NULL, 1) == arr);
	assert(arr->len == 5);
	assert(g_array_insert_vals(arr, 99, vals, 1) == arr);
	assert(arr->len == 5);
	assert(g_array_append_vals(NULL, vals, 1) == NULL);

	/* index_ + length overflow must not wrap the clamp. */
	assert(g_array_remove_range(arr, 2, G_MAXUINT) == arr);
	assert(arr->len == 2);
	assert(g_array_remove_range(arr, 3, 1) == arr);
	assert(arr->len == 2);

	assert(g_array_set_size(arr, 4) == arr);
	assert(arr->len == 4);
	assert(g_array_index(arr, gint, 2) == 0);
	assert(g_array_index(arr, gint, 3) == 0);
	assert(g_array_sized_new(FALSE, TRUE, 0, 4) == NULL);

	gint *raw = (gint *)(void *)g_array_free(arr, FALSE);
	assert(raw != NULL && raw[0] == 0 && raw[1] == 1);
	g_free(raw);

	GArray *ar = g_array_new(FALSE, TRUE, sizeof(gint));
	gint v = 7;
	g_array_append_val(ar, v);
	GArray *ar2 = g_array_ref(ar);
	assert(ar2 == ar);
	g_array_unref(ar);
	assert(ar2->len == 1 && ((gint *)ar2->data)[0] == 7);
	g_array_unref(ar2);

	GArray *za = g_array_new(TRUE, TRUE, sizeof(gint));
	for (gint i = 0; i < 3; i++)
		g_array_append_val(za, i);
	assert(za->len == 3 && ((gint *)za->data)[3] == 0);
	g_array_remove_range(za, 1, G_MAXUINT);
	assert(za->len == 1 && ((gint *)za->data)[1] == 0);
	g_array_free(za, TRUE);

	GPtrArray *pa = g_ptr_array_new_with_free_func(g_free);
	g_ptr_array_add(pa, g_strdup("a"));
	g_ptr_array_add(pa, g_strdup("b"));
	g_ptr_array_add(pa, g_strdup("c"));
	g_ptr_array_insert(pa, -1, g_strdup("d"));
	assert(pa->len == 4);
	g_ptr_array_remove_range(pa, 1, G_MAXUINT);
	assert(pa->len == 1);
	assert(strcmp(pa->pdata[0], "a") == 0);
	g_ptr_array_set_size(pa, -1);
	assert(pa->len == 1);
	g_ptr_array_set_size(pa, 3);
	assert(pa->len == 3 && pa->pdata[1] == NULL && pa->pdata[2] == NULL);
	g_ptr_array_add(NULL, NULL);
	assert(g_ptr_array_find(NULL, NULL, NULL) == FALSE);
	g_ptr_array_unref(pa);

	GPtrArray *pr = g_ptr_array_new_with_free_func(g_free);
	g_ptr_array_add(pr, g_strdup("alive"));
	GPtrArray *pr_ref = g_ptr_array_ref(pr);
	assert(pr_ref == pr);
	g_ptr_array_unref(pr);
	assert(pr_ref->len == 1 && strcmp(pr_ref->pdata[0], "alive") == 0);
	g_ptr_array_unref(pr_ref);

	GPtrArray *pe = g_ptr_array_new();
	g_ptr_array_add(pe, (gpointer)1);
	g_ptr_array_add(pe, (gpointer)2);
	g_ptr_array_extend(pe, pe, NULL, NULL);
	assert(pe->len == 4 && pe->pdata[2] == (gpointer)1 && pe->pdata[3] == (gpointer)2);
	g_ptr_array_unref(pe);

	GByteArray *ba = g_byte_array_new();
	const guint8 bytes[] = { 1, 2, 3, 4, 5 };
	g_byte_array_append(ba, bytes, sizeof(bytes));
	assert(ba->len == 5);
	g_byte_array_prepend(ba, bytes, 2);
	assert(ba->len == 7 && ba->data[0] == 1 && ba->data[1] == 2);
	g_byte_array_remove_range(ba, 2, G_MAXUINT);
	assert(ba->len == 2);
	g_byte_array_remove_range(ba, 5, 1);
	assert(ba->len == 2);
	assert(g_byte_array_append(ba, NULL, 1) == ba);
	assert(ba->len == 2);
	g_byte_array_set_size(ba, 4);
	assert(ba->len == 4 && ba->data[2] == 0 && ba->data[3] == 0);
	GByteArray *ba2 = g_byte_array_ref(ba);
	g_byte_array_unref(ba);
	assert(ba2->len == 4);
	g_byte_array_unref(ba2);
}

static void test_gstring(void)
{
	GString *s = g_string_new("hello");
	assert(s != NULL && s->len == 5 && s->str[s->len] == '\0');
	g_string_append(s, s->str);
	assert(s->len == 10 && strcmp(s->str, "hellohello") == 0);
	g_string_append_len(s, s->str, 5);
	assert(s->len == 15 && s->str[s->len] == '\0');
	g_string_insert(s, 0, s->str);
	assert(s->len == 30 && s->str[s->len] == '\0');
	assert(strncmp(s->str, "hello", 5) == 0);
	g_string_assign(s, s->str);
	assert(s->len == 30);

	gsize len_before = s->len;
	assert(g_string_set_size(s, G_MAXSIZE) == s);
	assert(s->len == len_before);
	assert(g_string_append_len(s, NULL, 4) == s);
	assert(g_string_append(NULL, "x") == NULL);
	assert(g_string_insert(NULL, 0, "x") == NULL);

	assert(g_string_set_size(s, 100) == s);
	assert(s->len == 100 && s->str[100] == '\0' && s->str[50] == '\0');
	assert(g_string_truncate(s, 5) == s);
	assert(s->len == 5 && strcmp(s->str, "hello") == 0);
	assert(g_string_erase(s, 1, G_MAXSSIZE) == s);
	assert(s->len == 1 && strcmp(s->str, "h") == 0);
	assert(g_string_erase(s, -1, 1) == s);
	assert(g_string_erase(s, 99, 1) == s);
	assert(s->len == 1);
	g_string_insert(s, -1, "i");
	assert(strcmp(s->str, "hi") == 0);
	g_string_prepend_c(s, '!');
	assert(strcmp(s->str, "!hi") == 0);
	g_string_printf(s, "%d-%s", 42, "ok");
	assert(strcmp(s->str, "42-ok") == 0);
	g_string_ascii_up(s);
	assert(strcmp(s->str, "42-OK") == 0);
	g_string_ascii_down(s);
	assert(strcmp(s->str, "42-ok") == 0);
	gchar *out = g_string_free(s, FALSE);
	assert(out != NULL && strcmp(out, "42-ok") == 0);
	g_free(out);
	assert(g_string_free(NULL, TRUE) == NULL);

	GString *nl = g_string_new_len(NULL, 5);
	assert(nl != NULL && nl->len == 0 && nl->str[0] == '\0');
	g_string_free(nl, TRUE);
	GString *sm = g_string_sized_new(0);
	g_string_append_c(sm, 'x');
	assert(sm->len == 1 && sm->str[1] == '\0');
	g_string_free(sm, TRUE);
}

/* ------------------------------------------------------------------ */
/* GBytes                                                              */
/* ------------------------------------------------------------------ */

static void test_bytes(void)
{
	assert(g_bytes_new(NULL, 5) == NULL);
	assert(g_bytes_new_take(NULL, 5) == NULL);
	assert(g_bytes_new_static(NULL, 5) == NULL);
	assert(g_bytes_new_with_free_func(NULL, 5, g_free, NULL) == NULL);
	assert(g_bytes_ref(NULL) == NULL);
	g_bytes_unref(NULL);

	GBytes *e1 = g_bytes_new(NULL, 0);
	GBytes *e2 = g_bytes_new(NULL, 0);
	assert(e1 && e2);
	assert(g_bytes_get_size(e1) == 0);
	assert(g_bytes_get_data(e1, NULL) == NULL);
	assert(g_bytes_equal(e1, e2));
	assert(g_bytes_hash(e1) == g_bytes_hash(e2));
	assert(g_bytes_compare(e1, e2) == 0);
	g_bytes_unref(e1);
	g_bytes_unref(e2);
	assert(g_bytes_hash(NULL) == 0);

	GBytes *b = g_bytes_new("abcdef", 6);
	assert(b != NULL);
	GBytes *sub = g_bytes_new_from_bytes(b, 2, G_MAXSIZE);
	gsize sub_len = 0;
	const guint8 *sub_data = g_bytes_get_data(sub, &sub_len);
	assert(sub_len == 4 && sub_data != NULL && memcmp(sub_data, "cdef", 4) == 0);
	GBytes *bad = g_bytes_new_from_bytes(b, 99, 1);
	assert(g_bytes_get_size(bad) == 0);
	g_bytes_unref(bad);
	GBytes *r = g_bytes_ref(b);
	g_bytes_unref(b);
	assert(g_bytes_get_size(r) == 6);
	g_bytes_unref(r);
	g_bytes_unref(sub);
}

/* ------------------------------------------------------------------ */
/* Lists / queue NULL safety                                           */
/* ------------------------------------------------------------------ */

static void test_lists_queue(void)
{
	assert(g_list_nth(NULL, 5) == NULL);
	assert(g_list_nth_data(NULL, 0) == NULL);
	assert(g_slist_nth(NULL, 3) == NULL);
	GQueue *q = g_queue_new();
	assert(g_queue_is_empty(q));
	assert(g_queue_pop_head(q) == NULL && g_queue_pop_tail(q) == NULL);
	assert(g_queue_peek_head(q) == NULL && g_queue_peek_tail(q) == NULL);
	assert(g_queue_peek_nth(q, 10) == NULL);
	g_queue_push_head(q, (gpointer)1);
	g_queue_push_tail(q, (gpointer)2);
	assert(g_queue_get_length(q) == 2);
	assert(g_queue_pop_tail(q) == (gpointer)2);
	assert(g_queue_pop_head(q) == (gpointer)1);
	assert(g_queue_is_empty(q));
	g_queue_clear(q);
	g_queue_reverse(q);
	g_queue_foreach(q, NULL, NULL);
	g_queue_free(q);
	g_queue_clear(NULL);
	g_queue_free(NULL);
	g_queue_free_full(NULL, g_free);
	assert(g_queue_is_empty(NULL));
	assert(g_queue_get_length(NULL) == 0);
	assert(g_queue_find(NULL, NULL) == NULL);
	g_queue_push_head(NULL, NULL);
	g_queue_push_tail(NULL, NULL);
	assert(g_queue_pop_head(NULL) == NULL);
}

/* ------------------------------------------------------------------ */
/* GHashTable                                                          */
/* ------------------------------------------------------------------ */

static guint hash_calls;
static guint counted_hash(gconstpointer v)
{
	hash_calls++;
	return g_str_hash(v);
}

static gint key_destroy_count, value_destroy_count;
static void counting_free_key(gpointer p)
{
	key_destroy_count++;
	g_free(p);
}
static void counting_free_value(gpointer p)
{
	value_destroy_count++;
	g_free(p);
}

typedef struct {
	GHashTable *table;
	gint seen;
} ForeachCtx;

static void remove_current_cb(gpointer key, gpointer value, gpointer data)
{
	(void)value;
	ForeachCtx *ctx = data;
	ctx->seen++;
	g_hash_table_remove(ctx->table, key);
}

static gboolean remove_all_cb(gpointer key, gpointer value, gpointer data)
{
	(void)key;
	(void)value;
	(void)data;
	return TRUE;
}

static void test_hash_table(void)
{
	assert(!g_hash_table_insert(NULL, "k", "v"));
	assert(g_hash_table_lookup(NULL, "k") == NULL);
	assert(!g_hash_table_remove(NULL, "k"));
	assert(!g_hash_table_contains(NULL, "k"));
	assert(g_hash_table_size(NULL) == 0);
	g_hash_table_foreach(NULL, NULL, NULL);
	g_hash_table_remove_all(NULL);
	g_hash_table_destroy(NULL);

	GHashTable *ht = g_hash_table_new(counted_hash, g_str_equal);
	hash_calls = 0;
	g_hash_table_insert(ht, "one", "1");
	g_hash_table_insert(ht, "two", "2");
	g_hash_table_insert(ht, "three", "3");
	hash_calls = 0;
	assert(strcmp(g_hash_table_lookup(ht, "two"), "2") == 0);
	assert(hash_calls == 1);
	hash_calls = 0;
	g_hash_table_insert(ht, "four", "4");
	assert(hash_calls == 1);
	hash_calls = 0;
	assert(g_hash_table_contains(ht, "three"));
	assert(hash_calls == 1);
	hash_calls = 0;
	assert(g_hash_table_remove(ht, "one"));
	assert(hash_calls == 1);
	g_hash_table_destroy(ht);

	/* Self-removal from foreach must not touch freed keys afterwards. */
	key_destroy_count = value_destroy_count = 0;
	ht = g_hash_table_new_full(g_str_hash, g_str_equal, counting_free_key,
				   counting_free_value);
	for (gint i = 0; i < 8; i++) {
		gchar kb[16], vb[16];
		snprintf(kb, sizeof(kb), "k%d", i);
		snprintf(vb, sizeof(vb), "v%d", i);
		assert(g_hash_table_insert(ht, g_strdup(kb), g_strdup(vb)));
	}
	ForeachCtx fctx = { ht, 0 };
	g_hash_table_foreach(ht, remove_current_cb, &fctx);
	assert(fctx.seen == 8);
	assert(g_hash_table_size(ht) == 0);
	assert(key_destroy_count == 8 && value_destroy_count == 8);
	g_hash_table_destroy(ht);
	assert(key_destroy_count == 8 && value_destroy_count == 8);

	/* Replace with the same key/value pointer must not destroy live data. */
	key_destroy_count = value_destroy_count = 0;
	ht = g_hash_table_new_full(g_direct_hash, g_direct_equal, counting_free_key,
				   counting_free_value);
	gpointer k = g_malloc(8);
	gpointer v1 = g_malloc(8);
	gpointer v2 = g_malloc(8);
	assert(g_hash_table_insert(ht, k, v1));
	assert(!g_hash_table_replace(ht, k, v2));
	assert(key_destroy_count == 0 && value_destroy_count == 1);
	g_hash_table_destroy(ht);
	assert(key_destroy_count == 1 && value_destroy_count == 2);

	/* foreach_remove */
	ht = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	for (gint i = 0; i < 5; i++) {
		gchar kb[16];
		snprintf(kb, sizeof(kb), "r%d", i);
		g_hash_table_insert(ht, g_strdup(kb), g_strdup("v"));
	}
	assert(g_hash_table_foreach_remove(ht, remove_all_cb, NULL) == 5);
	assert(g_hash_table_size(ht) == 0);
	g_hash_table_destroy(ht);

	/* Iterator invalidation and remove/steal before next. */
	ht = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	g_hash_table_insert(ht, g_strdup("a"), g_strdup("1"));
	g_hash_table_insert(ht, g_strdup("b"), g_strdup("2"));
	GHashTableIter it;
	g_hash_table_iter_init(&it, ht);
	g_hash_table_iter_remove(&it);
	g_hash_table_iter_steal(&it);
	assert(g_hash_table_iter_next(&it, NULL, NULL));
	g_hash_table_insert(ht, g_strdup("c"), g_strdup("3"));
	assert(!g_hash_table_iter_next(&it, NULL, NULL));
	g_hash_table_iter_init(&it, ht);
	gint removed = 0;
	gpointer key, value;
	while (g_hash_table_iter_next(&it, &key, &value)) {
		assert(key != NULL && value != NULL);
		removed++;
		g_hash_table_iter_remove(&it);
		g_hash_table_iter_remove(&it);
	}
	assert(removed == 3);
	assert(g_hash_table_size(ht) == 0);
	g_hash_table_destroy(ht);

	/* Refcounted lifetime */
	key_destroy_count = value_destroy_count = 0;
	ht = g_hash_table_new_full(g_str_hash, g_str_equal, counting_free_key,
				   counting_free_value);
	g_hash_table_insert(ht, g_strdup("x"), g_strdup("y"));
	GHashTable *ht_ref = g_hash_table_ref(ht);
	assert(ht_ref == ht);
	g_hash_table_unref(ht);
	assert(g_hash_table_size(ht_ref) == 1);
	assert(key_destroy_count == 0 && value_destroy_count == 0);
	g_hash_table_unref(ht_ref);
	assert(key_destroy_count == 1 && value_destroy_count == 1);
}

/* ------------------------------------------------------------------ */
/* GObject refcounts, weak refs, signals                               */
/* ------------------------------------------------------------------ */

static gint weak_notify_count;
static void weak_notify_cb(gpointer data, GObject *where)
{
	(void)data;
	(void)where;
	weak_notify_count++;
}

static void test_object_refcounts(void)
{
	GObject *o = g_object_new(G_TYPE_OBJECT, NULL);
	assert(o != NULL);
	guint zero = 0;
	o->ref_count = zero;
	assert(g_object_ref(o) == o);
	assert(o->ref_count == 0);
	g_object_unref(o); /* warns, must not free */
	assert(o->ref_count == 0);
	assert(g_object_ref_sink(o) == o);
	assert(o->ref_count == 0);
	g_object_force_floating(o);
	assert(o->ref_count == 0);

	o->ref_count = 0x7fffffffu;
	assert(g_object_ref(o) == o);
	assert(o->ref_count == 0x7fffffffu);
	assert(g_object_ref_sink(o) == o);
	assert(o->ref_count == 0x7fffffffu);
	o->ref_count = 1;
	g_object_unref(o);

	GObject *u = g_object_new(G_TYPE_INITIALLY_UNOWNED, NULL);
	assert(g_object_is_floating(u));
	assert(g_object_ref_sink(u) == u);
	assert(!g_object_is_floating(u));
	assert((u->ref_count & 0x7fffffffu) == 1);
	assert(g_object_ref_sink(u) == u);
	assert((u->ref_count & 0x7fffffffu) == 2);
	g_object_force_floating(u);
	assert(g_object_is_floating(u));
	g_object_ref_sink(u);
	assert(!g_object_is_floating(u));
	assert((u->ref_count & 0x7fffffffu) == 2);
	g_object_unref(u);
	g_object_unref(u);

	/* Weak refs: more than the old fixed 16-callback buffer. */
	weak_notify_count = 0;
	GObject *w = g_object_new(G_TYPE_OBJECT, NULL);
	for (gint i = 0; i < 20; i++)
		g_object_weak_ref(w, weak_notify_cb, NULL);
	gpointer wp = w;
	g_object_add_weak_pointer(w, &wp);
	GWeakRef wr;
	g_weak_ref_init(&wr, w);
	GObject *got = g_weak_ref_get(&wr);
	assert(got == w);
	g_object_unref(got);
	g_object_weak_unref(w, weak_notify_cb, NULL);
	g_object_weak_unref(w, weak_notify_cb, NULL);
	g_object_weak_unref(w, weak_notify_cb, (gpointer)&w); /* non-matching no-op */
	assert(weak_notify_count == 0);
	g_object_unref(w);
	assert(weak_notify_count == 18);
	assert(wp == NULL);
	assert(g_weak_ref_get(&wr) == NULL);
	g_weak_ref_clear(&wr);
	g_weak_ref_clear(&wr);
}

static guint sig_cb1_count, sig_cb2_count;
static gulong sig_id1, sig_id2;

static void sig_cb1(GObject *obj, gpointer data)
{
	(void)data;
	sig_cb1_count++;
	if (sig_id2) {
		gulong id = sig_id2;
		sig_id2 = 0;
		g_signal_handler_disconnect(obj, id);
	}
	if (sig_id1) {
		gulong id = sig_id1;
		sig_id1 = 0;
		g_signal_handler_disconnect(obj, id);
	}
}

static void sig_cb2(GObject *obj, gpointer data)
{
	(void)obj;
	(void)data;
	sig_cb2_count++;
}

static GObject *emitter_global;
static gint emitter_finalized;
static void emitter_weak_notify(gpointer data, GObject *where)
{
	(void)data;
	(void)where;
	emitter_finalized++;
}

static void unref_self_cb(GObject *obj, gpointer data)
{
	(void)obj;
	(void)data;
	GObject *target = emitter_global;
	emitter_global = NULL;
	if (target)
		g_object_unref(target);
}

static void test_signals(void)
{
	guint sig = g_signal_new("hardening-test-signal", G_TYPE_OBJECT,
				 G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
				 G_TYPE_NONE, 0);
	assert(sig != 0);
	GObject *o = g_object_new(G_TYPE_OBJECT, NULL);
	sig_cb1_count = sig_cb2_count = 0;
	sig_id1 = g_signal_connect(o, "hardening-test-signal", G_CALLBACK(sig_cb1), NULL);
	sig_id2 = g_signal_connect_data(o, "hardening-test-signal", G_CALLBACK(sig_cb2),
					NULL, NULL, G_CONNECT_AFTER);
	assert(sig_id1 && sig_id2);
	g_signal_emit_by_name(o, "hardening-test-signal");
	assert(sig_cb1_count == 1);
	assert(sig_cb2_count == 0);
	assert(!g_signal_handler_is_connected(o, sig_id1));
	assert(!g_signal_handler_is_connected(o, sig_id2));
	g_signal_handler_disconnect(o, sig_id1); /* double disconnect no-op */
	g_signal_handler_disconnect(o, 0);
	g_signal_emit_by_name(o, "hardening-test-signal");
	assert(sig_cb1_count == 1 && sig_cb2_count == 0);
	g_signal_emit(NULL, 0, 0);
	g_signal_emit_by_name(o, "no-such-signal");
	g_object_unref(o);

	/* Emission holds a reference: callback may drop the caller's ref. */
	emitter_finalized = 0;
	GObject *em = g_object_new(G_TYPE_OBJECT, NULL);
	g_object_weak_ref(em, emitter_weak_notify, NULL);
	emitter_global = em;
	g_signal_connect(em, "hardening-test-signal", G_CALLBACK(unref_self_cb), NULL);
	g_signal_emit_by_name(em, "hardening-test-signal");
	assert(emitter_global == NULL);
	assert(emitter_finalized == 1);

	assert(g_signal_is_valid_name("ok-name"));
	assert(!g_signal_is_valid_name("bad name"));
	assert(g_signal_lookup("hardening-test-signal", G_TYPE_OBJECT) == sig);
}

/* ------------------------------------------------------------------ */
/* GValue / GParamSpec                                                 */
/* ------------------------------------------------------------------ */

static void test_gvalue(void)
{
	GValue bad = G_VALUE_INIT;
	assert(g_value_init(&bad, (GType)0) == &bad && bad.g_type == 0);
	assert(g_value_init(&bad, (GType)123456789) == &bad && bad.g_type == 0);
	assert(g_value_init(&bad, G_TYPE_NONE) == &bad && bad.g_type == 0);
	assert(g_value_init(&bad, G_TYPE_INTERFACE) == &bad && bad.g_type == 0);
	assert(g_value_init(NULL, G_TYPE_INT) == NULL);
	g_value_unset(NULL);
	g_value_reset(NULL);

	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_STRING);
	g_value_set_string(&v, "kept");
	assert(g_value_init(&v, G_TYPE_INT) == &v);
	assert(v.g_type == G_TYPE_STRING);
	assert(strcmp(g_value_get_string(&v), "kept") == 0);
	g_value_set_int(&v, 9);
	assert(v.g_type == G_TYPE_STRING);
	assert(strcmp(g_value_get_string(&v), "kept") == 0);
	assert(g_value_get_int(&v) == 0);
	const gchar *self = g_value_get_string(&v);
	g_value_set_string(&v, self);
	assert(strcmp(g_value_get_string(&v), "kept") == 0);
	g_value_reset(&v);
	assert(v.g_type == G_TYPE_STRING && g_value_get_string(&v) == NULL);
	g_value_set_string(&v, "again");
	g_value_unset(&v);
	g_value_unset(&v); /* double unset safe */

	GValue iv = G_VALUE_INIT;
	g_value_init(&iv, G_TYPE_INT);
	g_value_set_int(&iv, 42);
	g_value_set_string(&iv, "bad");
	assert(iv.g_type == G_TYPE_INT && g_value_get_int(&iv) == 42);
	g_value_unset(&iv);

	GValue src = G_VALUE_INIT, dst = G_VALUE_INIT;
	g_value_init(&src, G_TYPE_STRING);
	g_value_set_string(&src, "copy");
	g_value_copy(&src, &dst);
	assert(dst.g_type == G_TYPE_STRING && strcmp(g_value_get_string(&dst), "copy") == 0);
	g_value_copy(&src, &src); /* self copy */
	g_value_unset(&dst);
	GValue bad_copy = G_VALUE_INIT;
	g_value_init(&bad_copy, G_TYPE_INT);
	g_value_set_int(&bad_copy, 7);
	g_value_copy(&src, &bad_copy);
	assert(bad_copy.g_type == G_TYPE_INT && g_value_get_int(&bad_copy) == 7);
	g_value_unset(&bad_copy);

	/* Transform checks */
	GValue num = G_VALUE_INIT, out_i = G_VALUE_INIT, out_s = G_VALUE_INIT;
	g_value_init(&num, G_TYPE_STRING);
	g_value_set_string(&num, "42");
	g_value_init(&out_i, G_TYPE_INT);
	assert(g_value_transform(&num, &out_i));
	assert(g_value_get_int(&out_i) == 42);
	g_value_init(&out_s, G_TYPE_STRING);
	g_value_set_string(&out_i, "x"); /* wrong type */
	assert(g_value_transform(&out_i, &out_s));
	assert(strcmp(g_value_get_string(&out_s), "42") == 0);
	GValue uninit = G_VALUE_INIT;
	assert(!g_value_transform(&out_i, &uninit));
	g_value_unset(&uninit);
	g_value_unset(&num);
	g_value_unset(&out_i);
	g_value_unset(&out_s);
	g_value_unset(&src);

	/* Object values: wrong setters leave value intact, refs balanced. */
	GObject *o = g_object_new(G_TYPE_OBJECT, NULL);
	guint base = o->ref_count & 0x7fffffffu;
	GValue ov = G_VALUE_INIT, ov2 = G_VALUE_INIT;
	g_value_init(&ov, G_TYPE_OBJECT);
	g_value_set_object(&ov, o);
	assert((o->ref_count & 0x7fffffffu) == base + 1);
	g_value_set_object(&ov, o); /* self assignment */
	assert((o->ref_count & 0x7fffffffu) == base + 1);
	g_value_set_string(&ov, "wrong");
	g_value_set_int(&ov, 3);
	assert(g_value_get_object(&ov) == o);
	assert((o->ref_count & 0x7fffffffu) == base + 1);
	g_value_init(&ov2, G_TYPE_OBJECT);
	g_value_copy(&ov, &ov2);
	assert((o->ref_count & 0x7fffffffu) == base + 2);
	g_value_copy(&ov2, &ov2);
	assert((o->ref_count & 0x7fffffffu) == base + 2);
	g_value_unset(&ov);
	assert((o->ref_count & 0x7fffffffu) == base + 1);
	g_value_unset(&ov2);
	assert((o->ref_count & 0x7fffffffu) == base);
	g_value_unset(&ov2);
	g_object_unref(o);

	/* Interface-typed object value is refcounted like an object. */
	GSimpleActionGroup *grp = g_simple_action_group_new();
	guint gbase = G_OBJECT(grp)->ref_count & 0x7fffffffu;
	GValue ifv = G_VALUE_INIT;
	assert(g_value_init(&ifv, G_TYPE_ACTION_GROUP) == &ifv);
	g_value_set_object(&ifv, grp);
	assert((G_OBJECT(grp)->ref_count & 0x7fffffffu) == gbase + 1);
	g_value_set_int(&ifv, 1);
	assert(g_value_get_object(&ifv) == grp);
	g_value_unset(&ifv);
	assert((G_OBJECT(grp)->ref_count & 0x7fffffffu) == gbase);
	g_object_unref(grp);

	/* Variant boxed value */
	GVariant *var = g_variant_new_string("boxed");
	g_variant_ref_sink(var);
	GValue bv = G_VALUE_INIT;
	assert(g_value_init(&bv, G_TYPE_VARIANT) == &bv);
	g_value_set_boxed(&bv, var);
	g_variant_unref(var); /* value now holds the only ref */
	g_value_set_boxed(&bv, var); /* borrowed self-assignment */
	g_value_set_int(&bv, 1); /* wrong type leaves variant intact */
	gpointer got_boxed = g_value_get_boxed(&bv);
	assert(got_boxed != NULL);
	assert(strcmp(g_variant_get_string(got_boxed, NULL), "boxed") == 0);
	g_value_unset(&bv);

	/* GParamSpec refcounts and defaults */
	key_destroy_count = 0;
	GParamSpec *ps = g_param_spec_int("hardening-p", "P", "P", 0, 10, 5,
					  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	assert(ps != NULL && ps->_ref_count == 1 && ps->_floating);
	assert(g_param_spec_ref_sink(ps) == ps);
	assert(ps->_ref_count == 1 && !ps->_floating);
	assert(g_param_spec_ref(ps) == ps);
	assert(ps->_ref_count == 2);
	g_param_spec_unref(ps);
	assert(ps->_ref_count == 1);
	GValue pv = G_VALUE_INIT;
	g_value_init(&pv, G_TYPE_INT);
	g_value_set_int(&pv, 99);
	assert(!g_param_value_defaults(ps, &pv));
	assert(g_param_value_validate(ps, &pv));
	assert(g_value_get_int(&pv) == 10);
	g_value_unset(&pv);
	g_value_init(&pv, G_TYPE_INT);
	g_value_set_int(&pv, 5);
	assert(g_param_value_defaults(ps, &pv));
	g_value_unset(&pv);
	g_param_spec_unref(ps);

	GParamSpec *pss = g_param_spec_string("hardening-s", "S", "S", "default",
					      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	GParamSpec *pss_ref = g_param_spec_ref_sink(pss);
	assert(pss_ref == pss && !pss->_floating);
	g_param_spec_unref(pss);
}

/* ------------------------------------------------------------------ */
/* GType private alignment / invalid type safety                       */
/* ------------------------------------------------------------------ */

typedef struct { GObject parent_instance; } HardeningPrivObj;
typedef struct { GObjectClass parent_class; } HardeningPrivObjClass;

static void test_gtype(void)
{
	GType bogus = (GType)0x123456789ULL;
	assert(g_type_name(bogus) == NULL);
	assert(g_type_fundamental(bogus) == 0);
	assert(!g_type_is_a(bogus, G_TYPE_OBJECT));
	assert(!g_type_check_is_value_type(bogus));
	GTypeQuery q;
	g_type_query(bogus, &q);
	assert(q.type == 0);
	g_type_query(G_TYPE_INT, NULL);

	GType t = g_type_register_static_simple(G_TYPE_OBJECT, "HardeningPrivType",
						sizeof(HardeningPrivObjClass), NULL,
						sizeof(HardeningPrivObj), NULL, 0);
	assert(t != 0);
	gint off = g_type_add_instance_private(t, sizeof(double));
	assert(off > 0);
	gsize align = G_ALIGNOF(max_align_t);
	if (align < sizeof(gpointer))
		align = sizeof(gpointer);
	assert(((gsize)off) % align == 0);
	assert(g_type_add_instance_private(t, G_MAXSIZE) == 0);
	GObject *obj = g_object_new(t, NULL);
	assert(obj != NULL);
	double *priv = g_type_instance_get_private((GTypeInstance *)obj, t);
	assert(priv != NULL);
	assert(((uintptr_t)priv % align) == 0);
	*priv = 3.5;
	assert(*priv == 3.5);
	assert(g_type_instance_get_private(NULL, t) == NULL);
	g_object_unref(obj);
}

/* ------------------------------------------------------------------ */
/* GIO streams, GTask, sockets, actions, main context                  */
/* ------------------------------------------------------------------ */

typedef struct {
	gint result;
	gboolean called;
	GError *error;
} TaskCtx;

static void task_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	(void)source;
	TaskCtx *ctx = data;
	ctx->called = TRUE;
	ctx->result = g_task_propagate_int(G_TASK(res), &ctx->error);
}

static gint cancel_hook_count;
static void cancel_hook(gpointer data)
{
	(*((gint *)data))++;
}

static void test_gio(void)
{
	GError *err = NULL;
	GInputStream *mis = g_memory_input_stream_new_from_data("abcdef", 6, NULL);
	assert(mis != NULL);
	assert(g_input_stream_read(mis, NULL, 0, NULL, &err) == 0);
	assert(err == NULL);
	assert(g_input_stream_read(mis, NULL, 4, NULL, &err) == -1);
	assert(err != NULL && err->code == G_IO_ERROR_INVALID_ARGUMENT);
	g_clear_error(&err);
	gchar buf[8] = { 0 };
	assert(g_input_stream_read(mis, buf, 4, NULL, &err) == 4);
	assert(err == NULL && memcmp(buf, "abcd", 4) == 0);
	assert(g_input_stream_read_all(mis, NULL, 0, NULL, NULL, NULL));
	assert(g_input_stream_close(mis, NULL, &err));
	g_object_unref(mis);

	GOutputStream *mos = g_memory_output_stream_new_resizable();
	assert(mos != NULL);
	assert(g_output_stream_write(mos, NULL, 0, NULL, &err) == 0);
	assert(err == NULL);
	assert(g_output_stream_write(mos, NULL, 4, NULL, &err) == -1);
	assert(err != NULL);
	g_clear_error(&err);
	assert(g_output_stream_write(mos, "xyz", 3, NULL, &err) == 3);
	assert(err == NULL);
	GBytes *mb = g_memory_output_stream_steal_as_bytes((GMemoryOutputStream *)mos);
	assert(mb != NULL);
	gsize mlen = 0;
	const gchar *md = g_bytes_get_data(mb, &mlen);
	assert(mlen == 3 && memcmp(md, "xyz", 3) == 0);
	g_bytes_unref(mb);
	g_object_unref(mos);

	guint8 small[2];
	GOutputStream *fixed = g_memory_output_stream_new(small, sizeof(small), NULL, NULL);
	assert(fixed != NULL);
	assert(g_output_stream_write(fixed, "abcd", 4, NULL, &err) == -1);
	assert(err != NULL);
	g_clear_error(&err);
	assert(g_output_stream_write(fixed, "ab", 2, NULL, &err) == 2);
	assert(small[0] == 'a' && small[1] == 'b');
	g_object_unref(fixed);

	/* GTask + cancellation */
	GCancellable *c = g_cancellable_new();
	cancel_hook_count = 0;
	gulong cid = g_cancellable_connect(c, G_CALLBACK(cancel_hook), &cancel_hook_count, NULL);
	assert(cid != 0);
	g_cancellable_cancel(c);
	assert(g_cancellable_is_cancelled(c));
	assert(cancel_hook_count == 1);
	g_cancellable_cancel(c);
	assert(cancel_hook_count == 1);
	g_cancellable_disconnect(c, cid);
	g_cancellable_reset(c);
	assert(!g_cancellable_is_cancelled(c));
	g_cancellable_cancel(c);
	gulong immediate = g_cancellable_connect(c, G_CALLBACK(cancel_hook), &cancel_hook_count, NULL);
	assert(immediate == 0 && cancel_hook_count == 2);
	g_object_unref(c);

	TaskCtx tctx = { 0, FALSE, NULL };
	GTask *task = g_task_new(NULL, NULL, task_cb, &tctx);
	assert(task != NULL && g_task_is_valid(task, NULL));
	assert(!g_task_is_valid(NULL, NULL));
	g_task_return_int(task, 42);
	gint guard = 0;
	while (!tctx.called && guard++ < 100) {
		if (!g_main_context_iteration(NULL, TRUE))
			break;
	}
	assert(tctx.called);
	assert(tctx.result == 42 && tctx.error == NULL);
	g_clear_error(&tctx.error);

	/* Socket address bounds */
	GSocketAddress *ua = g_unix_socket_address_new("/tmp/dtk-hardening.sock");
	assert(ua != NULL);
	assert(g_socket_address_get_family(ua) == G_SOCKET_FAMILY_UNIX);
	assert(g_socket_address_get_native_size(ua) > 0);
	guint8 native[128];
	assert(g_socket_address_to_native(ua, native, sizeof(native), &err));
	assert(err == NULL);
	guint8 tiny[4];
	assert(!g_socket_address_to_native(ua, tiny, sizeof(tiny), &err));
	assert(err != NULL);
	g_clear_error(&err);
	assert(!g_socket_address_to_native(ua, NULL, 0, &err));
	assert(err != NULL);
	g_clear_error(&err);
	g_object_unref(ua);

	gchar longpath[300];
	memset(longpath, 'a', sizeof(longpath) - 1);
	longpath[0] = '/';
	longpath[sizeof(longpath) - 1] = '\0';
	GSocketAddress *ula = g_unix_socket_address_new(longpath);
	assert(ula != NULL);
	guint8 big[1024];
	assert(!g_socket_address_to_native(ula, big, sizeof(big), &err));
	assert(err != NULL);
	g_clear_error(&err);
	g_object_unref(ula);
	GSocketAddress *uab = g_unix_socket_address_new_with_type(
		longpath, 250, G_UNIX_SOCKET_ADDRESS_ABSTRACT);
	assert(uab != NULL);
	assert(!g_socket_address_to_native(uab, big, sizeof(big), &err));
	assert(err != NULL);
	g_clear_error(&err);
	g_object_unref(uab);

	GInetAddress *ia = g_inet_address_new_from_string("127.0.0.1");
	assert(ia != NULL);
	GInetSocketAddress *isa = (GInetSocketAddress *)g_inet_socket_address_new(ia, 8080);
	assert(isa != NULL);
	assert(g_socket_address_to_native((GSocketAddress *)isa, native, sizeof(native), &err));
	guint8 tin[2];
	assert(!g_socket_address_to_native((GSocketAddress *)isa, tin, sizeof(tin), &err));
	assert(err != NULL);
	g_clear_error(&err);
	g_object_unref(isa);
	g_object_unref(ia);

	assert(g_inet_address_new_from_bytes(NULL, G_SOCKET_FAMILY_IPV4) == NULL);
	assert(g_inet_socket_address_new(NULL, 0) == NULL);
	assert(g_unix_socket_address_new(NULL) == NULL);
	assert(g_socket_address_new_from_native(NULL, 0) == NULL);
	guint8 tiny_sa[1] = { 0 };
	assert(g_socket_address_new_from_native(tiny_sa, sizeof(tiny_sa)) == NULL);
	assert(g_socket_new_from_fd(-1, &err) == NULL);
	assert(err != NULL);
	g_clear_error(&err);
	assert(g_socket_new(G_SOCKET_FAMILY_INVALID, G_SOCKET_TYPE_STREAM,
			   G_SOCKET_PROTOCOL_DEFAULT, &err) == NULL);
	assert(err != NULL);
	g_clear_error(&err);

	/* Malformed URI decoding must not read past NUL. */
	GFile *gf = g_file_new_for_uri("file:///tmp/%");
	assert(gf != NULL);
	gchar *gpath = g_file_get_path(gf);
	assert(gpath != NULL && strcmp(gpath, "/tmp/%") == 0);
	g_free(gpath);
	g_object_unref(gf);
	assert(g_file_new_for_uri("file://") == NULL);

	/* GSimpleAction state-hint self assignment */
	GSimpleAction *act = g_simple_action_new_stateful("hardening-act", NULL, NULL);
	assert(act != NULL);
	GVariant *hint = g_variant_new_string("hint");
	g_simple_action_set_state_hint(act, hint);
	g_simple_action_set_state_hint(act, hint);
	GVariant *hgot = g_action_get_state_hint(G_ACTION(act));
	assert(hgot != NULL);
	assert(strcmp(g_variant_get_string(hgot, NULL), "hint") == 0);
	g_variant_unref(hgot);
	g_object_unref(act);

	/* Main context / source refcounts and fd tag lifetime */
	GMainContext *ctx = g_main_context_new();
	assert(ctx != NULL);
	int pfd[2];
	assert(pipe(pfd) == 0);
	GSource *src = g_source_new(NULL, sizeof(GSource));
	assert(src != NULL);
	gpointer tag = g_source_add_unix_fd(src, pfd[0], G_IO_IN);
	assert(tag != NULL);
	assert(g_source_add_unix_fd(src, -1, G_IO_IN) == NULL);
	gpointer tag2 = g_source_add_unix_fd(src, pfd[1], G_IO_OUT);
	assert(tag2 != NULL);
	g_source_modify_unix_fd(src, tag, G_IO_IN);
	g_source_remove_unix_fd(src, tag);
	g_source_remove_unix_fd(src, tag); /* double remove safe */
	assert(g_source_query_unix_fd(src, tag) == 0);
	g_source_modify_unix_fd(src, tag, G_IO_OUT); /* removed tag ignored */
	guint sid = g_source_attach(src, ctx);
	assert(sid != 0);
	GSource *sref = g_source_ref(src);
	assert(sref == src);
	g_source_unref(src);
	g_source_destroy(src);
	g_source_destroy(src);
	g_source_remove_unix_fd(src, tag2);
	g_source_unref(sref);
	g_source_add_poll(NULL, NULL);
	g_source_remove_poll(NULL, NULL);
	g_source_unref(NULL);
	g_source_destroy(NULL);
	g_main_context_unref(ctx);
	close(pfd[0]);
	close(pfd[1]);
}

int main(void)
{
	test_alloc_overflow();
	test_arrays();
	test_gstring();
	test_bytes();
	test_lists_queue();
	test_hash_table();
	test_object_refcounts();
	test_signals();
	test_gvalue();
	test_gtype();
	test_gio();
	printf("test-hardening: OK\n");
	return 0;
}
