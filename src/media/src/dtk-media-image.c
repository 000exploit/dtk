/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — refcounted image buffer, codec registry and stb_image codecs.
 */
#include "dtk-media-private.h"
#include <dtk-media/dtk-media-image.h>

#define STBI_NO_STDIO
#include "../third_party/stb_image.h"

#include <limits.h>
#include <pthread.h>
#include <string.h>

/* --- DtkMediaImage ------------------------------------------------------- */

gboolean dtk_media_image_dimensions_valid(guint width, guint height,
                                          gsize *stride_out, gsize *size_out)
{
	if (width == 0 || height == 0 ||
	    width > DTK_MEDIA_IMAGE_MAX_DIMENSION ||
	    height > DTK_MEDIA_IMAGE_MAX_DIMENSION)
		return FALSE;
	if ((guint64)width * (guint64)height > DTK_MEDIA_IMAGE_MAX_PIXELS)
		return FALSE;
	if ((gsize)width > G_MAXUINT / 4)
		return FALSE;
	gsize stride = (gsize)width * 4;
	if (stride > G_MAXSIZE / height)
		return FALSE;
	gsize total = stride * height;
	if (total > DTK_MEDIA_IMAGE_MAX_BYTES || total > (gsize)G_MAXINT32)
		return FALSE;
	if (stride_out)
		*stride_out = stride;
	if (size_out)
		*size_out = total;
	return TRUE;
}

static gboolean image_size_valid(guint width, guint height,
                                 DtkMediaImageFormat format,
                                 gsize *stride_out, gsize *size_out)
{
	guint bpp = dtk_media_image_format_get_bytes_per_pixel(format);
	if (bpp == 0 || width == 0 || height == 0)
		return FALSE;
	gsize stride = (gsize)width * bpp;
	if (stride > G_MAXUINT)
		return FALSE;
	if (stride > G_MAXSIZE / height)
		return FALSE;
	if (stride_out)
		*stride_out = stride;
	if (size_out)
		*size_out = stride * height;
	return TRUE;
}

/**
 * dtk_media_image_format_get_bytes_per_pixel:
 * @format: a #DtkMediaImageFormat
 *
 * Returns: bytes per pixel (4 for RGBA8, 3 for RGB8), or 0 if invalid
 *
 * Since: 0.1
 */
guint dtk_media_image_format_get_bytes_per_pixel(DtkMediaImageFormat format)
{
	switch (format) {
	case DTK_MEDIA_IMAGE_FORMAT_RGBA8:
		return 4;
	case DTK_MEDIA_IMAGE_FORMAT_RGB8:
		return 3;
	default:
		return 0;
	}
}

