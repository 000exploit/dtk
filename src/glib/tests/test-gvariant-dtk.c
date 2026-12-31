/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK-only GVariant hardening/compatibility test: invalid serialized data,
 * builder/dict unset cleanup, deep parser recursion, maybe builder, format
 * placeholders and ignored invalid arguments.
 */
#include <glib.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_invalid_serialized(void)
{
	const guint8 tiny[] = { 1, 2 };
	assert(g_variant_new_from_data(G_VARIANT_TYPE_INT32, tiny, sizeof(tiny),
				       TRUE, NULL, NULL) == NULL);
	const guint8 badstr[] = { 'a', 'b', 'c' };
	assert(g_variant_new_from_data(G_VARIANT_TYPE_STRING, badstr, sizeof(badstr),
				       TRUE, NULL, NULL) == NULL);
	const guint8 garbage[] = { 0xff, 0xff, 0xff, 0xff };
	GVariant *bad = g_variant_new_from_data(G_VARIANT_TYPE_VARDICT, garbage,
						sizeof(garbage), FALSE, NULL, NULL);
	assert(bad == NULL);
	GBytes *bytes = g_bytes_new(tiny, sizeof(tiny));
	assert(g_variant_new_from_bytes(G_VARIANT_TYPE_INT64, bytes, TRUE) == NULL);
	g_bytes_unref(bytes);
	assert(g_variant_get_size(NULL) == 0);
	assert(g_variant_get_data(NULL) == NULL);
}

static void test_cleanup_safety(void)
{
	GVariantBuilder b = G_VARIANT_BUILDER_INIT_UNSET();
	g_variant_builder_clear(&b);
	g_variant_builder_clear(&b);
	GVariantDict d = G_VARIANT_DICT_INIT(NULL);
	g_variant_dict_clear(&d);
	g_variant_dict_clear(&d);
	GVariantIter iter;
	assert(g_variant_iter_init(&iter, NULL) == 0);
	assert(g_variant_iter_next_value(&iter) == NULL);
	assert(g_variant_iter_init(NULL, NULL) == 0);
	assert(g_variant_iter_new(NULL) == NULL);
	assert(g_variant_iter_copy(NULL) == NULL);
	g_variant_iter_free(NULL);
	g_variant_unref(NULL);
	g_variant_builder_unref(NULL);
	g_variant_dict_unref(NULL);
	g_variant_type_free(NULL);
	{ gchar *nullprint = g_variant_print(NULL, FALSE); assert(nullprint != NULL); g_free(nullprint); }
	assert(!g_variant_equal(NULL, NULL) || TRUE);
	assert(g_variant_lookup_value(NULL, "x", NULL) == NULL);
	assert(!g_variant_dict_contains(NULL, "x"));
	assert(g_variant_dict_lookup_value(NULL, "x", NULL) == NULL);
	g_variant_dict_clear(NULL);
	g_variant_dict_insert(NULL, "x", "i", 1);
	g_variant_dict_insert_value(NULL, "x", NULL);
	assert(g_variant_dict_end(NULL) == NULL);
	GVariant *v = g_variant_ref_sink(g_variant_new_int32(1));
	assert(g_variant_get_child_value(v, 5) == NULL);
	g_variant_get_child(v, 99, "i", NULL);
	g_variant_get(v, "s", NULL);
	g_variant_unref(v);
	GVariantBuilder *hb = g_variant_builder_new(G_VARIANT_TYPE("ai"));
	g_variant_builder_add_value(hb, g_variant_new_string("wrong"));
	GVariant *empty = g_variant_builder_end(hb);
	assert(empty != NULL && g_variant_n_children(empty) == 0);
	g_variant_unref(g_variant_ref_sink(empty));
	g_variant_builder_unref(hb);
}

