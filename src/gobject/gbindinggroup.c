/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* GBindingGroup implementation over DTK GBinding. */
#include <glib-object.h>

typedef struct {
	gchar *source_property;
	GObject *target;
	gchar *target_property;
	GBindingFlags flags;
	GBinding *binding;
	gpointer user_data;
	GDestroyNotify user_data_destroy;
} DTKBindingRecord;

typedef struct {
	GObject *source;
	GPtrArray *records;
} DTKBindingGroupPriv;

static void record_free(gpointer data)
{
	DTKBindingRecord *r = data;
	if (!r)
		return;
	if (r->binding) {
		g_binding_unbind(r->binding);
		r->binding = NULL;
	}
	g_free(r->source_property);
	g_free(r->target_property);
	if (r->target)
		g_object_unref(r->target);
	if (r->user_data_destroy)
		r->user_data_destroy(r->user_data);
	g_free(r);
}

G_DEFINE_TYPE(GBindingGroup, g_binding_group, G_TYPE_OBJECT)

static void g_binding_group_finalize(GObject *object)
{
	GBindingGroup *self = G_BINDING_GROUP(object);
	DTKBindingGroupPriv *priv = self->priv;
	if (priv) {
		if (priv->source)
			g_object_remove_weak_pointer(priv->source, (gpointer *)&priv->source);
		if (priv->records)
			g_ptr_array_unref(priv->records);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_binding_group_parent_class)->finalize(object);
}

static void g_binding_group_class_init(GBindingGroupClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_binding_group_finalize;
}

static void g_binding_group_init(GBindingGroup *self)
{
	DTKBindingGroupPriv *priv = g_new0(DTKBindingGroupPriv, 1);
	priv->records = g_ptr_array_new_with_free_func(record_free);
	self->priv = priv;
}

GBindingGroup *g_binding_group_new(void)
{
	return g_object_new(G_TYPE_BINDING_GROUP, NULL);
}

static void detach_bindings(DTKBindingGroupPriv *priv)
{
	for (guint i = 0; i < priv->records->len; i++) {
		DTKBindingRecord *r = g_ptr_array_index(priv->records, i);
		if (r->binding) {
			g_binding_unbind(r->binding);
			r->binding = NULL;
		}
	}
}

static void attach_bindings(GBindingGroup *self)
{
	DTKBindingGroupPriv *priv = self->priv;
	if (!priv->source)
		return;
	for (guint i = 0; i < priv->records->len; i++) {
		DTKBindingRecord *r = g_ptr_array_index(priv->records, i);
		if (!r->binding)
			r->binding = g_object_bind_property(priv->source, r->source_property,
							    r->target, r->target_property,
							    r->flags);
	}
}

static GBinding *add_binding(GBindingGroup *self, const gchar *source_property,
			     gpointer target, const gchar *target_property, GBindingFlags flags,
			     gpointer user_data, GDestroyNotify user_data_destroy)
{
	DTKBindingGroupPriv *priv = self->priv;
	DTKBindingRecord *r = g_new0(DTKBindingRecord, 1);
	r->source_property = g_strdup(source_property);
	r->target = g_object_ref(target);
	r->target_property = g_strdup(target_property);
	r->flags = flags;
	r->user_data = user_data;
	r->user_data_destroy = user_data_destroy;
	if (priv->source)
		r->binding = g_object_bind_property(priv->source, r->source_property,
						    r->target, r->target_property, r->flags);
	g_ptr_array_add(priv->records, r);
	return r->binding;
}

GBinding *g_binding_group_bind(GBindingGroup *self, const gchar *source_property,
			       gpointer target, const gchar *target_property, GBindingFlags flags)
{
	if (!G_IS_BINDING_GROUP(self) || !source_property || !G_IS_OBJECT(target) || !target_property)
		return NULL;
	return add_binding(self, source_property, target, target_property, flags, NULL, NULL);
}

GBinding *g_binding_group_bind_full(GBindingGroup *self, const gchar *source_property,
				    gpointer target, const gchar *target_property,
				    GBindingFlags flags, GBindingTransformFunc transform_to,
				    GBindingTransformFunc transform_from, gpointer user_data,
				    GDestroyNotify user_data_destroy)
{
	(void)transform_to; (void)transform_from;
	if (!G_IS_BINDING_GROUP(self) || !source_property || !G_IS_OBJECT(target) || !target_property)
		return NULL;
	return add_binding(self, source_property, target, target_property, flags,
			   user_data, user_data_destroy);
}

void g_binding_group_set_source(GBindingGroup *self, gpointer source)
{
	if (!G_IS_BINDING_GROUP(self))
		return;
	DTKBindingGroupPriv *priv = self->priv;
	if (source && !G_IS_OBJECT(source))
		return;
	if (priv->source == source)
		return;
	detach_bindings(priv);
	if (priv->source) {
		g_object_remove_weak_pointer(priv->source, (gpointer *)&priv->source);
		priv->source = NULL;
	}
	if (source) {
		priv->source = G_OBJECT(source);
		g_object_add_weak_pointer(priv->source, (gpointer *)&priv->source);
	}
	attach_bindings(self);
}

gpointer g_binding_group_dup_source(GBindingGroup *self)
{
	if (!G_IS_BINDING_GROUP(self) || !((DTKBindingGroupPriv *)self->priv)->source)
		return NULL;
	return g_object_ref(((DTKBindingGroupPriv *)self->priv)->source);
}
