/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK CPU rasterizer: anti-aliased fill (nonzero winding / even-odd) and
 * stroke (caps, joins, dashes, miter limit) with per-pixel solid or gradient
 * paint. Geometry is flattened with a tolerance tuned for icon/UI sizes, and
 * scanlines use 8 vertical sub-samples plus analytic horizontal coverage.
 */
#include "gsk-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
	double x0, y0, x1, y1;
} DtkEdge;

typedef struct {
	DtkEdge *edges;
	guint n;
	guint cap;
} EdgeList;

typedef struct {
	int x0, y0, w, h;
	float *data;
} DtkCoverage;

typedef struct {
	double x;
	int dir;
} Crossing;

static void edge_list_clear(EdgeList *el)
{
	g_free(el->edges);
	memset(el, 0, sizeof(*el));
}

static void edge_list_add(EdgeList *el, double x0, double y0, double x1, double y1)
{
	if (!isfinite(x0) || !isfinite(y0) || !isfinite(x1) || !isfinite(y1))
		return;
	if (y0 == y1)
		return;
	if (el->n == el->cap) {
		el->cap = el->cap ? el->cap * 2 : 64;
		el->edges = g_renew(DtkEdge, el->edges, el->cap);
	}
	el->edges[el->n++] = (DtkEdge){ x0, y0, x1, y1 };
}

static void add_polygon(EdgeList *el, double *xs, double *ys, int n, double tx, double ty)
{
	if (n < 3)
		return;
	double area = 0.0;
	for (int i = 0; i < n; i++) {
		int j = (i + 1) % n;
		area += xs[i] * ys[j] - xs[j] * ys[i];
	}
	if (!isfinite(area) || fabs(area) < 1e-9)
		return;
	if (area > 0.0) {
		/* Reverse in place to make every polygon the same winding. */
		for (int i = 0; i < n / 2; i++) {
			double tx_ = xs[i]; xs[i] = xs[n - 1 - i]; xs[n - 1 - i] = tx_;
			double ty_ = ys[i]; ys[i] = ys[n - 1 - i]; ys[n - 1 - i] = ty_;
		}
	}
	for (int i = 0; i < n; i++) {
		int j = (i + 1) % n;
		edge_list_add(el, xs[i] + tx, ys[i] + ty, xs[j] + tx, ys[j] + ty);
	}
}

/* ------------------------------------------------------------------ */
/* Fill edge extraction                                                */
/* ------------------------------------------------------------------ */

static void fill_edges_from_path(EdgeList *el, GskPath *path, double tx, double ty)
{
	for (guint ci = 0; ci < path->n_contours; ci++) {
		const DtkPathContour *c = &path->contours[ci];
		GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
		dtk_path_flatten_contour(c, 0.1, pts);
		guint n = pts->len;
		if (n == 0) {
			g_array_free(pts, TRUE);
			continue;
		}
		const graphene_point_t *p = (const graphene_point_t *)pts->data;
		for (guint i = 0; i + 1 < n; i++)
			edge_list_add(el, p[i].x + tx, p[i].y + ty,
				      p[i + 1].x + tx, p[i + 1].y + ty);
		gboolean closed = c->closed;
		if (n >= 2) {
			graphene_point_t a = p[n - 1], b = p[0];
			if (!closed || a.x != b.x || a.y != b.y)
				edge_list_add(el, a.x + tx, a.y + ty, b.x + tx, b.y + ty);
		}
		g_array_free(pts, TRUE);
	}
}

/* ------------------------------------------------------------------ */
/* Coverage computation                                                */
/* ------------------------------------------------------------------ */

static int crossing_compare(const void *pa, const void *pb)
{
	const Crossing *a = pa, *b = pb;
	if (a->x < b->x)
		return -1;
	if (a->x > b->x)
		return 1;
	return 0;
}

