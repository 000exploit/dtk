/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBuilder XML/template builder subset. */
#ifndef __GTK_BUILDER_H__
#define __GTK_BUILDER_H__

#include <gio/gio.h>
#include <gtk/gtktypes.h>
#include <gtk/gtkexpression.h>
#include <gtk/gtkbuilderscope.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkBuilderError:
 * @GTK_BUILDER_ERROR_INVALID_TYPE: invalid type name
 * @GTK_BUILDER_ERROR_UNHANDLED_TAG: unhandled tag
 * @GTK_BUILDER_ERROR_INVALID_ATTRIBUTE: invalid attribute
 * @GTK_BUILDER_ERROR_INVALID_TAG: invalid tag
 * @GTK_BUILDER_ERROR_MISSING_ATTRIBUTE: missing attribute
 * @GTK_BUILDER_ERROR_INVALID_VALUE: invalid value
 * @GTK_BUILDER_ERROR_VERSION_MISMATCH: version mismatch
 * @GTK_BUILDER_ERROR_DEPRECATED: deprecated
 * @GTK_BUILDER_ERROR_UNSUPPORTED: unsupported
 * @GTK_BUILDER_ERROR_INVALID_ID: invalid object id
 * @GTK_BUILDER_ERROR_INVALID_PROPERTY: invalid property
 * @GTK_BUILDER_ERROR_INVALID_SIGNAL: invalid signal
 * @GTK_BUILDER_ERROR_INVALID_FUNCTION: invalid function
 * @GTK_BUILDER_ERROR_INVALID_SYMBOL: invalid symbol
 * @GTK_BUILDER_ERROR_OBJECT_HAS_NO_PROPERTY: object has no such property
 * @GTK_BUILDER_ERROR_DUPLICATE_ID: duplicate object id
 *
 * Error codes for #GtkBuilder operations.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_BUILDER_ERROR_INVALID_TYPE,
	GTK_BUILDER_ERROR_UNHANDLED_TAG,
	GTK_BUILDER_ERROR_INVALID_ATTRIBUTE,
	GTK_BUILDER_ERROR_INVALID_TAG,
	GTK_BUILDER_ERROR_MISSING_ATTRIBUTE,
	GTK_BUILDER_ERROR_INVALID_VALUE,
	GTK_BUILDER_ERROR_VERSION_MISMATCH,
	GTK_BUILDER_ERROR_DEPRECATED,
	GTK_BUILDER_ERROR_UNSUPPORTED,
	GTK_BUILDER_ERROR_INVALID_ID,
	GTK_BUILDER_ERROR_INVALID_PROPERTY,
	GTK_BUILDER_ERROR_INVALID_SIGNAL,
	GTK_BUILDER_ERROR_INVALID_FUNCTION,
	GTK_BUILDER_ERROR_INVALID_SYMBOL,
	GTK_BUILDER_ERROR_OBJECT_HAS_NO_PROPERTY,
	GTK_BUILDER_ERROR_DUPLICATE_ID
} GtkBuilderError;

#define GTK_BUILDER_ERROR (gtk_builder_error_quark())
DTK_PUBLIC GQuark gtk_builder_error_quark(void);
#define GTK_TYPE_BUILDER (gtk_builder_get_type())
DTK_PUBLIC GType gtk_builder_get_type(void);
G_DECLARE_FINAL_TYPE(GtkBuilder, gtk_builder, GTK, BUILDER, GObject)

DTK_PUBLIC GtkBuilder *gtk_builder_new(void);
DTK_PUBLIC GtkBuilder *gtk_builder_new_from_file(const char *filename);
DTK_PUBLIC GtkBuilder *gtk_builder_new_from_resource(const char *resource_path);
DTK_PUBLIC GtkBuilder *gtk_builder_new_from_string(const char *string, gssize length);
DTK_PUBLIC gboolean gtk_builder_add_from_file(GtkBuilder *builder, const char *filename,
					      GError **error);
