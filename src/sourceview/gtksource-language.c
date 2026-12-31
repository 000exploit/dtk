/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* GtkSourceLanguage, GtkSourceLanguageManager and .lang XML parser. */
#include "gtksource-private.h"
#include "sv-xml.h"

#include <string.h>
#include <stdlib.h>

SvStyleInfo *sv_style_info_new(const char *name, const char *map_to)
{
	SvStyleInfo *i = g_new0(SvStyleInfo, 1);
	i->name = g_strdup(name);
	i->map_to = g_strdup(map_to);
	return i;
}
void sv_style_info_free(gpointer data)
{
	SvStyleInfo *i = data;
	if (!i) return;
	g_free(i->name);
	g_free(i->map_to);
	g_free(i);
}

static SvContextClass *context_class_new(const char *name, gboolean enabled)
{
	SvContextClass *c = g_new0(SvContextClass, 1);
	c->name = g_strdup(name);
	c->enabled = enabled;
	return c;
}
static void context_class_free(gpointer data)
{
	SvContextClass *c = data;
	if (!c) return;
	g_free(c->name);
	g_free(c);
}

static gboolean str_to_bool(const char *s)
{
	if (!s) return FALSE;
	return !g_ascii_strcasecmp(s, "true") || !g_ascii_strcasecmp(s, "yes") ||
	       !g_ascii_strcasecmp(s, "1");
}

static gboolean id_is_decorated(const char *id)
{
	if (!id) return FALSE;
	const char *c = strchr(id, ':');
	return c && strcmp(c + 1, "*") != 0;
}

static char *decorate_id(const char *lang, const char *id)
{
	return g_strdup_printf("%s:%s", lang, id);
}

/* ------------------------------------------------------------------ */
/* Context definitions                                                 */
/* ------------------------------------------------------------------ */

static SvContextDefinition *definition_ref(SvContextDefinition *d)
{
	if (d) d->ref_count++;
	return d;
}

static void definition_free(gpointer data)
{
	SvContextDefinition *d = data;
	if (!d || --d->ref_count > 0)
		return;
	sv_regex_unref(d->match);
	sv_regex_unref(d->start);
	sv_regex_unref(d->end);
	sv_regex_unref(d->reg_all);
	g_free(d->id);
	g_free(d->default_style);
	for (GSList *l = d->children; l; l = l->next) {
		SvDefinitionChild *ch = l->data;
		if (!ch->resolved) g_free(ch->u.id);
		g_free(ch->style);
		g_free(ch);
	}
	g_slist_free(d->children);
	for (GSList *l = d->sub_patterns; l; l = l->next) {
		SvSubPatternDef *sp = l->data;
		g_free(sp->style);
		g_free(sp->name);
		g_slist_free_full(sp->classes, context_class_free);
		g_free(sp);
	}
	g_slist_free(d->sub_patterns);
	g_slist_free_full(d->classes, context_class_free);
	g_free(d);
}

SvContextData *sv_context_data_ref(SvContextData *data)
{
	if (data) data->ref_count++;
	return data;
}
void sv_context_data_unref(SvContextData *data)
{
	if (!data || --data->ref_count > 0)
		return;
	g_hash_table_destroy(data->definitions);
	g_hash_table_destroy(data->originals);
	g_free(data);
}

static SvContextDefinition *data_lookup(SvContextData *data, const char *id)
{
	if (!data || !id) return NULL;
	SvContextDefinition *d = g_hash_table_lookup(data->definitions, id);
	if (!d) d = g_hash_table_lookup(data->originals, id);
	return d;
}

static void data_insert(SvContextData *data, const char *id, SvContextDefinition *def)
{
	g_hash_table_replace(data->definitions, g_strdup(id), definition_ref(def));
	char *orig = g_strdup_printf("@%s", id);
	g_hash_table_replace(data->originals, orig, definition_ref(def));
}

static gboolean context_is_pure_container(SvContextDefinition *d)
{
	return d && d->type == SV_CONTEXT_TYPE_CONTAINER && d->start == NULL;
}

/* ------------------------------------------------------------------ */
/* Parser state                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
	char *id;
	char *ref;
} SvReplacement;

typedef struct {
	GtkSourceLanguage *language;
	SvContextData *ctx_data;
	GHashTable *defined_regexes; /* id -> char* expanded */
	GHashTable *styles_mapping;  /* id -> SvStyleInfo* */
	GHashTable *loaded_lang_ids;
	GPtrArray *replacements;     /* SvReplacement* */
} SvShared;

typedef struct {
	SvShared *shared;
	char *current_lang_id;
	char *language_decoration;
	GPtrArray *curr_parents; /* char* stack */
	char *opening_delimiter;
	char *closing_delimiter;
	guint regex_flags;
	guint id_cookie;
} SvFileParse;

static void replacement_free(gpointer p)
{
	SvReplacement *r = p;
	if (!r) return;
	g_free(r->id);
	g_free(r->ref);
	g_free(r);
}

static gboolean parse_file(SvShared *shared, const char *filename);
static void process_context_node(SvFileParse *fp, SvXmlNode *node);
static void process_children(SvFileParse *fp, SvXmlNode *node);
static void process_define_regex(SvFileParse *fp, SvXmlNode *node);
static void process_default_options(SvFileParse *fp, SvXmlNode *node);
static void process_replace(SvFileParse *fp, SvXmlNode *node);

static guint update_regex_flags(guint flags, const char *name, const char *value)
{
	gboolean set_flag = str_to_bool(value);
	if (strcmp(name, "case-sensitive") == 0) {
		if (!set_flag) flags |= SV_REGEX_CASELESS;
		else flags &= ~SV_REGEX_CASELESS;
	} else if (strcmp(name, "extended") == 0) {
		if (set_flag) flags |= SV_REGEX_EXTENDED;
		else flags &= ~SV_REGEX_EXTENDED;
	} else if (strcmp(name, "dupnames") == 0) {
		if (set_flag) flags |= SV_REGEX_DUPNAMES;
		else flags &= ~SV_REGEX_DUPNAMES;
	}
	return flags;
}

static guint regex_flags_from_node(SvXmlNode *node, guint base)
{
	guint flags = base;
	for (guint i = 0; node->attr_names && node->attr_names[i]; i++)
		flags = update_regex_flags(flags, node->attr_names[i], node->attr_values[i]);
	return flags;
}

static gboolean expand_vars(SvFileParse *fp, const char *regex, char **out,
			    char **errmsg)
{
	GString *res = g_string_new(NULL);
	const char *p = regex;
	while (*p) {
		const char *hit = strstr(p, "\\%{");
		if (!hit) {
			g_string_append(res, p);
			break;
		}
		const char *q = hit;
		gsize slashes = 0;
		while (q > p && q[-1] == '\\') { slashes++; q--; }
		const char *end = strchr(hit + 3, '}');
		if (!end) {
			g_string_append(res, p);
			break;
		}
		if (slashes % 2 == 1) {
			/* Escaped backslash before %{ : copy unchanged through the brace. */
			g_string_append_len(res, p, (gssize)(end + 1 - p));
			p = end + 1;
			continue;
		}
		const char *at = memchr(hit + 3, '@', (gssize)(end - (hit + 3)));
		if (at) {
			/* leave start references for the engine */
			g_string_append_len(res, p, (gssize)(end + 1 - p));
			p = end + 1;
			continue;
		}
		char *rawid = g_strndup(hit + 3, (gsize)(end - (hit + 3)));
		char *id = id_is_decorated(rawid) ? g_strdup(rawid) :
			decorate_id(fp->current_lang_id, rawid);
		g_free(rawid);
		const char *subst = g_hash_table_lookup(fp->shared->defined_regexes, id);
		if (!subst) {
			if (errmsg && !*errmsg)
				*errmsg = g_strdup_printf("Unknown id '%s' in regex", id);
			g_free(id);
			g_string_free(res, TRUE);
			return FALSE;
		}
		g_string_append_len(res, p, (gssize)(hit - p));
		g_string_append(res, subst);
		g_free(id);
		p = end + 1;
	}
	*out = g_string_free(res, FALSE);
	return TRUE;
}