static void add_span_cov(float *row, int bx0, int w, double xa, double xb, double weight)
{
	if (xb <= xa)
		return;
	double lim0 = (double)bx0, lim1 = (double)(bx0 + w);
	if (xb <= lim0 || xa >= lim1)
		return;
	if (xa < lim0) xa = lim0;
	if (xb > lim1) xb = lim1;
	int p0 = (int)floor(xa);
	int p1 = (int)ceil(xb);
	if (p0 < bx0) p0 = bx0;
	if (p1 > bx0 + w) p1 = bx0 + w;
	for (int px = p0; px < p1; px++) {
		double l = fmax(xa, (double)px);
		double r = fmin(xb, (double)px + 1.0);
		if (r > l)
			row[px - bx0] += (float)((r - l) * weight);
	}
}

static gboolean compute_coverage(const EdgeList *el, DtkPaintCanvas *canvas,
				 GskFillRule fill_rule, const graphene_rect_t *local_clip,
				 DtkCoverage *out)
{
	memset(out, 0, sizeof(*out));
	if (!el || el->n == 0 || !canvas || !canvas->surface)
		return FALSE;
	DtkCanvasState *s = &canvas->states[canvas->depth];
	const DtkRect *clip = &s->clip;
	if (clip->width <= 0 || clip->height <= 0 || s->opacity <= 0.0f)
		return FALSE;
	double minx = INFINITY, miny = INFINITY, maxx = -INFINITY, maxy = -INFINITY;
	for (guint i = 0; i < el->n; i++) {
		const DtkEdge *e = &el->edges[i];
		minx = fmin(minx, fmin(e->x0, e->x1));
		maxx = fmax(maxx, fmax(e->x0, e->x1));
		miny = fmin(miny, fmin(e->y0, e->y1));
		maxy = fmax(maxy, fmax(e->y0, e->y1));
	}
	if (!isfinite(minx) || !isfinite(miny) || !isfinite(maxx) || !isfinite(maxy) ||
	    maxx <= minx || maxy <= miny)
		return FALSE;
	int ix0 = (int)floor(minx);
	int iy0 = (int)floor(miny);
	int ix1 = (int)ceil(maxx);
	int iy1 = (int)ceil(maxy);
	if (local_clip) {
		double lx0 = (double)local_clip->origin.x + s->tx;
		double ly0 = (double)local_clip->origin.y + s->ty;
		double lx1 = lx0 + local_clip->size.width;
		double ly1 = ly0 + local_clip->size.height;
		if (!isfinite(lx0) || !isfinite(ly0) || !isfinite(lx1) || !isfinite(ly1) ||
		    lx1 <= lx0 || ly1 <= ly0)
			return FALSE;
		ix0 = dtk_max_int(ix0, (int)floor(lx0));
		iy0 = dtk_max_int(iy0, (int)floor(ly0));
		ix1 = dtk_min_int(ix1, (int)ceil(lx1));
		iy1 = dtk_min_int(iy1, (int)ceil(ly1));
	}
	ix0 = dtk_max_int(ix0, clip->x);
	iy0 = dtk_max_int(iy0, clip->y);
	ix1 = dtk_min_int(ix1, clip->x + clip->width);
	iy1 = dtk_min_int(iy1, clip->y + clip->height);
	ix0 = dtk_max_int(ix0, 0);
	iy0 = dtk_max_int(iy0, 0);
	ix1 = dtk_min_int(ix1, canvas->surface->width);
	iy1 = dtk_min_int(iy1, canvas->surface->height);
	if (ix1 <= ix0 || iy1 <= iy0)
		return FALSE;
	int w = ix1 - ix0, h = iy1 - iy0;
	out->x0 = ix0;
	out->y0 = iy0;
	out->w = w;
	out->h = h;
	out->data = g_new0(float, (gsize)w * h);
	Crossing *cr = g_new(Crossing, el->n);
	const int SUB = 8;
	const double inv_sub = 1.0 / (double)SUB;
	for (int py = iy0; py < iy1; py++) {
		float *rowcov = out->data + (gsize)(py - iy0) * w;
		for (int sub = 0; sub < SUB; sub++) {
			double y = (double)py + ((double)sub + 0.5) * inv_sub;
			int ncr = 0;
			for (guint ei = 0; ei < el->n; ei++) {
				const DtkEdge *e = &el->edges[ei];
				double y0 = e->y0, y1 = e->y1;
				double ymin = y0 < y1 ? y0 : y1;
				double ymax = y0 < y1 ? y1 : y0;
				if (!(y >= ymin && y < ymax))
					continue;
				double x = e->x0 + (y - y0) * (e->x1 - e->x0) / (y1 - y0);
				if (!isfinite(x))
					continue;
				cr[ncr].x = x;
				cr[ncr].dir = y1 > y0 ? 1 : -1;
				ncr++;
			}
			if (ncr < 2)
				continue;
			qsort(cr, (size_t)ncr, sizeof(Crossing), crossing_compare);
			int winding = 0;
			gboolean inside = FALSE;
			double span_start = 0.0;
			int i = 0;
			while (i < ncr) {
				double x = cr[i].x;
				int sum_dir = 0;
				int count = 0;
				while (i < ncr && fabs(cr[i].x - x) <= 1e-9) {
					sum_dir += cr[i].dir;
					count++;
					i++;
				}
				if (inside && x > span_start)
					add_span_cov(rowcov, ix0, w, span_start, x, inv_sub);
				if (fill_rule == GSK_FILL_RULE_EVEN_ODD) {
					if (count & 1)
						inside = !inside;
				} else {
					winding += sum_dir;
					inside = winding != 0;
				}
				if (inside)
					span_start = x;
			}
		}
	}
	g_free(cr);
	return TRUE;
}

