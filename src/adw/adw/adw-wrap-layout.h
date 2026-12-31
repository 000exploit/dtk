/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwWrapBox layout enumerations. */
#ifndef __ADW_WRAP_LAYOUT_H__
#define __ADW_WRAP_LAYOUT_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-wrap-layout
 * @title: Wrap Layout Enumerations
 * @short_description: Wrap box layout enumerations
 *
 * Wrap box layout enumerations.
 */

G_BEGIN_DECLS

/**
 * AdwJustifyMode:
 * @ADW_JUSTIFY_NONE: do not justify lines
 * @ADW_JUSTIFY_FILL: stretch children to fill each line
 * @ADW_JUSTIFY_SPREAD: distribute extra space between children
 *
 * Justification mode for #AdwWrapBox.
 *
 * Since: 1.7
 */
typedef enum {
	ADW_JUSTIFY_NONE,
	ADW_JUSTIFY_FILL,
	ADW_JUSTIFY_SPREAD,
} AdwJustifyMode;

/**
 * AdwPackDirection:
 * @ADW_PACK_START_TO_END: pack children from start to end
 * @ADW_PACK_END_TO_START: pack children from end to start
 *
 * Packing direction for #AdwWrapBox.
 *
 * Since: 1.7
 */
typedef enum {
	ADW_PACK_START_TO_END,
	ADW_PACK_END_TO_START,
} AdwPackDirection;

/**
 * AdwWrapPolicy:
 * @ADW_WRAP_MINIMUM: wrap after children shrink to minimum size
 * @ADW_WRAP_NATURAL: wrap when children no longer fit at natural size
 *
 * Wrapping policy for #AdwWrapBox.
 *
 * Since: 1.7
 */
typedef enum {
	ADW_WRAP_MINIMUM,
	ADW_WRAP_NATURAL,
} AdwWrapPolicy;

G_END_DECLS

#endif /* __ADW_WRAP_LAYOUT_H__ */
