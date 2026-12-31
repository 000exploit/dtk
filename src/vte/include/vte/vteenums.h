/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — public enumerations.
 *
 * Enumeration names and numeric values match the VTE 0.84 API so that
 * existing source using libvte constants compiles unchanged.
 */
#ifndef __VTE_ENUMS_H__
#define __VTE_ENUMS_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <glib.h>
#include "vtemacros.h"

G_BEGIN_DECLS

/**
 * SECTION:vteenums
 * @title: Enumerations
 * @short_description: Cursor, color, format and PTY option enumerations
 *
 * Enumeration values match upstream libvte 0.84 so existing switch
 * statements and option values compile unchanged.
 */

/**
 * VteCursorBlinkMode:
 * @VTE_CURSOR_BLINK_SYSTEM: follow the toolkit/system default
 * @VTE_CURSOR_BLINK_ON: cursor blinks
 * @VTE_CURSOR_BLINK_OFF: cursor does not blink
 *
 * Cursor blink behaviour for #VteTerminal.
 */
typedef enum {
	VTE_CURSOR_BLINK_SYSTEM,
	VTE_CURSOR_BLINK_ON,
	VTE_CURSOR_BLINK_OFF
} VteCursorBlinkMode;

/**
 * VteCursorShape:
 * @VTE_CURSOR_SHAPE_BLOCK: filled block cursor
 * @VTE_CURSOR_SHAPE_IBEAM: vertical bar at the left edge of the cell
 * @VTE_CURSOR_SHAPE_UNDERLINE: horizontal bar below the cell glyph
 *
 * Cursor shape for #VteTerminal.
 */
typedef enum {
	VTE_CURSOR_SHAPE_BLOCK,
	VTE_CURSOR_SHAPE_IBEAM,
	VTE_CURSOR_SHAPE_UNDERLINE
} VteCursorShape;

/**
 * VteTextBlinkMode:
 * @VTE_TEXT_BLINK_NEVER: never blink SGR-blink text
 * @VTE_TEXT_BLINK_FOCUSED: blink only while focused
 * @VTE_TEXT_BLINK_UNFOCUSED: blink only while unfocused
 * @VTE_TEXT_BLINK_ALWAYS: always blink SGR-blink text
 *
 * Controls blinking of text with the SGR blink attribute.
 */
typedef enum {
	VTE_TEXT_BLINK_NEVER = 0,
	VTE_TEXT_BLINK_FOCUSED = 1,
	VTE_TEXT_BLINK_UNFOCUSED = 2,
	VTE_TEXT_BLINK_ALWAYS = 3
} VteTextBlinkMode;

/**
 * VteEraseBinding:
 * @VTE_ERASE_AUTO: choose from terminal settings
 * @VTE_ERASE_ASCII_BACKSPACE: send ASCII BS (0x08)
 * @VTE_ERASE_ASCII_DELETE: send ASCII DEL (0x7f)
 * @VTE_ERASE_DELETE_SEQUENCE: send the VT delete sequence (CSI 3 ~)
 * @VTE_ERASE_TTY: send the tty erase character
 *
 * Characters sent for the Backspace and Delete keys.
 */
typedef enum {
	VTE_ERASE_AUTO,
	VTE_ERASE_ASCII_BACKSPACE,
	VTE_ERASE_ASCII_DELETE,
	VTE_ERASE_DELETE_SEQUENCE,
	VTE_ERASE_TTY
} VteEraseBinding;

/**
 * VtePtyError:
 * @VTE_PTY_ERROR_PTY_HELPER_FAILED: obsolete helper failure
 * @VTE_PTY_ERROR_PTY98_FAILED: PTY allocation or spawn failed
 *
 * Error codes in the #VTE_PTY_ERROR domain.
 */
typedef enum {
	VTE_PTY_ERROR_PTY_HELPER_FAILED = 0,
	VTE_PTY_ERROR_PTY98_FAILED
} VtePtyError;

/**
 * VtePtyFlags:
 * @VTE_PTY_NO_LASTLOG: unused, kept for compatibility
 * @VTE_PTY_NO_UTMP: unused, kept for compatibility
 * @VTE_PTY_NO_WTMP: unused, kept for compatibility
 * @VTE_PTY_NO_HELPER: unused, kept for compatibility
 * @VTE_PTY_NO_FALLBACK: unused, kept for compatibility
 * @VTE_PTY_NO_SESSION: do not call setsid() for the child
 * @VTE_PTY_NO_CTTY: do not make the PTY the child's controlling terminal
 * @VTE_PTY_DEFAULT: default flags (none)
 *
 * Flags controlling PTY allocation and child session setup.
 */
