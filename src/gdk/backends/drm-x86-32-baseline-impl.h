/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 K6/SSE1 DRM baseline template (scalar reference). */
#ifndef DTK_DRM_X86_32_BASELINE_IMPL_H
#define DTK_DRM_X86_32_BASELINE_IMPL_H

#ifndef DTK_X86_DRM_FN
#error "DTK_X86_DRM_FN must be defined"
#endif

void DTK_X86_DRM_FN(nearest)(guint8 *dst, uint32_t dst_pitch,
			     const DtkPaintSurface *src, int x, int y, int w, int h);
void DTK_X86_DRM_FN(bilinear)(guint8 *dst, uint32_t dst_pitch,
			      const DtkPaintSurface *src, int x, int y, int w, int h);

void DTK_X86_DRM_FN(nearest)(guint8 *dst, uint32_t dst_pitch,
			     const DtkPaintSurface *src, int x, int y, int w, int h)
{
	dtk_drm_scalar_blit_nearest(dst, dst_pitch, src, x, y, w, h);
}

void DTK_X86_DRM_FN(bilinear)(guint8 *dst, uint32_t dst_pitch,
			      const DtkPaintSurface *src, int x, int y, int w, int h)
{
	dtk_drm_scalar_blit_bilinear(dst, dst_pitch, src, x, y, w, h);
}

#undef DTK_X86_DRM_FN
#endif
