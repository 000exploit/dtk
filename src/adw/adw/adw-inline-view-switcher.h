/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwInlineViewSwitcher widget. */
#ifndef __ADW_INLINE_VIEW_SWITCHER_H__
#define __ADW_INLINE_VIEW_SWITCHER_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-enums.h"
#include "adw-view-stack.h"

/**
 * SECTION:adw-inline-view-switcher
 * @title: AdwInlineViewSwitcher
 * @short_description: Inline stack page switcher
 *
 * Inline stack page switcher.
 */

G_BEGIN_DECLS

/**
 * AdwInlineViewSwitcherDisplayMode:
 * @ADW_INLINE_VIEW_SWITCHER_LABELS: show labels only
 * @ADW_INLINE_VIEW_SWITCHER_ICONS: show icons only
 * @ADW_INLINE_VIEW_SWITCHER_BOTH: show icons and labels
 *
 * Display mode of #AdwInlineViewSwitcher.
 *
 * Since: 1.7
 */
typedef enum {
	ADW_INLINE_VIEW_SWITCHER_LABELS,
	ADW_INLINE_VIEW_SWITCHER_ICONS,
	ADW_INLINE_VIEW_SWITCHER_BOTH,
} AdwInlineViewSwitcherDisplayMode;

/**
 * ADW_TYPE_INLINE_VIEW_SWITCHER:
 *
 * Gets the #GType of #AdwInlineViewSwitcher.
 *
 * Since: 1.7
 */
#define ADW_TYPE_INLINE_VIEW_SWITCHER (adw_inline_view_switcher_get_type())
/**
 * adw_inline_view_switcher_get_type:
 *
 * Returns the #GType of #AdwInlineViewSwitcher.
 *
 * Returns: the #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_inline_view_switcher_get_type(void);
/**
 * AdwInlineViewSwitcher:
 *
 * A compact inline view switcher for an #AdwViewStack. CSS node name is
 * `inline-view-switcher`.
 *
 * Since: 1.7
 */
G_DECLARE_FINAL_TYPE(AdwInlineViewSwitcher, adw_inline_view_switcher, ADW,
		     INLINE_VIEW_SWITCHER, GtkWidget)

/**
 * adw_inline_view_switcher_new:
 *
 * Creates a new #AdwInlineViewSwitcher.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GtkWidget *adw_inline_view_switcher_new(void)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_inline_view_switcher_get_stack:
 * @self: an #AdwInlineViewSwitcher
 *
 * Gets the stack.
 *
 * Returns: (transfer none) (nullable): the stack
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwViewStack *
adw_inline_view_switcher_get_stack(AdwInlineViewSwitcher *self);
/**
 * adw_inline_view_switcher_set_stack:
 * @self: an #AdwInlineViewSwitcher
 * @stack: (nullable): the stack
 *
 * Sets the stack.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_inline_view_switcher_set_stack(AdwInlineViewSwitcher *self,
							      AdwViewStack *stack);
/**
 * adw_inline_view_switcher_get_display_mode:
 * @self: an #AdwInlineViewSwitcher
 *
 * Gets the display mode.
 *
 * Returns: the #AdwInlineViewSwitcherDisplayMode
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwInlineViewSwitcherDisplayMode
adw_inline_view_switcher_get_display_mode(AdwInlineViewSwitcher *self);
/**
 * adw_inline_view_switcher_set_display_mode:
 * @self: an #AdwInlineViewSwitcher
 * @mode: the #AdwInlineViewSwitcherDisplayMode
 *
 * Sets the display mode.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_inline_view_switcher_set_display_mode(
	AdwInlineViewSwitcher *self, AdwInlineViewSwitcherDisplayMode mode);
/**
 * adw_inline_view_switcher_get_homogeneous:
 * @self: an #AdwInlineViewSwitcher
 *
 * Gets whether toggles have equal width.
 *
 * Returns: %TRUE if homogeneous
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean
adw_inline_view_switcher_get_homogeneous(AdwInlineViewSwitcher *self);
/**
 * adw_inline_view_switcher_set_homogeneous:
 * @self: an #AdwInlineViewSwitcher
 * @homogeneous: whether toggles have equal width
 *
 * Sets whether toggles have equal width.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_inline_view_switcher_set_homogeneous(
	AdwInlineViewSwitcher *self, gboolean homogeneous);
/**
 * adw_inline_view_switcher_get_can_shrink:
 * @self: an #AdwInlineViewSwitcher
 *
 * Gets whether toggles can shrink.
 *
 * Returns: %TRUE if they can shrink
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean
adw_inline_view_switcher_get_can_shrink(AdwInlineViewSwitcher *self);
/**
 * adw_inline_view_switcher_set_can_shrink:
 * @self: an #AdwInlineViewSwitcher
 * @can_shrink: whether toggles can shrink
 *
 * Sets whether toggles can shrink.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_inline_view_switcher_set_can_shrink(
	AdwInlineViewSwitcher *self, gboolean can_shrink);

G_END_DECLS

#endif /* __ADW_INLINE_VIEW_SWITCHER_H__ */
