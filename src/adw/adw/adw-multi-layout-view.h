/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwMultiLayoutView widget. */
#ifndef __ADW_MULTI_LAYOUT_VIEW_H__
#define __ADW_MULTI_LAYOUT_VIEW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-layout.h"

/**
 * SECTION:adw-multi-layout-view
 * @title: AdwMultiLayoutView
 * @short_description: View switching between multiple layouts
 *
 * View switching between multiple layouts.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_MULTI_LAYOUT_VIEW:
 *
 * Gets the #GType of #AdwMultiLayoutView.
 *
 * Since: 1.6
 */
#define ADW_TYPE_MULTI_LAYOUT_VIEW (adw_multi_layout_view_get_type())
/**
 * adw_multi_layout_view_get_type:
 *
 * Returns the #GType of #AdwMultiLayoutView.
 *
 * Returns: the #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_multi_layout_view_get_type(void);
/**
 * AdwMultiLayoutView:
 *
 * A widget switching between multiple #AdwLayout widgets while keeping a
 * map of id-tagged children that are inserted into matching #AdwLayoutSlot
 * widgets. CSS node name is `multilayoutview`.
 *
 * Since: 1.6
 */
G_DECLARE_FINAL_TYPE(AdwMultiLayoutView, adw_multi_layout_view, ADW, MULTI_LAYOUT_VIEW,
		     GtkWidget)

/**
 * adw_multi_layout_view_new:
 *
 * Creates a new #AdwMultiLayoutView.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkWidget *adw_multi_layout_view_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_multi_layout_view_get_layout:
 * @self: an #AdwMultiLayoutView
 *
 * Gets the current layout.
 *
 * Returns: (transfer none) (nullable): the current #AdwLayout
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 AdwLayout *adw_multi_layout_view_get_layout(AdwMultiLayoutView *self);
/**
 * adw_multi_layout_view_set_layout:
 * @self: an #AdwMultiLayoutView
 * @layout: (nullable): a layout added to @self
 *
 * Sets the current layout.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_multi_layout_view_set_layout(AdwMultiLayoutView *self,
							   AdwLayout *layout);
/**
 * adw_multi_layout_view_get_layout_name:
 * @self: an #AdwMultiLayoutView
 *
 * Gets the name of the current layout.
 *
 * Returns: (transfer none) (nullable): the layout name
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 const char *
adw_multi_layout_view_get_layout_name(AdwMultiLayoutView *self);
/**
 * adw_multi_layout_view_set_layout_name:
 * @self: an #AdwMultiLayoutView
 * @name: (nullable): a layout name
 *
 * Switches to the layout with @name.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_multi_layout_view_set_layout_name(AdwMultiLayoutView *self,
								const char *name);
/**
 * adw_multi_layout_view_add_layout:
 * @self: an #AdwMultiLayoutView
 * @layout: (transfer full): the layout to add
 *
 * Adds @layout, taking ownership of it.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_multi_layout_view_add_layout(AdwMultiLayoutView *self,
							   AdwLayout *layout);
/**
 * adw_multi_layout_view_remove_layout:
 * @self: an #AdwMultiLayoutView
 * @layout: the layout to remove
 *
 * Removes and destroys @layout.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_multi_layout_view_remove_layout(AdwMultiLayoutView *self,
							      AdwLayout *layout);
/**
 * adw_multi_layout_view_get_layout_by_name:
 * @self: an #AdwMultiLayoutView
 * @name: the layout name
 *
 * Finds a layout by name.
 *
 * Returns: (transfer none) (nullable): the layout
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 AdwLayout *
adw_multi_layout_view_get_layout_by_name(AdwMultiLayoutView *self, const char *name);
/**
 * adw_multi_layout_view_get_child:
 * @self: an #AdwMultiLayoutView
 * @id: the child ID
 *
 * Gets a child by ID.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkWidget *adw_multi_layout_view_get_child(AdwMultiLayoutView *self,
								const char *id);
/**
 * adw_multi_layout_view_set_child:
 * @self: an #AdwMultiLayoutView
 * @id: the child ID
 * @child: (nullable): the child widget
 *
 * Sets the child for @id and inserts it into a matching slot in the
 * current layout, if any.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_multi_layout_view_set_child(AdwMultiLayoutView *self,
							  const char *id,
							  GtkWidget *child);

G_END_DECLS

#endif /* __ADW_MULTI_LAYOUT_VIEW_H__ */
