/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GLib compatibility test: compiles and runs against both DTK GLib and
 * upstream GLib/GIO via -Dcompat_system_glib=true.  Uses only standard APIs.
 */
#include <glib.h>

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

G_DEFINE_QUARK(dtk-test-error-quark, dtk_test_error)

static gint values[] = { 3, 1, 4, 1, 5, 9, 2, 6 };

static gint cmp_int(gconstpointer a, gconstpointer b)
{
	const gint *ia = a, *ib = b;
	return (*ia > *ib) - (*ia < *ib);
}

static gint cmp_str_indirect(gconstpointer a, gconstpointer b)
{
	const gchar *sa = *(const gchar * const *)a;
	const gchar *sb = *(const gchar * const *)b;
	return strcmp(sa, sb);
}

static void test_strings_and_memory(void)
{
	gpointer p = g_malloc(16);
	assert(p != NULL);
	memset(p, 0xaa, 16);
	p = g_realloc(p, 64);
	assert(((guchar *)p)[0] == 0xaa);
	g_free(p);
	g_free(NULL);

	gint *arr = g_new(gint, 4);
	for (gint i = 0; i < 4; i++)
		arr[i] = i * 3;
	arr = g_renew(gint, arr, 6);
	assert(arr[3] == 9);
	g_free(arr);
	gchar *zero = g_new0(gchar, 8);
	for (gint i = 0; i < 8; i++)
		assert(zero[i] == 0);
	g_free(zero);

	gchar *s1 = g_strdup("hello");
	assert(strcmp(s1, "hello") == 0);
	g_free(s1);
	gchar *s2 = g_strndup("abcdef", 3);
	assert(strcmp(s2, "abc") == 0);
	g_free(s2);
	gchar *s3 = g_strdup_printf("%s-%d", "n", 42);
	assert(strcmp(s3, "n-42") == 0);
	g_free(s3);
	gchar *s4 = g_strconcat("a", "b", "c", NULL);
	assert(strcmp(s4, "abc") == 0);
	g_free(s4);
	gchar *s5 = g_strjoin("-", "x", "y", "z", NULL);
	assert(strcmp(s5, "x-y-z") == 0);
	g_free(s5);

	gchar **parts = g_strsplit("a,b,,c", ",", -1);
	assert(g_strv_length(parts) == 4);
	assert(strcmp(parts[0], "a") == 0);
	assert(strcmp(parts[1], "b") == 0);
	assert(strcmp(parts[2], "") == 0);
	assert(strcmp(parts[3], "c") == 0);
	g_strfreev(parts);

	parts = g_strsplit("a:b:c", ":", 2);
	assert(g_strv_length(parts) == 2);
	assert(strcmp(parts[0], "a") == 0);
	assert(strcmp(parts[1], "b:c") == 0);
	g_strfreev(parts);

	parts = g_strsplit_set("one two  three", " ", -1);
	assert(g_strv_length(parts) == 4);
	gchar *joined = g_strjoinv("/", parts);
	assert(strcmp(joined, "one/two//three") == 0);
	g_free(joined);
	g_strfreev(parts);

	assert(g_strcmp0(NULL, NULL) == 0);
	assert(g_strcmp0(NULL, "a") < 0);
	assert(g_strcmp0("a", NULL) > 0);
	assert(g_strcmp0("a", "a") == 0);
	assert(g_str_has_prefix("foobar", "foo"));
	assert(!g_str_has_prefix("foobar", "bar"));
	assert(g_str_has_suffix("foobar", "bar"));
	assert(!g_str_has_suffix("foobar", "foo"));

	gchar *trim = g_strdup("  hi there \t\n");
	assert(strcmp(g_strstrip(trim), "hi there") == 0);
	g_free(trim);
	gchar *rev = g_strdup("abc");
	assert(strcmp(g_strreverse(rev), "cba") == 0);
	g_free(rev);

	assert(g_ascii_tolower('Q') == 'q');
	assert(g_ascii_toupper('q') == 'Q');
	assert(g_ascii_isdigit('7'));
	assert(!g_ascii_isdigit('x'));
	assert(g_ascii_digit_value('7') == 7);
	assert(g_ascii_xdigit_value('f') == 15);
	assert(g_ascii_strcasecmp("HeLLo", "hello") == 0);
	assert(g_ascii_strcasecmp("a", "b") < 0);
	assert(g_ascii_strncasecmp("abcdef", "ABCxyz", 3) == 0);

	char lc[8];
	assert(g_strlcpy(lc, "abc", sizeof(lc)) == 3);
	assert(g_strlcat(lc, "def", sizeof(lc)) == 6);
	assert(strcmp(lc, "abcdef") == 0);

	assert(g_utf8_validate("héllo", -1, NULL));
	assert(!g_utf8_validate("\xff", -1, NULL));
	assert(g_utf8_strlen("héllo", -1) == 5);
	assert(g_utf8_strlen("", -1) == 0);
	const gchar *u = "héllo";
	const gchar *next = g_utf8_next_char(u);
	assert(next == u + 1);
	next = g_utf8_next_char(next);
	assert(next == u + 3);

	g_autofree gchar *auto_s = g_strdup("auto");
	assert(g_strcmp0(auto_s, "auto") == 0);
	gchar *stolen = g_strdup("stolen");
	gchar *taken = g_steal_pointer(&stolen);
	assert(stolen == NULL);
	assert(strcmp(taken, "stolen") == 0);
	g_free(taken);
}

