/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * x86_32 PNG kernels (compile-time ISA selection on the K6/i486 baseline;
 * optional runtime variants for ifunc-capable i686 builds live in
 * png-x86_32-*.c).
 */
#include "dtk-arch.h"
#include "png-kernels.h"
#include <string.h>

#if DTK_HAVE_X86_32_SIMD

#if defined(__SSE2__)
#define DTK_X86_PNG_FN(name) dtk_x86_32_png_##name
#include "png-x86-impl.h"
#else
#define DTK_X86_PNG_FN(name) dtk_x86_32_png_##name
#include "png-x86-32-baseline-impl.h"
#endif

#endif /* DTK_HAVE_X86_32_SIMD */
