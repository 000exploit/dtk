/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBuilderScope / GtkBuilderCScope compatibility subset. */
#ifndef __GTK_BUILDER_SCOPE_H__
#define __GTK_BUILDER_SCOPE_H__

#include <gtk/gtktypes.h>

G_BEGIN_DECLS

typedef struct _GtkBuilder GtkBuilder;

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_BUILDER_SCOPE (gtk_builder_scope_get_type())
DTK_PUBLIC GType gtk_builder_scope_get_type(void) G_GNUC_CONST;
G_DECLARE_INTERFACE(GtkBuilderScope, gtk_builder_scope, GTK, BUILDER_SCOPE, GObject)

/**
 * GtkBuilderClosureFlags:
 * @GTK_BUILDER_CLOSURE_SWAPPED: create a swapped closure
 */
typedef enum {
	GTK_BUILDER_CLOSURE_SWAPPED = 1 << 0
} GtkBuilderClosureFlags;

struct _GtkBuilderScopeInterface {
	GTypeInterface g_iface;
	GType (*get_type_from_name)(GtkBuilderScope *self, GtkBuilder *builder,
				    const char *type_name);
	GType (*get_type_from_function)(GtkBuilderScope *self, GtkBuilder *builder,
					const char *function_name);
	GClosure *(*create_closure)(GtkBuilderScope *self, GtkBuilder *builder,
				    const char *function_name,
				    GtkBuilderClosureFlags flags, GObject *object,
				    GError **error);
};

#define GTK_TYPE_BUILDER_CSCOPE (gtk_builder_cscope_get_type())
DTK_PUBLIC GType gtk_builder_cscope_get_type(void) G_GNUC_CONST;
G_DECLARE_DERIVABLE_TYPE(GtkBuilderCScope, gtk_builder_cscope, GTK, BUILDER_CSCOPE,
			 GObject)
struct _GtkBuilderCScopeClass {
	GObjectClass parent_class;
};

DTK_PUBLIC GtkBuilderScope *gtk_builder_cscope_new(void);
DTK_PUBLIC void gtk_builder_cscope_add_callback_symbol(GtkBuilderCScope *self,
						       const char *callback_name,
						       GCallback callback_symbol);
DTK_PUBLIC void gtk_builder_cscope_add_callback_symbols(GtkBuilderCScope *self,
							const char *first_callback_name,
							GCallback first_callback_symbol,
							...) G_GNUC_NULL_TERMINATED;
DTK_PUBLIC GCallback gtk_builder_cscope_lookup_callback_symbol(GtkBuilderCScope *self,
							       const char *callback_name);
#define gtk_builder_cscope_add_callback(scope, callback) \
	gtk_builder_cscope_add_callback_symbol(GTK_BUILDER_CSCOPE(scope), #callback, \
					       G_CALLBACK(callback))

G_END_DECLS

#endif /* __GTK_BUILDER_SCOPE_H__ */