static gboolean expand_delims(SvFileParse *fp, const char *regex, char **out)
{
	GString *res = g_string_new(NULL);
	const char *p = regex;
	while (*p) {
		const char *hit = strstr(p, "\\%[");
		const char *hit2 = strstr(p, "\\%]");
		if (!hit || (hit2 && hit2 < hit))
			hit = hit2;
		if (!hit) {
			g_string_append(res, p);
			break;
		}
		gsize slashes = 0;
		const char *q = hit;
		while (q > p && q[-1] == '\\') { slashes++; q--; }
		if (slashes % 2 == 1) {
			g_string_append_len(res, p, (gssize)(hit - p) + 3);
			p = hit + 3;
			continue;
		}
		g_string_append_len(res, p, (gssize)(hit - p));
		g_string_append(res, hit[2] == '[' ? fp->opening_delimiter : fp->closing_delimiter);
		p = hit + 3;
	}
	*out = g_string_free(res, FALSE);
	return TRUE;
}

static char *expand_regex(SvFileParse *fp, const char *regex, guint flags,
			  gboolean do_expand_vars, gboolean insert_parentheses,
			  char **errmsg)
{
	if (!regex)
		return NULL;
	char *vars = NULL;
	const char *tmp = regex;
	if (do_expand_vars) {
		if (!expand_vars(fp, regex, &vars, errmsg)) {
			return NULL;
		}
		tmp = vars;
	}
	char *delims = NULL;
	expand_delims(fp, tmp, &delims);
	g_free(vars);
	GString *out = g_string_new(NULL);
	if (insert_parentheses)
		g_string_append(out, "(?:");
	g_string_append(out, "(?");
	if (flags & SV_REGEX_CASELESS) g_string_append_c(out, 'i');
	if (flags & SV_REGEX_EXTENDED) g_string_append_c(out, 'x');
	if (flags & SV_REGEX_DUPNAMES) g_string_append_c(out, 'J');
	if ((flags & (SV_REGEX_CASELESS | SV_REGEX_EXTENDED)) !=
	    (SV_REGEX_CASELESS | SV_REGEX_EXTENDED)) {
		g_string_append_c(out, '-');
		if (!(flags & SV_REGEX_CASELESS)) g_string_append_c(out, 'i');
		if (!(flags & SV_REGEX_EXTENDED)) g_string_append_c(out, 'x');
	}
	g_string_append_c(out, ')');
	g_string_append(out, delims);
	if (insert_parentheses) {
		if (flags & SV_REGEX_EXTENDED)
			g_string_append_c(out, '\n');
		g_string_append_c(out, ')');
	}
	g_free(delims);
	return g_string_free(out, FALSE);
}

static GSList *parse_classes(SvXmlNode *node)
{
	GSList *list = NULL;
	const char *cls = sv_xml_attr(node, "class");
	const char *dis = sv_xml_attr(node, "class-disabled");
	if (cls) {
		char **parts = g_strsplit(cls, " ", -1);
		for (char **p = parts; *p; p++) {
			if (**p)
				list = g_slist_append(list, context_class_new(*p, TRUE));
		}
		g_strfreev(parts);
	}
	if (dis) {
		char **parts = g_strsplit(dis, " ", -1);
		for (char **p = parts; *p; p++) {
			if (**p)
				list = g_slist_append(list, context_class_new(*p, FALSE));
		}
		g_strfreev(parts);
	}
	return list;
}

static guint get_context_flags(SvXmlNode *node)
{
	guint flags = SV_CONTEXT_EXTEND_PARENT;
	const char *names[] = { "extend-parent", "end-parent", "end-at-line-end",
				"first-line-only", "once-only", "style-inside" };
	guint values[] = { SV_CONTEXT_EXTEND_PARENT, SV_CONTEXT_END_PARENT,
			   SV_CONTEXT_END_AT_LINE_END, SV_CONTEXT_FIRST_LINE_ONLY,
			   SV_CONTEXT_ONCE_ONLY, SV_CONTEXT_STYLE_INSIDE };
	for (guint i = 0; i < G_N_ELEMENTS(names); i++) {
		const char *v = sv_xml_attr(node, names[i]);
		if (v) {
			if (str_to_bool(v)) flags |= values[i];
			else flags &= ~values[i];
		}
	}
	return flags;
}

static gboolean define_context(SvShared *shared, const char *id, const char *parent_id,
			       const char *match, const char *start, const char *end,
			       const char *style, GSList *classes, guint flags)
{
	SvContextData *data = shared->ctx_data;
	if (data_lookup(data, id)) {
		g_warning("duplicated context id '%s'", id);
		return FALSE;
	}
	SvContextDefinition *parent = parent_id ?
		g_hash_table_lookup(data->definitions, parent_id) : NULL;
	if (parent_id && !parent) {
		g_warning("invalid parent context '%s' for '%s'", parent_id, id);
		return FALSE;
	}
	SvContextDefinition *def = g_new0(SvContextDefinition, 1);
	def->ref_count = 1;
	def->id = g_strdup(id);
	def->flags = flags;
	def->default_style = g_strdup(style);
	def->classes = classes;
	if (match != NULL) {
		def->type = SV_CONTEXT_TYPE_SIMPLE;
		def->match = sv_regex_new(match, 0, TRUE, NULL);
		if (!def->match) {
			g_warning("failed to compile match regex in context '%s'", id);
			definition_free(def);
			return FALSE;
		}
	} else {
		def->type = SV_CONTEXT_TYPE_CONTAINER;
		if (start != NULL) {
			def->start = sv_regex_new(start, 0, TRUE, NULL);
			if (!def->start) {
				g_warning("failed to compile start regex in context '%s'", id);
				definition_free(def);
				return FALSE;
			}
		}
		if (end != NULL) {
			def->end = sv_regex_new(end, 0, FALSE, NULL);
			/* end may be unresolved due to @start; compile enough */
			if (!def->end) {
				g_warning("failed to compile end regex in context '%s'", id);
				definition_free(def);
				return FALSE;
			}
		}
	}
	data_insert(data, id, def);
	if (parent) {
		SvDefinitionChild *ch = g_new0(SvDefinitionChild, 1);
		ch->u.id = NULL;
		ch->u.def = def;
		ch->resolved = TRUE;
		ch->style = NULL;
		parent->children = g_slist_append(parent->children, ch);
	}
	definition_free(def); /* hash owns */
	return TRUE;
}

