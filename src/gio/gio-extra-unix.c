/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Unix-specific GIO support: GSocketControlMessage, GUnixFDList,
 * GUnixFDMessage, GUnixCredentialsMessage and GUnixConnection.
 */
#include "gio-private.h"
#include <gio/gunixconnection.h>
#include <gio/gunixfdlist.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* GSocketControlMessage                                                */
/* ------------------------------------------------------------------ */

G_DEFINE_ABSTRACT_TYPE(GSocketControlMessage, g_socket_control_message, G_TYPE_OBJECT)

static void g_socket_control_message_class_init(GSocketControlMessageClass *klass)
{
	(void)klass;
}
static void g_socket_control_message_init(GSocketControlMessage *self)
{
	(void)self;
}

gsize g_socket_control_message_get_size(GSocketControlMessage *message)
{
	g_return_val_if_fail(G_IS_SOCKET_CONTROL_MESSAGE(message), 0);
	GSocketControlMessageClass *klass = G_SOCKET_CONTROL_MESSAGE_GET_CLASS(message);
	return klass && klass->get_size ? klass->get_size(message) : 0;
}

int g_socket_control_message_get_level(GSocketControlMessage *message)
{
	g_return_val_if_fail(G_IS_SOCKET_CONTROL_MESSAGE(message), 0);
	GSocketControlMessageClass *klass = G_SOCKET_CONTROL_MESSAGE_GET_CLASS(message);
	return klass && klass->get_level ? klass->get_level(message) : 0;
}

int g_socket_control_message_get_msg_type(GSocketControlMessage *message)
{
	g_return_val_if_fail(G_IS_SOCKET_CONTROL_MESSAGE(message), 0);
	GSocketControlMessageClass *klass = G_SOCKET_CONTROL_MESSAGE_GET_CLASS(message);
	return klass && klass->get_type ? klass->get_type(message) : 0;
}

void g_socket_control_message_serialize(GSocketControlMessage *message, gpointer data)
{
	g_return_if_fail(G_IS_SOCKET_CONTROL_MESSAGE(message));
	g_return_if_fail(data != NULL);
	GSocketControlMessageClass *klass = G_SOCKET_CONTROL_MESSAGE_GET_CLASS(message);
	if (klass && klass->serialize)
		klass->serialize(message, data);
}

GSocketControlMessage *g_socket_control_message_deserialize(int level, int type,
							    gsize size, gpointer data)
{
	static gsize initialized = 0;
	if (g_once_init_enter(&initialized)) {
		g_type_ensure(G_TYPE_UNIX_CREDENTIALS_MESSAGE);
		g_type_ensure(G_TYPE_UNIX_FD_MESSAGE);
		g_once_init_leave(&initialized, 1);
	}
	guint n_types = 0;
	GType *types = g_type_children(G_TYPE_SOCKET_CONTROL_MESSAGE, &n_types);
	GSocketControlMessage *result = NULL;
	for (guint i = 0; i < n_types && !result; i++) {
		GSocketControlMessageClass *klass = g_type_class_ref(types[i]);
		if (klass && klass->deserialize)
			result = klass->deserialize(level, type, size, data);
		if (klass)
			g_type_class_unref(klass);
	}
	g_free(types);
	return result;
}

/* ------------------------------------------------------------------ */
/* Shared fd helpers                                                    */
/* ------------------------------------------------------------------ */

static gint dtk_dup_cloexec_fd(gint fd, GError **error)
{
	int new_fd;
#ifdef F_DUPFD_CLOEXEC
	do
		new_fd = fcntl(fd, F_DUPFD_CLOEXEC, 0);
	while (new_fd < 0 && errno == EINTR);
	if (new_fd >= 0)
		return new_fd;
#endif
	do
		new_fd = dup(fd);
	while (new_fd < 0 && errno == EINTR);
	if (new_fd < 0) {
		int errsv = errno;
		g_set_error(error, G_IO_ERROR, g_io_error_from_errno(errsv),
			    "dup: %s", g_strerror(errsv));
		return -1;
	}
	int flags = fcntl(new_fd, F_GETFD);
	if (flags >= 0)
		fcntl(new_fd, F_SETFD, flags | FD_CLOEXEC);
	return new_fd;
}

