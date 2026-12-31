/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerMotion. */
#ifndef __GTK_EVENT_CONTROLLER_MOTION_H__
#define __GTK_EVENT_CONTROLLER_MOTION_H__

#include <gdk/gdk.h>
#include <gtk/gtkeventcontroller.h>

/**
 * SECTION:gtkeventcontrollermotion
 * @title: Event Controller Motion
 * @short_description: Event controller tracking pointer motion and crossing
 *
 * Tracks the pointer position and emits enter, leave and motion signals in
 * widget coordinates.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_EVENT_CONTROLLER_MOTION:
 *
 * Gets the #GType of #GtkEventControllerMotion.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EVENT_CONTROLLER_MOTION (gtk_event_controller_motion_get_type())
/**
 * gtk_event_controller_motion_get_type:
 *
 * Returns the #GType identifier for #GtkEventControllerMotion.
 *
 * Returns: the #GType of #GtkEventControllerMotion
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_event_controller_motion_get_type(void);
/**
 * GtkEventControllerMotion:
 *
 * Event controller that tracks pointer motion.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkEventControllerMotion, gtk_event_controller_motion, GTK,
			 EVENT_CONTROLLER_MOTION, GtkEventController)
/**
 * GtkEventControllerMotionClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkEventControllerMotion.
 *
 * Since: 4.24
 */
struct _GtkEventControllerMotionClass {
	GtkEventControllerClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_event_controller_motion_new:
 *
 * Creates a new motion event controller.
 *
 * Returns: (transfer full): a new #GtkEventControllerMotion
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEventController *gtk_event_controller_motion_new(void);
/**
 * gtk_event_controller_motion_contains_pointer:
 * @self: a #GtkEventControllerMotion
 *
 * Returns whether the pointer is within @self or one of its children.
 *
 * Returns: %TRUE if the pointer is contained
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_event_controller_motion_contains_pointer(GtkEventControllerMotion *self);
/**
 * gtk_event_controller_motion_is_pointer:
 * @self: a #GtkEventControllerMotion
 *
 * Returns whether the pointer is in the widget itself rather than a child.
 *
 * Returns: %TRUE if the pointer is over the widget itself
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_event_controller_motion_is_pointer(GtkEventControllerMotion *self);

G_END_DECLS

#endif /* __GTK_EVENT_CONTROLLER_MOTION_H__ */
