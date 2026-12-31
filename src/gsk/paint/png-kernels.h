/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal PNG kernel declarations and parity/benchmark hooks.
 *
 * Scalar reference kernels and baseline NEON kernels (AArch64 ASIMD and
 * ARMv7 NEON) live in png.c; optional AArch64 SVE2 kernels live in the
 * isolated png-sve2.c TU compiled with SVE2 target flags only.  GNU ifunc
 * resolvers in png.c select SVE2 when AT_HWCAP/AT_HWCAP2 report it, then
 * baseline NEON, otherwise the scalar reference is used.
 */
#ifndef DTK_PNG_KERNELS_H
#define DTK_PNG_KERNELS_H

#include <glib.h>
#include "dtk-arch.h"

typedef enum {
	DTK_PNG_IMPL_AUTO = 0,
	DTK_PNG_IMPL_SCALAR,
	DTK_PNG_IMPL_NEON,
	DTK_PNG_IMPL_SVE2,
	DTK_PNG_IMPL_X86_64_SSE2,
	DTK_PNG_IMPL_X86_64_SSSE3,
	DTK_PNG_IMPL_X86_64_SSE41,
	DTK_PNG_IMPL_X86_64_AVX2,
	DTK_PNG_IMPL_X86_32,
	DTK_PNG_IMPL_X86_32_SSE,
	DTK_PNG_IMPL_X86_32_SSE2,
	DTK_PNG_IMPL_X86_32_SSSE3,
	DTK_PNG_IMPL_X86_32_SSE41,
	DTK_PNG_IMPL_X86_32_AVX2
} DtkPngImpl;

typedef enum {
	DTK_PNG_KERNEL_ADLER32 = 0,
	DTK_PNG_KERNEL_UNFILTER_UP,
	DTK_PNG_KERNEL_UNFILTER_SUB,
	DTK_PNG_KERNEL_PREMULTIPLY_RGBA8,
	DTK_PNG_KERNEL_RGB8_TO_ARGB,
	DTK_PNG_KERNEL_GRAY_ALPHA8,
	DTK_PNG_KERNEL_GRAY8,
	DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8,
	DTK_PNG_KERNEL_COUNT
} DtkPngKernelId;

typedef struct {
	guint32 adler;
	const guint8 *data;
	guint8 *row;
	const guint8 *prev;
	const guint32 *src32;
	guint32 *dst32;
	gsize len;
	int bpp;
	int width;
	guint32 result;
} DtkPngKernelCall;

#define DTK_DECLARE_PNG_X86(prefix) \
	guint32 prefix##_png_adler32(guint32 adler, const guint8 *data, gsize len); \
	void prefix##_png_unfilter_up(guint8 *row, const guint8 *prev, gsize len); \
	void prefix##_png_unfilter_sub(guint8 *row, gsize len, int bpp); \
	void prefix##_png_premultiply_rgba8(guint32 *dst, const guint8 *src, int width); \
	void prefix##_png_rgb8_to_argb(guint32 *dst, const guint8 *src, int width); \
	void prefix##_png_gray_alpha8(guint32 *dst, const guint8 *src, int width); \
	void prefix##_png_gray8(guint32 *dst, const guint8 *src, int width); \
	void prefix##_png_unpremultiply_rgba8(guint8 *dst, const guint32 *src, int width)

#if DTK_HAVE_SVE2
guint32 dtk_sve2_png_adler32(guint32 adler, const guint8 *data, gsize len);
void dtk_sve2_png_unfilter_up(guint8 *row, const guint8 *prev, gsize len);
void dtk_sve2_png_unfilter_sub(guint8 *row, gsize len, int bpp);
void dtk_sve2_png_premultiply_rgba8(guint32 *dst, const guint8 *src, int width);
void dtk_sve2_png_rgb8_to_argb(guint32 *dst, const guint8 *src, int width);
void dtk_sve2_png_gray_alpha8(guint32 *dst, const guint8 *src, int width);
void dtk_sve2_png_gray8(guint32 *dst, const guint8 *src, int width);
void dtk_sve2_png_unpremultiply_rgba8(guint8 *dst, const guint32 *src, int width);
#endif
#if DTK_HAVE_X86_64_SSE2
DTK_DECLARE_PNG_X86(dtk_x86_64_sse2);
#endif
#if DTK_HAVE_X86_64_SSSE3
DTK_DECLARE_PNG_X86(dtk_x86_64_ssse3);
#endif
#if DTK_HAVE_X86_64_SSE41
DTK_DECLARE_PNG_X86(dtk_x86_64_sse41);
#endif
#if DTK_HAVE_X86_64_AVX2
DTK_DECLARE_PNG_X86(dtk_x86_64_avx2);
#endif
#if DTK_HAVE_X86_32_SIMD
DTK_DECLARE_PNG_X86(dtk_x86_32);
#endif
#if DTK_HAVE_X86_32_SSE
DTK_DECLARE_PNG_X86(dtk_x86_32_sse);
#endif
#if DTK_HAVE_X86_32_SSE2
DTK_DECLARE_PNG_X86(dtk_x86_32_sse2);
#endif
#if DTK_HAVE_X86_32_SSSE3
DTK_DECLARE_PNG_X86(dtk_x86_32_ssse3);
#endif
#if DTK_HAVE_X86_32_SSE41
DTK_DECLARE_PNG_X86(dtk_x86_32_sse41);
#endif
#if DTK_HAVE_X86_32_AVX2
DTK_DECLARE_PNG_X86(dtk_x86_32_avx2);
#endif
#undef DTK_DECLARE_PNG_X86

/* Canonical scalar reference entry points (also used by x86_32 K6/SSE1
 * compile-time builds for kernels where no exact MMX/SSE1 path exists). */
guint32 dtk_png_scalar_adler32(guint32 adler, const guint8 *data, gsize len);
void dtk_png_scalar_unfilter_up(guint8 *row, const guint8 *prev, gsize len);
void dtk_png_scalar_unfilter_sub(guint8 *row, gsize len, int bpp);
void dtk_png_scalar_premultiply_rgba8(guint32 *dst, const guint8 *src, int width);
void dtk_png_scalar_rgb8_to_argb(guint32 *dst, const guint8 *src, int width);
void dtk_png_scalar_gray_alpha8(guint32 *dst, const guint8 *src, int width);
void dtk_png_scalar_gray8(guint32 *dst, const guint8 *src, int width);
void dtk_png_scalar_unpremultiply_rgba8(guint8 *dst, const guint32 *src, int width);

gboolean dtk_png_kernel_available(DtkPngKernelId kernel, DtkPngImpl impl);
gboolean dtk_png_kernel_run(DtkPngKernelId kernel, DtkPngImpl impl,
			    DtkPngKernelCall *call);
DtkPngImpl dtk_png_selected_impl(DtkPngKernelId kernel);
int dtk_png_sve2_vector_bytes(void);

#endif /* DTK_PNG_KERNELS_H */
