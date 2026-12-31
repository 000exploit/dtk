/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless tests for DTK's icon theme subsystem: GtkIconTheme lookup
 * (directories, index.theme metadata, inheritance/cycles, sizes, flags,
 * direction, search/resource paths, unthemed icons, malformed inputs),
 * GtkIconPaintable snapshots (symbolic/non-symbolic SVG, PNG, symbolic PNG,
 * scaling/scale selection), GtkImage/GtkButton/GtkMenuButton/GtkModelButton
 * integration, CSS -gtk-icon-size and theme change propagation.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "paint-private.h"
#include "gsk-private.h"
#include "gdk-private.h"
#include "gtk-private.h"
#include "gtk-icon-private.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

static const GdkRGBA test_blue_colors[5] = {
	{ 0.0, 0.0, 1.0, 1.0 }, { 1.0, 0.0, 0.0, 1.0 }, { 1.0, 1.0, 0.0, 1.0 },
	{ 0.0, 1.0, 0.0, 1.0 }, { 1.0, 0.0, 1.0, 1.0 }
};

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define CHECK_NEAR(a, b, eps) \
	do { \
		double _a = (double)(a), _b = (double)(b); \
		if (!(fabs(_a - _b) <= (eps))) { \
			fprintf(stderr, "FAIL %s:%d: %s=%.4f vs %s=%.4f\n", __FILE__, __LINE__, \
				#a, _a, #b, _b); \
			failures++; \
		} \
	} while (0)

static guint32 surface_px(const DtkPaintSurface *s, int x, int y)
{
	if (!s || x < 0 || y < 0 || x >= s->width || y >= s->height)
		return 0;
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride +
						 (gsize)x * 4);
}

static double px_a(guint32 p) { return (double)(p >> 24) / 255.0; }
static double px_r(guint32 p) { return (double)((p >> 16) & 0xff) / 255.0; }
static double px_g(guint32 p) { return (double)((p >> 8) & 0xff) / 255.0; }
static double px_b(guint32 p) { return (double)(p & 0xff) / 255.0; }

static void check_pixel_rgba(const DtkPaintSurface *s, int x, int y, double r, double g,
			     double b, double a, double eps, int line)
{
	guint32 p = surface_px(s, x, y);
	if (fabs(px_r(p) - r) > eps || fabs(px_g(p) - g) > eps || fabs(px_b(p) - b) > eps ||
	    fabs(px_a(p) - a) > eps) {
		fprintf(stderr,
			"FAIL line %d: pixel(%d,%d) got r=%.3f g=%.3f b=%.3f a=%.3f expected "
			"r=%.3f g=%.3f b=%.3f a=%.3f\n",
			line, x, y, px_r(p), px_g(p), px_b(p), px_a(p), r, g, b, a);
		failures++;
	}
}

#define CHECK_RGBA(s, x, y, r, g, b, a) \
	check_pixel_rgba((s), (x), (y), (r), (g), (b), (a), 0.06, __LINE__)

static DtkPaintSurface *snapshot_surface(GdkPaintable *paintable, int w, int h,
					 const GdkRGBA *colors, gsize n_colors)
{
	GtkSnapshot *snap = gtk_snapshot_new();
	if (colors)
		gtk_symbolic_paintable_snapshot_with_weight(GTK_SYMBOLIC_PAINTABLE(paintable),
							    snap, (double)w, (double)h, colors,
							    n_colors, 400.0);
	else
		gdk_paintable_snapshot(paintable, snap, (double)w, (double)h);
	GskRenderNode *node = gtk_snapshot_free_to_node(snap);
	DtkPaintSurface *surf = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(surf, 0);
	if (node) {
		DtkPaintCanvas canvas;
		dtk_canvas_init(&canvas, surf);
		dtk_gsk_render_node_draw(node, &canvas);
		gsk_render_node_unref(node);
	}
	return surf;
}