static gboolean add_ref(SvFileParse *fp, const char *parent_id, const char *ref,
			SvContextRefOptions options, const char *style, gboolean all)
{
	SvShared *shared = fp->shared;
	SvContextData *data = shared->ctx_data;
	SvContextDefinition *parent = g_hash_table_lookup(data->definitions, parent_id);
	if (!parent)
		return FALSE;
	char *ref_id;
	char *lang_id = NULL;
	const char *colon = strchr(ref, ':');
	if (colon && strcmp(colon + 1, "*") != 0) {
		lang_id = g_strndup(ref, (gsize)(colon - ref));
		if (!g_hash_table_contains(shared->loaded_lang_ids, lang_id)) {
			GtkSourceLanguageManager *lm = shared->language->manager;
			GtkSourceLanguage *imported = lm ? gtk_source_language_manager_get_language(lm, lang_id) : NULL;
			if (imported)
				parse_file(shared, imported->filename);
		}
		ref_id = g_strdup(ref);
	} else {
		if (id_is_decorated(ref))
			ref_id = g_strdup(ref);
		else
			ref_id = decorate_id(fp->current_lang_id, ref);
	}
	if (g_str_has_suffix(ref_id, ":*")) {
		all = TRUE;
		ref_id[strlen(ref_id) - 2] = '\0';
	}
	SvDefinitionChild *ch = g_new0(SvDefinitionChild, 1);
	if (options & SV_CONTEXT_REF_ORIGINAL)
		ch->u.id = g_strdup_printf("@%s", ref_id);
	else
		ch->u.id = g_strdup(ref_id);
	ch->resolved = FALSE;
	ch->is_ref_all = all;
	ch->style = g_strdup(style);
	ch->override_style = (options & (SV_CONTEXT_IGNORE_STYLE | SV_CONTEXT_OVERRIDE_STYLE)) != 0;
	ch->override_style_deep = ch->override_style && style == NULL;
	parent->children = g_slist_append(parent->children, ch);
	g_free(ref_id);
	g_free(lang_id);
	return TRUE;
}

static gboolean add_subpattern(SvShared *shared, const char *parent_id, const char *name,
			       const char *where, const char *style, GSList *classes)
{
	SvContextData *data = shared->ctx_data;
	SvContextDefinition *parent = g_hash_table_lookup(data->definitions, parent_id);
	if (!parent)
		return FALSE;
	SvSubPatternWhere w = SV_SUBPATTERN_DEFAULT;
	if (!where || !*where || strcmp(where, "default") == 0)
		w = SV_SUBPATTERN_DEFAULT;
	else if (strcmp(where, "start") == 0)
		w = SV_SUBPATTERN_START;
	else if (strcmp(where, "end") == 0)
		w = SV_SUBPATTERN_END;
	else
		return FALSE;
	if (parent->type == SV_CONTEXT_TYPE_SIMPLE && w != SV_SUBPATTERN_DEFAULT)
		return FALSE;
	if (parent->type == SV_CONTEXT_TYPE_CONTAINER && w == SV_SUBPATTERN_DEFAULT)
		return FALSE;
	SvSubPatternDef *sp = g_new0(SvSubPatternDef, 1);
	sp->style = g_strdup(style);
	sp->where = w;
	sp->classes = classes;
	char *endp = NULL;
	long num = strtol(name, &endp, 10);
	if (endp && *endp == '\0' && name[0] != '\0') {
		sp->is_named = FALSE;
		sp->num = (int)num;
	} else {
		sp->is_named = TRUE;
		sp->name = g_strdup(name);
	}
	sp->index = g_slist_length(parent->sub_patterns);
	parent->sub_patterns = g_slist_append(parent->sub_patterns, sp);
	return TRUE;
}

static char *generate_new_id(SvFileParse *fp)
{
	char *id = g_strdup_printf("unnamed-%u", fp->id_cookie++);
	return id;
}

static void process_context_node(SvFileParse *fp, SvXmlNode *node)
{
	SvShared *shared = fp->shared;
	const char *ref = sv_xml_attr(node, "ref");
	const char *sub_pattern = sv_xml_attr(node, "sub-pattern");
	const char *ignore_style_s = sv_xml_attr(node, "ignore-style");
	const char *style_ref = sv_xml_attr(node, "style-ref");
	char *style = NULL;
	if (style_ref) {
		if (id_is_decorated(style_ref))
			style = g_strdup(style_ref);
		else
			style = decorate_id(fp->current_lang_id, style_ref);
	}
	GSList *classes = parse_classes(node);
	const char *parent_id = fp->curr_parents->len ?
		g_ptr_array_index(fp->curr_parents, fp->curr_parents->len - 1) : NULL;

	if (sub_pattern != NULL && ref == NULL) {
		char *idraw = NULL;
		if (sv_xml_attr(node, "id"))
			idraw = g_strdup(sv_xml_attr(node, "id"));
		else
			idraw = generate_new_id(fp);
		char *id = id_is_decorated(idraw) ? g_strdup(idraw) :
			decorate_id(fp->current_lang_id, idraw);
		g_free(idraw);
		if (parent_id)
			add_subpattern(shared, parent_id, sub_pattern, sv_xml_attr(node, "where"),
				       style, classes);
		else
			g_slist_free_full(classes, context_class_free);
		g_free(id);
		g_free(style);
		return;
	}
	if (ref != NULL) {
		gboolean ignore_style = ignore_style_s && str_to_bool(ignore_style_s);
		SvContextRefOptions opts = 0;
		if (ignore_style)
			opts |= SV_CONTEXT_IGNORE_STYLE;
		if (style && !ignore_style)
			opts |= SV_CONTEXT_OVERRIDE_STYLE;
		const char *orig = sv_xml_attr(node, "original");
		if (orig && str_to_bool(orig))
			opts |= SV_CONTEXT_REF_ORIGINAL;
		if (parent_id) {
			char *style_use = ignore_style ? NULL : style;
			add_ref(fp, parent_id, ref, opts, style_use, FALSE);
		}
		g_slist_free_full(classes, context_class_free);
		g_free(style);
		return;
	}
	char *idraw = NULL;
	if (sv_xml_attr(node, "id"))
		idraw = g_strdup(sv_xml_attr(node, "id"));
	else
		idraw = generate_new_id(fp);
	char *id = id_is_decorated(idraw) ? g_strdup(idraw) :
		decorate_id(fp->current_lang_id, idraw);
	g_free(idraw);

	gboolean has_children = node->children && node->children->len > 0;
	char *node_text = sv_xml_text(node);
	gboolean has_text = node_text && *node_text;
	g_free(node_text);
	if (!has_children && !has_text) {
		/* Empty element: placeholder context that never matches, except the
		 * main root context which must remain a container. */
		char *root_id = g_strdup_printf("%s:%s", fp->current_lang_id, fp->current_lang_id);
		const char *match = strcmp(id, root_id) == 0 ? NULL : "$^";
		if (!define_context(shared, id, parent_id, match, NULL, NULL, NULL, NULL, 0))
			g_slist_free_full(classes, context_class_free);
		else if (match == NULL && !parent_id) {
			/* root placeholder inserted */
		}
		g_free(root_id);
		g_free(id);
		g_free(style);
		return;
	}

	char *match = NULL, *start = NULL, *end = NULL;
	char *prefix = NULL, *suffix = NULL;
	GString *all_items = NULL;
	guint match_flags = 0, start_flags = 0, end_flags = 0;
	gboolean has_match_node = FALSE;
	for (guint i = 0; i < node->children->len; i++) {
		SvXmlNode *child = g_ptr_array_index(node->children, i);
		const char *cn = child->name;
		if (!cn) continue;
		if (strcmp(cn, "match") == 0) {
			char *txt = sv_xml_text(child);
			if (txt && *txt) {
				g_free(match);
				match = txt;
				match_flags = regex_flags_from_node(child, fp->regex_flags);
				has_match_node = TRUE;
			} else {
				g_free(txt);
			}
		} else if (strcmp(cn, "start") == 0) {
			g_free(start);
			start = sv_xml_text(child);
			start_flags = regex_flags_from_node(child, fp->regex_flags);
		} else if (strcmp(cn, "end") == 0) {
			g_free(end);
			end = sv_xml_text(child);
			end_flags = regex_flags_from_node(child, fp->regex_flags);
		} else if (strcmp(cn, "prefix") == 0) {
			g_free(prefix);
			prefix = sv_xml_text(child);
		} else if (strcmp(cn, "suffix") == 0) {
			g_free(suffix);
			suffix = sv_xml_text(child);
		} else if (strcmp(cn, "keyword") == 0) {
			char *kw = sv_xml_text(child);
			if (kw) {
				if (!all_items) {
					all_items = g_string_new(NULL);
					g_string_append(all_items, prefix ? prefix : fp->opening_delimiter);
					g_string_append_c(all_items, '(');
					g_string_append(all_items, kw);
				} else {
					g_string_append_c(all_items, '|');
					g_string_append(all_items, kw);
				}
				g_free(kw);
			}
		}
	}
	if (all_items) {
		g_string_append_c(all_items, ')');
		g_string_append(all_items, suffix ? suffix : fp->closing_delimiter);
		g_free(match);
		match = g_string_free(all_items, FALSE);
		match_flags = fp->regex_flags;
		has_match_node = TRUE;
	} else if (has_match_node) {
		/* keep match */
	}
	if (has_match_node && !match)
		match = g_strdup("");

	char *errmsg = NULL;
	char *ematch = match ? expand_regex(fp, match, match_flags, TRUE, FALSE, &errmsg) : NULL;
	char *estart = start ? expand_regex(fp, start, start_flags, TRUE, FALSE, &errmsg) : NULL;
	char *eend = end ? expand_regex(fp, end, end_flags, TRUE, FALSE, &errmsg) : NULL;
	gboolean ok = (errmsg == NULL);
	if (!ok) {
		g_warning("in language '%s': %s", fp->current_lang_id, errmsg);
		g_free(errmsg);
	}
	if (ok) {
		ok = define_context(shared, id, parent_id, match ? ematch : NULL,
				    start ? estart : NULL, end ? eend : NULL,
				    style, classes, get_context_flags(node));
	} else {
		g_slist_free_full(classes, context_class_free);
	}
	g_free(match); g_free(start); g_free(end);
	g_free(ematch); g_free(estart); g_free(eend);
	g_free(prefix); g_free(suffix);
	g_free(style);

	if (ok && parent_id == NULL) {
		/* top-level context is not attached to a parent */
	}
	if (ok && (has_children || has_text)) {
		g_ptr_array_add(fp->curr_parents, g_strdup(id));
		for (guint i = 0; i < node->children->len; i++) {
			SvXmlNode *child = g_ptr_array_index(node->children, i);
			if (!child->name) continue;
			if (strcmp(child->name, "context") == 0)
				process_context_node(fp, child);
			else if (strcmp(child->name, "include") == 0)
				process_children(fp, child);
			else if (strcmp(child->name, "define-regex") == 0)
				process_define_regex(fp, child);
			else if (strcmp(child->name, "default-regex-options") == 0)
				process_default_options(fp, child);
			else if (strcmp(child->name, "replace") == 0)
				process_replace(fp, child);
		}
		g_free(g_ptr_array_index(fp->curr_parents, fp->curr_parents->len - 1));
		g_ptr_array_set_size(fp->curr_parents, fp->curr_parents->len - 1);
	}
	g_free(id);
}


