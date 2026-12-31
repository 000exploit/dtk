/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerFocus. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkeventcontrollerfocus.h>

typedef struct {
	gboolean is_focus;
	gboolean contains_focus;
} GtkEventControllerFocusPrivate;

enum { PROP_0, PROP_IS_FOCUS, PROP_CONTAINS_FOCUS, N_PROPS };
enum { SIG_ENTER, SIG_LEAVE, N_SIGNALS };

static GParamSpec *focus_props[N_PROPS];
static guint focus_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkEventControllerFocus, gtk_event_controller_focus,
			   GTK_TYPE_EVENT_CONTROLLER)

static GtkEventControllerFocusPrivate *focus_priv(GtkEventControllerFocus *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   GTK_TYPE_EVENT_CONTROLLER_FOCUS);
}

static void focus_reset(GtkEventController *controller)
{
	GtkEventControllerFocusPrivate *priv =
		focus_priv(GTK_EVENT_CONTROLLER_FOCUS(controller));
	priv->is_focus = FALSE;
	priv->contains_focus = FALSE;
	GTK_EVENT_CONTROLLER_CLASS(gtk_event_controller_focus_parent_class)->reset(controller);
}

void dtk_event_controller_focus_crossing(GtkEventControllerFocus *focus, gboolean in_chain,
					 gboolean is_focus)
{
	if (!focus || !GTK_IS_EVENT_CONTROLLER_FOCUS(focus))
		return;
	GtkEventControllerFocusPrivate *priv = focus_priv(focus);
	gboolean contains = in_chain != FALSE;
	gboolean self_focus = contains && is_focus != FALSE;
	gboolean old_contains = priv->contains_focus;
	if (old_contains && !contains)
		g_signal_emit(focus, focus_signals[SIG_LEAVE], 0);
	if (priv->is_focus != self_focus) {
		priv->is_focus = self_focus;
		g_object_notify_by_pspec(G_OBJECT(focus), focus_props[PROP_IS_FOCUS]);
	}
	if (old_contains != contains) {
		priv->contains_focus = contains;
		g_object_notify_by_pspec(G_OBJECT(focus), focus_props[PROP_CONTAINS_FOCUS]);
	}
	if (contains && !old_contains)
		g_signal_emit(focus, focus_signals[SIG_ENTER], 0);
}

static void focus_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkEventControllerFocusPrivate *priv =
		focus_priv(GTK_EVENT_CONTROLLER_FOCUS(object));
	switch (prop_id) {
	case PROP_IS_FOCUS:
		g_value_set_boolean(value, priv->is_focus);
		break;
	case PROP_CONTAINS_FOCUS:
		g_value_set_boolean(value, priv->contains_focus);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_event_controller_focus_class_init(GtkEventControllerFocusClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	object_class->get_property = focus_get_property;
	controller_class->reset = focus_reset;

	focus_props[PROP_IS_FOCUS] =
		g_param_spec_boolean("is-focus", NULL, NULL, FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_NAME);
	focus_props[PROP_CONTAINS_FOCUS] =
		g_param_spec_boolean("contains-focus", NULL, NULL, FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_NAME);
	g_object_class_install_properties(object_class, N_PROPS, focus_props);

	focus_signals[SIG_ENTER] =
		g_signal_new("enter", GTK_TYPE_EVENT_CONTROLLER_FOCUS, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	focus_signals[SIG_LEAVE] =
		g_signal_new("leave", GTK_TYPE_EVENT_CONTROLLER_FOCUS, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void gtk_event_controller_focus_init(GtkEventControllerFocus *focus)
{
	(void)focus;
}

GtkEventController *gtk_event_controller_focus_new(void)
{
	return g_object_new(GTK_TYPE_EVENT_CONTROLLER_FOCUS, NULL);
}

gboolean gtk_event_controller_focus_contains_focus(GtkEventControllerFocus *self)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_FOCUS(self), FALSE);
	return focus_priv(self)->contains_focus;
}

gboolean gtk_event_controller_focus_is_focus(GtkEventControllerFocus *self)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_FOCUS(self), FALSE);
	return focus_priv(self)->is_focus;
}
