/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSettings backends: in-memory, persistent keyfile (atomic replace)
 * and read-only null. No dconf/D-Bus dependency.
 */
#include "gio-settings-private.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef enum {
	DTK_BACKEND_MEMORY,
	DTK_BACKEND_KEYFILE,
	DTK_BACKEND_NULL
} DTKBackendKind;

struct _GSettingsBackendPrivate {
	GMutex lock;
	DTKBackendKind kind;
	GHashTable *values; /* memory: full path -> GVariant* (owned) */
	gchar *filename;
	gchar *root_path;
	gchar *root_group;
	GKeyFile *kf;
	GPtrArray *subscribers; /* GSettings* raw, protected by lock */
};
typedef struct _GSettingsBackendPrivate DTKSettingsBackendPriv;

G_DEFINE_TYPE(GSettingsBackend, g_settings_backend, G_TYPE_OBJECT)

static void g_settings_backend_finalize(GObject *object)
{
	GSettingsBackend *backend = (GSettingsBackend *)object;
	DTKSettingsBackendPriv *priv = backend ? backend->priv : NULL;
	if (priv) {
		if (priv->values)
			g_hash_table_unref(priv->values);
		if (priv->kf)
			g_key_file_unref(priv->kf);
		if (priv->subscribers)
			g_ptr_array_unref(priv->subscribers);
		g_free(priv->filename);
		g_free(priv->root_path);
		g_free(priv->root_group);
		g_mutex_clear(&priv->lock);
		g_free(priv);
		backend->priv = NULL;
	}
	G_OBJECT_CLASS(g_settings_backend_parent_class)->finalize(object);
}

static void g_settings_backend_init(GSettingsBackend *self)
{
	DTKSettingsBackendPriv *priv = g_new0(DTKSettingsBackendPriv, 1);
	g_mutex_init(&priv->lock);
	priv->kind = DTK_BACKEND_MEMORY;
	priv->values = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					     (GDestroyNotify)g_variant_unref);
	priv->subscribers = g_ptr_array_new();
	self->priv = priv;
}

static void g_settings_backend_class_init(GSettingsBackendClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_settings_backend_finalize;
}

/* ------------------------------------------------------------------ */
/* Keyfile path helpers and persistence                                */
/* ------------------------------------------------------------------ */

static gchar *dtk_backend_normalize_root(const gchar *root)
{
	if (!root || !*root)
		return g_strdup("/");
	GString *s = g_string_new(NULL);
	if (root[0] != '/')
		g_string_append_c(s, '/');
	g_string_append(s, root);
	if (s->len == 0 || s->str[s->len - 1] != '/')
		g_string_append_c(s, '/');
	return g_string_free_and_steal(s);
}

static gboolean dtk_backend_split_key(DTKSettingsBackendPriv *priv, const gchar *full_key,
				      gchar **group_out, gchar **name_out)
{
	if (!priv || !full_key || full_key[0] != '/')
		return FALSE;
	const gchar *rel = full_key + 1;
	gsize root_len = strlen(priv->root_path);
	if (root_len > 1 && g_str_has_prefix(full_key, priv->root_path))
		rel = full_key + root_len;
	else if (root_len == 1 && strcmp(priv->root_path, "/") == 0)
		rel = full_key + 1;
	if (!*rel)
		return FALSE;
	const gchar *slash = strrchr(rel, '/');
	gchar *group;
	gchar *name;
	if (!slash) {
		group = g_strdup(priv->root_group ? priv->root_group : "settings");
		name = g_strdup(rel);
	} else {
		if (slash == rel)
			group = g_strdup(priv->root_group ? priv->root_group : "settings");
		else
			group = g_strndup(rel, (gsize)(slash - rel));
		name = g_strdup(slash + 1);
	}
	if (!*name) {
		g_free(group);
		g_free(name);
		return FALSE;
	}
	if (group_out)
		*group_out = group;
	else
		g_free(group);
	if (name_out)
		*name_out = name;
	else
		g_free(name);
	return TRUE;
}

