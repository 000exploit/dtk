/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO optional GnuTLS backend: GTlsCertificate, GTlsDatabase,
 * GTlsFileDatabase, GTlsConnection (client/server), GTlsInteraction and
 * GTlsBackend implemented with GnuTLS.
 */
#include "gio-private.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <gnutls/gnutls.h>
#include <gnutls/pkcs12.h>
#include <gnutls/x509.h>

G_DEFINE_QUARK(g-tls-error-quark, g_tls_error)
G_DEFINE_QUARK(g-tls-channel-binding-error-quark, g_tls_channel_binding_error)

GType dtk_tls_file_database_get_type(void);
GType dtk_tls_client_connection_get_type(void);
GType dtk_tls_server_connection_get_type(void);
GType dtk_tls_backend_get_type(void);
GType dtk_tls_input_stream_get_type(void);
GType dtk_tls_output_stream_get_type(void);
static void dtk_tls_global_init_once(void)
{
	static gsize initialized = 0;
	if (g_once_init_enter(&initialized)) {
		gnutls_global_init();
		g_once_init_leave(&initialized, 1);
	}
}

#ifdef G_TYPE_BYTE_ARRAY
#define DTK_TLS_TYPE_BYTE_ARRAY G_TYPE_BYTE_ARRAY
#else
static GType dtk_tls_byte_array_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id)) {
		GType type = g_boxed_type_register_static(
			"GByteArray", (GBoxedCopyFunc)(void (*)(void))g_byte_array_ref,
			(GBoxedFreeFunc)(void (*)(void))g_byte_array_unref);
		g_once_init_leave(&id, type);
	}
	return (GType)id;
}
#define DTK_TLS_TYPE_BYTE_ARRAY (dtk_tls_byte_array_get_type())
#endif

static void dtk_tls_set_error(GError **error, GQuark domain, gint code, const gchar *msg)
{
	if (error && !*error)
		g_set_error_literal(error, domain, code, msg);
}

static void dtk_tls_set_gnutls_error(GError **error, gint ret, const gchar *context)
{
	if (!error || *error)
		return;
	g_set_error(error, G_TLS_ERROR, G_TLS_ERROR_HANDSHAKE, "%s: %s", context,
		    gnutls_strerror(ret));
}

/* ------------------------------------------------------------------ */
/* PEM / key parsing helpers                                           */
/* ------------------------------------------------------------------ */

static GPtrArray *dtk_tls_collect_pem_blocks(const gchar *data, gsize len, gboolean want_certs)
{
	GPtrArray *blocks = g_ptr_array_new_with_free_func(g_free);
	if (!data || len == 0)
		return blocks;
	gchar *copy = g_strndup(data, len);
	const gchar *p = copy;
	while ((p = strstr(p, "-----BEGIN ")) != NULL) {
		const gchar *label_start = p + 11;
		const gchar *label_end = strstr(label_start, "-----");
		if (!label_end)
			break;
		gchar *label = g_strndup(label_start, (gsize)(label_end - label_start));
		gchar *end_marker = g_strdup_printf("-----END %s-----", label);
		const gchar *end = strstr(label_end + 5, end_marker);
		if (!end) {
			g_free(label);
			g_free(end_marker);
			break;
		}
		gsize block_end = (gsize)((end + strlen(end_marker)) - copy);
		gboolean want = FALSE;
		if (want_certs) {
			want = strcmp(label, "CERTIFICATE") == 0 ||
			       strcmp(label, "X509 CERTIFICATE") == 0;
		} else {
			static const gchar suffix[] = "PRIVATE KEY";
			gsize label_len = strlen(label);
			gsize suffix_len = sizeof(suffix) - 1;
			want = label_len >= suffix_len &&
			       memcmp(label + label_len - suffix_len, suffix, suffix_len) == 0;
		}
		if (want)
			g_ptr_array_add(blocks, g_strndup(p, block_end - (gsize)(p - copy)));
		p = copy + block_end;
		g_free(label);
		g_free(end_marker);
	}
	g_free(copy);
	return blocks;
}

static gboolean dtk_tls_parse_certs(const gchar *data, gsize len, gboolean allow_der,
				    gnutls_x509_crt_t **out_certs, guint *out_n,
				    GError **error)
{
	if (out_certs)
		*out_certs = NULL;
	if (out_n)
		*out_n = 0;
	if (!data || len == 0) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Empty certificate data");
		return FALSE;
	}
	GPtrArray *blocks = dtk_tls_collect_pem_blocks(data, len, TRUE);
	gnutls_x509_crt_t *certs = NULL;
	unsigned n = 0;
	int ret = GNUTLS_E_NO_CERTIFICATE_FOUND;
	if (blocks->len > 0) {
		GByteArray *pem = g_byte_array_new();
		for (guint i = 0; i < blocks->len; i++)
			g_byte_array_append(pem, blocks->pdata[i],
					    (guint)strlen((const gchar *)blocks->pdata[i]));
		gnutls_datum_t datum = { .data = pem->data, .size = pem->len };
		ret = gnutls_x509_crt_list_import2(&certs, &n, &datum,
						   GNUTLS_X509_FMT_PEM,
						   GNUTLS_X509_CRT_LIST_IMPORT_FAIL_IF_EXCEED);
		g_byte_array_unref(pem);
	} else if (allow_der) {
		gnutls_datum_t datum = { .data = (unsigned char *)(guintptr)data,
					 .size = (unsigned)len };
		ret = gnutls_x509_crt_list_import2(&certs, &n, &datum,
						   GNUTLS_X509_FMT_DER,
						   GNUTLS_X509_CRT_LIST_IMPORT_FAIL_IF_EXCEED);
	}
	g_ptr_array_unref(blocks);
	if (ret < 0 || n == 0 || !certs) {
		if (certs)
			gnutls_free(certs);
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Could not parse PEM certificate data");
		return FALSE;
	}
	if (out_certs)
		*out_certs = certs;
	else {
		for (unsigned i = 0; i < n; i++)
			gnutls_x509_crt_deinit(certs[i]);
		gnutls_free(certs);
	}
	if (out_n)
		*out_n = n;
	return TRUE;
}

static gboolean dtk_tls_parse_key(const gchar *data, gsize len, const gchar *password,
				  gboolean allow_der, gboolean allow_missing,
				  gnutls_x509_privkey_t *out_key, GError **error)
{
	if (out_key)
		*out_key = NULL;
	if (!data || len == 0) {
		if (allow_missing)
			return TRUE;
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Empty private key data");
		return FALSE;
	}
	GPtrArray *blocks = dtk_tls_collect_pem_blocks(data, len, FALSE);
	if (blocks->len == 0 && !allow_der) {
		g_ptr_array_unref(blocks);
		if (allow_missing)
			return TRUE;
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "No private key found");
		return FALSE;
	}
	gnutls_x509_privkey_t key = NULL;
	if (gnutls_x509_privkey_init(&key) < 0) {
		g_ptr_array_unref(blocks);
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_MISC,
				  "Could not allocate private key");
		return FALSE;
	}
	gnutls_datum_t datum;
	gnutls_x509_crt_fmt_t fmt;
	if (blocks->len > 0) {
		datum.data = (unsigned char *)blocks->pdata[0];
		datum.size = (unsigned)strlen((const gchar *)blocks->pdata[0]);
		fmt = GNUTLS_X509_FMT_PEM;
	} else {
		datum.data = (unsigned char *)(guintptr)data;
		datum.size = (unsigned)len;
		fmt = GNUTLS_X509_FMT_DER;
	}
	int ret = gnutls_x509_privkey_import2(key, &datum, fmt, password, 0);
	g_ptr_array_unref(blocks);
	if (ret < 0) {
		gnutls_x509_privkey_deinit(key);
		if (ret == GNUTLS_E_DECRYPTION_FAILED || ret == GNUTLS_E_INVALID_PASSWORD ||
		    ret == GNUTLS_E_PK_DECRYPTION_FAILED)
			dtk_tls_set_error(error, G_TLS_ERROR,
					  G_TLS_ERROR_BAD_CERTIFICATE_PASSWORD,
					  "Could not decrypt private key");
		else
			dtk_tls_set_error(error, G_TLS_ERROR,
					  G_TLS_ERROR_BAD_CERTIFICATE,
					  "Could not parse private key");
		return FALSE;
	}
	if (out_key)
		*out_key = key;
	else
		gnutls_x509_privkey_deinit(key);
	return TRUE;
}

/*
 * if allow_der is TRUE and no PEM key block is present, try DER key import.
 * For combined PEM files with no key block, simply return TRUE with NULL key.
 */
static gboolean dtk_tls_parse_key_optional(const gchar *data, gsize len, const gchar *password,
					   gboolean der_fallback, gnutls_x509_privkey_t *out_key,
					   GError **error)
{
	if (out_key)
		*out_key = NULL;
	if (!data || len == 0)
		return TRUE;
	GPtrArray *blocks = dtk_tls_collect_pem_blocks(data, len, FALSE);
	gsize nblocks = blocks->len;
	g_ptr_array_unref(blocks);
	if (nblocks == 0 && !der_fallback)
		return TRUE;
	if (nblocks == 0 && der_fallback) {
		/* Try DER; if it was not a key, treat as missing. */
		gnutls_x509_privkey_t key = NULL;
		if (gnutls_x509_privkey_init(&key) < 0)
			return TRUE;
		gnutls_datum_t datum = { .data = (unsigned char *)(guintptr)data,
					 .size = (unsigned)len };
		if (gnutls_x509_privkey_import2(key, &datum, GNUTLS_X509_FMT_DER,
						password, 0) < 0) {
			gnutls_x509_privkey_deinit(key);
			return TRUE;
		}
		if (out_key)
			*out_key = key;
		else
			gnutls_x509_privkey_deinit(key);
		return TRUE;
	}
	return dtk_tls_parse_key(data, len, password, FALSE, FALSE, out_key, error);
}

static gboolean dtk_tls_key_matches_cert(gnutls_x509_privkey_t key, gnutls_x509_crt_t crt)
{
	if (!key || !crt)
		return TRUE;
	unsigned char kid[64], cid[64];
	size_t klen = sizeof(kid), clen = sizeof(cid);
	if (gnutls_x509_privkey_get_key_id(key, 0, kid, &klen) < 0)
		return TRUE;
	if (gnutls_x509_crt_get_key_id(crt, 0, cid, &clen) < 0)
		return TRUE;
	return klen == clen && memcmp(kid, cid, klen) == 0;
}

