/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK gradient nodes and CPU gradient sampling (linear, radial, conic,
 * including repeating linear/radial variants).
 */
#include "gsk-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static graphene_rect_t normalize_rect(const graphene_rect_t *r)
{
	graphene_rect_t out = *r;
	if (out.size.width < 0.0f) {
		out.origin.x += out.size.width;
		out.size.width = -out.size.width;
	}
	if (out.size.height < 0.0f) {
		out.origin.y += out.size.height;
		out.size.height = -out.size.height;
	}
	return out;
}

static GskColorStop *copy_stops(const GskColorStop *stops, gsize n, gsize *out_n)
{
	if (!stops || n < 2)
		return NULL;
	GskColorStop *copy = g_new(GskColorStop, n);
	for (gsize i = 0; i < n; i++) {
		float off = stops[i].offset;
		if (!isfinite(off))
			off = 0.0f;
		if (off < 0.0f)
			off = 0.0f;
		if (off > 1.0f)
			off = 1.0f;
		copy[i].offset = off;
		copy[i].color = stops[i].color;
	}
	/* Stable insertion sort (stop counts are small). */
	for (gsize i = 1; i < n; i++) {
		GskColorStop key = copy[i];
		gsize j = i;
		while (j > 0 && copy[j - 1].offset > key.offset) {
			copy[j] = copy[j - 1];
			j--;
		}
		copy[j] = key;
	}
	*out_n = n;
	return copy;
}

static void clamp_color(const GdkRGBA *c, float *r, float *g, float *b, float *a)
{
	float cr = isfinite(c->red) ? c->red : 0.0f;
	float cg = isfinite(c->green) ? c->green : 0.0f;
	float cb = isfinite(c->blue) ? c->blue : 0.0f;
	float ca = isfinite(c->alpha) ? c->alpha : 0.0f;
	if (cr < 0.0f) cr = 0.0f; else if (cr > 1.0f) cr = 1.0f;
	if (cg < 0.0f) cg = 0.0f; else if (cg > 1.0f) cg = 1.0f;
	if (cb < 0.0f) cb = 0.0f; else if (cb > 1.0f) cb = 1.0f;
	if (ca < 0.0f) ca = 0.0f; else if (ca > 1.0f) ca = 1.0f;
	*r = cr * ca;
	*g = cg * ca;
	*b = cb * ca;
	*a = ca;
}

static void sample_stops(const GskColorStop *stops, gsize n, double t,
			 gboolean repeating, float *r, float *g, float *b, float *a)
{
	if (!stops || n == 0) {
		*r = *g = *b = *a = 0.0f;
		return;
	}
	if (repeating) {
		if (!isfinite(t))
			t = 0.0;
		t = t - floor(t);
	}
	if (n == 1) {
		clamp_color(&stops[0].color, r, g, b, a);
		return;
	}
	if (!isfinite(t))
		t = 0.0;
	if (t <= (double)stops[0].offset) {
		clamp_color(&stops[0].color, r, g, b, a);
		return;
	}
	if (t >= (double)stops[n - 1].offset) {
		clamp_color(&stops[n - 1].color, r, g, b, a);
		return;
	}
	gsize lo = 0;
	for (gsize i = 0; i + 1 < n; i++) {
		if (t >= (double)stops[i].offset && t <= (double)stops[i + 1].offset) {
			lo = i;
			break;
		}
	}
	gsize hi = lo + 1;
	double span = (double)stops[hi].offset - stops[lo].offset;
	double frac = span > 1e-12 ? (t - stops[lo].offset) / span : 1.0;
	if (frac < 0.0) frac = 0.0;
	if (frac > 1.0) frac = 1.0;
	float r0, g0, b0, a0, r1, g1, b1, a1;
	clamp_color(&stops[lo].color, &r0, &g0, &b0, &a0);
	clamp_color(&stops[hi].color, &r1, &g1, &b1, &a1);
	*r = (float)(r0 + (r1 - r0) * frac);
	*g = (float)(g0 + (g1 - g0) * frac);
	*b = (float)(b0 + (b1 - b0) * frac);
	*a = (float)(a0 + (a1 - a0) * frac);
}

/* ------------------------------------------------------------------ */
/* Sampling                                                            */
/* ------------------------------------------------------------------ */

