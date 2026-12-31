/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Compact SVG CSS subset: selector parsing and cascade application.
 *
 * Supports type, universal, #id, .class, [attr] / [attr=value] selectors,
 * compound selectors, descendant and child combinators, comma-separated
 * selector lists, :hover/:active/:focus/:visited pseudo classes, specificity
 * and source order, presentation attributes, inline style attributes, and
 * CSS custom properties with simple var() substitution.
 */
#include "svg-private.h"

#include <string.h>

typedef struct {
	char *tag; /* NULL or "*" for any */
	char *id;
	GPtrArray *classes;
	GPtrArray *attr_names;
	GPtrArray *attr_values; /* NULL if presence only */
	guint pseudo; /* bit 0 hover, 1 active, 2 focus, 3 visited */
	gboolean never_match;
	guint specificity;
} SvgSelPart;

typedef struct {
	GPtrArray *parts; /* SvgSelPart* left-to-right */
	GArray *combinators; /* guint per link i -> i+1: 0 descendant, 1 child */
	guint specificity;
} SvgSelector;

typedef struct {
	char *name;
	char *value;
	gboolean important;
} SvgDecl;

struct _SvgRule {
	GPtrArray *selectors; /* SvgSelector* */
	GPtrArray *decls; /* SvgDecl* */
	guint order;
};

static void sel_part_free(gpointer p)
{
	SvgSelPart *part = p;
	if (!part)
		return;
	g_free(part->tag);
	g_free(part->id);
	if (part->classes)
		g_ptr_array_free(part->classes, TRUE);
	if (part->attr_names)
		g_ptr_array_free(part->attr_names, TRUE);
	if (part->attr_values)
		g_ptr_array_free(part->attr_values, TRUE);
	g_free(part);
}

static void selector_free(gpointer p)
{
	SvgSelector *sel = p;
	if (!sel)
		return;
	if (sel->parts)
		g_ptr_array_free(sel->parts, TRUE);
	if (sel->combinators)
		g_array_free(sel->combinators, TRUE);
	g_free(sel);
}

static void rule_free(gpointer p)
{
	SvgRule *rule = p;
	if (!rule)
		return;
	if (rule->selectors)
		g_ptr_array_free(rule->selectors, TRUE);
	if (rule->decls) {
		for (guint i = 0; i < rule->decls->len; i++) {
			SvgDecl *d = g_ptr_array_index(rule->decls, i);
			g_free(d->name);
			g_free(d->value);
			g_free(d);
		}
		g_ptr_array_free(rule->decls, TRUE);
	}
	g_free(rule);
}

void svg_stylesheet_free(SvgStylesheet *sheet)
{
	if (!sheet)
		return;
	if (sheet->rules)
		g_ptr_array_free(sheet->rules, TRUE);
	g_free(sheet);
}

static char *trim_dup(const char *s, gsize len)
{
	if (!s)
		return g_strdup("");
	while (len > 0 && g_ascii_isspace(*s)) {
		s++;
		len--;
	}
	while (len > 0 && g_ascii_isspace(s[len - 1]))
		len--;
	return g_strndup(s, len);
}

static gboolean is_ident_char(gchar c)
{
	return g_ascii_isalnum(c) || c == '-' || c == '_' || (guchar)c >= 0x80;
}

static void append_decl(GPtrArray *decls, const char *name, const char *value)
{
	char *n = g_ascii_strdown(name, -1);
	char *v = g_strdup(value);
	g_strstrip(n);
	g_strstrip(v);
	if (!*n || !*v) {
		g_free(n);
		g_free(v);
		return;
	}
	SvgDecl *d = g_new0(SvgDecl, 1);
	d->name = n;
	d->value = v;
	if (strstr(v, "!important")) {
		d->important = TRUE;
		char *bang = strstr(d->value, "!important");
		*bang = '\0';
		g_strstrip(d->value);
	}
	g_ptr_array_add(decls, d);
}

