/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkLabel wrapping/ellipsizing and boxed-list rounded-corner tests.
 */
#include <gtk/gtk.h>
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

static void sync_display(void)
{
	gdk_display_sync(gdk_display_get_default());
}

static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	if (out)
		*out = surface;
	return window;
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

static void test_label_properties(void)
{
	GtkWidget *label = gtk_label_new("Hello wrap");
	CHECK(!gtk_label_get_wrap(GTK_LABEL(label)));
	CHECK(gtk_label_get_wrap_mode(GTK_LABEL(label)) == PANGO_WRAP_WORD_CHAR);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_NONE);
	CHECK(gtk_label_get_max_width_chars(GTK_LABEL(label)) == -1);

	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 12);
	CHECK(gtk_label_get_wrap(GTK_LABEL(label)));
	CHECK(gtk_label_get_wrap_mode(GTK_LABEL(label)) == PANGO_WRAP_WORD);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_END);
	CHECK(gtk_label_get_max_width_chars(GTK_LABEL(label)) == 12);

	gboolean wrap = FALSE;
	gint wm = 0, em = 0, mwc = 0;
	g_object_get(label, "wrap", &wrap, "wrap-mode", &wm, "ellipsize", &em,
		     "max-width-chars", &mwc, NULL);
	CHECK(wrap);
	CHECK(wm == PANGO_WRAP_WORD);
	CHECK(em == PANGO_ELLIPSIZE_END);
	CHECK(mwc == 12);

	g_object_set(label, "wrap-mode", (gint)PANGO_WRAP_CHAR, "wrap", FALSE,
		     "ellipsize", (gint)PANGO_ELLIPSIZE_START, "max-width-chars", 5,
		     NULL);
	CHECK(!gtk_label_get_wrap(GTK_LABEL(label)));
	CHECK(gtk_label_get_wrap_mode(GTK_LABEL(label)) == PANGO_WRAP_CHAR);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_START);
	CHECK(gtk_label_get_max_width_chars(GTK_LABEL(label)) == 5);
	/* Non-positive max-width-chars means no limit. */
	gtk_label_set_max_width_chars(GTK_LABEL(label), 0);
	CHECK(gtk_label_get_max_width_chars(GTK_LABEL(label)) == -1);

	g_object_unref(label);
}

