/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDragSource — source-compatible subset of GTK 4. */
#ifndef __GTK_DRAG_SOURCE_H__
#define __GTK_DRAG_SOURCE_H__

#include <gtk/gtkgesturesingle.h>
#include <gdk/gdk.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_DRAG_SOURCE:
 *
 * Gets the #GType of #GtkDragSource.
 *
 * Since: 4.0
 */
#define GTK_TYPE_DRAG_SOURCE (gtk_drag_source_get_type())

/**
 * gtk_drag_source_get_type:
 *
 * Returns the #GType identifier for #GtkDragSource.
 *
 * Returns: the #GType of #GtkDragSource
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_drag_source_get_type(void);

/**
 * GtkDragSource:
 *
 * Event controller for drag sources.
 *
 * Since: 4.0
 */
struct _GtkDragSourceClass {
	GtkGestureSingleClass parent_class;
};
#define GTK_DRAG_SOURCE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_DRAG_SOURCE, GtkDragSource))
#define GTK_IS_DRAG_SOURCE(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_DRAG_SOURCE))
#define GTK_DRAG_SOURCE_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), GTK_TYPE_DRAG_SOURCE, GtkDragSourceClass))
#define GTK_IS_DRAG_SOURCE_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GTK_TYPE_DRAG_SOURCE))
#define GTK_DRAG_SOURCE_GET_CLASS(obj) (G_TYPE_INSTANCE_GET_CLASS((obj), GTK_TYPE_DRAG_SOURCE, GtkDragSourceClass))
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkDragSource, g_object_unref)

DTK_PUBLIC GtkDragSource *gtk_drag_source_new(void);
DTK_PUBLIC void gtk_drag_source_set_content(GtkDragSource *source,
					    GdkContentProvider *content);
DTK_PUBLIC GdkContentProvider *gtk_drag_source_get_content(GtkDragSource *source);
DTK_PUBLIC void gtk_drag_source_set_actions(GtkDragSource *source, GdkDragAction actions);
DTK_PUBLIC GdkDragAction gtk_drag_source_get_actions(GtkDragSource *source);
DTK_PUBLIC void gtk_drag_source_set_icon(GtkDragSource *source, GdkPaintable *paintable,
					 int hot_x, int hot_y);
DTK_PUBLIC void gtk_drag_source_drag_cancel(GtkDragSource *source);
DTK_PUBLIC GdkDrag *gtk_drag_source_get_drag(GtkDragSource *source);
DTK_PUBLIC gboolean gtk_drag_check_threshold(GtkWidget *widget, int start_x, int start_y,
					     int current_x, int current_y);

G_END_DECLS

#endif /* __GTK_DRAG_SOURCE_H__ */
