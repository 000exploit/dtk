/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureLongPress. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkgesturelongpress.h>
#include "dtk-gesture-timer.h"

#include <math.h>
#include <stdlib.h>

typedef struct {
	double initial_x;
	double initial_y;
	double delay_factor;
	guint delay_ms;
	gboolean custom_delay;
	gboolean cancelled;
	gboolean triggered;
	DtkGestureTimer timer;
} GtkGestureLongPressPrivate;

enum { PROP_0, PROP_DELAY_FACTOR, PROP_DELAY, N_PROPS };
enum { SIG_PRESSED, SIG_CANCELLED, N_SIGNALS };

static GParamSpec *longpress_props[N_PROPS];
static guint longpress_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkGestureLongPress, gtk_gesture_long_press, GTK_TYPE_GESTURE_SINGLE)

static GtkGestureLongPressPrivate *longpress_priv(GtkGestureLongPress *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GESTURE_LONG_PRESS);
}

static double longpress_threshold(void)
{
	const char *env = getenv("DTK_DRAG_THRESHOLD");
	if (env && *env) {
		int v = atoi(env);
		if (v > 0)
			return (double)v;
	}
	return 8.0;
}

static guint longpress_effective_delay(GtkGestureLongPress *gesture)
{
	GtkGestureLongPressPrivate *priv = longpress_priv(gesture);
	if (priv->custom_delay)
		return priv->delay_ms;
	double scaled = priv->delay_factor * 500.0;
	if (scaled < 1.0)
		scaled = 1.0;
	return (guint)(scaled + 0.5);
}

static void longpress_cancel_internal(GtkGestureLongPress *gesture, gboolean emit_cancelled)
{
	GtkGestureLongPressPrivate *priv = longpress_priv(gesture);
	gboolean was_pending = priv->timer.active;
	dtk_gesture_timer_stop(&priv->timer);
	if (was_pending && emit_cancelled)
		g_signal_emit(gesture, longpress_signals[SIG_CANCELLED], 0);
	priv->cancelled = FALSE;
	priv->triggered = FALSE;
}

static void longpress_timeout(gpointer data)
{
	GtkGestureLongPress *gesture = GTK_GESTURE_LONG_PRESS(data);
	GtkGestureLongPressPrivate *priv = longpress_priv(gesture);
	if (priv->cancelled)
		return;
	priv->triggered = TRUE;
	GdkEventSequence *sequence = gtk_gesture_get_last_updated_sequence(GTK_GESTURE(gesture));
	double x = priv->initial_x, y = priv->initial_y;
	gtk_gesture_get_point(GTK_GESTURE(gesture), sequence, &x, &y);
	g_signal_emit(gesture, longpress_signals[SIG_PRESSED], 0, x, y);
	if (gtk_gesture_get_sequence_state(GTK_GESTURE(gesture), sequence) !=
	    GTK_EVENT_SEQUENCE_DENIED)
		gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

static gboolean longpress_check(GtkGesture *gesture)
{
	GtkGestureLongPressPrivate *priv = longpress_priv(GTK_GESTURE_LONG_PRESS(gesture));
	if (priv->cancelled)
		return FALSE;
	GtkGestureClass *parent = GTK_GESTURE_CLASS(gtk_gesture_long_press_parent_class);
	return parent->check ? parent->check(gesture) : TRUE;
}

static void longpress_begin(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(gesture);
	GtkGestureLongPressPrivate *priv = longpress_priv(lp);
	GdkEventSequence *current = gtk_gesture_single_get_current_sequence(
		GTK_GESTURE_SINGLE(gesture));
	GdkEvent *event = gtk_gesture_get_last_event(gesture, current);
	if (!event)
		event = gtk_gesture_get_last_event(gesture, sequence);
	if (!event)
		return;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_BUTTON_PRESS && type != GDK_TOUCH_BEGIN)
		return;
	gtk_gesture_get_point(gesture, current, &priv->initial_x, &priv->initial_y);
	priv->cancelled = FALSE;
	priv->triggered = FALSE;
	dtk_gesture_timer_stop(&priv->timer);
	guint delay = longpress_effective_delay(lp);
	if (delay == 0)
		delay = 1;
	dtk_gesture_timer_start(&priv->timer,
				gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture)),
				delay, longpress_timeout, lp);
}

static void longpress_update(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(gesture);
	GtkGestureLongPressPrivate *priv = longpress_priv(lp);
	double x = 0.0, y = 0.0;
	if (!gtk_gesture_get_point(gesture, sequence, &x, &y))
		return;
	double threshold = longpress_threshold();
	if (fabs(x - priv->initial_x) > threshold || fabs(y - priv->initial_y) > threshold) {
		if (priv->timer.active) {
			dtk_gesture_timer_stop(&priv->timer);
			g_signal_emit(lp, longpress_signals[SIG_CANCELLED], 0);
		}
		priv->cancelled = TRUE;
	}
}

