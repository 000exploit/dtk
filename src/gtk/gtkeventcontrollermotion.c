/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerMotion. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkeventcontrollermotion.h>

typedef struct {
	gboolean is_pointer;
	gboolean contains_pointer;
} GtkEventControllerMotionPrivate;

enum { PROP_0, PROP_IS_POINTER, PROP_CONTAINS_POINTER, N_PROPS };
enum { SIG_ENTER, SIG_LEAVE, SIG_MOTION, N_SIGNALS };

static GParamSpec *motion_props[N_PROPS];
static guint motion_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkEventControllerMotion, gtk_event_controller_motion,
			   GTK_TYPE_EVENT_CONTROLLER)

static GtkEventControllerMotionPrivate *motion_priv(GtkEventControllerMotion *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   GTK_TYPE_EVENT_CONTROLLER_MOTION);
}

static gboolean motion_handle_event(GtkEventController *controller, GdkEvent *event, double x,
				    double y)
{
	if (gdk_event_get_event_type(event) == GDK_MOTION_NOTIFY)
		g_signal_emit(controller, motion_signals[SIG_MOTION], 0, x, y);
	return FALSE;
}

static void motion_reset(GtkEventController *controller)
{
	GtkEventControllerMotionPrivate *priv =
		motion_priv(GTK_EVENT_CONTROLLER_MOTION(controller));
	priv->is_pointer = FALSE;
	priv->contains_pointer = FALSE;
	GTK_EVENT_CONTROLLER_CLASS(gtk_event_controller_motion_parent_class)->reset(controller);
}

void dtk_event_controller_motion_crossing(GtkEventControllerMotion *motion, gboolean in_chain,
					  gboolean is_pointer, double x, double y)
{
	if (!motion || !GTK_IS_EVENT_CONTROLLER_MOTION(motion))
		return;
	GtkEventControllerMotionPrivate *priv = motion_priv(motion);
	gboolean contains = in_chain != FALSE;
	gboolean pointer = contains && is_pointer != FALSE;
	gboolean old_contains = priv->contains_pointer;
	if (old_contains && !contains)
		g_signal_emit(motion, motion_signals[SIG_LEAVE], 0);
	gboolean changed = FALSE;
	if (priv->is_pointer != pointer) {
		priv->is_pointer = pointer;
		changed = TRUE;
	}
	if (priv->contains_pointer != contains) {
		priv->contains_pointer = contains;
		changed = TRUE;
	}
	if (changed)
		g_object_notify_by_pspec(G_OBJECT(motion), motion_props[PROP_IS_POINTER]);
	if (old_contains != contains)
		g_object_notify_by_pspec(G_OBJECT(motion),
					 motion_props[PROP_CONTAINS_POINTER]);
	if (contains && !old_contains)
		g_signal_emit(motion, motion_signals[SIG_ENTER], 0, x, y);
}

static void motion_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkEventControllerMotionPrivate *priv =
		motion_priv(GTK_EVENT_CONTROLLER_MOTION(object));
	switch (prop_id) {
	case PROP_IS_POINTER:
		g_value_set_boolean(value, priv->is_pointer);
		break;
	case PROP_CONTAINS_POINTER:
		g_value_set_boolean(value, priv->contains_pointer);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_event_controller_motion_class_init(GtkEventControllerMotionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	object_class->get_property = motion_get_property;
	controller_class->handle_event = motion_handle_event;
	controller_class->reset = motion_reset;

	motion_props[PROP_IS_POINTER] =
		g_param_spec_boolean("is-pointer", NULL, NULL, FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_NAME);
	motion_props[PROP_CONTAINS_POINTER] =
		g_param_spec_boolean("contains-pointer", NULL, NULL, FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_NAME);
	g_object_class_install_properties(object_class, N_PROPS, motion_props);

	motion_signals[SIG_ENTER] =
		g_signal_new("enter", GTK_TYPE_EVENT_CONTROLLER_MOTION, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE,
			     G_TYPE_DOUBLE);
	motion_signals[SIG_LEAVE] =
		g_signal_new("leave", GTK_TYPE_EVENT_CONTROLLER_MOTION, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	motion_signals[SIG_MOTION] =
		g_signal_new("motion", GTK_TYPE_EVENT_CONTROLLER_MOTION, G_SIGNAL_RUN_FIRST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE,
			     G_TYPE_DOUBLE);
}

static void gtk_event_controller_motion_init(GtkEventControllerMotion *motion)
{
	(void)motion;
}

GtkEventController *gtk_event_controller_motion_new(void)
{
	return g_object_new(GTK_TYPE_EVENT_CONTROLLER_MOTION, NULL);
}

gboolean gtk_event_controller_motion_contains_pointer(GtkEventControllerMotion *self)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_MOTION(self), FALSE);
	return motion_priv(self)->contains_pointer;
}

gboolean gtk_event_controller_motion_is_pointer(GtkEventControllerMotion *self)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_MOTION(self), FALSE);
	return motion_priv(self)->is_pointer;
}
