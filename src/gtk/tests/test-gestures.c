/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Focused event controller / gesture tests (headless, deterministic). */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "dtk-listbase-private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void destroy_window(GtkWidget *w)
{
	if (!w) return;
	gtk_window_destroy(GTK_WINDOW(w));
	gdk_display_sync(gdk_display_get_default());
}
static GtkWidget *present(GtkWidget *child, int w, int h, GdkSurface **out)
{
	GtkWidget *win = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(win), w, h);
	if (child) gtk_window_set_child(GTK_WINDOW(win), child);
	gtk_window_present(GTK_WINDOW(win));
	gdk_display_sync(gdk_display_get_default());
	GdkSurface *s = gtk_native_get_surface(GTK_NATIVE(win));
	if (out) *out = s;
	/* deterministic frame clock base for gesture timers */
	dtk_frame_clock_set_time(gdk_surface_get_frame_clock(s), 1000000);
	return win;
}
static void advance(GdkSurface *s, gint64 ms)
{
	dtk_frame_clock_advance_by(gdk_surface_get_frame_clock(s), ms * 1000);
}
static void click(GdkSurface *s, double x, double y)
{
	gdk_headless_inject_pointer_motion(s, x, y);
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	gdk_headless_inject_pointer_button(s, 1, FALSE);
}
typedef struct { int pressed, released, stopped, n; double x, y; int sx, sy; int db, du, de; double ox, oy; int lp, lc; double vx, vy; } Rec;
static void on_click_pressed(GtkGestureClick *g, int n, double x, double y, gpointer d) { Rec *r=d; r->pressed++; r->n=n; r->x=x; r->y=y; (void)g; }
static void on_click_released(GtkGestureClick *g, int n, double x, double y, gpointer d) { Rec *r=d; r->released++; r->n=n; r->x=x; r->y=y; (void)g; }
static void on_stopped(GtkGestureClick *g, gpointer d) { Rec *r=d; r->stopped++; (void)g; }
static void on_lp_pressed(GtkGestureLongPress *g, double x, double y, gpointer d) { Rec *r=d; r->lp++; r->x=x; r->y=y; (void)g; }
static void on_lp_cancelled(GtkGestureLongPress *g, gpointer d) { Rec *r=d; r->lc++; (void)g; }
static void on_drag_begin(GtkGestureDrag *g, double x, double y, gpointer d) { Rec *r=d; r->db++; r->ox=x; r->oy=y; (void)g; }
static void on_drag_update(GtkGestureDrag *g, double x, double y, gpointer d) { Rec *r=d; r->du++; r->ox=x; r->oy=y; (void)g; }
static void on_drag_end(GtkGestureDrag *g, double x, double y, gpointer d) { Rec *r=d; r->de++; r->ox=x; r->oy=y; (void)g; }
static void on_swipe(GtkGestureSwipe *g, double vx, double vy, gpointer d) { Rec *r=d; r->vx=vx; r->vy=vy; (void)g; }
static int btn_clicks;
static void on_btn(GtkButton *b, gpointer d) { (void)b; (void)d; btn_clicks++; }

