/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwClamp constraining container. */
#ifndef __ADW_CLAMP_H__
#define __ADW_CLAMP_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-length-unit.h"

/**
 * SECTION:adw-clamp
 * @title: AdwClamp
 * @short_description: Width-constrained container
 *
 * Width-constrained container.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_CLAMP:
 *
 * Gets the #GType of #AdwClamp.
 *
 * Since: 1.0
 */
#define ADW_TYPE_CLAMP (adw_clamp_get_type())
/**
 * adw_clamp_get_type:
 *
 * Returns the #GType of #AdwClamp.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_clamp_get_type(void);
/**
 * AdwClamp:
 *
 * Constrains its child to a maximum width (or height when oriented
 * vertically) and centers it. CSS node name is `clamp`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwClamp, adw_clamp, ADW, CLAMP, GtkWidget)

/**
 * adw_clamp_new:
 *
 * Creates a new #AdwClamp.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_clamp_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_clamp_get_child:
 * @self: an #AdwClamp
 *
 * Gets the child of @self.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_clamp_get_child(AdwClamp *self);
/**
 * adw_clamp_set_child:
 * @self: an #AdwClamp
 * @child: (nullable): the child widget
 *
 * Sets the child of @self.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_clamp_set_child(AdwClamp *self, GtkWidget *child);
/**
 * adw_clamp_get_maximum_size:
 * @self: an #AdwClamp
 *
 * Gets the maximum size allocated to the child.
 *
 * Returns: the maximum size
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int adw_clamp_get_maximum_size(AdwClamp *self);
/**
 * adw_clamp_set_maximum_size:
 * @self: an #AdwClamp
 * @maximum_size: the maximum size
 *
 * Sets the maximum size allocated to the child.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_clamp_set_maximum_size(AdwClamp *self, int maximum_size);
/**
 * adw_clamp_get_tightening_threshold:
 * @self: an #AdwClamp
 *
 * Gets the size above which the child is clamped.
 *
 * Returns: the tightening threshold
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int adw_clamp_get_tightening_threshold(AdwClamp *self);
/**
 * adw_clamp_set_tightening_threshold:
 * @self: an #AdwClamp
 * @tightening_threshold: the tightening threshold
 *
 * Sets the size above which the child is clamped.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_clamp_set_tightening_threshold(AdwClamp *self,
							     int tightening_threshold);
/**
 * adw_clamp_get_unit:
 * @self: an #AdwClamp
 *
 * Gets the length unit for maximum size and tightening threshold.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwLengthUnit adw_clamp_get_unit(AdwClamp *self);
/**
 * adw_clamp_set_unit:
 * @self: an #AdwClamp
 * @unit: the #AdwLengthUnit
 *
 * Sets the length unit for maximum size and tightening threshold.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_clamp_set_unit(AdwClamp *self, AdwLengthUnit unit);

G_END_DECLS

#endif /* __ADW_CLAMP_H__ */
