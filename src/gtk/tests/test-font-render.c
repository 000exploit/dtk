/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Embedded font pipeline integration tests: styled measurement, snapshot
 * styling, CSS font properties and inheritance, Adwaita row typography and
 * deterministic headless rendering.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gtk-private.h"
#include "paint-private.h"
#include "dtk-font.h"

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

static void get_bounds(GtkWidget *widget, GtkWidget *target, float *x, float *y,
		       float *w, float *h)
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

/* Sum of foreground coverage over the widget bounds against the #242424
 * window background. Labels in this test have transparent backgrounds. */
static guint64 coverage_in(GdkSurface *surface, GtkWidget *label, GtkWidget *root)
{
	float x, y, w, h;
	get_bounds(label, root, &x, &y, &w, &h);
	guint64 sum = 0;
	for (int py = (int)y; py < (int)(y + h); py++) {
		for (int px = (int)x; px < (int)(x + w); px++) {
			guint32 p = pixel_at(surface, px, py);
			int r = (int)((p >> 16) & 0xff) - 0x24;
			int g = (int)((p >> 8) & 0xff) - 0x24;
			int b = (int)(p & 0xff) - 0x24;
			if (r > 0)
				sum += (guint64)r;
			if (g > 0)
				sum += (guint64)g;
			if (b > 0)
				sum += (guint64)b;
		}
	}
	return sum;
}

static void measure_label(GtkWidget *label, int *width, int *height)
{
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL, NULL);
	if (width)
		*width = natw;
	if (height)
		*height = nath;
}

static guint32 surface_hash(GdkSurface *surface)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	guint32 hash = 2166136261u;
	for (int y = 0; y < h; y++) {
		const guint8 *row = pixels + (gsize)y * stride;
		guint8 *dst = (guint8 *)&hash;
		(void)dst;
		for (int x = 0; x < w * 4; x++) {
			hash ^= row[x];
			hash *= 16777619u;
		}
	}
	return hash;
}

static GtkWidget *find_class_rec(GtkWidget *widget, const char *cls, int *remaining)
{
	if (gtk_widget_has_css_class(widget, cls)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_class_rec(c, cls, remaining);
		if (r)
			return r;
	}
	return NULL;
}

static GtkWidget *find_class(GtkWidget *root, const char *cls)
{
	int n = 0;
	return find_class_rec(root, cls, &n);
}

static void test_measurement_api(void)
{
	int w12 = 0, h12 = 0, w16 = 0, h16 = 0, w24 = 0, h24 = 0;
	int w32 = 0, h32 = 0, wlen = 0, hlen = 0;
	CHECK(dtk_text_measure_styled(12, 400, FALSE, FALSE, "Hello", -1, &w12, &h12));
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "Hello", -1, &w16, &h16));
	CHECK(dtk_text_measure_styled(24, 700, FALSE, FALSE, "Hello", -1, &w24, &h24));
	CHECK(dtk_text_measure_styled(32, 700, FALSE, FALSE, "Hello", -1, &w32, &h32));
	CHECK(w12 > 0 && w24 > w16 && w32 > w24);
	/* Embedded atlas line heights are 15/20/30/39; the optional FreeType
	 * backend may use slightly different rounded metrics (e.g. bold 29/38). */
	CHECK(h12 >= 14 && h12 <= 17);
	CHECK(h16 >= 19 && h16 <= 22);
	CHECK(h24 >= 28 && h24 <= 31);
	CHECK(h32 >= 36 && h32 <= 41);
	CHECK(h12 < h16 && h16 < h24 && h24 < h32);
	/* Explicit length measures a prefix exactly like the NUL-terminated
	 * prefix. */
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "Hello ignored", 5, &wlen, &hlen));
	CHECK(wlen == w16 && hlen == h16);
	/* Multi-line height is line_count * line_height. */
	int mw = 0, mh = 0;
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "A\nB", -1, &mw, &mh));
	CHECK(mh == h16 * 2 && mw > 0);
	dtk_text_measure_styled(16, 400, FALSE, FALSE, "A\nB\nC", -1, &mw, &mh);
	CHECK(mh == h16 * 3);
	/* Invalid UTF-8 becomes U+FFFD and still measures/renderably resolves. */
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "A\xff" "B", -1, &mw, &mh));
	CHECK(mw > 0 && mh == h16);
	/* Tabs expand to four spaces. */
	int tw = 0, sw = 0;
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "A\tB", -1, &tw, NULL));
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "A    B", -1, &sw, NULL));
	CHECK(tw == sw);
	/* Monospace single-glyph advances are equal; proportional differ. */
	int mi = 0, mwchar = 0, si = 0, swchar = 0;
	CHECK(dtk_text_measure_styled(16, 400, FALSE, TRUE, "i", -1, &mi, NULL));
	CHECK(dtk_text_measure_styled(16, 400, FALSE, TRUE, "W", -1, &mwchar, NULL));
	CHECK(mi == 10 && mwchar == 10);
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "i", -1, &si, NULL));
	CHECK(dtk_text_measure_styled(16, 400, FALSE, FALSE, "W", -1, &swchar, NULL));
	CHECK(si > 0 && swchar > si);

	/* Snapshot styled text node uses the same metrics for its bounds. */
	GtkSnapshot *snapshot = gtk_snapshot_new();
	GdkRGBA white = { 1.0f, 1.0f, 1.0f, 1.0f };
	dtk_snapshot_append_text_styled(snapshot, "Hello", &white, 10.0f, 12.0f, 24,
					700, FALSE, FALSE);
	GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
	CHECK(node != NULL);
	graphene_rect_t bounds;
	gsk_render_node_get_bounds(node, &bounds);
	CHECK(bounds.origin.x == 10.0f && bounds.origin.y == 12.0f);
	CHECK((int)bounds.size.width == w24 && (int)bounds.size.height == h24);
	gsk_render_node_unref(node);
}

