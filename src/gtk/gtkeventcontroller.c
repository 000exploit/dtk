/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkEventController base class and controller event dispatch.
 *
 * Controllers are attached to widgets with gtk_widget_add_controller() and
 * receive events during capture (root to target), target (event widget) and
 * bubble (target to root) phases. PropCagation stops when a controller returns
 * TRUE; the native root always terminates the chain.
 */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkeventcontrollerkey.h>
#include <gtk/gtkeventcontrollermotion.h>
#include <gtk/gtkeventcontrollerfocus.h>
#include <gtk/gtkgesture.h>

#include <string.h>

typedef struct {
	GtkWidget *widget; /* borrowed */
	GtkPropagationPhase phase;
	GtkPropagationLimit limit;
	char *name;
	gboolean name_static;
	GdkEvent *event; /* owned while dispatching */
	GtkWidget *target; /* owned while dispatching */
} GtkEventControllerPrivate;

enum {
	PROP_0,
	PROP_WIDGET,
	PROP_PROPAGATION_PHASE,
	PROP_PROPAGATION_LIMIT,
	PROP_NAME
};

static GParamSpec *controller_props[PROP_NAME + 1];

G_DEFINE_TYPE_WITH_PRIVATE(GtkEventController, gtk_event_controller, G_TYPE_OBJECT)