static gboolean paint_is_direct(GskRenderNode *paint)
{
	if (!paint)
		return FALSE;
	switch (paint->type) {
	case GSK_COLOR_NODE:
	case GSK_LINEAR_GRADIENT_NODE:
	case GSK_REPEATING_LINEAR_GRADIENT_NODE:
	case GSK_RADIAL_GRADIENT_NODE:
	case GSK_REPEATING_RADIAL_GRADIENT_NODE:
	case GSK_CONIC_GRADIENT_NODE:
		return TRUE;
	default:
		return FALSE;
	}
}

static void draw_coverage(DtkCoverage *cov, GskRenderNode *paint, DtkPaintCanvas *canvas)
{
	if (!cov->data || cov->w <= 0 || cov->h <= 0)
		return;
	DtkCanvasState *s = &canvas->states[canvas->depth];
	gboolean direct = paint_is_direct(paint);
	DtkPaintSurface *tmp = NULL;
	if (!direct) {
		if (!paint)
			return;
		tmp = dtk_paint_surface_new(cov->w, cov->h, DTK_PAINT_ARGB8888);
		if (!tmp)
			return;
		dtk_paint_surface_clear(tmp, 0);
		DtkPaintCanvas tc;
		dtk_canvas_init(&tc, tmp);
		dtk_canvas_translate(&tc, (float)(s->tx - cov->x0), (float)(s->ty - cov->y0));
		dtk_gsk_render_node_draw(paint, &tc);
	}
	for (int y = 0; y < cov->h; y++) {
		const float *row = cov->data + (gsize)y * cov->w;
		for (int x = 0; x < cov->w; x++) {
			float c = row[x];
			if (!(c > 0.0f))
				continue;
			if (c > 1.0f)
				c = 1.0f;
			guint32 cov8 = (guint32)lrintf(c * 255.0f);
			if (!cov8)
				continue;
			int px = cov->x0 + x, py = cov->y0 + y;
			float r, g, b, a;
			if (direct) {
				double lx = (double)px + 0.5 - (double)s->tx;
				double ly = (double)py + 0.5 - (double)s->ty;
				if (!dtk_gsk_sample_paint_node(paint, lx, ly, &r, &g, &b, &a))
					continue;
			} else {
				guint32 p = *(const guint32 *)(const void *)(tmp->pixels +
					(gsize)y * tmp->stride + (gsize)x * 4);
				r = (float)((p >> 16) & 0xff) / 255.0f;
				g = (float)((p >> 8) & 0xff) / 255.0f;
				b = (float)(p & 0xff) / 255.0f;
				a = (float)((p >> 24) & 0xff) / 255.0f;
			}
			if (a <= 0.0f && r <= 0.0f && g <= 0.0f && b <= 0.0f)
				continue;
			dtk_canvas_blend_premul(canvas, px, py, r, g, b, a, cov8);
		}
	}
	if (tmp)
		dtk_paint_surface_free(tmp);
}

