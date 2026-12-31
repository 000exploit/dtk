/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureClick. */
#ifndef __GTK_GESTURE_CLICK_H__
#define __GTK_GESTURE_CLICK_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkgesturesingle.h>

/**
 * SECTION:gtkgestureclick
 * @title: Click Gesture
 * @short_description: Gesture for single and multiple clicks
 *
 * Recognizes single, double and multiple clicks with button filtering,
 * consecutive-click distance/time tracking and touch-to-click emulation.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_GESTURE_CLICK:
 *
 * Gets the #GType of #GtkGestureClick.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GESTURE_CLICK (gtk_gesture_click_get_type())
/**
 * gtk_gesture_click_get_type:
 *
 * Returns the #GType identifier for #GtkGestureClick.
 *
 * Returns: the #GType of #GtkGestureClick
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_gesture_click_get_type(void);
/**
 * GtkGestureClick:
 *
 * Click gesture.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGestureClick, gtk_gesture_click, GTK, GESTURE_CLICK,
			 GtkGestureSingle)
/**
 * GtkGestureClickClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGestureClick.
 *
 * Since: 4.24
 */
struct _GtkGestureClickClass {
	GtkGestureSingleClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_gesture_click_new:
 *
 * Creates a new click gesture.
 *
 * Returns: (transfer full): a new #GtkGestureClick
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkGesture *gtk_gesture_click_new(void);

G_END_DECLS

#endif /* __GTK_GESTURE_CLICK_H__ */
