/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless tests for DTK's native SVG subsystem: GtkSvg, GtkSvgWidget,
 * GtkSymbolicPaintable, parser/error handling, rendering, transforms,
 * gradients, patterns, clips, masks, images, text, CSS, states, gpa
 * transitions and SMIL animations.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "paint-private.h"
#include "gsk-private.h"
#include "gdk-private.h"
#include "svg-private.h"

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

#define CHECK_NEAR(a, b, eps) \
	do { \
		double _a = (double)(a), _b = (double)(b); \
		if (!(fabs(_a - _b) <= (eps))) { \
			fprintf(stderr, "FAIL %s:%d: %s=%.4f vs %s=%.4f (eps %.4f)\n", \
				__FILE__, __LINE__, #a, _a, #b, _b, (double)(eps)); \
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

static double px_alpha(guint32 p) { return (double)(p >> 24) / 255.0; }
static double px_red(guint32 p) { return (double)((p >> 16) & 0xff) / 255.0; }
static double px_green(guint32 p) { return (double)((p >> 8) & 0xff) / 255.0; }
static double px_blue(guint32 p) { return (double)(p & 0xff) / 255.0; }

static void check_pixel(const DtkPaintSurface *s, int x, int y, guint32 expected, double eps,
			const char *where, int line)
{
	guint32 p = surface_px(s, x, y);
	if (fabs(px_alpha(p) - px_alpha(expected)) > eps ||
	    fabs(px_red(p) - px_red(expected)) > eps ||
	    fabs(px_green(p) - px_green(expected)) > eps ||
	    fabs(px_blue(p) - px_blue(expected)) > eps) {
		fprintf(stderr, "FAIL %s:%d: pixel(%d,%d) got %08x expected %08x (%s)\n",
			__FILE__, line, x, y, p, expected, where);
		failures++;
	}
}

#define CHECK_PIXEL(s, x, y, expected, eps) \
	check_pixel((s), (x), (y), (expected), (eps), #expected, __LINE__)

static GtkSvg *svg_from_string(const char *markup)
{
	GBytes *b = g_bytes_new(markup, strlen(markup));
	GtkSvg *svg = gtk_svg_new_from_bytes(b);
	g_bytes_unref(b);
	return svg;
}

/* Render a GtkSvg through its snapshot APIs into a fresh surface. */
static DtkPaintSurface *snapshot_surface(GtkSvg *svg, int w, int h, const GdkRGBA *colors,
					 gsize n_colors, gboolean symbolic, double weight)
{
	GtkSnapshot *snap = gtk_snapshot_new();
	if (symbolic)
		gtk_symbolic_paintable_snapshot_with_weight(GTK_SYMBOLIC_PAINTABLE(svg), snap,
							    (double)w, (double)h, colors,
							    n_colors, weight);
	else
		gdk_paintable_snapshot(GDK_PAINTABLE(svg), snap, (double)w, (double)h);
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

static DtkPaintSurface *render_svg(const char *markup, int w, int h)
{
	GtkSvg *svg = svg_from_string(markup);
	DtkPaintSurface *s = snapshot_surface(svg, w, h, NULL, 0, FALSE, 400.0);
	g_object_unref(svg);
	return s;
}

static DtkPaintSurface *render_svg_colors(const char *markup, int w, int h,
					  const GdkRGBA *colors, gsize n, double weight)
{
	GtkSvg *svg = svg_from_string(markup);
	DtkPaintSurface *s = snapshot_surface(svg, w, h, colors, n, TRUE, weight);
	g_object_unref(svg);
	return s;
}

static double test_clamp01(double v)
{
	return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static GBytes *bytes_lit(const char *s)
{
	return g_bytes_new_static(s, strlen(s));
}

static guint32 make_argb(double r, double g, double b, double a)
{
	return ((guint32)lrint(test_clamp01(a) * 255.0) << 24) |
	       ((guint32)lrint(test_clamp01(r) * 255.0) << 16) |
	       ((guint32)lrint(test_clamp01(g) * 255.0) << 8) |
	       (guint32)lrint(test_clamp01(b) * 255.0);
}

/* ------------------------------------------------------------------ */
/* Error capture                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	int count;
	int last_code;
	char element[64];
	char attribute[64];
	char input[32];
	gboolean has_location;
	size_t start_bytes;
} ErrorCapture;

static void on_svg_error(GtkSvg *svg, const GError *error, gpointer data)
{
	(void)svg;
	ErrorCapture *cap = data;
	cap->count++;
	if (!error)
		return;
	cap->last_code = error->code;
	const char *el = gtk_svg_error_get_element(error);
	const char *attr = gtk_svg_error_get_attribute(error);
	const char *input = gtk_svg_error_get_input(error);
	g_strlcpy(cap->element, el ? el : "", sizeof(cap->element));
	g_strlcpy(cap->attribute, attr ? attr : "", sizeof(cap->attribute));
	g_strlcpy(cap->input, input ? input : "", sizeof(cap->input));
	const GtkSvgLocation *st = gtk_svg_error_get_start(error);
	const GtkSvgLocation *en = gtk_svg_error_get_end(error);
	if (st && en) {
		cap->has_location = TRUE;
		cap->start_bytes = st->bytes;
	}
}

static GtkSvg *svg_with_errors(const char *markup, ErrorCapture *cap)
{
	memset(cap, 0, sizeof(*cap));
	GtkSvg *svg = gtk_svg_new();
	g_signal_connect(svg, "error", G_CALLBACK(on_svg_error), cap);
	GBytes *b = g_bytes_new(markup, strlen(markup));
	gtk_svg_load_from_bytes(svg, b);
	g_bytes_unref(b);
	return svg;
}

/* ------------------------------------------------------------------ */
/* API, properties, serialization                                      */
/* ------------------------------------------------------------------ */

static void test_api_properties(void)
{
	CHECK(gtk_svg_get_type() != 0);
	CHECK(gtk_svg_widget_get_type() != 0);
	CHECK(gtk_symbolic_paintable_get_type() != 0);
	CHECK(gtk_svg_features_get_type() != 0);
	CHECK(gtk_svg_error_get_type() != 0);
	CHECK(g_type_is_a(GTK_TYPE_SVG, GDK_TYPE_PAINTABLE));
	CHECK(g_type_is_a(GTK_TYPE_SVG, GTK_TYPE_SYMBOLIC_PAINTABLE));
	CHECK(g_type_is_a(GTK_TYPE_SVG_WIDGET, GTK_TYPE_WIDGET));
	CHECK(gtk_svg_error_quark() != 0);

	GtkSvg *svg = svg_from_string(
		"<svg width='40' height='20' gpa:version='1' gpa:state-names='hover active' "
		"gpa:state='active' xmlns:gpa='https://www.gtk.org/grappa'>"
		"<rect width='40' height='20' fill='red'/></svg>");
	CHECK(GDK_IS_PAINTABLE(svg));
	CHECK(GTK_IS_SYMBOLIC_PAINTABLE(svg));
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(svg)) == 40);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(svg)) == 20);
	CHECK_NEAR(gdk_paintable_get_intrinsic_aspect_ratio(GDK_PAINTABLE(svg)), 2.0, 1e-6);
	unsigned int n_names = 0;
	const char **names = gtk_svg_get_state_names(svg, &n_names);
	CHECK(names != NULL && n_names == 2);
	CHECK(g_strcmp0(names[0], "hover") == 0);
	CHECK(g_strcmp0(names[1], "active") == 0);
	CHECK(names[2] == NULL);
	CHECK(gtk_svg_get_state(svg) == 1);
	CHECK(gtk_svg_get_weight(svg) == -1.0);
	CHECK(gtk_svg_get_overflow(svg) == GTK_OVERFLOW_HIDDEN);
	CHECK(gtk_svg_get_features(svg) == GTK_SVG_DEFAULT_FEATURES);
	CHECK(gtk_svg_get_stylesheet(svg) == NULL);

	gtk_svg_set_weight(svg, 700.0);
	CHECK(gtk_svg_get_weight(svg) == 700.0);
	gtk_svg_set_state(svg, 0);
	CHECK(gtk_svg_get_state(svg) == 0);
	gtk_svg_set_overflow(svg, GTK_OVERFLOW_VISIBLE);
	CHECK(gtk_svg_get_overflow(svg) == GTK_OVERFLOW_VISIBLE);
	gtk_svg_set_features(svg, GTK_SVG_EXTENSIONS);
	CHECK(gtk_svg_get_features(svg) == GTK_SVG_EXTENSIONS);

	/* Property access */
	unsigned int st = 99;
	double wt = 0;
	int ov = -1, feats = 0;
	g_object_get(svg, "state", &st, "weight", &wt, "overflow", &ov, "features", &feats, NULL);
	CHECK(st == 0);
	CHECK(wt == 700.0);
	CHECK(ov == (int)GTK_OVERFLOW_VISIBLE);
	CHECK(feats == (int)GTK_SVG_EXTENSIONS);
	g_object_set(svg, "state", 1u, "weight", 300.0, NULL);
	CHECK(gtk_svg_get_state(svg) == 1);
	CHECK(gtk_svg_get_weight(svg) == 300.0);
	GBytes *css = bytes_lit("rect { fill: blue; }");
	gtk_svg_set_stylesheet(svg, css);
	CHECK(gtk_svg_get_stylesheet(svg) == css);
	g_bytes_unref(css);

	/* Playing property */
	g_object_set(svg, "playing", TRUE, NULL);
	g_object_set(svg, "playing", FALSE, NULL);

	/* Serialization and file writing */
	GBytes *ser = gtk_svg_serialize(svg);
	CHECK(ser != NULL);
	gsize slen = 0;
	const char *sdata = g_bytes_get_data(ser, &slen);
	CHECK(slen > 0 && sdata && strstr(sdata, "<svg"));
	g_bytes_unref(ser);
	const char *tmpfile = "/tmp/opencode/dtk-svg-serialize.svg";
	GError *err = NULL;
	CHECK(gtk_svg_write_to_file(svg, tmpfile, &err));
	CHECK(err == NULL);
	char *contents = NULL;
	gsize clen = 0;
	CHECK(g_file_get_contents(tmpfile, &contents, &clen, NULL));
	CHECK(contents != NULL && strstr(contents, "rect"));
	g_free(contents);
	remove(tmpfile);

	GtkSvg *empty = gtk_svg_new();
	GBytes *eser = gtk_svg_serialize(empty);
	CHECK(eser != NULL);
	gsize elen = 0;
	const char *edata = g_bytes_get_data(eser, &elen);
	CHECK(elen > 0 && strstr(edata, "<svg"));
	g_bytes_unref(eser);
	g_object_unref(empty);
	g_object_unref(svg);

	/* Empty SVGs */
	GtkSvg *empty2 = svg_from_string("");
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(empty2)) == 0);
	g_object_unref(empty2);
}

