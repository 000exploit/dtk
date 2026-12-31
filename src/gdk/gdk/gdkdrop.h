/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __GDK_DROP_H__
#define __GDK_DROP_H__
#include <gdk/gdktypes.h>
#include <gdk/gdkclipboard.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GDK_TYPE_DROP (gdk_drop_get_type())
DTK_PUBLIC GType gdk_drop_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GdkDrop, gdk_drop, GDK, DROP, GObject)
struct _GdkDropClass { GObjectClass parent_class; };
DTK_PUBLIC GdkDisplay *gdk_drop_get_display(GdkDrop *self);
DTK_PUBLIC GdkContentFormats *gdk_drop_get_formats(GdkDrop *self);
DTK_PUBLIC GdkDragAction gdk_drop_get_actions(GdkDrop *self);
DTK_PUBLIC GdkDrag *gdk_drop_get_drag(GdkDrop *self);
DTK_PUBLIC void gdk_drop_finish(GdkDrop *self, GdkDragAction action);
DTK_PUBLIC void gdk_drop_read_async(GdkDrop *self, const char **mime_types, int io_priority,
				    GCancellable *cancellable, GAsyncReadyCallback callback,
				    gpointer user_data);
DTK_PUBLIC GInputStream *gdk_drop_read_finish(GdkDrop *self, GAsyncResult *result,
					      const char **out_mime_type, GError **error);
DTK_PUBLIC void gdk_drop_read_value_async(GdkDrop *self, GType type, int io_priority,
					  GCancellable *cancellable, GAsyncReadyCallback callback,
					  gpointer user_data);
DTK_PUBLIC const GValue *gdk_drop_read_value_finish(GdkDrop *self, GAsyncResult *result,
						    GError **error);
G_END_DECLS
#endif