static void test_click_button_and_timing(void)
{
	GtkWidget *win, *btn;
	GdkSurface *s;
	btn_clicks = 0;
	btn = gtk_button_new_with_label("ok");
	gtk_widget_set_size_request(btn, 100, 40);
	win = present(btn, 120, 60, &s);
	Rec rec = {0};
	GtkGesture *g = gtk_gesture_click_new();
	g_signal_connect(g, "pressed", G_CALLBACK(on_click_pressed), &rec);
	g_signal_connect(g, "released", G_CALLBACK(on_click_released), &rec);
	g_signal_connect(g, "stopped", G_CALLBACK(on_stopped), &rec);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(g));
	CHECK(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g)) == btn);

	g_signal_connect(btn, "clicked", G_CALLBACK(on_btn), NULL);
	/* plain click still activates button and reports n_press 1 */
	gdk_headless_advance_time(s, 1000);
	click(s, 20, 20);
	CHECK(rec.pressed == 1 && rec.released == 1 && rec.n == 1);
	CHECK(btn_clicks == 1);
	CHECK(fabs(rec.x - 20.0) < 0.01 && fabs(rec.y - 20.0) < 0.01);
	/* second/third click within timeout increments n_press */
	gdk_headless_advance_time(s, 50);
	click(s, 21, 21);
	gdk_headless_advance_time(s, 50);
	click(s, 21, 21);
	CHECK(rec.pressed == 3 && rec.released == 3 && rec.n == 3);
	CHECK(btn_clicks == 3);
	/* timeout emits stopped then restarts at 1 */
	advance(s, 500);
	CHECK(rec.stopped == 1);
	gdk_headless_advance_time(s, 600);
	click(s, 20, 20);
	CHECK(rec.pressed == 4 && rec.n == 1);
	/* right button does not match default button 1 */
	gdk_headless_inject_pointer_button(s, 3, TRUE);
	gdk_headless_inject_pointer_button(s, 3, FALSE);
	CHECK(rec.pressed == 4);

	/* touch synthesizes click as button 1 */
	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 20, 20);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 20, 20);
	CHECK(rec.pressed == 5 && rec.n == 1 && rec.released == 5);
	destroy_window(win);
}

static void test_longpress(void)
{
	GtkWidget *win, *btn; GdkSurface *s;
	btn_clicks = 0;
	btn = gtk_button_new_with_label("row");
	gtk_widget_set_size_request(btn, 120, 40);
	win = present(btn, 140, 60, &s);
	g_signal_connect(btn, "clicked", G_CALLBACK(on_btn), NULL);
	Rec rec = {0};
	GtkGesture *g = gtk_gesture_long_press_new();
	gtk_gesture_long_press_set_delay(GTK_GESTURE_LONG_PRESS(g), 300);
	g_signal_connect(g, "pressed", G_CALLBACK(on_lp_pressed), &rec);
	g_signal_connect(g, "cancelled", G_CALLBACK(on_lp_cancelled), &rec);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(g));

	gdk_headless_inject_pointer_motion(s, 30, 20);
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	advance(s, 200);
	CHECK(rec.lp == 0);
	advance(s, 150);
	CHECK(rec.lp == 1);
	// release after trigger must not activate button
	gdk_headless_inject_pointer_button(s, 1, FALSE);
	CHECK(btn_clicks == 0);
	CHECK(rec.lc == 0);
	/* move cancels */
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	advance(s, 100);
	/* motion while pressed: pointer grab delivers to button chain */
	gdk_headless_inject_pointer_motion(s, 80, 20);
	CHECK(rec.lc == 1);
	gdk_headless_inject_pointer_button(s, 1, FALSE);
	CHECK(rec.lp == 1);
	destroy_window(win);
}

static void test_drag(void)
{
	GtkWidget *win, *btn; GdkSurface *s;
	btn_clicks = 0;
	btn = gtk_button_new_with_label("drag");
	gtk_widget_set_size_request(btn, 120, 40);
	win = present(btn, 140, 60, &s);
	g_signal_connect(btn, "clicked", G_CALLBACK(on_btn), NULL);
	Rec rec = {0};
	GtkGesture *g = gtk_gesture_drag_new();
	g_signal_connect(g, "drag-begin", G_CALLBACK(on_drag_begin), &rec);
	g_signal_connect(g, "drag-update", G_CALLBACK(on_drag_update), &rec);
	g_signal_connect(g, "drag-end", G_CALLBACK(on_drag_end), &rec);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(g));
	gdk_headless_inject_pointer_motion(s, 20, 20);
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	gdk_headless_inject_pointer_motion(s, 24, 20);
	CHECK(rec.db == 0);
	gdk_headless_inject_pointer_motion(s, 40, 25);
	CHECK(rec.db == 1 && rec.du >= 1);
	CHECK(fabs(rec.ox - 20.0) < 0.01 && fabs(rec.oy - 5.0) < 0.01);
	gdk_headless_inject_pointer_motion(s, 50, 30);
	CHECK(rec.du >= 2);
	gdk_headless_inject_pointer_button(s, 1, FALSE);
	CHECK(rec.de == 1);
	CHECK(fabs(rec.ox - 30.0) < 0.01 && fabs(rec.oy - 10.0) < 0.01);
	CHECK(btn_clicks == 0);
	destroy_window(win);
}

