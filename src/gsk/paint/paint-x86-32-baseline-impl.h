/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 K6/MMX/3DNow! baseline paint kernels (template, prefix via DTK_X86_PAINT_FN). */
#ifndef DTK_PAINT_X86_32_BASELINE_IMPL_H
#define DTK_PAINT_X86_32_BASELINE_IMPL_H

#ifndef DTK_X86_PAINT_FN
#error "DTK_X86_PAINT_FN must be defined"
#endif

void DTK_X86_PAINT_FN(fill_span_opaque)(guint32 *dst, int count, guint32 color);
void DTK_X86_PAINT_FN(blend_span_uniform)(guint32 *dst, int count, guint32 argb, guint32 cov);
void DTK_X86_PAINT_FN(glyph_row_blit)(guint32 *dst, guint8 bits, guint32 color);
void DTK_X86_PAINT_FN(blend_glyph_row_opaque)(guint32 *dst, const guint8 *cov, int count, guint32 argb);
void DTK_X86_PAINT_FN(blend_premul_span_255)(guint32 *dst, const guint32 *src, int count);
void DTK_X86_PAINT_FN(blend_premul_span_alpha)(guint32 *dst, const guint32 *src, int count, guint32 alpha);

#if defined(__SSE__)
#include <xmmintrin.h>
#endif
#if defined(__MMX__)
#include <mmintrin.h>
#endif

static inline guint32 x86_32_mul255(guint32 a, guint32 b)
{
	guint32 t = a * b + 128u;
	return (t + (t >> 8)) >> 8;
}

static inline guint32 x86_32_blend_over(guint32 dst, guint32 argb, guint32 cov)
{
	guint32 sa = x86_32_mul255(argb >> 24, cov);
	if (sa == 0)
		return dst;
	guint32 sr = x86_32_mul255((argb >> 16) & 0xffu, sa);
	guint32 sg = x86_32_mul255((argb >> 8) & 0xffu, sa);
	guint32 sb = x86_32_mul255(argb & 0xffu, sa);
	if (sa == 255)
		return (sa << 24) | (sr << 16) | (sg << 8) | sb;
	guint32 inv = 255u - sa;
	guint32 dr = (dst >> 16) & 0xffu;
	guint32 dg = (dst >> 8) & 0xffu;
	guint32 db = dst & 0xffu;
	guint32 da = dst >> 24;
	guint32 or_ = sr + x86_32_mul255(dr, inv);
	guint32 og = sg + x86_32_mul255(dg, inv);
	guint32 ob = sb + x86_32_mul255(db, inv);
	guint32 oa = sa + x86_32_mul255(da, inv);
	return (oa << 24) | (or_ << 16) | (og << 8) | ob;
}

static inline void x86_32_premul_255_scalar(guint32 *dst, const guint32 *src, int count)
{
	for (int i = 0; i < count; i++) {
		guint32 sp = src[i];
		guint32 sa = sp >> 24;
		guint32 inv = 255u - sa;
		guint32 d = dst[i];
		guint32 orr = ((sp >> 16) & 0xffu) +
			      x86_32_mul255((d >> 16) & 0xffu, inv);
		guint32 og = ((sp >> 8) & 0xffu) +
			     x86_32_mul255((d >> 8) & 0xffu, inv);
		guint32 ob = (sp & 0xffu) + x86_32_mul255(d & 0xffu, inv);
		guint32 oa = sa + x86_32_mul255(d >> 24, inv);
		dst[i] = (oa << 24) | (orr << 16) | (og << 8) | ob;
	}
}

static inline void x86_32_premul_alpha_scalar(guint32 *dst, const guint32 *src,
					      int count, guint32 alpha)
{
	for (int i = 0; i < count; i++) {
		guint32 sp = src[i];
		guint32 sa = x86_32_mul255(sp >> 24, alpha);
		guint32 inv = 255u - sa;
		guint32 sr = x86_32_mul255((sp >> 16) & 0xffu, alpha);
		guint32 sg = x86_32_mul255((sp >> 8) & 0xffu, alpha);
		guint32 sb = x86_32_mul255(sp & 0xffu, alpha);
		guint32 d = dst[i];
		guint32 orr = sr + x86_32_mul255((d >> 16) & 0xffu, inv);
		guint32 og = sg + x86_32_mul255((d >> 8) & 0xffu, inv);
		guint32 ob = sb + x86_32_mul255(d & 0xffu, inv);
		guint32 oa = sa + x86_32_mul255(d >> 24, inv);
		dst[i] = (oa << 24) | (orr << 16) | (og << 8) | ob;
	}
}

