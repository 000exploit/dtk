/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GKeyFile: desktop-entry style key file parser and writer.
 * Values are stored in escaped form, matching g_key_file_get_value();
 * string/list getters unescape them.
 */
#include <glib.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	gchar *name;
	GPtrArray *keys; /* gchar* names in order */
	GHashTable *values; /* name -> raw escaped gchar* */
} DTKKeyFileGroup;

struct _GKeyFile {
	gint ref_count;
	gchar separator;
	GPtrArray *groups; /* DTKKeyFileGroup* in order */
};

G_DEFINE_QUARK(g-key-file-error-quark, g_key_file_error)

static void dtk_kf_group_free(gpointer data)
{
	DTKKeyFileGroup *g = data;
	g_free(g->name);
	g_ptr_array_unref(g->keys);
	g_hash_table_destroy(g->values);
	g_free(g);
}

GKeyFile *g_key_file_new(void)
{
	GKeyFile *kf = g_new0(GKeyFile, 1);
	kf->ref_count = 1;
	kf->separator = ';';
	kf->groups = g_ptr_array_new_with_free_func(dtk_kf_group_free);
	return kf;
}

GKeyFile *g_key_file_ref(GKeyFile *key_file)
{
	if (key_file)
		__atomic_add_fetch(&key_file->ref_count, 1, __ATOMIC_RELAXED);
	return key_file;
}

void g_key_file_unref(GKeyFile *key_file)
{
	if (!key_file)
		return;
	if (__atomic_sub_fetch(&key_file->ref_count, 1, __ATOMIC_ACQ_REL) == 0) {
		g_ptr_array_unref(key_file->groups);
		g_free(key_file);
	}
}

void g_key_file_free(GKeyFile *key_file)
{
	g_key_file_unref(key_file);
}

void g_key_file_set_list_separator(GKeyFile *key_file, gchar separator)
{
	if (key_file)
		key_file->separator = separator;
}

static DTKKeyFileGroup *dtk_kf_find_group(GKeyFile *kf, const gchar *name, gboolean create)
{
	if (!kf || !name)
		return NULL;
	for (guint i = 0; i < kf->groups->len; i++) {
		DTKKeyFileGroup *g = kf->groups->pdata[i];
		if (strcmp(g->name, name) == 0)
			return g;
	}
	if (!create)
		return NULL;
	DTKKeyFileGroup *g = g_new0(DTKKeyFileGroup, 1);
	g->name = g_strdup(name);
	g->keys = g_ptr_array_new_with_free_func(g_free);
	g->values = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	g_ptr_array_add(kf->groups, g);
	return g;
}

static void dtk_kf_group_set(DTKKeyFileGroup *g, const gchar *key, const gchar *raw)
{
	if (g_hash_table_contains(g->values, key)) {
		g_hash_table_replace(g->values, g_strdup(key), g_strdup(raw));
		return;
	}
	g_hash_table_insert(g->values, g_strdup(key), g_strdup(raw));
	g_ptr_array_add(g->keys, g_strdup(key));
}

static gchar *dtk_kf_unescape(const gchar *raw, gboolean *valid)
{
	GString *out = g_string_new(NULL);
	if (valid)
		*valid = TRUE;
	for (const gchar *p = raw; *p; p++) {
		if (*p != '\\') {
			g_string_append_c(out, *p);
			continue;
		}
		p++;
		if (!*p) {
			if (valid)
				*valid = FALSE;
			break;
		}
		switch (*p) {
		case 's': g_string_append_c(out, ' '); break;
		case 'n': g_string_append_c(out, '\n'); break;
		case 't': g_string_append_c(out, '\t'); break;
		case 'r': g_string_append_c(out, '\r'); break;
		case '\\': g_string_append_c(out, '\\'); break;
		default: g_string_append_c(out, *p); break;
		}
	}
	return g_string_free_and_steal(out);
}

