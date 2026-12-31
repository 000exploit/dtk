/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSettings: GSettings object, typed accessors, delayed writes,
 * change/writable-changed signals and GObject property bindings.
 */
#include "gio-settings-private.h"

#include <string.h>

struct _GSettingsPrivate {
	GSettingsSchema *schema;
	GSettingsBackend *backend;
	gchar *path;
	gboolean delayed;
	GHashTable *pending; /* key -> GVariant* (NULL = pending reset) */
};

G_DEFINE_TYPE(GSettings, g_settings, G_TYPE_OBJECT)

static guint dtk_settings_changed_signal = 0;
static guint dtk_settings_writable_signal = 0;

void dtk_settings_handle_backend_change(GSettings *settings, const gchar *full_key);

/* ------------------------------------------------------------------ */
/* Bindings                                                            */
/* ------------------------------------------------------------------ */

typedef struct DTKSettingsBinding {
	struct DTKSettingsBinding *next;
	GWeakRef settings;
	GWeakRef object;
	gchar *key;
	gchar *property;
	GSettingsBindFlags flags;
	gboolean invert;
	gboolean writable_binding;
	GSettingsBindGetMapping get_mapping;
	GSettingsBindSetMapping set_mapping;
	gpointer user_data;
	GDestroyNotify destroy;
	gulong settings_handler;
	gulong object_handler;
	gboolean updating;
	gboolean dead;
} DTKSettingsBinding;

static DTKSettingsBinding *dtk_bindings = NULL;

static void dtk_binding_remove(DTKSettingsBinding *b, gboolean settings_gone,
			       gboolean object_gone);

static void dtk_binding_settings_gone(gpointer data, GObject *where)
{
	(void)where;
	dtk_binding_remove(data, TRUE, FALSE);
}

static void dtk_binding_object_gone(gpointer data, GObject *where)
{
	(void)where;
	dtk_binding_remove(data, FALSE, TRUE);
}

static void dtk_binding_remove(DTKSettingsBinding *b, gboolean settings_gone,
			       gboolean object_gone)
{
	if (!b || b->dead)
		return;
	b->dead = TRUE;
	DTKSettingsBinding **pp = &dtk_bindings;
	while (*pp) {
		if (*pp == b) {
			*pp = b->next;
			break;
		}
		pp = &(*pp)->next;
	}
	GSettings *settings = settings_gone ? NULL : g_weak_ref_get(&b->settings);
	GObject *object = object_gone ? NULL : g_weak_ref_get(&b->object);
	if (settings) {
		if (b->settings_handler)
			g_signal_handler_disconnect(settings, b->settings_handler);
		if (!settings_gone)
			g_object_weak_unref(G_OBJECT(settings), dtk_binding_settings_gone, b);
	}
	if (object) {
		if (b->object_handler)
			g_signal_handler_disconnect(object, b->object_handler);
		if (!object_gone)
			g_object_weak_unref(object, dtk_binding_object_gone, b);
	}
	if (b->destroy)
		b->destroy(b->user_data);
	g_weak_ref_clear(&b->settings);
	g_weak_ref_clear(&b->object);
	g_free(b->key);
	g_free(b->property);
	g_free(b);
	if (settings)
		g_object_unref(settings);
	if (object)
		g_object_unref(object);
}

static GSettingsSchemaKey *dtk_settings_lookup_key(GSettings *settings, const gchar *key,
						   gboolean warn)
{
	if (!settings || !settings->priv || !settings->priv->schema || !key)
		return NULL;
	GSettingsSchemaKey *k = dtk_settings_schema_lookup_key_internal(settings->priv->schema,
									key);
	if (!k) {
		if (warn)
			g_warning("Settings schema '%s' does not contain a key named '%s'",
				  settings->priv->schema->id, key);
		return NULL;
	}
	return g_settings_schema_key_ref(k);
}

static gchar *dtk_settings_full_key(GSettings *settings, const gchar *key)
{
	if (!settings || !settings->priv || !settings->priv->path || !key)
		return NULL;
	return g_strconcat(settings->priv->path, key, NULL);
}

static GVariant *dtk_settings_pending_lookup(GSettings *settings, const gchar *key,
					     gboolean *present)
{
	if (present)
		*present = FALSE;
	if (!settings || !settings->priv || !settings->priv->pending || !key)
		return NULL;
	gpointer val = NULL;
	if (!g_hash_table_lookup_extended(settings->priv->pending, key, NULL, &val))
		return NULL;
	if (present)
		*present = TRUE;
	return val;
}

static GVariant *dtk_settings_effective_value(GSettings *settings, GSettingsSchemaKey *skey,
					      const gchar *key)
{
	GVariant *pending = NULL;
	gboolean has_pending = FALSE;
	pending = dtk_settings_pending_lookup(settings, key, &has_pending);
	if (has_pending) {
		if (pending)
			return g_variant_ref(pending);
		return g_settings_schema_key_get_default_value(skey);
	}
	gchar *full = dtk_settings_full_key(settings, key);
	if (!full)
		return NULL;
	GVariant *v = dtk_settings_backend_read_user(settings->priv->backend, full,
						     (const GVariantType *)skey->type);
	g_free(full);
	if (v)
		return v;
	return g_settings_schema_key_get_default_value(skey);
}

void dtk_settings_emit_changed(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return;
	if (!dtk_settings_changed_signal)
		dtk_settings_changed_signal = g_signal_lookup("changed", G_TYPE_SETTINGS);
	if (!dtk_settings_changed_signal)
		return;
	g_signal_emit(settings, dtk_settings_changed_signal,
		      g_quark_from_string(key), key);
}

void dtk_settings_emit_writable_changed(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return;
	if (!dtk_settings_writable_signal)
		dtk_settings_writable_signal = g_signal_lookup("writable-changed", G_TYPE_SETTINGS);
	if (!dtk_settings_writable_signal)
		return;
	g_signal_emit(settings, dtk_settings_writable_signal,
		      g_quark_from_string(key), key);
}

