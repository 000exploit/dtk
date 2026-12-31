/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkBuilder XML/template builder.
 *
 * Parses GtkBuilder XML with GMarkup (as upstream GTK does), builds a small
 * DOM and instantiates objects, properties, nested property objects, child
 * attachments, CSS style classes, menus, template children/callbacks,
 * property bindings, expressions and signals.  The implementation is a
 * compact subset of GTK 4.24's gtkbuilder.c/gtkbuilderparser.c.
 */
#include "gtk-private.h"
#include "dtkuib.h"
#include "dtk-pango-private.h"

#include <gtk/gtkbuilder.h>
#include <gtk/gtkbuildable.h>
#include <gtk/gtkshortcut.h>
#include <gtk/gtkbuilderlistitemfactory.h>

#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Builder DOM (XML parser or compiled binary IR)                      */
/* ------------------------------------------------------------------ */

typedef DtkUiNode XmlNode;

static void xml_node_free(DtkUiNode *node)
{
	dtk_ui_node_free(node);
}

static const char *xml_attr(const DtkUiNode *node, const char *name)
{
	if (!node || !node->attr_names)
		return NULL;
	for (guint i = 0; node->attr_names[i]; i++) {
		if (strcmp(node->attr_names[i], name) == 0)
			return node->attr_values[i];
	}
	return NULL;
}

static DtkUiNode *xml_child(const DtkUiNode *node, const char *name)
{
	if (!node || !node->children)
		return NULL;
	for (guint i = 0; i < node->children->len; i++) {
		DtkUiNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, name) == 0)
			return child;
	}
	return NULL;
}

static char *xml_text_dup(const DtkUiNode *node, gboolean strip)
{
	char *s = g_strdup(node && node->text ? node->text : "");
	return strip ? g_strstrip(s) : s;
}

/* ------------------------------------------------------------------ */
/* Builder state                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject *object; /* borrowed */
	char *signal_name;
	char *handler_name;
	char *connect_object_name;
	GConnectFlags flags;
} SignalRecord;

typedef struct {
	GObject *object; /* borrowed */
	char *property_name;
	char *source_name;
	char *source_property;
	GBindingFlags flags;
} BindingRecord;

typedef struct {
	GObject *object; /* borrowed */
	char *property_name;
	char *value;
} DelayedProperty;

typedef struct {
	GObject *breakpoint; /* borrowed */
	char *object_name;
	char *property_name;
	char *value;
} DelayedSetter;

typedef struct {
	GObject *group; /* borrowed GtkSizeGroup */
	char *widget_name;
} DelayedWidgetGroup;

typedef struct {
	GObject *target; /* owned */
	GObject *this_object; /* owned */
	char *property_name;
	XmlNode *expr_node; /* borrowed, valid until parse finishes */
	const DtkUiBinary *binary; /* borrowed, non-NULL for compiled bindings */
	guint32 expr_index;
} ExprBindingRecord;

static void expr_binding_record_free(gpointer data)
{
	ExprBindingRecord *rec = data;
	if (!rec)
		return;
	g_clear_object(&rec->target);
	g_clear_object(&rec->this_object);
	g_free(rec->property_name);
	g_free(rec);
}

struct _GtkBuilder {
	GObject parent_instance;
	GHashTable *objects; /* char* -> borrowed GObject* (owned by owned_objects) */
	GPtrArray *owned_objects; /* GObject* owned refs */
	GHashTable *callbacks; /* char* -> GCallback */
	GPtrArray *signals; /* SignalRecord* */
	GPtrArray *bindings; /* BindingRecord* */
	GPtrArray *delayed_properties; /* DelayedProperty* */
	GPtrArray *delayed_setters; /* DelayedSetter* */
	GPtrArray *delayed_widgets; /* DelayedWidgetGroup* */
	GSList *pending_signals; /* SignalRecord* for standalone connect_signals */
	GSList *pending_bindings; /* BindingRecord* */
	GObject *current_object; /* borrowed */
	char *translation_domain;
	gboolean template_mode;
	GtkWidget *template_widget; /* borrowed */
	GtkWidgetClass *template_class; /* borrowed */
	GHashTable *template_callbacks; /* borrowed name->GCallback */
	GHashTable *template_bound_children; /* borrowed name->gssize* */
	GObject *template_object; /* borrowed */
	GType template_type;
	GtkBuilderScope *scope; /* owned */
	GPtrArray *expr_bindings; /* ExprBindingRecord* */
	gboolean failed;
};

G_DEFINE_FINAL_TYPE(GtkBuilder, gtk_builder, G_TYPE_OBJECT)

static gboolean builder_collect_signals(GtkBuilder *builder, GObject *object, XmlNode *node);

static gboolean builder_add_expr_binding(GtkBuilder *builder, GObject *target,
					 const char *property_name, XmlNode *binding_node,
					 GObject *this_object);
static GtkExpression *builder_parse_expression_node(GtkBuilder *builder, XmlNode *node,
						    GError **error);
static GtkExpression *builder_parse_expression_ref(GtkBuilder *builder,
						   const DtkUiBinary *bin, guint32 idx,
						   GError **error);
static GCallback builder_resolve_callback(GtkBuilder *builder, const char *name);
static gboolean builder_node_is_expression(const XmlNode *node);

static gboolean builder_is_object_type(GType type)
{
	GType f = g_type_fundamental(type);
	return f == G_TYPE_OBJECT || f == G_TYPE_INTERFACE;
}

static GParamSpec *builder_find_property(GObjectClass *klass, const char *name)
{
	if (!klass || !name)
		return NULL;
	GParamSpec *pspec = g_object_class_find_property(klass, name);
	if (pspec || strchr(name, '_') == NULL)
		return pspec;
	char *canon = g_strdup(name);
	for (char *p = canon; *p; p++)
		if (*p == '_')
			*p = '-';
	pspec = g_object_class_find_property(klass, canon);
	g_free(canon);
	return pspec;
}

/* Adw attachment hook installed by libadwaita (adw_init). */
static DtkBuilderAttachChildFunc adw_attach_hook;

void dtk_builder_set_adw_attach_hook(DtkBuilderAttachChildFunc hook)
{
	adw_attach_hook = hook;
}

/* Type registration helper (defined at end of file). */

static gboolean builder_types_ready;
static gboolean builder_adw_tried;
static gboolean builder_sourceview_tried;

static void builder_ensure_types(void)
{
	if (!builder_types_ready) {
		builder_types_ready = TRUE;
		dtk_gtk_register_builder_types();
	}
	if (!builder_adw_tried) {
		builder_adw_tried = TRUE;
		void (*adw_init_fn)(void) = (void (*)(void))dlsym(RTLD_DEFAULT, "adw_init");
		if (adw_init_fn)
			adw_init_fn();
	}
	if (!builder_sourceview_tried) {
		builder_sourceview_tried = TRUE;
		void (*source_init_fn)(void) =
			(void (*)(void))dlsym(RTLD_DEFAULT, "gtk_source_init");
		if (source_init_fn)
			source_init_fn();
	}
}

static char *builder_camel_to_snake(const char *name)
{
	GString *out = g_string_new(NULL);
	for (const char *p = name; *p; p++) {
		if (p > name && g_ascii_isupper(*p) &&
		    (g_ascii_islower(p[-1]) ||
		     (p[1] && g_ascii_islower(p[1]))))
			g_string_append_c(out, '_');
		g_string_append_c(out, g_ascii_tolower(*p));
	}
	return g_string_free(out, FALSE);
}

static GType builder_lookup_type_impl(const char *type_name)
{
	if (!type_name || !*type_name)
		return G_TYPE_INVALID;
	if (strcmp(type_name, "gchararray") == 0)
		return G_TYPE_STRING;
	if (strcmp(type_name, "gboolean") == 0)
		return G_TYPE_BOOLEAN;
	if (strcmp(type_name, "gdouble") == 0)
		return G_TYPE_DOUBLE;
	if (strcmp(type_name, "gfloat") == 0)
		return G_TYPE_FLOAT;
	if (strcmp(type_name, "gint") == 0 || strcmp(type_name, "gint32") == 0)
		return G_TYPE_INT;
	if (strcmp(type_name, "guint") == 0 || strcmp(type_name, "guint32") == 0)
		return G_TYPE_UINT;
	if (strcmp(type_name, "gint64") == 0)
		return G_TYPE_INT64;
	if (strcmp(type_name, "guint64") == 0)
		return G_TYPE_UINT64;
	builder_ensure_types();
	GType type = g_type_from_name(type_name);
	if (type != G_TYPE_INVALID)
		return type;
	/* Try the conventional *_get_type() symbol for external libraries
	 * (Pango, GDK, GIO, libadwaita) that register their types lazily. */
	char *snake = builder_camel_to_snake(type_name);
	char *symbol = g_strconcat(snake, "_get_type", NULL);
	typedef GType (*GetTypeFunc)(void);
	GetTypeFunc fn = (GetTypeFunc)(void (*)(void))dlsym(RTLD_DEFAULT, symbol);
	if (fn)
		type = fn();
	g_free(symbol);
	g_free(snake);
	if (type == G_TYPE_INVALID) {
		if (strcmp(type_name, "PangoAttrList") == 0)
			type = dtk_pango_attr_list_get_type();
		else if (strcmp(type_name, "PangoFontDescription") == 0)
			type = dtk_pango_font_description_get_type();
		else if (strcmp(type_name, "PangoFontFamily") == 0)
			type = dtk_pango_font_family_get_type();
	}
	return type;
}

GType dtk_builder_lookup_type_name(GtkBuilder *builder, const char *type_name)
{
	(void)builder;
	return builder_lookup_type_impl(type_name);
}

GType gtk_builder_get_type_from_name(GtkBuilder *builder, const char *type_name)
{
	return dtk_builder_lookup_type_name(builder, type_name);
}

GtkBuilderScope *gtk_builder_get_scope(GtkBuilder *builder)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), NULL);
	return builder->scope;
}

void gtk_builder_set_scope(GtkBuilder *builder, GtkBuilderScope *scope)
{
	g_return_if_fail(GTK_IS_BUILDER(builder));
	if (builder->scope == scope)
		return;
	g_clear_object(&builder->scope);
	if (scope)
		builder->scope = g_object_ref(scope);
}

static GObject *builder_lookup_object(GtkBuilder *builder, const char *name)
{
	if (!builder || !name || !*name)
		return NULL;
	GObject *object = g_hash_table_lookup(builder->objects, name);
	if (object)
		return object;
	GObject *template_object = builder->template_object ?
		builder->template_object :
		(builder->template_widget ? G_OBJECT(builder->template_widget) : NULL);
	if (builder->template_mode && template_object) {
		if (strcmp(name, "object") == 0)
			return template_object;
		for (GType t = G_OBJECT_TYPE(template_object); t; t = g_type_parent(t)) {
			const char *tn = g_type_name(t);
			if (tn && strcmp(tn, name) == 0)
				return template_object;
		}
	}
	return NULL;
}

static void builder_track_object(GtkBuilder *builder, GObject *object, const char *id)
{
	if (!object)
		return;
	if (g_object_is_floating(object))
		g_object_ref_sink(object);
	g_ptr_array_add(builder->owned_objects, object);
	if (id && *id) {
		if (g_hash_table_contains(builder->objects, id))
			g_warning("GtkBuilder: duplicate object id '%s'", id);
		g_hash_table_replace(builder->objects, g_strdup(id), object);
		if (builder->template_mode && builder->template_widget &&
		    GTK_IS_WIDGET(object))
			dtk_widget_template_child_register(builder->template_widget, id,
							  (GtkWidget *)object);
	}
}

static void signal_record_free(gpointer data)
{
	SignalRecord *rec = data;
	if (!rec)
		return;
	g_free(rec->signal_name);
	g_free(rec->handler_name);
	g_free(rec->connect_object_name);
	g_free(rec);
}

static void binding_record_free(gpointer data)
{
	BindingRecord *rec = data;
	if (!rec)
		return;
	g_free(rec->property_name);
	g_free(rec->source_name);
	g_free(rec->source_property);
	g_free(rec);
}

/* Builder-owned property binding that skips setting the target when the
 * transformed value is already equal. GObject auto-notifies non-
 * EXPLICIT_NOTIFY properties on every g_object_set_property(), so system
 * GBinding would re-notify unchanged target properties and re-run Vala
 * construct handlers when template source properties are re-notified. */
typedef struct {
	GObject *source; /* unowned */
	GObject *target; /* unowned */
	char *source_property;
	char *target_property;
	GBindingFlags flags;
	gulong source_handler;
	gulong target_handler;
	gboolean updating;
} BuilderBinding;

static gboolean builder_binding_values_equal(const GValue *a, const GValue *b)
{
	if (G_VALUE_TYPE(a) != G_VALUE_TYPE(b))
		return FALSE;
	switch (G_TYPE_FUNDAMENTAL(G_VALUE_TYPE(a))) {
	case G_TYPE_BOOLEAN:
		return g_value_get_boolean(a) == g_value_get_boolean(b);
	case G_TYPE_CHAR:
		return g_value_get_char(a) == g_value_get_char(b);
	case G_TYPE_UCHAR:
		return g_value_get_uchar(a) == g_value_get_uchar(b);
	case G_TYPE_INT:
		return g_value_get_int(a) == g_value_get_int(b);
	case G_TYPE_UINT:
		return g_value_get_uint(a) == g_value_get_uint(b);
	case G_TYPE_LONG:
		return g_value_get_long(a) == g_value_get_long(b);
	case G_TYPE_ULONG:
		return g_value_get_ulong(a) == g_value_get_ulong(b);
	case G_TYPE_INT64:
		return g_value_get_int64(a) == g_value_get_int64(b);
	case G_TYPE_UINT64:
		return g_value_get_uint64(a) == g_value_get_uint64(b);
	case G_TYPE_FLOAT:
		return g_value_get_float(a) == g_value_get_float(b);
	case G_TYPE_DOUBLE:
		return g_value_get_double(a) == g_value_get_double(b);
	case G_TYPE_ENUM:
		return g_value_get_enum(a) == g_value_get_enum(b);
	case G_TYPE_FLAGS:
		return g_value_get_flags(a) == g_value_get_flags(b);
	case G_TYPE_STRING:
		return g_strcmp0(g_value_get_string(a), g_value_get_string(b)) == 0;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE:
		return g_value_get_object(a) == g_value_get_object(b);
	case G_TYPE_BOXED:
	case G_TYPE_POINTER:
	case G_TYPE_VARIANT:
		return g_value_get_boxed(a) == g_value_get_boxed(b);
	default:
		return FALSE;
	}
}

