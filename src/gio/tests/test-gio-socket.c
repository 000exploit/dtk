/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GIO socket compatibility test (DTK and system GIO 2.90):
 * GInetAddress/GInetSocketAddress/GUnixSocketAddress, direct GSocket
 * bind/listen/connect/accept/send/receive/close, GSocketListener,
 * GSocketClient sync and async, non-blocking receive + condition_wait.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

typedef struct {
	volatile gint done;
	gint timed_out;
	GSocketConnection *conn;
	GError *error;
} ConnectState;

static gboolean connect_guard_cb(gpointer data)
{
	ConnectState *st = data;
	st->timed_out = 1;
	g_atomic_int_set(&st->done, 1);
	return G_SOURCE_REMOVE;
}

static void connect_async_done(GObject *source, GAsyncResult *res, gpointer data)
{
	ConnectState *st = data;
	st->conn = g_socket_client_connect_to_host_finish(G_SOCKET_CLIENT(source), res,
							  &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void wait_connect(ConnectState *st)
{
	guint guard = g_timeout_add(5000, connect_guard_cb, st);
	while (!g_atomic_int_get(&st->done))
		g_main_context_iteration(NULL, TRUE);
	if (!st->timed_out)
		g_source_remove(guard);
	assert(st->timed_out == 0);
}

static void test_addresses(void)
{
	GInetAddress *loop = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
	assert(loop != NULL);
	assert(g_inet_address_get_family(loop) == G_SOCKET_FAMILY_IPV4);
	assert(g_inet_address_get_is_loopback(loop));
	assert(!g_inet_address_get_is_any(loop));
	assert(g_inet_address_get_native_size(loop) == 4);
	gchar *str = g_inet_address_to_string(loop);
	assert(str != NULL && strcmp(str, "127.0.0.1") == 0);
	g_free(str);
	GInetAddress *parsed = g_inet_address_new_from_string("127.0.0.1");
	assert(parsed != NULL);
	assert(g_inet_address_equal(loop, parsed));
	assert(g_inet_address_to_bytes(loop) != NULL);
	g_object_unref(parsed);

	GInetAddress *v6 = g_inet_address_new_from_string("::1");
	assert(v6 != NULL);
	assert(g_inet_address_get_family(v6) == G_SOCKET_FAMILY_IPV6);
	assert(g_inet_address_get_is_loopback(v6));
	assert(g_inet_address_get_native_size(v6) == 16);
	gchar *s6 = g_inet_address_to_string(v6);
	assert(s6 != NULL && strcmp(s6, "::1") == 0);
	g_free(s6);
	g_object_unref(v6);

	GInetAddress *any = g_inet_address_new_any(G_SOCKET_FAMILY_IPV4);
	assert(any != NULL && g_inet_address_get_is_any(any));
	gchar *sa_str = g_inet_address_to_string(any);
	assert(strcmp(sa_str, "0.0.0.0") == 0);
	g_free(sa_str);
	g_object_unref(any);

	GError *error = NULL;
	GSocketAddress *sa = g_inet_socket_address_new(loop, 8080);
	assert(sa != NULL && G_IS_INET_SOCKET_ADDRESS(sa));
	assert(g_socket_address_get_family(sa) == G_SOCKET_FAMILY_IPV4);
	assert(g_socket_address_get_native_size(sa) == (gssize)sizeof(struct sockaddr_in));
	GInetSocketAddress *isa = G_INET_SOCKET_ADDRESS(sa);
	assert(g_inet_socket_address_get_port(isa) == 8080);
	GInetAddress *got_addr = g_inet_socket_address_get_address(isa);
	assert(got_addr != NULL && g_inet_address_equal(got_addr, loop));
	char native[64];
	assert(g_socket_address_to_native(sa, native, sizeof(native), &error));
	assert(error == NULL);
	GSocketAddress *round = g_socket_address_new_from_native(native,
								 (gsize)g_socket_address_get_native_size(sa));
	assert(round != NULL && G_IS_INET_SOCKET_ADDRESS(round));
	assert(g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(round)) == 8080);
	g_object_unref(round);
	GSocketAddress *from_str = g_inet_socket_address_new_from_string("127.0.0.1", 9000);
	assert(from_str != NULL && g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(from_str)) == 9000);
	g_object_unref(from_str);
	g_object_unref(sa);

	GSocketAddress *unix_sa = g_unix_socket_address_new("/tmp/dtk-addr-test.sock");
	assert(unix_sa != NULL && G_IS_UNIX_SOCKET_ADDRESS(unix_sa));
	assert(g_socket_address_get_family(unix_sa) == G_SOCKET_FAMILY_UNIX);
	GUnixSocketAddress *usa = G_UNIX_SOCKET_ADDRESS(unix_sa);
	assert(strcmp(g_unix_socket_address_get_path(usa), "/tmp/dtk-addr-test.sock") == 0);
	assert(g_unix_socket_address_get_path_len(usa) == strlen("/tmp/dtk-addr-test.sock"));
	assert(g_unix_socket_address_get_address_type(usa) == G_UNIX_SOCKET_ADDRESS_PATH);
	assert(g_unix_socket_address_abstract_names_supported() == TRUE ||
	       g_unix_socket_address_abstract_names_supported() == FALSE);
	g_object_unref(unix_sa);
	g_object_unref(loop);
}

