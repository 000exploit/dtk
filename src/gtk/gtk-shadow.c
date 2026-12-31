/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * CSS box-shadow parsing helpers/rasterizer and cached widget shadow
 * layers.  Shadow extents follow GTK's CSS blur-to-pixel mapping (triple
 * box blur approximation) so window margins line up with upstream GTK 4 /
 * libadwaita CSD.  Shadows are rasterized into a reusable DtkLayer only
 * when the widget size, corner radius or shadow list changes; snapshots
 * just composite the cached premultiplied layer.
 */
#include "gtk-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <string.h>

#define DTK_GAUSSIAN_SCALE_FACTOR 1.8799712059732504
#define DTK_SHADOW_BLUR_SCALE 2.8199568089598756

static guint64 shadow_render_count;

guint64 dtk_shadow_render_count(void)
{
	return shadow_render_count;
}

static int shadow_blur_extent(float blur)
{
	double r = (double)(blur > 0.0f ? blur : 0.0f) / 2.0;
	return (int)floor(r * DTK_SHADOW_BLUR_SCALE + 0.5);
}

void dtk_css_shadow_extents(const DtkCssStyle *style, int *left, int *top, int *right,
			    int *bottom)
{
	int l = 0, t = 0, r = 0, b = 0;
	if (style) {
		for (guint i = 0; i < style->n_shadows; i++) {
			const DtkCssShadow *sh = &style->shadows[i];
			if (sh->inset)
				continue;
			int blur = shadow_blur_extent(sh->blur);
			double spread = sh->spread;
			double dx = sh->offset_x;
			double dy = sh->offset_y;
			int sl = (int)ceil((double)blur + spread - dx);
			int sr = (int)ceil((double)blur + spread + dx);
			int st = (int)ceil((double)blur + spread - dy);
			int sb = (int)ceil((double)blur + spread + dy);
			if (sl > l)
				l = sl;
			if (sr > r)
				r = sr;
			if (st > t)
				t = st;
			if (sb > b)
				b = sb;
		}
	}
	if (l < 0)
		l = 0;
	if (t < 0)
		t = 0;
	if (r < 0)
		r = 0;
	if (b < 0)
		b = 0;
	if (left)
		*left = l;
	if (top)
		*top = t;
	if (right)
		*right = r;
	if (bottom)
		*bottom = b;
}

/* Coverage of one pixel centre (px+0.5, py+0.5) for a rounded rect. */
static guint8 mask_rounded_coverage_radii(int px, int py, float x, float y, float w,
					  float h, const float radii[4])
{
	float cov = dtk_rounded_rect_coverage((float)px + 0.5f, (float)py + 0.5f, x, y,
					      w, h, radii);
	if (cov <= 0.0f)
		return 0;
	if (cov >= 1.0f)
		return 255;
	return (guint8)lrintf(cov * 255.0f);
}

/* Build coverage mask of a rounded rect into @mask (layer dimensions). */
static void mask_fill_rounded_radii(uint8_t *mask, int width, int height, float x,
				    float y, float w, float h, const float radii[4])
{
	if (!mask || w <= 0.0f || h <= 0.0f)
		return;
	int x0 = (int)floorf(x) - 1;
	int y0 = (int)floorf(y) - 1;
	int x1 = (int)ceilf(x + w) + 1;
	int y1 = (int)ceilf(y + h) + 1;
	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > width)
		x1 = width;
	if (y1 > height)
		y1 = height;
	if (x1 <= x0 || y1 <= y0)
		return;
	for (int py = y0; py < y1; py++) {
		uint8_t *row = mask + (gsize)py * (gsize)width;
		for (int px = x0; px < x1; px++)
			row[px] = mask_rounded_coverage_radii(px, py, x, y, w, h, radii);
	}
}

static void blur_xspan(uint8_t *row, uint8_t *tmp, int width, int d, int shift)
{
	int offset = (d % 2 == 1) ? d / 2 : (d - shift) / 2;
	int sum = 0;
	for (int i = -d + offset; i < width + offset; i++) {
		if (i >= 0 && i < width)
			sum += row[i];
		if (i >= offset) {
			if (i >= d)
				sum -= row[i - d];
			tmp[i - offset] = (uint8_t)((sum + d / 2) / d);
		}
	}
	memcpy(row, tmp, (gsize)width);
}

