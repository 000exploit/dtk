/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Unit tests for the extended DTK widget pack: GtkAdjustment, GtkEntry,
 * GtkToggleButton, GtkCheckButton, GtkSwitch, GtkRange/GtkScale,
 * GtkProgressBar, GtkSpinner, GtkSeparator, GtkScrolledWindow, GtkListBox and
 * internal keyboard/focus dispatch. */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"
#include "gtk-keyboard-private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gtk-private.h"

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

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static guint32 hash_surface(GdkSurface *surface, int *non_bg)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	guint32 hash = 2166136261u;
	int count = 0;
	for (int y = 0; y < h; y++) {
		const guint32 *row = (const guint32 *)(const void *)(pixels + (gsize)y * stride);
		for (int x = 0; x < w; x++) {
			guint32 p = row[x];
			for (int b = 0; b < 4; b++) {
				hash ^= (p >> (b * 8)) & 0xff;
				hash *= 16777619u;
			}
			if (p != 0xff242424u)
				count++;
		}
	}
	if (non_bg)
		*non_bg = count;
	return hash;
}

static guint32 pixel_window(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static GdkDisplay *present_window(GtkWidget *window, GdkSurface **out_surface)
{
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	if (out_surface)
		*out_surface = surface;
	return display;
}

static gboolean send_key_state(GtkWindow *window, GdkDisplay *display, GdkSurface *surface,
			       guint keyval, gboolean press, GdkModifierType state)
{
	GdkEvent *event = dtk_gdk_event_new_key(display, press, surface, keyval, state);
	gboolean handled = dtk_keyboard_handle_key(window, event);
	gdk_event_unref(event);
	return handled;
}

static gboolean send_key(GtkWindow *window, GdkDisplay *display, GdkSurface *surface,
			 guint keyval, gboolean press)
{
	return send_key_state(window, display, surface, keyval, press, 0);
}

static void click_widget(GtkWidget *window, GdkDisplay *display, GdkSurface *surface,
			 GtkWidget *widget)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, window, &b)) {
		fprintf(stderr, "FAIL click_widget compute_bounds\n");
		failures++;
		return;
	}
	double x = b.origin.x + b.size.width / 2.0;
	double y = b.origin.y + b.size.height / 2.0;
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
}

