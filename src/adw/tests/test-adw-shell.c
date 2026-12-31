/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Behavioral tests for the DTK Adwaita shell/layout/navigation foundation.
 *
 * Links only the public DTK libgtk-4 and libadwaita-1 libraries and uses the
 * headless GDK test hooks for pixel checks.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include "gtk-private.h"
#include <gdk/gdkheadless.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define CHECK_U32(actual, expected) \
	do { \
		guint32 _a = (guint32)(actual), _e = (guint32)(expected); \
		if (_a != _e) { \
			fprintf(stderr, "FAIL %s:%d: got 0x%08x expected 0x%08x (%s)\n", \
				__FILE__, __LINE__, _a, _e, #actual); \
			failures++; \
		} \
	} while (0)

static GtkCssProvider *test_provider;

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}

static void destroy_window(GtkWidget *window)
{
	if (!window)
		return;
	gtk_window_destroy(GTK_WINDOW(window));
}

static void sync_display(void)
{
	gdk_display_sync(gdk_display_get_default());
}

static GdkSurface *present_window(GtkWidget *window, int w, int h)
{
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	return gtk_native_get_surface(GTK_NATIVE(window));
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

static void check_pixel(GdkSurface *surface, int x, int y, guint32 expected,
			const char *label)
{
	guint32 got = pixel_at(surface, x, y);
	if (got != expected) {
		fprintf(stderr, "FAIL pixel %s (%d,%d): got 0x%08x expected 0x%08x\n",
			label, x, y, got, expected);
		failures++;
	}
}

static void check_bounds(GtkWidget *widget, GtkWidget *target, float x, float y,
			 float w, float h, const char *label)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		fprintf(stderr, "FAIL %s: compute_bounds failed\n", label);
		failures++;
		return;
	}
	if (fabsf(b.origin.x - x) > 0.6f || fabsf(b.origin.y - y) > 0.6f ||
	    fabsf(b.size.width - w) > 0.6f || fabsf(b.size.height - h) > 0.6f) {
		fprintf(stderr,
			"FAIL %s: bounds got (%.1f,%.1f %.1fx%.1f) expected (%.1f,%.1f %.1fx%.1f)\n",
			label, b.origin.x, b.origin.y, b.size.width, b.size.height, x, y, w,
			h);
		failures++;
	}
}

static GtkWidget *find_class_rec(GtkWidget *widget, const char *cls, int *remaining)
{
	if (gtk_widget_has_css_class(widget, cls)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = find_class_rec(child, cls, remaining);
		if (res)
			return res;
	}
	return NULL;
}

static GtkWidget *find_class(GtkWidget *root, const char *cls)
{
	int remaining = 0;
	return find_class_rec(root, cls, &remaining);
}

static GtkWidget *find_type_rec(GtkWidget *widget, GType type, int *remaining)
{
	if (G_TYPE_CHECK_INSTANCE_TYPE(widget, type)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = find_type_rec(child, type, remaining);
		if (res)
			return res;
	}
	return NULL;
}

static GtkWidget *find_type(GtkWidget *root, GType type)
{
	int remaining = 0;
	return find_type_rec(root, type, &remaining);
}

static int count_visible_close_rec(GtkWidget *widget)
{
	if (!gtk_widget_get_visible(widget))
		return 0;
	int count = 0;
	if (GTK_IS_BUTTON(widget) && gtk_widget_has_css_class(widget, "close"))
		count++;
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child))
		count += count_visible_close_rec(child);
	return count;
}

static GtkWidget *fixed_box(int w, int h)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_size_request(box, w, h);
	return box;
}

static GtkWidget *colored_box(int w, int h, const char *css_class)
{
	GtkWidget *box = fixed_box(w, h);
	gtk_widget_add_css_class(box, css_class);
	return box;
}

/* ================================================================== */
/* Basic containers                                                   */
/* ================================================================== */

static void test_bin(void)
{
	GtkWidget *bin = adw_bin_new();
	CHECK(ADW_IS_BIN(bin));
	CHECK(g_strcmp0(gtk_widget_get_css_name(bin), "widget") == 0);
	GtkWidget *child = fixed_box(120, 40);
	adw_bin_set_child(ADW_BIN(bin), child);
	CHECK(adw_bin_get_child(ADW_BIN(bin)) == child);
	CHECK(gtk_widget_get_parent(child) == bin);
	int min = 0, nat = 0;
	gtk_widget_measure(bin, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 120 && nat == 120);
	gtk_widget_measure(bin, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 40 && nat == 40);
	gtk_widget_allocate(bin, 200, 80, -1, NULL);
	check_bounds(child, bin, 0, 0, 200, 80, "bin child fill");
	adw_bin_set_child(ADW_BIN(bin), NULL);
	CHECK(adw_bin_get_child(ADW_BIN(bin)) == NULL);
	destroy_widget(bin);

	/* CSS padding on bin is respected. */
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(provider, "widget.padtest { padding: 7px; }\n");
	gtk_widget_add_css_class(bin = adw_bin_new(), "padtest");
	child = fixed_box(30, 20);
	adw_bin_set_child(ADW_BIN(bin), child);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_allocate(bin, 100, 60, -1, NULL);
	check_bounds(child, bin, 7, 7, 86, 46, "bin padded child");
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
	destroy_widget(bin);
}

static void test_clamp(void)
{
	GtkWidget *clamp = adw_clamp_new();
	CHECK(ADW_IS_CLAMP(clamp));
	CHECK(g_strcmp0(gtk_widget_get_css_name(clamp), "clamp") == 0);
	CHECK(adw_clamp_get_maximum_size(ADW_CLAMP(clamp)) == 600);
	CHECK(adw_clamp_get_tightening_threshold(ADW_CLAMP(clamp)) == 400);
	CHECK(adw_clamp_get_unit(ADW_CLAMP(clamp)) == ADW_LENGTH_UNIT_SP);
	GtkWidget *child = fixed_box(100, 40);
	adw_clamp_set_child(ADW_CLAMP(clamp), child);
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 200);
	adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 150);
	CHECK(adw_clamp_get_maximum_size(ADW_CLAMP(clamp)) == 200);
	CHECK(adw_clamp_get_tightening_threshold(ADW_CLAMP(clamp)) == 150);
	adw_clamp_set_unit(ADW_CLAMP(clamp), ADW_LENGTH_UNIT_PX);
	CHECK(adw_clamp_get_unit(ADW_CLAMP(clamp)) == ADW_LENGTH_UNIT_PX);
	int min = 0, nat = 0;
	gtk_widget_measure(clamp, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 100 && nat == 100);
	gtk_widget_allocate(clamp, 400, 100, -1, NULL);
	check_bounds(child, clamp, 100, 0, 200, 100, "clamp centered max 200");
	CHECK(gtk_widget_has_css_class(child, "large"));
	gtk_widget_allocate(clamp, 170, 100, -1, NULL);
	check_bounds(child, clamp, 1, 0, 167, 100, "clamp tightened width");
	CHECK(gtk_widget_has_css_class(child, "medium"));
	gtk_widget_allocate(clamp, 120, 100, -1, NULL);
	check_bounds(child, clamp, 0, 0, 120, 100, "clamp shrunk to available");
	CHECK(gtk_widget_has_css_class(child, "small"));
	gtk_widget_allocate(clamp, 80, 100, -1, NULL);
	check_bounds(child, clamp, 0, 0, 80, 100, "clamp below child min");
	CHECK(gtk_widget_has_css_class(child, "small"));

	/* Child natural larger than max -> clamp limits to max. */
	GtkWidget *wide = fixed_box(500, 40);
	adw_clamp_set_child(ADW_CLAMP(clamp), wide);
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 300);
	gtk_widget_measure(clamp, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 500 && nat == 500);
	gtk_widget_allocate(clamp, 400, 100, -1, NULL);
	check_bounds(wide, clamp, 0, 0, 400, 100, "clamp wide child fills available");
	/* If space exceeds the child minimum, max-size still acts as upper bound. */
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 600);
	gtk_widget_allocate(clamp, 700, 100, -1, NULL);
	check_bounds(wide, clamp, 52, 0, 596, 100, "clamp wide child centered");

	/* Vertical orientation via property. */
	GtkWidget *vchild = fixed_box(100, 40);
	adw_clamp_set_child(ADW_CLAMP(clamp), vchild);
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 200);
	g_object_set(clamp, "orientation", GTK_ORIENTATION_VERTICAL, NULL);
	gtk_widget_allocate(clamp, 150, 400, -1, NULL);
	check_bounds(vchild, clamp, 0, 100, 150, 200, "clamp vertical");

	/* Unit conversion: max-size 100pt = 133px. */
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 100);
	adw_clamp_set_unit(ADW_CLAMP(clamp), ADW_LENGTH_UNIT_PT);
	g_object_set(clamp, "orientation", GTK_ORIENTATION_HORIZONTAL, NULL);
	gtk_widget_allocate(clamp, 400, 100, -1, NULL);
	check_bounds(vchild, clamp, 133, 0, 133, 100, "clamp pt unit");
	destroy_widget(clamp);

	/* ClampScrollable */
	GtkWidget *cs = adw_clamp_scrollable_new();
	CHECK(ADW_IS_CLAMP_SCROLLABLE(cs));
	CHECK(g_strcmp0(gtk_widget_get_css_name(cs), "clamp") == 0);
	GtkWidget *tall = fixed_box(150, 500);
	adw_clamp_scrollable_set_child(ADW_CLAMP_SCROLLABLE(cs), tall);
	adw_clamp_scrollable_set_maximum_size(ADW_CLAMP_SCROLLABLE(cs), 200);
	adw_clamp_scrollable_set_tightening_threshold(ADW_CLAMP_SCROLLABLE(cs), 150);
	adw_clamp_scrollable_set_unit(ADW_CLAMP_SCROLLABLE(cs), ADW_LENGTH_UNIT_SP);
	CHECK(adw_clamp_scrollable_get_maximum_size(ADW_CLAMP_SCROLLABLE(cs)) == 200);
	CHECK(adw_clamp_scrollable_get_tightening_threshold(ADW_CLAMP_SCROLLABLE(cs)) == 150);
	CHECK(adw_clamp_scrollable_get_unit(ADW_CLAMP_SCROLLABLE(cs)) ==
	      ADW_LENGTH_UNIT_SP);
	gtk_widget_allocate(cs, 400, 100, -1, NULL);
	check_bounds(tall, cs, 100, 0, 200, 500, "clamp scrollable centered/tall");
	GtkAdjustment *vadj = NULL, *hadj = NULL;
	g_object_get(cs, "vadjustment", &vadj, "hadjustment", &hadj, NULL);
	CHECK(vadj != NULL && hadj != NULL);
	if (vadj) {
		CHECK(gtk_adjustment_get_upper(vadj) >= 500.0);
		CHECK(gtk_adjustment_get_page_size(vadj) == 100.0);
		g_object_unref(vadj);
	}
	if (hadj)
		g_object_unref(hadj);
	/* Narrow allocation uses the same easing as AdwClamp. */
	gtk_widget_allocate(cs, 170, 100, -1, NULL);
	check_bounds(tall, cs, 1, 0, 167, 500, "clamp scrollable tightened width");
	CHECK(gtk_widget_has_css_class(tall, "medium"));
	/* A child minimum wider than the maximum still reports its minimum. */
	GtkWidget *wide_scroll = fixed_box(500, 80);
	adw_clamp_scrollable_set_child(ADW_CLAMP_SCROLLABLE(cs), wide_scroll);
	gtk_widget_measure(cs, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 500 && nat == 500);
	gtk_widget_allocate(cs, 400, 100, -1, NULL);
	check_bounds(wide_scroll, cs, 0, 0, 400, 100, "clamp scrollable wide child fills");
	destroy_widget(cs);
}

static void test_status_page(void)
{
	AdwStatusPage *page = ADW_STATUS_PAGE(adw_status_page_new());
	CHECK(page != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(page)), "statuspage") == 0);
	adw_status_page_set_title(page, "Nothing here");
	adw_status_page_set_description(page, "Try again later");
	adw_status_page_set_icon_name(page, "system-search-symbolic");
	CHECK(g_strcmp0(adw_status_page_get_title(page), "Nothing here") == 0);
	CHECK(g_strcmp0(adw_status_page_get_description(page), "Try again later") == 0);
	CHECK(g_strcmp0(adw_status_page_get_icon_name(page), "system-search-symbolic") == 0);
	GtkWidget *icon = find_class(GTK_WIDGET(page), "icon");
	GtkWidget *title = find_class(GTK_WIDGET(page), "title");
	GtkWidget *desc = find_class(GTK_WIDGET(page), "description");
	CHECK(icon != NULL && title != NULL && desc != NULL);
	CHECK(gtk_widget_get_visible(icon));
	CHECK(gtk_widget_get_visible(title));
	CHECK(gtk_widget_get_visible(desc));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Nothing here") == 0);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(desc)), "Try again later") == 0);

	int minh = 0, nath = 0, minw = 0, natw = 0;
	gtk_widget_measure(GTK_WIDGET(page), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(page), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath,
			   NULL, NULL);
	CHECK(minw > 0 && minh > 0);
	CHECK(nath >= minh);
	gtk_widget_allocate(GTK_WIDGET(page), 500, 400, -1, NULL);
	/* Title/description centered horizontally and vertically ordered. */
	graphene_rect_t ib, tb, db;
	CHECK(gtk_widget_compute_bounds(icon, GTK_WIDGET(page), &ib));
	CHECK(gtk_widget_compute_bounds(title, GTK_WIDGET(page), &tb));
	CHECK(gtk_widget_compute_bounds(desc, GTK_WIDGET(page), &db));
	CHECK(ib.origin.y < tb.origin.y && tb.origin.y < db.origin.y);
	CHECK(fabsf((tb.origin.x + tb.size.width / 2.0f) - 250.0f) < 2.0f);

	GtkWidget *child = gtk_button_new_with_label("Retry");
	adw_status_page_set_child(page, child);
	CHECK(adw_status_page_get_child(page) == child);
	gtk_widget_allocate(GTK_WIDGET(page), 500, 400, -1, NULL);
	CHECK(gtk_widget_compute_bounds(child, GTK_WIDGET(page), &tb));
	CHECK(tb.origin.y > db.origin.y);

	/* Long status text wraps: the horizontal minimum stays small (not the
	 * full unwrapped paragraph) and height-for-width grows with wrapping. */
	CHECK(gtk_label_get_wrap(GTK_LABEL(title)));
	CHECK(gtk_label_get_wrap(GTK_LABEL(desc)));
	adw_status_page_set_title(
		page, "A long status title that needs to wrap on narrow screens");
	adw_status_page_set_description(
		page,
		"Installing ZIP packages and partition images will be enabled once "
		"the write-enabled recovery backend is ready. No partition can be "
		"modified in this preview.");
	int wmin = 0, wnat = 0;
	gtk_widget_measure(GTK_WIDGET(page), GTK_ORIENTATION_HORIZONTAL, -1, &wmin, &wnat,
			   NULL, NULL);
	CHECK(wmin < 200);
	CHECK(wnat <= 520);
	int dh_single = 0, dh_min = 0, dh_wrap = 0;
	gtk_widget_measure(desc, GTK_ORIENTATION_VERTICAL, -1, &dh_single, &dh_min, NULL,
			   NULL);
	gtk_widget_measure(desc, GTK_ORIENTATION_VERTICAL, 260, &dh_min, &dh_wrap, NULL,
			   NULL);
	CHECK(dh_wrap > dh_single);
	gtk_widget_allocate(GTK_WIDGET(page), 360, 600, -1, NULL);
	CHECK(gtk_widget_compute_bounds(title, GTK_WIDGET(page), &tb));
	CHECK(gtk_widget_compute_bounds(desc, GTK_WIDGET(page), &db));
	CHECK(tb.origin.x >= 0.0f && tb.origin.x + tb.size.width <= 360.0f);
	CHECK(db.origin.x >= 0.0f && db.origin.x + db.size.width <= 360.0f);
	CHECK(db.size.height > dh_single);
	CHECK(fabsf((tb.origin.x + tb.size.width / 2.0f) - 180.0f) < 2.0f);
	adw_status_page_set_title(page, "");
	CHECK(!gtk_widget_get_visible(title));
	adw_status_page_set_description(page, "");
	CHECK(!gtk_widget_get_visible(desc));
	adw_status_page_set_icon_name(page, NULL);
	CHECK(!gtk_widget_get_visible(icon));
	/* Paintable replaces icon name. */
	GBytes *bytes = g_bytes_new_static(
		"\xff\x00\x00\xff\xff\x00\x00\xff\xff\x00\x00\xff\xff\x00\x00\xff", 16);
	GdkTexture *tex = gdk_memory_texture_new(2, 2, GDK_MEMORY_R8G8B8A8_PREMULTIPLIED,
						 bytes, 8);
	g_bytes_unref(bytes);
	CHECK(tex != NULL);
	adw_status_page_set_paintable(page, GDK_PAINTABLE(tex));
	CHECK(adw_status_page_get_paintable(page) == GDK_PAINTABLE(tex));
	CHECK(gtk_widget_get_visible(icon));
	g_object_unref(tex);

	/* Compact status pages shrink the icon/gaps and fit the action in a
	 * 240x280 content viewport (240x320 minus headerbar). */
	adw_status_page_set_icon_name(page, "system-search-symbolic");
	adw_status_page_set_title(page, "OpenSprogskole");
	adw_status_page_set_description(
		page, "Your language school — schedule, attendance and grades in one place.");
	int normal_nat = 0, compact_nat = 0, compact_min = 0;
	gtk_widget_measure(GTK_WIDGET(page), GTK_ORIENTATION_VERTICAL, 224, &compact_min,
			   &normal_nat, NULL, NULL);
	gtk_widget_add_css_class(GTK_WIDGET(page), "compact");
	gtk_widget_measure(GTK_WIDGET(page), GTK_ORIENTATION_VERTICAL, 224, &compact_min,
			   &compact_nat, NULL, NULL);
	CHECK(compact_nat < normal_nat);
	CHECK(compact_nat <= 280);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(icon)) == 36);
	gtk_widget_allocate(GTK_WIDGET(page), 240, 280, -1, NULL);
	CHECK(gtk_widget_compute_bounds(child, GTK_WIDGET(page), &tb));
	CHECK(tb.origin.y >= 0.0f && tb.origin.y + tb.size.height <= 280.0f);
	destroy_widget(GTK_WIDGET(page));
}