static void builder_binding_update(BuilderBinding *binding, gboolean source_to_target)
{
	if (!binding || binding->updating)
		return;
	GObject *from = source_to_target ? binding->source : binding->target;
	GObject *to = source_to_target ? binding->target : binding->source;
	const char *from_prop = source_to_target ? binding->source_property :
						  binding->target_property;
	const char *to_prop = source_to_target ? binding->target_property :
						binding->source_property;
	if (!from || !to || !from_prop || !to_prop)
		return;
	GParamSpec *from_pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(from),
							      from_prop);
	GParamSpec *to_pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(to), to_prop);
	if (!from_pspec || !to_pspec)
		return;
	GValue from_value = G_VALUE_INIT;
	GValue to_value = G_VALUE_INIT;
	GValue old_value = G_VALUE_INIT;
	g_value_init(&from_value, from_pspec->value_type);
	g_value_init(&to_value, to_pspec->value_type);
	g_value_init(&old_value, to_pspec->value_type);
	g_object_get_property(from, from_prop, &from_value);
	g_object_get_property(to, to_prop, &old_value);
	gboolean ok = TRUE;
	if ((binding->flags & G_BINDING_INVERT_BOOLEAN) &&
	    from_value.g_type == G_TYPE_BOOLEAN && to_pspec->value_type == G_TYPE_BOOLEAN) {
		g_value_set_boolean(&to_value, !g_value_get_boolean(&from_value));
	} else if (from_value.g_type == to_pspec->value_type) {
		g_value_copy(&from_value, &to_value);
	} else if (g_value_type_compatible(from_value.g_type, to_pspec->value_type)) {
		g_value_copy(&from_value, &to_value);
	} else if (!g_value_transform(&from_value, &to_value)) {
		ok = FALSE;
	}
	if (ok && !builder_binding_values_equal(&old_value, &to_value)) {
		binding->updating = TRUE;
		g_object_set_property(to, to_prop, &to_value);
		binding->updating = FALSE;
	}
	g_value_unset(&from_value);
	g_value_unset(&to_value);
	g_value_unset(&old_value);
}

static void builder_binding_source_notify(GObject *source, GParamSpec *pspec, gpointer data)
{
	(void)source;
	(void)pspec;
	BuilderBinding *binding = data;
	builder_binding_update(binding, TRUE);
}

static void builder_binding_target_notify(GObject *target, GParamSpec *pspec, gpointer data)
{
	(void)target;
	(void)pspec;
	BuilderBinding *binding = data;
	if (binding->flags & G_BINDING_BIDIRECTIONAL)
		builder_binding_update(binding, FALSE);
}

static void builder_binding_free(BuilderBinding *binding)
{
	if (!binding)
		return;
	g_free(binding->source_property);
	g_free(binding->target_property);
	g_free(binding);
}

static void builder_binding_weak_notify(gpointer data, GObject *where)
{
	BuilderBinding *binding = data;
	if (binding->source == where) {
		if (binding->target && binding->target_handler) {
			g_signal_handler_disconnect(binding->target, binding->target_handler);
			binding->target_handler = 0;
		}
		binding->source = NULL;
	} else if (binding->target == where) {
		if (binding->source && binding->source_handler) {
			g_signal_handler_disconnect(binding->source, binding->source_handler);
			binding->source_handler = 0;
		}
		binding->target = NULL;
	}
	if (!binding->source && !binding->target)
		builder_binding_free(binding);
}

static void builder_bind_property(GObject *source, const char *source_property,
				  GObject *target, const char *target_property,
				  GBindingFlags flags)
{
	if (!source || !target || !source_property || !target_property)
		return;
	if (!g_object_class_find_property(G_OBJECT_GET_CLASS(source), source_property) ||
	    !g_object_class_find_property(G_OBJECT_GET_CLASS(target), target_property))
		return;
	BuilderBinding *binding = g_new0(BuilderBinding, 1);
	binding->source = source;
	binding->target = target;
	binding->source_property = g_strdup(source_property);
	binding->target_property = g_strdup(target_property);
	binding->flags = flags;
	g_object_weak_ref(source, builder_binding_weak_notify, binding);
	g_object_weak_ref(target, builder_binding_weak_notify, binding);
	char *src_signal = g_strconcat("notify::", source_property, NULL);
	char *tgt_signal = g_strconcat("notify::", target_property, NULL);
	binding->source_handler = g_signal_connect_data(source, src_signal,
						       G_CALLBACK(builder_binding_source_notify),
						       binding, NULL, 0);
	if (flags & G_BINDING_BIDIRECTIONAL)
		binding->target_handler = g_signal_connect_data(
			target, tgt_signal, G_CALLBACK(builder_binding_target_notify),
			binding, NULL, 0);
	g_free(src_signal);
	g_free(tgt_signal);
	if (flags & G_BINDING_SYNC_CREATE)
		builder_binding_update(binding, TRUE);
}

static void delayed_property_free(gpointer data)
{
	DelayedProperty *rec = data;
	if (!rec)
		return;
	g_free(rec->property_name);
	g_free(rec->value);
	g_free(rec);
}

static void delayed_setter_free(gpointer data)
{
	DelayedSetter *rec = data;
	if (!rec)
		return;
	g_free(rec->object_name);
	g_free(rec->property_name);
	g_free(rec->value);
	g_free(rec);
}

static void delayed_widget_group_free(gpointer data)
{
	DelayedWidgetGroup *rec = data;
	if (!rec)
		return;
	g_free(rec->widget_name);
	g_free(rec);
}

static void gtk_builder_dispose(GObject *object)
{
	GtkBuilder *builder = GTK_BUILDER(object);
	if (builder->pending_signals) {
		g_slist_free_full(builder->pending_signals, signal_record_free);
		builder->pending_signals = NULL;
	}
	if (builder->pending_bindings) {
		g_slist_free_full(builder->pending_bindings, binding_record_free);
		builder->pending_bindings = NULL;
	}
	g_clear_object(&builder->current_object);
	G_OBJECT_CLASS(gtk_builder_parent_class)->dispose(object);
}

static void gtk_builder_finalize(GObject *object)
{
	GtkBuilder *builder = GTK_BUILDER(object);
	g_clear_object(&builder->scope);
	if (builder->expr_bindings)
		g_ptr_array_free(builder->expr_bindings, TRUE);
	builder->expr_bindings = NULL;
	if (builder->objects)
		g_hash_table_destroy(builder->objects);
	if (builder->owned_objects)
		g_ptr_array_free(builder->owned_objects, TRUE);
	if (builder->callbacks)
		g_hash_table_destroy(builder->callbacks);
	if (builder->signals)
		g_ptr_array_free(builder->signals, TRUE);
	if (builder->bindings)
		g_ptr_array_free(builder->bindings, TRUE);
	if (builder->delayed_properties)
		g_ptr_array_free(builder->delayed_properties, TRUE);
	if (builder->delayed_setters)
		g_ptr_array_free(builder->delayed_setters, TRUE);
	if (builder->delayed_widgets)
		g_ptr_array_free(builder->delayed_widgets, TRUE);
	g_free(builder->translation_domain);
	G_OBJECT_CLASS(gtk_builder_parent_class)->finalize(object);
}

static void gtk_builder_class_init(GtkBuilderClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_builder_dispose;
	G_OBJECT_CLASS(klass)->finalize = gtk_builder_finalize;
}

static void gtk_builder_init(GtkBuilder *self)
{
	self->objects = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	self->owned_objects = g_ptr_array_new_with_free_func((GDestroyNotify)g_object_unref);
	self->callbacks = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	self->signals = g_ptr_array_new_with_free_func(signal_record_free);
	self->bindings = g_ptr_array_new_with_free_func(binding_record_free);
	self->delayed_properties = g_ptr_array_new_with_free_func(delayed_property_free);
	self->delayed_setters = g_ptr_array_new_with_free_func(delayed_setter_free);
	self->delayed_widgets = g_ptr_array_new_with_free_func(delayed_widget_group_free);
	self->expr_bindings = g_ptr_array_new_with_free_func(expr_binding_record_free);
}

GQuark gtk_builder_error_quark(void)
{
	static GQuark quark;
	if (!quark)
		quark = g_quark_from_static_string("gtk-builder-error-quark");
	return quark;
}

/* ------------------------------------------------------------------ */
/* Value conversion                                                    */
/* ------------------------------------------------------------------ */

static gboolean parse_bool(const char *text, gboolean *out)
{
	return dtk_ui_parse_bool(text, out);
}

static gboolean parse_int_value(const char *text, gint64 *out)
{
	return dtk_ui_parse_int_value(text, out);
}

static gboolean parse_uint_value(const char *text, guint64 *out)
{
	return dtk_ui_parse_uint_value(text, out);
}

static GVariant *parse_variant_text(const char *text);

static gboolean builder_parse_scalar_type(GtkBuilder *builder, GType type,
					  const char *text, GValue *value, GError **error)
{
	g_value_init(value, type);
	if (type == G_TYPE_BYTES) {
		const char *bytes = text ? text : "";
		g_value_take_boxed(value, g_bytes_new(bytes, strlen(bytes)));
		return TRUE;
	}
	if (type == G_TYPE_GTYPE) {
		GType t = gtk_builder_get_type_from_name(builder, text ? text : "");
		if (t == G_TYPE_INVALID) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Invalid GType '%s'", text ? text : "");
			return FALSE;
		}
		g_value_set_gtype(value, t);
		return TRUE;
	}
	GType fundamental = g_type_fundamental(type);
	switch (fundamental) {
	case G_TYPE_STRING:
		g_value_set_string(value, text ? text : "");
		return TRUE;
	case G_TYPE_BOOLEAN: {
		gboolean b = FALSE;
		if (!parse_bool(text, &b)) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse boolean '%s'", text ? text : "");
			return FALSE;
		}
		g_value_set_boolean(value, b);
		return TRUE;
	}
	case G_TYPE_INT:
	case G_TYPE_UINT:
	case G_TYPE_INT64:
	case G_TYPE_UINT64: {
		gint64 iv = 0;
		guint64 uv = 0;
		gboolean neg = text && text[0] == '-';
		if (!(neg ? parse_int_value(text, &iv) : parse_uint_value(text, &uv))) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse integer '%s'", text ? text : "");
			return FALSE;
		}
		if (!neg)
			iv = (gint64)uv;
		if (fundamental == G_TYPE_INT)
			g_value_set_int(value, (gint)iv);
		else if (fundamental == G_TYPE_UINT)
			g_value_set_uint(value, (guint)iv);
		else if (fundamental == G_TYPE_INT64)
			g_value_set_int64(value, iv);
		else
			g_value_set_uint64(value, (guint64)iv);
		return TRUE;
	}
	case G_TYPE_DOUBLE:
	case G_TYPE_FLOAT: {
		char *end = NULL;
		double d = g_ascii_strtod(text ? text : "", &end);
		if (!text || end == text) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse number '%s'", text ? text : "");
			return FALSE;
		}
		if (fundamental == G_TYPE_DOUBLE)
			g_value_set_double(value, d);
		else
			g_value_set_float(value, (float)d);
		return TRUE;
	}
	case G_TYPE_ENUM: {
		GEnumClass *ec = g_type_class_ref(type);
		if (ec) {
			GEnumValue *ev = g_enum_get_value_by_nick(ec, text);
			if (!ev)
				ev = g_enum_get_value_by_name(ec, text);
			if (ev) {
				g_value_set_enum(value, ev->value);
				g_type_class_unref(ec);
				return TRUE;
			}
			g_type_class_unref(ec);
		}
		gint64 iv = 0;
		if (parse_int_value(text, &iv)) {
			g_value_set_enum(value, (gint)iv);
			return TRUE;
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Could not parse enum '%s'", text ? text : "");
		return FALSE;
	}
	case G_TYPE_FLAGS: {
		GFlagsClass *fc = g_type_class_ref(type);
		guint flags = 0;
		gboolean ok = fc != NULL;
		if (fc && text && *text) {
			char **parts = g_strsplit(text, "|", -1);
			for (guint i = 0; parts[i]; i++) {
				char *w = g_strstrip(g_strdup(parts[i]));
				if (*w) {
					GFlagsValue *fv = NULL;
					for (guint j = 0; j < fc->n_values; j++) {
						if (g_ascii_strcasecmp(fc->values[j].value_nick, w) == 0 ||
						    g_ascii_strcasecmp(fc->values[j].value_name, w) == 0) {
							fv = &fc->values[j];
							break;
						}
					}
					if (fv) {
						flags |= fv->value;
					} else {
						gint64 n = 0;
						if (parse_int_value(w, &n))
							flags |= (guint)n;
						else
							ok = FALSE;
					}
				}
				g_free(w);
			}
			g_strfreev(parts);
		}
		if (fc)
			g_type_class_unref(fc);
		if (ok) {
			g_value_set_flags(value, flags);
			return TRUE;
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Could not parse flags '%s'", text ? text : "");
		return FALSE;
	}
	case G_TYPE_VARIANT: {
		GVariant *variant = parse_variant_text(text);
		if (!variant) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse variant '%s'", text ? text : "");
			return FALSE;
		}
		g_value_take_variant(value, variant);
		return TRUE;
	}
	default:
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Unsupported construct-only property type %s",
			    g_type_name(type));
		return FALSE;
	}
}

static gboolean parse_word_enum(const char *property_name, const char *text, int *out)
{
	return dtk_ui_lookup_word_enum(property_name, text, out);
}

static guint parse_input_hints(const char *text)
{
	return dtk_ui_parse_input_hints(text);
}

static GVariant *parse_variant_text(const char *text)
{
	if (!text)
		return NULL;
	gchar *s = g_strstrip(g_strdup(text));
	GVariant *v = NULL;
	if (*s) {
		GError *error = NULL;
		v = g_variant_parse(NULL, s, NULL, NULL, &error);
		if (!v) {
			g_clear_error(&error);
			char *end = NULL;
			gint64 n = g_ascii_strtoll(s, &end, 0);
			if (end != s && *end == '\0')
				v = g_variant_new_int32((gint32)n);
			else if (g_str_has_prefix(s, "'") && strlen(s) >= 2)
				v = g_variant_new_string(g_strndup(s + 1, strlen(s) - 2));
			else if (g_str_has_prefix(s, "\"") && strlen(s) >= 2)
				v = g_variant_new_string(g_strndup(s + 1, strlen(s) - 2));
			else
				v = g_variant_new_string(s);
		}
	}
	g_free(s);
	return v;
}

typedef gpointer (*DtkCondParseFunc)(const char *);
typedef void (*DtkAddSetterFunc)(gpointer, GObject *, const char *, const GValue *);

static gboolean builder_set_int_bits(GType fundamental, guint64 bits, GValue *value)
{
	switch (fundamental) {
	case G_TYPE_CHAR:
		g_value_set_char(value, (gchar)(gint64)bits);
		return TRUE;
	case G_TYPE_UCHAR:
		g_value_set_uchar(value, (guchar)bits);
		return TRUE;
	case G_TYPE_INT:
		g_value_set_int(value, (gint)(gint64)bits);
		return TRUE;
	case G_TYPE_UINT:
		g_value_set_uint(value, (guint)bits);
		return TRUE;
	case G_TYPE_LONG:
		g_value_set_long(value, (glong)(gint64)bits);
		return TRUE;
	case G_TYPE_ULONG:
		g_value_set_ulong(value, (gulong)bits);
		return TRUE;
	case G_TYPE_INT64:
		g_value_set_int64(value, (gint64)bits);
		return TRUE;
	case G_TYPE_UINT64:
		g_value_set_uint64(value, bits);
		return TRUE;
	default:
		return FALSE;
	}
}

