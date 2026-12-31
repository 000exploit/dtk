/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GObject property bindings: one-way, bidirectional, sync-create,
 * boolean inversion and custom transform functions.
 */
#include "gobject-private.h"

#include <string.h>

struct _GBinding {
	GObject parent_instance;
	GWeakRef source;
	GWeakRef target;
	gchar *source_property;
	gchar *target_property;
	GBindingFlags flags;
	GBindingTransformFunc transform_to;
	GBindingTransformFunc transform_from;
	gpointer user_data;
	GDestroyNotify user_data_destroy;
	gulong source_handler_id;
	gulong target_handler_id;
	gboolean updating;
	gboolean destroying;
	gboolean source_weak;
	gboolean target_weak;
};

typedef struct _GBindingClass GBindingClass;
struct _GBindingClass {
	GObjectClass parent_class;
};

G_DEFINE_TYPE(GBinding, g_binding, G_TYPE_OBJECT)

static void dtk_binding_detach(GBinding *binding, gboolean source_gone, gboolean target_gone);

static void g_binding_finalize(GObject *object)
{
	GBinding *self = (GBinding *)object;
	dtk_binding_detach(self, TRUE, TRUE);
	g_free(self->source_property);
	g_free(self->target_property);
	if (self->user_data_destroy && self->user_data)
		self->user_data_destroy(self->user_data);
	G_OBJECT_CLASS(g_binding_parent_class)->finalize(object);
}

static void g_binding_init(GBinding *self)
{
	self->source_property = NULL;
	self->target_property = NULL;
	self->flags = G_BINDING_DEFAULT;
	self->transform_to = NULL;
	self->transform_from = NULL;
	self->user_data = NULL;
	self->user_data_destroy = NULL;
	self->source_handler_id = 0;
	self->target_handler_id = 0;
	self->updating = FALSE;
	self->destroying = FALSE;
	self->source_weak = FALSE;
	self->target_weak = FALSE;
	g_weak_ref_init(&self->source, NULL);
	g_weak_ref_init(&self->target, NULL);
}

static void g_binding_class_init(GBindingClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_binding_finalize;
}

GType g_binding_flags_get_type(void)
{
	return G_TYPE_FLAGS;
}

static void dtk_binding_source_gone(gpointer data, GObject *where);
static void dtk_binding_target_gone(gpointer data, GObject *where);

static void dtk_binding_detach(GBinding *binding, gboolean source_gone, gboolean target_gone)
{
	if (!binding || binding->destroying)
		return;
	binding->destroying = TRUE;
	GObject *source = binding->source._priv[0];
	GObject *target = binding->target._priv[0];
	if (source) {
		if (!source_gone && binding->source_handler_id)
			g_signal_handler_disconnect(source, binding->source_handler_id);
		if (!source_gone && binding->source_weak)
			g_object_weak_unref(source, dtk_binding_source_gone, binding);
	}
	if (target) {
		if (!target_gone && binding->target_handler_id)
			g_signal_handler_disconnect(target, binding->target_handler_id);
		if (!target_gone && binding->target_weak)
			g_object_weak_unref(target, dtk_binding_target_gone, binding);
	}
	binding->source_weak = FALSE;
	binding->target_weak = FALSE;
	binding->source_handler_id = 0;
	binding->target_handler_id = 0;
	g_weak_ref_clear(&binding->source);
	g_weak_ref_clear(&binding->target);
}

static void dtk_binding_teardown(GBinding *binding, gboolean source_gone, gboolean target_gone)
{
	if (!binding || binding->destroying)
		return;
	dtk_binding_detach(binding, source_gone, target_gone);
	g_object_unref(binding);
}

static void dtk_binding_source_gone(gpointer data, GObject *where)
{
	(void)where;
	GBinding *binding = data;
	binding->source_weak = FALSE;
	dtk_binding_teardown(binding, TRUE, FALSE);
}

static void dtk_binding_target_gone(gpointer data, GObject *where)
{
	(void)where;
	GBinding *binding = data;
	binding->target_weak = FALSE;
	dtk_binding_teardown(binding, FALSE, TRUE);
}


static gboolean dtk_binding_transform_value(GBinding *binding, const GValue *from_value,
					    GValue *to_value)
{
	if (binding->flags & G_BINDING_INVERT_BOOLEAN) {
		if (g_type_fundamental(from_value->g_type) == G_TYPE_BOOLEAN &&
		    g_type_fundamental(to_value->g_type) == G_TYPE_BOOLEAN) {
			g_value_set_boolean(to_value, !g_value_get_boolean(from_value));
			return TRUE;
		}
	}
	if (from_value->g_type == to_value->g_type) {
		g_value_copy(from_value, to_value);
		return TRUE;
	}
	if (g_value_type_compatible(from_value->g_type, to_value->g_type)) {
		g_value_copy(from_value, to_value);
		return TRUE;
	}
	return g_value_transform(from_value, to_value);
}

