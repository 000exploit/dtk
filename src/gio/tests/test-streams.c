/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Stream, converter, pollable and socket connectable compatibility tests. */
#include <gio/gio.h>
#include <assert.h>
#include <pthread.h>
#include <string.h>

typedef struct {
	guint16 port;
	gboolean ok;
	gchar readback[8];
	GError *error;
} SocketTestData;

static gpointer socket_client_thread(gpointer user_data)
{
	SocketTestData *d = user_data;
	GError *error = NULL;
	GSocketClient *client = g_socket_client_new();
	GNetworkAddress *addr = G_NETWORK_ADDRESS(g_network_address_new("127.0.0.1", d->port));
	GSocketConnection *conn = g_socket_client_connect(client, G_SOCKET_CONNECTABLE(addr),
							  NULL, &error);
	if (!conn) {
		d->error = error;
		g_object_unref(addr);
		g_object_unref(client);
		return NULL;
	}
	assert(G_IS_IO_STREAM(conn));
	GIOStream *stream = G_IO_STREAM(conn);
	GOutputStream *out = g_io_stream_get_output_stream(stream);
	GInputStream *in = g_io_stream_get_input_stream(stream);
	assert((out) != NULL);
	assert((in) != NULL);
	if (!g_output_stream_write_all(out, "ping", 4, NULL, NULL, &error)) {
		d->error = error;
	} else if (!g_input_stream_read_all(in, d->readback, 4, NULL, NULL, &error)) {
		d->error = error;
	} else if (g_io_stream_close(stream, NULL, &error)) {
		d->ok = (memcmp(d->readback, "pong", 4) == 0);
	} else {
		d->error = error;
	}
	assert(g_io_stream_is_closed(stream));
	g_object_unref(conn);
	g_object_unref(addr);
	g_object_unref(client);
	return NULL;
}

static void test_socket_streams(void)
{
	GError *error = NULL;
	GSocketListener *listener = g_socket_listener_new();
	guint16 port = g_socket_listener_add_any_inet_port(listener, NULL, &error);
	assert((error) == NULL);
	assert((port) > (0));

	SocketTestData data = { .port = port };
	pthread_t thread;
	assert((pthread_create(&thread, NULL, socket_client_thread, &data)) == (0));
	GSocketConnection *conn = g_socket_listener_accept(listener, NULL, NULL, &error);
	assert((error) == NULL);
	assert((conn) != NULL);
	assert(G_IS_IO_STREAM(conn));
	GInputStream *in = g_io_stream_get_input_stream(G_IO_STREAM(conn));
	GOutputStream *out = g_io_stream_get_output_stream(G_IO_STREAM(conn));
	assert(G_IS_POLLABLE_INPUT_STREAM(in));
	assert(G_IS_POLLABLE_OUTPUT_STREAM(out));
	assert(g_pollable_input_stream_can_poll(G_POLLABLE_INPUT_STREAM(in)));
	assert(g_pollable_output_stream_can_poll(G_POLLABLE_OUTPUT_STREAM(out)));
	gchar buf[8] = { 0 };
	gsize got = 0;
	assert(g_input_stream_read_all(in, buf, 4, &got, NULL, &error));
	assert((error) == NULL);
	assert((got) == (4));
	assert(memcmp(buf, "ping", 4) == 0);
	gsize wrote = 0;
	assert(g_output_stream_write_all(out, "pong", 4, &wrote, NULL, &error));
	assert((error) == NULL);
	assert((wrote) == (4));
	assert(g_io_stream_close(G_IO_STREAM(conn), NULL, &error));
	assert((error) == NULL);
	g_object_unref(conn);
	assert((pthread_join(thread, NULL)) == (0));
	if (data.error) {
		g_printerr("socket client error: %s\n", data.error->message);
		g_error_free(data.error);
	}
	assert(data.ok);
	g_socket_listener_close(listener);
	g_object_unref(listener);
}

