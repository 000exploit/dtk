/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Private GIO helper: concrete socket output stream type (upstream private API). */
#ifndef __DTK_SOCKET_OUTPUT_STREAM_H__
#define __DTK_SOCKET_OUTPUT_STREAM_H__
#include <gio/gio.h>
G_BEGIN_DECLS
typedef struct _GSocketOutputStream GSocketOutputStream;
typedef struct _GSocketOutputStreamClass GSocketOutputStreamClass;
struct _GSocketOutputStream { GOutputStream parent_instance; GSocket *socket; gboolean closed; };
struct _GSocketOutputStreamClass { GOutputStreamClass parent_class; };
#define G_TYPE_SOCKET_OUTPUT_STREAM (_g_socket_output_stream_get_type())
#define G_SOCKET_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SOCKET_OUTPUT_STREAM, GSocketOutputStream))
#define G_IS_SOCKET_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SOCKET_OUTPUT_STREAM))
_GLIB_EXTERN GType _g_socket_output_stream_get_type(void);
_GLIB_EXTERN GSocketOutputStream *_g_socket_output_stream_new(GSocket *socket);
G_END_DECLS
#endif
