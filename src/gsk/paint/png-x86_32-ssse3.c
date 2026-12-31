/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 optional runtime PNG variant: ssse3. */
#include "dtk-arch.h"
#include "png-kernels.h"
#include <string.h>
#if DTK_ARCH_X86_32
#define DTK_X86_PNG_FN(name) dtk_x86_32_ssse3_png_##name
#include "png-x86-impl.h"
#endif