static void parse_declarations(const char *start, gsize len, GPtrArray *decls)
{
	const char *p = start, *end = start + len;
	while (p < end) {
		const char *semi = p;
		int paren = 0;
		while (semi < end) {
			if (*semi == '(')
				paren++;
			else if (*semi == ')' && paren > 0)
				paren--;
			else if (*semi == ';' && paren == 0)
				break;
			semi++;
		}
		const char *colon = p;
		paren = 0;
		while (colon < semi) {
			if (*colon == '(')
				paren++;
			else if (*colon == ')' && paren > 0)
				paren--;
			else if (*colon == ':' && paren == 0)
				break;
			colon++;
		}
		if (colon < semi) {
			char *name = trim_dup(p, (gsize)(colon - p));
			char *value = trim_dup(colon + 1, (gsize)(semi - (colon + 1)));
			append_decl(decls, name, value);
			g_free(name);
			g_free(value);
		}
		p = semi < end ? semi + 1 : end;
	}
}

static SvgSelector *parse_selector(const char *text)
{
	SvgSelector *sel = g_new0(SvgSelector, 1);
	sel->parts = g_ptr_array_new_with_free_func(sel_part_free);
	sel->combinators = g_array_new(FALSE, FALSE, sizeof(guint));
	const char *p = text;
	guint pending_comb = 0; /* 0 descendant, 1 child */
	gboolean have_part = FALSE;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		if (*p == '>') {
			if (!have_part) {
				selector_free(sel);
				return NULL;
			}
			pending_comb = 1;
			p++;
			continue;
		}
		if (*p == '+' || *p == '~') {
			selector_free(sel);
			return NULL;
		}
		SvgSelPart *part = g_new0(SvgSelPart, 1);
		part->classes = g_ptr_array_new_with_free_func(g_free);
		part->attr_names = g_ptr_array_new_with_free_func(g_free);
		part->attr_values = g_ptr_array_new_with_free_func(g_free);
		/* optional type or universal selector */
		const char *tag_start = p;
		while (*p && is_ident_char(*p))
			p++;
		if (p > tag_start) {
			part->tag = g_strndup(tag_start, (gsize)(p - tag_start));
			part->specificity += 1;
		} else if (*p == '*') {
			part->tag = g_strdup("*");
			p++;
		}
		while (*p && !g_ascii_isspace(*p) && *p != '>' && *p != '+') {
			if (*p == '#') {
				p++;
				const char *s = p;
				while (*p && is_ident_char(*p))
					p++;
				if (p > s) {
					g_free(part->id);
					part->id = g_strndup(s, (gsize)(p - s));
					part->specificity += 10000;
				}
			} else if (*p == '.') {
				p++;
				const char *s = p;
				while (*p && is_ident_char(*p))
					p++;
				if (p > s) {
					g_ptr_array_add(part->classes, g_strndup(s, (gsize)(p - s)));
					part->specificity += 100;
				}
			} else if (*p == ':') {
				p++;
				if (*p == ':')
					p++;
				const char *s = p;
				while (*p && (g_ascii_isalnum(*p) || *p == '-' || *p == '_'))
					p++;
				char *pseudo = g_strndup(s, (gsize)(p - s));
				if (!strcmp(pseudo, "hover"))
					part->pseudo |= 1u;
				else if (!strcmp(pseudo, "active"))
					part->pseudo |= 2u;
				else if (!strcmp(pseudo, "focus") || !strcmp(pseudo, "focus-visible"))
					part->pseudo |= 4u;
				else if (!strcmp(pseudo, "visited"))
					part->pseudo |= 8u;
				else if (!strcmp(pseudo, "root"))
					part->pseudo |= 0; /* root handled below: match root only */
				else
					part->never_match = TRUE;
				if (!strcmp(pseudo, "not") && *p == '(') {
					part->never_match = FALSE;
					int depth = 1;
					p++;
					while (*p && depth > 0) {
						if (*p == '(') depth++;
						else if (*p == ')') depth--;
						p++;
					}
				}
				part->specificity += 100;
				g_free(pseudo);
			} else if (*p == '[') {
				p++;
				const char *s = p;
				while (*p && *p != ']' && *p != '=')
					p++;
				char *aname = trim_dup(s, (gsize)(p - s));
				char *aval = NULL;
				if (*p == '=') {
					p++;
					const char *vs = p;
					while (*p && *p != ']')
						p++;
					aval = trim_dup(vs, (gsize)(p - vs));
				}
				if (*p == ']')
					p++;
				g_ptr_array_add(part->attr_names, aname);
				g_ptr_array_add(part->attr_values, aval);
				part->specificity += 100;
			} else {
				p++;
			}
		}
		if (have_part) {
			guint comb = pending_comb;
			g_array_append_val(sel->combinators, comb);
		}
		pending_comb = 0;
		g_ptr_array_add(sel->parts, part);
		sel->specificity += part->specificity;
		have_part = TRUE;
	}
	if (sel->parts->len == 0) {
		selector_free(sel);
		return NULL;
	}
	return sel;
}

