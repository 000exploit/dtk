/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK path points and path measures: arc-length tables over flattened
 * curves, point position/tangent/rotation/curvature and distance queries.
 */
#include "gsk-path-private.h"

#include <math.h>
#include <string.h>

#define GSK_PATH_TOLERANCE_DEFAULT 0.5f

typedef struct {
	float t;
	float x;
	float y;
	double dist;
} DtkMeasureSample;

typedef struct {
	guint n_ops;
	double *op_dist; /* n_ops+1: start distance per op, op_dist[n_ops] = total */
	guint *op_sample_start;
	guint *op_sample_count;
	DtkMeasureSample *samples;
	guint n_samples;
	guint cap_samples;
	double length;
} DtkContourMeasure;

struct _GskPathMeasure {
	gint ref_count;
	GskPath *path;
	float tolerance;
	DtkContourMeasure *measures;
	guint n_contours;
	double total;
};

/* ------------------------------------------------------------------ */
/* GskPathPoint                                                        */
/* ------------------------------------------------------------------ */

GType gsk_path_point_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskPathPoint",
						       (GBoxedCopyFunc)gsk_path_point_copy,
						       (GBoxedFreeFunc)gsk_path_point_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GskPathPoint *gsk_path_point_copy(GskPathPoint *point)
{
	if (!point)
		return NULL;
	GskPathPoint *copy = g_new0(GskPathPoint, 1);
	memcpy(copy, point, sizeof(GskPathPoint));
	return copy;
}

void gsk_path_point_free(GskPathPoint *point)
{
	g_free(point);
}

gboolean gsk_path_point_equal(const GskPathPoint *point1, const GskPathPoint *point2)
{
	if (!point1 || !point2)
		return FALSE;
	if (point1->contour == point2->contour) {
		if ((point1->idx == point2->idx && point1->t == point2->t) ||
		    (point1->idx + 1 == point2->idx && point1->t == 1 && point2->t == 0) ||
		    (point1->idx == point2->idx + 1 && point1->t == 0 && point2->t == 1))
			return TRUE;
	}
	return FALSE;
}

int gsk_path_point_compare(const GskPathPoint *point1, const GskPathPoint *point2)
{
	if (gsk_path_point_equal(point1, point2))
		return 0;
	if (point1->contour != point2->contour)
		return point1->contour < point2->contour ? -1 : 1;
	if (point1->idx != point2->idx)
		return point1->idx < point2->idx ? -1 : 1;
	if (point1->t != point2->t)
		return point1->t < point2->t ? -1 : 1;
	return 0;
}

void gsk_path_point_get_position(const GskPathPoint *point, GskPath *path,
				 graphene_point_t *position)
{
	g_return_if_fail(point != NULL);
	g_return_if_fail(path != NULL);
	g_return_if_fail(position != NULL);
	if (point->contour >= path->n_contours) {
		*position = GRAPHENE_POINT_INIT(0, 0);
		return;
	}
	const DtkPathContour *c = &path->contours[point->contour];
	if (c->n_ops == 0) {
		*position = GRAPHENE_POINT_INIT(0, 0);
		return;
	}
	if (point->idx == 0 || point->idx >= c->n_ops) {
		*position = c->ops[0].pts[0];
		return;
	}
	dtk_path_op_eval(&c->ops[point->idx], point->t, position);
}

static void resolve_tangent_segment(const DtkPathContour *c, const GskPathPoint *point,
				    GskPathDirection direction, guint *out_idx, double *out_t)
{
	guint idx = point->idx;
	double t = point->t;
	if (idx == 0) {
		*out_idx = 0;
		*out_t = t;
		return;
	}
	if (idx >= c->n_ops)
		idx = c->n_ops - 1;
	if (t <= 0.0 && (direction == GSK_PATH_FROM_START ||
			 direction == GSK_PATH_TO_START)) {
		if (idx > 1) {
			idx--;
			t = 1.0;
		} else if (c->closed && c->n_ops > 1) {
			idx = c->n_ops - 1;
			t = 1.0;
		}
	} else if (t >= 1.0 && (direction == GSK_PATH_TO_END ||
				direction == GSK_PATH_FROM_END)) {
		if (idx + 1 < c->n_ops) {
			idx++;
			t = 0.0;
		} else if (c->closed && c->n_ops > 1) {
			idx = 1;
			t = 0.0;
		}
	}
	*out_idx = idx;
	*out_t = t;
}

