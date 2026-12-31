/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK DRM/KMS backend pure helpers: mode selection, checked framebuffer
 * geometry, placement/scaling math, connector names and evdev key/event
 * parsing.  Kept free of DRM fds and GDK objects so they are unit-testable
 * on hosts without a usable DRM device.
 */
#include "drm-private.h"
#include "drm-kernels.h"

#if DTK_HAVE_NEON
#include "dtk-neon.h"
#endif

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Mode parsing and selection                                          */
/* ------------------------------------------------------------------ */

static gboolean ascii_digit(char c)
{
	return c >= '0' && c <= '9';
}

gboolean dtk_drm_parse_mode_spec(const char *spec, DtkDrmModeRequest *out)
{
	if (out)
		memset(out, 0, sizeof(*out));
	if (!spec || !*spec || !out)
		return FALSE;
	const char *p = spec;
	while (*p == ' ' || *p == '\t')
		p++;
	if (!ascii_digit(*p))
		return FALSE;
	errno = 0;
	char *end = NULL;
	unsigned long w = strtoul(p, &end, 10);
	if (errno != 0 || end == p || w == 0 || w > DTK_DRM_MAX_DIMENSION)
		return FALSE;
	p = end;
	if (*p != 'x' && *p != 'X')
		return FALSE;
	p++;
	if (!ascii_digit(*p))
		return FALSE;
	errno = 0;
	unsigned long h = strtoul(p, &end, 10);
	if (errno != 0 || end == p || h == 0 || h > DTK_DRM_MAX_DIMENSION)
		return FALSE;
	p = end;
	unsigned long refresh = 0;
	if (*p == '@') {
		p++;
		if (!ascii_digit(*p))
			return FALSE;
		errno = 0;
		refresh = strtoul(p, &end, 10);
		if (errno != 0 || end == p || refresh == 0 || refresh > 1000)
			return FALSE;
		p = end;
	}
	while (*p == ' ' || *p == '\t')
		p++;
	if (*p != '\0')
		return FALSE;
	out->width = (uint32_t)w;
	out->height = (uint32_t)h;
	out->refresh = (uint32_t)refresh;
	return TRUE;
}

uint32_t dtk_drm_mode_vrefresh(uint32_t clock_khz, uint32_t htotal, uint32_t vtotal)
{
	if (clock_khz == 0 || htotal == 0 || vtotal == 0)
		return 0;
	if ((uint64_t)htotal > UINT64_MAX / (uint64_t)vtotal)
		return 0;
	uint64_t denom = (uint64_t)htotal * (uint64_t)vtotal;
	if (denom == 0)
		return 0;
	uint64_t refresh = ((uint64_t)clock_khz * 1000u) / denom;
	if (refresh > UINT32_MAX)
		return 0;
	return (uint32_t)refresh;
}

static gboolean mode_candidate_valid(const DtkDrmModeCandidate *m)
{
	return m && m->width > 0 && m->height > 0 &&
	       m->width <= DTK_DRM_MAX_DIMENSION && m->height <= DTK_DRM_MAX_DIMENSION;
}

int dtk_drm_choose_mode(const DtkDrmModeCandidate *modes, guint n_modes,
			const DtkDrmModeRequest *request)
{
	if (!modes || n_modes == 0 || n_modes > (guint)INT_MAX)
		return -1;
	if (request && request->width > 0 && request->height > 0) {
		int best = -1;
		int best_score = -1;
		for (guint i = 0; i < n_modes; i++) {
			const DtkDrmModeCandidate *m = &modes[i];
			if (!mode_candidate_valid(m))
				continue;
			if (m->width != request->width || m->height != request->height)
				continue;
			if (request->refresh > 0 && m->refresh != request->refresh)
				continue;
			int score = (m->preferred ? 2 : 0) + (m->current ? 1 : 0);
			if (score > best_score) {
				best_score = score;
				best = (int)i;
			}
		}
		return best;
	}
	for (guint i = 0; i < n_modes; i++)
		if (mode_candidate_valid(&modes[i]) && modes[i].preferred)
			return (int)i;
	for (guint i = 0; i < n_modes; i++)
		if (mode_candidate_valid(&modes[i]) && modes[i].current)
			return (int)i;
	for (guint i = 0; i < n_modes; i++)
		if (mode_candidate_valid(&modes[i]))
			return (int)i;
	return -1;
}

/* ------------------------------------------------------------------ */
/* Output scale / DPI resolution                                       */
/* ------------------------------------------------------------------ */

static double clamp_double(double v, double lo, double hi)
{
	if (v < lo)
		return lo;
	if (v > hi)
		return hi;
	return v;
}

static double dpi_from_mm(int width, int height, int mm_width, int mm_height)
{
	if (width <= 0 || height <= 0)
		return 0.0;
	if (mm_width > 0 && mm_height > 0)
		return hypot((double)width, (double)height) * 25.4 /
		       hypot((double)mm_width, (double)mm_height);
	if (mm_width > 0)
		return (double)width * 25.4 / (double)mm_width;
	if (mm_height > 0)
		return (double)height * 25.4 / (double)mm_height;
	return 0.0;
}

double dtk_drm_dpi_from_edid(const guint8 *buf, size_t len, int width, int height)
{
	if (!buf || len < 128)
		return 0.0;
	static const guint8 header[8] = { 0x00, 0xff, 0xff, 0xff,
					  0xff, 0xff, 0xff, 0x00 };
	if (memcmp(buf, header, sizeof(header)) != 0)
		return 0.0;
	int width_cm = buf[21];
	int height_cm = buf[22];
	if (width_cm <= 0 || height_cm <= 0)
		return 0.0;
	return dpi_from_mm(width, height, width_cm * 10, height_cm * 10);
}

static gboolean parse_env_double(const char *text, double *out)
{
	if (!text || !*text || !out)
		return FALSE;
	const char *p = text;
	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
		p++;
	if (*p == '\0')
		return FALSE;
	errno = 0;
	char *end = NULL;
	double v = strtod(p, &end);
	if (errno != 0 || end == p || !isfinite(v))
		return FALSE;
	while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r')
		end++;
	if (*end != '\0')
		return FALSE;
	*out = v;
	return TRUE;
}

/*
 * Automatic scale detection uses EDID DPI only.  DTK_DRM_SCALE and
 * DTK_DRM_DPI are explicit caller overrides and take precedence; without a
 * usable EDID DPI the fallback is scale 1.0.
 */
DtkDrmScaleResult dtk_drm_resolve_scale(double edid_dpi, const char *scale_env,
					const char *dpi_env)
{
	DtkDrmScaleResult r;
	memset(&r, 0, sizeof(r));
	r.scale = 1.0;
	r.source = DTK_DRM_SCALE_SOURCE_DEFAULT;
	double v = 0.0;
	if (scale_env && *scale_env) {
		if (parse_env_double(scale_env, &v) && v >= 0.4 && v <= 4.0) {
			r.scale = v;
			r.source = DTK_DRM_SCALE_SOURCE_ENV_SCALE;
			return r;
		}
		r.scale_env_invalid = TRUE;
	}
	if (dpi_env && *dpi_env) {
		if (parse_env_double(dpi_env, &v) && v > 0.0) {
			r.scale = clamp_double(v / 160.0, 0.5, 4.0);
			r.source = DTK_DRM_SCALE_SOURCE_ENV_DPI;
			return r;
		}
		r.dpi_env_invalid = TRUE;
	}
	if (isfinite(edid_dpi) && edid_dpi >= 80.0 && edid_dpi <= 1200.0) {
		r.scale = clamp_double(edid_dpi / 160.0, 1.0, 3.0);
		r.source = DTK_DRM_SCALE_SOURCE_EDID;
	}
	return r;
}

void dtk_drm_logical_size(uint32_t display_w, uint32_t display_h, double scale,
			  int *out_w, int *out_h)
{
	if (!(scale > 0.0) || !isfinite(scale))
		scale = 1.0;
	double lw = (double)display_w / scale;
	double lh = (double)display_h / scale;
	long rw = lround(lw);
	long rh = lround(lh);
	if (rw < 1)
		rw = 1;
	if (rh < 1)
		rh = 1;
	if (rw > INT_MAX)
		rw = INT_MAX;
	if (rh > INT_MAX)
		rh = INT_MAX;
	if (out_w)
		*out_w = (int)rw;
	if (out_h)
		*out_h = (int)rh;
}

DtkDrmScaleFilter dtk_drm_default_scale_filter(double scale)
{
	if (!isfinite(scale) || scale <= 0.0)
		return DTK_DRM_SCALE_FILTER_NEAREST;
	double rounded = round(scale);
	/* Fractional scaling needs interpolation to avoid uneven nearest-neighbour
	 * pixel duplication (aliasing); integer scales stay pixel-exact. */
	if (fabs(scale - rounded) > 1e-6 && scale > 1.0)
		return DTK_DRM_SCALE_FILTER_BILINEAR;
	return DTK_DRM_SCALE_FILTER_NEAREST;
}

