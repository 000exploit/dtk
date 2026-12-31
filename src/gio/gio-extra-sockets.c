/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO socket extras: GSocketConnectable/GNetworkAddress/GNetworkService,
 * GResolver, proxy types, socket connection factory and GSocketConnection
 * GIOStream adaptation (socket input/output streams).
 */
#include "gio-private.h"
#include "gio/gunixinputstream.h"
#include <gio/gsocketoutputstream.h>

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* GSocketAddressEnumerator base                                        */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GSocketAddressEnumerator, g_socket_address_enumerator, G_TYPE_OBJECT)

static void g_socket_address_enumerator_class_init(GSocketAddressEnumeratorClass *klass)
{
	(void)klass;
}
static void g_socket_address_enumerator_init(GSocketAddressEnumerator *self)
{
	(void)self;
}

typedef struct {
	GSocketAddressEnumerator parent_instance;
	GSocketAddress *address;
	gboolean returned;
} DTKSingleAddressEnumerator;
typedef struct { GSocketAddressEnumeratorClass parent_class; } DTKSingleAddressEnumeratorClass;
GType dtk_single_address_enumerator_get_type(void);
G_DEFINE_TYPE(DTKSingleAddressEnumerator, dtk_single_address_enumerator,
	      G_TYPE_SOCKET_ADDRESS_ENUMERATOR)
static GSocketAddress *dtk_single_address_enumerator_next(GSocketAddressEnumerator *enumerator,
							   GCancellable *cancellable,
							   GError **error)
{
	(void)cancellable; (void)error;
	DTKSingleAddressEnumerator *self = (DTKSingleAddressEnumerator *)enumerator;
	if (self->returned)
		return NULL;
	self->returned = TRUE;
	return self->address ? g_object_ref(self->address) : NULL;
}
static void dtk_single_address_enumerator_finalize(GObject *object);
static void dtk_single_address_enumerator_class_init(DTKSingleAddressEnumeratorClass *klass)
{
	G_SOCKET_ADDRESS_ENUMERATOR_CLASS(klass)->next = dtk_single_address_enumerator_next;
	G_OBJECT_CLASS(klass)->finalize = dtk_single_address_enumerator_finalize;
}
static void dtk_single_address_enumerator_init(DTKSingleAddressEnumerator *self)
{
	(void)self;
}
GSocketAddressEnumerator *dtk_socket_address_enumerator_new_single(GSocketAddress *address)
{
	DTKSingleAddressEnumerator *self = g_object_new(dtk_single_address_enumerator_get_type(), NULL);
	self->address = address ? g_object_ref(address) : NULL;
	return G_SOCKET_ADDRESS_ENUMERATOR(self);
}
static void dtk_single_address_enumerator_finalize(GObject *object)
{
	DTKSingleAddressEnumerator *self = (DTKSingleAddressEnumerator *)object;
	g_clear_object(&self->address);
	G_OBJECT_CLASS(dtk_single_address_enumerator_parent_class)->finalize(object);
}

GSocketAddress *g_socket_address_enumerator_next(GSocketAddressEnumerator *enumerator,
						 GCancellable *cancellable, GError **error)
{
	if (!enumerator) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "enumerator is NULL");
		return NULL;
	}
	GSocketAddressEnumeratorClass *klass = G_SOCKET_ADDRESS_ENUMERATOR_GET_CLASS(enumerator);
	if (!klass || !klass->next) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Enumerator does not implement next");
		return NULL;
	}
	return klass->next(enumerator, cancellable, error);
}

typedef struct {
	GSocketAddressEnumerator *enumerator;
} DTKEnumeratorAsyncData;

static void dtk_enumerator_async_free(gpointer p)
{
	DTKEnumeratorAsyncData *d = p;
	g_clear_object(&d->enumerator);
	g_free(d);
}

static void dtk_enumerator_next_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	(void)source;
	DTKEnumeratorAsyncData *d = data;
	GError *error = NULL;
	GSocketAddress *addr = g_socket_address_enumerator_next(d->enumerator, cancellable, &error);
	if (addr)
		g_task_return_pointer(task, addr, g_object_unref);
	else if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, NULL, NULL);
}

void g_socket_address_enumerator_next_async(GSocketAddressEnumerator *enumerator,
					    GCancellable *cancellable,
					    GAsyncReadyCallback callback, gpointer user_data)
{
	if (!enumerator) {
		g_task_report_new_error(NULL, callback, user_data,
					g_socket_address_enumerator_next_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"enumerator is NULL");
		return;
	}
	GSocketAddressEnumeratorClass *klass = G_SOCKET_ADDRESS_ENUMERATOR_GET_CLASS(enumerator);
	if (klass && klass->next_async) {
		klass->next_async(enumerator, cancellable, callback, user_data);
		return;
	}
	GTask *task = g_task_new(enumerator, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_address_enumerator_next_async);
	DTKEnumeratorAsyncData *d = g_new0(DTKEnumeratorAsyncData, 1);
	d->enumerator = g_object_ref(enumerator);
	g_task_set_task_data(task, d, dtk_enumerator_async_free);
	g_task_run_in_thread(task, dtk_enumerator_next_worker);
	g_object_unref(task);
}

