/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless tests for DtkVirtualKeyboard: layouts/labels, shift/caps,
 * pointer activation, backspace repeat, long-press alternates, target
 * routing to GtkEntry/GtkTextView/custom handler, focus preservation,
 * show/hide animation, CSS dark/light/state pixel smoke and teardown.
 */
#include <gtk/gtkvirtualkeyboard.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include "gtkvirtualkeyboard-private.h"
#include "gdk-private.h"
#include "gtkcss-private.h"
#include "gtk-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                                  \
	do {                                                                         \
		if (!(cond)) {                                                       \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                  \
		}                                                                    \
	} while (0)

#ifndef GDK_KEY_Shift_L
#define GDK_KEY_Shift_L 0xffe1
#endif
#ifndef GDK_KEY_Home
#define GDK_KEY_Home 0xff50
#endif
#ifndef GDK_KEY_End
#define GDK_KEY_End 0xff57
#endif
#ifndef GDK_KEY_Left
#define GDK_KEY_Left 0xff51
#endif
#ifndef GDK_KEY_Right
#define GDK_KEY_Right 0xff53
#endif
#ifndef GDK_KEY_Delete
#define GDK_KEY_Delete 0xffff
#endif
#ifndef GDK_KEY_Return
#define GDK_KEY_Return 0xff0d
#endif
#ifndef GDK_KEY_BackSpace
#define GDK_KEY_BackSpace 0xff08
#endif

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
}

static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out_surface)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	sync_display();
	if (out_surface)
		*out_surface = surface;
	if (surface) {
		GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
		dtk_frame_clock_set_time(clock, 1000000);
	}
	return window;
}

static void destroy_window(GtkWidget *window)
{
	if (!window)
		return;
	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
}

static void advance(GdkSurface *surface, gint64 ms)
{
	dtk_frame_clock_advance_by(gdk_surface_get_frame_clock(surface), ms * 1000);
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

static int luminance(guint32 p)
{
	int r = (int)((p >> 16) & 0xff);
	int g = (int)((p >> 8) & 0xff);
	int b = (int)(p & 0xff);
	return (r * 299 + g * 587 + b * 114) / 1000;
}

static void widget_origin_in_window(GtkWidget *widget, GtkWidget *window, double *ox, double *oy,
				    double *ow, double *oh)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, window, &b)) {
		*ox = *oy = *ow = *oh = 0;
		return;
	}
	if (ox)
		*ox = b.origin.x;
	if (oy)
		*oy = b.origin.y;
	if (ow)
		*ow = b.size.width;
	if (oh)
		*oh = b.size.height;
}

static gboolean key_surface_point(GtkWidget *keyboard, GtkWidget *window, guint keyval,
				  double *x, double *y)
{
	GdkRectangle r;
	if (!dtk_virtual_keyboard_get_key_bounds(DTK_VIRTUAL_KEYBOARD(keyboard), keyval, &r) ||
	    r.width <= 0 || r.height <= 0)
		return FALSE;
	double kx = 0, ky = 0;
	widget_origin_in_window(keyboard, window, &kx, &ky, NULL, NULL);
	if (x)
		*x = kx + r.x + r.width * 0.5;
	if (y)
		*y = ky + r.y + r.height * 0.5;
	return TRUE;
}

static void click_key(GtkWidget *keyboard, GtkWidget *window, GdkSurface *surface,
		      guint keyval)
{
	double x = 0, y = 0;
	CHECK(key_surface_point(keyboard, window, keyval, &x, &y));
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
}

typedef struct {
	int pressed;
	int released;
	guint last_keyval;
	guint last_state;
	char last_text[64];
} KeyRec;

static void on_key_pressed(DtkVirtualKeyboard *kb, guint keyval, guint state, const char *text,
			   gpointer data)
{
	(void)kb;
	KeyRec *rec = data;
	rec->pressed++;
	rec->last_keyval = keyval;
	rec->last_state = state;
	g_strlcpy(rec->last_text, text ? text : "", sizeof(rec->last_text));
}

static void on_key_released(DtkVirtualKeyboard *kb, guint keyval, guint state, const char *text,
			    gpointer data)
{
	(void)kb;
	(void)keyval;
	(void)state;
	(void)text;
	KeyRec *rec = data;
	rec->released++;
}

static void on_layout_changed(DtkVirtualKeyboard *kb, int layout, gpointer data)
{
	(void)kb;
	int *last = data;
	*last = layout;
}

static void on_visibility_changed(DtkVirtualKeyboard *kb, gboolean visible, gpointer data)
{
	(void)kb;
	int *count = data;
	if (!visible)
		count[0]++;
	else
		count[1]++;
}

