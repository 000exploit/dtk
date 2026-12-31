/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-timed-animation header. */
#ifndef __ADW_ADW_TIMED_ANIMATION_H__
#define __ADW_ADW_TIMED_ANIMATION_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-animation.h"
#include "adw-easing.h"

/**
 * SECTION:adw-timed-animation
 * @title: AdwTimedAnimation
 * @short_description: Time-based animation
 *
 * Time-based animation
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_TIMED_ANIMATION:
 *
 * Gets the #GType of #AdwTimedAnimation.
 *
 * Since: 1.0
 */
#define ADW_TYPE_TIMED_ANIMATION (adw_timed_animation_get_type())
/**
 * adw_timed_animation_get_type:
 *
 * Returns the #GType of #AdwTimedAnimation.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_timed_animation_get_type(void);
/**
 * AdwTimedAnimation:
 *
 * A time-based animation with duration and easing.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwTimedAnimation, adw_timed_animation, ADW, TIMED_ANIMATION, AdwAnimation)
/**
 * adw_timed_animation_new:
 * @widget: parameter
 * @from: parameter
 * @to: parameter
 * @duration: parameter
 * @target: parameter
 *
 * Creates a timed animation.
 *
 * Returns: (transfer full): a new animation
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwAnimation *adw_timed_animation_new(GtkWidget *widget, double from, double to, guint duration, AdwAnimationTarget *target) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_timed_animation_get_value_from:
 * @self: parameter
 *
 * Gets the value from.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_timed_animation_get_value_from(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_value_from:
 * @self: parameter
 * @value: parameter
 *
 * Sets the value from.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_value_from(AdwTimedAnimation *self, double value);
/**
 * adw_timed_animation_get_value_to:
 * @self: parameter
 *
 * Gets the value to.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_timed_animation_get_value_to(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_value_to:
 * @self: parameter
 * @value: parameter
 *
 * Sets the value to.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_value_to(AdwTimedAnimation *self, double value);
/**
 * adw_timed_animation_get_duration:
 * @self: parameter
 *
 * Gets the duration.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_timed_animation_get_duration(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_duration:
 * @self: parameter
 * @value: parameter
 *
 * Sets the duration.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_duration(AdwTimedAnimation *self, guint value);
/**
 * adw_timed_animation_get_easing:
 * @self: parameter
 *
 * Gets the easing.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwEasing adw_timed_animation_get_easing(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_easing:
 * @self: parameter
 * @value: parameter
 *
 * Sets the easing.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_easing(AdwTimedAnimation *self, AdwEasing value);
/**
 * adw_timed_animation_get_repeat_count:
 * @self: parameter
 *
 * Gets the repeat count.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_timed_animation_get_repeat_count(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_repeat_count:
 * @self: parameter
 * @value: parameter
 *
 * Sets the repeat count.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_repeat_count(AdwTimedAnimation *self, guint value);
/**
 * adw_timed_animation_get_reverse:
 * @self: parameter
 *
 * Gets the reverse.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_timed_animation_get_reverse(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_reverse:
 * @self: parameter
 * @value: parameter
 *
 * Sets the reverse.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_reverse(AdwTimedAnimation *self, gboolean value);
/**
 * adw_timed_animation_get_alternate:
 * @self: parameter
 *
 * Gets the alternate.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_timed_animation_get_alternate(AdwTimedAnimation *self);
/**
 * adw_timed_animation_set_alternate:
 * @self: parameter
 * @value: parameter
 *
 * Sets the alternate.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_timed_animation_set_alternate(AdwTimedAnimation *self, gboolean value);

G_END_DECLS

#endif /* __ADW_ADW_TIMED_ANIMATION_H__ */
