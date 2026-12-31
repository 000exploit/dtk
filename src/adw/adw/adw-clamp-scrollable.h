/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwClampScrollable clamp widget for scrolled content. */
#ifndef __ADW_CLAMP_SCROLLABLE_H__
#define __ADW_CLAMP_SCROLLABLE_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-length-unit.h"

/**
 * SECTION:adw-clamp-scrollable
 * @title: AdwClampScrollable
 * @short_description: Clamped container for scrollable content
 *
 * Clamped container for scrollable content.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_CLAMP_SCROLLABLE:
 *
 * Gets the #GType of #AdwClampScrollable.
 *
 * Since: 1.0
 */
#define ADW_TYPE_CLAMP_SCROLLABLE (adw_clamp_scrollable_get_type())
/**
 * adw_clamp_scrollable_get_type:
 *
 * Returns the #GType of #AdwClampScrollable.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_clamp_scrollable_get_type(void);
/**
 * AdwClampScrollable:
 *
 * Variant of #AdwClamp intended for scrollable children. It clamps the
 * child width, centers it and gives the child its full natural height so a
 * surrounding #GtkScrolledWindow can scroll it. DTK exposes the scroll
 * adjustments as GObject properties instead of implementing GtkScrollable.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwClampScrollable, adw_clamp_scrollable, ADW, CLAMP_SCROLLABLE,
		     GtkWidget)

/**
 * adw_clamp_scrollable_new:
 *
 * Creates a new #AdwClampScrollable.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_clamp_scrollable_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_clamp_scrollable_get_child:
 * @self: an #AdwClampScrollable
 *
 * Gets the child of @self.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_clamp_scrollable_get_child(AdwClampScrollable *self);
/**
 * adw_clamp_scrollable_set_child:
 * @self: an #AdwClampScrollable
 * @child: (nullable): the child widget
 *
 * Sets the child of @self.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_clamp_scrollable_set_child(AdwClampScrollable *self,
							 GtkWidget *child);
/**
 * adw_clamp_scrollable_get_maximum_size:
 * @self: an #AdwClampScrollable
 *
 * Gets the maximum size allocated to the child.
 *
 * Returns: the maximum size
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int adw_clamp_scrollable_get_maximum_size(AdwClampScrollable *self);
/**
 * adw_clamp_scrollable_set_maximum_size:
 * @self: an #AdwClampScrollable
 * @maximum_size: the maximum size
 *
 * Sets the maximum size allocated to the child.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_clamp_scrollable_set_maximum_size(AdwClampScrollable *self,
								int maximum_size);
/**
 * adw_clamp_scrollable_get_tightening_threshold:
 * @self: an #AdwClampScrollable
 *
 * Gets the tightening threshold.
 *
 * Returns: the tightening threshold
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int
adw_clamp_scrollable_get_tightening_threshold(AdwClampScrollable *self);
/**
 * adw_clamp_scrollable_set_tightening_threshold:
 * @self: an #AdwClampScrollable
 * @tightening_threshold: the tightening threshold
 *
 * Sets the tightening threshold.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void
adw_clamp_scrollable_set_tightening_threshold(AdwClampScrollable *self,
					      int tightening_threshold);
/**
 * adw_clamp_scrollable_get_unit:
 * @self: an #AdwClampScrollable
 *
 * Gets the length unit.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwLengthUnit adw_clamp_scrollable_get_unit(AdwClampScrollable *self);
/**
 * adw_clamp_scrollable_set_unit:
 * @self: an #AdwClampScrollable
 * @unit: the #AdwLengthUnit
 *
 * Sets the length unit.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_clamp_scrollable_set_unit(AdwClampScrollable *self,
							 AdwLengthUnit unit);

G_END_DECLS

#endif /* __ADW_CLAMP_SCROLLABLE_H__ */