static void test_swipe(void)
{
	GtkWidget *win; GdkSurface *s;
	win = present(NULL, 200, 100, &s);
	Rec rec = {0};
	GtkGesture *g = gtk_gesture_swipe_new();
	g_signal_connect(g, "swipe", G_CALLBACK(on_swipe), &rec);
	gtk_widget_add_controller(win, GTK_EVENT_CONTROLLER(g));
	gdk_headless_advance_time(s, 1000);
	gdk_headless_inject_pointer_motion(s, 20, 30);
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	gdk_headless_advance_time(s, 100);
	gdk_headless_inject_pointer_motion(s, 70, 30);
	gdk_headless_advance_time(s, 100);
	gdk_headless_inject_pointer_motion(s, 120, 30);
	gdk_headless_inject_pointer_button(s, 1, FALSE);
	CHECK(rec.vx > 0.0 && fabs(rec.vy) < 0.01);
	/* short tap does not emit swipe */
	rec.vx = rec.vy = 0;
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	gdk_headless_inject_pointer_button(s, 1, FALSE);
	CHECK(rec.vx == 0.0 && rec.vy == 0.0);
	destroy_window(win);
}

static int claimed_cb_count;
static void on_capture_click_pressed(GtkGestureClick *g, int n, double x, double y, gpointer d)
{
	(void)n; (void)x; (void)y; (void)d;
	claimed_cb_count++;
	gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);
}
static void on_bubble_seen(GtkGestureClick *g, int n, double x, double y, gpointer d)
{
	(void)g; (void)n; (void)x; (void)y;
	(*(int *)d)++;
}

static void test_propagation_consume(void)
{
	btn_clicks = 0;
	claimed_cb_count = 0;
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *btn = gtk_button_new_with_label("x");
	gtk_widget_set_size_request(btn, 100, 40);
	gtk_box_append(GTK_BOX(inner), btn);
	gtk_box_append(GTK_BOX(box), inner);
	GdkSurface *s;
	GtkWidget *win = present(box, 140, 80, &s);
	g_signal_connect(btn, "clicked", G_CALLBACK(on_btn), NULL);
	/* capture-phase gesture on window claims and suppresses button activation */
	GtkGesture *cap = gtk_gesture_click_new();
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(cap), GTK_PHASE_CAPTURE);
	g_signal_connect(cap, "pressed", G_CALLBACK(on_capture_click_pressed), NULL);
	gtk_widget_add_controller(win, GTK_EVENT_CONTROLLER(cap));
	int bubble_seen = 0;
	GtkGesture *bub = gtk_gesture_click_new();
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(bub), GTK_PHASE_BUBBLE);
	g_signal_connect(bub, "pressed", G_CALLBACK(on_bubble_seen), &bubble_seen);
	gtk_widget_add_controller(inner, GTK_EVENT_CONTROLLER(bub));
	click(s, 20, 20);
	CHECK(claimed_cb_count == 1);
	CHECK(btn_clicks == 0);
	/* removing capture gesture restores activation and bubble sees press */
	g_object_ref(cap);
	gtk_widget_remove_controller(win, GTK_EVENT_CONTROLLER(cap));
	g_object_unref(cap);
	click(s, 20, 20);
	CHECK(btn_clicks == 1);
	CHECK(bubble_seen == 1);
	destroy_window(win);
}

