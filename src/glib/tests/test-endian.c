/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Host-endianness regression tests: endian conversion macros, checksum
 * digests and canonical little-endian serialization (GVariant, GDataStream).
 */
#include <glib.h>
#include <gio/gio.h>

#include <assert.h>
#include <string.h>

static void test_byte_order_macros(void)
{
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__)
	assert(G_BYTE_ORDER == ((__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__) ?
				G_BIG_ENDIAN : G_LITTLE_ENDIAN));
#endif

	guint16 v16 = 0x1234;
	guint8 b2[2];
	guint16 l16 = GUINT16_TO_LE(v16);
	guint16 be16 = GUINT16_TO_BE(v16);
	memcpy(b2, &l16, 2);
	assert(b2[0] == 0x34 && b2[1] == 0x12);
	memcpy(b2, &be16, 2);
	assert(b2[0] == 0x12 && b2[1] == 0x34);
	assert(GUINT16_FROM_LE(l16) == v16);
	assert(GUINT16_FROM_BE(be16) == v16);
	assert(GUINT16_FROM_LE(GUINT16_TO_LE(0xabcd)) == 0xabcd);

	guint32 v32 = 0x12345678u;
	guint8 b4[4];
	guint32 l32 = GUINT32_TO_LE(v32);
	guint32 be32 = GUINT32_TO_BE(v32);
	memcpy(b4, &l32, 4);
	assert(b4[0] == 0x78 && b4[1] == 0x56 && b4[2] == 0x34 && b4[3] == 0x12);
	memcpy(b4, &be32, 4);
	assert(b4[0] == 0x12 && b4[1] == 0x34 && b4[2] == 0x56 && b4[3] == 0x78);
	assert(GUINT32_FROM_LE(l32) == v32);
	assert(GUINT32_FROM_BE(be32) == v32);
	assert(g_htonl(v32) == GUINT32_TO_BE(v32));
	assert(g_ntohl(g_htonl(v32)) == v32);
	assert(g_htons(0x1234) == GUINT16_TO_BE(0x1234));
	assert(g_ntohs(GUINT16_TO_BE(0xbeef)) == 0xbeef);

	guint64 v64 = 0x0123456789abcdefull;
	guint8 b8[8];
	guint64 l64 = GUINT64_TO_LE(v64);
	guint64 be64 = GUINT64_TO_BE(v64);
	memcpy(b8, &l64, 8);
	assert(b8[0] == 0xef && b8[1] == 0xcd && b8[2] == 0xab && b8[3] == 0x89 &&
	       b8[4] == 0x67 && b8[5] == 0x45 && b8[6] == 0x23 && b8[7] == 0x01);
	memcpy(b8, &be64, 8);
	assert(b8[0] == 0x01 && b8[1] == 0x23 && b8[2] == 0x45 && b8[3] == 0x67 &&
	       b8[4] == 0x89 && b8[5] == 0xab && b8[6] == 0xcd && b8[7] == 0xef);
	assert(GUINT64_FROM_LE(l64) == v64);
	assert(GUINT64_FROM_BE(be64) == v64);
}