gboolean dtk_drm_parse_scale_filter(const char *spec, DtkDrmScaleFilter *out)
{
	if (!out)
		return FALSE;
	if (!spec || !*spec) {
		/* Compatibility default for direct callers; the DRM backend uses
		 * dtk_drm_default_scale_filter() so fractional scales get the
		 * optimized bilinear path. */
		*out = DTK_DRM_SCALE_FILTER_NEAREST;
		return TRUE;
	}
	if (g_ascii_strcasecmp(spec, "nearest") == 0) {
		*out = DTK_DRM_SCALE_FILTER_NEAREST;
		return TRUE;
	}
	if (g_ascii_strcasecmp(spec, "bilinear") == 0) {
		*out = DTK_DRM_SCALE_FILTER_BILINEAR;
		return TRUE;
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Checked framebuffer geometry and placement                          */
/* ------------------------------------------------------------------ */

gboolean dtk_drm_validate_fb_geometry(uint32_t width, uint32_t height, uint32_t pitch,
				      uint64_t size, uint32_t bpp)
{
	if (width == 0 || height == 0 || width > DTK_DRM_MAX_DIMENSION ||
	    height > DTK_DRM_MAX_DIMENSION)
		return FALSE;
	if (bpp == 0 || bpp > 64 || (bpp % 8) != 0)
		return FALSE;
	uint64_t bytes_per_pixel = bpp / 8u;
	if ((uint64_t)width > UINT64_MAX / bytes_per_pixel)
		return FALSE;
	uint64_t min_pitch = (uint64_t)width * bytes_per_pixel;
	if ((uint64_t)pitch < min_pitch)
		return FALSE;
	if ((uint64_t)pitch > UINT64_MAX / (uint64_t)height)
		return FALSE;
	uint64_t required = (uint64_t)pitch * (uint64_t)height;
	if (required > SIZE_MAX || size > SIZE_MAX || size < required)
		return FALSE;
	return TRUE;
}

static inline uint32_t load_pixel32(const guint8 *p)
{
	uint32_t v;
	memcpy(&v, p, sizeof(v));
	return v;
}

static inline void store_pixel32(guint8 *p, uint32_t v)
{
	memcpy(p, &v, sizeof(v));
}

/* Exact round(x/255) for two 16-bit lanes packed in a 32-bit word. */
static inline uint32_t div255_pair(uint32_t x)
{
	uint32_t y = x + 0x00800080u;
	y += (y >> 8) & 0x00ff00ffu;
	return (y >> 8) & 0x00ff00ffu;
}

/* 8-bit-weight blend of two packed XRGB/ARGB pixels (bit-exact scalar and
 * NEON paths).  Weight 0 returns a, 255 returns b. */
static inline uint32_t lerp_pixel32_8(uint32_t a, uint32_t b, uint32_t w)
{
	uint32_t inv = 255u - w;
	uint32_t rb = ((a & 0x00ff00ffu) * inv + (b & 0x00ff00ffu) * w);
	uint32_t ag = (((a >> 8) & 0x00ff00ffu) * inv +
		       ((b >> 8) & 0x00ff00ffu) * w);
	return div255_pair(rb) | (div255_pair(ag) << 8);
}

#if DTK_HAVE_NEON
typedef struct {
	int base_x;
	uint8x16_t idx;
} NearestGroup;

static void blit_nearest_neon(guint8 *dst, uint32_t dst_pitch, const DtkPaintSurface *src,
			      int x, int y, int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	int64_t xstep = ((int64_t)sw * 65536 + w - 1) / w;
	int64_t ystart = ((int64_t)sh * 32768 + h - 1) / h;
	int64_t ystep = ((int64_t)sh * 65536 + h - 1) / h;
	int *xs = g_new(int, (gsize)(w > 0 ? w : 1));
	{
		int64_t tx = ((int64_t)sw * 32768 + w - 1) / w;
		for (int xx = 0; xx < w; xx++, tx += xstep) {
			int sx = (int)(tx >> 16);
			if (sx >= sw)
				sx = sw - 1;
			if (sx < 0)
				sx = 0;
			xs[xx] = sx;
		}
	}
	int n_groups = w / 4;
	NearestGroup *ngroups = g_new0(NearestGroup, (gsize)(n_groups > 0 ? n_groups : 1));
	for (int gidx = 0; gidx < n_groups; gidx++) {
		int xx = gidx * 4;
		int base_x = xs[xx];
		NearestGroup *g = &ngroups[gidx];
		g->base_x = -1;
		if (base_x + 4 > sw)
			continue;
		guint8 idx[16];
		gboolean ok = TRUE;
		for (int i = 0; i < 4; i++) {
			int rel = xs[xx + i] - base_x;
			if (rel < 0 || rel > 3) {
				ok = FALSE;
				break;
			}
			for (int c = 0; c < 4; c++)
				idx[i * 4 + c] = (guint8)(rel * 4 + c);
		}
		if (!ok)
			continue;
		g->base_x = base_x;
		g->idx = vld1q_u8(idx);
	}
	int64_t ty = ystart;
	for (int yy = 0; yy < h; yy++, ty += ystep) {
		int sy = (int)(ty >> 16);
		if (sy >= sh)
			sy = sh - 1;
		if (sy < 0)
			sy = 0;
		guint8 *drow = dst + (size_t)(y + yy) * dst_pitch + (size_t)x * 4u;
		const guint8 *srow = src->pixels + (size_t)sy * (size_t)src->stride;
		int xx = 0;
		for (int gidx = 0; gidx < n_groups; gidx++) {
			const NearestGroup *g = &ngroups[gidx];
			int gx = gidx * 4;
			if (g->base_x < 0) {
				for (int i = 0; i < 4; i++) {
					uint32_t p = load_pixel32(srow + (size_t)xs[gx + i] * 4u);
					store_pixel32(drow + (size_t)(gx + i) * 4u, p);
				}
				continue;
			}
			uint8x16_t srcv = vld1q_u8(srow + (size_t)g->base_x * 4u);
			uint8x16_t o = dtk_neon_tbl1q_u8(srcv, g->idx);
			vst1q_u8(drow + (size_t)gx * 4u, o);
		}
		xx = n_groups * 4;
		for (; xx < w; xx++) {
			uint32_t p = load_pixel32(srow + (size_t)xs[xx] * 4u);
			store_pixel32(drow + (size_t)xx * 4u, p);
		}
	}
	g_free(ngroups);
	g_free(xs);
}

static inline uint8x16_t blend_pixels4_neon(uint8x16_t a, uint8x16_t b, uint8x16_t wv,
					    uint8x16_t invv)
{
	uint16x8_t lo = vaddq_u16(vmull_u8(vget_low_u8(a), vget_low_u8(invv)),
				  vmull_u8(vget_low_u8(b), vget_low_u8(wv)));
	uint16x8_t hi = vaddq_u16(vmull_u8(vget_high_u8(a), vget_high_u8(invv)),
				  vmull_u8(vget_high_u8(b), vget_high_u8(wv)));
	uint16x8_t round = vdupq_n_u16(128);
	lo = vaddq_u16(lo, round);
	hi = vaddq_u16(hi, round);
	lo = vaddq_u16(lo, vshrq_n_u16(lo, 8));
	hi = vaddq_u16(hi, vshrq_n_u16(hi, 8));
	return vcombine_u8(vshrn_n_u16(lo, 8), vshrn_n_u16(hi, 8));
}

typedef struct {
	int base_x;
	uint8x16_t idx;
	uint8x16_t wv;
} BilinearHGroup;

static void blit_bilinear_neon(guint8 *dst, uint32_t dst_pitch,
				const DtkPaintSurface *src, int x, int y, int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
		return;
	int *xs = g_new(int, (gsize)w);
	guint8 *wx = g_new(guint8, (gsize)w);
	int64_t tx = ((int64_t)sw * 32768) / w - 32768;
	int64_t xstep = ((int64_t)sw * 65536) / w;
	for (int xx = 0; xx < w; xx++, tx += xstep) {
		if (tx <= 0) {
			xs[xx] = 0;
			wx[xx] = 0;
		} else {
			int64_t ix = tx >> 16;
			if (ix >= (int64_t)(sw - 1)) {
				xs[xx] = sw - 1;
				wx[xx] = 0;
			} else {
				xs[xx] = (int)ix;
				uint32_t f = (uint32_t)(tx & 0xffffu);
				wx[xx] = (guint8)((f * 255u + 32768u) >> 16);
			}
		}
	}
	int n_groups = w / 4;
	BilinearHGroup *hgroups = g_new0(BilinearHGroup, (gsize)(n_groups > 0 ? n_groups : 1));
	for (int gidx = 0; gidx < n_groups; gidx++) {
		int xx = gidx * 4;
		int base_x = xs[xx];
		BilinearHGroup *g = &hgroups[gidx];
		g->base_x = -1;
		if (base_x + 4 > sw)
			continue;
		if (xs[xx + 3] - base_x > 2)
			continue;
		if (xs[xx + 1] < base_x || xs[xx + 2] < base_x)
			continue;
		guint8 idx[16];
		guint8 wv[16];
		gboolean ok = TRUE;
		for (int i = 0; i < 4; i++) {
			int rel = xs[xx + i] - base_x;
			if (rel < 0 || rel > 2) {
				ok = FALSE;
				break;
			}
			for (int c = 0; c < 4; c++)
				idx[i * 4 + c] = (guint8)(rel * 4 + c);
			for (int c = 0; c < 4; c++)
				wv[i * 4 + c] = wx[xx + i];
		}
		if (!ok)
			continue;
		g->base_x = base_x;
		g->idx = vld1q_u8(idx);
		g->wv = vld1q_u8(wv);
	}
	guint32 *hrow_mem = g_new(guint32, (gsize)w * 2u);
	guint32 *hrow[2] = { hrow_mem, hrow_mem + w };
	int cached_sy[2] = { -1, -1 };
	int64_t ty = ((int64_t)sh * 32768) / h - 32768;
	int64_t ystep = ((int64_t)sh * 65536) / h;
	for (int yy = 0; yy < h; yy++, ty += ystep) {
		int sy0;
		guint8 wy;
		if (ty <= 0) {
			sy0 = 0;
			wy = 0;
		} else {
			int64_t iy = ty >> 16;
			if (iy >= (int64_t)(sh - 1)) {
				sy0 = sh - 1;
				wy = 0;
			} else {
				sy0 = (int)iy;
				uint32_t f = (uint32_t)(ty & 0xffffu);
				wy = (guint8)((f * 255u + 32768u) >> 16);
			}
		}
		int sy1 = sy0 < sh - 1 ? sy0 + 1 : sy0;
		for (int k = 0; k < 2; k++) {
			int need = k == 0 ? sy0 : sy1;
			if (cached_sy[k] == need)
				continue;
			const guint32 *srow = (const guint32 *)(const void *)(
				src->pixels + (size_t)need * (size_t)src->stride);
			guint32 *out = hrow[k];
			int xx = 0;
			uint8x16_t four = vdupq_n_u8(4);
			uint8x16_t max255 = vdupq_n_u8(255);
			for (int gidx = 0; gidx < n_groups; gidx++) {
				xx = gidx * 4;
				const BilinearHGroup *g = &hgroups[gidx];
				if (g->base_x < 0) {
					for (int i = 0; i < 4; i++, xx++) {
						int sxi = xs[xx];
						uint32_t wv = wx[xx];
						uint32_t p0 = srow[sxi];
						out[xx] = wv == 0 ? p0 :
								lerp_pixel32_8(p0, srow[sxi + 1], wv);
					}
					xx = gidx * 4 + 4;
					continue;
				}
				uint8x16_t srcv = vld1q_u8(
					(const guint8 *)(const void *)(srow + g->base_x));
				uint8x16_t p0 = dtk_neon_tbl1q_u8(srcv, g->idx);
				uint8x16_t p1 = dtk_neon_tbl1q_u8(srcv, vaddq_u8(g->idx, four));
				uint8x16_t invv = vsubq_u8(max255, g->wv);
				uint8x16_t o = blend_pixels4_neon(p0, p1, g->wv, invv);
				vst1q_u8((guint8 *)(void *)(out + xx), o);
			}
			for (; xx < w; xx++) {
				int sxi = xs[xx];
				uint32_t wv = wx[xx];
				uint32_t p0 = srow[sxi];
				out[xx] = wv == 0 ? p0 :
						    lerp_pixel32_8(p0, srow[sxi + 1], wv);
			}
			cached_sy[k] = need;
		}
		guint8 *drow = dst + (size_t)(y + yy) * dst_pitch + (size_t)x * 4u;
		const guint32 *r0 = hrow[0];
		if (wy == 0) {
			memcpy(drow, r0, (size_t)w * sizeof(guint32));
		} else {
			const guint32 *r1 = hrow[1];
			int xx = 0;
			uint8x16_t wv = vdupq_n_u8(wy);
			uint8x16_t invv = vdupq_n_u8((guint8)(255 - wy));
			for (; xx + 3 < w; xx += 4) {
				uint8x16_t a = vld1q_u8((const guint8 *)(const void *)(r0 + xx));
				uint8x16_t b = vld1q_u8((const guint8 *)(const void *)(r1 + xx));
				uint8x16_t o = blend_pixels4_neon(a, b, wv, invv);
				vst1q_u8(drow + (size_t)xx * 4u, o);
			}
			for (; xx < w; xx++) {
				uint32_t p = lerp_pixel32_8(r0[xx], r1[xx], wy);
				memcpy(drow + (size_t)xx * 4u, &p, 4);
			}
		}
	}
	g_free(hgroups);
	g_free(hrow_mem);
	g_free(wx);
	g_free(xs);
}
#endif /* DTK_HAVE_NEON */

static void blit_nearest_scalar(guint8 *dst, uint32_t dst_pitch,
				const DtkPaintSurface *src, int x, int y, int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	int64_t xstep = ((int64_t)sw * 65536 + w - 1) / w;
	int64_t ystart = ((int64_t)sh * 32768 + h - 1) / h;
	int64_t ystep = ((int64_t)sh * 65536 + h - 1) / h;
	int64_t ty = ystart;
	for (int yy = 0; yy < h; yy++, ty += ystep) {
		int sy = (int)(ty >> 16);
		if (sy >= sh)
			sy = sh - 1;
		if (sy < 0)
			sy = 0;
		guint8 *drow = dst + (size_t)(y + yy) * dst_pitch + (size_t)x * 4u;
		const guint8 *srow = src->pixels + (size_t)sy * (size_t)src->stride;
		int64_t tx = ((int64_t)sw * 32768 + w - 1) / w;
		for (int xx = 0; xx < w; xx++, tx += xstep) {
			int sx = (int)(tx >> 16);
			if (sx >= sw)
				sx = sw - 1;
			if (sx < 0)
				sx = 0;
			store_pixel32(drow + (size_t)xx * 4u,
				      load_pixel32(srow + (size_t)sx * 4u));
		}
	}
}

static void blit_bilinear_scalar(guint8 *dst, uint32_t dst_pitch,
				 const DtkPaintSurface *src, int x, int y, int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
		return;
	int *xs = g_new(int, (gsize)w);
	guint8 *wx = g_new(guint8, (gsize)w);
	int64_t tx = ((int64_t)sw * 32768) / w - 32768;
	int64_t xstep = ((int64_t)sw * 65536) / w;
	for (int xx = 0; xx < w; xx++, tx += xstep) {
		if (tx <= 0) {
			xs[xx] = 0;
			wx[xx] = 0;
		} else {
			int64_t ix = tx >> 16;
			if (ix >= (int64_t)(sw - 1)) {
				xs[xx] = sw - 1;
				wx[xx] = 0;
			} else {
				xs[xx] = (int)ix;
				uint32_t f = (uint32_t)(tx & 0xffffu);
				wx[xx] = (guint8)((f * 255u + 32768u) >> 16);
			}
		}
	}
	guint32 *hrow_mem = g_new(guint32, (gsize)w * 2u);
	guint32 *hrow[2] = { hrow_mem, hrow_mem + w };
	int cached_sy[2] = { -1, -1 };
	int64_t ty = ((int64_t)sh * 32768) / h - 32768;
	int64_t ystep = ((int64_t)sh * 65536) / h;
	for (int yy = 0; yy < h; yy++, ty += ystep) {
		int sy0;
		guint8 wy;
		if (ty <= 0) {
			sy0 = 0;
			wy = 0;
		} else {
			int64_t iy = ty >> 16;
			if (iy >= (int64_t)(sh - 1)) {
				sy0 = sh - 1;
				wy = 0;
			} else {
				sy0 = (int)iy;
				uint32_t f = (uint32_t)(ty & 0xffffu);
				wy = (guint8)((f * 255u + 32768u) >> 16);
			}
		}
		int sy1 = sy0 < sh - 1 ? sy0 + 1 : sy0;
		for (int k = 0; k < 2; k++) {
			int need = k == 0 ? sy0 : sy1;
			if (cached_sy[k] == need)
				continue;
			const guint32 *srow = (const guint32 *)(const void *)(
				src->pixels + (size_t)need * (size_t)src->stride);
			guint32 *out = hrow[k];
			for (int xx = 0; xx < w; xx++) {
				int sxi = xs[xx];
				uint32_t wv = wx[xx];
				uint32_t p0 = srow[sxi];
				out[xx] = wv == 0 ? p0 :
						    lerp_pixel32_8(p0, srow[sxi + 1], wv);
			}
			cached_sy[k] = need;
		}
		guint32 *drow = (guint32 *)(void *)(dst + (size_t)(y + yy) * dst_pitch +
						    (size_t)x * 4u);
		const guint32 *r0 = hrow[0];
		if (wy == 0) {
			memcpy(drow, r0, (size_t)w * sizeof(guint32));
		} else {
			const guint32 *r1 = hrow[1];
			for (int xx = 0; xx < w; xx++)
				drow[xx] = lerp_pixel32_8(r0[xx], r1[xx], wy);
		}
	}
	g_free(hrow_mem);
	g_free(wx);
	g_free(xs);
}

/* ---- runtime dispatch (GNU ifunc on AArch64/x86_64 ifunc builds) ---- */
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
#if DTK_HAVE_NEON
static gboolean dtk_drm_use_sve2_kernel(DtkDrmBlitKernelId kernel)
{
#if DTK_HAVE_SVE2
	if (!dtk_arch_cpu_has_sve2())
		return FALSE;
	/* Measured at VL=128 (Cortex-A520/A720): the baseline NEON kernels are
	 * at or faster than SVE2 for nearest (SVE table lookup parity/slight
	 * loss) and clearly faster for bilinear (SVE2 narrowing/unpacking
	 * overhead).  Both SVE2 kernels remain compiled/parity-tested and are
	 * selected automatically when the runtime SVE vector is wider than the
	 * 128-bit NEON baseline. */
	switch (kernel) {
	case DTK_DRM_BLIT_KERNEL_NEAREST:
	case DTK_DRM_BLIT_KERNEL_BILINEAR:
		return dtk_arch_cpu_sve_vector_bytes() > 16;
	default:
		return FALSE;
	}
#else
	(void)kernel;
	return FALSE;
#endif
}
#endif

static DtkDrmBlitImpl dtk_drm_resolved_impls[DTK_DRM_BLIT_KERNEL_COUNT];

static DtkDrmBlitImpl dtk_choose_drm_blit_impl(DtkDrmBlitKernelId kernel)
{
#if DTK_HAVE_NEON
	if (dtk_drm_use_sve2_kernel(kernel))
		return DTK_DRM_BLIT_IMPL_SVE2;
	if (dtk_arch_cpu_has_neon())
		return DTK_DRM_BLIT_IMPL_NEON;
	return DTK_DRM_BLIT_IMPL_SCALAR;
#elif DTK_HAVE_X86_64_SSE2
	(void)kernel;
#if DTK_HAVE_X86_64_AVX2
	if (dtk_arch_cpu_has_avx2())
		return DTK_DRM_BLIT_IMPL_X86_64_AVX2;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (dtk_arch_cpu_has_sse4_1())
		return DTK_DRM_BLIT_IMPL_X86_64_SSE41;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (dtk_arch_cpu_has_ssse3())
		return DTK_DRM_BLIT_IMPL_X86_64_SSSE3;
#endif
	return dtk_arch_cpu_has_sse2() ? DTK_DRM_BLIT_IMPL_X86_64_SSE2 :
					 DTK_DRM_BLIT_IMPL_SCALAR;
#elif DTK_HAVE_X86_32_IFUNC
	(void)kernel;
#if DTK_HAVE_X86_32_AVX2
	if (dtk_arch_cpu_has_avx2())
		return DTK_DRM_BLIT_IMPL_X86_32_AVX2;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (dtk_arch_cpu_has_sse4_1())
		return DTK_DRM_BLIT_IMPL_X86_32_SSE41;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (dtk_arch_cpu_has_ssse3())
		return DTK_DRM_BLIT_IMPL_X86_32_SSSE3;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (dtk_arch_cpu_has_sse2())
		return DTK_DRM_BLIT_IMPL_X86_32_SSE2;
#endif
#if DTK_HAVE_X86_32_SSE
	if (dtk_arch_cpu_has_sse())
		return DTK_DRM_BLIT_IMPL_X86_32_SSE;
#endif
	return DTK_DRM_BLIT_IMPL_X86_32;
#endif
}

static void (*resolve_blit_nearest(void))(guint8 *, uint32_t, const DtkPaintSurface *,
					   int, int, int, int)
{
	DtkDrmBlitImpl impl = dtk_choose_drm_blit_impl(DTK_DRM_BLIT_KERNEL_NEAREST);
	dtk_drm_resolved_impls[DTK_DRM_BLIT_KERNEL_NEAREST] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_DRM_BLIT_IMPL_SVE2)
		return dtk_sve2_drm_blit_nearest;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_DRM_BLIT_IMPL_NEON)
		return blit_nearest_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_drm_nearest;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_drm_nearest;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_drm_nearest;
#endif
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_drm_nearest;

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_drm_nearest;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_drm_nearest;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_drm_nearest;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_drm_nearest;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_drm_nearest;
#endif
	if (impl == DTK_DRM_BLIT_IMPL_X86_32)
		return dtk_x86_32_drm_nearest;
#endif

	return blit_nearest_scalar;
}