typedef struct { int enter, leave, motion, begin, end, scroll; double x, y, dx, dy; gboolean consume; } CRec;
static void on_motion_enter(GtkEventControllerMotion *m, double x, double y, gpointer d) { CRec *r=d; r->enter++; r->x=x; r->y=y; (void)m; }
static void on_motion_leave(GtkEventControllerMotion *m, gpointer d) { CRec *r=d; r->leave++; (void)m; }
static void on_motion_motion(GtkEventControllerMotion *m, double x, double y, gpointer d) { CRec *r=d; r->motion++; r->x=x; r->y=y; (void)m; }
static void on_scroll_begin(GtkEventControllerScroll *s, gpointer d) { CRec *r=d; r->begin++; (void)s; }
static void on_scroll_end(GtkEventControllerScroll *s, gpointer d) { CRec *r=d; r->end++; (void)s; }
static gboolean on_scroll(GtkEventControllerScroll *s, double dx, double dy, gpointer d) { CRec *r=d; r->scroll++; r->dx=dx; r->dy=dy; (void)s; return r->consume; }

static void test_motion_controller(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *child = gtk_button_new_with_label("move");
	gtk_widget_set_size_request(child, 80, 30);
	gtk_box_append(GTK_BOX(inner), child);
	gtk_box_append(GTK_BOX(box), inner);
	GtkWidget *btn = gtk_button_new_with_label("focus");
	gtk_box_append(GTK_BOX(box), btn);
	GdkSurface *s;
	GtkWidget *win = present(box, 200, 120, &s);
	CRec mr = {0};
	GtkEventController *mc = gtk_event_controller_motion_new();
	g_signal_connect(mc, "enter", G_CALLBACK(on_motion_enter), &mr);
	g_signal_connect(mc, "leave", G_CALLBACK(on_motion_leave), &mr);
	g_signal_connect(mc, "motion", G_CALLBACK(on_motion_motion), &mr);
	gtk_widget_add_controller(inner, mc);
	gdk_headless_inject_pointer_motion(s, 20, 10);
	CHECK(mr.enter >= 1 && mr.motion >= 1);
	CHECK(fabs(mr.x - 20.0) < 0.01 && fabs(mr.y - 10.0) < 0.01);
	CHECK(gtk_event_controller_motion_contains_pointer(GTK_EVENT_CONTROLLER_MOTION(mc)));
	CHECK(!gtk_event_controller_motion_is_pointer(GTK_EVENT_CONTROLLER_MOTION(mc)));
	gdk_headless_inject_pointer_motion(s, 20, 100);
	CHECK(mr.leave == 1);
	CHECK(!gtk_event_controller_motion_contains_pointer(GTK_EVENT_CONTROLLER_MOTION(mc)));
	destroy_window(win);
}

static int key_pressed_count, key_released_count, modifiers_count;
static gboolean on_key_pressed(GtkEventControllerKey *k, guint keyval, guint keycode, GdkModifierType state, gpointer d)
{
	(void)k; (void)keycode; (void)state;
	key_pressed_count++;
	gboolean *consume = d;
	return consume && *consume && keyval == 'x';
}
static void on_key_released(GtkEventControllerKey *k, guint keyval, guint keycode, GdkModifierType state, gpointer d)
{ (void)k; (void)keyval; (void)keycode; (void)state; (void)d; key_released_count++; }
static gboolean on_modifiers(GtkEventControllerKey *k, GdkModifierType state, gpointer d)
{ (void)k; (void)state; (void)d; modifiers_count++; return FALSE; }

static void test_key_controller(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *btn = gtk_button_new_with_label("b");
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), btn);
	GdkSurface *s;
	GtkWidget *win = present(box, 240, 60, &s);
	key_pressed_count = key_released_count = modifiers_count = 0;
	gboolean consume = TRUE;
	GtkEventController *kc = gtk_event_controller_key_new();
	g_signal_connect(kc, "key-pressed", G_CALLBACK(on_key_pressed), &consume);
	g_signal_connect(kc, "key-released", G_CALLBACK(on_key_released), &consume);
	g_signal_connect(kc, "modifiers", G_CALLBACK(on_modifiers), &consume);
	gtk_widget_add_controller(win, kc);
	gtk_widget_grab_focus(entry);
	/* non-consumed key reaches editable */
	gdk_headless_inject_key(s, TRUE, 'a');
	gdk_headless_inject_key(s, FALSE, 'a');
	CHECK(key_pressed_count == 1 && key_released_count == 1);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "a") == 0);
	/* consumed x does not enter entry */
	gdk_headless_inject_key(s, TRUE, 'x');
	gdk_headless_inject_key(s, FALSE, 'x');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "a") == 0);
	/* Tab still traverses focus when controller returns FALSE */
	consume = FALSE;
	gdk_headless_inject_key(s, TRUE, GDK_KEY_Tab);
	gdk_headless_inject_key(s, FALSE, GDK_KEY_Tab);
	CHECK(gtk_window_get_focus(GTK_WINDOW(win)) == btn);
	CHECK(key_pressed_count >= 3);
	destroy_window(win);
}