GType gtk_propagation_phase_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_PHASE_NONE, "GTK_PHASE_NONE", "none" },
			{ GTK_PHASE_CAPTURE, "GTK_PHASE_CAPTURE", "capture" },
			{ GTK_PHASE_BUBBLE, "GTK_PHASE_BUBBLE", "bubble" },
			{ GTK_PHASE_TARGET, "GTK_PHASE_TARGET", "target" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkPropagationPhase", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_propagation_limit_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_LIMIT_NONE, "GTK_LIMIT_NONE", "none" },
			{ GTK_LIMIT_SAME_NATIVE, "GTK_LIMIT_SAME_NATIVE", "same-native" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkPropagationLimit", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_event_sequence_state_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_EVENT_SEQUENCE_NONE, "GTK_EVENT_SEQUENCE_NONE", "none" },
			{ GTK_EVENT_SEQUENCE_CLAIMED, "GTK_EVENT_SEQUENCE_CLAIMED", "claimed" },
			{ GTK_EVENT_SEQUENCE_DENIED, "GTK_EVENT_SEQUENCE_DENIED", "denied" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkEventSequenceState", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

static void gtk_event_controller_set_widget_default(GtkEventController *self, GtkWidget *widget)
{
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_EVENT_CONTROLLER);
	priv->widget = widget;
}

static void gtk_event_controller_unset_widget_default(GtkEventController *self)
{
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_EVENT_CONTROLLER);
	gtk_event_controller_reset(self);
	priv->widget = NULL;
}

static void gtk_event_controller_reset_default(GtkEventController *self)
{
	(void)self;
}

static gboolean gtk_event_controller_filter_event_default(GtkEventController *self, GdkEvent *event)
{
	(void)self;
	(void)event;
	return FALSE;
}

static gboolean gtk_event_controller_handle_event_default(GtkEventController *self, GdkEvent *event,
							  double x, double y)
{
	(void)self;
	(void)event;
	(void)x;
	(void)y;
	return FALSE;
}

static void gtk_event_controller_set_property(GObject *object, guint prop_id, const GValue *value,
					      GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkEventController *controller = GTK_EVENT_CONTROLLER(object);
	switch (prop_id) {
	case PROP_PROPAGATION_PHASE:
		gtk_event_controller_set_propagation_phase(controller, g_value_get_enum(value));
		break;
	case PROP_PROPAGATION_LIMIT:
		gtk_event_controller_set_propagation_limit(controller, g_value_get_enum(value));
		break;
	case PROP_NAME: {
		GtkEventControllerPrivate *priv = g_type_instance_get_private((GTypeInstance *)object,
									      GTK_TYPE_EVENT_CONTROLLER);
		if (!priv->name_static)
			g_free(priv->name);
		priv->name = g_value_dup_string(value);
		priv->name_static = FALSE;
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_event_controller_get_property(GObject *object, guint prop_id, GValue *value,
					      GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkEventController *controller = GTK_EVENT_CONTROLLER(object);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)object, GTK_TYPE_EVENT_CONTROLLER);
	switch (prop_id) {
	case PROP_WIDGET:
		g_value_set_object(value, priv->widget);
		break;
	case PROP_PROPAGATION_PHASE:
		g_value_set_enum(value, priv->phase);
		break;
	case PROP_PROPAGATION_LIMIT:
		g_value_set_enum(value, priv->limit);
		break;
	case PROP_NAME:
		g_value_set_string(value, priv->name);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
	(void)controller;
}

static void gtk_event_controller_finalize(GObject *object)
{
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)object, GTK_TYPE_EVENT_CONTROLLER);
	if (!priv->name_static)
		g_free(priv->name);
	priv->name = NULL;
	g_clear_pointer(&priv->event, gdk_event_unref);
	g_clear_object(&priv->target);
	G_OBJECT_CLASS(gtk_event_controller_parent_class)->finalize(object);
}

static void gtk_event_controller_class_init(GtkEventControllerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_event_controller_set_property;
	object_class->get_property = gtk_event_controller_get_property;
	object_class->finalize = gtk_event_controller_finalize;
	klass->set_widget = gtk_event_controller_set_widget_default;
	klass->unset_widget = gtk_event_controller_unset_widget_default;
	klass->reset = gtk_event_controller_reset_default;
	klass->filter_event = gtk_event_controller_filter_event_default;
	klass->handle_event = gtk_event_controller_handle_event_default;

	controller_props[PROP_WIDGET] = g_param_spec_object("widget", "Widget", "Widget",
							    GTK_TYPE_WIDGET,
							    G_PARAM_READABLE | G_PARAM_STATIC_NAME);
	controller_props[PROP_PROPAGATION_PHASE] =
		g_param_spec_enum("propagation-phase", "Propagation phase",
				  "Propagation phase", GTK_TYPE_PROPAGATION_PHASE,
				  GTK_PHASE_BUBBLE,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					  G_PARAM_EXPLICIT_NOTIFY);
	controller_props[PROP_PROPAGATION_LIMIT] =
		g_param_spec_enum("propagation-limit", "Propagation limit",
				  "Propagation limit", GTK_TYPE_PROPAGATION_LIMIT,
				  GTK_LIMIT_SAME_NATIVE,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					  G_PARAM_EXPLICIT_NOTIFY);
	controller_props[PROP_NAME] =
		g_param_spec_string("name", "Name", "Debugging name", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME);
	g_object_class_install_properties(object_class, PROP_NAME + 1, controller_props);
}

static void gtk_event_controller_init(GtkEventController *controller)
{
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	priv->phase = GTK_PHASE_BUBBLE;
	priv->limit = GTK_LIMIT_SAME_NATIVE;
}

GtkEventController *gtk_event_controller_new(void)
{
	return g_object_new(GTK_TYPE_EVENT_CONTROLLER, NULL);
}

GtkWidget *gtk_event_controller_get_widget(GtkEventController *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER(controller), NULL);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	return priv->widget;
}

void dtk_event_controller_attach_widget(GtkEventController *controller, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	GtkEventControllerClass *klass = GTK_EVENT_CONTROLLER_GET_CLASS(controller);
	if (klass->set_widget)
		klass->set_widget(controller, widget);
}

void dtk_event_controller_detach_widget(GtkEventController *controller)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	GtkEventControllerClass *klass = GTK_EVENT_CONTROLLER_GET_CLASS(controller);
	if (klass->unset_widget)
		klass->unset_widget(controller);
}

void gtk_event_controller_reset(GtkEventController *controller)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	GtkEventControllerClass *klass = GTK_EVENT_CONTROLLER_GET_CLASS(controller);
	if (klass->reset)
		klass->reset(controller);
	g_clear_pointer(&priv->event, gdk_event_unref);
	g_clear_object(&priv->target);
}

GtkPropagationPhase gtk_event_controller_get_propagation_phase(GtkEventController *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER(controller), GTK_PHASE_NONE);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	return priv->phase;
}