static void blit_nearest_dispatch(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h)
	DTK_ARCH_IFUNC(resolve_blit_nearest);

static void (*resolve_blit_bilinear(void))(guint8 *, uint32_t, const DtkPaintSurface *,
					    int, int, int, int)
{
	DtkDrmBlitImpl impl = dtk_choose_drm_blit_impl(DTK_DRM_BLIT_KERNEL_BILINEAR);
	dtk_drm_resolved_impls[DTK_DRM_BLIT_KERNEL_BILINEAR] = impl;
#if DTK_HAVE_SVE2
	if (impl == DTK_DRM_BLIT_IMPL_SVE2)
		return dtk_sve2_drm_blit_bilinear;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_DRM_BLIT_IMPL_NEON)
		return blit_bilinear_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_AVX2)
		return dtk_x86_64_avx2_drm_bilinear;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE41)
		return dtk_x86_64_sse41_drm_bilinear;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSSE3)
		return dtk_x86_64_ssse3_drm_bilinear;
#endif
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE2)
		return dtk_x86_64_sse2_drm_bilinear;

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_AVX2)
		return dtk_x86_32_avx2_drm_bilinear;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE41)
		return dtk_x86_32_sse41_drm_bilinear;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSSE3)
		return dtk_x86_32_ssse3_drm_bilinear;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE2)
		return dtk_x86_32_sse2_drm_bilinear;
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE)
		return dtk_x86_32_sse_drm_bilinear;
#endif
	if (impl == DTK_DRM_BLIT_IMPL_X86_32)
		return dtk_x86_32_drm_bilinear;
#endif

	return blit_bilinear_scalar;
}

static void blit_bilinear_dispatch(guint8 *dst, uint32_t dst_pitch,
				   const DtkPaintSurface *src, int x, int y, int w, int h)
	DTK_ARCH_IFUNC(resolve_blit_bilinear);