static gchar *dtk_kf_escape(const gchar *str)
{
	GString *out = g_string_new(NULL);
	for (const gchar *p = str; *p; p++) {
		switch (*p) {
		case '\n': g_string_append(out, "\\n"); break;
		case '\t': g_string_append(out, "\\t"); break;
		case '\r': g_string_append(out, "\\r"); break;
		case '\\': g_string_append(out, "\\\\"); break;
		default:
			if (*p == ' ' && p == str)
				g_string_append(out, "\\s");
			else
				g_string_append_c(out, *p);
			break;
		}
	}
	return g_string_free_and_steal(out);
}

static gchar *dtk_kf_trim(gchar *s)
{
	while (*s && g_ascii_isspace(*s))
		s++;
	gsize len = strlen(s);
	while (len > 0 && g_ascii_isspace(s[len - 1]))
		s[--len] = '\0';
	return s;
}

gboolean g_key_file_load_from_data(GKeyFile *key_file, const gchar *data, gsize length,
				   GKeyFileFlags flags, GError **error)
{
	(void)flags;
	if (!key_file || !data) {
		if (error && !*error)
			g_set_error_literal(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_PARSE,
					    "Invalid data");
		return FALSE;
	}
	if (length == (gsize)-1)
		length = strlen(data);
	/* Reset existing content on reload. */
	g_ptr_array_set_size(key_file->groups, 0);
	DTKKeyFileGroup *current = NULL;
	gchar *copy = g_strndup(data, length);
	gchar *saveptr = NULL;
	guint line_no = 0;
	gboolean ok = TRUE;
	for (gchar *line = strtok_r(copy, "\n", &saveptr); line;
	     line = strtok_r(NULL, "\n", &saveptr)) {
		line_no++;
		gsize ll = strlen(line);
		if (ll > 0 && line[ll - 1] == '\r')
			line[ll - 1] = '\0';
		gchar *p = line;
		while (*p && g_ascii_isspace(*p))
			p++;
		if (*p == '\0' || *p == '#' || *p == ';')
			continue;
		if (*p == '[') {
			gchar *end = strchr(p, ']');
			if (!end) {
				if (error && !*error)
					g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_PARSE,
						    "Key file contains line %u which is not a key-value pair, group, or comment", line_no);
				ok = FALSE;
				break;
			}
			*end = '\0';
			gchar *name = dtk_kf_trim(p + 1);
			if (!*name) {
				if (error && !*error)
					g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_PARSE,
						    "Invalid group name at line %u", line_no);
				ok = FALSE;
				break;
			}
			current = dtk_kf_find_group(key_file, name, TRUE);
			continue;
		}
		gchar *eq = strchr(p, '=');
		if (!eq) {
			if (error && !*error)
				g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_PARSE,
					    "Key file contains line %u which is not a key-value pair, group, or comment", line_no);
			ok = FALSE;
			break;
		}
		*eq = '\0';
		gchar *key = dtk_kf_trim(p);
		gchar *value = eq + 1;
		while (*value && g_ascii_isspace(*value))
			value++;
		gsize vlen = strlen(value);
		while (vlen > 0 && g_ascii_isspace(value[vlen - 1]))
			value[--vlen] = '\0';
		if (!*key) {
			if (error && !*error)
				g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_PARSE,
					    "Empty key name at line %u", line_no);
			ok = FALSE;
			break;
		}
		if (!current) {
			if (error && !*error)
				g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_PARSE,
					    "Key file does not start with a group");
			ok = FALSE;
			break;
		}
		dtk_kf_group_set(current, key, value);
	}
	g_free(copy);
	return ok;
}

gboolean g_key_file_load_from_file(GKeyFile *key_file, const gchar *file, GKeyFileFlags flags,
				   GError **error)
{
	gchar *data = NULL;
	gsize length = 0;
	if (!g_file_get_contents(file, &data, &length, error))
		return FALSE;
	gboolean ok = g_key_file_load_from_data(key_file, data, length, flags, error);
	g_free(data);
	return ok;
}