static void test_converter_streams(void)
{
	GError *error = NULL;
	const guint8 payload[] = "The quick brown fox jumps over the lazy dog. "
				 "The quick brown fox jumps over the lazy dog.";
	const gsize payload_len = sizeof(payload) - 1;

	GOutputStream *mem_out = g_memory_output_stream_new_resizable();
	GZlibCompressor *compressor = g_zlib_compressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP, 6);
	GZlibCompressorFormat fmt = G_ZLIB_COMPRESSOR_FORMAT_ZLIB;
	g_object_get(compressor, "format", &fmt, NULL);
	assert((fmt) == (G_ZLIB_COMPRESSOR_FORMAT_GZIP));
	GOutputStream *conv_out = g_converter_output_stream_new(mem_out, G_CONVERTER(compressor));
	assert(G_IS_CONVERTER_OUTPUT_STREAM(conv_out));
	assert(g_converter_output_stream_get_converter(
			      G_CONVERTER_OUTPUT_STREAM(conv_out)) == G_CONVERTER(compressor));
	gssize n = g_output_stream_write(conv_out, payload, payload_len, NULL, &error);
	assert((error) == NULL);
	assert((n) == ((gssize)payload_len));
	assert(g_output_stream_close(conv_out, NULL, &error));
	assert((error) == NULL);
	gsize compressed_len = g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(mem_out));
	assert((compressed_len) > (0));
	GBytes *compressed = g_memory_output_stream_steal_as_bytes(G_MEMORY_OUTPUT_STREAM(mem_out));
	assert((compressed) != NULL);
	g_object_unref(conv_out);
	g_object_unref(mem_out);
	g_object_unref(compressor);

	GInputStream *mem_in = g_memory_input_stream_new_from_bytes(compressed);
	GZlibDecompressor *decompressor = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
	GInputStream *conv_in = g_converter_input_stream_new(mem_in, G_CONVERTER(decompressor));
	assert(G_IS_CONVERTER_INPUT_STREAM(conv_in));
	assert(g_converter_input_stream_get_converter(
			      G_CONVERTER_INPUT_STREAM(conv_in)) == G_CONVERTER(decompressor));
	guint8 outbuf[256];
	gsize out_len = 0;
	assert(g_input_stream_read_all(conv_in, outbuf, sizeof(outbuf), &out_len, NULL,
					      &error));
	assert((error) == NULL);
	assert((out_len) == (payload_len));
	assert(memcmp(outbuf, payload, payload_len) == 0);
	assert(g_input_stream_close(conv_in, NULL, &error));
	assert((error) == NULL);
	g_object_unref(conv_in);
	g_object_unref(mem_in);
	g_object_unref(decompressor);
	g_bytes_unref(compressed);
}

typedef struct { GFilterInputStream parent_instance; } TestFilterIn;
typedef struct { GFilterInputStreamClass parent_class; } TestFilterInClass;
typedef struct { GFilterOutputStream parent_instance; } TestFilterOut;
typedef struct { GFilterOutputStreamClass parent_class; } TestFilterOutClass;

GType test_filter_in_get_type(void);
GType test_filter_out_get_type(void);
G_DEFINE_TYPE(TestFilterIn, test_filter_in, G_TYPE_FILTER_INPUT_STREAM)
static void test_filter_in_class_init(TestFilterInClass *klass) { (void)klass; }
static void test_filter_in_init(TestFilterIn *self) { (void)self; }
G_DEFINE_TYPE(TestFilterOut, test_filter_out, G_TYPE_FILTER_OUTPUT_STREAM)
static void test_filter_out_class_init(TestFilterOutClass *klass) { (void)klass; }
static void test_filter_out_init(TestFilterOut *self) { (void)self; }