/* ------------------------------------------------------------------ */
/* GTlsCertificate                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	gnutls_x509_crt_t *crts;
	guint n_crts;
	gnutls_x509_privkey_t key;
	GTlsCertificate *issuer;
	gchar *pkcs11_uri;
	gchar *private_key_pkcs11_uri;
} DTKTlsCertificatePriv;

enum {
	CERT_PROP_0,
	CERT_PROP_CERTIFICATE,
	CERT_PROP_CERTIFICATE_PEM,
	CERT_PROP_PRIVATE_KEY,
	CERT_PROP_PRIVATE_KEY_PEM,
	CERT_PROP_ISSUER,
	CERT_PROP_PKCS11_URI,
	CERT_PROP_PRIVATE_KEY_PKCS11_URI,
	CERT_PROP_NOT_VALID_BEFORE,
	CERT_PROP_NOT_VALID_AFTER,
	CERT_PROP_SUBJECT_NAME,
	CERT_PROP_ISSUER_NAME,
};

G_DEFINE_TYPE(GTlsCertificate, g_tls_certificate, G_TYPE_OBJECT)

static DTKTlsCertificatePriv *dtk_tls_cert_priv(GTlsCertificate *cert)
{
	return cert ? cert->priv : NULL;
}

static void dtk_tls_cert_clear_crts(DTKTlsCertificatePriv *priv)
{
	if (!priv)
		return;
	if (priv->crts) {
		for (guint i = 0; i < priv->n_crts; i++)
			gnutls_x509_crt_deinit(priv->crts[i]);
		gnutls_free(priv->crts);
		priv->crts = NULL;
	}
	priv->n_crts = 0;
	g_clear_object(&priv->issuer);
}

static gchar *dtk_tls_cert_export_pem(DTKTlsCertificatePriv *priv)
{
	if (!priv || priv->n_crts == 0)
		return NULL;
	GByteArray *arr = g_byte_array_new();
	for (guint i = 0; i < priv->n_crts; i++) {
		gnutls_datum_t out = { 0 };
		if (gnutls_x509_crt_export2(priv->crts[i], GNUTLS_X509_FMT_PEM, &out) >= 0) {
			g_byte_array_append(arr, out.data, out.size);
			gnutls_free(out.data);
		}
	}
	gchar *res = g_strndup((const gchar *)arr->data, arr->len);
	g_byte_array_unref(arr);
	return res;
}

static GByteArray *dtk_tls_cert_leaf_der(DTKTlsCertificatePriv *priv)
{
	if (!priv || priv->n_crts == 0)
		return NULL;
	gnutls_datum_t out = { 0 };
	if (gnutls_x509_crt_export2(priv->crts[0], GNUTLS_X509_FMT_DER, &out) < 0)
		return NULL;
	GByteArray *arr = g_byte_array_sized_new(out.size);
	g_byte_array_append(arr, out.data, out.size);
	gnutls_free(out.data);
	return arr;
}

static GByteArray *dtk_tls_cert_key_pkcs8(DTKTlsCertificatePriv *priv, gnutls_x509_crt_fmt_t fmt,
					  gchar **out_pem)
{
	if (out_pem)
		*out_pem = NULL;
	if (!priv || !priv->key)
		return NULL;
	gnutls_datum_t out = { 0 };
	if (gnutls_x509_privkey_export2_pkcs8(priv->key, fmt, NULL, 0, &out) < 0)
		return NULL;
	if (fmt == GNUTLS_X509_FMT_PEM) {
		if (out_pem)
			*out_pem = g_strndup((const gchar *)out.data, out.size);
		gnutls_free(out.data);
		return NULL;
	}
	GByteArray *arr = g_byte_array_sized_new(out.size);
	g_byte_array_append(arr, out.data, out.size);
	gnutls_free(out.data);
	return arr;
}

static void dtk_tls_cert_rebuild_issuer(GTlsCertificate *self)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(self);
	if (!priv)
		return;
	g_clear_object(&priv->issuer);
	if (priv->n_crts <= 1)
		return;
	GByteArray *pem = g_byte_array_new();
	for (guint i = 1; i < priv->n_crts; i++) {
		gnutls_datum_t out = { 0 };
		if (gnutls_x509_crt_export2(priv->crts[i], GNUTLS_X509_FMT_PEM, &out) >= 0) {
			g_byte_array_append(pem, out.data, out.size);
			gnutls_free(out.data);
		}
	}
	GError *err = NULL;
	GTlsCertificate *issuer = g_tls_certificate_new_from_pem(
		(const gchar *)pem->data, (gssize)pem->len, &err);
	g_byte_array_unref(pem);
	if (err)
		g_error_free(err);
	priv->issuer = issuer;
}

static void dtk_tls_certificate_set_crts(GTlsCertificate *self, gnutls_x509_crt_t *crts,
					 guint n)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(self);
	if (!priv)
		return;
	dtk_tls_cert_clear_crts(priv);
	priv->crts = crts;
	priv->n_crts = n;
	dtk_tls_cert_rebuild_issuer(self);
}

static gboolean dtk_tls_certificate_load_pem(GTlsCertificate *self, const gchar *data,
					     gsize len, const gchar *password,
					     GError **error)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(self);
	gnutls_x509_crt_t *crts = NULL;
	guint n = 0;
	if (!dtk_tls_parse_certs(data, len, TRUE, &crts, &n, error))
		return FALSE;
	gnutls_x509_privkey_t key = NULL;
	if (!dtk_tls_parse_key_optional(data, len, password, TRUE, &key, error)) {
		for (guint i = 0; i < n; i++)
			gnutls_x509_crt_deinit(crts[i]);
		gnutls_free(crts);
		return FALSE;
	}
	if (key && !dtk_tls_key_matches_cert(key, crts[0])) {
		gnutls_x509_privkey_deinit(key);
		for (guint i = 0; i < n; i++)
			gnutls_x509_crt_deinit(crts[i]);
		gnutls_free(crts);
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Private key does not match certificate");
		return FALSE;
	}
	priv->key = key;
	dtk_tls_certificate_set_crts(self, crts, n);
	return TRUE;
}

static void g_tls_certificate_finalize(GObject *object)
{
	GTlsCertificate *self = (GTlsCertificate *)object;
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(self);
	if (priv) {
		dtk_tls_cert_clear_crts(priv);
		if (priv->key)
			gnutls_x509_privkey_deinit(priv->key);
		g_free(priv->pkcs11_uri);
		g_free(priv->private_key_pkcs11_uri);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_tls_certificate_parent_class)->finalize(object);
}

static void g_tls_certificate_set_property(GObject *object, guint id, const GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	GTlsCertificate *self = (GTlsCertificate *)object;
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(self);
	if (!priv)
		return;
	switch (id) {
	case CERT_PROP_CERTIFICATE_PEM: {
		const gchar *pem = g_value_get_string(value);
		if (pem) {
			GError *err = NULL;
			if (!dtk_tls_certificate_load_pem(self, pem, strlen(pem), NULL, &err)) {
				if (err)
					g_error_free(err);
			}
		}
		break;
	}
	case CERT_PROP_CERTIFICATE: {
		GByteArray *der = g_value_get_boxed(value);
		if (der && der->data) {
			gnutls_x509_crt_t *crts = NULL;
			guint n = 0;
			GError *err = NULL;
			if (dtk_tls_parse_certs((const gchar *)der->data, der->len, TRUE,
						&crts, &n, &err))
				dtk_tls_certificate_set_crts(self, crts, n);
			if (err)
				g_error_free(err);
		}
		break;
	}
	case CERT_PROP_PRIVATE_KEY_PEM: {
		const gchar *pem = g_value_get_string(value);
		if (pem) {
			gnutls_x509_privkey_t key = NULL;
			GError *err = NULL;
			if (dtk_tls_parse_key_optional(pem, strlen(pem), NULL, TRUE, &key, &err)) {
				if (key) {
					if (priv->key)
						gnutls_x509_privkey_deinit(priv->key);
					priv->key = key;
				}
			}
			if (err)
				g_error_free(err);
		}
		break;
	}
	case CERT_PROP_PRIVATE_KEY: {
		GByteArray *der = g_value_get_boxed(value);
		if (der && der->data) {
			gnutls_x509_privkey_t key = NULL;
			GError *err = NULL;
			if (dtk_tls_parse_key_optional((const gchar *)der->data, der->len,
						       NULL, TRUE, &key, &err)) {
				if (key) {
					if (priv->key)
						gnutls_x509_privkey_deinit(priv->key);
					priv->key = key;
				}
			}
			if (err)
				g_error_free(err);
		}
		break;
	}
	case CERT_PROP_PKCS11_URI:
		g_free(priv->pkcs11_uri);
		priv->pkcs11_uri = g_strdup(g_value_get_string(value));
		break;
	case CERT_PROP_PRIVATE_KEY_PKCS11_URI:
		g_free(priv->private_key_pkcs11_uri);
		priv->private_key_pkcs11_uri = g_strdup(g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void g_tls_certificate_get_property(GObject *object, guint id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	GTlsCertificate *self = (GTlsCertificate *)object;
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(self);
	switch (id) {
	case CERT_PROP_CERTIFICATE: {
		GByteArray *der = priv ? dtk_tls_cert_leaf_der(priv) : NULL;
		if (der) {
			g_value_set_boxed(value, der);
			g_byte_array_unref(der);
		} else {
			g_value_set_boxed(value, NULL);
		}
		break;
	}
	case CERT_PROP_CERTIFICATE_PEM: {
		gchar *pem = priv ? dtk_tls_cert_export_pem(priv) : NULL;
		g_value_take_string(value, pem);
		break;
	}
	case CERT_PROP_PRIVATE_KEY: {
		GByteArray *der = priv ? dtk_tls_cert_key_pkcs8(priv, GNUTLS_X509_FMT_DER,
							       NULL) : NULL;
		if (der) {
			g_value_set_boxed(value, der);
			g_byte_array_unref(der);
		} else {
			g_value_set_boxed(value, NULL);
		}
		break;
	}
	case CERT_PROP_PRIVATE_KEY_PEM: {
		gchar *pem = NULL;
		if (priv)
			dtk_tls_cert_key_pkcs8(priv, GNUTLS_X509_FMT_PEM, &pem);
		g_value_take_string(value, pem);
		break;
	}
	case CERT_PROP_ISSUER:
		g_value_set_object(value, priv ? priv->issuer : NULL);
		break;
	case CERT_PROP_PKCS11_URI:
		g_value_set_string(value, priv ? priv->pkcs11_uri : NULL);
		break;
	case CERT_PROP_PRIVATE_KEY_PKCS11_URI:
		g_value_set_string(value, priv ? priv->private_key_pkcs11_uri : NULL);
		break;
	case CERT_PROP_NOT_VALID_BEFORE: {
		GDateTime *dt = g_tls_certificate_get_not_valid_before(self);
		g_value_take_boxed(value, dt);
		break;
	}
	case CERT_PROP_NOT_VALID_AFTER: {
		GDateTime *dt = g_tls_certificate_get_not_valid_after(self);
		g_value_take_boxed(value, dt);
		break;
	}
	case CERT_PROP_SUBJECT_NAME: {
		gchar *name = g_tls_certificate_get_subject_name(self);
		g_value_take_string(value, name);
		break;
	}
	case CERT_PROP_ISSUER_NAME: {
		gchar *name = g_tls_certificate_get_issuer_name(self);
		g_value_take_string(value, name);
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static GTlsCertificateFlags dtk_tls_certificate_verify_vfunc(GTlsCertificate *cert,
							     GSocketConnectable *identity,
							     GTlsCertificate *trusted_ca);

static void g_tls_certificate_class_init(GTlsCertificateClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_tls_certificate_finalize;
	oc->set_property = g_tls_certificate_set_property;
	oc->get_property = g_tls_certificate_get_property;
	klass->verify = dtk_tls_certificate_verify_vfunc;

	g_object_class_install_property(oc, CERT_PROP_CERTIFICATE,
		g_param_spec_boxed("certificate", "Certificate", "DER encoded leaf certificate",
				   DTK_TLS_TYPE_BYTE_ARRAY,
				   G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_CERTIFICATE_PEM,
		g_param_spec_string("certificate-pem", "Certificate PEM", "PEM encoded certificate",
				    NULL, G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_PRIVATE_KEY,
		g_param_spec_boxed("private-key", "Private key", "DER encoded private key",
				   DTK_TLS_TYPE_BYTE_ARRAY,
				   G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_PRIVATE_KEY_PEM,
		g_param_spec_string("private-key-pem", "Private key PEM", "PEM encoded private key",
				    NULL, G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_ISSUER,
		g_param_spec_object("issuer", "Issuer", "Issuer certificate",
				    G_TYPE_TLS_CERTIFICATE, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_PKCS11_URI,
		g_param_spec_string("pkcs11-uri", "PKCS#11 URI", "PKCS#11 URI",
				    NULL, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_PRIVATE_KEY_PKCS11_URI,
		g_param_spec_string("private-key-pkcs11-uri", "Private key PKCS#11 URI",
				    "Private key PKCS#11 URI", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_NOT_VALID_BEFORE,
		g_param_spec_boxed("not-valid-before", "Not valid before", "Not valid before",
				   G_TYPE_DATE_TIME, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_NOT_VALID_AFTER,
		g_param_spec_boxed("not-valid-after", "Not valid after", "Not valid after",
				   G_TYPE_DATE_TIME, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_SUBJECT_NAME,
		g_param_spec_string("subject-name", "Subject name", "Subject name",
				    NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CERT_PROP_ISSUER_NAME,
		g_param_spec_string("issuer-name", "Issuer name", "Issuer name",
				    NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
}

static void g_tls_certificate_init(GTlsCertificate *self)
{
	self->priv = g_new0(DTKTlsCertificatePriv, 1);
}

GTlsCertificate *g_tls_certificate_new_from_pem(const gchar *data, gssize length, GError **error)
{
	dtk_tls_global_init_once();
	if (!data) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Certificate data is NULL");
		return NULL;
	}
	if (length < 0)
		length = (gssize)strlen(data);
	GTlsCertificate *cert = g_object_new(G_TYPE_TLS_CERTIFICATE, NULL);
	if (!dtk_tls_certificate_load_pem(cert, data, (gsize)length, NULL, error)) {
		g_object_unref(cert);
		return NULL;
	}
	return cert;
}

static GTlsCertificate *dtk_tls_certificate_new_from_pem_password(const gchar *data, gsize len,
								  const gchar *password,
								  GError **error)
{
	GTlsCertificate *cert = g_object_new(G_TYPE_TLS_CERTIFICATE, NULL);
	if (!dtk_tls_certificate_load_pem(cert, data, len, password, error)) {
		g_object_unref(cert);
		return NULL;
	}
	return cert;
}

static GTlsCertificate *dtk_tls_certificate_new_from_pkcs12_data(const guint8 *data, gsize length,
								  const gchar *password,
								  GError **error)
{
	dtk_tls_global_init_once();
	if (!data || length == 0) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Empty PKCS#12 data");
		return NULL;
	}
	gnutls_pkcs12_t p12 = NULL;
	int ret = gnutls_pkcs12_init(&p12);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Could not initialize PKCS#12");
		return NULL;
	}
	gnutls_datum_t datum = { .data = (unsigned char *)(guintptr)data,
				 .size = (unsigned)length };
	ret = gnutls_pkcs12_import(p12, &datum, GNUTLS_X509_FMT_DER, 0);
	if (ret < 0) {
		gnutls_pkcs12_deinit(p12);
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Could not parse PKCS#12 data");
		return NULL;
	}
	gnutls_x509_privkey_t key = NULL;
	gnutls_x509_crt_t *chain = NULL;
	unsigned chain_len = 0;
	gnutls_x509_crt_t *extra = NULL;
	unsigned extra_len = 0;
	ret = gnutls_pkcs12_simple_parse(p12, password, &key, &chain, &chain_len,
					 &extra, &extra_len, NULL, 0);
	gnutls_pkcs12_deinit(p12);
	if (ret < 0 || chain_len == 0) {
		if (key)
			gnutls_x509_privkey_deinit(key);
		if (chain) {
			for (unsigned i = 0; i < chain_len; i++)
				gnutls_x509_crt_deinit(chain[i]);
			gnutls_free(chain);
		}
		if (extra) {
			for (unsigned i = 0; i < extra_len; i++)
				gnutls_x509_crt_deinit(extra[i]);
			gnutls_free(extra);
		}
		if (ret == GNUTLS_E_DECRYPTION_FAILED || ret == GNUTLS_E_INVALID_PASSWORD)
			dtk_tls_set_error(error, G_TLS_ERROR,
					  G_TLS_ERROR_BAD_CERTIFICATE_PASSWORD,
					  "Could not decrypt PKCS#12 data");
		else
			dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
					  "Could not parse PKCS#12 data");
		return NULL;
	}
	for (unsigned i = 0; i < extra_len; i++)
		gnutls_x509_crt_deinit(extra[i]);
	if (extra)
		gnutls_free(extra);
	GTlsCertificate *cert = g_object_new(G_TYPE_TLS_CERTIFICATE, NULL);
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	priv->key = key;
	dtk_tls_certificate_set_crts(cert, chain, chain_len);
	return cert;
}

GTlsCertificate *g_tls_certificate_new_from_pkcs12(const guint8 *data, gsize length,
						   const gchar *password, GError **error)
{
	return dtk_tls_certificate_new_from_pkcs12_data(data, length, password, error);
}

GTlsCertificate *g_tls_certificate_new_from_file_with_password(const gchar *file,
							       const gchar *password,
							       GError **error)
{
	dtk_tls_global_init_once();
	if (!file) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "File is NULL");
		return NULL;
	}
	gchar *contents = NULL;
	gsize length = 0;
	if (!g_file_get_contents(file, &contents, &length, error))
		return NULL;
	GTlsCertificate *cert = NULL;
	if (strstr(contents, "-----BEGIN ") != NULL) {
		cert = dtk_tls_certificate_new_from_pem_password(contents, length, password, error);
	} else {
		const gchar *pwd = password;
		if (!pwd)
			pwd = NULL;
		cert = dtk_tls_certificate_new_from_pkcs12_data((const guint8 *)contents,
								length, pwd, error);
	}
	g_free(contents);
	return cert;
}

GTlsCertificate *g_tls_certificate_new_from_file(const gchar *file, GError **error)
{
	return g_tls_certificate_new_from_file_with_password(file, NULL, error);
}

GTlsCertificate *g_tls_certificate_new_from_files(const gchar *cert_file, const gchar *key_file,
						  GError **error)
{
	dtk_tls_global_init_once();
	if (!cert_file || !key_file) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Certificate or key file is NULL");
		return NULL;
	}
	gchar *cert_data = NULL, *key_data = NULL;
	gsize cert_len = 0, key_len = 0;
	if (!g_file_get_contents(cert_file, &cert_data, &cert_len, error))
		return NULL;
	if (!g_file_get_contents(key_file, &key_data, &key_len, error)) {
		g_free(cert_data);
		return NULL;
	}
	gnutls_x509_crt_t *crts = NULL;
	guint n = 0;
	if (!dtk_tls_parse_certs(cert_data, cert_len, FALSE, &crts, &n, error)) {
		g_free(cert_data);
		g_free(key_data);
		return NULL;
	}
	gnutls_x509_privkey_t key = NULL;
	if (!dtk_tls_parse_key(key_data, key_len, NULL, FALSE, FALSE, &key, error)) {
		for (guint i = 0; i < n; i++)
			gnutls_x509_crt_deinit(crts[i]);
		gnutls_free(crts);
		g_free(cert_data);
		g_free(key_data);
		return NULL;
	}
	g_free(cert_data);
	g_free(key_data);
	if (!dtk_tls_key_matches_cert(key, crts[0])) {
		gnutls_x509_privkey_deinit(key);
		for (guint i = 0; i < n; i++)
			gnutls_x509_crt_deinit(crts[i]);
		gnutls_free(crts);
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Private key does not match certificate");
		return NULL;
	}
	GTlsCertificate *cert = g_object_new(G_TYPE_TLS_CERTIFICATE, NULL);
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	priv->key = key;
	dtk_tls_certificate_set_crts(cert, crts, n);
	return cert;
}

GList *g_tls_certificate_list_new_from_file(const gchar *file, GError **error)
{
	dtk_tls_global_init_once();
	if (!file) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "File is NULL");
		return NULL;
	}
	gchar *contents = NULL;
	gsize length = 0;
	if (!g_file_get_contents(file, &contents, &length, error))
		return NULL;
	GPtrArray *blocks = dtk_tls_collect_pem_blocks(contents, length, TRUE);
	if (blocks->len == 0) {
		g_ptr_array_unref(blocks);
		g_free(contents);
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "No certificates found in file");
		return NULL;
	}
	GList *list = NULL;
	for (guint i = 0; i < blocks->len; i++) {
		GTlsCertificate *cert = g_tls_certificate_new_from_pem(
			blocks->pdata[i], -1, error);
		if (!cert) {
			g_list_free_full(list, g_object_unref);
			list = NULL;
			break;
		}
		list = g_list_append(list, cert);
	}
	g_ptr_array_unref(blocks);
	g_free(contents);
	return list;
}

GTlsCertificate *g_tls_certificate_get_issuer(GTlsCertificate *cert)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	return priv ? priv->issuer : NULL;
}

GTlsCertificate *g_tls_certificate_new_from_pkcs11_uris(const gchar *pkcs11_uri,
							const gchar *private_key_pkcs11_uri,
							GError **error)
{
	(void)pkcs11_uri;
	(void)private_key_pkcs11_uri;
	dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			  "PKCS#11 TLS certificates are not supported by the GnuTLS backend");
	return NULL;
}

gboolean g_tls_certificate_is_same(GTlsCertificate *cert_one, GTlsCertificate *cert_two)
{
	if (cert_one == cert_two)
		return TRUE;
	if (!cert_one || !cert_two)
		return FALSE;
	DTKTlsCertificatePriv *a = dtk_tls_cert_priv(cert_one);
	DTKTlsCertificatePriv *b = dtk_tls_cert_priv(cert_two);
	if (!a || !b || a->n_crts == 0 || b->n_crts == 0)
		return FALSE;
	return gnutls_x509_crt_equals(a->crts[0], b->crts[0]) != 0;
}

GDateTime *g_tls_certificate_get_not_valid_before(GTlsCertificate *cert)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0)
		return NULL;
	time_t t = gnutls_x509_crt_get_activation_time(priv->crts[0]);
	if (t == (time_t)-1)
		return NULL;
	return g_date_time_new_from_unix_utc((gint64)t);
}

GDateTime *g_tls_certificate_get_not_valid_after(GTlsCertificate *cert)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0)
		return NULL;
	time_t t = gnutls_x509_crt_get_expiration_time(priv->crts[0]);
	if (t == (time_t)-1)
		return NULL;
	return g_date_time_new_from_unix_utc((gint64)t);
}

gchar *g_tls_certificate_get_subject_name(GTlsCertificate *cert)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0)
		return NULL;
	gnutls_datum_t dn = { 0 };
	if (gnutls_x509_crt_get_dn2(priv->crts[0], &dn) < 0)
		return NULL;
	gchar *res = g_strndup((const gchar *)dn.data, dn.size);
	gnutls_free(dn.data);
	return res;
}

gchar *g_tls_certificate_get_issuer_name(GTlsCertificate *cert)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0)
		return NULL;
	gnutls_datum_t dn = { 0 };
	if (gnutls_x509_crt_get_issuer_dn2(priv->crts[0], &dn) < 0)
		return NULL;
	gchar *res = g_strndup((const gchar *)dn.data, dn.size);
	gnutls_free(dn.data);
	return res;
}

static GPtrArray *dtk_tls_cert_get_sans(GTlsCertificate *cert, gboolean dns)
{
	GPtrArray *res = g_ptr_array_new_with_free_func(g_free);
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0)
		return res;
	for (unsigned i = 0;; i++) {
		unsigned int type = 0, critical = 0;
		size_t size = 0;
		int ret = gnutls_x509_crt_get_subject_alt_name2(priv->crts[0], i,
								NULL, &size, &type,
								&critical);
		if (ret == GNUTLS_E_REQUESTED_DATA_NOT_AVAILABLE)
			break;
		if (ret < 0 && ret != GNUTLS_E_SHORT_MEMORY_BUFFER)
			break;
		if (ret != GNUTLS_E_SHORT_MEMORY_BUFFER && size == 0)
			continue;
		if (size > 4096)
			continue;
		unsigned char *buf = g_malloc(size + 1);
		ret = gnutls_x509_crt_get_subject_alt_name2(priv->crts[0], i, buf, &size,
							    &type, &critical);
		if (ret < 0) {
			g_free(buf);
			break;
		}
		buf[size] = '\0';
		if (dns && type == GNUTLS_SAN_DNSNAME) {
			g_ptr_array_add(res, g_strndup((const gchar *)buf, size));
		} else if (!dns && type == GNUTLS_SAN_IPADDRESS) {
			char text[INET6_ADDRSTRLEN];
			if (size == 4 && inet_ntop(AF_INET, buf, text, sizeof(text)))
				g_ptr_array_add(res, g_strdup(text));
			else if (size == 16 && inet_ntop(AF_INET6, buf, text, sizeof(text)))
				g_ptr_array_add(res, g_strdup(text));
		}
		g_free(buf);
	}
	return res;
}

GPtrArray *g_tls_certificate_get_dns_names(GTlsCertificate *cert)
{
	return dtk_tls_cert_get_sans(cert, TRUE);
}

GPtrArray *g_tls_certificate_get_ip_addresses(GTlsCertificate *cert)
{
	return dtk_tls_cert_get_sans(cert, FALSE);
}

/* ------------------------------------------------------------------ */
/* Verification helpers                                               */
/* ------------------------------------------------------------------ */

