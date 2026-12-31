/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GIO compatibility test (DTK and system GLib/GIO 2.90):
 * GDataInputStream/GDataOutputStream, GAsyncInitable, GCredentials,
 * GUnixFDList, GUnixFDMessage, GUnixCredentialsMessage,
 * GSocketControlMessage, g_socket_send_message/receive_message,
 * GUnixConnection credential/fd passing, and small generic GLib helpers.
 */
#include <gio/gio.h>
#include <gio/gunixfdmessage.h>

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Data streams                                                         */
/* ------------------------------------------------------------------ */

static void test_data_streams(void)
{
	assert(g_data_stream_byte_order_get_type() != 0);
	assert(g_data_stream_newline_type_get_type() != 0);

	GOutputStream *mem = g_memory_output_stream_new_resizable();
	assert(mem != NULL);
	GDataOutputStream *dos = g_data_output_stream_new(mem);
	assert(G_IS_DATA_OUTPUT_STREAM(dos));
	assert(g_data_output_stream_get_byte_order(dos) == G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN);
	g_data_output_stream_set_byte_order(dos, G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN);
	assert(g_data_output_stream_get_byte_order(dos) == G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN);

	GError *error = NULL;
	assert(g_data_output_stream_put_byte(dos, 0xab, NULL, &error));
	assert(g_data_output_stream_put_int16(dos, -2, NULL, &error));
	assert(g_data_output_stream_put_uint16(dos, 0x1234, NULL, &error));
	assert(g_data_output_stream_put_int32(dos, -123456, NULL, &error));
	assert(g_data_output_stream_put_uint32(dos, 0xdeadbeefu, NULL, &error));
	assert(g_data_output_stream_put_int64(dos, -1234567890123LL, NULL, &error));
	assert(g_data_output_stream_put_uint64(dos, 0x0123456789abcdefULL, NULL, &error));
	assert(g_data_output_stream_put_string(dos, "line1\r\nline2\nrest;tail", NULL, &error));
	assert(error == NULL);
	assert(g_output_stream_flush(G_OUTPUT_STREAM(dos), NULL, &error));
	/* close the filter (closes base stream too) */
	assert(g_output_stream_close(G_OUTPUT_STREAM(dos), NULL, &error));

	gsize size = g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(mem));
	assert(size > 0);
	const guint8 *data = g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(mem));
	guint8 *copy = g_memdup2(data, size);
	g_object_unref(dos);
	g_object_unref(mem);

	GInputStream *in = g_memory_input_stream_new_from_data(copy, (gssize)size, g_free);
	GDataInputStream *dis = g_data_input_stream_new(in);
	assert(G_IS_DATA_INPUT_STREAM(dis));
	g_data_input_stream_set_byte_order(dis, G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN);
	assert(g_data_input_stream_get_byte_order(dis) == G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN);
	assert(g_data_input_stream_read_byte(dis, NULL, &error) == 0xab);
	assert(g_data_input_stream_read_int16(dis, NULL, &error) == -2);
	assert(g_data_input_stream_read_uint16(dis, NULL, &error) == 0x1234);
	assert(g_data_input_stream_read_int32(dis, NULL, &error) == -123456);
	assert(g_data_input_stream_read_uint32(dis, NULL, &error) == 0xdeadbeefu);
	assert(g_data_input_stream_read_int64(dis, NULL, &error) == -1234567890123LL);
	assert(g_data_input_stream_read_uint64(dis, NULL, &error) == 0x0123456789abcdefULL);
	assert(error == NULL);

	g_data_input_stream_set_newline_type(dis, G_DATA_STREAM_NEWLINE_TYPE_CR_LF);
	assert(g_data_input_stream_get_newline_type(dis) == G_DATA_STREAM_NEWLINE_TYPE_CR_LF);
	gsize len = 0;
	gchar *line = g_data_input_stream_read_line(dis, &len, NULL, &error);
	assert(error == NULL && line != NULL && len == 5 && strcmp(line, "line1") == 0);
	g_free(line);
	g_data_input_stream_set_newline_type(dis, G_DATA_STREAM_NEWLINE_TYPE_ANY);
	line = g_data_input_stream_read_line(dis, &len, NULL, &error);
	assert(error == NULL && line != NULL && len == 5 && strcmp(line, "line2") == 0);
	g_free(line);
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
	line = g_data_input_stream_read_until(dis, ";", &len, NULL, &error);
	assert(error == NULL && line != NULL && len == 4 && strcmp(line, "rest") == 0);
	g_free(line);
	line = g_data_input_stream_read_until(dis, ";", &len, NULL, &error);
	assert(error == NULL && line != NULL && strcmp(line, "tail") == 0);
	g_free(line);
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

	/* EOF */
	line = g_data_input_stream_read_line(dis, &len, NULL, &error);
	assert(line == NULL && error == NULL && len == 0);
	assert(g_input_stream_close(G_INPUT_STREAM(dis), NULL, &error));
	g_object_unref(dis);
	g_object_unref(in);

	/* Big-endian round-trip and truncated input error */
	GOutputStream *mem2 = g_memory_output_stream_new_resizable();
	GDataOutputStream *dos2 = g_data_output_stream_new(mem2);
	g_data_output_stream_set_byte_order(dos2, G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN);
	assert(g_data_output_stream_put_uint32(dos2, 0x01020304u, NULL, &error));
	assert(g_data_output_stream_put_string(dos2, "abc", NULL, &error));
	gsize size2 = g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(mem2));
	const guint8 *data2 = g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(mem2));
	guint8 *copy2 = g_memdup2(data2, size2);
	g_object_unref(dos2);
	g_object_unref(mem2);
	GInputStream *in2 = g_memory_input_stream_new_from_data(copy2, (gssize)size2, g_free);
	GDataInputStream *dis2 = g_data_input_stream_new(in2);
	g_data_input_stream_set_byte_order(dis2, G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN);
	assert(g_data_input_stream_read_uint32(dis2, NULL, &error) == 0x01020304u);
	GDataInputStream *trunc_in = g_data_input_stream_new(in2);
	/* dis2 consumed the header; "abc" remains; reading 8 bytes must fail */
	guint64 partial = g_data_input_stream_read_uint64(trunc_in, NULL, &error);
	(void)partial;
	assert(error != NULL);
	g_clear_error(&error);
	g_object_unref(trunc_in);
	g_object_unref(dis2);
	g_object_unref(in2);

	/* UTF-8 read_line helper */
	const char *utf8data = "héllo\n";
	GInputStream *in3 = g_memory_input_stream_new_from_data(utf8data,
		(gssize)strlen(utf8data), NULL);
	GDataInputStream *dis3 = g_data_input_stream_new(in3);
	line = g_data_input_stream_read_line_utf8(dis3, &len, NULL, &error);
	assert(error == NULL && line != NULL && strcmp(line, "héllo") == 0);
	g_free(line);
	g_object_unref(dis3);
	g_object_unref(in3);
}