/* ------------------------------------------------------------------ */
/* GUnixFDList                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
	gint *fds;
	gsize nfd;
} DTKUnixFDListPriv;

G_DEFINE_TYPE(GUnixFDList, g_unix_fd_list, G_TYPE_OBJECT)

static void g_unix_fd_list_finalize(GObject *object)
{
	GUnixFDList *self = G_UNIX_FD_LIST(object);
	DTKUnixFDListPriv *priv = self->priv;
	if (priv) {
		for (gsize i = 0; i < priv->nfd; i++) {
			if (priv->fds[i] >= 0)
				close(priv->fds[i]);
		}
		g_free(priv->fds);
		g_free(priv);
	}
	self->priv = NULL;
	G_OBJECT_CLASS(g_unix_fd_list_parent_class)->finalize(object);
}

static void g_unix_fd_list_class_init(GUnixFDListClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_unix_fd_list_finalize;
}
static void g_unix_fd_list_init(GUnixFDList *self)
{
	DTKUnixFDListPriv *priv = g_new0(DTKUnixFDListPriv, 1);
	self->priv = priv;
}

GUnixFDList *g_unix_fd_list_new(void)
{
	return g_object_new(G_TYPE_UNIX_FD_LIST, NULL);
}

GUnixFDList *g_unix_fd_list_new_from_array(const gint *fds, gint n_fds)
{
	g_return_val_if_fail(fds != NULL || n_fds == 0, NULL);
	g_return_val_if_fail(n_fds >= -1, NULL);
	gsize n = 0;
	if (n_fds >= 0)
		n = (gsize)n_fds;
	else
		while (fds[n] != -1)
			n++;
	GUnixFDList *list = g_object_new(G_TYPE_UNIX_FD_LIST, NULL);
	DTKUnixFDListPriv *priv = list->priv;
	priv->fds = g_new(gint, n + 1);
	priv->nfd = n;
	if (n > 0)
		memcpy(priv->fds, fds, sizeof(gint) * n);
	priv->fds[n] = -1;
	return list;
}

gint *g_unix_fd_list_steal_fds(GUnixFDList *list, gint *length)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), NULL);
	DTKUnixFDListPriv *priv = list->priv;
	if (!priv->fds) {
		priv->fds = g_new(gint, 1);
		priv->fds[0] = -1;
		priv->nfd = 0;
	}
	if (length)
		*length = (gint)priv->nfd;
	gint *result = priv->fds;
	priv->fds = NULL;
	priv->nfd = 0;
	return result;
}

const gint *g_unix_fd_list_peek_fds(GUnixFDList *list, gint *length)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), NULL);
	DTKUnixFDListPriv *priv = list->priv;
	if (!priv->fds) {
		priv->fds = g_new(gint, 1);
		priv->fds[0] = -1;
		priv->nfd = 0;
	}
	if (length)
		*length = (gint)priv->nfd;
	return priv->fds;
}

gint g_unix_fd_list_append(GUnixFDList *list, gint fd, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), -1);
	g_return_val_if_fail(fd >= 0, -1);
	g_return_val_if_fail(error == NULL || *error == NULL, -1);
	DTKUnixFDListPriv *priv = list->priv;
	if (priv->nfd >= G_MAXINT) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "Too many file descriptors");
		return -1;
	}
	gint new_fd = dtk_dup_cloexec_fd(fd, error);
	if (new_fd < 0)
		return -1;
	gsize index = priv->nfd;
	priv->fds = g_renew(gint, priv->fds, priv->nfd + 2);
	priv->fds[index] = new_fd;
	priv->fds[index + 1] = -1;
	priv->nfd++;
	return (gint)index;
}

gsize g_unix_fd_list_append_take(GUnixFDList *list, gint fd)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), 0);
	g_return_val_if_fail(fd >= 0, 0);
	DTKUnixFDListPriv *priv = list->priv;
	gsize index = priv->nfd;
	priv->fds = g_renew(gint, priv->fds, priv->nfd + 2);
	priv->fds[index] = fd;
	priv->fds[index + 1] = -1;
	priv->nfd++;
	return index;
}

gint g_unix_fd_list_get(GUnixFDList *list, gint index_, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), -1);
	g_return_val_if_fail(error == NULL || *error == NULL, -1);
	DTKUnixFDListPriv *priv = list->priv;
	if (index_ < 0 || (gsize)index_ >= priv->nfd) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "File descriptor index out of range");
		return -1;
	}
	return dtk_dup_cloexec_fd(priv->fds[index_], error);
}

gint g_unix_fd_list_peek(GUnixFDList *list, gsize index_)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), -1);
	DTKUnixFDListPriv *priv = list->priv;
	g_return_val_if_fail(index_ < priv->nfd, -1);
	return priv->fds[index_];
}

gint g_unix_fd_list_lookup(GUnixFDList *list, gsize index_)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), -1);
	DTKUnixFDListPriv *priv = list->priv;
	if (index_ >= priv->nfd)
		return -1;
	return priv->fds[index_];
}

gint g_unix_fd_list_get_length(GUnixFDList *list)
{
	g_return_val_if_fail(G_IS_UNIX_FD_LIST(list), 0);
	DTKUnixFDListPriv *priv = list->priv;
	return (gint)priv->nfd;
}

/* ------------------------------------------------------------------ */
/* GUnixFDMessage                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	GUnixFDList *list;
} DTKUnixFDMessagePriv;
#define UFM_PRIV(self) ((DTKUnixFDMessagePriv *)((GUnixFDMessage *)(self))->priv)

enum { UFM_PROP_0 = 100, UFM_PROP_FD_LIST };

static gsize dtk_unix_fd_message_get_size(GSocketControlMessage *message)
{
	GUnixFDMessage *self = G_UNIX_FD_MESSAGE(message);
	DTKUnixFDMessagePriv *priv = self->priv;
	return (gsize)g_unix_fd_list_get_length(priv->list) * sizeof(gint);
}
static int dtk_unix_fd_message_get_level(GSocketControlMessage *message)
{
	(void)message;
	return SOL_SOCKET;
}
static int dtk_unix_fd_message_get_type(GSocketControlMessage *message)
{
	(void)message;
	return SCM_RIGHTS;
}
static void dtk_unix_fd_message_serialize(GSocketControlMessage *message, gpointer data)
{
	GUnixFDMessage *self = G_UNIX_FD_MESSAGE(message);
	gint n = 0;
	const gint *fds = g_unix_fd_list_peek_fds(UFM_PRIV(self)->list, &n);
	if (n > 0)
		memcpy(data, fds, sizeof(gint) * (gsize)n);
}
static GSocketControlMessage *dtk_unix_fd_message_deserialize(int level, int type,
							      gsize size, gpointer data)
{
	if (level != SOL_SOCKET || type != SCM_RIGHTS)
		return NULL;
	if (size % sizeof(gint) != 0)
		return NULL;
	gint n = (gint)(size / sizeof(gint));
	gint *fds = data;
	for (gint i = 0; i < n; i++) {
		int flags = fcntl(fds[i], F_GETFD);
		if (flags >= 0)
			fcntl(fds[i], F_SETFD, flags | FD_CLOEXEC);
	}
	GUnixFDList *list = g_unix_fd_list_new_from_array(fds, n);
	GSocketControlMessage *message = g_unix_fd_message_new_with_fd_list(list);
	g_object_unref(list);
	return message;
}

G_DEFINE_TYPE(GUnixFDMessage, g_unix_fd_message, G_TYPE_SOCKET_CONTROL_MESSAGE)

static void g_unix_fd_message_finalize(GObject *object)
{
	GUnixFDMessage *self = G_UNIX_FD_MESSAGE(object);
	DTKUnixFDMessagePriv *priv = self->priv;
	if (priv) {
		g_clear_object(&priv->list);
		g_free(priv);
	}
	self->priv = NULL;
	G_OBJECT_CLASS(g_unix_fd_message_parent_class)->finalize(object);
}

static void g_unix_fd_message_set_property(GObject *object, guint id,
					   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GUnixFDMessage *self = G_UNIX_FD_MESSAGE(object);
	if (id != UFM_PROP_FD_LIST) {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		return;
	}
	GUnixFDList *list = g_value_get_object(value);
	g_clear_object(&UFM_PRIV(self)->list);
	UFM_PRIV(self)->list = list ? g_object_ref(list) : g_unix_fd_list_new();
}

static void g_unix_fd_message_get_property(GObject *object, guint id,
					   GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GUnixFDMessage *self = G_UNIX_FD_MESSAGE(object);
	if (id != UFM_PROP_FD_LIST) {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		return;
	}
	g_value_set_object(value, UFM_PRIV(self)->list);
}

static void g_unix_fd_message_class_init(GUnixFDMessageClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GSocketControlMessageClass *sc = G_SOCKET_CONTROL_MESSAGE_CLASS(klass);
	oc->finalize = g_unix_fd_message_finalize;
	oc->set_property = g_unix_fd_message_set_property;
	oc->get_property = g_unix_fd_message_get_property;
	sc->get_size = dtk_unix_fd_message_get_size;
	sc->get_level = dtk_unix_fd_message_get_level;
	sc->get_type = dtk_unix_fd_message_get_type;
	sc->serialize = dtk_unix_fd_message_serialize;
	sc->deserialize = dtk_unix_fd_message_deserialize;
	g_object_class_install_property(oc, UFM_PROP_FD_LIST,
		g_param_spec_object("fd-list", "FD list", "File descriptor list",
				    G_TYPE_UNIX_FD_LIST,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
}

static void g_unix_fd_message_init(GUnixFDMessage *self)
{
	DTKUnixFDMessagePriv *priv = g_new0(DTKUnixFDMessagePriv, 1);
	priv->list = g_unix_fd_list_new();
	self->priv = priv;
}

GSocketControlMessage *g_unix_fd_message_new(void)
{
	return g_object_new(G_TYPE_UNIX_FD_MESSAGE, NULL);
}

GSocketControlMessage *g_unix_fd_message_new_with_fd_list(GUnixFDList *fd_list)
{
	return g_object_new(G_TYPE_UNIX_FD_MESSAGE, "fd-list", fd_list, NULL);
}

GUnixFDList *g_unix_fd_message_get_fd_list(GUnixFDMessage *message)
{
	g_return_val_if_fail(G_IS_UNIX_FD_MESSAGE(message), NULL);
	return UFM_PRIV(message)->list;
}

gint *g_unix_fd_message_steal_fds(GUnixFDMessage *message, gint *length)
{
	g_return_val_if_fail(G_IS_UNIX_FD_MESSAGE(message), NULL);
	return g_unix_fd_list_steal_fds(UFM_PRIV(message)->list, length);
}

gboolean g_unix_fd_message_append_fd(GUnixFDMessage *message, gint fd, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_FD_MESSAGE(message), FALSE);
	return g_unix_fd_list_append(UFM_PRIV(message)->list, fd, error) >= 0;
}

/* ------------------------------------------------------------------ */
/* GUnixCredentialsMessage                                              */
/* ------------------------------------------------------------------ */