static void blur_rows(uint8_t *buffer, uint8_t *row_tmp, int width, int height, int d)
{
	if (d <= 1)
		return;
	for (int y = 0; y < height; y++) {
		uint8_t *row = buffer + (gsize)y * (gsize)width;
		if (d % 2 == 1) {
			blur_xspan(row, row_tmp, width, d, 0);
			blur_xspan(row, row_tmp, width, d, 0);
			blur_xspan(row, row_tmp, width, d, 0);
		} else {
			blur_xspan(row, row_tmp, width, d, 1);
			blur_xspan(row, row_tmp, width, d, -1);
			blur_xspan(row, row_tmp, width, d + 1, 0);
		}
	}
}

static void blur_flip(uint8_t *dst, const uint8_t *src, int width, int height)
{
	for (int x = 0; x < width; x++)
		for (int y = 0; y < height; y++)
			dst[(gsize)x * (gsize)height + (gsize)y] =
				src[(gsize)y * (gsize)width + (gsize)x];
}

/* Separable triple box blur in place on @mask (width x height).  Mirrors
 * the upstream GSK blur approximation so shadow falloff matches GTK. */
static void mask_blur(uint8_t *mask, int width, int height, float blur)
{
	if (blur <= 0.0f || width <= 0 || height <= 0)
		return;
	double r = (double)blur / 2.0;
	if (r <= 1.0)
		return;
	int d = (int)(DTK_GAUSSIAN_SCALE_FACTOR * r);
	if (d <= 1)
		return;
	gsize pixels = (gsize)width * (gsize)height;
	uint8_t *tmp = g_try_malloc(pixels);
	if (!tmp)
		return;
	int maxdim = width > height ? width : height;
	uint8_t *row_tmp = g_try_malloc((gsize)maxdim);
	if (!row_tmp) {
		g_free(tmp);
		return;
	}
	/* Horizontal pass. */
	blur_rows(mask, row_tmp, width, height, d);
	/* Vertical pass via transpose. */
	blur_flip(tmp, mask, width, height);
	blur_rows(tmp, row_tmp, height, width, d);
	blur_flip(mask, tmp, height, width);
	g_free(row_tmp);
	g_free(tmp);
}

static inline guint32 shadow_blend_pixel(guint32 d, guint32 m, guint32 color)
{
	if (!m)
		return d;
	guint32 ca = color >> 24;
	guint32 sa = (m * ca + 127u) / 255u;
	if (!sa)
		return d;
	guint32 cr = (color >> 16) & 0xffu;
	guint32 cg = (color >> 8) & 0xffu;
	guint32 cb = color & 0xffu;
	/* Premultiplied source color: straight RGB * color alpha * coverage. */
	guint32 src_r = (cr * sa + 127u) / 255u;
	guint32 src_g = (cg * sa + 127u) / 255u;
	guint32 src_b = (cb * sa + 127u) / 255u;
	guint32 inv = 255u - sa;
	guint32 dr = (d >> 16) & 0xffu;
	guint32 dg = (d >> 8) & 0xffu;
	guint32 db = d & 0xffu;
	guint32 da = d >> 24;
	guint32 orr = src_r + (dr * inv + 127u) / 255u;
	guint32 og = src_g + (dg * inv + 127u) / 255u;
	guint32 ob = src_b + (db * inv + 127u) / 255u;
	guint32 oa = sa + (da * inv + 127u) / 255u;
	if (orr > 255u)
		orr = 255u;
	if (og > 255u)
		og = 255u;
	if (ob > 255u)
		ob = 255u;
	if (oa > 255u)
		oa = 255u;
	return (oa << 24) | (orr << 16) | (og << 8) | ob;
}

