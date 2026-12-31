/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GIO Unix input stream compatibility header. */
#ifndef __G_UNIX_INPUT_STREAM_H__
#define __G_UNIX_INPUT_STREAM_H__
#include <gio/gio.h>
G_BEGIN_DECLS
typedef struct _GUnixInputStream GUnixInputStream;
typedef struct _GUnixInputStreamClass GUnixInputStreamClass;
#define G_TYPE_UNIX_INPUT_STREAM (g_unix_input_stream_get_type())
#define G_UNIX_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_UNIX_INPUT_STREAM, GUnixInputStream))
#define G_IS_UNIX_INPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_UNIX_INPUT_STREAM)
struct _GUnixInputStream { GInputStream parent_instance; };
struct _GUnixInputStreamClass { GInputStreamClass parent_class; };
_GLIB_EXTERN GType g_unix_input_stream_get_type(void);
_GLIB_EXTERN GInputStream *g_unix_input_stream_new(gint fd, gboolean close_fd);
_GLIB_EXTERN void g_unix_input_stream_set_close_fd(GUnixInputStream *stream, gboolean close_fd);
_GLIB_EXTERN gboolean g_unix_input_stream_get_close_fd(GUnixInputStream *stream);
_GLIB_EXTERN gint g_unix_input_stream_get_fd(GUnixInputStream *stream);
G_END_DECLS
#endif
