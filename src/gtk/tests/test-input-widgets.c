/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless behavioral tests for the input/display widget batch:
 * GtkSpinButton, GtkSearchEntry, GtkStringList/GtkStringObject, GtkDropDown,
 * GtkComboBoxText, GtkTextBuffer/GtkTextIter/GtkTextMark/GtkTextView,
 * GtkPicture, GtkInscription, GtkLevelBar, GtkActionBar, GtkWindowHandle,
 * GtkWindowControls and GtkHeaderBar.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"
#include "gtk-private.h"
#include "gtk-keyboard-private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Legacy layout/CSS expectations use the un-compacted default density even
 * for tiny test surfaces; opt these windows out of automatic compact mode. */
static GtkWidget *dtk_test_window_new(void)
{
	GtkWidget *window = gtk_window_new();
	dtk_window_set_auto_compact_enabled(GTK_WINDOW(window), FALSE);
	return window;
}
#define gtk_window_new() dtk_test_window_new()

static int failures;

#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static void destroy_floating(GtkWidget *widget)
{
	if (!widget)
		return;
	if (gtk_widget_get_parent(widget))
		gtk_widget_unparent(widget);
	if (g_object_is_floating(widget)) {
		g_object_ref_sink(widget);
		g_object_unref(widget);
	} else {
		g_object_unref(widget);
	}
}

static GtkWidget *present_window(GtkWidget *child, int width, int height, GdkSurface **out_surface)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), width, height);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	if (out_surface)
		*out_surface = surface;
	return window;
}

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
}

static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static void inject_key(GdkSurface *surface, guint keyval)
{
	gdk_headless_inject_key(surface, TRUE, keyval);
	gdk_headless_inject_key(surface, FALSE, keyval);
}

static void inject_click(GdkSurface *surface, double x, double y)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
}

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void run_main_loop_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

static void widget_bounds_in(GtkWidget *widget, GtkWidget *target, float *x, float *y, float *w,
			     float *h)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		*x = *y = *w = *h = 0;
		return;
	}
	*x = b.origin.x;
	*y = b.origin.y;
	*w = b.size.width;
	*h = b.size.height;
}

/* ------------------------------------------------------------------ */
/* GtkSpinButton                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	int value_changed;
	int changed;
	int wrapped;
	int activate;
	int output_calls;
	int input_calls;
	int input_error;
} SpinCounters;

static void on_spin_value_changed(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	((SpinCounters *)data)->value_changed++;
}
static void on_spin_changed(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	((SpinCounters *)data)->changed++;
}
static void on_spin_wrapped(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	((SpinCounters *)data)->wrapped++;
}
static void on_spin_activate(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	((SpinCounters *)data)->activate++;
}
static gboolean on_spin_output(GtkSpinButton *spin, gpointer data)
{
	SpinCounters *c = data;
	c->output_calls++;
	gtk_editable_set_text(GTK_EDITABLE(spin), "42");
	return TRUE;
}
static gint on_spin_input(GtkSpinButton *spin, gpointer new_value, gpointer data)
{
	SpinCounters *c = data;
	c->input_calls++;
	if (c->input_error)
		return GTK_INPUT_ERROR;
	const char *text = gtk_editable_get_text(GTK_EDITABLE(spin));
	if (strlen(text) > 0 && text[0] == 'V') {
		*(double *)new_value = g_ascii_strtod(text + 1, NULL);
		return TRUE;
	}
	return FALSE;
}

static void test_spin_button(void)
{
	GtkWidget *spin = gtk_spin_button_new_with_range(0.0, 10.0, 0.5);
	CHECK(GTK_IS_SPIN_BUTTON(spin));
	CHECK(g_strcmp0(gtk_widget_get_css_name(spin), "spinbutton") == 0);
	CHECK(gtk_spin_button_get_digits(GTK_SPIN_BUTTON(spin)) == 1);
	double min = -1, max = -1, step = -1, page = -1;
	gtk_spin_button_get_range(GTK_SPIN_BUTTON(spin), &min, &max);
	gtk_spin_button_get_increments(GTK_SPIN_BUTTON(spin), &step, &page);
	CHECK(fabs(min - 0.0) < 1e-9);
	CHECK(fabs(max - 10.0) < 1e-9);
	CHECK(fabs(step - 0.5) < 1e-9);
	CHECK(fabs(page - 5.0) < 1e-9);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 0.0) < 1e-9);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "0.0") == 0);
	CHECK(gtk_editable_get_editable(GTK_EDITABLE(spin)));
	CHECK(gtk_spin_button_get_numeric(GTK_SPIN_BUTTON(spin)));
	CHECK(gtk_spin_button_get_update_policy(GTK_SPIN_BUTTON(spin)) == GTK_UPDATE_ALWAYS);
	CHECK(!gtk_spin_button_get_wrap(GTK_SPIN_BUTTON(spin)));
	CHECK(!gtk_spin_button_get_snap_to_ticks(GTK_SPIN_BUTTON(spin)));

	SpinCounters c = { 0 };
	g_signal_connect(spin, "value-changed", G_CALLBACK(on_spin_value_changed), &c);
	g_signal_connect(spin, "changed", G_CALLBACK(on_spin_changed), &c);
	g_signal_connect(spin, "wrapped", G_CALLBACK(on_spin_wrapped), &c);
	g_signal_connect(spin, "activate", G_CALLBACK(on_spin_activate), &c);

	gtk_spin_button_set_range(GTK_SPIN_BUTTON(spin), 1.0, 5.0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 1.0) < 1e-9);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "1.0") == 0);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(spin), 2);
	CHECK(gtk_spin_button_get_digits(GTK_SPIN_BUTTON(spin)) == 2);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "1.00") == 0);
	gtk_spin_button_set_increments(GTK_SPIN_BUTTON(spin), 1.0, 2.0);
	gtk_spin_button_get_increments(GTK_SPIN_BUTTON(spin), &step, &page);
	CHECK(fabs(step - 1.0) < 1e-9);
	CHECK(fabs(page - 2.0) < 1e-9);

	c.value_changed = 0;
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_STEP_FORWARD, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 2.0) < 1e-9);
	CHECK(c.value_changed == 1);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "2.00") == 0);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_PAGE_FORWARD, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 4.0) < 1e-9);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_USER_DEFINED, 1.0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 5.0) < 1e-9);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_STEP_FORWARD, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 5.0) < 1e-9);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_HOME, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 1.0) < 1e-9);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_END, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 5.0) < 1e-9);

	gtk_spin_button_set_wrap(GTK_SPIN_BUTTON(spin), TRUE);
	CHECK(gtk_spin_button_get_wrap(GTK_SPIN_BUTTON(spin)));
	c.wrapped = 0;
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_STEP_FORWARD, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 1.0) < 1e-9);
	CHECK(c.wrapped == 1);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_STEP_BACKWARD, 0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 5.0) < 1e-9);
	CHECK(c.wrapped == 2);
	gtk_spin_button_set_wrap(GTK_SPIN_BUTTON(spin), FALSE);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), 3.25);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 3.25) < 1e-9);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "3.25") == 0);
	CHECK(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin)) == 3);

	/* Typed text is committed by update(). */
	gtk_editable_set_text(GTK_EDITABLE(spin), "4.75");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 4.75) < 1e-9);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "4.75") == 0);

	/* Snap to ticks. */
	gtk_spin_button_set_snap_to_ticks(GTK_SPIN_BUTTON(spin), TRUE);
	gtk_editable_set_text(GTK_EDITABLE(spin), "3.7");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 4.0) < 1e-9);
	gtk_spin_button_set_snap_to_ticks(GTK_SPIN_BUTTON(spin), FALSE);

	/* Invalid input with GTK_UPDATE_IF_VALID reverts the text. */
	gtk_spin_button_set_update_policy(GTK_SPIN_BUTTON(spin), GTK_UPDATE_IF_VALID);
	CHECK(gtk_spin_button_get_update_policy(GTK_SPIN_BUTTON(spin)) == GTK_UPDATE_IF_VALID);
	gtk_editable_set_text(GTK_EDITABLE(spin), "garbage");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 4.0) < 1e-9);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "4.00") == 0);
	gtk_spin_button_set_update_policy(GTK_SPIN_BUTTON(spin), GTK_UPDATE_ALWAYS);

	/* Numeric filtering on insert. */
	gtk_editable_set_text(GTK_EDITABLE(spin), "ab12.5xy");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "12.5") == 0);
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) - 5.0) < 1e-9);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin), FALSE);
	CHECK(!gtk_spin_button_get_numeric(GTK_SPIN_BUTTON(spin)));

	gtk_spin_button_set_activates_default(GTK_SPIN_BUTTON(spin), TRUE);
	CHECK(gtk_spin_button_get_activates_default(GTK_SPIN_BUTTON(spin)));
	gtk_spin_button_set_climb_rate(GTK_SPIN_BUTTON(spin), 0.25);
	CHECK(fabs(gtk_spin_button_get_climb_rate(GTK_SPIN_BUTTON(spin)) - 0.25) < 1e-9);

	/* Shared adjustment. */
	GtkAdjustment *adj = gtk_adjustment_new(5.0, 0.0, 10.0, 1.0, 2.0, 0.0);
	GtkWidget *spin2 = gtk_spin_button_new(adj, 0.25, 0);
	CHECK(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(spin2)) == adj);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin2)) - 5.0) < 1e-9);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin2), 7.0);
	CHECK(fabs(gtk_adjustment_get_value(adj) - 7.0) < 1e-9);
	gtk_adjustment_set_value(adj, 9.0);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin2)) - 9.0) < 1e-9);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin2)), "9") == 0);
	gtk_spin_button_set_adjustment(GTK_SPIN_BUTTON(spin2), NULL);
	CHECK(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(spin2)) != adj);
	destroy_floating(spin2);
	g_object_unref(adj);

	/* Custom output and input signals. */
	GtkWidget *spin3 = gtk_spin_button_new_with_range(0, 100, 1);
	SpinCounters c3 = { 0 };
	g_signal_connect(spin3, "output", G_CALLBACK(on_spin_output), &c3);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin3), 7.0);
	CHECK(c3.output_calls >= 1);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin3)), "42") == 0);
	g_signal_connect(spin3, "input", G_CALLBACK(on_spin_input), &c3);
	gtk_editable_set_text(GTK_EDITABLE(spin3), "V42");
	/* Custom output only affects rendering; input handler parses V42. */
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin3));
	CHECK(c3.input_calls >= 1);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin3)) - 42.0) < 1e-9);
	c3.input_error = 1;
	gtk_editable_set_text(GTK_EDITABLE(spin3), "V10");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin3));
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin3)) - 42.0) < 1e-9);
	destroy_floating(spin3);

	/* Keyboard and pointer spinning in a presented window. */
	GtkWidget *spin4 = gtk_spin_button_new_with_range(0, 10, 1);
	SpinCounters c4 = { 0 };
	g_signal_connect(spin4, "activate", G_CALLBACK(on_spin_activate), &c4);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(spin4, 200, 44, &surface);
	CHECK(gtk_widget_grab_focus(spin4));
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin4), 5.0);
	inject_key(surface, GDK_KEY_Up);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) - 6.0) < 1e-9);
	inject_key(surface, GDK_KEY_Down);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) - 5.0) < 1e-9);
	inject_key(surface, GDK_KEY_Page_Up);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) - 10.0) < 1e-9);
	inject_key(surface, GDK_KEY_Page_Down);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) - 0.0) < 1e-9);
	gtk_editable_set_text(GTK_EDITABLE(spin4), "8");
	inject_key(surface, GDK_KEY_Return);
	CHECK(fabs(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) - 8.0) < 1e-9);
	CHECK(c4.activate == 1);
	float sx = 0, sy = 0, sw = 0, sh = 0;
	widget_bounds_in(spin4, window, &sx, &sy, &sw, &sh);
	CHECK(sw > 100 && sh > 20);
	double before = gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4));
	inject_click(surface, sx + sw - 12, sy + 6);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) > before);
	before = gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4));
	inject_click(surface, sx + sw - 12, sy + sh - 6);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin4)) < before);
	/* Typing digits appends at cursor; numeric spin only accepts digits. */
	gtk_editable_set_text(GTK_EDITABLE(spin4), "");
	float bx = sx + 20, by = sy + sh * 0.5f;
	inject_click(surface, bx, by);
	inject_key(surface, '4');
	inject_key(surface, 'x');
	inject_key(surface, '2');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin4)), "42") == 0);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(c.changed > 0);
	destroy_floating(spin);
}

