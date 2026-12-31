/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared compatibility test for GLib/GObject/GIO APIs added while building
 * upstream GNOME stack libraries against DTK. Runs against DTK and system
 * GLib/GObject/GIO.
 */
#include <glib.h>
#include <glib/gstdio.h>
#include <glib-object.h>
#include <gio/gio.h>
#include <string.h>
#include <unistd.h>

static int cleared_count;
static void clear_int(gpointer p) { (void)p; cleared_count++; }
static gpointer dup_str(gconstpointer p, gpointer data) { (void)data; return g_strdup(p); }

static void test_glib_misc(void)
{
	/* g_parse_debug_string / GDebugKey */
	static const GDebugKey keys[] = {
		{ "alpha", 1u << 0 },
		{ "beta", 1u << 1 },
		{ "gamma", 1u << 2 },
	};
	g_assert_cmpuint(g_parse_debug_string("alpha,gamma", keys, G_N_ELEMENTS(keys)), ==, 5u);
	g_assert_cmpuint(g_parse_debug_string("all", keys, G_N_ELEMENTS(keys)), ==, 7u);

	/* g_ascii_dtostr / g_ascii_formatd */
	gchar buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_dtostr(buf, sizeof buf, 48.198634);
	gdouble v = g_ascii_strtod(buf, NULL);
	g_assert_cmpfloat_with_epsilon(v, 48.198634, 1e-9);
	g_ascii_formatd(buf, sizeof buf, "%.3f", 3.14159);
	g_assert_cmpstr(buf, ==, "3.142");

	/* refcounts */
	grefcount rc;
	g_ref_count_init(&rc);
	g_assert_true(g_ref_count_compare(&rc, 1));
	g_ref_count_inc(&rc);
	g_assert_true(g_ref_count_compare(&rc, 2));
	g_assert_false(g_ref_count_dec(&rc));
	g_assert_true(g_ref_count_dec(&rc));
	gatomicrefcount arc;
	g_atomic_ref_count_init(&arc);
	g_atomic_ref_count_inc(&arc);
	g_assert_true(g_atomic_ref_count_compare(&arc, 2));
	g_assert_false(g_atomic_ref_count_dec(&arc));
	g_assert_true(g_atomic_ref_count_dec(&arc));

	/* UTF-8 helpers */
	g_assert_true(g_unichar_isprint('A'));
	g_assert_false(g_unichar_isprint(0x7f));
	g_assert_true(g_unichar_isspace('\t'));
	g_assert_true(g_unichar_isalnum('7'));
	g_assert_cmpuint(g_unichar_toupper('a'), ==, 'A');
	g_assert_cmpuint(g_unichar_tolower('Z'), ==, 'z');
	g_assert_true(g_unichar_validate(0x1f600));
	g_assert_false(g_unichar_validate(0xd800));
	g_assert_cmpint(g_unichar_type(0xd800), ==, G_UNICODE_SURROGATE);
	gchar ubuf[8];
	gint ulen = g_unichar_to_utf8(0x20ac, ubuf);
	g_assert_cmpint(ulen, ==, 3);
	g_assert_cmpint(memcmp(ubuf, "\xe2\x82\xac", 3), ==, 0);
	gchar *folded = g_utf8_casefold("AbC", -1);
	g_assert_cmpstr(folded, ==, "abc");
	g_free(folded);
	gchar *rev = g_utf8_strreverse("abc", -1);
	g_assert_cmpstr(rev, ==, "cba");
	g_free(rev);
	gchar *norm = g_utf8_normalize("abc", -1, G_NORMALIZE_ALL);
	g_assert_cmpstr(norm, ==, "abc");
	g_free(norm);

	/* string helpers */
	g_assert_cmpstr(g_strstr_len("hello world", 5, "world"), ==, NULL);
	g_assert_cmpstr(g_strstr_len("hello world", 11, "world"), ==, "world");
	g_assert_cmpuint(g_spaced_primes_closest(100), ==, 109u);
	g_assert_cmpstr(g_dpgettext2(NULL, "ctx", "msg"), ==, "msg");
	g_assert_true(g_close(dup(STDOUT_FILENO), NULL));

	/* list deep copy */
	GList *list = NULL;
	list = g_list_append(list, "a");
	list = g_list_append(list, "b");
	GList *deep = g_list_copy_deep(list, dup_str, NULL);
	g_assert_cmpstr(deep->data, ==, "a");
	g_assert_cmpstr(deep->next->data, ==, "b");
	g_assert_true(deep->data != list->data);
	g_list_free_full(deep, g_free);
	g_list_free(list);

	/* GArray clear func */
	cleared_count = 0;
	GArray *arr = g_array_new(FALSE, FALSE, sizeof(int));
	int x = 1;
	g_array_append_val(arr, x);
	g_array_append_val(arr, x);
	g_array_set_clear_func(arr, clear_int);
	g_array_remove_index(arr, 0);
	g_assert_cmpint(cleared_count, ==, 1);
	cleared_count = 0;
	g_array_unref(arr);
	g_assert_cmpint(cleared_count, ==, 1);

	/* GPtrArray setter */
	GPtrArray *pa = g_ptr_array_new();
	g_ptr_array_add(pa, g_strdup("one"));
	g_ptr_array_set_free_func(pa, g_free);
	g_ptr_array_unref(pa);

	/* queue link operations and static init */
	GQueue q = G_QUEUE_INIT;
	GList a = { NULL, NULL, NULL }, b = { NULL, NULL, NULL }, c = { NULL, NULL, NULL };
	a.data = "a"; b.data = "b"; c.data = "c";
	g_queue_push_tail_link(&q, &a);
	g_queue_push_tail_link(&q, &b);
	g_queue_push_head_link(&q, &c);
	g_assert_cmpuint(q.length, ==, 3u);
	g_assert_true(q.head == &c && q.tail == &b);
	g_queue_unlink(&q, &a);
	g_assert_cmpuint(q.length, ==, 2u);
	GList *popped = g_queue_pop_head_link(&q);
	g_assert_true(popped == &c);
	g_assert_null(popped->next);
	popped = g_queue_pop_tail_link(&q);
	g_assert_true(popped == &b);

	/* GNode */
	GNode *root = g_node_new("root");
	GNode *child1 = g_node_insert_data(root, -1, "one");
	GNode *child2 = g_node_insert_data(root, -1, "two");
	g_assert_true(g_node_first_child(root) == child1);
	g_assert_true(g_node_next_sibling(child1) == child2);
	g_assert_true(g_node_prev_sibling(child2) == child1);
	g_assert_cmpuint(g_node_n_children(root), ==, 2u);
	g_assert_true(G_NODE_IS_ROOT(root));
	g_assert_true(G_NODE_IS_LEAF(child1));
	g_node_destroy(root);

	/* GTimeZone identifier */
	GTimeZone *tz = g_time_zone_new_identifier("Europe/Berlin");
	g_assert_nonnull(tz);
	g_assert_cmpstr(g_time_zone_get_identifier(tz), ==, "Europe/Berlin");
	g_time_zone_unref(tz);
	tz = g_time_zone_new_identifier("+02:00");
	g_assert_nonnull(tz);
	g_assert_cmpint(g_time_zone_get_offset(tz, 0), ==, 7200);
	g_time_zone_unref(tz);
	tz = g_time_zone_new_identifier(NULL);
	g_assert_nonnull(tz);
	g_time_zone_unref(tz);
	g_assert_null(g_time_zone_new_identifier(""));

	/* GVariant type length */
	g_assert_cmpuint(g_variant_type_get_string_length(G_VARIANT_TYPE("a{sv}")), ==, 5u);

	/* GRegex named groups */
	GRegex *re = g_regex_new("^(?P<lang>[a-z]+)(_(?P<terr>[A-Z]+))?$", 0, 0, NULL);
	g_assert_nonnull(re);
	GMatchInfo *mi = NULL;
	g_assert_true(g_regex_match(re, "en_US", 0, &mi));
	gchar *lang = g_match_info_fetch_named(mi, "lang");
	gchar *terr = g_match_info_fetch_named(mi, "terr");
	g_assert_cmpstr(lang, ==, "en");
	g_assert_cmpstr(terr, ==, "US");
	g_free(lang);
	g_free(terr);
	g_match_info_free(mi);
	g_regex_unref(re);
}

