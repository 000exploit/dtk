/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita style manager. */
#ifndef __ADW_STYLE_MANAGER_H__
#define __ADW_STYLE_MANAGER_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-accent-color.h"
#include "adw-enums.h"

/**
 * SECTION:adw-style-manager
 * @title: AdwStyleManager
 * @short_description: Application style and color scheme manager
 *
 * Application style and color scheme manager.
 */

G_BEGIN_DECLS

/**
 * AdwColorScheme:
 * @ADW_COLOR_SCHEME_DEFAULT: follow the system color scheme
 * @ADW_COLOR_SCHEME_FORCE_LIGHT: always use the light scheme
 * @ADW_COLOR_SCHEME_PREFER_LIGHT: prefer light, follow system if possible
 * @ADW_COLOR_SCHEME_PREFER_DARK: prefer dark, follow system if possible
 * @ADW_COLOR_SCHEME_FORCE_DARK: always use the dark scheme
 *
 * Application color scheme preference.
 *
 * Since: 1.0
 */
typedef enum {
	ADW_COLOR_SCHEME_DEFAULT,
	ADW_COLOR_SCHEME_FORCE_LIGHT,
	ADW_COLOR_SCHEME_PREFER_LIGHT,
	ADW_COLOR_SCHEME_PREFER_DARK,
	ADW_COLOR_SCHEME_FORCE_DARK,
} AdwColorScheme;

/**
 * ADW_TYPE_STYLE_MANAGER:
 *
 * Gets the #GType of #AdwStyleManager.
 *
 * Since: 1.0
 */
#define ADW_TYPE_STYLE_MANAGER (adw_style_manager_get_type())
/**
 * adw_style_manager_get_type:
 *
 * Returns the #GType of #AdwStyleManager.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_style_manager_get_type(void);
/**
 * AdwStyleManager:
 *
 * Application-wide style manager controlling dark mode, high contrast and
 * the accent color.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwStyleManager, adw_style_manager, ADW, STYLE_MANAGER, GObject)

/**
 * adw_style_manager_get_default:
 *
 * Gets the default style manager for the default display.
 *
 * Returns: (transfer none): the default #AdwStyleManager
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwStyleManager *adw_style_manager_get_default(void);
/**
 * adw_style_manager_get_for_display:
 * @display: a #GdkDisplay
 *
 * Gets the style manager for @display. DTK has a single process-wide manager.
 *
 * Returns: (transfer none): the #AdwStyleManager for @display
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwStyleManager *adw_style_manager_get_for_display(GdkDisplay *display);
/**
 * adw_style_manager_get_display:
 * @self: an #AdwStyleManager
 *
 * Gets the display associated with @self.
 *
 * Returns: (transfer none) (nullable): the #GdkDisplay
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GdkDisplay *adw_style_manager_get_display(AdwStyleManager *self);
/**
 * adw_style_manager_get_color_scheme:
 * @self: an #AdwStyleManager
 *
 * Gets the requested color scheme.
 *
 * Returns: the #AdwColorScheme
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwColorScheme adw_style_manager_get_color_scheme(AdwStyleManager *self);
/**
 * adw_style_manager_set_color_scheme:
 * @self: an #AdwStyleManager
 * @color_scheme: the new #AdwColorScheme
 *
 * Sets the requested color scheme and updates the active theme.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_style_manager_set_color_scheme(AdwStyleManager *self,
							     AdwColorScheme color_scheme);
/**
 * adw_style_manager_get_system_supports_color_schemes:
 * @self: an #AdwStyleManager
 *
 * Returns whether the system exposes a color scheme preference. DTK always
 * returns %FALSE (the default is dark).
 *
 * Returns: %FALSE
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean
adw_style_manager_get_system_supports_color_schemes(AdwStyleManager *self);
/**
 * adw_style_manager_get_dark:
 * @self: an #AdwStyleManager
 *
 * Returns whether the dark appearance is active.
 *
 * Returns: %TRUE if dark
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_style_manager_get_dark(AdwStyleManager *self);
/**
 * adw_style_manager_get_high_contrast:
 * @self: an #AdwStyleManager
 *
 * Returns whether high contrast appearance is active.
 *
 * Returns: %TRUE if high contrast
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_style_manager_get_high_contrast(AdwStyleManager *self);
/**
 * adw_style_manager_get_system_supports_accent_colors:
 * @self: an #AdwStyleManager
 *
 * Returns whether the system supports accent colors. DTK returns %FALSE.
 *
 * Returns: %FALSE
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 gboolean
adw_style_manager_get_system_supports_accent_colors(AdwStyleManager *self);
/**
 * adw_style_manager_get_accent_color:
 * @self: an #AdwStyleManager
 *
 * Gets the current accent color.
 *
 * Returns: the #AdwAccentColor
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 AdwAccentColor
adw_style_manager_get_accent_color(AdwStyleManager *self);
/**
 * adw_style_manager_get_accent_color_rgba:
 * @self: an #AdwStyleManager
 *
 * Gets the current accent color as a #GdkRGBA.
 *
 * Returns: (transfer full): a newly allocated #GdkRGBA
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GdkRGBA *adw_style_manager_get_accent_color_rgba(AdwStyleManager *self);
/**
 * adw_style_manager_get_document_font_name:
 * @self: an #AdwStyleManager
 *
 * Gets the document font name. DTK returns "Sans 10".
 *
 * Returns: (transfer none): the font name
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *
adw_style_manager_get_document_font_name(AdwStyleManager *self);
/**
 * adw_style_manager_get_monospace_font_name:
 * @self: an #AdwStyleManager
 *
 * Gets the monospace font name. DTK returns "Monospace 10".
 *
 * Returns: (transfer none): the font name
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *
adw_style_manager_get_monospace_font_name(AdwStyleManager *self);
/**
 * adw_style_manager_set_accent_color:
 * @self: an #AdwStyleManager
 * @accent_color: the new #AdwAccentColor
 *
 * DTK extension: selects the accent color used by the built-in theme and
 * updates all widgets.
 *
 * Since: 1.10
 */
ADW_AVAILABLE_IN_1_10 void adw_style_manager_set_accent_color(AdwStyleManager *self,
							       AdwAccentColor accent_color);
/**
 * adw_style_manager_set_high_contrast:
 * @self: an #AdwStyleManager
 * @high_contrast: whether to use high contrast
 *
 * DTK extension: enables or disables high contrast tokens and rules.
 *
 * Since: 1.10
 */
ADW_AVAILABLE_IN_1_10 void adw_style_manager_set_high_contrast(AdwStyleManager *self,
							       gboolean high_contrast);

G_END_DECLS

#endif /* __ADW_STYLE_MANAGER_H__ */