static gboolean quit_main_loop(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void run_main_loop_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_main_loop, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

/* ------------------------------------------------------------------ */

static int adj_changed;
static int adj_value_changed;
static void on_adj_changed(GtkAdjustment *adj, gpointer data)
{
	(void)adj;
	(void)data;
	adj_changed++;
}
static void on_adj_value_changed(GtkAdjustment *adj, gpointer data)
{
	(void)adj;
	(void)data;
	adj_value_changed++;
}

static void test_adjustment(void)
{
	adj_changed = 0;
	adj_value_changed = 0;
	GtkAdjustment *adj = gtk_adjustment_new(50, 0, 100, 5, 20, 10);
	CHECK(adj != NULL);
	CHECK(!g_object_is_floating(adj));
	CHECK(gtk_adjustment_get_lower(adj) == 0.0);
	CHECK(gtk_adjustment_get_upper(adj) == 100.0);
	CHECK(gtk_adjustment_get_value(adj) == 50.0);
	CHECK(gtk_adjustment_get_step_increment(adj) == 5.0);
	CHECK(gtk_adjustment_get_page_increment(adj) == 20.0);
	CHECK(gtk_adjustment_get_page_size(adj) == 10.0);
	CHECK(gtk_adjustment_get_minimum_increment(adj) == 5.0);
	g_signal_connect(adj, "changed", G_CALLBACK(on_adj_changed), NULL);
	g_signal_connect(adj, "value-changed", G_CALLBACK(on_adj_value_changed), NULL);

	gtk_adjustment_set_value(adj, 200);
	CHECK(gtk_adjustment_get_value(adj) == 90.0);
	CHECK(adj_value_changed == 1);
	gtk_adjustment_set_value(adj, -5);
	CHECK(gtk_adjustment_get_value(adj) == 0.0);
	CHECK(adj_value_changed == 2);
	gtk_adjustment_set_value(adj, 50);
	CHECK(adj_value_changed == 3);
	gtk_adjustment_set_value(adj, 50);
	CHECK(adj_value_changed == 3);

	gtk_adjustment_set_lower(adj, 60);
	CHECK(gtk_adjustment_get_lower(adj) == 60.0);
	CHECK(gtk_adjustment_get_value(adj) == 60.0);
	CHECK(adj_changed == 1);
	CHECK(adj_value_changed == 4);
	gtk_adjustment_set_lower(adj, 0);

	double d = 0;
	g_object_set(adj, "step-increment", 2.0, NULL);
	g_object_get(adj, "step-increment", &d, NULL);
	CHECK(d == 2.0);
	CHECK(adj_changed >= 2);

	int changed_before = adj_changed;
	int value_before = adj_value_changed;
	gtk_adjustment_configure(adj, 25, 0, 100, 5, 10, 20);
	CHECK(gtk_adjustment_get_value(adj) == 25.0);
	CHECK(gtk_adjustment_get_step_increment(adj) == 5.0);
	CHECK(gtk_adjustment_get_page_size(adj) == 20.0);
	CHECK(adj_changed == changed_before + 1);
	CHECK(adj_value_changed == value_before + 1);

	value_before = adj_value_changed;
	gtk_adjustment_clamp_page(adj, 70, 90);
	CHECK(gtk_adjustment_get_value(adj) == 70.0);
	CHECK(adj_value_changed == value_before + 1);
	gtk_adjustment_clamp_page(adj, 10, 30);
	CHECK(gtk_adjustment_get_value(adj) == 10.0);
	g_object_unref(adj);
}

/* ------------------------------------------------------------------ */

static int entry_changed;
static int entry_activated;
static void on_entry_changed(GtkEntry *entry, gpointer data)
{
	(void)entry;
	(void)data;
	entry_changed++;
}
static void on_entry_activate(GtkEntry *entry, gpointer data)
{
	(void)entry;
	(void)data;
	entry_activated++;
}

static void test_entry(void)
{
	entry_changed = 0;
	entry_activated = 0;
	GtkWidget *floating = gtk_entry_new();
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 80);
	GtkWidget *entry = gtk_entry_new();
	gtk_window_set_child(GTK_WINDOW(window), entry);
	g_signal_connect(entry, "changed", G_CALLBACK(on_entry_changed), NULL);
	g_signal_connect(entry, "activate", G_CALLBACK(on_entry_activate), NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(entry), "entry") == 0);
	CHECK(gtk_widget_get_can_focus(entry));
	CHECK(gtk_widget_get_focusable(entry));
	CHECK(GTK_IS_EDITABLE(entry));
	CHECK(GTK_EDITABLE(entry) != NULL);

	gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Type here");
	CHECK(g_strcmp0(gtk_entry_get_placeholder_text(GTK_ENTRY(entry)), "Type here") == 0);
	gtk_entry_set_alignment(GTK_ENTRY(entry), 0.5f);
	CHECK(gtk_entry_get_alignment(GTK_ENTRY(entry)) > 0.49f);
	CHECK(gtk_entry_get_alignment(GTK_ENTRY(entry)) < 0.51f);
	CHECK(gtk_entry_get_visibility(GTK_ENTRY(entry)));
	CHECK(gtk_entry_get_editable(GTK_ENTRY(entry)));
	CHECK(gtk_entry_get_has_frame(GTK_ENTRY(entry)));

	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int min_w = 0, min_h = 0;
	gtk_widget_measure(entry, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	gtk_widget_measure(entry, GTK_ORIENTATION_VERTICAL, -1, &min_h, NULL, NULL, NULL);
	CHECK(min_w > 0 && min_h > 0);
	CHECK(gtk_widget_get_width(entry) == 240 && gtk_widget_get_height(entry) == 80);

	click_widget(window, display, surface, entry);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == entry);
	CHECK(gtk_widget_has_focus(entry));
	CHECK((gtk_widget_get_state_flags(entry) & GTK_STATE_FLAG_FOCUSED) != 0);

	CHECK(send_key(GTK_WINDOW(window), display, surface, 'h', TRUE));
	CHECK(send_key(GTK_WINDOW(window), display, surface, 'i', TRUE));
	CHECK(send_key(GTK_WINDOW(window), display, surface, '!', TRUE));
	gdk_display_sync(display);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "hi!") == 0);
	CHECK(entry_changed == 3);
	CHECK(gtk_entry_get_text_length(GTK_ENTRY(entry)) == 3);

	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Left, TRUE);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_BackSpace, TRUE);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "h!") == 0);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Home, TRUE);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Delete, TRUE);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "!") == 0);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_End, TRUE);
	send_key(GTK_WINDOW(window), display, surface, 'x', TRUE);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "!x") == 0);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE);
	CHECK(entry_activated == 1);

	/* Ctrl+A + Backspace clears the text. */
	send_key_state(GTK_WINDOW(window), display, surface, 'a', TRUE, GDK_CONTROL_MASK);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_BackSpace, TRUE);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "") == 0);

	/* GtkEditable interface helpers. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "abc");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abc") == 0);
	int pos = 1;
	gtk_editable_insert_text(GTK_EDITABLE(entry), "XY", 2, &pos);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "aXYbc") == 0);
	gtk_editable_delete_text(GTK_EDITABLE(entry), 0, 1);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "XYbc") == 0);
	gtk_editable_select_region(GTK_EDITABLE(entry), 1, 3);
	int s = 0, e = 0;
	CHECK(gtk_editable_get_selection_bounds(GTK_EDITABLE(entry), &s, &e));
	CHECK(s == 1 && e == 3);
	gtk_editable_set_position(GTK_EDITABLE(entry), 2);
	CHECK(gtk_editable_get_position(GTK_EDITABLE(entry)) == 2);
	char *chars = gtk_editable_get_chars(GTK_EDITABLE(entry), 1, 3);
	CHECK(chars && strcmp(chars, "Yb") == 0);
	g_free(chars);
	gtk_editable_set_editable(GTK_EDITABLE(entry), FALSE);
	CHECK(!gtk_entry_get_editable(GTK_ENTRY(entry)));
	CHECK(!gtk_editable_get_editable(GTK_EDITABLE(entry)));
	gtk_editable_set_editable(GTK_EDITABLE(entry), TRUE);

	/* max length truncates and rejects extra typed characters. */
	gtk_entry_set_max_length(GTK_ENTRY(entry), 3);
	CHECK(gtk_entry_get_max_length(GTK_ENTRY(entry)) == 3);
	gtk_entry_set_text(GTK_ENTRY(entry), "abcdef");
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "abc") == 0);
	click_widget(window, display, surface, entry);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_End, TRUE);
	send_key(GTK_WINDOW(window), display, surface, 'z', TRUE);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "abc") == 0);
	gtk_entry_set_max_length(GTK_ENTRY(entry), 0);

	/* editable=false ignores typing but still emits activate. */
	gtk_entry_set_editable(GTK_ENTRY(entry), FALSE);
	send_key(GTK_WINDOW(window), display, surface, 'q', TRUE);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "abc") == 0);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE);
	CHECK(entry_activated == 2);
	gtk_entry_set_editable(GTK_ENTRY(entry), TRUE);

	/* visibility/placeholder/alignment property roundtrip and repaint. */
	gtk_entry_set_text(GTK_ENTRY(entry), "");
	gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);
	CHECK(!gtk_entry_get_visibility(GTK_ENTRY(entry)));
	gtk_entry_set_text(GTK_ENTRY(entry), "secret");
	gdk_display_sync(display);
	int non_bg = 0;
	CHECK(hash_surface(surface, &non_bg) != 0 && non_bg > 50);
	gtk_entry_set_visibility(GTK_ENTRY(entry), TRUE);
	g_object_set(entry, "placeholder-text", "Prop", NULL);
	CHECK(g_strcmp0(gtk_entry_get_placeholder_text(GTK_ENTRY(entry)), "Prop") == 0);
	g_object_set(entry, "text", "via-prop", NULL);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "via-prop") == 0);
	gdk_display_sync(display);

	gpointer weak_entry = entry;
	g_object_add_weak_pointer(G_OBJECT(entry), &weak_entry);
	gdk_headless_inject_pointer_motion(surface, 10, 10);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak_entry == NULL);
}

/* ------------------------------------------------------------------ */

static int toggle_toggled;
static int toggle_clicked;
static int toggle_activated;
static void on_toggle_toggled(GtkToggleButton *b, gpointer data)
{
	(void)b;
	(void)data;
	toggle_toggled++;
}
static void on_toggle_clicked(GtkButton *b, gpointer data)
{
	(void)b;
	(void)data;
	toggle_clicked++;
}
static void on_toggle_activated(GtkButton *b, gpointer data)
{
	(void)b;
	(void)data;
	toggle_activated++;
}

