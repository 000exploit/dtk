/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK PNG/PPM screenshot writer.
 *
 * The PNG encoder needs no zlib: IDAT contains a zlib stream built from
 * uncompressed ("stored") DEFLATE blocks, with CRC32 and Adler32 computed
 * here. Output is a valid 8-bit RGBA PNG, just not compressed.
 */
#include "paint-private.h"
#include "png-kernels.h"
#if DTK_HAVE_NEON
#include "dtk-neon.h"
#endif

#include <stdio.h>
#include <string.h>

typedef void (*PngRowFn)(guint32 *, const guint8 *, int);
typedef void (*PngUnfilterUpFn)(guint8 *, const guint8 *, gsize);
typedef void (*PngUnfilterSubFn)(guint8 *, gsize, int);
typedef void (*PngUnpremulFn)(guint8 *, const guint32 *, int);

static void png_unpremultiply_row_scalar(guint8 *dst, const guint32 *src, int width)
{
	for (int x = 0; x < width; x++) {
		guint32 p = src[x];
		guint32 a = p >> 24;
		guint32 r = (p >> 16) & 0xff;
		guint32 g = (p >> 8) & 0xff;
		guint32 b = p & 0xff;
		if (a != 0 && a != 255) {
			r = dtk_min_int(255, (r * 255 + a / 2) / a);
			g = dtk_min_int(255, (g * 255 + a / 2) / a);
			b = dtk_min_int(255, (b * 255 + a / 2) / a);
		} else if (a == 0) {
			r = g = b = 0;
		}
		dst[(gsize)x * 4u + 0] = (guint8)r;
		dst[(gsize)x * 4u + 1] = (guint8)g;
		dst[(gsize)x * 4u + 2] = (guint8)b;
		dst[(gsize)x * 4u + 3] = (guint8)a;
	}
}

#if DTK_HAVE_NEON
static void png_unpremultiply_row_neon(guint8 *dst, const guint32 *src, int width);
static guint32 png_adler32_neon(guint32 adler, const guint8 *data, gsize len);
static void png_unfilter_up_neon(guint8 *row, const guint8 *prev, gsize len);
static void png_unfilter_sub_neon(guint8 *row, gsize len, int bpp);
static void png_premultiply_rgba8_row_neon(guint32 *dst, const guint8 *src, int width);
static void png_rgb8_to_argb_row_neon(guint32 *dst, const guint8 *src, int width);
static void png_gray_alpha8_row_neon(guint32 *dst, const guint8 *src, int width);
static void png_gray8_row_neon(guint32 *dst, const guint8 *src, int width);
#endif

#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
#define DTK_PNG_X86_ROW_SWITCH(prefix) \
	switch (kid) { \
	case DTK_PNG_KERNEL_PREMULTIPLY_RGBA8: return prefix##_png_premultiply_rgba8; \
	case DTK_PNG_KERNEL_RGB8_TO_ARGB: return prefix##_png_rgb8_to_argb; \
	case DTK_PNG_KERNEL_GRAY_ALPHA8: return prefix##_png_gray_alpha8; \
	default: return prefix##_png_gray8; \
	}
#define DTK_PNG_X86_UNPREMUL_SWITCH(prefix) \
	(void)kid; return prefix##_png_unpremultiply_rgba8
#define DTK_PNG_X86_ADLER_SWITCH(prefix) \
	(void)kid; return prefix##_png_adler32
#define DTK_PNG_X86_UNFILTER_UP_SWITCH(prefix) \
	(void)kid; return prefix##_png_unfilter_up
#define DTK_PNG_X86_UNFILTER_SUB_SWITCH(prefix) \
	(void)kid; return prefix##_png_unfilter_sub

static DtkPngImpl dtk_choose_png_impl(DtkPngKernelId kernel)
{
#if DTK_HAVE_NEON
#if DTK_HAVE_SVE2
	if (dtk_arch_cpu_has_sve2()) {
		if (kernel == DTK_PNG_KERNEL_UNFILTER_UP &&
		    dtk_arch_cpu_sve_vector_bytes() <= 16)
			return DTK_PNG_IMPL_SCALAR;
		return DTK_PNG_IMPL_SVE2;
	}
#endif
	if (dtk_arch_cpu_has_neon())
		return DTK_PNG_IMPL_NEON;
	return DTK_PNG_IMPL_SCALAR;
#elif DTK_HAVE_X86_64_SSE2
	(void)kernel;
#if DTK_HAVE_X86_64_AVX2
	if (dtk_arch_cpu_has_avx2())
		return DTK_PNG_IMPL_X86_64_AVX2;
#endif
#if DTK_HAVE_X86_64_SSE41
	if (dtk_arch_cpu_has_sse4_1())
		return DTK_PNG_IMPL_X86_64_SSE41;
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (dtk_arch_cpu_has_ssse3())
		return DTK_PNG_IMPL_X86_64_SSSE3;
#endif
	return dtk_arch_cpu_has_sse2() ? DTK_PNG_IMPL_X86_64_SSE2 :
					 DTK_PNG_IMPL_SCALAR;
#elif DTK_HAVE_X86_32_IFUNC
	(void)kernel;
#if DTK_HAVE_X86_32_AVX2
	if (dtk_arch_cpu_has_avx2())
		return DTK_PNG_IMPL_X86_32_AVX2;
#endif
#if DTK_HAVE_X86_32_SSE41
	if (dtk_arch_cpu_has_sse4_1())
		return DTK_PNG_IMPL_X86_32_SSE41;
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (dtk_arch_cpu_has_ssse3())
		return DTK_PNG_IMPL_X86_32_SSSE3;
#endif
#if DTK_HAVE_X86_32_SSE2
	if (dtk_arch_cpu_has_sse2())
		return DTK_PNG_IMPL_X86_32_SSE2;
#endif
#if DTK_HAVE_X86_32_SSE
	if (dtk_arch_cpu_has_sse())
		return DTK_PNG_IMPL_X86_32_SSE;
#endif
	return DTK_PNG_IMPL_X86_32;
#endif
}

static PngUnpremulFn resolve_png_unpremultiply_row(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_unpremultiply_rgba8;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_unpremultiply_row_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_UNPREMUL_SWITCH(dtk_x86_32); }
#endif


	return png_unpremultiply_row_scalar;
}
static void png_unpremultiply_row(guint8 *dst, const guint32 *src, int width)
	DTK_ARCH_IFUNC(resolve_png_unpremultiply_row);
#elif DTK_HAVE_X86_64_SSE2
#define png_unpremultiply_row dtk_x86_64_sse2_png_unpremultiply_rgba8
#elif DTK_HAVE_X86_32_SIMD
#define png_unpremultiply_row dtk_x86_32_png_unpremultiply_rgba8
#elif DTK_HAVE_NEON
#define png_unpremultiply_row png_unpremultiply_row_neon
#else
#define png_unpremultiply_row png_unpremultiply_row_scalar
#endif

/* ------------------------------------------------------------------ */
/* Checksums                                                           */
/* ------------------------------------------------------------------ */

static guint32 png_adler32_scalar(guint32 adler, const guint8 *data, gsize len)
{
	guint32 a = adler & 0xffff;
	guint32 b = (adler >> 16) & 0xffff;
	while (len > 0) {
		gsize chunk = len > 5552 ? 5552 : len;
		len -= chunk;
		while (chunk--) {
			a += *data++;
			b += a;
		}
		a %= 65521;
		b %= 65521;
	}
	return (b << 16) | a;
}

typedef guint32 (*PngAdlerFn)(guint32, const guint8 *, gsize);
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
static PngAdlerFn resolve_png_adler32(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_ADLER32;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_adler32;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_adler32_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_ADLER_SWITCH(dtk_x86_32); }
#endif


	return png_adler32_scalar;
}

static guint32 png_adler32_dispatch(guint32 adler, const guint8 *data, gsize len)
	DTK_ARCH_IFUNC(resolve_png_adler32);
#elif DTK_HAVE_X86_64_SSE2
#define png_adler32_dispatch dtk_x86_64_sse2_png_adler32
#elif DTK_HAVE_X86_32_SIMD
#define png_adler32_dispatch dtk_x86_32_png_adler32
#elif DTK_HAVE_NEON
#define png_adler32_dispatch png_adler32_neon
#else
#define png_adler32_dispatch png_adler32_scalar
#endif

guint32 dtk_png_adler32(guint32 adler, const guint8 *data, gsize len)
{
	return png_adler32_dispatch(adler, data, len);
}

static guint32 crc_table[256];
static gboolean crc_table_ready;

static void crc32_init(void)
{
	for (guint32 n = 0; n < 256; n++) {
		guint32 c = n;
		for (int k = 0; k < 8; k++)
			c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
		crc_table[n] = c;
	}
	crc_table_ready = TRUE;
}

guint32 dtk_png_crc32(const guint8 *data, gsize len)
{
	if (!crc_table_ready)
		crc32_init();
	guint32 c = 0xffffffffu;
	for (gsize i = 0; i < len; i++)
		c = crc_table[(c ^ data[i]) & 0xff] ^ (c >> 8);
	return c ^ 0xffffffffu;
}

static guint32 crc32_update(guint32 c, const guint8 *data, gsize len)
{
	if (!crc_table_ready)
		crc32_init();
	for (gsize i = 0; i < len; i++)
		c = crc_table[(c ^ data[i]) & 0xff] ^ (c >> 8);
	return c;
}