/**
 * dtk_media_image_new:
 * @width: image width in pixels
 * @height: image height in pixels
 * @format: pixel format
 *
 * Allocates a zero-filled image with tightly packed rows.
 *
 * Returns: (transfer full) (nullable): a new #DtkMediaImage, or %NULL if the
 *   dimensions overflow or are zero
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_new(guint width, guint height, DtkMediaImageFormat format)
{
	gsize stride = 0, size = 0;
	if (!image_size_valid(width, height, format, &stride, &size))
		return NULL;
	guint8 *pixels = g_try_malloc0(size);
	if (!pixels)
		return NULL;
	return dtk_media_image_new_take(width, height, format, pixels, size);
}

/**
 * dtk_media_image_new_take:
 * @width: image width in pixels
 * @height: image height in pixels
 * @format: pixel format
 * @pixels: (array length=pixels_size) (transfer full): pixel buffer allocated
 *   with g_malloc()
 * @pixels_size: size of @pixels in bytes
 *
 * Takes ownership of an existing tightly packed pixel buffer. On success the
 * image owns @pixels; on failure @pixels is not consumed and %NULL is
 * returned.
 *
 * Returns: (transfer full) (nullable): a new #DtkMediaImage, or %NULL if the
 *   dimensions/layout are invalid
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_new_take(guint width, guint height,
                                        DtkMediaImageFormat format,
                                        guint8 *pixels, gsize pixels_size)
{
	gsize stride = 0, needed = 0;
	if (!pixels || !image_size_valid(width, height, format, &stride, &needed))
		return NULL;
	if (pixels_size != needed)
		return NULL;
	DtkMediaImage *image = g_new0(DtkMediaImage, 1);
	image->ref_count = 1;
	image->width = width;
	image->height = height;
	image->stride = (guint)stride;
	image->format = format;
	image->pixels = pixels;
	image->pixels_size = pixels_size;
	return image;
}

/**
 * dtk_media_image_new_copy:
 * @width: image width in pixels
 * @height: image height in pixels
 * @format: pixel format
 * @pixels: pixel data
 * @pixels_size: size of @pixels in bytes
 *
 * Creates an image by copying tightly packed pixel data.
 *
 * Returns: (transfer full) (nullable): a new #DtkMediaImage, or %NULL
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_new_copy(guint width, guint height,
                                        DtkMediaImageFormat format,
                                        const guint8 *pixels, gsize pixels_size)
{
	gsize stride = 0, needed = 0;
	if (!pixels || !image_size_valid(width, height, format, &stride, &needed) ||
	    pixels_size != needed)
		return NULL;
	guint8 *copy = g_try_malloc(needed);
	if (!copy)
		return NULL;
	memcpy(copy, pixels, needed);
	DtkMediaImage *image = dtk_media_image_new_take(width, height, format, copy, needed);
	if (!image)
		g_free(copy);
	return image;
}

/**
 * dtk_media_image_ref:
 * @image: a #DtkMediaImage
 *
 * Increments the reference count of @image.
 *
 * Returns: (transfer full): @image
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_ref(DtkMediaImage *image)
{
	g_return_val_if_fail(image != NULL, NULL);
	g_atomic_int_inc(&image->ref_count);
	return image;
}

/**
 * dtk_media_image_unref:
 * @image: (nullable): a #DtkMediaImage
 *
 * Decrements the reference count of @image and frees it when it reaches zero.
 *
 * Since: 0.1
 */
void dtk_media_image_unref(DtkMediaImage *image)
{
	if (!image)
		return;
	if (g_atomic_int_dec_and_test(&image->ref_count)) {
		g_free(image->pixels);
		g_free(image);
	}
}

/**
 * dtk_media_image_steal_pixels:
 * @image: a #DtkMediaImage
 * @pixels_size: (out) (optional): size of the returned buffer
 *
 * Detaches the pixel buffer from @image. The image is left with no pixels and
 * should only be unreffed afterwards. The caller owns the returned buffer and
 * must free it with g_free().
 *
 * Returns: (transfer full) (nullable): pixel buffer, or %NULL if already detached
 *
 * Since: 0.1
 */
guint8 *dtk_media_image_steal_pixels(DtkMediaImage *image, gsize *pixels_size)
{
	g_return_val_if_fail(image != NULL, NULL);
	guint8 *pixels = image->pixels;
	if (pixels_size)
		*pixels_size = image->pixels_size;
	image->pixels = NULL;
	image->pixels_size = 0;
	return pixels;
}

/**
 * dtk_media_image_get_width:
 * @image: a #DtkMediaImage
 *
 * Returns: image width in pixels
 *
 * Since: 0.1
 */
guint dtk_media_image_get_width(const DtkMediaImage *image)
{
	g_return_val_if_fail(image != NULL, 0);
	return image->width;
}

/**
 * dtk_media_image_get_height:
 * @image: a #DtkMediaImage
 *
 * Returns: image height in pixels
 *
 * Since: 0.1
 */
guint dtk_media_image_get_height(const DtkMediaImage *image)
{
	g_return_val_if_fail(image != NULL, 0);
	return image->height;
}

/**
 * dtk_media_image_get_stride:
 * @image: a #DtkMediaImage
 *
 * Returns: row stride in bytes
 *
 * Since: 0.1
 */