static void test_toggle_button(void)
{
	toggle_toggled = toggle_clicked = toggle_activated = 0;
	GtkWidget *floating = gtk_toggle_button_new();
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 180, 80);
	GtkWidget *toggle = gtk_toggle_button_new_with_label("Toggle");
	CHECK(GTK_IS_BUTTON(toggle));
	CHECK(GTK_IS_TOGGLE_BUTTON(toggle));
	CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(toggle)), "Toggle") == 0);
	CHECK(g_strcmp0(gtk_widget_get_css_name(toggle), "button") == 0);
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	gtk_window_set_child(GTK_WINDOW(window), toggle);
	g_signal_connect(toggle, "toggled", G_CALLBACK(on_toggle_toggled), NULL);
	g_signal_connect(toggle, "clicked", G_CALLBACK(on_toggle_clicked), NULL);
	g_signal_connect(toggle, "activate", G_CALLBACK(on_toggle_activated), NULL);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	CHECK(gtk_widget_get_width(toggle) == 180 && gtk_widget_get_height(toggle) == 80);

	click_widget(window, display, surface, toggle);
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	CHECK((gtk_widget_get_state_flags(toggle) & GTK_STATE_FLAG_CHECKED) != 0);
	CHECK(toggle_toggled == 1 && toggle_clicked == 1 && toggle_activated == 1);

	click_widget(window, display, surface, toggle);
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	CHECK((gtk_widget_get_state_flags(toggle) & GTK_STATE_FLAG_CHECKED) == 0);
	CHECK(toggle_toggled == 2 && toggle_clicked == 2 && toggle_activated == 2);

	g_object_set(toggle, "active", TRUE, NULL);
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	CHECK(toggle_toggled == 3);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(toggle), TRUE);
	CHECK(toggle_toggled == 3);

	/* Keyboard activation through the focused button path. */
	gtk_widget_grab_focus(toggle);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == toggle);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_space, TRUE));
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	CHECK(toggle_toggled == 4 && toggle_clicked == 3 && toggle_activated == 3);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE);
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	gtk_button_clicked(GTK_BUTTON(toggle));
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));

	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static int check_toggled;
static int check_activated;
static void on_check_toggled(GtkCheckButton *c, gpointer data)
{
	(void)c;
	(void)data;
	check_toggled++;
}
static void on_check_activated(GtkCheckButton *c, gpointer data)
{
	(void)c;
	(void)data;
	check_activated++;
}

static void test_check_button(void)
{
	check_toggled = check_activated = 0;
	GtkWidget *floating = gtk_check_button_new();
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 220, 80);
	GtkWidget *check = gtk_check_button_new_with_label("Enable");
	CHECK(g_strcmp0(gtk_widget_get_css_name(check), "checkbutton") == 0);
	CHECK(g_strcmp0(gtk_check_button_get_label(GTK_CHECK_BUTTON(check)), "Enable") == 0);
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check)));
	CHECK(gtk_widget_get_focusable(check));
	CHECK(gtk_widget_get_can_focus(check));
	gtk_window_set_child(GTK_WINDOW(window), check);
	g_signal_connect(check, "toggled", G_CALLBACK(on_check_toggled), NULL);
	g_signal_connect(check, "activate", G_CALLBACK(on_check_activated), NULL);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int min_w = 0, min_h = 0;
	gtk_widget_measure(check, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	gtk_widget_measure(check, GTK_ORIENTATION_VERTICAL, -1, &min_h, NULL, NULL, NULL);
	CHECK(min_w > 16 && min_h >= 16);
	CHECK(gtk_widget_get_width(check) == 220);
	int non_bg = 0;
	guint32 hash_before = hash_surface(surface, &non_bg);
	CHECK(non_bg > 20);

	click_widget(window, display, surface, check);
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check)));
	CHECK((gtk_widget_get_state_flags(check) & GTK_STATE_FLAG_CHECKED) != 0);
	CHECK(check_toggled == 1 && check_activated == 1);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == check);
	guint32 hash_after = hash_surface(surface, NULL);
	CHECK(hash_after != hash_before);

	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_space, TRUE));
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check)));
	CHECK(check_toggled == 2 && check_activated == 2);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE));
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check)));
	CHECK(check_toggled == 3 && check_activated == 3);

	gtk_check_button_set_inconsistent(GTK_CHECK_BUTTON(check), TRUE);
	CHECK(gtk_check_button_get_inconsistent(GTK_CHECK_BUTTON(check)));
	CHECK((gtk_widget_get_state_flags(check) & GTK_STATE_FLAG_INCONSISTENT) != 0);
	gtk_check_button_set_inconsistent(GTK_CHECK_BUTTON(check), FALSE);

	gtk_check_button_set_label(GTK_CHECK_BUTTON(check), "Changed");
	CHECK(g_strcmp0(gtk_check_button_get_label(GTK_CHECK_BUTTON(check)), "Changed") == 0);
	g_object_set(check, "label", "Via prop", NULL);
	CHECK(g_strcmp0(gtk_check_button_get_label(GTK_CHECK_BUTTON(check)), "Via prop") == 0);
	g_object_set(check, "active", FALSE, NULL);
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check)));
	gdk_display_sync(display);

	/* Disabled check button ignores clicks. */
	gtk_widget_set_sensitive(check, FALSE);
	int toggled_before = check_toggled;
	click_widget(window, display, surface, check);
	CHECK(check_toggled == toggled_before);
	gtk_widget_set_sensitive(check, TRUE);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static void test_switch(void)
{
	GtkWidget *floating = gtk_switch_new();
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 140, 60);
	GtkWidget *sw = gtk_switch_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(sw), "switch") == 0);
	CHECK(gtk_widget_get_can_focus(sw));
	CHECK(!gtk_switch_get_active(GTK_SWITCH(sw)));
	CHECK(!gtk_switch_get_state(GTK_SWITCH(sw)));
	gtk_window_set_child(GTK_WINDOW(window), sw);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int min_w = 0, min_h = 0;
	gtk_widget_measure(sw, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	gtk_widget_measure(sw, GTK_ORIENTATION_VERTICAL, -1, &min_h, NULL, NULL, NULL);
	CHECK(min_w >= 44 && min_h >= 24);
	int non_bg = 0;
	guint32 hash_off = hash_surface(surface, &non_bg);
	CHECK(non_bg > 50);

	click_widget(window, display, surface, sw);
	CHECK(gtk_switch_get_active(GTK_SWITCH(sw)));
	CHECK(gtk_switch_get_state(GTK_SWITCH(sw)));
	CHECK((gtk_widget_get_state_flags(sw) & GTK_STATE_FLAG_CHECKED) != 0);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == sw);
	guint32 hash_on = hash_surface(surface, NULL);
	CHECK(hash_on != hash_off);

	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Left, TRUE));
	CHECK(!gtk_switch_get_active(GTK_SWITCH(sw)));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Right, TRUE));
	CHECK(gtk_switch_get_active(GTK_SWITCH(sw)));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_space, TRUE));
	CHECK(!gtk_switch_get_active(GTK_SWITCH(sw)));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE));
	CHECK(gtk_switch_get_active(GTK_SWITCH(sw)));

	g_object_set(sw, "active", FALSE, NULL);
	CHECK(!gtk_switch_get_active(GTK_SWITCH(sw)));
	gtk_switch_set_state(GTK_SWITCH(sw), TRUE);
	CHECK(gtk_switch_get_state(GTK_SWITCH(sw)));
	CHECK(!gtk_switch_get_active(GTK_SWITCH(sw)));
	g_object_set(sw, "state", FALSE, NULL);
	CHECK(!gtk_switch_get_state(GTK_SWITCH(sw)));
	gdk_display_sync(display);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static int scale_value_changed;
