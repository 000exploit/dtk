/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless geometry/rasterization tests for DTK GSK paths, path builder,
 * path measure/point, stroke, fill, gradients and snapshot integration.
 */
#include <gsk/gsk.h>
#include <gtk/gtk.h>

#include "gsk-private.h"
#include "paint-private.h"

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

static guint32 px(const DtkPaintSurface *s, int x, int y)
{
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride +
						 (gsize)x * 4);
}

static void render_node(DtkPaintSurface *s, GskRenderNode *node)
{
	DtkPaintCanvas canvas;
	dtk_canvas_init(&canvas, s);
	dtk_gsk_render_node_draw(node, &canvas);
}

static GskRenderNode *color_node(GdkRGBA c, float x, float y, float w, float h)
{
	graphene_rect_t r = GRAPHENE_RECT_INIT(x, y, w, h);
	return gsk_color_node_new(&c, &r);
}

static GskRenderNode *fill_node(GskPath *path, GskFillRule rule, GdkRGBA c)
{
	graphene_rect_t b;
	if (!gsk_path_get_bounds(path, &b))
		b = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	GskRenderNode *child = gsk_color_node_new(&c, &b);
	GskRenderNode *node = gsk_fill_node_new(child, path, rule);
	gsk_render_node_unref(child);
	return node;
}

static GskRenderNode *stroke_node(GskPath *path, const GskStroke *st, GdkRGBA c)
{
	graphene_rect_t b;
	if (!gsk_path_get_stroke_bounds(path, st, &b))
		b = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	GskRenderNode *child = gsk_color_node_new(&c, &b);
	GskRenderNode *node = gsk_stroke_node_new(child, path, st);
	gsk_render_node_unref(child);
	return node;
}

static GskPath *parse_path(const char *s)
{
	GskPath *p = gsk_path_parse(s);
	CHECK(p != NULL);
	return p;
}

/* ------------------------------------------------------------------ */
/* Geometry, builder, parse/print, foreach                             */
/* ------------------------------------------------------------------ */

static void test_path_geometry(void)
{
	GskPathBuilder *b = gsk_path_builder_new();
	CHECK(!gsk_path_builder_get_current_point(b)->x);
	gsk_path_builder_move_to(b, 10, 10);
	gsk_path_builder_line_to(b, 30, 10);
	gsk_path_builder_line_to(b, 30, 20);
	gsk_path_builder_close(b);
	GskPath *p = gsk_path_builder_free_to_path(b);
	CHECK(!gsk_path_is_empty(p));
	CHECK(gsk_path_is_closed(p));
	graphene_rect_t bounds;
	CHECK(gsk_path_get_bounds(p, &bounds));
	CHECK(bounds.origin.x == 10 && bounds.origin.y == 10 &&
	      bounds.size.width == 20 && bounds.size.height == 10);
	CHECK(gsk_path_in_fill(p, &(graphene_point_t){ 20, 15 }, GSK_FILL_RULE_WINDING));
	CHECK(!gsk_path_in_fill(p, &(graphene_point_t){ 5, 5 }, GSK_FILL_RULE_WINDING));

	char *str = gsk_path_to_string(p);
	CHECK(str && strstr(str, "M 10 10") && strstr(str, "L 30 10") &&
	      strstr(str, "Z"));
	GskPath *parsed = gsk_path_parse(str);
	CHECK(parsed && gsk_path_equal(p, parsed));
	g_free(str);
	gsk_path_unref(parsed);
	gsk_path_unref(p);

	/* Empty and degenerate paths. */
	GskPath *empty = gsk_path_parse("");
	CHECK(empty && gsk_path_is_empty(empty));
	CHECK(!gsk_path_get_bounds(empty, &bounds));
	CHECK(bounds.size.width == 0 && bounds.size.height == 0);
	CHECK(!gsk_path_is_closed(empty));
	CHECK(!gsk_path_in_fill(empty, &(graphene_point_t){ 0, 0 }, GSK_FILL_RULE_WINDING));
	CHECK(gsk_path_parse("not a path") == NULL);
	CHECK(gsk_path_parse("M 10 10 L") == NULL);
	gsk_path_unref(empty);

	b = gsk_path_builder_new();
	gsk_path_builder_move_to(b, 7, 8);
	GskPath *dot = gsk_path_builder_free_to_path(b);
	CHECK(gsk_path_get_bounds(dot, &bounds));
	CHECK(bounds.origin.x == 7 && bounds.origin.y == 8 &&
	      bounds.size.width == 0 && bounds.size.height == 0);
	GskPathPoint pt;
	CHECK(gsk_path_get_start_point(dot, &pt));
	graphene_point_t pos;
	gsk_path_point_get_position(&pt, dot, &pos);
	CHECK(pos.x == 7 && pos.y == 8);
	gsk_path_unref(dot);

	/* Quadratic/cubic bounds and tight bounds. */
	GskPath *quad = parse_path("M 0 0 Q 50 100 100 0");
	CHECK(gsk_path_get_bounds(quad, &bounds));
	CHECK(bounds.origin.x == 0 && bounds.origin.y == 0 &&
	      bounds.size.width == 100 && bounds.size.height == 100);
	CHECK(gsk_path_get_tight_bounds(quad, &bounds));
	CHECK_NEAR(bounds.size.height, 50.0, 0.2);
	CHECK(gsk_path_in_fill(quad, &(graphene_point_t){ 50, 25 }, GSK_FILL_RULE_WINDING));
	CHECK(!gsk_path_in_fill(quad, &(graphene_point_t){ 50, 90 }, GSK_FILL_RULE_WINDING));
	gsk_path_unref(quad);

	GskPath *cubic = parse_path("M 0 0 C 0 50 100 50 100 0");
	CHECK(gsk_path_get_bounds(cubic, &bounds));
	CHECK(bounds.origin.x == 0 && bounds.origin.y == 0 &&
	      bounds.size.width == 100 && bounds.size.height == 50);
	CHECK(gsk_path_get_tight_bounds(cubic, &bounds));
	CHECK_NEAR(bounds.size.height, 37.5, 0.2);
	CHECK(gsk_path_in_fill(cubic, &(graphene_point_t){ 50, 20 }, GSK_FILL_RULE_WINDING));
	gsk_path_unref(cubic);

	/* Circle via builder: exact bounds, length, point. */
	b = gsk_path_builder_new();
	gsk_path_builder_add_circle(b, &(graphene_point_t){ 50, 50 }, 20.0f);
	GskPath *circle = gsk_path_builder_free_to_path(b);
	CHECK(gsk_path_is_closed(circle));
	CHECK(gsk_path_get_bounds(circle, &bounds));
	CHECK(bounds.origin.x == 30 && bounds.origin.y == 30 &&
	      bounds.size.width == 40 && bounds.size.height == 40);
	gsk_path_unref(circle);

	/* Rounded rect bounds and corner shape. */
	GskRoundedRect rr = GSK_ROUNDED_RECT_INIT(10, 10, 100, 200);
	for (int i = 0; i < 4; i++)
		rr.corner[i] = GRAPHENE_SIZE_INIT(10, 10);
	b = gsk_path_builder_new();
	gsk_path_builder_add_rounded_rect(b, &rr);
	GskPath *rrect = gsk_path_builder_free_to_path(b);
	CHECK(gsk_path_get_bounds(rrect, &bounds));
	CHECK(bounds.origin.x == 10 && bounds.origin.y == 10 &&
	      bounds.size.width == 100 && bounds.size.height == 200);
	CHECK(gsk_path_in_fill(rrect, &(graphene_point_t){ 60, 100 }, GSK_FILL_RULE_WINDING));
	CHECK(!gsk_path_in_fill(rrect, &(graphene_point_t){ 11, 11 }, GSK_FILL_RULE_WINDING));
	gsk_path_unref(rrect);

	/* SVG arc. */
	GskPath *arc = parse_path("M 10 50 A 40 40 0 0 1 90 50");
	GskPathMeasure *am = gsk_path_measure_new(arc);
	CHECK_NEAR(gsk_path_measure_get_length(am), M_PI * 40.0, 1.0);
	CHECK(gsk_path_measure_get_point(am, gsk_path_measure_get_length(am) / 2, &pt));
	gsk_path_point_get_position(&pt, arc, &pos);
	CHECK_NEAR(pos.x, 50.0, 0.5);
	CHECK(fabsf(pos.y - 50.0f) > 20.0f);
	CHECK(gsk_path_get_tight_bounds(arc, &bounds));
	CHECK_NEAR(bounds.size.width, 80.0, 0.5);
	gsk_path_measure_unref(am);
	gsk_path_unref(arc);

	/* Tangent arc / html arc constructors. */
	b = gsk_path_builder_new();
	gsk_path_builder_move_to(b, 0, 0);
	gsk_path_builder_arc_to(b, 50, 0, 50, 50);
	gsk_path_builder_html_arc_to(b, 50, 50, 0, 50, 10);
	GskPath *tangent = gsk_path_builder_free_to_path(b);
	CHECK(gsk_path_get_bounds(tangent, &bounds));
	CHECK(bounds.size.width > 49.0f && bounds.size.height > 49.0f);
	gsk_path_unref(tangent);

	/* Multiple contours and add/reverse path. */
	GskPath *multi = parse_path("M 0 0 L 10 0 M 0 10 L 10 10");
	CHECK(gsk_path_get_bounds(multi, &bounds));
	CHECK(bounds.origin.x == 0 && bounds.origin.y == 0 &&
	      bounds.size.width == 10 && bounds.size.height == 10);
	b = gsk_path_builder_new();
	gsk_path_builder_add_path(b, multi);
	GskPath *copy = gsk_path_builder_free_to_path(b);
	CHECK(gsk_path_equal(multi, copy));
	gsk_path_unref(copy);
	gsk_path_unref(multi);
}

