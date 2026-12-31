/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWidgetPaintable — source-compatible subset of GTK 4. */
#ifndef __GTK_WIDGET_PAINTABLE_H__
#define __GTK_WIDGET_PAINTABLE_H__

#include <gtk/gtkwidget.h>
#include <gdk/gdkpaintable.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_WIDGET_PAINTABLE:
 *
 * Gets the #GType of #GtkWidgetPaintable.
 *
 * Since: 4.0
 */
#define GTK_TYPE_WIDGET_PAINTABLE (gtk_widget_paintable_get_type())

/**
 * gtk_widget_paintable_get_type:
 *
 * Returns the #GType identifier for #GtkWidgetPaintable.
 *
 * Returns: the #GType of #GtkWidgetPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_widget_paintable_get_type(void);

/**
 * GtkWidgetPaintable:
 *
 * A #GdkPaintable that displays the contents of a widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkWidgetPaintable, gtk_widget_paintable, GTK, WIDGET_PAINTABLE, GObject)

DTK_PUBLIC GdkPaintable *gtk_widget_paintable_new(GtkWidget *widget);
DTK_PUBLIC GtkWidget *gtk_widget_paintable_get_widget(GtkWidgetPaintable *self);
DTK_PUBLIC void gtk_widget_paintable_set_widget(GtkWidgetPaintable *self, GtkWidget *widget);

G_END_DECLS

#endif /* __GTK_WIDGET_PAINTABLE_H__ */