gboolean g_key_file_load_from_dirs(GKeyFile *key_file, const gchar *file,
				   const gchar **search_dirs, gchar **full_path,
				   GKeyFileFlags flags, GError **error)
{
	if (full_path)
		*full_path = NULL;
	if (!search_dirs)
		return g_key_file_load_from_file(key_file, file, flags, error);
	for (guint i = 0; search_dirs[i]; i++) {
		gchar *path = g_build_filename(search_dirs[i], file, NULL);
		if (g_file_test(path, G_FILE_TEST_EXISTS)) {
			gboolean ok = g_key_file_load_from_file(key_file, path, flags, error);
			if (ok && full_path)
				*full_path = path;
			else
				g_free(path);
			if (!ok && full_path)
				*full_path = NULL;
			return ok;
		}
		g_free(path);
	}
	if (error && !*error)
		g_set_error_literal(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_NOT_FOUND,
				    "Key file not found");
	return FALSE;
}

gboolean g_key_file_load_from_data_dirs(GKeyFile *key_file, const gchar *file,
					gchar **full_path, GKeyFileFlags flags, GError **error)
{
	GPtrArray *dirs = g_ptr_array_new();
	g_ptr_array_add(dirs, (gpointer)g_get_user_config_dir());
	for (const gchar *const *sys = g_get_system_config_dirs(); *sys; sys++)
		g_ptr_array_add(dirs, (gpointer)*sys);
	g_ptr_array_add(dirs, NULL);
	gboolean ok = g_key_file_load_from_dirs(key_file, file,
						(const gchar **)dirs->pdata, full_path,
						flags, error);
	g_ptr_array_free(dirs, TRUE);
	return ok;
}

gchar *g_key_file_get_start_group(GKeyFile *key_file)
{
	if (!key_file || key_file->groups->len == 0)
		return NULL;
	return g_strdup(((DTKKeyFileGroup *)key_file->groups->pdata[0])->name);
}

gchar **g_key_file_get_groups(GKeyFile *key_file, gsize *length)
{
	if (!key_file) {
		if (length) *length = 0;
		return NULL;
	}
	guint n = key_file->groups->len;
	gchar **out = g_new0(gchar *, n + 1);
	for (guint i = 0; i < n; i++)
		out[i] = g_strdup(((DTKKeyFileGroup *)key_file->groups->pdata[i])->name);
	if (length)
		*length = n;
	return out;
}

gchar **g_key_file_get_keys(GKeyFile *key_file, const gchar *group_name, gsize *length,
			    GError **error)
{
	DTKKeyFileGroup *g = dtk_kf_find_group(key_file, group_name, FALSE);
	if (!g) {
		if (length) *length = 0;
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND,
				    "Key file does not have group \"%s\"", group_name);
		return NULL;
	}
	guint n = g->keys->len;
	gchar **out = g_new0(gchar *, n + 1);
	for (guint i = 0; i < n; i++)
		out[i] = g_strdup(g->keys->pdata[i]);
	if (length)
		*length = n;
	return out;
}

gboolean g_key_file_has_group(GKeyFile *key_file, const gchar *group_name)
{
	return dtk_kf_find_group(key_file, group_name, FALSE) != NULL;
}

gboolean g_key_file_has_key(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			    GError **error)
{
	DTKKeyFileGroup *g = dtk_kf_find_group(key_file, group_name, FALSE);
	if (!g) {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND,
				    "Key file does not have group \"%s\"", group_name);
		return FALSE;
	}
	return g_hash_table_contains(g->values, key);
}

gchar *g_key_file_get_value(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			    GError **error)
{
	DTKKeyFileGroup *g = dtk_kf_find_group(key_file, group_name, FALSE);
	if (!g) {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND,
				    "Key file does not have group \"%s\"", group_name);
		return NULL;
	}
	const gchar *raw = g_hash_table_lookup(g->values, key);
	if (!raw) {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_KEY_NOT_FOUND,
				    "Key file does not have key \"%s\" in group \"%s\"", key,
				    group_name);
		return NULL;
	}
	return g_strdup(raw);
}