/* Async data-stream read_line */
typedef struct {
	int done;
	char *line;
	gsize len;
	GError *error;
} AsyncLineState;

static void async_line_cb(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncLineState *st = user_data;
	(void)source;
	st->line = g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(source), res,
						       &st->len, &st->error);
	st->done = 1;
}

static void wait_done(int *done, int timeout_ms)
{
	for (int i = 0; i < timeout_ms && !g_atomic_int_get(done); i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(1000);
	}
	assert(g_atomic_int_get(done));
}

static void test_data_stream_async(void)
{
	const char *text = "async-line\nnext";
	GInputStream *in = g_memory_input_stream_new_from_data(text,
		(gssize)strlen(text), NULL);
	GDataInputStream *dis = g_data_input_stream_new(in);
	AsyncLineState st = { 0 };
	g_data_input_stream_read_line_async(dis, G_PRIORITY_DEFAULT, NULL, async_line_cb, &st);
	wait_done(&st.done, 5000);
	assert(st.error == NULL && st.line != NULL && st.len == 10 &&
	       strcmp(st.line, "async-line") == 0);
	g_free(st.line);
	g_object_unref(dis);
	g_object_unref(in);
}

/* ------------------------------------------------------------------ */
/* GAsyncInitable                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject parent_instance;
	gint value;
	gboolean inited;
	gboolean fail;
} TestAsyncObj;
typedef struct { GObjectClass parent_class; } TestAsyncObjClass;

static void test_async_obj_init_async(GAsyncInitable *initable, int io_priority,
				      GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data);
static gboolean test_async_obj_init_finish(GAsyncInitable *initable, GAsyncResult *res,
					   GError **error);
static void test_async_iface_init(GAsyncInitableIface *iface)
{
	iface->init_async = test_async_obj_init_async;
	iface->init_finish = test_async_obj_init_finish;
}
G_DEFINE_TYPE_WITH_CODE(TestAsyncObj, test_async_obj, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(G_TYPE_ASYNC_INITABLE, test_async_iface_init))

enum { TAO_PROP_0 = 100, TAO_PROP_VALUE, TAO_PROP_FAIL };
static void test_async_obj_set_property(GObject *obj, guint id, const GValue *v,
					GParamSpec *pspec)
{
	(void)pspec;
	TestAsyncObj *self = (TestAsyncObj *)obj;
	if (id == TAO_PROP_VALUE) self->value = g_value_get_int(v);
	else if (id == TAO_PROP_FAIL) self->fail = g_value_get_boolean(v);
	else G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, id, pspec);
}
static void test_async_obj_get_property(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	(void)pspec;
	TestAsyncObj *self = (TestAsyncObj *)obj;
	if (id == TAO_PROP_VALUE) g_value_set_int(v, self->value);
	else if (id == TAO_PROP_FAIL) g_value_set_boolean(v, self->fail);
	else G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, id, pspec);
}
static void test_async_obj_class_init(TestAsyncObjClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = test_async_obj_set_property;
	oc->get_property = test_async_obj_get_property;
	g_object_class_install_property(oc, TAO_PROP_VALUE,
		g_param_spec_int("value", "Value", "Value", 0, 1000, 0,
				 G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, TAO_PROP_FAIL,
		g_param_spec_boolean("fail", "Fail", "Fail init", FALSE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}
static void test_async_obj_init(TestAsyncObj *self)
{
	(void)self;
}
static void test_async_obj_init_async(GAsyncInitable *initable, int io_priority,
				      GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data)
{
	TestAsyncObj *self = (TestAsyncObj *)initable;
	GTask *task = g_task_new(initable, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)test_async_obj_init_async);
	g_task_set_priority(task, io_priority);
	if (self->fail)
		g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_FAILED,
						"init failed");
	else {
		self->inited = TRUE;
		g_task_return_boolean(task, TRUE);
	}
	g_object_unref(task);
}
static gboolean test_async_obj_init_finish(GAsyncInitable *initable, GAsyncResult *res,
					   GError **error)
{
	assert(g_task_is_valid(res, initable));
	return g_task_propagate_boolean(G_TASK(res), error);
}

/* GInitable-only type using the default GAsyncInitable thread implementation */
typedef struct { GObject parent_instance; gboolean inited; gboolean fail; } TestDefaultInitable;
typedef struct { GObjectClass parent_class; } TestDefaultInitableClass;
static gboolean test_default_initable_real_init(GInitable *initable, GCancellable *cancellable,
						GError **error)
{
	(void)cancellable;
	TestDefaultInitable *self = (TestDefaultInitable *)initable;
	if (self->fail) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED, "default init failed");
		return FALSE;
	}
	self->inited = TRUE;
	return TRUE;
}
static void test_default_initable_iface_init(GInitableIface *iface)
{
	iface->init = test_default_initable_real_init;
}
static void test_default_async_iface_init(GAsyncInitableIface *iface)
{
	/* leave default init_async/init_finish implementations */
	(void)iface;
}
G_DEFINE_TYPE_WITH_CODE(TestDefaultInitable, test_default_initable, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(G_TYPE_INITABLE, test_default_initable_iface_init)
	G_IMPLEMENT_INTERFACE(G_TYPE_ASYNC_INITABLE, test_default_async_iface_init))
