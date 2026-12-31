/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared x86 DRM scaling kernel implementation template.
 *
 * Instantiated by x86_64 SSE2/SSSE3/SSE4.1/AVX2 TUs and by the x86_32
 * compile-time SSE2+ TU.  The including file defines DTK_X86_DRM_FN(name)
 * and includes drm-kernels.h first.  Scalar mapping/lerp in drm-helpers.c
 * remains the bit-exact reference.
 */
#ifndef DTK_DRM_X86_IMPL_H
#define DTK_DRM_X86_IMPL_H

#include <string.h>
#include <emmintrin.h>
#if defined(__SSSE3__)
#include <tmmintrin.h>
#endif
#if defined(__SSE4_1__)
#include <smmintrin.h>
#endif
#if defined(__AVX2__)
#include <immintrin.h>
#endif

#ifndef DTK_X86_DRM_FN
#error "DTK_X86_DRM_FN must be defined before including drm-x86-impl.h"
#endif

void DTK_X86_DRM_FN(nearest)(guint8 *dst, uint32_t dst_pitch,
			    const DtkPaintSurface *src, int x, int y, int w, int h);
void DTK_X86_DRM_FN(bilinear)(guint8 *dst, uint32_t dst_pitch,
			     const DtkPaintSurface *src, int x, int y, int w, int h);

static inline uint32_t dx_load32(const guint8 *p)
{
	uint32_t v;
	memcpy(&v, p, sizeof(v));
	return v;
}

static inline void dx_store32(guint8 *p, uint32_t v)
{
	memcpy(p, &v, sizeof(v));
}

static inline uint32_t dx_lerp_scalar(uint32_t a, uint32_t b, uint32_t w)
{
	uint32_t inv = 255u - w;
	uint32_t rb = (a & 0x00ff00ffu) * inv + (b & 0x00ff00ffu) * w;
	uint32_t ag = ((a >> 8) & 0x00ff00ffu) * inv +
		      ((b >> 8) & 0x00ff00ffu) * w;
	uint32_t yr = rb + 0x00800080u;
	yr += (yr >> 8) & 0x00ff00ffu;
	yr = (yr >> 8) & 0x00ff00ffu;
	uint32_t yg = ag + 0x00800080u;
	yg += (yg >> 8) & 0x00ff00ffu;
	yg = (yg >> 8) & 0x00ff00ffu;
	return yr | (yg << 8);
}

static inline __m128i dx_blend4_sse(__m128i a, __m128i b, __m128i wlo, __m128i whi,
				    __m128i ilo, __m128i ihi)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i c128 = _mm_set1_epi16(128);
	__m128i alo = _mm_unpacklo_epi8(a, zero);
	__m128i ahi = _mm_unpackhi_epi8(a, zero);
	__m128i blo = _mm_unpacklo_epi8(b, zero);
	__m128i bhi = _mm_unpackhi_epi8(b, zero);
	__m128i lo = _mm_add_epi16(_mm_mullo_epi16(alo, ilo),
				   _mm_mullo_epi16(blo, wlo));
	__m128i hi = _mm_add_epi16(_mm_mullo_epi16(ahi, ihi),
				   _mm_mullo_epi16(bhi, whi));
	lo = _mm_add_epi16(lo, c128);
	hi = _mm_add_epi16(hi, c128);
	lo = _mm_add_epi16(lo, _mm_srli_epi16(lo, 8));
	hi = _mm_add_epi16(hi, _mm_srli_epi16(hi, 8));
	lo = _mm_srli_epi16(lo, 8);
	hi = _mm_srli_epi16(hi, 8);
	return _mm_packus_epi16(lo, hi);
}

#ifdef __AVX2__
static inline __m256i dx_blend8_avx2(__m256i a, __m256i b, __m256i w,
				     __m256i inv)
{
	const __m256i zero = _mm256_setzero_si256();
	const __m256i c128 = _mm256_set1_epi16(128);
	__m256i alo = _mm256_unpacklo_epi8(a, zero);
	__m256i ahi = _mm256_unpackhi_epi8(a, zero);
	__m256i blo = _mm256_unpacklo_epi8(b, zero);
	__m256i bhi = _mm256_unpackhi_epi8(b, zero);
	__m256i lo = _mm256_add_epi16(_mm256_mullo_epi16(alo, inv),
				      _mm256_mullo_epi16(blo, w));
	__m256i hi = _mm256_add_epi16(_mm256_mullo_epi16(ahi, inv),
				      _mm256_mullo_epi16(bhi, w));
	lo = _mm256_add_epi16(lo, c128);
	hi = _mm256_add_epi16(hi, c128);
	lo = _mm256_add_epi16(lo, _mm256_srli_epi16(lo, 8));
	hi = _mm256_add_epi16(hi, _mm256_srli_epi16(hi, 8));
	lo = _mm256_srli_epi16(lo, 8);
	hi = _mm256_srli_epi16(hi, 8);
	return _mm256_packus_epi16(lo, hi);
}
#endif

