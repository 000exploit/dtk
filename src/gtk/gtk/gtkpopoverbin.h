/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkPopoverBin widget (source-compatible subset of GTK 4.22). */
#ifndef __GTK_POPOVER_BIN_H__
#define __GTK_POPOVER_BIN_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkpopover.h>

/**
 * SECTION:gtkpopoverbin
 * @title: Popover Bin
 * @short_description: Single-child container with an attached popover
 *
 * A single-child container with an attached popover.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_POPOVER_BIN:
 *
 * Gets the #GType of #GtkPopoverBin.
 *
 * Since: 4.22
 */
#define GTK_TYPE_POPOVER_BIN (gtk_popover_bin_get_type())
/**
 * gtk_popover_bin_get_type:
 *
 * Returns the #GType identifier for #GtkPopoverBin.
 *
 * Returns: the #GType
 *
 * Since: 4.22
 */
DTK_PUBLIC GType gtk_popover_bin_get_type(void);
/**
 * GtkPopoverBin:
 *
 * Single-child container with an attached popover.
 *
 * Since: 4.22
 */
G_DECLARE_FINAL_TYPE(GtkPopoverBin, gtk_popover_bin, GTK, POPOVER_BIN, GtkWidget)

/**
 * gtk_popover_bin_new:
 *
 * Creates a new #GtkPopoverBin.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkWidget *gtk_popover_bin_new(void);
/**
 * gtk_popover_bin_set_child:
 * @self: a #GtkPopoverBin
 * @child: (nullable): the child widget
 *
 * Sets the child of @self.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_popover_bin_set_child(GtkPopoverBin *self, GtkWidget *child);
/**
 * gtk_popover_bin_get_child:
 * @self: a #GtkPopoverBin
 *
 * Returns the child of @self.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkWidget *gtk_popover_bin_get_child(GtkPopoverBin *self);
/**
 * gtk_popover_bin_set_menu_model:
 * @self: a #GtkPopoverBin
 * @model: (nullable): a #GMenuModel
 *
 * Sets the menu model used to create the popover of @self.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_popover_bin_set_menu_model(GtkPopoverBin *self, GMenuModel *model);
/**
 * gtk_popover_bin_get_menu_model:
 * @self: a #GtkPopoverBin
 *
 * Returns the menu model of @self.
 *
 * Returns: (transfer none) (nullable): the #GMenuModel
 *
 * Since: 4.22
 */
DTK_PUBLIC GMenuModel *gtk_popover_bin_get_menu_model(GtkPopoverBin *self);
/**
 * gtk_popover_bin_set_popover:
 * @self: a #GtkPopoverBin
 * @popover: (nullable): a #GtkPopover
 *
 * Sets the popover presented by @self.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_popover_bin_set_popover(GtkPopoverBin *self, GtkWidget *popover);
/**
 * gtk_popover_bin_get_popover:
 * @self: a #GtkPopoverBin
 *
 * Returns the popover of @self.
 *
 * Returns: (transfer none) (nullable): the popover widget
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkWidget *gtk_popover_bin_get_popover(GtkPopoverBin *self);
/**
 * gtk_popover_bin_popup:
 * @self: a #GtkPopoverBin
 *
 * Pops up the popover of @self.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_popover_bin_popup(GtkPopoverBin *self);
/**
 * gtk_popover_bin_popdown:
 * @self: a #GtkPopoverBin
 *
 * Pops down the popover of @self.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_popover_bin_popdown(GtkPopoverBin *self);
/**
 * gtk_popover_bin_set_handle_input:
 * @self: a #GtkPopoverBin
 * @handle_input: whether to handle input to trigger the popup
 *
 * Sets whether @self handles input to trigger the popup.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_popover_bin_set_handle_input(GtkPopoverBin *self, gboolean handle_input);
/**
 * gtk_popover_bin_get_handle_input:
 * @self: a #GtkPopoverBin
 *
 * Returns whether @self handles input to trigger the popup.
 *
 * Returns: the handle-input setting
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gtk_popover_bin_get_handle_input(GtkPopoverBin *self);

G_END_DECLS

#endif /* __GTK_POPOVER_BIN_H__ */