void dtk_settings_handle_backend_change(GSettings *settings, const gchar *full_key)
{
	if (!settings || !settings->priv || !settings->priv->path || !full_key)
		return;
	gsize plen = strlen(settings->priv->path);
	if (strncmp(full_key, settings->priv->path, plen) != 0)
		return;
	const gchar *key = full_key + plen;
	if (!*key || strchr(key, '/') != NULL)
		return;
	dtk_settings_emit_changed(settings, key);
}

/* ------------------------------------------------------------------ */
/* Default GValue <-> GVariant mappings                                */
/* ------------------------------------------------------------------ */

static GVariant *dtk_default_set_mapping(const GValue *value,
					 const GVariantType *expected_type,
					 gpointer user_data)
{
	(void)expected_type;
	(void)user_data;
	if (!value)
		return NULL;
	GType ft = g_type_fundamental(value->g_type);
	switch (ft) {
	case G_TYPE_BOOLEAN:
		return g_variant_new_boolean(g_value_get_boolean(value));
	case G_TYPE_INT:
	case G_TYPE_ENUM:
		return g_variant_new_int32(g_value_get_int(value));
	case G_TYPE_UINT:
	case G_TYPE_FLAGS:
		return g_variant_new_uint32(g_value_get_uint(value));
	case G_TYPE_INT64:
		return g_variant_new_int64(g_value_get_int64(value));
	case G_TYPE_UINT64:
		return g_variant_new_uint64(g_value_get_uint64(value));
	case G_TYPE_DOUBLE:
		return g_variant_new_double(g_value_get_double(value));
	case G_TYPE_STRING: {
		const gchar *s = g_value_get_string(value);
		if (!s)
			return NULL;
		return g_variant_new_string(s);
	}
	default:
		return NULL;
	}
}

static gboolean dtk_default_get_mapping(GValue *value, GVariant *variant, gpointer user_data)
{
	(void)user_data;
	if (!value || !variant)
		return FALSE;
	GType ft = g_type_fundamental(value->g_type);
	if (ft == G_TYPE_BOOLEAN) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_BOOLEAN))
			return FALSE;
		g_value_set_boolean(value, g_variant_get_boolean(variant));
		return TRUE;
	}
	if (ft == G_TYPE_INT || ft == G_TYPE_ENUM) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_INT32) &&
		    !g_variant_is_of_type(variant, G_VARIANT_TYPE_HANDLE))
			return FALSE;
		g_value_set_int(value, g_variant_get_int32(variant));
		return TRUE;
	}
	if (ft == G_TYPE_UINT || ft == G_TYPE_FLAGS) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_UINT32))
			return FALSE;
		g_value_set_uint(value, g_variant_get_uint32(variant));
		return TRUE;
	}
	if (ft == G_TYPE_INT64) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_INT64))
			return FALSE;
		g_value_set_int64(value, g_variant_get_int64(variant));
		return TRUE;
	}
	if (ft == G_TYPE_UINT64) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_UINT64))
			return FALSE;
		g_value_set_uint64(value, g_variant_get_uint64(variant));
		return TRUE;
	}
	if (ft == G_TYPE_DOUBLE) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_DOUBLE))
			return FALSE;
		g_value_set_double(value, g_variant_get_double(variant));
		return TRUE;
	}
	if (ft == G_TYPE_STRING) {
		if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_STRING))
			return FALSE;
		g_value_set_string(value, g_variant_get_string(variant, NULL));
		return TRUE;
	}
	return FALSE;
}

static void dtk_binding_from_settings(DTKSettingsBinding *b)
{
	if (!b || b->dead || b->updating)
		return;
	GSettings *settings = g_weak_ref_get(&b->settings);
	GObject *object = g_weak_ref_get(&b->object);
	if (!settings || !object) {
		if (settings) g_object_unref(settings);
		if (object) g_object_unref(object);
		return;
	}
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object), b->property);
	if (!pspec) {
		g_object_unref(settings);
		g_object_unref(object);
		return;
	}
	GVariant *value = g_settings_get_value(settings, b->key);
	if (!value) {
		g_object_unref(settings);
		g_object_unref(object);
		return;
	}
	if (b->invert && g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) {
		GVariant *tmp = g_variant_ref_sink(
			g_variant_new_boolean(!g_variant_get_boolean(value)));
		g_variant_unref(value);
		value = tmp;
	}
	GValue gval = G_VALUE_INIT;
	g_value_init(&gval, pspec->value_type);
	GSettingsBindGetMapping mapping = b->get_mapping ? b->get_mapping : dtk_default_get_mapping;
	gboolean ok = mapping(&gval, value, b->user_data);
	g_variant_unref(value);
	if (ok) {
		b->updating = TRUE;
		g_object_set_property(object, b->property, &gval);
		b->updating = FALSE;
	}
	g_value_unset(&gval);
	g_object_unref(settings);
	g_object_unref(object);
}

static void dtk_binding_from_object(DTKSettingsBinding *b)
{
	if (!b || b->dead || b->updating || b->writable_binding)
		return;
	GSettings *settings = g_weak_ref_get(&b->settings);
	GObject *object = g_weak_ref_get(&b->object);
	if (!settings || !object) {
		if (settings) g_object_unref(settings);
		if (object) g_object_unref(object);
		return;
	}
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object), b->property);
	if (!pspec) {
		g_object_unref(settings);
		g_object_unref(object);
		return;
	}
	GValue gval = G_VALUE_INIT;
	g_value_init(&gval, pspec->value_type);
	g_object_get_property(object, b->property, &gval);
	if (b->invert && g_type_fundamental(pspec->value_type) == G_TYPE_BOOLEAN)
		g_value_set_boolean(&gval, !g_value_get_boolean(&gval));
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, b->key, FALSE);
	const GVariantType *expected = skey ?
		g_settings_schema_key_get_value_type(skey) : NULL;
	GSettingsBindSetMapping mapping = b->set_mapping ? b->set_mapping :
						dtk_default_set_mapping;
	GVariant *variant = mapping(&gval, expected, b->user_data);
	g_value_unset(&gval);
	if (skey)
		g_settings_schema_key_unref(skey);
	if (variant) {
		b->updating = TRUE;
		g_settings_set_value(settings, b->key, variant);
		b->updating = FALSE;
	}
	g_object_unref(settings);
	g_object_unref(object);
}