void g_key_file_set_value(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			  const gchar *value)
{
	if (!key_file || !group_name || !key || !value)
		return;
	DTKKeyFileGroup *g = dtk_kf_find_group(key_file, group_name, TRUE);
	dtk_kf_group_set(g, key, value);
}

gchar *g_key_file_get_string(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			     GError **error)
{
	gchar *raw = g_key_file_get_value(key_file, group_name, key, error);
	if (!raw)
		return NULL;
	gboolean valid = TRUE;
	gchar *str = dtk_kf_unescape(raw, &valid);
	g_free(raw);
	if (!valid && error && !*error)
		g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_INVALID_VALUE,
			    "Value for key \"%s\" in group \"%s\" is invalid", key, group_name);
	return str;
}

void g_key_file_set_string(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			   const gchar *string)
{
	if (!string)
		return;
	gchar *escaped = dtk_kf_escape(string);
	g_key_file_set_value(key_file, group_name, key, escaped);
	g_free(escaped);
}

gchar *g_key_file_get_locale_string(GKeyFile *key_file, const gchar *group_name,
				    const gchar *key, const gchar *locale, GError **error)
{
	if (locale && *locale) {
		gchar *lkey = g_strdup_printf("%s[%s]", key, locale);
		GError *local = NULL;
		gchar *val = g_key_file_get_string(key_file, group_name, lkey, &local);
		g_free(lkey);
		if (val)
			return val;
		g_clear_error(&local);
	}
	/* also try language without territory */
	if (locale && strchr(locale, '_')) {
		gchar *lang = g_strndup(locale, (gsize)(strchr(locale, '_') - locale));
		gchar *lkey = g_strdup_printf("%s[%s]", key, lang);
		g_free(lang);
		GError *local = NULL;
		gchar *val = g_key_file_get_string(key_file, group_name, lkey, &local);
		g_free(lkey);
		if (val)
			return val;
		g_clear_error(&local);
	}
	return g_key_file_get_string(key_file, group_name, key, error);
}

void g_key_file_set_locale_string(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				  const gchar *locale, const gchar *string)
{
	if (locale && *locale) {
		gchar *lkey = g_strdup_printf("%s[%s]", key, locale);
		g_key_file_set_string(key_file, group_name, lkey, string);
		g_free(lkey);
	} else {
		g_key_file_set_string(key_file, group_name, key, string);
	}
}

static gboolean dtk_kf_parse_bool(const gchar *raw, gboolean *out)
{
	if (g_ascii_strcasecmp(raw, "true") == 0 || strcmp(raw, "1") == 0) {
		*out = TRUE;
		return TRUE;
	}
	if (g_ascii_strcasecmp(raw, "false") == 0 || strcmp(raw, "0") == 0) {
		*out = FALSE;
		return TRUE;
	}
	return FALSE;
}

gboolean g_key_file_get_boolean(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				GError **error)
{
	gchar *raw = g_key_file_get_string(key_file, group_name, key, error);
	if (!raw)
		return FALSE;
	gboolean val = FALSE;
	if (!dtk_kf_parse_bool(raw, &val) && error && !*error)
		g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_INVALID_VALUE,
			    "Key file contains key \"%s\" in group \"%s\" which has a value that is not a boolean",
			    key, group_name);
	g_free(raw);
	return val;
}

void g_key_file_set_boolean(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			    gboolean value)
{
	g_key_file_set_value(key_file, group_name, key, value ? "true" : "false");
}

gint64 g_key_file_get_int64(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			    GError **error)
{
	gchar *s = g_key_file_get_string(key_file, group_name, key, error);
	if (!s)
		return 0;
	gchar *end = NULL;
	errno = 0;
	gint64 v = g_ascii_strtoll(s, &end, 0);
	if (end == s || *end != '\0') {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_INVALID_VALUE,
				    "Key file contains key \"%s\" in group \"%s\" which has a value that is not an integer",
				    key, group_name);
		g_free(s);
		return 0;
	}
	g_free(s);
	return v;
}

