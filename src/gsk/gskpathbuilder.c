/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK path builder: constructs immutable GskPath contours from
 * drawing commands, shapes, arcs and other paths.
 */
#include "gsk-path-private.h"

#include <math.h>
#include <string.h>

#define SQRT1_2 0.70710678118654752440

struct _GskPathBuilder {
	gint ref_count;
	DtkPathContour *contours;
	guint n_contours;
	guint cap_contours;
	DtkPathOp *ops;
	guint n_ops;
	guint cap_ops;
	graphene_point_t current_point;
	graphene_point_t current_start;
	gboolean has_current;
	gboolean current_closed;
};

static gpointer builder_boxed_copy(gpointer p)
{
	return gsk_path_builder_ref(p);
}

static void builder_boxed_free(gpointer p)
{
	gsk_path_builder_unref(p);
}

GType gsk_path_builder_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskPathBuilder", builder_boxed_copy,
						       builder_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GskPathBuilder *gsk_path_builder_new(void)
{
	GskPathBuilder *b = g_new0(GskPathBuilder, 1);
	b->ref_count = 1;
	b->current_point = GRAPHENE_POINT_INIT(0, 0);
	return b;
}

GskPathBuilder *gsk_path_builder_ref(GskPathBuilder *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	self->ref_count++;
	return self;
}

static void contour_clear(DtkPathContour *c)
{
	g_free(c->ops);
	c->ops = NULL;
	c->n_ops = 0;
}

static void builder_discard_current(GskPathBuilder *self)
{
	self->n_ops = 0;
	self->has_current = FALSE;
	self->current_closed = FALSE;
}

void gsk_path_builder_unref(GskPathBuilder *self)
{
	if (!self)
		return;
	if (--self->ref_count > 0)
		return;
	for (guint i = 0; i < self->n_contours; i++)
		contour_clear(&self->contours[i]);
	g_free(self->contours);
	g_free(self->ops);
	g_free(self);
}

static gboolean ops_point_equal(const DtkPathOp *op, graphene_point_t p)
{
	switch (op->op) {
	case GSK_PATH_MOVE:
		return op->pts[0].x == p.x && op->pts[0].y == p.y;
	case GSK_PATH_LINE:
	case GSK_PATH_CLOSE:
		return op->pts[1].x == p.x && op->pts[1].y == p.y;
	case GSK_PATH_QUAD:
	case GSK_PATH_CONIC:
		return op->pts[2].x == p.x && op->pts[2].y == p.y;
	case GSK_PATH_CUBIC:
		return op->pts[3].x == p.x && op->pts[3].y == p.y;
	default:
		return TRUE;
	}
}

static gboolean current_is_zero_length(const GskPathBuilder *self)
{
	if (self->n_ops <= 1)
		return FALSE;
	graphene_point_t p = self->current_start;
	for (guint i = 1; i < self->n_ops; i++) {
		if (!ops_point_equal(&self->ops[i], p))
			return FALSE;
	}
	return TRUE;
}

static graphene_point_t op_endpoint(const DtkPathOp *op)
{
	switch (op->op) {
	case GSK_PATH_MOVE:
		return op->pts[0];
	case GSK_PATH_LINE:
	case GSK_PATH_CLOSE:
		return op->pts[1];
	case GSK_PATH_QUAD:
	case GSK_PATH_CONIC:
		return op->pts[2];
	case GSK_PATH_CUBIC:
		return op->pts[3];
	default:
		return op->pts[0];
	}
}

static void builder_append_op(GskPathBuilder *self, const DtkPathOp *op)
{
	if (!self->has_current) {
		DtkPathOp mv = { .op = GSK_PATH_MOVE, .weight = 0.0f };
		mv.pts[0] = self->current_point;
		self->current_start = self->current_point;
		if (self->n_ops == self->cap_ops) {
			self->cap_ops = self->cap_ops ? self->cap_ops * 2 : 16;
			self->ops = g_renew(DtkPathOp, self->ops, self->cap_ops);
		}
		self->ops[self->n_ops++] = mv;
		self->has_current = TRUE;
		self->current_closed = FALSE;
	}
	if (self->n_ops == self->cap_ops) {
		self->cap_ops = self->cap_ops ? self->cap_ops * 2 : 16;
		self->ops = g_renew(DtkPathOp, self->ops, self->cap_ops);
	}
	self->ops[self->n_ops++] = *op;
	self->current_point = op_endpoint(op);
}

static void builder_push_contour_copy(GskPathBuilder *self, const DtkPathContour *src)
{
	if (!src || src->n_ops == 0)
		return;
	if (self->n_contours == self->cap_contours) {
		self->cap_contours = self->cap_contours ? self->cap_contours * 2 : 8;
		self->contours = g_renew(DtkPathContour, self->contours, self->cap_contours);
	}
	DtkPathContour *dst = &self->contours[self->n_contours++];
	dst->ops = g_new(DtkPathOp, src->n_ops);
	memcpy(dst->ops, src->ops, sizeof(DtkPathOp) * src->n_ops);
	dst->n_ops = src->n_ops;
	dst->closed = src->closed;
	dst->zero_length = src->zero_length;
	dst->kind = src->kind;
}