static int focus_enters, focus_leaves;
static void on_focus_enter(GtkEventControllerFocus *f, gpointer d) { (void)d; (void)f; focus_enters++; }
static void on_focus_leave(GtkEventControllerFocus *f, gpointer d) { (void)d; (void)f; focus_leaves++; }

static void test_focus_and_scroll(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *a = gtk_button_new_with_label("a");
	GtkWidget *b = gtk_button_new_with_label("b");
	gtk_box_append(GTK_BOX(box), a);
	gtk_box_append(GTK_BOX(box), b);
	GdkSurface *s;
	GtkWidget *win = present(box, 200, 120, &s);
	focus_enters = focus_leaves = 0;
	GtkEventController *fc = gtk_event_controller_focus_new();
	g_signal_connect(fc, "enter", G_CALLBACK(on_focus_enter), NULL);
	g_signal_connect(fc, "leave", G_CALLBACK(on_focus_leave), NULL);
	gtk_widget_add_controller(box, fc);
	gtk_widget_grab_focus(a);
	CHECK(gtk_event_controller_focus_contains_focus(GTK_EVENT_CONTROLLER_FOCUS(fc)));
	CHECK(focus_enters == 1 && focus_leaves == 0);
	gtk_widget_grab_focus(b);
	CHECK(gtk_event_controller_focus_contains_focus(GTK_EVENT_CONTROLLER_FOCUS(fc)));
	CHECK(focus_enters == 1 && focus_leaves == 0);
	gtk_window_set_focus(GTK_WINDOW(win), NULL);
	CHECK(!gtk_event_controller_focus_contains_focus(GTK_EVENT_CONTROLLER_FOCUS(fc)));
	CHECK(focus_leaves == 1);
	destroy_window(win);

	/* Scroll controller flags/begin/end and scrolled window fallback */
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(sw), 50);
	GtkWidget *lbl = gtk_label_new("tall\ncontent\nlines\nmore\nlines\nend");
	gtk_widget_set_size_request(lbl, 100, 400);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), lbl);
	win = present(sw, 120, 60, &s);
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	double v0 = gtk_adjustment_get_value(vadj);
	CRec sr = {0};
	sr.consume = TRUE;
	GtkEventController *sc = gtk_event_controller_scroll_new(
		GTK_EVENT_CONTROLLER_SCROLL_VERTICAL | GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL);
	g_signal_connect(sc, "scroll-begin", G_CALLBACK(on_scroll_begin), &sr);
	g_signal_connect(sc, "scroll", G_CALLBACK(on_scroll), &sr);
	g_signal_connect(sc, "scroll-end", G_CALLBACK(on_scroll_end), &sr);
	gtk_widget_add_controller(win, sc);
	gdk_headless_inject_pointer_motion(s, 30, 30);
	gdk_headless_inject_scroll_ex(s, 30, 30, 0.0, 1.5, GDK_SCROLL_DOWN, GDK_SCROLL_UNIT_WHEEL,
				      FALSE);
	CHECK(sr.scroll == 1 && sr.begin == 1 && sr.end == 1);
	CHECK(fabs(sr.dy - 1.5) < 0.01);
	CHECK(gtk_adjustment_get_value(vadj) == v0);
	sr.consume = FALSE;
	sr.scroll = 0;
	gdk_headless_inject_scroll_ex(s, 30, 30, 0.0, 1.0, GDK_SCROLL_DOWN, GDK_SCROLL_UNIT_WHEEL,
				      FALSE);
	CHECK(sr.scroll == 1);
	CHECK(gtk_adjustment_get_value(vadj) != v0);
	/* continuous begin once, end on stop event */
	sr.begin = sr.end = 0;
	gdk_headless_inject_scroll_ex(s, 30, 30, 0.0, -1.0, GDK_SCROLL_UP,
				      GDK_SCROLL_UNIT_CONTINUOUS, FALSE);
	CHECK(sr.begin == 1 && sr.end == 0);
	gdk_headless_inject_scroll_ex(s, 30, 30, 0.0, 0.0, GDK_SCROLL_UP,
				      GDK_SCROLL_UNIT_CONTINUOUS, TRUE);
	CHECK(sr.end == 1);
	destroy_window(win);
}