DTK_PUBLIC gboolean gtk_builder_add_from_resource(GtkBuilder *builder,
						  const char *resource_path, GError **error);
DTK_PUBLIC gboolean gtk_builder_add_from_string(GtkBuilder *builder, const char *buffer,
						gssize length, GError **error);
DTK_PUBLIC gboolean gtk_builder_add_objects_from_file(GtkBuilder *builder,
						      const char *filename,
						      const char **object_ids, GError **error);
DTK_PUBLIC gboolean gtk_builder_add_objects_from_resource(GtkBuilder *builder,
							  const char *resource_path,
							  const char **object_ids,
							  GError **error);
DTK_PUBLIC gboolean gtk_builder_add_objects_from_string(GtkBuilder *builder,
							const char *buffer, gssize length,
							const char **object_ids, GError **error);
DTK_PUBLIC GtkBuilderScope *gtk_builder_get_scope(GtkBuilder *builder);
DTK_PUBLIC void gtk_builder_set_scope(GtkBuilder *builder, GtkBuilderScope *scope);
DTK_PUBLIC gboolean gtk_builder_extend_with_template(GtkBuilder *builder, GObject *object,
						     GType template_type, const char *buffer,
						     gssize length, GError **error);
DTK_PUBLIC GObject *gtk_builder_get_object(GtkBuilder *builder, const char *name);
DTK_PUBLIC GSList *gtk_builder_get_objects(GtkBuilder *builder);
DTK_PUBLIC GType gtk_builder_get_type_from_name(GtkBuilder *builder, const char *type_name);
DTK_PUBLIC gboolean gtk_builder_value_from_string(GtkBuilder *builder, GParamSpec *pspec,
						  const char *string, GValue *value,
						  GError **error);
DTK_PUBLIC gboolean gtk_builder_value_from_string_type(GtkBuilder *builder, GType type,
						       const char *string, GValue *value,
						       GError **error);
DTK_PUBLIC void gtk_builder_set_current_object(GtkBuilder *builder, GObject *current_object);
DTK_PUBLIC GObject *gtk_builder_get_current_object(GtkBuilder *builder);
DTK_PUBLIC void gtk_builder_expose_object(GtkBuilder *builder, const char *name,
					  GObject *object);
DTK_PUBLIC void gtk_builder_set_translation_domain(GtkBuilder *builder, const char *domain);
DTK_PUBLIC const char *gtk_builder_get_translation_domain(GtkBuilder *builder);
DTK_PUBLIC void gtk_builder_add_callback_symbol(GtkBuilder *builder,
						const char *callback_name,
						GCallback callback_symbol);
DTK_PUBLIC void gtk_builder_add_callback_symbols(GtkBuilder *builder, ...);
DTK_PUBLIC gboolean gtk_builder_connect_signals(GtkBuilder *builder, gpointer user_data);
DTK_PUBLIC void gtk_builder_connect_signals_full(GtkBuilder *builder,
						 void (*func)(GtkBuilder *builder,
							      GObject *object,
							      const char *signal_name,
							      const char *handler_name,
							      GObject *connect_object,
							      int flags,
							      gpointer user_data),
						 gpointer user_data);

#define GTK_BUILDER_WARN_INVALID_CHILD_TYPE(object, type) \
	g_warning("'%s' is not a valid child type of '%s'", (type) ? (type) : "(null)", \
		  g_type_name(G_OBJECT_TYPE(object)))
typedef enum {
	GTK_DEBUG_BUILDER = 1 << 0,
	GTK_DEBUG_LAYOUT = 1 << 1,
	GTK_DEBUG_MISC = 1 << 2
} DtkGtkDebugFlags;
DTK_PUBLIC guint gtk_get_debug_flags(void);
DTK_PUBLIC void gtk_set_debug_flags(guint flags);
#define GTK_DEBUG_CHECK(type) (gtk_get_debug_flags() & GTK_DEBUG_##type)
G_END_DECLS

#endif /* __GTK_BUILDER_H__ */