static gboolean builder_parse_typed_value(GtkBuilder *builder, GParamSpec *pspec,
					  const DtkUiBinary *bin, const DtkUiValueInfo *v,
					  const char *text, GValue *value, GError **error,
					  gboolean *handled)
{
	(void)text;
	(void)bin;
	*handled = FALSE;
	GType type = pspec->value_type;
	const char *name = pspec->name;
	GType fundamental = g_type_fundamental(type);
	switch (v->kind) {
	case DTK_UI_VALUE_STRING:
		if (fundamental == G_TYPE_STRING) {
			g_value_init(value, type);
			g_value_set_string(value, v->raw ? v->raw : "");
			*handled = TRUE;
			return TRUE;
		}
		return FALSE;
	case DTK_UI_VALUE_BOOL:
		if (type == G_TYPE_BOOLEAN) {
			g_value_init(value, type);
			g_value_set_boolean(value, v->num != 0);
			*handled = TRUE;
			return TRUE;
		}
		return FALSE;
	case DTK_UI_VALUE_INT:
	case DTK_UI_VALUE_UINT:
	case DTK_UI_VALUE_INT64:
	case DTK_UI_VALUE_UINT64:
		if (fundamental == G_TYPE_INT || fundamental == G_TYPE_UINT ||
		    fundamental == G_TYPE_INT64 || fundamental == G_TYPE_UINT64 ||
		    fundamental == G_TYPE_LONG || fundamental == G_TYPE_ULONG ||
		    fundamental == G_TYPE_CHAR || fundamental == G_TYPE_UCHAR) {
			g_value_init(value, type);
			if (!builder_set_int_bits(fundamental, v->num, value)) {
				g_value_unset(value);
				return FALSE;
			}
			*handled = TRUE;
			return TRUE;
		}
		return FALSE;
	case DTK_UI_VALUE_DOUBLE:
	case DTK_UI_VALUE_FLOAT: {
		double d = 0;
		memcpy(&d, &v->num, sizeof(d));
		if (fundamental == G_TYPE_DOUBLE) {
			g_value_init(value, type);
			g_value_set_double(value, d);
			*handled = TRUE;
			return TRUE;
		}
		if (fundamental == G_TYPE_FLOAT) {
			g_value_init(value, type);
			g_value_set_float(value, (float)d);
			*handled = TRUE;
			return TRUE;
		}
		return FALSE;
	}
	case DTK_UI_VALUE_ENUM:
		if (fundamental == G_TYPE_ENUM) {
			g_value_init(value, type);
			gboolean found = FALSE;
			GEnumClass *ec = g_type_class_ref(type);
			if (ec) {
				const char *word = v->s_a ? v->s_a : (v->raw ? v->raw : "");
				GEnumValue *ev = g_enum_get_value_by_nick(ec, word);
				if (!ev)
					ev = g_enum_get_value_by_name(ec, word);
				if (ev) {
					g_value_set_enum(value, ev->value);
					found = TRUE;
				}
				g_type_class_unref(ec);
			}
			if (!found && (v->flags & DTK_UI_VALUE_FLAG_ENUM_HINT)) {
				g_value_set_enum(value, (gint)v->b);
				found = TRUE;
			}
			if (!found && v->raw) {
				gint64 iv = 0;
				if (parse_int_value(v->raw, &iv)) {
					g_value_set_enum(value, (gint)iv);
					found = TRUE;
				} else {
					int word = 0;
					if (parse_word_enum(name, v->raw, &word)) {
						g_value_set_enum(value, word);
						found = TRUE;
					}
				}
			}
			if (found) {
				*handled = TRUE;
				return TRUE;
			}
			g_value_unset(value);
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse enum '%s' for %s",
				    v->raw ? v->raw : "", name);
			*handled = TRUE;
			return FALSE;
		}
		if (fundamental == G_TYPE_INT || fundamental == G_TYPE_UINT ||
		    fundamental == G_TYPE_INT64 || fundamental == G_TYPE_UINT64 ||
		    fundamental == G_TYPE_LONG || fundamental == G_TYPE_ULONG) {
			if (v->flags & DTK_UI_VALUE_FLAG_ENUM_HINT) {
				g_value_init(value, type);
				builder_set_int_bits(fundamental, v->b, value);
				*handled = TRUE;
				return TRUE;
			}
			return FALSE;
		}
		return FALSE;
	case DTK_UI_VALUE_FLAGS:
		if (g_strcmp0(name, "input-hints") == 0) {
			g_value_init(value, type);
			if (fundamental == G_TYPE_FLAGS)
				g_value_set_flags(value, (guint)v->b);
			else
				g_value_set_int(value, (gint)v->b);
			*handled = TRUE;
			return TRUE;
		}
		if (fundamental == G_TYPE_FLAGS &&
		    (v->flags & DTK_UI_VALUE_FLAG_FLAGS_HINT)) {
			g_value_init(value, type);
			g_value_set_flags(value, (guint)v->b);
			*handled = TRUE;
			return TRUE;
		}
		return FALSE;
	case DTK_UI_VALUE_OBJECT_REF:
		if (builder_is_object_type(type)) {
			if (g_type_is_a(type, GTK_TYPE_SHORTCUT_TRIGGER) ||
			    g_type_is_a(type, GTK_TYPE_SHORTCUT_ACTION))
				return FALSE;
			g_value_init(value, type);
			GObject *target = builder_lookup_object(builder, v->raw);
			if (target) {
				g_value_set_object(value, target);
				*handled = TRUE;
				return TRUE;
			}
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_ID,
				    "Could not find object '%s' for property '%s'",
				    v->raw ? v->raw : "", name);
			*handled = TRUE;
			return FALSE;
		}
		return FALSE;
	case DTK_UI_VALUE_BOXED_COLOR: {
		const char *tn = g_type_name(type);
		if (tn && strcmp(tn, "GdkRGBA") == 0) {
			guint32 argb = (guint32)v->num;
			GdkRGBA rgba;
			rgba.red = (float)((argb >> 16) & 0xff) / 255.0f;
			rgba.green = (float)((argb >> 8) & 0xff) / 255.0f;
			rgba.blue = (float)(argb & 0xff) / 255.0f;
			rgba.alpha = (float)((argb >> 24) & 0xff) / 255.0f;
			g_value_init(value, type);
			g_value_set_boxed(value, &rgba);
			*handled = TRUE;
			return TRUE;
		}
		return FALSE;
	}
	default:
		return FALSE;
	}
}


static gboolean builder_parse_scalar(GtkBuilder *builder, GObject *object,
				     GParamSpec *pspec, const char *text, GValue *value,
				     GError **error)
{
	const char *name = pspec->name;
	GType type = pspec->value_type;
	(void)object;
	g_value_init(value, type);
	if (type == G_TYPE_GTYPE) {
		GType t = g_type_from_name(text);
		if (t == G_TYPE_INVALID) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Invalid GType '%s'", text ? text : "");
			return FALSE;
		}
		g_value_set_gtype(value, t);
		return TRUE;
	}
	if (g_strcmp0(name, "action-target") == 0) {
		GVariant *variant = parse_variant_text(text);
		if (!variant) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse action-target '%s'", text);
			return FALSE;
		}
		if (type == G_TYPE_VARIANT)
			g_value_take_variant(value, variant);
		else
			g_value_take_boxed(value, variant);
		return TRUE;
	}
	if (g_strcmp0(name, "input-hints") == 0) {
		if (g_type_fundamental(type) == G_TYPE_FLAGS)
			g_value_set_flags(value, parse_input_hints(text));
		else
			g_value_set_int(value, (int)parse_input_hints(text));
		return TRUE;
	}
	GType fundamental = g_type_fundamental(type);
	switch (fundamental) {
	case G_TYPE_STRING:
		g_value_set_string(value, text ? text : "");
		return TRUE;
	case G_TYPE_BOOLEAN: {
		gboolean b = FALSE;
		if (!parse_bool(text, &b)) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse boolean '%s' for %s", text, name);
			return FALSE;
		}
		g_value_set_boolean(value, b);
		return TRUE;
	}
	case G_TYPE_CHAR:
	case G_TYPE_UCHAR:
	case G_TYPE_INT:
	case G_TYPE_UINT:
	case G_TYPE_LONG:
	case G_TYPE_ULONG:
	case G_TYPE_INT64:
	case G_TYPE_UINT64: {
		gint64 iv = 0;
		guint64 uv = 0;
		gboolean neg = text && text[0] == '-';
		if (neg ? parse_int_value(text, &iv) : parse_uint_value(text, &uv)) {
			if (!neg)
				iv = (gint64)uv;
			if (fundamental == G_TYPE_CHAR)
				g_value_set_char(value, (gchar)iv);
			else if (fundamental == G_TYPE_UCHAR)
				g_value_set_uchar(value, (guchar)iv);
			else if (fundamental == G_TYPE_INT)
				g_value_set_int(value, (gint)iv);
			else if (fundamental == G_TYPE_UINT)
				g_value_set_uint(value, (guint)iv);
			else if (fundamental == G_TYPE_LONG)
				g_value_set_long(value, (glong)iv);
			else if (fundamental == G_TYPE_ULONG)
				g_value_set_ulong(value, (gulong)iv);
			else if (fundamental == G_TYPE_INT64)
				g_value_set_int64(value, iv);
			else
				g_value_set_uint64(value, (guint64)iv);
			return TRUE;
		}
		int word = 0;
		if (parse_word_enum(name, text, &word)) {
			g_value_set_int(value, word);
			return TRUE;
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Could not parse integer '%s' for %s", text ? text : "", name);
		return FALSE;
	}
	case G_TYPE_FLOAT:
	case G_TYPE_DOUBLE: {
		char *end = NULL;
		double d = g_ascii_strtod(text ? text : "", &end);
		if (!text || end == text) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse number '%s' for %s", text ? text : "",
				    name);
			return FALSE;
		}
		if (fundamental == G_TYPE_FLOAT)
			g_value_set_float(value, (float)d);
		else
			g_value_set_double(value, d);
		return TRUE;
	}
	case G_TYPE_ENUM: {
		GEnumClass *ec = g_type_class_ref(type);
		if (ec) {
			GEnumValue *ev = g_enum_get_value_by_nick(ec, text);
			if (!ev)
				ev = g_enum_get_value_by_name(ec, text);
			if (ev) {
				g_value_set_enum(value, ev->value);
				g_type_class_unref(ec);
				return TRUE;
			}
			g_type_class_unref(ec);
		}
		gint64 iv = 0;
		if (parse_int_value(text, &iv)) {
			g_value_set_enum(value, (gint)iv);
			return TRUE;
		}
		int word = 0;
		if (parse_word_enum(name, text, &word)) {
			g_value_set_enum(value, word);
			return TRUE;
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Could not parse enum '%s' for %s", text ? text : "", name);
		return FALSE;
	}
	case G_TYPE_FLAGS: {
		gint64 iv = 0;
		if (parse_int_value(text, &iv)) {
			g_value_set_flags(value, (guint)iv);
			return TRUE;
		}
		GFlagsClass *fc = g_type_class_ref(type);
		guint flags = 0;
		gboolean ok = FALSE;
		if (fc && text && *text) {
			char **parts = g_strsplit(text, "|", -1);
			ok = TRUE;
			for (guint i = 0; parts[i]; i++) {
				char *w = g_strstrip(g_strdup(parts[i]));
				if (!*w) {
					g_free(w);
					continue;
				}
				GFlagsValue *fv = NULL;
				for (guint j = 0; j < fc->n_values; j++) {
					if (g_ascii_strcasecmp(fc->values[j].value_nick, w) == 0 ||
					    g_ascii_strcasecmp(fc->values[j].value_name, w) == 0) {
						fv = &fc->values[j];
						break;
					}
				}
				if (fv) {
					flags |= fv->value;
				} else {
					gint64 n = 0;
					if (parse_int_value(w, &n))
						flags |= (guint)n;
					else
						ok = FALSE;
				}
				g_free(w);
			}
			g_strfreev(parts);
		}
		if (fc)
			g_type_class_unref(fc);
		if (ok) {
			g_value_set_flags(value, flags);
			return TRUE;
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Could not parse flags '%s' for %s", text ? text : "", name);
		return FALSE;
	}
	case G_TYPE_VARIANT: {
		GVariant *variant = parse_variant_text(text);
		if (!variant) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not parse variant '%s'", text ? text : "");
			return FALSE;
		}
		g_value_take_variant(value, variant);
		return TRUE;
	}
	case G_TYPE_BOXED: {
		const char *type_name = g_type_name(type);
		if (strcmp(type_name, "AdwBreakpointCondition") == 0) {
			DtkCondParseFunc parse_fn =
				(DtkCondParseFunc)dlsym(RTLD_DEFAULT,
							 "adw_breakpoint_condition_parse");
			if (parse_fn) {
				gpointer cond = parse_fn(text);
				if (cond) {
					g_value_take_boxed(value, cond);
					return TRUE;
				}
			}
		}
		/* GdkRGBA and other boxed values are parsed as text if possible. */
		if (strcmp(type_name, "GdkRGBA") == 0) {
			GdkRGBA rgba;
			if (gdk_rgba_parse(&rgba, text)) {
				g_value_set_boxed(value, &rgba);
				return TRUE;
			}
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Unsupported boxed value '%s' for %s", text ? text : "", name);
		return FALSE;
	}
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE: {
		if (g_type_is_a(type, GTK_TYPE_SHORTCUT_TRIGGER)) {
			GtkShortcutTrigger *trigger = gtk_shortcut_trigger_parse_string(text);
			if (trigger) {
				g_value_take_object(value, trigger);
				return TRUE;
			}
		}
		if (g_type_is_a(type, GTK_TYPE_SHORTCUT_ACTION)) {
			GtkShortcutAction *action = gtk_shortcut_action_parse_string(text);
			if (action) {
				g_value_take_object(value, action);
				return TRUE;
			}
		}
		GObject *target = builder_lookup_object(builder, text);
		if (target) {
			g_value_set_object(value, target);
			return TRUE;
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_ID,
			    "Could not find object '%s' for property '%s'", text ? text : "",
			    name);
		return FALSE;
	}
	default:
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TYPE,
			    "Unsupported property type %s for %s", g_type_name(type), name);
		return FALSE;
	}
}

static gboolean builder_set_property(GtkBuilder *builder, GObject *object,
				     const char *property_name, XmlNode *prop_node,
				     const char *text, GError **error)
{
	GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(object), property_name);
	if (!pspec) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_PROPERTY,
			    "Object type '%s' has no property '%s'",
			    G_OBJECT_TYPE_NAME(object), property_name);
		return FALSE;
	}
	GValue value = G_VALUE_INIT;
	gboolean handled = FALSE;
	gboolean ok = FALSE;
	if (prop_node && prop_node->bin && prop_node->prop_index != DTK_UI_INDEX_NONE) {
		DtkUiValueInfo vi;
		if (dtk_ui_binary_value_info(prop_node->bin, prop_node->prop_index, &vi))
			ok = builder_parse_typed_value(builder, pspec, prop_node->bin, &vi,
						       text, &value, error, &handled);
	}
	if (!handled)
		ok = builder_parse_scalar(builder, object, pspec, text, &value, error);
	if (!ok) {
		if (error && *error && g_error_matches(*error, GTK_BUILDER_ERROR,
						       GTK_BUILDER_ERROR_INVALID_ID)) {
			if (builder_is_object_type(pspec->value_type)) {
				g_clear_error(error);
				if (G_VALUE_TYPE(&value) != 0)
					g_value_unset(&value);
				DelayedProperty *rec = g_new0(DelayedProperty, 1);
				rec->object = object;
				rec->property_name = g_strdup(property_name);
				rec->value = g_strdup(text);
				g_ptr_array_add(builder->delayed_properties, rec);
				return TRUE;
			}
		}
		if (G_VALUE_TYPE(&value) != 0)
			g_value_unset(&value);
		return FALSE;
	}
	g_object_set_property(object, pspec->name, &value);
	if (G_VALUE_TYPE(&value) != 0)
		g_value_unset(&value);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Object construction                                                 */
