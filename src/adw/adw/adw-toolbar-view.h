/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwToolbarView container. */
#ifndef __ADW_TOOLBAR_VIEW_H__
#define __ADW_TOOLBAR_VIEW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-enums.h"

/**
 * SECTION:adw-toolbar-view
 * @title: AdwToolbarView
 * @short_description: Container with top/bottom bars and content
 *
 * Container with top/bottom bars and content.
 */

G_BEGIN_DECLS

/**
 * AdwToolbarStyle:
 * @ADW_TOOLBAR_FLAT: flat transparent bars
 * @ADW_TOOLBAR_RAISED: opaque bars with raised styling
 * @ADW_TOOLBAR_RAISED_BORDER: raised bars with a border
 *
 * Style of the top and bottom bar areas.
 *
 * Since: 1.4
 */
typedef enum {
	ADW_TOOLBAR_FLAT,
	ADW_TOOLBAR_RAISED,
	ADW_TOOLBAR_RAISED_BORDER,
} AdwToolbarStyle;

/**
 * ADW_TYPE_TOOLBAR_VIEW:
 *
 * Gets the #GType of #AdwToolbarView.
 *
 * Since: 1.4
 */
#define ADW_TYPE_TOOLBAR_VIEW (adw_toolbar_view_get_type())
/**
 * adw_toolbar_view_get_type:
 *
 * Returns the #GType of #AdwToolbarView.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_toolbar_view_get_type(void);
/**
 * AdwToolbarView:
 *
 * A container with a main content widget plus stacked top and bottom bar
 * areas. CSS node name is `toolbarview`.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwToolbarView, adw_toolbar_view, ADW, TOOLBAR_VIEW, GtkWidget)

/**
 * adw_toolbar_view_new:
 *
 * Creates a new #AdwToolbarView.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_toolbar_view_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_toolbar_view_get_content:
 * @self: an #AdwToolbarView
 *
 * Gets the content widget.
 *
 * Returns: (transfer none) (nullable): the content widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_toolbar_view_get_content(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_content:
 * @self: an #AdwToolbarView
 * @content: (nullable): the content widget
 *
 * Sets the content widget.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_set_content(AdwToolbarView *self,
						       GtkWidget *content);
/**
 * adw_toolbar_view_add_top_bar:
 * @self: an #AdwToolbarView
 * @widget: a bar widget
 *
 * Adds @widget to the top bar area.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_add_top_bar(AdwToolbarView *self,
						       GtkWidget *widget);
/**
 * adw_toolbar_view_add_bottom_bar:
 * @self: an #AdwToolbarView
 * @widget: a bar widget
 *
 * Adds @widget to the bottom bar area.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_add_bottom_bar(AdwToolbarView *self,
							  GtkWidget *widget);
/**
 * adw_toolbar_view_remove:
 * @self: an #AdwToolbarView
 * @widget: a bar widget to remove
 *
 * Removes @widget from its bar area.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_remove(AdwToolbarView *self, GtkWidget *widget);
/**
 * adw_toolbar_view_get_top_bar_style:
 * @self: an #AdwToolbarView
 *
 * Gets the top bar style.
 *
 * Returns: the #AdwToolbarStyle
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwToolbarStyle adw_toolbar_view_get_top_bar_style(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_top_bar_style:
 * @self: an #AdwToolbarView
 * @style: the #AdwToolbarStyle
 *
 * Sets the top bar style.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_set_top_bar_style(AdwToolbarView *self,
							     AdwToolbarStyle style);
/**
 * adw_toolbar_view_get_bottom_bar_style:
 * @self: an #AdwToolbarView
 *
 * Gets the bottom bar style.
 *
 * Returns: the #AdwToolbarStyle
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwToolbarStyle
adw_toolbar_view_get_bottom_bar_style(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_bottom_bar_style:
 * @self: an #AdwToolbarView
 * @style: the #AdwToolbarStyle
 *
 * Sets the bottom bar style.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_set_bottom_bar_style(AdwToolbarView *self,
								AdwToolbarStyle style);
/**
 * adw_toolbar_view_get_reveal_top_bars:
 * @self: an #AdwToolbarView
 *
 * Gets whether top bars are revealed.
 *
 * Returns: %TRUE if revealed
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_toolbar_view_get_reveal_top_bars(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_reveal_top_bars:
 * @self: an #AdwToolbarView
 * @reveal: whether to reveal top bars
 *
 * Sets whether top bars are revealed.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_set_reveal_top_bars(AdwToolbarView *self,
							       gboolean reveal);
/**
 * adw_toolbar_view_get_reveal_bottom_bars:
 * @self: an #AdwToolbarView
 *
 * Gets whether bottom bars are revealed.
 *
 * Returns: %TRUE if revealed
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_toolbar_view_get_reveal_bottom_bars(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_reveal_bottom_bars:
 * @self: an #AdwToolbarView
 * @reveal: whether to reveal bottom bars
 *
 * Sets whether bottom bars are revealed.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_set_reveal_bottom_bars(AdwToolbarView *self,
								  gboolean reveal);
/**
 * adw_toolbar_view_get_extend_content_to_top_edge:
 * @self: an #AdwToolbarView
 *
 * Gets whether content extends under top bars.
 *
 * Returns: %TRUE if extending
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_toolbar_view_get_extend_content_to_top_edge(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_extend_content_to_top_edge:
 * @self: an #AdwToolbarView
 * @extend: whether content extends under top bars
 *
 * Sets whether content extends under top bars.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toolbar_view_set_extend_content_to_top_edge(AdwToolbarView *self,
									  gboolean extend);
/**
 * adw_toolbar_view_get_extend_content_to_bottom_edge:
 * @self: an #AdwToolbarView
 *
 * Gets whether content extends under bottom bars.
 *
 * Returns: %TRUE if extending
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_toolbar_view_get_extend_content_to_bottom_edge(AdwToolbarView *self);
/**
 * adw_toolbar_view_set_extend_content_to_bottom_edge:
 * @self: an #AdwToolbarView
 * @extend: whether content extends under bottom bars
 *
 * Sets whether content extends under bottom bars.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void
adw_toolbar_view_set_extend_content_to_bottom_edge(AdwToolbarView *self, gboolean extend);
/**
 * adw_toolbar_view_get_top_bar_height:
 * @self: an #AdwToolbarView
 *
 * Gets the current top bar height.
 *
 * Returns: the top bar height
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 int adw_toolbar_view_get_top_bar_height(AdwToolbarView *self);
/**
 * adw_toolbar_view_get_bottom_bar_height:
 * @self: an #AdwToolbarView
 *
 * Gets the current bottom bar height.
 *
 * Returns: the bottom bar height
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 int adw_toolbar_view_get_bottom_bar_height(AdwToolbarView *self);

G_END_DECLS

#endif /* __ADW_TOOLBAR_VIEW_H__ */
