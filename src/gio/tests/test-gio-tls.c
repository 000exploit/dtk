/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO TLS tests: certificate/database loading, in-process TLS client and
 * server handshake, verification failures and overrides, async handshake and
 * cancellation, close-notify, large payloads, ALPN and GSocketClient TLS.
 * Exits 77 (Meson skip) when DTK was built without a TLS backend.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef DTK_TLS_FIXTURE_DIR
#define DTK_TLS_FIXTURE_DIR "tls-fixtures"
#endif

#ifdef DTK_ENABLE_TLS

static gchar *fixture_path(const gchar *name)
{
	return g_strdup_printf("%s/%s", DTK_TLS_FIXTURE_DIR, name);
}

static GBytes *load_fixture(const gchar *name)
{
	gchar *path = fixture_path(name);
	gchar *contents = NULL;
	gsize len = 0;
	GError *error = NULL;
	assert(g_file_get_contents(path, &contents, &len, &error));
	assert(error == NULL);
	g_free(path);
	return g_bytes_new_take(contents, len);
}

static GSocketListener *new_listener(guint16 *port_out)
{
	GError *error = NULL;
	GSocketListener *listener = g_socket_listener_new();
	assert(listener != NULL);
	guint16 port = g_socket_listener_add_any_inet_port(listener, NULL, &error);
	assert(port != 0 && error == NULL);
	*port_out = port;
	return listener;
}

static GSocketConnection *connect_raw(guint16 port)
{
	GError *error = NULL;
	GSocketClient *client = g_socket_client_new();
	g_socket_client_set_timeout(client, 5);
	GSocketConnection *conn = g_socket_client_connect_to_host(
		client, "127.0.0.1", port, NULL, &error);
	assert(conn != NULL && error == NULL);
	g_object_unref(client);
	return conn;
}

static void write_all(GIOStream *stream, const void *data, gsize len)
{
	GError *error = NULL;
	gsize written = 0;
	GOutputStream *out = g_io_stream_get_output_stream(stream);
	assert(g_output_stream_write_all(out, data, len, &written, NULL, &error));
	assert(error == NULL && written == len);
}

static void flush_stream(GIOStream *stream)
{
	GError *error = NULL;
	assert(g_output_stream_flush(g_io_stream_get_output_stream(stream), NULL, &error));
	assert(error == NULL);
}

static void read_exact(GIOStream *stream, void *data, gsize len)
{
	GError *error = NULL;
	gsize got = 0;
	GInputStream *in = g_io_stream_get_input_stream(stream);
	assert(g_input_stream_read_all(in, data, len, &got, NULL, &error));
	assert(error == NULL && got == len);
}

enum {
	SRV_PINGPONG,
	SRV_ECHO_LEN,
	SRV_STALL,
	SRV_CLOSE_CLEAN,
	SRV_CLOSE_ABRUPT,
};

typedef struct {
	GSocketListener *listener;
	GTlsCertificate *cert;
	const gchar *const *alpn;
	gint mode;
	gsize len;
	guint stall_us;
	gboolean ok;
	gboolean handshake_ok;
	GError *error;
} ServerJob;

