/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMenuButton widget (source-compatible subset of GTK 4). */
#ifndef __GTK_MENU_BUTTON_H__
#define __GTK_MENU_BUTTON_H__

#include <gtk/gtktogglebutton.h>
#include <gtk/gtkpopover.h>

/**
 * SECTION:gtkmenubutton
 * @title: Menu Button
 * @short_description: Button that opens a popup menu
 *
 * Button widget that displays a popover or menu model when clicked.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_MENU_BUTTON:
 *
 * Gets the #GType of #GtkMenuButton.
 *
 * Since: 4.0
 */
#define GTK_TYPE_MENU_BUTTON (gtk_menu_button_get_type())
/**
 * GTK_MENU_BUTTON:
 * @obj: a widget instance
 *
 * Casts @obj to #GtkMenuButton.
 *
 * Since: 4.0
 */
#define GTK_MENU_BUTTON(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_MENU_BUTTON, GtkMenuButton))
/**
 * GTK_IS_MENU_BUTTON:
 * @obj: a widget instance
 *
 * Checks whether @obj is a #GtkMenuButton.
 *
 * Since: 4.0
 */
#define GTK_IS_MENU_BUTTON(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_MENU_BUTTON))

/**
 * GtkMenuButton:
 *
 * Menu button widget.
 *
 * Since: 4.0
 */
typedef struct _GtkMenuButton GtkMenuButton;

/**
 * GtkMenuButtonCreatePopupFunc:
 * @menu_button: the #GtkMenuButton
 * @user_data: user data passed to gtk_menu_button_set_create_popup_func()
 *
 * Callback invoked when the popup of a #GtkMenuButton is shown but none
 * has been provided.
 *
 * Since: 4.0
 */
typedef void (*GtkMenuButtonCreatePopupFunc)(GtkMenuButton *menu_button, gpointer user_data);

/**
 * gtk_menu_button_get_type:
 *
 * Returns the #GType identifier for #GtkMenuButton.
 *
 * Returns: the #GType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_menu_button_get_type(void);
/**
 * gtk_menu_button_new:
 *
 * Creates a new #GtkMenuButton.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_menu_button_new(void);
/**
 * gtk_menu_button_set_popover:
 * @menu_button: a #GtkMenuButton
 * @popover: (nullable): a #GtkPopover
 *
 * Sets the popover that is popped up when @menu_button is clicked.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_popover(GtkMenuButton *menu_button, GtkWidget *popover);
/**
 * gtk_menu_button_get_popover:
 * @menu_button: a #GtkMenuButton
 *
 * Returns the popover of @menu_button.
 *
 * Returns: (transfer none) (nullable): the popover
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkPopover *gtk_menu_button_get_popover(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_direction:
 * @menu_button: a #GtkMenuButton
 * @direction: a #GtkArrowType
 *
 * Sets the direction in which the popup opens.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_direction(GtkMenuButton *menu_button,
					       GtkArrowType direction);
/**
 * gtk_menu_button_get_direction:
 * @menu_button: a #GtkMenuButton
 *
 * Returns the popup direction of @menu_button.
 *
 * Returns: the #GtkArrowType
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkArrowType gtk_menu_button_get_direction(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_menu_model:
 * @menu_button: a #GtkMenuButton
 * @menu_model: (nullable): a #GMenuModel
 *
 * Sets the menu model used to create the popup of @menu_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_menu_model(GtkMenuButton *menu_button,
					       GMenuModel *menu_model);
/**
 * gtk_menu_button_get_menu_model:
 * @menu_button: a #GtkMenuButton
 *
 * Returns the menu model of @menu_button.
 *
 * Returns: (transfer none) (nullable): the #GMenuModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GMenuModel *gtk_menu_button_get_menu_model(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_icon_name:
 * @menu_button: a #GtkMenuButton
 * @icon_name: (nullable): an icon name
 *
 * Sets the icon name displayed by @menu_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_icon_name(GtkMenuButton *menu_button,
					      const char *icon_name);
/**
 * gtk_menu_button_get_icon_name:
 * @menu_button: a #GtkMenuButton
 *
 * Returns the icon name of @menu_button.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_menu_button_get_icon_name(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_always_show_arrow:
 * @menu_button: a #GtkMenuButton
 * @always_show_arrow: whether to always show a dropdown arrow
 *
 * Sets whether a dropdown arrow is shown next to the content.
 *
 * Since: 4.4
 */
DTK_PUBLIC void gtk_menu_button_set_always_show_arrow(GtkMenuButton *menu_button,
						      gboolean always_show_arrow);
/**
 * gtk_menu_button_get_always_show_arrow:
 * @menu_button: a #GtkMenuButton
 *
 * Returns whether the dropdown arrow is always shown.
 *
 * Returns: the always-show-arrow setting
 *
 * Since: 4.4
 */