static void shadow_composite_mask(DtkPaintSurface *surface, const uint8_t *mask,
				  guint32 color, const uint8_t *clip_mask)
{
	if (!surface || !surface->pixels || !mask)
		return;
	if ((color >> 24) == 0)
		return;
	int width = surface->width;
	int height = surface->height;
	for (int y = 0; y < height; y++) {
		const uint8_t *mrow = mask + (gsize)y * (gsize)width;
		const uint8_t *crow = clip_mask ? clip_mask + (gsize)y * (gsize)width : NULL;
		guint32 *drow = (guint32 *)(void *)(surface->pixels +
						    (gsize)y * (gsize)surface->stride);
		for (int x = 0; x < width; x++) {
			guint32 m = mrow[x];
			if (crow)
				m = (m * crow[x] + 127u) / 255u;
			if (!m)
				continue;
			drow[x] = shadow_blend_pixel(drow[x], m, color);
		}
	}
}

/* Composite a full-size shadow mask into a packed 3x3 tile cache surface:
 * corners sample their exact mask pixels, edges sample the uniform middle
 * row/column of the mask, and the 1-pixel center row/column is not stored. */
static void shadow_composite_mask_tiled(DtkPaintSurface *tiles, int lw, int lh,
					int cl, int ct, int cr, int cb,
					const uint8_t *mask, guint32 color,
					float box_x, float box_y, float box_w,
					float box_h, const float radii[4])
{
	if (!tiles || !tiles->pixels || !mask || (color >> 24) == 0)
		return;
	int tx_cr_start = cl + 1;
	int ty_cb_start = ct + 1;
	for (int ty = 0; ty < tiles->height; ty++) {
		int sy = ty == ct ? lh / 2 : (ty < ct ? ty : lh - cb + (ty - ty_cb_start));
		guint32 *drow = (guint32 *)(void *)(tiles->pixels + (gsize)ty * tiles->stride);
		const uint8_t *mrow = mask + (gsize)sy * (gsize)lw;
		for (int tx = 0; tx < tiles->width; tx++) {
			int sx = tx == cl ? lw / 2 :
				 (tx < cl ? tx : lw - cr + (tx - tx_cr_start));
			guint32 m = mrow[sx];
			if (!m)
				continue;
			/* CSS outer shadows are clipped out inside the border box;
			 * only evaluate the inner mask at the few tile samples. */
			guint32 inner = mask_rounded_coverage_radii(sx, sy, box_x, box_y,
								     box_w, box_h, radii);
			if (inner)
				m = (m * (255u - inner) + 127u) / 255u;
			if (!m)
				continue;
			drow[tx] = shadow_blend_pixel(drow[tx], m, color);
		}
	}
}

static void shadow_render_surface_common(DtkPaintSurface *surface, gboolean tiled,
					 int lw, int lh, int cl, int ct, int cr,
					 int cb, float box_x, float box_y,
					 float box_w, float box_h,
					 const float radii[4],
					 const DtkCssShadow *shadows, guint n_shadows)
{
	if (!surface || !shadows || n_shadows == 0)
		return;
	int width = tiled ? lw : surface->width;
	int height = tiled ? lh : surface->height;
	gsize pixels = (gsize)width * (gsize)height;
	uint8_t *mask = g_try_malloc(pixels);
	if (!mask)
		return;
	uint8_t *inner = NULL;
	guint outer_count = 0;
	for (guint i = 0; i < n_shadows; i++) {
		if (!shadows[i].inset)
			outer_count++;
	}
	if (outer_count > 0 && !tiled) {
		inner = g_try_malloc(pixels);
		if (inner) {
			memset(inner, 0, pixels);
			mask_fill_rounded_radii(inner, width, height, box_x, box_y,
						box_w, box_h, radii);
		}
	}
	for (guint i = 0; i < n_shadows; i++) {
		const DtkCssShadow *sh = &shadows[i];
		if ((sh->color >> 24) == 0)
			continue;
		memset(mask, 0, pixels);
		float sx = box_x + sh->offset_x - sh->spread;
		float sy = box_y + sh->offset_y - sh->spread;
		float sw = box_w + 2.0f * sh->spread;
		float shh = box_h + 2.0f * sh->spread;
		float sr[4];
		for (int ci = 0; ci < 4; ci++)
			sr[ci] = radii[ci] + sh->spread;
		if (sh->inset) {
			/* Inner shadow: blur the shifted/shrunk hole, invert it and
			 * clip to the outer rounded box. */
			float hx = box_x + sh->offset_x + sh->spread;
			float hy = box_y + sh->offset_y + sh->spread;
			float hw = box_w - 2.0f * sh->spread;
			float hh = box_h - 2.0f * sh->spread;
			float hr[4];
			for (int ci = 0; ci < 4; ci++) {
				hr[ci] = radii[ci] - sh->spread;
				if (hr[ci] < 0.0f)
					hr[ci] = 0.0f;
			}
			mask_fill_rounded_radii(mask, width, height, hx, hy, hw, hh, hr);
			mask_blur(mask, width, height, sh->blur);
			uint8_t *outer = g_try_malloc(pixels);
			if (!outer)
				continue;
			memset(outer, 0, pixels);
			mask_fill_rounded_radii(outer, width, height, box_x, box_y, box_w,
						box_h, radii);
			for (gsize p = 0; p < pixels; p++) {
				guint32 v = 255u - mask[p];
				mask[p] = (uint8_t)((v * outer[p] + 127u) / 255u);
			}
			g_free(outer);
			if (tiled)
				shadow_composite_mask_tiled(surface, lw, lh, cl, ct, cr, cb,
							    mask, sh->color, box_x,
							    box_y, box_w, box_h, radii);
			else
				shadow_composite_mask(surface, mask, sh->color, NULL);
			continue;
		}
		mask_fill_rounded_radii(mask, width, height, sx, sy, sw, shh, sr);
		mask_blur(mask, width, height, sh->blur);
		if (inner) {
			/* CSS outer shadows are clipped out inside the border box. */
			for (gsize p = 0; p < pixels; p++) {
				if (inner[p])
					mask[p] = (uint8_t)((mask[p] * (255u - inner[p]) + 127u) / 255u);
			}
		}
		if (tiled)
			shadow_composite_mask_tiled(surface, lw, lh, cl, ct, cr, cb, mask,
						    sh->color, box_x, box_y, box_w,
						    box_h, radii);
		else
			shadow_composite_mask(surface, mask, sh->color, NULL);
	}
	g_free(inner);
	g_free(mask);
}

