/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkCustomSorter. */
#ifndef __GTK_CUSTOM_SORTER_H__
#define __GTK_CUSTOM_SORTER_H__

#include <gtk/gtksorter.h>

/**
 * SECTION:gtkcustomsorter
 * @title: Custom Sorter
 * @short_description: Sorter using a comparison callback
 *
 * #GtkCustomSorter sorts items using a #GCompareDataFunc callback.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_CUSTOM_SORTER:
 *
 * Gets the #GType of #GtkCustomSorter.
 *
 * Since: 4.0
 */
#define GTK_TYPE_CUSTOM_SORTER (gtk_custom_sorter_get_type())
/**
 * gtk_custom_sorter_get_type:
 *
 * Returns the #GType identifier for #GtkCustomSorter.
 *
 * Returns: the #GType of #GtkCustomSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_custom_sorter_get_type(void);
/**
 * GtkCustomSorter:
 *
 * Sorter backed by a comparison callback.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkCustomSorter, gtk_custom_sorter, GTK, CUSTOM_SORTER, GtkSorter)

/**
 * gtk_custom_sorter_new:
 * @sort_func: (nullable): the comparison function
 * @user_data: (nullable): data passed to @sort_func
 * @user_destroy: (nullable): destroy notify for @user_data
 *
 * Creates a new #GtkCustomSorter.
 *
 * Returns: (transfer full): a new #GtkCustomSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkCustomSorter *gtk_custom_sorter_new(GCompareDataFunc sort_func, gpointer user_data,
						  GDestroyNotify user_destroy);
/**
 * gtk_custom_sorter_set_sort_func:
 * @self: a #GtkCustomSorter
 * @sort_func: (nullable): the comparison function
 * @user_data: (nullable): data passed to @sort_func
 * @user_destroy: (nullable): destroy notify for @user_data
 *
 * Sets the comparison function of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_custom_sorter_set_sort_func(GtkCustomSorter *self,
						GCompareDataFunc sort_func, gpointer user_data,
						GDestroyNotify user_destroy);

G_END_DECLS

#endif /* __GTK_CUSTOM_SORTER_H__ */
