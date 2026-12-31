/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkToggleButton two-state button widget. */
#ifndef __GTK_TOGGLE_BUTTON_H__
#define __GTK_TOGGLE_BUTTON_H__

#include <gtk/gtkbutton.h>

/**
 * SECTION:gtktogglebutton
 * @title: Toggle Button
 * @short_description: Two-state button widget
 *
 * Two-state button widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_TOGGLE_BUTTON:
 *
 * Gets the #GType of #GtkToggleButton.
 *
 * Since: 4.0
 */
#define GTK_TYPE_TOGGLE_BUTTON (gtk_toggle_button_get_type())
/**
 * gtk_toggle_button_get_type:
 *
 * Returns the #GType identifier for #GtkToggleButton.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_toggle_button_get_type(void);
/**
 * GtkToggleButton:
 *
 * Two-state toggle button widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkToggleButton, gtk_toggle_button, GTK, TOGGLE_BUTTON, GtkButton)

/**
 * GtkToggleButtonClass:
 * @parent_class: parent class
 * @toggled: class handler for the ::toggled signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkToggleButton.
 *
 * Since: 4.0
 */
struct _GtkToggleButtonClass {
	GtkButtonClass parent_class;

	void (*toggled)(GtkToggleButton *toggle_button);

	gpointer padding[8];
};

/**
 * gtk_toggle_button_new:
 *
 * Creates a new #GtkToggleButton.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_toggle_button_new(void);
/**
 * gtk_toggle_button_new_with_label:
 * @label: a #GtkLabel
 *
 * Creates a new #GtkToggleButton with a text label.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_toggle_button_new_with_label(const char *label);
/**
 * gtk_toggle_button_new_with_mnemonic:
 * @label: a #GtkLabel
 *
 * Creates a new #GtkToggleButton with a mnemonic label.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_toggle_button_new_with_mnemonic(const char *label);
/**
 * gtk_toggle_button_set_active:
 * @toggle_button: a #GtkToggleButton
 * @is_active: whether the button is active
 *
 * Sets whether @toggle_button is active.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_toggle_button_set_active(GtkToggleButton *toggle_button, gboolean is_active);
/**
 * gtk_toggle_button_get_active:
 * @toggle_button: a #GtkToggleButton
 *
 * Returns whether @toggle_button is active.
 *
 * Returns: %TRUE if active
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_toggle_button_get_active(GtkToggleButton *toggle_button);
/**
 * gtk_toggle_button_toggled:
 * @toggle_button: a #GtkToggleButton
 *
 * Emits the ::toggled signal of @toggle_button.
 *
 * Emit the signal directly or toggle the active state instead.
 *
 * Since: 4.0
 * Deprecated: 4.10
 */
DTK_PUBLIC void gtk_toggle_button_toggled(GtkToggleButton *toggle_button) G_GNUC_DEPRECATED;
/**
 * gtk_toggle_button_set_group:
 * @toggle_button: a #GtkToggleButton
 * @group: (nullable) another button in the group, or %NULL
 *
 * Joins @toggle_button into the group of @group.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_toggle_button_set_group(GtkToggleButton *toggle_button,
					    GtkToggleButton *group);

G_END_DECLS

#endif /* __GTK_TOGGLE_BUTTON_H__ */