static void dtk_binding_update(GBinding *binding, gboolean source_to_target)
{
	if (!binding || binding->destroying || binding->updating)
		return;
	g_object_ref(binding);
	GObject *from = source_to_target ?
			 g_weak_ref_get(&binding->source) : g_weak_ref_get(&binding->target);
	GObject *to = source_to_target ?
		       g_weak_ref_get(&binding->target) : g_weak_ref_get(&binding->source);
	if (!from || !to) {
		if (from) g_object_unref(from);
		if (to) g_object_unref(to);
		g_object_unref(binding);
		return;
	}
	const gchar *from_prop = source_to_target ? binding->source_property :
						    binding->target_property;
	const gchar *to_prop = source_to_target ? binding->target_property :
						  binding->source_property;
	GParamSpec *from_pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(from),
							      from_prop);
	GParamSpec *to_pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(to), to_prop);
	if (!from_pspec || !to_pspec) {
		g_object_unref(from);
		g_object_unref(to);
		g_object_unref(binding);
		return;
	}
	GValue from_value = G_VALUE_INIT;
	GValue to_value = G_VALUE_INIT;
	g_value_init(&from_value, from_pspec->value_type);
	g_value_init(&to_value, to_pspec->value_type);
	g_object_get_property(from, from_prop, &from_value);
	gboolean ok = TRUE;
	GBindingTransformFunc transform = source_to_target ? binding->transform_to :
							      binding->transform_from;
	if (transform)
		ok = transform(binding, &from_value, &to_value, binding->user_data);
	else
		ok = dtk_binding_transform_value(binding, &from_value, &to_value);
	if (ok && !binding->destroying) {
		binding->updating = TRUE;
		g_object_set_property(to, to_prop, &to_value);
		binding->updating = FALSE;
	}
	g_value_unset(&from_value);
	g_value_unset(&to_value);
	g_object_unref(from);
	g_object_unref(to);
	g_object_unref(binding);
}

static void dtk_binding_source_notify(GObject *source, GParamSpec *pspec, gpointer data)
{
	(void)source;
	(void)pspec;
	GBinding *binding = data;
	if (!binding->destroying && !binding->updating)
		dtk_binding_update(binding, TRUE);
}

static void dtk_binding_target_notify(GObject *target, GParamSpec *pspec, gpointer data)
{
	(void)target;
	(void)pspec;
	GBinding *binding = data;
	if (!binding->destroying && !binding->updating)
		dtk_binding_update(binding, FALSE);
}

GBinding *g_object_bind_property_full(gpointer source, const gchar *source_property,
				      gpointer target, const gchar *target_property,
				      GBindingFlags flags, GBindingTransformFunc transform_to,
				      GBindingTransformFunc transform_from, gpointer user_data,
				      GDestroyNotify notify)
{
	if (!source || !target || !source_property || !target_property)
		return NULL;
	if (!G_IS_OBJECT(source) || !G_IS_OBJECT(target)) {
		g_warning("g_object_bind_property: source and target must be GObjects");
		return NULL;
	}
	GObject *src = G_OBJECT(source);
	GObject *dst = G_OBJECT(target);
	GParamSpec *src_pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(src),
							      source_property);
	GParamSpec *dst_pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(dst),
							      target_property);
	if (!src_pspec || !dst_pspec) {
		g_warning("g_object_bind_property: property '%s' or '%s' not found",
			  source_property, target_property);
		return NULL;
	}
	if (!(src_pspec->flags & G_PARAM_READABLE) || !(dst_pspec->flags & G_PARAM_WRITABLE)) {
		g_warning("g_object_bind_property: properties must be readable/writable");
		return NULL;
	}
	GBinding *binding = g_object_new(G_TYPE_BINDING, NULL);
	if (!binding)
		return NULL;
	binding->source_property = g_strdup(source_property);
	binding->target_property = g_strdup(target_property);
	binding->flags = flags;
	binding->transform_to = transform_to;
	binding->transform_from = transform_from;
	binding->user_data = user_data;
	binding->user_data_destroy = notify;
	g_weak_ref_set(&binding->source, source);
	g_weak_ref_set(&binding->target, target);
	g_object_weak_ref(src, dtk_binding_source_gone, binding);
	binding->source_weak = TRUE;
	g_object_weak_ref(dst, dtk_binding_target_gone, binding);
	binding->target_weak = TRUE;
	gchar *src_signal = g_strdup_printf("notify::%s", source_property);
	gchar *dst_signal = g_strdup_printf("notify::%s", target_property);
	binding->source_handler_id = g_signal_connect_data(
		src, src_signal, G_CALLBACK(dtk_binding_source_notify), binding, NULL, 0);
	if (flags & G_BINDING_BIDIRECTIONAL)
		binding->target_handler_id = g_signal_connect_data(
			dst, dst_signal, G_CALLBACK(dtk_binding_target_notify), binding, NULL, 0);
	g_free(src_signal);
	g_free(dst_signal);
	if (flags & G_BINDING_SYNC_CREATE)
		dtk_binding_update(binding, TRUE);
	return binding;
}

GBinding *g_object_bind_property(gpointer source, const gchar *source_property, gpointer target,
				 const gchar *target_property, GBindingFlags flags)
{
	return g_object_bind_property_full(source, source_property, target, target_property,
					   flags, NULL, NULL, NULL, NULL);
}

GBindingFlags g_binding_get_flags(GBinding *binding)
{
	return binding ? binding->flags : G_BINDING_DEFAULT;
}

GObject *g_binding_get_source(GBinding *binding)
{
	return binding ? binding->source._priv[0] : NULL;
}

GObject *g_binding_dup_source(GBinding *binding)
{
	return binding ? g_weak_ref_get(&binding->source) : NULL;
}

GObject *g_binding_get_target(GBinding *binding)
{
	return binding ? binding->target._priv[0] : NULL;
}

GObject *g_binding_dup_target(GBinding *binding)
{
	return binding ? g_weak_ref_get(&binding->target) : NULL;
}

const gchar *g_binding_get_source_property(GBinding *binding)
{
	return binding ? binding->source_property : NULL;
}

const gchar *g_binding_get_target_property(GBinding *binding)
{
	return binding ? binding->target_property : NULL;
}

void g_binding_unbind(GBinding *binding)
{
	if (!binding)
		return;
	dtk_binding_teardown(binding, FALSE, FALSE);
}
