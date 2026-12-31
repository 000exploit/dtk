/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 optional runtime paint variant: sse41. */
#include "dtk-arch.h"
#include "paint-kernels.h"
#include <glib.h>
#include <string.h>
#if DTK_ARCH_X86_32
#define DTK_X86_PAINT_FN(name) dtk_x86_32_sse41_paint_##name
#include "paint-x86-impl.h"
#endif