static void process_define_regex(SvFileParse *fp, SvXmlNode *node)
{
	SvShared *shared = fp->shared;
	const char *rawid = sv_xml_attr(node, "id");
	if (!rawid)
		return;
	char *id = id_is_decorated(rawid) ? g_strdup(rawid) :
		decorate_id(fp->current_lang_id, rawid);
	guint flags = regex_flags_from_node(node, fp->regex_flags);
	char *regex = sv_xml_text(node);
	char *errmsg = NULL;
	char *expanded = expand_regex(fp, regex, flags, TRUE, TRUE, &errmsg);
	g_free(regex);
	if (!expanded) {
		if (errmsg) {
			g_warning("in language '%s': %s", fp->current_lang_id, errmsg);
			g_free(errmsg);
		}
	} else {
		g_hash_table_replace(shared->defined_regexes, id, expanded);
		id = NULL;
	}
	g_free(id);
}

static void process_default_options(SvFileParse *fp, SvXmlNode *node)
{
	fp->regex_flags = 0;
	for (guint i = 0; node->attr_names && node->attr_names[i]; i++)
		fp->regex_flags = update_regex_flags(fp->regex_flags, node->attr_names[i],
						     node->attr_values[i]);
}

static void process_replace(SvFileParse *fp, SvXmlNode *node)
{
	const char *id = sv_xml_attr(node, "id");
	const char *ref = sv_xml_attr(node, "ref");
	if (!id || !ref)
		return;
	SvReplacement *r = g_new0(SvReplacement, 1);
	r->id = g_strdup(id);
	r->ref = id_is_decorated(ref) ? g_strdup(ref) : decorate_id(fp->current_lang_id, ref);
	g_ptr_array_add(fp->shared->replacements, r);
}

static void process_style(SvFileParse *fp, SvXmlNode *node)
{
	SvShared *shared = fp->shared;
	const char *rawid = sv_xml_attr(node, "id");
	if (!rawid)
		return;
	char *id = id_is_decorated(rawid) ? g_strdup(rawid) :
		decorate_id(fp->current_lang_id, rawid);
	const char *name = sv_xml_attr(node, "_name");
	if (!name) name = sv_xml_attr(node, "name");
	const char *map_to = sv_xml_attr(node, "map-to");
	char *mapped = NULL;
	if (map_to) {
		if (id_is_decorated(map_to))
			mapped = g_strdup(map_to);
		else
			mapped = decorate_id(fp->current_lang_id, map_to);
		const char *colon = strchr(mapped, ':');
		if (colon) {
			char *lang_id = g_strndup(mapped, (gsize)(colon - mapped));
			if (strcmp(lang_id, fp->current_lang_id) != 0 &&
			    !g_hash_table_contains(shared->loaded_lang_ids, lang_id)) {
				GtkSourceLanguageManager *lm = shared->language->manager;
				GtkSourceLanguage *imported = lm ? gtk_source_language_manager_get_language(lm, lang_id) : NULL;
				if (imported)
					parse_file(shared, imported->filename);
			}
			g_free(lang_id);
		}
	}
	gsize idlen = strlen(shared->language->id);
	gboolean own = strncmp(id, shared->language->id, idlen) == 0 && id[idlen] == ':';
	SvStyleInfo *info = sv_style_info_new(own ? name : NULL, mapped);
	g_hash_table_replace(shared->styles_mapping, id, info);
	g_free(mapped);
}

static void process_styles(SvFileParse *fp, SvXmlNode *node)
{
	for (guint i = 0; i < node->children->len; i++) {
		SvXmlNode *child = g_ptr_array_index(node->children, i);
		if (child->name && strcmp(child->name, "style") == 0)
			process_style(fp, child);
	}
}

