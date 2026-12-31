/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * VteRegex — PCRE2-backed regular expressions for terminal matching/search.
 *
 * PCRE2 is optional: without HAVE_PCRE2 the constructors fail with
 * VTE_REGEX_ERROR_NOT_SUPPORTED and matching/search are no-ops.
 */
#include "vte-private.h"

#ifdef HAVE_PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#endif

struct _VteRegex {
	gint refcount;
	guint32 compile_flags;
	gboolean for_search;
	gboolean jited;
#ifdef HAVE_PCRE2
	pcre2_code *code;
#endif
};

static void vte_regex_free(VteRegex *regex)
{
	if (!regex)
		return;
#ifdef HAVE_PCRE2
	if (regex->code)
		pcre2_code_free(regex->code);
#endif
	g_free(regex);
}

VteRegex *vte_regex_ref(VteRegex *regex)
{
	g_return_val_if_fail(regex != NULL, NULL);
	g_atomic_int_inc(&regex->refcount);
	return regex;
}

VteRegex *vte_regex_unref(VteRegex *regex)
{
	g_return_val_if_fail(regex != NULL, NULL);
	if (g_atomic_int_dec_and_test(&regex->refcount))
		vte_regex_free(regex);
	return NULL;
}

static gpointer regex_boxed_copy(gpointer src)
{
	return vte_regex_ref((VteRegex *)src);
}

static void regex_boxed_free(gpointer data)
{
	vte_regex_unref((VteRegex *)data);
}

GType vte_regex_get_type(void)
{
	static GType type;
	if (!type)
		type = g_boxed_type_register_static("VteRegex", regex_boxed_copy,
						    regex_boxed_free);
	return type;
}

GQuark vte_regex_error_quark(void)
{
	return g_quark_from_static_string("vte-regex-error-quark");
}

#ifdef HAVE_PCRE2
static gboolean set_pcre_error(int errcode, GError **error)
{
	if (!error)
		return FALSE;
	PCRE2_UCHAR8 buf[256];
	int n = pcre2_get_error_message(errcode, buf, sizeof(buf));
	if (n >= 0)
		g_set_error_literal(error, VTE_REGEX_ERROR, errcode, (const char *)buf);
	else
		g_set_error_literal(error, VTE_REGEX_ERROR, errcode,
				    "PCRE2 regular expression error");
	return FALSE;
}
#endif

