/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK list/sort enumeration GTypes (GtkSortType, GtkOrdering,
 * GtkListTabBehavior, GtkListScrollFlags, GtkSorterOrder, GtkSorterChange,
 * GtkCollation).
 */
#include "gtk-private.h"

#define DTK_REGISTER_ENUM(fn_name, type_name, values)                                          \
	GType fn_name(void)                                                                    \
	{                                                                                      \
		static gsize id;                                                               \
		if (g_once_init_enter(&id)) {                                                  \
			GType t = g_enum_register_static(type_name, values);                   \
			g_once_init_leave(&id, t);                                             \
		}                                                                              \
		return (GType)id;                                                              \
	}

GType gtk_sort_type_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_SORT_ASCENDING, "GTK_SORT_ASCENDING", "ascending" },
			{ GTK_SORT_DESCENDING, "GTK_SORT_DESCENDING", "descending" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkSortType", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_ordering_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_ORDERING_SMALLER, "GTK_ORDERING_SMALLER", "smaller" },
			{ GTK_ORDERING_EQUAL, "GTK_ORDERING_EQUAL", "equal" },
			{ GTK_ORDERING_LARGER, "GTK_ORDERING_LARGER", "larger" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkOrdering", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_list_tab_behavior_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_LIST_TAB_ALL, "GTK_LIST_TAB_ALL", "all" },
			{ GTK_LIST_TAB_ITEM, "GTK_LIST_TAB_ITEM", "item" },
			{ GTK_LIST_TAB_CELL, "GTK_LIST_TAB_CELL", "cell" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkListTabBehavior", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_list_scroll_flags_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GFlagsValue values[] = {
			{ GTK_LIST_SCROLL_NONE, "GTK_LIST_SCROLL_NONE", "none" },
			{ GTK_LIST_SCROLL_FOCUS, "GTK_LIST_SCROLL_FOCUS", "focus" },
			{ GTK_LIST_SCROLL_SELECT, "GTK_LIST_SCROLL_SELECT", "select" },
			{ 0, NULL, NULL }
		};
		GType t = g_flags_register_static("GtkListScrollFlags", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_sorter_order_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_SORTER_ORDER_PARTIAL, "GTK_SORTER_ORDER_PARTIAL", "partial" },
			{ GTK_SORTER_ORDER_NONE, "GTK_SORTER_ORDER_NONE", "none" },
			{ GTK_SORTER_ORDER_TOTAL, "GTK_SORTER_ORDER_TOTAL", "total" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkSorterOrder", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_sorter_change_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_SORTER_CHANGE_DIFFERENT, "GTK_SORTER_CHANGE_DIFFERENT",
			  "different" },
			{ GTK_SORTER_CHANGE_INVERTED, "GTK_SORTER_CHANGE_INVERTED", "inverted" },
			{ GTK_SORTER_CHANGE_LESS_STRICT, "GTK_SORTER_CHANGE_LESS_STRICT",
			  "less-strict" },
			{ GTK_SORTER_CHANGE_MORE_STRICT, "GTK_SORTER_CHANGE_MORE_STRICT",
			  "more-strict" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkSorterChange", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_collation_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_COLLATION_NONE, "GTK_COLLATION_NONE", "none" },
			{ GTK_COLLATION_UNICODE, "GTK_COLLATION_UNICODE", "unicode" },
			{ GTK_COLLATION_FILENAME, "GTK_COLLATION_FILENAME", "filename" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkCollation", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

#undef DTK_REGISTER_ENUM

GType gtk_message_type_get_type(void)
{
	static GType type;
	if (!type) {
		static const GEnumValue values[] = {
			{ GTK_MESSAGE_INFO, "GTK_MESSAGE_INFO", "info" },
			{ GTK_MESSAGE_WARNING, "GTK_MESSAGE_WARNING", "warning" },
			{ GTK_MESSAGE_QUESTION, "GTK_MESSAGE_QUESTION", "question" },
			{ GTK_MESSAGE_ERROR, "GTK_MESSAGE_ERROR", "error" },
			{ GTK_MESSAGE_OTHER, "GTK_MESSAGE_OTHER", "other" },
			{ 0, NULL, NULL }
		};
		type = g_enum_register_static("GtkMessageType", values);
	}
	return type;
}

GType gtk_pack_type_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_PACK_START, "GTK_PACK_START", "start" },
			{ GTK_PACK_END, "GTK_PACK_END", "end" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkPackType", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_orientation_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_ORIENTATION_HORIZONTAL, "GTK_ORIENTATION_HORIZONTAL", "horizontal" },
			{ GTK_ORIENTATION_VERTICAL, "GTK_ORIENTATION_VERTICAL", "vertical" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkOrientation", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_baseline_position_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_BASELINE_POSITION_TOP, "GTK_BASELINE_POSITION_TOP", "top" },
			{ GTK_BASELINE_POSITION_CENTER, "GTK_BASELINE_POSITION_CENTER", "center" },
			{ GTK_BASELINE_POSITION_BOTTOM, "GTK_BASELINE_POSITION_BOTTOM", "bottom" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkBaselinePosition", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_text_direction_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_TEXT_DIR_NONE, "GTK_TEXT_DIR_NONE", "none" },
			{ GTK_TEXT_DIR_LTR, "GTK_TEXT_DIR_LTR", "ltr" },
			{ GTK_TEXT_DIR_RTL, "GTK_TEXT_DIR_RTL", "rtl" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkTextDirection", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_input_hints_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GFlagsValue values[] = {
			{ GTK_INPUT_HINT_NONE, "GTK_INPUT_HINT_NONE", "none" },
			{ GTK_INPUT_HINT_SPELLCHECK, "GTK_INPUT_HINT_SPELLCHECK", "spellcheck" },
			{ GTK_INPUT_HINT_NO_SPELLCHECK, "GTK_INPUT_HINT_NO_SPELLCHECK", "no-spellcheck" },
			{ GTK_INPUT_HINT_WORD_COMPLETION, "GTK_INPUT_HINT_WORD_COMPLETION", "word-completion" },
			{ GTK_INPUT_HINT_LOWERCASE, "GTK_INPUT_HINT_LOWERCASE", "lowercase" },
			{ GTK_INPUT_HINT_UPPERCASE_CHARS, "GTK_INPUT_HINT_UPPERCASE_CHARS", "uppercase-chars" },
			{ GTK_INPUT_HINT_UPPERCASE_WORDS, "GTK_INPUT_HINT_UPPERCASE_WORDS", "uppercase-words" },
			{ GTK_INPUT_HINT_UPPERCASE_SENTENCES, "GTK_INPUT_HINT_UPPERCASE_SENTENCES", "uppercase-sentences" },
			{ GTK_INPUT_HINT_INHIBIT_OSK, "GTK_INPUT_HINT_INHIBIT_OSK", "inhibit-osk" },
			{ GTK_INPUT_HINT_VERTICAL_WRITING, "GTK_INPUT_HINT_VERTICAL_WRITING", "vertical-writing" },
			{ GTK_INPUT_HINT_EMOJI, "GTK_INPUT_HINT_EMOJI", "emoji" },
			{ GTK_INPUT_HINT_NO_EMOJI, "GTK_INPUT_HINT_NO_EMOJI", "no-emoji" },
			{ GTK_INPUT_HINT_PRIVATE, "GTK_INPUT_HINT_PRIVATE", "private" },
			{ 0, NULL, NULL }
		};
		GType t = g_flags_register_static("GtkInputHints", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_input_purpose_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_INPUT_PURPOSE_FREE_FORM, "GTK_INPUT_PURPOSE_FREE_FORM", "free-form" },
			{ GTK_INPUT_PURPOSE_ALPHA, "GTK_INPUT_PURPOSE_ALPHA", "alpha" },
			{ GTK_INPUT_PURPOSE_DIGITS, "GTK_INPUT_PURPOSE_DIGITS", "digits" },
			{ GTK_INPUT_PURPOSE_NUMBER, "GTK_INPUT_PURPOSE_NUMBER", "number" },
			{ GTK_INPUT_PURPOSE_PHONE, "GTK_INPUT_PURPOSE_PHONE", "phone" },
			{ GTK_INPUT_PURPOSE_URL, "GTK_INPUT_PURPOSE_URL", "url" },
			{ GTK_INPUT_PURPOSE_EMAIL, "GTK_INPUT_PURPOSE_EMAIL", "email" },
			{ GTK_INPUT_PURPOSE_NAME, "GTK_INPUT_PURPOSE_NAME", "name" },
			{ GTK_INPUT_PURPOSE_PASSWORD, "GTK_INPUT_PURPOSE_PASSWORD", "password" },
			{ GTK_INPUT_PURPOSE_PIN, "GTK_INPUT_PURPOSE_PIN", "pin" },
			{ GTK_INPUT_PURPOSE_TERMINAL, "GTK_INPUT_PURPOSE_TERMINAL", "terminal" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkInputPurpose", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_state_flags_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GFlagsValue values[] = {
			{ GTK_STATE_FLAG_NORMAL, "GTK_STATE_FLAG_NORMAL", "normal" },
			{ GTK_STATE_FLAG_ACTIVE, "GTK_STATE_FLAG_ACTIVE", "active" },
			{ GTK_STATE_FLAG_PRELIGHT, "GTK_STATE_FLAG_PRELIGHT", "prelight" },
			{ GTK_STATE_FLAG_SELECTED, "GTK_STATE_FLAG_SELECTED", "selected" },
			{ GTK_STATE_FLAG_INSENSITIVE, "GTK_STATE_FLAG_INSENSITIVE", "insensitive" },
			{ GTK_STATE_FLAG_INCONSISTENT, "GTK_STATE_FLAG_INCONSISTENT", "inconsistent" },
			{ GTK_STATE_FLAG_FOCUSED, "GTK_STATE_FLAG_FOCUSED", "focused" },
			{ GTK_STATE_FLAG_BACKDROP, "GTK_STATE_FLAG_BACKDROP", "backdrop" },
			{ GTK_STATE_FLAG_DIR_LTR, "GTK_STATE_FLAG_DIR_LTR", "dir-ltr" },
			{ GTK_STATE_FLAG_DIR_RTL, "GTK_STATE_FLAG_DIR_RTL", "dir-rtl" },
			{ GTK_STATE_FLAG_LINK, "GTK_STATE_FLAG_LINK", "link" },
			{ GTK_STATE_FLAG_VISITED, "GTK_STATE_FLAG_VISITED", "visited" },
			{ GTK_STATE_FLAG_CHECKED, "GTK_STATE_FLAG_CHECKED", "checked" },
			{ GTK_STATE_FLAG_DROP_ACTIVE, "GTK_STATE_FLAG_DROP_ACTIVE", "drop-active" },
			{ GTK_STATE_FLAG_FOCUS_VISIBLE, "GTK_STATE_FLAG_FOCUS_VISIBLE", "focus-visible" },
			{ GTK_STATE_FLAG_FOCUS_WITHIN, "GTK_STATE_FLAG_FOCUS_WITHIN", "focus-within" },
			{ 0, NULL, NULL }
		};
		GType t = g_flags_register_static("GtkStateFlags", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_license_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_LICENSE_UNKNOWN, "GTK_LICENSE_UNKNOWN", "unknown" },
			{ GTK_LICENSE_CUSTOM, "GTK_LICENSE_CUSTOM", "custom" },
			{ GTK_LICENSE_GPL_2_0, "GTK_LICENSE_GPL_2_0", "gpl-2-0" },
			{ GTK_LICENSE_GPL_3_0, "GTK_LICENSE_GPL_3_0", "gpl-3-0" },
			{ GTK_LICENSE_LGPL_2_1, "GTK_LICENSE_LGPL_2_1", "lgpl-2-1" },
			{ GTK_LICENSE_LGPL_3_0, "GTK_LICENSE_LGPL_3_0", "lgpl-3-0" },
			{ GTK_LICENSE_BSD, "GTK_LICENSE_BSD", "bsd" },
			{ GTK_LICENSE_MIT_X11, "GTK_LICENSE_MIT_X11", "mit-x11" },
			{ GTK_LICENSE_ARTISTIC, "GTK_LICENSE_ARTISTIC", "artistic" },
			{ GTK_LICENSE_GPL_2_0_ONLY, "GTK_LICENSE_GPL_2_0_ONLY", "gpl-2-0-only" },
			{ GTK_LICENSE_GPL_3_0_ONLY, "GTK_LICENSE_GPL_3_0_ONLY", "gpl-3-0-only" },
			{ GTK_LICENSE_LGPL_2_1_ONLY, "GTK_LICENSE_LGPL_2_1_ONLY", "lgpl-2-1-only" },
			{ GTK_LICENSE_LGPL_3_0_ONLY, "GTK_LICENSE_LGPL_3_0_ONLY", "lgpl-3-0-only" },
			{ GTK_LICENSE_AGPL_3_0, "GTK_LICENSE_AGPL_3_0", "agpl-3-0" },
			{ GTK_LICENSE_AGPL_3_0_ONLY, "GTK_LICENSE_AGPL_3_0_ONLY", "agpl-3-0-only" },
			{ GTK_LICENSE_BSD_3, "GTK_LICENSE_BSD_3", "bsd-3" },
			{ GTK_LICENSE_APACHE_2_0, "GTK_LICENSE_APACHE_2_0", "apache-2-0" },
			{ GTK_LICENSE_MPL_2_0, "GTK_LICENSE_MPL_2_0", "mpl-2-0" },
			{ GTK_LICENSE_0BSD, "GTK_LICENSE_0BSD", "0bsd" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkLicense", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_pan_direction_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_PAN_DIRECTION_LEFT, "GTK_PAN_DIRECTION_LEFT", "left" },
			{ GTK_PAN_DIRECTION_RIGHT, "GTK_PAN_DIRECTION_RIGHT", "right" },
			{ GTK_PAN_DIRECTION_UP, "GTK_PAN_DIRECTION_UP", "up" },
			{ GTK_PAN_DIRECTION_DOWN, "GTK_PAN_DIRECTION_DOWN", "down" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkPanDirection", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_scrollable_policy_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_SCROLL_MINIMUM, "GTK_SCROLL_MINIMUM", "minimum" },
			{ GTK_SCROLL_NATURAL, "GTK_SCROLL_NATURAL", "natural" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkScrollablePolicy", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_natural_wrap_mode_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_NATURAL_WRAP_INHERIT, "GTK_NATURAL_WRAP_INHERIT", "inherit" },
			{ GTK_NATURAL_WRAP_NONE, "GTK_NATURAL_WRAP_NONE", "none" },
			{ GTK_NATURAL_WRAP_WORD, "GTK_NATURAL_WRAP_WORD", "word" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkNaturalWrapMode", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_symbolic_color_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_SYMBOLIC_COLOR_FOREGROUND, "GTK_SYMBOLIC_COLOR_FOREGROUND", "foreground" },
			{ GTK_SYMBOLIC_COLOR_ERROR, "GTK_SYMBOLIC_COLOR_ERROR", "error" },
			{ GTK_SYMBOLIC_COLOR_WARNING, "GTK_SYMBOLIC_COLOR_WARNING", "warning" },
			{ GTK_SYMBOLIC_COLOR_SUCCESS, "GTK_SYMBOLIC_COLOR_SUCCESS", "success" },
			{ GTK_SYMBOLIC_COLOR_ACCENT, "GTK_SYMBOLIC_COLOR_ACCENT", "accent" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkSymbolicColor", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_interface_color_scheme_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_INTERFACE_COLOR_SCHEME_UNSUPPORTED, "GTK_INTERFACE_COLOR_SCHEME_UNSUPPORTED", "unsupported" },
			{ GTK_INTERFACE_COLOR_SCHEME_DEFAULT, "GTK_INTERFACE_COLOR_SCHEME_DEFAULT", "default" },
			{ GTK_INTERFACE_COLOR_SCHEME_DARK, "GTK_INTERFACE_COLOR_SCHEME_DARK", "dark" },
			{ GTK_INTERFACE_COLOR_SCHEME_LIGHT, "GTK_INTERFACE_COLOR_SCHEME_LIGHT", "light" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkInterfaceColorScheme", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_interface_contrast_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_INTERFACE_CONTRAST_UNSUPPORTED, "GTK_INTERFACE_CONTRAST_UNSUPPORTED", "unsupported" },
			{ GTK_INTERFACE_CONTRAST_NO_PREFERENCE, "GTK_INTERFACE_CONTRAST_NO_PREFERENCE", "no-preference" },
			{ GTK_INTERFACE_CONTRAST_MORE, "GTK_INTERFACE_CONTRAST_MORE", "more" },
			{ GTK_INTERFACE_CONTRAST_LESS, "GTK_INTERFACE_CONTRAST_LESS", "less" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkInterfaceContrast", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_reduced_motion_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_REDUCED_MOTION_NO_PREFERENCE, "GTK_REDUCED_MOTION_NO_PREFERENCE", "no-preference" },
			{ GTK_REDUCED_MOTION_REDUCE, "GTK_REDUCED_MOTION_REDUCE", "reduce" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkReducedMotion", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_arrow_type_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_ARROW_UP, "GTK_ARROW_UP", "up" },
			{ GTK_ARROW_DOWN, "GTK_ARROW_DOWN", "down" },
			{ GTK_ARROW_LEFT, "GTK_ARROW_LEFT", "left" },
			{ GTK_ARROW_RIGHT, "GTK_ARROW_RIGHT", "right" },
			{ GTK_ARROW_NONE, "GTK_ARROW_NONE", "none" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkArrowType", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}
GType gtk_spin_button_update_policy_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
			{ GTK_UPDATE_ALWAYS, "GTK_UPDATE_ALWAYS", "always" },
			{ GTK_UPDATE_IF_VALID, "GTK_UPDATE_IF_VALID", "if-valid" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkSpinButtonUpdatePolicy", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}
