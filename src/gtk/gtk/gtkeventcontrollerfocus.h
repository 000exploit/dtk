/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerFocus. */
#ifndef __GTK_EVENT_CONTROLLER_FOCUS_H__
#define __GTK_EVENT_CONTROLLER_FOCUS_H__

#include <gdk/gdk.h>
#include <gtk/gtkeventcontroller.h>

/**
 * SECTION:gtkeventcontrollerfocus
 * @title: Event Controller Focus
 * @short_description: Event controller tracking keyboard focus
 *
 * Tracks keyboard focus entering and leaving the widget hierarchy.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_EVENT_CONTROLLER_FOCUS:
 *
 * Gets the #GType of #GtkEventControllerFocus.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EVENT_CONTROLLER_FOCUS (gtk_event_controller_focus_get_type())
/**
 * gtk_event_controller_focus_get_type:
 *
 * Returns the #GType identifier for #GtkEventControllerFocus.
 *
 * Returns: the #GType of #GtkEventControllerFocus
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_event_controller_focus_get_type(void);
/**
 * GtkEventControllerFocus:
 *
 * Event controller that tracks keyboard focus.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkEventControllerFocus, gtk_event_controller_focus, GTK,
			 EVENT_CONTROLLER_FOCUS, GtkEventController)
/**
 * GtkEventControllerFocusClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkEventControllerFocus.
 *
 * Since: 4.24
 */
struct _GtkEventControllerFocusClass {
	GtkEventControllerClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_event_controller_focus_new:
 *
 * Creates a new focus event controller.
 *
 * Returns: (transfer full): a new #GtkEventControllerFocus
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEventController *gtk_event_controller_focus_new(void);
/**
 * gtk_event_controller_focus_contains_focus:
 * @self: a #GtkEventControllerFocus
 *
 * Returns whether focus is contained in @self or a descendant.
 *
 * Returns: %TRUE if focus is contained
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_event_controller_focus_contains_focus(GtkEventControllerFocus *self);
/**
 * gtk_event_controller_focus_is_focus:
 * @self: a #GtkEventControllerFocus
 *
 * Returns whether the widget itself has focus.
 *
 * Returns: %TRUE if the widget has focus
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_event_controller_focus_is_focus(GtkEventControllerFocus *self);

G_END_DECLS

#endif /* __GTK_EVENT_CONTROLLER_FOCUS_H__ */
