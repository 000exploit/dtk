/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkColumnViewSorter. */
#ifndef __GTK_COLUMN_VIEW_SORTER_H__
#define __GTK_COLUMN_VIEW_SORTER_H__

#include <gtk/gtkcolumnviewcolumn.h>
#include <gtk/gtksorter.h>

/**
 * SECTION:gtkcolumnviewsorter
 * @title: Column View Sorter
 * @short_description: Sorter reflecting column view sort state
 *
 * #GtkColumnViewSorter is the sorter returned by
 * gtk_column_view_get_sorter(). It applies the sorters of the columns that
 * the user selected via column headers or gtk_column_view_sort_by_column().
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_COLUMN_VIEW_SORTER:
 *
 * Gets the #GType of #GtkColumnViewSorter.
 *
 * Since: 4.10
 */
#define GTK_TYPE_COLUMN_VIEW_SORTER (gtk_column_view_sorter_get_type())
/**
 * gtk_column_view_sorter_get_type:
 *
 * Returns the #GType identifier for #GtkColumnViewSorter.
 *
 * Returns: the #GType of #GtkColumnViewSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_column_view_sorter_get_type(void);
/**
 * GtkColumnViewSorter:
 *
 * Sorter reflecting the sort state of a #GtkColumnView.
 *
 * Since: 4.10
 */
G_DECLARE_FINAL_TYPE(GtkColumnViewSorter, gtk_column_view_sorter, GTK, COLUMN_VIEW_SORTER,
		     GtkSorter)

/**
 * gtk_column_view_sorter_get_primary_sort_column:
 * @self: a #GtkColumnViewSorter
 *
 * Returns the primary sort column.
 *
 * Returns: (transfer none) (nullable): the primary #GtkColumnViewColumn
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkColumnViewColumn *
gtk_column_view_sorter_get_primary_sort_column(GtkColumnViewSorter *self);
/**
 * gtk_column_view_sorter_get_primary_sort_order:
 * @self: a #GtkColumnViewSorter
 *
 * Returns the primary sort order.
 *
 * Returns: the #GtkSortType
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkSortType gtk_column_view_sorter_get_primary_sort_order(GtkColumnViewSorter *self);
/**
 * gtk_column_view_sorter_get_n_sort_columns:
 * @self: a #GtkColumnViewSorter
 *
 * Returns the number of sort columns.
 *
 * Returns: the number of sort columns
 *
 * Since: 4.10
 */
DTK_PUBLIC guint gtk_column_view_sorter_get_n_sort_columns(GtkColumnViewSorter *self);
/**
 * gtk_column_view_sorter_get_nth_sort_column:
 * @self: a #GtkColumnViewSorter
 * @position: the sort column position
 * @sort_order: (out) (optional): the sort order
 *
 * Returns the sort column at @position.
 *
 * Returns: (transfer none) (nullable): the #GtkColumnViewColumn
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkColumnViewColumn *
gtk_column_view_sorter_get_nth_sort_column(GtkColumnViewSorter *self, guint position,
					   GtkSortType *sort_order);

G_END_DECLS

#endif /* __GTK_COLUMN_VIEW_SORTER_H__ */
