/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkButton widget. */
#ifndef __GTK_BUTTON_H__
#define __GTK_BUTTON_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkbutton
 * @title: Buttons
 * @short_description: Clickable button widget
 *
 * Clickable button widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_BUTTON:
 *
 * Gets the #GType of #GtkButton.
 *
 * Since: 4.0
 */
#define GTK_TYPE_BUTTON (gtk_button_get_type())
/**
 * gtk_button_get_type:
 *
 * Returns the #GType identifier for #GtkButton.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_button_get_type(void);
/**
 * GtkButton:
 *
 * Clickable button widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkButton, gtk_button, GTK, BUTTON, GtkWidget)

/**
 * GtkButtonClass:
 * @parent_class: parent class
 * @clicked: class closure for the ::clicked signal
 * @activate: class closure for the ::activate signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkButton.
 *
 * Since: 4.0
 */
struct _GtkButtonClass {
	GtkWidgetClass parent_class;

	void (*clicked)(GtkButton *button);
	void (*activate)(GtkButton *button);

	gpointer padding[8];
};

/**
 * gtk_button_new:
 *
 * Creates a new empty #GtkButton.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_button_new(void);
/**
 * gtk_button_new_with_label:
 * @label: a #GtkLabel
 *
 * Creates a new #GtkButton with a text label.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_button_new_with_label(const char *label);
DTK_PUBLIC GtkWidget *gtk_button_new_with_mnemonic(const char *label);
DTK_PUBLIC void gtk_button_set_use_underline(GtkButton *button, gboolean use_underline);
DTK_PUBLIC gboolean gtk_button_get_use_underline(GtkButton *button);
/**
 * gtk_button_new_from_icon_name:
 * @icon_name: the icon name
 *
 * Creates a new #GtkButton containing an icon from the current icon theme.
 *
 * If the icon name is not known, a "missing icon" icon is displayed instead.
 * If the current icon theme changes, the icon is updated accordingly.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_button_new_from_icon_name(const char *icon_name);

/**
 * gtk_button_set_icon_name:
 * @button: the button
 * @icon_name: an icon name
 *
 * Adds a #GtkImage with the given icon name as a child.
 *
 * If @button already contains a child widget, that child widget will be
 * removed and replaced with the image.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_button_set_icon_name(GtkButton *button, const char *icon_name);

/**
 * gtk_button_get_icon_name:
 * @button: the button
 *
 * Returns the icon name of the button.
 *
 * If the icon name has not been set with gtk_button_set_icon_name() the
 * return value will be %NULL.
 *
 * Returns: (nullable) (transfer none): the icon name set via
 *   gtk_button_set_icon_name()
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_button_get_icon_name(GtkButton *button);
/**
 * gtk_button_set_label:
 * @button: the button
 * @label: a #GtkLabel
 *
 * Sets the label text of @button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_button_set_label(GtkButton *button, const char *label);
/**
 * gtk_button_get_label:
 * @button: the button
 *
 * Returns the label text of @button, or %NULL.
 *
 * Returns: (transfer none) (nullable) the label text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_button_get_label(GtkButton *button);
/**
 * gtk_button_set_child:
 * @button: the button
 * @child: (nullable) the child node or widget
 *
 * Sets the child widget of @button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_button_set_child(GtkButton *button, GtkWidget *child);
/**
 * gtk_button_get_child:
 * @button: the button
 *
 * Returns the child widget of @button, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_button_get_child(GtkButton *button);
/**
 * gtk_button_set_has_frame:
 * @button: the button
 * @has_frame: whether to draw a frame
 *
 * Sets whether @button draws a frame.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_button_set_has_frame(GtkButton *button, gboolean has_frame);
/**
 * gtk_button_get_has_frame:
 * @button: the button
 *
 * Returns whether @button draws a frame.
 *
 * Returns: %TRUE if @button draws a frame
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_button_get_has_frame(GtkButton *button);
/**
 * gtk_button_set_can_shrink:
 * @button: the button
 * @can_shrink: whether the button can shrink below its natural size
 *
 * Sets whether the button can be made smaller than the natural size of its
 * contents. For text buttons this allows ellipsizing the label.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_button_set_can_shrink(GtkButton *button, gboolean can_shrink);
/**
 * gtk_button_get_can_shrink:
 * @button: the button
 *
 * Returns whether @button can shrink below its natural size.
 *
 * Returns: %TRUE if @button can shrink
 *
 * Since: 4.12
 */
DTK_PUBLIC gboolean gtk_button_get_can_shrink(GtkButton *button);
/**
 * gtk_button_clicked:
 * @button: the button
 *
 * Emits the ::clicked signal of @button.
 *
 * This is a DTK extension; upstream GTK 4 activates the widget instead.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_button_clicked(GtkButton *button);

G_END_DECLS

#endif /* __GTK_BUTTON_H__ */
