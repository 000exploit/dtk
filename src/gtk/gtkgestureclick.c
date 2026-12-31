/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureClick. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkgestureclick.h>
#include "dtk-gesture-timer.h"

#include <math.h>
#include <stdlib.h>

typedef struct {
	GdkDevice *current_device; /* borrowed */
	double initial_press_x;
	double initial_press_y;
	guint n_presses;
	guint n_release;
	guint current_button;
	guint32 last_press_time;
	DtkGestureTimer stop_timer;
} GtkGestureClickPrivate;

enum { SIG_PRESSED, SIG_RELEASED, SIG_STOPPED, SIG_UNPAIRED_RELEASE, N_SIGNALS };
static guint click_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkGestureClick, gtk_gesture_click, GTK_TYPE_GESTURE_SINGLE)

static GtkGestureClickPrivate *click_priv(GtkGestureClick *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GESTURE_CLICK);
}

static guint click_setting_ms(const char *env_name, guint fallback)
{
	const char *env = getenv(env_name);
	if (env && *env) {
		int v = atoi(env);
		if (v >= 0)
			return (guint)v;
	}
	return fallback;
}

static double click_distance(void)
{
	return (double)click_setting_ms("DTK_DOUBLE_CLICK_DISTANCE", 5);
}

static void click_stop(GtkGestureClick *click)
{
	GtkGestureClickPrivate *priv = click_priv(click);
	if (priv->n_presses == 0)
		return;
	priv->current_device = NULL;
	priv->current_button = 0;
	priv->n_presses = 0;
	dtk_gesture_timer_stop(&priv->stop_timer);
	g_signal_emit(click, click_signals[SIG_STOPPED], 0);
}

static void click_stop_timeout(gpointer data)
{
	click_stop(GTK_GESTURE_CLICK(data));
}

static gboolean click_check_within_threshold(GtkGestureClick *click, double x, double y)
{
	GtkGestureClickPrivate *priv = click_priv(click);
	if (priv->n_presses == 0)
		return TRUE;
	double dist = click_distance();
	if (fabs(priv->initial_press_x - x) < dist && fabs(priv->initial_press_y - y) < dist)
		return TRUE;
	return FALSE;
}

static void click_begin(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureClick *click = GTK_GESTURE_CLICK(gesture);
	GtkGestureClickPrivate *priv = click_priv(click);
	if (!gtk_gesture_handles_sequence(gesture, sequence))
		return;
	GdkEvent *event = gtk_gesture_get_last_event(gesture, sequence);
	if (!event)
		return;
	GdkEventType type = gdk_event_get_event_type(event);
	guint button;
	if (type == GDK_BUTTON_PRESS)
		button = gdk_button_event_get_button(event);
	else if (type == GDK_TOUCH_BEGIN)
		button = 1;
	else
		return;
	if (priv->n_presses > 0 && priv->current_button != button)
		click_stop(click);
	if (priv->current_device && priv->current_device != gdk_event_get_device(event))
		click_stop(click);
	guint double_click_time = click_setting_ms("DTK_DOUBLE_CLICK_TIME", 400);
	guint32 event_time = gdk_event_get_time(event);
	if (priv->n_presses > 0 && event_time > priv->last_press_time &&
	    event_time - priv->last_press_time > double_click_time)
		click_stop(click);
	priv->current_device = gdk_event_get_device(event);
	priv->current_button = button;
	priv->last_press_time = event_time;
	double x = 0.0, y = 0.0;
	gtk_gesture_get_point(gesture, sequence, &x, &y);
	if (priv->n_presses > 0 && !click_check_within_threshold(click, x, y))
		click_stop(click);
	if (priv->stop_timer.active)
		dtk_gesture_timer_stop(&priv->stop_timer);
	dtk_gesture_timer_start(&priv->stop_timer,
				gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture)),
				double_click_time, click_stop_timeout, click);
	guint n_presses = priv->n_release = priv->n_presses + 1;
	g_signal_emit(gesture, click_signals[SIG_PRESSED], 0, (int)n_presses, x, y);
	if (priv->n_presses == 0) {
		priv->initial_press_x = x;
		priv->initial_press_y = y;
	}
	priv->n_presses++;
}

static void click_update(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureClick *click = GTK_GESTURE_CLICK(gesture);
	double x = 0.0, y = 0.0;
	if (!gtk_gesture_get_point(gesture, sequence, &x, &y))
		return;
	GdkEvent *event = gtk_gesture_get_last_event(gesture, sequence);
	double threshold = (double)click_setting_ms("DTK_DRAG_THRESHOLD", 8);
	if (event) {
		GdkEventType type = gdk_event_get_event_type(event);
		if ((type == GDK_MOTION_NOTIFY || type == GDK_TOUCH_UPDATE) &&
		    (fabs(x - click_priv(click)->initial_press_x) > threshold ||
		     fabs(y - click_priv(click)->initial_press_y) > threshold))
			click_stop(click);
	}
}