GSocketAddress *g_socket_address_enumerator_next_finish(GSocketAddressEnumerator *enumerator,
							GAsyncResult *result, GError **error)
{
	if (!enumerator || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	GSocketAddressEnumeratorClass *klass = G_SOCKET_ADDRESS_ENUMERATOR_GET_CLASS(enumerator);
	if (klass && klass->next_finish)
		return klass->next_finish(enumerator, result, error);
	if (!g_task_is_valid(result, enumerator)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}

/* ------------------------------------------------------------------ */
/* GSocketConnectable interface                                         */
/* ------------------------------------------------------------------ */

static void g_socket_connectable_default_init(GSocketConnectableInterface *iface)
{
	(void)iface;
}
G_DEFINE_INTERFACE(GSocketConnectable, g_socket_connectable, G_TYPE_OBJECT)

GSocketAddressEnumerator *g_socket_connectable_enumerate(GSocketConnectable *connectable)
{
	if (!connectable)
		return NULL;
	GSocketConnectableIface *iface = G_SOCKET_CONNECTABLE_GET_IFACE(connectable);
	return iface && iface->enumerate ? iface->enumerate(connectable) : NULL;
}
GSocketAddressEnumerator *g_socket_connectable_proxy_enumerate(GSocketConnectable *connectable)
{
	if (!connectable)
		return NULL;
	GSocketConnectableIface *iface = G_SOCKET_CONNECTABLE_GET_IFACE(connectable);
	if (iface && iface->proxy_enumerate)
		return iface->proxy_enumerate(connectable);
	return g_socket_connectable_enumerate(connectable);
}
gchar *g_socket_connectable_to_string(GSocketConnectable *connectable)
{
	if (!connectable)
		return NULL;
	GSocketConnectableIface *iface = G_SOCKET_CONNECTABLE_GET_IFACE(connectable);
	if (iface && iface->to_string)
		return iface->to_string(connectable);
	return g_strdup("");
}

/* ------------------------------------------------------------------ */
/* Internal address enumerator                                          */
/* ------------------------------------------------------------------ */

typedef struct _DTKNetworkAddressEnumerator DTKNetworkAddressEnumerator;
typedef struct _DTKNetworkAddressEnumeratorClass DTKNetworkAddressEnumeratorClass;
struct _DTKNetworkAddressEnumerator {
	GSocketAddressEnumerator parent_instance;
	gchar *hostname;
	gchar *service_or_port;
	guint16 port;
	gboolean resolved;
	GPtrArray *addresses;
	guint index;
	GError *resolve_error;
};
struct _DTKNetworkAddressEnumeratorClass { GSocketAddressEnumeratorClass parent_class; };

GType dtk_network_address_enumerator_get_type(void);
G_DEFINE_TYPE(DTKNetworkAddressEnumerator, dtk_network_address_enumerator,
	      G_TYPE_SOCKET_ADDRESS_ENUMERATOR)

static gboolean dtk_net_enum_resolve(DTKNetworkAddressEnumerator *self, GError **error)
{
	if (self->resolved) {
		if (self->resolve_error && error && !*error)
			*error = g_error_copy(self->resolve_error);
		return self->resolve_error == NULL;
	}
	self->resolved = TRUE;
	struct addrinfo hints;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_ADDRCONFIG;
	gchar portbuf[32];
	const gchar *service = self->service_or_port;
	if (!service) {
		g_snprintf(portbuf, sizeof(portbuf), "%u", (guint)self->port);
		service = portbuf;
	}
	struct addrinfo *res = NULL;
	int rc = getaddrinfo(self->hostname && *self->hostname ? self->hostname : NULL,
			     service, &hints, &res);
	if (rc == EAI_NONAME || rc == EAI_FAIL || rc == EAI_AGAIN) {
		hints.ai_flags = 0;
		rc = getaddrinfo(self->hostname && *self->hostname ? self->hostname : NULL,
				 service, &hints, &res);
	}
	if (rc != 0) {
		GIOErrorEnum code = G_IO_ERROR_FAILED;
		if (rc == EAI_NONAME || rc == EAI_NODATA || rc == EAI_FAIL)
			code = G_IO_ERROR_HOST_NOT_FOUND;
		else if (rc == EAI_AGAIN)
			code = G_IO_ERROR_TIMED_OUT;
		self->resolve_error = g_error_new(G_IO_ERROR, code,
						  "Error resolving host '%s': %s",
						  self->hostname ? self->hostname : "(null)",
						  gai_strerror(rc));
		if (error && !*error)
			*error = g_error_copy(self->resolve_error);
		return FALSE;
	}
	for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
		if (ai->ai_family != AF_INET && ai->ai_family != AF_INET6)
			continue;
		struct sockaddr_storage ss;
		memset(&ss, 0, sizeof(ss));
		if ((gsize)ai->ai_addrlen > sizeof(ss))
			continue;
		memcpy(&ss, ai->ai_addr, ai->ai_addrlen);
		GSocketAddress *addr = g_socket_address_new_from_native(&ss, ai->ai_addrlen);
		if (addr)
			g_ptr_array_add(self->addresses, addr);
	}
	freeaddrinfo(res);
	return TRUE;
}

static GSocketAddress *dtk_net_enum_next(GSocketAddressEnumerator *enumerator,
					GCancellable *cancellable, GError **error)
{
	DTKNetworkAddressEnumerator *self = (DTKNetworkAddressEnumerator *)enumerator;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	if (!dtk_net_enum_resolve(self, error))
		return NULL;
	if (self->index >= self->addresses->len)
		return NULL;
	return g_object_ref(self->addresses->pdata[self->index++]);
}

static void dtk_network_address_enumerator_finalize(GObject *object)
{
	DTKNetworkAddressEnumerator *self = (DTKNetworkAddressEnumerator *)object;
	g_free(self->hostname);
	g_free(self->service_or_port);
	if (self->addresses)
		g_ptr_array_unref(self->addresses);
	g_clear_error(&self->resolve_error);
	G_OBJECT_CLASS(dtk_network_address_enumerator_parent_class)->finalize(object);
}

static void dtk_network_address_enumerator_class_init(DTKNetworkAddressEnumeratorClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = dtk_network_address_enumerator_finalize;
	GSocketAddressEnumeratorClass *ec = G_SOCKET_ADDRESS_ENUMERATOR_CLASS(klass);
	ec->next = dtk_net_enum_next;
}

static void dtk_network_address_enumerator_init(DTKNetworkAddressEnumerator *self)
{
	self->addresses = g_ptr_array_new_with_free_func(g_object_unref);
}

static DTKNetworkAddressEnumerator *dtk_network_address_enumerator_new(const gchar *hostname,
									guint16 port)
{
	DTKNetworkAddressEnumerator *self = g_object_new(dtk_network_address_enumerator_get_type(), NULL);
	self->hostname = g_strdup(hostname);
	self->port = port;
	return self;
}

/* ------------------------------------------------------------------ */
/* GNetworkAddress                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *hostname;
	gchar *scheme;
	guint16 port;
} DTKNetworkAddressPriv;

static void dtk_network_address_connectable_iface_init(GSocketConnectableIface *iface);

G_DEFINE_TYPE_WITH_CODE(GNetworkAddress, g_network_address, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_SOCKET_CONNECTABLE,
					      dtk_network_address_connectable_iface_init))

static DTKNetworkAddressPriv *dtk_net_addr_priv(GNetworkAddress *self)
{
	return self ? self->priv : NULL;
}

static GSocketAddressEnumerator *dtk_net_addr_enumerate(GSocketConnectable *connectable)
{
	GNetworkAddress *self = G_NETWORK_ADDRESS(connectable);
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(self);
	if (!priv)
		return NULL;
	return G_SOCKET_ADDRESS_ENUMERATOR(dtk_network_address_enumerator_new(priv->hostname,
									      priv->port));
}

static GSocketAddressEnumerator *dtk_net_addr_proxy_enumerate(GSocketConnectable *connectable)
{
	return dtk_net_addr_enumerate(connectable);
}

static gchar *dtk_net_addr_to_string(GSocketConnectable *connectable)
{
	GNetworkAddress *self = G_NETWORK_ADDRESS(connectable);
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(self);
	if (!priv)
		return NULL;
	if (strchr(priv->hostname ? priv->hostname : "", ':'))
		return g_strdup_printf("[%s]:%u", priv->hostname, (guint)priv->port);
	return g_strdup_printf("%s:%u", priv->hostname ? priv->hostname : "", (guint)priv->port);
}

static void dtk_network_address_connectable_iface_init(GSocketConnectableIface *iface)
{
	iface->enumerate = dtk_net_addr_enumerate;
	iface->proxy_enumerate = dtk_net_addr_proxy_enumerate;
	iface->to_string = dtk_net_addr_to_string;
}

static void g_network_address_finalize(GObject *object)
{
	GNetworkAddress *self = (GNetworkAddress *)object;
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(self);
	if (priv) {
		g_free(priv->hostname);
		g_free(priv->scheme);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_network_address_parent_class)->finalize(object);
}

static void g_network_address_set_property(GObject *object, guint id, const GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	GNetworkAddress *self = (GNetworkAddress *)object;
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(self);
	if (!priv)
		return;
	switch (id) {
	case 1: g_free(priv->hostname); priv->hostname = g_value_dup_string(value); break;
	case 2: {
		guint p = g_value_get_uint(value);
		if (p > 65535)
			p = 65535;
		priv->port = (guint16)p;
		break;
	}
	case 3: g_free(priv->scheme); priv->scheme = g_value_dup_string(value); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_network_address_get_property(GObject *object, guint id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	GNetworkAddress *self = (GNetworkAddress *)object;
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(self);
	if (!priv)
		return;
	switch (id) {
	case 1: g_value_set_string(value, priv->hostname); break;
	case 2: g_value_set_uint(value, priv->port); break;
	case 3: g_value_set_string(value, priv->scheme); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_network_address_class_init(GNetworkAddressClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_network_address_finalize;
	oc->set_property = g_network_address_set_property;
	oc->get_property = g_network_address_get_property;
	g_object_class_install_property(oc, 1, g_param_spec_string("hostname", "Hostname",
		"Hostname to connect to", NULL, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_uint("port", "Port",
		"Port to connect to", 0, 65535, 0, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 3, g_param_spec_string("scheme", "Scheme",
		"URI scheme to use", NULL, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void g_network_address_init(GNetworkAddress *self)
{
	DTKNetworkAddressPriv *priv = g_new0(DTKNetworkAddressPriv, 1);
	priv->hostname = g_strdup("");
	priv->port = 0;
	self->priv = priv;
}

static GSocketConnectable *dtk_network_address_new_full(const gchar *hostname, guint16 port,
							const gchar *scheme)
{
	GNetworkAddress *self = g_object_new(G_TYPE_NETWORK_ADDRESS, NULL);
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(self);
	g_free(priv->hostname);
	priv->hostname = g_strdup(hostname ? hostname : "");
	priv->port = port;
	g_free(priv->scheme);
	priv->scheme = scheme ? g_strdup(scheme) : NULL;
	return G_SOCKET_CONNECTABLE(self);
}

GSocketConnectable *g_network_address_new(const gchar *hostname, guint16 port)
{
	if (!hostname)
		return NULL;
	return dtk_network_address_new_full(hostname, port, NULL);
}

GSocketConnectable *g_network_address_new_loopback(guint16 port)
{
	return g_network_address_new("localhost", port);
}

GSocketConnectable *g_network_address_parse(const gchar *host_and_port, guint16 default_port,
					    GError **error)
{
	if (!host_and_port || !*host_and_port) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "host_and_port is empty");
		return NULL;
	}
	gchar *host = NULL;
	const gchar *port_str = NULL;
	if (host_and_port[0] == '[') {
		const gchar *close = strchr(host_and_port, ']');
		if (!close) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						    "Invalid IPv6 host");
			return NULL;
		}
		host = g_strndup(host_and_port + 1, (gsize)(close - host_and_port - 1));
		if (close[1] == ':')
			port_str = close + 2;
	} else {
		const gchar *colon = strrchr(host_and_port, ':');
		const gchar *first = strchr(host_and_port, ':');
		if (colon && colon == first) {
			host = g_strndup(host_and_port, (gsize)(colon - host_and_port));
			port_str = colon + 1;
		} else {
			host = g_strdup(host_and_port);
		}
	}
	guint16 port = default_port;
	if (port_str && *port_str) {
		gchar *end = NULL;
		gulong v = g_ascii_strtoull(port_str, &end, 10);
		if (!end || *end || v > 65535) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						    "Invalid port number");
			g_free(host);
			return NULL;
		}
		port = (guint16)v;
	}
	GSocketConnectable *res = dtk_network_address_new_full(host, port, NULL);
	g_free(host);
	return res;
}

GSocketConnectable *g_network_address_parse_uri(const gchar *uri, guint16 default_port,
						GError **error)
{
	if (!uri) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "URI is NULL");
		return NULL;
	}
	GUri *parsed = g_uri_parse(uri, G_URI_FLAGS_NONE, error);
	if (!parsed) {
		/* Allow host:port or host with no scheme. */
		return g_network_address_parse(uri, default_port, error);
	}
	const gchar *host = g_uri_get_host(parsed);
	int port = g_uri_get_port(parsed);
	const gchar *scheme = g_uri_get_scheme(parsed);
	if (!host) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "URI has no host");
		g_uri_unref(parsed);
		return NULL;
	}
	if (port < 0) {
		if (!g_strcmp0(scheme, "https") || !g_strcmp0(scheme, "wss"))
			port = 443;
		else if (!g_strcmp0(scheme, "http") || !g_strcmp0(scheme, "ws"))
			port = 80;
		else
			port = default_port;
	}
	GSocketConnectable *res = dtk_network_address_new_full(host, (guint16)port, scheme);
	g_uri_unref(parsed);
	return res;
}

const gchar *g_network_address_get_hostname(GNetworkAddress *addr)
{
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(addr);
	return priv ? priv->hostname : NULL;
}
guint16 g_network_address_get_port(GNetworkAddress *addr)
{
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(addr);
	return priv ? priv->port : 0;
}
const gchar *g_network_address_get_scheme(GNetworkAddress *addr)
{
	DTKNetworkAddressPriv *priv = dtk_net_addr_priv(addr);
	return priv ? priv->scheme : NULL;
}

