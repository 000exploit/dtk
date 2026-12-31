/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Real headless layout test for Console-like nesting: a compact 240x320
 * AdwToolbarView/ToolbarView shell with a headerbar, a hidden tab bar and a
 * collapsed search bar must leave no blank bands around the VteTerminal.
 */
#include <vte/vte.h>
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond)                                                                   \
	do {                                                                          \
		if (!(cond)) {                                                        \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                   \
		}                                                                     \
	} while (0)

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

static void check_bounds(GtkWidget *widget, GtkWidget *target, float *y, float *h)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		fprintf(stderr, "FAIL compute_bounds failed for %s\n", G_OBJECT_TYPE_NAME(widget));
		failures++;
		return;
	}
	if (y)
		*y = b.origin.y;
	if (h)
		*h = b.size.height;
}

static void run_case(int width, int height, gboolean expect_compact)
{
	GtkWindow *win = g_object_new(GTK_TYPE_WINDOW, NULL);
	AdwToolbarView *outer = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	AdwToolbarView *inner = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
	AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
	adw_header_bar_set_title_widget(hb,
		adw_window_title_new("Console", "unix:path=/run/dbus/system_bus_socket"));
	AdwTabBar *bar = ADW_TAB_BAR(adw_tab_bar_new());
	gtk_widget_set_visible(GTK_WIDGET(bar), FALSE);
	adw_toolbar_view_add_top_bar(outer, GTK_WIDGET(hb));
	adw_toolbar_view_add_top_bar(outer, GTK_WIDGET(bar));
	GtkWidget *search = gtk_search_bar_new();
	gtk_search_bar_set_child(GTK_SEARCH_BAR(search), gtk_entry_new());
	adw_toolbar_view_add_top_bar(inner, search);
	GtkWidget *term = vte_terminal_new();
	gtk_widget_set_hexpand(term, TRUE);
	gtk_widget_set_vexpand(term, TRUE);
	adw_toolbar_view_set_content(inner, term);
	adw_toolbar_view_set_content(outer, GTK_WIDGET(inner));
	gtk_window_set_child(win, GTK_WIDGET(outer));
	gtk_window_set_default_size(win, width, height);
	gtk_window_present(win);
	gdk_display_sync(gdk_display_get_default());

	CHECK(gtk_widget_has_css_class(GTK_WIDGET(win), "compact") == expect_compact);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(win));
	CHECK(surface != NULL);
	float hy = 0, hh = 0, ty = 0, th = 0;
	check_bounds(GTK_WIDGET(hb), GTK_WIDGET(win), &hy, &hh);
	check_bounds(term, GTK_WIDGET(win), &ty, &th);
	if (expect_compact) {
		CHECK(hh >= 31.5f && hh <= 42.0f);
	} else {
		CHECK(hh >= 40.0f && hh <= 64.0f);
	}
	CHECK(fabsf(hy) < 0.6f);
	/* Terminal starts immediately after the header and reaches the bottom. */
	CHECK(fabsf(ty - hh) < 0.6f);
	CHECK(fabsf(ty + th - (float)height) < 0.6f);
	CHECK(th > (float)height * 0.7f);
	/* Terminal background (black) fills the first and last content rows. */
	int top_y = (int)lrintf(ty);
	int bottom_y = (int)lrintf(ty + th) - 1;
	CHECK(pixel_at(surface, width / 2, top_y) == 0xff000000u);
	CHECK(pixel_at(surface, width / 2, bottom_y) == 0xff000000u);
	CHECK(pixel_at(surface, width - 2, top_y) == 0xff000000u);
	CHECK(pixel_at(surface, width - 2, bottom_y) == 0xff000000u);
	/* The row just above the terminal is chrome, not stray terminal fill. */
	if (top_y > 0)
		CHECK(pixel_at(surface, width / 2, top_y - 1) != 0xff000000u);
	gtk_window_destroy(win);
}

int main(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-vte-compact-layout: no display\n");
		return 77;
	}
	adw_init();
	run_case(240, 320, TRUE);
	run_case(1280, 900, FALSE);
	if (failures) {
		fprintf(stderr, "test-vte-compact-layout: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-vte-compact-layout: all checks passed\n");
	return 0;
}
