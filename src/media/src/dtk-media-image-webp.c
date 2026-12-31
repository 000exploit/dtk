/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — optional WebP image codec (libwebp).
 */
#include "dtk-media-private.h"
#include <dtk-media/dtk-media-image.h>

#include <webp/decode.h>
#include <string.h>

static gboolean webp_can_decode(const guint8 *data, gsize size, gpointer user_data)
{
	(void)user_data;
	return data && size >= 12 && memcmp(data, "RIFF", 4) == 0 &&
	       memcmp(data + 8, "WEBP", 4) == 0;
}

static DtkMediaImage *webp_decode(const guint8 *data, gsize size, GError **error,
                                  gpointer user_data)
{
	(void)user_data;
	if (!data || size == 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Empty WebP data");
		return NULL;
	}
	WebPBitstreamFeatures features;
	if (WebPGetFeatures(data, size, &features) != VP8_STATUS_OK ||
	    features.width <= 0 || features.height <= 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid or corrupt WebP image");
		return NULL;
	}
	gsize stride = 0, total = 0;
	if (!dtk_media_image_dimensions_valid((guint)features.width,
	                                      (guint)features.height, &stride, &total)) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "WebP image dimensions exceed safe limits");
		return NULL;
	}
	guint8 *pixels = g_try_malloc(total);
	if (!pixels) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to allocate WebP image buffer");
		return NULL;
	}
	if (!WebPDecodeRGBAInto(data, size, pixels, total, (int)stride)) {
		g_free(pixels);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Failed to decode WebP image");
		return NULL;
	}
	DtkMediaImage *image = dtk_media_image_new_take((guint)features.width,
	                                                (guint)features.height,
	                                                DTK_MEDIA_IMAGE_FORMAT_RGBA8,
	                                                pixels, total);
	if (!image) {
		g_free(pixels);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to create WebP image");
	}
	return image;
}

static const DtkMediaImageCodec webp_codec = {
	.name = "webp",
	.backend = "libwebp",
	.mime_type = "image/webp",
	.extensions = "webp",
	.priority = 60,
	.can_decode = webp_can_decode,
	.decode = webp_decode,
	.user_data = NULL,
};

const DtkMediaImageCodec *dtk_media_image_webp_codec(void)
{
	return &webp_codec;
}