void DTK_X86_DRM_FN(nearest)(guint8 *dst, uint32_t dst_pitch,
				    const DtkPaintSurface *src, int x, int y,
				    int w, int h)
{
	const int sw = src->width;
	const int sh = src->height;
	if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
		return;
	int64_t xstep = ((int64_t)sw * 65536 + w - 1) / w;
	int64_t ystart = ((int64_t)sh * 32768 + h - 1) / h;
	int64_t ystep = ((int64_t)sh * 65536 + h - 1) / h;
	int *xs = g_new(int, (gsize)w);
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
#if defined(__SSSE3__)
	typedef struct {
		int base_x;
		__m128i idx;
	} DxNearestGroup;
	int n_groups = w / 4;
	DxNearestGroup *groups = g_new0(DxNearestGroup,
					(gsize)(n_groups > 0 ? n_groups : 1));
	for (int gi = 0; gi < n_groups; gi++) {
		int xx = gi * 4;
		int base_x = xs[xx];
		DxNearestGroup *g = &groups[gi];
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
		g->idx = _mm_loadu_si128((const __m128i *)(const void *)idx);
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
		for (int gi = 0; gi < n_groups; gi++) {
			const DxNearestGroup *g = &groups[gi];
			int xx = gi * 4;
			if (g->base_x < 0) {
				for (int i = 0; i < 4; i++)
					dx_store32(drow + (size_t)(xx + i) * 4u,
						   dx_load32(srow + (size_t)xs[xx + i] * 4u));
				continue;
			}
			__m128i srcv = _mm_loadu_si128(
				(const __m128i *)(const void *)(srow +
							       (size_t)g->base_x * 4u));
			_mm_storeu_si128((__m128i *)(void *)(drow + (size_t)xx * 4u),
					 _mm_shuffle_epi8(srcv, g->idx));
		}
		for (int xx = n_groups * 4; xx < w; xx++)
			dx_store32(drow + (size_t)xx * 4u,
				   dx_load32(srow + (size_t)xs[xx] * 4u));
	}
	g_free(groups);
#else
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
		for (; xx + 4 <= w; xx += 4) {
			uint32_t p0 = dx_load32(srow + (size_t)xs[xx + 0] * 4u);
			uint32_t p1 = dx_load32(srow + (size_t)xs[xx + 1] * 4u);
			uint32_t p2 = dx_load32(srow + (size_t)xs[xx + 2] * 4u);
			uint32_t p3 = dx_load32(srow + (size_t)xs[xx + 3] * 4u);
			__m128i v = _mm_setr_epi32((int)p0, (int)p1, (int)p2, (int)p3);
			_mm_storeu_si128((__m128i *)(void *)(drow + (size_t)xx * 4u),
					 v);
		}
		for (; xx < w; xx++)
			dx_store32(drow + (size_t)xx * 4u,
				   dx_load32(srow + (size_t)xs[xx] * 4u));
	}
#endif
	g_free(xs);
}

void DTK_X86_DRM_FN(bilinear)(guint8 *dst, uint32_t dst_pitch,
				     const DtkPaintSurface *src, int x, int y,
				     int w, int h)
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
	const __m128i zero = _mm_setzero_si128();
#if defined(__SSSE3__)
	typedef struct {
		int base_x;
		__m128i idx;
		__m128i wlo;
		__m128i whi;
		__m128i ilo;
		__m128i ihi;
	} DxBilinearGroup;
	int n_groups = w / 4;
	DxBilinearGroup *groups = g_new0(DxBilinearGroup,
					 (gsize)(n_groups > 0 ? n_groups : 1));
	for (int gi = 0; gi < n_groups; gi++) {
		int xx = gi * 4;
		int base_x = xs[xx];
		DxBilinearGroup *g = &groups[gi];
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
		g->idx = _mm_loadu_si128((const __m128i *)(const void *)idx);
		__m128i wv128 = _mm_loadu_si128((const __m128i *)(const void *)wv);
		__m128i iv128 = _mm_sub_epi8(_mm_set1_epi8((char)0xff), wv128);
		g->wlo = _mm_unpacklo_epi8(wv128, zero);
		g->whi = _mm_unpackhi_epi8(wv128, zero);
		g->ilo = _mm_unpacklo_epi8(iv128, zero);
		g->ihi = _mm_unpackhi_epi8(iv128, zero);
	}
