/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Adwaita initialization, version, enums, length units and accent
 * colors.
 */
#include "adw-private.h"
#include "gtkcss-private.h"

#include <math.h>
#include <string.h>

static gboolean adw_initialized;

void dtk_adw_register_types(void);

/* ------------------------------------------------------------------ */
/* Version / initialization                                            */
/* ------------------------------------------------------------------ */

guint adw_get_major_version(void)
{
	return ADW_MAJOR_VERSION;
}

guint adw_get_minor_version(void)
{
	return ADW_MINOR_VERSION;
}

guint adw_get_micro_version(void)
{
	return ADW_MICRO_VERSION;
}


void adw_init(void)
{
	if (adw_initialized)
		return;
	adw_initialized = TRUE;
	if (!gtk_is_initialized())
		gtk_init();
	dtk_css_ensure_default_theme();
	dtk_css_enable_adwaita();
	adw_style_manager_get_default();
	dtk_adw_register_types();
	dtk_adw_builder_init();
}

gboolean adw_is_initialized(void)
{
	return adw_initialized;
}

/* ------------------------------------------------------------------ */
/* Enum GTypes                                                         */
/* ------------------------------------------------------------------ */

static const GEnumValue accent_color_values[] = {
	{ ADW_ACCENT_COLOR_BLUE, "ADW_ACCENT_COLOR_BLUE", "blue" },
	{ ADW_ACCENT_COLOR_TEAL, "ADW_ACCENT_COLOR_TEAL", "teal" },
	{ ADW_ACCENT_COLOR_GREEN, "ADW_ACCENT_COLOR_GREEN", "green" },
	{ ADW_ACCENT_COLOR_YELLOW, "ADW_ACCENT_COLOR_YELLOW", "yellow" },
	{ ADW_ACCENT_COLOR_ORANGE, "ADW_ACCENT_COLOR_ORANGE", "orange" },
	{ ADW_ACCENT_COLOR_RED, "ADW_ACCENT_COLOR_RED", "red" },
	{ ADW_ACCENT_COLOR_PINK, "ADW_ACCENT_COLOR_PINK", "pink" },
	{ ADW_ACCENT_COLOR_PURPLE, "ADW_ACCENT_COLOR_PURPLE", "purple" },
	{ ADW_ACCENT_COLOR_SLATE, "ADW_ACCENT_COLOR_SLATE", "slate" },
	{ 0, NULL, NULL },
};

GType adw_accent_color_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwAccentColor", accent_color_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue banner_button_style_values[] = {
	{ ADW_BANNER_BUTTON_DEFAULT, "ADW_BANNER_BUTTON_DEFAULT", "default" },
	{ ADW_BANNER_BUTTON_SUGGESTED, "ADW_BANNER_BUTTON_SUGGESTED", "suggested" },
	{ 0, NULL, NULL },
};

GType adw_banner_button_style_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwBannerButtonStyle",
						 banner_button_style_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue breakpoint_length_values[] = {
	{ ADW_BREAKPOINT_CONDITION_MIN_WIDTH, "ADW_BREAKPOINT_CONDITION_MIN_WIDTH", "min-width" },
	{ ADW_BREAKPOINT_CONDITION_MAX_WIDTH, "ADW_BREAKPOINT_CONDITION_MAX_WIDTH", "max-width" },
	{ ADW_BREAKPOINT_CONDITION_MIN_HEIGHT, "ADW_BREAKPOINT_CONDITION_MIN_HEIGHT",
	  "min-height" },
	{ ADW_BREAKPOINT_CONDITION_MAX_HEIGHT, "ADW_BREAKPOINT_CONDITION_MAX_HEIGHT",
	  "max-height" },
	{ 0, NULL, NULL },
};

GType adw_breakpoint_condition_length_type_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwBreakpointConditionLengthType",
						 breakpoint_length_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue breakpoint_ratio_values[] = {
	{ ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO,
	  "ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO", "min-aspect-ratio" },
	{ ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO,
	  "ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO", "max-aspect-ratio" },
	{ 0, NULL, NULL },
};

