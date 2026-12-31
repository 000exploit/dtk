/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO extra core: GIO enum types, GInitable and no-backend TLS stubs.
 */
#include "gio-private.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

GType dtk_tls_client_connection_get_type(void);
GType dtk_tls_server_connection_get_type(void);
GType dtk_tls_backend_get_type(void);

/* ------------------------------------------------------------------ */
/* Enum/flags types used by libsoup                                     */
/* ------------------------------------------------------------------ */

static const GEnumValue dtk_conv_result_values[] = {
	{ G_CONVERTER_ERROR, "G_CONVERTER_ERROR", "error" },
	{ G_CONVERTER_CONVERTED, "G_CONVERTER_CONVERTED", "converted" },
	{ G_CONVERTER_FINISHED, "G_CONVERTER_FINISHED", "finished" },
	{ G_CONVERTER_FLUSHED, "G_CONVERTER_FLUSHED", "flushed" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_conv_flags_values[] = {
	{ G_CONVERTER_NO_FLAGS, "G_CONVERTER_NO_FLAGS", "none" },
	{ G_CONVERTER_INPUT_AT_END, "G_CONVERTER_INPUT_AT_END", "input-at-end" },
	{ G_CONVERTER_FLUSH, "G_CONVERTER_FLUSH", "flush" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_zlib_format_values[] = {
	{ G_ZLIB_COMPRESSOR_FORMAT_ZLIB, "G_ZLIB_COMPRESSOR_FORMAT_ZLIB", "zlib" },
	{ G_ZLIB_COMPRESSOR_FORMAT_GZIP, "G_ZLIB_COMPRESSOR_FORMAT_GZIP", "gzip" },
	{ G_ZLIB_COMPRESSOR_FORMAT_RAW, "G_ZLIB_COMPRESSOR_FORMAT_RAW", "raw" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_socket_family_values[] = {
	{ G_SOCKET_FAMILY_INVALID, "G_SOCKET_FAMILY_INVALID", "invalid" },
	{ G_SOCKET_FAMILY_UNIX, "G_SOCKET_FAMILY_UNIX", "unix" },
	{ G_SOCKET_FAMILY_IPV4, "G_SOCKET_FAMILY_IPV4", "ipv4" },
	{ G_SOCKET_FAMILY_IPV6, "G_SOCKET_FAMILY_IPV6", "ipv6" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_socket_type_values[] = {
	{ G_SOCKET_TYPE_INVALID, "G_SOCKET_TYPE_INVALID", "invalid" },
	{ G_SOCKET_TYPE_STREAM, "G_SOCKET_TYPE_STREAM", "stream" },
	{ G_SOCKET_TYPE_DATAGRAM, "G_SOCKET_TYPE_DATAGRAM", "datagram" },
	{ G_SOCKET_TYPE_SEQPACKET, "G_SOCKET_TYPE_SEQPACKET", "seqpacket" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_socket_protocol_values[] = {
	{ G_SOCKET_PROTOCOL_UNKNOWN, "G_SOCKET_PROTOCOL_UNKNOWN", "unknown" },
	{ G_SOCKET_PROTOCOL_DEFAULT, "G_SOCKET_PROTOCOL_DEFAULT", "default" },
	{ G_SOCKET_PROTOCOL_TCP, "G_SOCKET_PROTOCOL_TCP", "tcp" },
	{ G_SOCKET_PROTOCOL_UDP, "G_SOCKET_PROTOCOL_UDP", "udp" },
	{ G_SOCKET_PROTOCOL_SCTP, "G_SOCKET_PROTOCOL_SCTP", "sctp" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_socket_msg_flags_values[] = {
	{ G_SOCKET_MSG_NONE, "G_SOCKET_MSG_NONE", "none" },
	{ G_SOCKET_MSG_OOB, "G_SOCKET_MSG_OOB", "oob" },
	{ G_SOCKET_MSG_PEEK, "G_SOCKET_MSG_PEEK", "peek" },
	{ G_SOCKET_MSG_DONTROUTE, "G_SOCKET_MSG_DONTROUTE", "dontroute" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_socket_connect_flags_values[] = {
	{ G_SOCKET_CONNECT_DEFAULT, "G_SOCKET_CONNECT_DEFAULT", "default" },
	{ G_SOCKET_CONNECT_NOSIGNAL, "G_SOCKET_CONNECT_NOSIGNAL", "nosignal" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_socket_client_event_values[] = {
	{ G_SOCKET_CLIENT_RESOLVING, "G_SOCKET_CLIENT_RESOLVING", "resolving" },
	{ G_SOCKET_CLIENT_RESOLVED, "G_SOCKET_CLIENT_RESOLVED", "resolved" },
	{ G_SOCKET_CLIENT_CONNECTING, "G_SOCKET_CLIENT_CONNECTING", "connecting" },
	{ G_SOCKET_CLIENT_CONNECTED, "G_SOCKET_CLIENT_CONNECTED", "connected" },
	{ G_SOCKET_CLIENT_PROXY_NEGOTIATING, "G_SOCKET_CLIENT_PROXY_NEGOTIATING", "proxy-negotiating" },
	{ G_SOCKET_CLIENT_PROXY_NEGOTIATED, "G_SOCKET_CLIENT_PROXY_NEGOTIATED", "proxy-negotiated" },
	{ G_SOCKET_CLIENT_TLS_HANDSHAKING, "G_SOCKET_CLIENT_TLS_HANDSHAKING", "tls-handshaking" },
	{ G_SOCKET_CLIENT_TLS_HANDSHAKED, "G_SOCKET_CLIENT_TLS_HANDSHAKED", "tls-handshaked" },
	{ G_SOCKET_CLIENT_COMPLETE, "G_SOCKET_CLIENT_COMPLETE", "complete" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_tls_error_values[] = {
	{ G_TLS_ERROR_UNAVAILABLE, "G_TLS_ERROR_UNAVAILABLE", "unavailable" },
	{ G_TLS_ERROR_MISC, "G_TLS_ERROR_MISC", "misc" },
	{ G_TLS_ERROR_BAD_CERTIFICATE, "G_TLS_ERROR_BAD_CERTIFICATE", "bad-certificate" },
	{ G_TLS_ERROR_NOT_TLS, "G_TLS_ERROR_NOT_TLS", "not-tls" },
	{ G_TLS_ERROR_HANDSHAKE, "G_TLS_ERROR_HANDSHAKE", "handshake" },
	{ G_TLS_ERROR_CERTIFICATE_REQUIRED, "G_TLS_ERROR_CERTIFICATE_REQUIRED", "certificate-required" },
	{ G_TLS_ERROR_EOF, "G_TLS_ERROR_EOF", "eof" },
	{ G_TLS_ERROR_INAPPROPRIATE_FALLBACK, "G_TLS_ERROR_INAPPROPRIATE_FALLBACK", "inappropriate-fallback" },
	{ G_TLS_ERROR_BAD_CERTIFICATE_PASSWORD, "G_TLS_ERROR_BAD_CERTIFICATE_PASSWORD", "bad-certificate-password" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_tls_cert_flags_values[] = {
	{ G_TLS_CERTIFICATE_NO_FLAGS, "G_TLS_CERTIFICATE_NO_FLAGS", "none" },
	{ G_TLS_CERTIFICATE_UNKNOWN_CA, "G_TLS_CERTIFICATE_UNKNOWN_CA", "unknown-ca" },
	{ G_TLS_CERTIFICATE_BAD_IDENTITY, "G_TLS_CERTIFICATE_BAD_IDENTITY", "bad-identity" },
	{ G_TLS_CERTIFICATE_NOT_ACTIVATED, "G_TLS_CERTIFICATE_NOT_ACTIVATED", "not-activated" },
	{ G_TLS_CERTIFICATE_EXPIRED, "G_TLS_CERTIFICATE_EXPIRED", "expired" },
	{ G_TLS_CERTIFICATE_REVOKED, "G_TLS_CERTIFICATE_REVOKED", "revoked" },
	{ G_TLS_CERTIFICATE_INSECURE, "G_TLS_CERTIFICATE_INSECURE", "insecure" },
	{ G_TLS_CERTIFICATE_GENERIC_ERROR, "G_TLS_CERTIFICATE_GENERIC_ERROR", "generic-error" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_tls_auth_mode_values[] = {
	{ G_TLS_AUTHENTICATION_NONE, "G_TLS_AUTHENTICATION_NONE", "none" },
	{ G_TLS_AUTHENTICATION_REQUESTED, "G_TLS_AUTHENTICATION_REQUESTED", "requested" },
	{ G_TLS_AUTHENTICATION_REQUIRED, "G_TLS_AUTHENTICATION_REQUIRED", "required" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_tls_rehandshake_mode_values[] = {
	{ G_TLS_REHANDSHAKE_NEVER, "G_TLS_REHANDSHAKE_NEVER", "never" },
	{ G_TLS_REHANDSHAKE_SAFELY, "G_TLS_REHANDSHAKE_SAFELY", "safely" },
	{ G_TLS_REHANDSHAKE_UNSAFELY, "G_TLS_REHANDSHAKE_UNSAFELY", "unsafely" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_tls_password_flags_values[] = {
	{ G_TLS_PASSWORD_NONE, "G_TLS_PASSWORD_NONE", "none" },
	{ G_TLS_PASSWORD_RETRY, "G_TLS_PASSWORD_RETRY", "retry" },
	{ G_TLS_PASSWORD_MANY_TRIES, "G_TLS_PASSWORD_MANY_TRIES", "many-tries" },
	{ G_TLS_PASSWORD_FINAL_TRY, "G_TLS_PASSWORD_FINAL_TRY", "final-try" },
	{ G_TLS_PASSWORD_PKCS11_USER, "G_TLS_PASSWORD_PKCS11_USER", "pkcs11-user" },
	{ G_TLS_PASSWORD_PKCS11_SECURITY_OFFICER, "G_TLS_PASSWORD_PKCS11_SECURITY_OFFICER", "pkcs11-security-officer" },
	{ G_TLS_PASSWORD_PKCS11_CONTEXT_SPECIFIC, "G_TLS_PASSWORD_PKCS11_CONTEXT_SPECIFIC", "pkcs11-context-specific" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_tls_interaction_result_values[] = {
	{ G_TLS_INTERACTION_UNHANDLED, "G_TLS_INTERACTION_UNHANDLED", "unhandled" },
	{ G_TLS_INTERACTION_HANDLED, "G_TLS_INTERACTION_HANDLED", "handled" },
	{ G_TLS_INTERACTION_FAILED, "G_TLS_INTERACTION_FAILED", "failed" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_tls_protocol_version_values[] = {
	{ G_TLS_PROTOCOL_VERSION_UNKNOWN, "G_TLS_PROTOCOL_VERSION_UNKNOWN", "unknown" },
	{ G_TLS_PROTOCOL_VERSION_SSL_3_0, "G_TLS_PROTOCOL_VERSION_SSL_3_0", "ssl-3-0" },
	{ G_TLS_PROTOCOL_VERSION_TLS_1_0, "G_TLS_PROTOCOL_VERSION_TLS_1_0", "tls-1-0" },
	{ G_TLS_PROTOCOL_VERSION_TLS_1_1, "G_TLS_PROTOCOL_VERSION_TLS_1_1", "tls-1-1" },
	{ G_TLS_PROTOCOL_VERSION_TLS_1_2, "G_TLS_PROTOCOL_VERSION_TLS_1_2", "tls-1-2" },
	{ G_TLS_PROTOCOL_VERSION_TLS_1_3, "G_TLS_PROTOCOL_VERSION_TLS_1_3", "tls-1-3" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_tls_cert_request_flags_values[] = {
	{ G_TLS_CERTIFICATE_REQUEST_NONE, "G_TLS_CERTIFICATE_REQUEST_NONE", "none" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_resolver_record_values[] = {
	{ G_RESOLVER_RECORD_SRV, "G_RESOLVER_RECORD_SRV", "srv" },
	{ G_RESOLVER_RECORD_MX, "G_RESOLVER_RECORD_MX", "mx" },
	{ G_RESOLVER_RECORD_TXT, "G_RESOLVER_RECORD_TXT", "txt" },
	{ G_RESOLVER_RECORD_SOA, "G_RESOLVER_RECORD_SOA", "soa" },
	{ G_RESOLVER_RECORD_NS, "G_RESOLVER_RECORD_NS", "ns" },
	{ 0, NULL, NULL }
};
/* Enum/flags g_types for GIO types; values live in the GObject registry. */
#define DTK_ENUM_GETTER(fn, name, register_fn, vals) \
GType fn(void) \
{ \
	static gsize id = 0; \
	if (g_once_init_enter(&id)) \
		g_once_init_leave(&id, register_fn((name), (vals))); \
	return (GType)id; \
}

DTK_ENUM_GETTER(g_converter_flags_get_type, "GConverterFlags", g_flags_register_static, dtk_conv_flags_values)
DTK_ENUM_GETTER(g_converter_result_get_type, "GConverterResult", g_enum_register_static, dtk_conv_result_values)
DTK_ENUM_GETTER(g_zlib_compressor_format_get_type, "GZlibCompressorFormat", g_enum_register_static, dtk_zlib_format_values)
DTK_ENUM_GETTER(g_socket_client_event_get_type, "GSocketClientEvent", g_enum_register_static, dtk_socket_client_event_values)
DTK_ENUM_GETTER(g_socket_family_get_type, "GSocketFamily", g_enum_register_static, dtk_socket_family_values)
DTK_ENUM_GETTER(g_socket_type_get_type, "GSocketType", g_enum_register_static, dtk_socket_type_values)
DTK_ENUM_GETTER(g_socket_protocol_get_type, "GSocketProtocol", g_enum_register_static, dtk_socket_protocol_values)
DTK_ENUM_GETTER(g_socket_msg_flags_get_type, "GSocketMsgFlags", g_flags_register_static, dtk_socket_msg_flags_values)
DTK_ENUM_GETTER(g_socket_connect_flags_get_type, "GSocketConnectFlags", g_flags_register_static, dtk_socket_connect_flags_values)
DTK_ENUM_GETTER(g_tls_error_get_type, "GTlsError", g_enum_register_static, dtk_tls_error_values)
DTK_ENUM_GETTER(g_tls_certificate_flags_get_type, "GTlsCertificateFlags", g_flags_register_static, dtk_tls_cert_flags_values)
DTK_ENUM_GETTER(g_tls_authentication_mode_get_type, "GTlsAuthenticationMode", g_enum_register_static, dtk_tls_auth_mode_values)
DTK_ENUM_GETTER(g_tls_rehandshake_mode_get_type, "GTlsRehandshakeMode", g_enum_register_static, dtk_tls_rehandshake_mode_values)
DTK_ENUM_GETTER(g_tls_password_flags_get_type, "GTlsPasswordFlags", g_flags_register_static, dtk_tls_password_flags_values)
DTK_ENUM_GETTER(g_tls_interaction_result_get_type, "GTlsInteractionResult", g_enum_register_static, dtk_tls_interaction_result_values)
DTK_ENUM_GETTER(g_tls_protocol_version_get_type, "GTlsProtocolVersion", g_enum_register_static, dtk_tls_protocol_version_values)
DTK_ENUM_GETTER(g_tls_certificate_request_flags_get_type, "GTlsCertificateRequestFlags", g_flags_register_static, dtk_tls_cert_request_flags_values)
DTK_ENUM_GETTER(g_resolver_record_type_get_type, "GResolverRecordType", g_enum_register_static, dtk_resolver_record_values)
static const GFlagsValue dtk_subprocess_flags_values[] = {
	{ G_SUBPROCESS_FLAGS_NONE, "G_SUBPROCESS_FLAGS_NONE", "none" },
	{ G_SUBPROCESS_FLAGS_STDIN_PIPE, "G_SUBPROCESS_FLAGS_STDIN_PIPE", "stdin-pipe" },
	{ G_SUBPROCESS_FLAGS_STDIN_INHERIT, "G_SUBPROCESS_FLAGS_STDIN_INHERIT", "stdin-inherit" },
	{ G_SUBPROCESS_FLAGS_STDOUT_PIPE, "G_SUBPROCESS_FLAGS_STDOUT_PIPE", "stdout-pipe" },
	{ G_SUBPROCESS_FLAGS_STDOUT_SILENCE, "G_SUBPROCESS_FLAGS_STDOUT_SILENCE", "stdout-silence" },
	{ G_SUBPROCESS_FLAGS_STDERR_PIPE, "G_SUBPROCESS_FLAGS_STDERR_PIPE", "stderr-pipe" },
	{ G_SUBPROCESS_FLAGS_STDERR_SILENCE, "G_SUBPROCESS_FLAGS_STDERR_SILENCE", "stderr-silence" },
	{ G_SUBPROCESS_FLAGS_STDERR_MERGE, "G_SUBPROCESS_FLAGS_STDERR_MERGE", "stderr-merge" },
	{ G_SUBPROCESS_FLAGS_INHERIT_FDS, "G_SUBPROCESS_FLAGS_INHERIT_FDS", "inherit-fds" },
	{ G_SUBPROCESS_FLAGS_SEARCH_PATH_FROM_ENVP, "G_SUBPROCESS_FLAGS_SEARCH_PATH_FROM_ENVP", "search-path-from-envp" },
	{ 0, NULL, NULL }
};
static const GFlagsValue dtk_io_condition_values[] = {
	{ G_IO_IN, "G_IO_IN", "in" },
	{ G_IO_PRI, "G_IO_PRI", "pri" },
	{ G_IO_OUT, "G_IO_OUT", "out" },
	{ G_IO_ERR, "G_IO_ERR", "err" },
	{ G_IO_HUP, "G_IO_HUP", "hup" },
	{ G_IO_NVAL, "G_IO_NVAL", "nval" },
	{ 0, NULL, NULL }
};
static const GEnumValue dtk_file_type_values[] = {
	{ G_FILE_TYPE_UNKNOWN, "G_FILE_TYPE_UNKNOWN", "unknown" },
	{ G_FILE_TYPE_REGULAR, "G_FILE_TYPE_REGULAR", "regular" },
	{ G_FILE_TYPE_DIRECTORY, "G_FILE_TYPE_DIRECTORY", "directory" },
	{ G_FILE_TYPE_SYMBOLIC_LINK, "G_FILE_TYPE_SYMBOLIC_LINK", "symbolic-link" },
	{ G_FILE_TYPE_SPECIAL, "G_FILE_TYPE_SPECIAL", "special" },
	{ G_FILE_TYPE_SHORTCUT, "G_FILE_TYPE_SHORTCUT", "shortcut" },
	{ G_FILE_TYPE_MOUNTABLE, "G_FILE_TYPE_MOUNTABLE", "mountable" },
	{ 0, NULL, NULL }
};
DTK_ENUM_GETTER(g_file_type_get_type, "GFileType", g_enum_register_static, dtk_file_type_values)
DTK_ENUM_GETTER(g_io_condition_get_type, "GIOCondition", g_flags_register_static, dtk_io_condition_values)
DTK_ENUM_GETTER(g_subprocess_flags_get_type, "GSubprocessFlags", g_flags_register_static, dtk_subprocess_flags_values)


/* ------------------------------------------------------------------ */
/* GInitable                                                            */
/* ------------------------------------------------------------------ */

static void g_initable_default_init(GInitableIface *iface)
{
	(void)iface;
}

G_DEFINE_INTERFACE(GInitable, g_initable, G_TYPE_OBJECT)

gboolean g_initable_init(GInitable *initable, GCancellable *cancellable, GError **error)
{
	if (!initable) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "initable is NULL");
		return FALSE;
	}
	GInitableIface *iface = G_INITABLE_GET_IFACE(initable);
	if (!iface || !iface->init) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Object does not implement GInitable::init");
		return FALSE;
	}
	return iface->init(initable, cancellable, error);
}

gpointer g_initable_new(GType object_type, GCancellable *cancellable, GError **error,
			const gchar *first_property_name, ...)
{
	va_list ap;
	va_start(ap, first_property_name);
	GObject *object = g_initable_new_valist(object_type, first_property_name, ap,
						cancellable, error);
	va_end(ap);
	return object;
}

GObject *g_initable_new_valist(GType object_type, const gchar *first_property_name,
			       va_list var_args, GCancellable *cancellable, GError **error)
{
	GObject *object = g_object_new_valist(object_type, first_property_name, var_args);
	if (!object)
		return NULL;
	if (!G_IS_INITABLE(object)) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "Object type '%s' is not GInitable", g_type_name(object_type));
		g_object_unref(object);
		return NULL;
	}
	if (!g_initable_init(G_INITABLE(object), cancellable, error)) {
		g_object_unref(object);
		return NULL;
	}
	return object;
}

/* ------------------------------------------------------------------ */
/* GAsyncInitable                                                       */
/* ------------------------------------------------------------------ */

typedef GAsyncInitableIface GAsyncInitableInterface;

static void g_async_initable_real_init_async(GAsyncInitable *initable, int io_priority,
					     GCancellable *cancellable,
					     GAsyncReadyCallback callback,
					     gpointer user_data);
static gboolean g_async_initable_real_init_finish(GAsyncInitable *initable,
						  GAsyncResult *res, GError **error);

static void g_async_initable_default_init(GAsyncInitableIface *iface)
{
	iface->init_async = g_async_initable_real_init_async;
	iface->init_finish = g_async_initable_real_init_finish;
}

G_DEFINE_INTERFACE(GAsyncInitable, g_async_initable, G_TYPE_OBJECT)

static void dtk_async_initable_init_thread(GTask *task, gpointer source_object,
					   gpointer task_data, GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	if (g_initable_init(G_INITABLE(source_object), cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

static void g_async_initable_real_init_async(GAsyncInitable *initable, int io_priority,
					     GCancellable *cancellable,
					     GAsyncReadyCallback callback,
					     gpointer user_data)
{
	if (!G_IS_INITABLE(initable)) {
		g_task_report_new_error(initable, callback, user_data,
					g_async_initable_real_init_async,
					G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					"Object does not implement GInitable");
		return;
	}
	GTask *task = g_task_new(initable, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_async_initable_real_init_async);
	g_task_set_priority(task, io_priority);
	g_task_run_in_thread(task, dtk_async_initable_init_thread);
	g_object_unref(task);
}

static gboolean g_async_initable_real_init_finish(GAsyncInitable *initable,
						  GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, initable)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	return g_task_propagate_boolean(G_TASK(res), error);
}

void g_async_initable_init_async(GAsyncInitable *initable, int io_priority,
				 GCancellable *cancellable,
				 GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(G_IS_ASYNC_INITABLE(initable));
	GAsyncInitableIface *iface = G_ASYNC_INITABLE_GET_IFACE(initable);
	g_return_if_fail(iface && iface->init_async);
	iface->init_async(initable, io_priority, cancellable, callback, user_data);
}

gboolean g_async_initable_init_finish(GAsyncInitable *initable, GAsyncResult *res,
				      GError **error)
{
	g_return_val_if_fail(G_IS_ASYNC_INITABLE(initable), FALSE);
	g_return_val_if_fail(G_IS_ASYNC_RESULT(res), FALSE);
	if (g_async_result_legacy_propagate_error(res, error))
		return FALSE;
	GAsyncInitableIface *iface = G_ASYNC_INITABLE_GET_IFACE(initable);
	g_return_val_if_fail(iface && iface->init_finish, FALSE);
	return iface->init_finish(initable, res, error);
}

void g_async_initable_new_valist_async(GType object_type,
				       const gchar *first_property_name,
				       va_list var_args, int io_priority,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	if (!g_type_is_a(object_type, G_TYPE_ASYNC_INITABLE)) {
		g_task_report_new_error(NULL, callback, user_data,
					g_async_initable_new_valist_async,
					G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					"Object type '%s' does not implement GAsyncInitable",
					g_type_name(object_type));
		return;
	}
	GObject *obj = g_object_new_valist(object_type, first_property_name, var_args);
	if (!obj) {
		if (callback)
			callback(NULL, NULL, user_data);
		return;
	}
	g_async_initable_init_async(G_ASYNC_INITABLE(obj), io_priority, cancellable,
				    callback, user_data);
	g_object_unref(obj);
}

void g_async_initable_new_async(GType object_type, int io_priority,
				GCancellable *cancellable, GAsyncReadyCallback callback,
				gpointer user_data, const gchar *first_property_name, ...)
{
	va_list ap;
	va_start(ap, first_property_name);
	g_async_initable_new_valist_async(object_type, first_property_name, ap,
					  io_priority, cancellable, callback, user_data);
	va_end(ap);
}

GObject *g_async_initable_new_finish(GAsyncInitable *initable, GAsyncResult *res,
				     GError **error)
{
	if (g_async_initable_init_finish(initable, res, error))
		return g_object_ref(G_OBJECT(initable));
	return NULL;
}

#ifndef DTK_ENABLE_TLS
/* ------------------------------------------------------------------ */
/* TLS stubs                                                            */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-tls-error-quark, g_tls_error)
G_DEFINE_QUARK(g-tls-channel-binding-error-quark, g_tls_channel_binding_error)

/* --- GTlsPassword --- */
typedef struct {
	GTlsPasswordFlags flags;
	gchar *description;
	gchar *warning;
	guchar *value;
	gsize length;
	GDestroyNotify destroy;
} DTKTlsPasswordPriv;

G_DEFINE_TYPE(GTlsPassword, g_tls_password, G_TYPE_OBJECT)

static void g_tls_password_finalize(GObject *object)
{
	GTlsPassword *self = (GTlsPassword *)object;
	DTKTlsPasswordPriv *priv = self->priv;
	if (priv) {
		if (priv->value && priv->destroy)
			priv->destroy(priv->value);
		g_free(priv->description);
		g_free(priv->warning);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_tls_password_parent_class)->finalize(object);
}

static void g_tls_password_set_property(GObject *object, guint id, const GValue *value, GParamSpec *pspec)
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

static void g_tls_password_get_property(GObject *object, guint id, GValue *value, GParamSpec *pspec)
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

static void g_tls_password_class_init(GTlsPasswordClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_tls_password_finalize;
	oc->set_property = g_tls_password_set_property;
	oc->get_property = g_tls_password_get_property;
	g_object_class_install_property(oc, 1, g_param_spec_flags("flags", "Flags", "Flags",
		G_TYPE_TLS_PASSWORD_FLAGS, G_TLS_PASSWORD_NONE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_string("description", "Description", "Description",
		NULL, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 3, g_param_spec_string("warning", "Warning", "Warning",
		NULL, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void g_tls_password_init(GTlsPassword *self)
{
	self->priv = g_new0(DTKTlsPasswordPriv, 1);
}

GTlsPassword *g_tls_password_new(GTlsPasswordFlags flags, const gchar *description)
{
	GTlsPassword *p = g_object_new(G_TYPE_TLS_PASSWORD, NULL);
	DTKTlsPasswordPriv *priv = p->priv;
	priv->flags = flags;
	priv->description = g_strdup(description);
	return p;
}

const guchar *g_tls_password_get_value(GTlsPassword *password, gsize *length)
{
	if (!password || !password->priv) {
		if (length) *length = 0;
		return NULL;
	}
	DTKTlsPasswordPriv *priv = password->priv;
	if (length) *length = priv->length;
	return priv->value;
}

void g_tls_password_set_value_full(GTlsPassword *password, guchar *value, gssize length,
				   GDestroyNotify destroy)
{
	if (!password || !password->priv)
		return;
	DTKTlsPasswordPriv *priv = password->priv;
	if (priv->value && priv->destroy)
		priv->destroy(priv->value);
	if (value && length < 0)
		length = (gssize)strlen((const gchar *)value);
	if (value && !destroy) {
		gsize len = length < 0 ? 0 : (gsize)length;
		priv->value = g_memdup2(value, len);
		priv->length = len;
		if (priv->value)
			priv->destroy = g_free;
		else
			priv->destroy = NULL;
	} else {
		priv->value = value;
		priv->length = length < 0 ? 0 : (gsize)length;
		priv->destroy = destroy;
	}
}

void g_tls_password_set_value(GTlsPassword *password, const guchar *value, gssize length)
{
	g_tls_password_set_value_full(password, (guchar *)(guintptr)value, length, NULL);
}

GTlsPasswordFlags g_tls_password_get_flags(GTlsPassword *password)
{
	return password && password->priv ? ((DTKTlsPasswordPriv *)password->priv)->flags :
					    G_TLS_PASSWORD_NONE;
}

void g_tls_password_set_flags(GTlsPassword *password, GTlsPasswordFlags flags)
{
	if (password && password->priv)
		((DTKTlsPasswordPriv *)password->priv)->flags = flags;
}

const gchar *g_tls_password_get_description(GTlsPassword *password)
{
	return password && password->priv ? ((DTKTlsPasswordPriv *)password->priv)->description : NULL;
}

void g_tls_password_set_description(GTlsPassword *password, const gchar *description)
{
	if (!password || !password->priv)
		return;
	DTKTlsPasswordPriv *priv = password->priv;
	g_free(priv->description);
	priv->description = g_strdup(description);
}

const gchar *g_tls_password_get_warning(GTlsPassword *password)
{
	return password && password->priv ? ((DTKTlsPasswordPriv *)password->priv)->warning : NULL;
}

void g_tls_password_set_warning(GTlsPassword *password, const gchar *warning)
{
	if (!password || !password->priv)
		return;
	DTKTlsPasswordPriv *priv = password->priv;
	g_free(priv->warning);
	priv->warning = g_strdup(warning);
}

/* --- GTlsCertificate --- */
G_DEFINE_TYPE(GTlsCertificate, g_tls_certificate, G_TYPE_OBJECT)
static void g_tls_certificate_class_init(GTlsCertificateClass *klass) { (void)klass; }
static void g_tls_certificate_init(GTlsCertificate *self) { self->priv = NULL; }

GTlsCertificate *g_tls_certificate_new_from_pem(const gchar *data, gssize length, GError **error)
{
	(void)data; (void)length;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				    "TLS support is not available in DTK");
	return NULL;
}
GTlsCertificate *g_tls_certificate_new_from_file(const gchar *file, GError **error)
{
	(void)file;
	return g_tls_certificate_new_from_pem(NULL, 0, error);
}
GTlsCertificate *g_tls_certificate_new_from_files(const gchar *cert_file, const gchar *key_file,
						  GError **error)
{
	(void)cert_file; (void)key_file;
	return g_tls_certificate_new_from_pem(NULL, 0, error);
}
GTlsCertificate *g_tls_certificate_new_from_pkcs12(const guint8 *data, gsize length,
						   const gchar *password, GError **error)
{
	(void)data; (void)length; (void)password;
	return g_tls_certificate_new_from_pem(NULL, 0, error);
}
GList *g_tls_certificate_list_new_from_file(const gchar *file, GError **error)
{
	(void)file;
	g_tls_certificate_new_from_pem(NULL, 0, error);
	return NULL;
}
GTlsCertificate *g_tls_certificate_get_issuer(GTlsCertificate *cert) { (void)cert; return NULL; }
GTlsCertificateFlags g_tls_certificate_verify(GTlsCertificate *cert, GSocketConnectable *identity,
					      GTlsCertificate *trusted_ca)
{
	(void)identity; (void)trusted_ca;
	if (!cert)
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	GTlsCertificateClass *klass = G_TLS_CERTIFICATE_GET_CLASS(cert);
	if (klass && klass->verify)
		return klass->verify(cert, identity, trusted_ca);
	return G_TLS_CERTIFICATE_GENERIC_ERROR;
}
gboolean g_tls_certificate_is_same(GTlsCertificate *cert_one, GTlsCertificate *cert_two)
{
	return cert_one == cert_two;
}

/* --- GTlsFileDatabase --- */
static void g_tls_file_database_default_init(GTlsFileDatabaseInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GTlsFileDatabase, g_tls_file_database, G_TYPE_TLS_DATABASE)
GTlsDatabase *g_tls_file_database_new(const gchar *anchors, GError **error)
{
	(void)anchors;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				    "TLS file databases are not supported in DTK");
	return NULL;
}

/* --- GTlsDatabase --- */
G_DEFINE_TYPE(GTlsDatabase, g_tls_database, G_TYPE_OBJECT)
static void g_tls_database_class_init(GTlsDatabaseClass *klass) { (void)klass; }
static void g_tls_database_init(GTlsDatabase *self) { self->priv = NULL; }

GTlsCertificateFlags g_tls_database_verify_chain(GTlsDatabase *self, GTlsCertificate *chain,
						 const gchar *purpose, GSocketConnectable *identity,
						 GTlsInteraction *interaction,
						 GTlsDatabaseVerifyFlags flags,
						 GCancellable *cancellable, GError **error)
{
	(void)self; (void)chain; (void)purpose; (void)identity; (void)interaction;
	(void)flags; (void)cancellable;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				    "TLS database operations are not supported in DTK");
	return G_TLS_CERTIFICATE_GENERIC_ERROR;
}

void g_tls_database_verify_chain_async(GTlsDatabase *self, GTlsCertificate *chain,
				       const gchar *purpose, GSocketConnectable *identity,
				       GTlsInteraction *interaction,
				       GTlsDatabaseVerifyFlags flags,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	(void)self; (void)chain; (void)purpose; (void)identity; (void)interaction;
	(void)flags;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_tls_database_verify_chain_async);
	g_task_return_new_error(task, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				"TLS database operations are not supported in DTK");
	g_object_unref(task);
}

GTlsCertificateFlags g_tls_database_verify_chain_finish(GTlsDatabase *self,
							GAsyncResult *result, GError **error)
{
	if (!result || !g_task_is_valid(result, self)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	}
	gboolean ok = g_task_propagate_boolean(G_TASK(result), error);
	if (!ok)
		return G_TLS_CERTIFICATE_GENERIC_ERROR;
	GTlsCertificateFlags ret = G_TLS_CERTIFICATE_NO_FLAGS;
	if (g_task_had_error(G_TASK(result))) {
		/* propagate_boolean handles errors; keep generic flag on failure */
	}
	return ret;
}
gchar *g_tls_database_create_certificate_handle(GTlsDatabase *self, GTlsCertificate *certificate)
{
	(void)self; (void)certificate;
	return NULL;
}

/* --- GTlsInteraction --- */
typedef struct {
	gpointer unused;
} DTKTlsInteractionPriv;

G_DEFINE_TYPE(GTlsInteraction, g_tls_interaction, G_TYPE_OBJECT)

static void g_tls_interaction_class_init(GTlsInteractionClass *klass)
{
	(void)klass;
}
static void g_tls_interaction_init(GTlsInteraction *self)
{
	self->priv = g_new0(DTKTlsInteractionPriv, 1);
}

static GTlsInteractionResult dtk_tls_interaction_default_ask(GTlsInteraction *interaction,
							     GTlsPassword *password,
							     GCancellable *cancellable,
							     GError **error)
{
	(void)interaction; (void)password;
	if (cancellable && g_cancellable_set_error_if_cancelled(cancellable, error))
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
	return dtk_tls_interaction_default_ask(interaction, password, cancellable, error);
}

typedef struct {
	gpointer object;
	gpointer arg;
	GTlsInteractionResult result;
	GError *error;
} DTKTlsInteractionTaskData;

static void dtk_tls_interaction_task_free(gpointer p)
{
	DTKTlsInteractionTaskData *d = p;
	if (d->object) g_object_unref(d->object);
	if (d->arg) g_object_unref(d->arg);
	g_clear_error(&d->error);
	g_free(d);
}

static void dtk_tls_interaction_ask_worker(GTask *task, gpointer source, gpointer data,
					   GCancellable *cancellable)
{
	(void)source;
	DTKTlsInteractionTaskData *d = data;
	d->result = g_tls_interaction_ask_password((GTlsInteraction *)d->object,
						   (GTlsPassword *)d->arg, cancellable, &d->error);
	if (d->error)
		g_task_return_error(task, g_error_copy(d->error));
	else
		g_task_return_int(task, d->result);
}

void g_tls_interaction_ask_password_async(GTlsInteraction *interaction, GTlsPassword *password,
					  GCancellable *cancellable, GAsyncReadyCallback callback,
					  gpointer user_data)
{
	if (!interaction) {
		g_task_report_new_error(NULL, callback, user_data, g_tls_interaction_ask_password_async,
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
	DTKTlsInteractionTaskData *d = g_new0(DTKTlsInteractionTaskData, 1);
	d->object = g_object_ref(interaction);
	if (password) d->arg = g_object_ref(password);
	g_task_set_task_data(task, d, dtk_tls_interaction_task_free);
	g_task_run_in_thread(task, dtk_tls_interaction_ask_worker);
	g_object_unref(task);
}

GTlsInteractionResult g_tls_interaction_ask_password_finish(GTlsInteraction *interaction,
							    GAsyncResult *result, GError **error)
{
	if (!interaction || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return G_TLS_INTERACTION_FAILED;
	}
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->ask_password_finish)
		return klass->ask_password_finish(interaction, result, error);
	gssize ret = g_task_propagate_int((GTask *)result, error);
	return ret < 0 ? G_TLS_INTERACTION_FAILED : (GTlsInteractionResult)ret;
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
	(void)connection; (void)flags;
	if (!interaction)
		return G_TLS_INTERACTION_UNHANDLED;
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->request_certificate)
		return klass->request_certificate(interaction, connection, flags, cancellable, error);
	if (cancellable && g_cancellable_set_error_if_cancelled(cancellable, error))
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
									flags, cancellable, NULL);
	g_task_return_int(task, r);
	g_object_unref(task);
}

GTlsInteractionResult g_tls_interaction_request_certificate_finish(
	GTlsInteraction *interaction, GAsyncResult *result, GError **error)
{
	if (!interaction || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return G_TLS_INTERACTION_FAILED;
	}
	GTlsInteractionClass *klass = G_TLS_INTERACTION_GET_CLASS(interaction);
	if (klass && klass->request_certificate_finish)
		return klass->request_certificate_finish(interaction, result, error);
	gssize ret = g_task_propagate_int((GTask *)result, error);
	return ret < 0 ? G_TLS_INTERACTION_FAILED : (GTlsInteractionResult)ret;
}

/* --- GTlsConnection --- */
G_DEFINE_ABSTRACT_TYPE(GTlsConnection, g_tls_connection, G_TYPE_IO_STREAM)
typedef struct {
	GIOStream *base_stream;
	GTlsDatabase *database;
	GTlsCertificate *certificate;
	GTlsInteraction *interaction;
	GTlsCertificate *peer_certificate;
	GTlsCertificateFlags peer_errors;
	gboolean require_close_notify;
	GTlsRehandshakeMode rehandshake_mode;
	gchar **advertised_protocols;
	GTlsProtocolVersion protocol_version;
	gchar *ciphersuite_name;
} DTKTlsConnectionPriv;

static DTKTlsConnectionPriv *dtk_tls_conn_priv(GTlsConnection *conn)
{
	return conn ? conn->priv : NULL;
}

static GInputStream *dtk_tls_conn_get_input(GIOStream *stream)
{
	GTlsConnection *conn = G_TLS_CONNECTION(stream);
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv && priv->base_stream ? g_io_stream_get_input_stream(priv->base_stream) : NULL;
}
static GOutputStream *dtk_tls_conn_get_output(GIOStream *stream)
{
	GTlsConnection *conn = G_TLS_CONNECTION(stream);
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv && priv->base_stream ? g_io_stream_get_output_stream(priv->base_stream) : NULL;
}
static gboolean dtk_tls_conn_close(GIOStream *stream, GCancellable *cancellable, GError **error)
{
	GTlsConnection *conn = G_TLS_CONNECTION(stream);
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (priv && priv->base_stream)
		return g_io_stream_close(priv->base_stream, cancellable, error);
	return TRUE;
}
static gboolean dtk_tls_conn_handshake(GTlsConnection *conn, GCancellable *cancellable, GError **error)
{
	(void)conn;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				    "TLS handshake is not supported: DTK has no TLS backend");
	return FALSE;
}

static void g_tls_connection_set_property(GObject *object, guint id, const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GTlsConnection *self = (GTlsConnection *)object;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(self);
	switch (id) {
	case 1: {
		GIOStream *s = g_value_get_object(value);
		if (priv->base_stream) g_object_unref(priv->base_stream);
		priv->base_stream = s ? g_object_ref(s) : NULL;
		break;
	}
	case 2: g_tls_connection_set_database(self, g_value_get_object(value)); break;
	case 3: g_tls_connection_set_certificate(self, g_value_get_object(value)); break;
	case 4: g_tls_connection_set_interaction(self, g_value_get_object(value)); break;
	case 5: priv->require_close_notify = g_value_get_boolean(value); break;
	case 6: priv->rehandshake_mode = g_value_get_enum(value); break;
	case 7: g_tls_connection_set_advertised_protocols(self, g_value_get_boxed(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_tls_connection_get_property(GObject *object, guint id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GTlsConnection *self = (GTlsConnection *)object;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(self);
	switch (id) {
	case 1: g_value_set_object(value, priv->base_stream); break;
	case 2: g_value_set_object(value, priv->database); break;
	case 3: g_value_set_object(value, priv->certificate); break;
	case 4: g_value_set_object(value, priv->interaction); break;
	case 5: g_value_set_boolean(value, priv->require_close_notify); break;
	case 6: g_value_set_enum(value, priv->rehandshake_mode); break;
	case 7: g_value_set_boxed(value, priv->advertised_protocols); break;
	case 8: g_value_set_object(value, priv->peer_certificate); break;
	case 9: g_value_set_flags(value, priv->peer_errors); break;
	case 10: g_value_set_enum(value, priv->protocol_version); break;
	case 11: g_value_set_string(value, priv->ciphersuite_name); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_tls_connection_finalize(GObject *object)
{
	GTlsConnection *self = (GTlsConnection *)object;
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(self);
	if (priv) {
		g_clear_object(&priv->base_stream);
		g_clear_object(&priv->database);
		g_clear_object(&priv->certificate);
		g_clear_object(&priv->interaction);
		g_clear_object(&priv->peer_certificate);
		g_strfreev(priv->advertised_protocols);
		g_free(priv->ciphersuite_name);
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
	sc->get_input_stream = dtk_tls_conn_get_input;
	sc->get_output_stream = dtk_tls_conn_get_output;
	sc->close_fn = dtk_tls_conn_close;
	klass->handshake = dtk_tls_conn_handshake;
	g_object_class_install_property(oc, 1, g_param_spec_object("base-io-stream", "Base IO stream",
		"Base GIOStream", G_TYPE_IO_STREAM, G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_object("database", "Database", "TLS database",
		G_TYPE_TLS_DATABASE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 3, g_param_spec_object("certificate", "Certificate", "TLS certificate",
		G_TYPE_TLS_CERTIFICATE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 4, g_param_spec_object("interaction", "Interaction", "TLS interaction",
		G_TYPE_TLS_INTERACTION, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 5, g_param_spec_boolean("require-close-notify", "Require close notify",
		"Require close notify", TRUE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 6, g_param_spec_enum("rehandshake-mode", "Rehandshake mode",
		"Rehandshake mode", G_TYPE_TLS_REHANDSHAKE_MODE, G_TLS_REHANDSHAKE_SAFELY,
		G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 7, g_param_spec_boxed("advertised-protocols", "Advertised protocols",
		"Advertised protocols", G_TYPE_STRV, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 8, g_param_spec_object("peer-certificate", "Peer certificate",
		"Peer certificate", G_TYPE_TLS_CERTIFICATE, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 9, g_param_spec_flags("peer-certificate-errors", "Peer certificate errors",
		"Peer certificate errors", G_TYPE_TLS_CERTIFICATE_FLAGS, 0, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 10, g_param_spec_enum("protocol-version", "Protocol version",
		"Protocol version", G_TYPE_TLS_PROTOCOL_VERSION, G_TLS_PROTOCOL_VERSION_UNKNOWN,
		G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 11, g_param_spec_string("ciphersuite-name", "Ciphersuite name",
		"Ciphersuite name", NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
}

static void g_tls_connection_init(GTlsConnection *self)
{
	DTKTlsConnectionPriv *priv = g_new0(DTKTlsConnectionPriv, 1);
	priv->require_close_notify = TRUE;
	priv->rehandshake_mode = G_TLS_REHANDSHAKE_SAFELY;
	priv->protocol_version = G_TLS_PROTOCOL_VERSION_UNKNOWN;
	self->priv = priv;
}

void g_tls_connection_set_database(GTlsConnection *conn, GTlsDatabase *database)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv) return;
	if (database) g_object_ref(database);
	g_clear_object(&priv->database);
	priv->database = database;
}
GTlsDatabase *g_tls_connection_get_database(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->database : NULL;
}
void g_tls_connection_set_certificate(GTlsConnection *conn, GTlsCertificate *certificate)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv) return;
	if (certificate) g_object_ref(certificate);
	g_clear_object(&priv->certificate);
	priv->certificate = certificate;
}
GTlsCertificate *g_tls_connection_get_certificate(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->certificate : NULL;
}
void g_tls_connection_set_interaction(GTlsConnection *conn, GTlsInteraction *interaction)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv) return;
	if (interaction) g_object_ref(interaction);
	g_clear_object(&priv->interaction);
	priv->interaction = interaction;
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
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (priv) priv->require_close_notify = require_close_notify;
}
gboolean g_tls_connection_get_require_close_notify(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->require_close_notify : TRUE;
}
void g_tls_connection_set_rehandshake_mode(GTlsConnection *conn, GTlsRehandshakeMode mode)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (priv) priv->rehandshake_mode = mode;
}
GTlsRehandshakeMode g_tls_connection_get_rehandshake_mode(GTlsConnection *conn)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	return priv ? priv->rehandshake_mode : G_TLS_REHANDSHAKE_SAFELY;
}
void g_tls_connection_set_advertised_protocols(GTlsConnection *conn, const gchar *const *protocols)
{
	DTKTlsConnectionPriv *priv = dtk_tls_conn_priv(conn);
	if (!priv) return;
	g_strfreev(priv->advertised_protocols);
	priv->advertised_protocols = NULL;
	if (protocols)
		priv->advertised_protocols = g_strdupv((gchar **)(guintptr)protocols);
}
const gchar *g_tls_connection_get_negotiated_protocol(GTlsConnection *conn)
{
	(void)conn;
	return NULL;
}
gboolean g_tls_connection_handshake(GTlsConnection *conn, GCancellable *cancellable, GError **error)
{
	if (!conn) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "connection is NULL");
		return FALSE;
	}
	GTlsConnectionClass *klass = G_TLS_CONNECTION_GET_CLASS(conn);
	if (klass && klass->handshake)
		return klass->handshake(conn, cancellable, error);
	return dtk_tls_conn_handshake(conn, cancellable, error);
}

typedef struct {
	GTlsConnection *conn;
} DTKTlsHandshakeData;

static void dtk_tls_handshake_worker(GTask *task, gpointer source, gpointer data, GCancellable *cancellable)
{
	(void)source;
	DTKTlsHandshakeData *d = data;
	GError *error = NULL;
	if (g_tls_connection_handshake(d->conn, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

static void dtk_tls_handshake_data_free(gpointer p)
{
	DTKTlsHandshakeData *d = p;
	if (d->conn) g_object_unref(d->conn);
	g_free(d);
}

void g_tls_connection_handshake_async(GTlsConnection *conn, int io_priority,
				      GCancellable *cancellable, GAsyncReadyCallback callback,
				      gpointer user_data)
{
	if (!conn) {
		g_task_report_new_error(NULL, callback, user_data, g_tls_connection_handshake_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "connection is NULL");
		return;
	}
	GTlsConnectionClass *klass = G_TLS_CONNECTION_GET_CLASS(conn);
	if (klass && klass->handshake_async) {
		klass->handshake_async(conn, io_priority, cancellable, callback, user_data);
		return;
	}
	GTask *task = g_task_new(conn, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_tls_connection_handshake_async);
	DTKTlsHandshakeData *d = g_new0(DTKTlsHandshakeData, 1);
	d->conn = g_object_ref(conn);
	g_task_set_task_data(task, d, dtk_tls_handshake_data_free);
	g_task_run_in_thread(task, dtk_tls_handshake_worker);
	g_object_unref(task);
}

gboolean g_tls_connection_handshake_finish(GTlsConnection *conn, GAsyncResult *result, GError **error)
{
	if (!conn || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return FALSE;
	}
	GTlsConnectionClass *klass = G_TLS_CONNECTION_GET_CLASS(conn);
	if (klass && klass->handshake_finish)
		return klass->handshake_finish(conn, result, error);
	return g_task_propagate_boolean((GTask *)result, error);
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
	(void)conn; (void)peer_cert; (void)errors;
	return FALSE;
}
gboolean g_tls_connection_get_channel_binding_data(GTlsConnection *conn, GTlsChannelBindingType type,
						   GByteArray *data, GError **error)
{
	(void)conn; (void)type; (void)data;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_CHANNEL_BINDING_ERROR,
				    G_TLS_CHANNEL_BINDING_ERROR_NOT_IMPLEMENTED,
				    "TLS channel binding is not supported in DTK");
	return FALSE;
}

/* --- GTlsClientConnection / GTlsServerConnection interfaces --- */
static void g_tls_client_connection_default_init(GTlsClientConnectionInterface *iface)
{
	(void)iface;
}
G_DEFINE_INTERFACE(GTlsClientConnection, g_tls_client_connection, G_TYPE_OBJECT)

static void g_tls_server_connection_default_init(GTlsServerConnectionInterface *iface)
{
	(void)iface;
}
G_DEFINE_INTERFACE(GTlsServerConnection, g_tls_server_connection, G_TYPE_OBJECT)

typedef struct {
	GSocketConnectable *server_identity;
	GTlsCertificateFlags validation_flags;
	gboolean use_ssl3;
} DTKTlsClientState;

static GQuark dtk_tls_client_state_quark(void)
{
	static GQuark q;
	if (!q) q = g_quark_from_static_string("dtk-tls-client-state");
	return q;
}

static DTKTlsClientState *dtk_tls_client_state(GObject *obj, gboolean create)
{
	DTKTlsClientState *st = g_object_get_qdata(obj, dtk_tls_client_state_quark());
	if (!st && create) {
		st = g_new0(DTKTlsClientState, 1);
		st->validation_flags = G_TLS_CERTIFICATE_VALIDATE_ALL;
		g_object_set_qdata_full(obj, dtk_tls_client_state_quark(), st, g_free);
	}
	return st;
}

GIOStream *g_tls_client_connection_new(GIOStream *base_io_stream, GSocketConnectable *server_identity,
				       GError **error)
{
	(void)base_io_stream; (void)server_identity;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				    "TLS is not supported in DTK");
	return NULL;
}
GTlsCertificateFlags g_tls_client_connection_get_validation_flags(GTlsClientConnection *conn)
{
	DTKTlsClientState *st = dtk_tls_client_state(G_OBJECT(conn), TRUE);
	return st ? st->validation_flags : G_TLS_CERTIFICATE_VALIDATE_ALL;
}
void g_tls_client_connection_set_validation_flags(GTlsClientConnection *conn, GTlsCertificateFlags flags)
{
	DTKTlsClientState *st = dtk_tls_client_state(G_OBJECT(conn), TRUE);
	if (st) st->validation_flags = flags;
}
GSocketConnectable *g_tls_client_connection_get_server_identity(GTlsClientConnection *conn)
{
	DTKTlsClientState *st = dtk_tls_client_state(G_OBJECT(conn), TRUE);
	return st ? st->server_identity : NULL;
}
void g_tls_client_connection_set_server_identity(GTlsClientConnection *conn, GSocketConnectable *identity)
{
	DTKTlsClientState *st = dtk_tls_client_state(G_OBJECT(conn), TRUE);
	if (!st) return;
	if (identity) g_object_ref(identity);
	g_clear_object(&st->server_identity);
	st->server_identity = identity;
}
gboolean g_tls_client_connection_get_use_ssl3(GTlsClientConnection *conn)
{
	DTKTlsClientState *st = dtk_tls_client_state(G_OBJECT(conn), TRUE);
	return st ? st->use_ssl3 : FALSE;
}
void g_tls_client_connection_set_use_ssl3(GTlsClientConnection *conn, gboolean use_ssl3)
{
	DTKTlsClientState *st = dtk_tls_client_state(G_OBJECT(conn), TRUE);
	if (st) st->use_ssl3 = use_ssl3;
}
GList *g_tls_client_connection_get_accepted_cas(GTlsClientConnection *conn)
{
	(void)conn;
	return NULL;
}
void g_tls_client_connection_copy_session_state(GTlsClientConnection *conn, GTlsClientConnection *source)
{
	(void)conn; (void)source;
}

GIOStream *g_tls_server_connection_new(GIOStream *base_io_stream, GTlsCertificate *certificate,
				       GError **error)
{
	(void)base_io_stream; (void)certificate;
	if (error && !*error)
		g_set_error_literal(error, G_TLS_ERROR, G_TLS_ERROR_UNAVAILABLE,
				    "TLS is not supported in DTK");
	return NULL;
}

/* --- Concrete no-backend TLS connection types --- */
typedef struct { GTlsConnection parent_instance; } DTKTlsClientConnection;
typedef struct { GTlsConnection parent_instance; } DTKTlsServerConnection;
typedef struct { GTlsConnectionClass parent_class; } DTKTlsClientConnectionClass;
typedef struct { GTlsConnectionClass parent_class; } DTKTlsServerConnectionClass;

G_DEFINE_TYPE_WITH_CODE(DTKTlsClientConnection, dtk_tls_client_connection,
			G_TYPE_TLS_CONNECTION,
			G_IMPLEMENT_INTERFACE(G_TYPE_TLS_CLIENT_CONNECTION, NULL))
G_DEFINE_TYPE_WITH_CODE(DTKTlsServerConnection, dtk_tls_server_connection,
			G_TYPE_TLS_CONNECTION,
			G_IMPLEMENT_INTERFACE(G_TYPE_TLS_SERVER_CONNECTION, NULL))

static void dtk_tls_client_connection_class_init(DTKTlsClientConnectionClass *klass) { (void)klass; }
static void dtk_tls_client_connection_init(DTKTlsClientConnection *self) { (void)self; }
static void dtk_tls_server_connection_class_init(DTKTlsServerConnectionClass *klass) { (void)klass; }
static void dtk_tls_server_connection_init(DTKTlsServerConnection *self) { (void)self; }

/* --- GTlsBackend --- */
typedef struct _DTKTlsBackend DTKTlsBackend;
typedef struct _DTKTlsBackendClass DTKTlsBackendClass;
struct _DTKTlsBackend { GObject parent_instance; GTlsDatabase *db; };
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
static void dtk_tls_backend_init(DTKTlsBackend *self) { self->db = NULL; }

static gboolean dtk_tls_backend_supports_tls(GTlsBackend *backend)
{
	(void)backend;
	return FALSE;
}
static GType dtk_tls_backend_get_cert(void) { return G_TYPE_TLS_CERTIFICATE; }
static GType dtk_tls_backend_get_client(void) { return dtk_tls_client_impl_type(); }
static GType dtk_tls_backend_get_server(void) { return dtk_tls_server_impl_type(); }
static GType dtk_tls_backend_get_file_db(void) { return G_TYPE_TLS_DATABASE; }
static GTlsDatabase *dtk_tls_backend_get_default_db(GTlsBackend *backend)
{
	DTKTlsBackend *self = (DTKTlsBackend *)backend;
	if (!self)
		return NULL;
	if (!self->db)
		self->db = g_object_new(G_TYPE_TLS_DATABASE, NULL);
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

static void g_tls_backend_default_init(GTlsBackendInterface *iface)
{
	(void)iface;
}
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

#endif /* !DTK_ENABLE_TLS */

void g_task_attach_source(GTask *task, GSource *source, GSourceFunc callback)
{
	if (!task || !source || !callback)
		return;
	g_source_set_callback(source, callback, task, NULL);
	g_source_attach(source, g_task_get_context(task));
}

#ifndef DTK_ENABLE_TLS
GTlsCertificate *g_tls_certificate_new_from_pkcs11_uris(const gchar *pkcs11_uri,
							const gchar *private_key_pkcs11_uri,
							GError **error)
{
	(void)pkcs11_uri;
	(void)private_key_pkcs11_uri;
	if (error && !*error)
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "PKCS#11 TLS certificates are not supported");
	return NULL;
}
#endif /* !DTK_ENABLE_TLS */
