/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBuildable interface compatibility subset. */
#ifndef __GTK_BUILDABLE_H__
#define __GTK_BUILDABLE_H__

#include <gtk/gtkbuilder.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_BUILDABLE (gtk_buildable_get_type())
#define GTK_BUILDABLE(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_BUILDABLE, GtkBuildable))
#define GTK_IS_BUILDABLE(obj) \
	(G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_BUILDABLE))
#define GTK_BUILDABLE_GET_IFACE(obj) \
	(G_TYPE_INSTANCE_GET_INTERFACE((obj), GTK_TYPE_BUILDABLE, GtkBuildableIface))

typedef struct _GtkBuildable GtkBuildable;
typedef struct _GtkBuildableIface GtkBuildableIface;
typedef struct _GtkBuildableParseContext GtkBuildableParseContext;
typedef struct _GtkBuildableParser GtkBuildableParser;

struct _GtkBuildableParser {
	void (*start_element)(GtkBuildableParseContext *context, const char *element_name,
			      const char **attribute_names, const char **attribute_values,
			      gpointer user_data, GError **error);
	void (*end_element)(GtkBuildableParseContext *context, const char *element_name,
			    gpointer user_data, GError **error);
	void (*text)(GtkBuildableParseContext *context, const char *text, gsize text_len,
		     gpointer user_data, GError **error);
	void (*error)(GtkBuildableParseContext *context, GError *error, gpointer user_data);
	gpointer padding[4];
};

struct _GtkBuildableIface {
	GTypeInterface g_iface;
	void (*set_id)(GtkBuildable *buildable, const char *id);
	const char *(*get_id)(GtkBuildable *buildable);
	void (*add_child)(GtkBuildable *buildable, GtkBuilder *builder, GObject *child,
			  const char *type);
	void (*set_buildable_property)(GtkBuildable *buildable, GtkBuilder *builder,
				       const char *name, const GValue *value);
	GObject *(*construct_child)(GtkBuildable *buildable, GtkBuilder *builder,
				    const char *name);
	gboolean (*custom_tag_start)(GtkBuildable *buildable, GtkBuilder *builder,
				     GObject *child, const char *tagname,
				     GtkBuildableParser *parser, gpointer *data);
	void (*custom_tag_end)(GtkBuildable *buildable, GtkBuilder *builder, GObject *child,
			       const char *tagname, gpointer data);
	void (*custom_finished)(GtkBuildable *buildable, GtkBuilder *builder, GObject *child,
				const char *tagname, gpointer data);
	void (*parser_finished)(GtkBuildable *buildable, GtkBuilder *builder);
	GObject *(*get_internal_child)(GtkBuildable *buildable, GtkBuilder *builder,
				       const char *childname);
};

DTK_PUBLIC GType gtk_buildable_get_type(void) G_GNUC_CONST;
DTK_PUBLIC void gtk_buildable_parse_context_push(GtkBuildableParseContext *context,
						  const GtkBuildableParser *parser,
						  gpointer user_data);
DTK_PUBLIC gpointer gtk_buildable_parse_context_pop(GtkBuildableParseContext *context);
DTK_PUBLIC const char *gtk_buildable_parse_context_get_element(
	GtkBuildableParseContext *context);
DTK_PUBLIC GPtrArray *gtk_buildable_parse_context_get_element_stack(
	GtkBuildableParseContext *context);
DTK_PUBLIC void gtk_buildable_parse_context_get_position(GtkBuildableParseContext *context,
							 int *line_number, int *char_number);
DTK_PUBLIC void gtk_buildable_child_deprecation_warning(GtkBuildable *buildable,
							GtkBuilder *builder, const char *type,
							const char *prop);

/* Internal helper: DTK's GtkWidget default GtkBuildable add_child vfunc. */
void dtk_widget_buildable_default_add_child(GtkBuildable *buildable, GtkBuilder *builder,
					    GObject *child, const char *type);

G_END_DECLS

#endif /* __GTK_BUILDABLE_H__ */
