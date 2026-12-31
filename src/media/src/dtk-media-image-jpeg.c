/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — optional JPEG codec using the system libjpeg(-turbo).
 */
#include "dtk-media-private.h"
#include <dtk-media/dtk-media-image.h>

#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <jpeglib.h>

typedef struct {
	struct jpeg_error_mgr pub;
	jmp_buf jump;
	gchar message[JMSG_LENGTH_MAX];
} JpegError;

static void jpeg_silent_output(j_common_ptr cinfo)
{
	(void)cinfo;
}

static void jpeg_error_exit(j_common_ptr cinfo)
{
	JpegError *err = (JpegError *)cinfo->err;
	(*cinfo->err->format_message)(cinfo, err->message);
	longjmp(err->jump, 1);
}

static gboolean jpeg_can_decode(const guint8 *data, gsize size, gpointer user_data)
{
	(void)user_data;
	return data && size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF;
}

static DtkMediaImage *jpeg_decode(const guint8 *data, gsize size, GError **error,
                                  gpointer user_data)
{
	(void)user_data;
	if (!data || size < 4) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid JPEG data");
		return NULL;
	}
	struct jpeg_decompress_struct cinfo;
	JpegError jerr;
	guint8 *volatile pixels = NULL;
	gboolean volatile created = FALSE;
	memset(&cinfo, 0, sizeof(cinfo));
	memset(&jerr, 0, sizeof(jerr));
	cinfo.err = jpeg_std_error(&jerr.pub);
	jerr.pub.error_exit = jpeg_error_exit;
	jerr.pub.output_message = jpeg_silent_output;
	if (setjmp(jerr.jump)) {
		g_free(pixels);
		if (created)
			jpeg_destroy_decompress(&cinfo);
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "JPEG decode error: %s",
		            jerr.message[0] ? jerr.message : "corrupt JPEG data");
		return NULL;
	}
	jpeg_create_decompress(&cinfo);
	created = TRUE;
	jpeg_mem_src(&cinfo, data, (unsigned long)size);
	jpeg_read_header(&cinfo, TRUE);
	cinfo.out_color_space = JCS_RGB;
	jpeg_start_decompress(&cinfo);
	if (cinfo.output_components != 3 || cinfo.output_width == 0 ||
	    cinfo.output_height == 0) {
		jpeg_destroy_decompress(&cinfo);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Unsupported JPEG pixel layout");
		return NULL;
	}
	gsize stride = 0, total = 0;
	if (!dtk_media_image_dimensions_valid(cinfo.output_width, cinfo.output_height,
	                                      &stride, &total)) {
		jpeg_destroy_decompress(&cinfo);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "JPEG image dimensions exceed safe limits");
		return NULL;
	}
	pixels = g_try_malloc(total);
	if (!pixels) {
		jpeg_destroy_decompress(&cinfo);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to allocate JPEG image buffer");
		return NULL;
	}
	guint8 *row = g_malloc(cinfo.output_width * 3);
	while (cinfo.output_scanline < cinfo.output_height) {
		JSAMPROW row_ptr = row;
		if (jpeg_read_scanlines(&cinfo, &row_ptr, 1) != 1) {
			g_free(row);
			jpeg_destroy_decompress(&cinfo);
			g_free(pixels);
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
			                    "Truncated JPEG scan data");
			return NULL;
		}
		guint y = cinfo.output_scanline - 1;
		guint8 *dst = pixels + (gsize)y * stride;
		for (guint x = 0; x < cinfo.output_width; x++) {
			dst[x * 4 + 0] = row[x * 3 + 0];
			dst[x * 4 + 1] = row[x * 3 + 1];
			dst[x * 4 + 2] = row[x * 3 + 2];
			dst[x * 4 + 3] = 0xFF;
		}
	}
	g_free(row);
	jpeg_finish_decompress(&cinfo);
	guint width = cinfo.output_width;
	guint height = cinfo.output_height;
	jpeg_destroy_decompress(&cinfo);
	DtkMediaImage *image = dtk_media_image_new_take(width, height,
	                                                DTK_MEDIA_IMAGE_FORMAT_RGBA8,
	                                                pixels, total);
	if (!image) {
		g_free(pixels);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to create JPEG image");
	}
	return image;
}

static const DtkMediaImageCodec jpeg_codec = {
	.name = "jpeg",
	.backend = "libjpeg",
	.mime_type = "image/jpeg",
	.extensions = "jpg;jpeg",
	.priority = 100,
	.can_decode = jpeg_can_decode,
	.decode = jpeg_decode,
	.user_data = NULL,
};

const DtkMediaImageCodec *dtk_media_image_jpeg_codec(void)
{
	return &jpeg_codec;
}