static void dtk_backend_keyfile_save_locked(DTKSettingsBackendPriv *priv)
{
	if (!priv || priv->kind != DTK_BACKEND_KEYFILE || !priv->kf || !priv->filename)
		return;
	gchar *dirname = g_path_get_dirname(priv->filename);
	if (dirname) {
		g_mkdir_with_parents(dirname, 0700);
		g_free(dirname);
	}
	gsize len = 0;
	GError *err = NULL;
	gchar *data = g_key_file_to_data(priv->kf, &len, &err);
	if (!data) {
		g_clear_error(&err);
		return;
	}
	gchar *tmp = g_strdup_printf("%s.tmp.%ld", priv->filename, (long)getpid());
	int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0) {
		g_free(tmp);
		g_free(data);
		return;
	}
	gsize written = 0;
	gboolean ok = TRUE;
	while (written < len) {
		ssize_t n = write(fd, data + written, len - written);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			ok = FALSE;
			break;
		}
		written += (gsize)n;
	}
	if (ok)
		(void)fsync(fd);
	close(fd);
	if (ok && rename(tmp, priv->filename) != 0)
		ok = FALSE;
	if (!ok)
		unlink(tmp);
	g_free(tmp);
	g_free(data);
}

static void dtk_backend_keyfile_load_locked(DTKSettingsBackendPriv *priv)
{
	if (!priv || !priv->kf || !priv->filename)
		return;
	if (g_file_test(priv->filename, G_FILE_TEST_EXISTS)) {
		GError *err = NULL;
		g_key_file_load_from_file(priv->kf, priv->filename, G_KEY_FILE_NONE, &err);
		g_clear_error(&err);
	}
}

static gboolean dtk_backend_keyfile_writable(DTKSettingsBackendPriv *priv)
{
	if (!priv || !priv->filename)
		return FALSE;
	if (g_file_test(priv->filename, G_FILE_TEST_EXISTS))
		return access(priv->filename, W_OK) == 0;
	gchar *dirname = g_path_get_dirname(priv->filename);
	gboolean ok = TRUE;
	if (dirname) {
		if (g_file_test(dirname, G_FILE_TEST_EXISTS)) {
			ok = access(dirname, W_OK | X_OK) == 0;
		} else {
			/* Find the nearest existing parent. */
			gchar *parent = g_path_get_dirname(dirname);
			while (parent && !g_file_test(parent, G_FILE_TEST_EXISTS)) {
				gchar *next = g_path_get_dirname(parent);
				if (!next || strcmp(next, parent) == 0) {
					g_free(next);
					break;
				}
				g_free(parent);
				parent = next;
			}
			if (parent)
				ok = access(parent, W_OK | X_OK) == 0;
			g_free(parent);
		}
		g_free(dirname);
	}
	return ok;
}

/* ------------------------------------------------------------------ */
/* Internal backend operations                                         */
/* ------------------------------------------------------------------ */

static void dtk_backend_notify_locked_unlocked(DTKSettingsBackendPriv *priv,
					       const gchar *full_key, gpointer origin_tag)
{
	GPtrArray *targets = g_ptr_array_new();
	g_mutex_lock(&priv->lock);
	if (priv->subscribers) {
		for (guint i = 0; i < priv->subscribers->len; i++) {
			GSettings *s = priv->subscribers->pdata[i];
			if (!s || s == (GSettings *)origin_tag)
				continue;
			g_ptr_array_add(targets, g_object_ref(s));
		}
	}
	g_mutex_unlock(&priv->lock);
	for (guint i = 0; i < targets->len; i++) {
		GSettings *s = targets->pdata[i];
		dtk_settings_handle_backend_change(s, full_key);
		g_object_unref(s);
	}
	g_ptr_array_unref(targets);
}

static void dtk_backend_notify_key(GSettingsBackend *backend, const gchar *full_key,
				   gpointer origin_tag)
{
	if (!backend || !backend->priv || !full_key)
		return;
	DTKSettingsBackendPriv *priv = backend->priv;
	dtk_backend_notify_locked_unlocked(priv, full_key, origin_tag);
}

