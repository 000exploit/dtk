/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO sockets: GSocketAddress/GInetAddress/GInetSocketAddress/
 * GUnixSocketAddress, GSocket, GSocketClient, GSocketConnection and
 * GSocketListener for local Unix and IPv4/IPv6 TCP/UDP sockets.
 */
#include "gio-private.h"
#include <gio/gunixconnection.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static gint dtk_family_to_af(GSocketFamily family)
{
	switch (family) {
	case G_SOCKET_FAMILY_IPV4: return AF_INET;
	case G_SOCKET_FAMILY_IPV6: return AF_INET6;
	case G_SOCKET_FAMILY_UNIX: return AF_UNIX;
	default: return -1;
	}
}

static GSocketFamily dtk_af_to_family(gint af)
{
	switch (af) {
	case AF_INET: return G_SOCKET_FAMILY_IPV4;
	case AF_INET6: return G_SOCKET_FAMILY_IPV6;
	case AF_UNIX: return G_SOCKET_FAMILY_UNIX;
	default: return G_SOCKET_FAMILY_INVALID;
	}
}

static gint dtk_type_to_sock(GSocketType type)
{
	switch (type) {
	case G_SOCKET_TYPE_STREAM: return SOCK_STREAM;
	case G_SOCKET_TYPE_DATAGRAM: return SOCK_DGRAM;
	case G_SOCKET_TYPE_SEQPACKET: return SOCK_SEQPACKET;
	default: return -1;
	}
}

/* ------------------------------------------------------------------ */
/* GSocketAddress                                                      */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GSocketAddress, g_socket_address, G_TYPE_OBJECT)

static void g_socket_address_class_init(GSocketAddressClass *klass)
{
	(void)klass;
}

static void g_socket_address_init(GSocketAddress *self)
{
	(void)self;
}

GSocketFamily g_socket_address_get_family(GSocketAddress *address)
{
	if (!address)
		return G_SOCKET_FAMILY_INVALID;
	GSocketAddressClass *klass = G_SOCKET_ADDRESS_GET_CLASS(address);
	return klass && klass->get_family ? klass->get_family(address) :
					    G_SOCKET_FAMILY_INVALID;
}

gssize g_socket_address_get_native_size(GSocketAddress *address)
{
	if (!address)
		return -1;
	GSocketAddressClass *klass = G_SOCKET_ADDRESS_GET_CLASS(address);
	return klass && klass->get_native_size ? klass->get_native_size(address) : -1;
}

gboolean g_socket_address_to_native(GSocketAddress *address, gpointer dest, gsize destlen,
				    GError **error)
{
	if (!address || !dest) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket address");
		return FALSE;
	}
	GSocketAddressClass *klass = G_SOCKET_ADDRESS_GET_CLASS(address);
	if (!klass || !klass->to_native) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Socket address type is not supported");
		return FALSE;
	}
	return klass->to_native(address, dest, destlen, error);
}

