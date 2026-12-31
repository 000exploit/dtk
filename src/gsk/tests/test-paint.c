/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Unit tests for the DTK paint layer (internal API). */
#include "paint-private.h"
#include "paint-kernels.h"
#include "png-kernels.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define CHECK_NEAR(actual, expected, eps) \
	do { \
		int _a = (int)(actual), _e = (int)(expected); \
		if (_a < _e - (eps) || _a > _e + (eps)) { \
			fprintf(stderr, "FAIL %s:%d: %d != %d (eps %d)\n", __FILE__, \
				__LINE__, _a, _e, (int)(eps)); \
			failures++; \
		} \
	} while (0)

static guint32 pixel_at(DtkPaintSurface *s, int x, int y)
{
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride + (gsize)x * 4);
}

static void test_region(void)
{
	DtkRegion r;
	dtk_region_init(&r);
	CHECK(dtk_region_is_empty(&r));
	dtk_region_add_xywh(&r, 0, 0, 10, 10);
	CHECK(!dtk_region_is_empty(&r));
	dtk_region_add_xywh(&r, 5, 5, 10, 10); /* overlaps -> merged */
	CHECK(r.n_rects == 1);
	DtkRect b;
	CHECK(dtk_region_get_bounds(&r, &b));
	CHECK(b.x == 0 && b.y == 0 && b.width == 15 && b.height == 15);
	dtk_region_add_xywh(&r, 50, 50, 5, 5);
	CHECK(r.n_rects == 2);
	dtk_region_intersect_rect(&r, &(DtkRect){ 0, 0, 10, 10 });
	CHECK(r.n_rects == 1 && r.rects[0].width == 10 && r.rects[0].height == 10);
	dtk_region_translate(&r, 3, 4);
	CHECK(r.rects[0].x == 3 && r.rects[0].y == 4);
	DtkRect hit = { 10, 10, 2, 2 };
	CHECK(dtk_region_intersects_rect(&r, &hit));
	DtkRect miss = { 100, 100, 2, 2 };
	CHECK(!dtk_region_intersects_rect(&r, &miss));
	dtk_region_clear(&r);
	CHECK(dtk_region_is_empty(&r));
	CHECK(!dtk_region_intersects_rect(&r, &hit));
	dtk_region_free(&r);
}

