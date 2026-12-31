/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GResource test (DTK and system GLib/GIO 2.90).
 * Uses prebuilt resource bundles covering text, binary, empty files, nested
 * directories and a zlib-compressed entry, so no build-time host tool is
 * required. Also exercises the GStaticResource lazy registration path.
 */
#include <gio/gio.h>
#include <gio/gresource.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const guint8 fixture_main[] = {
	0x47, 0x56, 0x61, 0x72, 0x69, 0x61, 0x6e, 0x74, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x1c, 0x01, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x28, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
	0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00,
	0x07, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x32, 0x90, 0x27, 0x0a,
	0x04, 0x00, 0x00, 0x00, 0x1c, 0x01, 0x00, 0x00, 0x09, 0x00, 0x76, 0x00,
	0x28, 0x01, 0x00, 0x00, 0x38, 0x01, 0x00, 0x00, 0x1f, 0xa7, 0x7f, 0x8d,
	0x07, 0x00, 0x00, 0x00, 0x38, 0x01, 0x00, 0x00, 0x0a, 0x00, 0x76, 0x00,
	0x48, 0x01, 0x00, 0x00, 0x5e, 0x01, 0x00, 0x00, 0x4b, 0x50, 0x90, 0x0b,
	0x05, 0x00, 0x00, 0x00, 0x5e, 0x01, 0x00, 0x00, 0x04, 0x00, 0x4c, 0x00,
	0x64, 0x01, 0x00, 0x00, 0x68, 0x01, 0x00, 0x00, 0x86, 0xf9, 0xd2, 0xd4,
	0x02, 0x00, 0x00, 0x00, 0x68, 0x01, 0x00, 0x00, 0x08, 0x00, 0x4c, 0x00,
	0x70, 0x01, 0x00, 0x00, 0x74, 0x01, 0x00, 0x00, 0x35, 0x42, 0x53, 0xbb,
	0x03, 0x00, 0x00, 0x00, 0x74, 0x01, 0x00, 0x00, 0x05, 0x00, 0x4c, 0x00,
	0x7c, 0x01, 0x00, 0x00, 0x8c, 0x01, 0x00, 0x00, 0xd4, 0xb5, 0x02, 0x00,
	0xff, 0xff, 0xff, 0xff, 0x8c, 0x01, 0x00, 0x00, 0x01, 0x00, 0x4c, 0x00,
	0x90, 0x01, 0x00, 0x00, 0x94, 0x01, 0x00, 0x00, 0x17, 0x0f, 0x47, 0xbe,
	0x04, 0x00, 0x00, 0x00, 0x94, 0x01, 0x00, 0x00, 0x09, 0x00, 0x76, 0x00,
	0xa0, 0x01, 0x00, 0x00, 0xbc, 0x01, 0x00, 0x00, 0xce, 0x62, 0x24, 0xdb,
	0x04, 0x00, 0x00, 0x00, 0xbc, 0x01, 0x00, 0x00, 0x04, 0x00, 0x4c, 0x00,
	0xc0, 0x01, 0x00, 0x00, 0xc4, 0x01, 0x00, 0x00, 0xb5, 0x77, 0x10, 0xb7,
	0x04, 0x00, 0x00, 0x00, 0xc4, 0x01, 0x00, 0x00, 0x07, 0x00, 0x76, 0x00,
	0xd0, 0x01, 0x00, 0x00, 0xe4, 0x01, 0x00, 0x00, 0x65, 0x6d, 0x70, 0x74,
	0x79, 0x2e, 0x74, 0x78, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x75, 0x75, 0x61, 0x79, 0x29,
	0x6e, 0x65, 0x73, 0x74, 0x65, 0x64, 0x2e, 0x74, 0x78, 0x74, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x6e, 0x65, 0x73, 0x74, 0x65, 0x64, 0x00, 0x00, 0x28, 0x75, 0x75, 0x61,
	0x79, 0x29, 0x6f, 0x72, 0x67, 0x2f, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
	0x65, 0x78, 0x61, 0x6d, 0x70, 0x6c, 0x65, 0x2f, 0x04, 0x00, 0x00, 0x00,
	0x54, 0x65, 0x73, 0x74, 0x2f, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00,
	0x2f, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c,
	0x6f, 0x2e, 0x74, 0x78, 0x74, 0x00, 0x00, 0x00, 0x0c, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x20, 0x77, 0x6f,
	0x72, 0x6c, 0x64, 0x0a, 0x00, 0x00, 0x28, 0x75, 0x75, 0x61, 0x79, 0x29,
	0x73, 0x75, 0x62, 0x2f, 0x01, 0x00, 0x00, 0x00, 0x62, 0x69, 0x6e, 0x2e,
	0x64, 0x61, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0xff, 0x00, 0x00, 0x28, 0x75,
	0x75, 0x61, 0x79, 0x29,
};

