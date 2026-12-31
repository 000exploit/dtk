/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* GUri, hostname, conversion, Base64 and HMAC compatibility tests. */
#include <glib.h>
#include <assert.h>

#include <string.h>

static void test_uri_parse(void)
{
	GUriFlags flags = G_URI_FLAGS_HAS_PASSWORD | G_URI_FLAGS_ENCODED_PATH |
			  G_URI_FLAGS_ENCODED_QUERY | G_URI_FLAGS_ENCODED_FRAGMENT |
			  G_URI_FLAGS_SCHEME_NORMALIZE;
	GError *error = NULL;
	GUri *uri = g_uri_parse("http://user:pass@Example.COM:80/a%20b?x=%2F#f%20g", flags,
				&error);
	assert((error) == NULL);
	assert((uri) != NULL);
	assert(g_strcmp0((g_uri_get_scheme(uri)), ("http")) == 0);
	assert(g_strcmp0((g_uri_get_user(uri)), ("user")) == 0);
	assert(g_strcmp0((g_uri_get_password(uri)), ("pass")) == 0);
	assert(g_strcmp0((g_uri_get_auth_params(uri)), (NULL)) == 0);
	assert(g_strcmp0((g_uri_get_host(uri)), ("Example.COM")) == 0);
	assert((g_uri_get_port(uri)) == (80));
	assert(g_strcmp0((g_uri_get_path(uri)), ("/a%20b")) == 0);
	assert(g_strcmp0((g_uri_get_query(uri)), ("x=%2F")) == 0);
	assert(g_strcmp0((g_uri_get_fragment(uri)), ("f%20g")) == 0);
	assert((g_uri_get_flags(uri)) == ((guint)flags));
	char *str = g_uri_to_string(uri);
	assert(g_strcmp0((str), ("http://user:pass@Example.COM/a%20b?x=%2F#f%20g")) == 0);
	g_free(str);
	str = g_uri_to_string_partial(uri, G_URI_HIDE_PASSWORD | G_URI_HIDE_FRAGMENT);
	assert(g_strcmp0((str), ("http://user@Example.COM/a%20b?x=%2F")) == 0);
	g_free(str);
	GUri *ref = g_uri_ref(uri);
	assert(ref == uri);
	g_uri_unref(ref);
	g_uri_unref(uri);

	uri = g_uri_parse("http://example.com", flags, &error);
	assert((error) == NULL);
	assert((g_uri_get_port(uri)) == (80));
	assert(g_strcmp0((g_uri_get_path(uri)), ("/")) == 0);
	g_uri_unref(uri);

	uri = g_uri_parse("https://[::1]:8443/x", flags, &error);
	assert((error) == NULL);
	assert(g_strcmp0((g_uri_get_host(uri)), ("::1")) == 0);
	assert((g_uri_get_port(uri)) == (8443));
	str = g_uri_to_string(uri);
	assert(g_strcmp0((str), ("https://[::1]:8443/x")) == 0);
	g_free(str);
	g_uri_unref(uri);

	uri = g_uri_parse("mailto:user@example.com", flags, &error);
	assert((error) == NULL);
	assert(g_strcmp0((g_uri_get_scheme(uri)), ("mailto")) == 0);
	assert(g_strcmp0((g_uri_get_host(uri)), (NULL)) == 0);
	assert(g_strcmp0((g_uri_get_path(uri)), ("user@example.com")) == 0);
	assert((g_uri_get_port(uri)) == (-1));
	g_uri_unref(uri);

	uri = g_uri_parse("not a uri", flags, &error);
	assert((uri) == NULL);
	assert((error) != NULL);
	g_clear_error(&error);
}

static void test_uri_split_build(void)
{
	GError *error = NULL;
	gchar *scheme = NULL, *user = NULL, *password = NULL, *auth = NULL;
	gchar *host = NULL, *path = NULL, *query = NULL, *fragment = NULL;
	gint port = -1;
	gboolean ok = g_uri_split_with_user("http://u:p;a=1@host:8080/x?q#f",
					    G_URI_FLAGS_HAS_PASSWORD | G_URI_FLAGS_HAS_AUTH_PARAMS,
					    &scheme, &user, &password, &auth, &host, &port,
					    &path, &query, &fragment, &error);
	assert((error) == NULL);
	assert(ok);
	assert(g_strcmp0((scheme), ("http")) == 0);
	assert(g_strcmp0((user), ("u")) == 0);
	assert(g_strcmp0((password), ("p")) == 0);
	assert(g_strcmp0((auth), ("a=1")) == 0);
	assert(g_strcmp0((host), ("host")) == 0);
	assert((port) == (8080));
	assert(g_strcmp0((path), ("/x")) == 0);
	assert(g_strcmp0((query), ("q")) == 0);
	assert(g_strcmp0((fragment), ("f")) == 0);
	g_free(scheme); g_free(user); g_free(password); g_free(auth);
	g_free(host); g_free(path); g_free(query); g_free(fragment);

	GUri *uri = g_uri_build(G_URI_FLAGS_NONE, "http", "u:p", "example.com", 8080,
				"/a b", "q=1 2", "f g");
	assert((uri) != NULL);
	assert(g_strcmp0((g_uri_get_path(uri)), ("/a b")) == 0);
	char *str = g_uri_to_string(uri);
	assert(g_strcmp0((str), ("http://u:p@example.com:8080/a%20b?q=1%202#f%20g")) == 0);
	g_free(str);
	g_uri_unref(uri);

	char *joined = g_uri_join(G_URI_FLAGS_NONE, "https", NULL, "example.org", 443,
				  "/", NULL, NULL);
	assert(g_strcmp0((joined), ("https://example.org:443/")) == 0);
	g_free(joined);

	assert(g_uri_is_valid("http://example.com/", G_URI_FLAGS_NONE, &error));
	assert((error) == NULL);

	assert(g_strcmp0((g_uri_peek_scheme("HTTP://example.com")), ("http")) == 0);
	char *sch = g_uri_parse_scheme("git+ssh://x");
	assert(g_strcmp0((sch), ("git+ssh")) == 0);
	g_free(sch);
	assert((g_uri_parse_scheme("1bad:thing")) == NULL);
}