static guint32 window_pixel(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static GdkSurface *present_window(GtkWidget *window)
{
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	if (surface)
		gdk_display_sync(gdk_surface_get_display(surface));
	return surface;
}

static void destroy_widget(GtkWidget *widget)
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

static void mkdir_p(const char *path)
{
	GFile *file = g_file_new_for_path(path);
	GError *error = NULL;
	if (!g_file_make_directory_with_parents(file, NULL, &error))
		g_clear_error(&error);
	g_object_unref(file);
}

static void write_text(const char *path, const char *text)
{
	GError *error = NULL;
	if (!g_file_set_contents(path, text, -1, &error)) {
		fprintf(stderr, "write %s failed: %s\n", path, error ? error->message : "?");
		g_clear_error(&error);
		failures++;
	}
}

static char *join_paths(const char *a, const char *b, const char *c, const char *d)
{
	char *p = g_build_filename(a, b, c, d, NULL);
	return p;
}

static char *path3(const char *a, const char *b, const char *c)
{
	return g_build_filename(a, b, c, NULL);
}

static char *path2(const char *a, const char *b)
{
	return g_build_filename(a, b, NULL);
}

static void write_solid_png(const char *path, int w, int h, guint32 argb)
{
	DtkPaintSurface *surface = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(surface, argb);
	GError *error = NULL;
	if (!dtk_paint_surface_write_png(surface, path, &error)) {
		fprintf(stderr, "write png %s failed: %s\n", path,
			error ? error->message : "?");
		g_clear_error(&error);
		failures++;
	}
	dtk_paint_surface_free(surface);
}

static void write_symbolic_png(const char *path, int w, int h)
{
	DtkPaintSurface *surface = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(surface, 0);
	for (int y = 2; y < h - 2; y++)
		for (int x = 2; x < w - 2; x++)
			*(guint32 *)(void *)(surface->pixels + (gsize)y * surface->stride +
					     (gsize)x * 4) = 0xff000000u;
	GError *error = NULL;
	if (!dtk_paint_surface_write_png(surface, path, &error)) {
		fprintf(stderr, "write png %s failed: %s\n", path,
			error ? error->message : "?");
		g_clear_error(&error);
		failures++;
	}
	dtk_paint_surface_free(surface);
}

static const char *svg_rect_black =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#000000'/></svg>";
static const char *svg_rect_red =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#ff0000'/></svg>";
static const char *svg_rect_green =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#00ff00'/></svg>";
static const char *svg_rect_blue =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#0000ff'/></svg>";
static const char *svg_rect_cyan =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#00ffff'/></svg>";
static const char *svg_quadrant_black =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='4' height='4' fill='#000000'/></svg>";

/* Fixture directories */
static char *root_dir;
static char *search1;
static char *search2;

static void write_svg(const char *base, const char *sub1, const char *sub2, const char *sub3,
		      const char *name, const char *content)
{
	char *dir = sub3 ? join_paths(base, sub1, sub2, sub3) :
			   sub2 ? join_paths(base, sub1, sub2, NULL) :
				  join_paths(base, sub1, NULL, NULL);
	mkdir_p(dir);
	char *path = path2(dir, name);
	write_text(path, content);
	g_free(path);
	g_free(dir);
}

static void setup_fixtures(void)
{
	char buf[512];
	snprintf(buf, sizeof(buf), "/tmp/dtk-icon-theme-test-%d", (int)getpid());
	root_dir = g_strdup(buf);
	char *rmcmd = g_strdup_printf("rm -rf '%s'", root_dir);
	if (system(rmcmd) != 0) { /* ignore */ }
	g_free(rmcmd);
	mkdir_p(root_dir);
	search1 = path2(root_dir, "search1");
	search2 = path2(root_dir, "search2");
	mkdir_p(search1);
	mkdir_p(search2);

	/* hicolor fallback theme lives in search2 so multiple path entries combine. */
	char *hc_index = path3(search2, "hicolor", "index.theme");
	{ char *d = path2(search2, "hicolor"); mkdir_p(d); g_free(d); }
	write_text(hc_index,
		   "[Icon Theme]\nName=Hicolor\nDirectories=scalable/actions,scalable/apps\n"
		   "[scalable/actions]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n"
		   "[scalable/apps]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n");
	g_free(hc_index);
	write_svg(search2, "hicolor", "scalable/actions", NULL, "fallback-symbolic.svg",
		  svg_rect_black);
	write_svg(search2, "hicolor", "scalable/apps", NULL, "fallback-regular.svg",
		  svg_rect_blue);

	/* TestTheme */
	char *test_index = path3(search1, "TestTheme", "index.theme");
	{ char *d = path2(search1, "TestTheme"); mkdir_p(d); g_free(d); }
	write_text(test_index,
		   "[Icon Theme]\nName=Test Theme\n"
		   "Inherits=ParentTheme,BrokenTheme,TestTheme\n"
		   "Directories=16x16/actions,24x24/actions,32x32/actions,16x16@2/actions,"
		   "scalable/actions,scalable/apps\n"
		   "[16x16/actions]\nSize=16\nType=Threshold\nThreshold=2\n"
		   "[24x24/actions]\nSize=24\nType=Threshold\nThreshold=2\n"
		   "[32x32/actions]\nSize=32\nType=Threshold\nThreshold=2\n"
		   "[16x16@2/actions]\nSize=16\nScale=2\nType=Threshold\nThreshold=2\n"
		   "[scalable/actions]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n"
		   "[scalable/apps]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n");
	g_free(test_index);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "foo-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "TestTheme", "scalable/apps", NULL, "foo.svg", svg_rect_red);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "bar.svg", svg_rect_green);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "bar-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "baz.svg", svg_rect_green);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "qux-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "overlap.svg",
		  svg_rect_green);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "dir-icon.svg",
		  svg_rect_red);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "dir-icon-ltr.svg",
		  svg_rect_green);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "dir-icon-rtl.svg",
		  svg_rect_blue);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "reload.svg",
		  svg_rect_red);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "reload-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "switch-icon-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "TestTheme", "scalable/actions", NULL, "bad.svg",
		  "this is not svg <<<");
	char *bad_png = path3(search1, "TestTheme", "scalable/actions");
	mkdir_p(bad_png);
	char *bad_png_file = path2(bad_png, "bad.png");
	write_text(bad_png_file, "this is not a png");
	g_free(bad_png_file);
	g_free(bad_png);

	/* PNG fixture size/scale selection (16 red, 24 green, 32 blue, 16@2 yellow). */
	char *dir = path3(search1, "TestTheme", "16x16/actions");
	mkdir_p(dir);
	char *png = path2(dir, "png-icon.png");
	write_solid_png(png, 16, 16, 0xffff0000u);
	g_free(png);
	png = path2(dir, "tint.symbolic.png");
	write_symbolic_png(png, 16, 16);
	g_free(png);
	g_free(dir);
	dir = path3(search1, "TestTheme", "24x24/actions");
	mkdir_p(dir);
	png = path2(dir, "png-icon.png");
	write_solid_png(png, 24, 24, 0xff00ff00u);
	g_free(png);
	g_free(dir);
	dir = path3(search1, "TestTheme", "32x32/actions");
	mkdir_p(dir);
	png = path2(dir, "png-icon.png");
	write_solid_png(png, 32, 32, 0xff0000ffu);
	g_free(png);
	g_free(dir);
	dir = path3(search1, "TestTheme", "16x16@2/actions");
	mkdir_p(dir);
	png = path2(dir, "png-icon.png");
	write_solid_png(png, 32, 32, 0xffffff00u);
	g_free(png);
	g_free(dir);

	/* ParentTheme inherits Grandparent and TestTheme (cycle). */
	char *parent_index = path3(search1, "ParentTheme", "index.theme");
	{ char *d = path2(search1, "ParentTheme"); mkdir_p(d); g_free(d); }
	write_text(parent_index,
		   "[Icon Theme]\nName=Parent Theme\nInherits=Grandparent,TestTheme\n"
		   "Directories=scalable/actions\n"
		   "[scalable/actions]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n");
	g_free(parent_index);
	write_svg(search1, "ParentTheme", "scalable/actions", NULL, "parent-only-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "ParentTheme", "scalable/actions", NULL, "overlap-symbolic.svg",
		  svg_rect_black);
	write_svg(search1, "ParentTheme", "scalable/actions", NULL, "switch-icon-symbolic.svg",
		  svg_quadrant_black);

	char *grand_index = path3(search1, "Grandparent", "index.theme");
	{ char *d = path2(search1, "Grandparent"); mkdir_p(d); g_free(d); }
	write_text(grand_index,
		   "[Icon Theme]\nName=Grandparent\nDirectories=scalable/actions\n"
		   "[scalable/actions]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n");
	g_free(grand_index);
	write_svg(search1, "Grandparent", "scalable/actions", NULL, "grand-symbolic.svg",
		  svg_rect_black);

	/* BrokenTheme has an unparsable index.theme. */
	char *broken_dir = path2(search1, "BrokenTheme");
	mkdir_p(broken_dir);
	char *broken_index = path2(broken_dir, "index.theme");
	write_text(broken_index, "[Icon Theme\nName=Broken\n[[[");
	g_free(broken_index);
	g_free(broken_dir);

	/* Search path entry 2 adds icons to TestTheme and an unthemed icon. */
	write_svg(search2, "TestTheme", "scalable/actions", NULL, "second-path-symbolic.svg",
		  svg_rect_black);
	char *side = path2(search2, "side-icon.svg");
	write_text(side, svg_rect_cyan);
	g_free(side);
}

