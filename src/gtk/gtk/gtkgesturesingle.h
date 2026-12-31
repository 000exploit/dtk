/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureSingle. */
#ifndef __GTK_GESTURE_SINGLE_H__
#define __GTK_GESTURE_SINGLE_H__

#include <gtk/gtkgesture.h>

/**
 * SECTION:gtkgesturesingle
 * @title: Single Touch Gestures
 * @short_description: Base class for single-touch and pointer gestures
 *
 * #GtkGestureSingle is a #GtkGesture subclass optimized for single-touch and
 * mouse gestures, with button, touch-only and exclusive properties.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_GESTURE_SINGLE:
 *
 * Gets the #GType of #GtkGestureSingle.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GESTURE_SINGLE (gtk_gesture_single_get_type())
/**
 * gtk_gesture_single_get_type:
 *
 * Returns the #GType identifier for #GtkGestureSingle.
 *
 * Returns: the #GType of #GtkGestureSingle
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_gesture_single_get_type(void);
/**
 * GtkGestureSingle:
 *
 * Base class for single-touch and pointer gestures.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGestureSingle, gtk_gesture_single, GTK, GESTURE_SINGLE, GtkGesture)
/**
 * GtkGestureSingleClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGestureSingle.
 *
 * Since: 4.24
 */
struct _GtkGestureSingleClass {
	GtkGestureClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_gesture_single_get_touch_only:
 * @gesture: a #GtkGestureSingle
 *
 * Returns whether @gesture handles only touch events.
 *
 * Returns: %TRUE if only touch events are handled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_single_get_touch_only(GtkGestureSingle *gesture);
/**
 * gtk_gesture_single_set_touch_only:
 * @gesture: a #GtkGestureSingle
 * @touch_only: whether to handle only touch events
 *
 * Sets whether @gesture handles only touch events.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_gesture_single_set_touch_only(GtkGestureSingle *gesture, gboolean touch_only);
/**
 * gtk_gesture_single_get_exclusive:
 * @gesture: a #GtkGestureSingle
 *
 * Returns whether @gesture is exclusive.
 *
 * Returns: %TRUE if the gesture is exclusive
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_single_get_exclusive(GtkGestureSingle *gesture);
/**
 * gtk_gesture_single_set_exclusive:
 * @gesture: a #GtkGestureSingle
 * @exclusive: whether the gesture is exclusive
 *
 * Sets whether @gesture only listens to pointer and pointer-emulated events.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_gesture_single_set_exclusive(GtkGestureSingle *gesture, gboolean exclusive);
/**
 * gtk_gesture_single_get_button:
 * @gesture: a #GtkGestureSingle
 *
 * Returns the button number @gesture listens to (0 means any button).
 *
 * Returns: the button number
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_gesture_single_get_button(GtkGestureSingle *gesture);
/**
 * gtk_gesture_single_set_button:
 * @gesture: a #GtkGestureSingle
 * @button: the button number, or 0 for any button
 *
 * Sets the button number @gesture listens to.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_gesture_single_set_button(GtkGestureSingle *gesture, guint button);
/**
 * gtk_gesture_single_get_current_button:
 * @gesture: a #GtkGestureSingle
 *
 * Returns the button currently being pressed, or 0.
 *
 * Returns: the current button
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_gesture_single_get_current_button(GtkGestureSingle *gesture);
/**
 * gtk_gesture_single_get_current_sequence:
 * @gesture: a #GtkGestureSingle
 *
 * Returns the sequence currently being interacted with, or %NULL for pointer
 * events.
 *
 * Returns: (nullable) (transfer none): the current #GdkEventSequence
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEventSequence *gtk_gesture_single_get_current_sequence(GtkGestureSingle *gesture);

G_END_DECLS

#endif /* __GTK_GESTURE_SINGLE_H__ */
