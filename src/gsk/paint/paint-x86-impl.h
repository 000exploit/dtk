/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared x86 paint kernel implementation template.
 *
 * Included by the x86_64 SSE2/SSSE3/SSE4.1/AVX2 translation units and by
 * the x86_32 compile-time SSE2+ translation units.  The including file
 * defines DTK_X86_PAINT_FN(name) to give the six exported kernels its
 * architecture/ISA-specific symbol prefix.  Compiler target flags decide
 * whether the AVX2 (__AVX2__), SSE4.1 (__SSE4_1__) or SSSE3 (__SSSE3__)
 * paths are emitted.  The scalar formulas in paint.c remain canonical.
 */
#ifndef DTK_PAINT_X86_IMPL_H
#define DTK_PAINT_X86_IMPL_H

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

#ifndef DTK_X86_PAINT_FN
#error "DTK_X86_PAINT_FN must be defined before including paint-x86-impl.h"
#endif

void DTK_X86_PAINT_FN(fill_span_opaque)(guint32 *dst, int count, guint32 color);
void DTK_X86_PAINT_FN(blend_span_uniform)(guint32 *dst, int count, guint32 argb, guint32 cov);
void DTK_X86_PAINT_FN(glyph_row_blit)(guint32 *dst, guint8 bits, guint32 color);
void DTK_X86_PAINT_FN(blend_glyph_row_opaque)(guint32 *dst, const guint8 *cov, int count, guint32 argb);
void DTK_X86_PAINT_FN(blend_premul_span_255)(guint32 *dst, const guint32 *src, int count);
void DTK_X86_PAINT_FN(blend_premul_span_alpha)(guint32 *dst, const guint32 *src, int count, guint32 alpha);

static inline guint32 px_mul255_scalar(guint32 a, guint32 b)
{
	guint32 t = a * b + 128u;
	return (t + (t >> 8)) >> 8;
}

static inline guint32 px_blend_over_scalar(guint32 dst, guint32 argb, guint32 cov)
{
	guint32 sa = px_mul255_scalar(argb >> 24, cov);
	if (sa == 0)
		return dst;
	guint32 sr = px_mul255_scalar((argb >> 16) & 0xffu, sa);
	guint32 sg = px_mul255_scalar((argb >> 8) & 0xffu, sa);
	guint32 sb = px_mul255_scalar(argb & 0xffu, sa);
	if (sa == 255)
		return (sa << 24) | (sr << 16) | (sg << 8) | sb;
	guint32 inv = 255u - sa;
	guint32 dr = (dst >> 16) & 0xffu;
	guint32 dg = (dst >> 8) & 0xffu;
	guint32 db = dst & 0xffu;
	guint32 da = dst >> 24;
	guint32 or_ = sr + px_mul255_scalar(dr, inv);
	guint32 og = sg + px_mul255_scalar(dg, inv);
	guint32 ob = sb + px_mul255_scalar(db, inv);
	guint32 oa = sa + px_mul255_scalar(da, inv);
	return (oa << 24) | (or_ << 16) | (og << 8) | ob;
}

static inline void px_blend_glyph_opaque_scalar(guint32 *dst, const guint8 *cov,
						int count, guint32 argb)
{
	guint32 opaque = argb | 0xff000000u;
	for (int i = 0; i < count; i++) {
		guint32 c = cov[i];
		if (c == 255)
			dst[i] = opaque;
		else if (c != 0)
			dst[i] = px_blend_over_scalar(dst[i], opaque, c);
	}
}

static inline void px_premul_span_255_scalar(guint32 *dst, const guint32 *src, int count)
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
		guint32 orr = sr + px_mul255_scalar(dr, inv);
		guint32 og = sg + px_mul255_scalar(dg, inv);
		guint32 ob = sb + px_mul255_scalar(db, inv);
		guint32 oa = sa + px_mul255_scalar(da, inv);
		dst[i] = (oa << 24) | (orr << 16) | (og << 8) | ob;
	}
}

static inline void px_premul_span_alpha_scalar(guint32 *dst, const guint32 *src,
					       int count, guint32 alpha)
{
	for (int i = 0; i < count; i++) {
		guint32 sp = src[i];
		guint32 sa = px_mul255_scalar(sp >> 24, alpha);
		guint32 inv = 255u - sa;
		guint32 sr = px_mul255_scalar((sp >> 16) & 0xffu, alpha);
		guint32 sg = px_mul255_scalar((sp >> 8) & 0xffu, alpha);
		guint32 sb = px_mul255_scalar(sp & 0xffu, alpha);
		guint32 d = dst[i];
		guint32 dr = (d >> 16) & 0xffu;
		guint32 dg = (d >> 8) & 0xffu;
		guint32 db = d & 0xffu;
		guint32 da = d >> 24;
		guint32 orr = sr + px_mul255_scalar(dr, inv);
		guint32 og = sg + px_mul255_scalar(dg, inv);
		guint32 ob = sb + px_mul255_scalar(db, inv);
		guint32 oa = sa + px_mul255_scalar(da, inv);
		dst[i] = (oa << 24) | (orr << 16) | (og << 8) | ob;
	}
}