DTK_PUBLIC gboolean gtk_menu_button_get_always_show_arrow(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_label:
 * @menu_button: a #GtkMenuButton
 * @label: (nullable): the label text
 *
 * Sets the label of @menu_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_label(GtkMenuButton *menu_button, const char *label);
/**
 * gtk_menu_button_get_label:
 * @menu_button: a #GtkMenuButton
 *
 * Returns the label of @menu_button.
 *
 * Returns: (transfer none) (nullable): the label
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_menu_button_get_label(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_use_underline:
 * @menu_button: a #GtkMenuButton
 * @use_underline: whether underscores indicate mnemonics
 *
 * Sets whether underscores in the label indicate mnemonics.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_use_underline(GtkMenuButton *menu_button,
						  gboolean use_underline);
/**
 * gtk_menu_button_get_use_underline:
 * @menu_button: a #GtkMenuButton
 *
 * Returns whether underscores in the label indicate mnemonics.
 *
 * Returns: the use-underline setting
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_menu_button_get_use_underline(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_has_frame:
 * @menu_button: a #GtkMenuButton
 * @has_frame: whether to draw a frame
 *
 * Sets whether @menu_button draws a frame.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_has_frame(GtkMenuButton *menu_button, gboolean has_frame);
/**
 * gtk_menu_button_get_has_frame:
 * @menu_button: a #GtkMenuButton
 *
 * Returns whether @menu_button draws a frame.
 *
 * Returns: the has-frame setting
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_menu_button_get_has_frame(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_popup:
 * @menu_button: a #GtkMenuButton
 *
 * Pops up the menu of @menu_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_popup(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_popdown:
 * @menu_button: a #GtkMenuButton
 *
 * Pops down the menu of @menu_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_popdown(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_create_popup_func:
 * @menu_button: a #GtkMenuButton
 * @func: (nullable): callback to create a popup
 * @user_data: data passed to @func
 * @destroy_notify: (nullable): destroy notifier for @user_data
 *
 * Sets a callback invoked when a popup is requested but none is attached.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_menu_button_set_create_popup_func(GtkMenuButton *menu_button,
						      GtkMenuButtonCreatePopupFunc func,
						      gpointer user_data,
						      GDestroyNotify destroy_notify);
/**
 * gtk_menu_button_set_primary:
 * @menu_button: a #GtkMenuButton
 * @primary: whether this is a primary menu button
 *
 * Sets whether @menu_button is a primary menu button.
 *
 * Since: 4.4
 */
DTK_PUBLIC void gtk_menu_button_set_primary(GtkMenuButton *menu_button, gboolean primary);
/**
 * gtk_menu_button_get_primary:
 * @menu_button: a #GtkMenuButton
 *
 * Returns whether @menu_button is a primary menu button.
 *
 * Returns: the primary setting
 *
 * Since: 4.4
 */
DTK_PUBLIC gboolean gtk_menu_button_get_primary(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_child:
 * @menu_button: a #GtkMenuButton
 * @child: (nullable): a custom child widget
 *
 * Sets a custom child widget for @menu_button.
 *
 * Since: 4.6
 */
DTK_PUBLIC void gtk_menu_button_set_child(GtkMenuButton *menu_button, GtkWidget *child);
/**
 * gtk_menu_button_get_child:
 * @menu_button: a #GtkMenuButton
 *
 * Returns the custom child widget of @menu_button.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 4.6
 */
DTK_PUBLIC GtkWidget *gtk_menu_button_get_child(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_active:
 * @menu_button: a #GtkMenuButton
 * @active: whether the menu is active
 *
 * Sets whether the menu of @menu_button is shown.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_menu_button_set_active(GtkMenuButton *menu_button, gboolean active);
/**
 * gtk_menu_button_get_active:
 * @menu_button: a #GtkMenuButton
 *
 * Returns whether the menu of @menu_button is shown.
 *
 * Returns: the active state
 *
 * Since: 4.10
 */
DTK_PUBLIC gboolean gtk_menu_button_get_active(GtkMenuButton *menu_button);
/**
 * gtk_menu_button_set_can_shrink:
 * @menu_button: a #GtkMenuButton
 * @can_shrink: whether the button can shrink
 *
 * Sets whether @menu_button can shrink below the natural content size.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_menu_button_set_can_shrink(GtkMenuButton *menu_button, gboolean can_shrink);
/**
 * gtk_menu_button_get_can_shrink:
 * @menu_button: a #GtkMenuButton
 *
 * Returns whether @menu_button can shrink.
 *
 * Returns: the can-shrink setting
 *
 * Since: 4.12
 */
DTK_PUBLIC gboolean gtk_menu_button_get_can_shrink(GtkMenuButton *menu_button);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkMenuButton, g_object_unref)

G_END_DECLS

#endif /* __GTK_MENU_BUTTON_H__ */