static void test_direct_socket(void)
{
	GError *error = NULL;
	GInetAddress *loop = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
	GSocket *server = g_socket_new(G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_STREAM,
				       G_SOCKET_PROTOCOL_TCP, &error);
	assert(server != NULL && error == NULL);
	assert(g_socket_get_family(server) == G_SOCKET_FAMILY_IPV4);
	assert(g_socket_get_socket_type(server) == G_SOCKET_TYPE_STREAM);
	assert(g_socket_get_fd(server) >= 0);
	assert(g_socket_get_blocking(server));

	GSocketAddress *bind_addr = g_inet_socket_address_new(loop, 0);
	assert(g_socket_bind(server, bind_addr, TRUE, &error));
	assert(error == NULL);
	assert(g_socket_listen(server, &error));
	assert(error == NULL);
	g_object_unref(bind_addr);

	GSocketAddress *local = g_socket_get_local_address(server, &error);
	assert(local != NULL && error == NULL);
	guint16 port = g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(local));
	assert(port != 0);
	g_object_unref(local);

	GSocket *client = g_socket_new(G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_STREAM,
				       G_SOCKET_PROTOCOL_TCP, &error);
	assert(client != NULL && error == NULL);
	GSocketAddress *remote = g_inet_socket_address_new(loop, port);
	assert(g_socket_connect(client, remote, NULL, &error));
	assert(error == NULL);
	g_object_unref(remote);
	assert(g_socket_check_connect_result(client, &error));
	assert(g_socket_is_connected(client));

	GSocket *accepted = g_socket_accept(server, NULL, &error);
	assert(accepted != NULL && error == NULL);
	assert(g_socket_is_connected(accepted));

	gssize n = g_socket_send(client, "hello", 5, NULL, &error);
	assert(n == 5 && error == NULL);
	gchar buf[16] = { 0 };
	gssize r = g_socket_receive(accepted, buf, sizeof(buf), NULL, &error);
	assert(r == 5 && error == NULL && memcmp(buf, "hello", 5) == 0);

	/* non-blocking receive returns WOULD_BLOCK, then condition_wait */
	g_socket_set_blocking(accepted, FALSE);
	assert(!g_socket_get_blocking(accepted));
	r = g_socket_receive(accepted, buf, sizeof(buf), NULL, &error);
	assert(r == -1 && error != NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK));
	g_clear_error(&error);
	assert(g_socket_send(client, "again", 5, NULL, &error) == 5);
	assert(g_socket_condition_timed_wait(accepted, G_IO_IN, 2 * G_TIME_SPAN_SECOND, NULL,
					     &error));
	assert(error == NULL);
	r = g_socket_receive(accepted, buf, sizeof(buf), NULL, &error);
	assert(r == 5 && error == NULL && memcmp(buf, "again", 5) == 0);

	GSocketAddress *client_local = g_socket_get_local_address(client, &error);
	assert(client_local != NULL && error == NULL);
	GSocketAddress *client_remote = g_socket_get_remote_address(client, &error);
	assert(client_remote != NULL && error == NULL);
	assert(g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(client_remote)) == port);
	g_object_unref(client_local);
	g_object_unref(client_remote);

	assert(g_socket_shutdown(client, FALSE, TRUE, &error));
	assert(error == NULL);
	assert(g_socket_close(client, &error));
	assert(g_socket_get_fd(client) == -1);
	assert(g_socket_close(accepted, &error));
	assert(g_socket_close(server, &error));
	g_object_unref(client);
	g_object_unref(accepted);
	g_object_unref(server);
	g_object_unref(loop);
}

