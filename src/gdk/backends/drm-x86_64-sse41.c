/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * x86_64 DRM scaling kernels: sse41 variant.  Compiled with isolated target
 * flags for the optional ISA variants (see drm-x86-impl.h).
 */
#include "drm-kernels.h"

#if DTK_ARCH_X86_64
#define DTK_X86_DRM_FN(name) dtk_x86_64_sse41_drm_##name
#include "drm-x86-impl.h"
#endif