static void click_end(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureClick *click = GTK_GESTURE_CLICK(gesture);
	GtkGestureClickPrivate *priv = click_priv(click);
	GdkEventSequence *current = gtk_gesture_single_get_current_sequence(
		GTK_GESTURE_SINGLE(gesture));
	double x = 0.0, y = 0.0;
	gboolean interpreted = gtk_gesture_get_point(gesture, current, &x, &y);
	GtkEventSequenceState state = gtk_gesture_get_sequence_state(gesture, current);
	if (current == sequence && state != GTK_EVENT_SEQUENCE_DENIED && interpreted)
		g_signal_emit(gesture, click_signals[SIG_RELEASED], 0, (int)priv->n_release, x, y);
	priv->n_release = 0;
}

static void click_cancel(GtkGesture *gesture, GdkEventSequence *sequence)
{
	click_stop(GTK_GESTURE_CLICK(gesture));
	GtkGestureClass *parent = GTK_GESTURE_CLASS(gtk_gesture_click_parent_class);
	if (parent->cancel)
		parent->cancel(gesture, sequence);
}

static void click_reset(GtkEventController *controller)
{
	GtkGestureClick *click = GTK_GESTURE_CLICK(controller);
	click_stop(click);
	dtk_gesture_timer_stop(&click_priv(click)->stop_timer);
	GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_click_parent_class)->reset(controller);
}

static gboolean click_handle_event(GtkEventController *controller, GdkEvent *event, double x,
				   double y)
{
	GtkGestureClick *click = GTK_GESTURE_CLICK(controller);
	GtkGestureClickPrivate *priv = click_priv(click);
	GdkEventSequence *sequence = gdk_event_get_event_sequence(event);
	GdkEventType type = gdk_event_get_event_type(event);
	if (priv->n_presses == 0 && !gtk_gesture_handles_sequence(GTK_GESTURE(controller), sequence) &&
	    (type == GDK_BUTTON_RELEASE || type == GDK_TOUCH_END)) {
		guint button = type == GDK_BUTTON_RELEASE ? gdk_button_event_get_button(event) : 0;
		g_signal_emit(click, click_signals[SIG_UNPAIRED_RELEASE], 0, x, y, button,
			      sequence);
	}
	return GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_click_parent_class)->handle_event(
		controller, event, x, y);
}

static void click_finalize(GObject *object)
{
	GtkGestureClickPrivate *priv = click_priv(GTK_GESTURE_CLICK(object));
	dtk_gesture_timer_stop(&priv->stop_timer);
	G_OBJECT_CLASS(gtk_gesture_click_parent_class)->finalize(object);
}

static void gtk_gesture_click_class_init(GtkGestureClickClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	GtkGestureClass *gesture_class = GTK_GESTURE_CLASS(klass);
	object_class->finalize = click_finalize;
	controller_class->handle_event = click_handle_event;
	controller_class->reset = click_reset;
	gesture_class->begin = click_begin;
	gesture_class->update = click_update;
	gesture_class->end = click_end;
	gesture_class->cancel = click_cancel;

	click_signals[SIG_PRESSED] =
		g_signal_new("pressed", GTK_TYPE_GESTURE_CLICK, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_DOUBLE,
			     G_TYPE_DOUBLE);
	click_signals[SIG_RELEASED] =
		g_signal_new("released", GTK_TYPE_GESTURE_CLICK, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_DOUBLE,
			     G_TYPE_DOUBLE);
	click_signals[SIG_STOPPED] =
		g_signal_new("stopped", GTK_TYPE_GESTURE_CLICK, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	click_signals[SIG_UNPAIRED_RELEASE] =
		g_signal_new("unpaired-release", GTK_TYPE_GESTURE_CLICK, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 4, G_TYPE_DOUBLE,
			     G_TYPE_DOUBLE, G_TYPE_UINT, GDK_TYPE_EVENT_SEQUENCE);
}

static void gtk_gesture_click_init(GtkGestureClick *click)
{
	GtkGestureClickPrivate *priv = click_priv(click);
	priv->n_presses = 0;
	priv->n_release = 0;
	priv->current_button = 0;
	priv->current_device = NULL;
	priv->initial_press_x = priv->initial_press_y = 0.0;
	priv->last_press_time = 0;
}

GtkGesture *gtk_gesture_click_new(void)
{
	return g_object_new(GTK_TYPE_GESTURE_CLICK, NULL);
}
