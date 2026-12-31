/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK paint layer — surfaces, damage regions, clipping, solid/rounded fills,
 * alpha blending, text drawing and simple image blits.
 *
 * Pixels are premultiplied ARGB8888 stored as native uint32_t 0xAARRGGBB.
 * The scalar paths are always available and correct; aarch64 builds add
 * NEON kernels dispatched through GNU ifunc (or compile-time selection
 * with -DDTK_NO_IFUNC) and can force the scalar kernels at runtime with
 * dtk_paint_set_scalar_mode() or compile with -DDTK_SCALAR.
 */
#include "paint-private.h"
#include "paint-kernels.h"
#include "font-terminus16.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if DTK_HAVE_NEON
#include "dtk-neon.h"
#endif

#define DTK_HOT __attribute__((hot))
#define DTK_COLD __attribute__((cold))
#define DTK_ALWAYS_INLINE inline __attribute__((always_inline))
#define DTK_RESTRICT __restrict
#define DTK_LIKELY(x) __builtin_expect(!!(x), 1)
#define DTK_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define DTK_CORE_EPS 0.01f

static gboolean dtk_scalar_mode;

void DTK_COLD dtk_paint_set_scalar_mode(gboolean scalar)
{
	dtk_scalar_mode = scalar != FALSE;
}

gboolean dtk_paint_get_scalar_mode(void)
{
	return dtk_scalar_mode;
}

/* ------------------------------------------------------------------ */
/* Text coverage gamma / contrast                                      */
/* ------------------------------------------------------------------ */
/* Coverage values from the font pipeline are blended through a 256-entry
 * LUT so gamma/contrast tuning costs one cached LUT load per pixel and no
 * per-pixel branch. gamma = 1.0 is the identity LUT and the default; values
 * < 1.0 fatten antialiased strokes, values > 1.0 thin them. The env
 * DTK_TEXT_GAMMA is read once at first use; dtk_text_set_gamma() overrides
 * it at runtime for tests and applications. */
static GMutex g_text_gamma_lock = G_MUTEX_INIT;
static gboolean g_text_gamma_init = FALSE;
static gint g_text_gamma_ready = 0;
static gint g_text_gamma_identity = 1;
static double g_text_gamma = 1.0;
static guint8 g_text_gamma_lut[256];

static void text_gamma_rebuild_locked(void)
{
	for (int i = 0; i < 256; i++) {
		if (g_text_gamma == 1.0) {
			g_text_gamma_lut[i] = (guint8)i;
		} else {
			double v = pow((double)i / 255.0, g_text_gamma) * 255.0;
			int iv = (int)lrint(v);
			if (iv < 0)
				iv = 0;
			if (iv > 255)
				iv = 255;
			g_text_gamma_lut[i] = (guint8)iv;
		}
	}
}

static void text_gamma_ensure_locked(void)
{
	if (g_text_gamma_init)
		return;
	g_text_gamma_init = TRUE;
	const char *env = getenv("DTK_TEXT_GAMMA");
	if (env && *env) {
		char *end = NULL;
		double v = g_ascii_strtod(env, &end);
		if (end && *end == '\0' && isfinite(v) && v >= 0.2 && v <= 4.0)
			g_text_gamma = v;
	}
	text_gamma_rebuild_locked();
	__atomic_store_n(&g_text_gamma_identity, g_text_gamma == 1.0, __ATOMIC_RELEASE);
	__atomic_store_n(&g_text_gamma_ready, 1, __ATOMIC_RELEASE);
}

DTK_TEXT_EXPORT void dtk_text_set_gamma(double gamma)
{
	if (!isfinite(gamma) || gamma <= 0.0)
		return;
	if (gamma < 0.2)
		gamma = 0.2;
	if (gamma > 4.0)
		gamma = 4.0;
	g_mutex_lock(&g_text_gamma_lock);
	g_text_gamma_init = TRUE;
	g_text_gamma = gamma;
	text_gamma_rebuild_locked();
	__atomic_store_n(&g_text_gamma_identity, g_text_gamma == 1.0, __ATOMIC_RELEASE);
	__atomic_store_n(&g_text_gamma_ready, 1, __ATOMIC_RELEASE);
	g_mutex_unlock(&g_text_gamma_lock);
}

DTK_TEXT_EXPORT double dtk_text_get_gamma(void)
{
	g_mutex_lock(&g_text_gamma_lock);
	text_gamma_ensure_locked();
	double v = g_text_gamma;
	g_mutex_unlock(&g_text_gamma_lock);
	return v;
}

/* Returns TRUE when gamma is identity (no LUT remap needed); otherwise
 * copies the current LUT into @out. The default path is lock-free. */
static gboolean text_gamma_get_lut(guint8 *out)
{
	if (__atomic_load_n(&g_text_gamma_ready, __ATOMIC_ACQUIRE) &&
	    __atomic_load_n(&g_text_gamma_identity, __ATOMIC_ACQUIRE))
		return TRUE;
	g_mutex_lock(&g_text_gamma_lock);
	text_gamma_ensure_locked();
	if (g_text_gamma == 1.0) {
		g_mutex_unlock(&g_text_gamma_lock);
		return TRUE;
	}
	memcpy(out, g_text_gamma_lut, sizeof(g_text_gamma_lut));
	g_mutex_unlock(&g_text_gamma_lock);
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Region                                                              */
/* ------------------------------------------------------------------ */

void dtk_region_init(DtkRegion *region)
{
	memset(region, 0, sizeof(*region));
}

void dtk_region_clear(DtkRegion *region)
{
	region->n_rects = 0;
}

void dtk_region_free(DtkRegion *region)
{
	g_free(region->rects);
	memset(region, 0, sizeof(*region));
}

/* Add @rect, merging with any existing rectangle it overlaps or touches.
 * The resulting rectangles are pairwise disjoint and maximal. */
void dtk_region_add(DtkRegion *region, const DtkRect *rect)
{
	if (!rect || rect->width <= 0 || rect->height <= 0)
		return;
	DtkRect merged = *rect;
	gboolean changed = TRUE;
	while (changed) {
		changed = FALSE;
		for (guint i = 0; i < region->n_rects; i++) {
			DtkRect *r = &region->rects[i];
			gboolean overlap_x = merged.x <= r->x + r->width &&
					     r->x <= merged.x + merged.width;
			gboolean overlap_y = merged.y <= r->y + r->height &&
					     r->y <= merged.y + merged.height;
			if (!overlap_x || !overlap_y)
				continue;
			int x1 = dtk_min_int(merged.x, r->x);
			int y1 = dtk_min_int(merged.y, r->y);
			int x2 = dtk_max_int(merged.x + merged.width, r->x + r->width);
			int y2 = dtk_max_int(merged.y + merged.height, r->y + r->height);
			merged = (DtkRect){ x1, y1, x2 - x1, y2 - y1 };
			region->rects[i] = region->rects[--region->n_rects];
			changed = TRUE;
			break;
		}
	}
	if (region->n_rects == region->cap) {
		region->cap = region->cap ? region->cap * 2 : 8;
		region->rects = g_renew(DtkRect, region->rects, region->cap);
	}
	region->rects[region->n_rects++] = merged;
}

void dtk_region_add_xywh(DtkRegion *region, int x, int y, int width, int height)
{
	DtkRect r = { x, y, width, height };
	dtk_region_add(region, &r);
}

void dtk_region_union(DtkRegion *region, const DtkRegion *other)
{
	if (!other)
		return;
	for (guint i = 0; i < other->n_rects; i++)
		dtk_region_add(region, &other->rects[i]);
}

gboolean dtk_region_is_empty(const DtkRegion *region)
{
	return !region || region->n_rects == 0;
}

gboolean dtk_region_get_bounds(const DtkRegion *region, DtkRect *out_bounds)
{
	if (dtk_region_is_empty(region))
		return FALSE;
	int x1 = region->rects[0].x, y1 = region->rects[0].y;
	int x2 = x1 + region->rects[0].width, y2 = y1 + region->rects[0].height;
	for (guint i = 1; i < region->n_rects; i++) {
		const DtkRect *r = &region->rects[i];
		x1 = dtk_min_int(x1, r->x);
		y1 = dtk_min_int(y1, r->y);
		x2 = dtk_max_int(x2, r->x + r->width);
		y2 = dtk_max_int(y2, r->y + r->height);
	}
	if (out_bounds)
		*out_bounds = (DtkRect){ x1, y1, x2 - x1, y2 - y1 };
	return TRUE;
}

void dtk_region_translate(DtkRegion *region, int dx, int dy)
{
	for (guint i = 0; i < region->n_rects; i++) {
		region->rects[i].x += dx;
		region->rects[i].y += dy;
	}
}

void dtk_region_intersect_rect(DtkRegion *region, const DtkRect *rect)
{
	guint out = 0;
	for (guint i = 0; i < region->n_rects; i++) {
		DtkRect r;
		if (rect && dtk_rect_intersect(&region->rects[i], rect, &r))
			region->rects[out++] = r;
		else if (!rect)
			region->rects[out++] = region->rects[i];
	}
	region->n_rects = out;
}

gboolean dtk_region_intersects_rect(const DtkRegion *region, const DtkRect *rect)
{
	if (dtk_region_is_empty(region) || dtk_rect_is_empty(rect))
		return FALSE;
	for (guint i = 0; i < region->n_rects; i++) {
		DtkRect out;
		if (dtk_rect_intersect(&region->rects[i], rect, &out))
			return TRUE;
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Blend / fill kernels                                                */
/* ------------------------------------------------------------------ */

static DTK_ALWAYS_INLINE guint32 mul255(guint32 a, guint32 b)
{
	guint32 t = a * b + 128;
	return (t + (t >> 8)) >> 8;
}

/* Blend straight (non-premultiplied) @argb with coverage @cov (0..255)
 * over premultiplied destination pixel @dst. */
static DTK_ALWAYS_INLINE guint32
blend_over(guint32 dst, guint32 argb, guint32 cov)
{
	guint32 sa = mul255(argb >> 24, cov);
	if (sa == 0)
		return dst;
	guint32 sr = mul255((argb >> 16) & 0xff, sa);
	guint32 sg = mul255((argb >> 8) & 0xff, sa);
	guint32 sb = mul255(argb & 0xff, sa);
	if (sa == 255)
		return (sa << 24) | (sr << 16) | (sg << 8) | sb;
	guint32 inv = 255 - sa;
	guint32 dr = (dst >> 16) & 0xff;
	guint32 dg = (dst >> 8) & 0xff;
	guint32 db = dst & 0xff;
	guint32 da = dst >> 24;
	guint32 or_ = sr + mul255(dr, inv);
	guint32 og = sg + mul255(dg, inv);
	guint32 ob = sb + mul255(db, inv);
	guint32 oa = sa + mul255(da, inv);
	return (oa << 24) | (or_ << 16) | (og << 8) | ob;
}

static DTK_ALWAYS_INLINE void blend_pixel_total(guint32 *row, int px, guint32 argb, guint32 alpha,
						guint32 total)
{
	if (total == 0)
		return;
	if (total == 255 && alpha == 255)
		row[px] = argb | 0xff000000u;
	else
		row[px] = blend_over(row[px], argb, total);
}

static void DTK_HOT fill_span_opaque_scalar(guint32 *DTK_RESTRICT dst, int count, guint32 color)
{
	int i = 0;
	for (; i + 4 <= count; i += 4) {
		dst[i] = color;
		dst[i + 1] = color;
		dst[i + 2] = color;
		dst[i + 3] = color;
	}
	for (; i < count; i++)
		dst[i] = color;
}

/* Uniform coverage blend over a span; bit-exact with blend_over() per
 * pixel but hoists the colour premultiplication out of the loop. */
static void DTK_HOT blend_span_uniform_scalar(guint32 *DTK_RESTRICT dst, int count,
					      guint32 argb, guint32 cov)
{
	guint32 sa = mul255(argb >> 24, cov);
	if (sa == 0)
		return;
	guint32 sr = mul255((argb >> 16) & 0xff, sa);
	guint32 sg = mul255((argb >> 8) & 0xff, sa);
	guint32 sb = mul255(argb & 0xff, sa);
	if (sa == 255) {
		guint32 color = (0xffu << 24) | (sr << 16) | (sg << 8) | sb;
		for (int i = 0; i < count; i++)
			dst[i] = color;
		return;
	}
	guint32 inv = 255 - sa;
	for (int i = 0; i < count; i++) {
		guint32 d = dst[i];
		guint32 dr = (d >> 16) & 0xff;
		guint32 dg = (d >> 8) & 0xff;
		guint32 db = d & 0xff;
		guint32 da = d >> 24;
		guint32 or_ = sr + mul255(dr, inv);
		guint32 og = sg + mul255(dg, inv);
		guint32 ob = sb + mul255(db, inv);
		guint32 oa = sa + mul255(da, inv);
		dst[i] = (oa << 24) | (or_ << 16) | (og << 8) | ob;
	}
}

static void DTK_HOT glyph_row_blit_scalar(guint32 *DTK_RESTRICT dst, guint8 bits, guint32 color)
{
	/* Sparse 1-bit bitmap font rows: iterate set bits only (MSB = col 0). */
	guint8 b = bits;
	while (b) {
		int col = __builtin_clz((unsigned)b) - 24;
		dst[col] = color;
		b ^= (guint8)(0x80u >> col);
	}
}

/* Blend an opaque foreground colour through 8-bit A8 coverage into a
 * premultiplied ARGB destination row (canonical scalar reference for the
 * vector glyph kernel; bit-exact with blend_over(row, argb|0xff000000, cov)). */
static void DTK_HOT blend_glyph_row_opaque_scalar(guint32 *DTK_RESTRICT dst,
						  const guint8 *DTK_RESTRICT cov,
						  int count, guint32 argb)
{
	guint32 opaque = argb | 0xff000000u;
	for (int i = 0; i < count; i++) {
		guint32 c = cov[i];
		if (c == 255)
			dst[i] = opaque;
		else if (c != 0)
			dst[i] = blend_over(dst[i], opaque, c);
	}
}

#if DTK_HAVE_NEON

static DTK_ALWAYS_INLINE uint16x8_t mul255_u16(uint16x8_t v, uint16x8_t k)
{
	uint16x8_t t = vmulq_u16(v, k);
	t = vaddq_u16(t, vdupq_n_u16(128));
	t = vaddq_u16(t, vshrq_n_u16(t, 8));
	return vshrq_n_u16(t, 8);
}

static void DTK_HOT fill_span_opaque_neon(guint32 *DTK_RESTRICT dst, int count, guint32 color)
{
	uint32x4_t v = vdupq_n_u32(color);
	int i = 0;
	for (; i + 16 <= count; i += 16) {
		vst1q_u32(dst + i, v);
		vst1q_u32(dst + i + 4, v);
		vst1q_u32(dst + i + 8, v);
		vst1q_u32(dst + i + 12, v);
	}
	for (; i + 8 <= count; i += 8) {
		vst1q_u32(dst + i, v);
		vst1q_u32(dst + i + 4, v);
	}
	if (i + 4 <= count) {
		vst1q_u32(dst + i, v);
		i += 4;
	}
	for (; i < count; i++)
		dst[i] = color;
}

static void DTK_HOT blend_span_uniform_neon(guint32 *DTK_RESTRICT dst, int count,
					    guint32 argb, guint32 cov)
{
	guint32 sa = mul255(argb >> 24, cov);
	if (sa == 0)
		return;
	guint32 sr = mul255((argb >> 16) & 0xff, sa);
	guint32 sg = mul255((argb >> 8) & 0xff, sa);
	guint32 sb = mul255(argb & 0xff, sa);
	if (sa == 255) {
		guint32 color = (0xffu << 24) | (sr << 16) | (sg << 8) | sb;
		uint32x4_t v = vdupq_n_u32(color);
		int i = 0;
		for (; i + 8 <= count; i += 8) {
			vst1q_u32(dst + i, v);
			vst1q_u32(dst + i + 4, v);
		}
		for (; i < count; i++)
			dst[i] = color;
		return;
	}
	guint32 inv = 255 - sa;
	uint16x8_t invv = vdupq_n_u16((uint16_t)inv);
	uint16x8_t sbv = vdupq_n_u16((uint16_t)sb);
	uint16x8_t sgv = vdupq_n_u16((uint16_t)sg);
	uint16x8_t srv = vdupq_n_u16((uint16_t)sr);
	uint16x8_t sav = vdupq_n_u16((uint16_t)sa);
	int i = 0;
	for (; i + 8 <= count; i += 8) {
		uint8x8x4_t d = vld4_u8((const uint8_t *)(dst + i));
		uint16x8_t db = vmovl_u8(d.val[DTK_NEON_CH_B]);
		uint16x8_t dg = vmovl_u8(d.val[DTK_NEON_CH_G]);
		uint16x8_t dr = vmovl_u8(d.val[DTK_NEON_CH_R]);
		uint16x8_t da = vmovl_u8(d.val[DTK_NEON_CH_A]);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_B] = vqmovn_u16(vaddq_u16(sbv, mul255_u16(db, invv)));
		o.val[DTK_NEON_CH_G] = vqmovn_u16(vaddq_u16(sgv, mul255_u16(dg, invv)));
		o.val[DTK_NEON_CH_R] = vqmovn_u16(vaddq_u16(srv, mul255_u16(dr, invv)));
		o.val[DTK_NEON_CH_A] = vqmovn_u16(vaddq_u16(sav, mul255_u16(da, invv)));
		vst4_u8((uint8_t *)(dst + i), o);
	}
	for (; i < count; i++)
		dst[i] = blend_over(dst[i], argb, cov);
}

static const guint8 dtk_bit_masks[8] __attribute__((aligned(8))) = {
	0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01
};

static void DTK_HOT glyph_row_blit_neon(guint32 *DTK_RESTRICT dst, guint8 bits, guint32 color)
{
	if (!bits)
		return;
	uint8x8_t bv = vdup_n_u8(bits);
	uint8x8_t masks = vld1_u8(dtk_bit_masks);
	uint8x8_t m = vtst_u8(bv, masks);
	uint8x8x2_t mm = vzip_u8(m, m);
	uint8x8x2_t lo = vzip_u8(mm.val[0], mm.val[0]);
	uint8x8x2_t hi = vzip_u8(mm.val[1], mm.val[1]);
	uint8x16_t p0 = vcombine_u8(lo.val[0], lo.val[1]);
	uint8x16_t p1 = vcombine_u8(hi.val[0], hi.val[1]);
	uint8x16_t c = dtk_neon_native_words_to_bytes(vdupq_n_u32(color));
	uint8x16_t d0 = vld1q_u8((const uint8_t *)dst);
	uint8x16_t d1 = vld1q_u8((const uint8_t *)(dst + 4));
	vst1q_u8((uint8_t *)dst, vbslq_u8(p0, c, d0));
	vst1q_u8((uint8_t *)(dst + 4), vbslq_u8(p1, c, d1));
}

/* Blend an opaque foreground colour through 8-bit A8 coverage into a
 * premultiplied ARGB destination row (fast opaque glyph path, identity
 * gamma). Bit-exact with blend_over(row, argb|0xff000000, cov). */
static void DTK_HOT blend_glyph_row_opaque_neon(guint32 *DTK_RESTRICT dst,
						const guint8 *DTK_RESTRICT cov,
						int count, guint32 argb)
{
	guint8 cr = (guint8)(argb >> 16);
	guint8 cg = (guint8)(argb >> 8);
	guint8 cb = (guint8)argb;
	uint16x8_t crv = vdupq_n_u16(cr);
	uint16x8_t cgv = vdupq_n_u16(cg);
	uint16x8_t cbv = vdupq_n_u16(cb);
	uint16x8_t c255 = vdupq_n_u16(255);
	int i = 0;
	for (; i + 8 <= count; i += 8) {
		uint8x8_t c8 = vld1_u8(cov + i);
		uint16x8_t c16 = vmovl_u8(c8);
		uint16x8_t inv = vsubq_u16(c255, c16);
		uint8x8x4_t d = vld4_u8((const uint8_t *)(dst + i));
		uint16x8_t db = vmovl_u8(d.val[DTK_NEON_CH_B]);
		uint16x8_t dg = vmovl_u8(d.val[DTK_NEON_CH_G]);
		uint16x8_t dr = vmovl_u8(d.val[DTK_NEON_CH_R]);
		uint16x8_t da = vmovl_u8(d.val[DTK_NEON_CH_A]);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_B] = vqmovn_u16(vaddq_u16(mul255_u16(cbv, c16),
							    mul255_u16(db, inv)));
		o.val[DTK_NEON_CH_G] = vqmovn_u16(vaddq_u16(mul255_u16(cgv, c16),
							    mul255_u16(dg, inv)));
		o.val[DTK_NEON_CH_R] = vqmovn_u16(vaddq_u16(mul255_u16(crv, c16),
							    mul255_u16(dr, inv)));
		o.val[DTK_NEON_CH_A] = vqmovn_u16(vaddq_u16(c16, mul255_u16(da, inv)));
		vst4_u8((uint8_t *)(dst + i), o);
	}
	guint32 opaque = argb | 0xff000000u;
	for (; i < count; i++) {
		guint32 c = cov[i];
		if (c == 255)
			dst[i] = opaque;
		else if (c != 0)
			dst[i] = blend_over(dst[i], opaque, c);
	}
}

#endif /* DTK_HAVE_NEON */

/* Premultiplied span kernels are defined later in the file; declare them
 * here so the dispatch layer can reference both scalar/NEON and SVE2. */
static void DTK_HOT blend_premul_span_255_scalar(guint32 *DTK_RESTRICT dst,
						 const guint32 *DTK_RESTRICT src, int count);
static void DTK_HOT blend_premul_span_alpha_scalar(guint32 *DTK_RESTRICT dst,
						   const guint32 *DTK_RESTRICT src,
						   int count, guint32 alpha);
#if DTK_HAVE_NEON
static void DTK_HOT blend_premul_span_255_neon(guint32 *DTK_RESTRICT dst,
					       const guint32 *DTK_RESTRICT src, int count);
static void DTK_HOT blend_premul_span_alpha_neon(guint32 *DTK_RESTRICT dst,
						 const guint32 *DTK_RESTRICT src,
						 int count, guint32 alpha);
#endif

typedef void (*FillSpanOpaqueFn)(guint32 *, int, guint32);
typedef void (*BlendSpanUniformFn)(guint32 *, int, guint32, guint32);
typedef void (*GlyphRowBlitFn)(guint32 *, guint8, guint32);
typedef void (*BlendGlyphRowOpaqueFn)(guint32 *, const guint8 *, int, guint32);
typedef void (*BlendPremulSpan255Fn)(guint32 *, const guint32 *, int);
typedef void (*BlendPremulSpanAlphaFn)(guint32 *, const guint32 *, int, guint32);

#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)

/* Choose the active kernel implementation for @kernel.  The 1-bit bitmap
 * glyph kernel dispatches to SVE2 whenever HWCAP2 reports SVE2; the wider
 * byte-lane fill/blend kernels only switch to SVE2 when the runtime vector
 * is wider than the 128-bit NEON baseline (at VL=128 the extra unpack/pack
 * and absence of paired stores keep NEON faster). */
#if DTK_HAVE_NEON
static gboolean dtk_paint_use_sve2_kernel(DtkPaintKernelId kernel)
{
#if DTK_HAVE_SVE2
	if (!dtk_arch_cpu_has_sve2())
		return FALSE;
	switch (kernel) {
	case DTK_PAINT_KERNEL_GLYPH_ROW_BLIT:
		return TRUE;
	default:
		return dtk_arch_cpu_sve_vector_bytes() > 16;
	}
#else
	(void)kernel;
	return FALSE;
#endif
}
#endif

static DtkPaintImpl dtk_choose_paint_impl(DtkPaintKernelId kernel)
{
#if DTK_HAVE_NEON
	if (dtk_paint_use_sve2_kernel(kernel))
		return DTK_PAINT_IMPL_SVE2;
	if (dtk_arch_cpu_has_neon())
		return DTK_PAINT_IMPL_NEON;
	return DTK_PAINT_IMPL_SCALAR;
#elif DTK_HAVE_X86_64_SSE2
	(void)kernel;
#if DTK_HAVE_X86_64_AVX2
	if (dtk_arch_cpu_has_avx2())
		return DTK_PAINT_IMPL_X86_64_AVX2;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (dtk_arch_cpu_has_sse4_1())
		return DTK_PAINT_IMPL_X86_64_SSE41;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (dtk_arch_cpu_has_ssse3())
		return DTK_PAINT_IMPL_X86_64_SSSE3;
#endif
	return dtk_arch_cpu_has_sse2() ? DTK_PAINT_IMPL_X86_64_SSE2 :
					 DTK_PAINT_IMPL_SCALAR;
#elif DTK_HAVE_X86_32_IFUNC
	(void)kernel;
#if DTK_HAVE_X86_32_AVX2
	if (dtk_arch_cpu_has_avx2())
		return DTK_PAINT_IMPL_X86_32_AVX2;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (dtk_arch_cpu_has_sse4_1())
		return DTK_PAINT_IMPL_X86_32_SSE41;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (dtk_arch_cpu_has_ssse3())
		return DTK_PAINT_IMPL_X86_32_SSSE3;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (dtk_arch_cpu_has_sse2())
		return DTK_PAINT_IMPL_X86_32_SSE2;
#endif
#if DTK_HAVE_X86_32_SSE
	if (dtk_arch_cpu_has_sse())
		return DTK_PAINT_IMPL_X86_32_SSE;
#endif
	return DTK_PAINT_IMPL_X86_32;
#endif
}

static DtkPaintImpl dtk_resolved_impls[DTK_PAINT_KERNEL_COUNT];

static FillSpanOpaqueFn resolve_fill_span_opaque(void)
{
	DtkPaintImpl impl = dtk_choose_paint_impl(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE);
	dtk_resolved_impls[DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2)
		return dtk_sve2_fill_span_opaque;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON)
		return fill_span_opaque_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_paint_fill_span_opaque;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_paint_fill_span_opaque;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_paint_fill_span_opaque;
#endif
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_paint_fill_span_opaque;
#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_paint_fill_span_opaque;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_paint_fill_span_opaque;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_paint_fill_span_opaque;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_paint_fill_span_opaque;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_paint_fill_span_opaque;
#endif
	if (impl == DTK_PAINT_IMPL_X86_32)
		return dtk_x86_32_paint_fill_span_opaque;
#endif

	return fill_span_opaque_scalar;
}

