/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared x86 PNG kernel implementation template.
 *
 * Instantiated by the x86_64 SSE2/SSSE3/SSE4.1/AVX2 TUs and by the x86_32
 * compile-time SSE2+ TU.  The including file defines DTK_X86_PNG_FN(name).
 * The scalar reference in png.c remains canonical; every path here is
 * bit-exact including tails and unaligned rows.
 */
#ifndef DTK_PNG_X86_IMPL_H
#define DTK_PNG_X86_IMPL_H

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

#ifndef DTK_X86_PNG_FN
#error "DTK_X86_PNG_FN must be defined before including png-x86-impl.h"
#endif

guint32 DTK_X86_PNG_FN(adler32)(guint32 adler, const guint8 *data, gsize len);
void DTK_X86_PNG_FN(unfilter_up)(guint8 *row, const guint8 *prev, gsize len);
void DTK_X86_PNG_FN(unfilter_sub)(guint8 *row, gsize len, int bpp);
void DTK_X86_PNG_FN(premultiply_rgba8)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(rgb8_to_argb)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(gray_alpha8)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(gray8)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(unpremultiply_rgba8)(guint8 *dst, const guint32 *src, int width);

static inline guint32 png_x86_mul255_scalar(guint32 a, guint32 b)
{
	guint32 t = a * b + 128u;
	return (t + (t >> 8)) >> 8;
}

static inline guint32 png_x86_premultiply_scalar(guint8 r, guint8 g, guint8 b, guint8 a)
{
	if (a == 255)
		return 0xff000000u | ((guint32)r << 16) | ((guint32)g << 8) | b;
	if (a == 0)
		return 0;
	guint32 pr = ((guint32)r * a + 127u) / 255u;
	guint32 pg = ((guint32)g * a + 127u) / 255u;
	guint32 pb = ((guint32)b * a + 127u) / 255u;
	return ((guint32)a << 24) | (pr << 16) | (pg << 8) | pb;
}

static inline __m128i png_x86_mul255_epi16(__m128i v, __m128i k)
{
	__m128i t = _mm_mullo_epi16(v, k);
	t = _mm_add_epi16(t, _mm_set1_epi16(128));
	t = _mm_add_epi16(t, _mm_srli_epi16(t, 8));
	return _mm_srli_epi16(t, 8);
}

#ifdef __AVX2__
static inline __m256i png_x86_mul255_epi16_256(__m256i v, __m256i k)
{
	__m256i t = _mm256_mullo_epi16(v, k);
	t = _mm256_add_epi16(t, _mm256_set1_epi16(128));
	t = _mm256_add_epi16(t, _mm256_srli_epi16(t, 8));
	return _mm256_srli_epi16(t, 8);
}

static inline uint32_t png_x86_hsum8_epi32(__m256i v)
{
	__m128i s = _mm_add_epi32(_mm256_castsi256_si128(v),
				  _mm256_extracti128_si256(v, 1));
	s = _mm_add_epi32(s, _mm_shuffle_epi32(s, _MM_SHUFFLE(1, 0, 3, 2)));
	s = _mm_add_epi32(s, _mm_shuffle_epi32(s, _MM_SHUFFLE(2, 3, 0, 1)));
	return (uint32_t)_mm_cvtsi128_si32(s);
}
#endif

/* ------------------------------------------------------------------ */
/* Adler-32                                                            */
/* ------------------------------------------------------------------ */

static const guint16 png_x86_adler_wlo[8] __attribute__((aligned(16))) = {
	16, 15, 14, 13, 12, 11, 10, 9
};
static const guint16 png_x86_adler_whi[8] __attribute__((aligned(16))) = {
	8, 7, 6, 5, 4, 3, 2, 1
};

