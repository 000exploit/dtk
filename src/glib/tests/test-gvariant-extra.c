/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GVariant completion test (DTK and system GLib 2.90):
 * types, containers, builders, iterators, GVariantDict, format strings,
 * text parse/print, lookup, serialization and floating ownership.
 */
#include <glib.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_types(void)
{
	assert(g_variant_type_string_is_valid("b"));
	assert(g_variant_type_string_is_valid("ai"));
	assert(g_variant_type_string_is_valid("a{sv}"));
	assert(g_variant_type_string_is_valid("(is)"));
	assert(g_variant_type_string_is_valid("()"));
	assert(g_variant_type_string_is_valid("{si}"));
	assert(g_variant_type_string_is_valid("ms"));
	assert(g_variant_type_string_is_valid("aay"));
	assert(g_variant_type_string_is_valid("(a{sv}u)"));
	assert(!g_variant_type_string_is_valid(""));
	assert(!g_variant_type_string_is_valid("a"));
	assert(!g_variant_type_string_is_valid("{vs}"));
	assert(!g_variant_type_string_is_valid("(i"));
	assert(!g_variant_type_string_is_valid("z"));
	assert(!g_variant_type_string_is_valid("ii"));

	const gchar *end = NULL;
	assert(g_variant_type_string_scan("(is)u", NULL, &end));
	assert(end && strcmp(end, "u") == 0);
	assert(g_variant_type_string_scan("ai", NULL, &end));
	assert(end && *end == '\0');
	assert(!g_variant_type_string_scan("", NULL, &end));

	GVariantType *t1 = g_variant_type_new("a{sv}");
	assert(t1 != NULL);
	GVariantType *t2 = g_variant_type_copy(t1);
	assert(t2 != NULL && g_variant_type_equal(t1, t2));
	assert(g_variant_type_hash(t1) == g_variant_type_hash(t2));
	gchar *ds = g_variant_type_dup_string(t1);
	assert(strcmp(ds, "a{sv}") == 0);
	g_free(ds);

	GVariantType *tup = g_variant_type_new_tuple(
		(const GVariantType *[]){ G_VARIANT_TYPE_INT32, G_VARIANT_TYPE_STRING }, 2);
	assert(tup && g_variant_type_is_tuple(tup) && !g_variant_type_is_array(tup));
	assert(g_variant_type_n_items(tup) == 2);
	const GVariantType *first = g_variant_type_first(tup);
	assert(first && g_variant_type_equal(first, G_VARIANT_TYPE_INT32));
	const GVariantType *second = g_variant_type_next(first);
	assert(second && g_variant_type_equal(second, G_VARIANT_TYPE_STRING));
	assert(g_variant_type_next(second) == NULL);
	g_variant_type_free(tup);

	GVariantType *arr = g_variant_type_new_array(G_VARIANT_TYPE_STRING);
	assert(arr && g_variant_type_equal(arr, G_VARIANT_TYPE_STRING_ARRAY));
	assert(g_variant_type_is_container(arr));
	assert(g_variant_type_is_array(arr));
	assert(g_variant_type_element(arr) &&
	       g_variant_type_equal(g_variant_type_element(arr), G_VARIANT_TYPE_STRING));
	g_variant_type_free(arr);

	GVariantType *maybe = g_variant_type_new_maybe(G_VARIANT_TYPE_INT32);
	assert(maybe && g_variant_type_is_maybe(maybe));
	assert(g_variant_type_is_definite(maybe));
	assert(!g_variant_type_is_definite(G_VARIANT_TYPE_MAYBE));
	assert(!g_variant_type_is_definite(G_VARIANT_TYPE_ARRAY));
	g_variant_type_free(maybe);

	GVariantType *de = g_variant_type_new_dict_entry(G_VARIANT_TYPE_STRING,
							 G_VARIANT_TYPE_VARIANT);
	assert(de && g_variant_type_is_dict_entry(de));
	assert(g_variant_type_equal(g_variant_type_key(de), G_VARIANT_TYPE_STRING));
	assert(g_variant_type_equal(g_variant_type_value(de), G_VARIANT_TYPE_VARIANT));
	const GVariantType *vt = g_variant_type_value(G_VARIANT_TYPE("{sv}"));
	assert(vt && g_variant_type_equal(vt, G_VARIANT_TYPE_VARIANT));
	g_variant_type_free(de);

	assert(g_variant_type_is_basic(G_VARIANT_TYPE_INT32));
	assert(!g_variant_type_is_basic(G_VARIANT_TYPE_ARRAY));
	assert(g_variant_type_is_variant(G_VARIANT_TYPE_VARIANT));
	assert(g_variant_type_is_subtype_of(G_VARIANT_TYPE("ai"), G_VARIANT_TYPE_ARRAY));
	assert(g_variant_type_is_subtype_of(G_VARIANT_TYPE("as"),
					    G_VARIANT_TYPE_STRING_ARRAY));
	assert(!g_variant_type_is_subtype_of(G_VARIANT_TYPE("ai"),
					     G_VARIANT_TYPE("av")));
	g_variant_type_free(t1);
	g_variant_type_free(t2);
}