static void fill_span_opaque_dispatch(guint32 *dst, int count, guint32 color)
	DTK_ARCH_IFUNC(resolve_fill_span_opaque);

static BlendSpanUniformFn resolve_blend_span_uniform(void)
{
	DtkPaintImpl impl = dtk_choose_paint_impl(DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM);
	dtk_resolved_impls[DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2)
		return dtk_sve2_blend_span_uniform;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON)
		return blend_span_uniform_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_paint_blend_span_uniform;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_paint_blend_span_uniform;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_paint_blend_span_uniform;
#endif
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_paint_blend_span_uniform;
#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_paint_blend_span_uniform;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_paint_blend_span_uniform;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_paint_blend_span_uniform;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_paint_blend_span_uniform;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_paint_blend_span_uniform;
#endif
	if (impl == DTK_PAINT_IMPL_X86_32)
		return dtk_x86_32_paint_blend_span_uniform;
#endif

	return blend_span_uniform_scalar;
}

static void blend_span_uniform_dispatch(guint32 *dst, int count, guint32 argb, guint32 cov)
	DTK_ARCH_IFUNC(resolve_blend_span_uniform);

static GlyphRowBlitFn resolve_glyph_row_blit(void)
{
	DtkPaintImpl impl = dtk_choose_paint_impl(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT);
	dtk_resolved_impls[DTK_PAINT_KERNEL_GLYPH_ROW_BLIT] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2)
		return dtk_sve2_glyph_row_blit;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON)
		return glyph_row_blit_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_paint_glyph_row_blit;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_paint_glyph_row_blit;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_paint_glyph_row_blit;
#endif
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_paint_glyph_row_blit;
#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_paint_glyph_row_blit;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_paint_glyph_row_blit;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_paint_glyph_row_blit;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_paint_glyph_row_blit;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_paint_glyph_row_blit;
#endif
	if (impl == DTK_PAINT_IMPL_X86_32)
		return dtk_x86_32_paint_glyph_row_blit;
#endif

	return glyph_row_blit_scalar;
}

static void glyph_row_blit_dispatch(guint32 *dst, guint8 bits, guint32 color)
	DTK_ARCH_IFUNC(resolve_glyph_row_blit);

static BlendGlyphRowOpaqueFn resolve_blend_glyph_row_opaque(void)
{
	DtkPaintImpl impl = dtk_choose_paint_impl(DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE);
	dtk_resolved_impls[DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2)
		return dtk_sve2_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON)
		return blend_glyph_row_opaque_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_paint_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_paint_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_paint_blend_glyph_row_opaque;
#endif
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_paint_blend_glyph_row_opaque;
#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_paint_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_paint_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_paint_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_paint_blend_glyph_row_opaque;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_paint_blend_glyph_row_opaque;
#endif
	if (impl == DTK_PAINT_IMPL_X86_32)
		return dtk_x86_32_paint_blend_glyph_row_opaque;
#endif

	return blend_glyph_row_opaque_scalar;
}

static void blend_glyph_row_opaque_dispatch(guint32 *dst, const guint8 *cov, int count,
					    guint32 argb)
	DTK_ARCH_IFUNC(resolve_blend_glyph_row_opaque);

static BlendPremulSpan255Fn resolve_blend_premul_span_255(void)
{
	DtkPaintImpl impl = dtk_choose_paint_impl(DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255);
	dtk_resolved_impls[DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2)
		return dtk_sve2_blend_premul_span_255;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON)
		return blend_premul_span_255_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_paint_blend_premul_span_255;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_paint_blend_premul_span_255;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_paint_blend_premul_span_255;
#endif
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_paint_blend_premul_span_255;
#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_paint_blend_premul_span_255;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_paint_blend_premul_span_255;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_paint_blend_premul_span_255;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_paint_blend_premul_span_255;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_paint_blend_premul_span_255;
#endif
	if (impl == DTK_PAINT_IMPL_X86_32)
		return dtk_x86_32_paint_blend_premul_span_255;
#endif

	return blend_premul_span_255_scalar;
}

static void blend_premul_span_255_dispatch(guint32 *dst, const guint32 *src, int count)
	DTK_ARCH_IFUNC(resolve_blend_premul_span_255);

static BlendPremulSpanAlphaFn resolve_blend_premul_span_alpha(void)
{
	DtkPaintImpl impl = dtk_choose_paint_impl(DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA);
	dtk_resolved_impls[DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2)
		return dtk_sve2_blend_premul_span_alpha;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON)
		return blend_premul_span_alpha_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_paint_blend_premul_span_alpha;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_paint_blend_premul_span_alpha;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_paint_blend_premul_span_alpha;
#endif
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_paint_blend_premul_span_alpha;
#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_paint_blend_premul_span_alpha;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_paint_blend_premul_span_alpha;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_paint_blend_premul_span_alpha;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_paint_blend_premul_span_alpha;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_paint_blend_premul_span_alpha;
#endif
	if (impl == DTK_PAINT_IMPL_X86_32)
		return dtk_x86_32_paint_blend_premul_span_alpha;
#endif

	return blend_premul_span_alpha_scalar;
}

static void blend_premul_span_alpha_dispatch(guint32 *dst, const guint32 *src, int count,
					     guint32 alpha)
	DTK_ARCH_IFUNC(resolve_blend_premul_span_alpha);

#endif /* DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC) */

