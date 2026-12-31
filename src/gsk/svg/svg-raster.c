/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Native SVG CPU renderer.
 *
 * The renderer evaluates styles, states, animations and transforms, then
 * rasterizes paths, strokes, gradients, patterns, images and text directly
 * into DTK paint surfaces. The implementation is intentionally self-contained
 * so arbitrary affine transforms, clip paths, masks and opacity groups work
 * without third-party libraries.
 */
#include "svg-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SVG_RENDER_MAX_USE_DEPTH 16
#define SVG_RENDER_MAX_DEPTH 64
#define SVG_PATTERN_MAX_TILE 512

/* ------------------------------------------------------------------ */
/* Render context and animation overrides                              */
/* ------------------------------------------------------------------ */

typedef struct {
	GHashTable *attrs; /* char* -> char* attribute overrides */
	GArray *transform_mats; /* DtkSvgMatrix in animation order */
	gboolean transform_replace;
	DtkSvgMatrix motion;
	gboolean has_motion;
} AnimOverride;

typedef struct RenderCtx {
	SvgDocument *doc;
	SvgRenderParams params;
	DtkPaintSurface *surface;
	const guint8 *clip; /* per-pixel mask, NULL = full */
	GHashTable *anim; /* SvgElement* -> AnimOverride* */
	GdkRGBA palette[5];
	gsize n_palette;
	int depth;
	int pattern_depth;
	SvgElement *use_stack[SVG_RENDER_MAX_USE_DEPTH];
	int use_depth;
	guint use_count;
	guint max_use_count;
	guint64 time_us;
	gint64 elapsed_us;
	GHashTable *reported;
	GHashTable *image_cache; /* char* href -> DtkPaintSurface* owned */
	gint64 state_change_elapsed_us;
} RenderCtx;

static void anim_override_free(gpointer p)
{
	AnimOverride *ov = p;
	if (!ov)
		return;
	if (ov->attrs)
		g_hash_table_destroy(ov->attrs);
	if (ov->transform_mats)
		g_array_free(ov->transform_mats, TRUE);
	g_free(ov);
}

static AnimOverride *get_anim_override(RenderCtx *ctx, SvgElement *el, gboolean create)
{
	if (!ctx || !ctx->anim || !el)
		return NULL;
	AnimOverride *ov = g_hash_table_lookup(ctx->anim, el);
	if (!ov && create) {
		ov = g_new0(AnimOverride, 1);
		ov->attrs = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
		ov->transform_mats = g_array_new(FALSE, FALSE, sizeof(DtkSvgMatrix));
		g_hash_table_insert(ctx->anim, el, ov);
	}
	return ov;
}

static const char *override_get_attr(const RenderCtx *ctx, const SvgElement *el, const char *name)
{
	if (!ctx || !ctx->anim || !el || !name)
		return NULL;
	AnimOverride *ov = g_hash_table_lookup(ctx->anim, (gpointer)el);
	if (ov && ov->attrs) {
		const char *v = g_hash_table_lookup(ov->attrs, name);
		if (v)
			return v;
	}
	return NULL;
}

static const char *effective_attr(const RenderCtx *ctx, const SvgElement *el, const char *name)
{
	const char *ov = override_get_attr(ctx, el, name);
	if (ov)
		return ov;
	return svg_element_get_attr(el, name);
}

/* ------------------------------------------------------------------ */
/* Pixel blending                                                      */
/* ------------------------------------------------------------------ */

static inline float clamp01(float v)
{
	if (!(v > 0.0f))
		return 0.0f;
	if (v > 1.0f)
		return 1.0f;
	return v;
}

static void blend_premul_rgba(DtkPaintSurface *surface, int px, int py, float r, float g,
			      float b, float a, float cov)
{
	if (!surface || !surface->pixels || px < 0 || py < 0 || px >= surface->width ||
	    py >= surface->height)
		return;
	cov = clamp01(cov);
	if (cov <= 0.0f)
		return;
	float sa = clamp01(a) * cov;
	float sr = clamp01(r) * cov;
	float sg = clamp01(g) * cov;
	float sb = clamp01(b) * cov;
	if (sa <= 0.0f && sr <= 0.0f && sg <= 0.0f && sb <= 0.0f)
		return;
	guint32 *row = (guint32 *)(void *)(surface->pixels + (gsize)py * surface->stride);
	guint32 d = row[px];
	float inv = 1.0f - sa;
	float dr = (float)((d >> 16) & 0xff) / 255.0f;
	float dg = (float)((d >> 8) & 0xff) / 255.0f;
	float db = (float)(d & 0xff) / 255.0f;
	float da = (float)((d >> 24) & 0xff) / 255.0f;
	float orr = clamp01(sr + dr * inv);
	float og = clamp01(sg + dg * inv);
	float ob = clamp01(sb + db * inv);
	float oa = clamp01(sa + da * inv);
	row[px] = ((guint32)lrintf(oa * 255.0f) << 24) |
		  ((guint32)lrintf(orr * 255.0f) << 16) |
		  ((guint32)lrintf(og * 255.0f) << 8) |
		  (guint32)lrintf(ob * 255.0f);
}

static float ctx_clip_factor(const RenderCtx *ctx, int px, int py)
{
	if (!ctx->clip)
		return 1.0f;
	if (px < 0 || py < 0 || px >= ctx->surface->width || py >= ctx->surface->height)
		return 0.0f;
	return (float)ctx->clip[(gsize)py * (gsize)ctx->surface->width + (gsize)px] / 255.0f;
}

static void blend_ctx_premul(RenderCtx *ctx, int px, int py, float r, float g, float b, float a,
			     float cov)
{
	float clipf = ctx_clip_factor(ctx, px, py);
	if (clipf <= 0.0f)
		return;
	blend_premul_rgba(ctx->surface, px, py, r, g, b, a, cov * clipf);
}

/* Composite a premultiplied source surface over ctx->surface. mask may be
 * NULL. opacity is a scalar group opacity. */
