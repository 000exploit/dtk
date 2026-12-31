/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GRegex: compact POSIX ERE wrapper providing the common GRegex/GMatchInfo
 * subset.  PCRE-specific features (lookaround, named groups, \p classes,
 * non-UTF-8 raw byte mode subtleties) are not supported.
 */
#include <glib.h>

#include <regex.h>
#include <stdlib.h>
#include <string.h>

struct _GRegex {
	gint ref_count;
	gchar *pattern;
	regex_t reg;
	gint capture_count;
	GRegexCompileFlags compile_flags;
	GRegexMatchFlags match_flags;
	gchar **group_names;
	gint *group_indices;
	gint n_named_groups;
};

struct _GMatchInfo {
	gint ref_count;
	GRegex *regex;
	gchar *string;
	gsize len;
	gint base_offset;
	regmatch_t matches[16];
	gint n_groups;
	gboolean matched;
	gboolean done;
	GRegexMatchFlags match_options;
};

G_DEFINE_QUARK(g-regex-error-quark, g_regex_error)

static void dtk_regex_parse_named_groups(GRegex *regex, const gchar *pattern)
{
	gboolean in_class = FALSE;
	gint group_index = 0;
	for (const gchar *p = pattern; *p; p++) {
		if (*p == '\\' && p[1]) {
			p++;
			continue;
		}
		if (*p == '[' && !in_class) {
			in_class = TRUE;
			continue;
		}
		if (*p == ']' && in_class) {
			in_class = FALSE;
			continue;
		}
		if (in_class || *p != '(')
			continue;
		group_index++;
		const gchar *name = NULL;
		const gchar *name_end = NULL;
		if (p[1] == '?' && p[2] == 'P' && p[3] == '<') {
			name = p + 4;
			name_end = strchr(name, '>');
		} else if (p[1] == '?' && p[2] == '<' && p[3] != '=' && p[3] != '!') {
			name = p + 3;
			name_end = strchr(name, '>');
		}
		if (name && name_end) {
			regex->group_names = g_renew(gchar *, regex->group_names, regex->n_named_groups + 1);
			regex->group_indices = g_renew(gint, regex->group_indices, regex->n_named_groups + 1);
			regex->group_names[regex->n_named_groups] = g_strndup(name, (gsize)(name_end - name));
			regex->group_indices[regex->n_named_groups] = group_index;
			regex->n_named_groups++;
		}
	}
}

static gchar *dtk_regex_translate(const gchar *pattern, GRegexCompileFlags flags)
{
	GString *out = g_string_new(NULL);
	gboolean in_class = FALSE;
	for (const gchar *p = pattern; *p; p++) {
		if (*p == '\\' && p[1]) {
			gchar c = p[1];
			if (c == 'd') { g_string_append(out, "[0-9]"); p++; continue; }
			if (c == 'D') { g_string_append(out, "[^0-9]"); p++; continue; }
			if (c == 'w') { g_string_append(out, "[A-Za-z0-9_]"); p++; continue; }
			if (c == 'W') { g_string_append(out, "[^A-Za-z0-9_]"); p++; continue; }
			if (c == 's') { g_string_append(out, "[ \t\r\n\f\v]"); p++; continue; }
			if (c == 'S') { g_string_append(out, "[^ \t\r\n\f\v]"); p++; continue; }
			if (c == 'A' && !in_class) { g_string_append(out, "^"); p++; continue; }
			if (c == 'z' && !in_class) { g_string_append(out, "$"); p++; continue; }
			if (c == 'Z' && !in_class) { g_string_append(out, "$"); p++; continue; }
			g_string_append_c(out, '\\');
			g_string_append_c(out, p[1]);
			p++;
			continue;
		}
		if (!in_class && *p == '[') {
			in_class = TRUE;
			g_string_append_c(out, *p);
			if (p[1] == '^') {
				p++;
				g_string_append_c(out, *p);
			}
			if (p[1] == ']') {
				p++;
				g_string_append_c(out, *p);
			}
			continue;
		}
		if (in_class && *p == ']') {
			in_class = FALSE;
			g_string_append_c(out, *p);
			continue;
		}
		if (!in_class && *p == '(' && p[1] == '?' && p[2] == 'P' && p[3] == '<') {
			const gchar *end = strchr(p + 4, '>');
			if (end) {
				g_string_append_c(out, '(');
				p = end;
				continue;
			}
		}
		if (!in_class && *p == '(' && p[1] == '?' && p[2] == '<' && p[3] != '=' && p[3] != '!') {
			const gchar *end = strchr(p + 3, '>');
			if (end) {
				g_string_append_c(out, '(');
				p = end;
				continue;
			}
		}
		if (!in_class && *p == '(' && p[1] == '?' && p[2] == ':') {
			/* non-capturing group -> plain group (adds capture group) */
			g_string_append_c(out, '(');
			p += 2;
			continue;
		}
		if (!in_class && *p == '.' && !(flags & G_REGEX_DOTALL)) {
			g_string_append(out, "[^\n]");
			continue;
		}
		g_string_append_c(out, *p);
	}
	return g_string_free_and_steal(out);
}