static gchar *dtk_tls_connectable_hostname(GSocketConnectable *identity, gboolean *is_ip)
{
	if (is_ip)
		*is_ip = FALSE;
	if (!identity)
		return NULL;
	if (G_IS_NETWORK_ADDRESS(identity)) {
		const gchar *host = g_network_address_get_hostname(G_NETWORK_ADDRESS(identity));
		if (is_ip && host) {
			guint8 tmp[16];
			*is_ip = inet_pton(AF_INET, host, tmp) == 1 ||
				 inet_pton(AF_INET6, host, tmp) == 1;
		}
		return g_strdup(host);
	}
	if (G_IS_NETWORK_SERVICE(identity)) {
		const gchar *host = g_network_service_get_domain(G_NETWORK_SERVICE(identity));
		return g_strdup(host);
	}
	if (G_IS_INET_SOCKET_ADDRESS(identity)) {
		GInetAddress *addr = g_inet_socket_address_get_address(
			G_INET_SOCKET_ADDRESS(identity));
		if (is_ip)
			*is_ip = TRUE;
		return addr ? g_inet_address_to_string(addr) : NULL;
	}
	if (G_IS_INET_ADDRESS(identity)) {
		if (is_ip)
			*is_ip = TRUE;
		return g_inet_address_to_string(G_INET_ADDRESS(identity));
	}
	return NULL;
}

static gboolean dtk_tls_cert_matches_hostname(gnutls_x509_crt_t crt, const gchar *host,
					      gboolean is_ip)
{
	if (!crt || !host)
		return TRUE;
	if (is_ip) {
		guint8 addr[16];
		if (inet_pton(AF_INET, host, addr) == 1)
			return gnutls_x509_crt_check_ip(crt, addr, 4, 0) != 0;
		if (inet_pton(AF_INET6, host, addr) == 1)
			return gnutls_x509_crt_check_ip(crt, addr, 16, 0) != 0;
	}
	return gnutls_x509_crt_check_hostname(crt, host) != 0;
}

static GTlsCertificateFlags dtk_tls_map_verify_status(unsigned int status)
{
	GTlsCertificateFlags flags = G_TLS_CERTIFICATE_NO_FLAGS;
	if (status == 0)
		return flags;
	if (status & GNUTLS_CERT_REVOKED)
		flags |= G_TLS_CERTIFICATE_REVOKED;
	if (status & GNUTLS_CERT_EXPIRED)
		flags |= G_TLS_CERTIFICATE_EXPIRED;
	if (status & GNUTLS_CERT_NOT_ACTIVATED)
		flags |= G_TLS_CERTIFICATE_NOT_ACTIVATED;
	if (status & GNUTLS_CERT_INSECURE_ALGORITHM)
		flags |= G_TLS_CERTIFICATE_INSECURE;
	if (status & GNUTLS_CERT_UNEXPECTED_OWNER)
		flags |= G_TLS_CERTIFICATE_BAD_IDENTITY;
	if (status & (GNUTLS_CERT_SIGNER_NOT_FOUND | GNUTLS_CERT_SIGNER_NOT_CA |
		      GNUTLS_CERT_SIGNATURE_FAILURE | GNUTLS_CERT_SIGNER_CONSTRAINTS_FAILURE))
		flags |= G_TLS_CERTIFICATE_UNKNOWN_CA;
	if (flags == G_TLS_CERTIFICATE_NO_FLAGS)
		flags |= G_TLS_CERTIFICATE_GENERIC_ERROR;
	return flags;
}

