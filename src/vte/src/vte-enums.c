/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Public enum and flags GType registrations for the VTE compatibility API. */
#include "vte-private.h"

#include "vte/vtetypebuiltins.h"

static const GEnumValue cursor_blink_mode_values[] = {
	{ VTE_CURSOR_BLINK_SYSTEM, "VTE_CURSOR_BLINK_SYSTEM", "system" },
	{ VTE_CURSOR_BLINK_ON, "VTE_CURSOR_BLINK_ON", "on" },
	{ VTE_CURSOR_BLINK_OFF, "VTE_CURSOR_BLINK_OFF", "off" },
	{ 0, NULL, NULL },
};

static const GEnumValue cursor_shape_values[] = {
	{ VTE_CURSOR_SHAPE_BLOCK, "VTE_CURSOR_SHAPE_BLOCK", "block" },
	{ VTE_CURSOR_SHAPE_IBEAM, "VTE_CURSOR_SHAPE_IBEAM", "ibeam" },
	{ VTE_CURSOR_SHAPE_UNDERLINE, "VTE_CURSOR_SHAPE_UNDERLINE", "underline" },
	{ 0, NULL, NULL },
};

static const GEnumValue text_blink_mode_values[] = {
	{ VTE_TEXT_BLINK_NEVER, "VTE_TEXT_BLINK_NEVER", "never" },
	{ VTE_TEXT_BLINK_FOCUSED, "VTE_TEXT_BLINK_FOCUSED", "focused" },
	{ VTE_TEXT_BLINK_UNFOCUSED, "VTE_TEXT_BLINK_UNFOCUSED", "unfocused" },
	{ VTE_TEXT_BLINK_ALWAYS, "VTE_TEXT_BLINK_ALWAYS", "always" },
	{ 0, NULL, NULL },
};

static const GEnumValue erase_binding_values[] = {
	{ VTE_ERASE_AUTO, "VTE_ERASE_AUTO", "auto" },
	{ VTE_ERASE_ASCII_BACKSPACE, "VTE_ERASE_ASCII_BACKSPACE", "ascii-backspace" },
	{ VTE_ERASE_ASCII_DELETE, "VTE_ERASE_ASCII_DELETE", "ascii-delete" },
	{ VTE_ERASE_DELETE_SEQUENCE, "VTE_ERASE_DELETE_SEQUENCE", "delete-sequence" },
	{ VTE_ERASE_TTY, "VTE_ERASE_TTY", "tty" },
	{ 0, NULL, NULL },
};

static const GEnumValue format_values[] = {
	{ VTE_FORMAT_TEXT, "VTE_FORMAT_TEXT", "text" },
	{ VTE_FORMAT_HTML, "VTE_FORMAT_HTML", "html" },
	{ 0, NULL, NULL },
};

static const GEnumValue align_values[] = {
	{ VTE_ALIGN_START, "VTE_ALIGN_START", "start" },
	{ VTE_ALIGN_CENTER, "VTE_ALIGN_CENTER", "center" },
	{ VTE_ALIGN_END, "VTE_ALIGN_END", "end" },
	{ 0, NULL, NULL },
};

static const GFlagsValue pty_flags_values[] = {
	{ VTE_PTY_NO_LASTLOG, "VTE_PTY_NO_LASTLOG", "no-lastlog" },
	{ VTE_PTY_NO_UTMP, "VTE_PTY_NO_UTMP", "no-utmp" },
	{ VTE_PTY_NO_WTMP, "VTE_PTY_NO_WTMP", "no-wtmp" },
	{ VTE_PTY_NO_HELPER, "VTE_PTY_NO_HELPER", "no-helper" },
	{ VTE_PTY_NO_FALLBACK, "VTE_PTY_NO_FALLBACK", "no-fallback" },
	{ VTE_PTY_NO_SESSION, "VTE_PTY_NO_SESSION", "no-session" },
	{ VTE_PTY_NO_CTTY, "VTE_PTY_NO_CTTY", "no-ctty" },
	{ 0, NULL, NULL },
};

#define DEFINE_ENUM_TYPE(name, type_name, values)                       \
	GType name(void)                                                \
	{                                                               \
		static gsize id;                                        \
		if (g_once_init_enter_pointer((gpointer *)&id)) {       \
			GType t = g_enum_register_static(type_name, values); \
			g_once_init_leave_pointer((gpointer *)&id, (gpointer)t); \
		}                                                       \
		return (GType)id;                                       \
	}

#define DEFINE_FLAGS_TYPE(name, type_name, values)                      \
	GType name(void)                                                \
	{                                                               \
		static gsize id;                                        \
		if (g_once_init_enter_pointer((gpointer *)&id)) {       \
			GType t = g_flags_register_static(type_name, values); \
			g_once_init_leave_pointer((gpointer *)&id, (gpointer)t); \
		}                                                       \
		return (GType)id;                                       \
	}

DEFINE_ENUM_TYPE(vte_cursor_blink_mode_get_type, "VteCursorBlinkMode", cursor_blink_mode_values)
DEFINE_ENUM_TYPE(vte_cursor_shape_get_type, "VteCursorShape", cursor_shape_values)
DEFINE_ENUM_TYPE(vte_text_blink_mode_get_type, "VteTextBlinkMode", text_blink_mode_values)
DEFINE_ENUM_TYPE(vte_erase_binding_get_type, "VteEraseBinding", erase_binding_values)
DEFINE_ENUM_TYPE(vte_format_get_type, "VteFormat", format_values)
DEFINE_ENUM_TYPE(vte_align_get_type, "VteAlign", align_values)
DEFINE_FLAGS_TYPE(vte_pty_flags_get_type, "VtePtyFlags", pty_flags_values)