typedef struct {
	GCredentials *credentials;
} DTKUnixCredentialsMessagePriv;
#define UCM_PRIV(self) ((DTKUnixCredentialsMessagePriv *)((GUnixCredentialsMessage *)(self))->priv)

enum { UCM_PROP_0 = 100, UCM_PROP_CREDENTIALS };

static gsize dtk_ucm_get_size(GSocketControlMessage *message)
{
	(void)message;
	return sizeof(struct ucred);
}
static int dtk_ucm_get_level(GSocketControlMessage *message)
{
	(void)message;
	return SOL_SOCKET;
}
static int dtk_ucm_get_type(GSocketControlMessage *message)
{
	(void)message;
	return SCM_CREDENTIALS;
}
static void dtk_ucm_serialize(GSocketControlMessage *message, gpointer data)
{
	GUnixCredentialsMessage *self = G_UNIX_CREDENTIALS_MESSAGE(message);
	gpointer native = g_credentials_get_native(UCM_PRIV(self)->credentials,
						  G_CREDENTIALS_TYPE_LINUX_UCRED);
	if (native)
		memcpy(data, native, sizeof(struct ucred));
}
static GSocketControlMessage *dtk_ucm_deserialize(int level, int type, gsize size,
						  gpointer data)
{
	if (level != SOL_SOCKET || type != SCM_CREDENTIALS)
		return NULL;
	if (size != sizeof(struct ucred))
		return NULL;
	struct ucred uc;
	memcpy(&uc, data, sizeof(uc));
	GCredentials *cred = g_credentials_new();
	g_credentials_set_native(cred, G_CREDENTIALS_TYPE_LINUX_UCRED, &uc);
	GError *error = NULL;
	if (g_credentials_get_unix_user(cred, &error) == (uid_t)-1) {
		g_clear_error(&error);
		g_object_unref(cred);
		return NULL;
	}
	GSocketControlMessage *message = g_unix_credentials_message_new_with_credentials(cred);
	g_object_unref(cred);
	return message;
}

