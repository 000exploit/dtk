/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional AArch64 SVE2 paint kernels.
 *
 * This translation unit is the only one compiled with SVE2 target flags
 * (-march=armv8-a+sve2) and is reached exclusively through GNU ifunc
 * resolvers that check AT_HWCAP/AT_HWCAP2 at load time.  Every loop uses
 * the runtime vector length (svcntb()) and svwhilelt predicates for tails,
 * so the code is correct for any SVE vector length and arbitrary span
 * lengths/alignments.  The scalar kernels in paint.c remain the canonical
 * bit-exact reference.
 */
#include "paint-kernels.h"

#if DTK_HAVE_SVE2

#include <arm_sve.h>

static inline guint32 dtk_sve2_mul255_scalar(guint32 a, guint32 b)
{
	guint32 t = a * b + 128u;
	return (t + (t >> 8)) >> 8;
}

/* Exact mul255 over unsigned 16-bit lanes: t = a*b+128; (t+(t>>8))>>8.
 * Maximum intermediate value is 65153 + 254 = 65407, fitting uint16_t. */
static inline svuint16_t dtk_sve2_mul255_u16(svuint16_t v, svuint16_t k)
{
	const svbool_t all = svptrue_b16();
	svuint16_t t = svmul_u16_x(all, v, k);
	t = svadd_n_u16_x(all, t, (uint16_t)128);
	t = svadd_u16_x(all, t, svlsr_n_u16_x(all, t, 8));
	return svlsr_n_u16_x(all, t, 8);
}

static inline svuint16_t dtk_sve2_sub255_u16(svuint16_t v)
{
	return svsubr_n_u16_x(svptrue_b16(), v, (uint16_t)255);
}

/* Pack two half-width u16 results (lower/upper half of a u8 vector) back
 * into one byte vector.  SVE2 narrowing extracts into alternating bytes, so
 * the two even-lane results are compacted with an unzip. */
static inline svuint8_t dtk_sve2_pack_u8(svuint16_t lo, svuint16_t hi)
{
	return svuzp1_u8(svqxtnb_u16(lo), svqxtnb_u16(hi));
}

static inline svuint8x4_t dtk_sve2_load4_u8(svbool_t pg, const void *ptr)
{
	return svld4_u8(pg, (const uint8_t *)ptr);
}

static inline void dtk_sve2_store4_u8(svbool_t pg, void *ptr, svuint8x4_t v)
{
	svst4_u8(pg, (uint8_t *)ptr, v);
}

void dtk_sve2_fill_span_opaque(guint32 *dst, int count, guint32 color)
{
	if (count <= 0)
		return;
	svuint32_t v = svdup_n_u32(color);
	const svbool_t all = svptrue_b32();
	int step = (int)svcntw();
	guint32 *p = dst;
	int left = count;
	/* Unrolled full-vector stores keep per-row loop overhead comparable to
	 * the NEON 16-pixel fast path for small spans while scaling with VL. */
	while (left >= 8 * step) {
		guint32 *q = p;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		svst1_u32(all, q, v);
		q += step;
		p = q;
		left -= 8 * step;
	}
	while (left >= 2 * step) {
		svst1_u32(all, p, v);
		p += step;
		svst1_u32(all, p, v);
		p += step;
		left -= 2 * step;
	}
	if (left >= step) {
		svst1_u32(all, p, v);
		p += step;
		left -= step;
	}
	if (left > 0) {
		svbool_t pg = svwhilelt_b32_s32(0, left);
		svst1_u32(pg, p, v);
	}
}

