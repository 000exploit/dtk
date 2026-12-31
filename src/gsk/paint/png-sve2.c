/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional AArch64 SVE2 PNG kernels.
 *
 * This translation unit is the only PNG TU compiled with SVE2 target flags
 * (-march=armv8-a+sve2) and is reached exclusively through GNU ifunc
 * resolvers that probe AT_HWCAP/AT_HWCAP2.  Every loop uses the runtime
 * vector length and predicated tails; scalar kernels in png.c remain the
 * bit-exact reference for all widths/heights/filters/color types.
 */
#include "png-kernels.h"

#if DTK_HAVE_SVE2

#include <arm_sve.h>
#include <string.h>

/* Exact mul255 used by PNG premultiply: for all a,b in 0..255 this equals
 * floor((a*b + 127) / 255), the scalar png_premultiply formula. */
static inline svuint16_t png_sve2_mul255_u16(svuint16_t v, svuint16_t k)
{
	const svbool_t all = svptrue_b16();
	svuint16_t t = svadd_n_u16_x(all, svmul_u16_x(all, v, k), (uint16_t)128);
	return svlsr_n_u16_x(all, svadd_u16_x(all, t, svlsr_n_u16_x(all, t, 8)), 8);
}

static inline svuint8_t png_sve2_pack_u8(svuint16_t lo, svuint16_t hi)
{
	return svuzp1_u8(svqxtnb_u16(lo), svqxtnb_u16(hi));
}

/* ------------------------------------------------------------------ */
/* Adler-32                                                            */
/* ------------------------------------------------------------------ */

/* desc[i] = 255 - i, so loading n lanes at desc + (255 - n) yields
 * weights n, n-1, ..., 1 (n <= 240). */
static const guint8 png_sve2_desc[256] = {
	255, 254, 253, 252, 251, 250, 249, 248, 247, 246, 245, 244, 243, 242, 241, 240,
	239, 238, 237, 236, 235, 234, 233, 232, 231, 230, 229, 228, 227, 226, 225, 224,
	223, 222, 221, 220, 219, 218, 217, 216, 215, 214, 213, 212, 211, 210, 209, 208,
	207, 206, 205, 204, 203, 202, 201, 200, 199, 198, 197, 196, 195, 194, 193, 192,
	191, 190, 189, 188, 187, 186, 185, 184, 183, 182, 181, 180, 179, 178, 177, 176,
	175, 174, 173, 172, 171, 170, 169, 168, 167, 166, 165, 164, 163, 162, 161, 160,
	159, 158, 157, 156, 155, 154, 153, 152, 151, 150, 149, 148, 147, 146, 145, 144,
	143, 142, 141, 140, 139, 138, 137, 136, 135, 134, 133, 132, 131, 130, 129, 128,
	127, 126, 125, 124, 123, 122, 121, 120, 119, 118, 117, 116, 115, 114, 113, 112,
	111, 110, 109, 108, 107, 106, 105, 104, 103, 102, 101, 100, 99, 98, 97, 96,
	95, 94, 93, 92, 91, 90, 89, 88, 87, 86, 85, 84, 83, 82, 81, 80,
	79, 78, 77, 76, 75, 74, 73, 72, 71, 70, 69, 68, 67, 66, 65, 64,
	63, 62, 61, 60, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50, 49, 48,
	47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32,
	31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16,
	15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
};

static const guint8 png_sve2_mod3[256] = {
	0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
	1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1,
	2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2,
	0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
	1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1,
	2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2,
	0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
	1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1,
	2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2,
	0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
	1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1,
	2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2,
	0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
	1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1,
	2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2,
	0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
};