static void test_scalar_equivalence(void)
{
	/* Render an identical pattern through the dispatched SIMD kernels and
	 * the runtime scalar fallback; output must be bit-exact. */
	DtkPaintSurface *a = dtk_paint_surface_new(160, 96, DTK_PAINT_ARGB8888);
	DtkPaintSurface *b = dtk_paint_surface_new(160, 96, DTK_PAINT_ARGB8888);
	DtkPaintSurface *layer = dtk_paint_surface_new(32, 24, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(layer, 0);
	for (int y = 0; y < 24; y++)
		for (int x = 0; x < 32; x++) {
			guint32 px;
			switch ((x + y * 3) % 4) {
			case 0: px = 0x00000000u; break;
			case 1: px = 0xff204060u; break;
			case 2: px = 0x80402010u; break;
			default: px = 0xc0336699u; break;
			}
			*(guint32 *)(void *)(layer->pixels + (gsize)y * layer->stride +
					    (gsize)x * 4) = px;
		}
	for (int pass = 0; pass < 2; pass++) {
		dtk_paint_set_scalar_mode(pass == 1);
		DtkPaintSurface *s = pass == 0 ? a : b;
		dtk_paint_surface_clear(s, 0xff102030u);
		DtkPaintCanvas c;
		dtk_canvas_init(&c, s);
		/* Opaque + alpha integral fills (solid-fill and blend spans). */
		dtk_canvas_fill_rect(&c, 1, 2, 20, 10, 0xff00ff00u);
		dtk_canvas_fill_rect(&c, 22, 4, 33, 17, 0x80ff4020u);
		dtk_canvas_fill_rect(&c, 3.5f, 5.25f, 11.5f, 7.75f, 0x804080ffu);
		dtk_canvas_set_opacity(&c, 0.75f);
		dtk_canvas_fill_rect(&c, 60, 2, 24, 18, 0xff112233u);
		dtk_canvas_fill_rounded_rect(&c, 90, 2, 40, 22, 8.0f, 0xffffffffu);
		dtk_canvas_set_opacity(&c, 1.0f);
		/* Rounded rects, including fractional bounds and alpha. */
		dtk_canvas_fill_rounded_rect(&c, 5.0f, 20.0f, 37.0f, 29.0f, 8.5f,
					     0xffabcdefu);
		dtk_canvas_fill_rounded_rect(&c, 50.5f, 6.25f, 24.5f, 19.5f, 6.0f,
					     0x60ff00ffu);
		dtk_canvas_fill_rounded_rect(&c, 110, 28, 44, 26, 12.0f, 0x8020ff40u);
		/* Rounded clip with opaque + alpha fill and partially clipped text. */
		dtk_canvas_save(&c);
		dtk_canvas_push_clip(&c, 10, 52, 90, 34, 12.0f);
		dtk_canvas_fill_rect(&c, 0, 0, 160, 96, 0xff112233u);
		dtk_canvas_fill_rect(&c, 20, 56, 40, 20, 0x80ff8000u);
		dtk_canvas_draw_text(&c, "Hello, DTK!", 12, 57, 0xffffffffu);
		dtk_canvas_draw_text(&c, "Clipped-tail", 50, 66, 0x80ffffffu);
		dtk_canvas_restore(&c);
		/* Text fast path, partial clip and translucent glyphs. */
		dtk_canvas_draw_text(&c, "Scalar/NEON A8->ARGB", 2, 10, 0xffffffffu);
		dtk_canvas_save(&c);
		dtk_canvas_push_clip(&c, 30, 20, 40, 40, 0.0f);
		dtk_canvas_draw_text(&c, "Clip!", 24, 30, 0xffffffffu);
		dtk_canvas_restore(&c);
		dtk_canvas_draw_text(&c, "Alpha", 70, 70, 0x8000ff80u);
		/* Cached-layer composite: integral translate (opaque + fractional
		 * opacity), scaled nearest and partially clipped draws. */
		dtk_canvas_draw_surface_scaled(&c, layer, 40.0f, 60.0f, 32.0f, 24.0f, 1.0f);
		dtk_canvas_draw_surface_scaled(&c, layer, 20.0f, 50.0f, 32.0f, 24.0f, 0.73f);
		dtk_canvas_draw_surface_scaled(&c, layer, 105.3f, 58.2f, 48.0f, 36.0f, 0.5f);
		dtk_canvas_draw_surface_scaled(&c, layer, -4.0f, 70.0f, 32.0f, 24.0f, 0.9f);
		dtk_canvas_draw_surface_scaled(&c, layer, 148.5f, 78.0f, 32.0f, 24.0f, 0.8f);
		/* Scaled premultiplied blit (texture path) including fractional
		 * bounds and global opacity must also match bit-exactly. */
		dtk_canvas_blit_premultiplied(&c, layer, 86.5f, 15.25f, 64.0f, 50.0f);
		dtk_canvas_save(&c);
		dtk_canvas_set_opacity(&c, 0.6f);
		dtk_canvas_blit_premultiplied(&c, layer, 5.3f, 60.2f, 40.0f, 30.0f);
		dtk_canvas_restore(&c);
	}
	dtk_paint_set_scalar_mode(FALSE);
	CHECK(a->stride == b->stride && a->width == b->width && a->height == b->height);
	CHECK(memcmp(a->pixels, b->pixels, (gsize)a->stride * a->height) == 0);
	dtk_paint_surface_free(a);
	dtk_paint_surface_free(b);
	dtk_paint_surface_free(layer);
}

enum {
	PARITY_MAXW = 320,
	PARITY_PAD = 8
};

static guint32 test_rng_state = 0x9e3779b9u;

static guint32 test_rng(void)
{
	guint32 x = test_rng_state;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	test_rng_state = x;
	return x;
}

static guint32 test_premul_pixel(void)
{
	guint32 a = test_rng() & 0xffu;
	guint32 r = a ? test_rng() % (a + 1u) : 0u;
	guint32 g = a ? test_rng() % (a + 1u) : 0u;
	guint32 b = a ? test_rng() % (a + 1u) : 0u;
	return (a << 24) | (r << 16) | (g << 8) | b;
}

/* Run one kernel through every available implementation on identical,
 * possibly unaligned inputs and compare bit-for-bit with the scalar
 * reference; also verify guard regions around the destination span. */
static void run_kernel_parity(DtkPaintKernelId kid, const char *name, int width,
			      int pix_off, int cov_off, const guint32 *dst_in,
			      const guint32 *src_in, const guint8 *cov_in,
			      guint32 argb, guint32 alpha, guint8 bits)
{
	const DtkPaintImpl impls[13] = { DTK_PAINT_IMPL_SCALAR, DTK_PAINT_IMPL_NEON,
					DTK_PAINT_IMPL_SVE2,
					DTK_PAINT_IMPL_X86_64_SSE2,
					DTK_PAINT_IMPL_X86_64_SSSE3,
					DTK_PAINT_IMPL_X86_64_SSE41,
					DTK_PAINT_IMPL_X86_64_AVX2,
					DTK_PAINT_IMPL_X86_32,
					DTK_PAINT_IMPL_X86_32_SSE,
					DTK_PAINT_IMPL_X86_32_SSE2,
					DTK_PAINT_IMPL_X86_32_SSSE3,
					DTK_PAINT_IMPL_X86_32_SSE41,
					DTK_PAINT_IMPL_X86_32_AVX2 };
	guint32 out[13][PARITY_MAXW + 2 * PARITY_PAD];
	guint32 srcbuf[13][PARITY_MAXW + 2 * PARITY_PAD];
	guint8 covbuf[13][PARITY_MAXW + 2 * PARITY_PAD];
	gboolean ok[13];
	int total = PARITY_MAXW + 2 * PARITY_PAD;

	if (width > PARITY_MAXW || pix_off >= PARITY_PAD || cov_off >= PARITY_PAD)
		return;
	for (int k = 0; k < 13; k++) {
		DtkPaintImpl impl = impls[k];
		ok[k] = dtk_paint_kernel_available(kid, impl);
		if (!ok[k])
			continue;
		for (int j = 0; j < total; j++) {
			out[k][j] = 0xdead0000u ^ (guint32)j;
			srcbuf[k][j] = 0xbeef0000u ^ (guint32)j;
			covbuf[k][j] = 0xa5;
		}
		guint32 *dst = &out[k][PARITY_PAD + pix_off];
		guint32 *src = &srcbuf[k][PARITY_PAD + pix_off];
		guint8 *cov = &covbuf[k][PARITY_PAD + cov_off];
		memcpy(dst, dst_in, (gsize)width * sizeof(guint32));
		if (src_in)
			memcpy(src, src_in, (gsize)width * sizeof(guint32));
		if (cov_in)
			memcpy(cov, cov_in, (gsize)width);
		DtkPaintKernelCall call = { dst, src, cov, width, argb, alpha, bits };
		CHECK(dtk_paint_kernel_run(kid, impl, &call));
		for (int j = 0; j < PARITY_PAD + pix_off; j++)
			CHECK(out[k][j] == (0xdead0000u ^ (guint32)j));
		for (int j = PARITY_PAD + pix_off + width; j < total; j++)
			CHECK(out[k][j] == (0xdead0000u ^ (guint32)j));
		for (int j = 0; j < PARITY_PAD + cov_off; j++)
			CHECK(covbuf[k][j] == 0xa5);
		for (int j = PARITY_PAD + cov_off + width; j < total; j++)
			CHECK(covbuf[k][j] == 0xa5);
	}
	if (!ok[0])
		return;
	for (int k = 1; k < 13; k++) {
		if (!ok[k])
			continue;
		if (memcmp(&out[0][PARITY_PAD + pix_off],
			   &out[k][PARITY_PAD + pix_off],
			   (gsize)width * sizeof(guint32)) != 0) {
			fprintf(stderr, "FAIL %s width=%d pix_off=%d impl=%d mismatch\n",
				name, width, pix_off, (int)impls[k]);
			failures++;
		}
	}
}

static void test_kernel_parity(void)
{
	static const int widths[] = {
		0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 15, 16, 17, 23, 24, 25,
		31, 32, 33, 47, 48, 49, 63, 64, 65, 79, 80, 127, 128, 129,
		255, 256, 257, 300
	};
	static const int offsets[] = { 0, 1, 3 };
	static const guint32 fill_colors[] = {
		0x00000000u, 0xffffffffu, 0xff000000u, 0xff123456u, 0x80123456u
	};
	static const guint32 uniform_argbs[] = {
		0xffffffffu, 0x80ff4020u, 0xff000000u, 0x01010203u,
		0x80ffffffu, 0x7f123456u, 0x00000000u
	};
	static const guint32 uniform_covs[] = { 0, 1, 80, 127, 128, 254, 255 };
	static const guint32 glyph_colors[] = {
		0xffffffffu, 0xff112233u, 0xff000000u, 0x80010203u
	};
	static const guint32 premul_alphas[] = { 0, 1, 127, 128, 254, 255 };
	guint32 dst_in[PARITY_MAXW];
	guint32 src_in[PARITY_MAXW];
	guint8 cov_in[PARITY_MAXW];
	int nwidths = (int)(sizeof(widths) / sizeof(widths[0]));

	/* Opaque fill spans. */
	for (int wi = 0; wi < nwidths; wi++) {
		int w = widths[wi];
		for (int oi = 0; oi < 3; oi++) {
			int off = offsets[oi];
			for (int j = 0; j < w; j++)
				dst_in[j] = test_rng();
			for (unsigned ci = 0; ci < sizeof(fill_colors) / sizeof(fill_colors[0]);
			     ci++)
				run_kernel_parity(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, "fill",
						  w, off, 0, dst_in, NULL, NULL,
						  fill_colors[ci], 0, 0);
		}
	}

	/* Straight ARGB uniform-coverage blends. */
	for (int wi = 0; wi < nwidths; wi++) {
		int w = widths[wi];
		for (int oi = 0; oi < 3; oi++) {
			int off = offsets[oi];
			for (int j = 0; j < w; j++)
				dst_in[j] = test_rng();
			for (unsigned ai = 0; ai < sizeof(uniform_argbs) / sizeof(uniform_argbs[0]);
			     ai++) {
				for (unsigned ci = 0;
				     ci < sizeof(uniform_covs) / sizeof(uniform_covs[0]); ci++) {
					if (((ai + ci + (unsigned)wi + (unsigned)off) % 5) != 0 &&
					    wi > 8)
						continue;
					run_kernel_parity(DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM,
							  "uniform", w, off, 0, dst_in, NULL,
							  NULL, uniform_argbs[ai],
							  uniform_covs[ci], 0);
				}
			}
		}
	}

	/* 1-bit glyph row blits: all 256 bitmap patterns. */
	for (int bits = 0; bits < 256; bits++) {
		for (int oi = 0; oi < 3; oi++) {
			int off = offsets[oi];
			for (int j = 0; j < 8; j++)
				dst_in[j] = test_rng();
			run_kernel_parity(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT, "glyph_bits",
					  8, off, 0, dst_in, NULL, NULL,
					  glyph_colors[(bits + oi) % 4], 0,
					  (guint8)bits);
		}
	}

	/* A8 coverage rows blended with opaque foreground colour. */
	for (int wi = 0; wi < nwidths; wi++) {
		int w = widths[wi];
		for (int oi = 0; oi < 3; oi++) {
			int off = offsets[oi];
			int coff = (off + 1) & 3;
			for (int j = 0; j < w; j++)
				dst_in[j] = test_premul_pixel();
			for (int pattern = 0; pattern < 6; pattern++) {
				for (int j = 0; j < w; j++) {
					switch (pattern) {
					case 0: cov_in[j] = 0; break;
					case 1: cov_in[j] = 255; break;
					case 2: cov_in[j] = (j & 1) ? 255 : 0; break;
					case 3: cov_in[j] = (guint8)j; break;
					case 4: cov_in[j] = (guint8)test_rng(); break;
					default:
						cov_in[j] = (j % 3 == 0) ? 0 :
							    (j % 3 == 1) ? 255 :
									   (guint8)(1 + (j % 254));
						break;
					}
				}
				run_kernel_parity(DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE,
						  "glyph_opaque", w, off, coff, dst_in,
						  NULL, cov_in,
						  glyph_colors[(wi + pattern) % 4], 0, 0);
			}
		}
	}

	/* Premultiplied layer spans, alpha=255. */
	for (int wi = 0; wi < nwidths; wi++) {
		int w = widths[wi];
		for (int oi = 0; oi < 3; oi++) {
			int off = offsets[oi];
			for (int trial = 0; trial < 2; trial++) {
				for (int j = 0; j < w; j++) {
					dst_in[j] = test_premul_pixel();
					src_in[j] = test_premul_pixel();
				}
				run_kernel_parity(DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255,
						  "premul255", w, off, 0, dst_in, src_in, NULL,
						  0, 0, 0);
			}
		}
	}

	/* Premultiplied layer spans with uniform opacity. */
	for (int wi = 0; wi < nwidths; wi++) {
		int w = widths[wi];
		for (int oi = 0; oi < 3; oi++) {
			int off = offsets[oi];
			for (int j = 0; j < w; j++) {
				dst_in[j] = test_premul_pixel();
				src_in[j] = test_premul_pixel();
			}
			for (unsigned ai = 0;
			     ai < sizeof(premul_alphas) / sizeof(premul_alphas[0]); ai++) {
				if (((ai + (unsigned)wi + (unsigned)off) % 3) != 0 && wi > 8)
					continue;
				run_kernel_parity(DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA,
						  "premul_alpha", w, off, 0, dst_in, src_in,
						  NULL, 0, premul_alphas[ai], 0);
			}
		}
	}
}

static void test_dispatch_selection(void)
{
	printf("test-paint: isa=%s\n", dtk_arch_isa_name());
	printf("test-paint: selected fill=%d blend=%d glyph=%d a8=%d premul255=%d premulA=%d\n",
	       (int)dtk_paint_selected_impl(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE),
	       (int)dtk_paint_selected_impl(DTK_PAINT_KERNEL_BLEND_SPAN_UNIFORM),
	       (int)dtk_paint_selected_impl(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT),
	       (int)dtk_paint_selected_impl(DTK_PAINT_KERNEL_BLEND_GLYPH_ROW_OPAQUE),
	       (int)dtk_paint_selected_impl(DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_255),
	       (int)dtk_paint_selected_impl(DTK_PAINT_KERNEL_BLEND_PREMUL_SPAN_ALPHA));
	printf("test-paint: available NEON=%d SVE2=%d x86_64=(%d,%d,%d,%d) x86_32=(%d,%d,%d,%d,%d,%d)\n",
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_NEON),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_SVE2),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_64_SSE2),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_64_SSSE3),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_64_SSE41),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_64_AVX2),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_32),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_32_SSE),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_32_SSE2),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_32_SSSE3),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_32_SSE41),
	       dtk_paint_kernel_available(DTK_PAINT_KERNEL_FILL_SPAN_OPAQUE, DTK_PAINT_IMPL_X86_32_AVX2));
	dtk_paint_set_scalar_mode(FALSE);
	DtkPaintSurface *s = dtk_paint_surface_new(160, 4, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0xff102030u);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);
	/* Wide enough to route through the SVE2 ifunc path when available. */
	dtk_canvas_fill_rect(&c, 0, 0, 160, 4, 0xff112233u);
	dtk_canvas_fill_rect(&c, 0, 0, 160, 4, 0x80ff4020u);
	dtk_canvas_draw_text(&c, "ifunc SVE2 NEON scalar", 0, 0, 0xffffffffu);

	gboolean have_sve2 =
		dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
					   DTK_PAINT_IMPL_SVE2);
	DtkPaintImpl glyph_expected;
	if (have_sve2) {
		int vl = dtk_paint_sve2_vector_bytes();
		CHECK(vl >= 16 && (vl % 16) == 0);
		glyph_expected = DTK_PAINT_IMPL_SVE2;
	} else {
		CHECK(dtk_paint_sve2_vector_bytes() == 0);
		if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
					       DTK_PAINT_IMPL_NEON))
			glyph_expected = DTK_PAINT_IMPL_NEON;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_64_AVX2))
			glyph_expected = DTK_PAINT_IMPL_X86_64_AVX2;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_64_SSE41))
			glyph_expected = DTK_PAINT_IMPL_X86_64_SSE41;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_64_SSSE3))
			glyph_expected = DTK_PAINT_IMPL_X86_64_SSSE3;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_64_SSE2))
			glyph_expected = DTK_PAINT_IMPL_X86_64_SSE2;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_32_AVX2))
			glyph_expected = DTK_PAINT_IMPL_X86_32_AVX2;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_32_SSE41))
			glyph_expected = DTK_PAINT_IMPL_X86_32_SSE41;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_32_SSSE3))
			glyph_expected = DTK_PAINT_IMPL_X86_32_SSSE3;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_32_SSE2))
			glyph_expected = DTK_PAINT_IMPL_X86_32_SSE2;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_32_SSE))
			glyph_expected = DTK_PAINT_IMPL_X86_32_SSE;
		else if (dtk_paint_kernel_available(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT,
						    DTK_PAINT_IMPL_X86_32))
			glyph_expected = DTK_PAINT_IMPL_X86_32;
		else
			glyph_expected = DTK_PAINT_IMPL_SCALAR;
	}
	/* The ifunc resolver for the dense bitmap glyph kernel selects SVE2
	 * whenever the build includes it and HWCAP2 reports SVE2. */
	CHECK(dtk_paint_selected_impl(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT) ==
	      glyph_expected);
	for (int k = 0; k < DTK_PAINT_KERNEL_COUNT; k++) {
		DtkPaintImpl sel = dtk_paint_selected_impl((DtkPaintKernelId)k);
		CHECK(dtk_paint_kernel_available((DtkPaintKernelId)k, sel));
		if (!have_sve2)
			CHECK(sel != DTK_PAINT_IMPL_SVE2);
	}
	/* Runtime scalar override must not change the resolved pointer choice,
	 * but must force every paint wrapper onto the scalar reference path. */
	dtk_paint_set_scalar_mode(TRUE);
	CHECK(dtk_paint_get_scalar_mode());
	CHECK(dtk_paint_selected_impl(DTK_PAINT_KERNEL_GLYPH_ROW_BLIT) ==
	      glyph_expected);
	dtk_canvas_fill_rect(&c, 0, 0, 160, 4, 0xff112233u);
	dtk_canvas_fill_rect(&c, 0, 0, 160, 4, 0x80ff4020u);
	dtk_canvas_draw_text(&c, "scalar override", 0, 0, 0xffffffffu);
	dtk_paint_set_scalar_mode(FALSE);
	dtk_paint_surface_free(s);
}