#elif DTK_HAVE_X86_64_SSE2
static void blit_nearest_dispatch(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h)
{
	dtk_x86_64_sse2_drm_nearest(dst, dst_pitch, src, x, y, w, h);
}

static void blit_bilinear_dispatch(guint8 *dst, uint32_t dst_pitch,
				   const DtkPaintSurface *src, int x, int y, int w, int h)
{
	dtk_x86_64_sse2_drm_bilinear(dst, dst_pitch, src, x, y, w, h);
}
#elif DTK_HAVE_X86_32_SIMD
static void blit_nearest_dispatch(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h)
{
	dtk_x86_32_drm_nearest(dst, dst_pitch, src, x, y, w, h);
}

static void blit_bilinear_dispatch(guint8 *dst, uint32_t dst_pitch,
				   const DtkPaintSurface *src, int x, int y, int w, int h)
{
	dtk_x86_32_drm_bilinear(dst, dst_pitch, src, x, y, w, h);
}
#elif DTK_HAVE_NEON
static void blit_nearest_dispatch(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h)
{
	blit_nearest_neon(dst, dst_pitch, src, x, y, w, h);
}

static void blit_bilinear_dispatch(guint8 *dst, uint32_t dst_pitch,
				   const DtkPaintSurface *src, int x, int y, int w, int h)
{
	blit_bilinear_neon(dst, dst_pitch, src, x, y, w, h);
}
#else
static void blit_nearest_dispatch(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h)
{
	blit_nearest_scalar(dst, dst_pitch, src, x, y, w, h);
}

static void blit_bilinear_dispatch(guint8 *dst, uint32_t dst_pitch,
				   const DtkPaintSurface *src, int x, int y, int w, int h)
{
	blit_bilinear_scalar(dst, dst_pitch, src, x, y, w, h);
}
#endif

gboolean dtk_drm_blit_surface_filtered_impl(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
					     uint32_t dst_pitch, uint64_t dst_size,
					     const DtkPaintSurface *src,
					     DtkDrmScaleFilter filter, DtkDrmBlitImpl impl)
{
	if (!dst || !src || !src->pixels)
		return FALSE;
	if (src->width <= 0 || src->height <= 0 ||
	    src->width > (int)DTK_DRM_MAX_DIMENSION ||
	    src->height > (int)DTK_DRM_MAX_DIMENSION)
		return FALSE;
	if (src->stride < src->width * 4)
		return FALSE;
	if (!dtk_drm_validate_fb_geometry(dst_w, dst_h, dst_pitch, dst_size, 32))
		return FALSE;
	if ((uint32_t)src->width == dst_w && (uint32_t)src->height == dst_h) {
		size_t row = (size_t)dst_w * 4u;
		for (uint32_t yy = 0; yy < dst_h; yy++)
			memcpy(dst + (size_t)yy * dst_pitch,
			       src->pixels + (size_t)yy * (size_t)src->stride, row);
		return TRUE;
	}
	int x = 0, y = 0, w = 0, h = 0;
	if (!dtk_drm_fit_rect(src->width, src->height, (int)dst_w, (int)dst_h, &x, &y,
			      &w, &h))
		return FALSE;
	if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > (int)dst_w ||
	    y + h > (int)dst_h)
		return FALSE;
	if (x != 0 || y != 0 || w != (int)dst_w || h != (int)dst_h)
		memset(dst, 0, (size_t)dst_size);
	gboolean bilinear = filter == DTK_DRM_SCALE_FILTER_BILINEAR;
	if (impl == DTK_DRM_BLIT_IMPL_AUTO) {
		if (bilinear)
			blit_bilinear_dispatch(dst, dst_pitch, src, x, y, w, h);
		else
			blit_nearest_dispatch(dst, dst_pitch, src, x, y, w, h);
		return TRUE;
	}
	if (impl == DTK_DRM_BLIT_IMPL_SCALAR) {
		if (bilinear)
			blit_bilinear_scalar(dst, dst_pitch, src, x, y, w, h);
		else
			blit_nearest_scalar(dst, dst_pitch, src, x, y, w, h);
		return TRUE;
	}
#if DTK_HAVE_NEON
	if (impl == DTK_DRM_BLIT_IMPL_NEON) {
		if (bilinear)
			blit_bilinear_neon(dst, dst_pitch, src, x, y, w, h);
		else
			blit_nearest_neon(dst, dst_pitch, src, x, y, w, h);
		return TRUE;
	}
#endif
#if DTK_HAVE_SVE2
	if (impl == DTK_DRM_BLIT_IMPL_SVE2) {
		if (bilinear)
			dtk_sve2_drm_blit_bilinear(dst, dst_pitch, src, x, y, w, h);
		else
			dtk_sve2_drm_blit_nearest(dst, dst_pitch, src, x, y, w, h);
		return TRUE;
	}
#endif
#if DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_SIMD
#define DTK_DRM_X86_BLIT(fnprefix) \
	do { \
		if (bilinear) \
			fnprefix##_drm_bilinear(dst, dst_pitch, src, x, y, w, h); \
		else \
			fnprefix##_drm_nearest(dst, dst_pitch, src, x, y, w, h); \
		return TRUE; \
	} while (0)
#if DTK_HAVE_X86_64_SSE2
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE2) { DTK_DRM_X86_BLIT(dtk_x86_64_sse2); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSSE3) { DTK_DRM_X86_BLIT(dtk_x86_64_ssse3); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE41) { DTK_DRM_X86_BLIT(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_AVX2) { DTK_DRM_X86_BLIT(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_32_SIMD
	if (impl == DTK_DRM_BLIT_IMPL_X86_32) { DTK_DRM_X86_BLIT(dtk_x86_32); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE) { DTK_DRM_X86_BLIT(dtk_x86_32_sse); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE2) { DTK_DRM_X86_BLIT(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSSE3) { DTK_DRM_X86_BLIT(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE41) { DTK_DRM_X86_BLIT(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_AVX2) { DTK_DRM_X86_BLIT(dtk_x86_32_avx2); }
#endif
#undef DTK_DRM_X86_BLIT
#endif
	return FALSE;
}

gboolean dtk_drm_blit_surface_filtered_scalar(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
					      uint32_t dst_pitch, uint64_t dst_size,
					      const DtkPaintSurface *src,
					      DtkDrmScaleFilter filter)
{
	return dtk_drm_blit_surface_filtered_impl(dst, dst_w, dst_h, dst_pitch, dst_size,
						  src, filter, DTK_DRM_BLIT_IMPL_SCALAR);
}

gboolean dtk_drm_blit_surface_filtered(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
				       uint32_t dst_pitch, uint64_t dst_size,
				       const DtkPaintSurface *src,
				       DtkDrmScaleFilter filter)
{
	return dtk_drm_blit_surface_filtered_impl(dst, dst_w, dst_h, dst_pitch, dst_size,
						  src, filter, DTK_DRM_BLIT_IMPL_AUTO);
}

void dtk_drm_scalar_blit_nearest(guint8 *dst, uint32_t dst_pitch,
				 const DtkPaintSurface *src, int x, int y, int w, int h)
{
	blit_nearest_scalar(dst, dst_pitch, src, x, y, w, h);
}

void dtk_drm_scalar_blit_bilinear(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h)
{
	blit_bilinear_scalar(dst, dst_pitch, src, x, y, w, h);
}

gboolean dtk_drm_blit_kernel_available(DtkDrmBlitKernelId kernel, DtkDrmBlitImpl impl)
{
	if (kernel < 0 || kernel >= DTK_DRM_BLIT_KERNEL_COUNT)
		return FALSE;
	switch (impl) {
	case DTK_DRM_BLIT_IMPL_SCALAR:
		return TRUE;
	case DTK_DRM_BLIT_IMPL_NEON:
#if DTK_HAVE_NEON
		return dtk_arch_cpu_has_neon();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_SVE2:
#if DTK_HAVE_SVE2
		return dtk_arch_cpu_has_sve2();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_64_SSE2:
#if DTK_HAVE_X86_64_SSE2
		return dtk_arch_cpu_has_sse2();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_64_SSSE3:
#if DTK_HAVE_X86_64_SSSE3
		return dtk_arch_cpu_has_ssse3();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_64_SSE41:
#if DTK_HAVE_X86_64_SSE41
		return dtk_arch_cpu_has_sse4_1();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_64_AVX2:
#if DTK_HAVE_X86_64_AVX2
		return dtk_arch_cpu_has_avx2();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_32:
#if DTK_HAVE_X86_32_SIMD
		return TRUE;
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_32_SSE:
#if DTK_HAVE_X86_32_SSE
		return dtk_arch_cpu_has_sse();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_32_SSE2:
#if DTK_HAVE_X86_32_SSE2
		return dtk_arch_cpu_has_sse2();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_32_SSSE3:
#if DTK_HAVE_X86_32_SSSE3
		return dtk_arch_cpu_has_ssse3();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_32_SSE41:
#if DTK_HAVE_X86_32_SSE41
		return dtk_arch_cpu_has_sse4_1();
#else
		return FALSE;
#endif
	case DTK_DRM_BLIT_IMPL_X86_32_AVX2:
#if DTK_HAVE_X86_32_AVX2
		return dtk_arch_cpu_has_avx2();
#else
		return FALSE;
#endif
	default:
		return FALSE;
	}
}

gboolean dtk_drm_blit_kernel_run(DtkDrmBlitKernelId kernel, DtkDrmBlitImpl impl,
				 const DtkDrmBlitCall *call)
{
	if (!call || !dtk_drm_blit_kernel_available(kernel, impl))
		return FALSE;
	if (impl == DTK_DRM_BLIT_IMPL_SCALAR) {
		if (kernel == DTK_DRM_BLIT_KERNEL_NEAREST)
			blit_nearest_scalar(call->dst, call->dst_pitch, call->src, call->x,
					    call->y, call->w, call->h);
		else
			blit_bilinear_scalar(call->dst, call->dst_pitch, call->src, call->x,
					     call->y, call->w, call->h);
		return TRUE;
	}
#if DTK_HAVE_NEON
	if (impl == DTK_DRM_BLIT_IMPL_NEON) {
		if (kernel == DTK_DRM_BLIT_KERNEL_NEAREST)
			blit_nearest_neon(call->dst, call->dst_pitch, call->src, call->x,
					  call->y, call->w, call->h);
		else
			blit_bilinear_neon(call->dst, call->dst_pitch, call->src, call->x,
					   call->y, call->w, call->h);
		return TRUE;
	}
#endif
#if DTK_HAVE_SVE2
	if (impl == DTK_DRM_BLIT_IMPL_SVE2) {
		if (kernel == DTK_DRM_BLIT_KERNEL_NEAREST)
			dtk_sve2_drm_blit_nearest(call->dst, call->dst_pitch, call->src,
						  call->x, call->y, call->w, call->h);
		else
			dtk_sve2_drm_blit_bilinear(call->dst, call->dst_pitch, call->src,
						   call->x, call->y, call->w, call->h);
		return TRUE;
	}
#endif
#if DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_SIMD
#define DTK_DRM_X86_RUN(fnprefix) \
	switch (kernel) { \
	case DTK_DRM_BLIT_KERNEL_NEAREST: \
		fnprefix##_drm_nearest(call->dst, call->dst_pitch, call->src, \
				       call->x, call->y, call->w, call->h); \
		return TRUE; \
	case DTK_DRM_BLIT_KERNEL_BILINEAR: \
		fnprefix##_drm_bilinear(call->dst, call->dst_pitch, call->src, \
					call->x, call->y, call->w, call->h); \
		return TRUE; \
	default: \
		return FALSE; \
	}
#if DTK_HAVE_X86_64_SSE2
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE2) { DTK_DRM_X86_RUN(dtk_x86_64_sse2) }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSSE3) { DTK_DRM_X86_RUN(dtk_x86_64_ssse3) }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_SSE41) { DTK_DRM_X86_RUN(dtk_x86_64_sse41) }
#endif
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_64_AVX2) { DTK_DRM_X86_RUN(dtk_x86_64_avx2) }
#endif
#if DTK_HAVE_X86_32_SIMD
	if (impl == DTK_DRM_BLIT_IMPL_X86_32) { DTK_DRM_X86_RUN(dtk_x86_32) }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE) { DTK_DRM_X86_RUN(dtk_x86_32_sse) }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE2) { DTK_DRM_X86_RUN(dtk_x86_32_sse2) }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSSE3) { DTK_DRM_X86_RUN(dtk_x86_32_ssse3) }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_SSE41) { DTK_DRM_X86_RUN(dtk_x86_32_sse41) }