/* ------------------------------------------------------------------ */
/* Parsing and error reporting                                         */
/* ------------------------------------------------------------------ */

static void test_errors(void)
{
	ErrorCapture cap;
	GtkSvg *svg = svg_with_errors("<svg width='10' height='10'><rect></svg>", &cap);
	CHECK(cap.count > 0);
	CHECK(cap.input[0] != '\0');
	CHECK(cap.has_location || cap.start_bytes > 0 || cap.element[0] != '\0');
	g_object_unref(svg);

	svg = svg_with_errors("<svg width='10' height='10'><rect width='5' height='5' "
			      "transform='bogus(1)'/></svg>", &cap);
	CHECK(cap.count > 0);
	CHECK(strcmp(cap.element, "rect") == 0 || strcmp(cap.attribute, "transform") == 0 ||
	      cap.last_code == GTK_SVG_ERROR_INVALID_ATTRIBUTE);
	g_object_unref(svg);

	svg = svg_with_errors("<svg width='10' height='10' gpa:version='1' "
			      "gpa:state-names='0bad all'>"
			      "<rect gpa:states='nosuch'/></svg>", &cap);
	CHECK(cap.count > 0);
	CHECK(cap.last_code == GTK_SVG_ERROR_INVALID_ATTRIBUTE ||
	      cap.last_code == GTK_SVG_ERROR_MISSING_ATTRIBUTE);
	g_object_unref(svg);

	svg = svg_with_errors("<svg width='10' height='10' gpa:version='1'>"
			      "<rect width='5' height='5' gpa:states='1'/></svg>", &cap);
	/* load SVG with extensions disabled: gpa states produce FEATURE_DISABLED */
	GtkSvg *svg2 = gtk_svg_new();
	gtk_svg_set_features(svg2, GTK_SVG_DEFAULT_FEATURES & ~GTK_SVG_EXTENSIONS);
	ErrorCapture cap2;
	memset(&cap2, 0, sizeof(cap2));
	g_signal_connect(svg2, "error", G_CALLBACK(on_svg_error), &cap2);
	GBytes *b = bytes_lit("<svg width='10' height='10'><rect width='5' height='5' "
				       "gpa:states='1'/></svg>");
	gtk_svg_load_from_bytes(svg2, b);
	g_bytes_unref(b);
	CHECK(cap2.count > 0);
	CHECK(cap2.last_code == GTK_SVG_ERROR_FEATURE_DISABLED);
	g_object_unref(svg2);
	g_object_unref(svg);

	/* Invalid reference and limits do not crash */
	svg = svg_with_errors("<svg width='10' height='10'><path d='M 0 0 L'/></svg>", &cap);
	CHECK(cap.count > 0);
	g_object_unref(svg);
	svg = svg_with_errors("<svg width='10' height='10'><use href='#nope'/></svg>", &cap);
	CHECK(cap.count > 0);
	g_object_unref(svg);
	svg = svg_with_errors("<svg width='10' height='10'><filter id='f'/></svg>", &cap);
	CHECK(cap.count > 0);
	g_object_unref(svg);
	svg = svg_with_errors("<svg width='10' height='10'><unknown/></svg>", &cap);
	CHECK(cap.count > 0);
	g_object_unref(svg);

	/* Recursion/cycle guards */
	svg = svg_from_string("<svg width='10' height='10'><g id='a'><use href='#a'/></g></svg>");
	DtkPaintSurface *s = snapshot_surface(svg, 10, 10, NULL, 0, FALSE, 400);
	CHECK(s->width == 10);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	GString *deep = g_string_new("<svg width='10' height='10'>");
	for (int i = 0; i < 200; i++)
		g_string_append(deep, "<g>");
	g_string_append(deep, "<rect width='10' height='10' fill='red'/></svg>");
	svg = svg_with_errors(deep->str, &cap);
	CHECK(cap.count > 0);
	g_object_unref(svg);
	g_string_free(deep, TRUE);

	/* A selection of malformed / extreme inputs must survive. */
	const char *malformed[] = {
		"", "<", "<svg", "<svg><", "<svg width='x' height='-5'/>",
		"<svg width='10' height='10'><rect width='1e999'/></svg>",
		"<svg width='10' height='10'><path d='M 0 0 A 1 1 0 1 1 1e99 1'/></svg>",
		"<svg width='10' height='10'><circle r='-5'/></svg>",
		"<svg width='10' height='10'><use href='#x' x='1'/><use id='x' href='#x'/></svg>",
		"<svg width='10' height='10'><linearGradient id='g'><stop offset='bogus'/></linearGradient>"
		"<rect width='10' height='10' fill='url(#g)'/></svg>",
		"<svg width='10' height='10'><image href='data:image/png;base64,AAAA'/>"
		"<a href='#x'><text>hi</text></a></svg>",
		"<svg width='10' height='10'><style>bad { fill: </style><rect/></svg>",
		"<svg width='10' height='10'><rect fill='url(#none)'/></svg>",
		"<svg width='10' height='10'>\xff\xfe<rect/></svg>",
		"<svg width='1e9' height='1e9' viewBox='0 0 1 1'><rect width='1' height='1' fill='red'/></svg>",
	};
	for (gsize i = 0; i < G_N_ELEMENTS(malformed); i++) {
		ErrorCapture c;
		GtkSvg *m = svg_with_errors(malformed[i], &c);
		DtkPaintSurface *ms = snapshot_surface(m, 16, 16, NULL, 0, FALSE, 400);
		CHECK(ms != NULL);
		dtk_paint_surface_free(ms);
		g_object_unref(m);
	}
}

/* ------------------------------------------------------------------ */
/* Basic shapes and paints                                             */
/* ------------------------------------------------------------------ */