static void on_scale_value_changed(GtkRange *range, gpointer data)
{
	(void)range;
	(void)data;
	scale_value_changed++;
}

static void test_scale(void)
{
	scale_value_changed = 0;
	GtkWidget *floating = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 10);
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 100);
	GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 10);
	CHECK(GTK_IS_SCALE(scale));
	CHECK(GTK_IS_RANGE(scale));
	CHECK(g_strcmp0(gtk_widget_get_css_name(scale), "scale") == 0);
	CHECK(gtk_scale_get_digits(GTK_SCALE(scale)) == 1);
	CHECK(gtk_scale_get_draw_value(GTK_SCALE(scale)));
	GtkAdjustment *adj = gtk_range_get_adjustment(GTK_RANGE(scale));
	CHECK(adj != NULL);
	CHECK(gtk_range_get_value(GTK_RANGE(scale)) == 0.0);
	gtk_window_set_child(GTK_WINDOW(window), scale);
	g_signal_connect(scale, "value-changed", G_CALLBACK(on_scale_value_changed), NULL);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	CHECK(gtk_widget_get_width(scale) == 300 && gtk_widget_get_height(scale) == 100);
	CHECK(gtk_widget_get_can_focus(scale));

	gtk_scale_set_digits(GTK_SCALE(scale), 2);
	CHECK(gtk_scale_get_digits(GTK_SCALE(scale)) == 2);
	gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
	CHECK(!gtk_scale_get_draw_value(GTK_SCALE(scale)));
	gtk_scale_set_draw_value(GTK_SCALE(scale), TRUE);

	gtk_widget_grab_focus(scale);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == scale);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Right, TRUE));
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(scale)) - 10.0) < 0.001);
	CHECK(scale_value_changed == 1);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_End, TRUE));
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(scale)) - 100.0) < 0.001);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Home, TRUE));
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(scale))) < 0.001);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Page_Up, TRUE));
	CHECK(gtk_range_get_value(GTK_RANGE(scale)) > 0.0);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Page_Down, TRUE));
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(scale))) < 0.001);

	/* Pointer drag: press at 25%, move to 75%, release. */
	GdkRectangle range_rect;
	gtk_range_get_range_rect(GTK_RANGE(scale), &range_rect);
	graphene_rect_t sb;
	CHECK(gtk_widget_compute_bounds(scale, window, &sb));
	double y = sb.origin.y + 12.0;
	double x25 = sb.origin.x + (double)range_rect.x + (double)range_rect.width * 0.25;
	double x75 = sb.origin.x + (double)range_rect.x + (double)range_rect.width * 0.75;
	gdk_headless_inject_pointer_motion(surface, x25, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_display_sync(display);
	double v25 = gtk_range_get_value(GTK_RANGE(scale));
	CHECK(v25 > 20.0 && v25 < 30.0);
	gdk_headless_inject_pointer_motion(surface, x75, y);
	gdk_display_sync(display);
	double v75 = gtk_range_get_value(GTK_RANGE(scale));
	CHECK(v75 > 70.0 && v75 < 80.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);

	gtk_range_set_value(GTK_RANGE(scale), 1000);
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(scale)) - 100.0) < 0.001);
	gtk_range_set_value(GTK_RANGE(scale), -10);
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(scale))) < 0.001);
	gtk_range_set_range(GTK_RANGE(scale), 0, 50);
	gtk_range_set_increments(GTK_RANGE(scale), 5, 15);
	CHECK(gtk_adjustment_get_upper(adj) == 50.0);
	CHECK(gtk_adjustment_get_step_increment(adj) == 5.0);
	CHECK(gtk_adjustment_get_page_increment(adj) == 15.0);
	gtk_range_set_inverted(GTK_RANGE(scale), TRUE);
	CHECK(gtk_range_get_inverted(GTK_RANGE(scale)));
	gtk_range_set_fill_level(GTK_RANGE(scale), 25);
	gtk_range_set_show_fill_level(GTK_RANGE(scale), TRUE);
	CHECK(gtk_range_get_fill_level(GTK_RANGE(scale)) == 25.0);
	CHECK(gtk_range_get_show_fill_level(GTK_RANGE(scale)));
	gtk_widget_grab_focus(scale);
	gtk_range_set_value(GTK_RANGE(scale), 0);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Left, TRUE);
	CHECK(gtk_range_get_value(GTK_RANGE(scale)) > 0.0);
	gtk_range_set_inverted(GTK_RANGE(scale), FALSE);
	gdk_display_sync(display);
	int non_bg = 0;
	CHECK(hash_surface(surface, &non_bg) != 0 && non_bg > 50);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Vertical scale and constructor with a caller-supplied adjustment. */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 80, 200);
	GtkAdjustment *custom = gtk_adjustment_new(5, 0, 10, 1, 2, 0);
	GtkWidget *vscale = gtk_scale_new(GTK_ORIENTATION_VERTICAL, custom);
	CHECK(gtk_range_get_adjustment(GTK_RANGE(vscale)) == custom);
	gtk_window_set_child(GTK_WINDOW(window), vscale);
	display = present_window(window, &surface);
	CHECK(gtk_widget_get_height(vscale) > gtk_widget_get_width(vscale));
	gtk_adjustment_set_value(custom, 7);
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(vscale)) - 7.0) < 0.001);
	gtk_widget_grab_focus(vscale);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Up, TRUE);
	CHECK(fabs(gtk_range_get_value(GTK_RANGE(vscale)) - 8.0) < 0.001);
	g_object_unref(custom);
	gdk_display_sync(display);
	CHECK(hash_surface(surface, &non_bg) != 0);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static void test_progressbar(void)
{
	GtkWidget *floating = gtk_progress_bar_new();
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 80);
	GtkWidget *pbar = gtk_progress_bar_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(pbar), "progressbar") == 0);
	CHECK(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(pbar)) == 0.0);
	gtk_window_set_child(GTK_WINDOW(window), pbar);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int non_bg = 0;
	CHECK(hash_surface(surface, &non_bg) != 0 && non_bg > 50);

	gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pbar), 0.5);
	CHECK(fabs(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(pbar)) - 0.5) < 1e-6);
	gdk_display_sync(display);
	guint32 hash_half = hash_surface(surface, NULL);
	gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pbar), 2.0);
	CHECK(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(pbar)) == 1.0);
	gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pbar), -1.0);
	CHECK(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(pbar)) == 0.0);
	gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pbar), 0.5);
	gdk_display_sync(display);
	CHECK(hash_surface(surface, NULL) == hash_half);

	gtk_progress_bar_set_text(GTK_PROGRESS_BAR(pbar), "50%");
	CHECK(g_strcmp0(gtk_progress_bar_get_text(GTK_PROGRESS_BAR(pbar)), "50%") == 0);
	gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(pbar), TRUE);
	CHECK(gtk_progress_bar_get_show_text(GTK_PROGRESS_BAR(pbar)));
	gtk_progress_bar_set_inverted(GTK_PROGRESS_BAR(pbar), TRUE);
	CHECK(gtk_progress_bar_get_inverted(GTK_PROGRESS_BAR(pbar)));
	gdk_display_sync(display);
	guint32 hash_text = hash_surface(surface, NULL);
	CHECK(hash_text != hash_half);

	gtk_progress_bar_set_pulse_step(GTK_PROGRESS_BAR(pbar), 0.2);
	CHECK(fabs(gtk_progress_bar_get_pulse_step(GTK_PROGRESS_BAR(pbar)) - 0.2) < 1e-6);
	guint32 pulse_hash_before = hash_surface(surface, NULL);
	gtk_progress_bar_pulse(GTK_PROGRESS_BAR(pbar));
	gtk_progress_bar_pulse(GTK_PROGRESS_BAR(pbar));
	gdk_display_sync(display);
	CHECK(hash_surface(surface, NULL) != pulse_hash_before);

	g_object_set(pbar, "fraction", 0.25, "text", "quarter", "show-text", TRUE, NULL);
	CHECK(fabs(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(pbar)) - 0.25) < 1e-6);
	CHECK(g_strcmp0(gtk_progress_bar_get_text(GTK_PROGRESS_BAR(pbar)), "quarter") == 0);
	gdk_display_sync(display);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static void test_spinner(void)
{
	GtkWidget *floating = gtk_spinner_new();
	CHECK(g_object_is_floating(floating));
	CHECK(gtk_spinner_get_size(GTK_SPINNER(floating)) == 16);
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 60);
	GtkWidget *spinner = gtk_spinner_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(spinner), "spinner") == 0);
	CHECK(!gtk_spinner_get_spinning(GTK_SPINNER(spinner)));
	gtk_spinner_start(GTK_SPINNER(spinner));
	CHECK(gtk_spinner_get_spinning(GTK_SPINNER(spinner)));
	gtk_spinner_stop(GTK_SPINNER(spinner));
	CHECK(!gtk_spinner_get_spinning(GTK_SPINNER(spinner)));
	gtk_spinner_set_size(GTK_SPINNER(spinner), 32);
	CHECK(gtk_spinner_get_size(GTK_SPINNER(spinner)) == 32);

	gtk_window_set_child(GTK_WINDOW(window), spinner);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int min_w = 0, min_h = 0;
	gtk_widget_measure(spinner, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	gtk_widget_measure(spinner, GTK_ORIENTATION_VERTICAL, -1, &min_h, NULL, NULL, NULL);
	CHECK(min_w >= 32 && min_h >= 32);
	gtk_spinner_start(GTK_SPINNER(spinner));
	run_main_loop_ms(200);
	gdk_display_sync(display);
	int non_bg = 0;
	guint32 hash1 = hash_surface(surface, &non_bg);
	CHECK(non_bg > 10);
	run_main_loop_ms(120);
	gdk_display_sync(display);
	guint32 hash2 = hash_surface(surface, NULL);
	CHECK(hash2 != hash1);

	/* Unmapping must stop the animation timeout; mapping restarts it if spinning. */
	gtk_widget_set_visible(spinner, FALSE);
	gdk_display_sync(display);
	run_main_loop_ms(120);
	CHECK(gtk_spinner_get_spinning(GTK_SPINNER(spinner)));
	gtk_widget_set_visible(spinner, TRUE);
	gdk_display_sync(display);
	run_main_loop_ms(120);

	/* Destroy while spinning: dispose/unmap removes the timeout cleanly. */
	gtk_window_destroy(GTK_WINDOW(window));
	run_main_loop_ms(150);
}