static void builder_end_current(GskPathBuilder *self)
{
	if (!self->has_current) {
		self->n_ops = 0;
		return;
	}
	if (self->n_contours == self->cap_contours) {
		self->cap_contours = self->cap_contours ? self->cap_contours * 2 : 8;
		self->contours = g_renew(DtkPathContour, self->contours, self->cap_contours);
	}
	DtkPathContour *dst = &self->contours[self->n_contours++];
	dst->ops = g_new(DtkPathOp, self->n_ops);
	memcpy(dst->ops, self->ops, sizeof(DtkPathOp) * self->n_ops);
	dst->n_ops = self->n_ops;
	dst->closed = self->current_closed;
	dst->zero_length = current_is_zero_length(self);
	dst->kind = DTK_CONTOUR_STANDARD;
	builder_discard_current(self);
}

GskPath *gsk_path_builder_to_path(GskPathBuilder *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	builder_end_current(self);
	GskPath *path = g_new0(GskPath, 1);
	path->ref_count = 1;
	path->n_contours = self->n_contours;
	path->contours = self->contours;
	self->contours = NULL;
	self->n_contours = 0;
	self->cap_contours = 0;
	self->n_ops = 0;
	self->has_current = FALSE;
	self->current_closed = FALSE;
	self->current_point = GRAPHENE_POINT_INIT(0, 0);
	return path;
}

GskPath *gsk_path_builder_free_to_path(GskPathBuilder *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	GskPath *path = gsk_path_builder_to_path(self);
	gsk_path_builder_unref(self);
	return path;
}

const graphene_point_t *gsk_path_builder_get_current_point(GskPathBuilder *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	return &self->current_point;
}

void gsk_path_builder_move_to(GskPathBuilder *self, float x, float y)
{
	g_return_if_fail(self != NULL);
	builder_end_current(self);
	self->current_point = GRAPHENE_POINT_INIT(x, y);
	self->current_start = self->current_point;
	self->has_current = TRUE;
	self->current_closed = FALSE;
	self->n_ops = 0;
	DtkPathOp mv = { .op = GSK_PATH_MOVE, .weight = 0.0f };
	mv.pts[0] = self->current_point;
	if (self->cap_ops == 0) {
		self->cap_ops = 16;
		self->ops = g_renew(DtkPathOp, self->ops, self->cap_ops);
	}
	self->ops[self->n_ops++] = mv;
}

void gsk_path_builder_rel_move_to(GskPathBuilder *self, float x, float y)
{
	g_return_if_fail(self != NULL);
	gsk_path_builder_move_to(self, self->current_point.x + x, self->current_point.y + y);
}

void gsk_path_builder_line_to(GskPathBuilder *self, float x, float y)
{
	g_return_if_fail(self != NULL);
	DtkPathOp op = { .op = GSK_PATH_LINE, .weight = 0.0f };
	op.pts[0] = self->current_point;
	op.pts[1] = GRAPHENE_POINT_INIT(x, y);
	builder_append_op(self, &op);
}

void gsk_path_builder_rel_line_to(GskPathBuilder *self, float x, float y)
{
	g_return_if_fail(self != NULL);
	gsk_path_builder_line_to(self, self->current_point.x + x, self->current_point.y + y);
}

void gsk_path_builder_quad_to(GskPathBuilder *self, float x1, float y1, float x2, float y2)
{
	g_return_if_fail(self != NULL);
	DtkPathOp op = { .op = GSK_PATH_QUAD, .weight = 0.0f };
	op.pts[0] = self->current_point;
	op.pts[1] = GRAPHENE_POINT_INIT(x1, y1);
	op.pts[2] = GRAPHENE_POINT_INIT(x2, y2);
	builder_append_op(self, &op);
}

void gsk_path_builder_rel_quad_to(GskPathBuilder *self, float x1, float y1, float x2, float y2)
{
	g_return_if_fail(self != NULL);
	graphene_point_t p = self->current_point;
	gsk_path_builder_quad_to(self, p.x + x1, p.y + y1, p.x + x2, p.y + y2);
}

void gsk_path_builder_cubic_to(GskPathBuilder *self, float x1, float y1, float x2, float y2,
			       float x3, float y3)
{
	g_return_if_fail(self != NULL);
	DtkPathOp op = { .op = GSK_PATH_CUBIC, .weight = 0.0f };
	op.pts[0] = self->current_point;
	op.pts[1] = GRAPHENE_POINT_INIT(x1, y1);
	op.pts[2] = GRAPHENE_POINT_INIT(x2, y2);
	op.pts[3] = GRAPHENE_POINT_INIT(x3, y3);
	builder_append_op(self, &op);
}

void gsk_path_builder_rel_cubic_to(GskPathBuilder *self, float x1, float y1, float x2, float y2,
				   float x3, float y3)
{
	g_return_if_fail(self != NULL);
	graphene_point_t p = self->current_point;
	gsk_path_builder_cubic_to(self, p.x + x1, p.y + y1, p.x + x2, p.y + y2,
				  p.x + x3, p.y + y3);
}