guint32 DTK_X86_PNG_FN(adler32)(guint32 adler, const guint8 *data, gsize len)
{
	guint64 a = adler & 0xffffu;
	guint64 b = (adler >> 16) & 0xffffu;
	const __m128i zero = _mm_setzero_si128();
#ifdef __AVX2__
	const __m256i wlo = _mm256_setr_epi16(
		32, 31, 30, 29, 28, 27, 26, 25,
		24, 23, 22, 21, 20, 19, 18, 17);
	const __m256i whi = _mm256_setr_epi16(
		16, 15, 14, 13, 12, 11, 10, 9,
		8, 7, 6, 5, 4, 3, 2, 1);
	const __m256i z256 = _mm256_setzero_si256();
#endif
#ifdef __SSE2__
	const __m128i wlo128 = _mm_load_si128((const __m128i *)(const void *)png_x86_adler_wlo);
	const __m128i whi128 = _mm_load_si128((const __m128i *)(const void *)png_x86_adler_whi);
#endif
	while (len > 0) {
		gsize chunk = len > 5552 ? 5552 : len;
		len -= chunk;
		gsize left = chunk;
#ifdef __AVX2__
		while (left >= 32) {
			__m256i d = _mm256_loadu_si256((const __m256i *)(const void *)data);
			__m256i sad = _mm256_sad_epu8(d, z256);
			guint64 sad_words[4];
			_mm256_storeu_si256((__m256i *)(void *)sad_words, sad);
			guint64 s = sad_words[0] + sad_words[1] +
				    sad_words[2] + sad_words[3];
			__m256i dlo = _mm256_cvtepu8_epi16(
				_mm256_castsi256_si128(d));
			__m256i dhi = _mm256_cvtepu8_epi16(
				_mm256_extracti128_si256(d, 1));
			guint64 ws = (guint64)png_x86_hsum8_epi32(
						 _mm256_madd_epi16(dlo, wlo)) +
				     (guint64)png_x86_hsum8_epi32(
						 _mm256_madd_epi16(dhi, whi));
			guint64 a_old = a;
			a += s;
			b += 32u * a_old + ws;
			data += 32;
			left -= 32;
		}
#endif
#ifdef __SSE2__
		while (left >= 16) {
			__m128i d = _mm_loadu_si128((const __m128i *)(const void *)data);
			__m128i sad = _mm_sad_epu8(d, zero);
			guint64 sad_words[2];
			_mm_storeu_si128((__m128i *)(void *)sad_words, sad);
			guint64 s = sad_words[0] + sad_words[1];
			__m128i dlo = _mm_unpacklo_epi8(d, zero);
			__m128i dhi = _mm_unpackhi_epi8(d, zero);
			__m128i sw = _mm_add_epi16(_mm_mullo_epi16(dlo, wlo128),
						   _mm_mullo_epi16(dhi, whi128));
			sw = _mm_add_epi16(sw, _mm_srli_si128(sw, 8));
			sw = _mm_add_epi16(sw, _mm_srli_si128(sw, 4));
			sw = _mm_add_epi16(sw, _mm_srli_si128(sw, 2));
			guint64 ws = (guint16)_mm_extract_epi16(sw, 0);
			guint64 a_old = a;
			a += s;
			b += 16u * a_old + ws;
			data += 16;
			left -= 16;
		}
#endif
		while (left--) {
			a += *data++;
			b += a;
		}
		a %= 65521u;
		b %= 65521u;
	}
	return (guint32)((b << 16) | a);
}

/* ------------------------------------------------------------------ */
/* Unfiltering                                                         */
/* ------------------------------------------------------------------ */

void DTK_X86_PNG_FN(unfilter_up)(guint8 *row, const guint8 *prev, gsize len)
{
	if (!prev || len == 0)
		return;
	gsize i = 0;
#ifdef __AVX2__
	for (; i + 32 <= len; i += 32) {
		__m256i r = _mm256_loadu_si256((const __m256i *)(const void *)(row + i));
		__m256i p = _mm256_loadu_si256((const __m256i *)(const void *)(prev + i));
		_mm256_storeu_si256((__m256i *)(void *)(row + i), _mm256_add_epi8(r, p));
	}
#endif
#ifdef __SSE2__
	for (; i + 16 <= len; i += 16) {
		__m128i r = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
		__m128i p = _mm_loadu_si128((const __m128i *)(const void *)(prev + i));
		_mm_storeu_si128((__m128i *)(void *)(row + i), _mm_add_epi8(r, p));
	}
#endif
	for (; i < len; i++)
		row[i] = (guint8)(row[i] + prev[i]);
}

static const guint8 png_x86_sub_carry_idx[4][16] __attribute__((aligned(16))) = {
	{ 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15 },
	{ 14, 15, 14, 15, 14, 15, 14, 15, 14, 15, 14, 15, 14, 15, 14, 15 },
	{ 13, 14, 15, 13, 14, 15, 13, 14, 15, 13, 14, 15, 13, 14, 15, 13 },
	{ 12, 13, 14, 15, 12, 13, 14, 15, 12, 13, 14, 15, 12, 13, 14, 15 }
};