G_DEFINE_TYPE(GUnixCredentialsMessage, g_unix_credentials_message, G_TYPE_SOCKET_CONTROL_MESSAGE)

static void g_unix_credentials_message_finalize(GObject *object)
{
	GUnixCredentialsMessage *self = G_UNIX_CREDENTIALS_MESSAGE(object);
	DTKUnixCredentialsMessagePriv *priv = self->priv;
	if (priv) {
		g_clear_object(&priv->credentials);
		g_free(priv);
	}
	self->priv = NULL;
	G_OBJECT_CLASS(g_unix_credentials_message_parent_class)->finalize(object);
}

static void g_unix_credentials_message_set_property(GObject *object, guint id,
						    const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GUnixCredentialsMessage *self = G_UNIX_CREDENTIALS_MESSAGE(object);
	if (id != UCM_PROP_CREDENTIALS) {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		return;
	}
	GCredentials *cred = g_value_get_object(value);
	g_clear_object(&UCM_PRIV(self)->credentials);
	UCM_PRIV(self)->credentials = cred ? g_object_ref(cred) : g_credentials_new();
}

static void g_unix_credentials_message_get_property(GObject *object, guint id,
						    GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GUnixCredentialsMessage *self = G_UNIX_CREDENTIALS_MESSAGE(object);
	if (id != UCM_PROP_CREDENTIALS) {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		return;
	}
	g_value_set_object(value, UCM_PRIV(self)->credentials);
}