GRegex *g_regex_new(const gchar *pattern, GRegexCompileFlags compile_options,
		    GRegexMatchFlags match_options, GError **error)
{
	if (!pattern) {
		if (error && !*error)
			g_set_error_literal(error, G_REGEX_ERROR, G_REGEX_ERROR_COMPILE,
					    "Pattern must not be NULL");
		return NULL;
	}
	(void)match_options;
	gchar *translated = dtk_regex_translate(pattern, compile_options);
	int cflags = REG_EXTENDED;
	if (compile_options & G_REGEX_CASELESS)
		cflags |= REG_ICASE;
	if (compile_options & G_REGEX_MULTILINE)
		cflags |= REG_NEWLINE;
	GRegex *regex = g_new0(GRegex, 1);
	regex->ref_count = 1;
	regex->pattern = g_strdup(pattern);
	regex->compile_flags = compile_options;
	regex->match_flags = match_options;
	dtk_regex_parse_named_groups(regex, pattern);
	int rc = regcomp(&regex->reg, translated, cflags);
	if (rc != 0) {
		char errbuf[256];
		regerror(rc, &regex->reg, errbuf, sizeof(errbuf));
		if (error && !*error)
			g_set_error(error, G_REGEX_ERROR, G_REGEX_ERROR_COMPILE,
				    "Error while compiling regular expression '%s': %s",
				    pattern, errbuf);
		g_free(translated);
		g_free(regex->pattern);
		for (gint i = 0; i < regex->n_named_groups; i++)
			g_free(regex->group_names[i]);
		g_free(regex->group_names);
		g_free(regex->group_indices);
		g_free(regex);
		return NULL;
	}
	regex->capture_count = (gint)regex->reg.re_nsub;
	g_free(translated);
	return regex;
}

GRegex *g_regex_ref(GRegex *regex)
{
	if (regex)
		__atomic_add_fetch(&regex->ref_count, 1, __ATOMIC_RELAXED);
	return regex;
}

void g_regex_unref(GRegex *regex)
{
	if (!regex)
		return;
	if (__atomic_sub_fetch(&regex->ref_count, 1, __ATOMIC_ACQ_REL) == 0) {
		regfree(&regex->reg);
		g_free(regex->pattern);
		for (gint i = 0; i < regex->n_named_groups; i++)
			g_free(regex->group_names[i]);
		g_free(regex->group_names);
		g_free(regex->group_indices);
		g_free(regex);
	}
}

const gchar *g_regex_get_pattern(const GRegex *regex)
{
	return regex ? regex->pattern : NULL;
}

gint g_regex_get_capture_count(const GRegex *regex)
{
	return regex ? regex->capture_count : 0;
}

static gchar *dtk_regex_escape(const gchar *string, gint length)
{
	if (!string)
		return NULL;
	if (length < 0)
		length = (gint)strlen(string);
	GString *out = g_string_new(NULL);
	for (gint i = 0; i < length; i++) {
		guchar c = (guchar)string[i];
		if (strchr("\\.^$|?*+()[]{}", c))
			g_string_append_c(out, '\\');
		g_string_append_c(out, (gchar)c);
	}
	return g_string_free_and_steal(out);
}

gchar *g_regex_escape_string(const gchar *string, gint length)
{
	return dtk_regex_escape(string, length);
}

gchar *g_regex_escape_nul(const gchar *string, gint length)
{
	return dtk_regex_escape(string, length);
}

static gint dtk_regex_exec(const GRegex *regex, const gchar *string, gsize len,
			   gsize offset, GRegexMatchFlags options, regmatch_t *matches)
{
	(void)len;
	int eflags = 0;
	if (options & G_REGEX_MATCH_NOTBOL)
		eflags |= REG_NOTBOL;
	if (options & G_REGEX_MATCH_NOTEOL)
		eflags |= REG_NOTEOL;
	if (offset > strlen(string))
		return REG_NOMATCH;
	const gchar *start = string + offset;
	return regexec(&regex->reg, start, 16, matches, eflags);
}