GVariant *dtk_settings_backend_read_user(GSettingsBackend *backend, const gchar *full_key,
					 const GVariantType *expected_type)
{
	if (!backend || !backend->priv || !full_key)
		return NULL;
	DTKSettingsBackendPriv *priv = backend->priv;
	if (priv->kind == DTK_BACKEND_NULL)
		return NULL;
	if (priv->kind == DTK_BACKEND_MEMORY) {
		g_mutex_lock(&priv->lock);
		GVariant *v = g_hash_table_lookup(priv->values, full_key);
		GVariant *out = v ? g_variant_ref(v) : NULL;
		g_mutex_unlock(&priv->lock);
		if (out && expected_type && !g_variant_is_of_type(out, expected_type)) {
			g_variant_unref(out);
			return NULL;
		}
		return out;
	}
	gchar *group = NULL;
	gchar *name = NULL;
	if (!dtk_backend_split_key(priv, full_key, &group, &name))
		return NULL;
	g_mutex_lock(&priv->lock);
	gchar *text = NULL;
	if (priv->kf && g_key_file_has_key(priv->kf, group, name, NULL))
		text = g_key_file_get_value(priv->kf, group, name, NULL);
	g_mutex_unlock(&priv->lock);
	g_free(group);
	g_free(name);
	if (!text)
		return NULL;
	GVariant *v = NULL;
	if (expected_type) {
		GError *err = NULL;
		v = g_variant_parse(expected_type, text, NULL, NULL, &err);
		g_clear_error(&err);
	} else {
		GError *err = NULL;
		v = g_variant_parse(NULL, text, NULL, NULL, &err);
		g_clear_error(&err);
	}
	g_free(text);
	return v;
}

GVariant *dtk_settings_backend_read(GSettingsBackend *backend, const gchar *full_key,
				    const GVariantType *expected_type,
				    gboolean default_value)
{
	(void)default_value;
	return dtk_settings_backend_read_user(backend, full_key, expected_type);
}

gboolean dtk_settings_backend_write(GSettingsBackend *backend, const gchar *full_key,
				    GVariant *value, gpointer origin_tag)
{
	if (!backend || !backend->priv || !full_key || !value)
		return FALSE;
	DTKSettingsBackendPriv *priv = backend->priv;
	if (priv->kind == DTK_BACKEND_NULL)
		return FALSE;
	if (priv->kind == DTK_BACKEND_MEMORY) {
		GVariant *copy = g_variant_ref(value);
		g_mutex_lock(&priv->lock);
		g_hash_table_replace(priv->values, g_strdup(full_key), copy);
		g_mutex_unlock(&priv->lock);
		dtk_backend_notify_key(backend, full_key, origin_tag);
		return TRUE;
	}
	/* Keyfile */
	gchar *text = g_variant_print(value, FALSE);
	if (!text)
		return FALSE;
	gchar *group = NULL;
	gchar *name = NULL;
	if (!dtk_backend_split_key(priv, full_key, &group, &name)) {
		g_free(text);
		return FALSE;
	}
	g_mutex_lock(&priv->lock);
	if (!priv->kf)
		priv->kf = g_key_file_new();
	g_key_file_set_value(priv->kf, group, name, text);
	dtk_backend_keyfile_save_locked(priv);
	g_mutex_unlock(&priv->lock);
	g_free(text);
	g_free(group);
	g_free(name);
	dtk_backend_notify_key(backend, full_key, origin_tag);
	return TRUE;
}

