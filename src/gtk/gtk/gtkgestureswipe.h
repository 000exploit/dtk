/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureSwipe. */
#ifndef __GTK_GESTURE_SWIPE_H__
#define __GTK_GESTURE_SWIPE_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkgesturesingle.h>

/**
 * SECTION:gtkgestureswipe
 * @title: Swipe Gesture
 * @short_description: Gesture for swipe interactions
 *
 * Recognizes a finger-up swipe and reports the velocity in pixels/second.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_GESTURE_SWIPE:
 *
 * Gets the #GType of #GtkGestureSwipe.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GESTURE_SWIPE (gtk_gesture_swipe_get_type())
/**
 * gtk_gesture_swipe_get_type:
 *
 * Returns the #GType identifier for #GtkGestureSwipe.
 *
 * Returns: the #GType of #GtkGestureSwipe
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_gesture_swipe_get_type(void);
/**
 * GtkGestureSwipe:
 *
 * Swipe gesture.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGestureSwipe, gtk_gesture_swipe, GTK, GESTURE_SWIPE,
			 GtkGestureSingle)
/**
 * GtkGestureSwipeClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGestureSwipe.
 *
 * Since: 4.24
 */
struct _GtkGestureSwipeClass {
	GtkGestureSingleClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_gesture_swipe_new:
 *
 * Creates a new swipe gesture.
 *
 * Returns: (transfer full): a new #GtkGestureSwipe
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkGesture *gtk_gesture_swipe_new(void);
/**
 * gtk_gesture_swipe_get_velocity:
 * @gesture: a #GtkGestureSwipe
 * @velocity_x: (out) (nullable): return location for the x velocity
 * @velocity_y: (out) (nullable): return location for the y velocity
 *
 * Gets the current swipe velocity in pixels/second.
 *
 * Returns: %TRUE if the gesture is recognized and velocity was calculated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_swipe_get_velocity(GtkGestureSwipe *gesture, double *velocity_x,
						   double *velocity_y);

G_END_DECLS

#endif /* __GTK_GESTURE_SWIPE_H__ */