/* GObject additions */
typedef struct {
	GObject parent_instance;
} TestObj;
typedef struct {
	GObjectClass parent_class;
} TestObjClass;

G_DEFINE_TYPE(TestObj, test_obj, G_TYPE_OBJECT)

static void test_obj_init(TestObj *self)
{
	static gint dummy;
	(void)self;
	(void)dummy;
}
static void test_obj_class_init(TestObjClass *klass)
{
	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	g_type_class_add_private(klass, 32);
	G_GNUC_END_IGNORE_DEPRECATIONS
}

G_DEFINE_ENUM_TYPE(TestEnum, test_enum,
	G_DEFINE_ENUM_VALUE(0, "zero"),
	G_DEFINE_ENUM_VALUE(1, "one"))
G_DEFINE_FLAGS_TYPE(TestFlags, test_flags,
	G_DEFINE_ENUM_VALUE(1, "one"),
	G_DEFINE_ENUM_VALUE(2, "two"))

static void test_gobject_additions(void)
{
	GType et = test_enum_get_type();
	GType ft = test_flags_get_type();
	g_assert_true(G_TYPE_IS_ENUM(et));
	g_assert_true(G_TYPE_IS_FLAGS(ft));
	g_assert_false(G_TYPE_IS_BOXED(et));
	GEnumClass *ec = g_type_class_ref(et);
	g_assert_nonnull(g_enum_get_value_by_nick(ec, "one"));
	g_type_class_unref(ec);
	GType boxed = g_bytes_get_type();
	g_assert_true(G_TYPE_IS_BOXED(boxed));

	/* g_value_peek_pointer, schar */
	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_STRING);
	g_value_set_static_string(&v, "hello");
	g_assert_true(g_value_fits_pointer(&v));
	g_assert_cmpstr(g_value_peek_pointer(&v), ==, "hello");
	gchar *vc = g_strdup_value_contents(&v);
	g_assert_cmpstr(vc, ==, "\"hello\"");
	g_free(vc);
	g_value_unset(&v);
	g_value_init(&v, G_TYPE_CHAR);
	g_value_set_schar(&v, -7);
	g_assert_cmpint(g_value_get_schar(&v), ==, -7);
	g_value_unset(&v);

	GParamSpec *ps = g_param_spec_unichar("u", "u", "u", 'A', G_PARAM_READABLE);
	g_assert_nonnull(ps);
	g_param_spec_unref(ps);

	/* g_set_object */
	TestObj *o1 = g_object_new(test_obj_get_type(), NULL);
	TestObj *o2 = g_object_new(test_obj_get_type(), NULL);
	GObject *slot = G_OBJECT(o1);
	g_assert_true(g_set_object(&slot, G_OBJECT(o2)));
	g_assert_true(slot == G_OBJECT(o2));
	g_assert_false(g_set_object(&slot, G_OBJECT(o2)));
	g_object_unref(o2);
	g_object_unref(slot);
	slot = NULL;

	/* legacy private data */
	TestObj *obj = g_object_new(test_obj_get_type(), NULL);
	gpointer priv = g_type_instance_get_private((GTypeInstance *)obj, test_obj_get_type());
	g_assert_nonnull(priv);
	*(int *)priv = 42;
	g_assert_cmpint(*(int *)g_type_instance_get_private((GTypeInstance *)obj,
							    test_obj_get_type()), ==, 42);
	g_object_unref(obj);

	/* interface property install */
	GType it = g_type_register_static_simple(G_TYPE_INTERFACE, "TestIface",
						 sizeof(GTypeInterface), NULL, 0, NULL, 0);
	GTypeInterface *iface = g_type_default_interface_ref(it);
	g_object_interface_install_property(iface, g_param_spec_int("x", "x", "x", 0, 10, 0,
								   G_PARAM_READABLE));
	GParamSpec *found = g_object_interface_find_property(iface, "x");
	g_assert_nonnull(found);
	g_type_default_interface_unref(iface);

	g_type_ensure(test_enum_get_type());

	/* closure swap flag macro */
	GClosure *closure = g_cclosure_new_swap(G_CALLBACK(test_obj_init), NULL, NULL);
	g_assert_nonnull(closure);
	(void)G_CCLOSURE_SWAP_DATA(closure);
	g_closure_unref(closure);
}