void dtk_gsk_draw_linear_gradient(GskRenderNode *node, double x, double y,
				  float *r, float *g, float *b, float *a)
{
	*r = *g = *b = *a = 0.0f;
	if (!node)
		return;
	const graphene_point_t *start = &node->u.linear.start;
	const graphene_point_t *end = &node->u.linear.end;
	double dx = (double)end->x - start->x;
	double dy = (double)end->y - start->y;
	double len2 = dx * dx + dy * dy;
	if (len2 <= 1e-12)
		return;
	double t = ((x - start->x) * dx + (y - start->y) * dy) / len2;
	sample_stops(node->u.linear.stops, node->u.linear.n_stops, t,
		     node->u.linear.repeating, r, g, b, a);
}

void dtk_gsk_draw_radial_gradient(GskRenderNode *node, double x, double y,
				  float *r, float *g, float *b, float *a)
{
	*r = *g = *b = *a = 0.0f;
	if (!node)
		return;
	const graphene_point_t *center = &node->u.radial.center;
	float hr = node->u.radial.hradius;
	float vr = node->u.radial.vradius;
	double start = node->u.radial.start;
	double end = node->u.radial.end;
	if (!(hr > 0.0f) || !(vr > 0.0f) || !(end > start))
		return;
	double dx = (x - center->x) / hr;
	double dy = (y - center->y) / vr;
	double radius = sqrt(dx * dx + dy * dy);
	double t = (radius - start) / (end - start);
	sample_stops(node->u.radial.stops, node->u.radial.n_stops, t,
		     node->u.radial.repeating, r, g, b, a);
}

void dtk_gsk_draw_conic_gradient(GskRenderNode *node, double x, double y,
				 float *r, float *g, float *b, float *a)
{
	*r = *g = *b = *a = 0.0f;
	if (!node)
		return;
	const graphene_point_t *center = &node->u.conic.center;
	double dx = x - center->x;
	double dy = y - center->y;
	double angle = atan2(dy, dx) + node->u.conic.angle;
	double two_pi = 2.0 * M_PI;
	angle = fmod(angle, two_pi);
	if (angle < 0.0)
		angle += two_pi;
	double t = angle / two_pi;
	sample_stops(node->u.conic.stops, node->u.conic.n_stops, t, FALSE, r, g, b, a);
}

gboolean dtk_gsk_sample_paint_node(GskRenderNode *node, double x, double y,
				   float *r, float *g, float *b, float *a)
{
	if (!node) {
		*r = *g = *b = *a = 0.0f;
		return TRUE;
	}
	switch (node->type) {
	case GSK_COLOR_NODE:
		clamp_color(&node->u.color.color, r, g, b, a);
		return TRUE;
	case GSK_LINEAR_GRADIENT_NODE:
	case GSK_REPEATING_LINEAR_GRADIENT_NODE:
		dtk_gsk_draw_linear_gradient(node, x, y, r, g, b, a);
		return TRUE;
	case GSK_RADIAL_GRADIENT_NODE:
	case GSK_REPEATING_RADIAL_GRADIENT_NODE:
		dtk_gsk_draw_radial_gradient(node, x, y, r, g, b, a);
		return TRUE;
	case GSK_CONIC_GRADIENT_NODE:
		dtk_gsk_draw_conic_gradient(node, x, y, r, g, b, a);
		return TRUE;
	default:
		*r = *g = *b = *a = 0.0f;
		return FALSE;
	}
}

/* ------------------------------------------------------------------ */
/* Node constructors and getters                                       */
/* ------------------------------------------------------------------ */

GType gsk_linear_gradient_node_get_type(void)
{
	return gsk_render_node_get_type();
}

GType gsk_repeating_linear_gradient_node_get_type(void)
{
	return gsk_render_node_get_type();
}

static GskRenderNode *linear_gradient_new(const graphene_rect_t *bounds,
					  const graphene_point_t *start,
					  const graphene_point_t *end,
					  const GskColorStop *stops, gsize n_stops,
					  gboolean repeating)
{
	g_return_val_if_fail(bounds != NULL, NULL);
	g_return_val_if_fail(start != NULL, NULL);
	g_return_val_if_fail(end != NULL, NULL);
	g_return_val_if_fail(stops != NULL, NULL);
	g_return_val_if_fail(n_stops >= 2, NULL);
	gsize n = 0;
	GskColorStop *copy = copy_stops(stops, n_stops, &n);
	if (!copy)
		return NULL;
	graphene_rect_t nb = normalize_rect(bounds);
	GskRenderNode *node = dtk_gsk_node_alloc(
		repeating ? GSK_REPEATING_LINEAR_GRADIENT_NODE : GSK_LINEAR_GRADIENT_NODE,
		&nb);
	node->u.linear.start = *start;
	node->u.linear.end = *end;
	node->u.linear.stops = copy;
	node->u.linear.n_stops = n;
	node->u.linear.snap = GSK_RECT_SNAP_NONE;
	node->u.linear.repeating = repeating;
	return node;
}