static VteRegex *regex_new(gboolean for_search, const char *pattern, gssize pattern_length,
			   guint32 flags, guint32 extra_flags, gsize *error_offset,
			   GError **error)
{
	g_return_val_if_fail(pattern != NULL, NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	if (error_offset)
		*error_offset = 0;
#ifdef HAVE_PCRE2
	size_t len = pattern_length < 0 ? strlen(pattern) : (size_t)pattern_length;
	pcre2_compile_context *ctx = NULL;
	if (extra_flags) {
		ctx = pcre2_compile_context_create(NULL);
		if (ctx)
			pcre2_set_compile_extra_options(ctx, extra_flags);
	}
	int errcode = 0;
	PCRE2_SIZE erroffset = 0;
	uint32_t compile_flags = flags | PCRE2_UTF | PCRE2_NEVER_BACKSLASH_C |
				 PCRE2_USE_OFFSET_LIMIT;
	if (flags & PCRE2_UTF)
		compile_flags |= PCRE2_NO_UTF_CHECK;
	pcre2_code *code = pcre2_compile((PCRE2_SPTR)pattern, len, compile_flags,
					 &errcode, &erroffset, ctx);
	if (ctx)
		pcre2_compile_context_free(ctx);
	if (!code) {
		if (error_offset)
			*error_offset = (gsize)erroffset;
		if (error) {
			set_pcre_error(errcode, error);
			g_prefix_error(error,
				       "Failed to compile pattern to regex at offset %" G_GSIZE_FORMAT ":",
				       (gsize)erroffset);
		}
		return NULL;
	}
	VteRegex *regex = g_new0(VteRegex, 1);
	regex->refcount = 1;
	regex->compile_flags = flags;
	regex->for_search = for_search;
	regex->code = code;
	return regex;
#else
	(void)for_search;
	(void)pattern_length;
	(void)flags;
	(void)extra_flags;
	if (error)
		g_set_error_literal(error, VTE_REGEX_ERROR, VTE_REGEX_ERROR_NOT_SUPPORTED,
				    "VTE was built without PCRE2 support");
	return NULL;
#endif
}

VteRegex *vte_regex_new_for_match_full(const char *pattern, gssize pattern_length,
				       guint32 flags, guint32 extra_flags,
				       gsize *error_offset, GError **error)
{
	return regex_new(FALSE, pattern, pattern_length, flags, extra_flags, error_offset,
			 error);
}

VteRegex *vte_regex_new_for_match(const char *pattern, gssize pattern_length, guint32 flags,
				  GError **error)
{
	return regex_new(FALSE, pattern, pattern_length, flags, 0, NULL, error);
}

VteRegex *vte_regex_new_for_search_full(const char *pattern, gssize pattern_length,
					guint32 flags, guint32 extra_flags,
					gsize *error_offset, GError **error)
{
	return regex_new(TRUE, pattern, pattern_length, flags, extra_flags, error_offset,
			 error);
}

VteRegex *vte_regex_new_for_search(const char *pattern, gssize pattern_length,
				   guint32 flags, GError **error)
{
	return regex_new(TRUE, pattern, pattern_length, flags, 0, NULL, error);
}

gboolean vte_regex_jit(VteRegex *regex, guint32 flags, GError **error)
{
	g_return_val_if_fail(regex != NULL, FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
#ifdef HAVE_PCRE2
	int r = pcre2_jit_compile(regex->code, flags);
	if (r == PCRE2_ERROR_JIT_BADOPTION || r == 0) {
		regex->jited = r == 0;
		return TRUE;
	}
	return set_pcre_error(r, error);
#else
	(void)flags;
	if (error)
		g_set_error_literal(error, VTE_REGEX_ERROR, VTE_REGEX_ERROR_NOT_SUPPORTED,
				    "VTE was built without PCRE2 support");
	return FALSE;
#endif
}

char *vte_regex_substitute(VteRegex *regex, const char *subject, const char *replacement,
			   guint32 flags, GError **error)
{
	g_return_val_if_fail(regex != NULL, NULL);
	g_return_val_if_fail(subject != NULL, NULL);
	g_return_val_if_fail(replacement != NULL, NULL);
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	if (flags & (PCRE2_SUBSTITUTE_OVERFLOW_LENGTH | PCRE2_SUBSTITUTE_MATCHED))
		return NULL;
#ifdef HAVE_PCRE2
	size_t outlen = 2048;
	PCRE2_SIZE out_size = outlen;
	PCRE2_UCHAR *out = NULL;
	for (int attempt = 0; attempt < 8; attempt++) {
		g_free(out);
		out = g_malloc(out_size + 1);
		outlen = out_size;
		int r = pcre2_substitute(regex->code, (PCRE2_SPTR)subject, strlen(subject), 0,
					 flags | PCRE2_SUBSTITUTE_OVERFLOW_LENGTH, NULL,
					 NULL, (PCRE2_SPTR)replacement, strlen(replacement),
					 out, &outlen);
		if (r == PCRE2_ERROR_NOMEMORY) {
			out_size = outlen + 1;
			continue;
		}
		if (r < 0) {
			g_free(out);
			set_pcre_error(r, error);
			return NULL;
		}
		out[outlen] = '\0';
		return (char *)out;
	}
	g_free(out);
	if (error)
		g_set_error_literal(error, VTE_REGEX_ERROR, PCRE2_ERROR_NOMEMORY, "Output too large");
	return NULL;
#else
	(void)flags;
	if (error)
		g_set_error_literal(error, VTE_REGEX_ERROR, VTE_REGEX_ERROR_NOT_SUPPORTED,
				    "VTE was built without PCRE2 support");
	return NULL;
#endif
}

/* Internal helpers (not exported). */
gboolean vte_regex_is_search(const VteRegex *regex)
{
	return regex && regex->for_search;
}

void *vte_regex_get_code(const VteRegex *regex)
{
#ifdef HAVE_PCRE2
	return regex ? regex->code : NULL;
#else
	(void)regex;
	return NULL;
#endif
}