static void process_children(SvFileParse *fp, SvXmlNode *node)
{
	if (!node || !node->children) return;
	for (guint i = 0; i < node->children->len; i++) {
		SvXmlNode *child = g_ptr_array_index(node->children, i);
		const char *cn = child->name;
		if (!cn) continue;
		if (strcmp(cn, "context") == 0)
			process_context_node(fp, child);
		else if (strcmp(cn, "include") == 0 || strcmp(cn, "definitions") == 0)
			process_children(fp, child);
		else if (strcmp(cn, "define-regex") == 0)
			process_define_regex(fp, child);
		else if (strcmp(cn, "default-regex-options") == 0)
			process_default_options(fp, child);
		else if (strcmp(cn, "replace") == 0)
			process_replace(fp, child);
		else if (strcmp(cn, "keyword-char-class") == 0) {
			char *txt = sv_xml_text(child);
			if (txt) {
				g_strstrip(txt);
				g_free(fp->opening_delimiter);
				g_free(fp->closing_delimiter);
				fp->opening_delimiter = g_strdup_printf("(?<!%s)(?=%s)", txt, txt);
				fp->closing_delimiter = g_strdup_printf("(?<=%s)(?!%s)", txt, txt);
				g_free(txt);
			}
		}
	}
}

static gboolean parse_file(SvShared *shared, const char *filename)
{
	if (!filename)
		return FALSE;
	GError *err = NULL;
	SvXmlNode *root = sv_xml_parse_file(filename, &err);
	if (!root) {
		if (err) {
			g_warning("failed to parse '%s': %s", filename, err->message);
			g_clear_error(&err);
		}
		return FALSE;
	}
	if (!root->name || strcmp(root->name, "language") != 0) {
		sv_xml_node_free(root);
		return FALSE;
	}
	const char *version = sv_xml_attr(root, "version");
	if (!version || strcmp(version, "2.0") != 0) {
		sv_xml_node_free(root);
		return FALSE;
	}
	const char *lang_id = sv_xml_attr(root, "id");
	if (!lang_id) {
		sv_xml_node_free(root);
		return FALSE;
	}
	if (g_hash_table_contains(shared->loaded_lang_ids, lang_id)) {
		sv_xml_node_free(root);
		return TRUE;
	}
	g_hash_table_insert(shared->loaded_lang_ids, g_strdup(lang_id), GINT_TO_POINTER(1));

	SvFileParse fp;
	memset(&fp, 0, sizeof(fp));
	fp.shared = shared;
	fp.current_lang_id = g_strdup(lang_id);
	fp.language_decoration = g_strdup_printf("%s:", lang_id);
	fp.curr_parents = g_ptr_array_new();
	fp.opening_delimiter = g_strdup("\\b");
	fp.closing_delimiter = g_strdup("\\b");
	fp.regex_flags = 0;

	for (guint i = 0; i < root->children->len; i++) {
		SvXmlNode *child = g_ptr_array_index(root->children, i);
		const char *cn = child->name;
		if (!cn) continue;
		if (strcmp(cn, "styles") == 0)
			process_styles(&fp, child);
		else if (strcmp(cn, "definitions") == 0)
			process_children(&fp, child);
		else if (strcmp(cn, "context") == 0)
			process_context_node(&fp, child);
		else if (strcmp(cn, "define-regex") == 0)
			process_define_regex(&fp, child);
		else if (strcmp(cn, "default-regex-options") == 0)
			process_default_options(&fp, child);
		else if (strcmp(cn, "replace") == 0)
			process_replace(&fp, child);
		else if (strcmp(cn, "keyword-char-class") == 0) {
			char *txt = sv_xml_text(child);
			if (txt) {
				g_strstrip(txt);
				g_free(fp.opening_delimiter);
				g_free(fp.closing_delimiter);
				fp.opening_delimiter = g_strdup_printf("(?<!%s)(?=%s)", txt, txt);
				fp.closing_delimiter = g_strdup_printf("(?<=%s)(?!%s)", txt, txt);
				g_free(txt);
			}
		}
	}
	g_free(fp.current_lang_id);
	g_free(fp.language_decoration);
	g_ptr_array_free(fp.curr_parents, TRUE);
	g_free(fp.opening_delimiter);
	g_free(fp.closing_delimiter);
	sv_xml_node_free(root);
	return TRUE;
}

static void apply_replacements(SvShared *shared)
{
	for (guint i = 0; i < shared->replacements->len; i++) {
		SvReplacement *r = g_ptr_array_index(shared->replacements, i);
		SvContextDefinition *to_replace = g_hash_table_lookup(shared->ctx_data->definitions, r->id);
		SvContextDefinition *new_def = data_lookup(shared->ctx_data, r->ref);
		if (!to_replace || !new_def) {
			g_warning("replacement '%s' -> '%s' references unknown context", r->id, r->ref);
			continue;
		}
		g_hash_table_replace(shared->ctx_data->definitions, g_strdup(r->id),
				     definition_ref(new_def));
	}
}

static void resolve_children(SvContextDefinition *def, SvContextData *data)
{
	for (GSList *l = def->children; l; l = l->next) {
		SvDefinitionChild *ch = l->data;
		if (ch->resolved)
			continue;
		SvContextDefinition *ref = data_lookup(data, ch->u.id);
		if (!ref) {
			g_warning("invalid context reference '%s' in '%s'", ch->u.id, def->id);
			g_free(ch->u.id);
			ch->u.id = NULL;
			ch->resolved = TRUE;
			ch->u.def = NULL;
			continue;
		}
		g_free(ch->u.id);
		ch->u.def = ref;
		ch->resolved = TRUE;
		if (context_is_pure_container(ref)) {
			if (ch->override_style) {
				ch->is_ref_all = TRUE;
			} else {
				ch->is_ref_all = TRUE;
			}
		}
	}
}

/* ------------------------------------------------------------------ */
/* Language object                                                     */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GtkSourceLanguage, gtk_source_language, G_TYPE_OBJECT)

static void language_get_property(GObject *obj, guint id, GValue *value, GParamSpec *pspec)
{
	GtkSourceLanguage *l = GTK_SOURCE_LANGUAGE(obj);
	(void)pspec;
	switch (id) {
	case 1: g_value_set_string(value, l->id); break;
	case 2: g_value_set_string(value, l->name); break;
	case 3: g_value_set_string(value, l->section); break;
	case 4: g_value_set_boolean(value, l->hidden); break;
	default: break;
	}
}

static void language_dispose(GObject *obj)
{
	GtkSourceLanguage *l = GTK_SOURCE_LANGUAGE(obj);
	if (l->manager) {
		g_object_remove_weak_pointer(G_OBJECT(l->manager), (gpointer *)&l->manager);
		l->manager = NULL;
	}
	G_OBJECT_CLASS(gtk_source_language_parent_class)->dispose(obj);
}

static void language_finalize(GObject *obj)
{
	GtkSourceLanguage *l = GTK_SOURCE_LANGUAGE(obj);
	if (l->ctx_data)
		sv_context_data_unref(l->ctx_data);
	g_free(l->filename);
	g_free(l->id);
	g_free(l->name);
	g_free(l->section);
	if (l->properties) g_hash_table_destroy(l->properties);
	if (l->styles) g_hash_table_destroy(l->styles);
	if (l->style_aliases) g_hash_table_destroy(l->style_aliases);
	G_OBJECT_CLASS(gtk_source_language_parent_class)->finalize(obj);
}