static GMatchInfo *dtk_match_info_new(GRegex *regex, const gchar *string, gsize len,
				      gint base_offset, const regmatch_t *matches,
				      gboolean matched, GRegexMatchFlags options)
{
	GMatchInfo *info = g_new0(GMatchInfo, 1);
	info->ref_count = 1;
	info->regex = g_regex_ref(regex);
	info->string = g_strndup(string, len);
	info->len = len;
	info->base_offset = base_offset;
	info->match_options = options;
	info->matched = matched;
	if (matched)
		memcpy(info->matches, matches, sizeof(info->matches));
	info->n_groups = regex->capture_count + 1;
	return info;
}

static gboolean dtk_regex_match_at(const GRegex *regex, const gchar *string, gsize len,
				   gint start_position, GRegexMatchFlags options,
				   regmatch_t *matches, gint *out_base)
{
	if (start_position < 0)
		start_position = 0;
	if ((gsize)start_position > len)
		return FALSE;
	gint rc = dtk_regex_exec(regex, string, len, (gsize)start_position, options, matches);
	if (rc != 0)
		return FALSE;
	/* Normalize offsets to be relative to the entire subject. */
	for (guint i = 0; i < G_N_ELEMENTS(((GMatchInfo *)0)->matches); i++) {
		if (matches[i].rm_so >= 0) {
			matches[i].rm_so += start_position;
			matches[i].rm_eo += start_position;
		}
	}
	if ((options & G_REGEX_MATCH_ANCHORED) || (regex->compile_flags & G_REGEX_ANCHORED)) {
		if (matches[0].rm_so != start_position)
			return FALSE;
	}
	*out_base = start_position;
	return TRUE;
}

gboolean g_regex_match_full(const GRegex *regex, const gchar *string, gssize string_len,
			    gint start_position, GRegexMatchFlags match_options,
			    GMatchInfo **match_info, GError **error)
{
	if (match_info)
		*match_info = NULL;
	if (!regex || !string) {
		if (error && !*error)
			g_set_error_literal(error, G_REGEX_ERROR, G_REGEX_ERROR_MATCH,
					    "Invalid arguments");
		return FALSE;
	}
	gsize len = string_len < 0 ? strlen(string) : (gsize)string_len;
	regmatch_t matches[16];
	gint base = 0;
	gboolean matched = dtk_regex_match_at(regex, string, len, start_position,
					      match_options, matches, &base);
	if (match_info)
		*match_info = dtk_match_info_new((GRegex *)regex, string, len, base,
						 matches, matched, match_options);
	return matched;
}

gboolean g_regex_match(const GRegex *regex, const gchar *string, GRegexMatchFlags match_options,
		       GMatchInfo **match_info)
{
	return g_regex_match_full(regex, string, -1, 0, match_options, match_info, NULL);
}

gboolean g_regex_match_simple(const gchar *pattern, const gchar *string,
			      GRegexCompileFlags compile_options,
			      GRegexMatchFlags match_options)
{
	GRegex *regex = g_regex_new(pattern, compile_options, match_options, NULL);
	if (!regex)
		return FALSE;
	gboolean matched = g_regex_match(regex, string, match_options, NULL);
	g_regex_unref(regex);
	return matched;
}

GRegex *g_match_info_get_regex(const GMatchInfo *match_info)
{
	return match_info ? match_info->regex : NULL;
}

const gchar *g_match_info_get_string(const GMatchInfo *match_info)
{
	return match_info ? match_info->string : NULL;
}

GMatchInfo *g_match_info_ref(GMatchInfo *match_info)
{
	if (match_info)
		__atomic_add_fetch(&match_info->ref_count, 1, __ATOMIC_RELAXED);
	return match_info;
}

void g_match_info_unref(GMatchInfo *match_info)
{
	if (!match_info)
		return;
	if (__atomic_sub_fetch(&match_info->ref_count, 1, __ATOMIC_ACQ_REL) == 0) {
		g_regex_unref(match_info->regex);
		g_free(match_info->string);
		g_free(match_info);
	}
}

void g_match_info_free(GMatchInfo *match_info)
{
	g_match_info_unref(match_info);
}

gboolean g_match_info_matches(const GMatchInfo *match_info)
{
	return match_info && match_info->matched;
}

