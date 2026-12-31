/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwOverlaySplitView widget. */
#ifndef __ADW_OVERLAY_SPLIT_VIEW_H__
#define __ADW_OVERLAY_SPLIT_VIEW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-length-unit.h"

/**
 * SECTION:adw-overlay-split-view
 * @title: AdwOverlaySplitView
 * @short_description: Sidebar and content split view
 *
 * Sidebar and content split view.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_OVERLAY_SPLIT_VIEW:
 *
 * Gets the #GType of #AdwOverlaySplitView.
 *
 * Since: 1.4
 */
#define ADW_TYPE_OVERLAY_SPLIT_VIEW (adw_overlay_split_view_get_type())
/**
 * adw_overlay_split_view_get_type:
 *
 * Returns the #GType of #AdwOverlaySplitView.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_overlay_split_view_get_type(void);
/**
 * AdwOverlaySplitView:
 *
 * Presents a sidebar beside content or, when collapsed, as an overlay above
 * the content with a scrim. CSS node name is `overlaysplitview`.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwOverlaySplitView, adw_overlay_split_view, ADW,
		     OVERLAY_SPLIT_VIEW, GtkWidget)

/**
 * adw_overlay_split_view_new:
 *
 * Creates a new #AdwOverlaySplitView.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_overlay_split_view_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_overlay_split_view_get_sidebar:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the sidebar widget.
 *
 * Returns: (transfer none) (nullable): the sidebar
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_overlay_split_view_get_sidebar(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_sidebar:
 * @self: an #AdwOverlaySplitView
 * @sidebar: (nullable): the sidebar widget
 *
 * Sets the sidebar widget.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_sidebar(AdwOverlaySplitView *self,
							      GtkWidget *sidebar);
/**
 * adw_overlay_split_view_get_content:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the content widget.
 *
 * Returns: (transfer none) (nullable): the content
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_overlay_split_view_get_content(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_content:
 * @self: an #AdwOverlaySplitView
 * @content: (nullable): the content widget
 *
 * Sets the content widget.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_content(AdwOverlaySplitView *self,
							      GtkWidget *content);
/**
 * adw_overlay_split_view_get_collapsed:
 * @self: an #AdwOverlaySplitView
 *
 * Gets whether the split view is collapsed.
 *
 * Returns: %TRUE if collapsed
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_overlay_split_view_get_collapsed(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_collapsed:
 * @self: an #AdwOverlaySplitView
 * @collapsed: whether to collapse
 *
 * Sets whether the split view is collapsed. Unless the sidebar is pinned,
 * collapsing hides it and uncollapsing shows it.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_collapsed(AdwOverlaySplitView *self,
							       gboolean collapsed);
/**
 * adw_overlay_split_view_get_sidebar_position:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the sidebar position.
 *
 * Returns: the #GtkPackType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkPackType
adw_overlay_split_view_get_sidebar_position(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_sidebar_position:
 * @self: an #AdwOverlaySplitView
 * @position: the #GtkPackType
 *
 * Sets the sidebar position.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void
adw_overlay_split_view_set_sidebar_position(AdwOverlaySplitView *self, GtkPackType position);
/**
 * adw_overlay_split_view_get_show_sidebar:
 * @self: an #AdwOverlaySplitView
 *
 * Gets whether the sidebar is shown.
 *
 * Returns: %TRUE if shown
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_overlay_split_view_get_show_sidebar(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_show_sidebar:
 * @self: an #AdwOverlaySplitView
 * @show_sidebar: whether to show the sidebar
 *
 * Sets whether the sidebar is shown.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_show_sidebar(
	AdwOverlaySplitView *self, gboolean show_sidebar);
/**
 * adw_overlay_split_view_get_pin_sidebar:
 * @self: an #AdwOverlaySplitView
 *
 * Gets whether collapsing leaves the sidebar state untouched.
 *
 * Returns: %TRUE if pinned
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_overlay_split_view_get_pin_sidebar(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_pin_sidebar:
 * @self: an #AdwOverlaySplitView
 * @pin_sidebar: whether to pin the sidebar
 *
 * Sets whether collapsing/uncollapsing automatically changes the sidebar
 * visibility.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_pin_sidebar(AdwOverlaySplitView *self,
								  gboolean pin_sidebar);
/**
 * adw_overlay_split_view_get_enable_show_gesture:
 * @self: an #AdwOverlaySplitView
 *
 * Gets whether the show gesture is enabled (stored only).
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_overlay_split_view_get_enable_show_gesture(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_enable_show_gesture:
 * @self: an #AdwOverlaySplitView
 * @enable_show_gesture: whether to enable the show gesture
 *
 * Sets whether the show gesture is enabled (stored only).
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_enable_show_gesture(
	AdwOverlaySplitView *self, gboolean enable_show_gesture);
/**
 * adw_overlay_split_view_get_enable_hide_gesture:
 * @self: an #AdwOverlaySplitView
 *
 * Gets whether the hide gesture is enabled (stored only).
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_overlay_split_view_get_enable_hide_gesture(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_enable_hide_gesture:
 * @self: an #AdwOverlaySplitView
 * @enable_hide_gesture: whether to enable the hide gesture
 *
 * Sets whether the hide gesture is enabled (stored only).
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_enable_hide_gesture(
	AdwOverlaySplitView *self, gboolean enable_hide_gesture);
/**
 * adw_overlay_split_view_get_min_sidebar_width:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the minimum sidebar width.
 *
 * Returns: the width
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double
adw_overlay_split_view_get_min_sidebar_width(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_min_sidebar_width:
 * @self: an #AdwOverlaySplitView
 * @width: the width
 *
 * Sets the minimum sidebar width.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_min_sidebar_width(
	AdwOverlaySplitView *self, double width);
/**
 * adw_overlay_split_view_get_max_sidebar_width:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the maximum sidebar width.
 *
 * Returns: the width
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double
adw_overlay_split_view_get_max_sidebar_width(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_max_sidebar_width:
 * @self: an #AdwOverlaySplitView
 * @width: the width
 *
 * Sets the maximum sidebar width.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_max_sidebar_width(
	AdwOverlaySplitView *self, double width);
/**
 * adw_overlay_split_view_get_sidebar_width_fraction:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the sidebar width fraction.
 *
 * Returns: the fraction
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 double
adw_overlay_split_view_get_sidebar_width_fraction(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_sidebar_width_fraction:
 * @self: an #AdwOverlaySplitView
 * @fraction: the fraction
 *
 * Sets the sidebar width fraction.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_sidebar_width_fraction(
	AdwOverlaySplitView *self, double fraction);
/**
 * adw_overlay_split_view_get_sidebar_width_unit:
 * @self: an #AdwOverlaySplitView
 *
 * Gets the sidebar width unit.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwLengthUnit
adw_overlay_split_view_get_sidebar_width_unit(AdwOverlaySplitView *self);
/**
 * adw_overlay_split_view_set_sidebar_width_unit:
 * @self: an #AdwOverlaySplitView
 * @unit: the #AdwLengthUnit
 *
 * Sets the sidebar width unit.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_overlay_split_view_set_sidebar_width_unit(
	AdwOverlaySplitView *self, AdwLengthUnit unit);

G_END_DECLS

#endif /* __ADW_OVERLAY_SPLIT_VIEW_H__ */