GType adw_breakpoint_condition_ratio_type_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwBreakpointConditionRatioType",
						 breakpoint_ratio_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue centering_policy_values[] = {
	{ ADW_CENTERING_POLICY_LOOSE, "ADW_CENTERING_POLICY_LOOSE", "loose" },
	{ ADW_CENTERING_POLICY_STRICT, "ADW_CENTERING_POLICY_STRICT", "strict" },
	{ 0, NULL, NULL },
};

GType adw_centering_policy_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwCenteringPolicy", centering_policy_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue color_scheme_values[] = {
	{ ADW_COLOR_SCHEME_DEFAULT, "ADW_COLOR_SCHEME_DEFAULT", "default" },
	{ ADW_COLOR_SCHEME_FORCE_LIGHT, "ADW_COLOR_SCHEME_FORCE_LIGHT", "force-light" },
	{ ADW_COLOR_SCHEME_PREFER_LIGHT, "ADW_COLOR_SCHEME_PREFER_LIGHT", "prefer-light" },
	{ ADW_COLOR_SCHEME_PREFER_DARK, "ADW_COLOR_SCHEME_PREFER_DARK", "prefer-dark" },
	{ ADW_COLOR_SCHEME_FORCE_DARK, "ADW_COLOR_SCHEME_FORCE_DARK", "force-dark" },
	{ 0, NULL, NULL },
};

GType adw_color_scheme_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwColorScheme", color_scheme_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue inline_display_mode_values[] = {
	{ ADW_INLINE_VIEW_SWITCHER_LABELS, "ADW_INLINE_VIEW_SWITCHER_LABELS", "labels" },
	{ ADW_INLINE_VIEW_SWITCHER_ICONS, "ADW_INLINE_VIEW_SWITCHER_ICONS", "icons" },
	{ ADW_INLINE_VIEW_SWITCHER_BOTH, "ADW_INLINE_VIEW_SWITCHER_BOTH", "both" },
	{ 0, NULL, NULL },
};

GType adw_inline_view_switcher_display_mode_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwInlineViewSwitcherDisplayMode",
						 inline_display_mode_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue length_unit_values[] = {
	{ ADW_LENGTH_UNIT_PX, "ADW_LENGTH_UNIT_PX", "px" },
	{ ADW_LENGTH_UNIT_PT, "ADW_LENGTH_UNIT_PT", "pt" },
	{ ADW_LENGTH_UNIT_SP, "ADW_LENGTH_UNIT_SP", "sp" },
	{ 0, NULL, NULL },
};

GType adw_length_unit_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwLengthUnit", length_unit_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue toolbar_style_values[] = {
	{ ADW_TOOLBAR_FLAT, "ADW_TOOLBAR_FLAT", "flat" },
	{ ADW_TOOLBAR_RAISED, "ADW_TOOLBAR_RAISED", "raised" },
	{ ADW_TOOLBAR_RAISED_BORDER, "ADW_TOOLBAR_RAISED_BORDER", "raised-border" },
	{ 0, NULL, NULL },
};

GType adw_toolbar_style_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwToolbarStyle", toolbar_style_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue view_switcher_policy_values[] = {
	{ ADW_VIEW_SWITCHER_POLICY_NARROW, "ADW_VIEW_SWITCHER_POLICY_NARROW", "narrow" },
	{ ADW_VIEW_SWITCHER_POLICY_WIDE, "ADW_VIEW_SWITCHER_POLICY_WIDE", "wide" },
	{ 0, NULL, NULL },
};