guint32 dtk_sve2_png_adler32(guint32 adler, const guint8 *data, gsize len)
{
	uint64_t a = adler & 0xffffu;
	uint64_t b = (adler >> 16) & 0xffffu;
	const svbool_t all32 = svptrue_b32();
	const svuint8_t ones = svdup_n_u8(1);
	int vl = (int)svcntb();
	int block = vl > 240 ? 240 : vl;
	while (len > 0) {
		gsize chunk = len > 5552 ? 5552 : len;
		len -= chunk;
		gsize off = 0;
		while (off < chunk) {
			int n = (chunk - off) > (gsize)block ? block : (int)(chunk - off);
			svbool_t pg = svwhilelt_b8_s32(0, n);
			svuint8_t d = svld1_u8(pg, data + off);
			svuint8_t w = svld1_u8(pg, png_sve2_desc + (255 - n));
			svuint32_t sl = svdot_u32(svdup_n_u32(0), d, ones);
			svuint32_t wl = svdot_u32(svdup_n_u32(0), d, w);
			uint64_t s = svaddv_u32(all32, sl);
			uint64_t ws = svaddv_u32(all32, wl);
			uint64_t a_old = a;
			a += s;
			b += (uint64_t)n * a_old + ws;
			off += (gsize)n;
		}
		a %= 65521u;
		b %= 65521u;
		data += chunk;
	}
	return (guint32)((b << 16) | a);
}

/* ------------------------------------------------------------------ */
/* PNG row unfiltering                                                 */
/* ------------------------------------------------------------------ */

void dtk_sve2_png_unfilter_up(guint8 *row, const guint8 *prev, gsize len)
{
	if (!prev || len == 0)
		return;
	const svbool_t all = svptrue_b8();
	int step = (int)svcntb();
	for (gsize i = 0; i < len; i += (gsize)step) {
		svbool_t pg = svwhilelt_b8_s64((int64_t)i, (int64_t)len);
		svuint8_t r = svld1_u8(pg, row + i);
		svuint8_t p = svld1_u8(pg, prev + i);
		svst1_u8(pg, row + i, svadd_u8_x(all, r, p));
	}
}

/* Sub filter (bpp 1..4): byte-wise prefix sum per channel with a shift by
 * bpp bytes via svtbl and a carry from the last complete pixel of the prior
 * chunk.  Works for runtime VL; chunks are rounded down to a multiple of bpp
 * so every chunk boundary falls on a pixel boundary. */
void dtk_sve2_png_unfilter_sub(guint8 *row, gsize len, int bpp)
{
	if (len == 0)
		return;
	if (bpp < 1 || bpp > 4) {
		for (gsize i = (gsize)bpp; i < len; i++)
			row[i] = (guint8)(row[i] + row[i - (gsize)bpp]);
		return;
	}
	int vl = (int)svcntb();
	int chunk = (vl / bpp) * bpp;
	if (chunk <= 0)
		return;
	const svbool_t all = svptrue_b8();
	const svuint8_t idx = svindex_u8(0, 1);
	const svuint8_t zero = svdup_n_u8(0);
	svuint8_t carry = zero;
	svuint8_t cmod;
	if (bpp == 1)
		cmod = zero;
	else if (bpp == 2)
		cmod = svand_n_u8_x(all, idx, (uint8_t)1);
	else if (bpp == 4)
		cmod = svand_n_u8_x(all, idx, (uint8_t)3);
	else
		cmod = svld1_u8(all, png_sve2_mod3);
	svuint8_t cbase = svdup_n_u8((uint8_t)(chunk - bpp));
	svuint8_t cidx = svadd_u8_x(all, cbase, cmod);
	for (gsize i = 0; i < len; i += (gsize)chunk) {
		int n = (len - i) > (gsize)chunk ? chunk : (int)(len - i);
		svbool_t pg = svwhilelt_b8_s32(0, n);
		svuint8_t v = svld1_u8(pg, row + i);
		for (int shift = bpp; shift < chunk; shift <<= 1) {
			svbool_t m = svcmpge_n_u8(all, idx, (uint8_t)shift);
			svuint8_t sh = svtbl_u8(v, svsub_n_u8_x(all, idx, (uint8_t)shift));
			v = svadd_u8_x(all, v, svsel_u8(m, sh, zero));
		}
		v = svadd_u8_x(all, v, carry);
		svst1_u8(pg, row + i, v);
		if (i + (gsize)chunk < len)
			carry = svtbl_u8(v, cidx);
	}
}

/* ------------------------------------------------------------------ */
/* PNG decode row conversions (premultiplied ARGB output)              */
/* ------------------------------------------------------------------ */