void gsk_path_point_get_tangent(const GskPathPoint *point, GskPath *path,
				GskPathDirection direction, graphene_vec2_t *tangent)
{
	g_return_if_fail(point != NULL);
	g_return_if_fail(path != NULL);
	g_return_if_fail(tangent != NULL);
	tangent->value[0] = 0.0f;
	tangent->value[1] = 0.0f;
	if (point->contour >= path->n_contours)
		return;
	const DtkPathContour *c = &path->contours[point->contour];
	if (c->n_ops == 0 || point->idx == 0)
		return;
	guint idx;
	double t;
	resolve_tangent_segment(c, point, direction, &idx, &t);
	if (idx == 0 || idx >= c->n_ops)
		return;
	double dx, dy;
	dtk_path_op_derivative(&c->ops[idx], t, &dx, &dy);
	double len = sqrt(dx * dx + dy * dy);
	if (len < 1e-12) {
		tangent->value[0] = 0.0f;
		tangent->value[1] = 0.0f;
		return;
	}
	double x = dx / len, y = dy / len;
	if (direction == GSK_PATH_TO_START || direction == GSK_PATH_FROM_END) {
		x = -x;
		y = -y;
	}
	tangent->value[0] = (float)x;
	tangent->value[1] = (float)y;
}

float gsk_path_point_get_rotation(const GskPathPoint *point, GskPath *path,
				  GskPathDirection direction)
{
	graphene_vec2_t tangent;
	gsk_path_point_get_tangent(point, path, direction, &tangent);
	return (float)(atan2(tangent.value[1], tangent.value[0]) * 180.0 / M_PI);
}

float gsk_path_point_get_curvature(const GskPathPoint *point, GskPath *path,
				   GskPathDirection direction, graphene_point_t *center)
{
	g_return_val_if_fail(point != NULL, 0.0f);
	g_return_val_if_fail(path != NULL, 0.0f);
	if (point->contour >= path->n_contours)
		return 0.0f;
	const DtkPathContour *c = &path->contours[point->contour];
	if (c->n_ops == 0 || point->idx == 0)
		return 0.0f;
	guint idx;
	double t;
	resolve_tangent_segment(c, point, direction, &idx, &t);
	if (idx == 0 || idx >= c->n_ops)
		return 0.0f;
	const DtkPathOp *op = &c->ops[idx];
	if (op->op == GSK_PATH_LINE || op->op == GSK_PATH_CLOSE ||
	    op->op == GSK_PATH_MOVE)
		return 0.0f;
	double dx, dy;
	dtk_path_op_derivative(op, t, &dx, &dy);
	double speed = sqrt(dx * dx + dy * dy);
	if (speed < 1e-12)
		return 0.0f;
	double h = 1e-4;
	double dx1, dy1, dx2, dy2;
	double t0 = t - h, t1 = t + h;
	if (t0 < 0.0) t0 = 0.0;
	if (t1 > 1.0) t1 = 1.0;
	dtk_path_op_derivative(op, t0, &dx1, &dy1);
	dtk_path_op_derivative(op, t1, &dx2, &dy2);
	double span = t1 - t0;
	if (span < 1e-12)
		return 0.0f;
	double ddx = (dx2 - dx1) / span;
	double ddy = (dy2 - dy1) / span;
	double k = (dx * ddy - dy * ddx) / (speed * speed * speed);
	if (center && k != 0.0) {
		double r = 1.0 / k;
		double tx = dx / speed, ty = dy / speed;
		graphene_point_t p;
		dtk_path_op_eval(op, t, &p);
		center->x = (float)(p.x - r * ty);
		center->y = (float)(p.y + r * tx);
	}
	if (direction == GSK_PATH_FROM_START || direction == GSK_PATH_TO_START) {
		/* Curvature sign does not depend on the chosen side at smooth
		 * points; leave as computed. */
	}
	return (float)k;
}

/* ------------------------------------------------------------------ */
/* Measure                                                             */
/* ------------------------------------------------------------------ */

static gpointer measure_boxed_copy(gpointer p)
{
	return gsk_path_measure_ref(p);
}

