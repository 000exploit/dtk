/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK paths: immutable contour storage, curve evaluation, flattening,
 * bounds, fill testing, string conversion and SVG path parsing.
 */
#include "gsk-path-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ */
/* Geometry helpers                                                    */
/* ------------------------------------------------------------------ */

void dtk_path_op_eval(const DtkPathOp *op, double t, graphene_point_t *out)
{
	if (!op || !out)
		return;
	if (t < 0.0)
		t = 0.0;
	else if (t > 1.0)
		t = 1.0;
	double mt = 1.0 - t;
	switch (op->op) {
	case GSK_PATH_MOVE:
	case GSK_PATH_LINE:
	case GSK_PATH_CLOSE: {
		double x = (double)op->pts[0].x * mt + (double)op->pts[1].x * t;
		double y = (double)op->pts[0].y * mt + (double)op->pts[1].y * t;
		if (op->op == GSK_PATH_MOVE)
			x = op->pts[0].x, y = op->pts[0].y;
		out->x = (float)x;
		out->y = (float)y;
		break;
	}
	case GSK_PATH_QUAD: {
		double a = mt * mt, b = 2.0 * mt * t, c = t * t;
		out->x = (float)(a * op->pts[0].x + b * op->pts[1].x + c * op->pts[2].x);
		out->y = (float)(a * op->pts[0].y + b * op->pts[1].y + c * op->pts[2].y);
		break;
	}
	case GSK_PATH_CUBIC: {
		double a = mt * mt * mt, b = 3.0 * mt * mt * t;
		double c = 3.0 * mt * t * t, d = t * t * t;
		out->x = (float)(a * op->pts[0].x + b * op->pts[1].x +
				 c * op->pts[2].x + d * op->pts[3].x);
		out->y = (float)(a * op->pts[0].y + b * op->pts[1].y +
				 c * op->pts[2].y + d * op->pts[3].y);
		break;
	}
	case GSK_PATH_CONIC: {
		double w0 = mt * mt, w1 = 2.0 * op->weight * mt * t, w2 = t * t;
		double den = w0 + w1 + w2;
		if (den <= 0.0) {
			*out = op->pts[2];
			break;
		}
		out->x = (float)((w0 * op->pts[0].x + w1 * op->pts[1].x +
				  w2 * op->pts[2].x) / den);
		out->y = (float)((w0 * op->pts[0].y + w1 * op->pts[1].y +
				  w2 * op->pts[2].y) / den);
		break;
	}
	default:
		*out = op->pts[0];
		break;
	}
}

void dtk_path_op_derivative(const DtkPathOp *op, double t, double *dx, double *dy)
{
	if (!op || !dx || !dy)
		return;
	if (t < 0.0)
		t = 0.0;
	else if (t > 1.0)
		t = 1.0;
	double mt = 1.0 - t;
	switch (op->op) {
	case GSK_PATH_MOVE:
		*dx = 0.0;
		*dy = 0.0;
		break;
	case GSK_PATH_LINE:
	case GSK_PATH_CLOSE:
		*dx = (double)op->pts[1].x - op->pts[0].x;
		*dy = (double)op->pts[1].y - op->pts[0].y;
		break;
	case GSK_PATH_QUAD:
		*dx = 2.0 * mt * ((double)op->pts[1].x - op->pts[0].x) +
		      2.0 * t * ((double)op->pts[2].x - op->pts[1].x);
		*dy = 2.0 * mt * ((double)op->pts[1].y - op->pts[0].y) +
		      2.0 * t * ((double)op->pts[2].y - op->pts[1].y);
		break;
	case GSK_PATH_CUBIC:
		*dx = 3.0 * mt * mt * ((double)op->pts[1].x - op->pts[0].x) +
		      6.0 * mt * t * ((double)op->pts[2].x - op->pts[1].x) +
		      3.0 * t * t * ((double)op->pts[3].x - op->pts[2].x);
		*dy = 3.0 * mt * mt * ((double)op->pts[1].y - op->pts[0].y) +
		      6.0 * mt * t * ((double)op->pts[2].y - op->pts[1].y) +
		      3.0 * t * t * ((double)op->pts[3].y - op->pts[2].y);
		break;
	case GSK_PATH_CONIC: {
		double w = op->weight;
		double w0 = mt * mt, w1 = 2.0 * w * mt * t, w2 = t * t;
		double dw0 = -2.0 * mt, dw1 = 2.0 * w * (1.0 - 2.0 * t), dw2 = 2.0 * t;
		double den = w0 + w1 + w2;
		if (fabs(den) < 1e-30) {
			*dx = 0.0;
			*dy = 0.0;
			break;
		}
		double bx = (w0 * op->pts[0].x + w1 * op->pts[1].x + w2 * op->pts[2].x) / den;
		double by = (w0 * op->pts[0].y + w1 * op->pts[1].y + w2 * op->pts[2].y) / den;
		double nx = dw0 * op->pts[0].x + dw1 * op->pts[1].x + dw2 * op->pts[2].x;
		double ny = dw0 * op->pts[0].y + dw1 * op->pts[1].y + dw2 * op->pts[2].y;
		double dd = dw0 + dw1 + dw2;
		*dx = (nx - bx * dd) / den;
		*dy = (ny - by * dd) / den;
		break;
	}
	default:
		*dx = 0.0;
		*dy = 0.0;
		break;
	}
}