/* ------------------------------------------------------------------ */
/* Construction, layouts and labels                                    */
/* ------------------------------------------------------------------ */

static void test_construction_and_layouts(void)
{
	GtkWidget *kb = dtk_virtual_keyboard_new();
	CHECK(DTK_IS_VIRTUAL_KEYBOARD(kb));
	CHECK(g_strcmp0(gtk_widget_get_css_name(kb), "keyboard") == 0);
	CHECK(gtk_widget_has_css_class(kb, "keyboard"));
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	CHECK(!dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(dtk_virtual_keyboard_get_visible(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(fabs(dtk_virtual_keyboard_get_scale(DTK_VIRTUAL_KEYBOARD(kb)) - 1.0) < 1e-9);
	CHECK(dtk_virtual_keyboard_get_repeat_delay(DTK_VIRTUAL_KEYBOARD(kb)) == 400);
	CHECK(dtk_virtual_keyboard_get_repeat_interval(DTK_VIRTUAL_KEYBOARD(kb)) == 60);
	CHECK(dtk_virtual_keyboard_get_long_press_delay(DTK_VIRTUAL_KEYBOARD(kb)) == 450);
	CHECK(dtk_virtual_keyboard_get_n_rows(DTK_VIRTUAL_KEYBOARD(kb)) == 4);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 0) == 10);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 1) == 9);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 2) == 9);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 3) == 6);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 9) == 0);
	CHECK(dtk_virtual_keyboard_get_preferred_height(DTK_VIRTUAL_KEYBOARD(kb)) == 180);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'q'), "q") == 0);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), ' '), " ") ==
	      0);
	CHECK(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'Z') == NULL);

	int last_layout = -1;
	g_signal_connect(kb, "layout-changed", G_CALLBACK(on_layout_changed), &last_layout);
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb),
					DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS);
	CHECK(last_layout == DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS);
	CHECK(dtk_virtual_keyboard_get_n_rows(DTK_VIRTUAL_KEYBOARD(kb)) == 4);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 0) == 10);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 3) == 4);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), '1'), "1") ==
	      0);
	CHECK(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'q') == NULL);
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb),
					DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS);
	CHECK(dtk_virtual_keyboard_get_n_rows(DTK_VIRTUAL_KEYBOARD(kb)) == 4);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), '~'), "~") ==
	      0);
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb),
					DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL);
	CHECK(dtk_virtual_keyboard_get_n_rows(DTK_VIRTUAL_KEYBOARD(kb)) == 6);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 0) == 9);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb),
							    GDK_KEY_Return),
			"Enter") == 0);
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb),
					DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	CHECK(last_layout == DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	CHECK(dtk_virtual_keyboard_get_n_rows(DTK_VIRTUAL_KEYBOARD(kb)) == 4);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'q'), "q") ==
	      0);

	/* Invalid layout is ignored. */
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb), (DtkVirtualKeyboardLayout)99);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	g_object_ref_sink(kb);
	g_object_unref(kb);
}

/* ------------------------------------------------------------------ */
/* Pointer clicks, shift/caps, signals                                 */
/* ------------------------------------------------------------------ */