/* ------------------------------------------------------------------ */
/* GNetworkService                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *service;
	gchar *protocol;
	gchar *domain;
	gchar *scheme;
} DTKNetworkServicePriv;

static void dtk_network_service_connectable_iface_init(GSocketConnectableIface *iface);

G_DEFINE_TYPE_WITH_CODE(GNetworkService, g_network_service, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_SOCKET_CONNECTABLE,
					      dtk_network_service_connectable_iface_init))

static DTKNetworkServicePriv *dtk_net_service_priv(GNetworkService *self)
{
	return self ? self->priv : NULL;
}

static GSocketAddressEnumerator *dtk_net_service_enumerate(GSocketConnectable *connectable)
{
	GNetworkService *self = G_NETWORK_SERVICE(connectable);
	DTKNetworkServicePriv *priv = dtk_net_service_priv(self);
	if (!priv)
		return NULL;
	DTKNetworkAddressEnumerator *en = g_object_new(dtk_network_address_enumerator_get_type(), NULL);
	en->hostname = g_strdup(priv->domain);
	en->service_or_port = g_strdup(priv->service);
	return G_SOCKET_ADDRESS_ENUMERATOR(en);
}

static gchar *dtk_net_service_to_string(GSocketConnectable *connectable)
{
	GNetworkService *self = G_NETWORK_SERVICE(connectable);
	DTKNetworkServicePriv *priv = dtk_net_service_priv(self);
	if (!priv)
		return NULL;
	return g_strdup_printf("%s.%s.%s", priv->service ? priv->service : "",
			       priv->protocol ? priv->protocol : "",
			       priv->domain ? priv->domain : "");
}

static void dtk_network_service_connectable_iface_init(GSocketConnectableIface *iface)
{
	iface->enumerate = dtk_net_service_enumerate;
	iface->proxy_enumerate = dtk_net_service_enumerate;
	iface->to_string = dtk_net_service_to_string;
}

static void g_network_service_finalize(GObject *object)
{
	GNetworkService *self = (GNetworkService *)object;
	DTKNetworkServicePriv *priv = dtk_net_service_priv(self);
	if (priv) {
		g_free(priv->service);
		g_free(priv->protocol);
		g_free(priv->domain);
		g_free(priv->scheme);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_network_service_parent_class)->finalize(object);
}

static void g_network_service_class_init(GNetworkServiceClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_network_service_finalize;
}
static void g_network_service_init(GNetworkService *self)
{
	self->priv = g_new0(DTKNetworkServicePriv, 1);
}

GSocketConnectable *g_network_service_new(const gchar *service, const gchar *protocol,
					  const gchar *domain)
{
	if (!service || !protocol || !domain)
		return NULL;
	GNetworkService *self = g_object_new(G_TYPE_NETWORK_SERVICE, NULL);
	DTKNetworkServicePriv *priv = dtk_net_service_priv(self);
	priv->service = g_strdup(service);
	priv->protocol = g_strdup(protocol);
	priv->domain = g_strdup(domain);
	return G_SOCKET_CONNECTABLE(self);
}
const gchar *g_network_service_get_service(GNetworkService *srv)
{
	DTKNetworkServicePriv *p = dtk_net_service_priv(srv);
	return p ? p->service : NULL;
}
const gchar *g_network_service_get_protocol(GNetworkService *srv)
{
	DTKNetworkServicePriv *p = dtk_net_service_priv(srv);
	return p ? p->protocol : NULL;
}
const gchar *g_network_service_get_domain(GNetworkService *srv)
{
	DTKNetworkServicePriv *p = dtk_net_service_priv(srv);
	return p ? p->domain : NULL;
}
const gchar *g_network_service_get_scheme(GNetworkService *srv)
{
	DTKNetworkServicePriv *p = dtk_net_service_priv(srv);
	return p ? p->scheme : NULL;
}
void g_network_service_set_scheme(GNetworkService *srv, const gchar *scheme)
{
	DTKNetworkServicePriv *p = dtk_net_service_priv(srv);
	if (!p)
		return;
	g_free(p->scheme);
	p->scheme = g_strdup(scheme);
}

/* ------------------------------------------------------------------ */
/* GResolver                                                            */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-resolver-error-quark, g_resolver_error)

typedef struct {
	guint timeout_ms;
} DTKResolverPriv;

static void resolver_lookup_by_name_async_default(GResolver *resolver, const gchar *hostname,
						  GCancellable *cancellable,
						  GAsyncReadyCallback callback, gpointer user_data);
static GList *resolver_lookup_by_name_finish_default(GResolver *resolver, GAsyncResult *result,
						     GError **error);
static void resolver_lookup_by_address_async_default(GResolver *resolver, GInetAddress *address,
						     GCancellable *cancellable,
						     GAsyncReadyCallback callback,
						     gpointer user_data);
static gchar *resolver_lookup_by_address_finish_default(GResolver *resolver, GAsyncResult *result,
							GError **error);

G_DEFINE_TYPE(GResolver, g_resolver, G_TYPE_OBJECT)

static GList *dtk_resolver_lookup_by_name_internal(GResolver *resolver, const gchar *hostname,
						   GResolverNameLookupFlags flags,
						   GCancellable *cancellable, GError **error)
{
	(void)resolver;
	if (!hostname || !*hostname) {
		if (error && !*error)
			g_set_error_literal(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_INTERNAL,
					    "Hostname is empty");
		return NULL;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	struct addrinfo hints;
	memset(&hints, 0, sizeof(hints));
	hints.ai_socktype = SOCK_STREAM;
	if (flags & G_RESOLVER_NAME_LOOKUP_FLAGS_IPV4_ONLY)
		hints.ai_family = AF_INET;
	else if (flags & G_RESOLVER_NAME_LOOKUP_FLAGS_IPV6_ONLY)
		hints.ai_family = AF_INET6;
	else
		hints.ai_family = AF_UNSPEC;
	struct addrinfo *res = NULL;
	int rc = getaddrinfo(hostname, NULL, &hints, &res);
	if (rc != 0) {
		if (error && !*error) {
			GResolverError code = G_RESOLVER_ERROR_INTERNAL;
			if (rc == EAI_NONAME || rc == EAI_NODATA)
				code = G_RESOLVER_ERROR_NOT_FOUND;
			else if (rc == EAI_AGAIN || rc == EAI_SYSTEM)
				code = G_RESOLVER_ERROR_TEMPORARY_FAILURE;
			g_set_error(error, G_RESOLVER_ERROR, code, "Error resolving '%s': %s",
				    hostname, gai_strerror(rc));
		}
		return NULL;
	}
	GList *list = NULL;
	for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
		GSocketFamily fam = G_SOCKET_FAMILY_INVALID;
		const guint8 *bytes = NULL;
		if (ai->ai_family == AF_INET && ai->ai_addrlen >= sizeof(struct sockaddr_in)) {
			fam = G_SOCKET_FAMILY_IPV4;
			bytes = (const guint8 *)&((struct sockaddr_in *)ai->ai_addr)->sin_addr;
		} else if (ai->ai_family == AF_INET6 && ai->ai_addrlen >= sizeof(struct sockaddr_in6)) {
			fam = G_SOCKET_FAMILY_IPV6;
			bytes = (const guint8 *)&((struct sockaddr_in6 *)ai->ai_addr)->sin6_addr;
		}
		if (fam == G_SOCKET_FAMILY_INVALID || !bytes)
			continue;
		GInetAddress *addr = g_inet_address_new_from_bytes(bytes, fam);
		if (!addr)
			continue;
		gboolean duplicate = FALSE;
		for (GList *l = list; l; l = l->next) {
			if (g_inet_address_equal(l->data, addr)) {
				duplicate = TRUE;
				break;
			}
		}
		if (duplicate)
			g_object_unref(addr);
		else
			list = g_list_prepend(list, addr);
	}
	freeaddrinfo(res);
	list = g_list_reverse(list);
	if (!list && error && !*error)
		g_set_error(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_NOT_FOUND,
			    "No addresses found for '%s'", hostname);
	return list;
}

static GList *dtk_resolver_lookup_by_name(GResolver *resolver, const gchar *hostname,
					  GCancellable *cancellable, GError **error)
{
	return dtk_resolver_lookup_by_name_internal(resolver, hostname, 0, cancellable, error);
}

static GList *dtk_resolver_lookup_by_name_with_flags(GResolver *resolver, const gchar *hostname,
						     GResolverNameLookupFlags flags,
						     GCancellable *cancellable, GError **error)
{
	return dtk_resolver_lookup_by_name_internal(resolver, hostname, flags, cancellable, error);
}

static gchar *dtk_resolver_lookup_by_address(GResolver *resolver, GInetAddress *address,
					     GCancellable *cancellable, GError **error)
{
	(void)resolver;
	if (!address) {
		if (error && !*error)
			g_set_error_literal(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_INTERNAL,
					    "address is NULL");
		return NULL;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof(ss));
	socklen_t len = 0;
	GSocketFamily fam = g_inet_address_get_family(address);
	if (fam == G_SOCKET_FAMILY_IPV4) {
		struct sockaddr_in *sin = (struct sockaddr_in *)&ss;
		sin->sin_family = AF_INET;
		memcpy(&sin->sin_addr, g_inet_address_to_bytes(address), 4);
		len = sizeof(*sin);
	} else if (fam == G_SOCKET_FAMILY_IPV6) {
		struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)&ss;
		sin6->sin6_family = AF_INET6;
		memcpy(&sin6->sin6_addr, g_inet_address_to_bytes(address), 16);
		len = sizeof(*sin6);
	} else {
		if (error && !*error)
			g_set_error_literal(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_INTERNAL,
					    "Unsupported address family");
		return NULL;
	}
	char host[NI_MAXHOST];
	int rc = getnameinfo((struct sockaddr *)&ss, len, host, sizeof(host), NULL, 0, 0);
	if (rc != 0) {
		if (error && !*error)
			g_set_error(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_NOT_FOUND,
				    "Error reverse-resolving address: %s", gai_strerror(rc));
		return NULL;
	}
	return g_strdup(host);
}