void dtk_gsk_rasterize_fill(GskPath *path, GskFillRule fill_rule, GskRenderNode *paint,
			    DtkPaintCanvas *canvas, const graphene_rect_t *clip_bounds)
{
	if (!path || path->n_contours == 0 || !canvas || !canvas->surface)
		return;
	DtkCanvasState *s = &canvas->states[canvas->depth];
	EdgeList el = { 0 };
	fill_edges_from_path(&el, path, (double)s->tx, (double)s->ty);
	DtkCoverage cov;
	if (compute_coverage(&el, canvas, fill_rule, clip_bounds, &cov)) {
		draw_coverage(&cov, paint, canvas);
		g_free(cov.data);
	}
	edge_list_clear(&el);
}

/* ------------------------------------------------------------------ */
/* Stroke outline generation                                           */
/* ------------------------------------------------------------------ */

static inline gboolean points_near(graphene_point_t a, graphene_point_t b)
{
	return fabs((double)a.x - b.x) < 1e-6 && fabs((double)a.y - b.y) < 1e-6;
}

static void add_circle_poly(EdgeList *el, double cx, double cy, double r, double tx, double ty)
{
	if (!(r > 0.0) || !isfinite(r) || r > 1e6)
		return;
	int n = (int)ceil(2.0 * M_PI * r / 0.75);
	if (n < 10) n = 10;
	if (n > 64) n = 64;
	double xs[64], ys[64];
	for (int i = 0; i < n; i++) {
		double a = 2.0 * M_PI * (double)i / (double)n;
		xs[i] = cx + cos(a) * r;
		ys[i] = cy + sin(a) * r;
	}
	add_polygon(el, xs, ys, n, tx, ty);
}

static void add_cap_poly(EdgeList *el, double px, double py, double dx, double dy,
			 double hw, GskLineCap cap, double sign, double tx, double ty)
{
	if (!(hw > 0.0))
		return;
	if (cap == GSK_LINE_CAP_BUTT)
		return;
	if (cap == GSK_LINE_CAP_ROUND) {
		add_circle_poly(el, px, py, hw, tx, ty);
		return;
	}
	double nx = -dy * hw, ny = dx * hw;
	double ox = dx * hw * sign, oy = dy * hw * sign;
	double xs[4] = { px + nx, px + ox + nx, px + ox - nx, px - nx };
	double ys[4] = { py + ny, py + oy + ny, py + oy - ny, py - ny };
	add_polygon(el, xs, ys, 4, tx, ty);
}

static void add_join_poly(EdgeList *el, double px, double py,
			  double d1x, double d1y, double d2x, double d2y,
			  double hw, const GskStroke *st, double tx, double ty)
{
	if (!(hw > 0.0))
		return;
	double cr = d1x * d2y - d1y * d2x;
	double dt = d1x * d2x + d1y * d2y;
	if (fabs(cr) < 1e-7 && dt > 0.0)
		return;
	if (st->line_join == GSK_LINE_JOIN_ROUND) {
		add_circle_poly(el, px, py, hw, tx, ty);
		return;
	}
	if (fabs(cr) < 1e-7) {
		/* 180 degree reversal: bevel/miter add nothing; round handled. */
		return;
	}
	double n1x = -d1y * hw, n1y = d1x * hw;
	double n2x = -d2y * hw, n2y = d2x * hw;
	double s = cr >= 0.0 ? -1.0 : 1.0;
	double ax = px + s * n1x, ay = py + s * n1y;
	double bx = px + s * n2x, by = py + s * n2y;
	if (st->line_join == GSK_LINE_JOIN_MITER) {
		double qx = bx - ax, qy = by - ay;
		double tpar = (qx * d2y - qy * d2x) / cr;
		double mx = ax + tpar * d1x, my = ay + tpar * d1y;
		double ml = hypot(mx - px, my - py);
		if (isfinite(ml) && ml <= fmax(st->miter_limit, 1.0f) * hw + 1e-6 &&
		    ml < 1e6) {
			double xs[4] = { px, ax, mx, bx };
			double ys[4] = { py, ay, my, by };
			add_polygon(el, xs, ys, 4, tx, ty);
			return;
		}
	}
	double xs[3] = { px, ax, bx };
	double ys[3] = { py, ay, by };
	add_polygon(el, xs, ys, 3, tx, ty);
}