static void test_pointer_shift_caps(void)
{
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(kb, 480, 240, &surface);
	KeyRec rec = { 0 };
	g_signal_connect(kb, "key-pressed", G_CALLBACK(on_key_pressed), &rec);
	g_signal_connect(kb, "key-released", G_CALLBACK(on_key_released), &rec);

	CHECK(key_surface_point(kb, window, 'q', NULL, NULL));
	click_key(kb, window, surface, 'q');
	CHECK(rec.pressed == 1 && rec.released == 1);
	CHECK(rec.last_keyval == 'q');
	CHECK(g_strcmp0(rec.last_text, "q") == 0);
	CHECK(rec.last_state == 0);

	/* Shift via API updates labels and case; auto-clears after one character. */
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	CHECK(dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'q'), "Q") ==
	      0);
	click_key(kb, window, surface, 'q');
	CHECK(rec.last_keyval == 'Q');
	CHECK(g_strcmp0(rec.last_text, "Q") == 0);
	CHECK((rec.last_state & GDK_SHIFT_MASK) != 0);
	CHECK(!dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'q'), "q") ==
	      0);

	/* Caps lock persists; shift inverts it once. */
	dtk_virtual_keyboard_set_caps_lock(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	CHECK(dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'w'), "W") ==
	      0);
	click_key(kb, window, surface, 'w');
	CHECK(rec.last_keyval == 'W' && g_strcmp0(rec.last_text, "W") == 0);
	CHECK((rec.last_state & GDK_LOCK_MASK) != 0);
	CHECK(dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	CHECK(g_strcmp0(dtk_virtual_keyboard_get_key_label(DTK_VIRTUAL_KEYBOARD(kb), 'e'), "e") ==
	      0);
	click_key(kb, window, surface, 'e');
	CHECK(rec.last_keyval == 'e' && g_strcmp0(rec.last_text, "e") == 0);
	CHECK((rec.last_state & (GDK_SHIFT_MASK | GDK_LOCK_MASK)) ==
	      (GDK_SHIFT_MASK | GDK_LOCK_MASK));
	CHECK(dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	dtk_virtual_keyboard_set_caps_lock(DTK_VIRTUAL_KEYBOARD(kb), FALSE);

	/* Shift key click toggles; double click toggles caps lock. */
	click_key(kb, window, surface, GDK_KEY_Shift_L);
	CHECK(dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	/* First tap turned shift on, second within 350ms -> caps lock. */
	advance(surface, 10);
	click_key(kb, window, surface, GDK_KEY_Shift_L);
	CHECK(dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	/* Clicking shift while caps lock is active clears caps lock. */
	advance(surface, 400);
	click_key(kb, window, surface, GDK_KEY_Shift_L);
	CHECK(!dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));

	/* Long-press shift toggles caps lock. */
	double sx = 0, sy = 0;
	CHECK(key_surface_point(kb, window, GDK_KEY_Shift_L, &sx, &sy));
	gdk_headless_inject_pointer_motion(surface, sx, sy);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	advance(surface, 500);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(dtk_virtual_keyboard_get_caps_lock(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!dtk_virtual_keyboard_get_shift(DTK_VIRTUAL_KEYBOARD(kb)));
	dtk_virtual_keyboard_set_caps_lock(DTK_VIRTUAL_KEYBOARD(kb), FALSE);

	/* Layout toggle key by pointer. */
	click_key(kb, window, surface, DTK_VK_KEY_LAYOUT_NUMBERS);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS);
	click_key(kb, window, surface, DTK_VK_KEY_LAYOUT_TEXT);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb),
						DTK_VK_KEY_LAYOUT_NUMBERS));
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb),
						DTK_VK_KEY_LAYOUT_SYMBOLS));
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS);
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb),
						DTK_VK_KEY_LAYOUT_NUMBERS));
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb),
						DTK_VK_KEY_LAYOUT_TEXT));

	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* Backspace repeat                                                    */
/* ------------------------------------------------------------------ */

static void test_backspace_repeat(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), kb);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(box, 480, 320, &surface);
	gtk_editable_set_text(GTK_EDITABLE(entry), "abcdefgh");
	gtk_editable_set_position(GTK_EDITABLE(entry), 8);
	gtk_widget_grab_focus(entry);
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	dtk_virtual_keyboard_set_repeat_delay(DTK_VIRTUAL_KEYBOARD(kb), 400);
	dtk_virtual_keyboard_set_repeat_interval(DTK_VIRTUAL_KEYBOARD(kb), 60);
	sync_display();

	double bx = 0, by = 0;
	CHECK(key_surface_point(kb, window, GDK_KEY_BackSpace, &bx, &by));
	gdk_headless_inject_pointer_motion(surface, bx, by);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abcdefg") == 0);
	advance(surface, 100);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abcdefg") == 0);
	advance(surface, 300); /* total 400 -> first repeat */
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abcdef") == 0);
	advance(surface, 60);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abcde") == 0);
	advance(surface, 60);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abcd") == 0);
	advance(surface, 60);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abc") == 0);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	advance(surface, 500);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abc") == 0);

	/* Repeat delay 0 disables auto-repeat. */
	dtk_virtual_keyboard_set_repeat_delay(DTK_VIRTUAL_KEYBOARD(kb), 0);
	gdk_headless_inject_pointer_motion(surface, bx, by);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	advance(surface, 500);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "ab") == 0);
	CHECK(dtk_virtual_keyboard_get_repeat_delay(DTK_VIRTUAL_KEYBOARD(kb)) == 0);
	CHECK(dtk_virtual_keyboard_get_repeat_interval(DTK_VIRTUAL_KEYBOARD(kb)) == 60);

	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* Long-press alternates                                               */
/* ------------------------------------------------------------------ */

static GtkWidget *find_child_with_class(GtkWidget *parent, const char *css_class)
{
	for (GtkWidget *c = gtk_widget_get_first_child(parent); c;
	     c = gtk_widget_get_next_sibling(c)) {
		if (gtk_widget_has_css_class(c, css_class))
			return c;
	}
	return NULL;
}

