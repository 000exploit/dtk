/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* x86_32 optional runtime paint variant: sse. */
#include "dtk-arch.h"
#include "paint-kernels.h"
#include <glib.h>
#include <string.h>
#if DTK_ARCH_X86_32
#define DTK_X86_PAINT_FN(name) dtk_x86_32_sse_paint_##name
#include "paint-x86-32-baseline-impl.h"
#endif
