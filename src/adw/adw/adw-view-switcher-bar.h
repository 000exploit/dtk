/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwViewSwitcherBar widget. */
#ifndef __ADW_VIEW_SWITCHER_BAR_H__
#define __ADW_VIEW_SWITCHER_BAR_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-view-switcher.h"

/**
 * SECTION:adw-view-switcher-bar
 * @title: AdwViewSwitcherBar
 * @short_description: Bottom bar view switcher
 *
 * Bottom bar view switcher.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_VIEW_SWITCHER_BAR:
 *
 * Gets the #GType of #AdwViewSwitcherBar.
 *
 * Since: 1.0
 */
#define ADW_TYPE_VIEW_SWITCHER_BAR (adw_view_switcher_bar_get_type())
/**
 * adw_view_switcher_bar_get_type:
 *
 * Returns the #GType of #AdwViewSwitcherBar.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_view_switcher_bar_get_type(void);
/**
 * AdwViewSwitcherBar:
 *
 * A bottom bar containing an #AdwViewSwitcher that can be revealed. CSS
 * node name is `viewswitcherbar` with class `viewswitcher-bar`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwViewSwitcherBar, adw_view_switcher_bar, ADW, VIEW_SWITCHER_BAR,
		     GtkWidget)

/**
 * adw_view_switcher_bar_new:
 *
 * Creates a new #AdwViewSwitcherBar.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_view_switcher_bar_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_view_switcher_bar_get_stack:
 * @self: an #AdwViewSwitcherBar
 *
 * Gets the stack.
 *
 * Returns: (transfer none) (nullable): the stack
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewStack *adw_view_switcher_bar_get_stack(AdwViewSwitcherBar *self);
/**
 * adw_view_switcher_bar_set_stack:
 * @self: an #AdwViewSwitcherBar
 * @stack: (nullable): the stack
 *
 * Sets the stack.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_switcher_bar_set_stack(AdwViewSwitcherBar *self,
							   AdwViewStack *stack);
/**
 * adw_view_switcher_bar_get_reveal:
 * @self: an #AdwViewSwitcherBar
 *
 * Gets whether the bar is revealed.
 *
 * Returns: %TRUE if revealed
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_view_switcher_bar_get_reveal(AdwViewSwitcherBar *self);
/**
 * adw_view_switcher_bar_set_reveal:
 * @self: an #AdwViewSwitcherBar
 * @reveal: whether to reveal
 *
 * Sets whether the bar is revealed.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_switcher_bar_set_reveal(AdwViewSwitcherBar *self,
							    gboolean reveal);

G_END_DECLS

#endif /* __ADW_VIEW_SWITCHER_BAR_H__ */