/* ------------------------------------------------------------------ */
/* GInetAddress                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
	GSocketFamily family;
	guint8 bytes[16];
	gsize len;
} DTKInetAddressPriv;

G_DEFINE_TYPE(GInetAddress, g_inet_address, G_TYPE_OBJECT)

static void g_inet_address_finalize(GObject *object)
{
	GInetAddress *self = (GInetAddress *)object;
	g_free(self->priv);
	self->priv = NULL;
	G_OBJECT_CLASS(g_inet_address_parent_class)->finalize(object);
}

static void g_inet_address_class_init(GInetAddressClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_inet_address_finalize;
}

static void g_inet_address_init(GInetAddress *self)
{
	self->priv = g_new0(DTKInetAddressPriv, 1);
}

GInetAddress *g_inet_address_new_from_bytes(const guint8 *bytes, GSocketFamily family)
{
	if (!bytes || (family != G_SOCKET_FAMILY_IPV4 && family != G_SOCKET_FAMILY_IPV6))
		return NULL;
	GInetAddress *addr = g_object_new(G_TYPE_INET_ADDRESS, NULL);
	DTKInetAddressPriv *priv = addr->priv;
	priv->family = family;
	priv->len = family == G_SOCKET_FAMILY_IPV4 ? 4 : 16;
	memcpy(priv->bytes, bytes, priv->len);
	return addr;
}

GInetAddress *g_inet_address_new_from_string(const gchar *string)
{
	if (!string)
		return NULL;
	guint8 buf[16];
	if (inet_pton(AF_INET, string, buf) == 1)
		return g_inet_address_new_from_bytes(buf, G_SOCKET_FAMILY_IPV4);
	if (inet_pton(AF_INET6, string, buf) == 1)
		return g_inet_address_new_from_bytes(buf, G_SOCKET_FAMILY_IPV6);
	return NULL;
}

GInetAddress *g_inet_address_new_loopback(GSocketFamily family)
{
	if (family == G_SOCKET_FAMILY_IPV4) {
		guint8 b[4] = { 127, 0, 0, 1 };
		return g_inet_address_new_from_bytes(b, family);
	}
	if (family == G_SOCKET_FAMILY_IPV6) {
		guint8 b[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
		return g_inet_address_new_from_bytes(b, family);
	}
	return NULL;
}

GInetAddress *g_inet_address_new_any(GSocketFamily family)
{
	if (family == G_SOCKET_FAMILY_IPV4) {
		guint8 b[4] = { 0, 0, 0, 0 };
		return g_inet_address_new_from_bytes(b, family);
	}
	if (family == G_SOCKET_FAMILY_IPV6) {
		guint8 b[16] = { 0 };
		return g_inet_address_new_from_bytes(b, family);
	}
	return NULL;
}

const guint8 *g_inet_address_to_bytes(GInetAddress *address)
{
	if (!address || !address->priv)
		return NULL;
	return ((DTKInetAddressPriv *)address->priv)->bytes;
}

gsize g_inet_address_get_native_size(GInetAddress *address)
{
	if (!address || !address->priv)
		return 0;
	return ((DTKInetAddressPriv *)address->priv)->len;
}

GSocketFamily g_inet_address_get_family(GInetAddress *address)
{
	if (!address || !address->priv)
		return G_SOCKET_FAMILY_INVALID;
	return ((DTKInetAddressPriv *)address->priv)->family;
}

gchar *g_inet_address_to_string(GInetAddress *address)
{
	if (!address || !address->priv)
		return NULL;
	DTKInetAddressPriv *priv = address->priv;
	char buf[INET6_ADDRSTRLEN];
	int af = priv->family == G_SOCKET_FAMILY_IPV4 ? AF_INET : AF_INET6;
	if (!inet_ntop(af, priv->bytes, buf, sizeof(buf)))
		return NULL;
	return g_strdup(buf);
}

gboolean g_inet_address_equal(GInetAddress *address, GInetAddress *other_address)
{
	if (address == other_address)
		return TRUE;
	if (!address || !other_address || !address->priv || !other_address->priv)
		return FALSE;
	DTKInetAddressPriv *a = address->priv;
	DTKInetAddressPriv *b = other_address->priv;
	return a->family == b->family && a->len == b->len &&
	       memcmp(a->bytes, b->bytes, a->len) == 0;
}

gboolean g_inet_address_get_is_any(GInetAddress *address)
{
	if (!address || !address->priv)
		return FALSE;
	DTKInetAddressPriv *priv = address->priv;
	for (gsize i = 0; i < priv->len; i++)
		if (priv->bytes[i] != 0)
			return FALSE;
	return TRUE;
}

gboolean g_inet_address_get_is_loopback(GInetAddress *address)
{
	if (!address || !address->priv)
		return FALSE;
	DTKInetAddressPriv *priv = address->priv;
	if (priv->family == G_SOCKET_FAMILY_IPV4)
		return priv->bytes[0] == 127;
	if (priv->family == G_SOCKET_FAMILY_IPV6) {
		for (int i = 0; i < 15; i++)
			if (priv->bytes[i] != 0)
				return FALSE;
		return priv->bytes[15] == 1;
	}
	return FALSE;
}

gboolean g_inet_address_get_is_multicast(GInetAddress *address)
{
	if (!address || !address->priv)
		return FALSE;
	DTKInetAddressPriv *priv = address->priv;
	if (priv->family == G_SOCKET_FAMILY_IPV4)
		return (priv->bytes[0] & 0xf0) == 0xe0;
	if (priv->family == G_SOCKET_FAMILY_IPV6)
		return priv->bytes[0] == 0xff;
	return FALSE;
}

gboolean g_inet_address_get_is_link_local(GInetAddress *address)
{
	if (!address || !address->priv)
		return FALSE;
	DTKInetAddressPriv *priv = address->priv;
	if (priv->family == G_SOCKET_FAMILY_IPV4)
		return priv->bytes[0] == 169 && priv->bytes[1] == 254;
	if (priv->family == G_SOCKET_FAMILY_IPV6)
		return priv->bytes[0] == 0xfe && (priv->bytes[1] & 0xc0) == 0x80;
	return FALSE;
}

gboolean g_inet_address_get_is_site_local(GInetAddress *address)
{
	if (!address || !address->priv)
		return FALSE;
	DTKInetAddressPriv *priv = address->priv;
	if (priv->family == G_SOCKET_FAMILY_IPV6)
		return priv->bytes[0] == 0xfe && (priv->bytes[1] & 0xc0) == 0xc0;
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* GInetSocketAddress                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GInetAddress *address;
	guint16 port;
	guint32 flowinfo;
	guint32 scope_id;
} DTKInetSocketAddressPriv;

static GSocketFamily inet_sa_get_family(GSocketAddress *address)
{
	GInetSocketAddress *self = (GInetSocketAddress *)address;
	DTKInetSocketAddressPriv *priv = self->priv;
	return priv->address ? g_inet_address_get_family(priv->address) :
			       G_SOCKET_FAMILY_INVALID;
}

static gssize inet_sa_get_native_size(GSocketAddress *address)
{
	GSocketFamily fam = inet_sa_get_family(address);
	if (fam == G_SOCKET_FAMILY_IPV4)
		return sizeof(struct sockaddr_in);
	if (fam == G_SOCKET_FAMILY_IPV6)
		return sizeof(struct sockaddr_in6);
	return -1;
}

static gboolean inet_sa_to_native(GSocketAddress *address, gpointer dest, gsize destlen,
				  GError **error)
{
	GInetSocketAddress *self = (GInetSocketAddress *)address;
	DTKInetSocketAddressPriv *priv = self->priv;
	if (!priv->address) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid address");
		return FALSE;
	}
	GSocketFamily fam = g_inet_address_get_family(priv->address);
	if (fam == G_SOCKET_FAMILY_IPV4) {
		if (destlen < sizeof(struct sockaddr_in)) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
						    "Destination buffer too small");
			return FALSE;
		}
		struct sockaddr_in *sin = dest;
		memset(sin, 0, sizeof(*sin));
		sin->sin_family = AF_INET;
		sin->sin_port = htons(priv->port);
		memcpy(&sin->sin_addr, g_inet_address_to_bytes(priv->address), 4);
		return TRUE;
	}
	if (fam == G_SOCKET_FAMILY_IPV6) {
		if (destlen < sizeof(struct sockaddr_in6)) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
						    "Destination buffer too small");
			return FALSE;
		}
		struct sockaddr_in6 *sin6 = dest;
		memset(sin6, 0, sizeof(*sin6));
		sin6->sin6_family = AF_INET6;
		sin6->sin6_port = htons(priv->port);
		sin6->sin6_flowinfo = priv->flowinfo;
		sin6->sin6_scope_id = priv->scope_id;
		memcpy(&sin6->sin6_addr, g_inet_address_to_bytes(priv->address), 16);
		return TRUE;
	}
	return FALSE;
}

static GSocketAddressEnumerator *dtk_socket_address_single_enumerate(GSocketConnectable *connectable)
{
	return dtk_socket_address_enumerator_new_single(G_SOCKET_ADDRESS(connectable));
}
static gchar *dtk_socket_address_single_to_string(GSocketConnectable *connectable)
{
	GSocketAddress *addr = G_SOCKET_ADDRESS(connectable);
	if (g_socket_address_get_family(addr) == G_SOCKET_FAMILY_UNIX) {
		GUnixSocketAddress *ua = G_UNIX_SOCKET_ADDRESS(addr);
		const gchar *p = g_unix_socket_address_get_path(ua);
		return g_strdup_printf("unix:%s", p ? p : "");
	}
	return g_strdup("");
}
static void dtk_socket_address_connectable_init(GSocketConnectableInterface *iface)
{
	iface->enumerate = dtk_socket_address_single_enumerate;
	iface->to_string = dtk_socket_address_single_to_string;
}
G_DEFINE_TYPE_WITH_CODE(GInetSocketAddress, g_inet_socket_address, G_TYPE_SOCKET_ADDRESS,
			G_IMPLEMENT_INTERFACE(G_TYPE_SOCKET_CONNECTABLE, dtk_socket_address_connectable_init))

static void g_inet_socket_address_finalize(GObject *object)
{
	GInetSocketAddress *self = (GInetSocketAddress *)object;
	DTKInetSocketAddressPriv *priv = self->priv;
	if (priv) {
		if (priv->address)
			g_object_unref(priv->address);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_inet_socket_address_parent_class)->finalize(object);
}

static void g_inet_socket_address_class_init(GInetSocketAddressClass *klass)
{
	GSocketAddressClass *sa_class = G_SOCKET_ADDRESS_CLASS(klass);
	sa_class->get_family = inet_sa_get_family;
	sa_class->get_native_size = inet_sa_get_native_size;
	sa_class->to_native = inet_sa_to_native;
	G_OBJECT_CLASS(klass)->finalize = g_inet_socket_address_finalize;
}

static void g_inet_socket_address_init(GInetSocketAddress *self)
{
	self->priv = g_new0(DTKInetSocketAddressPriv, 1);
}

void dtk_inet_socket_address_set(GInetSocketAddress *self, GInetAddress *address, guint16 port)
{
	if (!self || !self->priv || !address)
		return;
	DTKInetSocketAddressPriv *priv = self->priv;
	if (priv->address)
		g_object_unref(priv->address);
	priv->address = g_object_ref(address);
	priv->port = port;
}

GSocketAddress *g_inet_socket_address_new(GInetAddress *address, guint16 port)
{
	if (!address)
		return NULL;
	GInetSocketAddress *self = g_object_new(G_TYPE_INET_SOCKET_ADDRESS, NULL);
	DTKInetSocketAddressPriv *priv = self->priv;
	priv->address = g_object_ref(address);
	priv->port = port;
	return G_SOCKET_ADDRESS(self);
}

GSocketAddress *g_inet_socket_address_new_from_string(const char *address, guint port)
{
	GInetAddress *addr = g_inet_address_new_from_string(address);
	if (!addr)
		return NULL;
	GSocketAddress *sa = g_inet_socket_address_new(addr, (guint16)port);
	g_object_unref(addr);
	return sa;
}

GInetAddress *g_inet_socket_address_get_address(GInetSocketAddress *address)
{
	if (!address || !address->priv)
		return NULL;
	return ((DTKInetSocketAddressPriv *)address->priv)->address;
}

guint16 g_inet_socket_address_get_port(GInetSocketAddress *address)
{
	if (!address || !address->priv)
		return 0;
	return ((DTKInetSocketAddressPriv *)address->priv)->port;
}

/* ------------------------------------------------------------------ */
/* GUnixSocketAddress                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *path;
	gsize path_len;
	GUnixSocketAddressType type;
} DTKUnixSocketAddressPriv;

static GSocketFamily unix_sa_get_family(GSocketAddress *address)
{
	(void)address;
	return G_SOCKET_FAMILY_UNIX;
}

static gssize unix_sa_get_native_size(GSocketAddress *address)
{
	GUnixSocketAddress *self = (GUnixSocketAddress *)address;
	DTKUnixSocketAddressPriv *priv = self->priv;
	gsize base = G_STRUCT_OFFSET(struct sockaddr_un, sun_path);
	if (priv->path_len > G_MAXSSIZE - base - 1)
		return -1;
	return (gssize)(base + priv->path_len + 1);
}

static gboolean unix_sa_to_native(GSocketAddress *address, gpointer dest, gsize destlen,
				  GError **error)
{
	GUnixSocketAddress *self = (GUnixSocketAddress *)address;
	DTKUnixSocketAddressPriv *priv = self->priv;
	gsize base = G_STRUCT_OFFSET(struct sockaddr_un, sun_path);
	if (priv->path_len > sizeof(((struct sockaddr_un *)0)->sun_path) ||
	    (priv->type == G_UNIX_SOCKET_ADDRESS_PATH &&
	     priv->path_len + 1 > sizeof(((struct sockaddr_un *)0)->sun_path))) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
					    "Socket path does not fit in native address");
		return FALSE;
	}
	if (priv->path_len > G_MAXSIZE - base - 1) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
					    "Destination buffer too small");
		return FALSE;
	}
	gsize need = base + priv->path_len;
	if (priv->type == G_UNIX_SOCKET_ADDRESS_PATH)
		need += 1;
	if (need > destlen) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
					    "Destination buffer too small");
		return FALSE;
	}
	struct sockaddr_un *sun = dest;
	memset(sun, 0, destlen);
	sun->sun_family = AF_UNIX;
	if (priv->path_len > 0) {
		if (priv->type == G_UNIX_SOCKET_ADDRESS_ABSTRACT ||
		    priv->type == G_UNIX_SOCKET_ADDRESS_ABSTRACT_PADDED) {
			memcpy(sun->sun_path, priv->path, priv->path_len);
		} else {
			memcpy(sun->sun_path, priv->path, priv->path_len);
			sun->sun_path[priv->path_len] = '\0';
		}
	}
	return TRUE;
}

G_DEFINE_TYPE_WITH_CODE(GUnixSocketAddress, g_unix_socket_address, G_TYPE_SOCKET_ADDRESS,
			G_IMPLEMENT_INTERFACE(G_TYPE_SOCKET_CONNECTABLE, dtk_socket_address_connectable_init))

static void g_unix_socket_address_finalize(GObject *object)
{
	GUnixSocketAddress *self = (GUnixSocketAddress *)object;
	DTKUnixSocketAddressPriv *priv = self->priv;
	if (priv) {
		g_free(priv->path);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_unix_socket_address_parent_class)->finalize(object);
}

static void g_unix_socket_address_class_init(GUnixSocketAddressClass *klass)
{
	GSocketAddressClass *sa_class = G_SOCKET_ADDRESS_CLASS(klass);
	sa_class->get_family = unix_sa_get_family;
	sa_class->get_native_size = unix_sa_get_native_size;
	sa_class->to_native = unix_sa_to_native;
	G_OBJECT_CLASS(klass)->finalize = g_unix_socket_address_finalize;
}

static void g_unix_socket_address_init(GUnixSocketAddress *self)
{
	self->priv = g_new0(DTKUnixSocketAddressPriv, 1);
}

GSocketAddress *g_unix_socket_address_new(const gchar *path)
{
	return g_unix_socket_address_new_with_type(path, -1, G_UNIX_SOCKET_ADDRESS_PATH);
}

GSocketAddress *g_unix_socket_address_new_with_type(const gchar *path, gint path_len,
						    GUnixSocketAddressType type)
{
	if (!path)
		return NULL;
	if (path_len < 0)
		path_len = (gint)strlen(path);
	if (type == G_UNIX_SOCKET_ADDRESS_ABSTRACT ||
	    type == G_UNIX_SOCKET_ADDRESS_ABSTRACT_PADDED) {
		if (path_len == 0)
			type = G_UNIX_SOCKET_ADDRESS_ANONYMOUS;
	}
	GUnixSocketAddress *self = g_object_new(G_TYPE_UNIX_SOCKET_ADDRESS, NULL);
	DTKUnixSocketAddressPriv *priv = self->priv;
	priv->type = type;
	priv->path_len = (gsize)path_len;
	priv->path = g_malloc((gsize)path_len + 1);
	if (path_len > 0)
		memcpy(priv->path, path, (gsize)path_len);
	priv->path[priv->path_len] = '\0';
	return G_SOCKET_ADDRESS(self);
}

const char *g_unix_socket_address_get_path(GUnixSocketAddress *address)
{
	if (!address || !address->priv)
		return NULL;
	return ((DTKUnixSocketAddressPriv *)address->priv)->path;
}

gsize g_unix_socket_address_get_path_len(GUnixSocketAddress *address)
{
	if (!address || !address->priv)
		return 0;
	return ((DTKUnixSocketAddressPriv *)address->priv)->path_len;
}

GUnixSocketAddressType g_unix_socket_address_get_address_type(GUnixSocketAddress *address)
{
	if (!address || !address->priv)
		return G_UNIX_SOCKET_ADDRESS_INVALID;
	return ((DTKUnixSocketAddressPriv *)address->priv)->type;
}

gboolean g_unix_socket_address_abstract_names_supported(void)
{
	return TRUE;
}

GSocketAddress *g_socket_address_new_from_native(gpointer native, gsize len)
{
	if (!native || len < sizeof(sa_family_t))
		return NULL;
	struct sockaddr *sa = native;
	if (sa->sa_family == AF_INET && len >= sizeof(struct sockaddr_in)) {
		struct sockaddr_in *sin = native;
		GInetAddress *addr = g_inet_address_new_from_bytes(
			(const guint8 *)&sin->sin_addr, G_SOCKET_FAMILY_IPV4);
		GSocketAddress *res = g_inet_socket_address_new(addr, ntohs(sin->sin_port));
		g_object_unref(addr);
		return res;
	}
	if (sa->sa_family == AF_INET6 && len >= sizeof(struct sockaddr_in6)) {
		struct sockaddr_in6 *sin6 = native;
		GInetAddress *addr = g_inet_address_new_from_bytes(
			(const guint8 *)&sin6->sin6_addr, G_SOCKET_FAMILY_IPV6);
		GSocketAddress *res = g_inet_socket_address_new(addr, ntohs(sin6->sin6_port));
		g_object_unref(addr);
		return res;
	}
	if (sa->sa_family == AF_UNIX && len > G_STRUCT_OFFSET(struct sockaddr_un, sun_path)) {
		struct sockaddr_un *sun = native;
		if (len > sizeof(struct sockaddr_un))
			len = sizeof(struct sockaddr_un);
		gsize path_len = len - G_STRUCT_OFFSET(struct sockaddr_un, sun_path);
		const gchar *base = sun->sun_path;
		while (path_len > 0 && base[path_len - 1] == '\0' &&
		       sun->sun_path[0] != '\0')
			path_len--;
		if (sun->sun_path[0] == '\0') {
			/* abstract name */
			if (path_len > 0) {
				base++;
				path_len--;
			}
			return g_unix_socket_address_new_with_type(
				base, (gint)path_len, G_UNIX_SOCKET_ADDRESS_ABSTRACT);
		}
		return g_unix_socket_address_new_with_type(base, (gint)path_len,
							   G_UNIX_SOCKET_ADDRESS_PATH);
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* GSocket                                                             */
/* ------------------------------------------------------------------ */