/* ------------------------------------------------------------------ */
/* GTlsDatabase / GTlsFileDatabase                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	gboolean system_trust;
	gchar *anchors_pem;
	gsize anchors_len;
} DTKTlsDatabasePriv;

G_DEFINE_TYPE(GTlsDatabase, g_tls_database, G_TYPE_OBJECT)

static DTKTlsDatabasePriv *dtk_tls_db_priv(GTlsDatabase *db)
{
	return db ? db->priv : NULL;
}

static void g_tls_database_finalize(GObject *object)
{
	GTlsDatabase *self = (GTlsDatabase *)object;
	DTKTlsDatabasePriv *priv = dtk_tls_db_priv(self);
	if (priv) {
		g_free(priv->anchors_pem);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_tls_database_parent_class)->finalize(object);
}

static GTlsCertificateFlags dtk_tls_database_verify_chain_impl(GTlsDatabase *self,
								GTlsCertificate *chain,
								const gchar *purpose,
								GSocketConnectable *identity,
								GTlsInteraction *interaction,
								GTlsDatabaseVerifyFlags flags,
								GCancellable *cancellable,
								GError **error);
static void dtk_tls_database_verify_chain_async_impl(GTlsDatabase *self, GTlsCertificate *chain,
						      const gchar *purpose,
						      GSocketConnectable *identity,
						      GTlsInteraction *interaction,
						      GTlsDatabaseVerifyFlags flags,
						      GCancellable *cancellable,
						      GAsyncReadyCallback callback,
						      gpointer user_data);
static GTlsCertificateFlags dtk_tls_database_verify_chain_finish_impl(GTlsDatabase *self,
								       GAsyncResult *result,
								       GError **error);

static void g_tls_database_class_init(GTlsDatabaseClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_tls_database_finalize;
	klass->verify_chain = dtk_tls_database_verify_chain_impl;
	klass->verify_chain_async = dtk_tls_database_verify_chain_async_impl;
	klass->verify_chain_finish = dtk_tls_database_verify_chain_finish_impl;
}

static void g_tls_database_init(GTlsDatabase *self)
{
	self->priv = g_new0(DTKTlsDatabasePriv, 1);
}

typedef struct {
	GTlsDatabase parent_instance;
} DTKTlsFileDatabase;
typedef struct {
	GTlsDatabaseClass parent_class;
} DTKTlsFileDatabaseClass;

GType dtk_tls_file_database_get_type(void);
static void dtk_tls_file_database_iface_init(GTlsFileDatabaseInterface *iface)
{
	(void)iface;
}
G_DEFINE_TYPE_WITH_CODE(DTKTlsFileDatabase, dtk_tls_file_database, G_TYPE_TLS_DATABASE,
			G_IMPLEMENT_INTERFACE(G_TYPE_TLS_FILE_DATABASE,
					      dtk_tls_file_database_iface_init))
static void dtk_tls_file_database_class_init(DTKTlsFileDatabaseClass *klass) { (void)klass; }
static void dtk_tls_file_database_init(DTKTlsFileDatabase *self) { (void)self; }

static void g_tls_file_database_default_init(GTlsFileDatabaseInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GTlsFileDatabase, g_tls_file_database, G_TYPE_TLS_DATABASE)

GTlsDatabase *g_tls_file_database_new(const gchar *anchors, GError **error)
{
	dtk_tls_global_init_once();
	if (!anchors || !*anchors) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Anchors file is empty");
		return NULL;
	}
	gchar *contents = NULL;
	gsize length = 0;
	if (!g_file_get_contents(anchors, &contents, &length, error))
		return NULL;
	gnutls_x509_crt_t *certs = NULL;
	guint n = 0;
	if (!dtk_tls_parse_certs(contents, length, FALSE, &certs, &n, error)) {
		g_free(contents);
		return NULL;
	}
	for (guint i = 0; i < n; i++)
		gnutls_x509_crt_deinit(certs[i]);
	gnutls_free(certs);
	GTlsDatabase *db = g_object_new(dtk_tls_file_database_get_type(), NULL);
	DTKTlsDatabasePriv *priv = dtk_tls_db_priv(db);
	priv->anchors_pem = contents;
	priv->anchors_len = length;
	return db;
}

static gboolean dtk_tls_db_add_to_trust_list(GTlsDatabase *db, gboolean use_system,
					     gnutls_x509_trust_list_t *out, GError **error)
{
	gnutls_x509_trust_list_t tl = NULL;
	int ret = gnutls_x509_trust_list_init(&tl, 0);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Could not create trust list");
		return FALSE;
	}
	DTKTlsDatabasePriv *priv = dtk_tls_db_priv(db);
	if (use_system || (priv && priv->system_trust)) {
		ret = gnutls_x509_trust_list_add_system_trust(tl, 0, 0);
		if (ret < 0)
			(void)ret;
	}
	if (priv && priv->anchors_pem && priv->anchors_len > 0) {
		gnutls_datum_t datum = {
			.data = (unsigned char *)priv->anchors_pem,
			.size = (unsigned)priv->anchors_len
		};
		ret = gnutls_x509_trust_list_add_trust_mem(tl, &datum, NULL,
							   GNUTLS_X509_FMT_PEM, 0, 0);
		if (ret < 0) {
			gnutls_x509_trust_list_deinit(tl, 1);
			dtk_tls_set_gnutls_error(error, ret,
						 "Could not load trust anchors");
			return FALSE;
		}
	}
	*out = tl;
	return TRUE;
}

static GTlsCertificateFlags dtk_tls_database_verify_crts(gnutls_x509_crt_t *crts, guint n_crts,
							  GTlsDatabase *db,
							  const gchar *hostname,
							  gboolean is_ip,
							  GError **error)
{
	if (!crts || n_crts == 0)
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	gnutls_x509_trust_list_t tl = NULL;
	if (!dtk_tls_db_add_to_trust_list(db, FALSE, &tl, error))
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	gnutls_typed_vdata_st vdata;
	unsigned elements = 0;
	guint8 addr[16];
	if (hostname && *hostname) {
		vdata.type = is_ip ? GNUTLS_DT_IP_ADDRESS : GNUTLS_DT_DNS_HOSTNAME;
		if (is_ip) {
			if (inet_pton(AF_INET, hostname, addr) == 1) {
				vdata.data = addr;
				vdata.size = 4;
				elements = 1;
			} else if (inet_pton(AF_INET6, hostname, addr) == 1) {
				vdata.data = addr;
				vdata.size = 16;
				elements = 1;
			}
		}
		if (!elements) {
			vdata.type = GNUTLS_DT_DNS_HOSTNAME;
			vdata.data = (unsigned char *)(guintptr)hostname;
			vdata.size = (unsigned)strlen(hostname) + 1;
			elements = 1;
		}
	}
	unsigned int status = 0;
	int ret = gnutls_x509_trust_list_verify_crt2(tl, crts, n_crts,
						     elements ? &vdata : NULL, elements,
						     0, &status, NULL);
	gnutls_x509_trust_list_deinit(tl, 1);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Certificate verification failed");
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	}
	GTlsCertificateFlags flags = dtk_tls_map_verify_status(status);
	if (hostname && *hostname &&
	    !dtk_tls_cert_matches_hostname(crts[0], hostname, is_ip))
		flags |= G_TLS_CERTIFICATE_BAD_IDENTITY;
	return flags;
}

static GTlsCertificateFlags dtk_tls_database_verify_chain_impl(GTlsDatabase *self,
								GTlsCertificate *chain,
								const gchar *purpose,
								GSocketConnectable *identity,
								GTlsInteraction *interaction,
								GTlsDatabaseVerifyFlags flags,
								GCancellable *cancellable,
								GError **error)
{
	(void)purpose;
	(void)interaction;
	(void)flags;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	DTKTlsCertificatePriv *cpriv = dtk_tls_cert_priv(chain);
	if (!self || !cpriv || cpriv->n_crts == 0) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Invalid certificate chain");
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	}
	GPtrArray *all = g_ptr_array_new();
	for (guint i = 0; i < cpriv->n_crts; i++)
		g_ptr_array_add(all, cpriv->crts[i]);
	GTlsCertificate *cur = g_tls_certificate_get_issuer(chain);
	guint guard = 0;
	while (cur && guard++ < 16) {
		DTKTlsCertificatePriv *ip = dtk_tls_cert_priv(cur);
		if (!ip)
			break;
		for (guint i = 0; i < ip->n_crts; i++)
			g_ptr_array_add(all, ip->crts[i]);
		cur = g_tls_certificate_get_issuer(cur);
	}
	gchar *hostname = dtk_tls_connectable_hostname(identity, NULL);
	gboolean is_ip = FALSE;
	if (hostname) {
		guint8 tmp[16];
		is_ip = inet_pton(AF_INET, hostname, tmp) == 1 ||
			inet_pton(AF_INET6, hostname, tmp) == 1;
	}
	GTlsCertificateFlags res = dtk_tls_database_verify_crts(
		(gnutls_x509_crt_t *)all->pdata, all->len, self, hostname, is_ip, error);
	g_free(hostname);
	g_ptr_array_unref(all);
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	return res;
}

GTlsCertificateFlags g_tls_database_verify_chain(GTlsDatabase *self, GTlsCertificate *chain,
						 const gchar *purpose, GSocketConnectable *identity,
						 GTlsInteraction *interaction,
						 GTlsDatabaseVerifyFlags flags,
						 GCancellable *cancellable, GError **error)
{
	if (!self || !G_IS_TLS_DATABASE(self) || !chain || !G_IS_TLS_CERTIFICATE(chain)) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid TLS database or chain");
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	}
	GTlsDatabaseClass *klass = G_TLS_DATABASE_GET_CLASS(self);
	if (klass && klass->verify_chain)
		return klass->verify_chain(self, chain, purpose, identity, interaction, flags,
					   cancellable, error);
	return G_TLS_CERTIFICATE_GENERIC_ERROR;
}

typedef struct {
	GTlsDatabase *self;
	GTlsCertificate *chain;
	gchar *purpose;
	GSocketConnectable *identity;
	GTlsInteraction *interaction;
	GTlsDatabaseVerifyFlags flags;
} DTKVerifyTaskData;

static void dtk_verify_task_data_free(gpointer p)
{
	DTKVerifyTaskData *d = p;
	g_clear_object(&d->self);
	g_clear_object(&d->chain);
	g_free(d->purpose);
	g_clear_object(&d->identity);
	g_clear_object(&d->interaction);
	g_free(d);
}

static void dtk_verify_worker(GTask *task, gpointer source, gpointer data,
			      GCancellable *cancellable)
{
	(void)source;
	DTKVerifyTaskData *d = data;
	GError *error = NULL;
	GTlsCertificateFlags res = g_tls_database_verify_chain(
		d->self, d->chain, d->purpose, d->identity, d->interaction,
		d->flags, cancellable, &error);
	if (error)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, (gssize)res);
}

static void dtk_tls_database_verify_chain_async_impl(GTlsDatabase *self, GTlsCertificate *chain,
						      const gchar *purpose,
						      GSocketConnectable *identity,
						      GTlsInteraction *interaction,
						      GTlsDatabaseVerifyFlags flags,
						      GCancellable *cancellable,
						      GAsyncReadyCallback callback,
						      gpointer user_data)
{
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_tls_database_verify_chain_async);
	DTKVerifyTaskData *d = g_new0(DTKVerifyTaskData, 1);
	d->self = g_object_ref(self);
	d->chain = g_object_ref(chain);
	d->purpose = g_strdup(purpose);
	if (identity)
		d->identity = g_object_ref(identity);
	if (interaction)
		d->interaction = g_object_ref(interaction);
	d->flags = flags;
	g_task_set_task_data(task, d, dtk_verify_task_data_free);
	g_task_run_in_thread(task, dtk_verify_worker);
	g_object_unref(task);
}

void g_tls_database_verify_chain_async(GTlsDatabase *self, GTlsCertificate *chain,
				       const gchar *purpose, GSocketConnectable *identity,
				       GTlsInteraction *interaction,
				       GTlsDatabaseVerifyFlags flags,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	if (!self || !G_IS_TLS_DATABASE(self)) {
		g_task_report_new_error(NULL, callback, user_data,
					g_tls_database_verify_chain_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"Invalid database");
		return;
	}
	dtk_tls_database_verify_chain_async_impl(self, chain, purpose, identity, interaction,
						 flags, cancellable, callback, user_data);
}

static GTlsCertificateFlags dtk_tls_database_verify_chain_finish_impl(GTlsDatabase *self,
								       GAsyncResult *result,
								       GError **error)
{
	if (!g_task_is_valid(result, self)) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid async result");
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	}
	gssize res = g_task_propagate_int((GTask *)result, error);
	if (res < 0)
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	return (GTlsCertificateFlags)res;
}

GTlsCertificateFlags g_tls_database_verify_chain_finish(GTlsDatabase *self, GAsyncResult *result,
							GError **error)
{
	if (!self || !result) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid arguments");
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	}
	GTlsDatabaseClass *klass = G_TLS_DATABASE_GET_CLASS(self);
	if (klass && klass->verify_chain_finish)
		return klass->verify_chain_finish(self, result, error);
	return G_TLS_CERTIFICATE_GENERIC_ERROR;
}

gchar *g_tls_database_create_certificate_handle(GTlsDatabase *self, GTlsCertificate *certificate)
{
	(void)self;
	(void)certificate;
	return NULL;
}

GTlsCertificate *g_tls_database_lookup_certificate_for_handle(GTlsDatabase *self,
							      const gchar *handle,
							      GTlsInteraction *interaction,
							      GTlsDatabaseLookupFlags flags,
							      GCancellable *cancellable,
							      GError **error)
{
	(void)self; (void)handle; (void)interaction; (void)flags; (void)cancellable;
	dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			  "Certificate lookup is not supported by the GnuTLS database");
	return NULL;
}

/* ------------------------------------------------------------------ */
/* GTlsPassword / GTlsInteraction                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GTlsPasswordFlags flags;
	gchar *description;
	gchar *warning;
	guchar *value;
	gsize length;
	GDestroyNotify destroy;
} DTKTlsPasswordPriv;

G_DEFINE_TYPE(GTlsPassword, g_tls_password, G_TYPE_OBJECT)

static DTKTlsPasswordPriv *dtk_tls_password_priv(GTlsPassword *p)
{
	return p ? p->priv : NULL;
}

static void g_tls_password_finalize(GObject *object)
{
	GTlsPassword *self = (GTlsPassword *)object;
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(self);
	if (priv) {
		if (priv->value && priv->destroy)
			priv->destroy(priv->value);
		g_free(priv->description);
		g_free(priv->warning);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_tls_password_parent_class)->finalize(object);
}

static void g_tls_password_set_property(GObject *object, guint id, const GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	GTlsPassword *self = (GTlsPassword *)object;
	switch (id) {
	case 1: g_tls_password_set_flags(self, g_value_get_flags(value)); break;
	case 2: g_tls_password_set_description(self, g_value_get_string(value)); break;
	case 3: g_tls_password_set_warning(self, g_value_get_string(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_tls_password_get_property(GObject *object, guint id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	GTlsPassword *self = (GTlsPassword *)object;
	switch (id) {
	case 1: g_value_set_flags(value, g_tls_password_get_flags(self)); break;
	case 2: g_value_set_string(value, g_tls_password_get_description(self)); break;
	case 3: g_value_set_string(value, g_tls_password_get_warning(self)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static const guchar *dtk_tls_password_default_get_value(GTlsPassword *password, gsize *length)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	if (length)
		*length = priv ? priv->length : 0;
	return priv ? priv->value : NULL;
}

static void dtk_tls_password_default_set_value(GTlsPassword *password, guchar *value,
					       gssize length, GDestroyNotify destroy)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	if (!priv)
		return;
	if (priv->value && priv->destroy)
		priv->destroy(priv->value);
	if (value && length < 0)
		length = (gssize)strlen((const gchar *)value);
	if (value && !destroy) {
		gsize len = length < 0 ? 0 : (gsize)length;
		priv->value = g_memdup2(value, len);
		priv->length = len;
		priv->destroy = priv->value ? g_free : NULL;
	} else {
		priv->value = value;
		priv->length = length < 0 ? 0 : (gsize)length;
		priv->destroy = destroy;
	}
}

static const gchar *dtk_tls_password_default_warning(GTlsPassword *password)
{
	(void)password;
	return "The password is required";
}

static void g_tls_password_class_init(GTlsPasswordClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_tls_password_finalize;
	oc->set_property = g_tls_password_set_property;
	oc->get_property = g_tls_password_get_property;
	klass->get_value = dtk_tls_password_default_get_value;
	klass->set_value = dtk_tls_password_default_set_value;
	klass->get_default_warning = dtk_tls_password_default_warning;
	g_object_class_install_property(oc, 1,
		g_param_spec_flags("flags", "Flags", "Flags", G_TYPE_TLS_PASSWORD_FLAGS,
				   G_TLS_PASSWORD_NONE,
				   G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2,
		g_param_spec_string("description", "Description", "Description", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 3,
		g_param_spec_string("warning", "Warning", "Warning", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void g_tls_password_init(GTlsPassword *self)
{
	self->priv = g_new0(DTKTlsPasswordPriv, 1);
}

GTlsPassword *g_tls_password_new(GTlsPasswordFlags flags, const gchar *description)
{
	GTlsPassword *p = g_object_new(G_TYPE_TLS_PASSWORD, NULL);
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(p);
	priv->flags = flags;
	priv->description = g_strdup(description);
	return p;
}

const guchar *g_tls_password_get_value(GTlsPassword *password, gsize *length)
{
	if (!password || !password->priv) {
		if (length)
			*length = 0;
		return NULL;
	}
	GTlsPasswordClass *klass = G_TLS_PASSWORD_GET_CLASS(password);
	if (klass && klass->get_value)
		return klass->get_value(password, length);
	return dtk_tls_password_default_get_value(password, length);
}

void g_tls_password_set_value_full(GTlsPassword *password, guchar *value, gssize length,
				   GDestroyNotify destroy)
{
	if (!password || !password->priv)
		return;
	GTlsPasswordClass *klass = G_TLS_PASSWORD_GET_CLASS(password);
	if (klass && klass->set_value)
		klass->set_value(password, value, length, destroy);
	else
		dtk_tls_password_default_set_value(password, value, length, destroy);
}

void g_tls_password_set_value(GTlsPassword *password, const guchar *value, gssize length)
{
	g_tls_password_set_value_full(password, (guchar *)(guintptr)value, length, NULL);
}

GTlsPasswordFlags g_tls_password_get_flags(GTlsPassword *password)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	return priv ? priv->flags : G_TLS_PASSWORD_NONE;
}

void g_tls_password_set_flags(GTlsPassword *password, GTlsPasswordFlags flags)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	if (priv)
		priv->flags = flags;
}

const gchar *g_tls_password_get_description(GTlsPassword *password)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	return priv ? priv->description : NULL;
}

void g_tls_password_set_description(GTlsPassword *password, const gchar *description)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	if (!priv)
		return;
	g_free(priv->description);
	priv->description = g_strdup(description);
}

const gchar *g_tls_password_get_warning(GTlsPassword *password)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	if (!priv)
		return NULL;
	GTlsPasswordClass *klass = G_TLS_PASSWORD_GET_CLASS(password);
	if (priv->warning)
		return priv->warning;
	if (klass && klass->get_default_warning)
		return klass->get_default_warning(password);
	return NULL;
}

void g_tls_password_set_warning(GTlsPassword *password, const gchar *warning)
{
	DTKTlsPasswordPriv *priv = dtk_tls_password_priv(password);
	if (!priv)
		return;
	g_free(priv->warning);
	priv->warning = g_strdup(warning);
}

typedef struct {
	gpointer unused;
} DTKTlsInteractionPriv;

static void g_tls_interaction_finalize(GObject *object);
G_DEFINE_TYPE(GTlsInteraction, g_tls_interaction, G_TYPE_OBJECT)
static void g_tls_interaction_class_init(GTlsInteractionClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_tls_interaction_finalize;
}
static void g_tls_interaction_init(GTlsInteraction *self)
{
	self->priv = g_new0(DTKTlsInteractionPriv, 1);
}
static void g_tls_interaction_finalize(GObject *object)
{
	GTlsInteraction *self = (GTlsInteraction *)object;
	g_free(self->priv);
	self->priv = NULL;
	G_OBJECT_CLASS(g_tls_interaction_parent_class)->finalize(object);
}

static GTlsInteractionResult dtk_tls_interaction_ask_default(GTlsInteraction *interaction,
							      GTlsPassword *password,
							      GCancellable *cancellable,
							      GError **error)
{
	(void)interaction;
	(void)password;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return G_TLS_INTERACTION_FAILED;
	return G_TLS_INTERACTION_UNHANDLED;
}

GTlsInteractionResult g_tls_interaction_invoke_ask_password(GTlsInteraction *interaction,
							    GTlsPassword *password,
							    GCancellable *cancellable,
							    GError **error)
{
	return g_tls_interaction_ask_password(interaction, password, cancellable, error);
}

GTlsInteractionResult g_tls_interaction_ask_password(GTlsInteraction *interaction,
						     GTlsPassword *password,
						     GCancellable *cancellable, GError **error)
{
	if (!interaction)
		return G_TLS_INTERACTION_UNHANDLED;
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->ask_password)
		return klass->ask_password(interaction, password, cancellable, error);
	return dtk_tls_interaction_ask_default(interaction, password, cancellable, error);
}

typedef struct {
	GTlsInteraction *interaction;
	GTlsPassword *password;
} DTKAskTaskData;

static void dtk_ask_task_data_free(gpointer p)
{
	DTKAskTaskData *d = p;
	g_clear_object(&d->interaction);
	g_clear_object(&d->password);
	g_free(d);
}

static void dtk_ask_worker(GTask *task, gpointer source, gpointer data, GCancellable *cancellable)
{
	(void)source;
	DTKAskTaskData *d = data;
	GError *error = NULL;
	GTlsInteractionResult res = g_tls_interaction_ask_password(
		d->interaction, d->password, cancellable, &error);
	if (error)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, (gssize)res);
}

void g_tls_interaction_ask_password_async(GTlsInteraction *interaction, GTlsPassword *password,
					  GCancellable *cancellable, GAsyncReadyCallback callback,
					  gpointer user_data)
{
	if (!interaction) {
		g_task_report_new_error(NULL, callback, user_data,
					g_tls_interaction_ask_password_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"interaction is NULL");
		return;
	}
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->ask_password_async) {
		klass->ask_password_async(interaction, password, cancellable, callback, user_data);
		return;
	}
	GTask *task = g_task_new(interaction, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_tls_interaction_ask_password_async);
	DTKAskTaskData *d = g_new0(DTKAskTaskData, 1);
	d->interaction = g_object_ref(interaction);
	if (password)
		d->password = g_object_ref(password);
	g_task_set_task_data(task, d, dtk_ask_task_data_free);
	g_task_run_in_thread(task, dtk_ask_worker);
	g_object_unref(task);
}

GTlsInteractionResult g_tls_interaction_ask_password_finish(GTlsInteraction *interaction,
							    GAsyncResult *result, GError **error)
{
	if (!interaction || !result) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid arguments");
		return G_TLS_INTERACTION_FAILED;
	}
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->ask_password_finish)
		return klass->ask_password_finish(interaction, result, error);
	gssize ret = g_task_propagate_int((GTask *)result, error);
	if (ret < 0)
		return G_TLS_INTERACTION_FAILED;
	return (GTlsInteractionResult)ret;
}

GTlsInteractionResult g_tls_interaction_invoke_request_certificate(
	GTlsInteraction *interaction, GTlsConnection *connection,
	GTlsCertificateRequestFlags flags, GCancellable *cancellable, GError **error)
{
	return g_tls_interaction_request_certificate(interaction, connection, flags, cancellable,
						     error);
}

GTlsInteractionResult g_tls_interaction_request_certificate(GTlsInteraction *interaction,
							    GTlsConnection *connection,
							    GTlsCertificateRequestFlags flags,
							    GCancellable *cancellable,
							    GError **error)
{
	(void)connection;
	(void)flags;
	if (!interaction)
		return G_TLS_INTERACTION_UNHANDLED;
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->request_certificate)
		return klass->request_certificate(interaction, connection, flags, cancellable, error);
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return G_TLS_INTERACTION_FAILED;
	return G_TLS_INTERACTION_UNHANDLED;
}

void g_tls_interaction_request_certificate_async(GTlsInteraction *interaction,
						 GTlsConnection *connection,
						 GTlsCertificateRequestFlags flags,
						 GCancellable *cancellable,
						 GAsyncReadyCallback callback, gpointer user_data)
{
	if (!interaction) {
		g_task_report_new_error(NULL, callback, user_data,
					g_tls_interaction_request_certificate_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"interaction is NULL");
		return;
	}
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->request_certificate_async) {
		klass->request_certificate_async(interaction, connection, flags, cancellable,
						 callback, user_data);
		return;
	}
	GTask *task = g_task_new(interaction, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_tls_interaction_request_certificate_async);
	GTlsInteractionResult r = g_tls_interaction_request_certificate(interaction, connection,
									flags, cancellable,
									NULL);
	g_task_return_int(task, r);
	g_object_unref(task);
}

GTlsInteractionResult g_tls_interaction_request_certificate_finish(
	GTlsInteraction *interaction, GAsyncResult *result, GError **error)
{
	if (!interaction || !result) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid arguments");
		return G_TLS_INTERACTION_FAILED;
	}
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->request_certificate_finish)
		return klass->request_certificate_finish(interaction, result, error);
	gssize ret = g_task_propagate_int((GTask *)result, error);
	if (ret < 0)
		return G_TLS_INTERACTION_FAILED;
	return (GTlsInteractionResult)ret;
}

/* ------------------------------------------------------------------ */
/* GTlsConnection                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GIOStream *base_stream;
	GInputStream *base_in;
	GOutputStream *base_out;
	GTlsDatabase *database;
	GTlsCertificate *certificate;
	GTlsInteraction *interaction;
	GTlsCertificate *peer_certificate;
	GTlsCertificateFlags peer_errors;
	gboolean require_close_notify;
	GTlsRehandshakeMode rehandshake_mode;
	gchar **advertised_protocols;
	gchar *negotiated_protocol;
	GTlsProtocolVersion protocol_version;
	gchar *ciphersuite_name;
	gboolean use_system_certdb;
	gboolean is_server;
	gboolean handshake_done;
	gboolean handshake_failed;
	gboolean closed;
	gboolean input_closed;
	gboolean output_closed;
	gboolean close_notify_sent;
	gnutls_session_t session;
	gnutls_certificate_credentials_t cred;
	guint8 *session_data;
	gsize session_data_len;
	GInputStream *input_stream;
	GOutputStream *output_stream;
	/* client */
	GSocketConnectable *server_identity;
	GTlsCertificateFlags validation_flags;
	gboolean use_ssl3;
	/* server */
	GTlsAuthenticationMode auth_mode;
} DTKTlsConnectionPriv;

