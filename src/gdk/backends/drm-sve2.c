/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional AArch64 SVE2 DRM scaling kernels (nearest and separable
 * bilinear).  This translation unit is the only GDK backend TU compiled
 * with SVE2 target flags (-march=armv8-a+sve2) and is reached exclusively
 * through GNU ifunc resolvers that probe AT_HWCAP/AT_HWCAP2.  All loops use
 * the runtime vector length and svwhilelt predicates, so arbitrary widths,
 * heights, fractional scale ratios and unaligned rows are supported.  The
 * scalar lerp/mapping code in drm-helpers.c remains the bit-exact reference.
 */
#include "drm-kernels.h"

#if DTK_HAVE_SVE2

#include <arm_sve.h>
#include <string.h>

static void drm_sve2_build_xmap(int *xs, guint8 *wx, int sw, int w)
{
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
}

static inline uint32_t drm_sve2_div255_pair_scalar(uint32_t x)
{
	uint32_t y = x + 0x00800080u;
	y += (y >> 8) & 0x00ff00ffu;
	return (y >> 8) & 0x00ff00ffu;
}

static inline uint32_t drm_sve2_lerp_scalar(uint32_t a, uint32_t b, uint32_t w)
{
	uint32_t inv = 255u - w;
	uint32_t rb = (a & 0x00ff00ffu) * inv + (b & 0x00ff00ffu) * w;
	uint32_t ag = ((a >> 8) & 0x00ff00ffu) * inv +
		      ((b >> 8) & 0x00ff00ffu) * w;
	return drm_sve2_div255_pair_scalar(rb) |
	       (drm_sve2_div255_pair_scalar(ag) << 8);
}

/* Pack two half-width u16 results back into one u8 vector (same exact
 * narrowing/unzip sequence as the paint SVE2 kernels). */
static inline svuint8_t drm_sve2_pack_u8(svuint16_t lo, svuint16_t hi)
{
	return svuzp1_u8(svqxtnb_u16(lo), svqxtnb_u16(hi));
}

/* Byte-lane exact lerp matching lerp_pixel32_8: each channel byte of a and b
 * is multiplied by the 8-bit weights in 16-bit lanes and rounded with
 * (t + 128 + ((t + 128) >> 8)) >> 8. */
static inline svuint8_t drm_sve2_blend_bytes(svbool_t all8,
					     svuint8_t a, svuint8_t b,
					     svuint8_t wv, svuint8_t inv)
{
	const svbool_t all16 = svptrue_b16();
	svuint16_t al = svunpklo_u16(a), ah = svunpkhi_u16(a);
	svuint16_t bl = svunpklo_u16(b), bh = svunpkhi_u16(b);
	svuint16_t wl = svunpklo_u16(wv), wh = svunpkhi_u16(wv);
	svuint16_t il = svunpklo_u16(inv), ih = svunpkhi_u16(inv);
	svuint16_t lo = svadd_u16_x(all16, svmul_u16_x(all16, al, il),
				    svmul_u16_x(all16, bl, wl));
	svuint16_t hi = svadd_u16_x(all16, svmul_u16_x(all16, ah, ih),
				    svmul_u16_x(all16, bh, wh));
	lo = svadd_n_u16_x(all16, lo, (uint16_t)128);
	hi = svadd_n_u16_x(all16, hi, (uint16_t)128);
	lo = svadd_u16_x(all16, lo, svlsr_n_u16_x(all16, lo, 8));
	hi = svadd_u16_x(all16, hi, svlsr_n_u16_x(all16, hi, 8));
	lo = svlsr_n_u16_x(all16, lo, 8);
	hi = svlsr_n_u16_x(all16, hi, 8);
	(void)all8;
	return drm_sve2_pack_u8(lo, hi);
}