static GList *dtk_resolver_lookup_service_vfunc(GResolver *resolver, const gchar *rrname,
						GCancellable *cancellable, GError **error)
{
	(void)resolver; (void)rrname; (void)cancellable;
	if (error && !*error)
		g_set_error_literal(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_INTERNAL,
				    "SRV lookup is not supported in DTK");
	return NULL;
}
static GList *dtk_resolver_lookup_records(GResolver *resolver, const gchar *rrname,
					  GResolverRecordType record_type,
					  GCancellable *cancellable, GError **error)
{
	(void)resolver; (void)rrname; (void)record_type; (void)cancellable;
	if (error && !*error)
		g_set_error_literal(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_INTERNAL,
				    "DNS record lookup is not supported in DTK");
	return NULL;
}

typedef struct {
	GResolver *resolver;
	gchar *hostname;
	GInetAddress *address;
	GResolverNameLookupFlags flags;
	guint mode; /* 0 name, 1 address */
} DTKResolverTaskData;

static void dtk_resolver_task_data_free(gpointer p)
{
	DTKResolverTaskData *d = p;
	g_clear_object(&d->resolver);
	g_free(d->hostname);
	g_clear_object(&d->address);
	g_free(d);
}

static void dtk_resolver_name_worker(GTask *task, gpointer source, gpointer data, GCancellable *cancellable)
{
	(void)source;
	DTKResolverTaskData *d = data;
	GError *error = NULL;
	GList *list = dtk_resolver_lookup_by_name_internal(d->resolver, d->hostname, d->flags,
							   cancellable, &error);
	if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, list, (GDestroyNotify)g_resolver_free_addresses);
}

static void dtk_resolver_address_worker(GTask *task, gpointer source, gpointer data, GCancellable *cancellable)
{
	(void)source;
	DTKResolverTaskData *d = data;
	GError *error = NULL;
	gchar *name = dtk_resolver_lookup_by_address(d->resolver, d->address, cancellable, &error);
	if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, name, g_free);
}

static void resolver_lookup_by_name_async_default(GResolver *resolver, const gchar *hostname,
						  GCancellable *cancellable,
						  GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(resolver, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)resolver_lookup_by_name_async_default);
	DTKResolverTaskData *d = g_new0(DTKResolverTaskData, 1);
	d->resolver = g_object_ref(resolver);
	d->hostname = g_strdup(hostname);
	g_task_set_task_data(task, d, dtk_resolver_task_data_free);
	g_task_run_in_thread(task, dtk_resolver_name_worker);
	g_object_unref(task);
}
static GList *resolver_lookup_by_name_finish_default(GResolver *resolver, GAsyncResult *result,
						     GError **error)
{
	(void)resolver;
	if (!g_task_is_valid(result, NULL)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}
static void resolver_lookup_by_address_async_default(GResolver *resolver, GInetAddress *address,
						     GCancellable *cancellable,
						     GAsyncReadyCallback callback,
						     gpointer user_data)
{
	GTask *task = g_task_new(resolver, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)resolver_lookup_by_address_async_default);
	DTKResolverTaskData *d = g_new0(DTKResolverTaskData, 1);
	d->resolver = g_object_ref(resolver);
	d->address = g_object_ref(address);
	g_task_set_task_data(task, d, dtk_resolver_task_data_free);
	g_task_run_in_thread(task, dtk_resolver_address_worker);
	g_object_unref(task);
}
static gchar *resolver_lookup_by_address_finish_default(GResolver *resolver, GAsyncResult *result,
							GError **error)
{
	(void)resolver;
	if (!g_task_is_valid(result, NULL)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}

static void g_resolver_finalize(GObject *object)
{
	GResolver *self = (GResolver *)object;
	g_free(self->priv);
	self->priv = NULL;
	G_OBJECT_CLASS(g_resolver_parent_class)->finalize(object);
}
static void g_resolver_class_init(GResolverClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_resolver_finalize;
	klass->lookup_by_name = dtk_resolver_lookup_by_name;
	klass->lookup_by_name_with_flags = dtk_resolver_lookup_by_name_with_flags;
	klass->lookup_by_address = dtk_resolver_lookup_by_address;
	klass->lookup_service = dtk_resolver_lookup_service_vfunc;
	klass->lookup_records = dtk_resolver_lookup_records;
}
static void g_resolver_init(GResolver *self)
{
	DTKResolverPriv *priv = g_new0(DTKResolverPriv, 1);
	priv->timeout_ms = 0;
	self->priv = priv;
}

static GResolver *dtk_resolver_default;
static GMutex dtk_resolver_lock;

GResolver *g_resolver_get_default(void)
{
	g_mutex_lock(&dtk_resolver_lock);
	if (!dtk_resolver_default)
		dtk_resolver_default = g_object_new(G_TYPE_RESOLVER, NULL);
	GResolver *r = dtk_resolver_default;
	g_mutex_unlock(&dtk_resolver_lock);
	return r;
}

void g_resolver_set_default(GResolver *resolver)
{
	g_mutex_lock(&dtk_resolver_lock);
	if (resolver)
		g_object_ref(resolver);
	g_clear_object(&dtk_resolver_default);
	dtk_resolver_default = resolver;
	g_mutex_unlock(&dtk_resolver_lock);
}

GList *g_resolver_lookup_by_name(GResolver *resolver, const gchar *hostname,
				 GCancellable *cancellable, GError **error)
{
	if (!resolver) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "resolver is NULL");
		return NULL;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_name)
		return klass->lookup_by_name(resolver, hostname, cancellable, error);
	return dtk_resolver_lookup_by_name(resolver, hostname, cancellable, error);
}

void g_resolver_lookup_by_name_async(GResolver *resolver, const gchar *hostname,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data)
{
	if (!resolver) {
		g_task_report_new_error(NULL, callback, user_data, g_resolver_lookup_by_name_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"resolver is NULL");
		return;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_name_async) {
		klass->lookup_by_name_async(resolver, hostname, cancellable, callback, user_data);
		return;
	}
	resolver_lookup_by_name_async_default(resolver, hostname, cancellable, callback, user_data);
}

GList *g_resolver_lookup_by_name_finish(GResolver *resolver, GAsyncResult *result, GError **error)
{
	if (!resolver || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_name_finish)
		return klass->lookup_by_name_finish(resolver, result, error);
	return resolver_lookup_by_name_finish_default(resolver, result, error);
}

void g_resolver_lookup_by_name_with_flags_async(GResolver *resolver, const gchar *hostname,
						GResolverNameLookupFlags flags,
						GCancellable *cancellable,
						GAsyncReadyCallback callback, gpointer user_data)
{
	if (!resolver) {
		g_task_report_new_error(NULL, callback, user_data,
					g_resolver_lookup_by_name_with_flags_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "resolver is NULL");
		return;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_name_with_flags_async) {
		klass->lookup_by_name_with_flags_async(resolver, hostname, flags, cancellable,
						       callback, user_data);
		return;
	}
	GTask *task = g_task_new(resolver, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_resolver_lookup_by_name_with_flags_async);
	DTKResolverTaskData *d = g_new0(DTKResolverTaskData, 1);
	d->resolver = g_object_ref(resolver);
	d->hostname = g_strdup(hostname);
	d->flags = flags;
	g_task_set_task_data(task, d, dtk_resolver_task_data_free);
	g_task_run_in_thread(task, dtk_resolver_name_worker);
	g_object_unref(task);
}

GList *g_resolver_lookup_by_name_with_flags_finish(GResolver *resolver, GAsyncResult *result,
						   GError **error)
{
	if (!resolver || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_name_with_flags_finish)
		return klass->lookup_by_name_with_flags_finish(resolver, result, error);
	return resolver_lookup_by_name_finish_default(resolver, result, error);
}

GList *g_resolver_lookup_by_name_with_flags(GResolver *resolver, const gchar *hostname,
					    GResolverNameLookupFlags flags,
					    GCancellable *cancellable, GError **error)
{
	if (!resolver) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "resolver is NULL");
		return NULL;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_name_with_flags)
		return klass->lookup_by_name_with_flags(resolver, hostname, flags, cancellable, error);
	return dtk_resolver_lookup_by_name_with_flags(resolver, hostname, flags, cancellable, error);
}

void g_resolver_free_addresses(GList *addresses)
{
	for (GList *l = addresses; l; l = l->next)
		if (l->data)
			g_object_unref(l->data);
	g_list_free(addresses);
}

gchar *g_resolver_lookup_by_address(GResolver *resolver, GInetAddress *address,
				    GCancellable *cancellable, GError **error)
{
	if (!resolver) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "resolver is NULL");
		return NULL;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_address)
		return klass->lookup_by_address(resolver, address, cancellable, error);
	return dtk_resolver_lookup_by_address(resolver, address, cancellable, error);
}

void g_resolver_lookup_by_address_async(GResolver *resolver, GInetAddress *address,
					GCancellable *cancellable, GAsyncReadyCallback callback,
					gpointer user_data)
{
	if (!resolver) {
		g_task_report_new_error(NULL, callback, user_data,
					g_resolver_lookup_by_address_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "resolver is NULL");
		return;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_address_async) {
		klass->lookup_by_address_async(resolver, address, cancellable, callback, user_data);
		return;
	}
	resolver_lookup_by_address_async_default(resolver, address, cancellable, callback, user_data);
}