void g_key_file_set_int64(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			  gint64 value)
{
	gchar *s = g_strdup_printf("%lld", (long long)value);
	g_key_file_set_value(key_file, group_name, key, s);
	g_free(s);
}

guint64 g_key_file_get_uint64(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			      GError **error)
{
	gchar *s = g_key_file_get_string(key_file, group_name, key, error);
	if (!s)
		return 0;
	gchar *end = NULL;
	guint64 v = g_ascii_strtoull(s, &end, 0);
	if (end == s || *end != '\0' || s[0] == '-') {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_INVALID_VALUE,
				    "Key file contains key \"%s\" in group \"%s\" which has a value that is not an unsigned integer",
				    key, group_name);
		g_free(s);
		return 0;
	}
	g_free(s);
	return v;
}

void g_key_file_set_uint64(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			   guint64 value)
{
	gchar *s = g_strdup_printf("%llu", (unsigned long long)value);
	g_key_file_set_value(key_file, group_name, key, s);
	g_free(s);
}

gint g_key_file_get_integer(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			    GError **error)
{
	/* Reuse int64 parser but with integer range semantics. */
	gchar *s = g_key_file_get_string(key_file, group_name, key, error);
	if (!s)
		return 0;
	gchar *end = NULL;
	gint64 v = g_ascii_strtoll(s, &end, 0);
	if (end == s || *end != '\0' || v < G_MININT || v > G_MAXINT) {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_INVALID_VALUE,
				    "Key file contains key \"%s\" in group \"%s\" which has a value that is not an integer",
				    key, group_name);
		g_free(s);
		return 0;
	}
	g_free(s);
	return (gint)v;
}

void g_key_file_set_integer(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			    gint value)
{
	gchar *s = g_strdup_printf("%d", value);
	g_key_file_set_value(key_file, group_name, key, s);
	g_free(s);
}

gdouble g_key_file_get_double(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			      GError **error)
{
	gchar *s = g_key_file_get_string(key_file, group_name, key, error);
	if (!s)
		return 0.0;
	gchar *end = NULL;
	gdouble v = g_ascii_strtod(s, &end);
	if (end == s || *end != '\0') {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_INVALID_VALUE,
				    "Key file contains key \"%s\" in group \"%s\" which has a value that is not a double",
				    key, group_name);
		g_free(s);
		return 0.0;
	}
	g_free(s);
	return v;
}

void g_key_file_set_double(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			   gdouble value)
{
	gchar *s = g_strdup_printf("%.17g", value);
	g_key_file_set_value(key_file, group_name, key, s);
	g_free(s);
}

gchar **g_key_file_get_string_list(GKeyFile *key_file, const gchar *group_name,
				   const gchar *key, gsize *length, GError **error)
{
	gchar *raw = g_key_file_get_value(key_file, group_name, key, error);
	if (length)
		*length = 0;
	if (!raw)
		return NULL;
	gsize raw_len = strlen(raw);
	if (raw_len == 0) {
		g_free(raw);
		gchar **empty = g_new0(gchar *, 1);
		return empty;
	}
	gboolean trailing_sep = raw[raw_len - 1] == key_file->separator;
	GPtrArray *items = g_ptr_array_new_with_free_func(g_free);
	GString *cur = g_string_new(NULL);
	for (const gchar *p = raw; ; p++) {
		if (*p == '\\' && p[1]) {
			g_string_append_c(cur, *p++);
			g_string_append_c(cur, *p);
			continue;
		}
		if (*p == '\0' || *p == key_file->separator) {
			gchar *s = dtk_kf_unescape(cur->str, NULL);
			g_ptr_array_add(items, s);
			g_string_truncate(cur, 0);
			if (*p == '\0')
				break;
			continue;
		}
		g_string_append_c(cur, *p);
	}
	g_string_free(cur, TRUE);
	g_free(raw);
	guint n = items->len;
	if (trailing_sep && n > 0) {
		g_ptr_array_set_size(items, n - 1);
		n--;
	}
	gchar **out = g_new0(gchar *, n + 1);
	for (guint i = 0; i < n; i++)
		out[i] = g_strdup(items->pdata[i]);
	g_ptr_array_unref(items);
	if (length)
		*length = n;
	return out;
}