static inline __m128i px_mul255_epi16(__m128i v, __m128i k)
{
	__m128i t = _mm_mullo_epi16(v, k);
	t = _mm_add_epi16(t, _mm_set1_epi16(128));
	t = _mm_add_epi16(t, _mm_srli_epi16(t, 8));
	return _mm_srli_epi16(t, 8);
}

/* Given four packed pixels in @sp, produce per-channel 16-bit alpha vectors
 * for pixels 0/1 (lo) and 2/3 (hi), optionally scaling alpha by @scale. */
static inline void px_alpha_vecs(__m128i sp, guint32 scale, __m128i *lo, __m128i *hi)
{
	__m128i a32 = _mm_srli_epi32(sp, 24);
	__m128i a16 = _mm_packs_epi32(a32, a32);
	if (scale != 255u)
		a16 = px_mul255_epi16(a16, _mm_set1_epi16((short)scale));
	__m128i t = _mm_unpacklo_epi16(a16, a16);
	*lo = _mm_unpacklo_epi16(t, t);
	*hi = _mm_unpackhi_epi16(t, t);
}

#ifdef __AVX2__
static inline __m256i px_mul255_epi16_256(__m256i v, __m256i k)
{
	__m256i t = _mm256_mullo_epi16(v, k);
	t = _mm256_add_epi16(t, _mm256_set1_epi16(128));
	t = _mm256_add_epi16(t, _mm256_srli_epi16(t, 8));
	return _mm256_srli_epi16(t, 8);
}

static inline __m256i px_combine128(__m128i lo, __m128i hi)
{
	return _mm256_inserti128_si256(_mm256_castsi128_si256(lo), hi, 1);
}
#endif

void DTK_X86_PAINT_FN(fill_span_opaque)(guint32 *dst, int count, guint32 color)
{
	int i = 0;
#ifdef __AVX2__
	__m256i v = _mm256_set1_epi32((int)color);
	for (; i + 32 <= count; i += 32) {
		_mm256_storeu_si256((__m256i *)(void *)(dst + i), v);
		_mm256_storeu_si256((__m256i *)(void *)(dst + i + 8), v);
		_mm256_storeu_si256((__m256i *)(void *)(dst + i + 16), v);
		_mm256_storeu_si256((__m256i *)(void *)(dst + i + 24), v);
	}
	for (; i + 8 <= count; i += 8)
		_mm256_storeu_si256((__m256i *)(void *)(dst + i), v);
#else
	__m128i v = _mm_set1_epi32((int)color);
	for (; i + 16 <= count; i += 16) {
		_mm_storeu_si128((__m128i *)(void *)(dst + i), v);
		_mm_storeu_si128((__m128i *)(void *)(dst + i + 4), v);
		_mm_storeu_si128((__m128i *)(void *)(dst + i + 8), v);
		_mm_storeu_si128((__m128i *)(void *)(dst + i + 12), v);
	}
	for (; i + 4 <= count; i += 4)
		_mm_storeu_si128((__m128i *)(void *)(dst + i), v);
#endif
	for (; i < count; i++)
		dst[i] = color;
}