GType adw_view_switcher_policy_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwViewSwitcherPolicy",
						 view_switcher_policy_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue justify_mode_values[] = {
	{ ADW_JUSTIFY_NONE, "ADW_JUSTIFY_NONE", "none" },
	{ ADW_JUSTIFY_FILL, "ADW_JUSTIFY_FILL", "fill" },
	{ ADW_JUSTIFY_SPREAD, "ADW_JUSTIFY_SPREAD", "spread" },
	{ 0, NULL, NULL },
};

GType adw_justify_mode_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwJustifyMode", justify_mode_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue pack_direction_values[] = {
	{ ADW_PACK_START_TO_END, "ADW_PACK_START_TO_END", "start-to-end" },
	{ ADW_PACK_END_TO_START, "ADW_PACK_END_TO_START", "end-to-start" },
	{ 0, NULL, NULL },
};

GType adw_pack_direction_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwPackDirection", pack_direction_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue wrap_policy_values[] = {
	{ ADW_WRAP_MINIMUM, "ADW_WRAP_MINIMUM", "minimum" },
	{ ADW_WRAP_NATURAL, "ADW_WRAP_NATURAL", "natural" },
	{ 0, NULL, NULL },
};

GType adw_wrap_policy_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwWrapPolicy", wrap_policy_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

/* ------------------------------------------------------------------ */
/* Length units                                                        */
/* ------------------------------------------------------------------ */

double adw_length_unit_to_px(AdwLengthUnit unit, double value, GtkSettings *settings)
{
	(void)settings;
	switch (unit) {
	case ADW_LENGTH_UNIT_PX:
		return value;
	case ADW_LENGTH_UNIT_PT:
		return value * 96.0 / 72.0;
	case ADW_LENGTH_UNIT_SP:
		return value;
	default:
		return value;
	}
}

double adw_length_unit_from_px(AdwLengthUnit unit, double value, GtkSettings *settings)
{
	(void)settings;
	switch (unit) {
	case ADW_LENGTH_UNIT_PX:
		return value;
	case ADW_LENGTH_UNIT_PT:
		return value * 72.0 / 96.0;
	case ADW_LENGTH_UNIT_SP:
		return value;
	default:
		return value;
	}
}

/* ------------------------------------------------------------------ */
/* Accent colors                                                       */
/* ------------------------------------------------------------------ */

static const struct {
	double r, g, b;
} accent_rgb[] = {
	[ADW_ACCENT_COLOR_BLUE] = { 0x35 / 255.0, 0x84 / 255.0, 0xe4 / 255.0 },
	[ADW_ACCENT_COLOR_TEAL] = { 0x21 / 255.0, 0x90 / 255.0, 0xa4 / 255.0 },
	[ADW_ACCENT_COLOR_GREEN] = { 0x3a / 255.0, 0x94 / 255.0, 0x4a / 255.0 },
	[ADW_ACCENT_COLOR_YELLOW] = { 0xc8 / 255.0, 0x88 / 255.0, 0x00 / 255.0 },
	[ADW_ACCENT_COLOR_ORANGE] = { 0xed / 255.0, 0x5b / 255.0, 0x00 / 255.0 },
	[ADW_ACCENT_COLOR_RED] = { 0xe6 / 255.0, 0x2d / 255.0, 0x42 / 255.0 },
	[ADW_ACCENT_COLOR_PINK] = { 0xd5 / 255.0, 0x61 / 255.0, 0x99 / 255.0 },
	[ADW_ACCENT_COLOR_PURPLE] = { 0x91 / 255.0, 0x41 / 255.0, 0xac / 255.0 },
	[ADW_ACCENT_COLOR_SLATE] = { 0x6f / 255.0, 0x83 / 255.0, 0x96 / 255.0 },
};

void adw_accent_color_to_rgba(AdwAccentColor self, GdkRGBA *rgba)
{
	g_return_if_fail(rgba != NULL);
	if ((guint)self >= G_N_ELEMENTS(accent_rgb))
		self = ADW_ACCENT_COLOR_BLUE;
	rgba->red = (float)accent_rgb[self].r;
	rgba->green = (float)accent_rgb[self].g;
	rgba->blue = (float)accent_rgb[self].b;
	rgba->alpha = 1.0f;
}