void g_key_file_set_string_list(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				const gchar *const list[], gsize length)
{
	GString *out = g_string_new(NULL);
	for (gsize i = 0; i < length; i++) {
		gchar *esc = dtk_kf_escape(list[i] ? list[i] : "");
		/* Escape the list separator inside an element. */
		if (key_file && key_file->separator) {
			GString *tmp = g_string_new(NULL);
			for (const gchar *p = esc; *p; p++) {
				if (*p == key_file->separator)
					g_string_append_c(tmp, '\\');
				g_string_append_c(tmp, *p);
			}
			g_free(esc);
			esc = g_string_free_and_steal(tmp);
		}
		if (i > 0)
			g_string_append_c(out, key_file ? key_file->separator : ';');
		g_string_append(out, esc);
		g_free(esc);
	}
	g_key_file_set_value(key_file, group_name, key, out->str);
	g_string_free(out, TRUE);
}

gchar **g_key_file_get_locale_string_list(GKeyFile *key_file, const gchar *group_name,
					  const gchar *key, const gchar *locale,
					  gsize *length, GError **error)
{
	(void)locale;
	return g_key_file_get_string_list(key_file, group_name, key, length, error);
}

void g_key_file_set_locale_string_list(GKeyFile *key_file, const gchar *group_name,
				       const gchar *key, const gchar *locale,
				       const gchar *const list[], gsize length)
{
	(void)locale;
	g_key_file_set_string_list(key_file, group_name, key, list, length);
}

static gint *dtk_kf_parse_int_list(GKeyFile *kf, const gchar *group, const gchar *key,
				   gsize *length, GError **error, gboolean *ok)
{
	gsize n = 0;
	gchar **strs = g_key_file_get_string_list(kf, group, key, &n, error);
	*ok = FALSE;
	if (!strs) {
		if (length) *length = 0;
		return NULL;
	}
	gint *out = g_new(gint, n ? n : 1);
	for (gsize i = 0; i < n; i++) {
		gchar *end = NULL;
		gint64 v = g_ascii_strtoll(strs[i], &end, 0);
		if (end == strs[i] || *end != '\0' || v < G_MININT || v > G_MAXINT) {
			if (error && !*error)
				g_set_error(error, G_KEY_FILE_ERROR,
					    G_KEY_FILE_ERROR_INVALID_VALUE,
					    "Key file contains key \"%s\" in group \"%s\" which has a value that is not an integer",
					    key, group);
			g_free(out);
			g_strfreev(strs);
			if (length) *length = 0;
			return NULL;
		}
		out[i] = (gint)v;
	}
	g_strfreev(strs);
	if (length)
		*length = n;
	*ok = TRUE;
	return out;
}

gint *g_key_file_get_integer_list(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				  gsize *length, GError **error)
{
	gboolean ok = FALSE;
	return dtk_kf_parse_int_list(key_file, group_name, key, length, error, &ok);
}

void g_key_file_set_integer_list(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				 gint list[], gsize length)
{
	gchar **strs = g_new0(gchar *, length + 1);
	for (gsize i = 0; i < length; i++)
		strs[i] = g_strdup_printf("%d", list[i]);
	g_key_file_set_string_list(key_file, group_name, key,
				   (const gchar *const *)strs, length);
	g_strfreev(strs);
}