static void test_spinner(void)
{
	GtkWidget *spinner = adw_spinner_new();
	CHECK(ADW_IS_SPINNER(spinner));
	CHECK(g_strcmp0(gtk_widget_get_css_name(spinner), "spinner") == 0);
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(spinner, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL,
			   NULL);
	gtk_widget_measure(spinner, GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL, NULL);
	CHECK(minw >= 16 && minh >= 16);

	/* Present inside a window and verify something is painted. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window), spinner);
	GdkSurface *surface = present_window(window, 80, 80);
	guint32 bg = pixel_at(surface, 2, 2);
	int painted = 0;
	for (int y = 10; y < 70; y++)
		for (int x = 10; x < 70; x++)
			if (pixel_at(surface, x, y) != bg)
				painted++;
	CHECK(painted > 0);
	destroy_window(window);
}

/* ================================================================== */
/* Banner / Avatar / Button content / rows / title                    */
/* ================================================================== */

static int banner_clicks;
static void on_banner_clicked(AdwBanner *banner, gpointer data)
{
	(void)banner;
	int *count = data;
	(*count)++;
}

static void test_banner(void)
{
	AdwBanner *banner = ADW_BANNER(adw_banner_new("Hello <b>banner</b>"));
	CHECK(banner != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(banner)), "banner") == 0);
	CHECK(g_strcmp0(adw_banner_get_title(banner), "Hello <b>banner</b>") == 0);
	CHECK(adw_banner_get_use_markup(banner));
	CHECK(!adw_banner_get_revealed(banner));
	CHECK(adw_banner_get_button_label(banner) == NULL);
	int minw = 10, minh = 10;
	gtk_widget_measure(GTK_WIDGET(banner), GTK_ORIENTATION_HORIZONTAL, -1, &minw,
			   NULL, NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(banner), GTK_ORIENTATION_VERTICAL, -1, &minh, NULL,
			   NULL, NULL);
	CHECK(minw == 0 && minh == 0);
	GtkWidget *title = find_class(GTK_WIDGET(banner), "banner-title");
	CHECK(title != NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Hello banner") == 0);
	adw_banner_set_use_markup(banner, FALSE);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Hello <b>banner</b>") == 0);
	adw_banner_set_use_markup(banner, TRUE);
	adw_banner_set_button_label(banner, "Undo");
	CHECK(g_strcmp0(adw_banner_get_button_label(banner), "Undo") == 0);
	GtkWidget *button = find_type(GTK_WIDGET(banner), GTK_TYPE_BUTTON);
	CHECK(button != NULL);
	CHECK(gtk_widget_get_visible(button));
	adw_banner_set_button_style(banner, ADW_BANNER_BUTTON_SUGGESTED);
	CHECK(adw_banner_get_button_style(banner) == ADW_BANNER_BUTTON_SUGGESTED);
	CHECK(gtk_widget_has_css_class(button, "suggested-action"));
	adw_banner_set_button_style(banner, ADW_BANNER_BUTTON_DEFAULT);
	CHECK(gtk_widget_has_css_class(button, "flat"));
	adw_banner_set_revealed(banner, TRUE);
	CHECK(adw_banner_get_revealed(banner));
	gtk_widget_measure(GTK_WIDGET(banner), GTK_ORIENTATION_VERTICAL, -1, &minh, NULL,
			   NULL, NULL);
	CHECK(minh > 0);

	/* Pixel test + button click. */
	GtkWidget *window = gtk_window_new();
	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *filler = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_vexpand(filler, TRUE);
	gtk_box_append(GTK_BOX(vbox), GTK_WIDGET(banner));
	gtk_box_append(GTK_BOX(vbox), filler);
	gtk_window_set_child(GTK_WINDOW(window), vbox);
	GdkSurface *surface = present_window(window, 360, 140);
	gdk_display_sync(gdk_display_get_default());
	guint32 bg = pixel_at(surface, 350, 130);
	check_pixel(surface, 350, 130, 0xff222226u, "window background below banner");
	guint32 banner_px = pixel_at(surface, 100, 5);
	CHECK(banner_px != bg);
	CHECK(banner_px == 0xff3d3d42u);
	graphene_rect_t bb;
	CHECK(gtk_widget_compute_bounds(button, window, &bb));
	banner_clicks = 0;
	g_signal_connect(banner, "button-clicked", G_CALLBACK(on_banner_clicked),
			 &banner_clicks);
	gdk_headless_inject_pointer_motion(surface, bb.origin.x + bb.size.width / 2,
					   bb.origin.y + bb.size.height / 2);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(banner_clicks == 1);

	adw_banner_set_revealed(banner, FALSE);
	sync_display();
	/* Re-hidden banner is not painted; background window remains. */
	CHECK(pixel_at(surface, 100, 5) == pixel_at(surface, 350, 130));
	destroy_window(window);
}

static void test_avatar(void)
{
	AdwAvatar *avatar = ADW_AVATAR(adw_avatar_new(64, "Ada Lovelace", TRUE));
	CHECK(avatar != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(avatar)), "avatar") == 0);
	CHECK(adw_avatar_get_size(avatar) == 64);
	CHECK(g_strcmp0(adw_avatar_get_text(avatar), "Ada Lovelace") == 0);
	CHECK(adw_avatar_get_show_initials(avatar));
	int minw = 0, natw = 0;
	gtk_widget_measure(GTK_WIDGET(avatar), GTK_ORIENTATION_HORIZONTAL, -1, &minw,
			   &natw, NULL, NULL);
	CHECK(minw == 64 && natw == 64);
	gtk_widget_measure(GTK_WIDGET(avatar), GTK_ORIENTATION_VERTICAL, -1, &minw, &natw,
			   NULL, NULL);
	CHECK(minw == 64 && natw == 64);

	/* Deterministic color from text hash. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(avatar));
	GdkSurface *surface = present_window(window, 120, 120);
	guint32 bg = pixel_at(surface, 2, 2);
	guint32 center = pixel_at(surface, 60, 60);
	CHECK(center != bg);
	/* Circle corners show window background, center is avatar color. */
	check_pixel(surface, 0, 0, bg, "avatar corner transparent");
	adw_avatar_set_text(avatar, "Grace Hopper");
	sync_display();
	CHECK(pixel_at(surface, 30, 60) != bg);
	adw_avatar_set_show_initials(avatar, FALSE);
	sync_display();
	CHECK(pixel_at(surface, 30, 60) != bg);
	/* Custom image overrides fallback. */
	guint8 red[4 * 4] = { 0xff, 0, 0, 0xff, 0xff, 0, 0, 0xff, 0xff, 0, 0, 0xff,
			      0xff, 0, 0, 0xff };
	GBytes *bytes = g_bytes_new(red, sizeof(red));
	GdkTexture *tex = gdk_memory_texture_new(2, 2, GDK_MEMORY_R8G8B8A8, bytes, 8);
	g_bytes_unref(bytes);
	adw_avatar_set_custom_image(avatar, GDK_PAINTABLE(tex));
	CHECK(adw_avatar_get_custom_image(avatar) == GDK_PAINTABLE(tex));
	sync_display();
	guint32 c = pixel_at(surface, 60, 60);
	CHECK((c & 0x00ff0000u) != 0); /* red channel */
	g_object_unref(tex);
	GdkTexture *out = adw_avatar_draw_to_texture(avatar, 2);
	CHECK(out != NULL);
	if (out) {
		CHECK(gdk_texture_get_width(out) == 128);
		CHECK(gdk_texture_get_height(out) == 128);
		g_object_unref(out);
	}
	destroy_window(window);
}

static void test_button_content(void)
{
	AdwButtonContent *bc = ADW_BUTTON_CONTENT(adw_button_content_new());
	CHECK(bc != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(bc)), "buttoncontent") == 0);
	adw_button_content_set_label(bc, "Save");
	adw_button_content_set_icon_name(bc, "document-save-symbolic");
	adw_button_content_set_use_underline(bc, TRUE);
	adw_button_content_set_can_shrink(bc, TRUE);
	CHECK(g_strcmp0(adw_button_content_get_label(bc), "Save") == 0);
	CHECK(g_strcmp0(adw_button_content_get_icon_name(bc), "document-save-symbolic") == 0);
	CHECK(adw_button_content_get_use_underline(bc));
	CHECK(adw_button_content_get_can_shrink(bc));
	GtkWidget *box = gtk_widget_get_first_child(GTK_WIDGET(bc));
	CHECK(box != NULL);
	GtkWidget *image = gtk_widget_get_first_child(box);
	GtkWidget *label = image ? gtk_widget_get_next_sibling(image) : NULL;
	CHECK(image != NULL && GTK_IS_IMAGE(image));
	CHECK(label != NULL && GTK_IS_LABEL(label));
	CHECK(gtk_widget_get_visible(image) && gtk_widget_get_visible(label));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "Save") == 0);
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(bc), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(bc), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minw > 16 && minh > 0);
	adw_button_content_set_label(bc, NULL);
	CHECK(!gtk_widget_get_visible(label));
	adw_button_content_set_icon_name(bc, NULL);
	CHECK(!gtk_widget_get_visible(image));
	destroy_widget(GTK_WIDGET(bc));
}

static int button_row_activated;
static void on_button_row_activated(AdwButtonRow *row, gpointer data)
{
	(void)row;
	(void)data;
	button_row_activated++;
}

static void test_rows(void)
{
	AdwPreferencesRow *pr = ADW_PREFERENCES_ROW(adw_preferences_row_new());
	CHECK(pr != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(pr)), "row") == 0);
	adw_preferences_row_set_title(pr, "Pref");
	CHECK(g_strcmp0(adw_preferences_row_get_title(pr), "Pref") == 0);
	adw_preferences_row_set_use_underline(pr, TRUE);
	CHECK(adw_preferences_row_get_use_underline(pr));
	adw_preferences_row_set_title_selectable(pr, TRUE);
	CHECK(adw_preferences_row_get_title_selectable(pr));
	adw_preferences_row_set_use_markup(pr, FALSE);
	CHECK(!adw_preferences_row_get_use_markup(pr));
	destroy_widget(GTK_WIDGET(pr));

	AdwButtonRow *row = ADW_BUTTON_ROW(adw_button_row_new());
	CHECK(row != NULL);
	CHECK(ADW_IS_PREFERENCES_ROW(row));
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(row), "button-row"));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "Open <i>settings</i>");
	adw_button_row_set_start_icon_name(row, "go-home-symbolic");
	adw_button_row_set_end_icon_name(row, "go-next-symbolic");
	CHECK(g_strcmp0(adw_button_row_get_start_icon_name(row), "go-home-symbolic") == 0);
	CHECK(g_strcmp0(adw_button_row_get_end_icon_name(row), "go-next-symbolic") == 0);
	GtkWidget *title = find_class(GTK_WIDGET(row), "title");
	CHECK(title != NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Open settings") == 0);
	GtkWidget *start_icon = find_class(GTK_WIDGET(row), "start-icon");
	GtkWidget *end_icon = find_class(GTK_WIDGET(row), "end-icon");
	CHECK(start_icon && gtk_widget_get_visible(start_icon));
	CHECK(end_icon && gtk_widget_get_visible(end_icon));
	adw_button_row_set_start_icon_name(row, "");
	CHECK(!gtk_widget_get_visible(start_icon));

	/* Action properties. */
	g_object_set(row, "action-name", "app.test", NULL);
	char *name = NULL;
	g_object_get(row, "action-name", &name, NULL);
	CHECK(g_strcmp0(name, "app.test") == 0);
	g_free(name);

	/* Click emits activated. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 120);
	GtkWidget *list = gtk_list_box_new();
	gtk_list_box_append(GTK_LIST_BOX(list), GTK_WIDGET(row));
	gtk_window_set_child(GTK_WINDOW(window), list);
	GdkSurface *surface = present_window(window, 320, 120);
	button_row_activated = 0;
	g_signal_connect(row, "activated", G_CALLBACK(on_button_row_activated), NULL);
	graphene_rect_t rb;
	CHECK(gtk_widget_compute_bounds(GTK_WIDGET(row), window, &rb));
	gdk_headless_inject_pointer_motion(surface, rb.origin.x + rb.size.width / 2,
					   rb.origin.y + rb.size.height / 2);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(button_row_activated == 1);
	destroy_window(window);
}

static void test_window_title(void)
{
	AdwWindowTitle *wt = ADW_WINDOW_TITLE(adw_window_title_new("Title", "Subtitle"));
	CHECK(wt != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(wt)), "windowtitle") == 0);
	CHECK(g_strcmp0(adw_window_title_get_title(wt), "Title") == 0);
	CHECK(g_strcmp0(adw_window_title_get_subtitle(wt), "Subtitle") == 0);
	GtkWidget *title = find_class(GTK_WIDGET(wt), "title");
	GtkWidget *subtitle = find_class(GTK_WIDGET(wt), "subtitle");
	CHECK(title && subtitle);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Title") == 0);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(subtitle)), "Subtitle") == 0);
	CHECK(gtk_widget_get_visible(title) && gtk_widget_get_visible(subtitle));
	adw_window_title_set_title(wt, "New");
	adw_window_title_set_subtitle(wt, "Sub");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "New") == 0);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(subtitle)), "Sub") == 0);
	adw_window_title_set_subtitle(wt, NULL);
	CHECK(!gtk_widget_get_visible(subtitle));
	adw_window_title_set_title(wt, "");
	CHECK(!gtk_widget_get_visible(title));
	adw_window_title_set_title(wt, "Centered Title");
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(wt), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(wt), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minw > 0 && minh > 0);
	destroy_widget(GTK_WIDGET(wt));
}

/* ================================================================== */
/* WrapBox                                                            */
/* ================================================================== */

static void test_wrap_box(void)
{
	AdwWrapBox *wrap = ADW_WRAP_BOX(adw_wrap_box_new());
	CHECK(wrap != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(wrap)), "wrapbox") == 0);
	adw_wrap_box_set_child_spacing(wrap, 10);
	adw_wrap_box_set_line_spacing(wrap, 5);
	adw_wrap_box_set_wrap_policy(wrap, ADW_WRAP_NATURAL);
	CHECK(adw_wrap_box_get_child_spacing(wrap) == 10);
	CHECK(adw_wrap_box_get_line_spacing(wrap) == 5);
	GtkWidget *c[4];
	for (int i = 0; i < 4; i++) {
		c[i] = fixed_box(70, 30);
		adw_wrap_box_append(wrap, c[i]);
	}
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(wrap), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	CHECK(minw == 70);
	CHECK(natw == 4 * 70 + 3 * 10);
	gtk_widget_measure(GTK_WIDGET(wrap), GTK_ORIENTATION_VERTICAL, 180, &minh, &nath,
			   NULL, NULL);
	CHECK(minh == 30 + 5 + 30);
	CHECK(nath == minh);
	gtk_widget_measure(GTK_WIDGET(wrap), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath,
			   NULL, NULL);
	CHECK(minh == 30 && nath == 30); /* all on one line at natural width */
	gtk_widget_allocate(GTK_WIDGET(wrap), 180, 65, -1, NULL);
	check_bounds(c[0], GTK_WIDGET(wrap), 0, 0, 70, 30, "wrap child 0");
	check_bounds(c[1], GTK_WIDGET(wrap), 80, 0, 70, 30, "wrap child 1");
	check_bounds(c[2], GTK_WIDGET(wrap), 0, 35, 70, 30, "wrap child 2");
	check_bounds(c[3], GTK_WIDGET(wrap), 80, 35, 70, 30, "wrap child 3");

	/* Justify spread: 3 x 50 + spacing 10, width 200 -> free 30 gap 25. */
	adw_wrap_box_remove_all(wrap);
	adw_wrap_box_set_child_spacing(wrap, 10);
	adw_wrap_box_set_justify(wrap, ADW_JUSTIFY_SPREAD);
	adw_wrap_box_set_justify_last_line(wrap, TRUE);
	CHECK(adw_wrap_box_get_justify(wrap) == ADW_JUSTIFY_SPREAD);
	GtkWidget *s[3];
	for (int i = 0; i < 3; i++) {
		s[i] = fixed_box(50, 20);
		adw_wrap_box_append(wrap, s[i]);
	}
	adw_wrap_box_set_natural_line_length(wrap, 200);
	gtk_widget_allocate(GTK_WIDGET(wrap), 200, 20, -1, NULL);
	check_bounds(s[0], GTK_WIDGET(wrap), 0, 0, 50, 20, "spread 0");
	check_bounds(s[1], GTK_WIDGET(wrap), 75, 0, 50, 20, "spread 1");
	check_bounds(s[2], GTK_WIDGET(wrap), 150, 0, 50, 20, "spread 2");

	/* Justify fill stretches children. */
	adw_wrap_box_set_justify(wrap, ADW_JUSTIFY_FILL);
	gtk_widget_allocate(GTK_WIDGET(wrap), 200, 20, -1, NULL);
	check_bounds(s[0], GTK_WIDGET(wrap), 0, 0, 60, 20, "fill 0");
	check_bounds(s[1], GTK_WIDGET(wrap), 70, 0, 60, 20, "fill 1");
	check_bounds(s[2], GTK_WIDGET(wrap), 140, 0, 60, 20, "fill 2");

	/* Align start/none: 2 x 40 + 10 spacing = 90; width 200 free 110 -> offset 55. */
	adw_wrap_box_remove_all(wrap);
	adw_wrap_box_set_justify(wrap, ADW_JUSTIFY_NONE);
	adw_wrap_box_set_natural_line_length(wrap, -1);
	adw_wrap_box_set_align(wrap, 0.5f);
	GtkWidget *a0 = fixed_box(40, 20), *a1 = fixed_box(40, 20);
	adw_wrap_box_append(wrap, a0);
	adw_wrap_box_append(wrap, a1);
	gtk_widget_allocate(GTK_WIDGET(wrap), 200, 20, -1, NULL);
	check_bounds(a0, GTK_WIDGET(wrap), 55, 0, 40, 20, "align 0");
	check_bounds(a1, GTK_WIDGET(wrap), 105, 0, 40, 20, "align 1");

	/* Pack direction reverses order within line. */
	adw_wrap_box_set_align(wrap, 0.0f);
	adw_wrap_box_set_pack_direction(wrap, ADW_PACK_END_TO_START);
	CHECK(adw_wrap_box_get_pack_direction(wrap) == ADW_PACK_END_TO_START);
	gtk_widget_allocate(GTK_WIDGET(wrap), 90, 20, -1, NULL);
	check_bounds(a0, GTK_WIDGET(wrap), 50, 0, 40, 20, "pack reverse 0");
	check_bounds(a1, GTK_WIDGET(wrap), 0, 0, 40, 20, "pack reverse 1");
	adw_wrap_box_set_pack_direction(wrap, ADW_PACK_START_TO_END);

	/* wrap-reverse with extra height: first line at bottom. */
	adw_wrap_box_remove_all(wrap);
	adw_wrap_box_set_child_spacing(wrap, 10);
	adw_wrap_box_set_line_spacing(wrap, 5);
	GtkWidget *r[3];
	for (int i = 0; i < 3; i++) {
		r[i] = fixed_box(70, 30);
		adw_wrap_box_append(wrap, r[i]);
	}
	adw_wrap_box_set_justify(wrap, ADW_JUSTIFY_NONE);
	adw_wrap_box_set_align(wrap, 0.0f);
	adw_wrap_box_set_wrap_reverse(wrap, TRUE);
	gtk_widget_allocate(GTK_WIDGET(wrap), 180, 100, -1, NULL);
	check_bounds(r[0], GTK_WIDGET(wrap), 0, 70, 70, 30, "wrap reverse line0");
	check_bounds(r[2], GTK_WIDGET(wrap), 0, 35, 70, 30, "wrap reverse line1");
	adw_wrap_box_set_wrap_reverse(wrap, FALSE);
	gtk_widget_allocate(GTK_WIDGET(wrap), 180, 100, -1, NULL);
	check_bounds(r[0], GTK_WIDGET(wrap), 0, 0, 70, 30, "normal line0");
	check_bounds(r[2], GTK_WIDGET(wrap), 0, 35, 70, 30, "normal line1");

	/* line-homogeneous equalizes line thickness. */
	adw_wrap_box_remove_all(wrap);
	adw_wrap_box_set_line_homogeneous(wrap, TRUE);
	GtkWidget *h0 = fixed_box(120, 20), *h1 = fixed_box(50, 40), *h2 = fixed_box(50, 20);
	adw_wrap_box_append(wrap, h0);
	adw_wrap_box_append(wrap, h1);
	adw_wrap_box_append(wrap, h2);
	/* width 160: h0 (100) wraps; h1(50)+10+h2(50)=110 on second line.
	 * Line0 height 20, line1 height 40 -> homogeneous lines both 40. */
	gtk_widget_measure(GTK_WIDGET(wrap), GTK_ORIENTATION_VERTICAL, 160, &minh, &nath,
			   NULL, NULL);
	CHECK(minh == 40 + 5 + 40);
	gtk_widget_allocate(GTK_WIDGET(wrap), 160, 85, -1, NULL);
	check_bounds(h1, GTK_WIDGET(wrap), 0, 45, 50, 40, "homogeneous line1");

	/* CSS units and spacing conversion. */
	adw_wrap_box_set_child_spacing_unit(wrap, ADW_LENGTH_UNIT_PT);
	adw_wrap_box_set_child_spacing(wrap, 15);
	CHECK(adw_wrap_box_get_child_spacing_unit(wrap) == ADW_LENGTH_UNIT_PT);
	CHECK(adw_wrap_box_get_child_spacing(wrap) == 15);
	adw_wrap_box_set_line_spacing_unit(wrap, ADW_LENGTH_UNIT_SP);
	CHECK(adw_wrap_box_get_line_spacing_unit(wrap) == ADW_LENGTH_UNIT_SP);
	adw_wrap_box_set_natural_line_length_unit(wrap, ADW_LENGTH_UNIT_SP);
	CHECK(adw_wrap_box_get_natural_line_length_unit(wrap) == ADW_LENGTH_UNIT_SP);
	adw_wrap_box_set_justify_last_line(wrap, TRUE);
	CHECK(adw_wrap_box_get_justify_last_line(wrap));
	adw_wrap_box_set_wrap_policy(wrap, ADW_WRAP_MINIMUM);
	CHECK(adw_wrap_box_get_wrap_policy(wrap) == ADW_WRAP_MINIMUM);
	adw_wrap_box_set_wrap_policy(wrap, ADW_WRAP_NATURAL);
	adw_wrap_box_set_natural_line_length(wrap, 120);
	CHECK(adw_wrap_box_get_natural_line_length(wrap) == 120);

	/* insert/reorder order. */
	adw_wrap_box_remove_all(wrap);
	GtkWidget *i1 = fixed_box(10, 10), *i2 = fixed_box(10, 10), *i3 = fixed_box(10, 10);
	adw_wrap_box_append(wrap, i1);
	adw_wrap_box_append(wrap, i2);
	adw_wrap_box_insert_child_after(wrap, i3, i1);
	CHECK(gtk_widget_get_next_sibling(i1) == i3);
	CHECK(gtk_widget_get_next_sibling(i3) == i2);
	adw_wrap_box_reorder_child_after(wrap, i1, i2);
	CHECK(gtk_widget_get_last_child(GTK_WIDGET(wrap)) == i1);
	adw_wrap_box_remove(wrap, i3);
	adw_wrap_box_remove_all(wrap);
	CHECK(gtk_widget_get_first_child(GTK_WIDGET(wrap)) == NULL);
	destroy_widget(GTK_WIDGET(wrap));
}

