/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — registered enum and flag types.
 */
#ifndef __VTE_TYPEBUILTINS_H__
#define __VTE_TYPEBUILTINS_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <glib-object.h>
#include "vtemacros.h"
#include "vteenums.h"

/**
 * SECTION:vtetypebuiltins
 * @title: Registered Types
 * @short_description: Registered enum and flags GTypes
 *
 * GType accessors for the public enumerations and flags used by
 * #VteTerminal properties.
 */

G_BEGIN_DECLS

/**
 * VTE_TYPE_CURSOR_BLINK_MODE:
 *
 * Gets the #GType of #VteCursorBlinkMode.
 */
#define VTE_TYPE_CURSOR_BLINK_MODE (vte_cursor_blink_mode_get_type())
/**
 * VTE_TYPE_CURSOR_SHAPE:
 *
 * Gets the #GType of #VteCursorShape.
 */
#define VTE_TYPE_CURSOR_SHAPE (vte_cursor_shape_get_type())
/**
 * VTE_TYPE_TEXT_BLINK_MODE:
 *
 * Gets the #GType of #VteTextBlinkMode.
 */
#define VTE_TYPE_TEXT_BLINK_MODE (vte_text_blink_mode_get_type())
/**
 * VTE_TYPE_ERASE_BINDING:
 *
 * Gets the #GType of #VteEraseBinding.
 */
#define VTE_TYPE_ERASE_BINDING (vte_erase_binding_get_type())
/**
 * VTE_TYPE_FORMAT:
 *
 * Gets the #GType of #VteFormat.
 */
#define VTE_TYPE_FORMAT (vte_format_get_type())
/**
 * VTE_TYPE_ALIGN:
 *
 * Gets the #GType of #VteAlign.
 */
#define VTE_TYPE_ALIGN (vte_align_get_type())
/**
 * VTE_TYPE_PTY_FLAGS:
 *
 * Gets the #GType of #VtePtyFlags.
 */
#define VTE_TYPE_PTY_FLAGS (vte_pty_flags_get_type())

/**
 * vte_cursor_blink_mode_get_type:
 *
 * Returns the #GType of #VteCursorBlinkMode.
 *
 * Returns: the enum #GType
 */
_VTE_PUBLIC GType vte_cursor_blink_mode_get_type(void);
/**
 * vte_cursor_shape_get_type:
 *
 * Returns the #GType of #VteCursorShape.
 *
 * Returns: the enum #GType
 */
_VTE_PUBLIC GType vte_cursor_shape_get_type(void);
/**
 * vte_text_blink_mode_get_type:
 *
 * Returns the #GType of #VteTextBlinkMode.
 *
 * Returns: the enum #GType
 */
_VTE_PUBLIC GType vte_text_blink_mode_get_type(void);
/**
 * vte_erase_binding_get_type:
 *
 * Returns the #GType of #VteEraseBinding.
 *
 * Returns: the enum #GType
 */
_VTE_PUBLIC GType vte_erase_binding_get_type(void);
/**
 * vte_format_get_type:
 *
 * Returns the #GType of #VteFormat.
 *
 * Returns: the enum #GType
 */
_VTE_PUBLIC GType vte_format_get_type(void);
/**
 * vte_align_get_type:
 *
 * Returns the #GType of #VteAlign.
 *
 * Returns: the enum #GType
 */
_VTE_PUBLIC GType vte_align_get_type(void);
/**
 * vte_pty_flags_get_type:
 *
 * Returns the #GType of #VtePtyFlags.
 *
 * Returns: the flags #GType
 */
_VTE_PUBLIC GType vte_pty_flags_get_type(void);

G_END_DECLS

#endif /* __VTE_TYPEBUILTINS_H__ */