guint dtk_media_image_get_stride(const DtkMediaImage *image)
{
	g_return_val_if_fail(image != NULL, 0);
	return image->stride;
}

/**
 * dtk_media_image_get_format:
 * @image: a #DtkMediaImage
 *
 * Returns: pixel format
 *
 * Since: 0.1
 */
DtkMediaImageFormat dtk_media_image_get_format(const DtkMediaImage *image)
{
	g_return_val_if_fail(image != NULL, DTK_MEDIA_IMAGE_FORMAT_RGBA8);
	return image->format;
}

/**
 * dtk_media_image_get_pixels:
 * @image: a #DtkMediaImage
 * @pixels_size: (out) (optional): location for the pixel buffer size in bytes
 *
 * Returns: (transfer none) (nullable) (array length=pixels_size): pixel buffer
 *
 * Since: 0.1
 */
const guint8 *dtk_media_image_get_pixels(const DtkMediaImage *image, gsize *pixels_size)
{
	g_return_val_if_fail(image != NULL, NULL);
	if (pixels_size)
		*pixels_size = image->pixels_size;
	return image->pixels;
}

/* --- codec registry ------------------------------------------------------ */

typedef struct {
	DtkMediaImageCodec pub;
	gchar *name;
	gchar *backend;
	gchar *mime_type;
	gchar *extensions;
} CodecEntry;

static pthread_mutex_t registry_mutex = PTHREAD_MUTEX_INITIALIZER;
static GPtrArray *codecs;
static gboolean builtins_registered;

static void codec_entry_free(gpointer data)
{
	CodecEntry *entry = data;
	if (!entry)
		return;
	g_free(entry->name);
	g_free(entry->backend);
	g_free(entry->mime_type);
	g_free(entry->extensions);
	g_free(entry);
}

static CodecEntry *find_entry_locked(const gchar *name)
{
	if (!codecs || !name)
		return NULL;
	for (guint i = 0; i < codecs->len; i++) {
		CodecEntry *entry = g_ptr_array_index(codecs, i);
		if (strcmp(entry->name, name) == 0)
			return entry;
	}
	return NULL;
}

static gboolean add_codec_locked(const DtkMediaImageCodec *codec, GError **error)
{
	if (!codec || !codec->name || !*codec->name || !codec->decode) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Image codec requires a name and decode callback");
		return FALSE;
	}
	CodecEntry *entry = find_entry_locked(codec->name);
	if (entry) {
		/* Replace in place so previously returned pointers stay valid. */
		g_free(entry->mime_type);
		g_free(entry->extensions);
		g_free(entry->backend);
		entry->backend = g_strdup(codec->backend ? codec->backend : "external");
		entry->mime_type = g_strdup(codec->mime_type ? codec->mime_type
		                                             : "application/octet-stream");
		entry->extensions = g_strdup(codec->extensions ? codec->extensions : "");
		entry->pub.backend = entry->backend;
		entry->pub.mime_type = entry->mime_type;
		entry->pub.extensions = entry->extensions;
		entry->pub.priority = codec->priority;
		entry->pub.can_decode = codec->can_decode;
		entry->pub.decode = codec->decode;
		entry->pub.user_data = codec->user_data;
		return TRUE;
	}
	entry = g_new0(CodecEntry, 1);
	entry->name = g_strdup(codec->name);
	entry->backend = g_strdup(codec->backend ? codec->backend : "external");
	entry->mime_type = g_strdup(codec->mime_type ? codec->mime_type
	                                             : "application/octet-stream");
	entry->extensions = g_strdup(codec->extensions ? codec->extensions : "");
	entry->pub.name = entry->name;
	entry->pub.backend = entry->backend;
	entry->pub.mime_type = entry->mime_type;
	entry->pub.extensions = entry->extensions;
	entry->pub.priority = codec->priority;
	entry->pub.can_decode = codec->can_decode;
	entry->pub.decode = codec->decode;
	entry->pub.user_data = codec->user_data;
	g_ptr_array_add(codecs, entry);
	return TRUE;
}

