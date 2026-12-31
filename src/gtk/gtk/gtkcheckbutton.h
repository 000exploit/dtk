/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkCheckButton check box widget. */
#ifndef __GTK_CHECK_BUTTON_H__
#define __GTK_CHECK_BUTTON_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkcheckbutton
 * @title: Check Buttons
 * @short_description: Check box widget
 *
 * Check box widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_CHECK_BUTTON:
 *
 * Gets the #GType of #GtkCheckButton.
 *
 * Since: 4.0
 */
#define GTK_TYPE_CHECK_BUTTON (gtk_check_button_get_type())
/**
 * gtk_check_button_get_type:
 *
 * Returns the #GType identifier for #GtkCheckButton.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_check_button_get_type(void);
/**
 * GtkCheckButton:
 *
 * Check box widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkCheckButton, gtk_check_button, GTK, CHECK_BUTTON, GtkWidget)

/**
 * GtkCheckButtonClass:
 * @parent_class: parent class
 * @toggled: class handler for the ::toggled signal
 * @activate: class handler for the ::activate signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkCheckButton.
 *
 * Since: 4.0
 */
struct _GtkCheckButtonClass {
	GtkWidgetClass parent_class;

	void (*toggled)(GtkCheckButton *check_button);
	void (*activate)(GtkCheckButton *check_button);

	gpointer padding[7];
};

/**
 * gtk_check_button_new:
 *
 * Creates a new #GtkCheckButton.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_check_button_new(void);
/**
 * gtk_check_button_new_with_label:
 * @label: (nullable) a #GtkLabel
 *
 * Creates a new #GtkCheckButton with a text label.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_check_button_new_with_label(const char *label);
/**
 * gtk_check_button_new_with_mnemonic:
 * @label: (nullable) a #GtkLabel
 *
 * Creates a new #GtkCheckButton with a mnemonic label.
 *
 * The mnemonic underline is not rendered by DTK.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_check_button_new_with_mnemonic(const char *label);
/**
 * gtk_check_button_get_active:
 * @self: the instance
 *
 * Returns whether @self is active.
 *
 * Returns: %TRUE if @self is active
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_check_button_get_active(GtkCheckButton *self);
/**
 * gtk_check_button_set_active:
 * @self: the instance
 * @setting: whether to enable the setting
 *
 * Sets whether @self is active.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_check_button_set_active(GtkCheckButton *self, gboolean setting);
/**
 * gtk_check_button_get_label:
 * @self: the instance
 *
 * Returns the label text of @self, or %NULL.
 *
 * Returns: (transfer none) (nullable) the label text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_check_button_get_label(GtkCheckButton *self);
/**
 * gtk_check_button_set_label:
 * @self: the instance
 * @label: (nullable) a #GtkLabel
 *
 * Sets the label text of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_check_button_set_label(GtkCheckButton *self, const char *label);
/**
 * gtk_check_button_get_inconsistent:
 * @check_button: a #GtkCheckButton
 *
 * Returns whether @check_button is in the inconsistent state.
 *
 * Returns: %TRUE if inconsistent
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_check_button_get_inconsistent(GtkCheckButton *check_button);
/**
 * gtk_check_button_set_inconsistent:
 * @check_button: a #GtkCheckButton
 * @inconsistent: whether the button is inconsistent
 *
 * Sets the inconsistent state of @check_button.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_check_button_set_inconsistent(GtkCheckButton *check_button,
						  gboolean inconsistent);
/**
 * gtk_check_button_get_use_underline:
 * @check_button: a #GtkCheckButton
 *
 * Returns whether @check_button interprets underscores as mnemonics.
 *
 * Returns: %TRUE if mnemonics are used
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_check_button_get_use_underline(GtkCheckButton *check_button);
/**
 * gtk_check_button_set_use_underline:
 * @check_button: a #GtkCheckButton
 * @setting: whether to enable the setting
 *
 * Sets whether @check_button interprets underscores as mnemonics.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_check_button_set_use_underline(GtkCheckButton *check_button,
						   gboolean setting);
/**
 * gtk_check_button_get_child:
 * @button: the button
 *
 * Returns the child widget of @button, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child #GtkWidget
 *
 * Since: 4.8
 */
DTK_PUBLIC GtkWidget *gtk_check_button_get_child(GtkCheckButton *button);
/**
 * gtk_check_button_set_child:
 * @button: the button
 * @child: (nullable) the child node or widget
 *
 * Sets the child widget of @button.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_check_button_set_child(GtkCheckButton *button, GtkWidget *child);
/**
 * gtk_check_button_set_group:
 * @check_button: a #GtkCheckButton
 * @group: (nullable) another button in the group, or %NULL
 *
 * Joins @check_button into the group of @group.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_check_button_set_group(GtkCheckButton *check_button,
					   GtkCheckButton *group);

G_END_DECLS

#endif /* __GTK_CHECK_BUTTON_H__ */
