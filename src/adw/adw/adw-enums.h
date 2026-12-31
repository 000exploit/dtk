/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita enumeration GTypes. */
#ifndef __ADW_ENUMS_H__
#define __ADW_ENUMS_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <glib-object.h>

/**
 * SECTION:adw-enums
 * @title: Adwaita Enumerations
 * @short_description: Adwaita enumeration GTypes
 *
 * Adwaita enumeration GTypes.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_ACCENT_COLOR:
 *
 * Gets the #GType of #AdwAccentColor.
 *
 * Since: 1.6
 */
#define ADW_TYPE_ACCENT_COLOR (adw_accent_color_get_type())
/**
 * adw_accent_color_get_type:
 *
 * Returns the #GType of #AdwAccentColor.
 *
 * Returns: the enum #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_accent_color_get_type(void);
/**
 * ADW_TYPE_BANNER_BUTTON_STYLE:
 *
 * Gets the #GType of #AdwBannerButtonStyle.
 *
 * Since: 1.7
 */
#define ADW_TYPE_BANNER_BUTTON_STYLE (adw_banner_button_style_get_type())
/**
 * adw_banner_button_style_get_type:
 *
 * Returns the #GType of #AdwBannerButtonStyle.
 *
 * Returns: the enum #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_banner_button_style_get_type(void);
/**
 * ADW_TYPE_BREAKPOINT_CONDITION_LENGTH_TYPE:
 *
 * Gets the #GType of #AdwBreakpointConditionLengthType.
 *
 * Since: 1.4
 */
#define ADW_TYPE_BREAKPOINT_CONDITION_LENGTH_TYPE \
	(adw_breakpoint_condition_length_type_get_type())
/**
 * adw_breakpoint_condition_length_type_get_type:
 *
 * Returns the #GType of #AdwBreakpointConditionLengthType.
 *
 * Returns: the enum #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_breakpoint_condition_length_type_get_type(void);
/**
 * ADW_TYPE_BREAKPOINT_CONDITION_RATIO_TYPE:
 *
 * Gets the #GType of #AdwBreakpointConditionRatioType.
 *
 * Since: 1.4
 */
#define ADW_TYPE_BREAKPOINT_CONDITION_RATIO_TYPE \
	(adw_breakpoint_condition_ratio_type_get_type())
/**
 * adw_breakpoint_condition_ratio_type_get_type:
 *
 * Returns the #GType of #AdwBreakpointConditionRatioType.
 *
 * Returns: the enum #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_breakpoint_condition_ratio_type_get_type(void);
/**
 * ADW_TYPE_CENTERING_POLICY:
 *
 * Gets the #GType of #AdwCenteringPolicy.
 *
 * Since: 1.0
 */
#define ADW_TYPE_CENTERING_POLICY (adw_centering_policy_get_type())
/**
 * adw_centering_policy_get_type:
 *
 * Returns the #GType of #AdwCenteringPolicy.
 *
 * Returns: the enum #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_centering_policy_get_type(void);
/**
 * ADW_TYPE_COLOR_SCHEME:
 *
 * Gets the #GType of #AdwColorScheme.
 *
 * Since: 1.0
 */
#define ADW_TYPE_COLOR_SCHEME (adw_color_scheme_get_type())
/**
 * adw_color_scheme_get_type:
 *
 * Returns the #GType of #AdwColorScheme.
 *
 * Returns: the enum #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_color_scheme_get_type(void);
/**
 * ADW_TYPE_INLINE_VIEW_SWITCHER_DISPLAY_MODE:
 *
 * Gets the #GType of #AdwInlineViewSwitcherDisplayMode.
 *
 * Since: 1.7
 */
#define ADW_TYPE_INLINE_VIEW_SWITCHER_DISPLAY_MODE \
	(adw_inline_view_switcher_display_mode_get_type())
/**
 * adw_inline_view_switcher_display_mode_get_type:
 *
 * Returns the #GType of #AdwInlineViewSwitcherDisplayMode.
 *
 * Returns: the enum #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_inline_view_switcher_display_mode_get_type(void);
/**
 * ADW_TYPE_LENGTH_UNIT:
 *
 * Gets the #GType of #AdwLengthUnit.
 *
 * Since: 1.4
 */
#define ADW_TYPE_LENGTH_UNIT (adw_length_unit_get_type())
/**
 * adw_length_unit_get_type:
 *
 * Returns the #GType of #AdwLengthUnit.
 *
 * Returns: the enum #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_length_unit_get_type(void);
/**
 * ADW_TYPE_TOOLBAR_STYLE:
 *
 * Gets the #GType of #AdwToolbarStyle.
 *
 * Since: 1.4
 */
