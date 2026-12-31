/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GdkTexture implementation.
 *
 * Textures are immutable and store a premultiplied ARGB8888 DtkPaintSurface.
 * Loading supports PNG (through the paint layer decoder) and raw memory
 * buffers in the GdkMemoryFormat subset declared in gdkenums.h.
 */
#include "gdk-private.h"
#include "dtk-profiler.h"

#include <gtk/gtksnapshot.h>

#include <string.h>

DTK_PROFILER_COUNTER_DECL(dtk_gdk_texture_uploads_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gdk_texture_bytes_counter);

static void profiler_texture_account(gsize bytes)
{
	(void)bytes;
	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	DTK_PROFILER_COUNTER_ENSURE(dtk_gdk_texture_uploads_counter, "GDK",
				    "texture_uploads", "cumulative texture uploads/decodes");
	DTK_PROFILER_COUNTER_ENSURE(dtk_gdk_texture_bytes_counter, "GDK",
				    "texture_bytes", "cumulative uploaded/decoded texture bytes");
	DTK_PROFILER_COUNTER_ADD(dtk_gdk_texture_uploads_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_gdk_texture_bytes_counter, (int64_t)bytes);
}

struct _GdkTexture {
	GObject parent_instance;
	DtkPaintSurface *surface; /* owned */
};

static void gdk_texture_paintable_init(GdkPaintableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GdkTexture, gdk_texture, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE,
					      gdk_texture_paintable_init))

GQuark gdk_texture_error_quark(void)
{
	return g_quark_from_static_string("gdk-texture-error-quark");
}

DtkPaintSurface *dtk_texture_get_surface(GdkTexture *self)
{
	g_return_val_if_fail(GDK_IS_TEXTURE(self), NULL);
	return self->surface;
}

GdkTexture *dtk_texture_new_from_surface(DtkPaintSurface *surface)
{
	if (!surface || surface->width <= 0 || surface->height <= 0 || !surface->pixels ||
	    surface->stride < surface->width * 4) {
		dtk_paint_surface_free(surface);
		return NULL;
	}
	GdkTexture *texture = g_object_new(GDK_TYPE_TEXTURE, NULL);
	texture->surface = surface;
	return texture;
}

static inline guint32 tex_make_argb(guint8 r, guint8 g, guint8 b, guint8 a)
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

static inline guint32 tex_pack_premult(guint8 r, guint8 g, guint8 b, guint8 a)
{
	if (r > a)
		r = a;
	if (g > a)
		g = a;
	if (b > a)
		b = a;
	return ((guint32)a << 24) | ((guint32)r << 16) | ((guint32)g << 8) | b;
}