guint dtk_path_curve_steps(double control_len, double tolerance)
{
	if (!(control_len > 0.0) || !isfinite(control_len))
		return isfinite(control_len) ? 4 : 256;
	if (!(tolerance > 0.0))
		tolerance = 0.25;
	double steps = ceil(sqrt(control_len / (tolerance * 4.0)));
	if (!isfinite(steps) || steps > 256.0)
		steps = 256.0;
	if (steps < 4.0)
		steps = 4.0;
	return (guint)steps;
}

void dtk_path_flatten_contour(const DtkPathContour *contour, double tolerance, GArray *out)
{
	if (!contour || !out || contour->n_ops == 0)
		return;
	g_array_append_val(out, contour->ops[0].pts[0]);
	for (guint i = 1; i < contour->n_ops; i++) {
		const DtkPathOp *op = &contour->ops[i];
		if (op->op == GSK_PATH_LINE || op->op == GSK_PATH_CLOSE) {
			g_array_append_val(out, op->pts[1]);
			continue;
		}
		double len = 0.0;
		int npts = op->op == GSK_PATH_CUBIC ? 4 : 3;
		for (int k = 1; k < npts; k++) {
			double dx = (double)op->pts[k].x - op->pts[k - 1].x;
			double dy = (double)op->pts[k].y - op->pts[k - 1].y;
			len += sqrt(dx * dx + dy * dy);
		}
		guint steps = dtk_path_curve_steps(len, tolerance);
		for (guint j = 1; j <= steps; j++) {
			graphene_point_t p;
			dtk_path_op_eval(op, (double)j / (double)steps, &p);
			g_array_append_val(out, p);
		}
	}
}

static int contour_winding(const DtkPathContour *contour, double px, double py)
{
	GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
	dtk_path_flatten_contour(contour, 0.1, pts);
	int winding = 0;
	if (pts->len >= 2) {
		for (guint i = 0; i < pts->len; i++) {
			graphene_point_t a = g_array_index(pts, graphene_point_t, i);
			graphene_point_t b = g_array_index(pts, graphene_point_t,
							   (i + 1) % pts->len);
			double x0 = a.x, y0 = a.y, x1 = b.x, y1 = b.y;
			if (y0 <= py) {
				if (y1 > py) {
					double cross = (x1 - x0) * (py - y0) -
						       (px - x0) * (y1 - y0);
					if (cross > 0.0)
						winding++;
				}
			} else {
				if (y1 <= py) {
					double cross = (x1 - x0) * (py - y0) -
						       (px - x0) * (y1 - y0);
					if (cross < 0.0)
						winding--;
				}
			}
		}
	}
	g_array_free(pts, TRUE);
	return winding;
}

/* ------------------------------------------------------------------ */
/* Path object                                                         */
/* ------------------------------------------------------------------ */

static gpointer path_boxed_copy(gpointer p)
{
	return gsk_path_ref(p);
}

static void path_boxed_free(gpointer p)
{
	gsk_path_unref(p);
}

GType gsk_path_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskPath", path_boxed_copy,
						       path_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GskPath *gsk_path_ref(GskPath *self)
{
	if (!self)
		return NULL;
	self->ref_count++;
	return self;
}

void gsk_path_unref(GskPath *self)
{
	if (!self)
		return;
	if (--self->ref_count > 0)
		return;
	for (guint i = 0; i < self->n_contours; i++)
		g_free(self->contours[i].ops);
	g_free(self->contours);
	g_free(self);
}

gboolean gsk_path_is_empty(GskPath *self)
{
	g_return_val_if_fail(self != NULL, FALSE);
	return self->n_contours == 0;
}

gboolean gsk_path_is_closed(GskPath *self)
{
	g_return_val_if_fail(self != NULL, FALSE);
	return self->n_contours == 1 && self->contours[0].closed;
}

gboolean gsk_path_get_bounds(GskPath *self, graphene_rect_t *bounds)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(bounds != NULL, FALSE);
	*bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	if (self->n_contours == 0)
		return FALSE;
	gboolean any = FALSE;
	double minx = 0, miny = 0, maxx = 0, maxy = 0;
	for (guint i = 0; i < self->n_contours; i++) {
		const DtkPathContour *c = &self->contours[i];
		for (guint j = 0; j < c->n_ops; j++) {
			const DtkPathOp *op = &c->ops[j];
			int npts = 1;
			if (op->op == GSK_PATH_LINE || op->op == GSK_PATH_CLOSE)
				npts = 2;
			else if (op->op == GSK_PATH_QUAD || op->op == GSK_PATH_CONIC)
				npts = 3;
			else if (op->op == GSK_PATH_CUBIC)
				npts = 4;
			for (int k = 0; k < npts; k++) {
				double x = op->pts[k].x, y = op->pts[k].y;
				if (!isfinite(x) || !isfinite(y))
					continue;
				if (!any) {
					minx = maxx = x;
					miny = maxy = y;
					any = TRUE;
				} else {
					if (x < minx) minx = x;
					if (x > maxx) maxx = x;
					if (y < miny) miny = y;
					if (y > maxy) maxy = y;
				}
			}
		}
	}
	if (!any)
		return FALSE;
	bounds->origin.x = (float)minx;
	bounds->origin.y = (float)miny;
	bounds->size.width = (float)(maxx - minx);
	bounds->size.height = (float)(maxy - miny);
	return TRUE;
}