#endif
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_DRM_BLIT_IMPL_X86_32_AVX2) { DTK_DRM_X86_RUN(dtk_x86_32_avx2) }
#endif
#undef DTK_DRM_X86_RUN
#endif
	return FALSE;
}

DtkDrmBlitImpl dtk_drm_blit_selected_impl(DtkDrmBlitKernelId kernel)
{
	if (kernel < 0 || kernel >= DTK_DRM_BLIT_KERNEL_COUNT)
		return DTK_DRM_BLIT_IMPL_AUTO;
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	if (dtk_drm_resolved_impls[kernel] != DTK_DRM_BLIT_IMPL_AUTO)
		return dtk_drm_resolved_impls[kernel];
	return dtk_choose_drm_blit_impl(kernel);
#elif DTK_HAVE_NEON
	return dtk_arch_cpu_has_neon() ? DTK_DRM_BLIT_IMPL_NEON : DTK_DRM_BLIT_IMPL_SCALAR;
#elif DTK_HAVE_X86_64_SSE2
	return dtk_arch_cpu_has_sse2() ? DTK_DRM_BLIT_IMPL_X86_64_SSE2 :
					 DTK_DRM_BLIT_IMPL_SCALAR;
#elif DTK_HAVE_X86_32_SIMD
	return DTK_DRM_BLIT_IMPL_X86_32;
#else
	return DTK_DRM_BLIT_IMPL_SCALAR;
#endif
}

#if !DTK_HAVE_SVE2
int dtk_drm_sve2_vector_bytes(void)
{
	return 0;
}
#endif

gboolean dtk_drm_blit_surface(guint8 *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch,
			      uint64_t dst_size, const DtkPaintSurface *src)
{
	return dtk_drm_blit_surface_filtered(dst, dst_w, dst_h, dst_pitch, dst_size, src,
					     DTK_DRM_SCALE_FILTER_NEAREST);
}

gboolean dtk_drm_fit_rect(int src_w, int src_h, int dst_w, int dst_h, int *out_x,
			  int *out_y, int *out_w, int *out_h)
{
	if (out_x)
		*out_x = 0;
	if (out_y)
		*out_y = 0;
	if (out_w)
		*out_w = 0;
	if (out_h)
		*out_h = 0;
	if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0)
		return FALSE;
	if (src_w > (int)DTK_DRM_MAX_DIMENSION || src_h > (int)DTK_DRM_MAX_DIMENSION ||
	    dst_w > (int)DTK_DRM_MAX_DIMENSION || dst_h > (int)DTK_DRM_MAX_DIMENSION)
		return FALSE;
	int64_t sw = src_w, sh = src_h, dw = dst_w, dh = dst_h;
	int x = 0, y = 0, w = dst_w, h = dst_h;
	if (sw == dw && sh == dh) {
		/* exact size: no scaling or centering */
	} else if (sw * dh >= dw * sh) {
		w = dst_w;
		int64_t scaled = (sh * dw) / sw;
		if (scaled < 1)
			scaled = 1;
		if (scaled > dh)
			scaled = dh;
		h = (int)scaled;
		x = 0;
		y = (dst_h - h) / 2;
	} else {
		h = dst_h;
		int64_t scaled = (sw * dh) / sh;
		if (scaled < 1)
			scaled = 1;
		if (scaled > dw)
			scaled = dw;
		w = (int)scaled;
		y = 0;
		x = (dst_w - w) / 2;
	}
	if (out_x)
		*out_x = x;
	if (out_y)
		*out_y = y;
	if (out_w)
		*out_w = w;
	if (out_h)
		*out_h = h;
	return TRUE;
}


/* ------------------------------------------------------------------ */
/* Scanout formats, partial damage blits and scanout region sync       */
/* ------------------------------------------------------------------ */

gboolean dtk_drm_parse_scanout_format(const char *spec, DtkDrmScanoutFormat *out)
{
	if (!spec || !*spec || !out)
		return FALSE;
	if (g_ascii_strcasecmp(spec, "xrgb8888") == 0 ||
	    g_ascii_strcasecmp(spec, "argb8888") == 0 ||
	    g_ascii_strcasecmp(spec, "32") == 0) {
		*out = DTK_DRM_SCANOUT_XRGB8888;
		return TRUE;
	}
	if (g_ascii_strcasecmp(spec, "rgb565") == 0 ||
	    g_ascii_strcasecmp(spec, "565") == 0 ||
	    g_ascii_strcasecmp(spec, "16") == 0) {
		*out = DTK_DRM_SCANOUT_RGB565;
		return TRUE;
	}
	return FALSE;
}

uint32_t dtk_drm_scanout_bpp(DtkDrmScanoutFormat format)
{
	return format == DTK_DRM_SCANOUT_RGB565 ? 16u : 32u;
}