static void dtk_binding_settings_changed_cb(GSettings *settings, const gchar *key,
					    gpointer data)
{
	DTKSettingsBinding *b = data;
	(void)settings;
	if (!b || b->dead || b->writable_binding || !key)
		return;
	if (strcmp(key, b->key) != 0)
		return;
	if (!(b->flags & G_SETTINGS_BIND_GET) && b->flags != G_SETTINGS_BIND_DEFAULT)
		return;
	if (b->flags & G_SETTINGS_BIND_GET_NO_CHANGES)
		return;
	dtk_binding_from_settings(b);
}

static void dtk_binding_writable_changed_cb(GSettings *settings, const gchar *key,
					    gpointer data)
{
	DTKSettingsBinding *b = data;
	(void)settings;
	if (!b || b->dead || !b->writable_binding || !key)
		return;
	if (strcmp(key, b->key) != 0)
		return;
	GSettings *s = g_weak_ref_get(&b->settings);
	GObject *object = g_weak_ref_get(&b->object);
	if (!s || !object) {
		if (s) g_object_unref(s);
		if (object) g_object_unref(object);
		return;
	}
	gboolean writable = g_settings_is_writable(s, b->key);
	if (b->invert)
		writable = !writable;
	b->updating = TRUE;
	if (g_object_class_find_property(G_OBJECT_GET_CLASS(object), b->property)) {
		GValue val = G_VALUE_INIT;
		GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object),
								 b->property);
		g_value_init(&val, pspec->value_type);
		if (g_type_fundamental(pspec->value_type) == G_TYPE_BOOLEAN)
			g_value_set_boolean(&val, writable);
		else if (g_type_fundamental(pspec->value_type) == G_TYPE_STRING)
			g_value_set_string(&val, writable ? "true" : "false");
		g_object_set_property(object, b->property, &val);
		g_value_unset(&val);
	}
	b->updating = FALSE;
	g_object_unref(s);
	g_object_unref(object);
}

static void dtk_binding_object_notify_cb(GObject *object, GParamSpec *pspec, gpointer data)
{
	DTKSettingsBinding *b = data;
	(void)object;
	(void)pspec;
	if (!b || b->dead || b->writable_binding)
		return;
	if (!(b->flags & G_SETTINGS_BIND_SET) && b->flags != G_SETTINGS_BIND_DEFAULT)
		return;
	dtk_binding_from_object(b);
}

static DTKSettingsBinding *dtk_binding_create(GSettings *settings, const gchar *key,
					      gpointer object, const gchar *property,
					      GSettingsBindFlags flags, gboolean writable)
{
	DTKSettingsBinding *b = g_new0(DTKSettingsBinding, 1);
	g_weak_ref_init(&b->settings, settings);
	g_weak_ref_init(&b->object, object);
	b->key = g_strdup(key);
	b->property = g_strdup(property);
	b->flags = flags;
	b->writable_binding = writable;
	b->next = dtk_bindings;
	dtk_bindings = b;
	g_object_weak_ref(G_OBJECT(settings), dtk_binding_settings_gone, b);
	g_object_weak_ref(G_OBJECT(object), dtk_binding_object_gone, b);
	return b;
}

void g_settings_bind_with_mapping(GSettings *settings, const gchar *key, gpointer object,
				  const gchar *property, GSettingsBindFlags flags,
				  GSettingsBindGetMapping get_mapping,
				  GSettingsBindSetMapping set_mapping,
				  gpointer user_data, GDestroyNotify destroy)
{
	if (!settings || !key || !object || !property || !G_IS_OBJECT(object)) {
		g_warning("g_settings_bind_with_mapping: invalid arguments");
		return;
	}
	if (!dtk_settings_lookup_key(settings, key, TRUE)) {
		if (destroy)
			destroy(user_data);
		return;
	}
	if (!g_object_class_find_property(G_OBJECT_GET_CLASS(object), property)) {
		g_warning("g_settings_bind_with_mapping: object has no property '%s'", property);
		if (destroy)
			destroy(user_data);
		return;
	}
	if (flags == G_SETTINGS_BIND_DEFAULT)
		flags = (GSettingsBindFlags)(G_SETTINGS_BIND_GET | G_SETTINGS_BIND_SET);
	DTKSettingsBinding *b = dtk_binding_create(settings, key, object, property, flags, FALSE);
	b->get_mapping = get_mapping;
	b->set_mapping = set_mapping;
	b->user_data = user_data;
	b->destroy = destroy;
	gboolean do_get = (flags & G_SETTINGS_BIND_GET) != 0;
	gboolean do_set = (flags & G_SETTINGS_BIND_SET) != 0;
	if (do_get && !(flags & G_SETTINGS_BIND_GET_NO_CHANGES))
		b->settings_handler = g_signal_connect(settings, "changed",
						       G_CALLBACK(dtk_binding_settings_changed_cb),
						       b);
	if (do_set) {
		gchar *detailed = g_strdup_printf("notify::%s", property);
		b->object_handler = g_signal_connect(object, detailed,
						     G_CALLBACK(dtk_binding_object_notify_cb), b);
		g_free(detailed);
	}
	if (do_get)
		dtk_binding_from_settings(b);
	else if (do_set)
		dtk_binding_from_object(b);
}