static void test_default_initable_class_init(TestDefaultInitableClass *klass) { (void)klass; }
static void test_default_initable_init(TestDefaultInitable *self) { (void)self; }

typedef struct {
	int done;
	TestAsyncObj *obj;
	TestDefaultInitable *def;
	GError *error;
} AsyncInitState;

static void async_new_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncInitState *st = user_data;
	st->obj = (TestAsyncObj *)g_async_initable_new_finish(G_ASYNC_INITABLE(source),
							     res, &st->error);
	st->done = 1;
}
static void async_def_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncInitState *st = user_data;
	st->def = (TestDefaultInitable *)g_async_initable_new_finish(
		G_ASYNC_INITABLE(source), res, &st->error);
	st->done = 1;
}

static void test_async_initable(void)
{
	assert(g_async_initable_get_type() != 0);
	AsyncInitState st = { 0 };
	g_async_initable_new_async(test_async_obj_get_type(), G_PRIORITY_DEFAULT, NULL,
				   async_new_done, &st, "value", 42, NULL);
	wait_done(&st.done, 5000);
	assert(st.error == NULL && st.obj != NULL);
	assert(st.obj->inited && st.obj->value == 42);
	g_object_unref(st.obj);

	memset(&st, 0, sizeof(st));
	g_async_initable_new_async(test_async_obj_get_type(), G_PRIORITY_DEFAULT, NULL,
				   async_new_done, &st, "fail", TRUE, NULL);
	wait_done(&st.done, 5000);
	assert(st.obj == NULL);
	assert(st.error != NULL && g_error_matches(st.error, G_IO_ERROR, G_IO_ERROR_FAILED));
	g_clear_error(&st.error);

	/* Default GAsyncInitable implementation over GInitable::init, in a thread */
	memset(&st, 0, sizeof(st));
	g_async_initable_new_async(test_default_initable_get_type(), G_PRIORITY_DEFAULT, NULL,
				   async_def_done, &st, NULL);
	wait_done(&st.done, 5000);
	assert(st.error == NULL && st.def != NULL && st.def->inited);
	g_object_unref(st.def);
}