gchar *g_resolver_lookup_by_address_finish(GResolver *resolver, GAsyncResult *result,
					   GError **error)
{
	if (!resolver || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	if (klass && klass->lookup_by_address_finish)
		return klass->lookup_by_address_finish(resolver, result, error);
	return resolver_lookup_by_address_finish_default(resolver, result, error);
}

GList *g_resolver_lookup_service(GResolver *resolver, const gchar *service, const gchar *protocol,
				 const gchar *domain, GCancellable *cancellable, GError **error)
{
	if (!resolver) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "resolver is NULL");
		return NULL;
	}
	char *rrname = g_strdup_printf("_%s._%s.%s", service ? service : "",
				       protocol ? protocol : "", domain ? domain : "");
	GResolverClass *klass = G_RESOLVER_GET_CLASS(resolver);
	GList *res = NULL;
	if (klass && klass->lookup_service)
		res = klass->lookup_service(resolver, rrname, cancellable, error);
	else if (error && !*error)
		g_set_error_literal(error, G_RESOLVER_ERROR, G_RESOLVER_ERROR_INTERNAL,
				    "SRV lookup is not supported in DTK");
	g_free(rrname);
	return res;
}

GList *g_resolver_lookup_records(GResolver *resolver, const gchar *rrname,
				 GResolverRecordType record_type, GCancellable *cancellable,
				 GError **error)
{
	GResolverClass *klass = resolver ? G_RESOLVER_GET_CLASS(resolver) : NULL;
	if (klass && klass->lookup_records)
		return klass->lookup_records(resolver, rrname, record_type, cancellable, error);
	return dtk_resolver_lookup_records(resolver, rrname, record_type, cancellable, error);
}

void g_resolver_free_targets(GList *targets)
{
	g_list_free_full(targets, g_free);
}

/* ------------------------------------------------------------------ */
/* GProxyResolver                                                       */
/* ------------------------------------------------------------------ */

static void g_proxy_resolver_default_init(GProxyResolverInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GProxyResolver, g_proxy_resolver, G_TYPE_OBJECT)

gboolean g_proxy_resolver_is_supported(GProxyResolver *resolver)
{
	if (!resolver)
		return FALSE;
	GProxyResolverInterface *iface = G_PROXY_RESOLVER_GET_IFACE(resolver);
	return iface && iface->is_supported ? iface->is_supported(resolver) : FALSE;
}

gchar **g_proxy_resolver_lookup(GProxyResolver *resolver, const gchar *uri,
				GCancellable *cancellable, GError **error)
{
	if (!resolver) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "resolver is NULL");
		return NULL;
	}
	GProxyResolverInterface *iface = G_PROXY_RESOLVER_GET_IFACE(resolver);
	if (!iface || !iface->lookup) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Proxy resolver is not supported");
		return NULL;
	}
	return iface->lookup(resolver, uri, cancellable, error);
}

typedef struct {
	GProxyResolver *resolver;
	gchar *uri;
} DTKProxyTaskData;

static void dtk_proxy_task_data_free(gpointer p)
{
	DTKProxyTaskData *d = p;
	g_clear_object(&d->resolver);
	g_free(d->uri);
	g_free(d);
}

static void dtk_proxy_lookup_worker(GTask *task, gpointer source, gpointer data,
				    GCancellable *cancellable)
{
	(void)source;
	DTKProxyTaskData *d = data;
	GError *error = NULL;
	gchar **proxies = g_proxy_resolver_lookup(d->resolver, d->uri, cancellable, &error);
	if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, proxies, (GDestroyNotify)g_strfreev);
}

void g_proxy_resolver_lookup_async(GProxyResolver *resolver, const gchar *uri,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	if (!resolver) {
		g_task_report_new_error(NULL, callback, user_data, g_proxy_resolver_lookup_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "resolver is NULL");
		return;
	}
	GProxyResolverInterface *iface = G_PROXY_RESOLVER_GET_IFACE(resolver);
	if (iface && iface->lookup_async) {
		iface->lookup_async(resolver, uri, cancellable, callback, user_data);
		return;
	}
	GTask *task = g_task_new(resolver, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_proxy_resolver_lookup_async);
	DTKProxyTaskData *d = g_new0(DTKProxyTaskData, 1);
	d->resolver = g_object_ref(resolver);
	d->uri = g_strdup(uri);
	g_task_set_task_data(task, d, dtk_proxy_task_data_free);
	g_task_run_in_thread(task, dtk_proxy_lookup_worker);
	g_object_unref(task);
}

gchar **g_proxy_resolver_lookup_finish(GProxyResolver *resolver, GAsyncResult *result,
				       GError **error)
{
	if (!resolver || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	GProxyResolverInterface *iface = G_PROXY_RESOLVER_GET_IFACE(resolver);
	if (iface && iface->lookup_finish)
		return iface->lookup_finish(resolver, result, error);
	if (!g_task_is_valid(result, resolver)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}

/* Default resolver: no proxies configured (direct connection). */
typedef struct { GObject parent_instance; } DTKProxyResolver;
typedef struct { GObjectClass parent_class; } DTKProxyResolverClass;
GType dtk_proxy_resolver_get_type(void);
static gboolean dtk_proxy_resolver_is_supported(GProxyResolver *r) { (void)r; return TRUE; }
static gchar **dtk_proxy_resolver_lookup(GProxyResolver *r, const gchar *uri,
					 GCancellable *cancellable, GError **error)
{
	(void)r; (void)uri;
	if (cancellable && g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	return g_new0(gchar *, 1);
}
static void dtk_proxy_resolver_iface_init(GProxyResolverInterface *iface)
{
	iface->is_supported = dtk_proxy_resolver_is_supported;
	iface->lookup = dtk_proxy_resolver_lookup;
}
G_DEFINE_TYPE_WITH_CODE(DTKProxyResolver, dtk_proxy_resolver, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_PROXY_RESOLVER,
					      dtk_proxy_resolver_iface_init))
static void dtk_proxy_resolver_class_init(DTKProxyResolverClass *klass) { (void)klass; }
static void dtk_proxy_resolver_init(DTKProxyResolver *self) { (void)self; }

static GProxyResolver *dtk_proxy_resolver_default;
static GMutex dtk_proxy_resolver_lock;

GProxyResolver *g_proxy_resolver_get_default(void)
{
	g_mutex_lock(&dtk_proxy_resolver_lock);
	if (!dtk_proxy_resolver_default)
		dtk_proxy_resolver_default = g_object_new(dtk_proxy_resolver_get_type(), NULL);
	GProxyResolver *r = dtk_proxy_resolver_default;
	g_mutex_unlock(&dtk_proxy_resolver_lock);
	return r;
}

/* ------------------------------------------------------------------ */
/* GProxy                                                               */
/* ------------------------------------------------------------------ */

static void g_proxy_default_init(GProxyInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GProxy, g_proxy, G_TYPE_OBJECT)

GProxy *g_proxy_get_default_for_protocol(const gchar *protocol)
{
	(void)protocol;
	return NULL;
}
GIOStream *g_proxy_connect(GProxy *proxy, GIOStream *connection, GProxyAddress *proxy_address,
			   GCancellable *cancellable, GError **error)
{
	(void)connection; (void)proxy_address; (void)cancellable;
	if (!proxy) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "proxy is NULL");
		return NULL;
	}
	GProxyInterface *iface = G_PROXY_GET_IFACE(proxy);
	if (iface && iface->connect)
		return iface->connect(proxy, connection, proxy_address, cancellable, error);
	if (error && !*error)
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "Proxy connections are not supported in DTK");
	return NULL;
}
gboolean g_proxy_supports_hostname(GProxy *proxy)
{
	if (!proxy)
		return FALSE;
	GProxyInterface *iface = G_PROXY_GET_IFACE(proxy);
	return iface && iface->supports_hostname ? iface->supports_hostname(proxy) : TRUE;
}

/* ------------------------------------------------------------------ */
/* GProxyAddress                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *protocol;
	gchar *dest_hostname;
	guint16 dest_port;
	gchar *username;
	gchar *password;
	gchar *uri;
} DTKProxyAddressPriv;

G_DEFINE_TYPE(GProxyAddress, g_proxy_address, G_TYPE_INET_SOCKET_ADDRESS)

static DTKProxyAddressPriv *dtk_proxy_addr_priv(GProxyAddress *self)
{
	return self ? self->proxy_priv : NULL;
}

static void g_proxy_address_finalize(GObject *object)
{
	GProxyAddress *self = (GProxyAddress *)object;
	DTKProxyAddressPriv *priv = dtk_proxy_addr_priv(self);
	if (priv) {
		g_free(priv->protocol);
		g_free(priv->dest_hostname);
		g_free(priv->username);
		g_free(priv->password);
		g_free(priv->uri);
		g_free(priv);
		self->proxy_priv = NULL;
	}
	G_OBJECT_CLASS(g_proxy_address_parent_class)->finalize(object);
}

static void g_proxy_address_class_init(GProxyAddressClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_proxy_address_finalize;
}
static void g_proxy_address_init(GProxyAddress *self)
{
	self->proxy_priv = NULL;
}

GSocketAddress *g_proxy_address_new(GInetAddress *inetaddr, guint16 port, const gchar *protocol,
				    const gchar *dest_hostname, guint16 dest_port,
				    const gchar *username, const gchar *password)
{
	if (!inetaddr || !protocol || !dest_hostname)
		return NULL;
	GProxyAddress *self = g_object_new(G_TYPE_PROXY_ADDRESS, NULL);
	dtk_inet_socket_address_set(&self->parent_instance, inetaddr, port);
	DTKProxyAddressPriv *priv = g_new0(DTKProxyAddressPriv, 1);
	priv->protocol = g_strdup(protocol);
	priv->dest_hostname = g_strdup(dest_hostname);
	priv->dest_port = dest_port;
	priv->username = g_strdup(username);
	priv->password = g_strdup(password);
	if (username) {
		priv->uri = g_strdup_printf("%s://%s%s%s@%s:%u", protocol, username,
					    password ? ":" : "", password ? password : "",
					    dest_hostname, (guint)dest_port);
	} else {
		priv->uri = g_strdup_printf("%s://%s:%u", protocol, dest_hostname,
					    (guint)dest_port);
	}
	self->proxy_priv = priv;
	return G_SOCKET_ADDRESS(self);
}

const gchar *g_proxy_address_get_protocol(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->protocol : NULL;
}
const gchar *g_proxy_address_get_destination_protocol(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->protocol : NULL;
}
const gchar *g_proxy_address_get_destination_hostname(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->dest_hostname : NULL;
}
guint16 g_proxy_address_get_destination_port(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->dest_port : 0;
}
const gchar *g_proxy_address_get_username(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->username : NULL;
}
const gchar *g_proxy_address_get_password(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->password : NULL;
}
const gchar *g_proxy_address_get_uri(GProxyAddress *proxy)
{
	DTKProxyAddressPriv *p = dtk_proxy_addr_priv(proxy);
	return p ? p->uri : NULL;
}

/* GProxyAddressEnumerator minimal placeholder. */
GType dtk_proxy_address_enumerator_get_type(void);
typedef struct { GSocketAddressEnumerator parent_instance; } DTKProxyAddressEnumerator;
typedef struct { GSocketAddressEnumeratorClass parent_class; } DTKProxyAddressEnumeratorClass;
GType g_proxy_address_enumerator_get_type(void);
static GSocketAddress *dtk_proxy_enum_next(GSocketAddressEnumerator *enumerator,
					   GCancellable *cancellable, GError **error)
{
	(void)enumerator;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	return NULL;
}
G_DEFINE_TYPE(DTKProxyAddressEnumerator, dtk_proxy_address_enumerator,
	      G_TYPE_SOCKET_ADDRESS_ENUMERATOR)