static DtkMediaImage *stb_decode(const guint8 *data, gsize size, GError **error, gpointer user_data);
static gboolean stb_can_decode(const guint8 *data, gsize size, gpointer user_data);

static const DtkMediaImageCodec stb_builtin_codecs[] = {
#ifndef DTK_MEDIA_HAVE_JPEG
	{ "jpeg", "stb_image", "image/jpeg", "jpg;jpeg", 50, stb_can_decode, stb_decode, (gpointer)"jpeg" },
#endif
	{ "bmp", "stb_image", "image/bmp", "bmp", 50, stb_can_decode, stb_decode, (gpointer)"bmp" },
	{ "gif", "stb_image", "image/gif", "gif", 50, stb_can_decode, stb_decode, (gpointer)"gif" },
	{ "pnm", "stb_image", "image/x-portable-anymap", "pnm;ppm;pgm;pbm", 50, stb_can_decode, stb_decode, (gpointer)"pnm" },
	{ "psd", "stb_image", "image/vnd.adobe.photoshop", "psd", 40, stb_can_decode, stb_decode, (gpointer)"psd" },
	{ "hdr", "stb_image", "image/vnd.radiance", "hdr", 40, stb_can_decode, stb_decode, (gpointer)"hdr" },
	{ "pic", "stb_image", "image/x-pic", "pic", 40, stb_can_decode, stb_decode, (gpointer)"pic" },
	{ "tga", "stb_image", "image/x-tga", "tga", 1, stb_can_decode, stb_decode, (gpointer)"tga" },
};

static void ensure_registry_locked(void)
{
	if (!codecs)
		codecs = g_ptr_array_new_with_free_func(codec_entry_free);
	if (builtins_registered)
		return;
	builtins_registered = TRUE;
	for (gsize i = 0; i < G_N_ELEMENTS(stb_builtin_codecs); i++)
		add_codec_locked(&stb_builtin_codecs[i], NULL);
#ifdef DTK_MEDIA_HAVE_JPEG
	add_codec_locked(dtk_media_image_jpeg_codec(), NULL);
#endif
#ifdef DTK_MEDIA_HAVE_WEBP
	add_codec_locked(dtk_media_image_webp_codec(), NULL);
#endif
#ifdef DTK_MEDIA_HAVE_TIFF
	add_codec_locked(dtk_media_image_tiff_codec(), NULL);
#endif
}

static gboolean stb_magic_match(const gchar *name, const guint8 *data, gsize size)
{
	if (!data)
		return FALSE;
	if (strcmp(name, "jpeg") == 0)
		return size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF;
	if (strcmp(name, "png") == 0) {
		static const guint8 sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
		return size >= 8 && memcmp(data, sig, 8) == 0;
	}
	if (strcmp(name, "bmp") == 0)
		return size >= 2 && data[0] == 'B' && data[1] == 'M';
	if (strcmp(name, "gif") == 0)
		return size >= 6 && (memcmp(data, "GIF87a", 6) == 0 ||
		                     memcmp(data, "GIF89a", 6) == 0);
	if (strcmp(name, "pnm") == 0)
		return size >= 3 && data[0] == 'P' && data[1] >= '1' && data[1] <= '7' &&
		       (data[2] == ' ' || data[2] == '\t' || data[2] == '\n' ||
		        data[2] == '\r' || data[2] == '#');
	if (strcmp(name, "psd") == 0)
		return size >= 4 && memcmp(data, "8BPS", 4) == 0;
	if (strcmp(name, "hdr") == 0)
		return size >= 10 && (memcmp(data, "#?RADIANCE", 10) == 0 ||
		                      (size >= 6 && memcmp(data, "#?RGBE", 6) == 0));
	if (strcmp(name, "pic") == 0) {
		static const guint8 sig[4] = { 0x53, 0x80, 0xF6, 0x34 };
		return size >= 92 && memcmp(data, sig, 4) == 0 &&
		       memcmp(data + 88, "PICT", 4) == 0;
	}
	if (strcmp(name, "tga") == 0) {
		if (size < 18)
			return FALSE;
		guint8 image_type = data[2];
		if (image_type != 1 && image_type != 2 && image_type != 3 &&
		    image_type != 9 && image_type != 10 && image_type != 11)
			return FALSE;
		if (data[1] > 1)
			return FALSE;
		guint16 w = (guint16)(data[12] | (data[13] << 8));
		guint16 h = (guint16)(data[14] | (data[15] << 8));
		guint8 bpp = data[16];
		if (w == 0 || h == 0)
			return FALSE;
		if (bpp != 8 && bpp != 15 && bpp != 16 && bpp != 24 && bpp != 32)
			return FALSE;
		/* Reject random data that merely matches the weak header. */
		return data[0] < 64;
	}
	return FALSE;
}