void gsk_path_builder_conic_to(GskPathBuilder *self, float x1, float y1, float x2, float y2,
			       float weight)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(weight >= 0.0f);
	DtkPathOp op = { .op = GSK_PATH_CONIC, .weight = weight };
	op.pts[0] = self->current_point;
	op.pts[1] = GRAPHENE_POINT_INIT(x1, y1);
	op.pts[2] = GRAPHENE_POINT_INIT(x2, y2);
	builder_append_op(self, &op);
}

void gsk_path_builder_rel_conic_to(GskPathBuilder *self, float x1, float y1, float x2, float y2,
				   float weight)
{
	g_return_if_fail(self != NULL);
	graphene_point_t p = self->current_point;
	gsk_path_builder_conic_to(self, p.x + x1, p.y + y1, p.x + x2, p.y + y2, weight);
}

void gsk_path_builder_close(GskPathBuilder *self)
{
	g_return_if_fail(self != NULL);
	if (!self->has_current)
		return;
	DtkPathOp op = { .op = GSK_PATH_CLOSE, .weight = 0.0f };
	op.pts[0] = self->current_point;
	op.pts[1] = self->current_start;
	self->current_closed = TRUE;
	builder_append_op(self, &op);
	self->current_point = self->current_start;
	builder_end_current(self);
}

void gsk_path_builder_arc_to(GskPathBuilder *self, float x1, float y1, float x2, float y2)
{
	g_return_if_fail(self != NULL);
	gsk_path_builder_conic_to(self, x1, y1, x2, y2, (float)SQRT1_2);
}

void gsk_path_builder_rel_arc_to(GskPathBuilder *self, float x1, float y1, float x2, float y2)
{
	g_return_if_fail(self != NULL);
	graphene_point_t p = self->current_point;
	gsk_path_builder_arc_to(self, p.x + x1, p.y + y1, p.x + x2, p.y + y2);
}

static void arc_segment(GskPathBuilder *self, double cx, double cy, double rx, double ry,
			double sin_phi, double cos_phi,
			double sin_th0, double cos_th0,
			double sin_th1, double cos_th1, double t)
{
	double x1 = rx * (cos_th0 - t * sin_th0);
	double y1 = ry * (sin_th0 + t * cos_th0);
	double x3 = rx * cos_th1;
	double y3 = ry * sin_th1;
	double x2 = x3 + rx * (t * sin_th1);
	double y2 = y3 + ry * (-t * cos_th1);
	gsk_path_builder_cubic_to(self,
				  (float)(cx + cos_phi * x1 - sin_phi * y1),
				  (float)(cy + sin_phi * x1 + cos_phi * y1),
				  (float)(cx + cos_phi * x2 - sin_phi * y2),
				  (float)(cy + sin_phi * x2 + cos_phi * y2),
				  (float)(cx + cos_phi * x3 - sin_phi * y3),
				  (float)(cy + sin_phi * x3 + cos_phi * y3));
}