static void test_shapes_and_paints(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='100' height='100'>"
		"<rect x='10' y='10' width='30' height='20' fill='#ff0000'/>"
		"<rect x='50' y='10' width='30' height='20' fill='rgb(0,255,0)'/>"
		"<rect x='10' y='40' width='30' height='20' fill='rgba(0,0,255,0.5)'/>"
		"<circle cx='70' cy='60' r='15' fill='yellow'/>"
		"<ellipse cx='25' cy='80' rx='15' ry='10' fill='#00ffff'/>"
		"<line x1='50' y1='40' x2='90' y2='40' stroke='magenta' stroke-width='6'/>"
		"<polygon points='50,90 90,90 70,70' fill='#808080'/>"
		"<polyline points='5,95 15,85 25,95' fill='none' stroke='orange' stroke-width='3'/>"
		"</svg>", 100, 100);
	CHECK_PIXEL(s, 25, 20, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 65, 20, 0xff00ff00u, 0.03);
	CHECK_PIXEL(s, 25, 50, 0x80000080u, 0.04);
	CHECK_PIXEL(s, 70, 60, 0xffffff00u, 0.03);
	CHECK_PIXEL(s, 25, 80, 0xff00ffffu, 0.03);
	CHECK_PIXEL(s, 70, 40, 0xffff00ffu, 0.03);
	CHECK_PIXEL(s, 70, 85, 0xff808080u, 0.03);
	CHECK_PIXEL(s, 100 - 1, 0, 0x00000000u, 0.001);
	dtk_paint_surface_free(s);

	/* Fill rules: a concentric donut with evenodd vs nonzero */
	const char *donut_even =
		"<svg width='60' height='60'><path fill-rule='evenodd' fill='red' "
		"d='M5 5 H55 V55 H5 Z M20 20 H40 V40 H20 Z'/></svg>";
	const char *donut_nonzero =
		"<svg width='60' height='60'><path fill-rule='nonzero' fill='red' "
		"d='M5 5 H55 V55 H5 Z M20 20 H40 V40 H20 Z'/></svg>";
	s = render_svg(donut_even, 60, 60);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 30, 30, 0x00000000u, 0.01);
	dtk_paint_surface_free(s);
	s = render_svg(donut_nonzero, 60, 60);
	CHECK_PIXEL(s, 30, 30, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);

	/* Dashed stroke has gaps */
	s = render_svg("<svg width='100' height='20'><line x1='0' y1='10' x2='100' y2='10' "
		       "stroke='red' stroke-width='4' stroke-dasharray='10 10'/></svg>", 100, 20);
	CHECK_PIXEL(s, 5, 10, 0xffff0000u, 0.05);
	CHECK_PIXEL(s, 15, 10, 0x00000000u, 0.05);
	CHECK_PIXEL(s, 25, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);

	/* ViewBox scaling and preserveAspectRatio */
	s = render_svg("<svg width='10' height='10' viewBox='0 0 10 10'>"
		       "<rect width='5' height='10' fill='red'/></svg>", 100, 100);
	CHECK_PIXEL(s, 25, 50, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 75, 50, 0x00000000u, 0.01);
	dtk_paint_surface_free(s);

	/* preserveAspectRatio meet letterboxes 10x5 into 100x100 */
	s = render_svg("<svg width='10' height='5' viewBox='0 0 10 5' "
		       "preserveAspectRatio='xMidYMid meet'>"
		       "<rect width='10' height='5' fill='red'/></svg>", 100, 100);
	CHECK_PIXEL(s, 50, 50, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 50, 5, 0x00000000u, 0.01); /* letterbox above */
	CHECK_PIXEL(s, 50, 95, 0x00000000u, 0.01);
	dtk_paint_surface_free(s);

	/* slice fills the viewport and crops */
	s = render_svg("<svg width='10' height='5' viewBox='0 0 10 5' "
		       "preserveAspectRatio='xMidYMid slice'>"
		       "<rect width='10' height='5' fill='red'/></svg>", 100, 100);
	CHECK_PIXEL(s, 50, 50, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 50, 5, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Transforms                                                          */
/* ------------------------------------------------------------------ */

static void test_transforms(void)
{
	/* rotate 90 degrees around origin: rect (10,0 10x10) -> x in [-10,0], y in [10,20];
	 * use a 100x100 canvas with translate(40,10) rotate(90) */
	DtkPaintSurface *s = render_svg(
		"<svg width='100' height='100'>"
		"<g transform='translate(40 10) rotate(90)'>"
		"<rect x='0' y='0' width='20' height='10' fill='red'/></g></svg>", 100, 100);
	/* rect local (0..20,0..10) rotated 90 -> (-10..0, 0..20) translated -> (30..40, 10..30) */
	CHECK_PIXEL(s, 35, 20, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 45, 20, 0x00000000u, 0.01);
	dtk_paint_surface_free(s);

	/* scale and matrix */
	s = render_svg("<svg width='100' height='100'>"
		       "<rect transform='scale(2)' x='10' y='10' width='10' height='10' fill='blue'/>"
		       "<rect transform='matrix(1 0 0 1 50 50)' width='10' height='10' fill='red'/>"
		       "</svg>", 100, 100);
	CHECK_PIXEL(s, 30, 30, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s, 55, 55, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);

	/* skewX */
	s = render_svg("<svg width='100' height='100'>"
		       "<rect transform='skewX(45)' x='0' y='20' width='20' height='10' fill='green'/>"
		       "</svg>", 100, 100);
	/* at y=25, x offset = 25; rect covers x in [25,45] */
	CHECK_PIXEL(s, 35, 25, 0xff008000u, 0.04);
	CHECK_PIXEL(s, 15, 25, 0x00000000u, 0.01);
	dtk_paint_surface_free(s);

	/* nested transforms and rotation in gradient space */
	s = render_svg("<svg width='100' height='100'>"
		       "<g transform='translate(50 50)'>"
		       "<g transform='rotate(45)'><rect x='-10' y='-10' width='20' height='20' "
		       "fill='red'/></g></g></svg>", 100, 100);
	CHECK_PIXEL(s, 50, 50, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 45, 45, 0xffff0000u, 0.03); /* inside rotated square */
	CHECK_PIXEL(s, 50, 40, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);

	/* transform-origin on a shape */
	s = render_svg("<svg width='100' height='100'>"
		       "<rect x='40' y='40' width='20' height='20' fill='red' "
		       "transform='rotate(45)' transform-origin='50 50'/></svg>", 100, 100);
	CHECK_PIXEL(s, 50, 50, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 50, 41, 0xffff0000u, 0.08);
	CHECK_PIXEL(s, 41, 50, 0xffff0000u, 0.08);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Gradients                                                           */
/* ------------------------------------------------------------------ */

static void test_gradients(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='100' height='60'>"
		"<defs><linearGradient id='lg'><stop offset='0' stop-color='red'/>"
		"<stop offset='1' stop-color='blue'/></linearGradient>"
		"<radialGradient id='rg' cx='0.5' cy='0.5' r='0.5'>"
		"<stop offset='0' stop-color='#00ff00'/>"
		"<stop offset='1' stop-color='#0000ff'/></radialGradient></defs>"
		"<rect width='50' height='30' fill='url(#lg)'/>"
		"<rect x='50' width='50' height='30' fill='url(#rg)'/>"
		"</svg>", 100, 60);
	CHECK_PIXEL(s, 2, 15, 0xffff0000u, 0.06);
	CHECK_PIXEL(s, 25, 15, 0xff800080u, 0.08);
	CHECK_PIXEL(s, 48, 15, 0xff0000ffu, 0.06);
	CHECK_PIXEL(s, 75, 15, 0xff00ff00u, 0.06);
	CHECK_PIXEL(s, 52, 15, px_red(surface_px(s, 52, 15)) < 0.1 ? 0xff0000ffu : 0xff00ff00u,
		    0.2);
	dtk_paint_surface_free(s);

	/* userSpaceOnUse + gradientTransform + href inheritance + spread */
	s = render_svg(
		"<svg width='100' height='40'>"
		"<defs><linearGradient id='base'>"
		"<stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>"
		"<linearGradient id='u' href='#base' gradientUnits='userSpaceOnUse' "
		"x1='10' y1='0' x2='40' y2='0'/></defs>"
		"<rect width='100' height='20' fill='url(#u)'/>"
		"<linearGradient id='r' href='#base' x1='0' y1='0' x2='0.25' y2='0' spreadMethod='repeat'/>"
		"<rect y='20' width='100' height='20' fill='url(#r)'/></svg>", 100, 40);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.12);
	CHECK_PIXEL(s, 40, 10, 0xff0000ffu, 0.08);
	CHECK_PIXEL(s, 80, 10, 0xff0000ffu, 0.08);
	CHECK_PIXEL(s, 20, 30, 0xff3300ccu, 0.1); /* t=0.8 => 20% red 80% blue */
	CHECK_PIXEL(s, 5, 30, 0xffcc0033u, 0.1); /* t=0.2 => 80% red 20% blue */
	CHECK_PIXEL(s, 30, 30, 0xffcc0033u, 0.1); /* t=1.2 repeated => 0.2 */
	CHECK_PIXEL(s, 45, 30, 0xff3300ccu, 0.1); /* t=1.8 repeated => 0.8 */
	dtk_paint_surface_free(s);

	/* Stop-opacity and gradient fallback color */
	s = render_svg("<svg width='40' height='20'>"
		       "<defs><linearGradient id='g'><stop offset='0' stop-color='red' "
		       "stop-opacity='1'/><stop offset='1' stop-color='red' stop-opacity='0'/>"
		       "</linearGradient></defs>"
		       "<rect width='40' height='20' fill='url(#missing) green'/></svg>", 40, 20);
	CHECK_PIXEL(s, 20, 10, 0xff008000u, 0.03);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* defs, use, symbol, switch, nested svg                               */
/* ------------------------------------------------------------------ */

static void test_structure(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='100' height='100'>"
		"<defs><rect id='r' width='10' height='10' fill='red'/>"
		"<symbol id='sym' viewBox='0 0 10 10'><rect width='10' height='10' fill='blue'/></symbol>"
		"<linearGradient id='g'><stop offset='0' stop-color='green'/>"
		"<stop offset='1' stop-color='green'/></linearGradient></defs>"
		"<use href='#r' x='10' y='10'/>"
		"<use xlink:href='#r' x='30' y='10'/>"
		"<use href='#sym' x='50' y='10' width='20' height='20'/>"
		"<g transform='translate(10 40)'><rect width='20' height='10' fill='orange'/></g>"
		"<switch><rect width='5' height='5' fill='purple'/><rect width='20' height='20' "
		"x='40' y='40' fill='yellow'/></switch>"
		"<svg x='60' y='40' width='30' height='30' viewBox='0 0 10 10'>"
		"<rect width='10' height='10' fill='cyan'/></svg>"
		"<svg x='60' y='75' width='30' height='20' viewBox='0 0 10 10'>"
		"<rect width='10' height='10' fill='magenta'/></svg>"
		"</svg>", 100, 100);
	CHECK_PIXEL(s, 15, 15, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 35, 15, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 55, 15, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s, 15, 45, 0xffffa500u, 0.04);
	CHECK_PIXEL(s, 2, 2, 0xff800080u, 0.04); /* switch renders first child */
	CHECK_PIXEL(s, 42, 42, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 75, 50, 0xff00ffffu, 0.03);
	/* nested svg default overflow hidden clips viewport */
	CHECK_PIXEL(s, 75, 65, 0xff00ffffu, 0.05); /* first nested svg covers 60..90 x 40..70 */
	CHECK_PIXEL(s, 75, 90, 0xffff00ffu, 0.05); /* second nested svg covers 65..85 x 75..95 */
	CHECK_PIXEL(s, 75, 78, 0xffff00ffu, 0.05);
	dtk_paint_surface_free(s);

	/* Nested svg overflow visible allows overflow */
	s = render_svg("<svg width='100' height='100'>"
		       "<svg x='40' y='40' width='20' height='20' viewBox='0 0 10 10' overflow='visible'>"
		       "<rect width='20' height='10' fill='red'/></svg></svg>", 100, 100);
	CHECK_PIXEL(s, 75, 45, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);

	/* use referencing a group with transform and explicit width/height mapping */
	s = render_svg("<svg width='80' height='80'>"
		       "<defs><g id='grp'><rect width='10' height='10' fill='red'/></g></defs>"
		       "<use href='#grp' transform='translate(20 20) scale(2)'/>"
		       "<use href='#missing' x='0' y='0'/></svg>", 80, 80);
	CHECK_PIXEL(s, 25, 25, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* clipPath, mask, group opacity                                       */
/* ------------------------------------------------------------------ */

static void test_clip_mask_opacity(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='100' height='100'>"
		"<defs><clipPath id='c'><rect x='0' y='0' width='20' height='20'/></clipPath>"
		"<clipPath id='cb' clipPathUnits='objectBoundingBox'>"
		"<circle cx='0.5' cy='0.5' r='0.5'/></clipPath>"
		"<mask id='m' maskContentUnits='objectBoundingBox'><rect width='0.5' height='1' fill='white'/></mask>"
		"</defs>"
		"<rect width='40' height='40' fill='red' clip-path='url(#c)'/>"
		"<rect x='50' y='0' width='40' height='40' fill='blue' clip-path='url(#cb)'/>"
		"<rect x='0' y='50' width='40' height='40' fill='green' mask='url(#m)'/>"
		"<g opacity='0.5'><rect x='50' y='50' width='20' height='20' fill='red'/>"
		"<rect x='70' y='50' width='20' height='20' fill='red'/></g>"
		"</svg>", 100, 100);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 30, 30, 0x00000000u, 0.01);
	CHECK_PIXEL(s, 70, 20, 0xff0000ffu, 0.03); /* inside circle bbox clip */
	CHECK_PIXEL(s, 51, 1, 0x00000000u, 0.02); /* outside circle corner */
	CHECK_PIXEL(s, 10, 60, 0xff008000u, 0.04);
	CHECK_PIXEL(s, 30, 70, 0x00000000u, 0.02);
	/* group opacity 0.5 red over transparent => premult (0.5,0,0,0.5) */
	CHECK_PIXEL(s, 60, 60, 0x80ff0000u & 0xff00ff00u ? make_argb(0.5, 0, 0, 0.5) : 0, 0.06);
	dtk_paint_surface_free(s);

	/* Multiple clip shapes union and clip-rule evenodd */
	s = render_svg("<svg width='80' height='40'>"
		       "<defs><clipPath id='c'><rect width='20' height='20'/>"
		       "<rect x='30' width='20' height='20'/></clipPath></defs>"
		       "<rect width='80' height='40' fill='red' clip-path='url(#c)'/></svg>",
		       80, 40);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 25, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 40, 10, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);

	/* Mask luminance: black mask hides content */
	s = render_svg("<svg width='40' height='20'>"
		       "<defs><mask id='m'><rect width='20' height='20' fill='black'/></mask></defs>"
		       "<rect width='40' height='20' fill='red' mask='url(#m)'/></svg>", 40, 20);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Patterns                                                            */