static void dtk_proxy_address_enumerator_class_init(DTKProxyAddressEnumeratorClass *klass)
{
	G_SOCKET_ADDRESS_ENUMERATOR_CLASS(klass)->next = dtk_proxy_enum_next;
}
static void dtk_proxy_address_enumerator_init(DTKProxyAddressEnumerator *self) { (void)self; }

GType g_proxy_address_enumerator_get_type(void)
{
	return dtk_proxy_address_enumerator_get_type();
}

/* ------------------------------------------------------------------ */
/* GSocketConnection as GIOStream: socket input/output streams         */
/* ------------------------------------------------------------------ */

typedef struct {
	GSocket *socket;
	gboolean closed;
} DTKSocketStreamPriv;

typedef struct _DTKSocketInputStream DTKSocketInputStream;
typedef struct _DTKSocketInputStreamClass DTKSocketInputStreamClass;
struct _DTKSocketInputStream {
	GInputStream parent_instance;
	DTKSocketStreamPriv priv;
};
struct _DTKSocketInputStreamClass { GInputStreamClass parent_class; };

GType dtk_socket_input_stream_get_type(void);
GType _g_socket_output_stream_get_type(void);
static void dtk_sock_in_pollable_init(GPollableInputStreamInterface *iface);
static void _g_socket_out_pollable_init(GPollableOutputStreamInterface *iface);
G_DEFINE_TYPE_WITH_CODE(DTKSocketInputStream, dtk_socket_input_stream, G_TYPE_INPUT_STREAM,
			G_IMPLEMENT_INTERFACE(G_TYPE_POLLABLE_INPUT_STREAM,
					      dtk_sock_in_pollable_init))
G_DEFINE_TYPE_WITH_CODE(GSocketOutputStream, _g_socket_output_stream, G_TYPE_OUTPUT_STREAM,
			G_IMPLEMENT_INTERFACE(G_TYPE_POLLABLE_OUTPUT_STREAM,
					      _g_socket_out_pollable_init))

typedef struct {
	GSource source;
	GPollFD pfd;
	gpointer stream;
	gboolean for_output;
} DTKSocketSource;

static gboolean dtk_socket_source_prepare(GSource *source, gint *timeout)
{
	DTKSocketSource *ss = (DTKSocketSource *)source;
	*timeout = -1;
	ss->pfd.revents = 0;
	return FALSE;
}

static gboolean dtk_socket_source_check(GSource *source)
{
	DTKSocketSource *ss = (DTKSocketSource *)source;
	if (ss->pfd.revents & (POLLIN | POLLOUT | POLLERR | POLLHUP | POLLNVAL))
		return TRUE;
	if (ss->for_output)
		return g_pollable_output_stream_is_writable(G_POLLABLE_OUTPUT_STREAM(ss->stream));
	return g_pollable_input_stream_is_readable(G_POLLABLE_INPUT_STREAM(ss->stream));
}

static gboolean dtk_socket_source_dispatch(GSource *source, GSourceFunc callback,
					   gpointer user_data)
{
	(void)source;
	return callback ? callback(user_data) : G_SOURCE_REMOVE;
}

static void dtk_socket_source_finalize(GSource *source)
{
	DTKSocketSource *ss = (DTKSocketSource *)source;
	g_clear_object(&ss->stream);
}

static GSourceFuncs dtk_socket_source_funcs = {
	.prepare = dtk_socket_source_prepare,
	.check = dtk_socket_source_check,
	.dispatch = dtk_socket_source_dispatch,
	.finalize = dtk_socket_source_finalize,
};

/* --- socket input stream --- */
static gssize dtk_socket_input_read(GInputStream *stream, void *buffer, gsize count,
				    GCancellable *cancellable, GError **error)
{
	DTKSocketInputStream *self = (DTKSocketInputStream *)stream;
	if (self->priv.closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (!self->priv.socket)
		return -1;
	if (count == 0)
		return 0;
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	return g_socket_receive(self->priv.socket, buffer, count, cancellable, error);
}

static gssize dtk_socket_input_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
				    GError **error)
{
	guint8 buf[4096];
	gsize done = 0;
	while (done < count) {
		gsize want = count - done < sizeof(buf) ? count - done : sizeof(buf);
		gssize n = g_input_stream_read(stream, buf, want, cancellable, error);
		if (n < 0)
			return done > 0 ? (gssize)done : -1;
		if (n == 0)
			break;
		done += (gsize)n;
	}
	return (gssize)done;
}

static gboolean dtk_socket_input_close(GInputStream *stream, GCancellable *cancellable,
				       GError **error)
{
	(void)cancellable; (void)error;
	DTKSocketInputStream *self = (DTKSocketInputStream *)stream;
	self->priv.closed = TRUE;
	return TRUE;
}

static void dtk_socket_input_finalize(GObject *object)
{
	DTKSocketInputStream *self = (DTKSocketInputStream *)object;
	g_clear_object(&self->priv.socket);
	G_OBJECT_CLASS(dtk_socket_input_stream_parent_class)->finalize(object);
}

static gboolean dtk_sock_in_can_poll(GPollableInputStream *stream)
{
	DTKSocketInputStream *self = (DTKSocketInputStream *)stream;
	return self->priv.socket && !self->priv.closed && g_socket_get_fd(self->priv.socket) >= 0;
}
static gboolean dtk_sock_in_is_readable(GPollableInputStream *stream)
{
	DTKSocketInputStream *self = (DTKSocketInputStream *)stream;
	if (!self->priv.socket || self->priv.closed)
		return FALSE;
	GIOCondition cond = g_socket_condition_check(self->priv.socket, G_IO_IN);
	return (cond & (G_IO_IN | G_IO_HUP | G_IO_ERR)) != 0;
}
static gssize dtk_sock_in_read_nonblocking(GPollableInputStream *stream, void *buffer,
					   gsize count, GError **error)
{
	DTKSocketInputStream *self = (DTKSocketInputStream *)stream;
	if (self->priv.closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (!self->priv.socket) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Socket is not connected");
		return -1;
	}
	if (count == 0)
		return 0;
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	for (;;) {
		int fd = g_socket_get_fd(self->priv.socket);
		ssize_t n = recv(fd, buffer, count, MSG_DONTWAIT);
		if (n >= 0)
			return (gssize)n;
		if (errno == EINTR)
			continue;
		if (errno == EAGAIN || errno == EWOULDBLOCK) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK,
						    "Resource temporarily unavailable");
			return -1;
		}
		dtk_io_set_error(error, errno, "Error receiving from socket");
		return -1;
	}
}
static GSource *dtk_sock_in_create_source(GPollableInputStream *stream, GCancellable *cancellable)
{
	(void)cancellable;
	DTKSocketInputStream *self = (DTKSocketInputStream *)stream;
	if (!dtk_sock_in_can_poll(stream))
		return NULL;
	DTKSocketSource *ss = (DTKSocketSource *)g_source_new(&dtk_socket_source_funcs,
							      sizeof(DTKSocketSource));
	ss->stream = g_object_ref(stream);
	ss->for_output = FALSE;
	ss->pfd.fd = g_socket_get_fd(self->priv.socket);
	ss->pfd.events = POLLIN;
	g_source_add_poll(&ss->source, &ss->pfd);
	return &ss->source;
}

static void dtk_sock_in_pollable_init(GPollableInputStreamInterface *iface)
{
	iface->can_poll = dtk_sock_in_can_poll;
	iface->is_readable = dtk_sock_in_is_readable;
	iface->read_nonblocking = dtk_sock_in_read_nonblocking;
	iface->create_source = dtk_sock_in_create_source;
}

static void dtk_socket_input_stream_class_init(DTKSocketInputStreamClass *klass)
{
	GInputStreamClass *ic = G_INPUT_STREAM_CLASS(klass);
	G_OBJECT_CLASS(klass)->finalize = dtk_socket_input_finalize;
	ic->read_fn = dtk_socket_input_read;
	ic->skip_fn = dtk_socket_input_skip;
	ic->close_fn = dtk_socket_input_close;
}
static void dtk_socket_input_stream_init(DTKSocketInputStream *self)
{
	self->priv.socket = NULL;
	self->priv.closed = FALSE;
}

static GInputStream *dtk_socket_input_stream_new(GSocket *socket)
{
	DTKSocketInputStream *self = g_object_new(dtk_socket_input_stream_get_type(), NULL);
	self->priv.socket = g_object_ref(socket);
	self->priv.closed = FALSE;
	return G_INPUT_STREAM(self);
}

