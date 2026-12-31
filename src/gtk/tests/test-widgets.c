/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Unit tests for GtkWidget ownership/layout, GtkBox, GtkLabel, GtkButton, GtkWindow and headless input. */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"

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
			if (p != 0xff353535u)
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

static void check_bounds(GtkWidget *widget, GtkWidget *root, float x, float y, float w, float h)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, root, &b)) {
		fprintf(stderr, "FAIL compute_bounds failed\n");
		failures++;
		return;
	}
	if (b.origin.x != x || b.origin.y != y || b.size.width != w || b.size.height != h) {
		fprintf(stderr, "FAIL bounds: got (%.0f,%.0f %.0fx%.0f) expected (%.0f,%.0f %.0fx%.0f)\n",
			b.origin.x, b.origin.y, b.size.width, b.size.height, x, y, w, h);
		failures++;
	}
}

static int clicked;
static int activated;
static void on_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	clicked++;
	gtk_label_set_text(GTK_LABEL(data), "Clicked");
}
static void on_activate(GtkButton *button, gpointer data)
{
	(void)button;
	(void)data;
	activated++;
}

/* ------------------------------------------------------------------ */

static void test_ownership_and_properties(void)
{
	GtkWidget *label = gtk_label_new("Hi");
	GtkWidget *button = gtk_button_new_with_label("Go");
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	GtkWidget *window = gtk_window_new();

	CHECK(gtk_is_initialized());
	CHECK(g_object_is_floating(label));
	CHECK(g_object_is_floating(button));
	CHECK(g_object_is_floating(box));
	CHECK(!g_object_is_floating(window));
	CHECK(gtk_widget_get_visible(label));
	CHECK(gtk_widget_get_visible(button));
	CHECK(gtk_widget_get_visible(box));
	CHECK(!gtk_widget_get_visible(window));

	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	CHECK(!g_object_is_floating(label));
	CHECK(!g_object_is_floating(button));
	gtk_window_set_child(GTK_WINDOW(window), box);
	CHECK(!g_object_is_floating(box));
	CHECK(gtk_widget_get_parent(label) == box);
	CHECK(gtk_widget_get_parent(button) == box);
	CHECK(gtk_widget_get_parent(box) == window);
	CHECK(gtk_widget_get_parent(window) == NULL);
	CHECK(gtk_widget_get_root(label) == (GtkRoot *)(void *)window);
	CHECK(gtk_widget_get_native(label) == (GtkNative *)(void *)window);
	CHECK(gtk_window_get_child(GTK_WINDOW(window)) == box);

	gtk_window_set_title(GTK_WINDOW(window), "Title");
	CHECK(g_strcmp0(gtk_window_get_title(GTK_WINDOW(window)), "Title") == 0);
	int dw = 0, dh = 0;
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 200);
	gtk_window_get_default_size(GTK_WINDOW(window), &dw, &dh);
	CHECK(dw == 300 && dh == 200);

	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "Hi") == 0);
	gtk_label_set_label(GTK_LABEL(label), "Hello");
	CHECK(g_strcmp0(gtk_label_get_label(GTK_LABEL(label)), "Hello") == 0);
	gtk_label_set_text(GTK_LABEL(label), "Hello");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "Hello") == 0);

	CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), "Go") == 0);
	gtk_button_set_label(GTK_BUTTON(button), "Press");
	CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), "Press") == 0);
	CHECK(gtk_button_get_has_frame(GTK_BUTTON(button)));
	gtk_button_set_has_frame(GTK_BUTTON(button), FALSE);
	CHECK(!gtk_button_get_has_frame(GTK_BUTTON(button)));
	gtk_button_set_has_frame(GTK_BUTTON(button), TRUE);
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) != NULL);
	CHECK(GTK_IS_LABEL(gtk_button_get_child(GTK_BUTTON(button))));

	/* properties via GObject */
	g_object_set(button, "label", "Prop", NULL);
	CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), "Prop") == 0);
	g_object_set(window, "title", "PropTitle", NULL);
	CHECK(g_strcmp0(gtk_window_get_title(GTK_WINDOW(window)), "PropTitle") == 0);
	g_object_set(box, "spacing", 7, NULL);
	CHECK(gtk_box_get_spacing(GTK_BOX(box)) == 7);
	g_object_set(box, "homogeneous", TRUE, NULL);
	CHECK(gtk_box_get_homogeneous(GTK_BOX(box)));
	gtk_box_set_homogeneous(GTK_BOX(box), FALSE);
	CHECK(!gtk_box_get_homogeneous(GTK_BOX(box)));
	g_object_set(label, "label", "ViaProp", NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "ViaProp") == 0);

	gtk_widget_set_visible(button, FALSE);
	CHECK(!gtk_widget_get_visible(button));
	gtk_widget_set_visible(button, TRUE);
	CHECK(gtk_widget_get_visible(button));
	gtk_widget_set_sensitive(button, FALSE);
	CHECK(!gtk_widget_get_sensitive(button));
	CHECK(!gtk_widget_is_sensitive(button));
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_INSENSITIVE) != 0);
	gtk_widget_set_sensitive(button, TRUE);
	CHECK(gtk_widget_is_sensitive(button));

	gtk_widget_set_hexpand(label, TRUE);
	CHECK(gtk_widget_get_hexpand(label));
	gtk_widget_set_vexpand(label, TRUE);
	CHECK(gtk_widget_get_vexpand(label));
	gtk_widget_set_halign(label, GTK_ALIGN_START);
	CHECK(gtk_widget_get_halign(label) == GTK_ALIGN_START);
	gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
	CHECK(gtk_widget_get_valign(label) == GTK_ALIGN_CENTER);
	gtk_widget_set_size_request(label, 90, 30);
	int mw = 0, mh = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &mw, NULL, NULL, NULL);
	CHECK(mw >= 90);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &mh, NULL, NULL, NULL);
	CHECK(mh >= 30);
	gtk_widget_set_size_request(label, -1, -1);
	gtk_widget_set_margin_start(label, 4);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 8);
	CHECK(gtk_widget_get_margin_start(label) == 4);
	CHECK(gtk_widget_get_margin_end(label) == 6);
	CHECK(gtk_widget_get_margin_top(label) == 2);
	CHECK(gtk_widget_get_margin_bottom(label) == 8);
	gtk_widget_set_margin_start(label, 0);
	gtk_widget_set_margin_end(label, 0);
	gtk_widget_set_margin_top(label, 0);
	gtk_widget_set_margin_bottom(label, 0);

	CHECK(g_strcmp0(gtk_widget_get_css_name(label), "label") == 0);
	CHECK(g_strcmp0(gtk_widget_get_css_name(button), "button") == 0);
	CHECK(g_strcmp0(gtk_widget_get_css_name(box), "box") == 0);
	CHECK(g_strcmp0(gtk_widget_get_css_name(window), "window") == 0);
	gtk_widget_set_css_name(label, "custom-label");
	CHECK(g_strcmp0(gtk_widget_get_css_name(label), "custom-label") == 0);
	gtk_widget_add_css_class(button, "suggested-action");
	CHECK(gtk_widget_has_css_class(button, "suggested-action"));
	gtk_widget_add_css_class(button, "suggested-action");
	gtk_widget_remove_css_class(button, "suggested-action");
	CHECK(!gtk_widget_has_css_class(button, "suggested-action"));

	GdkRGBA color;
	gtk_widget_get_color(label, &color);
	CHECK(color.alpha == 1.0f && color.red > 0.9f && color.green > 0.9f && color.blue > 0.9f);
	gtk_widget_set_opacity(label, 0.5);
	CHECK(gtk_widget_get_opacity(label) > 0.49 && gtk_widget_get_opacity(label) < 0.51);
	gtk_widget_set_opacity(label, 1.0);

	/* destroy window releases the whole tree */
	gpointer weak_label = label;
	gpointer weak_button = button;
	gpointer weak_box = box;
	g_object_add_weak_pointer(G_OBJECT(label), &weak_label);
	g_object_add_weak_pointer(G_OBJECT(button), &weak_button);
	g_object_add_weak_pointer(G_OBJECT(box), &weak_box);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak_label == NULL);
	CHECK(weak_button == NULL);
	CHECK(weak_box == NULL);
}

