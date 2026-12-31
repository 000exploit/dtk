/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureDrag. */
#ifndef __GTK_GESTURE_DRAG_H__
#define __GTK_GESTURE_DRAG_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkgesturesingle.h>

/**
 * SECTION:gtkgesturedrag
 * @title: Drag Gesture
 * @short_description: Gesture for drag interactions
 *
 * Recognizes dragging once the pointer moves past the drag threshold and
 * reports offsets from the initial press point.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_GESTURE_DRAG:
 *
 * Gets the #GType of #GtkGestureDrag.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GESTURE_DRAG (gtk_gesture_drag_get_type())
/**
 * gtk_gesture_drag_get_type:
 *
 * Returns the #GType identifier for #GtkGestureDrag.
 *
 * Returns: the #GType of #GtkGestureDrag
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_gesture_drag_get_type(void);
/**
 * GtkGestureDrag:
 *
 * Drag gesture.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGestureDrag, gtk_gesture_drag, GTK, GESTURE_DRAG,
			 GtkGestureSingle)
/**
 * GtkGestureDragClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGestureDrag.
 *
 * Since: 4.24
 */
struct _GtkGestureDragClass {
	GtkGestureSingleClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_gesture_drag_new:
 *
 * Creates a new drag gesture.
 *
 * Returns: (transfer full): a new #GtkGestureDrag
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkGesture *gtk_gesture_drag_new(void);
/**
 * gtk_gesture_drag_get_start_point:
 * @gesture: a #GtkGestureDrag
 * @x: (out) (nullable): return location for the start x coordinate
 * @y: (out) (nullable): return location for the start y coordinate
 *
 * Retrieves the drag start point in widget coordinates.
 *
 * Returns: %TRUE if the gesture is active
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_drag_get_start_point(GtkGestureDrag *gesture, double *x,
						     double *y);
/**
 * gtk_gesture_drag_get_offset:
 * @gesture: a #GtkGestureDrag
 * @x: (out) (nullable): return location for the x offset
 * @y: (out) (nullable): return location for the y offset
 *
 * Retrieves the current offset from the drag start point.
 *
 * Returns: %TRUE if the gesture is active
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_drag_get_offset(GtkGestureDrag *gesture, double *x, double *y);

G_END_DECLS

#endif /* __GTK_GESTURE_DRAG_H__ */