gboolean dtk_settings_backend_reset(GSettingsBackend *backend, const gchar *full_key,
				    gpointer origin_tag)
{
	if (!backend || !backend->priv || !full_key)
		return FALSE;
	DTKSettingsBackendPriv *priv = backend->priv;
	if (priv->kind == DTK_BACKEND_NULL)
		return FALSE;
	if (priv->kind == DTK_BACKEND_MEMORY) {
		g_mutex_lock(&priv->lock);
		gboolean removed = g_hash_table_remove(priv->values, full_key);
		g_mutex_unlock(&priv->lock);
		if (removed)
			dtk_backend_notify_key(backend, full_key, origin_tag);
		return TRUE;
	}
	gchar *group = NULL;
	gchar *name = NULL;
	if (!dtk_backend_split_key(priv, full_key, &group, &name))
		return FALSE;
	gboolean removed = FALSE;
	g_mutex_lock(&priv->lock);
	if (priv->kf) {
		removed = g_key_file_remove_key(priv->kf, group, name, NULL);
		if (removed)
			dtk_backend_keyfile_save_locked(priv);
	}
	g_mutex_unlock(&priv->lock);
	g_free(group);
	g_free(name);
	if (removed)
		dtk_backend_notify_key(backend, full_key, origin_tag);
	return TRUE;
}

gboolean dtk_settings_backend_get_writable(GSettingsBackend *backend, const gchar *full_key)
{
	if (!backend || !backend->priv || !full_key)
		return FALSE;
	DTKSettingsBackendPriv *priv = backend->priv;
	if (priv->kind == DTK_BACKEND_NULL)
		return FALSE;
	if (priv->kind == DTK_BACKEND_MEMORY)
		return TRUE;
	return dtk_backend_keyfile_writable(priv);
}

void dtk_settings_backend_sync(GSettingsBackend *backend)
{
	if (!backend || !backend->priv)
		return;
	DTKSettingsBackendPriv *priv = backend->priv;
	if (priv->kind == DTK_BACKEND_KEYFILE) {
		g_mutex_lock(&priv->lock);
		dtk_backend_keyfile_save_locked(priv);
		g_mutex_unlock(&priv->lock);
	}
}

void dtk_settings_backend_subscribe(GSettingsBackend *backend, GSettings *settings)
{
	if (!backend || !backend->priv || !settings)
		return;
	DTKSettingsBackendPriv *priv = backend->priv;
	g_mutex_lock(&priv->lock);
	if (!g_ptr_array_find(priv->subscribers, settings, NULL))
		g_ptr_array_add(priv->subscribers, settings);
	g_mutex_unlock(&priv->lock);
}

void dtk_settings_backend_unsubscribe(GSettingsBackend *backend, GSettings *settings)
{
	if (!backend || !backend->priv || !settings)
		return;
	DTKSettingsBackendPriv *priv = backend->priv;
	g_mutex_lock(&priv->lock);
	for (guint i = 0; i < priv->subscribers->len; i++) {
		if (priv->subscribers->pdata[i] == settings) {
			g_ptr_array_remove_index(priv->subscribers, i);
			break;
		}
	}
	g_mutex_unlock(&priv->lock);
}

/* Public virtual methods / constructors */

static GVariant *dtk_backend_vfunc_read(GSettingsBackend *backend, const gchar *key,
					const GVariantType *expected_type, gboolean default_value)
{
	return dtk_settings_backend_read(backend, key, expected_type, default_value);
}

static gboolean dtk_backend_vfunc_get_writable(GSettingsBackend *backend, const gchar *key)
{
	return dtk_settings_backend_get_writable(backend, key);
}

static gboolean dtk_backend_vfunc_write(GSettingsBackend *backend, const gchar *key,
					GVariant *value, gpointer origin_tag)
{
	return dtk_settings_backend_write(backend, key, value, origin_tag);
}

static void dtk_backend_vfunc_reset(GSettingsBackend *backend, const gchar *key,
				    gpointer origin_tag)
{
	dtk_settings_backend_reset(backend, key, origin_tag);
}

static void dtk_backend_vfunc_sync(GSettingsBackend *backend)
{
	dtk_settings_backend_sync(backend);
}

