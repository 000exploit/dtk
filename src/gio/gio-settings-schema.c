/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSettings schema loading: boxed schema source/schema/key types and a
 * small dependency-free XML parser for .gschema.xml files (gschemas.compiled
 * is not parsed; schema directories are expected to provide XML schemas).
 */
#include "gio-settings-private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Enum/flag definitions                                               */
/* ------------------------------------------------------------------ */

static DTKEnumInfo *dtk_enum_info_new(const gchar *id, gboolean is_flags)
{
	DTKEnumInfo *e = g_new0(DTKEnumInfo, 1);
	e->ref_count = 1;
	e->id = g_strdup(id ? id : "");
	e->is_flags = is_flags;
	e->nicks = g_ptr_array_new_with_free_func(g_free);
	e->values = g_array_new(FALSE, TRUE, sizeof(gint));
	return e;
}

static void dtk_enum_info_unref(gpointer data)
{
	DTKEnumInfo *e = data;
	if (!e)
		return;
	gint old = __atomic_load_n(&e->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0)
			return;
		if (__atomic_compare_exchange_n(&e->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1) {
				g_ptr_array_unref(e->nicks);
				g_array_free(e->values, TRUE);
				g_free(e->id);
				g_free(e);
			}
			return;
		}
	}
}

static void dtk_enum_push(DTKEnumInfo *e, const gchar *nick, gint value)
{
	if (!e || !nick)
		return;
	g_ptr_array_add(e->nicks, g_strdup(nick));
	g_array_append_val(e->values, value);
}

gint dtk_enum_value_at(DTKEnumInfo *e, guint idx, gboolean *found)
{
	if (found)
		*found = FALSE;
	if (!e || idx >= e->values->len)
		return 0;
	if (found)
		*found = TRUE;
	return ((const gint *)(const void *)e->values->data)[idx];
}

/* ------------------------------------------------------------------ */
/* Schema source / schema / key objects                                */
/* ------------------------------------------------------------------ */

static GType dtk_schema_source_type(void);
static GType dtk_schema_type(void);
static GType dtk_schema_key_type(void);

static gpointer dtk_schema_source_boxed_copy(gpointer p)
{
	return g_settings_schema_source_ref(p);
}
static void dtk_schema_source_boxed_free(gpointer p)
{
	g_settings_schema_source_unref(p);
}
static gpointer dtk_schema_boxed_copy(gpointer p)
{
	return g_settings_schema_ref(p);
}
static void dtk_schema_boxed_free(gpointer p)
{
	g_settings_schema_unref(p);
}
static gpointer dtk_schema_key_boxed_copy(gpointer p)
{
	return g_settings_schema_key_ref(p);
}
static void dtk_schema_key_boxed_free(gpointer p)
{
	g_settings_schema_key_unref(p);
}

GType g_settings_schema_source_get_type(void)
{
	return dtk_schema_source_type();
}
GType g_settings_schema_get_type(void)
{
	return dtk_schema_type();
}
GType g_settings_schema_key_get_type(void)
{
	return dtk_schema_key_type();
}

static GType dtk_schema_source_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GSettingsSchemaSource",
						       dtk_schema_source_boxed_copy,
						       dtk_schema_source_boxed_free);
		g_once_init_leave(&id, (gsize)(t));
	}
	return (GType)id;
}
static GType dtk_schema_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GSettingsSchema",
						       dtk_schema_boxed_copy,
						       dtk_schema_boxed_free);
		g_once_init_leave(&id, (gsize)(t));
	}
	return (GType)id;
}
static GType dtk_schema_key_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GSettingsSchemaKey",
						       dtk_schema_key_boxed_copy,
						       dtk_schema_key_boxed_free);
		g_once_init_leave(&id, (gsize)(t));
	}
	return (GType)id;
}

static GSettingsSchemaSource *dtk_schema_source_new_internal(const gchar *directory,
							     GSettingsSchemaSource *parent)
{
	GSettingsSchemaSource *s = g_new0(GSettingsSchemaSource, 1);
	s->ref_count = 1;
	s->directory = directory ? g_strdup(directory) : NULL;
	s->parent = parent ? g_settings_schema_source_ref(parent) : NULL;
	s->schemas = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					   (GDestroyNotify)g_settings_schema_unref);
	s->enums = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					 dtk_enum_info_unref);
	return s;
}

GSettingsSchemaSource *g_settings_schema_source_ref(GSettingsSchemaSource *source)
{
	if (!source)
		return NULL;
	gint old = __atomic_load_n(&source->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_settings_schema_source_ref: ref_count <= 0");
			return source;
		}
		if (old == G_MAXINT) {
			g_warning("g_settings_schema_source_ref: ref_count overflow");
			return source;
		}
		if (__atomic_compare_exchange_n(&source->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return source;
	}
}

void g_settings_schema_source_unref(GSettingsSchemaSource *source)
{
	if (!source)
		return;
	gint old = __atomic_load_n(&source->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_settings_schema_source_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&source->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1) {
				g_hash_table_unref(source->schemas);
				g_hash_table_unref(source->enums);
				if (source->parent)
					g_settings_schema_source_unref(source->parent);
				g_free(source->directory);
				g_free(source);
			}
			return;
		}
	}
}

GSettingsSchema *g_settings_schema_ref(GSettingsSchema *schema)
{
	if (!schema)
		return NULL;
	gint old = __atomic_load_n(&schema->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_settings_schema_ref: ref_count <= 0");
			return schema;
		}
		if (old == G_MAXINT) {
			g_warning("g_settings_schema_ref: ref_count overflow");
			return schema;
		}
		if (__atomic_compare_exchange_n(&schema->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return schema;
	}
}

void g_settings_schema_unref(GSettingsSchema *schema)
{
	if (!schema)
		return;
	gint old = __atomic_load_n(&schema->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_settings_schema_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&schema->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1) {
				g_hash_table_unref(schema->keys);
				g_hash_table_unref(schema->children);
				g_free(schema->id);
				g_free(schema->path);
				g_free(schema);
			}
			return;
		}
	}
}

GSettingsSchemaKey *g_settings_schema_key_ref(GSettingsSchemaKey *key)
{
	if (!key)
		return NULL;
	gint old = __atomic_load_n(&key->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_settings_schema_key_ref: ref_count <= 0");
			return key;
		}
		if (old == G_MAXINT) {
			g_warning("g_settings_schema_key_ref: ref_count overflow");
			return key;
		}
		if (__atomic_compare_exchange_n(&key->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return key;
	}
}

void g_settings_schema_key_unref(GSettingsSchemaKey *key)
{
	if (!key)
		return;
	gint old = __atomic_load_n(&key->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_settings_schema_key_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&key->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1) {
				if (key->default_value)
					g_variant_unref(key->default_value);
				if (key->range_min)
					g_variant_unref(key->range_min);
				if (key->range_max)
					g_variant_unref(key->range_max);
				g_strfreev(key->choices);
				if (key->enum_info)
					dtk_enum_info_unref(key->enum_info);
				g_free(key->enum_id);
				g_free(key->type);
				g_free(key->name);
				g_free(key->summary);
				g_free(key->description);
				g_free(key);
			}
			return;
		}
	}
}

GSettingsSchemaKey *dtk_settings_schema_lookup_key_internal(GSettingsSchema *schema,
							    const gchar *name)
{
	if (!schema || !name)
		return NULL;
	return g_hash_table_lookup(schema->keys, name);
}

const gchar *g_settings_schema_get_id(GSettingsSchema *schema)
{
	return schema ? schema->id : NULL;
}

const gchar *g_settings_schema_get_path(GSettingsSchema *schema)
{
	return schema ? schema->path : NULL;
}

GSettingsSchemaKey *g_settings_schema_get_key(GSettingsSchema *schema, const gchar *name)
{
	GSettingsSchemaKey *key = dtk_settings_schema_lookup_key_internal(schema, name);
	return key ? g_settings_schema_key_ref(key) : NULL;
}

gboolean g_settings_schema_has_key(GSettingsSchema *schema, const gchar *name)
{
	return dtk_settings_schema_lookup_key_internal(schema, name) != NULL;
}

gchar **g_settings_schema_list_keys(GSettingsSchema *schema)
{
	if (!schema)
		return NULL;
	guint n = g_hash_table_size(schema->keys);
	gchar **out = g_new0(gchar *, (gsize)n + 1);
	GHashTableIter iter;
	gpointer k, v;
	guint i = 0;
	g_hash_table_iter_init(&iter, schema->keys);
	while (g_hash_table_iter_next(&iter, &k, &v) && i < n)
		out[i++] = g_strdup(k);
	out[i] = NULL;
	return out;
}

gchar **g_settings_schema_list_children(GSettingsSchema *schema)
{
	if (!schema)
		return NULL;
	guint n = g_hash_table_size(schema->children);
	gchar **out = g_new0(gchar *, (gsize)n + 1);
	GHashTableIter iter;
	gpointer k, v;
	guint i = 0;
	g_hash_table_iter_init(&iter, schema->children);
	while (g_hash_table_iter_next(&iter, &k, &v) && i < n)
		out[i++] = g_strdup(k);
	out[i] = NULL;
	return out;
}