gboolean *g_key_file_get_boolean_list(GKeyFile *key_file, const gchar *group_name,
				      const gchar *key, gsize *length, GError **error)
{
	gsize n = 0;
	gchar **strs = g_key_file_get_string_list(key_file, group_name, key, &n, error);
	if (!strs) {
		if (length) *length = 0;
		return NULL;
	}
	gboolean *out = g_new(gboolean, n ? n : 1);
	for (gsize i = 0; i < n; i++) {
		if (!dtk_kf_parse_bool(strs[i], &out[i])) {
			if (error && !*error)
				g_set_error(error, G_KEY_FILE_ERROR,
					    G_KEY_FILE_ERROR_INVALID_VALUE,
					    "Key file contains key \"%s\" in group \"%s\" which has a value that is not a boolean",
					    key, group_name);
			g_free(out);
			g_strfreev(strs);
			if (length) *length = 0;
			return NULL;
		}
	}
	g_strfreev(strs);
	if (length)
		*length = n;
	return out;
}

void g_key_file_set_boolean_list(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				 gboolean list[], gsize length)
{
	gchar **strs = g_new0(gchar *, length + 1);
	for (gsize i = 0; i < length; i++)
		strs[i] = g_strdup(list[i] ? "true" : "false");
	g_key_file_set_string_list(key_file, group_name, key,
				   (const gchar *const *)strs, length);
	g_strfreev(strs);
}

gboolean g_key_file_remove_group(GKeyFile *key_file, const gchar *group_name, GError **error)
{
	if (!key_file || !group_name)
		return FALSE;
	for (guint i = 0; i < key_file->groups->len; i++) {
		DTKKeyFileGroup *g = key_file->groups->pdata[i];
		if (strcmp(g->name, group_name) == 0) {
			g_ptr_array_remove_index(key_file->groups, i);
			return TRUE;
		}
	}
	if (error && !*error)
		g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND,
			    "Key file does not have group \"%s\"", group_name);
	return FALSE;
}

gboolean g_key_file_remove_key(GKeyFile *key_file, const gchar *group_name, const gchar *key,
			       GError **error)
{
	DTKKeyFileGroup *g = dtk_kf_find_group(key_file, group_name, FALSE);
	if (!g) {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND,
				    "Key file does not have group \"%s\"", group_name);
		return FALSE;
	}
	if (!g_hash_table_remove(g->values, key)) {
		if (error && !*error)
			g_set_error(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_KEY_NOT_FOUND,
				    "Key file does not have key \"%s\" in group \"%s\"", key,
				    group_name);
		return FALSE;
	}
	for (guint i = 0; i < g->keys->len; i++) {
		if (strcmp(g->keys->pdata[i], key) == 0) {
			g_ptr_array_remove_index(g->keys, i);
			break;
		}
	}
	return TRUE;
}

gboolean g_key_file_remove_comment(GKeyFile *key_file, const gchar *group_name, const gchar *key,
				   GError **error)
{
	(void)key_file;
	(void)group_name;
	(void)key;
	(void)error;
	return TRUE; /* comments are not retained */
}

gchar *g_key_file_to_data(GKeyFile *key_file, gsize *length, GError **error)
{
	(void)error;
	GString *out = g_string_new(NULL);
	if (key_file) {
		for (guint i = 0; i < key_file->groups->len; i++) {
			DTKKeyFileGroup *g = key_file->groups->pdata[i];
			if (i > 0)
				g_string_append_c(out, '\n');
			g_string_append_printf(out, "[%s]\n", g->name);
			for (guint k = 0; k < g->keys->len; k++) {
				const gchar *key = g->keys->pdata[k];
				const gchar *val = g_hash_table_lookup(g->values, key);
				g_string_append_printf(out, "%s=%s\n", key, val ? val : "");
			}
		}
	}
	if (length)
		*length = out->len;
	return g_string_free_and_steal(out);
}

gboolean g_key_file_save_to_file(GKeyFile *key_file, const gchar *filename, GError **error)
{
	gsize len = 0;
	gchar *data = g_key_file_to_data(key_file, &len, error);
	if (!data)
		return FALSE;
	/* file errors use G_FILE_ERROR; fine for callers checking failure */
	gboolean ok = g_file_set_contents(filename, data, (gssize)len, error);
	g_free(data);
	return ok;
}
