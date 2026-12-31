/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* PCRE2 regex wrapper with GtkSourceView start-reference resolution. */
#include "gtksource-private.h"
#include <string.h>

struct _SvRegex {
	int ref_count;
	char *pattern;
	guint flags;
	guint anchored:1;
	guint resolved:1;
	pcre2_code *code;
	pcre2_match_data *match_data;
	const char *last_text;
	gsize last_len;
	int n_subpatterns;
};

gboolean sv_regex_has_start_ref(const char *pattern)
{
	if (!pattern)
		return FALSE;
	const char *p = pattern;
	while ((p = strstr(p, "\\%{"))) {
		const char *q = p;
		gsize slashes = 0;
		while (q > pattern && q[-1] == '\\') { slashes++; q--; }
		if (slashes % 2 == 0) {
			const char *end = strchr(p + 3, '}');
			if (end) {
				const char *at = memchr(p + 3, '@', (gsize)(end - (p + 3)));
				if (at) {
					if (((end - at) == 6) && strncmp(at, "@start", 6) == 0)
						return TRUE;
				}
				p = end + 1;
				continue;
			}
		}
		p += 3;
	}
	return FALSE;
}

static void sv_regex_compile(SvRegex *re)
{
	re->code = NULL;
	re->match_data = NULL;
	re->n_subpatterns = 0;
	pcre2_compile_context *ctx = pcre2_compile_context_create(NULL);
	pcre2_set_newline(ctx, PCRE2_NEWLINE_LF);
	int errnum = 0;
	PCRE2_SIZE erroff = 0;
	uint32_t opts = PCRE2_UTF | PCRE2_UCP | PCRE2_DUPNAMES;
	if (re->anchored)
		opts |= PCRE2_ANCHORED;
	re->code = pcre2_compile((PCRE2_SPTR)re->pattern, PCRE2_ZERO_TERMINATED, opts,
				 &errnum, &erroff, ctx);
	pcre2_compile_context_free(ctx);
	if (!re->code) {
		/* Retry without DUPNAMES in case the pattern uses duplicate names
		 * with a different option; upstream only sets it on request. */
		ctx = pcre2_compile_context_create(NULL);
		pcre2_set_newline(ctx, PCRE2_NEWLINE_LF);
		opts = PCRE2_UTF | PCRE2_UCP;
		if (re->anchored) opts |= PCRE2_ANCHORED;
		re->code = pcre2_compile((PCRE2_SPTR)re->pattern, PCRE2_ZERO_TERMINATED, opts,
					 &errnum, &erroff, ctx);
		pcre2_compile_context_free(ctx);
	}
	if (re->code) {
		re->match_data = pcre2_match_data_create_from_pattern(re->code, NULL);
		uint32_t cc = 0;
		pcre2_pattern_info(re->code, PCRE2_INFO_CAPTURECOUNT, &cc);
		re->n_subpatterns = (int)cc;
		re->resolved = 1;
	}
}

SvRegex *sv_regex_new(const char *pattern, guint flags, gboolean anchored, GError **error)
{
	g_return_val_if_fail(pattern != NULL, NULL);
	SvRegex *re = g_new0(SvRegex, 1);
	re->ref_count = 1;
	re->pattern = g_strdup(pattern);
	re->flags = flags;
	re->anchored = anchored ? 1 : 0;
	if (sv_regex_has_start_ref(pattern)) {
		re->resolved = 0;
		return re;
	}
	sv_regex_compile(re);
	if (!re->code) {
		if (error && !*error)
			g_set_error_literal(error, G_REGEX_ERROR, G_REGEX_ERROR_COMPILE,
					    "failed to compile regex");
		re->ref_count = 0;
		sv_regex_unref(re);
		return NULL;
	}
	return re;
}

SvRegex *sv_regex_ref(SvRegex *regex)
{
	if (regex)
		regex->ref_count++;
	return regex;
}

void sv_regex_unref(SvRegex *regex)
{
	if (!regex || --regex->ref_count > 0)
		return;
	if (regex->match_data)
		pcre2_match_data_free(regex->match_data);
	if (regex->code)
		pcre2_code_free(regex->code);
	g_free(regex->pattern);
	g_free(regex);
}

gboolean sv_regex_is_resolved(SvRegex *regex)
{
	return regex && regex->resolved;
}

const char *sv_regex_get_pattern(SvRegex *regex)
{
	return regex ? regex->pattern : "";
}

static void append_pcre_quoted(GString *out, const char *s)
{
	for (const char *p = s; *p; p++) {
		unsigned char c = (unsigned char)*p;
		if (strchr("\\^$.*+?()[]{}|", c))
			g_string_append_c(out, '\\');
		g_string_append_c(out, (char)c);
	}
}