static const guint8 fixture_comp[] = {
	0x47, 0x56, 0x61, 0x72, 0x69, 0x61, 0x6e, 0x74, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0xac, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x28, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00,
	0x05, 0x00, 0x00, 0x00, 0xf7, 0x89, 0x87, 0x0b, 0x02, 0x00, 0x00, 0x00,
	0xac, 0x00, 0x00, 0x00, 0x02, 0x00, 0x4c, 0x00, 0xb0, 0x00, 0x00, 0x00,
	0xb4, 0x00, 0x00, 0x00, 0x6b, 0x30, 0x95, 0xce, 0x03, 0x00, 0x00, 0x00,
	0xb4, 0x00, 0x00, 0x00, 0x07, 0x00, 0x76, 0x00, 0xc0, 0x00, 0x00, 0x00,
	0xd8, 0x00, 0x00, 0x00, 0xd4, 0xb5, 0x02, 0x00, 0xff, 0xff, 0xff, 0xff,
	0xd8, 0x00, 0x00, 0x00, 0x01, 0x00, 0x4c, 0x00, 0xdc, 0x00, 0x00, 0x00,
	0xe0, 0x00, 0x00, 0x00, 0x13, 0x16, 0x0f, 0x32, 0x00, 0x00, 0x00, 0x00,
	0xe0, 0x00, 0x00, 0x00, 0x05, 0x00, 0x4c, 0x00, 0xe8, 0x00, 0x00, 0x00,
	0xf0, 0x00, 0x00, 0x00, 0x90, 0x5f, 0x3f, 0xec, 0x03, 0x00, 0x00, 0x00,
	0xf0, 0x00, 0x00, 0x00, 0x08, 0x00, 0x76, 0x00, 0xf8, 0x00, 0x00, 0x00,
	0x23, 0x01, 0x00, 0x00, 0x74, 0x2f, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
	0x72, 0x61, 0x77, 0x2e, 0x74, 0x78, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x72, 0x61, 0x77, 0x20,
	0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x28, 0x75, 0x75, 0x61, 0x79, 0x29,
	0x2f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x63, 0x72, 0x65, 0x73,
	0x2f, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
	0x63, 0x6f, 0x6d, 0x70, 0x2e, 0x74, 0x78, 0x74, 0xaa, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x78, 0xda, 0x4b, 0xce, 0xcf, 0x2d, 0x28, 0x4a,
	0x2d, 0x2e, 0x4e, 0x4d, 0x51, 0xc8, 0x48, 0xcd, 0xc9, 0xc9, 0x57, 0x48,
	0x1e, 0xac, 0x02, 0x00, 0xf4, 0x28, 0x41, 0x5b, 0x00, 0x28, 0x75, 0x75,
	0x61, 0x79, 0x29,
};

static gboolean strv_contains(char *const *strv, const char *needle)
{
	if (!strv)
		return FALSE;
	for (gsize i = 0; strv[i]; i++)
		if (strcmp(strv[i], needle) == 0)
			return TRUE;
	return FALSE;
}

static gsize strv_len(char *const *strv)
{
	gsize n = 0;
	if (!strv)
		return 0;
	while (strv[n])
		n++;
	return n;
}

