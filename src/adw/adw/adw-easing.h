/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-easing header. */
#ifndef __ADW_ADW_EASING_H__
#define __ADW_ADW_EASING_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <glib.h>
#include "adw-enums.h"

/**
 * SECTION:adw-easing
 * @title: AdwEasing
 * @short_description: Easing functions for animations
 *
 * Easing functions for animations
 */

G_BEGIN_DECLS

/**
 * AdwEasing:
 * @ADW_LINEAR: linear easing
 * @ADW_EASE_IN_QUAD: quadratic ease in
 * @ADW_EASE_OUT_QUAD: quadratic ease out
 * @ADW_EASE_IN_OUT_QUAD: quadratic ease in-out
 * @ADW_EASE_IN_CUBIC: cubic ease in
 * @ADW_EASE_OUT_CUBIC: cubic ease out
 * @ADW_EASE_IN_OUT_CUBIC: cubic ease in-out
 * @ADW_EASE_IN_QUART: quartic ease in
 * @ADW_EASE_OUT_QUART: quartic ease out
 * @ADW_EASE_IN_OUT_QUART: quartic ease in-out
 * @ADW_EASE_IN_QUINT: quintic ease in
 * @ADW_EASE_OUT_QUINT: quintic ease out
 * @ADW_EASE_IN_OUT_QUINT: quintic ease in-out
 * @ADW_EASE_IN_SINE: sine ease in
 * @ADW_EASE_OUT_SINE: sine ease out
 * @ADW_EASE_IN_OUT_SINE: sine ease in-out
 * @ADW_EASE_IN_EXPO: exponential ease in
 * @ADW_EASE_OUT_EXPO: exponential ease out
 * @ADW_EASE_IN_OUT_EXPO: exponential ease in-out
 * @ADW_EASE_IN_CIRC: circular ease in
 * @ADW_EASE_OUT_CIRC: circular ease out
 * @ADW_EASE_IN_OUT_CIRC: circular ease in-out
 * @ADW_EASE_IN_ELASTIC: elastic ease in
 * @ADW_EASE_OUT_ELASTIC: elastic ease out
 * @ADW_EASE_IN_OUT_ELASTIC: elastic ease in-out
 * @ADW_EASE_IN_BACK: back ease in
 * @ADW_EASE_OUT_BACK: back ease out
 * @ADW_EASE_IN_OUT_BACK: back ease in-out
 * @ADW_EASE_IN_BOUNCE: bounce ease in
 * @ADW_EASE_OUT_BOUNCE: bounce ease out
 * @ADW_EASE_IN_OUT_BOUNCE: bounce ease in-out
 * @ADW_EASE: default ease
 * @ADW_EASE_IN: ease in
 * @ADW_EASE_OUT: ease out
 * @ADW_EASE_IN_OUT: ease in-out
 *
 * Easing functions for animations.
 *
 * Since: 1.0
 */
typedef enum {
	ADW_LINEAR,
	ADW_EASE_IN_QUAD,
	ADW_EASE_OUT_QUAD,
	ADW_EASE_IN_OUT_QUAD,
	ADW_EASE_IN_CUBIC,
	ADW_EASE_OUT_CUBIC,
	ADW_EASE_IN_OUT_CUBIC,
	ADW_EASE_IN_QUART,
	ADW_EASE_OUT_QUART,
	ADW_EASE_IN_OUT_QUART,
	ADW_EASE_IN_QUINT,
	ADW_EASE_OUT_QUINT,
	ADW_EASE_IN_OUT_QUINT,
	ADW_EASE_IN_SINE,
	ADW_EASE_OUT_SINE,
	ADW_EASE_IN_OUT_SINE,
	ADW_EASE_IN_EXPO,
	ADW_EASE_OUT_EXPO,
	ADW_EASE_IN_OUT_EXPO,
	ADW_EASE_IN_CIRC,
	ADW_EASE_OUT_CIRC,
	ADW_EASE_IN_OUT_CIRC,
	ADW_EASE_IN_ELASTIC,
	ADW_EASE_OUT_ELASTIC,
	ADW_EASE_IN_OUT_ELASTIC,
	ADW_EASE_IN_BACK,
	ADW_EASE_OUT_BACK,
	ADW_EASE_IN_OUT_BACK,
	ADW_EASE_IN_BOUNCE,
	ADW_EASE_OUT_BOUNCE,
	ADW_EASE_IN_OUT_BOUNCE,
	ADW_EASE,
	ADW_EASE_IN,
	ADW_EASE_OUT,
	ADW_EASE_IN_OUT,
} AdwEasing;

/**
 * adw_easing_ease:
 * @self: parameter
 * @value: parameter
 *
 * Evaluates an easing function.
 *
 * Returns: the eased value
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_easing_ease(AdwEasing self, double value);

G_END_DECLS

#endif /* __ADW_ADW_EASING_H__ */