typedef struct {
	gint fd;
	GSocketFamily family;
	GSocketType type;
	GSocketProtocol protocol;
	gboolean blocking;
	gboolean keepalive;
	gint listen_backlog;
	guint timeout;
	gboolean connected;
	gboolean closed;
} DTKSocketPriv;

static gint dtk_socket_timeout_us(GCancellable *cancellable, guint timeout_sec)
{
	if (timeout_sec > 0)
		return (gint)((gint64)timeout_sec * G_TIME_SPAN_SECOND);
	(void)cancellable;
	return -1;
}

/* Wait for events on fd.  Returns revents (>=0), -1 on error, -2 on timeout. */
static gint dtk_fd_wait(gint fd, short events, gint timeout_us, GCancellable *cancellable,
			GError **error)
{
	gint64 deadline = timeout_us >= 0 ? g_get_monotonic_time() + timeout_us : -1;
	gboolean first = TRUE;
	for (;;) {
		if (cancellable && g_cancellable_set_error_if_cancelled(cancellable, error))
			return -1;
		int wait_ms = -1;
		if (deadline >= 0) {
			gint64 remaining = deadline - g_get_monotonic_time();
			if (remaining < 0)
				remaining = 0;
			wait_ms = remaining > G_MAXINT * 1000LL ? G_MAXINT :
				  (int)((remaining + 999) / 1000);
			if (!first && remaining == 0 && timeout_us > 0)
				wait_ms = 0;
		} else if (cancellable) {
			wait_ms = 100;
		}
		struct pollfd pfd = { .fd = fd, .events = events, .revents = 0 };
		int rc = poll(&pfd, 1, wait_ms);
		if (rc > 0)
			return pfd.revents;
		if (rc < 0) {
			if (errno == EINTR)
				continue;
			dtk_io_set_error(error, errno, "Error polling socket");
			return -1;
		}
		first = FALSE;
		if (deadline >= 0 && g_get_monotonic_time() >= deadline) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT,
						    "Operation timed out");
			return -2;
		}
	}
}

G_DEFINE_TYPE(GSocket, g_socket, G_TYPE_OBJECT)

static void g_socket_finalize(GObject *object)
{
	GSocket *self = (GSocket *)object;
	DTKSocketPriv *priv = self->priv;
	if (priv) {
		if (!priv->closed && priv->fd >= 0)
			close(priv->fd);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_socket_parent_class)->finalize(object);
}

static void g_socket_class_init(GSocketClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_socket_finalize;
}

static void g_socket_init(GSocket *self)
{
	DTKSocketPriv *priv = g_new0(DTKSocketPriv, 1);
	priv->fd = -1;
	priv->blocking = TRUE;
	priv->listen_backlog = 10;
	self->priv = priv;
}

static GSocket *dtk_socket_wrap_fd(gint fd, GSocketFamily family, GSocketType type,
				   GSocketProtocol protocol, gboolean blocking, GError **error)
{
	GSocket *sock = g_object_new(G_TYPE_SOCKET, NULL);
	DTKSocketPriv *priv = sock->priv;
	priv->fd = fd;
	priv->family = family;
	priv->type = type;
	priv->protocol = protocol;
	priv->blocking = blocking;
	if (!blocking) {
		int flags = fcntl(fd, F_GETFL, 0);
		if (flags >= 0)
			fcntl(fd, F_SETFL, flags | O_NONBLOCK);
	}
	(void)error;
	return sock;
}

GSocket *g_socket_new(GSocketFamily family, GSocketType type, GSocketProtocol protocol,
		      GError **error)
{
	int af = dtk_family_to_af(family);
	int stype = dtk_type_to_sock(type);
	if (af < 0 || stype < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket family or type");
		return NULL;
	}
	int proto = 0;
	if (protocol > 0)
		proto = protocol;
	int fd = socket(af, stype | SOCK_CLOEXEC, proto);
	if (fd < 0) {
		dtk_io_set_error(error, errno, "Error creating socket");
		return NULL;
	}
	return dtk_socket_wrap_fd(fd, family, type, protocol, TRUE, error);
}

GSocket *g_socket_new_from_fd(gint fd, GError **error)
{
	if (fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid file descriptor");
		return NULL;
	}
	struct sockaddr_storage ss;
	socklen_t len = sizeof(ss);
	GSocketFamily family = G_SOCKET_FAMILY_INVALID;
	if (getsockname(fd, (struct sockaddr *)&ss, &len) == 0)
		family = dtk_af_to_family(ss.ss_family);
	int stype = 0;
	socklen_t slen = sizeof(stype);
	if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &stype, &slen) != 0)
		stype = 0;
	GSocketType type = G_SOCKET_TYPE_INVALID;
	if (stype == SOCK_STREAM) type = G_SOCKET_TYPE_STREAM;
	else if (stype == SOCK_DGRAM) type = G_SOCKET_TYPE_DATAGRAM;
	else if (stype == SOCK_SEQPACKET) type = G_SOCKET_TYPE_SEQPACKET;
	int flags = fcntl(fd, F_GETFL, 0);
	gboolean blocking = !(flags >= 0 && (flags & O_NONBLOCK));
	return dtk_socket_wrap_fd(fd, family, type, G_SOCKET_PROTOCOL_UNKNOWN, blocking, error);
}

int g_socket_get_fd(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->fd : -1;
}

GSocketFamily g_socket_get_family(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->family :
					G_SOCKET_FAMILY_INVALID;
}

GSocketType g_socket_get_socket_type(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->type :
					G_SOCKET_TYPE_INVALID;
}

GSocketProtocol g_socket_get_protocol(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->protocol :
					G_SOCKET_PROTOCOL_UNKNOWN;
}

static GSocketAddress *dtk_socket_get_addr(GSocket *socket, gboolean peer, GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return NULL;
	}
	DTKSocketPriv *priv = socket->priv;
	struct sockaddr_storage ss;
	socklen_t len = sizeof(ss);
	int rc = peer ? getpeername(priv->fd, (struct sockaddr *)&ss, &len) :
			getsockname(priv->fd, (struct sockaddr *)&ss, &len);
	if (rc != 0) {
		dtk_io_set_error(error, errno, "Error getting socket address");
		return NULL;
	}
	GSocketAddress *addr = g_socket_address_new_from_native(&ss, len);
	if (!addr && error && !*error)
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "Unsupported socket address family");
	return addr;
}

GSocketAddress *g_socket_get_local_address(GSocket *socket, GError **error)
{
	return dtk_socket_get_addr(socket, FALSE, error);
}

GSocketAddress *g_socket_get_remote_address(GSocket *socket, GError **error)
{
	return dtk_socket_get_addr(socket, TRUE, error);
}

void g_socket_set_blocking(GSocket *socket, gboolean blocking)
{
	if (!socket || !socket->priv)
		return;
	DTKSocketPriv *priv = socket->priv;
	priv->blocking = blocking ? TRUE : FALSE;
	if (priv->fd >= 0) {
		int flags = fcntl(priv->fd, F_GETFL, 0);
		if (flags >= 0) {
			if (priv->blocking)
				flags &= ~O_NONBLOCK;
			else
				flags |= O_NONBLOCK;
			fcntl(priv->fd, F_SETFL, flags);
		}
	}
}

gboolean g_socket_get_blocking(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->blocking : FALSE;
}

void g_socket_set_keepalive(GSocket *socket, gboolean keepalive)
{
	if (!socket || !socket->priv)
		return;
	DTKSocketPriv *priv = socket->priv;
	priv->keepalive = keepalive ? TRUE : FALSE;
	if (priv->fd >= 0) {
		int val = priv->keepalive ? 1 : 0;
		setsockopt(priv->fd, SOL_SOCKET, SO_KEEPALIVE, &val, sizeof(val));
	}
}

gboolean g_socket_get_keepalive(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->keepalive : FALSE;
}

gint g_socket_get_listen_backlog(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->listen_backlog : 0;
}

void g_socket_set_listen_backlog(GSocket *socket, gint backlog)
{
	if (socket && socket->priv)
		((DTKSocketPriv *)socket->priv)->listen_backlog = backlog;
}

guint g_socket_get_timeout(GSocket *socket)
{
	return socket && socket->priv ? ((DTKSocketPriv *)socket->priv)->timeout : 0;
}

void g_socket_set_timeout(GSocket *socket, guint timeout)
{
	if (socket && socket->priv)
		((DTKSocketPriv *)socket->priv)->timeout = timeout;
}

gboolean g_socket_is_connected(GSocket *socket)
{
	if (!socket || !socket->priv)
		return FALSE;
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0)
		return FALSE;
	if (priv->connected)
		return TRUE;
	struct sockaddr_storage ss;
	socklen_t len = sizeof(ss);
	return getpeername(priv->fd, (struct sockaddr *)&ss, &len) == 0;
}

gboolean g_socket_bind(GSocket *socket, GSocketAddress *address, gboolean allow_reuse,
		       GError **error)
{
	if (!socket || !socket->priv || !address) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return FALSE;
	}
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof(ss));
	if (!g_socket_address_to_native(address, &ss, sizeof(ss), error))
		return FALSE;
	gssize native_size = g_socket_address_get_native_size(address);
	if (native_size <= 0 || (gsize)native_size > sizeof(ss)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket address");
		return FALSE;
	}
	if (allow_reuse) {
		int one = 1;
		setsockopt(priv->fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	}
	if (bind(priv->fd, (struct sockaddr *)&ss, (socklen_t)native_size) != 0) {
		dtk_io_set_error(error, errno, "Error binding socket");
		return FALSE;
	}
	return TRUE;
}