static gboolean count_ops_cb(GskPathOperation op, const graphene_point_t *pts, gsize n_pts,
			     float weight, gpointer data)
{
	int *counts = data;
	(void)pts; (void)n_pts; (void)weight;
	counts[op]++;
	return TRUE;
}

static gboolean abort_ops_cb(GskPathOperation op, const graphene_point_t *pts, gsize n_pts,
			     float weight, gpointer data)
{
	int *calls = data;
	(void)op; (void)pts; (void)n_pts; (void)weight;
	(*calls)++;
	return *calls < 2;
}

static void test_path_segments_and_reverse(void)
{
	/* Split a line and a curve at measured points. */
	GskPath *line = parse_path("M 0 0 L 100 0");
	GskPathMeasure *m = gsk_path_measure_new(line);
	GskPathPoint a, b;
	CHECK(gsk_path_measure_get_point(m, 25.0f, &a));
	CHECK(gsk_path_measure_get_point(m, 75.0f, &b));
	GskPathBuilder *sb = gsk_path_builder_new();
	gsk_path_builder_add_segment(sb, line, &a, &b);
	GskPath *seg = gsk_path_builder_free_to_path(sb);
	graphene_rect_t sbounds;
	CHECK(gsk_path_get_bounds(seg, &sbounds));
	CHECK_NEAR(sbounds.origin.x, 25.0, 1e-3);
	CHECK_NEAR(sbounds.size.width, 50.0, 1e-3);
	GskPathMeasure *sm = gsk_path_measure_new(seg);
	CHECK_NEAR(gsk_path_measure_get_length(sm), 50.0, 1e-3);
	gsk_path_measure_unref(sm);
	gsk_path_unref(seg);
	gsk_path_measure_unref(m);
	gsk_path_unref(line);

	const char *curves[] = {
		"M 0 0 Q 50 100 100 0",
		"M 0 0 C 20 80 80 -40 100 0",
		"M 0 0 O 50 100 100 0 0.70710677",
	};
	for (guint i = 0; i < G_N_ELEMENTS(curves); i++) {
		GskPath *p = parse_path(curves[i]);
		GskPathMeasure *pm = gsk_path_measure_new_with_tolerance(p, 0.05f);
		float len = gsk_path_measure_get_length(pm);
		CHECK(len > 50.0f);
		GskPathPoint mid;
		CHECK(gsk_path_measure_get_point(pm, len * 0.5f, &mid));
		GskPathPoint s0, e0;
		CHECK(gsk_path_get_start_point(p, &s0));
		CHECK(gsk_path_get_end_point(p, &e0));
		GskPathBuilder *b1 = gsk_path_builder_new();
		gsk_path_builder_add_segment(b1, p, &s0, &mid);
		GskPath *p1 = gsk_path_builder_free_to_path(b1);
		GskPathBuilder *b2 = gsk_path_builder_new();
		gsk_path_builder_add_segment(b2, p, &mid, &e0);
		GskPath *p2 = gsk_path_builder_free_to_path(b2);
		GskPathMeasure *m1 = gsk_path_measure_new_with_tolerance(p1, 0.05f);
		GskPathMeasure *m2 = gsk_path_measure_new_with_tolerance(p2, 0.05f);
		float l1 = gsk_path_measure_get_length(m1);
		float l2 = gsk_path_measure_get_length(m2);
		CHECK_NEAR(l1 + l2, len, len * 0.02 + 0.1);
		gsk_path_measure_unref(m1);
		gsk_path_measure_unref(m2);
		gsk_path_unref(p1);
		gsk_path_unref(p2);
		gsk_path_measure_unref(pm);
		gsk_path_unref(p);
	}

	/* Roundtrip measure point -> distance on curves. */
	GskPath *wave = parse_path("M 0 0 C 20 80 80 -40 100 0");
	m = gsk_path_measure_new_with_tolerance(wave, 0.05f);
	float wlen = gsk_path_measure_get_length(m);
	for (int k = 1; k < 8; k++) {
		float d = wlen * (float)k / 8.0f;
		GskPathPoint pnt;
		CHECK(gsk_path_measure_get_point(m, d, &pnt));
		CHECK_NEAR(gsk_path_point_get_distance(&pnt, m), d, 0.5);
	}
	gsk_path_measure_unref(m);
	gsk_path_unref(wave);

	/* Reverse path. */
	GskPath *tri = parse_path("M 0 0 L 20 0 L 10 15 Z");
	GskPath *orig = gsk_path_parse("M 0 0 L 20 0 L 10 15 Z");
	GskPathBuilder *rb = gsk_path_builder_new();
	gsk_path_builder_add_reverse_path(rb, orig);
	GskPath *rev = gsk_path_builder_free_to_path(rb);
	CHECK(gsk_path_in_fill(rev, &(graphene_point_t){ 10, 5 }, GSK_FILL_RULE_WINDING));
	GskPathMeasure *om = gsk_path_measure_new(orig);
	GskPathMeasure *rm = gsk_path_measure_new(rev);
	CHECK_NEAR(gsk_path_measure_get_length(om), gsk_path_measure_get_length(rm), 0.02);
	gsk_path_measure_unref(om);
	gsk_path_measure_unref(rm);
	gsk_path_unref(orig);
	gsk_path_unref(rev);
	gsk_path_unref(tri);

	/* Circle exact stroke bounds. */
	GskPathBuilder *cb = gsk_path_builder_new();
	gsk_path_builder_add_circle(cb, &(graphene_point_t){ 10, 10 }, 5.0f);
	GskPath *circle = gsk_path_builder_free_to_path(cb);
	GskStroke *st = gsk_stroke_new(2.0f);
	graphene_rect_t bounds;
	CHECK(gsk_path_get_stroke_bounds(circle, st, &bounds));
	CHECK(bounds.origin.x == 4 && bounds.origin.y == 4 &&
	      bounds.size.width == 12 && bounds.size.height == 12);
	gsk_stroke_free(st);
	gsk_path_unref(circle);
}