/* ------------------------------------------------------------------ */

static GObject *builder_build_object(GtkBuilder *builder, XmlNode *node, GError **error);

static char *builder_prop_text(XmlNode *prop)
{
	return xml_text_dup(prop, TRUE);
}

static gboolean builder_apply_layout(GtkBuilder *builder, GtkWidget *parent,
				     GtkWidget *child, XmlNode *layout_node, GError **error)
{
	GtkLayoutManager *manager = gtk_widget_get_layout_manager(parent);
	if (!manager) {
		g_warning("GtkBuilder: layout on widget without layout manager (%s)",
			  G_OBJECT_TYPE_NAME(parent));
		return TRUE;
	}
	GtkLayoutChild *layout_child = gtk_layout_manager_get_layout_child(manager, child);
	if (!layout_child) {
		g_warning("GtkBuilder: no layout child for %s in %s",
			  G_OBJECT_TYPE_NAME(child), G_OBJECT_TYPE_NAME(parent));
		return TRUE;
	}
	for (guint i = 0; layout_node->children && i < layout_node->children->len; i++) {
		XmlNode *prop = g_ptr_array_index(layout_node->children, i);
		if (strcmp(prop->name, "property") != 0)
			continue;
		const char *name = xml_attr(prop, "name");
		if (!name)
			continue;
		char *text = builder_prop_text(prop);
		if (!builder_set_property(builder, G_OBJECT(layout_child), name, prop, text, error)) {
			g_free(text);
			return FALSE;
		}
		g_free(text);
	}
	return TRUE;
}

static gboolean builder_apply_style(GObject *object, XmlNode *style_node, GError **error)
{
	(void)error;
	if (!GTK_IS_WIDGET(object))
		return TRUE;
	for (guint i = 0; style_node->children && i < style_node->children->len; i++) {
		XmlNode *cls = g_ptr_array_index(style_node->children, i);
		if (strcmp(cls->name, "class") == 0) {
			const char *name = xml_attr(cls, "name");
			if (name && *name)
				gtk_widget_add_css_class(GTK_WIDGET(object), name);
		}
	}
	return TRUE;
}

static gboolean builder_apply_special_children(GtkBuilder *builder, GObject *object,
					       XmlNode *node, GError **error)
{
	(void)error;
	const char *type_name = G_OBJECT_TYPE_NAME(object);
	/* GtkStringList <items>. */
	if (strcmp(type_name, "GtkStringList") == 0) {
		XmlNode *items = xml_child(node, "items");
		if (items) {
			for (guint i = 0; items->children && i < items->children->len; i++) {
				XmlNode *item = g_ptr_array_index(items->children, i);
				if (strcmp(item->name, "item") != 0)
					continue;
				char *text = xml_text_dup(item, FALSE);
				gtk_string_list_append(GTK_STRING_LIST(object), text);
				g_free(text);
			}
		}
	}
	/* GtkSizeGroup <widgets><widget name="..."/></widgets>. */
	if (g_type_is_a(G_OBJECT_TYPE(object), GTK_TYPE_SIZE_GROUP)) {
		XmlNode *widgets = xml_child(node, "widgets");
		if (widgets) {
			for (guint i = 0; widgets->children && i < widgets->children->len; i++) {
				XmlNode *widget = g_ptr_array_index(widgets->children, i);
				if (strcmp(widget->name, "widget") != 0)
					continue;
				const char *wname = xml_attr(widget, "name");
				if (!wname || !*wname)
					continue;
				DelayedWidgetGroup *rec = g_new0(DelayedWidgetGroup, 1);
				rec->group = object;
				rec->widget_name = g_strdup(wname);
				g_ptr_array_add(builder->delayed_widgets, rec);
			}
		}
	}
	/* Pango text attributes <attributes><attribute name=... value=.../>. */
	if (GTK_IS_WIDGET(object)) {
		XmlNode *attrs = xml_child(node, "attributes");
		if (attrs) {
			guint n = 0;
			for (guint i = 0; attrs->children && i < attrs->children->len; i++) {
				XmlNode *a = g_ptr_array_index(attrs->children, i);
				if (strcmp(a->name, "attribute") == 0)
					n++;
			}
			if (n > 0) {
				const char **names = g_new0(const char *, n);
				const char **values = g_new0(const char *, n);
				guint k = 0;
				for (guint i = 0; attrs->children && i < attrs->children->len; i++) {
					XmlNode *a = g_ptr_array_index(attrs->children, i);
					if (strcmp(a->name, "attribute") != 0)
						continue;
					const char *an = xml_attr(a, "name");
					const char *av = xml_attr(a, "value");
					if (an && av) {
						names[k] = an;
						values[k] = av;
						k++;
					}
				}
				dtk_widget_apply_builder_attributes(GTK_WIDGET(object),
								    names, values, k);
				g_free(names);
				g_free(values);
			}
		}
	}
	/* Accessibility <accessibility><property name=...>. DTK's
	 * GtkAccessible::update_property is currently a safe no-op, but accept
	 * and forward label/description so compiled and XML sources match. */
	for (guint i = 0; node->children && i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, "accessibility") != 0)
			continue;
		for (guint j = 0; child->children && j < child->children->len; j++) {
			XmlNode *prop = g_ptr_array_index(child->children, j);
			if (strcmp(prop->name, "property") != 0)
				continue;
			const char *pn = xml_attr(prop, "name");
			if (!pn || !GTK_IS_ACCESSIBLE(object))
				continue;
			char *text = xml_text_dup(prop, FALSE);
			if (strcmp(pn, "label") == 0)
				gtk_accessible_update_property(GTK_ACCESSIBLE(object),
							       GTK_ACCESSIBLE_PROPERTY_LABEL,
							       text, -1);
			else if (strcmp(pn, "description") == 0)
				gtk_accessible_update_property(GTK_ACCESSIBLE(object),
							       GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
							       text, -1);
			g_free(text);
		}
	}
	/* AdwAlertDialog / AdwMessageDialog <responses><response ...>. */
	if ((strcmp(type_name, "AdwAlertDialog") == 0 ||
	     strcmp(type_name, "AdwMessageDialog") == 0)) {
		XmlNode *responses = xml_child(node, "responses");
		if (responses) {
			gboolean alert = strcmp(type_name, "AdwAlertDialog") == 0;
			typedef void (*AddResponseFunc)(GObject *, const char *,
							const char *);
			typedef void (*SetAppearanceFunc)(GObject *, const char *, int);
			AddResponseFunc add_response = (AddResponseFunc)(void (*)(void))
				dlsym(RTLD_DEFAULT, alert ?
					"adw_alert_dialog_add_response" :
					"adw_message_dialog_add_response");
			SetAppearanceFunc set_appearance =
				(SetAppearanceFunc)(void (*)(void))
				dlsym(RTLD_DEFAULT, alert ?
					"adw_alert_dialog_set_response_appearance" :
					"adw_message_dialog_set_response_appearance");
			for (guint i = 0; add_response && responses->children &&
			     i < responses->children->len; i++) {
				XmlNode *resp = g_ptr_array_index(responses->children, i);
				if (strcmp(resp->name, "response") != 0)
					continue;
				const char *id = xml_attr(resp, "id");
				if (!id || !*id)
					continue;
				char *label = xml_text_dup(resp, FALSE);
				add_response(object, id, label);
				const char *appearance = xml_attr(resp, "appearance");
				if (set_appearance && appearance) {
					int value = 0;
					if (strcmp(appearance, "suggested") == 0)
						value = 1;
					else if (strcmp(appearance, "destructive") == 0)
						value = 2;
					set_appearance(object, id, value);
				}
				g_free(label);
			}
		}
	}
	/* AdwBreakpoint <condition> and <setter>. */
	if (strcmp(type_name, "AdwBreakpoint") == 0) {
		for (guint i = 0; node->children && i < node->children->len; i++) {
			XmlNode *child = g_ptr_array_index(node->children, i);
			if (strcmp(child->name, "condition") == 0) {
				char *text = xml_text_dup(child, TRUE);
				GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(object), "condition");
				if (pspec) {
					GValue value = G_VALUE_INIT;
					g_value_init(&value, pspec->value_type);
					DtkCondParseFunc parse_fn = (DtkCondParseFunc)dlsym(
						RTLD_DEFAULT, "adw_breakpoint_condition_parse");
					gpointer cond = parse_fn ? parse_fn(text) : NULL;
					if (cond) {
						g_value_take_boxed(&value, cond);
						g_object_set_property(object, "condition", &value);
					} else {
						g_warning("GtkBuilder: invalid AdwBreakpoint condition '%s'",
							  text);
					}
					g_value_unset(&value);
				}
				g_free(text);
			} else if (strcmp(child->name, "setter") == 0) {
				const char *obj_name = xml_attr(child, "object");
				const char *prop_name = xml_attr(child, "property");
				char *text = xml_text_dup(child, TRUE);
				DelayedSetter *rec = g_new0(DelayedSetter, 1);
				rec->breakpoint = object;
				rec->object_name = g_strdup(obj_name ? obj_name : "");
				rec->property_name = g_strdup(prop_name ? prop_name : "");
				rec->value = g_strdup(text ? text : "");
				g_ptr_array_add(builder->delayed_setters, rec);
				g_free(text);
			}
		}
	}
	return TRUE;
}

static gboolean builder_attach_child(GtkBuilder *builder, GObject *parent, GObject *child,
				     const char *type, XmlNode *child_object_node,
				     GError **error)
{
	(void)builder;
	/* Non-widget / special child relationships. */
	if (child && GTK_IS_EVENT_CONTROLLER(child)) {
		if (!parent || !GTK_IS_WIDGET(parent)) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Event controller requires a widget parent");
			return FALSE;
		}
		gtk_widget_add_controller(GTK_WIDGET(parent),
					  g_object_ref(GTK_EVENT_CONTROLLER(child)));
		return TRUE;
	}
	if (child && GTK_IS_SHORTCUT(child)) {
		if (!parent || !GTK_IS_SHORTCUT_CONTROLLER(parent)) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "GtkShortcut requires a GtkShortcutController parent");
			return FALSE;
		}
		gtk_shortcut_controller_add_shortcut(GTK_SHORTCUT_CONTROLLER(parent),
						     GTK_SHORTCUT(child));
		return TRUE;
	}
	if (child && GTK_IS_STACK_PAGE(child)) {
		if (!parent || !GTK_IS_STACK(parent)) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "GtkStackPage requires a GtkStack parent");
			return FALSE;
		}
		if (!dtk_stack_add_page_object(GTK_STACK(parent), GTK_STACK_PAGE(child))) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Could not add GtkStackPage to GtkStack");
			return FALSE;
		}
		return TRUE;
	}
	/* Custom GtkBuildable containers take precedence over generic attachment. */
	if (parent && child &&
	    G_TYPE_CHECK_INSTANCE_TYPE(parent, GTK_TYPE_BUILDABLE)) {
		GtkBuildableIface *biface = GTK_BUILDABLE_GET_IFACE(parent);
		if (biface && biface->add_child &&
		    biface->add_child != dtk_widget_buildable_default_add_child) {
			biface->add_child(GTK_BUILDABLE(parent), builder, child, type);
			return TRUE;
		}
	}
	if (parent && adw_attach_hook) {
		if (adw_attach_hook(G_OBJECT(parent), child, type ? type : "", error))
			return TRUE;
	}
	if (!parent || !GTK_IS_WIDGET(parent) || !child || !GTK_IS_WIDGET(child)) {
		if (child && GTK_IS_WIDGET(child)) {
			/* allow setting a property fallback on non-widget objects */
			if (parent && builder_find_property(G_OBJECT_GET_CLASS(parent), "child")) {
				g_object_set(parent, "child", child, NULL);
				return TRUE;
			}
			if (parent && builder_find_property(G_OBJECT_GET_CLASS(parent), "content")) {
				g_object_set(parent, "content", child, NULL);
				return TRUE;
			}
		}
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Cannot attach child %s to %s",
			    child ? G_OBJECT_TYPE_NAME(child) : "NULL",
			    parent ? G_OBJECT_TYPE_NAME(parent) : "NULL");
		return FALSE;
	}

	GtkWidget *parent_widget = GTK_WIDGET(parent);
	GtkWidget *child_widget = GTK_WIDGET(child);
	XmlNode *layout_node = child_object_node ? xml_child(child_object_node, "layout") : NULL;

	if (GTK_IS_BOX(parent_widget)) {
		gtk_box_append(GTK_BOX(parent_widget), child_widget);
	} else if (GTK_IS_GRID(parent_widget)) {
		int column = 0, row = 0, column_span = 1, row_span = 1;
		if (layout_node) {
			for (guint i = 0; layout_node->children &&
					  i < layout_node->children->len; i++) {
				XmlNode *prop = g_ptr_array_index(layout_node->children, i);
				if (strcmp(prop->name, "property") != 0)
					continue;
				const char *pn = xml_attr(prop, "name");
				char *pt = builder_prop_text(prop);
				gint64 v = 0;
				if (pn && parse_int_value(pt, &v)) {
					if (strcmp(pn, "column") == 0) column = (int)v;
					else if (strcmp(pn, "row") == 0) row = (int)v;
					else if (strcmp(pn, "column-span") == 0) column_span = (int)v;
					else if (strcmp(pn, "row-span") == 0) row_span = (int)v;
				}
				g_free(pt);
			}
		}
		gtk_grid_attach(GTK_GRID(parent_widget), child_widget, column, row,
				column_span, row_span);
		if (layout_node && !builder_apply_layout(builder, parent_widget, child_widget,
							 layout_node, error))
			return FALSE;
		return TRUE;
	} else if (GTK_IS_CENTER_BOX(parent_widget)) {
		if (g_strcmp0(type, "start") == 0)
			gtk_center_box_set_start_widget(GTK_CENTER_BOX(parent_widget),
							child_widget);
		else if (g_strcmp0(type, "center") == 0)
			gtk_center_box_set_center_widget(GTK_CENTER_BOX(parent_widget),
							 child_widget);
		else if (g_strcmp0(type, "end") == 0)
			gtk_center_box_set_end_widget(GTK_CENTER_BOX(parent_widget),
						      child_widget);
		else
			gtk_widget_set_parent(child_widget, parent_widget);
	} else if (GTK_IS_STACK(parent_widget)) {
		gtk_stack_add_child(GTK_STACK(parent_widget), child_widget);
	} else if (GTK_IS_LIST_BOX(parent_widget)) {
		gtk_list_box_append(GTK_LIST_BOX(parent_widget), child_widget);
	} else if (GTK_IS_LIST_BOX_ROW(parent_widget)) {
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(parent_widget), child_widget);
	} else if (GTK_IS_SCROLLED_WINDOW(parent_widget)) {
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent_widget), child_widget);
	} else if (GTK_IS_VIEWPORT(parent_widget)) {
		gtk_viewport_set_child(GTK_VIEWPORT(parent_widget), child_widget);
	} else if (GTK_IS_WINDOW(parent_widget)) {
		gtk_window_set_child(GTK_WINDOW(parent_widget), child_widget);
	} else if (builder_find_property(G_OBJECT_GET_CLASS(parent), "child")) {
		g_object_set(parent, "child", child, NULL);
	} else if (builder_find_property(G_OBJECT_GET_CLASS(parent), "content")) {
		g_object_set(parent, "content", child, NULL);
	} else {
		/* Generic fallback: parent the widget directly (custom container). */
		gtk_widget_set_parent(child_widget, parent_widget);
	}
	if (layout_node && !builder_apply_layout(builder, parent_widget, child_widget,
						 layout_node, error))
		return FALSE;
	return TRUE;
}