static gboolean stb_can_decode(const guint8 *data, gsize size, gpointer user_data)
{
	return stb_magic_match((const gchar *)user_data, data, size);
}

static DtkMediaImage *stb_decode(const guint8 *data, gsize size, GError **error,
                                 gpointer user_data)
{
	const gchar *name = user_data ? user_data : "image";
	if (!data || size == 0 || size > (gsize)G_MAXINT32) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Invalid %s image data", name);
		return NULL;
	}
	/* Probe dimensions/header first and enforce conservative wrapper limits
	 * before stb_image allocates any decode buffers. stbi_info itself may
	 * allocate small header structures (GIF), so give it a small budget. */
	dtk_media_stb_set_budget(4u * 1024u * 1024u);
	int probe_w = 0, probe_h = 0, probe_comp = 0;
	int probe_ok = stbi_info_from_memory(data, (int)size, &probe_w, &probe_h,
	                                     &probe_comp);
	dtk_media_stb_set_budget(0);
	if (!probe_ok || probe_w <= 0 || probe_h <= 0) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Invalid or truncated %s image header", name);
		return NULL;
	}
	gsize probe_stride = 0, probe_size = 0;
	if (!dtk_media_image_dimensions_valid((guint)probe_w, (guint)probe_h,
	                                      &probe_stride, &probe_size)) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "%s image dimensions exceed safe limits", name);
		return NULL;
	}
	/* Bound total allocations inside the fallback decoder for this call. */
	gsize budget = probe_size > G_MAXSIZE / 3 ? G_MAXSIZE : probe_size * 3 + 16u * 1024u * 1024u;
	dtk_media_stb_set_budget(budget);
	int w = 0, h = 0, comp = 0;
	unsigned char *pixels = stbi_load_from_memory(data, (int)size, &w, &h, &comp, 4);
	dtk_media_stb_set_budget(0);
	if (!pixels) {
		const gchar *reason = stbi_failure_reason();
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Failed to decode %s image: %s", name,
		            reason ? reason : "unknown error");
		return NULL;
	}
	gsize stride = 0, size_bytes = 0;
	if (w != probe_w || h != probe_h ||
	    !dtk_media_image_dimensions_valid((guint)w, (guint)h, &stride, &size_bytes)) {
		g_free(pixels);
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Invalid %s image dimensions", name);
		return NULL;
	}
	DtkMediaImage *image = dtk_media_image_new_take((guint)w, (guint)h,
	                                                DTK_MEDIA_IMAGE_FORMAT_RGBA8,
	                                                pixels, size_bytes);
	if (!image) {
		g_free(pixels);
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Failed to allocate %s image", name);
	}
	return image;
}

/* --- public registry API ------------------------------------------------- */

/**
 * dtk_media_image_codec_register:
 * @codec: codec descriptor to register
 * @error: (nullable): return location for a #GError
 *
 * Registers a decoder. The descriptor is copied (name/MIME/extensions are
 * duplicated); a codec with the same @codec->name is replaced. Registration
 * is intended at startup/setup time and must not race with concurrent
 * decoding. This is the hook DTK core uses to register its built-in PNG codec
 * so that media/image consumers probe and decode it without dtk-media
 * depending on core internals.
 *
 * Returns: %TRUE on success
 *
 * Since: 0.1
 */