static void test_errors_and_quarks(void)
{
	GQuark q = dtk_test_error_quark();
	assert(q != 0);
	assert(strcmp(g_quark_to_string(q), "dtk-test-error-quark") == 0);
	assert(g_quark_from_string("dtk-test-error-quark") == q);
	assert(g_quark_from_static_string("dtk-test-error-quark") == q);
	assert(g_quark_try_string("definitely-not-interned-quark-xyz") == 0);

	GError *error = NULL;
	g_set_error(&error, q, 7, "bad value %d", 42);
	assert(error != NULL);
	assert(g_error_matches(error, q, 7));
	assert(!g_error_matches(error, q, 8));
	assert(strcmp(error->message, "bad value 42") == 0);
	GError *copy = g_error_copy(error);
	assert(copy != NULL && copy != error);
	assert(g_error_matches(copy, q, 7));
	assert(strcmp(copy->message, "bad value 42") == 0);
	g_error_free(copy);
	g_clear_error(&error);
	assert(error == NULL);

	g_autoptr(GError) auto_err = g_error_new_literal(q, 3, "literal");
	assert(g_error_matches(auto_err, q, 3));
	assert(strcmp(auto_err->message, "literal") == 0);
	GError *propagated = NULL;
	GError *src = g_error_new(q, 9, "prop %s", "agated");
	g_propagate_error(&propagated, src);
	assert(propagated != NULL && propagated->code == 9);
	g_error_free(propagated);
}

static void test_lists_and_queue(void)
{
	GList *list = NULL;
	for (gsize i = 0; i < G_N_ELEMENTS(values); i++)
		list = g_list_append(list, &values[i]);
	assert(g_list_length(list) == 8);
	assert(g_list_nth_data(list, 2) == &values[2]);
	assert(g_list_find(list, &values[4]) != NULL);
	list = g_list_prepend(list, &values[0]);
	assert(g_list_length(list) == 9);
	assert(g_list_nth_data(list, 0) == &values[0]);
	list = g_list_remove(list, &values[0]);
	assert(g_list_length(list) == 8);
	list = g_list_sort(list, cmp_int);
	for (GList *l = list; l && l->next; l = l->next)
		assert(*(gint *)l->data <= *(gint *)l->next->data);
	list = g_list_reverse(list);
	assert(*(gint *)list->data == 9);
	list = g_list_reverse(list);
	assert(*(gint *)list->data == 1);
	GList *copy = g_list_copy(list);
	assert(g_list_length(copy) == 8);
	assert(g_list_index(copy, &values[5]) == 7);
	g_list_free(copy);
	g_list_free(list);

	GSList *slist = NULL;
	slist = g_slist_prepend(slist, &values[1]);
	slist = g_slist_append(slist, &values[2]);
	slist = g_slist_prepend(slist, &values[0]);
	assert(g_slist_length(slist) == 3);
	assert(g_slist_nth_data(slist, 0) == &values[0]);
	assert(g_slist_nth_data(slist, 1) == &values[1]);
	slist = g_slist_remove(slist, &values[1]);
	assert(g_slist_length(slist) == 2);
	assert(g_slist_find(slist, &values[1]) == NULL);
	assert(g_slist_find(slist, &values[2]) != NULL);
	g_slist_free(slist);

	GQueue *queue = g_queue_new();
	assert(g_queue_is_empty(queue));
	g_queue_push_tail(queue, GINT_TO_POINTER(1));
	g_queue_push_tail(queue, GINT_TO_POINTER(2));
	g_queue_push_head(queue, GINT_TO_POINTER(0));
	assert(g_queue_get_length(queue) == 3);
	assert(GPOINTER_TO_INT(g_queue_peek_head(queue)) == 0);
	assert(GPOINTER_TO_INT(g_queue_pop_tail(queue)) == 2);
	assert(GPOINTER_TO_INT(g_queue_pop_head(queue)) == 0);
	assert(GPOINTER_TO_INT(g_queue_pop_head(queue)) == 1);
	assert(g_queue_is_empty(queue));
	g_queue_free(queue);
}