void gsk_path_builder_svg_arc_to(GskPathBuilder *self, float rx, float ry,
				 float x_axis_rotation, gboolean large_arc,
				 gboolean positive_sweep, float x, float y)
{
	g_return_if_fail(self != NULL);
	double x1 = self->current_point.x;
	double y1 = self->current_point.y;
	double x2 = x, y2 = y;
	if (x1 == x2 && y1 == y2)
		return;
	if (!isfinite(rx) || !isfinite(ry) || rx == 0.0f || ry == 0.0f) {
		gsk_path_builder_line_to(self, x, y);
		return;
	}
	double phi = (double)x_axis_rotation * M_PI / 180.0;
	double sin_phi = sin(phi), cos_phi = cos(phi);
	rx = fabsf(rx);
	ry = fabsf(ry);
	double mid_x = (x1 - x2) / 2.0;
	double mid_y = (y1 - y2) / 2.0;
	double x1_ = cos_phi * mid_x + sin_phi * mid_y;
	double y1_ = -sin_phi * mid_x + cos_phi * mid_y;
	double lambda = (x1_ / rx) * (x1_ / rx) + (y1_ / ry) * (y1_ / ry);
	if (lambda > 1.0) {
		lambda = sqrt(lambda);
		rx *= lambda;
		ry *= lambda;
	}
	double d = (rx * y1_) * (rx * y1_) + (ry * x1_) * (ry * x1_);
	if (d == 0.0) {
		gsk_path_builder_line_to(self, x, y);
		return;
	}
	double k = sqrt(fabs((rx * ry) * (rx * ry) / d - 1.0));
	if (positive_sweep == large_arc)
		k = -k;
	double cx_ = k * rx * y1_ / ry;
	double cy_ = -k * ry * x1_ / rx;
	double cx = cos_phi * cx_ - sin_phi * cy_ + (x1 + x2) / 2.0;
	double cy = sin_phi * cx_ + cos_phi * cy_ + (y1 + y2) / 2.0;
	double ux = (x1_ - cx_) / rx, uy = (y1_ - cy_) / ry;
	double vx = (-x1_ - cx_) / rx, vy = (-y1_ - cy_) / ry;
	double u_len = sqrt(ux * ux + uy * uy);
	double v_len = sqrt(vx * vx + vy * vy);
	if (u_len == 0.0 || v_len == 0.0) {
		gsk_path_builder_line_to(self, x, y);
		return;
	}
	double cos_theta1 = ux / u_len;
	if (cos_theta1 > 1.0) cos_theta1 = 1.0;
	if (cos_theta1 < -1.0) cos_theta1 = -1.0;
	double theta1 = acos(cos_theta1);
	if (uy < 0.0)
		theta1 = -theta1;
	double cos_delta = (ux * vx + uy * vy) / (u_len * v_len);
	if (cos_delta > 1.0) cos_delta = 1.0;
	if (cos_delta < -1.0) cos_delta = -1.0;
	double delta_theta = acos(cos_delta);
	if (ux * vy - uy * vx < 0.0)
		delta_theta = -delta_theta;
	if (positive_sweep && delta_theta < 0.0)
		delta_theta += 2.0 * M_PI;
	else if (!positive_sweep && delta_theta > 0.0)
		delta_theta -= 2.0 * M_PI;
	int n_segs = (int)ceil(fabs(delta_theta / (M_PI_2 + 0.001)));
	if (n_segs < 1)
		n_segs = 1;
	if (n_segs > 64)
		n_segs = 64;
	double d_theta = delta_theta / n_segs;
	double sin_th1 = sin(theta1), cos_th1 = cos(theta1);
	double th_half = d_theta / 2.0;
	double t = (8.0 / 3.0) * sin(th_half / 2.0) * sin(th_half / 2.0) /
		   (fabs(sin(th_half)) < 1e-12 ? (th_half / 2.0) : sin(th_half));
	for (int i = 0; i < n_segs; i++) {
		double theta = theta1;
		theta1 = theta + d_theta;
		double sin_th0 = sin_th1, cos_th0 = cos_th1;
		sin_th1 = sin(theta1);
		cos_th1 = cos(theta1);
		arc_segment(self, cx, cy, rx, ry, sin_phi, cos_phi,
			    sin_th0, cos_th0, sin_th1, cos_th1, t);
	}
}

void gsk_path_builder_rel_svg_arc_to(GskPathBuilder *self, float rx, float ry,
				     float x_axis_rotation, gboolean large_arc,
				     gboolean positive_sweep, float x, float y)
{
	g_return_if_fail(self != NULL);
	gsk_path_builder_svg_arc_to(self, rx, ry, x_axis_rotation, large_arc,
				    positive_sweep, self->current_point.x + x,
				    self->current_point.y + y);
}

static double angle_between_point(double cx, double cy, double ax, double ay,
				  double bx, double by)
{
	double a1 = atan2(ay - cy, ax - cx);
	double a2 = atan2(by - cy, bx - cx);
	double d = a2 - a1;
	while (d > M_PI) d -= 2.0 * M_PI;
	while (d < -M_PI) d += 2.0 * M_PI;
	return d;
}

void gsk_path_builder_html_arc_to(GskPathBuilder *self, float x1, float y1, float x2,
				  float y2, float radius)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(radius > 0.0f);
	double angle = angle_between_point(x1, y1, self->current_point.x,
					   self->current_point.y, x2, y2);
	if (fabs(angle) < 3e-3f) {
		gsk_path_builder_line_to(self, x2, y2);
		return;
	}
	double b = radius / tan(fabs(angle / 2.0));
	double t1x = self->current_point.x - x1, t1y = self->current_point.y - y1;
	double l1 = hypot(t1x, t1y);
	double t2x = x2 - x1, t2y = y2 - y1;
	double l2 = hypot(t2x, t2y);
	if (l1 == 0.0 || l2 == 0.0) {
		gsk_path_builder_line_to(self, x2, y2);
		return;
	}
	t1x /= l1; t1y /= l1;
	t2x /= l2; t2y /= l2;
	double px = x1 + b * t1x, py = y1 + b * t1y;
	double qx = x1 + b * t2x, qy = y1 + b * t2y;
	gsk_path_builder_line_to(self, (float)px, (float)py);
	gsk_path_builder_svg_arc_to(self, radius, radius, 0.0f, FALSE, angle < 0.0,
				    (float)qx, (float)qy);
}

void gsk_path_builder_rel_html_arc_to(GskPathBuilder *self, float x1, float y1, float x2,
				      float y2, float radius)
{
	g_return_if_fail(self != NULL);
	graphene_point_t p = self->current_point;
	gsk_path_builder_html_arc_to(self, p.x + x1, p.y + y1, p.x + x2, p.y + y2, radius);
}

/* ------------------------------------------------------------------ */
/* Shapes                                                              */
/* ------------------------------------------------------------------ */

