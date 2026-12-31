/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkHeaderBar titlebar container. */
#ifndef __GTK_HEADER_BAR_H__
#define __GTK_HEADER_BAR_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkheaderbar
 * @title: Header Bar
 * @short_description: Compact titlebar container
 *
 * #GtkHeaderBar is a thin container with a centered title widget and
 * start/end child boxes. Title buttons are represented by the
 * show-title-buttons setting; DTK does not integrate client-side window
 * decoration frames into the header bar.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_HEADER_BAR:
 *
 * Gets the #GType of #GtkHeaderBar.
 *
 * Since: 4.0
 */
#define GTK_TYPE_HEADER_BAR (gtk_header_bar_get_type())
/**
 * gtk_header_bar_get_type:
 *
 * Returns the #GType identifier for #GtkHeaderBar.
 *
 * Returns: the #GType of #GtkHeaderBar
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_header_bar_get_type(void);
/**
 * GtkHeaderBar:
 *
 * Titlebar container widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkHeaderBar, gtk_header_bar, GTK, HEADER_BAR, GtkWidget)

/**
 * gtk_header_bar_new:
 *
 * Creates a new #GtkHeaderBar.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_header_bar_new(void);
/**
 * gtk_header_bar_set_title_widget:
 * @bar: a #GtkHeaderBar
 * @title_widget: (nullable): the title widget
 *
 * Sets the centered title widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_header_bar_set_title_widget(GtkHeaderBar *bar, GtkWidget *title_widget);
/**
 * gtk_header_bar_get_title_widget:
 * @bar: a #GtkHeaderBar
 *
 * Returns the title widget.
 *
 * Returns: (transfer none) (nullable): the title #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_header_bar_get_title_widget(GtkHeaderBar *bar);
/**
 * gtk_header_bar_pack_start:
 * @bar: a #GtkHeaderBar
 * @child: the child to add
 *
 * Adds @child at the start of @bar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_header_bar_pack_start(GtkHeaderBar *bar, GtkWidget *child);
/**
 * gtk_header_bar_pack_end:
 * @bar: a #GtkHeaderBar
 * @child: the child to add
 *
 * Adds @child at the end of @bar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_header_bar_pack_end(GtkHeaderBar *bar, GtkWidget *child);
/**
 * gtk_header_bar_remove:
 * @bar: a #GtkHeaderBar
 * @child: the child to remove
 *
 * Removes @child from @bar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_header_bar_remove(GtkHeaderBar *bar, GtkWidget *child);
/**
 * gtk_header_bar_get_show_title_buttons:
 * @bar: a #GtkHeaderBar
 *
 * Returns whether title buttons should be shown.
 *
 * Returns: %TRUE if title buttons are shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_header_bar_get_show_title_buttons(GtkHeaderBar *bar);
/**
 * gtk_header_bar_set_show_title_buttons:
 * @bar: a #GtkHeaderBar
 * @setting: whether to show title buttons
 *
 * Sets whether title buttons are shown.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_header_bar_set_show_title_buttons(GtkHeaderBar *bar, gboolean setting);
/**
 * gtk_header_bar_set_decoration_layout:
 * @bar: a #GtkHeaderBar
 * @layout: (nullable): the decoration layout
 *
 * Sets the decoration layout string.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_header_bar_set_decoration_layout(GtkHeaderBar *bar, const char *layout);
/**
 * gtk_header_bar_get_decoration_layout:
 * @bar: a #GtkHeaderBar
 *
 * Returns the decoration layout string.
 *
 * Returns: (transfer none) (nullable): the layout
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_header_bar_get_decoration_layout(GtkHeaderBar *bar);
/**
 * gtk_header_bar_get_use_native_controls:
 * @bar: a #GtkHeaderBar
 *
 * Returns whether native window controls are requested.
 *
 * Returns: %TRUE if native controls are used
 *
 * Since: 4.18
 */
DTK_PUBLIC gboolean gtk_header_bar_get_use_native_controls(GtkHeaderBar *bar);
/**
 * gtk_header_bar_set_use_native_controls:
 * @bar: a #GtkHeaderBar
 * @setting: whether to use native controls
 *
 * Sets whether native window controls are requested.
 *
 * Since: 4.18
 */
DTK_PUBLIC void gtk_header_bar_set_use_native_controls(GtkHeaderBar *bar, gboolean setting);

G_END_DECLS

#endif /* __GTK_HEADER_BAR_H__ */
