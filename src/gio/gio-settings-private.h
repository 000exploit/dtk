/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef DTK_GIO_SETTINGS_PRIVATE_H
#define DTK_GIO_SETTINGS_PRIVATE_H

#include "gio-private.h"

typedef struct DTKEnumInfo {
	gint ref_count;
	gchar *id;
	gboolean is_flags;
	GPtrArray *nicks; /* gchar* */
	GArray *values; /* gint */
} DTKEnumInfo;

struct _GSettingsSchemaSource {
	gint ref_count;
	gchar *directory;
	GSettingsSchemaSource *parent;
	GHashTable *schemas; /* gchar* -> GSettingsSchema* (owned) */
	GHashTable *enums; /* gchar* -> DTKEnumInfo* (owned) */
};

struct _GSettingsSchema {
	gint ref_count;
	GSettingsSchemaSource *source;
	gchar *id;
	gchar *path;
	GHashTable *keys; /* gchar* -> GSettingsSchemaKey* (owned) */
	GHashTable *children; /* name -> schema_id */
};

struct _GSettingsSchemaKey {
	gint ref_count;
	GSettingsSchema *schema;
	gchar *name;
	gchar *type;
	gchar *summary;
	gchar *description;
	GVariant *default_value;
	gboolean has_range;
	GVariant *range_min;
	GVariant *range_max;
	gchar **choices;
	gchar *enum_id;
	gboolean is_enum;
	gboolean is_flags;
	DTKEnumInfo *enum_info; /* owned (compiled schemas) */
};

G_GNUC_INTERNAL gint dtk_enum_value_at(DTKEnumInfo *e, guint idx, gboolean *found);
G_GNUC_INTERNAL GSettingsSchemaKey *dtk_settings_schema_lookup_key_internal(
	GSettingsSchema *schema, const gchar *name);
G_GNUC_INTERNAL DTKEnumInfo *dtk_settings_schema_resolve_enum(GSettingsSchemaKey *key);
G_GNUC_INTERNAL gboolean dtk_settings_schema_has_range(GSettingsSchemaKey *key);
G_GNUC_INTERNAL GVariant *dtk_settings_schema_key_default(GSettingsSchemaKey *key);
G_GNUC_INTERNAL gboolean dtk_settings_schema_key_range_check_internal(GSettingsSchemaKey *key,
								       GVariant *value);

G_GNUC_INTERNAL GSettingsBackend *dtk_settings_backend_default_get(void);
G_GNUC_INTERNAL GVariant *dtk_settings_backend_read(GSettingsBackend *backend,
						    const gchar *full_key,
						    const GVariantType *expected_type,
						    gboolean default_value);
G_GNUC_INTERNAL GVariant *dtk_settings_backend_read_user(GSettingsBackend *backend,
							 const gchar *full_key,
							 const GVariantType *expected_type);
G_GNUC_INTERNAL gboolean dtk_settings_backend_write(GSettingsBackend *backend,
						    const gchar *full_key, GVariant *value,
						    gpointer origin_tag);
G_GNUC_INTERNAL gboolean dtk_settings_backend_reset(GSettingsBackend *backend,
						    const gchar *full_key, gpointer origin_tag);
G_GNUC_INTERNAL gboolean dtk_settings_backend_get_writable(GSettingsBackend *backend,
							   const gchar *full_key);
G_GNUC_INTERNAL void dtk_settings_backend_sync(GSettingsBackend *backend);
G_GNUC_INTERNAL void dtk_settings_backend_subscribe(GSettingsBackend *backend,
						    GSettings *settings);
G_GNUC_INTERNAL void dtk_settings_backend_unsubscribe(GSettingsBackend *backend,
						      GSettings *settings);
G_GNUC_INTERNAL void dtk_settings_backend_sync_default(void);

G_GNUC_INTERNAL void dtk_settings_emit_changed(GSettings *settings, const gchar *key);
G_GNUC_INTERNAL void dtk_settings_emit_writable_changed(GSettings *settings, const gchar *key);
G_GNUC_INTERNAL void dtk_settings_handle_backend_change(GSettings *settings, const gchar *full_key);

#endif