static void longpress_end(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(gesture);
	GtkGestureLongPressPrivate *priv = longpress_priv(lp);
	if (priv->timer.active) {
		dtk_gesture_timer_stop(&priv->timer);
		g_signal_emit(lp, longpress_signals[SIG_CANCELLED], 0);
	}
	priv->cancelled = FALSE;
	priv->triggered = FALSE;
	(void)sequence;
}

static void longpress_cancel(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(gesture);
	longpress_cancel_internal(lp, TRUE);
	GtkGestureClass *parent = GTK_GESTURE_CLASS(gtk_gesture_long_press_parent_class);
	if (parent->cancel)
		parent->cancel(gesture, sequence);
}

static void longpress_reset(GtkEventController *controller)
{
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(controller);
	longpress_cancel_internal(lp, TRUE);
	GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_long_press_parent_class)->reset(controller);
}

static void longpress_finalize(GObject *object)
{
	GtkGestureLongPressPrivate *priv =
		longpress_priv(GTK_GESTURE_LONG_PRESS(object));
	dtk_gesture_timer_stop(&priv->timer);
	G_OBJECT_CLASS(gtk_gesture_long_press_parent_class)->finalize(object);
}

static void longpress_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(object);
	switch (prop_id) {
	case PROP_DELAY_FACTOR:
		gtk_gesture_long_press_set_delay_factor(lp, g_value_get_double(value));
		break;
	case PROP_DELAY:
		gtk_gesture_long_press_set_delay(lp, g_value_get_uint(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void longpress_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkGestureLongPress *lp = GTK_GESTURE_LONG_PRESS(object);
	GtkGestureLongPressPrivate *priv = longpress_priv(lp);
	switch (prop_id) {
	case PROP_DELAY_FACTOR:
		g_value_set_double(value, priv->delay_factor);
		break;
	case PROP_DELAY:
		g_value_set_uint(value, longpress_effective_delay(lp));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_gesture_long_press_class_init(GtkGestureLongPressClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	GtkGestureClass *gesture_class = GTK_GESTURE_CLASS(klass);
	object_class->finalize = longpress_finalize;
	object_class->set_property = longpress_set_property;
	object_class->get_property = longpress_get_property;
	controller_class->reset = longpress_reset;
	gesture_class->check = longpress_check;
	gesture_class->begin = longpress_begin;
	gesture_class->update = longpress_update;
	gesture_class->end = longpress_end;
	gesture_class->cancel = longpress_cancel;

	longpress_props[PROP_DELAY_FACTOR] =
		g_param_spec_double("delay-factor", NULL, NULL, 0.0, 1000.0, 1.0,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					    G_PARAM_EXPLICIT_NOTIFY);
	longpress_props[PROP_DELAY] =
		g_param_spec_uint("delay", NULL, NULL, 0, G_MAXUINT, 500,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					  G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, N_PROPS, longpress_props);

	longpress_signals[SIG_PRESSED] =
		g_signal_new("pressed", GTK_TYPE_GESTURE_LONG_PRESS, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE,
			     G_TYPE_DOUBLE);
	longpress_signals[SIG_CANCELLED] =
		g_signal_new("cancelled", GTK_TYPE_GESTURE_LONG_PRESS, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void gtk_gesture_long_press_init(GtkGestureLongPress *gesture)
{
	GtkGestureLongPressPrivate *priv = longpress_priv(gesture);
	priv->delay_factor = 1.0;
	priv->delay_ms = 500;
	priv->custom_delay = FALSE;
}

GtkGesture *gtk_gesture_long_press_new(void)
{
	return g_object_new(GTK_TYPE_GESTURE_LONG_PRESS, NULL);
}

void gtk_gesture_long_press_set_delay_factor(GtkGestureLongPress *gesture, double delay_factor)
{
	g_return_if_fail(GTK_IS_GESTURE_LONG_PRESS(gesture));
	GtkGestureLongPressPrivate *priv = longpress_priv(gesture);
	if (delay_factor < 0.0)
		delay_factor = 0.0;
	if (priv->delay_factor == delay_factor)
		return;
	priv->delay_factor = delay_factor;
	priv->custom_delay = FALSE;
	g_object_notify_by_pspec(G_OBJECT(gesture), longpress_props[PROP_DELAY_FACTOR]);
	g_object_notify_by_pspec(G_OBJECT(gesture), longpress_props[PROP_DELAY]);
}

double gtk_gesture_long_press_get_delay_factor(GtkGestureLongPress *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_LONG_PRESS(gesture), 1.0);
	return longpress_priv(gesture)->delay_factor;
}

void gtk_gesture_long_press_set_delay(GtkGestureLongPress *gesture, guint delay)
{
	g_return_if_fail(GTK_IS_GESTURE_LONG_PRESS(gesture));
	GtkGestureLongPressPrivate *priv = longpress_priv(gesture);
	if (priv->custom_delay && priv->delay_ms == delay)
		return;
	priv->delay_ms = delay;
	priv->custom_delay = TRUE;
	g_object_notify_by_pspec(G_OBJECT(gesture), longpress_props[PROP_DELAY]);
}

guint gtk_gesture_long_press_get_delay(GtkGestureLongPress *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE_LONG_PRESS(gesture), 0);
	return longpress_effective_delay(gesture);
}
