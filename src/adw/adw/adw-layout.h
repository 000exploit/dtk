/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwLayout object. */
#ifndef __ADW_LAYOUT_H__
#define __ADW_LAYOUT_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-layout
 * @title: AdwLayout
 * @short_description: Layout description for AdwMultiLayoutView
 *
 * Layout description for AdwMultiLayoutView.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_LAYOUT:
 *
 * Gets the #GType of #AdwLayout.
 *
 * Since: 1.6
 */
#define ADW_TYPE_LAYOUT (adw_layout_get_type())
/**
 * adw_layout_get_type:
 *
 * Returns the #GType of #AdwLayout.
 *
 * Returns: the #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_layout_get_type(void);
/**
 * AdwLayout:
 *
 * An individual layout in an #AdwMultiLayoutView.
 *
 * Since: 1.6
 */
G_DECLARE_FINAL_TYPE(AdwLayout, adw_layout, ADW, LAYOUT, GObject)

/**
 * adw_layout_new:
 * @content: the content widget
 *
 * Creates a new #AdwLayout containing @content.
 *
 * Returns: (transfer full): the new #AdwLayout
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 AdwLayout *adw_layout_new(GtkWidget *content) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_layout_get_content:
 * @self: an #AdwLayout
 *
 * Gets the content widget.
 *
 * Returns: (transfer none) (nullable): the content widget
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkWidget *adw_layout_get_content(AdwLayout *self);
/**
 * adw_layout_get_name:
 * @self: an #AdwLayout
 *
 * Gets the layout name.
 *
 * Returns: (transfer none) (nullable): the name
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 const char *adw_layout_get_name(AdwLayout *self);
/**
 * adw_layout_set_name:
 * @self: an #AdwLayout
 * @name: (nullable): the name
 *
 * Sets the layout name.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_layout_set_name(AdwLayout *self, const char *name);

G_END_DECLS

#endif /* __ADW_LAYOUT_H__ */