static void composite_surface(RenderCtx *ctx, DtkPaintSurface *src, const guint8 *mask,
			      double opacity)
{
	if (!ctx || !src || !ctx->surface)
		return;
	int w = ctx->surface->width, h = ctx->surface->height;
	if (src->width != w || src->height != h)
		return;
	float op = (float)clamp01((float)opacity);
	if (op <= 0.0f)
		return;
	for (int y = 0; y < h; y++) {
		const guint32 *srow = (const guint32 *)(const void *)(src->pixels + (gsize)y * src->stride);
		for (int x = 0; x < w; x++) {
			guint32 sp = srow[x];
			if ((sp >> 24) == 0)
				continue;
			float m = mask ? (float)mask[(gsize)y * w + x] / 255.0f : 1.0f;
			float clipf = ctx_clip_factor(ctx, x, y);
			float f = op * m * clipf;
			if (f <= 0.0f)
				continue;
			float sr = (float)((sp >> 16) & 0xff) / 255.0f * f;
			float sg = (float)((sp >> 8) & 0xff) / 255.0f * f;
			float sb = (float)(sp & 0xff) / 255.0f * f;
			float sa = (float)(sp >> 24) / 255.0f * f;
			blend_premul_rgba(ctx->surface, x, y, sr, sg, sb, sa, 1.0f);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Edge list and coverage rasterization                                */
/* ------------------------------------------------------------------ */

typedef struct {
	double x0, y0, x1, y1;
} REdge;

typedef struct {
	REdge *edges;
	guint n;
	guint cap;
} REdgeList;

typedef struct {
	double x;
	int dir;
} RCrossing;

static void edge_list_free(REdgeList *el)
{
	g_free(el->edges);
	memset(el, 0, sizeof(*el));
}

static void edge_list_add(REdgeList *el, double x0, double y0, double x1, double y1)
{
	if (!isfinite(x0) || !isfinite(y0) || !isfinite(x1) || !isfinite(y1))
		return;
	if (y0 == y1)
		return;
	if (el->n == el->cap) {
		el->cap = el->cap ? el->cap * 2 : 64;
		el->edges = g_renew(REdge, el->edges, el->cap);
	}
	el->edges[el->n++] = (REdge){ x0, y0, x1, y1 };
}

/* Add a polygon in device coordinates. If normalize is TRUE, wind all
 * polygons the same way so overlapping outline pieces union under nonzero. */
static void edge_list_add_polygon(REdgeList *el, const graphene_point_t *pts, guint n,
				  gboolean normalize)
{
	if (!el || !pts || n < 3)
		return;
	double area = 0.0;
	for (guint i = 0; i < n; i++) {
		guint j = (i + 1) % n;
		area += (double)pts[i].x * pts[j].y - (double)pts[j].x * pts[i].y;
	}
	if (!isfinite(area) || fabs(area) < 1e-9)
		return;
	gboolean reverse = normalize && area > 0.0;
	for (guint i = 0; i < n; i++) {
		guint a = reverse ? n - 1 - i : i;
		guint b = reverse ? (a == 0 ? n - 1 : a - 1) : (i + 1) % n;
		edge_list_add(el, pts[a].x, pts[a].y, pts[b].x, pts[b].y);
	}
}

static void edge_list_add_circle(REdgeList *el, double cx, double cy, double r)
{
	if (!(r > 0.0) || !isfinite(r) || r > 1e6)
		return;
	int n = (int)ceil(2.0 * M_PI * r / 0.6);
	if (n < 12)
		n = 12;
	if (n > 72)
		n = 72;
	graphene_point_t pts[72];
	for (int i = 0; i < n; i++) {
		double a = 2.0 * M_PI * (double)i / (double)n;
		pts[i] = (graphene_point_t){ (float)(cx + cos(a) * r), (float)(cy + sin(a) * r) };
	}
	edge_list_add_polygon(el, pts, (guint)n, TRUE);
}

static int crossing_compare(const void *pa, const void *pb)
{
	const RCrossing *a = pa, *b = pb;
	if (a->x < b->x) return -1;
	if (a->x > b->x) return 1;
	return 0;
}

static void add_span_cov(float *row, int bx0, int w, double xa, double xb, double weight)
{
	if (xb <= xa)
		return;
	double lim0 = bx0, lim1 = bx0 + w;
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

/* Compute anti-aliased coverage for edges into a float buffer of size
 * w*h. Returns FALSE if nothing intersects. */
static gboolean compute_coverage(const REdgeList *el, int clip_x0, int clip_y0, int clip_x1,
				 int clip_y1, GskFillRule rule, int *out_x0, int *out_y0,
				 int *out_w, int *out_h, float **out_data)
{
	if (!el || el->n == 0)
		return FALSE;
	double minx = INFINITY, miny = INFINITY, maxx = -INFINITY, maxy = -INFINITY;
	for (guint i = 0; i < el->n; i++) {
		const REdge *e = &el->edges[i];
		minx = fmin(minx, fmin(e->x0, e->x1));
		maxx = fmax(maxx, fmax(e->x0, e->x1));
		miny = fmin(miny, fmin(e->y0, e->y1));
		maxy = fmax(maxy, fmax(e->y0, e->y1));
	}
	if (!isfinite(minx) || !isfinite(miny) || !isfinite(maxx) || !isfinite(maxy))
		return FALSE;
	int ix0 = (int)floor(minx), iy0 = (int)floor(miny);
	int ix1 = (int)ceil(maxx), iy1 = (int)ceil(maxy);
	if (ix0 < clip_x0) ix0 = clip_x0;
	if (iy0 < clip_y0) iy0 = clip_y0;
	if (ix1 > clip_x1) ix1 = clip_x1;
	if (iy1 > clip_y1) iy1 = clip_y1;
	if (ix1 <= ix0 || iy1 <= iy0)
		return FALSE;
	int w = ix1 - ix0, h = iy1 - iy0;
	float *data = g_new0(float, (gsize)w * (gsize)h);
	RCrossing *cr = g_new(RCrossing, el->n);
	const int SUB = 8;
	const double inv_sub = 1.0 / (double)SUB;
	for (int py = iy0; py < iy1; py++) {
		float *row = data + (gsize)(py - iy0) * (gsize)w;
		for (int sub = 0; sub < SUB; sub++) {
			double y = (double)py + ((double)sub + 0.5) * inv_sub;
			int ncr = 0;
			for (guint ei = 0; ei < el->n; ei++) {
				const REdge *e = &el->edges[ei];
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
			qsort(cr, (size_t)ncr, sizeof(RCrossing), crossing_compare);
			int winding = 0;
			gboolean inside = FALSE;
			double span_start = 0.0;
			int i = 0;
			while (i < ncr) {
				double x = cr[i].x;
				int sum_dir = 0, count = 0;
				while (i < ncr && fabs(cr[i].x - x) <= 1e-9) {
					sum_dir += cr[i].dir;
					count++;
					i++;
				}
				if (inside && x > span_start)
					add_span_cov(row, ix0, w, span_start, x, inv_sub);
				if (rule == GSK_FILL_RULE_EVEN_ODD) {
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
	*out_x0 = ix0;
	*out_y0 = iy0;
	*out_w = w;
	*out_h = h;
	*out_data = data;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Paint sources: solid, gradients, patterns                           */
/* ------------------------------------------------------------------ */

typedef struct {
	double offset;
	GdkRGBA color; /* straight RGBA, stop-opacity folded into alpha */
} GradStop;

typedef enum {
	PS_NONE = 0,
	PS_SOLID,
	PS_LINEAR,
	PS_RADIAL,
	PS_PATTERN
} PaintSourceKind;

typedef struct {
	PaintSourceKind kind;
	GdkRGBA solid;
	GradStop *stops;
	guint n_stops;
	int spread; /* 0 pad, 1 reflect, 2 repeat */
	/* linear endpoints in gradient coordinates */
	double x1, y1, x2, y2;
	/* radial parameters in gradient coordinates */
	double cx, cy, r, fx, fy;
	/* maps element-local user coordinates to gradient coordinates */
	DtkSvgMatrix inv_local_to_grad;
	gboolean has_grad_matrix;
	/* pattern data */
	DtkSvgMatrix inv_local_to_pattern;
	double tile_x, tile_y, tile_w, tile_h;
	DtkPaintSurface *tile_surface;
	guint tile_px_w, tile_px_h;
	double extra_alpha;
} PaintSource;

static void paint_source_clear(PaintSource *ps)
{
	if (!ps)
		return;
	g_free(ps->stops);
	if (ps->tile_surface)
		dtk_paint_surface_free(ps->tile_surface);
	memset(ps, 0, sizeof(*ps));
}

static GdkRGBA sample_gradient_stops(const GradStop *stops, guint n, double t)
{
	GdkRGBA out = { 0, 0, 0, 0 };
	if (!stops || n == 0)
		return out;
	if (n == 1)
		return stops[0].color;
	if (!isfinite(t))
		t = 0.0;
	if (t <= stops[0].offset)
		return stops[0].color;
	if (t >= stops[n - 1].offset)
		return stops[n - 1].color;
	for (guint i = 0; i + 1 < n; i++) {
		if (t >= stops[i].offset && t <= stops[i + 1].offset) {
			double span = stops[i + 1].offset - stops[i].offset;
			double f = span > 1e-12 ? (t - stops[i].offset) / span : 1.0;
			f = f < 0.0 ? 0.0 : (f > 1.0 ? 1.0 : f);
			out.red = (float)(stops[i].color.red +
					  (stops[i + 1].color.red - stops[i].color.red) * f);
			out.green = (float)(stops[i].color.green +
					    (stops[i + 1].color.green - stops[i].color.green) * f);
			out.blue = (float)(stops[i].color.blue +
					   (stops[i + 1].color.blue - stops[i].color.blue) * f);
			out.alpha = (float)(stops[i].color.alpha +
					    (stops[i + 1].color.alpha - stops[i].color.alpha) * f);
			return out;
		}
	}
	return stops[n - 1].color;
}

static double apply_spread(double t, int spread)
{
	if (!isfinite(t))
		return 0.0;
	switch (spread) {
	case 1: { /* reflect */
		double m = fmod(t, 2.0);
		if (m < 0.0) m += 2.0;
		return m <= 1.0 ? m : 2.0 - m;
	}
	case 2: { /* repeat */
		double m = t - floor(t);
		return m;
	}
	case 0:
	default:
		if (t < 0.0) return 0.0;
		if (t > 1.0) return 1.0;
		return t;
	}
}

/* Sample a prepared paint at element-local coordinates. Returns premultiplied
 * RGBA already multiplied by the paint alpha (fill/stroke opacity). */
static void paint_source_sample(const PaintSource *ps, double lx, double ly,
				float *r, float *g, float *b, float *a)
{
	*r = *g = *b = *a = 0.0f;
	if (!ps || ps->kind == PS_NONE)
		return;
	if (ps->kind == PS_SOLID) {
		float alpha = clamp01(ps->solid.alpha * (float)ps->extra_alpha);
		*r = clamp01(ps->solid.red) * alpha;
		*g = clamp01(ps->solid.green) * alpha;
		*b = clamp01(ps->solid.blue) * alpha;
		*a = alpha;
		return;
	}
	if (ps->kind == PS_LINEAR || ps->kind == PS_RADIAL) {
		double gx = lx, gy = ly;
		if (ps->has_grad_matrix)
			dtk_svg_matrix_apply(&ps->inv_local_to_grad, lx, ly, &gx, &gy);
		double t = 0.0;
		if (ps->kind == PS_LINEAR) {
			double dx = ps->x2 - ps->x1, dy = ps->y2 - ps->y1;
			double len2 = dx * dx + dy * dy;
			if (len2 <= 1e-18)
				return;
			t = ((gx - ps->x1) * dx + (gy - ps->y1) * dy) / len2;
		} else {
			double rr = ps->r;
			if (!(rr > 0.0))
				return;
			double ux = ps->cx - ps->fx, uy = ps->cy - ps->fy;
			double vx = gx - ps->fx, vy = gy - ps->fy;
			double A = ux * ux + uy * uy - rr * rr;
			double B = -2.0 * (ux * vx + uy * vy);
			double C = vx * vx + vy * vy;
			if (fabs(A) < 1e-12) {
				t = sqrt(C) / rr;
			} else {
				double disc = B * B - 4.0 * A * C;
				if (disc < 0.0) {
					t = sqrt(C) / rr;
				} else {
					double sq = sqrt(disc);
					double t1 = (-B - sq) / (2.0 * A);
					double t2 = (-B + sq) / (2.0 * A);
					double best = 1e30;
					if (t1 >= 0.0 && t1 < best) best = t1;
					if (t2 >= 0.0 && t2 < best) best = t2;
					t = best < 1e29 ? best : sqrt(C) / rr;
				}
			}
		}
		t = apply_spread(t, ps->spread);
		GdkRGBA c = sample_gradient_stops(ps->stops, ps->n_stops, t);
		float alpha = clamp01(c.alpha * (float)ps->extra_alpha);
		*r = clamp01(c.red) * alpha;
		*g = clamp01(c.green) * alpha;
		*b = clamp01(c.blue) * alpha;
		*a = alpha;
		return;
	}
	if (ps->kind == PS_PATTERN && ps->tile_surface) {
		double ptx = lx, pty = ly;
		dtk_svg_matrix_apply(&ps->inv_local_to_pattern, lx, ly, &ptx, &pty);
		double tw = ps->tile_w, th = ps->tile_h;
		if (!(tw > 0.0) || !(th > 0.0))
			return;
		double u = ptx - ps->tile_x;
		double v = pty - ps->tile_y;
		u = u - floor(u / tw) * tw;
		v = v - floor(v / th) * th;
		int sx = (int)floor(u / tw * (double)ps->tile_px_w);
		int sy = (int)floor(v / th * (double)ps->tile_px_h);
		if (sx < 0) sx = 0;
		if (sy < 0) sy = 0;
		if (sx >= (int)ps->tile_px_w) sx = (int)ps->tile_px_w - 1;
		if (sy >= (int)ps->tile_px_h) sy = (int)ps->tile_px_h - 1;
		const guint32 *row = (const guint32 *)(const void *)(ps->tile_surface->pixels +
					(gsize)sy * ps->tile_surface->stride);
		guint32 p = row[sx];
		float alpha = ps->extra_alpha * (float)(p >> 24) / 255.0f;
		if (alpha <= 0.0f)
			return;
		*r = (float)((p >> 16) & 0xff) / 255.0f * (float)ps->extra_alpha;
		*g = (float)((p >> 8) & 0xff) / 255.0f * (float)ps->extra_alpha;
		*b = (float)(p & 0xff) / 255.0f * (float)ps->extra_alpha;
		*a = alpha;
		return;
	}
}

/* Forward declarations for recursive tree rendering. */
static void render_element(RenderCtx *ctx, SvgElement *el, const DtkSvgMatrix *parent_ctm,
			   const SvgStyle *parent_style, gboolean parent_visible, int depth);
static void render_element_contents(RenderCtx *ctx, SvgElement *el, SvgStyle *style,
				    const DtkSvgMatrix *ctm, gboolean visible, int depth);
static guint64 state_bit(unsigned int state);
static void compute_render_style(RenderCtx *ctx, SvgElement *el, const SvgStyle *parent_style,
				 SvgStyle *out);

static const char *chain_attr(SvgElement *el, const char *name, SvgElement **visited,
			      int *n_visited, int max)
{
	for (SvgElement *cur = el; cur; ) {
		const char *v = svg_element_get_attr(cur, name);
		if (v)
			return v;
		gboolean seen = FALSE;
		for (int i = 0; i < *n_visited; i++) {
			if (visited[i] == cur) {
				seen = TRUE;
				break;
			}
		}
		if (seen || *n_visited >= max)
			return NULL;
		visited[(*n_visited)++] = cur;
		const char *href = svg_element_get_attr(cur, "href");
		if (!href || !*href)
			return NULL;
		if (*href == '#')
			href++;
		cur = svg_document_lookup_id(cur->doc, href);
	}
	return NULL;
}

static SvgElement *chain_stop_container(SvgElement *grad)
{
	SvgElement *visited[16];
	int n_visited = 0;
	for (SvgElement *cur = grad; cur;) {
		gboolean has_stops = FALSE;
		for (guint i = 0; i < cur->children->len; i++) {
			SvgElement *ch = g_ptr_array_index(cur->children, i);
			if (ch->kind == SVG_EL_STOP) {
				has_stops = TRUE;
				break;
			}
		}
		if (has_stops)
			return cur;
		gboolean seen = FALSE;
		for (int i = 0; i < n_visited; i++) {
			if (visited[i] == cur) { seen = TRUE; break; }
		}
		if (seen || n_visited >= 15)
			return NULL;
		visited[n_visited++] = cur;
		const char *href = svg_element_get_attr(cur, "href");
		if (!href || !*href)
			return NULL;
		if (*href == '#')
			href++;
		cur = svg_document_lookup_id(cur->doc, href);
	}
	return NULL;
}

static double gradient_coord_value(const char *s, double def, gboolean bbox, double ref_user)
{
	if (!s || !*s)
		return def;
	while (*s && g_ascii_isspace(*s))
		s++;
	char *end = NULL;
	double v = g_ascii_strtod(s, &end);
	if (end == s || !isfinite(v))
		return def;
	while (*end && g_ascii_isspace(*end))
		end++;
	if (*end == '%') {
		v /= 100.0;
		return bbox ? v : v * ref_user;
	}
	return v;
}

static gboolean parse_grad_stops(RenderCtx *ctx, SvgElement *grad, GradStop **out_stops,
				 guint *out_n)
{
	SvgElement *container = chain_stop_container(grad);
	*out_stops = NULL;
	*out_n = 0;
	if (!container)
		return FALSE;
	guint cap = 0, n = 0;
	GradStop *stops = NULL;
	for (guint i = 0; i < container->children->len; i++) {
		SvgElement *ch = g_ptr_array_index(container->children, i);
		if (ch->kind != SVG_EL_STOP)
			continue;
		SvgStyle st;
		svg_compute_style(ctx->doc, ch, NULL, &st, ctx->params.interaction);
		const char *offstr = svg_element_get_attr(ch, "offset");
		double off = 0.0;
		if (offstr) {
			char *tmp = g_strdup(offstr);
			g_strstrip(tmp);
			char *end = NULL;
			off = g_ascii_strtod(tmp, &end);
			if (end && *end == '%')
				off /= 100.0;
			else if (end == tmp || !isfinite(off))
				off = 0.0;
			g_free(tmp);
		}
		if (off < 0.0) off = 0.0;
		if (off > 1.0) off = 1.0;
		GdkRGBA col = svg_resolve_color_paint(&st.stop_color, &st, ctx->palette,
						      ctx->n_palette, NULL);
		col.alpha = (float)(col.alpha * st.stop_opacity);
		if (n == cap) {
			cap = cap ? cap * 2 : 4;
			stops = g_renew(GradStop, stops, cap);
		}
		stops[n].offset = off;
		stops[n].color = col;
		n++;
		svg_style_clear(&st);
	}
	if (n == 0) {
		g_free(stops);
		return FALSE;
	}
	/* stable insertion sort by offset */
	for (guint i = 1; i < n; i++) {
		GradStop key = stops[i];
		guint j = i;
		while (j > 0 && stops[j - 1].offset > key.offset) {
			stops[j] = stops[j - 1];
			j--;
		}
		stops[j] = key;
	}
	*out_stops = stops;
	*out_n = n;
	return TRUE;
}

static gboolean prepare_gradient_paint(RenderCtx *ctx, SvgElement *grad, const SvgStyle *shape_style,
				       const DtkSvgMatrix *ctm, const graphene_rect_t *bbox,
				       double paint_alpha, PaintSource *ps)
{
	(void)shape_style;
	(void)ctm;
	SvgElement *visited[16];
	int n_visited = 0;
	const char *units = chain_attr(grad, "gradientUnits", visited, &n_visited, 16);
	gboolean bbox_units = !units || strcmp(units, "userSpaceOnUse") != 0;
	memset(visited, 0, sizeof(visited));
	n_visited = 0;
	const char *spread = chain_attr(grad, "spreadMethod", visited, &n_visited, 16);
	ps->spread = 0;
	if (spread) {
		if (!strcmp(spread, "reflect")) ps->spread = 1;
		else if (!strcmp(spread, "repeat")) ps->spread = 2;
	}
	memset(visited, 0, sizeof(visited));
	n_visited = 0;
	const char *gtransform = chain_attr(grad, "gradientTransform", visited, &n_visited, 16);
	DtkSvgMatrix gt = { 1, 0, 0, 1, 0, 0 };
	if (gtransform)
		svg_parse_transform(gtransform, &gt);
	DtkSvgMatrix inv_gt;
	if (!dtk_svg_matrix_invert(&gt, &inv_gt))
		inv_gt = (DtkSvgMatrix){ 1, 0, 0, 1, 0, 0 };
	DtkSvgMatrix inv_local = inv_gt;
	DtkSvgMatrix N = { 1, 0, 0, 1, 0, 0 };
	float bx = 0, by = 0, bw = 1, bh = 1;
	if (bbox) {
		bx = bbox->origin.x; by = bbox->origin.y;
		bw = bbox->size.width; bh = bbox->size.height;
	}
	if (bbox_units) {
		if (!(fabs(bw) > 1e-9)) bw = 1e-6f;
		if (!(fabs(bh) > 1e-9)) bh = 1e-6f;
		N = (DtkSvgMatrix){ 1.0 / bw, 0, 0, 1.0 / bh, -bx / bw, -by / bh };
		inv_local = dtk_svg_matrix_multiply(&inv_gt, &N);
	} else {
		inv_local = inv_gt;
	}
	ps->inv_local_to_grad = inv_local;
	ps->has_grad_matrix = TRUE;
	if (!parse_grad_stops(ctx, grad, &ps->stops, &ps->n_stops))
		return FALSE;
	if (ps->n_stops == 1) {
		ps->kind = PS_SOLID;
		ps->solid = ps->stops[0].color;
		ps->extra_alpha = paint_alpha;
		return TRUE;
	}
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double diag = sqrt((vw * vw + vh * vh) / 2.0);
	if (grad->kind == SVG_EL_LINEAR_GRADIENT) {
		memset(visited, 0, sizeof(visited));
		n_visited = 0;
		const char *x1s = chain_attr(grad, "x1", visited, &n_visited, 16);
		memset(visited, 0, sizeof(visited));
		n_visited = 0;
		const char *y1s = chain_attr(grad, "y1", visited, &n_visited, 16);
		memset(visited, 0, sizeof(visited));
		n_visited = 0;
		const char *x2s = chain_attr(grad, "x2", visited, &n_visited, 16);
		memset(visited, 0, sizeof(visited));
		n_visited = 0;
		const char *y2s = chain_attr(grad, "y2", visited, &n_visited, 16);
		ps->kind = PS_LINEAR;
		ps->x1 = gradient_coord_value(x1s, 0.0, bbox_units, vw);
		ps->y1 = gradient_coord_value(y1s, 0.0, bbox_units, vh);
		ps->x2 = gradient_coord_value(x2s, bbox_units ? 1.0 : vw, bbox_units, vw);
		ps->y2 = gradient_coord_value(y2s, 0.0, bbox_units, vh);
		ps->extra_alpha = paint_alpha;
		return TRUE;
	}
	/* radial gradient */
	const char *cx_s = NULL, *cy_s = NULL, *r_s = NULL, *fx_s = NULL, *fy_s = NULL;
	memset(visited, 0, sizeof(visited)); n_visited = 0;
	cx_s = chain_attr(grad, "cx", visited, &n_visited, 16);
	memset(visited, 0, sizeof(visited)); n_visited = 0;
	cy_s = chain_attr(grad, "cy", visited, &n_visited, 16);
	memset(visited, 0, sizeof(visited)); n_visited = 0;
	r_s = chain_attr(grad, "r", visited, &n_visited, 16);
	memset(visited, 0, sizeof(visited)); n_visited = 0;
	fx_s = chain_attr(grad, "fx", visited, &n_visited, 16);
	memset(visited, 0, sizeof(visited)); n_visited = 0;
	fy_s = chain_attr(grad, "fy", visited, &n_visited, 16);
	ps->kind = PS_RADIAL;
	ps->cx = gradient_coord_value(cx_s, 0.5, bbox_units, vw);
	ps->cy = gradient_coord_value(cy_s, 0.5, bbox_units, vh);
	ps->r = gradient_coord_value(r_s, 0.5, bbox_units, diag);
	ps->fx = gradient_coord_value(fx_s, ps->cx, bbox_units, vw);
	ps->fy = gradient_coord_value(fy_s, ps->cy, bbox_units, vh);
	ps->extra_alpha = paint_alpha;
	if (!(ps->r > 0.0)) {
		paint_source_clear(ps);
		return FALSE;
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Rasterizing polygons with a paint source                            */
/* ------------------------------------------------------------------ */

static void rasterize_edges(RenderCtx *ctx, REdgeList *edges, GskFillRule rule,
			    PaintSource *ps, const DtkSvgMatrix *inv_ctm, double opacity)
{
	if (!ctx || !edges || edges->n == 0 || !ps || ps->kind == PS_NONE || opacity <= 0.0)
		return;
	int x0, y0, w, h;
	float *cov = NULL;
	int clip_x1 = ctx->surface->width, clip_y1 = ctx->surface->height;
	if (!compute_coverage(edges, 0, 0, clip_x1, clip_y1, rule, &x0, &y0, &w, &h, &cov))
		return;
	float op = (float)clamp01((float)opacity);
	DtkSvgMatrix ident = { 1, 0, 0, 1, 0, 0 };
	if (!inv_ctm)
		inv_ctm = &ident;
	for (int y = 0; y < h; y++) {
		const float *row = cov + (gsize)y * w;
		for (int x = 0; x < w; x++) {
			float c = row[x];
			if (c <= 0.0f)
				continue;
			if (c > 1.0f) c = 1.0f;
			int px = x0 + x, py = y0 + y;
			float r, g, b, a;
			if (ps->kind == PS_SOLID) {
				paint_source_sample(ps, 0, 0, &r, &g, &b, &a);
			} else {
				double lx, ly;
				dtk_svg_matrix_apply(inv_ctm, (double)px + 0.5, (double)py + 0.5, &lx, &ly);
				paint_source_sample(ps, lx, ly, &r, &g, &b, &a);
			}
			if (a <= 0.0f)
				continue;
			blend_ctx_premul(ctx, px, py, r, g, b, a, c * op);
		}
	}
	g_free(cov);
}

/* Fill a path using the given style paint. Path is in local coordinates and
 * ctm maps local -> device. */
static void rasterize_path_fill(RenderCtx *ctx, GskPath *path, GskFillRule fill_rule,
				PaintSource *ps, const DtkSvgMatrix *ctm,
				const DtkSvgMatrix *inv_ctm, double opacity)
{
	if (!ctx || !path || !ps || ps->kind == PS_NONE)
		return;
	REdgeList el = { 0 };
	for (guint ci = 0; ci < path->n_contours; ci++) {
		const DtkPathContour *c = &path->contours[ci];
		GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
		dtk_path_flatten_contour(c, 0.12, pts);
		guint n = pts->len;
		if (n >= 2) {
			const graphene_point_t *p = (const graphene_point_t *)pts->data;
			double prev_x = 0, prev_y = 0, first_x = 0, first_y = 0;
			for (guint i = 0; i < n; i++) {
				double dx, dy;
				dtk_svg_matrix_apply(ctm, p[i].x, p[i].y, &dx, &dy);
				if (i > 0)
					edge_list_add(&el, prev_x, prev_y, dx, dy);
				else {
					first_x = dx;
					first_y = dy;
				}
				prev_x = dx;
				prev_y = dy;
			}
			if (c->closed || fabs(prev_x - first_x) > 1e-9 ||
			    fabs(prev_y - first_y) > 1e-9)
				edge_list_add(&el, prev_x, prev_y, first_x, first_y);
		}
		g_array_free(pts, TRUE);
	}
	rasterize_edges(ctx, &el, fill_rule, ps, inv_ctm, opacity);
	edge_list_free(&el);
}

/* ------------------------------------------------------------------ */
/* Stroke outline generation (local space)                             */
/* ------------------------------------------------------------------ */

static inline gboolean rpt_near(const graphene_point_t *a, const graphene_point_t *b)
{
	return fabs((double)a->x - b->x) < 1e-6 && fabs((double)a->y - b->y) < 1e-6;
}

static void add_outline_poly(REdgeList *el, const graphene_point_t *pts, guint n)
{
	edge_list_add_polygon(el, pts, n, TRUE);
}

static void add_outline_circle(REdgeList *el, double cx, double cy, double r)
{
	edge_list_add_circle(el, cx, cy, r);
}

static void add_outline_cap(REdgeList *el, double px, double py, double dx, double dy, double hw,
			    GskLineCap cap, double sign)
{
	if (!(hw > 0.0) || cap == GSK_LINE_CAP_BUTT)
		return;
	if (cap == GSK_LINE_CAP_ROUND) {
		add_outline_circle(el, px, py, hw);
		return;
	}
	double nx = -dy * hw, ny = dx * hw;
	double ox = dx * hw * sign, oy = dy * hw * sign;
	graphene_point_t pts[4] = {
		{ (float)(px + nx), (float)(py + ny) },
		{ (float)(px + ox + nx), (float)(py + oy + ny) },
		{ (float)(px + ox - nx), (float)(py + oy - ny) },
		{ (float)(px - nx), (float)(py - ny) },
	};
	add_outline_poly(el, pts, 4);
}

static void add_outline_join(REdgeList *el, double px, double py, double d1x, double d1y,
			     double d2x, double d2y, double hw, const SvgStyle *st)
{
	if (!(hw > 0.0))
		return;
	double cr = d1x * d2y - d1y * d2x;
	double dt = d1x * d2x + d1y * d2y;
	if (fabs(cr) < 1e-7 && dt > 0.0)
		return;
	if (st->line_join == GSK_LINE_JOIN_ROUND) {
		add_outline_circle(el, px, py, hw);
		return;
	}
	if (fabs(cr) < 1e-7)
		return;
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
		if (isfinite(ml) && ml <= fmax(st->miter_limit, 1.0) * hw + 1e-6 && ml < 1e6) {
			graphene_point_t pts[4] = {
				{ (float)px, (float)py }, { (float)ax, (float)ay },
				{ (float)mx, (float)my }, { (float)bx, (float)by },
			};
			add_outline_poly(el, pts, 4);
			return;
		}
	}
	graphene_point_t pts[3] = {
		{ (float)px, (float)py }, { (float)ax, (float)ay }, { (float)bx, (float)by },
	};
	add_outline_poly(el, pts, 3);
}

static void add_zero_length_dot(REdgeList *el, graphene_point_t p, double hw, GskLineCap cap)
{
	if (!(hw > 0.0))
		return;
	if (cap == GSK_LINE_CAP_ROUND) {
		add_outline_circle(el, p.x, p.y, hw);
	} else if (cap == GSK_LINE_CAP_SQUARE) {
		graphene_point_t pts[4] = {
			{ (float)(p.x - hw), (float)(p.y - hw) },
			{ (float)(p.x + hw), (float)(p.y - hw) },
			{ (float)(p.x + hw), (float)(p.y + hw) },
			{ (float)(p.x - hw), (float)(p.y + hw) },
		};
		add_outline_poly(el, pts, 4);
	}
}

static void outline_polyline(REdgeList *el, const graphene_point_t *pts_in, guint n_in,
			     gboolean closed, const SvgStyle *st)
{
	double hw = fabs(st->stroke_width) * 0.5;
	if (!(hw > 0.0))
		return;
	guint n = n_in;
	if (n == 0)
		return;
	if (closed && n > 1 && rpt_near(&pts_in[0], &pts_in[n - 1]))
		n--;
	if (n == 1) {
		add_zero_length_dot(el, pts_in[0], hw, st->line_cap);
		return;
	}
	guint nseg = closed ? n : n - 1;
	for (guint i = 0; i < nseg; i++) {
		graphene_point_t pa = pts_in[i], pb = pts_in[(i + 1) % n];
		double x0 = pa.x, y0 = pa.y, x1 = pb.x, y1 = pb.y;
		double dx = x1 - x0, dy = y1 - y0;
		double len = hypot(dx, dy);
		if (len < 1e-9)
			continue;
		double nx = -dy / len * hw, ny = dx / len * hw;
		graphene_point_t pts[4] = {
			{ (float)(x0 + nx), (float)(y0 + ny) },
			{ (float)(x1 + nx), (float)(y1 + ny) },
			{ (float)(x1 - nx), (float)(y1 - ny) },
			{ (float)(x0 - nx), (float)(y0 - ny) },
		};
		add_outline_poly(el, pts, 4);
	}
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
		add_outline_join(el, bx, by, d1x / l1, d1y / l1, d2x / l2, d2y / l2, hw, st);
	}
	if (!closed) {
		double dx = 0, dy = 0, len = 0;
		for (guint i = 0; i + 1 < n; i++) {
			dx = (double)pts_in[i + 1].x - pts_in[i].x;
			dy = (double)pts_in[i + 1].y - pts_in[i].y;
			len = hypot(dx, dy);
			if (len >= 1e-9) {
				add_outline_cap(el, pts_in[0].x, pts_in[0].y, dx / len, dy / len,
						hw, st->line_cap, -1.0);
				break;
			}
		}
		for (guint i = n - 1; i > 0; i--) {
			double ldx = (double)pts_in[i].x - pts_in[i - 1].x;
			double ldy = (double)pts_in[i].y - pts_in[i - 1].y;
			double llen = hypot(ldx, ldy);
			if (llen >= 1e-9) {
				add_outline_cap(el, pts_in[n - 1].x, pts_in[n - 1].y, ldx / llen,
						ldy / llen, hw, st->line_cap, 1.0);
				break;
			}
		}
	}
}

static void clean_points(GArray *pts)
{
	guint out = 0;
	for (guint i = 0; i < pts->len; i++) {
		graphene_point_t p = g_array_index(pts, graphene_point_t, i);
		if (out > 0) {
			graphene_point_t prev = g_array_index(pts, graphene_point_t, out - 1);
			if (rpt_near(&prev, &p))
				continue;
		}
		g_array_index(pts, graphene_point_t, out++) = p;
	}
	g_array_set_size(pts, out);
}

static double style_dash_period(const SvgStyle *st)
{
	if (!st->dash || st->n_dash == 0)
		return 0.0;
	double sum = 0.0;
	for (guint i = 0; i < st->n_dash; i++)
		sum += st->dash[i];
	if (!(sum > 0.0))
		return 0.0;
	if (st->n_dash & 1)
		sum *= 2.0;
	return sum;
}

static void extract_polyline_range(const graphene_point_t *pts, guint n, const double *prefix,
				   double d0, double d1, GArray *out)
{
	g_array_set_size(out, 0);
	if (n == 0 || d1 <= d0)
		return;
	double total = prefix[n - 1];
	if (d0 < 0.0) d0 = 0.0;
	if (d1 > total) d1 = total;
	if (d1 <= d0)
		return;
	guint seg = 0;
	while (seg + 2 < n && prefix[seg + 1] <= d0 + 1e-12)
		seg++;
	double pos = d0;
	for (guint i = seg; i + 1 < n && pos < d1 - 1e-12; i++) {
		double a0 = prefix[i], a1 = prefix[i + 1];
		if (a1 <= pos + 1e-12)
			continue;
		double a = fmax(pos, a0), b = fmin(d1, a1);
		if (b <= a)
			continue;
		double len = a1 - a0;
		double fa = len > 1e-12 ? (a - a0) / len : 0.0;
		double fb = len > 1e-12 ? (b - a0) / len : 0.0;
		graphene_point_t pa = pts[i], pb = pts[i + 1];
		graphene_point_t qa = { (float)(pa.x + ((double)pb.x - pa.x) * fa),
					(float)(pa.y + ((double)pb.y - pa.y) * fa) };
		graphene_point_t qb = { (float)(pa.x + ((double)pb.x - pa.x) * fb),
					(float)(pa.y + ((double)pb.y - pa.y) * fb) };
		if (out->len == 0) {
			g_array_append_val(out, qa);
		} else {
			graphene_point_t last = g_array_index(out, graphene_point_t, out->len - 1);
			if (!rpt_near(&last, &qa))
				g_array_append_val(out, qa);
		}
		graphene_point_t last = g_array_index(out, graphene_point_t, out->len - 1);
		if (!rpt_near(&last, &qb))
			g_array_append_val(out, qb);
		pos = b;
	}
}

static void outline_dashed(REdgeList *el, const graphene_point_t *pts, guint n,
			   const double *prefix, double total, gboolean closed,
			   const SvgStyle *st)
{
	double period = style_dash_period(st);
	if (!(period > 0.0)) {
		outline_polyline(el, pts, n, closed, st);
		return;
	}
	guint nd = st->n_dash;
	double off = fmod((double)st->dash_offset, period);
	if (!isfinite(off))
		off = 0.0;
	if (off < 0.0)
		off += period;
	guint k = 0;
	double pos = off;
	gsize guard = 0;
	while (guard++ < nd * 8 + 16) {
		double len = st->dash[k % nd];
		if (len <= 1e-12) {
			k++;
			continue;
		}
		if (pos < len - 1e-12)
			break;
		pos -= len;
		k++;
	}
	double rem = st->dash[k % nd] - pos;
	gboolean on = (k % 2) == 0;
	double cur = 0.0;
	GArray *scratch = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
	gsize iter = 0;
	gsize max_iter = 100000;
	if (total / fmax(period / (double)(nd * 2 + 1), 1e-2) < 90000)
		max_iter = (gsize)(total / fmax(period / (double)(nd * 2 + 1), 1e-2)) + 64;
	while (cur < total - 1e-9 && iter++ < max_iter) {
		double item_len = st->dash[k % nd];
		if (item_len <= 1e-12) {
			if (on) {
				double bestd = fmin(cur, total);
				/* locate point at distance bestd */
				guint seg = 0;
				while (seg + 2 < n && prefix[seg + 1] <= bestd)
					seg++;
				double seglen = prefix[seg + 1] - prefix[seg];
				double f = seglen > 1e-12 ? (bestd - prefix[seg]) / seglen : 0.0;
				graphene_point_t p = {
					(float)(pts[seg].x + (pts[seg + 1].x - pts[seg].x) * f),
					(float)(pts[seg].y + (pts[seg + 1].y - pts[seg].y) * f)
				};
				add_zero_length_dot(el, p, fabs(st->stroke_width) * 0.5,
						    st->line_cap);
			}
			k++;
			on = !on;
			rem = st->dash[k % nd];
			continue;
		}
		double take = fmin(rem, total - cur);
		if (on && take > 1e-12) {
			double end = cur + take;
			gboolean full_closed = closed && cur <= 1e-9 && take >= total - 1e-9;
			extract_polyline_range(pts, n, prefix, cur, end, scratch);
			if (scratch->len >= 2) {
				outline_polyline(el, (const graphene_point_t *)scratch->data,
						 scratch->len, full_closed, st);
			}
		}
		cur += take;
		rem -= take;
		if (cur >= total - 1e-9)
			break;
		if (rem <= 1e-9) {
			k++;
			on = !on;
			rem = st->dash[k % nd];
		}
	}
	g_array_free(scratch, TRUE);
}

/* Build stroke outline edges in local coordinates. */
static void build_stroke_outline(RenderCtx *ctx, GskPath *path, const SvgStyle *st,
				 double width, REdgeList *el)
{
	if (!path || !st || !(width > 0.0) || !isfinite(width))
		return;
	SvgStyle local = *st;
	local.stroke_width = width;
	local.dash = st->dash;
	local.n_dash = st->n_dash;
	gboolean dashing = local.dash && local.n_dash > 0 && style_dash_period(&local) > 0.0;
	for (guint ci = 0; ci < path->n_contours; ci++) {
		const DtkPathContour *c = &path->contours[ci];
		GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
		dtk_path_flatten_contour(c, 0.15, pts);
		clean_points(pts);
		gboolean closed = c->closed;
		if (closed && pts->len >= 2) {
			graphene_point_t first = g_array_index(pts, graphene_point_t, 0);
			graphene_point_t last = g_array_index(pts, graphene_point_t, pts->len - 1);
			if (rpt_near(&first, &last))
				g_array_set_size(pts, pts->len - 1);
		}
		if (pts->len == 0) {
			g_array_free(pts, TRUE);
			continue;
		}
		if (pts->len == 1) {
			if (c->zero_length || closed) {
				graphene_point_t p = g_array_index(pts, graphene_point_t, 0);
				add_zero_length_dot(el, p, width * 0.5, st->line_cap);
			}
			g_array_free(pts, TRUE);
			continue;
		}
		graphene_point_t *p = (graphene_point_t *)pts->data;
		guint n = pts->len;
		guint n_edges = closed ? n : n - 1;
		double *prefix = g_new0(double, n + 1);
		for (guint i = 0; i < n_edges; i++) {
			graphene_point_t a = p[i], b = p[(i + 1) % n];
			double l = hypot((double)b.x - a.x, (double)b.y - a.y);
			if (!isfinite(l)) l = 0.0;
			prefix[i + 1] = prefix[i] + l;
		}
		double total = prefix[n_edges];
		if (total <= 1e-9) {
			if (c->zero_length || closed)
				add_zero_length_dot(el, p[0], width * 0.5, st->line_cap);
			g_free(prefix);
			g_array_free(pts, TRUE);
			continue;
		}
		if (dashing)
			outline_dashed(el, p, n, prefix, total, closed, &local);
		else
			outline_polyline(el, p, n, closed, &local);
		g_free(prefix);
		g_array_free(pts, TRUE);
	}
	(void)ctx;
}

/* Transform outline edges in-place from local to device. */
static void transform_edges(REdgeList *el, const DtkSvgMatrix *m)
{
	for (guint i = 0; i < el->n; i++) {
		double x0, y0, x1, y1;
		dtk_svg_matrix_apply(m, el->edges[i].x0, el->edges[i].y0, &x0, &y0);
		dtk_svg_matrix_apply(m, el->edges[i].x1, el->edges[i].y1, &x1, &y1);
		el->edges[i] = (REdge){ x0, y0, x1, y1 };
	}
}

static void rasterize_path_stroke(RenderCtx *ctx, GskPath *path, const SvgStyle *st,
				  double width, PaintSource *ps, const DtkSvgMatrix *ctm,
				  const DtkSvgMatrix *inv_ctm, double opacity)
{
	if (!ctx || !path || !ps || ps->kind == PS_NONE || !(width > 0.0))
		return;
	REdgeList el = { 0 };
	build_stroke_outline(ctx, path, st, width, &el);
	if (el.n == 0) {
		edge_list_free(&el);
		return;
	}
	transform_edges(&el, ctm);
	rasterize_edges(ctx, &el, GSK_FILL_RULE_WINDING, ps, inv_ctm, opacity);
	edge_list_free(&el);
}

/* ------------------------------------------------------------------ */
/* Render errors (deduplicated per render)                             */
/* ------------------------------------------------------------------ */

static void report_render_error(RenderCtx *ctx, const char *key, SvgElement *el,
				GtkSvgError code, const char *attribute, const char *msg)
{
	if (!ctx || !ctx->doc || !ctx->doc->svg)
		return;
	if (ctx->reported) {
		if (g_hash_table_contains(ctx->reported, key))
			return;
		g_hash_table_insert(ctx->reported, g_strdup(key), GINT_TO_POINTER(1));
	}
	GError *err = dtk_svg_error_new(ctx->doc->svg, code, el ? el->tag : "svg", attribute,
					"svg", NULL, NULL, "%s", msg);
	if (err)
		g_error_free(err);
}

/* ------------------------------------------------------------------ */
/* Pattern paint preparation                                           */
/* ------------------------------------------------------------------ */

static double pattern_length_value(const char *s, double def, gboolean bbox, double ref)
{
	if (!s || !*s)
		return def;
	while (*s && g_ascii_isspace(*s))
		s++;
	char *end = NULL;
	double v = g_ascii_strtod(s, &end);
	if (end == s || !isfinite(v))
		return def;
	while (*end && g_ascii_isspace(*end))
		end++;
	if (*end == '%')
		return bbox ? v / 100.0 : v * ref / 100.0;
	return v;
}

static gboolean prepare_pattern_paint(RenderCtx *ctx, SvgElement *pat, SvgElement *shape_el,
				      const SvgStyle *shape_style, const DtkSvgMatrix *ctm,
				      const graphene_rect_t *bbox, double paint_alpha,
				      PaintSource *ps)
{
	if (ctx->pattern_depth >= 3)
		return FALSE;
	SvgElement *visited[16];
	int nv = 0;
	const char *x_s = chain_attr(pat, "x", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *y_s = chain_attr(pat, "y", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *w_s = chain_attr(pat, "width", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *h_s = chain_attr(pat, "height", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *units = chain_attr(pat, "patternUnits", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *cunits = chain_attr(pat, "patternContentUnits", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *vb_s = chain_attr(pat, "viewBox", visited, &nv, 16);
	memset(visited, 0, sizeof(visited)); nv = 0;
	const char *pt_s = chain_attr(pat, "patternTransform", visited, &nv, 16);
	gboolean bbox_units = !units || strcmp(units, "userSpaceOnUse") != 0;
	gboolean content_bbox = cunits && !strcmp(cunits, "objectBoundingBox");
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	float bx = 0, by = 0, bw = 1, bh = 1;
	if (bbox) {
		bx = bbox->origin.x; by = bbox->origin.y;
		bw = bbox->size.width; bh = bbox->size.height;
	}
	if (!(fabs(bw) > 1e-9)) bw = 1e-6f;
	if (!(fabs(bh) > 1e-9)) bh = 1e-6f;
	double xv = pattern_length_value(x_s, 0.0, bbox_units, vw);
	double yv = pattern_length_value(y_s, 0.0, bbox_units, vh);
	double wv = pattern_length_value(w_s, 0.0, bbox_units, vw);
	double hv = pattern_length_value(h_s, 0.0, bbox_units, vh);
	double tx, ty, tw, th;
	if (bbox_units) {
		tx = bx + xv * bw;
		ty = by + yv * bh;
		tw = wv * bw;
		th = hv * bh;
	} else {
		tx = xv; ty = yv; tw = wv; th = hv;
	}
	if (!(tw > 0.0) || !(th > 0.0) || !isfinite(tw) || !isfinite(th))
		return FALSE;
	DtkSvgMatrix pt = { 1, 0, 0, 1, 0, 0 };
	if (pt_s) {
		if (!svg_parse_transform(pt_s, &pt))
			pt = (DtkSvgMatrix){ 1, 0, 0, 1, 0, 0 };
	}
	DtkSvgMatrix inv_pt;
	if (!dtk_svg_matrix_invert(&pt, &inv_pt))
		return FALSE;
	double scale = dtk_svg_matrix_scale_factor(ctm);
	if (!(scale > 0.0) || !isfinite(scale))
		scale = 1.0;
	int pxw = (int)ceil(tw * scale);
	int pxh = (int)ceil(th * scale);
	if (pxw < 1) pxw = 1;
	if (pxh < 1) pxh = 1;
	if (pxw > SVG_PATTERN_MAX_TILE || pxh > SVG_PATTERN_MAX_TILE) {
		double shrink = fmin((double)SVG_PATTERN_MAX_TILE / (double)pxw,
				     (double)SVG_PATTERN_MAX_TILE / (double)pxh);
		pxw = (int)ceil(pxw * shrink);
		pxh = (int)ceil(pxh * shrink);
		if (pxw < 1) pxw = 1;
		if (pxh < 1) pxh = 1;
	}
	DtkPaintSurface *tile = dtk_paint_surface_new(pxw, pxh, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(tile, 0);
	/* map pattern content user coordinates to tile surface pixels */
	DtkSvgMatrix m_content = { 1, 0, 0, 1, 0, 0 };
	if (vb_s) {
		double vbx = 0, vby = 0, vbw = 0, vbh = 0;
		svg_parse_viewbox(vb_s, &vbx, &vby, &vbw, &vbh);
		if (vbw > 0 && vbh > 0) {
			DtkSvgMatrix sc = dtk_svg_matrix_scale((double)pxw / vbw, (double)pxh / vbh);
			DtkSvgMatrix tr = dtk_svg_matrix_translate(-vbx, -vby);
			m_content = dtk_svg_matrix_multiply(&sc, &tr);
		} else {
			DtkSvgMatrix sc = dtk_svg_matrix_scale((double)pxw / tw, (double)pxh / th);
			DtkSvgMatrix tr = dtk_svg_matrix_translate(-tx, -ty);
			m_content = dtk_svg_matrix_multiply(&sc, &tr);
		}
	} else if (content_bbox) {
		m_content = dtk_svg_matrix_scale((double)pxw, (double)pxh);
	} else {
		DtkSvgMatrix sc = dtk_svg_matrix_scale((double)pxw / tw, (double)pxh / th);
		DtkSvgMatrix tr = dtk_svg_matrix_translate(-tx, -ty);
		m_content = dtk_svg_matrix_multiply(&sc, &tr);
	}
	RenderCtx subctx = *ctx;
	subctx.surface = tile;
	subctx.clip = NULL;
	subctx.depth = ctx->depth + 1;
	subctx.pattern_depth = ctx->pattern_depth + 1;
	subctx.use_depth = 0;
	/* Pattern content may be inherited through href from another pattern. */
	SvgElement *content_src = pat;
	SvgElement *seen_nodes[16];
	int n_seen = 0;
	while (content_src && content_src->children->len == 0 && n_seen < 16) {
		gboolean seen = FALSE;
		for (int i = 0; i < n_seen; i++) {
			if (seen_nodes[i] == content_src) { seen = TRUE; break; }
		}
		if (seen)
			break;
		seen_nodes[n_seen++] = content_src;
		const char *href = svg_element_get_attr(content_src, "href");
		if (!href || !*href)
			break;
		if (*href == '#')
			href++;
		content_src = svg_document_lookup_id(ctx->doc, href);
		if (content_src && content_src->kind != SVG_EL_PATTERN)
			break;
	}
	if (!content_src)
		content_src = pat;
	SvgStyle pstyle;
	compute_render_style(ctx, content_src, shape_style, &pstyle);
	for (guint i = 0; i < content_src->children->len; i++) {
		SvgElement *ch = g_ptr_array_index(content_src->children, i);
		render_element(&subctx, ch, &m_content, &pstyle, TRUE, subctx.depth);
	}
	svg_style_clear(&pstyle);
	ps->kind = PS_PATTERN;
	ps->tile_surface = tile;
	ps->tile_px_w = (guint)pxw;
	ps->tile_px_h = (guint)pxh;
	ps->tile_x = tx;
	ps->tile_y = ty;
	ps->tile_w = tw;
	ps->tile_h = th;
	ps->inv_local_to_pattern = inv_pt;
	ps->extra_alpha = paint_alpha;
	(void)shape_el;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Paint source from SVG paint                                         */
/* ------------------------------------------------------------------ */

/* Resolve a paint (fill/stroke) into a PaintSource. local_bbox is the shape
 * bounding box in element-local coordinates. */
static void prepare_paint(RenderCtx *ctx, SvgElement *el, const SvgStyle *style,
			  const SvgPaint *paint, const DtkSvgMatrix *ctm,
			  const graphene_rect_t *local_bbox, double alpha, PaintSource *ps)
{
	memset(ps, 0, sizeof(*ps));
	ps->kind = PS_NONE;
	if (!paint || paint->kind == SVG_PAINT_NONE || alpha <= 0.0)
		return;
	if (paint->kind == SVG_PAINT_URL) {
		SvgElement *target = paint->url ? svg_document_lookup_id(ctx->doc, paint->url) : NULL;
		gboolean ok = FALSE;
		if (!target) {
			if (paint->has_fallback) {
				ps->kind = PS_SOLID;
				ps->solid = paint->fallback;
				ps->extra_alpha = alpha;
				return;
			}
			char *key = g_strdup_printf("ref:%p:%s", (void *)el, paint->url ? paint->url : "");
			char *msg = g_strdup_printf("Reference '#%s' does not resolve",
						    paint->url ? paint->url : "");
			report_render_error(ctx, key, el, GTK_SVG_ERROR_INVALID_REFERENCE,
					    "fill", msg);
			g_free(msg);
			g_free(key);
			return;
		}
		if (target->kind == SVG_EL_LINEAR_GRADIENT ||
		    target->kind == SVG_EL_RADIAL_GRADIENT) {
			ok = prepare_gradient_paint(ctx, target, style, ctm, local_bbox, alpha, ps);
		} else if (target->kind == SVG_EL_PATTERN) {
			ok = prepare_pattern_paint(ctx, target, el, style, ctm, local_bbox, alpha, ps);
		} else {
			char *msg = g_strdup_printf("Reference '#%s' is not a paint server",
						    paint->url ? paint->url : "");
			char *key = g_strdup_printf("refkind:%p:%s", (void *)el, paint->url ? paint->url : "");
			report_render_error(ctx, key, el, GTK_SVG_ERROR_INVALID_REFERENCE,
					    "fill", msg);
			g_free(key);
			g_free(msg);
		}
		if (!ok) {
			paint_source_clear(ps);
			if (paint->has_fallback) {
				ps->kind = PS_SOLID;
				ps->solid = paint->fallback;
				ps->extra_alpha = alpha;
			}
		}
		return;
	}
	gboolean visible = FALSE;
	GdkRGBA c = svg_resolve_color_paint(paint, style, ctx->palette, ctx->n_palette, &visible);
	if (!visible || c.alpha <= 0.0f)
		return;
	ps->kind = PS_SOLID;
	ps->solid = c;
	ps->extra_alpha = alpha;
}

/* ------------------------------------------------------------------ */
/* Images                                                              */
/* ------------------------------------------------------------------ */

static DtkPaintSurface *load_image_surface(RenderCtx *ctx, SvgElement *el, const char *href)
{
	if (!ctx || !href || !*href)
		return NULL;
	DtkPaintSurface *cached = ctx->image_cache ? g_hash_table_lookup(ctx->image_cache, href) : NULL;
	if (cached)
		return cached;
	guint8 *data = NULL;
	gsize len = 0;
	gboolean owned = FALSE;
	if (!strncmp(href, "data:", 5)) {
		const char *comma = strchr(href, ',');
		if (!comma)
			return NULL;
		const char *meta = href + 5;
		gboolean is_base64 = FALSE;
		for (const char *q = meta; q + 7 <= comma; q++) {
			if (!strncmp(q, ";base64", 7)) {
				is_base64 = TRUE;
				break;
			}
		}
		if (comma - meta > 64)
			return NULL;
		if (is_base64) {
			data = g_base64_decode(comma + 1, &len);
			owned = TRUE;
		} else {
			/* Percent-encoded inline data URI: decode %XX minimally. */
			GString *dec = g_string_new(NULL);
			const char *p = comma + 1;
			while (*p) {
				if (*p == '%' && g_ascii_isxdigit(p[1]) && g_ascii_isxdigit(p[2])) {
					int hi = g_ascii_xdigit_value(p[1]);
					int lo = g_ascii_xdigit_value(p[2]);
					g_string_append_c(dec, (char)((hi << 4) | lo));
					p += 3;
				} else {
					g_string_append_c(dec, *p++);
				}
			}
			len = dec->len;
			data = (guint8 *)g_string_free(dec, FALSE);
			owned = TRUE;
		}
	} else {
		if (!(ctx->doc->features & GTK_SVG_EXTERNAL_RESOURCES)) {
			char *key = g_strdup_printf("extres:%s", href);
			report_render_error(ctx, key, el, GTK_SVG_ERROR_FEATURE_DISABLED,
					    "href", "External SVG resources are disabled");
			g_free(key);
			return NULL;
		}
		if (g_str_has_prefix(href, "resource://")) {
			const char *path = href + strlen("resource://");
			if (*path != '/') {
				char *tmp = g_strconcat("/", path, NULL);
				GBytes *b = g_resources_lookup_data(tmp, 0, NULL);
				g_free(tmp);
				if (b) {
					gsize sz = 0;
					const guint8 *ptr = g_bytes_get_data(b, &sz);
					data = g_memdup2(ptr, sz);
					len = sz;
					owned = TRUE;
					g_bytes_unref(b);
				}
			}
		} else {
			const char *path = href;
			if (g_str_has_prefix(path, "file://"))
				path += strlen("file://");
			char *contents = NULL;
			gsize sz = 0;
			if (g_file_get_contents(path, &contents, &sz, NULL)) {
				data = (guint8 *)contents;
				len = sz;
				owned = TRUE;
			}
		}
	}
	if (!data || len == 0) {
		if (owned)
			g_free(data);
		char *key = g_strdup_printf("imgsrc:%s", href);
		report_render_error(ctx, key, el, GTK_SVG_ERROR_INVALID_REFERENCE,
				    "href", "Image could not be loaded");
		g_free(key);
		return NULL;
	}
	if (len > 16u * 1024u * 1024u) {
		if (owned)
			g_free(data);
		char *key = g_strdup_printf("imgsize:%s", href);
		report_render_error(ctx, key, el, GTK_SVG_ERROR_LIMITS_EXCEEDED,
				    "href", "Embedded image is too large");
		g_free(key);
		return NULL;
	}
	GError *err = NULL;
	DtkPaintSurface *surface = dtk_paint_surface_decode_png(data, len, &err);
	if (owned)
		g_free(data);
	if (!surface) {
		char *key = g_strdup_printf("imgdec:%s", href);
		char *msg = g_strdup_printf("Could not decode image: %s",
					    err && err->message ? err->message : "unknown");
		report_render_error(ctx, key, el, GTK_SVG_ERROR_FAILED_RENDERING,
				    "href", msg);
		g_free(msg);
		g_free(key);
		if (err)
			g_error_free(err);
		return NULL;
	}
	if (surface->width > 4096 || surface->height > 4096) {
		dtk_paint_surface_free(surface);
		char *key = g_strdup_printf("imgdim:%s", href);
		report_render_error(ctx, key, el, GTK_SVG_ERROR_LIMITS_EXCEEDED,
				    "href", "Embedded image dimensions exceed limits");
		g_free(key);
		return NULL;
	}
	if (ctx->image_cache)
		g_hash_table_insert(ctx->image_cache, g_strdup(href), surface);
	return surface;
}

/* ------------------------------------------------------------------ */
/* Text rendering                                                      */
/* ------------------------------------------------------------------ */

static void collapse_text(const char *in, GString *out)
{
	if (!in)
		return;
	gboolean started = FALSE;
	gboolean space_pending = FALSE;
	for (const char *p = in; *p; p++) {
		guchar c = (guchar)*p;
		if (c == '\t' || c == '\n' || c == '\r' || c == ' ') {
			if (started)
				space_pending = TRUE;
			continue;
		}
		if (space_pending) {
			g_string_append_c(out, ' ');
			space_pending = FALSE;
		}
		started = TRUE;
		g_string_append_c(out, (char)c);
	}
}

static GdkRGBA text_fill_color(RenderCtx *ctx, SvgStyle *style, gboolean *visible)
{
	*visible = FALSE;
	if (style->fill.kind == SVG_PAINT_URL) {
		SvgElement *target = style->fill.url ?
			svg_document_lookup_id(ctx->doc, style->fill.url) : NULL;
		if (target && (target->kind == SVG_EL_LINEAR_GRADIENT ||
			       target->kind == SVG_EL_RADIAL_GRADIENT)) {
			GradStop *stops = NULL;
			guint n = 0;
			if (parse_grad_stops(ctx, target, &stops, &n) && n > 0) {
				GdkRGBA c = stops[0].color;
				g_free(stops);
				*visible = c.alpha > 0.0f;
				return c;
			}
			g_free(stops);
		}
		if (style->fill.has_fallback) {
			*visible = TRUE;
			return style->fill.fallback;
		}
		return (GdkRGBA){ 0, 0, 0, 0 };
	}
	gboolean vis = FALSE;
	GdkRGBA c = svg_resolve_color_paint(&style->fill, style, ctx->palette,
					    ctx->n_palette, &vis);
	*visible = vis;
	return c;
}

static double draw_text_chunk(RenderCtx *ctx, const char *text, SvgStyle *style,
			      const DtkSvgMatrix *ctm, const DtkSvgMatrix *inv_ctm,
			      double x, double baseline_y, double opacity_mul)
{
	if (!text || !*text)
		return 0.0;
	int w = 0, ht = 0;
	dtk_text_measure_styled(style->font_size, style->font_weight, style->font_italic,
				style->font_monospace, text, -1, &w, &ht);
	if (w <= 0)
		return 0.0;
	gboolean has_fill = FALSE;
	GdkRGBA fg = text_fill_color(ctx, style, &has_fill);
	if (!has_fill || fg.alpha <= 0.0f)
		return (double)w;
	float alpha = fg.alpha * (float)style->fill_opacity * (float)opacity_mul;
	if (alpha <= 0.0f)
		return (double)w;
	DtkTextStyle dst = {
		.font_size = style->font_size,
		.font_weight = style->font_weight,
		.font_italic = style->font_italic,
		.font_monospace = style->font_monospace,
	};
	const DtkFontFace *face = dtk_text_style_resolve_face(&dst);
	int ascent = face ? dtk_font_face_get_ascent(face) : style->font_size;
	int line_height = face ? dtk_font_face_get_line_height(face) : style->font_size;
	if (line_height <= 0)
		line_height = style->font_size;
	double top_y;
	switch (style->dominant_baseline) {
	case 1:
	case 2:
		top_y = baseline_y - line_height * 0.5;
		break;
	case 3:
	case 4:
		top_y = baseline_y;
		break;
	default:
		top_y = baseline_y - ascent;
		break;
	}
	double scale = dtk_svg_matrix_scale_factor(ctm);
	scale = scale < 1.0 ? 1.0 : (scale > 4.0 ? 4.0 : scale);
	int scale_i = (int)lrint(scale);
	if (scale_i < 1) scale_i = 1;
	if (scale_i > 4) scale_i = 4;
	int sw = 0, sh = 0;
	dtk_text_measure_styled(style->font_size * scale_i, style->font_weight,
				style->font_italic, style->font_monospace, text, -1, &sw, &sh);
	if (sw < 1) sw = 1;
	if (sh < 1) sh = 1;
	int tw = sw + 2, th = sh + 2;
	if (tw > 4096 || th > 4096 || (gint64)tw * th > 4 * 1024 * 1024)
		return (double)w;
	DtkPaintSurface *surf = dtk_paint_surface_new(tw, th, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(surf, 0);
	DtkTextStyle scaled = {
		.font_size = style->font_size * scale_i,
		.font_weight = style->font_weight,
		.font_italic = style->font_italic,
		.font_monospace = style->font_monospace,
	};
	const DtkFontFace *sface = dtk_text_style_resolve_face(&scaled);
	DtkPaintCanvas canvas;
	dtk_canvas_init(&canvas, surf);
	gboolean synth = sface ? dtk_font_face_get_synthetic_italic(sface) : FALSE;
	GdkRGBA c2 = { fg.red, fg.green, fg.blue, 1.0f };
	guint32 argb = dtk_rgba_to_argb_with_alpha(&c2, alpha);
	dtk_canvas_draw_text_face(&canvas, text, 0.0f, 0.0f, argb, &scaled, sface);
	(void)synth;
	/* Device-space bounds of the local text rectangle */
	double dx0, dy0, dx1, dy1;
	dtk_svg_matrix_bounds(ctm, x, top_y, (double)w, (double)ht, &dx0, &dy0, &dx1, &dy1);
	int px0 = (int)floor(dx0) - 1, py0 = (int)floor(dy0) - 1;
	int px1 = (int)ceil(dx1) + 1, py1 = (int)ceil(dy1) + 1;
	if (px0 < 0) px0 = 0;
	if (py0 < 0) py0 = 0;
	if (px1 > ctx->surface->width) px1 = ctx->surface->width;
	if (py1 > ctx->surface->height) py1 = ctx->surface->height;
	for (int py = py0; py < py1; py++) {
		for (int px = px0; px < px1; px++) {
			double lx, ly;
			dtk_svg_matrix_apply(inv_ctm, px + 0.5, py + 0.5, &lx, &ly);
			double u = (lx - x) * (double)scale_i;
			double v = (ly - top_y) * (double)scale_i;
			if (u < 0.0 || v < 0.0 || u >= (double)tw - 1.0 || v >= (double)th - 1.0)
				continue;
			int sx = (int)u, sy = (int)v;
			/* bilinear sample premultiplied source */
			double fx = u - sx, fy = v - sy;
			int sx1 = sx + 1 < tw ? sx + 1 : sx;
			int sy1 = sy + 1 < th ? sy + 1 : sy;
			const guint32 *r0 = (const guint32 *)(const void *)(surf->pixels + (gsize)sy * surf->stride);
			const guint32 *r1 = (const guint32 *)(const void *)(surf->pixels + (gsize)sy1 * surf->stride);
			guint32 p00 = r0[sx], p10 = r0[sx1], p01 = r1[sx], p11 = r1[sx1];
			float w00 = (float)((1.0 - fx) * (1.0 - fy));
			float w10 = (float)(fx * (1.0 - fy));
			float w01 = (float)((1.0 - fx) * fy);
			float w11 = (float)(fx * fy);
			float sa = (((p00 >> 24) & 0xff) * w00 + ((p10 >> 24) & 0xff) * w10 +
				    ((p01 >> 24) & 0xff) * w01 + ((p11 >> 24) & 0xff) * w11) / 255.0f;
			float sr = (((p00 >> 16) & 0xff) * w00 + ((p10 >> 16) & 0xff) * w10 +
				    ((p01 >> 16) & 0xff) * w01 + ((p11 >> 16) & 0xff) * w11) / 255.0f;
			float sg = (((p00 >> 8) & 0xff) * w00 + ((p10 >> 8) & 0xff) * w10 +
				    ((p01 >> 8) & 0xff) * w01 + ((p11 >> 8) & 0xff) * w11) / 255.0f;
			float sb = ((p00 & 0xff) * w00 + (p10 & 0xff) * w10 +
				    (p01 & 0xff) * w01 + (p11 & 0xff) * w11) / 255.0f;
			if (sa <= 0.0f && sr <= 0.0f && sg <= 0.0f && sb <= 0.0f)
				continue;
			blend_ctx_premul(ctx, px, py, sr, sg, sb, sa, 1.0f);
		}
	}
	dtk_paint_surface_free(surf);
	return (double)w;
}

static double render_text_own(RenderCtx *ctx, SvgElement *el, SvgStyle *st,
			      const DtkSvgMatrix *ctm, const DtkSvgMatrix *inv_ctm,
			      double inherited_x, double inherited_y, gboolean have_inherited,
			      double opacity_mul, int depth)
{
	if (!el || !st || depth > 16)
		return inherited_x;
	gboolean extensions = (ctx->doc->features & GTK_SVG_EXTENSIONS) != 0;
	if (el->has_gpa_states && extensions &&
	    !(el->gpa_states & state_bit(ctx->params.state)))
		return inherited_x;
	if (st->display_none || st->visibility != 0)
		return inherited_x;
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double x = have_inherited ? inherited_x : 0.0;
	double y = have_inherited ? inherited_y : 0.0;
	const char *xs = effective_attr(ctx, el, "x");
	const char *ys = effective_attr(ctx, el, "y");
	if (xs) {
		double val;
		if (svg_parse_length(xs, vw, st->font_size, &val))
			x = val;
	}
	if (ys) {
		double val;
		if (svg_parse_length(ys, vh, st->font_size, &val))
			y = val;
	}
	const char *dxs = effective_attr(ctx, el, "dx");
	const char *dys = effective_attr(ctx, el, "dy");
	if (dxs) {
		double v;
		if (svg_parse_length(dxs, vw, st->font_size, &v))
			x += v;
	}
	if (dys) {
		double v;
		if (svg_parse_length(dys, vh, st->font_size, &v))
			y += v;
	}
	double alpha = opacity_mul * st->opacity;
	double cur_x = x;
	if (el->text && *el->text) {
		GString *norm = g_string_new(NULL);
		collapse_text(el->text, norm);
		if (norm->len > 0) {
			int w = 0, h = 0;
			dtk_text_measure_styled(st->font_size, st->font_weight, st->font_italic,
						st->font_monospace, norm->str, -1, &w, &h);
			double anchor_x = cur_x;
			if (st->text_anchor == 1)
				anchor_x -= w / 2.0;
			else if (st->text_anchor == 2)
				anchor_x -= w;
			draw_text_chunk(ctx, norm->str, st, ctm, inv_ctm, anchor_x, y, alpha);
			cur_x += w;
		}
		g_string_free(norm, TRUE);
	}
	for (guint i = 0; i < el->children->len; i++) {
		SvgElement *ch = g_ptr_array_index(el->children, i);
		if (ch->kind != SVG_EL_TSPAN)
			continue;
		SvgStyle child_style;
		compute_render_style(ctx, ch, st, &child_style);
		cur_x = render_text_own(ctx, ch, &child_style, ctm, inv_ctm, cur_x, y, TRUE,
					alpha, depth + 1);
		svg_style_clear(&child_style);
	}
	return cur_x;
}

/* ------------------------------------------------------------------ */
/* Image rendering                                                     */
/* ------------------------------------------------------------------ */

static void draw_image_element(RenderCtx *ctx, SvgElement *el, SvgStyle *style,
			       const DtkSvgMatrix *ctm, double opacity_mul)
{
	const char *href = effective_attr(ctx, el, "href");
	if (!href)
		return;
	DtkPaintSurface *img = load_image_surface(ctx, el, href);
	if (!img || img->width <= 0 || img->height <= 0)
		return;
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double x = 0, y = 0, w = img->width, h = img->height;
	const char *xs = effective_attr(ctx, el, "x");
	const char *ys = effective_attr(ctx, el, "y");
	const char *ws = effective_attr(ctx, el, "width");
	const char *hs = effective_attr(ctx, el, "height");
	if (xs) svg_parse_length(xs, vw, style->font_size, &x);
	if (ys) svg_parse_length(ys, vh, style->font_size, &y);
	if (ws) { double v = 0; if (svg_parse_length(ws, vw, style->font_size, &v)) w = v; }
	if (hs) { double v = 0; if (svg_parse_length(hs, vh, style->font_size, &v)) h = v; }
	if (!(w > 0.0) || !(h > 0.0))
		return;
	int par = 5;
	const char *par_s = effective_attr(ctx, el, "preserveAspectRatio");
	if (par_s)
		svg_parse_preserve_aspect_ratio(par_s, &par);
	double sw = img->width, sh = img->height;
	double sx = w / sw, sy = h / sh;
	double tx = x, ty = y;
	if ((par & 15) == 0) {
		/* none: non-uniform */
	} else {
		double s = (par & 16) ? fmax(sx, sy) : fmin(sx, sy);
		sx = sy = s;
		int align = par & 15;
		int xa = (align - 1) % 3; /* 0 left 1 mid 2 right */
		int ya = (align - 1) / 3; /* 0 top 1 mid 2 bottom */
		double extra_x = w - sw * s, extra_y = h - sh * s;
		tx = x + (xa == 0 ? 0.0 : xa == 1 ? extra_x * 0.5 : extra_x);
		ty = y + (ya == 0 ? 0.0 : ya == 1 ? extra_y * 0.5 : extra_y);
	}
	DtkSvgMatrix m_scale = dtk_svg_matrix_scale(sx, sy);
	DtkSvgMatrix m_tr = dtk_svg_matrix_translate(tx, ty);
	DtkSvgMatrix m_img = dtk_svg_matrix_multiply(&m_tr, &m_scale);
	DtkSvgMatrix full = dtk_svg_matrix_multiply(ctm, &m_img);
	DtkSvgMatrix inv_full;
	if (!dtk_svg_matrix_invert(&full, &inv_full))
		return;
	double bx0, by0, bx1, by1;
	dtk_svg_matrix_bounds(&full, 0, 0, sw, sh, &bx0, &by0, &bx1, &by1);
	int px0 = (int)floor(bx0), py0 = (int)floor(by0);
	int px1 = (int)ceil(bx1), py1 = (int)ceil(by1);
	if (px0 < 0) px0 = 0;
	if (py0 < 0) py0 = 0;
	if (px1 > ctx->surface->width) px1 = ctx->surface->width;
	if (py1 > ctx->surface->height) py1 = ctx->surface->height;
	float alpha = (float)(style->opacity * opacity_mul);
	if (alpha <= 0.0f)
		return;
	for (int py = py0; py < py1; py++) {
		for (int px = px0; px < px1; px++) {
			double ix, iy;
			dtk_svg_matrix_apply(&inv_full, px + 0.5, py + 0.5, &ix, &iy);
			if (ix < 0.0 || iy < 0.0 || ix >= sw || iy >= sh)
				continue;
			/* bilinear sample */
			double fx = ix - 0.5, fy = iy - 0.5;
			int x0 = (int)floor(fx), y0 = (int)floor(fy);
			double ax = fx - x0, ay = fy - y0;
			int x1 = x0 + 1, y1 = y0 + 1;
			if (x0 < 0) { x0 = 0; ax = 0; }
			if (y0 < 0) { y0 = 0; ay = 0; }
			if (x1 >= img->width) x1 = img->width - 1;
			if (y1 >= img->height) y1 = img->height - 1;
			const guint32 *row0 = (const guint32 *)(const void *)(img->pixels + (gsize)y0 * img->stride);
			const guint32 *row1 = (const guint32 *)(const void *)(img->pixels + (gsize)y1 * img->stride);
			guint32 p00 = row0[x0], p10 = row0[x1], p01 = row1[x0], p11 = row1[x1];
			double w00 = (1.0 - ax) * (1.0 - ay), w10 = ax * (1.0 - ay);
			double w01 = (1.0 - ax) * ay, w11 = ax * ay;
			float a = (float)((((p00 >> 24) & 0xff) * w00 + ((p10 >> 24) & 0xff) * w10 +
					   ((p01 >> 24) & 0xff) * w01 + ((p11 >> 24) & 0xff) * w11) / 255.0);
			float r = (float)((((p00 >> 16) & 0xff) * w00 + ((p10 >> 16) & 0xff) * w10 +
					   ((p01 >> 16) & 0xff) * w01 + ((p11 >> 16) & 0xff) * w11) / 255.0);
			float g = (float)((((p00 >> 8) & 0xff) * w00 + ((p10 >> 8) & 0xff) * w10 +
					   ((p01 >> 8) & 0xff) * w01 + ((p11 >> 8) & 0xff) * w11) / 255.0);
			float b = (float)((((p00 & 0xff) * w00) + ((p10 & 0xff) * w10) +
					   ((p01 & 0xff) * w01) + ((p11 & 0xff) * w11)) / 255.0);
			if (a <= 0.0f)
				continue;
			blend_ctx_premul(ctx, px, py, r * alpha, g * alpha, b * alpha, a * alpha, 1.0f);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Animation evaluation                                                */
/* ------------------------------------------------------------------ */

static const char *default_base_value(const char *attr)
{
	if (!attr)
		return "0";
	if (!strcmp(attr, "opacity") || !strcmp(attr, "fill-opacity") ||
	    !strcmp(attr, "stroke-opacity") || !strcmp(attr, "stop-opacity"))
		return "1";
	if (!strcmp(attr, "stroke-width"))
		return "1";
	if (!strcmp(attr, "font-size"))
		return "16";
	if (!strcmp(attr, "fill") || !strcmp(attr, "stroke") || !strcmp(attr, "color") ||
	    !strcmp(attr, "stop-color"))
		return "black";
	return "0";
}

static gboolean attr_is_color(const char *attr)
{
	return attr && (!strcmp(attr, "fill") || !strcmp(attr, "stroke") ||
			!strcmp(attr, "color") || !strcmp(attr, "stop-color") ||
			!strcmp(attr, "flood-color") || !strcmp(attr, "lighting-color"));
}

static gboolean attr_is_numeric(const char *attr)
{
	static const char *const names[] = {
		"x", "y", "x1", "y1", "x2", "y2", "cx", "cy", "r", "rx", "ry",
		"width", "height", "dx", "dy", "opacity", "fill-opacity",
		"stroke-opacity", "stop-opacity", "stroke-width", "stroke-dashoffset",
		"stroke-miterlimit", "font-size", "offset", "pathLength", "fr",
		"rotate", "startOffset",
	};
	for (gsize i = 0; i < G_N_ELEMENTS(names); i++) {
		if (!strcmp(attr, names[i]))
			return TRUE;
	}
	return FALSE;
}

static gboolean parse_numeric_with_suffix(const char *s, double *val, char *suffix, gsize suffix_size)
{
	if (!s)
		return FALSE;
	while (*s && g_ascii_isspace(*s))
		s++;
	char *end = NULL;
	double v = g_ascii_strtod(s, &end);
	if (end == s || !isfinite(v))
		return FALSE;
	while (*end && g_ascii_isspace(*end))
		end++;
	if (suffix && suffix_size > 0) {
		g_strlcpy(suffix, end, suffix_size);
		g_strstrip(suffix);
	}
	*val = v;
	return TRUE;
}

static char *format_rgba(const GdkRGBA *c)
{
	return g_strdup_printf("rgba(%d,%d,%d,%.5f)",
			       (int)lrint(clamp01(c->red) * 255.0f),
			       (int)lrint(clamp01(c->green) * 255.0f),
			       (int)lrint(clamp01(c->blue) * 255.0f),
			       clamp01(c->alpha));
}

static double cubic_bezier_axis(double u, double p1, double p2)
{
	double v = 1.0 - u;
	return 3.0 * v * v * u * p1 + 3.0 * v * u * u * p2 + u * u * u;
}

static double ease_spline(double x1, double y1, double x2, double y2, double t)
{
	if (t <= 0.0) return 0.0;
	if (t >= 1.0) return 1.0;
	double lo = 0.0, hi = 1.0, u = t;
	for (int i = 0; i < 24; i++) {
		u = 0.5 * (lo + hi);
		double x = cubic_bezier_axis(u, x1, x2);
		if (x < t)
			lo = u;
		else
			hi = u;
	}
	return cubic_bezier_axis(u, y1, y2);
}

static double apply_segment_spline(const char *splines, guint seg, double t)
{
	if (!splines || !*splines)
		return t;
	const char *p = splines;
	for (guint i = 0; i < seg; i++) {
		const char *semi = strchr(p, ';');
		if (!semi)
			return t;
		p = semi + 1;
	}
	double v[4];
	int n = 0;
	while (*p && *p != ';' && n < 4) {
		while (*p && (g_ascii_isspace(*p) || *p == ','))
			p++;
		char *end = NULL;
		double d = g_ascii_strtod(p, &end);
		if (end == p)
			break;
		v[n++] = d;
		p = end;
	}
	if (n != 4)
		return t;
	return ease_spline(v[0], v[1], v[2], v[3], t);
}

static char *interpolate_simple_value(const char *attr, const char *A, const char *B, double f,
				      double extra_add)
{
	if (!A) A = "";
	if (!B) B = A;
	if (attr_is_color(attr)) {
		GdkRGBA ca, cb;
		gboolean cur_a = FALSE, cur_b = FALSE, none_a = FALSE, none_b = FALSE;
		int sym_a = -1, sym_b = -1;
		gboolean ok_a = svg_parse_color(A, &ca, &cur_a, &sym_a, &none_a);
		gboolean ok_b = svg_parse_color(B, &cb, &cur_b, &sym_b, &none_b);
		if (ok_a && ok_b && !cur_a && !cur_b && sym_a < 0 && sym_b < 0 &&
		    !none_a && !none_b) {
			GdkRGBA c = {
				(float)(ca.red + (cb.red - ca.red) * f),
				(float)(ca.green + (cb.green - ca.green) * f),
				(float)(ca.blue + (cb.blue - ca.blue) * f),
				(float)(ca.alpha + (cb.alpha - ca.alpha) * f),
			};
			return format_rgba(&c);
		}
		return g_strdup(f >= 1.0 ? B : (f < 0.5 ? A : B));
	}
	if (attr_is_numeric(attr)) {
		double va, vb;
		char sa[16] = { 0 }, sb[16] = { 0 };
		if (parse_numeric_with_suffix(A, &va, sa, sizeof(sa)) &&
		    parse_numeric_with_suffix(B, &vb, sb, sizeof(sb))) {
			double v = va + (vb - va) * f + extra_add;
			if (!strcmp(sa, sb) && *sa)
				return g_strdup_printf("%.7g%s", v, sa);
			return g_strdup_printf("%.7g", v);
		}
		return g_strdup(f >= 1.0 ? B : (f < 0.5 ? A : B));
	}
	return g_strdup(f >= 1.0 ? B : (f < 0.5 ? A : B));
}

/* Interpolate two transform strings with identical function structure by
 * lerping their numeric arguments. Falls back to discrete. */
static char *interpolate_transform_strings(const char *A, const char *B, double f)
{
	if (f <= 0.0)
		return g_strdup(A ? A : "");
	if (f >= 1.0)
		return g_strdup(B ? B : "");
	const char *pa = A ? A : "";
	const char *pb = B ? B : "";
	while (*pa && g_ascii_isspace(*pa)) pa++;
	while (*pb && g_ascii_isspace(*pb)) pb++;
	const char *na = pa, *nb = pb;
	while (*na && g_ascii_isalpha(*na)) na++;
	while (*nb && g_ascii_isalpha(*nb)) nb++;
	if (na == pa || nb == pb || (na - pa) != (nb - pb) || strncmp(pa, pb, (gsize)(na - pa)))
		return g_strdup(f < 0.5 ? A : B);
	char name[24];
	gsize nlen = (gsize)(na - pa);
	if (nlen >= sizeof(name))
		return g_strdup(f < 0.5 ? A : B);
	memcpy(name, pa, nlen);
	name[nlen] = '\0';
	double va[8], vb[8];
	guint ca = 0, cb = 0;
	if (!svg_parse_number_list(na, va, 8, &ca) || !svg_parse_number_list(nb, vb, 8, &cb) ||
	    ca != cb || ca == 0)
		return g_strdup(f < 0.5 ? A : B);
	GString *out = g_string_new(name);
	g_string_append_c(out, '(');
	for (guint i = 0; i < ca; i++) {
		if (i > 0)
			g_string_append_c(out, ' ');
		g_string_append_printf(out, "%.7g", va[i] + (vb[i] - va[i]) * f);
	}
	g_string_append_c(out, ')');
	return g_string_free(out, FALSE);
}

static void anim_frame_free_list(GPtrArray *frames, char **allocated, guint n_alloc)
{
	(void)frames;
	for (guint i = 0; i < n_alloc; i++)
		g_free(allocated[i]);
	g_free(allocated);
}

/* Build frame string list for an animation; returns count and frames pointer
 * array. Caller frees allocated strings via out_alloc/n_alloc. */
static guint anim_build_frames(SvgAnimation *a, GPtrArray *frames, char ***out_alloc)
{
	*out_alloc = NULL;
	if (a->n_values > 0) {
		for (guint i = 0; i < a->n_values; i++)
			g_ptr_array_add(frames, a->values[i]);
		return a->n_values;
	}
	char *alloc[2] = { NULL, NULL };
	guint n_alloc = 0;
	const char *from_s = a->from;
	const char *to_s = a->to;
	const char *base = default_base_value(a->attr_name);
	if (!from_s && !to_s && a->by) {
		from_s = base;
	}
	if (!from_s)
		from_s = to_s ? base : base;
	if (!to_s && a->by) {
		/* compute from + by */
		if (attr_is_numeric(a->attr_name)) {
			double vf = 0, vb = 0;
			char sf[16] = { 0 }, sb[16] = { 0 };
			if (parse_numeric_with_suffix(from_s, &vf, sf, sizeof(sf)) &&
			    parse_numeric_with_suffix(a->by, &vb, sb, sizeof(sb))) {
				alloc[1] = *sf ? g_strdup_printf("%.7g%s", vf + vb, sf)
					       : g_strdup_printf("%.7g", vf + vb);
				to_s = alloc[1];
			}
		} else if (attr_is_color(a->attr_name)) {
			GdkRGBA cf, cb;
			gboolean cur = FALSE, none = FALSE;
			int sym = -1;
			if (svg_parse_color(from_s, &cf, &cur, &sym, &none) &&
			    svg_parse_color(a->by, &cb, &cur, &sym, &none)) {
				GdkRGBA res = { cf.red + cb.red, cf.green + cb.green,
						cf.blue + cb.blue, cf.alpha + cb.alpha };
				alloc[1] = format_rgba(&res);
				to_s = alloc[1];
			}
		}
	}
	if (!to_s)
		to_s = from_s;
	alloc[0] = g_strdup(from_s);
	alloc[1] = alloc[1] ? alloc[1] : g_strdup(to_s);
	/* free first if overwritten? alloc[1] handled */
	g_ptr_array_add(frames, alloc[0]);
	g_ptr_array_add(frames, alloc[1]);
	n_alloc = 2;
	*out_alloc = g_new(char *, 2);
	(*out_alloc)[0] = alloc[0];
	(*out_alloc)[1] = alloc[1];
	(void)n_alloc;
	return 2;
}

static char *sample_anim_string(SvgAnimation *a, double frac, double cycle)
{
	if (a->kind == SVG_ANIM_SET) {
		if (a->n_values > 0 && a->values[0])
			return g_strdup(a->values[0]);
		if (a->to)
			return g_strdup(a->to);
		if (a->from)
			return g_strdup(a->from);
		return g_strdup("");
	}
	if (a->attr_name && !strcmp(a->attr_name, "transform") &&
	    a->kind != SVG_ANIM_ANIMATE_TRANSFORM) {
		GPtrArray *frames = g_ptr_array_new();
		char **alloc = NULL;
		guint n = anim_build_frames(a, frames, &alloc);
		char *res = NULL;
		if (n == 0) {
			res = g_strdup("");
		} else if (a->calc_mode == SVG_CALC_DISCRETE) {
			guint idx = a->n_key_times ? 0 : (guint)floor(frac * n);
			if (idx >= n) idx = n - 1;
			if (a->n_key_times) {
				for (guint i = 0; i < a->n_key_times && i < n; i++) {
					if (frac >= a->key_times[i])
						idx = i;
				}
			}
			res = g_strdup(g_ptr_array_index(frames, idx));
		} else {
			guint i = 0;
			double local = frac;
			if (a->n_key_times >= 2) {
				i = 0;
				for (guint k = 0; k + 1 < a->n_key_times && k + 1 < n; k++) {
					if (frac >= a->key_times[k] && frac <= a->key_times[k + 1]) {
						i = k;
						double span = a->key_times[k + 1] - a->key_times[k];
						local = span > 1e-12 ? (frac - a->key_times[k]) / span : 1.0;
						break;
					}
				}
			} else if (n > 1) {
				double sc = frac * (double)(n - 1);
				i = (guint)floor(sc);
				if (i >= n - 1) { i = n - 2; local = 1.0; }
				else local = sc - (double)i;
			} else {
				local = 0.0;
			}
			if (a->calc_mode == SVG_CALC_SPLINE && a->key_splines)
				local = apply_segment_spline(a->key_splines, i, local);
			const char *A = g_ptr_array_index(frames, i);
			const char *B = g_ptr_array_index(frames, i + 1 < n ? i + 1 : i);
			res = interpolate_transform_strings(A, B, local);
			if (a->accumulate && cycle >= 1.0 && n >= 2) {
				/* basic accumulate: append repeated transform is
				 * complex; treat last frame as accumulated */
				g_free(res);
				res = g_strdup(g_ptr_array_index(frames, n - 1));
			}
		}
		g_ptr_array_free(frames, TRUE);
		if (alloc)
			anim_frame_free_list(NULL, alloc, 2);
		return res;
	}
	GPtrArray *frames = g_ptr_array_new();
	char **alloc = NULL;
	guint n = anim_build_frames(a, frames, &alloc);
	char *res = NULL;
	if (n == 0) {
		res = g_strdup("");
	} else if (n == 1) {
		res = g_strdup(g_ptr_array_index(frames, 0));
	} else if (a->calc_mode == SVG_CALC_DISCRETE) {
		guint idx = (guint)floor(frac * n);
		if (idx >= n) idx = n - 1;
		if (a->n_key_times) {
			for (guint i = 0; i < a->n_key_times && i < n; i++) {
				if (frac >= a->key_times[i])
					idx = i;
			}
		}
		res = g_strdup(g_ptr_array_index(frames, idx));
	} else {
		guint i = 0;
		double local = frac;
		if (a->n_key_times >= 2) {
			for (guint k = 0; k + 1 < a->n_key_times && k + 1 < n; k++) {
				if (frac >= a->key_times[k] && frac <= a->key_times[k + 1]) {
					i = k;
					double span = a->key_times[k + 1] - a->key_times[k];
					local = span > 1e-12 ? (frac - a->key_times[k]) / span : 1.0;
					break;
				}
			}
		} else {
			double sc = frac * (double)(n - 1);
			i = (guint)floor(sc);
			if (i >= n - 1) { i = n - 2; local = 1.0; }
			else local = sc - (double)i;
		}
		if (a->calc_mode == SVG_CALC_SPLINE && a->key_splines)
			local = apply_segment_spline(a->key_splines, i, local);
		const char *A = g_ptr_array_index(frames, i);
		const char *B = g_ptr_array_index(frames, i + 1 < n ? i + 1 : i);
		res = interpolate_simple_value(a->attr_name, A, B, local, 0.0);
		if (a->accumulate && cycle >= 1.0 && attr_is_numeric(a->attr_name)) {
			double vfirst, vlast, vres;
			char sf[16] = { 0 }, sl[16] = { 0 }, sr[16] = { 0 };
			if (parse_numeric_with_suffix(g_ptr_array_index(frames, 0), &vfirst, sf, sizeof(sf)) &&
			    parse_numeric_with_suffix(g_ptr_array_index(frames, n - 1), &vlast, sl, sizeof(sl)) &&
			    parse_numeric_with_suffix(res, &vres, sr, sizeof(sr))) {
				double v = vres + floor(cycle) * (vlast - vfirst);
				g_free(res);
				res = *sr ? g_strdup_printf("%.7g%s", v, sr) : g_strdup_printf("%.7g", v);
			}
		}
	}
	g_ptr_array_free(frames, TRUE);
	if (alloc)
		anim_frame_free_list(NULL, alloc, 2);
	return res;
}

static guint64 state_bit(unsigned int state)
{
	return state < 64 ? (((guint64)1) << state) : 0;
}

static gboolean evaluate_anim_timing(RenderCtx *ctx, SvgAnimation *a, double *frac,
				     double *cycle_out)
{
	if (!ctx || !a || !ctx->params.animations)
		return FALSE;
	if (!(ctx->doc->features & GTK_SVG_ANIMATIONS))
		return FALSE;
	double dur = a->dur_us;
	if (!(dur > 0.0) || !isfinite(dur))
		return FALSE;
	double local_us;
	if (a->begin_statechange) {
		guint64 bit = state_bit(ctx->params.state);
		if (!(a->sc_enter_states & bit))
			return FALSE;
		guint64 pbit = state_bit(ctx->params.prev_state);
		if (a->sc_leave_states && !(a->sc_leave_states & pbit))
			return FALSE;
		double start = (double)ctx->params.state_change_us + a->sc_offset_us;
		local_us = (double)ctx->params.time_us - start;
	} else {
		if (a->begin_indefinite)
			return FALSE;
		local_us = (double)ctx->params.time_us - (double)ctx->params.load_time_us -
			   a->begin_offset_us;
	}
	if (local_us < -0.5)
		return FALSE;
	if (local_us < 0.0)
		local_us = 0.0;
	double total;
	if (a->repeat_indefinite) {
		total = -1.0;
	} else {
		if (a->repeat_count <= 0.0)
			return FALSE;
		total = dur * a->repeat_count;
	}
	double cyc;
	double t;
	if (total >= 0.0 && local_us >= total - 0.5) {
		if (!a->freeze)
			return FALSE;
		cyc = fmax(0.0, a->repeat_count - 1.0);
		t = 1.0;
	} else {
		cyc = floor(local_us / dur);
		t = (local_us - cyc * dur) / dur;
		if (t < 0.0) t = 0.0;
		if (t > 1.0) t = 1.0;
	}
	if (frac) *frac = t;
	if (cycle_out) *cycle_out = cyc;
	return TRUE;
}

static guint expand_transform_vals(const char *type, const char *s, double out[3])
{
	out[0] = out[1] = out[2] = 0.0;
	if (!strcmp(type, "scale")) {
		out[0] = out[1] = 1.0;
	} else if (!strcmp(type, "rotate")) {
		out[0] = 0.0;
	}
	double vals[6];
	guint n = 0;
	if (!svg_parse_number_list(s, vals, 6, &n) || n == 0)
		return 0;
	if (!strcmp(type, "translate")) {
		out[0] = vals[0];
		out[1] = n >= 2 ? vals[1] : 0.0;
		return 2;
	}
	if (!strcmp(type, "scale")) {
		out[0] = vals[0];
		out[1] = n >= 2 ? vals[1] : vals[0];
		return 2;
	}
	if (!strcmp(type, "rotate")) {
		out[0] = vals[0];
		out[1] = n >= 3 ? vals[1] : 0.0;
		out[2] = n >= 3 ? vals[2] : 0.0;
		return n >= 3 ? 3 : 1;
	}
	if (!strcmp(type, "skewX") || !strcmp(type, "skewY")) {
		out[0] = vals[0];
		return 1;
	}
	return 0;
}

static gboolean sample_anim_transform(SvgAnimation *a, double frac, double cycle,
				      DtkSvgMatrix *out)
{
	const char *type = a->transform_type ? a->transform_type : "translate";
	GPtrArray *frames = g_ptr_array_new();
	char **alloc = NULL;
	guint n = 0;
	if (a->n_values > 0) {
		for (guint i = 0; i < a->n_values; i++)
			g_ptr_array_add(frames, a->values[i]);
		n = a->n_values;
	} else {
		const char *deflt = !strcmp(type, "scale") ? "1 1" : "0";
		const char *from = a->from ? a->from : deflt;
		const char *to = a->to;
		char *to_alloc = NULL;
		if (!to && a->by) {
			double vf[3], vb[3];
			guint nf = expand_transform_vals(type, from, vf);
			guint nb = expand_transform_vals(type, a->by, vb);
			if (nf > 0 && nb > 0) {
				GString *s = g_string_new(NULL);
				for (guint i = 0; i < nf; i++) {
					if (i > 0)
						g_string_append_c(s, ' ');
					g_string_append_printf(s, "%.7g", vf[i] + vb[i]);
				}
				to_alloc = g_string_free(s, FALSE);
				to = to_alloc;
			}
		}
		if (!to)
			to = from;
		char *f_alloc = g_strdup(from);
		char *t_alloc = to_alloc ? to_alloc : g_strdup(to);
		g_ptr_array_add(frames, f_alloc);
		g_ptr_array_add(frames, t_alloc);
		n = 2;
		alloc = g_new(char *, 2);
		alloc[0] = f_alloc;
		alloc[1] = t_alloc;
	}
	if (n == 0) {
		g_ptr_array_free(frames, TRUE);
		return FALSE;
	}
	guint idx_a = 0, idx_b = 0;
	double local = 0.0;
	if (a->calc_mode == SVG_CALC_DISCRETE) {
		guint idx = (guint)floor(frac * n);
		if (idx >= n) idx = n - 1;
		idx_a = idx_b = idx;
	} else if (n == 1) {
		idx_a = idx_b = 0;
	} else {
		guint i = 0;
		if (a->n_key_times >= 2) {
			for (guint k = 0; k + 1 < a->n_key_times && k + 1 < n; k++) {
				if (frac >= a->key_times[k] && frac <= a->key_times[k + 1]) {
					i = k;
					double span = a->key_times[k + 1] - a->key_times[k];
					local = span > 1e-12 ? (frac - a->key_times[k]) / span : 1.0;
					break;
				}
			}
		} else {
			double sc = frac * (double)(n - 1);
			i = (guint)floor(sc);
			if (i >= n - 1) { i = n - 2; local = 1.0; }
			else local = sc - (double)i;
		}
		if (a->calc_mode == SVG_CALC_SPLINE && a->key_splines)
			local = apply_segment_spline(a->key_splines, i, local);
		idx_a = i;
		idx_b = i + 1 < n ? i + 1 : i;
	}
	double va[3], vb[3], vfirst[3], vlast[3];
	guint na = expand_transform_vals(type, g_ptr_array_index(frames, idx_a), va);
	guint nb = expand_transform_vals(type, g_ptr_array_index(frames, idx_b), vb);
	if (na == 0) {
		g_ptr_array_free(frames, TRUE);
		if (alloc) anim_frame_free_list(NULL, alloc, 2);
		return FALSE;
	}
	if (nb == 0) {
		memcpy(vb, va, sizeof(vb));
		nb = na;
	}
	guint nc = na > nb ? na : nb;
	if (!strcmp(type, "translate")) {
		if (nc < 2) { va[1] = 0; vb[1] = 0; nc = 2; }
	} else if (!strcmp(type, "scale")) {
		if (nc < 2) { va[1] = va[0]; vb[1] = vb[0]; nc = 2; }
	}
	double res[3];
	for (guint i = 0; i < 3; i++)
		res[i] = va[i] + (vb[i] - va[i]) * local;
	if (a->accumulate && cycle >= 1.0) {
		guint nfirst = expand_transform_vals(type, g_ptr_array_index(frames, 0), vfirst);
		guint nlast = expand_transform_vals(type, g_ptr_array_index(frames, n - 1), vlast);
		if (nfirst > 0 && nlast > 0) {
			for (guint i = 0; i < 3; i++)
				res[i] += floor(cycle) * (vlast[i] - vfirst[i]);
		}
	}
	if (!strcmp(type, "translate")) {
		*out = dtk_svg_matrix_translate(res[0], res[1]);
	} else if (!strcmp(type, "scale")) {
		*out = dtk_svg_matrix_scale(res[0], res[1]);
	} else if (!strcmp(type, "rotate")) {
		if (nc >= 3 && (res[1] != 0.0 || res[2] != 0.0))
			*out = dtk_svg_matrix_rotate_around(res[0], res[1], res[2]);
		else
			*out = dtk_svg_matrix_rotate(res[0]);
	} else if (!strcmp(type, "skewX")) {
		*out = dtk_svg_matrix_skew(res[0], 0.0);
	} else if (!strcmp(type, "skewY")) {
		*out = dtk_svg_matrix_skew(0.0, res[0]);
	} else {
		g_ptr_array_free(frames, TRUE);
		if (alloc) anim_frame_free_list(NULL, alloc, 2);
		return FALSE;
	}
	g_ptr_array_free(frames, TRUE);
	if (alloc) anim_frame_free_list(NULL, alloc, 2);
	return TRUE;
}

static gboolean sample_anim_motion(SvgAnimation *a, double frac, DtkSvgMatrix *out)
{
	if (!a || !a->motion_path_data)
		return FALSE;
	GskPath *path = gsk_path_parse(a->motion_path_data);
	if (!path || path->n_contours == 0) {
		if (path)
			gsk_path_unref(path);
		return FALSE;
	}
	GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
	dtk_path_flatten_contour(&path->contours[0], 0.2, pts);
	gsk_path_unref(path);
	if (pts->len == 0) {
		g_array_free(pts, TRUE);
		return FALSE;
	}
	const graphene_point_t *p = (const graphene_point_t *)pts->data;
	guint n = pts->len;
	double total = 0.0;
	for (guint i = 0; i + 1 < n; i++)
		total += hypot((double)p[i + 1].x - p[i].x, (double)p[i + 1].y - p[i].y);
	double target = fmax(0.0, fmin(1.0, frac)) * total;
	double acc = 0.0;
	double px = p[0].x, py = p[0].y, angle = 0.0;
	for (guint i = 0; i + 1 < n; i++) {
		double dx = (double)p[i + 1].x - p[i].x;
		double dy = (double)p[i + 1].y - p[i].y;
		double len = hypot(dx, dy);
		if (len <= 1e-12)
			continue;
		if (acc + len >= target || i + 2 == n) {
			double f = len > 0 ? (target - acc) / len : 0.0;
			if (f < 0.0) f = 0.0;
			if (f > 1.0) f = 1.0;
			px = p[i].x + dx * f;
			py = p[i].y + dy * f;
			angle = atan2(dy, dx) * 180.0 / M_PI;
			break;
		}
		acc += len;
	}
	g_array_free(pts, TRUE);
	DtkSvgMatrix tr = dtk_svg_matrix_translate(px, py);
	if (a->motion_rotate_auto) {
		DtkSvgMatrix rot = dtk_svg_matrix_rotate(angle);
		*out = dtk_svg_matrix_multiply(&tr, &rot);
	} else if (a->motion_rotate_auto_reverse) {
		DtkSvgMatrix rot = dtk_svg_matrix_rotate(angle + 180.0);
		*out = dtk_svg_matrix_multiply(&tr, &rot);
	} else {
		*out = tr;
	}
	return TRUE;
}

static char *add_numeric_base(const char *base, const char *sampled)
{
	double vb, vs;
	char sb[16] = { 0 }, ss[16] = { 0 };
	if (!parse_numeric_with_suffix(base, &vb, sb, sizeof(sb)) ||
	    !parse_numeric_with_suffix(sampled, &vs, ss, sizeof(ss)))
		return g_strdup(sampled);
	double v = vb + vs;
	if (*ss)
		return g_strdup_printf("%.7g%s", v, ss);
	if (*sb)
		return g_strdup_printf("%.7g%s", v, sb);
	return g_strdup_printf("%.7g", v);
}

static void build_anim_overrides(RenderCtx *ctx)
{
	ctx->anim = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, anim_override_free);
	if (!(ctx->doc->features & GTK_SVG_ANIMATIONS) || !ctx->params.animations)
		return;
	for (guint i = 0; i < ctx->doc->animations->len; i++) {
		SvgAnimation *a = g_ptr_array_index(ctx->doc->animations, i);
		SvgElement *target = NULL;
		if (a->target_id)
			target = svg_document_lookup_id(ctx->doc, a->target_id);
		else
			target = a->target;
		if (!target)
			continue;
		double frac = 0.0, cycle = 0.0;
		if (!evaluate_anim_timing(ctx, a, &frac, &cycle))
			continue;
		AnimOverride *ov = get_anim_override(ctx, target, TRUE);
		if (a->kind == SVG_ANIM_ANIMATE_TRANSFORM) {
			DtkSvgMatrix m;
			if (sample_anim_transform(a, frac, cycle, &m)) {
				g_array_append_val(ov->transform_mats, m);
				if (!a->additive)
					ov->transform_replace = TRUE;
			}
		} else if (a->kind == SVG_ANIM_ANIMATE_MOTION) {
			DtkSvgMatrix m;
			if (sample_anim_motion(a, frac, &m)) {
				ov->motion = m;
				ov->has_motion = TRUE;
			}
		} else {
			if (!a->attr_name || !*a->attr_name)
				continue;
			char *val = sample_anim_string(a, frac, cycle);
			if (!val)
				continue;
			if (a->additive && val && attr_is_numeric(a->attr_name)) {
				const char *base = svg_element_get_attr(target, a->attr_name);
				if (!base && target->parent) {
					/* inherited numeric style defaults */
					base = default_base_value(a->attr_name);
				}
				char *sum = add_numeric_base(base ? base : default_base_value(a->attr_name), val);
				g_free(val);
				val = sum;
			}
			g_hash_table_replace(ov->attrs, g_strdup(a->attr_name), val);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Shape path building with animation overrides                        */
/* ------------------------------------------------------------------ */

static double ov_length(RenderCtx *ctx, SvgElement *el, const char *name, double ref, double def)
{
	const char *s = effective_attr(ctx, el, name);
	if (!s)
		return def;
	double v = def;
	if (!svg_parse_length(s, ref, 16.0, &v))
		return def;
	return v;
}

static GskPath *build_shape_path_ctx(RenderCtx *ctx, SvgElement *el)
{
	if (!el)
		return NULL;
	AnimOverride *ov = get_anim_override(ctx, el, FALSE);
	const char *d_ov = override_get_attr(ctx, el, "d");
	const char *pts_ov = override_get_attr(ctx, el, "points");
	if (!d_ov && !pts_ov) {
		if (!ov || !ov->attrs || g_hash_table_size(ov->attrs) == 0) {
			return el->path ? gsk_path_ref(el->path) : NULL;
		}
	}
	if (el->kind == SVG_EL_PATH) {
		const char *d = d_ov ? d_ov : svg_element_get_attr(el, "d");
		return d ? gsk_path_parse(d) : NULL;
	}
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double diag = sqrt((vw * vw + vh * vh) / 2.0);
	if (el->kind == SVG_EL_RECT) {
		double x = ov_length(ctx, el, "x", vw, 0), y = ov_length(ctx, el, "y", vh, 0);
		double w = ov_length(ctx, el, "width", vw, 0), h = ov_length(ctx, el, "height", vh, 0);
		gboolean has_rx = effective_attr(ctx, el, "rx") != NULL;
		gboolean has_ry = effective_attr(ctx, el, "ry") != NULL;
		double rx = ov_length(ctx, el, "rx", vw, 0), ry = ov_length(ctx, el, "ry", vh, 0);
		if (has_rx && !has_ry) ry = rx;
		else if (has_ry && !has_rx) rx = ry;
		if (!(w > 0) || !(h > 0))
			return NULL;
		double maxrx = w / 2.0, maxry = h / 2.0;
		if (rx < 0) rx = 0;
		if (ry < 0) ry = 0;
		if (rx > maxrx) rx = maxrx;
		if (ry > maxry) ry = maxry;
		GskPathBuilder *b = gsk_path_builder_new();
		if (rx <= 0 || ry <= 0) {
			gsk_path_builder_move_to(b, (float)x, (float)y);
			gsk_path_builder_line_to(b, (float)(x + w), (float)y);
			gsk_path_builder_line_to(b, (float)(x + w), (float)(y + h));
			gsk_path_builder_line_to(b, (float)x, (float)(y + h));
			gsk_path_builder_close(b);
		} else {
			const double k = 0.5522847498307936;
			double kx = rx * k, ky = ry * k;
			gsk_path_builder_move_to(b, (float)(x + rx), (float)y);
			gsk_path_builder_line_to(b, (float)(x + w - rx), (float)y);
			gsk_path_builder_cubic_to(b, (float)(x + w - rx + kx), (float)y,
						  (float)(x + w), (float)(y + ry - ky),
						  (float)(x + w), (float)(y + ry));
			gsk_path_builder_line_to(b, (float)(x + w), (float)(y + h - ry));
			gsk_path_builder_cubic_to(b, (float)(x + w), (float)(y + h - ry + ky),
						  (float)(x + w - rx + kx), (float)(y + h),
						  (float)(x + w - rx), (float)(y + h));
			gsk_path_builder_line_to(b, (float)(x + rx), (float)(y + h));
			gsk_path_builder_cubic_to(b, (float)(x + rx - kx), (float)(y + h),
						  (float)x, (float)(y + h - ry + ky),
						  (float)x, (float)(y + h - ry));
			gsk_path_builder_line_to(b, (float)x, (float)(y + ry));
			gsk_path_builder_cubic_to(b, (float)x, (float)(y + ry - ky),
						  (float)(x + rx - kx), (float)y,
						  (float)(x + rx), (float)y);
			gsk_path_builder_close(b);
		}
		return gsk_path_builder_free_to_path(b);
	}
	if (el->kind == SVG_EL_CIRCLE || el->kind == SVG_EL_ELLIPSE) {
		double cx = ov_length(ctx, el, "cx", vw, 0), cy = ov_length(ctx, el, "cy", vh, 0);
		double rx, ry;
		if (el->kind == SVG_EL_CIRCLE) {
			rx = ry = ov_length(ctx, el, "r", diag, 0);
		} else {
			rx = ov_length(ctx, el, "rx", vw, 0);
			ry = ov_length(ctx, el, "ry", vh, 0);
		}
		if (!(rx > 0) || !(ry > 0))
			return NULL;
		const double k = 0.5522847498307936;
		double kx = rx * k, ky = ry * k;
		GskPathBuilder *b = gsk_path_builder_new();
		gsk_path_builder_move_to(b, (float)(cx + rx), (float)cy);
		gsk_path_builder_cubic_to(b, (float)(cx + rx), (float)(cy + ky),
					  (float)(cx + kx), (float)(cy + ry),
					  (float)cx, (float)(cy + ry));
		gsk_path_builder_cubic_to(b, (float)(cx - kx), (float)(cy + ry),
					  (float)(cx - rx), (float)(cy + ky),
					  (float)(cx - rx), (float)cy);
		gsk_path_builder_cubic_to(b, (float)(cx - rx), (float)(cy - ky),
					  (float)(cx - kx), (float)(cy - ry),
					  (float)cx, (float)(cy - ry));
		gsk_path_builder_cubic_to(b, (float)(cx + kx), (float)(cy - ry),
					  (float)(cx + rx), (float)(cy - ky),
					  (float)(cx + rx), (float)cy);
		gsk_path_builder_close(b);
		return gsk_path_builder_free_to_path(b);
	}
	if (el->kind == SVG_EL_LINE) {
		double x1 = ov_length(ctx, el, "x1", vw, 0), y1 = ov_length(ctx, el, "y1", vh, 0);
		double x2 = ov_length(ctx, el, "x2", vw, 0), y2 = ov_length(ctx, el, "y2", vh, 0);
		GskPathBuilder *b = gsk_path_builder_new();
		gsk_path_builder_move_to(b, (float)x1, (float)y1);
		gsk_path_builder_line_to(b, (float)x2, (float)y2);
		return gsk_path_builder_free_to_path(b);
	}
	if (el->kind == SVG_EL_POLYLINE || el->kind == SVG_EL_POLYGON) {
		const char *points = pts_ov ? pts_ov : svg_element_get_attr(el, "points");
		if (!points)
			return NULL;
		guint n = 0;
		svg_parse_number_list(points, NULL, 0, &n);
		if (n < 2)
			return NULL;
		double *vals = g_new(double, n);
		guint got = 0;
		if (!svg_parse_number_list(points, vals, n, &got)) {
			g_free(vals);
			return NULL;
		}
		GskPathBuilder *b = gsk_path_builder_new();
		gsk_path_builder_move_to(b, (float)vals[0], (float)vals[1]);
		for (guint i = 2; i + 1 < got; i += 2)
			gsk_path_builder_line_to(b, (float)vals[i], (float)vals[i + 1]);
		if (el->kind == SVG_EL_POLYGON)
			gsk_path_builder_close(b);
		g_free(vals);
		return gsk_path_builder_free_to_path(b);
	}
	return el->path ? gsk_path_ref(el->path) : NULL;
}

/* ------------------------------------------------------------------ */
/* Style evaluation with animation / gpa / symbolic overlays           */
/* ------------------------------------------------------------------ */

static void apply_traditional_symbolic(RenderCtx *ctx, SvgElement *el, SvgStyle *style)
{
	if (!(ctx->doc->features & GTK_SVG_TRADITIONAL_SYMBOLIC))
		return;
	if (ctx->doc->gpa_version != 0)
		return;
	if (!(svg_element_is_shape(el) || el->kind == SVG_EL_TEXT || el->kind == SVG_EL_TSPAN))
		return;
	gboolean has_classes = el->n_classes > 0;
	SvgPaint fill;
	svg_paint_init_none(&fill);
	if (!has_classes) {
		fill.kind = SVG_PAINT_SYMBOLIC;
		fill.symbolic = SVG_SYMBOLIC_FOREGROUND;
	} else if (svg_element_has_class(el, "transparent-fill")) {
		fill.kind = SVG_PAINT_NONE;
	} else if (svg_element_has_class(el, "foreground-fill")) {
		fill.kind = SVG_PAINT_SYMBOLIC;
		fill.symbolic = SVG_SYMBOLIC_FOREGROUND;
	} else if (svg_element_has_class(el, "success") ||
		   svg_element_has_class(el, "success-fill")) {
		fill.kind = SVG_PAINT_SYMBOLIC;
		fill.symbolic = SVG_SYMBOLIC_SUCCESS;
	} else if (svg_element_has_class(el, "warning") ||
		   svg_element_has_class(el, "warning-fill")) {
		fill.kind = SVG_PAINT_SYMBOLIC;
		fill.symbolic = SVG_SYMBOLIC_WARNING;
	} else if (svg_element_has_class(el, "error") ||
		   svg_element_has_class(el, "error-fill")) {
		fill.kind = SVG_PAINT_SYMBOLIC;
		fill.symbolic = SVG_SYMBOLIC_ERROR;
	} else {
		fill.kind = SVG_PAINT_SYMBOLIC;
		fill.symbolic = SVG_SYMBOLIC_FOREGROUND;
	}
	svg_paint_clear(&style->fill);
	style->fill = fill;

	SvgPaint stroke;
	svg_paint_init_none(&stroke);
	if (has_classes) {
		if (svg_element_has_class(el, "success-stroke")) {
			stroke.kind = SVG_PAINT_SYMBOLIC;
			stroke.symbolic = SVG_SYMBOLIC_SUCCESS;
		} else if (svg_element_has_class(el, "warning-stroke")) {
			stroke.kind = SVG_PAINT_SYMBOLIC;
			stroke.symbolic = SVG_SYMBOLIC_WARNING;
		} else if (svg_element_has_class(el, "error-stroke")) {
			stroke.kind = SVG_PAINT_SYMBOLIC;
			stroke.symbolic = SVG_SYMBOLIC_ERROR;
		} else if (svg_element_has_class(el, "foreground-stroke")) {
			stroke.kind = SVG_PAINT_SYMBOLIC;
			stroke.symbolic = SVG_SYMBOLIC_FOREGROUND;
		}
	}
	svg_paint_clear(&style->stroke);
	style->stroke = stroke;
	if (stroke.kind != SVG_PAINT_NONE) {
		style->stroke_width = 2.0;
		style->line_join = GSK_LINE_JOIN_ROUND;
		style->line_cap = GSK_LINE_CAP_ROUND;
	}
}

static void compute_render_style(RenderCtx *ctx, SvgElement *el, const SvgStyle *parent_style,
				 SvgStyle *out)
{
	svg_compute_style(ctx->doc, el, parent_style, out, ctx->params.interaction);
	AnimOverride *ov = get_anim_override(ctx, el, FALSE);
	if (ov && ov->attrs) {
		GHashTableIter iter;
		gpointer k, v;
		g_hash_table_iter_init(&iter, ov->attrs);
		while (g_hash_table_iter_next(&iter, &k, &v)) {
			const char *name = k;
			if (!strcmp(name, "transform") || !strcmp(name, "d") ||
			    !strcmp(name, "points") || !strcmp(name, "href") ||
			    !strcmp(name, "xlink:href"))
				continue;
			gboolean gpa = !strncmp(name, "gpa:", 4);
			svg_style_apply_property(out, name, v, ctx->doc, el, gpa);
		}
	}
	apply_traditional_symbolic(ctx, el, out);
}

static double parse_easing_factor(const char *attr, double t)
{
	if (t <= 0.0)
		return 0.0;
	if (t >= 1.0)
		return 1.0;
	if (!attr || !*attr || !g_ascii_strcasecmp(attr, "linear"))
		return t;
	if (!g_ascii_strcasecmp(attr, "ease"))
		return ease_spline(0.25, 0.1, 0.25, 1.0, t);
	if (!g_ascii_strcasecmp(attr, "ease-in"))
		return ease_spline(0.42, 0.0, 1.0, 1.0, t);
	if (!g_ascii_strcasecmp(attr, "ease-out"))
		return ease_spline(0.0, 0.0, 0.58, 1.0, t);
	if (!g_ascii_strcasecmp(attr, "ease-in-out"))
		return ease_spline(0.42, 0.0, 0.58, 1.0, t);
	if (g_ascii_strncasecmp(attr, "cubic-bezier(", 13) == 0) {
		double v[4];
		guint n = 0;
		if (svg_parse_number_list(attr + 13, v, 4, &n) && n == 4)
			return ease_spline(v[0], v[1], v[2], v[3], t);
	}
	return t;
}

/* Compute effective visibility + fade alpha. */
static gboolean compute_visibility(RenderCtx *ctx, SvgElement *el, SvgStyle *style,
				   gboolean parent_visible, double *alpha_out)
{
	*alpha_out = 1.0;
	if (style->display_none)
		return FALSE;
	gboolean extensions = (ctx->doc->features & GTK_SVG_EXTENSIONS) != 0;
	if (el->has_gpa_states && extensions) {
		guint64 cur_bit = state_bit(ctx->params.state);
		gboolean cur_vis = (el->gpa_states & cur_bit) != 0;
		gboolean prev_vis = cur_vis;
		if (ctx->params.prev_state != ctx->params.state)
			prev_vis = (el->gpa_states & state_bit(ctx->params.prev_state)) != 0;
		const char *ttype = svg_element_get_attr(el, "gpa:transition-type");
		gboolean fade = ttype && !strcmp(ttype, "fade");
		if (fade && (ctx->doc->features & GTK_SVG_ANIMATIONS) && ctx->params.animations &&
		    ctx->params.playing && cur_vis != prev_vis) {
			const char *dur_s = svg_element_get_attr(el, "gpa:transition-duration");
			double dur_us = 0;
			if (!dur_s || !svg_parse_time_us(dur_s, &dur_us, NULL) || dur_us <= 0)
				dur_us = 0;
			if (dur_us > 0) {
				const char *delay_s = svg_element_get_attr(el, "gpa:transition-delay");
				double delay_us = 0;
				if (delay_s)
					svg_parse_time_us(delay_s, &delay_us, NULL);
				double elapsed = (double)ctx->params.time_us - (double)ctx->params.state_change_us;
				double t = (elapsed - delay_us) / dur_us;
				const char *ease = svg_element_get_attr(el, "gpa:transition-easing");
				if (t < 0.0) t = 0.0;
				if (t > 1.0) t = 1.0;
				double ef = parse_easing_factor(ease, t);
				if (cur_vis) { /* fade in */
					*alpha_out = ef;
					return TRUE;
				} else { /* fade out */
					if (t >= 1.0)
						return FALSE;
					*alpha_out = 1.0 - ef;
					return TRUE;
				}
			}
		}
		if (!cur_vis)
			return FALSE;
		*alpha_out = 1.0;
		return TRUE;
	}
	if (!parent_visible)
		return FALSE;
	if (style->visibility != 0)
		return FALSE;
	return TRUE;
}

static DtkSvgMatrix parse_transform_attr_value(const char *s)
{
	DtkSvgMatrix m = { 1, 0, 0, 1, 0, 0 };
	if (s && *s)
		svg_parse_transform(s, &m);
	return m;
}

static void apply_transform_origin(RenderCtx *ctx, SvgElement *el, const GskPath *path,
				   const DtkSvgMatrix *ctm, DtkSvgMatrix *m)
{
	const char *origin = effective_attr(ctx, el, "transform-origin");
	if (!origin || !*origin)
		return;
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double bx = 0, by = 0, bw = vw, bh = vh;
	if (path) {
		graphene_rect_t b;
		if (gsk_path_get_bounds((GskPath *)path, &b)) {
			bx = b.origin.x; by = b.origin.y;
			bw = b.size.width; bh = b.size.height;
			if (!(bw > 0)) bw = 1.0;
			if (!(bh > 0)) bh = 1.0;
		}
	}
	(void)ctm;
	double ox = bx + bw * 0.5, oy = by + bh * 0.5;
	if (!g_ascii_strcasecmp(origin, "center")) {
		/* default center computed above */
	} else {
		char *tmp = g_strdup(origin);
		char *tokens[2] = { NULL, NULL };
		int ntok = 0;
		char *save = NULL;
		for (char *tok = strtok_r(tmp, " \t,", &save); tok && ntok < 2;
		     tok = strtok_r(NULL, " \t,", &save))
			tokens[ntok++] = tok;
		if (ntok >= 1) {
			if (strchr(tokens[0], '%')) {
				double v = 0;
				if (svg_parse_length(tokens[0], bw, 16.0, &v))
					ox = bx + v;
			} else {
				double v = 0;
				if (svg_parse_length(tokens[0], bw, 16.0, &v))
					ox = v;
			}
		}
		if (ntok >= 2) {
			if (strchr(tokens[1], '%')) {
				double v = 0;
				if (svg_parse_length(tokens[1], bh, 16.0, &v))
					oy = by + v;
			} else {
				double v = 0;
				if (svg_parse_length(tokens[1], bh, 16.0, &v))
					oy = v;
			}
		}
		g_free(tmp);
	}
	DtkSvgMatrix t1 = dtk_svg_matrix_translate(ox, oy);
	DtkSvgMatrix t2 = dtk_svg_matrix_translate(-ox, -oy);
	DtkSvgMatrix tmp = dtk_svg_matrix_multiply(&t1, m);
	*m = dtk_svg_matrix_multiply(&tmp, &t2);
}

/* Compute local transform for an element and combine with parent ctm. */
static void compute_element_ctm(RenderCtx *ctx, SvgElement *el, const DtkSvgMatrix *parent_ctm,
				const GskPath *path, DtkSvgMatrix *out_ctm)
{
	const char *tr_s = effective_attr(ctx, el, "transform");
	DtkSvgMatrix base = parse_transform_attr_value(tr_s);
	AnimOverride *ov = get_anim_override(ctx, el, FALSE);
	DtkSvgMatrix m;
	if (ov && ov->transform_mats && ov->transform_mats->len > 0) {
		if (ov->transform_replace) {
			m = (DtkSvgMatrix){ 1, 0, 0, 1, 0, 0 };
			for (guint i = 0; i < ov->transform_mats->len; i++) {
				DtkSvgMatrix *am = &g_array_index(ov->transform_mats, DtkSvgMatrix, i);
				m = dtk_svg_matrix_multiply(&m, am);
			}
			apply_transform_origin(ctx, el, path, parent_ctm, &m);
		} else {
			m = base;
			apply_transform_origin(ctx, el, path, parent_ctm, &m);
			for (guint i = 0; i < ov->transform_mats->len; i++) {
				DtkSvgMatrix *am = &g_array_index(ov->transform_mats, DtkSvgMatrix, i);
				m = dtk_svg_matrix_multiply(&m, am);
			}
		}
	} else {
		m = base;
		apply_transform_origin(ctx, el, path, parent_ctm, &m);
	}
	if (ov && ov->has_motion)
		m = dtk_svg_matrix_multiply(&m, &ov->motion);
	*out_ctm = dtk_svg_matrix_multiply(parent_ctm, &m);
}

/* ------------------------------------------------------------------ */
/* Clip paths and masks                                                */
/* ------------------------------------------------------------------ */

static void rasterize_path_to_mask(RenderCtx *ctx, GskPath *path, const DtkSvgMatrix *ctm,
				   GskFillRule rule, guint8 *mask)
{
	if (!path || path->n_contours == 0)
		return;
	REdgeList el = { 0 };
	for (guint ci = 0; ci < path->n_contours; ci++) {
		const DtkPathContour *c = &path->contours[ci];
		GArray *pts = g_array_new(FALSE, FALSE, sizeof(graphene_point_t));
		dtk_path_flatten_contour(c, 0.12, pts);
		guint n = pts->len;
		if (n >= 2) {
			const graphene_point_t *p = (const graphene_point_t *)pts->data;
			double px = 0, py = 0, fx = 0, fy = 0;
			for (guint i = 0; i < n; i++) {
				double dx, dy;
				dtk_svg_matrix_apply(ctm, p[i].x, p[i].y, &dx, &dy);
				if (i > 0)
					edge_list_add(&el, px, py, dx, dy);
				else { fx = dx; fy = dy; }
				px = dx; py = dy;
			}
			if (c->closed || fabs(px - fx) > 1e-9 || fabs(py - fy) > 1e-9)
				edge_list_add(&el, px, py, fx, fy);
		}
		g_array_free(pts, TRUE);
	}
	int x0, y0, w, h;
	float *cov = NULL;
	if (compute_coverage(&el, 0, 0, ctx->surface->width, ctx->surface->height, rule,
			     &x0, &y0, &w, &h, &cov)) {
		int sw = ctx->surface->width;
		for (int y = 0; y < h; y++) {
			const float *row = cov + (gsize)y * w;
			for (int x = 0; x < w; x++) {
				float c = row[x];
				if (c <= 0.0f)
					continue;
				if (c > 1.0f) c = 1.0f;
				guint8 cv = (guint8)lrintf(c * 255.0f);
				gsize idx = (gsize)(y0 + y) * sw + (guint)(x0 + x);
				if (cv > mask[idx])
					mask[idx] = cv;
			}
		}
		g_free(cov);
	}
	edge_list_free(&el);
}

static void collect_clip_shapes(RenderCtx *ctx, SvgElement *el, const DtkSvgMatrix *parent_ctm,
				const SvgStyle *parent_style, guint8 *mask, int depth)
{
	if (!el || depth > 16)
		return;
	if (el->kind == SVG_EL_G || el->kind == SVG_EL_A) {
		SvgStyle st;
		compute_render_style(ctx, el, parent_style, &st);
		const char *tr = effective_attr(ctx, el, "transform");
		DtkSvgMatrix local = parse_transform_attr_value(tr);
		DtkSvgMatrix ctm = dtk_svg_matrix_multiply(parent_ctm, &local);
		for (guint i = 0; i < el->children->len; i++) {
			collect_clip_shapes(ctx, g_ptr_array_index(el->children, i), &ctm, &st, mask,
					    depth + 1);
		}
		svg_style_clear(&st);
		return;
	}
	if (el->kind == SVG_EL_USE) {
		const char *href = svg_element_get_attr(el, "href");
		if (!href)
			return;
		if (*href == '#')
			href++;
		SvgElement *target = svg_document_lookup_id(ctx->doc, href);
		if (!target)
			return;
		double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
		double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
		if (!(vw > 0)) vw = 100.0;
		if (!(vh > 0)) vh = 100.0;
		double x = ov_length(ctx, el, "x", vw, 0), y = ov_length(ctx, el, "y", vh, 0);
		const char *tr = effective_attr(ctx, el, "transform");
		DtkSvgMatrix local = parse_transform_attr_value(tr);
		DtkSvgMatrix trm = dtk_svg_matrix_translate(x, y);
		DtkSvgMatrix ctm = dtk_svg_matrix_multiply(parent_ctm, &local);
		ctm = dtk_svg_matrix_multiply(&ctm, &trm);
		collect_clip_shapes(ctx, target, &ctm, parent_style, mask, depth + 1);
		return;
	}
	if (el->kind == SVG_EL_TITLE || el->kind == SVG_EL_DESC || el->kind == SVG_EL_DEFS ||
	    el->kind == SVG_EL_STYLE || el->kind == SVG_EL_METADATA)
		return;
	if (!svg_element_is_shape(el))
		return;
	SvgStyle st;
	compute_render_style(ctx, el, parent_style, &st);
	if (st.display_none || st.visibility != 0 || st.opacity <= 0.0) {
		svg_style_clear(&st);
		return;
	}
	GskPath *path = build_shape_path_ctx(ctx, el);
	if (path) {
		DtkSvgMatrix ctm;
		compute_element_ctm(ctx, el, parent_ctm, path, &ctm);
		GskFillRule rule = (GskFillRule)st.fill_rule;
		const char *cr = svg_element_get_attr(el, "clip-rule");
		if (cr) {
			if (!g_ascii_strcasecmp(cr, "evenodd"))
				rule = GSK_FILL_RULE_EVEN_ODD;
			else if (!g_ascii_strcasecmp(cr, "nonzero"))
				rule = GSK_FILL_RULE_WINDING;
		}
		rasterize_path_to_mask(ctx, path, &ctm, rule, mask);
		gsk_path_unref(path);
	}
	svg_style_clear(&st);
}

static guint8 *build_clip_mask(RenderCtx *ctx, SvgElement *clip_el, const DtkSvgMatrix *ctm,
			       const graphene_rect_t *bbox)
{
	if (!ctx || !clip_el || clip_el->kind != SVG_EL_CLIP_PATH)
		return NULL;
	gsize n = (gsize)ctx->surface->width * (gsize)ctx->surface->height;
	guint8 *mask = g_new0(guint8, n);
	const char *units = svg_element_get_attr(clip_el, "clipPathUnits");
	DtkSvgMatrix base = *ctm;
	if (units && !strcmp(units, "objectBoundingBox")) {
		float bx = bbox ? bbox->origin.x : 0, by = bbox ? bbox->origin.y : 0;
		float bw = bbox ? bbox->size.width : 1, bh = bbox ? bbox->size.height : 1;
		if (!(fabs(bw) > 1e-9)) bw = 1;
		if (!(fabs(bh) > 1e-9)) bh = 1;
		DtkSvgMatrix tr = dtk_svg_matrix_translate(bx, by);
		DtkSvgMatrix sc = dtk_svg_matrix_scale(bw, bh);
		DtkSvgMatrix us = dtk_svg_matrix_multiply(&tr, &sc);
		base = dtk_svg_matrix_multiply(ctm, &us);
	}
	const char *tr = svg_element_get_attr(clip_el, "transform");
	DtkSvgMatrix local = parse_transform_attr_value(tr);
	base = dtk_svg_matrix_multiply(&base, &local);
	SvgStyle clip_style;
	compute_render_style(ctx, clip_el, NULL, &clip_style);
	for (guint i = 0; i < clip_el->children->len; i++) {
		SvgElement *ch = g_ptr_array_index(clip_el->children, i);
		collect_clip_shapes(ctx, ch, &base, &clip_style, mask, 0);
	}
	svg_style_clear(&clip_style);
	return mask;
}

static guint8 *build_mask_mask(RenderCtx *ctx, SvgElement *mask_el, const DtkSvgMatrix *ctm,
			       const graphene_rect_t *bbox, const SvgStyle *parent_style)
{
	if (!ctx || !mask_el || mask_el->kind != SVG_EL_MASK)
		return NULL;
	int w = ctx->surface->width, h = ctx->surface->height;
	guint8 *mask = g_new0(guint8, (gsize)w * (gsize)h);
	DtkPaintSurface *msurf = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(msurf, 0);
	const char *units = svg_element_get_attr(mask_el, "maskContentUnits");
	DtkSvgMatrix base = *ctm;
	if (units && !strcmp(units, "objectBoundingBox")) {
		float bx = bbox ? bbox->origin.x : 0, by = bbox ? bbox->origin.y : 0;
		float bw = bbox ? bbox->size.width : 1, bh = bbox ? bbox->size.height : 1;
		if (!(fabs(bw) > 1e-9)) bw = 1;
		if (!(fabs(bh) > 1e-9)) bh = 1;
		DtkSvgMatrix tr = dtk_svg_matrix_translate(bx, by);
		DtkSvgMatrix sc = dtk_svg_matrix_scale(bw, bh);
		DtkSvgMatrix us = dtk_svg_matrix_multiply(&tr, &sc);
		base = dtk_svg_matrix_multiply(ctm, &us);
	}
	const char *tr = svg_element_get_attr(mask_el, "transform");
	DtkSvgMatrix local = parse_transform_attr_value(tr);
	base = dtk_svg_matrix_multiply(&base, &local);
	RenderCtx subctx = *ctx;
	subctx.surface = msurf;
	subctx.clip = NULL;
	subctx.depth = ctx->depth + 1;
	SvgStyle mstyle;
	compute_render_style(ctx, mask_el, parent_style, &mstyle);
	for (guint i = 0; i < mask_el->children->len; i++) {
		SvgElement *ch = g_ptr_array_index(mask_el->children, i);
		render_element(&subctx, ch, &base, &mstyle, TRUE, subctx.depth);
	}
	const char *mtype = svg_element_get_attr(mask_el, "mask-type");
	gboolean alpha_mask = mtype && !strcmp(mtype, "alpha");
	for (int y = 0; y < h; y++) {
		const guint32 *row = (const guint32 *)(const void *)(msurf->pixels + (gsize)y * msurf->stride);
		for (int x = 0; x < w; x++) {
			guint32 p = row[x];
			float a = (float)(p >> 24) / 255.0f;
			float m;
			if (alpha_mask) {
				m = a;
			} else {
				float r = (float)((p >> 16) & 0xff) / 255.0f;
				float g = (float)((p >> 8) & 0xff) / 255.0f;
				float b = (float)(p & 0xff) / 255.0f;
				m = 0.2126f * r + 0.7152f * g + 0.0722f * b;
			}
			if (m < 0.0f) m = 0.0f;
			if (m > 1.0f) m = 1.0f;
			mask[(gsize)y * w + x] = (guint8)lrintf(m * 255.0f);
		}
	}
	svg_style_clear(&mstyle);
	dtk_paint_surface_free(msurf);
	return mask;
}

static guint8 *intersect_masks(const guint8 *a, const guint8 *b, gsize n)
{
	if (!a && !b)
		return NULL;
	guint8 *out = g_new(guint8, n);
	for (gsize i = 0; i < n; i++) {
		guint32 va = a ? a[i] : 255;
		guint32 vb = b ? b[i] : 255;
		out[i] = (guint8)((va * vb + 127) / 255);
	}
	return out;
}

/* ------------------------------------------------------------------ */
/* Viewport transforms                                                 */
/* ------------------------------------------------------------------ */

static DtkSvgMatrix viewport_matrix_for_box(double x, double y, double w, double h,
					    double vbx, double vby, double vbw, double vbh,
					    int par)
{
	if (!(vbw > 0)) vbw = 1.0;
	if (!(vbh > 0)) vbh = 1.0;
	double sx = w / vbw, sy = h / vbh;
	double scale_x = sx, scale_y = sy;
	double ox = 0.0, oy = 0.0;
	int align = par & 15;
	if (align != 0) {
		double s = (par & 16) ? fmax(sx, sy) : fmin(sx, sy);
		scale_x = scale_y = s;
		int xa = align >= 1 && align <= 9 ? (align - 1) % 3 : 1;
		int ya = align >= 1 && align <= 9 ? (align - 1) / 3 : 1;
		double extra_x = w - vbw * s;
		double extra_y = h - vbh * s;
		ox = xa == 0 ? 0.0 : xa == 1 ? extra_x * 0.5 : extra_x;
		oy = ya == 0 ? 0.0 : ya == 1 ? extra_y * 0.5 : extra_y;
	}
	DtkSvgMatrix tr = dtk_svg_matrix_translate(x + ox, y + oy);
	DtkSvgMatrix sc = dtk_svg_matrix_scale(scale_x, scale_y);
	DtkSvgMatrix orig = dtk_svg_matrix_translate(-vbx, -vby);
	DtkSvgMatrix m = dtk_svg_matrix_multiply(&tr, &sc);
	return dtk_svg_matrix_multiply(&m, &orig);
}

/* ------------------------------------------------------------------ */
/* Tree rendering                                                      */
/* ------------------------------------------------------------------ */

static gboolean parse_url_attr_id(const char *s, const char **out_id)
{
	*out_id = NULL;
	if (!s)
		return FALSE;
	while (*s && g_ascii_isspace(*s))
		s++;
	static char idbuf[128];
	const char *start = s;
	if (!g_ascii_strncasecmp(s, "url(", 4)) {
		s += 4;
		while (*s && g_ascii_isspace(*s))
			s++;
		char quote = 0;
		if (*s == '"' || *s == '\'')
			quote = *s++;
		start = s;
		while (*s && (quote ? *s != quote : *s != ')' && !g_ascii_isspace(*s)))
			s++;
	} else {
		while (*s && !g_ascii_isspace(*s) && *s != ')')
			s++;
	}
	gsize n = (gsize)(s - start);
	if (n >= sizeof(idbuf))
		n = sizeof(idbuf) - 1;
	memcpy(idbuf, start, n);
	idbuf[n] = '\0';
	if (idbuf[0] == '#')
		memmove(idbuf, idbuf + 1, strlen(idbuf));
	if (idbuf[0]) {
		*out_id = idbuf;
		return TRUE;
	}
	return FALSE;
}

static void render_nested_svg(RenderCtx *ctx, SvgElement *el, SvgStyle *style,
			      const DtkSvgMatrix *ctm, gboolean visible, int depth)
{
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double x = ov_length(ctx, el, "x", vw, 0.0);
	double y = ov_length(ctx, el, "y", vh, 0.0);
	double w = ov_length(ctx, el, "width", vw, vw);
	double h = ov_length(ctx, el, "height", vh, vh);
	if (!(w > 0) || !(h > 0))
		return;
	double vbx = 0, vby = 0, vbw = w, vbh = h;
	const char *vb = svg_element_get_attr(el, "viewBox");
	if (vb) {
		double tx, ty, tw, th;
		svg_parse_viewbox(vb, &tx, &ty, &tw, &th);
		if (tw > 0 && th > 0) {
			vbx = tx; vby = ty; vbw = tw; vbh = th;
		}
	}
	int par = 5;
	const char *par_s = svg_element_get_attr(el, "preserveAspectRatio");
	if (par_s) {
		int p = 5;
		if (svg_parse_preserve_aspect_ratio(par_s, &p))
			par = p;
	}
	DtkSvgMatrix tr = dtk_svg_matrix_translate(x, y);
	DtkSvgMatrix vm = viewport_matrix_for_box(0, 0, w, h, vbx, vby, vbw, vbh, par);
	DtkSvgMatrix local = dtk_svg_matrix_multiply(&tr, &vm);
	DtkSvgMatrix child_ctm = dtk_svg_matrix_multiply(ctm, &local);
	const char *overflow = svg_element_get_attr(el, "overflow");
	gboolean clip = !overflow || strcmp(overflow, "visible") != 0;
	guint8 *rect_mask = NULL;
	if (clip) {
		int sw = ctx->surface->width, sh = ctx->surface->height;
		rect_mask = g_new0(guint8, (gsize)sw * (gsize)sh);
		DtkSvgMatrix inv;
		if (dtk_svg_matrix_invert(ctm, &inv)) {
			double bx0, by0, bx1, by1;
			dtk_svg_matrix_bounds(ctm, x, y, w, h, &bx0, &by0, &bx1, &by1);
			int px0 = (int)floor(bx0), py0 = (int)floor(by0);
			int px1 = (int)ceil(bx1), py1 = (int)ceil(by1);
			if (px0 < 0) px0 = 0;
			if (py0 < 0) py0 = 0;
			if (px1 > sw) px1 = sw;
			if (py1 > sh) py1 = sh;
			for (int py = py0; py < py1; py++) {
				for (int px = px0; px < px1; px++) {
					double lx, ly;
					dtk_svg_matrix_apply(&inv, px + 0.5, py + 0.5, &lx, &ly);
					if (lx >= x && lx <= x + w && ly >= y && ly <= y + h) {
						gsize idx = (gsize)py * sw + px;
						rect_mask[idx] = ctx->clip ? ctx->clip[idx] : 255;
					}
				}
			}
		}
	}
	RenderCtx subctx = *ctx;
	subctx.clip = rect_mask;
	subctx.depth = depth + 1;
	for (guint i = 0; i < el->children->len; i++) {
		SvgElement *ch = g_ptr_array_index(el->children, i);
		render_element(&subctx, ch, &child_ctm, style, visible, depth + 1);
	}
	g_free(rect_mask);
}

static void render_use_contents(RenderCtx *ctx, SvgElement *el, SvgStyle *style,
				const DtkSvgMatrix *ctm, gboolean visible, int depth)
{
	const char *href = effective_attr(ctx, el, "href");
	if (!href || !*href)
		return;
	if (*href == '#')
		href++;
	SvgElement *target = svg_document_lookup_id(ctx->doc, href);
	if (!target) {
		char *key = g_strdup_printf("use:%s", href);
		char *msg = g_strdup_printf("use reference '#%s' does not resolve", href);
		report_render_error(ctx, key, el, GTK_SVG_ERROR_INVALID_REFERENCE, "href", msg);
		g_free(key);
		g_free(msg);
		return;
	}
	if (ctx->use_depth >= SVG_RENDER_MAX_USE_DEPTH)
		return;
	if (ctx->use_count >= (ctx->max_use_count ? ctx->max_use_count : 20000)) {
		report_render_error(ctx, "use-limit", el, GTK_SVG_ERROR_LIMITS_EXCEEDED, "href",
				    "SVG <use> expansion limit exceeded");
		return;
	}
	ctx->use_count++;
	for (int i = 0; i < ctx->use_depth; i++) {
		if (ctx->use_stack[i] == target)
			return;
	}
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	if (!(vw > 0)) vw = 100.0;
	if (!(vh > 0)) vh = 100.0;
	double x = ov_length(ctx, el, "x", vw, 0.0);
	double y = ov_length(ctx, el, "y", vh, 0.0);
	DtkSvgMatrix tr = dtk_svg_matrix_translate(x, y);
	DtkSvgMatrix base_ctm = dtk_svg_matrix_multiply(ctm, &tr);
	ctx->use_stack[ctx->use_depth++] = target;
	if (target->kind == SVG_EL_SYMBOL) {
		SvgStyle symstyle;
		compute_render_style(ctx, target, style, &symstyle);
		double uw = ov_length(ctx, el, "width", vw, vw);
		double uh = ov_length(ctx, el, "height", vh, vh);
		if (!(uw > 0)) uw = vw;
		if (!(uh > 0)) uh = vh;
		double vbx = 0, vby = 0, vbw = uw, vbh = uh;
		const char *vb = svg_element_get_attr(target, "viewBox");
		if (vb) {
			double tx, ty, tw, th;
			svg_parse_viewbox(vb, &tx, &ty, &tw, &th);
			if (tw > 0 && th > 0) {
				vbx = tx; vby = ty; vbw = tw; vbh = th;
			}
		}
		int par = 5;
		const char *par_s = svg_element_get_attr(target, "preserveAspectRatio");
		if (par_s) {
			int p = 5;
			if (svg_parse_preserve_aspect_ratio(par_s, &p))
				par = p;
		}
		DtkSvgMatrix vm = viewport_matrix_for_box(0, 0, uw, uh, vbx, vby, vbw, vbh, par);
		DtkSvgMatrix sym_ctm = dtk_svg_matrix_multiply(&base_ctm, &vm);
		const char *sym_overflow = svg_element_get_attr(target, "overflow");
		const char *use_overflow = svg_element_get_attr(el, "overflow");
		const char *ov = sym_overflow ? sym_overflow : use_overflow;
		gboolean clip = !ov || strcmp(ov, "visible") != 0;
		guint8 *mask = NULL;
		RenderCtx sctx = *ctx;
		if (clip) {
			int sw = ctx->surface->width, sh = ctx->surface->height;
			mask = g_new0(guint8, (gsize)sw * (gsize)sh);
			DtkSvgMatrix inv;
			if (dtk_svg_matrix_invert(&base_ctm, &inv)) {
				double bx0, by0, bx1, by1;
				dtk_svg_matrix_bounds(&base_ctm, 0, 0, uw, uh, &bx0, &by0, &bx1, &by1);
				int px0 = (int)floor(bx0), py0 = (int)floor(by0);
				int px1 = (int)ceil(bx1), py1 = (int)ceil(by1);
				if (px0 < 0) px0 = 0;
				if (py0 < 0) py0 = 0;
				if (px1 > sw) px1 = sw;
				if (py1 > sh) py1 = sh;
				for (int py = py0; py < py1; py++) {
					for (int px = px0; px < px1; px++) {
						double lx, ly;
						dtk_svg_matrix_apply(&inv, px + 0.5, py + 0.5, &lx, &ly);
						if (lx >= 0 && lx <= uw && ly >= 0 && ly <= uh) {
							gsize idx = (gsize)py * sw + px;
							mask[idx] = ctx->clip ? ctx->clip[idx] : 255;
						}
					}
				}
			}
			sctx.clip = mask;
		}
		for (guint i = 0; i < target->children->len; i++) {
			SvgElement *ch = g_ptr_array_index(target->children, i);
			render_element(&sctx, ch, &sym_ctm, &symstyle, visible, depth + 1);
		}
		g_free(mask);
		svg_style_clear(&symstyle);
	} else {
		render_element(ctx, target, &base_ctm, style, visible, depth + 1);
	}
	ctx->use_depth--;
}

static void render_element_contents(RenderCtx *ctx, SvgElement *el, SvgStyle *style,
				    const DtkSvgMatrix *ctm, gboolean visible, int depth)
{
	if (!el || !style || depth > SVG_RENDER_MAX_DEPTH)
		return;
	switch (el->kind) {
	case SVG_EL_ROOT:
		if (el->parent == NULL) {
			for (guint i = 0; i < el->children->len; i++) {
				SvgElement *ch = g_ptr_array_index(el->children, i);
				render_element(ctx, ch, ctm, style, visible, depth + 1);
			}
		} else {
			render_nested_svg(ctx, el, style, ctm, visible, depth);
		}
		break;
	case SVG_EL_G:
	case SVG_EL_A:
		for (guint i = 0; i < el->children->len; i++) {
			SvgElement *ch = g_ptr_array_index(el->children, i);
			render_element(ctx, ch, ctm, style, visible, depth + 1);
		}
		break;
	case SVG_EL_SWITCH: {
		for (guint i = 0; i < el->children->len; i++) {
			SvgElement *ch = g_ptr_array_index(el->children, i);
			if (ch->kind == SVG_EL_DESC || ch->kind == SVG_EL_TITLE ||
			    ch->kind == SVG_EL_METADATA || ch->kind == SVG_EL_STYLE ||
			    ch->kind == SVG_EL_ANIMATE || ch->kind == SVG_EL_SET ||
			    ch->kind == SVG_EL_ANIMATE_TRANSFORM ||
			    ch->kind == SVG_EL_ANIMATE_MOTION)
				continue;
			render_element(ctx, ch, ctm, style, visible, depth + 1);
			break;
		}
		break;
	}
	case SVG_EL_USE:
		render_use_contents(ctx, el, style, ctm, visible, depth);
		break;
	case SVG_EL_RECT:
	case SVG_EL_CIRCLE:
	case SVG_EL_ELLIPSE:
	case SVG_EL_LINE:
	case SVG_EL_POLYLINE:
	case SVG_EL_POLYGON:
	case SVG_EL_PATH: {
		GskPath *path = build_shape_path_ctx(ctx, el);
		if (!path)
			break;
		DtkSvgMatrix inv;
		if (!dtk_svg_matrix_invert(ctm, &inv)) {
			gsk_path_unref(path);
			break;
		}
		graphene_rect_t bounds;
		if (!gsk_path_get_bounds(path, &bounds))
			bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
		if (style->fill.kind != SVG_PAINT_NONE) {
			PaintSource fill_ps;
			double alpha = style->fill_opacity * style->opacity;
			prepare_paint(ctx, el, style, &style->fill, ctm, &bounds, alpha, &fill_ps);
			if (fill_ps.kind != PS_NONE)
				rasterize_path_fill(ctx, path, (GskFillRule)style->fill_rule,
						    &fill_ps, ctm, &inv, 1.0);
			paint_source_clear(&fill_ps);
		}
		if (style->stroke.kind != SVG_PAINT_NONE) {
			double width = svg_style_effective_stroke_width(style, ctx->params.weight);
			if (style->vector_effect == 1) {
				double s = dtk_svg_matrix_scale_factor(ctm);
				if (s > 0.0)
					width /= s;
			}
			if (width > 0.0) {
				PaintSource stroke_ps;
				double alpha = style->stroke_opacity * style->opacity;
				prepare_paint(ctx, el, style, &style->stroke, ctm, &bounds, alpha,
					      &stroke_ps);
				if (stroke_ps.kind != PS_NONE)
					rasterize_path_stroke(ctx, path, style, width, &stroke_ps,
							      ctm, &inv, 1.0);
				paint_source_clear(&stroke_ps);
			}
		}
		gsk_path_unref(path);
		break;
	}
	case SVG_EL_TEXT:
	case SVG_EL_TSPAN: {
		DtkSvgMatrix inv;
		if (!dtk_svg_matrix_invert(ctm, &inv))
			break;
		render_text_own(ctx, el, style, ctm, &inv, 0.0, 0.0, FALSE, 1.0, depth);
		break;
	}
	case SVG_EL_IMAGE: {
		draw_image_element(ctx, el, style, ctm, 1.0);
		break;
	}
	default:
		break;
	}
}

static void get_element_bbox(RenderCtx *ctx, SvgElement *el, graphene_rect_t *bbox)
{
	*bbox = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	if (!el)
		return;
	if (el->path) {
		if (gsk_path_get_bounds(el->path, bbox))
			return;
	}
	double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
	double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
	*bbox = GRAPHENE_RECT_INIT(0, 0, (float)(vw > 0 ? vw : 1), (float)(vh > 0 ? vh : 1));
}

static void render_element(RenderCtx *ctx, SvgElement *el, const DtkSvgMatrix *parent_ctm,
			   const SvgStyle *parent_style, gboolean parent_visible, int depth)
{
	if (!ctx || !el || depth > SVG_RENDER_MAX_DEPTH)
		return;
	switch (el->kind) {
	case SVG_EL_DEFS:
	case SVG_EL_SYMBOL:
	case SVG_EL_TITLE:
	case SVG_EL_DESC:
	case SVG_EL_STYLE:
	case SVG_EL_METADATA:
	case SVG_EL_LINEAR_GRADIENT:
	case SVG_EL_RADIAL_GRADIENT:
	case SVG_EL_STOP:
	case SVG_EL_PATTERN:
	case SVG_EL_CLIP_PATH:
	case SVG_EL_MASK:
	case SVG_EL_ANIMATE:
	case SVG_EL_ANIMATE_TRANSFORM:
	case SVG_EL_ANIMATE_MOTION:
	case SVG_EL_ANIMATE_COLOR:
	case SVG_EL_SET:
	case SVG_EL_UNKNOWN:
		return;
	default:
		break;
	}
	SvgStyle style;
	compute_render_style(ctx, el, parent_style, &style);
	DtkSvgMatrix ctm;
	compute_element_ctm(ctx, el, parent_ctm, el->path, &ctm);
	DtkSvgMatrix inv;
	if (!dtk_svg_matrix_invert(&ctm, &inv)) {
		svg_style_clear(&style);
		return;
	}
	double fade_alpha = 1.0;
	gboolean visible = compute_visibility(ctx, el, &style, parent_visible, &fade_alpha);
	if (!visible || fade_alpha <= 0.0) {
		/* CSS visibility:hidden is inherited but descendants may override
		 * it with visibility:visible. gpa-hidden containers still need
		 * traversal so gpa-visible children can opt back in. */
		gboolean is_container = el->kind == SVG_EL_G || el->kind == SVG_EL_A ||
					el->kind == SVG_EL_SWITCH || el->kind == SVG_EL_ROOT;
		if (!style.display_none && fade_alpha > 0.0 && is_container &&
		    (el->kind != SVG_EL_ROOT || el->parent != NULL)) {
			gboolean extensions = (ctx->doc->features & GTK_SVG_EXTENSIONS) != 0;
			gboolean gpa_hidden = el->has_gpa_states && extensions;
			gboolean pass_visible = !gpa_hidden && style.visibility != 0 ? TRUE : FALSE;
			if (!gpa_hidden && style.visibility != 0)
				pass_visible = TRUE;
			else if (gpa_hidden)
				pass_visible = FALSE;
			else
				pass_visible = FALSE;
			render_element_contents(ctx, el, &style, &ctm, pass_visible, depth);
		}
		svg_style_clear(&style);
		return;
	}
	gboolean is_container = el->kind == SVG_EL_G || el->kind == SVG_EL_A ||
				el->kind == SVG_EL_SWITCH || el->kind == SVG_EL_USE ||
				el->kind == SVG_EL_ROOT;
	double group_alpha = style.opacity * fade_alpha;
	gboolean has_clip = style.clip_path && *style.clip_path;
	gboolean has_mask = style.mask && *style.mask;
	gboolean need_group = has_clip || has_mask || (is_container && group_alpha < 0.999999);
	if (el->kind == SVG_EL_IMAGE || el->kind == SVG_EL_TEXT || el->kind == SVG_EL_TSPAN) {
		/* opacity of leaf images/text is folded into their paint alpha */
	}
	if (need_group) {
		DtkPaintSurface *temp = dtk_paint_surface_new(ctx->surface->width,
							      ctx->surface->height,
							      DTK_PAINT_ARGB8888);
		dtk_paint_surface_clear(temp, 0);
		RenderCtx subctx = *ctx;
		subctx.surface = temp;
		subctx.clip = NULL;
		subctx.depth = depth + 1;
		SvgStyle inner = style;
		inner.opacity = 1.0;
		guint8 *mask = NULL;
		if (has_clip) {
			const char *id = NULL;
			if (parse_url_attr_id(style.clip_path, &id)) {
				SvgElement *clip_el = svg_document_lookup_id(ctx->doc, id);
				if (clip_el && clip_el->kind == SVG_EL_CLIP_PATH) {
					graphene_rect_t bbox;
					get_element_bbox(ctx, el, &bbox);
					mask = build_clip_mask(ctx, clip_el, &ctm, &bbox);
				} else {
					char *key = g_strdup_printf("clip:%s", id);
					char *msg = g_strdup_printf("clip-path '#%s' does not resolve", id);
					report_render_error(ctx, key, el,
							    GTK_SVG_ERROR_INVALID_REFERENCE,
							    "clip-path", msg);
					g_free(key); g_free(msg);
				}
			}
		}
		if (has_mask) {
			const char *id = NULL;
			if (parse_url_attr_id(style.mask, &id)) {
				SvgElement *mask_el = svg_document_lookup_id(ctx->doc, id);
				if (mask_el && mask_el->kind == SVG_EL_MASK) {
					graphene_rect_t bbox;
					get_element_bbox(ctx, el, &bbox);
					guint8 *mm = build_mask_mask(ctx, mask_el, &ctm, &bbox, &inner);
					if (mm) {
						if (mask) {
							gsize n = (gsize)ctx->surface->width *
								  (gsize)ctx->surface->height;
							guint8 *comb = intersect_masks(mask, mm, n);
							g_free(mask);
							g_free(mm);
							mask = comb;
						} else {
							mask = mm;
						}
					}
				} else {
					char *msg = g_strdup_printf("mask '#%s' does not resolve", id);
					char *key = g_strdup_printf("mask:%s", id);
					report_render_error(ctx, key, el,
							    GTK_SVG_ERROR_INVALID_REFERENCE,
							    "mask", msg);
					g_free(key); g_free(msg);
				}
			}
		}
		render_element_contents(&subctx, el, &inner, &ctm, visible, depth);
		composite_surface(ctx, temp, mask, group_alpha);
		g_free(mask);
		dtk_paint_surface_free(temp);
	} else {
		style.opacity = group_alpha;
		render_element_contents(ctx, el, &style, &ctm, visible, depth);
	}
	svg_style_clear(&style);
}

/* ------------------------------------------------------------------ */
/* Public entry points (internal)                                      */
/* ------------------------------------------------------------------ */

static void render_ctx_init(RenderCtx *ctx, SvgDocument *doc, DtkPaintSurface *surface,
			    const SvgRenderParams *params)
{
	memset(ctx, 0, sizeof(*ctx));
	ctx->doc = doc;
	ctx->params = *params;
	ctx->surface = surface;
	ctx->max_use_count = 20000;
	ctx->n_palette = 5;
	svg_default_symbolic_colors(ctx->palette);
	if (params->colors) {
		for (gsize i = 0; i < params->n_colors && i < 5; i++)
			ctx->palette[i] = params->colors[i];
	}
	ctx->reported = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	ctx->image_cache = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
						 (GDestroyNotify)dtk_paint_surface_free);
	build_anim_overrides(ctx);
}

static void render_ctx_clear(RenderCtx *ctx)
{
	if (ctx->anim)
		g_hash_table_destroy(ctx->anim);
	if (ctx->reported)
		g_hash_table_destroy(ctx->reported);
	if (ctx->image_cache)
		g_hash_table_destroy(ctx->image_cache);
	ctx->anim = NULL;
	ctx->reported = NULL;
	ctx->image_cache = NULL;
}

void svg_document_render(SvgDocument *doc, DtkPaintSurface *surface,
			 const SvgRenderParams *params)
{
	if (!doc || !surface || !params)
		return;
	dtk_paint_surface_clear(surface, 0);
	SvgElement *root = doc->root;
	if (!root || root->kind != SVG_EL_ROOT)
		return;
	RenderCtx ctx;
	render_ctx_init(&ctx, doc, surface, params);
	double W = surface->width, H = surface->height;
	if (W <= 0 || H <= 0) {
		render_ctx_clear(&ctx);
		return;
	}
	double vbx = 0, vby = 0, vbw, vbh;
	if (doc->has_viewbox && doc->viewbox_w > 0 && doc->viewbox_h > 0) {
		vbx = doc->viewbox_x; vby = doc->viewbox_y;
		vbw = doc->viewbox_w; vbh = doc->viewbox_h;
	} else {
		vbw = doc->width; vbh = doc->height;
		if (!(vbw > 0) && !(vbh > 0)) {
			vbw = W; vbh = H;
		} else if (!(vbw > 0)) {
			vbw = vbh * (W / H);
		} else if (!(vbh > 0)) {
			vbh = vbw * (H / W);
		}
	}
	int par = doc->has_preserve_aspect ? doc->preserve_aspect_ratio : 5;
	DtkSvgMatrix vm = viewport_matrix_for_box(0, 0, W, H, vbx, vby, vbw, vbh, par);
	render_element(&ctx, root, &vm, NULL, TRUE, 0);
	render_ctx_clear(&ctx);
}

static gboolean element_fade_running(RenderCtx *ctx, SvgElement *el, double elapsed_since_change)
{
	if (!el)
		return FALSE;
	if (el->has_gpa_states && (ctx->doc->features & GTK_SVG_EXTENSIONS) &&
	    ctx->params.prev_state != ctx->params.state) {
		const char *tt = svg_element_get_attr(el, "gpa:transition-type");
		if (tt && !strcmp(tt, "fade")) {
			gboolean cur = (el->gpa_states & state_bit(ctx->params.state)) != 0;
			gboolean prev = (el->gpa_states & state_bit(ctx->params.prev_state)) != 0;
			if (cur != prev) {
				double dur_us = 0, delay_us = 0;
				const char *ds = svg_element_get_attr(el, "gpa:transition-duration");
				if (ds)
					svg_parse_time_us(ds, &dur_us, NULL);
				const char *dls = svg_element_get_attr(el, "gpa:transition-delay");
				if (dls)
					svg_parse_time_us(dls, &delay_us, NULL);
				if (dur_us > 0 && elapsed_since_change < delay_us + dur_us)
					return TRUE;
			}
		}
	}
	for (guint i = 0; i < el->children->len; i++) {
		if (element_fade_running(ctx, g_ptr_array_index(el->children, i), elapsed_since_change))
			return TRUE;
	}
	return FALSE;
}

gboolean svg_document_has_running_animations(SvgDocument *doc, const SvgRenderParams *params)
{
	if (!doc || !params || !params->playing)
		return FALSE;
	if (!(doc->features & GTK_SVG_ANIMATIONS) || !params->animations)
		return FALSE;
	double elapsed = (double)params->time_us - (double)params->load_time_us;
	if (doc->has_animations) {
		for (guint i = 0; i < doc->animations->len; i++) {
			SvgAnimation *a = g_ptr_array_index(doc->animations, i);
			if (!(a->dur_us > 0.0))
				continue;
			double local;
			if (a->begin_statechange) {
				if (!(a->sc_enter_states & state_bit(params->state)))
					continue;
				if (a->sc_leave_states &&
				    !(a->sc_leave_states & state_bit(params->prev_state)))
					continue;
				local = (double)params->time_us -
					((double)params->state_change_us + a->sc_offset_us);
			} else {
				if (a->begin_indefinite)
					continue;
				local = elapsed - a->begin_offset_us;
			}
			if (a->repeat_count <= 0.0 && !a->repeat_indefinite)
				continue;
			double total = a->repeat_indefinite ? -1.0 : a->dur_us * a->repeat_count;
			if (local < 0.0)
				return TRUE;
			if (total < 0.0 || local < total - 0.5)
				return TRUE;
		}
	}
	RenderCtx ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.doc = doc;
	ctx.params = *params;
	double elapsed_sc = (double)params->time_us - (double)params->state_change_us;
	if (doc->root && elapsed_sc >= 0.0 && element_fade_running(&ctx, doc->root, elapsed_sc))
		return TRUE;
	return FALSE;
}

void svg_document_find_links(SvgDocument *doc, GPtrArray *out)
{
	if (!doc || !doc->root || !out)
		return;
	/* Iterative DFS over the tree */
	GPtrArray *stack = g_ptr_array_new();
	g_ptr_array_add(stack, doc->root);
	while (stack->len > 0) {
		SvgElement *el = g_ptr_array_index(stack, stack->len - 1);
		g_ptr_array_remove_index(stack, stack->len - 1);
		if (el->kind == SVG_EL_A) {
			const char *href = svg_element_get_attr(el, "href");
			if (href && *href)
				g_ptr_array_add(out, el);
		}
		for (guint i = el->children->len; i > 0; i--)
			g_ptr_array_add(stack, g_ptr_array_index(el->children, i - 1));
	}
	g_ptr_array_free(stack, TRUE);
}

/* ------------------------------------------------------------------ */
/* Hit testing                                                         */
/* ------------------------------------------------------------------ */

static gboolean pick_element(RenderCtx *ctx, SvgElement *el, const DtkSvgMatrix *parent_ctm,
			     const SvgStyle *parent_style, gboolean parent_visible,
			     double px, double py, SvgElement **best, double *out_x, double *out_y)
{
	if (!el || ctx->depth > SVG_RENDER_MAX_DEPTH)
		return FALSE;
	switch (el->kind) {
	case SVG_EL_DEFS:
	case SVG_EL_SYMBOL:
	case SVG_EL_TITLE:
	case SVG_EL_DESC:
	case SVG_EL_STYLE:
	case SVG_EL_METADATA:
	case SVG_EL_LINEAR_GRADIENT:
	case SVG_EL_RADIAL_GRADIENT:
	case SVG_EL_STOP:
	case SVG_EL_PATTERN:
	case SVG_EL_CLIP_PATH:
	case SVG_EL_MASK:
	case SVG_EL_ANIMATE:
	case SVG_EL_ANIMATE_TRANSFORM:
	case SVG_EL_ANIMATE_MOTION:
	case SVG_EL_ANIMATE_COLOR:
	case SVG_EL_SET:
	case SVG_EL_UNKNOWN:
		return FALSE;
	default:
		break;
	}
	SvgStyle style;
	compute_render_style(ctx, el, parent_style, &style);
	double fade_alpha = 1.0;
	gboolean visible = compute_visibility(ctx, el, &style, parent_visible, &fade_alpha);
	if (!visible || fade_alpha <= 0.0) {
		svg_style_clear(&style);
		return FALSE;
	}
	DtkSvgMatrix ctm;
	compute_element_ctm(ctx, el, parent_ctm, el->path, &ctm);
	DtkSvgMatrix inv;
	if (!dtk_svg_matrix_invert(&ctm, &inv)) {
		svg_style_clear(&style);
		return FALSE;
	}
	double lx, ly;
	dtk_svg_matrix_apply(&inv, px, py, &lx, &ly);
	gboolean hit = FALSE;
	gboolean own_hit = FALSE;
	ctx->depth++;
	switch (el->kind) {
	case SVG_EL_ROOT: {
		if (el->parent == NULL) {
			for (guint i = el->children->len; i > 0 && !hit; i--) {
				SvgElement *ch = g_ptr_array_index(el->children, i - 1);
				hit = pick_element(ctx, ch, &ctm, &style, visible, px, py, best, out_x,
						   out_y);
			}
		} else {
			double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
			double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
			if (!(vw > 0)) vw = 100.0;
			if (!(vh > 0)) vh = 100.0;
			double x = ov_length(ctx, el, "x", vw, 0.0);
			double y = ov_length(ctx, el, "y", vh, 0.0);
			double w = ov_length(ctx, el, "width", vw, vw);
			double h = ov_length(ctx, el, "height", vh, vh);
			double vbx = 0, vby = 0, vbw = w, vbh = h;
			const char *vb = svg_element_get_attr(el, "viewBox");
			if (vb) {
				double tx, ty, tw, th;
				svg_parse_viewbox(vb, &tx, &ty, &tw, &th);
				if (tw > 0 && th > 0) { vbx = tx; vby = ty; vbw = tw; vbh = th; }
			}
			int par = 5;
			const char *ps = svg_element_get_attr(el, "preserveAspectRatio");
			if (ps) {
				int p = 5;
				if (svg_parse_preserve_aspect_ratio(ps, &p)) par = p;
			}
			DtkSvgMatrix tr = dtk_svg_matrix_translate(x, y);
			DtkSvgMatrix vm = viewport_matrix_for_box(0, 0, w, h, vbx, vby, vbw, vbh, par);
			DtkSvgMatrix local = dtk_svg_matrix_multiply(&tr, &vm);
			DtkSvgMatrix child_ctm = dtk_svg_matrix_multiply(&ctm, &local);
			for (guint i = el->children->len; i > 0 && !hit; i--) {
				SvgElement *ch = g_ptr_array_index(el->children, i - 1);
				hit = pick_element(ctx, ch, &child_ctm, &style, visible, px, py, best,
						   out_x, out_y);
			}
		}
		break;
	}
	case SVG_EL_G:
	case SVG_EL_A:
		for (guint i = el->children->len; i > 0 && !hit; i--) {
			SvgElement *ch = g_ptr_array_index(el->children, i - 1);
			hit = pick_element(ctx, ch, &ctm, &style, visible, px, py, best, out_x, out_y);
		}
		break;
	case SVG_EL_SWITCH: {
		for (guint i = 0; i < el->children->len; i++) {
			SvgElement *ch = g_ptr_array_index(el->children, i);
			if (ch->kind == SVG_EL_TITLE || ch->kind == SVG_EL_DESC ||
			    ch->kind == SVG_EL_STYLE || ch->kind == SVG_EL_METADATA)
				continue;
			hit = pick_element(ctx, ch, &ctm, &style, visible, px, py, best, out_x, out_y);
			break;
		}
		break;
	}
	case SVG_EL_USE: {
		const char *href = effective_attr(ctx, el, "href");
		if (href && *href) {
			if (*href == '#')
				href++;
			SvgElement *target = svg_document_lookup_id(ctx->doc, href);
			if (target && ctx->use_depth < SVG_RENDER_MAX_USE_DEPTH &&
			    ctx->use_count < (ctx->max_use_count ? ctx->max_use_count : 20000)) {
				ctx->use_count++;
				gboolean cycle = FALSE;
				for (int i = 0; i < ctx->use_depth; i++) {
					if (ctx->use_stack[i] == target)
						cycle = TRUE;
				}
				if (!cycle) {
					double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w :
										 ctx->doc->width;
					double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h :
										 ctx->doc->height;
					if (!(vw > 0)) vw = 100.0;
					if (!(vh > 0)) vh = 100.0;
					double x = ov_length(ctx, el, "x", vw, 0.0);
					double y = ov_length(ctx, el, "y", vh, 0.0);
					DtkSvgMatrix tr = dtk_svg_matrix_translate(x, y);
					DtkSvgMatrix base = dtk_svg_matrix_multiply(&ctm, &tr);
					ctx->use_stack[ctx->use_depth++] = target;
					if (target->kind == SVG_EL_SYMBOL) {
						SvgStyle symstyle;
						compute_render_style(ctx, target, &style, &symstyle);
						double uw = ov_length(ctx, el, "width", vw, vw);
						double uh = ov_length(ctx, el, "height", vh, vh);
						double vbx = 0, vby = 0, vbw = uw, vbh = uh;
						const char *vb = svg_element_get_attr(target, "viewBox");
						if (vb) {
							double tx, ty, tw, th;
							svg_parse_viewbox(vb, &tx, &ty, &tw, &th);
							if (tw > 0 && th > 0) {
								vbx = tx; vby = ty; vbw = tw; vbh = th;
							}
						}
						int par = 5;
						const char *ps = svg_element_get_attr(target, "preserveAspectRatio");
						if (ps) {
							int p = 5;
							if (svg_parse_preserve_aspect_ratio(ps, &p)) par = p;
						}
						DtkSvgMatrix vm = viewport_matrix_for_box(0, 0, uw, uh,
											  vbx, vby, vbw, vbh, par);
						DtkSvgMatrix sctm = dtk_svg_matrix_multiply(&base, &vm);
						for (guint i = target->children->len; i > 0 && !hit; i--) {
							SvgElement *ch = g_ptr_array_index(target->children, i - 1);
							hit = pick_element(ctx, ch, &sctm, &symstyle,
									   visible, px, py, best, out_x, out_y);
						}
						svg_style_clear(&symstyle);
					} else {
						hit = pick_element(ctx, target, &base, &style, visible,
								   px, py, best, out_x, out_y);
					}
					ctx->use_depth--;
				}
			}
		}
		break;
	}
	case SVG_EL_RECT:
	case SVG_EL_CIRCLE:
	case SVG_EL_ELLIPSE:
	case SVG_EL_LINE:
	case SVG_EL_POLYLINE:
	case SVG_EL_POLYGON:
	case SVG_EL_PATH: {
		GskPath *path = build_shape_path_ctx(ctx, el);
		if (path) {
			graphene_point_t pt = { (float)lx, (float)ly };
			if (style.fill.kind != SVG_PAINT_NONE &&
			    gsk_path_in_fill(path, &pt, (GskFillRule)style.fill_rule))
				hit = TRUE;
			if (!hit && style.stroke.kind != SVG_PAINT_NONE) {
				double width = svg_style_effective_stroke_width(&style,
										ctx->params.weight);
				if (style.vector_effect == 1) {
					double s = dtk_svg_matrix_scale_factor(&ctm);
					if (s > 0) width /= s;
				}
				GskPathPoint cp;
				float dist = 0;
				if (gsk_path_get_closest_point(path, &pt,
							       (float)(width * 0.5 + 1.0),
							       &cp, &dist))
					hit = TRUE;
			}
			gsk_path_unref(path);
			if (hit)
				own_hit = TRUE;
		}
		break;
	}
	case SVG_EL_TEXT:
	case SVG_EL_TSPAN: {
		double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
		double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
		if (!(vw > 0)) vw = 100.0;
		if (!(vh > 0)) vh = 100.0;
		double x = ov_length(ctx, el, "x", vw, 0.0);
		double y = ov_length(ctx, el, "y", vh, 0.0);
		int tw = 0, th = 0;
		const char *txt = el->text ? el->text : "";
		dtk_text_measure_styled(style.font_size, style.font_weight, style.font_italic,
					style.font_monospace, txt, -1, &tw, &th);
		if (style.text_anchor == 1) x -= tw / 2.0;
		else if (style.text_anchor == 2) x -= tw;
		if (lx >= x && lx <= x + tw && ly >= y - th && ly <= y + th * 0.5)
			hit = TRUE;
		if (hit)
			own_hit = TRUE;
		break;
	}
	case SVG_EL_IMAGE: {
		double vw = ctx->doc->has_viewbox ? ctx->doc->viewbox_w : ctx->doc->width;
		double vh = ctx->doc->has_viewbox ? ctx->doc->viewbox_h : ctx->doc->height;
		if (!(vw > 0)) vw = 100.0;
		if (!(vh > 0)) vh = 100.0;
		double x = ov_length(ctx, el, "x", vw, 0.0);
		double y = ov_length(ctx, el, "y", vh, 0.0);
		double w = ov_length(ctx, el, "width", vw, 0.0);
		double h = ov_length(ctx, el, "height", vh, 0.0);
		if (w > 0 && h > 0 && lx >= x && lx <= x + w && ly >= y && ly <= y + h)
			hit = TRUE;
		if (hit)
			own_hit = TRUE;
		break;
	}
	default:
		break;
	}
	ctx->depth--;
	if (hit && own_hit) {
		if (best)
			*best = el;
		if (out_x)
			*out_x = lx;
		if (out_y)
			*out_y = ly;
	}
	svg_style_clear(&style);
	return hit;
}

SvgElement *svg_document_pick(SvgDocument *doc, double x, double y, const SvgRenderParams *params,
			      double *out_x, double *out_y)
{
	if (!doc || !doc->root || !params)
		return NULL;
	SvgElement *root = doc->root;
	if (root->kind != SVG_EL_ROOT)
		return NULL;
	RenderCtx ctx;
	render_ctx_init(&ctx, doc, NULL, params);
	SvgElement *best = NULL;
	double W = params->width, H = params->height;
	if (W > 0 && H > 0) {
		double vbx = 0, vby = 0, vbw, vbh;
		if (doc->has_viewbox && doc->viewbox_w > 0 && doc->viewbox_h > 0) {
			vbx = doc->viewbox_x; vby = doc->viewbox_y;
			vbw = doc->viewbox_w; vbh = doc->viewbox_h;
		} else {
			vbw = doc->width; vbh = doc->height;
			if (!(vbw > 0) && !(vbh > 0)) { vbw = W; vbh = H; }
			else if (!(vbw > 0)) vbw = vbh * (W / H);
			else if (!(vbh > 0)) vbh = vbw * (H / W);
		}
		int par = doc->has_preserve_aspect ? doc->preserve_aspect_ratio : 5;
		DtkSvgMatrix vm = viewport_matrix_for_box(0, 0, W, H, vbx, vby, vbw, vbh, par);
		pick_element(&ctx, root, &vm, NULL, TRUE, x, y, &best, out_x, out_y);
	}
	render_ctx_clear(&ctx);
	return best;
}
