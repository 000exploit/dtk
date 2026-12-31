/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDragIcon (GTK 4). */
#ifndef __GTK_DRAG_ICON_H__
#define __GTK_DRAG_ICON_H__
#include <gtk/gtkwidget.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GTK_TYPE_DRAG_ICON (gtk_drag_icon_get_type())
DTK_PUBLIC GType gtk_drag_icon_get_type(void);
G_DECLARE_FINAL_TYPE(GtkDragIcon, gtk_drag_icon, GTK, DRAG_ICON, GtkWidget)
#define GTK_DRAG_ICON(o) (G_TYPE_CHECK_INSTANCE_CAST((o), GTK_TYPE_DRAG_ICON, GtkDragIcon))
#define GTK_IS_DRAG_ICON(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_DRAG_ICON))
DTK_PUBLIC GtkWidget *gtk_drag_icon_get_for_drag(GdkDrag *drag);
DTK_PUBLIC void gtk_drag_icon_set_child(GtkDragIcon *self, GtkWidget *child);
DTK_PUBLIC GtkWidget *gtk_drag_icon_get_child(GtkDragIcon *self);
G_END_DECLS
#endif