gboolean g_socket_listen(GSocket *socket, GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return FALSE;
	}
	if (listen(priv->fd, priv->listen_backlog) != 0) {
		dtk_io_set_error(error, errno, "Error listening on socket");
		return FALSE;
	}
	return TRUE;
}

gboolean g_socket_connect(GSocket *socket, GSocketAddress *address, GCancellable *cancellable,
			  GError **error)
{
	if (!socket || !socket->priv || !address) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof(ss));
	if (!g_socket_address_to_native(address, &ss, sizeof(ss), error))
		return FALSE;
	gssize native_size = g_socket_address_get_native_size(address);
	if (native_size <= 0 || (gsize)native_size > sizeof(ss)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket address");
		return FALSE;
	}
	gint timeout_us = dtk_socket_timeout_us(cancellable, priv->timeout);
	int rc;
	for (;;) {
		rc = connect(priv->fd, (struct sockaddr *)&ss, (socklen_t)native_size);
		if (rc == 0) {
			priv->connected = TRUE;
			return TRUE;
		}
		if (errno == EINTR) {
			if (g_cancellable_set_error_if_cancelled(cancellable, error))
				return FALSE;
			continue;
		}
		if (errno == EINPROGRESS && !priv->blocking) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK,
						    "Socket connect would block");
			return FALSE;
		}
		if (errno == EINPROGRESS) {
			gint revents = dtk_fd_wait(priv->fd, POLLOUT,
						   timeout_us >= 0 ? timeout_us : -1,
						   cancellable, error);
			if (revents < 0)
				return FALSE;
			int so_error = 0;
			socklen_t slen = sizeof(so_error);
			if (getsockopt(priv->fd, SOL_SOCKET, SO_ERROR, &so_error, &slen) != 0)
				so_error = errno;
			if (so_error == 0) {
				priv->connected = TRUE;
				return TRUE;
			}
			dtk_io_set_error(error, so_error, "Error connecting to socket");
			return FALSE;
		}
		dtk_io_set_error(error, errno, "Error connecting to socket");
		return FALSE;
	}
}

gboolean g_socket_check_connect_result(GSocket *socket, GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	int so_error = 0;
	socklen_t len = sizeof(so_error);
	if (getsockopt(priv->fd, SOL_SOCKET, SO_ERROR, &so_error, &len) != 0) {
		dtk_io_set_error(error, errno, "Error checking connect result");
		return FALSE;
	}
	if (so_error != 0) {
		dtk_io_set_error(error, so_error, "Error connecting to socket");
		return FALSE;
	}
	priv->connected = TRUE;
	return TRUE;
}

gssize g_socket_get_available_bytes(GSocket *socket)
{
	if (!socket || !socket->priv)
		return -1;
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0)
		return -1;
	int avail = 0;
	if (ioctl(priv->fd, FIONREAD, &avail) != 0)
		return -1;
	return avail;
}

static short dtk_condition_to_poll(GIOCondition condition)
{
	short events = 0;
	if (condition & G_IO_IN) events |= POLLIN;
	if (condition & G_IO_OUT) events |= POLLOUT;
	if (condition & G_IO_PRI) events |= POLLPRI;
	if (condition & G_IO_ERR) events |= POLLERR;
	if (condition & G_IO_HUP) events |= POLLHUP;
	if (condition & G_IO_NVAL) events |= POLLNVAL;
	return events;
}

static GIOCondition dtk_poll_to_condition(short revents)
{
	GIOCondition c = 0;
	if (revents & POLLIN) c |= G_IO_IN;
	if (revents & POLLOUT) c |= G_IO_OUT;
	if (revents & POLLPRI) c |= G_IO_PRI;
	if (revents & POLLERR) c |= G_IO_ERR;
	if (revents & POLLHUP) c |= G_IO_HUP;
	if (revents & POLLNVAL) c |= G_IO_NVAL;
	return c;
}

GIOCondition g_socket_condition_check(GSocket *socket, GIOCondition condition)
{
	if (!socket || !socket->priv)
		return G_IO_NVAL;
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0)
		return G_IO_NVAL;
	struct pollfd pfd = { .fd = priv->fd, .events = dtk_condition_to_poll(condition),
			      .revents = 0 };
	int rc = poll(&pfd, 1, 0);
	if (rc < 0)
		return G_IO_ERR;
	return dtk_poll_to_condition(pfd.revents) & (condition | G_IO_ERR | G_IO_HUP | G_IO_NVAL);
}

gboolean g_socket_condition_timed_wait(GSocket *socket, GIOCondition condition,
				       gint64 timeout_us, GCancellable *cancellable,
				       GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return FALSE;
	}
	GIOCondition ready = g_socket_condition_check(socket, condition);
	if (ready & condition)
		return TRUE;
	gint64 deadline = timeout_us >= 0 ? g_get_monotonic_time() + timeout_us : -1;
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error))
			return FALSE;
		gint64 remaining = -1;
		if (deadline >= 0) {
			remaining = deadline - g_get_monotonic_time();
			if (remaining < 0)
				remaining = 0;
		}
		gint64 slice = remaining;
		if (cancellable && (slice < 0 || slice > 100000))
			slice = 100000;
		struct pollfd pfd = { .fd = priv->fd,
				      .events = dtk_condition_to_poll(condition), .revents = 0 };
		int wait_ms = slice < 0 ? -1 : (int)((slice + 999) / 1000);
		int rc = poll(&pfd, 1, wait_ms);
		if (rc > 0) {
			GIOCondition got = dtk_poll_to_condition(pfd.revents);
			if (got & (condition | G_IO_ERR | G_IO_HUP | G_IO_NVAL))
				return TRUE;
		} else if (rc < 0) {
			if (errno == EINTR)
				continue;
			dtk_io_set_error(error, errno, "Error polling socket");
			return FALSE;
		}
		if (deadline >= 0 && g_get_monotonic_time() >= deadline) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT,
						    "Operation timed out");
			return FALSE;
		}
	}
}

gboolean g_socket_condition_wait(GSocket *socket, GIOCondition condition,
				 GCancellable *cancellable, GError **error)
{
	return g_socket_condition_timed_wait(socket, condition, -1, cancellable, error);
}

GSocket *g_socket_accept(GSocket *socket, GCancellable *cancellable, GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return NULL;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return NULL;
	}
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error))
			return NULL;
		if (priv->blocking && (cancellable || priv->timeout > 0)) {
			gint revents = dtk_fd_wait(priv->fd, POLLIN,
						   dtk_socket_timeout_us(cancellable, priv->timeout),
						   cancellable, error);
			if (revents < 0)
				return NULL;
		}
		int fd = accept4(priv->fd, NULL, NULL, SOCK_CLOEXEC);
		if (fd >= 0) {
			GSocket *accepted = dtk_socket_wrap_fd(fd, priv->family, priv->type,
							       priv->protocol, TRUE, error);
			((DTKSocketPriv *)accepted->priv)->connected = TRUE;
			return accepted;
		}
		if (errno == EINTR) {
			if (g_cancellable_set_error_if_cancelled(cancellable, error))
				return NULL;
			continue;
		}
		dtk_io_set_error(error, errno, "Error accepting socket");
		return NULL;
	}
}

static gsize dtk_socket_io_wait(GSocket *socket, short events, GCancellable *cancellable,
				GError **error)
{
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return (gsize)-1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return (gsize)-1;
	if (priv->blocking && (cancellable || priv->timeout > 0)) {
		for (;;) {
			gint revents = dtk_fd_wait(priv->fd, events,
						   dtk_socket_timeout_us(cancellable, priv->timeout),
						   cancellable, error);
			if (revents < 0)
				return (gsize)-1;
			if (revents & events)
				break;
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
						    "Socket condition failed");
			return (gsize)-1;
		}
	}
	return 0;
}

gssize g_socket_receive(GSocket *socket, gchar *buffer, gsize size, GCancellable *cancellable,
			GError **error)
{
	if (!socket || !socket->priv || (!buffer && size > 0)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return -1;
	}
	if (size > G_MAXSSIZE)
		size = G_MAXSSIZE;
	if (dtk_socket_io_wait(socket, POLLIN, cancellable, error) == (gsize)-1)
		return -1;
	DTKSocketPriv *priv = socket->priv;
	for (;;) {
		ssize_t n = recv(priv->fd, buffer, size, 0);
		if (n >= 0)
			return n;
		if (errno == EINTR) {
			if (g_cancellable_set_error_if_cancelled(cancellable, error))
				return -1;
			continue;
		}
		dtk_io_set_error(error, errno, "Error receiving from socket");
		return -1;
	}
}

gssize g_socket_send(GSocket *socket, const gchar *buffer, gsize size, GCancellable *cancellable,
		     GError **error)
{
	if (!socket || !socket->priv || (!buffer && size > 0)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return -1;
	}
	if (size > G_MAXSSIZE)
		size = G_MAXSSIZE;
	if (dtk_socket_io_wait(socket, POLLOUT, cancellable, error) == (gsize)-1)
		return -1;
	DTKSocketPriv *priv = socket->priv;
	for (;;) {
		ssize_t n = send(priv->fd, buffer, size, MSG_NOSIGNAL);
		if (n >= 0)
			return n;
		if (errno == EINTR) {
			if (g_cancellable_set_error_if_cancelled(cancellable, error))
				return -1;
			continue;
		}
		dtk_io_set_error(error, errno, "Error sending to socket");
		return -1;
	}
}

gssize g_socket_receive_from(GSocket *socket, GSocketAddress **address, gchar *buffer, gsize size,
			     GCancellable *cancellable, GError **error)
{
	if (address)
		*address = NULL;
	if (!socket || !socket->priv || (!buffer && size > 0)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return -1;
	}
	if (size > G_MAXSSIZE)
		size = G_MAXSSIZE;
	if (dtk_socket_io_wait(socket, POLLIN, cancellable, error) == (gsize)-1)
		return -1;
	DTKSocketPriv *priv = socket->priv;
	struct sockaddr_storage ss;
	socklen_t slen = sizeof(ss);
	for (;;) {
		ssize_t n = recvfrom(priv->fd, buffer, size, 0, (struct sockaddr *)&ss, &slen);
		if (n >= 0) {
			if (address)
				*address = g_socket_address_new_from_native(&ss, slen);
			return n;
		}
		if (errno == EINTR)
			continue;
		dtk_io_set_error(error, errno, "Error receiving from socket");
		return -1;
	}
}