static void add_zero_dot(EdgeList *el, graphene_point_t p, double hw, GskLineCap cap,
			 double tx, double ty)
{
	if (!(hw > 0.0) || !isfinite(p.x) || !isfinite(p.y))
		return;
	if (cap == GSK_LINE_CAP_ROUND) {
		add_circle_poly(el, p.x, p.y, hw, tx, ty);
	} else if (cap == GSK_LINE_CAP_SQUARE) {
		double xs[4] = { p.x - hw, p.x + hw, p.x + hw, p.x - hw };
		double ys[4] = { p.y - hw, p.y - hw, p.y + hw, p.y + hw };
		add_polygon(el, xs, ys, 4, tx, ty);
	}
}

static void stroke_polyline(EdgeList *el, const graphene_point_t *pts_in, guint n_in,
			    gboolean closed, const GskStroke *st, double tx, double ty)
{
	double hw = fabs((double)st->line_width) * 0.5;
	if (!(hw > 0.0))
		return;
	guint n = n_in;
	if (n == 0)
		return;
	if (closed && n > 1 && points_near(pts_in[0], pts_in[n - 1]))
		n--;
	if (n == 1) {
		add_zero_dot(el, pts_in[0], hw, st->line_cap, tx, ty);
		return;
	}
	guint nseg = closed ? n : n - 1;
	/* Body quads. */
	for (guint i = 0; i < nseg; i++) {
		graphene_point_t pa = pts_in[i];
		graphene_point_t pb = pts_in[(i + 1) % n];
		double x0 = pa.x, y0 = pa.y, x1 = pb.x, y1 = pb.y;
		double dx = x1 - x0, dy = y1 - y0;
		double len = hypot(dx, dy);
		if (len < 1e-9)
			continue;
		double nx = -dy / len * hw, ny = dx / len * hw;
		double xs[4] = { x0 + nx, x1 + nx, x1 - nx, x0 - nx };
		double ys[4] = { y0 + ny, y1 + ny, y1 - ny, y0 - ny };
		add_polygon(el, xs, ys, 4, tx, ty);
	}
	/* Joins. */
	guint join_start = closed ? 0 : 1;
	guint join_end = closed ? n : n - 1;
	for (guint i = join_start; i < join_end; i++) {
		guint prev = closed ? (i + n - 1) % n : i - 1;
		guint next = (i + 1) % n;
		double ax = pts_in[prev].x, ay = pts_in[prev].y;
		double bx = pts_in[i].x, by = pts_in[i].y;
		double cx = pts_in[next].x, cy = pts_in[next].y;
		double d1x = bx - ax, d1y = by - ay;
		double d2x = cx - bx, d2y = cy - by;
		double l1 = hypot(d1x, d1y), l2 = hypot(d2x, d2y);
		if (l1 < 1e-9 || l2 < 1e-9)
			continue;
		add_join_poly(el, bx, by, d1x / l1, d1y / l1, d2x / l2, d2y / l2,
			      hw, st, tx, ty);
	}
	/* Caps for open paths. */
	if (!closed) {
		guint first = 0;
		double dx = 0, dy = 0, len = 0;
		for (guint i = 0; i < n - 1; i++) {
			dx = (double)pts_in[i + 1].x - pts_in[i].x;
			dy = (double)pts_in[i + 1].y - pts_in[i].y;
			len = hypot(dx, dy);
			if (len >= 1e-9) {
				first = i;
				break;
			}
		}
		if (len >= 1e-9) {
			add_cap_poly(el, pts_in[0].x, pts_in[0].y, dx / len, dy / len,
				     hw, st->line_cap, -1.0, tx, ty);
			guint last = 0;
			double ldx = 0, ldy = 0, llen = 0;
			for (guint i = n - 1; i > 0; i--) {
				ldx = (double)pts_in[i].x - pts_in[i - 1].x;
				ldy = (double)pts_in[i].y - pts_in[i - 1].y;
				llen = hypot(ldx, ldy);
				if (llen >= 1e-9) {
					last = i;
					break;
				}
			}
			if (llen >= 1e-9) {
				(void)last;
				add_cap_poly(el, pts_in[n - 1].x, pts_in[n - 1].y,
					     ldx / llen, ldy / llen, hw, st->line_cap,
					     +1.0, tx, ty);
			}
		}
		(void)first;
	}
}