gboolean dtk_media_image_codec_register(const DtkMediaImageCodec *codec, GError **error)
{
	pthread_mutex_lock(&registry_mutex);
	ensure_registry_locked();
	gboolean ok = add_codec_locked(codec, error);
	pthread_mutex_unlock(&registry_mutex);
	return ok;
}

/**
 * dtk_media_image_codec_unregister:
 * @name: codec name
 *
 * Removes a registered codec by name. Returns %TRUE if a codec was removed.
 *
 * Since: 0.1
 */
gboolean dtk_media_image_codec_unregister(const gchar *name)
{
	if (!name)
		return FALSE;
	pthread_mutex_lock(&registry_mutex);
	ensure_registry_locked();
	gboolean removed = FALSE;
	for (guint i = 0; i < codecs->len; i++) {
		CodecEntry *entry = g_ptr_array_index(codecs, i);
		if (strcmp(entry->name, name) == 0) {
			g_ptr_array_remove_index(codecs, i);
			removed = TRUE;
			break;
		}
	}
	pthread_mutex_unlock(&registry_mutex);
	return removed;
}

/**
 * dtk_media_image_get_codec_count:
 *
 * Returns the number of registered codecs.
 *
 * Returns: codec count
 *
 * Since: 0.1
 */
guint dtk_media_image_get_codec_count(void)
{
	pthread_mutex_lock(&registry_mutex);
	ensure_registry_locked();
	guint n = codecs->len;
	pthread_mutex_unlock(&registry_mutex);
	return n;
}

/**
 * dtk_media_image_get_codec:
 * @index: codec index in [0, count)
 *
 * Returns a registered codec descriptor for enumeration. The returned pointer
 * is owned by the registry and remains valid until the codec is unregistered.
 *
 * Returns: (transfer none) (nullable): codec descriptor
 *
 * Since: 0.1
 */
const DtkMediaImageCodec *dtk_media_image_get_codec(guint index)
{
	pthread_mutex_lock(&registry_mutex);
	ensure_registry_locked();
	const DtkMediaImageCodec *pub = NULL;
	if (index < codecs->len) {
		CodecEntry *entry = g_ptr_array_index(codecs, index);
		pub = &entry->pub;
	}
	pthread_mutex_unlock(&registry_mutex);
	return pub;
}

/**
 * dtk_media_image_find_codec:
 * @name: codec name
 *
 * Finds a registered codec by name.
 *
 * Returns: (transfer none) (nullable): codec descriptor
 *
 * Since: 0.1
 */
const DtkMediaImageCodec *dtk_media_image_find_codec(const gchar *name)
{
	if (!name)
		return NULL;
	pthread_mutex_lock(&registry_mutex);
	ensure_registry_locked();
	CodecEntry *entry = find_entry_locked(name);
	const DtkMediaImageCodec *pub = entry ? &entry->pub : NULL;
	pthread_mutex_unlock(&registry_mutex);
	return pub;
}

/**
 * dtk_media_image_probe:
 * @data: (array length=size): encoded image bytes
 * @size: size of @data in bytes
 *
 * Content-sniffs the encoded bytes and returns the name of the registered
 * codec that claims the format (highest priority match). No decoding is
 * performed.
 *
 * Returns: (transfer none) (nullable): codec name, or %NULL if unrecognized
 *
 * Since: 0.1
 */
const gchar *dtk_media_image_probe(const guint8 *data, gsize size)
{
	if (!data || size == 0)
		return NULL;
	pthread_mutex_lock(&registry_mutex);
	ensure_registry_locked();
	const gchar *best = NULL;
	gint best_priority = G_MININT;
	for (guint i = 0; i < codecs->len; i++) {
		CodecEntry *entry = g_ptr_array_index(codecs, i);
		if (!entry->pub.can_decode)
			continue;
		if (entry->pub.priority <= best_priority && best != NULL)
			continue;
		if (entry->pub.can_decode(data, size, entry->pub.user_data)) {
			best = entry->pub.name;
			best_priority = entry->pub.priority;
		}
	}
	pthread_mutex_unlock(&registry_mutex);
	return best;
}