/* ------------------------------------------------------------------ */
/* Growable byte buffer                                                */
/* ------------------------------------------------------------------ */

typedef struct {
	guint8 *data;
	gsize len;
	gsize cap;
} DtkBuf;

static void buf_append(DtkBuf *b, const void *data, gsize len)
{
	if (b->len + len > b->cap) {
		gsize cap = b->cap ? b->cap : 256;
		while (cap < b->len + len)
			cap *= 2;
		b->data = g_realloc(b->data, cap);
		b->cap = cap;
	}
	memcpy(b->data + b->len, data, len);
	b->len += len;
}

static void buf_append_u32_be(DtkBuf *b, guint32 v)
{
	guint8 bytes[4] = { (guint8)(v >> 24), (guint8)(v >> 16), (guint8)(v >> 8), (guint8)v };
	buf_append(b, bytes, 4);
}

static void png_chunk(DtkBuf *out, const char type[4], const guint8 *data, gsize len)
{
	guint8 hdr[8];
	guint32 l = (guint32)len;
	hdr[0] = (guint8)(l >> 24);
	hdr[1] = (guint8)(l >> 16);
	hdr[2] = (guint8)(l >> 8);
	hdr[3] = (guint8)l;
	memcpy(hdr + 4, type, 4);
	/* CRC covers type + data; compute incrementally. */
	if (!crc_table_ready)
		crc32_init();
	guint32 c = 0xffffffffu;
	for (int i = 0; i < 4; i++)
		c = crc_table[(c ^ type[i]) & 0xff] ^ (c >> 8);
	for (gsize i = 0; i < len; i++)
		c = crc_table[(c ^ data[i]) & 0xff] ^ (c >> 8);
	c ^= 0xffffffffu;
	buf_append(out, hdr, 8);
	if (len)
		buf_append(out, data, len);
	buf_append_u32_be(out, c);
}

/* ------------------------------------------------------------------ */
/* PNG encoding                                                        */
/* ------------------------------------------------------------------ */

static const guint8 png_signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };

GBytes *dtk_paint_surface_encode_png(const DtkPaintSurface *surface)
{
	if (!surface || surface->width <= 0 || surface->height <= 0)
		return NULL;
	int w = surface->width, h = surface->height;
	gsize row_bytes = (gsize)w * 4 + 1;

	/* Raw scanlines (filter type 0 + RGBA, un-premultiplied). */
	guint8 *raw = g_malloc(row_bytes * (gsize)h);
	for (int y = 0; y < h; y++) {
		const guint32 *srow = (const guint32 *)(const void *)(surface->pixels +
								     (gsize)y * surface->stride);
		guint8 *d = raw + (gsize)y * row_bytes;
		d[0] = 0;
		png_unpremultiply_row(d + 1, srow, w);
	}

	/* zlib stream: header + stored DEFLATE blocks + Adler32. */
	DtkBuf z = { 0 };
	guint8 zheader[2] = { 0x78, 0x01 };
	buf_append(&z, zheader, 2);
	gsize total = row_bytes * (gsize)h;
	gsize off = 0;
	guint32 adler = dtk_png_adler32(1, raw, total);
	while (off < total) {
		gsize n = total - off;
		if (n > 65535)
			n = 65535;
		gboolean final = (off + n >= total);
		guint8 bhdr[5];
		bhdr[0] = final ? 0x01 : 0x00;
		bhdr[1] = (guint8)(n & 0xff);
		bhdr[2] = (guint8)((n >> 8) & 0xff);
		bhdr[3] = (guint8)(~n & 0xff);
		bhdr[4] = (guint8)((~n >> 8) & 0xff);
		buf_append(&z, bhdr, 5);
		buf_append(&z, raw + off, n);
		off += n;
	}
	buf_append_u32_be(&z, adler);
	g_free(raw);

	DtkBuf out = { 0 };
	buf_append(&out, png_signature, 8);
	guint8 ihdr[13];
	ihdr[0] = (guint8)(w >> 24);
	ihdr[1] = (guint8)(w >> 16);
	ihdr[2] = (guint8)(w >> 8);
	ihdr[3] = (guint8)w;
	ihdr[4] = (guint8)(h >> 24);
	ihdr[5] = (guint8)(h >> 16);
	ihdr[6] = (guint8)(h >> 8);
	ihdr[7] = (guint8)h;
	ihdr[8] = 8;  /* bit depth */
	ihdr[9] = 6;  /* color type: RGBA */
	ihdr[10] = 0; /* compression */
	ihdr[11] = 0; /* filter */
	ihdr[12] = 0; /* interlace */
	png_chunk(&out, "IHDR", ihdr, sizeof(ihdr));
	png_chunk(&out, "IDAT", z.data, z.len);
	png_chunk(&out, "IEND", NULL, 0);
	g_free(z.data);

	GBytes *bytes = g_bytes_new_take(out.data, out.len);
	return bytes;
}

static gboolean write_all(const char *path, const guint8 *data, gsize len, GError **error)
{
	FILE *f = fopen(path, "wb");
	if (!f) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "cannot open '%s' for writing",
			    path);
		return FALSE;
	}
	gboolean ok = (fwrite(data, 1, len, f) == len);
	if (fclose(f) != 0)
		ok = FALSE;
	if (!ok) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "failed writing '%s'", path);
		return FALSE;
	}
	return TRUE;
}

static gboolean png_file_write(FILE *f, const void *data, gsize len)
{
	return len == 0 || fwrite(data, 1, len, f) == len;
}

static gboolean png_file_u32be(FILE *f, guint32 v)
{
	guint8 b[4] = { (guint8)(v >> 24), (guint8)(v >> 16), (guint8)(v >> 8),
			(guint8)v };
	return png_file_write(f, b, sizeof(b));
}

/* Stream the uncompressed-PNG stream directly to the file.  The encoder is
 * identical byte-for-byte to dtk_paint_surface_encode_png(), but avoids
 * holding raw scanlines, the zlib stream and the final PNG buffer at once;
 * a 3840x2160 screenshot needs only one row and one 64 KiB block of scratch
 * memory instead of ~100 MiB of temporary buffers. */
gboolean dtk_paint_surface_write_png(const DtkPaintSurface *surface, const char *path,
				     GError **error)
{
	if (!surface || !surface->pixels || surface->width <= 0 ||
	    surface->height <= 0 || surface->stride < surface->width * 4 || !path) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "cannot encode PNG");
		return FALSE;
	}
	int w = surface->width, h = surface->height;
	gsize row_bytes = (gsize)w * 4 + 1;
	if ((gsize)h > G_MAXSIZE / row_bytes) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "cannot encode PNG");
		return FALSE;
	}
	gsize total = row_bytes * (gsize)h;
	if (total > G_MAXSIZE - 65534) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "cannot encode PNG");
		return FALSE;
	}
	gsize nblocks = (total + 65534) / 65535;
	if (nblocks > (G_MAXSIZE - 2 - 4 - total) / 5) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "cannot encode PNG");
		return FALSE;
	}
	gsize zlen = 2 + nblocks * 5 + total + 4;
	if (zlen > G_MAXUINT32) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "cannot encode PNG");
		return FALSE;
	}

	FILE *f = fopen(path, "wb");
	if (!f) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "cannot open '%s' for writing", path);
		return FALSE;
	}
	gboolean ok = png_file_write(f, png_signature, sizeof(png_signature));

	guint8 ihdr[13];
	ihdr[0] = (guint8)(w >> 24);
	ihdr[1] = (guint8)(w >> 16);
	ihdr[2] = (guint8)(w >> 8);
	ihdr[3] = (guint8)w;
	ihdr[4] = (guint8)(h >> 24);
	ihdr[5] = (guint8)(h >> 16);
	ihdr[6] = (guint8)(h >> 8);
	ihdr[7] = (guint8)h;
	ihdr[8] = 8;
	ihdr[9] = 6;
	ihdr[10] = 0;
	ihdr[11] = 0;
	ihdr[12] = 0;
	if (ok) {
		guint32 c = crc32_update(0xffffffffu, (const guint8 *)"IHDR", 4);
		c = crc32_update(c, ihdr, sizeof(ihdr)) ^ 0xffffffffu;
		ok = png_file_u32be(f, sizeof(ihdr)) &&
		     png_file_write(f, "IHDR", 4) &&
		     png_file_write(f, ihdr, sizeof(ihdr)) &&
		     png_file_u32be(f, c);
	}

	guint32 crc = 0xffffffffu;
	if (ok) {
		guint8 zhdr[2] = { 0x78, 0x01 };
		crc = crc32_update(crc, (const guint8 *)"IDAT", 4);
		crc = crc32_update(crc, zhdr, sizeof(zhdr));
		ok = png_file_u32be(f, (guint32)zlen) &&
		     png_file_write(f, "IDAT", 4) &&
		     png_file_write(f, zhdr, sizeof(zhdr));
	}

	guint8 *row = NULL;
	guint8 *block = NULL;
	if (ok) {
		row = g_malloc(row_bytes);
		block = g_malloc(65535);
	}
	guint32 adler = 1;
	gsize raw_off = 0, block_fill = 0;
	int gy = 0;
	gboolean row_have = FALSE;
	gsize row_pos = 0;
	while (ok && raw_off < total) {
		if (!row_have) {
			row[0] = 0;
			const guint32 *srow = (const guint32 *)(const void *)(
				surface->pixels + (gsize)gy * surface->stride);
			png_unpremultiply_row(row + 1, srow, w);
			gy++;
			row_have = TRUE;
			row_pos = 0;
		}
		gsize space = 65535 - block_fill;
		gsize avail = row_bytes - row_pos;
		gsize take = space < avail ? space : avail;
		memcpy(block + block_fill, row + row_pos, take);
		block_fill += take;
		row_pos += take;
		raw_off += take;
		if (row_pos == row_bytes) {
			row_have = FALSE;
			row_pos = 0;
		}
		if (block_fill == 65535 || raw_off == total) {
			gsize n = block_fill;
			gboolean final = raw_off >= total;
			guint8 bhdr[5];
			bhdr[0] = final ? 0x01 : 0x00;
			bhdr[1] = (guint8)(n & 0xff);
			bhdr[2] = (guint8)((n >> 8) & 0xff);
			bhdr[3] = (guint8)(~n & 0xff);
			bhdr[4] = (guint8)((~n >> 8) & 0xff);
			adler = png_adler32_dispatch(adler, block, n);
			crc = crc32_update(crc, bhdr, sizeof(bhdr));
			crc = crc32_update(crc, block, n);
			if (!png_file_write(f, bhdr, sizeof(bhdr)) ||
			    !png_file_write(f, block, n)) {
				ok = FALSE;
				break;
			}
			block_fill = 0;
		}
	}
	g_free(block);
	g_free(row);

	if (ok) {
		guint8 adler_be[4] = { (guint8)(adler >> 24), (guint8)(adler >> 16),
				       (guint8)(adler >> 8), (guint8)adler };
		crc = crc32_update(crc, adler_be, sizeof(adler_be));
		guint32 crc_final = crc ^ 0xffffffffu;
		ok = png_file_write(f, adler_be, sizeof(adler_be)) &&
		     png_file_u32be(f, crc_final);
	}
	if (ok) {
		guint32 iend_crc = crc32_update(0xffffffffu, (const guint8 *)"IEND", 4) ^
				   0xffffffffu;
		ok = png_file_u32be(f, 0) && png_file_write(f, "IEND", 4) &&
		     png_file_u32be(f, iend_crc);
	}
	if (fclose(f) != 0)
		ok = FALSE;
	if (!ok) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "failed writing '%s'",
			    path);
		return FALSE;
	}
	return TRUE;
}