void adw_rgba_to_standalone(const GdkRGBA *rgba, gboolean dark, GdkRGBA *standalone_rgba)
{
	g_return_if_fail(rgba != NULL);
	g_return_if_fail(standalone_rgba != NULL);
	GdkRGBA out = *rgba;
	/* Mix toward white on dark backgrounds and slightly toward black on
	 * light backgrounds so the color stays legible. */
	float mix = dark ? 0.28f : 0.08f;
	float target = dark ? 1.0f : 0.0f;
	out.red += (target - out.red) * mix;
	out.green += (target - out.green) * mix;
	out.blue += (target - out.blue) * mix;
	*standalone_rgba = out;
}

void adw_accent_color_to_standalone_rgba(AdwAccentColor self, gboolean dark,
					 GdkRGBA *rgba)
{
	g_return_if_fail(rgba != NULL);
	GdkRGBA base;
	adw_accent_color_to_rgba(self, &base);
	adw_rgba_to_standalone(&base, dark, rgba);
}

static const GEnumValue animation_state_values[] = {
	{ ADW_ANIMATION_IDLE, "ADW_ANIMATION_IDLE", "idle" },
	{ ADW_ANIMATION_PAUSED, "ADW_ANIMATION_PAUSED", "paused" },
	{ ADW_ANIMATION_PLAYING, "ADW_ANIMATION_PLAYING", "playing" },
	{ ADW_ANIMATION_FINISHED, "ADW_ANIMATION_FINISHED", "finished" },
	{ 0, NULL, NULL },
};

GType adw_animation_state_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwAnimationState",
						 animation_state_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue dialog_presentation_mode_values[] = {
	{ ADW_DIALOG_AUTO, "ADW_DIALOG_AUTO", "auto" },
	{ ADW_DIALOG_FLOATING, "ADW_DIALOG_FLOATING", "floating" },
	{ ADW_DIALOG_BOTTOM_SHEET, "ADW_DIALOG_BOTTOM_SHEET", "bottom-sheet" },
	{ 0, NULL, NULL },
};