gboolean gsk_path_get_tight_bounds(GskPath *self, graphene_rect_t *bounds)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(bounds != NULL, FALSE);
	*bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	if (self->n_contours == 0)
		return FALSE;
	double minx = 0, miny = 0, maxx = 0, maxy = 0;
	gboolean any = FALSE;
	for (guint i = 0; i < self->n_contours; i++) {
		GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
		dtk_path_flatten_contour(&self->contours[i], 0.05, pts);
		for (guint j = 0; j < pts->len; j++) {
			graphene_point_t p = g_array_index(pts, graphene_point_t, j);
			if (!isfinite(p.x) || !isfinite(p.y))
				continue;
			if (!any) {
				minx = maxx = p.x;
				miny = maxy = p.y;
				any = TRUE;
			} else {
				if (p.x < minx) minx = p.x;
				if (p.x > maxx) maxx = p.x;
				if (p.y < miny) miny = p.y;
				if (p.y > maxy) maxy = p.y;
			}
		}
		g_array_free(pts, TRUE);
	}
	if (!any)
		return FALSE;
	bounds->origin.x = (float)minx;
	bounds->origin.y = (float)miny;
	bounds->size.width = (float)(maxx - minx);
	bounds->size.height = (float)(maxy - miny);
	return TRUE;
}

static gboolean path_is_smooth_closed(GskPath *self)
{
	if (self->n_contours == 0)
		return FALSE;
	for (guint ci = 0; ci < self->n_contours; ci++) {
		const DtkPathContour *c = &self->contours[ci];
		if (!c->closed || c->n_ops < 2)
			return FALSE;
		guint last = c->n_ops - 1;
		if (c->ops[last].op == GSK_PATH_CLOSE)
			last--;
		if (last < 1)
			return FALSE;
		for (guint i = 1; i <= last; i++) {
			guint next = (i == last) ? 1 : i + 1;
			double ax, ay, bx, by;
			dtk_path_op_derivative(&c->ops[i], 1.0, &ax, &ay);
			dtk_path_op_derivative(&c->ops[next], 0.0, &bx, &by);
			double la = sqrt(ax * ax + ay * ay), lb = sqrt(bx * bx + by * by);
			if (la < 1e-6 || lb < 1e-6)
				continue;
			double dot = (ax * bx + ay * by) / (la * lb);
			if (dot < 0.999)
				return FALSE;
		}
	}
	return TRUE;
}

gboolean gsk_path_get_stroke_bounds(GskPath *self, const GskStroke *stroke,
				    graphene_rect_t *bounds)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(stroke != NULL, FALSE);
	g_return_val_if_fail(bounds != NULL, FALSE);
	if (!gsk_path_get_bounds(self, bounds))
		return FALSE;
	float hw = fabsf(stroke->line_width) * 0.5f;
	float extra = hw;
	if (!path_is_smooth_closed(self)) {
		if (stroke->line_cap == GSK_LINE_CAP_SQUARE)
			extra = fmaxf(extra, hw * (float)M_SQRT2);
		if (stroke->line_join == GSK_LINE_JOIN_MITER)
			extra = fmaxf(extra, hw * fmaxf(stroke->miter_limit, 1.0f));
	}
	bounds->origin.x -= extra;
	bounds->origin.y -= extra;
	bounds->size.width += 2.0f * extra;
	bounds->size.height += 2.0f * extra;
	return TRUE;
}

gboolean gsk_path_in_fill(GskPath *self, const graphene_point_t *point, GskFillRule fill_rule)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(point != NULL, FALSE);
	int winding = 0;
	for (guint i = 0; i < self->n_contours; i++)
		winding += contour_winding(&self->contours[i], point->x, point->y);
	if (fill_rule == GSK_FILL_RULE_EVEN_ODD)
		return (winding & 1) != 0;
	return winding != 0;
}

gboolean gsk_path_get_start_point(GskPath *self, GskPathPoint *result)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(result != NULL, FALSE);
	if (self->n_contours == 0)
		return FALSE;
	const DtkPathContour *c = &self->contours[0];
	result->contour = 0;
	if (c->n_ops <= 1) {
		result->idx = 0;
		result->t = 0;
	} else {
		result->idx = 1;
		result->t = 0;
	}
	return TRUE;
}

gboolean gsk_path_get_end_point(GskPath *self, GskPathPoint *result)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(result != NULL, FALSE);
	if (self->n_contours == 0)
		return FALSE;
	const DtkPathContour *c = &self->contours[self->n_contours - 1];
	result->contour = self->n_contours - 1;
	if (c->n_ops <= 1) {
		result->idx = 0;
		result->t = 0;
	} else {
		result->idx = c->n_ops - 1;
		result->t = 1;
	}
	return TRUE;
}

gboolean gsk_path_get_next(GskPath *self, GskPathPoint *point)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(point != NULL, FALSE);
	if (self->n_contours == 0)
		return FALSE;
	if (point->contour >= self->n_contours)
		return FALSE;
	const DtkPathContour *c = &self->contours[point->contour];
	if (point->t < 1) {
		point->t = 1;
	} else if (point->idx + 1 < c->n_ops) {
		point->idx++;
		point->t = 0;
	} else if (point->contour + 1 < self->n_contours) {
		point->contour++;
		point->idx = 0;
		point->t = 0;
	} else {
		return FALSE;
	}
	return TRUE;
}

gboolean gsk_path_get_previous(GskPath *self, GskPathPoint *point)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(point != NULL, FALSE);
	if (self->n_contours == 0 || point->contour >= self->n_contours)
		return FALSE;
	if (point->t > 0) {
		point->t = 0;
	} else if (point->idx > 0) {
		point->idx--;
		point->t = 1;
	} else if (point->contour > 0) {
		point->contour--;
		const DtkPathContour *c = &self->contours[point->contour];
		point->idx = c->n_ops > 0 ? c->n_ops - 1 : 0;
		point->t = 1;
	} else {
		return FALSE;
	}
	return TRUE;
}