static void test_clear_rect(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(32, 24, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0xff112233u);
	DtkRect r = { 5, 4, 10, 8 };
	dtk_paint_surface_clear_rect(s, &r, 0xffabcdefu);
	CHECK(pixel_at(s, 5, 4) == 0xffabcdefu);
	CHECK(pixel_at(s, 14, 11) == 0xffabcdefu);
	CHECK(pixel_at(s, 4, 4) == 0xff112233u);
	CHECK(pixel_at(s, 15, 4) == 0xff112233u);
	CHECK(pixel_at(s, 5, 3) == 0xff112233u);
	CHECK(pixel_at(s, 5, 12) == 0xff112233u);
	/* Clipping to surface bounds is safe. */
	DtkRect out = { -5, -5, 100, 100 };
	dtk_paint_surface_clear_rect(s, &out, 0);
	CHECK(pixel_at(s, 0, 0) == 0);
	CHECK(pixel_at(s, 31, 23) == 0);
	dtk_paint_surface_free(s);
}

static void test_fill_blend(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(64, 48, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);

	dtk_canvas_fill_rect(&c, 0, 0, 64, 48, 0xffff0000u);
	CHECK(pixel_at(s, 0, 0) == 0xffff0000u);
	CHECK(pixel_at(s, 63, 47) == 0xffff0000u);

	/* 50% blue over opaque red: premultiplied result ≈ (a=255, r=127, g=0, b=128) */
	dtk_canvas_fill_rect(&c, 10, 10, 10, 10, 0x800000ffu);
	guint32 p = pixel_at(s, 15, 15);
	CHECK(dtk_argb_a(p) == 255);
	CHECK(dtk_argb_r(p) >= 126 && dtk_argb_r(p) <= 128);
	CHECK(dtk_argb_g(p) == 0);
	CHECK(dtk_argb_b(p) >= 127 && dtk_argb_b(p) <= 129);
	/* outside remains pure red */
	CHECK(pixel_at(s, 9, 15) == 0xffff0000u);

	/* opacity multiplies coverage */
	dtk_paint_surface_clear(s, 0);
	dtk_canvas_init(&c, s);
	dtk_canvas_set_opacity(&c, 0.5f);
	dtk_canvas_fill_rect(&c, 0, 0, 10, 10, 0xffffffffu);
	p = pixel_at(s, 5, 5);
	CHECK(dtk_argb_a(p) >= 127 && dtk_argb_a(p) <= 128);
	dtk_canvas_set_opacity(&c, 1.0f);

	/* fractional rect edges produce anti-aliased coverage */
	dtk_paint_surface_clear(s, 0);
	dtk_canvas_init(&c, s);
	dtk_canvas_fill_rect(&c, 2.5f, 2.0f, 4.0f, 4.0f, 0xffffffffu);
	guint32 edge = pixel_at(s, 2, 3);
	CHECK(dtk_argb_a(edge) > 100 && dtk_argb_a(edge) < 160);
	CHECK(pixel_at(s, 4, 3) == 0xffffffffu);
	CHECK(pixel_at(s, 1, 3) == 0);

	dtk_paint_surface_free(s);
}

static void test_rounded_and_clip(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(40, 40, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);

	dtk_canvas_fill_rounded_rect(&c, 0, 0, 32, 32, 8.0f, 0xffffffffu);
	CHECK(pixel_at(s, 16, 16) == 0xffffffffu);
	CHECK(dtk_argb_a(pixel_at(s, 0, 0)) == 0);
	CHECK(dtk_argb_a(pixel_at(s, 32, 16)) == 0);
	int partial = 0;
	for (int y = 0; y < 8; y++)
		for (int x = 0; x < 8; x++) {
			guint32 a = dtk_argb_a(pixel_at(s, x, y));
			if (a > 0 && a < 255)
				partial++;
		}
	CHECK(partial > 3);
	CHECK(pixel_at(s, 15, 0) == 0xffffffffu); /* top edge midpoint filled */

	/* clip rect */
	dtk_paint_surface_clear(s, 0);
	dtk_canvas_init(&c, s);
	dtk_canvas_save(&c);
	dtk_canvas_push_clip(&c, 10, 10, 10, 10, 0.0f);
	dtk_canvas_fill_rect(&c, 0, 0, 40, 40, 0xffff0000u);
	dtk_canvas_restore(&c);
	CHECK(pixel_at(s, 9, 9) == 0);
	CHECK(pixel_at(s, 10, 10) == 0xffff0000u);
	CHECK(pixel_at(s, 19, 19) == 0xffff0000u);
	CHECK(pixel_at(s, 20, 20) == 0);

	/* translation + clip stacking */
	dtk_paint_surface_clear(s, 0);
	dtk_canvas_init(&c, s);
	dtk_canvas_push_clip(&c, 0, 0, 20, 20, 0.0f);
	dtk_canvas_translate(&c, 10.0f, 10.0f);
	dtk_canvas_fill_rect(&c, 0, 0, 100, 100, 0xff00ff00u);
	CHECK(pixel_at(s, 5, 5) == 0);
	CHECK(pixel_at(s, 12, 12) == 0xff00ff00u);
	CHECK(pixel_at(s, 22, 22) == 0);

	/* rounded clip masks child fills at corners */
	dtk_paint_surface_clear(s, 0);
	dtk_canvas_init(&c, s);
	dtk_canvas_push_clip(&c, 0, 0, 40, 40, 12.0f);
	dtk_canvas_fill_rect(&c, 0, 0, 40, 40, 0xff0000ffu);
	CHECK(pixel_at(s, 20, 20) == 0xff0000ffu);
	CHECK(dtk_argb_a(pixel_at(s, 0, 0)) == 0);

	dtk_paint_surface_free(s);
}

