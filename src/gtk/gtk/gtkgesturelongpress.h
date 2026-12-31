/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureLongPress. */
#ifndef __GTK_GESTURE_LONG_PRESS_H__
#define __GTK_GESTURE_LONG_PRESS_H__

#include <gtk/gtkgesturesingle.h>

/**
 * SECTION:gtkgesturelongpress
 * @title: Long Press Gesture
 * @short_description: Gesture for press-and-hold recognition
 *
 * Recognizes a long press after a configurable timeout. The gesture claims
 * the sequence when pressed fires so a following release does not activate
 * the underlying widget.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_GESTURE_LONG_PRESS:
 *
 * Gets the #GType of #GtkGestureLongPress.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GESTURE_LONG_PRESS (gtk_gesture_long_press_get_type())
/**
 * gtk_gesture_long_press_get_type:
 *
 * Returns the #GType identifier for #GtkGestureLongPress.
 *
 * Returns: the #GType of #GtkGestureLongPress
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_gesture_long_press_get_type(void);
/**
 * GtkGestureLongPress:
 *
 * Long press gesture.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGestureLongPress, gtk_gesture_long_press, GTK, GESTURE_LONG_PRESS,
			 GtkGestureSingle)
/**
 * GtkGestureLongPressClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGestureLongPress.
 *
 * Since: 4.24
 */
struct _GtkGestureLongPressClass {
	GtkGestureSingleClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_gesture_long_press_new:
 *
 * Creates a new long press gesture.
 *
 * Returns: (transfer full): a new #GtkGestureLongPress
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkGesture *gtk_gesture_long_press_new(void);
/**
 * gtk_gesture_long_press_set_delay_factor:
 * @gesture: a #GtkGestureLongPress
 * @delay_factor: the delay factor
 *
 * Sets the delay factor scaled against the default 500 ms long-press time.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_gesture_long_press_set_delay_factor(GtkGestureLongPress *gesture,
							double delay_factor);
/**
 * gtk_gesture_long_press_get_delay_factor:
 * @gesture: a #GtkGestureLongPress
 *
 * Returns the delay factor.
 *
 * Returns: the delay factor
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_gesture_long_press_get_delay_factor(GtkGestureLongPress *gesture);
/**
 * gtk_gesture_long_press_set_delay:
 * @gesture: a #GtkGestureLongPress
 * @delay: delay in milliseconds
 *
 * DTK extension: sets the long-press timeout in milliseconds directly.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_gesture_long_press_set_delay(GtkGestureLongPress *gesture, guint delay);
/**
 * gtk_gesture_long_press_get_delay:
 * @gesture: a #GtkGestureLongPress
 *
 * DTK extension: returns the long-press timeout in milliseconds.
 *
 * Returns: the delay in milliseconds
 *
 * Since: 4.24
 */
DTK_PUBLIC guint gtk_gesture_long_press_get_delay(GtkGestureLongPress *gesture);

G_END_DECLS

#endif /* __GTK_GESTURE_LONG_PRESS_H__ */