static void test_scalars_strings_arrays(void)
{
	GVariant *b = g_variant_new_boolean(TRUE);
	assert(g_variant_is_floating(b));
	GVariant *br = g_variant_ref_sink(b);
	assert(br == b && !g_variant_is_floating(b));
	assert(g_variant_get_boolean(b) == TRUE);
	assert(g_variant_classify(b) == G_VARIANT_CLASS_BOOLEAN);
	assert(g_variant_is_of_type(b, G_VARIANT_TYPE_BOOLEAN));
	assert(!g_variant_is_container(b));
	g_variant_unref(br);

	struct {
		GVariant *v;
		const gchar *type;
	} scalars[] = {
		{ g_variant_new_byte(0xab), "y" },
		{ g_variant_new_int16(-1234), "n" },
		{ g_variant_new_uint16(65000), "q" },
		{ g_variant_new_int32(-123456), "i" },
		{ g_variant_new_uint32(4000000000u), "u" },
		{ g_variant_new_int64(G_MININT64 + 7), "x" },
		{ g_variant_new_uint64(G_MAXUINT64 - 7), "t" },
		{ g_variant_new_handle(42), "h" },
		{ g_variant_new_double(3.25), "d" },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(scalars); i++) {
		GVariant *s = g_variant_ref_sink(scalars[i].v);
		assert(strcmp(g_variant_get_type_string(s), scalars[i].type) == 0);
		switch (scalars[i].type[0]) {
		case 'y': assert(g_variant_get_byte(s) == 0xab); break;
		case 'n': assert(g_variant_get_int16(s) == -1234); break;
		case 'q': assert(g_variant_get_uint16(s) == 65000); break;
		case 'i': assert(g_variant_get_int32(s) == -123456); break;
		case 'u': assert(g_variant_get_uint32(s) == 4000000000u); break;
		case 'x': assert(g_variant_get_int64(s) == G_MININT64 + 7); break;
		case 't': assert(g_variant_get_uint64(s) == G_MAXUINT64 - 7); break;
		case 'h': assert(g_variant_get_handle(s) == 42); break;
		case 'd': assert(g_variant_get_double(s) == 3.25); break;
		default: break;
		}
		g_variant_unref(s);
	}

	const gchar *strv[] = { "alpha", "beta", "gamma", NULL };
	GVariant *as = g_variant_ref_sink(g_variant_new_strv(strv, -1));
	assert(g_variant_is_of_type(as, G_VARIANT_TYPE_STRING_ARRAY));
	assert(g_variant_is_container(as));
	assert(g_variant_n_children(as) == 3);
	gsize n = 0;
	const gchar **got = g_variant_get_strv(as, &n);
	assert(n == 3 && strcmp(got[0], "alpha") == 0 && strcmp(got[2], "gamma") == 0);
	g_free(got);
	gchar **dups = g_variant_dup_strv(as, &n);
	assert(n == 3 && strcmp(dups[1], "beta") == 0);
	g_strfreev(dups);
	GVariant *child = g_variant_get_child_value(as, 1);
	assert(child && !g_variant_is_floating(child));
	assert(strcmp(g_variant_get_string(child, NULL), "beta") == 0);
	g_variant_unref(child);
	g_variant_unref(as);

	const gchar *paths[] = { "/org/example/One", "/org/example/Two", NULL };
	assert(g_variant_is_object_path("/"));
	assert(g_variant_is_object_path("/org/example/Path_1"));
	assert(!g_variant_is_object_path("org/no"));
	assert(!g_variant_is_object_path("/trailing/"));
	assert(g_variant_is_signature(""));
	assert(g_variant_is_signature("a{sv}"));
	assert(!g_variant_is_signature("not a signature"));
	GVariant *ao = g_variant_ref_sink(g_variant_new_objv(paths, -1));
	assert(g_variant_is_of_type(ao, G_VARIANT_TYPE_OBJECT_PATH_ARRAY));
	n = 0;
	const gchar **opaths = g_variant_get_objv(ao, &n);
	assert(n == 2 && strcmp(opaths[0], "/org/example/One") == 0);
	g_free(opaths);
	gchar **dopaths = g_variant_dup_objv(ao, &n);
	assert(n == 2 && strcmp(dopaths[1], "/org/example/Two") == 0);
	g_strfreev(dopaths);
	g_variant_unref(ao);

	GVariant *sig = g_variant_ref_sink(g_variant_new_signature("a{sv}"));
	gsize slen = 0;
	const gchar *sigstr = g_variant_get_string(sig, &slen);
	assert(slen == 5 && strcmp(sigstr, "a{sv}") == 0);
	g_variant_unref(sig);

	GVariant *bs = g_variant_ref_sink(g_variant_new_bytestring("bytes"));
	assert(g_variant_is_of_type(bs, G_VARIANT_TYPE_BYTESTRING));
	assert(strcmp(g_variant_get_bytestring(bs), "bytes") == 0);
	gsize blen = 0;
	gchar *bdup = g_variant_dup_bytestring(bs, &blen);
	assert(blen == 5 && strcmp(bdup, "bytes") == 0);
	g_free(bdup);
	g_variant_unref(bs);

	const guint8 ay_data[] = { 0x00, 0x01, 0x7f, 0xff };
	GVariant *ay = g_variant_ref_sink(g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,
								    ay_data, 4, 1));
	gsize fn = 0;
	const guint8 *fdata = g_variant_get_fixed_array(ay, &fn, 1);
	assert(fn == 4 && memcmp(fdata, ay_data, 4) == 0);
	g_variant_unref(ay);

	const gint32 ints[] = { 10, 20, 30 };
	GVariant *ai = g_variant_ref_sink(g_variant_new_fixed_array(G_VARIANT_TYPE_INT32,
								    ints, 3, sizeof(gint32)));
	assert(g_variant_is_of_type(ai, G_VARIANT_TYPE("ai")));
	assert(g_variant_n_children(ai) == 3);
	const gint32 *idata = g_variant_get_fixed_array(ai, &fn, sizeof(gint32));
	assert(fn == 3 && idata[0] == 10 && idata[2] == 30);
	GVariant *ai_elem = g_variant_get_child_value(ai, 1);
	assert(g_variant_get_int32(ai_elem) == 20);
	g_variant_unref(ai_elem);
	g_variant_unref(ai);

	const gchar *bss[] = { "aa", "bb", NULL };
	GVariant *ba = g_variant_ref_sink(g_variant_new_bytestring_array(bss, -1));
	assert(g_variant_is_of_type(ba, G_VARIANT_TYPE_BYTESTRING_ARRAY));
	const gchar **bget = g_variant_get_bytestring_array(ba, &n);
	assert(n == 2 && strcmp(bget[0], "aa") == 0 && strcmp(bget[1], "bb") == 0);
	g_free(bget);
	gchar **bdupv = g_variant_dup_bytestring_array(ba, &n);
	assert(n == 2 && strcmp(bdupv[1], "bb") == 0);
	g_strfreev(bdupv);
	g_variant_unref(ba);
}