static void test_label_wrap_measure(void)
{
	const char *text = "alpha beta WWWWWW delta epsilon zeta";
	GtkWidget *label = gtk_label_new(text);
	int min0 = 0, nat0 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min0, &nat0, NULL, NULL);
	CHECK(min0 == nat0 && nat0 > 0);

	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD);
	int minw = 0, natw = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(minw < natw);
	CHECK(natw == nat0);
	/* Minimum is the longest (widest) word, not a single char for WORD. */
	int word_w = 0;
	GtkWidget *word = gtk_label_new("WWWWWW");
	gtk_widget_measure(word, GTK_ORIENTATION_HORIZONTAL, -1, &word_w, &word_w, NULL,
			   NULL);
	CHECK(minw == word_w);
	g_object_unref(word);

	int minh_nat = 0, nath_nat = 0, minh_narrow = 0, nath_narrow = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &minh_nat, &nath_nat,
			   NULL, NULL);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, 80, &minh_narrow,
			   &nath_narrow, NULL, NULL);
	CHECK(nath_nat > 0);
	CHECK(nath_narrow > nath_nat * 2);
	CHECK(minh_narrow == nath_narrow);
	/* Wider allocation needs fewer lines than a very narrow one. */
	int minh_wide = 0, nath_wide = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, 1000, &minh_wide, &nath_wide,
			   NULL, NULL);
	CHECK(nath_wide == nath_nat);

	/* WORD_CHAR minimum is a single character and long words break. */
	GtkWidget *longw = gtk_label_new("supercalifragilisticexpialidocious");
	gtk_label_set_wrap(GTK_LABEL(longw), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(longw), PANGO_WRAP_WORD_CHAR);
	int lmin = 0, lnat = 0, lminh = 0, lnath = 0, lminh2 = 0, lnath2 = 0;
	gtk_widget_measure(longw, GTK_ORIENTATION_HORIZONTAL, -1, &lmin, &lnat, NULL,
			   NULL);
	CHECK(lmin > 0 && lmin < lnat);
	gtk_widget_measure(longw, GTK_ORIENTATION_VERTICAL, -1, &lminh, &lnath, NULL,
			   NULL);
	gtk_widget_measure(longw, GTK_ORIENTATION_VERTICAL, 40, &lminh2, &lnath2, NULL,
			   NULL);
	CHECK(lnath2 > lnath);
	g_object_unref(longw);

	/* Explicit newlines produce multiple lines even at large width. */
	GtkWidget *multi = gtk_label_new("one\ntwo\nthree");
	gtk_label_set_wrap(GTK_LABEL(multi), TRUE);
	int mmw = 0, mnw = 0, mmh = 0, mnh = 0;
	gtk_widget_measure(multi, GTK_ORIENTATION_HORIZONTAL, -1, &mmw, &mnw, NULL, NULL);
	gtk_widget_measure(multi, GTK_ORIENTATION_VERTICAL, 500, &mmh, &mnh, NULL, NULL);
	CHECK(mnh >= nath_nat * 2);
	CHECK(mnw < nat0);
	g_object_unref(multi);

	/* max-width-chars caps natural width when wrapping. */
	GtkWidget *cap = gtk_label_new(text);
	gtk_label_set_wrap(GTK_LABEL(cap), TRUE);
	int cap_nat_before = 0, dummy = 0;
	gtk_widget_measure(cap, GTK_ORIENTATION_HORIZONTAL, -1, &dummy, &cap_nat_before,
			   NULL, NULL);
	gtk_label_set_max_width_chars(GTK_LABEL(cap), 10);
	int cap_min = 0, cap_nat = 0;
	gtk_widget_measure(cap, GTK_ORIENTATION_HORIZONTAL, -1, &cap_min, &cap_nat, NULL,
			   NULL);
	CHECK(cap_nat < cap_nat_before);
	CHECK(cap_min <= cap_nat);
	g_object_unref(cap);
	g_object_unref(label);
}

static void test_label_ellipsize_measure(void)
{
	GtkWidget *label =
		gtk_label_new("a very long label that cannot fit in a narrow box");
	int min0 = 0, nat0 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min0, &nat0, NULL, NULL);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
	int min1 = 0, nat1 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min1, &nat1, NULL, NULL);
	CHECK(min1 < nat1);
	CHECK(nat1 == nat0);
	CHECK(min1 > 0);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_START);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_START);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 12);
	int min2 = 0, nat2 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min2, &nat2, NULL, NULL);
	CHECK(nat2 < nat1);
	CHECK(min2 <= nat2);
	g_object_unref(label);
}

