/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkActionBar action bar widget. */
#ifndef __GTK_ACTION_BAR_H__
#define __GTK_ACTION_BAR_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkactionbar
 * @title: Action Bar
 * @short_description: Bar for contextual actions
 *
 * #GtkActionBar lays out children packed at the start and end with an
 * optional centered child. Its contents can be revealed or hidden.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_ACTION_BAR:
 *
 * Gets the #GType of #GtkActionBar.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ACTION_BAR (gtk_action_bar_get_type())
/**
 * gtk_action_bar_get_type:
 *
 * Returns the #GType identifier for #GtkActionBar.
 *
 * Returns: the #GType of #GtkActionBar
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_action_bar_get_type(void);
/**
 * GtkActionBar:
 *
 * Bar widget with start, center and end children.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkActionBar, gtk_action_bar, GTK, ACTION_BAR, GtkWidget)

/**
 * gtk_action_bar_new:
 *
 * Creates a new #GtkActionBar.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_action_bar_new(void);
/**
 * gtk_action_bar_get_center_widget:
 * @action_bar: a #GtkActionBar
 *
 * Returns the center widget.
 *
 * Returns: (transfer none) (nullable): the center #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_action_bar_get_center_widget(GtkActionBar *action_bar);
/**
 * gtk_action_bar_set_center_widget:
 * @action_bar: a #GtkActionBar
 * @center_widget: (nullable): the center widget
 *
 * Sets the center widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_action_bar_set_center_widget(GtkActionBar *action_bar,
						 GtkWidget *center_widget);
/**
 * gtk_action_bar_set_child:
 * @action_bar: a #GtkActionBar
 * @child: (nullable): the center widget
 *
 * DTK alias for gtk_action_bar_set_center_widget().
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_action_bar_set_child(GtkActionBar *action_bar, GtkWidget *child);
/**
 * gtk_action_bar_get_child:
 * @action_bar: a #GtkActionBar
 *
 * DTK alias for gtk_action_bar_get_center_widget().
 *
 * Returns: (transfer none) (nullable): the center #GtkWidget
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkWidget *gtk_action_bar_get_child(GtkActionBar *action_bar);
/**
 * gtk_action_bar_pack_start:
 * @action_bar: a #GtkActionBar
 * @child: the child to add
 *
 * Adds @child at the start of the action bar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_action_bar_pack_start(GtkActionBar *action_bar, GtkWidget *child);
/**
 * gtk_action_bar_pack_end:
 * @action_bar: a #GtkActionBar
 * @child: the child to add
 *
 * Adds @child at the end of the action bar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_action_bar_pack_end(GtkActionBar *action_bar, GtkWidget *child);
/**
 * gtk_action_bar_remove:
 * @action_bar: a #GtkActionBar
 * @child: the child to remove
 *
 * Removes @child from the action bar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_action_bar_remove(GtkActionBar *action_bar, GtkWidget *child);
/**
 * gtk_action_bar_set_revealed:
 * @action_bar: a #GtkActionBar
 * @revealed: whether contents are revealed
 *
 * Sets whether the action bar contents are revealed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_action_bar_set_revealed(GtkActionBar *action_bar, gboolean revealed);
/**
 * gtk_action_bar_get_revealed:
 * @action_bar: a #GtkActionBar
 *
 * Returns whether contents are revealed.
 *
 * Returns: %TRUE if revealed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_action_bar_get_revealed(GtkActionBar *action_bar);

G_END_DECLS

#endif /* __GTK_ACTION_BAR_H__ */