DtkPaintImpl dtk_paint_selected_impl(DtkPaintKernelId kernel)
{
	if (kernel < 0 || kernel >= DTK_PAINT_KERNEL_COUNT)
		return DTK_PAINT_IMPL_AUTO;
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	if (dtk_resolved_impls[kernel] != DTK_PAINT_IMPL_AUTO)
		return dtk_resolved_impls[kernel];
	return dtk_choose_paint_impl(kernel);
#elif DTK_HAVE_NEON
	return dtk_arch_cpu_has_neon() ? DTK_PAINT_IMPL_NEON : DTK_PAINT_IMPL_SCALAR;
#elif DTK_HAVE_X86_64_SSE2
	return dtk_arch_cpu_has_sse2() ? DTK_PAINT_IMPL_X86_64_SSE2 :
					 DTK_PAINT_IMPL_SCALAR;
#elif DTK_HAVE_X86_32_SIMD
	return DTK_PAINT_IMPL_X86_32;
#else
	return DTK_PAINT_IMPL_SCALAR;
#endif
}

#define DTK_PAINT_BASE_SIMD (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_SIMD)

static DTK_ALWAYS_INLINE void fill_span_opaque(guint32 *DTK_RESTRICT dst, int count,
					       guint32 color)
{
#if DTK_PAINT_BASE_SIMD
	if (DTK_UNLIKELY(dtk_scalar_mode)) {
		fill_span_opaque_scalar(dst, count, color);
		return;
	}
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	fill_span_opaque_dispatch(dst, count, color);
#elif DTK_HAVE_X86_32_SIMD
	dtk_x86_32_paint_fill_span_opaque(dst, count, color);
#elif DTK_HAVE_NEON
	fill_span_opaque_neon(dst, count, color);
#elif DTK_HAVE_X86_64_SSE2
	dtk_x86_64_sse2_paint_fill_span_opaque(dst, count, color);
#endif
#else
	(void)dtk_scalar_mode;
	fill_span_opaque_scalar(dst, count, color);
#endif
}

static DTK_ALWAYS_INLINE void blend_span_uniform(guint32 *DTK_RESTRICT dst, int count,
						 guint32 argb, guint32 cov)
{
#if DTK_PAINT_BASE_SIMD
	if (DTK_UNLIKELY(dtk_scalar_mode)) {
		blend_span_uniform_scalar(dst, count, argb, cov);
		return;
	}
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	blend_span_uniform_dispatch(dst, count, argb, cov);
#elif DTK_HAVE_X86_32_SIMD
	dtk_x86_32_paint_blend_span_uniform(dst, count, argb, cov);
#elif DTK_HAVE_NEON
	blend_span_uniform_neon(dst, count, argb, cov);
#elif DTK_HAVE_X86_64_SSE2
	dtk_x86_64_sse2_paint_blend_span_uniform(dst, count, argb, cov);
#endif
#else
	(void)dtk_scalar_mode;
	blend_span_uniform_scalar(dst, count, argb, cov);
#endif
}

static DTK_ALWAYS_INLINE void glyph_row_blit(guint32 *DTK_RESTRICT dst, guint8 bits,
					     guint32 color)
{
#if DTK_PAINT_BASE_SIMD
	/* The bitmap font is sparse: writing only set pixels beats a full
	 * 8-pixel vector load/select/store for rows with <4 lit pixels. Dense
	 * rows use the vector mask blit kernel (still bit-exact). */
	if (DTK_UNLIKELY(dtk_scalar_mode) ||
	    DTK_LIKELY(__builtin_popcount((unsigned)bits) < 4)) {
		glyph_row_blit_scalar(dst, bits, color);
		return;
	}
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	glyph_row_blit_dispatch(dst, bits, color);
#elif DTK_HAVE_X86_32_SIMD
	dtk_x86_32_paint_glyph_row_blit(dst, bits, color);
#elif DTK_HAVE_NEON
	glyph_row_blit_neon(dst, bits, color);
#elif DTK_HAVE_X86_64_SSE2
	dtk_x86_64_sse2_paint_glyph_row_blit(dst, bits, color);
#endif
#else
	(void)dtk_scalar_mode;
	glyph_row_blit_scalar(dst, bits, color);
#endif
}

static DTK_ALWAYS_INLINE void blend_glyph_row_opaque(guint32 *DTK_RESTRICT dst,
						     const guint8 *DTK_RESTRICT cov,
						     int count, guint32 argb)
{
#if DTK_PAINT_BASE_SIMD
	if (DTK_UNLIKELY(dtk_scalar_mode)) {
		blend_glyph_row_opaque_scalar(dst, cov, count, argb);
		return;
	}
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	blend_glyph_row_opaque_dispatch(dst, cov, count, argb);
#elif DTK_HAVE_X86_32_SIMD
	dtk_x86_32_paint_blend_glyph_row_opaque(dst, cov, count, argb);
#elif DTK_HAVE_NEON
	blend_glyph_row_opaque_neon(dst, cov, count, argb);
#elif DTK_HAVE_X86_64_SSE2
	dtk_x86_64_sse2_paint_blend_glyph_row_opaque(dst, cov, count, argb);
#endif
#else
	(void)dtk_scalar_mode;
	blend_glyph_row_opaque_scalar(dst, cov, count, argb);
#endif
}

static DTK_ALWAYS_INLINE void blend_premul_span_255(guint32 *DTK_RESTRICT dst,
						    const guint32 *DTK_RESTRICT src,
						    int count)
{
	if (count <= 0)
		return;
#if DTK_PAINT_BASE_SIMD
	if (DTK_UNLIKELY(dtk_scalar_mode)) {
		blend_premul_span_255_scalar(dst, src, count);
		return;
	}
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	blend_premul_span_255_dispatch(dst, src, count);
#elif DTK_HAVE_X86_32_SIMD
	dtk_x86_32_paint_blend_premul_span_255(dst, src, count);
#elif DTK_HAVE_NEON
	blend_premul_span_255_neon(dst, src, count);
#elif DTK_HAVE_X86_64_SSE2
	dtk_x86_64_sse2_paint_blend_premul_span_255(dst, src, count);
#endif
#else
	(void)dtk_scalar_mode;
	blend_premul_span_255_scalar(dst, src, count);
#endif
}

static DTK_ALWAYS_INLINE void blend_premul_span_alpha(guint32 *DTK_RESTRICT dst,
						      const guint32 *DTK_RESTRICT src,
						      int count, guint32 alpha)
{
	if (count <= 0)
		return;
#if DTK_PAINT_BASE_SIMD
	if (DTK_UNLIKELY(dtk_scalar_mode)) {
		blend_premul_span_alpha_scalar(dst, src, count, alpha);
		return;
	}
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	blend_premul_span_alpha_dispatch(dst, src, count, alpha);
#elif DTK_HAVE_X86_32_SIMD
	dtk_x86_32_paint_blend_premul_span_alpha(dst, src, count, alpha);
#elif DTK_HAVE_NEON
	blend_premul_span_alpha_neon(dst, src, count, alpha);
#elif DTK_HAVE_X86_64_SSE2
	dtk_x86_64_sse2_paint_blend_premul_span_alpha(dst, src, count, alpha);
#endif
#else
	(void)dtk_scalar_mode;
	blend_premul_span_alpha_scalar(dst, src, count, alpha);
#endif
}

/* ------------------------------------------------------------------ */
/* Surfaces                                                            */
/* ------------------------------------------------------------------ */

DtkPaintSurface *dtk_paint_surface_new(int width, int height, DtkPaintFormat format)
{
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	DtkPaintSurface *surface = g_new0(DtkPaintSurface, 1);
	surface->width = width;
	surface->height = height;
	surface->stride = width * 4;
	surface->format = format;
	surface->pixels = g_malloc0((gsize)surface->stride * (gsize)height);
	return surface;
}

void dtk_paint_surface_free(DtkPaintSurface *surface)
{
	if (!surface)
		return;
	g_free(surface->pixels);
	g_free(surface);
}

void DTK_HOT dtk_paint_surface_clear(DtkPaintSurface *surface, guint32 premultiplied_argb)
{
	if (!surface)
		return;
	if (premultiplied_argb == 0) {
		memset(surface->pixels, 0, (gsize)surface->stride * (gsize)surface->height);
		return;
	}
	guint8 *row = surface->pixels;
	for (int y = 0; y < surface->height; y++) {
		fill_span_opaque((guint32 *)(void *)row, surface->width, premultiplied_argb);
		row += surface->stride;
	}
}

void DTK_HOT dtk_paint_surface_clear_rect(DtkPaintSurface *surface, const DtkRect *rect,
					  guint32 premultiplied_argb)
{
	if (!surface || !rect || rect->width <= 0 || rect->height <= 0)
		return;
	DtkRect full = { 0, 0, surface->width, surface->height };
	DtkRect r;
	if (!dtk_rect_intersect(rect, &full, &r))
		return;
	if (premultiplied_argb == 0) {
		for (int y = r.y; y < r.y + r.height; y++)
			memset(surface->pixels + (gsize)y * surface->stride + (gsize)r.x * 4, 0,
			       (gsize)r.width * 4);
		return;
	}
	for (int y = r.y; y < r.y + r.height; y++) {
		guint32 *row = (guint32 *)(void *)(surface->pixels + (gsize)y * surface->stride +
						   (gsize)r.x * 4);
		fill_span_opaque(row, r.width, premultiplied_argb);
	}
}

void DTK_HOT dtk_paint_surface_copy(DtkPaintSurface *dst, const DtkPaintSurface *src,
				    const DtkRect *clip)
{
	if (!dst || !src)
		return;
	DtkRect full = { 0, 0, dtk_min_int(dst->width, src->width),
			 dtk_min_int(dst->height, src->height) };
	DtkRect r = full;
	if (clip && !dtk_rect_intersect(clip, &full, &r))
		return;
	if (r.x == 0 && r.y == 0 && r.width == dst->width && r.width == src->width &&
	    r.height == dst->height && r.height == src->height &&
	    dst->stride == src->stride && dst->stride == r.width * 4) {
		memcpy(dst->pixels, src->pixels, (gsize)dst->stride * (gsize)dst->height);
		return;
	}
	const guint8 *DTK_RESTRICT sp = src->pixels;
	guint8 *DTK_RESTRICT dp = dst->pixels;
	gsize nbytes = (gsize)r.width * 4;
	gsize xoff = (gsize)r.x * 4;
	for (int y = r.y; y < r.y + r.height; y++)
		memcpy(dp + (gsize)y * dst->stride + xoff, sp + (gsize)y * src->stride + xoff,
		       nbytes);
}

/* ------------------------------------------------------------------ */
/* Canvas                                                              */
/* ------------------------------------------------------------------ */

static DTK_ALWAYS_INLINE DtkCanvasState *canvas_state(DtkPaintCanvas *canvas)
{
	return &canvas->states[canvas->depth];
}

void dtk_canvas_init(DtkPaintCanvas *canvas, DtkPaintSurface *surface)
{
	memset(canvas, 0, sizeof(*canvas));
	canvas->surface = surface;
	DtkCanvasState *s = &canvas->states[0];
	s->clip = (DtkRect){ 0, 0, surface->width, surface->height };
	s->n_rounded = 0;
	s->opacity = 1.0f;
	s->tx = 0;
	s->ty = 0;
}

void dtk_canvas_init_with_clip(DtkPaintCanvas *canvas, DtkPaintSurface *surface,
			       const DtkRect *clip)
{
	dtk_canvas_init(canvas, surface);
	if (!clip)
		return;
	DtkRect inter;
	if (dtk_rect_intersect(&canvas->states[0].clip, clip, &inter))
		canvas->states[0].clip = inter;
	else
		canvas->states[0].clip = (DtkRect){ 0, 0, 0, 0 };
}

gboolean dtk_canvas_save(DtkPaintCanvas *canvas)
{
	if (canvas->depth + 1 >= DTK_CANVAS_MAX_DEPTH)
		return FALSE;
	canvas->states[canvas->depth + 1] = canvas->states[canvas->depth];
	canvas->depth++;
	return TRUE;
}

void dtk_canvas_restore(DtkPaintCanvas *canvas)
{
	if (canvas->depth > 0)
		canvas->depth--;
}

void dtk_canvas_translate(DtkPaintCanvas *canvas, float dx, float dy)
{
	/* Accumulate fractional translations in float state, applying the
	 * integer part to pixel offsets. Nodes use integral layout positions. */
	DtkCanvasState *s = canvas_state(canvas);
	s->tx += (int)lrintf(dx);
	s->ty += (int)lrintf(dy);
}

/* Clamp radii to non-negative values and scale them down uniformly when
 * adjacent corners overlap a side (CSS border-radius overlap rule). */
static inline void normalize_corner_radii(float w, float h, float r[4])
{
	for (int i = 0; i < 4; i++)
		if (!(r[i] > 0.0f))
			r[i] = 0.0f;
	if (w <= 0.0f || h <= 0.0f)
		return;
	float f = 1.0f;
	float s;
	if (r[0] + r[1] > w) {
		s = w / (r[0] + r[1]);
		if (s < f)
			f = s;
	}
	if (r[3] + r[2] > w) {
		s = w / (r[3] + r[2]);
		if (s < f)
			f = s;
	}
	if (r[0] + r[3] > h) {
		s = h / (r[0] + r[3]);
		if (s < f)
			f = s;
	}
	if (r[1] + r[2] > h) {
		s = h / (r[1] + r[2]);
		if (s < f)
			f = s;
	}
	if (f < 1.0f) {
		for (int i = 0; i < 4; i++)
			r[i] *= f;
	}
}