static void g_unix_credentials_message_class_init(GUnixCredentialsMessageClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GSocketControlMessageClass *sc = G_SOCKET_CONTROL_MESSAGE_CLASS(klass);
	oc->finalize = g_unix_credentials_message_finalize;
	oc->set_property = g_unix_credentials_message_set_property;
	oc->get_property = g_unix_credentials_message_get_property;
	sc->get_size = dtk_ucm_get_size;
	sc->get_level = dtk_ucm_get_level;
	sc->get_type = dtk_ucm_get_type;
	sc->serialize = dtk_ucm_serialize;
	sc->deserialize = dtk_ucm_deserialize;
	g_object_class_install_property(oc, UCM_PROP_CREDENTIALS,
		g_param_spec_object("credentials", "Credentials", "Credentials",
				    G_TYPE_CREDENTIALS,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
}

static void g_unix_credentials_message_init(GUnixCredentialsMessage *self)
{
	DTKUnixCredentialsMessagePriv *priv = g_new0(DTKUnixCredentialsMessagePriv, 1);
	priv->credentials = g_credentials_new();
	self->priv = priv;
}

gboolean g_unix_credentials_message_is_supported(void)
{
	return TRUE;
}

GSocketControlMessage *g_unix_credentials_message_new(void)
{
	return g_object_new(G_TYPE_UNIX_CREDENTIALS_MESSAGE, NULL);
}

GSocketControlMessage *g_unix_credentials_message_new_with_credentials(GCredentials *credentials)
{
	g_return_val_if_fail(G_IS_CREDENTIALS(credentials), NULL);
	return g_object_new(G_TYPE_UNIX_CREDENTIALS_MESSAGE, "credentials", credentials, NULL);
}

GCredentials *g_unix_credentials_message_get_credentials(GUnixCredentialsMessage *message)
{
	g_return_val_if_fail(G_IS_UNIX_CREDENTIALS_MESSAGE(message), NULL);
	return UCM_PRIV(message)->credentials;
}

/* ------------------------------------------------------------------ */
/* GUnixConnection                                                      */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GUnixConnection, g_unix_connection, G_TYPE_SOCKET_CONNECTION)
static void g_unix_connection_init(GUnixConnection *self)
{
	(void)self;
}
static void g_unix_connection_class_init(GUnixConnectionClass *klass)
{
	(void)klass;
}

gboolean g_unix_connection_send_credentials(GUnixConnection *connection,
					    GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_CONNECTION(connection), FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	GSocket *socket = g_socket_connection_get_socket(G_SOCKET_CONNECTION(connection));
	if (!socket) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Connection has no socket");
		return FALSE;
	}
	GCredentials *credentials = g_credentials_new();
	GSocketControlMessage *scm = NULL;
	gint num_messages = 0;
	if (g_unix_credentials_message_is_supported()) {
		scm = g_unix_credentials_message_new_with_credentials(credentials);
		num_messages = 1;
	}
	guchar nul = '\0';
	GOutputVector vector = { .buffer = &nul, .size = 1 };
	gssize n = g_socket_send_message(socket, NULL, &vector, 1,
					 scm ? &scm : NULL, num_messages, 0,
					 cancellable, error);
	if (n != 1 && error && !*error)
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Error sending credentials");
	g_clear_object(&scm);
	g_object_unref(credentials);
	return n == 1;
}