/* ------------------------------------------------------------------ */
/* Minimal XML reader                                                  */
/* ------------------------------------------------------------------ */

typedef struct DTKXML {
	const gchar *p;
	const gchar *end;
	gint line;
	GError **error;
} DTKXML;

static void dtk_xml_error(DTKXML *x, const gchar *msg)
{
	if (x->error && !*x->error)
		g_set_error(x->error, G_IO_ERROR, G_IO_ERROR_FAILED,
			    "Invalid schema XML at line %d: %s", x->line, msg);
}

static gboolean dtk_xml_has_prefix(DTKXML *x, const gchar *prefix)
{
	gsize len = strlen(prefix);
	return (gsize)(x->end - x->p) >= len && memcmp(x->p, prefix, len) == 0;
}

static void dtk_xml_advance(DTKXML *x, gsize n)
{
	for (gsize i = 0; i < n && x->p < x->end; i++) {
		if (*x->p == '\n')
			x->line++;
		x->p++;
	}
}

static gboolean dtk_xml_skip_misc(DTKXML *x)
{
	for (;;) {
		while (x->p < x->end && g_ascii_isspace(*x->p))
			dtk_xml_advance(x, 1);
		if (dtk_xml_has_prefix(x, "<!--")) {
			const gchar *find = strstr(x->p + 4, "-->");
			if (!find || find >= x->end) {
				dtk_xml_error(x, "unterminated comment");
				return FALSE;
			}
			dtk_xml_advance(x, (gsize)(find + 3 - x->p));
			continue;
		}
		if (dtk_xml_has_prefix(x, "<?")) {
			const gchar *find = strstr(x->p + 2, "?>");
			if (!find || find + 2 > x->end) {
				dtk_xml_error(x, "unterminated processing instruction");
				return FALSE;
			}
			dtk_xml_advance(x, (gsize)(find + 2 - x->p));
			continue;
		}
		if (dtk_xml_has_prefix(x, "<!DOCTYPE")) {
			gint bracket = 0;
			while (x->p < x->end) {
				gchar c = *x->p;
				dtk_xml_advance(x, 1);
				if (c == '[')
					bracket++;
				else if (c == ']')
					bracket--;
				else if (c == '>' && bracket <= 0)
					break;
			}
			continue;
		}
		break;
	}
	return TRUE;
}

static gchar *dtk_xml_decode_entities_len(const gchar *s, gsize len)
{
	GString *out = g_string_new(NULL);
	for (gsize i = 0; i < len; i++) {
		if (s[i] != '&') {
			g_string_append_c(out, s[i]);
			continue;
		}
		gsize semi = i + 1;
		while (semi < len && s[semi] != ';' && semi - i < 16)
			semi++;
		if (semi >= len || s[semi] != ';') {
			g_string_append_c(out, '&');
			continue;
		}
		gsize elen = semi - i - 1;
		const gchar *e = s + i + 1;
		if (elen == 3 && strncmp(e, "amp", 3) == 0)
			g_string_append_c(out, '&');
		else if (elen == 2 && strncmp(e, "lt", 2) == 0)
			g_string_append_c(out, '<');
		else if (elen == 2 && strncmp(e, "gt", 2) == 0)
			g_string_append_c(out, '>');
		else if (elen == 4 && strncmp(e, "quot", 4) == 0)
			g_string_append_c(out, '"');
		else if (elen == 4 && strncmp(e, "apos", 4) == 0)
			g_string_append_c(out, '\'');
		else if (elen >= 2 && e[0] == '#') {
			guint32 cp = 0;
			gboolean ok = TRUE;
			if (e[1] == 'x' || e[1] == 'X') {
				for (gsize k = 2; k < elen; k++) {
					if (!g_ascii_isxdigit(e[k])) {
						ok = FALSE;
						break;
					}
					cp = cp * 16 + (guint32)g_ascii_xdigit_value(e[k]);
				}
			} else {
				for (gsize k = 1; k < elen; k++) {
					if (!g_ascii_isdigit(e[k])) {
						ok = FALSE;
						break;
					}
					cp = cp * 10 + (guint32)(e[k] - '0');
				}
			}
			if (ok && cp > 0 && cp <= 0x10ffff) {
				if (cp < 0x80) {
					g_string_append_c(out, (gchar)cp);
				} else if (cp < 0x800) {
					g_string_append_c(out, (gchar)(0xc0 | (cp >> 6)));
					g_string_append_c(out, (gchar)(0x80 | (cp & 0x3f)));
				} else if (cp < 0x10000) {
					g_string_append_c(out, (gchar)(0xe0 | (cp >> 12)));
					g_string_append_c(out, (gchar)(0x80 | ((cp >> 6) & 0x3f)));
					g_string_append_c(out, (gchar)(0x80 | (cp & 0x3f)));
				} else {
					g_string_append_c(out, (gchar)(0xf0 | (cp >> 18)));
					g_string_append_c(out, (gchar)(0x80 | ((cp >> 12) & 0x3f)));
					g_string_append_c(out, (gchar)(0x80 | ((cp >> 6) & 0x3f)));
					g_string_append_c(out, (gchar)(0x80 | (cp & 0x3f)));
				}
			} else {
				g_string_append(out, "&");
				g_string_append_len(out, s + i + 1, (gssize)(elen + 1));
			}
		} else {
			g_string_append(out, "&");
			g_string_append_len(out, s + i + 1, (gssize)(elen + 1));
		}
		i = semi;
	}
	return g_string_free_and_steal(out);
}

/* Reads the next tag. Returns FALSE at EOF; on error sets error. */
static gboolean dtk_xml_next_tag(DTKXML *x, gchar **name_out, GHashTable **attrs_out,
				 gboolean *close_out, gboolean *selfclose_out)
{
	if (name_out)
		*name_out = NULL;
	if (attrs_out)
		*attrs_out = NULL;
	if (close_out)
		*close_out = FALSE;
	if (selfclose_out)
		*selfclose_out = FALSE;
	for (;;) {
		if (!dtk_xml_skip_misc(x))
			return FALSE;
		if (x->p >= x->end || *x->p != '<')
			return FALSE;
		if (dtk_xml_has_prefix(x, "</")) {
			dtk_xml_advance(x, 2);
			const gchar *start = x->p;
			while (x->p < x->end && (g_ascii_isalnum(*x->p) || *x->p == '_' ||
						 *x->p == '-' || *x->p == ':'))
				dtk_xml_advance(x, 1);
			if (x->p == start) {
				dtk_xml_error(x, "invalid closing tag");
				return FALSE;
			}
			gchar *name = g_strndup(start, (gsize)(x->p - start));
			while (x->p < x->end && *x->p != '>')
				dtk_xml_advance(x, 1);
			if (x->p >= x->end) {
				g_free(name);
				dtk_xml_error(x, "unterminated closing tag");
				return FALSE;
			}
			dtk_xml_advance(x, 1);
			if (name_out)
				*name_out = name;
			else
				g_free(name);
			if (close_out)
				*close_out = TRUE;
			return TRUE;
		}
		if (dtk_xml_has_prefix(x, "<![CDATA[")) {
			const gchar *find = strstr(x->p + 9, "]]>");
			if (!find || find + 3 > x->end) {
				dtk_xml_error(x, "unterminated CDATA");
				return FALSE;
			}
			dtk_xml_advance(x, (gsize)(find + 3 - x->p));
			continue;
		}
		if (dtk_xml_has_prefix(x, "<!")) {
			/* Skip unexpected markup declaration. */
			while (x->p < x->end && *x->p != '>')
				dtk_xml_advance(x, 1);
			if (x->p < x->end)
				dtk_xml_advance(x, 1);
			continue;
		}
		break;
	}
	/* Opening tag */
	dtk_xml_advance(x, 1);
	const gchar *start = x->p;
	while (x->p < x->end && (g_ascii_isalnum(*x->p) || *x->p == '_' ||
				 *x->p == '-' || *x->p == ':'))
		dtk_xml_advance(x, 1);
	if (x->p == start) {
		dtk_xml_error(x, "invalid tag name");
		return FALSE;
	}
	gchar *name = g_strndup(start, (gsize)(x->p - start));
	GHashTable *attrs = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	gboolean selfclose = FALSE;
	for (;;) {
		while (x->p < x->end && g_ascii_isspace(*x->p))
			dtk_xml_advance(x, 1);
		if (x->p >= x->end) {
			dtk_xml_error(x, "unterminated tag");
			goto tag_fail;
		}
		if (*x->p == '>') {
			dtk_xml_advance(x, 1);
			break;
		}
		if (*x->p == '/' && x->p + 1 < x->end && x->p[1] == '>') {
			dtk_xml_advance(x, 2);
			selfclose = TRUE;
			break;
		}
		/* attribute */
		const gchar *an = x->p;
		while (x->p < x->end && (g_ascii_isalnum(*x->p) || *x->p == '_' ||
					 *x->p == '-' || *x->p == ':'))
			dtk_xml_advance(x, 1);
		if (x->p == an) {
			dtk_xml_error(x, "invalid attribute");
			goto tag_fail;
		}
		gchar *aname = g_strndup(an, (gsize)(x->p - an));
		while (x->p < x->end && g_ascii_isspace(*x->p))
			dtk_xml_advance(x, 1);
		if (x->p >= x->end || *x->p != '=') {
			g_free(aname);
			dtk_xml_error(x, "expected '=' after attribute name");
			goto tag_fail;
		}
		dtk_xml_advance(x, 1);
		while (x->p < x->end && g_ascii_isspace(*x->p))
			dtk_xml_advance(x, 1);
		if (x->p >= x->end || (*x->p != '"' && *x->p != '\'')) {
			g_free(aname);
			dtk_xml_error(x, "expected quoted attribute value");
			goto tag_fail;
		}
		gchar quote = *x->p;
		dtk_xml_advance(x, 1);
		const gchar *av = x->p;
		while (x->p < x->end && *x->p != quote)
			dtk_xml_advance(x, 1);
		if (x->p >= x->end) {
			g_free(aname);
			dtk_xml_error(x, "unterminated attribute value");
			goto tag_fail;
		}
		gchar *aval = dtk_xml_decode_entities_len(av, (gsize)(x->p - av));
		dtk_xml_advance(x, 1);
		g_hash_table_replace(attrs, aname, aval);
	}
	if (name_out)
		*name_out = name;
	else
		g_free(name);
	if (attrs_out)
		*attrs_out = attrs;
	else
		g_hash_table_unref(attrs);
	if (close_out)
		*close_out = FALSE;
	if (selfclose_out)
		*selfclose_out = selfclose;
	return TRUE;
tag_fail:
	g_free(name);
	g_hash_table_unref(attrs);
	return FALSE;
}