gint g_match_info_get_match_count(const GMatchInfo *match_info)
{
	if (!match_info || !match_info->matched)
		return 0;
	gint count = 0;
	for (gint i = 0; i < match_info->n_groups && i < 16; i++)
		if (match_info->matches[i].rm_so >= 0)
			count++;
	return count;
}

gboolean g_match_info_is_partial_match(const GMatchInfo *match_info)
{
	(void)match_info;
	return FALSE;
}

gboolean g_match_info_next(GMatchInfo *match_info, GError **error)
{
	(void)error;
	if (!match_info) {
		return FALSE;
	}
	if (!match_info->matched || match_info->done) {
		match_info->matched = FALSE;
		return FALSE;
	}
	gsize next_pos;
	if (match_info->matches[0].rm_so == match_info->matches[0].rm_eo) {
		next_pos = (gsize)match_info->matches[0].rm_eo + 1;
	} else {
		next_pos = (gsize)match_info->matches[0].rm_eo;
	}
	if (next_pos > match_info->len) {
		match_info->matched = FALSE;
		match_info->done = TRUE;
		return FALSE;
	}
	regmatch_t matches[16];
	gint base = 0;
	gboolean matched = dtk_regex_match_at(match_info->regex, match_info->string,
					      match_info->len, (gint)next_pos,
					      match_info->match_options, matches, &base);
	match_info->matched = matched;
	match_info->done = !matched;
	if (matched)
		memcpy(match_info->matches, matches, sizeof(matches));
	return matched;
}

gboolean g_match_info_fetch_pos(const GMatchInfo *match_info, gint match_num, gint *start_pos,
				gint *end_pos)
{
	if (start_pos) *start_pos = -1;
	if (end_pos) *end_pos = -1;
	if (!match_info || !match_info->matched || match_num < 0 || match_num >= 16 ||
	    match_num > match_info->regex->capture_count)
		return FALSE;
	regmatch_t rm = match_info->matches[match_num];
	if (rm.rm_so < 0)
		return FALSE;
	/* Offsets are already absolute within match_info->string. */
	if (start_pos) *start_pos = (gint)rm.rm_so;
	if (end_pos) *end_pos = (gint)rm.rm_eo;
	return TRUE;
}

gchar *g_match_info_fetch(const GMatchInfo *match_info, gint match_num)
{
	gint start = -1, end = -1;
	if (!g_match_info_fetch_pos(match_info, match_num, &start, &end) || start < 0)
		return NULL;
	if ((gsize)end > match_info->len)
		end = (gint)match_info->len;
	return g_strndup(match_info->string + start, (gsize)(end - start));
}

gchar *g_match_info_fetch_named(const GMatchInfo *match_info, const gchar *name)
{
	if (!match_info || !match_info->regex || !name)
		return NULL;
	GRegex *re = match_info->regex;
	for (gint i = 0; i < re->n_named_groups; i++) {
		if (strcmp(re->group_names[i], name) == 0)
			return g_match_info_fetch(match_info, re->group_indices[i]);
	}
	return NULL;
}

gchar **g_match_info_fetch_all(const GMatchInfo *match_info)
{
	if (!match_info || !match_info->matched)
		return NULL;
	gint n = match_info->n_groups < 16 ? match_info->n_groups : 16;
	gchar **out = g_new0(gchar *, (gsize)n + 1);
	for (gint i = 0; i < n; i++)
		out[i] = g_match_info_fetch(match_info, i);
	return out;
}