guint16 dtk_drm_rgb565_from_argb(guint32 argb)
{
	uint32_t r = (argb >> 16) & 0xffu;
	uint32_t g = (argb >> 8) & 0xffu;
	uint32_t b = argb & 0xffu;
	return (guint16)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static inline void store_scanout_pixel(guint8 *p, guint32 argb,
				       DtkDrmScanoutFormat format)
{
	if (format == DTK_DRM_SCANOUT_RGB565) {
		guint16 v = dtk_drm_rgb565_from_argb(argb);
		/* DRM_FORMAT_RGB565 is defined as a little-endian 16-bit word. */
		p[0] = (guint8)(v & 0xffu);
		p[1] = (guint8)(v >> 8);
		return;
	}
	store_pixel32(p, argb);
}

static void blit_region_nearest(guint8 *dst, uint32_t dst_pitch,
				const DtkPaintSurface *src, int fit_x, int fit_y,
				int fit_w, int fit_h, int rx, int ry, int rw, int rh,
				DtkDrmScanoutFormat format)
{
	const int sw = src->width;
	const int sh = src->height;
	if (rw <= 0 || rh <= 0 || fit_w <= 0 || fit_h <= 0)
		return;
	int relx = rx - fit_x;
	int rely = ry - fit_y;
	int bpp = format == DTK_DRM_SCANOUT_RGB565 ? 2 : 4;
	int64_t xstep = ((int64_t)sw * 65536 + fit_w - 1) / fit_w;
	int64_t xstart = ((int64_t)sw * 32768 + fit_w - 1) / fit_w;
	int64_t ystart = ((int64_t)sh * 32768 + fit_h - 1) / fit_h;
	int64_t ystep = ((int64_t)sh * 65536 + fit_h - 1) / fit_h;
	int64_t ty = ystart + (int64_t)rely * ystep;
	int64_t txrow = xstart + (int64_t)relx * xstep;
	for (int yy = 0; yy < rh; yy++, ty += ystep) {
		int sy = (int)(ty >> 16);
		if (sy >= sh)
			sy = sh - 1;
		if (sy < 0)
			sy = 0;
		guint8 *drow = dst + (size_t)(ry + yy) * dst_pitch + (size_t)rx * bpp;
		const guint8 *srow = src->pixels + (size_t)sy * (size_t)src->stride;
		int64_t tx = txrow;
		for (int xx = 0; xx < rw; xx++, tx += xstep) {
			int sx = (int)(tx >> 16);
			if (sx >= sw)
				sx = sw - 1;
			if (sx < 0)
				sx = 0;
			guint32 p = load_pixel32(srow + (size_t)sx * 4u);
			store_scanout_pixel(drow + (size_t)xx * bpp, p, format);
		}
	}
}

static void blit_region_bilinear(guint8 *dst, uint32_t dst_pitch,
				 const DtkPaintSurface *src, int fit_x, int fit_y,
				 int fit_w, int fit_h, int rx, int ry, int rw, int rh,
				 DtkDrmScanoutFormat format)
{
	const int sw = src->width;
	const int sh = src->height;
	if (rw <= 0 || rh <= 0 || fit_w <= 0 || fit_h <= 0 || sw <= 0 || sh <= 0)
		return;
	int relx = rx - fit_x;
	int rely = ry - fit_y;
	int bpp = format == DTK_DRM_SCANOUT_RGB565 ? 2 : 4;
	int64_t xstep = ((int64_t)sw * 65536) / fit_w;
	int64_t ystep = ((int64_t)sh * 65536) / fit_h;
	int64_t txrow = ((int64_t)sw * 32768) / fit_w - 32768 +
			(int64_t)relx * xstep;
	int64_t ty = ((int64_t)sh * 32768) / fit_h - 32768 + (int64_t)rely * ystep;
	for (int yy = 0; yy < rh; yy++, ty += ystep) {
		int sy0;
		guint8 wy;
		if (ty <= 0) {
			sy0 = 0;
			wy = 0;
		} else {
			int64_t iy = ty >> 16;
			if (iy >= (int64_t)(sh - 1)) {
				sy0 = sh - 1;
				wy = 0;
			} else {
				sy0 = (int)iy;
				uint32_t f = (uint32_t)(ty & 0xffffu);
				wy = (guint8)((f * 255u + 32768u) >> 16);
			}
		}
		int sy1 = sy0 < sh - 1 ? sy0 + 1 : sy0;
		const guint8 *row0 = src->pixels + (size_t)sy0 * (size_t)src->stride;
		const guint8 *row1 = src->pixels + (size_t)sy1 * (size_t)src->stride;
		guint8 *drow = dst + (size_t)(ry + yy) * dst_pitch + (size_t)rx * bpp;
		int64_t tx = txrow;
		for (int xx = 0; xx < rw; xx++, tx += xstep) {
			int sx0;
			guint8 wx;
			if (tx <= 0) {
				sx0 = 0;
				wx = 0;
			} else {
				int64_t ix = tx >> 16;
				if (ix >= (int64_t)(sw - 1)) {
					sx0 = sw - 1;
					wx = 0;
				} else {
					sx0 = (int)ix;
					uint32_t f = (uint32_t)(tx & 0xffffu);
					wx = (guint8)((f * 255u + 32768u) >> 16);
				}
			}
			int sx1 = sx0 < sw - 1 ? sx0 + 1 : sx0;
			guint32 a0 = load_pixel32(row0 + (size_t)sx0 * 4u);
			guint32 a1 = load_pixel32(row0 + (size_t)sx1 * 4u);
			guint32 b0 = load_pixel32(row1 + (size_t)sx0 * 4u);
			guint32 b1 = load_pixel32(row1 + (size_t)sx1 * 4u);
			guint32 top = wx == 0 ? a0 : lerp_pixel32_8(a0, a1, wx);
			guint32 bot = wx == 0 ? b0 : lerp_pixel32_8(b0, b1, wx);
			guint32 p = wy == 0 ? top : lerp_pixel32_8(top, bot, wy);
			store_scanout_pixel(drow + (size_t)xx * bpp, p, format);
		}
	}
}

static void blit_region(guint8 *dst, uint32_t dst_pitch, const DtkPaintSurface *src,
			int fit_x, int fit_y, int fit_w, int fit_h, int rx, int ry,
			int rw, int rh, DtkDrmScaleFilter filter,
			DtkDrmScanoutFormat format)
{
	/* A full-fit region can use the vectorized whole-surface kernels
	 * (NEON/SVE2/SSE/AVX2), which write 32-bit XRGB pixels.  Damage-only
	 * regions stay on the scalar region path. */
	if (format == DTK_DRM_SCANOUT_XRGB8888 &&
	    rx == fit_x && ry == fit_y && rw == fit_w && rh == fit_h) {
		if (filter == DTK_DRM_SCALE_FILTER_BILINEAR)
			blit_bilinear_dispatch(dst, dst_pitch, src, fit_x, fit_y,
					       fit_w, fit_h);
		else
			blit_nearest_dispatch(dst, dst_pitch, src, fit_x, fit_y,
					      fit_w, fit_h);
		return;
	}
	if (filter == DTK_DRM_SCALE_FILTER_BILINEAR)
		blit_region_bilinear(dst, dst_pitch, src, fit_x, fit_y, fit_w, fit_h,
				     rx, ry, rw, rh, format);
	else
		blit_region_nearest(dst, dst_pitch, src, fit_x, fit_y, fit_w, fit_h,
				    rx, ry, rw, rh, format);
}

static gboolean blit_surface_to_format(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
				       uint32_t dst_pitch, uint64_t dst_size,
				       const DtkPaintSurface *src,
				       DtkDrmScaleFilter filter,
				       DtkDrmScanoutFormat format)
{
	if (!dst || !src || !src->pixels)
		return FALSE;
	if (src->width <= 0 || src->height <= 0 ||
	    src->width > (int)DTK_DRM_MAX_DIMENSION ||
	    src->height > (int)DTK_DRM_MAX_DIMENSION)
		return FALSE;
	if (src->stride < src->width * 4)
		return FALSE;
	uint32_t bpp = dtk_drm_scanout_bpp(format);
	if (format == DTK_DRM_SCANOUT_RGB565) {
		if (!dtk_drm_validate_fb_geometry(dst_w, dst_h, dst_pitch, dst_size, 16))
			return FALSE;
	} else {
		if (!dtk_drm_validate_fb_geometry(dst_w, dst_h, dst_pitch, dst_size, 32))
			return FALSE;
	}
	int x = 0, y = 0, w = 0, h = 0;
	if (!dtk_drm_fit_rect(src->width, src->height, (int)dst_w, (int)dst_h,
			      &x, &y, &w, &h))
		return FALSE;
	if (x != 0 || y != 0 || w != (int)dst_w || h != (int)dst_h)
		memset(dst, 0, (size_t)dst_size);
	if (format == DTK_DRM_SCANOUT_XRGB8888 &&
	    (uint32_t)src->width == dst_w && (uint32_t)src->height == dst_h)
		return dtk_drm_blit_surface_filtered(dst, dst_w, dst_h, dst_pitch, dst_size,
						     src, filter);
	blit_region(dst, dst_pitch, src, x, y, w, h, x, y, w, h, filter, format);
	(void)bpp;
	return TRUE;
}

gboolean dtk_drm_blit_surface_filtered_fmt(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
					   uint32_t dst_pitch, uint64_t dst_size,
					   const DtkPaintSurface *src,
					   DtkDrmScaleFilter filter,
					   DtkDrmScanoutFormat dst_format)
{
	return blit_surface_to_format(dst, dst_w, dst_h, dst_pitch, dst_size, src,
				      filter, dst_format);
}

static gboolean map_rect_to_scanout(const DtkRect *r, int src_w, int src_h,
				    int dst_w, int dst_h, DtkRect *out)
{
	if (!r || !out)
		return FALSE;
	DtkRect src_bounds = { 0, 0, src_w, src_h };
	DtkRect clip;
	if (!dtk_rect_intersect(r, &src_bounds, &clip))
		return FALSE;
	int fx = 0, fy = 0, fw = 0, fh = 0;
	if (!dtk_drm_fit_rect(src_w, src_h, dst_w, dst_h, &fx, &fy, &fw, &fh))
		return FALSE;
	if (fx == 0 && fy == 0 && fw == src_w && fh == src_h) {
		*out = clip;
		return TRUE;
	}
	int x0 = fx + (int)(((int64_t)clip.x * fw) / src_w) - 1;
	int x1 = fx + (int)(((int64_t)(clip.x + clip.width) * fw + src_w - 1) / src_w) + 1;
	int y0 = fy + (int)(((int64_t)clip.y * fh) / src_h) - 1;
	int y1 = fy + (int)(((int64_t)(clip.y + clip.height) * fh + src_h - 1) / src_h) + 1;
	if (x0 < fx)
		x0 = fx;
	if (y0 < fy)
		y0 = fy;
	if (x1 > fx + fw)
		x1 = fx + fw;
	if (y1 > fy + fh)
		y1 = fy + fh;
	if (x1 <= x0 || y1 <= y0)
		return FALSE;
	out->x = x0;
	out->y = y0;
	out->width = x1 - x0;
	out->height = y1 - y0;
	return TRUE;
}

gboolean dtk_drm_map_damage_to_scanout(int src_w, int src_h, int dst_w, int dst_h,
				       const DtkRegion *damage, DtkRegion *out_region)
{
	if (!out_region)
		return FALSE;
	dtk_region_clear(out_region);
	if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0)
		return FALSE;
	if (!damage) {
		dtk_region_add_xywh(out_region, 0, 0, dst_w, dst_h);
		return TRUE;
	}
	gboolean any = FALSE;
	for (guint i = 0; i < damage->n_rects; i++) {
		DtkRect mapped;
		if (!map_rect_to_scanout(&damage->rects[i], src_w, src_h, dst_w, dst_h,
					 &mapped))
			continue;
		dtk_region_add(out_region, &mapped);
		any = TRUE;
	}
	return any;
}

gboolean dtk_drm_blit_surface_damage_filtered(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
					      uint32_t dst_pitch, uint64_t dst_size,
					      const DtkPaintSurface *src,
					      DtkDrmScaleFilter filter,
					      DtkDrmScanoutFormat dst_format,
					      const DtkRegion *damage)
{
	if (!dst || !src || !src->pixels)
		return FALSE;
	if (src->width <= 0 || src->height <= 0 ||
	    src->width > (int)DTK_DRM_MAX_DIMENSION ||
	    src->height > (int)DTK_DRM_MAX_DIMENSION)
		return FALSE;
	if (src->stride < src->width * 4)
		return FALSE;
	uint32_t bpp = dtk_drm_scanout_bpp(dst_format);
	if (!dtk_drm_validate_fb_geometry(dst_w, dst_h, dst_pitch, dst_size, bpp))
		return FALSE;
	if (!damage || damage->n_rects == 0)
		return blit_surface_to_format(dst, dst_w, dst_h, dst_pitch, dst_size, src,
					      filter, dst_format);
	int fx = 0, fy = 0, fw = 0, fh = 0;
	if (!dtk_drm_fit_rect(src->width, src->height, (int)dst_w, (int)dst_h,
			      &fx, &fy, &fw, &fh))
		return FALSE;
	DtkRect fit_bounds = { fx, fy, fw, fh };
	/* Scaled XRGB8888 output is always faster through the vectorized
	 * full-surface kernels (NEON/SVE2/SSE/AVX2); the scalar region path is
	 * several times slower even for small rectangles. */
	if (dst_format == DTK_DRM_SCANOUT_XRGB8888)
		return blit_surface_to_format(dst, dst_w, dst_h, dst_pitch, dst_size,
					      src, filter, dst_format);
	for (guint i = 0; i < damage->n_rects; i++) {
		DtkRect r;
		if (!map_rect_to_scanout(&damage->rects[i], src->width, src->height,
					 (int)dst_w, (int)dst_h, &r))
			continue;
		DtkRect clipped;
		if (!dtk_rect_intersect(&r, &fit_bounds, &clipped))
			continue;
		blit_region(dst, dst_pitch, src, fx, fy, fw, fh, clipped.x, clipped.y,
			    clipped.width, clipped.height, filter, dst_format);
	}
	return TRUE;
}

void dtk_drm_copy_scanout_region(guint8 *dst, uint32_t dst_pitch, const guint8 *src,
				 uint32_t src_pitch, uint32_t width, uint32_t height,
				 uint32_t bpp, const DtkRect *rect)
{
	if (!dst || !src || !rect || rect->width <= 0 || rect->height <= 0)
		return;
	if (bpp != 16 && bpp != 32)
		return;
	uint32_t bytes = bpp / 8u;
	DtkRect bounds = { 0, 0, (int)width, (int)height };
	DtkRect clip;
	if (!dtk_rect_intersect(rect, &bounds, &clip))
		return;
	size_t row_bytes = (size_t)clip.width * bytes;
	for (int y = clip.y; y < clip.y + clip.height; y++) {
		memcpy(dst + (size_t)y * dst_pitch + (size_t)clip.x * bytes,
		       src + (size_t)y * src_pitch + (size_t)clip.x * bytes, row_bytes);
	}
}