static void push_ops_kind(GskPathBuilder *self, DtkPathOp *ops, guint n_ops, gboolean closed,
			  DtkContourKind kind)
{
	if (n_ops == 0)
		return;
	builder_end_current(self);
	if (self->n_contours == self->cap_contours) {
		self->cap_contours = self->cap_contours ? self->cap_contours * 2 : 8;
		self->contours = g_renew(DtkPathContour, self->contours, self->cap_contours);
	}
	DtkPathContour *c = &self->contours[self->n_contours++];
	c->ops = g_new(DtkPathOp, n_ops);
	memcpy(c->ops, ops, sizeof(DtkPathOp) * n_ops);
	c->n_ops = n_ops;
	c->closed = closed;
	c->zero_length = FALSE;
	c->kind = kind;
	if (n_ops > 1) {
		graphene_point_t p0 = ops[0].pts[0];
		gboolean all_same = TRUE;
		for (guint i = 1; i < n_ops; i++) {
			if (!ops_point_equal(&ops[i], p0)) {
				all_same = FALSE;
				break;
			}
		}
		c->zero_length = all_same;
	}
}

void gsk_path_builder_add_rect(GskPathBuilder *self, const graphene_rect_t *rect)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(rect != NULL);
	graphene_rect_t r = *rect;
	if (r.size.width < 0.0f) {
		r.origin.x += r.size.width;
		r.size.width = -r.size.width;
	}
	if (r.size.height < 0.0f) {
		r.origin.y += r.size.height;
		r.size.height = -r.size.height;
	}
	float x = r.origin.x, y = r.origin.y;
	float w = r.size.width, h = r.size.height;
	DtkPathOp ops[5];
	memset(ops, 0, sizeof(ops));
	ops[0].op = GSK_PATH_MOVE;
	ops[0].pts[0] = GRAPHENE_POINT_INIT(x, y);
	ops[1].op = GSK_PATH_LINE;
	ops[1].pts[0] = GRAPHENE_POINT_INIT(x, y);
	ops[1].pts[1] = GRAPHENE_POINT_INIT(x + w, y);
	ops[2].op = GSK_PATH_LINE;
	ops[2].pts[0] = GRAPHENE_POINT_INIT(x + w, y);
	ops[2].pts[1] = GRAPHENE_POINT_INIT(x + w, y + h);
	ops[3].op = GSK_PATH_LINE;
	ops[3].pts[0] = GRAPHENE_POINT_INIT(x + w, y + h);
	ops[3].pts[1] = GRAPHENE_POINT_INIT(x, y + h);
	ops[4].op = GSK_PATH_CLOSE;
	ops[4].pts[0] = GRAPHENE_POINT_INIT(x, y + h);
	ops[4].pts[1] = GRAPHENE_POINT_INIT(x, y);
	push_ops_kind(self, ops, 5, TRUE, DTK_CONTOUR_RECT);
}

void gsk_path_builder_add_rounded_rect(GskPathBuilder *self, const GskRoundedRect *rect)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(rect != NULL);
	graphene_rect_t r = rect->bounds;
	if (r.size.width < 0.0f) {
		r.origin.x += r.size.width;
		r.size.width = -r.size.width;
	}
	if (r.size.height < 0.0f) {
		r.origin.y += r.size.height;
		r.size.height = -r.size.height;
	}
	float x = r.origin.x, y = r.origin.y, w = r.size.width, h = r.size.height;
	float rw[4], rh[4];
	for (int i = 0; i < 4; i++) {
		rw[i] = rect->corner[i].width > 0.0f ? rect->corner[i].width : 0.0f;
		rh[i] = rect->corner[i].height > 0.0f ? rect->corner[i].height : 0.0f;
		if (rw[i] <= 0.0f || rh[i] <= 0.0f)
			rw[i] = rh[i] = 0.0f;
	}
	/* Scale corner radii down so adjacent corners fit each side. */
	if (rw[0] + rw[1] > w && rw[0] + rw[1] > 0.0f) {
		float s = w / (rw[0] + rw[1]);
		rw[0] *= s; rw[1] *= s;
	}
	if (rw[3] + rw[2] > w && rw[3] + rw[2] > 0.0f) {
		float s = w / (rw[3] + rw[2]);
		rw[3] *= s; rw[2] *= s;
	}
	if (rh[0] + rh[3] > h && rh[0] + rh[3] > 0.0f) {
		float s = h / (rh[0] + rh[3]);
		rh[0] *= s; rh[3] *= s;
	}
	if (rh[1] + rh[2] > h && rh[1] + rh[2] > 0.0f) {
		float s = h / (rh[1] + rh[2]);
		rh[1] *= s; rh[2] *= s;
	}

	GArray *arr = g_array_new(FALSE, TRUE, sizeof(DtkPathOp));
	DtkPathOp op;
	memset(&op, 0, sizeof(op));
	op.op = GSK_PATH_MOVE;
	op.pts[0] = GRAPHENE_POINT_INIT(x + rw[0], y);
	g_array_append_val(arr, op);
	graphene_point_t cur = op.pts[0];