typedef struct {
	DTKTlsConnectionPriv *priv;
	GCancellable *cancellable;
	gnutls_session_t session;
	GError *error;
} DTKTlsTransport;

static DTKTlsConnectionPriv *dtk_tls_conn_priv(GTlsConnection *conn)
{
	return conn ? conn->priv : NULL;
}

static ssize_t dtk_tls_pull(gnutls_transport_ptr_t ptr, void *buf, size_t size)
{
	DTKTlsTransport *t = ptr;
	GError *err = NULL;
	gssize n = g_input_stream_read(t->priv->base_in, buf, size, t->cancellable, &err);
	if (n < 0) {
		if (t->error)
			g_error_free(t->error);
		t->error = err;
		gnutls_transport_set_errno(t->session, EIO);
		return -1;
	}
	return n;
}

static ssize_t dtk_tls_push(gnutls_transport_ptr_t ptr, const void *buf, size_t size)
{
	DTKTlsTransport *t = ptr;
	gsize total = 0;
	while (total < size) {
		GError *err = NULL;
		gssize n = g_output_stream_write(t->priv->base_out,
						 (const guint8 *)buf + total,
						 size - total, t->cancellable, &err);
		if (n < 0) {
			if (t->error)
				g_error_free(t->error);
			t->error = err;
			gnutls_transport_set_errno(t->session, EIO);
			return -1;
		}
		if (n == 0) {
			if (t->error)
				g_error_free(t->error);
			t->error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CLOSED,
						       "Base stream closed during TLS write");
			gnutls_transport_set_errno(t->session, EIO);
			return -1;
		}
		total += (gsize)n;
	}
	return (ssize_t)total;
}

static void dtk_tls_transport_init(DTKTlsTransport *t, DTKTlsConnectionPriv *priv,
				   GCancellable *cancellable)
{
	t->priv = priv;
	t->cancellable = cancellable;
	t->session = priv->session;
	t->error = NULL;
	gnutls_transport_set_ptr(priv->session, t);
}

static void dtk_tls_transport_clear(GError **error, GError *transport_error)
{
	if (transport_error) {
		if (error && !*error)
			*error = transport_error;
		else
			g_error_free(transport_error);
	}
}

static void dtk_tls_connection_free_session(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv)
		return;
	if (priv->session) {
		gnutls_deinit(priv->session);
		priv->session = NULL;
	}
	if (priv->cred) {
		gnutls_certificate_free_credentials(priv->cred);
		priv->cred = NULL;
	}
}

static gboolean dtk_tls_connection_ensure_session(GTlsConnection *conn, GError **error)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv)
		return FALSE;
	if (priv->session)
		return TRUE;
	if (!priv->base_stream) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "TLS connection has no base stream");
		return FALSE;
	}
	dtk_tls_global_init_once();
	priv->base_in = g_object_ref(g_io_stream_get_input_stream(priv->base_stream));
	priv->base_out = g_object_ref(g_io_stream_get_output_stream(priv->base_stream));
	if (!priv->base_in || !priv->base_out) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "TLS base stream lacks input or output stream");
		return FALSE;
	}
	unsigned flags = priv->is_server ? GNUTLS_SERVER : GNUTLS_CLIENT;
	int ret = gnutls_init(&priv->session, flags);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Could not initialize TLS session");
		return FALSE;
	}
	if (priv->session_data && priv->session_data_len > 0)
		gnutls_session_set_data(priv->session, priv->session_data, priv->session_data_len);
	ret = gnutls_priority_set_direct(priv->session, "NORMAL", NULL);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Could not set TLS priorities");
		dtk_tls_connection_free_session(conn);
		return FALSE;
	}
	ret = gnutls_certificate_allocate_credentials(&priv->cred);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Could not allocate TLS credentials");
		dtk_tls_connection_free_session(conn);
		return FALSE;
	}
	if (priv->certificate) {
		DTKTlsCertificatePriv *cp = dtk_tls_cert_priv(priv->certificate);
		if (cp && cp->n_crts > 0 && cp->key) {
			ret = gnutls_certificate_set_x509_key(priv->cred, cp->crts,
							     (int)cp->n_crts, cp->key);
			if (ret < 0) {
				dtk_tls_set_gnutls_error(error, ret,
							 "Could not set TLS certificate/key");
				dtk_tls_connection_free_session(conn);
				return FALSE;
			}
		} else if (priv->is_server) {
			dtk_tls_set_error(error, G_TLS_ERROR,
					  G_TLS_ERROR_CERTIFICATE_REQUIRED,
					  "Server certificate with private key is required");
			dtk_tls_connection_free_session(conn);
			return FALSE;
		}
	} else if (priv->is_server) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_CERTIFICATE_REQUIRED,
				  "Server certificate is required");
		dtk_tls_connection_free_session(conn);
		return FALSE;
	}
	ret = gnutls_credentials_set(priv->session, GNUTLS_CRD_CERTIFICATE, priv->cred);
	if (ret < 0) {
		dtk_tls_set_gnutls_error(error, ret, "Could not set TLS credentials");
		dtk_tls_connection_free_session(conn);
		return FALSE;
	}
	gnutls_transport_set_pull_function(priv->session, dtk_tls_pull);
	gnutls_transport_set_push_function(priv->session, dtk_tls_push);
	guint n_alpn = 0;
	if (priv->advertised_protocols)
		while (priv->advertised_protocols[n_alpn])
			n_alpn++;
	if (n_alpn > 0) {
		gnutls_datum_t *alpn = g_new0(gnutls_datum_t, n_alpn);
		for (guint i = 0; i < n_alpn; i++) {
			alpn[i].data = (unsigned char *)priv->advertised_protocols[i];
			alpn[i].size = (unsigned)strlen(priv->advertised_protocols[i]);
		}
		gnutls_alpn_set_protocols(priv->session, alpn, n_alpn, 0);
		g_free(alpn);
	}
	if (!priv->is_server && priv->server_identity) {
		gchar *host = dtk_tls_connectable_hostname(priv->server_identity, NULL);
		if (host && *host) {
			guint8 tmp[16];
			gboolean is_ip = inet_pton(AF_INET, host, tmp) == 1 ||
					 inet_pton(AF_INET6, host, tmp) == 1;
			if (!is_ip)
				gnutls_server_name_set(priv->session, GNUTLS_NAME_DNS,
						       host, strlen(host));
		}
		g_free(host);
	}
	if (priv->is_server && priv->auth_mode != G_TLS_AUTHENTICATION_NONE)
		gnutls_certificate_server_set_request(
			priv->session,
			priv->auth_mode == G_TLS_AUTHENTICATION_REQUIRED ?
				GNUTLS_CERT_REQUIRE : GNUTLS_CERT_REQUEST);
	return TRUE;
}

static gboolean dtk_tls_certificate_matches_connectable(GTlsCertificate *cert,
							GSocketConnectable *identity)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0 || !identity)
		return TRUE;
	gchar *host = dtk_tls_connectable_hostname(identity, NULL);
	if (!host || !*host) {
		g_free(host);
		return TRUE;
	}
	guint8 tmp[16];
	gboolean is_ip = inet_pton(AF_INET, host, tmp) == 1 ||
			 inet_pton(AF_INET6, host, tmp) == 1;
	gboolean ok = dtk_tls_cert_matches_hostname(priv->crts[0], host, is_ip);
	g_free(host);
	return ok;
}

static void dtk_tls_connection_update_session_info(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv || !priv->session)
		return;
	gnutls_protocol_t ver = gnutls_protocol_get_version(priv->session);
	switch (ver) {
	case GNUTLS_SSL3: priv->protocol_version = G_TLS_PROTOCOL_VERSION_SSL_3_0; break;
	case GNUTLS_TLS1_0: priv->protocol_version = G_TLS_PROTOCOL_VERSION_TLS_1_0; break;
	case GNUTLS_TLS1_1: priv->protocol_version = G_TLS_PROTOCOL_VERSION_TLS_1_1; break;
	case GNUTLS_TLS1_2: priv->protocol_version = G_TLS_PROTOCOL_VERSION_TLS_1_2; break;
	case GNUTLS_TLS1_3: priv->protocol_version = G_TLS_PROTOCOL_VERSION_TLS_1_3; break;
	default: priv->protocol_version = G_TLS_PROTOCOL_VERSION_UNKNOWN; break;
	}
	const gchar *suite = gnutls_cipher_suite_get_name(gnutls_kx_get(priv->session),
							  gnutls_cipher_get(priv->session),
							  gnutls_mac_get(priv->session));
	if (!suite || !*suite || strcmp(suite, "Unknown") == 0) {
		const gchar *cname = gnutls_cipher_get_name(gnutls_cipher_get(priv->session));
		suite = cname ? cname : "TLS";
	}
	g_free(priv->ciphersuite_name);
	priv->ciphersuite_name = g_strdup(suite);
	gnutls_datum_t proto = { 0 };
	if (gnutls_alpn_get_selected_protocol(priv->session, &proto) == 0 && proto.data) {
		g_free(priv->negotiated_protocol);
		priv->negotiated_protocol = g_strndup((const gchar *)proto.data, proto.size);
	}
}

static gboolean dtk_tls_connection_process_peer(GTlsConnection *conn, GCancellable *cancellable,
						GError **error)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	const gnutls_datum_t *peers = NULL;
	unsigned int n_peers = 0;
	peers = gnutls_certificate_get_peers(priv->session, &n_peers);
	GTlsCertificate *peer = NULL;
	if (n_peers > 0) {
		gnutls_x509_crt_t *crts = g_new0(gnutls_x509_crt_t, n_peers);
		guint imported = 0;
		for (unsigned int i = 0; i < n_peers; i++) {
			if (gnutls_x509_crt_init(&crts[i]) < 0)
				break;
			if (gnutls_x509_crt_import(crts[i], &peers[i], GNUTLS_X509_FMT_DER) < 0) {
				gnutls_x509_crt_deinit(crts[i]);
				break;
			}
			imported++;
		}
		if (imported == n_peers && imported > 0) {
			peer = g_object_new(G_TYPE_TLS_CERTIFICATE, NULL);
			dtk_tls_certificate_set_crts(peer, crts, imported);
		} else {
			for (guint i = 0; i < imported; i++)
				gnutls_x509_crt_deinit(crts[i]);
			g_free(crts);
		}
	}
	if (priv->is_server) {
		if (!peer)
			return TRUE;
		GTlsDatabase *db = priv->database ?
			g_object_ref(priv->database) :
			(priv->use_system_certdb ?
				 g_tls_backend_get_default_database(g_tls_backend_get_default()) : NULL);
		GTlsCertificateFlags errors = G_TLS_CERTIFICATE_UNKNOWN_CA;
		if (db) {
			GError *dberr = NULL;
			errors = g_tls_database_verify_chain(db, peer,
							     G_TLS_DATABASE_PURPOSE_AUTHENTICATE_CLIENT,
							     NULL, priv->interaction, 0,
							     cancellable, &dberr);
			if (dberr) {
				if (error && !*error)
					*error = dberr;
				else
					g_error_free(dberr);
				g_object_unref(db);
				g_object_unref(peer);
				return FALSE;
			}
			g_object_unref(db);
		}
		gboolean accepted = g_tls_connection_emit_accept_certificate(conn, peer, errors);
		g_clear_object(&priv->peer_certificate);
		priv->peer_certificate = peer;
		priv->peer_errors = errors;
		if (!accepted) {
			dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
					  "Peer certificate rejected");
			return FALSE;
		}
		return TRUE;
	}
	if (!peer) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_HANDSHAKE,
				  "Server did not present a certificate");
		return FALSE;
	}
	GTlsDatabase *db = priv->database ?
		g_object_ref(priv->database) :
		(priv->use_system_certdb ?
			 g_tls_backend_get_default_database(g_tls_backend_get_default()) : NULL);
	GTlsCertificateFlags errors = G_TLS_CERTIFICATE_UNKNOWN_CA;
	if (db) {
		GError *dberr = NULL;
		errors = g_tls_database_verify_chain(db, peer,
						     G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER,
						     priv->server_identity, priv->interaction,
						     0, cancellable, &dberr);
		if (dberr) {
			if (error && !*error)
				*error = dberr;
			else
				g_error_free(dberr);
			g_object_unref(db);
			g_object_unref(peer);
			return FALSE;
		}
		g_object_unref(db);
	} else {
		if (!dtk_tls_certificate_matches_connectable(peer, priv->server_identity))
			errors |= G_TLS_CERTIFICATE_BAD_IDENTITY;
	}
	errors &= priv->validation_flags;
	gboolean accepted = TRUE;
	if (errors != G_TLS_CERTIFICATE_NO_FLAGS) {
		accepted = g_tls_connection_emit_accept_certificate(conn, peer, errors);
	}
	g_clear_object(&priv->peer_certificate);
	priv->peer_certificate = peer;
	priv->peer_errors = errors;
	if (!accepted) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_BAD_CERTIFICATE,
				  "Server certificate is not trusted");
		return FALSE;
	}
	return TRUE;
}