GType adw_dialog_presentation_mode_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwDialogPresentationMode",
						 dialog_presentation_mode_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue easing_values[] = {
	{ ADW_LINEAR, "ADW_LINEAR", "linear" },
	{ ADW_EASE_IN_QUAD, "ADW_EASE_IN_QUAD", "ease-in-quad" },
	{ ADW_EASE_OUT_QUAD, "ADW_EASE_OUT_QUAD", "ease-out-quad" },
	{ ADW_EASE_IN_OUT_QUAD, "ADW_EASE_IN_OUT_QUAD", "ease-in-out-quad" },
	{ ADW_EASE_IN_CUBIC, "ADW_EASE_IN_CUBIC", "ease-in-cubic" },
	{ ADW_EASE_OUT_CUBIC, "ADW_EASE_OUT_CUBIC", "ease-out-cubic" },
	{ ADW_EASE_IN_OUT_CUBIC, "ADW_EASE_IN_OUT_CUBIC", "ease-in-out-cubic" },
	{ ADW_EASE_IN_QUART, "ADW_EASE_IN_QUART", "ease-in-quart" },
	{ ADW_EASE_OUT_QUART, "ADW_EASE_OUT_QUART", "ease-out-quart" },
	{ ADW_EASE_IN_OUT_QUART, "ADW_EASE_IN_OUT_QUART", "ease-in-out-quart" },
	{ ADW_EASE_IN_QUINT, "ADW_EASE_IN_QUINT", "ease-in-quint" },
	{ ADW_EASE_OUT_QUINT, "ADW_EASE_OUT_QUINT", "ease-out-quint" },
	{ ADW_EASE_IN_OUT_QUINT, "ADW_EASE_IN_OUT_QUINT", "ease-in-out-quint" },
	{ ADW_EASE_IN_SINE, "ADW_EASE_IN_SINE", "ease-in-sine" },
	{ ADW_EASE_OUT_SINE, "ADW_EASE_OUT_SINE", "ease-out-sine" },
	{ ADW_EASE_IN_OUT_SINE, "ADW_EASE_IN_OUT_SINE", "ease-in-out-sine" },
	{ ADW_EASE_IN_EXPO, "ADW_EASE_IN_EXPO", "ease-in-expo" },
	{ ADW_EASE_OUT_EXPO, "ADW_EASE_OUT_EXPO", "ease-out-expo" },
	{ ADW_EASE_IN_OUT_EXPO, "ADW_EASE_IN_OUT_EXPO", "ease-in-out-expo" },
	{ ADW_EASE_IN_CIRC, "ADW_EASE_IN_CIRC", "ease-in-circ" },
	{ ADW_EASE_OUT_CIRC, "ADW_EASE_OUT_CIRC", "ease-out-circ" },
	{ ADW_EASE_IN_OUT_CIRC, "ADW_EASE_IN_OUT_CIRC", "ease-in-out-circ" },
	{ ADW_EASE_IN_ELASTIC, "ADW_EASE_IN_ELASTIC", "ease-in-elastic" },
	{ ADW_EASE_OUT_ELASTIC, "ADW_EASE_OUT_ELASTIC", "ease-out-elastic" },
	{ ADW_EASE_IN_OUT_ELASTIC, "ADW_EASE_IN_OUT_ELASTIC", "ease-in-out-elastic" },
	{ ADW_EASE_IN_BACK, "ADW_EASE_IN_BACK", "ease-in-back" },
	{ ADW_EASE_OUT_BACK, "ADW_EASE_OUT_BACK", "ease-out-back" },
	{ ADW_EASE_IN_OUT_BACK, "ADW_EASE_IN_OUT_BACK", "ease-in-out-back" },
	{ ADW_EASE_IN_BOUNCE, "ADW_EASE_IN_BOUNCE", "ease-in-bounce" },
	{ ADW_EASE_OUT_BOUNCE, "ADW_EASE_OUT_BOUNCE", "ease-out-bounce" },
	{ ADW_EASE_IN_OUT_BOUNCE, "ADW_EASE_IN_OUT_BOUNCE", "ease-in-out-bounce" },
	{ ADW_EASE, "ADW_EASE", "ease" },
	{ ADW_EASE_IN, "ADW_EASE_IN", "ease-in" },
	{ ADW_EASE_OUT, "ADW_EASE_OUT", "ease-out" },
	{ ADW_EASE_IN_OUT, "ADW_EASE_IN_OUT", "ease-in-out" },
	{ 0, NULL, NULL },
};

GType adw_easing_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwEasing", easing_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue response_appearance_values[] = {
	{ ADW_RESPONSE_DEFAULT, "ADW_RESPONSE_DEFAULT", "default" },
	{ ADW_RESPONSE_SUGGESTED, "ADW_RESPONSE_SUGGESTED", "suggested" },
	{ ADW_RESPONSE_DESTRUCTIVE, "ADW_RESPONSE_DESTRUCTIVE", "destructive" },
	{ 0, NULL, NULL },
};

GType adw_response_appearance_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwResponseAppearance",
						 response_appearance_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

static const GEnumValue toast_priority_values[] = {
	{ ADW_TOAST_PRIORITY_NORMAL, "ADW_TOAST_PRIORITY_NORMAL", "normal" },
	{ ADW_TOAST_PRIORITY_HIGH, "ADW_TOAST_PRIORITY_HIGH", "high" },
	{ 0, NULL, NULL },
};