#define ADD_LINE(px, py) \
	do { \
		memset(&op, 0, sizeof(op)); \
		op.op = GSK_PATH_LINE; \
		op.pts[0] = cur; \
		op.pts[1] = GRAPHENE_POINT_INIT((px), (py)); \
		g_array_append_val(arr, op); \
		cur = op.pts[1]; \
	} while (0)
#define ADD_CONIC(cx, cy, ex, ey) \
	do { \
		memset(&op, 0, sizeof(op)); \
		op.op = GSK_PATH_CONIC; \
		op.weight = (float)SQRT1_2; \
		op.pts[0] = cur; \
		op.pts[1] = GRAPHENE_POINT_INIT((cx), (cy)); \
		op.pts[2] = GRAPHENE_POINT_INIT((ex), (ey)); \
		g_array_append_val(arr, op); \
		cur = op.pts[2]; \
	} while (0)
	ADD_LINE(x + w - rw[1], y);
	if (rw[1] > 0.0f && rh[1] > 0.0f)
		ADD_CONIC(x + w, y, x + w, y + rh[1]);
	ADD_LINE(x + w, y + h - rh[2]);
	if (rw[2] > 0.0f && rh[2] > 0.0f)
		ADD_CONIC(x + w, y + h, x + w - rw[2], y + h);
	ADD_LINE(x + rw[3], y + h);
	if (rw[3] > 0.0f && rh[3] > 0.0f)
		ADD_CONIC(x, y + h, x, y + h - rh[3]);
	ADD_LINE(x, y + rh[0]);
	if (rw[0] > 0.0f && rh[0] > 0.0f)
		ADD_CONIC(x, y, x + rw[0], y);
	memset(&op, 0, sizeof(op));
	op.op = GSK_PATH_CLOSE;
	op.pts[0] = cur;
	op.pts[1] = GRAPHENE_POINT_INIT(x + rw[0], y);
	g_array_append_val(arr, op);
#undef ADD_LINE
#undef ADD_CONIC
	push_ops_kind(self, (DtkPathOp *)arr->data, arr->len, TRUE, DTK_CONTOUR_STANDARD);
	g_array_free(arr, TRUE);
}

void gsk_path_builder_add_circle(GskPathBuilder *self, const graphene_point_t *center,
				 float radius)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(center != NULL);
	g_return_if_fail(radius >= 0.0f);
	float cx = center->x, cy = center->y;
	float r = radius > 0.0f ? radius : 0.0f;
	DtkPathOp ops[6];
	memset(ops, 0, sizeof(ops));
	ops[0].op = GSK_PATH_MOVE;
	ops[0].pts[0] = GRAPHENE_POINT_INIT(cx + r, cy);
	ops[1].op = GSK_PATH_CONIC;
	ops[1].weight = (float)SQRT1_2;
	ops[1].pts[0] = GRAPHENE_POINT_INIT(cx + r, cy);
	ops[1].pts[1] = GRAPHENE_POINT_INIT(cx + r, cy + r);
	ops[1].pts[2] = GRAPHENE_POINT_INIT(cx, cy + r);
	ops[2] = ops[1];
	ops[2].pts[0] = ops[1].pts[2];
	ops[2].pts[1] = GRAPHENE_POINT_INIT(cx - r, cy + r);
	ops[2].pts[2] = GRAPHENE_POINT_INIT(cx - r, cy);
	ops[3] = ops[1];
	ops[3].pts[0] = ops[2].pts[2];
	ops[3].pts[1] = GRAPHENE_POINT_INIT(cx - r, cy - r);
	ops[3].pts[2] = GRAPHENE_POINT_INIT(cx, cy - r);
	ops[4] = ops[1];
	ops[4].pts[0] = ops[3].pts[2];
	ops[4].pts[1] = GRAPHENE_POINT_INIT(cx + r, cy - r);
	ops[4].pts[2] = GRAPHENE_POINT_INIT(cx + r, cy);
	ops[5].op = GSK_PATH_CLOSE;
	ops[5].pts[0] = ops[4].pts[2];
	ops[5].pts[1] = ops[0].pts[0];
	push_ops_kind(self, ops, 6, TRUE, DTK_CONTOUR_CIRCLE);
}

/* ------------------------------------------------------------------ */
/* Combining paths                                                     */
/* ------------------------------------------------------------------ */

void gsk_path_builder_add_path(GskPathBuilder *self, GskPath *path)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(path != NULL);
	builder_end_current(self);
	for (guint i = 0; i < path->n_contours; i++)
		builder_push_contour_copy(self, &path->contours[i]);
}