static void test_css_and_rendering(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 480, 520);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	GtkCssProvider *provider = gtk_css_provider_new();
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		".font-big { font-size: 24px; font-weight: 700; }\n"
		".font-bold { font-weight: 700; }\n"
		".font-parent { font-size: 20px; font-style: italic; }\n"
		".font-sans-i { font-family: sans-serif; }\n", NULL));
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	GtkWidget *default_label = gtk_label_new("Hello");
	GtkWidget *bold_label = gtk_label_new("Hello");
	gtk_widget_add_css_class(bold_label, "font-bold");
	GtkWidget *big_label = gtk_label_new("Hello");
	gtk_widget_add_css_class(big_label, "font-big");
	GtkWidget *mono_i = gtk_label_new("iiii");
	gtk_widget_add_css_class(mono_i, "monospace");
	GtkWidget *mono_w = gtk_label_new("WWWW");
	gtk_widget_add_css_class(mono_w, "monospace");
	GtkWidget *numeric_1 = gtk_label_new("1111");
	gtk_widget_add_css_class(numeric_1, "numeric");
	GtkWidget *numeric_8 = gtk_label_new("8888");
	gtk_widget_add_css_class(numeric_8, "numeric");
	GtkWidget *sans_i = gtk_label_new("iiii");
	gtk_widget_add_css_class(sans_i, "font-sans-i");
	GtkWidget *sans_w = gtk_label_new("WWWW");
	gtk_widget_add_css_class(sans_w, "font-sans-i");
	GtkWidget *cyr_label = gtk_label_new("Привет");
	GtkWidget *box_label = gtk_label_new("─│┌┐└┘");
	GtkWidget *parent_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(parent_box, "font-parent");
	gtk_widget_add_css_class(parent_box, "monospace");
	GtkWidget *inherited_label = gtk_label_new("Hello");
	gtk_box_append(GTK_BOX(parent_box), inherited_label);

	gtk_box_append(GTK_BOX(box), default_label);
	gtk_box_append(GTK_BOX(box), bold_label);
	gtk_box_append(GTK_BOX(box), big_label);
	gtk_box_append(GTK_BOX(box), mono_i);
	gtk_box_append(GTK_BOX(box), mono_w);
	gtk_box_append(GTK_BOX(box), numeric_1);
	gtk_box_append(GTK_BOX(box), numeric_8);
	gtk_box_append(GTK_BOX(box), sans_i);
	gtk_box_append(GTK_BOX(box), sans_w);
	gtk_box_append(GTK_BOX(box), cyr_label);
	gtk_box_append(GTK_BOX(box), box_label);
	gtk_box_append(GTK_BOX(box), parent_box);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	gdk_display_sync(gdk_display_get_default());

	int def_w = 0, def_h = 0, bold_w = 0, bold_h = 0, big_w = 0, big_h = 0;
	measure_label(default_label, &def_w, &def_h);
	measure_label(bold_label, &bold_w, &bold_h);
	measure_label(big_label, &big_w, &big_h);
	CHECK(def_h >= 18 && def_h <= 22); /* 15px default UI face line height */
	CHECK(bold_h >= 18 && bold_h <= 22);
	CHECK(big_h >= 28 && big_h <= 32 && big_h > def_h);
	CHECK(big_w > def_w && def_w > 0 && bold_w > 0);
	guint64 cov_default = coverage_in(surface, default_label, window);
	guint64 cov_bold = coverage_in(surface, bold_label, window);
	guint64 cov_big = coverage_in(surface, big_label, window);
	guint64 cov_cyr = coverage_in(surface, cyr_label, window);
	guint64 cov_box = coverage_in(surface, box_label, window);
	guint64 cov_inh = coverage_in(surface, inherited_label, window);
	CHECK(cov_default > 500);
	CHECK(cov_bold > cov_default + cov_default / 10);
	CHECK(cov_big > cov_default * 2);
	CHECK(cov_cyr > 500);
	CHECK(cov_box > 300);
	CHECK(cov_inh > 300); /* synthetic italic 20px inherited style */

	/* Monospace and .numeric classes make every advance identical. */
	int mw_i = 0, mw_w = 0, nw_1 = 0, nw_8 = 0, sw_i = 0, sw_w = 0;
	measure_label(mono_i, &mw_i, NULL);
	measure_label(mono_w, &mw_w, NULL);
	/* Embedded atlas 14px Mono digit advance is 8px (4*8=32); the optional
	 * FreeType desktop backend at the CSS 15px default hints Mono to 9px. */
	CHECK(mw_i == mw_w && (mw_i == 32 || mw_i == 36));
	measure_label(numeric_1, &nw_1, NULL);
	measure_label(numeric_8, &nw_8, NULL);
	CHECK(nw_1 == nw_8 && (nw_1 == 32 || nw_1 == 36));
	measure_label(sans_i, &sw_i, NULL);
	measure_label(sans_w, &sw_w, NULL);
	CHECK(sw_w > sw_i);

	/* Font properties and monospace flag inherit from the parent widget. */
	int inh_w = 0, inh_h = 0;
	measure_label(inherited_label, &inh_w, &inh_h);
	CHECK(inh_h >= 24 && inh_h <= 28); /* inherited 20px monospace line */
	const DtkCssStyle *inh_style = dtk_widget_get_css_style(inherited_label);
	CHECK(inh_style->font_size == 20 && inh_style->font_italic);
	CHECK(inh_style->font_monospace);
	const DtkCssStyle *mono_style = dtk_widget_get_css_style(mono_i);
	CHECK(mono_style->font_monospace);
	const DtkCssStyle *num_style = dtk_widget_get_css_style(numeric_1);
	CHECK(num_style->font_monospace);
	const DtkCssStyle *big_style = dtk_widget_get_css_style(big_label);
	CHECK(big_style->font_size == 24 && big_style->font_weight == 700);

	/* Deterministic output across repaint requests. */
	guint32 hash1 = surface_hash(surface);
	gtk_widget_queue_draw(default_label);
	gdk_display_sync(gdk_display_get_default());
	guint32 hash2 = surface_hash(surface);
	CHECK(hash1 == hash2);

	gtk_window_destroy(GTK_WINDOW(window));
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						       GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);

	/* AdwActionRow title/subtitle derive from the CSS font properties:
	 * title is body size, subtitle is caption size (12px -> 15px line). */
	GtkWidget *row_window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(row_window), 360, 120);
	AdwActionRow *row = ADW_ACTION_ROW(adw_action_row_new());
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "Title");
	adw_action_row_set_subtitle(row, "Subtitle");
	gtk_window_set_child(GTK_WINDOW(row_window), GTK_WIDGET(row));
	gtk_window_present(GTK_WINDOW(row_window));
	gdk_display_sync(gdk_display_get_default());
	GtkWidget *title = find_class(GTK_WIDGET(row), "title");
	GtkWidget *subtitle = find_class(GTK_WIDGET(row), "subtitle");
	CHECK(title != NULL && subtitle != NULL);
	int title_w = 0, title_h = 0, sub_w = 0, sub_h = 0;
	measure_label(title, &title_w, &title_h);
	measure_label(subtitle, &sub_w, &sub_h);
	CHECK(title_h >= 18 && title_h <= 22 && sub_h >= 14 && sub_h <= 17);
	CHECK(title_h > sub_h);
	CHECK(title_w == 0 && sub_w == 0); /* rows use hexpand with zero char hints */
	gtk_window_destroy(GTK_WINDOW(row_window));
}