static inline guint32 png_x86_sub_load_prev(const guint8 *row, gsize end, int bpp)
{
	switch (bpp) {
	case 1:
		return row[end - 1];
	case 2:
		return (guint32)row[end - 2] | ((guint32)row[end - 1] << 8);
	case 3:
		return (guint32)row[end - 3] | ((guint32)row[end - 2] << 8) |
		       ((guint32)row[end - 1] << 16);
	default:
		return (guint32)row[end - 4] | ((guint32)row[end - 3] << 8) |
		       ((guint32)row[end - 2] << 16) | ((guint32)row[end - 1] << 24);
	}
}

void DTK_X86_PNG_FN(unfilter_sub)(guint8 *row, gsize len, int bpp)
{
	if (len == 0)
		return;
	if (bpp < 1 || bpp > 4) {
		for (gsize i = (gsize)bpp; i < len; i++)
			row[i] = (guint8)(row[i] + row[i - (gsize)bpp]);
		return;
	}
	gsize i = 0;
#if defined(__SSSE3__)
	const __m128i idx = _mm_load_si128(
		(const __m128i *)(const void *)png_x86_sub_carry_idx[bpp - 1]);
	__m128i carry = _mm_setzero_si128();
	switch (bpp) {
	case 1:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 1));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 2));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 4));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 8));
			v = _mm_add_epi8(v, carry);
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			carry = _mm_shuffle_epi8(v, idx);
		}
		break;
	case 2:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 2));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 4));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 8));
			v = _mm_add_epi8(v, carry);
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			carry = _mm_shuffle_epi8(v, idx);
		}
		break;
	case 3:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 3));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 6));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 12));
			v = _mm_add_epi8(v, carry);
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			carry = _mm_shuffle_epi8(v, idx);
		}
		break;
	default:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 4));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 8));
			v = _mm_add_epi8(v, carry);
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			carry = _mm_shuffle_epi8(v, idx);
		}
		break;
	}
#else
	guint32 prev = 0;
	switch (bpp) {
	case 1:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_cvtsi32_si128((int)prev));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 1));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 2));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 4));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 8));
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			prev = png_x86_sub_load_prev(row, i + 16, bpp);
		}
		break;
	case 2:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_cvtsi32_si128((int)prev));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 2));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 4));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 8));
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			prev = png_x86_sub_load_prev(row, i + 16, bpp);
		}
		break;
	case 3:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_cvtsi32_si128((int)prev));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 3));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 6));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 12));
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			prev = png_x86_sub_load_prev(row, i + 16, bpp);
		}
		break;
	default:
		for (; i + 16 <= len; i += 16) {
			__m128i v = _mm_loadu_si128((const __m128i *)(const void *)(row + i));
			v = _mm_add_epi8(v, _mm_cvtsi32_si128((int)prev));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 4));
			v = _mm_add_epi8(v, _mm_slli_si128(v, 8));
			_mm_storeu_si128((__m128i *)(void *)(row + i), v);
			prev = png_x86_sub_load_prev(row, i + 16, bpp);
		}
		break;
	}
#endif
	gsize tail = i == 0 ? (gsize)bpp : i;
	for (; tail < len; tail++)
		row[tail] = (guint8)(row[tail] + row[tail - (gsize)bpp]);
}

/* ------------------------------------------------------------------ */
/* Decode row conversions                                              */
/* ------------------------------------------------------------------ */

/* @s holds two RGBA pixels as 8 16-bit lanes; returns the two premultiplied
 * pixels reordered to memory order B,G,R,A as 8 16-bit lanes. */
static inline __m128i png_x86_premul2_sse(__m128i s)
{
	const __m128i keep = _mm_setr_epi16(-1, -1, -1, 0, -1, -1, -1, 0);
	const __m128i alpha255 = _mm_setr_epi16(0, 0, 0, 255, 0, 0, 0, 255);
	__m128i a0 = _mm_shufflelo_epi16(s, 0xFF);
	__m128i a1 = _mm_shufflehi_epi16(s, 0xFF);
	__m128i av = _mm_unpacklo_epi64(a0, _mm_srli_si128(a1, 8));
	av = _mm_or_si128(_mm_and_si128(av, keep), alpha255);
	__m128i p = png_x86_mul255_epi16(s, av);
	p = _mm_shufflelo_epi16(p, _MM_SHUFFLE(3, 0, 1, 2));
	p = _mm_shufflehi_epi16(p, _MM_SHUFFLE(3, 0, 1, 2));
	return p;
}

