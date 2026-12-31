/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGestureDrag. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkgesturedrag.h>

#include <math.h>
#include <stdlib.h>

typedef struct {
	double start_x;
	double start_y;
	double last_x;
	double last_y;
	gboolean started;
} GtkGestureDragPrivate;

enum { SIG_DRAG_BEGIN, SIG_DRAG_UPDATE, SIG_DRAG_END, N_SIGNALS };
static guint drag_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkGestureDrag, gtk_gesture_drag, GTK_TYPE_GESTURE_SINGLE)

static GtkGestureDragPrivate *drag_priv(GtkGestureDrag *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GESTURE_DRAG);
}

static double drag_threshold(void)
{
	const char *env = getenv("DTK_DRAG_THRESHOLD");
	if (env && *env) {
		int v = atoi(env);
		if (v > 0)
			return (double)v;
	}
	return 8.0;
}

static void drag_begin(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureDrag *drag = GTK_GESTURE_DRAG(gesture);
	GtkGestureDragPrivate *priv = drag_priv(drag);
	gtk_gesture_get_point(gesture, sequence, &priv->start_x, &priv->start_y);
	priv->last_x = priv->start_x;
	priv->last_y = priv->start_y;
	priv->started = FALSE;
}

static void drag_update(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureDrag *drag = GTK_GESTURE_DRAG(gesture);
	GtkGestureDragPrivate *priv = drag_priv(drag);
	double x = 0.0, y = 0.0;
	if (!gtk_gesture_get_point(gesture, sequence, &x, &y))
		return;
	priv->last_x = x;
	priv->last_y = y;
	if (!priv->started) {
		double threshold = drag_threshold();
		if (fabs(x - priv->start_x) <= threshold &&
		    fabs(y - priv->start_y) <= threshold)
			return;
		priv->started = TRUE;
		gtk_gesture_set_state(gesture, GTK_EVENT_SEQUENCE_CLAIMED);
		g_signal_emit(gesture, drag_signals[SIG_DRAG_BEGIN], 0, priv->start_x,
			      priv->start_y);
	}
	if (gtk_gesture_get_sequence_state(gesture, sequence) == GTK_EVENT_SEQUENCE_DENIED)
		return;
	g_signal_emit(gesture, drag_signals[SIG_DRAG_UPDATE], 0, priv->last_x - priv->start_x,
		      priv->last_y - priv->start_y);
}

static void drag_end(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureDrag *drag = GTK_GESTURE_DRAG(gesture);
	GtkGestureDragPrivate *priv = drag_priv(drag);
	if (!priv->started)
		return;
	if (gtk_gesture_get_sequence_state(gesture, sequence) != GTK_EVENT_SEQUENCE_DENIED) {
		double x = priv->last_x, y = priv->last_y;
		gtk_gesture_get_point(gesture, sequence, &x, &y);
		priv->last_x = x;
		priv->last_y = y;
		g_signal_emit(gesture, drag_signals[SIG_DRAG_END], 0,
			      priv->last_x - priv->start_x, priv->last_y - priv->start_y);
	}
	priv->started = FALSE;
}

static void drag_cancel(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGestureDrag *drag = GTK_GESTURE_DRAG(gesture);
	drag_priv(drag)->started = FALSE;
	GtkGestureClass *parent = GTK_GESTURE_CLASS(gtk_gesture_drag_parent_class);
	if (parent->cancel)
		parent->cancel(gesture, sequence);
}

static void drag_reset(GtkEventController *controller)
{
	drag_priv(GTK_GESTURE_DRAG(controller))->started = FALSE;
	GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_drag_parent_class)->reset(controller);
}

static void gtk_gesture_drag_class_init(GtkGestureDragClass *klass)
{
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	GtkGestureClass *gesture_class = GTK_GESTURE_CLASS(klass);
	controller_class->reset = drag_reset;
	gesture_class->begin = drag_begin;
	gesture_class->update = drag_update;
	gesture_class->end = drag_end;
	gesture_class->cancel = drag_cancel;

	drag_signals[SIG_DRAG_BEGIN] =
		g_signal_new("drag-begin", GTK_TYPE_GESTURE_DRAG, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	drag_signals[SIG_DRAG_UPDATE] =
		g_signal_new("drag-update", GTK_TYPE_GESTURE_DRAG, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	drag_signals[SIG_DRAG_END] =
		g_signal_new("drag-end", GTK_TYPE_GESTURE_DRAG, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
}

static void gtk_gesture_drag_init(GtkGestureDrag *gesture)
{
	GtkGestureDragPrivate *priv = drag_priv(gesture);
	priv->start_x = priv->start_y = 0.0;
	priv->last_x = priv->last_y = 0.0;
	priv->started = FALSE;
}

GtkGesture *gtk_gesture_drag_new(void)
{
	return g_object_new(GTK_TYPE_GESTURE_DRAG, NULL);
}

gboolean gtk_gesture_drag_get_start_point(GtkGestureDrag *gesture, double *x, double *y)
{
	g_return_val_if_fail(GTK_IS_GESTURE_DRAG(gesture), FALSE);
	GdkEventSequence *sequence =
		gtk_gesture_single_get_current_sequence(GTK_GESTURE_SINGLE(gesture));
	if (!gtk_gesture_handles_sequence(GTK_GESTURE(gesture), sequence))
		return FALSE;
	GtkGestureDragPrivate *priv = drag_priv(gesture);
	if (x)
		*x = priv->start_x;
	if (y)
		*y = priv->start_y;
	return TRUE;
}

gboolean gtk_gesture_drag_get_offset(GtkGestureDrag *gesture, double *x, double *y)
{
	g_return_val_if_fail(GTK_IS_GESTURE_DRAG(gesture), FALSE);
	GdkEventSequence *sequence =
		gtk_gesture_single_get_current_sequence(GTK_GESTURE_SINGLE(gesture));
	if (!gtk_gesture_handles_sequence(GTK_GESTURE(gesture), sequence))
		return FALSE;
	GtkGestureDragPrivate *priv = drag_priv(gesture);
	if (x)
		*x = priv->last_x - priv->start_x;
	if (y)
		*y = priv->last_y - priv->start_y;
	return TRUE;
}