static void test_text(void)
{
	int w = 0, h = 0;
	dtk_text_measure("Hello", &w, &h);
	CHECK(w == 40 && h == 16);
	dtk_text_measure("Hi\nThere", &w, &h);
	CHECK(w == 40 && h == 32);
	dtk_text_measure("", &w, &h);
	CHECK(w == 0 && h == 16);
	CHECK(dtk_text_line_count("a\nb\nc") == 3);
	CHECK(dtk_text_line_count("") == 1);

	DtkGlyph g;
	CHECK(dtk_text_lookup_glyph('A', &g));
	CHECK(g.width == 8 && g.height == 16 && g.advance == 8);
	/* cache hit returns identical data */
	DtkGlyph g2;
	CHECK(dtk_text_lookup_glyph('A', &g2));
	CHECK(g2.rows == g.rows);
	CHECK(!dtk_text_lookup_glyph(0x4e00, &g2)); /* unmapped -> '?' fallback */
	CHECK(dtk_text_lookup_glyph(0xe9, &g2));    /* Latin-1 supported */

	DtkPaintSurface *s = dtk_paint_surface_new(120, 40, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);
	dtk_canvas_draw_text(&c, "Hello", 4, 4, 0xffffffffu);
	int lit = 0;
	for (int y = 0; y < 40; y++)
		for (int x = 0; x < 120; x++)
			if (pixel_at(s, x, y) == 0xffffffffu)
				lit++;
	CHECK(lit > 30);
	/* nothing drawn outside the text advance box */
	CHECK(pixel_at(s, 0, 0) == 0);
	CHECK(pixel_at(s, 60, 30) == 0);

	/* text respects the clip */
	dtk_paint_surface_clear(s, 0);
	dtk_canvas_init(&c, s);
	dtk_canvas_push_clip(&c, 0, 0, 20, 40, 0.0f);
	dtk_canvas_draw_text(&c, "Hello", 0, 0, 0xffffffffu);
	CHECK(pixel_at(s, 30, 8) == 0);

	dtk_paint_surface_free(s);
}

/* Minimal PNG reader for stored-DEFLATE RGBA images produced by our writer. */
static guint32 read_be32(const guint8 *p)
{
	return ((guint32)p[0] << 24) | ((guint32)p[1] << 16) | ((guint32)p[2] << 8) | p[3];
}

static gboolean decode_png_stored(const guint8 *data, gsize len, int *out_w, int *out_h,
				  guint8 **out_rgba)
{
	static const guint8 sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	if (len < 8 || memcmp(data, sig, 8) != 0)
		return FALSE;
	gsize pos = 8;
	int w = 0, h = 0;
	guint8 *idat = NULL;
	gsize idat_len = 0;
	gboolean saw_iend = FALSE;
	while (pos + 12 <= len) {
		guint32 clen = read_be32(data + pos);
		const guint8 *type = data + pos + 4;
		const guint8 *payload = data + pos + 8;
		if (pos + 12 + clen > len)
			return FALSE;
		if (memcmp(type, "IHDR", 4) == 0) {
			if (clen != 13)
				return FALSE;
			w = (int)read_be32(payload);
			h = (int)read_be32(payload + 4);
			if (payload[8] != 8 || payload[9] != 6)
				return FALSE;
		} else if (memcmp(type, "IDAT", 4) == 0) {
			idat = g_realloc(idat, idat_len + clen);
			memcpy(idat + idat_len, payload, clen);
			idat_len += clen;
		} else if (memcmp(type, "IEND", 4) == 0) {
			saw_iend = TRUE;
			pos += 12 + clen;
			break;
		}
		pos += 12 + clen;
	}
	if (!idat || !saw_iend || pos != len || w <= 0 || h <= 0)
		return FALSE;
	/* zlib header */
	if (idat_len < 6 || idat[0] != 0x78 || (idat[1] & 0x20) != 0 ||
	    (((guint)idat[0] << 8) | idat[1]) % 31 != 0)
		return FALSE;
	gsize zpos = 2;
	gsize raw_cap = (gsize)h * (1 + (gsize)w * 4);
	guint8 *raw = g_malloc(raw_cap);
	gsize raw_len = 0;
	gboolean final_block = FALSE;
	while (!final_block) {
		if (zpos + 5 > idat_len - 4)
			return FALSE;
		guint8 bh = idat[zpos];
		final_block = (bh & 1) != 0;
		if (((bh >> 1) & 3) != 0)
			return FALSE; /* stored blocks only */
		guint16 blen = (guint16)(idat[zpos + 1] | (idat[zpos + 2] << 8));
		guint16 nlen = (guint16)(idat[zpos + 3] | (idat[zpos + 4] << 8));
		if ((blen ^ 0xffff) != nlen)
			return FALSE;
		zpos += 5;
		if (zpos + blen > idat_len - 4 || raw_len + blen > raw_cap)
			return FALSE;
		memcpy(raw + raw_len, idat + zpos, blen);
		raw_len += blen;
		zpos += blen;
	}
	if (raw_len != raw_cap)
		return FALSE;
	guint32 adler = read_be32(idat + idat_len - 4);
	if (adler != dtk_png_adler32(1, raw, raw_len))
		return FALSE;
	guint8 *rgba = g_malloc((gsize)w * (gsize)h * 4);
	for (int y = 0; y < h; y++) {
		const guint8 *row = raw + (gsize)y * (1 + (gsize)w * 4);
		if (row[0] != 0)
			return FALSE;
		memcpy(rgba + (gsize)y * (gsize)w * 4, row + 1, (gsize)w * 4);
	}
	g_free(raw);
	g_free(idat);
	*out_w = w;
	*out_h = h;
	*out_rgba = rgba;
	return TRUE;
}

static void test_png(void)
{
	CHECK(dtk_png_adler32(1, (const guint8 *)"Wikipedia", 9) == 0x11e60398u);
	CHECK(dtk_png_crc32((const guint8 *)"123456789", 9) == 0xcbf43926u);

	DtkPaintSurface *s = dtk_paint_surface_new(4, 3, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);
	dtk_canvas_fill_rect(&c, 0, 0, 4, 3, 0xff112233u);
	dtk_canvas_fill_rect(&c, 1, 1, 1, 1, 0x80ffffffu); /* blended pixel */
	GBytes *bytes = dtk_paint_surface_encode_png(s);
	CHECK(bytes != NULL);
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	int w = 0, h = 0;
	guint8 *rgba = NULL;
	CHECK(decode_png_stored(data, size, &w, &h, &rgba));
	if (rgba) {
		CHECK(w == 4 && h == 3);
		/* top-left pixel opaque 0x112233 -> RGBA */
		CHECK(rgba[0] == 0x11 && rgba[1] == 0x22 && rgba[2] == 0x33 && rgba[3] == 0xff);
		/* blended pixel at (1,1): premultiplied over 0x112233 */
		guint32 expect = pixel_at(s, 1, 1);
		guint8 a = dtk_argb_a(expect);
		CHECK(rgba[(1 * 4 + 1) * 4 + 3] == a);
		CHECK(rgba[(1 * 4 + 1) * 4 + 0] >= dtk_argb_r(expect));
		g_free(rgba);
	}
	g_bytes_unref(bytes);

	/* write PNG + PPM and check magic; streamed write_png must match the
	 * in-memory encoder byte-for-byte. */
	CHECK(dtk_paint_surface_write_png(s, "/tmp/opencode/dtk-test-paint.png", NULL));
	CHECK(dtk_paint_surface_write_ppm(s, "/tmp/opencode/dtk-test-paint.ppm", NULL));
	bytes = dtk_paint_surface_encode_png(s);
	CHECK(bytes != NULL);
	if (bytes) {
		gsize enc_size = 0;
		const guint8 *enc = g_bytes_get_data(bytes, &enc_size);
		FILE *pf = fopen("/tmp/opencode/dtk-test-paint.png", "rb");
		CHECK(pf != NULL);
		if (pf) {
			CHECK(fseek(pf, 0, SEEK_END) == 0);
			long fsz = ftell(pf);
			CHECK(fsz == (long)enc_size);
			CHECK(fseek(pf, 0, SEEK_SET) == 0);
			guint8 *fbuf = g_malloc((gsize)(fsz > 0 ? fsz : 1));
			CHECK(fread(fbuf, 1, (gsize)(fsz > 0 ? fsz : 0), pf) ==
			      (gsize)(fsz > 0 ? fsz : 0));
			CHECK(fsz == (long)enc_size &&
			      memcmp(fbuf, enc, (gsize)(fsz > 0 ? fsz : 0)) == 0);
			g_free(fbuf);
			fclose(pf);
		}
		g_bytes_unref(bytes);
		bytes = NULL;
	}
	FILE *f = fopen("/tmp/opencode/dtk-test-paint.ppm", "rb");
	CHECK(f != NULL);
	if (f) {
		char hdr[16] = { 0 };
		size_t n = fread(hdr, 1, 10, f);
		CHECK(n == 10 && memcmp(hdr, "P6\n4 3\n255", 10) == 0);
		fclose(f);
	}

	/* lossless round trip on a larger pattern */
	DtkPaintSurface *big = dtk_paint_surface_new(13, 7, DTK_PAINT_ARGB8888);
	for (int y = 0; y < 7; y++)
		for (int x = 0; x < 13; x++)
			((guint32 *)(void *)big->pixels)[y * (big->stride / 4) + x] =
				0xff000000u | (guint32)(x * 16) << 16 | (guint32)(y * 32) << 8 |
				(guint32)((x + y) * 8);
	bytes = dtk_paint_surface_encode_png(big);
	data = g_bytes_get_data(bytes, &size);
	rgba = NULL;
	CHECK(decode_png_stored(data, size, &w, &h, &rgba));
	if (rgba) {
		int ok = 1;
		for (int y = 0; y < 7; y++)
			for (int x = 0; x < 13; x++) {
				guint32 p = ((guint32 *)(void *)big->pixels)[y * (big->stride / 4) + x];
				const guint8 *q = rgba + (y * 13 + x) * 4;
				if (q[0] != dtk_argb_r(p) || q[1] != dtk_argb_g(p) ||
				    q[2] != dtk_argb_b(p) || q[3] != 255)
					ok = 0;
			}
		CHECK(ok);
		g_free(rgba);
	}
	g_bytes_unref(bytes);
	dtk_paint_surface_free(big);

	/* Streamed 4K PNG write: exercise multi-block IDAT without the three
	 * full-frame encoder buffers; verify file size/IHDR. */
	DtkPaintSurface *wide = dtk_paint_surface_new(3840, 2160, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(wide, 0xff102030u);
	const char *wide_path = "/tmp/opencode/dtk-test-paint-4k.png";
	CHECK(dtk_paint_surface_write_png(wide, wide_path, NULL));
	FILE *wf = fopen(wide_path, "rb");
	CHECK(wf != NULL);
	if (wf) {
		guint8 hdr24[24] = { 0 };
		CHECK(fread(hdr24, 1, sizeof(hdr24), wf) == sizeof(hdr24));
		CHECK(memcmp(hdr24, "\x89PNG\r\n\x1a\n", 8) == 0);
		CHECK(hdr24[16] == 0 && hdr24[17] == 0 && hdr24[18] == 0x0f &&
		      hdr24[19] == 0x00); /* 3840 */
		CHECK(hdr24[20] == 0 && hdr24[21] == 0 && hdr24[22] == 0x08 &&
		      hdr24[23] == 0x70); /* 2160 */
		CHECK(fseek(wf, 0, SEEK_END) == 0);
		long fsz = ftell(wf);
		const gsize row_bytes = 3840u * 4u + 1u;
		const gsize total = row_bytes * 2160u;
		const gsize nblocks = (total + 65534u) / 65535u;
		const gsize zlen = 2u + nblocks * 5u + total + 4u;
		const gsize expected = 8u + (12u + 13u) + (12u + zlen) + 12u;
		CHECK(fsz == (long)expected);
		fclose(wf);
	}
	remove(wide_path);
	dtk_paint_surface_free(wide);
	dtk_paint_surface_free(s);
}

static void test_blit(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(8, 8, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0);
	guint32 src[4] = { 0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xffffffffu };
	/* source bytes are RGBA in memory (R,G,B,A) independent of host endian. */
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);
	dtk_canvas_blit_argb(&c, (const guint8 *)src, 2, 2, 8, 0, 0, 8, 8);
	CHECK(pixel_at(s, 0, 0) == 0xffff0000u);
	CHECK(pixel_at(s, 7, 7) == 0xffffffffu);
	dtk_paint_surface_free(s);

	/* Explicit byte-order test: distinct channel bytes must map R,G,B,A
	 * regardless of whether this binary is little- or big-endian. */
	guint8 rgba[8] = { 0x12, 0x34, 0x56, 0xff, 0xde, 0xad, 0xbe, 0xff };
	DtkPaintSurface *s2 = dtk_paint_surface_new(2, 1, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s2, 0);
	DtkPaintCanvas c2;
	dtk_canvas_init(&c2, s2);
	dtk_canvas_blit_argb(&c2, rgba, 2, 1, 8, 0, 0, 2, 1);
	CHECK(pixel_at(s2, 0, 0) == 0xff123456u);
	CHECK(pixel_at(s2, 1, 0) == 0xffdeadbeu);
	dtk_paint_surface_free(s2);
}

