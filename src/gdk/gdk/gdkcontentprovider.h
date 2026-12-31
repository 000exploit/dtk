/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK content provider — source-compatible subset of GDK 4. */
#ifndef __GDK_CONTENT_PROVIDER_H__
#define __GDK_CONTENT_PROVIDER_H__

#include <gdk/gdktypes.h>
#include <gio/gio.h>

G_BEGIN_DECLS

/**
 * GDK_TYPE_CONTENT_PROVIDER:
 *
 * Gets the #GType of #GdkContentProvider.
 *
 * Since: 4.0
 */
#define GDK_TYPE_CONTENT_PROVIDER (gdk_content_provider_get_type())

/**
 * gdk_content_provider_get_type:
 *
 * Returns the #GType identifier for #GdkContentProvider.
 *
 * Returns: the #GType of #GdkContentProvider
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_content_provider_get_type(void);

/**
 * GdkContentProvider:
 *
 * Provides content for clipboard and drag-and-drop operations.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GdkContentProvider, gdk_content_provider, GDK, CONTENT_PROVIDER,
			 GObject)

/**
 * GdkContentProviderClass:
 * @parent_class: parent class
 * @content_changed: class closure for ::content-changed
 *
 * Class structure for #GdkContentProvider.
 *
 * Since: 4.24
 */
struct _GdkContentProviderClass {
	GObjectClass parent_class;

	void (*content_changed)(GdkContentProvider *provider);

	void (*attach_clipboard)(GdkContentProvider *provider, GdkClipboard *clipboard);
	void (*detach_clipboard)(GdkContentProvider *provider, GdkClipboard *clipboard);
	GdkContentFormats *(*ref_formats)(GdkContentProvider *provider);
	GdkContentFormats *(*ref_storable_formats)(GdkContentProvider *provider);
	void (*write_mime_type_async)(GdkContentProvider *provider, const char *mime_type,
				      GOutputStream *stream, int io_priority,
				      GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*write_mime_type_finish)(GdkContentProvider *provider,
					   GAsyncResult *result, GError **error);
	gboolean (*get_value)(GdkContentProvider *provider, GValue *value, GError **error);

	gpointer padding[8];
};

DTK_PUBLIC GdkContentProvider *gdk_content_provider_new_for_value(const GValue *value);
DTK_PUBLIC GdkContentProvider *gdk_content_provider_new_typed(GType type, ...);
DTK_PUBLIC GdkContentProvider *gdk_content_provider_new_for_bytes(const char *mime_type,
								   GBytes *bytes);
DTK_PUBLIC GdkContentProvider *gdk_content_provider_new_union(GdkContentProvider **providers,
							       gsize n_providers);
DTK_PUBLIC GdkContentFormats *gdk_content_provider_ref_formats(GdkContentProvider *provider);
DTK_PUBLIC GdkContentFormats *gdk_content_provider_ref_storable_formats(GdkContentProvider *provider);
DTK_PUBLIC void gdk_content_provider_content_changed(GdkContentProvider *provider);
DTK_PUBLIC gboolean gdk_content_provider_get_value(GdkContentProvider *provider,
						    GValue *value, GError **error);

G_END_DECLS

#endif /* __GDK_CONTENT_PROVIDER_H__ */
