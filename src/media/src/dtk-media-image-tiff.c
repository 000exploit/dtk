/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — optional TIFF image codec (libtiff, in-memory client).
 */
#include "dtk-media-private.h"
#include <dtk-media/dtk-media-image.h>

#include <tiffio.h>
#include <string.h>

typedef struct {
	const guint8 *data;
	gsize size;
	gsize pos;
} TiffMem;

static tmsize_t tiff_read(thandle_t handle, void *buf, tmsize_t size)
{
	TiffMem *mem = (TiffMem *)handle;
	if (!mem || size <= 0 || mem->pos >= mem->size)
		return 0;
	gsize avail = mem->size - mem->pos;
	gsize n = MIN((gsize)size, avail);
	memcpy(buf, mem->data + mem->pos, n);
	mem->pos += n;
	return (tmsize_t)n;
}

static tmsize_t tiff_write(thandle_t handle, void *buf, tmsize_t size)
{
	(void)handle;
	(void)buf;
	(void)size;
	return 0;
}

static toff_t tiff_seek(thandle_t handle, toff_t off, int whence)
{
	TiffMem *mem = (TiffMem *)handle;
	if (!mem)
		return (toff_t)-1;
	gint64 base = 0;
	if (whence == SEEK_SET)
		base = 0;
	else if (whence == SEEK_CUR)
		base = (gint64)mem->pos;
	else if (whence == SEEK_END)
		base = (gint64)mem->size;
	else
		return (toff_t)-1;
	gint64 next = base + (gint64)off;
	if (next < 0 || (guint64)next > mem->size)
		return (toff_t)-1;
	mem->pos = (gsize)next;
	return (toff_t)mem->pos;
}

static int tiff_close(thandle_t handle)
{
	(void)handle;
	return 0;
}

static toff_t tiff_size(thandle_t handle)
{
	TiffMem *mem = (TiffMem *)handle;
	return mem ? (toff_t)mem->size : 0;
}

static int tiff_map(thandle_t handle, void **base, toff_t *size)
{
	TiffMem *mem = (TiffMem *)handle;
	if (!mem)
		return 0;
	*base = (void *)mem->data;
	*size = (toff_t)mem->size;
	return 1;
}

static void tiff_unmap(thandle_t handle, void *base, toff_t size)
{
	(void)handle;
	(void)base;
	(void)size;
}

static gboolean tiff_can_decode(const guint8 *data, gsize size, gpointer user_data)
{
	(void)user_data;
	if (!data || size < 4)
		return FALSE;
	return (data[0] == 'I' && data[1] == 'I' && data[2] == 42 && data[3] == 0) ||
	       (data[0] == 'M' && data[1] == 'M' && data[2] == 0 && data[3] == 42) ||
	       (data[0] == 'I' && data[1] == 'I' && data[2] == 43 && data[3] == 0) ||
	       (data[0] == 'M' && data[1] == 'M' && data[2] == 0 && data[3] == 43);
}

static DtkMediaImage *tiff_decode(const guint8 *data, gsize size, GError **error,
                                  gpointer user_data)
{
	(void)user_data;
	if (!data || size < 8) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid TIFF data");
		return NULL;
	}
	TiffMem mem = { data, size, 0 };
	TIFF *tif = TIFFClientOpen("dtk-memory", "r", (thandle_t)&mem,
	                           tiff_read, tiff_write, tiff_seek, tiff_close,
	                           tiff_size, tiff_map, tiff_unmap);
	if (!tif) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid or unsupported TIFF image");
		return NULL;
	}
	uint32_t width = 0, height = 0;
	gsize stride = 0, total = 0;
	if (!TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &width) ||
	    !TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &height) ||
	    !dtk_media_image_dimensions_valid(width, height, &stride, &total)) {
		TIFFClose(tif);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid or oversized TIFF dimensions");
		return NULL;
	}
	gsize count = (gsize)width * (gsize)height;
	uint32_t *raster = g_try_malloc(count * sizeof(uint32_t));
	if (!raster) {
		TIFFClose(tif);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to allocate TIFF raster");
		return NULL;
	}
	if (!TIFFReadRGBAImageOriented(tif, width, height, raster,
	                               ORIENTATION_TOPLEFT, 0)) {
		g_free(raster);
		TIFFClose(tif);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Failed to decode TIFF image");
		return NULL;
	}
	TIFFClose(tif);
	guint8 *pixels = g_try_malloc(total);
	if (!pixels) {
		g_free(raster);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to allocate TIFF image buffer");
		return NULL;
	}
	for (gsize i = 0; i < count; i++) {
		uint32_t p = raster[i];
		pixels[i * 4 + 0] = (guint8)TIFFGetR(p);
		pixels[i * 4 + 1] = (guint8)TIFFGetG(p);
		pixels[i * 4 + 2] = (guint8)TIFFGetB(p);
		pixels[i * 4 + 3] = (guint8)TIFFGetA(p);
	}
	g_free(raster);
	DtkMediaImage *image = dtk_media_image_new_take(width, height,
	                                                DTK_MEDIA_IMAGE_FORMAT_RGBA8,
	                                                pixels, total);
	if (!image) {
		g_free(pixels);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to create TIFF image");
	}
	return image;
}

static const DtkMediaImageCodec tiff_codec = {
	.name = "tiff",
	.backend = "libtiff",
	.mime_type = "image/tiff",
	.extensions = "tif;tiff",
	.priority = 60,
	.can_decode = tiff_can_decode,
	.decode = tiff_decode,
	.user_data = NULL,
};

const DtkMediaImageCodec *dtk_media_image_tiff_codec(void)
{
	return &tiff_codec;
}