static gpointer server_thread(gpointer data)
{
	ServerJob *job = data;
	GError *error = NULL;
	GSocketConnection *raw = g_socket_listener_accept(job->listener, NULL, NULL, &error);
	if (!raw) {
		job->error = error;
		return NULL;
	}
	if (job->mode == SRV_STALL) {
		usleep(job->stall_us ? job->stall_us : 400000);
		g_object_unref(raw);
		job->ok = TRUE;
		return NULL;
	}
	GIOStream *tls = g_tls_server_connection_new(G_IO_STREAM(raw), job->cert, &error);
	if (!tls) {
		job->error = error;
		g_object_unref(raw);
		return NULL;
	}
	if (job->alpn)
		g_tls_connection_set_advertised_protocols(G_TLS_CONNECTION(tls), job->alpn);
	if (!g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error)) {
		job->error = error;
		g_object_unref(tls);
		g_object_unref(raw);
		return NULL;
	}
	job->handshake_ok = TRUE;
	GInputStream *in = g_io_stream_get_input_stream(tls);
	GOutputStream *out = g_io_stream_get_output_stream(tls);
	if (job->mode == SRV_PINGPONG || job->mode == SRV_CLOSE_CLEAN) {
		gchar buf[4];
		gsize got = 0;
		if (!g_input_stream_read_all(in, buf, 4, &got, NULL, &error) || got != 4) {
			job->error = error;
		} else if (memcmp(buf, "ping", 4) != 0) {
			job->error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED,
							 "bad ping");
		} else {
			gsize written = 0;
			if (!g_output_stream_write_all(out, "pong", 4, &written, NULL, &error))
				job->error = error;
			else if (!g_output_stream_flush(out, NULL, &error))
				job->error = error;
			else
				job->ok = TRUE;
		}
		if (job->mode == SRV_CLOSE_CLEAN || job->ok) {
			GError *close_err = NULL;
			if (!g_io_stream_close(tls, NULL, &close_err)) {
				if (!job->error)
					job->error = close_err;
				else
					g_error_free(close_err);
			}
		}
	} else if (job->mode == SRV_ECHO_LEN) {
		guint8 *buf = g_malloc(job->len);
		gsize got = 0;
		if (!g_input_stream_read_all(in, buf, job->len, &got, NULL, &error) ||
		    got != job->len) {
			job->error = error ? error :
				g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED,
						    "short read on server");
		} else {
			gsize written = 0;
			if (!g_output_stream_write_all(out, buf, job->len, &written, NULL,
						       &error))
				job->error = error;
			else if (!g_output_stream_flush(out, NULL, &error))
				job->error = error;
			else
				job->ok = TRUE;
		}
		g_free(buf);
		if (job->ok) {
			GError *close_err = NULL;
			if (!g_io_stream_close(tls, NULL, &close_err)) {
				if (!job->error)
					job->error = close_err;
				else
					g_error_free(close_err);
			}
		}
	} else if (job->mode == SRV_CLOSE_ABRUPT) {
		GSocket *sock = g_socket_connection_get_socket(raw);
		g_socket_close(sock, NULL);
		job->ok = TRUE;
	}
	g_object_unref(tls);
	g_object_unref(raw);
	return NULL;
}

static void job_clear(ServerJob *job)
{
	if (job->error)
		g_error_free(job->error);
	job->error = NULL;
}

static GTlsCertificate *server_cert(void)
{
	GError *error = NULL;
	gchar *path = fixture_path("server-combined.pem");
	GTlsCertificate *cert = g_tls_certificate_new_from_file(path, &error);
	assert(cert != NULL && error == NULL);
	g_free(path);
	return cert;
}

static GTlsDatabase *ca_database(void)
{
	GError *error = NULL;
	gchar *path = fixture_path("ca.crt");
	GTlsDatabase *db = g_tls_file_database_new(path, &error);
	assert(db != NULL && error == NULL);
	g_free(path);
	assert(G_IS_TLS_FILE_DATABASE(db));
	return db;
}

typedef struct {
	gboolean accept;
	int signals;
	GTlsCertificateFlags last_errors;
} AcceptData;

static gboolean accept_cert_cb(GTlsConnection *conn, GTlsCertificate *cert,
			       GTlsCertificateFlags errors, gpointer user_data)
{
	(void)conn;
	(void)cert;
	AcceptData *ad = user_data;
	ad->signals++;
	ad->last_errors = errors;
	return ad->accept;
}

static void test_backend(void)
{
	GTlsBackend *backend = g_tls_backend_get_default();
	assert(backend != NULL);
	assert(g_tls_backend_supports_tls(backend));
	assert(!g_tls_backend_supports_dtls(backend));
	assert(g_tls_backend_get_certificate_type(backend) != G_TYPE_INVALID);
	assert(g_tls_backend_get_client_connection_type(backend) != G_TYPE_INVALID);
	assert(g_tls_backend_get_server_connection_type(backend) != G_TYPE_INVALID);
	assert(g_tls_backend_get_file_database_type(backend) != G_TYPE_INVALID);
	GTlsDatabase *db = g_tls_backend_get_default_database(backend);
	assert(db != NULL && G_IS_TLS_DATABASE(db));
	g_object_unref(db);
	GTlsDatabase *file_db = ca_database();
	GTlsDatabase *again = g_tls_backend_get_default_database(backend);
	assert(again != NULL);
	g_object_unref(again);
	g_tls_backend_set_default_database(backend, file_db);
	GTlsDatabase *set_db = g_tls_backend_get_default_database(backend);
	assert(set_db == file_db);
	g_object_unref(set_db);
	g_tls_backend_set_default_database(backend, NULL);
	g_object_unref(file_db);
}