static void test_box_layout(void)
{
	/* vertical */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	CHECK(gtk_widget_get_width(window) == 200 && gtk_widget_get_height(window) == 100);
	check_bounds(box, window, 0, 0, 200, 100);
	check_bounds(label, window, 0, 0, 200, 18);
	check_bounds(button, window, 0, 28, 200, 34);

	/* text change invalidates layout and repaints */
	int non_bg = 0;
	guint32 hash_before = hash_surface(surface, &non_bg);
	CHECK(non_bg > 50);
	CHECK(pixel_window(surface, 2, 2) == 0xff353535u);
	gtk_label_set_text(GTK_LABEL(label), "A\nB");
	gdk_display_sync(display);
	guint32 hash_after = hash_surface(surface, NULL);
	CHECK(hash_after != hash_before);
	check_bounds(label, window, 0, 0, 200, 36);
	check_bounds(button, window, 0, 46, 200, 34);
	gtk_window_destroy(GTK_WINDOW(window));

	/* horizontal */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 60);
	box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *a = gtk_label_new("A");
	GtkWidget *bb = gtk_label_new("BB");
	gtk_box_append(GTK_BOX(box), a);
	gtk_box_append(GTK_BOX(box), bb);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	check_bounds(a, window, 0, 0, 10, 60);
	check_bounds(bb, window, 18, 0, 20, 60);
	gtk_window_destroy(GTK_WINDOW(window));

	/* homogeneous */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 40);
	box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_set_homogeneous(GTK_BOX(box), TRUE);
	GtkWidget *c1 = gtk_label_new("A");
	GtkWidget *c2 = gtk_label_new("B");
	GtkWidget *c3 = gtk_label_new("C");
	gtk_box_append(GTK_BOX(box), c1);
	gtk_box_append(GTK_BOX(box), c2);
	gtk_box_append(GTK_BOX(box), c3);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	check_bounds(c1, window, 0, 0, 100, 40);
	check_bounds(c2, window, 100, 0, 100, 40);
	check_bounds(c3, window, 200, 0, 100, 40);
	gtk_window_destroy(GTK_WINDOW(window));

	/* expand distribution + prepend/remove */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 40);
	box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *e1 = gtk_label_new("A");
	GtkWidget *e2 = gtk_label_new("B");
	gtk_widget_set_hexpand(e2, TRUE);
	gtk_box_append(GTK_BOX(box), e1);
	gtk_box_prepend(GTK_BOX(box), e2);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	/* order now: e2 (expanding) then e1 */
	check_bounds(e2, window, 0, 0, 190, 40);
	check_bounds(e1, window, 190, 0, 10, 40);
	gtk_box_remove(GTK_BOX(box), e2);
	gdk_display_sync(display);
	check_bounds(e1, window, 0, 0, 10, 40);
	gtk_window_destroy(GTK_WINDOW(window));

	/* margins */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 50);
	box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *m = gtk_label_new("A");
	gtk_widget_set_margin_start(m, 5);
	gtk_widget_set_margin_end(m, 10);
	gtk_widget_set_margin_top(m, 3);
	gtk_widget_set_margin_bottom(m, 4);
	gtk_box_append(GTK_BOX(box), m);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	check_bounds(m, window, 5, 3, 85, 18);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_button_events(void)
{
	clicked = 0;
	activated = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	g_signal_connect(button, "clicked", G_CALLBACK(on_clicked), label);
	g_signal_connect(button, "activate", G_CALLBACK(on_activate), NULL);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);

	graphene_rect_t b;
	CHECK(gtk_widget_compute_bounds(button, window, &b));
	double cx = b.origin.x + b.size.width / 2.0;
	double cy = b.origin.y + b.size.height / 2.0;
	int non_bg = 0;
	guint32 hash_base = hash_surface(surface, &non_bg);
	CHECK(non_bg > 100);

	/* picking and contains */
	CHECK(gtk_widget_pick(window, cx, cy, GTK_PICK_DEFAULT) == button);
	CHECK(gtk_widget_pick(window, 10.0, 5.0, GTK_PICK_DEFAULT) == label);
	CHECK(gtk_widget_pick(window, 10.0, 200.0, GTK_PICK_DEFAULT) == box);
	CHECK(gtk_widget_contains(button, 1.0, 1.0));
	CHECK(!gtk_widget_contains(button, -1.0, 1.0));
	CHECK(!gtk_widget_contains(button, (double)gtk_widget_get_width(button), 1.0));
	graphene_point_t pt, out_pt;
	CHECK(gtk_widget_compute_point(button, window, &GRAPHENE_POINT_INIT(0, 0), &out_pt));
	pt = GRAPHENE_POINT_INIT(b.origin.x, b.origin.y);
	CHECK(out_pt.x == pt.x && out_pt.y == pt.y);

	/* hover */
	gdk_headless_inject_pointer_motion(surface, cx, cy);
	gdk_display_sync(display);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_PRELIGHT) != 0);
	guint32 hash_hover = hash_surface(surface, NULL);
	CHECK(hash_hover != hash_base);

	/* press activates, release clicks */
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_display_sync(display);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_ACTIVE) != 0);
	guint32 hash_pressed = hash_surface(surface, NULL);
	CHECK(hash_pressed != hash_hover);
	CHECK(clicked == 0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(clicked == 1 && activated == 1);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_ACTIVE) == 0);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_PRELIGHT) != 0);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "Clicked") == 0);
	guint32 hash_after = hash_surface(surface, NULL);
	CHECK(hash_after != hash_pressed);
	CHECK(hash_after != hash_base);

	/* press inside, drag out, release outside -> cancelled */
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, 5.0, 200.0);
	gdk_display_sync(display);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_ACTIVE) == 0);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_PRELIGHT) == 0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(clicked == 1 && activated == 1);

	/* press outside, release over button -> no click */
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, cx, cy);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(clicked == 1);

	/* secondary button does not click */
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_SECONDARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_SECONDARY, FALSE);
	gdk_display_sync(display);
	CHECK(clicked == 1);

	/* disabled button ignores hover and clicks */
	gtk_widget_set_sensitive(button, FALSE);
	gdk_headless_inject_pointer_motion(surface, 5.0, 200.0);
	gdk_headless_inject_pointer_motion(surface, cx, cy);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(clicked == 1);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_PRELIGHT) == 0);
	CHECK(gtk_widget_pick(window, cx, cy, GTK_PICK_DEFAULT) != button);
	gtk_widget_set_sensitive(button, TRUE);
	gdk_headless_inject_pointer_motion(surface, cx, cy);
	gdk_display_sync(display);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_PRELIGHT) != 0);

	/* touch maps to click */
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, cx, cy);
	gdk_display_sync(display);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_ACTIVE) != 0);
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, cx, cy);
	gdk_display_sync(display);
	CHECK(clicked == 2 && activated == 2);

	/* touch cancel does not click */
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, cx, cy);
	gdk_headless_inject_touch(surface, GDK_TOUCH_CANCEL, cx, cy);
	gdk_display_sync(display);
	CHECK(clicked == 2);
	CHECK((gtk_widget_get_state_flags(button) & GTK_STATE_FLAG_ACTIVE) == 0);

	/* damage reported by last present is non-empty */
	GdkRectangle damage;
	CHECK(gdk_headless_surface_get_last_damage(surface, &damage));
	CHECK(damage.width > 0 && damage.height > 0);

	gpointer weak_label = label;
	gpointer weak_button = button;
	g_object_add_weak_pointer(G_OBJECT(label), &weak_label);
	g_object_add_weak_pointer(G_OBJECT(button), &weak_button);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak_label == NULL);
	CHECK(weak_button == NULL);
}