void dtk_canvas_push_clip_radii(DtkPaintCanvas *canvas, float x, float y, float w,
				float h, const float radii[4])
{
	DtkCanvasState *s = canvas_state(canvas);
	float fx = x + (float)s->tx;
	float fy = y + (float)s->ty;
	DtkRect nr = {
		(int)floorf(fx),
		(int)floorf(fy),
		(int)ceilf(fx + w) - (int)floorf(fx),
		(int)ceilf(fy + h) - (int)floorf(fy),
	};
	DtkRect inter;
	if (!dtk_rect_intersect(&s->clip, &nr, &inter)) {
		s->clip = (DtkRect){ 0, 0, 0, 0 };
		return;
	}
	s->clip = inter;
	float r[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	if (radii) {
		for (int i = 0; i < 4; i++)
			r[i] = radii[i] > 0.0f ? radii[i] : 0.0f;
	}
	normalize_corner_radii(w, h, r);
	if ((r[0] > 0.0f || r[1] > 0.0f || r[2] > 0.0f || r[3] > 0.0f) &&
	    s->n_rounded < DTK_CANVAS_MAX_ROUNDED_CLIPS) {
		DtkRoundedClip *rc = &s->rounded[s->n_rounded++];
		/* Keep the original rounded bounds: damage clipping or an outer
		 * clip narrows s->clip, but every corner SDF must be evaluated
		 * against its full rounded rectangle.  Nested rounded clips are
		 * intersected (minimum coverage) instead of replacing the outer
		 * clip, so a card inside a rounded window keeps its own radius. */
		rc->x = fx;
		rc->y = fy;
		rc->width = w;
		rc->height = h;
		for (int i = 0; i < 4; i++)
			rc->radius[i] = r[i];
	}
}

void dtk_canvas_push_clip(DtkPaintCanvas *canvas, float x, float y, float w, float h,
			  float radius)
{
	float r[4] = { radius, radius, radius, radius };
	dtk_canvas_push_clip_radii(canvas, x, y, w, h, r);
}

void dtk_canvas_set_opacity(DtkPaintCanvas *canvas, float opacity)
{
	canvas_state(canvas)->opacity = dtk_clamp_f(opacity, 0.0f, 1.0f);
}

guint32 dtk_canvas_get_opacity(DtkPaintCanvas *canvas)
{
	return (guint32)lrintf(dtk_clamp_f(canvas_state(canvas)->opacity, 0.0f, 1.0f) * 255.0f);
}

/* Signed distance from point (px, py) to a rounded rectangle with per-corner
 * radii in CSS order (TL, TR, BR, BL). Negative inside. Avoids sqrt() for
 * all straight-edge/interior pixels. */
static DTK_ALWAYS_INLINE float rounded_rect_sdf_radii(float px, float py, float x, float y,
						      float w, float h,
						      const float radii[4])
{
	float hw = w * 0.5f, hh = h * 0.5f;
	float lx = px - (x + hw);
	float ly = py - (y + hh);
	int ci;
	if (lx < 0.0f)
		ci = ly < 0.0f ? 0 : 3;
	else
		ci = ly < 0.0f ? 1 : 2;
	float r = radii[ci];
	if (!(r > 0.0f))
		r = 0.0f;
	r = dtk_clamp_f(r, 0.0f, dtk_min_f(hw, hh));
	float qx = fabsf(lx) - (hw - r);
	float qy = fabsf(ly) - (hh - r);
	if (qx <= 0.0f || qy <= 0.0f)
		return dtk_max_f(qx, qy) - r;
	return sqrtf(qx * qx + qy * qy) - r;
}

static DTK_ALWAYS_INLINE float effective_radius(float radius, float w, float h)
{
	float maxr = dtk_min_f(w * 0.5f, h * 0.5f);
	if (radius < 0.0f)
		radius = 0.0f;
	if (radius > maxr)
		radius = maxr;
	return radius;
}

/* High-quality anti-aliased coverage for a pixel at centre (px, py).
 * Straight edges use the exact signed-distance ramp; corner arcs integrate
 * the exact horizontal interior span over 16 sub-scanlines, avoiding the
 * stair-stepping and curvature bias of a single-sample SDF ramp. */
static DTK_ALWAYS_INLINE float rounded_rect_coverage_norm(float px, float py, float x,
							  float y, float w, float h,
							  const float radii[4])
{
	if (!(w > 0.0f) || !(h > 0.0f))
		return 0.0f;
	float hw = w * 0.5f, hh = h * 0.5f;
	float lx = px - (x + hw);
	float ly = py - (y + hh);
	int ci = lx < 0.0f ? (ly < 0.0f ? 0 : 3) : (ly < 0.0f ? 1 : 2);
	float r = radii[ci];
	if (!(r > 0.0f))
		r = 0.0f;
	r = dtk_clamp_f(r, 0.0f, dtk_min_f(hw, hh));
	float qx = fabsf(lx) - (hw - r);
	float qy = fabsf(ly) - (hh - r);
	float sdf;
	if (qx <= 0.0f || qy <= 0.0f)
		sdf = dtk_max_f(qx, qy) - r;
	else
		sdf = sqrtf(qx * qx + qy * qy) - r;
	if (sdf <= -0.75f)
		return 1.0f;
	if (sdf >= 0.75f)
		return 0.0f;
	if (qx <= 0.0f || qy <= 0.0f)
		return dtk_clamp_f(0.5f - sdf, 0.0f, 1.0f);

	float cr[4];
	for (int i = 0; i < 4; i++) {
		float v = radii[i];
		if (!(v > 0.0f))
			v = 0.0f;
		cr[i] = dtk_clamp_f(v, 0.0f, dtk_min_f(hw, hh));
	}
	float x0 = x, x1 = x + w, y0 = y, y1 = y + h;
	float px0 = px - 0.5f, px1 = px + 0.5f;
	const int subrows = 16;
	float acc = 0.0f;
	for (int j = 0; j < subrows; j++) {
		float sy = py - 0.5f + ((float)j + 0.5f) / (float)subrows;
		if (sy < y0 || sy > y1)
			continue;
		float left = x0, right = x1;
		if (cr[0] > 0.0f && sy < y0 + cr[0]) {
			float d = (y0 + cr[0]) - sy;
			float chord = sqrtf(dtk_max_f(0.0f, cr[0] * cr[0] - d * d));
			left = x0 + cr[0] - chord;
		} else if (cr[3] > 0.0f && sy > y1 - cr[3]) {
			float d = sy - (y1 - cr[3]);
			float chord = sqrtf(dtk_max_f(0.0f, cr[3] * cr[3] - d * d));
			left = x0 + cr[3] - chord;
		}
		if (cr[1] > 0.0f && sy < y0 + cr[1]) {
			float d = (y0 + cr[1]) - sy;
			float chord = sqrtf(dtk_max_f(0.0f, cr[1] * cr[1] - d * d));
			right = x1 - cr[1] + chord;
		} else if (cr[2] > 0.0f && sy > y1 - cr[2]) {
			float d = sy - (y1 - cr[2]);
			float chord = sqrtf(dtk_max_f(0.0f, cr[2] * cr[2] - d * d));
			right = x1 - cr[2] + chord;
		}
		float lo = px0 > left ? px0 : left;
		float hi = px1 < right ? px1 : right;
		float span = hi - lo;
		if (span > 0.0f)
			acc += span > 1.0f ? 1.0f : span;
	}
	return acc * (1.0f / (float)subrows);
}

float dtk_rounded_rect_coverage(float px, float py, float x, float y, float w, float h,
				const float radii[4])
{
	if (!radii)
		return rounded_rect_coverage_norm(px, py, x, y, w, h,
						  (const float[4]){ 0, 0, 0, 0 });
	float r[4] = { radii[0], radii[1], radii[2], radii[3] };
	normalize_corner_radii(w, h, r);
	return rounded_rect_coverage_norm(px, py, x, y, w, h, r);
}

static DTK_ALWAYS_INLINE guint32 clip_rounded_coverage(const DtkCanvasState *s, float px,
						       float py)
{
	if (s->n_rounded == 0)
		return 255;
	guint32 best = 255;
	for (guint i = 0; i < s->n_rounded; i++) {
		const DtkRoundedClip *rc = &s->rounded[i];
		float cov = rounded_rect_coverage_norm(px, py, rc->x, rc->y, rc->width,
						       rc->height, rc->radius);
		if (cov <= 0.0f)
			return 0;
		if (cov < 1.0f) {
			guint32 c = (guint32)lrintf(cov * 255.0f);
			if (c < best)
				best = c;
		}
	}
	return best;
}

static DTK_ALWAYS_INLINE guint32 combine_cov(guint32 a, guint32 b, guint32 opacity)
{
	return mul255(mul255(a, b), opacity);
}

static DTK_ALWAYS_INLINE float clamp_unit(float v)
{
	if (!(v > 0.0f))
		return 0.0f;
	if (v > 1.0f)
		return 1.0f;
	return v;
}

void dtk_canvas_blend_premul(DtkPaintCanvas *canvas, int px, int py,
			     float r, float g, float b, float a, guint32 cov)
{
	if (!canvas || !canvas->surface || !canvas->surface->pixels || cov == 0)
		return;
	DtkPaintSurface *surf = canvas->surface;
	DtkCanvasState *s = canvas_state(canvas);
	if (px < s->clip.x || py < s->clip.y || px >= s->clip.x + s->clip.width ||
	    py >= s->clip.y + s->clip.height || px < 0 || py < 0 ||
	    px >= surf->width || py >= surf->height || s->opacity <= 0.0f)
		return;
	if (cov > 255)
		cov = 255;
	guint32 rc = clip_rounded_coverage(s, (float)px + 0.5f, (float)py + 0.5f);
	if (rc == 0)
		return;
	float eff = (float)cov * (1.0f / 255.0f) * ((float)rc * (1.0f / 255.0f)) *
		    clamp_unit(s->opacity);
	if (eff <= 0.0f)
		return;
	float sr = clamp_unit(r) * eff;
	float sg = clamp_unit(g) * eff;
	float sb = clamp_unit(b) * eff;
	float sa = clamp_unit(a) * eff;
	if (sa <= 0.0f && sr <= 0.0f && sg <= 0.0f && sb <= 0.0f)
		return;
	guint32 *row = (guint32 *)(void *)(surf->pixels + (gsize)py * surf->stride);
	guint32 d = row[px];
	float inv = 1.0f - sa;
	float dr = (float)((d >> 16) & 0xff) * (1.0f / 255.0f);
	float dg = (float)((d >> 8) & 0xff) * (1.0f / 255.0f);
	float db = (float)(d & 0xff) * (1.0f / 255.0f);
	float da = (float)((d >> 24) & 0xff) * (1.0f / 255.0f);
	float orr = clamp_unit(sr + dr * inv);
	float og = clamp_unit(sg + dg * inv);
	float ob = clamp_unit(sb + db * inv);
	float oa = clamp_unit(sa + da * inv);
	row[px] = ((guint32)lrintf(oa * 255.0f) << 24) |
		  ((guint32)lrintf(orr * 255.0f) << 16) |
		  ((guint32)lrintf(og * 255.0f) << 8) |
		  (guint32)lrintf(ob * 255.0f);
}

/* Range of pixel-center x coordinates with guaranteed full (255) coverage
 * for row centre @cy of a rounded rectangle. Conservative (inset by
 * DTK_CORE_EPS) so boundary pixels fall back to exact SDF evaluation. */
static DTK_ALWAYS_INLINE void core_x_centers(float x, float y, float w, float h, float rad,
					     float cy, float *lo, float *hi)
{
	if (cy < y || cy > y + h) {
		*lo = 1.0f;
		*hi = 0.0f;
		return;
	}
	if (cy >= y + rad + DTK_CORE_EPS && cy <= y + h - rad - DTK_CORE_EPS) {
		*lo = x;
		*hi = x + w;
	} else {
		*lo = x + rad;
		*hi = x + w - rad;
	}
}

/* Intersect the full-coverage x intervals of every active rounded clip. */
static DTK_ALWAYS_INLINE void
clip_core_x_centers(const DtkCanvasState *s, float cy, float *lo, float *hi)
{
	float l = -1.0e30f;
	float h = 1.0e30f;
	for (guint i = 0; i < s->n_rounded; i++) {
		const DtkRoundedClip *rc = &s->rounded[i];
		float maxr = dtk_max_f(dtk_max_f(rc->radius[0], rc->radius[1]),
				       dtk_max_f(rc->radius[2], rc->radius[3]));
		float rad = effective_radius(maxr, rc->width, rc->height);
		float clo = 0.0f, chi = 0.0f;
		core_x_centers(rc->x, rc->y, rc->width, rc->height, rad, cy, &clo, &chi);
		if (clo > l)
			l = clo;
		if (chi < h)
			h = chi;
	}
	if (h < l) {
		*lo = 1.0f;
		*hi = 0.0f;
		return;
	}
	*lo = l;
	*hi = h;
}

/* Convert a centre-coordinate interval [lo, hi] to a clamped integer pixel
 * index range [*out0, *out1) (pixel centre = px + 0.5). */
static DTK_ALWAYS_INLINE void core_pixel_range(float lo, float hi, int clip_x0, int clip_x1,
					       int *out0, int *out1)
{
	int p0 = (int)ceilf(lo + DTK_CORE_EPS - 0.5f);
	int p1 = (int)floorf(hi - DTK_CORE_EPS - 0.5f) + 1;
	if (p0 < clip_x0)
		p0 = clip_x0;
	if (p1 > clip_x1)
		p1 = clip_x1;
	if (p0 > p1)
		p0 = p1;
	*out0 = p0;
	*out1 = p1;
}

void DTK_HOT dtk_canvas_fill_rect(DtkPaintCanvas *canvas, float x, float y, float w, float h,
				  guint32 argb)
{
	DtkPaintSurface *surf = canvas->surface;
	DtkCanvasState *s = canvas_state(canvas);
	if (DTK_UNLIKELY(w <= 0.0f || h <= 0.0f || (argb >> 24) == 0 || s->opacity <= 0.0f))
		return;
	float fx = x + (float)s->tx;
	float fy = y + (float)s->ty;
	guint32 alpha = argb >> 24;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	gboolean integral = (fx == floorf(fx) && fy == floorf(fy) && w == floorf(w) &&
			     h == floorf(h));

	if (DTK_LIKELY(integral)) {
		DtkRect r = { (int)fx, (int)fy, (int)w, (int)h };
		DtkRect full = { 0, 0, surf->width, surf->height };
		DtkRect c;
		if (!dtk_rect_intersect(&r, &s->clip, &c))
			return;
		DtkRect clamped;
		if (!dtk_rect_intersect(&c, &full, &clamped))
			return;
		c = clamped;
		guint32 color = argb | 0xff000000u;
		gboolean opaque = alpha == 255 && opacity == 255;

		if (s->n_rounded == 0) {
			for (int yy = c.y; yy < c.y + c.height; yy++) {
				guint32 *row = (guint32 *)(void *)(surf->pixels +
								   (gsize)yy * surf->stride);
				if (opaque)
					fill_span_opaque(row + c.x, c.width, color);
				else
					blend_span_uniform(row + c.x, c.width, argb,
							   opacity);
			}
			return;
		}

		int x_end = c.x + c.width;
		for (int yy = c.y; yy < c.y + c.height; yy++) {
			guint32 *row = (guint32 *)(void *)(surf->pixels +
							   (gsize)yy * surf->stride);
			float cy = (float)yy + 0.5f;
			float lo, hi;
			clip_core_x_centers(s, cy, &lo, &hi);
			int cx0, cx1;
			core_pixel_range(lo, hi, c.x, x_end, &cx0, &cx1);
			if (cx0 < cx1) {
				if (opaque)
					fill_span_opaque(row + cx0, cx1 - cx0, color);
				else
					blend_span_uniform(row + cx0, cx1 - cx0, argb,
							   opacity);
			}
			int left_end = (cx0 < cx1) ? cx0 : x_end;
			for (int px = c.x; px < left_end; px++) {
				guint32 clip_cov =
					clip_rounded_coverage(s, (float)px + 0.5f, cy);
				guint32 total = mul255(clip_cov, opacity);
				blend_pixel_total(row, px, argb, alpha, total);
			}
			if (cx0 < cx1) {
				for (int px = cx1; px < x_end; px++) {
					guint32 clip_cov = clip_rounded_coverage(
						s, (float)px + 0.5f, cy);
					guint32 total = mul255(clip_cov, opacity);
					blend_pixel_total(row, px, argb, alpha, total);
				}
			}
		}
		return;
	}

	int ix0 = (int)floorf(fx), iy0 = (int)floorf(fy);
	int ix1 = (int)ceilf(fx + w), iy1 = (int)ceilf(fy + h);
	DtkRect area = { ix0, iy0, ix1 - ix0, iy1 - iy0 };
	DtkRect c;
	if (!dtk_rect_intersect(&area, &s->clip, &c))
		return;
	c.x = dtk_max_int(c.x, 0);
	c.y = dtk_max_int(c.y, 0);
	c.width = dtk_min_int(c.x + c.width, surf->width) - c.x;
	c.height = dtk_min_int(c.y + c.height, surf->height) - c.y;
	if (c.width <= 0 || c.height <= 0)
		return;

	for (int py = c.y; py < c.y + c.height; py++) {
		float cov_y = dtk_clamp_f(dtk_min_f((float)(py + 1), fy + h) -
					  dtk_max_f((float)py, fy), 0.0f, 1.0f);
		if (cov_y <= 0.0f)
			continue;
		guint32 *row = (guint32 *)(void *)(surf->pixels + (gsize)py * surf->stride);
		for (int px = c.x; px < c.x + c.width; px++) {
			float cov_x = dtk_clamp_f(dtk_min_f((float)(px + 1), fx + w) -
						  dtk_max_f((float)px, fx), 0.0f, 1.0f);
			if (cov_x <= 0.0f)
				continue;
			guint32 cov = (guint32)lrintf(cov_x * cov_y * 255.0f);
			guint32 cc = clip_rounded_coverage(s, px + 0.5f, py + 0.5f);
			guint32 total = combine_cov(cov, cc, opacity);
			blend_pixel_total(row, px, argb, alpha, total);
		}
	}
}

void DTK_HOT dtk_canvas_fill_rounded_rect(DtkPaintCanvas *canvas, float x, float y, float w,
					  float h, float radius, guint32 argb)
{
	DtkPaintSurface *surf = canvas->surface;
	DtkCanvasState *s = canvas_state(canvas);
	if (DTK_UNLIKELY(w <= 0.0f || h <= 0.0f || (argb >> 24) == 0 || s->opacity <= 0.0f))
		return;
	if (radius <= 0.0f) {
		dtk_canvas_fill_rect(canvas, x, y, w, h, argb);
		return;
	}
	float fx = x + (float)s->tx;
	float fy = y + (float)s->ty;
	guint32 alpha = argb >> 24;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	DtkRect area = { (int)floorf(fx), (int)floorf(fy), (int)ceilf(w) + 1,
			 (int)ceilf(h) + 1 };
	/* Use exact pixel extents. */
	area.width = (int)ceilf(fx + w) - area.x;
	area.height = (int)ceilf(fy + h) - area.y;
	DtkRect c;
	if (!dtk_rect_intersect(&area, &s->clip, &c))
		return;
	c.x = dtk_max_int(c.x, 0);
	c.y = dtk_max_int(c.y, 0);
	c.width = dtk_min_int(c.x + c.width, surf->width) - c.x;
	c.height = dtk_min_int(c.y + c.height, surf->height) - c.y;
	if (c.width <= 0 || c.height <= 0)
		return;

	gboolean opaque = alpha == 255 && opacity == 255;
	guint32 solid_color = argb | 0xff000000u;
	float r_eff = effective_radius(radius, w, h);
	float r_arr[4] = { r_eff, r_eff, r_eff, r_eff };
	gboolean has_clip_r = s->n_rounded > 0;
	int x_end = c.x + c.width;

	for (int py = c.y; py < c.y + c.height; py++) {
		guint32 *row = (guint32 *)(void *)(surf->pixels + (gsize)py * surf->stride);
		float cy = (float)py + 0.5f;
		float lo, hi;
		if (has_clip_r) {
			clip_core_x_centers(s, cy, &lo, &hi);
			float rlo, rhi;
			core_x_centers(fx, fy, w, h, r_eff, cy, &rlo, &rhi);
			lo = dtk_max_f(lo, rlo);
			hi = dtk_min_f(hi, rhi);
		} else {
			core_x_centers(fx, fy, w, h, r_eff, cy, &lo, &hi);
		}
		int cx0, cx1;
		core_pixel_range(lo, hi, c.x, x_end, &cx0, &cx1);
		if (cx0 < cx1) {
			if (opaque)
				fill_span_opaque(row + cx0, cx1 - cx0, solid_color);
			else
				blend_span_uniform(row + cx0, cx1 - cx0, argb, opacity);
		}
		int left_end = (cx0 < cx1) ? cx0 : x_end;
		for (int px = c.x; px < left_end; px++) {
			float cx = (float)px + 0.5f;
			float covf = rounded_rect_coverage_norm(cx, cy, fx, fy, w, h,
								r_arr);
			if (covf <= 0.0f)
				continue;
			guint32 cov = (guint32)lrintf(covf * 255.0f);
			guint32 clip_cov = has_clip_r ?
						   clip_rounded_coverage(s, cx, cy) :
						   255;
			guint32 total = combine_cov(cov, clip_cov, opacity);
			blend_pixel_total(row, px, argb, alpha, total);
		}
		if (cx0 < cx1) {
			for (int px = cx1; px < x_end; px++) {
				float cx = (float)px + 0.5f;
				float covf = rounded_rect_coverage_norm(cx, cy, fx, fy,
									w, h, r_arr);
				if (covf <= 0.0f)
					continue;
				guint32 cov = (guint32)lrintf(covf * 255.0f);
				guint32 clip_cov = has_clip_r ?
							   clip_rounded_coverage(s, cx, cy) :
							   255;
				guint32 total = combine_cov(cov, clip_cov, opacity);
				blend_pixel_total(row, px, argb, alpha, total);
			}
		}
	}
}

/* ------------------------------------------------------------------ */
/* Text                                                                */
/* ------------------------------------------------------------------ */

static gboolean decode_next(const char *p, gunichar *cp, int *advance)
{
	if ((guchar)p[0] < 0x80) {
		*cp = (guchar)p[0];
		*advance = 1;
		return TRUE;
	}
	gunichar c = g_utf8_get_char_validated(p, -1);
	if (c == (gunichar)-1 || c == (gunichar)-2) {
		*cp = 0xfffd;
		*advance = 1;
		return FALSE;
	}
	*cp = c;
	const char *next = g_utf8_next_char(p);
	*advance = (int)(next - p);
	if (*advance <= 0)
		*advance = 1;
	return TRUE;
}

/* Glyph cache: maps codepoints to glyph descriptors. The current built-in
 * font is a direct bitmap table; the cache hashes lookup results so that
 * future slab/atlas fonts can be swapped in behind the same interface. */
#define DTK_GLYPH_CACHE_SIZE 64
typedef struct {
	gunichar key;
	DtkGlyph glyph;
	gboolean used;
} DtkGlyphCacheSlot;

static DtkGlyphCacheSlot glyph_cache[DTK_GLYPH_CACHE_SIZE];

gboolean dtk_text_lookup_glyph(gunichar codepoint, DtkGlyph *out_glyph)
{
	guint slot = (guint)(codepoint * 2654435761u) % DTK_GLYPH_CACHE_SIZE;
	for (guint probe = 0; probe < DTK_GLYPH_CACHE_SIZE; probe++) {
		DtkGlyphCacheSlot *e = &glyph_cache[(slot + probe) % DTK_GLYPH_CACHE_SIZE];
		if (e->used && e->key == codepoint) {
			if (out_glyph)
				*out_glyph = e->glyph;
			return TRUE;
		}
		if (!e->used)
			break;
	}
	/* For unmapped codepoints substitute '?' and report failure. */
	gboolean mapped = codepoint < DTK_FONT_GLYPHS;
	gunichar glyph_cp = mapped ? codepoint : (gunichar)'?';
	DtkGlyph g = { dtk_font_terminus16[glyph_cp], DTK_FONT_WIDTH, DTK_FONT_HEIGHT,
		       DTK_FONT_ADVANCE };
	/* Insert (evicting the first unused slot; the table is small). */
	for (guint probe = 0; probe < DTK_GLYPH_CACHE_SIZE; probe++) {
		DtkGlyphCacheSlot *e = &glyph_cache[(slot + probe) % DTK_GLYPH_CACHE_SIZE];
		if (!e->used) {
			e->used = TRUE;
			e->key = codepoint;
			e->glyph = g;
			break;
		}
	}
	if (out_glyph)
		*out_glyph = g;
	return mapped;
}

int dtk_text_line_count(const char *text)
{
	if (!text || !*text)
		return 1;
	int lines = 1;
	for (const char *p = text; *p; p++)
		if (*p == '\n')
			lines++;
	return lines;
}

void dtk_text_measure(const char *text, int *width, int *height)
{
	int max_cols = 0, cols = 0, lines = 1;
	if (text) {
		const char *p = text;
		while (*p) {
			gunichar cp;
			int adv;
			if (*p == '\n') {
				max_cols = dtk_max_int(max_cols, cols);
				cols = 0;
				lines++;
				p++;
				continue;
			}
			decode_next(p, &cp, &adv);
			p += adv;
			cols++;
		}
		max_cols = dtk_max_int(max_cols, cols);
	}
	if (width)
		*width = max_cols * DTK_FONT_ADVANCE;
	if (height)
		*height = lines * DTK_FONT_LINE_HEIGHT;
}

void DTK_HOT dtk_canvas_draw_text(DtkPaintCanvas *canvas, const char *text, float x, float y,
				  guint32 argb)
{
	if (!text || !*text || (argb >> 24) == 0)
		return;
	DtkPaintSurface *surf = canvas->surface;
	DtkCanvasState *s = canvas_state(canvas);
	if (s->opacity <= 0.0f)
		return;
	int ox = (int)lrintf(x) + s->tx;
	int oy = (int)lrintf(y) + s->ty;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	gboolean fast_opaque = opacity == 255 && (argb >> 24) == 255 &&
			       s->n_rounded == 0;
	int pen_x = ox;
	int pen_y = oy;
	const char *p = text;
	while (*p) {
		gunichar cp;
		int adv;
		if (*p == '\n') {
			pen_x = ox;
			pen_y += DTK_FONT_LINE_HEIGHT;
			p++;
			continue;
		}
		decode_next(p, &cp, &adv);
		p += adv;
		DtkGlyph g;
		dtk_text_lookup_glyph(cp, &g);
		for (int r = 0; r < g.height; r++) {
			guint8 bits = g.rows[r];
			if (!bits)
				continue;
			int py = pen_y + r;
			if (DTK_LIKELY(fast_opaque && py >= 0 && py < surf->height &&
				       py >= s->clip.y && py < s->clip.y + s->clip.height &&
				       pen_x >= 0 && pen_x + 8 <= surf->width &&
				       pen_x >= s->clip.x &&
				       pen_x + 8 <= s->clip.x + s->clip.width)) {
				guint32 *row = (guint32 *)(void *)(surf->pixels +
								   (gsize)py * surf->stride);
				glyph_row_blit(row + pen_x, bits, argb | 0xff000000u);
				continue;
			}
			if (!dtk_rect_contains(&s->clip, pen_x, py) &&
			    (pen_x + 8 <= s->clip.x || pen_x >= s->clip.x + s->clip.width))
				continue;
			if (py < 0 || py >= surf->height)
				continue;
			guint32 *row = (guint32 *)(void *)(surf->pixels +
							   (gsize)py * surf->stride);
			for (int col = 0; col < 8; col++) {
				if (!(bits & (0x80u >> col)))
					continue;
				int px = pen_x + col;
				if (px < 0 || px >= surf->width)
					continue;
				if (px < s->clip.x || px >= s->clip.x + s->clip.width)
					continue;
				if (py < s->clip.y || py >= s->clip.y + s->clip.height)
					continue;
				guint32 cc = clip_rounded_coverage(s, px + 0.5f,
								   py + 0.5f);
				guint32 total = mul255(cc, opacity);
				blend_pixel_total(row, px, argb, argb >> 24, total);
			}
		}
		pen_x += DTK_FONT_ADVANCE;
	}
}

/* ------------------------------------------------------------------ */
/* Styled text via the embedded font pipeline                          */
/* ------------------------------------------------------------------ */

void dtk_text_style_init_default(DtkTextStyle *style)
{
	if (!style)
		return;
	style->font_size = 16;
	style->font_weight = 400;
	style->font_italic = FALSE;
	style->font_monospace = FALSE;
	style->font_family[0] = '\0';
}

const DtkFontFace *dtk_text_resolve_face(int font_size, int font_weight,
					 gboolean font_italic,
					 gboolean font_monospace)
{
	if (!dtk_font_library_init())
		return NULL;
	return dtk_font_face_lookup(font_size, font_weight, font_italic,
				    font_monospace);
}

const DtkFontFace *dtk_text_style_resolve_face(const DtkTextStyle *style)
{
	DtkTextStyle local;
	if (!style) {
		dtk_text_style_init_default(&local);
		style = &local;
	}
	if (style->font_family[0])
		return dtk_font_face_lookup_family(style->font_family,
						   style->font_size,
						   style->font_weight,
						   style->font_italic,
						   style->font_monospace);
	return dtk_text_resolve_face(style->font_size, style->font_weight,
				     style->font_italic, style->font_monospace);
}

/* Legacy Terminus16 measurement over an explicit byte range (used only when
 * the embedded font resource is unavailable). */
static void legacy_measure_len(const char *text, gssize len, int *out_width,
			       int *out_height, int *out_lines)
{
	int max_cols = 0, cols = 0, lines = 1;
	const char *p = text ? text : "";
	gssize remaining;
	if (!text)
		len = 0;
	if (len < 0)
		len = (gssize)strlen(p);
	remaining = len;
	while (remaining > 0) {
		guchar c = (guchar)*p;
		if (c == '\n') {
			max_cols = dtk_max_int(max_cols, cols);
			cols = 0;
			lines++;
			p++;
			remaining--;
			continue;
		}
		if (c == '\r') {
			p++;
			remaining--;
			continue;
		}
		if (c == '\t') {
			cols += 4;
			p++;
			remaining--;
			continue;
		}
		gunichar cp;
		gssize char_len = 1;
		if (c < 0x80) {
			cp = c;
		} else {
			gunichar v = g_utf8_get_char_validated(p, remaining);
			if (v == (gunichar)-1 || v == (gunichar)-2) {
				cp = 0xfffd;
			} else {
				cp = v;
				const gchar *next = g_utf8_next_char(p);
				char_len = next - p;
				if (char_len < 1 || char_len > remaining)
					char_len = 1;
			}
		}
		if (!dtk_font_codepoint_is_default_ignorable(cp))
			cols++;
		p += char_len;
		remaining -= char_len;
	}
	max_cols = dtk_max_int(max_cols, cols);
	if (out_width)
		*out_width = max_cols * DTK_FONT_ADVANCE;
	if (out_height)
		*out_height = lines * DTK_FONT_LINE_HEIGHT;
	if (out_lines)
		*out_lines = lines;
}

gboolean dtk_text_measure_style_len(const DtkTextStyle *style, const char *text,
				    gssize len, int *width, int *height,
				    int *line_count)
{
	const DtkFontFace *face = dtk_text_style_resolve_face(style);
	if (face) {
		if (dtk_font_measure_text(face, text, len, width, height,
					  line_count))
			return TRUE;
	}
	legacy_measure_len(text, len, width, height, line_count);
	return FALSE;
}

void dtk_text_measure_style(const DtkTextStyle *style, const char *text,
			    int *width, int *height)
{
	dtk_text_measure_style_len(style, text, -1, width, height, NULL);
}

int dtk_text_line_height_style(const DtkTextStyle *style)
{
	const DtkFontFace *face = dtk_text_style_resolve_face(style);
	if (face) {
		int lh = dtk_font_face_get_line_height(face);
		if (lh > 0)
			return lh;
	}
	return DTK_FONT_LINE_HEIGHT;
}

static void draw_glyph_a8(DtkPaintCanvas *canvas, const DtkCanvasState *s,
			  const DtkFontGlyph *g, int x0, int y0, guint32 argb,
			  guint32 opacity, gboolean fast_opaque,
			  gboolean synthetic_italic, const guint8 *cov_lut)
{
	if (!g || !g->coverage || g->width == 0 || g->height == 0)
		return;
	DtkPaintSurface *surf = canvas->surface;
	int clip_x0 = dtk_max_int(s->clip.x, 0);
	int clip_y0 = dtk_max_int(s->clip.y, 0);
	int clip_x1 = dtk_min_int(s->clip.x + s->clip.width, surf->width);
	int clip_y1 = dtk_min_int(s->clip.y + s->clip.height, surf->height);
	if (clip_x1 <= clip_x0 || clip_y1 <= clip_y0)
		return;
	int gw = (int)g->width;
	int gh = (int)g->height;
	int stride = (int)g->stride;
	const guint8 *cov = g->coverage;
	float shear = 0.2f;
	for (int r = 0; r < gh; r++) {
		int py = y0 + r;
		if (py < clip_y0 || py >= clip_y1)
			continue;
		int rx = x0;
		if (synthetic_italic)
			rx += (int)lrintf((float)(g->y_offset - r) * shear);
		int px0 = dtk_max_int(rx, clip_x0);
		int px1 = dtk_min_int(rx + gw, clip_x1);
		if (px1 <= px0)
			continue;
		guint32 *row = (guint32 *)(void *)(surf->pixels +
						   (gsize)py * surf->stride);
		const guint8 *src = cov + (gsize)r * stride + (px0 - rx);
		int count = px1 - px0;
		if (DTK_LIKELY(fast_opaque)) {
			guint32 opaque = argb | 0xff000000u;
			if (DTK_LIKELY(!cov_lut)) {
				if (count >= 8) {
					blend_glyph_row_opaque(row + px0, src, count, argb);
					continue;
				}
				for (int i = 0; i < count; i++) {
					guint32 c = src[i];
					if (c == 255)
						row[px0 + i] = opaque;
					else if (c != 0)
						row[px0 + i] = blend_over(row[px0 + i], argb, c);
				}
			} else {
				for (int i = 0; i < count; i++) {
					guint32 c = cov_lut[src[i]];
					if (c == 255)
						row[px0 + i] = opaque;
					else if (c != 0)
						row[px0 + i] = blend_over(row[px0 + i], argb, c);
				}
			}
		} else {
			for (int i = 0; i < count; i++) {
				guint32 c = cov_lut ? cov_lut[src[i]] : (guint32)src[i];
				if (c == 0)
					continue;
				int px = px0 + i;
				guint32 total;
				if (DTK_UNLIKELY(s->n_rounded > 0)) {
					guint32 cc = clip_rounded_coverage(
						s, (float)px + 0.5f,
						(float)py + 0.5f);
					total = combine_cov(c, cc, opacity);
				} else {
					total = mul255(c, opacity);
				}
				blend_pixel_total(row, px, argb, argb >> 24,
						  total);
			}
		}
	}
}

/* Resampled glyph blit for fractional font/cell zoom. Source A8 coverage is
 * bilinearly sampled into a w*sx x h*sy destination box; honors the same
 * clip, opacity, rounded-clip and gamma handling as the unscaled path. */
static void draw_glyph_a8_scaled(DtkPaintCanvas *canvas, const DtkCanvasState *s,
				 const DtkFontGlyph *g, int x0, int y0, guint32 argb,
				 guint32 opacity, gboolean fast_opaque,
				 gboolean synthetic_italic, float sx, float sy,
				 const guint8 *cov_lut)
{
	if (!g || !g->coverage || g->width == 0 || g->height == 0)
		return;
	DtkPaintSurface *surf = canvas->surface;
	int clip_x0 = dtk_max_int(s->clip.x, 0);
	int clip_y0 = dtk_max_int(s->clip.y, 0);
	int clip_x1 = dtk_min_int(s->clip.x + s->clip.width, surf->width);
	int clip_y1 = dtk_min_int(s->clip.y + s->clip.height, surf->height);
	if (clip_x1 <= clip_x0 || clip_y1 <= clip_y0)
		return;
	int gw = (int)g->width;
	int gh = (int)g->height;
	int stride = (int)g->stride;
	const guint8 *cov = g->coverage;
	int dw = (int)lrintf((float)gw * sx);
	int dh = (int)lrintf((float)gh * sy);
	if (dw < 1)
		dw = 1;
	if (dh < 1)
		dh = 1;
	if (dw > 2048 || dh > 2048)
		return;
	float xr = (float)gw / (float)dw;
	float yr = (float)gh / (float)dh;
	int py0 = dtk_max_int(y0, clip_y0);
	int py1 = dtk_min_int(y0 + dh, clip_y1);
	for (int py = py0; py < py1; py++) {
		int dy = py - y0;
		float fy = ((float)dy + 0.5f) * yr - 0.5f;
		int iy0 = (int)floorf(fy);
		float wy = fy - (float)iy0;
		if (iy0 < 0) {
			iy0 = 0;
			wy = 0.0f;
		}
		int iy1 = iy0 + 1;
		if (iy1 >= gh) {
			iy1 = gh - 1;
			wy = 0.0f;
		}
		const guint8 *row0 = cov + (gsize)iy0 * stride;
		const guint8 *row1 = cov + (gsize)iy1 * stride;
		int rx = x0;
		if (synthetic_italic)
			rx += (int)lrintf((float)(gh - dy) * 0.2f);
		int px0 = dtk_max_int(rx, clip_x0);
		int px1 = dtk_min_int(rx + dw, clip_x1);
		if (px1 <= px0)
			continue;
		guint32 *row = (guint32 *)(void *)(surf->pixels +
						   (gsize)py * surf->stride);
		for (int px = px0; px < px1; px++) {
			int dx = px - rx;
			float fx = ((float)dx + 0.5f) * xr - 0.5f;
			int ix0 = (int)floorf(fx);
			float wx = fx - (float)ix0;
			if (ix0 < 0) {
				ix0 = 0;
				wx = 0.0f;
			}
			int ix1 = ix0 + 1;
			if (ix1 >= gw) {
				ix1 = gw - 1;
				wx = 0.0f;
			}
			float top = (float)row0[ix0] * (1.0f - wx) + (float)row0[ix1] * wx;
			float bot = (float)row1[ix0] * (1.0f - wx) + (float)row1[ix1] * wx;
			float val = top * (1.0f - wy) + bot * wy;
			int cv = (int)(val + 0.5f);
			if (cv <= 0)
				continue;
			if (cv > 255)
				cv = 255;
			guint32 c = cov_lut ? cov_lut[cv] : (guint32)cv;
			if (c == 0)
				continue;
			if (DTK_LIKELY(fast_opaque)) {
				if (c == 255)
					row[px] = argb | 0xff000000u;
				else
					row[px] = blend_over(row[px], argb, c);
			} else {
				guint32 total;
				if (DTK_UNLIKELY(s->n_rounded > 0)) {
					guint32 cc = clip_rounded_coverage(
						s, (float)px + 0.5f, (float)py + 0.5f);
					total = combine_cov(c, cc, opacity);
				} else {
					total = mul255(c, opacity);
				}
				blend_pixel_total(row, px, argb, argb >> 24, total);
			}
		}
	}
}

/* Split a 26.6 x coordinate into an integer base pixel and the nearest
 * quarter-pixel phase (0..3). The rendered phase glyph already includes the
 * fractional outline shift, so it is drawn at base + glyph->x_offset. */
static DTK_ALWAYS_INLINE void split_subpixel_26_6(gint v, int *out_base,
						  guint *out_phase)
{
	int n = v >= 0 ? (v + 8) / 16 : -((-v + 8) / 16);
	int base = n / 4;
	int phase = n - base * 4;
	if (phase < 0) {
		phase += 4;
		base--;
	}
	*out_base = base;
	*out_phase = (guint)phase;
}

static int round_26_6(gint v)
{
	return v >= 0 ? (v + 32) >> 6 : -(((-v) + 32) >> 6);
}

/* Shape + draw a FreeType-backed text run. Used only when the face comes
 * from the optional runtime backend (embedded atlas faces keep the exact
 * unshaped path). */
static void draw_text_face_freetype(DtkPaintCanvas *canvas,
				    const DtkCanvasState *s,
				    const char *text, float x, float y,
				    guint32 argb, guint32 opacity,
				    gboolean fast_opaque,
				    const DtkFontFace *face, int ascent,
				    int line_height, const guint8 *cov_lut)
{
	int ox = (int)lrintf(x) + s->tx;
	int line_y = (int)lrintf(y) + s->ty;
	gint pen26 = (gint)ox * 64;
	gint space_adv = 0;
	const DtkFontGlyph *space = dtk_font_get_glyph(face, ' ');
	if (space)
		space_adv = space->advance_26_6 ? space->advance_26_6 :
						  space->advance * 64;
	const char *p = text;
	while (*p) {
		if (*p == '\n') {
			pen26 = (gint)ox * 64;
			line_y += line_height;
			p++;
			continue;
		}
		if (*p == '\r') {
			p++;
			continue;
		}
		if (*p == '\t') {
			pen26 += space_adv * 4;
			p++;
			continue;
		}
		const char *start = p;
		while (*p && *p != '\n' && *p != '\r' && *p != '\t')
			p++;
		gssize seg_len = (gssize)(p - start);
		DtkFontShapedRun *run = NULL;
		if (!dtk_font_shape_text(face, start, seg_len, &run)) {
			/* Defensive fallback: advance one decoded codepoint. */
			if (*p) {
				p++;
				continue;
			}
			break;
		}
		if (!run) {
			if (!*p)
				break;
			continue;
		}
		int baseline = line_y + ascent;
		for (guint i = 0; i < run->n_glyphs; i++) {
			const DtkFontShapedGlyph *sg = &run->glyphs[i];
			gint origin26 = pen26 + sg->x_offset;
			int base_x = 0;
			guint phase = 0;
			split_subpixel_26_6(origin26, &base_x, &phase);
			const DtkFontGlyph *g = dtk_font_get_shaped_glyph(
				face, sg->codepoint, sg->glyph_id, phase);
			if (!g && sg->glyph_id != 0)
				g = dtk_font_get_glyph_subpixel(face,
								sg->codepoint,
								phase);
			if (g) {
				int gx = base_x + g->x_offset;
				int gy = baseline - g->y_offset -
					 round_26_6(sg->y_offset);
				draw_glyph_a8(canvas, s, g, gx, gy, argb,
					      opacity, fast_opaque, FALSE, cov_lut);
			}
			pen26 += sg->x_advance;
		}
		dtk_font_shaped_run_free(run);
		if (!*p)
			break;
	}
}

#define DTK_GLYPH_LOOKUP_CACHE 512
typedef struct {
	const DtkFontFace *face;
	gunichar cp;
	const DtkFontGlyph *glyph;
} DtkGlyphLookupEntry;

static _Thread_local DtkGlyphLookupEntry glyph_lookup_cache[DTK_GLYPH_LOOKUP_CACHE];

static DTK_ALWAYS_INLINE const DtkFontGlyph *
glyph_lookup_cached(const DtkFontFace *face, gunichar cp)
{
	uint32_t h = (uint32_t)cp * 2654435761u ^
		     (uint32_t)(((uintptr_t)face) >> 4);
	DtkGlyphLookupEntry *e = &glyph_lookup_cache[h & (DTK_GLYPH_LOOKUP_CACHE - 1)];
	if (DTK_LIKELY(e->face == face && e->cp == cp))
		return e->glyph;
	const DtkFontGlyph *g = dtk_font_get_glyph(face, cp);
	e->face = face;
	e->cp = cp;
	e->glyph = g;
	return g;
}

void DTK_HOT dtk_canvas_draw_text_face(DtkPaintCanvas *canvas, const char *text,
				       float x, float y, guint32 argb,
				       const DtkTextStyle *style,
				       const DtkFontFace *face)
{
	if (!canvas || !text || !*text || (argb >> 24) == 0)
		return;
	DtkCanvasState *s = canvas_state(canvas);
	if (s->opacity <= 0.0f)
		return;
	DtkTextStyle st;
	if (style)
		st = *style;
	else
		dtk_text_style_init_default(&st);
	if (!face)
		face = dtk_text_style_resolve_face(&st);
	if (!face) {
		dtk_canvas_draw_text(canvas, text, x, y, argb);
		return;
	}
	int ascent = dtk_font_face_get_ascent(face);
	int line_height = dtk_font_face_get_line_height(face);
	if (line_height <= 0)
		line_height = DTK_FONT_LINE_HEIGHT;
	if (ascent < 0)
		ascent = 0;
	gboolean synthetic_italic = dtk_font_face_get_synthetic_italic(face);
	/* FreeType faces bake synthetic italic shear into the outline during
	 * glyph load; only atlas faces need the row-wise shear fallback. */
	gboolean is_freetype = dtk_font_face_get_resource_path(face) == NULL;
	gboolean row_shear = synthetic_italic && !is_freetype;
	int ox = (int)lrintf(x) + s->tx;
	int line_y = (int)lrintf(y) + s->ty;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	gboolean fast_opaque = opacity == 255 && (argb >> 24) == 255 &&
			       s->n_rounded == 0;
	guint8 cov_lut[256];
	gboolean identity_lut = text_gamma_get_lut(cov_lut);
	if (is_freetype) {
		draw_text_face_freetype(canvas, s, text, x, y, argb, opacity,
					fast_opaque, face, ascent, line_height,
					identity_lut ? NULL : cov_lut);
		return;
	}
	int pen_x = ox;
	const char *p = text;
	const DtkFontGlyph *space = glyph_lookup_cached(face, ' ');
	int space_adv = space ? space->advance : (st.font_size / 4 > 0 ? st.font_size / 4 : 4);
	int clip_x0 = dtk_max_int(s->clip.x, 0);
	int clip_y0 = dtk_max_int(s->clip.y, 0);
	int clip_x1 = dtk_min_int(s->clip.x + s->clip.width, canvas->surface->width);
	int clip_y1 = dtk_min_int(s->clip.y + s->clip.height, canvas->surface->height);
	gboolean fast_glyph_path = fast_opaque && identity_lut && !row_shear;
#if DTK_HAVE_NEON
	fast_glyph_path = fast_glyph_path && !DTK_UNLIKELY(dtk_scalar_mode);
#endif
	while (*p) {
		guchar first = (guchar)*p;
		if (first == '\n') {
			pen_x = ox;
			line_y += line_height;
			p++;
			continue;
		}
		if (first == '\r') {
			p++;
			continue;
		}
		if (first == '\t') {
			pen_x += space_adv * 4;
			p++;
			continue;
		}
		gunichar cp;
		int adv;
		decode_next(p, &cp, &adv);
		p += adv;
		if (dtk_font_codepoint_is_default_ignorable(cp))
			continue;
		const DtkFontGlyph *g = glyph_lookup_cached(face, cp);
		if (!g)
			continue;
		if (cp == ' ') {
			pen_x += g->advance;
			continue;
		}
		int baseline = line_y + ascent;
		int gx = pen_x + g->x_offset;
		int gy = baseline - g->y_offset;
		if (DTK_LIKELY(fast_glyph_path) && g->coverage &&
		    gx >= clip_x0 && gy >= clip_y0 &&
		    gx + (int)g->width <= clip_x1 &&
		    gy + (int)g->height <= clip_y1) {
#if DTK_HAVE_NEON
			int gw = (int)g->width;
			int gh = (int)g->height;
			int stride = (int)g->stride;
			const guint8 *cov = g->coverage;
			DtkPaintSurface *surf = canvas->surface;
			for (int r = 0; r < gh; r++) {
				const guint8 *src = cov + (gsize)r * stride;
				gboolean nonzero = FALSE;
				int k = 0;
				for (; k + 8 <= gw; k += 8) {
					guint64 v;
					memcpy(&v, src + k, sizeof(v));
					if (v) {
						nonzero = TRUE;
						break;
					}
				}
				for (; !nonzero && k < gw; k++)
					if (src[k]) {
						nonzero = TRUE;
						break;
					}
				if (!nonzero)
					continue;
				guint32 *row = (guint32 *)(void *)(surf->pixels +
							(gsize)(gy + r) * surf->stride) + gx;
				blend_glyph_row_opaque(row, src, gw, argb);
			}
#else
			draw_glyph_a8(canvas, s, g, gx, gy, argb, opacity,
				      fast_opaque, row_shear,
				      identity_lut ? NULL : cov_lut);
#endif
		} else {
			draw_glyph_a8(canvas, s, g, gx, gy, argb, opacity,
				      fast_opaque, row_shear,
				      identity_lut ? NULL : cov_lut);
		}
		pen_x += g->advance;
	}
}

void DTK_HOT dtk_canvas_draw_text_face_scaled(DtkPaintCanvas *canvas, const char *text,
						float x, float y, guint32 argb,
						const DtkTextStyle *style,
						const DtkFontFace *face,
						float scale_x, float scale_y)
{
	if (!canvas || !text || !*text || (argb >> 24) == 0)
		return;
	if (!(scale_x > 0.0f))
		scale_x = 1.0f;
	if (!(scale_y > 0.0f))
		scale_y = 1.0f;
	if (scale_x == 1.0f && scale_y == 1.0f) {
		dtk_canvas_draw_text_face(canvas, text, x, y, argb, style, face);
		return;
	}
	DtkCanvasState *s = canvas_state(canvas);
	if (s->opacity <= 0.0f)
		return;
	DtkTextStyle st;
	if (style)
		st = *style;
	else
		dtk_text_style_init_default(&st);
	if (!face)
		face = dtk_text_style_resolve_face(&st);
	if (!face) {
		dtk_canvas_draw_text(canvas, text, x, y, argb);
		return;
	}
	int ascent = dtk_font_face_get_ascent(face);
	int line_height = dtk_font_face_get_line_height(face);
	if (line_height <= 0)
		line_height = DTK_FONT_LINE_HEIGHT;
	if (ascent < 0)
		ascent = 0;
	gboolean synthetic_italic = dtk_font_face_get_synthetic_italic(face);
	int ox = (int)lrintf(x) + s->tx;
	int line_y = (int)lrintf(y) + s->ty;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	gboolean fast_opaque = opacity == 255 && (argb >> 24) == 255 &&
			       s->n_rounded == 0;
	guint8 cov_lut[256];
	gboolean identity_lut = text_gamma_get_lut(cov_lut);
	float pen_x = (float)ox;
	const char *p = text;
	const DtkFontGlyph *space = glyph_lookup_cached(face, ' ');
	float space_adv = space ? (float)space->advance
				: (float)(st.font_size / 4 > 0 ? st.font_size / 4 : 4);
	float scaled_ascent = (float)ascent * scale_y;
	float scaled_line_h = (float)line_height * scale_y;
	while (*p) {
		guchar first = (guchar)*p;
		if (first == '\n') {
			pen_x = (float)ox;
			line_y += (int)lrintf(scaled_line_h);
			p++;
			continue;
		}
		if (first == '\r') {
			p++;
			continue;
		}
		if (first == '\t') {
			pen_x += space_adv * 4.0f * scale_x;
			p++;
			continue;
		}
		gunichar cp;
		int adv;
		decode_next(p, &cp, &adv);
		p += adv;
		if (dtk_font_codepoint_is_default_ignorable(cp))
			continue;
		const DtkFontGlyph *g = glyph_lookup_cached(face, cp);
		if (!g)
			continue;
		int gx = (int)lrintf(pen_x + (float)g->x_offset * scale_x);
		int gy = (int)lrintf((float)line_y + scaled_ascent -
				     (float)g->y_offset * scale_y);
		draw_glyph_a8_scaled(canvas, s, g, gx, gy, argb, opacity,
				     fast_opaque, synthetic_italic, scale_x,
				     scale_y, identity_lut ? NULL : cov_lut);
		pen_x += (float)g->advance * scale_x;
	}
}

void DTK_HOT dtk_canvas_draw_text_styled(DtkPaintCanvas *canvas, const char *text, float x,
					float y, guint32 argb,
					const DtkTextStyle *style)
{
	const DtkFontFace *face = dtk_text_style_resolve_face(style);
	dtk_canvas_draw_text_face(canvas, text, x, y, argb, style, face);
}

/* ------------------------------------------------------------------ */
/* Image blit (straight ARGB8888 source, nearest-neighbour scaling)    */
/* ------------------------------------------------------------------ */

static DTK_ALWAYS_INLINE guint32
blend_over_premultiplied(guint32 dst, guint32 src, guint32 cov)
{
	guint32 sa = mul255(src >> 24, cov);
	if (sa == 0)
		return dst;
	guint32 sr = mul255((src >> 16) & 0xff, cov);
	guint32 sg = mul255((src >> 8) & 0xff, cov);
	guint32 sb = mul255(src & 0xff, cov);
	if (sa == 255)
		return (0xffu << 24) | (sr << 16) | (sg << 8) | sb;
	guint32 inv = 255 - sa;
	guint32 dr = (dst >> 16) & 0xff;
	guint32 dg = (dst >> 8) & 0xff;
	guint32 db = dst & 0xff;
	guint32 da = dst >> 24;
	guint32 or_ = sr + mul255(dr, inv);
	guint32 og = sg + mul255(dg, inv);
	guint32 ob = sb + mul255(db, inv);
	guint32 oa = sa + mul255(da, inv);
	return (oa << 24) | (or_ << 16) | (og << 8) | ob;
}

void dtk_canvas_blit_premultiplied(DtkPaintCanvas *canvas, const DtkPaintSurface *src,
				   float dx, float dy, float dw, float dh)
{
	if (!src || !src->pixels || src->width <= 0 || src->height <= 0 || dw <= 0.0f ||
	    dh <= 0.0f)
		return;
	DtkPaintSurface *surf = canvas->surface;
	DtkCanvasState *s = canvas_state(canvas);
	float fx = dx + (float)s->tx, fy = dy + (float)s->ty;
	DtkRect area;
	area.x = (int)floorf(fx);
	area.y = (int)floorf(fy);
	area.width = (int)ceilf(fx + dw) - area.x;
	area.height = (int)ceilf(fy + dh) - area.y;
	DtkRect c;
	if (!dtk_rect_intersect(&area, &s->clip, &c))
		return;
	c.x = dtk_max_int(c.x, 0);
	c.y = dtk_max_int(c.y, 0);
	c.width = dtk_min_int(c.x + c.width, surf->width) - c.x;
	c.height = dtk_min_int(c.y + c.height, surf->height) - c.y;
	if (c.width <= 0 || c.height <= 0)
		return;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	/* Integer-aligned 1:1 blit fully inside the clip: batch source-over
	 * spans instead of per-pixel nearest-neighbour and coverage math. */
	if (dw == (float)src->width && dh == (float)src->height &&
	    fx == floorf(fx) && fy == floorf(fy) && opacity == 255 &&
	    s->n_rounded == 0) {
		int idst_x = (int)fx, idst_y = (int)fy;
		if (idst_x >= s->clip.x && idst_y >= s->clip.y &&
		    idst_x + src->width <= s->clip.x + s->clip.width &&
		    idst_y + src->height <= s->clip.y + s->clip.height &&
		    idst_x >= 0 && idst_y >= 0 &&
		    idst_x + src->width <= surf->width &&
		    idst_y + src->height <= surf->height) {
			for (int py = 0; py < src->height; py++) {
				guint32 *drow = (guint32 *)(void *)(surf->pixels +
						(gsize)(idst_y + py) * surf->stride) + idst_x;
				const guint32 *srow = (const guint32 *)(const void *)(src->pixels +
						(gsize)py * src->stride);
				blend_premul_span_255(drow, srow, src->width);
			}
			return;
		}
	}
	/* Fractional/scaled nearest-neighbour blit without rounded clipping or
	 * global opacity: precompute the source column map once and skip the
	 * per-pixel coverage math/float division; opaque source pixels copy
	 * directly.  Same mapping formula keeps output bit-exact with the
	 * generic scalar loop. */
	if (opacity == 255 && s->n_rounded == 0) {
		enum { XMAP_STACK = 2048 };
		int xmap_stack[XMAP_STACK];
		int *xmap = c.width <= XMAP_STACK ? xmap_stack :
							   g_new(int, c.width);
		for (int i = 0; i < c.width; i++) {
			int sx = (int)(((float)(c.x + i) + 0.5f - fx) *
				       (float)src->width / dw);
			xmap[i] = (sx >= 0 && sx < src->width) ? sx : -1;
		}
		for (int py = c.y; py < c.y + c.height; py++) {
			int sy = (int)(((float)py + 0.5f - fy) * (float)src->height / dh);
			if (sy < 0 || sy >= src->height)
				continue;
			guint32 *row =
				(guint32 *)(void *)(surf->pixels + (gsize)py * surf->stride) +
				c.x;
			const guint32 *srow =
				(const guint32 *)(const void *)(src->pixels +
							      (gsize)sy * src->stride);
			for (int i = 0; i < c.width; i++) {
				int sx = xmap[i];
				if (sx < 0)
					continue;
				guint32 sp = srow[sx];
				guint32 sa = sp >> 24;
				if (sa == 0)
					continue;
				if (sa == 255)
					row[i] = sp;
				else
					row[i] = blend_over_premultiplied(row[i], sp, 255);
			}
		}
		if (xmap != xmap_stack)
			g_free(xmap);
		return;
	}
	for (int py = c.y; py < c.y + c.height; py++) {
		int sy = (int)(((float)py + 0.5f - fy) * (float)src->height / dh);
		if (sy < 0 || sy >= src->height)
			continue;
		guint32 *row = (guint32 *)(void *)(surf->pixels + (gsize)py * surf->stride);
		const guint32 *srow =
			(const guint32 *)(const void *)(src->pixels + (gsize)sy * src->stride);
		for (int px = c.x; px < c.x + c.width; px++) {
			int sx = (int)(((float)px + 0.5f - fx) * (float)src->width / dw);
			if (sx < 0 || sx >= src->width)
				continue;
			guint32 sp = srow[sx];
			if ((sp >> 24) == 0)
				continue;
			guint32 cov = combine_cov(255, clip_rounded_coverage(s, px + 0.5f,
									    py + 0.5f),
						  opacity);
			if (cov)
				row[px] = blend_over_premultiplied(row[px], sp, cov);
		}
	}
}

void dtk_canvas_blit_argb(DtkPaintCanvas *canvas, const guint8 *src, int src_width,
			  int src_height, int src_stride, float dx, float dy, float dw,
			  float dh)
{
	if (!src || src_width <= 0 || src_height <= 0 || dw <= 0.0f || dh <= 0.0f)
		return;
	DtkPaintSurface *surf = canvas->surface;
	DtkCanvasState *s = canvas_state(canvas);
	float fx = dx + (float)s->tx, fy = dy + (float)s->ty;
	DtkRect area = { (int)floorf(fx), (int)floorf(fy), (int)ceilf(dw) + 1,
			 (int)ceilf(dh) + 1 };
	area.width = (int)ceilf(fx + dw) - area.x;
	area.height = (int)ceilf(fy + dh) - area.y;
	DtkRect c;
	if (!dtk_rect_intersect(&area, &s->clip, &c))
		return;
	c.x = dtk_max_int(c.x, 0);
	c.y = dtk_max_int(c.y, 0);
	c.width = dtk_min_int(c.x + c.width, surf->width) - c.x;
	c.height = dtk_min_int(c.y + c.height, surf->height) - c.y;
	guint32 opacity = dtk_canvas_get_opacity(canvas);
	for (int py = c.y; py < c.y + c.height; py++) {
		int sy = (int)(((float)py + 0.5f - fy) * (float)src_height / dh);
		if (sy < 0 || sy >= src_height)
			continue;
		guint32 *row = (guint32 *)(void *)(surf->pixels + (gsize)py * surf->stride);
		const guint8 *srow = src + (gsize)sy * src_stride;
		for (int px = c.x; px < c.x + c.width; px++) {
			int sx = (int)(((float)px + 0.5f - fx) * (float)src_width / dw);
			if (sx < 0 || sx >= src_width)
				continue;
			/* Source is a straight RGBA byte stream (R,G,B,A); decode
			 * explicitly so the result does not depend on host endianness. */
			const guint8 *p = srow + (gsize)sx * 4u;
			guint32 argb = ((guint32)p[3] << 24) | ((guint32)p[0] << 16) |
				       ((guint32)p[1] << 8) | (guint32)p[2];
			guint32 cov = combine_cov(255, clip_rounded_coverage(s, px + 0.5f,
									    py + 0.5f),
						  opacity);
			if (cov)
				row[px] = blend_over(row[px], argb, cov);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Cached-layer / affine texture compositor                            */
/* ------------------------------------------------------------------ */

/* Premultiplied-source-over-destination span blend.  @alpha is a hoisted
 * 0..255 opacity byte; the source premultiplied channels are scaled by it. */
static void DTK_HOT
blend_premul_span_255_scalar(guint32 *DTK_RESTRICT dst, const guint32 *DTK_RESTRICT src,
			     int count)
{
	for (int i = 0; i < count; i++) {
		guint32 sp = src[i];
		guint32 sa = sp >> 24;
		guint32 inv = 255u - sa;
		guint32 sr = (sp >> 16) & 0xffu;
		guint32 sg = (sp >> 8) & 0xffu;
		guint32 sb = sp & 0xffu;
		guint32 d = dst[i];
		guint32 dr = (d >> 16) & 0xffu;
		guint32 dg = (d >> 8) & 0xffu;
		guint32 db = d & 0xffu;
		guint32 da = d >> 24;
		guint32 orr = sr + mul255(dr, inv);
		guint32 og = sg + mul255(dg, inv);
		guint32 ob = sb + mul255(db, inv);
		guint32 oa = sa + mul255(da, inv);
		dst[i] = (oa << 24) | (orr << 16) | (og << 8) | ob;
	}
}

static void DTK_HOT
blend_premul_span_alpha_scalar(guint32 *DTK_RESTRICT dst,
			       const guint32 *DTK_RESTRICT src, int count, guint32 alpha)
{
	for (int i = 0; i < count; i++) {
		guint32 sp = src[i];
		guint32 sa = mul255(sp >> 24, alpha);
		guint32 inv = 255u - sa;
		guint32 sr = mul255((sp >> 16) & 0xffu, alpha);
		guint32 sg = mul255((sp >> 8) & 0xffu, alpha);
		guint32 sb = mul255(sp & 0xffu, alpha);
		guint32 d = dst[i];
		guint32 dr = (d >> 16) & 0xffu;
		guint32 dg = (d >> 8) & 0xffu;
		guint32 db = d & 0xffu;
		guint32 da = d >> 24;
		guint32 orr = sr + mul255(dr, inv);
		guint32 og = sg + mul255(dg, inv);
		guint32 ob = sb + mul255(db, inv);
		guint32 oa = sa + mul255(da, inv);
		dst[i] = (oa << 24) | (orr << 16) | (og << 8) | ob;
	}
}

#if DTK_HAVE_NEON
/* Process 8 pixels per iteration using VLD4/VST4 so each channel is a
 * separate byte vector.  This avoids ARMv7 table lookups and produces the
 * same channel-wise mul255 math as the scalar reference.  DTK_NEON_CH_*
 * abstracts the 0xAARRGGBB memory byte order (B,G,R,A on little-endian,
 * A,R,G,B on big-endian BE8). */
static void DTK_HOT
blend_premul_span_255_neon(guint32 *DTK_RESTRICT dst, const guint32 *DTK_RESTRICT src,
			   int count)
{
	int i = 0;
	for (; i + 8 <= count; i += 8) {
		uint8x8x4_t s = vld4_u8((const uint8_t *)(const void *)(src + i));
		uint8x8x4_t d = vld4_u8((const uint8_t *)(dst + i));
		uint16x8_t sa = vmovl_u8(s.val[DTK_NEON_CH_A]);
		uint16x8_t inv = vsubq_u16(vdupq_n_u16(255), sa);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_B] = vqmovn_u16(vaddq_u16(
			vmovl_u8(s.val[DTK_NEON_CH_B]),
			mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_B]), inv)));
		o.val[DTK_NEON_CH_G] = vqmovn_u16(vaddq_u16(
			vmovl_u8(s.val[DTK_NEON_CH_G]),
			mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_G]), inv)));
		o.val[DTK_NEON_CH_R] = vqmovn_u16(vaddq_u16(
			vmovl_u8(s.val[DTK_NEON_CH_R]),
			mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_R]), inv)));
		o.val[DTK_NEON_CH_A] = vqmovn_u16(vaddq_u16(
			sa, mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_A]), inv)));
		vst4_u8((uint8_t *)(dst + i), o);
	}
	if (i < count)
		blend_premul_span_255_scalar(dst + i, src + i, count - i);
}