static void test_certificates(void)
{
	GError *error = NULL;
	gchar *path = fixture_path("server.crt");
	gchar *key_path = fixture_path("server.key");
	gchar *combined = fixture_path("server-combined.pem");
	gchar *chain = fixture_path("server-chain.crt");
	gchar *ca_path = fixture_path("ca.crt");
	gchar *p12_path = fixture_path("server.p12");

	GTlsCertificate *cert = g_tls_certificate_new_from_file(path, &error);
	assert(cert != NULL && error == NULL);
	GTlsCertificate *cert_file = g_tls_certificate_new_from_files(path, key_path, &error);
	assert(cert_file != NULL && error == NULL);
	GTlsCertificate *combined_cert = g_tls_certificate_new_from_file(combined, &error);
	assert(combined_cert != NULL && error == NULL);
	assert(g_tls_certificate_is_same(cert, cert_file));
	assert(g_tls_certificate_is_same(cert, combined_cert));
	assert(g_tls_certificate_is_same(cert, cert));

	GBytes *pem_bytes = load_fixture("server-combined.pem");
	gsize pem_len = 0;
	const gchar *pem_data = g_bytes_get_data(pem_bytes, &pem_len);
	GTlsCertificate *pem_cert = g_tls_certificate_new_from_pem(pem_data, (gssize)pem_len,
								    &error);
	assert(pem_cert != NULL && error == NULL);
	assert(g_tls_certificate_is_same(cert, pem_cert));
	g_object_unref(pem_cert);
	g_bytes_unref(pem_bytes);

	GByteArray *der = NULL;
	gchar *pem_out = NULL;
	GByteArray *key_der = NULL;
	gchar *key_pem = NULL;
	g_object_get(cert_file, "certificate", &der, "certificate-pem", &pem_out,
		     "private-key", &key_der, "private-key-pem", &key_pem, NULL);
	assert(der != NULL && der->len > 100);
	assert(pem_out != NULL && strstr(pem_out, "BEGIN CERTIFICATE") != NULL);
	assert(key_der != NULL && key_der->len > 100);
	assert(key_pem != NULL && strstr(key_pem, "BEGIN PRIVATE KEY") != NULL);
	g_byte_array_unref(der);
	GTlsCertificate *prop_cert = g_object_new(G_TYPE_TLS_CERTIFICATE,
						  "certificate-pem", pem_out,
						  "private-key-pem", key_pem, NULL);
	assert(prop_cert != NULL && g_tls_certificate_is_same(prop_cert, cert));
	g_object_unref(prop_cert);
	g_free(pem_out);
	g_free(key_pem);
	g_byte_array_unref(key_der);

	GTlsCertificate *chain_cert = g_tls_certificate_new_from_file(chain, &error);
	assert(chain_cert != NULL && error == NULL);
	GTlsCertificate *issuer = g_tls_certificate_get_issuer(chain_cert);
	assert(issuer != NULL);
	assert(g_tls_certificate_is_same(cert, chain_cert));

	GList *list = g_tls_certificate_list_new_from_file(chain, &error);
	assert(list != NULL && error == NULL);
	assert(g_list_length(list) == 2);
	g_list_free_full(list, g_object_unref);

	GTlsCertificate *ca = g_tls_certificate_new_from_file(ca_path, &error);
	assert(ca != NULL && error == NULL);
	GSocketConnectable *id_ok = g_network_address_new("localhost", 443);
	GSocketConnectable *id_bad = g_network_address_new("wrong.example", 443);
	GSocketConnectable *id_ip = g_network_address_new("127.0.0.1", 443);
	assert(g_tls_certificate_verify(chain_cert, id_ok, ca) ==
	       G_TLS_CERTIFICATE_NO_FLAGS);
	assert(g_tls_certificate_verify(chain_cert, id_ip, ca) ==
	       G_TLS_CERTIFICATE_NO_FLAGS);
	GTlsCertificateFlags bad = g_tls_certificate_verify(chain_cert, id_bad, ca);
	assert((bad & G_TLS_CERTIFICATE_BAD_IDENTITY) != 0);
	GTlsCertificateFlags unknown = g_tls_certificate_verify(chain_cert, id_ok, NULL);
	assert((unknown & G_TLS_CERTIFICATE_UNKNOWN_CA) != 0);
	GTlsCertificate *invalid_cert = g_tls_certificate_new_from_pem(
		"-----BEGIN CERTIFICATE-----\nZm9v\n-----END CERTIFICATE-----\n", -1,
		&error);
	assert(invalid_cert == NULL && error != NULL);
	assert(g_error_matches(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE));
	g_clear_error(&error);
	assert(g_tls_certificate_new_from_file("/nonexistent/dtk-tls-cert.pem", &error) == NULL);
	assert(error != NULL);
	g_clear_error(&error);

#ifndef DTK_TLS_BACKEND_MBEDTLS
	GTlsCertificate *p12 = g_tls_certificate_new_from_file_with_password(p12_path, "secret",
									      &error);
	assert(p12 != NULL && error == NULL);
	assert(g_tls_certificate_is_same(p12, cert));
	assert(g_tls_certificate_new_from_file_with_password(p12_path, "wrong", &error) == NULL);
	assert(error != NULL);
	g_clear_error(&error);
	GTlsCertificate *p12_mem = NULL;
	{
		GBytes *b = load_fixture("server.p12");
		gsize len = 0;
		const guint8 *bytes = g_bytes_get_data(b, &len);
		p12_mem = g_tls_certificate_new_from_pkcs12(bytes, len, "secret", &error);
		assert(p12_mem != NULL && error == NULL);
		g_bytes_unref(b);
	}
	assert(g_tls_certificate_is_same(p12_mem, cert));
	g_object_unref(p12_mem);
	g_object_unref(p12);
#else
	/* mbedTLS has no PKCS#12 container parser: report not-supported. */
	assert(g_tls_certificate_new_from_file_with_password(p12_path, "secret", &error) == NULL);
	assert(error != NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED));
	g_clear_error(&error);
	{
		GBytes *b = load_fixture("server.p12");
		gsize len = 0;
		const guint8 *bytes = g_bytes_get_data(b, &len);
		assert(g_tls_certificate_new_from_pkcs12(bytes, len, "secret", &error) == NULL);
		assert(error != NULL);
		assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED));
		g_clear_error(&error);
		g_bytes_unref(b);
	}
