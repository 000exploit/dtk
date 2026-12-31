/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 optional runtime DRM variant: avx2. */
#include "dtk-arch.h"
#include "drm-kernels.h"
#if DTK_ARCH_X86_32
#define DTK_X86_DRM_FN(name) dtk_x86_32_avx2_drm_##name
#include "drm-x86-impl.h"
#endif
