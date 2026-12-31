/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef DTK_GIO_PRIVATE_H
#define DTK_GIO_PRIVATE_H

#include <gio/gio.h>
#include <errno.h>

G_GNUC_INTERNAL void dtk_io_set_error(GError **error, gint errnum, const gchar *format, ...)
	G_GNUC_PRINTF(3, 4);
G_GNUC_INTERNAL GFileInputStream *dtk_file_input_stream_new(gint fd);
G_GNUC_INTERNAL GFileOutputStream *dtk_file_output_stream_new(gint fd);
G_GNUC_INTERNAL gboolean dtk_memory_input_stream_is_closed(GInputStream *stream);
G_GNUC_INTERNAL gboolean dtk_memory_output_stream_is_closed(GOutputStream *stream);
G_GNUC_INTERNAL GSocketConnection *dtk_socket_connection_new(GSocket *socket);
G_GNUC_INTERNAL GSocketConnection *dtk_socket_connection_new_wrapped(GSocket *socket, GIOStream *stream);
G_GNUC_INTERNAL GIOStream *dtk_socket_connection_get_wrapped(GSocketConnection *conn);
G_GNUC_INTERNAL GSocketAddressEnumerator *dtk_socket_address_enumerator_new_single(GSocketAddress *address);
G_GNUC_INTERNAL void dtk_inet_socket_address_set(GInetSocketAddress *addr, GInetAddress *inet, guint16 port);
G_GNUC_INTERNAL GInputStream *dtk_socket_connection_get_input_stream(GIOStream *stream);
G_GNUC_INTERNAL GOutputStream *dtk_socket_connection_get_output_stream(GIOStream *stream);
G_GNUC_INTERNAL gboolean dtk_socket_connection_close(GIOStream *stream, GCancellable *cancellable, GError **error);

#endif
