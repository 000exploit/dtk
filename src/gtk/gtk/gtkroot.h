/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkRoot interface, source-compatible with GTK 4.24 gtk/gtkroot.h
 * (original upstream interface design by Benjamin Otte;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtkroot.h).
 */
#ifndef __GTK_ROOT_H__
#define __GTK_ROOT_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkroot
 * @title: Root
 * @short_description: Interface for root widgets
 *
 * #GtkRoot is an interface implemented by widgets that can act as the root
 * of a widget hierarchy, managing layout, drawing, event delivery and
 * keyboard focus. #GtkWindow implements it by default; a custom native root
 * can implement both #GtkNative and #GtkRoot.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_ROOT:
 *
 * Gets the #GType of #GtkRoot.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ROOT (gtk_root_get_type())
/**
 * gtk_root_get_type:
 *
 * Returns the #GType identifier for #GtkRoot.
 *
 * Returns: the #GType of #GtkRoot
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_root_get_type(void);

/**
 * GtkRoot:
 *
 * Interface for root widgets.
 *
 * Since: 4.0
 */
G_DECLARE_INTERFACE(GtkRoot, gtk_root, GTK, ROOT, GtkWidget)

/**
 * gtk_root_get_display:
 * @self: a #GtkRoot
 *
 * Returns the #GdkDisplay of @self.
 *
 * Returns: (transfer none) the #GdkDisplay
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkDisplay *gtk_root_get_display(GtkRoot *self);
/**
 * gtk_root_set_focus:
 * @self: a #GtkRoot
 * @focus: (nullable) a #GtkWidget, or %NULL
 *
 * Sets the focused widget of @self.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_root_set_focus(GtkRoot *self, GtkWidget *focus);
/**
 * gtk_root_get_focus:
 * @self: a #GtkRoot
 *
 * Returns the focused widget of @self, or %NULL.
 *
 * Returns: (transfer none) (nullable) the focused #GtkWidget
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkWidget *gtk_root_get_focus(GtkRoot *self);

G_END_DECLS

#endif /* __GTK_ROOT_H__ */