/* Read text content until matching closing tag; consumes the closing tag. */
static gboolean dtk_xml_read_text(DTKXML *x, const gchar *closing, gchar **text_out)
{
	GString *out = g_string_new(NULL);
	for (;;) {
		if (x->p >= x->end) {
			g_string_free(out, TRUE);
			dtk_xml_error(x, "unexpected end of XML while reading text");
			return FALSE;
		}
		if (dtk_xml_has_prefix(x, "<!--")) {
			const gchar *find = strstr(x->p + 4, "-->");
			if (!find || find >= x->end) {
				g_string_free(out, TRUE);
				dtk_xml_error(x, "unterminated comment");
				return FALSE;
			}
			dtk_xml_advance(x, (gsize)(find + 3 - x->p));
			continue;
		}
		if (dtk_xml_has_prefix(x, "<![CDATA[")) {
			dtk_xml_advance(x, 9);
			const gchar *find = strstr(x->p, "]]>");
			if (!find || find > x->end) {
				g_string_free(out, TRUE);
				dtk_xml_error(x, "unterminated CDATA");
				return FALSE;
			}
			g_string_append_len(out, x->p, (gssize)(find - x->p));
			dtk_xml_advance(x, (gsize)(find - x->p));
			dtk_xml_advance(x, 3);
			continue;
		}
		if (*x->p == '<') {
			const gchar *save = x->p;
			gchar *name = NULL;
			gboolean close = FALSE;
			gboolean selfclose = FALSE;
			if (!dtk_xml_next_tag(x, &name, NULL, &close, &selfclose)) {
				g_string_free(out, TRUE);
				return FALSE;
			}
			if (close && name && strcmp(name, closing) == 0) {
				g_free(name);
				break;
			}
			g_free(name);
			if (selfclose)
				continue;
			/* Unexpected nested element: skip it by reading its text if simple. */
			(void)save;
			dtk_xml_error(x, "unexpected nested element in text");
			g_string_free(out, TRUE);
			return FALSE;
		}
		const gchar *start = x->p;
		while (x->p < x->end && *x->p != '<')
			dtk_xml_advance(x, 1);
		gchar *chunk = dtk_xml_decode_entities_len(start, (gsize)(x->p - start));
		g_string_append(out, chunk);
		g_free(chunk);
	}
	if (text_out)
		*text_out = g_string_free_and_steal(out);
	else
		g_string_free(out, TRUE);
	return TRUE;
}

static gboolean dtk_xml_skip_element(DTKXML *x, const gchar *name)
{
	/* Called after an unknown opening tag; if non-self-closing skip until close. */
	gint depth = 1;
	while (depth > 0) {
		gchar *tag = NULL;
		gboolean close = FALSE;
		gboolean selfclose = FALSE;
		if (!dtk_xml_next_tag(x, &tag, NULL, &close, &selfclose)) {
			dtk_xml_error(x, "unterminated element");
			return FALSE;
		}
		if (tag && strcmp(tag, name) == 0) {
			if (close)
				depth--;
			else if (!selfclose)
				depth++;
		}
		g_free(tag);
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Schema parsing                                                      */
/* ------------------------------------------------------------------ */

static GVariant *dtk_schema_parse_typed(const gchar *type, const gchar *text,
					GError **error)
{
	GError *local = NULL;
	GVariant *v = g_variant_parse((const GVariantType *)type, text, NULL, NULL, &local);
	if (!v) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Cannot parse schema value '%s' as %s: %s",
				    text ? text : "", type,
				    local ? local->message : "invalid value");
		g_clear_error(&local);
	}
	return v;
}

static GVariant *dtk_schema_zero_default(const gchar *type)
{
	const gchar *t = type ? type : "i";
	switch (t[0]) {
	case 'b': return g_variant_ref_sink(g_variant_new_boolean(FALSE));
	case 'y': return g_variant_ref_sink(g_variant_new_byte(0));
	case 'n': return g_variant_ref_sink(g_variant_new_int16(0));
	case 'q': return g_variant_ref_sink(g_variant_new_uint16(0));
	case 'i': return g_variant_ref_sink(g_variant_new_int32(0));
	case 'u': return g_variant_ref_sink(g_variant_new_uint32(0));
	case 'h': return g_variant_ref_sink(g_variant_new_handle(0));
	case 'x': return g_variant_ref_sink(g_variant_new_int64(0));
	case 't': return g_variant_ref_sink(g_variant_new_uint64(0));
	case 'd': return g_variant_ref_sink(g_variant_new_double(0.0));
	case 's': return g_variant_ref_sink(g_variant_new_string(""));
	case 'o': return g_variant_ref_sink(g_variant_new_object_path("/"));
	case 'g': return g_variant_ref_sink(g_variant_new_signature(""));
	case 'v': return g_variant_ref_sink(g_variant_new_variant(g_variant_new_byte(0)));
	case 'm': {
		gchar *ct = g_strndup(t + 1, strlen(t + 1));
		GVariant *v = g_variant_ref_sink(g_variant_new_maybe((const GVariantType *)ct, NULL));
		g_free(ct);
		return v;
	}
	case 'a': {
		gchar *et = g_strndup(t + 1, strlen(t + 1));
		GVariant *v = g_variant_ref_sink(g_variant_new_array((const GVariantType *)et, NULL, 0));
		g_free(et);
		return v;
	}
	case '(': return g_variant_ref_sink(g_variant_new_tuple(NULL, 0));
	case '{': {
		GVariant *k = g_variant_new_byte(0);
		GVariant *val = g_variant_new_byte(0);
		GVariant *v = g_variant_ref_sink(g_variant_new_dict_entry(k, val));
		return v;
	}
	default:
		return g_variant_ref_sink(g_variant_new_int32(0));
	}
}

static gboolean dtk_parse_minmax(DTKXML *x, const gchar *type, GHashTable *attrs,
				 GVariant **min_out, GVariant **max_out)
{
	const gchar *mins = g_hash_table_lookup(attrs, "min");
	const gchar *maxs = g_hash_table_lookup(attrs, "max");
	gchar *min_owned = NULL;
	gchar *max_owned = NULL;
	if (!mins && !maxs) {
		/* Support nested <min>/<max> elements. */
		for (;;) {
			gchar *tag = NULL;
			GHashTable *cattrs = NULL;
			gboolean close = FALSE, selfclose = FALSE;
			if (!dtk_xml_next_tag(x, &tag, &cattrs, &close, &selfclose))
				return FALSE;
			if (cattrs)
				g_hash_table_unref(cattrs);
			if (close) {
				if (tag && strcmp(tag, "range") == 0) {
					g_free(tag);
					break;
				}
				g_free(tag);
				continue;
			}
			if (tag && (strcmp(tag, "min") == 0 || strcmp(tag, "max") == 0)) {
				gchar *text = NULL;
				if (selfclose) {
					text = g_strdup("");
				} else if (!dtk_xml_read_text(x, tag, &text)) {
					g_free(tag);
					g_free(min_owned);
					g_free(max_owned);
					return FALSE;
				}
				if (strcmp(tag, "min") == 0) {
					g_free(min_owned);
					min_owned = text;
					mins = min_owned;
				} else {
					g_free(max_owned);
					max_owned = text;
					maxs = max_owned;
				}
			} else if (tag && !selfclose) {
				if (!dtk_xml_skip_element(x, tag)) {
					g_free(tag);
					g_free(min_owned);
					g_free(max_owned);
					return FALSE;
				}
			}
			g_free(tag);
		}
	}
	gboolean ok = TRUE;
	if (mins) {
		*min_out = dtk_schema_parse_typed(type, mins, x->error);
		if (!*min_out)
			ok = FALSE;
	}
	if (maxs) {
		*max_out = dtk_schema_parse_typed(type, maxs, x->error);
		if (!*max_out)
			ok = FALSE;
	}
	g_free(min_owned);
	g_free(max_owned);
	return ok;
}

