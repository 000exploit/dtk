/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita spring parameters. */
#ifndef __ADW_SPRING_PARAMS_H__
#define __ADW_SPRING_PARAMS_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <glib-object.h>

/**
 * SECTION:adw-spring-params
 * @title: AdwSpringParams
 * @short_description: Spring animation parameters
 *
 * Spring animation parameters.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SPRING_PARAMS:
 *
 * Gets the #GType of #AdwSpringParams.
 *
 * Since: 1.0
 */
#define ADW_TYPE_SPRING_PARAMS (adw_spring_params_get_type())
/**
 * adw_spring_params_get_type:
 *
 * Returns the #GType of #AdwSpringParams.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_spring_params_get_type(void);
/**
 * AdwSpringParams:
 *
 * Parameters of a spring animation. DTK implements the refcounted data
 * container; spring animations themselves are added in a later batch.
 *
 * Since: 1.0
 */
typedef struct _AdwSpringParams AdwSpringParams;

/**
 * adw_spring_params_new:
 * @damping_ratio: damping ratio
 * @mass: mass
 * @stiffness: stiffness
 *
 * Creates spring parameters from a damping ratio.
 *
 * Returns: (transfer full): the new #AdwSpringParams
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwSpringParams *adw_spring_params_new(double damping_ratio, double mass,
							    double stiffness)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_spring_params_new_full:
 * @damping: damping
 * @mass: mass
 * @stiffness: stiffness
 *
 * Creates spring parameters from explicit damping.
 *
 * Returns: (transfer full): the new #AdwSpringParams
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwSpringParams *adw_spring_params_new_full(double damping, double mass,
								 double stiffness)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_spring_params_ref:
 * @self: an #AdwSpringParams
 *
 * Increases the reference count of @self.
 *
 * Returns: (transfer full): @self
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwSpringParams *adw_spring_params_ref(AdwSpringParams *self);
/**
 * adw_spring_params_unref:
 * @self: an #AdwSpringParams
 *
 * Decreases the reference count of @self.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_spring_params_unref(AdwSpringParams *self);
/**
 * adw_spring_params_get_damping:
 * @self: an #AdwSpringParams
 *
 * Gets the damping.
 *
 * Returns: the damping
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_params_get_damping(AdwSpringParams *self);
/**
 * adw_spring_params_get_damping_ratio:
 * @self: an #AdwSpringParams
 *
 * Gets the damping ratio.
 *
 * Returns: the damping ratio
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_params_get_damping_ratio(AdwSpringParams *self);
/**
 * adw_spring_params_get_mass:
 * @self: an #AdwSpringParams
 *
 * Gets the mass.
 *
 * Returns: the mass
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_params_get_mass(AdwSpringParams *self);
/**
 * adw_spring_params_get_stiffness:
 * @self: an #AdwSpringParams
 *
 * Gets the stiffness.
 *
 * Returns: the stiffness
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_spring_params_get_stiffness(AdwSpringParams *self);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(AdwSpringParams, adw_spring_params_unref)

G_END_DECLS

#endif /* __ADW_SPRING_PARAMS_H__ */