static void test_containers(void)
{
	GVariant *inner = g_variant_new_int32(7);
	GVariant *var = g_variant_new_variant(inner);
	GVariant *vr = g_variant_ref_sink(var);
	assert(g_variant_n_children(vr) == 1);
	GVariant *got = g_variant_get_variant(vr);
	assert(got && g_variant_get_int32(got) == 7 && !g_variant_is_floating(got));
	g_variant_unref(got);
	g_variant_unref(vr);

	GVariant *nothing = g_variant_ref_sink(g_variant_new_maybe(G_VARIANT_TYPE_INT32, NULL));
	assert(g_variant_is_of_type(nothing, G_VARIANT_TYPE("mi")));
	assert(g_variant_n_children(nothing) == 0);
	assert(g_variant_get_maybe(nothing) == NULL);
	g_variant_unref(nothing);
	GVariant *just = g_variant_ref_sink(
		g_variant_new_maybe(G_VARIANT_TYPE_INT32, g_variant_new_int32(9)));
	assert(g_variant_n_children(just) == 1);
	GVariant *jchild = g_variant_get_maybe(just);
	assert(jchild && g_variant_get_int32(jchild) == 9);
	g_variant_unref(jchild);
	g_variant_unref(just);

	GVariant *tup = g_variant_ref_sink(g_variant_new_tuple(
		(GVariant *[]){ g_variant_new_int32(5), g_variant_new_string("hi") }, 2));
	assert(strcmp(g_variant_get_type_string(tup), "(is)") == 0);
	assert(g_variant_n_children(tup) == 2);
	GVariant *t0 = g_variant_get_child_value(tup, 0);
	GVariant *t1 = g_variant_get_child_value(tup, 1);
	assert(g_variant_get_int32(t0) == 5);
	assert(strcmp(g_variant_get_string(t1, NULL), "hi") == 0);
	g_variant_unref(t0);
	g_variant_unref(t1);
	g_variant_unref(tup);

	GVariant *unit = g_variant_ref_sink(g_variant_new_tuple(NULL, 0));
	assert(strcmp(g_variant_get_type_string(unit), "()") == 0);
	assert(g_variant_n_children(unit) == 0);
	g_variant_unref(unit);

	GVariant *de = g_variant_ref_sink(g_variant_new_dict_entry(
		g_variant_new_string("k"), g_variant_new_int32(9)));
	assert(strcmp(g_variant_get_type_string(de), "{si}") == 0);
	assert(g_variant_n_children(de) == 2);
	g_variant_unref(de);

	GVariant *arr = g_variant_ref_sink(g_variant_new_array(G_VARIANT_TYPE_INT32,
		(GVariant *[]){ g_variant_new_int32(1), g_variant_new_int32(2),
				g_variant_new_int32(3) }, 3));
	assert(g_variant_n_children(arr) == 3);
	GVariant *a2 = g_variant_get_child_value(arr, 2);
	assert(g_variant_get_int32(a2) == 3);
	g_variant_unref(a2);
	g_variant_unref(arr);

	// a{sv} lookup / unwrapping semantics
	GVariantBuilder b;
	g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&b, "{sv}", "i", g_variant_new_int32(7));
	g_variant_builder_add(&b, "{sv}", "s", g_variant_new_string("hi"));
	g_variant_builder_add(&b, "{sv}", "n", g_variant_new_int16(-3));
	GVariant *dict = g_variant_ref_sink(g_variant_builder_end(&b));
	g_variant_builder_clear(&b);
	assert(g_variant_is_of_type(dict, G_VARIANT_TYPE_VARDICT));
	assert(g_variant_n_children(dict) == 3);
	GVariant *lv = g_variant_lookup_value(dict, "i", NULL);
	assert(lv && g_variant_is_of_type(lv, G_VARIANT_TYPE_INT32) &&
	       g_variant_get_int32(lv) == 7);
	g_variant_unref(lv);
	lv = g_variant_lookup_value(dict, "s", G_VARIANT_TYPE_STRING);
	assert(lv && strcmp(g_variant_get_string(lv, NULL), "hi") == 0);
	g_variant_unref(lv);
	assert(g_variant_lookup_value(dict, "s", G_VARIANT_TYPE_INT32) == NULL);
	assert(g_variant_lookup_value(dict, "missing", NULL) == NULL);
	gint iv = 0;
	assert(g_variant_lookup(dict, "i", "i", &iv) && iv == 7);
	gint16 nv = 0;
	assert(g_variant_lookup(dict, "n", "n", &nv) && nv == -3);
	gchar *sv = NULL;
	assert(g_variant_lookup(dict, "s", "s", &sv));
	assert(sv && strcmp(sv, "hi") == 0);
	g_free(sv);
	g_variant_unref(dict);

	// a{ss} lookup
	GVariantBuilder b2;
	g_variant_builder_init(&b2, G_VARIANT_TYPE("a{ss}"));
	g_variant_builder_add(&b2, "{ss}", "key", "value");
	GVariant *dss = g_variant_ref_sink(g_variant_builder_end(&b2));
	g_variant_builder_clear(&b2);
	sv = NULL;
	assert(g_variant_lookup(dss, "key", "s", &sv));
	assert(sv && strcmp(sv, "value") == 0);
	g_free(sv);
	g_variant_unref(dss);
}