static GdkTexture *texture_from_memory(int width, int height, GdkMemoryFormat format,
				       const guint8 *data, gsize stride, gsize data_len)
{
	if (width <= 0 || height <= 0 || width > 32767 || height > 32767 ||
	    (guint64)width * height > 16u * 1024u * 1024u || !data)
		return NULL;
	gsize bpp = 0;
	gboolean premult = FALSE;
	switch (format) {
	case GDK_MEMORY_B8G8R8A8_PREMULTIPLIED:
	case GDK_MEMORY_A8R8G8B8_PREMULTIPLIED:
	case GDK_MEMORY_R8G8B8A8_PREMULTIPLIED:
		bpp = 4;
		premult = TRUE;
		break;
	case GDK_MEMORY_B8G8R8A8:
	case GDK_MEMORY_A8R8G8B8:
	case GDK_MEMORY_R8G8B8A8:
	case GDK_MEMORY_A8B8G8R8:
		bpp = 4;
		break;
	case GDK_MEMORY_R8G8B8:
	case GDK_MEMORY_B8G8R8:
		bpp = 3;
		break;
	default:
		return NULL;
	}
	gsize row_min = (gsize)width * bpp;
	if (stride < row_min)
		return NULL;
	gsize needed = (gsize)(height - 1) * stride + row_min;
	if (data_len < needed)
		return NULL;
	DtkPaintSurface *surface = dtk_paint_surface_new(width, height, DTK_PAINT_ARGB8888);
	if (!surface)
		return NULL;
	DTK_PROFILER_SCOPE_DECL(upload_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(upload_scope, "GDK", "texture.upload",
				  "kind=memory width=%d height=%d bytes=%zu",
				  width, height, needed);
	for (int y = 0; y < height; y++) {
		const guint8 *src = data + (gsize)y * stride;
		guint32 *dst = (guint32 *)(void *)(surface->pixels + (gsize)y * surface->stride);
		for (int x = 0; x < width; x++) {
			guint8 r = 0, g = 0, b = 0, a = 255;
			const guint8 *p = src + (gsize)x * bpp;
			switch (format) {
			case GDK_MEMORY_B8G8R8A8_PREMULTIPLIED:
			case GDK_MEMORY_B8G8R8A8:
				b = p[0]; g = p[1]; r = p[2]; a = p[3];
				break;
			case GDK_MEMORY_A8R8G8B8_PREMULTIPLIED:
			case GDK_MEMORY_A8R8G8B8:
				a = p[0]; r = p[1]; g = p[2]; b = p[3];
				break;
			case GDK_MEMORY_R8G8B8A8_PREMULTIPLIED:
			case GDK_MEMORY_R8G8B8A8:
				r = p[0]; g = p[1]; b = p[2]; a = p[3];
				break;
			case GDK_MEMORY_A8B8G8R8:
				a = p[0]; b = p[1]; g = p[2]; r = p[3];
				break;
			case GDK_MEMORY_R8G8B8:
				r = p[0]; g = p[1]; b = p[2];
				break;
			case GDK_MEMORY_B8G8R8:
			default:
				b = p[0]; g = p[1]; r = p[2];
				break;
			}
			dst[x] = premult ? tex_pack_premult(r, g, b, a) :
					   tex_make_argb(r, g, b, a);
		}
	}
	DTK_PROFILER_SCOPE_END(upload_scope);
	profiler_texture_account(needed);
	return dtk_texture_new_from_surface(surface);
}

static GdkPaintableFlags gdk_texture_get_flags(GdkPaintable *paintable)
{
	(void)paintable;
	return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}

static int gdk_texture_intrinsic_width(GdkPaintable *paintable)
{
	GdkTexture *self = GDK_TEXTURE(paintable);
	return self->surface ? self->surface->width : 0;
}

static int gdk_texture_intrinsic_height(GdkPaintable *paintable)
{
	GdkTexture *self = GDK_TEXTURE(paintable);
	return self->surface ? self->surface->height : 0;
}

static double gdk_texture_aspect_ratio(GdkPaintable *paintable)
{
	GdkTexture *self = GDK_TEXTURE(paintable);
	if (!self->surface || self->surface->width <= 0 || self->surface->height <= 0)
		return 0.0;
	return (double)self->surface->width / (double)self->surface->height;
}

static void gdk_texture_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
					   double width, double height)
{
	GdkTexture *self = GDK_TEXTURE(paintable);
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)width, (float)height);
	GskRenderNode *node = gsk_texture_node_new(self, &bounds);
	if (node) {
		gtk_snapshot_append_node(snapshot, node);
		gsk_render_node_unref(node);
	}
}

static void gdk_texture_paintable_init(GdkPaintableInterface *iface)
{
	iface->snapshot = gdk_texture_paintable_snapshot;
	iface->get_flags = gdk_texture_get_flags;
	iface->get_intrinsic_width = gdk_texture_intrinsic_width;
	iface->get_intrinsic_height = gdk_texture_intrinsic_height;
	iface->get_intrinsic_aspect_ratio = gdk_texture_aspect_ratio;
}

static void gdk_texture_finalize(GObject *object)
{
	GdkTexture *self = GDK_TEXTURE(object);
	if (self->surface) {
		dtk_paint_surface_free(self->surface);
		self->surface = NULL;
	}
	G_OBJECT_CLASS(gdk_texture_parent_class)->finalize(object);
}