static void shadow_render_surface(DtkPaintSurface *surface, float box_x, float box_y,
				  float box_w, float box_h, const float radii[4],
				  const DtkCssShadow *shadows, guint n_shadows)
{
	shadow_render_surface_common(surface, FALSE, 0, 0, 0, 0, 0, 0, box_x, box_y,
				     box_w, box_h, radii, shadows, n_shadows);
}

static void shadow_render_surface_tiled(DtkPaintSurface *surface, int lw, int lh,
					int cl, int ct, int cr, int cb, float box_x,
					float box_y, float box_w, float box_h,
					const float radii[4],
					const DtkCssShadow *shadows, guint n_shadows)
{
	shadow_render_surface_common(surface, TRUE, lw, lh, cl, ct, cr, cb, box_x, box_y,
				     box_w, box_h, radii, shadows, n_shadows);
}

static guint64 shadow_sig_hash(guint64 h, guint32 v)
{
	h ^= v;
	return h * 1099511628211ULL;
}

static guint64 shadow_style_signature(int lw, int lh, const float radii[4],
				       const DtkCssShadow *shadows, guint n)
{
	guint64 h = 1469598103934665603ULL;
	h = shadow_sig_hash(h, (guint32)lw);
	h = shadow_sig_hash(h, (guint32)lh);
	for (int ci = 0; ci < 4; ci++) {
		guint32 rbits = 0;
		memcpy(&rbits, &radii[ci], sizeof(rbits));
		h = shadow_sig_hash(h, rbits);
	}
	h = shadow_sig_hash(h, n);
	for (guint i = 0; i < n; i++) {
		const DtkCssShadow *sh = &shadows[i];
		guint32 bits;
		memcpy(&bits, &sh->offset_x, sizeof(bits));
		h = shadow_sig_hash(h, bits);
		memcpy(&bits, &sh->offset_y, sizeof(bits));
		h = shadow_sig_hash(h, bits);
		memcpy(&bits, &sh->blur, sizeof(bits));
		h = shadow_sig_hash(h, bits);
		memcpy(&bits, &sh->spread, sizeof(bits));
		h = shadow_sig_hash(h, bits);
		h = shadow_sig_hash(h, sh->color);
		h = shadow_sig_hash(h, sh->inset ? 1u : 0u);
	}
	return h;
}