static void test_builders(void)
{
	GVariantBuilder b;
	g_variant_builder_init(&b, G_VARIANT_TYPE("ai"));
	g_variant_builder_add(&b, "i", 1);
	g_variant_builder_add_value(&b, g_variant_new_int32(2));
	g_variant_builder_add(&b, "i", 3);
	GVariant *arr = g_variant_builder_end(&b);
	assert(g_variant_is_floating(arr));
	GVariant *arr_r = g_variant_ref_sink(arr);
	g_variant_builder_clear(&b);
	assert(g_variant_n_children(arr_r) == 3);
	GVariant *c = g_variant_get_child_value(arr_r, 1);
	assert(g_variant_get_int32(c) == 2);
	g_variant_unref(c);
	g_variant_unref(arr_r);

	GVariantBuilder *hb = g_variant_builder_new(G_VARIANT_TYPE("(is)"));
	assert(hb != NULL);
	GVariantBuilder *hb2 = g_variant_builder_ref(hb);
	assert(hb2 == hb);
	g_variant_builder_unref(hb2);
	g_variant_builder_add(hb, "i", 42);
	g_variant_builder_add(hb, "s", "text");
	GVariant *tup = g_variant_ref_sink(g_variant_builder_end(hb));
	g_variant_builder_unref(hb);
	assert(strcmp(g_variant_get_type_string(tup), "(is)") == 0);
	g_variant_unref(tup);

	// open/close nested array of tuples
	g_variant_builder_init(&b, G_VARIANT_TYPE("a(is)"));
	g_variant_builder_open(&b, G_VARIANT_TYPE("(is)"));
	g_variant_builder_add(&b, "i", 1);
	g_variant_builder_add(&b, "s", "a");
	g_variant_builder_close(&b);
	g_variant_builder_open(&b, G_VARIANT_TYPE("(is)"));
	g_variant_builder_add(&b, "i", 2);
	g_variant_builder_add(&b, "s", "b");
	g_variant_builder_close(&b);
	GVariant *atups = g_variant_ref_sink(g_variant_builder_end(&b));
	g_variant_builder_clear(&b);
	assert(g_variant_n_children(atups) == 2);
	g_variant_unref(atups);

	// dict builder with add_parsed
	g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&b, "{sv}", "name", g_variant_new_string("value"));
	g_variant_builder_add_value(&b, g_variant_new_dict_entry(
		g_variant_new_string("count"), g_variant_new_variant(g_variant_new_int32(3))));
	GVariant *dict = g_variant_ref_sink(g_variant_builder_end(&b));
	g_variant_builder_clear(&b);
	assert(g_variant_n_children(dict) == 2);
	g_variant_unref(dict);

	// stack builder with G_VARIANT_BUILDER_INIT and g_auto cleanup
	GVariant *auto_res = NULL;
	{
		g_auto(GVariantBuilder) auto_builder =
			G_VARIANT_BUILDER_INIT(G_VARIANT_TYPE("as"));
		g_variant_builder_add(&auto_builder, "s", "one");
		g_variant_builder_add(&auto_builder, "s", "two");
		auto_res = g_variant_ref_sink(g_variant_builder_end(&auto_builder));
	}
	assert(auto_res && g_variant_n_children(auto_res) == 2);
	g_variant_unref(auto_res);

	GVariant *unset_res = NULL;
	{
		g_auto(GVariantBuilder) unset_builder = G_VARIANT_BUILDER_INIT_UNSET();
		g_variant_builder_init(&unset_builder, G_VARIANT_TYPE("ai"));
		g_variant_builder_add(&unset_builder, "i", 5);
		unset_res = g_variant_ref_sink(g_variant_builder_end(&unset_builder));
	}
	assert(unset_res && g_variant_n_children(unset_res) == 1);
	if (unset_res)
		g_variant_unref(unset_res);
}

static void test_iterators(void)
{
	GVariant *as = g_variant_ref_sink(g_variant_new_strv(
		(const gchar *[]){ "a", "bb", "ccc", NULL }, -1));
	GVariantIter iter;
	gsize n = g_variant_iter_init(&iter, as);
	assert(n == 3 && g_variant_iter_n_children(&iter) == 3);
	GVariantIter *copy = g_variant_iter_copy(&iter);
	GVariant *v0 = g_variant_iter_next_value(&iter);
	assert(v0 && strcmp(g_variant_get_string(v0, NULL), "a") == 0);
	g_variant_unref(v0);
	assert(g_variant_iter_n_children(&iter) == 3);
	GVariant *v1 = g_variant_iter_next_value(copy);
	assert(v1 && strcmp(g_variant_get_string(v1, NULL), "a") == 0);
	g_variant_unref(v1);
	g_variant_iter_free(copy);
	gchar *s = NULL;
	assert(g_variant_iter_next(&iter, "s", &s) && strcmp(s, "bb") == 0);
	g_free(s);
	assert(g_variant_iter_next(&iter, "s", &s) && strcmp(s, "ccc") == 0);
	g_free(s);
	assert(!g_variant_iter_next(&iter, "s", &s));
	g_variant_unref(as);

	GVariant *loop_arr = g_variant_ref_sink(g_variant_new_strv(
		(const gchar *[]){ "x", "y", NULL }, -1));
	GVariantIter *heap = g_variant_iter_new(loop_arr);
	g_variant_unref(loop_arr);
	gchar *loop_s = NULL;
	gsize count = 0;
	while (g_variant_iter_loop(heap, "s", &loop_s)) {
		assert(loop_s != NULL);
		count++;
	}
	assert(count == 2);
	g_variant_iter_free(heap);

	GVariant *ai = g_variant_parse(G_VARIANT_TYPE("ai"), "[4, 5, 6]", NULL, NULL, NULL);
	assert(ai != NULL);
	assert(g_variant_iter_init(&iter, ai) == 3);
	gint iv = 0;
	assert(g_variant_iter_next(&iter, "i", &iv) && iv == 4);
	assert(g_variant_iter_next(&iter, "i", &iv) && iv == 5);
	GVariant *rest = g_variant_iter_next_value(&iter);
	assert(rest && g_variant_get_int32(rest) == 6);
	g_variant_unref(rest);
	assert(g_variant_iter_next_value(&iter) == NULL);
	g_variant_unref(ai);

	GVariantBuilder b;
	g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&b, "{sv}", "k", g_variant_new_int32(9));
	g_variant_builder_add(&b, "{sv}", "name", g_variant_new_string("v"));
	GVariant *dict = g_variant_ref_sink(g_variant_builder_end(&b));
	g_variant_builder_clear(&b);
	GVariantIter *di = g_variant_iter_new(dict);
	const gchar *key = NULL;
	GVariant *val = NULL;
	assert(g_variant_iter_next(di, "{sv}", &key, &val));
	assert(strcmp(key, "k") == 0 && g_variant_get_int32(val) == 9);
	g_free((gpointer)key);
	g_variant_unref(val);
	assert(g_variant_iter_next(di, "{sv}", &key, &val));
	assert(strcmp(key, "name") == 0 && strcmp(g_variant_get_string(val, NULL), "v") == 0);
	g_free((gpointer)key);
	g_variant_unref(val);
	assert(!g_variant_iter_next(di, "{sv}", &key, &val));
	g_variant_iter_free(di);
	g_variant_unref(dict);
}