void DTK_X86_PNG_FN(premultiply_rgba8)(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
#ifdef __AVX2__
	const __m256i zero256 = _mm256_setzero_si256();
	const __m256i keep256 = _mm256_broadcastsi128_si256(
		_mm_setr_epi16(-1, -1, -1, 0, -1, -1, -1, 0));
	const __m256i alpha256 = _mm256_broadcastsi128_si256(
		_mm_setr_epi16(0, 0, 0, 255, 0, 0, 0, 255));
	for (; x + 8 <= width; x += 8) {
		__m256i in = _mm256_loadu_si256(
			(const __m256i *)(const void *)(src + (gsize)x * 4u));
		__m256i slo = _mm256_unpacklo_epi8(in, zero256);
		__m256i shi = _mm256_unpackhi_epi8(in, zero256);
		__m256i alo = _mm256_shufflelo_epi16(slo, 0xFF);
		__m256i alo2 = _mm256_shufflehi_epi16(slo, 0xFF);
		alo = _mm256_unpacklo_epi64(alo, _mm256_srli_si256(alo2, 8));
		alo = _mm256_or_si256(_mm256_and_si256(alo, keep256), alpha256);
		__m256i ahi = _mm256_shufflelo_epi16(shi, 0xFF);
		__m256i ahi2 = _mm256_shufflehi_epi16(shi, 0xFF);
		ahi = _mm256_unpacklo_epi64(ahi, _mm256_srli_si256(ahi2, 8));
		ahi = _mm256_or_si256(_mm256_and_si256(ahi, keep256), alpha256);
		__m256i plo = png_x86_mul255_epi16_256(slo, alo);
		__m256i phi = png_x86_mul255_epi16_256(shi, ahi);
		plo = _mm256_shufflelo_epi16(plo, _MM_SHUFFLE(3, 0, 1, 2));
		plo = _mm256_shufflehi_epi16(plo, _MM_SHUFFLE(3, 0, 1, 2));
		phi = _mm256_shufflelo_epi16(phi, _MM_SHUFFLE(3, 0, 1, 2));
		phi = _mm256_shufflehi_epi16(phi, _MM_SHUFFLE(3, 0, 1, 2));
		_mm256_storeu_si256((__m256i *)(void *)(dst + x),
				    _mm256_packus_epi16(plo, phi));
	}
#endif
	for (; x + 4 <= width; x += 4) {
		__m128i in = _mm_loadu_si128(
			(const __m128i *)(const void *)(src + (gsize)x * 4u));
		__m128i zero = _mm_setzero_si128();
		__m128i slo = _mm_unpacklo_epi8(in, zero);
		__m128i shi = _mm_unpackhi_epi8(in, zero);
		__m128i plo = png_x86_premul2_sse(slo);
		__m128i phi = png_x86_premul2_sse(shi);
		_mm_storeu_si128((__m128i *)(void *)(dst + x),
				 _mm_packus_epi16(plo, phi));
	}
	for (; x < width; x++) {
		const guint8 *p = src + (gsize)x * 4u;
		dst[x] = png_x86_premultiply_scalar(p[0], p[1], p[2], p[3]);
	}
}

