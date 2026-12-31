/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwHeaderBar widget. */
#ifndef __ADW_HEADER_BAR_H__
#define __ADW_HEADER_BAR_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-enums.h"

/**
 * SECTION:adw-header-bar
 * @title: AdwHeaderBar
 * @short_description: Window header bar with navigation integration
 *
 * Window header bar with navigation integration.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_HEADER_BAR:
 *
 * Gets the #GType of #AdwHeaderBar.
 *
 * Since: 1.0
 */
#define ADW_TYPE_HEADER_BAR (adw_header_bar_get_type())
/**
 * adw_header_bar_get_type:
 *
 * Returns the #GType of #AdwHeaderBar.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_header_bar_get_type(void);
/**
 * AdwHeaderBar:
 *
 * A titlebar widget with start, center and end areas, window controls and
 * optional navigation back button integration. CSS node name is `headerbar`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwHeaderBar, adw_header_bar, ADW, HEADER_BAR, GtkWidget)

/**
 * AdwCenteringPolicy:
 * @ADW_CENTERING_POLICY_LOOSE: center title with loose constraints
 * @ADW_CENTERING_POLICY_STRICT: keep title strictly centered
 *
 * Title centering policy for #AdwHeaderBar.
 *
 * Since: 1.0
 */
typedef enum {
	ADW_CENTERING_POLICY_LOOSE,
	ADW_CENTERING_POLICY_STRICT,
} AdwCenteringPolicy;

/**
 * adw_header_bar_new:
 *
 * Creates a new #AdwHeaderBar.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_header_bar_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_header_bar_pack_start:
 * @self: an #AdwHeaderBar
 * @child: the widget to pack
 *
 * Packs @child at the start of the header bar.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_pack_start(AdwHeaderBar *self, GtkWidget *child);
/**
 * adw_header_bar_pack_end:
 * @self: an #AdwHeaderBar
 * @child: the widget to pack
 *
 * Packs @child at the end of the header bar.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_pack_end(AdwHeaderBar *self, GtkWidget *child);
/**
 * adw_header_bar_remove:
 * @self: an #AdwHeaderBar
 * @child: the widget to remove
 *
 * Removes @child from the header bar.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_remove(AdwHeaderBar *self, GtkWidget *child);
/**
 * adw_header_bar_get_title_widget:
 * @self: an #AdwHeaderBar
 *
 * Gets the title widget.
 *
 * Returns: (transfer none) (nullable): the title widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_header_bar_get_title_widget(AdwHeaderBar *self);
/**
 * adw_header_bar_set_title_widget:
 * @self: an #AdwHeaderBar
 * @title_widget: (nullable): the title widget
 *
 * Sets the centered title widget.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_set_title_widget(AdwHeaderBar *self,
							  GtkWidget *title_widget);
/**
 * adw_header_bar_get_show_start_title_buttons:
 * @self: an #AdwHeaderBar
 *
 * Gets whether start-side title buttons are shown.
 *
 * Returns: %TRUE if shown
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean
adw_header_bar_get_show_start_title_buttons(AdwHeaderBar *self);
/**
 * adw_header_bar_set_show_start_title_buttons:
 * @self: an #AdwHeaderBar
 * @setting: whether to show start-side title buttons
 *
 * Sets whether start-side title buttons are shown.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_set_show_start_title_buttons(AdwHeaderBar *self,
								      gboolean setting);
/**
 * adw_header_bar_get_show_end_title_buttons:
 * @self: an #AdwHeaderBar
 *
 * Gets whether end-side title buttons are shown.
 *
 * Returns: %TRUE if shown
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean
adw_header_bar_get_show_end_title_buttons(AdwHeaderBar *self);
/**
 * adw_header_bar_set_show_end_title_buttons:
 * @self: an #AdwHeaderBar
 * @setting: whether to show end-side title buttons
 *
 * Sets whether end-side title buttons are shown.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_set_show_end_title_buttons(AdwHeaderBar *self,
								    gboolean setting);
/**
 * adw_header_bar_get_show_back_button:
 * @self: an #AdwHeaderBar
 *
 * Gets whether the back button is allowed to show.
 *
 * Returns: %TRUE if allowed
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_header_bar_get_show_back_button(AdwHeaderBar *self);
/**
 * adw_header_bar_set_show_back_button:
 * @self: an #AdwHeaderBar
 * @show_back_button: whether to show the back button
 *
 * Sets whether the back button is allowed to show inside a
 * #AdwNavigationView.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_header_bar_set_show_back_button(AdwHeaderBar *self,
							      gboolean show_back_button);
/**
 * adw_header_bar_get_decoration_layout:
 * @self: an #AdwHeaderBar
 *
 * Gets the decoration layout string.
 *
 * Returns: (transfer none) (nullable): the layout
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_header_bar_get_decoration_layout(AdwHeaderBar *self);
/**
 * adw_header_bar_set_decoration_layout:
 * @self: an #AdwHeaderBar
 * @layout: (nullable): the decoration layout
 *
 * Sets the decoration layout string passed to window controls.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_set_decoration_layout(AdwHeaderBar *self,
							       const char *layout);
/**
 * adw_header_bar_get_centering_policy:
 * @self: an #AdwHeaderBar
 *
 * Gets the title centering policy.
 *
 * Returns: the #AdwCenteringPolicy
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwCenteringPolicy
adw_header_bar_get_centering_policy(AdwHeaderBar *self);
/**
 * adw_header_bar_set_centering_policy:
 * @self: an #AdwHeaderBar
 * @centering_policy: the #AdwCenteringPolicy
 *
 * Sets the title centering policy.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_header_bar_set_centering_policy(AdwHeaderBar *self,
							      AdwCenteringPolicy centering_policy);
/**
 * adw_header_bar_get_show_title:
 * @self: an #AdwHeaderBar
 *
 * Gets whether the automatic window title is shown.
 *
 * Returns: %TRUE if shown
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_header_bar_get_show_title(AdwHeaderBar *self);
/**
 * adw_header_bar_set_show_title:
 * @self: an #AdwHeaderBar
 * @show_title: whether to show the automatic title
 *
 * Sets whether the automatic title is shown when no title widget is set.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_header_bar_set_show_title(AdwHeaderBar *self,
							 gboolean show_title);

G_END_DECLS

#endif /* __ADW_HEADER_BAR_H__ */