static void gtk_source_language_class_init(GtkSourceLanguageClass *klass)
{
	G_OBJECT_CLASS(klass)->get_property = language_get_property;
	G_OBJECT_CLASS(klass)->dispose = language_dispose;
	G_OBJECT_CLASS(klass)->finalize = language_finalize;
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	g_object_class_install_property(oc, 1, g_param_spec_string("id", "Id", "Language id", NULL, G_PARAM_READABLE));
	g_object_class_install_property(oc, 2, g_param_spec_string("name", "Name", "Language name", NULL, G_PARAM_READABLE));
	g_object_class_install_property(oc, 3, g_param_spec_string("section", "Section", "Language section", NULL, G_PARAM_READABLE));
	g_object_class_install_property(oc, 4, g_param_spec_boolean("hidden", "Hidden", "Hidden", FALSE, G_PARAM_READABLE));
}

static void gtk_source_language_init(GtkSourceLanguage *l)
{
	l->properties = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	l->styles = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, sv_style_info_free);
	l->style_aliases = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
}

static GtkSourceLanguage *language_new_from_file(const char *filename,
						 GtkSourceLanguageManager *lm)
{
	GError *err = NULL;
	SvXmlNode *root = sv_xml_parse_file(filename, &err);
	if (!root) {
		if (err) g_clear_error(&err);
		return NULL;
	}
	if (!root->name || strcmp(root->name, "language") != 0) {
		sv_xml_node_free(root);
		return NULL;
	}
	const char *version = sv_xml_attr(root, "version");
	if (!version || strcmp(version, "2.0") != 0) {
		sv_xml_node_free(root);
		return NULL;
	}
	const char *rawid = sv_xml_attr(root, "id");
	const char *name = sv_xml_attr(root, "_name");
	if (!name) name = sv_xml_attr(root, "name");
	if (!name) {
		sv_xml_node_free(root);
		return NULL;
	}
	GtkSourceLanguage *l = g_object_new(GTK_SOURCE_TYPE_LANGUAGE, NULL);
	l->filename = g_strdup(filename);
	l->id = g_ascii_strdown(rawid ? rawid : name, -1);
	l->name = g_strdup(name);
	const char *section = sv_xml_attr(root, "_section");
	if (!section) section = sv_xml_attr(root, "section");
	l->section = g_strdup(section ? section : "Others");
	const char *hidden = sv_xml_attr(root, "hidden");
	l->hidden = hidden && str_to_bool(hidden);
	const char *mime = sv_xml_attr(root, "mimetypes");
	const char *globs = sv_xml_attr(root, "globs");
	if (mime) g_hash_table_replace(l->properties, g_strdup("mimetypes"), g_strdup(mime));
	if (globs) g_hash_table_replace(l->properties, g_strdup("globs"), g_strdup(globs));
	for (guint i = 0; i < root->children->len; i++) {
		SvXmlNode *child = g_ptr_array_index(root->children, i);
		if (child->name && strcmp(child->name, "metadata") == 0) {
			for (guint j = 0; j < child->children->len; j++) {
				SvXmlNode *p = g_ptr_array_index(child->children, j);
				if (p->name && strcmp(p->name, "property") == 0) {
					const char *pn = sv_xml_attr(p, "name");
					char *pv = sv_xml_text(p);
					if (pn && pv)
						g_hash_table_replace(l->properties, g_strdup(pn),
								     g_strdup(g_strstrip(pv)));
					g_free(pv);
				}
			}
		}
	}
	sv_xml_node_free(root);
	if (lm) {
		l->manager = lm;
		g_object_add_weak_pointer(G_OBJECT(lm), (gpointer *)&l->manager);
	}
	return l;
}

SvContextData *sv_language_get_context_data(GtkSourceLanguage *lang)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(lang), NULL);
	if (lang->ctx_parsed) {
		if (lang->ctx_parse_failed || !lang->ctx_data)
			return NULL;
		return sv_context_data_ref(lang->ctx_data);
	}
	lang->ctx_parsed = TRUE;
	SvContextData *data = g_new0(SvContextData, 1);
	data->ref_count = 1;
	data->lang = lang;
	data->definitions = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, definition_free);
	data->originals = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, definition_free);

	SvShared shared;
	memset(&shared, 0, sizeof(shared));
	shared.language = lang;
	shared.ctx_data = data;
	shared.defined_regexes = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	shared.styles_mapping = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, sv_style_info_free);
	shared.loaded_lang_ids = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	shared.replacements = g_ptr_array_new_with_free_func(replacement_free);

	parse_file(&shared, lang->filename);
	apply_replacements(&shared);

	GHashTableIter it;
	gpointer key, val;
	g_hash_table_iter_init(&it, data->definitions);
	while (g_hash_table_iter_next(&it, &key, &val))
		resolve_children(val, data);
	g_hash_table_iter_init(&it, data->originals);
	while (g_hash_table_iter_next(&it, &key, &val))
		resolve_children(val, data);

	g_hash_table_remove_all(lang->styles);
	g_hash_table_iter_init(&it, shared.styles_mapping);
	while (g_hash_table_iter_next(&it, &key, &val)) {
		SvStyleInfo *info = val;
		g_hash_table_iter_steal(&it);
		g_hash_table_replace(lang->styles, key, info);
	}

	char *root_id = g_strdup_printf("%s:%s", lang->id, lang->id);
	SvContextDefinition *root = g_hash_table_lookup(data->definitions, root_id);
	g_free(root_id);
	gboolean ok = root && root->type == SV_CONTEXT_TYPE_CONTAINER;
	if (!ok)
		g_warning("language '%s': missing or invalid main context", lang->id);

	g_hash_table_destroy(shared.defined_regexes);
	g_hash_table_destroy(shared.styles_mapping);
	g_hash_table_destroy(shared.loaded_lang_ids);
	g_ptr_array_free(shared.replacements, TRUE);

	if (ok) {
		lang->ctx_data = data;
		return sv_context_data_ref(data);
	}
	lang->ctx_parse_failed = TRUE;
	sv_context_data_unref(data);
	return NULL;
}

const char *gtk_source_language_get_id(GtkSourceLanguage *l)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	return l->id;
}
const char *gtk_source_language_get_name(GtkSourceLanguage *l)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	return l->name;
}
const char *gtk_source_language_get_section(GtkSourceLanguage *l)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	return l->section;
}
gboolean gtk_source_language_get_hidden(GtkSourceLanguage *l)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), FALSE);
	return l->hidden;
}
const char *gtk_source_language_get_metadata(GtkSourceLanguage *l, const char *name)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	if (!name) return NULL;
	return g_hash_table_lookup(l->properties, name);
}
char **gtk_source_language_get_mime_types(GtkSourceLanguage *l)
{
	const char *m = gtk_source_language_get_metadata(l, "mimetypes");
	return m ? g_strsplit(m, ";", 0) : NULL;
}
char **gtk_source_language_get_globs(GtkSourceLanguage *l)
{
	const char *g = gtk_source_language_get_metadata(l, "globs");
	return g ? g_strsplit(g, ";", 0) : NULL;
}
char **gtk_source_language_get_style_ids(GtkSourceLanguage *l)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	SvContextData *data = sv_language_get_context_data(l);
	if (data) sv_context_data_unref(data);
	GPtrArray *arr = g_ptr_array_new();
	char *prefix = g_strdup_printf("%s:", l->id);
	GHashTableIter it;
	gpointer k, v;
	g_hash_table_iter_init(&it, l->styles);
	while (g_hash_table_iter_next(&it, &k, &v)) {
		if (g_str_has_prefix((const char *)k, prefix))
			g_ptr_array_add(arr, g_strdup((const char *)k));
	}
	g_free(prefix);
	if (arr->len == 0) {
		g_ptr_array_free(arr, TRUE);
		return NULL;
	}
	g_ptr_array_add(arr, NULL);
	return (char **)g_ptr_array_free(arr, FALSE);
}
static SvStyleInfo *get_style_info(GtkSourceLanguage *l, const char *style_id)
{
	SvContextData *data = sv_language_get_context_data(l);
	if (data) sv_context_data_unref(data);
	SvStyleInfo *info = g_hash_table_lookup(l->styles, style_id);
	if (!info) {
		const char *alias = g_hash_table_lookup(l->style_aliases, style_id);
		if (alias) info = g_hash_table_lookup(l->styles, alias);
	}
	return info;
}
const char *gtk_source_language_get_style_name(GtkSourceLanguage *l, const char *style_id)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	g_return_val_if_fail(style_id != NULL, NULL);
	SvStyleInfo *i = get_style_info(l, style_id);
	return i ? i->name : NULL;
}
const char *gtk_source_language_get_style_fallback(GtkSourceLanguage *l, const char *style_id)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE(l), NULL);
	g_return_val_if_fail(style_id != NULL, NULL);
	SvStyleInfo *i = get_style_info(l, style_id);
	return i ? i->map_to : NULL;
}