static void test_destroy_cleanup(void)
{
	GtkWidget *btn = gtk_button_new_with_label("x");
	gtk_widget_set_size_request(btn, 80, 40);
	GdkSurface *s;
	GtkWidget *win = present(btn, 100, 60, &s);
	Rec rec = {0};
	GtkGesture *lp = gtk_gesture_long_press_new();
	g_signal_connect(lp, "pressed", G_CALLBACK(on_lp_pressed), &rec);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(lp));
	g_object_ref(s);
	gdk_headless_inject_pointer_motion(s, 20, 20);
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	destroy_window(win);
	advance(s, 1000);
	CHECK(rec.lp == 0);
	g_object_unref(s);
	/* unparent + remove controller resets cleanly */
	GtkWidget *btn2 = gtk_button_new_with_label("y");
	GtkGesture *g = gtk_gesture_click_new();
	gtk_widget_add_controller(btn2, GTK_EVENT_CONTROLLER(g));
	g_object_ref(g);
	gtk_widget_remove_controller(btn2, GTK_EVENT_CONTROLLER(g));
	CHECK(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g)) == NULL);
	g_object_unref(g);
	if (g_object_is_floating(btn2)) {
		g_object_ref_sink(btn2);
		g_object_unref(btn2);
	}
}

static void test_touch_gestures_and_range_drag(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *btn = gtk_button_new_with_label("drag");
	gtk_widget_set_size_request(btn, 140, 60);
	GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
	gtk_widget_set_size_request(scale, 140, 60);
	gtk_box_append(GTK_BOX(box), btn);
	gtk_box_append(GTK_BOX(box), scale);
	GdkSurface *s;
	GtkWidget *win = present(box, 160, 140, &s);

	btn_clicks = 0;
	g_signal_connect(btn, "clicked", G_CALLBACK(on_btn), NULL);
	Rec rec = { 0 };
	GtkGesture *drag = gtk_gesture_drag_new();
	g_signal_connect(drag, "drag-begin", G_CALLBACK(on_drag_begin), &rec);
	g_signal_connect(drag, "drag-update", G_CALLBACK(on_drag_update), &rec);
	g_signal_connect(drag, "drag-end", G_CALLBACK(on_drag_end), &rec);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(drag));
	GtkGesture *click = gtk_gesture_click_new();
	g_signal_connect(click, "pressed", G_CALLBACK(on_click_pressed), &rec);
	g_signal_connect(click, "released", G_CALLBACK(on_click_released), &rec);
	gtk_widget_add_controller(btn, GTK_EVENT_CONTROLLER(click));

	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 30, 20);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 42, 22);
	CHECK(rec.db == 1 && rec.du >= 1);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 70, 30);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 70, 30);
	CHECK(rec.de == 1 && rec.pressed == 1 && rec.released == 0);
	CHECK(btn_clicks == 0);

	/* A touch tap still activates a button normally. */
	rec.pressed = rec.released = 0;
	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 30, 20);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 30, 20);
	CHECK(btn_clicks == 1 && rec.pressed == 1 && rec.released == 1);

	/* Touch drag on a slider updates its adjustment. */
	double v0 = gtk_range_get_value(GTK_RANGE(scale));
	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 20, 90);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 80, 90);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 130, 90);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 130, 90);
	CHECK(gtk_range_get_value(GTK_RANGE(scale)) > v0 + 20.0);

	/* Touch swipe emits swipe with positive velocity. */
	Rec srec = { 0 };
	GtkGesture *swipe = gtk_gesture_swipe_new();
	g_signal_connect(swipe, "swipe", G_CALLBACK(on_swipe), &srec);
	gtk_widget_add_controller(win, GTK_EVENT_CONTROLLER(swipe));
	gdk_headless_advance_time(s, 1000);
	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 10, 120);
	gdk_headless_advance_time(s, 100);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 60, 120);
	gdk_headless_advance_time(s, 100);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 110, 120);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 110, 120);
	CHECK(srec.vx > 0.0);

	/* Touch long press triggers pressed and claims the sequence. */
	Rec lrec = { 0 };
	GtkGesture *lp = gtk_gesture_long_press_new();
	gtk_gesture_long_press_set_delay(GTK_GESTURE_LONG_PRESS(lp), 250);
	g_signal_connect(lp, "pressed", G_CALLBACK(on_lp_pressed), &lrec);
	gtk_widget_add_controller(win, GTK_EVENT_CONTROLLER(lp));
	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 20, 110);
	advance(s, 300);
	CHECK(lrec.lp == 1);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 20, 110);

	destroy_window(win);
}

