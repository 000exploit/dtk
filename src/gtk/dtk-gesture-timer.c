/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Deterministic gesture timers driven by the widget frame clock with a GLib
 * timeout fallback for unmapped widgets. Only active timers hold a tick. */
#include "dtk-gesture-timer.h"

static gboolean gesture_timer_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
	(void)widget;
	DtkGestureTimer *timer = data;
	if (!timer || !timer->active)
		return G_SOURCE_REMOVE;
	gint64 now = gdk_frame_clock_get_frame_time(clock);
	if (now < timer->deadline_us)
		return G_SOURCE_CONTINUE;
	DtkGestureTimerFunc func = timer->func;
	gpointer user_data = timer->data;
	timer->active = FALSE;
	timer->tick_id = 0;
	timer->widget = NULL;
	if (func)
		func(user_data);
	return G_SOURCE_REMOVE;
}

static gboolean gesture_timer_timeout(gpointer data)
{
	DtkGestureTimer *timer = data;
	if (!timer || !timer->active)
		return G_SOURCE_REMOVE;
	timer->active = FALSE;
	timer->timeout_id = 0;
	timer->widget = NULL;
	DtkGestureTimerFunc func = timer->func;
	gpointer user_data = timer->data;
	if (func)
		func(user_data);
	return G_SOURCE_REMOVE;
}

void dtk_gesture_timer_start(DtkGestureTimer *timer, GtkWidget *widget, guint delay_ms,
			     DtkGestureTimerFunc func, gpointer data)
{
	g_return_if_fail(timer != NULL);
	dtk_gesture_timer_stop(timer);
	timer->widget = widget;
	timer->func = func;
	timer->data = data;
	timer->active = TRUE;
	if (widget && gtk_widget_get_mapped(widget)) {
		GdkFrameClock *clock = gtk_widget_get_frame_clock(widget);
		if (clock) {
			gint64 now = gdk_frame_clock_get_frame_time(clock);
			timer->deadline_us = now + (gint64)delay_ms * 1000;
			timer->tick_id = gtk_widget_add_tick_callback(widget,
								      gesture_timer_tick,
								      timer, NULL);
			gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
			return;
		}
	}
	timer->timeout_id = g_timeout_add(delay_ms ? delay_ms : 1, gesture_timer_timeout,
					  timer);
}

void dtk_gesture_timer_stop(DtkGestureTimer *timer)
{
	if (!timer)
		return;
	timer->active = FALSE;
	if (timer->tick_id) {
		GtkWidget *widget = timer->widget;
		guint id = timer->tick_id;
		timer->tick_id = 0;
		if (widget && GTK_IS_WIDGET(widget))
			gtk_widget_remove_tick_callback(widget, id);
	}
	if (timer->timeout_id) {
		guint id = timer->timeout_id;
		timer->timeout_id = 0;
		g_source_remove(id);
	}
	timer->widget = NULL;
	timer->func = NULL;
	timer->data = NULL;
}

gboolean dtk_gesture_timer_is_active(const DtkGestureTimer *timer)
{
	return timer && timer->active;
}