static void test_arrays(void)
{
	GArray *arr = g_array_new(FALSE, TRUE, sizeof(gint));
	for (gint i = 0; i < 5; i++)
		g_array_append_val(arr, i);
	assert(arr->len == 5);
	assert(g_array_index(arr, gint, 3) == 3);
	g_array_set_size(arr, 7);
	assert(arr->len == 7);
	assert(g_array_index(arr, gint, 6) == 0);
	gint extra = 99;
	g_array_append_val(arr, extra);
	assert(g_array_index(arr, gint, 7) == 99);
	g_array_remove_index(arr, 1);
	assert(arr->len == 7);
	assert(g_array_index(arr, gint, 0) == 0);
	assert(g_array_index(arr, gint, 1) == 2);
	g_array_remove_index_fast(arr, 1);
	assert(arr->len == 6);
	arr = g_array_set_size(arr, 4);
	assert(arr->len == 4);
	gint *data = (gint *)(void *)g_array_free(arr, FALSE);
	assert(data != NULL);
	assert(data[0] == 0);
	g_free(data);

	GArray *sorted = g_array_new(FALSE, FALSE, sizeof(gint));
	for (gsize i = 0; i < G_N_ELEMENTS(values); i++)
		g_array_append_val(sorted, values[i]);
	g_array_sort(sorted, cmp_int);
	for (guint i = 0; i + 1 < sorted->len; i++)
		assert(g_array_index(sorted, gint, i) <= g_array_index(sorted, gint, i + 1));
	g_array_free(sorted, TRUE);

	GPtrArray *ptrs = g_ptr_array_new_with_free_func(g_free);
	g_ptr_array_add(ptrs, g_strdup("pear"));
	g_ptr_array_add(ptrs, g_strdup("apple"));
	g_ptr_array_add(ptrs, g_strdup("banana"));
	assert(ptrs->len == 3);
	g_ptr_array_sort(ptrs, cmp_str_indirect);
	assert(strcmp(g_ptr_array_index(ptrs, 0), "apple") == 0);
	assert(strcmp(g_ptr_array_index(ptrs, 1), "banana") == 0);
	assert(strcmp(g_ptr_array_index(ptrs, 2), "pear") == 0);
	guint idx = 0;
	assert(g_ptr_array_find(ptrs, g_ptr_array_index(ptrs, 1), &idx));
	assert(idx == 1);
	g_ptr_array_remove_index(ptrs, 0);
	assert(ptrs->len == 2);
	assert(strcmp(g_ptr_array_index(ptrs, 0), "banana") == 0);
	g_ptr_array_unref(ptrs);

	GByteArray *bytes = g_byte_array_new();
	guint8 a[] = { 1, 2, 3 };
	guint8 b[] = { 4, 5 };
	g_byte_array_append(bytes, a, sizeof(a));
	g_byte_array_append(bytes, b, sizeof(b));
	assert(bytes->len == 5);
	assert(bytes->data[3] == 4);
	g_byte_array_remove_index(bytes, 1);
	assert(bytes->len == 4);
	assert(bytes->data[1] == 3);
	guint8 *raw = g_byte_array_free(bytes, FALSE);
	assert(raw[0] == 1 && raw[3] == 5);
	g_free(raw);
}