/* ------------------------------------------------------------------ */
/* Language manager                                                    */
/* ------------------------------------------------------------------ */

struct _GtkSourceLanguageManager {
	GObject parent_instance;
	GHashTable *languages;
	char **ids;
	char **search_path;
};

G_DEFINE_TYPE(GtkSourceLanguageManager, gtk_source_language_manager, G_TYPE_OBJECT)
static GtkSourceLanguageManager *default_lm;

static void lm_finalize(GObject *obj)
{
	GtkSourceLanguageManager *m = GTK_SOURCE_LANGUAGE_MANAGER(obj);
	if (m->languages) g_hash_table_destroy(m->languages);
	g_strfreev(m->ids);
	g_strfreev(m->search_path);
	G_OBJECT_CLASS(gtk_source_language_manager_parent_class)->finalize(obj);
}
static void lm_get_property(GObject *obj, guint id, GValue *value, GParamSpec *pspec)
{
	GtkSourceLanguageManager *m = GTK_SOURCE_LANGUAGE_MANAGER(obj);
	(void)pspec;
	if (id == 1) g_value_set_boxed(value, gtk_source_language_manager_get_search_path(m));
	else if (id == 2) g_value_set_boxed(value, gtk_source_language_manager_get_language_ids(m));
}
static void lm_set_property(GObject *obj, guint id, const GValue *value, GParamSpec *pspec)
{
	GtkSourceLanguageManager *m = GTK_SOURCE_LANGUAGE_MANAGER(obj);
	(void)pspec;
	if (id == 1) gtk_source_language_manager_set_search_path(m, g_value_get_boxed(value));
}
static void gtk_source_language_manager_class_init(GtkSourceLanguageManagerClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = lm_finalize;
	oc->get_property = lm_get_property;
	oc->set_property = lm_set_property;
	g_object_class_install_property(oc, 1, g_param_spec_boxed("search-path", "Search path", "Search path", G_TYPE_STRV, G_PARAM_READWRITE));
	g_object_class_install_property(oc, 2, g_param_spec_boxed("language-ids", "Language ids", "Language ids", G_TYPE_STRV, G_PARAM_READABLE));
}
static void gtk_source_language_manager_init(GtkSourceLanguageManager *m)
{
	m->languages = NULL;
	m->ids = NULL;
	m->search_path = NULL;
}

static char **lm_default_dirs(void)
{
	GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
	g_ptr_array_add(out, g_build_filename(g_get_user_data_dir(), "gtksourceview-5", "language-specs", NULL));
	g_ptr_array_add(out, g_build_filename(g_get_user_data_dir(), "gtksourceview-4", "language-specs", NULL));
	const char *const *sys = g_get_system_data_dirs();
	const char *subdirs[2] = { "gtksourceview-5/language-specs", "gtksourceview-4/language-specs" };
	for (guint i = 0; sys && sys[i]; i++) {
		for (guint s = 0; s < 2; s++) {
			char *p = g_build_filename(sys[i], subdirs[s], NULL);
			gboolean dup = FALSE;
			for (guint j = 0; j < out->len; j++)
				if (strcmp(p, g_ptr_array_index(out, j)) == 0) { dup = TRUE; break; }
			if (!dup) g_ptr_array_add(out, p); else g_free(p);
		}
	}
	const char *fixed[] = { "/usr/share/gtksourceview-5/language-specs",
				"/usr/share/gtksourceview-4/language-specs", NULL };
	for (guint s = 0; fixed[s]; s++) {
		gboolean dup = FALSE;
		for (guint j = 0; j < out->len; j++)
			if (strcmp(fixed[s], g_ptr_array_index(out, j)) == 0) { dup = TRUE; break; }
		if (!dup) g_ptr_array_add(out, g_strdup(fixed[s]));
	}
	const char *env = g_getenv("DTK_SOURCEVIEW_LANGUAGE_PATH");
	if (env) {
		char **parts = g_strsplit(env, ":", -1);
		for (char **p = parts; *p; p++) if (**p) g_ptr_array_add(out, g_strdup(*p));
		g_strfreev(parts);
	}
	g_ptr_array_add(out, NULL);
	return (char **)g_ptr_array_free(out, FALSE);
}

static int lm_compare(const void *a, const void *b, gpointer data)
{
	const char *ia = *(const char * const *)a;
	const char *ib = *(const char * const *)b;
	GHashTable *h = data;
	GtkSourceLanguage *la = g_hash_table_lookup(h, ia);
	GtkSourceLanguage *lb = g_hash_table_lookup(h, ib);
	const char *na = la && la->name ? la->name : ia;
	const char *nb = lb && lb->name ? lb->name : ib;
	return strcmp(na, nb);
}

static void lm_ensure(GtkSourceLanguageManager *m)
{
	if (m->languages)
		return;
	m->languages = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
	if (!m->search_path)
		m->search_path = lm_default_dirs();
	GPtrArray *ids = g_ptr_array_new_with_free_func(g_free);
	for (guint i = 0; m->search_path && m->search_path[i]; i++) {
		const char *path = m->search_path[i];
		if (!path) continue;
		if (g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
			if (g_str_has_suffix(path, ".lang")) {
				GtkSourceLanguage *l = language_new_from_file(path, m);
				if (l && !g_hash_table_contains(m->languages, l->id)) {
					g_ptr_array_add(ids, g_strdup(l->id));
					g_hash_table_insert(m->languages, g_strdup(l->id), l);
				} else if (l) g_object_unref(l);
			}
			continue;
		}
		GDir *dir = g_dir_open(path, 0, NULL);
		if (!dir) continue;
		const char *name;
		while ((name = g_dir_read_name(dir))) {
			if (!g_str_has_suffix(name, ".lang")) continue;
			char *full = g_build_filename(path, name, NULL);
			if (g_file_test(full, G_FILE_TEST_IS_REGULAR)) {
				GtkSourceLanguage *l = language_new_from_file(full, m);
				if (l && !g_hash_table_contains(m->languages, l->id)) {
					g_ptr_array_add(ids, g_strdup(l->id));
					g_hash_table_insert(m->languages, g_strdup(l->id), l);
				} else if (l) g_object_unref(l);
			}
			g_free(full);
		}
		g_dir_close(dir);
	}
	g_ptr_array_sort_with_data(ids, lm_compare, m->languages);
	g_ptr_array_add(ids, NULL);
	m->ids = (char **)g_ptr_array_free(ids, FALSE);
}

