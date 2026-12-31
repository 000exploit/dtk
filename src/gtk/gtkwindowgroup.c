/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "gtk-private.h"
#include <gtk/gtkwindowgroup.h>

struct _GtkWindowGroup {
	GObject parent_instance;
	GList *windows; /* borrowed weak pointers */
};
G_DEFINE_FINAL_TYPE(GtkWindowGroup, gtk_window_group, G_TYPE_OBJECT)

static void gtk_window_group_finalize(GObject *object)
{
	GtkWindowGroup *self = GTK_WINDOW_GROUP(object);
	g_list_free(self->windows);
	self->windows = NULL;
	G_OBJECT_CLASS(gtk_window_group_parent_class)->finalize(object);
}

static void gtk_window_group_class_init(GtkWindowGroupClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_window_group_finalize;
}

static void gtk_window_group_init(GtkWindowGroup *self)
{
	self->windows = NULL;
}

GtkWindowGroup *gtk_window_group_new(void)
{
	return g_object_new(GTK_TYPE_WINDOW_GROUP, NULL);
}

void gtk_window_group_add_window(GtkWindowGroup *group, GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW_GROUP(group));
	g_return_if_fail(GTK_IS_WINDOW(window));
	if (!g_list_find(group->windows, window))
		group->windows = g_list_prepend(group->windows, window);
}

void gtk_window_group_remove_window(GtkWindowGroup *group, GtkWindow *window)
{
	g_return_if_fail(GTK_IS_WINDOW_GROUP(group));
	group->windows = g_list_remove(group->windows, window);
}

GList *gtk_window_group_list_windows(GtkWindowGroup *group)
{
	g_return_val_if_fail(GTK_IS_WINDOW_GROUP(group), NULL);
	return group->windows;
}