#if defined(__MMX__)
static inline __m64 mx_load64(const void *p)
{
	__m64 v;
	memcpy(&v, p, sizeof(v));
	return v;
}

static inline void mx_store64(void *p, __m64 v)
{
	memcpy(p, &v, sizeof(v));
}

static inline __m64 mx_mul255(__m64 v, __m64 k)
{
	__m64 t = _mm_mullo_pi16(v, k);
	t = _mm_add_pi16(t, _mm_set1_pi16(128));
	t = _mm_add_pi16(t, _mm_srli_pi16(t, 8));
	return _mm_srli_pi16(t, 8);
}

static inline __m64 mx_alpha_bcast(__m64 v)
{
	__m64 a = _mm_srli_si64(v, 48);
	a = _mm_unpacklo_pi16(a, a);
	return _mm_unpacklo_pi16(a, a);
}
#endif

void DTK_X86_PAINT_FN(fill_span_opaque)(guint32 *dst, int count, guint32 color)
{
	int i = 0;
#if defined(__SSE__)
	union {
		guint32 u;
		float f;
	} cvt;
	cvt.u = color;
	__m128 v = _mm_set1_ps(cvt.f);
	for (; i + 16 <= count; i += 16) {
		_mm_storeu_ps((float *)(void *)(dst + i), v);
		_mm_storeu_ps((float *)(void *)(dst + i + 4), v);
		_mm_storeu_ps((float *)(void *)(dst + i + 8), v);
		_mm_storeu_ps((float *)(void *)(dst + i + 12), v);
	}
	for (; i + 4 <= count; i += 4)
		_mm_storeu_ps((float *)(void *)(dst + i), v);
#elif defined(__MMX__)
	__m64 v = _mm_set1_pi32((int)color);
	for (; i + 2 <= count; i += 2)
		mx_store64(dst + i, v);
	_mm_empty();
#endif
	for (; i < count; i++)
		dst[i] = color;
}

void DTK_X86_PAINT_FN(blend_span_uniform)(guint32 *dst, int count, guint32 argb,
						 guint32 cov)
{
	guint32 sa = x86_32_mul255(argb >> 24, cov);
	if (sa == 0)
		return;
	guint32 sr = x86_32_mul255((argb >> 16) & 0xffu, sa);
	guint32 sg = x86_32_mul255((argb >> 8) & 0xffu, sa);
	guint32 sb = x86_32_mul255(argb & 0xffu, sa);
	if (sa == 255) {
		guint32 color = (0xffu << 24) | (sr << 16) | (sg << 8) | sb;
		int i = 0;
#if defined(__SSE__)
		union {
			guint32 u;
			float f;
		} cvt;
		cvt.u = color;
		__m128 v = _mm_set1_ps(cvt.f);
		for (; i + 4 <= count; i += 4)
			_mm_storeu_ps((float *)(void *)(dst + i), v);
#endif
		for (; i < count; i++)
			dst[i] = color;
		return;
	}
	guint32 inv = 255u - sa;
	int i = 0;
#if defined(__MMX__)
	__m64 zero = _mm_setzero_si64();
	__m64 src = _mm_set_pi16((short)sa, (short)sr, (short)sg, (short)sb);
	__m64 invv = _mm_set1_pi16((short)inv);
	for (; i + 2 <= count; i += 2) {
		__m64 d = mx_load64(dst + i);
		__m64 dlo = _mm_unpacklo_pi8(d, zero);
		__m64 dhi = _mm_unpackhi_pi8(d, zero);
		__m64 olo = _mm_add_pi16(src, mx_mul255(dlo, invv));
		__m64 ohi = _mm_add_pi16(src, mx_mul255(dhi, invv));
		mx_store64(dst + i, _mm_packs_pu16(olo, ohi));
	}
	_mm_empty();
#endif
	for (; i < count; i++)
		dst[i] = x86_32_blend_over(dst[i], argb, cov);
}

void DTK_X86_PAINT_FN(glyph_row_blit)(guint32 *dst, guint8 bits, guint32 color)
{
	/* Sparse 1-bit rows: set-bit iteration is cheaper than MMX masks. */
	guint8 b = bits;
	while (b) {
		int col = __builtin_clz((unsigned)b) - 24;
		dst[col] = color;
		b ^= (guint8)(0x80u >> col);
	}
}