static gboolean dtk_tls_connection_handshake_vfunc(GTlsConnection *conn,
						   GCancellable *cancellable, GError **error)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv)
		return FALSE;
	if (priv->handshake_done)
		return TRUE;
	if (priv->handshake_failed) {
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_HANDSHAKE,
				  "TLS handshake previously failed");
		return FALSE;
	}
	if (priv->closed) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				  "Connection is closed");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (!dtk_tls_connection_ensure_session(conn, error))
		return FALSE;
	DTKTlsTransport t;
	dtk_tls_transport_init(&t, priv, cancellable);
	int ret;
	do {
		ret = gnutls_handshake(priv->session);
		if (ret < 0 && !gnutls_error_is_fatal(ret) &&
		    g_cancellable_is_cancelled(cancellable)) {
			gnutls_alert_send(priv->session, GNUTLS_AL_WARNING,
					  GNUTLS_A_USER_CANCELED);
			break;
		}
	} while (ret < 0 && !gnutls_error_is_fatal(ret) &&
		 !g_cancellable_is_cancelled(cancellable));
	if (ret < 0) {
		if (g_cancellable_is_cancelled(cancellable)) {
			dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_CANCELLED,
					  "Operation was cancelled");
		} else if (t.error) {
			if (error && !*error)
				*error = t.error;
			else
				g_error_free(t.error);
			t.error = NULL;
		} else if (ret == GNUTLS_E_UNEXPECTED_PACKET ||
			   ret == GNUTLS_E_UNEXPECTED_HANDSHAKE_PACKET ||
			   ret == GNUTLS_E_UNSUPPORTED_VERSION_PACKET) {
			dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_NOT_TLS,
					  "The peer did not speak TLS");
		} else {
			dtk_tls_set_gnutls_error(error, ret, "TLS handshake failed");
		}
		dtk_tls_transport_clear(NULL, t.error);
		priv->handshake_failed = TRUE;
		return FALSE;
	}
	dtk_tls_transport_clear(NULL, t.error);
	priv->handshake_done = TRUE;
	dtk_tls_connection_update_session_info(conn);
	if (!dtk_tls_connection_process_peer(conn, cancellable, error)) {
		priv->handshake_failed = TRUE;
		return FALSE;
	}
	g_object_notify(G_OBJECT(conn), "peer-certificate");
	g_object_notify(G_OBJECT(conn), "peer-certificate-errors");
	g_object_notify(G_OBJECT(conn), "protocol-version");
	g_object_notify(G_OBJECT(conn), "ciphersuite-name");
	g_object_notify(G_OBJECT(conn), "negotiated-protocol");
	return TRUE;
}

typedef struct {
	GTlsConnection *conn;
} DTKTlsHandshakeTaskData;

static void dtk_handshake_task_data_free(gpointer p)
{
	DTKTlsHandshakeTaskData *d = p;
	g_clear_object(&d->conn);
	g_free(d);
}

static void dtk_handshake_worker(GTask *task, gpointer source, gpointer data,
				 GCancellable *cancellable)
{
	(void)source;
	DTKTlsHandshakeTaskData *d = data;
	GError *error = NULL;
	if (g_tls_connection_handshake(d->conn, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

static void dtk_tls_connection_handshake_async_vfunc(GTlsConnection *conn, int io_priority,
						     GCancellable *cancellable,
						     GAsyncReadyCallback callback,
						     gpointer user_data)
{
	GTask *task = g_task_new(conn, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_tls_connection_handshake_async);
	DTKTlsHandshakeTaskData *d = g_new0(DTKTlsHandshakeTaskData, 1);
	d->conn = g_object_ref(conn);
	g_task_set_task_data(task, d, dtk_handshake_task_data_free);
	g_task_run_in_thread(task, dtk_handshake_worker);
	g_object_unref(task);
}

static gboolean dtk_tls_connection_handshake_finish_vfunc(GTlsConnection *conn,
							  GAsyncResult *result,
							  GError **error)
{
	if (!g_task_is_valid(result, conn)) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid async result");
		return FALSE;
	}
	return g_task_propagate_boolean((GTask *)result, error);
}

/* TLS input/output stream wrappers */
typedef struct {
	GInputStream parent_instance;
	GWeakRef conn;
} DTKTlsInputStream;
typedef struct {
	GInputStreamClass parent_class;
} DTKTlsInputStreamClass;
typedef struct {
	GOutputStream parent_instance;
	GWeakRef conn;
} DTKTlsOutputStream;
typedef struct {
	GOutputStreamClass parent_class;
} DTKTlsOutputStreamClass;
static void dtk_tls_input_stream_class_init(DTKTlsInputStreamClass *klass);
static void dtk_tls_input_stream_init(DTKTlsInputStream *self);
static void dtk_tls_output_stream_class_init(DTKTlsOutputStreamClass *klass);
static void dtk_tls_output_stream_init(DTKTlsOutputStream *self);

GType dtk_tls_input_stream_get_type(void);
GType dtk_tls_output_stream_get_type(void);
G_DEFINE_TYPE(DTKTlsInputStream, dtk_tls_input_stream, G_TYPE_INPUT_STREAM)
G_DEFINE_TYPE(DTKTlsOutputStream, dtk_tls_output_stream, G_TYPE_OUTPUT_STREAM)

static void dtk_tls_input_finalize(GObject *object)
{
	DTKTlsInputStream *self = (DTKTlsInputStream *)object;
	g_weak_ref_clear(&self->conn);
	G_OBJECT_CLASS(dtk_tls_input_stream_parent_class)->finalize(object);
}

static gssize dtk_tls_input_read(GInputStream *stream, void *buffer, gsize count,
				 GCancellable *cancellable, GError **error)
{
	DTKTlsInputStream *self = (DTKTlsInputStream *)stream;
	GTlsConnection *conn = G_TLS_CONNECTION(g_weak_ref_get(&self->conn));
	if (!conn) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				  "TLS connection is gone");
		return -1;
	}
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (priv->closed || priv->input_closed) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		g_object_unref(conn);
		return -1;
	}
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	if (count == 0) {
		g_object_unref(conn);
		return 0;
	}
	if (!priv->handshake_done) {
		if (!g_tls_connection_handshake(conn, cancellable, error)) {
			g_object_unref(conn);
			return -1;
		}
	}
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			g_object_unref(conn);
			return -1;
		}
		DTKTlsTransport t;
		dtk_tls_transport_init(&t, priv, cancellable);
		ssize_t ret = gnutls_record_recv(priv->session, buffer, count);
		if (ret > 0) {
			dtk_tls_transport_clear(NULL, t.error);
			g_object_unref(conn);
			return ret;
		}
		if (ret == 0) {
			dtk_tls_transport_clear(NULL, t.error);
			g_object_unref(conn);
			return 0;
		}
		if (ret == GNUTLS_E_REHANDSHAKE) {
			dtk_tls_transport_clear(NULL, t.error);
			priv->handshake_done = FALSE;
			if (!g_tls_connection_handshake(conn, cancellable, error)) {
				g_object_unref(conn);
				return -1;
			}
			continue;
		}
		if (ret == GNUTLS_E_INTERRUPTED || ret == GNUTLS_E_AGAIN) {
			dtk_tls_transport_clear(NULL, t.error);
			continue;
		}
		if (t.error) {
			if (error && !*error)
				*error = t.error;
			else
				g_error_free(t.error);
			g_object_unref(conn);
			return -1;
		}
		if (ret == GNUTLS_E_PREMATURE_TERMINATION) {
			if (priv->require_close_notify) {
				dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_EOF,
						  "Peer closed connection without close-notify");
				g_object_unref(conn);
				return -1;
			}
			g_object_unref(conn);
			return 0;
		}
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_MISC, gnutls_strerror((int)ret));
		g_object_unref(conn);
		return -1;
	}
}

static gboolean dtk_tls_input_close(GInputStream *stream, GCancellable *cancellable, GError **error)
{
	(void)cancellable; (void)error;
	DTKTlsInputStream *self = (DTKTlsInputStream *)stream;
	GTlsConnection *conn = G_TLS_CONNECTION(g_weak_ref_get(&self->conn));
	if (conn) {
		DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
		if (priv)
			priv->input_closed = TRUE;
		g_object_unref(conn);
	}
	return TRUE;
}

static void dtk_tls_input_stream_class_init(DTKTlsInputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GInputStreamClass *ic = G_INPUT_STREAM_CLASS(klass);
	oc->finalize = dtk_tls_input_finalize;
	ic->read_fn = dtk_tls_input_read;
	ic->close_fn = dtk_tls_input_close;
}
static void dtk_tls_input_stream_init(DTKTlsInputStream *self)
{
	g_weak_ref_init(&self->conn, NULL);
}

static void dtk_tls_output_finalize(GObject *object)
{
	DTKTlsOutputStream *self = (DTKTlsOutputStream *)object;
	g_weak_ref_clear(&self->conn);
	G_OBJECT_CLASS(dtk_tls_output_stream_parent_class)->finalize(object);
}

static gssize dtk_tls_output_write(GOutputStream *stream, const void *buffer, gsize count,
				   GCancellable *cancellable, GError **error)
{
	DTKTlsOutputStream *self = (DTKTlsOutputStream *)stream;
	GTlsConnection *conn = G_TLS_CONNECTION(g_weak_ref_get(&self->conn));
	if (!conn) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				  "TLS connection is gone");
		return -1;
	}
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (priv->closed || priv->output_closed) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		g_object_unref(conn);
		return -1;
	}
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	if (count == 0) {
		g_object_unref(conn);
		return 0;
	}
	if (!priv->handshake_done) {
		if (!g_tls_connection_handshake(conn, cancellable, error)) {
			g_object_unref(conn);
			return -1;
		}
	}
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			g_object_unref(conn);
			return -1;
		}
		DTKTlsTransport t;
		dtk_tls_transport_init(&t, priv, cancellable);
		ssize_t ret = gnutls_record_send(priv->session, buffer, count);
		if (ret >= 0) {
			dtk_tls_transport_clear(NULL, t.error);
			g_object_unref(conn);
			return ret;
		}
		if (ret == GNUTLS_E_INTERRUPTED || ret == GNUTLS_E_AGAIN) {
			dtk_tls_transport_clear(NULL, t.error);
			continue;
		}
		if (t.error) {
			if (error && !*error)
				*error = t.error;
			else
				g_error_free(t.error);
			g_object_unref(conn);
			return -1;
		}
		dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_MISC, gnutls_strerror((int)ret));
		g_object_unref(conn);
		return -1;
	}
}

static gboolean dtk_tls_send_close_notify(GTlsConnection *conn, GCancellable *cancellable)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv || !priv->session || !priv->handshake_done || priv->close_notify_sent)
		return TRUE;
	DTKTlsTransport t;
	dtk_tls_transport_init(&t, priv, cancellable);
	ssize_t ret = gnutls_bye(priv->session, GNUTLS_SHUT_WR);
	dtk_tls_transport_clear(NULL, t.error);
	if (ret < 0 && ret != GNUTLS_E_INTERRUPTED && ret != GNUTLS_E_AGAIN)
		return FALSE;
	priv->close_notify_sent = TRUE;
	return TRUE;
}

static gboolean dtk_tls_output_flush(GOutputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	DTKTlsOutputStream *self = (DTKTlsOutputStream *)stream;
	GTlsConnection *conn = G_TLS_CONNECTION(g_weak_ref_get(&self->conn));
	if (!conn)
		return TRUE;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	gboolean ret = TRUE;
	if (priv && priv->base_out && priv->base_stream)
		ret = g_output_stream_flush(priv->base_out, cancellable, error);
	g_object_unref(conn);
	return ret;
}

static gboolean dtk_tls_output_close(GOutputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	DTKTlsOutputStream *self = (DTKTlsOutputStream *)stream;
	GTlsConnection *conn = G_TLS_CONNECTION(g_weak_ref_get(&self->conn));
	if (!conn)
		return TRUE;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (priv && !priv->output_closed) {
		dtk_tls_send_close_notify(conn, cancellable);
		if (priv->base_out)
			g_output_stream_flush(priv->base_out, cancellable, error);
		priv->output_closed = TRUE;
	}
	g_object_unref(conn);
	return TRUE;
}

static void dtk_tls_output_stream_class_init(DTKTlsOutputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GOutputStreamClass *outc = G_OUTPUT_STREAM_CLASS(klass);
	oc->finalize = dtk_tls_output_finalize;
	outc->write_fn = dtk_tls_output_write;
	outc->flush_fn = dtk_tls_output_flush;
	outc->close_fn = dtk_tls_output_close;
}
static void dtk_tls_output_stream_init(DTKTlsOutputStream *self)
{
	g_weak_ref_init(&self->conn, NULL);
}

static GInputStream *dtk_tls_connection_get_input_stream(GIOStream *stream)
{
	GTlsConnection *conn = G_TLS_CONNECTION(stream);
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv)
		return NULL;
	if (!priv->input_stream) {
		DTKTlsInputStream *in = g_object_new(dtk_tls_input_stream_get_type(), NULL);
		g_weak_ref_set(&in->conn, conn);
		priv->input_stream = G_INPUT_STREAM(in);
	}
	return priv->input_stream;
}

static GOutputStream *dtk_tls_connection_get_output_stream(GIOStream *stream)
{
	GTlsConnection *conn = G_TLS_CONNECTION(stream);
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv)
		return NULL;
	if (!priv->output_stream) {
		DTKTlsOutputStream *out = g_object_new(dtk_tls_output_stream_get_type(), NULL);
		g_weak_ref_set(&out->conn, conn);
		priv->output_stream = G_OUTPUT_STREAM(out);
	}
	return priv->output_stream;
}

static gboolean dtk_tls_connection_close(GIOStream *stream, GCancellable *cancellable,
					 GError **error)
{
	GTlsConnection *conn = G_TLS_CONNECTION(stream);
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv || priv->closed)
		return TRUE;
	/* Send close-notify if handshake completed. */
	if (priv->handshake_done && priv->session && !priv->close_notify_sent) {
		dtk_tls_send_close_notify(conn, cancellable);
	}
	priv->closed = TRUE;
	priv->input_closed = TRUE;
	priv->output_closed = TRUE;
	gboolean ret = TRUE;
	if (priv->base_stream)
		ret = g_io_stream_close(priv->base_stream, cancellable, error);
	return ret;
}

enum {
	CONN_PROP_0,
	CONN_PROP_BASE_IO_STREAM,
	CONN_PROP_DATABASE,
	CONN_PROP_CERTIFICATE,
	CONN_PROP_INTERACTION,
	CONN_PROP_REQUIRE_CLOSE_NOTIFY,
	CONN_PROP_REHANDSHAKE_MODE,
	CONN_PROP_ADVERTISED_PROTOCOLS,
	CONN_PROP_PEER_CERTIFICATE,
	CONN_PROP_PEER_CERTIFICATE_ERRORS,
	CONN_PROP_PROTOCOL_VERSION,
	CONN_PROP_CIPHERSUITE_NAME,
	CONN_PROP_USE_SYSTEM_CERTDB,
	CONN_PROP_NEGOTIATED_PROTOCOL,
};

enum { ACCEPT_CERTIFICATE_SIGNAL, LAST_SIGNAL };
static guint conn_signals[LAST_SIGNAL] = { 0 };

static gboolean dtk_tls_connection_accept_default(GTlsConnection *conn, GTlsCertificate *peer_cert,
						  GTlsCertificateFlags errors)
{
	(void)conn; (void)peer_cert; (void)errors;
	return FALSE;
}