static GSettingsSchemaKey *dtk_parse_key_element(DTKXML *x, GHashTable *attrs,
						 GSettingsSchema *schema)
{
	const gchar *name = g_hash_table_lookup(attrs, "name");
	if (!name || !*name) {
		dtk_xml_error(x, "key missing name");
		return NULL;
	}
	GSettingsSchemaKey *key = g_new0(GSettingsSchemaKey, 1);
	key->ref_count = 1;
	key->schema = schema;
	key->name = g_strdup(name);
	const gchar *type = g_hash_table_lookup(attrs, "type");
	const gchar *enum_id = g_hash_table_lookup(attrs, "enum");
	const gchar *flags_id = g_hash_table_lookup(attrs, "flags");
	if (enum_id) {
		key->type = g_strdup("s");
		key->enum_id = g_strdup(enum_id);
		key->is_enum = TRUE;
	} else if (flags_id) {
		key->type = g_strdup("as");
		key->enum_id = g_strdup(flags_id);
		key->is_flags = TRUE;
	} else if (type && *type) {
		key->type = g_strdup(type);
	} else {
		dtk_xml_error(x, "key missing type/enum/flags");
		g_settings_schema_key_unref(key);
		return NULL;
	}
	if (!g_variant_type_string_is_valid(key->type) ||
	    !g_variant_type_is_definite((const GVariantType *)key->type)) {
		dtk_xml_error(x, "invalid key type");
		g_settings_schema_key_unref(key);
		return NULL;
	}
	GPtrArray *choices = g_ptr_array_new_with_free_func(g_free);
	gchar *range_min_text = NULL;
	gchar *range_max_text = NULL;
	for (;;) {
		gchar *tag = NULL;
		GHashTable *cattrs = NULL;
		gboolean close = FALSE, selfclose = FALSE;
		if (!dtk_xml_next_tag(x, &tag, &cattrs, &close, &selfclose)) {
			dtk_xml_error(x, "unexpected end of key");
			goto fail;
		}
		if (close) {
			gboolean is_key = tag && strcmp(tag, "key") == 0;
			g_free(tag);
			if (cattrs)
				g_hash_table_unref(cattrs);
			if (is_key)
				break;
			continue;
		}
		if (tag && strcmp(tag, "default") == 0) {
			gchar *text = NULL;
			if (selfclose) {
				text = g_strdup("");
			} else if (!dtk_xml_read_text(x, tag, &text)) {
				g_free(tag);
				if (cattrs) g_hash_table_unref(cattrs);
				goto fail;
			}
			if (text) {
				if (key->default_value)
					g_variant_unref(key->default_value);
				key->default_value = dtk_schema_parse_typed(key->type, text, x->error);
				g_free(text);
				if (!key->default_value) {
					g_free(tag);
					if (cattrs) g_hash_table_unref(cattrs);
					goto fail;
				}
			}
		} else if (tag && (strcmp(tag, "summary") == 0 || strcmp(tag, "description") == 0)) {
			gchar *text = NULL;
			if (selfclose) {
				text = g_strdup("");
			} else if (!dtk_xml_read_text(x, tag, &text)) {
				g_free(tag);
				if (cattrs) g_hash_table_unref(cattrs);
				goto fail;
			}
			if (strcmp(tag, "summary") == 0) {
				g_free(key->summary);
				key->summary = text;
			} else {
				g_free(key->description);
				key->description = text;
			}
		} else if (tag && strcmp(tag, "range") == 0) {
			key->has_range = TRUE;
			if (!dtk_parse_minmax(x, key->type, cattrs ? cattrs : NULL,
					      &key->range_min, &key->range_max)) {
				g_free(tag);
				if (cattrs) g_hash_table_unref(cattrs);
				goto fail;
			}
			/* If parse_minmax consumed nested content, it already ate </range>. */
		} else if (tag && strcmp(tag, "choices") == 0) {
			if (!selfclose) {
				for (;;) {
					gchar *ctag = NULL;
					GHashTable *ca = NULL;
					gboolean cclose = FALSE, cself = FALSE;
					if (!dtk_xml_next_tag(x, &ctag, &ca, &cclose, &cself)) {
						dtk_xml_error(x, "unexpected end of choices");
						g_free(tag);
						if (cattrs) g_hash_table_unref(cattrs);
						goto fail;
					}
					if (cclose) {
						gboolean done = ctag && strcmp(ctag, "choices") == 0;
						g_free(ctag);
						if (ca) g_hash_table_unref(ca);
						if (done)
							break;
						continue;
					}
					if (ctag && strcmp(ctag, "choice") == 0 && ca) {
						const gchar *val = g_hash_table_lookup(ca, "value");
						if (val)
							g_ptr_array_add(choices, g_strdup(val));
					}
					if (ctag && !cself) {
						if (!dtk_xml_skip_element(x, ctag)) {
							g_free(ctag);
							if (ca) g_hash_table_unref(ca);
							g_free(tag);
							if (cattrs) g_hash_table_unref(cattrs);
							goto fail;
						}
					}
					g_free(ctag);
					if (ca) g_hash_table_unref(ca);
				}
			}
		} else if (tag && !selfclose) {
			if (!dtk_xml_skip_element(x, tag)) {
				g_free(tag);
				if (cattrs) g_hash_table_unref(cattrs);
				goto fail;
			}
		}
		g_free(tag);
		if (cattrs)
			g_hash_table_unref(cattrs);
	}
	if (choices->len > 0) {
		g_ptr_array_add(choices, NULL);
		key->choices = (gchar **)g_ptr_array_free(choices, FALSE);
		choices = NULL;
	} else {
		g_ptr_array_unref(choices);
		choices = NULL;
	}
	g_free(range_min_text);
	g_free(range_max_text);
	if (!key->default_value)
		key->default_value = dtk_schema_zero_default(key->type);
	if (!key->default_value)
		goto fail;
	if (key->is_flags && key->choices)
		key->has_range = TRUE;
	return key;
fail:
	g_clear_pointer(&choices, g_ptr_array_unref);
	g_free(range_min_text);
	g_free(range_max_text);
	g_settings_schema_key_unref(key);
	return NULL;
}

static GSettingsSchema *dtk_parse_schema_element(DTKXML *x, GHashTable *attrs,
						 GSettingsSchemaSource *source)
{
	const gchar *id = g_hash_table_lookup(attrs, "id");
	if (!id || !*id) {
		dtk_xml_error(x, "schema missing id");
		return NULL;
	}
	GSettingsSchema *schema = g_new0(GSettingsSchema, 1);
	schema->ref_count = 1;
	schema->source = source;
	schema->id = g_strdup(id);
	const gchar *path = g_hash_table_lookup(attrs, "path");
	if (path && *path) {
		if (path[0] != '/' || path[strlen(path) - 1] != '/') {
			dtk_xml_error(x, "schema path must start and end with '/'");
			g_settings_schema_unref(schema);
			return NULL;
		}
		schema->path = g_strdup(path);
	}
	schema->keys = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					     (GDestroyNotify)g_settings_schema_key_unref);
	schema->children = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	for (;;) {
		gchar *tag = NULL;
		GHashTable *cattrs = NULL;
		gboolean close = FALSE, selfclose = FALSE;
		if (!dtk_xml_next_tag(x, &tag, &cattrs, &close, &selfclose)) {
			dtk_xml_error(x, "unexpected end of schema");
			g_settings_schema_unref(schema);
			return NULL;
		}
		if (close) {
			gboolean done = tag && strcmp(tag, "schema") == 0;
			g_free(tag);
			if (cattrs) g_hash_table_unref(cattrs);
			if (done)
				break;
			continue;
		}
		if (tag && strcmp(tag, "key") == 0 && cattrs) {
			GSettingsSchemaKey *key = dtk_parse_key_element(x, cattrs, schema);
			if (!key) {
				g_free(tag);
				g_hash_table_unref(cattrs);
				g_settings_schema_unref(schema);
				return NULL;
			}
			g_hash_table_replace(schema->keys, g_strdup(key->name), key);
		} else if (tag && strcmp(tag, "child") == 0 && cattrs) {
			const gchar *cname = g_hash_table_lookup(cattrs, "name");
			const gchar *cschema = g_hash_table_lookup(cattrs, "schema");
			if (cname && cschema)
				g_hash_table_replace(schema->children, g_strdup(cname),
						     g_strdup(cschema));
		} else if (tag && !selfclose) {
			if (!dtk_xml_skip_element(x, tag)) {
				g_free(tag);
				if (cattrs) g_hash_table_unref(cattrs);
				g_settings_schema_unref(schema);
				return NULL;
			}
		}
		g_free(tag);
		if (cattrs)
			g_hash_table_unref(cattrs);
	}
	return schema;
}