#endif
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
#if defined(__SSSE3__)
			const __m128i four = _mm_set1_epi8(4);
			for (int gi = 0; gi < n_groups; gi++) {
				xx = gi * 4;
				const DxBilinearGroup *g = &groups[gi];
				if (g->base_x < 0) {
					for (int i = 0; i < 4; i++) {
						int sxi = xs[xx + i];
						uint32_t wv = wx[xx + i];
						uint32_t p0 = srow[sxi];
						out[xx + i] = wv == 0 ? p0 :
							dx_lerp_scalar(p0, srow[sxi + 1], wv);
					}
					continue;
				}
				__m128i srcv = _mm_loadu_si128(
					(const __m128i *)(const void *)(srow + g->base_x));
				__m128i p0 = _mm_shuffle_epi8(srcv, g->idx);
				__m128i p1 = _mm_shuffle_epi8(
					srcv, _mm_add_epi8(g->idx, four));
				__m128i o = dx_blend4_sse(p0, p1, g->wlo, g->whi,
							  g->ilo, g->ihi);
				_mm_storeu_si128((__m128i *)(void *)(out + xx), o);
			}
			xx = n_groups * 4;
#endif
			for (; xx + 4 <= w; xx += 4) {
				uint32_t p0v[4], p1v[4];
				guint8 wb[16], ib[16];
				for (int i = 0; i < 4; i++) {
					int sxi = xs[xx + i];
					uint32_t wv = wx[xx + i];
					uint32_t p0 = srow[sxi];
					p0v[i] = p0;
					p1v[i] = wv == 0 ? p0 : srow[sxi + 1];
					for (int c = 0; c < 4; c++) {
						wb[i * 4 + c] = (guint8)wv;
						ib[i * 4 + c] = (guint8)(255u - wv);
					}
				}
				__m128i wv128 = _mm_loadu_si128(
					(const __m128i *)(const void *)wb);
				__m128i iv128 = _mm_loadu_si128(
					(const __m128i *)(const void *)ib);
				__m128i wlo = _mm_unpacklo_epi8(wv128, zero);
				__m128i whi = _mm_unpackhi_epi8(wv128, zero);
				__m128i ilo = _mm_unpacklo_epi8(iv128, zero);
				__m128i ihi = _mm_unpackhi_epi8(iv128, zero);
				__m128i a = _mm_loadu_si128(
					(const __m128i *)(const void *)p0v);
				__m128i b = _mm_loadu_si128(
					(const __m128i *)(const void *)p1v);
				__m128i o = dx_blend4_sse(a, b, wlo, whi, ilo, ihi);
				_mm_storeu_si128((__m128i *)(void *)(out + xx), o);
			}
			for (; xx < w; xx++) {
				int sxi = xs[xx];
				uint32_t wv = wx[xx];
				uint32_t p0 = srow[sxi];
				out[xx] = wv == 0 ? p0 :
						    dx_lerp_scalar(p0, srow[sxi + 1], wv);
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
#ifdef __AVX2__
			__m256i wv256 = _mm256_set1_epi16((short)wy);
			__m256i iv256 = _mm256_set1_epi16((short)(255 - wy));
			for (; xx + 8 <= w; xx += 8) {
				__m256i a = _mm256_loadu_si256(
					(const __m256i *)(const void *)(r0 + xx));
				__m256i b = _mm256_loadu_si256(
					(const __m256i *)(const void *)(r1 + xx));
				__m256i o = dx_blend8_avx2(a, b, wv256, iv256);
				_mm256_storeu_si256(
					(__m256i *)(void *)(drow + (size_t)xx * 4u), o);
			}
#endif
			__m128i wlo = _mm_set1_epi16((short)wy);
			__m128i ilo = _mm_set1_epi16((short)(255 - wy));
			for (; xx + 4 <= w; xx += 4) {
				__m128i a = _mm_loadu_si128(
					(const __m128i *)(const void *)(r0 + xx));
				__m128i b = _mm_loadu_si128(
					(const __m128i *)(const void *)(r1 + xx));
				__m128i o = dx_blend4_sse(a, b, wlo, wlo, ilo, ilo);
				_mm_storeu_si128(
					(__m128i *)(void *)(drow + (size_t)xx * 4u), o);
			}
			for (; xx < w; xx++) {
				uint32_t p = dx_lerp_scalar(r0[xx], r1[xx], wy);
				dx_store32(drow + (size_t)xx * 4u, p);
			}
		}
	}
#if defined(__SSSE3__)
	g_free(groups);
#endif
	g_free(hrow_mem);
	g_free(wx);
	g_free(xs);
}

#undef DTK_X86_DRM_FN
#endif /* DTK_DRM_X86_IMPL_H */