void dtk_widget_box_shadow_invalidate(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->box_shadow_valid = FALSE;
	priv->box_inset_shadow_valid = FALSE;
}

gboolean dtk_widget_has_box_shadow(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return FALSE;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	if (!style || style->n_shadows == 0)
		return FALSE;
	for (guint i = 0; i < style->n_shadows; i++) {
		if ((style->shadows[i].color >> 24) != 0)
			return TRUE;
	}
	return FALSE;
}

static void widget_paint_shadow_kind(GtkWidget *widget, GtkSnapshot *snapshot, float x,
				     float y, float w, float h, const float radii[4],
				     gboolean inset_kind)
{
	if (!widget || !snapshot || w <= 0.0f || h <= 0.0f)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	if (!style || style->n_shadows == 0)
		return;
	DtkCssShadow subset[DTK_CSS_MAX_SHADOWS];
	guint n = 0;
	for (guint i = 0; i < style->n_shadows; i++) {
		const DtkCssShadow *sh = &style->shadows[i];
		if (sh->inset != inset_kind || (sh->color >> 24) == 0)
			continue;
		subset[n++] = *sh;
	}
	if (n == 0)
		return;
	int el = 0, et = 0, er = 0, eb = 0;
	if (!inset_kind)
		dtk_css_shadow_extents(style, &el, &et, &er, &eb);
	int iw = (int)ceilf(w);
	int ih = (int)ceilf(h);
	int lw = iw + el + er;
	int lh = ih + et + eb;
	if (lw < 1 || lh < 1 || (gint64)lw * lh > 32 * 1024 * 1024)
		return;
	/* Large outer-shadow layers only carry visible pixels in a thin border
	 * around the box (the interior is clipped out).  Cache them as a packed
	 * 3x3 tile grid instead of a full widget-sized ARGB surface. */
	gboolean tiled = FALSE;
	int tcl = 0, tct = 0, tcr = 0, tcb = 0;
	if (!inset_kind && (gint64)lw * lh > 256 * 1024) {
		int max_blur = 0, max_abs_dx = 0;
		for (guint i = 0; i < n; i++) {
			int be = shadow_blur_extent(subset[i].blur);
			if (be > max_blur)
				max_blur = be;
			int adx = (int)ceilf(fabsf(subset[i].offset_x));
			if (adx > max_abs_dx)
				max_abs_dx = adx;
		}
		float maxr = radii[0];
		for (int ci = 1; ci < 4; ci++)
			if (radii[ci] > maxr)
				maxr = radii[ci];
		int rad = (int)ceilf(maxr > 0.0f ? maxr : 0.0f);
		int pad = rad + max_blur + max_abs_dx + 2;
		tcl = el + pad;
		tcr = er + pad;
		tct = et + pad;
		tcb = eb + pad;
		if (tcl < 1)
			tcl = 1;
		if (tcr < 1)
			tcr = 1;
		if (tct < 1)
			tct = 1;
		if (tcb < 1)
			tcb = 1;
		if (tcl + tcr < lw && tct + tcb < lh)
			tiled = TRUE;
	}
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkLayer **layer = inset_kind ? &priv->box_inset_shadow_layer :
					&priv->box_shadow_layer;
	guint64 *sig_slot = inset_kind ? &priv->box_inset_shadow_sig :
					 &priv->box_shadow_sig;
	gboolean *valid = inset_kind ? &priv->box_inset_shadow_valid :
				       &priv->box_shadow_valid;
	int *cache_w = inset_kind ? &priv->box_inset_shadow_layer_w :
				    &priv->box_shadow_layer_w;
	int *cache_h = inset_kind ? &priv->box_inset_shadow_layer_h :
				    &priv->box_shadow_layer_h;
	if (!*layer)
		*layer = dtk_layer_new();
	guint64 sig = shadow_style_signature(lw, lh, radii, subset, n);
	if (inset_kind)
		sig = shadow_sig_hash(sig, 0x9e3779b9u);
	if (!*valid || *sig_slot != sig || !dtk_layer_get_surface(*layer) ||
	    *cache_w != lw || *cache_h != lh) {
		DtkPaintSurface *surface;
		if (tiled) {
			surface = dtk_layer_begin_write(*layer, tcl + 1 + tcr,
							tct + 1 + tcb);
			if (!surface)
				return;
			shadow_render_surface_tiled(surface, lw, lh, tcl, tct, tcr, tcb,
						    (float)el, (float)et, w, h, radii,
						    subset, n);
		} else {
			surface = dtk_layer_begin_write(*layer, lw, lh);
			if (!surface)
				return;
			shadow_render_surface(surface, (float)el, (float)et, w, h,
					      radii, subset, n);
		}
		*sig_slot = sig;
		*cache_w = lw;
		*cache_h = lh;
		if (!inset_kind) {
			priv->box_shadow_left = el;
			priv->box_shadow_top = et;
			priv->box_shadow_right = er;
			priv->box_shadow_bottom = eb;
		}
		*valid = TRUE;
		shadow_render_count++;
	}
	float ox = x - (float)(inset_kind ? 0 : priv->box_shadow_left);
	float oy = y - (float)(inset_kind ? 0 : priv->box_shadow_top);
	if (tiled) {
		int mid_w = lw - tcl - tcr;
		int mid_h = lh - tct - tcb;
		int rx = tcl + 1;
		int by = tct + 1;
		/* Corners. */
		dtk_snapshot_append_layer_slice(snapshot, *layer, 0, 0, tcl, tct, ox, oy,
						(float)tcl, (float)tct);
		dtk_snapshot_append_layer_slice(snapshot, *layer, rx, 0, tcr, tct,
						ox + (float)(lw - tcr), oy,
						(float)tcr, (float)tct);
		dtk_snapshot_append_layer_slice(snapshot, *layer, 0, by, tcl, tcb, ox,
						oy + (float)(lh - tcb), (float)tcl,
						(float)tcb);
		dtk_snapshot_append_layer_slice(snapshot, *layer, rx, by, tcr, tcb,
						ox + (float)(lw - tcr),
						oy + (float)(lh - tcb), (float)tcr,
						(float)tcb);
		/* Straight edges sampled from the uniform middle of the mask. */
		dtk_snapshot_append_layer_slice(snapshot, *layer, tcl, 0, 1, tct,
						ox + (float)tcl, oy, (float)mid_w,
						(float)tct);
		dtk_snapshot_append_layer_slice(snapshot, *layer, tcl, by, 1, tcb,
						ox + (float)tcl, oy + (float)(lh - tcb),
						(float)mid_w, (float)tcb);
		dtk_snapshot_append_layer_slice(snapshot, *layer, 0, tct, tcl, 1, ox,
						oy + (float)tct, (float)tcl,
						(float)mid_h);
		dtk_snapshot_append_layer_slice(snapshot, *layer, rx, tct, tcr, 1,
						ox + (float)(lw - tcr),
						oy + (float)tct, (float)tcr,
						(float)mid_h);
	} else {
		dtk_snapshot_append_layer(snapshot, *layer, ox, oy, 1.0f, 1.0f, 1.0f);
	}
}

void dtk_widget_paint_box_shadow_corners(GtkWidget *widget, GtkSnapshot *snapshot,
					 float x, float y, float w, float h,
					 const float radii[4])
{
	widget_paint_shadow_kind(widget, snapshot, x, y, w, h, radii, FALSE);
}

void dtk_widget_paint_box_shadow_inset_corners(GtkWidget *widget, GtkSnapshot *snapshot,
					       float x, float y, float w, float h,
					       const float radii[4])
{
	widget_paint_shadow_kind(widget, snapshot, x, y, w, h, radii, TRUE);
}

void dtk_widget_paint_box_shadow(GtkWidget *widget, GtkSnapshot *snapshot, float x,
				 float y, float w, float h, float radius)
{
	float radii[4] = { radius, radius, radius, radius };
	widget_paint_shadow_kind(widget, snapshot, x, y, w, h, radii, FALSE);
}

void dtk_widget_paint_box_shadow_inset(GtkWidget *widget, GtkSnapshot *snapshot, float x,
				       float y, float w, float h, float radius)
{
	float radii[4] = { radius, radius, radius, radius };
	widget_paint_shadow_kind(widget, snapshot, x, y, w, h, radii, TRUE);
}