/* --- PNG decoder format/filter coverage and cross-endian color digest --- */

static guint32 tp_expected_premul(guint8 r, guint8 g, guint8 b, guint8 a)
{
	if (a == 255)
		return 0xff000000u | ((guint32)r << 16) | ((guint32)g << 8) | b;
	if (a == 0)
		return 0;
	guint32 pr = ((guint32)r * a + 127) / 255;
	guint32 pg = ((guint32)g * a + 127) / 255;
	guint32 pb = ((guint32)b * a + 127) / 255;
	return ((guint32)a << 24) | (pr << 16) | (pg << 8) | pb;
}

static guint8 tp_paeth(guint8 a, guint8 b, guint8 c)
{
	int p = (int)a + (int)b - (int)c;
	int pa = p > a ? p - a : a - p;
	int pb = p > b ? p - b : b - p;
	int pc = p > c ? p - c : c - p;
	if (pa <= pb && pa <= pc)
		return a;
	if (pb <= pc)
		return b;
	return c;
}

static guint8 *tp_filter_rows(const guint8 *raw, int w, int h, int bpp, gsize *out_len)
{
	int rowbytes = w * bpp;
	gsize total = (gsize)h * (gsize)(rowbytes + 1);
	guint8 *out = g_malloc(total);
	for (int y = 0; y < h; y++) {
		const guint8 *cur = raw + (gsize)y * rowbytes;
		const guint8 *prev = y > 0 ? raw + (gsize)(y - 1) * rowbytes : NULL;
		guint8 *dst = out + (gsize)y * (rowbytes + 1);
		int filter = y % 5;
		dst[0] = (guint8)filter;
		for (int i = 0; i < rowbytes; i++) {
			guint8 a = i >= bpp ? cur[i - bpp] : 0;
			guint8 b = prev ? prev[i] : 0;
			guint8 c = (prev && i >= bpp) ? prev[i - bpp] : 0;
			guint8 x = cur[i];
			guint8 f;
			switch (filter) {
			case 0: f = x; break;
			case 1: f = (guint8)(x - a); break;
			case 2: f = (guint8)(x - b); break;
			case 3: f = (guint8)(x - ((a + b) >> 1)); break;
			default: f = (guint8)(x - tp_paeth(a, b, c)); break;
			}
			dst[1 + i] = f;
		}
	}
	*out_len = total;
	return out;
}

static void tp_append_be32(GByteArray *out, guint32 v)
{
	guint8 b[4] = { (guint8)(v >> 24), (guint8)(v >> 16), (guint8)(v >> 8), (guint8)v };
	g_byte_array_append(out, b, 4);
}

static void tp_png_chunk(GByteArray *out, const char type[4], const guint8 *data, gsize len)
{
	tp_append_be32(out, (guint32)len);
	g_byte_array_append(out, (const guint8 *)type, 4);
	if (len)
		g_byte_array_append(out, data, (guint)len);
	guint8 *tmp = g_malloc(4 + len);
	memcpy(tmp, type, 4);
	if (len)
		memcpy(tmp + 4, data, len);
	guint32 crc = dtk_png_crc32(tmp, 4 + len);
	g_free(tmp);
	tp_append_be32(out, crc);
}

static guint8 *tp_make_png(int w, int h, int color_type, int bit_depth,
			   const guint8 *filtered, gsize filtered_len,
			   const guint8 *plte, gsize plte_len,
			   const guint8 *trns, gsize trns_len, gsize *out_len)
{
	GByteArray *z = g_byte_array_new();
	guint8 zhdr[2] = { 0x78, 0x01 };
	g_byte_array_append(z, zhdr, 2);
	gsize off = 0;
	while (off < filtered_len) {
		gsize n = filtered_len - off;
		if (n > 65535)
			n = 65535;
		gboolean final = off + n >= filtered_len;
		guint8 bh[5] = { final ? 1 : 0, (guint8)n, (guint8)(n >> 8),
				 (guint8)(~n), (guint8)((~n) >> 8) };
		g_byte_array_append(z, bh, 5);
		g_byte_array_append(z, filtered + off, (guint)n);
		off += n;
	}
	tp_append_be32(z, dtk_png_adler32(1, filtered, filtered_len));

	GByteArray *out = g_byte_array_new();
	static const guint8 sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	g_byte_array_append(out, sig, 8);
	guint8 ihdr[13] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	ihdr[0] = (guint8)(w >> 24); ihdr[1] = (guint8)(w >> 16);
	ihdr[2] = (guint8)(w >> 8); ihdr[3] = (guint8)w;
	ihdr[4] = (guint8)(h >> 24); ihdr[5] = (guint8)(h >> 16);
	ihdr[6] = (guint8)(h >> 8); ihdr[7] = (guint8)h;
	ihdr[8] = (guint8)bit_depth;
	ihdr[9] = (guint8)color_type;
	tp_png_chunk(out, "IHDR", ihdr, sizeof(ihdr));
	if (plte && plte_len)
		tp_png_chunk(out, "PLTE", plte, plte_len);
	if (trns && trns_len)
		tp_png_chunk(out, "tRNS", trns, trns_len);
	tp_png_chunk(out, "IDAT", z->data, z->len);
	tp_png_chunk(out, "IEND", NULL, 0);
	g_byte_array_unref(z);
	*out_len = out->len;
	return g_byte_array_free(out, FALSE);
}

static void tp_check_png_case(int w, int h, int color_type, int bit_depth,
			      const guint8 *raw, const guint32 *expect,
			      const guint8 *plte, gsize plte_len,
			      const guint8 *trns, gsize trns_len)
{
	int bytes_per_sample = bit_depth / 8;
	int channels = color_type == 0 ? 1 : color_type == 2 ? 3 :
		       color_type == 3 ? 1 : color_type == 4 ? 2 : 4;
	gsize flen = 0;
	guint8 *filtered = tp_filter_rows(raw, w, h, channels * bytes_per_sample, &flen);
	gsize plen = 0;
	guint8 *png = tp_make_png(w, h, color_type, bit_depth, filtered, flen,
				  plte, plte_len, trns, trns_len, &plen);
	g_free(filtered);
	GError *err = NULL;
	DtkPaintSurface *s = dtk_paint_surface_decode_png(png, plen, &err);
	CHECK(s != NULL);
	if (s) {
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				guint32 got = pixel_at(s, x, y);
				guint32 want = expect[y * w + x];
				if (got != want) {
					fprintf(stderr, "FAIL png color_type=%d filter=%d (%d,%d): "
						"got %08x want %08x\n",
						color_type, y % 5, x, y, got, want);
					failures++;
				}
			}
	}
	CHECK(err == NULL);
	dtk_paint_surface_free(s);
	if (err)
		g_error_free(err);
	g_free(png);
}