static gboolean dtk_parse_enum_element(DTKXML *x, GHashTable *attrs, gboolean is_flags,
				       GSettingsSchemaSource *source)
{
	const gchar *id = g_hash_table_lookup(attrs, "id");
	if (!id || !*id) {
		dtk_xml_error(x, is_flags ? "flags missing id" : "enum missing id");
		return FALSE;
	}
	DTKEnumInfo *info = dtk_enum_info_new(id, is_flags);
	const gchar *close_name = is_flags ? "flags" : "enum";
	for (;;) {
		gchar *tag = NULL;
		GHashTable *cattrs = NULL;
		gboolean close = FALSE, selfclose = FALSE;
		if (!dtk_xml_next_tag(x, &tag, &cattrs, &close, &selfclose)) {
			dtk_xml_error(x, "unexpected end of enum/flags");
			dtk_enum_info_unref(info);
			return FALSE;
		}
		if (close) {
			gboolean done = tag && strcmp(tag, close_name) == 0;
			g_free(tag);
			if (cattrs) g_hash_table_unref(cattrs);
			if (done)
				break;
			continue;
		}
		if (tag && strcmp(tag, "value") == 0 && cattrs) {
			const gchar *nick = g_hash_table_lookup(cattrs, "nick");
			const gchar *val = g_hash_table_lookup(cattrs, "value");
			gint iv = val ? (gint)g_ascii_strtoll(val, NULL, 0) : 0;
			if (nick)
				dtk_enum_push(info, nick, iv);
		} else if (tag && !selfclose) {
			if (!dtk_xml_skip_element(x, tag)) {
				g_free(tag);
				if (cattrs) g_hash_table_unref(cattrs);
				dtk_enum_info_unref(info);
				return FALSE;
			}
		}
		g_free(tag);
		if (cattrs)
			g_hash_table_unref(cattrs);
	}
	g_hash_table_replace(source->enums, g_strdup(id), info);
	return TRUE;
}

static gboolean dtk_schema_parse_file(GSettingsSchemaSource *source, const gchar *filename,
				      GError **error)
{
	gchar *contents = NULL;
	gsize len = 0;
	GError *local = NULL;
	if (!g_file_get_contents(filename, &contents, &len, &local)) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Cannot read schema file '%s': %s", filename,
				    local ? local->message : "error");
		g_clear_error(&local);
		return FALSE;
	}
	DTKXML x = { contents, contents + len, 1, error };
	gchar *root = NULL;
	GHashTable *rattrs = NULL;
	gboolean close = FALSE, selfclose = FALSE;
	if (!dtk_xml_next_tag(&x, &root, &rattrs, &close, &selfclose) ||
	    !root || strcmp(root, "schemalist") != 0) {
		if (!x.error || !*x.error)
			dtk_xml_error(&x, "expected <schemalist>");
		g_free(root);
		if (rattrs) g_hash_table_unref(rattrs);
		g_free(contents);
		return FALSE;
	}
	g_free(root);
	if (rattrs) g_hash_table_unref(rattrs);
	if (selfclose) {
		g_free(contents);
		return TRUE;
	}
	gboolean ok = TRUE;
	for (;;) {
		gchar *tag = NULL;
		GHashTable *attrs = NULL;
		gboolean closing = FALSE, sc = FALSE;
		if (!dtk_xml_next_tag(&x, &tag, &attrs, &closing, &sc)) {
			if (x.error && !*x.error)
				dtk_xml_error(&x, "unexpected end of schemalist");
			ok = FALSE;
			g_free(tag);
			if (attrs) g_hash_table_unref(attrs);
			break;
		}
		if (closing) {
			gboolean done = tag && strcmp(tag, "schemalist") == 0;
			g_free(tag);
			if (attrs) g_hash_table_unref(attrs);
			if (done)
				break;
			continue;
		}
		if (tag && strcmp(tag, "enum") == 0 && attrs) {
			ok = dtk_parse_enum_element(&x, attrs, FALSE, source);
		} else if (tag && strcmp(tag, "flags") == 0 && attrs) {
			ok = dtk_parse_enum_element(&x, attrs, TRUE, source);
		} else if (tag && strcmp(tag, "schema") == 0 && attrs) {
			GSettingsSchema *schema = dtk_parse_schema_element(&x, attrs, source);
			if (!schema) {
				ok = FALSE;
			} else {
				g_hash_table_replace(source->schemas, g_strdup(schema->id), schema);
			}
		} else if (tag && !sc) {
			ok = dtk_xml_skip_element(&x, tag);
		}
		g_free(tag);
		if (attrs)
			g_hash_table_unref(attrs);
		if (!ok)
			break;
	}
	g_free(contents);
	return ok;
}


/* ------------------------------------------------------------------ */
/* Minimal read-only gvdb parser and gschemas.compiled loader          */
/* ------------------------------------------------------------------ */

typedef struct DTKGvdbFile {
	GBytes *bytes;
	const guint8 *data;
	gsize size;
	gboolean swapped;
} DTKGvdbFile;

typedef struct DTKGvdbTable {
	DTKGvdbFile *file;
	const guint8 *bloom;
	guint32 n_bloom;
	const guint8 *buckets;
	guint32 n_buckets;
	const guint8 *items;
	guint32 n_items;
} DTKGvdbTable;

static guint16 dtk_le16(const guint8 *p)
{
	return (guint16)(p[0] | ((guint16)p[1] << 8));
}

static guint32 dtk_le32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) |
	       ((guint32)p[2] << 16) | ((guint32)p[3] << 24);
}

static gboolean dtk_gvdb_setup_table(DTKGvdbTable *t, guint32 start, guint32 end)
{
	if (!t || !t->file || start > end || end > t->file->size ||
	    (start & 3) || end - start < 8)
		return FALSE;
	const guint8 *hdr = t->file->data + start;
	gsize size = (gsize)(end - start) - 8;
	guint32 raw_nbloom = dtk_le32(hdr);
	guint32 nbloom = raw_nbloom & 0x07ffffffu;
	guint32 nbuckets = dtk_le32(hdr + 4);
	if ((gsize)nbloom > size / 4)
		return FALSE;
	t->bloom = hdr + 8;
	t->n_bloom = nbloom;
	size -= (gsize)nbloom * 4;
	if ((gsize)nbuckets > size / 4)
		return FALSE;
	t->buckets = t->bloom + (gsize)nbloom * 4;
	t->n_buckets = nbuckets;
	size -= (gsize)nbuckets * 4;
	if (size % 24)
		return FALSE;
	t->items = t->buckets + (gsize)nbuckets * 4;
	t->n_items = (guint32)(size / 24);
	return TRUE;
}

static gboolean dtk_gvdb_check_name(DTKGvdbTable *t, const guint8 *item,
				    const gchar *key, guint keylen, gint depth)
{
	if (depth > 64)
		return FALSE;
	guint32 ks = dtk_le32(item + 8);
	guint16 kl = dtk_le16(item + 12);
	if ((gsize)ks > t->file->size || (gsize)ks + kl > t->file->size ||
	    kl > keylen)
		return FALSE;
	keylen -= kl;
	if (memcmp(t->file->data + ks, key + keylen, kl) != 0)
		return FALSE;
	guint32 parent = dtk_le32(item + 4);
	if (keylen == 0 && parent == 0xffffffffu)
		return TRUE;
	if (parent < t->n_items && kl > 0)
		return dtk_gvdb_check_name(t, t->items + (gsize)parent * 24, key, keylen,
					   depth + 1);
	return FALSE;
}

static const guint8 *dtk_gvdb_lookup(DTKGvdbTable *t, const gchar *key, gchar type)
{
	if (!t || !key || !t->n_buckets || !t->n_items)
		return NULL;
	guint32 hash = 5381;
	guint keylen = 0;
	for (; key[keylen]; keylen++)
		hash = hash * 33u + (guint32)(gint8)key[keylen];
	guint32 bucket = hash % t->n_buckets;
	guint32 itemno = dtk_le32(t->buckets + (gsize)bucket * 4);
	guint32 lastno;
	if (bucket == t->n_buckets - 1)
		lastno = t->n_items;
	else {
		lastno = dtk_le32(t->buckets + (gsize)(bucket + 1) * 4);
		if (lastno > t->n_items)
			lastno = t->n_items;
	}
	while (itemno < lastno) {
		const guint8 *item = t->items + (gsize)itemno * 24;
		if (dtk_le32(item) == hash && item[14] == type &&
		    dtk_gvdb_check_name(t, item, key, keylen, 0))
			return item;
		itemno++;
	}
	return NULL;
}

