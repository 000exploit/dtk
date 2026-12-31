/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * x86_32 paint kernels (compile-time ISA selection, no GNU ifunc on the
 * i486/K6 baseline; optional runtime variants for ifunc-capable i686 builds
 * live in paint-x86_32-*.c).
 */
#include "dtk-arch.h"
#include "paint-kernels.h"
#include <glib.h>
#include <string.h>

#if DTK_HAVE_X86_32_SIMD

#if defined(__SSE2__)
#define DTK_X86_PAINT_FN(name) dtk_x86_32_paint_##name
#include "paint-x86-impl.h"
#else
#define DTK_X86_PAINT_FN(name) dtk_x86_32_paint_##name
#include "paint-x86-32-baseline-impl.h"
#endif

#endif /* DTK_HAVE_X86_32_SIMD */