/* ------------------------------------------------------------------ */

static void test_separator(void)
{
	GtkWidget *floating = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 150, 60);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *sep_h = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	GtkWidget *sep_v = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(sep_h), "separator") == 0);
	gtk_box_append(GTK_BOX(box), sep_h);
	gtk_box_append(GTK_BOX(box), sep_v);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int min_w = 0, min_h = 0;
	gtk_widget_measure(sep_h, GTK_ORIENTATION_VERTICAL, -1, &min_h, NULL, NULL, NULL);
	CHECK(min_h == 1);
	graphene_rect_t b;
	CHECK(gtk_widget_compute_bounds(sep_h, window, &b));
	CHECK(b.size.width == 150.0f && b.size.height == 1.0f);
	gtk_widget_measure(sep_v, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	CHECK(min_w == 1);
	int orient = 0;
	g_object_get(sep_v, "orientation", &orient, NULL);
	CHECK(orient == GTK_ORIENTATION_VERTICAL);
	gdk_display_sync(display);
	int non_bg = 0;
	CHECK(hash_surface(surface, &non_bg) != 0);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static void test_scrolled_window(void)
{
	int min_w = 0;
	GtkWidget *floating = gtk_scrolled_window_new();
	CHECK(g_object_is_floating(floating));
	g_object_ref_sink(floating);
	g_object_unref(floating);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	GtkWidget *sw = gtk_scrolled_window_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(sw), "scrolledwindow") == 0);
	gtk_scrolled_window_set_min_content_width(GTK_SCROLLED_WINDOW(sw), 100);
	gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(sw), 40);
	CHECK(gtk_scrolled_window_get_min_content_width(GTK_SCROLLED_WINDOW(sw)) == 100);
	CHECK(gtk_scrolled_window_get_min_content_height(GTK_SCROLLED_WINDOW(sw)) == 40);
	GtkPolicyType hp = GTK_POLICY_NEVER, vp = GTK_POLICY_NEVER;
	gtk_scrolled_window_get_policy(GTK_SCROLLED_WINDOW(sw), &hp, &vp);
	CHECK(hp == GTK_POLICY_AUTOMATIC && vp == GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(sw), FALSE);
	CHECK(!gtk_scrolled_window_get_overlay_scrolling(GTK_SCROLLED_WINDOW(sw)));
	gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(sw), TRUE);

	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	for (int i = 0; i < 20; i++) {
		char text[16];
		snprintf(text, sizeof(text), "Line %d", i);
		gtk_box_append(GTK_BOX(content), gtk_label_new(text));
	}
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), content);
	CHECK(gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(sw)) == content);
	gtk_window_set_child(GTK_WINDOW(window), sw);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	CHECK(gtk_widget_get_width(sw) == 200 && gtk_widget_get_height(sw) == 100);

	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(vadj != NULL);
	GtkAllocation child_alloc;
	gtk_widget_get_allocation(content, &child_alloc);
	CHECK(child_alloc.height >= 320);
	CHECK(child_alloc.y == 0);
	CHECK(gtk_adjustment_get_upper(vadj) == (double)child_alloc.height);
	CHECK(gtk_adjustment_get_page_size(vadj) == 100.0);
	CHECK(gtk_adjustment_get_value(vadj) == 0.0);
	CHECK(gtk_adjustment_get_lower(vadj) == 0.0);

	int non_bg = 0;
	guint32 hash_before = hash_surface(surface, &non_bg);
	CHECK(non_bg > 50);
	gtk_adjustment_set_value(vadj, 50.0);
	gdk_display_sync(display);
	gtk_widget_get_allocation(content, &child_alloc);
	CHECK(child_alloc.y == -50);
	guint32 hash_after = hash_surface(surface, NULL);
	CHECK(hash_after != hash_before);

	/* Clamping: scroll far past the end. */
	gtk_adjustment_set_value(vadj, 100000.0);
	CHECK(gtk_adjustment_get_value(vadj) ==
	      gtk_adjustment_get_upper(vadj) - gtk_adjustment_get_page_size(vadj));
	gdk_display_sync(display);

	/* PageDown/Home/End via keyboard bubbles from the focused child to the
	 * scrolled window handler. */
	gtk_adjustment_set_value(vadj, 0.0);
	gdk_display_sync(display);
	gtk_window_set_focus(GTK_WINDOW(window), content);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Page_Down, TRUE));
	CHECK(gtk_adjustment_get_value(vadj) > 0.0);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_End, TRUE));
	CHECK(gtk_adjustment_get_value(vadj) ==
	      gtk_adjustment_get_upper(vadj) - gtk_adjustment_get_page_size(vadj));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Home, TRUE));
	CHECK(gtk_adjustment_get_value(vadj) == 0.0);
	gdk_display_sync(display);

	/* Properties: hadjustment/vadjustment readable and writable. */
	GtkAdjustment *vobj = NULL;
	g_object_get(sw, "vadjustment", &vobj, NULL);
	CHECK(vobj == vadj);
	g_object_unref(vobj);
	GtkAdjustment *ext = gtk_adjustment_new(20, 0, 200, 24, 48, 60);
	gtk_scrolled_window_set_vadjustment(GTK_SCROLLED_WINDOW(sw), ext);
	CHECK(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw)) == ext);
	gdk_display_sync(display);
	g_object_unref(ext);

	/* Policy NEVER makes the minimum size follow the content. */
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_NEVER);
	gtk_scrolled_window_get_policy(GTK_SCROLLED_WINDOW(sw), &hp, &vp);
	CHECK(hp == GTK_POLICY_NEVER && vp == GTK_POLICY_NEVER);
	g_object_set(sw, "hscrollbar-policy", (int)GTK_POLICY_AUTOMATIC,
		     "vscrollbar-policy", (int)GTK_POLICY_AUTOMATIC, NULL);
	gtk_scrolled_window_get_policy(GTK_SCROLLED_WINDOW(sw), &hp, &vp);
	CHECK(hp == GTK_POLICY_AUTOMATIC && vp == GTK_POLICY_AUTOMATIC);

	gpointer weak_content = content;
	g_object_add_weak_pointer(G_OBJECT(content), &weak_content);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak_content == NULL);

	/* Horizontal scrolling with a wide label child. */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 120, 60);
	sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC,
				       GTK_POLICY_NEVER);
	GtkWidget *wide = gtk_label_new("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ");
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), wide);
	gtk_window_set_child(GTK_WINDOW(window), sw);
	display = present_window(window, &surface);
	GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(hadj != NULL);
	gtk_widget_measure(wide, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	CHECK(gtk_adjustment_get_upper(hadj) >= (double)min_w);
	CHECK(gtk_adjustment_get_page_size(hadj) == 120.0);
	CHECK(gtk_adjustment_get_upper(hadj) > 120.0);
	guint32 hhash_before = hash_surface(surface, NULL);
	gtk_adjustment_set_value(hadj, 40.0);
	gdk_display_sync(display);
	gtk_widget_get_allocation(wide, &child_alloc);
	CHECK(child_alloc.x == -40);
	CHECK(hash_surface(surface, NULL) != hhash_before);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static int lb_selected_count;
static int lb_activated_count;
static GtkListBoxRow *lb_last_selected;
static GtkListBoxRow *lb_last_activated;
static void on_row_selected(GtkListBox *box, GtkListBoxRow *row, gpointer data)
{
	(void)box;
	(void)data;
	lb_selected_count++;
	lb_last_selected = row;
}
static void on_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer data)
{
	(void)box;
	(void)data;
	lb_activated_count++;
	lb_last_activated = row;
}