typedef enum _VTE_GNUC_FLAG_ENUM {
	VTE_PTY_NO_LASTLOG = 1 << 0,
	VTE_PTY_NO_UTMP = 1 << 1,
	VTE_PTY_NO_WTMP = 1 << 2,
	VTE_PTY_NO_HELPER = 1 << 3,
	VTE_PTY_NO_FALLBACK = 1 << 4,
	VTE_PTY_NO_SESSION = 1 << 5,
	VTE_PTY_NO_CTTY = 1 << 6,
	VTE_PTY_DEFAULT = 0
} VtePtyFlags;

/**
 * VteWriteFlags:
 * @VTE_WRITE_DEFAULT: write UTF-8 plain text
 *
 * Flags for vte_terminal_write_contents_sync().
 */
typedef enum _VTE_GNUC_FLAG_ENUM {
	VTE_WRITE_DEFAULT = 0
} VteWriteFlags;

/**
 * VteRegexError:
 * @VTE_REGEX_ERROR_INCOMPATIBLE: regex support incompatible or absent
 * @VTE_REGEX_ERROR_NOT_SUPPORTED: regex support not built
 *
 * Regex error domain values kept for source compatibility; DTK does not
 * implement regex search.
 */
typedef enum {
	VTE_REGEX_ERROR_INCOMPATIBLE = G_MAXINT - 1,
	VTE_REGEX_ERROR_NOT_SUPPORTED = G_MAXINT
} VteRegexError;

/**
 * VtePropertyFlags:
 * @VTE_PROPERTY_FLAG_NONE: no flags
 * @VTE_PROPERTY_FLAG_EPHEMERAL: ephemeral termprop (no change notifications)
 *
 * Flags for terminal properties (termprops).
 */
typedef enum _VTE_GNUC_FLAG_ENUM {
	VTE_PROPERTY_FLAG_NONE = 0,
	VTE_PROPERTY_FLAG_EPHEMERAL = 1 << 0,
} VtePropertyFlags;

/**
 * VtePropertyType:
 * @VTE_PROPERTY_INVALID: invalid type
 * @VTE_PROPERTY_VALUELESS: valueless signal property
 * @VTE_PROPERTY_BOOL: boolean
 * @VTE_PROPERTY_INT: signed 64-bit integer
 * @VTE_PROPERTY_UINT: unsigned 64-bit integer
 * @VTE_PROPERTY_DOUBLE: double
 * @VTE_PROPERTY_RGB: RGB color
 * @VTE_PROPERTY_RGBA: RGBA color
 * @VTE_PROPERTY_STRING: string
 * @VTE_PROPERTY_DATA: binary data
 * @VTE_PROPERTY_UUID: UUID
 * @VTE_PROPERTY_URI: URI
 * @VTE_PROPERTY_IMAGE: image
 *
 * Types of terminal properties.
 */
typedef enum {
	VTE_PROPERTY_INVALID = -1,
	VTE_PROPERTY_VALUELESS = 0,
	VTE_PROPERTY_BOOL,
	VTE_PROPERTY_INT,
	VTE_PROPERTY_UINT,
	VTE_PROPERTY_DOUBLE,
	VTE_PROPERTY_RGB,
	VTE_PROPERTY_RGBA,
	VTE_PROPERTY_STRING,
	VTE_PROPERTY_DATA,
	VTE_PROPERTY_UUID,
	VTE_PROPERTY_URI,
	VTE_PROPERTY_IMAGE
} VtePropertyType;

/**
 * VtePropertyId:
 * @VTE_PROPERTY_ID_CURRENT_DIRECTORY_URI: current directory URI (OSC 7)
 * @VTE_PROPERTY_ID_CURRENT_FILE_URI: current file URI (OSC 6)
 * @VTE_PROPERTY_ID_XTERM_TITLE: xterm window title (OSC 0/2)
 * @VTE_PROPERTY_ID_CONTAINER_NAME: container name
 * @VTE_PROPERTY_ID_CONTAINER_RUNTIME: container runtime
 * @VTE_PROPERTY_ID_CONTAINER_UID: container user ID
 * @VTE_PROPERTY_ID_SHELL_PRECMD: shell preceding command
 * @VTE_PROPERTY_ID_SHELL_PREEXEC: shell preceding exec
 * @VTE_PROPERTY_ID_SHELL_POSTEXEC: shell post exec exit code
 * @VTE_PROPERTY_ID_PROGRESS_HINT: progress hint
 * @VTE_PROPERTY_ID_PROGRESS_VALUE: progress value
 * @VTE_PROPERTY_ID_ICON_COLOR: icon color
 * @VTE_PROPERTY_ID_ICON_IMAGE: icon image
 *
 * IDs of the always-installed termprops.
 */