static void test_parser_variants(void)
{
	GskPath *p = parse_path("M 0 0 h 20 v 20 h -20 z");
	graphene_rect_t b;
	CHECK(gsk_path_get_bounds(p, &b));
	CHECK(b.origin.x == 0 && b.origin.y == 0 && b.size.width == 20 && b.size.height == 20);
	CHECK(gsk_path_in_fill(p, &(graphene_point_t){ 10, 10 }, GSK_FILL_RULE_WINDING));
	gsk_path_unref(p);

	p = parse_path("m 10 10 l 10 0 0 10 -10 0 z");
	CHECK(gsk_path_get_bounds(p, &b));
	CHECK(b.origin.x == 10 && b.origin.y == 10 && b.size.width == 10 && b.size.height == 10);
	gsk_path_unref(p);

	/* Smooth cubic/quadratic reflection commands. */
	p = parse_path("M 0 0 C 10 20 20 20 30 0 S 50 -20 60 0");
	CHECK(gsk_path_get_bounds(p, &b));
	CHECK_NEAR(b.origin.x, 0.0, 1e-3);
	CHECK_NEAR(b.origin.x + b.size.width, 60.0, 1e-3);
	gsk_path_unref(p);
	p = parse_path("M 0 0 Q 15 20 30 0 T 60 0");
	CHECK(gsk_path_get_bounds(p, &b));
	CHECK_NEAR(b.origin.x + b.size.width, 60.0, 1e-3);
	gsk_path_unref(p);

	/* Elliptical arc with rotation and large/small sweep flags. */
	p = parse_path("M 10 10 A 20 10 30 0 0 50 10");
	CHECK(p != NULL);
	CHECK(gsk_path_get_bounds(p, &b));
	CHECK(b.size.width >= 40.0f);
	gsk_path_unref(p);

	/* Relative arc, conic extension and multiple subpaths. */
	p = parse_path("M 0 0 a 10 10 0 0 1 20 0 o 10 10 20 0 0.7071 m 0 20 l 10 0");
	CHECK(p != NULL);
	CHECK(gsk_path_get_bounds(p, &b));
	CHECK(b.size.width >= 40 && b.size.height >= 20);
	gsk_path_unref(p);
}

static void test_path_foreach(void)
{
	GskPath *p = parse_path("M 0 0 Q 10 20 20 0 C 30 -20 40 20 50 0 Z");
	int counts[6] = { 0 };
	CHECK(gsk_path_foreach(p, GSK_PATH_FOREACH_ALLOW_QUAD | GSK_PATH_FOREACH_ALLOW_CUBIC |
			      GSK_PATH_FOREACH_ALLOW_CONIC, count_ops_cb, counts));
	CHECK(counts[GSK_PATH_MOVE] == 1);
	CHECK(counts[GSK_PATH_QUAD] == 1);
	CHECK(counts[GSK_PATH_CUBIC] == 1);
	CHECK(counts[GSK_PATH_CLOSE] == 1);
	memset(counts, 0, sizeof(counts));
	CHECK(gsk_path_foreach(p, GSK_PATH_FOREACH_ALLOW_ONLY_LINES, count_ops_cb, counts));
	CHECK(counts[GSK_PATH_QUAD] == 0 && counts[GSK_PATH_CUBIC] == 0);
	CHECK(counts[GSK_PATH_LINE] > 4);
	CHECK(counts[GSK_PATH_MOVE] == 1 && counts[GSK_PATH_CLOSE] == 1);
	int calls = 0;
	CHECK(!gsk_path_foreach(p, GSK_PATH_FOREACH_ALLOW_ONLY_LINES, abort_ops_cb, &calls));
	CHECK(calls == 2);
	gsk_path_unref(p);
}

/* ------------------------------------------------------------------ */
/* Path measure and points                                             */
/* ------------------------------------------------------------------ */

static void test_path_measure(void)
{
	GskPath *p = parse_path("M 10 20 L 110 20");
	GskPathMeasure *m = gsk_path_measure_new(p);
	CHECK(gsk_path_measure_get_path(m) == p);
	CHECK_NEAR(gsk_path_measure_get_tolerance(m), 0.5, 1e-6);
	CHECK_NEAR(gsk_path_measure_get_length(m), 100.0, 1e-4);

	GskPathPoint pt;
	CHECK(gsk_path_measure_get_point(m, 25.0, &pt));
	graphene_point_t pos;
	gsk_path_point_get_position(&pt, p, &pos);
	CHECK_NEAR(pos.x, 35.0, 1e-3);
	CHECK_NEAR(pos.y, 20.0, 1e-3);
	CHECK_NEAR(gsk_path_point_get_distance(&pt, m), 25.0, 1e-3);

	graphene_vec2_t tan;
	gsk_path_point_get_tangent(&pt, p, GSK_PATH_FROM_START, &tan);
	CHECK_NEAR(tan.value[0], 1.0, 1e-5);
	CHECK_NEAR(tan.value[1], 0.0, 1e-5);
	CHECK_NEAR(gsk_path_point_get_rotation(&pt, p, GSK_PATH_FROM_START), 0.0, 1e-3);
	gsk_path_point_get_tangent(&pt, p, GSK_PATH_TO_START, &tan);
	CHECK_NEAR(tan.value[0], -1.0, 1e-5);

	CHECK(gsk_path_get_start_point(p, &pt));
	gsk_path_point_get_position(&pt, p, &pos);
	CHECK(pos.x == 10 && pos.y == 20);
	CHECK(gsk_path_point_get_distance(&pt, m) == 0.0f);
	CHECK(gsk_path_get_end_point(p, &pt));
	gsk_path_point_get_position(&pt, p, &pos);
	CHECK(pos.x == 110 && pos.y == 20);
	CHECK_NEAR(gsk_path_point_get_distance(&pt, m), 100.0, 1e-4);
	gsk_path_point_get_tangent(&pt, p, GSK_PATH_FROM_END, &tan);
	CHECK_NEAR(tan.value[0], -1.0, 1e-5);
	CHECK_NEAR(fabsf(gsk_path_point_get_rotation(&pt, p, GSK_PATH_FROM_END)), 180.0, 1e-3);

	/* Clamp distances. */
	CHECK(gsk_path_measure_get_point(m, -50.0f, &pt));
	gsk_path_point_get_position(&pt, p, &pos);
	CHECK_NEAR(pos.x, 10.0, 1e-3);
	CHECK(gsk_path_measure_get_point(m, 1000.0f, &pt));
	gsk_path_point_get_position(&pt, p, &pos);
	CHECK_NEAR(pos.x, 110.0, 1e-3);

	/* Next/previous and point comparisons. */
	GskPathPoint a, b;
	CHECK(gsk_path_get_start_point(p, &a));
	b = a;
	CHECK(gsk_path_get_next(p, &b));
	CHECK(gsk_path_get_end_point(p, &a));
	CHECK(gsk_path_point_equal(&a, &b));
	CHECK(gsk_path_point_compare(&a, &b) == 0);
	CHECK(gsk_path_get_previous(p, &a));
	CHECK(!gsk_path_point_equal(&a, &b));
	GskPathPoint *cp = gsk_path_point_copy(&a);
	CHECK(gsk_path_point_equal(cp, &a));
	gsk_path_point_free(cp);

	/* Closest point. */
	GskPathPoint closest;
	float dist = 0;
	CHECK(gsk_path_get_closest_point(p, &(graphene_point_t){ 60, 50 }, 100.0f,
					 &closest, &dist));
	CHECK_NEAR(dist, 30.0, 1e-3);
	gsk_path_point_get_position(&closest, p, &pos);
	CHECK_NEAR(pos.x, 60.0, 1e-3);
	CHECK_NEAR(pos.y, 20.0, 1e-3);
	CHECK(!gsk_path_get_closest_point(p, &(graphene_point_t){ 60, 50 }, 10.0f,
					  &closest, NULL));

	gsk_path_measure_unref(m);
	m = gsk_path_measure_new_with_tolerance(p, 0.01f);
	CHECK_NEAR(gsk_path_measure_get_tolerance(m), 0.01, 1e-6);
	gsk_path_measure_unref(m);
	gsk_path_unref(p);

	/* Multi-contour measure. */
	GskPath *multi = parse_path("M 0 0 L 10 0 M 0 10 L 10 10");
	m = gsk_path_measure_new(multi);
	CHECK_NEAR(gsk_path_measure_get_length(m), 20.0, 1e-4);
	CHECK(gsk_path_measure_get_point(m, 15.0, &pt));
	CHECK(pt.contour == 1);
	gsk_path_point_get_position(&pt, multi, &pos);
	CHECK_NEAR(pos.x, 5.0, 1e-3);
	CHECK_NEAR(pos.y, 10.0, 1e-3);
	CHECK_NEAR(gsk_path_point_get_distance(&pt, m), 15.0, 1e-3);
	gsk_path_measure_unref(m);
	gsk_path_unref(multi);

	/* Circle length and curvature. */
	GskPathBuilder *cb = gsk_path_builder_new();
	gsk_path_builder_add_circle(cb, &(graphene_point_t){ 0, 0 }, 10.0f);
	GskPath *circle = gsk_path_builder_free_to_path(cb);
	m = gsk_path_measure_new_with_tolerance(circle, 0.05f);
	CHECK_NEAR(gsk_path_measure_get_length(m), 2.0 * M_PI * 10.0, 0.15);
	CHECK(gsk_path_measure_get_point(m, (float)(M_PI * 10.0), &pt));
	gsk_path_point_get_position(&pt, circle, &pos);
	CHECK(fabsf(pos.x) < 1.0f || fabsf(fabsf(pos.x) - 10.0f) < 1.0f);
	float k = gsk_path_point_get_curvature(&pt, circle, GSK_PATH_FROM_START, NULL);
	CHECK_NEAR(fabsf(k), 0.1f, 0.02f);
	gsk_path_measure_unref(m);
	gsk_path_unref(circle);
}