static void test_string_and_bytes(void)
{
	GString *str = g_string_new("hello");
	g_string_append(str, " world");
	g_string_append_c(str, '!');
	g_string_append_printf(str, " %d", 7);
	assert(strcmp(str->str, "hello world! 7") == 0);
	g_string_prepend(str, "> ");
	g_string_insert(str, 2, "[");
	assert(strcmp(str->str, "> [hello world! 7") == 0);
	g_string_erase(str, 0, 2);
	assert(strcmp(str->str, "[hello world! 7") == 0);
	g_string_truncate(str, 6);
	assert(strcmp(str->str, "[hello") == 0);
	gchar *owned = g_string_free(str, FALSE);
	assert(strcmp(owned, "[hello") == 0);
	g_free(owned);

	GBytes *b1 = g_bytes_new("abcdef", 6);
	assert(g_bytes_get_size(b1) == 6);
	gsize size = 0;
	const guchar *data = g_bytes_get_data(b1, &size);
	assert(size == 6 && memcmp(data, "abcdef", 6) == 0);
	GBytes *b2 = g_bytes_new_static("abcdef", 6);
	assert(g_bytes_equal(b1, b2));
	GBytes *sub = g_bytes_new_from_bytes(b1, 1, 3);
	const guchar *subdata = g_bytes_get_data(sub, &size);
	assert(size == 3 && memcmp(subdata, "bcd", 3) == 0);
	GBytes *copy = g_bytes_ref(b1);
	g_bytes_unref(b1);
	/* b1 still alive through copy and sub */
	g_bytes_unref(copy);
	g_bytes_unref(sub);
	g_bytes_unref(b2);
}

static void hash_count_cb(gpointer key, gpointer value, gpointer user_data)
{
	(void)key;
	gint *count = user_data;
	*count += GPOINTER_TO_INT(value);
}

static gboolean hash_remove_cb(gpointer key, gpointer value, gpointer user_data)
{
	(void)value;
	const gchar *prefix = user_data;
	return g_str_has_prefix(key, prefix);
}

static void test_hash_table(void)
{
	GHashTable *ht = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	g_hash_table_insert(ht, g_strdup("one"), g_strdup("1"));
	g_hash_table_insert(ht, g_strdup("two"), g_strdup("2"));
	g_hash_table_insert(ht, g_strdup("three"), g_strdup("3"));
	assert(g_hash_table_size(ht) == 3);
	assert(strcmp(g_hash_table_lookup(ht, "two"), "2") == 0);
	assert(g_hash_table_lookup(ht, "missing") == NULL);
	assert(g_hash_table_contains(ht, "three"));
	g_hash_table_replace(ht, g_strdup("two"), g_strdup("22"));
	assert(strcmp(g_hash_table_lookup(ht, "two"), "22") == 0);
	gpointer orig_key = NULL, val = NULL;
	assert(g_hash_table_lookup_extended(ht, "one", &orig_key, &val));
	assert(strcmp(orig_key, "one") == 0 && strcmp(val, "1") == 0);
	assert(g_hash_table_remove(ht, "one"));
	assert(!g_hash_table_remove(ht, "one"));
	assert(g_hash_table_size(ht) == 2);
	guint removed = g_hash_table_foreach_remove(ht, hash_remove_cb, "th");
	assert(removed == 1);
	assert(g_hash_table_size(ht) == 1);
	GHashTable *ht2 = g_hash_table_new(g_direct_hash, g_direct_equal);
	g_hash_table_insert(ht2, GINT_TO_POINTER(5), GINT_TO_POINTER(1));
	g_hash_table_insert(ht2, GINT_TO_POINTER(6), GINT_TO_POINTER(2));
	gint sum = 0;
	g_hash_table_foreach(ht2, hash_count_cb, &sum);
	assert(sum == 3);
	g_hash_table_destroy(ht2);
	GList *keys = g_hash_table_get_keys(ht);
	assert(g_list_length(keys) == 1);
	g_list_free(keys);
	g_hash_table_unref(ht);
}

/* --- main loop tests --- */

