/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — regular expressions for matching/searching.
 */
#ifndef __VTE_REGEX_H__
#define __VTE_REGEX_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <glib.h>
#include <stdint.h>

#include "vtemacros.h"
#include "vteenums.h"

G_BEGIN_DECLS

/**
 * VteRegex:
 *
 * A compiled PCRE2 regular expression for terminal matching or searching.
 */
typedef struct _VteRegex VteRegex;

/**
 * VTE_TYPE_REGEX:
 *
 * Gets the #GType of #VteRegex.
 */
#define VTE_TYPE_REGEX (vte_regex_get_type())

/**
 * VTE_REGEX_FLAGS_DEFAULT:
 *
 * Default compile flags used for VTE regular expressions.
 */
#define VTE_REGEX_FLAGS_DEFAULT (0x00080000u | 0x40000000u | 0x00100000u)

/**
 * VTE_REGEX_ERROR:
 *
 * Error domain for #VteRegex operations.
 */
#define VTE_REGEX_ERROR (vte_regex_error_quark())

/**
 * vte_regex_get_type:
 *
 * Returns: the #GType of #VteRegex
 */
_VTE_PUBLIC GType vte_regex_get_type(void);

/**
 * vte_regex_error_quark:
 *
 * Returns: the #VteRegex error #GQuark
 */
_VTE_PUBLIC GQuark vte_regex_error_quark(void);

_VTE_PUBLIC VteRegex *vte_regex_ref(VteRegex *regex) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC VteRegex *vte_regex_unref(VteRegex *regex) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_regex_new_for_match:
 * @pattern: PCRE2 pattern
 * @pattern_length: length in bytes, or -1 for NUL-terminated
 * @flags: PCRE2 compile flags
 * @error: return location for a #GError, or %NULL
 *
 * Compiles a regular expression for use with vte_terminal_match_add_regex().
 *
 * Returns: (transfer full) (nullable): a new #VteRegex, or %NULL on error
 */
_VTE_PUBLIC VteRegex *vte_regex_new_for_match(const char *pattern, gssize pattern_length,
					      guint32 flags,
					      GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC VteRegex *vte_regex_new_for_match_full(const char *pattern,
						   gssize pattern_length, guint32 flags,
						   guint32 extra_flags, gsize *error_offset,
						   GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_regex_new_for_search:
 * @pattern: PCRE2 pattern
 * @pattern_length: length in bytes, or -1 for NUL-terminated
 * @flags: PCRE2 compile flags
 * @error: return location for a #GError, or %NULL
 *
 * Compiles a regular expression for use with vte_terminal_search_set_regex().
 *
 * Returns: (transfer full) (nullable): a new #VteRegex, or %NULL on error
 */
_VTE_PUBLIC VteRegex *vte_regex_new_for_search(const char *pattern, gssize pattern_length,
					       guint32 flags,
					       GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC VteRegex *vte_regex_new_for_search_full(const char *pattern,
						    gssize pattern_length, guint32 flags,
						    guint32 extra_flags, gsize *error_offset,
						    GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_regex_jit:
 * @regex: a #VteRegex
 * @flags: PCRE2 JIT flags, or 0
 * @error: return location for a #GError, or %NULL
 *
 * Requests JIT compilation of @regex.
 *
 * Returns: %TRUE on success (or when JIT is unavailable)
 */
_VTE_PUBLIC gboolean vte_regex_jit(VteRegex *regex, guint32 flags,
				   GError **error) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_regex_substitute:
 * @regex: a #VteRegex
 * @subject: subject string
 * @replacement: replacement string
 * @flags: PCRE2 substitute flags
 * @error: return location for a #GError, or %NULL
 *
 * Substitutes matches of @regex in @subject.
 *
 * Returns: (transfer full) (nullable): the substituted string, or %NULL
 */
_VTE_PUBLIC char *vte_regex_substitute(VteRegex *regex, const char *subject,
				       const char *replacement, guint32 flags,
				       GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2, 3) G_GNUC_MALLOC;

G_DEFINE_AUTOPTR_CLEANUP_FUNC(VteRegex, vte_regex_unref)

G_END_DECLS

#endif /* __VTE_REGEX_H__ */