static void test_filter_and_splice(void)
{
	GError *error = NULL;
	GBytes *bytes = g_bytes_new_static("filter-data", 11);
	GInputStream *base_in = g_memory_input_stream_new_from_bytes(bytes);
	GInputStream *filter_in = g_object_new(test_filter_in_get_type(),
					       "base-stream", base_in,
					       "close-base-stream", FALSE, NULL);
	assert(G_IS_FILTER_INPUT_STREAM(filter_in));
	assert(g_filter_input_stream_get_base_stream(G_FILTER_INPUT_STREAM(filter_in)) == base_in);
	assert(!(g_filter_input_stream_get_close_base_stream(G_FILTER_INPUT_STREAM(filter_in))));
	char buf[32] = { 0 };
	gsize got = 0;
	assert(g_input_stream_read_all(filter_in, buf, 11, &got, NULL, &error));
	assert((error) == NULL);
	assert((got) == (11));
	assert(memcmp(buf, "filter-data", 11) == 0);
	assert(g_input_stream_close(filter_in, NULL, &error));
	assert((error) == NULL);
	assert(!(g_input_stream_is_closed(base_in)));
	assert(g_input_stream_close(base_in, NULL, &error));
	assert((error) == NULL);
	g_object_unref(filter_in);
	g_object_unref(base_in);

	GOutputStream *base_out = g_memory_output_stream_new_resizable();
	GOutputStream *filter_out = g_object_new(test_filter_out_get_type(),
						 "base-stream", base_out,
						 "close-base-stream", TRUE, NULL);
	assert(g_filter_output_stream_get_base_stream(G_FILTER_OUTPUT_STREAM(filter_out)) == base_out);
	gsize fw = 0;
	assert(g_output_stream_write_all(filter_out, "out-filter", 10, &fw, NULL, &error));
	assert(error == NULL);
	assert(fw == 10);
	assert(g_output_stream_close(filter_out, NULL, &error));
	assert(error == NULL);
	assert(g_output_stream_is_closed(base_out));
	assert(g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(base_out)) == 10);
	assert(memcmp(g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(base_out)), "out-filter", 10) == 0);
	g_object_unref(filter_out);
	g_object_unref(base_out);
	g_bytes_unref(bytes);

	/* Splice memory input into memory output. */
	GBytes *src_bytes = g_bytes_new_static("splice-payload", 14);
	GInputStream *src = g_memory_input_stream_new_from_bytes(src_bytes);
	GOutputStream *dst = g_memory_output_stream_new_resizable();
	gssize spliced = g_output_stream_splice(dst, src, G_OUTPUT_STREAM_SPLICE_NONE, NULL, &error);
	assert((error) == NULL);
	assert((spliced) == (14));
	gsize dst_len = g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(dst));
	assert((dst_len) == (14));
	assert(memcmp(g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(dst)),
			     "splice-payload", 14) == 0);
	g_object_unref(dst);
	g_object_unref(src);
	g_bytes_unref(src_bytes);
}

static void test_network_connectables(void)
{
	GError *error = NULL;
	GSocketConnectable *connectable = g_network_address_new("localhost", 8080);
	assert((connectable) != NULL);
	GSocketAddressEnumerator *enumerator = g_socket_connectable_enumerate(connectable);
	assert((enumerator) != NULL);
	GSocketAddress *addr = g_socket_address_enumerator_next(enumerator, NULL, &error);
	assert((error) == NULL);
	assert((addr) != NULL);
	GSocketFamily fam = g_socket_address_get_family(addr);
	assert(fam == G_SOCKET_FAMILY_IPV4 || fam == G_SOCKET_FAMILY_IPV6);
	g_object_unref(addr);
	while ((addr = g_socket_address_enumerator_next(enumerator, NULL, &error)) != NULL)
		g_object_unref(addr);
	assert((error) == NULL);
	g_object_unref(enumerator);
	g_object_unref(connectable);

	connectable = g_network_address_parse("example.com:8080", 80, &error);
	assert((error) == NULL);
	assert((connectable) != NULL);
	assert(g_strcmp0((g_network_address_get_hostname(G_NETWORK_ADDRESS(connectable))), ("example.com")) == 0);
	assert((g_network_address_get_port(G_NETWORK_ADDRESS(connectable))) == (8080));
	g_object_unref(connectable);

	GResolver *resolver = g_resolver_get_default();
	assert((resolver) != NULL);
	GList *addresses = g_resolver_lookup_by_name(resolver, "localhost", NULL, &error);
	assert((error) == NULL);
	assert((addresses) != NULL);
	assert(G_IS_INET_ADDRESS(addresses->data));
	/* Reverse lookup on the first resolved address. */
	gchar *name = g_resolver_lookup_by_address(resolver, addresses->data, NULL, &error);
	assert((error) == NULL);
	assert((name) != NULL);
	g_free(name);
	g_resolver_free_addresses(addresses);
}


#if defined(DTK_GLIB_BUILD) || defined(DTK_GIO_BUILD)
static void fill_test_payload(guint8 *buf, gsize len, guint seed);
static GBytes *compress_chunked(GZlibCompressorFormat fmt, int level,
				const guint8 *data, gsize len, gboolean with_flush);