typedef enum {
	VTE_PROPERTY_ID_CURRENT_DIRECTORY_URI = 0,
	VTE_PROPERTY_ID_CURRENT_FILE_URI,
	VTE_PROPERTY_ID_XTERM_TITLE,
	VTE_PROPERTY_ID_CONTAINER_NAME,
	VTE_PROPERTY_ID_CONTAINER_RUNTIME,
	VTE_PROPERTY_ID_CONTAINER_UID,
	VTE_PROPERTY_ID_SHELL_PRECMD,
	VTE_PROPERTY_ID_SHELL_PREEXEC,
	VTE_PROPERTY_ID_SHELL_POSTEXEC,
	VTE_PROPERTY_ID_PROGRESS_HINT,
	VTE_PROPERTY_ID_PROGRESS_VALUE,
	VTE_PROPERTY_ID_ICON_COLOR,
	VTE_PROPERTY_ID_ICON_IMAGE,
	_VTE_PROPERTY_ID_MAX = 0x7ffffff
} VtePropertyId;

/**
 * VteProgressHint:
 * @VTE_PROGRESS_HINT_INACTIVE: no progress
 * @VTE_PROGRESS_HINT_ACTIVE: progress active
 * @VTE_PROGRESS_HINT_ERROR: error
 * @VTE_PROGRESS_HINT_INDETERMINATE: indeterminate
 * @VTE_PROGRESS_HINT_PAUSED: paused
 *
 * Interpretation of the progress termprop value.
 */
typedef enum {
	VTE_PROGRESS_HINT_INACTIVE = 0,
	VTE_PROGRESS_HINT_ACTIVE = 1,
	VTE_PROGRESS_HINT_ERROR = 2,
	VTE_PROGRESS_HINT_INDETERMINATE = 3,
	VTE_PROGRESS_HINT_PAUSED = 4
} VteProgressHint;

/**
 * VteFormat:
 * @VTE_FORMAT_TEXT: plain UTF-8 text
 * @VTE_FORMAT_HTML: simple HTML with foreground/background spans
 *
 * Output format for clipboard and text extraction APIs.
 */
typedef enum {
	VTE_FORMAT_TEXT = 1,
	VTE_FORMAT_HTML = 2
} VteFormat;

/**
 * VteFeatureFlags:
 * @VTE_FEATURE_FLAG_BIDI: BiDi support built
 * @VTE_FEATURE_FLAG_ICU: ICU legacy encoding support built
 * @VTE_FEATURE_FLAG_SYSTEMD: systemd scope spawn integration built
 * @VTE_FEATURE_FLAG_SIXEL: Sixel image support built
 * @VTE_FEATURE_FLAGS_MASK: mask of all feature flags
 *
 * Bit flags describing optional library features.
 */
typedef enum _VTE_GNUC_FLAG_ENUM {
	VTE_FEATURE_FLAG_BIDI = 1ULL << 0,
	VTE_FEATURE_FLAG_ICU = 1ULL << 1,
	VTE_FEATURE_FLAG_SYSTEMD = 1ULL << 2,
	VTE_FEATURE_FLAG_SIXEL = 1ULL << 3,
	VTE_FEATURE_FLAGS_MASK = 0xFFFFFFFFFFFFFFFFULL
} VteFeatureFlags;

/**
 * VteAlign:
 * @VTE_ALIGN_START: align to start (left/top)
 * @VTE_ALIGN_CENTER: align to centre
 * @VTE_ALIGN_END: align to end (right/bottom)
 *
 * How surplus allocated space is distributed around the cell grid.
 */
typedef enum {
	VTE_ALIGN_START = 0U,
	VTE_ALIGN_CENTER = 1U,
	VTE_ALIGN_END = 2U
} VteAlign;

G_END_DECLS

#endif /* __VTE_ENUMS_H__ */
