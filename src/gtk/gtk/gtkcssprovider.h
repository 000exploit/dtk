/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkCssProvider — CSS style sheet provider (GTK4-compatible subset).
 *
 * The load_* signatures match upstream GTK 4.24 (void return, errors
 * reported through the ::parsing-error signal upstream). DTK additionally
 * provides *_full() variants returning gboolean and filling a GError with
 * GtkCssProviderError domain and line/column information.
 */
#ifndef __GTK_CSS_PROVIDER_H__
#define __GTK_CSS_PROVIDER_H__

#include <gio/gio.h>
#include <glib-object.h>
#include <gtk/gtktypes.h>
#include <gtk/gtkstyleprovider.h>

/**
 * SECTION:gtkcssprovider
 * @title: CSS Providers
 * @short_description: CSS style sheet providers
 *
 * CSS style sheet providers
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_CSS_PROVIDER:
 *
 * Gets the #GType of #GtkCssProvider.
 *
 * Since: 4.0
 */
#define GTK_TYPE_CSS_PROVIDER (gtk_css_provider_get_type())
/**
 * GTK_CSS_PROVIDER:
 * @o: a #GObject
 *
 * Casts @o to a #GtkCssProvider.
 *
 * Since: 4.0
 */
#define GTK_CSS_PROVIDER(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), GTK_TYPE_CSS_PROVIDER, GtkCssProvider))
/**
 * GTK_IS_CSS_PROVIDER:
 * @o: a #GObject
 *
 * Checks whether @o is a #GtkCssProvider.
 *
 * Since: 4.0
 */
#define GTK_IS_CSS_PROVIDER(o) \
	(G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_CSS_PROVIDER))

typedef struct _GtkCssProvider GtkCssProvider;
typedef struct _GtkCssProviderClass GtkCssProviderClass;

/**
 * GtkCssProviderError:
 * @GTK_CSS_PROVIDER_ERROR_FAILED: generic failure
 * @GTK_CSS_PROVIDER_ERROR_SYNTAX: syntax error in the CSS text
 * @GTK_CSS_PROVIDER_ERROR_IMPORT: import could not be resolved
 * @GTK_CSS_PROVIDER_ERROR_NAME: named color definition error
 * @GTK_CSS_PROVIDER_ERROR_DEPRECATED: deprecated custom property use
 *
 * Error codes returned when loading a style sheet fails.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_CSS_PROVIDER_ERROR_FAILED,
	GTK_CSS_PROVIDER_ERROR_SYNTAX,
	GTK_CSS_PROVIDER_ERROR_IMPORT,
	GTK_CSS_PROVIDER_ERROR_NAME,
	GTK_CSS_PROVIDER_ERROR_DEPRECATED
} GtkCssProviderError;

/**
 * GTK_CSS_PROVIDER_ERROR:
 *
 * Error domain for #GtkCssProvider parsing errors.
 *
 * Since: 4.0
 */
#define GTK_CSS_PROVIDER_ERROR (gtk_css_provider_error_quark())

/**
 * gtk_css_provider_error_quark:
 *
 * Returns the #GQuark error domain for #GtkCssProvider errors.
 *
 * Returns: the #GQuark error domain
 *
 * Since: 4.0
 */
DTK_PUBLIC GQuark gtk_css_provider_error_quark(void);

/**
 * GtkCssProvider:
 * @parent_instance: parent #GObject
 *
 * Reads CSS-like style sheets and exposes them as a #GtkStyleProvider.
 *
 * Since: 4.0
 */
struct _GtkCssProvider {
	GObject parent_instance;
};