static const guint8 gzip_hdr_fixture[] = {
	0x1f, 0x8b, 0x08, 0x1e, 0x44, 0x33, 0x22, 0x11, 0x00, 0x07, 0x02, 0x00,
	0x45, 0x58, 0x6e, 0x61, 0x6d, 0x65, 0x2e, 0x74, 0x78, 0x74, 0x00, 0x63,
	0x6f, 0x6d, 0x6d, 0x65, 0x6e, 0x74, 0x00, 0x1b, 0xd7, 0x73, 0x09, 0xf1,
	0x56, 0x48, 0xaf, 0xca, 0x2c, 0x50, 0xc8, 0x48, 0x4d, 0x4c, 0x49, 0x2d,
	0x52, 0x48, 0xcb, 0xac, 0x28, 0x29, 0x2d, 0x4a, 0x55, 0xc8, 0xc9, 0xcc,
	0x4b, 0x55, 0x30, 0x30, 0xe0, 0x72, 0xc1, 0x2b, 0x6f, 0x48, 0x40, 0xde,
	0x88, 0x80, 0xbc, 0x31, 0x01, 0x79, 0x13, 0x02, 0xf2, 0xa6, 0x04, 0xe4,
	0xcd, 0x08, 0xc8, 0x9b, 0x73, 0x01, 0x00, 0x03, 0x16, 0x2e, 0x8a, 0x00,
	0x01, 0x00, 0x00,
};

static const guint8 gzip_concat_fixture[] = {
	0x1f, 0x8b, 0x08, 0x00, 0x44, 0x33, 0x22, 0x11, 0x00, 0x07, 0x4b, 0xcb,
	0x2c, 0x2a, 0x2e, 0x51, 0x00, 0x00, 0xfc, 0x7a, 0xf1, 0x1c, 0x06, 0x00,
	0x00, 0x00, 0x1f, 0x8b, 0x08, 0x00, 0x44, 0x33, 0x22, 0x11, 0x00, 0x07,
	0x2b, 0x4e, 0x4d, 0xce, 0xcf, 0x4b, 0x01, 0x00, 0x69, 0x11, 0x1f, 0xb6,
	0x06, 0x00, 0x00, 0x00,
};