void dtk_sve2_png_premultiply_rgba8(guint32 *dst, const guint8 *src, int width)
{
	if (width <= 0)
		return;
	const svbool_t all16 = svptrue_b16();
	int step = (int)svcntb();
	for (int x = 0; x < width; x += step) {
		svbool_t pg = svwhilelt_b8_s32(x, width);
		svuint8x4_t in = svld4_u8(pg, src + (gsize)x * 4u);
		svuint8_t r8 = svget4_u8(in, 0);
		svuint8_t g8 = svget4_u8(in, 1);
		svuint8_t b8 = svget4_u8(in, 2);
		svuint8_t a8 = svget4_u8(in, 3);
		svuint16_t a_lo = svunpklo_u16(a8);
		svuint16_t a_hi = svunpkhi_u16(a8);
		svuint16_t r_lo = png_sve2_mul255_u16(svunpklo_u16(r8), a_lo);
		svuint16_t r_hi = png_sve2_mul255_u16(svunpkhi_u16(r8), a_hi);
		svuint16_t g_lo = png_sve2_mul255_u16(svunpklo_u16(g8), a_lo);
		svuint16_t g_hi = png_sve2_mul255_u16(svunpkhi_u16(g8), a_hi);
		svuint16_t b_lo = png_sve2_mul255_u16(svunpklo_u16(b8), a_lo);
		svuint16_t b_hi = png_sve2_mul255_u16(svunpkhi_u16(b8), a_hi);
		svuint8x4_t out = svcreate4_u8(png_sve2_pack_u8(b_lo, b_hi),
					       png_sve2_pack_u8(g_lo, g_hi),
					       png_sve2_pack_u8(r_lo, r_hi),
					       a8);
		svst4_u8(pg, (uint8_t *)(void *)(dst + x), out);
	}
	(void)all16;
}

void dtk_sve2_png_rgb8_to_argb(guint32 *dst, const guint8 *src, int width)
{
	if (width <= 0)
		return;
	int step = (int)svcntb();
	svuint8_t a8 = svdup_n_u8(255);
	for (int x = 0; x < width; x += step) {
		svbool_t pg = svwhilelt_b8_s32(x, width);
		svuint8x3_t in = svld3_u8(pg, src + (gsize)x * 3u);
		svuint8_t r8 = svget3_u8(in, 0);
		svuint8_t g8 = svget3_u8(in, 1);
		svuint8_t b8 = svget3_u8(in, 2);
		svuint8x4_t out = svcreate4_u8(b8, g8, r8, a8);
		svst4_u8(pg, (uint8_t *)(void *)(dst + x), out);
	}
}

void dtk_sve2_png_gray_alpha8(guint32 *dst, const guint8 *src, int width)
{
	if (width <= 0)
		return;
	int step = (int)svcntb();
	for (int x = 0; x < width; x += step) {
		svbool_t pg = svwhilelt_b8_s32(x, width);
		svuint8x2_t in = svld2_u8(pg, src + (gsize)x * 2u);
		svuint8_t g8 = svget2_u8(in, 0);
		svuint8_t a8 = svget2_u8(in, 1);
		svuint16_t a_lo = svunpklo_u16(a8);
		svuint16_t a_hi = svunpkhi_u16(a8);
		svuint16_t p_lo = png_sve2_mul255_u16(svunpklo_u16(g8), a_lo);
		svuint16_t p_hi = png_sve2_mul255_u16(svunpkhi_u16(g8), a_hi);
		svuint8_t p8 = png_sve2_pack_u8(p_lo, p_hi);
		svuint8x4_t out = svcreate4_u8(p8, p8, p8, a8);
		svst4_u8(pg, (uint8_t *)(void *)(dst + x), out);
	}
}

void dtk_sve2_png_gray8(guint32 *dst, const guint8 *src, int width)
{
	if (width <= 0)
		return;
	int step = (int)svcntb();
	svuint8_t a8 = svdup_n_u8(255);
	for (int x = 0; x < width; x += step) {
		svbool_t pg = svwhilelt_b8_s32(x, width);
		svuint8_t v = svld1_u8(pg, src + x);
		svuint8x4_t out = svcreate4_u8(v, v, v, a8);
		svst4_u8(pg, (uint8_t *)(void *)(dst + x), out);
	}
}