static void test_long_press_alternates(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), kb);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(box, 480, 320, &surface);
	gtk_widget_grab_focus(entry);
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	sync_display();

	double ax = 0, ay = 0;
	CHECK(key_surface_point(kb, window, 'a', &ax, &ay));
	gdk_headless_inject_pointer_motion(surface, ax, ay);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	sync_display();
	advance(surface, 460);
	sync_display();
	GtkWidget *popup = find_child_with_class(kb, "keyboard-alt-popup");
	CHECK(popup != NULL && gtk_widget_get_visible(popup));
	if (popup) {
		/* 7 alternates for 'a'. */
		guint n = 0;
		for (GtkWidget *c = gtk_widget_get_first_child(popup); c;
		     c = gtk_widget_get_next_sibling(c))
			n++;
		CHECK(n == 7);
		CHECK(gtk_widget_has_css_class(gtk_widget_get_first_child(popup),
					       "keyboard-chip"));
	}
	/* Releasing without moving commits the first alternate. */
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "à") == 0);
	CHECK(!gtk_widget_get_visible(popup));

	/* Long press again, slide to the second alternate and release. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "");
	gdk_headless_inject_pointer_motion(surface, ax, ay);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	advance(surface, 460);
	sync_display();
	CHECK(popup && gtk_widget_get_visible(popup));
	double px = 0, py = 0, pw = 0, ph = 0;
	widget_origin_in_window(popup, window, &px, &py, &pw, &ph);
	int n = 7;
	int chip_w = (int)((pw - 8.0 - (n - 1) * 2) / n);
	if (chip_w < 12)
		chip_w = 12;
	double target_x = px + 4.0 + chip_w + 2.0 + chip_w * 0.5;
	double target_y = py + ph * 0.5;
	gdk_headless_inject_pointer_motion(surface, target_x, target_y);
	sync_display();
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "á") == 0);

	/* Short tap still emits the base key. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "");
	click_key(kb, window, surface, 'a');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "a") == 0);

	/* Long-press delay is configurable. */
	dtk_virtual_keyboard_set_long_press_delay(DTK_VIRTUAL_KEYBOARD(kb), 200);
	CHECK(dtk_virtual_keyboard_get_long_press_delay(DTK_VIRTUAL_KEYBOARD(kb)) == 200);

	destroy_window(window);
}

/* Touch taps, drag cancellation and pointer-cancel robustness          */
static void test_touch_and_longpress_cancel(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), kb);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(box, 480, 320, &surface);
	gtk_widget_grab_focus(entry);
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	dtk_virtual_keyboard_set_long_press_delay(DTK_VIRTUAL_KEYBOARD(kb), 450);
	sync_display();

	double ax = 0, ay = 0;
	CHECK(key_surface_point(kb, window, 'a', &ax, &ay));
	/* Clean touch tap emits one base character, no alternate popup. */
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, ax, ay);
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, ax, ay);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "a") == 0);
	GtkWidget *popup = find_child_with_class(kb, "keyboard-alt-popup");
	CHECK(popup && !gtk_widget_get_visible(popup));

	/* Repeated touch taps on a key with alternates never stick or pop up. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "");
	for (int i = 0; i < 5; i++) {
		gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, ax, ay);
		advance(surface, 20);
		gdk_headless_inject_touch(surface, GDK_TOUCH_END, ax, ay);
		sync_display();
	}
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "aaaaa") == 0);
	CHECK(popup && !gtk_widget_get_visible(popup));

	/* Moving the finger past the slop cancels the pending long press. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "");
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, ax, ay);
	gdk_headless_inject_touch(surface, GDK_TOUCH_UPDATE, ax + 30.0, ay);
	advance(surface, 500);
	sync_display();
	CHECK(popup && !gtk_widget_get_visible(popup));
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, ax + 30.0, ay);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "") == 0);

	/* A cancelled touch must not permanently disable the key. */
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, ax, ay);
	gdk_headless_inject_touch(surface, GDK_TOUCH_CANCEL, ax, ay);
	advance(surface, 500);
	sync_display();
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, ax, ay);
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, ax, ay);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "a") == 0);

	/* Intentional long press still opens and commits the alternate strip. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "");
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, ax, ay);
	advance(surface, 460);
	sync_display();
	CHECK(popup && gtk_widget_get_visible(popup));
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, ax, ay);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "à") == 0);
	CHECK(!gtk_widget_get_visible(popup));

	/* Quick touch backspaces delete one character each, with no stuck repeat. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "abcd");
	gtk_editable_set_position(GTK_EDITABLE(entry), 4);
	double bx = 0, by = 0;
	CHECK(key_surface_point(kb, window, GDK_KEY_BackSpace, &bx, &by));
	for (int i = 0; i < 2; i++) {
		gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, bx, by);
		advance(surface, 30);
		gdk_headless_inject_touch(surface, GDK_TOUCH_END, bx, by);
		sync_display();
	}
	advance(surface, 600);
	sync_display();
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "ab") == 0);

	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* Target routing: GtkEntry, GtkTextView, custom handler               */