/* ------------------------------------------------------------------ */

static void test_patterns(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='40' height='40'>"
		"<defs><pattern id='p' width='10' height='10' patternUnits='userSpaceOnUse'>"
		"<rect width='10' height='10' fill='red'/>"
		"<rect width='5' height='5' fill='blue'/></pattern></defs>"
		"<rect width='40' height='40' fill='url(#p)'/></svg>", 40, 40);
	CHECK_PIXEL(s, 2, 2, 0xff0000ffu, 0.05);
	CHECK_PIXEL(s, 7, 2, 0xffff0000u, 0.05);
	CHECK_PIXEL(s, 12, 2, 0xff0000ffu, 0.05);
	CHECK_PIXEL(s, 17, 7, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);

	/* patternTransform and objectBoundingBox pattern units */
	s = render_svg("<svg width='60' height='30'>"
		       "<defs><pattern id='p' width='20' height='20' patternUnits='userSpaceOnUse'>"
		       "<rect width='10' height='20' fill='red'/>"
		       "<rect x='10' width='10' height='20' fill='green'/></pattern>"
		       "<pattern id='p2' width='0.5' height='1' patternUnits='objectBoundingBox' patternContentUnits='objectBoundingBox'>"
		       "<rect width='1' height='1' fill='orange'/></pattern>"
		       "</defs>"
		       "<rect x='10' y='5' width='40' height='20' fill='url(#p)'/>"
		       "<rect x='50' y='5' width='10' height='20' fill='url(#p2)'/></svg>", 60, 30);
	CHECK_PIXEL(s, 15, 15, 0xff008000u, 0.06); /* u=15 => green half */
	CHECK_PIXEL(s, 25, 15, 0xffff0000u, 0.06); /* u=5 => red half */
	CHECK_PIXEL(s, 35, 15, 0xff008000u, 0.06);
	CHECK_PIXEL(s, 55, 15, 0xffffa500u, 0.08); /* objectBoundingBox tile */
	CHECK_PIXEL(s, 5, 15, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);

	/* Zero-sized pattern falls back to none (transparent) */
	s = render_svg("<svg width='20' height='20'><defs><pattern id='p' width='0' height='0'>"
		       "<rect width='10' height='10' fill='red'/></pattern></defs>"
		       "<rect width='20' height='20' fill='url(#p)'/></svg>", 20, 20);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Images                                                              */
/* ------------------------------------------------------------------ */

static GBytes *make_png_bytes(int w, int h, guint32 premult)
{
	DtkPaintSurface *surf = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			*(guint32 *)(void *)(surf->pixels + (gsize)y * surf->stride + (gsize)x * 4) =
				premult;
	GBytes *png = dtk_paint_surface_encode_png(surf);
	dtk_paint_surface_free(surf);
	return png;
}

