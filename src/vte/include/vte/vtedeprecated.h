/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — deprecated libvte entry points still emitted
 * as symbols for source compatibility.
 */
#ifndef __VTE_DEPRECATED_H__
#define __VTE_DEPRECATED_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include "vtemacros.h"
#include "vteenums.h"
#include "vteterminal.h"

/**
 * SECTION:vtedeprecated
 * @title: Deprecated API
 * @short_description: Deprecated libvte entry points
 *
 * Deprecated libvte entry points retained as symbols for source
 * compatibility. New code should use the non-deprecated replacements
 * documented on each function.
 */

G_BEGIN_DECLS

#if !defined(VTE_DISABLE_DEPRECATION_WARNINGS) && !defined(VTE_COMPILATION)
#define _VTE_DEPRECATED G_DEPRECATED
#else
#define _VTE_DEPRECATED
#endif

/**
 * VteSelectionFunc:
 * @terminal: a #VteTerminal
 * @column: logical column
 * @row: row relative to the screen top (negative for scrollback)
 * @data: user data
 *
 * Predicate used by the deprecated text extraction functions.
 *
 * Returns: %TRUE to include the cell
 */
typedef gboolean (*VteSelectionFunc)(VteTerminal *terminal, glong column, glong row,
				     gpointer data) _VTE_GNUC_NONNULL(1);

/**
 * VteCharAttributes:
 * @row: row of the character
 * @column: logical column of the character
 * @fore: foreground color components
 * @back: background color components
 * @underline: whether the character is underlined
 * @strikethrough: whether the character is struck through
 * @columns: number of columns occupied by the character
 *
 * Per-character attributes for the deprecated text extraction APIs. DTK
 * uses a lightweight inline color struct because it has no Pango dependency.
 */
typedef struct _VteCharAttributes VteCharAttributes;
struct _VteCharAttributes {
	long row;
	long column;
	struct {
		guint16 red;
		guint16 green;
		guint16 blue;
	} fore, back;
	guint underline : 1;
	guint strikethrough : 1;
	guint columns : 4;
};

/**
 * vte_terminal_spawn_sync:
 * @terminal: a #VteTerminal
 * @pty_flags: #VtePtyFlags
 * @working_directory: (nullable): child working directory, or %NULL
 * @argv: (array zero-terminated=1): program and arguments
 * @envv: (nullable) (array zero-terminated=1): environment additions
 * @spawn_flags: #GSpawnFlags plus VTE_SPAWN_* bits
 * @child_setup: (nullable): extra child setup callback
 * @child_setup_data: data for @child_setup
 * @child_pid: (out) (optional): return location for the PID
 * @cancellable: (nullable): optional #GCancellable
 * @error: return location for a #GError, or %NULL
 *
 * Synchronous wrapper around vte_terminal_spawn_async().
 *
 * Returns: %TRUE on success
 *
 * Deprecated: 0.48: use vte_terminal_spawn_async().
 */
_VTE_DEPRECATED
_VTE_PUBLIC gboolean vte_terminal_spawn_sync(VteTerminal *terminal, VtePtyFlags pty_flags,
					     const char *working_directory, char **argv,
					     char **envv, GSpawnFlags spawn_flags,
					     GSpawnChildSetupFunc child_setup,
					     gpointer child_setup_data, GPid *child_pid,
					     GCancellable *cancellable,
					     GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 4);

/**
 * vte_terminal_copy_clipboard:
 * @terminal: a #VteTerminal
 *
 * Copies the selection as plain text to the clipboard.
 *
 * Deprecated: 0.50: use vte_terminal_copy_clipboard_format().
 */
