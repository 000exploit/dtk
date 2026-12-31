/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBuilderListItemFactory — instantiates UI templates for list items. */
#include "gtk-private.h"

#include <gtk/gtkbuilderlistitemfactory.h>

struct _GtkBuilderListItemFactory {
	GtkListItemFactory parent_instance;
};

typedef struct {
	GtkBuilderScope *scope;
	GBytes *bytes;
	GBytes *data;
	char *resource;
} GtkBuilderListItemFactoryPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkBuilderListItemFactory,
				 gtk_builder_list_item_factory,
				 GTK_TYPE_LIST_ITEM_FACTORY)

enum {
	BLIF_PROP_0,
	BLIF_PROP_BYTES,
	BLIF_PROP_RESOURCE,
	BLIF_PROP_SCOPE,
	N_BLIF_PROPS
};
static GParamSpec *blif_props[N_BLIF_PROPS];

static GtkBuilderListItemFactoryPrivate *blif_priv(GtkBuilderListItemFactory *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   GTK_TYPE_BUILDER_LIST_ITEM_FACTORY);
}

static void blif_setup(GtkListItemFactory *factory, GObject *item)
{
	GtkBuilderListItemFactoryPrivate *priv =
		blif_priv(GTK_BUILDER_LIST_ITEM_FACTORY(factory));
	if (!priv->data && !priv->bytes)
		return;
	GBytes *data = priv->data ? priv->data : priv->bytes;
	gsize len = 0;
	const char *bytes = data ? g_bytes_get_data(data, &len) : NULL;
	if (!bytes || len == 0)
		return;
	GtkBuilder *builder = gtk_builder_new();
	if (priv->scope)
		gtk_builder_set_scope(builder, priv->scope);
	gtk_builder_set_current_object(builder, item);
	GError *error = NULL;
	GType template_type = GTK_IS_LIST_HEADER(item) ? GTK_TYPE_LIST_HEADER :
						      GTK_TYPE_LIST_ITEM;
	if (!gtk_builder_extend_with_template(builder, item, template_type,
					      bytes, (gssize)len, &error)) {
		g_critical("Error building template for list item: %s",
			   error ? error->message : "unknown error");
		g_clear_error(&error);
		g_object_unref(builder);
		return;
	}
	/* The list item now owns its child widget tree (via parenting refs);
	 * drop the builder's construction references so recycled rows don't
	 * leak their widgets. */
	dtk_builder_release_owned_objects(builder);
	g_object_unref(builder);
}