static void parse_selector_list(const char *start, gsize len, GPtrArray *out)
{
	const char *p = start, *end = start + len;
	while (p < end) {
		const char *comma = p;
		int bracket = 0, paren = 0;
		while (comma < end) {
			if (*comma == '[') bracket++;
			else if (*comma == ']' && bracket > 0) bracket--;
			else if (*comma == '(') paren++;
			else if (*comma == ')' && paren > 0) paren--;
			else if (*comma == ',' && bracket == 0 && paren == 0)
				break;
			comma++;
		}
		char *text = trim_dup(p, (gsize)(comma - p));
		if (*text) {
			SvgSelector *sel = parse_selector(text);
			if (sel)
				g_ptr_array_add(out, sel);
		}
		g_free(text);
		p = comma < end ? comma + 1 : end;
	}
}

static char *strip_css_comments(const char *data, gsize len)
{
	GString *s = g_string_new(NULL);
	for (gsize i = 0; i < len;) {
		if (i + 1 < len && data[i] == '/' && data[i + 1] == '*') {
			i += 2;
			while (i + 1 < len && !(data[i] == '*' && data[i + 1] == '/'))
				i++;
			if (i + 1 < len)
				i += 2;
			s = g_string_append_c(s, ' ');
		} else {
			s = g_string_append_c(s, data[i]);
			i++;
		}
	}
	return g_string_free(s, FALSE);
}

SvgStylesheet *svg_stylesheet_parse(GtkSvg *svg, const char *data, gsize len,
				    const char *input, gboolean user_sheet)
{
	(void)svg;
	(void)input;
	(void)user_sheet;
	SvgStylesheet *sheet = g_new0(SvgStylesheet, 1);
	sheet->rules = g_ptr_array_new_with_free_func(rule_free);
	if (!data || len == 0)
		return sheet;
	char *css = strip_css_comments(data, len);
	const char *p = css;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		if (*p == '@') {
			/* Skip at-rule prelude; skip balanced block if present. */
			int paren = 0;
			while (*p && (paren > 0 || (*p != '{' && *p != ';'))) {
				if (*p == '(') paren++;
				else if (*p == ')' && paren > 0) paren--;
				p++;
			}
			if (*p == ';') {
				p++;
				continue;
			}
			if (*p == '{') {
				int depth = 1;
				p++;
				while (*p && depth > 0) {
					if (*p == '{') depth++;
					else if (*p == '}') depth--;
					p++;
				}
			}
			continue;
		}
		const char *sel_start = p;
		int bracket = 0, paren = 0;
		while (*p) {
			if (*p == '[') bracket++;
			else if (*p == ']' && bracket > 0) bracket--;
			else if (*p == '(') paren++;
			else if (*p == ')' && paren > 0) paren--;
			else if (*p == '{' && bracket == 0 && paren == 0)
				break;
			p++;
		}
		if (*p != '{') {
			/* trailing junk */
			break;
		}
		gsize sel_len = (gsize)(p - sel_start);
		p++;
		const char *decl_start = p;
		int depth = 1;
		while (*p && depth > 0) {
			if (*p == '{') depth++;
			else if (*p == '}') {
				depth--;
				if (depth == 0)
					break;
			}
			p++;
		}
		gsize decl_len = (gsize)(p - decl_start);
		SvgRule *rule = g_new0(SvgRule, 1);
		rule->selectors = g_ptr_array_new_with_free_func(selector_free);
		rule->decls = g_ptr_array_new();
		rule->order = sheet->next_order++;
		parse_selector_list(sel_start, sel_len, rule->selectors);
		parse_declarations(decl_start, decl_len, rule->decls);
		if (rule->selectors->len > 0 && rule->decls->len > 0)
			g_ptr_array_add(sheet->rules, rule);
		else
			rule_free(rule);
		if (*p == '}')
			p++;
	}
	g_free(css);
	return sheet;
}

