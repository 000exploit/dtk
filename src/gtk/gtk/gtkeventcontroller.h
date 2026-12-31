/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventController base class. */
#ifndef __GTK_EVENT_CONTROLLER_H__
#define __GTK_EVENT_CONTROLLER_H__

#include <gdk/gdk.h>
#include <gtk/gtktypes.h>
#include <gtk/gtkenums.h>

/**
 * SECTION:gtkeventcontroller
 * @title: Event Controllers
 * @short_description: Ancillary objects that handle events for widgets
 *
 * Event controllers are attached to widgets with
 * gtk_widget_add_controller() and receive pointer, touch, key, scroll and
 * focus events during capture, target and bubble propagation phases.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_EVENT_CONTROLLER:
 *
 * Gets the #GType of #GtkEventController.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EVENT_CONTROLLER (gtk_event_controller_get_type())
/**
 * gtk_event_controller_get_type:
 *
 * Returns the #GType identifier for #GtkEventController.
 *
 * Returns: the #GType of #GtkEventController
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_event_controller_get_type(void);
/**
 * GtkEventController:
 *
 * Base class for event controllers.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkEventController, gtk_event_controller, GTK, EVENT_CONTROLLER, GObject)

/**
 * GtkEventControllerClass:
 * @parent_class: parent class
 * @set_widget: attaches the controller to a widget
 * @unset_widget: detaches the controller from its widget
 * @reset: resets the controller state
 * @filter_event: returns %TRUE if an event should be ignored
 * @handle_event: handles an event with widget-relative coordinates
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkEventController.
 *
 * Since: 4.24
 */
struct _GtkEventControllerClass {
	GObjectClass parent_class;

	void (*set_widget)(GtkEventController *controller, GtkWidget *widget);
	void (*unset_widget)(GtkEventController *controller);
	void (*reset)(GtkEventController *controller);
	gboolean (*filter_event)(GtkEventController *controller, GdkEvent *event);
	gboolean (*handle_event)(GtkEventController *controller, GdkEvent *event,
				 double x, double y);

	gpointer padding[8];
};

/**
 * gtk_event_controller_new:
 *
 * Creates a plain event controller with no event handlers.
 *
 * This is a DTK extension; upstream GTK keeps #GtkEventController abstract.
 * The returned controller does nothing until subclassed or extended.
 *
 * Returns: (transfer full): a new #GtkEventController
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkEventController *gtk_event_controller_new(void);
/**
 * gtk_event_controller_get_widget:
 * @controller: a #GtkEventController
 *
 * Returns the widget this controller is attached to, or %NULL.
 *
 * Returns: (transfer none) (nullable): the #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_event_controller_get_widget(GtkEventController *controller);
/**
 * gtk_event_controller_reset:
 * @controller: a #GtkEventController
 *
 * Resets @controller to a clean state, cancelling active gestures.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_event_controller_reset(GtkEventController *controller);
/**
 * gtk_event_controller_get_propagation_phase:
 * @controller: a #GtkEventController
 *
 * Gets the propagation phase of @controller.
 *
 * Returns: the #GtkPropagationPhase
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkPropagationPhase gtk_event_controller_get_propagation_phase(GtkEventController *controller);
/**
 * gtk_event_controller_set_propagation_phase:
 * @controller: a #GtkEventController
 * @phase: the new #GtkPropagationPhase
 *
 * Sets the propagation phase at which @controller handles events.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_event_controller_set_propagation_phase(GtkEventController *controller,
							   GtkPropagationPhase phase);
/**
 * gtk_event_controller_get_propagation_limit:
 * @controller: a #GtkEventController
 *
 * Gets the propagation limit of @controller.
 *
 * Returns: the #GtkPropagationLimit
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkPropagationLimit gtk_event_controller_get_propagation_limit(GtkEventController *controller);
/**
 * gtk_event_controller_set_propagation_limit:
 * @controller: a #GtkEventController
 * @limit: the new #GtkPropagationLimit
 *
 * Sets the propagation limit of @controller.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_event_controller_set_propagation_limit(GtkEventController *controller,
							   GtkPropagationLimit limit);
/**
 * gtk_event_controller_get_name:
 * @controller: a #GtkEventController
 *
 * Gets the debugging name of @controller.
 *
 * Returns: (nullable) (transfer none): the controller name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_event_controller_get_name(GtkEventController *controller);
/**
 * gtk_event_controller_set_name:
 * @controller: a #GtkEventController
 * @name: (nullable): the controller name
 *
 * Sets a debugging name on @controller.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_event_controller_set_name(GtkEventController *controller, const char *name);
/**
 * gtk_event_controller_set_static_name:
 * @controller: a #GtkEventController
 * @name: (nullable): a static controller name
 *
 * Sets a static debugging name on @controller.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_event_controller_set_static_name(GtkEventController *controller, const char *name);
/**
 * gtk_event_controller_get_current_event:
 * @controller: a #GtkEventController
 *
 * Returns the event currently being handled by @controller, or %NULL.
 *
 * Returns: (nullable) (transfer none): the current #GdkEvent
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEvent *gtk_event_controller_get_current_event(GtkEventController *controller);
/**
 * gtk_event_controller_get_current_event_time:
 * @controller: a #GtkEventController
 *
 * Returns the timestamp of the event currently handled by @controller.
 *
 * Returns: the event timestamp, or 0
 *
 * Since: 4.0
 */
DTK_PUBLIC guint32 gtk_event_controller_get_current_event_time(GtkEventController *controller);
/**
 * gtk_event_controller_get_current_event_device:
 * @controller: a #GtkEventController
 *
 * Returns the device of the event currently handled by @controller.
 *
 * Returns: (nullable) (transfer none): the #GdkDevice
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDevice *gtk_event_controller_get_current_event_device(GtkEventController *controller);
/**
 * gtk_event_controller_get_current_event_state:
 * @controller: a #GtkEventController
 *
 * Returns the modifier state of the event currently handled by @controller.
 *
 * Returns: the #GdkModifierType state
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkModifierType gtk_event_controller_get_current_event_state(GtkEventController *controller);

G_END_DECLS

#endif /* __GTK_EVENT_CONTROLLER_H__ */