static GtkWidget *make_row(const char *text)
{
	GtkWidget *row = gtk_list_box_row_new();
	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), gtk_label_new(text));
	return row;
}

static void test_listbox(void)
{
	lb_selected_count = lb_activated_count = 0;
	lb_last_selected = lb_last_activated = NULL;
	GtkWidget *floating_row = gtk_list_box_row_new();
	CHECK(g_object_is_floating(floating_row));
	g_object_ref_sink(floating_row);
	g_object_unref(floating_row);
	GtkWidget *floating_box = gtk_list_box_new();
	CHECK(g_object_is_floating(floating_box));
	g_object_ref_sink(floating_box);
	g_object_unref(floating_box);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 220, 200);
	GtkWidget *box = gtk_list_box_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(box), "list") == 0);
	CHECK(gtk_list_box_get_selection_mode(GTK_LIST_BOX(box)) == GTK_SELECTION_SINGLE);
	CHECK(gtk_list_box_get_activate_on_single_click(GTK_LIST_BOX(box)));
	CHECK(gtk_widget_get_can_focus(box));
	GtkWidget *row0 = make_row("Row 0");
	GtkWidget *row1 = make_row("Row 1");
	GtkWidget *row2 = make_row("Row 2");
	GtkWidget *row3 = make_row("Row 3");
	CHECK(g_strcmp0(gtk_widget_get_css_name(row0), "row") == 0);
	gtk_list_box_append(GTK_LIST_BOX(box), row0);
	gtk_list_box_append(GTK_LIST_BOX(box), row1);
	gtk_list_box_append(GTK_LIST_BOX(box), row2);
	gtk_list_box_insert(GTK_LIST_BOX(box), row3, 1);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) == GTK_LIST_BOX_ROW(row0));
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 1) == GTK_LIST_BOX_ROW(row3));
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 2) == GTK_LIST_BOX_ROW(row1));
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == GTK_LIST_BOX_ROW(row2));
	CHECK(gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(row0)) == 0);
	CHECK(gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(row1)) == 2);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 9) == NULL);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), -1) == NULL);

	gtk_window_set_child(GTK_WINDOW(window), box);
	g_signal_connect(box, "row-selected", G_CALLBACK(on_row_selected), NULL);
	g_signal_connect(box, "row-activated", G_CALLBACK(on_row_activated), NULL);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int min_w = 0, min_h = 0;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, NULL, NULL, NULL);
	gtk_widget_measure(box, GTK_ORIENTATION_VERTICAL, -1, &min_h, NULL, NULL, NULL);
	CHECK(min_w > 0 && min_h >= 4 * 24);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);
	CHECK(gtk_list_box_get_row_at_y(GTK_LIST_BOX(box), 5) == GTK_LIST_BOX_ROW(row0));
	GtkAllocation r0_alloc;
	gtk_widget_get_allocation(row0, &r0_alloc);
	CHECK(gtk_list_box_get_row_at_y(GTK_LIST_BOX(box), r0_alloc.y + r0_alloc.height / 2) ==
	      GTK_LIST_BOX_ROW(row0));

	/* Click row1 (at index 2). */
	click_widget(window, display, surface, row1);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row1));
	CHECK(gtk_list_box_row_is_selected(GTK_LIST_BOX_ROW(row1)));
	CHECK((gtk_widget_get_state_flags(row1) & GTK_STATE_FLAG_SELECTED) != 0);
	CHECK(lb_selected_count == 1 && lb_last_selected == GTK_LIST_BOX_ROW(row1));
	CHECK(lb_activated_count == 1 && lb_last_activated == GTK_LIST_BOX_ROW(row1));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == box);
	guint32 hash_selected = hash_surface(surface, NULL);

	/* Keyboard navigation. */
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Down, TRUE));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row2));
	CHECK(lb_selected_count == 2 && lb_last_selected == GTK_LIST_BOX_ROW(row2));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Up, TRUE));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row1));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Home, TRUE));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row0));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_End, TRUE));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row2));
	int activated_before = lb_activated_count;
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE));
	CHECK(lb_activated_count == activated_before + 1);
	CHECK(lb_last_activated == GTK_LIST_BOX_ROW(row2));
	gdk_display_sync(display);
	CHECK(hash_surface(surface, NULL) != hash_selected);

	/* Selection API and MULTIPLE mode. */
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(box), GTK_SELECTION_MULTIPLE);
	CHECK(gtk_list_box_get_selection_mode(GTK_LIST_BOX(box)) == GTK_SELECTION_MULTIPLE);
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row0));
	GList *selected = gtk_list_box_get_selected_rows(GTK_LIST_BOX(box));
	CHECK(g_list_length(selected) == 2);
	g_list_free(selected);
	gtk_list_box_select_all(GTK_LIST_BOX(box));
	selected = gtk_list_box_get_selected_rows(GTK_LIST_BOX(box));
	CHECK(g_list_length(selected) == 4);
	g_list_free(selected);
	gtk_list_box_unselect_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row0));
	CHECK(!gtk_list_box_row_is_selected(GTK_LIST_BOX_ROW(row0)));
	gtk_list_box_unselect_all(GTK_LIST_BOX(box));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row0));
	gtk_list_box_select_row(GTK_LIST_BOX(box), NULL);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);

	gtk_list_box_set_selection_mode(GTK_LIST_BOX(box), GTK_SELECTION_BROWSE);
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row0));
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row1));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row1));
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(box), GTK_SELECTION_NONE);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row2));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(box), GTK_SELECTION_SINGLE);

	/* Non-selectable / non-activatable rows. */
	gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row2), FALSE);
	CHECK(!gtk_list_box_row_get_selectable(GTK_LIST_BOX_ROW(row2)));
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row2));
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);
	gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row2), TRUE);
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row3), FALSE);
	CHECK(!gtk_list_box_row_get_activatable(GTK_LIST_BOX_ROW(row3)));
	activated_before = lb_activated_count;
	click_widget(window, display, surface, row3);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row3));
	CHECK(lb_activated_count == activated_before);
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row3), TRUE);

	gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(box), FALSE);
	CHECK(!gtk_list_box_get_activate_on_single_click(GTK_LIST_BOX(box)));
	click_widget(window, display, surface, row0);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == GTK_LIST_BOX_ROW(row0));
	CHECK(lb_activated_count == activated_before);
	gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(box), TRUE);

	gtk_list_box_set_show_separators(GTK_LIST_BOX(box), TRUE);
	CHECK(gtk_list_box_get_show_separators(GTK_LIST_BOX(box)));
	gdk_display_sync(display);

	/* Properties on rows. */
	g_object_set(row1, "activatable", FALSE, "selectable", TRUE, NULL);
	CHECK(!gtk_list_box_row_get_activatable(GTK_LIST_BOX_ROW(row1)));
	g_object_set(row1, "activatable", TRUE, NULL);

	/* Remove a selected row and remove all. */
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(row1));
	gtk_list_box_remove(GTK_LIST_BOX(box), row1);
	CHECK(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)) == NULL);
	CHECK(gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(row2)) >= 0);
	gtk_list_box_remove_all(GTK_LIST_BOX(box));
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) == NULL);
	gdk_display_sync(display);
	CHECK(hash_surface(surface, NULL) != 0);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static int kbd_button_clicks;