static void gdk_texture_class_init(GdkTextureClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_texture_finalize;
	if (!g_signal_lookup("invalidate-contents", GDK_TYPE_TEXTURE))
		g_signal_new("invalidate-contents", GDK_TYPE_TEXTURE, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	if (!g_signal_lookup("invalidate-size", GDK_TYPE_TEXTURE))
		g_signal_new("invalidate-size", GDK_TYPE_TEXTURE, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
}

static void gdk_texture_init(GdkTexture *self)
{
	self->surface = NULL;
}

GdkTexture *gdk_texture_new_from_bytes(GBytes *bytes, GError **error)
{
	g_return_val_if_fail(bytes != NULL, NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	if (!data || len < 8 || memcmp(data, "\x89PNG\r\n\x1a\n", 8) != 0) {
		g_set_error(error, GDK_TEXTURE_ERROR, GDK_TEXTURE_ERROR_UNSUPPORTED_FORMAT,
			    "Unknown image format.");
		return NULL;
	}
	GError *local = NULL;
	DTK_PROFILER_SCOPE_DECL(decode_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(decode_scope, "GDK", "texture.decode",
				  "kind=png bytes=%zu", len);
	DtkPaintSurface *surface = dtk_paint_surface_decode_png(data, len, &local);
	DTK_PROFILER_SCOPE_END(decode_scope);
	if (!surface) {
		const char *msg = local && local->message ? local->message : NULL;
		GdkTextureError code = GDK_TEXTURE_ERROR_CORRUPT_IMAGE;
		if (msg && strstr(msg, "dimensions") != NULL)
			code = GDK_TEXTURE_ERROR_TOO_LARGE;
		else if (msg && (strstr(msg, "interlaced") != NULL ||
				 strstr(msg, "unsupported") != NULL))
			code = GDK_TEXTURE_ERROR_UNSUPPORTED_CONTENT;
		g_set_error(error, GDK_TEXTURE_ERROR, code, "%s",
			    msg ? msg : "Failed to decode PNG image");
		if (local)
			g_error_free(local);
		return NULL;
	}
	GdkTexture *texture = dtk_texture_new_from_surface(surface);
	if (!texture && error)
		g_set_error(error, GDK_TEXTURE_ERROR, GDK_TEXTURE_ERROR_TOO_LARGE,
			    "Failed to create texture");
	if (texture)
		profiler_texture_account(len);
	return texture;
}

GdkTexture *gdk_texture_new_from_file(GFile *file, GError **error)
{
	g_return_val_if_fail(G_IS_FILE(file), NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	char *contents = NULL;
	gsize len = 0;
	if (!g_file_load_contents(file, NULL, &contents, &len, NULL, error))
		return NULL;
	GBytes *bytes = g_bytes_new_take(contents, len);
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, error);
	g_bytes_unref(bytes);
	return texture;
}

GdkTexture *gdk_texture_new_from_filename(const char *path, GError **error)
{
	g_return_val_if_fail(path != NULL, NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	char *contents = NULL;
	gsize len = 0;
	if (!g_file_get_contents(path, &contents, &len, error))
		return NULL;
	GBytes *bytes = g_bytes_new_take(contents, len);
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, error);
	g_bytes_unref(bytes);
	return texture;
}

GdkTexture *gdk_memory_texture_new(int width, int height, GdkMemoryFormat format, GBytes *bytes,
				   gsize stride)
{
	g_return_val_if_fail(bytes != NULL, NULL);
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	if (!data)
		return NULL;
	return texture_from_memory(width, height, format, data, stride, len);
}

GdkTexture *gdk_texture_new_from_data(int width, int height, int stride, GdkMemoryFormat format,
				      const guint8 *pixels)
{
	g_return_val_if_fail(pixels != NULL, NULL);
	if (width <= 0 || height <= 0 || stride <= 0)
		return NULL;
	gsize len = (gsize)stride * (gsize)height;
	GBytes *bytes = g_bytes_new(pixels, len);
	GdkTexture *texture = gdk_memory_texture_new(width, height, format, bytes, (gsize)stride);
	g_bytes_unref(bytes);
	return texture;
}

int gdk_texture_get_width(GdkTexture *self)
{
	g_return_val_if_fail(GDK_IS_TEXTURE(self), 0);
	return self->surface ? self->surface->width : 0;
}

int gdk_texture_get_height(GdkTexture *self)
{
	g_return_val_if_fail(GDK_IS_TEXTURE(self), 0);
	return self->surface ? self->surface->height : 0;
}

GdkMemoryFormat gdk_texture_get_format(GdkTexture *self)
{
	(void)self;
	return GDK_MEMORY_B8G8R8A8_PREMULTIPLIED;
}

gboolean gdk_texture_save_to_png(GdkTexture *texture, const char *filename)
{
	g_return_val_if_fail(GDK_IS_TEXTURE(texture), FALSE);
	g_return_val_if_fail(filename != NULL, FALSE);
	DtkPaintSurface *surface = dtk_texture_get_surface(texture);
	if (!surface)
		return FALSE;
	return dtk_paint_surface_write_png(surface, filename, NULL);
}

GBytes *gdk_texture_save_to_png_bytes(GdkTexture *texture)
{
	g_return_val_if_fail(GDK_IS_TEXTURE(texture), NULL);
	DtkPaintSurface *surface = dtk_texture_get_surface(texture);
	if (!surface)
		return NULL;
	return dtk_paint_surface_encode_png(surface);
}