static void append_reversed_path(GskPathBuilder *tb, GskPath *path)
{
	for (guint ci = path->n_contours; ci-- > 0;) {
		const DtkPathContour *c = &path->contours[ci];
		if (c->n_ops == 0)
			continue;
		gboolean closed = c->closed;
		guint last = c->n_ops - 1;
		gboolean has_close = closed && c->ops[last].op == GSK_PATH_CLOSE;
		if (c->n_ops == 1) {
			gsk_path_builder_move_to(tb, c->ops[0].pts[0].x, c->ops[0].pts[0].y);
			if (closed)
				gsk_path_builder_close(tb);
			continue;
		}
		graphene_point_t start = has_close ? c->ops[last].pts[1] : op_endpoint(&c->ops[last]);
		gsk_path_builder_move_to(tb, start.x, start.y);
		guint first = has_close ? last - 1 : last;
		if (has_close && last >= 1) {
			graphene_point_t to = c->ops[last].pts[0];
			gsk_path_builder_line_to(tb, to.x, to.y);
		}
		for (guint i = first + 1; i-- > 1;) {
			const DtkPathOp *op = &c->ops[i];
			graphene_point_t p0 = op_endpoint(op);
			graphene_point_t p1 = op->pts[0];
			switch (op->op) {
			case GSK_PATH_LINE:
				gsk_path_builder_line_to(tb, p1.x, p1.y);
				break;
			case GSK_PATH_QUAD:
				gsk_path_builder_quad_to(tb, op->pts[1].x, op->pts[1].y,
							 p1.x, p1.y);
				break;
			case GSK_PATH_CUBIC:
				gsk_path_builder_cubic_to(tb, op->pts[2].x, op->pts[2].y,
							  op->pts[1].x, op->pts[1].y,
							  p1.x, p1.y);
				break;
			case GSK_PATH_CONIC:
				gsk_path_builder_conic_to(tb, op->pts[1].x, op->pts[1].y,
							  p1.x, p1.y, op->weight);
				break;
			case GSK_PATH_CLOSE:
				gsk_path_builder_line_to(tb, p1.x, p1.y);
				break;
			default:
				(void)p0;
				break;
			}
		}
		if (closed)
			gsk_path_builder_close(tb);
	}
}

void gsk_path_builder_add_reverse_path(GskPathBuilder *self, GskPath *path)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(path != NULL);
	builder_end_current(self);
	GskPathBuilder *tb = gsk_path_builder_new();
	append_reversed_path(tb, path);
	GskPath *tmp = gsk_path_builder_to_path(tb);
	gsk_path_builder_unref(tb);
	for (guint i = 0; i < tmp->n_contours; i++)
		builder_push_contour_copy(self, &tmp->contours[i]);
	gsk_path_unref(tmp);
}

/* ------------------------------------------------------------------ */
/* add_segment (curve splitting)                                       */
/* ------------------------------------------------------------------ */

static graphene_point_t pt_lerp(graphene_point_t a, graphene_point_t b, double t)
{
	return (graphene_point_t){
		(float)((double)a.x + ((double)b.x - a.x) * t),
		(float)((double)a.y + ((double)b.y - a.y) * t)
	};
}