void g_settings_bind(GSettings *settings, const gchar *key, gpointer object,
		     const gchar *property, GSettingsBindFlags flags)
{
	gboolean invert = (flags & G_SETTINGS_BIND_INVERT_BOOLEAN) != 0;
	if (flags == G_SETTINGS_BIND_DEFAULT)
		flags = (GSettingsBindFlags)(G_SETTINGS_BIND_GET | G_SETTINGS_BIND_SET);
	if (invert)
		flags = (GSettingsBindFlags)(flags & ~G_SETTINGS_BIND_INVERT_BOOLEAN);
	g_settings_bind_with_mapping(settings, key, object, property, flags,
				     NULL, NULL, NULL, NULL);
	if (invert) {
		/* Recreate an inverted simple binding: wrap default mappings. */
		GSettingsBindGetMapping gm = NULL;
		(void)gm;
		/* Implemented via the binding record created above: mark and resync. */
		DTKSettingsBinding *b = dtk_bindings;
		if (b && strcmp(b->key, key) == 0 && strcmp(b->property, property) == 0) {
			b->invert = TRUE;
			dtk_binding_from_settings(b);
		}
	}
}

void g_settings_bind_writable(GSettings *settings, const gchar *key, gpointer object,
			      const gchar *property, gboolean inverted)
{
	if (!settings || !key || !object || !property || !G_IS_OBJECT(object)) {
		g_warning("g_settings_bind_writable: invalid arguments");
		return;
	}
	if (!dtk_settings_lookup_key(settings, key, TRUE))
		return;
	if (!g_object_class_find_property(G_OBJECT_GET_CLASS(object), property)) {
		g_warning("g_settings_bind_writable: object has no property '%s'", property);
		return;
	}
	DTKSettingsBinding *b = dtk_binding_create(settings, key, object, property,
						   G_SETTINGS_BIND_DEFAULT, TRUE);
	b->invert = inverted;
	b->settings_handler = g_signal_connect(settings, "writable-changed",
					       G_CALLBACK(dtk_binding_writable_changed_cb), b);
	/* Set initial value. */
	gboolean writable = g_settings_is_writable(settings, key);
	if (inverted)
		writable = !writable;
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object), property);
	if (pspec) {
		GValue val = G_VALUE_INIT;
		g_value_init(&val, pspec->value_type);
		if (g_type_fundamental(pspec->value_type) == G_TYPE_BOOLEAN)
			g_value_set_boolean(&val, writable);
		else if (g_type_fundamental(pspec->value_type) == G_TYPE_STRING)
			g_value_set_string(&val, writable ? "true" : "false");
		b->updating = TRUE;
		g_object_set_property(object, property, &val);
		b->updating = FALSE;
		g_value_unset(&val);
	}
}

void g_settings_unbind(gpointer object, const gchar *property)
{
	if (!object || !property || !G_IS_OBJECT(object))
		return;
	DTKSettingsBinding *b = dtk_bindings;
	while (b) {
		DTKSettingsBinding *next = b->next;
		if (b->property && strcmp(b->property, property) == 0) {
			GObject *o = b->dead ? NULL : g_weak_ref_get(&b->object);
			if (o) {
				gboolean match = (o == G_OBJECT(object));
				g_object_unref(o);
				if (match)
					dtk_binding_remove(b, FALSE, FALSE);
			}
		}
		b = next;
	}
}

/* ------------------------------------------------------------------ */
/* GSettings core                                                      */
/* ------------------------------------------------------------------ */

static void g_settings_finalize(GObject *object)
{
	GSettings *self = (GSettings *)object;
	GSettingsPrivate *priv = self ? self->priv : NULL;
	if (priv) {
		if (priv->backend)
			dtk_settings_backend_unsubscribe(priv->backend, self);
		if (priv->pending)
			g_hash_table_unref(priv->pending);
		if (priv->backend)
			g_object_unref(priv->backend);
		if (priv->schema)
			g_settings_schema_unref(priv->schema);
		g_free(priv->path);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_settings_parent_class)->finalize(object);
}

static void g_settings_init(GSettings *self)
{
	GSettingsPrivate *priv = g_new0(GSettingsPrivate, 1);
	priv->pending = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					      (GDestroyNotify)g_variant_unref);
	self->priv = priv;
}

static void g_settings_class_init(GSettingsClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_settings_finalize;
	dtk_settings_changed_signal = g_signal_new("changed", G_TYPE_SETTINGS,
		G_SIGNAL_RUN_LAST | G_SIGNAL_DETAILED,
		G_STRUCT_OFFSET(GSettingsClass, changed), NULL, NULL, NULL,
		G_TYPE_NONE, 1, G_TYPE_STRING);
	dtk_settings_writable_signal = g_signal_new("writable-changed", G_TYPE_SETTINGS,
		G_SIGNAL_RUN_LAST | G_SIGNAL_DETAILED,
		G_STRUCT_OFFSET(GSettingsClass, writable_changed), NULL, NULL, NULL,
		G_TYPE_NONE, 1, G_TYPE_STRING);
}

static GSettings *dtk_settings_construct(GSettingsSchema *schema, GSettingsBackend *backend,
					 const gchar *path)
{
	if (!schema) {
		g_warning("GSettings: schema is NULL");
		return NULL;
	}
	const gchar *use_path = path ? path : schema->path;
	if (!use_path || !*use_path) {
		g_warning("Settings schema '%s' is relocatable and has no path", schema->id);
		return NULL;
	}
	gsize plen = strlen(use_path);
	if (use_path[0] != '/' || use_path[plen - 1] != '/') {
		g_warning("g_settings_new_with_path: path '%s' must start and end with '/'",
			  use_path);
		return NULL;
	}
	if (!backend) {
		backend = dtk_settings_backend_default_get();
		if (!backend)
			return NULL;
	}
	g_object_ref(backend);
	GSettings *settings = g_object_new(G_TYPE_SETTINGS, NULL);
	GSettingsPrivate *priv = settings->priv;
	priv->schema = g_settings_schema_ref(schema);
	priv->backend = backend;
	priv->path = g_strdup(use_path);
	priv->delayed = FALSE;
	dtk_settings_backend_subscribe(backend, settings);
	return settings;
}