void DTK_X86_PNG_FN(rgb8_to_argb)(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
#if defined(__SSSE3__)
	const __m128i shuf = _mm_setr_epi8(
		2, 1, 0, (char)0x80, 5, 4, 3, (char)0x80,
		8, 7, 6, (char)0x80, 11, 10, 9, (char)0x80);
	const __m128i alpha = _mm_set1_epi32((int)0xff000000u);
	for (; x + 4 <= width; x += 4) {
		guint8 tmp[16] __attribute__((aligned(16)));
		memcpy(tmp, src + (gsize)x * 3u, 12);
		__m128i in = _mm_load_si128((const __m128i *)(const void *)tmp);
		__m128i o = _mm_or_si128(_mm_shuffle_epi8(in, shuf), alpha);
		_mm_storeu_si128((__m128i *)(void *)(dst + x), o);
	}
#else
	for (; x + 4 <= width; x += 4) {
		guint8 tmp[16] __attribute__((aligned(16)));
		guint32 p[4];
		memset(tmp, 0, sizeof(tmp));
		memcpy(tmp, src + (gsize)x * 3u, 12);
		memcpy(&p[0], tmp + 0, 4);
		memcpy(&p[1], tmp + 3, 4);
		memcpy(&p[2], tmp + 6, 4);
		memcpy(&p[3], tmp + 9, 4);
		__m128i v = _mm_setr_epi32((int)p[0], (int)p[1], (int)p[2], (int)p[3]);
		__m128i r = _mm_and_si128(v, _mm_set1_epi32(0xff));
		__m128i g = _mm_and_si128(v, _mm_set1_epi32(0xff00));
		__m128i b = _mm_and_si128(_mm_srli_epi32(v, 16),
					  _mm_set1_epi32(0xff));
		__m128i o = _mm_or_si128(_mm_slli_epi32(r, 16),
					 _mm_or_si128(g, b));
		o = _mm_or_si128(o, _mm_set1_epi32((int)0xff000000u));
		_mm_storeu_si128((__m128i *)(void *)(dst + x), o);
	}
#endif
	for (; x < width; x++) {
		const guint8 *p = src + (gsize)x * 3u;
		dst[x] = 0xff000000u | ((guint32)p[0] << 16) |
			 ((guint32)p[1] << 8) | p[2];
	}
}

void DTK_X86_PNG_FN(gray_alpha8)(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
#ifdef __AVX2__
	for (; x + 16 <= width; x += 16) {
		__m256i in = _mm256_loadu_si256(
			(const __m256i *)(const void *)(src + (gsize)x * 2u));
		__m256i g16 = _mm256_and_si256(in, _mm256_set1_epi16(0x00ff));
		__m256i a16 = _mm256_srli_epi16(in, 8);
		__m256i p16 = png_x86_mul255_epi16_256(g16, a16);
		__m128i p_lo = _mm256_castsi256_si128(p16);
		__m128i p_hi = _mm256_extracti128_si256(p16, 1);
		__m128i a_lo = _mm256_castsi256_si128(a16);
		__m128i a_hi = _mm256_extracti128_si256(a16, 1);
		__m256i p32 = _mm256_cvtepu16_epi32(p_lo);
		__m256i a32 = _mm256_cvtepu16_epi32(a_lo);
		__m256i o = _mm256_or_si256(
			_mm256_slli_epi32(a32, 24),
			_mm256_or_si256(_mm256_slli_epi32(p32, 16),
					_mm256_or_si256(_mm256_slli_epi32(p32, 8), p32)));
		_mm256_storeu_si256((__m256i *)(void *)(dst + x), o);
		p32 = _mm256_cvtepu16_epi32(p_hi);
		a32 = _mm256_cvtepu16_epi32(a_hi);
		o = _mm256_or_si256(
			_mm256_slli_epi32(a32, 24),
			_mm256_or_si256(_mm256_slli_epi32(p32, 16),
					_mm256_or_si256(_mm256_slli_epi32(p32, 8), p32)));
		_mm256_storeu_si256((__m256i *)(void *)(dst + x + 8), o);
	}
#endif
	for (; x + 8 <= width; x += 8) {
		__m128i in = _mm_loadu_si128(
			(const __m128i *)(const void *)(src + (gsize)x * 2u));
		__m128i g16 = _mm_and_si128(in, _mm_set1_epi16(0x00ff));
		__m128i a16 = _mm_srli_epi16(in, 8);
		__m128i p16 = png_x86_mul255_epi16(g16, a16);
#if defined(__SSE4_1__)
		__m128i p_lo = _mm_cvtepu16_epi32(p16);
		__m128i p_hi = _mm_cvtepu16_epi32(_mm_srli_si128(p16, 8));
		__m128i a_lo = _mm_cvtepu16_epi32(a16);
		__m128i a_hi = _mm_cvtepu16_epi32(_mm_srli_si128(a16, 8));
		__m128i olo = _mm_or_si128(
			_mm_slli_epi32(a_lo, 24),
			_mm_or_si128(_mm_slli_epi32(p_lo, 16),
				     _mm_or_si128(_mm_slli_epi32(p_lo, 8), p_lo)));
		__m128i ohi = _mm_or_si128(
			_mm_slli_epi32(a_hi, 24),
			_mm_or_si128(_mm_slli_epi32(p_hi, 16),
				     _mm_or_si128(_mm_slli_epi32(p_hi, 8), p_hi)));
		_mm_storeu_si128((__m128i *)(void *)(dst + x), olo);
		_mm_storeu_si128((__m128i *)(void *)(dst + x + 4), ohi);
#else
		__m128i zero = _mm_setzero_si128();
		for (int half = 0; half < 2; half++) {
			__m128i p32 = half ? _mm_unpackhi_epi16(p16, zero) :
					     _mm_unpacklo_epi16(p16, zero);
			__m128i a32 = half ? _mm_unpackhi_epi16(a16, zero) :
					     _mm_unpacklo_epi16(a16, zero);
			__m128i o = _mm_or_si128(
				_mm_slli_epi32(a32, 24),
				_mm_or_si128(_mm_slli_epi32(p32, 16),
					     _mm_or_si128(_mm_slli_epi32(p32, 8), p32)));
			_mm_storeu_si128(
				(__m128i *)(void *)(dst + x + half * 4), o);
		}
#endif
	}
	for (; x < width; x++) {
		const guint8 *p = src + (gsize)x * 2u;
		dst[x] = png_x86_premultiply_scalar(p[0], p[0], p[0], p[1]);
	}
}