/* ------------------------------------------------------------------ */
/* Fill and stroke rendering                                           */
/* ------------------------------------------------------------------ */

static void test_fill_render(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(64, 64, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	GskPath *outer = parse_path("M 8 8 H 56 V 56 H 8 Z M 20 20 H 44 V 44 H 20 Z");
	GskRenderNode *node = fill_node(outer, GSK_FILL_RULE_WINDING,
					(GdkRGBA){ 1, 0, 0, 1 });
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(px(s, 12, 12) == 0xffff0000u);
	CHECK(px(s, 32, 32) == 0xffff0000u); /* winding fills the inner contour */
	CHECK(dtk_argb_a(px(s, 4, 4)) == 0);

	dtk_paint_surface_clear(s, 0);
	node = fill_node(outer, GSK_FILL_RULE_EVEN_ODD, (GdkRGBA){ 0, 1, 0, 1 });
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(px(s, 12, 12) == 0xff00ff00u);
	CHECK(dtk_argb_a(px(s, 32, 32)) == 0); /* hole */
	CHECK(dtk_argb_a(px(s, 4, 4)) == 0);
	gsk_path_unref(outer);

	/* Anti-aliased circle edge. */
	GskPathBuilder *b = gsk_path_builder_new();
	gsk_path_builder_add_circle(b, &(graphene_point_t){ 32, 32 }, 20.0f);
	GskPath *circle = gsk_path_builder_free_to_path(b);
	dtk_paint_surface_clear(s, 0);
	node = fill_node(circle, GSK_FILL_RULE_WINDING, (GdkRGBA){ 1, 1, 1, 1 });
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(px(s, 32, 32) == 0xffffffffu);
	CHECK(dtk_argb_a(px(s, 4, 4)) == 0);
	int partial = 0;
	for (int y = 0; y < 64; y++)
		for (int x = 0; x < 64; x++) {
			guint32 a = dtk_argb_a(px(s, x, y));
			if (a > 0 && a < 255)
				partial++;
		}
	CHECK(partial > 20);
	gsk_path_unref(circle);
	dtk_paint_surface_free(s);
}

static void test_stroke_render(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(64, 64, DTK_PAINT_ARGB8888);
	GskPath *line = parse_path("M 10 32 L 54 32");
	GdkRGBA red = { 1, 0, 0, 1 };

	/* Butt cap. */
	GskStroke *st = gsk_stroke_new(6.0f);
	CHECK(gsk_stroke_get_line_cap(st) == GSK_LINE_CAP_BUTT);
	CHECK(gsk_stroke_get_line_join(st) == GSK_LINE_JOIN_MITER);
	CHECK_NEAR(gsk_stroke_get_miter_limit(st), 4.0, 1e-6);
	dtk_paint_surface_clear(s, 0);
	GskRenderNode *node = stroke_node(line, st, red);
	CHECK(gsk_stroke_node_get_child(node) != NULL);
	CHECK(gsk_stroke_node_get_path(node) == line);
	CHECK(gsk_stroke_get_line_width(gsk_stroke_node_get_stroke(node)) == 6.0f);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(px(s, 32, 32) == 0xffff0000u);
	CHECK(px(s, 32, 30) == 0xffff0000u);
	CHECK(dtk_argb_a(px(s, 32, 28)) == 0);
	CHECK(dtk_argb_a(px(s, 32, 36)) == 0);
	CHECK(dtk_argb_a(px(s, 9, 32)) == 0);
	CHECK(px(s, 10, 32) == 0xffff0000u);

	/* Round cap extends half width past the endpoint. */
	GskStroke *round_st = gsk_stroke_copy(st);
	gsk_stroke_set_line_cap(round_st, GSK_LINE_CAP_ROUND);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(line, round_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 8, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 5, 32)) == 0);

	/* Square cap extends half width as well, with a square corner. */
	GskStroke *square_st = gsk_stroke_copy(st);
	gsk_stroke_set_line_cap(square_st, GSK_LINE_CAP_SQUARE);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(line, square_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 7, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 6, 32)) == 0);
	CHECK(dtk_argb_a(px(s, 56, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 57, 32)) == 0);
	gsk_stroke_free(round_st);
	gsk_stroke_free(square_st);

	/* Miter / bevel / miter-limit joins. */
	GskPath *corner = parse_path("M 20 20 L 40 20 L 40 40");
	GskStroke *join_st = gsk_stroke_new(12.0f);
	gsk_stroke_set_miter_limit(join_st, 4.0f);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(corner, join_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 43, 16)) == 255); /* miter tip region */
	CHECK(dtk_argb_a(px(s, 30, 20)) == 255);

	GskStroke *bevel_st = gsk_stroke_copy(join_st);
	gsk_stroke_set_line_join(bevel_st, GSK_LINE_JOIN_BEVEL);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(corner, bevel_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 43, 16)) == 0);
	CHECK(dtk_argb_a(px(s, 28, 18)) == 255);

	GskStroke *limit_st = gsk_stroke_copy(join_st);
	gsk_stroke_set_miter_limit(limit_st, 1.0f);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(corner, limit_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 43, 16)) == 0);

	GskStroke *round_join = gsk_stroke_copy(join_st);
	gsk_stroke_set_line_join(round_join, GSK_LINE_JOIN_ROUND);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(corner, round_join, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 43, 16)) == 255);
	gsk_stroke_free(join_st);
	gsk_stroke_free(bevel_st);
	gsk_stroke_free(limit_st);
	gsk_stroke_free(round_join);
	gsk_path_unref(corner);

	/* Dashed line. */
	GskStroke *dash = gsk_stroke_new(4.0f);
	float pattern[2] = { 6.0f, 6.0f };
	gsk_stroke_set_dash(dash, pattern, 2);
	gsize n_dash = 0;
	const float *got = gsk_stroke_get_dash(dash, &n_dash);
	CHECK(n_dash == 2 && got && got[0] == 6.0f && got[1] == 6.0f);
	CHECK_NEAR(gsk_stroke_get_dash_offset(dash), 0.0, 1e-6);
	GskPath *dline = parse_path("M 5 32 L 59 32");
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(dline, dash, (GdkRGBA){ 0, 0, 1, 1 });
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 8, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 14, 32)) == 0);
	CHECK(dtk_argb_a(px(s, 20, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 26, 32)) == 0);
	CHECK(dtk_argb_a(px(s, 56, 32)) == 255);

	gsk_stroke_set_dash_offset(dash, 3.0f);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(dline, dash, (GdkRGBA){ 0, 0, 1, 1 });
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 6, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 11, 32)) == 0);
	CHECK(dtk_argb_a(px(s, 17, 32)) == 255);
	CHECK_NEAR(gsk_stroke_get_dash_offset(dash), 3.0, 1e-6);
	gsk_stroke_free(dash);
	gsk_path_unref(dline);

	/* Zero-length square cap dot (circle radius 0 path). */
	GskPathBuilder *b = gsk_path_builder_new();
	gsk_path_builder_add_circle(b, &(graphene_point_t){ 32, 32 }, 0.0f);
	GskPath *zdot = gsk_path_builder_free_to_path(b);
	GskStroke *dot_st = gsk_stroke_new(8.0f);
	gsk_stroke_set_line_cap(dot_st, GSK_LINE_CAP_SQUARE);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(zdot, dot_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 32, 32)) == 255);
	CHECK(dtk_argb_a(px(s, 28, 28)) == 255);
	CHECK(dtk_argb_a(px(s, 27, 32)) == 0);
	gsk_stroke_set_line_cap(dot_st, GSK_LINE_CAP_BUTT);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(zdot, dot_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 32, 32)) == 0);
	gsk_stroke_free(dot_st);
	gsk_path_unref(zdot);

	/* Closed stroke has joins instead of caps. */
	GskPath *ring = parse_path("M 12 32 H 52 V 52 H 12 Z");
	GskStroke *ring_st = gsk_stroke_new(4.0f);
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(ring, ring_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	CHECK(dtk_argb_a(px(s, 32, 42)) == 0);
	CHECK(dtk_argb_a(px(s, 32, 32)) == 255);
	gsk_stroke_free(ring_st);
	gsk_path_unref(ring);

	/* Huge dash array is safe. */
	gsize huge_n = 4096;
	float *huge = g_new(float, huge_n);
	for (gsize i = 0; i < huge_n; i++)
		huge[i] = (i & 1) ? 100000.0f : 1.0f;
	GskStroke *huge_st = gsk_stroke_new(2.0f);
	gsk_stroke_set_dash(huge_st, huge, huge_n);
	const float *got_huge = gsk_stroke_get_dash(huge_st, &n_dash);
	CHECK(got_huge != NULL && n_dash == huge_n &&
	      got_huge[0] == huge[0] && got_huge[huge_n - 1] == huge[huge_n - 1]);
	GskPath *hpath = parse_path("M 0 0 L 10 0");
	dtk_paint_surface_clear(s, 0);
	node = stroke_node(hpath, huge_st, red);
	render_node(s, node);
	gsk_render_node_unref(node);
	gsk_path_unref(hpath);
	gsk_stroke_free(huge_st);
	g_free(huge);

	gsk_stroke_free(st);
	gsk_path_unref(line);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Gradients                                                           */
/* ------------------------------------------------------------------ */

static guint32 render_gradient_pixel(GskRenderNode *grad, int x, int y)
{
	DtkPaintSurface *s = dtk_paint_surface_new(100, 100, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	render_node(s, grad);
	guint32 p = px(s, x, y);
	dtk_paint_surface_free(s);
	return p;
}

static void test_gradients(void)
{
	GskColorStop rgb[2] = {
		{ 0.0f, { 1, 0, 0, 1 } },
		{ 1.0f, { 0, 0, 1, 1 } },
	};
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 100, 20);

	/* Linear gradient sampling and getters. */
	GskRenderNode *lin = gsk_linear_gradient_node_new(
		&bounds, &(graphene_point_t){ 0, 0 }, &(graphene_point_t){ 100, 0 },
		rgb, 2);
	CHECK(lin != NULL);
	CHECK(gsk_render_node_get_node_type(lin) == GSK_LINEAR_GRADIENT_NODE);
	CHECK(gsk_linear_gradient_node_get_n_color_stops(lin) == 2);
	gsize nstops = 0;
	const GskColorStop *stops = gsk_linear_gradient_node_get_color_stops(lin, &nstops);
	CHECK(stops && nstops == 2 && stops[0].offset == 0.0f);
	CHECK(gsk_linear_gradient_node_get_start(lin)->x == 0);
	CHECK(gsk_linear_gradient_node_get_end(lin)->x == 100);
	CHECK(gsk_linear_gradient_node_get_snap(lin) == GSK_RECT_SNAP_NONE);
	guint32 p0 = render_gradient_pixel(lin, 1, 10);
	guint32 p1 = render_gradient_pixel(lin, 50, 10);
	guint32 p2 = render_gradient_pixel(lin, 98, 10);
	CHECK(dtk_argb_a(p0) == 255 && dtk_argb_r(p0) > 240 && dtk_argb_b(p0) < 15);
	CHECK(dtk_argb_r(p1) > 118 && dtk_argb_r(p1) < 138 &&
	      dtk_argb_b(p1) > 118 && dtk_argb_b(p1) < 138);
	CHECK(dtk_argb_b(p2) > 240 && dtk_argb_r(p2) < 15);
	/* Outside bounds is untouched. */
	CHECK(render_gradient_pixel(lin, 50, 50) == 0);
	gsk_render_node_unref(lin);

	/* Stop clamping: first/last colors extend beyond stop range. */
	GskColorStop clamped[2] = {
		{ 0.25f, { 0, 0, 0, 1 } },
		{ 0.75f, { 1, 1, 1, 1 } },
	};
	lin = gsk_linear_gradient_node_new(&bounds, &(graphene_point_t){ 0, 0 },
					   &(graphene_point_t){ 100, 0 }, clamped, 2);
	CHECK(render_gradient_pixel(lin, 5, 10) == 0xff000000u);
	CHECK(render_gradient_pixel(lin, 95, 10) == 0xffffffffu);
	guint32 mid = render_gradient_pixel(lin, 50, 10);
	CHECK(dtk_argb_r(mid) > 120 && dtk_argb_r(mid) < 136);
	gsk_render_node_unref(lin);

	/* Premultiplied interpolation of alpha. */
	GskColorStop fade[2] = {
		{ 0.0f, { 1, 0, 0, 1 } },
		{ 1.0f, { 0, 0, 1, 0 } },
	};
	lin = gsk_linear_gradient_node_new(&bounds, &(graphene_point_t){ 0, 0 },
					   &(graphene_point_t){ 100, 0 }, fade, 2);
	guint32 half = render_gradient_pixel(lin, 50, 10);
	CHECK_NEAR(dtk_argb_a(half), 128.0, 4.0);
	CHECK_NEAR(dtk_argb_r(half), 128.0, 4.0);
	CHECK(dtk_argb_b(half) <= 2);
	CHECK(dtk_argb_r(half) >= dtk_argb_b(half)); /* premultiplied red */
	gsk_render_node_unref(lin);

	/* Repeating linear gradient: period equals gradient vector length. */
	GskRenderNode *rlin = gsk_repeating_linear_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 100, 20),
		&(graphene_point_t){ 0, 0 }, &(graphene_point_t){ 20, 0 }, rgb, 2);
	CHECK(gsk_render_node_get_node_type(rlin) == GSK_REPEATING_LINEAR_GRADIENT_NODE);
	guint32 a1 = render_gradient_pixel(rlin, 2, 10);
	guint32 a2 = render_gradient_pixel(rlin, 22, 10);
	guint32 b1 = render_gradient_pixel(rlin, 12, 10);
	guint32 b2 = render_gradient_pixel(rlin, 32, 10);
	CHECK(dtk_argb_r(a1) > 220 && dtk_argb_b(a1) < 35);
	CHECK(abs((int)dtk_argb_r(a1) - (int)dtk_argb_r(a2)) < 8);
	CHECK(dtk_argb_r(b1) > 60 && dtk_argb_r(b1) < 200);
	CHECK(abs((int)dtk_argb_r(b1) - (int)dtk_argb_r(b2)) < 8);
	gsk_render_node_unref(rlin);

	/* Radial gradient. */
	GskColorStop bw[2] = {
		{ 0.0f, { 1, 1, 1, 1 } },
		{ 1.0f, { 0, 0, 0, 1 } },
	};
	GskRenderNode *rad = gsk_radial_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 80, 80),
		&(graphene_point_t){ 40, 40 }, 30.0f, 20.0f, 0.0f, 1.0f, bw, 2);
	CHECK(rad && gsk_render_node_get_node_type(rad) == GSK_RADIAL_GRADIENT_NODE);
	CHECK(gsk_radial_gradient_node_get_center(rad)->x == 40);
	CHECK(gsk_radial_gradient_node_get_hradius(rad) == 30.0f);
	CHECK(gsk_radial_gradient_node_get_vradius(rad) == 20.0f);
	CHECK(gsk_radial_gradient_node_get_start(rad) == 0.0f);
	CHECK(gsk_radial_gradient_node_get_end(rad) == 1.0f);
	guint32 center = render_gradient_pixel(rad, 40, 40);
	guint32 rx = render_gradient_pixel(rad, 55, 40); /* 15/30 = 0.5 */
	guint32 ry = render_gradient_pixel(rad, 40, 50); /* 10/20 = 0.5 */
	guint32 corner = render_gradient_pixel(rad, 78, 78);
	CHECK(dtk_argb_r(center) > 245);
	CHECK_NEAR(dtk_argb_r(rx), 128.0, 8.0);
	CHECK_NEAR(dtk_argb_r(ry), 128.0, 8.0);
	CHECK(dtk_argb_r(corner) < 10);
	gsk_render_node_unref(rad);

	/* Radial start/end fractions. */
	GskRenderNode *rad2 = gsk_radial_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 80, 80),
		&(graphene_point_t){ 40, 40 }, 40.0f, 40.0f, 0.5f, 1.0f, rgb, 2);
	guint32 inner = render_gradient_pixel(rad2, 45, 40); /* r=0.125 < 0.5 */
	guint32 outer = render_gradient_pixel(rad2, 79, 40); /* near r=1 */
	CHECK(dtk_argb_r(inner) > 245 && dtk_argb_b(inner) < 10);
	CHECK(dtk_argb_b(outer) > 220 && dtk_argb_r(outer) < 35);
	gsk_render_node_unref(rad2);

	/* Repeating radial gradient wraps t into [0,1). */
	GskRenderNode *rrad = gsk_repeating_radial_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 80, 80),
		&(graphene_point_t){ 40, 40 }, 40.0f, 40.0f, 0.0f, 0.5f, rgb, 2);
	CHECK(gsk_render_node_get_node_type(rrad) == GSK_REPEATING_RADIAL_GRADIENT_NODE);
	guint32 r1 = render_gradient_pixel(rrad, 50, 40); /* r=.25 -> t=.5 */
	guint32 r2 = render_gradient_pixel(rrad, 70, 40); /* r=.75 -> t=1.5 -> .5 */
	CHECK_NEAR(dtk_argb_r(r1), dtk_argb_r(r2), 8.0);
	CHECK(dtk_argb_r(r1) > 60 && dtk_argb_r(r1) < 200);
	gsk_render_node_unref(rrad);

	/* Conic gradient orientation and getters. */
	GskRenderNode *conic = gsk_conic_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 80, 80),
		&(graphene_point_t){ 40, 40 }, 0.0f, rgb, 2);
	CHECK(conic && gsk_render_node_get_node_type(conic) == GSK_CONIC_GRADIENT_NODE);
	CHECK_NEAR(gsk_conic_gradient_node_get_angle(conic), M_PI / 2.0, 1e-4);
	CHECK_NEAR(gsk_conic_gradient_node_get_rotation(conic), 0.0, 1e-6);
	guint32 top = render_gradient_pixel(conic, 40, 10);
	guint32 right = render_gradient_pixel(conic, 70, 40);
	guint32 bottom = render_gradient_pixel(conic, 40, 70);
	guint32 left = render_gradient_pixel(conic, 10, 40);
	CHECK(dtk_argb_r(top) > 240 && dtk_argb_b(top) < 15);
	CHECK(dtk_argb_r(right) > 170 && dtk_argb_r(right) < 205 &&
	      dtk_argb_b(right) > 55 && dtk_argb_b(right) < 90);
	CHECK(dtk_argb_r(bottom) > 118 && dtk_argb_r(bottom) < 138 &&
	      dtk_argb_b(bottom) > 118 && dtk_argb_b(bottom) < 138);
	CHECK(dtk_argb_b(left) > 170 && dtk_argb_b(left) < 205 &&
	      dtk_argb_r(left) > 55 && dtk_argb_r(left) < 90);
	gsk_render_node_unref(conic);

	/* Rotation 90 degrees starts at the right. */
	conic = gsk_conic_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 80, 80),
		&(graphene_point_t){ 40, 40 }, 90.0f, rgb, 2);
	top = render_gradient_pixel(conic, 40, 10);
	right = render_gradient_pixel(conic, 70, 40);
	CHECK(dtk_argb_r(right) > 240 && dtk_argb_b(right) < 15);
	CHECK(dtk_argb_b(top) > 170 && dtk_argb_b(top) < 205);
	gsk_render_node_unref(conic);

	/* Unsorted/out-of-range stops are normalized. */
	GskColorStop unsorted[3] = {
		{ 2.0f, { 0, 0, 1, 1 } },
		{ -1.0f, { 1, 0, 0, 1 } },
		{ 0.5f, { 0, 1, 0, 1 } },
	};
	GskRenderNode *us = gsk_linear_gradient_node_new(
		&bounds, &(graphene_point_t){ 0, 0 }, &(graphene_point_t){ 100, 0 },
		unsorted, 3);
	CHECK(us != NULL);
	gsize n_us = 0;
	const GskColorStop *us_stops = gsk_linear_gradient_node_get_color_stops(us, &n_us);
	CHECK(us_stops && n_us == 3);
	CHECK(us_stops[0].offset == 0.0f && us_stops[1].offset == 0.5f &&
	      us_stops[2].offset == 1.0f);
	guint32 us0 = render_gradient_pixel(us, 5, 10);
	guint32 us1 = render_gradient_pixel(us, 50, 10);
	guint32 us2 = render_gradient_pixel(us, 95, 10);
	CHECK(dtk_argb_r(us0) > 200 && dtk_argb_b(us0) < 40);
	CHECK(dtk_argb_g(us1) > 200 && dtk_argb_r(us1) < 40);
	CHECK(dtk_argb_b(us2) > 200 && dtk_argb_g(us2) < 40);
	gsk_render_node_unref(us);

	/* Arbitrary child node (container of two colors) clipped by fill path
	 * exercises the offscreen-child fallback. */
	{
		GskPathBuilder *cb = gsk_path_builder_new();
		gsk_path_builder_add_circle(cb, &(graphene_point_t){ 32, 32 }, 20.0f);
		GskPath *clip_circle = gsk_path_builder_free_to_path(cb);
		GskRenderNode *left = color_node((GdkRGBA){ 1, 0, 0, 1 }, 0, 0, 32, 64);
		GskRenderNode *right = color_node((GdkRGBA){ 0, 0, 1, 1 }, 32, 0, 32, 64);
		GskRenderNode *children[2] = { left, right };
		GskRenderNode *cont = gsk_container_node_new(children, 2);
		gsk_render_node_unref(left);
		gsk_render_node_unref(right);
		GskRenderNode *clipped = gsk_fill_node_new(cont, clip_circle,
							   GSK_FILL_RULE_WINDING);
		gsk_render_node_unref(cont);
		DtkPaintSurface *fs = dtk_paint_surface_new(64, 64, DTK_PAINT_ARGB8888);
		dtk_paint_surface_clear(fs, 0);
		render_node(fs, clipped);
		CHECK(px(fs, 25, 32) == 0xffff0000u);
		CHECK(px(fs, 40, 32) == 0xff0000ffu);
		CHECK(dtk_argb_a(px(fs, 14, 14)) == 0);
		CHECK(dtk_argb_a(px(fs, 2, 2)) == 0);
		gsk_render_node_unref(clipped);
		dtk_paint_surface_free(fs);
		gsk_path_unref(clip_circle);
	}

	/* Gradient child clipped by a fill path: outside the circle is clear. */
	GskPathBuilder *b = gsk_path_builder_new();
	gsk_path_builder_add_circle(b, &(graphene_point_t){ 50, 50 }, 25.0f);
	GskPath *circle = gsk_path_builder_free_to_path(b);
	GskRenderNode *grad = gsk_linear_gradient_node_new(
		&GRAPHENE_RECT_INIT(0, 0, 100, 100),
		&(graphene_point_t){ 25, 50 }, &(graphene_point_t){ 75, 50 }, rgb, 2);
	GskRenderNode *fill = gsk_fill_node_new(grad, circle, GSK_FILL_RULE_WINDING);
	gsk_render_node_unref(grad);
	CHECK(fill != NULL);
	CHECK(gsk_fill_node_get_path(fill) == circle);
	CHECK(gsk_fill_node_get_fill_rule(fill) == GSK_FILL_RULE_WINDING);
	DtkPaintSurface *s = dtk_paint_surface_new(100, 100, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	render_node(s, fill);
	gsk_render_node_unref(fill);
	CHECK(dtk_argb_a(px(s, 50, 50)) == 255);
	CHECK(dtk_argb_a(px(s, 5, 5)) == 0);
	CHECK(dtk_argb_a(px(s, 35, 50)) == 255);
	dtk_paint_surface_free(s);
	gsk_path_unref(circle);
}