void dtk_sve2_blend_span_uniform(guint32 *dst, int count, guint32 argb, guint32 cov)
{
	guint32 sa = dtk_sve2_mul255_scalar(argb >> 24, cov);
	if (sa == 0)
		return;
	guint32 sr = dtk_sve2_mul255_scalar((argb >> 16) & 0xffu, sa);
	guint32 sg = dtk_sve2_mul255_scalar((argb >> 8) & 0xffu, sa);
	guint32 sb = dtk_sve2_mul255_scalar(argb & 0xffu, sa);
	if (sa == 255) {
		guint32 color = (0xffu << 24) | (sr << 16) | (sg << 8) | sb;
		dtk_sve2_fill_span_opaque(dst, count, color);
		return;
	}
	guint32 inv = 255u - sa;
	svuint16_t invv = svdup_n_u16((uint16_t)inv);
	const svbool_t all16 = svptrue_b16();
	int step = (int)svcntb();
	for (int i = 0; i < count; i += step) {
		svbool_t pg = svwhilelt_b8_s32(i, count);
		svuint8x4_t d = dtk_sve2_load4_u8(pg, dst + i);
		svuint8_t db8 = svget4_u8(d, 0);
		svuint8_t dg8 = svget4_u8(d, 1);
		svuint8_t dr8 = svget4_u8(d, 2);
		svuint8_t da8 = svget4_u8(d, 3);
		svuint16_t db_lo = svunpklo_u16(db8);
		svuint16_t db_hi = svunpkhi_u16(db8);
		svuint16_t dg_lo = svunpklo_u16(dg8);
		svuint16_t dg_hi = svunpkhi_u16(dg8);
		svuint16_t dr_lo = svunpklo_u16(dr8);
		svuint16_t dr_hi = svunpkhi_u16(dr8);
		svuint16_t da_lo = svunpklo_u16(da8);
		svuint16_t da_hi = svunpkhi_u16(da8);
		svuint16_t ob_lo = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(db_lo, invv),
						(uint16_t)sb);
		svuint16_t ob_hi = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(db_hi, invv),
						(uint16_t)sb);
		svuint16_t og_lo = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(dg_lo, invv),
						(uint16_t)sg);
		svuint16_t og_hi = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(dg_hi, invv),
						(uint16_t)sg);
		svuint16_t or_lo = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(dr_lo, invv),
						(uint16_t)sr);
		svuint16_t or_hi = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(dr_hi, invv),
						(uint16_t)sr);
		svuint16_t oa_lo = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(da_lo, invv),
						(uint16_t)sa);
		svuint16_t oa_hi = svadd_n_u16_x(all16, dtk_sve2_mul255_u16(da_hi, invv),
						(uint16_t)sa);
		svuint8x4_t o = svcreate4_u8(dtk_sve2_pack_u8(ob_lo, ob_hi),
					     dtk_sve2_pack_u8(og_lo, og_hi),
					     dtk_sve2_pack_u8(or_lo, or_hi),
					     dtk_sve2_pack_u8(oa_lo, oa_hi));
		dtk_sve2_store4_u8(pg, dst + i, o);
	}
}

static const guint32 dtk_sve2_glyph_bit_masks[8] = {
	0x80u, 0x40u, 0x20u, 0x10u, 0x08u, 0x04u, 0x02u, 0x01u
};

void dtk_sve2_glyph_row_blit(guint32 *dst, guint8 bits, guint32 color)
{
	if (!bits)
		return;
	svbool_t pg4 = svwhilelt_b32_s32(0, 4);
	svuint32_t bitsv = svdup_n_u32(bits);
	svuint32_t colv = svdup_n_u32(color);
	for (int g = 0; g < 2; g++) {
		svuint32_t masks = svld1_u32(pg4, dtk_sve2_glyph_bit_masks + g * 4);
		svuint32_t masked = svand_u32_x(pg4, bitsv, masks);
		svbool_t set = svcmpne_n_u32(pg4, masked, 0);
		/* Predicated store touches only lit pixels; unlit pixels keep
		 * their destination value without a load/select/merge. */
		svst1_u32(set, dst + g * 4, colv);
	}
}