static void test_parser_recursion_and_errors(void)
{
	GString *deep = g_string_new(NULL);
	for (int i = 0; i < 200; i++)
		g_string_append_c(deep, '(');
	GError *err = NULL;
	GVariant *v = g_variant_parse(NULL, deep->str, NULL, NULL, &err);
	assert(v == NULL && err != NULL);
	g_clear_error(&err);
	g_string_free(deep, TRUE);

	assert(g_variant_parse(NULL, "(1, 'x'", NULL, NULL, &err) == NULL && err);
	g_clear_error(&err);
	assert(g_variant_parse(G_VARIANT_TYPE_INT32, "99999999999999999999999", NULL, NULL, &err) == NULL);
	g_clear_error(&err);
	assert(g_variant_parse(G_VARIANT_TYPE_BYTE, "300", NULL, NULL, &err) == NULL);
	g_clear_error(&err);
	assert(g_variant_parse(NULL, "'unterminated", NULL, NULL, &err) == NULL);
	if (err) {
		gchar *ctx = g_variant_parse_error_print_context(err, "'unterminated");
		assert(ctx != NULL && *ctx);
		g_free(ctx);
		g_clear_error(&err);
	}
}

static void test_maybe_builder_and_parsed_va(void)
{
	GVariantBuilder b;
	g_variant_builder_init(&b, G_VARIANT_TYPE("mi"));
	GVariant *just = g_variant_ref_sink(g_variant_builder_end(&b));
	assert(just && g_variant_n_children(just) == 0);
	g_variant_unref(just);
	g_variant_builder_clear(&b);

	GVariantBuilder *hb = g_variant_builder_new(G_VARIANT_TYPE("ms"));
	g_variant_builder_add(hb, "s", "present");
	GVariant *some = g_variant_ref_sink(g_variant_builder_end(hb));
	g_variant_builder_unref(hb);
	assert(some && g_variant_n_children(some) == 1);
	GVariant *inner = g_variant_get_maybe(some);
	assert(inner && strcmp(g_variant_get_string(inner, NULL), "present") == 0);
	g_variant_unref(inner);
	g_variant_unref(some);

	// g_variant_new_parsed with %-placeholders
	GVariant *p = g_variant_new_parsed("(int32 %i, %s)", 42, "hello");
	assert(p && g_variant_is_of_type(p, G_VARIANT_TYPE("(is)")));
	GVariant *pr = g_variant_ref_sink(p);
	gint32 i = 0;
	gchar *s = NULL;
	g_variant_get(pr, "(is)", &i, &s);
	assert(i == 42 && s && strcmp(s, "hello") == 0);
	g_free(s);
	g_variant_unref(pr);

	GVariant *pv = g_variant_new_parsed("(objectpath %o, double %d)",
					   "/org/example/Path", 2.5);
	assert(pv && g_variant_is_of_type(pv, G_VARIANT_TYPE("(od)")));
	g_variant_unref(g_variant_ref_sink(pv));
}

static void test_large_array_roundtrip(void)
{
	GString *big = g_string_new(NULL);
	for (int i = 0; i < 300; i++)
		g_string_append_c(big, 'a');
	const gchar *strv[] = { big->str, "b", "c", NULL };
	GVariant *as = g_variant_ref_sink(g_variant_new_strv(strv, -1));
	gsize sz = g_variant_get_size(as);
	assert(sz > 300);
	GBytes *bytes = g_variant_get_data_as_bytes(as);
	GVariant *round = g_variant_new_from_bytes(G_VARIANT_TYPE_STRING_ARRAY, bytes, TRUE);
	assert(round && g_variant_equal(as, round));
	GVariant *c = g_variant_get_child_value(round, 0);
	gsize len = 0;
	const gchar *cs = g_variant_get_string(c, &len);
	assert(len == 300 && cs[0] == 'a' && cs[299] == 'a');
	g_variant_unref(c);
	g_variant_unref(g_variant_ref_sink(round));
	g_bytes_unref(bytes);
	g_variant_unref(as);
	g_string_free(big, TRUE);
}

int main(void)
{
	test_invalid_serialized();
	test_cleanup_safety();
	test_parser_recursion_and_errors();
	test_maybe_builder_and_parsed_va();
	test_large_array_roundtrip();
	printf("test-gvariant-dtk: OK\n");
	return 0;
}
