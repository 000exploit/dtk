/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GCredentials (Linux struct ucred) and g_socket_get_credentials().
 */
#include "gio-private.h"

#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

typedef struct {
	GCredentialsType type;
	struct ucred native;
} DTKCredentialsPriv;

static const GEnumValue dtk_credentials_type_values[] = {
	{ G_CREDENTIALS_TYPE_INVALID, "G_CREDENTIALS_TYPE_INVALID", "invalid" },
	{ G_CREDENTIALS_TYPE_LINUX_UCRED, "G_CREDENTIALS_TYPE_LINUX_UCRED", "linux-ucred" },
	{ G_CREDENTIALS_TYPE_FREEBSD_CMSGCRED, "G_CREDENTIALS_TYPE_FREEBSD_CMSGCRED", "freebsd-cmsgcred" },
	{ G_CREDENTIALS_TYPE_OPENBSD_SOCKPEERCRED, "G_CREDENTIALS_TYPE_OPENBSD_SOCKPEERCRED", "openbsd-sockpeercred" },
	{ G_CREDENTIALS_TYPE_SOLARIS_UCRED, "G_CREDENTIALS_TYPE_SOLARIS_UCRED", "solaris-ucred" },
	{ G_CREDENTIALS_TYPE_NETBSD_UNPCBID, "G_CREDENTIALS_TYPE_NETBSD_UNPCBID", "netbsd-unpcbid" },
	{ G_CREDENTIALS_TYPE_APPLE_XUCRED, "G_CREDENTIALS_TYPE_APPLE_XUCRED", "apple-xucred" },
	{ G_CREDENTIALS_TYPE_WIN32_PID, "G_CREDENTIALS_TYPE_WIN32_PID", "win32-pid" },
	{ 0, NULL, NULL }
};

GType g_credentials_type_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_enum_register_static("GCredentialsType",
							       dtk_credentials_type_values));
	return (GType)id;
}

G_DEFINE_TYPE(GCredentials, g_credentials, G_TYPE_OBJECT)

static void g_credentials_finalize(GObject *object)
{
	GCredentials *self = G_CREDENTIALS(object);
	g_free(self->priv);
	self->priv = NULL;
	G_OBJECT_CLASS(g_credentials_parent_class)->finalize(object);
}

static void g_credentials_class_init(GCredentialsClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_credentials_finalize;
}

static void g_credentials_init(GCredentials *self)
{
	DTKCredentialsPriv *priv = g_new0(DTKCredentialsPriv, 1);
	priv->type = G_CREDENTIALS_TYPE_LINUX_UCRED;
	priv->native.pid = getpid();
	priv->native.uid = geteuid();
	priv->native.gid = getegid();
	self->priv = priv;
}

GCredentials *g_credentials_new(void)
{
	return g_object_new(G_TYPE_CREDENTIALS, NULL);
}

static gboolean dtk_credentials_valid(DTKCredentialsPriv *priv, GError **error)
{
	if (!priv || priv->type != G_CREDENTIALS_TYPE_LINUX_UCRED ||
	    priv->native.pid == 0 || priv->native.uid == (uid_t)-1 ||
	    priv->native.gid == (gid_t)-1) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
					    "GCredentials contains invalid data");
		return FALSE;
	}
	return TRUE;
}

gchar *g_credentials_to_string(GCredentials *credentials)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), NULL);
	DTKCredentialsPriv *priv = credentials->priv;
	GString *ret = g_string_new("GCredentials:");
	if (!priv)
		return g_string_free(ret, FALSE);
	g_string_append(ret, "linux-ucred:");
	if (priv->native.pid != (pid_t)-1)
		g_string_append_printf(ret, "pid=%" G_GINT64_FORMAT ",",
				       (gint64)priv->native.pid);
	if (priv->native.uid != (uid_t)-1)
		g_string_append_printf(ret, "uid=%" G_GINT64_FORMAT ",",
				       (gint64)priv->native.uid);
	if (priv->native.gid != (gid_t)-1)
		g_string_append_printf(ret, "gid=%" G_GINT64_FORMAT ",",
				       (gint64)priv->native.gid);
	if (ret->len > 0 && ret->str[ret->len - 1] == ',')
		ret->str[ret->len - 1] = '\0';
	return g_string_free(ret, FALSE);
}