static void on_custom_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	(*(int *)data)++;
}

static void test_custom_child(void)
{
	int local_clicks = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	GtkWidget *button = gtk_button_new();
	GtkWidget *custom = gtk_label_new("Custom");
	gtk_button_set_child(GTK_BUTTON(button), custom);
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) == custom);
	CHECK(gtk_widget_get_parent(custom) == button);
	CHECK(gtk_button_get_label(GTK_BUTTON(button)) == NULL);
	gtk_window_set_child(GTK_WINDOW(window), button);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);

	/* custom child is pickable; click bubbles to the button */
	graphene_rect_t cb;
	CHECK(gtk_widget_compute_bounds(custom, window, &cb));
	double x = cb.origin.x + cb.size.width / 2.0;
	double y = cb.origin.y + cb.size.height / 2.0;
	CHECK(gtk_widget_pick(window, x, y, GTK_PICK_DEFAULT) == custom);
	g_signal_connect(button, "clicked", G_CALLBACK(on_custom_clicked), &local_clicks);
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(local_clicks == 1);

	/* setting a label replaces the custom child (keep the old child alive so
	 * the allocator cannot reuse its address before we compare pointers) */
	g_object_ref(custom);
	gpointer weak_custom = custom;
	g_object_add_weak_pointer(G_OBJECT(custom), &weak_custom);
	gtk_button_set_label(GTK_BUTTON(button), "Again");
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) != NULL);
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) != custom);
	CHECK(GTK_IS_LABEL(gtk_button_get_child(GTK_BUTTON(button))));
	CHECK(gtk_widget_get_parent(custom) == NULL);
	CHECK(weak_custom == custom);
	g_object_unref(custom);
	CHECK(weak_custom == NULL);
	CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), "Again") == 0);
	gdk_display_sync(display);
	CHECK(gtk_widget_pick(window, 100.0, 50.0, GTK_PICK_DEFAULT) == button);
	gdk_headless_inject_pointer_motion(surface, 100.0, 50.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(local_clicks == 2);
	gtk_window_destroy(GTK_WINDOW(window));
}