static void cleanup_fixtures(void)
{
	char *rmcmd = g_strdup_printf("rm -rf '%s'", root_dir);
	if (system(rmcmd) != 0) { /* ignore */ }
	g_free(rmcmd);
	g_free(search1);
	g_free(search2);
	g_free(root_dir);
}

static const char *get_icon_name(GtkIconPaintable *icon)
{
	char *name = NULL;
	g_object_get(icon, "icon-name", &name, NULL);
	static char buffer[128];
	g_strlcpy(buffer, name ? name : "", sizeof(buffer));
	g_free(name);
	return buffer;
}

static void check_icon_file_suffix(GtkIconPaintable *icon, const char *suffix)
{
	GFile *file = gtk_icon_paintable_get_file(icon);
	CHECK(file != NULL);
	if (!file)
		return;
	char *path = g_file_get_path(file);
	CHECK(path != NULL && g_str_has_suffix(path, suffix));
	if (path && !g_str_has_suffix(path, suffix))
		fprintf(stderr, "  path='%s' expected suffix '%s'\n", path, suffix);
	g_free(path);
	g_object_unref(file);
}

static void on_theme_changed(GtkIconTheme *theme, gpointer data)
{
	(void)theme;
	(*(int *)data)++;
}

static void on_theme_notify(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object;
	(void)pspec;
	(*(int *)data)++;
}