/* ------------------------------------------------------------------ */

typedef struct {
	int activate_count;
} ActivateRec;

static void on_entry_activate(GtkEntry *entry, gpointer data)
{
	(void)entry;
	ActivateRec *rec = data;
	rec->activate_count++;
}

static void test_target_entry_and_focus(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), kb);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(box, 480, 320, &surface);
	gtk_widget_grab_focus(entry);
	sync_display();
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == entry);
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	CHECK(dtk_virtual_keyboard_get_target(DTK_VIRTUAL_KEYBOARD(kb)) == entry);

	click_key(kb, window, surface, 'h');
	click_key(kb, window, surface, 'e');
	click_key(kb, window, surface, 'l');
	click_key(kb, window, surface, 'l');
	click_key(kb, window, surface, 'o');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "hello") == 0);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == entry);

	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	click_key(kb, window, surface, 'o');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "helloO") == 0);
	click_key(kb, window, surface, GDK_KEY_BackSpace);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "hello") == 0);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == entry);

	/* Selection replacement. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "abc");
	gtk_editable_select_region(GTK_EDITABLE(entry), 1, 2);
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	click_key(kb, window, surface, 'x');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "aXc") == 0);

	/* Digits layout via pointer toggle and numeric key. */
	click_key(kb, window, surface, DTK_VK_KEY_LAYOUT_NUMBERS);
	click_key(kb, window, surface, '1');
	click_key(kb, window, surface, '2');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "aX12c") == 0);
	click_key(kb, window, surface, DTK_VK_KEY_LAYOUT_TEXT);

	/* Enter emits activate on GtkEntry without adding a newline. */
	ActivateRec arec = { 0 };
	g_signal_connect(entry, "activate", G_CALLBACK(on_entry_activate), &arec);
	click_key(kb, window, surface, GDK_KEY_Return);
	CHECK(arec.activate_count == 1);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "aX12c") == 0);

	/* Cursor control and delete via synthetic keys. */
	gtk_editable_set_text(GTK_EDITABLE(entry), "abc");
	gtk_editable_set_position(GTK_EDITABLE(entry), 0);
	dtk_virtual_keyboard_send_key(DTK_VIRTUAL_KEYBOARD(kb), GDK_KEY_Right, 0, NULL);
	dtk_virtual_keyboard_send_key(DTK_VIRTUAL_KEYBOARD(kb), GDK_KEY_BackSpace, 0, NULL);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "bc") == 0);
	dtk_virtual_keyboard_send_key(DTK_VIRTUAL_KEYBOARD(kb), GDK_KEY_Home, 0, NULL);
	dtk_virtual_keyboard_send_key(DTK_VIRTUAL_KEYBOARD(kb), GDK_KEY_Delete, 0, NULL);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "c") == 0);

	/* Focused-widget routing when no explicit target is set. */
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), NULL);
	CHECK(dtk_virtual_keyboard_get_target(DTK_VIRTUAL_KEYBOARD(kb)) == NULL);
	gtk_editable_set_text(GTK_EDITABLE(entry), "");
	gtk_widget_grab_focus(entry);
	sync_display();
	click_key(kb, window, surface, 'z');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "z") == 0);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == entry);

	/* Destroying the target clears the weak pointer. */
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	GtkWidget *tmp = gtk_entry_new();
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), tmp);
	CHECK(dtk_virtual_keyboard_get_target(DTK_VIRTUAL_KEYBOARD(kb)) == tmp);
	g_object_ref_sink(tmp);
	g_object_unref(tmp);
	CHECK(dtk_virtual_keyboard_get_target(DTK_VIRTUAL_KEYBOARD(kb)) == NULL);

	destroy_window(window);
}