static int close_requests;
static void on_close_request_destroy(GtkWindow *window, gpointer data)
{
	(void)data;
	close_requests++;
	gtk_window_destroy(window);
}

static void test_window_close(void)
{
	/* close-request handler that destroys the window */
	close_requests = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 120, 80);
	g_signal_connect(window, "close-request", G_CALLBACK(on_close_request_destroy), NULL);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	GdkEvent *del = dtk_gdk_event_new_delete(surface);
	gpointer weak_window = window;
	g_object_add_weak_pointer(G_OBJECT(window), &weak_window);
	gdk_display_put_event(display, del);
	gdk_event_unref(del);
	CHECK(close_requests == 1);
	CHECK(weak_window == NULL);

	/* no handler: GDK_DELETE -> gtk_window_close -> destroyed */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 120, 80);
	gtk_window_present(GTK_WINDOW(window));
	surface = gtk_native_get_surface(GTK_NATIVE(window));
	display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	weak_window = window;
	g_object_add_weak_pointer(G_OBJECT(window), &weak_window);
	del = dtk_gdk_event_new_delete(surface);
	gdk_display_put_event(display, del);
	gdk_event_unref(del);
	CHECK(weak_window == NULL);

	/* hide-on-close keeps the window alive and hides the surface */
	window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 120, 80);
	gtk_window_set_hide_on_close(GTK_WINDOW(window), TRUE);
	CHECK(gtk_window_get_hide_on_close(GTK_WINDOW(window)));
	gtk_window_present(GTK_WINDOW(window));
	surface = gtk_native_get_surface(GTK_NATIVE(window));
	display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	CHECK(gdk_surface_get_mapped(surface));
	weak_window = window;
	g_object_add_weak_pointer(G_OBJECT(window), &weak_window);
	del = dtk_gdk_event_new_delete(surface);
	gdk_display_put_event(display, del);
	gdk_event_unref(del);
	CHECK(weak_window == window);
	CHECK(!gtk_widget_get_visible(window));
	CHECK(!gdk_surface_get_mapped(surface));
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	CHECK(gdk_surface_get_mapped(surface));
	gtk_window_set_hide_on_close(GTK_WINDOW(window), FALSE);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak_window == NULL);
}

static void test_auto_size(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("Hi");
	gtk_box_append(GTK_BOX(box), label);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	/* Natural size from the child: 15px default label metrics. */
	CHECK(gdk_surface_get_width(surface) == 14);
	CHECK(gdk_surface_get_height(surface) == 18);
	gtk_label_set_text(GTK_LABEL(label), "Hello");
	gdk_display_sync(display);
	CHECK(gdk_surface_get_width(surface) == 37);
	CHECK(gdk_surface_get_height(surface) == 18);
	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-widgets: gtk_init_check failed\n");
		return 1;
	}
	test_ownership_and_properties();
	test_box_layout();
	test_button_events();
	test_custom_child();
	test_window_close();
	test_auto_size();
	if (failures) {
		fprintf(stderr, "test-widgets: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-widgets: all checks passed\n");
	return 0;
}