static void test_dictionaries(void)
{
	GVariantDict *dict = g_variant_dict_new(NULL);
	assert(dict != NULL);
	g_variant_dict_insert(dict, "name", "s", "value");
	g_variant_dict_insert_value(dict, "num", g_variant_new_int32(7));
	assert(g_variant_dict_contains(dict, "name"));
	assert(!g_variant_dict_contains(dict, "missing"));
	gchar *name = NULL;
	assert(g_variant_dict_lookup(dict, "name", "s", &name));
	assert(name && strcmp(name, "value") == 0);
	g_free(name);
	GVariant *num = g_variant_dict_lookup_value(dict, "num", G_VARIANT_TYPE_INT32);
	assert(num && g_variant_get_int32(num) == 7);
	g_variant_unref(num);
	assert(g_variant_dict_remove(dict, "name"));
	assert(!g_variant_dict_contains(dict, "name"));
	GVariantDict *ref = g_variant_dict_ref(dict);
	assert(ref == dict);
	GVariant *asv = g_variant_dict_end(dict);
	assert(g_variant_is_floating(asv));
	assert(g_variant_is_of_type(asv, G_VARIANT_TYPE_VARDICT));
		g_variant_unref(g_variant_ref_sink(asv));
	g_variant_dict_unref(ref);
	g_variant_dict_unref(dict);

	GVariantDict *from = g_variant_dict_new(NULL);
	g_variant_dict_insert(from, "a", "i", 1);
	g_variant_dict_insert(from, "b", "s", "two");
	GVariant *built = g_variant_ref_sink(g_variant_dict_end(from));
	GVariantDict *wrapped = g_variant_dict_new(built);
	assert(g_variant_dict_contains(wrapped, "a") && g_variant_dict_contains(wrapped, "b"));
	gint iv = 0;
	assert(g_variant_dict_lookup(wrapped, "a", "i", &iv) && iv == 1);
	gchar *sv = NULL;
	assert(g_variant_dict_lookup(wrapped, "b", "s", &sv) && strcmp(sv, "two") == 0);
	g_free(sv);
	g_variant_dict_unref(wrapped);
	g_variant_dict_unref(from);
	g_variant_unref(built);

	GVariant *sink = NULL;
	{
		g_auto(GVariantDict) stack_dict = G_VARIANT_DICT_INIT(NULL);
		g_variant_dict_insert(&stack_dict, "x", "i", 5);
		GVariant *out = g_variant_dict_end(&stack_dict);
		sink = g_variant_ref_sink(out);
	}
	assert(sink);
	GVariant *xv = NULL;
	assert(g_variant_lookup(sink, "x", "@i", &xv));
	assert(xv && g_variant_get_int32(xv) == 5);
	g_variant_unref(xv);
	g_variant_unref(sink);
}