/* --- socket output stream --- */
static gssize _g_socket_output_write(GOutputStream *stream, const void *buffer, gsize count,
				      GCancellable *cancellable, GError **error)
{
	GSocketOutputStream *self = (GSocketOutputStream *)stream;
	if (self->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (!self->socket)
		return -1;
	if (count == 0)
		return 0;
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	return g_socket_send(self->socket, buffer, count, cancellable, error);
}
static gboolean _g_socket_output_flush(GOutputStream *stream, GCancellable *cancellable,
					GError **error)
{
	(void)stream;
	(void)cancellable;
	(void)error;
	return TRUE;
}
static gboolean _g_socket_output_close(GOutputStream *stream, GCancellable *cancellable,
					GError **error)
{
	(void)cancellable; (void)error;
	GSocketOutputStream *self = (GSocketOutputStream *)stream;
	self->closed = TRUE;
	return TRUE;
}
static void _g_socket_output_finalize(GObject *object)
{
	GSocketOutputStream *self = (GSocketOutputStream *)object;
	g_clear_object(&self->socket);
	G_OBJECT_CLASS(_g_socket_output_stream_parent_class)->finalize(object);
}
static gboolean _g_socket_out_can_poll(GPollableOutputStream *stream)
{
	GSocketOutputStream *self = (GSocketOutputStream *)stream;
	return self->socket && !self->closed && g_socket_get_fd(self->socket) >= 0;
}
static gboolean _g_socket_out_is_writable(GPollableOutputStream *stream)
{
	GSocketOutputStream *self = (GSocketOutputStream *)stream;
	if (!self->socket || self->closed)
		return FALSE;
	GIOCondition cond = g_socket_condition_check(self->socket, G_IO_OUT);
	return (cond & (G_IO_OUT | G_IO_HUP | G_IO_ERR)) != 0;
}
static gssize _g_socket_out_write_nonblocking(GPollableOutputStream *stream, const void *buffer,
					     gsize count, GError **error)
{
	GSocketOutputStream *self = (GSocketOutputStream *)stream;
	if (self->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (!self->socket) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Socket is not connected");
		return -1;
	}
	if (count == 0)
		return 0;
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	for (;;) {
		int fd = g_socket_get_fd(self->socket);
		ssize_t n = send(fd, buffer, count, MSG_DONTWAIT | MSG_NOSIGNAL);
		if (n >= 0)
			return (gssize)n;
		if (errno == EINTR)
			continue;
		if (errno == EAGAIN || errno == EWOULDBLOCK) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK,
						    "Resource temporarily unavailable");
			return -1;
		}
		dtk_io_set_error(error, errno, "Error writing to socket");
		return -1;
	}
}
static GSource *_g_socket_out_create_source(GPollableOutputStream *stream,
					   GCancellable *cancellable)
{
	(void)cancellable;
	GSocketOutputStream *self = (GSocketOutputStream *)stream;
	if (!_g_socket_out_can_poll(stream))
		return NULL;
	DTKSocketSource *ss = (DTKSocketSource *)g_source_new(&dtk_socket_source_funcs,
							      sizeof(DTKSocketSource));
	ss->stream = g_object_ref(stream);
	ss->for_output = TRUE;
	ss->pfd.fd = g_socket_get_fd(self->socket);
	ss->pfd.events = POLLOUT;
	g_source_add_poll(&ss->source, &ss->pfd);
	return &ss->source;
}
static void _g_socket_out_pollable_init(GPollableOutputStreamInterface *iface)
{
	iface->can_poll = _g_socket_out_can_poll;
	iface->is_writable = _g_socket_out_is_writable;
	iface->write_nonblocking = _g_socket_out_write_nonblocking;
	iface->create_source = _g_socket_out_create_source;
}

static void _g_socket_output_stream_class_init(GSocketOutputStreamClass *klass)
{
	GOutputStreamClass *oc = G_OUTPUT_STREAM_CLASS(klass);
	G_OBJECT_CLASS(klass)->finalize = _g_socket_output_finalize;
	oc->write_fn = _g_socket_output_write;
	oc->flush = _g_socket_output_flush;
	oc->close_fn = _g_socket_output_close;
}
static void _g_socket_output_stream_init(GSocketOutputStream *self)
{
	self->socket = NULL;
	self->closed = FALSE;
}
GSocketOutputStream *_g_socket_output_stream_new(GSocket *socket)
{
	GSocketOutputStream *self = g_object_new(_g_socket_output_stream_get_type(), NULL);
	self->socket = socket ? g_object_ref(socket) : NULL;
	self->closed = FALSE;
	return self;
}

static GQuark dtk_socket_istream_quark(void)
{
	static GQuark q;
	if (!q) q = g_quark_from_static_string("dtk-socket-istream");
	return q;
}
static GQuark dtk_socket_ostream_quark(void)
{
	static GQuark q;
	if (!q) q = g_quark_from_static_string("dtk-socket-ostream");
	return q;
}

GInputStream *dtk_socket_connection_get_input_stream(GIOStream *stream)
{
	if (!stream)
		return NULL;
	GIOStream *wrapped = dtk_socket_connection_get_wrapped((GSocketConnection *)stream);
	if (wrapped)
		return g_io_stream_get_input_stream(wrapped);
	GInputStream *in = g_object_get_qdata(G_OBJECT(stream), dtk_socket_istream_quark());
	if (in)
		return in;
	GSocket *socket = g_socket_connection_get_socket((GSocketConnection *)stream);
	if (!socket)
		return NULL;
	in = dtk_socket_input_stream_new(socket);
	g_object_set_qdata_full(G_OBJECT(stream), dtk_socket_istream_quark(), in, g_object_unref);
	return in;
}

GOutputStream *dtk_socket_connection_get_output_stream(GIOStream *stream)
{
	if (!stream)
		return NULL;
	GIOStream *wrapped = dtk_socket_connection_get_wrapped((GSocketConnection *)stream);
	if (wrapped)
		return g_io_stream_get_output_stream(wrapped);
	GOutputStream *out = g_object_get_qdata(G_OBJECT(stream), dtk_socket_ostream_quark());
	if (out)
		return out;
	GSocket *socket = g_socket_connection_get_socket((GSocketConnection *)stream);
	if (!socket)
		return NULL;
	out = G_OUTPUT_STREAM(_g_socket_output_stream_new(socket));
	g_object_set_qdata_full(G_OBJECT(stream), dtk_socket_ostream_quark(), out, g_object_unref);
	return out;
}

gboolean dtk_socket_connection_close(GIOStream *stream, GCancellable *cancellable, GError **error)
{
	if (!stream)
		return FALSE;
	GSocketConnection *conn = (GSocketConnection *)stream;
	GIOStream *wrapped = dtk_socket_connection_get_wrapped(conn);
	if (wrapped) {
		gboolean ok = g_io_stream_close(wrapped, cancellable, error);
		GSocket *sk = g_socket_connection_get_socket(conn);
		if (sk)
			g_socket_close(sk, NULL);
		return ok;
	}
	GSocket *socket = g_socket_connection_get_socket(conn);
	DTKSocketInputStream *in = g_object_get_qdata(G_OBJECT(stream), dtk_socket_istream_quark());
	if (in)
		in->priv.closed = TRUE;
	GSocketOutputStream *out = g_object_get_qdata(G_OBJECT(stream), dtk_socket_ostream_quark());
	if (out)
		out->closed = TRUE;
	if (!socket)
		return TRUE;
	return g_socket_close(socket, error);
}

/* ------------------------------------------------------------------ */
/* GSocketConnection factory and client service helper                  */
/* ------------------------------------------------------------------ */

GSocketConnection *g_socket_connection_factory_create_connection(GSocket *socket)
{
	if (!socket)
		return NULL;
	return dtk_socket_connection_new(socket);
}

GType g_socket_connection_factory_lookup_type(GSocketFamily family, GSocketType type, gint protocol)
{
	(void)family; (void)type; (void)protocol;
	return G_TYPE_SOCKET_CONNECTION;
}

void g_socket_connection_factory_register_type(GType type, GSocketFamily family, GSocketType socket_type,
					       gint protocol)
{
	(void)type; (void)family; (void)socket_type; (void)protocol;
}

GSocketConnection *g_socket_client_connect_to_service(GSocketClient *client, const gchar *domain,
						      const gchar *service,
						      GCancellable *cancellable, GError **error)
{
	if (!client || !domain || !service) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	struct servent *se = getservbyname(service, "tcp");
	if (!se) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_HOST_NOT_FOUND,
				    "Unknown service '%s'", service);
		return NULL;
	}
	guint16 port = (guint16)ntohs((guint16)se->s_port);
	gchar *host_port = g_strdup_printf("%s:%u", domain, (guint)port);
	GSocketConnection *conn = g_socket_client_connect_to_host(client, host_port, port,
								   cancellable, error);
	g_free(host_port);
	return conn;
}

/* --- GSimpleProxyResolver --- */
typedef struct {
	gchar *default_proxy;
	gchar **ignore_hosts;
	GHashTable *uri_proxies; /* scheme -> proxy string */
} DTKSimpleProxyPriv;

static gboolean dtk_simple_proxy_is_supported(GProxyResolver *r) { (void)r; return TRUE; }

static gchar **dtk_simple_proxy_lookup(GProxyResolver *resolver, const gchar *uri,
				       GCancellable *cancellable, GError **error)
{
	(void)uri;
	if (cancellable && g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	GSimpleProxyResolver *self = G_SIMPLE_PROXY_RESOLVER(resolver);
	DTKSimpleProxyPriv *priv = self->priv;
	gchar **result = g_new0(gchar *, 2);
	if (priv && priv->default_proxy && *priv->default_proxy)
		result[0] = g_strdup(priv->default_proxy);
	return result;
}

static void dtk_simple_proxy_resolver_iface_init(GProxyResolverInterface *iface)
{
	iface->is_supported = dtk_simple_proxy_is_supported;
	iface->lookup = dtk_simple_proxy_lookup;
}

G_DEFINE_TYPE_WITH_CODE(GSimpleProxyResolver, g_simple_proxy_resolver, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_PROXY_RESOLVER,
					      dtk_simple_proxy_resolver_iface_init))