static void blif_get_property(GObject *object, guint prop_id, GValue *value,
			      GParamSpec *pspec)
{
	(void)pspec;
	GtkBuilderListItemFactoryPrivate *priv =
		blif_priv(GTK_BUILDER_LIST_ITEM_FACTORY(object));
	switch (prop_id) {
	case BLIF_PROP_BYTES:
		g_value_set_boxed(value, priv->bytes);
		break;
	case BLIF_PROP_RESOURCE:
		g_value_set_string(value, priv->resource);
		break;
	case BLIF_PROP_SCOPE:
		g_value_set_object(value, priv->scope);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static gboolean blif_set_bytes(GtkBuilderListItemFactory *self, GBytes *bytes)
{
	GtkBuilderListItemFactoryPrivate *priv = blif_priv(self);
	if (!bytes)
		return FALSE;
	if (priv->bytes) {
		g_critical("Data for GtkBuilderListItemFactory has already been set.");
		return FALSE;
	}
	priv->bytes = g_bytes_ref(bytes);
	priv->data = g_bytes_ref(bytes);
	return TRUE;
}

static void blif_set_property(GObject *object, guint prop_id, const GValue *value,
			      GParamSpec *pspec)
{
	(void)pspec;
	GtkBuilderListItemFactory *self = GTK_BUILDER_LIST_ITEM_FACTORY(object);
	GtkBuilderListItemFactoryPrivate *priv = blif_priv(self);
	switch (prop_id) {
	case BLIF_PROP_BYTES:
		blif_set_bytes(self, g_value_get_boxed(value));
		break;
	case BLIF_PROP_RESOURCE: {
		const char *resource = g_value_get_string(value);
		if (!resource)
			break;
		GError *error = NULL;
		GBytes *bytes = g_resources_lookup_data(resource, 0, &error);
		if (bytes) {
			if (blif_set_bytes(self, bytes))
				priv->resource = g_strdup(resource);
			g_bytes_unref(bytes);
		} else {
			g_critical("Unable to load resource for list item template: %s",
				   error ? error->message : "missing resource");
			g_clear_error(&error);
		}
		break;
	}
	case BLIF_PROP_SCOPE:
		if (priv->scope)
			g_object_unref(priv->scope);
		priv->scope = g_value_dup_object(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void blif_finalize(GObject *object)
{
	GtkBuilderListItemFactoryPrivate *priv =
		blif_priv(GTK_BUILDER_LIST_ITEM_FACTORY(object));
	g_clear_object(&priv->scope);
	if (priv->bytes)
		g_bytes_unref(priv->bytes);
	if (priv->data)
		g_bytes_unref(priv->data);
	g_free(priv->resource);
	priv->bytes = priv->data = NULL;
	priv->resource = NULL;
	G_OBJECT_CLASS(gtk_builder_list_item_factory_parent_class)->finalize(object);
}

static void gtk_builder_list_item_factory_class_init(GtkBuilderListItemFactoryClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkListItemFactoryClass *factory_class = GTK_LIST_ITEM_FACTORY_CLASS(klass);
	object_class->get_property = blif_get_property;
	object_class->set_property = blif_set_property;
	object_class->finalize = blif_finalize;
	factory_class->setup = blif_setup;

	blif_props[BLIF_PROP_BYTES] = g_param_spec_boxed(
		"bytes", "Bytes", "UI definition bytes", G_TYPE_BYTES,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	blif_props[BLIF_PROP_RESOURCE] = g_param_spec_string(
		"resource", "Resource", "UI definition resource path", NULL,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	blif_props[BLIF_PROP_SCOPE] = g_param_spec_object(
		"scope", "Scope", "Builder scope", GTK_TYPE_BUILDER_SCOPE,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	g_object_class_install_properties(object_class, N_BLIF_PROPS, blif_props);
}

static void gtk_builder_list_item_factory_init(GtkBuilderListItemFactory *self)
{
	(void)self;
}

GtkListItemFactory *gtk_builder_list_item_factory_new_from_bytes(GtkBuilderScope *scope,
								  GBytes *bytes)
{
	g_return_val_if_fail(bytes != NULL, NULL);
	return g_object_new(GTK_TYPE_BUILDER_LIST_ITEM_FACTORY, "bytes", bytes, "scope", scope,
			    NULL);
}

GtkListItemFactory *gtk_builder_list_item_factory_new_from_resource(
	GtkBuilderScope *scope, const char *resource_path)
{
	g_return_val_if_fail(scope == NULL || GTK_IS_BUILDER_SCOPE(scope), NULL);
	g_return_val_if_fail(resource_path != NULL, NULL);
	return g_object_new(GTK_TYPE_BUILDER_LIST_ITEM_FACTORY, "resource", resource_path,
			    "scope", scope, NULL);
}

GBytes *gtk_builder_list_item_factory_get_bytes(GtkBuilderListItemFactory *self)
{
	g_return_val_if_fail(GTK_IS_BUILDER_LIST_ITEM_FACTORY(self), NULL);
	return blif_priv(self)->bytes;
}

const char *gtk_builder_list_item_factory_get_resource(GtkBuilderListItemFactory *self)
{
	g_return_val_if_fail(GTK_IS_BUILDER_LIST_ITEM_FACTORY(self), NULL);
	return blif_priv(self)->resource;
}

GtkBuilderScope *gtk_builder_list_item_factory_get_scope(GtkBuilderListItemFactory *self)
{
	g_return_val_if_fail(GTK_IS_BUILDER_LIST_ITEM_FACTORY(self), NULL);
	return blif_priv(self)->scope;
}
