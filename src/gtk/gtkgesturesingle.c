/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureSingle. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkgesturesingle.h>

typedef struct {
	GdkEventSequence *current_sequence;
	guint button;
	guint current_button;
	gboolean touch_only;
	gboolean exclusive;
} GtkGestureSinglePrivate;

enum { PROP_0, PROP_TOUCH_ONLY, PROP_EXCLUSIVE, PROP_BUTTON, N_PROPS };

static GParamSpec *single_props[N_PROPS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkGestureSingle, gtk_gesture_single, GTK_TYPE_GESTURE)

static GtkGestureSinglePrivate *single_priv(GtkGestureSingle *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GESTURE_SINGLE);
}

static void single_cancel(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureSinglePrivate *priv = single_priv(GTK_GESTURE_SINGLE(gesture));
	if (sequence == priv->current_sequence)
		priv->current_button = 0;
}

static gboolean single_handle_event(GtkEventController *controller, GdkEvent *event, double x,
				    double y)
{
	GtkGestureSingle *gesture = GTK_GESTURE_SINGLE(controller);
	GtkGestureSinglePrivate *priv = single_priv(gesture);
	GdkDevice *device = gdk_event_get_device(event);
	if (!device)
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	GdkInputSource source = gdk_device_get_source(device);
	GdkEventSequence *sequence = NULL;
	guint button = 0;

	switch ((guint)type) {
	case GDK_TOUCH_BEGIN:
	case GDK_TOUCH_UPDATE:
	case GDK_TOUCH_END:
	case GDK_TOUCH_CANCEL:
		sequence = gdk_event_get_event_sequence(event);
		if (priv->exclusive && !gdk_touch_event_get_emulating_pointer(event) &&
		    !gtk_gesture_handles_sequence(GTK_GESTURE(gesture), sequence))
			return FALSE;
		button = 1;
		break;
	case GDK_BUTTON_PRESS:
	case GDK_BUTTON_RELEASE:
		if (priv->touch_only && source != GDK_SOURCE_TOUCHSCREEN)
			return FALSE;
		button = gdk_button_event_get_button(event);
		break;
	case GDK_MOTION_NOTIFY:
		if (priv->touch_only && source != GDK_SOURCE_TOUCHSCREEN)
			return FALSE;
		if (!gtk_gesture_handles_sequence(GTK_GESTURE(gesture), NULL))
			return FALSE;
		if (priv->current_button > 0 && priv->current_button <= 5) {
			GdkModifierType mask = (GdkModifierType)(GDK_BUTTON1_MASK
								 << (priv->current_button - 1));
			if (gdk_event_get_modifier_state(event) & mask)
				button = priv->current_button;
		}
		if (button == 0) {
			GdkModifierType state = gdk_event_get_modifier_state(event);
			for (guint i = 0; i < 5; i++) {
				if (state & (GdkModifierType)(GDK_BUTTON1_MASK << i)) {
					button = i + 1;
					break;
				}
			}
		}
		if (button == 0)
			return FALSE;
		break;
	default:
		return FALSE;
	}

	if (button == 0 || (priv->button != 0 && priv->button != button) ||
	    (priv->current_button != 0 && priv->current_button != button)) {
		if (gtk_gesture_is_active(GTK_GESTURE(gesture)))
			gtk_event_controller_reset(controller);
		return FALSE;
	}

	if (type == GDK_BUTTON_PRESS || type == GDK_TOUCH_BEGIN ||
	    type == GDK_MOTION_NOTIFY || type == GDK_TOUCH_UPDATE) {
		if (!gtk_gesture_is_active(GTK_GESTURE(gesture)))
			priv->current_sequence = sequence;
		priv->current_button = button;
	}

	GtkEventControllerClass *parent_class =
		GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_single_parent_class);
	gboolean retval = parent_class->handle_event ? parent_class->handle_event(controller, event, x, y)
						     : FALSE;

	if (sequence == priv->current_sequence &&
	    (type == GDK_BUTTON_RELEASE || type == GDK_TOUCH_END)) {
		priv->current_button = 0;
		if (!gtk_gesture_handles_sequence(GTK_GESTURE(gesture), sequence))
			priv->current_sequence = NULL;
	}
	return retval;
}

static void single_reset(GtkEventController *controller)
{
	GtkGestureSinglePrivate *priv = single_priv(GTK_GESTURE_SINGLE(controller));
	priv->current_sequence = NULL;
	priv->current_button = 0;
	GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_single_parent_class)->reset(controller);
}