static void g_tls_connection_set_property(GObject *object, guint id, const GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GTlsConnection *self = (GTlsConnection *)object;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(self);
	if (!priv)
		return;
	switch (id) {
	case CONN_PROP_BASE_IO_STREAM: {
		GIOStream *s = g_value_get_object(value);
		if (priv->base_stream)
			g_object_unref(priv->base_stream);
		priv->base_stream = s ? g_object_ref(s) : NULL;
		break;
	}
	case CONN_PROP_DATABASE: {
		GTlsDatabase *db = g_value_get_object(value);
		if (db)
			g_object_ref(db);
		g_clear_object(&priv->database);
		priv->database = db;
		break;
	}
	case CONN_PROP_CERTIFICATE: {
		GTlsCertificate *cert = g_value_get_object(value);
		if (cert)
			g_object_ref(cert);
		g_clear_object(&priv->certificate);
		priv->certificate = cert;
		break;
	}
	case CONN_PROP_INTERACTION: {
		GTlsInteraction *inter = g_value_get_object(value);
		if (inter)
			g_object_ref(inter);
		g_clear_object(&priv->interaction);
		priv->interaction = inter;
		break;
	}
	case CONN_PROP_REQUIRE_CLOSE_NOTIFY:
		priv->require_close_notify = g_value_get_boolean(value);
		break;
	case CONN_PROP_REHANDSHAKE_MODE:
		priv->rehandshake_mode = g_value_get_enum(value);
		break;
	case CONN_PROP_ADVERTISED_PROTOCOLS: {
		const gchar *const *protos = g_value_get_boxed(value);
		g_strfreev(priv->advertised_protocols);
		priv->advertised_protocols = protos ?
			g_strdupv((gchar **)(guintptr)protos) : NULL;
		break;
	}
	case CONN_PROP_USE_SYSTEM_CERTDB:
		priv->use_system_certdb = g_value_get_boolean(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void g_tls_connection_get_property(GObject *object, guint id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GTlsConnection *self = (GTlsConnection *)object;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(self);
	if (!priv)
		return;
	switch (id) {
	case CONN_PROP_BASE_IO_STREAM: g_value_set_object(value, priv->base_stream); break;
	case CONN_PROP_DATABASE: g_value_set_object(value, priv->database); break;
	case CONN_PROP_CERTIFICATE: g_value_set_object(value, priv->certificate); break;
	case CONN_PROP_INTERACTION: g_value_set_object(value, priv->interaction); break;
	case CONN_PROP_REQUIRE_CLOSE_NOTIFY:
		g_value_set_boolean(value, priv->require_close_notify);
		break;
	case CONN_PROP_REHANDSHAKE_MODE: g_value_set_enum(value, priv->rehandshake_mode); break;
	case CONN_PROP_ADVERTISED_PROTOCOLS:
		g_value_set_boxed(value, priv->advertised_protocols);
		break;
	case CONN_PROP_PEER_CERTIFICATE: g_value_set_object(value, priv->peer_certificate); break;
	case CONN_PROP_PEER_CERTIFICATE_ERRORS:
		g_value_set_flags(value, priv->peer_errors);
		break;
	case CONN_PROP_PROTOCOL_VERSION: g_value_set_enum(value, priv->protocol_version); break;
	case CONN_PROP_CIPHERSUITE_NAME: g_value_set_string(value, priv->ciphersuite_name); break;
	case CONN_PROP_USE_SYSTEM_CERTDB:
		g_value_set_boolean(value, priv->use_system_certdb);
		break;
	case CONN_PROP_NEGOTIATED_PROTOCOL:
		g_value_set_string(value, priv->negotiated_protocol);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

G_DEFINE_ABSTRACT_TYPE(GTlsConnection, g_tls_connection, G_TYPE_IO_STREAM)

static void g_tls_connection_finalize(GObject *object)
{
	GTlsConnection *self = (GTlsConnection *)object;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(self);
	if (priv) {
		dtk_tls_connection_free_session(self);
		g_clear_object(&priv->input_stream);
		g_clear_object(&priv->output_stream);
		g_clear_object(&priv->base_in);
		g_clear_object(&priv->base_out);
		g_clear_object(&priv->base_stream);
		g_clear_object(&priv->database);
		g_clear_object(&priv->certificate);
		g_clear_object(&priv->interaction);
		g_clear_object(&priv->peer_certificate);
		g_clear_object(&priv->server_identity);
		g_strfreev(priv->advertised_protocols);
		g_free(priv->negotiated_protocol);
		g_free(priv->ciphersuite_name);
		g_free(priv->session_data);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_tls_connection_parent_class)->finalize(object);
}

static void g_tls_connection_class_init(GTlsConnectionClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GIOStreamClass *sc = G_IO_STREAM_CLASS(klass);
	oc->finalize = g_tls_connection_finalize;
	oc->set_property = g_tls_connection_set_property;
	oc->get_property = g_tls_connection_get_property;
	sc->get_input_stream = dtk_tls_connection_get_input_stream;
	sc->get_output_stream = dtk_tls_connection_get_output_stream;
	sc->close_fn = dtk_tls_connection_close;
	klass->accept_certificate = dtk_tls_connection_accept_default;
	klass->handshake = dtk_tls_connection_handshake_vfunc;
	klass->handshake_async = dtk_tls_connection_handshake_async_vfunc;
	klass->handshake_finish = dtk_tls_connection_handshake_finish_vfunc;

	g_object_class_install_property(oc, CONN_PROP_BASE_IO_STREAM,
		g_param_spec_object("base-io-stream", "Base IO stream", "Base GIOStream",
				    G_TYPE_IO_STREAM,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_DATABASE,
		g_param_spec_object("database", "Database", "TLS database",
				    G_TYPE_TLS_DATABASE,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_CERTIFICATE,
		g_param_spec_object("certificate", "Certificate", "TLS certificate",
				    G_TYPE_TLS_CERTIFICATE,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_INTERACTION,
		g_param_spec_object("interaction", "Interaction", "TLS interaction",
				    G_TYPE_TLS_INTERACTION,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_REQUIRE_CLOSE_NOTIFY,
		g_param_spec_boolean("require-close-notify", "Require close notify",
				     "Require close notify", TRUE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_REHANDSHAKE_MODE,
		g_param_spec_enum("rehandshake-mode", "Rehandshake mode", "Rehandshake mode",
				  G_TYPE_TLS_REHANDSHAKE_MODE, G_TLS_REHANDSHAKE_SAFELY,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_ADVERTISED_PROTOCOLS,
		g_param_spec_boxed("advertised-protocols", "Advertised protocols",
				   "Advertised protocols", G_TYPE_STRV,
				   G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_PEER_CERTIFICATE,
		g_param_spec_object("peer-certificate", "Peer certificate", "Peer certificate",
				    G_TYPE_TLS_CERTIFICATE,
				    G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_PEER_CERTIFICATE_ERRORS,
		g_param_spec_flags("peer-certificate-errors", "Peer certificate errors",
				   "Peer certificate errors", G_TYPE_TLS_CERTIFICATE_FLAGS,
				   0, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_PROTOCOL_VERSION,
		g_param_spec_enum("protocol-version", "Protocol version", "Protocol version",
				  G_TYPE_TLS_PROTOCOL_VERSION,
				  G_TLS_PROTOCOL_VERSION_UNKNOWN,
				  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_CIPHERSUITE_NAME,
		g_param_spec_string("ciphersuite-name", "Ciphersuite name", "Ciphersuite name",
				    NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_USE_SYSTEM_CERTDB,
		g_param_spec_boolean("use-system-certdb", "Use system certdb",
				     "Use system certificate database", TRUE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CONN_PROP_NEGOTIATED_PROTOCOL,
		g_param_spec_string("negotiated-protocol", "Negotiated protocol",
				    "Negotiated ALPN protocol", NULL,
				    G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	conn_signals[ACCEPT_CERTIFICATE_SIGNAL] = g_signal_new(
		"accept-certificate", G_TYPE_TLS_CONNECTION, G_SIGNAL_RUN_LAST,
		G_STRUCT_OFFSET(GTlsConnectionClass, accept_certificate),
		g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 2,
		G_TYPE_TLS_CERTIFICATE, G_TYPE_TLS_CERTIFICATE_FLAGS);
}

static void g_tls_connection_init(GTlsConnection *self)
{
	DTKTlsConnectionPriv *priv = g_new0(DTKTlsConnectionPriv, 1);
	priv->require_close_notify = TRUE;
	priv->rehandshake_mode = G_TLS_REHANDSHAKE_SAFELY;
	priv->protocol_version = G_TLS_PROTOCOL_VERSION_UNKNOWN;
	priv->use_system_certdb = TRUE;
	priv->validation_flags = G_TLS_CERTIFICATE_VALIDATE_ALL;
	priv->auth_mode = G_TLS_AUTHENTICATION_NONE;
	self->priv = priv;
}

void g_tls_connection_set_database(GTlsConnection *conn, GTlsDatabase *database)
{
	if (!conn)
		return;
	g_object_set(conn, "database", database, NULL);
}
GTlsDatabase *g_tls_connection_get_database(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->database : NULL;
}
void g_tls_connection_set_use_system_certdb(GTlsConnection *conn, gboolean use_system_certdb)
{
	if (!conn)
		return;
	g_object_set(conn, "use-system-certdb", use_system_certdb ? TRUE : FALSE, NULL);
}
gboolean g_tls_connection_get_use_system_certdb(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->use_system_certdb : TRUE;
}
void g_tls_connection_set_certificate(GTlsConnection *conn, GTlsCertificate *certificate)
{
	if (!conn)
		return;
	g_object_set(conn, "certificate", certificate, NULL);
}
GTlsCertificate *g_tls_connection_get_certificate(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->certificate : NULL;
}
void g_tls_connection_set_interaction(GTlsConnection *conn, GTlsInteraction *interaction)
{
	if (!conn)
		return;
	g_object_set(conn, "interaction", interaction, NULL);
}
GTlsInteraction *g_tls_connection_get_interaction(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->interaction : NULL;
}
GTlsCertificate *g_tls_connection_get_peer_certificate(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->peer_certificate : NULL;
}
GTlsCertificateFlags g_tls_connection_get_peer_certificate_errors(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->peer_errors : G_TLS_CERTIFICATE_GENERIC_ERROR;
}
void g_tls_connection_set_require_close_notify(GTlsConnection *conn, gboolean require_close_notify)
{
	if (!conn)
		return;
	g_object_set(conn, "require-close-notify", require_close_notify ? TRUE : FALSE, NULL);
}
gboolean g_tls_connection_get_require_close_notify(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->require_close_notify : TRUE;
}
void g_tls_connection_set_rehandshake_mode(GTlsConnection *conn, GTlsRehandshakeMode mode)
{
	if (!conn)
		return;
	g_object_set(conn, "rehandshake-mode", mode, NULL);
}
GTlsRehandshakeMode g_tls_connection_get_rehandshake_mode(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->rehandshake_mode : G_TLS_REHANDSHAKE_SAFELY;
}
void g_tls_connection_set_advertised_protocols(GTlsConnection *conn,
					      const gchar *const *protocols)
{
	if (!conn)
		return;
	g_object_set(conn, "advertised-protocols", protocols, NULL);
}
const gchar *g_tls_connection_get_negotiated_protocol(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->negotiated_protocol : NULL;
}
gboolean g_tls_connection_handshake(GTlsConnection *conn, GCancellable *cancellable, GError **error)
{
	if (!conn) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "connection is NULL");
		return FALSE;
	}
	GTlsConnectionClass *klass = G_TLS_CONNECTION_GET_CLASS(conn);
	if (klass && klass->handshake)
		return klass->handshake(conn, cancellable, error);
	dtk_tls_set_error(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
			  "TLS handshake is not supported");
	return FALSE;
}
void g_tls_connection_handshake_async(GTlsConnection *conn, int io_priority,
				      GCancellable *cancellable, GAsyncReadyCallback callback,
				      gpointer user_data)
{
	if (!conn) {
		g_task_report_new_error(NULL, callback, user_data,
					g_tls_connection_handshake_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"connection is NULL");
		return;
	}
	GTlsConnectionClass *klass = G_TLS_CONNECTION_GET_CLASS(conn);
	if (klass && klass->handshake_async) {
		klass->handshake_async(conn, io_priority, cancellable, callback, user_data);
		return;
	}
	dtk_tls_connection_handshake_async_vfunc(conn, io_priority, cancellable, callback,
						 user_data);
}
gboolean g_tls_connection_handshake_finish(GTlsConnection *conn, GAsyncResult *result,
					   GError **error)
{
	if (!conn || !result) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "Invalid arguments");
		return FALSE;
	}
	GTlsConnectionClass *klass = G_TLS_CONNECTION_GET_CLASS(conn);
	if (klass && klass->handshake_finish)
		return klass->handshake_finish(conn, result, error);
	return dtk_tls_connection_handshake_finish_vfunc(conn, result, error);
}
GTlsProtocolVersion g_tls_connection_get_protocol_version(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->protocol_version : G_TLS_PROTOCOL_VERSION_UNKNOWN;
}
gchar *g_tls_connection_get_ciphersuite_name(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv && priv->ciphersuite_name ? g_strdup(priv->ciphersuite_name) : NULL;
}
gboolean g_tls_connection_emit_accept_certificate(GTlsConnection *conn, GTlsCertificate *peer_cert,
						  GTlsCertificateFlags errors)
{
	if (!conn || !peer_cert)
		return FALSE;
	gboolean accepted = FALSE;
	g_signal_emit(conn, conn_signals[ACCEPT_CERTIFICATE_SIGNAL], 0,
		      peer_cert, errors, &accepted);
	return accepted;
}

gboolean g_tls_connection_get_channel_binding_data(GTlsConnection *conn, GTlsChannelBindingType type,
						   GByteArray *data, GError **error)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv || !priv->session || !priv->handshake_done) {
		dtk_tls_set_error(error, G_TLS_CHANNEL_BINDING_ERROR,
				  G_TLS_CHANNEL_BINDING_ERROR_INVALID_STATE,
				  "TLS connection is not handshaked");
		return FALSE;
	}
	gnutls_channel_binding_t cb; 
	switch (type) {
	case G_TLS_CHANNEL_BINDING_TLS_UNIQUE: cb = GNUTLS_CB_TLS_UNIQUE; break;
	case G_TLS_CHANNEL_BINDING_TLS_SERVER_END_POINT:
		cb = GNUTLS_CB_TLS_SERVER_END_POINT;
		break;
	case G_TLS_CHANNEL_BINDING_TLS_EXPORTER: cb = GNUTLS_CB_TLS_EXPORTER; break;
	default:
		dtk_tls_set_error(error, G_TLS_CHANNEL_BINDING_ERROR,
				  G_TLS_CHANNEL_BINDING_ERROR_NOT_SUPPORTED,
				  "Unsupported channel binding type");
		return FALSE;
	}
	gnutls_datum_t out = { 0 };
	int ret = gnutls_session_channel_binding(priv->session, cb, &out);
	if (ret < 0) {
		dtk_tls_set_error(error, G_TLS_CHANNEL_BINDING_ERROR,
				  G_TLS_CHANNEL_BINDING_ERROR_NOT_AVAILABLE,
				  gnutls_strerror(ret));
		return FALSE;
	}
	if (data && out.data)
		g_byte_array_append(data, out.data, out.size);
	gnutls_free(out.data);
	return TRUE;
}

/* --- GTlsClientConnection / GTlsServerConnection interfaces --- */
static void g_tls_client_connection_default_init(GTlsClientConnectionInterface *iface)
{
	g_object_interface_install_property(iface,
		g_param_spec_flags("validation-flags", NULL, NULL,
				   G_TYPE_TLS_CERTIFICATE_FLAGS,
				   G_TLS_CERTIFICATE_VALIDATE_ALL,
				   G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_interface_install_property(iface,
		g_param_spec_object("server-identity", NULL, NULL,
				    G_TYPE_SOCKET_CONNECTABLE,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_interface_install_property(iface,
		g_param_spec_boolean("use-ssl3", NULL, NULL, FALSE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}
G_DEFINE_INTERFACE(GTlsClientConnection, g_tls_client_connection, G_TYPE_OBJECT)

static void g_tls_server_connection_default_init(GTlsServerConnectionInterface *iface)
{
	g_object_interface_install_property(iface,
		g_param_spec_enum("authentication-mode", NULL, NULL,
				  G_TYPE_TLS_AUTHENTICATION_MODE,
				  G_TLS_AUTHENTICATION_NONE,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}
G_DEFINE_INTERFACE(GTlsServerConnection, g_tls_server_connection, G_TYPE_OBJECT)

/* Concrete client connection */
typedef struct { GTlsConnection parent_instance; } DTKTlsClientConnection;
typedef struct { GTlsConnectionClass parent_class; } DTKTlsClientConnectionClass;

enum {
	CLIENT_PROP_0,
	CLIENT_PROP_VALIDATION_FLAGS,
	CLIENT_PROP_SERVER_IDENTITY,
	CLIENT_PROP_USE_SSL3,
};

GType dtk_tls_client_connection_get_type(void);
static gboolean dtk_tls_conn_initable_init(GInitable *initable, GCancellable *cancellable,
					   GError **error);
static void dtk_tls_client_initable_iface_init(GInitableIface *iface)
{
	iface->init = dtk_tls_conn_initable_init;
}
G_DEFINE_TYPE_WITH_CODE(DTKTlsClientConnection, dtk_tls_client_connection,
			G_TYPE_TLS_CONNECTION,
			G_IMPLEMENT_INTERFACE(G_TYPE_TLS_CLIENT_CONNECTION, NULL)
			G_IMPLEMENT_INTERFACE(G_TYPE_INITABLE,
					      dtk_tls_client_initable_iface_init))

static void dtk_tls_client_connection_set_property(GObject *object, guint id,
						   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)object);
	if (!priv)
		return;
	switch (id) {
	case CLIENT_PROP_VALIDATION_FLAGS:
		priv->validation_flags = g_value_get_flags(value);
		break;
	case CLIENT_PROP_SERVER_IDENTITY:
		g_clear_object(&priv->server_identity);
		priv->server_identity = g_value_get_object(value) ?
			g_object_ref(g_value_get_object(value)) : NULL;
		break;
	case CLIENT_PROP_USE_SSL3:
		priv->use_ssl3 = g_value_get_boolean(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void dtk_tls_client_connection_get_property(GObject *object, guint id,
						   GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)object);
	if (!priv)
		return;
	switch (id) {
	case CLIENT_PROP_VALIDATION_FLAGS:
		g_value_set_flags(value, priv->validation_flags);
		break;
	case CLIENT_PROP_SERVER_IDENTITY:
		g_value_set_object(value, priv->server_identity);
		break;
	case CLIENT_PROP_USE_SSL3:
		g_value_set_boolean(value, priv->use_ssl3);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void dtk_tls_client_connection_class_init(DTKTlsClientConnectionClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = dtk_tls_client_connection_set_property;
	oc->get_property = dtk_tls_client_connection_get_property;
	g_object_class_install_property(oc, CLIENT_PROP_VALIDATION_FLAGS,
		g_param_spec_flags("validation-flags", "Validation flags", "Validation flags",
				   G_TYPE_TLS_CERTIFICATE_FLAGS,
				   G_TLS_CERTIFICATE_VALIDATE_ALL,
				   G_PARAM_READWRITE | G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CLIENT_PROP_SERVER_IDENTITY,
		g_param_spec_object("server-identity", "Server identity", "Server identity",
				    G_TYPE_SOCKET_CONNECTABLE,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, CLIENT_PROP_USE_SSL3,
		g_param_spec_boolean("use-ssl3", "Use SSL3", "Use SSL3", FALSE,
				     G_PARAM_READWRITE | G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS));
}
static void dtk_tls_client_connection_init(DTKTlsClientConnection *self)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)self);
	if (priv)
		priv->is_server = FALSE;
}

GIOStream *g_tls_client_connection_new(GIOStream *base_io_stream,
				       GSocketConnectable *server_identity, GError **error)
{
	if (!base_io_stream || !G_IS_IO_STREAM(base_io_stream)) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "base_io_stream must be a GIOStream");
		return NULL;
	}
	GObject *obj = g_initable_new(dtk_tls_client_connection_get_type(), NULL, error,
				      "base-io-stream", base_io_stream,
				      "server-identity", server_identity, NULL);
	return (GIOStream *)obj;
}
GTlsCertificateFlags g_tls_client_connection_get_validation_flags(GTlsClientConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)conn);
	return priv ? priv->validation_flags : G_TLS_CERTIFICATE_VALIDATE_ALL;
}
void g_tls_client_connection_set_validation_flags(GTlsClientConnection *conn,
						  GTlsCertificateFlags flags)
{
	if (!conn)
		return;
	g_object_set(conn, "validation-flags", flags, NULL);
}
GSocketConnectable *g_tls_client_connection_get_server_identity(GTlsClientConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)conn);
	return priv ? priv->server_identity : NULL;
}
void g_tls_client_connection_set_server_identity(GTlsClientConnection *conn,
						 GSocketConnectable *identity)
{
	if (!conn)
		return;
	g_object_set(conn, "server-identity", identity, NULL);
}
gboolean g_tls_client_connection_get_use_ssl3(GTlsClientConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)conn);
	return priv ? priv->use_ssl3 : FALSE;
}
void g_tls_client_connection_set_use_ssl3(GTlsClientConnection *conn, gboolean use_ssl3)
{
	if (!conn)
		return;
	g_object_set(conn, "use-ssl3", use_ssl3 ? TRUE : FALSE, NULL);
}
GList *g_tls_client_connection_get_accepted_cas(GTlsClientConnection *conn)
{
	(void)conn;
	return NULL;
}
void g_tls_client_connection_copy_session_state(GTlsClientConnection *conn,
						GTlsClientConnection *source)
{
	DTKTlsConnectionPriv *dst = dtk_tls_conn_priv((GTlsConnection *)conn);
	DTKTlsConnectionPriv *src = dtk_tls_conn_priv((GTlsConnection *)source);
	if (!dst || !src || !src->session)
		return;
	gnutls_datum_t data = { 0 };
	if (gnutls_session_get_data2(src->session, &data) < 0)
		return;
	g_free(dst->session_data);
	dst->session_data = g_malloc(data.size);
	memcpy(dst->session_data, data.data, data.size);
	dst->session_data_len = data.size;
	gnutls_free(data.data);
}

/* Concrete server connection */
typedef struct { GTlsConnection parent_instance; } DTKTlsServerConnection;
typedef struct { GTlsConnectionClass parent_class; } DTKTlsServerConnectionClass;

enum {
	SERVER_PROP_0,
	SERVER_PROP_AUTHENTICATION_MODE,
};

GType dtk_tls_server_connection_get_type(void);
static void dtk_tls_server_initable_iface_init(GInitableIface *iface)
{
	iface->init = dtk_tls_conn_initable_init;
}
G_DEFINE_TYPE_WITH_CODE(DTKTlsServerConnection, dtk_tls_server_connection,
			G_TYPE_TLS_CONNECTION,
			G_IMPLEMENT_INTERFACE(G_TYPE_TLS_SERVER_CONNECTION, NULL)
			G_IMPLEMENT_INTERFACE(G_TYPE_INITABLE,
					      dtk_tls_server_initable_iface_init))

static void dtk_tls_server_connection_set_property(GObject *object, guint id,
						   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)object);
	if (!priv)
		return;
	switch (id) {
	case SERVER_PROP_AUTHENTICATION_MODE:
		priv->auth_mode = g_value_get_enum(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}
static void dtk_tls_server_connection_get_property(GObject *object, guint id,
						   GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)object);
	if (!priv)
		return;
	switch (id) {
	case SERVER_PROP_AUTHENTICATION_MODE:
		g_value_set_enum(value, priv->auth_mode);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}
static void dtk_tls_server_connection_class_init(DTKTlsServerConnectionClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = dtk_tls_server_connection_set_property;
	oc->get_property = dtk_tls_server_connection_get_property;
	g_object_class_install_property(oc, SERVER_PROP_AUTHENTICATION_MODE,
		g_param_spec_enum("authentication-mode", "Authentication mode",
				  "Authentication mode", G_TYPE_TLS_AUTHENTICATION_MODE,
				  G_TLS_AUTHENTICATION_NONE,
				  G_PARAM_READWRITE | G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS));
}
static void dtk_tls_server_connection_init(DTKTlsServerConnection *self)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv((GTlsConnection *)self);
	if (priv)
		priv->is_server = TRUE;
}

GIOStream *g_tls_server_connection_new(GIOStream *base_io_stream, GTlsCertificate *certificate,
				       GError **error)
{
	if (!base_io_stream || !G_IS_IO_STREAM(base_io_stream)) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "base_io_stream must be a GIOStream");
		return NULL;
	}
	GObject *obj = g_initable_new(dtk_tls_server_connection_get_type(), NULL, error,
				      "base-io-stream", base_io_stream,
				      "certificate", certificate, NULL);
	return (GIOStream *)obj;
}

static gboolean dtk_tls_conn_initable_init(GInitable *initable, GCancellable *cancellable,
					   GError **error)
{
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(G_TLS_CONNECTION(initable));
	if (!priv || !priv->base_stream) {
		dtk_tls_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				  "TLS connection requires a base-io-stream");
		return FALSE;
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GTlsBackend                                                        */
/* ------------------------------------------------------------------ */

typedef struct _DTKTlsBackend DTKTlsBackend;
typedef struct _DTKTlsBackendClass DTKTlsBackendClass;
struct _DTKTlsBackend {
	GObject parent_instance;
	GTlsDatabase *db;
};
struct _DTKTlsBackendClass { GObjectClass parent_class; };

static GType dtk_tls_client_impl_type(void)
{
	return dtk_tls_client_connection_get_type();
}
static GType dtk_tls_server_impl_type(void)
{
	return dtk_tls_server_connection_get_type();
}

static void dtk_tls_backend_iface_init(GTlsBackendInterface *iface);
G_DEFINE_TYPE_WITH_CODE(DTKTlsBackend, dtk_tls_backend, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_TLS_BACKEND, dtk_tls_backend_iface_init))

static void dtk_tls_backend_finalize(GObject *object)
{
	DTKTlsBackend *self = (DTKTlsBackend *)object;
	g_clear_object(&self->db);
	G_OBJECT_CLASS(dtk_tls_backend_parent_class)->finalize(object);
}
static void dtk_tls_backend_class_init(DTKTlsBackendClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = dtk_tls_backend_finalize;
}
static void dtk_tls_backend_init(DTKTlsBackend *self)
{
	self->db = NULL;
	dtk_tls_global_init_once();
}

static gboolean dtk_tls_backend_supports_tls(GTlsBackend *backend)
{
	(void)backend;
	return TRUE;
}
static GType dtk_tls_backend_get_cert(void) { return G_TYPE_TLS_CERTIFICATE; }
static GType dtk_tls_backend_get_client(void) { return dtk_tls_client_impl_type(); }
static GType dtk_tls_backend_get_server(void) { return dtk_tls_server_impl_type(); }
static GType dtk_tls_backend_get_file_db(void) { return dtk_tls_file_database_get_type(); }
static GTlsDatabase *dtk_tls_backend_get_default_db(GTlsBackend *backend)
{
	DTKTlsBackend *self = (DTKTlsBackend *)backend;
	if (!self)
		return NULL;
	if (!self->db) {
		self->db = g_object_new(G_TYPE_TLS_DATABASE, NULL);
		DTKTlsDatabasePriv *dpriv = dtk_tls_db_priv(self->db);
		if (dpriv)
			dpriv->system_trust = TRUE;
	}
	return g_object_ref(self->db);
}
static gboolean dtk_tls_backend_supports_dtls(GTlsBackend *b) { (void)b; return FALSE; }
static GType dtk_tls_backend_get_dtls_client(void) { return 0; }
static GType dtk_tls_backend_get_dtls_server(void) { return 0; }

static void dtk_tls_backend_iface_init(GTlsBackendInterface *iface)
{
	iface->supports_tls = dtk_tls_backend_supports_tls;
	iface->get_certificate_type = dtk_tls_backend_get_cert;
	iface->get_client_connection_type = dtk_tls_backend_get_client;
	iface->get_server_connection_type = dtk_tls_backend_get_server;
	iface->get_file_database_type = dtk_tls_backend_get_file_db;
	iface->get_default_database = dtk_tls_backend_get_default_db;
	iface->supports_dtls = dtk_tls_backend_supports_dtls;
	iface->get_dtls_client_connection_type = dtk_tls_backend_get_dtls_client;
	iface->get_dtls_server_connection_type = dtk_tls_backend_get_dtls_server;
}

static void g_tls_backend_default_init(GTlsBackendInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GTlsBackend, g_tls_backend, G_TYPE_OBJECT)

static gpointer dtk_tls_backend_singleton;
static GMutex dtk_tls_backend_lock;

GTlsBackend *g_tls_backend_get_default(void)
{
	if (g_once_init_enter_pointer(&dtk_tls_backend_singleton)) {
		g_mutex_lock(&dtk_tls_backend_lock);
		DTKTlsBackend *b = g_object_new(dtk_tls_backend_get_type(), NULL);
		g_mutex_unlock(&dtk_tls_backend_lock);
		g_once_init_leave_pointer(&dtk_tls_backend_singleton, b);
	}
	return (GTlsBackend *)dtk_tls_backend_singleton;
}

GTlsDatabase *g_tls_backend_get_default_database(GTlsBackend *backend)
{
	if (!backend)
		return NULL;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	if (iface && iface->get_default_database)
		return iface->get_default_database(backend);
	return NULL;
}

void g_tls_backend_set_default_database(GTlsBackend *backend, GTlsDatabase *database)
{
	DTKTlsBackend *self = (DTKTlsBackend *)backend;
	if (!self)
		return;
	if (database)
		g_object_ref(database);
	g_clear_object(&self->db);
	self->db = database;
}

gboolean g_tls_backend_supports_tls(GTlsBackend *backend)
{
	if (!backend)
		return FALSE;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	return iface && iface->supports_tls ? iface->supports_tls(backend) : FALSE;
}
gboolean g_tls_backend_supports_dtls(GTlsBackend *backend)
{
	if (!backend)
		return FALSE;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	return iface && iface->supports_dtls ? iface->supports_dtls(backend) : FALSE;
}
GType g_tls_backend_get_certificate_type(GTlsBackend *backend)
{
	if (!backend)
		return G_TYPE_INVALID;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	return iface && iface->get_certificate_type ? iface->get_certificate_type() : G_TYPE_INVALID;
}
GType g_tls_backend_get_client_connection_type(GTlsBackend *backend)
{
	if (!backend)
		return G_TYPE_INVALID;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	return iface && iface->get_client_connection_type ? iface->get_client_connection_type() :
							    dtk_tls_client_impl_type();
}
GType g_tls_backend_get_server_connection_type(GTlsBackend *backend)
{
	if (!backend)
		return G_TYPE_INVALID;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	return iface && iface->get_server_connection_type ? iface->get_server_connection_type() :
							    dtk_tls_server_impl_type();
}
GType g_tls_backend_get_file_database_type(GTlsBackend *backend)
{
	if (!backend)
		return G_TYPE_INVALID;
	GTlsBackendInterface *iface = G_TLS_BACKEND_GET_INTERFACE(backend);
	return iface && iface->get_file_database_type ? iface->get_file_database_type() :
							G_TYPE_INVALID;
}

static GTlsCertificateFlags dtk_tls_certificate_verify_vfunc(GTlsCertificate *cert,
							     GSocketConnectable *identity,
							     GTlsCertificate *trusted_ca)
{
	DTKTlsCertificatePriv *priv = dtk_tls_cert_priv(cert);
	if (!priv || priv->n_crts == 0)
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	GTlsDatabase *db = NULL;
	if (trusted_ca) {
		DTKTlsCertificatePriv *tp = dtk_tls_cert_priv(trusted_ca);
		if (!tp || tp->n_crts == 0)
			return G_TLS_CERTIFICATE_GENERIC_ERROR;
		/* Build a temporary database from the trusted cert PEM. */
		gchar *pem = dtk_tls_cert_export_pem(tp);
		if (!pem)
			return G_TLS_CERTIFICATE_GENERIC_ERROR;
		db = g_object_new(G_TYPE_TLS_DATABASE, NULL);
		dtk_tls_db_priv(db)->anchors_pem = pem;
		dtk_tls_db_priv(db)->anchors_len = strlen(pem);
	} else {
		db = g_tls_backend_get_default_database(g_tls_backend_get_default());
	}
	GError *err = NULL;
	GTlsCertificateFlags flags = g_tls_database_verify_chain(db, cert,
		G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER, identity, NULL, 0, NULL, &err);
	if (err)
		g_error_free(err);
	g_object_unref(db);
	return flags;
}

GTlsCertificateFlags g_tls_certificate_verify(GTlsCertificate *cert, GSocketConnectable *identity,
					      GTlsCertificate *trusted_ca)
{
	if (!cert || !G_IS_TLS_CERTIFICATE(cert))
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	GTlsCertificateClass *klass = G_TLS_CERTIFICATE_GET_CLASS(cert);
	if (klass && klass->verify)
		return klass->verify(cert, identity, trusted_ca);
	return G_TLS_CERTIFICATE_GENERIC_ERROR;
}
