/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 K6/SSE1 PNG baseline template (prefix via DTK_X86_PNG_FN). */
#ifndef DTK_PNG_X86_32_BASELINE_IMPL_H
#define DTK_PNG_X86_32_BASELINE_IMPL_H

#ifndef DTK_X86_PNG_FN
#error "DTK_X86_PNG_FN must be defined"
#endif

guint32 DTK_X86_PNG_FN(adler32)(guint32 adler, const guint8 *data, gsize len);
void DTK_X86_PNG_FN(unfilter_up)(guint8 *row, const guint8 *prev, gsize len);
void DTK_X86_PNG_FN(unfilter_sub)(guint8 *row, gsize len, int bpp);
void DTK_X86_PNG_FN(premultiply_rgba8)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(rgb8_to_argb)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(gray_alpha8)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(gray8)(guint32 *dst, const guint8 *src, int width);
void DTK_X86_PNG_FN(unpremultiply_rgba8)(guint8 *dst, const guint32 *src, int width);

#if defined(__3dNOW__)
#include <mm3dnow.h>
#define X86_32_PREFETCH(p) _m_prefetch((void *)(p))
#else
#define X86_32_PREFETCH(p) ((void)0)
#endif

guint32 DTK_X86_PNG_FN(adler32)(guint32 adler, const guint8 *data, gsize len)
{
	guint32 a = adler & 0xffffu;
	guint32 b = (adler >> 16) & 0xffffu;
	while (len > 0) {
		gsize chunk = len > 5552 ? 5552 : len;
		len -= chunk;
		for (gsize i = 0; i < chunk; i++) {
			if ((i & 255u) == 0u)
				X86_32_PREFETCH(data + 256);
			a += data[i];
			b += a;
		}
		a %= 65521u;
		b %= 65521u;
		data += chunk;
	}
	return (b << 16) | a;
}

void DTK_X86_PNG_FN(unfilter_up)(guint8 *row, const guint8 *prev, gsize len)
{
	if (!prev || len == 0)
		return;
	for (gsize i = 0; i < len; i++) {
		if ((i & 255u) == 0u)
			X86_32_PREFETCH(row + i + 256);
		row[i] = (guint8)(row[i] + prev[i]);
	}
}

void DTK_X86_PNG_FN(unfilter_sub)(guint8 *row, gsize len, int bpp)
{
	dtk_png_scalar_unfilter_sub(row, len, bpp);
}

void DTK_X86_PNG_FN(premultiply_rgba8)(guint32 *dst, const guint8 *src, int width)
{
	dtk_png_scalar_premultiply_rgba8(dst, src, width);
}

void DTK_X86_PNG_FN(rgb8_to_argb)(guint32 *dst, const guint8 *src, int width)
{
	dtk_png_scalar_rgb8_to_argb(dst, src, width);
}

void DTK_X86_PNG_FN(gray_alpha8)(guint32 *dst, const guint8 *src, int width)
{
	dtk_png_scalar_gray_alpha8(dst, src, width);
}

void DTK_X86_PNG_FN(gray8)(guint32 *dst, const guint8 *src, int width)
{
	dtk_png_scalar_gray8(dst, src, width);
}

void DTK_X86_PNG_FN(unpremultiply_rgba8)(guint8 *dst, const guint32 *src, int width)
{
	dtk_png_scalar_unpremultiply_rgba8(dst, src, width);
}


#undef DTK_X86_PNG_FN
#endif