GSettings *g_settings_new(const gchar *schema_id)
{
	if (!schema_id)
		return NULL;
	GSettingsSchemaSource *source = g_settings_schema_source_get_default();
	if (!source) {
		g_warning("g_settings_new: no schema source available");
		return NULL;
	}
	GSettingsSchema *schema = g_settings_schema_source_lookup(source, schema_id, TRUE);
	if (!schema) {
		g_warning("Settings schema '%s' is not installed", schema_id);
		return NULL;
	}
	GSettings *settings = dtk_settings_construct(schema, NULL, schema->path);
	g_settings_schema_unref(schema);
	return settings;
}

GSettings *g_settings_new_with_path(const gchar *schema_id, const gchar *path)
{
	if (!schema_id || !path)
		return NULL;
	GSettingsSchemaSource *source = g_settings_schema_source_get_default();
	if (!source)
		return NULL;
	GSettingsSchema *schema = g_settings_schema_source_lookup(source, schema_id, TRUE);
	if (!schema) {
		g_warning("Settings schema '%s' is not installed", schema_id);
		return NULL;
	}
	GSettings *settings = dtk_settings_construct(schema, NULL, path);
	g_settings_schema_unref(schema);
	return settings;
}

GSettings *g_settings_new_with_backend(const gchar *schema_id, GSettingsBackend *backend)
{
	if (!schema_id || !backend)
		return NULL;
	GSettingsSchemaSource *source = g_settings_schema_source_get_default();
	if (!source)
		return NULL;
	GSettingsSchema *schema = g_settings_schema_source_lookup(source, schema_id, TRUE);
	if (!schema) {
		g_warning("Settings schema '%s' is not installed", schema_id);
		return NULL;
	}
	GSettings *settings = dtk_settings_construct(schema, backend, schema->path);
	g_settings_schema_unref(schema);
	return settings;
}

GSettings *g_settings_new_with_backend_and_path(const gchar *schema_id,
						GSettingsBackend *backend, const gchar *path)
{
	if (!schema_id || !backend || !path)
		return NULL;
	GSettingsSchemaSource *source = g_settings_schema_source_get_default();
	if (!source)
		return NULL;
	GSettingsSchema *schema = g_settings_schema_source_lookup(source, schema_id, TRUE);
	if (!schema) {
		g_warning("Settings schema '%s' is not installed", schema_id);
		return NULL;
	}
	GSettings *settings = dtk_settings_construct(schema, backend, path);
	g_settings_schema_unref(schema);
	return settings;
}

GSettings *g_settings_new_full(GSettingsSchema *schema, GSettingsBackend *backend,
			       const gchar *path)
{
	return dtk_settings_construct(schema, backend, path);
}

GVariant *g_settings_get_value(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return NULL;
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return NULL;
	GVariant *v = dtk_settings_effective_value(settings, skey, key);
	g_settings_schema_key_unref(skey);
	return v;
}

GVariant *g_settings_get_user_value(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return NULL;
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return NULL;
	GVariant *pending = NULL;
	gboolean has_pending = FALSE;
	pending = dtk_settings_pending_lookup(settings, key, &has_pending);
	if (has_pending) {
		GVariant *out = pending ? g_variant_ref(pending) : NULL;
		g_settings_schema_key_unref(skey);
		return out;
	}
	gchar *full = dtk_settings_full_key(settings, key);
	GVariant *v = dtk_settings_backend_read_user(settings->priv->backend, full,
						     (const GVariantType *)skey->type);
	g_free(full);
	g_settings_schema_key_unref(skey);
	return v;
}

GVariant *g_settings_get_default_value(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return NULL;
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return NULL;
	GVariant *v = g_settings_schema_key_get_default_value(skey);
	g_settings_schema_key_unref(skey);
	return v;
}

gboolean g_settings_set_value(GSettings *settings, const gchar *key, GVariant *value)
{
	if (!settings || !key || !value) {
		g_warning("g_settings_set_value: invalid arguments");
		return FALSE;
	}
	GVariant *owned = g_variant_ref_sink(value);
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey) {
		g_variant_unref(owned);
		return FALSE;
	}
	if (!g_variant_is_of_type(owned, (const GVariantType *)skey->type)) {
		g_warning("g_settings_set_value: value for key '%s' in schema '%s' has wrong type",
			  key, settings->priv->schema->id);
		g_settings_schema_key_unref(skey);
		g_variant_unref(owned);
		return FALSE;
	}
	if (!g_settings_schema_key_range_check(skey, owned)) {
		g_warning("g_settings_set_value: value for key '%s' in schema '%s' is outside of valid range",
			  key, settings->priv->schema->id);
		g_settings_schema_key_unref(skey);
		g_variant_unref(owned);
		return FALSE;
	}
	GVariant *old = dtk_settings_effective_value(settings, skey, key);
	if (old && g_variant_equal(old, owned)) {
		g_variant_unref(old);
		g_settings_schema_key_unref(skey);
		g_variant_unref(owned);
		return TRUE;
	}
	if (old)
		g_variant_unref(old);
	if (settings->priv->delayed) {
		g_hash_table_replace(settings->priv->pending, g_strdup(key), owned);
		g_settings_schema_key_unref(skey);
		dtk_settings_emit_changed(settings, key);
		return TRUE;
	}
	gchar *full = dtk_settings_full_key(settings, key);
	gboolean ok = dtk_settings_backend_write(settings->priv->backend, full, owned, settings);
	g_free(full);
	g_settings_schema_key_unref(skey);
	g_variant_unref(owned);
	if (ok)
		dtk_settings_emit_changed(settings, key);
	return ok;
}

gboolean g_settings_set(GSettings *settings, const gchar *key, const gchar *format, ...)
{
	if (!settings || !key || !format)
		return FALSE;
	va_list ap;
	va_start(ap, format);
	GVariant *value = g_variant_new_va(format, NULL, &ap);
	va_end(ap);
	if (!value) {
		g_warning("g_settings_set: invalid format string");
		return FALSE;
	}
	return g_settings_set_value(settings, key, value);
}