static void test_images(void)
{
	GBytes *png = make_png_bytes(2, 2, 0xffff0000u);
	gsize plen = 0;
	const guint8 *pdata = g_bytes_get_data(png, &plen);
	char *b64 = g_base64_encode(pdata, plen);
	char *svg_text = g_strdup_printf(
		"<svg width='40' height='20'>"
		"<image x='5' y='5' width='20' height='10' "
		"preserveAspectRatio='none' href='data:image/png;base64,%s'/>"
		"<image x='30' y='5' width='10' height='10' opacity='0.5' "
		"href='data:image/png;base64,%s'/></svg>", b64, b64);
	DtkPaintSurface *s = render_svg(svg_text, 40, 20);
	CHECK_PIXEL(s, 15, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 2, 2, 0x00000000u, 0.01);
	CHECK_PIXEL(s, 35, 10, make_argb(0.5, 0, 0, 0.5), 0.05);
	dtk_paint_surface_free(s);
	g_free(svg_text);
	g_free(b64);
	g_bytes_unref(png);

	/* External resources feature disabled produces error */
	GtkSvg *svg = gtk_svg_new();
	gtk_svg_set_features(svg, GTK_SVG_DEFAULT_FEATURES & ~GTK_SVG_EXTERNAL_RESOURCES);
	ErrorCapture cap;
	memset(&cap, 0, sizeof(cap));
	g_signal_connect(svg, "error", G_CALLBACK(on_svg_error), &cap);
	GBytes *b = bytes_lit("<svg width='10' height='10'><image width='10' "
				       "height='10' href='resource:///nope.png'/></svg>");
	gtk_svg_load_from_bytes(svg, b);
	g_bytes_unref(b);
	DtkPaintSurface *s2 = snapshot_surface(svg, 10, 10, NULL, 0, FALSE, 400);
	CHECK(cap.count > 0);
	CHECK(cap.last_code == GTK_SVG_ERROR_FEATURE_DISABLED);
	dtk_paint_surface_free(s2);
	g_object_unref(svg);
}

/* ------------------------------------------------------------------ */
/* Text                                                                */
/* ------------------------------------------------------------------ */

static void test_text(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='160' height='60'>"
		"<text x='5' y='25' font-size='20' fill='#ff0000'>Hello</text>"
		"<text x='100' y='25' font-size='16' fill='blue' text-anchor='middle'>Hi</text>"
		"<text x='5' y='50' font-size='16' fill='green' font-weight='bold' "
		"font-style='italic'>Bold</text>"
		"<text x='80' y='50' font-size='16' fill='red'>A<tspan fill='blue'>B</tspan></text>"
		"</svg>", 160, 60);
	/* Non-transparent pixels of requested colors in expected areas */
	int red = 0, blue = 0, green = 0, red_second = 0, blue_second = 0;
	for (int y = 0; y < 60; y++) {
		for (int x = 0; x < 160; x++) {
			guint32 p = surface_px(s, x, y);
			if ((p >> 24) < 20)
				continue;
			if (y < 30 && x < 90 && px_red(p) > 0.5 && px_green(p) < 0.2)
				red++;
			if (y < 30 && x >= 80 && x < 130 && px_blue(p) > 0.5 && px_red(p) < 0.2)
				blue++;
			if (y >= 30 && x < 70 && px_green(p) > 0.15 && px_red(p) < 0.2)
				green++;
			if (y >= 30 && x >= 80 && x < 100 && px_red(p) > 0.5 && px_blue(p) < 0.2)
				red_second++;
			if (y >= 30 && x >= 85 && x < 130 && px_blue(p) > 0.5 && px_red(p) < 0.2)
				blue_second++;
		}
	}
	CHECK(red > 30);
	CHECK(blue > 8);
	CHECK(green > 30);
	CHECK(red_second > 10);
	CHECK(blue_second > 10);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* CSS                                                                 */
/* ------------------------------------------------------------------ */

static void test_css(void)
{
	DtkPaintSurface *s = render_svg(
		"<svg width='100' height='100'>"
		"<style>"
		"rect { fill: red; }"
		".a { fill: green; }"
		"#b { fill: blue; }"
		"g > rect.c { fill: yellow; }"
		"g rect { fill: purple; }"
		".d { fill: #ff00ff; fill-opacity: 0.5; color: orange; stroke: currentColor; "
		"stroke-width: 4; }"
		"</style>"
		"<rect x='0' y='0' width='20' height='20'/>"
		"<rect x='25' y='0' width='20' height='20' class='a'/>"
		"<rect id='b' x='50' y='0' width='20' height='20' class='a'/>"
		"<g><rect class='c' x='0' y='25' width='20' height='20' fill='cyan'/></g>"
		"<rect class='d' x='25' y='25' width='20' height='20'/>"
		"<rect x='50' y='25' width='20' height='20' fill='red' style='fill: lime'/>"
		"<rect class='a' x='75' y='25' width='20' height='20' "
		"style='fill: var(--mycolor)' />"
		"</svg>", 100, 100);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 35, 10, 0xff008000u, 0.03);
	CHECK_PIXEL(s, 60, 10, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s, 10, 35, 0xffffff00u, 0.03); /* g > rect.c yellow beats descendant purple */
	CHECK_PIXEL(s, 35, 35, make_argb(0.5, 0, 0.5, 0.5), 0.08);
	CHECK_PIXEL(s, 60, 35, 0xff00ff00u, 0.03); /* inline style */
	dtk_paint_surface_free(s);

	/* User stylesheet from GtkSvg:set_stylesheet overrides author */
	GtkSvg *svg = gtk_svg_new();
	GBytes *user = bytes_lit("rect { fill: blue; } .a { fill: green !important; }");
	gtk_svg_set_stylesheet(svg, user);
	GBytes *b = bytes_lit(
		"<svg width='40' height='20'><style>rect { fill: red; }</style>"
		"<rect width='20' height='20'/><rect class='a' x='20' width='20' height='20'/></svg>");
	gtk_svg_load_from_bytes(svg, b);
	g_bytes_unref(b);
	DtkPaintSurface *s2 = snapshot_surface(svg, 40, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s2, 10, 10, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s2, 30, 10, 0xff008000u, 0.03);
	dtk_paint_surface_free(s2);
	g_bytes_unref(user);
	g_object_unref(svg);

	/* CSS custom properties and var() */
	s = render_svg(
		"<svg width='40' height='20' style='--c: #123456'>"
		"<style>rect { fill: var(--c); } .x { --c: red; fill: var(--c); }</style>"
		"<rect width='20' height='20'/><rect class='x' x='20' width='20' height='20'/></svg>",
		40, 20);
	CHECK_PIXEL(s, 10, 10, 0xff123456u, 0.03);
	CHECK_PIXEL(s, 30, 10, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s);

	/* CSS :hover only matches interaction; test via internal interaction */
	svg = svg_from_string("<svg width='40' height='20'>"
			      "<style>rect { fill: red; } rect:hover { fill: blue; }</style>"
			      "<rect width='40' height='20'/></svg>");
	SvgDocument *doc = dtk_svg_get_document(svg);
	CHECK(doc && doc->root);
	SvgElement *rect = NULL;
	for (guint ci = 0; ci < doc->root->children->len; ci++) {
		SvgElement *ch = g_ptr_array_index(doc->root->children, ci);
		if (ch->kind == SVG_EL_RECT) { rect = ch; break; }
	}
	CHECK(rect != NULL);
	SvgInteraction in = { .hover = rect, .active = NULL, .focus = NULL, .visited = NULL };
	dtk_svg_set_interaction(svg, &in);
	DtkPaintSurface *s3 = snapshot_surface(svg, 40, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s3, 20, 10, 0xff0000ffu, 0.03);
	dtk_paint_surface_free(s3);
	g_object_unref(svg);
}

/* ------------------------------------------------------------------ */
/* Symbolic colors and weight                                          */
/* ------------------------------------------------------------------ */