static float point_segment_distance(double px, double py, double ax, double ay,
				    double bx, double by, float *out_t)
{
	double dx = bx - ax, dy = by - ay;
	double len2 = dx * dx + dy * dy;
	double t = 0.0;
	if (len2 > 1e-30)
		t = ((px - ax) * dx + (py - ay) * dy) / len2;
	if (t < 0.0) t = 0.0;
	if (t > 1.0) t = 1.0;
	double qx = ax + t * dx, qy = ay + t * dy;
	if (out_t)
		*out_t = (float)t;
	return (float)hypot(px - qx, py - qy);
}

gboolean gsk_path_get_closest_point(GskPath *self, const graphene_point_t *point,
				    float threshold, GskPathPoint *result, float *distance)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(point != NULL, FALSE);
	g_return_val_if_fail(threshold >= 0.0f, FALSE);
	g_return_val_if_fail(result != NULL, FALSE);
	if (self->n_contours == 0)
		return FALSE;
	gboolean found = FALSE;
	float best = threshold;
	GskPathPoint bestp;
	bestp.contour = 0; bestp.idx = 0; bestp.t = 0;
	for (guint ci = 0; ci < self->n_contours; ci++) {
		const DtkPathContour *c = &self->contours[ci];
		if (c->n_ops <= 1) {
			if (c->n_ops == 1) {
				graphene_point_t p = c->ops[0].pts[0];
				float d = (float)hypot((double)point->x - p.x,
						       (double)point->y - p.y);
				if (d <= best) {
					best = d;
					bestp.contour = ci; bestp.idx = 0; bestp.t = 0;
					found = TRUE;
				}
			}
			continue;
		}
		for (guint i = 1; i < c->n_ops; i++) {
			const DtkPathOp *op = &c->ops[i];
			if (op->op == GSK_PATH_LINE || op->op == GSK_PATH_CLOSE) {
				float t;
				float d = point_segment_distance(point->x, point->y,
								 op->pts[0].x, op->pts[0].y,
								 op->pts[1].x, op->pts[1].y,
								 &t);
				if (d <= best) {
					best = d;
					bestp.contour = ci; bestp.idx = i; bestp.t = t;
					found = TRUE;
				}
				continue;
			}
			double len = 0.0;
			int npts = op->op == GSK_PATH_CUBIC ? 4 : 3;
			for (int k = 1; k < npts; k++) {
				double dx = (double)op->pts[k].x - op->pts[k - 1].x;
				double dy = (double)op->pts[k].y - op->pts[k - 1].y;
				len += sqrt(dx * dx + dy * dy);
			}
			guint steps = dtk_path_curve_steps(len, 0.05);
			if (steps < 16) steps = 16;
			float bt = 0.0f;
			float bd = INFINITY;
			for (guint j = 0; j <= steps; j++) {
				double t = (double)j / (double)steps;
				graphene_point_t p;
				dtk_path_op_eval(op, t, &p);
				float d = (float)hypot((double)point->x - p.x,
						       (double)point->y - p.y);
				if (d < bd) {
					bd = d;
					bt = (float)t;
				}
			}
			/* Local ternary refinement around the best sample. */
			double lo = fmax(0.0, (double)bt - 1.0 / steps);
			double hi = fmin(1.0, (double)bt + 1.0 / steps);
			for (int iter = 0; iter < 20; iter++) {
				double m1 = lo + (hi - lo) / 3.0;
				double m2 = hi - (hi - lo) / 3.0;
				graphene_point_t p1, p2;
				dtk_path_op_eval(op, m1, &p1);
				dtk_path_op_eval(op, m2, &p2);
				double d1 = hypot((double)point->x - p1.x,
						  (double)point->y - p1.y);
				double d2 = hypot((double)point->x - p2.x,
						  (double)point->y - p2.y);
				if (d1 < d2)
					hi = m2;
				else
					lo = m1;
			}
			double tf = 0.5 * (lo + hi);
			graphene_point_t pf;
			dtk_path_op_eval(op, tf, &pf);
			float df = (float)hypot((double)point->x - pf.x,
						(double)point->y - pf.y);
			if (df < bd) {
				bd = df;
				bt = (float)tf;
			}
			if (bd <= best) {
				best = bd;
				bestp.contour = ci; bestp.idx = i; bestp.t = bt;
				found = TRUE;
			}
		}
	}
	if (!found)
		return FALSE;
	*result = bestp;
	if (distance)
		*distance = best;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* String conversion                                                   */
/* ------------------------------------------------------------------ */

static void append_float(GString *s, double v)
{
	g_string_append_printf(s, "%.17g", v);
}

static void append_float_raw(GString *s, double v)
{
	g_string_append_printf(s, "%.17g", v);
}

static void print_circle_contour(GString *string, const DtkPathContour *c)
{
	if (c->n_ops < 5)
		return;
	float cx = c->ops[1].pts[2].x;
	float cy = c->ops[0].pts[0].y;
	float r = c->ops[0].pts[0].x - cx;
	if (r < 0.0f) {
		r = -r;
	}
	append_float(string, cx + r);
	g_string_append_c(string, ' ');
	append_float(string, cy);
	float w = (float)0.70710678118654752440;
	g_string_append(string, " o 0 ");
	append_float(string, r);
	g_string_append(string, ", ");
	append_float(string, -r);
	g_string_append_c(string, ' ');
	append_float(string, r);
	g_string_append(string, ", ");
	append_float(string, w);
	g_string_append(string, " o ");
	append_float(string, -r);
	g_string_append(string, " 0, ");
	append_float(string, -r);
	g_string_append_c(string, ' ');
	append_float(string, -r);
	g_string_append(string, ", ");
	append_float(string, w);
	g_string_append(string, " o 0 ");
	append_float(string, -r);
	g_string_append(string, ", ");
	append_float(string, r);
	g_string_append_c(string, ' ');
	append_float(string, -r);
	g_string_append(string, ", ");
	append_float(string, w);
	g_string_append(string, " o ");
	append_float(string, r);
	g_string_append(string, " 0, ");
	append_float(string, r);
	g_string_append_c(string, ' ');
	append_float(string, r);
	g_string_append(string, ", ");
	append_float(string, w);
	g_string_append(string, " z");
}

