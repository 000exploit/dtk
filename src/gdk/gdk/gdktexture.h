/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK texture object. */
#ifndef __GDK_TEXTURE_H__
#define __GDK_TEXTURE_H__

#include <gio/gio.h>
#include <gdk/gdktypes.h>
#include <gdk/gdkenums.h>
#include <gdk/gdkpaintable.h>

/**
 * SECTION:gdktexture
 * @title: Textures
 * @short_description: Image data implementing GdkPaintable
 *
 * #GdkTexture wraps decoded image data in premultiplied ARGB8888 form and
 * implements #GdkPaintable. DTK can decode PNG images (non-interlaced, bit
 * depths 1/2/4/8, color types 0/2/3/4/6, tRNS) and raw memory buffers. The
 * internal pixel layout is reported as %GDK_MEMORY_B8G8R8A8_PREMULTIPLIED.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_TEXTURE:
 *
 * Gets the #GType of #GdkTexture.
 *
 * Since: 4.0
 */
#define GDK_TYPE_TEXTURE (gdk_texture_get_type())
/**
 * gdk_texture_get_type:
 *
 * Returns the #GType identifier for #GdkTexture.
 *
 * Returns: the #GType of #GdkTexture
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_texture_get_type(void);
/**
 * GdkTexture:
 *
 * Image data implementing #GdkPaintable.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkTexture, gdk_texture, GDK, TEXTURE, GObject)

/**
 * GDK_TEXTURE_ERROR:
 *
 * Error domain for #GdkTexture constructors.
 *
 * Since: 4.6
 */
#define GDK_TEXTURE_ERROR (gdk_texture_error_quark())
/**
 * gdk_texture_error_quark:
 *
 * Returns the #GQuark for the texture error domain.
 *
 * Returns: the error #GQuark
 *
 * Since: 4.6
 */
DTK_PUBLIC GQuark gdk_texture_error_quark(void);
/**
 * GdkTextureError:
 * @GDK_TEXTURE_ERROR_TOO_LARGE: image dimensions exceed the safe limit
 * @GDK_TEXTURE_ERROR_CORRUPT_IMAGE: image data is malformed or truncated
 * @GDK_TEXTURE_ERROR_UNSUPPORTED_CONTENT: image uses unsupported features
 * @GDK_TEXTURE_ERROR_UNSUPPORTED_FORMAT: image format is not supported
 *
 * Errors returned by #GdkTexture constructors.
 *
 * Since: 4.6
 */
typedef enum {
	GDK_TEXTURE_ERROR_TOO_LARGE,
	GDK_TEXTURE_ERROR_CORRUPT_IMAGE,
	GDK_TEXTURE_ERROR_UNSUPPORTED_CONTENT,
	GDK_TEXTURE_ERROR_UNSUPPORTED_FORMAT
} GdkTextureError;

/**
 * gdk_texture_new_from_bytes:
 * @bytes: the encoded image data
 * @error: (out) (nullable) return location for a #GError
 *
 * Decodes a PNG image from @bytes and creates a #GdkTexture.
 *
 * Returns: (transfer full) (nullable) a new #GdkTexture, or %NULL with
 * @error set
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkTexture *gdk_texture_new_from_bytes(GBytes *bytes, GError **error);
/**
 * gdk_texture_new_from_file:
 * @file: a #GFile
 * @error: (out) (nullable) return location for a #GError
 *
 * Loads and decodes a PNG image from @file.
 *
 * Returns: (transfer full) (nullable) a new #GdkTexture, or %NULL with
 * @error set
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkTexture *gdk_texture_new_from_file(GFile *file, GError **error);
/**
 * gdk_texture_new_from_filename:
 * @path: the file path
 * @error: (out) (nullable) return location for a #GError
 *
 * Loads and decodes a PNG image from @path.
 *
 * Returns: (transfer full) (nullable) a new #GdkTexture, or %NULL with
 * @error set
 *
 * Since: 4.6
 */
DTK_PUBLIC GdkTexture *gdk_texture_new_from_filename(const char *path, GError **error);
/**
 * gdk_memory_texture_new:
 * @width: the width in pixels, greater than 0
 * @height: the height in pixels, greater than 0
 * @format: the #GdkMemoryFormat of @bytes
 * @bytes: the pixel data
 * @stride: the number of bytes per row
 *
 * Creates a #GdkTexture from raw pixel data. The data is copied and converted
 * to DTK's internal premultiplied ARGB8888 representation.
 *
 * Returns: (transfer full) (nullable) a new #GdkTexture, or %NULL if the
 * parameters are invalid
 *
 * Since: 4.6
 */
DTK_PUBLIC GdkTexture *gdk_memory_texture_new(int width, int height, GdkMemoryFormat format,
					      GBytes *bytes, gsize stride);
/**
 * gdk_texture_new_from_data:
 * @width: the width in pixels, greater than 0
 * @height: the height in pixels, greater than 0
 * @stride: the number of bytes per row
 * @format: the #GdkMemoryFormat of @pixels
 * @pixels: (array length=stride) the pixel data
 *
 * Creates a #GdkTexture from raw pixel data (DTK convenience alias for
 * gdk_memory_texture_new()).
 *
 * Returns: (transfer full) (nullable) a new #GdkTexture
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkTexture *gdk_texture_new_from_data(int width, int height, int stride,
						 GdkMemoryFormat format,
						 const guint8 *pixels);
/**
 * gdk_texture_get_width:
 * @self: a #GdkTexture
 *
 * Returns the width of @self in pixels.
 *
 * Returns: the width
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_texture_get_width(GdkTexture *self);
/**
 * gdk_texture_get_height:
 * @self: a #GdkTexture
 *
 * Returns the height of @self in pixels.
 *
 * Returns: the height
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_texture_get_height(GdkTexture *self);
/**
 * gdk_texture_get_format:
 * @self: a #GdkTexture
 *
 * Returns the memory format of @self.
 *
 * DTK textures always report %GDK_MEMORY_B8G8R8A8_PREMULTIPLIED.
 *
 * Returns: the #GdkMemoryFormat
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkMemoryFormat gdk_texture_get_format(GdkTexture *self);
/**
 * gdk_texture_save_to_png:
 * @texture: a #GdkTexture
 * @filename: the filename to write to
 *
 * Saves @texture to @filename as a PNG image.
 *
 * Returns: %TRUE if the texture was saved, %FALSE otherwise
 *
 * Since: 4.6
 */
DTK_PUBLIC gboolean gdk_texture_save_to_png(GdkTexture *texture, const char *filename);
/**
 * gdk_texture_save_to_png_bytes:
 * @texture: a #GdkTexture
 *
 * Saves @texture to a PNG image in memory.
 *
 * Returns: (transfer full) (nullable): a #GBytes containing the PNG data,
 *   or %NULL on failure
 *
 * Since: 4.6
 */
DTK_PUBLIC GBytes *gdk_texture_save_to_png_bytes(GdkTexture *texture);

G_END_DECLS

#endif /* __GDK_TEXTURE_H__ */