/* ------------------------------------------------------------------ */
/* Clipping, opacity, transforms, damage clipping, snapshot            */
/* ------------------------------------------------------------------ */

static void test_compositing(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(64, 64, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	GdkRGBA red = { 1, 0, 0, 1 };
	GskRenderNode *base = color_node(red, 0, 0, 64, 64);
	graphene_rect_t cr = GRAPHENE_RECT_INIT(10, 10, 20, 20);
	GskRenderNode *clip = gsk_clip_node_new(base, &cr);
	gsk_render_node_unref(base);
	render_node(s, clip);
	gsk_render_node_unref(clip);
	CHECK(px(s, 15, 15) == 0xffff0000u);
	CHECK(dtk_argb_a(px(s, 5, 5)) == 0);
	CHECK(dtk_argb_a(px(s, 31, 15)) == 0);

	/* Opacity node. */
	base = color_node(red, 0, 0, 32, 32);
	GskRenderNode *op = gsk_opacity_node_new(base, 0.5f);
	gsk_render_node_unref(base);
	dtk_paint_surface_clear(s, 0);
	render_node(s, op);
	gsk_render_node_unref(op);
	guint32 p = px(s, 10, 10);
	CHECK_NEAR(dtk_argb_a(p), 128.0, 2.0);
	CHECK_NEAR(dtk_argb_r(p), 128.0, 2.0);
	CHECK(dtk_argb_g(p) == 0 && dtk_argb_b(p) == 0);

	/* Transform translate node around fill path. */
	GskPathBuilder *b = gsk_path_builder_new();
	gsk_path_builder_add_rect(b, &GRAPHENE_RECT_INIT(0, 0, 10, 10));
	GskPath *rect = gsk_path_builder_free_to_path(b);
	GskRenderNode *fill = fill_node(rect, GSK_FILL_RULE_WINDING, (GdkRGBA){ 0, 1, 0, 1 });
	gsk_path_unref(rect);
	GskTransform *tr = gsk_transform_translate_2d(NULL, 20, 30);
	GskRenderNode *tnode = gsk_transform_node_new(fill, tr);
	gsk_transform_unref(tr);
	gsk_render_node_unref(fill);
	dtk_paint_surface_clear(s, 0);
	render_node(s, tnode);
	gsk_render_node_unref(tnode);
	CHECK(px(s, 25, 35) == 0xff00ff00u);
	CHECK(dtk_argb_a(px(s, 5, 5)) == 0);

	/* Affine transform nodes: scale and rotate through offscreen compositing. */
	base = color_node(red, 0, 0, 10, 10);
	tr = gsk_transform_scale(NULL, 2.0f, 2.0f);
	tr = gsk_transform_translate(tr, &GRAPHENE_POINT_INIT(10, 10));
	tnode = gsk_transform_node_new(base, tr);
	gsk_transform_unref(tr);
	gsk_render_node_unref(base);
	graphene_rect_t tb;
	gsk_render_node_get_bounds(tnode, &tb);
	CHECK_NEAR(tb.origin.x, 20.0, 0.01);
	CHECK_NEAR(tb.origin.y, 20.0, 0.01);
	CHECK_NEAR(tb.size.width, 20.0, 0.01);
	CHECK_NEAR(tb.size.height, 20.0, 0.01);
	dtk_paint_surface_clear(s, 0);
	render_node(s, tnode);
	gsk_render_node_unref(tnode);
	CHECK(px(s, 25, 25) == 0xffff0000u);
	CHECK(dtk_argb_a(px(s, 15, 15)) == 0);
	CHECK(dtk_argb_a(px(s, 45, 25)) == 0);

	GdkRGBA green = { 0, 1, 0, 1 };
	base = color_node(green, 0, 0, 20, 10);
	tr = gsk_transform_translate(NULL, &GRAPHENE_POINT_INIT(40, 40));
	tr = gsk_transform_rotate(tr, 90.0f);
	tnode = gsk_transform_node_new(base, tr);
	gsk_transform_unref(tr);
	gsk_render_node_unref(base);
	dtk_paint_surface_clear(s, 0);
	render_node(s, tnode);
	CHECK(px(s, 35, 50) == 0xff00ff00u);
	CHECK(dtk_argb_a(px(s, 45, 50)) == 0);
	/* Clip + opacity around an affine transformed child. */
	GskRenderNode *clipped = gsk_clip_node_new(tnode, &GRAPHENE_RECT_INIT(34, 45, 5, 10));
	GskRenderNode *faded = gsk_opacity_node_new(clipped, 0.5f);
	gsk_render_node_unref(clipped);
	gsk_render_node_unref(tnode);
	dtk_paint_surface_clear(s, 0);
	render_node(s, faded);
	gsk_render_node_unref(faded);
	CHECK_NEAR(dtk_argb_a(px(s, 35, 50)), 128.0, 2.0);
	CHECK(dtk_argb_a(px(s, 42, 50)) == 0);
	CHECK(dtk_argb_a(px(s, 35, 42)) == 0);

	/* Skew and matrix_2d math produce finite bounds/rendered pixels. */
	tr = gsk_transform_matrix_2d(NULL, 1.0f, 0.0f, 0.5f, 1.0f, 20.0f, 20.0f);
	base = color_node(red, 0, 0, 10, 10);
	tnode = gsk_transform_node_new(base, tr);
	gsk_transform_unref(tr);
	gsk_render_node_unref(base);
	dtk_paint_surface_clear(s, 0);
	render_node(s, tnode);
	gsk_render_node_unref(tnode);
	CHECK(dtk_argb_a(px(s, 25, 22)) > 200);

	/* Rounded clip node. */
	base = color_node(red, 0, 0, 40, 40);
	GskRoundedRect rr = GSK_ROUNDED_RECT_INIT(0, 0, 40, 40);
	rr.corner[0] = GRAPHENE_SIZE_INIT(12, 12);
	rr.corner[1] = GRAPHENE_SIZE_INIT(12, 12);
	rr.corner[2] = GRAPHENE_SIZE_INIT(12, 12);
	rr.corner[3] = GRAPHENE_SIZE_INIT(12, 12);
	GskRenderNode *rclip = gsk_rounded_clip_node_new(base, &rr);
	gsk_render_node_unref(base);
	dtk_paint_surface_clear(s, 0);
	render_node(s, rclip);
	gsk_render_node_unref(rclip);
	CHECK(dtk_argb_a(px(s, 20, 20)) == 255);
	CHECK(dtk_argb_a(px(s, 0, 0)) == 0);

	/* Fill path with clip node and opacity. */
	b = gsk_path_builder_new();
	gsk_path_builder_add_rect(b, &GRAPHENE_RECT_INIT(0, 0, 64, 64));
	rect = gsk_path_builder_free_to_path(b);
	fill = fill_node(rect, GSK_FILL_RULE_WINDING, red);
	gsk_path_unref(rect);
	GskRenderNode *inner_clip = gsk_clip_node_new(fill, &cr);
	gsk_render_node_unref(fill);
	op = gsk_opacity_node_new(inner_clip, 0.5f);
	gsk_render_node_unref(inner_clip);
	dtk_paint_surface_clear(s, 0);
	render_node(s, op);
	gsk_render_node_unref(op);
	CHECK_NEAR(dtk_argb_a(px(s, 15, 15)), 128.0, 2.0);
	CHECK(dtk_argb_a(px(s, 5, 5)) == 0);

	/* Damage-style partial clip rendering preserves pixels outside the clip. */
	b = gsk_path_builder_new();
	gsk_path_builder_add_rect(b, &GRAPHENE_RECT_INIT(0, 0, 64, 64));
	rect = gsk_path_builder_free_to_path(b);
	fill = fill_node(rect, GSK_FILL_RULE_WINDING, (GdkRGBA){ 1, 1, 1, 1 });
	gsk_path_unref(rect);
	dtk_paint_surface_clear(s, 0xff0000ffu);
	DtkRect dmg = { 32, 0, 32, 32 };
	DtkPaintCanvas canvas;
	dtk_canvas_init_with_clip(&canvas, s, &dmg);
	dtk_gsk_render_node_draw(fill, &canvas);
	gsk_render_node_unref(fill);
	CHECK(px(s, 5, 5) == 0xff0000ffu);
	CHECK(px(s, 40, 10) == 0xffffffffu);
	CHECK(px(s, 40, 40) == 0xff0000ffu);
	CHECK(px(s, 5, 40) == 0xff0000ffu);

	/* Snapshot append_fill/stroke/gradient integration. */
	GtkSnapshot *snap = gtk_snapshot_new();
	b = gsk_path_builder_new();
	gsk_path_builder_add_circle(b, &(graphene_point_t){ 32, 32 }, 20.0f);
	GskPath *circle = gsk_path_builder_free_to_path(b);
	gtk_snapshot_translate(snap, &(graphene_point_t){ 0, 0 });
	gtk_snapshot_append_fill(snap, circle, GSK_FILL_RULE_WINDING,
				 &(GdkRGBA){ 1, 0, 0, 1 });
	GskStroke *st = gsk_stroke_new(2.0f);
	gtk_snapshot_append_stroke(snap, circle, st, &(GdkRGBA){ 0, 0, 1, 1 });
	GskColorStop stops[2] = {
		{ 0.0f, { 0, 1, 0, 1 } },
		{ 1.0f, { 0, 0, 1, 1 } },
	};
	gtk_snapshot_append_linear_gradient(snap, &GRAPHENE_RECT_INIT(0, 0, 16, 16),
					    &(graphene_point_t){ 0, 0 },
					    &(graphene_point_t){ 16, 0 }, stops, 2);
	GskRenderNode *root = gtk_snapshot_free_to_node(snap);
	CHECK(root != NULL);
	dtk_paint_surface_clear(s, 0);
	render_node(s, root);
	gsk_render_node_unref(root);
	CHECK(dtk_argb_r(px(s, 32, 32)) > 240);
	CHECK(dtk_argb_a(px(s, 5, 5)) > 0); /* gradient block in corner */
	gsk_stroke_free(st);
	gsk_path_unref(circle);

	/* Snapshot translation is applied to fills. */
	snap = gtk_snapshot_new();
	gtk_snapshot_translate(snap, &(graphene_point_t){ 10, 10 });
	b = gsk_path_builder_new();
	gsk_path_builder_add_rect(b, &GRAPHENE_RECT_INIT(0, 0, 8, 8));
	rect = gsk_path_builder_free_to_path(b);
	gtk_snapshot_append_fill(snap, rect, GSK_FILL_RULE_WINDING,
				 &(GdkRGBA){ 1, 0, 0, 1 });
	root = gtk_snapshot_free_to_node(snap);
	dtk_paint_surface_clear(s, 0);
	render_node(s, root);
	gsk_render_node_unref(root);
	CHECK(px(s, 14, 14) == 0xffff0000u);
	CHECK(dtk_argb_a(px(s, 4, 4)) == 0);
	gsk_path_unref(rect);

	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Handle safety and boxed types                                       */
/* ------------------------------------------------------------------ */

static void test_safe_edges(void)
{
	/* Empty path fill/stroke and zero-width strokes are safe no-ops. */
	GskPath *empty = gsk_path_parse("");
	GskRenderNode *fill = fill_node(empty, GSK_FILL_RULE_WINDING,
					(GdkRGBA){ 1, 1, 1, 1 });
	CHECK(fill != NULL);
	CHECK(gsk_fill_node_get_child(fill) != NULL);
	CHECK(gsk_fill_node_get_fill_rule(fill) == GSK_FILL_RULE_WINDING);
	gsk_render_node_unref(fill);
	GskStroke *zero = gsk_stroke_new(0.0f);
	GskPath *line = parse_path("M 0 0 L 10 10");
	GskRenderNode *stroke = stroke_node(line, zero, (GdkRGBA){ 1, 1, 1, 1 });
	CHECK(stroke != NULL);
	CHECK(gsk_stroke_node_get_stroke(stroke) != NULL);
	gsk_render_node_unref(stroke);
	gsk_stroke_set_line_width(zero, 2.0f);
	CHECK(gsk_stroke_get_line_width(zero) == 2.0f);
	gsk_stroke_free(zero);
	gsk_path_unref(line);
	gsk_path_unref(empty);

	/* Stroke validation and equality. */
	GskStroke *s1 = gsk_stroke_new(3.0f);
	GskStroke *s2 = gsk_stroke_copy(s1);
	CHECK(gsk_stroke_equal(s1, s2));
	gsk_stroke_set_line_cap(s2, GSK_LINE_CAP_ROUND);
	CHECK(!gsk_stroke_equal(s1, s2));
	gsk_stroke_set_line_cap(s2, GSK_LINE_CAP_BUTT);
	gsk_stroke_set_line_join(s2, GSK_LINE_JOIN_BEVEL);
	gsk_stroke_set_line_join(s2, GSK_LINE_JOIN_MITER);
	gsk_stroke_set_miter_limit(s2, 2.0f);
	CHECK(!gsk_stroke_equal(s1, s2));
	gsk_stroke_set_miter_limit(s2, 4.0f);
	float dash[2] = { 1.0f, 2.0f };
	gsk_stroke_set_dash(s2, dash, 2);
	CHECK(!gsk_stroke_equal(s1, s2));
	gsk_stroke_set_dash(s1, dash, 2);
	CHECK(gsk_stroke_equal(s1, s2));
	gsk_stroke_set_dash(s1, NULL, 0);
	CHECK(!gsk_stroke_equal(s1, s2));
	gsize n = 0;
	CHECK(gsk_stroke_get_dash(s1, &n) == NULL && n == 0);
	gsk_stroke_free(s1);
	gsk_stroke_free(s2);

	/* Boxed type round-trips. */
	CHECK(gsk_path_get_type() != 0);
	CHECK(gsk_path_builder_get_type() != 0);
	CHECK(gsk_path_measure_get_type() != 0);
	CHECK(gsk_path_point_get_type() != 0);
	CHECK(gsk_stroke_get_type() != 0);
	CHECK(gsk_fill_node_get_type() != 0);
	CHECK(gsk_stroke_node_get_type() != 0);
	CHECK(gsk_linear_gradient_node_get_type() != 0);
	CHECK(gsk_repeating_linear_gradient_node_get_type() != 0);
	CHECK(gsk_radial_gradient_node_get_type() != 0);
	CHECK(gsk_repeating_radial_gradient_node_get_type() != 0);
	CHECK(gsk_conic_gradient_node_get_type() != 0);

	/* Rect snap helpers. */
	CHECK(GSK_RECT_SNAP_NONE == 0);
	CHECK(GSK_RECT_SNAP_GROW == 0x01020201);
	GskRectSnap snap = gsk_rect_snap_new(GSK_SNAP_FLOOR, GSK_SNAP_CEIL,
					     GSK_SNAP_CEIL, GSK_SNAP_FLOOR);
	CHECK(snap == GSK_RECT_SNAP_GROW);
	CHECK(gsk_rect_snap_get_direction(snap, GSK_SIDE_TOP) == GSK_SNAP_FLOOR);
	CHECK(gsk_rect_snap_get_direction(snap, GSK_SIDE_RIGHT) == GSK_SNAP_CEIL);
	CHECK(gsk_rect_snap_get_direction(snap, GSK_SIDE_BOTTOM) == GSK_SNAP_CEIL);
	CHECK(gsk_rect_snap_get_direction(snap, GSK_SIDE_LEFT) == GSK_SNAP_FLOOR);
}

int main(void)
{
	test_path_geometry();
	test_path_segments_and_reverse();
	test_parser_variants();
	test_path_foreach();
	test_path_measure();
	test_fill_render();
	test_stroke_render();
	test_gradients();
	test_compositing();
	test_safe_edges();
	if (failures) {
		fprintf(stderr, "test-gsk-path: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-gsk-path: all checks passed\n");
	return 0;
}