/* ================================================================== */
/* ToggleGroup                                                        */
/* ================================================================== */

static void test_toggle_group(void)
{
	AdwToggleGroup *group = ADW_TOGGLE_GROUP(adw_toggle_group_new());
	CHECK(group != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(group)), "toggle-group") == 0);
	CHECK(adw_toggle_group_get_n_toggles(group) == 0);
	CHECK(adw_toggle_group_get_active(group) == G_MAXUINT);
	CHECK(adw_toggle_group_get_active_name(group) == NULL);

	AdwToggle *t1 = adw_toggle_new();
	adw_toggle_set_name(t1, "one");
	adw_toggle_set_label(t1, "One");
	adw_toggle_set_icon_name(t1, "go-home-symbolic");
	adw_toggle_set_tooltip(t1, "First");
	adw_toggle_set_description(t1, "First toggle");
	adw_toggle_set_use_underline(t1, TRUE);
	CHECK(g_strcmp0(adw_toggle_get_name(t1), "one") == 0);
	CHECK(g_strcmp0(adw_toggle_get_label(t1), "One") == 0);
	CHECK(g_strcmp0(adw_toggle_get_icon_name(t1), "go-home-symbolic") == 0);
	CHECK(g_strcmp0(adw_toggle_get_tooltip(t1), "First") == 0);
	CHECK(g_strcmp0(adw_toggle_get_description(t1), "First toggle") == 0);
	CHECK(adw_toggle_get_use_underline(t1));
	CHECK(adw_toggle_get_enabled(t1));
	CHECK(adw_toggle_get_index(t1) == G_MAXUINT);
	adw_toggle_group_add(group, t1); /* group takes ownership */
	CHECK(adw_toggle_get_index(t1) == 0);
	CHECK(adw_toggle_group_get_n_toggles(group) == 1);
	CHECK(adw_toggle_group_get_active(group) == 0);
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(group), "one") == 0);
	CHECK(adw_toggle_group_get_toggle(group, 0) == t1);
	CHECK(adw_toggle_group_get_toggle_by_name(group, "one") == t1);
	CHECK(adw_toggle_group_get_toggle_by_name(group, "missing") == NULL);
	CHECK(adw_toggle_group_get_toggles(group) == NULL);

	AdwToggle *t2 = adw_toggle_new();
	adw_toggle_set_name(t2, "two");
	adw_toggle_set_label(t2, "Two");
	adw_toggle_group_add(group, t2);
	AdwToggle *t3 = adw_toggle_new();
	adw_toggle_set_name(t3, "three");
	adw_toggle_set_label(t3, "Three");
	adw_toggle_group_add(group, t3);
	CHECK(adw_toggle_group_get_n_toggles(group) == 3);
	CHECK(adw_toggle_group_get_active(group) == 0);
	CHECK(adw_toggle_get_index(t2) == 1 && adw_toggle_get_index(t3) == 2);

	GtkWidget *box = gtk_widget_get_first_child(GTK_WIDGET(group));
	CHECK(box != NULL);
	GtkWidget *b1 = gtk_widget_get_first_child(box);
	GtkWidget *b2 = b1 ? gtk_widget_get_next_sibling(b1) : NULL;
	GtkWidget *b3 = b2 ? gtk_widget_get_next_sibling(b2) : NULL;
	CHECK(b1 && b2 && b3);
	CHECK(gtk_widget_has_css_class(b1, "toggle"));
	CHECK(gtk_widget_get_state_flags(b1) & GTK_STATE_FLAG_CHECKED);
	CHECK(!(gtk_widget_get_state_flags(b2) & GTK_STATE_FLAG_CHECKED));
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(b1), "First") == 0);

	/* Clicking second button activates it. */
	GtkWidget *window = gtk_window_new();
	gtk_widget_set_valign(GTK_WIDGET(group), GTK_ALIGN_START);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(group));
	adw_toggle_group_set_homogeneous(group, FALSE);
	adw_toggle_group_set_homogeneous(group, TRUE);
	CHECK(adw_toggle_group_get_homogeneous(group));
	GdkSurface *surface = present_window(window, 400, 80);
	graphene_rect_t bb;
	CHECK(gtk_widget_compute_bounds(b2, window, &bb));
	sync_display();
	gdk_headless_inject_pointer_motion(surface, bb.origin.x + bb.size.width / 2,
					   bb.origin.y + bb.size.height / 2);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(adw_toggle_group_get_active(group) == 1);
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(group), "two") == 0);
	CHECK(gtk_widget_get_state_flags(b2) & GTK_STATE_FLAG_CHECKED);
	CHECK(!(gtk_widget_get_state_flags(b1) & GTK_STATE_FLAG_CHECKED));
	/* Equal widths for homogeneous toggles. */
	graphene_rect_t r1b, r2b, r3b;
	CHECK(gtk_widget_compute_bounds(b1, window, &r1b));
	CHECK(gtk_widget_compute_bounds(b2, window, &r2b));
	CHECK(gtk_widget_compute_bounds(b3, window, &r3b));
	CHECK(fabsf(r1b.size.width - r2b.size.width) <= 1.0f);
	CHECK(fabsf(r2b.size.width - r3b.size.width) <= 1.0f);

	/* Toggle metadata update while in group updates button. */
	adw_toggle_set_label(t2, "Second");
	GtkWidget *content = find_type(b2, ADW_TYPE_BUTTON_CONTENT);
	CHECK(content != NULL);
	GtkWidget *inner_box = content ? gtk_widget_get_first_child(content) : NULL;
	GtkWidget *label = inner_box ? gtk_widget_get_last_child(inner_box) : NULL;
	CHECK(label && GTK_IS_LABEL(label));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "Second") == 0);
	adw_toggle_set_enabled(t3, FALSE);
	CHECK(!gtk_widget_get_sensitive(b3));
	adw_toggle_set_enabled(t3, TRUE);
	CHECK(gtk_widget_get_sensitive(b3));

	/* Custom child toggle. */
	AdwToggle *t4 = adw_toggle_new();
	adw_toggle_set_name(t4, "four");
	GtkWidget *custom = gtk_label_new("custom");
	adw_toggle_set_child(t4, custom);
	adw_toggle_group_add(group, t4);
	CHECK(gtk_widget_get_parent(custom) != NULL);
	CHECK(adw_toggle_get_index(t4) == 3);

	adw_toggle_group_set_active_name(group, "three");
	CHECK(adw_toggle_group_get_active(group) == 2);
	adw_toggle_group_set_active_name(group, "nope");
	CHECK(adw_toggle_group_get_active(group) == G_MAXUINT);
	CHECK(adw_toggle_group_get_active_name(group) == NULL);
	adw_toggle_group_set_active(group, 99);
	CHECK(adw_toggle_group_get_active(group) == G_MAXUINT);
	adw_toggle_group_set_active(group, 0);
	CHECK(adw_toggle_group_get_active(group) == 0);

	/* Removing a toggle before the active one adjusts index. */
	adw_toggle_group_set_active(group, 2);
	adw_toggle_group_remove(group, t2);
	CHECK(adw_toggle_group_get_n_toggles(group) == 3);
	CHECK(adw_toggle_group_get_active(group) == 1);
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(group), "three") == 0);
	adw_toggle_group_set_can_shrink(group, FALSE);
	CHECK(!adw_toggle_group_get_can_shrink(group));
	GtkWidget *b4 = gtk_widget_get_last_child(box);
	CHECK(b4 != NULL);
	adw_toggle_group_remove_all(group);
	CHECK(adw_toggle_group_get_n_toggles(group) == 0);
	CHECK(adw_toggle_group_get_active(group) == G_MAXUINT);
	destroy_window(window);
}

/* ================================================================== */
/* Carousel                                                           */
/* ================================================================== */

static int carousel_page_changes;
static void on_carousel_page_changed(AdwCarousel *carousel, guint page, gpointer data)
{
	(void)carousel;
	(void)data;
	carousel_page_changes++;
	if (page > 10)
		failures++;
}

static void test_carousel(void)
{
	AdwCarousel *carousel = ADW_CAROUSEL(adw_carousel_new());
	CHECK(carousel != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(carousel)), "carousel") == 0);
	CHECK(adw_carousel_get_n_pages(carousel) == 0);
	CHECK(adw_carousel_get_position(carousel) == 0.0);
	CHECK(adw_carousel_get_interactive(carousel));
	CHECK(adw_carousel_get_allow_mouse_drag(carousel));
	CHECK(adw_carousel_get_allow_scroll_wheel(carousel));
	CHECK(!adw_carousel_get_allow_long_swipes(carousel));
	CHECK(adw_carousel_get_reveal_duration(carousel) == 0);

	GtkWidget *p0 = fixed_box(200, 100);
	GtkWidget *p1 = fixed_box(200, 100);
	GtkWidget *p2 = fixed_box(200, 100);
	gtk_widget_add_css_class(p0, "t-red");
	gtk_widget_add_css_class(p1, "t-green");
	gtk_widget_add_css_class(p2, "t-blue");
	adw_carousel_append(carousel, p0);
	adw_carousel_append(carousel, p1);
	adw_carousel_insert(carousel, p2, 1);
	CHECK(adw_carousel_get_n_pages(carousel) == 3);
	CHECK(adw_carousel_get_nth_page(carousel, 0) == p0);
	CHECK(adw_carousel_get_nth_page(carousel, 1) == p2);
	CHECK(adw_carousel_get_nth_page(carousel, 2) == p1);
	CHECK(adw_carousel_get_nth_page(carousel, 3) == NULL);
	adw_carousel_reorder(carousel, p2, 2);
	CHECK(adw_carousel_get_nth_page(carousel, 1) == p1);
	CHECK(adw_carousel_get_nth_page(carousel, 2) == p2);

	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(carousel), GTK_ORIENTATION_HORIZONTAL, -1, &minw,
			   &natw, NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(carousel), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath,
			   NULL, NULL);
	CHECK(minw == 200 && natw == 200 && minh == 100 && nath == 100);
	gtk_widget_allocate(GTK_WIDGET(carousel), 200, 100, -1, NULL);
	check_bounds(p0, GTK_WIDGET(carousel), 0, 0, 200, 100, "carousel page0");
	check_bounds(p1, GTK_WIDGET(carousel), 0, 0, 0, 0, "carousel page1 hidden");

	carousel_page_changes = 0;
	g_signal_connect(carousel, "page-changed", G_CALLBACK(on_carousel_page_changed),
			 NULL);
	adw_carousel_scroll_to(carousel, p2, FALSE);
	CHECK(adw_carousel_get_position(carousel) == 2.0);
	CHECK(carousel_page_changes == 1);
	gtk_widget_allocate(GTK_WIDGET(carousel), 200, 100, -1, NULL);
	check_bounds(p2, GTK_WIDGET(carousel), 0, 0, 200, 100, "carousel page2");
	check_bounds(p0, GTK_WIDGET(carousel), 0, 0, 0, 0, "carousel page0 hidden");
	adw_carousel_scroll_to(carousel, p0, TRUE);
	CHECK(adw_carousel_get_position(carousel) == 0.0);
	CHECK(carousel_page_changes == 2);
	CHECK(adw_carousel_get_nth_page(carousel, 1) == p1);
	adw_carousel_remove(carousel, p1);
	CHECK(adw_carousel_get_n_pages(carousel) == 2);
	CHECK(adw_carousel_get_nth_page(carousel, 1) == p2);

	/* Drag navigation and pixels. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(carousel));
	GdkSurface *surface = present_window(window, 200, 100);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u); /* p0 red */
	carousel_page_changes = 0;
	gdk_headless_inject_pointer_motion(surface, 150, 50);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_motion(surface, 50, 50);
	sync_display();
	guint32 mid = pixel_at(surface, 190, 50);
	CHECK(mid == 0xff0000ffu);
	gdk_headless_inject_pointer_motion(surface, 20, 50);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(adw_carousel_get_position(carousel) == 1.0);
	CHECK(carousel_page_changes == 1);
	CHECK(pixel_at(surface, 100, 50) == 0xff0000ffu); /* p2 blue */
	adw_carousel_set_interactive(carousel, FALSE);
	adw_carousel_set_spacing(carousel, 8);
	CHECK(adw_carousel_get_spacing(carousel) == 8);
	adw_carousel_set_allow_mouse_drag(carousel, FALSE);
	CHECK(!adw_carousel_get_allow_mouse_drag(carousel));
	adw_carousel_set_allow_scroll_wheel(carousel, FALSE);
	CHECK(!adw_carousel_get_allow_scroll_wheel(carousel));
	adw_carousel_set_allow_long_swipes(carousel, TRUE);
	CHECK(adw_carousel_get_allow_long_swipes(carousel));
	adw_carousel_set_reveal_duration(carousel, 120);
	CHECK(adw_carousel_get_reveal_duration(carousel) == 120);
	AdwSpringParams *sp = adw_spring_params_new(0.8, 1.0, 200.0);
	adw_carousel_set_scroll_params(carousel, sp);
	CHECK(adw_carousel_get_scroll_params(carousel) == sp);
	adw_spring_params_unref(sp);
	destroy_window(window);
}

/* ================================================================== */
/* ToolbarView / HeaderBar                                            */
/* ================================================================== */