GskRenderNode *gsk_linear_gradient_node_new(const graphene_rect_t *bounds,
					    const graphene_point_t *start,
					    const graphene_point_t *end,
					    const GskColorStop *color_stops,
					    gsize n_color_stops)
{
	return linear_gradient_new(bounds, start, end, color_stops, n_color_stops, FALSE);
}

GskRenderNode *gsk_repeating_linear_gradient_node_new(const graphene_rect_t *bounds,
						      const graphene_point_t *start,
						      const graphene_point_t *end,
						      const GskColorStop *color_stops,
						      gsize n_color_stops)
{
	return linear_gradient_new(bounds, start, end, color_stops, n_color_stops, TRUE);
}

static gboolean is_linear_node(const GskRenderNode *node)
{
	return node && (node->type == GSK_LINEAR_GRADIENT_NODE ||
			node->type == GSK_REPEATING_LINEAR_GRADIENT_NODE);
}

GskRectSnap gsk_linear_gradient_node_get_snap(const GskRenderNode *node)
{
	return is_linear_node(node) ? node->u.linear.snap : GSK_RECT_SNAP_NONE;
}

const graphene_point_t *gsk_linear_gradient_node_get_start(const GskRenderNode *node)
{
	return is_linear_node(node) ? &node->u.linear.start : NULL;
}

const graphene_point_t *gsk_linear_gradient_node_get_end(const GskRenderNode *node)
{
	return is_linear_node(node) ? &node->u.linear.end : NULL;
}

gsize gsk_linear_gradient_node_get_n_color_stops(const GskRenderNode *node)
{
	return is_linear_node(node) ? node->u.linear.n_stops : 0;
}

const GskColorStop *gsk_linear_gradient_node_get_color_stops(const GskRenderNode *node,
							     gsize *n_stops)
{
	if (n_stops)
		*n_stops = 0;
	if (!is_linear_node(node))
		return NULL;
	if (n_stops)
		*n_stops = node->u.linear.n_stops;
	return node->u.linear.stops;
}

GType gsk_radial_gradient_node_get_type(void)
{
	return gsk_render_node_get_type();
}

GType gsk_repeating_radial_gradient_node_get_type(void)
{
	return gsk_render_node_get_type();
}

static GskRenderNode *radial_gradient_new(const graphene_rect_t *bounds,
					  const graphene_point_t *center,
					  float hradius, float vradius,
					  float start, float end,
					  const GskColorStop *stops, gsize n_stops,
					  gboolean repeating)
{
	g_return_val_if_fail(bounds != NULL, NULL);
	g_return_val_if_fail(center != NULL, NULL);
	g_return_val_if_fail(hradius > 0.0f, NULL);
	g_return_val_if_fail(vradius > 0.0f, NULL);
	g_return_val_if_fail(start >= 0.0f, NULL);
	g_return_val_if_fail(end >= 0.0f, NULL);
	g_return_val_if_fail(end > start, NULL);
	g_return_val_if_fail(stops != NULL, NULL);
	g_return_val_if_fail(n_stops >= 2, NULL);
	gsize n = 0;
	GskColorStop *copy = copy_stops(stops, n_stops, &n);
	if (!copy)
		return NULL;
	graphene_rect_t nb = normalize_rect(bounds);
	GskRenderNode *node = dtk_gsk_node_alloc(
		repeating ? GSK_REPEATING_RADIAL_GRADIENT_NODE : GSK_RADIAL_GRADIENT_NODE,
		&nb);
	node->u.radial.center = *center;
	node->u.radial.hradius = hradius;
	node->u.radial.vradius = vradius;
	node->u.radial.start = start;
	node->u.radial.end = end;
	node->u.radial.stops = copy;
	node->u.radial.n_stops = n;
	node->u.radial.snap = GSK_RECT_SNAP_NONE;
	node->u.radial.repeating = repeating;
	return node;
}