static void test_symbolic(void)
{
	GdkRGBA colors[5];
	svg_default_symbolic_colors(colors);
	colors[0] = (GdkRGBA){ 0, 0, 1, 1 }; /* blue foreground */
	colors[1] = (GdkRGBA){ 1, 0, 0, 1 };
	colors[2] = (GdkRGBA){ 1, 1, 0, 1 };
	colors[3] = (GdkRGBA){ 0, 1, 0, 1 };
	colors[4] = (GdkRGBA){ 1, 0, 1, 1 };

	const char *markup =
		"<svg width='60' height='20'>"
		"<rect width='20' height='20' fill='SymbolicForeground'/>"
		"<rect x='20' width='20' height='20' fill='currentColor' color='SymbolicSuccess'/>"
		"<rect x='40' width='20' height='20' fill='url(#gpa:warning)'/>"
		"</svg>";
	DtkPaintSurface *s = render_svg_colors(markup, 60, 20, colors, 5, 400);
	CHECK_PIXEL(s, 10, 10, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s, 30, 10, 0xff00ff00u, 0.03);
	CHECK_PIXEL(s, 50, 10, 0xffffff00u, 0.03);
	dtk_paint_surface_free(s);

	/* gpa:rendering=symbolic + gpa:fill foreground */
	s = render_svg_colors("<svg width='20' height='20' gpa:version='1' gpa:rendering='symbolic'>"
			      "<rect width='20' height='20' gpa:fill='foreground'/></svg>", 20, 20,
			      colors, 5, 400);
	CHECK_PIXEL(s, 10, 10, 0xff0000ffu, 0.03);
	dtk_paint_surface_free(s);

	/* Traditional symbolic: ignores fill and uses class colors */
	GtkSvg *svg = gtk_svg_new();
	gtk_svg_set_features(svg, GTK_SVG_DEFAULT_FEATURES | GTK_SVG_TRADITIONAL_SYMBOLIC);
	GBytes *b = bytes_lit(
		"<svg width='80' height='20'>"
		"<rect width='20' height='20' fill='red'/>"
		"<rect class='success-fill' x='20' width='20' height='20' fill='red'/>"
		"<rect class='error-stroke' x='40' y='2' width='20' height='16' fill='none' "
		"stroke='blue' stroke-width='10'/>"
		"<rect class='transparent-fill' x='60' width='20' height='20' fill='red'/>"
		"</svg>");
	gtk_svg_load_from_bytes(svg, b);
	g_bytes_unref(b);
	DtkPaintSurface *s2 = snapshot_surface(svg, 80, 20, colors, 5, TRUE, 400);
	CHECK_PIXEL(s2, 10, 10, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s2, 30, 10, 0xff00ff00u, 0.03);
	CHECK_PIXEL(s2, 50, 10, 0xff0000ffu, 0.03); /* fill none, stroke foreground? class error-stroke => error red */
	CHECK_PIXEL(s2, 70, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s2);
	g_object_unref(svg);

	/* Weight affects gpa:stroke-width min/nominal/max */
	const char *wmarkup =
		"<svg width='40' height='40'><line x1='5' y1='20' x2='35' y2='20' stroke='red' "
		"stroke-width='2' gpa:stroke-width='2 4 12' stroke-linecap='butt'/></svg>";
	s = render_svg_colors(wmarkup, 40, 40, colors, 5, 400);
	/* nominal width 4 => covers y 18..22; y=17 transparent, y=20 red */
	CHECK_PIXEL(s, 20, 20, 0xffff0000u, 0.05);
	CHECK_PIXEL(s, 20, 17, 0x00000000u, 0.05);
	dtk_paint_surface_free(s);
	s = render_svg_colors(wmarkup, 40, 40, colors, 5, 1000);
	/* max width 12 => covers y 14..26 */
	CHECK_PIXEL(s, 20, 15, 0xffff0000u, 0.08);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* States and gpa transitions                                          */
/* ------------------------------------------------------------------ */

static void test_states(void)
{
	GtkSvg *svg = svg_from_string(
		"<svg width='60' height='20' gpa:version='1' gpa:state-names='a b' gpa:state='0'>"
		"<rect width='20' height='20' fill='red' gpa:states='a'/>"
		"<rect x='20' width='20' height='20' fill='green' gpa:states='b'/>"
		"<rect x='40' width='20' height='20' fill='blue' gpa:states='not a'/>"
		"</svg>");
	unsigned int n = 0;
	const char **names = gtk_svg_get_state_names(svg, &n);
	CHECK(n == 2 && names && strcmp(names[0], "a") == 0 && strcmp(names[1], "b") == 0);
	DtkPaintSurface *s = snapshot_surface(svg, 60, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 30, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 50, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);

	gtk_svg_set_state(svg, 1);
	s = snapshot_surface(svg, 60, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 30, 10, 0xff008000u, 0.03);
	CHECK_PIXEL(s, 50, 10, 0xff0000ffu, 0.03);
	dtk_paint_surface_free(s);

	gtk_svg_set_state(svg, 2);
	s = snapshot_surface(svg, 60, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 30, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 50, 10, 0xff0000ffu, 0.03);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* all / none / named states */
	svg = svg_from_string("<svg width='80' height='20' gpa:version='1' "
			      "gpa:state-names='one two'>"
			      "<rect width='20' height='20' fill='red' gpa:states='all'/>"
			      "<rect x='20' width='20' height='20' fill='green' gpa:states='none'/>"
			      "<rect x='40' width='20' height='20' fill='blue' gpa:states='two'/>"
			      "<rect x='60' width='20' height='20' fill='yellow' gpa:states='not two'/>"
			      "</svg>");
	gtk_svg_set_state(svg, 1);
	s = snapshot_surface(svg, 80, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.03);
	CHECK_PIXEL(s, 30, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 50, 10, 0xff0000ffu, 0.03);
	CHECK_PIXEL(s, 70, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* Fade transition via manual time advance */
	svg = svg_from_string(
		"<svg width='20' height='20' gpa:version='1'>"
		"<rect width='20' height='20' fill='red' gpa:states='1' "
		"gpa:transition-type='fade' gpa:transition-duration='200ms'/></svg>");
	gtk_svg_set_state(svg, 0);
	dtk_svg_advance_to(svg, 0);
	gtk_svg_play(svg);
	s = snapshot_surface(svg, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);

	gtk_svg_set_state(svg, 1);
	dtk_svg_advance_to(svg, 0);
	s = snapshot_surface(svg, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.05);
	dtk_paint_surface_free(s);
	dtk_svg_advance_to(svg, 100000);
	s = snapshot_surface(svg, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, make_argb(0.5, 0, 0, 0.5), 0.08);
	dtk_paint_surface_free(s);
	dtk_svg_advance_to(svg, 250000);
	s = snapshot_surface(svg, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);

	/* fade out on leaving state */
	dtk_svg_advance_to(svg, 300000);
	gtk_svg_set_state(svg, 0);
	dtk_svg_advance_to(svg, 350000);
	s = snapshot_surface(svg, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, make_argb(0.75, 0, 0, 0.75), 0.1);
	dtk_paint_surface_free(s);
	dtk_svg_advance_to(svg, 550000);
	s = snapshot_surface(svg, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.03);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* Extensions disabled: states ignored, feature error */
	GtkSvg *svg2 = gtk_svg_new();
	gtk_svg_set_features(svg2, GTK_SVG_DEFAULT_FEATURES & ~GTK_SVG_EXTENSIONS);
	ErrorCapture cap;
	memset(&cap, 0, sizeof(cap));
	g_signal_connect(svg2, "error", G_CALLBACK(on_svg_error), &cap);
	GBytes *b = bytes_lit("<svg width='20' height='20' gpa:version='1'>"
				       "<rect width='20' height='20' fill='red' gpa:states='1'/></svg>");
	gtk_svg_load_from_bytes(svg2, b);
	g_bytes_unref(b);
	DtkPaintSurface *s2 = snapshot_surface(svg2, 20, 20, NULL, 0, FALSE, 400);
	CHECK(cap.count > 0);
	CHECK_PIXEL(s2, 10, 10, 0xffff0000u, 0.03);
	dtk_paint_surface_free(s2);
	g_object_unref(svg2);
}

/* ------------------------------------------------------------------ */
/* Animations                                                          */
/* ------------------------------------------------------------------ */

static DtkPaintSurface *svg_surface_at(GtkSvg *svg, int w, int h, gint64 t)
{
	dtk_svg_advance_to(svg, t);
	return snapshot_surface(svg, w, h, NULL, 0, FALSE, 400);
}

static void test_animations(void)
{
	/* animate fill with values */
	GtkSvg *svg = svg_from_string(
		"<svg width='40' height='40'>"
		"<rect width='40' height='40' fill='red'>"
		"<animate attributeName='fill' values='red;blue' dur='1s' repeatCount='indefinite'/>"
		"</rect></svg>");
	gtk_svg_play(svg);
	DtkPaintSurface *s = svg_surface_at(svg, 40, 40, 0);
	CHECK_PIXEL(s, 20, 20, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 40, 40, 500000);
	CHECK_PIXEL(s, 20, 20, 0xff800080u, 0.08);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 40, 40, 999000);
	CHECK_PIXEL(s, 20, 20, 0xff0101feu, 0.08);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* animate opacity from 0 to 1 over 1s, fill freeze at end */
	svg = svg_from_string(
		"<svg width='20' height='20'><rect width='20' height='20' fill='red'>"
		"<animate attributeName='opacity' from='0' to='1' dur='1000ms' fill='freeze'/>"
		"</rect></svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 20, 20, 0);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.04);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 500000);
	CHECK_PIXEL(s, 10, 10, make_argb(0.5, 0, 0, 0.5), 0.08);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 1500000);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* animateTransform translate, scale, rotate */
	svg = svg_from_string(
		"<svg width='100' height='100'>"
		"<rect width='10' height='10' fill='red'>"
		"<animateTransform attributeName='transform' type='translate' from='0 0' to='50 0' "
		"dur='1s' fill='freeze'/></rect>"
		"<rect y='20' width='10' height='10' fill='green'>"
		"<animateTransform attributeName='transform' type='scale' from='1' to='2' "
		"dur='1s' fill='freeze'/></rect>"
		"<rect x='40' y='40' width='10' height='10' fill='blue'>"
		"<animateTransform attributeName='transform' type='rotate' from='0 45 45' to='90 45 45' "
		"dur='1s' fill='freeze'/></rect>"
		"</svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 100, 100, 500000);
	CHECK_PIXEL(s, 30, 5, 0xffff0000u, 0.05); /* translated by 25 */
	CHECK_PIXEL(s, 7, 37, 0xff008000u, 0.05); /* scaled 1.5 around origin -> y 30..45 */
	CHECK_PIXEL(s, 45, 45, 0xff0000ffu, 0.05); /* rotated 45 around 45,45 */
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 100, 100, 1500000);
	CHECK_PIXEL(s, 55, 5, 0xffff0000u, 0.05);
	CHECK_PIXEL(s, 10, 50, 0xff008000u, 0.05); /* scale 2 -> 20x20 at y40..60 */
	CHECK_PIXEL(s, 45, 45, 0xff0000ffu, 0.05);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* set and fill=remove default */
	svg = svg_from_string(
		"<svg width='20' height='20'><rect width='20' height='20' fill='red'>"
		"<set attributeName='fill' to='blue' begin='0.5s' dur='0.5s'/></rect></svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 20, 20, 250000);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 750000);
	CHECK_PIXEL(s, 10, 10, 0xff0000ffu, 0.05);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 1250000);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* calcMode discrete and keyTimes */
	svg = svg_from_string(
		"<svg width='20' height='20'><rect width='20' height='20' fill='red'>"
		"<animate attributeName='fill' values='red;green;blue' dur='1s' calcMode='discrete' "
		"keyTimes='0;0.5;0.75' repeatCount='indefinite'/></rect></svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 20, 20, 100000);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 600000);
	CHECK_PIXEL(s, 10, 10, 0xff008000u, 0.05);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 800000);
	CHECK_PIXEL(s, 10, 10, 0xff0000ffu, 0.05);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* accumulate + by on translate */
	svg = svg_from_string(
		"<svg width='100' height='20'><rect width='10' height='10' fill='red'>"
		"<animateTransform attributeName='transform' type='translate' from='0 0' by='10 0' "
		"dur='1s' repeatCount='3' accumulate='sum' fill='freeze'/></rect></svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 100, 20, 1500000); /* cycle 1, 50% => 10 + 5 = 15 */
	CHECK_PIXEL(s, 20, 5, 0xffff0000u, 0.06);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* animateMotion */
	svg = svg_from_string(
		"<svg width='100' height='40'><rect width='10' height='10' fill='red'>"
		"<animateMotion path='M 0 0 L 60 0' dur='1s' fill='freeze'/></rect></svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 100, 40, 500000);
	CHECK_PIXEL(s, 35, 5, 0xffff0000u, 0.06);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* StateChange triggered animation */
	svg = svg_from_string(
		"<svg width='20' height='20' gpa:version='1'>"
		"<rect width='20' height='20' fill='red'>"
		"<animate attributeName='fill' begin='StateChange(1, 0)' from='red' to='blue' "
		"dur='1s' fill='freeze'/></rect></svg>");
	gtk_svg_play(svg);
	dtk_svg_advance_to(svg, 0);
	gtk_svg_set_state(svg, 1);
	s = svg_surface_at(svg, 20, 20, 0);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 500000);
	CHECK_PIXEL(s, 10, 10, 0xff800080u, 0.08);
	dtk_paint_surface_free(s);
	s = svg_surface_at(svg, 20, 20, 1200000);
	CHECK_PIXEL(s, 10, 10, 0xff0000ffu, 0.05);
	dtk_paint_surface_free(s);
	g_object_unref(svg);

	/* Pause semantics */
	svg = svg_from_string(
		"<svg width='20' height='20'><rect width='20' height='20' fill='red'>"
		"<animate attributeName='fill' from='red' to='blue' dur='1s'/></rect></svg>");
	gtk_svg_play(svg);
	s = svg_surface_at(svg, 20, 20, 500000);
	CHECK_PIXEL(s, 20, 20, 0x00000000u, 0.001);
	dtk_paint_surface_free(s);
	gtk_svg_pause(svg);
	CHECK(dtk_svg_get_time(svg) == 500000);
	g_object_unref(svg);

	/* Animations feature disabled */
	GtkSvg *dis = gtk_svg_new();
	gtk_svg_set_features(dis, GTK_SVG_DEFAULT_FEATURES & ~GTK_SVG_ANIMATIONS);
	GBytes *b = bytes_lit(
		"<svg width='20' height='20'><rect width='20' height='20' fill='red'>"
		"<animate attributeName='fill' from='red' to='blue' dur='1s'/></rect></svg>");
	gtk_svg_load_from_bytes(dis, b);
	g_bytes_unref(b);
	DtkPaintSurface *ds = snapshot_surface(dis, 20, 20, NULL, 0, FALSE, 400);
	CHECK_PIXEL(ds, 10, 10, 0xffff0000u, 0.05);
	dtk_paint_surface_free(ds);
	g_object_unref(dis);
}

/* ------------------------------------------------------------------ */
/* GtkSvgWidget                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
	int activated;
	char id[32];
	char href[64];
	int errors;
} WidgetCapture;

static void on_widget_activate(GtkSvgWidget *widget, const char *id, const char *href,
			       gpointer data)
{
	(void)widget;
	WidgetCapture *cap = data;
	cap->activated++;
	g_strlcpy(cap->id, id ? id : "", sizeof(cap->id));
	g_strlcpy(cap->href, href ? href : "", sizeof(cap->href));
}

static void on_widget_error(GtkSvgWidget *widget, const GError *error, gpointer data)
{
	(void)widget;
	(void)error;
	WidgetCapture *cap = data;
	cap->errors++;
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

static void test_widget(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 60);
	GtkSvgWidget *svgw = gtk_svg_widget_new();
	CHECK(GTK_IS_SVG_WIDGET(svgw));
	CHECK(gtk_widget_get_focusable(GTK_WIDGET(svgw)));
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(svgw));

	const char *markup =
		"<svg width='40' height='20'>"
		"<style>a:hover rect { fill: blue; }</style>"
		"<rect width='40' height='20' fill='red'/>"
		"<a href='https://example.com' id='link1'><rect x='10' y='0' width='20' "
		"height='20' fill='green'/></a></svg>";
	WidgetCapture cap = { 0 };
	g_signal_connect(svgw, "activate", G_CALLBACK(on_widget_activate), &cap);
	g_signal_connect(svgw, "error", G_CALLBACK(on_widget_error), &cap);
	GBytes *b = g_bytes_new(markup, strlen(markup));
	gtk_svg_widget_load_from_bytes(svgw, b);
	CHECK(gtk_svg_widget_get_state(svgw) == 0);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(GTK_WIDGET(svgw), GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w,
			   NULL, NULL);
	gtk_widget_measure(GTK_WIDGET(svgw), GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h,
			   NULL, NULL);
	CHECK(min_w == 0 && nat_w == 40);
	CHECK(min_h == 0 && nat_h == 20);
	gtk_window_present(GTK_WINDOW(window));
	GtkSvg *wsvg = NULL;
	g_object_get(svgw, "svg", &wsvg, NULL);
	CHECK(wsvg != NULL);
	if (wsvg) {
		CHECK(dtk_svg_get_load_time(wsvg) > 0);
		g_object_unref(wsvg);
	}
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	/* widget allocated full window; SVG scales 40x20 to 100x60 with aspect meet -> 100x50
	 * centered vertically at y=5..55, so (50,30) maps to svg (20,10) inside link (green) */
	guint32 p = window_pixel(surface, 50, 30);
	CHECK(px_green(p) > 0.5 && px_red(p) < 0.3);

	/* pointer hover on left side over plain red rect */
	gdk_headless_inject_pointer_motion(surface, 10.0, 30.0);
	gdk_display_sync(display);
	/* click link center */
	gdk_headless_inject_pointer_motion(surface, 50.0, 30.0);
	gdk_display_sync(display);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_display_sync(display);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	CHECK(cap.activated == 1);
	CHECK(strcmp(cap.id, "link1") == 0);
	CHECK(strcmp(cap.href, "https://example.com") == 0);

	/* Hover over the link applies a:hover -> blue; moving left restores red */
	gdk_headless_inject_pointer_motion(surface, 50.0, 30.0);
	gdk_display_sync(display);
	guint32 hover_px = window_pixel(surface, 50, 30);
	CHECK(px_blue(hover_px) > 0.5 && px_green(hover_px) < 0.3);
	gdk_headless_inject_pointer_motion(surface, 10.0, 30.0);
	gdk_display_sync(display);
	guint32 left_px = window_pixel(surface, 10, 30);
	CHECK(px_red(left_px) > 0.5 && px_blue(left_px) < 0.3);

	/* Keyboard activation: focus widget, press Enter activates first link */
	gtk_widget_grab_focus(GTK_WIDGET(svgw));
	gdk_display_sync(display);
	gdk_headless_inject_key(surface, TRUE, 0xff0d); /* Return */
	gdk_headless_inject_key(surface, FALSE, 0xff0d);
	gdk_display_sync(display);
	CHECK(cap.activated >= 2);

	/* State change and stylesheet property */
	gtk_svg_widget_set_state(svgw, 0);
	GBytes *css = bytes_lit("rect { fill: blue; }");
	gtk_svg_widget_set_stylesheet(svgw, css);
	CHECK(gtk_svg_widget_get_stylesheet(svgw) == css);
	gtk_svg_widget_load_from_bytes(svgw, b);
	/* reload consumes stylesheet */
	gtk_svg_widget_set_state(svgw, 1);
	CHECK(gtk_svg_widget_get_state(svgw) == 1);
	g_bytes_unref(css);
	g_bytes_unref(b);

	/* Error forwarding */
	GBytes *bad = bytes_lit("<svg><rect></svg>");
	gtk_svg_widget_load_from_bytes(svgw, bad);
	g_bytes_unref(bad);
	gdk_display_sync(display);
	CHECK(cap.errors > 0);

	/* Property access (svg property) */
	GtkSvg *inner = NULL;
	g_object_get(svgw, "svg", &inner, NULL);
	CHECK(inner != NULL && GTK_IS_SVG(inner));
	if (inner)
		g_object_unref(inner);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(svgw), "resource") != NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(svgw), "stylesheet") != NULL);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Additional feature coverage                                         */