/* ------------------------------------------------------------------ */
/* Flattened polylines, length and dashing                             */
/* ------------------------------------------------------------------ */

static void clean_polyline(GArray *pts)
{
	guint out = 0;
	for (guint i = 0; i < pts->len; i++) {
		graphene_point_t p = g_array_index(pts, graphene_point_t, i);
		if (out > 0) {
			graphene_point_t prev = g_array_index(pts, graphene_point_t, out - 1);
			if (points_near(prev, p))
				continue;
		}
		g_array_index(pts, graphene_point_t, out++) = p;
	}
	g_array_set_size(pts, out);
}

static double dash_item_len(const GskStroke *st, guint k)
{
	if (!st->dash || st->n_dash == 0)
		return 0.0;
	return st->dash[k % st->n_dash];
}

static double dash_period(const GskStroke *st)
{
	if (!st->dash || st->n_dash == 0)
		return 0.0;
	double sum = st->dash_total;
	if (!isfinite(sum) || sum <= 0.0)
		return 0.0;
	if (st->n_dash & 1)
		sum *= 2.0;
	return sum;
}

static gboolean dash_offset_is_on(const GskStroke *st)
{
	double period = dash_period(st);
	if (period <= 0.0)
		return TRUE;
	double off = fmod((double)st->dash_offset, period);
	if (!isfinite(off))
		off = 0.0;
	if (off < 0.0)
		off += period;
	double pos = off;
	for (gsize k = 0; k < st->n_dash * 2 + 2; k++) {
		double len = dash_item_len(st, (guint)k);
		if (len <= 1e-12)
			continue;
		if (pos < len - 1e-12)
			return (k % 2) == 0;
		pos -= len;
	}
	return TRUE;
}

static void polyline_point_at(const graphene_point_t *pts, guint n, double *prefix,
			      guint n_edges, double d, graphene_point_t *out)
{
	if (n_edges == 0) {
		*out = pts[0];
		return;
	}
	if (d <= 0.0) {
		*out = pts[0];
		return;
	}
	double total = prefix[n_edges];
	if (d >= total) {
		*out = pts[(n_edges) % n];
		return;
	}
	guint lo = 0, hi = n_edges;
	while (lo + 1 < hi) {
		guint mid = (lo + hi) / 2;
		if (prefix[mid] <= d)
			lo = mid;
		else
			hi = mid;
	}
	double seg = prefix[lo + 1] - prefix[lo];
	double f = seg > 1e-12 ? (d - prefix[lo]) / seg : 0.0;
	graphene_point_t a = pts[lo];
	graphene_point_t b = pts[(lo + 1) % n];
	out->x = (float)(a.x + ((double)b.x - a.x) * f);
	out->y = (float)(a.y + ((double)b.y - a.y) * f);
}