void dtk_drm_map_display_to_logical(double x, double y, int display_w, int display_h,
				    int logical_w, int logical_h, double *out_x,
				    double *out_y)
{
	if (!out_x || !out_y)
		return;
	if (!isfinite(x))
		x = 0.0;
	if (!isfinite(y))
		y = 0.0;
	if (display_w <= 0 || display_h <= 0 || logical_w <= 0 || logical_h <= 0) {
		*out_x = x;
		*out_y = y;
		return;
	}
	double max_x = (double)(logical_w - 1);
	if (max_x < 0.0)
		max_x = 0.0;
	double max_y = (double)(logical_h - 1);
	if (max_y < 0.0)
		max_y = 0.0;
	if (display_w == logical_w && display_h == logical_h) {
		if (x < 0.0)
			x = 0.0;
		if (x > max_x)
			x = max_x;
		if (y < 0.0)
			y = 0.0;
		if (y > max_y)
			y = max_y;
		*out_x = x;
		*out_y = y;
		return;
	}
	int fx = 0, fy = 0, fw = 0, fh = 0;
	if (!dtk_drm_fit_rect(logical_w, logical_h, display_w, display_h, &fx, &fy, &fw,
			      &fh)) {
		*out_x = 0.0;
		*out_y = 0.0;
		return;
	}
	double lx;
	if (x <= (double)fx)
		lx = 0.0;
	else if (x >= (double)(fx + fw - 1))
		lx = max_x;
	else if (fw > 1)
		lx = (x - (double)fx) * max_x / (double)(fw - 1);
	else
		lx = 0.0;
	double ly;
	if (y <= (double)fy)
		ly = 0.0;
	else if (y >= (double)(fy + fh - 1))
		ly = max_y;
	else if (fh > 1)
		ly = (y - (double)fy) * max_y / (double)(fh - 1);
	else
		ly = 0.0;
	if (lx < 0.0)
		lx = 0.0;
	if (lx > max_x)
		lx = max_x;
	if (ly < 0.0)
		ly = 0.0;
	if (ly > max_y)
		ly = max_y;
	*out_x = lx;
	*out_y = ly;
}

static void copy_bounded(char *dst, size_t buflen, const char *src)
{
	if (!dst || buflen == 0)
		return;
	if (!src)
		src = "";
	size_t len = strlen(src);
	if (len >= buflen)
		len = buflen - 1;
	memcpy(dst, src, len);
	dst[len] = '\0';
}

void dtk_drm_connector_name(uint32_t connector_type, uint32_t connector_type_id, char *buf,
			    size_t buflen)
{
	if (!buf || buflen == 0)
		return;
	const char *name;
	switch (connector_type) {
	case 1:
		name = "VGA";
		break;
	case 2:
		name = "DVI-I";
		break;
	case 3:
		name = "DVI-D";
		break;
	case 4:
		name = "DVI-A";
		break;
	case 5:
		name = "Composite";
		break;
	case 6:
		name = "SVIDEO";
		break;
	case 7:
		name = "LVDS";
		break;
	case 8:
		name = "Component";
		break;
	case 9:
		name = "9PinDIN";
		break;
	case 10:
		name = "DP";
		break;
	case 11:
		name = "HDMI-A";
		break;
	case 12:
		name = "HDMI-B";
		break;
	case 13:
		name = "TV";
		break;
	case 14:
		name = "eDP";
		break;
	case 15:
		name = "Virtual";
		break;
	case 16:
		name = "DSI";
		break;
	case 17:
		name = "DPI";
		break;
	case 18:
		name = "Writeback";
		break;
	case 19:
		name = "SPI";
		break;
	case 20:
		name = "USB";
		break;
	default:
		name = "Unknown";
		break;
	}
	copy_bounded(buf, buflen, name);
	size_t len = strlen(buf);
	if (len + 1 < buflen) {
		int n = snprintf(buf + len, buflen - len, "-%u", connector_type_id);
		(void)n;
	}
}

/* ------------------------------------------------------------------ */
/* Evdev keysyms and parser                                            */
/* ------------------------------------------------------------------ */

typedef struct {
	uint16_t code;
	uint32_t normal;
	uint32_t shifted;
	gboolean letter;
} DrmKeyMap;

#define K(c, n, s) \
	{ \
		.code = (uint16_t)(c), .normal = (uint32_t)(n), \
		.shifted = (uint32_t)(s), .letter = FALSE \
	}
#define KL(c, lo, hi) \
	{ \
		.code = (uint16_t)(c), .normal = (uint32_t)(lo), \
		.shifted = (uint32_t)(hi), .letter = TRUE \
	}

static const DrmKeyMap drm_keymap[] = {
	K(KEY_ESC, 0xff1b, 0xff1b),
	K(KEY_1, '1', '!'), K(KEY_2, '2', '@'), K(KEY_3, '3', '#'),
	K(KEY_4, '4', '$'), K(KEY_5, '5', '%'), K(KEY_6, '6', '^'),
	K(KEY_7, '7', '&'), K(KEY_8, '8', '*'), K(KEY_9, '9', '('),
	K(KEY_0, '0', ')'),
	K(KEY_MINUS, '-', '_'), K(KEY_EQUAL, '=', '+'),
	K(KEY_BACKSPACE, 0xff08, 0xff08), K(KEY_TAB, 0xff09, 0xff09),
	KL(KEY_Q, 'q', 'Q'), KL(KEY_W, 'w', 'W'), KL(KEY_E, 'e', 'E'),
	KL(KEY_R, 'r', 'R'), KL(KEY_T, 't', 'T'), KL(KEY_Y, 'y', 'Y'),
	KL(KEY_U, 'u', 'U'), KL(KEY_I, 'i', 'I'), KL(KEY_O, 'o', 'O'),
	KL(KEY_P, 'p', 'P'),
	K(KEY_LEFTBRACE, '[', '{'), K(KEY_RIGHTBRACE, ']', '}'),
	K(KEY_ENTER, 0xff0d, 0xff0d),
	K(KEY_LEFTCTRL, 0xffe3, 0xffe3),
	KL(KEY_A, 'a', 'A'), KL(KEY_S, 's', 'S'), KL(KEY_D, 'd', 'D'),
	KL(KEY_F, 'f', 'F'), KL(KEY_G, 'g', 'G'), KL(KEY_H, 'h', 'H'),
	KL(KEY_J, 'j', 'J'), KL(KEY_K, 'k', 'K'), KL(KEY_L, 'l', 'L'),
	K(KEY_SEMICOLON, ';', ':'), K(KEY_APOSTROPHE, '\'', '"'),
	K(KEY_GRAVE, '`', '~'),
	K(KEY_LEFTSHIFT, 0xffe1, 0xffe1), K(KEY_BACKSLASH, '\\', '|'),
	KL(KEY_Z, 'z', 'Z'), KL(KEY_X, 'x', 'X'), KL(KEY_C, 'c', 'C'),
	KL(KEY_V, 'v', 'V'), KL(KEY_B, 'b', 'B'), KL(KEY_N, 'n', 'N'),
	KL(KEY_M, 'm', 'M'), K(KEY_COMMA, ',', '<'), K(KEY_DOT, '.', '>'),
	K(KEY_SLASH, '/', '?'),
	K(KEY_RIGHTSHIFT, 0xffe2, 0xffe2), K(KEY_KPASTERISK, 0xffaa, 0xffaa),
	K(KEY_LEFTALT, 0xffe9, 0xffe9), K(KEY_SPACE, ' ', ' '),
	K(KEY_CAPSLOCK, 0xffe5, 0xffe5),
	K(KEY_F1, 0xffbe, 0xffbe), K(KEY_F2, 0xffbf, 0xffbf),
	K(KEY_F3, 0xffc0, 0xffc0), K(KEY_F4, 0xffc1, 0xffc1),
	K(KEY_F5, 0xffc2, 0xffc2), K(KEY_F6, 0xffc3, 0xffc3),
	K(KEY_F7, 0xffc4, 0xffc4), K(KEY_F8, 0xffc5, 0xffc5),
	K(KEY_F9, 0xffc6, 0xffc6), K(KEY_F10, 0xffc7, 0xffc7),
	K(KEY_NUMLOCK, 0xff7f, 0xff7f), K(KEY_SCROLLLOCK, 0xff14, 0xff14),
	K(KEY_KP7, 0xffb7, 0xffb7), K(KEY_KP8, 0xffb8, 0xffb8),
	K(KEY_KP9, 0xffb9, 0xffb9), K(KEY_KPMINUS, 0xffad, 0xffad),
	K(KEY_KP4, 0xffb4, 0xffb4), K(KEY_KP5, 0xffb5, 0xffb5),
	K(KEY_KP6, 0xffb6, 0xffb6), K(KEY_KPPLUS, 0xffab, 0xffab),
	K(KEY_KP1, 0xffb1, 0xffb1), K(KEY_KP2, 0xffb2, 0xffb2),
	K(KEY_KP3, 0xffb3, 0xffb3), K(KEY_KP0, 0xffb0, 0xffb0),
	K(KEY_KPDOT, 0xffae, 0xffae),
	K(KEY_F11, 0xffc8, 0xffc8), K(KEY_F12, 0xffc9, 0xffc9),
	K(KEY_KPENTER, 0xff8d, 0xff8d), K(KEY_RIGHTCTRL, 0xffe4, 0xffe4),
	K(KEY_KPSLASH, 0xffaf, 0xffaf), K(KEY_SYSRQ, 0xff61, 0xff61),
	K(KEY_RIGHTALT, 0xffea, 0xffea),
	K(KEY_HOME, 0xff50, 0xff50), K(KEY_UP, 0xff52, 0xff52),
	K(KEY_PAGEUP, 0xff55, 0xff55), K(KEY_LEFT, 0xff51, 0xff51),
	K(KEY_RIGHT, 0xff53, 0xff53), K(KEY_END, 0xff57, 0xff57),
	K(KEY_DOWN, 0xff54, 0xff54), K(KEY_PAGEDOWN, 0xff56, 0xff56),
	K(KEY_INSERT, 0xff63, 0xff63), K(KEY_DELETE, 0xffff, 0xffff),
	K(KEY_LEFTMETA, 0xffe7, 0xffe7), K(KEY_RIGHTMETA, 0xffe8, 0xffe8),
	K(KEY_MENU, 0xff67, 0xff67), K(KEY_102ND, '\\', '|'),
};

#undef K
#undef KL

guint dtk_drm_evdev_key_to_keysym(guint keycode, gboolean shift, gboolean caps_lock)
{
	if (keycode > UINT16_MAX)
		return 0;
	uint16_t code = (uint16_t)keycode;
	for (size_t i = 0; i < G_N_ELEMENTS(drm_keymap); i++) {
		if (drm_keymap[i].code != code)
			continue;
		gboolean upper;
		if (drm_keymap[i].letter)
			upper = (shift != caps_lock);
		else
			upper = shift;
		return upper ? drm_keymap[i].shifted : drm_keymap[i].normal;
	}
	return 0;
}

int dtk_drm_evdev_scale_abs(int raw, int min, int max, int size)
{
	if (size <= 0)
		return 0;
	if (max <= min || size == 1)
		return 0;
	if (raw < min)
		raw = min;
	else if (raw > max)
		raw = max;
	int64_t num = ((int64_t)raw - (int64_t)min) * (int64_t)(size - 1);
	int64_t den = (int64_t)max - (int64_t)min;
	if (den <= 0)
		return 0;
	int64_t value = num / den;
	if (value < 0)
		value = 0;
	if (value > (int64_t)size - 1)
		value = (int64_t)size - 1;
	return (int)value;
}