gboolean dtk_paint_surface_write_ppm(const DtkPaintSurface *surface, const char *path,
				     GError **error)
{
	if (!surface)
		return FALSE;
	gchar *header = g_strdup_printf("P6\n%d %d\n255\n", surface->width, surface->height);
	gsize header_len = strlen(header);
	gsize body_len = (gsize)surface->width * (gsize)surface->height * 3;
	guint8 *buf = g_malloc(header_len + body_len);
	memcpy(buf, header, header_len);
	guint8 *p = buf + header_len;
	for (int y = 0; y < surface->height; y++) {
		const guint32 *srow = (const guint32 *)(const void *)(surface->pixels +
								     (gsize)y * surface->stride);
		for (int x = 0; x < surface->width; x++) {
			guint32 px = srow[x];
			*p++ = (guint8)(px >> 16);
			*p++ = (guint8)(px >> 8);
			*p++ = (guint8)px;
		}
	}
	gboolean ok = write_all(path, buf, header_len + body_len, error);
	g_free(buf);
	g_free(header);
	return ok;
}

/* ------------------------------------------------------------------ */
/* PNG decoding (8-bit/4-bit/2-bit/1-bit, non-interlaced, zlib inflate) */
/* ------------------------------------------------------------------ */

typedef struct {
	const guint8 *data;
	gsize len;
	gsize bitpos;
	gboolean error;
} PngBits;

static guint32 png_rd32be(const guint8 *p)
{
	return ((guint32)p[0] << 24) | ((guint32)p[1] << 16) | ((guint32)p[2] << 8) |
	       (guint32)p[3];
}

static guint32 png_rd16be(const guint8 *p)
{
	return ((guint32)p[0] << 8) | (guint32)p[1];
}

static int png_bits_read(PngBits *b, int n)
{
	guint32 v = 0;
	if (n == 0)
		return 0;
	if (n < 0 || n > 16) {
		b->error = TRUE;
		return 0;
	}
	for (int i = 0; i < n; i++) {
		gsize byte = b->bitpos >> 3;
		if (byte >= b->len) {
			b->error = TRUE;
			return 0;
		}
		guint32 bit = (b->data[byte] >> (b->bitpos & 7)) & 1u;
		v |= bit << i;
		b->bitpos++;
	}
	return (int)v;
}

static void png_bits_align(PngBits *b)
{
	b->bitpos = (b->bitpos + 7) & ~(gsize)7;
}

#define PNG_HUFF_BITS 15
#define PNG_HUFF_MAX_SYMS 320

typedef struct {
	int count[PNG_HUFF_BITS + 1];
	int symbol[PNG_HUFF_MAX_SYMS];
} PngHuff;

/* Build a canonical Huffman decode table from code lengths. Returns FALSE
 * for over-subscribed or oversized tables. Incomplete tables are allowed
 * (they decode as errors only if an unused code is encountered). */
static gboolean png_huff_build(PngHuff *h, const guint8 *lengths, int n)
{
	if (n <= 0 || n > PNG_HUFF_MAX_SYMS)
		return FALSE;
	memset(h, 0, sizeof(*h));
	for (int i = 0; i < n; i++) {
		if (lengths[i] > PNG_HUFF_BITS)
			return FALSE;
		h->count[lengths[i]]++;
	}
	h->count[0] = 0;
	int left = 1;
	for (int len = 1; len <= PNG_HUFF_BITS; len++) {
		left <<= 1;
		left -= h->count[len];
		if (left < 0)
			return FALSE;
	}
	int offs[PNG_HUFF_BITS + 1];
	offs[0] = 0;
	offs[1] = 0;
	for (int len = 1; len < PNG_HUFF_BITS; len++)
		offs[len + 1] = offs[len] + h->count[len];
	for (int i = 0; i < n; i++) {
		if (lengths[i] != 0) {
			int idx = offs[lengths[i]]++;
			if (idx < 0 || idx >= PNG_HUFF_MAX_SYMS)
				return FALSE;
			h->symbol[idx] = i;
		}
	}
	return TRUE;
}

static int png_huff_decode(PngBits *b, const PngHuff *h)
{
	int code = 0;
	int first = 0;
	int index = 0;
	for (int len = 1; len <= PNG_HUFF_BITS; len++) {
		int bit = png_bits_read(b, 1);
		if (b->error)
			return -1;
		code |= bit;
		int count = h->count[len];
		if (code - count < first)
			return h->symbol[index + (code - first)];
		index += count;
		first += count;
		first <<= 1;
		code <<= 1;
	}
	return -1;
}

static const int png_len_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
				      35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const int png_len_extra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
				       3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const int png_dist_base[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
				       193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
				       6145, 8193, 12289, 16385, 24577 };
static const int png_dist_extra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
					6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

static gboolean png_inflate_block(PngBits *b, PngHuff *lit, PngHuff *dist, guint8 *out,
				  gsize out_len, gsize *out_pos)
{
	for (;;) {
		int sym = png_huff_decode(b, lit);
		if (sym < 0)
			return FALSE;
		if (sym < 256) {
			if (*out_pos >= out_len)
				return FALSE;
			out[(*out_pos)++] = (guint8)sym;
		} else if (sym == 256) {
			return TRUE;
		} else {
			sym -= 257;
			if (sym >= 29)
				return FALSE;
			int length = png_len_base[sym];
			if (png_len_extra[sym]) {
				int e = png_bits_read(b, png_len_extra[sym]);
				if (b->error)
					return FALSE;
				length += e;
			}
			int dsym = png_huff_decode(b, dist);
			if (dsym < 0 || dsym >= 30)
				return FALSE;
			int distance = png_dist_base[dsym];
			if (png_dist_extra[dsym]) {
				int e = png_bits_read(b, png_dist_extra[dsym]);
				if (b->error)
					return FALSE;
				distance += e;
			}
			if (distance <= 0 || (gsize)distance > *out_pos)
				return FALSE;
			if ((gsize)length > out_len - *out_pos)
				return FALSE;
			for (int i = 0; i < length; i++) {
				out[*out_pos] = out[*out_pos - (gsize)distance];
				(*out_pos)++;
			}
		}
	}
}

static gboolean png_inflate_dynamic(PngBits *b, PngHuff *lit, PngHuff *dist)
{
	int hlit = png_bits_read(b, 5) + 257;
	int hdist = png_bits_read(b, 5) + 1;
	int hclen = png_bits_read(b, 4) + 4;
	if (b->error || hlit > 286 || hdist > 32 || hlit + hdist > PNG_HUFF_MAX_SYMS)
		return FALSE;
	static const guint8 order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5,
					  11, 4, 12, 3, 13, 2, 14, 1, 15 };
	guint8 clens[19] = { 0 };
	for (int i = 0; i < hclen; i++) {
		int v = png_bits_read(b, 3);
		if (b->error)
			return FALSE;
		clens[order[i]] = (guint8)v;
	}
	PngHuff clh;
	if (!png_huff_build(&clh, clens, 19))
		return FALSE;
	guint8 lens[PNG_HUFF_MAX_SYMS];
	int total = hlit + hdist;
	int idx = 0;
	while (idx < total) {
		int sym = png_huff_decode(b, &clh);
		if (sym < 0)
			return FALSE;
		if (sym < 16) {
			lens[idx++] = (guint8)sym;
		} else if (sym == 16) {
			if (idx == 0)
				return FALSE;
			int rep = png_bits_read(b, 2) + 3;
			if (b->error || idx + rep > total)
				return FALSE;
			guint8 prev = lens[idx - 1];
			while (rep--)
				lens[idx++] = prev;
		} else if (sym == 17) {
			int rep = png_bits_read(b, 3) + 3;
			if (b->error || idx + rep > total)
				return FALSE;
			memset(&lens[idx], 0, (gsize)rep);
			idx += rep;
		} else if (sym == 18) {
			int rep = png_bits_read(b, 7) + 11;
			if (b->error || idx + rep > total)
				return FALSE;
			memset(&lens[idx], 0, (gsize)rep);
			idx += rep;
		} else {
			return FALSE;
		}
	}
	if (lens[256] == 0)
		return FALSE;
	if (!png_huff_build(lit, lens, hlit))
		return FALSE;
	if (!png_huff_build(dist, lens + hlit, hdist))
		return FALSE;
	return TRUE;
}