/**
 * gtk_css_provider_get_type:
 *
 * Returns the #GType identifier for #GtkCssProvider.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_css_provider_get_type(void);

/**
 * gtk_css_provider_new:
 *
 * Creates a new #GtkCssProvider.
 *
 * Returns: (transfer full) a new #GtkCssProvider
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkCssProvider *gtk_css_provider_new(void);
/**
 * gtk_css_provider_to_string:
 * @provider: a #GtkStyleProvider
 *
 * Serializes the CSS data of @provider to a newly allocated string.
 *
 * Returns: (transfer full) (nullable) a newly allocated CSS string
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_css_provider_to_string(GtkCssProvider *provider);

/**
 * gtk_css_provider_load_from_data:
 * @css_provider: a #GtkCssProvider
 * @data: the data
 * @length: the length
 *
 * Loads CSS data of @length bytes into @provider (or NUL-terminated when
 * @length is -1).
 *
 * The void return matches upstream GTK 4.24; use
 * gtk_css_provider_load_from_data_full() to receive a #GError on failure.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_css_provider_load_from_data(GtkCssProvider *css_provider,
						const char *data, gssize length);
/**
 * gtk_css_provider_load_from_string:
 * @css_provider: a #GtkCssProvider
 * @string: the CSS string
 *
 * Loads a NUL-terminated CSS string into @provider.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_css_provider_load_from_string(GtkCssProvider *css_provider,
						  const char *string);
/**
 * gtk_css_provider_load_from_bytes:
 * @css_provider: a #GtkCssProvider
 * @data: the data
 *
 * Loads CSS data from @data into @provider.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_css_provider_load_from_bytes(GtkCssProvider *css_provider,
						 GBytes *data);
/**
 * gtk_css_provider_load_from_file:
 * @css_provider: a #GtkCssProvider
 * @file: a #GFile
 *
 * Loads CSS data from @file into @provider.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_css_provider_load_from_file(GtkCssProvider *css_provider, GFile *file);
/**
 * gtk_css_provider_load_from_path:
 * @css_provider: a #GtkCssProvider
 * @path: a filesystem path
 *
 * Loads CSS data from the file at @path into @provider.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_css_provider_load_from_path(GtkCssProvider *css_provider,
						const char *path);
/**
 * gtk_css_provider_load_from_resource:
 * @css_provider: a #GtkCssProvider
 * @resource_path: the resource path
 *
 * Loads CSS data from a resource path.
 *
 * DTK does not implement GResource loading; this function is a compatibility
 * stub.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_css_provider_load_from_resource(GtkCssProvider *css_provider,
						    const char *resource_path);
/**
 * gtk_css_provider_load_named:
 * @provider: a #GtkStyleProvider
 * @name: the name
 * @variant: (nullable) the theme variant, or %NULL
 *
 * Loads the named CSS theme @name.
 *
 * DTK does not implement theme lookup by name; this function is a
 * compatibility stub.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_css_provider_load_named(GtkCssProvider *provider, const char *name,
					    const char *variant);

/* DTK extensions: error-returning load entry points. */
/**
 * gtk_css_provider_load_from_data_full:
 * @css_provider: a #GtkCssProvider
 * @data: the data
 * @length: the length
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Loads CSS data into @provider and reports parse errors.
 *
 * This is a DTK extension returning %TRUE on success, or %FALSE with @error
 * set to #GTK_CSS_PROVIDER_ERROR containing line/column details.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_css_provider_load_from_data_full(GtkCssProvider *css_provider,
							 const char *data, gssize length,
							 GError **error);
/**
 * gtk_css_provider_load_from_string_full:
 * @css_provider: a #GtkCssProvider
 * @string: the CSS string
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Loads a CSS string into @provider and reports parse errors.
 *
 * This is a DTK extension returning %TRUE on success, or %FALSE with @error
 * set.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_css_provider_load_from_string_full(GtkCssProvider *css_provider,
							   const char *string,
							   GError **error);
/**
 * gtk_css_provider_load_from_bytes_full:
 * @css_provider: a #GtkCssProvider
 * @data: the data
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Loads CSS data from @data into @provider and reports parse errors.
 *
 * This is a DTK extension returning %TRUE on success, or %FALSE with @error
 * set.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_css_provider_load_from_bytes_full(GtkCssProvider *css_provider,
							  GBytes *data, GError **error);
/**
 * gtk_css_provider_load_from_file_full:
 * @css_provider: a #GtkCssProvider
 * @file: a #GFile
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Loads CSS data from @file into @provider and reports parse errors.
 *
 * This is a DTK extension returning %TRUE on success, or %FALSE with @error
 * set.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_css_provider_load_from_file_full(GtkCssProvider *css_provider,
							 GFile *file, GError **error);
/**
 * gtk_css_provider_load_from_path_full:
 * @css_provider: a #GtkCssProvider
 * @path: a filesystem path
 * @error: (out) (nullable) return location for a #GError, or %NULL
 *
 * Loads CSS data from @path into @provider and reports parse errors.
 *
 * This is a DTK extension returning %TRUE on success, or %FALSE with @error
 * set.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_css_provider_load_from_path_full(GtkCssProvider *css_provider,
							 const char *path, GError **error);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkCssProvider, g_object_unref)

G_END_DECLS

#endif /* __GTK_CSS_PROVIDER_H__ */