static void DTK_HOT
blend_premul_span_alpha_neon(guint32 *DTK_RESTRICT dst, const guint32 *DTK_RESTRICT src,
			     int count, guint32 alpha)
{
	uint16x8_t av = vdupq_n_u16((uint16_t)alpha);
	int i = 0;
	for (; i + 8 <= count; i += 8) {
		uint8x8x4_t s = vld4_u8((const uint8_t *)(const void *)(src + i));
		uint8x8x4_t d = vld4_u8((const uint8_t *)(dst + i));
		uint16x8_t sb = mul255_u16(vmovl_u8(s.val[DTK_NEON_CH_B]), av);
		uint16x8_t sg = mul255_u16(vmovl_u8(s.val[DTK_NEON_CH_G]), av);
		uint16x8_t sr = mul255_u16(vmovl_u8(s.val[DTK_NEON_CH_R]), av);
		uint16x8_t sa = mul255_u16(vmovl_u8(s.val[DTK_NEON_CH_A]), av);
		uint16x8_t inv = vsubq_u16(vdupq_n_u16(255), sa);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_B] = vqmovn_u16(vaddq_u16(
			sb, mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_B]), inv)));
		o.val[DTK_NEON_CH_G] = vqmovn_u16(vaddq_u16(
			sg, mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_G]), inv)));
		o.val[DTK_NEON_CH_R] = vqmovn_u16(vaddq_u16(
			sr, mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_R]), inv)));
		o.val[DTK_NEON_CH_A] = vqmovn_u16(vaddq_u16(
			sa, mul255_u16(vmovl_u8(d.val[DTK_NEON_CH_A]), inv)));
		vst4_u8((uint8_t *)(dst + i), o);
	}
	if (i < count)
		blend_premul_span_alpha_scalar(dst + i, src + i, count - i, alpha);
}
#endif