/* ------------------------------------------------------------------ */
/* GCredentials                                                         */
/* ------------------------------------------------------------------ */

static void test_credentials(void)
{
	assert(g_credentials_type_get_type() != 0);
	GCredentials *cred = g_credentials_new();
	assert(G_IS_CREDENTIALS(cred));
	GError *error = NULL;
	uid_t uid = g_credentials_get_unix_user(cred, &error);
	assert(error == NULL && uid == geteuid());
	pid_t pid = g_credentials_get_unix_pid(cred, &error);
	assert(error == NULL && pid == getpid());
	gchar *cred_str = g_credentials_to_string(cred);
	assert(cred_str != NULL && strstr(cred_str, "linux-ucred") != NULL);
	g_free(cred_str);

	GCredentials *other = g_credentials_new();
	assert(g_credentials_is_same_user(cred, other, &error) == TRUE);
	assert(error == NULL);
	assert(g_credentials_get_native(cred, G_CREDENTIALS_TYPE_LINUX_UCRED) != NULL);

	struct ucred native;
	memset(&native, 0, sizeof(native));
	native.pid = getpid();
	native.uid = geteuid();
	native.gid = getegid();
	GCredentials *copy = g_credentials_new();
	g_credentials_set_native(copy, G_CREDENTIALS_TYPE_LINUX_UCRED, &native);
	assert(g_credentials_is_same_user(cred, copy, &error) == TRUE);

	assert(g_credentials_set_unix_user(copy, geteuid() + 1, &error) == TRUE);
	assert(g_credentials_get_unix_user(copy, &error) == geteuid() + 1);
	assert(g_credentials_is_same_user(cred, copy, &error) == FALSE);

	struct ucred bad = { 0 };
	g_credentials_set_native(copy, G_CREDENTIALS_TYPE_LINUX_UCRED, &bad);
	assert(g_credentials_get_unix_user(copy, &error) == (uid_t)-1);
	assert(error != NULL && g_error_matches(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA));
	g_clear_error(&error);

	g_object_unref(copy);
	g_object_unref(other);
	g_object_unref(cred);
}

/* ------------------------------------------------------------------ */
/* GUnixFDList                                                          */
/* ------------------------------------------------------------------ */

