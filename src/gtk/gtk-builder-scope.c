/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBuilderScope and GtkBuilderCScope implementation. */
#include "gtk-private.h"

#include <gtk/gtkbuilder.h>
#include <gtk/gtkbuilderscope.h>
#include <gtk/gtkbuildable.h>

#include <dlfcn.h>
#include <stdarg.h>

G_DEFINE_INTERFACE(GtkBuilderScope, gtk_builder_scope, G_TYPE_OBJECT)

static void gtk_builder_scope_default_init(GtkBuilderScopeInterface *iface)
{
	(void)iface;
}

GType gtk_buildable_get_type(void)
{
	static GType type;
	if (!type)
		type = g_type_register_static_simple(G_TYPE_INTERFACE, "GtkBuildable",
						     sizeof(GtkBuildableIface), NULL,
						     0, NULL, 0);
	return type;
}

static GQuark cscope_data_quark(void)
{
	static GQuark quark;
	if (!quark)
		quark = g_quark_from_static_string("dtk-builder-cscope-callbacks");
	return quark;
}

static GHashTable *cscope_callbacks(GtkBuilderCScope *self)
{
	return g_object_get_qdata(G_OBJECT(self), cscope_data_quark());
}

static void gtk_builder_cscope_scope_iface_init(GtkBuilderScopeInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkBuilderCScope, gtk_builder_cscope, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(GTK_TYPE_BUILDER_SCOPE,
					      gtk_builder_cscope_scope_iface_init))

static GType cscope_get_type_from_name(GtkBuilderScope *scope, GtkBuilder *builder,
				       const char *type_name)
{
	(void)scope;
	return dtk_builder_lookup_type_name(builder, type_name);
}

static GType cscope_get_type_from_function(GtkBuilderScope *scope, GtkBuilder *builder,
					   const char *function_name)
{
	(void)scope;
	(void)builder;
	if (!function_name || !*function_name)
		return G_TYPE_INVALID;
	typedef GType (*TypeFunc)(void);
	TypeFunc fn = (TypeFunc)(void (*)(void))dlsym(RTLD_DEFAULT, function_name);
	return fn ? fn() : G_TYPE_INVALID;
}

static GClosure *cscope_create_closure(GtkBuilderScope *scope, GtkBuilder *builder,
				       const char *function_name,
				       GtkBuilderClosureFlags flags, GObject *object,
				       GError **error)
{
	(void)builder;
	(void)object;
	GCallback callback = NULL;
	if (GTK_IS_BUILDER_CSCOPE(scope))
		callback = gtk_builder_cscope_lookup_callback_symbol(
			GTK_BUILDER_CSCOPE(scope), function_name);
	if (!callback && function_name)
		callback = (GCallback)dlsym(RTLD_DEFAULT, function_name);
	if (!callback) {
		if (error && !*error)
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_FUNCTION,
				    "Unknown callback '%s'", function_name ? function_name : "");
		return NULL;
	}
	if (flags & GTK_BUILDER_CLOSURE_SWAPPED)
		return g_cclosure_new_swap(callback, NULL, NULL);
	return g_cclosure_new(callback, NULL, NULL);
}

static void gtk_builder_cscope_scope_iface_init(GtkBuilderScopeInterface *iface)
{
	iface->get_type_from_name = cscope_get_type_from_name;
	iface->get_type_from_function = cscope_get_type_from_function;
	iface->create_closure = cscope_create_closure;
}

static void gtk_builder_cscope_class_init(GtkBuilderCScopeClass *klass)
{
	(void)klass;
}

static void gtk_builder_cscope_init(GtkBuilderCScope *self)
{
	GHashTable *callbacks = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	g_object_set_qdata_full(G_OBJECT(self), cscope_data_quark(), callbacks,
				(GDestroyNotify)g_hash_table_unref);
}

GtkBuilderScope *gtk_builder_cscope_new(void)
{
	return GTK_BUILDER_SCOPE(g_object_new(GTK_TYPE_BUILDER_CSCOPE, NULL));
}

void gtk_builder_cscope_add_callback_symbol(GtkBuilderCScope *self, const char *callback_name,
					    GCallback callback_symbol)
{
	g_return_if_fail(GTK_IS_BUILDER_CSCOPE(self));
	g_return_if_fail(callback_name != NULL);
	g_hash_table_replace(cscope_callbacks(self), g_strdup(callback_name),
			     (gpointer)callback_symbol);
}

void gtk_builder_cscope_add_callback_symbols(GtkBuilderCScope *self,
					     const char *first_callback_name,
					     GCallback first_callback_symbol, ...)
{
	g_return_if_fail(GTK_IS_BUILDER_CSCOPE(self));
	va_list ap;
	va_start(ap, first_callback_symbol);
	const char *name = first_callback_name;
	GCallback callback = first_callback_symbol;
	while (name) {
		gtk_builder_cscope_add_callback_symbol(self, name, callback);
		name = va_arg(ap, const char *);
		if (name)
			callback = va_arg(ap, GCallback);
	}
	va_end(ap);
}

GCallback gtk_builder_cscope_lookup_callback_symbol(GtkBuilderCScope *self,
						    const char *callback_name)
{
	g_return_val_if_fail(GTK_IS_BUILDER_CSCOPE(self), NULL);
	g_return_val_if_fail(callback_name != NULL, NULL);
	return (GCallback)g_hash_table_lookup(cscope_callbacks(self), callback_name);
}