void g_settings_get(GSettings *settings, const gchar *key, const gchar *format, ...)
{
	if (!settings || !key || !format)
		return;
	GVariant *value = g_settings_get_value(settings, key);
	if (!value)
		return;
	va_list ap;
	va_start(ap, format);
	g_variant_get_va(value, format, NULL, &ap);
	va_end(ap);
	g_variant_unref(value);
}

void g_settings_reset(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return;
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return;
	GVariant *old = dtk_settings_effective_value(settings, skey, key);
	GVariant *def = g_settings_schema_key_get_default_value(skey);
	gboolean changed = !old || !def || !g_variant_equal(old, def);
	if (old) g_variant_unref(old);
	if (def) g_variant_unref(def);
	if (!changed) {
		g_settings_schema_key_unref(skey);
		return;
	}
	if (settings->priv->delayed) {
		g_hash_table_replace(settings->priv->pending, g_strdup(key), NULL);
		g_settings_schema_key_unref(skey);
		dtk_settings_emit_changed(settings, key);
		return;
	}
	gchar *full = dtk_settings_full_key(settings, key);
	gboolean ok = dtk_settings_backend_reset(settings->priv->backend, full, settings);
	g_free(full);
	g_settings_schema_key_unref(skey);
	if (ok)
		dtk_settings_emit_changed(settings, key);
}