static DTK_ALWAYS_INLINE void
blend_premul_span(guint32 *DTK_RESTRICT dst, const guint32 *DTK_RESTRICT src, int count,
		  guint32 alpha)
{
	if (alpha == 255u)
		blend_premul_span_255(dst, src, count);
	else
		blend_premul_span_alpha(dst, src, count, alpha);
}

gboolean dtk_paint_kernel_available(DtkPaintKernelId kernel, DtkPaintImpl impl)
{
	if (kernel < 0 || kernel >= DTK_PAINT_KERNEL_COUNT)
		return FALSE;
	switch (impl) {
	case DTK_PAINT_IMPL_SCALAR:
		return TRUE;
	case DTK_PAINT_IMPL_NEON:
#if DTK_HAVE_NEON
		return dtk_arch_cpu_has_neon();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_SVE2:
#if DTK_HAVE_SVE2
		return dtk_arch_cpu_has_sve2();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_64_SSE2:
#if DTK_HAVE_X86_64_SSE2
		return dtk_arch_cpu_has_sse2();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_64_SSSE3:
#if DTK_HAVE_X86_64_SSSE3
		return dtk_arch_cpu_has_ssse3();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_64_SSE41:
#if DTK_HAVE_X86_64_SSE41
		return dtk_arch_cpu_has_sse4_1();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_64_AVX2:
#if DTK_HAVE_X86_64_AVX2
		return dtk_arch_cpu_has_avx2();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_32:
#if DTK_HAVE_X86_32_SIMD
		return TRUE;
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_32_SSE:
#if DTK_HAVE_X86_32_SSE
		return dtk_arch_cpu_has_sse();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_32_SSE2:
#if DTK_HAVE_X86_32_SSE2
		return dtk_arch_cpu_has_sse2();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_32_SSSE3:
#if DTK_HAVE_X86_32_SSSE3
		return dtk_arch_cpu_has_ssse3();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_32_SSE41:
#if DTK_HAVE_X86_32_SSE41
		return dtk_arch_cpu_has_sse4_1();
#else
		return FALSE;
#endif
	case DTK_PAINT_IMPL_X86_32_AVX2:
#if DTK_HAVE_X86_32_AVX2
		return dtk_arch_cpu_has_avx2();
#else
		return FALSE;
#endif
	default:
		return FALSE;
	}
}