#define ADW_TYPE_TOOLBAR_STYLE (adw_toolbar_style_get_type())
/**
 * adw_toolbar_style_get_type:
 *
 * Returns the #GType of #AdwToolbarStyle.
 *
 * Returns: the enum #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_toolbar_style_get_type(void);
/**
 * ADW_TYPE_VIEW_SWITCHER_POLICY:
 *
 * Gets the #GType of #AdwViewSwitcherPolicy.
 *
 * Since: 1.0
 */
#define ADW_TYPE_VIEW_SWITCHER_POLICY (adw_view_switcher_policy_get_type())
/**
 * adw_view_switcher_policy_get_type:
 *
 * Returns the #GType of #AdwViewSwitcherPolicy.
 *
 * Returns: the enum #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_view_switcher_policy_get_type(void);
/**
 * ADW_TYPE_JUSTIFY_MODE:
 *
 * Gets the #GType of #AdwJustifyMode.
 *
 * Since: 1.7
 */
#define ADW_TYPE_JUSTIFY_MODE (adw_justify_mode_get_type())
/**
 * adw_justify_mode_get_type:
 *
 * Returns the #GType of #AdwJustifyMode.
 *
 * Returns: the enum #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_justify_mode_get_type(void);
/**
 * ADW_TYPE_PACK_DIRECTION:
 *
 * Gets the #GType of #AdwPackDirection.
 *
 * Since: 1.7
 */
#define ADW_TYPE_PACK_DIRECTION (adw_pack_direction_get_type())
/**
 * adw_pack_direction_get_type:
 *
 * Returns the #GType of #AdwPackDirection.
 *
 * Returns: the enum #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_pack_direction_get_type(void);
/**
 * ADW_TYPE_WRAP_POLICY:
 *
 * Gets the #GType of #AdwWrapPolicy.
 *
 * Since: 1.7
 */
#define ADW_TYPE_WRAP_POLICY (adw_wrap_policy_get_type())
/**
 * adw_wrap_policy_get_type:
 *
 * Returns the #GType of #AdwWrapPolicy.
 *
 * Returns: the enum #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_wrap_policy_get_type(void);


/**
 * ADW_TYPE_ANIMATION_STATE:
 *
 * Gets the #GType of #AdwAnimationState.
 *
 * Since: 1.0
 */
#define ADW_TYPE_ANIMATION_STATE (adw_animation_state_get_type())
/**
 * adw_animation_state_get_type:
 *
 * Returns the #GType of #AdwAnimationState.
 *
 * Returns: the enum #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_animation_state_get_type(void);
/**
 * ADW_TYPE_DIALOG_PRESENTATION_MODE:
 *
 * Gets the #GType of #AdwDialogPresentationMode.
 *
 * Since: 1.5
 */
#define ADW_TYPE_DIALOG_PRESENTATION_MODE (adw_dialog_presentation_mode_get_type())
/**
 * adw_dialog_presentation_mode_get_type:
 *
 * Returns the #GType of #AdwDialogPresentationMode.
 *
 * Returns: the enum #GType
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GType adw_dialog_presentation_mode_get_type(void);
/**
 * ADW_TYPE_EASING:
 *
 * Gets the #GType of #AdwEasing.
 *
 * Since: 1.0
 */
#define ADW_TYPE_EASING (adw_easing_get_type())
/**
 * adw_easing_get_type:
 *
 * Returns the #GType of #AdwEasing.
 *
 * Returns: the enum #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_easing_get_type(void);
/**
 * ADW_TYPE_RESPONSE_APPEARANCE:
 *
 * Gets the #GType of #AdwResponseAppearance.
 *
 * Since: 1.6
 */
#define ADW_TYPE_RESPONSE_APPEARANCE (adw_response_appearance_get_type())
/**
 * adw_response_appearance_get_type:
 *
 * Returns the #GType of #AdwResponseAppearance.
 *
 * Returns: the enum #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_response_appearance_get_type(void);
/**
 * ADW_TYPE_TOAST_PRIORITY:
 *
 * Gets the #GType of #AdwToastPriority.
 *
 * Since: 1.0
 */
#define ADW_TYPE_TOAST_PRIORITY (adw_toast_priority_get_type())
/**
 * adw_toast_priority_get_type:
 *
 * Returns the #GType of #AdwToastPriority.
 *
 * Returns: the enum #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_toast_priority_get_type(void);

G_END_DECLS

#endif /* __ADW_ENUMS_H__ */