static void test_formats(void)
{
	GVariant *tup = g_variant_ref_sink(g_variant_new("(is)", 42, "hello"));
	assert(g_variant_is_of_type(tup, G_VARIANT_TYPE("(is)")));
	gint32 i = 0;
	gchar *s = NULL;
	g_variant_get(tup, "(is)", &i, &s);
	assert(i == 42 && s && strcmp(s, "hello") == 0);
	g_free(s);
	const gchar *borrowed = NULL;
	g_variant_get_child(tup, 1, "&s", &borrowed);
	assert(borrowed && strcmp(borrowed, "hello") == 0);
	GVariant *out = NULL;
	g_variant_get(tup, "(@is)", &out, NULL);
	assert(out && g_variant_get_int32(out) == 42);
	g_variant_unref(out);
	assert(g_variant_check_format_string(tup, "(is)", FALSE));
	assert(g_variant_check_format_string(tup, "(is)", TRUE));
	assert(!g_variant_check_format_string(tup, "(ii)", FALSE));
	g_variant_unref(tup);

	GVariant *de = g_variant_ref_sink(g_variant_new("{sv}", "k", g_variant_new_int32(9)));
	assert(strcmp(g_variant_get_type_string(de), "{sv}") == 0);
	const gchar *key = NULL;
	GVariant *val = NULL;
	g_variant_get(de, "{&sv}", &key, &val);
	assert(key && strcmp(key, "k") == 0);
	assert(val && g_variant_get_int32(val) == 9);
	g_variant_unref(val);
	g_variant_unref(de);

	GVariant *mv = g_variant_ref_sink(g_variant_new("v", g_variant_new_string("inner")));
	GVariant *inner = NULL;
	g_variant_get(mv, "v", &inner);
	assert(inner && strcmp(g_variant_get_string(inner, NULL), "inner") == 0);
	g_variant_unref(inner);
	g_variant_unref(mv);

	const gchar *strv[] = { "one", "two", NULL };
	GVariant *as = g_variant_ref_sink(g_variant_new("^as", strv));
	assert(g_variant_is_of_type(as, G_VARIANT_TYPE_STRING_ARRAY));
	gchar **dup = NULL;
	g_variant_get(as, "^as", &dup);
	assert(dup && strcmp(dup[0], "one") == 0 && strcmp(dup[1], "two") == 0);
	g_strfreev(dup);
	const gchar **get = NULL;
	g_variant_get(as, "^a&s", &get);
	assert(get && strcmp(get[1], "two") == 0);
	g_free(get);
	g_variant_unref(as);

	GVariant *bs = g_variant_ref_sink(g_variant_new("^ay", "bytes"));
	assert(g_variant_is_of_type(bs, G_VARIANT_TYPE_BYTESTRING));
	gchar *bsdup = NULL;
	g_variant_get(bs, "^ay", &bsdup);
	assert(bsdup && strcmp(bsdup, "bytes") == 0);
	g_free(bsdup);
	const gchar *bsborrow = NULL;
	g_variant_get(bs, "^&ay", &bsborrow);
	assert(bsborrow && strcmp(bsborrow, "bytes") == 0);
	g_variant_unref(bs);

	GVariant *ms = g_variant_ref_sink(g_variant_new("ms", "just"));
	assert(g_variant_is_of_type(ms, G_VARIANT_TYPE("ms")));
	const gchar *msval = NULL;
	g_variant_get(ms, "m&s", &msval);
	assert(msval && strcmp(msval, "just") == 0);
	g_variant_unref(ms);
	GVariant *ms_none = g_variant_ref_sink(g_variant_new("ms", (const gchar *)NULL));
	assert(g_variant_is_of_type(ms_none, G_VARIANT_TYPE("ms")));
	msval = (const gchar *)"sentinel";
	g_variant_get(ms_none, "m&s", &msval);
	assert(msval == NULL);
	g_variant_unref(ms_none);

	GVariant *mi = g_variant_ref_sink(g_variant_new("mi", TRUE, 123));
	gboolean just = FALSE;
	gint32 mi_val = 0;
	g_variant_get(mi, "mi", &just, &mi_val);
	assert(just == TRUE && mi_val == 123);
	g_variant_unref(mi);
	GVariant *mi_none = g_variant_ref_sink(g_variant_new("mi", FALSE, 999));
	just = TRUE;
	mi_val = 7;
	g_variant_get(mi_none, "mi", &just, &mi_val);
	assert(just == FALSE && mi_val == 0);
	g_variant_unref(mi_none);

	GVariant *ms_t = g_variant_ref_sink(g_variant_new("m(ii)", TRUE, 4, 5));
	just = FALSE;
	gint32 x = 0, y = 0;
	g_variant_get(ms_t, "m(ii)", &just, &x, &y);
	assert(just && x == 4 && y == 5);
	g_variant_unref(ms_t);

	// Array iterator format
	GVariant *ai = g_variant_ref_sink(g_variant_new_array(G_VARIANT_TYPE_INT32,
		(GVariant *[]){ g_variant_new_int32(8), g_variant_new_int32(9) }, 2));
	GVariantIter *it = NULL;
	g_variant_get(ai, "ai", &it);
	assert(it != NULL);
	gint32 av = 0;
	assert(g_variant_iter_next(it, "i", &av) && av == 8);
	assert(g_variant_iter_next(it, "i", &av) && av == 9);
	g_variant_iter_free(it);
	g_variant_unref(ai);

	// g_variant_new_parsed basic text form without placeholders
	GVariant *parsed = g_variant_new_parsed("(42, 'text')");
	assert(parsed && g_variant_is_floating(parsed));
	parsed = g_variant_ref_sink(parsed);
	i = 0;
	s = NULL;
	g_variant_get(parsed, "(is)", &i, &s);
	assert(i == 42 && s && strcmp(s, "text") == 0);
	g_free(s);
	g_variant_unref(parsed);
}

