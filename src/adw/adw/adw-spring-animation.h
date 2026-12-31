/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-spring-animation header. */
#ifndef __ADW_ADW_SPRING_ANIMATION_H__
#define __ADW_ADW_SPRING_ANIMATION_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-animation.h"
#include "adw-spring-params.h"

/**
 * SECTION:adw-spring-animation
 * @title: AdwSpringAnimation
 * @short_description: Physics-based spring animation
 *
 * Physics-based spring animation
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SPRING_ANIMATION:
 *
 * Gets the #GType of #AdwSpringAnimation.
 *
 * Since: 1.0
 */
#define ADW_TYPE_SPRING_ANIMATION (adw_spring_animation_get_type())
/**
 * adw_spring_animation_get_type:
 *
 * Returns the #GType of #AdwSpringAnimation.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_spring_animation_get_type(void);
/**
 * AdwSpringAnimation:
 *
 * A spring animation.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwSpringAnimation, adw_spring_animation, ADW, SPRING_ANIMATION, AdwAnimation)
/**
 * adw_spring_animation_new:
 * @widget: parameter
 * @from: parameter
 * @to: parameter
 * @spring_params: parameter
 * @target: parameter
 *
 * Creates a spring animation.
 *
 * Returns: (transfer full): a new animation
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwAnimation *adw_spring_animation_new(GtkWidget *widget, double from, double to, AdwSpringParams *spring_params, AdwAnimationTarget *target) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_spring_animation_get_value_from:
 * @self: parameter
 *
 * Gets the value from.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_animation_get_value_from(AdwSpringAnimation *self);
/**
 * adw_spring_animation_set_value_from:
 * @self: parameter
 * @value: parameter
 *
 * Sets the value from.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_animation_set_value_from(AdwSpringAnimation *self, double value);
/**
 * adw_spring_animation_get_value_to:
 * @self: parameter
 *
 * Gets the value to.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_animation_get_value_to(AdwSpringAnimation *self);
/**
 * adw_spring_animation_set_value_to:
 * @self: parameter
 * @value: parameter
 *
 * Sets the value to.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_animation_set_value_to(AdwSpringAnimation *self, double value);
/**
 * adw_spring_animation_get_spring_params:
 * @self: parameter
 *
 * Gets the spring params.
 *
 * Returns: (transfer none) (nullable): the params
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwSpringParams * adw_spring_animation_get_spring_params(AdwSpringAnimation *self);
/**
 * adw_spring_animation_set_spring_params:
 * @self: parameter
 * @params: parameter
 *
 * Sets the spring params.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_animation_set_spring_params(AdwSpringAnimation *self, AdwSpringParams * params);
/**
 * adw_spring_animation_get_initial_velocity:
 * @self: parameter
 *
 * Gets the initial velocity.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_animation_get_initial_velocity(AdwSpringAnimation *self);
/**
 * adw_spring_animation_set_initial_velocity:
 * @self: parameter
 * @velocity: parameter
 *
 * Sets the initial velocity.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_animation_set_initial_velocity(AdwSpringAnimation *self, double velocity);
/**
 * adw_spring_animation_get_epsilon:
 * @self: parameter
 *
 * Gets the epsilon.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_animation_get_epsilon(AdwSpringAnimation *self);
/**
 * adw_spring_animation_set_epsilon:
 * @self: parameter
 * @epsilon: parameter
 *
 * Sets the epsilon.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_animation_set_epsilon(AdwSpringAnimation *self, double epsilon);
/**
 * adw_spring_animation_get_clamp:
 * @self: parameter
 *
 * Gets the clamp.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_spring_animation_get_clamp(AdwSpringAnimation *self);
/**
 * adw_spring_animation_set_clamp:
 * @self: parameter
 * @clamp: parameter
 *
 * Sets the clamp.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_animation_set_clamp(AdwSpringAnimation *self, gboolean clamp);
/**
 * adw_spring_animation_get_estimated_duration:
 * @self: parameter
 *
 * Gets the estimated duration in milliseconds.
 *
 * Returns: the duration
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_spring_animation_get_estimated_duration(AdwSpringAnimation *self);
/**
 * adw_spring_animation_get_velocity:
 * @self: parameter
 *
 * Gets the current velocity.
 *
 * Returns: the velocity
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_animation_get_velocity(AdwSpringAnimation *self);
/**
 * adw_spring_animation_calculate_value:
 * @self: parameter
 * @time: parameter
 *
 * Calculates the value at @time milliseconds.
 *
 * Returns: the value
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 double adw_spring_animation_calculate_value(AdwSpringAnimation *self, guint time);
/**
 * adw_spring_animation_calculate_velocity:
 * @self: parameter
 * @time: parameter
 *
 * Calculates the velocity at @time milliseconds.
 *
 * Returns: the velocity
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 double adw_spring_animation_calculate_velocity(AdwSpringAnimation *self, guint time);

G_END_DECLS

#endif /* __ADW_ADW_SPRING_ANIMATION_H__ */