static void measure_boxed_free(gpointer p)
{
	gsk_path_measure_unref(p);
}

GType gsk_path_measure_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskPathMeasure",
						       measure_boxed_copy,
						       measure_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

static void measure_add_sample(DtkContourMeasure *m, float t, float x, float y, double dist)
{
	if (m->n_samples == m->cap_samples) {
		m->cap_samples = m->cap_samples ? m->cap_samples * 2 : 64;
		m->samples = g_renew(DtkMeasureSample, m->samples, m->cap_samples);
	}
	m->samples[m->n_samples++] = (DtkMeasureSample){ t, x, y, dist };
}

static void contour_measure_init(DtkContourMeasure *m, const DtkPathContour *c, float tolerance)
{
	memset(m, 0, sizeof(*m));
	m->n_ops = c->n_ops;
	if (c->n_ops == 0)
		return;
	m->op_dist = g_new0(double, c->n_ops + 1);
	m->op_sample_start = g_new0(guint, c->n_ops);
	m->op_sample_count = g_new0(guint, c->n_ops);
	double current = 0.0;
	for (guint i = 1; i < c->n_ops; i++) {
		const DtkPathOp *op = &c->ops[i];
		m->op_dist[i] = current;
		m->op_sample_start[i] = m->n_samples;
		guint steps = 1;
		if (op->op == GSK_PATH_QUAD || op->op == GSK_PATH_CUBIC ||
		    op->op == GSK_PATH_CONIC) {
			double len = 0.0;
			int npts = op->op == GSK_PATH_CUBIC ? 4 : 3;
			for (int k = 1; k < npts; k++) {
				double dx = (double)op->pts[k].x - op->pts[k - 1].x;
				double dy = (double)op->pts[k].y - op->pts[k - 1].y;
				len += sqrt(dx * dx + dy * dy);
			}
			steps = dtk_path_curve_steps(len, (double)tolerance);
			if (steps > 1024)
				steps = 1024;
		}
		graphene_point_t prev;
		dtk_path_op_eval(op, 0.0, &prev);
		measure_add_sample(m, 0.0f, prev.x, prev.y, current);
		for (guint j = 1; j <= steps; j++) {
			graphene_point_t p;
			double tt = (double)j / (double)steps;
			dtk_path_op_eval(op, tt, &p);
			double dx = (double)p.x - prev.x;
			double dy = (double)p.y - prev.y;
			double seg = sqrt(dx * dx + dy * dy);
			if (!isfinite(seg))
				seg = 0.0;
			current += seg;
			measure_add_sample(m, (float)tt, p.x, p.y, current);
			prev = p;
		}
		m->op_sample_count[i] = steps + 1;
	}
	m->op_dist[c->n_ops] = current;
	m->length = current;
}

static void contour_measure_clear(DtkContourMeasure *m)
{
	g_free(m->op_dist);
	g_free(m->op_sample_start);
	g_free(m->op_sample_count);
	g_free(m->samples);
	memset(m, 0, sizeof(*m));
}

GskPathMeasure *gsk_path_measure_new_with_tolerance(GskPath *path, float tolerance)
{
	g_return_val_if_fail(path != NULL, NULL);
	g_return_val_if_fail(tolerance > 0.0f, NULL);
	GskPathMeasure *self = g_new0(GskPathMeasure, 1);
	self->ref_count = 1;
	self->path = gsk_path_ref(path);
	self->tolerance = tolerance;
	self->n_contours = path->n_contours;
	if (self->n_contours > 0) {
		self->measures = g_new0(DtkContourMeasure, self->n_contours);
		for (guint i = 0; i < self->n_contours; i++) {
			contour_measure_init(&self->measures[i], &path->contours[i], tolerance);
			self->total += self->measures[i].length;
		}
	}
	return self;
}

GskPathMeasure *gsk_path_measure_new(GskPath *path)
{
	return gsk_path_measure_new_with_tolerance(path, GSK_PATH_TOLERANCE_DEFAULT);
}

GskPathMeasure *gsk_path_measure_ref(GskPathMeasure *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	self->ref_count++;
	return self;
}