GType adw_toast_priority_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_enum_register_static("AdwToastPriority", toast_priority_values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

void dtk_adw_register_types(void)
{
	(void)adw_about_dialog_get_type();
	(void)adw_about_window_get_type();
	(void)adw_accent_color_get_type();
	(void)adw_action_row_get_type();
	(void)adw_alert_dialog_get_type();
	(void)adw_animation_get_type();
	(void)adw_animation_state_get_type();
	(void)adw_animation_target_get_type();
	(void)adw_application_get_type();
	(void)adw_application_window_get_type();
	(void)adw_avatar_get_type();
	(void)adw_banner_button_style_get_type();
	(void)adw_banner_get_type();
	(void)adw_bin_get_type();
	(void)adw_breakpoint_bin_get_type();
	(void)adw_breakpoint_condition_get_type();
	(void)adw_breakpoint_condition_length_type_get_type();
	(void)adw_breakpoint_condition_ratio_type_get_type();
	(void)adw_breakpoint_get_type();
	(void)adw_button_content_get_type();
	(void)adw_button_row_get_type();
	(void)adw_callback_animation_target_get_type();
	(void)adw_carousel_get_type();
	(void)adw_carousel_indicator_dots_get_type();
	(void)adw_centering_policy_get_type();
	(void)adw_clamp_get_type();
	(void)adw_clamp_scrollable_get_type();
	(void)adw_color_scheme_get_type();
	(void)adw_combo_row_get_type();
	(void)adw_dialog_get_type();
	(void)adw_dialog_presentation_mode_get_type();
	(void)adw_easing_get_type();
	(void)adw_entry_row_get_type();
	(void)adw_enum_list_item_get_type();
	(void)adw_enum_list_model_get_type();
	(void)adw_expander_row_get_type();
	(void)adw_header_bar_get_type();
	(void)adw_inline_view_switcher_display_mode_get_type();
	(void)adw_inline_view_switcher_get_type();
	(void)adw_justify_mode_get_type();
	(void)adw_layout_get_type();
	(void)adw_layout_slot_get_type();
	(void)adw_length_unit_get_type();
	(void)adw_message_dialog_get_type();
	(void)adw_multi_layout_view_get_type();
	(void)adw_navigation_page_get_type();
	(void)adw_navigation_split_view_get_type();
	(void)adw_navigation_view_get_type();
	(void)adw_none_animation_target_get_type();
	(void)adw_overlay_split_view_get_type();
	(void)adw_pack_direction_get_type();
	(void)adw_password_entry_row_get_type();
	(void)adw_preferences_dialog_get_type();
	(void)adw_preferences_group_get_type();
	(void)adw_preferences_page_get_type();
	(void)adw_preferences_row_get_type();
	(void)adw_property_animation_target_get_type();
	(void)adw_response_appearance_get_type();
	(void)adw_shortcuts_dialog_get_type();
	(void)adw_shortcuts_item_get_type();
	(void)adw_shortcuts_section_get_type();
	(void)adw_spin_row_get_type();
	(void)adw_spinner_get_type();
	(void)adw_spring_animation_get_type();
	(void)adw_spring_params_get_type();
	(void)adw_status_page_get_type();
	(void)adw_style_manager_get_type();
	(void)adw_switch_row_get_type();
	(void)adw_timed_animation_get_type();
	(void)adw_toast_get_type();
	(void)adw_toast_overlay_get_type();
	(void)adw_toast_priority_get_type();
	(void)adw_toggle_get_type();
	(void)adw_toggle_group_get_type();
	(void)adw_toolbar_style_get_type();
	(void)adw_toolbar_view_get_type();
	(void)adw_view_stack_get_type();
	(void)adw_view_stack_page_get_type();
	(void)adw_view_stack_pages_get_type();
	(void)adw_view_switcher_bar_get_type();
	(void)adw_view_switcher_get_type();
	(void)adw_view_switcher_policy_get_type();
	(void)adw_window_get_type();
	(void)adw_window_title_get_type();
	(void)adw_wrap_box_get_type();
	(void)adw_wrap_policy_get_type();
}