GskRenderNode *gsk_radial_gradient_node_new(const graphene_rect_t *bounds,
					    const graphene_point_t *center,
					    float hradius, float vradius,
					    float start, float end,
					    const GskColorStop *color_stops,
					    gsize n_color_stops)
{
	return radial_gradient_new(bounds, center, hradius, vradius, start, end,
				   color_stops, n_color_stops, FALSE);
}

GskRenderNode *gsk_repeating_radial_gradient_node_new(const graphene_rect_t *bounds,
						      const graphene_point_t *center,
						      float hradius, float vradius,
						      float start, float end,
						      const GskColorStop *color_stops,
						      gsize n_color_stops)
{
	return radial_gradient_new(bounds, center, hradius, vradius, start, end,
				   color_stops, n_color_stops, TRUE);
}

static gboolean is_radial_node(const GskRenderNode *node)
{
	return node && (node->type == GSK_RADIAL_GRADIENT_NODE ||
			node->type == GSK_REPEATING_RADIAL_GRADIENT_NODE);
}

GskRectSnap gsk_radial_gradient_node_get_snap(const GskRenderNode *node)
{
	return is_radial_node(node) ? node->u.radial.snap : GSK_RECT_SNAP_NONE;
}

gsize gsk_radial_gradient_node_get_n_color_stops(const GskRenderNode *node)
{
	return is_radial_node(node) ? node->u.radial.n_stops : 0;
}

const GskColorStop *gsk_radial_gradient_node_get_color_stops(const GskRenderNode *node,
							     gsize *n_stops)
{
	if (n_stops)
		*n_stops = 0;
	if (!is_radial_node(node))
		return NULL;
	if (n_stops)
		*n_stops = node->u.radial.n_stops;
	return node->u.radial.stops;
}

const graphene_point_t *gsk_radial_gradient_node_get_center(const GskRenderNode *node)
{
	return is_radial_node(node) ? &node->u.radial.center : NULL;
}

float gsk_radial_gradient_node_get_hradius(const GskRenderNode *node)
{
	return is_radial_node(node) ? node->u.radial.hradius : 0.0f;
}

float gsk_radial_gradient_node_get_vradius(const GskRenderNode *node)
{
	return is_radial_node(node) ? node->u.radial.vradius : 0.0f;
}

float gsk_radial_gradient_node_get_start(const GskRenderNode *node)
{
	return is_radial_node(node) ? node->u.radial.start : 0.0f;
}

float gsk_radial_gradient_node_get_end(const GskRenderNode *node)
{
	return is_radial_node(node) ? node->u.radial.end : 0.0f;
}

GType gsk_conic_gradient_node_get_type(void)
{
	return gsk_render_node_get_type();
}

GskRenderNode *gsk_conic_gradient_node_new(const graphene_rect_t *bounds,
					   const graphene_point_t *center,
					   float rotation,
					   const GskColorStop *color_stops,
					   gsize n_color_stops)
{
	g_return_val_if_fail(bounds != NULL, NULL);
	g_return_val_if_fail(center != NULL, NULL);
	g_return_val_if_fail(color_stops != NULL, NULL);
	g_return_val_if_fail(n_color_stops >= 2, NULL);
	gsize n = 0;
	GskColorStop *copy = copy_stops(color_stops, n_color_stops, &n);
	if (!copy)
		return NULL;
	graphene_rect_t nb = normalize_rect(bounds);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_CONIC_GRADIENT_NODE, &nb);
	node->u.conic.center = *center;
	node->u.conic.rotation = rotation;
	float angle = (90.0f - rotation) * (float)(M_PI / 180.0);
	angle = fmodf(angle, (float)(2.0 * M_PI));
	if (angle < 0.0f)
		angle += (float)(2.0 * M_PI);
	node->u.conic.angle = angle;
	node->u.conic.stops = copy;
	node->u.conic.n_stops = n;
	node->u.conic.snap = GSK_RECT_SNAP_NONE;
	return node;
}

static gboolean is_conic_node(const GskRenderNode *node)
{
	return node && node->type == GSK_CONIC_GRADIENT_NODE;
}

GskRectSnap gsk_conic_gradient_node_get_snap(const GskRenderNode *node)
{
	return is_conic_node(node) ? node->u.conic.snap : GSK_RECT_SNAP_NONE;
}