static void test_tcp_listener_client(void)
{
	GError *error = NULL;
	GSocketListener *listener = g_socket_listener_new();
	assert(listener != NULL);
	GSocketListener *listener2 = g_socket_listener_new();
	guint16 port = g_socket_listener_add_any_inet_port(listener, NULL, &error);
	(void)listener2;
	assert(port != 0 && error == NULL);

	GSocketClient *client = g_socket_client_new();
	assert(client != NULL);
	g_socket_client_set_timeout(client, 5);
	assert(g_socket_client_get_timeout(client) == 5);
	g_socket_client_set_family(client, G_SOCKET_FAMILY_IPV4);
	assert(g_socket_client_get_family(client) == G_SOCKET_FAMILY_IPV4);
	g_socket_client_set_socket_type(client, G_SOCKET_TYPE_STREAM);
	assert(g_socket_client_get_socket_type(client) == G_SOCKET_TYPE_STREAM);

	GSocketConnection *conn = g_socket_client_connect_to_host(client, "127.0.0.1", port,
								  NULL, &error);
	assert(conn != NULL && error == NULL);
	GSocketConnection *server_conn = g_socket_listener_accept(listener, NULL, NULL, &error);
	assert(server_conn != NULL && error == NULL);
	assert(g_socket_connection_is_connected(conn));
	GSocket *cs = g_socket_connection_get_socket(conn);
	GSocket *ss = g_socket_connection_get_socket(server_conn);
	assert(cs != NULL && ss != NULL && cs != ss);
	assert(g_socket_send(cs, "ping", 4, NULL, &error) == 4);
	char buf[16] = { 0 };
	assert(g_socket_receive(ss, buf, sizeof(buf), NULL, &error) == 4);
	assert(memcmp(buf, "ping", 4) == 0);
	assert(g_socket_send(ss, "pong", 4, NULL, &error) == 4);
	assert(g_socket_receive(cs, buf, sizeof(buf), NULL, &error) == 4);
	assert(memcmp(buf, "pong", 4) == 0);

	GSocketAddress *local = g_socket_connection_get_local_address(conn, &error);
	assert(local != NULL && error == NULL);
	GSocketAddress *remote = g_socket_connection_get_remote_address(conn, &error);
	assert(remote != NULL && error == NULL);
	assert(g_socket_address_get_family(remote) == G_SOCKET_FAMILY_IPV4);
	assert(g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(remote)) == port);
	g_object_unref(local);
	g_object_unref(remote);
	g_object_unref(conn);
	g_object_unref(server_conn);

	/* Async connect_to_host */
	GSocketClient *async_client = g_socket_client_new();
	gchar *host_port = g_strdup_printf("127.0.0.1:%u", port);
	ConnectState st;
	memset(&st, 0, sizeof(st));
	g_socket_client_connect_to_host_async(async_client, host_port, 0, NULL,
					      connect_async_done, &st);
	wait_connect(&st);
	assert(st.error == NULL && st.conn != NULL);
	GSocketConnection *accepted = g_socket_listener_accept(listener, NULL, NULL, &error);
	assert(accepted != NULL && error == NULL);
	GSocket *as = g_socket_connection_get_socket(accepted);
	GSocket *acs = g_socket_connection_get_socket(st.conn);
	assert(g_socket_send(acs, "async", 5, NULL, &error) == 5);
	memset(buf, 0, sizeof(buf));
	assert(g_socket_receive(as, buf, sizeof(buf), NULL, &error) == 5);
	assert(memcmp(buf, "async", 5) == 0);
	g_object_unref(accepted);
	g_object_unref(st.conn);
	if (st.error)
		g_error_free(st.error);
	g_free(host_port);
	g_object_unref(async_client);

	/* connect via GSocketConnectable (GInetSocketAddress implements it) */
	GInetAddress *loop = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
	GSocketAddress *sa = g_inet_socket_address_new(loop, port);
	g_object_unref(loop);
	GSocketConnection *conn2 = g_socket_client_connect(
		client, (GSocketConnectable *)sa, NULL, &error);
	assert(conn2 != NULL && error == NULL);
	GSocketConnection *sconn2 = g_socket_listener_accept(listener, NULL, NULL, &error);
	assert(sconn2 != NULL && error == NULL);
	g_object_unref(sconn2);
	g_object_unref(conn2);
	g_object_unref(sa);

	g_socket_listener_close(listener);
	g_object_unref(listener);
	g_object_unref(listener2);
	g_object_unref(client);
}

