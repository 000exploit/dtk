/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwBin single-child container. */
#ifndef __ADW_BIN_H__
#define __ADW_BIN_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-bin
 * @title: AdwBin
 * @short_description: Single-child container
 *
 * Single-child container.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_BIN:
 *
 * Gets the #GType of #AdwBin.
 *
 * Since: 1.0
 */
#define ADW_TYPE_BIN (adw_bin_get_type())
/**
 * adw_bin_get_type:
 *
 * Returns the #GType of #AdwBin.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_bin_get_type(void);
/**
 * AdwBin:
 *
 * A widget with a single child, passing measure, allocation and painting
 * through to it. CSS node name is `bin`.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwBin, adw_bin, ADW, BIN, GtkWidget)

/**
 * AdwBinClass:
 * @parent_class: the parent class
 *
 * Class structure of #AdwBin.
 *
 * Since: 1.0
 */
struct _AdwBinClass {
	GtkWidgetClass parent_class;
};

/**
 * adw_bin_new:
 *
 * Creates a new #AdwBin.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_bin_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_bin_get_child:
 * @self: an #AdwBin
 *
 * Gets the child of @self.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_bin_get_child(AdwBin *self);
/**
 * adw_bin_set_child:
 * @self: an #AdwBin
 * @child: (nullable): the child widget
 *
 * Sets the child of @self.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_bin_set_child(AdwBin *self, GtkWidget *child);

G_END_DECLS

#endif /* __ADW_BIN_H__ */