static void test_uri_relative(void)
{
	GUri *base = g_uri_parse("http://a/b/c/d;p?q", G_URI_FLAGS_NONE, NULL);
	assert((base) != NULL);
	static const struct { const char *ref; const char *expected; } cases[] = {
		{ "g", "http://a/b/c/g" },
		{ "./g", "http://a/b/c/g" },
		{ "/g", "http://a/g" },
		{ "//g", "http://g" },
		{ "?y", "http://a/b/c/d;p?y" },
		{ "#s", "http://a/b/c/d;p?q#s" },
		{ "", "http://a/b/c/d;p?q" },
		{ "../g", "http://a/b/g" },
		{ "../../g", "http://a/g" },
		{ "/./g", "http://a/g" },
		{ "/../g", "http://a/g" },
		{ "g/./h", "http://a/b/c/g/h" },
		{ "g/../h", "http://a/b/c/h" },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(cases); i++) {
		GError *error = NULL;
		GUri *rel = g_uri_parse_relative(base, cases[i].ref, G_URI_FLAGS_NONE, &error);
		assert((error) == NULL);
		assert((rel) != NULL);
		char *str = g_uri_to_string(rel);
		if (g_strcmp0(str, cases[i].expected) != 0) {
			g_printerr("relative '%s': got '%s', expected '%s'\n",
				   cases[i].ref, str, cases[i].expected);
			assert(g_strcmp0(str, cases[i].expected) == 0);
		}
		g_free(str);
		g_uri_unref(rel);
	}
	char *resolved = g_uri_resolve_relative("http://a/b/c/d;p?q", "../g",
						G_URI_FLAGS_NONE, NULL);
	assert(g_strcmp0((resolved), ("http://a/b/g")) == 0);
	g_free(resolved);
	g_uri_unref(base);
}

static void test_uri_escape_params(void)
{
	char *esc = g_uri_escape_string("a b/c?d=e&f+g-h_i.j~k!l*m'n(o)p", "!*'()", FALSE);
	assert(g_strcmp0((esc), ("a%20b%2Fc%3Fd%3De%26f%2Bg-h_i.j~k!l*m'n(o)p")) == 0);
	g_free(esc);

	char *unesc = g_uri_unescape_string("a%20b%2Fc", NULL);
	assert(g_strcmp0((unesc), ("a b/c")) == 0);
	g_free(unesc);
	assert((g_uri_unescape_string("bad%zz", NULL)) == NULL);
	assert((g_uri_unescape_string("bad%2", NULL)) == NULL);
	assert((g_uri_unescape_string("nul%00byte", NULL)) == NULL);

	const char *seg_src = "pre%20mid-end";
	char *seg = g_uri_unescape_segment(seg_src, seg_src + 9, "+");
	assert((seg) != NULL);
	assert(g_strcmp0((seg), ("pre mid")) == 0);
	g_free(seg);

	GError *error = NULL;
	GBytes *bytes = g_uri_unescape_bytes("a%20b%2Fc", -1, NULL, &error);
	assert((error) == NULL);
	gsize size = 0;
	const char *data = g_bytes_get_data(bytes, &size);
	assert((size) == (5));
	assert(memcmp(data, "a b/c", 5) == 0);
	g_bytes_unref(bytes);

	GBytes *bad = g_uri_unescape_bytes("%XZ", -1, NULL, &error);
	assert((bad) == NULL);
	assert((error) != NULL);
	g_clear_error(&error);

	GHashTable *params = g_uri_parse_params("a=1&b=hello+world&c=", -1, "&",
						G_URI_PARAMS_WWW_FORM, &error);
	assert((error) == NULL);
	assert((params) != NULL);
	assert(g_strcmp0((g_hash_table_lookup(params, "a")), ("1")) == 0);
	assert(g_strcmp0((g_hash_table_lookup(params, "b")), ("hello world")) == 0);
	assert(g_strcmp0((g_hash_table_lookup(params, "c")), ("")) == 0);
	g_hash_table_unref(params);

	GUriParamsIter iter;
	g_uri_params_iter_init(&iter, "a=one;b=two%20x", -1, ";",
			      G_URI_PARAMS_CASE_INSENSITIVE);
	gchar *key = NULL, *value = NULL;
	assert(g_uri_params_iter_next(&iter, &key, &value, &error));
	assert((error) == NULL);
	assert(g_strcmp0((key), ("a")) == 0);
	assert(g_strcmp0((value), ("one")) == 0);
	g_free(key); g_free(value);
	assert(g_uri_params_iter_next(&iter, &key, &value, &error));
	assert((error) == NULL);
	assert(g_strcmp0((key), ("b")) == 0);
	assert(g_strcmp0((value), ("two x")) == 0);
	g_free(key); g_free(value);
	assert(!(g_uri_params_iter_next(&iter, &key, &value, &error)));

	GHashTable *bad_params = g_uri_parse_params("x=%GG", -1, "&", G_URI_PARAMS_NONE, &error);
	assert((bad_params) == NULL);
	assert((error) != NULL);
	g_clear_error(&error);

	assert(g_hostname_is_ip_address("127.0.0.1"));
	assert(g_hostname_is_ip_address("::1"));
	assert(!(g_hostname_is_ip_address("example.com")));
	assert(g_hostname_is_ascii_encoded("xn--bcher-kva.example"));
	assert(!(g_hostname_is_ascii_encoded("example.com")));
	assert(g_hostname_is_non_ascii("b\xc3\xbc" "cher.example"));
	char *ascii = g_hostname_to_ascii("example.com");
	assert(g_strcmp0((ascii), ("example.com")) == 0);
	g_free(ascii);
	char *uni = g_hostname_to_unicode("example.com");
	assert(g_strcmp0((uni), ("example.com")) == 0);
	g_free(uni);
}