static gboolean png_inflate_zlib(const guint8 *src, gsize src_len, guint8 *out, gsize out_len,
				  GError **error)
{
	if (src_len < 6) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "truncated zlib stream");
		return FALSE;
	}
	guint8 cmf = src[0], flg = src[1];
	if ((cmf & 0x0f) != 8 || (cmf >> 4) > 7 || (((guint)cmf << 8) | flg) % 31 != 0 ||
	    (flg & 0x20) != 0) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "invalid zlib header");
		return FALSE;
	}
	PngBits b = { src + 2, src_len - 2, 0, FALSE };
	gsize out_pos = 0;
	gboolean final = FALSE;
	while (!final) {
		int bfinal = png_bits_read(&b, 1);
		int btype = png_bits_read(&b, 2);
		if (b.error || bfinal < 0 || btype < 0) {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
				    "truncated deflate block header");
			return FALSE;
		}
		final = bfinal != 0;
		if (btype == 0) {
			png_bits_align(&b);
			gsize pos = b.bitpos >> 3;
			if (b.len - pos < 4) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "truncated stored deflate block");
				return FALSE;
			}
			guint len = (guint)b.data[pos] | ((guint)b.data[pos + 1] << 8);
			guint nlen = (guint)b.data[pos + 2] | ((guint)b.data[pos + 3] << 8);
			if ((len ^ 0xffffu) != nlen) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid stored deflate block length");
				return FALSE;
			}
			pos += 4;
			if (b.len - pos < len || out_len - out_pos < len) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "stored deflate block exceeds buffer");
				return FALSE;
			}
			memcpy(out + out_pos, b.data + pos, len);
			out_pos += len;
			b.bitpos = (pos + len) * 8;
		} else if (btype == 1 || btype == 2) {
			PngHuff lit, dist;
			if (btype == 1) {
				guint8 llens[288];
				for (int i = 0; i < 144; i++)
					llens[i] = 8;
				for (int i = 144; i < 256; i++)
					llens[i] = 9;
				for (int i = 256; i < 280; i++)
					llens[i] = 7;
				for (int i = 280; i < 288; i++)
					llens[i] = 8;
				guint8 dlens[32];
				memset(dlens, 5, sizeof(dlens));
				if (!png_huff_build(&lit, llens, 288) ||
				    !png_huff_build(&dist, dlens, 32)) {
					g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
						    "invalid fixed deflate table");
					return FALSE;
				}
			} else if (!png_inflate_dynamic(&b, &lit, &dist)) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid dynamic deflate table");
				return FALSE;
			}
			if (!png_inflate_block(&b, &lit, &dist, out, out_len, &out_pos) ||
			    b.error) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid deflate data");
				return FALSE;
			}
		} else {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
				    "invalid deflate block type");
			return FALSE;
		}
	}
	png_bits_align(&b);
	gsize consumed = 2 + (b.bitpos >> 3);
	if (consumed + 4 > src_len) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			    "missing zlib checksum");
		return FALSE;
	}
	if (out_pos != out_len) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			    "decompressed data size mismatch");
		return FALSE;
	}
	guint32 expected = png_rd32be(src + consumed);
	guint32 actual = png_adler32_dispatch(1, out, out_len);
	if (expected != actual) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			    "zlib checksum mismatch");
		return FALSE;
	}
	return TRUE;
}

static inline guint8 png_paeth(guint8 a, guint8 b, guint8 c)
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

static void png_unfilter_up_scalar(guint8 *row, const guint8 *prev, gsize len)
{
	if (prev) {
		for (gsize i = 0; i < len; i++)
			row[i] = (guint8)(row[i] + prev[i]);
	}
}

static void png_unfilter_sub_scalar(guint8 *row, gsize len, int bpp)
{
	for (gsize i = (gsize)bpp; i < len; i++)
		row[i] = (guint8)(row[i] + row[i - (gsize)bpp]);
}

#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
static PngUnfilterUpFn resolve_png_unfilter_up(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_UNFILTER_UP;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_unfilter_up;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_unfilter_up_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_UNFILTER_UP_SWITCH(dtk_x86_32); }
#endif


	return png_unfilter_up_scalar;
}
static void png_unfilter_up_dispatch(guint8 *row, const guint8 *prev, gsize len)
	DTK_ARCH_IFUNC(resolve_png_unfilter_up);
static PngUnfilterSubFn resolve_png_unfilter_sub(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_UNFILTER_SUB;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_unfilter_sub;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_unfilter_sub_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_UNFILTER_SUB_SWITCH(dtk_x86_32); }
#endif


	return png_unfilter_sub_scalar;
}
static void png_unfilter_sub_dispatch(guint8 *row, gsize len, int bpp)
	DTK_ARCH_IFUNC(resolve_png_unfilter_sub);
#elif DTK_HAVE_X86_64_SSE2
#define png_unfilter_up_dispatch dtk_x86_64_sse2_png_unfilter_up
#define png_unfilter_sub_dispatch dtk_x86_64_sse2_png_unfilter_sub
#elif DTK_HAVE_X86_32_SIMD
#define png_unfilter_up_dispatch dtk_x86_32_png_unfilter_up
#define png_unfilter_sub_dispatch dtk_x86_32_png_unfilter_sub
#elif DTK_HAVE_NEON
#define png_unfilter_up_dispatch png_unfilter_up_neon
#define png_unfilter_sub_dispatch png_unfilter_sub_neon
#else
#define png_unfilter_up_dispatch png_unfilter_up_scalar
#define png_unfilter_sub_dispatch png_unfilter_sub_scalar
#endif

static void png_unfilter_row(guint8 *row, const guint8 *prev, gsize row_bytes, int bpp,
			     guint8 filter)
{
	switch (filter) {
	case 0:
		break;
	case 1:
		png_unfilter_sub_dispatch(row, row_bytes, bpp);
		break;
	case 2:
		png_unfilter_up_dispatch(row, prev, row_bytes);
		break;
	case 3:
		for (gsize i = 0; i < row_bytes; i++) {
			int a = i >= (gsize)bpp ? row[i - (gsize)bpp] : 0;
			int b = prev ? prev[i] : 0;
			row[i] = (guint8)(row[i] + ((a + b) >> 1));
		}
		break;
	case 4:
		for (gsize i = 0; i < row_bytes; i++) {
			int a = i >= (gsize)bpp ? row[i - (gsize)bpp] : 0;
			int b = prev ? prev[i] : 0;
			int c = (prev && i >= (gsize)bpp) ? prev[i - (gsize)bpp] : 0;
			row[i] = (guint8)(row[i] + png_paeth((guint8)a, (guint8)b, (guint8)c));
		}
		break;
	default:
		break;
	}
}

static guint32 png_premultiply(guint8 r, guint8 g, guint8 b, guint8 a)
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

static void png_premultiply_rgba8_row_scalar(guint32 *dst, const guint8 *src, int width)
{
	for (int x = 0; x < width; x++) {
		const guint8 *p = src + (gsize)x * 4u;
		dst[x] = png_premultiply(p[0], p[1], p[2], p[3]);
	}
}

static void png_rgb8_to_argb_row_scalar(guint32 *dst, const guint8 *src, int width)
{
	for (int x = 0; x < width; x++) {
		const guint8 *p = src + (gsize)x * 3u;
		dst[x] = 0xff000000u | ((guint32)p[0] << 16) |
			 ((guint32)p[1] << 8) | p[2];
	}
}

static void png_gray_alpha8_row_scalar(guint32 *dst, const guint8 *src, int width)
{
	for (int x = 0; x < width; x++) {
		const guint8 *p = src + (gsize)x * 2u;
		dst[x] = png_premultiply(p[0], p[0], p[0], p[1]);
	}
}

static void png_gray8_row_scalar(guint32 *dst, const guint8 *src, int width)
{
	for (int x = 0; x < width; x++) {
		guint32 v = src[x];
		dst[x] = 0xff000000u | (v << 16) | (v << 8) | v;
	}
}

#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
static PngRowFn resolve_png_premultiply_rgba8(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_PREMULTIPLY_RGBA8;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_premultiply_rgba8;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_premultiply_rgba8_row_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32); }
#endif


	return png_premultiply_rgba8_row_scalar;
}
static void png_premultiply_rgba8_row(guint32 *dst, const guint8 *src, int width)
	DTK_ARCH_IFUNC(resolve_png_premultiply_rgba8);