void gtk_event_controller_set_propagation_phase(GtkEventController *controller,
						GtkPropagationPhase phase)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	g_return_if_fail(phase >= GTK_PHASE_NONE && phase <= GTK_PHASE_TARGET);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	if (priv->phase == phase)
		return;
	priv->phase = phase;
	if (phase == GTK_PHASE_NONE)
		gtk_event_controller_reset(controller);
	if (controller_props[PROP_PROPAGATION_PHASE])
		g_object_notify_by_pspec(G_OBJECT(controller),
					 controller_props[PROP_PROPAGATION_PHASE]);
}

GtkPropagationLimit gtk_event_controller_get_propagation_limit(GtkEventController *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER(controller), GTK_LIMIT_SAME_NATIVE);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	return priv->limit;
}

void gtk_event_controller_set_propagation_limit(GtkEventController *controller,
						GtkPropagationLimit limit)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	if (priv->limit == limit)
		return;
	priv->limit = limit;
	if (controller_props[PROP_PROPAGATION_LIMIT])
		g_object_notify_by_pspec(G_OBJECT(controller),
					 controller_props[PROP_PROPAGATION_LIMIT]);
}

const char *gtk_event_controller_get_name(GtkEventController *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER(controller), NULL);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	return priv->name;
}

void gtk_event_controller_set_name(GtkEventController *controller, const char *name)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	if (!priv->name_static)
		g_free(priv->name);
	priv->name = g_strdup(name);
	priv->name_static = FALSE;
	if (controller_props[PROP_NAME])
		g_object_notify_by_pspec(G_OBJECT(controller), controller_props[PROP_NAME]);
}

void gtk_event_controller_set_static_name(GtkEventController *controller, const char *name)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	if (!priv->name_static)
		g_free(priv->name);
	priv->name = (char *)name;
	priv->name_static = TRUE;
	if (controller_props[PROP_NAME])
		g_object_notify_by_pspec(G_OBJECT(controller), controller_props[PROP_NAME]);
}

GtkWidget *dtk_event_controller_get_current_target(GtkEventController *controller)
{
	if (!controller || !GTK_IS_EVENT_CONTROLLER(controller))
		return NULL;
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	return priv->target;
}

GdkEvent *gtk_event_controller_get_current_event(GtkEventController *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER(controller), NULL);
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	return priv->event;
}

guint32 gtk_event_controller_get_current_event_time(GtkEventController *controller)
{
	GdkEvent *event = gtk_event_controller_get_current_event(controller);
	return event ? gdk_event_get_time(event) : 0;
}

GdkDevice *gtk_event_controller_get_current_event_device(GtkEventController *controller)
{
	GdkEvent *event = gtk_event_controller_get_current_event(controller);
	return event ? gdk_event_get_device(event) : NULL;
}

GdkModifierType gtk_event_controller_get_current_event_state(GtkEventController *controller)
{
	GdkEvent *event = gtk_event_controller_get_current_event(controller);
	return event ? gdk_event_get_modifier_state(event) : 0;
}

/* ------------------------------------------------------------------ */
/* Dispatch helpers                                                    */
/* ------------------------------------------------------------------ */

static void controller_pop_event(GtkEventController *controller, GdkEvent *old_event,
				 GtkWidget *old_target)
{
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	g_clear_pointer(&priv->event, gdk_event_unref);
	g_clear_object(&priv->target);
	priv->event = old_event;
	priv->target = old_target;
}

GList *dtk_event_build_widget_chain(GtkWidget *target)
{
	GList *chain = NULL;
	for (GtkWidget *w = target; w; w = gtk_widget_get_parent(w))
		chain = g_list_append(chain, w);
	return chain;
}

gboolean dtk_event_target_in_chain(GtkWidget *widget, GList *chain)
{
	for (GList *l = chain; l; l = l->next)
		if (l->data == widget)
			return TRUE;
	return FALSE;
}

double dtk_event_widget_local_x(GtkWidget *widget, double root_x)
{
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	return root_x - (double)ox;
}

double dtk_event_widget_local_y(GtkWidget *widget, double root_y)
{
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	return root_y - (double)oy;
}