/* GIO additions */
static gboolean io_cb(GIOChannel *source, GIOCondition cond, gpointer data)
{
	(void)source;
	int *seen = data;
	*seen = (int)cond;
	return G_SOURCE_REMOVE;
}

static void test_gio_additions(void)
{
	g_assert_cmpint(G_IO_ERROR_UNKNOWN, !=, 0);
	g_assert_cmpint(G_IO_ERROR_INVAL, !=, 0);

	GRegex *re = g_regex_new("(?P<word>[a-z]+)", 0, 0, NULL);
	GMatchInfo *mi = NULL;
	g_assert_true(g_regex_match(re, "42abc", 0, &mi));
	gchar *w = g_match_info_fetch_named(mi, "word");
	g_assert_cmpstr(w, ==, "abc");
	g_free(w);
	g_match_info_free(mi);
	g_regex_unref(re);

	/* g_file_load_bytes */
	gchar *tmp = NULL;
	gint fd = g_file_open_tmp("dtk-gnome-apis-XXXXXX", &tmp, NULL);
	g_assert_cmpint(fd, >=, 0);
	g_assert_true(write(fd, "hello", 5) == 5);
	close(fd);
	GFile *file = g_file_new_for_path(tmp);
	GBytes *bytes = g_file_load_bytes(file, NULL, NULL, NULL);
	g_assert_nonnull(bytes);
	gsize len = 0;
	const gchar *data = g_bytes_get_data(bytes, &len);
	g_assert_cmpuint(len, ==, 5u);
	g_assert_true(memcmp(data, "hello", 5) == 0);
	g_bytes_unref(bytes);
	g_object_unref(file);
	unlink(tmp);
	g_free(tmp);

	/* GIOChannel watch source */
	int pfd[2];
	g_assert_cmpint(pipe(pfd), ==, 0);
	GIOChannel *channel = g_io_channel_unix_new(pfd[0]);
	g_io_channel_set_close_on_unref(channel, FALSE);
	GSource *source = g_io_create_watch(channel, G_IO_IN);
	int seen = 0;
	g_source_set_callback(source, (GSourceFunc)(void (*)(void))io_cb, &seen, NULL);
	g_source_attach(source, NULL);
	gchar byte = 'x';
	g_assert_true(write(pfd[1], &byte, 1) == 1);
	GMainContext *ctx = g_main_context_default();
	while (seen == 0 && g_main_context_iteration(ctx, TRUE))
		;
	g_assert_true((seen & G_IO_IN) != 0);
	g_source_destroy(source);
	g_source_unref(source);
	g_io_channel_unref(channel);
	close(pfd[1]);
}

int main(void)
{
	test_glib_misc();
	test_gobject_additions();
	test_gio_additions();
	return 0;
}