static void single_set_property(GObject *object, guint prop_id, const GValue *value,
				GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkGestureSingle *gesture = GTK_GESTURE_SINGLE(object);
	switch (prop_id) {
	case PROP_TOUCH_ONLY:
		gtk_gesture_single_set_touch_only(gesture, g_value_get_boolean(value));
		break;
	case PROP_EXCLUSIVE:
		gtk_gesture_single_set_exclusive(gesture, g_value_get_boolean(value));
		break;
	case PROP_BUTTON:
		gtk_gesture_single_set_button(gesture, g_value_get_uint(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void single_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkGestureSinglePrivate *priv = single_priv(GTK_GESTURE_SINGLE(object));
	switch (prop_id) {
	case PROP_TOUCH_ONLY:
		g_value_set_boolean(value, priv->touch_only);
		break;
	case PROP_EXCLUSIVE:
		g_value_set_boolean(value, priv->exclusive);
		break;
	case PROP_BUTTON:
		g_value_set_uint(value, priv->button);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_gesture_single_class_init(GtkGestureSingleClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	GtkGestureClass *gesture_class = GTK_GESTURE_CLASS(klass);
	object_class->set_property = single_set_property;
	object_class->get_property = single_get_property;
	controller_class->handle_event = single_handle_event;
	controller_class->reset = single_reset;
	gesture_class->cancel = single_cancel;

	single_props[PROP_TOUCH_ONLY] =
		g_param_spec_boolean("touch-only", NULL, NULL, FALSE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					     G_PARAM_EXPLICIT_NOTIFY);
	single_props[PROP_EXCLUSIVE] =
		g_param_spec_boolean("exclusive", NULL, NULL, TRUE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					     G_PARAM_EXPLICIT_NOTIFY);
	single_props[PROP_BUTTON] =
		g_param_spec_uint("button", NULL, NULL, 0, G_MAXUINT, 1,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					  G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, N_PROPS, single_props);
}

static void gtk_gesture_single_init(GtkGestureSingle *gesture)
{
	GtkGestureSinglePrivate *priv = single_priv(gesture);
	priv->touch_only = FALSE;
	priv->exclusive = TRUE;
	priv->button = GDK_BUTTON_PRIMARY;
	priv->current_button = 0;
	priv->current_sequence = NULL;
}

gboolean gtk_gesture_single_get_touch_only(GtkGestureSingle *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_SINGLE(gesture), FALSE);
	return single_priv(gesture)->touch_only;
}

void gtk_gesture_single_set_touch_only(GtkGestureSingle *gesture, gboolean touch_only)
{
	g_return_if_fail(GTK_IS_GESTURE_SINGLE(gesture));
	GtkGestureSinglePrivate *priv = single_priv(gesture);
	touch_only = touch_only != FALSE;
	if (priv->touch_only == touch_only)
		return;
	priv->touch_only = touch_only;
	g_object_notify_by_pspec(G_OBJECT(gesture), single_props[PROP_TOUCH_ONLY]);
}

gboolean gtk_gesture_single_get_exclusive(GtkGestureSingle *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_SINGLE(gesture), FALSE);
	return single_priv(gesture)->exclusive;
}

void gtk_gesture_single_set_exclusive(GtkGestureSingle *gesture, gboolean exclusive)
{
	g_return_if_fail(GTK_IS_GESTURE_SINGLE(gesture));
	GtkGestureSinglePrivate *priv = single_priv(gesture);
	exclusive = exclusive != FALSE;
	if (priv->exclusive == exclusive)
		return;
	priv->exclusive = exclusive;
	g_object_notify_by_pspec(G_OBJECT(gesture), single_props[PROP_EXCLUSIVE]);
}

guint gtk_gesture_single_get_button(GtkGestureSingle *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_SINGLE(gesture), 0);
	return single_priv(gesture)->button;
}

void gtk_gesture_single_set_button(GtkGestureSingle *gesture, guint button)
{
	g_return_if_fail(GTK_IS_GESTURE_SINGLE(gesture));
	GtkGestureSinglePrivate *priv = single_priv(gesture);
	if (priv->button == button)
		return;
	priv->button = button;
	g_object_notify_by_pspec(G_OBJECT(gesture), single_props[PROP_BUTTON]);
}

guint gtk_gesture_single_get_current_button(GtkGestureSingle *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_SINGLE(gesture), 0);
	return single_priv(gesture)->current_button;
}

GdkEventSequence *gtk_gesture_single_get_current_sequence(GtkGestureSingle *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_SINGLE(gesture), NULL);
	return single_priv(gesture)->current_sequence;
}