gboolean svg_element_has_class(const SvgElement *el, const char *name)
{
	if (!el || !name)
		return FALSE;
	if (el->classes) {
		for (guint i = 0; i < el->n_classes; i++) {
			if (el->classes[i] && !strcmp(el->classes[i], name))
				return TRUE;
		}
	}
	const char *cls = svg_element_get_attr(el, "class");
	if (!cls)
		return FALSE;
	gsize n = strlen(name);
	const char *p = cls;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		const char *s = p;
		while (*p && !g_ascii_isspace(*p))
			p++;
		if ((gsize)(p - s) == n && !strncmp(s, name, n))
			return TRUE;
	}
	return FALSE;
}

static gboolean part_matches(const SvgSelPart *part, const SvgElement *el,
			     const SvgInteraction *interaction)
{
	if (!part || !el || part->never_match)
		return FALSE;
	if (part->tag && strcmp(part->tag, "*") != 0) {
		if (!el->tag || strcmp(part->tag, el->tag) != 0)
			return FALSE;
	}
	if (part->id && (!el->id || strcmp(part->id, el->id) != 0))
		return FALSE;
	for (guint i = 0; i < part->classes->len; i++) {
		const char *cls = g_ptr_array_index(part->classes, i);
		if (!svg_element_has_class(el, cls))
			return FALSE;
	}
	for (guint i = 0; i < part->attr_names->len; i++) {
		const char *name = g_ptr_array_index(part->attr_names, i);
		const char *val = svg_element_get_attr(el, name);
		if (!val)
			return FALSE;
		const char *wanted = g_ptr_array_index(part->attr_values, i);
		if (wanted && strcmp(wanted, val) != 0)
			return FALSE;
	}
	if (part->pseudo) {
		if (!interaction)
			return FALSE;
		if ((part->pseudo & 1u) &&
		    (!interaction->hover || !svg_element_ancestor_of(el, interaction->hover)))
			return FALSE;
		if ((part->pseudo & 2u) &&
		    (!interaction->active || !svg_element_ancestor_of(el, interaction->active)))
			return FALSE;
		if ((part->pseudo & 4u) &&
		    (!interaction->focus || !svg_element_ancestor_of(el, interaction->focus)))
			return FALSE;
		if ((part->pseudo & 8u)) {
			if (!interaction->visited)
				return FALSE;
			gboolean found = FALSE;
			for (const SvgElement *e = el; e; e = e->parent) {
				if (g_hash_table_contains(interaction->visited, e)) {
					found = TRUE;
					break;
				}
			}
			if (!found)
				return FALSE;
		}
	}
	return TRUE;
}

static gboolean match_part_at(const SvgSelector *sel, guint idx, const SvgElement *el,
			      const SvgInteraction *interaction)
{
	const SvgSelPart *part = g_ptr_array_index(sel->parts, idx);
	if (!part_matches(part, el, interaction))
		return FALSE;
	if (idx == 0)
		return TRUE;
	guint comb = g_array_index(sel->combinators, guint, idx - 1);
	if (comb == 1) { /* child */
		return el->parent && match_part_at(sel, idx - 1, el->parent, interaction);
	}
	for (const SvgElement *a = el->parent; a; a = a->parent) {
		if (match_part_at(sel, idx - 1, a, interaction))
			return TRUE;
	}
	return FALSE;
}

static gboolean selector_matches(const SvgSelector *sel, const SvgElement *el,
				 const SvgInteraction *interaction)
{
	if (!sel || sel->parts->len == 0)
		return FALSE;
	return match_part_at(sel, sel->parts->len - 1, el, interaction);
}

/* ------------------------------------------------------------------ */
/* Custom properties and var()                                         */
/* ------------------------------------------------------------------ */

static const char *lookup_custom_prop(const SvgElement *el, const char *name)
{
	for (const SvgElement *e = el; e; e = e->parent) {
		if (e->custom_props) {
			const char *v = g_hash_table_lookup(e->custom_props, name);
			if (v)
				return v;
		}
	}
	return NULL;
}