#endif
	assert(g_tls_certificate_new_from_pkcs11_uris("pkcs11:token=x", NULL, &error) == NULL);
	assert(error != NULL);
	g_clear_error(&error);

	GDateTime *nb = g_tls_certificate_get_not_valid_before(cert);
	GDateTime *na = g_tls_certificate_get_not_valid_after(cert);
	assert(nb != NULL && na != NULL);
	g_date_time_unref(nb);
	g_date_time_unref(na);
	gchar *subj = g_tls_certificate_get_subject_name(cert);
	assert(subj != NULL && strstr(subj, "localhost") != NULL);
	g_free(subj);
	GPtrArray *dns = g_tls_certificate_get_dns_names(cert);
	assert(dns != NULL && dns->len >= 1);
	g_ptr_array_unref(dns);
	GPtrArray *ips = g_tls_certificate_get_ip_addresses(cert);
	assert(ips != NULL && ips->len >= 1);
	g_ptr_array_unref(ips);

	GTlsDatabase *db = ca_database();
	assert(g_tls_database_verify_chain(db, chain_cert,
					   G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER,
					   id_ok, NULL, 0, NULL, &error) ==
	       G_TLS_CERTIFICATE_NO_FLAGS);
	assert(error == NULL);
	GTlsCertificateFlags dbbad = g_tls_database_verify_chain(
		db, chain_cert, G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER, id_bad,
		NULL, 0, NULL, &error);
	assert(error == NULL && (dbbad & G_TLS_CERTIFICATE_BAD_IDENTITY) != 0);
	gchar *other_ca_path = fixture_path("other-ca.crt");
	GTlsDatabase *bad_db = g_tls_file_database_new(other_ca_path, &error);
	assert(bad_db != NULL && error == NULL);
	g_free(other_ca_path);
	GTlsCertificateFlags dbunknown = g_tls_database_verify_chain(
		bad_db, chain_cert, G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER, id_ok,
		NULL, 0, NULL, &error);
	assert(error == NULL && (dbunknown & G_TLS_CERTIFICATE_UNKNOWN_CA) != 0);
	GTlsDatabase *invalid_db = g_tls_file_database_new("/nonexistent/ca.pem", &error);
	assert(invalid_db == NULL && error != NULL);
	g_clear_error(&error);
	g_object_unref(bad_db);
	g_object_unref(db);

	GTlsPassword *password = g_tls_password_new(G_TLS_PASSWORD_NONE, "desc");
	assert(strcmp(g_tls_password_get_description(password), "desc") == 0);
	g_tls_password_set_value(password, (const guchar *)"pw", -1);
	gsize plen = 0;
	const guchar *pval = g_tls_password_get_value(password, &plen);
	assert(plen == 2 && memcmp(pval, "pw", 2) == 0);
	assert(g_tls_password_get_warning(password) != NULL);
	g_tls_password_set_warning(password, "warn");
	assert(strcmp(g_tls_password_get_warning(password), "warn") == 0);
	GTlsInteraction *interaction = g_object_new(G_TYPE_TLS_INTERACTION, NULL);
	assert(g_tls_interaction_invoke_ask_password(interaction, password, NULL, &error) ==
	       G_TLS_INTERACTION_UNHANDLED);
	assert(error == NULL);
	g_object_unref(interaction);
	g_object_unref(password);

	g_object_unref(id_ok);
	g_object_unref(id_bad);
	g_object_unref(id_ip);
	g_object_unref(ca);
	g_object_unref(chain_cert);
	g_object_unref(cert);
	g_object_unref(cert_file);
	g_object_unref(combined_cert);
	g_free(path);
	g_free(key_path);
	g_free(combined);
	g_free(chain);
	g_free(ca_path);
	g_free(p12_path);
}

