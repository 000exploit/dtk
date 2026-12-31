/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — global helpers.
 */
#ifndef __VTE_GLOBALS_H__
#define __VTE_GLOBALS_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <glib.h>
#include "vteenums.h"
#include "vtemacros.h"

G_BEGIN_DECLS

/**
 * SECTION:vteglobals
 * @title: Global utilities
 * @short_description: User shell and feature discovery helpers
 *
 * Helpers for discovering the login shell and the optional features built
 * into the library.
 */

/**
 * vte_get_user_shell:
 *
 * Returns the user's login shell from the password database, falling back
 * to $SHELL and "/bin/sh".
 *
 * Returns: (transfer full): a newly allocated shell path
 */
_VTE_PUBLIC char *vte_get_user_shell(void) _VTE_CXX_NOEXCEPT;

/**
 * vte_get_features:
 *
 * Returns a comma-separated string describing enabled optional features.
 * DTK builds report an empty string because no optional VTE features are
 * compiled in.
 *
 * Returns: (transfer none): a static feature string
 */
_VTE_PUBLIC const char *vte_get_features(void) _VTE_CXX_NOEXCEPT;

/**
 * vte_get_feature_flags:
 *
 * Returns the bitmask of optional features compiled into the library.
 *
 * Returns: a #VteFeatureFlags mask (always 0 in DTK)
 */
_VTE_PUBLIC VteFeatureFlags vte_get_feature_flags(void) _VTE_CXX_NOEXCEPT;

_VTE_PUBLIC void vte_set_test_flags(guint64 flags) _VTE_CXX_NOEXCEPT;
_VTE_PUBLIC guint64 vte_get_test_flags(void) _VTE_CXX_NOEXCEPT;

/**
 * VTE_TERMPROP_NAME_PREFIX:
 *
 * Prefix required for names installed with vte_install_termprop().
 */
#define VTE_TERMPROP_NAME_PREFIX "vte.ext."

/**
 * VTE_TERMPROP_CURRENT_DIRECTORY_URI:
 *
 * The current directory URI termprop set by OSC 7.
 */
#define VTE_TERMPROP_CURRENT_DIRECTORY_URI "vte.cwd"
/**
 * VTE_TERMPROP_CURRENT_FILE_URI:
 *
 * The current file URI termprop set by OSC 6.
 */
#define VTE_TERMPROP_CURRENT_FILE_URI "vte.cwf"
/**
 * VTE_TERMPROP_XTERM_TITLE:
 *
 * The xterm window title termprop set by OSC 0/2.
 */
#define VTE_TERMPROP_XTERM_TITLE "xterm.title"
#define VTE_TERMPROP_CONTAINER_NAME "vte.container.name"
#define VTE_TERMPROP_CONTAINER_RUNTIME "vte.container.runtime"
#define VTE_TERMPROP_CONTAINER_UID "vte.container.uid"
#define VTE_TERMPROP_SHELL_PRECMD "vte.shell.precmd"
#define VTE_TERMPROP_SHELL_PREEXEC "vte.shell.preexec"
#define VTE_TERMPROP_SHELL_POSTEXEC "vte.shell.postexec"
#define VTE_TERMPROP_PROGRESS_HINT "vte.progress.hint"
#define VTE_TERMPROP_PROGRESS_VALUE "vte.progress.value"
#define VTE_TERMPROP_ICON_COLOR "vte.icon.color"
#define VTE_TERMPROP_ICON_IMAGE "vte.icon.image"

_VTE_PUBLIC int vte_install_termprop(const char *name, VtePropertyType type,
				     VtePropertyFlags flags) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC int vte_install_termprop_alias(const char *name,
					   const char *target_name) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC const char **vte_get_termprops(gsize *length) _VTE_CXX_NOEXCEPT
	G_GNUC_MALLOC;
_VTE_PUBLIC gboolean vte_query_termprop(const char *name, const char **resolved_name,
					int *prop, VtePropertyType *type,
					VtePropertyFlags *flags) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_query_termprop_by_id(int prop, const char **name,
					      VtePropertyType *type,
					      VtePropertyFlags *flags) _VTE_CXX_NOEXCEPT;

G_END_DECLS

#endif /* __VTE_GLOBALS_H__ */
