/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility probe for the native GTK 4.24 SVG APIs:
 * GtkSvg, GtkSvgWidget, GtkSymbolicPaintable, GtkSvgError/Location and the
 * gpa state/style properties. Compiled and run unchanged against DTK
 * libgtk-4 (headless) and upstream GTK 4.24 (skips with 77 without display).
 */
#include <gtk/gtk.h>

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

typedef struct {
	int svg_errors;
	int widget_errors;
	int last_code;
	int have_meta;
} Capture;

static void on_svg_error(GtkSvg *svg, const GError *error, gpointer data)
{
	(void)svg;
	Capture *c = data;
	c->svg_errors++;
	if (error) {
		c->last_code = error->code;
		const char *el = gtk_svg_error_get_element(error);
		const char *attr = gtk_svg_error_get_attribute(error);
		const char *input = gtk_svg_error_get_input(error);
		const GtkSvgLocation *start = gtk_svg_error_get_start(error);
		const GtkSvgLocation *end = gtk_svg_error_get_end(error);
		if (el || attr || input || (start && end))
			c->have_meta = 1;
		if (start)
			(void)start->bytes, (void)start->lines, (void)start->line_chars;
	}
}

static void on_widget_error(GtkSvgWidget *widget, const GError *error, gpointer data)
{
	(void)widget;
	Capture *c = data;
	c->widget_errors++;
	if (error)
		c->last_code = error->code;
}

static GBytes *lit(const char *s)
{
	return g_bytes_new_static(s, strlen(s));
}