static void test_parse_print(void)
{
	GError *err = NULL;
	GVariant *p = g_variant_parse(G_VARIANT_TYPE_INT32, "42", NULL, NULL, &err);
	assert(!err && p && g_variant_get_int32(p) == 42 && !g_variant_is_floating(p));
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_BOOLEAN, "true", NULL, NULL, &err);
	assert(!err && p && g_variant_get_boolean(p) == TRUE);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_STRING, "'hi there'", NULL, NULL, &err);
	assert(!err && p && strcmp(g_variant_get_string(p, NULL), "hi there") == 0);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_INT16, "int16 -123", NULL, NULL, &err);
	assert(!err && p && g_variant_get_int16(p) == -123);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_BYTE, "byte 0xab", NULL, NULL, &err);
	assert(!err && p && g_variant_get_byte(p) == 0xab);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_UINT32, "uint32 4000000000", NULL, NULL, &err);
	assert(!err && p && g_variant_get_uint32(p) == 4000000000u);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_STRING_ARRAY, "['a', 'b']", NULL, NULL, &err);
	assert(!err && p && g_variant_n_children(p) == 2);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE("(is)"), "(7, 'x')", NULL, NULL, &err);
	assert(!err && p && strcmp(g_variant_get_type_string(p), "(is)") == 0);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_VARDICT, "{'a': <1>, 'b': <'str'>}", NULL, NULL, &err);
	assert(!err && p && g_variant_n_children(p) == 2);
	GVariant *bv = g_variant_lookup_value(p, "a", G_VARIANT_TYPE_INT32);
	assert(bv && g_variant_get_int32(bv) == 1);
	g_variant_unref(bv);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE("mi"), "nothing", NULL, NULL, &err);
	assert(!err && p && g_variant_n_children(p) == 0);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE("mi"), "4", NULL, NULL, &err);
	assert(!err && p && g_variant_n_children(p) == 1);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE("v"), "<int32 9>", NULL, NULL, &err);
	assert(!err && p && g_variant_is_of_type(p, G_VARIANT_TYPE_VARIANT));
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE("ay"), "b'bytes'", NULL, NULL, &err);
	assert(!err && p && strcmp(g_variant_get_bytestring(p), "bytes") == 0);
	g_variant_unref(p);

	p = g_variant_parse(G_VARIANT_TYPE_INT32, "not-a-number", NULL, NULL, &err);
	assert(!p && err != NULL && err->domain == G_VARIANT_PARSE_ERROR);
	g_clear_error(&err);
	p = g_variant_parse(G_VARIANT_TYPE_INT32, "12 trailing", NULL, NULL, &err);
	assert(!p && err != NULL);
	g_clear_error(&err);
	const gchar *endp = NULL;
	p = g_variant_parse(NULL, "12 xyz", NULL, &endp, &err);
	assert(!err && p && g_variant_get_int32(p) == 12 && endp);
	while (*endp && g_ascii_isspace(*endp))
		endp++;
	assert(*endp == 'x');
	g_variant_unref(p);
	g_clear_error(&err);

	// print/parse roundtrip with type annotation
	GVariant *values[] = {
		g_variant_ref_sink(g_variant_new_boolean(TRUE)),
		g_variant_ref_sink(g_variant_new_byte(1)),
		g_variant_ref_sink(g_variant_new_int16(-2)),
		g_variant_ref_sink(g_variant_new_uint16(3)),
		g_variant_ref_sink(g_variant_new_int32(-4)),
		g_variant_ref_sink(g_variant_new_uint32(5)),
		g_variant_ref_sink(g_variant_new_int64(-6)),
		g_variant_ref_sink(g_variant_new_uint64(7)),
		g_variant_ref_sink(g_variant_new_handle(8)),
		g_variant_ref_sink(g_variant_new_double(1.5)),
		g_variant_ref_sink(g_variant_new_string("a'b")),
		g_variant_ref_sink(g_variant_new_object_path("/a")),
		g_variant_ref_sink(g_variant_new_signature("as")),
		g_variant_ref_sink(g_variant_new_bytestring("hi")),
		g_variant_ref_sink(g_variant_new_strv((const gchar *[]){ "", "x", NULL }, -1)),
		g_variant_ref_sink(g_variant_new_tuple((GVariant *[]){ g_variant_new_int32(1),
			g_variant_new_string("x") }, 2)),
		g_variant_ref_sink(g_variant_new_maybe(G_VARIANT_TYPE_INT32, NULL)),
		g_variant_ref_sink(g_variant_new_maybe(G_VARIANT_TYPE_INT32,
			g_variant_new_int32(4))),
		g_variant_ref_sink(g_variant_new("{si}", "k", 9)),
	};
	for (gsize vi = 0; vi < G_N_ELEMENTS(values); vi++) {
		GVariant *v = values[vi];
		gchar *pr = g_variant_print(v, TRUE);
		assert(pr != NULL);
		GError *e2 = NULL;
		GVariant *round = g_variant_parse(g_variant_get_type(v), pr, NULL, NULL, &e2);
		if (!round) {
			fprintf(stderr, "parse failed for type %s text %s: %s\n",
				g_variant_get_type_string(v), pr,
				e2 ? e2->message : "?");
		}
		assert(e2 == NULL && round != NULL);
		assert(g_variant_equal(v, round));
		g_variant_unref(round);
		g_free(pr);

		GString *gs = g_string_new("pre:");
		GString *ret = g_variant_print_string(v, gs, FALSE);
		assert(ret == gs && gs->len > 4);
		g_string_free(gs, TRUE);
		g_variant_unref(v);
	}

	GVariant *three = g_variant_ref_sink(g_variant_new_int32(3));
	gchar *printed = g_variant_print(three, FALSE);
	assert(printed && strcmp(printed, "3") == 0);
	g_free(printed);
	g_variant_unref(three);
}

struct NotifyData {
	gint count;
};

static void notify_cb(gpointer data)
{
	struct NotifyData *nd = data;
	nd->count++;
}