GCredentials *g_unix_connection_receive_credentials(GUnixConnection *connection,
						    GCancellable *cancellable,
						    GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_CONNECTION(connection), NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	GSocket *socket = g_socket_connection_get_socket(G_SOCKET_CONNECTION(connection));
	if (!socket) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Connection has no socket");
		return NULL;
	}
	gboolean turn_off = FALSE;
	int opt = 0;
	if (g_socket_get_option(socket, SOL_SOCKET, SO_PASSCRED, &opt, NULL) && opt == 0) {
		if (g_socket_set_option(socket, SOL_SOCKET, SO_PASSCRED, TRUE, NULL))
			turn_off = TRUE;
	}
	GSocketControlMessage **scms = NULL;
	gint nscm = 0;
	gssize nread = g_socket_receive_message(socket, NULL, NULL, 0,
						&scms, &nscm, NULL,
						cancellable, error);
	GCredentials *ret = NULL;
	if (nread == 1) {
		if (nscm > 0) {
			if (nscm == 1 && scms && G_IS_UNIX_CREDENTIALS_MESSAGE(scms[0])) {
				ret = g_unix_credentials_message_get_credentials(
					G_UNIX_CREDENTIALS_MESSAGE(scms[0]));
				if (ret)
					g_object_ref(ret);
			} else if (error && !*error) {
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
						    "Unexpected ancillary data");
			}
		} else {
			ret = g_socket_get_credentials(socket, error);
		}
	} else if (nread == 0 && error && !*error) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Expecting to read a single byte for credentials");
	}
	if (scms) {
		for (gint i = 0; i < nscm; i++)
			g_clear_object(&scms[i]);
		g_free(scms);
	}
	if (turn_off)
		g_socket_set_option(socket, SOL_SOCKET, SO_PASSCRED, FALSE, NULL);
	return ret;
}