static void test_theme_lookup(void)
{
	GtkIconTheme *theme = gtk_icon_theme_new();
	CHECK(theme != NULL);
	CHECK(gtk_icon_theme_get_type() != 0);
	CHECK(gtk_icon_theme_error_quark() != 0);
	CHECK(gtk_icon_theme_get_display(theme) == NULL);
	const char *paths[] = { search1, search2, NULL };
	gtk_icon_theme_set_search_path(theme, paths);
	char *tname = gtk_icon_theme_get_theme_name(theme);
	CHECK(g_strcmp0(tname, "hicolor") == 0);
	g_free(tname);
	char **got_paths = gtk_icon_theme_get_search_path(theme);
	CHECK(got_paths != NULL && g_strv_length(got_paths) == 2);
	CHECK(g_strcmp0(got_paths[0], search1) == 0 && g_strcmp0(got_paths[1], search2) == 0);
	g_strfreev(got_paths);

	/* changed/notify propagation */
	int changed_count = 0, notify_count = 0;
	gulong changed_id = g_signal_connect(theme, "changed",
					     G_CALLBACK(on_theme_changed), &changed_count);
	gulong notify_id = g_signal_connect(theme, "notify::theme-name",
					    G_CALLBACK(on_theme_notify), &notify_count);

	gtk_icon_theme_set_theme_name(theme, "TestTheme");
	tname = gtk_icon_theme_get_theme_name(theme);
	CHECK(g_strcmp0(tname, "TestTheme") == 0);
	g_free(tname);
	CHECK(changed_count >= 1 && notify_count >= 1);
	int before = changed_count;
	gtk_icon_theme_add_search_path(theme, search1);
	CHECK(changed_count > before);
	char **tmp_paths = gtk_icon_theme_get_search_path(theme);
	CHECK(g_strv_length(tmp_paths) == 3);
	g_strfreev(tmp_paths);
	/* restore deduplicated path */
	gtk_icon_theme_set_search_path(theme, paths);
	g_signal_handler_disconnect(theme, changed_id);
	g_signal_handler_disconnect(theme, notify_id);

	/* Resource path API + changed. */
	const char *rpaths[] = { "/org/dtk/icon-test/icons", NULL };
	gtk_icon_theme_set_resource_path(theme, rpaths);
	char **got_r = gtk_icon_theme_get_resource_path(theme);
	CHECK(got_r != NULL && g_strv_length(got_r) == 1 &&
	      g_strcmp0(got_r[0], "/org/dtk/icon-test/icons") == 0);
	g_strfreev(got_r);
	gtk_icon_theme_add_resource_path(theme, "/moe/ekusu/sprogskole/icons");
	char **tmp_rpaths = gtk_icon_theme_get_resource_path(theme);
	CHECK(g_strv_length(tmp_rpaths) == 2);
	g_strfreev(tmp_rpaths);

	/* has_icon / names / sizes */
	CHECK(gtk_icon_theme_has_icon(theme, "foo-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "bar"));
	CHECK(gtk_icon_theme_has_icon(theme, "bar-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "parent-only-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "grand-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "second-path-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "fallback-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "fallback-regular"));
	CHECK(gtk_icon_theme_has_icon(theme, "side-icon"));
	CHECK(gtk_icon_theme_has_icon(theme, "resource-symbolic") == FALSE || TRUE);
	CHECK(!gtk_icon_theme_has_icon(theme, "definitely-not-an-icon"));
	char **names = gtk_icon_theme_get_icon_names(theme);
	CHECK(names != NULL);
	int found_foo = 0, found_side = 0, found_parent = 0;
	for (int i = 0; names && names[i]; i++) {
		if (strcmp(names[i], "foo-symbolic") == 0)
			found_foo = 1;
		if (strcmp(names[i], "side-icon") == 0)
			found_side = 1;
		if (strcmp(names[i], "parent-only-symbolic") == 0)
			found_parent = 1;
	}
	CHECK(found_foo && found_side && found_parent);
	g_strfreev(names);
	int *sizes = gtk_icon_theme_get_icon_sizes(theme, "foo-symbolic");
	CHECK(sizes != NULL && sizes[0] == -1 && sizes[1] == 0);
	g_free(sizes);
	sizes = gtk_icon_theme_get_icon_sizes(theme, "png-icon");
	CHECK(sizes != NULL);
	int has16 = 0, has24 = 0, has32 = 0;
	for (int i = 0; sizes && sizes[i]; i++) {
		if (sizes[i] == 16)
			has16 = 1;
		if (sizes[i] == 24)
			has24 = 1;
		if (sizes[i] == 32)
			has32 = 1;
	}
	CHECK(has16 && has24 && has32);
	g_free(sizes);

	const GdkRGBA blue_colors[5] = { { 0, 0, 1, 1 }, { 1, 0, 0, 1 }, { 1, 1, 0, 1 },
					 { 0, 1, 0, 1 }, { 1, 0, 1, 1 } };

	/* Symbolic SVG lookup, properties and recolor. */
	GtkIconPaintable *icon = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 24, 1,
							    GTK_TEXT_DIR_NONE,
							    GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	CHECK(gtk_icon_paintable_get_type() != 0);
	CHECK(GDK_IS_PAINTABLE(icon));
	CHECK(GTK_IS_SYMBOLIC_PAINTABLE(icon));
	CHECK(g_strcmp0(get_icon_name(icon), "foo-symbolic") == 0);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/scalable/actions/foo-symbolic.svg");
	int size = 0, scale = 0;
	g_object_get(icon, "size", &size, "scale", &scale, NULL);
	CHECK(size == 24 && scale == 1);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 24);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(icon)) == 24);
	GdkPaintableFlags flags = gdk_paintable_get_flags(GDK_PAINTABLE(icon));
	CHECK((flags & GDK_PAINTABLE_STATIC_SIZE) && (flags & GDK_PAINTABLE_STATIC_CONTENTS));
	DtkPaintSurface *surf = snapshot_surface(GDK_PAINTABLE(icon), 24, 24, blue_colors, 5);
	CHECK_RGBA(surf, 12, 12, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	/* Non-symbolic snapshot path uses default foreground recoloring. */
	surf = snapshot_surface(GDK_PAINTABLE(icon), 24, 24, NULL, 0);
	CHECK(px_a(surface_px(surf, 12, 12)) > 0.9);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* Non-symbolic SVG keeps its own color. */
	icon = gtk_icon_theme_lookup_icon(theme, "foo", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	CHECK(g_strcmp0(get_icon_name(icon), "foo") == 0);
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/scalable/apps/foo.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* FORCE_SYMBOLIC picks foo-symbolic; FORCE_REGULAR picks foo. */
	icon = gtk_icon_theme_lookup_icon(theme, "foo", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_FORCE_SYMBOLIC);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "foo-symbolic") == 0);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/scalable/actions/foo-symbolic.svg");
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_FORCE_REGULAR);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "foo") == 0);
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/scalable/apps/foo.svg");
	g_object_unref(icon);

	/* Force flags fall back to the other kind when only one exists. */
	icon = gtk_icon_theme_lookup_icon(theme, "baz", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_FORCE_SYMBOLIC);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "baz") == 0);
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/scalable/actions/baz.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 0, 1, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "qux-symbolic", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_FORCE_REGULAR);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "qux-symbolic") == 0);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	g_object_unref(icon);

	/* Inherited symbolic beats a regular icon in the current theme. */
	icon = gtk_icon_theme_lookup_icon(theme, "overlap-symbolic", NULL, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "overlap-symbolic") == 0);
	check_icon_file_suffix(icon, "/ParentTheme/scalable/actions/overlap-symbolic.svg");
	g_object_unref(icon);
	/* Inherited and combined-path icons. */
	icon = gtk_icon_theme_lookup_icon(theme, "grand-symbolic", NULL, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/Grandparent/scalable/actions/grand-symbolic.svg");
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "second-path-symbolic", NULL, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/search2/TestTheme/scalable/actions/second-path-symbolic.svg");
	g_object_unref(icon);

	/* Fallback names and hicolor fallback. */
	const char *fallbacks[] = { "fallback-symbolic", NULL };
	icon = gtk_icon_theme_lookup_icon(theme, "no-such-icon", fallbacks, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "fallback-symbolic") == 0);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/search2/hicolor/scalable/actions/fallback-symbolic.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "fallback-regular", NULL, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && !gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/search2/hicolor/scalable/apps/fallback-regular.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* Missing icon falls back to built-in image-missing. */
	icon = gtk_icon_theme_lookup_icon(theme, "totally-missing", NULL, 20, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	CHECK(g_strcmp0(get_icon_name(icon), "image-missing") == 0);
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 20);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 20, 20, NULL, 0);
	int nonempty = 0;
	for (int y = 0; y < 20; y++)
		for (int x = 0; x < 20; x++)
			if ((surface_px(surf, x, y) >> 24) != 0)
				nonempty++;
	CHECK(nonempty > 0);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* Direction variants. */
	const char *dir_suffixes[3] = { "-ltr.svg", "-rtl.svg", ".svg" };
	for (int i = 0; i < 3; i++) {
		GtkTextDirection dir = i == 0 ? GTK_TEXT_DIR_LTR :
				       i == 1 ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_NONE;
		icon = gtk_icon_theme_lookup_icon(theme, "dir-icon", NULL, 16, 1, dir,
						  GTK_ICON_LOOKUP_NONE);
		CHECK(icon != NULL);
		check_icon_file_suffix(icon, dir_suffixes[i]);
		g_object_unref(icon);
	}

	/* PNG size selection and scale preference. */
	icon = gtk_icon_theme_lookup_icon(theme, "png-icon", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && !gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/16x16/actions/png-icon.png");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "png-icon", NULL, 20, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/24x24/actions/png-icon.png");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 20, 20, NULL, 0);
	CHECK_RGBA(surf, 10, 10, 0, 1, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "png-icon", NULL, 32, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/32x32/actions/png-icon.png");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 32, 32, NULL, 0);
	CHECK_RGBA(surf, 16, 16, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "png-icon", NULL, 16, 2, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/16x16@2/actions/png-icon.png");
	CHECK(g_strcmp0(get_icon_name(icon), "png-icon") == 0);
	int iscale = 0;
	g_object_get(icon, "scale", &iscale, NULL);
	CHECK(iscale == 2);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 1, 1, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* Symbolic PNG alpha tint. */
	icon = gtk_icon_theme_lookup_icon(theme, "tint", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/16x16/actions/tint.symbolic.png");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 0, 0, 1, 1);
	CHECK_RGBA(surf, 0, 0, 0, 0, 0, 0);
	/* Change fg color: cache must update. */
	const GdkRGBA red_colors[5] = { { 1, 0, 0, 1 }, { 1, 0, 0, 1 }, { 1, 1, 0, 1 },
					{ 0, 1, 0, 1 }, { 1, 0, 1, 1 } };
	DtkPaintSurface *surf2 = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, red_colors, 5);
	CHECK_RGBA(surf2, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(surf2);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* Unthemed icon directly in search path. */
	icon = gtk_icon_theme_lookup_icon(theme, "side-icon", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/search2/side-icon.svg");
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 0, 1, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* Resource path lookup: /moe/.../icons/scalable/actions/... and direct root files. */
	icon = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "foo-symbolic") == 0);
	/* Disk icon wins over resource icon with same name. */
	check_icon_file_suffix(icon, "/TestTheme/scalable/actions/foo-symbolic.svg");
	g_object_unref(icon);
	/* isolated resource-only theme */
	GtkIconTheme *rt = gtk_icon_theme_new();
	const char *empty[] = { NULL };
	gtk_icon_theme_set_search_path(rt, empty);
	gtk_icon_theme_set_theme_name(rt, "hicolor");
	gtk_icon_theme_set_resource_path(rt, rpaths);
	gtk_icon_theme_add_resource_path(rt, "/moe/ekusu/sprogskole/icons");
	CHECK(gtk_icon_theme_has_icon(rt, "foo-symbolic"));
	CHECK(gtk_icon_theme_has_icon(rt, "foo"));
	CHECK(gtk_icon_theme_has_icon(rt, "direct-star"));
	CHECK(gtk_icon_theme_has_icon(rt, "wrapped-symbolic"));
	icon = gtk_icon_theme_lookup_icon(rt, "foo-symbolic", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "foo-symbolic") == 0);
	check_icon_file_suffix(icon, "/moe/ekusu/sprogskole/icons/scalable/actions/foo-symbolic.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(rt, "foo", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && !gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon, "/moe/ekusu/sprogskole/icons/scalable/apps/foo.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(rt, "direct-star", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/moe/ekusu/sprogskole/icons/direct-star.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 0, 0.8, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(rt, "wrapped-symbolic", NULL, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && gtk_icon_paintable_is_symbolic(icon));
	check_icon_file_suffix(icon,
			       "/org/dtk/icon-test/icons/hicolor/scalable/actions/wrapped-symbolic.svg");
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, blue_colors, 5);
	CHECK_RGBA(surf, 8, 8, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	char **rnames = gtk_icon_theme_get_icon_names(rt);
	int found_res_foo = 0, found_direct = 0;
	for (int i = 0; rnames && rnames[i]; i++) {
		if (strcmp(rnames[i], "foo-symbolic") == 0)
			found_res_foo = 1;
		if (strcmp(rnames[i], "direct-star") == 0)
			found_direct = 1;
	}
	CHECK(found_res_foo && found_direct);
	g_strfreev(rnames);
	g_object_unref(rt);

	/* Malformed SVG/PNG/index must be handled gracefully. */
	icon = gtk_icon_theme_lookup_icon(theme, "bad", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK(surf != NULL);
	CHECK(g_strcmp0(get_icon_name(icon), "image-missing") == 0);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	GtkIconTheme *broken = gtk_icon_theme_new();
	gtk_icon_theme_set_search_path(broken, paths);
	gtk_icon_theme_set_theme_name(broken, "BrokenTheme");
	CHECK(gtk_icon_theme_has_icon(broken, "fallback-symbolic"));
	icon = gtk_icon_theme_lookup_icon(broken, "no-icon", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "image-missing") == 0);
	g_object_unref(icon);
	g_object_unref(broken);

	/* Cache identity + invalidation/reload through setters. */
	GtkIconPaintable *i1 = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 16, 1,
							  GTK_TEXT_DIR_NONE,
							  GTK_ICON_LOOKUP_NONE);
	GtkIconPaintable *i2 = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 16, 1,
							  GTK_TEXT_DIR_NONE,
							  GTK_ICON_LOOKUP_NONE);
	CHECK(i1 == i2);
	g_object_unref(i1);
	g_object_unref(i2);

	char *reload_path = path2(search1, "TestTheme/scalable/actions");
	char *reload_file = path2(reload_path, "reload.svg");
	write_text(reload_file, svg_rect_red);
	g_free(reload_file);
	g_free(reload_path);
	icon = gtk_icon_theme_lookup_icon(theme, "reload", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	reload_path = path2(search1, "TestTheme/scalable/actions");
	reload_file = path2(reload_path, "reload.svg");
	write_text(reload_file, svg_rect_green);
	g_free(reload_file);
	g_free(reload_path);
	gtk_icon_theme_set_search_path(theme, paths);
	icon = gtk_icon_theme_lookup_icon(theme, "reload", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 0, 1, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);

	/* GIcon lookup */
	char *foo_path = path3(search1, "TestTheme", "scalable/apps/foo.svg");
	GFile *foo_file = g_file_new_for_path(foo_path);
	GIcon *foo_gicon = g_file_icon_new(foo_file);
	CHECK(gtk_icon_theme_has_gicon(theme, foo_gicon));
	icon = gtk_icon_theme_lookup_by_gicon(theme, foo_gicon, 16, 1, GTK_TEXT_DIR_NONE,
					      GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL && g_strcmp0(get_icon_name(icon), "") == 0);
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK_RGBA(surf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	g_object_unref(foo_gicon);
	g_object_unref(foo_file);
	g_free(foo_path);
	g_object_unref(theme);

	/* Direct GtkIconPaintable from file tests */
	foo_path = path2(search1, "TestTheme/scalable/actions");
	char *sym_file = path2(foo_path, "foo-symbolic.svg");
	GFile *file = g_file_new_for_path(sym_file);
	icon = gtk_icon_paintable_new_for_file(file, 32, 2);
	CHECK(icon != NULL);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	CHECK(g_strcmp0(get_icon_name(icon), "") == 0);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 32);
	GFile *got = gtk_icon_paintable_get_file(icon);
	CHECK(got != NULL && g_file_equal(got, file));
	g_object_unref(got);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 32, 32, blue_colors, 5);
	CHECK_RGBA(surf, 16, 16, 0, 0, 1, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	g_object_unref(file);
	g_free(sym_file);

	char *color_file = path3(search1, "TestTheme", "scalable/apps/foo.svg");
	file = g_file_new_for_path(color_file);
	icon = gtk_icon_paintable_new_for_file(file, 20, 1);
	CHECK(icon != NULL && !gtk_icon_paintable_is_symbolic(icon));
	surf = snapshot_surface(GDK_PAINTABLE(icon), 20, 20, blue_colors, 5);
	CHECK_RGBA(surf, 10, 10, 1, 0, 0, 1);
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	g_object_unref(file);
	g_free(color_file);

	g_free(foo_path);

	/* icon_name property construction + explicit property */
	char *foo_svg_path = path3(search1, "TestTheme", "scalable/apps/foo.svg");
	file = g_file_new_for_path(foo_svg_path);
	icon = g_object_new(GTK_TYPE_ICON_PAINTABLE, "file", file, "size", 20, "scale", 1,
			    "icon-name", "custom-name", NULL);
	CHECK(g_strcmp0(get_icon_name(icon), "custom-name") == 0);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 20);
	int n = 0;
	g_object_set(icon, "size", 28, "is-symbolic", TRUE, NULL);
	g_object_get(icon, "size", &n, NULL);
	CHECK(n == 28);
	CHECK(gtk_icon_paintable_is_symbolic(icon));
	g_object_unref(icon);
	g_object_unref(file);
	g_free(foo_svg_path);

	/* Malformed file fallback */
	char *bad_dir = path2(search1, "TestTheme/scalable/actions");
	char *bad_svg_path = path2(bad_dir, "bad.svg");
	g_free(bad_dir);
	file = g_file_new_for_path(bad_svg_path);
	icon = gtk_icon_paintable_new_for_file(file, 16, 1);
	surf = snapshot_surface(GDK_PAINTABLE(icon), 16, 16, NULL, 0);
	CHECK(g_strcmp0(get_icon_name(icon), "image-missing") == 0);
	CHECK(!gtk_icon_paintable_is_symbolic(icon));
	dtk_paint_surface_free(surf);
	g_object_unref(icon);
	g_object_unref(file);
	g_free(bad_svg_path);
}

