/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * x86_64 PNG kernels: ssse3 variant.  Compiled with isolated target flags
 * for the optional ISA variants (see png-x86-impl.h).
 */
#include "dtk-arch.h"
#include <glib.h>

#if DTK_ARCH_X86_64
#define DTK_X86_PNG_FN(name) dtk_x86_64_ssse3_png_##name
#include "png-x86-impl.h"
#endif