static char *substitute_var(const SvgElement *el, const char *value, int depth)
{
	if (!value || !strstr(value, "var(") || depth > 8)
		return g_strdup(value ? value : "");
	GString *out = g_string_new(NULL);
	const char *p = value;
	while (*p) {
		const char *v = strstr(p, "var(");
		if (!v) {
			g_string_append(out, p);
			break;
		}
		g_string_append_len(out, p, v - p);
		const char *start = v + 4;
		int paren = 1;
		const char *q = start;
		const char *comma = NULL;
		while (*q && paren > 0) {
			if (*q == '(')
				paren++;
			else if (*q == ')') {
				paren--;
				if (paren == 0)
					break;
			} else if (*q == ',' && paren == 1 && !comma) {
				comma = q;
			}
			q++;
		}
		if (paren != 0) {
			g_string_append(out, v);
			break;
		}
		gsize name_len = comma ? (gsize)(comma - start) : (gsize)(q - start);
		char *name = trim_dup(start, name_len);
		const char *lookup = name;
		if (!strncmp(lookup, "--", 2))
			lookup += 2;
		const char *rep = lookup_custom_prop(el, lookup);
		if (rep) {
			char *resolved = substitute_var(el, rep, depth + 1);
			g_string_append(out, resolved);
			g_free(resolved);
		} else if (comma) {
			char *fallback = trim_dup(comma + 1, (gsize)(q - (comma + 1)));
			char *resolved = substitute_var(el, fallback, depth + 1);
			g_string_append(out, resolved);
			g_free(resolved);
			g_free(fallback);
		}
		g_free(name);
		p = q + 1;
	}
	return g_string_free(out, FALSE);
}

/* ------------------------------------------------------------------ */
/* Cascade                                                             */
/* ------------------------------------------------------------------ */

typedef struct {
	SvgRule *rule;
	SvgDecl *decl;
	guint origin; /* 0 author, 1 user */
	guint specificity;
	guint order;
	gboolean important;
} MatchedDecl;

static int matched_cmp(gconstpointer a, gconstpointer b, gpointer user_data)
{
	(void)user_data;
	const MatchedDecl *ma = *(MatchedDecl *const *)a;
	const MatchedDecl *mb = *(MatchedDecl *const *)b;
	if (ma->important != mb->important)
		return ma->important ? 1 : -1;
	if (ma->origin != mb->origin)
		return ma->origin < mb->origin ? -1 : 1;
	if (ma->specificity != mb->specificity)
		return ma->specificity < mb->specificity ? -1 : 1;
	if (ma->order != mb->order)
		return ma->order < mb->order ? -1 : 1;
	return 0;
}

static void collect_sheet_decls(const SvgStylesheet *sheet, const SvgElement *el,
				const SvgInteraction *interaction, guint origin,
				GPtrArray *matched)
{
	if (!sheet || !sheet->rules)
		return;
	for (guint i = 0; i < sheet->rules->len; i++) {
		SvgRule *rule = g_ptr_array_index(sheet->rules, i);
		guint best_spec = 0;
		gboolean any = FALSE;
		for (guint s = 0; s < rule->selectors->len; s++) {
			SvgSelector *sel = g_ptr_array_index(rule->selectors, s);
			if (selector_matches(sel, el, interaction)) {
				any = TRUE;
				if (sel->specificity > best_spec)
					best_spec = sel->specificity;
			}
		}
		if (!any)
			continue;
		for (guint d = 0; d < rule->decls->len; d++) {
			SvgDecl *decl = g_ptr_array_index(rule->decls, d);
			MatchedDecl *m = g_new0(MatchedDecl, 1);
			m->rule = rule;
			m->decl = decl;
			m->origin = origin;
			m->specificity = best_spec;
			m->order = rule->order * 1000 + d;
			m->important = decl->important;
			g_ptr_array_add(matched, m);
		}
	}
}

static void collect_inline_decls(const SvgElement *el, GPtrArray *out)
{
	const char *style = svg_element_get_attr(el, "style");
	if (!style)
		return;
	GPtrArray *decls = g_ptr_array_new();
	parse_declarations(style, strlen(style), decls);
	for (guint i = 0; i < decls->len; i++) {
		SvgDecl *d = g_ptr_array_index(decls, i);
		MatchedDecl *m = g_new0(MatchedDecl, 1);
		m->decl = d;
		m->origin = 2;
		m->specificity = 100000;
		m->order = i;
		m->important = d->important;
		g_ptr_array_add(out, m);
	}
	g_ptr_array_free(decls, TRUE);
}