static void test_png_formats_and_filters(void)
{
	const int w = 9, h = 5;

	/* RGBA8 (color type 6), every row uses a different PNG filter. */
	{
		guint8 raw[9 * 5 * 4];
		guint32 expect[9 * 5];
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				guint8 *p = raw + (y * w + x) * 4;
				p[0] = (guint8)(x * 27 + y * 5);
				p[1] = (guint8)(x * 9 + y * 41);
				p[2] = (guint8)(x * 3 + y * 17);
				p[3] = (guint8)((x + y) % 4 == 0 ? 255 :
						((x + y) % 4 == 1 ? 128 :
						 ((x + y) % 4 == 2 ? 1 : 0)));
				expect[y * w + x] = tp_expected_premul(p[0], p[1], p[2], p[3]);
			}
		tp_check_png_case(w, h, 6, 8, raw, expect, NULL, 0, NULL, 0);
	}

	/* RGB8 (color type 2), opaque. */
	{
		guint8 raw[9 * 5 * 3];
		guint32 expect[9 * 5];
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				guint8 *p = raw + (y * w + x) * 3;
				p[0] = (guint8)(x * 17 + y * 11);
				p[1] = (guint8)(x * 5 + y * 29);
				p[2] = (guint8)(x * 13 + y * 7);
				expect[y * w + x] = 0xff000000u | ((guint32)p[0] << 16) |
						    ((guint32)p[1] << 8) | p[2];
			}
		tp_check_png_case(w, h, 2, 8, raw, expect, NULL, 0, NULL, 0);
	}

	/* Gray8 (color type 0). */
	{
		guint8 raw[9 * 5];
		guint32 expect[9 * 5];
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				guint8 v = (guint8)(x * 19 + y * 23);
				raw[y * w + x] = v;
				expect[y * w + x] = 0xff000000u | ((guint32)v << 16) |
						    ((guint32)v << 8) | v;
			}
		tp_check_png_case(w, h, 0, 8, raw, expect, NULL, 0, NULL, 0);
	}

	/* Gray+alpha8 (color type 4). */
	{
		guint8 raw[9 * 5 * 2];
		guint32 expect[9 * 5];
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				guint8 *p = raw + (y * w + x) * 2;
				p[0] = (guint8)(x * 31 + y * 3);
				p[1] = (guint8)(x * 7 + y * 53);
				expect[y * w + x] = tp_expected_premul(p[0], p[0], p[0], p[1]);
			}
		tp_check_png_case(w, h, 4, 8, raw, expect, NULL, 0, NULL, 0);
	}

	/* Palette (color type 3) with tRNS alpha. */
	{
		guint8 raw[9 * 5];
		guint32 expect[9 * 5];
		guint8 plte[12] = { 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120 };
		guint8 trns[4] = { 255, 128, 0, 64 };
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				guint8 idx = (guint8)((x + y * 2) % 4);
				raw[y * w + x] = idx;
				expect[y * w + x] = tp_expected_premul(plte[idx * 3],
								       plte[idx * 3 + 1],
								       plte[idx * 3 + 2],
								       trns[idx]);
			}
		tp_check_png_case(w, h, 3, 8, raw, expect, plte, sizeof(plte),
				  trns, sizeof(trns));
	}
}

static guint64 tp_fnv64(guint64 h, const guint8 *p, gsize n)
{
	for (gsize i = 0; i < n; i++) {
		h ^= p[i];
		h *= 1099511628211ull;
	}
	return h;
}

static void test_color_parity_digest(void)
{
	DtkPaintSurface *s = dtk_paint_surface_new(29, 19, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0xff0a141e);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);
	dtk_canvas_fill_rect(&c, 0, 0, 29, 3, 0xffff0000u);
	dtk_canvas_fill_rect(&c, 2, 4, 10, 7, 0x80112233u);
	dtk_canvas_fill_rect(&c, 5, 6, 15, 8, 0x80ff8040u);
	dtk_canvas_fill_rect(&c, 18, 2, 8, 12, 0xff00ff00u);
	dtk_canvas_fill_rect(&c, 20, 8, 4, 4, 0x400000ffu);
	const guint8 rgba[12] = {
		0x11, 0x22, 0x33, 0xff, 0xaa, 0x55, 0x0f, 0xff, 0xfe, 0xdc, 0xba, 0xff
	};
	dtk_canvas_blit_argb(&c, rgba, 3, 1, 12, 1, 15, 3, 1);

	/* Hash logical ARGB channel values (endian-neutral). */
	guint64 logical = 1469598103934665603ull;
	for (int y = 0; y < s->height; y++)
		for (int x = 0; x < s->width; x++) {
			guint32 p = pixel_at(s, x, y);
			guint8 px[4] = { dtk_argb_a(p), dtk_argb_r(p), dtk_argb_g(p),
					 dtk_argb_b(p) };
			logical = tp_fnv64(logical, px, 4);
		}
	GBytes *png = dtk_paint_surface_encode_png(s);
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(png, &len);
	guint64 canonical = tp_fnv64(1469598103934665603ull, data, len);
	printf("test-paint: color-parity logical=%016llx png=%016llx\n",
	       (unsigned long long)logical, (unsigned long long)canonical);
	g_bytes_unref(png);
	dtk_paint_surface_free(s);
}

static void test_layer_composite(void)
{
	DtkPaintSurface *src = dtk_paint_surface_new(4, 4, DTK_PAINT_ARGB8888);
	DtkPaintSurface *dst = dtk_paint_surface_new(16, 16, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(src, 0);
	DtkPaintCanvas sc;
	dtk_canvas_init(&sc, src);
	dtk_canvas_fill_rect(&sc, 0, 0, 4, 4, 0xffff0000u);
	dtk_canvas_fill_rect(&sc, 0, 0, 2, 2, 0x800000ffu); /* translucent blue over red */
	dtk_paint_surface_clear(dst, 0xff000000u);
	DtkPaintCanvas dc;
	dtk_canvas_init(&dc, dst);
	/* integer translate with opacity 0.5 (alpha span kernel) */
	dtk_canvas_draw_surface_scaled(&dc, src, 2.0f, 3.0f, 4.0f, 4.0f, 0.5f);
	guint32 p = pixel_at(dst, 5, 5);
	CHECK(dtk_argb_a(p) == 255);
	CHECK_NEAR((int)dtk_argb_r(p), 128, 2);
	CHECK_NEAR((int)dtk_argb_g(p), 0, 2);
	CHECK(pixel_at(dst, 0, 0) == 0xff000000u);
	/* source premultiplied translucent pixel blended at half opacity */
	guint32 tl = pixel_at(dst, 2, 3);
	CHECK_NEAR(dtk_argb_a(tl), 255, 2);
	CHECK_NEAR(dtk_argb_b(tl), 64, 3);
	CHECK_NEAR(dtk_argb_r(tl), 64, 3);

	/* scaled nearest-neighbour */
	dtk_paint_surface_clear(dst, 0);
	dtk_canvas_init(&dc, dst);
	dtk_canvas_draw_surface_scaled(&dc, src, 0.0f, 0.0f, 8.0f, 8.0f, 1.0f);
	CHECK(pixel_at(dst, 1, 1) == 0x80ff0000u || dtk_argb_a(pixel_at(dst, 1, 1)) > 0);
	CHECK(pixel_at(dst, 6, 6) == 0xffff0000u || pixel_at(dst, 6, 6) != 0);
	CHECK(pixel_at(dst, 9, 9) == 0);

	/* affine: map dest (4..8,4..8) 1:1 to source 4x4 region via scale/translate */
	dtk_paint_surface_clear(dst, 0);
	dtk_canvas_init(&dc, dst);
	/* sx = (x - 4) * 1, sy = (y - 4) * 1 for dest bbox 4..8 */
	dtk_canvas_draw_surface_affine(&dc, src, 4.0f, 4.0f, 4.0f, 4.0f,
				       1.0f, 0.0f, 0.0f, 1.0f, -3.5f, -3.5f, 1.0f);
	CHECK(pixel_at(dst, 5, 6) != 0);
	CHECK(pixel_at(dst, 3, 4) == 0);
	CHECK(pixel_at(dst, 9, 4) == 0);

	/* clip is respected */
	dtk_paint_surface_clear(dst, 0);
	dtk_canvas_init(&dc, dst);
	dtk_canvas_push_clip(&dc, 2.0f, 2.0f, 2.0f, 2.0f, 0.0f);
	dtk_canvas_draw_surface_scaled(&dc, src, 0.0f, 0.0f, 4.0f, 4.0f, 1.0f);
	CHECK(pixel_at(dst, 1, 1) == 0);
	CHECK(pixel_at(dst, 2, 2) != 0);
	CHECK(pixel_at(dst, 4, 4) == 0);

	dtk_paint_surface_free(src);
	dtk_paint_surface_free(dst);
}


static void test_deep_clip_stack(void)
{
	/* Deeply nested widget trees (scrolled/clamped/view-stack pages etc.)
	 * exceed the former 24-level canvas state limit; fill must still draw. */
	DtkPaintSurface *s = dtk_paint_surface_new(16, 16, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(s, 0xff000000u);
	DtkPaintCanvas c;
	dtk_canvas_init(&c, s);
	int pushed = 0;
	for (int i = 0; i < 48; i++) {
		if (dtk_canvas_save(&c)) {
			dtk_canvas_push_clip(&c, 0.0f, 0.0f, 16.0f, 16.0f, 0.0f);
			pushed++;
		}
	}
	CHECK(pushed == 48);
	dtk_canvas_fill_rect(&c, 2, 2, 12, 12, 0xffffffffu);
	for (int i = 0; i < pushed; i++)
		dtk_canvas_restore(&c);
	CHECK(pixel_at(s, 8, 8) == 0xffffffffu);
	CHECK(pixel_at(s, 0, 0) == 0xff000000u);
	dtk_paint_surface_free(s);
}


static const DtkPngImpl png_test_impls[] = {
	DTK_PNG_IMPL_SCALAR, DTK_PNG_IMPL_NEON, DTK_PNG_IMPL_SVE2,
	DTK_PNG_IMPL_X86_64_SSE2, DTK_PNG_IMPL_X86_64_SSSE3,
	DTK_PNG_IMPL_X86_64_SSE41, DTK_PNG_IMPL_X86_64_AVX2,
	DTK_PNG_IMPL_X86_32,
	DTK_PNG_IMPL_X86_32_SSE, DTK_PNG_IMPL_X86_32_SSE2,
	DTK_PNG_IMPL_X86_32_SSSE3, DTK_PNG_IMPL_X86_32_SSE41,
	DTK_PNG_IMPL_X86_32_AVX2
};

static void png_check_adler(guint32 init, const guint8 *data, gsize len, int off)
{
	gsize total = len + 64 + 16;
	guint8 *buf = g_malloc(total);
	for (gsize i = 0; i < total; i++)
		buf[i] = (guint8)(i * 37u + 11u);
	if (data && len)
		memcpy(buf + 16 + off, data, len);
	DtkPngKernelCall c = { 0 };
	c.adler = init;
	c.data = buf + 16 + off;
	c.len = len;
	guint32 r0 = 0;
	gboolean have_ref = FALSE;
	for (gsize ii = 0; ii < G_N_ELEMENTS(png_test_impls); ii++) {
		DtkPngImpl impl = png_test_impls[ii];
		if (!dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, impl))
			continue;
		c.result = 0;
		CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_ADLER32, impl, &c));
		if (!have_ref) {
			r0 = c.result;
			have_ref = TRUE;
		} else if (r0 != c.result) {
			fprintf(stderr, "FAIL png adler impl=%d len=%" G_GSIZE_FORMAT " off=%d init=%08x %08x != %08x\n",
				(int)impl, len, off, init, r0, c.result);
			failures++;
		}
	}
	for (gsize i = 0; i < 16; i++)
		CHECK(buf[i] == (guint8)(i * 37u + 11u));
	for (gsize i = 16 + off + len; i < total; i++)
		CHECK(buf[i] == (guint8)(i * 37u + 11u));
	g_free(buf);
}