void DTK_X86_PAINT_FN(blend_glyph_row_opaque)(guint32 *dst, const guint8 *cov,
						    int count, guint32 argb)
{
	int i = 0;
#if defined(__MMX__)
	__m64 zero = _mm_setzero_si64();
	__m64 fg = _mm_set_pi16(255, (short)((argb >> 16) & 0xffu),
				(short)((argb >> 8) & 0xffu), (short)(argb & 0xffu));
	__m64 c255 = _mm_set1_pi16(255);
	for (; i + 2 <= count; i += 2) {
		__m64 d = mx_load64(dst + i);
		__m64 d0 = _mm_unpacklo_pi8(d, zero);
		__m64 d1 = _mm_unpackhi_pi8(d, zero);
		__m64 c0 = _mm_set1_pi16((short)cov[i]);
		__m64 c1 = _mm_set1_pi16((short)cov[i + 1]);
		__m64 o0 = _mm_add_pi16(mx_mul255(c0, fg),
					mx_mul255(d0, _mm_sub_pi16(c255, c0)));
		__m64 o1 = _mm_add_pi16(mx_mul255(c1, fg),
					mx_mul255(d1, _mm_sub_pi16(c255, c1)));
		mx_store64(dst + i, _mm_packs_pu16(o0, o1));
	}
	_mm_empty();
#endif
	for (; i < count; i++) {
		guint32 c = cov[i];
		if (c == 255)
			dst[i] = argb | 0xff000000u;
		else if (c != 0)
			dst[i] = x86_32_blend_over(dst[i], argb | 0xff000000u, c);
	}
}

void DTK_X86_PAINT_FN(blend_premul_span_255)(guint32 *dst, const guint32 *src,
						   int count)
{
	int i = 0;
#if defined(__MMX__)
	__m64 zero = _mm_setzero_si64();
	__m64 c255 = _mm_set1_pi16(255);
	for (; i + 2 <= count; i += 2) {
		__m64 sp = mx_load64(src + i);
		__m64 dp = mx_load64(dst + i);
		__m64 s0 = _mm_unpacklo_pi8(sp, zero);
		__m64 s1 = _mm_unpackhi_pi8(sp, zero);
		__m64 d0 = _mm_unpacklo_pi8(dp, zero);
		__m64 d1 = _mm_unpackhi_pi8(dp, zero);
		__m64 o0 = _mm_add_pi16(s0, mx_mul255(d0,
					_mm_sub_pi16(c255, mx_alpha_bcast(s0))));
		__m64 o1 = _mm_add_pi16(s1, mx_mul255(d1,
					_mm_sub_pi16(c255, mx_alpha_bcast(s1))));
		mx_store64(dst + i, _mm_packs_pu16(o0, o1));
	}
	_mm_empty();
#endif
	if (i < count)
		x86_32_premul_255_scalar(dst + i, src + i, count - i);
}

void DTK_X86_PAINT_FN(blend_premul_span_alpha)(guint32 *dst, const guint32 *src,
						     int count, guint32 alpha)
{
	int i = 0;
#if defined(__MMX__)
	__m64 zero = _mm_setzero_si64();
	__m64 c255 = _mm_set1_pi16(255);
	__m64 av = _mm_set1_pi16((short)alpha);
	for (; i + 2 <= count; i += 2) {
		__m64 sp = mx_load64(src + i);
		__m64 dp = mx_load64(dst + i);
		__m64 s0 = mx_mul255(_mm_unpacklo_pi8(sp, zero), av);
		__m64 s1 = mx_mul255(_mm_unpackhi_pi8(sp, zero), av);
		__m64 d0 = _mm_unpacklo_pi8(dp, zero);
		__m64 d1 = _mm_unpackhi_pi8(dp, zero);
		__m64 o0 = _mm_add_pi16(s0, mx_mul255(d0,
					_mm_sub_pi16(c255, mx_alpha_bcast(s0))));
		__m64 o1 = _mm_add_pi16(s1, mx_mul255(d1,
					_mm_sub_pi16(c255, mx_alpha_bcast(s1))));
		mx_store64(dst + i, _mm_packs_pu16(o0, o1));
	}
	_mm_empty();
#endif
	if (i < count)
		x86_32_premul_alpha_scalar(dst + i, src + i, count - i, alpha);
}


#undef DTK_X86_PAINT_FN
#endif