static int sat_add_int(int a, int b)
{
	int64_t r = (int64_t)a + (int64_t)b;
	if (r > INT_MAX)
		return INT_MAX;
	if (r < INT_MIN)
		return INT_MIN;
	return (int)r;
}

static guint mouse_button_from_code(guint code)
{
	switch (code) {
	case BTN_LEFT:
		return GDK_BUTTON_PRIMARY;
	case BTN_MIDDLE:
		return GDK_BUTTON_MIDDLE;
	case BTN_RIGHT:
		return GDK_BUTTON_SECONDARY;
	case BTN_SIDE:
		return 8;
	case BTN_EXTRA:
		return 9;
	default:
		return 0;
	}
}

static guint button_to_mask(guint button)
{
	switch (button) {
	case GDK_BUTTON_PRIMARY:
		return GDK_BUTTON1_MASK;
	case GDK_BUTTON_MIDDLE:
		return GDK_BUTTON2_MASK;
	case GDK_BUTTON_SECONDARY:
		return GDK_BUTTON3_MASK;
	default:
		return 0;
	}
}

static guint evdev_state_mask(const DtkDrmEvdevParser *p)
{
	guint state = p->buttons_mask;
	if (p->shift)
		state |= GDK_SHIFT_MASK;
	if (p->capslock)
		state |= GDK_LOCK_MASK;
	if (p->ctrl)
		state |= GDK_CONTROL_MASK;
	if (p->alt)
		state |= GDK_ALT_MASK;
	if (p->super)
		state |= GDK_SUPER_MASK;
	return state;
}

static void parser_push_pending(DtkDrmEvdevParser *p, const DtkDrmEvEvent *ev)
{
	if (p->n_pending < G_N_ELEMENTS(p->pending))
		p->pending[p->n_pending++] = *ev;
}

static void parser_emit(DtkDrmEvEvent *out, guint max_out, guint *n_out,
			const DtkDrmEvEvent *ev)
{
	if (!out || *n_out >= max_out)
		return;
	out[(*n_out)++] = *ev;
}

void dtk_drm_evdev_parser_init(DtkDrmEvdevParser *parser, int width, int height)
{
	if (!parser)
		return;
	memset(parser, 0, sizeof(*parser));
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (width > (int)DTK_DRM_MAX_DIMENSION)
		width = (int)DTK_DRM_MAX_DIMENSION;
	if (height > (int)DTK_DRM_MAX_DIMENSION)
		height = (int)DTK_DRM_MAX_DIMENSION;
	parser->width = width;
	parser->height = height;
	parser->rel_x = (double)(width / 2);
	parser->rel_y = (double)(height / 2);
}

guint dtk_drm_evdev_parser_feed(DtkDrmEvdevParser *p, const struct input_event *event,
				DtkDrmEvEvent *out, guint max_out)
{
	if (!p || !event)
		return 0;
	if (event->type == EV_SYN) {
		if (event->code == SYN_DROPPED) {
			p->n_pending = 0;
			p->rel_dx = p->rel_dy = p->wheel = p->hwheel = 0;
			for (guint i = 0; i < DTK_DRM_MAX_TOUCH_SLOTS; i++) {
				p->mt_active[i] = FALSE;
				p->mt_raw_x[i] = 0;
				p->mt_raw_y[i] = 0;
			}
			p->mt_slot = 0;
			p->down = p->was_down;
			return 0;
		}
		if (event->code != SYN_REPORT)
			return 0;
		guint n_out = 0;
		guint state = evdev_state_mask(p);
		if (p->has_mt) {
			int primary = -1;
			for (guint i = 0; i < DTK_DRM_MAX_TOUCH_SLOTS; i++) {
				if (p->mt_active[i]) {
					primary = (int)i;
					break;
				}
			}
			p->down = primary >= 0;
			if (primary >= 0) {
				p->abs_raw_x = p->mt_raw_x[primary];
				p->abs_raw_y = p->mt_raw_y[primary];
				p->have_pos = TRUE;
			} else if (p->was_down) {
				/* Keep the last known position for the END event. */
				p->have_pos = TRUE;
			}
		}
		if (p->has_abs && p->have_pos) {
			int w = p->width > 0 ? p->width : 1;
			int h = p->height > 0 ? p->height : 1;
			double x = (double)dtk_drm_evdev_scale_abs(
				p->abs_raw_x, p->abs_xmin, p->abs_xmax, w);
			double y = (double)dtk_drm_evdev_scale_abs(
				p->abs_raw_y, p->abs_ymin, p->abs_ymax, h);
			if (p->down && !p->was_down) {
				DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_TOUCH,
						     .x = x, .y = y,
						     .state = state,
						     .touch_phase = DTK_DRM_TOUCH_BEGIN };
				parser_emit(out, max_out, &n_out, &ev);
				p->last_x = x;
				p->last_y = y;
				p->was_down = TRUE;
			} else if (p->down && p->was_down) {
				if (x != p->last_x || y != p->last_y) {
					DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_TOUCH,
							     .x = x, .y = y,
							     .state = state,
							     .touch_phase =
								     DTK_DRM_TOUCH_UPDATE };
					parser_emit(out, max_out, &n_out, &ev);
					p->last_x = x;
					p->last_y = y;
				}
			} else if (!p->down && p->was_down) {
				DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_TOUCH,
						     .x = p->last_x, .y = p->last_y,
						     .state = state,
						     .touch_phase = DTK_DRM_TOUCH_END };
				parser_emit(out, max_out, &n_out, &ev);
				p->was_down = FALSE;
			}
		} else if (p->has_abs && p->was_down && !p->down) {
			DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_TOUCH,
					     .x = p->last_x, .y = p->last_y,
					     .state = state,
					     .touch_phase = DTK_DRM_TOUCH_END };
			parser_emit(out, max_out, &n_out, &ev);
			p->was_down = FALSE;
		}
		if (p->has_rel && (p->rel_dx != 0 || p->rel_dy != 0)) {
			int w = p->width > 0 ? p->width : 1;
			int h = p->height > 0 ? p->height : 1;
			double nx = p->rel_x + (double)p->rel_dx;
			double ny = p->rel_y + (double)p->rel_dy;
			double max_x = (double)(w - 1);
			double max_y = (double)(h - 1);
			if (max_x < 0.0)
				max_x = 0.0;
			if (max_y < 0.0)
				max_y = 0.0;
			if (nx < 0.0)
				nx = 0.0;
			if (nx > max_x)
				nx = max_x;
			if (ny < 0.0)
				ny = 0.0;
			if (ny > max_y)
				ny = max_y;
			p->rel_x = nx;
			p->rel_y = ny;
			p->rel_dx = 0;
			p->rel_dy = 0;
			DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_MOTION, .x = nx,
					     .y = ny, .state = state };
			parser_emit(out, max_out, &n_out, &ev);
		}
		for (guint i = 0; i < p->n_pending; i++)
			parser_emit(out, max_out, &n_out, &p->pending[i]);
		p->n_pending = 0;
		if (p->wheel != 0 || p->hwheel != 0) {
			DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_SCROLL,
					     .state = state,
					     .dx = (double)(-p->hwheel),
					     .dy = (double)(-p->wheel) };
			parser_emit(out, max_out, &n_out, &ev);
			p->wheel = 0;
			p->hwheel = 0;
		}
		return n_out;
	}
	if (event->type == EV_KEY) {
		int value = (int)event->value;
		gboolean press = value != 0;
		gboolean repeat = value == 2;
		guint code = (guint)event->code;
		if (p->has_rel) {
			guint button = mouse_button_from_code(code);
			if (button != 0) {
				if (!repeat) {
					guint mask = button_to_mask(button);
					if (press)
						p->buttons_mask |= mask;
					else
						p->buttons_mask &= ~mask;
					DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_BUTTON,
							     .button = button,
							     .press = press,
							     .state =
								     evdev_state_mask(p) };
					parser_push_pending(p, &ev);
				}
				return 0;
			}
		}
		if (p->has_abs && code == BTN_TOUCH) {
			if (!p->has_mt || !p->mt_seen_tracking)
				p->down = press;
			return 0;
		}
		if (!p->has_keyboard)
			return 0;
		switch (code) {
		case KEY_LEFTSHIFT:
		case KEY_RIGHTSHIFT:
			p->shift = press;
			break;
		case KEY_LEFTCTRL:
		case KEY_RIGHTCTRL:
			p->ctrl = press;
			break;
		case KEY_LEFTALT:
		case KEY_RIGHTALT:
			p->alt = press;
			break;
		case KEY_LEFTMETA:
		case KEY_RIGHTMETA:
			p->super = press;
			break;
		case KEY_CAPSLOCK:
			if (press && !repeat)
				p->capslock = !p->capslock;
			break;
		default:
			break;
		}
		guint keyval = dtk_drm_evdev_key_to_keysym(code, p->shift, p->capslock);
		if (keyval == 0)
			return 0;
		DtkDrmEvEvent ev = { .kind = DTK_DRM_EV_KEY,
				     .press = press,
				     .keyval = keyval,
				     .state = evdev_state_mask(p) };
		parser_push_pending(p, &ev);
		return 0;
	}
	if (event->type == EV_ABS) {
		if (!p->has_abs)
			return 0;
		int code = (int)event->code;
		int value = (int)event->value;
		if (code == ABS_MT_SLOT) {
			if (value < 0)
				value = 0;
			if ((guint)value >= DTK_DRM_MAX_TOUCH_SLOTS)
				value = (int)DTK_DRM_MAX_TOUCH_SLOTS - 1;
			p->mt_slot = value;
			return 0;
		}
		if (p->has_mt && code == p->abs_x_code) {
			p->mt_raw_x[p->mt_slot] = value;
			p->have_pos = TRUE;
			return 0;
		}
		if (p->has_mt && code == p->abs_y_code) {
			p->mt_raw_y[p->mt_slot] = value;
			p->have_pos = TRUE;
			return 0;
		}
		if (code == p->abs_x_code) {
			p->abs_raw_x = value;
			p->have_pos = TRUE;
		} else if (code == p->abs_y_code) {
			p->abs_raw_y = value;
			p->have_pos = TRUE;
		} else if (code == ABS_MT_TRACKING_ID) {
			if (p->has_mt) {
				p->mt_seen_tracking = TRUE;
				p->mt_active[p->mt_slot] = value >= 0;
				if (value >= 0) {
					p->mt_raw_x[p->mt_slot] = p->abs_raw_x;
					p->mt_raw_y[p->mt_slot] = p->abs_raw_y;
					p->have_pos = TRUE;
				}
			} else {
				p->down = value >= 0;
			}
		}
		return 0;
	}
	if (event->type == EV_REL) {
		if (!p->has_rel)
			return 0;
		int value = (int)event->value;
		if (event->code == REL_X)
			p->rel_dx = sat_add_int(p->rel_dx, value);
		else if (event->code == REL_Y)
			p->rel_dy = sat_add_int(p->rel_dy, value);
		else if (event->code == REL_WHEEL)
			p->wheel = sat_add_int(p->wheel, value);
		else if (event->code == REL_HWHEEL)
			p->hwheel = sat_add_int(p->hwheel, value);
		return 0;
	}
	return 0;
}