static void test_toolbar_view(void)
{
	AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	CHECK(tv != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(tv)), "toolbarview") == 0);
	CHECK(adw_toolbar_view_get_top_bar_style(tv) == ADW_TOOLBAR_FLAT);
	CHECK(adw_toolbar_view_get_bottom_bar_style(tv) == ADW_TOOLBAR_FLAT);
	CHECK(adw_toolbar_view_get_reveal_top_bars(tv));
	CHECK(adw_toolbar_view_get_reveal_bottom_bars(tv));
	CHECK(!adw_toolbar_view_get_extend_content_to_top_edge(tv));
	CHECK(!adw_toolbar_view_get_extend_content_to_bottom_edge(tv));

	GtkWidget *top1 = fixed_box(100, 40);
	GtkWidget *top2 = fixed_box(100, 30);
	GtkWidget *content = fixed_box(100, 50);
	GtkWidget *bottom = fixed_box(100, 20);
	adw_toolbar_view_add_top_bar(tv, top1);
	adw_toolbar_view_add_top_bar(tv, top2);
	adw_toolbar_view_add_bottom_bar(tv, bottom);
	adw_toolbar_view_set_content(tv, content);
	CHECK(adw_toolbar_view_get_content(tv) == content);
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(tv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(tv), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	/* Two visible top bars collapse their outer spacing (3px top/bottom). */
	CHECK(minw == 100 && minh == 40 + 30 + 50 + 20 + 6);
	gtk_widget_allocate(GTK_WIDGET(tv), 300, 140, -1, NULL);
	check_bounds(top1, GTK_WIDGET(tv), 0, 3, 300, 40, "toolbar top1");
	check_bounds(top2, GTK_WIDGET(tv), 0, 43, 300, 30, "toolbar top2");
	check_bounds(content, GTK_WIDGET(tv), 0, 76, 300, 44, "toolbar content");
	check_bounds(bottom, GTK_WIDGET(tv), 0, 120, 300, 20, "toolbar bottom");
	CHECK(adw_toolbar_view_get_top_bar_height(tv) == 76);
	CHECK(adw_toolbar_view_get_bottom_bar_height(tv) == 20);
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(tv), "undershoot-top"));
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(tv), "undershoot-bottom"));

	adw_toolbar_view_set_top_bar_style(tv, ADW_TOOLBAR_RAISED_BORDER);
	CHECK(adw_toolbar_view_get_top_bar_style(tv) == ADW_TOOLBAR_RAISED_BORDER);
	adw_toolbar_view_set_bottom_bar_style(tv, ADW_TOOLBAR_RAISED);
	CHECK(adw_toolbar_view_get_bottom_bar_style(tv) == ADW_TOOLBAR_RAISED);
	GtkWidget *top_box = gtk_widget_get_parent(top1);
	GtkWidget *bottom_box = gtk_widget_get_parent(bottom);
	CHECK(gtk_widget_has_css_class(top_box, "top-bar"));
	CHECK(gtk_widget_has_css_class(top_box, "collapse-spacing"));
	CHECK(gtk_widget_has_css_class(top_box, "raised"));
	CHECK(gtk_widget_has_css_class(top_box, "border"));
	CHECK(gtk_widget_has_css_class(bottom_box, "bottom-bar"));
	CHECK(gtk_widget_has_css_class(bottom_box, "raised"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(tv), "undershoot-top"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(tv), "undershoot-bottom"));
	CHECK(!gtk_widget_has_css_class(bottom_box, "border"));

	/* Reveal top false collapses top bars. */
	adw_toolbar_view_set_reveal_top_bars(tv, FALSE);
	CHECK(!adw_toolbar_view_get_reveal_top_bars(tv));
	gtk_widget_measure(GTK_WIDGET(tv), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minh == 50 + 20);
	gtk_widget_allocate(GTK_WIDGET(tv), 300, 70, -1, NULL);
	check_bounds(content, GTK_WIDGET(tv), 0, 0, 300, 50, "toolbar no top content");
	check_bounds(bottom, GTK_WIDGET(tv), 0, 50, 300, 20, "toolbar no top bottom");
	CHECK(adw_toolbar_view_get_top_bar_height(tv) == 0);
	adw_toolbar_view_set_reveal_top_bars(tv, TRUE);
	adw_toolbar_view_set_reveal_bottom_bars(tv, FALSE);
	gtk_widget_measure(GTK_WIDGET(tv), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minh == 40 + 30 + 50 + 6);
	adw_toolbar_view_set_reveal_bottom_bars(tv, TRUE);

	/* Extend content under top/bottom bars; bars paint on top. */
	GtkWidget *red_content = colored_box(100, 50, "t-red");
	gtk_widget_set_hexpand(red_content, TRUE);
	gtk_widget_set_vexpand(red_content, TRUE);
	adw_toolbar_view_set_content(tv, red_content);
	adw_toolbar_view_set_top_bar_style(tv, ADW_TOOLBAR_FLAT);
	adw_toolbar_view_set_bottom_bar_style(tv, ADW_TOOLBAR_FLAT);
	GtkWidget *blue_top = colored_box(100, 40, "t-blue");
	gtk_widget_set_hexpand(blue_top, TRUE);
	adw_toolbar_view_remove(tv, top1);
	adw_toolbar_view_remove(tv, top2);
	adw_toolbar_view_remove(tv, bottom);
	adw_toolbar_view_add_top_bar(tv, blue_top);
	adw_toolbar_view_set_extend_content_to_top_edge(tv, TRUE);
	CHECK(adw_toolbar_view_get_extend_content_to_top_edge(tv));
	gtk_widget_allocate(GTK_WIDGET(tv), 300, 100, -1, NULL);
	check_bounds(red_content, GTK_WIDGET(tv), 0, 0, 300, 100, "extend content");
	check_bounds(blue_top, GTK_WIDGET(tv), 0, 0, 300, 40, "extend top bar");

	/* Tiny height: bars clamp to available height and content never goes negative. */
	AdwToolbarView *tiny = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	GtkWidget *tiny_top = fixed_box(100, 40);
	GtkWidget *tiny_content = fixed_box(100, 50);
	GtkWidget *tiny_bottom = fixed_box(100, 20);
	adw_toolbar_view_add_top_bar(tiny, tiny_top);
	adw_toolbar_view_set_content(tiny, tiny_content);
	adw_toolbar_view_add_bottom_bar(tiny, tiny_bottom);
	gtk_widget_measure(GTK_WIDGET(tiny), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath,
			   NULL, NULL);
	CHECK(minh == 110 && nath == 110);
	gtk_widget_allocate(GTK_WIDGET(tiny), 200, 80, -1, NULL);
	check_bounds(tiny_top, GTK_WIDGET(tiny), 0, 0, 200, 40, "toolbar tiny top");
	check_bounds(tiny_content, GTK_WIDGET(tiny), 0, 40, 200, 20, "toolbar tiny content");
	check_bounds(tiny_bottom, GTK_WIDGET(tiny), 0, 60, 200, 20, "toolbar tiny bottom");
	CHECK(adw_toolbar_view_get_top_bar_height(tiny) == 40);
	CHECK(adw_toolbar_view_get_bottom_bar_height(tiny) == 20);
	destroy_widget(GTK_WIDGET(tiny));

	GtkWidget *window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(tv));
	GdkSurface *surface = present_window(window, 300, 100);
	check_pixel(surface, 100, 10, 0xff0000ffu, "toolbar top bar on top (blue)");
	check_pixel(surface, 100, 50, 0xffff0000u, "toolbar content red");
	destroy_window(window);
}

static void test_header_bar(void)
{
	AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
	CHECK(hb != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(hb)), "headerbar") == 0);
	CHECK(adw_header_bar_get_show_start_title_buttons(hb));
	CHECK(adw_header_bar_get_show_end_title_buttons(hb));
	CHECK(adw_header_bar_get_show_back_button(hb));
	CHECK(adw_header_bar_get_show_title(hb));
	CHECK(adw_header_bar_get_centering_policy(hb) == ADW_CENTERING_POLICY_LOOSE);
	CHECK(adw_header_bar_get_decoration_layout(hb) == NULL);

	GtkWidget *start = gtk_button_new_with_label("Start");
	GtkWidget *end = gtk_button_new_with_label("End");
	adw_header_bar_pack_start(hb, start);
	adw_header_bar_pack_end(hb, end);
	CHECK(gtk_widget_get_ancestor(start, ADW_TYPE_HEADER_BAR) == GTK_WIDGET(hb));
	CHECK(gtk_widget_get_ancestor(end, ADW_TYPE_HEADER_BAR) == GTK_WIDGET(hb));
	CHECK(adw_header_bar_get_title_widget(hb) == NULL);

	int minh = 0, nath = 0, minw = 0, natw = 0;
	gtk_widget_measure(GTK_WIDGET(hb), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(hb), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minh >= 46);
	CHECK(minw > 0);

	/* Fallback title comes from window title. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Window Title");
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(hb));
	GdkSurface *surface = present_window(window, 420, 90);
	gdk_display_sync(gdk_display_get_default());
	GtkWidget *title = find_class(GTK_WIDGET(hb), "title");
	CHECK(title != NULL);
	CHECK(gtk_widget_get_visible(title));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Window Title") == 0);
	adw_header_bar_set_show_title(hb, FALSE);
	CHECK(!adw_header_bar_get_show_title(hb));
	sync_display();
	CHECK(!gtk_widget_get_visible(title));
	adw_header_bar_set_show_title(hb, TRUE);
	sync_display();
	CHECK(gtk_widget_get_visible(title));

	/* Custom title widget replaces fallback. */
	GtkWidget *wt = adw_window_title_new("Custom", "Sub");
	adw_header_bar_set_title_widget(hb, wt);
	CHECK(adw_header_bar_get_title_widget(hb) == wt);
	CHECK(gtk_widget_get_visible(wt));
	adw_header_bar_set_show_title(hb, FALSE);
	sync_display();
	CHECK(!gtk_widget_get_visible(wt));
	adw_header_bar_set_show_title(hb, TRUE);
	sync_display();
	CHECK(gtk_widget_get_visible(wt));
	adw_header_bar_set_title_widget(hb, NULL);
	CHECK(adw_header_bar_get_title_widget(hb) == NULL);

	adw_header_bar_set_show_start_title_buttons(hb, FALSE);
	CHECK(!adw_header_bar_get_show_start_title_buttons(hb));
	adw_header_bar_set_show_end_title_buttons(hb, FALSE);
	CHECK(!adw_header_bar_get_show_end_title_buttons(hb));
	adw_header_bar_set_show_back_button(hb, FALSE);
	CHECK(!adw_header_bar_get_show_back_button(hb));
	adw_header_bar_set_show_back_button(hb, TRUE);
	adw_header_bar_set_centering_policy(hb, ADW_CENTERING_POLICY_STRICT);
	CHECK(adw_header_bar_get_centering_policy(hb) == ADW_CENTERING_POLICY_STRICT);
	adw_header_bar_set_decoration_layout(hb, "menu:minimize,maximize,close");
	CHECK(g_strcmp0(adw_header_bar_get_decoration_layout(hb),
			"menu:minimize,maximize,close") == 0);
	start = gtk_button_new_with_label("Start2");
	adw_header_bar_pack_start(hb, start);
	adw_header_bar_remove(hb, start);
	sync_display();
	check_pixel(surface, 20, 2, 0xff2e2e32u, "headerbar dark background");
	/* :backdrop is inherited from the toplevel to descendants. */
	gtk_widget_set_state_flags(GTK_WIDGET(window), GTK_STATE_FLAG_BACKDROP, FALSE);
	CHECK((gtk_widget_get_state_flags(GTK_WIDGET(hb)) & GTK_STATE_FLAG_BACKDROP) != 0);
	gtk_widget_unset_state_flags(GTK_WIDGET(window), GTK_STATE_FLAG_BACKDROP);
	CHECK((gtk_widget_get_state_flags(GTK_WIDGET(hb)) & GTK_STATE_FLAG_BACKDROP) == 0);
	destroy_window(window);

	/* HeaderBar inside ToolbarView is flat (transparent over window). */
	GtkWidget *window2 = gtk_window_new();
	GtkWidget *tv = adw_toolbar_view_new();
	AdwHeaderBar *hb2 = ADW_HEADER_BAR(adw_header_bar_new());
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), GTK_WIDGET(hb2));
	GtkWidget *content = colored_box(100, 100, "t-red");
	gtk_widget_set_vexpand(content, TRUE);
	gtk_widget_set_hexpand(content, TRUE);
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), content);
	gtk_window_set_child(GTK_WINDOW(window2), tv);
	surface = present_window(window2, 400, 200);
	check_pixel(surface, 200, 20, 0xff222226u, "toolbar headerbar flat");
	check_pixel(surface, 200, 100, 0xffff0000u, "toolbar content");
	destroy_window(window2);

	/* Back button integration with NavigationView. */
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *p1 = adw_navigation_page_new(gtk_label_new("first"), "First");
	AdwNavigationPage *p2 = adw_navigation_page_new(NULL, "Second");
	GtkWidget *tv2 = adw_toolbar_view_new();
	AdwHeaderBar *hb3 = ADW_HEADER_BAR(adw_header_bar_new());
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv2), GTK_WIDGET(hb3));
	GtkWidget *c2 = gtk_label_new("second content");
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv2), c2);
	adw_navigation_page_set_child(p2, tv2);
	adw_navigation_view_add(nav, p1);
	adw_navigation_view_add(nav, p2);
	adw_navigation_view_push(nav, p2);
	GtkWidget *window3 = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window3), GTK_WIDGET(nav));
	surface = present_window(window3, 400, 200);
	GtkWidget *back = find_class(GTK_WIDGET(hb3), "back-button");
	CHECK(back != NULL);
	CHECK(GTK_IS_BUTTON(back));
	CHECK(gtk_button_get_child(GTK_BUTTON(back)) != NULL);
	CHECK(GTK_IS_IMAGE(gtk_button_get_child(GTK_BUTTON(back))));
	CHECK(g_strcmp0(gtk_image_get_icon_name(
			GTK_IMAGE(gtk_button_get_child(GTK_BUTTON(back)))),
			"go-previous-symbolic") == 0);
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(back), "Back") == 0);
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_widget_get_visible(back));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(find_class(GTK_WIDGET(hb3), "title"))),
			"Second") == 0);
	graphene_rect_t bb;
	CHECK(gtk_widget_compute_bounds(back, window3, &bb));
	gdk_headless_inject_pointer_motion(surface, bb.origin.x + bb.size.width / 2,
					   bb.origin.y + bb.size.height / 2);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	destroy_window(window3);
}

static GtkWidget *split_header_page_new(const char *title, AdwHeaderBar **out_hb)
{
	GtkWidget *tv = adw_toolbar_view_new();
	AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
	*out_hb = hb;
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), GTK_WIDGET(hb));
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_vexpand(content, TRUE);
	gtk_widget_set_hexpand(content, TRUE);
	gtk_box_append(GTK_BOX(content), gtk_label_new(title));
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), content);
	return GTK_WIDGET(g_object_new(ADW_TYPE_NAVIGATION_PAGE,
				       "title", title, "child", tv, NULL));
}

static void test_split_view_title_buttons(void)
{
	/* AdwOverlaySplitView: window controls stay on the outer edge only. */
	AdwOverlaySplitView *osv = ADW_OVERLAY_SPLIT_VIEW(adw_overlay_split_view_new());
	AdwHeaderBar *sidebar_hb = NULL, *content_hb = NULL;
	GtkWidget *sidebar_page = split_header_page_new("Sidebar", &sidebar_hb);
	GtkWidget *content_page = split_header_page_new("Content", &content_hb);
	adw_overlay_split_view_set_sidebar(osv, sidebar_page);
	adw_overlay_split_view_set_content(osv, content_page);

	/* D-Spy-style explicit controls bound to collapsed in the sidebar. */
	GtkWindowControls *explicit_controls =
		GTK_WINDOW_CONTROLS(gtk_window_controls_new(GTK_PACK_END));
	gtk_widget_set_visible(GTK_WIDGET(explicit_controls), FALSE);
	adw_header_bar_pack_end(sidebar_hb, GTK_WIDGET(explicit_controls));

	GtkWidget *window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(osv));
	present_window(window, 800, 400);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(sidebar_hb)) == 0);
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 1);
	CHECK(adw_overlay_split_view_get_sidebar_position(osv) == GTK_PACK_START);

	/* Sidebar at the end moves the window controls to the sidebar header. */
	adw_overlay_split_view_set_sidebar_position(osv, GTK_PACK_END);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(sidebar_hb)) == 1);
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 0);
	adw_overlay_split_view_set_sidebar_position(osv, GTK_PACK_START);
	adw_overlay_split_view_set_show_sidebar(osv, FALSE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 1);
	adw_overlay_split_view_set_show_sidebar(osv, TRUE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 1);

	/* Collapsed overlay: auto controls leave the sidebar pane; the app's
	 * explicit close control is the only one there (no duplicate). */
	gtk_widget_set_visible(GTK_WIDGET(explicit_controls), TRUE);
	adw_overlay_split_view_set_collapsed(osv, TRUE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(sidebar_hb)) == 1);
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 1);
	adw_overlay_split_view_set_collapsed(osv, FALSE);
	gtk_widget_set_visible(GTK_WIDGET(explicit_controls), FALSE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(sidebar_hb)) == 0);
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 1);

	adw_header_bar_set_show_end_title_buttons(content_hb, FALSE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 0);
	adw_header_bar_set_show_end_title_buttons(content_hb, TRUE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(content_hb)) == 1);
	destroy_window(window);

	/* AdwNavigationSplitView: content header owns end controls at START. */
	AdwNavigationSplitView *nsv =
		ADW_NAVIGATION_SPLIT_VIEW(adw_navigation_split_view_new());
	AdwHeaderBar *nav_sidebar_hb = NULL, *nav_content_hb = NULL;
	GtkWidget *nav_sidebar = split_header_page_new("NavSidebar", &nav_sidebar_hb);
	GtkWidget *nav_content = split_header_page_new("NavContent", &nav_content_hb);
	adw_navigation_split_view_set_sidebar(nsv, ADW_NAVIGATION_PAGE(nav_sidebar));
	adw_navigation_split_view_set_content(nsv, ADW_NAVIGATION_PAGE(nav_content));
	window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(nsv));
	present_window(window, 800, 400);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_sidebar_hb)) == 0);
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_content_hb)) == 1);
	adw_navigation_split_view_set_sidebar_position(nsv, GTK_PACK_END);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_sidebar_hb)) == 1);
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_content_hb)) == 0);
	adw_navigation_split_view_set_collapsed(nsv, TRUE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_sidebar_hb)) == 1);
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_content_hb)) == 0);
	adw_navigation_split_view_set_show_content(nsv, TRUE);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(nav_content_hb)) == 1);
	destroy_window(window);

	/* A header bar inside an AdwDialog only exposes the dialog close. */
	GtkWidget *parent = gtk_window_new();
	GtkWidget *parent_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(parent), parent_box);
	present_window(parent, 500, 400);
	AdwDialog *dialog = adw_dialog_new();
	GtkWidget *dialog_tv = adw_toolbar_view_new();
	GtkWidget *dialog_hb = adw_header_bar_new();
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(dialog_tv), dialog_hb);
	GtkWidget *dialog_content = gtk_label_new("dialog");
	gtk_widget_set_vexpand(dialog_content, TRUE);
	gtk_widget_set_hexpand(dialog_content, TRUE);
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(dialog_tv), dialog_content);
	adw_dialog_set_child(dialog, dialog_tv);
	adw_dialog_set_title(dialog, "Dialog");
	g_object_ref_sink(dialog);
	adw_dialog_present(dialog, parent_box);
	sync_display();
	CHECK(count_visible_close_rec(GTK_WIDGET(dialog_hb)) == 1);
	/* The dialog action closes the dialog, not the parent window. */
	GtkWidget *close = find_class(GTK_WIDGET(dialog_hb), "close");
	CHECK(close != NULL && GTK_IS_BUTTON(close));
	if (close)
		gtk_widget_activate(close);
	sync_display();
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(dialog)));
	CHECK(gtk_widget_get_visible(parent));
	g_object_unref(dialog);
	destroy_window(parent);
}

/* ================================================================== */
/* NavigationView / Split views                                       */
/* ================================================================== */

static int page_showing, page_shown, page_hiding, page_hidden;

typedef struct {
	AdwNavigationPage parent_instance;
} TestNavPage;
typedef struct {
	AdwNavigationPageClass parent_class;
} TestNavPageClass;
typedef struct {
	guint dummy;
} TestNavPagePrivate;

