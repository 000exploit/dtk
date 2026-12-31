/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwViewSwitcher widget. */
#ifndef __ADW_VIEW_SWITCHER_H__
#define __ADW_VIEW_SWITCHER_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-view-stack.h"

/**
 * SECTION:adw-view-switcher
 * @title: AdwViewSwitcher
 * @short_description: View stack switcher
 *
 * View stack switcher.
 */

G_BEGIN_DECLS

/**
 * AdwViewSwitcherPolicy:
 * @ADW_VIEW_SWITCHER_POLICY_NARROW: compact icon-only policy
 * @ADW_VIEW_SWITCHER_POLICY_WIDE: wide policy showing titles
 *
 * Display policy of #AdwViewSwitcher.
 *
 * Since: 1.0
 */
typedef enum {
	ADW_VIEW_SWITCHER_POLICY_NARROW,
	ADW_VIEW_SWITCHER_POLICY_WIDE,
} AdwViewSwitcherPolicy;

/**
 * ADW_TYPE_VIEW_SWITCHER:
 *
 * Gets the #GType of #AdwViewSwitcher.
 *
 * Since: 1.0
 */
#define ADW_TYPE_VIEW_SWITCHER (adw_view_switcher_get_type())
/**
 * adw_view_switcher_get_type:
 *
 * Returns the #GType of #AdwViewSwitcher.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_view_switcher_get_type(void);
/**
 * AdwViewSwitcher:
 *
 * A toggle group that switches the visible page of an #AdwViewStack. CSS
 * node name is `viewswitcher`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwViewSwitcher, adw_view_switcher, ADW, VIEW_SWITCHER, GtkWidget)

/**
 * adw_view_switcher_new:
 *
 * Creates a new #AdwViewSwitcher.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_view_switcher_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_view_switcher_get_policy:
 * @self: an #AdwViewSwitcher
 *
 * Gets the display policy.
 *
 * Returns: the #AdwViewSwitcherPolicy
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewSwitcherPolicy
adw_view_switcher_get_policy(AdwViewSwitcher *self);
/**
 * adw_view_switcher_set_policy:
 * @self: an #AdwViewSwitcher
 * @policy: the #AdwViewSwitcherPolicy
 *
 * Sets the display policy.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_switcher_set_policy(AdwViewSwitcher *self,
						       AdwViewSwitcherPolicy policy);
/**
 * adw_view_switcher_get_stack:
 * @self: an #AdwViewSwitcher
 *
 * Gets the stack.
 *
 * Returns: (transfer none) (nullable): the #AdwViewStack
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewStack *adw_view_switcher_get_stack(AdwViewSwitcher *self);
/**
 * adw_view_switcher_set_stack:
 * @self: an #AdwViewSwitcher
 * @stack: (nullable): the #AdwViewStack
 *
 * Sets the stack.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_switcher_set_stack(AdwViewSwitcher *self,
						       AdwViewStack *stack);

G_END_DECLS

#endif /* __ADW_VIEW_SWITCHER_H__ */
