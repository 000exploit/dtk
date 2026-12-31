/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * x86_64 paint kernels: sse41 variant.  Compiled with isolated target flags
 * for the optional ISA variants (see paint-x86-impl.h).
 */
#include "dtk-arch.h"
#include <glib.h>

#if DTK_ARCH_X86_64
#define DTK_X86_PAINT_FN(name) dtk_x86_64_sse41_paint_##name
#include "paint-x86-impl.h"
#endif
