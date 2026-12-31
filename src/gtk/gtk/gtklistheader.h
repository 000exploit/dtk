/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkListHeader — per-section header object handed to header factories. */
#ifndef __GTK_LIST_HEADER_H__
#define __GTK_LIST_HEADER_H__

#include <gtk/gtktypes.h>

G_BEGIN_DECLS

#define GTK_TYPE_LIST_HEADER (gtk_list_header_get_type())

G_DECLARE_FINAL_TYPE(GtkListHeader, gtk_list_header, GTK, LIST_HEADER, GObject)

DTK_PUBLIC gpointer gtk_list_header_get_item(GtkListHeader *self);
DTK_PUBLIC guint gtk_list_header_get_start(GtkListHeader *self);
DTK_PUBLIC guint gtk_list_header_get_end(GtkListHeader *self);
DTK_PUBLIC guint gtk_list_header_get_n_items(GtkListHeader *self);
DTK_PUBLIC void gtk_list_header_set_child(GtkListHeader *self, GtkWidget *child);
DTK_PUBLIC GtkWidget *gtk_list_header_get_child(GtkListHeader *self);

G_END_DECLS

#endif /* __GTK_LIST_HEADER_H__ */