static gboolean dtk_gvdb_deref(DTKGvdbTable *t, const guint8 *item,
			       gsize alignment, const guint8 **ptr, gsize *size)
{
	guint32 start = dtk_le32(item + 16);
	guint32 end = dtk_le32(item + 20);
	if (start > end || end > t->file->size || (alignment && (start & (alignment - 1))))
		return FALSE;
	if (ptr)
		*ptr = t->file->data + start;
	if (size)
		*size = (gsize)(end - start);
	return TRUE;
}

static gchar **dtk_gvdb_list(DTKGvdbTable *t, const gchar *key)
{
	const guint8 *item = dtk_gvdb_lookup(t, key, 'L');
	if (!item)
		return NULL;
	const guint8 *listp = NULL;
	gsize size = 0;
	if (!dtk_gvdb_deref(t, item, 4, &listp, &size) || (size % 4) != 0)
		return NULL;
	guint n = (guint)(size / 4);
	gchar **out = g_new0(gchar *, (gsize)n + 1);
	for (guint i = 0; i < n; i++) {
		guint32 idx = dtk_le32(listp + (gsize)i * 4);
		if (idx < t->n_items) {
			const guint8 *ci = t->items + (gsize)idx * 24;
			guint32 ks = dtk_le32(ci + 8);
			guint16 kl = dtk_le16(ci + 12);
			if ((gsize)ks + kl <= t->file->size)
				out[i] = g_strndup((const gchar *)t->file->data + ks, kl);
		}
		if (!out[i])
			out[i] = g_strdup("");
	}
	out[n] = NULL;
	return out;
}

static GVariant *dtk_gvdb_get_value(DTKGvdbTable *t, const gchar *key)
{
	const guint8 *item = dtk_gvdb_lookup(t, key, 'v');
	if (!item)
		return NULL;
	const guint8 *ptr = NULL;
	gsize size = 0;
	if (!dtk_gvdb_deref(t, item, 8, &ptr, &size))
		return NULL;
	GVariant *outer = g_variant_new_from_data(G_VARIANT_TYPE_VARIANT, ptr, size,
						  TRUE, NULL, NULL);
	if (!outer)
		return NULL;
	GVariant *inner = g_variant_get_variant(outer);
	g_variant_unref(g_variant_ref_sink(outer));
	if (inner && t->file->swapped) {
		GVariant *sw = g_variant_byteswap(inner);
		g_variant_unref(inner);
		inner = sw;
	}
	return inner;
}

static gboolean dtk_gvdb_get_table(DTKGvdbTable *t, const gchar *key, DTKGvdbTable *out)
{
	const guint8 *item = dtk_gvdb_lookup(t, key, 'H');
	if (!item)
		return FALSE;
	guint32 start = dtk_le32(item + 16);
	guint32 end = dtk_le32(item + 20);
	out->file = t->file;
	return dtk_gvdb_setup_table(out, start, end);
}

static gboolean dtk_parse_strinfo(const guint8 *bytes, gsize byte_len,
				  DTKEnumInfo **enum_out, gchar ***choices_out)
{
	if (!bytes || byte_len < 8 || (byte_len % 4) != 0)
		return FALSE;
	const guint32 *words = (const guint32 *)(const void *)bytes;
	guint n_words = (guint)(byte_len / 4);
	const guint8 *base = bytes;
	gsize end_off = byte_len;
	DTKEnumInfo *info = enum_out ? dtk_enum_info_new("compiled", FALSE) : NULL;
	GPtrArray *choices = g_ptr_array_new_with_free_func(g_free);
	gsize pos = 0;
	while (pos + 4 <= end_off) {
		guint32 value;
		memcpy(&value, base + pos, 4);
		pos += 4;
		if (pos >= end_off)
			break;
		const guint8 *str = base + pos;
		gboolean alias = (str[0] == 0xfe);
		if (str[0] != 0xff && str[0] != 0xfe)
			break;
		gsize k = 1;
		while (pos + k < end_off && str[k] != 0xff)
			k++;
		if (pos + k >= end_off)
			break;
		gsize total = k + 1; /* include trailing 0xff */
		gsize n_words_str = (total + 3) / 4;
		if (n_words_str < 2)
			n_words_str = 2;
		const gchar *nick = (const gchar *)(str + 1);
		if (!alias) {
			if (enum_out)
				dtk_enum_push(info, nick, (gint)value);
			else
				g_ptr_array_add(choices, g_strdup(nick));
		}
		gsize advance = n_words_str * 4;
		if (advance > end_off - pos)
			break;
		pos += advance;
	}
	(void)words;
	(void)n_words;
	if (enum_out) {
		*enum_out = info;
		g_ptr_array_unref(choices);
	} else {
		if (choices->len > 0) {
			g_ptr_array_add(choices, NULL);
			*choices_out = (gchar **)g_ptr_array_free(choices, FALSE);
		} else {
			g_ptr_array_free(choices, TRUE);
			*choices_out = NULL;
		}
	}
	return TRUE;
}

static GSettingsSchemaKey *dtk_parse_compiled_key(GSettingsSchema *schema,
						 const gchar *name, GVariant *raw)
{
	if (!raw || !g_variant_is_of_type(raw, G_VARIANT_TYPE_TUPLE))
		return NULL;
	if (g_variant_n_children(raw) < 1)
		return NULL;
	GVariant *def = g_variant_get_child_value(raw, 0);
	if (!def)
		return NULL;
	GSettingsSchemaKey *key = g_new0(GSettingsSchemaKey, 1);
	key->ref_count = 1;
	key->schema = schema;
	key->name = g_strdup(name);
	key->type = g_strdup(g_variant_get_type_string(def));
	key->default_value = g_variant_ref(def);
	g_variant_unref(def);
	gsize n_ext = g_variant_n_children(raw);
	for (gsize i = 1; i < n_ext; i++) {
		GVariant *ext = g_variant_get_child_value(raw, i);
		if (!ext)
			continue;
		if (!g_variant_is_of_type(ext, G_VARIANT_TYPE_TUPLE) ||
		    g_variant_n_children(ext) < 2) {
			g_variant_unref(ext);
			continue;
		}
		GVariant *codev = g_variant_get_child_value(ext, 0);
		GVariant *data = g_variant_get_child_value(ext, 1);
		if (!codev || !data) {
			if (codev) g_variant_unref(codev);
			if (data) g_variant_unref(data);
			g_variant_unref(ext);
			continue;
		}
		guchar code = g_variant_is_of_type(codev, G_VARIANT_TYPE_BYTE) ?
			      g_variant_get_byte(codev) : 0;
		if (code == 'e' || code == 'f' || code == 'c') {
			gsize nelem = 0;
			const guint8 *fb = g_variant_get_fixed_array(data, &nelem, 4);
			if (code == 'c') {
				gchar **ch = NULL;
				if (dtk_parse_strinfo(fb, nelem * 4, NULL, &ch)) {
					g_strfreev(key->choices);
					key->choices = ch;
				}
			} else {
				DTKEnumInfo *info = NULL;
				if (dtk_parse_strinfo(fb, nelem * 4, &info, NULL)) {
					if (key->enum_info)
						dtk_enum_info_unref(key->enum_info);
					key->enum_info = info;
					if (code == 'e')
						key->is_enum = TRUE;
					else
						key->is_flags = TRUE;
				}
			}
		} else if (code == 'r') {
			if (g_variant_is_of_type(data, G_VARIANT_TYPE_TUPLE) &&
			    g_variant_n_children(data) == 2) {
				GVariant *minv = g_variant_get_child_value(data, 0);
				GVariant *maxv = g_variant_get_child_value(data, 1);
				if (key->range_min) g_variant_unref(key->range_min);
				if (key->range_max) g_variant_unref(key->range_max);
				key->range_min = g_variant_ref(minv);
				key->range_max = g_variant_ref(maxv);
				g_variant_unref(minv);
				g_variant_unref(maxv);
				key->has_range = TRUE;
			}
		}
		g_variant_unref(codev);
		g_variant_unref(data);
		g_variant_unref(ext);
	}
	return key;
}