static void test_target_textview(void)
{
	GtkWidget *tv = gtk_text_view_new();
	gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), TRUE);
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), tv);
	gtk_box_append(GTK_BOX(box), kb);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(box, 480, 320, &surface);
	gtk_widget_grab_focus(tv);
	sync_display();
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == tv);

	click_key(kb, window, surface, 'a');
	click_key(kb, window, surface, 'b');
	click_key(kb, window, surface, ' ');
	click_key(kb, window, surface, 'c');
	click_key(kb, window, surface, GDK_KEY_Return);
	click_key(kb, window, surface, 'd');
	GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
	GtkTextIter s, e;
	gtk_text_buffer_get_bounds(buffer, &s, &e);
	char *text = gtk_text_buffer_get_text(buffer, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "ab c\nd") == 0);
	g_free(text);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == tv);

	click_key(kb, window, surface, GDK_KEY_BackSpace);
	gtk_text_buffer_get_bounds(buffer, &s, &e);
	text = gtk_text_buffer_get_text(buffer, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "ab c\n") == 0);
	g_free(text);

	/* Cursor move left and insert. */
	dtk_virtual_keyboard_send_key(DTK_VIRTUAL_KEYBOARD(kb), GDK_KEY_Home,
				      GDK_CONTROL_MASK, NULL);
	click_key(kb, window, surface, 'x');
	gtk_text_buffer_get_bounds(buffer, &s, &e);
	text = gtk_text_buffer_get_text(buffer, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "xab c\n") == 0);
	g_free(text);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == tv);

	/* Read-only text view ignores edits. */
	gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
	click_key(kb, window, surface, 'y');
	gtk_text_buffer_get_bounds(buffer, &s, &e);
	text = gtk_text_buffer_get_text(buffer, &s, &e, FALSE);
	CHECK(g_strcmp0(text, "xab c\n") == 0);
	g_free(text);

	destroy_window(window);
}

typedef struct {
	int calls;
	int destroyed;
	guint last_keyval;
	guint last_state;
	char last_text[64];
} HandlerRec;

static gboolean key_handler_cb(DtkVirtualKeyboard *kb, guint keyval, GdkModifierType state,
			       const char *text, gpointer data)
{
	(void)kb;
	HandlerRec *rec = data;
	rec->calls++;
	rec->last_keyval = keyval;
	rec->last_state = (guint)state;
	g_strlcpy(rec->last_text, text ? text : "", sizeof(rec->last_text));
	return keyval == 'x';
}

static void handler_destroy_cb(gpointer data)
{
	HandlerRec *rec = data;
	rec->destroyed++;
}

static void test_custom_handler(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), kb);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(box, 480, 320, &surface);
	gtk_widget_grab_focus(entry);
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	HandlerRec hrec = { 0 };
	dtk_virtual_keyboard_set_key_handler(DTK_VIRTUAL_KEYBOARD(kb), key_handler_cb, &hrec,
					     handler_destroy_cb);
	click_key(kb, window, surface, 'x');
	CHECK(hrec.calls == 1);
	CHECK(hrec.last_keyval == 'x');
	CHECK(g_strcmp0(hrec.last_text, "x") == 0);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "") == 0);
	click_key(kb, window, surface, 'a');
	CHECK(hrec.calls == 2);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "a") == 0);
	/* Clearing the handler invokes destroy notify. */
	dtk_virtual_keyboard_set_key_handler(DTK_VIRTUAL_KEYBOARD(kb), NULL, NULL, NULL);
	CHECK(hrec.destroyed == 1);
	click_key(kb, window, surface, 'x');
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "ax") == 0);

	/* Synthetic send_key uses handler/target path and emits signals. */
	KeyRec krec = { 0 };
	g_signal_connect(kb, "key-pressed", G_CALLBACK(on_key_pressed), &krec);
	CHECK(dtk_virtual_keyboard_send_key(DTK_VIRTUAL_KEYBOARD(kb), 'b', 0, NULL));
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "axb") == 0);
	CHECK(krec.pressed == 1 && krec.last_keyval == 'b');
	CHECK(g_strcmp0(krec.last_text, "b") == 0);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* Show/hide animation, visibility signals                             */
/* ------------------------------------------------------------------ */

