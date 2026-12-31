/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal DRM scaling kernel declarations and test/benchmark hooks.
 *
 * The scalar reference kernels live in drm-helpers.c; AArch64 NEON kernels
 * also live there behind DTK_HAVE_NEON; optional SVE2 kernels live in the
 * isolated drm-sve2.c translation unit compiled with SVE2 target flags only.
 * GNU ifunc resolvers in drm-helpers.c choose SVE2 when the runtime supports
 * it, then baseline NEON, then scalar.
 */
#ifndef DTK_DRM_KERNELS_H
#define DTK_DRM_KERNELS_H

#include <glib.h>
#include <stdint.h>
#include "dtk-arch.h"
#include "drm-private.h"

typedef enum {
	DTK_DRM_BLIT_IMPL_AUTO = 0,
	DTK_DRM_BLIT_IMPL_SCALAR,
	DTK_DRM_BLIT_IMPL_NEON,
	DTK_DRM_BLIT_IMPL_SVE2,
	DTK_DRM_BLIT_IMPL_X86_64_SSE2,
	DTK_DRM_BLIT_IMPL_X86_64_SSSE3,
	DTK_DRM_BLIT_IMPL_X86_64_SSE41,
	DTK_DRM_BLIT_IMPL_X86_64_AVX2,
	DTK_DRM_BLIT_IMPL_X86_32,
	DTK_DRM_BLIT_IMPL_X86_32_SSE,
	DTK_DRM_BLIT_IMPL_X86_32_SSE2,
	DTK_DRM_BLIT_IMPL_X86_32_SSSE3,
	DTK_DRM_BLIT_IMPL_X86_32_SSE41,
	DTK_DRM_BLIT_IMPL_X86_32_AVX2
} DtkDrmBlitImpl;

typedef enum {
	DTK_DRM_BLIT_KERNEL_NEAREST = 0,
	DTK_DRM_BLIT_KERNEL_BILINEAR,
	DTK_DRM_BLIT_KERNEL_COUNT
} DtkDrmBlitKernelId;

typedef struct {
	guint8 *dst;
	uint32_t dst_pitch;
	const DtkPaintSurface *src;
	int x;
	int y;
	int w;
	int h;
} DtkDrmBlitCall;

#define DTK_DECLARE_DRM_X86(prefix) \
	void prefix##_drm_nearest(guint8 *dst, uint32_t dst_pitch, \
				  const DtkPaintSurface *src, int x, int y, int w, int h); \
	void prefix##_drm_bilinear(guint8 *dst, uint32_t dst_pitch, \
				   const DtkPaintSurface *src, int x, int y, int w, int h)

#if DTK_HAVE_SVE2
void dtk_sve2_drm_blit_nearest(guint8 *dst, uint32_t dst_pitch,
			       const DtkPaintSurface *src, int x, int y, int w, int h);
void dtk_sve2_drm_blit_bilinear(guint8 *dst, uint32_t dst_pitch,
				const DtkPaintSurface *src, int x, int y, int w, int h);
#endif
#if DTK_HAVE_X86_64_SSE2
DTK_DECLARE_DRM_X86(dtk_x86_64_sse2);
#endif
#if DTK_HAVE_X86_64_SSSE3
DTK_DECLARE_DRM_X86(dtk_x86_64_ssse3);
#endif
#if DTK_HAVE_X86_64_SSE41
DTK_DECLARE_DRM_X86(dtk_x86_64_sse41);
#endif
#if DTK_HAVE_X86_64_AVX2
DTK_DECLARE_DRM_X86(dtk_x86_64_avx2);
#endif
#if DTK_HAVE_X86_32_SIMD
DTK_DECLARE_DRM_X86(dtk_x86_32);
#endif
#if DTK_HAVE_X86_32_SSE
DTK_DECLARE_DRM_X86(dtk_x86_32_sse);
#endif
#if DTK_HAVE_X86_32_SSE2
DTK_DECLARE_DRM_X86(dtk_x86_32_sse2);
#endif
#if DTK_HAVE_X86_32_SSSE3
DTK_DECLARE_DRM_X86(dtk_x86_32_ssse3);
#endif
#if DTK_HAVE_X86_32_SSE41
DTK_DECLARE_DRM_X86(dtk_x86_32_sse41);
#endif
#if DTK_HAVE_X86_32_AVX2
DTK_DECLARE_DRM_X86(dtk_x86_32_avx2);
#endif
#undef DTK_DECLARE_DRM_X86

/* Canonical scalar reference kernels (used by x86_32 K6/SSE1 builds). */
void dtk_drm_scalar_blit_nearest(guint8 *dst, uint32_t dst_pitch,
				 const DtkPaintSurface *src, int x, int y, int w, int h);
void dtk_drm_scalar_blit_bilinear(guint8 *dst, uint32_t dst_pitch,
				  const DtkPaintSurface *src, int x, int y, int w, int h);

/* Internal parity/selection/benchmark hooks (not public API). */
gboolean dtk_drm_blit_kernel_available(DtkDrmBlitKernelId kernel, DtkDrmBlitImpl impl);
gboolean dtk_drm_blit_kernel_run(DtkDrmBlitKernelId kernel, DtkDrmBlitImpl impl,
				 const DtkDrmBlitCall *call);
DtkDrmBlitImpl dtk_drm_blit_selected_impl(DtkDrmBlitKernelId kernel);
int dtk_drm_sve2_vector_bytes(void);
gboolean dtk_drm_blit_surface_filtered_impl(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
					    uint32_t dst_pitch, uint64_t dst_size,
					    const DtkPaintSurface *src,
					    DtkDrmScaleFilter filter, DtkDrmBlitImpl impl);

#endif /* DTK_DRM_KERNELS_H */