/* ------------------------------------------------------------------ */
/* GtkSearchEntry                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	int changed;
	int search_changed;
	int stop_search;
	int activate;
	int next_match;
	int previous_match;
} SearchCounters;

static void on_search_changed(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((SearchCounters *)data)->changed++;
}
static void on_search_search_changed(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((SearchCounters *)data)->search_changed++;
}
static void on_search_stop(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((SearchCounters *)data)->stop_search++;
}
static void on_search_activate(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((SearchCounters *)data)->activate++;
}
static void on_search_next(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((SearchCounters *)data)->next_match++;
}
static void on_search_prev(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((SearchCounters *)data)->previous_match++;
}

static void test_search_entry(void)
{
	GtkWidget *search = gtk_search_entry_new();
	CHECK(GTK_IS_SEARCH_ENTRY(search));
	CHECK(g_strcmp0(gtk_widget_get_css_name(search), "searchentry-text") != 0);
	CHECK(gtk_widget_has_css_class(search, "search"));
	CHECK(gtk_search_entry_get_search_delay(GTK_SEARCH_ENTRY(search)) == 150);
	gtk_search_entry_set_search_delay(GTK_SEARCH_ENTRY(search), 25);
	CHECK(gtk_search_entry_get_search_delay(GTK_SEARCH_ENTRY(search)) == 25);
	gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(search), "Search...");
	CHECK(g_strcmp0(gtk_search_entry_get_placeholder_text(GTK_SEARCH_ENTRY(search)),
			"Search...") == 0);
	CHECK(g_strcmp0(gtk_search_entry_get_placeholder_text(GTK_SEARCH_ENTRY(search)),
			"Search...") == 0);
	gtk_search_entry_set_input_purpose(GTK_SEARCH_ENTRY(search), GTK_INPUT_PURPOSE_EMAIL);
	CHECK(gtk_search_entry_get_input_purpose(GTK_SEARCH_ENTRY(search)) ==
	      GTK_INPUT_PURPOSE_EMAIL);
	gtk_search_entry_set_input_hints(GTK_SEARCH_ENTRY(search),
					 GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_EMOJI);
	CHECK(gtk_search_entry_get_input_hints(GTK_SEARCH_ENTRY(search)) ==
	      (GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_EMOJI));
	GtkWidget *capture = gtk_label_new("target");
	gtk_search_entry_set_key_capture_widget(GTK_SEARCH_ENTRY(search), capture);
	CHECK(gtk_search_entry_get_key_capture_widget(GTK_SEARCH_ENTRY(search)) == capture);
	gtk_search_entry_set_key_capture_widget(GTK_SEARCH_ENTRY(search), NULL);
	CHECK(gtk_search_entry_get_key_capture_widget(GTK_SEARCH_ENTRY(search)) == NULL);
	destroy_floating(capture);

	SearchCounters c = { 0 };
	g_signal_connect(search, "changed", G_CALLBACK(on_search_changed), &c);
	g_signal_connect(search, "search-changed", G_CALLBACK(on_search_search_changed), &c);
	g_signal_connect(search, "stop-search", G_CALLBACK(on_search_stop), &c);
	g_signal_connect(search, "activate", G_CALLBACK(on_search_activate), &c);
	g_signal_connect(search, "next-match", G_CALLBACK(on_search_next), &c);
	g_signal_connect(search, "previous-match", G_CALLBACK(on_search_prev), &c);

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(search, 300, 50, &surface);
	float ex = 0, ey = 0, ew = 0, eh = 0;
	widget_bounds_in(search, window, &ex, &ey, &ew, &eh);
	inject_click(surface, ex + ew * 0.5f, ey + eh * 0.5f);
	GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(window));
	CHECK(focus != NULL);
	CHECK(focus != search);
	gtk_search_entry_set_search_delay(GTK_SEARCH_ENTRY(search), 0);
	c.search_changed = 0;
	inject_key(surface, 'a');
	inject_key(surface, 'b');
	inject_key(surface, 'c');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "abc") == 0);
	CHECK(c.changed >= 3);
	run_main_loop_ms(40);
	CHECK(c.search_changed >= 1);
	inject_key(surface, GDK_KEY_Return);
	CHECK(c.activate == 1);

	/* Escape clears non-empty text and emits stop-search. */
	c.stop_search = 0;
	c.search_changed = 0;
	inject_key(surface, GDK_KEY_Escape);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "") == 0);
	CHECK(c.stop_search == 1);
	CHECK(c.search_changed >= 1);
	/* Escape on empty still emits stop-search. */
	inject_key(surface, GDK_KEY_Escape);
	CHECK(c.stop_search == 2);

	/* Clear icon area click clears text. */
	gtk_editable_set_text(GTK_EDITABLE(search), "hello");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "hello") == 0);
	inject_click(surface, ex + ew - 10, ey + eh * 0.5f);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "") == 0);

	/* Editable interface delegation. */
	gtk_editable_set_text(GTK_EDITABLE(search), "xyz");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "xyz") == 0);
	gtk_editable_select_region(GTK_EDITABLE(search), 0, 2);
	int sel_s = -1, sel_e = -1;
	CHECK(gtk_editable_get_selection_bounds(GTK_EDITABLE(search), &sel_s, &sel_e));
	CHECK(sel_s == 0 && sel_e == 2);
	gtk_editable_set_editable(GTK_EDITABLE(search), FALSE);
	CHECK(!gtk_editable_get_editable(GTK_EDITABLE(search)));
	gtk_editable_set_editable(GTK_EDITABLE(search), TRUE);
	CHECK(gtk_editable_get_editable(GTK_EDITABLE(search)));
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* GtkStringList / GtkStringObject                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	int calls;
	guint position;
	guint removed;
	guint added;
} ModelSignal;

static void on_items_changed(GListModel *model, guint position, guint removed, guint added,
			     gpointer data)
{
	(void)model;
	ModelSignal *sig = data;
	sig->calls++;
	sig->position = position;
	sig->removed = removed;
	sig->added = added;
}

static void on_n_items_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(*(int *)data)++;
}

static void test_string_list(void)
{
	const char *initial[] = { "alpha", "beta", "gamma", NULL };
	GtkStringList *list = gtk_string_list_new(initial);
	CHECK(GTK_IS_STRING_LIST(list));
	CHECK(G_IS_LIST_MODEL(list));
	GListModel *model = G_LIST_MODEL(list);
	CHECK(g_list_model_get_item_type(model) == GTK_TYPE_STRING_OBJECT);
	CHECK(g_list_model_get_n_items(model) == 3);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 0), "alpha") == 0);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 2), "gamma") == 0);
	CHECK(gtk_string_list_get_string(list, 3) == NULL);

	GObject *item = g_list_model_get_item(model, 1);
	CHECK(item != NULL);
	CHECK(GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "beta") == 0);
	char *prop = NULL;
	g_object_get(item, "string", &prop, NULL);
	CHECK(g_strcmp0(prop, "beta") == 0);
	g_free(prop);
	g_object_unref(item);
	GtkStringObject *obj = gtk_string_object_new("standalone");
	CHECK(g_strcmp0(gtk_string_object_get_string(obj), "standalone") == 0);
	g_object_unref(obj);

	ModelSignal sig = { 0 };
	int n_notify = 0;
	g_signal_connect(list, "items-changed", G_CALLBACK(on_items_changed), &sig);
	g_signal_connect(list, "notify::n-items", G_CALLBACK(on_n_items_notify), &n_notify);

	gtk_string_list_append(list, "delta");
	CHECK(sig.calls == 1 && sig.position == 3 && sig.removed == 0 && sig.added == 1);
	CHECK(n_notify == 1);
	CHECK(g_list_model_get_n_items(model) == 4);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 3), "delta") == 0);

	char *owned = g_strdup("epsilon");
	gtk_string_list_take(list, owned);
	CHECK(sig.calls == 2 && sig.position == 4 && sig.added == 1);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 4), "epsilon") == 0);

	gtk_string_list_remove(list, 1);
	CHECK(sig.calls == 3 && sig.position == 1 && sig.removed == 1 && sig.added == 0);
	CHECK(g_list_model_get_n_items(model) == 4);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 1), "gamma") == 0);

	const char *adds[] = { "x", "y", NULL };
	gtk_string_list_splice(list, 1, 2, adds);
	CHECK(sig.calls == 4 && sig.position == 1 && sig.removed == 2 && sig.added == 2);
	CHECK(g_list_model_get_n_items(model) == 4);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 0), "alpha") == 0);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 1), "x") == 0);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 2), "y") == 0);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 3), "epsilon") == 0);
	CHECK(gtk_string_list_find(list, "y") == 2);
	CHECK(gtk_string_list_find(list, "missing") == G_MAXUINT);
	/* Empty splice is a no-op. */
	gtk_string_list_splice(list, 1, 0, NULL);
	CHECK(sig.calls == 4);
	/* Invalid removal index is ignored. */
	gtk_string_list_remove(list, 99);
	CHECK(sig.calls == 4);
	/* Out-of-range splice conditions are rejected without corrupting state. */
	gtk_string_list_splice(list, 99, 1, NULL);
	CHECK(g_list_model_get_n_items(model) == 4);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* GtkDropDown                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
	int selected_notifies;
	int model_notifies;
	int arrow_notifies;
} DropDownCounters;

static void on_dd_selected(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	((DropDownCounters *)data)->selected_notifies++;
}
static void on_dd_model(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	((DropDownCounters *)data)->model_notifies++;
}
static void on_dd_arrow(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	((DropDownCounters *)data)->arrow_notifies++;
}

static char *selected_item_text(GObject *item)
{
	if (!item || !GTK_IS_STRING_OBJECT(item))
		return NULL;
	return g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(item)));
}