static void png_check_unfilter_up(const guint8 *row_in, const guint8 *prev_in,
				  gsize len, int off, int poff)
{
	gsize total = len + 128;
	guint8 *a = g_malloc(total), *b = g_malloc(total);
	guint8 *orig = g_malloc(total), *prev = g_malloc(total);
	for (gsize i = 0; i < total; i++) {
		orig[i] = (guint8)(i * 29u + 7u);
		a[i] = orig[i];
		prev[i] = (guint8)(i * 53u + 3u);
	}
	if (row_in && len)
		memcpy(a + 64 + off, row_in, len);
	if (prev_in && len)
		memcpy(prev + 64 + poff, prev_in, len);
	DtkPngKernelCall c = { 0 };
	c.row = a + 64 + off;
	c.len = len;
	c.prev = prev_in ? prev + 64 + poff : NULL;
	CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_UNFILTER_UP, DTK_PNG_IMPL_SCALAR, &c));
	for (gsize ii = 0; ii < G_N_ELEMENTS(png_test_impls); ii++) {
		DtkPngImpl impl = png_test_impls[ii];
		if (impl == DTK_PNG_IMPL_SCALAR ||
		    !dtk_png_kernel_available(DTK_PNG_KERNEL_UNFILTER_UP, impl))
			continue;
		memcpy(b, orig, total);
		if (row_in && len)
			memcpy(b + 64 + off, row_in, len);
		DtkPngKernelCall c2 = c;
		c2.row = b + 64 + off;
		CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_UNFILTER_UP, impl, &c2));
		if (memcmp(a, b, total) != 0) {
			fprintf(stderr, "FAIL png unfilter_up impl=%d len=%" G_GSIZE_FORMAT " off=%d/%d\n",
				(int)impl, len, off, poff);
			failures++;
		}
	}
	for (gsize i = 0; i < (gsize)(64 + off); i++)
		CHECK(a[i] == (guint8)(i * 29u + 7u));
	for (gsize i = 64 + off + len; i < total; i++)
		CHECK(a[i] == (guint8)(i * 29u + 7u));
	g_free(a);
	g_free(b);
	g_free(orig);
	g_free(prev);
}

static void png_check_unfilter_sub(const guint8 *row_in, gsize len, int bpp, int off)
{
	gsize total = len + 128;
	guint8 *a = g_malloc(total), *b = g_malloc(total), *orig = g_malloc(total);
	for (gsize i = 0; i < total; i++) {
		orig[i] = (guint8)(i * 41u + 13u);
		a[i] = orig[i];
	}
	if (row_in && len)
		memcpy(a + 64 + off, row_in, len);
	DtkPngKernelCall c = { 0 };
	c.row = a + 64 + off;
	c.len = len;
	c.bpp = bpp;
	CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_UNFILTER_SUB, DTK_PNG_IMPL_SCALAR, &c));
	for (gsize ii = 0; ii < G_N_ELEMENTS(png_test_impls); ii++) {
		DtkPngImpl impl = png_test_impls[ii];
		if (impl == DTK_PNG_IMPL_SCALAR ||
		    !dtk_png_kernel_available(DTK_PNG_KERNEL_UNFILTER_SUB, impl))
			continue;
		memcpy(b, orig, total);
		if (row_in && len)
			memcpy(b + 64 + off, row_in, len);
		DtkPngKernelCall c2 = c;
		c2.row = b + 64 + off;
		CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_UNFILTER_SUB, impl, &c2));
		if (memcmp(a, b, total) != 0) {
			fprintf(stderr, "FAIL png sub impl=%d len=%" G_GSIZE_FORMAT " bpp=%d off=%d\n",
				(int)impl, len, bpp, off);
			failures++;
		}
	}
	for (gsize i = 0; i < (gsize)(64 + off); i++)
		CHECK(a[i] == (guint8)(i * 41u + 13u));
	for (gsize i = 64 + off + len; i < total; i++)
		CHECK(a[i] == (guint8)(i * 41u + 13u));
	g_free(a);
	g_free(b);
	g_free(orig);
}

static void png_check_decode_row(DtkPngKernelId kid, const guint8 *src, int width,
				 int in_off, int out_off)
{
	gsize in_len = (gsize)width * 4u + 128;
	gsize elems = (gsize)width + 128;
	guint8 *in = g_malloc(in_len);
	guint32 *a = g_malloc(elems * sizeof(guint32));
	guint32 *b = g_malloc(elems * sizeof(guint32));
	guint32 *orig = g_malloc(elems * sizeof(guint32));
	for (gsize i = 0; i < in_len; i++)
		in[i] = (guint8)(i * 17u + 5u);
	for (gsize i = 0; i < elems; i++) {
		orig[i] = 0xdead0000u ^ (guint32)i;
		a[i] = orig[i];
	}
	if (src && width) {
		gsize bytes = kid == DTK_PNG_KERNEL_RGB8_TO_ARGB ? (gsize)width * 3u :
			      kid == DTK_PNG_KERNEL_GRAY_ALPHA8 ? (gsize)width * 2u :
			      kid == DTK_PNG_KERNEL_GRAY8 ? (gsize)width :
			      (gsize)width * 4u;
		memcpy(in + 32 + in_off, src, bytes);
	}
	DtkPngKernelCall c = { 0 };
	c.row = in + 32 + in_off;
	c.dst32 = a + 32 + out_off;
	c.width = width;
	CHECK(dtk_png_kernel_run(kid, DTK_PNG_IMPL_SCALAR, &c));
	for (gsize ii = 0; ii < G_N_ELEMENTS(png_test_impls); ii++) {
		DtkPngImpl impl = png_test_impls[ii];
		if (impl == DTK_PNG_IMPL_SCALAR || !dtk_png_kernel_available(kid, impl))
			continue;
		memcpy(b, orig, elems * sizeof(guint32));
		DtkPngKernelCall c2 = c;
		c2.dst32 = b + 32 + out_off;
		CHECK(dtk_png_kernel_run(kid, impl, &c2));
		if (memcmp(a, b, elems * sizeof(guint32)) != 0) {
			fprintf(stderr, "FAIL png decode row impl=%d kernel=%d width=%d off=%d/%d\n",
				(int)impl, (int)kid, width, in_off, out_off);
			failures++;
		}
	}
	for (gsize i = 0; i < 32u + (gsize)out_off; i++)
		CHECK(a[i] == (0xdead0000u ^ (guint32)i));
	for (gsize i = 32u + (gsize)out_off + (gsize)width; i < elems; i++)
		CHECK(a[i] == (0xdead0000u ^ (guint32)i));
	g_free(in);
	g_free(a);
	g_free(b);
	g_free(orig);
}

static void png_check_unpremul_row(const guint32 *src, int width, int out_off)
{
	gsize len = (gsize)width * 4u + 128;
	guint8 *a = g_malloc(len), *b = g_malloc(len), *orig = g_malloc(len);
	for (gsize i = 0; i < len; i++) {
		orig[i] = (guint8)(i * 23u + 9u);
		a[i] = orig[i];
	}
	DtkPngKernelCall c = { 0 };
	c.row = a + 64 + out_off;
	c.src32 = src;
	c.width = width;
	CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8, DTK_PNG_IMPL_SCALAR, &c));
	for (gsize ii = 0; ii < G_N_ELEMENTS(png_test_impls); ii++) {
		DtkPngImpl impl = png_test_impls[ii];
		if (impl == DTK_PNG_IMPL_SCALAR ||
		    !dtk_png_kernel_available(DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8, impl))
			continue;
		memcpy(b, orig, len);
		DtkPngKernelCall c2 = c;
		c2.row = b + 64 + out_off;
		CHECK(dtk_png_kernel_run(DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8, impl, &c2));
		if (memcmp(a, b, len) != 0) {
			fprintf(stderr, "FAIL png unpremul impl=%d width=%d off=%d\n",
				(int)impl, width, out_off);
			failures++;
		}
	}
	for (gsize i = 0; i < 64u + (gsize)out_off; i++)
		CHECK(a[i] == (guint8)(i * 23u + 9u));
	for (gsize i = 64u + (gsize)out_off + (gsize)width * 4u; i < len; i++)
		CHECK(a[i] == (guint8)(i * 23u + 9u));
	g_free(a);
	g_free(b);
	g_free(orig);
}

