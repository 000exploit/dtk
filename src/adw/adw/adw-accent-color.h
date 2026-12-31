/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita accent colors. */
#ifndef __ADW_ACCENT_COLOR_H__
#define __ADW_ACCENT_COLOR_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-accent-color
 * @title: Accent Colors
 * @short_description: Accent color enumeration and conversions
 *
 * Accent color enumeration and conversions.
 */

G_BEGIN_DECLS

/**
 * AdwAccentColor:
 * @ADW_ACCENT_COLOR_BLUE: blue accent
 * @ADW_ACCENT_COLOR_TEAL: teal accent
 * @ADW_ACCENT_COLOR_GREEN: green accent
 * @ADW_ACCENT_COLOR_YELLOW: yellow accent
 * @ADW_ACCENT_COLOR_ORANGE: orange accent
 * @ADW_ACCENT_COLOR_RED: red accent
 * @ADW_ACCENT_COLOR_PINK: pink accent
 * @ADW_ACCENT_COLOR_PURPLE: purple accent
 * @ADW_ACCENT_COLOR_SLATE: slate accent
 *
 * Named accent colors used by #AdwStyleManager.
 *
 * Since: 1.6
 */
typedef enum {
	ADW_ACCENT_COLOR_BLUE,
	ADW_ACCENT_COLOR_TEAL,
	ADW_ACCENT_COLOR_GREEN,
	ADW_ACCENT_COLOR_YELLOW,
	ADW_ACCENT_COLOR_ORANGE,
	ADW_ACCENT_COLOR_RED,
	ADW_ACCENT_COLOR_PINK,
	ADW_ACCENT_COLOR_PURPLE,
	ADW_ACCENT_COLOR_SLATE,
} AdwAccentColor;

/**
 * adw_accent_color_to_rgba:
 * @self: an #AdwAccentColor
 * @rgba: (out caller-allocates): return location for the color
 *
 * Converts @self to an opaque #GdkRGBA.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_accent_color_to_rgba(AdwAccentColor self, GdkRGBA *rgba);
/**
 * adw_accent_color_to_standalone_rgba:
 * @self: an #AdwAccentColor
 * @dark: whether the background is dark
 * @rgba: (out caller-allocates): return location for the color
 *
 * Converts @self to a color suitable for standalone use on a dark or light
 * background.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_accent_color_to_standalone_rgba(AdwAccentColor self,
							       gboolean dark, GdkRGBA *rgba);
/**
 * adw_rgba_to_standalone:
 * @rgba: a #GdkRGBA
 * @dark: whether the background is dark
 * @standalone_rgba: (out caller-allocates): return location for the result
 *
 * Adapts @rgba for standalone use against a dark or light background.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_rgba_to_standalone(const GdkRGBA *rgba, gboolean dark,
						  GdkRGBA *standalone_rgba);

G_END_DECLS

#endif /* __ADW_ACCENT_COLOR_H__ */