void dtk_sve2_blend_glyph_row_opaque(guint32 *dst, const guint8 *cov, int count,
				     guint32 argb)
{
	guint32 cr = (argb >> 16) & 0xffu;
	guint32 cg = (argb >> 8) & 0xffu;
	guint32 cb = argb & 0xffu;
	svuint16_t cbv = svdup_n_u16((uint16_t)cb);
	svuint16_t cgv = svdup_n_u16((uint16_t)cg);
	svuint16_t crv = svdup_n_u16((uint16_t)cr);
	const svbool_t all16 = svptrue_b16();
	int step = (int)svcntb();
	for (int i = 0; i < count; i += step) {
		svbool_t pg = svwhilelt_b8_s32(i, count);
		svuint8x4_t d = dtk_sve2_load4_u8(pg, dst + i);
		svuint8_t c8 = svld1_u8(pg, cov + i);
		svuint16_t c_lo = svunpklo_u16(c8);
		svuint16_t c_hi = svunpkhi_u16(c8);
		svuint16_t inv_lo = dtk_sve2_sub255_u16(c_lo);
		svuint16_t inv_hi = dtk_sve2_sub255_u16(c_hi);
		svuint8_t db8 = svget4_u8(d, 0);
		svuint8_t dg8 = svget4_u8(d, 1);
		svuint8_t dr8 = svget4_u8(d, 2);
		svuint8_t da8 = svget4_u8(d, 3);
		svuint16_t db_lo = svunpklo_u16(db8);
		svuint16_t db_hi = svunpkhi_u16(db8);
		svuint16_t dg_lo = svunpklo_u16(dg8);
		svuint16_t dg_hi = svunpkhi_u16(dg8);
		svuint16_t dr_lo = svunpklo_u16(dr8);
		svuint16_t dr_hi = svunpkhi_u16(dr8);
		svuint16_t da_lo = svunpklo_u16(da8);
		svuint16_t da_hi = svunpkhi_u16(da8);
		svuint16_t ob_lo = svadd_u16_x(all16, dtk_sve2_mul255_u16(cbv, c_lo),
					       dtk_sve2_mul255_u16(db_lo, inv_lo));
		svuint16_t ob_hi = svadd_u16_x(all16, dtk_sve2_mul255_u16(cbv, c_hi),
					       dtk_sve2_mul255_u16(db_hi, inv_hi));
		svuint16_t og_lo = svadd_u16_x(all16, dtk_sve2_mul255_u16(cgv, c_lo),
					       dtk_sve2_mul255_u16(dg_lo, inv_lo));
		svuint16_t og_hi = svadd_u16_x(all16, dtk_sve2_mul255_u16(cgv, c_hi),
					       dtk_sve2_mul255_u16(dg_hi, inv_hi));
		svuint16_t or_lo = svadd_u16_x(all16, dtk_sve2_mul255_u16(crv, c_lo),
					       dtk_sve2_mul255_u16(dr_lo, inv_lo));
		svuint16_t or_hi = svadd_u16_x(all16, dtk_sve2_mul255_u16(crv, c_hi),
					       dtk_sve2_mul255_u16(dr_hi, inv_hi));
		svuint16_t oa_lo = svadd_u16_x(all16, c_lo,
					       dtk_sve2_mul255_u16(da_lo, inv_lo));
		svuint16_t oa_hi = svadd_u16_x(all16, c_hi,
					       dtk_sve2_mul255_u16(da_hi, inv_hi));
		svuint8x4_t o = svcreate4_u8(dtk_sve2_pack_u8(ob_lo, ob_hi),
					     dtk_sve2_pack_u8(og_lo, og_hi),
					     dtk_sve2_pack_u8(or_lo, or_hi),
					     dtk_sve2_pack_u8(oa_lo, oa_hi));
		dtk_sve2_store4_u8(pg, dst + i, o);
	}
}

void dtk_sve2_blend_premul_span_255(guint32 *dst, const guint32 *src, int count)
{
	if (count <= 0)
		return;
	const svbool_t all8 = svptrue_b8();
	const svbool_t all16 = svptrue_b16();
	svuint8_t idx = svindex_u8(0, 1);
	/* Little-endian 0xAARRGGBB: alpha byte is lane | 3 within each pixel. */
	svuint8_t alpha_idx = svadd_n_u8_x(all8, svand_n_u8_x(all8, idx, (uint8_t)0xfc),
					   (uint8_t)3);
	int nbytes = count * 4;
	int step = (int)svcntb();
	for (int i = 0; i < nbytes; i += step) {
		svbool_t pg = svwhilelt_b8_s32(i, nbytes);
		svuint8_t s8 = svld1_u8(pg, (const uint8_t *)src + i);
		svuint8_t d8 = svld1_u8(pg, (uint8_t *)dst + i);
		svuint8_t a8 = svtbl_u8(s8, alpha_idx);
		svuint8_t inv8 = svsubr_n_u8_x(all8, a8, (uint8_t)255);
		svuint16_t s_lo = svunpklo_u16(s8);
		svuint16_t s_hi = svunpkhi_u16(s8);
		svuint16_t d_lo = svunpklo_u16(d8);
		svuint16_t d_hi = svunpkhi_u16(d8);
		svuint16_t i_lo = svunpklo_u16(inv8);
		svuint16_t i_hi = svunpkhi_u16(inv8);
		svuint16_t o_lo = svadd_u16_x(all16, s_lo,
					      dtk_sve2_mul255_u16(d_lo, i_lo));
		svuint16_t o_hi = svadd_u16_x(all16, s_hi,
					      dtk_sve2_mul255_u16(d_hi, i_hi));
		svuint8_t o = dtk_sve2_pack_u8(o_lo, o_hi);
		svst1_u8(pg, (uint8_t *)dst + i, o);
	}
}

