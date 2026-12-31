/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK gesture virtual-clock timer helper (frame clock with GLib fallback). */
#ifndef DTK_GESTURE_TIMER_H
#define DTK_GESTURE_TIMER_H

#include <gtk/gtk.h>

typedef void (*DtkGestureTimerFunc)(gpointer data);

typedef struct {
	GtkWidget *widget; /* borrowed, valid while active (reset on unmap/destroy) */
	guint tick_id;
	guint timeout_id;
	gint64 deadline_us;
	DtkGestureTimerFunc func;
	gpointer data;
	gboolean active;
} DtkGestureTimer;

void dtk_gesture_timer_start(DtkGestureTimer *timer, GtkWidget *widget, guint delay_ms,
			     DtkGestureTimerFunc func, gpointer data);
void dtk_gesture_timer_stop(DtkGestureTimer *timer);
gboolean dtk_gesture_timer_is_active(const DtkGestureTimer *timer);

#endif /* DTK_GESTURE_TIMER_H */