static void test_drop_down(void)
{
	const char *strings[] = { "Red", "Green", "Blue", NULL };
	GtkWidget *dd = gtk_drop_down_new_from_strings(strings);
	CHECK(GTK_IS_DROP_DOWN(dd));
	CHECK(g_strcmp0(gtk_widget_get_css_name(dd), "dropdown") == 0);
	GListModel *model = gtk_drop_down_get_model(GTK_DROP_DOWN(dd));
	CHECK(model != NULL);
	CHECK(g_list_model_get_n_items(model) == 3);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 0);
	CHECK(gtk_drop_down_get_enable_search(GTK_DROP_DOWN(dd)) == FALSE);
	CHECK(gtk_drop_down_get_show_arrow(GTK_DROP_DOWN(dd)) == TRUE);
	CHECK(gtk_drop_down_get_search_match_mode(GTK_DROP_DOWN(dd)) ==
	      GTK_STRING_FILTER_MATCH_MODE_PREFIX);
	GObject *item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd));
	char *text = selected_item_text(item);
	CHECK(g_strcmp0(text, "Red") == 0);
	g_free(text);

	DropDownCounters c = { 0 };
	g_signal_connect(dd, "notify::selected", G_CALLBACK(on_dd_selected), &c);
	g_signal_connect(dd, "notify::model", G_CALLBACK(on_dd_model), &c);
	g_signal_connect(dd, "notify::show-arrow", G_CALLBACK(on_dd_arrow), &c);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 2);
	CHECK(c.selected_notifies == 1);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 2);
	item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd));
	text = selected_item_text(item);
	CHECK(g_strcmp0(text, "Blue") == 0);
	g_free(text);
	/* Same and invalid positions are ignored while the model is non-empty. */
	c.selected_notifies = 0;
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 2);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), GTK_INVALID_LIST_POSITION);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 99);
	CHECK(c.selected_notifies == 0);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 2);

	gtk_drop_down_set_enable_search(GTK_DROP_DOWN(dd), TRUE);
	CHECK(gtk_drop_down_get_enable_search(GTK_DROP_DOWN(dd)));
	gtk_drop_down_set_show_arrow(GTK_DROP_DOWN(dd), FALSE);
	CHECK(!gtk_drop_down_get_show_arrow(GTK_DROP_DOWN(dd)));
	CHECK(c.arrow_notifies == 1);
	gtk_drop_down_set_search_match_mode(GTK_DROP_DOWN(dd), GTK_STRING_FILTER_MATCH_MODE_EXACT);
	CHECK(gtk_drop_down_get_search_match_mode(GTK_DROP_DOWN(dd)) ==
	      GTK_STRING_FILTER_MATCH_MODE_EXACT);
	/* Factory storage with NULL and a real signal factory object. */
	CHECK(gtk_drop_down_get_factory(GTK_DROP_DOWN(dd)) == NULL);
	CHECK(gtk_drop_down_get_list_factory(GTK_DROP_DOWN(dd)) == NULL);
	CHECK(gtk_drop_down_get_header_factory(GTK_DROP_DOWN(dd)) == NULL);
	GObject *factory = G_OBJECT(gtk_signal_list_item_factory_new());
	gtk_drop_down_set_factory(GTK_DROP_DOWN(dd), GTK_LIST_ITEM_FACTORY(factory));
	gtk_drop_down_set_list_factory(GTK_DROP_DOWN(dd), GTK_LIST_ITEM_FACTORY(factory));
	gtk_drop_down_set_header_factory(GTK_DROP_DOWN(dd), GTK_LIST_ITEM_FACTORY(factory));
	CHECK(gtk_drop_down_get_factory(GTK_DROP_DOWN(dd)) == GTK_LIST_ITEM_FACTORY(factory));
	CHECK(gtk_drop_down_get_list_factory(GTK_DROP_DOWN(dd)) == GTK_LIST_ITEM_FACTORY(factory));
	CHECK(gtk_drop_down_get_header_factory(GTK_DROP_DOWN(dd)) == GTK_LIST_ITEM_FACTORY(factory));
	gtk_drop_down_set_factory(GTK_DROP_DOWN(dd), NULL);
	gtk_drop_down_set_list_factory(GTK_DROP_DOWN(dd), NULL);
	gtk_drop_down_set_header_factory(GTK_DROP_DOWN(dd), NULL);
	CHECK(gtk_drop_down_get_factory(GTK_DROP_DOWN(dd)) == NULL);
	g_object_unref(factory);

	/* Model changes update selection and items-changed handling. */
	GtkStringList *list = gtk_string_list_new(NULL);
	gtk_drop_down_set_model(GTK_DROP_DOWN(dd), G_LIST_MODEL(list));
	CHECK(c.model_notifies == 1);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == GTK_INVALID_LIST_POSITION);
	CHECK(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd)) == NULL);
	gtk_string_list_append(list, "One");
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 0);
	item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd));
	text = selected_item_text(item);
	CHECK(g_strcmp0(text, "One") == 0);
	g_free(text);
	gtk_string_list_append(list, "Two");
	gtk_string_list_append(list, "Three");
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 1);
	gtk_string_list_remove(list, 0);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 0);
	item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd));
	text = selected_item_text(item);
	CHECK(g_strcmp0(text, "Two") == 0);
	g_free(text);
	gtk_string_list_splice(list, 0, 2, NULL);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == GTK_INVALID_LIST_POSITION);
	CHECK(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd)) == NULL);
	gtk_drop_down_set_model(GTK_DROP_DOWN(dd), NULL);
	CHECK(gtk_drop_down_get_model(GTK_DROP_DOWN(dd)) == NULL);
	g_object_unref(list);

	/* Expression storage/evaluation with a property expression. */
	GtkExpression *expr = gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	CHECK(expr != NULL);
	CHECK(gtk_expression_get_value_type(expr) == G_TYPE_STRING);
	CHECK(!gtk_expression_is_static(expr));
	GtkStringObject *so = gtk_string_object_new("Expr");
	GValue value = G_VALUE_INIT;
	CHECK(gtk_expression_evaluate(expr, so, &value));
	CHECK(G_VALUE_HOLDS_STRING(&value));
	CHECK(g_strcmp0(g_value_get_string(&value), "Expr") == 0);
	g_value_unset(&value);
	g_object_unref(so);
	gtk_drop_down_set_expression(GTK_DROP_DOWN(dd), expr);
	CHECK(gtk_drop_down_get_expression(GTK_DROP_DOWN(dd)) == expr);
	gtk_expression_unref(expr);

	/* Present, open the popover, navigate and pick by keyboard/pointer. */
	GtkStringList *list2 = gtk_string_list_new(strings);
	GtkWidget *dd2 = gtk_drop_down_new(G_LIST_MODEL(g_object_ref(list2)), NULL);
	gtk_drop_down_set_show_arrow(GTK_DROP_DOWN(dd2), TRUE);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(dd2, 300, 220, &surface);
	float dx = 0, dy = 0, dw = 0, dh = 0;
	widget_bounds_in(dd2, window, &dx, &dy, &dw, &dh);
	CHECK(dw > 100 && dh > 20);
	inject_click(surface, dx + dw * 0.5f, dy + dh * 0.5f);
	sync_display();
	GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(window));
	CHECK(focus != NULL);
	CHECK(focus != dd2);
	CHECK(g_strcmp0(gtk_widget_get_css_name(focus), "dropdownlist") == 0);
	/* Keyboard navigation inside the popover. */
	inject_key(surface, GDK_KEY_Down);
	inject_key(surface, GDK_KEY_Down);
	inject_key(surface, GDK_KEY_Return);
	sync_display();
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 2);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == dd2);

	/* Reopen and choose row 1 by clicking inside the popup list. */
	inject_click(surface, dx + dw * 0.5f, dy + dh * 0.5f);
	sync_display();
	focus = gtk_window_get_focus(GTK_WINDOW(window));
	CHECK(focus != NULL && focus != dd2);
	float lx = 0, ly = 0, lw = 0, lh = 0;
	widget_bounds_in(focus, window, &lx, &ly, &lw, &lh);
	CHECK(lw > 40 && lh > 60);
	inject_click(surface, lx + lw * 0.5f, ly + 4 + 30 * 1.5f);
	sync_display();
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 1);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == dd2);

	/* Open then dismiss with Escape. */
	inject_click(surface, dx + dw * 0.5f, dy + dh * 0.5f);
	sync_display();
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) != dd2);
	inject_key(surface, GDK_KEY_Escape);
	sync_display();
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == dd2);

	/* Closed-dropdown keyboard selection. */
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd2), 0);
	inject_key(surface, GDK_KEY_End);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 2);
	inject_key(surface, GDK_KEY_Home);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 0);
	inject_key(surface, GDK_KEY_Down);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 1);
	inject_key(surface, GDK_KEY_Up);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 0);
	/* Enter opens popup, Escape closes. */
	inject_key(surface, GDK_KEY_Return);
	sync_display();
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) != dd2);
	inject_key(surface, GDK_KEY_Escape);
	sync_display();
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == dd2);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(list2);
	destroy_floating(dd);
}

/* ------------------------------------------------------------------ */
/* GtkComboBoxText                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	int changed;
} ComboCounters;

static void on_combo_changed(GtkComboBoxText *combo, gpointer data)
{
	(void)combo;
	((ComboCounters *)data)->changed++;
}

static void test_combo_box_text(void)
{
	GtkWidget *combo = gtk_combo_box_text_new();
	CHECK(GTK_IS_COMBO_BOX_TEXT(combo));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == -1);
	CHECK(gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo)) == NULL);
	CHECK(gtk_combo_box_get_active_id(GTK_COMBO_BOX_TEXT(combo)) == NULL);
	CHECK(!gtk_combo_box_get_has_entry(GTK_COMBO_BOX_TEXT(combo)));
	CHECK(gtk_combo_box_get_entry(GTK_COMBO_BOX_TEXT(combo)) == NULL);
	ComboCounters c = { 0 };
	g_signal_connect(combo, "changed", G_CALLBACK(on_combo_changed), &c);
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "id1", "One");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "id2", "Two");
	gtk_combo_box_text_prepend(GTK_COMBO_BOX_TEXT(combo), "id0", "Zero");
	gtk_combo_box_text_insert(GTK_COMBO_BOX_TEXT(combo), 1, "idm", "Mid");
	CHECK(c.changed == 0);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == -1);
	gtk_combo_box_set_active(GTK_COMBO_BOX_TEXT(combo), 2);
	CHECK(c.changed == 1);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == 2);
	CHECK(g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX_TEXT(combo)), "id1") == 0);
	char *text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
	CHECK(g_strcmp0(text, "One") == 0);
	g_free(text);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX_TEXT(combo), "id0"));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == 0);
	CHECK(g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX_TEXT(combo)), "id0") == 0);
	CHECK(!gtk_combo_box_set_active_id(GTK_COMBO_BOX_TEXT(combo), "nope"));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == 0);

	/* Property access and prepend/insert_text shifting active index. */
	g_object_set(combo, "active", 3, NULL);
	int active = -99;
	g_object_get(combo, "active", &active, NULL);
	CHECK(active == 3);
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Tail");
	gtk_combo_box_text_prepend_text(GTK_COMBO_BOX_TEXT(combo), "Head");
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == 4);
	gtk_combo_box_text_insert_text(GTK_COMBO_BOX_TEXT(combo), 2, "Ins");
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == 5);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX_TEXT(combo), "idm"));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == 3);
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
	CHECK(g_strcmp0(text, "Mid") == 0);
	g_free(text);
	gtk_combo_box_text_remove(GTK_COMBO_BOX_TEXT(combo), 3);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == -1);
	CHECK(gtk_combo_box_get_active_id(GTK_COMBO_BOX_TEXT(combo)) == NULL);
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(combo)) == -1);
	gtk_combo_box_set_active(GTK_COMBO_BOX_TEXT(combo), -1);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX_TEXT(combo), NULL));

	/* Editable combo box. */
	GtkWidget *edit = gtk_combo_box_text_new_with_entry();
	CHECK(gtk_combo_box_get_has_entry(GTK_COMBO_BOX_TEXT(edit)));
	GtkWidget *entry = gtk_combo_box_get_entry(GTK_COMBO_BOX_TEXT(edit));
	CHECK(entry != NULL && GTK_IS_ENTRY(entry));
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "") == 0);
	g_free(text);
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(edit), "e1", "First");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(edit), "e2", "Second");
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(edit)) == -1);
	gtk_combo_box_set_active(GTK_COMBO_BOX_TEXT(edit), 1);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "Second") == 0);
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "Second") == 0);
	g_free(text);
	gtk_editable_set_text(GTK_EDITABLE(entry), "Custom");
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(edit)) == -1);
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "Custom") == 0);
	g_free(text);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX_TEXT(edit), "e1"));
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "First") == 0);
	gtk_combo_box_set_active(GTK_COMBO_BOX_TEXT(edit), -1);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(edit)) == -1);
	/* Entry text is preserved when unselecting, matching upstream. */
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "First") == 0);
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(edit));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX_TEXT(edit)) == -1);
	destroy_floating(combo);
	destroy_floating(edit);
}

/* ------------------------------------------------------------------ */
/* GtkTextBuffer / GtkTextIter / GtkTextMark / GtkTextView             */
/* ------------------------------------------------------------------ */

typedef struct {
	int changed;
	int modified_changed;
	int mark_set;
	int mark_deleted;
} BufferCounters;