void dtk_sve2_drm_blit_nearest(guint8 *dst, uint32_t dst_pitch,
			       const DtkPaintSurface *src, int x, int y, int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
		return;
	int64_t xstep = ((int64_t)sw * 65536 + w - 1) / w;
	int64_t ystart = ((int64_t)sh * 32768 + h - 1) / h;
	int64_t ystep = ((int64_t)sh * 65536 + h - 1) / h;
	int64_t tx = ((int64_t)sw * 32768 + w - 1) / w;
	int *xs = g_new(int, (gsize)w);
	for (int xx = 0; xx < w; xx++, tx += xstep) {
		int sx = (int)(tx >> 16);
		if (sx >= sw)
			sx = sw - 1;
		if (sx < 0)
			sx = 0;
		xs[xx] = sx;
	}
	/* Precompute byte-table groups of VL/4 output pixels each.  A valid
	 * group's source columns fit in one contiguous VL-byte vector load. */
	int vl = (int)svcntb();
	int g = vl / 4;
	int ng = w / g;
	int *gbase = g_new(int, (gsize)(ng > 0 ? ng : 1));
	guint8 *gidx = g_new(guint8, (gsize)(ng > 0 ? ng : 1) * (gsize)vl);
	for (int gi = 0; gi < ng; gi++) {
		int xx = gi * g;
		int bx = xs[xx];
		gboolean ok = (bx >= 0 && bx + g <= sw);
		if (ok) {
			for (int i = 0; i < g; i++) {
				int rel = xs[xx + i] - bx;
				if (rel < 0 || rel >= g) {
					ok = FALSE;
					break;
				}
			}
		}
		gbase[gi] = ok ? bx : -1;
		if (ok) {
			for (int i = 0; i < g; i++) {
				int rel = xs[xx + i] - bx;
				for (int c = 0; c < 4; c++)
					gidx[(gsize)gi * (gsize)vl +
					     (gsize)i * 4u + (gsize)c] =
						(guint8)(rel * 4 + c);
			}
		}
	}
	const svbool_t all8 = svptrue_b8();
	int64_t ty = ystart;
	for (int yy = 0; yy < h; yy++, ty += ystep) {
		int sy = (int)(ty >> 16);
		if (sy >= sh)
			sy = sh - 1;
		if (sy < 0)
			sy = 0;
		uint8_t *drow = dst + (size_t)(y + yy) * dst_pitch + (size_t)x * 4u;
		const uint8_t *srow = src->pixels + (size_t)sy * (size_t)src->stride;
		for (int gi = 0; gi < ng; gi++) {
			int gx = gi * g;
			if (gbase[gi] < 0) {
				for (int i = 0; i < g; i++) {
					uint32_t p;
					memcpy(&p, srow + (size_t)xs[gx + i] * 4u, 4);
					memcpy(drow + (size_t)(gx + i) * 4u, &p, 4);
				}
				continue;
			}
			svuint8_t tbl = svld1_u8(all8, srow + (size_t)gbase[gi] * 4u);
			svuint8_t ix = svld1_u8(all8, gidx + (gsize)gi * (gsize)vl);
			svuint8_t o = svtbl_u8(tbl, ix);
			svst1_u8(all8, drow + (size_t)gx * 4u, o);
		}
		for (int xx = ng * g; xx < w; xx++) {
			uint32_t p;
			memcpy(&p, srow + (size_t)xs[xx] * 4u, 4);
			memcpy(drow + (size_t)xx * 4u, &p, 4);
		}
	}
	g_free(gidx);
	g_free(gbase);
	g_free(xs);
}