static gboolean dtk_schema_parse_compiled(GSettingsSchemaSource *source,
					  const gchar *filename, GError **error)
{
	gchar *contents = NULL;
	gsize size = 0;
	GError *local = NULL;
	if (!g_file_get_contents(filename, &contents, &size, &local)) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Cannot read compiled schema '%s': %s", filename,
				    local ? local->message : "error");
		g_clear_error(&local);
		return FALSE;
	}
	if (size < 24 || dtk_le32((const guint8 *)contents) != 1918981703u ||
	    dtk_le32((const guint8 *)contents + 4) != 1953390953u ||
	    dtk_le32((const guint8 *)contents + 8) != 0) {
		g_free(contents);
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Invalid compiled schema file '%s'", filename);
		return FALSE;
	}
	DTKGvdbFile file = {
		.bytes = g_bytes_new_take(contents, size),
		.data = (const guint8 *)contents,
		.size = size,
		.swapped = FALSE,
	};
	DTKGvdbTable root = { .file = &file };
	guint32 root_start = dtk_le32(file.data + 16);
	guint32 root_end = dtk_le32(file.data + 20);
	if (!dtk_gvdb_setup_table(&root, root_start, root_end)) {
		g_bytes_unref(file.bytes);
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Invalid compiled schema table in '%s'", filename);
		return FALSE;
	}
	gchar **schema_ids = dtk_gvdb_list(&root, "");
	if (!schema_ids) {
		g_bytes_unref(file.bytes);
		return TRUE; /* empty schema file */
	}
	gboolean ok = TRUE;
	for (guint i = 0; schema_ids[i] && ok; i++) {
		const gchar *sid = schema_ids[i];
		if (!*sid)
			continue;
		DTKGvdbTable st;
		if (!dtk_gvdb_get_table(&root, sid, &st))
			continue;
		GSettingsSchema *schema = g_new0(GSettingsSchema, 1);
		schema->ref_count = 1;
		schema->source = source;
		schema->id = g_strdup(sid);
		schema->keys = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
						     (GDestroyNotify)g_settings_schema_key_unref);
		schema->children = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
		GVariant *pathv = dtk_gvdb_get_value(&st, ".path");
		if (pathv) {
			if (g_variant_is_of_type(pathv, G_VARIANT_TYPE_STRING))
				schema->path = g_strdup(g_variant_get_string(pathv, NULL));
			g_variant_unref(pathv);
		}
		GVariant *extv = dtk_gvdb_get_value(&st, ".extends");
		if (extv)
			g_variant_unref(extv);
		gchar **items = dtk_gvdb_list(&st, "");
		if (items) {
			for (guint j = 0; items[j]; j++) {
				const gchar *name = items[j];
				if (!*name || name[0] == '.')
					continue;
				gsize nlen = strlen(name);
				if (name[nlen - 1] == '/') {
					gchar *cname = g_strndup(name, nlen - 1);
					GVariant *childv = dtk_gvdb_get_value(&st, name);
					if (childv &&
					    g_variant_is_of_type(childv, G_VARIANT_TYPE_STRING))
						g_hash_table_replace(schema->children, cname,
								     g_strdup(g_variant_get_string(childv, NULL)));
					else
						g_free(cname);
					if (childv)
						g_variant_unref(childv);
				} else {
					GVariant *raw = dtk_gvdb_get_value(&st, name);
					if (raw) {
						GSettingsSchemaKey *key =
							dtk_parse_compiled_key(schema, name, raw);
						if (key)
							g_hash_table_replace(schema->keys,
									     g_strdup(name), key);
						g_variant_unref(raw);
					}
				}
			}
			g_strfreev(items);
		}
		g_hash_table_replace(source->schemas, g_strdup(schema->id), schema);
	}
	g_strfreev(schema_ids);
	g_bytes_unref(file.bytes);
	return ok;
}

static gboolean dtk_schema_scan_directory(GSettingsSchemaSource *source,
					  const gchar *directory, gboolean ignore_errors,
					  GError **error)
{
	if (ignore_errors) {
		if (!g_file_test(directory, G_FILE_TEST_IS_DIR))
			return TRUE;
	} else if (!g_file_test(directory, G_FILE_TEST_IS_DIR)) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
				    "Cannot open schema directory '%s'", directory);
		return FALSE;
	}
	GDir *dir = g_dir_open(directory, 0, NULL);
	if (!dir) {
		if (!ignore_errors && error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
				    "Cannot open schema directory '%s'", directory);
		return ignore_errors;
	}
	gchar *compiled = g_build_filename(directory, "gschemas.compiled", NULL);
	gboolean has_compiled = g_file_test(compiled, G_FILE_TEST_IS_REGULAR);
	if (has_compiled) {
		GError *cerr = NULL;
		if (dtk_schema_parse_compiled(source, compiled, &cerr)) {
			g_free(compiled);
			g_dir_close(dir);
			return TRUE;
		}
		if (!ignore_errors) {
			if (error && !*error) {
				*error = cerr;
				cerr = NULL;
			}
			g_clear_error(&cerr);
			g_free(compiled);
			g_dir_close(dir);
			return FALSE;
		}
		g_clear_error(&cerr);
	}
	g_free(compiled);
	const gchar *name;
	gboolean ok = TRUE;
	guint xml_files = 0;
	while ((name = g_dir_read_name(dir)) != NULL) {
		gsize nlen = strlen(name);
		if (nlen < 12 || strcmp(name + nlen - 12, ".gschema.xml") != 0)
			continue;
		xml_files++;
		gchar *path = g_build_filename(directory, name, NULL);
		GError *ferr = NULL;
		if (!dtk_schema_parse_file(source, path, &ferr)) {
			if (!ignore_errors) {
				if (error && !*error) {
					*error = ferr;
					ferr = NULL;
				}
				ok = FALSE;
			}
			g_clear_error(&ferr);
		}
		g_free(path);
		if (!ok)
			break;
	}
	g_dir_close(dir);
	(void)xml_files;
	return ok;
}

GSettingsSchemaSource *g_settings_schema_source_new_from_directory(const gchar *directory,
								    GSettingsSchemaSource *parent,
								    gboolean trusted,
								    GError **error)
{
	(void)trusted;
	if (!directory || !*directory) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Schema directory must not be empty");
		return NULL;
	}
	GDir *dir = g_dir_open(directory, 0, NULL);
	if (!dir) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
				    "Cannot open schema directory '%s'", directory);
		return NULL;
	}
	g_dir_close(dir);
	GSettingsSchemaSource *source = dtk_schema_source_new_internal(directory, parent);
	if (!dtk_schema_scan_directory(source, directory, FALSE, error)) {
		g_settings_schema_source_unref(source);
		return NULL;
	}
	return source;
}

GSettingsSchema *g_settings_schema_source_lookup(GSettingsSchemaSource *source,
						 const gchar *schema_id, gboolean recursive)
{
	if (!source || !schema_id)
		return NULL;
	GSettingsSchema *schema = g_hash_table_lookup(source->schemas, schema_id);
	if (schema)
		return g_settings_schema_ref(schema);
	if (recursive && source->parent)
		return g_settings_schema_source_lookup(source->parent, schema_id, TRUE);
	return NULL;
}

static void dtk_collect_schema_ids(GSettingsSchemaSource *source, gboolean recursive,
				   GPtrArray *non_reloc, GPtrArray *reloc,
				   gboolean first_only)
{
	if (!source)
		return;
	GHashTableIter iter;
	gpointer k, v;
	g_hash_table_iter_init(&iter, source->schemas);
	while (g_hash_table_iter_next(&iter, &k, &v)) {
		GSettingsSchema *schema = v;
		if (first_only) {
			gboolean dup = FALSE;
			for (guint i = 0; i < non_reloc->len && !dup; i++)
				if (strcmp(non_reloc->pdata[i], schema->id) == 0)
					dup = TRUE;
			for (guint i = 0; i < reloc->len && !dup; i++)
				if (strcmp(reloc->pdata[i], schema->id) == 0)
					dup = TRUE;
			if (dup)
				continue;
		}
		if (schema->path)
			g_ptr_array_add(non_reloc, g_strdup(schema->id));
		else
			g_ptr_array_add(reloc, g_strdup(schema->id));
	}
	if (recursive && source->parent)
		dtk_collect_schema_ids(source->parent, TRUE, non_reloc, reloc, first_only);
}

static gint dtk_str_ptr_cmp(gconstpointer a, gconstpointer b)
{
	const gchar *sa = *(const gchar *const *)a;
	const gchar *sb = *(const gchar *const *)b;
	return g_strcmp0(sa, sb);
}

static gchar **dtk_ptr_array_to_strv(GPtrArray *arr)
{
	g_ptr_array_sort(arr, dtk_str_ptr_cmp);
	g_ptr_array_add(arr, NULL);
	return (gchar **)g_ptr_array_free(arr, FALSE);
}

void g_settings_schema_source_list_schemas(GSettingsSchemaSource *source, gboolean recursive,
					   gchar ***non_relocatable, gchar ***relocatable)
{
	GPtrArray *nr = g_ptr_array_new_with_free_func(g_free);
	GPtrArray *rel = g_ptr_array_new_with_free_func(g_free);
	dtk_collect_schema_ids(source, recursive, nr, rel, TRUE);
	if (non_relocatable)
		*non_relocatable = dtk_ptr_array_to_strv(nr);
	else
		g_ptr_array_unref(nr);
	if (relocatable)
		*relocatable = dtk_ptr_array_to_strv(rel);
	else
		g_ptr_array_unref(rel);
}

/* ------------------------------------------------------------------ */
/* Default source                                                      */
/* ------------------------------------------------------------------ */