void gsk_path_measure_unref(GskPathMeasure *self)
{
	if (!self)
		return;
	if (--self->ref_count > 0)
		return;
	for (guint i = 0; i < self->n_contours; i++)
		contour_measure_clear(&self->measures[i]);
	g_free(self->measures);
	gsk_path_unref(self->path);
	g_free(self);
}

GskPath *gsk_path_measure_get_path(GskPathMeasure *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	return self->path;
}

float gsk_path_measure_get_tolerance(GskPathMeasure *self)
{
	g_return_val_if_fail(self != NULL, 0.0f);
	return self->tolerance;
}

float gsk_path_measure_get_length(GskPathMeasure *self)
{
	g_return_val_if_fail(self != NULL, 0.0f);
	return (float)self->total;
}

gboolean gsk_path_measure_get_point(GskPathMeasure *self, float distance, GskPathPoint *result)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(result != NULL, FALSE);
	if (self->n_contours == 0)
		return FALSE;
	double d = distance;
	if (isnan(d))
		d = 0.0;
	if (d < 0.0)
		d = 0.0;
	if (d > self->total)
		d = self->total;
	guint ci = 0;
	double rem = d;
	for (; ci + 1 < self->n_contours; ci++) {
		double len = self->measures[ci].length;
		if (rem < len)
			break;
		rem -= len;
	}
	DtkContourMeasure *m = &self->measures[ci];
	if (rem < 0.0)
		rem = 0.0;
	if (rem > m->length)
		rem = m->length;
	if (m->n_ops <= 1) {
		result->contour = ci;
		result->idx = 0;
		result->t = 0.0f;
		return TRUE;
	}
	guint idx = 1;
	for (guint i = 1; i < m->n_ops; i++) {
		idx = i;
		if (i + 1 >= m->n_ops)
			break;
		if (rem <= m->op_dist[i + 1])
			break;
	}
	guint start = m->op_sample_start[idx];
	guint count = m->op_sample_count[idx];
	float t = 0.0f;
	if (count >= 2) {
		DtkMeasureSample *s0 = &m->samples[start];
		DtkMeasureSample *slast = &m->samples[start + count - 1];
		if (rem <= s0->dist) {
			t = s0->t;
		} else if (rem >= slast->dist) {
			t = slast->t;
		} else {
			guint j = 1;
			while (j < count && m->samples[start + j].dist < rem)
				j++;
			DtkMeasureSample *a = &m->samples[start + j - 1];
			DtkMeasureSample *b = &m->samples[start + j];
			double denom = b->dist - a->dist;
			double frac = denom > 1e-12 ? (rem - a->dist) / denom : 0.0;
			t = (float)(a->t + (b->t - a->t) * frac);
		}
	}
	if (t < 0.0f) t = 0.0f;
	if (t > 1.0f) t = 1.0f;
	result->contour = ci;
	result->idx = idx;
	result->t = t;
	return TRUE;
}

float gsk_path_point_get_distance(const GskPathPoint *point, GskPathMeasure *measure)
{
	g_return_val_if_fail(point != NULL, 0.0f);
	g_return_val_if_fail(measure != NULL, 0.0f);
	if (point->contour >= measure->n_contours)
		return 0.0f;
	double offset = 0.0;
	for (guint i = 0; i < point->contour; i++)
		offset += measure->measures[i].length;
	DtkContourMeasure *m = &measure->measures[point->contour];
	if (point->idx == 0 || m->n_ops <= 1)
		return (float)offset;
	guint idx = point->idx;
	if (idx >= m->n_ops)
		idx = m->n_ops - 1;
	double base = m->op_dist[idx];
	double t = point->t;
	if (t <= 0.0)
		return (float)(offset + base);
	if (t >= 1.0)
		return (float)(offset + m->op_dist[idx + 1]);
	guint start = m->op_sample_start[idx];
	guint count = m->op_sample_count[idx];
	double dist = base;
	if (count >= 2) {
		guint j = 1;
		while (j < count && m->samples[start + j].t < t)
			j++;
		DtkMeasureSample *a = &m->samples[start + j - 1];
		DtkMeasureSample *b = &m->samples[start + j];
		double denom = (double)b->t - a->t;
		double frac = denom > 1e-12 ? (t - a->t) / denom : 0.0;
		dist = a->dist + (b->dist - a->dist) * frac;
	}
	return (float)(offset + dist);
}