const graphene_point_t *gsk_conic_gradient_node_get_center(const GskRenderNode *node)
{
	return is_conic_node(node) ? &node->u.conic.center : NULL;
}

float gsk_conic_gradient_node_get_rotation(const GskRenderNode *node)
{
	return is_conic_node(node) ? node->u.conic.rotation : 0.0f;
}

float gsk_conic_gradient_node_get_angle(const GskRenderNode *node)
{
	return is_conic_node(node) ? node->u.conic.angle : 0.0f;
}

gsize gsk_conic_gradient_node_get_n_color_stops(const GskRenderNode *node)
{
	return is_conic_node(node) ? node->u.conic.n_stops : 0;
}

const GskColorStop *gsk_conic_gradient_node_get_color_stops(const GskRenderNode *node,
							     gsize *n_stops)
{
	if (n_stops)
		*n_stops = 0;
	if (!is_conic_node(node))
		return NULL;
	if (n_stops)
		*n_stops = node->u.conic.n_stops;
	return node->u.conic.stops;
}

/* ------------------------------------------------------------------ */
/* Drawing gradient rectangles                                         */
/* ------------------------------------------------------------------ */

void dtk_gsk_draw_gradient_node(GskRenderNode *node, DtkPaintCanvas *canvas)
{
	if (!node || !canvas || !canvas->surface)
		return;
	typedef void (*SampleFunc)(GskRenderNode *, double, double,
				   float *, float *, float *, float *);
	SampleFunc sample = NULL;
	switch (node->type) {
	case GSK_LINEAR_GRADIENT_NODE:
	case GSK_REPEATING_LINEAR_GRADIENT_NODE:
		sample = dtk_gsk_draw_linear_gradient;
		break;
	case GSK_RADIAL_GRADIENT_NODE:
	case GSK_REPEATING_RADIAL_GRADIENT_NODE:
		sample = dtk_gsk_draw_radial_gradient;
		break;
	case GSK_CONIC_GRADIENT_NODE:
		sample = dtk_gsk_draw_conic_gradient;
		break;
	default:
		return;
	}
	DtkCanvasState *state = &canvas->states[canvas->depth];
	const graphene_rect_t *b = &node->bounds;
	double x0 = (double)b->origin.x + state->tx;
	double y0 = (double)b->origin.y + state->ty;
	double x1 = x0 + b->size.width;
	double y1 = y0 + b->size.height;
	if (!isfinite(x0) || !isfinite(y0) || !isfinite(x1) || !isfinite(y1))
		return;
	const DtkRect *clip = &state->clip;
	double cx0 = fmax(x0, (double)clip->x);
	double cy0 = fmax(y0, (double)clip->y);
	double cx1 = fmin(x1, (double)(clip->x + clip->width));
	double cy1 = fmin(y1, (double)(clip->y + clip->height));
	if (cx1 <= cx0 || cy1 <= cy0)
		return;
	int ix0 = (int)floor(cx0);
	int iy0 = (int)floor(cy0);
	int ix1 = (int)ceil(cx1);
	int iy1 = (int)ceil(cy1);
	if (ix0 < clip->x) ix0 = clip->x;
	if (iy0 < clip->y) iy0 = clip->y;
	if (ix1 > clip->x + clip->width) ix1 = clip->x + clip->width;
	if (iy1 > clip->y + clip->height) iy1 = clip->y + clip->height;
	for (int py = iy0; py < iy1; py++) {
		double oy = fmin((double)py + 1.0, y1) - fmax((double)py, y0);
		if (oy <= 0.0)
			continue;
		for (int px = ix0; px < ix1; px++) {
			double ox = fmin((double)px + 1.0, x1) - fmax((double)px, x0);
			if (ox <= 0.0)
				continue;
			double covd = ox * oy;
			if (covd > 1.0) covd = 1.0;
			guint32 cov = (guint32)lrint(covd * 255.0);
			if (cov == 0)
				continue;
			float r, g, bcol, a;
			double lx = (double)px + 0.5 - state->tx;
			double ly = (double)py + 0.5 - state->ty;
			sample(node, lx, ly, &r, &g, &bcol, &a);
			if (a <= 0.0f && r <= 0.0f && g <= 0.0f && bcol <= 0.0f)
				continue;
			dtk_canvas_blend_premul(canvas, px, py, r, g, bcol, a, cov);
		}
	}
}