void DTK_X86_PAINT_FN(blend_span_uniform)(guint32 *dst, int count, guint32 argb,
						 guint32 cov)
{
	guint32 sa = px_mul255_scalar(argb >> 24, cov);
	if (sa == 0)
		return;
	guint32 sr = px_mul255_scalar((argb >> 16) & 0xffu, sa);
	guint32 sg = px_mul255_scalar((argb >> 8) & 0xffu, sa);
	guint32 sb = px_mul255_scalar(argb & 0xffu, sa);
	if (sa == 255) {
		guint32 color = (0xffu << 24) | (sr << 16) | (sg << 8) | sb;
		int i = 0;
#ifdef __AVX2__
		__m256i v = _mm256_set1_epi32((int)color);
		for (; i + 8 <= count; i += 8)
			_mm256_storeu_si256((__m256i *)(void *)(dst + i), v);
#else
		__m128i v = _mm_set1_epi32((int)color);
		for (; i + 4 <= count; i += 4)
			_mm_storeu_si128((__m128i *)(void *)(dst + i), v);
#endif
		for (; i < count; i++)
			dst[i] = color;
		return;
	}
	guint32 inv = 255u - sa;
	int i = 0;
#ifdef __AVX2__
	__m256i zero = _mm256_setzero_si256();
	__m256i src = _mm256_setr_epi16((short)sb, (short)sg, (short)sr, (short)sa,
					(short)sb, (short)sg, (short)sr, (short)sa,
					(short)sb, (short)sg, (short)sr, (short)sa,
					(short)sb, (short)sg, (short)sr, (short)sa);
	__m256i invv = _mm256_set1_epi16((short)inv);
	for (; i + 8 <= count; i += 8) {
		__m256i d = _mm256_loadu_si256((const __m256i *)(const void *)(dst + i));
		__m256i dlo = _mm256_unpacklo_epi8(d, zero);
		__m256i dhi = _mm256_unpackhi_epi8(d, zero);
		__m256i olo = _mm256_add_epi16(src, px_mul255_epi16_256(dlo, invv));
		__m256i ohi = _mm256_add_epi16(src, px_mul255_epi16_256(dhi, invv));
		__m256i o = _mm256_packus_epi16(olo, ohi);
		_mm256_storeu_si256((__m256i *)(void *)(dst + i), o);
	}
#else
	__m128i zero = _mm_setzero_si128();
	__m128i src = _mm_setr_epi16((short)sb, (short)sg, (short)sr, (short)sa,
				     (short)sb, (short)sg, (short)sr, (short)sa);
	__m128i invv = _mm_set1_epi16((short)inv);
	for (; i + 4 <= count; i += 4) {
		__m128i d = _mm_loadu_si128((const __m128i *)(const void *)(dst + i));
		__m128i dlo = _mm_unpacklo_epi8(d, zero);
		__m128i dhi = _mm_unpackhi_epi8(d, zero);
		__m128i olo = _mm_add_epi16(src, px_mul255_epi16(dlo, invv));
		__m128i ohi = _mm_add_epi16(src, px_mul255_epi16(dhi, invv));
		__m128i o = _mm_packus_epi16(olo, ohi);
		_mm_storeu_si128((__m128i *)(void *)(dst + i), o);
	}
#endif
	for (; i < count; i++)
		dst[i] = px_blend_over_scalar(dst[i], argb, cov);
}

void DTK_X86_PAINT_FN(glyph_row_blit)(guint32 *dst, guint8 bits, guint32 color)
{
	if (!bits)
		return;
	const __m128i m0 = _mm_setr_epi8(
		0x80, 0x80, 0x80, 0x80, 0x40, 0x40, 0x40, 0x40,
		0x20, 0x20, 0x20, 0x20, 0x10, 0x10, 0x10, 0x10);
	const __m128i m1 = _mm_setr_epi8(
		0x08, 0x08, 0x08, 0x08, 0x04, 0x04, 0x04, 0x04,
		0x02, 0x02, 0x02, 0x02, 0x01, 0x01, 0x01, 0x01);
#ifdef __AVX2__
	__m256i bv = _mm256_set1_epi8((char)bits);
	__m256i masks = px_combine128(m0, m1);
	__m256i mask = _mm256_cmpeq_epi8(_mm256_and_si256(bv, masks), masks);
	__m256i c = _mm256_set1_epi32((int)color);
	__m256i d = _mm256_loadu_si256((const __m256i *)(const void *)dst);
	__m256i o = _mm256_or_si256(_mm256_and_si256(mask, c),
				    _mm256_andnot_si256(mask, d));
	_mm256_storeu_si256((__m256i *)(void *)dst, o);
#else
	__m128i bv = _mm_set1_epi8((char)bits);
	__m128i sel = _mm_cmpeq_epi8(_mm_and_si128(bv, m0), m0);
	__m128i c = _mm_set1_epi32((int)color);
	__m128i d = _mm_loadu_si128((const __m128i *)(const void *)dst);
#if defined(__SSE4_1__)
	__m128i o = _mm_blendv_epi8(d, c, sel);
#else
	__m128i o = _mm_or_si128(_mm_and_si128(sel, c), _mm_andnot_si128(sel, d));
#endif
	_mm_storeu_si128((__m128i *)(void *)dst, o);
	sel = _mm_cmpeq_epi8(_mm_and_si128(bv, m1), m1);
	d = _mm_loadu_si128((const __m128i *)(const void *)(dst + 4));
#if defined(__SSE4_1__)
	o = _mm_blendv_epi8(d, c, sel);
#else
	o = _mm_or_si128(_mm_and_si128(sel, c), _mm_andnot_si128(sel, d));
#endif
	_mm_storeu_si128((__m128i *)(void *)(dst + 4), o);
#endif
}