gssize g_socket_send_to(GSocket *socket, GSocketAddress *address, const gchar *buffer, gsize size,
			GCancellable *cancellable, GError **error)
{
	if (!socket || !socket->priv || !address || (!buffer && size > 0)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return -1;
	}
	if (size > G_MAXSSIZE)
		size = G_MAXSSIZE;
	if (dtk_socket_io_wait(socket, POLLOUT, cancellable, error) == (gsize)-1)
		return -1;
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof(ss));
	if (!g_socket_address_to_native(address, &ss, sizeof(ss), error))
		return -1;
	gssize native_size = g_socket_address_get_native_size(address);
	if (native_size <= 0 || (gsize)native_size > sizeof(ss)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket address");
		return -1;
	}
	DTKSocketPriv *priv = socket->priv;
	for (;;) {
		ssize_t n = sendto(priv->fd, buffer, size, MSG_NOSIGNAL, (struct sockaddr *)&ss,
				   (socklen_t)native_size);
		if (n >= 0)
			return n;
		if (errno == EINTR)
			continue;
		dtk_io_set_error(error, errno, "Error sending to socket");
		return -1;
	}
}

static gboolean dtk_socket_build_cmsg(GSocketControlMessage **messages, gint num_messages,
				      gpointer *out_buf, size_t *out_len)
{
	*out_buf = NULL;
	*out_len = 0;
	if (!messages || num_messages <= 0)
		return TRUE;
	if (num_messages == -1) {
		num_messages = 0;
		while (messages[num_messages])
			num_messages++;
	}
	gsize total = 0;
	for (gint i = 0; i < num_messages; i++) {
		if (!messages[i])
			continue;
		gsize sz = g_socket_control_message_get_size(messages[i]);
		total += CMSG_SPACE(sz);
	}
	if (total == 0)
		return TRUE;
	guchar *buf = g_malloc0(total);
	size_t offset = 0;
	for (gint i = 0; i < num_messages; i++) {
		GSocketControlMessage *m = messages[i];
		if (!m)
			continue;
		gsize sz = g_socket_control_message_get_size(m);
		struct cmsghdr *cmsg = (struct cmsghdr *)(buf + offset);
		cmsg->cmsg_level = g_socket_control_message_get_level(m);
		cmsg->cmsg_type = g_socket_control_message_get_msg_type(m);
		cmsg->cmsg_len = CMSG_LEN(sz);
		if (sz > 0)
			g_socket_control_message_serialize(m, CMSG_DATA(cmsg));
		offset += CMSG_SPACE(sz);
	}
	*out_buf = buf;
	*out_len = total;
	return TRUE;
}

gssize g_socket_send_message(GSocket *socket, GSocketAddress *address,
			     GOutputVector *vectors, gint num_vectors,
			     GSocketControlMessage **messages, gint num_messages,
			     gint flags, GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_SOCKET(socket), -1);
	g_return_val_if_fail(error == NULL || *error == NULL, -1);
	DTKSocketPriv *priv = socket->priv;
	if (!priv || priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return -1;
	}
	if (num_vectors == -1) {
		num_vectors = 0;
		if (vectors)
			while (vectors[num_vectors].buffer != NULL)
				num_vectors++;
		else
			num_vectors = 0;
	}
	GOutputVector one_vector;
	gchar zero = '\0';
	if (num_vectors == 0) {
		one_vector.buffer = &zero;
		one_vector.size = 1;
		vectors = &one_vector;
		num_vectors = 1;
	}
	if (num_vectors < 0 || !vectors) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid vectors");
		return -1;
	}
	struct iovec *iov = g_new0(struct iovec, (gsize)num_vectors);
	gsize total = 0;
	for (gint i = 0; i < num_vectors; i++) {
		iov[i].iov_base = (void *)vectors[i].buffer;
		iov[i].iov_len = vectors[i].size;
		if (total > G_MAXSSIZE - vectors[i].size) {
			g_free(iov);
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						    "Message vectors too large");
			return -1;
		}
		total += vectors[i].size;
	}
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof(ss));
	struct msghdr msg;
	memset(&msg, 0, sizeof(msg));
	msg.msg_iov = iov;
	msg.msg_iovlen = (gsize)num_vectors;
	if (address) {
		if (!g_socket_address_to_native(address, &ss, sizeof(ss), error)) {
			g_free(iov);
			return -1;
		}
		gssize alen = g_socket_address_get_native_size(address);
		if (alen <= 0 || (gsize)alen > sizeof(ss)) {
			g_free(iov);
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						    "Invalid socket address");
			return -1;
		}
		msg.msg_name = &ss;
		msg.msg_namelen = (socklen_t)alen;
	}
	gpointer cbuf = NULL;
	gsize clen = 0;
	dtk_socket_build_cmsg(messages, num_messages, &cbuf, &clen);
	if (cbuf) {
		msg.msg_control = cbuf;
		msg.msg_controllen = clen;
	}
	gssize result = -1;
	gboolean nonblocking = !priv->blocking || (flags & MSG_DONTWAIT) != 0;
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			result = -1;
			break;
		}
		if (!nonblocking && (cancellable || priv->timeout > 0)) {
			if (dtk_socket_io_wait(socket, POLLOUT, cancellable, error) == (gsize)-1) {
				result = -1;
				break;
			}
		}
		ssize_t n = sendmsg(priv->fd, &msg, flags | MSG_NOSIGNAL);
		if (n >= 0) {
			result = (gssize)n;
			break;
		}
		if (errno == EINTR)
			continue;
		if ((errno == EAGAIN || errno == EWOULDBLOCK) && !nonblocking) {
			if (!g_socket_condition_wait(socket, G_IO_OUT, cancellable, error)) {
				result = -1;
				break;
			}
			continue;
		}
		dtk_io_set_error(error, errno, "Error sending message");
		result = -1;
		break;
	}
	g_free(cbuf);
	g_free(iov);
	return result;
}

gssize g_socket_receive_message(GSocket *socket, GSocketAddress **address,
				GInputVector *vectors, gint num_vectors,
				GSocketControlMessage ***messages, gint *num_messages,
				gint *flags, GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_SOCKET(socket), -1);
	g_return_val_if_fail(error == NULL || *error == NULL, -1);
	if (messages)
		*messages = NULL;
	if (num_messages)
		*num_messages = 0;
	if (address)
		*address = NULL;
	DTKSocketPriv *priv = socket->priv;
	if (!priv || priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return -1;
	}
	if (num_vectors == -1) {
		num_vectors = 0;
		if (vectors)
			while (vectors[num_vectors].buffer != NULL)
				num_vectors++;
		else
			num_vectors = 0;
	}
	GInputVector one_vector;
	gchar one_byte = 0;
	if (num_vectors == 0) {
		one_vector.buffer = &one_byte;
		one_vector.size = 1;
		vectors = &one_vector;
		num_vectors = 1;
	}
	if (num_vectors < 0 || !vectors) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid vectors");
		return -1;
	}
	struct iovec *iov = g_new0(struct iovec, (gsize)num_vectors);
	for (gint i = 0; i < num_vectors; i++) {
		iov[i].iov_base = vectors[i].buffer;
		iov[i].iov_len = vectors[i].size;
	}
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof(ss));
	guchar cbuf[4096];
	memset(cbuf, 0, sizeof(cbuf));
	struct msghdr msg;
	memset(&msg, 0, sizeof(msg));
	msg.msg_iov = iov;
	msg.msg_iovlen = (gsize)num_vectors;
	msg.msg_name = &ss;
	msg.msg_namelen = sizeof(ss);
	if (messages) {
		msg.msg_control = cbuf;
		msg.msg_controllen = sizeof(cbuf);
	}
	gssize result = -1;
	gboolean nonblocking = !priv->blocking;
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			result = -1;
			break;
		}
		if (!nonblocking && (cancellable || priv->timeout > 0)) {
			if (dtk_socket_io_wait(socket, POLLIN, cancellable, error) == (gsize)-1) {
				result = -1;
				break;
			}
		}
		msg.msg_flags = 0;
		int rflags = 0;
#ifdef MSG_CMSG_CLOEXEC
		if (messages)
			rflags |= MSG_CMSG_CLOEXEC;
#endif
		ssize_t n = recvmsg(priv->fd, &msg, rflags);
#ifdef MSG_CMSG_CLOEXEC
		if (n < 0 && errno == EINVAL && messages) {
			rflags &= ~MSG_CMSG_CLOEXEC;
			n = recvmsg(priv->fd, &msg, rflags);
		}
#endif
		if (n >= 0) {
			result = (gssize)n;
			break;
		}
		if (errno == EINTR)
			continue;
		if ((errno == EAGAIN || errno == EWOULDBLOCK) && !nonblocking) {
			if (!g_socket_condition_wait(socket, G_IO_IN, cancellable, error)) {
				result = -1;
				break;
			}
			continue;
		}
		dtk_io_set_error(error, errno, "Error receiving message");
		result = -1;
		break;
	}
	if (result >= 0) {
		if (address)
			*address = g_socket_address_new_from_native(&ss, msg.msg_namelen);
		if (flags)
			*flags = msg.msg_flags;
		if (messages) {
			GPtrArray *arr = NULL;
			for (struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg); cmsg != NULL;
			     cmsg = CMSG_NXTHDR(&msg, cmsg)) {
				if (cmsg->cmsg_len < CMSG_LEN(0))
					continue;
				gsize dlen = cmsg->cmsg_len - CMSG_LEN(0);
				GSocketControlMessage *cm = g_socket_control_message_deserialize(
					cmsg->cmsg_level, cmsg->cmsg_type, dlen,
					CMSG_DATA(cmsg));
				if (!cm)
					continue;
				if (!arr)
					arr = g_ptr_array_new();
				g_ptr_array_add(arr, cm);
			}
			if (arr) {
				guint n = arr->len;
				GSocketControlMessage **out = g_new0(GSocketControlMessage *, n + 1);
				for (guint i = 0; i < n; i++)
					out[i] = g_ptr_array_index(arr, i);
				*messages = out;
				if (num_messages)
					*num_messages = (gint)n;
				g_ptr_array_free(arr, TRUE);
			}
		}
	}
	g_free(iov);
	return result;
}

gboolean g_socket_close(GSocket *socket, GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed)
		return TRUE;
	priv->closed = TRUE;
	priv->connected = FALSE;
	if (priv->fd >= 0) {
		int fd = priv->fd;
		priv->fd = -1;
		if (close(fd) != 0) {
			dtk_io_set_error(error, errno, "Error closing socket");
			return FALSE;
		}
	}
	return TRUE;
}

