/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWindowHandle draggable titlebar container. */
#ifndef __GTK_WINDOW_HANDLE_H__
#define __GTK_WINDOW_HANDLE_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkwindowhandle
 * @title: Window Handle
 * @short_description: Draggable titlebar area container
 *
 * #GtkWindowHandle contains a single child and starts a window move when
 * the pointer is dragged inside it.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_WINDOW_HANDLE:
 *
 * Gets the #GType of #GtkWindowHandle.
 *
 * Since: 4.0
 */
#define GTK_TYPE_WINDOW_HANDLE (gtk_window_handle_get_type())
/**
 * gtk_window_handle_get_type:
 *
 * Returns the #GType identifier for #GtkWindowHandle.
 *
 * Returns: the #GType of #GtkWindowHandle
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_window_handle_get_type(void);
/**
 * GtkWindowHandle:
 *
 * Single-child window drag handle container.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkWindowHandle, gtk_window_handle, GTK, WINDOW_HANDLE, GtkWidget)

/**
 * gtk_window_handle_new:
 *
 * Creates a new #GtkWindowHandle.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_window_handle_new(void);
/**
 * gtk_window_handle_get_child:
 * @self: a #GtkWindowHandle
 *
 * Returns the child.
 *
 * Returns: (transfer none) (nullable): the child #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_window_handle_get_child(GtkWindowHandle *self);
/**
 * gtk_window_handle_set_child:
 * @self: a #GtkWindowHandle
 * @child: (nullable): the child widget
 *
 * Sets the child.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_handle_set_child(GtkWindowHandle *self, GtkWidget *child);

G_END_DECLS

#endif /* __GTK_WINDOW_HANDLE_H__ */