static char *expand_start_refs(const char *pattern, SvRegex *start_regex, const char *matched_text)
{
	GString *out = g_string_new(NULL);
	const char *p = pattern;
	while (*p) {
		const char *hit = strstr(p, "\\%{");
		if (!hit) {
			g_string_append(out, p);
			break;
		}
		gsize slashes = 0;
		const char *q = hit;
		while (q > p && q[-1] == '\\') { slashes++; q--; }
		const char *end = strchr(hit + 3, '}');
		if (!end) {
			g_string_append(out, p);
			break;
		}
		if (slashes % 2 == 1) {
			g_string_append_len(out, p, (gssize)(end + 1 - p));
			p = end + 1;
			continue;
		}
		const char *at = memchr(hit + 3, '@', (gssize)(end - (hit + 3)));
		if (!at || strncmp(at, "@start", 6) != 0 || at + 6 != end) {
			g_string_append_len(out, p, (gssize)(end + 1 - p));
			p = end + 1;
			continue;
		}
		/* Copy everything before the active backslash, then substitute. */
		g_string_append_len(out, p, (gssize)(hit - p));
		char *name = g_strndup(hit + 3, (gsize)(at - (hit + 3)));
		char *subst = NULL;
		if (name[0] >= '0' && name[0] <= '9')
			subst = sv_regex_fetch(start_regex, atoi(name));
		else {
			int idx = pcre2_substring_number_from_name(start_regex->code,
								   (PCRE2_SPTR)name);
			if (idx >= 0)
				subst = sv_regex_fetch(start_regex, idx);
		}
		if (subst)
			append_pcre_quoted(out, subst);
		else
			g_string_append(out, "(?:)");
		g_free(subst);
		g_free(name);
		p = end + 1;
		(void)matched_text;
	}
	return g_string_free(out, FALSE);
}

SvRegex *sv_regex_resolve(SvRegex *regex, SvRegex *start_regex, const char *matched_text)
{
	if (!regex || regex->resolved || !start_regex)
		return sv_regex_ref(regex);
	char *expanded = expand_start_refs(regex->pattern, start_regex, matched_text);
	SvRegex *res = sv_regex_new(expanded, regex->flags, regex->anchored, NULL);
	if (!res || !res->resolved) {
		sv_regex_unref(res);
		res = sv_regex_new("(?!)", 0, FALSE, NULL);
	}
	g_free(expanded);
	return res;
}

gboolean sv_regex_match(SvRegex *regex, const char *text, int byte_len, int byte_pos)
{
	if (!regex || !regex->resolved || !regex->code)
		return FALSE;
	if (byte_pos < 0) byte_pos = 0;
	if (byte_pos > byte_len) return FALSE;
	regex->last_text = text;
	regex->last_len = (gsize)byte_len;
	int rc = pcre2_match(regex->code, (PCRE2_SPTR)text, (PCRE2_SIZE)byte_len,
			     (PCRE2_SIZE)byte_pos, 0, regex->match_data, NULL);
	return rc >= 0;
}

void sv_regex_fetch_pos_bytes(SvRegex *regex, int num, int *start_pos, int *end_pos)
{
	int s = -1, e = -1;
	if (regex && regex->resolved && regex->match_data && num >= 0) {
		PCRE2_SIZE *ov = pcre2_get_ovector_pointer(regex->match_data);
		uint32_t pairs = pcre2_get_ovector_count(regex->match_data);
		if ((uint32_t)num < pairs && ov[num * 2] != PCRE2_UNSET) {
			s = (int)ov[num * 2];
			e = (int)ov[num * 2 + 1];
		}
	}
	if (start_pos) *start_pos = s;
	if (end_pos) *end_pos = e;
}

void sv_regex_fetch_pos(SvRegex *regex, const char *text, int num, int *start_pos, int *end_pos)
{
	int bs = -1, be = -1;
	sv_regex_fetch_pos_bytes(regex, num, &bs, &be);
	if (bs < 0) {
		if (start_pos) *start_pos = -1;
		if (end_pos) *end_pos = -1;
		return;
	}
	if (start_pos)
		*start_pos = (int)g_utf8_strlen(text, bs);
	if (end_pos)
		*end_pos = (int)g_utf8_strlen(text, be);
}

void sv_regex_fetch_named_pos(SvRegex *regex, const char *text, const char *name,
			      int *start_pos, int *end_pos)
{
	int num = -1;
	if (regex && regex->resolved && regex->code && name)
		num = pcre2_substring_number_from_name(regex->code, (PCRE2_SPTR)name);
	if (num < 0) {
		if (start_pos) *start_pos = -1;
		if (end_pos) *end_pos = -1;
		return;
	}
	sv_regex_fetch_pos(regex, text, num, start_pos, end_pos);
}

char *sv_regex_fetch(SvRegex *regex, int num)
{
	int bs = -1, be = -1;
	sv_regex_fetch_pos_bytes(regex, num, &bs, &be);
	if (bs < 0 || be < 0 || !regex->last_text)
		return NULL;
	if ((gsize)be > regex->last_len)
		return NULL;
	return g_strndup(regex->last_text + bs, (gsize)(be - bs));
}