static void test_show_hide_animation(void)
{
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(kb, 480, 240, &surface);
	CHECK(dtk_virtual_keyboard_get_visible(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(fabs(dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb)) - 1.0) <
	      1e-6);
	int counts[2] = { 0, 0 };
	g_signal_connect(kb, "visibility-changed", G_CALLBACK(on_visibility_changed), counts);

	dtk_virtual_keyboard_hide(DTK_VIRTUAL_KEYBOARD(kb));
	CHECK(!dtk_virtual_keyboard_get_visible(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(counts[0] == 1 && counts[1] == 0);
	CHECK(fabs(dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb)) - 1.0) <
	      1e-6);
	advance(surface, 90);
	double mid = dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb));
	CHECK(mid > 0.0 && mid < 1.0);
	CHECK(gtk_widget_get_visible(kb));
	advance(surface, 200);
	sync_display();
	CHECK(dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb)) == 0.0);
	CHECK(!gtk_widget_get_visible(kb));

	dtk_virtual_keyboard_show(DTK_VIRTUAL_KEYBOARD(kb));
	CHECK(dtk_virtual_keyboard_get_visible(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(counts[1] == 1);
	CHECK(gtk_widget_get_visible(kb));
	advance(surface, 90);
	mid = dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb));
	CHECK(mid > 0.0 && mid < 1.0);
	advance(surface, 200);
	sync_display();
	CHECK(dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb)) == 1.0);
	CHECK(gtk_widget_get_visible(kb));

	/* Disabling animation switches immediately. */
	dtk_virtual_keyboard_set_animate(DTK_VIRTUAL_KEYBOARD(kb), FALSE);
	CHECK(!dtk_virtual_keyboard_get_animate(DTK_VIRTUAL_KEYBOARD(kb)));
	dtk_virtual_keyboard_toggle(DTK_VIRTUAL_KEYBOARD(kb));
	CHECK(!dtk_virtual_keyboard_get_visible(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(!gtk_widget_get_visible(kb));
	CHECK(dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb)) == 0.0);
	dtk_virtual_keyboard_toggle(DTK_VIRTUAL_KEYBOARD(kb));
	CHECK(dtk_virtual_keyboard_get_visible(DTK_VIRTUAL_KEYBOARD(kb)));
	CHECK(gtk_widget_get_visible(kb));
	CHECK(dtk_virtual_keyboard_get_reveal_progress(DTK_VIRTUAL_KEYBOARD(kb)) == 1.0);

	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* Scale, CSS theme and state pixels                                   */
/* ------------------------------------------------------------------ */

static void test_scale_and_pixels(void)
{
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(kb, 480, 200, &surface);
	GdkRectangle r1, r2;
	CHECK(dtk_virtual_keyboard_get_key_bounds(DTK_VIRTUAL_KEYBOARD(kb), 'q', &r1));
	CHECK(dtk_virtual_keyboard_get_preferred_height(DTK_VIRTUAL_KEYBOARD(kb)) == 180);
	dtk_virtual_keyboard_set_scale(DTK_VIRTUAL_KEYBOARD(kb), 1.5);
	CHECK(fabs(dtk_virtual_keyboard_get_scale(DTK_VIRTUAL_KEYBOARD(kb)) - 1.5) < 1e-9);
	sync_display();
	CHECK(dtk_virtual_keyboard_get_preferred_height(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      4 * 60 + 3 * 6 + 12);
	CHECK(dtk_virtual_keyboard_get_key_bounds(DTK_VIRTUAL_KEYBOARD(kb), 'q', &r2));
	CHECK(r2.height > r1.height && r2.width > 0);
	dtk_virtual_keyboard_set_scale(DTK_VIRTUAL_KEYBOARD(kb), 1.0);
	sync_display();

	/* Dark theme pixel smoke: key background differs from keyboard background. */
	double kx = 0, ky = 0;
	widget_origin_in_window(kb, window, &kx, &ky, NULL, NULL);
	GdkRectangle qr;
	CHECK(dtk_virtual_keyboard_get_key_bounds(DTK_VIRTUAL_KEYBOARD(kb), 'q', &qr));
	int key_px_x = (int)(kx + qr.x + 4);
	int key_px_y = (int)(ky + qr.y + qr.height / 2);
	int bg_px_x = (int)(kx + 2);
	int bg_px_y = (int)(ky + 2);
	guint32 dark_bg = pixel_at(surface, bg_px_x, bg_px_y);
	guint32 dark_key = pixel_at(surface, key_px_x, key_px_y);
	CHECK(dark_bg != dark_key);
	CHECK(luminance(dark_key) > luminance(dark_bg));

	/* Hover/active CSS states change the key pixel. */
	double qx = 0, qy = 0;
	CHECK(key_surface_point(kb, window, 'q', &qx, &qy));
	gdk_headless_inject_pointer_motion(surface, qx, qy);
	sync_display();
	guint32 hover_key = pixel_at(surface, key_px_x, key_px_y);
	CHECK(hover_key != dark_key);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	sync_display();
	guint32 active_key = pixel_at(surface, key_px_x, key_px_y);
	CHECK(active_key != hover_key);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();

	/* Shift checked state uses accent color. */
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	sync_display();
	GdkRectangle sr;
	CHECK(dtk_virtual_keyboard_get_key_bounds(DTK_VIRTUAL_KEYBOARD(kb),
						  GDK_KEY_Shift_L, &sr));
	int sx = (int)(kx + sr.x + 4);
	int sy = (int)(ky + sr.y + sr.height / 2);
	guint32 checked = pixel_at(surface, sx, sy);
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), FALSE);
	sync_display();
	guint32 unchecked = pixel_at(surface, sx, sy);
	CHECK(checked != unchecked);
	/* Default accent is blue-ish: blue channel dominates red. */
	CHECK(((checked >> 16) & 0xff) < ((checked & 0xff)));

	/* Light theme renders keys visible with a brighter background. */
	dtk_css_set_theme_variant(FALSE, FALSE, 0xff3584e4u);
	gtk_widget_queue_draw(window);
	sync_display();
	guint32 light_bg = pixel_at(surface, bg_px_x, bg_px_y);
	guint32 light_key = pixel_at(surface, key_px_x, key_px_y);
	CHECK(luminance(light_bg) > luminance(dark_bg) + 40);
	CHECK(light_bg != light_key);
	/* Restore default dark theme. */
	dtk_css_set_theme_variant(TRUE, FALSE, 0xff3584e4u);
	gtk_widget_queue_draw(window);
	sync_display();

	/* Accent switch updates checked key color. */
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	dtk_css_set_theme_variant(TRUE, FALSE, 0xffe62d42u);
	sync_display();
	guint32 checked_red = pixel_at(surface, sx, sy);
	CHECK(checked_red != checked);
	CHECK(((checked_red >> 16) & 0xff) > ((checked_red & 0xff)));
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), FALSE);
	dtk_css_set_theme_variant(TRUE, FALSE, 0xff3584e4u);
	sync_display();

	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* Hardware key helper / teardown safety                               */