static void on_buf_changed(GtkTextBuffer *b, gpointer d)
{
	(void)b;
	((BufferCounters *)d)->changed++;
}
static void on_buf_modified(GtkTextBuffer *b, gpointer d)
{
	(void)b;
	((BufferCounters *)d)->modified_changed++;
}
static void on_buf_mark_set(GtkTextBuffer *b, gpointer iter, GtkTextMark *mark, gpointer d)
{
	(void)b;
	(void)iter;
	(void)mark;
	((BufferCounters *)d)->mark_set++;
}
static void on_buf_mark_deleted(GtkTextBuffer *b, GtkTextMark *mark, gpointer d)
{
	(void)b;
	(void)mark;
	((BufferCounters *)d)->mark_deleted++;
}

static void test_text_buffer(void)
{
	GtkTextBuffer *buffer = gtk_text_buffer_new(NULL);
	CHECK(GTK_IS_TEXT_BUFFER(buffer));
	CHECK(gtk_text_buffer_get_tag_table(buffer) != NULL);
	CHECK(GTK_IS_TEXT_TAG_TABLE(gtk_text_buffer_get_tag_table(buffer)));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 0);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 1);
	CHECK(!gtk_text_buffer_get_modified(buffer));
	CHECK(!gtk_text_buffer_get_has_selection(buffer));

	BufferCounters c = { 0 };
	g_signal_connect(buffer, "changed", G_CALLBACK(on_buf_changed), &c);
	g_signal_connect(buffer, "modified-changed", G_CALLBACK(on_buf_modified), &c);
	g_signal_connect(buffer, "mark-set", G_CALLBACK(on_buf_mark_set), &c);
	g_signal_connect(buffer, "mark-deleted", G_CALLBACK(on_buf_mark_deleted), &c);

	gtk_text_buffer_set_text(buffer, "hello\nworld", -1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 11);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 2);
	CHECK(gtk_text_buffer_get_modified(buffer));
	CHECK(c.changed == 1 && c.modified_changed == 1);

	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	CHECK(gtk_text_iter_get_offset(&start) == 0);
	CHECK(gtk_text_iter_get_offset(&end) == 11);
	CHECK(gtk_text_iter_get_buffer(&start) == buffer);
	CHECK(gtk_text_iter_is_start(&start));
	CHECK(gtk_text_iter_is_end(&end));
	char *text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "hello\nworld") == 0);
	g_free(text);
	text = gtk_text_buffer_get_slice(buffer, &start, &end, TRUE);
	CHECK(g_strcmp0(text, "hello\nworld") == 0);
	g_free(text);

	GtkTextIter it;
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 1);
	CHECK(gtk_text_iter_get_offset(&it) == 1);
	CHECK(gtk_text_iter_get_line(&it) == 0);
	CHECK(gtk_text_iter_get_line_offset(&it) == 1);
	CHECK(gtk_text_iter_get_char(&it) == 'e');
	CHECK(gtk_text_iter_get_line_index(&it) == 1);
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 5);
	CHECK(gtk_text_iter_get_char(&it) == '\n');
	CHECK(gtk_text_iter_ends_line(&it));
	CHECK(gtk_text_iter_get_chars_in_line(&it) == 6);
	CHECK(gtk_text_iter_forward_char(&it));
	CHECK(gtk_text_iter_get_offset(&it) == 6);
	CHECK(gtk_text_iter_starts_line(&it));
	CHECK(gtk_text_iter_get_char(&it) == 'w');
	CHECK(gtk_text_iter_backward_char(&it));
	CHECK(gtk_text_iter_get_offset(&it) == 5);
	CHECK(gtk_text_iter_forward_line(&it));
	CHECK(gtk_text_iter_get_offset(&it) == 6);
	CHECK(gtk_text_iter_get_line(&it) == 1);
	CHECK(gtk_text_iter_backward_line(&it));
	CHECK(gtk_text_iter_get_offset(&it) == 0);
	gtk_text_iter_forward_to_line_end(&it);
	CHECK(gtk_text_iter_get_offset(&it) == 5);
	gtk_text_iter_forward_to_end(&it);
	CHECK(gtk_text_iter_is_end(&it));

	CHECK(gtk_text_buffer_get_iter_at_line(buffer, &it, 1));
	CHECK(gtk_text_iter_get_offset(&it) == 6);
	CHECK(gtk_text_iter_get_line(&it) == 1);
	CHECK(gtk_text_buffer_get_iter_at_line_offset(buffer, &it, 1, 3));
	CHECK(gtk_text_iter_get_offset(&it) == 9);
	CHECK(gtk_text_iter_get_char(&it) == 'l');
	CHECK(!gtk_text_buffer_get_iter_at_line_offset(buffer, &it, 1, 99));
	CHECK(gtk_text_iter_get_offset(&it) == 11);
	CHECK(!gtk_text_buffer_get_iter_at_line(buffer, &it, 9));
	CHECK(gtk_text_iter_get_offset(&it) == 11);
	CHECK(gtk_text_buffer_get_iter_at_line_index(buffer, &it, 1, 2));
	CHECK(gtk_text_iter_get_offset(&it) == 8);

	/* Multi-byte characters / line count. */
	gtk_text_buffer_set_text(buffer, "a\n\nb", -1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 4);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 3);
	CHECK(gtk_text_buffer_get_iter_at_line(buffer, &it, 1));
	CHECK(gtk_text_iter_get_offset(&it) == 2);
	CHECK(gtk_text_iter_get_char(&it) == '\n');
	CHECK(gtk_text_iter_starts_line(&it));
	CHECK(gtk_text_iter_ends_line(&it));
	CHECK(gtk_text_buffer_get_iter_at_line(buffer, &it, 2));
	CHECK(gtk_text_iter_get_offset(&it) == 3);
	CHECK(gtk_text_iter_get_char(&it) == 'b');
	gtk_text_buffer_set_text(buffer, "é\nx", -1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 3);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 2);
	CHECK(gtk_text_buffer_get_iter_at_line_offset(buffer, &it, 0, 1));
	CHECK(gtk_text_iter_get_char(&it) == '\n');
	CHECK(gtk_text_iter_get_line_index(&it) == 2);

	/* Modified flag signals. */
	gtk_text_buffer_set_modified(buffer, FALSE);
	CHECK(!gtk_text_buffer_get_modified(buffer));
	int mod_before = c.modified_changed;
	gtk_text_buffer_set_modified(buffer, FALSE);
	CHECK(c.modified_changed == mod_before);
	gtk_text_buffer_set_modified(buffer, TRUE);
	CHECK(gtk_text_buffer_get_modified(buffer));
	CHECK(c.modified_changed == mod_before + 1);

	/* Insert and delete. */
	gtk_text_buffer_set_text(buffer, "hello", -1);
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 2);
	int changed_before = c.changed;
	gtk_text_buffer_insert(buffer, &it, "XYZ", -1);
	CHECK(gtk_text_iter_get_offset(&it) == 5);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 8);
	CHECK(c.changed == changed_before + 1);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "heXYZllo") == 0);
	g_free(text);
	GtkTextIter ds, de;
	gtk_text_buffer_get_iter_at_offset(buffer, &ds, 2);
	gtk_text_buffer_get_iter_at_offset(buffer, &de, 5);
	gtk_text_buffer_delete(buffer, &ds, &de);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 5);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "hello") == 0);
	g_free(text);
	/* Interactive insert/delete honour default_editable. */
	gtk_text_buffer_get_end_iter(buffer, &it);
	CHECK(!gtk_text_buffer_insert_interactive(buffer, &it, "!", 1, FALSE));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 5);
	CHECK(gtk_text_buffer_insert_interactive(buffer, &it, "!", 1, TRUE));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 6);
	gtk_text_buffer_get_iter_at_offset(buffer, &ds, 0);
	gtk_text_buffer_get_iter_at_offset(buffer, &de, 1);
	CHECK(!gtk_text_buffer_delete_interactive(buffer, &ds, &de, FALSE));
	CHECK(gtk_text_buffer_delete_interactive(buffer, &ds, &de, TRUE));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 5);
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 2);
	CHECK(gtk_text_buffer_backspace(buffer, &it, FALSE, TRUE));
	CHECK(gtk_text_iter_get_offset(&it) == 1);

	/* Cursor, selection, insert_at_cursor, delete_selection. */
	gtk_text_buffer_set_text(buffer, "abcdef", -1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 6);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	gtk_text_buffer_select_range(buffer, &start, &end);
	CHECK(gtk_text_buffer_get_has_selection(buffer));
	GtkTextIter s2, e2;
	CHECK(gtk_text_buffer_get_selection_bounds(buffer, &s2, &e2));
	CHECK(gtk_text_iter_get_offset(&s2) == 0);
	CHECK(gtk_text_iter_get_offset(&e2) == 6);
	/* select_range reverse ordering yields ordered bounds. */
	gtk_text_buffer_select_range(buffer, &end, &start);
	CHECK(gtk_text_buffer_get_selection_bounds(buffer, &s2, &e2));
	CHECK(gtk_text_iter_get_offset(&s2) == 0);
	CHECK(gtk_text_iter_get_offset(&e2) == 6);
	/* insert_at_cursor inserts at the insert mark without deleting the
	 * selection (callers delete the selection explicitly). */
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	gtk_text_buffer_place_cursor(buffer, &start);
	CHECK(!gtk_text_buffer_get_has_selection(buffer));
	gtk_text_buffer_insert_at_cursor(buffer, "Z", 1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 7);
	CHECK(!gtk_text_buffer_get_has_selection(buffer));
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "Zabcdef") == 0);
	g_free(text);
	gtk_text_buffer_select_range(buffer, &start, &end);
	CHECK(gtk_text_buffer_delete_selection(buffer, FALSE, TRUE));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 0);
	CHECK(!gtk_text_buffer_delete_selection(buffer, FALSE, TRUE));

	/* Marks. */
	gtk_text_buffer_set_text(buffer, "012345", -1);
	CHECK(g_strcmp0(gtk_text_mark_get_name(gtk_text_buffer_get_insert(buffer)), "insert") == 0);
	CHECK(g_strcmp0(gtk_text_mark_get_name(gtk_text_buffer_get_selection_bound(buffer)),
			"selection_bound") == 0);
	CHECK(gtk_text_buffer_get_mark(buffer, "insert") == gtk_text_buffer_get_insert(buffer));
	GtkTextIter where;
	gtk_text_buffer_get_iter_at_offset(buffer, &where, 3);
	GtkTextMark *mark = gtk_text_buffer_create_mark(buffer, "testmark", &where, FALSE);
	CHECK(mark != NULL);
	CHECK(gtk_text_buffer_get_mark(buffer, "testmark") == mark);
	CHECK(g_strcmp0(gtk_text_mark_get_name(mark), "testmark") == 0);
	CHECK(gtk_text_mark_get_buffer(mark) == buffer);
	CHECK(!gtk_text_mark_get_deleted(mark));
	CHECK(!gtk_text_mark_get_left_gravity(mark));
	gtk_text_mark_set_visible(mark, FALSE);
	CHECK(!gtk_text_mark_get_visible(mark));
	gtk_text_buffer_get_iter_at_mark(buffer, &it, mark);
	CHECK(gtk_text_iter_get_offset(&it) == 3);
	/* Insert before mark shifts it. */
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 1);
	gtk_text_buffer_insert(buffer, &it, "A", 1);
	gtk_text_buffer_get_iter_at_mark(buffer, &it, mark);
	CHECK(gtk_text_iter_get_offset(&it) == 4);
	/* Move mark and delete by name. */
	gtk_text_buffer_get_iter_at_offset(buffer, &where, 5);
	gtk_text_buffer_move_mark_by_name(buffer, "testmark", &where);
	gtk_text_buffer_get_iter_at_mark(buffer, &it, mark);
	CHECK(gtk_text_iter_get_offset(&it) == 5);
	int del_before = c.mark_deleted;
	gtk_text_buffer_delete_mark_by_name(buffer, "testmark");
	CHECK(c.mark_deleted == del_before + 1);
	CHECK(gtk_text_buffer_get_mark(buffer, "testmark") == NULL);
	/* Standalone mark added to buffer. */
	GtkTextMark *standalone = gtk_text_mark_new("stand", TRUE);
	CHECK(standalone != NULL);
	CHECK(gtk_text_mark_get_left_gravity(standalone));
	gtk_text_buffer_get_iter_at_offset(buffer, &where, 2);
	gtk_text_buffer_add_mark(buffer, standalone, &where);
	CHECK(gtk_text_mark_get_buffer(standalone) == buffer);
	CHECK(gtk_text_buffer_get_mark(buffer, "stand") == standalone);
	gtk_text_buffer_delete_mark(buffer, standalone);
	g_object_unref(standalone);
	/* Internal marks cannot be deleted. */
	gtk_text_buffer_delete_mark(buffer, gtk_text_buffer_get_insert(buffer));
	CHECK(gtk_text_buffer_get_insert(buffer) != NULL);
	GtkTextTagTable *table = gtk_text_tag_table_new();
	CHECK(table != NULL);
	CHECK(gtk_text_tag_table_lookup(table, "nope") == NULL);
	CHECK(gtk_text_tag_table_get_size(table) == 0);
	GtkTextBuffer *buffer2 = gtk_text_buffer_new(table);
	CHECK(gtk_text_buffer_get_tag_table(buffer2) == table);
	g_object_unref(buffer2);
	g_object_unref(table);
	g_object_unref(buffer);
}