void svg_compute_style(SvgDocument *doc, SvgElement *el, const SvgStyle *parent_style,
		       SvgStyle *out, const SvgInteraction *interaction)
{
	svg_style_inherit(out, parent_style);
	if (!doc || !el)
		return;

	if (el->custom_props)
		g_hash_table_remove_all(el->custom_props);

	/* Presentation attributes (lowest priority) */
	static const char *const presentation_attrs[] = {
		"fill", "stroke", "fill-opacity", "stroke-opacity", "opacity",
		"fill-rule", "stroke-width", "stroke-linecap", "stroke-linejoin",
		"stroke-miterlimit", "stroke-dasharray", "stroke-dashoffset",
		"color", "display", "visibility", "font-size", "font-weight",
		"font-style", "font-family", "text-anchor", "dominant-baseline",
		"stop-color", "stop-opacity", "clip-path", "mask", "vector-effect",
		"clip-rule",
	};
	for (gsize i = 0; i < G_N_ELEMENTS(presentation_attrs); i++) {
		const char *attr = svg_element_get_attr(el, presentation_attrs[i]);
		if (attr)
			svg_style_apply_property(out, presentation_attrs[i], attr, doc, el, FALSE);
	}
	/* gpa paint/width overrides */
	const char *gfill = svg_element_get_attr(el, "gpa:fill");
	if (gfill)
		svg_style_apply_property(out, "gpa:fill", gfill, doc, el, TRUE);
	const char *gstroke = svg_element_get_attr(el, "gpa:stroke");
	if (gstroke)
		svg_style_apply_property(out, "gpa:stroke", gstroke, doc, el, TRUE);
	const char *gwidth = svg_element_get_attr(el, "gpa:stroke-width");
	if (gwidth)
		svg_style_apply_property(out, "gpa:stroke-width", gwidth, doc, el, TRUE);
	const char *gminw = svg_element_get_attr(el, "gpa:stroke-minwidth");
	if (gminw)
		svg_style_apply_property(out, "gpa:stroke-minwidth", gminw, doc, el, TRUE);

	/* Stylesheet rules + inline declarations */
	GPtrArray *matched = g_ptr_array_new_with_free_func(g_free);
	collect_sheet_decls(doc->author_css, el, interaction, 0, matched);
	collect_sheet_decls(doc->user_css, el, interaction, 1, matched);
	guint inline_base = matched->len;
	collect_inline_decls(el, matched);
	/* inline entries own SvgDecl allocated separately; mark origin 2 and
	 * free their decls separately in cleanup below */
	g_ptr_array_sort_with_data(matched, matched_cmp, NULL);

	/* First pass: custom properties */
	for (guint i = 0; i < matched->len; i++) {
		MatchedDecl *m = g_ptr_array_index(matched, i);
		if (!strncmp(m->decl->name, "--", 2)) {
			if (!el->custom_props)
				el->custom_props = g_hash_table_new_full(g_str_hash,
									 g_str_equal, g_free,
									 g_free);
			char *val = substitute_var(el, m->decl->value, 0);
			g_hash_table_replace(el->custom_props,
					     g_strdup(m->decl->name + 2), val);
		}
	}
	/* Second pass: regular properties */
	for (guint i = 0; i < matched->len; i++) {
		MatchedDecl *m = g_ptr_array_index(matched, i);
		if (!strncmp(m->decl->name, "--", 2))
			continue;
		char *val = substitute_var(el, m->decl->value, 0);
		if (*val) {
			if (strcmp(m->decl->name, "gpa:fill") == 0 ||
			    strcmp(m->decl->name, "gpa:stroke") == 0 ||
			    strcmp(m->decl->name, "gpa:stroke-width") == 0)
				svg_style_apply_property(out, m->decl->name, val, doc, el,
							 !strncmp(m->decl->name, "gpa:", 4));
			else
				svg_style_apply_property(out, m->decl->name, val, doc, el,
							 FALSE);
		}
		g_free(val);
	}
	/* Free inline decls allocated by collect_inline_decls */
	(void)inline_base;
	for (guint i = 0; i < matched->len; i++) {
		MatchedDecl *m = g_ptr_array_index(matched, i);
		if (m->origin == 2 && m->decl) {
			g_free(m->decl->name);
			g_free(m->decl->value);
			g_free(m->decl);
		}
	}
	g_ptr_array_free(matched, TRUE);
}