static void test_nav_page_showing(AdwNavigationPage *p)
{
	(void)p;
	page_showing++;
}
static void test_nav_page_shown(AdwNavigationPage *p)
{
	(void)p;
	page_shown++;
}
static void test_nav_page_hiding(AdwNavigationPage *p)
{
	(void)p;
	page_hiding++;
}
static void test_nav_page_hidden(AdwNavigationPage *p)
{
	(void)p;
	page_hidden++;
}

GType test_nav_page_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(TestNavPage, test_nav_page, ADW_TYPE_NAVIGATION_PAGE)

static void test_nav_page_class_init(TestNavPageClass *klass)
{
	AdwNavigationPageClass *nav_class = ADW_NAVIGATION_PAGE_CLASS(klass);
	nav_class->showing = test_nav_page_showing;
	nav_class->shown = test_nav_page_shown;
	nav_class->hiding = test_nav_page_hiding;
	nav_class->hidden = test_nav_page_hidden;
}

static void test_nav_page_init(TestNavPage *self)
{
	(void)self;
}

static void test_navigation_view(void)
{
	page_showing = page_shown = page_hiding = page_hidden = 0;
	AdwNavigationView *nv = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	CHECK(nv != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(nv)), "navigationview") == 0);
	CHECK(adw_navigation_view_get_visible_page(nv) == NULL);
	CHECK(adw_navigation_view_get_visible_page_tag(nv) == NULL);
	CHECK(!adw_navigation_view_pop(nv));
	CHECK(adw_navigation_view_get_hhomogeneous(nv) == FALSE);
	CHECK(adw_navigation_view_get_vhomogeneous(nv) == FALSE);
	CHECK(adw_navigation_view_get_animate_transitions(nv));
	CHECK(adw_navigation_view_get_pop_on_escape(nv));
	adw_navigation_view_set_animate_transitions(nv, FALSE);
	CHECK(!adw_navigation_view_get_animate_transitions(nv));
	adw_navigation_view_set_pop_on_escape(nv, FALSE);
	CHECK(!adw_navigation_view_get_pop_on_escape(nv));

	AdwNavigationPage *root = adw_navigation_page_new_with_tag(
		fixed_box(100, 80), "Root", "root");
	AdwNavigationPage *second = adw_navigation_page_new(fixed_box(200, 90), "Second");
	AdwNavigationPage *third = adw_navigation_page_new_with_tag(
		fixed_box(150, 70), "Third", "third");
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(root)),
			"navigationpage") == 0);
	adw_navigation_page_set_tag(second, "second");
	adw_navigation_page_set_can_pop(second, FALSE);
	CHECK(!adw_navigation_page_get_can_pop(second));
	adw_navigation_page_set_can_pop(second, TRUE);
	adw_navigation_view_add(nv, root);
	CHECK(adw_navigation_view_get_visible_page(nv) == root);
	CHECK(g_strcmp0(adw_navigation_view_get_visible_page_tag(nv), "root") == 0);
	adw_navigation_view_add(nv, third);
	adw_navigation_view_add(nv, second);
	CHECK(adw_navigation_view_find_page(nv, "third") == third);
	CHECK(adw_navigation_view_find_page(nv, "missing") == NULL);
	CHECK(adw_navigation_view_get_previous_page(nv, root) == NULL);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(root)) == GTK_WIDGET(nv));

	/* Measure uses visible page unless homogeneous. */
	int minw = 0, natw = 0;
	gtk_widget_measure(GTK_WIDGET(nv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	CHECK(minw == 100 && natw == 100);
	adw_navigation_view_set_hhomogeneous(nv, TRUE);
	gtk_widget_measure(GTK_WIDGET(nv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	CHECK(minw == 200 && natw == 200);
	adw_navigation_view_set_hhomogeneous(nv, FALSE);
	adw_navigation_view_set_vhomogeneous(nv, TRUE);
	gtk_widget_measure(GTK_WIDGET(nv), GTK_ORIENTATION_VERTICAL, -1, &minw, &natw, NULL,
			   NULL);
	CHECK(minw == 90 && natw == 90);
	adw_navigation_view_set_vhomogeneous(nv, FALSE);

	/* Push/pop and lifecycle vfuncs. */
	page_showing = page_shown = page_hiding = page_hidden = 0;
	adw_navigation_view_push(nv, second);
	CHECK(adw_navigation_view_get_visible_page(nv) == second);
	CHECK(g_strcmp0(adw_navigation_view_get_visible_page_tag(nv), "second") == 0);
	CHECK(adw_navigation_view_get_previous_page(nv, second) == root);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(second)) == GTK_WIDGET(nv));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(root)) == NULL);
	gtk_widget_allocate(GTK_WIDGET(nv), 300, 200, -1, NULL);
	graphene_rect_t vis_bounds;
	CHECK(gtk_widget_compute_bounds(GTK_WIDGET(second), GTK_WIDGET(nv), &vis_bounds));
	CHECK(vis_bounds.size.width == 300 && vis_bounds.size.height == 200);

	/* can-pop blocks pop. */
	adw_navigation_page_set_can_pop(second, FALSE);
	CHECK(!adw_navigation_view_pop(nv));
	adw_navigation_page_set_can_pop(second, TRUE);
	adw_navigation_view_push(nv, third);
	CHECK(adw_navigation_view_get_visible_page(nv) == third);
	CHECK(adw_navigation_view_pop_to_page(nv, root));
	CHECK(adw_navigation_view_get_visible_page(nv) == root);

	/* push_by_tag / pop_to_tag */
	adw_navigation_view_push_by_tag(nv, "third");
	CHECK(adw_navigation_view_get_visible_page(nv) == third);
	CHECK(adw_navigation_view_pop_to_tag(nv, "root"));
	CHECK(adw_navigation_view_get_visible_page(nv) == root);
	adw_navigation_view_push_by_tag(nv, "missing");
	CHECK(adw_navigation_view_get_visible_page(nv) == root);

	/* Dynamic page is destroyed when popped. */
	page_showing = page_shown = page_hiding = page_hidden = 0;
	TestNavPage *dyn = g_object_new(test_nav_page_get_type(), NULL);
	adw_navigation_page_set_title(ADW_NAVIGATION_PAGE(dyn), "Dyn");
	adw_navigation_page_set_child(ADW_NAVIGATION_PAGE(dyn), fixed_box(50, 50));
	adw_navigation_view_push(nv, ADW_NAVIGATION_PAGE(dyn));
	CHECK(adw_navigation_view_get_visible_page(nv) == ADW_NAVIGATION_PAGE(dyn));
	CHECK(page_showing == 1 && page_shown == 1);
	CHECK(page_hiding == 0 && page_hidden == 0);
	adw_navigation_view_push(nv, second);
	CHECK(adw_navigation_view_pop(nv));
	CHECK(adw_navigation_view_get_visible_page(nv) == ADW_NAVIGATION_PAGE(dyn));
	CHECK(page_showing == 2 && page_hiding == 1);
	adw_navigation_view_pop(nv);
	CHECK(adw_navigation_view_get_visible_page(nv) == root);
	CHECK(page_hiding == 2 && page_hidden == 2);

	/* Navigation stack model. */
	GListModel *model = adw_navigation_view_get_navigation_stack(nv);
	CHECK(model != NULL);
	if (model) {
		CHECK(g_list_model_get_n_items(model) == 1);
		AdwNavigationPage *item = g_list_model_get_item(model, 0);
		CHECK(item == root);
		if (item)
			g_object_unref(item);
		g_object_unref(model);
	}

	/* replace and replace_with_tags. */
	AdwNavigationView *nv2 = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *a = adw_navigation_page_new_with_tag(gtk_label_new("a"), "A",
								 "tag-a");
	AdwNavigationPage *b = adw_navigation_page_new_with_tag(gtk_label_new("b"), "B",
								 "tag-b");
	adw_navigation_view_add(nv2, a);
	adw_navigation_view_add(nv2, b);
	AdwNavigationPage *stack_pages[] = { a, b };
	adw_navigation_view_replace(nv2, stack_pages, 2);
	CHECK(adw_navigation_view_get_visible_page(nv2) == b);
	const char *tags[] = { "tag-a" };
	adw_navigation_view_replace_with_tags(nv2, tags, 1);
	CHECK(adw_navigation_view_get_visible_page(nv2) == a);
	adw_navigation_view_replace(nv2, NULL, 0);
	CHECK(adw_navigation_view_get_visible_page(nv2) == NULL);
	destroy_widget(GTK_WIDGET(nv2));
	destroy_widget(GTK_WIDGET(nv));
}

static void test_navigation_split_view(void)
{
	AdwNavigationSplitView *nsv = ADW_NAVIGATION_SPLIT_VIEW(adw_navigation_split_view_new());
	CHECK(nsv != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(nsv)), "navigationsplitview") == 0);
	AdwNavigationPage *side_page = adw_navigation_page_new(fixed_box(120, 80), "Side");
	AdwNavigationPage *content_page = adw_navigation_page_new(fixed_box(200, 100),
								   "Content");
	adw_navigation_split_view_set_sidebar(nsv, side_page);
	adw_navigation_split_view_set_content(nsv, content_page);
	CHECK(adw_navigation_split_view_get_sidebar(nsv) == side_page);
	CHECK(adw_navigation_split_view_get_content(nsv) == content_page);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(side_page)) == GTK_WIDGET(nsv));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(content_page)) == GTK_WIDGET(nsv));

	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(nsv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(nsv), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minw == 320 && natw == 320);
	CHECK(minh == 100 && nath == 100);
	/* Not collapsed: sidebar fraction 0.25 of 600 = 150 -> clamped to 180. */
	gtk_widget_allocate(GTK_WIDGET(nsv), 600, 200, -1, NULL);
	check_bounds(GTK_WIDGET(side_page), GTK_WIDGET(nsv), 0, 0, 180, 200,
		     "nav split sidebar");
	check_bounds(GTK_WIDGET(content_page), GTK_WIDGET(nsv), 180, 0, 420, 200,
		     "nav split content");
	adw_navigation_split_view_set_sidebar_position(nsv, GTK_PACK_END);
	gtk_widget_allocate(GTK_WIDGET(nsv), 600, 200, -1, NULL);
	check_bounds(GTK_WIDGET(content_page), GTK_WIDGET(nsv), 0, 0, 420, 200,
		     "nav split end content");
	check_bounds(GTK_WIDGET(side_page), GTK_WIDGET(nsv), 420, 0, 180, 200,
		     "nav split end sidebar");
	adw_navigation_split_view_set_max_sidebar_width(nsv, 240);
	adw_navigation_split_view_set_min_sidebar_width(nsv, 100);
	adw_navigation_split_view_set_sidebar_width_fraction(nsv, 0.4);
	gtk_widget_allocate(GTK_WIDGET(nsv), 1000, 200, -1, NULL);
	check_bounds(GTK_WIDGET(side_page), GTK_WIDGET(nsv), 760, 0, 240, 200,
		     "nav split fraction clamp");
	adw_navigation_split_view_set_sidebar_width_unit(nsv, ADW_LENGTH_UNIT_PT);
	CHECK(adw_navigation_split_view_get_sidebar_width_unit(nsv) == ADW_LENGTH_UNIT_PT);
	CHECK(adw_navigation_split_view_get_min_sidebar_width(nsv) == 100.0);
	CHECK(adw_navigation_split_view_get_max_sidebar_width(nsv) == 240.0);
	CHECK(adw_navigation_split_view_get_sidebar_width_fraction(nsv) == 0.4);
	CHECK(adw_navigation_split_view_get_sidebar_position(nsv) == GTK_PACK_END);

	/* Collapsed shows sidebar or content as single page. */
	adw_navigation_split_view_set_collapsed(nsv, TRUE);
	CHECK(adw_navigation_split_view_get_collapsed(nsv));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(side_page)) == GTK_WIDGET(nsv));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(content_page)) == NULL);
	gtk_widget_measure(GTK_WIDGET(nsv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, NULL,
			   NULL, NULL);
	CHECK(minw == 120);
	gtk_widget_allocate(GTK_WIDGET(nsv), 500, 300, -1, NULL);
	check_bounds(GTK_WIDGET(side_page), GTK_WIDGET(nsv), 0, 0, 500, 300,
		     "nav split collapsed sidebar");
	adw_navigation_split_view_set_show_content(nsv, TRUE);
	CHECK(adw_navigation_split_view_get_show_content(nsv));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(content_page)) == GTK_WIDGET(nsv));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(side_page)) == NULL);
	gtk_widget_measure(GTK_WIDGET(nsv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, NULL,
			   NULL, NULL);
	CHECK(minw == 200);
	gtk_widget_allocate(GTK_WIDGET(nsv), 500, 300, -1, NULL);
	check_bounds(GTK_WIDGET(content_page), GTK_WIDGET(nsv), 0, 0, 500, 300,
		     "nav split collapsed content");
	destroy_widget(GTK_WIDGET(nsv));
}

static void test_overlay_split_view(void)
{
	AdwOverlaySplitView *osv = ADW_OVERLAY_SPLIT_VIEW(adw_overlay_split_view_new());
	CHECK(osv != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(osv)), "overlaysplitview") == 0);
	GtkWidget *sidebar = colored_box(150, 80, "t-blue");
	GtkWidget *content = colored_box(200, 100, "t-red");
	gtk_widget_set_hexpand(content, TRUE);
	gtk_widget_set_vexpand(content, TRUE);
	adw_overlay_split_view_set_sidebar(osv, sidebar);
	adw_overlay_split_view_set_content(osv, content);
	CHECK(adw_overlay_split_view_get_sidebar(osv) == sidebar);
	CHECK(adw_overlay_split_view_get_content(osv) == content);
	CHECK(adw_overlay_split_view_get_show_sidebar(osv));
	CHECK(!adw_overlay_split_view_get_collapsed(osv));
	CHECK(!adw_overlay_split_view_get_pin_sidebar(osv));
	CHECK(adw_overlay_split_view_get_enable_show_gesture(osv));
	CHECK(adw_overlay_split_view_get_enable_hide_gesture(osv));
	CHECK(adw_overlay_split_view_get_sidebar_position(osv) == GTK_PACK_START);

	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(osv), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(osv), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minw == 350);
	CHECK(minh == 100);
	gtk_widget_allocate(GTK_WIDGET(osv), 600, 200, -1, NULL);
	check_bounds(sidebar, GTK_WIDGET(osv), 0, 0, 180, 200, "overlay sidebar inline");
	check_bounds(content, GTK_WIDGET(osv), 180, 0, 420, 200, "overlay content inline");
	adw_overlay_split_view_set_sidebar_position(osv, GTK_PACK_END);
	gtk_widget_allocate(GTK_WIDGET(osv), 600, 200, -1, NULL);
	check_bounds(content, GTK_WIDGET(osv), 0, 0, 420, 200, "overlay end content");
	check_bounds(sidebar, GTK_WIDGET(osv), 420, 0, 180, 200, "overlay end sidebar");

	/* Hide inline sidebar: content fills. */
	adw_overlay_split_view_set_show_sidebar(osv, FALSE);
	gtk_widget_allocate(GTK_WIDGET(osv), 600, 200, -1, NULL);
	check_bounds(content, GTK_WIDGET(osv), 0, 0, 600, 200, "overlay hidden content");
	adw_overlay_split_view_set_show_sidebar(osv, TRUE);
	adw_overlay_split_view_set_sidebar_position(osv, GTK_PACK_START);

	/* Collapse hides sidebar unless pinned. */
	adw_overlay_split_view_set_collapsed(osv, TRUE);
	CHECK(adw_overlay_split_view_get_collapsed(osv));
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_collapsed(osv, FALSE);
	CHECK(adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_pin_sidebar(osv, TRUE);
	CHECK(adw_overlay_split_view_get_pin_sidebar(osv));
	adw_overlay_split_view_set_show_sidebar(osv, FALSE);
	adw_overlay_split_view_set_collapsed(osv, TRUE);
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_collapsed(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_pin_sidebar(osv, FALSE);
	adw_overlay_split_view_set_show_sidebar(osv, TRUE);

	/* Overlay layout + scrim pixels + scrim click dismiss. */
	adw_overlay_split_view_set_collapsed(osv, TRUE);
	adw_overlay_split_view_set_show_sidebar(osv, TRUE);
	gtk_widget_allocate(GTK_WIDGET(osv), 600, 200, -1, NULL);
	check_bounds(content, GTK_WIDGET(osv), 0, 0, 600, 200, "overlay collapsed content");
	check_bounds(sidebar, GTK_WIDGET(osv), 0, 0, 180, 200, "overlay collapsed sidebar");

	GtkWidget *window = gtk_window_new();
	g_object_ref(osv); /* keep alive after window destroy for property tests */
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(osv));
	GdkSurface *surface = present_window(window, 600, 200);
	/* Sidebar blue; content red dimmed by scrim. */
	check_pixel(surface, 50, 100, 0xff0000ffu, "overlay sidebar pixel");
	guint32 scrimmed = pixel_at(surface, 400, 100);
	CHECK(scrimmed != 0xffff0000u);
	CHECK(((scrimmed >> 16) & 0xffu) > 0 && ((scrimmed >> 16) & 0xffu) < 0xff);
	/* Click on scrim area closes sidebar. */
	gdk_headless_inject_pointer_motion(surface, 450, 100);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	check_pixel(surface, 400, 100, 0xffff0000u, "overlay content pure red");
	destroy_window(window);

	/* Gestures and sizing properties. */
	adw_overlay_split_view_set_enable_show_gesture(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_enable_show_gesture(osv));
	adw_overlay_split_view_set_enable_hide_gesture(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_enable_hide_gesture(osv));
	adw_overlay_split_view_set_min_sidebar_width(osv, 140.0);
	adw_overlay_split_view_set_max_sidebar_width(osv, 300.0);
	adw_overlay_split_view_set_sidebar_width_fraction(osv, 0.33);
	CHECK(adw_overlay_split_view_get_min_sidebar_width(osv) == 140.0);
	CHECK(adw_overlay_split_view_get_max_sidebar_width(osv) == 300.0);
	CHECK(adw_overlay_split_view_get_sidebar_width_fraction(osv) == 0.33);
	adw_overlay_split_view_set_sidebar_width_unit(osv, ADW_LENGTH_UNIT_SP);
	CHECK(adw_overlay_split_view_get_sidebar_width_unit(osv) == ADW_LENGTH_UNIT_SP);
	adw_overlay_split_view_set_sidebar_position(osv, GTK_PACK_END);
	CHECK(adw_overlay_split_view_get_sidebar_position(osv) == GTK_PACK_END);
	destroy_widget(GTK_WIDGET(osv));
}

/* ================================================================== */
/* ViewStack and switchers                                            */
/* ================================================================== */