static void test_serialization(void)
{
	GVariantBuilder b;
	g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&b, "{sv}", "k", g_variant_new_int32(9));
	g_variant_builder_add(&b, "{sv}", "long", g_variant_new_string("hello"));
	GVariant *dict = g_variant_ref_sink(g_variant_builder_end(&b));
	g_variant_builder_clear(&b);
	GVariant *values[] = {
		g_variant_ref_sink(g_variant_new_int32(0x12345678)),
		g_variant_ref_sink(g_variant_new_tuple((GVariant *[]){
			g_variant_new_int32(7), g_variant_new_string("xy") }, 2)),
		g_variant_ref_sink(g_variant_new_array(G_VARIANT_TYPE("(is)"),
			(GVariant *[]){
				g_variant_new_tuple((GVariant *[]){ g_variant_new_int32(1),
					g_variant_new_string("aa") }, 2),
				g_variant_new_tuple((GVariant *[]){ g_variant_new_int32(2),
					g_variant_new_string("b") }, 2) }, 2)),
		dict,
		g_variant_ref_sink(g_variant_new_maybe(G_VARIANT_TYPE_STRING,
			g_variant_new_string("just"))),
		g_variant_ref_sink(g_variant_new_variant(g_variant_new_int32(3))),
		g_variant_ref_sink(g_variant_new_bytestring("bytes")),
		g_variant_ref_sink(g_variant_new_strv((const gchar *[]){ "a", "bc", NULL }, -1)),
	};
	for (gsize i = 0; i < G_N_ELEMENTS(values); i++) {
		GVariant *v = values[i];
		assert(g_variant_is_normal_form(v));
		gsize sz = g_variant_get_size(v);
		assert(sz > 0);
		const guint8 *data = g_variant_get_data(v);
		assert(data != NULL);
		assert(g_variant_get_data(v) == data);
		GBytes *bytes = g_variant_get_data_as_bytes(v);
		assert(bytes != NULL);
		gsize bsz = 0;
		const guint8 *bdata = g_bytes_get_data(bytes, &bsz);
		assert(bsz == sz && memcmp(bdata, data, sz) == 0);
		GVariant *from_bytes = g_variant_new_from_bytes(g_variant_get_type(v),
								bytes, TRUE);
		assert(from_bytes && g_variant_equal(v, from_bytes));
		g_variant_unref(g_variant_ref_sink(from_bytes));
		g_bytes_unref(bytes);

		guint8 *stored = g_malloc(sz);
		g_variant_store(v, stored);
		assert(memcmp(stored, data, sz) == 0);
		struct NotifyData nd = { 0 };
		GVariant *from_data = g_variant_new_from_data(g_variant_get_type(v),
							      stored, sz, TRUE,
							      notify_cb, &nd);
		assert(from_data && g_variant_equal(v, from_data));
		assert(g_variant_is_normal_form(from_data));
		g_variant_ref_sink(from_data);
		g_variant_unref(from_data);
		assert(nd.count == 1);
		g_free(stored);

		GVariant *norm = g_variant_get_normal_form(v);
		assert(norm && g_variant_equal(v, norm) && !g_variant_is_floating(norm));
		g_variant_unref(norm);
		g_variant_unref(v);
	}

	GVariant *iv = g_variant_ref_sink(g_variant_new_int32(0x12345678));
	GVariant *swapped = g_variant_byteswap(iv);
	assert(swapped && !g_variant_is_floating(swapped));
	assert((guint32)g_variant_get_int32(swapped) == 0x78563412u);
	assert(g_variant_is_normal_form(swapped));
	g_variant_unref(swapped);
	g_variant_unref(iv);
	GVariant *tv = g_variant_parse(G_VARIANT_TYPE("(iu)"),
				       "(0x12345678, 0x00000005)", NULL, NULL, NULL);
	assert(tv != NULL);
	GVariant *tsw = g_variant_byteswap(tv);
	GVariant *tchild = g_variant_get_child_value(tsw, 0);
	assert((guint32)g_variant_get_int32(tchild) == 0x78563412u);
	g_variant_unref(tchild);
	tchild = g_variant_get_child_value(tsw, 1);
	assert(g_variant_get_uint32(tchild) == 0x05000000u);
	g_variant_unref(tchild);
	g_variant_unref(tsw);
	g_variant_unref(tv);
}

static void test_floating_and_compare(void)
{
	GVariant *a = g_variant_new_int32(10);
	assert(g_variant_is_floating(a));
	GVariant *b = g_variant_ref_sink(a);
	assert(b == a && !g_variant_is_floating(a));
	g_variant_unref(a);
	GVariant *ta = g_variant_new_int32(11);
	assert(g_variant_is_floating(ta));
	GVariant *t = g_variant_take_ref(ta);
	assert(t == ta && !g_variant_is_floating(ta));
	g_variant_unref(t);

	// Containers sink floating children.
	GVariant *child = g_variant_new_int32(1);
	GVariant *tup = g_variant_new_tuple(&child, 1);
	assert(!g_variant_is_floating(child));
	GVariant *tr = g_variant_ref_sink(tup);
	g_variant_unref(tr);

	GVariant *i1 = g_variant_ref_sink(g_variant_new_int32(1));
	GVariant *i2 = g_variant_ref_sink(g_variant_new_int32(1));
	GVariant *i3 = g_variant_ref_sink(g_variant_new_int32(2));
	assert(g_variant_equal(i1, i2));
	assert(!g_variant_equal(i1, i3));
	assert(g_variant_hash(i1) == g_variant_hash(i2));
	assert(g_variant_compare(i1, i2) == 0);
	assert(g_variant_compare(i1, i3) < 0);
	assert(g_variant_compare(i3, i1) > 0);

	GVariantBuilder db;
	g_variant_builder_init(&db, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&db, "{sv}", "x", g_variant_new_int32(1));
	GVariant *d1 = g_variant_ref_sink(g_variant_builder_end(&db));
	g_variant_builder_clear(&db);
	g_variant_builder_init(&db, G_VARIANT_TYPE("a{sv}"));
	g_variant_builder_add(&db, "{sv}", "x", g_variant_new_int32(1));
	GVariant *d2 = g_variant_ref_sink(g_variant_builder_end(&db));
	g_variant_builder_clear(&db);
	assert(g_variant_equal(d1, d2));
	g_variant_unref(d1);
	g_variant_unref(d2);
	g_variant_unref(i1);
	g_variant_unref(i2);
	g_variant_unref(i3);
}

int main(void)
{
	test_types();
	test_scalars_strings_arrays();
	test_containers();
	test_builders();
	test_iterators();
	test_dictionaries();
	test_formats();
	test_parse_print();
	test_serialization();
	test_floating_and_compare();
	printf("test-gvariant-extra: OK\n");
	return 0;
}