static GIOStream *client_tls_from_raw(GIOStream *raw, GSocketConnectable *identity,
				      GTlsDatabase *db, GError **error)
{
	GIOStream *tls = g_tls_client_connection_new(raw, identity, error);
	if (!tls)
		return NULL;
	if (db)
		g_tls_connection_set_database(G_TLS_CONNECTION(tls), db);
	return tls;
}

static void test_handshake_roundtrip_alpn(void)
{
	GError *error = NULL;
	guint16 port = 0;
	GSocketListener *listener = new_listener(&port);
	GTlsCertificate *cert = server_cert();
	GTlsDatabase *db = ca_database();
	const gchar *const alpn_server[] = { "http/1.1", "h2", NULL };
	const gchar *const alpn_client[] = { "h2", "http/1.1", NULL };
	ServerJob job;
	memset(&job, 0, sizeof(job));
	job.listener = listener;
	job.cert = cert;
	job.alpn = alpn_server;
	job.mode = SRV_PINGPONG;
	GThread *thread = g_thread_new("tls-server", server_thread, &job);

	GSocketConnection *raw = connect_raw(port);
	GSocketConnectable *identity = g_network_address_new("localhost", port);
	GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, db, &error);
	assert(tls != NULL && error == NULL);
	g_tls_connection_set_advertised_protocols(G_TLS_CONNECTION(tls), alpn_client);
	assert(g_tls_connection_get_protocol_version(G_TLS_CONNECTION(tls)) ==
	       G_TLS_PROTOCOL_VERSION_UNKNOWN);
	assert(g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
	assert(error == NULL);
	GTlsConnection *conn = G_TLS_CONNECTION(tls);
	assert(g_tls_connection_get_peer_certificate(conn) != NULL);
	assert(g_tls_connection_get_peer_certificate_errors(conn) ==
	       G_TLS_CERTIFICATE_NO_FLAGS);
	assert(g_tls_connection_get_protocol_version(conn) >=
	       G_TLS_PROTOCOL_VERSION_TLS_1_2);
	gchar *suite = g_tls_connection_get_ciphersuite_name(conn);
	assert(suite != NULL && *suite != '\0');
	g_free(suite);
#ifdef DTK_TLS_BACKEND_MBEDTLS
	/* mbedTLS selects the server's preferred protocol (GnuTLS picks h2). */
	assert(g_strcmp0(g_tls_connection_get_negotiated_protocol(conn), "http/1.1") == 0);
	{
		/* mbedTLS exposes RFC 5705 exporter binding, not TLS unique. */
		GByteArray *cb = g_byte_array_new();
		GError *cb_err = NULL;
		assert(g_tls_connection_get_channel_binding_data(
			conn, G_TLS_CHANNEL_BINDING_TLS_EXPORTER, cb, &cb_err));
		assert(cb_err == NULL && cb->len == 32);
		assert(!g_tls_connection_get_channel_binding_data(
			conn, G_TLS_CHANNEL_BINDING_TLS_UNIQUE, cb, &cb_err));
		assert(cb_err != NULL);
		assert(g_error_matches(cb_err, G_TLS_CHANNEL_BINDING_ERROR,
				       G_TLS_CHANNEL_BINDING_ERROR_NOT_SUPPORTED));
		g_clear_error(&cb_err);
		g_byte_array_unref(cb);
	}
#else
	assert(g_strcmp0(g_tls_connection_get_negotiated_protocol(conn), "h2") == 0);
#endif
	assert(g_tls_connection_get_database(conn) == db);
	write_all(tls, "ping", 4);
	flush_stream(tls);
	gchar buf[4] = { 0 };
	read_exact(tls, buf, 4);
	assert(memcmp(buf, "pong", 4) == 0);
	gssize n = g_input_stream_read(g_io_stream_get_input_stream(tls), buf, sizeof(buf),
				       NULL, &error);
	assert(n == 0 && error == NULL);
	assert(g_io_stream_close(tls, NULL, &error));
	assert(error == NULL);
	g_object_unref(tls);
	g_object_unref(raw);
	g_object_unref(identity);
	g_thread_join(thread);
	assert(job.ok && job.error == NULL);
	g_object_unref(db);
	g_object_unref(cert);
	g_socket_listener_close(listener);
	g_object_unref(listener);
}