typedef struct {
	gint hits;
	gint destroyed;
} IdleData;

static gboolean idle_data_cb(gpointer data)
{
	IdleData *d = data;
	d->hits++;
	return G_SOURCE_REMOVE;
}

static void idle_data_destroy(gpointer data)
{
	IdleData *d = data;
	d->destroyed++;
}

typedef struct {
	GMainLoop *loop;
	gint count;
	gint timed_out;
} LoopState;

static gboolean idle_quit_cb(gpointer data)
{
	LoopState *st = data;
	st->count++;
	g_main_loop_quit(st->loop);
	return G_SOURCE_REMOVE;
}

static gboolean timeout_tick_cb(gpointer data)
{
	LoopState *st = data;
	st->count++;
	if (st->count >= 5) {
		g_main_loop_quit(st->loop);
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static gboolean guard_timeout_cb(gpointer data)
{
	LoopState *st = data;
	st->timed_out = 1;
	if (st->loop)
		g_main_loop_quit(st->loop);
	return G_SOURCE_REMOVE;
}

static guint add_guard(GMainLoop *loop, LoopState *st)
{
	st->loop = loop;
	st->timed_out = 0;
	return g_timeout_add(3000, guard_timeout_cb, st);
}

typedef struct {
	GMainLoop *loop;
	gint fired;
} CustomSourceState;

static gboolean custom_prepare(GSource *source, gint *timeout_)
{
	(void)source;
	*timeout_ = 0;
	return TRUE;
}

static gboolean custom_check(GSource *source)
{
	(void)source;
	return TRUE;
}

static gboolean custom_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	(void)source;
	return callback ? callback(user_data) : G_SOURCE_REMOVE;
}

static GSourceFuncs custom_source_funcs = {
	.prepare = custom_prepare,
	.check = custom_check,
	.dispatch = custom_dispatch,
	.finalize = NULL,
};

static gboolean custom_source_cb(gpointer data)
{
	CustomSourceState *st = data;
	st->fired++;
	g_main_loop_quit(st->loop);
	return G_SOURCE_REMOVE;
}

typedef struct {
	GMainLoop *loop;
	gint count;
	gint notify_count;
} InvokeState;

static gboolean invoke_cb(gpointer data)
{
	InvokeState *st = data;
	st->count++;
	g_main_loop_quit(st->loop);
	return G_SOURCE_REMOVE;
}

static void invoke_notify_cb(gpointer data)
{
	InvokeState *st = data;
	st->notify_count++;
}

static gboolean direct_invoke_cb(gpointer data)
{
	gint *flag = data;
	(*flag)++;
	return G_SOURCE_REMOVE;
}

static void *invoke_thread(void *arg)
{
	InvokeState *st = arg;
	g_usleep(15000);
	g_main_context_invoke_full(NULL, G_PRIORITY_DEFAULT, invoke_cb, st, invoke_notify_cb);
	return NULL;
}

static gboolean custom_thread_default_cb(gpointer data)
{
	gint *flag = data;
	(*flag)++;
	return G_SOURCE_REMOVE;
}

static void test_main_loop(void)
{
	/* idle sources, full variant and destroy notify */
	IdleData d1 = { 0, 0 };
	guint id1 = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, idle_data_cb, &d1, idle_data_destroy);
	assert(id1 != 0);
	while (d1.hits == 0)
		g_main_context_iteration(NULL, TRUE);
	assert(d1.hits == 1);
	assert(d1.destroyed == 1);

	/* source removal before dispatch */
	IdleData d2 = { 0, 0 };
	guint rem = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, idle_data_cb, &d2, idle_data_destroy);
	assert(rem != 0);
	assert(g_source_remove(rem));
	assert(d2.hits == 0);
	assert(d2.destroyed == 1);

	/* idle that quits a GMainLoop */
	LoopState st = { 0 };
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	guint guard = add_guard(loop, &st);
	guint qid = g_idle_add(idle_quit_cb, &st);
	assert(qid != 0);
	g_main_loop_run(loop);
	g_source_remove(guard);
	assert(st.timed_out == 0);
	assert(st.count == 1);
	g_main_loop_unref(loop);

	/* repeating timeout, removed by returning G_SOURCE_REMOVE */
	LoopState tstate = { 0 };
	loop = g_main_loop_new(NULL, FALSE);
	guard = add_guard(loop, &tstate);
	g_timeout_add(10, timeout_tick_cb, &tstate);
	gint64 start = g_get_monotonic_time();
	g_main_loop_run(loop);
	gint64 elapsed = g_get_monotonic_time() - start;
	g_source_remove(guard);
	assert(tstate.timed_out == 0);
	assert(tstate.count == 5);
	assert(elapsed >= 20000);
	g_main_loop_unref(loop);

	/* remove a long timeout and verify destroy notify */
	IdleData d3 = { 0, 0 };
	guint long_id = g_timeout_add_full(G_PRIORITY_DEFAULT, 60000, idle_data_cb, &d3,
					    idle_data_destroy);
	assert(long_id != 0);
	assert(g_source_remove(long_id));
	assert(d3.hits == 0 && d3.destroyed == 1);

	/* custom GSource via g_source_new */
	CustomSourceState cst = { 0 };
	LoopState cguard_state = { 0 };
	loop = g_main_loop_new(NULL, FALSE);
	cst.loop = loop;
	guard = add_guard(loop, &cguard_state);
	GSource *source = g_source_new(&custom_source_funcs, sizeof(GSource));
	assert(source != NULL);
	g_source_set_callback(source, custom_source_cb, &cst, NULL);
	guint sid = g_source_attach(source, NULL);
	assert(sid != 0);
	assert(g_source_get_id(source) == sid);
	g_source_unref(source);
	g_main_loop_run(loop);
	g_source_remove(guard);
	assert(cguard_state.timed_out == 0);
	assert(cst.fired == 1);
	g_main_loop_unref(loop);

	/* invoke from a worker thread */
	InvokeState is = { 0 };
	is.loop = g_main_loop_new(NULL, FALSE);
	LoopState istate = { 0 };
	guard = add_guard(is.loop, &istate);
	pthread_t thread;
	assert(pthread_create(&thread, NULL, invoke_thread, &is) == 0);
	g_main_loop_run(is.loop);
	assert(pthread_join(thread, NULL) == 0);
	g_source_remove(guard);
	assert(istate.timed_out == 0);
	assert(is.count == 1);
	assert(is.notify_count == 1);
	g_main_loop_unref(is.loop);

	/* direct invoke from the owning thread */
	gint direct_flag = 0;
	g_main_context_invoke(NULL, direct_invoke_cb, &direct_flag);
	assert(direct_flag == 1);

	/* new context, thread-default stack, non-blocking iteration */
	GMainContext *ctx = g_main_context_new();
	assert(ctx != NULL);
	g_main_context_push_thread_default(ctx);
	assert(g_main_context_get_thread_default() == ctx);
	gint thread_fired = 0;
	GSource *idle_source = g_idle_source_new();
	g_source_set_callback(idle_source, custom_thread_default_cb, &thread_fired, NULL);
	g_source_attach(idle_source, ctx);
	g_source_unref(idle_source);
	gint spins = 0;
	while (thread_fired == 0 && spins++ < 100000)
		assert(g_main_context_iteration(ctx, FALSE) || TRUE);
	assert(thread_fired == 1);
	g_main_context_pop_thread_default(ctx);
	assert(g_main_context_get_thread_default() == NULL);
	g_main_context_unref(ctx);
	assert(g_main_context_default() != NULL);
	while (g_main_context_iteration(NULL, FALSE))
		;
	assert(!g_main_context_pending(NULL));
}

static void test_gstring_append_unichar(void)
{
	GString *gs = g_string_new("x");
	g_string_append_unichar(gs, 0x00e9);
	g_string_append_unichar(gs, 0x20ac);
	g_string_append_unichar(gs, 0x1f600);
	assert(strcmp(gs->str, "x\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80") == 0);
	g_string_free(gs, TRUE);
}

int main(void)
{
	test_gstring_append_unichar();
	test_strings_and_memory();
	test_errors_and_quarks();
	test_lists_and_queue();
	test_arrays();
	test_string_and_bytes();
	test_hash_table();
	test_main_loop();
	printf("test-glib: OK\n");
	return 0;
}