gboolean dtk_paint_kernel_run(DtkPaintKernelId kernel, DtkPaintImpl impl,
			      const DtkPaintKernelCall *call)
{
	if (!call || !dtk_paint_kernel_available(kernel, impl))
		return FALSE;
	if (impl == DTK_PAINT_IMPL_SCALAR) {
		switch (kernel) {
		case DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE:
			fill_span_opaque_scalar(call->dst, call->count, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM:
			blend_span_uniform_scalar(call->dst, call->count, call->argb,
						  call->alpha);
			return TRUE;
		case DTK_PAINT_KERNEL_GLYPH_ROW_BLIT:
			glyph_row_blit_scalar(call->dst, call->bits, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE:
			blend_glyph_row_opaque_scalar(call->dst, call->cov, call->count,
						      call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255:
			blend_premul_span_255_scalar(call->dst, call->src, call->count);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA:
			blend_premul_span_alpha_scalar(call->dst, call->src, call->count,
						       call->alpha);
			return TRUE;
		default:
			return FALSE;
		}
	}
#if DTK_HAVE_NEON
	if (impl == DTK_PAINT_IMPL_NEON) {
		switch (kernel) {
		case DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE:
			fill_span_opaque_neon(call->dst, call->count, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM:
			blend_span_uniform_neon(call->dst, call->count, call->argb,
						call->alpha);
			return TRUE;
		case DTK_PAINT_KERNEL_GLYPH_ROW_BLIT:
			glyph_row_blit_neon(call->dst, call->bits, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE:
			blend_glyph_row_opaque_neon(call->dst, call->cov, call->count,
						    call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255:
			blend_premul_span_255_neon(call->dst, call->src, call->count);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA:
			blend_premul_span_alpha_neon(call->dst, call->src, call->count,
						     call->alpha);
			return TRUE;
		default:
			return FALSE;
		}
	}
#endif
#if DTK_HAVE_SVE2
	if (impl == DTK_PAINT_IMPL_SVE2) {
		switch (kernel) {
		case DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE:
			dtk_sve2_fill_span_opaque(call->dst, call->count, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM:
			dtk_sve2_blend_span_uniform(call->dst, call->count, call->argb,
						    call->alpha);
			return TRUE;
		case DTK_PAINT_KERNEL_GLYPH_ROW_BLIT:
			dtk_sve2_glyph_row_blit(call->dst, call->bits, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE:
			dtk_sve2_blend_glyph_row_opaque(call->dst, call->cov,
							call->count, call->argb);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255:
			dtk_sve2_blend_premul_span_255(call->dst, call->src, call->count);
			return TRUE;
		case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA:
			dtk_sve2_blend_premul_span_alpha(call->dst, call->src, call->count,
							 call->alpha);
			return TRUE;
		default:
			return FALSE;
		}
	}
#endif
#if DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_SIMD
#define DTK_PAINT_X86_RUN(fnprefix) \
	switch (kernel) { \
	case DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE: \
		fnprefix##_paint_fill_span_opaque(call->dst, call->count, call->argb); \
		return TRUE; \
	case DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM: \
		fnprefix##_paint_blend_span_uniform(call->dst, call->count, call->argb, \
						    call->alpha); \
		return TRUE; \
	case DTK_PAINT_KERNEL_GLYPH_ROW_BLIT: \
		fnprefix##_paint_glyph_row_blit(call->dst, call->bits, call->argb); \
		return TRUE; \
	case DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE: \
		fnprefix##_paint_blend_glyph_row_opaque(call->dst, call->cov, \
						       call->count, call->argb); \
		return TRUE; \
	case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255: \
		fnprefix##_paint_blend_premul_span_255(call->dst, call->src, \
						      call->count); \
		return TRUE; \
	case DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA: \
		fnprefix##_paint_blend_premul_span_alpha(call->dst, call->src, \
							call->count, call->alpha); \
		return TRUE; \
	default: \
		return FALSE; \
	}
#if DTK_HAVE_X86_64_SSE2
	if (impl == DTK_PAINT_IMPL_X86_64_SSE2) {
		DTK_PAINT_X86_RUN(dtk_x86_64_sse2)
	}
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_64_SSSE3) {
		DTK_PAINT_X86_RUN(dtk_x86_64_ssse3)
	}
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PAINT_IMPL_X86_64_SSE41) {
		DTK_PAINT_X86_RUN(dtk_x86_64_sse41)
	}
#endif
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PAINT_IMPL_X86_64_AVX2) {
		DTK_PAINT_X86_RUN(dtk_x86_64_avx2)
	}
#endif
#if DTK_HAVE_X86_32_SIMD
	if (impl == DTK_PAINT_IMPL_X86_32) {
		DTK_PAINT_X86_RUN(dtk_x86_32)
	}
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PAINT_IMPL_X86_32_SSE) {
		DTK_PAINT_X86_RUN(dtk_x86_32_sse)
	}
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PAINT_IMPL_X86_32_SSE2) {
		DTK_PAINT_X86_RUN(dtk_x86_32_sse2)
	}
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PAINT_IMPL_X86_32_SSSE3) {
		DTK_PAINT_X86_RUN(dtk_x86_32_ssse3)
	}
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PAINT_IMPL_X86_32_SSE41) {
		DTK_PAINT_X86_RUN(dtk_x86_32_sse41)
	}