static void test_unix_fd_list(void)
{
	int p[2];
	assert(pipe(p) == 0);
	assert(write(p[1], "x", 1) == 1);

	GUnixFDList *list = g_unix_fd_list_new();
	assert(G_IS_UNIX_FD_LIST(list));
	assert(g_unix_fd_list_get_length(list) == 0);
	GError *error = NULL;
	gint idx = g_unix_fd_list_append(list, p[0], &error);
	assert(error == NULL && idx == 0);
	assert(g_unix_fd_list_get_length(list) == 1);

	gint n = -1;
	const gint *fds = g_unix_fd_list_peek_fds(list, &n);
	assert(fds != NULL && n == 1 && fds[0] >= 0 && fds[1] == -1);
	assert(g_unix_fd_list_peek(list, 0) == fds[0]);
	assert(g_unix_fd_list_lookup(list, 0) == fds[0]);
	assert(g_unix_fd_list_lookup(list, 5) == -1);

	gint dup_fd = g_unix_fd_list_get(list, 0, &error);
	assert(error == NULL && dup_fd >= 0 && dup_fd != p[0]);
	char ch = 0;
	assert(read(dup_fd, &ch, 1) == 1 && ch == 'x');
	close(dup_fd);

	gint take_fd = fcntl(p[0], F_DUPFD_CLOEXEC, 0);
	assert(take_fd >= 0);
	gsize take_idx = g_unix_fd_list_append_take(list, take_fd);
	assert(take_idx == 1);
	assert(g_unix_fd_list_get_length(list) == 2);

	gint nstolen = -1;
	gint *stolen = g_unix_fd_list_steal_fds(list, &nstolen);
	assert(stolen != NULL && nstolen == 2 && stolen[2] == -1);
	assert(g_unix_fd_list_get_length(list) == 0);
	for (gint i = 0; i < nstolen; i++)
		close(stolen[i]);
	g_free(stolen);

	int q[2];
	assert(pipe(q) == 0);
	gint qarr[2] = { q[0], q[1] };
	GUnixFDList *list2 = g_unix_fd_list_new_from_array(qarr, 2);
	assert(g_unix_fd_list_get_length(list2) == 2);
	gint qdup = g_unix_fd_list_get(list2, 1, &error);
	assert(error == NULL && qdup >= 0);
	close(qdup);
	/* fds belong to list2 now; unref closes them */
	g_object_unref(list2);
	g_object_unref(list);
	close(p[0]);
	close(p[1]);
}

/* ------------------------------------------------------------------ */
/* Sockets, control messages, Unix FD/credentials passing              */
/* ------------------------------------------------------------------ */