/* ------------------------------------------------------------------ */
/* PNG encode row conversion (un-premultiplied RGBA bytes)             */
/* ------------------------------------------------------------------ */

void dtk_sve2_png_unpremultiply_rgba8(guint8 *dst, const guint32 *src, int width)
{
	if (width <= 0)
		return;
	const svbool_t all32 = svptrue_b32();
	const svuint32_t zero = svdup_n_u32(0);
	const svuint32_t one = svdup_n_u32(1u);
	int step = (int)svcntw();
	for (int x = 0; x < width; x += step) {
		svbool_t pg = svwhilelt_b32_s32(x, width);
		svuint32_t p = svld1_u32(pg, src + x);
		svuint32_t a = svlsr_n_u32_x(all32, p, 24);
		svbool_t eq255 = svcmpeq_n_u32(pg, a, 255u);
		svbool_t eq0 = svcmpeq_n_u32(pg, a, 0u);
		guint64 nactive = (guint64)svcntp_b32(all32, pg);
		guint64 n255 = (guint64)svcntp_b32(all32, eq255);
		guint64 n0 = (guint64)svcntp_b32(all32, eq0);
		svuint32_t out;
		if (n255 == nactive) {
			/* Opaque: memory [B,G,R,A] -> [R,G,B,A] (swap R/B). */
			out = svorr_u32_x(all32,
				svlsl_n_u32_x(all32, svand_n_u32_x(all32, p, 0xffu), 16),
				svorr_u32_x(all32, svand_n_u32_x(all32, p, 0xff00u),
					svorr_u32_x(all32, svand_n_u32_x(all32, svlsr_n_u32_x(all32, p, 16), 0xffu),
						    svand_n_u32_x(all32, p, 0xff000000u))));
		} else if (n0 == nactive) {
			out = zero;
		} else {
			/* SVE2 vector integer divide: exact scalar formula
			 * min(255, (c*255 + a/2)/a) for a!=0, 255/0 cases. */
			svuint32_t r = svand_n_u32_x(all32, svlsr_n_u32_x(all32, p, 16), 0xffu);
			svuint32_t g = svand_n_u32_x(all32, svlsr_n_u32_x(all32, p, 8), 0xffu);
			svuint32_t b = svand_n_u32_x(all32, p, 0xffu);
			svbool_t azero = svcmpeq_n_u32(all32, a, 0u);
			svuint32_t den = svsel_u32(azero, one, a);
			svuint32_t half = svlsr_n_u32_x(all32, den, 1);
			svuint32_t nr = svadd_u32_x(all32, svmul_n_u32_x(all32, r, 255u), half);
			svuint32_t ng = svadd_u32_x(all32, svmul_n_u32_x(all32, g, 255u), half);
			svuint32_t nb = svadd_u32_x(all32, svmul_n_u32_x(all32, b, 255u), half);
			svuint32_t qr = svmin_n_u32_x(all32, svdiv_u32_x(all32, nr, den), 255u);
			svuint32_t qg = svmin_n_u32_x(all32, svdiv_u32_x(all32, ng, den), 255u);
			svuint32_t qb = svmin_n_u32_x(all32, svdiv_u32_x(all32, nb, den), 255u);
			qr = svsel_u32(eq0, zero, qr);
			qg = svsel_u32(eq0, zero, qg);
			qb = svsel_u32(eq0, zero, qb);
			out = svorr_u32_x(all32, qr,
				svorr_u32_x(all32, svlsl_n_u32_x(all32, qg, 8),
					svorr_u32_x(all32, svlsl_n_u32_x(all32, qb, 16),
						    svlsl_n_u32_x(all32, a, 24))));
		}
		svst1_u32(pg, (uint32_t *)(void *)(dst + (gsize)x * 4u), out);
	}
}

int dtk_png_sve2_vector_bytes(void)
{
	if (!dtk_arch_cpu_has_sve2())
		return 0;
	return (int)svcntb();
}

#endif /* DTK_HAVE_SVE2 */
