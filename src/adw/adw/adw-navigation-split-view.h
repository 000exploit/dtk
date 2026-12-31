/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwNavigationSplitView widget. */
#ifndef __ADW_NAVIGATION_SPLIT_VIEW_H__
#define __ADW_NAVIGATION_SPLIT_VIEW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-length-unit.h"
#include "adw-navigation-view.h"

/**
 * SECTION:adw-navigation-split-view
 * @title: AdwNavigationSplitView
 * @short_description: Split view with navigation pages
 *
 * Split view with navigation pages.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_NAVIGATION_SPLIT_VIEW:
 *
 * Gets the #GType of #AdwNavigationSplitView.
 *
 * Since: 1.4
 */
#define ADW_TYPE_NAVIGATION_SPLIT_VIEW (adw_navigation_split_view_get_type())
/**
 * adw_navigation_split_view_get_type:
 *
 * Returns the #GType of #AdwNavigationSplitView.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_navigation_split_view_get_type(void);
/**
 * AdwNavigationSplitView:
 *
 * Presents two #AdwNavigationPage widgets (sidebar and content) side by
 * side, or as a single navigation view when collapsed. CSS node name is
 * `navigationsplitview`.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwNavigationSplitView, adw_navigation_split_view, ADW,
		     NAVIGATION_SPLIT_VIEW, GtkWidget)

/**
 * adw_navigation_split_view_new:
 *
 * Creates a new #AdwNavigationSplitView.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_navigation_split_view_new(void)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_navigation_split_view_get_sidebar:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the sidebar page.
 *
 * Returns: (transfer none) (nullable): the sidebar page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *
adw_navigation_split_view_get_sidebar(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_sidebar:
 * @self: an #AdwNavigationSplitView
 * @sidebar: (nullable): the sidebar page
 *
 * Sets the sidebar page.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_sidebar(AdwNavigationSplitView *self,
								 AdwNavigationPage *sidebar);
/**
 * adw_navigation_split_view_get_content:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the content page.
 *
 * Returns: (transfer none) (nullable): the content page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *
adw_navigation_split_view_get_content(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_content:
 * @self: an #AdwNavigationSplitView
 * @content: (nullable): the content page
 *
 * Sets the content page.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_content(AdwNavigationSplitView *self,
								 AdwNavigationPage *content);
/**
 * adw_navigation_split_view_get_sidebar_position:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the sidebar position.
 *
 * Returns: the #GtkPackType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GtkPackType
adw_navigation_split_view_get_sidebar_position(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_sidebar_position:
 * @self: an #AdwNavigationSplitView
 * @position: the #GtkPackType
 *
 * Sets the sidebar position.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void
adw_navigation_split_view_set_sidebar_position(AdwNavigationSplitView *self,
					      GtkPackType position);
/**
 * adw_navigation_split_view_get_collapsed:
 * @self: an #AdwNavigationSplitView
 *
 * Gets whether the split view is collapsed.
 *
 * Returns: %TRUE if collapsed
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_navigation_split_view_get_collapsed(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_collapsed:
 * @self: an #AdwNavigationSplitView
 * @collapsed: whether to collapse
 *
 * Sets whether the split view is collapsed.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_collapsed(AdwNavigationSplitView *self,
								  gboolean collapsed);
/**
 * adw_navigation_split_view_get_show_content:
 * @self: an #AdwNavigationSplitView
 *
 * Gets whether content is shown while collapsed.
 *
 * Returns: %TRUE if content is shown
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_navigation_split_view_get_show_content(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_show_content:
 * @self: an #AdwNavigationSplitView
 * @show_content: whether to show content
 *
 * Sets whether content is shown while collapsed.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_show_content(
	AdwNavigationSplitView *self, gboolean show_content);
/**
 * adw_navigation_split_view_get_min_sidebar_width:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the minimum sidebar width.
 *
 * Returns: the width
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double
adw_navigation_split_view_get_min_sidebar_width(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_min_sidebar_width:
 * @self: an #AdwNavigationSplitView
 * @width: the width
 *
 * Sets the minimum sidebar width.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_min_sidebar_width(
	AdwNavigationSplitView *self, double width);
/**
 * adw_navigation_split_view_get_max_sidebar_width:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the maximum sidebar width.
 *
 * Returns: the width
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double
adw_navigation_split_view_get_max_sidebar_width(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_max_sidebar_width:
 * @self: an #AdwNavigationSplitView
 * @width: the width
 *
 * Sets the maximum sidebar width.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_max_sidebar_width(
	AdwNavigationSplitView *self, double width);
/**
 * adw_navigation_split_view_get_sidebar_width_fraction:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the sidebar width fraction.
 *
 * Returns: the fraction
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double
adw_navigation_split_view_get_sidebar_width_fraction(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_sidebar_width_fraction:
 * @self: an #AdwNavigationSplitView
 * @fraction: the fraction
 *
 * Sets the sidebar width fraction.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_sidebar_width_fraction(
	AdwNavigationSplitView *self, double fraction);
/**
 * adw_navigation_split_view_get_sidebar_width_unit:
 * @self: an #AdwNavigationSplitView
 *
 * Gets the sidebar width unit.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwLengthUnit
adw_navigation_split_view_get_sidebar_width_unit(AdwNavigationSplitView *self);
/**
 * adw_navigation_split_view_set_sidebar_width_unit:
 * @self: an #AdwNavigationSplitView
 * @unit: the #AdwLengthUnit
 *
 * Sets the sidebar width unit.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_split_view_set_sidebar_width_unit(
	AdwNavigationSplitView *self, AdwLengthUnit unit);

G_END_DECLS

#endif /* __ADW_NAVIGATION_SPLIT_VIEW_H__ */