static GSettingsSchemaSource *dtk_default_source_create(void)
{
	GSettingsSchemaSource *source = dtk_schema_source_new_internal(NULL, NULL);
	GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
	const gchar *env = g_getenv("GSETTINGS_SCHEMA_DIR");
	if (env && *env) {
		gchar **parts = g_strsplit(env, ":", -1);
		for (guint i = 0; parts && parts[i]; i++) {
			if (parts[i][0])
				g_ptr_array_add(dirs, g_strdup(parts[i]));
		}
		g_strfreev(parts);
	}
	const gchar *user_data = g_get_user_data_dir();
	if (user_data)
		g_ptr_array_add(dirs, g_build_filename(user_data, "glib-2.0", "schemas", NULL));
	const gchar *const *sys_dirs = g_get_system_data_dirs();
	for (guint i = 0; sys_dirs && sys_dirs[i]; i++)
		g_ptr_array_add(dirs,
				g_build_filename(sys_dirs[i], "glib-2.0", "schemas", NULL));
	/* Load from lowest priority to highest so GSETTINGS_SCHEMA_DIR wins. */
	for (gint i = (gint)dirs->len - 1; i >= 0; i--) {
		const gchar *dir = dirs->pdata[i];
		dtk_schema_scan_directory(source, dir, TRUE, NULL);
	}
	g_ptr_array_unref(dirs);
	return source;
}

GSettingsSchemaSource *g_settings_schema_source_get_default(void)
{
	static gsize once = 0;
	static GSettingsSchemaSource *default_source = NULL;
	if (g_once_init_enter(&once)) {
		default_source = dtk_default_source_create();
		g_once_init_leave(&once, (gsize)(1));
	}
	return default_source;
}

/* ------------------------------------------------------------------ */
/* Schema key metadata / ranges                                        */
/* ------------------------------------------------------------------ */

const GVariantType *g_settings_schema_key_get_value_type(GSettingsSchemaKey *key)
{
	return key ? (const GVariantType *)key->type : NULL;
}

const gchar *g_settings_schema_key_get_name(GSettingsSchemaKey *key)
{
	return key ? key->name : NULL;
}

const gchar *g_settings_schema_key_get_summary(GSettingsSchemaKey *key)
{
	return key ? key->summary : NULL;
}

const gchar *g_settings_schema_key_get_description(GSettingsSchemaKey *key)
{
	return key ? key->description : NULL;
}

GVariant *g_settings_schema_key_get_default_value(GSettingsSchemaKey *key)
{
	if (!key || !key->default_value)
		return NULL;
	return g_variant_ref(key->default_value);
}

GVariant *dtk_settings_schema_key_default(GSettingsSchemaKey *key)
{
	return g_settings_schema_key_get_default_value(key);
}

static DTKEnumInfo *dtk_source_lookup_enum_chain(GSettingsSchemaSource *source,
						 const gchar *id)
{
	for (; source; source = source->parent) {
		DTKEnumInfo *e = g_hash_table_lookup(source->enums, id);
		if (e)
			return e;
	}
	return NULL;
}

DTKEnumInfo *dtk_settings_schema_resolve_enum(GSettingsSchemaKey *key)
{
	if (!key)
		return NULL;
	if (key->enum_info)
		return key->enum_info;
	if (!key->enum_id || !key->schema || !key->schema->source)
		return NULL;
	return dtk_source_lookup_enum_chain(key->schema->source, key->enum_id);
}

gboolean dtk_settings_schema_has_range(GSettingsSchemaKey *key)
{
	return key && (key->has_range || key->is_enum || key->is_flags ||
		       (key->choices && key->choices[0]));
}

static gchar **dtk_key_choices(GSettingsSchemaKey *key)
{
	if (!key)
		return NULL;
	DTKEnumInfo *info = dtk_settings_schema_resolve_enum(key);
	if (info && info->nicks && info->nicks->len > 0) {
		guint n = info->nicks->len;
		gchar **out = g_new0(gchar *, (gsize)n + 1);
		for (guint i = 0; i < n; i++)
			out[i] = g_strdup(info->nicks->pdata[i]);
		return out;
	}
	if (key->choices) {
		guint n = g_strv_length((gchar **)key->choices);
		gchar **out = g_new0(gchar *, (gsize)n + 1);
		for (guint i = 0; i < n; i++)
			out[i] = g_strdup(key->choices[i]);
		return out;
	}
	return NULL;
}

static GVariant *dtk_range_wrap(const gchar *kind, GVariant *payload)
{
	GVariant *kindv = g_variant_new_string(kind);
	GVariant *wrapped = g_variant_new_variant(payload);
	if (!kindv || !wrapped) {
		if (kindv) g_variant_unref(g_variant_ref_sink(kindv));
		if (wrapped) g_variant_unref(g_variant_ref_sink(wrapped));
		return NULL;
	}
	GVariant *pair[2] = { kindv, wrapped };
	GVariant *res = g_variant_new_tuple(pair, 2);
	if (!res)
		return NULL;
	return g_variant_ref_sink(res);
}

GVariant *g_settings_schema_key_get_range(GSettingsSchemaKey *key)
{
	if (!key || !key->type)
		return NULL;
	if (key->is_enum || key->is_flags) {
		gchar **choices = dtk_key_choices(key);
		GVariant *arr;
		if (choices) {
			arr = g_variant_new_strv((const gchar *const *)choices, -1);
			g_strfreev(choices);
		} else {
			const gchar *empty[] = { NULL };
			arr = g_variant_new_strv(empty, 0);
		}
		if (!arr)
			return NULL;
		return dtk_range_wrap(key->is_flags ? "flags" : "enum", arr);
	}
	if (key->choices && key->choices[0]) {
		GVariant *arr = g_variant_new_strv((const gchar *const *)key->choices, -1);
		if (!arr)
			return NULL;
		return dtk_range_wrap("enum", arr);
	}
	if (key->has_range && key->range_min && key->range_max) {
		GVariant *minv = g_variant_ref(key->range_min);
		GVariant *maxv = g_variant_ref(key->range_max);
		GVariant *pair[2] = { minv, maxv };
		GVariant *tup = g_variant_new_tuple(pair, 2);
		g_variant_unref(minv);
		g_variant_unref(maxv);
		if (!tup)
			return NULL;
		return dtk_range_wrap("range", tup);
	}
	/* Generic "type" range: empty array of the key type. */
	GVariant *arr = g_variant_new_array((const GVariantType *)key->type, NULL, 0);
	if (!arr)
		return NULL;
	return dtk_range_wrap("type", arr);
}

static gboolean dtk_str_in_choices(const gchar *s, gchar **choices)
{
	if (!s || !choices)
		return FALSE;
	for (guint i = 0; choices[i]; i++)
		if (strcmp(s, choices[i]) == 0)
			return TRUE;
	return FALSE;
}

gboolean g_settings_schema_key_range_check(GSettingsSchemaKey *key, GVariant *value)
{
	if (!key || !value || !key->type)
		return FALSE;
	if (!g_variant_is_of_type(value, (const GVariantType *)key->type))
		return FALSE;
	if (key->is_enum) {
		if (!g_variant_is_of_type(value, G_VARIANT_TYPE_STRING))
			return FALSE;
		gchar **choices = dtk_key_choices(key);
		gboolean ok = dtk_str_in_choices(g_variant_get_string(value, NULL), choices);
		g_strfreev(choices);
		return ok;
	}
	if (key->is_flags) {
		gchar **choices = dtk_key_choices(key);
		gboolean ok = TRUE;
		if (!choices)
			return TRUE;
		gsize n = g_variant_n_children(value);
		for (gsize i = 0; i < n; i++) {
			GVariant *c = g_variant_get_child_value(value, i);
			const gchar *nick = (c && g_variant_is_of_type(c, G_VARIANT_TYPE_STRING)) ?
					    g_variant_get_string(c, NULL) : NULL;
			if (!nick || !dtk_str_in_choices(nick, choices))
				ok = FALSE;
			if (c)
				g_variant_unref(c);
			if (!ok)
				break;
		}
		g_strfreev(choices);
		return ok;
	}
	if (key->choices && key->choices[0]) {
		if (!g_variant_is_of_type(value, G_VARIANT_TYPE_STRING))
			return FALSE;
		return dtk_str_in_choices(g_variant_get_string(value, NULL), key->choices);
	}
	if (key->has_range && key->range_min && key->range_max) {
		if (g_variant_compare(value, key->range_min) < 0)
			return FALSE;
		if (g_variant_compare(value, key->range_max) > 0)
			return FALSE;
	}
	return TRUE;
}

gboolean dtk_settings_schema_key_range_check_internal(GSettingsSchemaKey *key, GVariant *value)
{
	return g_settings_schema_key_range_check(key, value);
}

/* ------------------------------------------------------------------ */
/* Legacy helpers                                                      */
/* ------------------------------------------------------------------ */

static const gchar **dtk_list_schemas_static(gboolean relocatable)
{
	static GMutex lock; static gchar **non_rel = NULL; static gchar **rel = NULL;
	g_mutex_lock(&lock);
	if (!non_rel && !rel) {
		GSettingsSchemaSource *src = g_settings_schema_source_get_default();
		g_settings_schema_source_list_schemas(src, TRUE, &non_rel, &rel);
	}
	g_mutex_unlock(&lock);
	return (const gchar **)(relocatable ? rel : non_rel);
}

const gchar *const *g_settings_list_schemas(void)
{
	return dtk_list_schemas_static(FALSE);
}

const gchar *const *g_settings_list_relocatable_schemas(void)
{
	return dtk_list_schemas_static(TRUE);
}