static void test_view_stack(void)
{
	AdwViewStack *stack = ADW_VIEW_STACK(adw_view_stack_new());
	g_object_ref_sink(stack); /* keep our own ref across switcher disposal */
	CHECK(stack != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(stack)), "viewstack") == 0);
	CHECK(adw_view_stack_get_hhomogeneous(stack));
	CHECK(adw_view_stack_get_vhomogeneous(stack));
	CHECK(!adw_view_stack_get_enable_transitions(stack));
	CHECK(adw_view_stack_get_transition_duration(stack) == 200);
	CHECK(!adw_view_stack_get_transition_running(stack));
	CHECK(adw_view_stack_get_visible_child(stack) == NULL);
	CHECK(adw_view_stack_get_pages(stack) == NULL);

	GtkWidget *c1 = fixed_box(100, 40);
	GtkWidget *c2 = fixed_box(200, 60);
	GtkWidget *c3 = fixed_box(150, 50);
	AdwViewStackPage *p1 = adw_view_stack_add_titled(stack, c1, "one", "First");
	AdwViewStackPage *p2 = adw_view_stack_add_titled_with_icon(
		stack, c2, "two", "Second", "document-open-symbolic");
	AdwViewStackPage *p3 = adw_view_stack_add(stack, c3);
	CHECK(p1 && p2 && p3);
	CHECK(adw_view_stack_get_page(stack, c1) == p1);
	CHECK(adw_view_stack_get_page(stack, c2) == p2);
	CHECK(adw_view_stack_get_child_by_name(stack, "two") == c2);
	CHECK(adw_view_stack_get_visible_child(stack) == c1);
	CHECK(g_strcmp0(adw_view_stack_get_visible_child_name(stack), "one") == 0);
	CHECK(adw_view_stack_page_get_child(p1) == c1);
	CHECK(g_strcmp0(adw_view_stack_page_get_name(p1), "one") == 0);
	CHECK(g_strcmp0(adw_view_stack_page_get_name(p3),
			adw_view_stack_page_get_name(p3)) == 0);
	CHECK(adw_view_stack_page_get_name(p3) != NULL);
	CHECK(g_strcmp0(adw_view_stack_page_get_title(p2), "Second") == 0);
	CHECK(g_strcmp0(adw_view_stack_page_get_icon_name(p2),
			"document-open-symbolic") == 0);
	CHECK(adw_view_stack_page_get_visible(p1));
	CHECK(!adw_view_stack_page_get_needs_attention(p1));
	CHECK(!adw_view_stack_page_get_use_underline(p1));
	CHECK(adw_view_stack_page_get_badge_number(p1) == 0);
	adw_view_stack_page_set_needs_attention(p2, TRUE);
	CHECK(adw_view_stack_page_get_needs_attention(p2));
	adw_view_stack_page_set_badge_number(p2, 7);
	CHECK(adw_view_stack_page_get_badge_number(p2) == 7);
	adw_view_stack_page_set_use_underline(p2, TRUE);
	CHECK(adw_view_stack_page_get_use_underline(p2));
	adw_view_stack_page_set_title(p2, "Second Edited");
	CHECK(g_strcmp0(adw_view_stack_page_get_title(p2), "Second Edited") == 0);
	adw_view_stack_page_set_name(p2, "two-renamed");
	CHECK(g_strcmp0(adw_view_stack_page_get_name(p2), "two-renamed") == 0);
	CHECK(adw_view_stack_get_child_by_name(stack, "two-renamed") == c2);
	adw_view_stack_page_set_icon_name(p2, "go-home-symbolic");
	CHECK(g_strcmp0(adw_view_stack_page_get_icon_name(p2), "go-home-symbolic") == 0);
	adw_view_stack_page_set_starts_section(p2, TRUE);
	CHECK(adw_view_stack_page_get_starts_section(p2));
	adw_view_stack_page_set_section_title(p2, "Section");
	CHECK(g_strcmp0(adw_view_stack_page_get_section_title(p2), "Section") == 0);

	/* Homogeneous measurement and allocation. */
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(stack), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(stack), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath,
			   NULL, NULL);
	CHECK(minw == 200 && natw == 200 && minh == 60 && nath == 60);
	gtk_widget_allocate(GTK_WIDGET(stack), 300, 100, -1, NULL);
	check_bounds(c1, GTK_WIDGET(stack), 0, 0, 300, 100, "viewstack visible");
	check_bounds(c2, GTK_WIDGET(stack), 0, 0, 0, 0, "viewstack hidden");
	adw_view_stack_set_visible_child(stack, c2);
	CHECK(adw_view_stack_get_visible_child(stack) == c2);
	CHECK(g_strcmp0(adw_view_stack_get_visible_child_name(stack), "two-renamed") == 0);
	adw_view_stack_set_visible_child_name(stack, "one");
	CHECK(adw_view_stack_get_visible_child(stack) == c1);
	adw_view_stack_set_hhomogeneous(stack, FALSE);
	CHECK(!adw_view_stack_get_hhomogeneous(stack));
	gtk_widget_measure(GTK_WIDGET(stack), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	CHECK(minw == 100 && natw == 100);
	adw_view_stack_set_vhomogeneous(stack, FALSE);
	CHECK(!adw_view_stack_get_vhomogeneous(stack));
	adw_view_stack_set_enable_transitions(stack, TRUE);
	CHECK(adw_view_stack_get_enable_transitions(stack));
	adw_view_stack_set_transition_duration(stack, 350);
	CHECK(adw_view_stack_get_transition_duration(stack) == 350);

	/* Page visible flag: hiding current page picks fallback. */
	gtk_widget_allocate(GTK_WIDGET(stack), 300, 100, -1, NULL);
	adw_view_stack_page_set_visible(p1, FALSE);
	CHECK(adw_view_stack_get_visible_child(stack) == c2);
	adw_view_stack_set_visible_child(stack, c1);
	CHECK(adw_view_stack_get_visible_child(stack) == c2); /* ignored */
	adw_view_stack_page_set_visible(p1, TRUE);
	adw_view_stack_set_visible_child(stack, c1);
	CHECK(adw_view_stack_get_visible_child(stack) == c1);

	/* ViewSwitcher synchronization. */
	AdwViewSwitcher *sw = ADW_VIEW_SWITCHER(adw_view_switcher_new());
	CHECK(sw != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(sw)), "viewswitcher") == 0);
	CHECK(adw_view_switcher_get_policy(sw) == ADW_VIEW_SWITCHER_POLICY_NARROW);
	CHECK(adw_view_switcher_get_stack(sw) == NULL);
	adw_view_switcher_set_stack(sw, stack);
	CHECK(adw_view_switcher_get_stack(sw) == stack);
	GtkWidget *group = gtk_widget_get_first_child(GTK_WIDGET(sw));
	CHECK(group && ADW_IS_TOGGLE_GROUP(group));
	AdwToggleGroup *tg = ADW_TOGGLE_GROUP(group);
	CHECK(adw_toggle_group_get_n_toggles(tg) == 3);
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(tg), "one") == 0);
	AdwToggle *tog1 = adw_toggle_group_get_toggle(tg, 0);
	AdwToggle *tog2 = adw_toggle_group_get_toggle(tg, 1);
	CHECK(g_strcmp0(adw_toggle_get_name(tog1), "one") == 0);
	CHECK(g_strcmp0(adw_toggle_get_label(tog1), "First") == 0);
	/* NARROW with icon: icon only + tooltip. */
	CHECK(g_strcmp0(adw_toggle_get_icon_name(tog2), "go-home-symbolic") == 0);
	CHECK(adw_toggle_get_label(tog2) == NULL);
	CHECK(g_strcmp0(adw_toggle_get_tooltip(tog2), "Second Edited") == 0);
	/* WIDE shows labels and icons. */
	adw_view_switcher_set_policy(sw, ADW_VIEW_SWITCHER_POLICY_WIDE);
	CHECK(adw_view_switcher_get_policy(sw) == ADW_VIEW_SWITCHER_POLICY_WIDE);
	tog2 = adw_toggle_group_get_toggle(tg, 1);
	CHECK(g_strcmp0(adw_toggle_get_icon_name(tog2), "go-home-symbolic") == 0);
	CHECK(g_strcmp0(adw_toggle_get_label(tog2), "Second Edited") == 0);

	/* Activate toggle -> stack page changes. */
	adw_toggle_group_set_active_name(tg, "two-renamed");
	CHECK(adw_view_stack_get_visible_child(stack) == c2);
	adw_view_stack_set_visible_child_name(stack, "one");
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(tg), "one") == 0);

	/* Page metadata changes rebuild switcher. */
	adw_view_stack_page_set_title(p2, "Renamed Twice");
	tog2 = adw_toggle_group_get_toggle(tg, 1);
	CHECK(g_strcmp0(adw_toggle_get_label(tog2), "Renamed Twice") == 0);
	adw_view_stack_page_set_icon_name(p2, "document-open-symbolic");
	adw_view_stack_page_set_visible(p3, FALSE);
	CHECK(adw_toggle_group_get_n_toggles(tg) == 2);
	adw_view_stack_page_set_visible(p3, TRUE);
	CHECK(adw_toggle_group_get_n_toggles(tg) == 3);
	adw_view_stack_remove(stack, c3);
	CHECK(adw_toggle_group_get_n_toggles(tg) == 2);
	CHECK(adw_view_stack_get_page(stack, c3) == NULL);
	CHECK(adw_view_stack_get_visible_child(stack) == c1);
	destroy_widget(GTK_WIDGET(sw));

	/* ViewSwitcherBar. */
	AdwViewSwitcherBar *bar = ADW_VIEW_SWITCHER_BAR(adw_view_switcher_bar_new());
	CHECK(bar != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(bar)), "viewswitcherbar") == 0);
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(bar), "viewswitcher-bar"));
	CHECK(!adw_view_switcher_bar_get_reveal(bar));
	CHECK(adw_view_switcher_bar_get_stack(bar) == NULL);
	gtk_widget_measure(GTK_WIDGET(bar), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minh == 0 && nath == 0);
	adw_view_switcher_bar_set_stack(bar, stack);
	CHECK(adw_view_switcher_bar_get_stack(bar) == stack);
	adw_view_switcher_bar_set_reveal(bar, TRUE);
	CHECK(adw_view_switcher_bar_get_reveal(bar));
	gtk_widget_measure(GTK_WIDGET(bar), GTK_ORIENTATION_VERTICAL, 300, &minh, &nath,
			   NULL, NULL);
	CHECK(minh > 0 && nath > 0);
	GtkWidget *bar_sw = gtk_widget_get_first_child(GTK_WIDGET(bar));
	CHECK(bar_sw && ADW_IS_VIEW_SWITCHER(bar_sw));
	CHECK(gtk_widget_get_child_visible(bar_sw));
	adw_view_switcher_bar_set_reveal(bar, FALSE);
	CHECK(!gtk_widget_get_child_visible(bar_sw));
	destroy_widget(GTK_WIDGET(bar));

	/* InlineViewSwitcher. */
	AdwInlineViewSwitcher *isw =
		ADW_INLINE_VIEW_SWITCHER(adw_inline_view_switcher_new());
	CHECK(isw != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(isw)),
			"inline-view-switcher") == 0);
	CHECK(adw_inline_view_switcher_get_display_mode(isw) ==
	      ADW_INLINE_VIEW_SWITCHER_LABELS);
	CHECK(!adw_inline_view_switcher_get_homogeneous(isw));
	CHECK(!adw_inline_view_switcher_get_can_shrink(isw));
	adw_inline_view_switcher_set_stack(isw, stack);
	CHECK(adw_inline_view_switcher_get_stack(isw) == stack);
	GtkWidget *igroup = gtk_widget_get_first_child(GTK_WIDGET(isw));
	CHECK(igroup && ADW_IS_TOGGLE_GROUP(igroup));
	CHECK(gtk_widget_has_css_class(igroup, "labels"));
	AdwToggleGroup *itg = ADW_TOGGLE_GROUP(igroup);
	CHECK(adw_toggle_group_get_n_toggles(itg) == 2);
	AdwToggle *it1 = adw_toggle_group_get_toggle(itg, 0);
	CHECK(g_strcmp0(adw_toggle_get_label(it1), "First") == 0);
	CHECK(adw_toggle_get_icon_name(it1) == NULL);
	adw_inline_view_switcher_set_display_mode(isw, ADW_INLINE_VIEW_SWITCHER_ICONS);
	CHECK(adw_inline_view_switcher_get_display_mode(isw) ==
	      ADW_INLINE_VIEW_SWITCHER_ICONS);
	CHECK(gtk_widget_has_css_class(igroup, "icons"));
	it1 = adw_toggle_group_get_toggle(itg, 0);
	AdwToggle *it2 = adw_toggle_group_get_toggle(itg, 1);
	CHECK(g_strcmp0(adw_toggle_get_icon_name(it2), "document-open-symbolic") == 0);
	CHECK(adw_toggle_get_label(it2) == NULL);
	CHECK(g_strcmp0(adw_toggle_get_label(it1), "First") == 0); /* no icon fallback */
	adw_inline_view_switcher_set_display_mode(isw, ADW_INLINE_VIEW_SWITCHER_BOTH);
	CHECK(gtk_widget_has_css_class(igroup, "both"));
	it2 = adw_toggle_group_get_toggle(itg, 1);
	CHECK(g_strcmp0(adw_toggle_get_icon_name(it2), "document-open-symbolic") == 0);
	CHECK(g_strcmp0(adw_toggle_get_label(it2), "Renamed Twice") == 0);
	adw_inline_view_switcher_set_homogeneous(isw, TRUE);
	CHECK(adw_inline_view_switcher_get_homogeneous(isw));
	CHECK(adw_toggle_group_get_homogeneous(itg));
	adw_inline_view_switcher_set_can_shrink(isw, TRUE);
	CHECK(adw_inline_view_switcher_get_can_shrink(isw));
	CHECK(adw_toggle_group_get_can_shrink(itg));
	adw_toggle_group_set_active_name(itg, "two-renamed");
	CHECK(adw_view_stack_get_visible_child(stack) == c2);
	destroy_widget(GTK_WIDGET(isw));
	destroy_widget(GTK_WIDGET(stack));
	(void)c3; /* c3 was removed from the stack and destroyed with its page. */
}

/* ================================================================== */
/* Breakpoints / MultiLayoutView                                      */
/* ================================================================== */

static int bp_applied, bp_unapplied;
static void on_bp_apply(AdwBreakpoint *bp, gpointer data)
{
	(void)bp;
	(void)data;
	bp_applied++;
}
static void on_bp_unapply(AdwBreakpoint *bp, gpointer data)
{
	(void)bp;
	(void)data;
	bp_unapplied++;
}

static void test_breakpoint(void)
{
	AdwBreakpointCondition *c = adw_breakpoint_condition_parse("max-width: 300px");
	CHECK(c != NULL);
	char *s = adw_breakpoint_condition_to_string(c);
	CHECK(s != NULL && strstr(s, "max-width") != NULL);
	char *s2 = s;
	AdwBreakpointCondition *round = adw_breakpoint_condition_parse(s);
	CHECK(round != NULL);
	char *s3 = adw_breakpoint_condition_to_string(round);
	CHECK(s2 && s3 && g_strcmp0(s2, s3) == 0);
	g_free(s3);
	adw_breakpoint_condition_free(round);
	g_free(s);
	AdwBreakpointCondition *copy = adw_breakpoint_condition_copy(c);
	CHECK(copy != NULL);
	char *cs = adw_breakpoint_condition_to_string(copy);
	CHECK(cs != NULL && strstr(cs, "max-width") != NULL);
	g_free(cs);
	adw_breakpoint_condition_free(copy);
	adw_breakpoint_condition_free(c);
	CHECK(adw_breakpoint_condition_parse("garbage") == NULL);
	AdwBreakpointCondition *tmp_cond =
		adw_breakpoint_condition_parse("min-width: 100sp and max-width: 200sp");
	CHECK(tmp_cond != NULL);
	adw_breakpoint_condition_free(tmp_cond);
	tmp_cond = adw_breakpoint_condition_parse(
		"min-height: 100px or max-height: 400px");
	CHECK(tmp_cond != NULL);
	adw_breakpoint_condition_free(tmp_cond);
	tmp_cond = adw_breakpoint_condition_parse("min-aspect-ratio: 4/3");
	CHECK(tmp_cond != NULL);
	adw_breakpoint_condition_free(tmp_cond);
	tmp_cond = adw_breakpoint_condition_parse("max-aspect-ratio: 16/9");
	CHECK(tmp_cond != NULL);
	adw_breakpoint_condition_free(tmp_cond);

	AdwBreakpointCondition *cond = adw_breakpoint_condition_parse("max-width: 300px");
	AdwBreakpoint *bp = adw_breakpoint_new(cond); /* takes ownership */
	CHECK(bp != NULL);
	AdwBreakpointCondition *got_cond = adw_breakpoint_get_condition(bp);
	CHECK(got_cond != NULL);
	AdwBreakpointCondition *set_cond =
		adw_breakpoint_condition_parse("max-width: 400px");
	adw_breakpoint_set_condition(bp, set_cond);
	adw_breakpoint_condition_free(set_cond); /* set_condition copies */
	CHECK(adw_breakpoint_get_condition(bp) != NULL);

	GtkWidget *bin = adw_breakpoint_bin_new();
	CHECK(bin != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(bin), "breakpointbin") == 0);
	GtkWidget *target = fixed_box(100, 100);
	adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin), target);
	CHECK(adw_breakpoint_bin_get_child(ADW_BREAKPOINT_BIN(bin)) == target);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) == NULL);

	/* varargs setters with underscore-normalized property names. */
	adw_breakpoint_add_setters(bp, G_OBJECT(target), "margin_start", 123,
				   G_OBJECT(target), "margin_end", 77, NULL);
	g_signal_connect(bp, "apply", G_CALLBACK(on_bp_apply), NULL);
	g_signal_connect(bp, "unapply", G_CALLBACK(on_bp_unapply), NULL);
	adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin), bp); /* owns bp */
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(bin, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	gtk_widget_measure(bin, GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL, NULL);
	gtk_widget_allocate(bin, 350, 100, -1, NULL);
	int wr = 0;
	CHECK(gtk_widget_get_margin_start(target) == 123);
	CHECK(gtk_widget_get_margin_end(target) == 77);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) == bp);
	CHECK(bp_applied == 1 && bp_unapplied == 0);
	gtk_widget_allocate(bin, 500, 100, -1, NULL);
	CHECK(gtk_widget_get_margin_start(target) == 0);
	CHECK(gtk_widget_get_margin_end(target) == 0);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) == NULL);
	CHECK(bp_unapplied == 1);
	gtk_widget_allocate(bin, 300, 100, -1, NULL);
	CHECK(bp_applied == 2);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) == bp);
	destroy_widget(bin);
	/* destroy should unapply */

	/* Removal restores and drops the current breakpoint. */
	GtkWidget *bin2 = adw_breakpoint_bin_new();
	GtkWidget *t2 = fixed_box(50, 50);
	adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin2), t2);
	AdwBreakpointCondition *c2 = adw_breakpoint_condition_parse(
		"min-width: 100px and max-width: 300px");
	AdwBreakpoint *bp2 = adw_breakpoint_new(c2); /* takes ownership */
	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_INT);
	g_value_set_int(&v, 55);
	adw_breakpoint_add_setter(bp2, G_OBJECT(t2), "width-request", &v);
	g_value_unset(&v);
	adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin2), bp2);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == NULL);
	gtk_widget_allocate(bin2, 50, 50, -1, NULL);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == NULL);
	gtk_widget_allocate(bin2, 200, 50, -1, NULL);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == bp2);
	g_object_get(t2, "width-request", &wr, NULL);
	CHECK(wr == 55);
	gtk_widget_allocate(bin2, 400, 50, -1, NULL);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == NULL);
	g_object_get(t2, "width-request", &wr, NULL);
	CHECK(wr == 50);

	/* Condition change re-evaluates. */
	AdwBreakpointCondition *c3 = adw_breakpoint_condition_parse("min-width: 500px");
	adw_breakpoint_set_condition(bp2, c3);
	adw_breakpoint_condition_free(c3);
	gtk_widget_allocate(bin2, 400, 50, -1, NULL);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == NULL);
	gtk_widget_allocate(bin2, 600, 50, -1, NULL);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == bp2);
	/* Remove while applied restores values. */
	g_object_ref(bp2);
	adw_breakpoint_bin_remove_breakpoint(ADW_BREAKPOINT_BIN(bin2), bp2);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin2)) == NULL);
	g_object_get(t2, "width-request", &wr, NULL);
	CHECK(wr == 50);
	g_object_unref(bp2);
	destroy_widget(bin2);

	/* Aspect ratio condition. */
	GtkWidget *bin3 = adw_breakpoint_bin_new();
	GtkWidget *t3 = fixed_box(50, 50);
	adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin3), t3);
	AdwBreakpointCondition *cr = adw_breakpoint_condition_parse(
		"max-aspect-ratio: 2/1");
	AdwBreakpoint *bpr = adw_breakpoint_new(cr); /* takes ownership */
	adw_breakpoint_add_setters(bpr, G_OBJECT(t3), "width_request", 64, NULL);
	adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin3), bpr);
	gtk_widget_allocate(bin3, 300, 100, -1, NULL); /* 3.0 > 2.0 */
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin3)) == NULL);
	gtk_widget_allocate(bin3, 150, 100, -1, NULL); /* 1.5 <= 2.0 */
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin3)) == bpr);
	g_object_get(t3, "width-request", &wr, NULL);
	CHECK(wr == 64);
	destroy_widget(bin3);

	/* Window breakpoint integration. */
	GtkWidget *window = adw_window_new();
	GtkWidget *wcontent = fixed_box(100, 80);
	adw_window_set_content(ADW_WINDOW(window), wcontent);
	CHECK(adw_window_get_current_breakpoint(ADW_WINDOW(window)) == NULL);
	AdwBreakpointCondition *cw = adw_breakpoint_condition_parse("max-width: 300px");
	AdwBreakpoint *bw = adw_breakpoint_new(cw); /* takes ownership */
	adw_breakpoint_add_setters(bw, G_OBJECT(wcontent), "width_request", 150, NULL);
	adw_window_add_breakpoint(ADW_WINDOW(window), bw);
	present_window(window, 250, 120);
	CHECK(adw_window_get_current_breakpoint(ADW_WINDOW(window)) == bw);
	g_object_get(wcontent, "width-request", &wr, NULL);
	CHECK(wr == 150);
	gtk_window_set_default_size(GTK_WINDOW(window), 500, 120);
	/* Trigger a new layout frame after resizing the surface. */
	GdkSurface *ws = gtk_native_get_surface(GTK_NATIVE(window));
	GdkToplevelLayout *tl = gdk_toplevel_layout_new();
	gdk_toplevel_layout_set_fixed_size(tl, 500, 120);
	gdk_toplevel_present(GDK_TOPLEVEL(ws), tl);
	gdk_toplevel_layout_unref(tl);
	gtk_widget_queue_resize(window);
	sync_display();
	CHECK(adw_window_get_current_breakpoint(ADW_WINDOW(window)) == NULL);
	g_object_get(wcontent, "width-request", &wr, NULL);
	CHECK(wr == 100);
	destroy_window(window);
}