static void test_gzip_headers_and_errors(void)
{
	GError *error = NULL;
	GZlibDecompressor *dec = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
	GBytes *in = g_bytes_new_static(gzip_hdr_fixture, sizeof(gzip_hdr_fixture));
	GBytes *out = g_converter_convert_bytes(G_CONVERTER(dec), in, &error);
	assert(out != NULL && error == NULL);
	char expected[257];
	gsize pos = 0;
	for (int i = 0; i < 8; i++) {
		int n = snprintf(expected + pos, sizeof(expected) - pos,
				 "DTK gzip header fixture line %02d\n", i);
		assert(n > 0);
		pos += (gsize)n;
	}
	assert(pos == 256);
	assert(g_bytes_get_size(out) == 256);
	assert(memcmp(g_bytes_get_data(out, NULL), expected, 256) == 0);
	GFileInfo *fi = g_zlib_decompressor_get_file_info(dec);
	assert(fi != NULL);
	assert(g_strcmp0(g_file_info_get_attribute_string(fi, G_FILE_ATTRIBUTE_STANDARD_NAME),
			 "name.txt") == 0);
	assert(g_file_info_get_attribute_uint64(fi, "time::modified") == 0x11223344u);
	g_bytes_unref(out);
	g_bytes_unref(in);
	g_object_unref(dec);

	/* Concatenated gzip members: one convert ends at the first member. */
	dec = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
	guint8 first[64];
	gsize br = 0, bw = 0;
	GConverterResult r = g_converter_convert(G_CONVERTER(dec), gzip_concat_fixture,
						 sizeof(gzip_concat_fixture), first,
						 sizeof(first), G_CONVERTER_INPUT_AT_END,
						 &br, &bw, &error);
	assert(r == G_CONVERTER_FINISHED && error == NULL);
	assert(br == 26 && bw == 6 && memcmp(first, "first ", 6) == 0);
	g_object_unref(dec);

	/* Compressor gzip OS, mtime and FNAME metadata. */
	GOutputStream *mem = g_memory_output_stream_new_resizable();
	GZlibCompressor *comp = g_zlib_compressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP, 6);
	assert(g_zlib_compressor_get_os(comp) == -1);
	g_zlib_compressor_set_os(comp, 190);
	GFileInfo *src_info = g_file_info_new();
	g_file_info_set_name(src_info, "payload.txt");
	g_file_info_set_attribute_uint64(src_info, "time::modified", 0x12345678u);
	g_zlib_compressor_set_file_info(comp, src_info);
	g_object_unref(src_info);
	GOutputStream *co = g_converter_output_stream_new(mem, G_CONVERTER(comp));
	const guint8 msg[] = "header payload";
	assert(g_output_stream_write(co, msg, sizeof(msg) - 1, NULL, &error) ==
	       (gssize)(sizeof(msg) - 1));
	assert(error == NULL);
	assert(g_output_stream_close(co, NULL, &error) && error == NULL);
	gsize hlen = g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(mem));
	const guint8 *h = g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(mem));
	assert(hlen > 10);
	assert(h[0] == 0x1f && h[1] == 0x8b && h[2] == 8);
	assert((h[3] & 0x08) != 0 && h[9] == 190);
	assert((guint32)h[4] == 0x78 && (guint32)h[5] == 0x56 &&
	       (guint32)h[6] == 0x34 && (guint32)h[7] == 0x12);
	assert(memcmp(h + 10, "payload.txt", 12) == 0);
	GBytes *comp_bytes = g_memory_output_stream_steal_as_bytes(G_MEMORY_OUTPUT_STREAM(mem));
	g_object_unref(co);
	g_object_unref(mem);
	g_object_unref(comp);

	dec = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
	out = g_converter_convert_bytes(G_CONVERTER(dec), comp_bytes, &error);
	assert(out != NULL && error == NULL);
	assert(g_bytes_get_size(out) == sizeof(msg) - 1);
	assert(memcmp(g_bytes_get_data(out, NULL), msg, sizeof(msg) - 1) == 0);
	fi = g_zlib_decompressor_get_file_info(dec);
	assert(fi != NULL && g_strcmp0(g_file_info_get_attribute_string(
		fi, G_FILE_ATTRIBUTE_STANDARD_NAME), "payload.txt") == 0);
	assert(g_file_info_get_attribute_uint64(fi, "time::modified") == 0x12345678u);
	g_bytes_unref(out);

	/* Reset allows reusing the decompressor for a second independent stream. */
	g_converter_reset(G_CONVERTER(dec));
	out = g_converter_convert_bytes(G_CONVERTER(dec), comp_bytes, &error);
	assert(out != NULL && error == NULL);
	assert(g_bytes_get_size(out) == sizeof(msg) - 1);
	g_bytes_unref(out);
	g_object_unref(dec);
	g_bytes_unref(comp_bytes);

	/* Corrupt checksum/truncated/wrong-format streams are rejected. */
	guint8 payload[1000];
	fill_test_payload(payload, sizeof(payload), 7);
	for (gsize fi2 = 0; fi2 < 3; fi2++) {
		GZlibCompressorFormat fmt = fi2 == 0 ? G_ZLIB_COMPRESSOR_FORMAT_ZLIB :
					   fi2 == 1 ? G_ZLIB_COMPRESSOR_FORMAT_GZIP :
						      G_ZLIB_COMPRESSOR_FORMAT_RAW;
		GBytes *comp_b = compress_chunked(fmt, 6, payload, sizeof(payload), FALSE);
		gsize clen = 0;
		const guint8 *cd = g_bytes_get_data(comp_b, &clen);
		assert(clen > 2);
		guint8 bad[4096];
		assert(clen <= sizeof(bad));
		memcpy(bad, cd, clen);
		if (fmt == G_ZLIB_COMPRESSOR_FORMAT_RAW) {
			for (gsize i = 0; i < clen / 2; i++)
				bad[i] = 0xff;
			bad[0] = 0x06;
		} else {
			bad[clen - 1] ^= 0x5a;
		}
		GBytes *bad_b = g_bytes_new(bad, clen);
		GZlibDecompressor *bad_dec = g_zlib_decompressor_new(fmt);
		GError *err = NULL;
		GBytes *bad_out = g_converter_convert_bytes(G_CONVERTER(bad_dec), bad_b, &err);
		assert(bad_out == NULL && err != NULL);
		assert(g_error_matches(err, G_IO_ERROR, G_IO_ERROR_INVALID_DATA));
		g_clear_error(&err);
		g_object_unref(bad_dec);
		g_bytes_unref(bad_b);

		/* Truncated streams error through converter input streams. */
		GBytes *trunc_b = g_bytes_new(cd, clen - 1);
		GInputStream *mi = g_memory_input_stream_new_from_bytes(trunc_b);
		GZlibDecompressor *tdec = g_zlib_decompressor_new(fmt);
		GInputStream *ci = g_converter_input_stream_new(mi, G_CONVERTER(tdec));
		guint8 sink[4096];
		gsize got = 0;
		err = NULL;
		gboolean ok = g_input_stream_read_all(ci, sink, sizeof(sink), &got, NULL, &err);
		assert(!ok && err != NULL);
		assert(g_error_matches(err, G_IO_ERROR, G_IO_ERROR_INVALID_DATA));
		g_clear_error(&err);
		g_object_unref(ci);
		g_object_unref(mi);
		g_object_unref(tdec);
		g_bytes_unref(trunc_b);

		/* Wrong wrapper format is rejected. */
		GZlibCompressorFormat other = fmt == G_ZLIB_COMPRESSOR_FORMAT_GZIP ?
			G_ZLIB_COMPRESSOR_FORMAT_ZLIB : G_ZLIB_COMPRESSOR_FORMAT_GZIP;
		GZlibDecompressor *wdec = g_zlib_decompressor_new(other);
		err = NULL;
		GBytes *wout = g_converter_convert_bytes(G_CONVERTER(wdec), comp_b, &err);
		assert(wout == NULL && err != NULL);
		assert(g_error_matches(err, G_IO_ERROR, G_IO_ERROR_INVALID_DATA));
		g_clear_error(&err);
		g_object_unref(wdec);
		g_bytes_unref(comp_b);
	}
}