static void builder_subcurve(GskPathBuilder *tb, const DtkPathOp *op, double t0, double t1)
{
	if (t0 < 0.0) t0 = 0.0;
	if (t0 > 1.0) t0 = 1.0;
	if (t1 < 0.0) t1 = 0.0;
	if (t1 > 1.0) t1 = 1.0;
	if (t1 <= t0) {
		graphene_point_t p;
		dtk_path_op_eval(op, t0, &p);
		if (op->op == GSK_PATH_MOVE)
			gsk_path_builder_move_to(tb, p.x, p.y);
		else
			gsk_path_builder_line_to(tb, p.x, p.y);
		return;
	}
	graphene_point_t p1;
	dtk_path_op_eval(op, t1, &p1);
	switch (op->op) {
	case GSK_PATH_LINE:
	case GSK_PATH_CLOSE:
	case GSK_PATH_MOVE:
		gsk_path_builder_line_to(tb, p1.x, p1.y);
		break;
	case GSK_PATH_QUAD: {
		graphene_point_t a0 = op->pts[0], a1 = op->pts[1], a2 = op->pts[2];
		graphene_point_t b1 = pt_lerp(a0, a1, t1);
		graphene_point_t b2 = pt_lerp(a1, a2, t1);
		graphene_point_t c = pt_lerp(b1, b2, t1);
		double u = t0 / t1;
		graphene_point_t d1 = pt_lerp(a0, b1, u);
		graphene_point_t d2 = pt_lerp(b1, c, u);
		graphene_point_t s = pt_lerp(d1, d2, u);
		graphene_point_t ctrl = pt_lerp(d2, c, 0.0);
		/* Right part of split at u has controls (s, d2, c). */
		(void)s;
		gsk_path_builder_quad_to(tb, ctrl.x, ctrl.y, c.x, c.y);
		break;
	}
	case GSK_PATH_CUBIC: {
		graphene_point_t a0 = op->pts[0], a1 = op->pts[1];
		graphene_point_t a2 = op->pts[2], a3 = op->pts[3];
		graphene_point_t b01 = pt_lerp(a0, a1, t1);
		graphene_point_t b12 = pt_lerp(a1, a2, t1);
		graphene_point_t b23 = pt_lerp(a2, a3, t1);
		graphene_point_t b012 = pt_lerp(b01, b12, t1);
		graphene_point_t b123 = pt_lerp(b12, b23, t1);
		graphene_point_t c = pt_lerp(b012, b123, t1);
		/* Left part controls (a0, b01, b012, c); split at u = t0/t1. */
		double u = t0 / t1;
		graphene_point_t d01 = pt_lerp(a0, b01, u);
		graphene_point_t d12 = pt_lerp(b01, b012, u);
		graphene_point_t d23 = pt_lerp(b012, c, u);
		graphene_point_t d012 = pt_lerp(d01, d12, u);
		graphene_point_t d123 = pt_lerp(d12, d23, u);
		graphene_point_t s = pt_lerp(d012, d123, u);
		/* Right part controls (s, d123, d23, c). */
		(void)s;
		gsk_path_builder_cubic_to(tb, d123.x, d123.y, d23.x, d23.y, c.x, c.y);
		break;
	}
	case GSK_PATH_CONIC: {
		double w = op->weight;
		double t = t1;
		double mt = 1.0 - t;
		double a = mt + t * w;
		double D = mt * mt + 2.0 * w * t * mt + t * t;
		if (a <= 1e-12 || D <= 1e-12) {
			gsk_path_builder_line_to(tb, p1.x, p1.y);
			break;
		}
		graphene_point_t P01 = {
			(float)((mt * op->pts[0].x + t * w * op->pts[1].x) / a),
			(float)((mt * op->pts[0].y + t * w * op->pts[1].y) / a)
		};
		graphene_point_t Q = p1;
		double wL = a / sqrt(D);
		/* Left part (P0, P01, Q) with weight wL; take right of split at u. */
		double u = t0 / t1;
		double mu = 1.0 - u;
		double b = mu * wL + u;
		double D2 = mu * mu + 2.0 * wL * u * mu + u * u;
		if (b <= 1e-12 || D2 <= 1e-12) {
			gsk_path_builder_line_to(tb, p1.x, p1.y);
			break;
		}
		graphene_point_t ctrl = {
			(float)((mu * wL * P01.x + u * op->pts[0].x) / b),
			(float)((mu * wL * P01.y + u * op->pts[0].y) / b)
		};
		/* Correct homogeneous point H12 uses A1=P01, A2=Q. */
		ctrl.x = (float)((mu * wL * P01.x + u * Q.x) / b);
		ctrl.y = (float)((mu * wL * P01.y + u * Q.y) / b);
		double w2 = b / sqrt(D2);
		gsk_path_builder_conic_to(tb, ctrl.x, ctrl.y, Q.x, Q.y, (float)w2);
		break;
	}
	default:
		break;
	}
}

void gsk_path_builder_add_segment(GskPathBuilder *self, GskPath *path,
				  const GskPathPoint *start, const GskPathPoint *end)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(path != NULL);
	g_return_if_fail(start != NULL);
	g_return_if_fail(end != NULL);
	if (start->contour >= path->n_contours || end->contour >= path->n_contours)
		return;
	if (start->contour != end->contour)
		return;
	const DtkPathContour *c = &path->contours[start->contour];
	if (c->n_ops == 0)
		return;
	GskPathBuilder *tb = gsk_path_builder_new();
	graphene_point_t sp;
	if (start->idx == 0) {
		sp = c->ops[0].pts[0];
		gsk_path_builder_move_to(tb, sp.x, sp.y);
		gsize e_idx = end->idx;
		if (e_idx == 0)
			goto finish;
		for (gsize i = 1; i <= e_idx && i < c->n_ops; i++) {
			if (i == e_idx)
				builder_subcurve(tb, &c->ops[i], 0.0, end->t);
			else
				builder_subcurve(tb, &c->ops[i], 0.0, 1.0);
		}
	} else {
		dtk_path_op_eval(&c->ops[start->idx], start->t, &sp);
		gsk_path_builder_move_to(tb, sp.x, sp.y);
		gsize s_idx = start->idx, e_idx = end->idx;
		if (s_idx >= c->n_ops || e_idx >= c->n_ops) {
			/* Clamp to valid op range. */
			if (s_idx >= c->n_ops)
				s_idx = c->n_ops - 1;
			if (e_idx >= c->n_ops)
				e_idx = c->n_ops - 1;
		}
		if (s_idx == e_idx) {
			builder_subcurve(tb, &c->ops[s_idx], start->t, end->t);
		} else {
			builder_subcurve(tb, &c->ops[s_idx], start->t, 1.0);
			for (gsize i = s_idx + 1; i < e_idx && i < c->n_ops; i++)
				builder_subcurve(tb, &c->ops[i], 0.0, 1.0);
			if (e_idx < c->n_ops)
				builder_subcurve(tb, &c->ops[e_idx], 0.0, end->t);
		}
	}
finish:;
	GskPath *tmp = gsk_path_builder_to_path(tb);
	gsk_path_builder_unref(tb);
	builder_end_current(self);
	for (guint i = 0; i < tmp->n_contours; i++)
		builder_push_contour_copy(self, &tmp->contours[i]);
	gsk_path_unref(tmp);
}