static void send_credentials_thread(GTask *task, gpointer source, gpointer data,
				    GCancellable *cancellable)
{
	(void)data;
	GError *error = NULL;
	if (g_unix_connection_send_credentials(G_UNIX_CONNECTION(source),
					       cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

static void receive_credentials_thread(GTask *task, gpointer source, gpointer data,
				       GCancellable *cancellable)
{
	(void)data;
	GError *error = NULL;
	GCredentials *creds = g_unix_connection_receive_credentials(
		G_UNIX_CONNECTION(source), cancellable, &error);
	if (creds)
		g_task_return_pointer(task, creds, g_object_unref);
	else
		g_task_return_error(task, error);
}

void g_unix_connection_send_credentials_async(GUnixConnection *connection,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback,
					      gpointer user_data)
{
	if (!G_IS_UNIX_CONNECTION(connection)) {
		g_task_report_new_error(NULL, callback, user_data,
					g_unix_connection_send_credentials_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"connection is not a GUnixConnection");
		return;
	}
	GTask *task = g_task_new(connection, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_unix_connection_send_credentials_async);
	g_task_run_in_thread(task, send_credentials_thread);
	g_object_unref(task);
}

gboolean g_unix_connection_send_credentials_finish(GUnixConnection *connection,
						   GAsyncResult *result, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_CONNECTION(connection), FALSE);
	g_return_val_if_fail(result != NULL, FALSE);
	if (!g_task_is_valid(result, connection)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return g_task_propagate_boolean(G_TASK(result), error);
}

void g_unix_connection_receive_credentials_async(GUnixConnection *connection,
						 GCancellable *cancellable,
						 GAsyncReadyCallback callback,
						 gpointer user_data)
{
	if (!G_IS_UNIX_CONNECTION(connection)) {
		g_task_report_new_error(NULL, callback, user_data,
					g_unix_connection_receive_credentials_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"connection is not a GUnixConnection");
		return;
	}
	GTask *task = g_task_new(connection, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_unix_connection_receive_credentials_async);
	g_task_run_in_thread(task, receive_credentials_thread);
	g_object_unref(task);
}

GCredentials *g_unix_connection_receive_credentials_finish(GUnixConnection *connection,
						      GAsyncResult *result, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_CONNECTION(connection), NULL);
	g_return_val_if_fail(result != NULL, NULL);
	if (!g_task_is_valid(result, connection)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return g_task_propagate_pointer(G_TASK(result), error);
}

gboolean g_unix_connection_send_fd(GUnixConnection *connection, gint fd,
				   GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_CONNECTION(connection), FALSE);
	g_return_val_if_fail(fd >= 0, FALSE);
	GSocket *socket = g_socket_connection_get_socket(G_SOCKET_CONNECTION(connection));
	if (!socket) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Connection has no socket");
		return FALSE;
	}
	GSocketControlMessage *scm = g_unix_fd_message_new();
	if (!g_unix_fd_message_append_fd(G_UNIX_FD_MESSAGE(scm), fd, error)) {
		g_object_unref(scm);
		return FALSE;
	}
	guchar nul = '\0';
	GOutputVector vector = { .buffer = &nul, .size = 1 };
	gssize n = g_socket_send_message(socket, NULL, &vector, 1, &scm, 1, 0,
					 cancellable, error);
	g_object_unref(scm);
	return n == 1;
}

gint g_unix_connection_receive_fd(GUnixConnection *connection,
				  GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_UNIX_CONNECTION(connection), -1);
	GSocket *socket = g_socket_connection_get_socket(G_SOCKET_CONNECTION(connection));
	if (!socket) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Connection has no socket");
		return -1;
	}
	GSocketControlMessage **scms = NULL;
	gint nscm = 0;
	gssize nread = g_socket_receive_message(socket, NULL, NULL, 0, &scms, &nscm,
						NULL, cancellable, error);
	if (nread != 1) {
		if (nread == 0 && error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "Expected a single byte for fd passing");
		if (scms) {
			for (gint i = 0; i < nscm; i++)
				g_clear_object(&scms[i]);
			g_free(scms);
		}
		return -1;
	}
	gint fd = -1;
	if (nscm == 1 && scms && G_IS_UNIX_FD_MESSAGE(scms[0])) {
		gint nfds = 0;
		gint *fds = g_unix_fd_message_steal_fds(G_UNIX_FD_MESSAGE(scms[0]), &nfds);
		if (nfds == 1 && fds && fds[0] >= 0)
			fd = fds[0];
		else if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "Expected exactly one file descriptor");
		if (nfds > 0 && fds) {
			if (fd < 0) {
				for (gint i = 0; i < nfds; i++)
					if (fds[i] >= 0)
						close(fds[i]);
			} else {
				for (gint i = 0; i < nfds; i++)
					if (i != 0 && fds[i] >= 0)
						close(fds[i]);
			}
		}
		g_free(fds);
	} else if (error && !*error) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Expected a file descriptor control message");
	}
	if (scms) {
		for (gint i = 0; i < nscm; i++)
			g_clear_object(&scms[i]);
		g_free(scms);
	}
	return fd;
}