static void builder_add_callback_to_scope(gpointer key, gpointer value, gpointer data)
{
	GtkBuilderCScope *scope = data;
	if (key && value)
		gtk_builder_cscope_add_callback_symbol(scope, key, (GCallback)value);
}

static GtkBuilderScope *builder_make_factory_scope(GtkBuilder *builder)
{
	gboolean has_callbacks = (builder->template_callbacks &&
				  g_hash_table_size(builder->template_callbacks) > 0) ||
				 (builder->callbacks &&
				  g_hash_table_size(builder->callbacks) > 0);
	if (!has_callbacks) {
		if (builder->scope)
			return g_object_ref(builder->scope);
		return NULL;
	}
	GtkBuilderCScope *scope;
	if (builder->scope && GTK_IS_BUILDER_CSCOPE(builder->scope))
		scope = GTK_BUILDER_CSCOPE(g_object_ref(builder->scope));
	else
		scope = GTK_BUILDER_CSCOPE(gtk_builder_cscope_new());
	if (builder->callbacks)
		g_hash_table_foreach(builder->callbacks, builder_add_callback_to_scope, scope);
	if (builder->template_callbacks)
		g_hash_table_foreach(builder->template_callbacks,
				     builder_add_callback_to_scope, scope);
	return GTK_BUILDER_SCOPE(scope);
}

static GObject *builder_build_object(GtkBuilder *builder, XmlNode *node, GError **error)
{
	const char *class_name = xml_attr(node, "class");
	if (!class_name) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_MISSING_ATTRIBUTE,
			    "Object is missing class attribute");
		return NULL;
	}
	GType type = gtk_builder_get_type_from_name(builder, class_name);
	if (type == G_TYPE_INVALID) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TYPE,
			    "Invalid object type '%s'", class_name);
		return NULL;
	}
	GObjectClass *klass = g_type_class_ref(type);
	if (!klass) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TYPE,
			    "Invalid object class '%s'", class_name);
		return NULL;
	}

	/* Collect construct-only properties for g_object_new_with_properties. */
	guint n_props = 0, alloc = 0;
	const char **names = NULL;
	GValue *values = NULL;
	if (g_type_is_a(type, GTK_TYPE_BUILDER_LIST_ITEM_FACTORY)) {
		gboolean explicit_scope = FALSE;
		for (guint i = 0; node->children && i < node->children->len; i++) {
			XmlNode *ch = g_ptr_array_index(node->children, i);
			if (strcmp(ch->name, "property") == 0 &&
			    g_strcmp0(xml_attr(ch, "name"), "scope") == 0)
				explicit_scope = TRUE;
		}
		if (!explicit_scope) {
			GtkBuilderScope *scope = builder_make_factory_scope(builder);
			if (scope) {
				alloc = 4;
				names = g_renew(const char *, names, alloc);
				values = g_renew(GValue, values, alloc);
				names[0] = "scope";
				memset(&values[0], 0, sizeof(GValue));
				g_value_init(&values[0], GTK_TYPE_BUILDER_SCOPE);
				g_value_set_object(&values[0], scope);
				g_object_unref(scope);
				n_props = 1;
			}
		}
	}
	for (guint i = 0; node->children && i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, "property") != 0)
			continue;
		const char *name = xml_attr(child, "name");
		if (!name || xml_attr(child, "bind-source"))
			continue;
		GParamSpec *pspec = builder_find_property(klass, name);
		if (!pspec || !(pspec->flags & G_PARAM_CONSTRUCT_ONLY))
			continue;
		if (n_props == alloc) {
			alloc = alloc ? alloc * 2 : 4;
			names = g_renew(const char *, names, alloc);
			values = g_renew(GValue, values, alloc);
		}
		names[n_props] = name;
		memset(&values[n_props], 0, sizeof(GValue));
		XmlNode *nested = xml_child(child, "object");
		if (nested) {
			GObject *obj = builder_build_object(builder, nested, error);
			if (!obj) {
				for (guint j = 0; j < n_props; j++)
					g_value_unset(&values[j]);
				g_free(names);
				g_free(values);
				g_type_class_unref(klass);
				return NULL;
			}
			GValue *v = &values[n_props];
			g_value_init(v, pspec->value_type);
			if (builder_is_object_type(pspec->value_type))
				g_value_set_object(v, obj);
		} else {
			char *text = builder_prop_text(child);
			GValue *v = &values[n_props];
			gboolean handled = FALSE;
			gboolean ok = FALSE;
			if (child->bin && child->prop_index != DTK_UI_INDEX_NONE) {
				DtkUiValueInfo vi;
				if (dtk_ui_binary_value_info(child->bin, child->prop_index, &vi) &&
				    vi.kind != DTK_UI_VALUE_ENUM &&
				    vi.kind != DTK_UI_VALUE_FLAGS)
					ok = builder_parse_typed_value(builder, pspec, child->bin,
								       &vi, text, v, error,
								       &handled);
			}
			if (!handled)
				ok = builder_parse_scalar_type(builder, pspec->value_type,
							       text, v, error);
			g_free(text);
			if (!ok) {
				if (G_VALUE_TYPE(v) != 0)
					g_value_unset(v);
				for (guint j = 0; j < n_props; j++)
					g_value_unset(&values[j]);
				g_free(names);
				g_free(values);
				g_type_class_unref(klass);
				return NULL;
			}
		}
		n_props++;
	}
	GObject *object = g_object_new_with_properties(type, n_props, names, values);
	for (guint i = 0; i < n_props; i++)
		g_value_unset(&values[i]);
	g_free(names);
	g_free(values);
	g_type_class_unref(klass);
	if (!object) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TYPE,
			    "Could not create object of type '%s'", class_name);
		return NULL;
	}
	const char *id = xml_attr(node, "id");
	builder_track_object(builder, object, id);
	/* For glib types created with construct-only values, avoid double unref later. */

	/* Pass 1: non-construct properties, bindings, styles, special children. */
	for (guint i = 0; node->children && i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, "binding") == 0) {
			builder_add_expr_binding(builder, object, xml_attr(child, "name"),
						 child, NULL);
			continue;
		}
		if (strcmp(child->name, "property") == 0) {
			const char *name = xml_attr(child, "name");
			if (!name)
				continue;
			GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(object), name);
			if (!pspec) {
				g_warning("GtkBuilder: object class '%s' has no property named '%s'",
					  G_OBJECT_TYPE_NAME(object), name);
				continue;
			}
			if (pspec->flags & G_PARAM_CONSTRUCT_ONLY)
				continue;
			const char *bind_source = xml_attr(child, "bind-source");
			if (bind_source) {
				BindingRecord *rec = g_new0(BindingRecord, 1);
				rec->object = object;
				rec->property_name = g_strdup(name);
				rec->source_name = g_strdup(bind_source);
				rec->source_property = g_strdup(xml_attr(child,
									 "bind-property"));
				const char *flags = xml_attr(child, "bind-flags");
				if (flags) {
					char **parts = g_strsplit(flags, "|", -1);
					for (guint j = 0; parts[j]; j++) {
						char *w = g_strstrip(g_strdup(parts[j]));
						if (strcmp(w, "sync-create") == 0)
							rec->flags |= G_BINDING_SYNC_CREATE;
						else if (strcmp(w, "invert-boolean") == 0)
							rec->flags |= G_BINDING_INVERT_BOOLEAN;
						else if (strcmp(w, "bidirectional") == 0)
							rec->flags |= G_BINDING_BIDIRECTIONAL;
						g_free(w);
					}
					g_strfreev(parts);
				}
				g_ptr_array_add(builder->bindings, rec);
				continue;
			}
			XmlNode *expr_child = NULL;
			const DtkUiBinary *expr_bin = NULL;
			guint32 expr_ref = DTK_UI_INDEX_NONE;
			if (child->bin && child->prop_index != DTK_UI_INDEX_NONE) {
				DtkUiValueInfo vi;
				if (dtk_ui_binary_value_info(child->bin, child->prop_index, &vi) &&
				    vi.kind == DTK_UI_VALUE_EXPRESSION) {
					expr_bin = child->bin;
					expr_ref = vi.a;
				}
			}
			if (!expr_bin) {
				for (guint ei = 0; child->children && ei < child->children->len; ei++) {
					XmlNode *en = g_ptr_array_index(child->children, ei);
					if (builder_node_is_expression(en)) {
						expr_child = en;
						break;
					}
				}
			}
			if (expr_bin || expr_child) {
				GError *expr_error = NULL;
				GtkExpression *expr = expr_bin ?
					builder_parse_expression_ref(builder, expr_bin, expr_ref,
								     &expr_error) :
					builder_parse_expression_node(builder, expr_child, &expr_error);
				if (!expr) {
					g_warning("GtkBuilder: invalid expression for property '%s' on %s: %s",
						  name, G_OBJECT_TYPE_NAME(object),
						  expr_error ? expr_error->message : "invalid");
					g_clear_error(&expr_error);
					continue;
				}
				GValue value = G_VALUE_INIT;
				g_value_init(&value, pspec->value_type);
				if (builder_is_object_type(pspec->value_type))
					g_value_take_object(&value, expr);
				else
					g_value_take_boxed(&value, expr);
				g_object_set_property(object, name, &value);
				g_value_unset(&value);
				continue;
			}
			XmlNode *nested = xml_child(child, "object");
			if (!nested)
				nested = xml_child(child, "menu");
			if (nested) {
				GObject *nested_obj;
				if (strcmp(nested->name, "menu") == 0) {
					nested_obj = dtk_builder_build_menu(builder, nested,
									    error);
				} else {
					nested_obj = builder_build_object(builder, nested,
									  error);
				}
				if (!nested_obj)
					return NULL;
				GValue value = G_VALUE_INIT;
				g_value_init(&value, pspec->value_type);
				if (builder_is_object_type(pspec->value_type))
					g_value_set_object(&value, nested_obj);
				else
					g_warning("GtkBuilder: cannot assign object to property '%s' of %s",
						  name, g_type_name(pspec->value_type));
				g_object_set_property(object, name, &value);
				g_value_unset(&value);
				continue;
			}
			char *text = builder_prop_text(child);
			if (!builder_set_property(builder, object, name, child, text, error)) {
				/* Missing object reference errors are recoverable for
				 * unsupported properties; report as warning and continue. */
				if (error && *error) {
					g_warning("GtkBuilder: %s", (*error)->message);
					g_clear_error(error);
				}
				g_free(text);
				continue;
			}
			g_free(text);
		} else if (strcmp(child->name, "style") == 0) {
			builder_apply_style(object, child, error);
		}
	}
	builder_apply_special_children(builder, object, node, error);

	/* Pass 2: children. */
	for (guint i = 0; node->children && i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, "child") != 0)
			continue;
		XmlNode *obj_node = xml_child(child, "object");
		if (!obj_node)
			continue;
		GObject *child_obj = builder_build_object(builder, obj_node, error);
		if (!child_obj)
			return NULL;
		const char *type = xml_attr(child, "type");
		if (!builder_attach_child(builder, object, child_obj, type, obj_node, error)) {
			g_warning("GtkBuilder: %s", error && *error ? (*error)->message :
							     "attach failed");
			if (error && *error)
				g_clear_error(error);
		}
	}

	/* Signals on this object are collected as soon as it exists. */
	builder_collect_signals(builder, object, node);
	return object;
}

static gboolean builder_node_is_expression(const XmlNode *node)
{
	if (!node || !node->name)
		return FALSE;
	return strcmp(node->name, "lookup") == 0 ||
	       strcmp(node->name, "closure") == 0 ||
	       strcmp(node->name, "constant") == 0;
}

static XmlNode *builder_first_expression_child(XmlNode *node)
{
	if (!node || !node->children)
		return NULL;
	for (guint i = 0; i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (builder_node_is_expression(child))
			return child;
	}
	return NULL;
}

static GType builder_expression_type_from_name(GtkBuilder *builder, const char *name,
					       GError **error, gboolean required)
{
	if (!name || !*name) {
		if (required)
			g_set_error(error, GTK_BUILDER_ERROR,
				    GTK_BUILDER_ERROR_MISSING_ATTRIBUTE,
				    "Expression requires a type attribute");
		return G_TYPE_INVALID;
	}
	GType type = gtk_builder_get_type_from_name(builder, name);
	if (type == G_TYPE_INVALID) {
		/* Type not registered yet: accept as a generic object/pointer so
		 * templates can still bind values whose enum/GObject type is
		 * registered lazily by the owning application class. */
		if (g_ascii_isupper(name[0])) {
			type = G_TYPE_OBJECT;
		} else {
			g_set_error(error, GTK_BUILDER_ERROR,
				    GTK_BUILDER_ERROR_INVALID_TYPE,
				    "Invalid expression type '%s'", name);
			return G_TYPE_INVALID;
		}
	}
	return type;
}

static GtkExpression *builder_make_constant_expr(GtkBuilder *builder, const char *type_name,
						 const char *text_in, GError **error)
{
	char *text = g_strdup(text_in ? text_in : "");
	GType type = builder_expression_type_from_name(builder, type_name, error, FALSE);
	if (type == G_TYPE_INVALID) {
		if (type_name && *type_name) {
			g_free(text);
			return NULL;
		}
		GObject *object = builder_lookup_object(builder, text);
		if (!object) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_ID,
				    "Object with ID '%s' not found", text);
			g_free(text);
			return NULL;
		}
		GtkExpression *expr = gtk_object_expression_new(object);
		g_free(text);
		return expr;
	}
	if (g_type_is_a(type, G_TYPE_OBJECT) || g_type_is_a(type, G_TYPE_INTERFACE)) {
		GObject *object = builder_lookup_object(builder, text);
		if (object) {
			GtkExpression *expr = gtk_object_expression_new(object);
			g_free(text);
			return expr;
		}
	}
	GValue value = G_VALUE_INIT;
	GError *local_error = NULL;
	if (!gtk_builder_value_from_string_type(builder, type, text, &value, &local_error)) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Cannot parse constant '%s' as %s: %s", text,
			    type_name ? type_name : g_type_name(type),
			    local_error ? local_error->message : "invalid value");
		g_clear_error(&local_error);
		g_free(text);
		return NULL;
	}
	GtkExpression *expr = gtk_constant_expression_new_for_value(&value);
	g_value_unset(&value);
	g_free(text);
	return expr;
}

