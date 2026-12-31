/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSizeGroup object. */
#ifndef __GTK_SIZE_GROUP_H__
#define __GTK_SIZE_GROUP_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtksizegroup
 * @title: Size Groups
 * @short_description: Group widgets to request equal sizes
 *
 * #GtkSizeGroup groups widgets so that all of them request the largest
 * minimum and natural size among the group members in the configured
 * orientation. Widgets are held by weak references; finalizing a widget
 * automatically removes it from its groups.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SIZE_GROUP:
 *
 * Gets the #GType of #GtkSizeGroup.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SIZE_GROUP (gtk_size_group_get_type())
/**
 * gtk_size_group_get_type:
 *
 * Returns the #GType identifier for #GtkSizeGroup.
 *
 * Returns: the #GType of #GtkSizeGroup
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_size_group_get_type(void);
/**
 * GtkSizeGroup:
 *
 * Group of widgets requesting equal sizes.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSizeGroup, gtk_size_group, GTK, SIZE_GROUP, GObject)

/**
 * gtk_size_group_new:
 * @mode: the #GtkSizeGroupMode
 *
 * Creates a new #GtkSizeGroup.
 *
 * Returns: (transfer full) a new #GtkSizeGroup
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSizeGroup *gtk_size_group_new(GtkSizeGroupMode mode);
/**
 * gtk_size_group_set_mode:
 * @size_group: a #GtkSizeGroup
 * @mode: the #GtkSizeGroupMode
 *
 * Sets the mode of @size_group.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_size_group_set_mode(GtkSizeGroup *size_group, GtkSizeGroupMode mode);
/**
 * gtk_size_group_get_mode:
 * @size_group: a #GtkSizeGroup
 *
 * Returns the mode of @size_group.
 *
 * Returns: the #GtkSizeGroupMode
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSizeGroupMode gtk_size_group_get_mode(GtkSizeGroup *size_group);
/**
 * gtk_size_group_add_widget:
 * @size_group: a #GtkSizeGroup
 * @widget: a #GtkWidget
 *
 * Adds @widget to @size_group. The group does not keep @widget alive.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_size_group_add_widget(GtkSizeGroup *size_group, GtkWidget *widget);
/**
 * gtk_size_group_remove_widget:
 * @size_group: a #GtkSizeGroup
 * @widget: a #GtkWidget
 *
 * Removes @widget from @size_group.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_size_group_remove_widget(GtkSizeGroup *size_group, GtkWidget *widget);
/**
 * gtk_size_group_get_widgets:
 * @size_group: a #GtkSizeGroup
 *
 * Returns the widgets currently in @size_group.
 *
 * As in upstream GTK, the returned #GSList is owned by @size_group and must
 * not be modified or freed; the widgets are borrowed.
 *
 * Returns: (transfer none) (element-type GtkWidget) the widget list
 *
 * Since: 4.0
 */
DTK_PUBLIC GSList *gtk_size_group_get_widgets(GtkSizeGroup *size_group);

G_END_DECLS

#endif /* __GTK_SIZE_GROUP_H__ */