static void test_verification_failures_and_overrides(void)
{
	GError *error = NULL;
	GTlsCertificate *cert = server_cert();
	GTlsDatabase *db = ca_database();

	/* unknown CA */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("localhost", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, NULL, &error);
		assert(tls != NULL && error == NULL);
		assert(!g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
		assert(error != NULL);
		assert(g_error_matches(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE));
		g_clear_error(&error);
		assert(g_tls_connection_get_peer_certificate(G_TLS_CONNECTION(tls)) != NULL);
		assert((g_tls_connection_get_peer_certificate_errors(G_TLS_CONNECTION(tls)) &
			G_TLS_CERTIFICATE_UNKNOWN_CA) != 0);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		job_clear(&job);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* bad hostname */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("wrong.example", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, db, &error);
		assert(tls != NULL && error == NULL);
		assert(!g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
		assert(error != NULL &&
		       g_error_matches(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE));
		g_clear_error(&error);
		assert((g_tls_connection_get_peer_certificate_errors(G_TLS_CONNECTION(tls)) &
			G_TLS_CERTIFICATE_BAD_IDENTITY) != 0);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		job_clear(&job);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* validation flags 0 accepts without signal */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("off.example", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, NULL, &error);
		assert(tls != NULL && error == NULL);
		assert(g_tls_client_connection_get_validation_flags(
			       G_TLS_CLIENT_CONNECTION(tls)) ==
		       G_TLS_CERTIFICATE_VALIDATE_ALL);
		g_tls_client_connection_set_validation_flags(G_TLS_CLIENT_CONNECTION(tls), 0);
		assert(g_tls_client_connection_get_validation_flags(
			       G_TLS_CLIENT_CONNECTION(tls)) == 0);
		assert(g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
		assert(error == NULL);
		assert(g_tls_connection_get_peer_certificate_errors(G_TLS_CONNECTION(tls)) == 0);
		write_all(tls, "ping", 4);
		flush_stream(tls);
		char buf[4];
		read_exact(tls, buf, 4);
		assert(memcmp(buf, "pong", 4) == 0);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		assert(job.ok && job.error == NULL);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* accept-certificate signal override */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("accept.example", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, NULL, &error);
		assert(tls != NULL && error == NULL);
		AcceptData ad = { TRUE, 0, 0 };
		gulong hid = g_signal_connect_data(tls, "accept-certificate",
						   G_CALLBACK(accept_cert_cb), &ad,
						   NULL, 0);
		assert(hid != 0);
		assert(g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
		assert(error == NULL);
		assert(ad.signals == 1);
		assert((ad.last_errors & (G_TLS_CERTIFICATE_UNKNOWN_CA |
					  G_TLS_CERTIFICATE_BAD_IDENTITY)) != 0);
		assert(g_tls_connection_get_peer_certificate_errors(
			       G_TLS_CONNECTION(tls)) == ad.last_errors);
		write_all(tls, "ping", 4);
		flush_stream(tls);
		char buf[4];
		read_exact(tls, buf, 4);
		assert(memcmp(buf, "pong", 4) == 0);
		g_signal_handler_disconnect(tls, hid);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		assert(job.ok && job.error == NULL);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	g_object_unref(db);
	g_object_unref(cert);
}

static void test_large_payload_and_abrupt_close(void)
{
	GError *error = NULL;
	GTlsCertificate *cert = server_cert();
	GTlsDatabase *db = ca_database();

	/* 64 KiB echo */
	{
		const gsize payload = 65536;
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_ECHO_LEN;
		job.len = payload;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("localhost", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, db, &error);
		assert(tls != NULL && error == NULL);
		assert(g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
		assert(error == NULL);
		guint8 *out = g_malloc(payload), *in = g_malloc(payload);
		for (gsize i = 0; i < payload; i++)
			out[i] = (guint8)((i * 31 + 7) & 0xff);
		write_all(tls, out, payload);
		flush_stream(tls);
		read_exact(tls, in, payload);
		assert(memcmp(out, in, payload) == 0);
		g_free(out);
		g_free(in);
		g_io_stream_close(tls, NULL, &error);
		assert(error == NULL);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		assert(job.ok && job.error == NULL);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* abrupt TCP close: require-close-notify TRUE fails, FALSE returns EOF */
	for (int require = 1; require >= 0; require--) {
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_CLOSE_ABRUPT;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("localhost", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, db, &error);
		assert(tls != NULL && error == NULL);
		g_tls_connection_set_require_close_notify(G_TLS_CONNECTION(tls), require);
		assert(g_tls_connection_get_require_close_notify(G_TLS_CONNECTION(tls)) ==
		       (require ? TRUE : FALSE));
		assert(g_tls_connection_handshake(G_TLS_CONNECTION(tls), NULL, &error));
		assert(error == NULL);
		char buf[8];
		gssize n = g_input_stream_read(g_io_stream_get_input_stream(tls), buf,
					       sizeof(buf), NULL, &error);
		if (require) {
			assert(n < 0 && error != NULL);
			assert(g_error_matches(error, G_TLS_ERROR, G_TLS_ERROR_EOF));
			g_clear_error(&error);
		} else {
			assert(n == 0 && error == NULL);
		}
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		assert(job.ok && job.error == NULL);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	g_object_unref(db);
	g_object_unref(cert);
}

typedef struct {
	gboolean done;
	GError *error;
	gboolean result;
} HandshakeAsyncState;

static void handshake_async_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	HandshakeAsyncState *st = user_data;
	st->result = g_tls_connection_handshake_finish(G_TLS_CONNECTION(source), res,
						       &st->error);
	st->done = TRUE;
}

static gboolean cancel_cb(gpointer data)
{
	if (data)
		g_cancellable_cancel(G_CANCELLABLE(data));
	return FALSE;
}

static void test_async_handshake(void)
{
	GError *error = NULL;
	GTlsCertificate *cert = server_cert();
	GTlsDatabase *db = ca_database();

	/* async success */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("localhost", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, db, &error);
		assert(tls != NULL && error == NULL);
		HandshakeAsyncState st = { FALSE, NULL, FALSE };
		g_tls_connection_handshake_async(G_TLS_CONNECTION(tls), G_PRIORITY_DEFAULT,
						 NULL, handshake_async_done, &st);
		gint64 deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
		while (!st.done && g_get_monotonic_time() < deadline)
			g_main_context_iteration(NULL, TRUE);
		assert(st.done && st.result && st.error == NULL);
		write_all(tls, "ping", 4);
		flush_stream(tls);
		char buf[4];
		read_exact(tls, buf, 4);
		assert(memcmp(buf, "pong", 4) == 0);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		assert(job.ok && job.error == NULL);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* async cancellation while server stalls */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_STALL;
		job.stall_us = 400000;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketConnection *raw = connect_raw(port);
		GSocketConnectable *identity = g_network_address_new("localhost", port);
		GIOStream *tls = client_tls_from_raw(G_IO_STREAM(raw), identity, db, &error);
		assert(tls != NULL && error == NULL);
		GCancellable *cancel = g_cancellable_new();
		g_timeout_add(100, cancel_cb, cancel);
		HandshakeAsyncState st = { FALSE, NULL, FALSE };
		g_tls_connection_handshake_async(G_TLS_CONNECTION(tls), G_PRIORITY_DEFAULT,
						 cancel, handshake_async_done, &st);
		gint64 deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
		while (!st.done && g_get_monotonic_time() < deadline)
			g_main_context_iteration(NULL, TRUE);
		assert(st.done);
		assert(!st.result && st.error != NULL);
		assert(g_error_matches(st.error, G_IO_ERROR, G_IO_ERROR_CANCELLED));
		g_clear_error(&st.error);
		g_object_unref(cancel);
		g_object_unref(tls);
		g_object_unref(raw);
		g_object_unref(identity);
		g_thread_join(thread);
		job_clear(&job);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	g_object_unref(db);
	g_object_unref(cert);
}

typedef struct {
	int handshaking;
	int handshaked;
	int complete;
	int accepts;
	gboolean saw_tls_client_connection;
	gboolean accept;
} ClientSignals;

static void client_event_cb(GSocketClient *client, GSocketClientEvent event,
			    GSocketConnectable *connectable, GIOStream *connection,
			    gpointer user_data)
{
	(void)client;
	(void)connectable;
	ClientSignals *sig = user_data;
	if (event == G_SOCKET_CLIENT_TLS_HANDSHAKING) {
		sig->handshaking++;
		if (connection && G_IS_TLS_CLIENT_CONNECTION(connection))
			sig->saw_tls_client_connection = TRUE;
	} else if (event == G_SOCKET_CLIENT_TLS_HANDSHAKED) {
		sig->handshaked++;
		if (connection && G_IS_TLS_CLIENT_CONNECTION(connection))
			sig->saw_tls_client_connection = TRUE;
	} else if (event == G_SOCKET_CLIENT_COMPLETE) {
		sig->complete++;
	}
}

static gboolean client_accept_cb(GSocketClient *client, GTlsCertificate *cert,
				 GTlsCertificateFlags errors, gpointer user_data)
{
	(void)client;
	(void)cert;
	(void)errors;
	ClientSignals *sig = user_data;
	sig->accepts++;
	return sig->accept;
}

static void test_socket_client_tls(void)
{
	GError *error = NULL;
	GTlsCertificate *cert = server_cert();

	/* success with GSocketClient::accept-certificate override */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketClient *client = g_socket_client_new();
		assert(!g_socket_client_get_tls(client));
		assert(g_socket_client_get_tls_validation_flags(client) ==
		       G_TLS_CERTIFICATE_VALIDATE_ALL);
		g_socket_client_set_tls(client, TRUE);
		assert(g_socket_client_get_tls(client));
		g_socket_client_set_timeout(client, 5);
		ClientSignals sig = { 0, 0, 0, 0, FALSE, TRUE };
		gulong ev = g_signal_connect_data(client, "event",
						  G_CALLBACK(client_event_cb), &sig,
						  NULL, 0);
		gulong acc = g_signal_connect_data(client, "accept-certificate",
						   G_CALLBACK(client_accept_cb), &sig,
						   NULL, 0);
		GSocketConnection *conn = g_socket_client_connect_to_host(
			client, "127.0.0.1", port, NULL, &error);
		assert(conn != NULL && error == NULL);
		assert(G_IS_SOCKET_CONNECTION(conn));
		assert(g_socket_connection_get_socket(conn) != NULL);
		assert(sig.handshaking == 1 && sig.handshaked == 1);
		assert(sig.complete >= 1);
		assert(sig.saw_tls_client_connection);
		assert(sig.accepts == 1);
		write_all(G_IO_STREAM(conn), "ping", 4);
		flush_stream(G_IO_STREAM(conn));
		char buf[4];
		read_exact(G_IO_STREAM(conn), buf, 4);
		assert(memcmp(buf, "pong", 4) == 0);
		assert(g_io_stream_close(G_IO_STREAM(conn), NULL, &error));
		assert(error == NULL);
		g_object_unref(conn);
		g_signal_handler_disconnect(client, ev);
		g_signal_handler_disconnect(client, acc);
		g_object_unref(client);
		g_thread_join(thread);
		assert(job.ok && job.error == NULL);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* failure without override propagates G_TLS_ERROR_BAD_CERTIFICATE */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_PINGPONG;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketClient *client = g_socket_client_new();
		g_socket_client_set_tls(client, TRUE);
		g_socket_client_set_timeout(client, 5);
		GSocketConnection *conn = g_socket_client_connect_to_host(
			client, "127.0.0.1", port, NULL, &error);
		assert(conn == NULL && error != NULL);
		assert(g_error_matches(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE));
		g_clear_error(&error);
		g_object_unref(client);
		g_thread_join(thread);
		job_clear(&job);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	/* timeout while server stalls handshake */
	{
		guint16 port = 0;
		GSocketListener *listener = new_listener(&port);
		ServerJob job;
		memset(&job, 0, sizeof(job));
		job.listener = listener;
		job.cert = cert;
		job.mode = SRV_STALL;
		job.stall_us = 1500000;
		GThread *thread = g_thread_new("tls-server", server_thread, &job);
		GSocketClient *client = g_socket_client_new();
		g_socket_client_set_tls(client, TRUE);
		g_socket_client_set_tls_validation_flags(client, 0);
		assert(g_socket_client_get_tls_validation_flags(client) == 0);
		g_socket_client_set_timeout(client, 1);
		GSocketConnection *conn = g_socket_client_connect_to_host(
			client, "127.0.0.1", port, NULL, &error);
		assert(conn == NULL && error != NULL);
		assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT));
		g_clear_error(&error);
		g_object_unref(client);
		g_thread_join(thread);
		job_clear(&job);
		g_socket_listener_close(listener);
		g_object_unref(listener);
	}

	g_object_unref(cert);
}

#endif /* DTK_ENABLE_TLS */

int main(void)
{
#ifdef DTK_ENABLE_TLS
	GTlsBackend *backend = g_tls_backend_get_default();
	if (!backend || !g_tls_backend_supports_tls(backend)) {
		printf("test-gio-tls: skipped (TLS backend disabled)\n");
		return 77;
	}
	test_backend();
	test_certificates();
	test_handshake_roundtrip_alpn();
	test_verification_failures_and_overrides();
	test_large_payload_and_abrupt_close();
	test_async_handshake();
	test_socket_client_tls();
	printf("test-gio-tls: OK\n");
	return 0;
#else
	printf("test-gio-tls: skipped (TLS backend disabled)\n");
	return 77;
#endif
}