static GtkExpression *builder_make_lookup_expr(GtkBuilder *builder, const char *name,
					       const char *type_name, GtkExpression *inner,
					       const char *fallback_text, GError **error)
{
	if (!name) {
		if (inner)
			gtk_expression_unref(inner);
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_MISSING_ATTRIBUTE,
			    "Lookup requires a name attribute");
		return NULL;
	}
	GType this_type = G_TYPE_INVALID;
	if (type_name && *type_name) {
		this_type = gtk_builder_get_type_from_name(builder, type_name);
		if (this_type == G_TYPE_INVALID) {
			if (inner)
				gtk_expression_unref(inner);
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TYPE,
				    "Invalid lookup type '%s'", type_name);
			return NULL;
		}
	}
	if (!inner && fallback_text && *fallback_text) {
		GObject *object = builder_lookup_object(builder, fallback_text);
		if (!object) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_ID,
				    "Object with ID '%s' not found", fallback_text);
			return NULL;
		}
		inner = gtk_object_expression_new(object);
	}
	GtkExpression *expr = gtk_property_expression_new(this_type, inner, name);
	if (inner)
		gtk_expression_unref(inner);
	return expr;
}

static GtkExpression *builder_make_closure_expr(GtkBuilder *builder, const char *function,
						const char *type_name, guint n_params,
						GtkExpression **params, GError **error)
{
	if (!function || !*function) {
		for (guint i = 0; i < n_params; i++) {
			if (params && params[i])
				gtk_expression_unref(params[i]);
		}
		g_free(params);
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_MISSING_ATTRIBUTE,
			    "Closure requires a function attribute");
		return NULL;
	}
	GType value_type = builder_expression_type_from_name(builder, type_name, error, TRUE);
	if (value_type == G_TYPE_INVALID) {
		for (guint i = 0; i < n_params; i++) {
			if (params && params[i])
				gtk_expression_unref(params[i]);
		}
		g_free(params);
		return NULL;
	}
	GCallback callback = builder_resolve_callback(builder, function);
	if (!callback) {
		for (guint i = 0; i < n_params; i++) {
			if (params && params[i])
				gtk_expression_unref(params[i]);
		}
		g_free(params);
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_FUNCTION,
			    "Unknown closure function '%s'", function);
		return NULL;
	}
	return gtk_cclosure_expression_new(value_type, NULL, n_params, params, callback, NULL,
					   NULL);
}

static GtkExpression *builder_parse_expression_node(GtkBuilder *builder, XmlNode *node,
						    GError **error)
{
	if (!node || !node->name)
		return NULL;
	if (strcmp(node->name, "constant") == 0) {
		const char *type_name = xml_attr(node, "type");
		char *text = xml_text_dup(node, FALSE);
		GtkExpression *expr = builder_make_constant_expr(builder, type_name, text, error);
		g_free(text);
		return expr;
	}
	if (strcmp(node->name, "lookup") == 0) {
		const char *name = xml_attr(node, "name");
		const char *type_name = xml_attr(node, "type");
		if (!name) {
			g_set_error(error, GTK_BUILDER_ERROR,
				    GTK_BUILDER_ERROR_MISSING_ATTRIBUTE,
				    "Lookup requires a name attribute");
			return NULL;
		}
		XmlNode *child = builder_first_expression_child(node);
		GtkExpression *inner = NULL;
		char *text = NULL;
		if (child) {
			inner = builder_parse_expression_node(builder, child, error);
			if (!inner)
				return NULL;
		} else {
			text = xml_text_dup(node, TRUE);
		}
		GtkExpression *expr = builder_make_lookup_expr(
			builder, name, type_name, inner, child ? NULL : text, error);
		g_free(text);
		return expr;
	}
	if (strcmp(node->name, "closure") == 0) {
		const char *function = xml_attr(node, "function");
		const char *type_name = xml_attr(node, "type");
		guint n_params = 0;
		for (guint i = 0; node->children && i < node->children->len; i++) {
			XmlNode *pnode = g_ptr_array_index(node->children, i);
			if (builder_node_is_expression(pnode))
				n_params++;
		}
		GtkExpression **params = n_params ? g_new0(GtkExpression *, n_params) : NULL;
		guint pi = 0;
		for (guint i = 0; node->children && i < node->children->len; i++) {
			XmlNode *pnode = g_ptr_array_index(node->children, i);
			if (!builder_node_is_expression(pnode))
				continue;
			params[pi] = builder_parse_expression_node(builder, pnode, error);
			if (!params[pi]) {
				for (guint j = 0; j < pi; j++)
					gtk_expression_unref(params[j]);
				g_free(params);
				return NULL;
			}
			pi++;
		}
		return builder_make_closure_expr(builder, function, type_name, n_params, params,
						 error);
	}
	g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TAG,
		    "Unknown expression element <%s>", node->name ? node->name : "");
	return NULL;
}

static GtkExpression *builder_parse_expression_ref(GtkBuilder *builder,
						   const DtkUiBinary *bin, guint32 idx,
						   GError **error)
{
	DtkUiExprInfo info;
	if (!dtk_ui_binary_expr_info(bin, idx, &info)) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
			    "Invalid compiled expression reference");
		return NULL;
	}
	if (info.opcode == DTK_UI_EXPR_CONSTANT)
		return builder_make_constant_expr(builder, info.a, info.b, error);
	if (info.opcode == DTK_UI_EXPR_LOOKUP) {
		GtkExpression *inner = NULL;
		if (info.c != DTK_UI_INDEX_NONE) {
			inner = builder_parse_expression_ref(builder, bin, info.c, error);
			if (!inner)
				return NULL;
		}
		return builder_make_lookup_expr(builder, info.a, info.b, inner,
						info.c == DTK_UI_INDEX_NONE ? info.d : NULL,
						error);
	}
	if (info.opcode == DTK_UI_EXPR_CLOSURE) {
		guint n_params = info.arg_count;
		GtkExpression **params = n_params ? g_new0(GtkExpression *, n_params) : NULL;
		for (guint i = 0; i < n_params; i++) {
			guint32 arg = dtk_ui_binary_expr_arg(bin, info.arg_start + i);
			params[i] = builder_parse_expression_ref(builder, bin, arg, error);
			if (!params[i]) {
				for (guint j = 0; j < i; j++)
					gtk_expression_unref(params[j]);
				g_free(params);
				return NULL;
			}
		}
		return builder_make_closure_expr(builder, info.a, info.b, n_params, params,
						 error);
	}
	g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TAG,
		    "Unknown compiled expression opcode");
	return NULL;
}

static gboolean builder_add_expr_binding(GtkBuilder *builder, GObject *target,
					 const char *property_name, XmlNode *binding_node,
					 GObject *this_object)
{
	if (!target || !property_name || !binding_node)
		return FALSE;
	GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(target), property_name);
	if (!pspec) {
		g_warning("GtkBuilder: %s has no property '%s' for expression binding",
			  G_OBJECT_TYPE_NAME(target), property_name);
		return FALSE;
	}
	if (!(pspec->flags & G_PARAM_WRITABLE)) {
		g_warning("GtkBuilder: property '%s' of %s is not writable",
			  property_name, G_OBJECT_TYPE_NAME(target));
		return FALSE;
	}
	XmlNode *expr_node = NULL;
	const DtkUiBinary *binary = NULL;
	guint32 expr_index = DTK_UI_INDEX_NONE;
	if (binding_node->bin) {
		binary = binding_node->bin;
		expr_index = binding_node->expr_index;
		if (expr_index == DTK_UI_INDEX_NONE) {
			g_warning("GtkBuilder: binding '%s' on %s has no expression",
				  property_name, G_OBJECT_TYPE_NAME(target));
			return FALSE;
		}
	} else {
		expr_node = builder_first_expression_child(binding_node);
		if (!expr_node) {
			g_warning("GtkBuilder: binding '%s' on %s has no expression",
				  property_name, G_OBJECT_TYPE_NAME(target));
			return FALSE;
		}
	}
	const char *object_name = xml_attr(binding_node, "object");
	GObject *this_obj = this_object;
	if (object_name && *object_name) {
		this_obj = builder_lookup_object(builder, object_name);
		if (!this_obj) {
			g_warning("GtkBuilder: binding object '%s' not found", object_name);
			return FALSE;
		}
	}
	if (!this_obj)
		this_obj = builder->current_object ? builder->current_object : target;
	ExprBindingRecord *rec = g_new0(ExprBindingRecord, 1);
	rec->target = g_object_ref(target);
	rec->this_object = g_object_ref(this_obj);
	rec->property_name = g_strdup(property_name);
	rec->expr_node = expr_node;
	rec->binary = binary;
	rec->expr_index = expr_index;
	g_ptr_array_add(builder->expr_bindings, rec);
	return TRUE;
}

static gboolean builder_collect_signals(GtkBuilder *builder, GObject *object, XmlNode *node)
{
	for (guint i = 0; node->children && i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, "signal") != 0)
			continue;
		const char *name = xml_attr(child, "name");
		const char *handler = xml_attr(child, "handler");
		const char *object_name = xml_attr(child, "object");
		if (!name || !handler) {
			g_warning("GtkBuilder: signal missing name/handler");
			continue;
		}
		SignalRecord *rec = g_new0(SignalRecord, 1);
		rec->object = object;
		rec->signal_name = g_strdup(name);
		rec->handler_name = g_strdup(handler);
		rec->connect_object_name = g_strdup(object_name);
		const char *after = xml_attr(child, "after");
		const char *swapped = xml_attr(child, "swapped");
		gboolean after_b = FALSE, swapped_b = FALSE;
		if (after)
			parse_bool(after, &after_b);
		if (swapped) {
			if (!parse_bool(swapped, &swapped_b))
				swapped_b = FALSE;
		} else if (object_name) {
			swapped_b = TRUE; /* GtkBuilder default when object is set */
		}
		if (after_b)
			rec->flags |= G_CONNECT_AFTER;
		if (swapped_b)
			rec->flags |= G_CONNECT_SWAPPED;
		if (builder->template_mode)
			g_ptr_array_add(builder->signals, rec);
		else
			builder->pending_signals = g_slist_append(builder->pending_signals, rec);
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Finishing: delayed properties, setters, bindings, signals           */
/* ------------------------------------------------------------------ */

static gboolean builder_finish(GtkBuilder *builder, gpointer signals_user_data,
			       GError **error)
{
	/* Delayed object properties. */
	for (guint i = 0; i < builder->delayed_properties->len; i++) {
		DelayedProperty *rec = g_ptr_array_index(builder->delayed_properties, i);
		GObject *target = builder_lookup_object(builder, rec->value);
		if (!target) {
			g_warning("GtkBuilder: could not resolve object '%s' for %s:%s",
				  rec->value, G_OBJECT_TYPE_NAME(rec->object),
				  rec->property_name);
			continue;
		}
		GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(rec->object), rec->property_name);
		if (!pspec)
			continue;
		GValue value = G_VALUE_INIT;
		g_value_init(&value, pspec->value_type);
		g_value_set_object(&value, target);
		g_object_set_property(rec->object, rec->property_name, &value);
		g_value_unset(&value);
	}

	/* Delayed AdwBreakpoint setters. */
	for (guint i = 0; i < builder->delayed_setters->len; i++) {
		DelayedSetter *rec = g_ptr_array_index(builder->delayed_setters, i);
		GObject *target = builder_lookup_object(builder, rec->object_name);
		if (!target) {
			g_warning("GtkBuilder: breakpoint setter object '%s' not found",
				  rec->object_name);
			continue;
		}
		GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(target), rec->property_name);
		if (!pspec)
			continue;
		GValue value = G_VALUE_INIT;
		if ((!rec->value || !*rec->value) &&
		    builder_is_object_type(pspec->value_type)) {
			g_value_init(&value, pspec->value_type);
			g_value_set_object(&value, NULL);
		} else if (!builder_parse_scalar(builder, target, pspec, rec->value,
						 &value, error)) {
			g_warning("GtkBuilder: invalid breakpoint setter value '%s'",
				  rec->value);
			g_clear_error(error);
			continue;
		}
		DtkAddSetterFunc setter_fn =
			(DtkAddSetterFunc)dlsym(RTLD_DEFAULT, "adw_breakpoint_add_setter");
		if (setter_fn)
			setter_fn(rec->breakpoint, target, rec->property_name, &value);
		g_value_unset(&value);
	}

	/* Delayed GtkSizeGroup widget lists. */
	for (guint i = 0; i < builder->delayed_widgets->len; i++) {
		DelayedWidgetGroup *rec = g_ptr_array_index(builder->delayed_widgets, i);
		GObject *target = builder_lookup_object(builder, rec->widget_name);
		if (!target) {
			g_warning("GtkBuilder: size group widget '%s' not found",
				  rec->widget_name);
			continue;
		}
		if (!GTK_IS_WIDGET(target) ||
		    !g_type_is_a(G_OBJECT_TYPE(rec->group), GTK_TYPE_SIZE_GROUP)) {
			g_warning("GtkBuilder: invalid size group widget '%s'",
				  rec->widget_name);
			continue;
		}
		gtk_size_group_add_widget(GTK_SIZE_GROUP(rec->group), GTK_WIDGET(target));
	}

	/* Template signals are connected before bindings so sync-create
	 * bindings observe the initial property values. */
	if (builder->template_mode) {
		for (guint i = 0; i < builder->signals->len; i++) {
			SignalRecord *rec = g_ptr_array_index(builder->signals, i);
			gpointer callback = (gpointer)builder_resolve_callback(
				builder, rec->handler_name);
			if (!callback) {
				g_warning("GtkBuilder: unknown template callback '%s'",
					  rec->handler_name);
				continue;
			}
			GObject *root_obj = builder->template_object ?
				builder->template_object :
				(builder->template_widget ? G_OBJECT(builder->template_widget) :
							    NULL);
			GObject *connect_object = NULL;
			if (rec->connect_object_name)
				connect_object = builder_lookup_object(builder,
								       rec->connect_object_name);
			else
				connect_object = root_obj;
			if (!connect_object)
				connect_object = root_obj;
			g_signal_connect_data(rec->object, rec->signal_name,
					      (GCallback)callback, connect_object, NULL,
					      rec->flags);
		}
	} else {
		/* Standalone pending signals are connected via
		 * gtk_builder_connect_signals. */
		(void)signals_user_data;
	}

	/* Bindings (templates apply immediately; standalone apply after parse). */
	for (guint i = 0; i < builder->bindings->len; i++) {
		BindingRecord *rec = g_ptr_array_index(builder->bindings, i);
		GObject *source = builder_lookup_object(builder, rec->source_name);
		if (!source) {
			g_warning("GtkBuilder: could not resolve binding source '%s'",
				  rec->source_name);
			continue;
		}
		builder_bind_property(source, rec->source_property, rec->object,
				      rec->property_name, rec->flags);
	}

	/* Expression bindings (<binding name="...">). */
	for (guint i = 0; i < builder->expr_bindings->len; i++) {
		ExprBindingRecord *rec = g_ptr_array_index(builder->expr_bindings, i);
		GError *expr_error = NULL;
		GtkExpression *expr = rec->binary ?
			builder_parse_expression_ref(builder, rec->binary, rec->expr_index,
						     &expr_error) :
			builder_parse_expression_node(builder, rec->expr_node, &expr_error);
		if (!expr) {
			g_warning("GtkBuilder: cannot build binding '%s' on %s: %s",
				  rec->property_name, G_OBJECT_TYPE_NAME(rec->target),
				  expr_error ? expr_error->message : "invalid expression");
			g_clear_error(&expr_error);
			continue;
		}
		gtk_expression_bind(expr, rec->target, rec->property_name, rec->this_object);
	}
	g_ptr_array_set_size(builder->expr_bindings, 0);

	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Public builder API                                                  */