static void test_label_wrap_and_ellipsize_render(void)
{
	/* Wrapped label draws multiple text lines inside its allocation. */
	GtkWidget *label = gtk_label_new(
		"wrapping words across several lines for the headless renderer test");
	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
	gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(label, 140, 180, &surface);
	CHECK(surface != NULL);
	int lw = gtk_widget_get_width(label);
	int lh = gtk_widget_get_height(label);
	CHECK(lw <= 140 && lw > 0);
	CHECK(lh > 30);
	guint32 bg = pixel_at(surface, 2, 2);
	CHECK((bg >> 24) == 0xffu);
	int min_y = 10000, max_y = -1, min_x = 10000, max_x = -1;
	for (int y = 0; y < 180; y++) {
		for (int x = 0; x < 140; x++) {
			if (pixel_at(surface, x, y) != bg) {
				if (y < min_y)
					min_y = y;
				if (y > max_y)
					max_y = y;
				if (x < min_x)
					min_x = x;
				if (x > max_x)
					max_x = x;
			}
		}
	}
	CHECK(max_y > min_y);
	CHECK(max_y - min_y > 18);
	CHECK(min_x >= 0 && max_x < 140);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Ellipsized single-line label stays inside its allocated rect. */
	GtkWidget *ell = gtk_label_new(
		"this label is definitely too long for the allocated width here");
	gtk_label_set_ellipsize(GTK_LABEL(ell), PANGO_ELLIPSIZE_END);
	gtk_widget_set_margin_start(ell, 20);
	gtk_widget_set_margin_end(ell, 20);
	surface = NULL;
	window = present_window(ell, 100, 60, &surface);
	CHECK(surface != NULL);
	int ew = gtk_widget_get_width(ell);
	CHECK(ew <= 60);
	bg = pixel_at(surface, 1, 1);
	int tmin_x = 10000, tmax_x = -1;
	for (int y = 0; y < 60; y++) {
		for (int x = 0; x < 100; x++) {
			if (pixel_at(surface, x, y) != bg) {
				if (x < tmin_x)
					tmin_x = x;
				if (x > tmax_x)
					tmax_x = x;
			}
		}
	}
	CHECK(tmax_x >= tmin_x);
	CHECK(tmin_x >= 18);
	CHECK(tmax_x < 82);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_boxed_list_rounded_corners(void)
{
	GtkWidget *listbox = gtk_list_box_new();
	gtk_widget_add_css_class(listbox, "boxed-list");
	gtk_widget_set_margin_start(listbox, 18);
	gtk_widget_set_margin_end(listbox, 18);
	gtk_widget_set_margin_top(listbox, 18);
	gtk_widget_set_margin_bottom(listbox, 18);
	for (int i = 0; i < 3; i++) {
		GtkWidget *row = gtk_list_box_row_new();
		char *txt = g_strdup_printf("Row %d", i);
		GtkWidget *label = gtk_label_new(txt);
		g_free(txt);
		gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
		gtk_widget_set_margin_start(label, 12);
		gtk_widget_set_margin_end(label, 12);
		gtk_widget_set_margin_top(label, 10);
		gtk_widget_set_margin_bottom(label, 10);
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), label);
		gtk_list_box_append(GTK_LIST_BOX(listbox), row);
	}
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(listbox, 360, 260, &surface);
	CHECK(surface != NULL);
	graphene_rect_t b;
	CHECK(gtk_widget_compute_bounds(listbox, window, &b));
	int lx = (int)lroundf(b.origin.x), ly = (int)lroundf(b.origin.y);
	int lw = (int)lroundf(b.size.width), lh = (int)lroundf(b.size.height);
	CHECK(lx == 18);
	CHECK(lx + lw <= 360 - 18);
	CHECK(lh > 40);
	guint32 pagebg = pixel_at(surface, 2, 2);
	guint32 card = pixel_at(surface, lx + lw - 5, ly + lh / 2);
	CHECK(card != pagebg);
	/* Card is rounded: all four bounding-box corners show page background. */
	CHECK(pixel_at(surface, lx, ly) == pagebg);
	CHECK(pixel_at(surface, lx + lw - 1, ly) == pagebg);
	CHECK(pixel_at(surface, lx, ly + lh - 1) == pagebg);
	CHECK(pixel_at(surface, lx + lw - 1, ly + lh - 1) == pagebg);
	/* Points just inside the rounded rect are card background. */
	CHECK(pixel_at(surface, lx + 6, ly + 6) == card);
	CHECK(pixel_at(surface, lx + lw - 7, ly + 6) == card);
	CHECK(pixel_at(surface, lx + 6, ly + lh - 7) == card);
	CHECK(pixel_at(surface, lx + lw - 7, ly + lh - 7) == card);
	/* Right edge is inside the viewport with a visible margin. */
	CHECK(pixel_at(surface, lx + lw - 3, ly + lh / 2) == card);
	CHECK(pixel_at(surface, 354, ly + lh / 2) == pagebg);
	CHECK(pixel_at(surface, 359, ly + lh / 2) == pagebg);
	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	/* Standalone GTK tests do not enable the Adwaita stylesheet; provide the
	 * boxed-list card look explicitly for the rounded-corner test. */
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(
		provider,
		"list.boxed-list { background-color: #334455; border-radius: 12px; "
		"padding: 0; border-width: 0; }\n");
	gtk_style_context_add_provider_for_display(
		gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
	test_label_properties();
	test_label_wrap_measure();
	test_label_ellipsize_measure();
	test_label_wrap_and_ellipsize_render();
	test_boxed_list_rounded_corners();
	if (failures) {
		fprintf(stderr, "test-label-wrap: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-label-wrap: all checks passed\n");
	return 0;
}