static GSettingsBackend *dtk_backend_create(DTKBackendKind kind, const gchar *filename,
					    const gchar *root_path, const gchar *root_group)
{
	GSettingsBackend *backend = g_object_new(G_TYPE_SETTINGS_BACKEND, NULL);
	DTKSettingsBackendPriv *priv = backend->priv;
	priv->kind = kind;
	if (kind == DTK_BACKEND_KEYFILE) {
		priv->filename = g_strdup(filename);
		priv->root_path = dtk_backend_normalize_root(root_path);
		priv->root_group = g_strdup(root_group && *root_group ? root_group : "settings");
		priv->kf = g_key_file_new();
		g_mutex_lock(&priv->lock);
		dtk_backend_keyfile_load_locked(priv);
		g_mutex_unlock(&priv->lock);
	}
	GSettingsBackendClass *klass = G_SETTINGS_BACKEND_GET_CLASS(backend);
	klass->read = dtk_backend_vfunc_read;
	klass->get_writable = dtk_backend_vfunc_get_writable;
	klass->write = dtk_backend_vfunc_write;
	klass->reset = dtk_backend_vfunc_reset;
	klass->sync = dtk_backend_vfunc_sync;
	return backend;
}

GSettingsBackend *g_memory_settings_backend_new(void)
{
	return dtk_backend_create(DTK_BACKEND_MEMORY, NULL, NULL, NULL);
}

GSettingsBackend *g_null_settings_backend_new(void)
{
	return dtk_backend_create(DTK_BACKEND_NULL, NULL, NULL, NULL);
}

GSettingsBackend *g_keyfile_settings_backend_new(const gchar *filename,
						 const gchar *root_path,
						 const gchar *root_group)
{
	if (!filename || !*filename) {
		g_warning("g_keyfile_settings_backend_new: filename must not be empty");
		return NULL;
	}
	return dtk_backend_create(DTK_BACKEND_KEYFILE, filename, root_path, root_group);
}

static GMutex dtk_default_backend_lock;
static GSettingsBackend *dtk_default_backend = NULL;

GSettingsBackend *dtk_settings_backend_default_get(void)
{
	g_mutex_lock(&dtk_default_backend_lock);
	if (!dtk_default_backend) {
		const gchar *env = g_getenv("GSETTINGS_BACKEND");
		if (env && g_str_has_prefix(env, "memory")) {
			dtk_default_backend = dtk_backend_create(DTK_BACKEND_MEMORY, NULL, NULL, NULL);
		} else if (env && g_str_has_prefix(env, "null")) {
			dtk_default_backend = dtk_backend_create(DTK_BACKEND_NULL, NULL, NULL, NULL);
		} else if (env && g_str_has_prefix(env, "keyfile:")) {
			const gchar *fn = env + strlen("keyfile:");
			dtk_default_backend = dtk_backend_create(DTK_BACKEND_KEYFILE,
								 fn[0] ? fn : NULL, "/", "settings");
			if (!dtk_default_backend)
				dtk_default_backend = dtk_backend_create(DTK_BACKEND_MEMORY, NULL, NULL, NULL);
		} else if (!env || !*env || g_str_has_prefix(env, "keyfile")) {
			gchar *fn = g_build_filename(g_get_user_config_dir(),
						     "glib-2.0", "settings", "keyfile", NULL);
			dtk_default_backend = dtk_backend_create(DTK_BACKEND_KEYFILE, fn, "/", "settings");
			g_free(fn);
		} else {
			if (env && strlen(env) > 0)
				g_warning("GSettings backend '%s' is not available in DTK; using memory backend", env);
			dtk_default_backend = dtk_backend_create(DTK_BACKEND_MEMORY, NULL, NULL, NULL);
		}
	}
	GSettingsBackend *ret = dtk_default_backend;
	g_mutex_unlock(&dtk_default_backend_lock);
	return ret;
}

GSettingsBackend *g_settings_backend_get_default(void)
{
	GSettingsBackend *b = dtk_settings_backend_default_get();
	return b ? g_object_ref(b) : NULL;
}

void dtk_settings_backend_sync_default(void)
{
	g_mutex_lock(&dtk_default_backend_lock);
	GSettingsBackend *b = dtk_default_backend;
	if (b)
		g_object_ref(b);
	g_mutex_unlock(&dtk_default_backend_lock);
	if (b) {
		dtk_settings_backend_sync(b);
		g_object_unref(b);
	}
}