static PngRowFn resolve_png_rgb8_to_argb(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_RGB8_TO_ARGB;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_rgb8_to_argb;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_rgb8_to_argb_row_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32); }
#endif


	return png_rgb8_to_argb_row_scalar;
}
static void png_rgb8_to_argb_row(guint32 *dst, const guint8 *src, int width)
	DTK_ARCH_IFUNC(resolve_png_rgb8_to_argb);
static PngRowFn resolve_png_gray_alpha8(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_GRAY_ALPHA8;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_gray_alpha8;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_gray_alpha8_row_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32); }
#endif


	return png_gray_alpha8_row_scalar;
}
static void png_gray_alpha8_row(guint32 *dst, const guint8 *src, int width)
	DTK_ARCH_IFUNC(resolve_png_gray_alpha8);
static PngRowFn resolve_png_gray8(void)
{
	DtkPngKernelId kid = DTK_PNG_KERNEL_GRAY8;
	DtkPngImpl impl = dtk_choose_png_impl(kid);
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2)
		return dtk_sve2_png_gray8;
#endif
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON)
		return png_gray8_row_neon;
#elif DTK_HAVE_X86_64_SSE2
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_avx2); }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse41); }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_ssse3); }
#endif
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_64_sse2); }

#elif DTK_HAVE_X86_32_IFUNC
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_avx2); }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse41); }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_ssse3); }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse2); }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32_sse); }
#endif
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_ROW_SWITCH(dtk_x86_32); }
#endif


	return png_gray8_row_scalar;
}
static void png_gray8_row(guint32 *dst, const guint8 *src, int width)
	DTK_ARCH_IFUNC(resolve_png_gray8);
#elif DTK_HAVE_X86_64_SSE2
#define png_premultiply_rgba8_row dtk_x86_64_sse2_png_premultiply_rgba8
#define png_rgb8_to_argb_row dtk_x86_64_sse2_png_rgb8_to_argb
#define png_gray_alpha8_row dtk_x86_64_sse2_png_gray_alpha8
#define png_gray8_row dtk_x86_64_sse2_png_gray8
#elif DTK_HAVE_X86_32_SIMD
#define png_premultiply_rgba8_row dtk_x86_32_png_premultiply_rgba8
#define png_rgb8_to_argb_row dtk_x86_32_png_rgb8_to_argb
#define png_gray_alpha8_row dtk_x86_32_png_gray_alpha8
#define png_gray8_row dtk_x86_32_png_gray8
#elif DTK_HAVE_NEON
#define png_premultiply_rgba8_row png_premultiply_rgba8_row_neon
#define png_rgb8_to_argb_row png_rgb8_to_argb_row_neon
#define png_gray_alpha8_row png_gray_alpha8_row_neon
#define png_gray8_row png_gray8_row_neon
#else
#define png_premultiply_rgba8_row png_premultiply_rgba8_row_scalar
#define png_rgb8_to_argb_row png_rgb8_to_argb_row_scalar
#define png_gray_alpha8_row png_gray_alpha8_row_scalar
#define png_gray8_row png_gray8_row_scalar
#endif


#if DTK_HAVE_NEON

/* Exact mul255 matching png_premultiply (round(x*a/255), with 0/255 cases). */
static inline uint16x8_t png_neon_mul255_u16(uint16x8_t v, uint16x8_t k)
{
	uint16x8_t t = vmulq_u16(v, k);
	t = vaddq_u16(t, vdupq_n_u16(128));
	t = vaddq_u16(t, vshrq_n_u16(t, 8));
	return vshrq_n_u16(t, 8);
}

static inline guint32 png_neon_hsum_u16x8(uint16x8_t v)
{
	uint16x4_t s = vadd_u16(vget_low_u16(v), vget_high_u16(v));
	s = vpadd_u16(s, s);
	s = vpadd_u16(s, s);
	return (guint32)vget_lane_u16(s, 0);
}

static const guint8 png_neon_adler_weights[16] __attribute__((aligned(16))) = {
	16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1
};

static guint32 png_adler32_neon(guint32 adler, const guint8 *data, gsize len)
{
	guint64 a = adler & 0xffffu;
	guint64 b = (adler >> 16) & 0xffffu;
	const uint8x16_t weights = vld1q_u8(png_neon_adler_weights);
	while (len > 0) {
		gsize chunk = len > 5552 ? 5552 : len;
		len -= chunk;
		gsize left = chunk;
		while (left >= 16) {
			uint8x16_t d = vld1q_u8(data);
			uint16x4_t sl = vpaddl_u8(vget_low_u8(d));
			uint16x4_t sh = vpaddl_u8(vget_high_u8(d));
			uint16x4_t sp = vpadd_u16(sl, sh);
			sp = vpadd_u16(sp, sp);
			sp = vpadd_u16(sp, sp);
			guint64 s = vget_lane_u16(sp, 0);
			uint16x8_t wsum = vaddq_u16(
				vmull_u8(vget_low_u8(d), vget_low_u8(weights)),
				vmull_u8(vget_high_u8(d), vget_high_u8(weights)));
			guint64 ws = png_neon_hsum_u16x8(wsum);
			guint64 a_old = a;
			a += s;
			b += 16u * a_old + ws;
			data += 16;
			left -= 16;
		}
		while (left--) {
			a += *data++;
			b += a;
		}
		a %= 65521u;
		b %= 65521u;
	}
	return (guint32)((b << 16) | a);
}

static void png_unfilter_up_neon(guint8 *row, const guint8 *prev, gsize len)
{
	if (!prev || len == 0)
		return;
	gsize i = 0;
	for (; i + 16 <= len; i += 16) {
		uint8x16_t r = vld1q_u8(row + i);
		uint8x16_t p = vld1q_u8(prev + i);
		vst1q_u8(row + i, vaddq_u8(r, p));
	}
	for (; i < len; i++)
		row[i] = (guint8)(row[i] + prev[i]);
}

static const guint8 png_neon_sub_carry_idx[4][16] __attribute__((aligned(16))) = {
	/* bpp 1: broadcast previous last byte to every lane */
	{ 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15 },
	/* bpp 2: previous last 2 bytes repeated per channel */
	{ 14, 15, 14, 15, 14, 15, 14, 15, 14, 15, 14, 15, 14, 15, 14, 15 },
	/* bpp 3: previous last 3 bytes repeated per channel */
	{ 13, 14, 15, 13, 14, 15, 13, 14, 15, 13, 14, 15, 13, 14, 15, 13 },
	/* bpp 4: previous last 4 bytes repeated per channel */
	{ 12, 13, 14, 15, 12, 13, 14, 15, 12, 13, 14, 15, 12, 13, 14, 15 }
};

static void png_unfilter_sub_neon(guint8 *row, gsize len, int bpp)
{
	if (len == 0)
		return;
	if (bpp < 1 || bpp > 4) {
		for (gsize i = (gsize)bpp; i < len; i++)
			row[i] = (guint8)(row[i] + row[i - (gsize)bpp]);
		return;
	}
	uint8x16_t prev = vdupq_n_u8(0);
	const uint8x16_t zero = vdupq_n_u8(0);
	const uint8x16_t carry_idx = vld1q_u8(png_neon_sub_carry_idx[bpp - 1]);
	gsize i = 0;
	/* VEXT immediates must be compile-time constants, so unroll the four
	 * supported bytes-per-pixel values.  Each block computes the in-block
	 * prefix sum, then adds the previous block's final channel bytes
	 * broadcast to every matching channel lane. */
	switch (bpp) {
	case 1:
		for (; i + 16 <= len; i += 16) {
			uint8x16_t v = vld1q_u8(row + i);
			v = vaddq_u8(v, vextq_u8(zero, v, 15));
			v = vaddq_u8(v, vextq_u8(zero, v, 14));
			v = vaddq_u8(v, vextq_u8(zero, v, 12));
			v = vaddq_u8(v, vextq_u8(zero, v, 8));
			v = vaddq_u8(v, dtk_neon_tbl1q_u8(prev, carry_idx));
			vst1q_u8(row + i, v);
			prev = v;
		}
		break;
	case 2:
		for (; i + 16 <= len; i += 16) {
			uint8x16_t v = vld1q_u8(row + i);
			v = vaddq_u8(v, vextq_u8(zero, v, 14));
			v = vaddq_u8(v, vextq_u8(zero, v, 12));
			v = vaddq_u8(v, vextq_u8(zero, v, 8));
			v = vaddq_u8(v, dtk_neon_tbl1q_u8(prev, carry_idx));
			vst1q_u8(row + i, v);
			prev = v;
		}
		break;
	case 3:
		for (; i + 16 <= len; i += 16) {
			uint8x16_t v = vld1q_u8(row + i);
			v = vaddq_u8(v, vextq_u8(zero, v, 13));
			v = vaddq_u8(v, vextq_u8(zero, v, 10));
			v = vaddq_u8(v, vextq_u8(zero, v, 4));
			v = vaddq_u8(v, dtk_neon_tbl1q_u8(prev, carry_idx));
			vst1q_u8(row + i, v);
			prev = v;
		}
		break;
	default: /* bpp == 4 */
		for (; i + 16 <= len; i += 16) {
			uint8x16_t v = vld1q_u8(row + i);
			v = vaddq_u8(v, vextq_u8(zero, v, 12));
			v = vaddq_u8(v, vextq_u8(zero, v, 8));
			v = vaddq_u8(v, dtk_neon_tbl1q_u8(prev, carry_idx));
			vst1q_u8(row + i, v);
			prev = v;
		}
		break;
	}
	gsize tail = i == 0 ? (gsize)bpp : i;
	for (; tail < len; tail++)
		row[tail] = (guint8)(row[tail] + row[tail - (gsize)bpp]);
}

