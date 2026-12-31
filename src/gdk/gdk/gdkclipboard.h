/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK clipboard (minimal text clipboard subset). */
#ifndef __GDK_CLIPBOARD_H__
#define __GDK_CLIPBOARD_H__

#include <gdk/gdktypes.h>
#include <gio/gio.h>

/**
 * SECTION:gdkclipboard
 * @title: Clipboard
 * @short_description: Synchronous text clipboard subset
 *
 * Synchronous text clipboard subset
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_CLIPBOARD:
 *
 * Gets the #GType of #GdkClipboard.
 *
 * Since: 4.0
 */
#define GDK_TYPE_CLIPBOARD (gdk_clipboard_get_type())
/**
 * gdk_clipboard_get_type:
 *
 * Returns the #GType identifier for #GdkClipboard.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_clipboard_get_type(void);
/**
 * GdkClipboard:
 *
 * Represents a clipboard object for a display.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkClipboard, gdk_clipboard, GDK, CLIPBOARD, GObject)

/**
 * gdk_clipboard_get_display:
 * @clipboard: a #GdkClipboard
 *
 * Returns the #GdkDisplay owning @clipboard.
 *
 * Returns: (transfer none) the string
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_clipboard_get_display(GdkClipboard *clipboard);
/**
 * gdk_clipboard_set_text:
 * @clipboard: a #GdkClipboard
 * @text: the text
 *
 * Sets the clipboard text synchronously.
 *
 * Returns %TRUE if the backend accepted the text. The headless backend stores
 * it in memory; the Wayland backend exports it through a wl_data_source
 * supporting text/plain and UTF8_STRING.
 *
 * Returns: %TRUE if the text was accepted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_clipboard_set_text(GdkClipboard *clipboard, const char *text);
DTK_PUBLIC void gdk_clipboard_set_texture(GdkClipboard *clipboard, GdkTexture *texture);
/* DTK synchronous helper; upstream exposes async read_text APIs. */
/**
 * gdk_clipboard_get_text:
 * @clipboard: a #GdkClipboard
 *
 * Reads the clipboard text synchronously.
 *
 * This is a DTK extension; upstream GDK uses an asynchronous
 * clipboard read API. Returns a newly allocated string, or %NULL when no
 * text is available.
 *
 * Returns: (transfer full) (nullable) a newly allocated UTF-8 string, or %NULL
 *
 * Since: 4.24
 */
DTK_PUBLIC char *gdk_clipboard_get_text(GdkClipboard *clipboard);

/**
 * GdkContentFormats:
 * @ref_count: reference count
 * @types: array of GType
 * @n_types: number of types
 *
 * Minimal immutable set of content types.
 *
 * Since: 4.0
 */
struct _GdkContentFormats {
	gint ref_count;
	GType *types;
	guint n_types;
	char **mime_types;
	guint n_mime_types;
};

DTK_PUBLIC GdkContentFormats *gdk_content_formats_new(const char *const *mime_types,
						      guint n_mime_types);
DTK_PUBLIC GdkContentFormats *gdk_content_formats_new_for_gtype(GType type);
DTK_PUBLIC const char *const *gdk_content_formats_get_mime_types(const GdkContentFormats *formats,
								  guint *n_mime_types);
DTK_PUBLIC gboolean gdk_content_formats_contain_mime_type(const GdkContentFormats *formats,
							   const char *mime_type);
DTK_PUBLIC char *gdk_content_formats_to_string(const GdkContentFormats *formats);
DTK_PUBLIC GdkContentFormats *gdk_content_formats_parse(const char *string);
#define GDK_TYPE_FILE_LIST (gdk_file_list_get_type())
DTK_PUBLIC GType gdk_file_list_get_type(void);
DTK_PUBLIC GSList *gdk_file_list_get_files(void *file_list);
DTK_PUBLIC void *gdk_file_list_new_from_list(GSList *files);
DTK_PUBLIC void *gdk_file_list_new_from_array(GFile **files, gsize n_files);
DTK_PUBLIC GdkContentFormats *gdk_content_formats_ref(GdkContentFormats *formats);
DTK_PUBLIC void gdk_content_formats_unref(GdkContentFormats *formats);
DTK_PUBLIC const GType *gdk_content_formats_get_gtypes(GdkContentFormats *formats,
						      guint *n_types);
DTK_PUBLIC gboolean gdk_content_formats_contain_gtype(GdkContentFormats *formats, GType type);

DTK_PUBLIC GdkContentFormats *gdk_clipboard_get_formats(GdkClipboard *clipboard);
DTK_PUBLIC void gdk_clipboard_read_text_async(GdkClipboard *clipboard, GCancellable *cancellable,
					     GAsyncReadyCallback callback, gpointer user_data);
DTK_PUBLIC char *gdk_clipboard_read_text_finish(GdkClipboard *clipboard, GAsyncResult *result,
						GError **error);

G_END_DECLS

#endif /* __GDK_CLIPBOARD_H__ */