static void test_touch_drag_scroll_and_text_selection(void)
{
	/* Virtualized list inside a scrolled window: touch drag scrolls it and
	 * releases into kinetic deceleration while keeping realized rows bounded. */
	GtkStringList *model = gtk_string_list_new(NULL);
	char buf[32];
	for (int i = 0; i < 300; i++) {
		snprintf(buf, sizeof(buf), "row %03d", i);
		gtk_string_list_append(model, buf);
	}
	GtkSingleSelection *sel =
		gtk_single_selection_new(G_LIST_MODEL(g_object_ref(model)));
	GtkWidget *view =
		gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), NULL);
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_widget_set_size_request(sw, 240, 200);
	gtk_widget_set_vexpand(sw, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), view);
	GdkSurface *s;
	GtkWidget *win = present(sw, 260, 220, &s);
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(gtk_adjustment_get_upper(vadj) > gtk_adjustment_get_page_size(vadj) + 500.0);

	gdk_headless_inject_touch(s, GDK_TOUCH_BEGIN, 120, 170);
	g_usleep(12000);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 120, 130);
	g_usleep(12000);
	gdk_headless_inject_touch(s, GDK_TOUCH_UPDATE, 120, 80);
	g_usleep(12000);
	gdk_headless_inject_touch(s, GDK_TOUCH_END, 120, 80);
	double after_drag = gtk_adjustment_get_value(vadj);
	CHECK(after_drag > 40.0);
	guint active = dtk_list_base_get_active_row_count(DTK_LIST_BASE(view));
	CHECK(active >= 4 && active <= 24);
	/* Kinetic inertia continues scrolling after the finger lifts. */
	advance(s, 32);
	double after_kinetic = gtk_adjustment_get_value(vadj);
	CHECK(after_kinetic > after_drag);
	active = dtk_list_base_get_active_row_count(DTK_LIST_BASE(view));
	CHECK(active <= 24);

	destroy_window(win);
	g_object_unref(sel);
	g_object_unref(model);

	/* TextView drag selects text instead of only moving the cursor. */
	GtkWidget *tv = gtk_text_view_new();
	GtkTextBuffer *tb = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
	gtk_text_buffer_set_text(tb, "hello world", -1);
	GtkWidget *twin = present(tv, 260, 100, &s);
	gdk_headless_inject_pointer_motion(s, 4, 10);
	gdk_headless_inject_pointer_button(s, 1, TRUE);
	gdk_headless_inject_pointer_motion(s, 120, 10);
	gdk_headless_inject_pointer_button(s, 1, FALSE);
	GtkTextIter start, end;
	CHECK(gtk_text_buffer_get_selection_bounds(tb, &start, &end));
	CHECK(gtk_text_iter_get_offset(&end) > gtk_text_iter_get_offset(&start));
	destroy_window(twin);
}