gboolean g_socket_shutdown(GSocket *socket, gboolean shutdown_read, gboolean shutdown_write,
			   GError **error)
{
	if (!socket || !socket->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	DTKSocketPriv *priv = socket->priv;
	if (priv->closed || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Socket is closed");
		return FALSE;
	}
	int how = 0;
	if (shutdown_read && shutdown_write)
		how = SHUT_RDWR;
	else if (shutdown_read)
		how = SHUT_RD;
	else if (shutdown_write)
		how = SHUT_WR;
	if (shutdown(priv->fd, how) != 0) {
		dtk_io_set_error(error, errno, "Error shutting down socket");
		return FALSE;
	}
	return TRUE;
}

gboolean g_socket_set_option(GSocket *socket, gint level, gint optname, gint value,
			     GError **error)
{
	DTKSocketPriv *priv = socket && socket->priv ? socket->priv : NULL;
	if (!priv || priv->fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	if (setsockopt(priv->fd, level, optname, &value, sizeof(value)) != 0) {
		dtk_io_set_error(error, errno, "Error setting socket option");
		return FALSE;
	}
	return TRUE;
}

gboolean g_socket_get_option(GSocket *socket, gint level, gint optname, gint *value,
			     GError **error)
{
	DTKSocketPriv *priv = socket && socket->priv ? socket->priv : NULL;
	if (!priv || priv->fd < 0 || !value) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid socket");
		return FALSE;
	}
	socklen_t len = sizeof(*value);
	if (getsockopt(priv->fd, level, optname, value, &len) != 0) {
		dtk_io_set_error(error, errno, "Error getting socket option");
		return FALSE;
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GSocketConnection                                                   */
/* ------------------------------------------------------------------ */

typedef struct {
	GSocket *socket;
	GIOStream *wrapped;
} DTKSocketConnectionPriv;

G_DEFINE_TYPE(GSocketConnection, g_socket_connection, G_TYPE_IO_STREAM)

static void g_socket_connection_finalize(GObject *object)
{
	GSocketConnection *self = (GSocketConnection *)object;
	DTKSocketConnectionPriv *priv = self->priv;
	if (priv) {
		g_clear_object(&priv->wrapped);
		if (priv->socket)
			g_object_unref(priv->socket);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_socket_connection_parent_class)->finalize(object);
}

static void g_socket_connection_class_init(GSocketConnectionClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_socket_connection_finalize;
	GIOStreamClass *io_class = G_IO_STREAM_CLASS(klass);
	io_class->get_input_stream = dtk_socket_connection_get_input_stream;
	io_class->get_output_stream = dtk_socket_connection_get_output_stream;
	io_class->close_fn = dtk_socket_connection_close;
}

static void g_socket_connection_init(GSocketConnection *self)
{
	self->priv = g_new0(DTKSocketConnectionPriv, 1);
}

GSocketConnection *dtk_socket_connection_new(GSocket *socket)
{
	GType type = G_TYPE_SOCKET_CONNECTION;
	if (socket && g_socket_get_family(socket) == G_SOCKET_FAMILY_UNIX)
		type = g_unix_connection_get_type();
	GSocketConnection *conn = g_object_new(type, NULL);
	((DTKSocketConnectionPriv *)conn->priv)->socket = g_object_ref(socket);
	return conn;
}

GSocketConnection *dtk_socket_connection_new_wrapped(GSocket *socket, GIOStream *stream)
{
	GSocketConnection *conn = g_object_new(G_TYPE_SOCKET_CONNECTION, NULL);
	DTKSocketConnectionPriv *priv = conn->priv;
	if (socket)
		priv->socket = g_object_ref(socket);
	if (stream)
		priv->wrapped = g_object_ref(stream);
	return conn;
}

GIOStream *dtk_socket_connection_get_wrapped(GSocketConnection *conn)
{
	if (!conn || !conn->priv)
		return NULL;
	return ((DTKSocketConnectionPriv *)conn->priv)->wrapped;
}

gboolean g_socket_connection_is_connected(GSocketConnection *connection)
{
	if (!connection || !connection->priv)
		return FALSE;
	GSocket *socket = ((DTKSocketConnectionPriv *)connection->priv)->socket;
	return socket ? g_socket_is_connected(socket) : FALSE;
}

GSocket *g_socket_connection_get_socket(GSocketConnection *connection)
{
	if (!connection || !connection->priv)
		return NULL;
	return ((DTKSocketConnectionPriv *)connection->priv)->socket;
}

GSocketAddress *g_socket_connection_get_local_address(GSocketConnection *connection,
						      GError **error)
{
	GSocket *socket = g_socket_connection_get_socket(connection);
	return socket ? g_socket_get_local_address(socket, error) : NULL;
}

GSocketAddress *g_socket_connection_get_remote_address(GSocketConnection *connection,
						       GError **error)
{
	GSocket *socket = g_socket_connection_get_socket(connection);
	return socket ? g_socket_get_remote_address(socket, error) : NULL;
}

/* ------------------------------------------------------------------ */
/* GSocketClient                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	GSocketFamily family;
	GSocketType type;
	GSocketProtocol protocol;
	GSocketAddress *local_address;
	guint timeout;
	gboolean enable_proxy;
	GProxyResolver *proxy_resolver;
	GPtrArray *application_proxies;
	gboolean tls;
	GTlsCertificateFlags tls_validation_flags;
} DTKSocketClientPriv;

G_DEFINE_TYPE(GSocketClient, g_socket_client, G_TYPE_OBJECT)

static void g_socket_client_finalize(GObject *object)
{
	GSocketClient *self = (GSocketClient *)object;
	DTKSocketClientPriv *priv = self->priv;
	if (priv) {
		g_clear_object(&priv->local_address);
		g_clear_object(&priv->proxy_resolver);
		if (priv->application_proxies)
			g_ptr_array_unref(priv->application_proxies);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_socket_client_parent_class)->finalize(object);
}

static void g_socket_client_class_init(GSocketClientClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_socket_client_finalize;
	g_object_class_install_property(oc, 1,
		g_param_spec_boolean("tls", "TLS", "Use TLS", FALSE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2,
		g_param_spec_flags("tls-validation-flags", "TLS validation flags",
				   "TLS validation flags", G_TYPE_TLS_CERTIFICATE_FLAGS,
				   G_TLS_CERTIFICATE_VALIDATE_ALL,
				   G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_signal_new("event", G_TYPE_SOCKET_CLIENT, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(GSocketClientClass, event), NULL, NULL, NULL,
		     G_TYPE_NONE, 3, G_TYPE_SOCKET_CLIENT_EVENT,
		     G_TYPE_SOCKET_CONNECTABLE, G_TYPE_IO_STREAM);
	g_signal_new("accept-certificate", G_TYPE_SOCKET_CLIENT, G_SIGNAL_RUN_LAST,
		     0, g_signal_accumulator_true_handled, NULL, NULL,
		     G_TYPE_BOOLEAN, 2, G_TYPE_TLS_CERTIFICATE,
		     G_TYPE_TLS_CERTIFICATE_FLAGS);
}

static void g_socket_client_init(GSocketClient *self)
{
	DTKSocketClientPriv *priv = g_new0(DTKSocketClientPriv, 1);
	priv->family = G_SOCKET_FAMILY_INVALID;
	priv->type = G_SOCKET_TYPE_STREAM;
	priv->protocol = G_SOCKET_PROTOCOL_DEFAULT;
	priv->enable_proxy = TRUE;
	priv->application_proxies = g_ptr_array_new_with_free_func(g_free);
	priv->tls = FALSE;
	priv->tls_validation_flags = G_TLS_CERTIFICATE_VALIDATE_ALL;
	self->priv = priv;
}

GSocketClient *g_socket_client_new(void)
{
	return g_object_new(G_TYPE_SOCKET_CLIENT, NULL);
}

GSocketFamily g_socket_client_get_family(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->family :
					G_SOCKET_FAMILY_INVALID;
}

void g_socket_client_set_family(GSocketClient *client, GSocketFamily family)
{
	if (client && client->priv)
		((DTKSocketClientPriv *)client->priv)->family = family;
}

GSocketType g_socket_client_get_socket_type(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->type :
					G_SOCKET_TYPE_INVALID;
}

void g_socket_client_set_socket_type(GSocketClient *client, GSocketType type)
{
	if (client && client->priv)
		((DTKSocketClientPriv *)client->priv)->type = type;
}

GSocketProtocol g_socket_client_get_protocol(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->protocol :
					G_SOCKET_PROTOCOL_UNKNOWN;
}

void g_socket_client_set_protocol(GSocketClient *client, GSocketProtocol protocol)
{
	if (client && client->priv)
		((DTKSocketClientPriv *)client->priv)->protocol = protocol;
}

GSocketAddress *g_socket_client_get_local_address(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->local_address :
					NULL;
}

void g_socket_client_set_local_address(GSocketClient *client, GSocketAddress *address)
{
	if (!client || !client->priv)
		return;
	DTKSocketClientPriv *priv = client->priv;
	if (address)
		g_object_ref(address);
	if (priv->local_address)
		g_object_unref(priv->local_address);
	priv->local_address = address;
}

guint g_socket_client_get_timeout(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->timeout : 0;
}

void g_socket_client_set_timeout(GSocketClient *client, guint timeout)
{
	if (client && client->priv)
		((DTKSocketClientPriv *)client->priv)->timeout = timeout;
}

gboolean g_socket_client_get_tls(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->tls : FALSE;
}

void g_socket_client_set_tls(GSocketClient *client, gboolean tls)
{
	if (!client || !client->priv)
		return;
	DTKSocketClientPriv *priv = client->priv;
	tls = tls ? TRUE : FALSE;
	if (priv->tls == tls)
		return;
	priv->tls = tls;
	g_object_notify(G_OBJECT(client), "tls");
}

GTlsCertificateFlags g_socket_client_get_tls_validation_flags(GSocketClient *client)
{
	return client && client->priv ?
		((DTKSocketClientPriv *)client->priv)->tls_validation_flags :
		G_TLS_CERTIFICATE_VALIDATE_ALL;
}

void g_socket_client_set_tls_validation_flags(GSocketClient *client,
					      GTlsCertificateFlags flags)
{
	if (!client || !client->priv)
		return;
	DTKSocketClientPriv *priv = client->priv;
	if (priv->tls_validation_flags == flags)
		return;
	priv->tls_validation_flags = flags;
	g_object_notify(G_OBJECT(client), "tls-validation-flags");
}

static gboolean dtk_socket_client_accept_cert_cb(GTlsConnection *tls,
						 GTlsCertificate *cert,
						 GTlsCertificateFlags errors,
						 gpointer user_data)
{
	(void)tls;
	GSocketClient *client = user_data;
	gboolean accepted = FALSE;
	guint sig = g_signal_lookup("accept-certificate", G_TYPE_SOCKET_CLIENT);
	if (sig)
		g_signal_emit(client, sig, 0, cert, errors, &accepted);
	return accepted;
}

static GSocketConnection *dtk_socket_client_apply_tls(GSocketClient *client,
						      GSocketConnection *connection,
						      GSocketConnectable *identity,
						      GCancellable *cancellable,
						      GError **error)
{
	DTKSocketClientPriv *priv = client->priv;
	if (!priv->tls)
		return connection;
	if (identity && !G_IS_SOCKET_CONNECTABLE(identity))
		identity = NULL;
	GSocket *socket = g_socket_connection_get_socket(connection);
	guint event_id = g_signal_lookup("event", G_TYPE_SOCKET_CLIENT);
	GIOStream *tls = g_tls_client_connection_new(G_IO_STREAM(connection), identity, error);
	if (!tls) {
		g_object_unref(connection);
		return NULL;
	}
	if (G_IS_TLS_CLIENT_CONNECTION(tls))
		g_tls_client_connection_set_validation_flags(G_TLS_CLIENT_CONNECTION(tls),
							     priv->tls_validation_flags);
	gulong cert_handler = g_signal_connect_data(
		tls, "accept-certificate", G_CALLBACK(dtk_socket_client_accept_cert_cb),
		client, NULL, 0);
	if (event_id)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_TLS_HANDSHAKING,
			      identity, tls);
	GError *handshake_error = NULL;
	gboolean ok = g_tls_connection_handshake(G_TLS_CONNECTION(tls), cancellable,
						 &handshake_error);
	if (cert_handler)
		g_signal_handler_disconnect(tls, cert_handler);
	if (!ok) {
		if (error && !*error)
			*error = handshake_error;
		else
			g_clear_error(&handshake_error);
		g_object_unref(tls);
		g_object_unref(connection);
		return NULL;
	}
	if (event_id)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_TLS_HANDSHAKED,
			      identity, tls);
	GSocketConnection *wrapper = dtk_socket_connection_new_wrapped(socket, tls);
	g_object_unref(tls);
	g_object_unref(connection);
	return wrapper;
}

static GSocketConnection *dtk_socket_client_connect_address(GSocketClient *client,
							    GSocketAddress *address,
							    GSocketConnectable *identity,
							    GCancellable *cancellable,
							    GError **error)
{
	DTKSocketClientPriv *priv = client->priv;
	GSocketFamily family = g_socket_address_get_family(address);
	GSocketFamily use_family = priv->family != G_SOCKET_FAMILY_INVALID ? priv->family : family;
	if (use_family != family) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Address family does not match client family");
		return NULL;
	}
	GSocket *socket = g_socket_new(use_family, priv->type, priv->protocol, error);
	if (!socket)
		return NULL;
	g_socket_set_timeout(socket, priv->timeout);
	if (priv->local_address &&
	    !g_socket_bind(socket, priv->local_address, TRUE, error)) {
		g_object_unref(socket);
		return NULL;
	}
	guint event_id = g_signal_lookup("event", G_TYPE_SOCKET_CLIENT);
	if (event_id)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_CONNECTING,
			      (gpointer)address, NULL);
	if (!g_socket_connect(socket, address, cancellable, error)) {
		g_object_unref(socket);
		return NULL;
	}
	GSocketConnection *conn = dtk_socket_connection_new(socket);
	g_object_unref(socket);
	if (event_id)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_CONNECTED,
			      identity ? identity : (GSocketConnectable *)address, conn);
	conn = dtk_socket_client_apply_tls(client, conn,
					   identity ? identity : (GSocketConnectable *)address,
					   cancellable, error);
	if (event_id && conn)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_COMPLETE,
			      identity ? identity : (GSocketConnectable *)address, conn);
	return conn;
}

void g_socket_client_set_enable_proxy(GSocketClient *client, gboolean enable)
{
	if (client && client->priv)
		((DTKSocketClientPriv *)client->priv)->enable_proxy = enable ? TRUE : FALSE;
}

gboolean g_socket_client_get_enable_proxy(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->enable_proxy : FALSE;
}

void g_socket_client_set_proxy_resolver(GSocketClient *client, GProxyResolver *proxy_resolver)
{
	if (!client || !client->priv)
		return;
	DTKSocketClientPriv *priv = client->priv;
	if (proxy_resolver)
		g_object_ref(proxy_resolver);
	g_clear_object(&priv->proxy_resolver);
	priv->proxy_resolver = proxy_resolver;
}

GProxyResolver *g_socket_client_get_proxy_resolver(GSocketClient *client)
{
	return client && client->priv ? ((DTKSocketClientPriv *)client->priv)->proxy_resolver : NULL;
}

void g_socket_client_add_application_proxy(GSocketClient *client, const gchar *protocol)
{
	if (!client || !client->priv || !protocol)
		return;
	DTKSocketClientPriv *priv = client->priv;
	g_ptr_array_add(priv->application_proxies, g_strdup(protocol));
}

GSocketConnection *g_socket_client_connect(GSocketClient *client, GSocketConnectable *connectable,
					   GCancellable *cancellable, GError **error)
{
	if (!client || !connectable) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	if (G_IS_INET_SOCKET_ADDRESS(connectable) || G_IS_UNIX_SOCKET_ADDRESS(connectable))
		return dtk_socket_client_connect_address(client, (GSocketAddress *)connectable,
							 connectable, cancellable, error);
	if (!G_IS_SOCKET_CONNECTABLE(connectable)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "connectable is not a GSocketConnectable");
		return NULL;
	}
	guint event_id = g_signal_lookup("event", G_TYPE_SOCKET_CLIENT);
	if (event_id)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_RESOLVING,
			      connectable, NULL);
	GSocketAddressEnumerator *enumerator = g_socket_connectable_enumerate(connectable);
	if (!enumerator) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Connectable cannot be enumerated");
		return NULL;
	}
	GError *last_error = NULL;
	GSocketConnection *connection = NULL;
	for (;;) {
		GSocketAddress *address = g_socket_address_enumerator_next(enumerator, cancellable,
									 &last_error);
		if (!address) {
			if (last_error && g_error_matches(last_error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
				break;
			if (last_error)
				break;
			break;
		}
		connection = dtk_socket_client_connect_address(client, address, connectable,
								cancellable, &last_error);
		g_object_unref(address);
		if (connection)
			break;
		if (last_error && g_error_matches(last_error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			break;
		if (last_error) {
			g_error_free(last_error);
			last_error = NULL;
		}
		if (g_cancellable_is_cancelled(cancellable))
			break;
	}
	g_object_unref(enumerator);
	if (event_id)
		g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_RESOLVED,
			      connectable, NULL);
	if (!connection && error && !*error) {
		if (last_error)
			g_propagate_error(error, last_error);
		else
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_HOST_NOT_FOUND,
					    "Could not connect to target");
	} else if (last_error) {
		g_error_free(last_error);
	}
	return connection;
}

GSocketConnection *g_socket_client_connect_to_host(GSocketClient *client,
						   const gchar *host_and_port,
						   guint16 default_port,
						   GCancellable *cancellable, GError **error)
{
	if (!client || !host_and_port) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	DTKSocketClientPriv *priv = client->priv;
	gchar *host = NULL;
	gchar *port_str = NULL;
	if (host_and_port[0] == '[') {
		const gchar *end = strchr(host_and_port, ']');
		if (!end) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						    "Invalid IPv6 host");
			return NULL;
		}
		host = g_strndup(host_and_port + 1, (gsize)(end - host_and_port - 1));
		if (end[1] == ':')
			port_str = g_strdup(end + 2);
	} else {
		const gchar *colon = strrchr(host_and_port, ':');
		const gchar *first_colon = strchr(host_and_port, ':');
		if (colon && colon == first_colon) {
			host = g_strndup(host_and_port, (gsize)(colon - host_and_port));
			port_str = g_strdup(colon + 1);
		} else {
			host = g_strdup(host_and_port);
		}
	}
	guint16 port = default_port;
	if (port_str && *port_str) {
		gchar *end = NULL;
		gulong val = g_ascii_strtoull(port_str, &end, 10);
		if (!end || *end || val > 65535) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						    "Invalid port number");
			g_free(host);
			g_free(port_str);
			return NULL;
		}
		port = (guint16)val;
	}
	g_free(port_str);
	if (port == 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "No port specified");
		g_free(host);
		return NULL;
	}
	GSocketConnectable *tls_identity = g_network_address_new(host, port);
	struct addrinfo hints;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = dtk_family_to_af(priv->family);
	if (hints.ai_family < 0)
		hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = dtk_type_to_sock(priv->type);
	hints.ai_protocol = priv->protocol > 0 ? priv->protocol : 0;
	if (priv->protocol > 0)
		hints.ai_socktype = priv->protocol == G_SOCKET_PROTOCOL_UDP ?
					    SOCK_DGRAM : SOCK_STREAM;
	gchar portbuf[16];
	gchar *port_tmp = g_strdup_printf("%u", (guint)port);
	g_strlcpy(portbuf, port_tmp, sizeof(portbuf));
	g_free(port_tmp);
	struct addrinfo *res = NULL;
	int gi = getaddrinfo(host, portbuf, &hints, &res);
	if (gi != 0) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR,
				    gi == EAI_NONAME ? G_IO_ERROR_HOST_NOT_FOUND :
						       G_IO_ERROR_FAILED,
				    "Error resolving '%s': %s", host, gai_strerror(gi));
		g_free(host);
		g_object_unref(tls_identity);
		return NULL;
	}
	GError *last_error = NULL;
	GSocketConnection *connection = NULL;
	for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
		GSocketFamily fam = dtk_af_to_family(ai->ai_family);
		if (fam == G_SOCKET_FAMILY_INVALID)
			continue;
		GSocket *socket = g_socket_new(fam, priv->type, priv->protocol, &last_error);
		if (!socket)
			continue;
		g_socket_set_timeout(socket, priv->timeout);
		struct sockaddr_storage ss;
		memset(&ss, 0, sizeof(ss));
		if ((gsize)ai->ai_addrlen > sizeof(ss)) {
			g_object_unref(socket);
			continue;
		}
		memcpy(&ss, ai->ai_addr, ai->ai_addrlen);
		GSocketAddress *addr = g_socket_address_new_from_native(&ss, ai->ai_addrlen);
		if (!addr) {
			g_object_unref(socket);
			continue;
		}
		if (priv->local_address &&
		    !g_socket_bind(socket, priv->local_address, TRUE, &last_error)) {
			g_object_unref(addr);
			g_object_unref(socket);
			continue;
		}
		guint event_id = g_signal_lookup("event", G_TYPE_SOCKET_CLIENT);
		if (event_id)
			g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_CONNECTING,
				      tls_identity, NULL);
		GError *conn_error = NULL;
		if (g_socket_connect(socket, addr, cancellable, &conn_error)) {
			connection = dtk_socket_connection_new(socket);
			g_object_unref(addr);
			g_object_unref(socket);
			g_clear_error(&last_error);
			if (event_id)
				g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_CONNECTED,
					      tls_identity, connection);
			if (priv->tls) {
				connection = dtk_socket_client_apply_tls(client, connection,
									  tls_identity,
									  cancellable,
									  &last_error);
				if (!connection)
					break;
			}
			if (event_id)
				g_signal_emit(client, event_id, 0, G_SOCKET_CLIENT_COMPLETE,
					      tls_identity, connection);
			break;
		}
		g_clear_error(&last_error);
		last_error = conn_error;
		g_object_unref(addr);
		g_object_unref(socket);
		if (g_cancellable_is_cancelled(cancellable))
			break;
	}
	freeaddrinfo(res);
	g_free(host);
	g_object_unref(tls_identity);
	if (connection && error && *error) {
		g_clear_error(error);
	}
	if (!connection && error && !*error) {
		if (last_error)
			g_propagate_error(error, last_error);
		else
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_HOST_NOT_FOUND,
				    "Could not connect to host '%s'", host_and_port);
	} else if (last_error) {
		g_error_free(last_error);
	}
	return connection;
}

GSocketConnection *g_socket_client_connect_to_uri(GSocketClient *client, const gchar *uri,
						  guint16 default_port,
						  GCancellable *cancellable, GError **error)
{
	if (!uri) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "URI must not be NULL");
		return NULL;
	}
	const gchar *host = uri;
	const gchar *scheme = strstr(uri, "://");
	if (scheme)
		host = scheme + 3;
	gchar *clean = g_strdup(host);
	gchar *slash = strchr(clean, '/');
	if (slash)
		*slash = '\0';
	GSocketConnection *conn = g_socket_client_connect_to_host(client, clean, default_port,
								  cancellable, error);
	g_free(clean);
	return conn;
}

typedef struct {
	gchar *host_and_port;
	guint16 default_port;
} DTKClientConnectData;

static void dtk_client_connect_data_free(gpointer data)
{
	DTKClientConnectData *d = data;
	g_free(d->host_and_port);
	g_free(d);
}

static void dtk_client_host_worker(GTask *task, gpointer source_object, gpointer task_data,
				   GCancellable *cancellable)
{
	DTKClientConnectData *d = task_data;
	GError *error = NULL;
	GSocketConnection *conn = g_socket_client_connect_to_host(
		source_object, d->host_and_port, d->default_port, cancellable, &error);
	if (!conn)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, conn, g_object_unref);
}

void g_socket_client_connect_to_host_async(GSocketClient *client, const gchar *host_and_port,
					   guint16 default_port, GCancellable *cancellable,
					   GAsyncReadyCallback callback, gpointer user_data)
{
	DTKClientConnectData *d = g_new0(DTKClientConnectData, 1);
	d->host_and_port = g_strdup(host_and_port);
	d->default_port = default_port;
	GTask *task = g_task_new(client, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_client_connect_to_host_async);
	g_task_set_task_data(task, d, dtk_client_connect_data_free);
	g_task_run_in_thread(task, dtk_client_host_worker);
	g_object_unref(task);
}

GSocketConnection *g_socket_client_connect_to_host_finish(GSocketClient *client,
							  GAsyncResult *result, GError **error)
{
	if (!g_task_is_valid(result, client)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}

typedef struct {
	GSocketConnectable *connectable;
} DTKClientConnectableData;

static void dtk_client_connect_worker(GTask *task, gpointer source_object, gpointer task_data,
				      GCancellable *cancellable)
{
	DTKClientConnectableData *d = task_data;
	GError *error = NULL;
	GSocketConnection *conn = g_socket_client_connect(source_object, d->connectable,
							  cancellable, &error);
	if (!conn)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, conn, g_object_unref);
}

void g_socket_client_connect_async(GSocketClient *client, GSocketConnectable *connectable,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	DTKClientConnectableData *d = g_new0(DTKClientConnectableData, 1);
	d->connectable = connectable;
	GTask *task = g_task_new(client, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_client_connect_async);
	g_task_set_task_data(task, d, g_free);
	g_task_run_in_thread(task, dtk_client_connect_worker);
	g_object_unref(task);
}

GSocketConnection *g_socket_client_connect_finish(GSocketClient *client, GAsyncResult *result,
						  GError **error)
{
	if (!g_task_is_valid(result, client)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}

/* ------------------------------------------------------------------ */
/* GSocketListener                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GPtrArray *sockets; /* GSocket* refs */
	gint backlog;
} DTKSocketListenerPriv;

G_DEFINE_TYPE(GSocketListener, g_socket_listener, G_TYPE_OBJECT)

static void g_socket_listener_finalize(GObject *object)
{
	GSocketListener *self = (GSocketListener *)object;
	DTKSocketListenerPriv *priv = self->priv;
	if (priv) {
		if (priv->sockets)
			g_ptr_array_unref(priv->sockets);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_socket_listener_parent_class)->finalize(object);
}

static void g_socket_listener_class_init(GSocketListenerClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_socket_listener_finalize;
}

static void g_socket_listener_init(GSocketListener *self)
{
	DTKSocketListenerPriv *priv = g_new0(DTKSocketListenerPriv, 1);
	priv->sockets = g_ptr_array_new_with_free_func(g_object_unref);
	priv->backlog = 10;
	self->priv = priv;
}

GSocketListener *g_socket_listener_new(void)
{
	return g_object_new(G_TYPE_SOCKET_LISTENER, NULL);
}

void g_socket_listener_set_backlog(GSocketListener *listener, int listen_backlog)
{
	if (listener && listener->priv)
		((DTKSocketListenerPriv *)listener->priv)->backlog = listen_backlog;
}

gboolean g_socket_listener_add_socket(GSocketListener *listener, GSocket *socket,
				      GObject *source_object, GError **error)
{
	(void)source_object;
	if (!listener || !socket) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return FALSE;
	}
	DTKSocketListenerPriv *priv = listener->priv;
	g_socket_set_listen_backlog(socket, priv->backlog);
	if (!g_socket_listen(socket, error))
		return FALSE;
	g_ptr_array_add(priv->sockets, g_object_ref(socket));
	return TRUE;
}

gboolean g_socket_listener_add_address(GSocketListener *listener, GSocketAddress *address,
				       GSocketType type, GSocketProtocol protocol,
				       GObject *source_object, GSocketAddress **effective_address,
				       GError **error)
{
	if (effective_address)
		*effective_address = NULL;
	if (!listener || !address) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return FALSE;
	}
	GSocket *socket = g_socket_new(g_socket_address_get_family(address), type, protocol, error);
	if (!socket)
		return FALSE;
	if (!g_socket_bind(socket, address, TRUE, error)) {
		g_object_unref(socket);
		return FALSE;
	}
	g_socket_set_listen_backlog(socket, ((DTKSocketListenerPriv *)listener->priv)->backlog);
	if (!g_socket_listen(socket, error)) {
		g_object_unref(socket);
		return FALSE;
	}
	g_ptr_array_add(((DTKSocketListenerPriv *)listener->priv)->sockets, socket);
	if (effective_address) {
		GError *local = NULL;
		*effective_address = g_socket_get_local_address(socket, &local);
		if (!*effective_address)
			g_clear_error(&local);
	}
	(void)source_object;
	return TRUE;
}