static void print_rect_contour(GString *string, const DtkPathContour *c)
{
	if (c->n_ops < 5)
		return;
	float x = c->ops[0].pts[0].x, y = c->ops[0].pts[0].y;
	float w = c->ops[1].pts[1].x - x;
	float h = c->ops[2].pts[1].y - y;
	g_string_append(string, "M ");
	append_float_raw(string, x);
	g_string_append_c(string, ' ');
	append_float_raw(string, y);
	g_string_append(string, " h ");
	append_float_raw(string, w);
	g_string_append(string, " v ");
	append_float_raw(string, h);
	g_string_append(string, " h ");
	append_float_raw(string, -w);
	g_string_append(string, " z");
}

void gsk_path_print(GskPath *self, GString *string)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(string != NULL);
	for (guint ci = 0; ci < self->n_contours; ci++) {
		if (ci > 0)
			g_string_append_c(string, ' ');
		const DtkPathContour *c = &self->contours[ci];
		if (c->kind == DTK_CONTOUR_RECT) {
			print_rect_contour(string, c);
			continue;
		}
		if (c->kind == DTK_CONTOUR_CIRCLE) {
			g_string_append(string, "M ");
			print_circle_contour(string, c);
			continue;
		}
		for (guint i = 0; i < c->n_ops; i++) {
			const DtkPathOp *op = &c->ops[i];
			switch (op->op) {
			case GSK_PATH_MOVE:
				g_string_append(string, "M ");
				append_float(string, op->pts[0].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[0].y);
				break;
			case GSK_PATH_CLOSE:
				g_string_append(string, " Z");
				break;
			case GSK_PATH_LINE:
				g_string_append(string, " L ");
				append_float(string, op->pts[1].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[1].y);
				break;
			case GSK_PATH_QUAD:
				g_string_append(string, " Q ");
				append_float(string, op->pts[1].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[1].y);
				g_string_append(string, ", ");
				append_float(string, op->pts[2].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[2].y);
				break;
			case GSK_PATH_CUBIC:
				g_string_append(string, " C ");
				append_float(string, op->pts[1].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[1].y);
				g_string_append(string, ", ");
				append_float(string, op->pts[2].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[2].y);
				g_string_append(string, ", ");
				append_float(string, op->pts[3].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[3].y);
				break;
			case GSK_PATH_CONIC:
				g_string_append(string, " O ");
				append_float(string, op->pts[1].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[1].y);
				g_string_append(string, ", ");
				append_float(string, op->pts[2].x);
				g_string_append_c(string, ' ');
				append_float(string, op->pts[2].y);
				g_string_append(string, ", ");
				append_float(string, op->weight);
				break;
			default:
				break;
			}
		}
	}
}

char *gsk_path_to_string(GskPath *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	GString *s = g_string_new("");
	gsk_path_print(self, s);
	return g_string_free(s, FALSE);
}