static void test_control_messages(void)
{
	assert(g_socket_control_message_get_type() != 0);
	int sp[2];
	assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sp) == 0);
	GError *error = NULL;
	GSocket *a = g_socket_new_from_fd(sp[0], &error);
	GSocket *b = g_socket_new_from_fd(sp[1], &error);
	assert(a && b && error == NULL);

	int p[2];
	assert(pipe(p) == 0);
	assert(write(p[1], "hello-fd", 8) == 8);

	GUnixFDList *list = g_unix_fd_list_new();
	assert(g_unix_fd_list_append(list, p[0], &error) == 0);
	GSocketControlMessage *scm = g_unix_fd_message_new_with_fd_list(list);
	assert(G_IS_UNIX_FD_MESSAGE(scm));
	assert(G_IS_SOCKET_CONTROL_MESSAGE(scm));
	assert(g_socket_control_message_get_level(scm) == SOL_SOCKET);
	assert(g_socket_control_message_get_msg_type(scm) == SCM_RIGHTS);
	assert(g_socket_control_message_get_size(scm) == sizeof(gint));
	assert(g_unix_fd_message_get_fd_list(G_UNIX_FD_MESSAGE(scm)) == list);

	const char *payload = "payload";
	GOutputVector outv = { .buffer = payload, .size = strlen(payload) };
	GSocketControlMessage *msgs[1] = { scm };
	gssize sent = g_socket_send_message(a, NULL, &outv, 1, msgs, 1,
					    G_SOCKET_MSG_NONE, NULL, &error);
	assert(error == NULL && sent == (gssize)strlen(payload));

	char buf[32] = { 0 };
	GInputVector inv = { .buffer = buf, .size = sizeof(buf) };
	GSocketControlMessage **recv_msgs = NULL;
	gint n_recv = 0;
	gint flags = 0;
	gssize got = g_socket_receive_message(b, NULL, &inv, 1, &recv_msgs, &n_recv,
					      &flags, NULL, &error);
	assert(error == NULL && got == (gssize)strlen(payload));
	assert(strcmp(buf, "payload") == 0);
	assert(n_recv == 1 && recv_msgs && G_IS_UNIX_FD_MESSAGE(recv_msgs[0]));
	gint nfds = 0;
	gint *rfds = g_unix_fd_message_steal_fds(G_UNIX_FD_MESSAGE(recv_msgs[0]), &nfds);
	assert(nfds == 1 && rfds[0] >= 0);
	char rbuf[16] = { 0 };
	assert(read(rfds[0], rbuf, 8) == 8 && strcmp(rbuf, "hello-fd") == 0);
	close(rfds[0]);
	g_free(rfds);
	g_object_unref(recv_msgs[0]);
	g_free(recv_msgs);
	g_object_unref(scm);
	g_object_unref(list);

	/* GUnixCredentialsMessage + g_socket_get_credentials */
	assert(g_unix_credentials_message_is_supported());
	GCredentials *cred = g_credentials_new();
	GSocketControlMessage *cmsg = g_unix_credentials_message_new_with_credentials(cred);
	assert(G_IS_UNIX_CREDENTIALS_MESSAGE(cmsg));
	assert(g_unix_credentials_message_get_credentials(
		G_UNIX_CREDENTIALS_MESSAGE(cmsg)) == cred);
	GSocketControlMessage *dmsg = g_socket_control_message_deserialize(
		SOL_SOCKET, SCM_CREDENTIALS, (gsize)g_socket_control_message_get_size(cmsg),
		g_credentials_get_native(cred, G_CREDENTIALS_TYPE_LINUX_UCRED));
	assert(dmsg != NULL && G_IS_UNIX_CREDENTIALS_MESSAGE(dmsg));
	GCredentials *dcred = g_unix_credentials_message_get_credentials(
		G_UNIX_CREDENTIALS_MESSAGE(dmsg));
	assert(dcred != NULL && g_credentials_get_unix_user(dcred, NULL) == geteuid());
	g_object_unref(dmsg);
	g_object_unref(cmsg);
	g_object_unref(cred);

	GCredentials *peer = g_socket_get_credentials(a, &error);
	assert(error == NULL && peer != NULL);
	assert(g_credentials_get_unix_user(peer, &error) == geteuid());
	g_object_unref(peer);

	close(p[0]);
	close(p[1]);
	g_object_unref(a);
	g_object_unref(b);
}

typedef struct {
	int done;
	GCredentials *creds;
	GError *error;
	gboolean ok;
} AsyncCredState;

static void async_send_cred_cb(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncCredState *st = user_data;
	st->ok = g_unix_connection_send_credentials_finish(G_UNIX_CONNECTION(source), res,
							   &st->error);
	st->done = 1;
}
static void async_recv_cred_cb(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncCredState *st = user_data;
	st->creds = g_unix_connection_receive_credentials_finish(G_UNIX_CONNECTION(source),
								 res, &st->error);
	st->done = 1;
}

