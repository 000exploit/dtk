/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK internal event controller / gesture dispatch helpers. */
#ifndef DTK_GTK_EVENTCONTROLLER_PRIVATE_H
#define DTK_GTK_EVENTCONTROLLER_PRIVATE_H

#include "gtk-private.h"
#include <gtk/gtkeventcontroller.h>
#include <gtk/gtkeventcontrollermotion.h>
#include <gtk/gtkeventcontrollerfocus.h>

G_BEGIN_DECLS

void dtk_event_controller_attach_widget(GtkEventController *controller, GtkWidget *widget);
void dtk_event_controller_detach_widget(GtkEventController *controller);

/* Dispatch an event through controllers attached to @target and ancestors.
 * Coordinates are in root/window space; each controller receives widget-local
 * coordinates. Returns TRUE when a controller consumed the event. */
gboolean dtk_widget_dispatch_controllers(GtkWidget *target, GdkEvent *event,
					 double root_x, double root_y);

gboolean dtk_widget_dispatch_controllers_phase(GtkWidget *target, GdkEvent *event,
					       double root_x, double root_y,
					       GtkPropagationPhase phase);
GtkWidget *dtk_event_controller_get_current_target(GtkEventController *controller);

gboolean dtk_event_controllers_handle_key(GtkWindow *window, GdkEvent *event);
gboolean dtk_widget_run_controllers_key(GtkWidget *widget, GdkEvent *event);

void dtk_widget_reset_controllers(GtkWidget *widget);

/* Motion / focus crossing helpers (implemented by motion/focus controllers). */
void dtk_event_controller_motion_crossing(GtkEventControllerMotion *motion,
					  gboolean in_chain, gboolean is_pointer,
					  double x, double y);
void dtk_event_controllers_pointer_crossing(GList **old_chain, GList *new_chain,
					    GdkEvent *event, double root_x, double root_y);
void dtk_event_controller_focus_crossing(GtkEventControllerFocus *focus,
					 gboolean in_chain, gboolean is_focus);
void dtk_event_controllers_focus_changed(GtkWidget *old_focus, GtkWidget *new_focus);

/* Gesture helpers implemented in gtkgesture.c. */
void dtk_gesture_notify_claimed(GtkGesture *gesture);
gboolean dtk_gesture_get_sequence_state_internal(GtkGesture *gesture,
						 GdkEventSequence *sequence,
						 gboolean *exists);
void dtk_gesture_claim_from_widget(GtkWidget *widget);

/* Widget helpers. */
double dtk_event_widget_local_x(GtkWidget *widget, double root_x);
double dtk_event_widget_local_y(GtkWidget *widget, double root_y);
GList *dtk_event_build_widget_chain(GtkWidget *target);
gboolean dtk_event_target_in_chain(GtkWidget *widget, GList *chain);

G_END_DECLS

#endif /* DTK_GTK_EVENTCONTROLLER_PRIVATE_H */