static gboolean controller_filter_event(GtkEventController *controller, GdkEvent *event,
					GtkWidget *target)
{
	GtkEventControllerPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
	if (priv->widget && !gtk_widget_is_sensitive(priv->widget))
		return TRUE;
	if (priv->limit == GTK_LIMIT_SAME_NATIVE) {
		GtkNative *n1 = priv->widget ? gtk_widget_get_native(priv->widget) : NULL;
		GtkNative *n2 = target ? gtk_widget_get_native(target) : NULL;
		if (n1 != n2)
			return TRUE;
	}
	GtkEventControllerClass *klass = GTK_EVENT_CONTROLLER_GET_CLASS(controller);
	if (klass->filter_event && klass->filter_event(controller, event))
		return TRUE;
	return FALSE;
}

static gboolean run_widget_controllers_phase(GtkWidget *widget, GtkWidget *target, GdkEvent *event,
					     double root_x, double root_y,
					     GtkPropagationPhase phase)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->controllers; l; l = l->next) {
		GtkEventController *controller = l->data;
		if (!controller || !GTK_IS_EVENT_CONTROLLER(controller))
			continue;
		if (gtk_event_controller_get_propagation_phase(controller) != phase)
			continue;
		if (controller_filter_event(controller, event, target))
			continue;
		double lx = dtk_event_widget_local_x(widget, root_x);
		double ly = dtk_event_widget_local_y(widget, root_y);
		g_object_ref(controller);
		GtkEventControllerPrivate *cpriv = g_type_instance_get_private(
			(GTypeInstance *)controller, GTK_TYPE_EVENT_CONTROLLER);
		GdkEvent *old_event = cpriv->event;
		GtkWidget *old_target = cpriv->target;
		cpriv->event = event ? gdk_event_ref(event) : NULL;
		cpriv->target = target ? g_object_ref(target) : NULL;
		GtkEventControllerClass *klass = GTK_EVENT_CONTROLLER_GET_CLASS(controller);
		gboolean handled = FALSE;
		if (klass->handle_event)
			handled = klass->handle_event(controller, event, lx, ly);
		controller_pop_event(controller, old_event, old_target);
		g_object_unref(controller);
		if (handled)
			return TRUE;
	}
	return FALSE;
}

static gboolean run_chain_phase(GList *chain, GtkWidget *target, GdkEvent *event, double root_x,
				double root_y, GtkPropagationPhase phase)
{
	if (phase == GTK_PHASE_CAPTURE) {
		for (GList *l = g_list_last(chain); l; l = l->prev) {
			if (run_widget_controllers_phase(l->data, target, event, root_x, root_y,
							 phase))
				return TRUE;
		}
	} else if (phase == GTK_PHASE_BUBBLE) {
		for (GList *l = chain; l; l = l->next) {
			if (run_widget_controllers_phase(l->data, target, event, root_x, root_y,
							 phase))
				return TRUE;
		}
	} else if (phase == GTK_PHASE_TARGET) {
		if (target)
			return run_widget_controllers_phase(target, target, event, root_x,
							    root_y, phase);
	}
	return FALSE;
}

gboolean dtk_widget_dispatch_controllers_phase(GtkWidget *target, GdkEvent *event, double root_x,
					       double root_y, GtkPropagationPhase phase)
{
	if (!target || !event)
		return FALSE;
	GList *chain = dtk_event_build_widget_chain(target);
	gboolean handled = run_chain_phase(chain, target, event, root_x, root_y, phase);
	g_list_free(chain);
	return handled;
}

gboolean dtk_widget_dispatch_controllers(GtkWidget *target, GdkEvent *event, double root_x,
					 double root_y)
{
	if (!target || !event)
		return FALSE;
	GList *chain = dtk_event_build_widget_chain(target);
	gboolean handled = FALSE;
	if (!handled)
		handled = run_chain_phase(chain, target, event, root_x, root_y,
					  GTK_PHASE_CAPTURE);
	if (!handled)
		handled = run_chain_phase(chain, target, event, root_x, root_y,
					  GTK_PHASE_TARGET);
	if (!handled)
		handled = run_chain_phase(chain, target, event, root_x, root_y,
					  GTK_PHASE_BUBBLE);
	g_list_free(chain);
	return handled;
}

gboolean dtk_event_controllers_handle_key(GtkWindow *window, GdkEvent *event)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	if (!event)
		return FALSE;
	GtkWidget *focus = gtk_window_get_focus(window);
	GtkWidget *target = focus ? focus : GTK_WIDGET(window);
	/* Only dispatch over a focus widget that is rooted in this window. */
	if (focus && dtk_widget_get_window(focus) != window)
		target = GTK_WIDGET(window);
	return dtk_widget_dispatch_controllers(target, event, 0.0, 0.0);
}

