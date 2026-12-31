/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerKey. */
#ifndef __GTK_EVENT_CONTROLLER_KEY_H__
#define __GTK_EVENT_CONTROLLER_KEY_H__

#include <gdk/gdk.h>
#include <gtk/gtkeventcontroller.h>

/**
 * SECTION:gtkeventcontrollerkey
 * @title: Event Controller Key
 * @short_description: Event controller for key events
 *
 * Handles key press/release events and emits key-pressed, key-released and
 * modifiers signals.
 */

G_BEGIN_DECLS

/**
 * GTK_TYPE_EVENT_CONTROLLER_KEY:
 *
 * Gets the #GType of #GtkEventControllerKey.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EVENT_CONTROLLER_KEY (gtk_event_controller_key_get_type())
/**
 * gtk_event_controller_key_get_type:
 *
 * Returns the #GType identifier for #GtkEventControllerKey.
 *
 * Returns: the #GType of #GtkEventControllerKey
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_event_controller_key_get_type(void);
/**
 * GtkEventControllerKey:
 *
 * Event controller that handles key events.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkEventControllerKey, gtk_event_controller_key, GTK,
			 EVENT_CONTROLLER_KEY, GtkEventController)
/**
 * GtkEventControllerKeyClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkEventControllerKey.
 *
 * Since: 4.24
 */
struct _GtkEventControllerKeyClass {
	GtkEventControllerClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_event_controller_key_new:
 *
 * Creates a new key event controller.
 *
 * Returns: (transfer full): a new #GtkEventControllerKey
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEventController *gtk_event_controller_key_new(void);
/**
 * gtk_event_controller_key_set_im_context:
 * @controller: a #GtkEventControllerKey
 * @im_context: (nullable): a #GtkIMContext
 *
 * Sets a minimal input method context for @controller.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_event_controller_key_set_im_context(GtkEventControllerKey *controller,
							GtkIMContext *im_context);
/**
 * gtk_event_controller_key_get_im_context:
 * @controller: a #GtkEventControllerKey
 *
 * Returns the input method context of @controller.
 *
 * Returns: (nullable) (transfer none): the #GtkIMContext
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIMContext *gtk_event_controller_key_get_im_context(GtkEventControllerKey *controller);
/**
 * gtk_event_controller_key_forward:
 * @controller: a #GtkEventControllerKey
 * @widget: a #GtkWidget
 *
 * Forwards the current event of @controller to @widget.
 *
 * Returns: %TRUE if the event was handled
 *
 * Since: 4.0
 * Deprecated: 4.24
 */
DTK_PUBLIC gboolean gtk_event_controller_key_forward(GtkEventControllerKey *controller,
						     GtkWidget *widget);
/**
 * gtk_event_controller_key_get_group:
 * @controller: a #GtkEventControllerKey
 *
 * Gets the key group (layout) of the current event.
 *
 * Returns: the key group
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_event_controller_key_get_group(GtkEventControllerKey *controller);

G_END_DECLS

#endif /* __GTK_EVENT_CONTROLLER_KEY_H__ */
