/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWindowGroup minimal subset. */
#ifndef __GTK_WINDOW_GROUP_H__
#define __GTK_WINDOW_GROUP_H__

#include <gtk/gtkwindow.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_WINDOW_GROUP (gtk_window_group_get_type())
DTK_PUBLIC GType gtk_window_group_get_type(void);
G_DECLARE_FINAL_TYPE(GtkWindowGroup, gtk_window_group, GTK, WINDOW_GROUP, GObject)

DTK_PUBLIC GtkWindowGroup *gtk_window_group_new(void);
DTK_PUBLIC void gtk_window_group_add_window(GtkWindowGroup *group, GtkWindow *window);
DTK_PUBLIC void gtk_window_group_remove_window(GtkWindowGroup *group, GtkWindow *window);
DTK_PUBLIC GList *gtk_window_group_list_windows(GtkWindowGroup *group);

G_END_DECLS
#endif
