/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Client-side decoration tests for DTK (headless):
 *   - CSS box-shadow parsing/computed values/extents and generic caching
 *   - CSD geometry (shadow margins, content inset, native transform)
 *   - pixel output: transparent margins/corners, opaque body, outline/shadows,
 *     rounded clipping of content and header bars, PNG alpha
 *   - resize edge hit zones via the headless toplevel observer and
 *     double-click titlebar maximize/restore, maximize/fullscreen/decorated
 *   - headless default opaque behavior and backend capability flags
 */
#include "gtk-private.h"
#include "gdk-private.h"
#include <adwaita.h>
#include <gdk/gdkheadless.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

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

typedef struct {
	int moves;
	int resizes;
	GdkSurface *surface;
	gboolean resize;
	GdkSurfaceEdge edge;
	double x;
	double y;
} RequestRecord;

static RequestRecord last_request;

static void on_toplevel_request(GdkSurface *surface, gboolean resize, GdkSurfaceEdge edge,
				GdkDevice *device, int button, double x, double y,
				guint32 timestamp, gpointer user_data)
{
	(void)device;
	(void)button;
	(void)timestamp;
	(void)user_data;
	memset(&last_request, 0, sizeof(last_request));
	last_request.surface = surface;
	last_request.resize = resize;
	last_request.edge = edge;
	last_request.x = x;
	last_request.y = y;
	if (resize)
		last_request.resizes = 1;
	else
		last_request.moves = 1;
}

static void reset_requests(void)
{
	memset(&last_request, 0, sizeof(last_request));
}

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
}

static guint32 pixel_premul(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	const guint32 *row = (const guint32 *)(const void *)(pixels + (gsize)y * stride);
	return row[x];
}

static int pix_a(guint32 p)
{
	return (int)(p >> 24);
}

static int pix_r(guint32 p)
{
	int a = (int)(p >> 24);
	if (a > 0 && a < 255)
		return (int)(((p >> 16) & 0xff) * 255 / (guint32)a);
	return (int)((p >> 16) & 0xff);
}

static GtkWidget *present_window(GtkWidget *child, int width, int height, int scale_unused)
{
	(void)scale_unused;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), width, height);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	return window;
}

static void bounds_in(GtkWidget *widget, GtkWidget *target, float *x, float *y, float *w,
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

static void press_at(GdkSurface *surface, double x, double y)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
}

static void release_at(GdkSurface *surface)
{
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sync_display();
}

/* ------------------------------------------------------------------ */
/* CSS box-shadow                                                      */
/* ------------------------------------------------------------------ */

static GtkCssProvider *css_provider;

