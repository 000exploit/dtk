/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "gtk-private.h"
#include <gtk/gtkdroptargetasync.h>
struct _GtkDropTargetAsync {
	GtkEventController parent_instance;
	GdkContentFormats *formats;
	GdkDragAction actions;
};
G_DEFINE_FINAL_TYPE(GtkDropTargetAsync, gtk_drop_target_async, GTK_TYPE_EVENT_CONTROLLER)
static void dta_finalize(GObject *object)
{
	GtkDropTargetAsync *self = GTK_DROP_TARGET_ASYNC(object);
	if (self->formats)
		gdk_content_formats_unref(self->formats);
	G_OBJECT_CLASS(gtk_drop_target_async_parent_class)->finalize(object);
}
static void gtk_drop_target_async_class_init(GtkDropTargetAsyncClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = dta_finalize;
	g_signal_new("drag-enter", GTK_TYPE_DROP_TARGET_ASYNC, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_UINT, 3, GDK_TYPE_DROP, G_TYPE_DOUBLE,
		     G_TYPE_DOUBLE);
	g_signal_new("drag-leave", GTK_TYPE_DROP_TARGET_ASYNC, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 1, GDK_TYPE_DROP);
	g_signal_new("drag-motion", GTK_TYPE_DROP_TARGET_ASYNC, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_UINT, 3, GDK_TYPE_DROP, G_TYPE_DOUBLE,
		     G_TYPE_DOUBLE);
	g_signal_new("drop", GTK_TYPE_DROP_TARGET_ASYNC, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_BOOLEAN, 3, GDK_TYPE_DROP, G_TYPE_DOUBLE,
		     G_TYPE_DOUBLE);
}
static void gtk_drop_target_async_init(GtkDropTargetAsync *self)
{
	self->formats = NULL;
	self->actions = GDK_ACTION_COPY;
}
GtkDropTargetAsync *gtk_drop_target_async_new(GdkContentFormats *formats, GdkDragAction actions)
{
	GtkDropTargetAsync *self = g_object_new(GTK_TYPE_DROP_TARGET_ASYNC, NULL);
	self->formats = formats; /* takes ownership like upstream */
	self->actions = actions;
	return self;
}
void gtk_drop_target_async_set_formats(GtkDropTargetAsync *self, GdkContentFormats *formats)
{
	g_return_if_fail(GTK_IS_DROP_TARGET_ASYNC(self));
	if (self->formats == formats)
		return;
	if (self->formats)
		gdk_content_formats_unref(self->formats);
	self->formats = formats;
}
GdkContentFormats *gtk_drop_target_async_get_formats(GtkDropTargetAsync *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET_ASYNC(self), NULL);
	return self->formats;
}
void gtk_drop_target_async_set_actions(GtkDropTargetAsync *self, GdkDragAction actions)
{
	g_return_if_fail(GTK_IS_DROP_TARGET_ASYNC(self));
	self->actions = actions;
}
GdkDragAction gtk_drop_target_async_get_actions(GtkDropTargetAsync *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET_ASYNC(self), GDK_ACTION_NONE);
	return self->actions;
}
void gtk_drop_target_async_reject_drop(GtkDropTargetAsync *self, GdkDrop *drop)
{
	(void)self; (void)drop;
}