static void test_text_view(void)
{
	GtkTextBuffer *buffer = gtk_text_buffer_new(NULL);
	gtk_text_buffer_set_text(buffer, "a\nbb\nccc", -1);
	GtkWidget *view = gtk_text_view_new_with_buffer(buffer);
	CHECK(GTK_IS_TEXT_VIEW(view));
	CHECK(g_strcmp0(gtk_widget_get_css_name(view), "textview") == 0);
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)) == buffer);
	CHECK(gtk_text_view_get_editable(GTK_TEXT_VIEW(view)));
	CHECK(gtk_text_view_get_cursor_visible(GTK_TEXT_VIEW(view)));
	CHECK(gtk_text_view_get_wrap_mode(GTK_TEXT_VIEW(view)) == GTK_WRAP_NONE);
	CHECK(gtk_text_view_get_accepts_tab(GTK_TEXT_VIEW(view)));
	CHECK(!gtk_text_view_get_overwrite(GTK_TEXT_VIEW(view)));
	CHECK(gtk_text_view_get_justification(GTK_TEXT_VIEW(view)) == GTK_JUSTIFY_LEFT);
	CHECK(gtk_text_view_get_monospace(GTK_TEXT_VIEW(view)) == FALSE);
	gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
	CHECK(!gtk_text_view_get_editable(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_editable(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
	CHECK(!gtk_text_view_get_cursor_visible(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
	CHECK(gtk_text_view_get_wrap_mode(GTK_TEXT_VIEW(view)) == GTK_WRAP_WORD_CHAR);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_NONE);
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(view), FALSE);
	CHECK(!gtk_text_view_get_accepts_tab(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_overwrite(GTK_TEXT_VIEW(view), TRUE);
	CHECK(gtk_text_view_get_overwrite(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_overwrite(GTK_TEXT_VIEW(view), FALSE);
	gtk_text_view_set_justification(GTK_TEXT_VIEW(view), GTK_JUSTIFY_CENTER);
	CHECK(gtk_text_view_get_justification(GTK_TEXT_VIEW(view)) == GTK_JUSTIFY_CENTER);
	gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 3);
	gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 4);
	gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 5);
	gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 6);
	CHECK(gtk_text_view_get_left_margin(GTK_TEXT_VIEW(view)) == 3);
	CHECK(gtk_text_view_get_right_margin(GTK_TEXT_VIEW(view)) == 4);
	CHECK(gtk_text_view_get_top_margin(GTK_TEXT_VIEW(view)) == 5);
	CHECK(gtk_text_view_get_bottom_margin(GTK_TEXT_VIEW(view)) == 6);
	gtk_text_view_set_pixels_above_lines(GTK_TEXT_VIEW(view), 1);
	gtk_text_view_set_pixels_below_lines(GTK_TEXT_VIEW(view), 2);
	gtk_text_view_set_pixels_inside_wrap(GTK_TEXT_VIEW(view), 3);
	CHECK(gtk_text_view_get_pixels_above_lines(GTK_TEXT_VIEW(view)) == 1);
	CHECK(gtk_text_view_get_pixels_below_lines(GTK_TEXT_VIEW(view)) == 2);
	CHECK(gtk_text_view_get_pixels_inside_wrap(GTK_TEXT_VIEW(view)) == 3);
	gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), TRUE);
	CHECK(gtk_text_view_get_monospace(GTK_TEXT_VIEW(view)));
	CHECK(gtk_widget_has_css_class(view, "monospace"));
	gtk_text_view_set_input_purpose(GTK_TEXT_VIEW(view), GTK_INPUT_PURPOSE_EMAIL);
	gtk_text_view_set_input_hints(GTK_TEXT_VIEW(view), GTK_INPUT_HINT_NO_EMOJI);
	CHECK(gtk_text_view_get_input_purpose(GTK_TEXT_VIEW(view)) == GTK_INPUT_PURPOSE_EMAIL);
	CHECK(gtk_text_view_get_input_hints(GTK_TEXT_VIEW(view)) == GTK_INPUT_HINT_NO_EMOJI);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(view, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(view, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_h >= 48 && nat_h >= 48);
	CHECK(nat_w >= min_w);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_CHAR);
	int wrap_h = 0;
	gtk_widget_measure(view, GTK_ORIENTATION_VERTICAL, 60, &wrap_h, &nat_h, NULL, NULL);
	CHECK(wrap_h >= 48);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_NONE);
	gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), FALSE);

	/* New with another buffer and set_buffer. */
	GtkTextBuffer *buffer2 = gtk_text_buffer_new(NULL);
	GtkWidget *view2 = gtk_text_view_new_with_buffer(buffer2);
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view2)) == buffer2);
	GtkTextBuffer *buffer3 = gtk_text_buffer_new(NULL);
	gtk_text_view_set_buffer(GTK_TEXT_VIEW(view2), buffer3);
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view2)) == buffer3);
	gtk_text_view_set_buffer(GTK_TEXT_VIEW(view2), NULL);
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view2)) != NULL);
	destroy_floating(view2);
	g_object_unref(buffer2);
	g_object_unref(buffer3);

	/* Keyboard editing and focus in a presented window. */
	GtkTextBuffer *kbuf = gtk_text_buffer_new(NULL);
	GtkWidget *kview = gtk_text_view_new_with_buffer(kbuf);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(kview, 320, 160, &surface);
	CHECK(gtk_widget_grab_focus(kview));
	inject_key(surface, 'a');
	inject_key(surface, 'b');
	inject_key(surface, GDK_KEY_Return);
	inject_key(surface, 'c');
	inject_key(surface, 'd');
	GtkTextIter s, e;
	gtk_text_buffer_get_bounds(kbuf, &s, &e);
	char *text = gtk_text_buffer_get_text(kbuf, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "ab\ncd") == 0);
	g_free(text);
	CHECK(gtk_text_buffer_get_char_count(kbuf) == 5);
	inject_key(surface, GDK_KEY_BackSpace);
	gtk_text_buffer_get_bounds(kbuf, &s, &e);
	text = gtk_text_buffer_get_text(kbuf, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "ab\nc") == 0);
	g_free(text);
	inject_key(surface, GDK_KEY_Left);
	inject_key(surface, GDK_KEY_Left);
	inject_key(surface, GDK_KEY_BackSpace);
	gtk_text_buffer_get_bounds(kbuf, &s, &e);
	text = gtk_text_buffer_get_text(kbuf, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "a\nc") == 0);
	g_free(text);
	inject_key(surface, GDK_KEY_Home);
	inject_key(surface, GDK_KEY_Delete);
	gtk_text_buffer_get_bounds(kbuf, &s, &e);
	text = gtk_text_buffer_get_text(kbuf, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "\nc") == 0);
	g_free(text);
	inject_key(surface, GDK_KEY_End);
	inject_key(surface, GDK_KEY_Tab);
	CHECK(gtk_text_buffer_get_char_count(kbuf) == 3);
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(kview), FALSE);
	gtk_text_buffer_place_cursor(kbuf, &s);
	inject_key(surface, GDK_KEY_Tab);
	CHECK(gtk_text_buffer_get_char_count(kbuf) == 3);
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(kview), TRUE);
	CHECK(gtk_widget_grab_focus(kview));
	/* Overwrite mode. */
	gtk_text_buffer_set_text(kbuf, "abc", -1);
	gtk_text_buffer_get_iter_at_offset(kbuf, &s, 1);
	gtk_text_buffer_place_cursor(kbuf, &s);
	gtk_text_view_set_overwrite(GTK_TEXT_VIEW(kview), TRUE);
	inject_key(surface, 'X');
	gtk_text_buffer_get_bounds(kbuf, &s, &e);
	text = gtk_text_buffer_get_text(kbuf, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "aXc") == 0);
	g_free(text);
	gtk_text_view_set_overwrite(GTK_TEXT_VIEW(kview), FALSE);
	/* Read-only view. */
	gtk_text_view_set_editable(GTK_TEXT_VIEW(kview), FALSE);
	inject_key(surface, 'z');
	gtk_text_buffer_get_bounds(kbuf, &s, &e);
	text = gtk_text_buffer_get_text(kbuf, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "aXc") == 0);
	g_free(text);
	gtk_text_view_set_editable(GTK_TEXT_VIEW(kview), TRUE);

	/* Build multi-line buffer and verify scrolling/geometry. */
	GString *many = g_string_new(NULL);
	for (int i = 0; i < 20; i++)
		g_string_append_printf(many, "line %d\n", i);
	gtk_text_buffer_set_text(kbuf, many->str, -1);
	g_string_free(many, TRUE);
	GtkTextIter top;
	gtk_text_buffer_get_start_iter(kbuf, &top);
	gtk_text_buffer_get_end_iter(kbuf, &e);
	gtk_text_buffer_place_cursor(kbuf, &e);
	gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(kview), gtk_text_buffer_get_insert(kbuf));
	double xoff = 0, yoff = 0;
	gtk_text_view_get_visible_offset(GTK_TEXT_VIEW(kview), &xoff, &yoff);
	CHECK(yoff >= 0.0);
	gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(kview), gtk_text_buffer_get_insert(kbuf), 0.0,
				     TRUE, 0.0, 1.0);
	gtk_text_view_get_visible_offset(GTK_TEXT_VIEW(kview), &xoff, &yoff);
	CHECK(yoff > 0.0);
	CHECK(gtk_text_view_place_cursor_onscreen(GTK_TEXT_VIEW(kview)));
	CHECK(gtk_text_view_move_mark_onscreen(GTK_TEXT_VIEW(kview),
					       gtk_text_buffer_get_insert(kbuf)) == FALSE);
	/* Scroll explicitly to the top. */
	gboolean scrolled = gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(kview), &top, 0.0, FALSE,
							 0.0, 0.0);
	CHECK(scrolled);
	gtk_text_view_get_visible_offset(GTK_TEXT_VIEW(kview), &xoff, &yoff);
	CHECK(yoff == 0.0);
	GdkRectangle vis;
	gtk_text_view_get_visible_rect(GTK_TEXT_VIEW(kview), &vis);
	CHECK(vis.x == 0 && vis.y == 0);
	CHECK(vis.width == 320 && vis.height == 160);
	/* Geometry helpers. */
	GdkRectangle loc;
	gtk_text_view_get_iter_location(GTK_TEXT_VIEW(kview), &top, &loc);
	CHECK(loc.y >= 0 && loc.height > 0);
	int ly = 0, lh = 0;
	gtk_text_view_get_line_yrange(GTK_TEXT_VIEW(kview), &top, &ly, &lh);
	CHECK(ly == loc.y && lh > 0);
	GtkTextIter hit;
	int trailing = -1;
	CHECK(gtk_text_view_get_iter_at_location(GTK_TEXT_VIEW(kview), &hit, loc.x + 4, loc.y + 4));
	CHECK(trailing == -1);
	CHECK(gtk_text_view_get_iter_at_position(GTK_TEXT_VIEW(kview), &hit, &trailing, loc.x + 4,
						 loc.y + 4));
	CHECK(trailing == 0);
	GdkRectangle strong = { 0 }, weak = { 0 };
	gtk_text_view_get_cursor_locations(GTK_TEXT_VIEW(kview), &top, &strong, &weak);
	CHECK(strong.width >= 0 && weak.width >= 0);
	int bx = 0, by = 0;
	gtk_text_view_buffer_to_window_coords(GTK_TEXT_VIEW(kview), GTK_TEXT_WINDOW_TEXT, 10, 20,
					      &bx, &by);
	int wx = 0, wy = 0;
	gtk_text_view_window_to_buffer_coords(GTK_TEXT_VIEW(kview), GTK_TEXT_WINDOW_TEXT, bx, by,
					      &wx, &wy);
	CHECK(wx == 10 && wy == 20);
	gtk_text_view_reset_cursor_blink(GTK_TEXT_VIEW(kview));
	/* Mouse click near the top places the cursor at the beginning. */
	float vx = 0, vy = 0, vw = 0, vh = 0;
	widget_bounds_in(kview, window, &vx, &vy, &vw, &vh);
	inject_click(surface, vx + 8, vy + 8);
	CHECK(gtk_text_buffer_get_has_selection(kbuf) == FALSE);
	gtk_window_destroy(GTK_WINDOW(window));
	destroy_floating(view);
	g_object_unref(buffer);
	g_object_unref(kbuf);
}