void dtk_sve2_drm_blit_bilinear(guint8 *dst, uint32_t dst_pitch,
				const DtkPaintSurface *src, int x, int y, int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
		return;
	int *xs = g_new(int, (gsize)w);
	guint8 *wx = g_new(guint8, (gsize)w);
	drm_sve2_build_xmap(xs, wx, sw, w);
	int vl = (int)svcntb();
	int g = vl / 4;
	int ng = w / g;
	int *gbase = g_new(int, (gsize)(ng > 0 ? ng : 1));
	guint8 *gidx = g_new(guint8, (gsize)(ng > 0 ? ng : 1) * (gsize)vl);
	guint8 *gwv = g_new(guint8, (gsize)(ng > 0 ? ng : 1) * (gsize)vl);
	for (int gi = 0; gi < ng; gi++) {
		int xx = gi * g;
		int bx = xs[xx];
		gboolean ok = (bx >= 0 && bx + g <= sw);
		if (ok) {
			for (int i = 0; i < g; i++) {
				int rel = xs[xx + i] - bx;
				if (rel < 0 || rel > g - 2) {
					ok = FALSE;
					break;
				}
			}
		}
		gbase[gi] = ok ? bx : -1;
		if (ok) {
			for (int i = 0; i < g; i++) {
				int rel = xs[xx + i] - bx;
				for (int c = 0; c < 4; c++) {
					gidx[(gsize)gi * (gsize)vl +
					     (gsize)i * 4u + (gsize)c] =
						(guint8)(rel * 4 + c);
					gwv[(gsize)gi * (gsize)vl +
					    (gsize)i * 4u + (gsize)c] = wx[xx + i];
				}
			}
		}
	}
	guint32 *hrow_mem = g_new(guint32, (gsize)w * 2u);
	guint32 *hrow[2] = { hrow_mem, hrow_mem + w };
	int cached_sy[2] = { -1, -1 };
	int64_t ty = ((int64_t)sh * 32768) / h - 32768;
	int64_t ystep = ((int64_t)sh * 65536) / h;
	const svbool_t all8 = svptrue_b8();
	int64_t ty2 = ty;
	for (int yy = 0; yy < h; yy++, ty2 += ystep) {
		int sy0;
		guint8 wy;
		if (ty2 <= 0) {
			sy0 = 0;
			wy = 0;
		} else {
			int64_t iy = ty2 >> 16;
			if (iy >= (int64_t)(sh - 1)) {
				sy0 = sh - 1;
				wy = 0;
			} else {
				sy0 = (int)iy;
				uint32_t f = (uint32_t)(ty2 & 0xffffu);
				wy = (guint8)((f * 255u + 32768u) >> 16);
			}
		}
		int sy1 = sy0 < sh - 1 ? sy0 + 1 : sy0;
		for (int k = 0; k < 2; k++) {
			int need = k == 0 ? sy0 : sy1;
			if (cached_sy[k] == need)
				continue;
			const uint32_t *srow = (const uint32_t *)(const void *)(
				src->pixels + (size_t)need * (size_t)src->stride);
			uint32_t *out = hrow[k];
			for (int gi = 0; gi < ng; gi++) {
				int gx = gi * g;
				if (gbase[gi] < 0) {
					for (int i = 0; i < g; i++) {
						int xx = gx + i;
						int sxi = xs[xx];
						uint32_t wv = wx[xx];
						uint32_t p0 = srow[sxi];
						out[xx] = wv == 0 ? p0 :
							drm_sve2_lerp_scalar(p0, srow[sxi + 1], wv);
					}
					continue;
				}
				svuint8_t tbl = svld1_u8(all8,
					(const uint8_t *)(const void *)(srow + gbase[gi]));
				svuint8_t idx = svld1_u8(all8, gidx +
					(gsize)gi * (gsize)vl);
				svuint8_t p0 = svtbl_u8(tbl, idx);
				svuint8_t p1 = svtbl_u8(tbl, svadd_n_u8_x(all8, idx, 4));
				svuint8_t wv = svld1_u8(all8, gwv +
					(gsize)gi * (gsize)vl);
				svuint8_t inv = svsubr_n_u8_x(all8, wv, 255);
				svuint8_t o = drm_sve2_blend_bytes(all8, p0, p1, wv, inv);
				svst1_u8(all8, (uint8_t *)(void *)(out + gx), o);
			}
			for (int xx = ng * g; xx < w; xx++) {
				int sxi = xs[xx];
				uint32_t wv = wx[xx];
				uint32_t p0 = srow[sxi];
				out[xx] = wv == 0 ? p0 :
					  drm_sve2_lerp_scalar(p0, srow[sxi + 1], wv);
			}
			cached_sy[k] = need;
		}
		uint8_t *drow = dst + (size_t)(y + yy) * dst_pitch + (size_t)x * 4u;
		const uint32_t *r0 = hrow[0];
		if (wy == 0) {
			memcpy(drow, r0, (size_t)w * sizeof(guint32));
		} else {
			const uint32_t *r1 = hrow[1];
			svuint8_t wv = svdup_n_u8(wy);
			svuint8_t inv = svsubr_n_u8_x(all8, wv, 255);
			int nbytes = w * 4;
			for (int by = 0; by < nbytes; by += vl) {
				svbool_t pg = svwhilelt_b8_s32(by, nbytes);
				svuint8_t a = svld1_u8(pg, (const uint8_t *)(const void *)r0 + by);
				svuint8_t b = svld1_u8(pg, (const uint8_t *)(const void *)r1 + by);
				svuint8_t o = drm_sve2_blend_bytes(all8, a, b, wv, inv);
				svst1_u8(pg, drow + by, o);
			}
		}
	}
	g_free(gwv);
	g_free(gidx);
	g_free(gbase);
	g_free(hrow_mem);
	g_free(wx);
	g_free(xs);
}

int dtk_drm_sve2_vector_bytes(void)
{
	if (!dtk_arch_cpu_has_sve2())
		return 0;
	return (int)svcntb();
}

#endif /* DTK_HAVE_SVE2 */