/* Source rows of premultiply/RGB/gray kernels are byte streams (R,G,B,A or
 * R,G,B or gray,alpha), so their VLD4/VLD3/VLD2 channel indices are explicit
 * byte offsets.  Destination pixels are native uint32_t 0xAARRGGBB words and
 * must be written in host memory byte order via DTK_NEON_CH_*. */
static void png_premultiply_rgba8_row_neon(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
	for (; x + 8 <= width; x += 8) {
		uint8x8x4_t in = vld4_u8(src + (gsize)x * 4u);
		uint16x8_t a16 = vmovl_u8(in.val[3]);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_B] =
			vqmovn_u16(png_neon_mul255_u16(vmovl_u8(in.val[2]), a16));
		o.val[DTK_NEON_CH_G] =
			vqmovn_u16(png_neon_mul255_u16(vmovl_u8(in.val[1]), a16));
		o.val[DTK_NEON_CH_R] =
			vqmovn_u16(png_neon_mul255_u16(vmovl_u8(in.val[0]), a16));
		o.val[DTK_NEON_CH_A] = in.val[3];
		vst4_u8((uint8_t *)(void *)(dst + x), o);
	}
	if (x < width)
		png_premultiply_rgba8_row_scalar(dst + x, src + (gsize)x * 4u, width - x);
}

static void png_rgb8_to_argb_row_neon(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
	for (; x + 8 <= width; x += 8) {
		uint8x8x3_t in = vld3_u8(src + (gsize)x * 3u);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_R] = in.val[0];
		o.val[DTK_NEON_CH_G] = in.val[1];
		o.val[DTK_NEON_CH_B] = in.val[2];
		o.val[DTK_NEON_CH_A] = vdup_n_u8(255);
		vst4_u8((uint8_t *)(void *)(dst + x), o);
	}
	if (x < width)
		png_rgb8_to_argb_row_scalar(dst + x, src + (gsize)x * 3u, width - x);
}

static void png_gray_alpha8_row_neon(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
	for (; x + 8 <= width; x += 8) {
		uint8x8x2_t in = vld2_u8(src + (gsize)x * 2u);
		uint16x8_t a16 = vmovl_u8(in.val[1]);
		uint8x8_t p8 = vqmovn_u16(png_neon_mul255_u16(vmovl_u8(in.val[0]), a16));
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_R] = p8;
		o.val[DTK_NEON_CH_G] = p8;
		o.val[DTK_NEON_CH_B] = p8;
		o.val[DTK_NEON_CH_A] = in.val[1];
		vst4_u8((uint8_t *)(void *)(dst + x), o);
	}
	if (x < width)
		png_gray_alpha8_row_scalar(dst + x, src + (gsize)x * 2u, width - x);
}

static void png_gray8_row_neon(guint32 *dst, const guint8 *src, int width)
{
	int x = 0;
	uint8x8_t a = vdup_n_u8(255);
	for (; x + 8 <= width; x += 8) {
		uint8x8_t v = vld1_u8(src + x);
		uint8x8x4_t o;
		o.val[DTK_NEON_CH_R] = v;
		o.val[DTK_NEON_CH_G] = v;
		o.val[DTK_NEON_CH_B] = v;
		o.val[DTK_NEON_CH_A] = a;
		vst4_u8((uint8_t *)(void *)(dst + x), o);
	}
	if (x < width)
		png_gray8_row_scalar(dst + x, src + x, width - x);
}

static void png_unpremultiply_row_neon(guint8 *dst, const guint32 *src, int width)
{
	int x = 0;
	const uint8x8_t k255 = vdup_n_u8(255);
	const uint8x8_t k0 = vdup_n_u8(0);
	for (; x + 8 <= width; x += 8) {
		const uint8_t *sp = (const uint8_t *)(const void *)(src + x);
		/* Source pixels are native 0xAARRGGBB words; destination is a
		 * straight RGBA byte stream in explicit R,G,B,A order. */
		uint8x8x4_t in = vld4_u8(sp);
		uint8x8_t vb = in.val[DTK_NEON_CH_B];
		uint8x8_t vg = in.val[DTK_NEON_CH_G];
		uint8x8_t vr = in.val[DTK_NEON_CH_R];
		uint8x8_t va = in.val[DTK_NEON_CH_A];
		uint8x8_t eq255 = vceq_u8(va, k255);
		uint8x8_t eq0 = vceq_u8(va, k0);
		if (vget_lane_u64(vreinterpret_u64_u8(eq255), 0) == ~(guint64)0) {
			uint8x8x4_t o;
			o.val[0] = vr;
			o.val[1] = vg;
			o.val[2] = vb;
			o.val[3] = va;
			vst4_u8(dst + (gsize)x * 4u, o);
		} else if (vget_lane_u64(vreinterpret_u64_u8(eq0), 0) == ~(guint64)0) {
			uint8x8x4_t o;
			o.val[0] = k0;
			o.val[1] = k0;
			o.val[2] = k0;
			o.val[3] = k0;
			vst4_u8(dst + (gsize)x * 4u, o);
		} else {
			png_unpremultiply_row_scalar(dst + (gsize)x * 4u, src + x, 8);
		}
	}
	if (x < width)
		png_unpremultiply_row_scalar(dst + (gsize)x * 4u, src + x, width - x);
}

#endif /* DTK_HAVE_NEON */