GtkSourceLanguageManager *gtk_source_language_manager_new(void)
{
	return g_object_new(GTK_SOURCE_TYPE_LANGUAGE_MANAGER, NULL);
}
GtkSourceLanguageManager *gtk_source_language_manager_get_default(void)
{
	if (!default_lm) {
		default_lm = gtk_source_language_manager_new();
		g_object_add_weak_pointer(G_OBJECT(default_lm), (gpointer *)&default_lm);
	}
	return default_lm;
}

void gtk_source_language_manager_set_search_path(GtkSourceLanguageManager *m,
						 const char *const *dirs)
{
	g_return_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m));
	if (m->languages) {
		g_hash_table_destroy(m->languages);
		m->languages = NULL;
	}
	g_strfreev(m->ids);
	m->ids = NULL;
	g_strfreev(m->search_path);
	m->search_path = dirs ? g_strdupv((char **)dirs) : NULL;
}
void gtk_source_language_manager_append_search_path(GtkSourceLanguageManager *m, const char *path)
{
	g_return_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m));
	g_return_if_fail(path != NULL);
	if (!m->search_path) m->search_path = lm_default_dirs();
	guint len = g_strv_length(m->search_path);
	m->search_path = g_renew(char *, m->search_path, len + 2);
	m->search_path[len] = g_strdup(path);
	m->search_path[len + 1] = NULL;
}
void gtk_source_language_manager_prepend_search_path(GtkSourceLanguageManager *m, const char *path)
{
	g_return_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m));
	g_return_if_fail(path != NULL);
	if (!m->search_path) m->search_path = lm_default_dirs();
	guint len = g_strv_length(m->search_path);
	char **np = g_new0(char *, len + 2);
	np[0] = g_strdup(path);
	for (guint i = 0; i < len; i++) np[i + 1] = m->search_path[i];
	g_free(m->search_path);
	m->search_path = np;
}
const char *const *gtk_source_language_manager_get_search_path(GtkSourceLanguageManager *m)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m), NULL);
	if (!m->search_path) m->search_path = lm_default_dirs();
	return (const char *const *)m->search_path;
}
const char *const *gtk_source_language_manager_get_language_ids(GtkSourceLanguageManager *m)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m), NULL);
	lm_ensure(m);
	return (const char *const *)m->ids;
}
GtkSourceLanguage *gtk_source_language_manager_get_language(GtkSourceLanguageManager *m, const char *id)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m), NULL);
	g_return_val_if_fail(id != NULL, NULL);
	lm_ensure(m);
	if (!m->languages) return NULL;
	return g_hash_table_lookup(m->languages, id);
}

static gboolean glob_match(const char *pattern, const char *str)
{
	const char *p = pattern, *s = str;
	const char *star = NULL, *ss = NULL;
	while (*s) {
		if (*p == '*') { star = p++; ss = s; continue; }
		if (*p == '?' || *p == *s) { p++; s++; continue; }
		if (star) { p = star + 1; s = ++ss; continue; }
		return FALSE;
	}
	while (*p == '*') p++;
	return *p == '\0';
}

static GtkSourceLanguage *pick_lang_for_filename(GtkSourceLanguageManager *m, const char *filename)
{
	const char *const *ids = gtk_source_language_manager_get_language_ids(m);
	for (guint i = 0; ids && ids[i]; i++) {
		GtkSourceLanguage *l = gtk_source_language_manager_get_language(m, ids[i]);
		char **globs = gtk_source_language_get_globs(l);
		for (guint j = 0; globs && globs[j]; j++) {
			if (glob_match(globs[j], filename)) {
				g_strfreev(globs);
				return l;
			}
		}
		g_strfreev(globs);
	}
	return NULL;
}

static GtkSourceLanguage *pick_lang_for_mime(GtkSourceLanguageManager *m, const char *content_type)
{
	const char *const *ids = gtk_source_language_manager_get_language_ids(m);
	for (guint pass = 0; pass < 2; pass++) {
		for (guint i = 0; ids && ids[i]; i++) {
			GtkSourceLanguage *l = gtk_source_language_manager_get_language(m, ids[i]);
			char **mimes = gtk_source_language_get_mime_types(l);
			for (guint j = 0; mimes && mimes[j]; j++) {
				gboolean match = pass == 0 ? strcmp(mimes[j], content_type) == 0 :
					(g_str_has_prefix(content_type, mimes[j]) ||
					 g_str_has_prefix(mimes[j], content_type));
				if (match) {
					g_strfreev(mimes);
					return l;
				}
			}
			g_strfreev(mimes);
		}
	}
	return NULL;
}

GtkSourceLanguage *gtk_source_language_manager_guess_language(GtkSourceLanguageManager *m,
							      const char *filename,
							      const char *content_type)
{
	g_return_val_if_fail(GTK_SOURCE_IS_LANGUAGE_MANAGER(m), NULL);
	lm_ensure(m);
	GtkSourceLanguage *lang = NULL;
	if (filename && *filename) {
		char *base = g_path_get_basename(filename);
		lang = pick_lang_for_filename(m, filename);
		if (!lang) lang = pick_lang_for_filename(m, base);
		g_free(base);
		if (lang && content_type && *content_type) {
			GtkSourceLanguage *mimelang = pick_lang_for_mime(m, content_type);
			if (mimelang) lang = mimelang;
		}
	}
	if (!lang && content_type && *content_type)
		lang = pick_lang_for_mime(m, content_type);
	return lang;
}

GtkSourceLanguage *gtk_source_language_manager_guess_language_from_content(
	GtkSourceLanguageManager *m, const char *filename, const char *content)
{
	GtkSourceLanguage *lang = NULL;
	if (filename && *filename)
		lang = gtk_source_language_manager_guess_language(m, filename, NULL);
	if (lang || !content || !*content)
		return lang;
	if (strncmp(content, "#!", 2) == 0) {
		const char *line_end = strchr(content, '\n');
		gsize len = line_end ? (gsize)(line_end - content) : strlen(content);
		char *line = g_strndup(content, len);
		if (strstr(line, "python")) {
			lang = gtk_source_language_manager_get_language(m, "python3");
			if (!lang) lang = gtk_source_language_manager_get_language(m, "python");
		} else if (strstr(line, "bash") || strstr(line, "/sh") || strstr(line, "zsh") ||
			   strstr(line, "dash") || strstr(line, "ksh")) {
			lang = gtk_source_language_manager_get_language(m, "sh");
		} else if (strstr(line, "perl")) {
			lang = gtk_source_language_manager_get_language(m, "perl");
		} else if (strstr(line, "ruby")) {
			lang = gtk_source_language_manager_get_language(m, "ruby");
		} else if (strstr(line, "node")) {
			lang = gtk_source_language_manager_get_language(m, "javascript");
		} else if (strstr(line, "awk")) {
			lang = gtk_source_language_manager_get_language(m, "awk");
		}
		g_free(line);
		return lang;
	}
	const char *p = content;
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
	if (g_str_has_prefix(p, "<?xml")) return gtk_source_language_manager_get_language(m, "xml");
	if (g_str_has_prefix(p, "<!DOCTYPE html") || g_str_has_prefix(p, "<html"))
		return gtk_source_language_manager_get_language(m, "html");
	if (g_str_has_prefix(p, "{") || g_str_has_prefix(p, "["))
		return gtk_source_language_manager_get_language(m, "json");
	return NULL;
}
