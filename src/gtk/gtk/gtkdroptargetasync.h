/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __GTK_DROP_TARGET_ASYNC_H__
#define __GTK_DROP_TARGET_ASYNC_H__
#include <gtk/gtkeventcontroller.h>
#include <gtk/gtkwidget.h>
#include <gdk/gdk.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GTK_TYPE_DROP_TARGET_ASYNC (gtk_drop_target_async_get_type())
DTK_PUBLIC GType gtk_drop_target_async_get_type(void);
G_DECLARE_FINAL_TYPE(GtkDropTargetAsync, gtk_drop_target_async, GTK, DROP_TARGET_ASYNC, GtkEventController)
DTK_PUBLIC GtkDropTargetAsync *gtk_drop_target_async_new(GdkContentFormats *formats,
							 GdkDragAction actions);
DTK_PUBLIC void gtk_drop_target_async_set_formats(GtkDropTargetAsync *self,
						   GdkContentFormats *formats);
DTK_PUBLIC GdkContentFormats *gtk_drop_target_async_get_formats(GtkDropTargetAsync *self);
DTK_PUBLIC void gtk_drop_target_async_set_actions(GtkDropTargetAsync *self,
						   GdkDragAction actions);
DTK_PUBLIC GdkDragAction gtk_drop_target_async_get_actions(GtkDropTargetAsync *self);
DTK_PUBLIC void gtk_drop_target_async_reject_drop(GtkDropTargetAsync *self, GdkDrop *drop);
G_END_DECLS
#endif