static void extract_range(const graphene_point_t *pts, guint n, double *prefix,
			  guint n_edges, double d0, double d1, GArray *out)
{
	g_array_set_size(out, 0);
	if (n_edges == 0 || d1 <= d0)
		return;
	if (d0 < 0.0) d0 = 0.0;
	double total = prefix[n_edges];
	if (d1 > total) d1 = total;
	if (d1 <= d0)
		return;
	guint lo = 0, hi = n_edges;
	while (lo + 1 < hi) {
		guint mid = (lo + hi) / 2;
		if (prefix[mid] <= d0)
			lo = mid;
		else
			hi = mid;
	}
	double pos = d0;
	for (guint i = lo; i < n_edges && pos < d1 - 1e-12; i++) {
		double seg_start = prefix[i], seg_end = prefix[i + 1];
		if (seg_end <= pos + 1e-12)
			continue;
		double a = fmax(pos, seg_start);
		double b = fmin(d1, seg_end);
		if (b <= a)
			continue;
		double len = seg_end - seg_start;
		double fa = len > 1e-12 ? (a - seg_start) / len : 0.0;
		double fb = len > 1e-12 ? (b - seg_start) / len : 0.0;
		graphene_point_t pa = pts[i];
		graphene_point_t pb = pts[(i + 1) % n];
		graphene_point_t qa = { (float)(pa.x + ((double)pb.x - pa.x) * fa),
					(float)(pa.y + ((double)pb.y - pa.y) * fa) };
		graphene_point_t qb = { (float)(pa.x + ((double)pb.x - pa.x) * fb),
					(float)(pa.y + ((double)pb.y - pa.y) * fb) };
		if (out->len == 0) {
			g_array_append_val(out, qa);
		} else {
			graphene_point_t last = g_array_index(out, graphene_point_t, out->len - 1);
			if (!points_near(last, qa))
				g_array_append_val(out, qa);
		}
		graphene_point_t last = g_array_index(out, graphene_point_t, out->len - 1);
		if (!points_near(last, qb))
			g_array_append_val(out, qb);
		pos = b;
	}
}

static void stroke_dashed(EdgeList *el, const graphene_point_t *pts, guint n,
			  double *prefix, guint n_edges, double total, gboolean closed,
			  const GskStroke *st, double tx, double ty)
{
	double period = dash_period(st);
	if (period <= 0.0) {
		stroke_polyline(el, pts, n, closed, st, tx, ty);
		return;
	}
	double off = fmod((double)st->dash_offset, period);
	if (!isfinite(off))
		off = 0.0;
	if (off < 0.0)
		off += period;
	guint k = 0;
	double pos = off;
	gsize max_items = st->n_dash * 8 + 16;
	for (gsize guard = 0; guard < max_items; guard++) {
		double len = dash_item_len(st, k);
		if (len <= 1e-12) {
			k++;
			continue;
		}
		if (pos < len - 1e-12)
			break;
		pos -= len;
		k++;
		if (k > st->n_dash * 4 + 16)
			break;
	}
	/* Skip any leading zero-length items at offset. */
	for (gsize guard = 0; guard < max_items; guard++) {
		double len = dash_item_len(st, k);
		if (len > 1e-12)
			break;
		k++;
	}
	double len0 = dash_item_len(st, k);
	double rem = len0 > pos ? len0 - pos : len0;
	if (len0 <= 1e-12) {
		/* Should not happen due to skip loop unless array all zeros. */
		stroke_polyline(el, pts, n, closed, st, tx, ty);
		return;
	}
	gboolean on = (k % 2) == 0;
	double cur = 0.0;
	GArray *scratch = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
	gsize guard = 0;
	gsize max_iter = (gsize)(total / fmax(period / (double)(st->n_dash * 2 + 1), 1e-3)) + 64;
	if (max_iter > 2000000)
		max_iter = 2000000;
	while (cur < total - 1e-9 && guard++ < max_iter) {
		double item_len = dash_item_len(st, k);
		if (item_len <= 1e-12) {
			if (on) {
				graphene_point_t p;
				polyline_point_at(pts, n, prefix, n_edges, cur, &p);
				add_zero_dot(el, p, fabs(st->line_width) * 0.5,
					     st->line_cap, tx, ty);
			}
			k++;
			on = !on;
			rem = dash_item_len(st, k);
			continue;
		}
		double take = fmin(rem, total - cur);
		if (on && take > 1e-12) {
			double end = cur + take;
			gboolean full_closed = closed && cur <= 1e-9 && take >= total - 1e-9;
			extract_range(pts, n, prefix, n_edges, cur, end, scratch);
			if (scratch->len >= 2) {
				stroke_polyline(el, (const graphene_point_t *)scratch->data,
						scratch->len, full_closed, st, tx, ty);
			}
		}
		cur += take;
		rem -= take;
		if (cur >= total - 1e-9)
			break;
		if (rem <= 1e-9) {
			k++;
			on = !on;
			rem = dash_item_len(st, k);
		}
	}
	g_array_free(scratch, TRUE);
}