static void test_nested_smooth_scroll(void)
{
	GtkWidget *inner_content = gtk_label_new("inner");
	gtk_widget_set_size_request(inner_content, 100, 800);
	GtkWidget *inner = gtk_scrolled_window_new();
	gtk_widget_set_size_request(inner, 180, 100);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(inner), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(inner), inner_content);

	GtkWidget *outer_content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(outer_content), inner);
	GtkWidget *spacer = gtk_label_new("spacer");
	gtk_widget_set_size_request(spacer, 100, 600);
	gtk_box_append(GTK_BOX(outer_content), spacer);
	GtkWidget *outer = gtk_scrolled_window_new();
	gtk_widget_set_size_request(outer, 220, 180);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(outer), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(outer), outer_content);
	GdkSurface *s;
	GtkWidget *win = present(outer, 240, 200, &s);
	gdk_display_sync(gdk_display_get_default());

	GtkAdjustment *iv = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(inner));
	GtkAdjustment *ov = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(outer));
	graphene_rect_t ib;
	CHECK(gtk_widget_compute_bounds(inner, win, &ib));
	double px = ib.origin.x + ib.size.width * 0.5;
	double py = ib.origin.y + ib.size.height * 0.5;
	gdk_headless_inject_scroll_ex(s, px, py, 0.0, 1.0, GDK_SCROLL_DOWN,
				      GDK_SCROLL_UNIT_WHEEL, FALSE);
	double inner_now = gtk_adjustment_get_value(iv);
	CHECK(inner_now > 0.0);
	CHECK(gtk_adjustment_get_value(ov) == 0.0);
	/* Animated scrolling settles to the full wheel step after frames. */
	gdk_display_sync(gdk_display_get_default());
	CHECK(fabs(gtk_adjustment_get_value(iv) - 48.0) < 1.0);
	CHECK(gtk_adjustment_get_value(ov) == 0.0);

	/* At the inner edge the remaining delta propagates to the outer page. */
	gtk_adjustment_set_value(iv, gtk_adjustment_get_upper(iv) -
					     gtk_adjustment_get_page_size(iv) - 4.0);
	double ov_before = gtk_adjustment_get_value(ov);
	gdk_headless_inject_scroll_ex(s, px, py, 0.0, 1.0, GDK_SCROLL_DOWN,
				      GDK_SCROLL_UNIT_WHEEL, FALSE);
	gdk_display_sync(gdk_display_get_default());
	CHECK(fabs(gtk_adjustment_get_value(iv) -
		   (gtk_adjustment_get_upper(iv) - gtk_adjustment_get_page_size(iv))) <
	      0.5);
	CHECK(gtk_adjustment_get_value(ov) > ov_before + 10.0);

	/* A huge single delta is capped instead of jumping multiple pages. */
	double o0 = gtk_adjustment_get_value(ov);
	gdk_headless_inject_scroll_ex(s, px, py, 0.0, 100.0, GDK_SCROLL_DOWN,
				      GDK_SCROLL_UNIT_WHEEL, FALSE);
	CHECK(gtk_adjustment_get_value(ov) - o0 <= 36.5);
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_adjustment_get_value(ov) - o0 <= 145.0);
	destroy_window(win);
}

int main(void)
{
	test_click_button_and_timing();
	test_longpress();
	test_drag();
	test_swipe();
	test_propagation_consume();
	test_key_controller();
	test_motion_controller();
	test_focus_and_scroll();
	test_touch_gestures_and_range_drag();
	test_touch_drag_scroll_and_text_selection();
	test_nested_smooth_scroll();
	test_destroy_cleanup();
	if (failures) {
		fprintf(stderr, "test-gestures: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-gestures: all checks passed\n");
	return 0;
}