static void test_unix_connection(void)
{
	int sp[2];
	assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sp) == 0);
	GError *error = NULL;
	GSocket *sa = g_socket_new_from_fd(sp[0], &error);
	GSocket *sb = g_socket_new_from_fd(sp[1], &error);
	assert(sa && sb && error == NULL);
	GSocketConnection *ca = g_socket_connection_factory_create_connection(sa);
	GSocketConnection *cb = g_socket_connection_factory_create_connection(sb);
	g_object_unref(sa);
	g_object_unref(sb);
	assert(ca && cb);
	assert(G_IS_UNIX_CONNECTION(ca) && G_IS_UNIX_CONNECTION(cb));

	/* Sync send + receive credentials */
	assert(g_unix_connection_send_credentials(G_UNIX_CONNECTION(ca), NULL, &error));
	GCredentials *creds = g_unix_connection_receive_credentials(G_UNIX_CONNECTION(cb),
								    NULL, &error);
	assert(error == NULL && creds != NULL);
	assert(g_credentials_get_unix_user(creds, &error) == geteuid());
	g_object_unref(creds);

	/* Async send + sync receive */
	AsyncCredState st = { 0 };
	g_unix_connection_send_credentials_async(G_UNIX_CONNECTION(ca), NULL,
						 async_send_cred_cb, &st);
	wait_done(&st.done, 5000);
	assert(st.error == NULL && st.ok);
	creds = g_unix_connection_receive_credentials(G_UNIX_CONNECTION(cb), NULL, &error);
	assert(error == NULL && creds != NULL);
	g_object_unref(creds);

	/* Sync send + async receive */
	assert(g_unix_connection_send_credentials(G_UNIX_CONNECTION(ca), NULL, &error));
	memset(&st, 0, sizeof(st));
	g_unix_connection_receive_credentials_async(G_UNIX_CONNECTION(cb), NULL,
						    async_recv_cred_cb, &st);
	wait_done(&st.done, 5000);
	assert(st.error == NULL && st.creds != NULL);
	assert(g_credentials_get_unix_user(st.creds, NULL) == geteuid());
	g_object_unref(st.creds);

	/* FD passing */
	int p[2];
	assert(pipe(p) == 0);
	assert(g_unix_connection_send_fd(G_UNIX_CONNECTION(ca), p[0], NULL, &error));
	gint rfd = g_unix_connection_receive_fd(G_UNIX_CONNECTION(cb), NULL, &error);
	assert(error == NULL && rfd >= 0);
	assert(write(p[1], "fd!", 3) == 3);
	char buf[4] = { 0 };
	assert(read(rfd, buf, 3) == 3 && strcmp(buf, "fd!") == 0);
	close(rfd);
	close(p[0]);
	close(p[1]);

	/* Trailing data still flows over the connection streams */
	GOutputStream *out = g_io_stream_get_output_stream(G_IO_STREAM(ca));
	GInputStream *in = g_io_stream_get_input_stream(G_IO_STREAM(cb));
	assert(g_output_stream_write_all(out, "stream", 6, NULL, NULL, &error));
	char sbuf[8] = { 0 };
	gsize got = 0;
	assert(g_input_stream_read_all(in, sbuf, 6, &got, NULL, &error));
	assert(got == 6 && strcmp(sbuf, "stream") == 0);

	g_object_unref(ca);
	g_object_unref(cb);
}

/* ------------------------------------------------------------------ */
/* Small generic GLib helpers                                           */
/* ------------------------------------------------------------------ */

static gint cmp_int_values(gconstpointer a, gconstpointer b)
{
	gint ia = GPOINTER_TO_INT(a);
	gint ib = GPOINTER_TO_INT(b);
	return ia < ib ? -1 : (ia > ib ? 1 : 0);
}

static gint destroy_calls = 0;
static void counted_free(gpointer p)
{
	g_free(p);
	destroy_calls++;
}