/* ------------------------------------------------------------------ */
/* SVG path parser                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	const char *p;
} Parser;

static void p_skip_ws(Parser *ps)
{
	while (*ps->p && g_ascii_isspace(*ps->p))
		ps->p++;
}

static void p_skip_sep(Parser *ps)
{
	p_skip_ws(ps);
	if (*ps->p == ',') {
		ps->p++;
		p_skip_ws(ps);
	}
}

static gboolean p_number(Parser *ps, double *out)
{
	p_skip_sep(ps);
	char *end = NULL;
	double v = g_ascii_strtod(ps->p, &end);
	if (!end || end == ps->p)
		return FALSE;
	ps->p = end;
	*out = v;
	return TRUE;
}

static gboolean p_pair(Parser *ps, double *x, double *y)
{
	if (!p_number(ps, x))
		return FALSE;
	if (!p_number(ps, y))
		return FALSE;
	return TRUE;
}

static gboolean p_flag(Parser *ps, gboolean *out)
{
	p_skip_sep(ps);
	if (*ps->p != '0' && *ps->p != '1')
		return FALSE;
	*out = (*ps->p == '1');
	ps->p++;
	return TRUE;
}

static gboolean p_command(Parser *ps, char *cmd, gboolean first)
{
	const char *allowed = first ? "mM" : "mMhHvVzZlLcCsStTqQaAoO";
	p_skip_ws(ps);
	if (!*ps->p)
		return FALSE;
	if (!strchr(allowed, *ps->p))
		return FALSE;
	*cmd = *ps->p;
	ps->p++;
	return TRUE;
}

static gboolean p_at_end(Parser *ps)
{
	p_skip_ws(ps);
	return *ps->p == '\0';
}

GskPath *gsk_path_parse(const char *string)
{
	g_return_val_if_fail(string != NULL, NULL);
	GskPathBuilder *builder = gsk_path_builder_new();
	Parser ps = { string };
	double x = 0, y = 0;
	double start_x = 0, start_y = 0;
	double last_cubic_x = 0, last_cubic_y = 0;
	double last_quad_x = 0, last_quad_y = 0;
	char cmd = 0;
	char last_cmd = 0;
	gboolean first = TRUE;
	gboolean ok = TRUE;

	p_skip_ws(&ps);
	while (*ps.p) {
		if (!p_command(&ps, &cmd, first)) {
			/* Implicit repeat of the previous command. */
			if (!cmd) {
				ok = FALSE;
				break;
			}
		} else {
			first = FALSE;
		}
		if (p_at_end(&ps) && (cmd == 'Z' || cmd == 'z')) {
			/* handled below */
		} else if (p_at_end(&ps)) {
			ok = FALSE;
			break;
		}
		char ucmd = (char)g_ascii_toupper(cmd);
		gboolean rel = g_ascii_islower(cmd);
		if (ucmd != 'Z' && last_cmd == 'Z') {
			gsk_path_builder_move_to(builder, (float)x, (float)y);
			start_x = x;
			start_y = y;
		}
		switch (ucmd) {
		case 'Z':
			gsk_path_builder_close(builder);
			x = start_x;
			y = start_y;
			last_cmd = 'Z';
			cmd = 0;
			/* A close cannot be implicitly repeated. */
			if (!p_at_end(&ps)) {
				char next_cmd;
				Parser probe = ps;
				if (!p_command(&probe, &next_cmd, FALSE)) {
					ok = FALSE;
					goto done;
				}
			}
			break;
		case 'M': {
			double nx, ny;
			if (!p_pair(&ps, &nx, &ny)) {
				ok = FALSE;
				goto done;
			}
			if (rel) {
				nx += x;
				ny += y;
			}
			gsk_path_builder_move_to(builder, (float)nx, (float)ny);
			x = start_x = nx;
			y = start_y = ny;
			last_cmd = 'M';
			/* Subsequent pairs after M are implicit line-to. */
			while (TRUE) {
				Parser save = ps;
				double lx, ly;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p)) {
					ps = save;
					break;
				}
				if (!p_pair(&ps, &lx, &ly)) {
					ps = save;
					break;
				}
				if (rel) {
					lx += x;
					ly += y;
				}
				gsk_path_builder_line_to(builder, (float)lx, (float)ly);
				x = lx;
				y = ly;
				last_cmd = 'L';
			}
			cmd = 0;
			break;
		}
		case 'L': {
			while (TRUE) {
				double nx, ny;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p)) {
					ps = save;
					break;
				}
				if (!p_pair(&ps, &nx, &ny)) {
					ps = save;
					break;
				}
				if (rel) {
					nx += x;
					ny += y;
				}
				gsk_path_builder_line_to(builder, (float)nx, (float)ny);
				x = nx;
				y = ny;
				last_cmd = 'L';
				save = ps;
				p_skip_ws(&ps);
				if (*ps.p == ',') {
					ps.p++;
					continue;
				}
				ps = save;
				/* If a number follows directly, loop handles it. */
			}
			cmd = 0;
			break;
		}
		case 'H': {
			gboolean any = FALSE;
			while (TRUE) {
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				double nx;
				p_skip_sep(&ps);
				if (!p_number(&ps, &nx)) {
					ps = save;
					break;
				}
				if (rel)
					nx += x;
				gsk_path_builder_line_to(builder, (float)nx, (float)y);
				x = nx;
				last_cmd = 'H';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'V': {
			gboolean any = FALSE;
			while (TRUE) {
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				double ny;
				p_skip_sep(&ps);
				if (!p_number(&ps, &ny)) {
					ps = save;
					break;
				}
				if (rel)
					ny += y;
				gsk_path_builder_line_to(builder, (float)x, (float)ny);
				y = ny;
				last_cmd = 'V';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'C': {
			gboolean any = FALSE;
			while (TRUE) {
				double x1, y1, x2, y2, x3, y3;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				if (!p_pair(&ps, &x1, &y1) || !p_pair(&ps, &x2, &y2) ||
				    !p_pair(&ps, &x3, &y3)) {
					ps = save;
					break;
				}
				if (rel) {
					x1 += x; y1 += y;
					x2 += x; y2 += y;
					x3 += x; y3 += y;
				}
				gsk_path_builder_cubic_to(builder, (float)x1, (float)y1,
							  (float)x2, (float)y2,
							  (float)x3, (float)y3);
				last_cubic_x = x2;
				last_cubic_y = y2;
				x = x3;
				y = y3;
				last_cmd = 'C';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'S': {
			gboolean any = FALSE;
			while (TRUE) {
				double x2, y2, x3, y3;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				if (!p_pair(&ps, &x2, &y2) || !p_pair(&ps, &x3, &y3)) {
					ps = save;
					break;
				}
				if (rel) {
					x2 += x; y2 += y;
					x3 += x; y3 += y;
				}
				double x1 = x, y1 = y;
				if (last_cmd == 'C' || last_cmd == 'S') {
					x1 = 2.0 * x - last_cubic_x;
					y1 = 2.0 * y - last_cubic_y;
				}
				gsk_path_builder_cubic_to(builder, (float)x1, (float)y1,
							  (float)x2, (float)y2,
							  (float)x3, (float)y3);
				last_cubic_x = x2;
				last_cubic_y = y2;
				x = x3;
				y = y3;
				last_cmd = 'S';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'Q': {
			gboolean any = FALSE;
			while (TRUE) {
				double x1, y1, x2, y2;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				if (!p_pair(&ps, &x1, &y1) || !p_pair(&ps, &x2, &y2)) {
					ps = save;
					break;
				}
				if (rel) {
					x1 += x; y1 += y;
					x2 += x; y2 += y;
				}
				gsk_path_builder_quad_to(builder, (float)x1, (float)y1,
							 (float)x2, (float)y2);
				last_quad_x = x1;
				last_quad_y = y1;
				x = x2;
				y = y2;
				last_cmd = 'Q';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'T': {
			gboolean any = FALSE;
			while (TRUE) {
				double x2, y2;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				if (!p_pair(&ps, &x2, &y2)) {
					ps = save;
					break;
				}
				if (rel) {
					x2 += x;
					y2 += y;
				}
				double x1 = x, y1 = y;
				if (last_cmd == 'Q' || last_cmd == 'T') {
					x1 = 2.0 * x - last_quad_x;
					y1 = 2.0 * y - last_quad_y;
				}
				gsk_path_builder_quad_to(builder, (float)x1, (float)y1,
							 (float)x2, (float)y2);
				last_quad_x = x1;
				last_quad_y = y1;
				x = x2;
				y = y2;
				last_cmd = 'T';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'A': {
			gboolean any = FALSE;
			while (TRUE) {
				double rx, ry, rot, nx, ny;
				gboolean large, sweep;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				if (!p_number(&ps, &rx) || !p_number(&ps, &ry) ||
				    !p_number(&ps, &rot) || !p_flag(&ps, &large) ||
				    !p_flag(&ps, &sweep) || !p_pair(&ps, &nx, &ny)) {
					ps = save;
					break;
				}
				if (rel) {
					nx += x;
					ny += y;
				}
				gsk_path_builder_svg_arc_to(builder, (float)rx, (float)ry,
							    (float)rot, large, sweep,
							    (float)nx, (float)ny);
				x = nx;
				y = ny;
				last_cmd = 'A';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		case 'O': {
			gboolean any = FALSE;
			while (TRUE) {
				double x1, y1, x2, y2, w;
				Parser save = ps;
				p_skip_ws(&ps);
				if (!*ps.p || strchr("mMhHvVzZlLcCsStTqQaAoO", *ps.p))
					break;
				if (!p_pair(&ps, &x1, &y1) || !p_pair(&ps, &x2, &y2) ||
				    !p_number(&ps, &w)) {
					ps = save;
					break;
				}
				if (rel) {
					x1 += x; y1 += y;
					x2 += x; y2 += y;
				}
				gsk_path_builder_conic_to(builder, (float)x1, (float)y1,
							  (float)x2, (float)y2, (float)w);
				x = x2;
				y = y2;
				last_cmd = 'O';
				any = TRUE;
			}
			if (!any) {
				ok = FALSE;
				goto done;
			}
			cmd = 0;
			break;
		}
		default:
			ok = FALSE;
			goto done;
		}
		p_skip_ws(&ps);
	}
	/* Trailing comma is an error. */
	p_skip_ws(&ps);
	if (*ps.p == ',')
		ok = FALSE;
done:
	if (!ok) {
		gsk_path_builder_unref(builder);
		return NULL;
	}
	return gsk_path_builder_free_to_path(builder);
}

/* ------------------------------------------------------------------ */
/* foreach                                                             */
/* ------------------------------------------------------------------ */

static gboolean emit_line(const graphene_point_t *a, const graphene_point_t *b,
			  GskPathForeachFunc func, gpointer user_data)
{
	graphene_point_t pts[2] = { *a, *b };
	return func(GSK_PATH_LINE, pts, 2, 0.0f, user_data);
}

static gboolean emit_flattened(const DtkPathOp *op, GskPathForeachFunc func,
			       gpointer user_data)
{
	double len = 0.0;
	int npts = op->op == GSK_PATH_CUBIC ? 4 : 3;
	for (int k = 1; k < npts; k++) {
		double dx = (double)op->pts[k].x - op->pts[k - 1].x;
		double dy = (double)op->pts[k].y - op->pts[k - 1].y;
		len += sqrt(dx * dx + dy * dy);
	}
	guint steps = dtk_path_curve_steps(len, 0.25);
	graphene_point_t prev = op->pts[0];
	for (guint j = 1; j <= steps; j++) {
		graphene_point_t p;
		dtk_path_op_eval(op, (double)j / (double)steps, &p);
		if (!emit_line(&prev, &p, func, user_data))
			return FALSE;
		prev = p;
	}
	return TRUE;
}

gboolean gsk_path_foreach(GskPath *self, GskPathForeachFlags flags,
			  GskPathForeachFunc func, gpointer user_data)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(func != NULL, FALSE);
	for (guint ci = 0; ci < self->n_contours; ci++) {
		const DtkPathContour *c = &self->contours[ci];
		for (guint i = 0; i < c->n_ops; i++) {
			const DtkPathOp *op = &c->ops[i];
			graphene_point_t pts[4];
			gsize npts = 1;
			float weight = 0.0f;
			switch (op->op) {
			case GSK_PATH_MOVE:
				pts[0] = op->pts[0];
				npts = 1;
				if (!func(GSK_PATH_MOVE, pts, npts, 0.0f, user_data))
					return FALSE;
				break;
			case GSK_PATH_CLOSE:
			case GSK_PATH_LINE:
				pts[0] = op->pts[0];
				pts[1] = op->pts[1];
				npts = 2;
				if (!func(op->op, pts, npts, 0.0f, user_data))
					return FALSE;
				break;
			case GSK_PATH_QUAD:
				if (flags & GSK_PATH_FOREACH_ALLOW_QUAD) {
					pts[0] = op->pts[0];
					pts[1] = op->pts[1];
					pts[2] = op->pts[2];
					if (!func(GSK_PATH_QUAD, pts, 3, 0.0f, user_data))
						return FALSE;
				} else if (flags & GSK_PATH_FOREACH_ALLOW_CUBIC) {
					pts[0] = op->pts[0];
					pts[1] = (graphene_point_t){
						op->pts[0].x + 2.0f / 3.0f * (op->pts[1].x - op->pts[0].x),
						op->pts[0].y + 2.0f / 3.0f * (op->pts[1].y - op->pts[0].y)
					};
					pts[2] = (graphene_point_t){
						op->pts[2].x + 2.0f / 3.0f * (op->pts[1].x - op->pts[2].x),
						op->pts[2].y + 2.0f / 3.0f * (op->pts[1].y - op->pts[2].y)
					};
					pts[3] = op->pts[2];
					if (!func(GSK_PATH_CUBIC, pts, 4, 0.0f, user_data))
						return FALSE;
				} else if (!emit_flattened(op, func, user_data)) {
					return FALSE;
				}
				break;
			case GSK_PATH_CUBIC:
				if (flags & GSK_PATH_FOREACH_ALLOW_CUBIC) {
					for (int k = 0; k < 4; k++)
						pts[k] = op->pts[k];
					if (!func(GSK_PATH_CUBIC, pts, 4, 0.0f, user_data))
						return FALSE;
				} else if (!emit_flattened(op, func, user_data)) {
					return FALSE;
				}
				break;
			case GSK_PATH_CONIC:
				if (flags & GSK_PATH_FOREACH_ALLOW_CONIC) {
					pts[0] = op->pts[0];
					pts[1] = op->pts[1];
					pts[2] = op->pts[2];
					weight = op->weight;
					if (!func(GSK_PATH_CONIC, pts, 3, weight, user_data))
						return FALSE;
				} else if (flags & GSK_PATH_FOREACH_ALLOW_CUBIC) {
					float k = 2.0f * op->weight / 3.0f;
					pts[0] = op->pts[0];
					pts[1] = (graphene_point_t){
						op->pts[0].x + k * (op->pts[1].x - op->pts[0].x),
						op->pts[0].y + k * (op->pts[1].y - op->pts[0].y)
					};
					pts[2] = (graphene_point_t){
						op->pts[2].x - k * (op->pts[2].x - op->pts[1].x),
						op->pts[2].y - k * (op->pts[2].y - op->pts[1].y)
					};
					pts[3] = op->pts[2];
					if (!func(GSK_PATH_CUBIC, pts, 4, 0.0f, user_data))
						return FALSE;
				} else if (!emit_flattened(op, func, user_data)) {
					return FALSE;
				}
				break;
			default:
				break;
			}
		}
	}
	return TRUE;
}

gboolean gsk_path_equal(const GskPath *path1, const GskPath *path2)
{
	if (path1 == path2)
		return TRUE;
	if (!path1 || !path2 || path1->n_contours != path2->n_contours)
		return FALSE;
	for (guint ci = 0; ci < path1->n_contours; ci++) {
		const DtkPathContour *a = &path1->contours[ci];
		const DtkPathContour *b = &path2->contours[ci];
		if (a->n_ops != b->n_ops || a->closed != b->closed)
			return FALSE;
		for (guint i = 0; i < a->n_ops; i++) {
			const DtkPathOp *oa = &a->ops[i];
			const DtkPathOp *ob = &b->ops[i];
			if (oa->op != ob->op || oa->weight != ob->weight)
				return FALSE;
			int npts = oa->op == GSK_PATH_CUBIC ? 4 :
				   (oa->op == GSK_PATH_QUAD || oa->op == GSK_PATH_CONIC) ? 3 :
				   (oa->op == GSK_PATH_LINE || oa->op == GSK_PATH_CLOSE) ? 2 : 1;
			for (int k = 0; k < npts; k++) {
				if (oa->pts[k].x != ob->pts[k].x ||
				    oa->pts[k].y != ob->pts[k].y)
					return FALSE;
			}
		}
	}
	return TRUE;
}

GskPath *dtk_path_translate(GskPath *path, float dx, float dy)
{
	if (!path || (dx == 0.0f && dy == 0.0f))
		return path ? gsk_path_ref(path) : NULL;
	GskPathBuilder *b = gsk_path_builder_new();
	for (guint ci = 0; ci < path->n_contours; ci++) {
		const DtkPathContour *c = &path->contours[ci];
		if (c->n_ops == 0)
			continue;
		gsk_path_builder_move_to(b, c->ops[0].pts[0].x + dx, c->ops[0].pts[0].y + dy);
		for (guint i = 1; i < c->n_ops; i++) {
			const DtkPathOp *op = &c->ops[i];
			switch (op->op) {
			case GSK_PATH_LINE:
				gsk_path_builder_line_to(b, op->pts[1].x + dx, op->pts[1].y + dy);
				break;
			case GSK_PATH_QUAD:
				gsk_path_builder_quad_to(b, op->pts[1].x + dx, op->pts[1].y + dy,
							 op->pts[2].x + dx, op->pts[2].y + dy);
				break;
			case GSK_PATH_CUBIC:
				gsk_path_builder_cubic_to(b, op->pts[1].x + dx, op->pts[1].y + dy,
							  op->pts[2].x + dx, op->pts[2].y + dy,
							  op->pts[3].x + dx, op->pts[3].y + dy);
				break;
			case GSK_PATH_CONIC:
				gsk_path_builder_conic_to(b, op->pts[1].x + dx, op->pts[1].y + dy,
							  op->pts[2].x + dx, op->pts[2].y + dy,
							  op->weight);
				break;
			case GSK_PATH_CLOSE:
				gsk_path_builder_close(b);
				break;
			default:
				break;
			}
		}
	}
	return gsk_path_builder_free_to_path(b);
}
