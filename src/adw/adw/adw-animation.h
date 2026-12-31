/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-animation header. */
#ifndef __ADW_ADW_ANIMATION_H__
#define __ADW_ADW_ANIMATION_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-animation-target.h"
#include "adw-enums.h"

/**
 * SECTION:adw-animation
 * @title: AdwAnimation
 * @short_description: Base class for animations
 *
 * Base class for animations
 */

G_BEGIN_DECLS

/**
 * ADW_DURATION_INFINITE:
 *
 * Infinite animation duration.
 *
 * Since: 1.0
 */
#define ADW_DURATION_INFINITE ((guint) 0xffffffff)
/**
 * ADW_TYPE_ANIMATION:
 *
 * Gets the #GType of #AdwAnimation.
 *
 * Since: 1.0
 */
#define ADW_TYPE_ANIMATION (adw_animation_get_type())
/**
 * adw_animation_get_type:
 *
 * Returns the #GType of #AdwAnimation.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_animation_get_type(void);
/**
 * AdwAnimationState:
 * @ADW_ANIMATION_IDLE: idle
 * @ADW_ANIMATION_PAUSED: paused
 * @ADW_ANIMATION_PLAYING: playing
 * @ADW_ANIMATION_FINISHED: finished
 *
 * State of an animation.
 *
 * Since: 1.0
 */
typedef enum {
	ADW_ANIMATION_IDLE,
	ADW_ANIMATION_PAUSED,
	ADW_ANIMATION_PLAYING,
	ADW_ANIMATION_FINISHED,
} AdwAnimationState;
/**
 * AdwAnimation:
 *
 * Base animation object driving an #AdwAnimationTarget.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwAnimation, adw_animation, ADW, ANIMATION, GObject)

/**
 * AdwAnimationClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwAnimation.
 *
 * Since: 1.0
 */
struct _AdwAnimationClass {
	GObjectClass parent_class;

	gpointer padding[4];
};
/**
 * adw_animation_get_widget:
 * @self: parameter
 *
 * Gets the widget driving the animation.
 *
 * Returns: (transfer none) (nullable): the widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget * adw_animation_get_widget(AdwAnimation *self);
/**
 * adw_animation_get_target:
 * @self: parameter
 *
 * Gets the target.
 *
 * Returns: (transfer none) (nullable): the target
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwAnimationTarget * adw_animation_get_target(AdwAnimation *self);
/**
 * adw_animation_set_target:
 * @self: parameter
 * @target: parameter
 *
 * Sets the target.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_animation_set_target(AdwAnimation *self, AdwAnimationTarget *target);
/**
 * adw_animation_get_value:
 * @self: parameter
 *
 * Gets the current value.
 *
 * Returns: the value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_animation_get_value(AdwAnimation *self);
/**
 * adw_animation_get_state:
 * @self: parameter
 *
 * Gets the animation state.
 *
 * Returns: the #AdwAnimationState
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwAnimationState adw_animation_get_state(AdwAnimation *self);
/**
 * adw_animation_play:
 * @self: parameter
 *
 * Starts the animation.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_animation_play(AdwAnimation *self);
/**
 * adw_animation_pause:
 * @self: an #AdwAnimation
 *
 * Pauses the animation.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_animation_pause(AdwAnimation *self);
/**
 * adw_animation_resume:
 * @self: an #AdwAnimation
 *
 * Resumes the animation.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_animation_resume(AdwAnimation *self);
/**
 * adw_animation_reset:
 * @self: an #AdwAnimation
 *
 * Resets the animation to idle.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_animation_reset(AdwAnimation *self);
/**
 * adw_animation_skip:
 * @self: an #AdwAnimation
 *
 * Skips to the end of the animation.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_animation_skip(AdwAnimation *self);
/**
 * adw_animation_get_follow_enable_animations_setting:
 * @self: parameter
 *
 * Gets whether the system animation setting is followed.
 *
 * Returns: %TRUE if followed
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 gboolean adw_animation_get_follow_enable_animations_setting(AdwAnimation *self);
/**
 * adw_animation_set_follow_enable_animations_setting:
 * @self: parameter
 * @setting: parameter
 *
 * Sets whether the system animation setting is followed.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_animation_set_follow_enable_animations_setting(AdwAnimation *self, gboolean setting);

G_END_DECLS

#endif /* __ADW_ADW_ANIMATION_H__ */