#endif
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PAINT_IMPL_X86_32_AVX2) {
		DTK_PAINT_X86_RUN(dtk_x86_32_avx2)
	}
#endif
#undef DTK_PAINT_X86_RUN
#endif
	return FALSE;
}

#if !DTK_HAVE_SVE2
int dtk_paint_sve2_vector_bytes(void)
{
	return 0;
}
#endif

static DTK_ALWAYS_INLINE guint32
blend_premul_pixel(guint32 d, guint32 sp, guint32 alpha)
{
	guint32 sa = mul255(sp >> 24, alpha);
	guint32 inv = 255u - sa;
	guint32 sr = mul255((sp >> 16) & 0xffu, alpha);
	guint32 sg = mul255((sp >> 8) & 0xffu, alpha);
	guint32 sb = mul255(sp & 0xffu, alpha);
	guint32 dr = (d >> 16) & 0xffu;
	guint32 dg = (d >> 8) & 0xffu;
	guint32 db = d & 0xffu;
	guint32 da = d >> 24;
	guint32 orr = sr + mul255(dr, inv);
	guint32 og = sg + mul255(dg, inv);
	guint32 ob = sb + mul255(db, inv);
	guint32 oa = sa + mul255(da, inv);
	return (oa << 24) | (orr << 16) | (og << 8) | ob;
}

static DTK_ALWAYS_INLINE guint32
span_opacity_byte(const DtkCanvasState *s, float opacity)
{
	float o = dtk_clamp_f(opacity, 0.0f, 1.0f) * s->opacity;
	if (!(o > 0.0f))
		return 0;
	if (o >= 1.0f)
		return 255;
	return (guint32)lrintf(o * 255.0f);
}

/* Compute the clipped destination rectangle in surface coordinates for a
 * canvas-local rectangle. */
static gboolean
composite_dest_rect(const DtkPaintCanvas *canvas, float x, float y, float w, float h,
		    DtkRect *out)
{
	DtkPaintSurface *surf = canvas->surface;
	const DtkCanvasState *s = &canvas->states[canvas->depth];
	float fx = x + (float)s->tx;
	float fy = y + (float)s->ty;
	DtkRect area = {
		(int)floorf(fx),
		(int)floorf(fy),
		(int)ceilf(fx + w) - (int)floorf(fx),
		(int)ceilf(fy + h) - (int)floorf(fy),
	};
	DtkRect c;
	if (!dtk_rect_intersect(&area, &s->clip, &c))
		return FALSE;
	c.x = dtk_max_int(c.x, 0);
	c.y = dtk_max_int(c.y, 0);
	c.width = dtk_min_int(c.x + c.width, surf->width) - c.x;
	c.height = dtk_min_int(c.y + c.height, surf->height) - c.y;
	if (c.width <= 0 || c.height <= 0)
		return FALSE;
	*out = c;
	return TRUE;
}

void dtk_canvas_draw_surface_scaled(DtkPaintCanvas *canvas, const DtkPaintSurface *src,
				    float dx, float dy, float dw, float dh,
				    float opacity)
{
	if (!canvas || !canvas->surface || !canvas->surface->pixels || !src ||
	    !src->pixels || src->width <= 0 || src->height <= 0 || dw <= 0.0f ||
	    dh <= 0.0f)
		return;
	DtkCanvasState *s = canvas_state(canvas);
	guint32 alpha = span_opacity_byte(s, opacity);
	if (alpha == 0)
		return;
	DtkRect c;
	if (!composite_dest_rect(canvas, dx, dy, dw, dh, &c))
		return;
	DtkPaintSurface *surf = canvas->surface;
	float fx = dx + (float)s->tx;
	float fy = dy + (float)s->ty;
	gboolean integral = (fx == floorf(fx) && fy == floorf(fy) &&
			     dw == (float)src->width && dh == (float)src->height);
	gboolean rounded = s->n_rounded > 0;

	if (dtk_min_int(src->width, 1) > 0 && integral && !rounded) {
		/* Translation-only cached layer: one tight span per row. */
		int ox = (int)fx;
		int oy = (int)fy;
		for (int py = c.y; py < c.y + c.height; py++) {
			int sy = py - oy;
			if (sy < 0 || sy >= src->height)
				continue;
			const guint32 *srow = (const guint32 *)(const void *)(src->pixels +
									     (gsize)sy * src->stride);
			guint32 *drow = (guint32 *)(void *)(surf->pixels +
							    (gsize)py * surf->stride);
			int sx0 = c.x - ox;
			guint32 *dst = drow + c.x;
			const guint32 *sp = srow + sx0;
			blend_premul_span(dst, sp, c.width, alpha);
		}
		return;
	}

	if (!rounded) {
		/* Scaled nearest-neighbour path: clip already applied.  Precompute
		 * the source column indices once per draw, gather each source row
		 * into a contiguous scratch span (transparent for clipped columns)
		 * and reuse the vectorized premultiplied span blend. */
		float scale_x = (float)src->width / dw;
		float scale_y = (float)src->height / dh;
		int *xs = g_new(int, (gsize)c.width);
		for (int i = 0; i < c.width; i++) {
			int px = c.x + i;
			int sx = (int)floorf(((float)px + 0.5f - fx) * scale_x);
			xs[i] = ((guint)sx < (guint)src->width) ? sx : -1;
		}
		guint32 *rowbuf = g_new(guint32, (gsize)c.width);
		for (int py = c.y; py < c.y + c.height; py++) {
			int sy = (int)floorf(((float)py + 0.5f - fy) * scale_y);
			if (sy < 0 || sy >= src->height)
				continue;
			const guint32 *srow = (const guint32 *)(const void *)(src->pixels +
									     (gsize)sy * src->stride);
			for (int i = 0; i < c.width; i++) {
				int sx = xs[i];
				rowbuf[i] = sx >= 0 ? srow[sx] : 0u;
			}
			guint32 *drow = (guint32 *)(void *)(surf->pixels +
							    (gsize)py * surf->stride);
			blend_premul_span(drow + c.x, rowbuf, c.width, alpha);
		}
		g_free(rowbuf);
		g_free(xs);
		return;
	}

	/* Rounded clip: evaluate analytic coverage per destination pixel. */
	float scale_x = (float)src->width / dw;
	float scale_y = (float)src->height / dh;
	for (int py = c.y; py < c.y + c.height; py++) {
		int sy = (int)floorf(((float)py + 0.5f - fy) * scale_y);
		if (sy < 0 || sy >= src->height)
			continue;
		const guint32 *srow = (const guint32 *)(const void *)(src->pixels +
								     (gsize)sy * src->stride);
		guint32 *drow = (guint32 *)(void *)(surf->pixels +
						    (gsize)py * surf->stride);
		for (int px = c.x; px < c.x + c.width; px++) {
			guint32 rc = clip_rounded_coverage(s, (float)px + 0.5f,
							   (float)py + 0.5f);
			if (rc == 0)
				continue;
			int sx = (int)floorf(((float)px + 0.5f - fx) * scale_x);
			if ((guint)sx >= (guint)src->width)
				continue;
			guint32 eff = mul255(alpha, rc);
			drow[px] = blend_premul_pixel(drow[px], srow[sx], eff);
		}
	}
}

void dtk_canvas_draw_surface_affine(DtkPaintCanvas *canvas, const DtkPaintSurface *src,
				    float dest_x, float dest_y, float dest_w, float dest_h,
				    float xx, float yx, float xy, float yy,
				    float dx, float dy, float opacity)
{
	if (!canvas || !canvas->surface || !canvas->surface->pixels || !src ||
	    !src->pixels || src->width <= 0 || src->height <= 0 || dest_w <= 0.0f ||
	    dest_h <= 0.0f)
		return;
	DtkCanvasState *s = canvas_state(canvas);
	guint32 alpha = span_opacity_byte(s, opacity);
	if (alpha == 0)
		return;
	DtkRect c;
	if (!composite_dest_rect(canvas, dest_x, dest_y, dest_w, dest_h, &c))
		return;
	DtkPaintSurface *surf = canvas->surface;
	gboolean rounded = s->n_rounded > 0;
	int tx = s->tx;
	int ty = s->ty;
	for (int py = c.y; py < c.y + c.height; py++) {
		guint32 *drow = (guint32 *)(void *)(surf->pixels +
						    (gsize)py * surf->stride);
		float ly = (float)py + 0.5f - (float)ty;
		for (int px = c.x; px < c.x + c.width; px++) {
			guint32 eff = alpha;
			if (rounded) {
				guint32 rc = clip_rounded_coverage(s, (float)px + 0.5f,
								   (float)py + 0.5f);
				if (rc == 0)
					continue;
				eff = mul255(eff, rc);
			}
			float lx = (float)px + 0.5f - (float)tx;
			float sx = xx * lx + xy * ly + dx;
			float sy = yx * lx + yy * ly + dy;
			int ix = (int)floorf(sx);
			int iy = (int)floorf(sy);
			if ((guint)ix >= (guint)src->width || (guint)iy >= (guint)src->height)
				continue;
			const guint32 *srow =
				(const guint32 *)(const void *)(src->pixels +
								(gsize)iy * src->stride);
			drow[px] = blend_premul_pixel(drow[px], srow[ix], eff);
		}
	}
}
