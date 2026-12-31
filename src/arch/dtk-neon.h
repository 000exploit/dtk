/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Small portability helpers shared by DTK's baseline NEON kernels.
 *
 * AArch64 NEON has 16-byte table lookup (vqtbl1q_u8) and wide horizontal
 * reductions; AArch32 NEON only has 8-byte VTBL/VTBX tables.  The helpers
 * below provide identical semantics on both architectures so kernel code can
 * stay shared behind DTK_HAVE_NEON.
 */
#ifndef DTK_NEON_H
#define DTK_NEON_H

#include "dtk-arch.h"

#if DTK_HAVE_NEON
#include <arm_neon.h>

/* Byte offsets of the channels inside a native uint32_t 0xAARRGGBB word
 * stored in memory.  Little-endian memory is B,G,R,A; big-endian (BE8) is
 * A,R,G,B.  VLD4.U8/VST4.U8 on big-endian fill val[0] from byte offset 0,
 * so these indices make channel-deinterleaving kernels endian-correct
 * without extra permutations.  Byte-stream kernels (PNG RGBA rows, filters)
 * must keep using explicit byte offsets and must not use these macros. */
#if DTK_ARCH_BIG_ENDIAN
#define DTK_NEON_CH_A 0
#define DTK_NEON_CH_R 1
#define DTK_NEON_CH_G 2
#define DTK_NEON_CH_B 3
#else
#define DTK_NEON_CH_B 0
#define DTK_NEON_CH_G 1
#define DTK_NEON_CH_R 2
#define DTK_NEON_CH_A 3
#endif

/* Expand a vector of native 32-bit pixel words into a byte vector in
 * memory order.  On little-endian vreinterpret already matches memory
 * (B,G,R,A per word); on big-endian the register byte lanes are in
 * least-significant-first order (B,G,R,A) while BE8 memory words are
 * A,R,G,B, so reverse each 32-bit word's bytes. */
static inline uint8x16_t dtk_neon_native_words_to_bytes(uint32x4_t words)
{
#if DTK_ARCH_BIG_ENDIAN
	return vrev32q_u8(vreinterpretq_u8_u32(words));
#else
	return vreinterpretq_u8_u32(words);
#endif
}

/* 16-byte table lookup, identical to AArch64 vqtbl1q_u8: out-of-range
 * indices yield 0.  On ARMv7 the 16-byte table is a pair of D registers and
 * each VTBL covers 8 output bytes.  VTBL/VTBX operate on byte-vector lanes
 * in memory order on both little-endian and BE8. */
static inline uint8x16_t dtk_neon_tbl1q_u8(uint8x16_t table, uint8x16_t idx)
{
#if DTK_ARCH_AARCH64
	return vqtbl1q_u8(table, idx);
#else
	uint8x8x2_t t = { { vget_low_u8(table), vget_high_u8(table) } };
	return vcombine_u8(vtbl2_u8(t, vget_low_u8(idx)),
			   vtbl2_u8(t, vget_high_u8(idx)));
#endif
}

#endif /* DTK_HAVE_NEON */

#endif /* DTK_NEON_H */