static void expect_not_found(GError *error)
{
	assert(error != NULL);
	assert(g_error_matches(error, G_RESOURCE_ERROR,
			       G_RESOURCE_ERROR_NOT_FOUND));
}

static void test_direct_resource(void)
{
	GError *error = NULL;
	GBytes *bundle = g_bytes_new_static(fixture_main, sizeof(fixture_main));
	GResource *res = g_resource_new_from_data(bundle, &error);
	assert(res != NULL && error == NULL);
	assert(G_TYPE_RESOURCE == g_resource_get_type());
	/* Resource keeps its own reference to the bundle. */
	g_bytes_unref(bundle);

	GResource *res2 = g_resource_ref(res);
	assert(res2 == res);
	g_resource_unref(res2);

	gsize size = 0;
	guint32 flags = 1;
	assert(g_resource_get_info(res, "/org/example/Test/hello.txt",
				   G_RESOURCE_LOOKUP_FLAGS_NONE, &size, &flags,
				   &error));
	assert(error == NULL && size == 12 && flags == G_RESOURCE_FLAGS_NONE);

	GBytes *bytes = g_resource_lookup_data(res, "/org/example/Test/hello.txt",
					       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	gsize got = 0;
	const guint8 *p = g_bytes_get_data(bytes, &got);
	assert(got == 12 && memcmp(p, "hello world\n", 12) == 0);
	assert(p[got] == 0);
	g_bytes_unref(bytes);

	bytes = g_resource_lookup_data(res, "/org/example/Test/bin.dat",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	const guint8 bin_expected[] = { 0x00, 0x01, 0x02, 0xff };
	p = g_bytes_get_data(bytes, &got);
	assert(got == sizeof(bin_expected) && memcmp(p, bin_expected, got) == 0);
	g_bytes_unref(bytes);

	/* Empty file */
	bytes = g_resource_lookup_data(res, "/org/example/Test/empty.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	p = g_bytes_get_data(bytes, &got);
	assert(got == 0 && p != NULL && p[0] == 0);
	g_bytes_unref(bytes);
	assert(g_resource_get_info(res, "/org/example/Test/empty.txt",
				   G_RESOURCE_LOOKUP_FLAGS_NONE, &size, &flags,
				   &error));
	assert(size == 0 && flags == G_RESOURCE_FLAGS_NONE);

	/* Nested directory and trailing slashes */
	bytes = g_resource_lookup_data(res, "/org/example/Test/sub/nested.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	p = g_bytes_get_data(bytes, &got);
	assert(got == 6 && memcmp(p, "nested", 6) == 0);
	g_bytes_unref(bytes);

	char **children = g_resource_enumerate_children(res, "/org/example/Test",
							G_RESOURCE_LOOKUP_FLAGS_NONE,
							&error);
	assert(children != NULL && error == NULL);
	assert(strv_len(children) == 4);
	assert(strv_contains(children, "hello.txt"));
	assert(strv_contains(children, "bin.dat"));
	assert(strv_contains(children, "empty.txt"));
	assert(strv_contains(children, "sub/"));
	g_strfreev(children);

	children = g_resource_enumerate_children(res, "/org/example/Test/",
						 G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(children != NULL && error == NULL);
	assert(strv_contains(children, "sub/"));
	g_strfreev(children);

	children = g_resource_enumerate_children(res, "/org/example/Test/sub",
						 G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(children != NULL && error == NULL);
	assert(strv_len(children) == 1 && strcmp(children[0], "nested.txt") == 0);
	g_strfreev(children);

	children = g_resource_enumerate_children(res, "/org/example/Test/sub/",
						 G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(children != NULL && error == NULL);
	g_strfreev(children);

	children = g_resource_enumerate_children(res, "/org/example",
						 G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(children != NULL && error == NULL);
	assert(strv_len(children) == 1 && strcmp(children[0], "Test/") == 0);
	g_strfreev(children);

	assert(g_resource_has_children(res, "/org/example/Test"));
	assert(g_resource_has_children(res, "/org/example/Test/"));
	assert(g_resource_has_children(res, "/org/example/Test/sub"));
	assert(!g_resource_has_children(res, "/org/example/Test/hello.txt"));
	assert(!g_resource_has_children(res, "/org/example/Test/nope"));

	/* Open stream */
	GInputStream *stream = g_resource_open_stream(res, "/org/example/Test/hello.txt",
						      G_RESOURCE_LOOKUP_FLAGS_NONE,
						      &error);
	assert(stream != NULL && error == NULL);
	char buf[32] = { 0 };
	gsize nread = 0;
	assert(g_input_stream_read_all(stream, buf, sizeof(buf), &nread, NULL, &error));
	assert(error == NULL && nread == 12 && memcmp(buf, "hello world\n", 12) == 0);
	assert(g_input_stream_close(stream, NULL, &error));
	assert(error == NULL);
	g_object_unref(stream);

	/* Error paths */
	assert(g_resource_lookup_data(res, "/org/example/Test/missing.txt",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	assert(g_resource_open_stream(res, "/org/example/Test/missing.txt",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	assert(g_resource_enumerate_children(res, "/org/example/Test/missing",
					     G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	assert(g_resource_enumerate_children(res, "", G_RESOURCE_LOOKUP_FLAGS_NONE,
					     &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	assert(!g_resource_get_info(res, "/org/example/Test/missing.txt",
				    G_RESOURCE_LOOKUP_FLAGS_NONE, NULL, NULL, &error));
	expect_not_found(error);
	g_clear_error(&error);

	/* Looking up a directory as a file fails with NOT_FOUND like upstream. */
	assert(g_resource_lookup_data(res, "/org/example/Test/sub",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	g_resource_unref(res);
}

static void test_compressed_resource(void)
{
	GError *error = NULL;
	GBytes *bundle = g_bytes_new_static(fixture_comp, sizeof(fixture_comp));
	GResource *res = g_resource_new_from_data(bundle, &error);
	assert(res != NULL && error == NULL);
	g_bytes_unref(bundle);

	gsize size = 0;
	guint32 flags = 0;
	assert(g_resource_get_info(res, "/t/cres/comp.txt",
				   G_RESOURCE_LOOKUP_FLAGS_NONE, &size, &flags,
				   &error));
	assert(error == NULL && size == 170 && (flags & G_RESOURCE_FLAGS_COMPRESSED));

	GBytes *bytes = g_resource_lookup_data(res, "/t/cres/comp.txt",
					       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	gsize got = 0;
	const char *p = g_bytes_get_data(bytes, &got);
	assert(got == 170);
	for (gsize i = 0; i < 10; i++)
		assert(memcmp(p + i * 17, "compressed hello ", 17) == 0);
	assert(p[got] == 0);
	g_bytes_unref(bytes);

	/* Uncompressed entry alongside compressed entry */
	assert(g_resource_get_info(res, "/t/cres/raw.txt",
				   G_RESOURCE_LOOKUP_FLAGS_NONE, &size, &flags, &error));
	assert(error == NULL && size == 8 && flags == G_RESOURCE_FLAGS_NONE);
	bytes = g_resource_lookup_data(res, "/t/cres/raw.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	p = g_bytes_get_data(bytes, &got);
	assert(got == 8 && memcmp(p, "raw data", 8) == 0);
	g_bytes_unref(bytes);

	/* Streaming a compressed entry */
	GInputStream *stream = g_resource_open_stream(res, "/t/cres/comp.txt",
						      G_RESOURCE_LOOKUP_FLAGS_NONE,
						      &error);
	assert(stream != NULL && error == NULL);
	char buf[200] = { 0 };
	gsize nread = 0;
	assert(g_input_stream_read_all(stream, buf, sizeof(buf), &nread, NULL, &error));
	assert(error == NULL && nread == 170);
	assert(memcmp(buf, "compressed hello ", 17) == 0);
	assert(g_input_stream_close(stream, NULL, &error));
	assert(error == NULL);
	g_object_unref(stream);

	char **children = g_resource_enumerate_children(res, "/t/cres",
							G_RESOURCE_LOOKUP_FLAGS_NONE,
							&error);
	assert(children != NULL && error == NULL && strv_len(children) == 2);
	assert(strv_contains(children, "comp.txt"));
	assert(strv_contains(children, "raw.txt"));
	g_strfreev(children);

	g_resource_unref(res);
}

static void test_registry(void)
{
	GError *error = NULL;
	GBytes *main_bundle = g_bytes_new_static(fixture_main, sizeof(fixture_main));
	GBytes *comp_bundle = g_bytes_new_static(fixture_comp, sizeof(fixture_comp));
	GResource *main_res = g_resource_new_from_data(main_bundle, &error);
	GResource *comp_res = g_resource_new_from_data(comp_bundle, &error);
	g_bytes_unref(main_bundle);
	g_bytes_unref(comp_bundle);
	assert(main_res != NULL && comp_res != NULL && error == NULL);

	/* Nothing registered yet */
	assert(g_resources_lookup_data("/org/example/Test/hello.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	g_resources_register(main_res);
	g_resources_register(comp_res);

	GBytes *bytes = g_resources_lookup_data("/org/example/Test/hello.txt",
						G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	gsize got = 0;
	assert(memcmp(g_bytes_get_data(bytes, &got), "hello world\n", 12) == 0 &&
	       got == 12);
	g_bytes_unref(bytes);

	assert(g_resources_get_info("/t/cres/comp.txt", G_RESOURCE_LOOKUP_FLAGS_NONE,
				    &got, NULL, &error));
	assert(error == NULL && got == 170);

	assert(g_resources_has_children("/org/example/Test"));
	assert(!g_resources_has_children("/org/example/Test/nope"));

	/* Merged global enumeration across registered bundles */
	char **children = g_resources_enumerate_children("/org/example/Test",
							 G_RESOURCE_LOOKUP_FLAGS_NONE,
							 &error);
	assert(children != NULL && error == NULL && strv_len(children) == 4);
	g_strfreev(children);
	children = g_resources_enumerate_children("/",
						  G_RESOURCE_LOOKUP_FLAGS_NONE,
						  &error);
	assert(children != NULL && error == NULL);
	assert(strv_contains(children, "org/"));
	assert(strv_contains(children, "t/"));
	g_strfreev(children);

	/* Duplicate registration adds another reference; two unregisters remove both. */
	g_resources_register(main_res);
	g_resources_unregister(main_res);
	bytes = g_resources_lookup_data("/org/example/Test/hello.txt",
					G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	g_bytes_unref(bytes);
	g_resources_unregister(main_res);
	assert(g_resources_lookup_data("/org/example/Test/hello.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	/* comp_res still registered */
	GInputStream *stream = g_resources_open_stream("/t/cres/raw.txt",
						       G_RESOURCE_LOOKUP_FLAGS_NONE,
						       &error);
	assert(stream != NULL && error == NULL);
	g_object_unref(stream);

	g_resources_unregister(comp_res);
	g_resource_unref(main_res);
	g_resource_unref(comp_res);
}

static void test_static_resource(void)
{
	GError *error = NULL;
	GStaticResource sr = { fixture_main, sizeof(fixture_main), NULL, NULL, NULL };

	/* Uninitialized descriptor has no resource and is not registered. */
	assert(g_static_resource_get_resource(&sr) == NULL);
	assert(g_resources_lookup_data("/org/example/Test/hello.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);

	g_static_resource_init(&sr);
	GResource *res = g_static_resource_get_resource(&sr);
	assert(res != NULL);
	assert(res == g_static_resource_get_resource(&sr));
	assert(g_resource_ref(res) == res);
	g_resource_unref(res);

	GBytes *bytes = g_resources_lookup_data("/org/example/Test/hello.txt",
						G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	gsize got = 0;
	const void *data = g_bytes_get_data(bytes, &got);
	assert(got == 12 && memcmp(data, "hello world\n", 12) == 0);
	g_bytes_unref(bytes);

	GInputStream *stream = g_resources_open_stream("/org/example/Test/sub/nested.txt",
						       G_RESOURCE_LOOKUP_FLAGS_NONE,
						       &error);
	assert(stream != NULL && error == NULL);
	char buf[16] = { 0 };
	gsize nread = 0;
	assert(g_input_stream_read_all(stream, buf, sizeof(buf), &nread, NULL, &error));
	assert(error == NULL && nread == 6 && memcmp(buf, "nested", 6) == 0);
	g_object_unref(stream);

	g_static_resource_fini(&sr);
	assert(g_static_resource_get_resource(&sr) == NULL);
	assert(g_resources_lookup_data("/org/example/Test/hello.txt",
				       G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	expect_not_found(error);
	g_clear_error(&error);
}

static void test_invalid_data(void)
{
	GError *error = NULL;
	GBytes *empty = g_bytes_new_static("", 0);
	assert(g_resource_new_from_data(empty, &error) == NULL);
	assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
						G_RESOURCE_ERROR_INTERNAL));
	g_clear_error(&error);
	g_bytes_unref(empty);

	const guint8 junk[] = "not a resource bundle at all";
	GBytes *bad = g_bytes_new_static(junk, sizeof(junk));
	assert(g_resource_new_from_data(bad, &error) == NULL);
	assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
						G_RESOURCE_ERROR_INTERNAL));
	g_clear_error(&error);
	g_bytes_unref(bad);

	/* Truncated valid header: DTK rejects it eagerly; newer upstream GLib
	 * may accept construction lazily, but lookup must still fail cleanly. */
	GBytes *trunc = g_bytes_new_static(fixture_main, 40);
	GResource *trunc_res = g_resource_new_from_data(trunc, &error);
	if (trunc_res) {
		assert(error == NULL);
		assert(g_resource_lookup_data(trunc_res,
					      "/org/example/Test/hello.txt",
					      G_RESOURCE_LOOKUP_FLAGS_NONE,
					      &error) == NULL);
		assert(error != NULL);
		g_clear_error(&error);
		g_resource_unref(trunc_res);
	} else {
		assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
							G_RESOURCE_ERROR_INTERNAL));
		g_clear_error(&error);
	}
	g_bytes_unref(trunc);

	assert(g_resource_load("/nonexistent/dtk/resource/path.gresource", &error) == NULL);
	assert(error != NULL);
	g_clear_error(&error);
}

static void test_load_file(void)
{
	char tmpl[] = "/tmp/dtk-gresource-test-XXXXXX";
	char *dir = mkdtemp(tmpl);
	assert(dir != NULL);
	gchar *path = g_build_filename(dir, "bundle.gresource", NULL);
	GError *error = NULL;
	/* g_file_set_contents is not part of the shared GIO subset, use stdio. */
	FILE *f = fopen(path, "wb");
	assert(f != NULL);
	assert(fwrite(fixture_main, 1, sizeof(fixture_main), f) == sizeof(fixture_main));
	assert(fclose(f) == 0);

	GResource *res = g_resource_load(path, &error);
	assert(res != NULL && error == NULL);
	GBytes *bytes = g_resource_lookup_data(res, "/org/example/Test/bin.dat",
					       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	gsize got = 0;
	g_bytes_get_data(bytes, &got);
	assert(got == 4);
	g_bytes_unref(bytes);
	g_resource_unref(res);
	unlink(path);
	rmdir(dir);
	g_free(path);
}


#if defined(DTK_GLIB_BUILD) || defined(DTK_GIO_BUILD)
static const guint8 fixture_large_comp[] = {
	0x47, 0x56, 0x61, 0x72, 0x69, 0x61, 0x6e, 0x74, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x74, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x28, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x07, 0x2a, 0x29, 0x9f,
	0x01, 0x00, 0x00, 0x00, 0x74, 0x00, 0x00, 0x00, 0x09, 0x00, 0x76, 0x00,
	0x80, 0x00, 0x00, 0x00, 0xf3, 0x01, 0x00, 0x00, 0x2e, 0x78, 0xb9, 0x28,
	0x02, 0x00, 0x00, 0x00, 0xf3, 0x01, 0x00, 0x00, 0x06, 0x00, 0x4c, 0x00,
	0xfc, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0xd4, 0xb5, 0x02, 0x00,
	0xff, 0xff, 0xff, 0xff, 0x00, 0x02, 0x00, 0x00, 0x01, 0x00, 0x4c, 0x00,
	0x04, 0x02, 0x00, 0x00, 0x08, 0x02, 0x00, 0x00, 0x6c, 0x61, 0x72, 0x67,
	0x65, 0x2e, 0x74, 0x78, 0x74, 0x00, 0x00, 0x00, 0x70, 0x11, 0x01, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x78, 0xda, 0xed, 0xcf, 0xbb, 0x09, 0xc2, 0x50,
	0x14, 0x00, 0xd0, 0xde, 0x29, 0xee, 0x08, 0x31, 0xfe, 0x16, 0x48, 0x67,
	0x9b, 0x05, 0x02, 0x3e, 0xf5, 0x81, 0x84, 0x10, 0x22, 0x04, 0xa7, 0xcf,
	0x06, 0x5e, 0x48, 0x7d, 0xea, 0x53, 0x9d, 0xae, 0xbf, 0xc7, 0xeb, 0x57,
	0xa7, 0x78, 0x97, 0xe1, 0x51, 0xe6, 0x78, 0xd6, 0x75, 0xf9, 0xce, 0x25,
	0x3e, 0x75, 0x2c, 0xd1, 0x34, 0x87, 0xee, 0xaf, 0x1f, 0x13, 0x6f, 0x13,
	0x3f, 0x25, 0x7e, 0x4e, 0xfc, 0x92, 0xf8, 0x35, 0xf1, 0x5b, 0xe2, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfb, 0xfe, 0x1b, 0xb8, 0x79, 0xf6, 0x50,
	0x00, 0x28, 0x75, 0x75, 0x61, 0x79, 0x29, 0x6c, 0x61, 0x72, 0x67, 0x65,
	0x2f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2f, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00,
};

static guint8 expected_large_byte(gsize i)
{
	static const char fmtstr[] = "DTK gzip header fixture line %02d\n";
	static guint8 payload[257];
	static gboolean ready = FALSE;
	if (!ready) {
		gsize pos = 0;
		for (int n = 0; n < 8; n++) {
			int w = snprintf((char *)payload + pos, sizeof(payload) - pos,
					 fmtstr, n);
			assert(w > 0);
			pos += (gsize)w;
		}
		assert(pos == 256);
		ready = TRUE;
	}
	return payload[i % 256];
}

static void test_large_compressed_resource(void)
{
	GError *error = NULL;
	GBytes *bundle = g_bytes_new_static(fixture_large_comp, sizeof(fixture_large_comp));
	GResource *res = g_resource_new_from_data(bundle, &error);
	assert(res != NULL && error == NULL);
	g_bytes_unref(bundle);

	gsize size = 0;
	guint32 flags = 0;
	assert(g_resource_get_info(res, "/large/large.txt", G_RESOURCE_LOOKUP_FLAGS_NONE,
				   &size, &flags, &error));
	assert(error == NULL && size == 70000 && (flags & G_RESOURCE_FLAGS_COMPRESSED));

	GBytes *bytes = g_resource_lookup_data(res, "/large/large.txt",
					       G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	assert(bytes != NULL && error == NULL);
	gsize got = 0;
	const guint8 *p = g_bytes_get_data(bytes, &got);
	assert(got == 70000 && p[got] == 0);
	for (gsize i = 0; i < got; i++)
		assert(p[i] == expected_large_byte(i));
	g_bytes_unref(bytes);

	GInputStream *stream = g_resource_open_stream(res, "/large/large.txt",
						      G_RESOURCE_LOOKUP_FLAGS_NONE,
						      &error);
	assert(stream != NULL && error == NULL);
	guint8 chunk[4096];
	gsize total = 0;
	for (;;) {
		gsize n = 0;
		assert(g_input_stream_read_all(stream, chunk, 997, &n, NULL, &error));
		assert(error == NULL);
		if (n == 0)
			break;
		for (gsize i = 0; i < n; i++)
			assert(chunk[i] == expected_large_byte(total + i));
		total += n;
	}
	assert(total == 70000);
	assert(g_input_stream_close(stream, NULL, &error));
	g_object_unref(stream);

	/* Corrupt compressed payload (checksum byte) must fail safely. */
	guint8 bad[sizeof(fixture_comp)];
	memcpy(bad, fixture_comp, sizeof(fixture_comp));
	/* fixture_comp's compressed payload starts at offset 256 and ends at 283. */
	bad[283] ^= 0x5a;
	GBytes *bad_bundle = g_bytes_new_static(bad, sizeof(bad));
	GResource *bad_res = g_resource_new_from_data(bad_bundle, &error);
	assert(bad_res != NULL && error == NULL);
	g_bytes_unref(bad_bundle);
	assert(g_resource_lookup_data(bad_res, "/t/cres/comp.txt",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
						G_RESOURCE_ERROR_INTERNAL));
	g_clear_error(&error);
	assert(g_resource_open_stream(bad_res, "/t/cres/comp.txt",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
						G_RESOURCE_ERROR_INTERNAL));
	g_clear_error(&error);
	g_resource_unref(bad_res);

	/* Truncated compressed stream inside a structurally valid bundle. */
	guint8 trunc[sizeof(fixture_comp)];
	memcpy(trunc, fixture_comp, sizeof(trunc));
	/* Value of /t/cres/comp.txt starts at 248 (v_len 43): drop the last
	 * 4 compressed bytes (zlib trailer) and shrink the value end to 287. */
	guint32 new_end = 287;
	memcpy(trunc + 248, fixture_comp + 248, 8 + 24);
	trunc[280] = 0;
	memcpy(trunc + 281, fixture_comp + 285, 6);
	trunc[168] = (guint8)(new_end & 0xff);
	trunc[169] = (guint8)((new_end >> 8) & 0xff);
	trunc[170] = (guint8)((new_end >> 16) & 0xff);
	trunc[171] = (guint8)((new_end >> 24) & 0xff);
	GBytes *trunc_bundle = g_bytes_new_static(trunc, sizeof(trunc));
	GResource *trunc_res = g_resource_new_from_data(trunc_bundle, &error);
	assert(trunc_res != NULL && error == NULL);
	g_bytes_unref(trunc_bundle);
	assert(g_resource_lookup_data(trunc_res, "/t/cres/comp.txt",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
						G_RESOURCE_ERROR_INTERNAL));
	g_clear_error(&error);
	g_resource_unref(trunc_res);

	/* Declared uncompressed size smaller than actual output must fail. */
	guint8 small[sizeof(fixture_comp)];
	memcpy(small, fixture_comp, sizeof(small));
	small[248] = 169; /* sz = 170 -> 169 */
	small[249] = small[250] = small[251] = 0;
	GBytes *small_bundle = g_bytes_new_static(small, sizeof(small));
	GResource *small_res = g_resource_new_from_data(small_bundle, &error);
	assert(small_res != NULL && error == NULL);
	g_bytes_unref(small_bundle);
	assert(g_resource_lookup_data(small_res, "/t/cres/comp.txt",
				      G_RESOURCE_LOOKUP_FLAGS_NONE, &error) == NULL);
	assert(error != NULL && g_error_matches(error, G_RESOURCE_ERROR,
						G_RESOURCE_ERROR_INTERNAL));
	g_clear_error(&error);
	g_resource_unref(small_res);
	g_resource_unref(res);
}
#endif

int main(void)
{
	test_direct_resource();
	test_compressed_resource();
#if defined(DTK_GLIB_BUILD) || defined(DTK_GIO_BUILD)
	test_large_compressed_resource();
#endif
	test_registry();
	test_static_resource();
	test_invalid_data();
	test_load_file();
	printf("gresource tests passed\n");
	return 0;
}