void DTK_X86_PNG_FN(gray8)(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
#ifdef __AVX2__
	const __m256i alpha = _mm256_set1_epi32((int)0xff000000u);
	for (; x + 16 <= width; x += 16) {
		__m128i in = _mm_loadu_si128((const __m128i *)(const void *)(src + x));
		__m256i lo = _mm256_cvtepu16_epi32(_mm_unpacklo_epi8(in, _mm_setzero_si128()));
		__m256i hi = _mm256_cvtepu16_epi32(_mm_unpackhi_epi8(in, _mm_setzero_si128()));
		__m256i olo = _mm256_or_si256(alpha,
			_mm256_or_si256(_mm256_slli_epi32(lo, 16),
				_mm256_or_si256(_mm256_slli_epi32(lo, 8), lo)));
		__m256i ohi = _mm256_or_si256(alpha,
			_mm256_or_si256(_mm256_slli_epi32(hi, 16),
				_mm256_or_si256(_mm256_slli_epi32(hi, 8), hi)));
		_mm256_storeu_si256((__m256i *)(void *)(dst + x), olo);
		_mm256_storeu_si256((__m256i *)(void *)(dst + x + 8), ohi);
	}
#endif
	for (; x + 8 <= width; x += 8) {
		__m128i in = _mm_loadl_epi64((const __m128i *)(const void *)(src + x));
		__m128i w = _mm_unpacklo_epi8(in, _mm_setzero_si128());
#if defined(__SSE4_1__)
		__m128i lo = _mm_cvtepu16_epi32(w);
		__m128i hi = _mm_cvtepu16_epi32(_mm_srli_si128(w, 8));
#else
		__m128i lo = _mm_unpacklo_epi16(w, _mm_setzero_si128());
		__m128i hi = _mm_unpackhi_epi16(w, _mm_setzero_si128());
#endif
		__m128i alpha = _mm_set1_epi32((int)0xff000000u);
		__m128i olo = _mm_or_si128(alpha,
			_mm_or_si128(_mm_slli_epi32(lo, 16),
				_mm_or_si128(_mm_slli_epi32(lo, 8), lo)));
		__m128i ohi = _mm_or_si128(alpha,
			_mm_or_si128(_mm_slli_epi32(hi, 16),
				_mm_or_si128(_mm_slli_epi32(hi, 8), hi)));
		_mm_storeu_si128((__m128i *)(void *)(dst + x), olo);
		_mm_storeu_si128((__m128i *)(void *)(dst + x + 4), ohi);
	}
	for (; x < width; x++) {
		guint32 v = src[x];
		dst[x] = 0xff000000u | (v << 16) | (v << 8) | v;
	}
}

/* ------------------------------------------------------------------ */
/* Encode row conversion (un-premultiply)                              */
/* ------------------------------------------------------------------ */