gboolean g_socket_listener_add_inet_port(GSocketListener *listener, guint16 port,
					 GObject *source_object, GError **error)
{
	GInetAddress *addr = g_inet_address_new_any(G_SOCKET_FAMILY_IPV4);
	GSocketAddress *sa = g_inet_socket_address_new(addr, port);
	g_object_unref(addr);
	gboolean ok = g_socket_listener_add_address(listener, sa, G_SOCKET_TYPE_STREAM,
						    G_SOCKET_PROTOCOL_TCP, source_object, NULL,
						    error);
	g_object_unref(sa);
	return ok;
}

guint16 g_socket_listener_add_any_inet_port(GSocketListener *listener, GObject *source_object,
					    GError **error)
{
	GInetAddress *addr = g_inet_address_new_any(G_SOCKET_FAMILY_IPV4);
	GSocketAddress *sa = g_inet_socket_address_new(addr, 0);
	g_object_unref(addr);
	GSocketAddress *effective = NULL;
	if (!g_socket_listener_add_address(listener, sa, G_SOCKET_TYPE_STREAM,
					   G_SOCKET_PROTOCOL_TCP, source_object, &effective,
					   error)) {
		g_object_unref(sa);
		return 0;
	}
	g_object_unref(sa);
	guint16 port = 0;
	if (effective) {
		if (G_IS_INET_SOCKET_ADDRESS(effective))
			port = g_inet_socket_address_get_port((GInetSocketAddress *)effective);
		g_object_unref(effective);
	}
	return port;
}