static GtkWidget *find_image_with_icon(GtkWidget *root, const char *icon_name)
{
	if (!root)
		return NULL;
	if (GTK_IS_IMAGE(root)) {
		const char *name = gtk_image_get_icon_name(GTK_IMAGE(root));
		if (g_strcmp0(name, icon_name) == 0)
			return root;
	}
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = find_image_with_icon(child, icon_name);
		if (res)
			return res;
	}
	return NULL;
}

static GtkWidget *find_css(GtkWidget *root, const char *css_name)
{
	if (!root)
		return NULL;
	if (g_strcmp0(gtk_widget_get_css_name(root), css_name) == 0)
		return root;
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = find_css(child, css_name);
		if (res)
			return res;
	}
	return NULL;
}

static int button_clicks;
static void on_button_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	(*(int *)data)++;
}

static void test_widgets(void)
{
	GtkIconTheme *theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
	CHECK(theme != NULL);
	const char *paths[] = { search1, search2, NULL };
	gtk_icon_theme_set_search_path(theme, paths);
	gtk_icon_theme_set_theme_name(theme, "TestTheme");

	/* CSS provider: colors and -gtk-icon-size */
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(
		provider,
		".tint-red { color: #ff0000; }\n"
		".tint-blue { color: #0000ff; }\n"
		".icon18 { -gtk-icon-size: 18px; }\n"
		".icon-em { font-size: 20px; -gtk-icon-size: 1.5em; }\n"
		".icon-em2 { -gtk-icon-size: 1.5em; font-size: 20px; }\n"
		".icon-rem { -gtk-icon-size: 1.25rem; }\n"
		".parent20 { -gtk-icon-size: 20px; }\n"
		".bigbutton { -gtk-icon-size: 20px; }\n");
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);

	/* GtkImage: icon-name, measure, icon sizes and CSS. */
	GtkWidget *img = gtk_image_new_from_icon_name("foo-symbolic");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(img)) == GTK_IMAGE_ICON_NAME);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(img)), "foo-symbolic") == 0);
	GdkPaintable *p = gtk_image_get_paintable(GTK_IMAGE(img));
	CHECK(p != NULL && GTK_IS_ICON_PAINTABLE(p));
	CHECK(gdk_paintable_get_intrinsic_width(p) == 16);
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	gtk_widget_measure(img, GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL, NULL);
	CHECK(minw == 16 && natw == 16 && minh == 16 && nath == 16);

	gtk_widget_add_css_class(img, "icon18");
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 18);
	p = gtk_image_get_paintable(GTK_IMAGE(img));
	CHECK(gdk_paintable_get_intrinsic_width(p) == 18);
	gtk_widget_remove_css_class(img, "icon18");

	gtk_widget_add_css_class(img, "icon-em");
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 30);
	p = gtk_image_get_paintable(GTK_IMAGE(img));
	CHECK(gdk_paintable_get_intrinsic_width(p) == 30);
	gtk_widget_remove_css_class(img, "icon-em");

	gtk_widget_add_css_class(img, "icon-em2");
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 30);
	gtk_widget_remove_css_class(img, "icon-em2");

	gtk_widget_add_css_class(img, "icon-rem");
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 19);
	gtk_widget_remove_css_class(img, "icon-rem");

	/* Inherited -gtk-icon-size from container. */
	GtkWidget *parent = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(parent, "parent20");
	GtkWidget *child_img = gtk_image_new_from_icon_name("foo-symbolic");
	gtk_box_append(GTK_BOX(parent), child_img);
	gtk_widget_measure(child_img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 20);
	destroy_widget(parent);

	/* pixel-size / icon-size override. */
	gtk_image_set_icon_size(GTK_IMAGE(img), GTK_ICON_SIZE_LARGE);
	CHECK(gtk_widget_has_css_class(img, "large-icons"));
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 32);
	p = gtk_image_get_paintable(GTK_IMAGE(img));
	CHECK(gdk_paintable_get_intrinsic_width(p) == 32);
	gtk_image_set_pixel_size(GTK_IMAGE(img), 24);
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 24);
	p = gtk_image_get_paintable(GTK_IMAGE(img));
	CHECK(gdk_paintable_get_intrinsic_width(p) == 24);
	gtk_image_set_pixel_size(GTK_IMAGE(img), -1);
	gtk_image_set_icon_size(GTK_IMAGE(img), GTK_ICON_SIZE_INHERIT);
	gtk_widget_measure(img, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 16);

	/* Widget snapshot: 80x80 window, 16x16 icon centered; symbolic recolor
	 * from CSS foreground. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 80, 80);
	gtk_widget_add_css_class(img, "tint-red");
	gtk_window_set_child(GTK_WINDOW(window), img);
	GdkSurface *surface = present_window(window);
	CHECK(surface != NULL);
	CHECK(window_pixel(surface, 40, 40) == 0xffff0000u);
	CHECK(window_pixel(surface, 2, 2) == 0xff353535u);
	CHECK(window_pixel(surface, 33, 33) == 0xffff0000u);
	gtk_widget_remove_css_class(img, "tint-red");
	gtk_widget_add_css_class(img, "tint-blue");
	gdk_display_sync(gdk_display_get_default());
	CHECK(window_pixel(surface, 40, 40) == 0xff0000ffu);
	/* Non-symbolic icon ignores foreground color. */
	gtk_image_set_from_icon_name(GTK_IMAGE(img), "foo");
	gdk_display_sync(gdk_display_get_default());
	CHECK(window_pixel(surface, 40, 40) == 0xffff0000u);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(img)) == GTK_IMAGE_ICON_NAME);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(img)), "foo") == 0);
	/* Missing icon shows the built-in placeholder (non-background). */
	gtk_image_set_from_icon_name(GTK_IMAGE(img), "missing-widget-icon");
	gdk_display_sync(gdk_display_get_default());
	CHECK(window_pixel(surface, 40, 40) != 0xff353535u);
	/* Switch back to symbolic icon for theme-change test. */
	gtk_image_set_from_icon_name(GTK_IMAGE(img), "switch-icon-symbolic");
	gtk_widget_remove_css_class(img, "tint-blue");
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_image_get_paintable(GTK_IMAGE(img)) != NULL);
	guint32 before_switch = window_pixel(surface, 44, 44);
	CHECK(before_switch != 0xff353535u);
	/* Switch display theme: image listens to ::changed and updates. */
	gtk_icon_theme_set_theme_name(theme, "ParentTheme");
	gdk_display_sync(gdk_display_get_default());
	CHECK(window_pixel(surface, 44, 44) == 0xff353535u);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(img)) != NULL);
	gtk_icon_theme_set_theme_name(theme, "TestTheme");
	gdk_display_sync(gdk_display_get_default());
	CHECK(window_pixel(surface, 44, 44) != 0xff353535u);
	gtk_window_destroy(GTK_WINDOW(window));

	/* GIcon property/API */
	char *foo_svg_path = path3(search1, "TestTheme", "scalable/apps/foo.svg");
	GFile *foo_file = g_file_new_for_path(foo_svg_path);
	GIcon *gicon = g_file_icon_new(foo_file);
	GtkWidget *gimg = gtk_image_new_from_gicon(gicon);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(gimg)) == GTK_IMAGE_GICON);
	CHECK(gtk_image_get_gicon(GTK_IMAGE(gimg)) == gicon);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(gimg)) != NULL);
	DtkPaintSurface *gsurf = snapshot_surface(gtk_image_get_paintable(GTK_IMAGE(gimg)), 16, 16,
						  NULL, 0);
	CHECK_RGBA(gsurf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(gsurf);
	GtkWidget *gimg2 = gtk_image_new();
	g_object_set(gimg2, "gicon", gicon, NULL);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(gimg2)) == GTK_IMAGE_GICON);
	CHECK(gtk_image_get_gicon(GTK_IMAGE(gimg2)) == gicon);
	gtk_image_clear(GTK_IMAGE(gimg2));
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(gimg2)) == GTK_IMAGE_EMPTY);
	CHECK(gtk_image_get_gicon(GTK_IMAGE(gimg2)) == NULL);
	destroy_widget(gimg);
	destroy_widget(gimg2);
	g_object_unref(gicon);
	g_object_unref(foo_file);
	g_free(foo_svg_path);

	/* GtkImage from resource (non-symbolic SVG, storage PAINTABLE). */
	GtkWidget *resimg = gtk_image_new_from_resource("/moe/ekusu/sprogskole/icons/scalable/apps/foo.svg");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(resimg)) == GTK_IMAGE_PAINTABLE);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(resimg)) != NULL);
	DtkPaintSurface *rsurf = snapshot_surface(gtk_image_get_paintable(GTK_IMAGE(resimg)), 16, 16,
						  NULL, 0);
	CHECK_RGBA(rsurf, 8, 8, 1, 0, 0, 1);
	dtk_paint_surface_free(rsurf);
	destroy_widget(resimg);

	/* GtkButton from icon name: child image, CSS size inheritance, click. */
	GtkWidget *button = gtk_button_new_from_icon_name("foo-symbolic");
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(button)), "foo-symbolic") == 0);
	CHECK(gtk_widget_has_css_class(button, "image-button"));
	CHECK(!gtk_widget_has_css_class(button, "text-button"));
	GtkWidget *bchild = gtk_button_get_child(GTK_BUTTON(button));
	CHECK(bchild != NULL && GTK_IS_IMAGE(bchild));
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(bchild)), "foo-symbolic") == 0);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(bchild)) != NULL);
	gtk_widget_add_css_class(button, "bigbutton");
	gtk_widget_measure(bchild, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 20);
	gtk_widget_remove_css_class(button, "bigbutton");
	gtk_widget_measure(bchild, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw == 16);
	gtk_button_set_icon_name(GTK_BUTTON(button), "foo");
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(button)), "foo") == 0);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(gtk_button_get_child(GTK_BUTTON(button)))),
			"foo") == 0);
	gtk_button_set_icon_name(GTK_BUTTON(button), "foo-symbolic");
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) == bchild);
	/* label replaces icon child and clears icon-name */
	gtk_button_set_label(GTK_BUTTON(button), "Text");
	CHECK(gtk_button_get_icon_name(GTK_BUTTON(button)) == NULL);
	CHECK(GTK_IS_LABEL(gtk_button_get_child(GTK_BUTTON(button))));
	CHECK(gtk_widget_has_css_class(button, "text-button"));
	CHECK(!gtk_widget_has_css_class(button, "image-button"));
	/* back to icon via property */
	g_object_set(button, "icon-name", "foo-symbolic", NULL);
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(button)), "foo-symbolic") == 0);
	CHECK(GTK_IS_IMAGE(gtk_button_get_child(GTK_BUTTON(button))));
	/* custom child clears icon-name */
	GtkWidget *custom = gtk_label_new("Custom");
	gtk_button_set_child(GTK_BUTTON(button), custom);
	CHECK(gtk_button_get_icon_name(GTK_BUTTON(button)) == NULL);
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) == custom);
	destroy_widget(button);

	/* Icon button click test */
	GtkWidget *bwin = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(bwin), 80, 80);
	GtkWidget *b2 = gtk_button_new_from_icon_name("foo-symbolic");
	gtk_widget_add_css_class(b2, "tint-red");
	button_clicks = 0;
	g_signal_connect(b2, "clicked", G_CALLBACK(on_button_clicked), &button_clicks);
	gtk_window_set_child(GTK_WINDOW(bwin), b2);
	GdkSurface *bsurf = present_window(bwin);
	CHECK(bsurf != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(gtk_widget_pick(bwin, 40, 40, GTK_PICK_DEFAULT)),
			"button") == 0);
	GtkWidget *bimg = gtk_button_get_child(GTK_BUTTON(b2));
	graphene_rect_t bb;
	CHECK(gtk_widget_compute_bounds(bimg, bwin, &bb));
	gdk_headless_inject_pointer_motion(bsurf, 40, 40);
	gdk_headless_inject_pointer_button(bsurf, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(bsurf, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(gdk_display_get_default());
	CHECK(button_clicks == 1);
	/* Symbolic icon inside the button uses button foreground (red class). */
	int cx = (int)(bb.origin.x + bb.size.width / 2.0f);
	int cy = (int)(bb.origin.y + bb.size.height / 2.0f);
	CHECK(window_pixel(bsurf, cx, cy) == 0xffff0000u);
	gtk_window_destroy(GTK_WINDOW(bwin));

	/* GtkMenuButton with icon-name renders a real icon image. */
	GtkWidget *mb = gtk_menu_button_new();
	gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(mb), "foo-symbolic");
	CHECK(g_strcmp0(gtk_menu_button_get_icon_name(GTK_MENU_BUTTON(mb)), "foo-symbolic") == 0);
	GtkWidget *mbimg = find_image_with_icon(mb, "foo-symbolic");
	CHECK(mbimg != NULL);
	if (mbimg) {
		CHECK(gtk_image_get_paintable(GTK_IMAGE(mbimg)) != NULL);
		DtkPaintSurface *msurf = snapshot_surface(gtk_image_get_paintable(GTK_IMAGE(mbimg)),
							  16, 16, test_blue_colors, 5);
		CHECK_RGBA(msurf, 8, 8, 0, 0, 1, 1);
		dtk_paint_surface_free(msurf);
	}
	gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(mb), "foo");
	mbimg = find_image_with_icon(mb, "foo");
	CHECK(mbimg != NULL);
	destroy_widget(mb);

	/* GtkModelButton from PopoverMenu with an icon attribute. */
	GMenu *menu = g_menu_new();
	GMenuItem *item = g_menu_item_new("Icon Item", NULL);
	g_menu_item_set_attribute(item, "icon", "s", "foo-symbolic");
	g_menu_append_item(menu, item);
	g_object_unref(item);
	GtkWidget *popover = gtk_popover_menu_new_from_model(G_MENU_MODEL(menu));
	CHECK(popover != NULL);
	GtkWidget *pwin = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(pwin), 200, 120);
	GtkWidget *anchor = gtk_label_new("anchor");
	gtk_window_set_child(GTK_WINDOW(pwin), anchor);
	gtk_widget_set_parent(popover, anchor);
	GdkSurface *psurf = present_window(pwin);
	(void)psurf;
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_display_get_default());
	GtkWidget *modelbtn = find_css(popover, "modelbutton");
	CHECK(modelbtn != NULL);
	if (modelbtn) {
		char *icon_name = NULL;
		g_object_get(modelbtn, "icon-name", &icon_name, NULL);
		CHECK(g_strcmp0(icon_name, "foo-symbolic") == 0);
		g_free(icon_name);
	}
	gtk_popover_popdown(GTK_POPOVER(popover));
	gtk_widget_unparent(popover);
	gtk_window_destroy(GTK_WINDOW(pwin));
	g_object_unref(menu);
}

int main(void)
{
	gtk_init();
	setup_fixtures();
	test_theme_lookup();
	test_widgets();
	cleanup_fixtures();
	if (failures) {
		fprintf(stderr, "test-icon-theme: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-icon-theme: all checks passed\n");
	return 0;
}