static void test_png_kernel_parity(void)
{
	printf("test-paint: png selected adler=%d up=%d sub=%d premul=%d rgb=%d ga=%d gray=%d unpremul=%d\n",
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_ADLER32),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_UNFILTER_UP),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_UNFILTER_SUB),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_PREMULTIPLY_RGBA8),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_RGB8_TO_ARGB),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_GRAY_ALPHA8),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_GRAY8),
	       (int)dtk_png_selected_impl(DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8));
	printf("test-paint: png available NEON=%d SVE2=%d x86_64=(%d,%d,%d,%d) x86_32=(%d,%d,%d,%d,%d,%d)\n",
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_NEON),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_SVE2),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_64_SSE2),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_64_SSSE3),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_64_SSE41),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_64_AVX2),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_32),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_32_SSE),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_32_SSE2),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_32_SSSE3),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_32_SSE41),
	       dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32, DTK_PNG_IMPL_X86_32_AVX2));
	static const int widths[] = {
		0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 23, 31, 32, 33,
		63, 64, 65, 127, 128, 129, 255, 256, 257, 431, 1080
	};
	static const int lens[] = {
		0, 1, 2, 3, 4, 5, 7, 8, 15, 16, 17, 31, 32, 33, 63, 65,
		127, 129, 255, 257, 4320, 4321, 5551, 5552, 5553, 11104, 20000
	};
	gboolean have_sve2 = dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						      DTK_PNG_IMPL_SVE2);
	gboolean have_neon = dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						      DTK_PNG_IMPL_NEON);
	if (have_sve2) {
		int vl = dtk_png_sve2_vector_bytes();
		CHECK(vl >= 16 && (vl % 16) == 0);
	} else {
		CHECK(dtk_png_sve2_vector_bytes() == 0);
	}
	for (int k = 0; k < DTK_PNG_KERNEL_COUNT; k++) {
		DtkPngImpl sel = dtk_png_selected_impl((DtkPngKernelId)k);
		CHECK(dtk_png_kernel_available((DtkPngKernelId)k, sel));
		if (have_sve2) {
			if (k == DTK_PNG_KERNEL_UNFILTER_UP &&
			    dtk_png_sve2_vector_bytes() <= 16)
				CHECK(sel == DTK_PNG_IMPL_SCALAR);
			else
				CHECK(sel == DTK_PNG_IMPL_SVE2);
		} else if (have_neon) {
			CHECK(sel == DTK_PNG_IMPL_NEON);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_64_AVX2)) {
			CHECK(sel == DTK_PNG_IMPL_X86_64_AVX2);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_64_SSE41)) {
			CHECK(sel == DTK_PNG_IMPL_X86_64_SSE41);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_64_SSSE3)) {
			CHECK(sel == DTK_PNG_IMPL_X86_64_SSSE3);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_64_SSE2)) {
			CHECK(sel == DTK_PNG_IMPL_X86_64_SSE2);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_32_AVX2)) {
			CHECK(sel == DTK_PNG_IMPL_X86_32_AVX2);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_32_SSE41)) {
			CHECK(sel == DTK_PNG_IMPL_X86_32_SSE41);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_32_SSSE3)) {
			CHECK(sel == DTK_PNG_IMPL_X86_32_SSSE3);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_32_SSE2)) {
			CHECK(sel == DTK_PNG_IMPL_X86_32_SSE2);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_32_SSE)) {
			CHECK(sel == DTK_PNG_IMPL_X86_32_SSE);
		} else if (dtk_png_kernel_available(DTK_PNG_KERNEL_ADLER32,
						    DTK_PNG_IMPL_X86_32)) {
			CHECK(sel == DTK_PNG_IMPL_X86_32);
		} else {
			CHECK(sel == DTK_PNG_IMPL_SCALAR);
		}
	}

	/* Adler-32 over boundary lengths, unaligned pointers, nonzero seeds. */
	guint8 *data = g_malloc(20000);
	for (gsize i = 0; i < 20000; i++)
		data[i] = (guint8)(i * 131u + (i >> 7));
	const guint32 seeds[] = { 1u, 0u, 0x12345678u, 0xffffffffu };
	for (gsize li = 0; li < G_N_ELEMENTS(lens); li++) {
		for (int oi = 0; oi < 3; oi++) {
			guint32 init = seeds[(li + (gsize)oi) % G_N_ELEMENTS(seeds)];
			png_check_adler(init, data, (gsize)lens[li], oi);
		}
	}
	g_free(data);

	/* Unfilter Up and Sub across widths, bpp 1..4, unaligned pointers. */
	guint8 *row = g_malloc(4321), *prev = g_malloc(4321);
	for (gsize i = 0; i < 4321; i++) {
		row[i] = (guint8)(test_rng() & 0xffu);
		prev[i] = (guint8)(test_rng() & 0xffu);
	}
	for (gsize li = 0; li < G_N_ELEMENTS(lens); li++) {
		gsize len = (gsize)lens[li];
		if (len > 4321)
			continue;
		for (int oi = 0; oi < 3; oi++) {
			int poff = (oi + 1) % 3;
			png_check_unfilter_up(row, prev, len, oi, poff);
			png_check_unfilter_up(row, NULL, len, oi, poff);
			for (int bpp = 1; bpp <= 4; bpp++)
				png_check_unfilter_sub(row, len, bpp, oi);
		}
	}

	/* Decode row conversions and guard canaries. */
	gsize max_bytes = 1080 * 4;
	guint8 *src = g_malloc(max_bytes);
	for (gsize i = 0; i < max_bytes; i++)
		src[i] = (guint8)(test_rng() & 0xffu);
	for (gsize wi = 0; wi < G_N_ELEMENTS(widths); wi++) {
		int w = widths[wi];
		if (w > 1080)
			continue;
		for (int oi = 0; oi < 3; oi++) {
			for (int oo = 0; oo < 3; oo++) {
				png_check_decode_row(DTK_PNG_KERNEL_PREMULTIPLY_RGBA8,
						     src, w, oi, oo);
				png_check_decode_row(DTK_PNG_KERNEL_RGB8_TO_ARGB,
						     src, w, oi, oo);
				png_check_decode_row(DTK_PNG_KERNEL_GRAY_ALPHA8,
						     src, w, oi, oo);
				png_check_decode_row(DTK_PNG_KERNEL_GRAY8,
						     src, w, oi, oo);
			}
		}
	}

	/* Exhaustive premultiply: all 256 (r,a) pairs (g=b=r) in one row. */
	guint8 *pre_src = g_malloc(65536 * 4);
	for (int a = 0; a < 256; a++) {
		for (int v = 0; v < 256; v++) {
			int i = a * 256 + v;
			pre_src[i * 4 + 0] = (guint8)v;
			pre_src[i * 4 + 1] = (guint8)v;
			pre_src[i * 4 + 2] = (guint8)v;
			pre_src[i * 4 + 3] = (guint8)a;
		}
	}
	png_check_decode_row(DTK_PNG_KERNEL_PREMULTIPLY_RGBA8, pre_src,
			     65536, 0, 0);
	g_free(pre_src);

	/* Unpremultiply rows, including all alpha/channel pairs. */
	guint32 *unpre_src = g_malloc(65536 * sizeof(guint32));
	for (int a = 0; a < 256; a++) {
		for (int v = 0; v < 256; v++) {
			guint32 px = ((guint32)a << 24) | ((guint32)v << 16) |
				     ((guint32)v << 8) | (guint32)v;
			unpre_src[a * 256 + v] = px;
		}
	}
	png_check_unpremul_row(unpre_src, 65536, 0);
	png_check_unpremul_row(unpre_src, 257, 1);
	png_check_unpremul_row(unpre_src, 0, 3);
	for (gsize wi = 0; wi < G_N_ELEMENTS(widths); wi++) {
		int w = widths[wi];
		if (w > 431)
			continue;
		for (int oo = 0; oo < 3; oo++) {
			for (int i = 0; i < w && i < 431; i++) {
				guint32 a = test_rng() & 0xffu;
				guint32 v = test_rng() & 0xffu;
				unpre_src[i] = (a << 24) | (v << 16) |
					       (test_rng() & 0xffffu);
			}
			png_check_unpremul_row(unpre_src, w, oo);
		}
	}
	g_free(unpre_src);
	g_free(src);
	g_free(row);
	g_free(prev);

	/* Corrupt PNG rejection still works through the SVE2 Adler/row paths:
	 * flip the last zlib Adler byte and truncate the stream. */
	DtkPaintSurface *cs = dtk_paint_surface_new(9, 4, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(cs, 0x80c04020u);
	GBytes *cb = dtk_paint_surface_encode_png(cs);
	gsize clen = 0;
	const guint8 *cd = g_bytes_get_data(cb, &clen);
	guint8 *mut = g_malloc(clen);
	memcpy(mut, cd, clen);
	/* Stored IDAT ends 16 bytes before EOF (CRC4 + IEND12). */
	CHECK(clen > 24);
	mut[clen - 17] ^= 0x55;
	GError *err = NULL;
	CHECK(dtk_paint_surface_decode_png(mut, clen, &err) == NULL);
	CHECK(err != NULL);
	if (err)
		g_error_free(err);
	err = NULL;
	CHECK(dtk_paint_surface_decode_png(cd, clen - 5, &err) == NULL);
	CHECK(err != NULL);
	if (err)
		g_error_free(err);
	g_free(mut);
	g_bytes_unref(cb);
	dtk_paint_surface_free(cs);
	(void)have_sve2;
}

int main(void)
{
	test_region();
	test_fill_blend();
	test_rounded_and_clip();
	test_text();
	test_png();
	test_png_formats_and_filters();
	test_png_kernel_parity();
	test_blit();
	test_color_parity_digest();
	test_layer_composite();
	test_scalar_equivalence();
	test_kernel_parity();
	test_dispatch_selection();
	test_clear_rect();
	test_deep_clip_stack();
	if (failures) {
		fprintf(stderr, "test-paint: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-paint: all checks passed\n");
	return 0;
}