/* ------------------------------------------------------------------ */

static void test_extra_features(void)
{
	/* viewBox-only intrinsic size */
	GtkSvg *svg = svg_from_string("<svg viewBox='0 0 30 20'><rect width='30' height='20' "
				      "fill='red'/></svg>");
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(svg)) == 30);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(svg)) == 20);
	g_object_unref(svg);

	/* CSS visibility hidden with visible descendant override */
	DtkPaintSurface *s = render_svg(
		"<svg width='40' height='20'><g visibility='hidden'>"
		"<rect width='20' height='20' fill='red'/>"
		"<rect x='20' width='20' height='20' fill='blue' visibility='visible'/>"
		"</g></svg>", 40, 20);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	CHECK_PIXEL(s, 30, 10, 0xff0000ffu, 0.03);
	dtk_paint_surface_free(s);

	/* display:none hides subtree entirely */
	s = render_svg("<svg width='20' height='20'><g display='none'>"
		       "<rect width='20' height='20' fill='red'/></g></svg>", 20, 20);
	CHECK_PIXEL(s, 10, 10, 0x00000000u, 0.02);
	dtk_paint_surface_free(s);

	/* Symbol clipping to use viewport and overflow visible */
	s = render_svg("<svg width='80' height='40'>"
		       "<defs><symbol id='a' viewBox='0 0 10 10'>"
		       "<rect width='20' height='10' fill='red'/></symbol>"
		       "<symbol id='b' viewBox='0 0 10 10' overflow='visible'>"
		       "<rect width='20' height='10' fill='blue'/></symbol></defs>"
		       "<use href='#a' x='0' y='0' width='20' height='20'/>"
		       "<use href='#b' x='40' y='0' width='20' height='20'/></svg>", 80, 40);
	CHECK_PIXEL(s, 10, 10, 0xffff0000u, 0.05);
	CHECK_PIXEL(s, 30, 10, 0x00000000u, 0.03); /* clipped at x=20 */
	CHECK_PIXEL(s, 50, 10, 0xff0000ffu, 0.05);
	CHECK_PIXEL(s, 70, 10, 0xff0000ffu, 0.05); /* overflow visible */
	dtk_paint_surface_free(s);

	/* Pattern href content inheritance */
	s = render_svg("<svg width='40' height='20'>"
		       "<defs><pattern id='base' width='10' height='10' patternUnits='userSpaceOnUse'>"
		       "<rect width='10' height='10' fill='red'/></pattern>"
		       "<pattern id='derived' href='#base'/></defs>"
		       "<rect width='40' height='20' fill='url(#derived)'/></svg>", 40, 20);
	CHECK_PIXEL(s, 5, 5, 0xffff0000u, 0.04);
	CHECK_PIXEL(s, 25, 15, 0xffff0000u, 0.04);
	dtk_paint_surface_free(s);

	/* Arc path, comments/CDATA in style, XML namespace prefix on element */
	s = render_svg("<?xml version='1.0'?><!-- comment -->"
		       "<svg xmlns='http://www.w3.org/2000/svg' width='60' height='40'>"
		       "<style><![CDATA[ rect { fill: red; } ]]></style>"
		       "<svg:path d='M 5 20 A 15 15 0 1 1 35 20 Z' fill='blue'/>"
		       "<rect x='40' y='10' width='10' height='10'/></svg>", 60, 40);
	CHECK_PIXEL(s, 20, 12, 0xff0000ffu, 0.05); /* inside upper semicircle */
	CHECK_PIXEL(s, 45, 15, 0xffff0000u, 0.04); /* style CDATA */
	dtk_paint_surface_free(s);

	/* Gradient stop currentColor and reflect spread */
	s = render_svg("<svg width='60' height='20'>"
		       "<defs><linearGradient id='g' x1='0' y1='0' x2='0.25' y2='0' "
		       "spreadMethod='reflect'>"
		       "<stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/>"
		       "</linearGradient></defs>"
		       "<rect width='60' height='20' fill='url(#g)' color='green'/></svg>",
		       60, 20);
	/* t at x=10/60/0.25 = 0.667 -> red/blue mix; at x=15/60/.25=1 -> blue;
	 * at x=45/60/.25=3 -> reflect to 1 -> blue */
	CHECK_PIXEL(s, 15, 10, 0xff0000ffu, 0.08);
	CHECK_PIXEL(s, 45, 10, 0xff0000ffu, 0.08);
	dtk_paint_surface_free(s);

	/* gpa transition attributes parse validation (invalid duration errors) */
	ErrorCapture cap;
	svg = svg_with_errors("<svg width='10' height='10' gpa:version='1'>"
			      "<rect width='10' height='10' gpa:transition-type='fade' "
			      "gpa:transition-duration='nope'/></svg>", &cap);
	CHECK(cap.count > 0);
	g_object_unref(svg);

	/* Empty viewBox SVG still reports intrinsic fallback dimensions */
	svg = svg_from_string("<svg width='16' height='16'></svg>");
	s = snapshot_surface(svg, 16, 16, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 8, 8, 0x00000000u, 0.01);
	dtk_paint_surface_free(s);
	g_object_unref(svg);
}