static void test_multi_layout(void)
{
	AdwLayout *l1 = adw_layout_new(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
	adw_layout_set_name(l1, "first");
	CHECK(g_strcmp0(adw_layout_get_name(l1), "first") == 0);
	GtkWidget *l1_content = adw_layout_get_content(l1);
	GtkWidget *slot1 = adw_layout_slot_new("main");
	gtk_box_append(GTK_BOX(l1_content), slot1);
	CHECK(g_strcmp0(adw_layout_slot_get_slot_id(ADW_LAYOUT_SLOT(slot1)), "main") == 0);
	CHECK(g_strcmp0(gtk_widget_get_css_name(slot1), "layoutslot") == 0);

	AdwLayout *l2 = adw_layout_new(adw_layout_slot_new("main"));
	adw_layout_set_name(l2, "second");
	AdwMultiLayoutView *view =
		ADW_MULTI_LAYOUT_VIEW(adw_multi_layout_view_new());
	CHECK(view != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(view)), "multilayoutview") ==
	      0);
	adw_multi_layout_view_add_layout(view, l1);
	CHECK(adw_multi_layout_view_get_layout(view) == l1);
	CHECK(g_strcmp0(adw_multi_layout_view_get_layout_name(view), "first") == 0);
	CHECK(adw_multi_layout_view_get_layout_by_name(view, "second") == NULL);
	adw_multi_layout_view_add_layout(view, l2);
	CHECK(adw_multi_layout_view_get_layout_by_name(view, "second") == l2);
	GtkWidget *child = fixed_box(80, 60);
	adw_multi_layout_view_set_child(view, "main", child);
	CHECK(adw_multi_layout_view_get_child(view, "main") == child);
	CHECK(gtk_widget_get_parent(child) == slot1);
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(GTK_WIDGET(view), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(view), GTK_ORIENTATION_VERTICAL, -1, &minh, &nath,
			   NULL, NULL);
	CHECK(minw == 80 && minh == 60);
	gtk_widget_allocate(GTK_WIDGET(view), 200, 100, -1, NULL);
	check_bounds(child, GTK_WIDGET(view), 0, 0, 200, 60, "multilayout slot natural height");
	/* Switch layout: child moves into new slot (root slot). */
	adw_multi_layout_view_set_layout_name(view, "second");
	CHECK(adw_multi_layout_view_get_layout(view) == l2);
	CHECK(g_strcmp0(adw_multi_layout_view_get_layout_name(view), "second") == 0);
	GtkWidget *slot2 = adw_layout_get_content(l2);
	CHECK(gtk_widget_get_parent(child) == slot2);
	gtk_widget_allocate(GTK_WIDGET(view), 200, 100, -1, NULL);
	check_bounds(child, GTK_WIDGET(view), 0, 0, 200, 100, "multilayout root slot fill");
	/* Change child while active updates slot. */
	GtkWidget *child2 = fixed_box(40, 40);
	adw_multi_layout_view_set_child(view, "main", child2);
	CHECK(adw_multi_layout_view_get_child(view, "main") == child2);
	CHECK(gtk_widget_get_parent(child2) == slot2);
	adw_multi_layout_view_set_layout(view, NULL);
	CHECK(adw_multi_layout_view_get_layout(view) == NULL);
	destroy_widget(GTK_WIDGET(view));
}

/* ================================================================== */
/* StyleManager and theme switching                                   */
/* ================================================================== */

static void test_style_manager_and_theme(void)
{
	AdwStyleManager *sm = adw_style_manager_get_default();
	CHECK(sm != NULL);
	CHECK(ADW_IS_STYLE_MANAGER(sm));
	CHECK(adw_style_manager_get_default() == sm);
	CHECK(adw_style_manager_get_for_display(gdk_display_get_default()) == sm);
	CHECK(adw_style_manager_get_display(sm) != NULL);
	CHECK(adw_style_manager_get_color_scheme(sm) == ADW_COLOR_SCHEME_DEFAULT);
	CHECK(adw_style_manager_get_dark(sm));
	CHECK(!adw_style_manager_get_high_contrast(sm));
	CHECK(!adw_style_manager_get_system_supports_color_schemes(sm));
	CHECK(!adw_style_manager_get_system_supports_accent_colors(sm));
	CHECK(adw_style_manager_get_accent_color(sm) == ADW_ACCENT_COLOR_BLUE);
	CHECK(g_strcmp0(adw_style_manager_get_document_font_name(sm), "Sans 10") == 0);
	CHECK(g_strcmp0(adw_style_manager_get_monospace_font_name(sm), "Monospace 10") ==
	      0);
	GdkRGBA *rgba = adw_style_manager_get_accent_color_rgba(sm);
	CHECK(rgba != NULL);
	if (rgba) {
		CHECK(rgba->alpha > 0.99f && rgba->blue > rgba->red);
		gdk_rgba_free(rgba);
	}

	/* Accent color conversions. */
	GdkRGBA c;
	adw_accent_color_to_rgba(ADW_ACCENT_COLOR_RED, &c);
	CHECK(c.alpha > 0.99f && c.red > c.green && c.red > c.blue);
	GdkRGBA sd, sld;
	adw_accent_color_to_standalone_rgba(ADW_ACCENT_COLOR_BLUE, TRUE, &sd);
	adw_accent_color_to_standalone_rgba(ADW_ACCENT_COLOR_BLUE, FALSE, &sld);
	CHECK(sd.alpha > 0.99f && sld.alpha > 0.99f);
	CHECK(sd.red > sld.red);
	adw_rgba_to_standalone(&c, TRUE, &sd);
	CHECK(sd.alpha > 0.99f);

	/* Build a test window with classed widgets for theme pixel/color checks. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 400, 300);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *card = colored_box(300, 80, "card");
	GtkWidget *plain = gtk_label_new("Accent text");
	gtk_widget_add_css_class(plain, "accent");
	gtk_label_set_xalign(GTK_LABEL(plain), 0.0f);
	GtkWidget *button = gtk_button_new_with_label("Suggested");
	gtk_widget_add_css_class(button, "suggested-action");
	GtkWidget *dim = gtk_label_new("Dim");
	gtk_widget_add_css_class(dim, "dim-label");
	gtk_box_append(GTK_BOX(box), card);
	gtk_box_append(GTK_BOX(box), plain);
	gtk_box_append(GTK_BOX(box), button);
	gtk_box_append(GTK_BOX(box), dim);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = present_window(window, 400, 300);
	/* Default dark tokens. */
	check_pixel(surface, 380, 280, 0xff222226u, "dark window bg");
	check_pixel(surface, 10, 10, 0xff333337u, "dark card bg");
	GdkRGBA fg;
	gtk_widget_get_color(plain, &fg);
	/* Dark standalone accent for blue (#81d1ff). */
	CHECK(fabsf(fg.blue - 0xff / 255.0f) < 0.05f &&
	      fabsf(fg.red - 0x81 / 255.0f) < 0.05f &&
	      fabsf(fg.green - 0xd1 / 255.0f) < 0.05f);

	/* Accent change updates CSS tokens and repaints. */
	adw_style_manager_set_accent_color(sm, ADW_ACCENT_COLOR_RED);
	CHECK(adw_style_manager_get_accent_color(sm) == ADW_ACCENT_COLOR_RED);
	sync_display();
	gtk_widget_get_color(plain, &fg);
	/* Dark standalone accent for red (#ff888d). */
	CHECK(fabsf(fg.red - 0xff / 255.0f) < 0.05f &&
	      fabsf(fg.green - 0x88 / 255.0f) < 0.05f &&
	      fabsf(fg.blue - 0x8d / 255.0f) < 0.05f);
	graphene_rect_t bb;
	CHECK(gtk_widget_compute_bounds(button, window, &bb));
	check_pixel(surface, (int)bb.origin.x + 20, (int)bb.origin.y + 10, 0xffe62d42u,
		    "accent suggested button");
	check_pixel(surface, (int)bb.origin.x + (int)bb.size.width - 14,
		    (int)bb.origin.y + (int)bb.size.height / 2, 0xffe62d42u,
		    "accent button right side");
	adw_style_manager_set_accent_color(sm, ADW_ACCENT_COLOR_BLUE);
	sync_display();
	gtk_widget_get_color(plain, &fg);
	CHECK(fabsf(fg.blue - 0xff / 255.0f) < 0.05f &&
	      fabsf(fg.red - 0x81 / 255.0f) < 0.05f);

	/* Light/dark switching. */
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_FORCE_LIGHT);
	CHECK(!adw_style_manager_get_dark(sm));
	CHECK(adw_style_manager_get_color_scheme(sm) == ADW_COLOR_SCHEME_FORCE_LIGHT);
	sync_display();
	check_pixel(surface, 380, 280, 0xfffafafbu, "light window bg");
	check_pixel(surface, 10, 10, 0xffffffffu, "light card bg");
	gtk_widget_get_color(plain, &fg);
	/* Light standalone accent for blue (#0461be). */
	CHECK(fabsf(fg.blue - 0xbe / 255.0f) < 0.05f &&
	      fabsf(fg.red - 0x04 / 255.0f) < 0.05f &&
	      fabsf(fg.green - 0x61 / 255.0f) < 0.05f);
	GdkRGBA wfg;
	gtk_widget_get_color(dim, &wfg);
	CHECK(wfg.red < 0.5f); /* light text is dark */
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_PREFER_DARK);
	CHECK(adw_style_manager_get_dark(sm));
	CHECK(adw_style_manager_get_color_scheme(sm) == ADW_COLOR_SCHEME_PREFER_DARK);
	sync_display();
	check_pixel(surface, 380, 280, 0xff222226u, "prefer-dark window bg");
	gtk_widget_get_color(plain, &fg);
	CHECK(fabsf(fg.blue - 0xff / 255.0f) < 0.05f &&
	      fabsf(fg.red - 0x81 / 255.0f) < 0.05f);
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_PREFER_LIGHT);
	CHECK(!adw_style_manager_get_dark(sm));
	sync_display();
	check_pixel(surface, 380, 280, 0xfffafafbu, "prefer-light window bg");
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_FORCE_DARK);
	CHECK(adw_style_manager_get_dark(sm));
	sync_display();
	check_pixel(surface, 380, 280, 0xff222226u, "force-dark window bg");
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_DEFAULT);
	CHECK(adw_style_manager_get_color_scheme(sm) == ADW_COLOR_SCHEME_DEFAULT);
	CHECK(adw_style_manager_get_dark(sm));
	sync_display();

	/* High contrast toggles tokens/rules. */
	adw_style_manager_set_high_contrast(sm, TRUE);
	CHECK(adw_style_manager_get_high_contrast(sm));
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_FORCE_LIGHT);
	sync_display();
	/* In high contrast light mode, window foreground tokens are white on
	 * white? The high-contrast overlay sets window_fg_color white (for
	 * standalone dark contrast); just verify the switch doesn't crash and
	 * card border is drawn (2px #ffffff from HC token overrides? borders is
	 * white). Verify layout/painting still works and background remains. */
	check_pixel(surface, 380, 280, 0xfffafafbu, "hc light window bg");
	adw_style_manager_set_high_contrast(sm, FALSE);
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_DEFAULT);
	CHECK(adw_style_manager_get_dark(sm));
	sync_display();
	check_pixel(surface, 380, 280, 0xff222226u, "restored dark window bg");

	/* Default dark colors of .dim-label / suggested-action token checks. */
	destroy_window(window);
}

/* ================================================================== */
/* Application / Window containers                                    */
/* ================================================================== */

static void check_bounds_rect(GtkWidget *widget, GtkWidget *target, const char *label,
			      float *ox, float *oy, float *ow, float *oh)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		fprintf(stderr, "FAIL %s: compute_bounds failed\n", label);
		failures++;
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

static void test_compact_console_toolbar_geometry(void)
{
	/* Mirrors GNOME Console's structure: outer toolbar view with a headerbar
	 * and a hidden tab bar, inner toolbar view with a collapsed search bar,
	 * and a terminal-like expanding content widget.  Compact mode must not
	 * reserve blank bands for empty/hidden toolbar bars. */
	GtkWindow *win = g_object_new(GTK_TYPE_WINDOW, NULL);
	AdwToolbarView *outer = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	AdwToolbarView *inner = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
	GtkWidget *wt = adw_window_title_new(
		"System Bus", "unix:path=/run/dbus/system_bus_socket_with_a_long_path");
	adw_header_bar_set_title_widget(hb, wt);
	AdwTabBar *bar = ADW_TAB_BAR(adw_tab_bar_new());
	gtk_widget_set_visible(GTK_WIDGET(bar), FALSE);
	adw_toolbar_view_add_top_bar(outer, GTK_WIDGET(hb));
	adw_toolbar_view_add_top_bar(outer, GTK_WIDGET(bar));
	GtkWidget *search = gtk_search_bar_new();
	gtk_search_bar_set_child(GTK_SEARCH_BAR(search), gtk_entry_new());
	adw_toolbar_view_add_top_bar(inner, search);
	GtkWidget *terminal = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(terminal, TRUE);
	gtk_widget_set_vexpand(terminal, TRUE);
	gtk_widget_set_size_request(terminal, -1, 10);
	adw_toolbar_view_set_content(inner, terminal);
	adw_toolbar_view_set_content(outer, GTK_WIDGET(inner));
	gtk_window_set_child(win, GTK_WIDGET(outer));
	gtk_window_set_default_size(win, 240, 320);
	gtk_window_present(win);
	sync_display();
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));

	const DtkCssStyle *st = dtk_widget_get_css_style(GTK_WIDGET(hb));
	CHECK(st->min_height == 32 && st->padding_top == 2 && st->padding_bottom == 2);
	CHECK(st->padding_left == 4 && st->padding_right == 4);
	float hy = 0, hh = 0, iy = 0, ih = 0, ty = 0, th = 0, tw = 0, tyx = 0;
	check_bounds_rect(GTK_WIDGET(hb), GTK_WIDGET(win), "compact headerbar",
			  NULL, &hy, NULL, &hh);
	check_bounds_rect(GTK_WIDGET(inner), GTK_WIDGET(win), "inner toolbarview",
			  NULL, &iy, NULL, &ih);
	check_bounds_rect(terminal, GTK_WIDGET(win), "terminal", &tyx, &ty, &tw, &th);
	CHECK(fabsf(hy) < 0.6f);
	CHECK(hh >= 31.5f && hh <= 40.0f);
	CHECK(fabsf(iy - hh) < 0.6f);
	CHECK(fabsf(ih - (320.0f - hh)) < 0.6f);
	CHECK(fabsf(ty - iy) < 0.6f);
	CHECK(fabsf(th - ih) < 0.6f);
	CHECK(fabsf(tw - 240.0f) < 0.6f);
	CHECK(fabsf(tyx) < 0.6f);
	/* Window title widget stays within the header and is ellipsized rather
	 * than overlapping the end buttons. */
	float wx = 0, ww = 0;
	check_bounds_rect(wt, GTK_WIDGET(win), "windowtitle", &wx, NULL, &ww,
			  NULL);
	CHECK(wx >= 0.0f && wx + ww <= 240.6f);

	/* Toolbar view bar containers themselves have no forced compact height. */
	GtkWidget *bottom = find_class(GTK_WIDGET(outer), "bottom-bar");
	CHECK(bottom != NULL);
	st = dtk_widget_get_css_style(bottom);
	CHECK(st->min_height == 0 && st->padding_top == 0 && st->padding_bottom == 0);
	GtkWidget *top = find_class(GTK_WIDGET(inner), "top-bar");
	CHECK(top != NULL);
	st = dtk_widget_get_css_style(top);
	CHECK(st->min_height == 0 && st->padding_top == 0 && st->padding_bottom == 0);
	/* Hidden search bar collapsed to zero, so it did not consume height. */
	float sy = 0, sh = 0;
	check_bounds_rect(search, GTK_WIDGET(win), "searchbar", NULL, &sy, NULL, &sh);
	CHECK(sh <= 0.6f);
	destroy_window(GTK_WIDGET(win));

	/* Normal 1280x900 surface keeps default density and also has no gap. */
	win = g_object_new(GTK_TYPE_WINDOW, NULL);
	outer = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	inner = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	hb = ADW_HEADER_BAR(adw_header_bar_new());
	adw_toolbar_view_add_top_bar(outer, GTK_WIDGET(hb));
	search = gtk_search_bar_new();
	gtk_search_bar_set_child(GTK_SEARCH_BAR(search), gtk_entry_new());
	adw_toolbar_view_add_top_bar(inner, search);
	terminal = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(terminal, TRUE);
	gtk_widget_set_vexpand(terminal, TRUE);
	gtk_widget_set_size_request(terminal, -1, 10);
	adw_toolbar_view_set_content(inner, terminal);
	adw_toolbar_view_set_content(outer, GTK_WIDGET(inner));
	gtk_window_set_child(win, GTK_WIDGET(outer));
	gtk_window_set_default_size(win, 1280, 900);
	gtk_window_present(win);
	sync_display();
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	st = dtk_widget_get_css_style(GTK_WIDGET(hb));
	CHECK(st->min_height == 40 && st->padding_top == 6 && st->padding_left == 7);
	check_bounds_rect(GTK_WIDGET(hb), GTK_WIDGET(win), "normal headerbar", NULL, &hy,
			  NULL, &hh);
	check_bounds_rect(terminal, GTK_WIDGET(win), "normal terminal", NULL, &ty, NULL,
			  &th);
	CHECK(hh >= 46.0f && hh <= 64.0f);
	CHECK(fabsf(ty - hh) < 0.6f);
	CHECK(fabsf(th - (900.0f - hh)) < 0.6f);
	destroy_window(GTK_WIDGET(win));
}