static void test_convert_base64_hmac(void)
{
	GError *error = NULL;
	gsize read = 0, written = 0;
	char *utf8 = g_convert("caf\xe9", -1, "UTF-8", "ISO-8859-1", &read, &written, &error);
	assert((error) == NULL);
	assert(g_strcmp0((utf8), ("caf\xc3\xa9")) == 0);
	assert((written) == (5));
	g_free(utf8);

	char *fallback = g_convert_with_fallback("plain", -1, "UTF-8", "UTF-8", "?", &read,
						 &written, &error);
	assert((error) == NULL);
	assert(g_strcmp0((fallback), ("plain")) == 0);
	assert(written == 5);
	g_free(fallback);

	gchar *enc = g_base64_encode((const guchar *)"Hello, world!", 13);
	assert(g_strcmp0((enc), ("SGVsbG8sIHdvcmxkIQ==")) == 0);
	g_free(enc);

	/* Incremental encoding must match one-shot output. */
	gchar out[64];
	gint state = 0, save = 0;
	gsize n = g_base64_encode_step((const guchar *)"Hello, ", 7, FALSE, out, &state, &save);
	n += g_base64_encode_step((const guchar *)"world!", 6, FALSE, out + n, &state, &save);
	n += g_base64_encode_close(FALSE, out + n, &state, &save);
	out[n] = '\0';
	assert(g_strcmp0((out), ("SGVsbG8sIHdvcmxkIQ==")) == 0);

	/* Incremental decoding */
	guchar dec[64];
	gint dstate = 0;
	guint dsave = 0;
	guint dn = 0;
	dn += (guint)g_base64_decode_step("SGVsbG8s", 8, dec, &dstate, &dsave);
	dn += (guint)g_base64_decode_step("IHdvcmxkIQ==", 12, dec + dn, &dstate, &dsave);
	assert((dn) == (13));
	assert(memcmp(dec, "Hello, world!", 13) == 0);

	/* RFC 4231 test case 2: HMAC-SHA256("Jefe", "what do ya want for nothing?") */
	char *mac = g_compute_hmac_for_string(G_CHECKSUM_SHA256, (const guchar *)"Jefe", 4,
					      "what do ya want for nothing?", -1);
	assert((mac) != NULL);
	assert(g_strcmp0((mac), ("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843")) == 0);
	g_free(mac);
	char *mac_md5 = g_compute_hmac_for_string(G_CHECKSUM_MD5, (const guchar *)"key", 3,
						  "The quick brown fox jumps over the lazy dog", -1);
	assert((mac_md5) != NULL);
	assert(g_strcmp0((mac_md5), ("80070713463e7749b90c2dc24911e275")) == 0);
	g_free(mac_md5);

	char *valid = g_utf8_make_valid("abc\xff" "def", -1);
	assert((valid) != NULL);
	assert(g_utf8_validate(valid, -1, NULL));
	g_free(valid);
	char *up = g_utf8_strup("hello", -1);
	assert(g_strcmp0((up), ("HELLO")) == 0);
	g_free(up);
}

int main(void)
{
	test_uri_parse();
	test_uri_split_build();
	test_uri_relative();
	test_uri_escape_params();
	test_convert_base64_hmac();
	return 0;
}
