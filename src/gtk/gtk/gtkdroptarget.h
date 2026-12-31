/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDropTarget — source-compatible subset of GTK 4. */
#ifndef __GTK_DROP_TARGET_H__
#define __GTK_DROP_TARGET_H__

#include <gtk/gtkeventcontroller.h>
#include <gdk/gdk.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_DROP_TARGET:
 *
 * Gets the #GType of #GtkDropTarget.
 *
 * Since: 4.0
 */
#define GTK_TYPE_DROP_TARGET (gtk_drop_target_get_type())

/**
 * gtk_drop_target_get_type:
 *
 * Returns the #GType identifier for #GtkDropTarget.
 *
 * Returns: the #GType of #GtkDropTarget
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_drop_target_get_type(void);

/**
 * GtkDropTarget:
 *
 * Event controller for drop targets.
 *
 * Since: 4.0
 */
struct _GtkDropTargetClass {
	GtkEventControllerClass parent_class;
};
#define GTK_DROP_TARGET(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_DROP_TARGET, GtkDropTarget))
#define GTK_IS_DROP_TARGET(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_DROP_TARGET))
#define GTK_DROP_TARGET_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), GTK_TYPE_DROP_TARGET, GtkDropTargetClass))
#define GTK_IS_DROP_TARGET_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GTK_TYPE_DROP_TARGET))
#define GTK_DROP_TARGET_GET_CLASS(obj) (G_TYPE_INSTANCE_GET_CLASS((obj), GTK_TYPE_DROP_TARGET, GtkDropTargetClass))
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkDropTarget, g_object_unref)

DTK_PUBLIC GtkDropTarget *gtk_drop_target_new(GType type, GdkDragAction actions);
DTK_PUBLIC void gtk_drop_target_set_gtypes(GtkDropTarget *self, GType *types, gsize n_types);
DTK_PUBLIC const GType *gtk_drop_target_get_gtypes(GtkDropTarget *self, gsize *n_types);
DTK_PUBLIC GdkContentFormats *gtk_drop_target_get_formats(GtkDropTarget *self);
DTK_PUBLIC void gtk_drop_target_set_actions(GtkDropTarget *self, GdkDragAction actions);
DTK_PUBLIC GdkDragAction gtk_drop_target_get_actions(GtkDropTarget *self);
DTK_PUBLIC void gtk_drop_target_set_preload(GtkDropTarget *self, gboolean preload);
DTK_PUBLIC gboolean gtk_drop_target_get_preload(GtkDropTarget *self);
DTK_PUBLIC GdkDrop *gtk_drop_target_get_current_drop(GtkDropTarget *self);
DTK_PUBLIC GdkDrop *gtk_drop_target_get_drop(GtkDropTarget *self);
DTK_PUBLIC const GValue *gtk_drop_target_get_value(GtkDropTarget *self);
DTK_PUBLIC void gtk_drop_target_reject(GtkDropTarget *self);

G_END_DECLS

#endif /* __GTK_DROP_TARGET_H__ */
