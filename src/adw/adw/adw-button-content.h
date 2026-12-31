/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwButtonContent widget. */
#ifndef __ADW_BUTTON_CONTENT_H__
#define __ADW_BUTTON_CONTENT_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-button-content
 * @title: AdwButtonContent
 * @short_description: Button content with icon and label
 *
 * Button content with icon and label.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_BUTTON_CONTENT:
 *
 * Gets the #GType of #AdwButtonContent.
 *
 * Since: 1.0
 */
#define ADW_TYPE_BUTTON_CONTENT (adw_button_content_get_type())
/**
 * adw_button_content_get_type:
 *
 * Returns the #GType of #AdwButtonContent.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_button_content_get_type(void);
/**
 * AdwButtonContent:
 *
 * A widget containing an optional icon and label, intended for use as
 * button content. CSS node name is `buttoncontent`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwButtonContent, adw_button_content, ADW, BUTTON_CONTENT, GtkWidget)

/**
 * adw_button_content_new:
 *
 * Creates a new #AdwButtonContent.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_button_content_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_button_content_get_label:
 * @self: an #AdwButtonContent
 *
 * Gets the label.
 *
 * Returns: (transfer none) (nullable): the label
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_button_content_get_label(AdwButtonContent *self);
/**
 * adw_button_content_set_label:
 * @self: an #AdwButtonContent
 * @label: (nullable): the label
 *
 * Sets the label.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_button_content_set_label(AdwButtonContent *self,
						       const char *label);
/**
 * adw_button_content_get_icon_name:
 * @self: an #AdwButtonContent
 *
 * Gets the icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_button_content_get_icon_name(AdwButtonContent *self);
/**
 * adw_button_content_set_icon_name:
 * @self: an #AdwButtonContent
 * @icon_name: (nullable): the icon name
 *
 * Sets the icon name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_button_content_set_icon_name(AdwButtonContent *self,
							   const char *icon_name);
/**
 * adw_button_content_get_use_underline:
 * @self: an #AdwButtonContent
 *
 * Gets whether the label uses underlines for mnemonics.
 *
 * Returns: %TRUE if underlines are used
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_button_content_get_use_underline(AdwButtonContent *self);
/**
 * adw_button_content_set_use_underline:
 * @self: an #AdwButtonContent
 * @use_underline: whether to use underlines
 *
 * Sets whether the label uses underlines for mnemonics (stored only).
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_button_content_set_use_underline(AdwButtonContent *self,
							       gboolean use_underline);
/**
 * adw_button_content_get_can_shrink:
 * @self: an #AdwButtonContent
 *
 * Gets whether the content can shrink.
 *
 * Returns: %TRUE if it can shrink
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_button_content_get_can_shrink(AdwButtonContent *self);
/**
 * adw_button_content_set_can_shrink:
 * @self: an #AdwButtonContent
 * @can_shrink: whether to allow shrinking
 *
 * Sets whether the content can shrink (stored only).
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_button_content_set_can_shrink(AdwButtonContent *self,
							     gboolean can_shrink);

G_END_DECLS

#endif /* __ADW_BUTTON_CONTENT_H__ */