static void test_glib_helpers(void)
{
	/* g_set_str */
	gchar *s = NULL;
	assert(g_set_str(&s, "abc") == TRUE);
	assert(strcmp(s, "abc") == 0);
	assert(g_set_str(&s, "abc") == FALSE);
	assert(g_set_str(&s, "def") == TRUE);
	assert(strcmp(s, "def") == 0);
	g_free(s);

	/* g_steal_handle_id */
	guint handle = 42;
	assert(g_steal_handle_id(&handle) == 42);
	assert(handle == 0);

	/* hash table ptr-array helpers + stealing */
	GHashTable *ht = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	g_hash_table_insert(ht, g_strdup("a"), g_strdup("va"));
	g_hash_table_insert(ht, g_strdup("b"), g_strdup("vb"));
	GPtrArray *keys = g_hash_table_get_keys_as_ptr_array(ht);
	assert(keys != NULL && keys->len == 2);
	g_ptr_array_unref(keys);
	GPtrArray *vals = g_hash_table_get_values_as_ptr_array(ht);
	assert(vals != NULL && vals->len == 2);
	g_ptr_array_unref(vals);

	GHashTable *ht2 = g_hash_table_new_full(g_str_hash, g_str_equal, counted_free, g_free);
	g_hash_table_insert(ht2, g_strdup("k"), g_strdup("v"));
	destroy_calls = 0;
	GPtrArray *stolen_keys = g_hash_table_steal_all_keys(ht2);
	assert(g_hash_table_size(ht2) == 0);
	assert(stolen_keys != NULL && stolen_keys->len == 1);
	assert(strcmp(g_ptr_array_index(stolen_keys, 0), "k") == 0);
	g_ptr_array_unref(stolen_keys);
	assert(destroy_calls == 1);
	g_hash_table_unref(ht2);

	GHashTable *ht3 = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, counted_free);
	g_hash_table_insert(ht3, g_strdup("k"), g_strdup("v"));
	destroy_calls = 0;
	GPtrArray *stolen_vals = g_hash_table_steal_all_values(ht3);
	assert(g_hash_table_size(ht3) == 0);
	assert(stolen_vals != NULL && stolen_vals->len == 1);
	assert(strcmp(g_ptr_array_index(stolen_vals, 0), "v") == 0);
	g_ptr_array_unref(stolen_vals);
	assert(destroy_calls == 1);
	g_hash_table_unref(ht3);
	g_hash_table_unref(ht);

	/* g_ptr_array_sort_values */
	GPtrArray *arr = g_ptr_array_new();
	g_ptr_array_add(arr, GINT_TO_POINTER(30));
	g_ptr_array_add(arr, GINT_TO_POINTER(10));
	g_ptr_array_add(arr, GINT_TO_POINTER(20));
	g_ptr_array_sort_values(arr, cmp_int_values);
	assert(GPOINTER_TO_INT(g_ptr_array_index(arr, 0)) == 10);
	assert(GPOINTER_TO_INT(g_ptr_array_index(arr, 1)) == 20);
	assert(GPOINTER_TO_INT(g_ptr_array_index(arr, 2)) == 30);
	g_ptr_array_unref(arr);

	/* g_string_append_uri_escaped */
	GString *gs = g_string_new("x=");
	g_string_append_uri_escaped(gs, "a b/c", "/", FALSE);
	assert(strcmp(gs->str, "x=a%20b/c") == 0);
	g_string_free(gs, TRUE);

	/* g_dngettext */
	assert(strcmp(g_dngettext(NULL, "one", "many", 1), "one") == 0);
	assert(strcmp(g_dngettext(NULL, "one", "many", 2), "many") == 0);

	/* g_propagate_prefixed_error */
	GError *err = NULL;
	g_set_error_literal(&err, G_IO_ERROR, G_IO_ERROR_FAILED, "inner");
	GError *dest = NULL;
	g_propagate_prefixed_error(&dest, err, "prefix: ");
	assert(dest != NULL && strcmp(dest->message, "prefix: inner") == 0);
	g_clear_error(&dest);

	/* checked arithmetic + swap */
	gsize out = 0;
	assert(g_size_checked_add(&out, G_MAXSIZE, 1) == FALSE);
	assert(g_size_checked_mul(&out, G_MAXSIZE, 2) == FALSE);
	assert(GUINT64_SWAP_LE_BE(0x0102030405060708ULL) == 0x0807060504030201ULL);

	/* generic GIO enum types */
	assert(g_socket_family_get_type() != 0);
	assert(g_socket_type_get_type() != 0);
	assert(g_socket_protocol_get_type() != 0);
	GEnumClass *ec = g_type_class_ref(G_TYPE_SOCKET_FAMILY);
	assert(g_enum_get_value(ec, G_SOCKET_FAMILY_UNIX) != NULL);
	g_type_class_unref(ec);
}

/* g_input_stream_has_pending */
static void test_input_stream_has_pending(void)
{
	GInputStream *in = g_memory_input_stream_new_from_data("x", 1, NULL);
	assert(g_input_stream_has_pending(in) == FALSE);
	GError *error = NULL;
	assert(g_input_stream_set_pending(in, &error));
	assert(g_input_stream_has_pending(in) == TRUE);
	g_input_stream_clear_pending(in);
	assert(g_input_stream_has_pending(in) == FALSE);
	g_object_unref(in);
}

int main(void)
{
	test_data_streams();
	test_data_stream_async();
	test_async_initable();
	test_credentials();
	test_unix_fd_list();
	test_control_messages();
	test_unix_connection();
	test_glib_helpers();
	test_input_stream_has_pending();
	printf("gio-unix-extra: all tests passed\n");
	return 0;
}