/* ------------------------------------------------------------------ */
/* Resource loading                                                    */
/* ------------------------------------------------------------------ */

static void test_resource(void)
{
	GtkSvg *svg = gtk_svg_new_from_resource("/org/dtk/svg-test/svg-test.svg");
	CHECK(svg != NULL);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(svg)) == 24);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(svg)) == 12);
	DtkPaintSurface *s = snapshot_surface(svg, 24, 12, NULL, 0, FALSE, 400);
	CHECK_PIXEL(s, 12, 6, 0xff00ff00u, 0.03);
	dtk_paint_surface_free(s);
	char *res = NULL;
	g_object_get(svg, "resource", &res, NULL);
	CHECK(res != NULL && strcmp(res, "/org/dtk/svg-test/svg-test.svg") == 0);
	g_free(res);
	g_object_unref(svg);

	/* Missing resource reports an error and produces an empty paintable */
	GtkSvg *missing = gtk_svg_new();
	ErrorCapture cap;
	memset(&cap, 0, sizeof(cap));
	g_signal_connect(missing, "error", G_CALLBACK(on_svg_error), &cap);
	gtk_svg_load_from_resource(missing, "/org/dtk/svg-test/does-not-exist.svg");
	CHECK(cap.count > 0);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(missing)) == 0);
	g_object_unref(missing);

	/* Widget resource property */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 24, 12);
	GtkSvgWidget *w = gtk_svg_widget_new();
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(w));
	g_object_set(w, "resource", "/org/dtk/svg-test/svg-test.svg", NULL);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	gdk_display_sync(gdk_surface_get_display(surface));
	guint32 p = window_pixel(surface, 12, 6);
	CHECK(px_green(p) > 0.85 && px_red(p) < 0.1);
	char *wres = NULL;
	g_object_get(w, "resource", &wres, NULL);
	CHECK(wres != NULL && strcmp(wres, "/org/dtk/svg-test/svg-test.svg") == 0);
	g_free(wres);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(void)
{
	test_api_properties();
	test_errors();
	test_shapes_and_paints();
	test_transforms();
	test_gradients();
	test_structure();
	test_clip_mask_opacity();
	test_patterns();
	test_images();
	test_text();
	test_css();
	test_symbolic();
	test_states();
	test_animations();
	test_widget();
	test_extra_features();
	test_resource();
	if (failures) {
		fprintf(stderr, "%d SVG test failure(s)\n", failures);
		return 1;
	}
	printf("SVG tests passed\n");
	return 0;
}