void DTK_X86_PAINT_FN(blend_glyph_row_opaque)(guint32 *dst, const guint8 *cov,
						     int count, guint32 argb)
{
	guint32 cb = argb & 0xffu;
	guint32 cg = (argb >> 8) & 0xffu;
	guint32 cr = (argb >> 16) & 0xffu;
	if (count <= 0)
		return;
	const __m128i zero = _mm_setzero_si128();
	const __m128i c255 = _mm_set1_epi16(255);
	const __m128i fgbase = _mm_setr_epi16((short)cb, (short)cg, (short)cr, 255,
					      (short)cb, (short)cg, (short)cr, 255);
	int i = 0;
	for (; i + 4 <= count; i += 4) {
		guint32 c4;
		memcpy(&c4, cov + i, 4);
		__m128i c16 = _mm_unpacklo_epi8(_mm_cvtsi32_si128((int)c4), zero);
		__m128i x = _mm_unpacklo_epi16(c16, c16);
		__m128i clo = _mm_unpacklo_epi16(x, x);
		__m128i chi = _mm_unpackhi_epi16(x, x);
		__m128i invlo = _mm_sub_epi16(c255, clo);
		__m128i invhi = _mm_sub_epi16(c255, chi);
		__m128i d = _mm_loadu_si128((const __m128i *)(const void *)(dst + i));
		__m128i dlo = _mm_unpacklo_epi8(d, zero);
		__m128i dhi = _mm_unpackhi_epi8(d, zero);
		__m128i olo = _mm_add_epi16(px_mul255_epi16(clo, fgbase),
					    px_mul255_epi16(dlo, invlo));
		__m128i ohi = _mm_add_epi16(px_mul255_epi16(chi, fgbase),
					    px_mul255_epi16(dhi, invhi));
		_mm_storeu_si128((__m128i *)(void *)(dst + i),
				 _mm_packus_epi16(olo, ohi));
	}
	for (; i < count; i++) {
		guint32 c = cov[i];
		if (c == 255)
			dst[i] = argb | 0xff000000u;
		else if (c != 0)
			dst[i] = px_blend_over_scalar(dst[i], argb | 0xff000000u, c);
	}
}

void DTK_X86_PAINT_FN(blend_premul_span_255)(guint32 *dst, const guint32 *src,
						    int count)
{
	int i = 0;
#ifdef __AVX2__
	__m256i zero = _mm256_setzero_si256();
	__m256i c255 = _mm256_set1_epi16(255);
	for (; i + 8 <= count; i += 8) {
		__m256i sp = _mm256_loadu_si256(
			(const __m256i *)(const void *)(src + i));
		__m256i dp = _mm256_loadu_si256(
			(const __m256i *)(const void *)(dst + i));
		__m128i sp0 = _mm256_castsi256_si128(sp);
		__m128i sp1 = _mm256_extracti128_si256(sp, 1);
		__m128i alo0, ahi0, alo1, ahi1;
		px_alpha_vecs(sp0, 255, &alo0, &ahi0);
		px_alpha_vecs(sp1, 255, &alo1, &ahi1);
		__m256i alo = px_combine128(alo0, alo1);
		__m256i ahi = px_combine128(ahi0, ahi1);
		__m256i invlo = _mm256_sub_epi16(c255, alo);
		__m256i invhi = _mm256_sub_epi16(c255, ahi);
		__m256i slo = _mm256_unpacklo_epi8(sp, zero);
		__m256i shi = _mm256_unpackhi_epi8(sp, zero);
		__m256i dlo = _mm256_unpacklo_epi8(dp, zero);
		__m256i dhi = _mm256_unpackhi_epi8(dp, zero);
		__m256i olo = _mm256_add_epi16(slo, px_mul255_epi16_256(dlo, invlo));
		__m256i ohi = _mm256_add_epi16(shi, px_mul255_epi16_256(dhi, invhi));
		_mm256_storeu_si256((__m256i *)(void *)(dst + i),
				    _mm256_packus_epi16(olo, ohi));
	}
#else
	__m128i zero = _mm_setzero_si128();
	__m128i c255 = _mm_set1_epi16(255);
	for (; i + 4 <= count; i += 4) {
		__m128i sp = _mm_loadu_si128((const __m128i *)(const void *)(src + i));
		__m128i dp = _mm_loadu_si128((const __m128i *)(const void *)(dst + i));
		__m128i alo, ahi;
		px_alpha_vecs(sp, 255, &alo, &ahi);
		__m128i invlo = _mm_sub_epi16(c255, alo);
		__m128i invhi = _mm_sub_epi16(c255, ahi);
		__m128i slo = _mm_unpacklo_epi8(sp, zero);
		__m128i shi = _mm_unpackhi_epi8(sp, zero);
		__m128i dlo = _mm_unpacklo_epi8(dp, zero);
		__m128i dhi = _mm_unpackhi_epi8(dp, zero);
		__m128i olo = _mm_add_epi16(slo, px_mul255_epi16(dlo, invlo));
		__m128i ohi = _mm_add_epi16(shi, px_mul255_epi16(dhi, invhi));
		_mm_storeu_si128((__m128i *)(void *)(dst + i),
				 _mm_packus_epi16(olo, ohi));
	}
#endif
	if (i < count)
		px_premul_span_255_scalar(dst + i, src + i, count - i);
}