/* ------------------------------------------------------------------ */
/* GtkPicture                                                          */
/* ------------------------------------------------------------------ */

static void test_picture(void)
{
	guint8 pixels[4 * 2 * 4];
	for (int i = 0; i < 4 * 2; i++) {
		pixels[i * 4 + 0] = 255;
		pixels[i * 4 + 1] = 0;
		pixels[i * 4 + 2] = 0;
		pixels[i * 4 + 3] = 255;
	}
	GdkTexture *texture = gdk_texture_new_from_data(4, 2, 16,
							GDK_MEMORY_R8G8B8A8_PREMULTIPLIED, pixels);
	CHECK(texture != NULL);
	GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(texture));
	CHECK(GTK_IS_PICTURE(pic));
	CHECK(g_strcmp0(gtk_widget_get_css_name(pic), "picture") == 0);
	CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == GDK_PAINTABLE(texture));
	CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) == NULL);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_CONTAIN);
	CHECK(gtk_picture_get_keep_aspect_ratio(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_can_shrink(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_isolate_contents(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_alternative_text(GTK_PICTURE(pic)) == NULL);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(pic, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(pic, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 0 && nat_w >= 4);
	CHECK(min_h == 0 && nat_h >= 2);
	gtk_picture_set_can_shrink(GTK_PICTURE(pic), FALSE);
	CHECK(!gtk_picture_get_can_shrink(GTK_PICTURE(pic)));
	gtk_widget_measure(pic, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == nat_w && nat_w >= 4);
	gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
	CHECK(gtk_picture_get_can_shrink(GTK_PICTURE(pic)));
	gtk_picture_set_isolate_contents(GTK_PICTURE(pic), FALSE);
	CHECK(!gtk_picture_get_isolate_contents(GTK_PICTURE(pic)));
	gtk_picture_set_isolate_contents(GTK_PICTURE(pic), TRUE);
	gtk_picture_set_keep_aspect_ratio(GTK_PICTURE(pic), FALSE);
	CHECK(!gtk_picture_get_keep_aspect_ratio(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_FILL);
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_COVER);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_COVER);
	CHECK(gtk_picture_get_keep_aspect_ratio(GTK_PICTURE(pic)));
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_SCALE_DOWN);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_SCALE_DOWN);
	gtk_picture_set_content_fit(GTK_PICTURE(pic), (GtkContentFit)99);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_SCALE_DOWN);
	gtk_picture_set_isolate_contents(GTK_PICTURE(pic), TRUE);
	CHECK(gtk_picture_get_isolate_contents(GTK_PICTURE(pic)));
	gtk_picture_set_alternative_text(GTK_PICTURE(pic), "red");
	CHECK(g_strcmp0(gtk_picture_get_alternative_text(GTK_PICTURE(pic)), "red") == 0);
	gtk_picture_set_alternative_text(GTK_PICTURE(pic), NULL);
	CHECK(gtk_picture_get_alternative_text(GTK_PICTURE(pic)) == NULL);

	/* File/filename loading. */
	static const guint8 png[] = {
		0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
		0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
		0x08, 0x06, 0x00, 0x00, 0x00, 0x72, 0xb6, 0x0d, 0x24, 0x00, 0x00, 0x00,
		0x07, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xe0, 0x12, 0x91, 0xd3,
		0x9c, 0xba, 0x90, 0xde, 0x00, 0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54,
		0x38, 0x91, 0x62, 0xf4, 0x9f, 0xf9, 0xcf, 0xd6, 0xfc, 0x2a, 0x32, 0x00,
		0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54, 0x8f, 0x2f, 0x6f, 0x66, 0x9f,
		0x79, 0xc6, 0xbe, 0x68, 0xe4, 0x68, 0x00, 0x00, 0x00, 0x06, 0x49, 0x44,
		0x41, 0x54, 0x08, 0x00, 0x40, 0x96, 0x08, 0xe7, 0x48, 0x98, 0xfa, 0x01,
		0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
	};
	char path[] = "/tmp/dtk-picture-XXXXXX";
	int fd = g_mkstemp(path);
	CHECK(fd >= 0);
	if (fd >= 0) {
		CHECK(write(fd, png, sizeof(png)) == (ssize_t)sizeof(png));
		close(fd);
		gtk_picture_set_filename(GTK_PICTURE(pic), path);
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) != NULL);
		CHECK(GDK_IS_TEXTURE(gtk_picture_get_paintable(GTK_PICTURE(pic))));
		GFile *file = gtk_picture_get_file(GTK_PICTURE(pic));
		CHECK(file != NULL);
		char *fpath = g_file_get_path(file);
		CHECK(g_strcmp0(fpath, path) == 0);
		g_free(fpath);
		gtk_picture_set_file(GTK_PICTURE(pic), NULL);
		CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) == NULL);
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == NULL);
		gtk_picture_set_filename(GTK_PICTURE(pic), path);
		gtk_picture_set_paintable(GTK_PICTURE(pic), GDK_PAINTABLE(texture));
		CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) == NULL);
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == GDK_PAINTABLE(texture));
		gtk_picture_set_filename(GTK_PICTURE(pic), "/nonexistent/dtk.png");
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == NULL);
		CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) != NULL);
		gtk_picture_set_filename(GTK_PICTURE(pic), NULL);
		CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) == NULL);
		unlink(path);
	}
	GtkWidget *pic2 = gtk_picture_new_for_file(NULL);
	CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic2)) == NULL);
	destroy_floating(pic2);
	GtkWidget *pic3 = gtk_picture_new();
	gtk_picture_set_paintable(GTK_PICTURE(pic3), GDK_PAINTABLE(texture));
	CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic3)) == GDK_PAINTABLE(texture));
	gtk_picture_set_paintable(GTK_PICTURE(pic3), NULL);
	CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic3)) == NULL);
	gtk_picture_set_resource(GTK_PICTURE(pic3), NULL);
	destroy_floating(pic3);

	/* Content-fit rendering pixel smoke tests. */
	gtk_picture_set_paintable(GTK_PICTURE(pic), GDK_PAINTABLE(texture));
	gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(pic, 100, 100, &surface);
	/* The 4x2 red texture is scaled to 100x50 and centered vertically. */
	guint32 top = pixel_at(surface, 50, 10);
	guint32 mid = pixel_at(surface, 50, 50);
	CHECK(((top >> 16) & 0xff) < 80);
	CHECK(((mid >> 16) & 0xff) > 180);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(texture);
}

/* ------------------------------------------------------------------ */
/* GtkInscription                                                      */
/* ------------------------------------------------------------------ */