static void g_simple_proxy_resolver_finalize(GObject *object)
{
	GSimpleProxyResolver *self = (GSimpleProxyResolver *)object;
	DTKSimpleProxyPriv *priv = self->priv;
	if (priv) {
		g_free(priv->default_proxy);
		g_strfreev(priv->ignore_hosts);
		if (priv->uri_proxies)
			g_hash_table_unref(priv->uri_proxies);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_simple_proxy_resolver_parent_class)->finalize(object);
}
static void g_simple_proxy_resolver_class_init(GSimpleProxyResolverClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_simple_proxy_resolver_finalize;
}
static void g_simple_proxy_resolver_init(GSimpleProxyResolver *self)
{
	DTKSimpleProxyPriv *priv = g_new0(DTKSimpleProxyPriv, 1);
	priv->uri_proxies = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	self->priv = priv;
}

GProxyResolver *g_simple_proxy_resolver_new(const gchar *default_proxy, gchar **ignore_hosts)
{
	GSimpleProxyResolver *self = g_object_new(G_TYPE_SIMPLE_PROXY_RESOLVER, NULL);
	g_simple_proxy_resolver_set_default_proxy(self, default_proxy);
	g_simple_proxy_resolver_set_ignore_hosts(self, ignore_hosts);
	return G_PROXY_RESOLVER(self);
}
void g_simple_proxy_resolver_set_default_proxy(GSimpleProxyResolver *resolver, const gchar *default_proxy)
{
	if (!resolver || !resolver->priv)
		return;
	DTKSimpleProxyPriv *priv = resolver->priv;
	g_free(priv->default_proxy);
	priv->default_proxy = g_strdup(default_proxy);
}
void g_simple_proxy_resolver_set_ignore_hosts(GSimpleProxyResolver *resolver, gchar **ignore_hosts)
{
	if (!resolver || !resolver->priv)
		return;
	DTKSimpleProxyPriv *priv = resolver->priv;
	g_strfreev(priv->ignore_hosts);
	priv->ignore_hosts = ignore_hosts ? g_strdupv(ignore_hosts) : NULL;
}
void g_simple_proxy_resolver_set_uri_proxy(GSimpleProxyResolver *resolver, const gchar *uri_scheme,
					   const gchar *proxy)
{
	if (!resolver || !resolver->priv || !uri_scheme)
		return;
	DTKSimpleProxyPriv *priv = resolver->priv;
	if (proxy)
		g_hash_table_replace(priv->uri_proxies, g_strdup(uri_scheme), g_strdup(proxy));
	else
		g_hash_table_remove(priv->uri_proxies, uri_scheme);
}

typedef struct {
	GSource source;
	GSocket *socket;
	GIOCondition condition;
	GPollFD pollfd;
} DTKSocketWatch;

static gboolean dtk_socket_watch_prepare(GSource *source, gint *timeout_)
{
	(void)source;
	*timeout_ = -1;
	return FALSE;
}

static gboolean dtk_socket_watch_check(GSource *source)
{
	DTKSocketWatch *watch = (DTKSocketWatch *)source;
	return (watch->pollfd.revents & (watch->pollfd.events | POLLERR | POLLHUP | POLLNVAL)) != 0;
}

static gboolean dtk_socket_watch_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	DTKSocketWatch *watch = (DTKSocketWatch *)source;
	GIOCondition cond = 0;
	if (watch->pollfd.revents & POLLIN) cond |= G_IO_IN;
	if (watch->pollfd.revents & POLLPRI) cond |= G_IO_PRI;
	if (watch->pollfd.revents & POLLOUT) cond |= G_IO_OUT;
	if (watch->pollfd.revents & POLLERR) cond |= G_IO_ERR;
	if (watch->pollfd.revents & POLLHUP) cond |= G_IO_HUP;
	if (watch->pollfd.revents & POLLNVAL) cond |= G_IO_NVAL;
	watch->pollfd.revents = 0;
	if (!callback)
		return G_SOURCE_REMOVE;
	typedef gboolean (*SocketFunc)(GSocket *, GIOCondition, gpointer);
	SocketFunc fn = (SocketFunc)(void (*)(void))callback;
	return fn(watch->socket, cond, user_data) ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}

static void dtk_socket_watch_finalize(GSource *source)
{
	DTKSocketWatch *watch = (DTKSocketWatch *)source;
	if (watch->socket) {
		g_object_unref(watch->socket);
		watch->socket = NULL;
	}
}

static GSourceFuncs dtk_socket_watch_funcs = {
	.prepare = dtk_socket_watch_prepare,
	.check = dtk_socket_watch_check,
	.dispatch = dtk_socket_watch_dispatch,
	.finalize = dtk_socket_watch_finalize,
};

GSource *g_socket_create_source(GSocket *socket, GIOCondition condition,
				 GCancellable *cancellable)
{
	if (!socket)
		return NULL;
	(void)cancellable;
	DTKSocketWatch *watch = (DTKSocketWatch *)g_source_new(&dtk_socket_watch_funcs,
							      sizeof(DTKSocketWatch));
	watch->socket = g_object_ref(socket);
	watch->condition = condition;
	watch->pollfd.fd = g_socket_get_fd(socket);
	watch->pollfd.events = 0;
	if (condition & G_IO_IN) watch->pollfd.events |= POLLIN;
	if (condition & G_IO_PRI) watch->pollfd.events |= POLLPRI;
	if (condition & G_IO_OUT) watch->pollfd.events |= POLLOUT;
	watch->pollfd.events |= POLLERR | POLLHUP | POLLNVAL;
	g_source_add_poll((GSource *)watch, &watch->pollfd);
	return (GSource *)watch;
}

/* Minimal GUnixInputStream implementation. */
typedef struct {
	GUnixInputStream parent_instance;
	gint fd;
	gboolean close_fd;
	gboolean closed;
} DTKUnixInputStream;

typedef struct {
	GUnixInputStreamClass parent_class;
} DTKUnixInputStreamClass;

GType dtk_unix_input_stream_get_type(void);
G_DEFINE_TYPE(DTKUnixInputStream, dtk_unix_input_stream, G_TYPE_INPUT_STREAM)
#define DTK_TYPE_UNIX_INPUT_STREAM (dtk_unix_input_stream_get_type())

static gssize dtk_unix_input_stream_read(GInputStream *stream, void *buffer, gsize count,
					 GCancellable *cancellable, GError **error)
{
	DTKUnixInputStream *self = (DTKUnixInputStream *)stream;
	if (!self->fd || self->closed)
		return 0;
	(void)cancellable;
	ssize_t n = read(self->fd, buffer, count);
	if (n < 0) {
		dtk_io_set_error(error, errno, "Error reading from unix input stream");
		return -1;
	}
	return n;
}

static gssize dtk_unix_input_stream_skip(GInputStream *stream, gsize count,
					 GCancellable *cancellable, GError **error)
{
	DTKUnixInputStream *self = (DTKUnixInputStream *)stream;
	if (self->closed || self->fd < 0)
		return 0;
	(void)cancellable;
	off_t cur = lseek(self->fd, 0, SEEK_CUR);
	if (cur >= 0) {
		off_t next = lseek(self->fd, (off_t)count, SEEK_CUR);
		if (next >= 0)
			return (gssize)(next - cur);
	}
	char buf[4096];
	gsize total = 0;
	while (total < count) {
		gsize want = count - total;
		if (want > sizeof buf)
			want = sizeof buf;
		ssize_t n = read(self->fd, buf, want);
		if (n <= 0) {
			if (n < 0 && errno != EINTR) {
				dtk_io_set_error(error, errno, "Error skipping unix input stream");
				return -1;
			}
			break;
		}
		total += (gsize)n;
	}
	return (gssize)total;
}

static gboolean dtk_unix_input_stream_close(GInputStream *stream, GCancellable *cancellable,
					    GError **error)
{
	DTKUnixInputStream *self = (DTKUnixInputStream *)stream;
	(void)cancellable;
	if (self->closed)
		return TRUE;
	self->closed = TRUE;
	if (self->close_fd && self->fd >= 0) {
		if (close(self->fd) != 0) {
			dtk_io_set_error(error, errno, "Error closing unix input stream");
			return FALSE;
		}
	}
	return TRUE;
}

static void dtk_unix_input_stream_class_init(DTKUnixInputStreamClass *klass)
{
	GInputStreamClass *stream_class = G_INPUT_STREAM_CLASS(klass);
	stream_class->read_fn = dtk_unix_input_stream_read;
	stream_class->skip_fn = dtk_unix_input_stream_skip;
	stream_class->close_fn = dtk_unix_input_stream_close;
}

static void dtk_unix_input_stream_init(DTKUnixInputStream *self)
{
	(void)self;
}

GType g_unix_input_stream_get_type(void)
{
	return dtk_unix_input_stream_get_type();
}

GInputStream *g_unix_input_stream_new(gint fd, gboolean close_fd)
{
	DTKUnixInputStream *self = g_object_new(DTK_TYPE_UNIX_INPUT_STREAM, NULL);
	self->fd = fd;
	self->close_fd = close_fd;
	return G_INPUT_STREAM(self);
}

void g_unix_input_stream_set_close_fd(GUnixInputStream *stream, gboolean close_fd)
{
	((DTKUnixInputStream *)stream)->close_fd = close_fd;
}

gboolean g_unix_input_stream_get_close_fd(GUnixInputStream *stream)
{
	return ((DTKUnixInputStream *)stream)->close_fd;
}

gint g_unix_input_stream_get_fd(GUnixInputStream *stream)
{
	return ((DTKUnixInputStream *)stream)->fd;
}