static void fill_test_payload(guint8 *buf, gsize len, guint seed)
{
	for (gsize i = 0; i < len; i++) {
		guint32 x = seed + (guint32)i * 2654435761u;
		if (i % 97 < 60)
			buf[i] = (guint8)("abcdefghijklmnopqrstuvwxyz0123456789 \n"[i % 39]);
		else
			buf[i] = (guint8)(x >> 16);
	}
}

static GBytes *compress_chunked(GZlibCompressorFormat fmt, int level,
				const guint8 *data, gsize len, gboolean with_flush)
{
	GError *error = NULL;
	GOutputStream *mem = g_memory_output_stream_new_resizable();
	GZlibCompressor *comp = g_zlib_compressor_new(fmt, level);
	GOutputStream *out = g_converter_output_stream_new(mem, G_CONVERTER(comp));
	gsize off = 0;
	guint step = 0;
	while (off < len) {
		gsize n = (off % 37) + 13;
		if (n > len - off)
			n = len - off;
		assert(g_output_stream_write(out, data + off, n, NULL, &error) == (gssize)n);
		assert(error == NULL);
		off += n;
		if (with_flush && (++step % 3) == 0) {
			assert(g_output_stream_flush(out, NULL, &error));
			assert(error == NULL);
		}
	}
	assert(g_output_stream_close(out, NULL, &error));
	assert(error == NULL);
	GBytes *res = g_memory_output_stream_steal_as_bytes(G_MEMORY_OUTPUT_STREAM(mem));
	g_object_unref(out);
	g_object_unref(mem);
	g_object_unref(comp);
	return res;
}

static GBytes *decompress_chunked(GZlibCompressorFormat fmt, GBytes *comp)
{
	GError *error = NULL;
	GInputStream *mem = g_memory_input_stream_new_from_bytes(comp);
	GZlibDecompressor *dec = g_zlib_decompressor_new(fmt);
	GInputStream *in = g_converter_input_stream_new(mem, G_CONVERTER(dec));
	GByteArray *out = g_byte_array_new();
	guint8 buf[53];
	for (;;) {
		gssize n = g_input_stream_read(in, buf, sizeof(buf), NULL, &error);
		assert(n >= 0);
		assert(error == NULL);
		if (n == 0)
			break;
		g_byte_array_append(out, buf, (guint)n);
	}
	assert(g_input_stream_close(in, NULL, &error));
	assert(error == NULL);
	g_object_unref(in);
	g_object_unref(mem);
	g_object_unref(dec);
	return g_byte_array_free_to_bytes(out);
}