static void test_inscription(void)
{
	GtkWidget *ins = gtk_inscription_new("Hello");
	CHECK(GTK_IS_INSCRIPTION(ins));
	CHECK(g_strcmp0(gtk_widget_get_css_name(ins), "label") == 0);
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(ins)), "Hello") == 0);
	CHECK(gtk_inscription_get_min_chars(GTK_INSCRIPTION(ins)) == 3);
	CHECK(gtk_inscription_get_nat_chars(GTK_INSCRIPTION(ins)) == 0);
	CHECK(gtk_inscription_get_min_lines(GTK_INSCRIPTION(ins)) == 1);
	CHECK(gtk_inscription_get_nat_lines(GTK_INSCRIPTION(ins)) == 0);
	CHECK(gtk_inscription_get_xalign(GTK_INSCRIPTION(ins)) == 0.0f);
	CHECK(gtk_inscription_get_yalign(GTK_INSCRIPTION(ins)) == 0.5f);
	CHECK(gtk_inscription_get_text_overflow(GTK_INSCRIPTION(ins)) ==
	      GTK_INSCRIPTION_OVERFLOW_CLIP);
	CHECK(gtk_inscription_get_wrap_mode(GTK_INSCRIPTION(ins)) == PANGO_WRAP_WORD_CHAR);
	CHECK(gtk_inscription_get_markup(GTK_INSCRIPTION(ins)) == NULL);
	CHECK(gtk_inscription_get_attributes(GTK_INSCRIPTION(ins)) == NULL);
	gtk_inscription_set_attributes(GTK_INSCRIPTION(ins), NULL);
	gtk_inscription_set_markup(GTK_INSCRIPTION(ins), "<b>Hi &amp; bye</b>");
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(ins)), "Hi & bye") == 0);
	CHECK(g_strcmp0(gtk_inscription_get_markup(GTK_INSCRIPTION(ins)),
			"<b>Hi &amp; bye</b>") == 0);
	gtk_inscription_set_text(GTK_INSCRIPTION(ins), "Plain");
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(ins)), "Plain") == 0);
	CHECK(gtk_inscription_get_markup(GTK_INSCRIPTION(ins)) == NULL);
	gtk_inscription_set_text_overflow(GTK_INSCRIPTION(ins),
					  GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END);
	CHECK(gtk_inscription_get_text_overflow(GTK_INSCRIPTION(ins)) ==
	      GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END);
	gtk_inscription_set_wrap_mode(GTK_INSCRIPTION(ins), PANGO_WRAP_CHAR);
	CHECK(gtk_inscription_get_wrap_mode(GTK_INSCRIPTION(ins)) == PANGO_WRAP_CHAR);
	gtk_inscription_set_min_chars(GTK_INSCRIPTION(ins), 2);
	gtk_inscription_set_nat_chars(GTK_INSCRIPTION(ins), 6);
	gtk_inscription_set_min_lines(GTK_INSCRIPTION(ins), 2);
	gtk_inscription_set_nat_lines(GTK_INSCRIPTION(ins), 3);
	gtk_inscription_set_xalign(GTK_INSCRIPTION(ins), 0.5f);
	gtk_inscription_set_yalign(GTK_INSCRIPTION(ins), 1.0f);
	CHECK(gtk_inscription_get_min_chars(GTK_INSCRIPTION(ins)) == 2);
	CHECK(gtk_inscription_get_nat_chars(GTK_INSCRIPTION(ins)) == 6);
	CHECK(gtk_inscription_get_min_lines(GTK_INSCRIPTION(ins)) == 2);
	CHECK(gtk_inscription_get_nat_lines(GTK_INSCRIPTION(ins)) == 3);
	CHECK(gtk_inscription_get_xalign(GTK_INSCRIPTION(ins)) == 0.5f);
	CHECK(gtk_inscription_get_yalign(GTK_INSCRIPTION(ins)) == 1.0f);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(ins, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(ins, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	/* min/nat chars use the measured digit advance (9px) and line
	 * height (18px) of the resolved 15px CSS font. */
	CHECK(min_w == 18 && nat_w == 54);
	CHECK(min_h == 36 && nat_h == 54);
	/* Zero hints request zero size. */
	gtk_inscription_set_min_chars(GTK_INSCRIPTION(ins), 0);
	gtk_inscription_set_nat_chars(GTK_INSCRIPTION(ins), 0);
	gtk_inscription_set_min_lines(GTK_INSCRIPTION(ins), 0);
	gtk_inscription_set_nat_lines(GTK_INSCRIPTION(ins), 0);
	gtk_widget_measure(ins, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 0 && nat_w == 0);
	gtk_inscription_set_min_chars(GTK_INSCRIPTION(ins), 3);
	gtk_inscription_set_min_lines(GTK_INSCRIPTION(ins), 1);
	gtk_inscription_set_text(GTK_INSCRIPTION(ins), "A very long inscription text");
	for (int overflow = GTK_INSCRIPTION_OVERFLOW_CLIP;
	     overflow <= GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END; overflow++) {
		gtk_inscription_set_text_overflow(GTK_INSCRIPTION(ins), overflow);
		gtk_widget_set_size_request(ins, 48, 16);
		GdkSurface *surface = NULL;
		GtkWidget *window = present_window(ins, 48, 16, &surface);
		sync_display();
		gtk_window_destroy(GTK_WINDOW(window));
		ins = gtk_inscription_new("A very long inscription text");
		gtk_inscription_set_text_overflow(GTK_INSCRIPTION(ins), overflow);
	}
	destroy_floating(ins);
}

/* ------------------------------------------------------------------ */
/* GtkLevelBar                                                         */
/* ------------------------------------------------------------------ */

static void test_level_bar(void)
{
	GtkWidget *bar = gtk_level_bar_new();
	CHECK(GTK_IS_LEVEL_BAR(bar));
	CHECK(g_strcmp0(gtk_widget_get_css_name(bar), "levelbar") == 0);
	CHECK(gtk_level_bar_get_mode(GTK_LEVEL_BAR(bar)) == GTK_LEVEL_BAR_MODE_CONTINUOUS);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == 0.0);
	CHECK(gtk_level_bar_get_min_value(GTK_LEVEL_BAR(bar)) == 0.0);
	CHECK(gtk_level_bar_get_max_value(GTK_LEVEL_BAR(bar)) == 1.0);
	CHECK(!gtk_level_bar_get_inverted(GTK_LEVEL_BAR(bar)));
	double val = -1;
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW, &val));
	CHECK(fabs(val - 0.25) < 1e-9);
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_HIGH,
					     &val));
	CHECK(fabs(val - 0.75) < 1e-9);
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_FULL, &val));
	CHECK(fabs(val - 1.0) < 1e-9);
	gtk_level_bar_add_offset_value(GTK_LEVEL_BAR(bar), "custom", 0.6);
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), "custom", &val));
	CHECK(fabs(val - 0.6) < 1e-9);
	gtk_level_bar_remove_offset_value(GTK_LEVEL_BAR(bar), "custom");
	CHECK(!gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), "custom", NULL));
	gtk_level_bar_remove_offset_value(GTK_LEVEL_BAR(bar), NULL);
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW,
					     NULL));
	gtk_level_bar_remove_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW);
	CHECK(!gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW,
					      NULL));
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 0.5);
	CHECK(fabs(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) - 0.5) < 1e-9);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 2.0);
	CHECK(fabs(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) - 2.0) < 1e-9);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), -1.0);
	CHECK(fabs(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) + 1.0) < 1e-9);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 0.5);
	gtk_level_bar_set_mode(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_MODE_DISCRETE);
	CHECK(gtk_level_bar_get_mode(GTK_LEVEL_BAR(bar)) == GTK_LEVEL_BAR_MODE_DISCRETE);
	CHECK(gtk_widget_has_css_class(bar, "discrete"));
	gtk_level_bar_set_inverted(GTK_LEVEL_BAR(bar), TRUE);
	CHECK(gtk_level_bar_get_inverted(GTK_LEVEL_BAR(bar)));
	gtk_level_bar_set_inverted(GTK_LEVEL_BAR(bar), FALSE);
	gtk_level_bar_set_min_value(GTK_LEVEL_BAR(bar), 0.5);
	CHECK(gtk_level_bar_get_min_value(GTK_LEVEL_BAR(bar)) == 0.5);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) >= 0.5);
	gtk_level_bar_set_max_value(GTK_LEVEL_BAR(bar), 2.0);
	CHECK(gtk_level_bar_get_max_value(GTK_LEVEL_BAR(bar)) == 2.0);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 1.25);
	CHECK(fabs(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) - 1.25) < 1e-9);
	GtkWidget *bar2 = gtk_level_bar_new_for_interval(10.0, 20.0);
	CHECK(gtk_level_bar_get_min_value(GTK_LEVEL_BAR(bar2)) == 10.0);
	CHECK(gtk_level_bar_get_max_value(GTK_LEVEL_BAR(bar2)) == 20.0);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar2), 15.0);
	CHECK(fabs(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar2)) - 15.0) < 1e-9);
	destroy_floating(bar2);

	/* Pixel check: filled section uses the accent color, empty stays dark. */
	gtk_level_bar_set_mode(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_MODE_CONTINUOUS);
	gtk_level_bar_set_min_value(GTK_LEVEL_BAR(bar), 0.0);
	gtk_level_bar_set_max_value(GTK_LEVEL_BAR(bar), 1.0);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 0.5);
	gtk_level_bar_set_inverted(GTK_LEVEL_BAR(bar), FALSE);
	gtk_widget_set_size_request(bar, 100, 12);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(bar, 100, 12, &surface);
	guint32 filled = pixel_at(surface, 10, 6);
	guint32 empty = pixel_at(surface, 90, 6);
	CHECK(((filled >> 24) & 0xff) > 200);
	CHECK(((filled >> 0) & 0xff) > 150);
	CHECK(((empty >> 0) & 0xff) < 100);
	gtk_window_destroy(GTK_WINDOW(window));

	GtkWidget *bar3 = gtk_level_bar_new();
	gtk_widget_set_size_request(bar3, 100, 12);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar3), 0.5);
	gtk_level_bar_set_inverted(GTK_LEVEL_BAR(bar3), TRUE);
	surface = NULL;
	window = present_window(bar3, 100, 12, &surface);
	guint32 left = pixel_at(surface, 10, 6);
	guint32 right = pixel_at(surface, 90, 6);
	CHECK(((left >> 0) & 0xff) < 100);
	CHECK(((right >> 0) & 0xff) > 150);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* GtkActionBar                                                        */
/* ------------------------------------------------------------------ */

static void test_action_bar(void)
{
	GtkWidget *bar = gtk_action_bar_new();
	CHECK(GTK_IS_ACTION_BAR(bar));
	CHECK(g_strcmp0(gtk_widget_get_css_name(bar), "actionbar") == 0);
	CHECK(gtk_action_bar_get_revealed(GTK_ACTION_BAR(bar)));
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == NULL);
	GtkWidget *start = gtk_button_new_with_label("S");
	GtkWidget *end = gtk_button_new_with_label("E");
	GtkWidget *center = gtk_label_new("C");
	gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), start);
	gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), end);
	gtk_action_bar_set_center_widget(GTK_ACTION_BAR(bar), center);
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == center);
	CHECK(gtk_action_bar_get_child(GTK_ACTION_BAR(bar)) == center);
	gtk_action_bar_set_child(GTK_ACTION_BAR(bar), center);
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == center);
	GtkWidget *start2 = gtk_label_new("S2");
	g_object_ref_sink(start2);
	gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), start2);
	gtk_action_bar_remove(GTK_ACTION_BAR(bar), start2);
	CHECK(gtk_widget_get_parent(start2) == NULL);
	g_object_unref(start2);
	g_object_ref_sink(center);
	gtk_action_bar_remove(GTK_ACTION_BAR(bar), center);
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == NULL);
	CHECK(gtk_widget_get_parent(center) == NULL);
	g_object_unref(center);
	center = gtk_label_new("C");
	gtk_action_bar_set_center_widget(GTK_ACTION_BAR(bar), center);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(bar, 300, 80, &surface);
	float sx = 0, sy = 0, sw = 0, sh = 0;
	float cx = 0, cy = 0, cw = 0, ch = 0;
	float ex = 0, ey = 0, ew = 0, eh = 0;
	widget_bounds_in(start, window, &sx, &sy, &sw, &sh);
	widget_bounds_in(center, window, &cx, &cy, &cw, &ch);
	widget_bounds_in(end, window, &ex, &ey, &ew, &eh);
	CHECK(sw > 0 && sh > 0 && cw > 0 && ch > 0 && ew > 0 && eh > 0);
	CHECK(sx < cx);
	CHECK(cx + cw <= ex + 1.0f);
	CHECK(fabsf((cx + cw * 0.5f) - 150.0f) < 20.0f);
	CHECK(ex + ew <= 300.0f && sx >= 0.0f);
	CHECK(fabsl(sy - ey) < 2.0f || fabsl((sy + sh * 0.5f) - (ey + eh * 0.5f)) < 10.0f);
	gtk_action_bar_set_revealed(GTK_ACTION_BAR(bar), FALSE);
	CHECK(!gtk_action_bar_get_revealed(GTK_ACTION_BAR(bar)));
	run_main_loop_ms(320);
	gtk_action_bar_set_revealed(GTK_ACTION_BAR(bar), TRUE);
	CHECK(gtk_action_bar_get_revealed(GTK_ACTION_BAR(bar)));
	run_main_loop_ms(260);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* GtkWindowHandle                                                     */
/* ------------------------------------------------------------------ */