static void test_gamma_and_shaping(void)
{
	double saved = dtk_text_get_gamma();
	CHECK(saved > 0.0);

	/* Snapshot bounds derive from the shaping-aware measurement path. */
	int wa = 0, wv = 0, wav = 0, warrow = 0;
	CHECK(dtk_text_measure_styled(15, 400, FALSE, FALSE, "A", -1, &wa, NULL));
	CHECK(dtk_text_measure_styled(15, 400, FALSE, FALSE, "V", -1, &wv, NULL));
	CHECK(dtk_text_measure_styled(15, 400, FALSE, FALSE, "AV", -1, &wav, NULL));
	CHECK(dtk_text_measure_styled(15, 400, FALSE, FALSE, "->", -1, &warrow, NULL));
	CHECK(wa > 0 && wv > 0 && wav > 0 && wav <= wa + wv);
	CHECK(warrow > 0);

	/* Gamma LUT changes antialiased text pixels and restores bit-exactly. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 260, 80);
	GtkWidget *label = gtk_label_new("Hamburgefonstiv AV ->");
	gtk_window_set_child(GTK_WINDOW(window), label);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(gdk_display_get_default());
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	guint32 h_identity = surface_hash(surface);

	dtk_text_set_gamma(saved);
	dtk_text_set_gamma(1.6);
	CHECK(dtk_text_get_gamma() > 1.5 && dtk_text_get_gamma() < 1.7);
	gtk_widget_queue_draw(label);
	gdk_display_sync(gdk_display_get_default());
	guint32 h_thin = surface_hash(surface);
	CHECK(h_thin != h_identity);

	dtk_text_set_gamma(0.7);
	gtk_widget_queue_draw(label);
	gdk_display_sync(gdk_display_get_default());
	guint32 h_fat = surface_hash(surface);
	CHECK(h_fat != h_identity && h_fat != h_thin);

	dtk_text_set_gamma(saved);
	gtk_widget_queue_draw(label);
	gdk_display_sync(gdk_display_get_default());
	guint32 h_restored = surface_hash(surface);
	CHECK(h_restored == h_identity);
	gtk_window_destroy(GTK_WINDOW(window));
}


static void test_glyph_blit_exact(void)
{
	/* A 15px glyph rendered by a GtkLabel at an integer origin must land
	 * pixel-for-pixel on screen with the glyph's A8 coverage: no resampling,
	 * filtering, fractional shift or neighboring-pixel bleed. */
	double saved_gamma = dtk_text_get_gamma();
	dtk_text_set_gamma(1.0);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 48, 32);
	gtk_widget_add_css_class(window, "pixel-window");
	GtkWidget *label = gtk_label_new("A");
	gtk_widget_add_css_class(label, "pixel-probe");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_label_set_yalign(GTK_LABEL(label), 0.0f);
	gtk_window_set_child(GTK_WINDOW(window), label);

	GtkCssProvider *provider = gtk_css_provider_new();
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		".pixel-window { background-color: #000000; }\n"
		".pixel-probe { font-size: 15px; font-weight: 400; "
		"color: #ffffff; background-color: #000000; padding: 0; "
		"margin: 0; }\n", NULL));
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(gdk_display_get_default());

	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	const guint8 *pixels = NULL;
	int sw = 0, sh = 0, stride = 0;
	CHECK(gdk_headless_surface_get_pixels(surface, &pixels, &sw, &sh, &stride));
	float lx = 0, ly = 0, lw = 0, lh = 0;
	get_bounds(label, window, &lx, &ly, &lw, &lh);
	int ox = (int)lx, oy = (int)ly;
	int rw = (int)lw, rh = (int)lh;

	const DtkFontFace *face = dtk_font_face_lookup(15, 400, FALSE, FALSE);
	CHECK(face != NULL);
	const DtkFontGlyph *g = face ? dtk_font_get_glyph(face, 'A') : NULL;
	CHECK(g != NULL && g->coverage != NULL && g->width > 0 && g->height > 0);
	if (pixels && g && rw > 0 && rh > 0) {
		int ascent = dtk_font_face_get_ascent(face);
		int gx = ox + g->x_offset;
		int gy = oy + ascent - g->y_offset;
		int checked = 0, hit = 0;
		for (int py = oy; py < oy + rh; py++) {
			for (int px = ox; px < ox + rw; px++) {
				if (px < 0 || py < 0 || px >= sw || py >= sh)
					continue;
				guint32 got = pixel_at(surface, px, py);
				guint8 cov = 0;
				int gcol = px - gx, grow = py - gy;
				if (grow >= 0 && grow < (int)g->height &&
				    gcol >= 0 && gcol < (int)g->width)
					cov = g->coverage[(gsize)grow * g->stride +
							 (gsize)gcol];
				guint32 want = cov ? (0xff000000u | ((guint32)cov << 16) |
						      ((guint32)cov << 8) | cov)
						   : 0xff000000u;
				if (got != want) {
					if (failures < 20)
						fprintf(stderr,
							"FAIL glyph blit (%d,%d): got %08x want %08x cov %u\n",
							px, py, got, want, cov);
					failures++;
					break;
				}
				checked++;
				if (cov)
					hit++;
			}
		}
		CHECK(checked > 0 && hit > 0);
	}

	gtk_window_destroy(GTK_WINDOW(window));
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						       GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
	dtk_text_set_gamma(saved_gamma);
}

int main(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-font-render: gtk_init_check failed\n");
		return 1;
	}
	adw_init();
	test_measurement_api();
	test_css_and_rendering();
	test_gamma_and_shaping();
	test_glyph_blit_exact();
	if (failures) {
		fprintf(stderr, "test-font-render: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-font-render: all checks passed\n");
	return 0;
}