gboolean dtk_widget_run_controllers_key(GtkWidget *widget, GdkEvent *event)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	if (!event)
		return FALSE;
	return dtk_widget_dispatch_controllers(widget, event, 0.0, 0.0);
}

void dtk_widget_reset_controllers(GtkWidget *widget)
{
	if (!widget)
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->controllers; l; l = l->next) {
		GtkEventController *controller = l->data;
		if (controller && GTK_IS_EVENT_CONTROLLER(controller))
			gtk_event_controller_reset(controller);
	}
}

void dtk_event_controllers_pointer_crossing(GList **old_chain, GList *new_chain, GdkEvent *event,
					    double root_x, double root_y)
{
	(void)event;
	GList *old = old_chain ? *old_chain : NULL;
	GtkWidget *target = new_chain ? new_chain->data : NULL;
	/* Leave widgets that are no longer under the pointer. */
	for (GList *l = old; l; l = l->next) {
		GtkWidget *w = l->data;
		if (!w || !GTK_IS_WIDGET(w))
			continue;
		if (dtk_event_target_in_chain(w, new_chain))
			continue;
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		for (GList *c = priv->controllers; c; c = c->next) {
			GtkEventController *controller = c->data;
			if (controller && GTK_IS_EVENT_CONTROLLER_MOTION(controller))
				dtk_event_controller_motion_crossing(
					GTK_EVENT_CONTROLLER_MOTION(controller), FALSE, FALSE,
					0.0, 0.0);
		}
	}
	/* Enter / update widgets now under the pointer. */
	for (GList *l = new_chain; l; l = l->next) {
		GtkWidget *w = l->data;
		if (!w || !GTK_IS_WIDGET(w))
			continue;
		double lx = dtk_event_widget_local_x(w, root_x);
		double ly = dtk_event_widget_local_y(w, root_y);
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		for (GList *c = priv->controllers; c; c = c->next) {
			GtkEventController *controller = c->data;
			if (controller && GTK_IS_EVENT_CONTROLLER_MOTION(controller))
				dtk_event_controller_motion_crossing(
					GTK_EVENT_CONTROLLER_MOTION(controller), TRUE,
					w == target, lx, ly);
		}
	}
	if (old_chain) {
		g_list_free(*old_chain);
		*old_chain = g_list_copy(new_chain);
	}
}

void dtk_event_controllers_focus_changed(GtkWidget *old_focus, GtkWidget *new_focus)
{
	GtkWidget *old_chain[128];
	GtkWidget *new_chain[128];
	guint n_old = 0, n_new = 0;
	for (GtkWidget *w = old_focus; w && n_old < G_N_ELEMENTS(old_chain); w = gtk_widget_get_parent(w))
		old_chain[n_old++] = w;
	for (GtkWidget *w = new_focus; w && n_new < G_N_ELEMENTS(new_chain); w = gtk_widget_get_parent(w))
		new_chain[n_new++] = w;
	for (guint i = 0; i < n_old; i++) {
		GtkWidget *w = old_chain[i];
		gboolean in_new = FALSE;
		for (guint j = 0; j < n_new; j++)
			if (new_chain[j] == w)
				in_new = TRUE;
		if (in_new)
			continue;
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		for (GList *c = priv->controllers; c; c = c->next) {
			GtkEventController *controller = c->data;
			if (controller && GTK_IS_EVENT_CONTROLLER_FOCUS(controller))
				dtk_event_controller_focus_crossing(
					GTK_EVENT_CONTROLLER_FOCUS(controller), FALSE, FALSE);
		}
	}
	for (guint i = 0; i < n_new; i++) {
		GtkWidget *w = new_chain[i];
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		for (GList *c = priv->controllers; c; c = c->next) {
			GtkEventController *controller = c->data;
			if (controller && GTK_IS_EVENT_CONTROLLER_FOCUS(controller))
				dtk_event_controller_focus_crossing(
					GTK_EVENT_CONTROLLER_FOCUS(controller), TRUE,
					w == new_focus);
		}
	}
}
