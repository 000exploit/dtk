/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — portable image decoding layer with a codec registry.
 *
 * The layer depends only on GLib/GIO. It ships decoders for extra formats
 * (JPEG, BMP, GIF first frame, PNM, TGA, PSD, HDR, PIC via stb_image, plus
 * optional WebP/TIFF when the corresponding libraries are found). Built-in
 * core formats such as PNG belong to DTK core; DTK core can later register
 * its own codec via dtk_media_image_codec_register() with a higher priority,
 * while the bundled stb_image codec provides a PNG compatibility fallback so
 * embedded cover art works in standalone builds.
 */
#ifndef __DTK_MEDIA_IMAGE_H__
#define __DTK_MEDIA_IMAGE_H__

#include <dtk-media/dtk-media-types.h>

G_BEGIN_DECLS

/**
 * SECTION:dtk-media-image
 * @title: DtkMediaImage
 * @short_description: Decoded image pixels and image codec registry
 *
 * #DtkMediaImage is a reference-counted RGBA8/RGB8 pixel buffer returned by
 * image decoders. Image decoding is memory-based (whole input bytes), which
 * keeps codec implementations portable and makes pathological/truncated
 * inputs easy to fuzz and bound. No GTK, GdkPixbuf, Cairo or Pango is used.
 */

/**
 * DtkMediaImageFormat:
 * @DTK_MEDIA_IMAGE_FORMAT_RGBA8: 4 bytes per pixel, R,G,B,A order
 * @DTK_MEDIA_IMAGE_FORMAT_RGB8: 3 bytes per pixel, R,G,B order
 *
 * Pixel layout of a #DtkMediaImage. Rows are tightly packed (stride equals
 * width multiplied by bytes per pixel) and alpha, when present, is straight
 * (non-premultiplied).
 */
typedef enum {
	DTK_MEDIA_IMAGE_FORMAT_RGBA8 = 0,
	DTK_MEDIA_IMAGE_FORMAT_RGB8 = 1,
} DtkMediaImageFormat;

typedef struct _DtkMediaImage DtkMediaImage;

/**
 * DtkMediaImage:
 * @ref_count: atomic reference count
 * @width: image width in pixels
 * @height: image height in pixels
 * @stride: bytes per row
 * @format: pixel format
 * @pixels: pixel buffer
 * @pixels_size: size of @pixels in bytes
 *
 * Reference-counted decoded image. Use dtk_media_image_ref() and
 * dtk_media_image_unref() to manage it. The struct is public so callers can
 * read pixels without copies, but fields must be treated as read-only.
 */
struct _DtkMediaImage {
	gint ref_count;
	guint width;
	guint height;
	guint stride;
	DtkMediaImageFormat format;
	guint8 *pixels;
	gsize pixels_size;
};

/**
 * DtkMediaImageCodec:
 * @name: unique short codec identifier ("jpeg", "bmp", "webp", ...)
 * @backend: implementation backend name ("stb_image", "libjpeg", "libwebp", ...)
 * @mime_type: MIME type of the format
 * @extensions: semicolon-separated file extensions without dots
 * @priority: larger values are preferred when several codecs match
 * @can_decode: (nullable): returns %TRUE if the bytes look like this format
 * @decode: (scope call): decodes the bytes; returns a new #DtkMediaImage
 * @user_data: (nullable): opaque pointer passed to callbacks
 *
 * Descriptor for an image decoder. Register a copy with
 * dtk_media_image_codec_register(); the strings are copied, @user_data is
 * borrowed and must outlive the registration.
 */
typedef struct _DtkMediaImageCodec {
	const gchar *name;
	const gchar *backend;
	const gchar *mime_type;
	const gchar *extensions;
	gint priority;
	gboolean (*can_decode)(const guint8 *data, gsize size, gpointer user_data);
	DtkMediaImage *(*decode)(const guint8 *data, gsize size, GError **error, gpointer user_data);
	gpointer user_data;
} DtkMediaImageCodec;

/**
 * dtk_media_image_format_get_bytes_per_pixel:
 * @format: a #DtkMediaImageFormat
 *
 * Returns: bytes per pixel (4 for RGBA8, 3 for RGB8), or 0 if invalid
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_image_format_get_bytes_per_pixel(DtkMediaImageFormat format);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_new(guint width, guint height,
                                               DtkMediaImageFormat format);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_new_take(guint width, guint height,
                                                    DtkMediaImageFormat format,
                                                    guint8 *pixels,
                                                    gsize pixels_size);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_new_copy(guint width, guint height,
                                                    DtkMediaImageFormat format,
                                                    const guint8 *pixels,
                                                    gsize pixels_size);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_ref(DtkMediaImage *image);

/**
 * dtk_media_image_unref:
 * @image: (nullable): a #DtkMediaImage
 *
 * Decrements the reference count of @image and frees it when it reaches zero.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_media_image_unref(DtkMediaImage *image);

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
DTK_MEDIA_API guint8 *dtk_media_image_steal_pixels(DtkMediaImage *image,
                                                 gsize *pixels_size);

/**
 * dtk_media_image_get_width:
 * @image: a #DtkMediaImage
 *
 * Returns: image width in pixels
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_image_get_width(const DtkMediaImage *image);

/**
 * dtk_media_image_get_height:
 * @image: a #DtkMediaImage
 *
 * Returns: image height in pixels
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_image_get_height(const DtkMediaImage *image);

/**
 * dtk_media_image_get_stride:
 * @image: a #DtkMediaImage
 *
 * Returns: row stride in bytes
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_image_get_stride(const DtkMediaImage *image);

/**
 * dtk_media_image_get_format:
 * @image: a #DtkMediaImage
 *
 * Returns: pixel format
 *
 * Since: 0.1
 */
DTK_MEDIA_API DtkMediaImageFormat dtk_media_image_get_format(const DtkMediaImage *image);

/**
 * dtk_media_image_get_pixels:
 * @image: a #DtkMediaImage
 * @pixels_size: (out) (optional): location for the pixel buffer size in bytes
 *
 * Returns: (transfer none) (nullable) (array length=pixels_size): pixel buffer
 *
 * Since: 0.1
 */
DTK_MEDIA_API const guint8 *dtk_media_image_get_pixels(const DtkMediaImage *image,
                                                     gsize *pixels_size);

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
DTK_MEDIA_API gboolean dtk_media_image_codec_register(const DtkMediaImageCodec *codec,
                                                    GError **error);

/**
 * dtk_media_image_codec_unregister:
 * @name: codec name
 *
 * Removes a registered codec by name. Returns %TRUE if a codec was removed.
 *
 * Since: 0.1
 */
DTK_MEDIA_API gboolean dtk_media_image_codec_unregister(const gchar *name);

/**
 * dtk_media_image_get_codec_count:
 *
 * Returns the number of registered codecs.
 *
 * Returns: codec count
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_image_get_codec_count(void);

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
DTK_MEDIA_API const DtkMediaImageCodec *dtk_media_image_get_codec(guint index);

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
DTK_MEDIA_API const DtkMediaImageCodec *dtk_media_image_find_codec(const gchar *name);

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
DTK_MEDIA_API const gchar *dtk_media_image_probe(const guint8 *data, gsize size);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_decode(const guint8 *data, gsize size,
                                                  GError **error);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_decode_file(GFile *file, GError **error);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_decode_path(const gchar *path, GError **error);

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
DTK_MEDIA_API DtkMediaImage *dtk_media_image_decode_bytes(GBytes *bytes, GError **error);

G_END_DECLS

#endif /* __DTK_MEDIA_IMAGE_H__ */
