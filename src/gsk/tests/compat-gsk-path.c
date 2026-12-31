/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GSK path/stroke/node/snapshot API compatibility probe.
 * Compiled and run unchanged against DTK libgtk-4 and upstream GTK 4.24
 * (no display required; uses only public documented APIs).
 */
#include <gtk/gtk.h>

#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

int main(void)
{
	GskPathBuilder *b = gsk_path_builder_new();
	CHECK(b != NULL);
	CHECK(gsk_path_builder_get_type() != 0);
	gsk_path_builder_move_to(b, 2, 3);
	CHECK(gsk_path_builder_get_current_point(b)->x == 2);
	gsk_path_builder_rel_line_to(b, 8, 0);
	gsk_path_builder_line_to(b, 10, 8);
	gsk_path_builder_close(b);
	GskPath *built = gsk_path_builder_free_to_path(b);
	CHECK(built != NULL);
	CHECK(!gsk_path_is_empty(built));
	CHECK(gsk_path_is_closed(built));
	graphene_rect_t bounds;
	CHECK(gsk_path_get_bounds(built, &bounds));
	CHECK(bounds.origin.x == 2 && bounds.origin.y == 3 &&
	      fabsf(bounds.size.width - 8.0f) < 1e-3f &&
	      fabsf(bounds.size.height - 5.0f) < 1e-3f);
	gsk_path_unref(built);

	GskPath *rect = gsk_path_parse("M 10 10 L 30 10 L 30 20 L 10 20 Z");
	CHECK(rect != NULL);
	CHECK(gsk_path_get_type() != 0);
	CHECK(gsk_path_get_bounds(rect, &bounds));
	CHECK(bounds.origin.x == 10 && bounds.origin.y == 10 &&
	      bounds.size.width == 20 && bounds.size.height == 10);
	CHECK(gsk_path_in_fill(rect, &GRAPHENE_POINT_INIT(20, 15), GSK_FILL_RULE_WINDING));
	CHECK(!gsk_path_in_fill(rect, &GRAPHENE_POINT_INIT(5, 5), GSK_FILL_RULE_WINDING));
	GskStroke *tmp_stroke = gsk_stroke_new(2);
	CHECK(gsk_path_get_stroke_bounds(rect, tmp_stroke, &bounds));
	CHECK(bounds.size.width >= 20 && bounds.size.height >= 10);
	gsk_stroke_free(tmp_stroke);

	GskPath *line = gsk_path_parse("M 10 20 L 110 20");
	CHECK(line != NULL);
	char *str = gsk_path_to_string(line);
	CHECK(str != NULL && str[0] == 'M');
	GskPath *line2 = gsk_path_parse(str);
	CHECK(line2 != NULL && gsk_path_equal(line, line2));
	g_free(str);
	gsk_path_unref(line2);

	GskPathMeasure *measure = gsk_path_measure_new(line);
	CHECK(measure != NULL);
	CHECK(gsk_path_measure_get_path(measure) == line);
	CHECK(gsk_path_measure_get_tolerance(measure) > 0);
	CHECK(fabsf(gsk_path_measure_get_length(measure) - 100.0f) < 0.1f);
	GskPathPoint p;
	CHECK(gsk_path_measure_get_point(measure, 25.0f, &p));
	graphene_point_t pos;
	gsk_path_point_get_position(&p, line, &pos);
	CHECK(fabsf(pos.x - 35.0f) < 0.1f && fabsf(pos.y - 20.0f) < 0.1f);
	CHECK(fabsf(gsk_path_point_get_distance(&p, measure) - 25.0f) < 0.1f);
	CHECK(fabsf(gsk_path_point_get_rotation(&p, line, GSK_PATH_FROM_START)) < 0.1f);
	GskPathPoint start, end;
	CHECK(gsk_path_get_start_point(line, &start));
	CHECK(gsk_path_get_end_point(line, &end));
	CHECK(!gsk_path_point_equal(&start, &end));
	CHECK(gsk_path_point_compare(&start, &end) < 0);
	GskPathPoint *copy = gsk_path_point_copy(&p);
	CHECK(copy != NULL && gsk_path_point_equal(copy, &p));
	gsk_path_point_free(copy);
	GskPathPoint closest;
	float dist = -1.0f;
	CHECK(gsk_path_get_closest_point(line, &GRAPHENE_POINT_INIT(50, 50), 100.0f,
					 &closest, &dist));
	CHECK(fabsf(dist - 30.0f) < 0.1f);
	CHECK(gsk_path_point_get_type() != 0);
	gsk_path_measure_unref(measure);
	gsk_path_unref(line);

	GskStroke *stroke = gsk_stroke_new(4.0f);
	CHECK(stroke != NULL && gsk_stroke_get_type() != 0);
	CHECK(gsk_stroke_get_line_width(stroke) == 4.0f);
	gsk_stroke_set_line_cap(stroke, GSK_LINE_CAP_ROUND);
	CHECK(gsk_stroke_get_line_cap(stroke) == GSK_LINE_CAP_ROUND);
	gsk_stroke_set_line_join(stroke, GSK_LINE_JOIN_BEVEL);
	CHECK(gsk_stroke_get_line_join(stroke) == GSK_LINE_JOIN_BEVEL);
	gsk_stroke_set_miter_limit(stroke, 3.0f);
	CHECK(gsk_stroke_get_miter_limit(stroke) == 3.0f);
	float dash[2] = { 2.0f, 3.0f };
	gsk_stroke_set_dash(stroke, dash, 2);
	gsize n_dash = 0;
	const float *got_dash = gsk_stroke_get_dash(stroke, &n_dash);
	CHECK(n_dash == 2 && got_dash && got_dash[0] == 2.0f && got_dash[1] == 3.0f);
	gsk_stroke_set_dash_offset(stroke, 1.0f);
	CHECK(gsk_stroke_get_dash_offset(stroke) == 1.0f);
	GskStroke *stroke2 = gsk_stroke_copy(stroke);
	CHECK(gsk_stroke_equal(stroke, stroke2));
	gsk_stroke_set_dash(stroke2, NULL, 0);
	CHECK(!gsk_stroke_equal(stroke, stroke2));
	gsk_stroke_free(stroke2);

	/* Nodes. */
	GskPath *box = gsk_path_parse("M 0 0 L 40 0 L 40 20 L 0 20 Z");
	CHECK(box != NULL);
	graphene_rect_t nb;
	CHECK(gsk_path_get_bounds(box, &nb));
	GskRenderNode *color = gsk_color_node_new(&(GdkRGBA){ 1, 0, 0, 1 }, &nb);
	GskRenderNode *fill = gsk_fill_node_new(color, box, GSK_FILL_RULE_EVEN_ODD);
	CHECK(fill != NULL);
	CHECK(gsk_render_node_get_node_type(fill) == GSK_FILL_NODE);
	CHECK(gsk_fill_node_get_child(fill) == color);
	CHECK(gsk_fill_node_get_path(fill) == box);
	CHECK(gsk_fill_node_get_fill_rule(fill) == GSK_FILL_RULE_EVEN_ODD);
	CHECK(gsk_fill_node_get_type() != 0);
	gsk_render_node_unref(fill);

	GskRenderNode *sn = gsk_stroke_node_new(color, box, stroke);
	CHECK(sn != NULL);
	CHECK(gsk_render_node_get_node_type(sn) == GSK_STROKE_NODE);
	CHECK(gsk_stroke_node_get_child(sn) == color);
	CHECK(gsk_stroke_node_get_path(sn) == box);
	CHECK(gsk_stroke_node_get_stroke(sn) != NULL &&
	      gsk_stroke_get_line_width(gsk_stroke_node_get_stroke(sn)) == 4.0f);
	CHECK(gsk_stroke_node_get_type() != 0);
	gsk_render_node_unref(sn);
	gsk_render_node_unref(color);

	/* Gradient nodes. */
	GskColorStop stops[2] = {
		{ 0.0f, { 1, 0, 0, 1 } },
		{ 1.0f, { 0, 0, 1, 1 } },
	};
	graphene_rect_t gb = GRAPHENE_RECT_INIT(0, 0, 100, 50);
	GskRenderNode *lin = gsk_linear_gradient_node_new(
		&gb, &GRAPHENE_POINT_INIT(0, 0), &GRAPHENE_POINT_INIT(100, 0), stops, 2);
	CHECK(lin != NULL && gsk_render_node_get_node_type(lin) == GSK_LINEAR_GRADIENT_NODE);
	CHECK(gsk_linear_gradient_node_get_n_color_stops(lin) == 2);
	gsize n_stops = 0;
	const GskColorStop *fs = gsk_linear_gradient_node_get_color_stops(lin, &n_stops);
	CHECK(fs != NULL && n_stops == 2 && fs[1].offset == 1.0f);
	CHECK(gsk_linear_gradient_node_get_start(lin)->x == 0);
	CHECK(gsk_linear_gradient_node_get_end(lin)->x == 100);
	gsk_render_node_unref(lin);

	GskRenderNode *rlin = gsk_repeating_linear_gradient_node_new(
		&gb, &GRAPHENE_POINT_INIT(0, 0), &GRAPHENE_POINT_INIT(50, 0), stops, 2);
	CHECK(rlin != NULL &&
	      gsk_render_node_get_node_type(rlin) == GSK_REPEATING_LINEAR_GRADIENT_NODE);
	gsk_render_node_unref(rlin);

	GskRenderNode *rad = gsk_radial_gradient_node_new(
		&gb, &GRAPHENE_POINT_INIT(50, 25), 25.0f, 25.0f, 0.0f, 1.0f, stops, 2);
	CHECK(rad != NULL && gsk_render_node_get_node_type(rad) == GSK_RADIAL_GRADIENT_NODE);
	CHECK(gsk_radial_gradient_node_get_center(rad)->x == 50);
	CHECK(gsk_radial_gradient_node_get_hradius(rad) == 25.0f);
	CHECK(gsk_radial_gradient_node_get_vradius(rad) == 25.0f);
	CHECK(gsk_radial_gradient_node_get_start(rad) == 0.0f);
	CHECK(gsk_radial_gradient_node_get_end(rad) == 1.0f);
	CHECK(gsk_radial_gradient_node_get_n_color_stops(rad) == 2);
	gsk_render_node_unref(rad);

	GskRenderNode *rrad = gsk_repeating_radial_gradient_node_new(
		&gb, &GRAPHENE_POINT_INIT(50, 25), 25.0f, 25.0f, 0.0f, 0.5f, stops, 2);
	CHECK(rrad != NULL &&
	      gsk_render_node_get_node_type(rrad) == GSK_REPEATING_RADIAL_GRADIENT_NODE);
	gsk_render_node_unref(rrad);

	GskRenderNode *conic = gsk_conic_gradient_node_new(
		&gb, &GRAPHENE_POINT_INIT(50, 25), 0.0f, stops, 2);
	CHECK(conic != NULL && gsk_render_node_get_node_type(conic) == GSK_CONIC_GRADIENT_NODE);
	CHECK(gsk_conic_gradient_node_get_center(conic)->x == 50);
	CHECK(gsk_conic_gradient_node_get_rotation(conic) == 0.0f);
	CHECK(fabsf(gsk_conic_gradient_node_get_angle(conic) - (float)(M_PI / 2.0)) < 1e-4f);
	CHECK(gsk_conic_gradient_node_get_n_color_stops(conic) == 2);
	gsk_render_node_unref(conic);

	/* Snapshot convenience APIs. */
	GtkSnapshot *snap = gtk_snapshot_new();
	CHECK(snap != NULL);
	gtk_snapshot_append_fill(snap, box, GSK_FILL_RULE_WINDING,
				 &(GdkRGBA){ 0, 1, 0, 1 });
	gtk_snapshot_append_stroke(snap, box, stroke, &(GdkRGBA){ 0, 0, 1, 1 });
	gtk_snapshot_append_linear_gradient(snap, &gb, &GRAPHENE_POINT_INIT(0, 0),
					    &GRAPHENE_POINT_INIT(100, 0), stops, 2);
	gtk_snapshot_append_repeating_linear_gradient(snap, &gb, &GRAPHENE_POINT_INIT(0, 0),
						      &GRAPHENE_POINT_INIT(50, 0), stops, 2);
	gtk_snapshot_append_radial_gradient(snap, &gb, &GRAPHENE_POINT_INIT(50, 25),
					    25.0f, 25.0f, 0.0f, 1.0f, stops, 2);
	gtk_snapshot_append_repeating_radial_gradient(snap, &gb, &GRAPHENE_POINT_INIT(50, 25),
						      25.0f, 25.0f, 0.0f, 0.5f, stops, 2);
	gtk_snapshot_append_conic_gradient(snap, &gb, &GRAPHENE_POINT_INIT(50, 25),
					   0.0f, stops, 2);
	GskRenderNode *root = gtk_snapshot_free_to_node(snap);
	CHECK(root != NULL);
	gsk_render_node_unref(root);

	gsk_path_unref(box);
	gsk_stroke_free(stroke);
	gsk_path_unref(rect);

	if (failures) {
		fprintf(stderr, "compat-gsk-path: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-gsk-path: all checks passed\n");
	return 0;
}