gint g_settings_get_int(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return 0;
	gint out = 0;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT64)) {
		gint64 x = g_variant_get_int64(v);
		out = (gint)x;
	} else if (g_variant_is_of_type(v, G_VARIANT_TYPE_UINT32)) {
		out = (gint)g_variant_get_uint32(v);
	} else if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT32) ||
		   g_variant_is_of_type(v, G_VARIANT_TYPE_HANDLE)) {
		out = g_variant_get_int32(v);
	}
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_int(GSettings *settings, const gchar *key, gint value)
{
	GVariant *v = g_variant_new_int32(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gint64 g_settings_get_int64(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return 0;
	gint64 out = 0;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT32))
		out = (gint64)g_variant_get_int32(v);
	else if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT64))
		out = g_variant_get_int64(v);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_int64(GSettings *settings, const gchar *key, gint64 value)
{
	GVariant *v = g_variant_new_int64(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

guint g_settings_get_uint(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return 0;
	guint out = 0;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_UINT32))
		out = g_variant_get_uint32(v);
	else if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT32))
		out = (guint)g_variant_get_int32(v);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_uint(GSettings *settings, const gchar *key, guint value)
{
	GVariant *v = g_variant_new_uint32(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

guint64 g_settings_get_uint64(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return 0;
	guint64 out = 0;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_UINT64))
		out = g_variant_get_uint64(v);
	else if (g_variant_is_of_type(v, G_VARIANT_TYPE_UINT32))
		out = (guint64)g_variant_get_uint32(v);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_uint64(GSettings *settings, const gchar *key, guint64 value)
{
	GVariant *v = g_variant_new_uint64(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gchar *g_settings_get_string(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return NULL;
	gchar *out = g_variant_dup_string(v, NULL);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_string(GSettings *settings, const gchar *key, const gchar *value)
{
	if (!value)
		return FALSE;
	GVariant *v = g_variant_new_string(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gboolean g_settings_get_boolean(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return FALSE;
	gboolean out = FALSE;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN))
		out = g_variant_get_boolean(v);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_boolean(GSettings *settings, const gchar *key, gboolean value)
{
	GVariant *v = g_variant_new_boolean(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gdouble g_settings_get_double(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return 0.0;
	gdouble out = 0.0;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_DOUBLE))
		out = g_variant_get_double(v);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_double(GSettings *settings, const gchar *key, gdouble value)
{
	GVariant *v = g_variant_new_double(value);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gchar **g_settings_get_strv(GSettings *settings, const gchar *key)
{
	GVariant *v = g_settings_get_value(settings, key);
	if (!v)
		return NULL;
	gchar **out = NULL;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING_ARRAY))
		out = g_variant_dup_strv(v, NULL);
	g_variant_unref(v);
	return out;
}

gboolean g_settings_set_strv(GSettings *settings, const gchar *key,
			     const gchar *const *value)
{
	GVariant *v = g_variant_new_strv(value, -1);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gint g_settings_get_enum(GSettings *settings, const gchar *key)
{
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return 0;
	if (skey->type && strcmp(skey->type, "i") == 0) {
		g_settings_schema_key_unref(skey);
		return g_settings_get_int(settings, key);
	}
	GVariant *v = g_settings_get_value(settings, key);
	if (!v) {
		g_settings_schema_key_unref(skey);
		return 0;
	}
	const gchar *nick = g_variant_get_string(v, NULL);
	DTKEnumInfo *info = dtk_settings_schema_resolve_enum(skey);
	gint result = 0;
	if (info && nick) {
		gboolean found = FALSE;
		for (guint i = 0; i < info->nicks->len; i++) {
			if (g_strcmp0(info->nicks->pdata[i], nick) == 0) {
				result = dtk_enum_value_at(info, i, &found);
				break;
			}
		}
	} else if (skey->choices && nick) {
		for (guint i = 0; skey->choices[i]; i++) {
			if (strcmp(skey->choices[i], nick) == 0) {
				result = (gint)i;
				break;
			}
		}
	}
	g_variant_unref(v);
	g_settings_schema_key_unref(skey);
	return result;
}

gboolean g_settings_set_enum(GSettings *settings, const gchar *key, gint value)
{
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return FALSE;
	if (skey->type && strcmp(skey->type, "i") == 0) {
		g_settings_schema_key_unref(skey);
		return g_settings_set_int(settings, key, value);
	}
	DTKEnumInfo *info = dtk_settings_schema_resolve_enum(skey);
	const gchar *nick = NULL;
	if (info) {
		for (guint i = 0; i < info->nicks->len && i < info->values->len; i++) {
			gboolean found = FALSE;
			gint val = dtk_enum_value_at(info, i, &found);
			if (found && val == value) {
				nick = info->nicks->pdata[i];
				break;
			}
		}
	} else if (skey->choices && value >= 0) {
		gint i = 0;
		for (i = 0; skey->choices[i]; i++) {
			if (i == value) {
				nick = skey->choices[i];
				break;
			}
		}
	}
	if (!nick) {
		g_warning("g_settings_set_enum: invalid enum value %d for key '%s' in schema '%s'",
			  value, key, settings->priv->schema->id);
		g_settings_schema_key_unref(skey);
		return FALSE;
	}
	GVariant *v = g_variant_new_string(nick);
	g_settings_schema_key_unref(skey);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

guint g_settings_get_flags(GSettings *settings, const gchar *key)
{
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return 0;
	if (skey->type && strcmp(skey->type, "u") == 0) {
		g_settings_schema_key_unref(skey);
		return g_settings_get_uint(settings, key);
	}
	GVariant *v = g_settings_get_value(settings, key);
	if (!v) {
		g_settings_schema_key_unref(skey);
		return 0;
	}
	DTKEnumInfo *info = dtk_settings_schema_resolve_enum(skey);
	guint result = 0;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING_ARRAY)) {
		gsize n_children = g_variant_n_children(v);
		for (gsize j = 0; j < n_children; j++) {
			GVariant *c = g_variant_get_child_value(v, j);
			const gchar *nick = (c && g_variant_is_of_type(c, G_VARIANT_TYPE_STRING)) ?
					    g_variant_get_string(c, NULL) : NULL;
			if (!nick) {
				if (c) g_variant_unref(c);
				continue;
			}
			if (info) {
				for (guint i = 0; i < info->nicks->len; i++) {
					if (strcmp(info->nicks->pdata[i], nick) == 0) {
						gboolean found = FALSE;
						gint val = dtk_enum_value_at(info, i, &found);
						if (found)
							result |= (guint)val;
						break;
					}
				}
			} else if (skey->choices) {
				for (guint i = 0; skey->choices[i]; i++) {
					if (strcmp(skey->choices[i], nick) == 0) {
						result |= (1u << i);
						break;
					}
				}
			}
			if (c)
				g_variant_unref(c);
		}
	}
	g_variant_unref(v);
	g_settings_schema_key_unref(skey);
	return result;
}

gboolean g_settings_set_flags(GSettings *settings, const gchar *key, guint value)
{
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return FALSE;
	if (skey->type && strcmp(skey->type, "u") == 0) {
		g_settings_schema_key_unref(skey);
		return g_settings_set_uint(settings, key, value);
	}
	DTKEnumInfo *info = dtk_settings_schema_resolve_enum(skey);
	GPtrArray *nicks = g_ptr_array_new_with_free_func(g_free);
	if (info) {
		for (guint i = 0; i < info->nicks->len && i < info->values->len; i++) {
			gboolean found = FALSE;
			gint val = dtk_enum_value_at(info, i, &found);
			if (found && val != 0 && (value & (guint)val) == (guint)val)
				g_ptr_array_add(nicks, g_strdup(info->nicks->pdata[i]));
		}
	} else if (skey->choices) {
		for (guint i = 0; skey->choices[i]; i++) {
			if (value & (1u << i))
				g_ptr_array_add(nicks, g_strdup(skey->choices[i]));
		}
	}
	g_ptr_array_add(nicks, NULL);
	GVariant *v = g_variant_new_strv((const gchar *const *)nicks->pdata, -1);
	g_ptr_array_unref(nicks);
	g_settings_schema_key_unref(skey);
	if (!v)
		return FALSE;
	return g_settings_set_value(settings, key, v);
}

gchar **g_settings_list_keys(GSettings *settings)
{
	if (!settings || !settings->priv || !settings->priv->schema)
		return NULL;
	return g_settings_schema_list_keys(settings->priv->schema);
}

gchar **g_settings_list_children(GSettings *settings)
{
	if (!settings || !settings->priv || !settings->priv->schema)
		return NULL;
	return g_settings_schema_list_children(settings->priv->schema);
}

GSettings *g_settings_get_child(GSettings *settings, const gchar *name)
{
	if (!settings || !name || !settings->priv || !settings->priv->schema)
		return NULL;
	GSettingsSchema *schema = settings->priv->schema;
	const gchar *child_id = g_hash_table_lookup(schema->children, name);
	gchar *generated = NULL;
	if (!child_id) {
		generated = g_strdup_printf("%s.%s", schema->id, name);
		child_id = generated;
	}
	GSettingsSchema *child_schema = g_settings_schema_source_lookup(schema->source,
									child_id, TRUE);
	g_free(generated);
	if (!child_schema) {
		g_warning("g_settings_get_child: no child schema '%s'", child_id);
		return NULL;
	}
	gchar *child_path = g_strconcat(settings->priv->path, name, "/", NULL);
	GSettings *child = dtk_settings_construct(child_schema, settings->priv->backend,
						  child_path);
	g_free(child_path);
	g_settings_schema_unref(child_schema);
	return child;
}

gboolean g_settings_is_writable(GSettings *settings, const gchar *name)
{
	if (!settings || !name)
		return FALSE;
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, name, FALSE);
	if (!skey)
		return FALSE;
	g_settings_schema_key_unref(skey);
	gchar *full = dtk_settings_full_key(settings, name);
	gboolean writable = dtk_settings_backend_get_writable(settings->priv->backend, full);
	g_free(full);
	return writable;
}

void g_settings_delay(GSettings *settings)
{
	if (!settings || !settings->priv)
		return;
	settings->priv->delayed = TRUE;
}

void g_settings_apply(GSettings *settings)
{
	if (!settings || !settings->priv)
		return;
	if (!settings->priv->pending || g_hash_table_size(settings->priv->pending) == 0)
		return;
	GHashTableIter iter;
	gpointer key, val;
	g_hash_table_iter_init(&iter, settings->priv->pending);
	while (g_hash_table_iter_next(&iter, &key, &val)) {
		const gchar *k = key;
		GVariant *v = val;
		gchar *full = dtk_settings_full_key(settings, k);
		if (v)
			dtk_settings_backend_write(settings->priv->backend, full, v, settings);
		else
			dtk_settings_backend_reset(settings->priv->backend, full, settings);
		g_free(full);
	}
	g_hash_table_remove_all(settings->priv->pending);
}

void g_settings_revert(GSettings *settings)
{
	if (!settings || !settings->priv)
		return;
	if (!settings->priv->pending || g_hash_table_size(settings->priv->pending) == 0)
		return;
	/* Emit changed for keys whose effective value reverts. */
	GHashTableIter iter;
	gpointer key, val;
	g_hash_table_iter_init(&iter, settings->priv->pending);
	while (g_hash_table_iter_next(&iter, &key, &val)) {
		const gchar *k = key;
		GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, k, FALSE);
		if (!skey)
			continue;
		GVariant *old = NULL;
		if (val)
			old = g_variant_ref(val);
		else
			old = g_settings_schema_key_get_default_value(skey);
		/* Value after dropping pending. */
		gchar *full = dtk_settings_full_key(settings, k);
		GVariant *now = dtk_settings_backend_read_user(settings->priv->backend, full,
							       (const GVariantType *)skey->type);
		g_free(full);
		if (!now)
			now = g_settings_schema_key_get_default_value(skey);
		gboolean differs = old && now && !g_variant_equal(old, now);
		if (differs)
			dtk_settings_emit_changed(settings, k);
		if (old) g_variant_unref(old);
		if (now) g_variant_unref(now);
		g_settings_schema_key_unref(skey);
	}
	g_hash_table_remove_all(settings->priv->pending);
}

gboolean g_settings_get_has_unapplied(GSettings *settings)
{
	if (!settings || !settings->priv || !settings->priv->pending)
		return FALSE;
	return g_hash_table_size(settings->priv->pending) > 0;
}

void g_settings_sync(void)
{
	dtk_settings_backend_sync_default();
}

GVariant *g_settings_get_range(GSettings *settings, const gchar *key)
{
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return NULL;
	GVariant *r = g_settings_schema_key_get_range(skey);
	g_settings_schema_key_unref(skey);
	return r;
}

gboolean g_settings_range_check(GSettings *settings, const gchar *key, GVariant *value)
{
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return FALSE;
	gboolean ok = g_settings_schema_key_range_check(skey, value);
	g_settings_schema_key_unref(skey);
	return ok;
}

gpointer g_settings_get_mapped(GSettings *settings, const gchar *key,
			       GSettingsGetMapping mapping, gpointer user_data)
{
	if (!settings || !key || !mapping)
		return NULL;
	GVariant *v = g_settings_get_value(settings, key);
	if (v) {
		gpointer result = NULL;
		if (mapping(v, &result, user_data)) {
			g_variant_unref(v);
			return result;
		}
		g_variant_unref(v);
	}
	gpointer result = NULL;
	if (mapping(NULL, &result, user_data))
		return result;
	return NULL;
}

/* Simple GSettings action wrapper */
typedef struct DTKSettingsAction {
	GSettings *settings; /* strong ref */
	gchar *key;
} DTKSettingsAction;

static void dtk_settings_action_change_state(GSimpleAction *action, GVariant *value,
					     gpointer data)
{
	DTKSettingsAction *sa = data;
	(void)action;
	if (!sa || !sa->settings || !sa->key || !value)
		return;
	g_settings_set_value(sa->settings, sa->key, value);
}

static void dtk_settings_action_activate(GSimpleAction *action, GVariant *parameter,
					 gpointer data)
{
	DTKSettingsAction *sa = data;
	(void)action;
	(void)parameter;
	if (!sa || !sa->settings || !sa->key)
		return;
	/* For boolean keys activate toggles; otherwise reset to default. */
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(sa->settings, sa->key, FALSE);
	if (!skey)
		return;
	if (skey->type && strcmp(skey->type, "b") == 0)
		g_settings_set_boolean(sa->settings, sa->key,
				       !g_settings_get_boolean(sa->settings, sa->key));
	else
		g_settings_reset(sa->settings, sa->key);
	g_settings_schema_key_unref(skey);
}

static void dtk_settings_action_free(gpointer data)
{
	DTKSettingsAction *sa = data;
	if (!sa)
		return;
	if (sa->settings)
		g_object_unref(sa->settings);
	g_free(sa->key);
	g_free(sa);
}

GAction *g_settings_create_action(GSettings *settings, const gchar *key)
{
	if (!settings || !key)
		return NULL;
	GSettingsSchemaKey *skey = dtk_settings_lookup_key(settings, key, TRUE);
	if (!skey)
		return NULL;
	GVariant *initial = g_settings_get_value(settings, key);
	if (!initial) {
		g_settings_schema_key_unref(skey);
		return NULL;
	}
	gchar *aname = g_strdup(key);
	for (gchar *p = aname; *p; p++)
		if (*p == '_')
			*p = '-';
	GSimpleAction *action = g_simple_action_new_stateful(aname,
		(const GVariantType *)skey->type, initial);
	g_free(aname);
	g_variant_unref(initial);
	g_settings_schema_key_unref(skey);
	if (!action)
		return NULL;
	/* Store settings/key association via action data qdata; connect signals. */
	DTKSettingsAction *sa = g_new0(DTKSettingsAction, 1);
	sa->settings = g_object_ref(settings);
	sa->key = g_strdup(key);
	g_signal_connect(action, "change-state",
			 G_CALLBACK(dtk_settings_action_change_state), sa);
	g_signal_connect(action, "activate",
			 G_CALLBACK(dtk_settings_action_activate), sa);
	g_object_set_data_full(G_OBJECT(action), "dtk-settings-action", sa,
			       (GDestroyNotify)dtk_settings_action_free);
	return G_ACTION(action);
}