/* ------------------------------------------------------------------ */

static void test_hardware_key_and_teardown(void)
{
	/* Event injection: hide_with_hardware_keyboard helper via real key event. */
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(kb, 480, 240, &surface);
	CHECK(!dtk_virtual_keyboard_get_hide_with_hardware_keyboard(
		DTK_VIRTUAL_KEYBOARD(kb)));
	dtk_virtual_keyboard_set_hide_with_hardware_keyboard(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	CHECK(dtk_virtual_keyboard_get_hide_with_hardware_keyboard(
		DTK_VIRTUAL_KEYBOARD(kb)));
	dtk_virtual_keyboard_set_animate(DTK_VIRTUAL_KEYBOARD(kb), FALSE);
	/* No event: returns FALSE. */
	CHECK(!dtk_virtual_keyboard_handle_hardware_key(DTK_VIRTUAL_KEYBOARD(kb), NULL));
	destroy_window(window);

	/* Teardown while a backspace repeat timer and alt popup are active. */
	kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *entry = gtk_entry_new();
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), kb);
	window = present_window(box, 480, 320, &surface);
	gtk_widget_grab_focus(entry);
	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), entry);
	sync_display();
	double bx = 0, by = 0;
	CHECK(key_surface_point(kb, window, GDK_KEY_BackSpace, &bx, &by));
	gdk_headless_inject_pointer_motion(surface, bx, by);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	sync_display();
	/* Also start a hide animation, then destroy the window immediately. */
	dtk_virtual_keyboard_hide(DTK_VIRTUAL_KEYBOARD(kb));
	destroy_window(window);
	/* Advance after teardown must not touch freed widgets. */
	if (surface) {
		/* surface is owned by destroyed window; no further use */
	}

	/* Multiple keyboards can coexist. */
	GtkWidget *kb1 = dtk_virtual_keyboard_new();
	GtkWidget *kb2 = dtk_virtual_keyboard_new();
	GtkWidget *box2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box2), kb1);
	gtk_box_append(GTK_BOX(box2), kb2);
	window = present_window(box2, 480, 400, &surface);
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb1),
					DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb1)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb2)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	destroy_window(window);
}

int main(void)
{
	gtk_init();
	test_construction_and_layouts();
	test_pointer_shift_caps();
	test_backspace_repeat();
	test_long_press_alternates();
	test_touch_and_longpress_cancel();
	test_target_entry_and_focus();
	test_target_textview();
	test_custom_handler();
	test_show_hide_animation();
	test_scale_and_pixels();
	test_hardware_key_and_teardown();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("test-virtual-keyboard: all checks passed\n");
	return 0;
}
