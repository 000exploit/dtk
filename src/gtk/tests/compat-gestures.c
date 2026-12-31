/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Shared event-controller/gesture source-compat probe (DTK + upstream GTK 4.24). */
#include <gtk/gtk.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int pressed_calls, key_calls;
static void on_pressed(GtkGestureClick *g, int n, double x, double y, gpointer d)
{ (void)g; (void)n; (void)x; (void)y; (void)d; pressed_calls++; }
static gboolean on_key(GtkEventControllerKey *k, guint keyval, guint keycode, GdkModifierType state, gpointer d)
{ (void)k; (void)keyval; (void)keycode; (void)state; (void)d; key_calls++; return FALSE; }

int main(void)
{
	if (!gtk_init_check())
		return 77;
	GtkWidget *win = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(win), box);

	GtkGesture *click = gtk_gesture_click_new();
	CHECK(GTK_IS_GESTURE(click) && GTK_IS_GESTURE_CLICK(click) && GTK_IS_GESTURE_SINGLE(click));
	CHECK(gtk_gesture_single_get_button(GTK_GESTURE_SINGLE(click)) == 1);
	CHECK(!gtk_gesture_single_get_touch_only(GTK_GESTURE_SINGLE(click)));
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 3);
	CHECK(gtk_gesture_single_get_button(GTK_GESTURE_SINGLE(click)) == 3);
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 1);
	gtk_gesture_single_set_touch_only(GTK_GESTURE_SINGLE(click), TRUE);
	CHECK(gtk_gesture_single_get_touch_only(GTK_GESTURE_SINGLE(click)));
	gtk_gesture_single_set_touch_only(GTK_GESTURE_SINGLE(click), FALSE);
	gtk_gesture_single_set_exclusive(GTK_GESTURE_SINGLE(click), FALSE);
	CHECK(!gtk_gesture_single_get_exclusive(GTK_GESTURE_SINGLE(click)));
	gtk_gesture_single_set_exclusive(GTK_GESTURE_SINGLE(click), TRUE);
	CHECK(gtk_gesture_single_get_exclusive(GTK_GESTURE_SINGLE(click)));
	g_signal_connect(click, "pressed", G_CALLBACK(on_pressed), NULL);
	CHECK(gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(click)) == NULL);
	CHECK(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(click)) == NULL);
	gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(click));
	CHECK(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(click)) == box);
	CHECK(gtk_event_controller_get_propagation_phase(GTK_EVENT_CONTROLLER(click)) == GTK_PHASE_BUBBLE);
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(click), GTK_PHASE_CAPTURE);
	CHECK(gtk_event_controller_get_propagation_phase(GTK_EVENT_CONTROLLER(click)) == GTK_PHASE_CAPTURE);
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(click), GTK_PHASE_BUBBLE);
	CHECK(gtk_event_controller_get_propagation_limit(GTK_EVENT_CONTROLLER(click)) == GTK_LIMIT_SAME_NATIVE);
	gtk_event_controller_set_propagation_limit(GTK_EVENT_CONTROLLER(click), GTK_LIMIT_NONE);
	CHECK(gtk_event_controller_get_propagation_limit(GTK_EVENT_CONTROLLER(click)) == GTK_LIMIT_NONE);
	gtk_event_controller_set_name(GTK_EVENT_CONTROLLER(click), "probe");
	CHECK(g_strcmp0(gtk_event_controller_get_name(GTK_EVENT_CONTROLLER(click)), "probe") == 0);

	GtkGesture *drag = gtk_gesture_drag_new();
	CHECK(GTK_IS_GESTURE_DRAG(drag));
	CHECK(!gtk_gesture_drag_get_start_point(GTK_GESTURE_DRAG(drag), NULL, NULL));
	gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(drag));
	CHECK(!gtk_gesture_is_grouped_with(click, drag));
	gtk_gesture_group(click, drag);
	CHECK(gtk_gesture_is_grouped_with(click, drag));
	GList *group = gtk_gesture_get_group(click);
	CHECK(group != NULL && g_list_length(group) == 2);
	g_list_free(group);
	gtk_gesture_ungroup(drag);
	CHECK(!gtk_gesture_is_grouped_with(click, drag));
	CHECK(!gtk_gesture_is_recognized(click));
	CHECK(!gtk_gesture_is_active(click));
	CHECK(gtk_gesture_get_sequence_state(click, NULL) == GTK_EVENT_SEQUENCE_NONE);
	CHECK(gtk_gesture_get_last_updated_sequence(click) == NULL);
	CHECK(gtk_gesture_get_sequences(click) == NULL);

	GtkGesture *lp = gtk_gesture_long_press_new();
	CHECK(GTK_IS_GESTURE_LONG_PRESS(lp));
	gtk_gesture_long_press_set_delay_factor(GTK_GESTURE_LONG_PRESS(lp), 1.5);
	CHECK(gtk_gesture_long_press_get_delay_factor(GTK_GESTURE_LONG_PRESS(lp)) == 1.5);
	gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(lp));
	GtkGesture *swipe = gtk_gesture_swipe_new();
	CHECK(GTK_IS_GESTURE_SWIPE(swipe));
	CHECK(!gtk_gesture_swipe_get_velocity(GTK_GESTURE_SWIPE(swipe), NULL, NULL));
	gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(swipe));

	GtkEventController *key = gtk_event_controller_key_new();
	CHECK(GTK_IS_EVENT_CONTROLLER_KEY(key));
	g_signal_connect(key, "key-pressed", G_CALLBACK(on_key), NULL);
	CHECK(gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(key)) == NULL);
	gtk_event_controller_key_set_im_context(GTK_EVENT_CONTROLLER_KEY(key), NULL);
	gtk_widget_add_controller(box, key);
	GtkEventController *motion = gtk_event_controller_motion_new();
	CHECK(GTK_IS_EVENT_CONTROLLER_MOTION(motion));
	CHECK(!gtk_event_controller_motion_contains_pointer(GTK_EVENT_CONTROLLER_MOTION(motion)));
	CHECK(!gtk_event_controller_motion_is_pointer(GTK_EVENT_CONTROLLER_MOTION(motion)));
	gtk_widget_add_controller(box, motion);
	GtkEventController *scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
	CHECK(GTK_IS_EVENT_CONTROLLER_SCROLL(scroll));
	CHECK(gtk_event_controller_scroll_get_flags(GTK_EVENT_CONTROLLER_SCROLL(scroll)) == GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
	gtk_event_controller_scroll_set_flags(GTK_EVENT_CONTROLLER_SCROLL(scroll), GTK_EVENT_CONTROLLER_SCROLL_VERTICAL | GTK_EVENT_CONTROLLER_SCROLL_DISCRETE);
	CHECK(gtk_event_controller_scroll_get_flags(GTK_EVENT_CONTROLLER_SCROLL(scroll)) == (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL | GTK_EVENT_CONTROLLER_SCROLL_DISCRETE));
	gtk_widget_add_controller(box, scroll);
	GtkEventController *focus = gtk_event_controller_focus_new();
	CHECK(GTK_IS_EVENT_CONTROLLER_FOCUS(focus));
	CHECK(!gtk_event_controller_focus_contains_focus(GTK_EVENT_CONTROLLER_FOCUS(focus)));
	CHECK(!gtk_event_controller_focus_is_focus(GTK_EVENT_CONTROLLER_FOCUS(focus)));
	gtk_widget_add_controller(box, focus);

	/* reset and removal lifecycle */
	g_object_ref(click);
	gtk_widget_remove_controller(box, GTK_EVENT_CONTROLLER(click));
	CHECK(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(click)) == NULL);
	g_object_unref(click);
	g_object_ref(drag);
	gtk_event_controller_reset(GTK_EVENT_CONTROLLER(drag));
	gtk_widget_remove_controller(box, GTK_EVENT_CONTROLLER(drag));
	g_object_unref(drag);

	gtk_window_destroy(GTK_WINDOW(win));
	(void)pressed_calls; (void)key_calls;
	if (failures) {
		fprintf(stderr, "compat-gestures: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-gestures: all checks passed\n");
	return 0;
}