static gchar *dtk_regex_replace_internal(const GRegex *regex, const gchar *string,
					 gssize string_len, gint start_position,
					 const gchar *replacement, gboolean literal,
					 GRegexMatchFlags match_options, GError **error)
{
	if (!regex || !string || !replacement) {
		if (error && !*error)
			g_set_error_literal(error, G_REGEX_ERROR, G_REGEX_ERROR_REPLACE,
					    "Invalid arguments");
		return NULL;
	}
	gsize len = string_len < 0 ? strlen(string) : (gsize)string_len;
	GString *out = g_string_new(NULL);
	if (start_position > 0 && (gsize)start_position <= len)
		g_string_append_len(out, string, (gsize)start_position);
	gsize pos = start_position < 0 ? 0 : (gsize)start_position;
	gboolean found_any = FALSE;
	while (pos <= len) {
		regmatch_t matches[16];
		gint base = 0;
		if (!dtk_regex_match_at(regex, string, len, (gint)pos, match_options,
					matches, &base)) {
			g_string_append_len(out, string + pos, len - pos);
			break;
		}
		found_any = TRUE;
		gsize mstart = (gsize)matches[0].rm_so;
		gsize mend = (gsize)matches[0].rm_eo;
		g_string_append_len(out, string + pos, mstart - pos);
		if (literal) {
			g_string_append(out, replacement);
		} else {
			for (const gchar *r = replacement; *r; r++) {
				if (*r == '\\' && r[1]) {
					const gchar *n = r + 1;
					if (*n >= '0' && *n <= '9') {
						gint g = *n - '0';
						if (g < 16 && matches[g].rm_so >= 0) {
							g_string_append_len(out,
								string + matches[g].rm_so,
								(gsize)(matches[g].rm_eo -
									matches[g].rm_so));
						} else if (g == 0) {
							g_string_append_len(out, string + mstart,
									    mend - mstart);
						}
						r++;
						continue;
					}
					switch (*n) {
					case 'n': g_string_append_c(out, '\n'); break;
					case 't': g_string_append_c(out, '\t'); break;
					case 'r': g_string_append_c(out, '\r'); break;
					case '\\': g_string_append_c(out, '\\'); break;
					default: g_string_append_c(out, *n); break;
					}
					r++;
				} else {
					g_string_append_c(out, *r);
				}
			}
		}
		if (mend == mstart) {
			if (mend < len)
				g_string_append_c(out, string[mend]);
			pos = mend + 1;
		} else {
			pos = mend;
		}
	}
	(void)found_any;
	return g_string_free_and_steal(out);
}

gchar *g_regex_replace(const GRegex *regex, const gchar *string, gssize string_len,
		       gint start_position, const gchar *replacement,
		       GRegexMatchFlags match_options, GError **error)
{
	return dtk_regex_replace_internal(regex, string, string_len, start_position,
					  replacement, FALSE, match_options, error);
}

gchar *g_regex_replace_literal(const GRegex *regex, const gchar *string, gssize string_len,
			       gint start_position, const gchar *replacement,
			       GRegexMatchFlags match_options, GError **error)
{
	return dtk_regex_replace_internal(regex, string, string_len, start_position,
					  replacement, TRUE, match_options, error);
}

gchar **g_regex_split_full(const GRegex *regex, const gchar *string, gssize string_len,
			   gint start_position, GRegexMatchFlags match_options,
			   gint max_tokens, GError **error)
{
	if (!regex || !string) {
		if (error && !*error)
			g_set_error_literal(error, G_REGEX_ERROR, G_REGEX_ERROR_MATCH,
					    "Invalid arguments");
		return NULL;
	}
	gsize len = string_len < 0 ? strlen(string) : (gsize)string_len;
	GPtrArray *parts = g_ptr_array_new_with_free_func(g_free);
	gsize pos = start_position < 0 ? 0 : (gsize)start_position;
	if (max_tokens <= 0)
		max_tokens = G_MAXINT;
	while (pos <= len && (gint)parts->len < max_tokens - 1) {
		regmatch_t matches[16];
		gint base = 0;
		if (!dtk_regex_match_at(regex, string, len, (gint)pos, match_options,
					matches, &base)) {
			break;
		}
		gsize mstart = (gsize)matches[0].rm_so;
		gsize mend = (gsize)matches[0].rm_eo;
		g_ptr_array_add(parts, g_strndup(string + pos, mstart - pos));
		if (mend == mstart) {
			if (mend == len) {
				pos = mend + 1;
				break;
			}
			/* empty match: split at current position and advance */
			pos = mend + 1;
		} else {
			pos = mend;
		}
	}
	if (pos <= len)
		g_ptr_array_add(parts, g_strndup(string + pos, len - pos));
	guint n = parts->len;
	gchar **out = g_new0(gchar *, n + 1);
	for (guint i = 0; i < n; i++)
		out[i] = g_strdup(parts->pdata[i]);
	g_ptr_array_unref(parts);
	return out;
}

gchar **g_regex_split(const GRegex *regex, const gchar *string, GRegexMatchFlags match_options)
{
	return g_regex_split_full(regex, string, -1, 0, match_options, 0, NULL);
}

gchar **g_regex_split_simple(const gchar *pattern, const gchar *string,
			     GRegexCompileFlags compile_options,
			     GRegexMatchFlags match_options)
{
	GRegex *regex = g_regex_new(pattern, compile_options, match_options, NULL);
	if (!regex)
		return NULL;
	gchar **parts = g_regex_split(regex, string, match_options);
	g_regex_unref(regex);
	return parts;
}