static void build_stroke_edges(EdgeList *el, GskPath *path, const GskStroke *st,
			       double tx, double ty)
{
	double hw = fabs((double)st->line_width) * 0.5;
	if (!(hw > 0.0))
		return;
	gboolean dashing = st->dash && st->n_dash > 0 && dash_period(st) > 0.0;
	for (guint ci = 0; ci < path->n_contours; ci++) {
		const DtkPathContour *c = &path->contours[ci];
		GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
		dtk_path_flatten_contour(c, 0.15, pts);
		clean_polyline(pts);
		gboolean closed = c->closed;
		if (closed && pts->len >= 2) {
			graphene_point_t first = g_array_index(pts, graphene_point_t, 0);
			graphene_point_t last = g_array_index(pts, graphene_point_t, pts->len - 1);
			if (points_near(first, last))
				g_array_set_size(pts, pts->len - 1);
		}
		if (pts->len == 0) {
			g_array_free(pts, TRUE);
			continue;
		}
		if (pts->len == 1) {
			if (c->zero_length || closed) {
				graphene_point_t p = g_array_index(pts, graphene_point_t, 0);
				if (!dashing || dash_offset_is_on(st))
					add_zero_dot(el, p, hw, st->line_cap, tx, ty);
			}
			g_array_free(pts, TRUE);
			continue;
		}
		graphene_point_t *p = (graphene_point_t *)pts->data;
		guint n = pts->len;
		guint n_edges = closed ? n : n - 1;
		double *prefix = g_new0(double, n_edges + 1);
		for (guint i = 0; i < n_edges; i++) {
			graphene_point_t a = p[i];
			graphene_point_t b = p[(i + 1) % n];
			double dx = (double)b.x - a.x, dy = (double)b.y - a.y;
			double l = hypot(dx, dy);
			if (!isfinite(l))
				l = 0.0;
			prefix[i + 1] = prefix[i] + l;
		}
		double total = prefix[n_edges];
		if (total <= 1e-9) {
			if (c->zero_length || closed) {
				if (!dashing || dash_offset_is_on(st))
					add_zero_dot(el, p[0], hw, st->line_cap, tx, ty);
			}
			g_free(prefix);
			g_array_free(pts, TRUE);
			continue;
		}
		if (dashing) {
			stroke_dashed(el, p, n, prefix, n_edges, total, closed, st, tx, ty);
		} else {
			stroke_polyline(el, p, n, closed, st, tx, ty);
		}
		g_free(prefix);
		g_array_free(pts, TRUE);
	}
}

void dtk_gsk_rasterize_stroke(GskPath *path, const GskStroke *stroke, GskRenderNode *paint,
			      DtkPaintCanvas *canvas, const graphene_rect_t *clip_bounds)
{
	if (!path || !stroke || path->n_contours == 0 || !canvas || !canvas->surface)
		return;
	if (!(stroke->line_width > 0.0f) || !isfinite(stroke->line_width))
		return;
	DtkCanvasState *s = &canvas->states[canvas->depth];
	EdgeList el = { 0 };
	build_stroke_edges(&el, path, stroke, (double)s->tx, (double)s->ty);
	DtkCoverage cov;
	if (compute_coverage(&el, canvas, GSK_FILL_RULE_WINDING, clip_bounds, &cov)) {
		draw_coverage(&cov, paint, canvas);
		g_free(cov.data);
	}
	edge_list_clear(&el);
}