DtkPaintSurface *dtk_paint_surface_decode_png(const guint8 *data, gsize len, GError **error)
{
	static const guint8 sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	if (!data || len < 8 || memcmp(data, sig, 8) != 0) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "invalid PNG signature");
		return NULL;
	}
	gboolean have_ihdr = FALSE, have_plte = FALSE, have_trns = FALSE;
	gboolean have_idat = FALSE, have_iend = FALSE;
	guint32 width = 0, height = 0;
	int bit_depth = 0, color_type = -1;
	guint8 plte[256 * 3];
	guint plte_entries = 0;
	guint8 trns[256];
	guint trns_len = 0;
	guint8 *idat = NULL;
	gsize idat_len = 0, idat_cap = 0;
	gsize off = 8;
	while (off + 8 <= len) {
		if (off + 12 > len) {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
				    "truncated PNG chunk");
			goto fail;
		}
		guint32 clen = png_rd32be(data + off);
		const guint8 *type = data + off + 4;
		if (clen > 0x7fffffffu || (gsize)clen > len - off - 12) {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
				    "truncated PNG chunk");
			goto fail;
		}
		const guint8 *cd = data + off + 8;
		if (memcmp(type, "IHDR", 4) == 0) {
			if (have_ihdr || clen != 13) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid IHDR chunk");
				goto fail;
			}
			have_ihdr = TRUE;
			width = png_rd32be(cd);
			height = png_rd32be(cd + 4);
			bit_depth = cd[8];
			color_type = cd[9];
			if (width == 0 || height == 0 || width > 32767 || height > 32767 ||
			    (guint64)width * height > 16u * 1024u * 1024u) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "PNG dimensions out of supported range");
				goto fail;
			}
			if (cd[10] != 0 || cd[11] != 0) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "unsupported PNG compression/filter method");
				goto fail;
			}
			if (cd[12] != 0) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "interlaced PNG is not supported");
				goto fail;
			}
			gboolean ok = FALSE;
			switch (color_type) {
			case 0:
				ok = bit_depth == 1 || bit_depth == 2 || bit_depth == 4 ||
				     bit_depth == 8;
				break;
			case 2:
			case 4:
			case 6:
				ok = bit_depth == 8;
				break;
			case 3:
				ok = bit_depth == 1 || bit_depth == 2 || bit_depth == 4 ||
				     bit_depth == 8;
				break;
			default:
				ok = FALSE;
				break;
			}
			if (!ok) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "unsupported PNG color type/bit depth");
				goto fail;
			}
		} else if (memcmp(type, "PLTE", 4) == 0) {
			if (!have_ihdr || have_idat || have_plte || clen == 0 ||
			    clen % 3 != 0 || clen > 768) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid PLTE chunk");
				goto fail;
			}
			have_plte = TRUE;
			plte_entries = clen / 3;
			memcpy(plte, cd, clen);
		} else if (memcmp(type, "tRNS", 4) == 0) {
			if (!have_ihdr || have_idat || have_trns || clen > 256) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid tRNS chunk");
				goto fail;
			}
			if (color_type == 3) {
				if (!have_plte || clen > plte_entries) {
					g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
						    "invalid palette tRNS chunk");
					goto fail;
				}
			} else if (color_type == 0) {
				if (clen != 2) {
					g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
						    "invalid gray tRNS chunk");
					goto fail;
				}
			} else if (color_type == 2) {
				if (clen != 6) {
					g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
						    "invalid RGB tRNS chunk");
					goto fail;
				}
			} else {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "unexpected tRNS chunk");
				goto fail;
			}
			have_trns = TRUE;
			trns_len = clen;
			if (clen)
				memcpy(trns, cd, clen);
		} else if (memcmp(type, "IDAT", 4) == 0) {
			if (!have_ihdr) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "IDAT before IHDR");
				goto fail;
			}
			if (color_type == 3 && !have_plte) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "palette PNG missing PLTE");
				goto fail;
			}
			have_idat = TRUE;
			if (clen > 0) {
				if (idat_len + clen > idat_cap) {
					gsize cap = idat_cap ? idat_cap : 4096;
					while (cap < idat_len + clen) {
						if (cap > G_MAXSIZE / 2) {
							g_set_error(error, G_FILE_ERROR,
								    G_FILE_ERROR_INVAL,
								    "PNG IDAT too large");
							goto fail;
						}
						cap *= 2;
					}
					idat = g_realloc(idat, cap);
					idat_cap = cap;
				}
				memcpy(idat + idat_len, cd, clen);
				idat_len += clen;
			}
		} else if (memcmp(type, "IEND", 4) == 0) {
			if (clen != 0) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "invalid IEND chunk");
				goto fail;
			}
			have_iend = TRUE;
			break;
		}
		off += 12 + (gsize)clen;
	}
	if (!have_ihdr || !have_idat || !have_iend) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			    "incomplete PNG stream");
		goto fail;
	}
	if (color_type == 3 && !have_plte) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			    "palette PNG missing PLTE");
		goto fail;
	}
	int channels = 0;
	switch (color_type) {
	case 0:
		channels = 1;
		break;
	case 2:
		channels = 3;
		break;
	case 3:
		channels = 1;
		break;
	case 4:
		channels = 2;
		break;
	case 6:
		channels = 4;
		break;
	}
	gsize bits_per_pixel = (gsize)channels * (gsize)bit_depth;
	gsize row_bytes = (width * bits_per_pixel + 7) / 8;
	if (row_bytes > G_MAXSIZE / (gsize)height - 1) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			    "PNG scanline size overflow");
		goto fail;
	}
	gsize raw_len = (row_bytes + 1) * (gsize)height;
	guint8 *raw = g_malloc(raw_len);
	if (!png_inflate_zlib(idat, idat_len, raw, raw_len, error)) {
		g_free(raw);
		goto fail;
	}
	int bpp = (int)((bits_per_pixel + 7) / 8);
	if (bpp < 1)
		bpp = 1;
	for (guint32 y = 0; y < height; y++) {
		guint8 *row = raw + (gsize)y * (row_bytes + 1);
		guint8 filter = row[0];
		guint8 *scan = row + 1;
		if (filter > 4) {
			g_free(raw);
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
				    "invalid PNG row filter");
			goto fail;
		}
		const guint8 *prev = y > 0 ? raw + (gsize)(y - 1) * (row_bytes + 1) + 1 : NULL;
		png_unfilter_row(scan, prev, row_bytes, bpp, filter);
	}
	DtkPaintSurface *surface = dtk_paint_surface_new((int)width, (int)height,
							 DTK_PAINT_ARGB8888);
	if (!surface) {
		g_free(raw);
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_NOMEM,
			    "cannot allocate PNG surface");
		goto fail;
	}
	int mask = (1 << bit_depth) - 1;
	guint32 trns_gray = 0, trns_r = 0, trns_g = 0, trns_b = 0;
	if (have_trns && color_type == 0)
		trns_gray = png_rd16be(trns);
	if (have_trns && color_type == 2) {
		trns_r = png_rd16be(trns);
		trns_g = png_rd16be(trns + 2);
		trns_b = png_rd16be(trns + 4);
	}
	if (color_type == 6) {
		for (guint32 y = 0; y < height; y++) {
			const guint8 *scan = raw + (gsize)y * (row_bytes + 1) + 1;
			guint32 *dst = (guint32 *)(void *)(surface->pixels +
							   (gsize)y * surface->stride);
			png_premultiply_rgba8_row(dst, scan, (int)width);
		}
	} else if (color_type == 2 && !have_trns) {
		for (guint32 y = 0; y < height; y++) {
			const guint8 *scan = raw + (gsize)y * (row_bytes + 1) + 1;
			guint32 *dst = (guint32 *)(void *)(surface->pixels +
							   (gsize)y * surface->stride);
			png_rgb8_to_argb_row(dst, scan, (int)width);
		}
	} else if (color_type == 4) {
		for (guint32 y = 0; y < height; y++) {
			const guint8 *scan = raw + (gsize)y * (row_bytes + 1) + 1;
			guint32 *dst = (guint32 *)(void *)(surface->pixels +
							   (gsize)y * surface->stride);
			png_gray_alpha8_row(dst, scan, (int)width);
		}
	} else if (color_type == 0 && bit_depth == 8 && !have_trns) {
		for (guint32 y = 0; y < height; y++) {
			const guint8 *scan = raw + (gsize)y * (row_bytes + 1) + 1;
			guint32 *dst = (guint32 *)(void *)(surface->pixels +
							   (gsize)y * surface->stride);
			png_gray8_row(dst, scan, (int)width);
		}
	} else for (guint32 y = 0; y < height; y++) {
		const guint8 *scan = raw + (gsize)y * (row_bytes + 1) + 1;
		guint32 *dst = (guint32 *)(void *)(surface->pixels +
						   (gsize)y * surface->stride);
		for (guint32 x = 0; x < width; x++) {
			guint8 r = 0, g = 0, b = 0, a = 255;
			if (color_type == 0 || color_type == 3) {
				guint raw_sample;
				if (bit_depth == 8) {
					raw_sample = scan[x];
				} else {
					gsize bit = (gsize)x * (gsize)bit_depth;
					gsize byte = bit >> 3;
					int shift = 8 - bit_depth - (int)(bit & 7);
					raw_sample = (scan[byte] >> shift) & (guint)mask;
				}
				if (color_type == 0) {
					guint8 v = (bit_depth == 8) ? (guint8)raw_sample :
						   (bit_depth == 4) ? (guint8)(raw_sample * 17) :
						   (bit_depth == 2) ? (guint8)(raw_sample * 85) :
								     (guint8)(raw_sample * 255);
					r = g = b = v;
					if (have_trns && raw_sample == trns_gray)
						a = 0;
				} else {
					if (raw_sample >= plte_entries) {
						dtk_paint_surface_free(surface);
						g_free(raw);
						g_set_error(error, G_FILE_ERROR,
							    G_FILE_ERROR_INVAL,
							    "PNG palette index out of range");
						goto fail;
					}
					r = plte[raw_sample * 3 + 0];
					g = plte[raw_sample * 3 + 1];
					b = plte[raw_sample * 3 + 2];
					if (have_trns && raw_sample < trns_len)
						a = trns[raw_sample];
				}
			} else if (color_type == 2) {
				r = scan[x * 3 + 0];
				g = scan[x * 3 + 1];
				b = scan[x * 3 + 2];
				if (have_trns && r == trns_r && g == trns_g && b == trns_b)
					a = 0;
			} else if (color_type == 4) {
				r = g = b = scan[x * 2 + 0];
				a = scan[x * 2 + 1];
			} else {
				r = scan[x * 4 + 0];
				g = scan[x * 4 + 1];
				b = scan[x * 4 + 2];
				a = scan[x * 4 + 3];
			}
			dst[x] = png_premultiply(r, g, b, a);
		}
	}
	g_free(raw);
	g_free(idat);
	return surface;
fail:
	g_free(idat);
	return NULL;
}

guint32 dtk_png_scalar_adler32(guint32 adler, const guint8 *data, gsize len)
{
	return png_adler32_scalar(adler, data, len);
}

void dtk_png_scalar_unfilter_up(guint8 *row, const guint8 *prev, gsize len)
{
	png_unfilter_up_scalar(row, prev, len);
}

void dtk_png_scalar_unfilter_sub(guint8 *row, gsize len, int bpp)
{
	png_unfilter_sub_scalar(row, len, bpp);
}

void dtk_png_scalar_premultiply_rgba8(guint32 *dst, const guint8 *src, int width)
{
	png_premultiply_rgba8_row_scalar(dst, src, width);
}

void dtk_png_scalar_rgb8_to_argb(guint32 *dst, const guint8 *src, int width)
{
	png_rgb8_to_argb_row_scalar(dst, src, width);
}

void dtk_png_scalar_gray_alpha8(guint32 *dst, const guint8 *src, int width)
{
	png_gray_alpha8_row_scalar(dst, src, width);
}

void dtk_png_scalar_gray8(guint32 *dst, const guint8 *src, int width)
{
	png_gray8_row_scalar(dst, src, width);
}

void dtk_png_scalar_unpremultiply_rgba8(guint8 *dst, const guint32 *src, int width)
{
	png_unpremultiply_row_scalar(dst, src, width);
}

gboolean dtk_png_kernel_available(DtkPngKernelId kernel, DtkPngImpl impl)
{
	if (kernel < 0 || kernel >= DTK_PNG_KERNEL_COUNT)
		return FALSE;
	switch (impl) {
	case DTK_PNG_IMPL_SCALAR:
		return TRUE;
	case DTK_PNG_IMPL_NEON:
#if DTK_HAVE_NEON
		return dtk_arch_cpu_has_neon();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_SVE2:
#if DTK_HAVE_SVE2
		return dtk_arch_cpu_has_sve2();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_64_SSE2:
#if DTK_HAVE_X86_64_SSE2
		return dtk_arch_cpu_has_sse2();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_64_SSSE3:
#if DTK_HAVE_X86_64_SSSE3
		return dtk_arch_cpu_has_ssse3();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_64_SSE41:
#if DTK_HAVE_X86_64_SSE41
		return dtk_arch_cpu_has_sse4_1();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_64_AVX2:
#if DTK_HAVE_X86_64_AVX2
		return dtk_arch_cpu_has_avx2();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_32:
#if DTK_HAVE_X86_32_SIMD
		return TRUE;
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_32_SSE:
#if DTK_HAVE_X86_32_SSE
		return dtk_arch_cpu_has_sse();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_32_SSE2:
#if DTK_HAVE_X86_32_SSE2
		return dtk_arch_cpu_has_sse2();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_32_SSSE3:
#if DTK_HAVE_X86_32_SSSE3
		return dtk_arch_cpu_has_ssse3();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_32_SSE41:
#if DTK_HAVE_X86_32_SSE41
		return dtk_arch_cpu_has_sse4_1();
#else
		return FALSE;
#endif
	case DTK_PNG_IMPL_X86_32_AVX2:
#if DTK_HAVE_X86_32_AVX2
		return dtk_arch_cpu_has_avx2();
#else
		return FALSE;
#endif
	default:
		return FALSE;
	}
}