void dtk_sve2_blend_premul_span_alpha(guint32 *dst, const guint32 *src, int count,
				      guint32 alpha)
{
	const svbool_t all16 = svptrue_b16();
	svuint16_t alphav = svdup_n_u16((uint16_t)alpha);
	int step = (int)svcntb();
	for (int i = 0; i < count; i += step) {
		svbool_t pg = svwhilelt_b8_s32(i, count);
		svuint8x4_t s = dtk_sve2_load4_u8(pg, src + i);
		svuint8x4_t d = dtk_sve2_load4_u8(pg, dst + i);
		svuint8_t sa8 = svget4_u8(s, 3);
		svuint16_t sa_lo = dtk_sve2_mul255_u16(svunpklo_u16(sa8), alphav);
		svuint16_t sa_hi = dtk_sve2_mul255_u16(svunpkhi_u16(sa8), alphav);
		svuint16_t inv_lo = dtk_sve2_sub255_u16(sa_lo);
		svuint16_t inv_hi = dtk_sve2_sub255_u16(sa_hi);
		svuint8_t sb8 = svget4_u8(s, 0);
		svuint8_t sg8 = svget4_u8(s, 1);
		svuint8_t sr8 = svget4_u8(s, 2);
		svuint8_t db8 = svget4_u8(d, 0);
		svuint8_t dg8 = svget4_u8(d, 1);
		svuint8_t dr8 = svget4_u8(d, 2);
		svuint8_t da8 = svget4_u8(d, 3);
		svuint16_t sb_lo = dtk_sve2_mul255_u16(svunpklo_u16(sb8), alphav);
		svuint16_t sb_hi = dtk_sve2_mul255_u16(svunpkhi_u16(sb8), alphav);
		svuint16_t sg_lo = dtk_sve2_mul255_u16(svunpklo_u16(sg8), alphav);
		svuint16_t sg_hi = dtk_sve2_mul255_u16(svunpkhi_u16(sg8), alphav);
		svuint16_t sr_lo = dtk_sve2_mul255_u16(svunpklo_u16(sr8), alphav);
		svuint16_t sr_hi = dtk_sve2_mul255_u16(svunpkhi_u16(sr8), alphav);
		svuint16_t ob_lo = svadd_u16_x(all16, sb_lo,
					       dtk_sve2_mul255_u16(svunpklo_u16(db8), inv_lo));
		svuint16_t ob_hi = svadd_u16_x(all16, sb_hi,
					       dtk_sve2_mul255_u16(svunpkhi_u16(db8), inv_hi));
		svuint16_t og_lo = svadd_u16_x(all16, sg_lo,
					       dtk_sve2_mul255_u16(svunpklo_u16(dg8), inv_lo));
		svuint16_t og_hi = svadd_u16_x(all16, sg_hi,
					       dtk_sve2_mul255_u16(svunpkhi_u16(dg8), inv_hi));
		svuint16_t or_lo = svadd_u16_x(all16, sr_lo,
					       dtk_sve2_mul255_u16(svunpklo_u16(dr8), inv_lo));
		svuint16_t or_hi = svadd_u16_x(all16, sr_hi,
					       dtk_sve2_mul255_u16(svunpkhi_u16(dr8), inv_hi));
		svuint16_t oa_lo = svadd_u16_x(all16, sa_lo,
					       dtk_sve2_mul255_u16(svunpklo_u16(da8), inv_lo));
		svuint16_t oa_hi = svadd_u16_x(all16, sa_hi,
					       dtk_sve2_mul255_u16(svunpkhi_u16(da8), inv_hi));
		svuint8x4_t o = svcreate4_u8(dtk_sve2_pack_u8(ob_lo, ob_hi),
					     dtk_sve2_pack_u8(og_lo, og_hi),
					     dtk_sve2_pack_u8(or_lo, or_hi),
					     dtk_sve2_pack_u8(oa_lo, oa_hi));
		dtk_sve2_store4_u8(pg, dst + i, o);
	}
}

int dtk_paint_sve2_vector_bytes(void)
{
	if (!dtk_arch_cpu_has_sve2())
		return 0;
	return (int)svcntb();
}

#endif /* DTK_HAVE_SVE2 */