/* ------------------------------------------------------------------ */

static gboolean builder_parse_root(GtkBuilder *builder, XmlNode *root, GError **error)
{
	if (!root)
		return FALSE;
	if (strcmp(root->name, "interface") != 0) {
		g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TAG,
			    "Root element must be <interface>");
		return FALSE;
	}
	/* Pre-create menus, then top-level objects, then templates. */
	for (guint i = 0; i < root->children->len; i++) {
		XmlNode *child = g_ptr_array_index(root->children, i);
		if (strcmp(child->name, "menu") != 0)
			continue;
		/* menu building is handled below in a forward helper */
	}
	/* Process top-level menus. */
	for (guint i = 0; i < root->children->len; i++) {
		XmlNode *child = g_ptr_array_index(root->children, i);
		if (strcmp(child->name, "menu") != 0)
			continue;
		/* menu builder defined later */
		GObject *menu = dtk_builder_build_menu(builder, child, error);
		if (!menu) {
			return FALSE;
		}
		const char *id = xml_attr(child, "id");
		if (id && *id) {
			builder_track_object(builder, menu, id);
		} else {
			g_object_unref(menu);
		}
	}
	/* Process top-level objects (if template mode, they are created before
	 * the template root so the template can reference them). */
	for (guint i = 0; i < root->children->len; i++) {
		XmlNode *child = g_ptr_array_index(root->children, i);
		if (strcmp(child->name, "object") != 0)
			continue;
		GObject *obj = builder_build_object(builder, child, error);
		if (!obj) {
			return FALSE;
		}
	}
	/* Template roots. */
	guint template_count = 0;
	for (guint i = 0; i < root->children->len; i++) {
		XmlNode *child = g_ptr_array_index(root->children, i);
		if (strcmp(child->name, "template") != 0)
			continue;
		template_count++;
		const char *tpl_class = xml_attr(child, "class");
		GObject *root_widget = builder->template_object ?
			builder->template_object :
			(builder->template_widget ? G_OBJECT(builder->template_widget) : NULL);
		if (!root_widget) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_TAG,
				    "Template without object: %s",
				    tpl_class ? tpl_class : "(unknown)");
			return FALSE;
		}
		/* collect template root signals */
		for (guint j = 0; child->children && j < child->children->len; j++) {
			XmlNode *sub = g_ptr_array_index(child->children, j);
			if (strcmp(sub->name, "signal") != 0)
				continue;
			/* temporary synthetic child list containing only signal nodes */
			XmlNode tmp = *child;
			GPtrArray *one = g_ptr_array_new();
			g_ptr_array_add(one, sub);
			tmp.children = one;
			builder_collect_signals(builder, root_widget, &tmp);
			g_ptr_array_free(one, TRUE);
		}
		/* Apply template root properties/styles/bindings and children. */
		for (guint j = 0; child->children && j < child->children->len; j++) {
			XmlNode *sub = g_ptr_array_index(child->children, j);
			if (strcmp(sub->name, "binding") == 0) {
				builder_add_expr_binding(builder, root_widget,
							 xml_attr(sub, "name"), sub,
							 NULL);
				continue;
			}
			if (strcmp(sub->name, "property") == 0) {
				const char *name = xml_attr(sub, "name");
				if (!name)
					continue;
				GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(root_widget), name);
				if (!pspec) {
					g_warning("GtkBuilder: template class '%s' has no property '%s'",
						  G_OBJECT_TYPE_NAME(root_widget), name);
					continue;
				}
				if (xml_attr(sub, "bind-source")) {
					BindingRecord *rec = g_new0(BindingRecord, 1);
					rec->object = root_widget;
					rec->property_name = g_strdup(name);
					rec->source_name = g_strdup(xml_attr(sub,
									     "bind-source"));
					rec->source_property = g_strdup(xml_attr(sub,
										 "bind-property"));
					const char *flags = xml_attr(sub, "bind-flags");
					if (flags) {
						char **parts = g_strsplit(flags, "|", -1);
						for (guint k = 0; parts[k]; k++) {
							char *w = g_strstrip(g_strdup(parts[k]));
							if (strcmp(w, "sync-create") == 0)
								rec->flags |= G_BINDING_SYNC_CREATE;
							else if (strcmp(w, "invert-boolean") == 0)
								rec->flags |= G_BINDING_INVERT_BOOLEAN;
							else if (strcmp(w, "bidirectional") == 0)
								rec->flags |= G_BINDING_BIDIRECTIONAL;
							g_free(w);
						}
						g_strfreev(parts);
					}
					g_ptr_array_add(builder->bindings, rec);
					continue;
				}
				XmlNode *nested = xml_child(sub, "object");
				if (!nested)
					nested = xml_child(sub, "menu");
				if (nested) {
					GObject *nested_obj;
					if (strcmp(nested->name, "menu") == 0) {
						nested_obj = dtk_builder_build_menu(builder,
										    nested,
										    error);
					} else {
						nested_obj = builder_build_object(builder,
										  nested,
										  error);
					}
					if (!nested_obj) {
									return FALSE;
					}
					GValue value = G_VALUE_INIT;
					g_value_init(&value, pspec->value_type);
					if (builder_is_object_type(pspec->value_type))
						g_value_set_object(&value, nested_obj);
					g_object_set_property(root_widget, name, &value);
					g_value_unset(&value);
					continue;
				}
				char *text = builder_prop_text(sub);
				if (!builder_set_property(builder, root_widget, name, sub, text,
							  error)) {
					if (error && *error) {
						g_warning("GtkBuilder: %s",
							  (*error)->message);
						g_clear_error(error);
					}
				}
				g_free(text);
			} else if (strcmp(sub->name, "style") == 0) {
				builder_apply_style(root_widget, sub, error);
			}
		}
		/* Template root children. */
		for (guint j = 0; child->children && j < child->children->len; j++) {
			XmlNode *sub = g_ptr_array_index(child->children, j);
			if (strcmp(sub->name, "child") != 0)
				continue;
			XmlNode *obj_node = xml_child(sub, "object");
			if (!obj_node)
				continue;
			GObject *child_obj = builder_build_object(builder, obj_node, error);
			if (!child_obj) {
					return FALSE;
			}
			const char *type = xml_attr(sub, "type");
			if (!builder_attach_child(builder, root_widget, child_obj, type,
						  obj_node, error)) {
				g_warning("GtkBuilder: %s", error && *error ?
								     (*error)->message :
								     "attach failed");
				if (error && *error)
					g_clear_error(error);
			}
		}
		builder_apply_special_children(builder, root_widget, child, error);
	}
	(void)template_count;
	/* Delayed template root children are created in document order after
	 * top-level objects; bind top-level signals? They were collected earlier. */
	if (builder_finish(builder, NULL, error) == FALSE) {
		return FALSE;
	}
	return TRUE;
}

static gboolean builder_parse_bytes(GtkBuilder *builder, GBytes *bytes, GError **error)
{
	if (!bytes)
		return FALSE;
	gsize len = 0;
	const char *data = g_bytes_get_data(bytes, &len);
	if (len >= 8 && memcmp(data, DTK_UI_BINARY_MAGIC, 8) == 0) {
		GError *local_error = NULL;
		DtkUiBinary *bin = dtk_ui_binary_load(bytes, &local_error);
		if (!bin) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Invalid compiled GtkBuilder resource: %s",
				    local_error ? local_error->message : "corrupt binary");
			g_clear_error(&local_error);
			return FALSE;
		}
		XmlNode *root = dtk_ui_binary_to_tree(bin, &local_error);
		if (!root) {
			g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
				    "Invalid compiled GtkBuilder resource: %s",
				    local_error ? local_error->message : "decode failed");
			g_clear_error(&local_error);
			dtk_ui_binary_free(bin);
			return FALSE;
		}
		gboolean ok = builder_parse_root(builder, root, error);
		xml_node_free(root);
		dtk_ui_binary_free(bin);
		return ok;
	}
	XmlNode *root = dtk_ui_parse_xml(data, len, error);
	if (!root)
		return FALSE;
	gboolean ok = builder_parse_root(builder, root, error);
	xml_node_free(root);
	return ok;
}

static gboolean builder_add_data(GtkBuilder *builder, const char *data, gsize len,
				 GError **error)
{
	GBytes *bytes = g_bytes_new(data, len);
	gboolean ok = builder_parse_bytes(builder, bytes, error);
	g_bytes_unref(bytes);
	return ok;
}

void dtk_builder_release_owned_objects(GtkBuilder *builder)
{
	if (!builder || !builder->owned_objects)
		return;
	/* owned_objects has g_object_unref as free func. */
	g_ptr_array_set_size(builder->owned_objects, 0);
	if (builder->objects)
		g_hash_table_remove_all(builder->objects);
}

GtkBuilder *gtk_builder_new(void)
{
	return g_object_new(GTK_TYPE_BUILDER, NULL);
}

gboolean gtk_builder_add_from_string(GtkBuilder *builder, const char *buffer, gssize length,
				     GError **error)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), FALSE);
	g_return_val_if_fail(buffer != NULL, FALSE);
	if (length < 0)
		length = (gssize)strlen(buffer);
	return builder_add_data(builder, buffer, (gsize)length, error);
}

gboolean gtk_builder_add_from_file(GtkBuilder *builder, const char *filename, GError **error)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), FALSE);
	gchar *contents = NULL;
	gsize len = 0;
	if (!g_file_get_contents(filename, &contents, &len, error))
		return FALSE;
	gboolean ok = builder_add_data(builder, contents, len, error);
	g_free(contents);
	return ok;
}

gboolean gtk_builder_add_from_resource(GtkBuilder *builder, const char *resource_path,
				       GError **error)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), FALSE);
	GBytes *data = g_resources_lookup_data(resource_path, 0, error);
	if (!data)
		return FALSE;
	gboolean ok = builder_parse_bytes(builder, data, error);
	g_bytes_unref(data);
	return ok;
}

gboolean gtk_builder_add_objects_from_string(GtkBuilder *builder, const char *buffer,
					     gssize length, const char **object_ids,
					     GError **error)
{
	(void)object_ids;
	return gtk_builder_add_from_string(builder, buffer, length, error);
}

gboolean gtk_builder_add_objects_from_file(GtkBuilder *builder, const char *filename,
					   const char **object_ids, GError **error)
{
	(void)object_ids;
	return gtk_builder_add_from_file(builder, filename, error);
}

gboolean gtk_builder_add_objects_from_resource(GtkBuilder *builder, const char *resource_path,
					       const char **object_ids, GError **error)
{
	(void)object_ids;
	return gtk_builder_add_from_resource(builder, resource_path, error);
}

GtkBuilder *gtk_builder_new_from_string(const char *string, gssize length)
{
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	if (!gtk_builder_add_from_string(builder, string, length, &error)) {
		g_warning("GtkBuilder: %s", error ? error->message : "parse failed");
		g_clear_error(&error);
		g_object_unref(builder);
		return NULL;
	}
	return builder;
}

GtkBuilder *gtk_builder_new_from_file(const char *filename)
{
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	if (!gtk_builder_add_from_file(builder, filename, &error)) {
		g_warning("GtkBuilder: %s", error ? error->message : "parse failed");
		g_clear_error(&error);
		g_object_unref(builder);
		return NULL;
	}
	return builder;
}

GtkBuilder *gtk_builder_new_from_resource(const char *resource_path)
{
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	if (!gtk_builder_add_from_resource(builder, resource_path, &error)) {
		g_warning("GtkBuilder: %s", error ? error->message : "parse failed");
		g_clear_error(&error);
		g_object_unref(builder);
		return NULL;
	}
	return builder;
}

GObject *gtk_builder_get_object(GtkBuilder *builder, const char *name)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), NULL);
	g_return_val_if_fail(name != NULL, NULL);
	return g_hash_table_lookup(builder->objects, name);
}

GSList *gtk_builder_get_objects(GtkBuilder *builder)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), NULL);
	GSList *list = NULL;
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, builder->objects);
	while (g_hash_table_iter_next(&iter, &key, &value))
		list = g_slist_prepend(list, value);
	list = g_slist_reverse(list);
	return list;
}

void gtk_builder_set_current_object(GtkBuilder *builder, GObject *current_object)
{
	g_return_if_fail(GTK_IS_BUILDER(builder));
	if (builder->current_object == current_object)
		return;
	if (builder->current_object)
		g_object_unref(builder->current_object);
	builder->current_object = current_object ? g_object_ref(current_object) : NULL;
}

GObject *gtk_builder_get_current_object(GtkBuilder *builder)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), NULL);
	return builder->current_object;
}

void gtk_builder_expose_object(GtkBuilder *builder, const char *name, GObject *object)
{
	g_return_if_fail(GTK_IS_BUILDER(builder));
	g_return_if_fail(name != NULL);
	g_return_if_fail(G_IS_OBJECT(object));
	if (!g_hash_table_contains(builder->objects, name)) {
		g_ptr_array_add(builder->owned_objects, g_object_ref(object));
		g_hash_table_replace(builder->objects, g_strdup(name), object);
	}
}

void gtk_builder_set_translation_domain(GtkBuilder *builder, const char *domain)
{
	g_return_if_fail(GTK_IS_BUILDER(builder));
	g_free(builder->translation_domain);
	builder->translation_domain = g_strdup(domain);
}

const char *gtk_builder_get_translation_domain(GtkBuilder *builder)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), NULL);
	return builder->translation_domain;
}

void gtk_builder_add_callback_symbol(GtkBuilder *builder, const char *callback_name,
				     GCallback callback_symbol)
{
	g_return_if_fail(GTK_IS_BUILDER(builder));
	g_return_if_fail(callback_name != NULL);
	g_hash_table_replace(builder->callbacks, g_strdup(callback_name),
			     (gpointer)callback_symbol);
}

void gtk_builder_add_callback_symbols(GtkBuilder *builder, ...)
{
	va_list ap;
	va_start(ap, builder);
	const char *name = va_arg(ap, const char *);
	while (name) {
		GCallback cb = va_arg(ap, GCallback);
		gtk_builder_add_callback_symbol(builder, name, cb);
		name = va_arg(ap, const char *);
	}
	va_end(ap);
}