static void direct_converter_roundtrip(GZlibCompressorFormat fmt, int level,
				       const guint8 *data, gsize len)
{
	GError *error = NULL;
	GZlibCompressor *comp = g_zlib_compressor_new(fmt, level);
	GZlibDecompressor *dec = g_zlib_decompressor_new(fmt);
	GByteArray *cbytes = g_byte_array_new();
	guint8 obuf[41];
	gsize off = 0;
	gboolean finished = FALSE;
	for (guint guard = 0; guard < 1000000; guard++) {
		gsize in_n = len - off;
		if (in_n > 29)
			in_n = 29;
		GConverterFlags flags = off + in_n >= len ? G_CONVERTER_INPUT_AT_END : 0;
		gsize br = 0, bw = 0;
		GConverterResult r = g_converter_convert(G_CONVERTER(comp), data + off, in_n,
							 obuf, sizeof(obuf), flags,
							 &br, &bw, &error);
		assert(r != G_CONVERTER_ERROR);
		assert(error == NULL);
		assert(br <= in_n);
		off += br;
		if (bw)
			g_byte_array_append(cbytes, obuf, (guint)bw);
		if (r == G_CONVERTER_FINISHED) {
			finished = TRUE;
			break;
		}
		assert(br > 0 || bw > 0);
	}
	assert(finished && off == len);
	const guint8 *cdata = cbytes->data;
	gsize clen = cbytes->len;
	GByteArray *out = g_byte_array_new();
	gsize coff = 0;
	finished = FALSE;
	for (guint guard = 0; guard < 1000000; guard++) {
		gsize in_n = clen - coff;
		if (in_n > 31)
			in_n = 31;
		GConverterFlags flags = coff + in_n >= clen ? G_CONVERTER_INPUT_AT_END : 0;
		gsize br = 0, bw = 0;
		GConverterResult r = g_converter_convert(G_CONVERTER(dec), cdata + coff, in_n,
							 obuf, sizeof(obuf), flags,
							 &br, &bw, &error);
		assert(r != G_CONVERTER_ERROR);
		assert(error == NULL);
		assert(br <= in_n);
		coff += br;
		if (bw)
			g_byte_array_append(out, obuf, (guint)bw);
		if (r == G_CONVERTER_FINISHED) {
			finished = TRUE;
			break;
		}
		assert(br > 0 || bw > 0);
	}
	assert(finished && coff == clen);
	assert(out->len == len);
	if (len)
		assert(memcmp(out->data, data, len) == 0);
	g_byte_array_unref(out);
	g_byte_array_unref(cbytes);
	g_object_unref(comp);
	g_object_unref(dec);
}

static void test_zlib_edge_cases(void)
{
	const GZlibCompressorFormat fmts[] = {
		G_ZLIB_COMPRESSOR_FORMAT_ZLIB,
		G_ZLIB_COMPRESSOR_FORMAT_GZIP,
		G_ZLIB_COMPRESSOR_FORMAT_RAW,
	};
	const int levels[] = { 0, 6, 9 };
	const guint8 empty[] = "";
	for (gsize fi = 0; fi < G_N_ELEMENTS(fmts); fi++) {
		/* Zero-length streams through converter streams and direct calls. */
		GBytes *comp = compress_chunked(fmts[fi], 6, empty, 0, FALSE);
		assert(g_bytes_get_size(comp) > 0);
		GBytes *dec = decompress_chunked(fmts[fi], comp);
		assert(g_bytes_get_size(dec) == 0);
		g_bytes_unref(dec);
		g_bytes_unref(comp);
		direct_converter_roundtrip(fmts[fi], 6, empty, 0);

		for (gsize li = 0; li < G_N_ELEMENTS(levels); li++) {
			gsize len = (li % 2) ? 70000 : (li == 0 ? 1024 : 37);
			guint8 *data = g_malloc(len);
			fill_test_payload(data, len, (guint)(fi * 100 + li));
			comp = compress_chunked(fmts[fi], levels[li], data, len, TRUE);
			dec = decompress_chunked(fmts[fi], comp);
			assert(g_bytes_get_size(dec) == len);
			assert(memcmp(g_bytes_get_data(dec, NULL), data, len) == 0);
			g_bytes_unref(dec);
			g_bytes_unref(comp);
			direct_converter_roundtrip(fmts[fi], levels[li], data, len);
			g_free(data);
		}
	}
}
#endif

int main(void)
{
	test_socket_streams();
	test_converter_streams();
#if defined(DTK_GLIB_BUILD) || defined(DTK_GIO_BUILD)
	test_zlib_edge_cases();
	test_gzip_headers_and_errors();
#endif
	test_filter_and_splice();
	test_network_connectables();
	return 0;
}