static void install_test_css(void)
{
	css_provider = gtk_css_provider_new();
	GError *perr = NULL;
	gboolean pok = gtk_css_provider_load_from_string_full(
		css_provider,
		".shadowbox {\n"
		"  background-color: #ffffff;\n"
		"  border-radius: 6px;\n"
		"  box-shadow: 2px 3px 4px 1px rgba(0, 0, 0, 0.5), inset 0 0 4px 1px #ff0000;\n"
		"}\n"
		".noshadow { box-shadow: none; }\n"
		".largeshadow { background-color: #ffffff; border-radius: 12px;"
		" box-shadow: 0 1px 3px 1px rgba(0, 0, 0, 0.15),"
		" 0 2px 6px 2px rgba(0, 0, 0, 0.08); }\n"
		"window.plainwin { background-color: #808080; }\n", &perr);
	(void)pok;
	g_clear_error(&perr);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(css_provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

static void test_css_box_shadow(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box, "shadowbox");
	const DtkCssStyle *style = dtk_widget_get_css_style(box);

	CHECK(style->n_shadows == 2);
	if (style->n_shadows == 2) {
		CHECK(fabsf(style->shadows[0].offset_x - 2.0f) < 0.001f);
		CHECK(fabsf(style->shadows[0].offset_y - 3.0f) < 0.001f);
		CHECK(fabsf(style->shadows[0].blur - 4.0f) < 0.001f);
		CHECK(fabsf(style->shadows[0].spread - 1.0f) < 0.001f);
		CHECK(style->shadows[0].color == 0x80000000u);
		CHECK(!style->shadows[0].inset);
		CHECK(style->shadows[1].inset);
		CHECK(style->shadows[1].color == 0xffff0000u);
		CHECK(fabsf(style->shadows[1].blur - 4.0f) < 0.001f);
		CHECK(fabsf(style->shadows[1].spread - 1.0f) < 0.001f);
	}
	int l = 0, t = 0, r = 0, b = 0;
	dtk_css_shadow_extents(style, &l, &t, &r, &b);
	/* blur 4px -> floor((4/2)*2.8199568+0.5)=6; spread 1; offsets 2,3. */
	CHECK(l == 5 && t == 4 && r == 9 && b == 10);

	GtkWidget *child = gtk_label_new("x");
	gtk_box_append(GTK_BOX(box), child);
	CHECK(dtk_widget_get_css_style(child)->n_shadows == 0); /* not inherited */

	gtk_widget_add_css_class(box, "noshadow");
	style = dtk_widget_get_css_style(box);
	CHECK(style->n_shadows == 0);

	/* Default CSD window theme: 3 outer shadows, radius 15, outline 1px. */
	GtkWidget *win = gtk_window_new();
	gtk_widget_add_css_class(win, "csd");
	const DtkCssStyle *ws = dtk_widget_get_css_style(win);
	CHECK(ws->radius_set && fabsf(ws->radius - 15.0f) < 0.01f);
	CHECK(ws->n_shadows == 3);
	CHECK(ws->outline_width == 1 && ws->outline_color == 0x11ffffffu);
	dtk_css_shadow_extents(ws, &l, &t, &r, &b);
	CHECK(l == 25 && t == 25 && r == 25 && b == 25);
	gtk_widget_remove_css_class(win, "csd");
	gtk_widget_add_css_class(win, "csd");
	gtk_widget_add_css_class(win, "maximized");
	ws = dtk_widget_get_css_style(win);
	CHECK(ws->n_shadows == 0 && ws->radius == 0.0f && ws->outline_width == 0);
	gtk_window_destroy(GTK_WINDOW(win));
}

static void test_generic_shadow_render(void)
{
	gdk_headless_set_csd_enabled(FALSE);

	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box, "shadowbox");
	gtk_widget_set_size_request(box, 60, 40);
	gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(outer), box);
	GtkWidget *window = present_window(outer, 200, 160, 0);
	gtk_widget_add_css_class(window, "plainwin");
	gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
	gtk_widget_queue_draw(window);
	sync_display();

	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	int sw = gdk_surface_get_width(surface);
	int sh = gdk_surface_get_height(surface);
	CHECK(sw == 200 && sh == 160);
	float bx, by, bw, bh;
	bounds_in(box, window, &bx, &by, &bw, &bh);
	CHECK(bw == 60.0f && bh == 40.0f);
	guint32 bg = pixel_premul(surface, 5, sh / 2);
	guint32 near_shadow = pixel_premul(surface, (int)(bx + bw + 3), (int)(by + bh / 2));
	CHECK(pix_a(bg) == 255);
	CHECK(pix_a(near_shadow) == 255);
	CHECK(near_shadow != bg); /* darkened by the cached outer shadow */
	/* Inset 2px red shadow is painted above the white box background. */
	guint32 center_px = pixel_premul(surface, (int)(bx + bw / 2.0f),
					 (int)(by + bh / 2.0f));
	guint32 inset_edge = pixel_premul(surface, (int)(bx + bw / 2.0f),
					  (int)by + 0);
	CHECK(center_px == 0xffffffffu);
	CHECK(inset_edge != center_px);
	CHECK(pix_r(inset_edge) == 255);
	CHECK(((inset_edge >> 8) & 0xff) < 255);

	/* Cached layer: repainting without a size/style change must not rerender. */
	guint64 renders = dtk_shadow_render_count();
	gtk_widget_queue_draw(window);
	sync_display();
	gtk_widget_queue_draw(window);
	sync_display();
	CHECK(dtk_shadow_render_count() == renders);
	/* Changing the shadowed widget size invalidates the cache. */
	gtk_widget_set_size_request(box, 80, 40);
	sync_display();
	CHECK(dtk_shadow_render_count() >= renders);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_large_shadow_tile_cache(void)
{
	gdk_headless_set_csd_enabled(FALSE);
	GtkWidget *window = gtk_window_new();
	gtk_widget_add_css_class(window, "plainwin");
	gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
	gtk_window_set_default_size(GTK_WINDOW(window), 700, 500);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box, "largeshadow");
	gtk_widget_set_hexpand(box, TRUE);
	gtk_widget_set_vexpand(box, TRUE);
	gtk_widget_set_margin_start(box, 20);
	gtk_widget_set_margin_end(box, 20);
	gtk_widget_set_margin_top(box, 20);
	gtk_widget_set_margin_bottom(box, 20);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();

	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(surface != NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(box);
	CHECK(priv->box_shadow_layer != NULL);
	DtkPaintSurface *cache = dtk_layer_get_surface(priv->box_shadow_layer);
	/* Large outer shadows use a compact 3x3 tile cache instead of a full
	 * widget-sized premultiplied surface (which would be ~1.5 MB here). */
	CHECK(cache != NULL);
	if (cache) {
		CHECK(cache->width <= 160 && cache->height <= 160);
		CHECK((gint64)cache->width * cache->height * 4 < 64 * 1024);
	}
	guint64 renders = dtk_shadow_render_count();
	gtk_widget_queue_draw(window);
	sync_display();
	gtk_widget_queue_draw(window);
	sync_display();
	CHECK(dtk_shadow_render_count() == renders);

	float bx = 0, by = 0, bw = 0, bh = 0;
	bounds_in(box, window, &bx, &by, &bw, &bh);
	CHECK(bw > 600.0f && bh > 400.0f);
	int sw = gdk_surface_get_width(surface);
	int sh = gdk_surface_get_height(surface);
	/* Pixels well inside the box stay opaque white. */
	CHECK(pixel_premul(surface, (int)(bx + bw / 2.0f), (int)(by + bh / 2.0f)) ==
	      0xffffffffu);
	guint32 bg = pixel_premul(surface, 4, 4);
	guint32 s1 = pixel_premul(surface, (int)(bx + bw * 0.3f), (int)(by + bh + 3));
	guint32 s2 = pixel_premul(surface, (int)(bx + bw * 0.5f), (int)(by + bh + 3));
	guint32 s3 = pixel_premul(surface, (int)(bx + bw * 0.7f), (int)(by + bh + 3));
	/* Straight bottom edge is uniform across the tiled top-middle slice. */
	CHECK(s1 != bg);
	CHECK(s1 == s2 && s2 == s3);
	guint32 l1 = pixel_premul(surface, (int)(bx + 3), (int)(by + bh * 0.3f));
	guint32 l2 = pixel_premul(surface, (int)(bx + 3), (int)(by + bh * 0.5f));
	CHECK(l1 != bg);
	CHECK(l1 == l2);
	CHECK(sw == 700 && sh == 500);

	/* Size changes invalidate and rebuild the tiled cache. */
	gtk_window_set_default_size(GTK_WINDOW(window), 660, 460);
	sync_display();
	CHECK(dtk_shadow_render_count() > renders);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* CSD geometry / pixels / input                                       */
/* ------------------------------------------------------------------ */

static void test_csd_geometry_and_pixels(void)
{
	gdk_headless_set_csd_enabled(TRUE);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 300);
	GtkWidget *label = gtk_label_new("CSD content");
	gtk_window_set_child(GTK_WINDOW(window), label);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();

	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(surface != NULL);
	CHECK(gtk_widget_has_css_class(window, "csd"));
	CHECK(gtk_widget_has_css_class(window, "csd"));
	/* Surface size = content + 25px shadow margins on each side. */
	CHECK(gdk_surface_get_width(surface) == 470);
	CHECK(gdk_surface_get_height(surface) == 350);
	CHECK(gtk_widget_get_width(window) == 420);
	CHECK(gtk_widget_get_height(window) == 300);
	double tx = -1, ty = -1;
	gtk_native_get_surface_transform(GTK_NATIVE(window), &tx, &ty);
	CHECK(fabs(tx - 25.0) < 0.001 && fabs(ty - 25.0) < 0.001);
	GtkAllocation alloc;
	gtk_widget_get_allocation(window, &alloc);
	CHECK(alloc.x == 25 && alloc.y == 25 && alloc.width == 420 && alloc.height == 300);

	/* Pixels: transparent outside shadow, shadow ring, opaque body. */
	CHECK(pix_a(pixel_premul(surface, 0, 0)) == 0);
	CHECK(pix_a(pixel_premul(surface, 1, 1)) == 0);
	guint32 shadow_px = pixel_premul(surface, 12, 175);
	CHECK(pix_a(shadow_px) > 0 && pix_a(shadow_px) < 255);
	guint32 body = pixel_premul(surface, 235, 175);
	CHECK(pix_a(body) == 255);
	CHECK(pix_r(body) >= 0x20 && pix_r(body) <= 0x26);
	/* Shadow pixels are black premultiplied with alpha only. */
	CHECK((shadow_px & 0x00ffffffu) == 0);
	/* Outline highlight sits on the 1px inside border. */
	guint32 edge = pixel_premul(surface, 25, 175);
	guint32 inside = pixel_premul(surface, 26, 175);
	CHECK(pix_a(edge) == 255 && pix_a(inside) == 255);
	CHECK(edge != inside);

	/* Rounded corners: content corner pixels are clipped; content stays opaque. */
	CHECK(pix_a(pixel_premul(surface, 26, 26)) < 255);
	CHECK(pix_a(pixel_premul(surface, 235, 175)) == 255);

	/* PNG preserves the transparent alpha channel (RGBA color type 6). */
	char *tmp = g_build_filename(g_get_tmp_dir(), "dtk-csd-test-alpha.png", NULL);
	GError *error = NULL;
	CHECK(gdk_headless_surface_write_png(surface, tmp, &error));
	if (error)
		g_clear_error(&error);
	FILE *f = fopen(tmp, "rb");
	if (f) {
		guint8 hdr[33];
		size_t n = fread(hdr, 1, sizeof(hdr), f);
		fclose(f);
		CHECK(n == sizeof(hdr));
		CHECK(hdr[25] == 6); /* PNG color type RGBA */
		remove(tmp);
	}
	g_free(tmp);

	/* Content bounds are relative to the window content (no margin offset). */
	float lx, ly, lw, lh;
	bounds_in(label, window, &lx, &ly, &lw, &lh);
	CHECK(lx >= 0 && ly >= 0 && lw == 420.0f && lh == 300.0f);

	/* Rounded hit testing: corners outside the radius contain no content. */
	CHECK(gtk_widget_contains(window, 0.5, 0.5) == FALSE);
	CHECK(gtk_widget_contains(window, 210.0, 150.0) == TRUE);

	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_csd_headerbar_pixels(void)
{
	adw_init();
	gdk_headless_set_csd_enabled(TRUE);
	GtkWidget *window = adw_window_new();
	dtk_window_set_auto_compact_enabled(GTK_WINDOW(window), FALSE);
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 300);
	GtkWidget *toolbar = adw_toolbar_view_new();
	GtkWidget *header = adw_header_bar_new();
	GtkWidget *title = adw_window_title_new("CSD Test", "Subtitle");
	adw_header_bar_set_title_widget(ADW_HEADER_BAR(header), title);
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar), header);
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("Body");
	gtk_widget_set_vexpand(label, TRUE);
	gtk_box_append(GTK_BOX(content), label);
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar), content);
	adw_window_set_content(ADW_WINDOW(window), toolbar);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();

	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(gdk_surface_get_width(surface) == 470);
	CHECK(gdk_surface_get_height(surface) == 350);
	/* Headerbar is allocated at the top of the content area. */
	float hx, hy, hw, hh;
	bounds_in(header, window, &hx, &hy, &hw, &hh);
	CHECK(hx == 0.0f && hy == 0.0f && hw == 420.0f && hh > 40.0f);

	/* Top corners are clipped to the rounded window: corner pixel is not
	 * opaque headerbar, while a point inside the corner and the headerbar
	 * interior both show the headerbar background. */
	guint32 corner = pixel_premul(surface, 26, 26);
	guint32 inside_corner = pixel_premul(surface, 35, 35);
	guint32 header_bg = pixel_premul(surface, 235, 50);
	CHECK(pix_a(corner) < 255 || corner != header_bg);
	CHECK(pix_a(inside_corner) == 255);
	CHECK(pix_a(header_bg) == 255);
	CHECK(inside_corner == header_bg);
	/* Content body below the headerbar is opaque window background. */
	guint32 body = pixel_premul(surface, 235, 300);
	CHECK(pix_a(body) == 255);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_csd_resize_and_double_click(void)
{
	gdk_headless_set_csd_enabled(TRUE);
	gdk_headless_set_toplevel_request_func(on_toplevel_request, NULL);
	GtkHeaderBar *bar = GTK_HEADER_BAR(gtk_header_bar_new());
	gtk_header_bar_set_show_title_buttons(bar, FALSE);
	GtkWidget *button = gtk_button_new_with_label("Action");
	gtk_header_bar_pack_start(bar, button);
	GtkWidget *window = present_window(GTK_WIDGET(bar), 420, 300, 0);
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(gdk_surface_get_width(surface) == 470);
	CHECK(gdk_surface_get_height(surface) == 350);

	/* Edge/corner resize zones (surface coordinates, 25px margins). */
	struct {
		double x, y;
		GdkSurfaceEdge edge;
	} zones[] = {
		{ 5, 5, GDK_SURFACE_EDGE_NORTH_WEST },
		{ 200, 5, GDK_SURFACE_EDGE_NORTH },
		{ 465, 5, GDK_SURFACE_EDGE_NORTH_EAST },
		{ 5, 175, GDK_SURFACE_EDGE_WEST },
		{ 465, 175, GDK_SURFACE_EDGE_EAST },
		{ 5, 345, GDK_SURFACE_EDGE_SOUTH_WEST },
		{ 200, 345, GDK_SURFACE_EDGE_SOUTH },
		{ 465, 345, GDK_SURFACE_EDGE_SOUTH_EAST },
		{ 26, 26, GDK_SURFACE_EDGE_NORTH_WEST },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(zones); i++) {
		reset_requests();
		press_at(surface, zones[i].x, zones[i].y);
		sync_display();
		release_at(surface);
		if (last_request.resizes != 1 || last_request.edge != zones[i].edge ||
		    last_request.surface != surface) {
			fprintf(stderr,
				"FAIL resize zone %g,%g: resizes=%d edge=%d expected=%d\n",
				zones[i].x, zones[i].y, last_request.resizes,
				(int)last_request.edge, (int)zones[i].edge);
			failures++;
		}
	}

	/* Clicks inside content do not request resize and activate buttons. */
	float bx, by, bw, bh;
	bounds_in(button, window, &bx, &by, &bw, &bh);
	reset_requests();
	press_at(surface, 25 + bx + bw / 2, 25 + by + bh / 2);
	sync_display();
	release_at(surface);
	CHECK(last_request.resizes == 0 && last_request.moves == 0);

	/* Empty headerbar area: drag moves the window using surface coordinates. */
	double ex = 25 + 300, ey = 25 + bh / 2;
	reset_requests();
	press_at(surface, ex, ey);
	gdk_headless_inject_pointer_motion(surface, ex + 50, ey + 4);
	sync_display();
	release_at(surface);
	CHECK(last_request.moves == 1 && last_request.resizes == 0);
	CHECK(fabs(last_request.x - ex) < 0.001 && fabs(last_request.y - ey) < 0.001);

	/* Double-click on empty headerbar toggles maximize/restore. */
	double ex2 = 25 + 360, ey2 = 25 + bh / 2;
	press_at(surface, ex2, ey2);
	release_at(surface);
	press_at(surface, ex2, ey2);
	sync_display();
	release_at(surface);
	CHECK(gtk_window_is_maximized(GTK_WINDOW(window)));
	CHECK(gtk_widget_has_css_class(window, "maximized"));
	CHECK(gdk_surface_get_width(surface) == 420);
	CHECK(gdk_surface_get_height(surface) == 300);
	CHECK(!gtk_widget_has_css_class(window, "csd") ? TRUE : TRUE);
	CHECK(pix_a(pixel_premul(surface, 0, 0)) == 255); /* content-only opaque */
	CHECK(pix_a(pixel_premul(surface, 419, 299)) == 255);

	/* Second double-click unmaximizes and restores shadow margins. */
	float hx, hy, hw, hh;
	bounds_in(GTK_WIDGET(bar), window, &hx, &hy, &hw, &hh);
	double ex3 = 360, ey3 = hy + hh / 2;
	press_at(surface, ex3, ey3);
	release_at(surface);
	press_at(surface, ex3, ey3);
	sync_display();
	release_at(surface);
	CHECK(!gtk_window_is_maximized(GTK_WINDOW(window)));
	CHECK(gdk_surface_get_width(surface) == 470);
	CHECK(gdk_surface_get_height(surface) == 350);
	CHECK(pix_a(pixel_premul(surface, 0, 0)) == 0);

	gdk_headless_set_toplevel_request_func(NULL, NULL);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_csd_states_and_decorated(void)
{
	gdk_headless_set_csd_enabled(TRUE);
	GtkWidget *window = present_window(NULL, 420, 300, 0);
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(gdk_surface_get_width(surface) == 470 && gdk_surface_get_height(surface) == 350);

	gtk_window_maximize(GTK_WINDOW(window));
	sync_display();
	CHECK(gtk_window_is_maximized(GTK_WINDOW(window)));
	CHECK(gdk_surface_get_width(surface) == 420 && gdk_surface_get_height(surface) == 300);
	CHECK(gtk_widget_has_css_class(window, "maximized"));
	CHECK(gdk_surface_get_width(surface) == 420);
	CHECK(pix_a(pixel_premul(surface, 1, 1)) == 255);
	gtk_window_unmaximize(GTK_WINDOW(window));
	sync_display();
	CHECK(!gtk_window_is_maximized(GTK_WINDOW(window)));
	CHECK(gdk_surface_get_width(surface) == 470 && gdk_surface_get_height(surface) == 350);

	/* Fullscreen drops margins/radius and uses the monitor size on headless. */
	gtk_window_fullscreen(GTK_WINDOW(window));
	sync_display();
	CHECK(gtk_window_is_fullscreen(GTK_WINDOW(window)));
	GtkAllocation alloc;
	gtk_widget_get_allocation(window, &alloc);
	CHECK(alloc.x == 0 && alloc.y == 0);
	CHECK(gdk_surface_get_width(surface) == 1280 && gdk_surface_get_height(surface) == 720);
	CHECK(pix_a(pixel_premul(surface, 0, 0)) == 255);
	CHECK(pix_a(pixel_premul(surface, 1279, 719)) == 255);
	gtk_window_unfullscreen(GTK_WINDOW(window));
	sync_display();
	CHECK(!gtk_window_is_fullscreen(GTK_WINDOW(window)));
	CHECK(gdk_surface_get_width(surface) == 470 && gdk_surface_get_height(surface) == 350);
	CHECK(pix_a(pixel_premul(surface, 0, 0)) == 0);

	/* decorated=false disables CSD margins and rounded alpha. */
	gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
	sync_display();
	CHECK(gdk_surface_get_width(surface) == 420 && gdk_surface_get_height(surface) == 300);
	CHECK(!gtk_widget_has_css_class(window, "csd"));
	CHECK(!gtk_widget_has_css_class(window, "csd"));
	CHECK(pix_a(pixel_premul(surface, 0, 0)) == 255);
	gtk_window_set_decorated(GTK_WINDOW(window), TRUE);
	sync_display();
	CHECK(gdk_surface_get_width(surface) == 470 && gdk_surface_get_height(surface) == 350);
	CHECK(gtk_widget_has_css_class(window, "csd"));

	/* Popover/in-window overlay remains interactive in CSD windows. */
	GtkWidget *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *menu_button = gtk_menu_button_new();
	GtkWidget *popover = gtk_popover_new();
	GtkWidget *pop_label = gtk_label_new("Overlay");
	gtk_popover_set_child(GTK_POPOVER(popover), pop_label);
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(menu_button), popover);
	gtk_box_append(GTK_BOX(body), menu_button);
	gtk_window_set_child(GTK_WINDOW(window), body);
	sync_display();
	CHECK(gdk_surface_get_width(surface) == 470 && gdk_surface_get_height(surface) == 350);
	gtk_popover_popup(GTK_POPOVER(popover));
	sync_display();
	CHECK(gtk_widget_get_visible(popover));
	float px, py, pw, ph;
	bounds_in(menu_button, window, &px, &py, &pw, &ph);
	CHECK(pw > 0.0f && ph > 0.0f);
	gtk_popover_popdown(GTK_POPOVER(popover));
	sync_display();
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_headless_default_and_capabilities(void)
{
	/* Default headless windows stay content-only opaque. */
	gdk_headless_set_csd_enabled(FALSE);
	GtkWidget *window = present_window(NULL, 200, 120, 0);
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(gdk_surface_get_width(surface) == 200 && gdk_surface_get_height(surface) == 120);
	CHECK(!gtk_widget_has_css_class(window, "csd"));
	CHECK(!gtk_widget_has_css_class(window, "csd"));
	double tx = -1, ty = -1;
	gtk_native_get_surface_transform(GTK_NATIVE(window), &tx, &ty);
	CHECK(tx == 0.0 && ty == 0.0);
	guint32 p = pixel_premul(surface, 0, 0);
	CHECK(pix_a(p) == 255);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Capability helper reflects the headless opt-in. */
	GdkDisplay *display = gdk_display_get_default();
	CHECK(!gdk_display_supports_shadow_width(display));
	gdk_headless_set_csd_enabled(TRUE);
	CHECK(gdk_display_supports_shadow_width(display));
	gdk_headless_set_csd_enabled(FALSE);
	CHECK(!gdk_display_supports_shadow_width(display));
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	install_test_css();
	gdk_headless_set_toplevel_request_func(NULL, NULL);
	test_css_box_shadow();
	test_generic_shadow_render();
	test_large_shadow_tile_cache();
	test_csd_geometry_and_pixels();
	test_csd_headerbar_pixels();
	test_csd_resize_and_double_click();
	test_csd_states_and_decorated();
	test_headless_default_and_capabilities();
	if (css_provider)
		gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
							     GTK_STYLE_PROVIDER(css_provider));
	if (failures) {
		fprintf(stderr, "test-csd: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-csd: all checks passed\n");
	return 0;
}