gpointer g_credentials_get_native(GCredentials *credentials, GCredentialsType native_type)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), NULL);
	DTKCredentialsPriv *priv = credentials->priv;
	if (!priv || native_type != priv->type) {
		g_warning("g_credentials_get_native: unsupported native credential type %d", native_type);
		return NULL;
	}
	return &priv->native;
}

void g_credentials_set_native(GCredentials *credentials, GCredentialsType native_type,
			      gpointer native)
{
	g_return_if_fail(G_IS_CREDENTIALS(credentials));
	g_return_if_fail(native != NULL);
	DTKCredentialsPriv *priv = credentials->priv;
	if (!priv || native_type != priv->type) {
		g_warning("g_credentials_set_native: unsupported native credential type %d", native_type);
		return;
	}
	memcpy(&priv->native, native, sizeof(priv->native));
}

gboolean g_credentials_is_same_user(GCredentials *credentials,
				    GCredentials *other_credentials, GError **error)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), FALSE);
	g_return_val_if_fail(G_IS_CREDENTIALS(other_credentials), FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	DTKCredentialsPriv *a = credentials->priv;
	DTKCredentialsPriv *b = other_credentials->priv;
	if (!dtk_credentials_valid(a, NULL) || !b ||
	    b->type != G_CREDENTIALS_TYPE_LINUX_UCRED)
		return FALSE;
	return a->native.uid == b->native.uid;
}

pid_t g_credentials_get_unix_pid(GCredentials *credentials, GError **error)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), (pid_t)-1);
	g_return_val_if_fail(error == NULL || *error == NULL, (pid_t)-1);
	DTKCredentialsPriv *priv = credentials->priv;
	if (!dtk_credentials_valid(priv, error))
		return (pid_t)-1;
	return priv->native.pid;
}

uid_t g_credentials_get_unix_user(GCredentials *credentials, GError **error)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), (uid_t)-1);
	g_return_val_if_fail(error == NULL || *error == NULL, (uid_t)-1);
	DTKCredentialsPriv *priv = credentials->priv;
	if (!dtk_credentials_valid(priv, error))
		return (uid_t)-1;
	return priv->native.uid;
}

gid_t g_credentials_get_unix_group(GCredentials *credentials, GError **error)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), (gid_t)-1);
	g_return_val_if_fail(error == NULL || *error == NULL, (gid_t)-1);
	DTKCredentialsPriv *priv = credentials->priv;
	if (!dtk_credentials_valid(priv, error))
		return (gid_t)-1;
	return priv->native.gid;
}

gboolean g_credentials_set_unix_user(GCredentials *credentials, uid_t uid, GError **error)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	DTKCredentialsPriv *priv = credentials->priv;
	if (!priv || priv->type != G_CREDENTIALS_TYPE_LINUX_UCRED) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "GCredentials does not support setting the UNIX user");
		return FALSE;
	}
	if (uid == (uid_t)-1) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid uid");
		return FALSE;
	}
	priv->native.uid = uid;
	return TRUE;
}

GCredentials *g_socket_get_credentials(GSocket *socket, GError **error)
{
	g_return_val_if_fail(G_IS_SOCKET(socket), NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	int fd = g_socket_get_fd(socket);
	if (fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
					    "Socket is closed");
		return NULL;
	}
	struct ucred uc;
	socklen_t len = sizeof(uc);
	if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &uc, &len) != 0) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR,
					    g_io_error_from_errno(errno),
					    "Error getting socket credentials");
		return NULL;
	}
	GCredentials *cred = g_credentials_new();
	g_credentials_set_native(cred, G_CREDENTIALS_TYPE_LINUX_UCRED, &uc);
	return cred;
}