gboolean gtk_builder_value_from_string_type(GtkBuilder *builder, GType type,
					    const char *string, GValue *value,
					    GError **error)
{
	/* Construct a temporary GParamSpec is not possible for arbitrary types;
	 * reuse scalar conversion through a synthetic spec-like path. */
	g_value_init(value, type);
	GType f = g_type_fundamental(type);
	if (f == G_TYPE_STRING) {
		g_value_set_string(value, string ? string : "");
		return TRUE;
	}
	if (f == G_TYPE_BOOLEAN) {
		gboolean b = FALSE;
		if (parse_bool(string, &b)) {
			g_value_set_boolean(value, b);
			return TRUE;
		}
	} else if (f == G_TYPE_INT || f == G_TYPE_UINT) {
		gint64 iv = 0;
		guint64 uv = 0;
		if (string && string[0] == '-' ? parse_int_value(string, &iv) :
						 parse_uint_value(string, &uv)) {
			if (!(string && string[0] == '-'))
				iv = (gint64)uv;
			if (f == G_TYPE_INT) g_value_set_int(value, (int)iv);
			else g_value_set_uint(value, (guint)uv);
			return TRUE;
		}
	} else if (f == G_TYPE_DOUBLE || f == G_TYPE_FLOAT) {
		char *end = NULL;
		double d = g_ascii_strtod(string ? string : "", &end);
		if (string && end != string) {
			if (f == G_TYPE_DOUBLE) g_value_set_double(value, d);
			else g_value_set_float(value, (float)d);
			return TRUE;
		}
	} else if (f == G_TYPE_ENUM) {
		GEnumClass *ec = g_type_class_ref(type);
		if (ec) {
			GEnumValue *ev = g_enum_get_value_by_nick(ec, string);
			if (!ev)
				ev = g_enum_get_value_by_name(ec, string);
			if (ev) {
				g_value_set_enum(value, ev->value);
				g_type_class_unref(ec);
				return TRUE;
			}
			g_type_class_unref(ec);
		}
	}
	g_value_unset(value);
	g_set_error(error, GTK_BUILDER_ERROR, GTK_BUILDER_ERROR_INVALID_VALUE,
		    "Could not convert '%s' to type %s", string ? string : "",
		    g_type_name(type));
	(void)builder;
	return FALSE;
}

gboolean gtk_builder_value_from_string(GtkBuilder *builder, GParamSpec *pspec,
				       const char *string, GValue *value, GError **error)
{
	g_return_val_if_fail(pspec != NULL, FALSE);
	GValue tmp = G_VALUE_INIT;
	GObject *dummy = NULL;
	gboolean ok = builder_parse_scalar(builder, dummy, pspec, string, &tmp, error);
	if (ok) {
		if (value->g_type == 0)
			*value = tmp;
		else {
			g_value_copy(&tmp, value);
			g_value_unset(&tmp);
		}
	}
	return ok;
}

GCallback dtk_builder_resolve_callback(GtkBuilder *builder, const char *name)
{
	if (!builder || !name)
		return NULL;
	GCallback cb = g_hash_table_lookup(builder->callbacks, name);
	if (cb)
		return cb;
	if (builder->template_callbacks) {
		gpointer tpl_cb = g_hash_table_lookup(builder->template_callbacks, name);
		if (tpl_cb)
			return (GCallback)tpl_cb;
	}
	if (builder->scope && GTK_IS_BUILDER_CSCOPE(builder->scope)) {
		cb = gtk_builder_cscope_lookup_callback_symbol(
			GTK_BUILDER_CSCOPE(builder->scope), name);
		if (cb)
			return cb;
	}
	return (GCallback)dlsym(RTLD_DEFAULT, name);
}

static GCallback builder_resolve_callback(GtkBuilder *builder, const char *name)
{
	return dtk_builder_resolve_callback(builder, name);
}

static gboolean builder_connect_pending(GtkBuilder *builder, gpointer user_data)
{
	if (!builder->pending_signals)
		return TRUE;
	for (GSList *l = builder->pending_signals; l; l = l->next) {
		SignalRecord *rec = l->data;
		GCallback cb = builder_resolve_callback(builder, rec->handler_name);
		if (!cb) {
			g_warning("GtkBuilder: unknown signal handler '%s'",
				  rec->handler_name);
			continue;
		}
		GObject *connect_object = NULL;
		if (rec->connect_object_name)
			connect_object = builder_lookup_object(builder, rec->connect_object_name);
		if (!connect_object)
			connect_object = user_data ? G_OBJECT(user_data) :
						     builder->current_object;
		if (!connect_object)
			connect_object = rec->object;
		g_signal_connect_data(rec->object, rec->signal_name, cb, connect_object,
				      NULL, rec->flags);
	}
	g_slist_free_full(builder->pending_signals, signal_record_free);
	builder->pending_signals = NULL;
	return TRUE;
}

gboolean gtk_builder_connect_signals(GtkBuilder *builder, gpointer user_data)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), FALSE);
	return builder_connect_pending(builder, user_data);
}

void gtk_builder_connect_signals_full(GtkBuilder *builder,
				      void (*func)(GtkBuilder *, GObject *, const char *,
						   const char *, GObject *, int, gpointer),
				      gpointer user_data)
{
	g_return_if_fail(GTK_IS_BUILDER(builder));
	for (GSList *l = builder->pending_signals; l; l = l->next) {
		SignalRecord *rec = l->data;
		GObject *co = rec->connect_object_name ?
				      builder_lookup_object(builder, rec->connect_object_name) :
				      NULL;
		if (func)
			func(builder, rec->object, rec->signal_name, rec->handler_name, co,
			     (int)rec->flags, user_data);
	}
}

/* ------------------------------------------------------------------ */
/* Menus                                                               */
/* ------------------------------------------------------------------ */

static void menu_add_item(GMenu *menu, XmlNode *item_node)
{
	const char *label = NULL;
	const char *action = NULL;
	const char *target_text = NULL;
	GPtrArray *other_attrs = g_ptr_array_new_with_free_func(g_free);
	GPtrArray *other_vals = g_ptr_array_new_with_free_func(g_free);
	for (guint i = 0; item_node->children && i < item_node->children->len; i++) {
		XmlNode *attr = g_ptr_array_index(item_node->children, i);
		if (strcmp(attr->name, "attribute") != 0)
			continue;
		const char *name = xml_attr(attr, "name");
		if (!name)
			continue;
		char *value = xml_text_dup(attr, FALSE);
		if (strcmp(name, "label") == 0)
			label = value; /* lifetime handled below? keep in array */
		else if (strcmp(name, "action") == 0)
			action = value;
		else if (strcmp(name, "target") == 0)
			target_text = value;
		g_ptr_array_add(other_attrs, g_strdup(name));
		g_ptr_array_add(other_vals, value);
	}
	GMenuItem *item = g_menu_item_new(label, NULL);
	if (action)
		g_menu_item_set_action_and_target_value(item, action,
							target_text ?
								parse_variant_text(target_text) :
								NULL);
	for (guint i = 0; i < other_attrs->len; i++) {
		const char *name = g_ptr_array_index(other_attrs, i);
		const char *value = g_ptr_array_index(other_vals, i);
		if (strcmp(name, "label") == 0 || strcmp(name, "action") == 0 ||
		    strcmp(name, "target") == 0)
			continue;
		g_menu_item_set_attribute(item, name, "s", value);
	}
	g_menu_append_item(menu, item);
	g_object_unref(item);
	g_ptr_array_free(other_attrs, TRUE);
	g_ptr_array_free(other_vals, TRUE);
}

static GMenu *menu_model_from_node(XmlNode *node)
{
	GMenu *menu = g_menu_new();
	for (guint i = 0; node->children && i < node->children->len; i++) {
		XmlNode *child = g_ptr_array_index(node->children, i);
		if (strcmp(child->name, "item") == 0) {
			menu_add_item(menu, child);
		} else if (strcmp(child->name, "section") == 0) {
			GMenu *section = menu_model_from_node(child);
			const char *label = NULL;
			char *label_owned = NULL;
			for (guint j = 0; child->children && j < child->children->len; j++) {
				XmlNode *sub = g_ptr_array_index(child->children, j);
				if (strcmp(sub->name, "attribute") == 0 &&
				    g_strcmp0(xml_attr(sub, "name"), "label") == 0) {
					label_owned = xml_text_dup(sub, FALSE);
					label = label_owned;
					break;
				}
			}
			g_menu_append_section(menu, label, G_MENU_MODEL(section));
			g_free(label_owned);
			g_object_unref(section);
		} else if (strcmp(child->name, "submenu") == 0) {
			GMenu *submenu = menu_model_from_node(child);
			const char *label = xml_attr(child, "label");
			g_menu_append_submenu(menu, label, G_MENU_MODEL(submenu));
			g_object_unref(submenu);
		}
	}
	return menu;
}

GObject *dtk_builder_build_menu(GtkBuilder *builder, void *node_ptr, GError **error)
{
	XmlNode *node = node_ptr;
	(void)builder;
	(void)error;
	return G_OBJECT(menu_model_from_node(node));
}

/* ------------------------------------------------------------------ */
/* Widget templates                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject *widget;
	GParamSpec *pspec;
} TemplateSourceNotify;

static gboolean template_source_notify_idle(gpointer data)
{
	TemplateSourceNotify *rec = data;
	if (rec->widget && rec->pspec)
		g_object_notify_by_pspec(rec->widget, rec->pspec);
	g_clear_object(&rec->widget);
	g_free(rec);
	return G_SOURCE_REMOVE;
}

static void builder_schedule_template_source_notify(GtkBuilder *builder, GtkWidget *widget)
{
	if (!builder || !widget)
		return;
	GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	for (guint i = 0; i < builder->bindings->len; i++) {
		BindingRecord *rec = g_ptr_array_index(builder->bindings, i);
		GObject *source = builder_lookup_object(builder, rec->source_name);
		if (source != G_OBJECT(widget))
			continue;
		if (!rec->source_property ||
		    g_hash_table_contains(seen, rec->source_property))
			continue;
		GParamSpec *pspec = builder_find_property(G_OBJECT_GET_CLASS(widget), rec->source_property);
		if (!pspec)
			continue;
		g_hash_table_add(seen, g_strdup(rec->source_property));
		TemplateSourceNotify *pending = g_new0(TemplateSourceNotify, 1);
		pending->widget = g_object_ref(G_OBJECT(widget));
		pending->pspec = pspec;
		g_idle_add(template_source_notify_idle, pending);
	}
	g_hash_table_unref(seen);
}

gboolean gtk_builder_extend_with_template(GtkBuilder *builder, GObject *object,
					   GType template_type, const char *buffer,
					   gssize length, GError **error)
{
	g_return_val_if_fail(GTK_IS_BUILDER(builder), FALSE);
	g_return_val_if_fail(G_IS_OBJECT(object), FALSE);
	g_return_val_if_fail(template_type != G_TYPE_INVALID, FALSE);
	g_return_val_if_fail(g_type_name(template_type) != NULL, FALSE);
	g_return_val_if_fail(g_type_is_a(G_OBJECT_TYPE(object), template_type), FALSE);
	g_return_val_if_fail(buffer != NULL && buffer[0], FALSE);
	if (length < 0)
		length = (gssize)strlen(buffer);
	const char *type_name = g_type_name(template_type);
	if (type_name && gtk_builder_get_object(builder, type_name) != object)
		gtk_builder_expose_object(builder, type_name, object);
	for (GType parent = g_type_parent(template_type);
	     parent && parent != G_TYPE_OBJECT; parent = g_type_parent(parent)) {
		const char *pname = g_type_name(parent);
		if (pname && gtk_builder_get_object(builder, pname) != object)
			gtk_builder_expose_object(builder, pname, object);
	}
	builder->template_mode = TRUE;
	builder->template_type = template_type;
	builder->template_object = object;
	builder->template_widget = GTK_IS_WIDGET(object) ? GTK_WIDGET(object) : NULL;
	builder->template_class = GTK_IS_WIDGET(object) ?
		GTK_WIDGET_GET_CLASS(GTK_WIDGET(object)) : NULL;
	builder->template_callbacks = NULL;
	builder->template_bound_children = NULL;
	return builder_add_data(builder, buffer, (gsize)length, error);
}

void dtk_builder_init_template(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetClass *klass = GTK_WIDGET_CLASS(G_OBJECT_GET_CLASS(widget));
	const char *resource_name = NULL;
	GBytes *bytes = NULL;
	GHashTable *bound_children = NULL;
	GHashTable *callbacks = NULL;
	if (!dtk_widget_class_get_template(klass, &resource_name, &bytes, &bound_children,
					   &callbacks)) {
		g_warning("gtk_widget_init_template: class '%s' has no template",
			  G_OBJECT_TYPE_NAME(widget));
		return;
	}
	GBytes *resource_bytes = NULL;
	gsize len = 0;
	const char *data = NULL;
	if (bytes) {
		data = g_bytes_get_data(bytes, &len);
	} else if (resource_name) {
		GError *error = NULL;
		resource_bytes = g_resources_lookup_data(resource_name, 0, &error);
		if (!resource_bytes) {
			g_warning("gtk_widget_init_template: could not load '%s': %s",
				  resource_name, error ? error->message : "missing resource");
			g_clear_error(&error);
			return;
		}
		data = g_bytes_get_data(resource_bytes, &len);
	} else {
		return;
	}
	GtkBuilder *builder = gtk_builder_new();
	builder->template_mode = TRUE;
	builder->template_widget = widget;
	builder->template_object = G_OBJECT(widget);
	builder->template_type = G_OBJECT_TYPE(widget);
	builder->template_class = klass;
	builder->template_callbacks = callbacks;
	builder->template_bound_children = bound_children;
	builder->current_object = G_OBJECT(g_object_ref(widget));
	GError *error = NULL;
	if (!builder_add_data(builder, data, len, &error)) {
		g_warning("gtk_widget_init_template: failed to build '%s': %s",
			  resource_name ? resource_name : "<bytes>",
			  error ? error->message : "unknown error");
		g_clear_error(&error);
		g_clear_object(&builder->current_object);
		g_bytes_unref(resource_bytes);
		g_object_unref(builder);
		return;
	}
	/* Bind template child struct offsets (Vala/C template children). */
	if (bound_children) {
		GHashTableIter iter;
		gpointer key, value;
		g_hash_table_iter_init(&iter, bound_children);
		while (g_hash_table_iter_next(&iter, &key, &value)) {
			const char *name = key;
			gssize offset = *((gssize *)value);
			GObject *child = g_hash_table_lookup(builder->objects, name);
			if (!child) {
				g_warning("GtkBuilder: template child '%s' not found in '%s'",
					  name, resource_name ? resource_name : "<bytes>");
				continue;
			}
			if (offset != 0) {
				gpointer *slot = (gpointer *)((char *)widget + offset);
				*slot = child;
			}
			/* Also make sure the lookup table has it for get_template_child. */
			dtk_widget_template_child_register(widget, name, (GtkWidget *)child);
		}
	}
	/* Template bindings may use properties of the template widget itself.
	 * Notify them once after construction so handlers connected in the
	 * owning constructor (Vala's GObject-style construction) observe the
	 * initial values, just as they do for properties assigned after init. */
	builder_schedule_template_source_notify(builder, widget);

	/* Transfer all built objects to the template widget so top-level
	 * dialogs/menus survive builder destruction. */
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(widget);
	if (wpriv->template_objects)
		g_ptr_array_free(wpriv->template_objects, TRUE);
	wpriv->template_objects = builder->owned_objects;
	builder->owned_objects = NULL;
	/* Clear object lookup table before builder unref (owned by widget now). */
	g_hash_table_remove_all(builder->objects);
	g_clear_object(&builder->current_object);
	g_bytes_unref(resource_bytes);
	g_object_unref(builder);
}