_VTE_DEPRECATED
_VTE_PUBLIC void vte_terminal_copy_clipboard(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_pty_close:
 * @pty: a #VtePty
 *
 * Closes the PTY master descriptor immediately.
 *
 * Deprecated: 0.42: unref the object instead.
 */
_VTE_DEPRECATED
_VTE_PUBLIC void vte_pty_close(VtePty *pty) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_icon_title:
 * @terminal: a #VteTerminal
 *
 * Returns the icon title reported via OSC 1.
 *
 * Returns: (transfer none) (nullable): the icon title
 *
 * Deprecated: 0.54: icon title handling is obsolete.
 */
_VTE_DEPRECATED
_VTE_PUBLIC const char *vte_terminal_get_icon_title(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_encoding:
 * @terminal: a #VteTerminal
 * @codeset: character set name
 * @error: return location for a #GError, or %NULL
 *
 * DTK only supports UTF-8. Returns %TRUE for "UTF-8"/"utf-8" and fails with
 * %G_IO_ERROR_NOT_SUPPORTED otherwise.
 *
 * Returns: %TRUE if the encoding was accepted
 *
 * Deprecated: 0.56: use UTF-8 only.
 */
_VTE_DEPRECATED
_VTE_PUBLIC gboolean vte_terminal_set_encoding(VteTerminal *terminal, const char *codeset,
					       GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);

/**
 * vte_terminal_get_encoding:
 * @terminal: a #VteTerminal
 *
 * Returns the active encoding name (always "UTF-8").
 *
 * Returns: (transfer none): "UTF-8"
 *
 * Deprecated: 0.56.
 */
_VTE_DEPRECATED
_VTE_PUBLIC const char *vte_terminal_get_encoding(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_text:
 * @terminal: a #VteTerminal
 * @is_selected: (nullable): selection predicate, or %NULL
 * @user_data: data for @is_selected
 * @attributes: (nullable): optional #GArray of #VteCharAttributes
 *
 * Extracts the visible terminal text. In DTK @is_selected is honored as a
 * row/column filter when non-%NULL, and @attributes, when non-%NULL, must be
 * a #GArray of #VteCharAttributes which is filled with per-byte attributes.
 *
 * Returns: (transfer full) (nullable): newly allocated text, or %NULL
 *
 * Deprecated: 0.76: use vte_terminal_get_text_format().
 */
_VTE_DEPRECATED
_VTE_PUBLIC char *vte_terminal_get_text(VteTerminal *terminal, VteSelectionFunc is_selected,
					gpointer user_data, GArray *attributes) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_get_text_range:
 * @terminal: a #VteTerminal
 * @start_row: first row
 * @start_col: first column
 * @end_row: boundary row
 * @end_col: boundary column
 * @is_selected: (nullable): selection predicate, or %NULL
 * @user_data: data for @is_selected
 * @attributes: (nullable): optional #GArray of #VteCharAttributes
 *
 * Deprecated range extraction; forwards to the range writer.
 *
 * Returns: (transfer full) (nullable): newly allocated text, or %NULL
 *
 * Deprecated: 0.76: use vte_terminal_get_text_range_format().
 */
_VTE_DEPRECATED
_VTE_PUBLIC char *vte_terminal_get_text_range(VteTerminal *terminal, glong start_row,
					      glong start_col, glong end_row, glong end_col,
					      VteSelectionFunc is_selected, gpointer user_data,
					      GArray *attributes) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_get_text_include_trailing_spaces:
 * @terminal: a #VteTerminal
 * @is_selected: (nullable): selection predicate, or %NULL
 * @user_data: data for @is_selected
 * @attributes: (nullable): optional attribute array
 *
 * Deprecated alias of vte_terminal_get_text().
 *
 * Returns: (transfer full) (nullable): newly allocated text, or %NULL
 *
 * Deprecated: 0.56.
 */
_VTE_DEPRECATED
_VTE_PUBLIC char *vte_terminal_get_text_include_trailing_spaces(VteTerminal *terminal,
								VteSelectionFunc is_selected,
								gpointer user_data,
								GArray *attributes)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_set_rewrap_on_resize:
 * @terminal: a #VteTerminal
 * @rewrap: whether to rewrap logical lines on resize
 *
 * Enables or disables libvterm reflow when the grid is resized.
 *
 * Deprecated: 0.76.
 */
_VTE_DEPRECATED
_VTE_PUBLIC void vte_terminal_set_rewrap_on_resize(VteTerminal *terminal,
						   gboolean rewrap) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_rewrap_on_resize:
 * @terminal: a #VteTerminal
 *
 * Returns whether reflow on resize is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Deprecated: 0.76.
 */
_VTE_DEPRECATED
_VTE_PUBLIC gboolean vte_terminal_get_rewrap_on_resize(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_allow_bold:
 * @terminal: a #VteTerminal
 * @allow_bold: whether bold text is distinguished
 *
 * Enables or disables synthetic bold rendering (double-strike offset).
 *
 * Deprecated: 0.52.
 */
_VTE_DEPRECATED
_VTE_PUBLIC void vte_terminal_set_allow_bold(VteTerminal *terminal,
					     gboolean allow_bold) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_allow_bold:
 * @terminal: a #VteTerminal
 *
 * Returns whether bold rendering is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Deprecated: 0.52.
 */
_VTE_DEPRECATED
_VTE_PUBLIC gboolean vte_terminal_get_allow_bold(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_get_encodings:
 * @include_aliases: whether to include alias names
 *
 * Returns a %NULL-terminated list of supported encodings ("UTF-8"). The
 * result must be freed with g_strfreev().
 *
 * Returns: (transfer full) (array zero-terminated=1): encoding names
 *
 * Deprecated: 0.56.
 */
_VTE_DEPRECATED
_VTE_PUBLIC char **vte_get_encodings(gboolean include_aliases) _VTE_CXX_NOEXCEPT;

/**
 * vte_get_encoding_supported:
 * @encoding: encoding name
 *
 * Checks whether @encoding is supported (only UTF-8 variants).
 *
 * Returns: %TRUE if supported
 *
 * Deprecated: 0.56.
 */
_VTE_DEPRECATED
_VTE_PUBLIC gboolean vte_get_encoding_supported(const char *encoding) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

#undef _VTE_DEPRECATED

G_END_DECLS

#endif /* __VTE_DEPRECATED_H__ */