static void test_compact_text_height_for_width(void)
{
	/* Mirrors a scrolled dashboard header: wrapped labels in an expanding
	 * centred box next to a circular edit button.  Height-for-width must
	 * account for margins, sibling width and the child's main allocation so
	 * the wrapped greeting/subtitle are not clipped. */
	GtkWindow *win = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(sw, TRUE);
	GtkWidget *clamp = adw_clamp_new();
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 900);
	gtk_widget_set_margin_top(clamp, 18);
	gtk_widget_set_margin_start(clamp, 6);
	gtk_widget_set_margin_end(clamp, 6);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(inner, TRUE);
	gtk_widget_set_valign(inner, GTK_ALIGN_CENTER);
	GtkWidget *greet = gtk_label_new("Good evening, Alex — welcome back to school");
	gtk_label_set_wrap(GTK_LABEL(greet), TRUE);
	gtk_label_set_xalign(GTK_LABEL(greet), 0.0f);
	gtk_widget_add_css_class(greet, "title-1");
	GtkWidget *sub = gtk_label_new("Thursday, 31 December 2026 · Demo School");
	gtk_label_set_wrap(GTK_LABEL(sub), TRUE);
	gtk_label_set_xalign(GTK_LABEL(sub), 0.0f);
	gtk_widget_add_css_class(sub, "dim-label");
	gtk_box_append(GTK_BOX(inner), greet);
	gtk_box_append(GTK_BOX(inner), sub);
	GtkWidget *edit = gtk_button_new_from_icon_name("document-edit-symbolic");
	gtk_widget_add_css_class(edit, "circular");
	gtk_box_append(GTK_BOX(row), inner);
	gtk_box_append(GTK_BOX(row), edit);
	gtk_box_append(GTK_BOX(box), row);
	adw_clamp_set_child(ADW_CLAMP(clamp), box);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), clamp);
	gtk_window_set_child(win, sw);
	gtk_window_set_default_size(win, 240, 320);
	gtk_window_present(win);
	sync_display();
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	float gy = 0, gh = 0, sy = 0, sh = 0, iy = 0, ih = 0, ry = 0, rh = 0;
	check_bounds_rect(greet, GTK_WIDGET(win), "greet", NULL, &gy, NULL, &gh);
	check_bounds_rect(sub, GTK_WIDGET(win), "sub", NULL, &sy, NULL, &sh);
	check_bounds_rect(inner, GTK_WIDGET(win), "inner", NULL, &iy, NULL, &ih);
	check_bounds_rect(row, GTK_WIDGET(win), "row", NULL, &ry, NULL, &rh);
	CHECK(gh >= 36.0f); /* wrapped lines at compact title-1 size */
	CHECK(sh > 0.0f);
	CHECK(sy >= gy + gh - 0.6f); /* subtitle starts below the greeting */
	CHECK(ih >= gh + sh - 0.6f);
	CHECK(rh >= ih - 0.6f);
	CHECK(ry + rh <= 320.6f);
	destroy_window(GTK_WIDGET(win));
}

static void test_compact_adw_metrics(void)
{
	GtkWindow *cwin = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *cbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(cwin, cbox);

	AdwActionRow *ar = ADW_ACTION_ROW(adw_action_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(ar), "Action title");
	adw_action_row_set_subtitle(ar, "Subtitle");
	AdwEntryRow *er = ADW_ENTRY_ROW(adw_entry_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(er), "Entry title");
	AdwComboRow *cr = ADW_COMBO_ROW(adw_combo_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(cr), "Combo title");
	GtkStringList *model = gtk_string_list_new((const char *[]) { "Follow system", NULL });
	adw_combo_row_set_model(cr, G_LIST_MODEL(model));
	g_object_unref(model);
	AdwSwitchRow *sr = ADW_SWITCH_ROW(adw_switch_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(sr), "Switch title");
	AdwSpinRow *spr = ADW_SPIN_ROW(adw_spin_row_new_with_range(0, 10, 1));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(spr), "Spin title");
	AdwExpanderRow *exr = ADW_EXPANDER_ROW(adw_expander_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(exr), "Expander title");
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(ar));
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(er));
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(cr));
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(sr));
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(spr));
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(exr));
	AdwStatusPage *sp = ADW_STATUS_PAGE(adw_status_page_new());
	adw_status_page_set_title(sp, "Status title");
	adw_status_page_set_description(sp, "Status description");
	adw_status_page_set_icon_name(sp, "system-search-symbolic");
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(sp));
	GtkWidget *toast = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(toast, "toast");
	GtkWidget *alert = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(alert, "alert-dialog");
	GtkWidget *prefs = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(prefs, "preferences-dialog");
	gtk_box_append(GTK_BOX(cbox), toast);
	gtk_box_append(GTK_BOX(cbox), alert);
	gtk_box_append(GTK_BOX(cbox), prefs);
	GtkWidget *pop = gtk_popover_new();
	GtkWidget *pop_child = gtk_label_new("menu");
	gtk_popover_set_child(GTK_POPOVER(pop), pop_child);
	GtkWidget *contents = gtk_widget_get_first_child(pop);
	CHECK(contents != NULL);
	gtk_box_append(GTK_BOX(cbox), pop);
	AdwTabView *tv = ADW_TAB_VIEW(adw_tab_view_new());
	GtkWidget *page = gtk_label_new("tab page");
	adw_tab_view_append(tv, page);
	AdwTabBar *tabbar = ADW_TAB_BAR(adw_tab_bar_new());
	adw_tab_bar_set_view(tabbar, tv);
	gtk_box_append(GTK_BOX(cbox), GTK_WIDGET(tabbar));
	gtk_window_set_default_size(cwin, 240, 320);
	gtk_window_present(cwin);
	sync_display();
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(cwin), "compact"));

	const DtkCssStyle *st = dtk_widget_get_css_style(GTK_WIDGET(ar));
	CHECK(st->min_height == 34 && st->padding_top == 1 && st->padding_bottom == 1);
	CHECK(st->padding_left == 6 && st->padding_right == 6);
	GtkWidget *row_title = find_class(GTK_WIDGET(ar), "title");
	GtkWidget *row_sub = find_class(GTK_WIDGET(ar), "subtitle");
	CHECK(row_title != NULL && row_sub != NULL);
	CHECK(dtk_widget_get_css_style(row_title)->font_size == 12);
	CHECK(dtk_widget_get_css_style(row_sub)->font_size == 10);
	st = dtk_widget_get_css_style(GTK_WIDGET(er));
	CHECK(st->min_height == 34 && st->padding_left == 6);
	st = dtk_widget_get_css_style(GTK_WIDGET(cr));
	CHECK(st->min_height == 34 && st->padding_left == 2 && st->padding_right == 2);
	st = dtk_widget_get_css_style(GTK_WIDGET(sr));
	CHECK(st->min_height == 34 && st->padding_left == 6);
	st = dtk_widget_get_css_style(GTK_WIDGET(spr));
	CHECK(st->min_height == 34 && st->padding_left == 6);
	st = dtk_widget_get_css_style(GTK_WIDGET(exr));
	CHECK(st->min_height == 34 && st->padding_left == 6);
	GtkWidget *combo_dd = find_type(GTK_WIDGET(cr), GTK_TYPE_DROP_DOWN);
	CHECK(combo_dd != NULL);
	st = dtk_widget_get_css_style(combo_dd);
	CHECK(st->padding_left == 1 && st->padding_right == 1);
	CHECK(st->min_height == 20 && st->font_size == 8);
	st = dtk_widget_get_css_style(GTK_WIDGET(sp));
	CHECK(st->padding_top == 8 && st->padding_bottom == 8);
	CHECK(st->padding_left == 6 && st->padding_right == 6);
	int smin = 0, snat = 0;
	gtk_widget_measure(GTK_WIDGET(sp), GTK_ORIENTATION_VERTICAL, 228, &smin, &snat,
			   NULL, NULL);
	GtkWidget *sp_title = find_class(GTK_WIDGET(sp), "title");
	GtkWidget *sp_icon = find_type(GTK_WIDGET(sp), GTK_TYPE_IMAGE);
	CHECK(sp_title != NULL && sp_icon != NULL);
	CHECK(dtk_widget_get_css_style(sp_title)->font_size == 16);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(sp_icon)) == 36);
	st = dtk_widget_get_css_style(toast);
	CHECK(st->padding_top == 3 && st->padding_bottom == 3);
	CHECK(st->padding_left == 8 && st->padding_right == 8 && st->min_height == 26);
	st = dtk_widget_get_css_style(alert);
	CHECK(st->padding_top == 0 && st->padding_left == 0);
	st = dtk_widget_get_css_style(prefs);
	CHECK(st->padding_top == 8 && st->padding_left == 8);
	st = dtk_widget_get_css_style(contents);
	CHECK(st->padding_top == 3 && st->padding_left == 3);
	CHECK(st->radius >= 7.99f && st->radius <= 8.01f);
	st = dtk_widget_get_css_style(GTK_WIDGET(tabbar));
	CHECK(st->min_height == 26);
	int tmin = 0, tnat = 0;
	gtk_widget_measure(GTK_WIDGET(tabbar), GTK_ORIENTATION_VERTICAL, -1, &tmin, &tnat,
			   NULL, NULL);
	CHECK(tmin == 26 && tnat == 26);
	destroy_window(GTK_WIDGET(cwin));

	/* Normal 1280x900 counterparts remain at the original density. */
	GtkWindow *nwin = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *nbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(nwin, nbox);
	AdwActionRow *nar = ADW_ACTION_ROW(adw_action_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(nar), "Action title");
	adw_action_row_set_subtitle(nar, "Subtitle");
	AdwComboRow *ncr = ADW_COMBO_ROW(adw_combo_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(ncr), "Combo title");
	GtkStringList *nmodel = gtk_string_list_new((const char *[]) { "Follow system", NULL });
	adw_combo_row_set_model(ncr, G_LIST_MODEL(nmodel));
	g_object_unref(nmodel);
	AdwStatusPage *nsp = ADW_STATUS_PAGE(adw_status_page_new());
	adw_status_page_set_title(nsp, "Status title");
	adw_status_page_set_description(nsp, "Status description");
	adw_status_page_set_icon_name(nsp, "system-search-symbolic");
	gtk_box_append(GTK_BOX(nbox), GTK_WIDGET(nar));
	gtk_box_append(GTK_BOX(nbox), GTK_WIDGET(ncr));
	gtk_box_append(GTK_BOX(nbox), GTK_WIDGET(nsp));
	GtkWidget *ntoast = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(ntoast, "toast");
	gtk_box_append(GTK_BOX(nbox), ntoast);
	AdwTabView *ntv = ADW_TAB_VIEW(adw_tab_view_new());
	adw_tab_view_append(ntv, gtk_label_new("tab page"));
	AdwTabBar *ntabbar = ADW_TAB_BAR(adw_tab_bar_new());
	adw_tab_bar_set_view(ntabbar, ntv);
	gtk_box_append(GTK_BOX(nbox), GTK_WIDGET(ntabbar));
	GtkWidget *npop = gtk_popover_new();
	gtk_popover_set_child(GTK_POPOVER(npop), gtk_label_new("menu"));
	GtkWidget *ncontents = gtk_widget_get_first_child(npop);
	CHECK(ncontents != NULL);
	gtk_box_append(GTK_BOX(nbox), npop);
	gtk_window_set_default_size(nwin, 1280, 900);
	gtk_window_present(nwin);
	sync_display();
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(nwin), "compact"));
	st = dtk_widget_get_css_style(GTK_WIDGET(nar));
	CHECK(st->min_height == 54 && st->padding_top == 2 && st->padding_bottom == 2);
	CHECK(st->padding_left == 14 && st->padding_right == 14);
	GtkWidget *nrow_title = find_class(GTK_WIDGET(nar), "title");
	GtkWidget *nrow_sub = find_class(GTK_WIDGET(nar), "subtitle");
	CHECK(nrow_title != NULL && nrow_sub != NULL);
	CHECK(dtk_widget_get_css_style(nrow_title)->font_size == 15);
	CHECK(dtk_widget_get_css_style(nrow_sub)->font_size == 12);
	GtkWidget *ncombo_dd = find_type(GTK_WIDGET(ncr), GTK_TYPE_DROP_DOWN);
	CHECK(ncombo_dd != NULL);
	st = dtk_widget_get_css_style(ncombo_dd);
	CHECK(st->min_height == 22 && st->padding_left == 1);
	st = dtk_widget_get_css_style(GTK_WIDGET(nsp));
	CHECK(st->padding_top == 36 && st->padding_left == 12);
	gtk_widget_measure(GTK_WIDGET(nsp), GTK_ORIENTATION_VERTICAL, 1248, &smin,
			   &snat, NULL, NULL);
	GtkWidget *nsp_icon = find_type(GTK_WIDGET(nsp), GTK_TYPE_IMAGE);
	CHECK(nsp_icon != NULL);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(nsp_icon)) == 96);
	st = dtk_widget_get_css_style(ntoast);
	CHECK(st->padding_top == 8 && st->padding_left == 12 && st->min_height == 40);
	st = dtk_widget_get_css_style(GTK_WIDGET(ntabbar));
	CHECK(st->min_height == 36);
	gtk_widget_measure(GTK_WIDGET(ntabbar), GTK_ORIENTATION_VERTICAL, -1, &tmin, &tnat,
			   NULL, NULL);
	CHECK(tmin == 36 && tnat == 36);
	st = dtk_widget_get_css_style(ncontents);
	CHECK(st->padding_top == 6 && st->padding_left == 6);
	CHECK(st->radius >= 11.99f && st->radius <= 12.01f);
	destroy_window(GTK_WIDGET(nwin));
}

static void test_windows_clean(void)
{
	AdwApplication *app = adw_application_new("org.dtk.TestAdwApp",
						  G_APPLICATION_NON_UNIQUE);
	CHECK(app != NULL);
	CHECK(ADW_IS_APPLICATION(app));
	CHECK(adw_application_get_style_manager(app) ==
	      adw_style_manager_get_default());
	GError *error = NULL;
	g_application_register(G_APPLICATION(app), NULL, &error);
	g_clear_error(&error);
	GtkWidget *aw = adw_application_window_new(GTK_APPLICATION(app));
	CHECK(ADW_IS_APPLICATION_WINDOW(aw));
	GtkWidget *content = colored_box(120, 80, "t-blue");
	adw_application_window_set_content(ADW_APPLICATION_WINDOW(aw), content);
	CHECK(adw_application_window_get_content(ADW_APPLICATION_WINDOW(aw)) == content);
	CHECK(!adw_application_window_get_adaptive_preview(ADW_APPLICATION_WINDOW(aw)));
	adw_application_window_set_adaptive_preview(ADW_APPLICATION_WINDOW(aw), TRUE);
	CHECK(adw_application_window_get_adaptive_preview(ADW_APPLICATION_WINDOW(aw)));
	CHECK(adw_application_window_get_current_breakpoint(ADW_APPLICATION_WINDOW(aw)) ==
	      NULL);
	GdkSurface *surface = present_window(aw, 200, 150);
	check_pixel(surface, 100, 100, 0xff0000ffu, "app window content");
	destroy_window(aw);
	g_object_unref(app);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(test_provider,
					  ".t-red { background-color: #ff0000; }\n"
					  ".t-green { background-color: #00ff00; }\n"
					  ".t-blue { background-color: #0000ff; }\n");
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(test_provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	test_bin();
	test_clamp();
	test_compact_console_toolbar_geometry();
	test_compact_adw_metrics();
	test_compact_text_height_for_width();
	test_status_page();
	test_spinner();
	test_banner();
	test_avatar();
	test_button_content();
	test_rows();
	test_window_title();
	test_wrap_box();
	test_toggle_group();
	test_carousel();
	test_toolbar_view();
	test_header_bar();
	test_split_view_title_buttons();
	test_navigation_view();
	test_navigation_split_view();
	test_overlay_split_view();
	test_view_stack();
	test_breakpoint();
	test_multi_layout();
	test_style_manager_and_theme();
	test_windows_clean();

	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(test_provider));
	g_object_unref(test_provider);
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("adw-shell: all checks passed\n");
	return 0;
}
