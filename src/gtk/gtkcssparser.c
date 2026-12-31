/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Compact CSS parser for DTK: comments, @define-color, rules with selector
 * lists and declaration blocks, custom properties, !important.
 *
 * The grammar intentionally follows the practical GTK CSS subset: selectors
 * (type, *, .class, #id, :state, :dir()), descendant and child combinators;
 * declarations; @define-color. Unknown at-rules are skipped, unknown
 * pseudo-classes make a selector non-matching, malformed individual
 * declarations are skipped while malformed blocks are fatal parse errors
 * reported with line/column information.
 */
#include "dtkcss-private.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Stylesheet destruction                                              */
/* ------------------------------------------------------------------ */

static void css_declaration_free(gpointer data)
{
	DtkCssDeclaration *decl = data;
	if (!decl)
		return;
	g_free(decl->name);
	g_free(decl->value);
	g_free(decl);
}

static void compound_clear(DtkCssCompound *compound)
{
	if (!compound)
		return;
	g_free(compound->element);
	g_free(compound->id);
	if (compound->classes)
		g_ptr_array_unref(compound->classes);
	if (compound->not_compounds)
		g_ptr_array_unref(compound->not_compounds);
	memset(compound, 0, sizeof(*compound));
}

static void not_compound_free(gpointer data)
{
	DtkCssCompound *compound = data;
	if (!compound)
		return;
	compound_clear(compound);
	g_free(compound);
}

static void css_selector_part_free(gpointer data)
{
	DtkCssSelectorPart *part = data;
	if (!part)
		return;
	compound_clear(&part->compound);
	g_free(part);
}

static void css_selector_free(gpointer data)
{
	DtkCssSelector *sel = data;
	if (!sel)
		return;
	if (sel->parts)
		g_ptr_array_unref(sel->parts);
	g_free(sel);
}

static void css_rule_free(gpointer data)
{
	DtkCssRule *rule = data;
	if (!rule)
		return;
	if (rule->selectors)
		g_ptr_array_unref(rule->selectors);
	if (rule->declarations)
		g_ptr_array_unref(rule->declarations);
	g_free(rule);
}

static void css_keyframe_free(gpointer data)
{
	DtkCssKeyframe *frame = data;
	if (!frame)
		return;
	if (frame->declarations)
		g_ptr_array_unref(frame->declarations);
	g_free(frame);
}

static void css_keyframes_free(gpointer data)
{
	DtkCssKeyframes *kf = data;
	if (!kf)
		return;
	g_free(kf->name);
	if (kf->frames)
		g_ptr_array_unref(kf->frames);
	g_free(kf);
}

void dtk_css_stylesheet_free(DtkCssStylesheet *sheet)
{
	if (!sheet)
		return;
	if (sheet->rules)
		g_ptr_array_unref(sheet->rules);
	if (sheet->named_colors)
		g_hash_table_unref(sheet->named_colors);
	if (sheet->keyframes)
		g_hash_table_unref(sheet->keyframes);
	g_free(sheet);
}

/* ------------------------------------------------------------------ */
/* Parser utilities                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	const char *data;
	gsize len;
	gsize pos;
	GError **error;
	gboolean failed;
	guint decl_order;
	DtkCssStylesheet *sheet;
} CssParser;

static void parser_line_col(const CssParser *p, gsize pos, guint *line, guint *col)
{
	if (pos > p->len)
		pos = p->len;
	guint l = 1, c = 1;
	for (gsize i = 0; i < pos; i++) {
		if (p->data[i] == '\n') {
			l++;
			c = 1;
		} else {
			c++;
		}
	}
	if (line)
		*line = l;
	if (col)
		*col = c;
}

static gboolean parser_fail(CssParser *p, gsize pos, const char *fmt, ...)
	G_GNUC_PRINTF(3, 4);

static gboolean parser_fail(CssParser *p, gsize pos, const char *fmt, ...)
{
	if (p->failed)
		return FALSE;
	p->failed = TRUE;
	guint line = 1, col = 1;
	parser_line_col(p, pos, &line, &col);
	va_list args;
	va_start(args, fmt);
	char *detail = g_strdup_vprintf(fmt, args);
	va_end(args);
	if (p->error && !*p->error) {
		g_set_error(p->error, DTK_CSS_ERROR, DTK_CSS_ERROR_SYNTAX,
			    "line %u, column %u: %s", line, col, detail ? detail : "syntax error");
	}
	g_free(detail);
	return FALSE;
}

static gboolean is_ident_start(char c)
{
	return g_ascii_isalpha(c) || c == '_' || (unsigned char)c >= 0x80;
}

static gboolean is_ident_char(char c)
{
	return g_ascii_isalnum(c) || c == '_' || c == '-' || (unsigned char)c >= 0x80;
}

static gboolean skip_ws_comments(CssParser *p)
{
	while (p->pos < p->len && !p->failed) {
		char c = p->data[p->pos];
		if (g_ascii_isspace(c)) {
			p->pos++;
			continue;
		}
		if (c == '/' && p->pos + 1 < p->len && p->data[p->pos + 1] == '*') {
			gsize start = p->pos;
			gsize end = start + 2;
			while (end + 1 < p->len &&
			       !(p->data[end] == '*' && p->data[end + 1] == '/'))
				end++;
			if (end + 1 >= p->len)
				return parser_fail(p, start, "unterminated comment");
			p->pos = end + 2;
			continue;
		}
		break;
	}
	return !p->failed;
}

/* Reads an identifier at p->pos; returns newly allocated string or NULL. */
static char *read_ident(CssParser *p, gboolean allow_leading_dash)
{
	if (p->pos >= p->len)
		return NULL;
	gsize start = p->pos;
	char c = p->data[p->pos];
	if (!(is_ident_start(c) || (allow_leading_dash && c == '-')))
		return NULL;
	p->pos++;
	while (p->pos < p->len && is_ident_char(p->data[p->pos]))
		p->pos++;
	return g_strndup(p->data + start, p->pos - start);
}

static char *trim_dup(const char *start, gsize len)
{
	while (len > 0 && g_ascii_isspace(*start)) {
		start++;
		len--;
	}
	while (len > 0 && g_ascii_isspace(start[len - 1]))
		len--;
	return g_strndup(start, len);
}

/* Copies text while skipping comments; returns FALSE on unterminated
 * comment/string or if a top-level terminator is found prematurely. */
static gboolean skip_balanced_block(CssParser *p, gsize open_pos)
{
	int depth = 1;
	char quote = 0;
	while (p->pos < p->len) {
		char c = p->data[p->pos];
		if (quote) {
			if (c == '\\' && p->pos + 1 < p->len) {
				p->pos += 2;
				continue;
			}
			if (c == quote)
				quote = 0;
			p->pos++;
			continue;
		}
		if (c == '"' || c == '\'') {
			quote = c;
			p->pos++;
			continue;
		}
		if (c == '/' && p->pos + 1 < p->len && p->data[p->pos + 1] == '*') {
			gsize start = p->pos;
			gsize end = start + 2;
			while (end + 1 < p->len &&
			       !(p->data[end] == '*' && p->data[end + 1] == '/'))
				end++;
			if (end + 1 >= p->len)
				return parser_fail(p, start, "unterminated comment");
			p->pos = end + 2;
			continue;
		}
		if (c == '{') {
			depth++;
			p->pos++;
			continue;
		}
		if (c == '}') {
			depth--;
			p->pos++;
			if (depth <= 0)
				return TRUE;
			continue;
		}
		p->pos++;
	}
	return parser_fail(p, open_pos, "unterminated block");
}

/* Strip a trailing !important from a declaration value. */
static gboolean strip_important(GString *value)
{
	char *s = value->str;
	gsize len = value->len;
	while (len > 0 && g_ascii_isspace(s[len - 1]))
		len--;
	/* find end of "important" suffix */
	gsize word_end = len;
	gsize word_start = len;
	while (word_start > 0 && g_ascii_isalpha(s[word_start - 1]))
		word_start--;
	if (word_end - word_start != 9)
		return FALSE;
	static const char important[] = "important";
	for (guint i = 0; i < 9; i++) {
		if (g_ascii_tolower(s[word_start + i]) != important[i])
			return FALSE;
	}
	gsize bang = word_start;
	while (bang > 0 && g_ascii_isspace(s[bang - 1]))
		bang--;
	if (bang == 0 || s[bang - 1] != '!')
		return FALSE;
	bang--;
	while (bang > 0 && g_ascii_isspace(s[bang - 1]))
		bang--;
	g_string_truncate(value, bang);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Selector parsing                                                    */
/* ------------------------------------------------------------------ */

static gboolean pseudo_class_add(DtkCssCompound *compound, const char *name)
{
	if (strcmp(name, "hover") == 0 || strcmp(name, "prelight") == 0)
		compound->required_states |= DTK_CSS_STATE_PRELIGHT;
	else if (strcmp(name, "active") == 0)
		compound->required_states |= DTK_CSS_STATE_ACTIVE;
	else if (strcmp(name, "disabled") == 0 || strcmp(name, "insensitive") == 0)
		compound->required_states |= DTK_CSS_STATE_INSENSITIVE;
	else if (strcmp(name, "focus") == 0)
		compound->required_states |= DTK_CSS_STATE_FOCUSED;
	else if (strcmp(name, "focus-visible") == 0)
		compound->required_states |= DTK_CSS_STATE_FOCUS_VISIBLE;
	else if (strcmp(name, "focus-within") == 0)
		compound->required_states |= DTK_CSS_STATE_FOCUS_WITHIN;
	else if (strcmp(name, "checked") == 0)
		compound->required_states |= DTK_CSS_STATE_CHECKED;
	else if (strcmp(name, "selected") == 0)
		compound->required_states |= DTK_CSS_STATE_SELECTED;
	else if (strcmp(name, "backdrop") == 0)
		compound->required_states |= DTK_CSS_STATE_BACKDROP;
	else if (strcmp(name, "indeterminate") == 0)
		compound->required_states |= DTK_CSS_STATE_INCONSISTENT;
	else if (strcmp(name, "drop-active") == 0)
		compound->required_states |= DTK_CSS_STATE_DROP_ACTIVE;
	else
		return FALSE;
	compound->pseudo_count++;
	return TRUE;
}

/* Parse one compound selector starting at *cursor (no leading whitespace).
 * Returns FALSE if no compound or malformed; advances cursor on success.
 * depth > 0 inside :not() where nested :not() is rejected. */
static gboolean parse_compound_depth(const char **cursor, DtkCssCompound *out, int depth)
{
	const char *p = *cursor;
	gboolean any = FALSE;
	gboolean had_universal = FALSE;

	memset(out, 0, sizeof(*out));
	out->classes = g_ptr_array_new_with_free_func(g_free);

	while (*p) {
		char c = *p;
		if (c == '*') {
			if (any)
				goto fail;
			had_universal = TRUE;
			any = TRUE;
			p++;
			continue;
		}
		if (c == '.') {
			p++;
			const char *start = p;
			if (!*p || !(is_ident_start(*p) || *p == '-'))
				goto fail;
			p++;
			while (*p && is_ident_char(*p))
				p++;
			g_ptr_array_add(out->classes, g_strndup(start, (gsize)(p - start)));
			any = TRUE;
			continue;
		}
		if (c == '#') {
			p++;
			const char *start = p;
			if (!*p || !(is_ident_start(*p) || *p == '-'))
				goto fail;
			p++;
			while (*p && is_ident_char(*p))
				p++;
			if (out->id)
				goto fail;
			out->id = g_strndup(start, (gsize)(p - start));
			any = TRUE;
			continue;
		}
		if (c == ':') {
			p++;
			if (*p == ':')
				goto fail; /* pseudo-elements unsupported */
			const char *start = p;
			if (!*p || !is_ident_start(*p))
				goto fail;
			p++;
			while (*p && is_ident_char(*p))
				p++;
			char *name = g_strndup(start, (gsize)(p - start));
			/* lowercase pseudo name */
			for (char *q = name; *q; q++)
				*q = g_ascii_tolower(*q);
			if (strcmp(name, "dir") == 0) {
				if (*p != '(') {
					g_free(name);
					goto fail;
				}
				p++;
				while (*p && g_ascii_isspace(*p))
					p++;
				const char *arg_start = p;
				while (*p && *p != ')' && *p != '(')
					p++;
				if (*p != ')') {
					g_free(name);
					goto fail;
				}
				char *arg = trim_dup(arg_start, (gsize)(p - arg_start));
				p++;
				if (g_ascii_strcasecmp(arg, "ltr") == 0)
					out->need_ltr = TRUE;
				else if (g_ascii_strcasecmp(arg, "rtl") == 0)
					out->need_rtl = TRUE;
				else {
					g_free(arg);
					g_free(name);
					goto fail;
				}
				g_free(arg);
				g_free(name);
				out->pseudo_count++;
			} else if (strcmp(name, "not") == 0) {
				g_free(name);
				if (depth > 0 || *p != '(')
					goto fail;
				p++;
				const char *arg_start = p;
				while (*p && *p != ')') {
					if (*p == '(' || *p == ',')
						goto fail;
					p++;
				}
				if (*p != ')')
					goto fail;
				char *arg = trim_dup(arg_start, (gsize)(p - arg_start));
				p++;
				if (!*arg) {
					g_free(arg);
					goto fail;
				}
				const char *ap = arg;
				DtkCssCompound *inner = g_new0(DtkCssCompound, 1);
				if (!parse_compound_depth(&ap, inner, depth + 1)) {
					g_free(arg);
					compound_clear(inner);
					g_free(inner);
					goto fail;
				}
				while (*ap && g_ascii_isspace(*ap))
					ap++;
				if (*ap) {
					g_free(arg);
					compound_clear(inner);
					g_free(inner);
					goto fail;
				}
				g_free(arg);
				if (!out->not_compounds)
					out->not_compounds =
						g_ptr_array_new_with_free_func(not_compound_free);
				g_ptr_array_add(out->not_compounds, inner);
			} else if (strcmp(name, "first-child") == 0) {
				out->need_first_child = TRUE;
				out->pseudo_count++;
				g_free(name);
			} else if (strcmp(name, "last-child") == 0) {
				out->need_last_child = TRUE;
				out->pseudo_count++;
				g_free(name);
			} else if (strcmp(name, "only-child") == 0) {
				out->need_only_child = TRUE;
				out->pseudo_count++;
				g_free(name);
			} else if (strcmp(name, "root") == 0) {
				out->need_root = TRUE;
				out->pseudo_count++;
				g_free(name);
			} else if (strcmp(name, "drop") == 0) {
				g_free(name);
				if (*p != '(')
					goto fail;
				p++;
				const char *arg_start = p;
				while (*p && *p != ')' && *p != '(')
					p++;
				if (*p != ')')
					goto fail;
				char *arg = trim_dup(arg_start, (gsize)(p - arg_start));
				p++;
				if (g_ascii_strcasecmp(arg, "active") == 0)
					out->required_states |= DTK_CSS_STATE_DROP_ACTIVE;
				else
					out->never_match = TRUE;
				g_free(arg);
				out->pseudo_count++;
			} else if (strcmp(name, "link") == 0 || strcmp(name, "visited") == 0) {
				/* GTK state flags not represented in DTK's enum: valid
				 * selector that currently never matches. */
				out->never_match = TRUE;
				out->pseudo_count++;
				g_free(name);
			} else if (pseudo_class_add(out, name)) {
				g_free(name);
			} else {
				g_free(name);
				goto fail;
			}
			any = TRUE;
			continue;
		}
		if (!any && !had_universal && is_ident_start(c)) {
			const char *start = p;
			p++;
			while (*p && is_ident_char(*p))
				p++;
			out->element = g_strndup(start, (gsize)(p - start));
			any = TRUE;
			continue;
		}
		break;
	}
	if (!any)
		goto fail;
	*cursor = p;
	return TRUE;

fail:
	compound_clear(out);
	return FALSE;
}

static gboolean parse_compound(const char **cursor, DtkCssCompound *out)
{
	return parse_compound_depth(cursor, out, 0);
}

static void compound_add_specificity(const DtkCssCompound *compound, guint *id, guint *cls,
				     guint *type)
{
	if (compound->id)
		(*id)++;
	*cls += compound->classes->len + compound->pseudo_count;
	if (compound->element)
		(*type)++;
	if (compound->not_compounds) {
		for (guint i = 0; i < compound->not_compounds->len; i++) {
			DtkCssCompound *inner = g_ptr_array_index(compound->not_compounds, i);
			compound_add_specificity(inner, id, cls, type);
		}
	}
}

static DtkCssSelector *parse_one_selector(const char *text)
{
	const char *p = text;
	while (*p && g_ascii_isspace(*p))
		p++;
	if (!*p)
		return NULL;
	DtkCssSelector *sel = g_new0(DtkCssSelector, 1);
	sel->parts = g_ptr_array_new_with_free_func(css_selector_part_free);
	DtkCssSelectorPart *last = NULL;
	gboolean expect_compound = TRUE;
	gboolean saw_ws = FALSE;

	while (*p) {
		while (*p && g_ascii_isspace(*p)) {
			saw_ws = TRUE;
			p++;
		}
		if (!*p)
			break;
		if (*p == '>' || *p == '+' || *p == '~') {
			if (!last || last->combinator_to_next != DTK_CSS_COMB_NONE)
				goto fail;
			last->combinator_to_next = *p == '>' ? DTK_CSS_COMB_CHILD :
						  *p == '+' ? DTK_CSS_COMB_NEXT_SIBLING :
							      DTK_CSS_COMB_LATER_SIBLING;
			p++;
			expect_compound = TRUE;
			saw_ws = FALSE;
			continue;
		}
		if (saw_ws && last && last->combinator_to_next == DTK_CSS_COMB_NONE)
			last->combinator_to_next = DTK_CSS_COMB_DESCENDANT;
		if (last && last->combinator_to_next == DTK_CSS_COMB_NONE)
			goto fail;
		DtkCssSelectorPart *part = g_new0(DtkCssSelectorPart, 1);
		if (!parse_compound(&p, &part->compound)) {
			g_free(part);
			goto fail;
		}
		g_ptr_array_add(sel->parts, part);
		last = part;
		last->combinator_to_next = DTK_CSS_COMB_NONE;
		expect_compound = FALSE;
		saw_ws = FALSE;
	}
	if (!sel->parts->len || expect_compound || (last && last->combinator_to_next != DTK_CSS_COMB_NONE))
		goto fail;
	/* Compute specificity (including :not() arguments). */
	for (guint i = 0; i < sel->parts->len; i++) {
		DtkCssSelectorPart *part = g_ptr_array_index(sel->parts, i);
		compound_add_specificity(&part->compound, &sel->spec_id, &sel->spec_class,
					 &sel->spec_type);
	}
	return sel;

fail:
	css_selector_free(sel);
	return NULL;
}

/* Split a selector list on top-level commas (parens respected) and parse
 * each entry. Invalid entries are skipped (non-fatal); returns array that
 * may be empty. */
static GPtrArray *parse_selector_list(const char *text)
{
	GPtrArray *selectors = g_ptr_array_new_with_free_func(css_selector_free);
	const char *p = text;
	const char *start = text;
	int depth = 0;
	char quote = 0;
	for (;;) {
		char c = *p;
		if (quote) {
			if (c == '\\' && p[1])
				p++;
			else if (c == quote)
				quote = 0;
			if (!c)
				break;
			p++;
			continue;
		}
		if (c == '"' || c == '\'') {
			quote = c;
			p++;
			continue;
		}
		if (c == '(') {
			depth++;
			p++;
			continue;
		}
		if (c == ')' && depth > 0) {
			depth--;
			p++;
			continue;
		}
		if (c == ',' || c == '\0') {
			char *part = trim_dup(start, (gsize)(p - start));
			if (*part) {
				DtkCssSelector *sel = parse_one_selector(part);
				if (sel)
					g_ptr_array_add(selectors, sel);
			}
			g_free(part);
			if (!c)
				break;
			p++;
			start = p;
			continue;
		}
		p++;
	}
	return selectors;
}

/* ------------------------------------------------------------------ */
/* Declarations and rules                                              */
/* ------------------------------------------------------------------ */

static gboolean parse_declaration_block(CssParser *p, GPtrArray *declarations)
{
	gsize block_start = p->pos;
	for (;;) {
		if (!skip_ws_comments(p))
			return FALSE;
		if (p->pos >= p->len)
			return parser_fail(p, block_start, "unterminated declaration block");
		char c = p->data[p->pos];
		if (c == '}') {
			p->pos++;
			return TRUE;
		}
		if (c == ';') {
			p->pos++;
			continue;
		}
		/* property name */
		gsize name_start = p->pos;
		while (p->pos < p->len) {
			char ch = p->data[p->pos];
			if (ch == ':' || ch == ';' || ch == '}' || ch == '{' ||
			    g_ascii_isspace(ch))
				break;
			p->pos++;
		}
		char *prop = trim_dup(p->data + name_start, p->pos - name_start);
		if (!*prop) {
			g_free(prop);
			/* malformed token; skip to next declaration boundary */
			while (p->pos < p->len && p->data[p->pos] != ';' && p->data[p->pos] != '}')
				p->pos++;
			if (p->pos < p->len && p->data[p->pos] == ';')
				p->pos++;
			continue;
		}
		if (!skip_ws_comments(p)) {
			g_free(prop);
			return FALSE;
		}
		if (p->pos >= p->len || p->data[p->pos] != ':') {
			/* Invalid single declaration: skip it and continue. */
			g_free(prop);
			while (p->pos < p->len && p->data[p->pos] != ';' && p->data[p->pos] != '}')
				p->pos++;
			if (p->pos < p->len && p->data[p->pos] == ';')
				p->pos++;
			continue;
		}
		p->pos++; /* ':' */

		GString *value = g_string_new(NULL);
		int depth = 0;
		char quote = 0;
		gboolean have_value = FALSE;
		gboolean terminated = FALSE;
		while (p->pos < p->len) {
			char ch = p->data[p->pos];
			if (quote) {
				if (ch == '\\' && p->pos + 1 < p->len) {
					g_string_append_c(value, ch);
					g_string_append_c(value, p->data[p->pos + 1]);
					p->pos += 2;
					continue;
				}
				g_string_append_c(value, ch);
				if (ch == quote)
					quote = 0;
				p->pos++;
				continue;
			}
			if (ch == '"' || ch == '\'') {
				quote = ch;
				g_string_append_c(value, ch);
				have_value = TRUE;
				p->pos++;
				continue;
			}
			if (ch == '/' && p->pos + 1 < p->len && p->data[p->pos + 1] == '*') {
				gsize comment_start = p->pos;
				gsize end = comment_start + 2;
				while (end + 1 < p->len &&
				       !(p->data[end] == '*' && p->data[end + 1] == '/'))
					end++;
				if (end + 1 >= p->len) {
					g_string_free(value, TRUE);
					g_free(prop);
					return parser_fail(p, comment_start, "unterminated comment");
				}
				p->pos = end + 2;
				g_string_append_c(value, ' ');
				continue;
			}
			if (ch == '(') {
				depth++;
				g_string_append_c(value, ch);
				have_value = TRUE;
				p->pos++;
				continue;
			}
			if (ch == ')') {
				if (depth > 0)
					depth--;
				g_string_append_c(value, ch);
				have_value = TRUE;
				p->pos++;
				continue;
			}
			if (depth == 0 && (ch == ';' || ch == '}')) {
				terminated = TRUE;
				break;
			}
			if (ch == '{' && depth == 0) {
				g_string_free(value, TRUE);
				g_free(prop);
				return parser_fail(p, p->pos, "unexpected '{' in declaration");
			}
			g_string_append_c(value, ch);
			if (!g_ascii_isspace(ch))
				have_value = TRUE;
			p->pos++;
		}
		if (!terminated) {
			if (quote) {
				g_string_free(value, TRUE);
				g_free(prop);
				return parser_fail(p, p->pos, "unterminated string");
			}
			g_string_free(value, TRUE);
			g_free(prop);
			return parser_fail(p, p->pos, "unterminated declaration block");
		}
		gboolean end_of_block = p->data[p->pos] == '}';
		if (!end_of_block)
			p->pos++; /* consume ';' */
		gboolean important = strip_important(value);
		char *val = trim_dup(value->str, value->len);
		g_string_free(value, TRUE);
		if (have_value && *val) {
			/* lowercase standard property names; --custom is case sensitive */
			if (!(prop[0] == '-' && prop[1] == '-')) {
				for (char *q = prop; *q; q++)
					*q = g_ascii_tolower(*q);
			}
			DtkCssDeclaration *decl = g_new0(DtkCssDeclaration, 1);
			decl->name = prop;
			prop = NULL;
			decl->value = val;
			val = NULL;
			decl->important = important;
			decl->order = ++p->decl_order;
			decl->property_id = dtk_css_property_id_from_name(decl->name);
			g_ptr_array_add(declarations, decl);
		}
		g_free(prop);
		g_free(val);
		if (end_of_block) {
			p->pos++; /* consume '}' */
			return TRUE;
		}
	}
}

/* Reads rule prelude until top-level '{'. Returns newly allocated text or
 * NULL on failure. Handles comments and parens/quotes. */
static char *read_rule_prelude(CssParser *p, gsize *out_start)
{
	gsize start = p->pos;
	if (out_start)
		*out_start = start;
	GString *text = g_string_new(NULL);
	int depth = 0;
	char quote = 0;
	while (p->pos < p->len) {
		char c = p->data[p->pos];
		if (quote) {
			g_string_append_c(text, c);
			if (c == '\\' && p->pos + 1 < p->len) {
				p->pos++;
				g_string_append_c(text, p->data[p->pos]);
				p->pos++;
				continue;
			}
			if (c == quote)
				quote = 0;
			p->pos++;
			continue;
		}
		if (c == '"' || c == '\'') {
			quote = c;
			g_string_append_c(text, c);
			p->pos++;
			continue;
		}
		if (c == '/' && p->pos + 1 < p->len && p->data[p->pos + 1] == '*') {
			gsize comment_start = p->pos;
			gsize end = comment_start + 2;
			while (end + 1 < p->len &&
			       !(p->data[end] == '*' && p->data[end + 1] == '/'))
				end++;
			if (end + 1 >= p->len) {
				g_string_free(text, TRUE);
				parser_fail(p, comment_start, "unterminated comment");
				return NULL;
			}
			p->pos = end + 2;
			g_string_append_c(text, ' ');
			continue;
		}
		if (c == '(') {
			depth++;
			g_string_append_c(text, c);
			p->pos++;
			continue;
		}
		if (c == ')' && depth > 0) {
			depth--;
			g_string_append_c(text, c);
			p->pos++;
			continue;
		}
		if (depth == 0 && c == '{') {
			p->pos++;
			return g_string_free(text, FALSE);
		}
		if (depth == 0 && (c == '}' || c == ';')) {
			g_string_free(text, TRUE);
			parser_fail(p, p->pos, "expected '{' before '%c'", c);
			return NULL;
		}
		g_string_append_c(text, c);
		p->pos++;
	}
	g_string_free(text, TRUE);
	parser_fail(p, start, "unexpected end of CSS while looking for '{'");
	return NULL;
}

static void css_declaration_copy_into(DtkCssDeclaration *dst, const DtkCssDeclaration *src)
{
	dst->name = g_strdup(src->name);
	dst->value = g_strdup(src->value);
	dst->property_id = src->property_id;
	dst->important = src->important;
	dst->order = src->order;
}

/* Parse a @keyframes prelude/block body after the opening '{'. */
static gboolean parse_keyframes_block(CssParser *p, DtkCssKeyframes *kf)
{
	for (;;) {
		if (!skip_ws_comments(p))
			return FALSE;
		if (p->pos >= p->len)
			return parser_fail(p, p->pos, "unterminated @keyframes block");
		if (p->data[p->pos] == '}') {
			p->pos++;
			return TRUE;
		}
		gsize rule_start = p->pos;
		char *prelude = read_rule_prelude(p, NULL);
		if (!prelude)
			return FALSE;
		GPtrArray *decls = g_ptr_array_new_with_free_func(css_declaration_free);
		if (!parse_declaration_block(p, decls)) {
			g_free(prelude);
			g_ptr_array_unref(decls);
			return FALSE;
		}
		/* Keyframe selectors: comma-separated from/to/percentage list. */
		GArray *offsets = g_array_new(FALSE, FALSE, sizeof(double));
		const char *start = prelude;
		const char *q = prelude;
		for (;;) {
			if (*q == ',' || *q == '\0') {
				char *tok = trim_dup(start, (gsize)(q - start));
				char *t = tok;
				while (*t && g_ascii_isspace(*t))
					t++;
				gsize tl = strlen(t);
				while (tl > 0 && g_ascii_isspace(t[tl - 1]))
					tl--;
				t[tl] = '\0';
				double offset = -1.0;
				if (g_ascii_strcasecmp(t, "from") == 0)
					offset = 0.0;
				else if (g_ascii_strcasecmp(t, "to") == 0)
					offset = 1.0;
				else if (tl > 0 && t[tl - 1] == '%') {
					t[tl - 1] = '\0';
					char *end = NULL;
					double v = g_ascii_strtod(t, &end);
					if (end && end != t && *end == '\0' && isfinite(v) &&
					    v >= 0.0 && v <= 100.0)
						offset = v / 100.0;
				}
				if (offset >= 0.0)
					g_array_append_val(offsets, offset);
				g_free(tok);
				if (*q == '\0')
					break;
				start = q + 1;
			}
			q++;
		}
		g_free(prelude);
		if (offsets->len == 0) {
			/* Invalid keyframe selector: drop the rule, keep parsing. */
			g_array_free(offsets, TRUE);
			g_ptr_array_unref(decls);
			(void)rule_start;
			continue;
		}
		for (guint i = 0; i < offsets->len; i++) {
			DtkCssKeyframe *frame = g_new0(DtkCssKeyframe, 1);
			frame->offset = g_array_index(offsets, double, i);
			frame->declarations =
				g_ptr_array_new_with_free_func(css_declaration_free);
			for (guint d = 0; d < decls->len; d++) {
				DtkCssDeclaration *src = g_ptr_array_index(decls, d);
				DtkCssDeclaration *copy = g_new0(DtkCssDeclaration, 1);
				css_declaration_copy_into(copy, src);
				g_ptr_array_add(frame->declarations, copy);
			}
			g_ptr_array_add(kf->frames, frame);
		}
		g_array_free(offsets, TRUE);
		g_ptr_array_unref(decls);
	}
}

static gboolean parse_at_rule(CssParser *p)
{
	gsize at_pos = p->pos;
	p->pos++; /* '@' */
	char *name = read_ident(p, TRUE);
	if (!name)
		return parser_fail(p, at_pos, "expected at-rule name after '@'");
	for (char *q = name; *q; q++)
		*q = g_ascii_tolower(*q);

	if (strcmp(name, "keyframes") == 0) {
		g_free(name);
		if (!skip_ws_comments(p))
			return FALSE;
		gsize name_start = p->pos;
		char *kf_name = NULL;
		if (p->pos < p->len &&
		    (p->data[p->pos] == '"' || p->data[p->pos] == '\'')) {
			char quote = p->data[p->pos++];
			name_start = p->pos;
			while (p->pos < p->len && p->data[p->pos] != quote)
				p->pos++;
			if (p->pos >= p->len)
				return parser_fail(p, name_start, "unterminated keyframes name");
			kf_name = trim_dup(p->data + name_start, p->pos - name_start);
			p->pos++;
		} else {
			kf_name = read_ident(p, TRUE);
			if (!kf_name) {
				return parser_fail(p, p->pos,
						   "expected keyframes name");
			}
		}
		if (!skip_ws_comments(p)) {
			g_free(kf_name);
			return FALSE;
		}
		if (p->pos >= p->len || p->data[p->pos] != '{') {
			g_free(kf_name);
			return parser_fail(p, p->pos, "expected '{' after @keyframes name");
		}
		p->pos++; /* '{' */
		DtkCssKeyframes *kf = g_new0(DtkCssKeyframes, 1);
		kf->name = kf_name;
		kf->frames = g_ptr_array_new_with_free_func(css_keyframe_free);
		if (!parse_keyframes_block(p, kf)) {
			css_keyframes_free(kf);
			return FALSE;
		}
		g_hash_table_replace(p->sheet->keyframes, g_strdup(kf->name), kf);
		return TRUE;
	}

	if (strcmp(name, "define-color") == 0) {
		g_free(name);
		if (!skip_ws_comments(p))
			return FALSE;
		char *color_name = read_ident(p, TRUE);
		if (!color_name)
			return parser_fail(p, p->pos, "expected color name in @define-color");
		if (!skip_ws_comments(p)) {
			g_free(color_name);
			return FALSE;
		}
		gsize val_start = p->pos;
		int depth = 0;
		char quote = 0;
		gboolean found = FALSE;
		while (p->pos < p->len) {
			char c = p->data[p->pos];
			if (quote) {
				if (c == '\\' && p->pos + 1 < p->len) {
					p->pos += 2;
					continue;
				}
				if (c == quote)
					quote = 0;
				p->pos++;
				continue;
			}
			if (c == '"' || c == '\'') {
				quote = c;
				p->pos++;
				continue;
			}
			if (c == '/' && p->pos + 1 < p->len && p->data[p->pos + 1] == '*') {
				gsize end = p->pos + 2;
				while (end + 1 < p->len &&
				       !(p->data[end] == '*' && p->data[end + 1] == '/'))
					end++;
				if (end + 1 >= p->len) {
					g_free(color_name);
					return parser_fail(p, p->pos, "unterminated comment");
				}
				p->pos = end + 2;
				continue;
			}
			if (c == '(') {
				depth++;
				p->pos++;
				continue;
			}
			if (c == ')' && depth > 0) {
				depth--;
				p->pos++;
				continue;
			}
			if (depth == 0 && c == ';') {
				found = TRUE;
				break;
			}
			if (depth == 0 && (c == '{' || c == '}')) {
				g_free(color_name);
				return parser_fail(p, p->pos,
						   "unexpected '%c' in @define-color", c);
			}
			p->pos++;
		}
		if (!found) {
			g_free(color_name);
			return parser_fail(p, val_start,
					   "unterminated @define-color (missing ';')");
		}
		char *value = trim_dup(p->data + val_start, p->pos - val_start);
		p->pos++; /* ';' */
		if (!*value) {
			g_free(color_name);
			g_free(value);
			return parser_fail(p, val_start, "empty @define-color value");
		}
		g_hash_table_replace(p->sheet->named_colors, color_name, value);
		return TRUE;
	}

	/* Unknown at-rule (e.g. @media): skip its prelude and balanced block,
	 * or a bare statement terminated by ';'. */
	g_free(name);
	if (!skip_ws_comments(p))
		return FALSE;
	{
		char quote = 0;
		int depth = 0;
		while (p->pos < p->len) {
			char c = p->data[p->pos];
			if (quote) {
				if (c == '\\' && p->pos + 1 < p->len) {
					p->pos += 2;
					continue;
				}
				if (c == quote)
					quote = 0;
				p->pos++;
				continue;
			}
			if (c == '"' || c == '\'') {
				quote = c;
				p->pos++;
				continue;
			}
			if (c == '/' && p->pos + 1 < p->len &&
			    p->data[p->pos + 1] == '*') {
				gsize end = p->pos + 2;
				while (end + 1 < p->len &&
				       !(p->data[end] == '*' && p->data[end + 1] == '/'))
					end++;
				if (end + 1 >= p->len)
					return parser_fail(p, p->pos, "unterminated comment");
				p->pos = end + 2;
				continue;
			}
			if (c == '(') {
				depth++;
				p->pos++;
				continue;
			}
			if (c == ')' && depth > 0) {
				depth--;
				p->pos++;
				continue;
			}
			if (depth == 0 && c == ';') {
				p->pos++;
				return TRUE;
			}
			if (depth == 0 && c == '{') {
				gsize open_pos = p->pos;
				p->pos++;
				if (!skip_balanced_block(p, open_pos))
					return FALSE;
				return TRUE;
			}
			if (depth == 0 && c == '}') {
				return parser_fail(p, p->pos,
						   "unexpected '}' in at-rule");
			}
			p->pos++;
		}
	}
	return TRUE;
}

DtkCssStylesheet *dtk_css_stylesheet_parse(const char *data, gsize length, GError **error)
{
	CssParser p;
	memset(&p, 0, sizeof(p));
	p.data = data;
	p.len = length;
	p.error = error;

	DtkCssStylesheet *sheet = g_new0(DtkCssStylesheet, 1);
	sheet->rules = g_ptr_array_new_with_free_func(css_rule_free);
	sheet->named_colors = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	sheet->keyframes = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
						 css_keyframes_free);
	p.sheet = sheet;

	while (!p.failed) {
		if (!skip_ws_comments(&p))
			break;
		if (p.pos >= p.len)
			break;
		if (p.data[p.pos] == '@') {
			if (!parse_at_rule(&p))
				break;
			continue;
		}
		if (p.data[p.pos] == '}') {
			parser_fail(&p, p.pos, "unexpected '}'");
			break;
		}
		char *prelude = read_rule_prelude(&p, NULL);
		if (!prelude)
			break;
		GPtrArray *selectors = parse_selector_list(prelude);
		g_free(prelude);
		GPtrArray *declarations = g_ptr_array_new_with_free_func(css_declaration_free);
		if (!parse_declaration_block(&p, declarations)) {
			g_ptr_array_unref(selectors);
			g_ptr_array_unref(declarations);
			break;
		}
		if (selectors->len > 0 && declarations->len > 0) {
			DtkCssRule *rule = g_new0(DtkCssRule, 1);
			rule->selectors = selectors;
			rule->declarations = declarations;
			g_ptr_array_add(sheet->rules, rule);
		} else {
			g_ptr_array_unref(selectors);
			g_ptr_array_unref(declarations);
		}
	}

	if (p.failed) {
		dtk_css_stylesheet_free(sheet);
		return NULL;
	}
	return sheet;
}