void DTK_X86_PAINT_FN(blend_premul_span_alpha)(guint32 *dst, const guint32 *src,
						       int count, guint32 alpha)
{
	int i = 0;
#ifdef __AVX2__
	__m256i zero = _mm256_setzero_si256();
	__m256i c255 = _mm256_set1_epi16(255);
	__m256i av = _mm256_set1_epi16((short)alpha);
	for (; i + 8 <= count; i += 8) {
		__m256i sp = _mm256_loadu_si256(
			(const __m256i *)(const void *)(src + i));
		__m256i dp = _mm256_loadu_si256(
			(const __m256i *)(const void *)(dst + i));
		__m128i sp0 = _mm256_castsi256_si128(sp);
		__m128i sp1 = _mm256_extracti128_si256(sp, 1);
		__m128i alo0, ahi0, alo1, ahi1;
		px_alpha_vecs(sp0, alpha, &alo0, &ahi0);
		px_alpha_vecs(sp1, alpha, &alo1, &ahi1);
		__m256i alo = px_combine128(alo0, alo1);
		__m256i ahi = px_combine128(ahi0, ahi1);
		__m256i invlo = _mm256_sub_epi16(c255, alo);
		__m256i invhi = _mm256_sub_epi16(c255, ahi);
		__m256i slo = _mm256_unpacklo_epi8(sp, zero);
		__m256i shi = _mm256_unpackhi_epi8(sp, zero);
		slo = px_mul255_epi16_256(slo, av);
		shi = px_mul255_epi16_256(shi, av);
		__m256i dlo = _mm256_unpacklo_epi8(dp, zero);
		__m256i dhi = _mm256_unpackhi_epi8(dp, zero);
		__m256i olo = _mm256_add_epi16(slo, px_mul255_epi16_256(dlo, invlo));
		__m256i ohi = _mm256_add_epi16(shi, px_mul255_epi16_256(dhi, invhi));
		_mm256_storeu_si256((__m256i *)(void *)(dst + i),
				    _mm256_packus_epi16(olo, ohi));
	}
#else
	__m128i zero = _mm_setzero_si128();
	__m128i c255 = _mm_set1_epi16(255);
	__m128i av = _mm_set1_epi16((short)alpha);
	for (; i + 4 <= count; i += 4) {
		__m128i sp = _mm_loadu_si128((const __m128i *)(const void *)(src + i));
		__m128i dp = _mm_loadu_si128((const __m128i *)(const void *)(dst + i));
		__m128i alo, ahi;
		px_alpha_vecs(sp, alpha, &alo, &ahi);
		__m128i invlo = _mm_sub_epi16(c255, alo);
		__m128i invhi = _mm_sub_epi16(c255, ahi);
		__m128i slo = px_mul255_epi16(_mm_unpacklo_epi8(sp, zero), av);
		__m128i shi = px_mul255_epi16(_mm_unpackhi_epi8(sp, zero), av);
		__m128i dlo = _mm_unpacklo_epi8(dp, zero);
		__m128i dhi = _mm_unpackhi_epi8(dp, zero);
		__m128i olo = _mm_add_epi16(slo, px_mul255_epi16(dlo, invlo));
		__m128i ohi = _mm_add_epi16(shi, px_mul255_epi16(dhi, invhi));
		_mm_storeu_si128((__m128i *)(void *)(dst + i),
				 _mm_packus_epi16(olo, ohi));
	}
#endif
	if (i < count)
		px_premul_span_alpha_scalar(dst + i, src + i, count - i, alpha);
}

#undef DTK_X86_PAINT_FN
#endif /* DTK_PAINT_X86_IMPL_H */
