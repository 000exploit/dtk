/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita length units. */
#ifndef __ADW_LENGTH_UNIT_H__
#define __ADW_LENGTH_UNIT_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-length-unit
 * @title: Length Units
 * @short_description: CSS length units
 *
 * CSS length units.
 */

G_BEGIN_DECLS

/**
 * AdwLengthUnit:
 * @ADW_LENGTH_UNIT_PX: pixels
 * @ADW_LENGTH_UNIT_PT: points (1/72 inch)
 * @ADW_LENGTH_UNIT_SP: scalable pixels, scaled with the widget scale factor
 *
 * Units for length properties and breakpoint conditions.
 *
 * Since: 1.4
 */
typedef enum {
	ADW_LENGTH_UNIT_PX,
	ADW_LENGTH_UNIT_PT,
	ADW_LENGTH_UNIT_SP,
} AdwLengthUnit;

/**
 * adw_length_unit_to_px:
 * @unit: a #AdwLengthUnit
 * @value: value in @unit
 * @settings: (nullable) a #GtkSettings (unused in DTK)
 *
 * Converts @value from @unit to pixels. DTK has no settings object and uses
 * 96 DPI and a scale factor of 1.
 *
 * Returns: the value in pixels
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double adw_length_unit_to_px(AdwLengthUnit unit, double value,
						   GtkSettings *settings);
/**
 * adw_length_unit_from_px:
 * @unit: a #AdwLengthUnit
 * @value: value in pixels
 * @settings: (nullable) a #GtkSettings (unused in DTK)
 *
 * Converts @value from pixels to @unit.
 *
 * Returns: the value in @unit
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double adw_length_unit_from_px(AdwLengthUnit unit, double value,
						     GtkSettings *settings);

G_END_DECLS

#endif /* __ADW_LENGTH_UNIT_H__ */