gboolean dtk_png_kernel_run(DtkPngKernelId kernel, DtkPngImpl impl,
			    DtkPngKernelCall *call)
{
	if (!call || !dtk_png_kernel_available(kernel, impl))
		return FALSE;
	if (impl == DTK_PNG_IMPL_SCALAR) {
		switch (kernel) {
		case DTK_PNG_KERNEL_ADLER32:
			call->result = png_adler32_scalar(call->adler, call->data, call->len);
			return TRUE;
		case DTK_PNG_KERNEL_UNFILTER_UP:
			png_unfilter_up_scalar(call->row, call->prev, call->len);
			return TRUE;
		case DTK_PNG_KERNEL_UNFILTER_SUB:
			png_unfilter_sub_scalar(call->row, call->len, call->bpp);
			return TRUE;
		case DTK_PNG_KERNEL_PREMULTIPLY_RGBA8:
			png_premultiply_rgba8_row_scalar(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_RGB8_TO_ARGB:
			png_rgb8_to_argb_row_scalar(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_GRAY_ALPHA8:
			png_gray_alpha8_row_scalar(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_GRAY8:
			png_gray8_row_scalar(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8:
			png_unpremultiply_row_scalar(call->row, call->src32, call->width);
			return TRUE;
		default:
			return FALSE;
		}
	}
#if DTK_HAVE_NEON
	if (impl == DTK_PNG_IMPL_NEON) {
		switch (kernel) {
		case DTK_PNG_KERNEL_ADLER32:
			call->result = png_adler32_neon(call->adler, call->data, call->len);
			return TRUE;
		case DTK_PNG_KERNEL_UNFILTER_UP:
			png_unfilter_up_neon(call->row, call->prev, call->len);
			return TRUE;
		case DTK_PNG_KERNEL_UNFILTER_SUB:
			png_unfilter_sub_neon(call->row, call->len, call->bpp);
			return TRUE;
		case DTK_PNG_KERNEL_PREMULTIPLY_RGBA8:
			png_premultiply_rgba8_row_neon(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_RGB8_TO_ARGB:
			png_rgb8_to_argb_row_neon(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_GRAY_ALPHA8:
			png_gray_alpha8_row_neon(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_GRAY8:
			png_gray8_row_neon(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8:
			png_unpremultiply_row_neon(call->row, call->src32, call->width);
			return TRUE;
		default:
			return FALSE;
		}
	}
#endif
#if DTK_HAVE_SVE2
	if (impl == DTK_PNG_IMPL_SVE2) {
		switch (kernel) {
		case DTK_PNG_KERNEL_ADLER32:
			call->result = dtk_sve2_png_adler32(call->adler, call->data, call->len);
			return TRUE;
		case DTK_PNG_KERNEL_UNFILTER_UP:
			dtk_sve2_png_unfilter_up(call->row, call->prev, call->len);
			return TRUE;
		case DTK_PNG_KERNEL_UNFILTER_SUB:
			dtk_sve2_png_unfilter_sub(call->row, call->len, call->bpp);
			return TRUE;
		case DTK_PNG_KERNEL_PREMULTIPLY_RGBA8:
			dtk_sve2_png_premultiply_rgba8(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_RGB8_TO_ARGB:
			dtk_sve2_png_rgb8_to_argb(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_GRAY_ALPHA8:
			dtk_sve2_png_gray_alpha8(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_GRAY8:
			dtk_sve2_png_gray8(call->dst32, call->row, call->width);
			return TRUE;
		case DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8:
			dtk_sve2_png_unpremultiply_rgba8(call->row, call->src32, call->width);
			return TRUE;
		default:
			return FALSE;
		}
	}
#endif
#if DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_SIMD
#define DTK_PNG_X86_RUN(fnprefix) \
	switch (kernel) { \
	case DTK_PNG_KERNEL_ADLER32: \
		call->result = fnprefix##_png_adler32(call->adler, call->data, call->len); \
		return TRUE; \
	case DTK_PNG_KERNEL_UNFILTER_UP: \
		fnprefix##_png_unfilter_up(call->row, call->prev, call->len); \
		return TRUE; \
	case DTK_PNG_KERNEL_UNFILTER_SUB: \
		fnprefix##_png_unfilter_sub(call->row, call->len, call->bpp); \
		return TRUE; \
	case DTK_PNG_KERNEL_PREMULTIPLY_RGBA8: \
		fnprefix##_png_premultiply_rgba8(call->dst32, call->row, call->width); \
		return TRUE; \
	case DTK_PNG_KERNEL_RGB8_TO_ARGB: \
		fnprefix##_png_rgb8_to_argb(call->dst32, call->row, call->width); \
		return TRUE; \
	case DTK_PNG_KERNEL_GRAY_ALPHA8: \
		fnprefix##_png_gray_alpha8(call->dst32, call->row, call->width); \
		return TRUE; \
	case DTK_PNG_KERNEL_GRAY8: \
		fnprefix##_png_gray8(call->dst32, call->row, call->width); \
		return TRUE; \
	case DTK_PNG_KERNEL_UNPREMULTIPLY_RGBA8: \
		fnprefix##_png_unpremultiply_rgba8(call->row, call->src32, call->width); \
		return TRUE; \
	default: \
		return FALSE; \
	}
#if DTK_HAVE_X86_64_SSE2
	if (impl == DTK_PNG_IMPL_X86_64_SSE2) { DTK_PNG_X86_RUN(dtk_x86_64_sse2) }
#endif
#if DTK_HAVE_X86_64_SSSE3
	if (impl == DTK_PNG_IMPL_X86_64_SSSE3) { DTK_PNG_X86_RUN(dtk_x86_64_ssse3) }
#endif
#if DTK_HAVE_X86_64_SSE41
	if (impl == DTK_PNG_IMPL_X86_64_SSE41) { DTK_PNG_X86_RUN(dtk_x86_64_sse41) }
#endif
#if DTK_HAVE_X86_64_AVX2
	if (impl == DTK_PNG_IMPL_X86_64_AVX2) { DTK_PNG_X86_RUN(dtk_x86_64_avx2) }
#endif
#if DTK_HAVE_X86_32_SIMD
	if (impl == DTK_PNG_IMPL_X86_32) { DTK_PNG_X86_RUN(dtk_x86_32) }
#endif
#if DTK_HAVE_X86_32_SSE
	if (impl == DTK_PNG_IMPL_X86_32_SSE) { DTK_PNG_X86_RUN(dtk_x86_32_sse) }
#endif
#if DTK_HAVE_X86_32_SSE2
	if (impl == DTK_PNG_IMPL_X86_32_SSE2) { DTK_PNG_X86_RUN(dtk_x86_32_sse2) }
#endif
#if DTK_HAVE_X86_32_SSSE3
	if (impl == DTK_PNG_IMPL_X86_32_SSSE3) { DTK_PNG_X86_RUN(dtk_x86_32_ssse3) }
#endif
#if DTK_HAVE_X86_32_SSE41
	if (impl == DTK_PNG_IMPL_X86_32_SSE41) { DTK_PNG_X86_RUN(dtk_x86_32_sse41) }
#endif
#if DTK_HAVE_X86_32_AVX2
	if (impl == DTK_PNG_IMPL_X86_32_AVX2) { DTK_PNG_X86_RUN(dtk_x86_32_avx2) }
#endif
#undef DTK_PNG_X86_RUN
#endif
	return FALSE;
}

DtkPngImpl dtk_png_selected_impl(DtkPngKernelId kernel)
{
	if (kernel < 0 || kernel >= DTK_PNG_KERNEL_COUNT)
		return DTK_PNG_IMPL_AUTO;
#if DTK_HAVE_IFUNC && (DTK_HAVE_NEON || DTK_HAVE_X86_64_SSE2 || DTK_HAVE_X86_32_IFUNC)
	return dtk_choose_png_impl(kernel);
#elif DTK_HAVE_NEON
	return dtk_arch_cpu_has_neon() ? DTK_PNG_IMPL_NEON : DTK_PNG_IMPL_SCALAR;
#elif DTK_HAVE_X86_64_SSE2
	return dtk_arch_cpu_has_sse2() ? DTK_PNG_IMPL_X86_64_SSE2 :
					 DTK_PNG_IMPL_SCALAR;
#elif DTK_HAVE_X86_32_SIMD
	return DTK_PNG_IMPL_X86_32;
#else
	return DTK_PNG_IMPL_SCALAR;
#endif
}

#if !DTK_HAVE_SVE2
int dtk_png_sve2_vector_bytes(void)
{
	return 0;
}
#endif
