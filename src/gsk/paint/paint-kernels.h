/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared internal paint kernel declarations.
 *
 * The scalar reference kernels live in paint.c (canonical semantics); NEON
 * baseline kernels live in paint.c under DTK_HAVE_NEON; optional SVE2 kernels
 * live in paint-sve2.c (compiled with SVE2 target flags only in that TU).
 * GNU ifunc resolvers in paint.c choose SVE2 when the runtime supports it,
 * then baseline NEON, then scalar.
 */
#ifndef DTK_PAINT_KERNELS_H
#define DTK_PAINT_KERNELS_H

#include <glib.h>
#include "dtk-arch.h"

/* Kernel implementation selector used by internal parity tests/benchmarks. */
typedef enum {
	DTK_PAINT_IMPL_AUTO = 0,
	DTK_PAINT_IMPL_SCALAR,
	DTK_PAINT_IMPL_NEON,
	DTK_PAINT_IMPL_SVE2,
	DTK_PAINT_IMPL_X86_64_SSE2,
	DTK_PAINT_IMPL_X86_64_SSSE3,
	DTK_PAINT_IMPL_X86_64_SSE41,
	DTK_PAINT_IMPL_X86_64_AVX2,
	DTK_PAINT_IMPL_X86_32,
	DTK_PAINT_IMPL_X86_32_SSE,
	DTK_PAINT_IMPL_X86_32_SSE2,
	DTK_PAINT_IMPL_X86_32_SSSE3,
	DTK_PAINT_IMPL_X86_32_SSE41,
	DTK_PAINT_IMPL_X86_32_AVX2
} DtkPaintImpl;

typedef enum {
	DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE = 0,
	DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM,
	DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
	DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE,
	DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255,
	DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA,
	DTK_PAINT_KERNEL_COUNT
} DtkPaintKernelId;

typedef struct {
	guint32 *dst;
	const guint32 *src;
	const guint8 *cov;
	int count;
	guint32 argb;
	guint32 alpha;
	guint8 bits;
} DtkPaintKernelCall;

#define DTK_DECLARE_PAINT_X86(prefix) \
	void prefix##_paint_fill_span_opaque(guint32 *dst, int count, guint32 color); \
	void prefix##_paint_blend_span_uniform(guint32 *dst, int count, guint32 argb, guint32 cov); \
	void prefix##_paint_glyph_row_blit(guint32 *dst, guint8 bits, guint32 color); \
	void prefix##_paint_blend_glyph_row_opaque(guint32 *dst, const guint8 *cov, int count, guint32 argb); \
	void prefix##_paint_blend_premul_span_255(guint32 *dst, const guint32 *src, int count); \
	void prefix##_paint_blend_premul_span_alpha(guint32 *dst, const guint32 *src, int count, guint32 alpha)

#if DTK_HAVE_SVE2
/* Optional SVE2 backend (paint-sve2.c).  Symbols are hidden/internal and
 * only referenced by the ifunc resolvers and internal tests. */
void dtk_sve2_fill_span_opaque(guint32 *dst, int count, guint32 color);
void dtk_sve2_blend_span_uniform(guint32 *dst, int count, guint32 argb, guint32 cov);
void dtk_sve2_glyph_row_blit(guint32 *dst, guint8 bits, guint32 color);
void dtk_sve2_blend_glyph_row_opaque(guint32 *dst, const guint8 *cov, int count,
				     guint32 argb);
void dtk_sve2_blend_premul_span_255(guint32 *dst, const guint32 *src, int count);
void dtk_sve2_blend_premul_span_alpha(guint32 *dst, const guint32 *src, int count,
				      guint32 alpha);
#endif

#if DTK_HAVE_X86_64_SSE2
DTK_DECLARE_PAINT_X86(dtk_x86_64_sse2);
#endif
#if DTK_HAVE_X86_64_SSSE3
DTK_DECLARE_PAINT_X86(dtk_x86_64_ssse3);
#endif
#if DTK_HAVE_X86_64_SSE41
DTK_DECLARE_PAINT_X86(dtk_x86_64_sse41);
#endif
#if DTK_HAVE_X86_64_AVX2
DTK_DECLARE_PAINT_X86(dtk_x86_64_avx2);
#endif
#if DTK_HAVE_X86_32_SIMD
DTK_DECLARE_PAINT_X86(dtk_x86_32);
#endif
#if DTK_HAVE_X86_32_SSE
DTK_DECLARE_PAINT_X86(dtk_x86_32_sse);
#endif
#if DTK_HAVE_X86_32_SSE2
DTK_DECLARE_PAINT_X86(dtk_x86_32_sse2);
#endif
#if DTK_HAVE_X86_32_SSSE3
DTK_DECLARE_PAINT_X86(dtk_x86_32_ssse3);
#endif
#if DTK_HAVE_X86_32_SSE41
DTK_DECLARE_PAINT_X86(dtk_x86_32_sse41);
#endif
#if DTK_HAVE_X86_32_AVX2
DTK_DECLARE_PAINT_X86(dtk_x86_32_avx2);
#endif
#undef DTK_DECLARE_PAINT_X86

/* Internal test/verification hooks (not public API). */
gboolean dtk_paint_kernel_available(DtkPaintKernelId kernel, DtkPaintImpl impl);
gboolean dtk_paint_kernel_run(DtkPaintKernelId kernel, DtkPaintImpl impl,
			      const DtkPaintKernelCall *call);
DtkPaintImpl dtk_paint_selected_impl(DtkPaintKernelId kernel);
int dtk_paint_sve2_vector_bytes(void);

#endif /* DTK_PAINT_KERNELS_H */
