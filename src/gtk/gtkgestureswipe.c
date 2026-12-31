/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureSwipe. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkgestureswipe.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SWIPE_HISTORY_MAX 64
#define SWIPE_VELOCITY_WINDOW_MS 150

typedef struct {
	double x;
	double y;
	guint32 time_ms;
} SwipePoint;

typedef struct {
	SwipePoint history[SWIPE_HISTORY_MAX];
	guint n_history;
	double start_x;
	double start_y;
} GtkGestureSwipePrivate;

enum { SIG_SWIPE, N_SIGNALS };
static guint swipe_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkGestureSwipe, gtk_gesture_swipe, GTK_TYPE_GESTURE_SINGLE)

static GtkGestureSwipePrivate *swipe_priv(GtkGestureSwipe *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GESTURE_SWIPE);
}

static double swipe_min_distance(void)
{
	const char *env = getenv("DTK_SWIPE_MIN_DISTANCE");
	if (env && *env) {
		double v = atof(env);
		if (v >= 0.0)
			return v;
	}
	return 24.0;
}

static void swipe_clear_history(GtkGestureSwipePrivate *priv)
{
	priv->n_history = 0;
}

static void swipe_append_event(GtkGestureSwipe *swipe, GdkEventSequence *sequence)
{
	GtkGestureSwipePrivate *priv = swipe_priv(swipe);
	GtkGesture *gesture = GTK_GESTURE(swipe);
	double x = 0.0, y = 0.0;
	if (!gtk_gesture_get_point(gesture, sequence, &x, &y))
		return;
	GdkEvent *event = gtk_gesture_get_last_event(gesture, sequence);
	guint32 time_ms = event ? gdk_event_get_time(event) : 0;
	/* Keep only recent points inside the velocity window. */
	while (priv->n_history > 0 &&
	       time_ms > priv->history[0].time_ms &&
	       time_ms - priv->history[0].time_ms > SWIPE_VELOCITY_WINDOW_MS) {
		memmove(&priv->history[0], &priv->history[1],
			sizeof(SwipePoint) * (priv->n_history - 1));
		priv->n_history--;
	}
	if (priv->n_history == SWIPE_HISTORY_MAX) {
		memmove(&priv->history[0], &priv->history[1],
			sizeof(SwipePoint) * (SWIPE_HISTORY_MAX - 1));
		priv->n_history--;
	}
	priv->history[priv->n_history].x = x;
	priv->history[priv->n_history].y = y;
	priv->history[priv->n_history].time_ms = time_ms;
	priv->n_history++;
}

static void swipe_calculate_velocity(GtkGestureSwipe *swipe, double *velocity_x, double *velocity_y)
{
	GtkGestureSwipePrivate *priv = swipe_priv(swipe);
	*velocity_x = 0.0;
	*velocity_y = 0.0;
	if (priv->n_history < 2)
		return;
	SwipePoint *first = &priv->history[0];
	SwipePoint *last = &priv->history[priv->n_history - 1];
	double dt = (double)((gint64)last->time_ms - (gint64)first->time_ms);
	if (dt <= 0.0)
		return;
	*velocity_x = (last->x - first->x) * 1000.0 / dt;
	*velocity_y = (last->y - first->y) * 1000.0 / dt;
}

static void swipe_begin(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureSwipe *swipe = GTK_GESTURE_SWIPE(gesture);
	GtkGestureSwipePrivate *priv = swipe_priv(swipe);
	swipe_clear_history(priv);
	gtk_gesture_get_point(gesture, sequence, &priv->start_x, &priv->start_y);
	swipe_append_event(swipe, sequence);
}

static void swipe_update(GtkGesture *gesture, GdkEventSequence *sequence)
{
	swipe_append_event(GTK_GESTURE_SWIPE(gesture), sequence);
}

static void swipe_end(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureSwipe *swipe = GTK_GESTURE_SWIPE(gesture);
	GtkGestureSwipePrivate *priv = swipe_priv(swipe);
	GdkEventSequence *seq = gtk_gesture_single_get_current_sequence(
		GTK_GESTURE_SINGLE(gesture));
	if (gtk_gesture_get_sequence_state(gesture, seq) == GTK_EVENT_SEQUENCE_DENIED)
		return;
	swipe_append_event(swipe, sequence);
	double x = priv->start_x, y = priv->start_y;
	gtk_gesture_get_point(gesture, sequence, &x, &y);
	double distance = hypot(x - priv->start_x, y - priv->start_y);
	if (distance >= swipe_min_distance()) {
		double vx = 0.0, vy = 0.0;
		swipe_calculate_velocity(swipe, &vx, &vy);
		g_signal_emit(swipe, swipe_signals[SIG_SWIPE], 0, vx, vy);
	}
	swipe_clear_history(priv);
}

static void swipe_reset(GtkEventController *controller)
{
	swipe_clear_history(swipe_priv(GTK_GESTURE_SWIPE(controller)));
	GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_swipe_parent_class)->reset(controller);
}

static void gtk_gesture_swipe_class_init(GtkGestureSwipeClass *klass)
{
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	GtkGestureClass *gesture_class = GTK_GESTURE_CLASS(klass);
	controller_class->reset = swipe_reset;
	gesture_class->begin = swipe_begin;
	gesture_class->update = swipe_update;
	gesture_class->end = swipe_end;

	swipe_signals[SIG_SWIPE] =
		g_signal_new("swipe", GTK_TYPE_GESTURE_SWIPE, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
}

static void gtk_gesture_swipe_init(GtkGestureSwipe *swipe)
{
	swipe_clear_history(swipe_priv(swipe));
}

GtkGesture *gtk_gesture_swipe_new(void)
{
	return g_object_new(GTK_TYPE_GESTURE_SWIPE, NULL);
}

gboolean gtk_gesture_swipe_get_velocity(GtkGestureSwipe *gesture, double *velocity_x,
					double *velocity_y)
{
	g_return_val_if_fail(GTK_IS_GESTURE_SWIPE(gesture), FALSE);
	if (!gtk_gesture_is_recognized(GTK_GESTURE(gesture)))
		return FALSE;
	double vx = 0.0, vy = 0.0;
	swipe_calculate_velocity(gesture, &vx, &vy);
	if (velocity_x)
		*velocity_x = vx;
	if (velocity_y)
		*velocity_y = vy;
	return TRUE;
}