GSocket *g_socket_listener_accept_socket(GSocketListener *listener, GObject **source_object,
					 GCancellable *cancellable, GError **error)
{
	if (source_object)
		*source_object = NULL;
	if (!listener || !listener->priv) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid listener");
		return NULL;
	}
	DTKSocketListenerPriv *priv = listener->priv;
	if (priv->sockets->len == 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Listener has no sockets");
		return NULL;
	}
	if (priv->sockets->len == 1)
		return g_socket_accept(priv->sockets->pdata[0], cancellable, error);
	/* Poll all listening sockets for readability. */
	guint n = priv->sockets->len;
	struct pollfd *pfds = g_new0(struct pollfd, n);
	for (guint i = 0; i < n; i++) {
		pfds[i].fd = g_socket_get_fd(priv->sockets->pdata[i]);
		pfds[i].events = POLLIN;
	}
	int ready = -1;
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			g_free(pfds);
			return NULL;
		}
		ready = poll(pfds, n, cancellable ? 100 : -1);
		if (ready > 0)
			break;
		if (ready < 0 && errno != EINTR) {
			dtk_io_set_error(error, errno, "Error polling listener sockets");
			g_free(pfds);
			return NULL;
		}
	}
	GSocket *chosen = NULL;
	for (guint i = 0; i < n; i++) {
		if (pfds[i].revents & POLLIN) {
			chosen = priv->sockets->pdata[i];
			break;
		}
	}
	g_free(pfds);
	if (!chosen) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "No socket ready");
		return NULL;
	}
	return g_socket_accept(chosen, cancellable, error);
}

GSocketConnection *g_socket_listener_accept(GSocketListener *listener, GObject **source_object,
					    GCancellable *cancellable, GError **error)
{
	GSocket *socket = g_socket_listener_accept_socket(listener, source_object, cancellable,
							  error);
	if (!socket)
		return NULL;
	GSocketConnection *conn = dtk_socket_connection_new(socket);
	g_object_unref(socket);
	return conn;
}

void g_socket_listener_close(GSocketListener *listener)
{
	if (!listener || !listener->priv)
		return;
	DTKSocketListenerPriv *priv = listener->priv;
	g_ptr_array_set_size(priv->sockets, 0);
}
