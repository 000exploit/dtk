/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-animation-util header. */
#ifndef __ADW_ADW_ANIMATION_UTIL_H__
#define __ADW_ADW_ANIMATION_UTIL_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-animation-util
 * @title: AdwAnimationUtil
 * @short_description: Animation helper functions
 *
 * Animation helper functions
 */

G_BEGIN_DECLS

/**
 * adw_lerp:
 * @a: parameter
 * @b: parameter
 * @t: parameter
 *
 * Interpolates between @a and @b.
 *
 * Returns: the interpolated value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_lerp(double a, double b, double t);
/**
 * adw_get_enable_animations:
 * @widget: parameter
 *
 * Checks whether animations are enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_get_enable_animations(GtkWidget *widget);

G_END_DECLS

#endif /* __ADW_ADW_ANIMATION_UTIL_H__ */