int main(void)
{
#ifdef DTK_SVG_COMPAT_DTK
	gtk_init();
#else
	if (!gtk_init_check()) {
		printf("compat-svg: no display, skipping\n");
		return 77;
	}
#endif
	CHECK(gtk_svg_get_type() != 0);
	CHECK(gtk_svg_widget_get_type() != 0);
	CHECK(gtk_symbolic_paintable_get_type() != 0);
	CHECK(gtk_svg_features_get_type() != 0);
	CHECK(gtk_svg_error_get_type() != 0);
	CHECK(gtk_svg_error_quark() != 0);

	const char *markup =
		"<svg width='40' height='20' viewBox='0 0 40 20' "
		"gpa:version='1' gpa:state-names='one two' gpa:state='0' "
		"xmlns:gpa='https://www.gtk.org/grappa'>"
		"<rect width='40' height='20' fill='red' gpa:states='one'/>"
		"<rect width='20' height='20' fill='SymbolicForeground' gpa:states='two'/></svg>";
	GBytes *bytes = lit(markup);
	Capture cap = { 0 };
	GtkSvg *svg = gtk_svg_new();
	CHECK(GDK_IS_PAINTABLE(svg));
	CHECK(GTK_IS_SYMBOLIC_PAINTABLE(svg));
	g_signal_connect(svg, "error", G_CALLBACK(on_svg_error), &cap);
	gtk_svg_load_from_bytes(svg, bytes);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(svg)) == 40);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(svg)) == 20);
	CHECK(gtk_svg_get_state(svg) == 0);
	gtk_svg_set_state(svg, 1);
	CHECK(gtk_svg_get_state(svg) == 1);
	unsigned int n_names = 0;
	const char **names = gtk_svg_get_state_names(svg, &n_names);
	CHECK(names != NULL && n_names == 2);
	CHECK(names && strcmp(names[0], "one") == 0);
	CHECK(names && strcmp(names[1], "two") == 0);

	CHECK(gtk_svg_get_weight(svg) == -1.0);
	gtk_svg_set_weight(svg, 600.0);
	CHECK(gtk_svg_get_weight(svg) == 600.0);
	CHECK(gtk_svg_get_overflow(svg) == GTK_OVERFLOW_HIDDEN);
	gtk_svg_set_overflow(svg, GTK_OVERFLOW_VISIBLE);
	CHECK(gtk_svg_get_overflow(svg) == GTK_OVERFLOW_VISIBLE);
	CHECK(gtk_svg_get_features(svg) == GTK_SVG_DEFAULT_FEATURES);
	gtk_svg_set_features(svg, GTK_SVG_DEFAULT_FEATURES & ~GTK_SVG_TRADITIONAL_SYMBOLIC);
	CHECK(gtk_svg_get_features(svg) ==
	      (GTK_SVG_DEFAULT_FEATURES & ~GTK_SVG_TRADITIONAL_SYMBOLIC));

	GBytes *css = lit("rect { fill: green; }");
	gtk_svg_set_stylesheet(svg, css);
	CHECK(gtk_svg_get_stylesheet(svg) == css);
	gtk_svg_set_settings(svg, NULL);
	gtk_svg_set_frame_clock(svg, NULL);
	gtk_svg_play(svg);
	gtk_svg_pause(svg);

	GBytes *ser = gtk_svg_serialize(svg);
	CHECK(ser != NULL);
	if (ser) {
		gsize len = 0;
		g_bytes_get_data(ser, &len);
		CHECK(len > 0);
		g_bytes_unref(ser);
	}

	/* Properties */
	unsigned int st = 99;
	double wt = 0;
	int ov = -1;
	g_object_get(svg, "state", &st, "weight", &wt, "overflow", &ov, NULL);
	CHECK(st == 1);
	CHECK(wt == 600.0);
	CHECK(ov == (int)GTK_OVERFLOW_VISIBLE);
	g_object_set(svg, "state", 0u, NULL);
	CHECK(gtk_svg_get_state(svg) == 0);

	/* Paintable / symbolic snapshot calls compile and do not crash. */
	GtkSnapshot *snap = gtk_snapshot_new();
	GdkRGBA colors[5] = {
		{ 1, 1, 1, 1 }, { 1, 0, 0, 1 }, { 1, 1, 0, 1 }, { 0, 1, 0, 1 }, { 0, 0, 1, 1 },
	};
	gdk_paintable_snapshot(GDK_PAINTABLE(svg), snap, 40.0, 20.0);
	GskRenderNode *node = gtk_snapshot_free_to_node(snap);
	if (node)
		gsk_render_node_unref(node);
	snap = gtk_snapshot_new();
	gtk_symbolic_paintable_snapshot_symbolic(GTK_SYMBOLIC_PAINTABLE(svg), snap, 40.0, 20.0,
						 colors, 4);
	node = gtk_snapshot_free_to_node(snap);
	if (node)
		gsk_render_node_unref(node);
	snap = gtk_snapshot_new();
	gtk_symbolic_paintable_snapshot_with_weight(GTK_SYMBOLIC_PAINTABLE(svg), snap, 40.0,
						    20.0, colors, 5, 700.0);
	node = gtk_snapshot_free_to_node(snap);
	if (node)
		gsk_render_node_unref(node);

	/* Parse error reporting */
	GBytes *bad = lit("<svg width='10' height='10'><rect></svg>");
	gtk_svg_load_from_bytes(svg, bad);
	CHECK(cap.svg_errors > 0);
	CHECK(cap.have_meta != 0);
	CHECK(cap.last_code == GTK_SVG_ERROR_INVALID_SYNTAX);

	/* Resource-like reload with new document and invalid syntax diagnostics */
	GtkSvg *svg2 = gtk_svg_new_from_bytes(bytes);
	CHECK(svg2 != NULL && GDK_IS_PAINTABLE(svg2));
	if (svg2)
		g_object_unref(svg2);
	g_object_unref(svg);

	/* GtkSvgWidget */
	Capture wcap = { 0 };
	GtkSvgWidget *widget = gtk_svg_widget_new();
	CHECK(GTK_IS_SVG_WIDGET(widget));
	CHECK(GTK_IS_WIDGET(widget));
	g_signal_connect(widget, "error", G_CALLBACK(on_widget_error), &wcap);
	gtk_svg_widget_set_stylesheet(widget, css);
	CHECK(gtk_svg_widget_get_stylesheet(widget) == css);
	gtk_svg_widget_load_from_bytes(widget, bytes);
	CHECK(gtk_svg_widget_get_state(widget) == 0);
	gtk_svg_widget_set_state(widget, 1);
	CHECK(gtk_svg_widget_get_state(widget) == 1);
	gtk_svg_widget_load_from_bytes(widget, bad);
	g_bytes_unref(bad);
	CHECK(wcap.widget_errors > 0);
	GtkSvg *inner = NULL;
	g_object_get(widget, "svg", &inner, NULL);
	CHECK(inner != NULL && GTK_IS_SVG(inner));
	if (inner)
		g_object_unref(inner);

	/* Put the widget in a window and drive a frame if a real display works. */
	GtkWidget *window = gtk_window_new();
	CHECK(window != NULL);
	gtk_window_set_default_size(GTK_WINDOW(window), 80, 40);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(widget));
	gtk_svg_widget_load_from_bytes(widget, bytes);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	if (surface) {
		GdkDisplay *display = gdk_surface_get_display(surface);
		gdk_display_sync(display);
	}
	gtk_window_destroy(GTK_WINDOW(window));
	g_bytes_unref(bytes);
	g_bytes_unref(css);
	if (failures) {
		fprintf(stderr, "%d compat-svg failure(s)\n", failures);
		return 1;
	}
	printf("compat-svg passed\n");
	return 0;
}
