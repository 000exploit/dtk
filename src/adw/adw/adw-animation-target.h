/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-animation-target header. */
#ifndef __ADW_ANIMATION_TARGET_H__
#define __ADW_ANIMATION_TARGET_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-animation-target
 * @title: AdwAnimationTarget
 * @short_description: Base class for animation value targets
 *
 * Base class for animation value targets.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_ANIMATION_TARGET:
 *
 * Gets the #GType of #AdwAnimationTarget.
 *
 * Since: 1.0
 */
#define ADW_TYPE_ANIMATION_TARGET (adw_animation_target_get_type())
/**
 * AdwAnimationTarget:
 *
 * Abstract target receiving animation values.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwAnimationTarget, adw_animation_target, ADW, ANIMATION_TARGET, GObject)
/**
 * AdwAnimationTargetClass:
 * @parent_class: parent class
 * @target_value: applies an animation value
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwAnimationTarget.
 *
 * Since: 1.0
 */
struct _AdwAnimationTargetClass {
	GObjectClass parent_class;
	void (*target_value)(AdwAnimationTarget *self, double value);
	gpointer padding[4];
};

/**
 * ADW_TYPE_NONE_ANIMATION_TARGET:
 *
 * Gets the #GType of #AdwNoneAnimationTarget.
 *
 * Since: 1.9
 */
#define ADW_TYPE_NONE_ANIMATION_TARGET (adw_none_animation_target_get_type())
/**
 * adw_none_animation_target_get_type:
 *
 * Returns the #GType of #AdwNoneAnimationTarget.
 *
 * Returns: the #GType
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 GType adw_none_animation_target_get_type(void);
/**
 * AdwNoneAnimationTarget:
 *
 * An animation target that discards values.
 *
 * Since: 1.9
 */
G_DECLARE_FINAL_TYPE(AdwNoneAnimationTarget, adw_none_animation_target, ADW, NONE_ANIMATION_TARGET, AdwAnimationTarget)
/**
 * adw_none_animation_target_new:
 *
 * Creates a target that discards values.
 *
 * Returns: (transfer full): a new target
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 AdwAnimationTarget *adw_none_animation_target_new(void) G_GNUC_WARN_UNUSED_RESULT;

/**
 * AdwAnimationTargetFunc:
 * @value: the animation value
 * @user_data: user data
 *
 * Callback invoked with each animation value.
 *
 * Since: 1.0
 */
typedef void (*AdwAnimationTargetFunc)(double value, gpointer user_data);
/**
 * ADW_TYPE_CALLBACK_ANIMATION_TARGET:
 *
 * Gets the #GType of #AdwCallbackAnimationTarget.
 *
 * Since: 1.0
 */
#define ADW_TYPE_CALLBACK_ANIMATION_TARGET (adw_callback_animation_target_get_type())
/**
 * adw_callback_animation_target_get_type:
 *
 * Returns the #GType of #AdwCallbackAnimationTarget.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_callback_animation_target_get_type(void);
/**
 * AdwCallbackAnimationTarget:
 *
 * An animation target calling a user callback.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwCallbackAnimationTarget, adw_callback_animation_target, ADW, CALLBACK_ANIMATION_TARGET, AdwAnimationTarget)
/**
 * adw_callback_animation_target_new:
 * @callback: the callback
 * @user_data: user data
 * @destroy: destroy notify for @user_data
 *
 * Creates a callback target.
 *
 * Returns: (transfer full): a new target
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwAnimationTarget *adw_callback_animation_target_new(AdwAnimationTargetFunc callback, gpointer user_data, GDestroyNotify destroy) G_GNUC_WARN_UNUSED_RESULT;

/**
 * ADW_TYPE_PROPERTY_ANIMATION_TARGET:
 *
 * Gets the #GType of #AdwPropertyAnimationTarget.
 *
 * Since: 1.2
 */
#define ADW_TYPE_PROPERTY_ANIMATION_TARGET (adw_property_animation_target_get_type())
/**
 * adw_property_animation_target_get_type:
 *
 * Returns the #GType of #AdwPropertyAnimationTarget.
 *
 * Returns: the #GType
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GType adw_property_animation_target_get_type(void);
/**
 * AdwPropertyAnimationTarget:
 *
 * An animation target animating a GObject property.
 *
 * Since: 1.2
 */
G_DECLARE_FINAL_TYPE(AdwPropertyAnimationTarget, adw_property_animation_target, ADW, PROPERTY_ANIMATION_TARGET, AdwAnimationTarget)
/**
 * adw_property_animation_target_new:
 * @object: the object
 * @property_name: the property name
 *
 * Creates a target animating an object property.
 *
 * Returns: (transfer full): a new target
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 AdwAnimationTarget *adw_property_animation_target_new(GObject *object, const char *property_name) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_property_animation_target_new_for_pspec:
 * @object: the object
 * @pspec: the property spec
 *
 * Creates a target animating a property spec.
 *
 * Returns: (transfer full): a new target
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 AdwAnimationTarget *adw_property_animation_target_new_for_pspec(GObject *object, GParamSpec *pspec) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_property_animation_target_get_object:
 * @self: a #AdwPropertyAnimationTarget
 *
 * Gets the target object.
 *
 * Returns: (transfer none) (nullable): the object
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GObject *adw_property_animation_target_get_object(AdwPropertyAnimationTarget *self);
/**
 * adw_property_animation_target_get_pspec:
 * @self: a #AdwPropertyAnimationTarget
 *
 * Gets the target property spec.
 *
 * Returns: (transfer none) (nullable): the pspec
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GParamSpec *adw_property_animation_target_get_pspec(AdwPropertyAnimationTarget *self);

/**
 * adw_animation_target_get_type:
 *
 * Returns the #GType of #AdwAnimationTarget.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_animation_target_get_type(void);

G_END_DECLS

#endif /* __ADW_ANIMATION_TARGET_H__ */