/**
 * dtk_media_image_decode:
 * @data: (array length=size): encoded image bytes
 * @size: size of @data in bytes
 * @error: (nullable): return location for a #GError
 *
 * Decodes an encoded image into a tightly packed RGBA8 #DtkMediaImage. Animated
 * formats decode their first frame. Unknown formats fail with
 * %DTK_MEDIA_ERROR_UNSUPPORTED; malformed/truncated data fails with
 * %DTK_MEDIA_ERROR_INVALID_DATA.
 *
 * Returns: (transfer full) (nullable): decoded image, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_decode(const guint8 *data, gsize size, GError **error)
{
	if (!data || size == 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Empty image data");
		return NULL;
	}
	const gchar *name = dtk_media_image_probe(data, size);
	if (name) {
		const DtkMediaImageCodec *codec = dtk_media_image_find_codec(name);
		if (!codec) {
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
			                    "No decoder registered for detected image format");
			return NULL;
		}
		return codec->decode(data, size, error, codec->user_data);
	}
	/* No probe matched: try only registered codecs without a probe hook. */
	guint count = dtk_media_image_get_codec_count();
	for (guint i = 0; i < count; i++) {
		const DtkMediaImageCodec *codec = dtk_media_image_get_codec(i);
		if (!codec || !codec->decode || codec->can_decode)
			continue;
		GError *local = NULL;
		DtkMediaImage *image = codec->decode(data, size, &local, codec->user_data);
		if (image) {
			if (local)
				g_error_free(local);
			return image;
		}
		if (local)
			g_error_free(local);
	}
	g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
	                    "Unrecognized or unsupported image format");
	return NULL;
}

/**
 * dtk_media_image_decode_file:
 * @file: a #GFile
 * @error: (nullable): return location for a #GError
 *
 * Loads and decodes an image from a local file.
 *
 * Returns: (transfer full) (nullable): decoded image, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_decode_file(GFile *file, GError **error)
{
	if (!G_IS_FILE(file)) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Not a GFile");
		return NULL;
	}
	gchar *contents = NULL;
	gsize len = 0;
	GError *io_error = NULL;
	if (!g_file_load_contents(file, NULL, &contents, &len, NULL, &io_error)) {
		gint code = DTK_MEDIA_ERROR_IO;
		if (io_error && g_error_matches(io_error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
			code = DTK_MEDIA_ERROR_NOT_FOUND;
		g_set_error(error, DTK_MEDIA_ERROR, code,
		            "Failed to read image file: %s",
		            io_error ? io_error->message : "unknown error");
		if (io_error)
			g_error_free(io_error);
		return NULL;
	}
	DtkMediaImage *image = dtk_media_image_decode((const guint8 *)contents, len, error);
	g_free(contents);
	return image;
}

/**
 * dtk_media_image_decode_path:
 * @path: (type filename): path to an image file
 * @error: (nullable): return location for a #GError
 *
 * Loads and decodes an image from a file path.
 *
 * Returns: (transfer full) (nullable): decoded image, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_decode_path(const gchar *path, GError **error)
{
	if (!path || !*path) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Path must not be empty");
		return NULL;
	}
	GFile *file = g_file_new_for_path(path);
	DtkMediaImage *image = dtk_media_image_decode_file(file, error);
	g_object_unref(file);
	return image;
}

/**
 * dtk_media_image_decode_bytes:
 * @bytes: encoded image bytes
 * @error: (nullable): return location for a #GError
 *
 * Convenience wrapper around dtk_media_image_decode() for #GBytes, useful for
 * decoding cover art returned by dtk_media_stream_get_cover().
 *
 * Returns: (transfer full) (nullable): decoded image, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaImage *dtk_media_image_decode_bytes(GBytes *bytes, GError **error)
{
	if (!bytes) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "No image bytes");
		return NULL;
	}
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	return dtk_media_image_decode(data, size, error);
}