static void test_window_handle(void)
{
	GtkWidget *handle = gtk_window_handle_new();
	CHECK(GTK_IS_WINDOW_HANDLE(handle));
	CHECK(g_strcmp0(gtk_widget_get_css_name(handle), "windowhandle") == 0);
	CHECK(gtk_window_handle_get_child(GTK_WINDOW_HANDLE(handle)) == NULL);
	GtkWidget *label = gtk_label_new("Drag me");
	gtk_window_handle_set_child(GTK_WINDOW_HANDLE(handle), label);
	CHECK(gtk_window_handle_get_child(GTK_WINDOW_HANDLE(handle)) == label);
	CHECK(gtk_widget_get_parent(label) == handle);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(handle, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(handle, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 59 && nat_w == 59 && min_h == 18 && nat_h == 18);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(handle, 200, 40, &surface);
	float lx = 0, ly = 0, lw = 0, lh = 0;
	widget_bounds_in(label, window, &lx, &ly, &lw, &lh);
	CHECK(lw > 0 && lh > 0);
	/* Drag gesture invokes begin_move without crashing (headless no-op). */
	gdk_headless_inject_pointer_motion(surface, 50, 20);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_motion(surface, 80, 24);
	gdk_headless_inject_pointer_motion(surface, 120, 30);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	gtk_window_destroy(GTK_WINDOW(window));
	GtkWidget *handle2 = gtk_window_handle_new();
	GtkWidget *label2 = gtk_label_new("x");
	g_object_ref_sink(label2);
	gtk_window_handle_set_child(GTK_WINDOW_HANDLE(handle2), label2);
	gtk_window_handle_set_child(GTK_WINDOW_HANDLE(handle2), NULL);
	CHECK(gtk_window_handle_get_child(GTK_WINDOW_HANDLE(handle2)) == NULL);
	CHECK(gtk_widget_get_parent(label2) == NULL);
	g_object_unref(label2);
	destroy_floating(handle2);
}

/* ------------------------------------------------------------------ */
/* GtkWindowControls                                                   */
/* ------------------------------------------------------------------ */

static GtkWidget *find_class(GtkWidget *root, const char *cls)
{
	if (!root)
		return NULL;
	if (gtk_widget_has_css_class(root, cls))
		return root;
	for (GtkWidget *c = gtk_widget_get_first_child(root); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *found = find_class(c, cls);
		if (found)
			return found;
	}
	return NULL;
}

static void test_window_controls(void)
{
	GtkWidget *controls = gtk_window_controls_new(GTK_PACK_END);
	CHECK(GTK_IS_WINDOW_CONTROLS(controls));
	CHECK(g_strcmp0(gtk_widget_get_css_name(controls), "windowcontrols") == 0);
	CHECK(gtk_window_controls_get_side(GTK_WINDOW_CONTROLS(controls)) == GTK_PACK_END);
	CHECK(gtk_window_controls_get_decoration_layout(GTK_WINDOW_CONTROLS(controls)) == NULL);
	CHECK(!gtk_window_controls_get_use_native_controls(GTK_WINDOW_CONTROLS(controls)));
	gtk_window_controls_set_use_native_controls(GTK_WINDOW_CONTROLS(controls), TRUE);
	CHECK(gtk_window_controls_get_use_native_controls(GTK_WINDOW_CONTROLS(controls)));
	CHECK(gtk_widget_has_css_class(controls, "end"));
	CHECK(gtk_widget_has_css_class(controls, "empty"));
	CHECK(gtk_window_controls_get_empty(GTK_WINDOW_CONTROLS(controls)));
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_START);
	CHECK(gtk_window_controls_get_side(GTK_WINDOW_CONTROLS(controls)) == GTK_PACK_START);
	CHECK(gtk_widget_has_css_class(controls, "start"));
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_END);

	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(controls, 200, 40, &surface);
	CHECK(!gtk_window_controls_get_empty(GTK_WINDOW_CONTROLS(controls)));
	gtk_widget_measure(controls, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(controls, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	/* Default layout is close-only on the end side: 34px control, no padding. */
	CHECK(min_w == 34 && nat_w == 34);
	CHECK(min_h == 34 && nat_h == 34);
	gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(controls),
						  "minimize,maximize,close");
	CHECK(g_strcmp0(gtk_window_controls_get_decoration_layout(GTK_WINDOW_CONTROLS(controls)),
			"minimize,maximize,close") == 0);
	gtk_widget_measure(controls, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 108 && nat_w == 108);

	/* Controls are real GtkButtons with symbolic GtkImages, tooltips and
	 * window action names. */
	GtkWidget *min_btn = find_class(controls, "minimize");
	GtkWidget *max_btn = find_class(controls, "maximize");
	GtkWidget *close_btn = find_class(controls, "close");
	CHECK(GTK_IS_BUTTON(min_btn) && GTK_IS_BUTTON(max_btn) &&
	      GTK_IS_BUTTON(close_btn));
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(min_btn)),
			"window-minimize-symbolic") == 0);
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(max_btn)),
			"window-maximize-symbolic") == 0);
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(close_btn)),
			"window-close-symbolic") == 0);
	CHECK(GTK_IS_IMAGE(gtk_button_get_child(GTK_BUTTON(close_btn))));
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(close_btn), "Close") == 0);
	CHECK(g_strcmp0(gtk_actionable_get_action_name(GTK_ACTIONABLE(close_btn)),
			"window.close") == 0);
	CHECK(g_strcmp0(gtk_actionable_get_action_name(GTK_ACTIONABLE(max_btn)),
			"window.toggle-maximized") == 0);
	CHECK(gtk_widget_get_accessible_role(close_btn) == GTK_ACCESSIBLE_ROLE_BUTTON);

	float cx = 0, cy = 0, cw = 0, ch = 0;
	widget_bounds_in(controls, window, &cx, &cy, &cw, &ch);
	/* Hovering a control gives it the PRELIGHT state. */
	gdk_headless_inject_pointer_motion(surface, 5, 35);
	sync_display();
	gdk_headless_inject_pointer_motion(surface, cx + 91, cy + 17);
	sync_display();
	CHECK((gtk_widget_get_state_flags(close_btn) & GTK_STATE_FLAG_PRELIGHT) != 0);
	CHECK((gtk_widget_get_state_flags(min_btn) & GTK_STATE_FLAG_PRELIGHT) == 0);

	/* Clicking minimize/maximize does not destroy the window; maximize
	 * switches to the restore icon and back. */
	inject_click(surface, cx + 17, cy + 17);
	sync_display();
	inject_click(surface, cx + 34 + 3 + 17, cy + 17);
	sync_display();
	CHECK(gtk_window_is_maximized(GTK_WINDOW(window)));
	max_btn = find_class(controls, "maximize");
	CHECK(max_btn != NULL);
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(max_btn)),
			"window-restore-symbolic") == 0);
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(max_btn), "Restore") == 0);
	inject_click(surface, cx + 34 + 3 + 17, cy + 17);
	sync_display();
	CHECK(!gtk_window_is_maximized(GTK_WINDOW(window)));
	max_btn = find_class(controls, "maximize");
	CHECK(max_btn != NULL);
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(max_btn)),
			"window-maximize-symbolic") == 0);
	/* Switch side so layout parsing selects no controls. */
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_START);
	gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(controls),
						  ":minimize,maximize,close");
	CHECK(gtk_window_controls_get_empty(GTK_WINDOW_CONTROLS(controls)));
	gtk_widget_measure(controls, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w <= 4);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Close button destroys a non-hiding window. */
	GtkWidget *controls2 = gtk_window_controls_new(GTK_PACK_START);
	gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(controls2), "close:");
	surface = NULL;
	GtkWidget *window2 = present_window(controls2, 120, 40, &surface);
	gpointer weak = window2;
	g_object_add_weak_pointer(G_OBJECT(window2), &weak);
	float x2 = 0, y2 = 0, w2 = 0, h2 = 0;
	widget_bounds_in(controls2, window2, &x2, &y2, &w2, &h2);
	/* Close destroys the window on release inside the button. */
	gdk_headless_inject_pointer_motion(surface, x2 + 2 + 17, y2 + 2 + 17);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(weak == NULL);
}

/* ------------------------------------------------------------------ */
/* GtkHeaderBar                                                        */
/* ------------------------------------------------------------------ */

static void test_header_bar(void)
{
	GtkWidget *bar = gtk_header_bar_new();
	CHECK(GTK_IS_HEADER_BAR(bar));
	CHECK(g_strcmp0(gtk_widget_get_css_name(bar), "headerbar") == 0);
	CHECK(gtk_header_bar_get_title_widget(GTK_HEADER_BAR(bar)) == NULL);
	CHECK(gtk_header_bar_get_show_title_buttons(GTK_HEADER_BAR(bar)));
	CHECK(gtk_header_bar_get_decoration_layout(GTK_HEADER_BAR(bar)) == NULL);
	CHECK(!gtk_header_bar_get_use_native_controls(GTK_HEADER_BAR(bar)));
	gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(bar), FALSE);
	CHECK(!gtk_header_bar_get_show_title_buttons(GTK_HEADER_BAR(bar)));
	gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(bar), ":close");
	CHECK(g_strcmp0(gtk_header_bar_get_decoration_layout(GTK_HEADER_BAR(bar)), ":close") == 0);
	gtk_header_bar_set_use_native_controls(GTK_HEADER_BAR(bar), TRUE);
	CHECK(gtk_header_bar_get_use_native_controls(GTK_HEADER_BAR(bar)));
	GtkWidget *title = gtk_label_new("Title");
	GtkWidget *start = gtk_label_new("Start");
	GtkWidget *end = gtk_label_new("End");
	gtk_header_bar_set_title_widget(GTK_HEADER_BAR(bar), title);
	CHECK(gtk_header_bar_get_title_widget(GTK_HEADER_BAR(bar)) == title);
	gtk_header_bar_pack_start(GTK_HEADER_BAR(bar), start);
	gtk_header_bar_pack_end(GTK_HEADER_BAR(bar), end);
	GtkWidget *extra = gtk_label_new("Extra");
	g_object_ref_sink(extra);
	gtk_header_bar_pack_start(GTK_HEADER_BAR(bar), extra);
	gtk_header_bar_remove(GTK_HEADER_BAR(bar), extra);
	CHECK(gtk_widget_get_parent(extra) == NULL);
	g_object_unref(extra);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(bar, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(bar, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_h >= 40 && nat_h >= 40);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(bar, 300, 80, &surface);
	float tx = 0, ty = 0, tw = 0, th = 0;
	float sx = 0, sy = 0, sw = 0, sh = 0;
	float ex = 0, ey = 0, ew = 0, eh = 0;
	widget_bounds_in(title, window, &tx, &ty, &tw, &th);
	widget_bounds_in(start, window, &sx, &sy, &sw, &sh);
	widget_bounds_in(end, window, &ex, &ey, &ew, &eh);
	CHECK(sx < tx && tx < ex);
	CHECK(fabsf((tx + tw * 0.5f) - 150.0f) < 20.0f);
	CHECK(sy >= 0 && ty >= 0 && ey >= 0);
	/* Removing title widget restores fallback window title. */
	gtk_window_set_title(GTK_WINDOW(window), "Fallback Title");
	gtk_header_bar_set_title_widget(GTK_HEADER_BAR(bar), NULL);
	CHECK(gtk_header_bar_get_title_widget(GTK_HEADER_BAR(bar)) == NULL);
	sync_display();
	g_object_ref_sink(end);
	gtk_header_bar_remove(GTK_HEADER_BAR(bar), end);
	CHECK(gtk_widget_get_parent(end) == NULL);
	g_object_unref(end);
	gtk_window_destroy(GTK_WINDOW(window));

	/* GtkHeaderBar creates window controls for show-title-buttons and
	 * decoration-layout like upstream GTK. */
	GtkHeaderBar *bar2 = GTK_HEADER_BAR(gtk_header_bar_new());
	GtkWidget *window2 = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window2), GTK_WIDGET(bar2));
	gtk_window_set_default_size(GTK_WINDOW(window2), 320, 80);
	gtk_window_present(GTK_WINDOW(window2));
	sync_display();
	CHECK(find_class(GTK_WIDGET(bar2), "close") != NULL);
	CHECK(gtk_widget_is_visible(find_class(GTK_WIDGET(bar2), "close")));
	gtk_header_bar_set_show_title_buttons(bar2, FALSE);
	CHECK(!gtk_widget_is_visible(find_class(GTK_WIDGET(bar2), "close")));
	gtk_header_bar_set_show_title_buttons(bar2, TRUE);
	gtk_header_bar_set_decoration_layout(bar2, "minimize,maximize,close:");
	sync_display();
	CHECK(find_class(GTK_WIDGET(bar2), "minimize") != NULL);
	CHECK(find_class(GTK_WIDGET(bar2), "maximize") != NULL);
	CHECK(find_class(GTK_WIDGET(bar2), "close") != NULL);
	gtk_header_bar_set_decoration_layout(bar2, ":minimize,maximize,close");
	sync_display();
	CHECK(find_class(GTK_WIDGET(bar2), "minimize") != NULL);
	CHECK(gtk_widget_is_visible(find_class(GTK_WIDGET(bar2), "minimize")));
	gtk_window_destroy(GTK_WINDOW(window2));
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_spin_button();
	test_search_entry();
	test_string_list();
	test_drop_down();
	test_combo_box_text();
	test_text_buffer();
	test_text_view();
	test_picture();
	test_inscription();
	test_level_bar();
	test_action_bar();
	test_window_handle();
	test_window_controls();
	test_header_bar();
	if (failures) {
		fprintf(stderr, "test-input-widgets: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-input-widgets: all checks passed\n");
	return 0;
}