static inline void png_x86_unpremul_scalar_bytes(guint8 *dst, const guint32 *src, int width)
{
	for (int x = 0; x < width; x++) {
		guint32 p = src[x];
		guint32 a = p >> 24;
		guint32 r = (p >> 16) & 0xffu;
		guint32 g = (p >> 8) & 0xffu;
		guint32 b = p & 0xffu;
		if (a != 0 && a != 255) {
			r = (r * 255u + a / 2u) / a;
			g = (g * 255u + a / 2u) / a;
			b = (b * 255u + a / 2u) / a;
			if (r > 255)
				r = 255;
			if (g > 255)
				g = 255;
			if (b > 255)
				b = 255;
		} else if (a == 0) {
			r = g = b = 0;
		}
		dst[(gsize)x * 4u + 0] = (guint8)r;
		dst[(gsize)x * 4u + 1] = (guint8)g;
		dst[(gsize)x * 4u + 2] = (guint8)b;
		dst[(gsize)x * 4u + 3] = (guint8)a;
	}
}

static inline __m128i png_x86_unpremul_opaque(__m128i p)
{
	const __m128i keep = _mm_set1_epi32((int)0xff00ff00u);
	const __m128i low = _mm_set1_epi32(0xff);
	__m128i b = _mm_and_si128(p, low);
	__m128i r = _mm_and_si128(_mm_srli_epi32(p, 16), low);
	return _mm_or_si128(_mm_and_si128(p, keep),
			    _mm_or_si128(_mm_slli_epi32(b, 16), r));
}

void DTK_X86_PNG_FN(unpremultiply_rgba8)(guint8 *dst, const guint32 *src, int width)
{
	int x = 0;
#ifdef __AVX2__
	const __m256i k255 = _mm256_set1_epi32(255);
	const __m256i k0 = _mm256_setzero_si256();
	for (; x + 8 <= width; x += 8) {
		__m256i p = _mm256_loadu_si256(
			(const __m256i *)(const void *)(src + x));
		__m256i a = _mm256_srli_epi32(p, 24);
		__m256i eq255 = _mm256_cmpeq_epi32(a, k255);
		__m256i eq0 = _mm256_cmpeq_epi32(a, k0);
		if (_mm256_movemask_ps(_mm256_castsi256_ps(eq255)) == 0xff) {
			const __m256i keep = _mm256_set1_epi32((int)0xff00ff00u);
			const __m256i low = _mm256_set1_epi32(0xff);
			__m256i b = _mm256_and_si256(p, low);
			__m256i r = _mm256_and_si256(_mm256_srli_epi32(p, 16), low);
			__m256i o = _mm256_or_si256(_mm256_and_si256(p, keep),
					_mm256_or_si256(_mm256_slli_epi32(b, 16), r));
			_mm256_storeu_si256(
				(__m256i *)(void *)(dst + (gsize)x * 4u), o);
		} else if (_mm256_movemask_ps(_mm256_castsi256_ps(eq0)) == 0xff) {
			_mm256_storeu_si256(
				(__m256i *)(void *)(dst + (gsize)x * 4u), k0);
		} else {
			png_x86_unpremul_scalar_bytes(dst + (gsize)x * 4u, src + x, 8);
		}
	}
#endif
	for (; x + 4 <= width; x += 4) {
		__m128i p = _mm_loadu_si128((const __m128i *)(const void *)(src + x));
		__m128i a = _mm_srli_epi32(p, 24);
		__m128i eq255 = _mm_cmpeq_epi32(a, _mm_set1_epi32(255));
		__m128i eq0 = _mm_cmpeq_epi32(a, _mm_setzero_si128());
		if (_mm_movemask_ps(_mm_castsi128_ps(eq255)) == 0xf) {
			_mm_storeu_si128((__m128i *)(void *)(dst + (gsize)x * 4u),
					 png_x86_unpremul_opaque(p));
		} else if (_mm_movemask_ps(_mm_castsi128_ps(eq0)) == 0xf) {
			_mm_storeu_si128((__m128i *)(void *)(dst + (gsize)x * 4u),
					 _mm_setzero_si128());
		} else {
			png_x86_unpremul_scalar_bytes(dst + (gsize)x * 4u, src + x, 4);
		}
	}
	if (x < width)
		png_x86_unpremul_scalar_bytes(dst + (gsize)x * 4u, src + x, width - x);
}

#undef DTK_X86_PNG_FN
#endif /* DTK_PNG_X86_IMPL_H */