static void test_unix_socket(void)
{
	char path[128];
	snprintf(path, sizeof(path), "/tmp/dtk-unix-test-%ld.sock", (long)getpid());
	unlink(path);
	GError *error = NULL;
	GSocketListener *listener = g_socket_listener_new();
	GUnixSocketAddress *addr = G_UNIX_SOCKET_ADDRESS(g_unix_socket_address_new(path));
	assert(addr != NULL);
	assert(g_socket_listener_add_address(listener, G_SOCKET_ADDRESS(addr),
					     G_SOCKET_TYPE_STREAM, G_SOCKET_PROTOCOL_DEFAULT,
					     NULL, NULL, &error));
	assert(error == NULL);

	GSocketClient *client = g_socket_client_new();
	g_socket_client_set_family(client, G_SOCKET_FAMILY_UNIX);
	GSocketAddress *connect_addr = g_unix_socket_address_new(path);
	GSocketConnection *conn = g_socket_client_connect(
		client, (GSocketConnectable *)connect_addr, NULL, &error);
	assert(conn != NULL && error == NULL);
	GSocketConnection *server_conn = g_socket_listener_accept(listener, NULL, NULL, &error);
	assert(server_conn != NULL && error == NULL);
	GSocket *cs = g_socket_connection_get_socket(conn);
	GSocket *ss = g_socket_connection_get_socket(server_conn);
	assert(g_socket_get_family(cs) == G_SOCKET_FAMILY_UNIX);
	assert(g_socket_send(cs, "unix", 4, NULL, &error) == 4);
	char buf[16] = { 0 };
	assert(g_socket_receive(ss, buf, sizeof(buf), NULL, &error) == 4);
	assert(memcmp(buf, "unix", 4) == 0);
	assert(g_socket_send(ss, "back", 4, NULL, &error) == 4);
	assert(g_socket_receive(cs, buf, sizeof(buf), NULL, &error) == 4);
	assert(memcmp(buf, "back", 4) == 0);

	g_object_unref(server_conn);
	g_object_unref(conn);
	g_object_unref(connect_addr);
	g_socket_listener_close(listener);
	g_object_unref(listener);
	g_object_unref(client);
	g_object_unref(addr);
	unlink(path);
}

int main(void)
{
	test_addresses();
	test_direct_socket();
	test_tcp_listener_client();
	test_unix_socket();
	printf("test-gio-socket: OK\n");
	return 0;
}