static void on_kbd_button_clicked(GtkButton *b, gpointer data)
{
	(void)b;
	(void)data;
	kbd_button_clicks++;
}

static void test_keyboard_focus(void)
{
	kbd_button_clicks = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *toggle = gtk_toggle_button_new_with_label("T");
	GtkWidget *check = gtk_check_button_new_with_label("C");
	GtkWidget *sw = gtk_switch_new();
	GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 10, 1);
	GtkWidget *list = gtk_list_box_new();
	GtkWidget *button = gtk_button_new_with_label("B");
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), toggle);
	gtk_box_append(GTK_BOX(box), check);
	gtk_box_append(GTK_BOX(box), sw);
	gtk_box_append(GTK_BOX(box), scale);
	gtk_box_append(GTK_BOX(box), list);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	g_signal_connect(button, "clicked", G_CALLBACK(on_kbd_button_clicked), NULL);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);

	CHECK(gtk_widget_grab_focus(entry));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == entry);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Tab, TRUE));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == toggle);
	CHECK(gtk_widget_has_focus(toggle));
	CHECK(!gtk_widget_has_focus(entry));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Tab, TRUE));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == check);
	CHECK(send_key_state(GTK_WINDOW(window), display, surface, GDK_KEY_ISO_Left_Tab, TRUE,
			     GDK_SHIFT_MASK));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == toggle);

	/* Enter/Space activation of a focused GtkButton/ToggleButton. */
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE));
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_space, TRUE));
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));

	CHECK(gtk_widget_grab_focus(button));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == button);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Return, TRUE));
	CHECK(kbd_button_clicks == 1);
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_space, TRUE));
	CHECK(kbd_button_clicks == 2);

	/* Tab from last widget wraps to the first. */
	CHECK(send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Tab, TRUE));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == entry);
	CHECK(send_key_state(GTK_WINDOW(window), display, surface, GDK_KEY_ISO_Left_Tab, TRUE,
			     GDK_SHIFT_MASK));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == button);

	/* Hidden widgets are skipped by traversal. */
	CHECK(gtk_widget_grab_focus(entry));
	gtk_widget_set_visible(check, FALSE);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Tab, TRUE);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == toggle);
	send_key(GTK_WINDOW(window), display, surface, GDK_KEY_Tab, TRUE);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == sw);
	gtk_widget_set_visible(check, TRUE);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */

static void test_render_pack(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 480);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	gtk_box_append(GTK_BOX(box), gtk_entry_new());
	gtk_box_append(GTK_BOX(box), gtk_toggle_button_new_with_label("Toggle"));
	gtk_box_append(GTK_BOX(box), gtk_check_button_new_with_label("Check"));
	gtk_box_append(GTK_BOX(box), gtk_switch_new());
	gtk_box_append(GTK_BOX(box), gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 10));
	gtk_box_append(GTK_BOX(box), gtk_progress_bar_new());
	gtk_box_append(GTK_BOX(box), gtk_spinner_new());
	gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
	GtkWidget *sw = gtk_scrolled_window_new();
	GtkWidget *list = gtk_list_box_new();
	gtk_list_box_append(GTK_LIST_BOX(list), make_row("One"));
	gtk_list_box_append(GTK_LIST_BOX(list), make_row("Two"));
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), list);
	gtk_widget_set_size_request(sw, 200, 80);
	gtk_box_append(GTK_BOX(box), sw);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = NULL;
	GdkDisplay *display = present_window(window, &surface);
	int non_bg = 0;
	guint32 hash = hash_surface(surface, &non_bg);
	CHECK(hash != 0 && non_bg > 500);
	CHECK(pixel_window(surface, 0, 0) != 0);
	gdk_display_sync(display);
	gtk_window_destroy(GTK_WINDOW(window));
}


static void test_label_window_apis(void)
{
	GtkWidget *label = gtk_label_new(NULL);
	CHECK(!gtk_label_get_selectable(GTK_LABEL(label)));
	gtk_label_set_selectable(GTK_LABEL(label), TRUE);
	CHECK(gtk_label_get_selectable(GTK_LABEL(label)));
	gtk_label_set_markup(GTK_LABEL(label), "<b>old</b>");
	CHECK(gtk_label_get_use_markup(GTK_LABEL(label)));
	/* The label property preserves use-markup. */
	g_object_set(label, "label", "<b>new</b>", NULL);
	CHECK(gtk_label_get_use_markup(GTK_LABEL(label)));
	CHECK(g_strcmp0(gtk_label_get_label(GTK_LABEL(label)), "<b>new</b>") == 0);
	/* gtk_label_set_text() clears use-markup, like upstream GTK. */
	gtk_label_set_text(GTK_LABEL(label), "plain");
	CHECK(!gtk_label_get_use_markup(GTK_LABEL(label)));
	g_object_unref(label);

	GtkWidget *window = g_object_new(GTK_TYPE_WINDOW, "icon-name", "org.example.Icon", NULL);
	CHECK(g_strcmp0(gtk_window_get_icon_name(GTK_WINDOW(window)), "org.example.Icon") == 0);
	char *icon = NULL;
	g_object_get(window, "icon-name", &icon, NULL);
	CHECK(g_strcmp0(icon, "org.example.Icon") == 0);
	g_free(icon);
	gtk_window_set_icon_name(GTK_WINDOW(window), "other-icon");
	CHECK(g_strcmp0(gtk_window_get_icon_name(GTK_WINDOW(window)), "other-icon") == 0);
	g_object_unref(window);

	GtkWidget *controls = gtk_window_controls_new(GTK_PACK_END);
	CHECK(gtk_window_controls_get_side(GTK_WINDOW_CONTROLS(controls)) == GTK_PACK_END);
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_START);
	CHECK(gtk_window_controls_get_side(GTK_WINDOW_CONTROLS(controls)) == GTK_PACK_START);
	g_object_ref_sink(controls);
	g_object_unref(controls);

	/* Enum property parses nicks ("end") through GtkBuilder. */
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	const char *xml = "<interface><object class=\"GtkWindowControls\" id=\"wc\">"
			  "<property name=\"side\">end</property></object></interface>";
	CHECK(gtk_builder_add_from_string(builder, xml, -1, &error));
	CHECK(error == NULL);
	GtkWindowControls *wc = GTK_WINDOW_CONTROLS(gtk_builder_get_object(builder, "wc"));
	CHECK(wc != NULL);
	CHECK(gtk_window_controls_get_side(wc) == GTK_PACK_END);
	g_object_unref(builder);
}

int main(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-widgets-extra: gtk_init_check failed\n");
		return 1;
	}
	test_adjustment();
	test_entry();
	test_toggle_button();
	test_check_button();
	test_switch();
	test_scale();
	test_progressbar();
	test_spinner();
	test_separator();
	test_scrolled_window();
	test_listbox();
	test_keyboard_focus();
	test_render_pack();
	test_label_window_apis();
	if (failures) {
		fprintf(stderr, "test-widgets-extra: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-widgets-extra: all checks passed\n");
	return 0;
}