static void test_checksum_vectors(void)
{
	gchar *md5 = g_compute_checksum_for_string(G_CHECKSUM_MD5, "abc", -1);
	gchar *sha1 = g_compute_checksum_for_string(G_CHECKSUM_SHA1, "abc", -1);
	gchar *sha256 = g_compute_checksum_for_string(G_CHECKSUM_SHA256, "abc", -1);
	assert(g_strcmp0(md5, "900150983cd24fb0d6963f7d28e17f72") == 0);
	assert(g_strcmp0(sha1, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
	assert(g_strcmp0(sha256,
			 "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
	g_free(md5);
	g_free(sha1);
	g_free(sha256);

	/* The digest bytes themselves must also be canonical (not word-swapped). */
	guint8 digest[32];
	gsize len = sizeof(digest);
	GChecksum *c = g_checksum_new(G_CHECKSUM_SHA256);
	g_checksum_update(c, (const guchar *)"abc", 3);
	g_checksum_get_digest(c, digest, &len);
	assert(len == 32 && digest[0] == 0xba && digest[1] == 0x78 && digest[2] == 0x16 &&
	       digest[3] == 0xbf && digest[31] == 0xad);
	g_checksum_free(c);
}

static void test_gvariant_wire_order(void)
{
	GVariant *u = g_variant_ref_sink(g_variant_new_uint32(0x11223344u));
	gsize size = g_variant_get_size(u);
	assert(size == 4);
	const guint8 *data = g_variant_get_data(u);
	assert(data != NULL);
	assert(data[0] == 0x44 && data[1] == 0x33 && data[2] == 0x22 && data[3] == 0x11);
	guint32 le;
	memcpy(&le, data, 4);
	assert(GUINT32_FROM_LE(le) == 0x11223344u);
	g_variant_unref(u);

	GVariant *x = g_variant_ref_sink(g_variant_new_int64(0x0102030405060708ll));
	data = g_variant_get_data(x);
	assert(g_variant_get_size(x) == 8);
	assert(data[0] == 0x08 && data[1] == 0x07 && data[2] == 0x06 && data[3] == 0x05 &&
	       data[4] == 0x04 && data[5] == 0x03 && data[6] == 0x02 && data[7] == 0x01);
	g_variant_unref(x);

	GVariant *d = g_variant_ref_sink(g_variant_new_double(1.5));
	data = g_variant_get_data(d);
	assert(g_variant_get_size(d) == 8);
	/* IEEE-754 1.5 == 0x3ff8000000000000, little-endian on the wire. */
	assert(data[0] == 0x00 && data[1] == 0x00 && data[2] == 0x00 && data[3] == 0x00 &&
	       data[4] == 0x00 && data[5] == 0x00 && data[6] == 0xf8 && data[7] == 0x3f);
	g_variant_unref(d);

	/* Reading a fixed canonical byte buffer must yield the same values. */
	static const guint8 fixture[] = {
		0x44, 0x33, 0x22, 0x11, 0x00, 0x00, 0x00, 0x00,
		0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8, 0x3f
	};
	GBytes *bytes = g_bytes_new_static(fixture, sizeof(fixture));
	GVariant *tu = g_variant_new_from_bytes(G_VARIANT_TYPE("(uxd)"), bytes, TRUE);
	assert(tu != NULL);
	assert(g_variant_is_normal_form(tu));
	GVariant *cx = g_variant_get_child_value(tu, 0);
	assert(g_variant_get_uint32(cx) == 0x11223344u);
	g_variant_unref(cx);
	GVariant *cxi = g_variant_get_child_value(tu, 1);
	assert(g_variant_get_int64(cxi) == 0x0102030405060708ll);
	g_variant_unref(cxi);
	GVariant *cd = g_variant_get_child_value(tu, 2);
	assert(g_variant_get_double(cd) == 1.5);
	g_variant_unref(cd);
	g_variant_unref(tu);
	g_bytes_unref(bytes);

	/* Serialized tuple bytes must start with the little-endian uint32. */
	GVariant *children[] = {
		g_variant_new_uint32(0x11223344u),
		g_variant_new_int64(0x0102030405060708ll),
	};
	GVariant *tup = g_variant_ref_sink(g_variant_new_tuple(children, 2));
	data = g_variant_get_data(tup);
	gsize tlen = g_variant_get_size(tup);
	assert(tlen == 16); /* u at 0, pad 4, x at 8 */
	assert(data[0] == 0x44 && data[1] == 0x33 && data[2] == 0x22 && data[3] == 0x11);
	assert(data[8] == 0x08 && data[9] == 0x07 && data[15] == 0x01);
	g_variant_unref(tup);
}

static void test_datastream_wire_order(void)
{
	GError *error = NULL;
	GOutputStream *mos = g_memory_output_stream_new_resizable();
	GDataOutputStream *dos = g_data_output_stream_new(mos);
	assert(dos != NULL && mos != NULL);

	g_data_output_stream_set_byte_order(dos, G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN);
	assert(g_data_output_stream_put_uint16(dos, 0x1234, NULL, &error));
	assert(g_data_output_stream_put_uint32(dos, 0x11223344u, NULL, &error));
	g_data_output_stream_set_byte_order(dos, G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN);
	assert(g_data_output_stream_put_uint16(dos, 0x1234, NULL, &error));
	assert(g_data_output_stream_put_uint32(dos, 0x11223344u, NULL, &error));
	assert(g_data_output_stream_put_int64(dos, -2, NULL, &error));
	assert(!error);
	gsize n = 0;
	const guint8 *out = g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(mos));
	n = g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(mos));
	static const guint8 expect[] = {
		0x34, 0x12, 0x44, 0x33, 0x22, 0x11,
		0x12, 0x34, 0x11, 0x22, 0x33, 0x44,
		0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfe
	};
	assert(n == sizeof(expect) && memcmp(out, expect, sizeof(expect)) == 0);
	g_object_unref(dos);
	g_object_unref(mos);

	GInputStream *mis = g_memory_input_stream_new_from_data(expect, sizeof(expect), NULL);
	GDataInputStream *dis = g_data_input_stream_new(mis);
	g_data_input_stream_set_byte_order(dis, G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN);
	assert(g_data_input_stream_read_uint16(dis, NULL, &error) == 0x1234);
	assert(g_data_input_stream_read_uint32(dis, NULL, &error) == 0x11223344u);
	g_data_input_stream_set_byte_order(dis, G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN);
	assert(g_data_input_stream_read_uint16(dis, NULL, &error) == 0x1234);
	assert(g_data_input_stream_read_uint32(dis, NULL, &error) == 0x11223344u);
	assert(g_data_input_stream_read_int64(dis, NULL, &error) == -2);
	assert(!error);
	g_object_unref(dis);
	g_object_unref(mis);
}

int main(void)
{
	test_byte_order_macros();
	test_checksum_vectors();
	test_gvariant_wire_order();
	test_datastream_wire_order();
	printf("test-endian: all checks passed (G_BYTE_ORDER=%s)\n",
	       G_BYTE_ORDER == G_BIG_ENDIAN ? "big" : "little");
	return 0;
}
