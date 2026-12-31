/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkColumnView. */
#ifndef __GTK_COLUMN_VIEW_H__
#define __GTK_COLUMN_VIEW_H__

#include <gtk/gtkcolumnviewcolumn.h>
#include <gtk/gtkselectionmodel.h>
#include <gtk/gtksorter.h>
#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkcolumnview
 * @title: Column View
 * @short_description: Virtualized multi-column list widget
 *
 * #GtkColumnView presents a #GtkSelectionModel as rows with one cell per
 * visible #GtkColumnViewColumn. Rows are virtualized and recycled through
 * the cell factories of the columns. Clicking a column header toggles the
 * sort order through the view's #GtkColumnViewSorter.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_COLUMN_VIEW:
 *
 * Gets the #GType of #GtkColumnView.
 *
 * Since: 4.0
 */
#define GTK_TYPE_COLUMN_VIEW (gtk_column_view_get_type())
/**
 * gtk_column_view_get_type:
 *
 * Returns the #GType identifier for #GtkColumnView.
 *
 * Returns: the #GType of #GtkColumnView
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_column_view_get_type(void);
/**
 * GtkColumnView:
 *
 * Virtualized multi-column list widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkColumnView, gtk_column_view, GTK, COLUMN_VIEW, GtkWidget)

/**
 * gtk_column_view_new:
 * @model: (nullable) (transfer full): the #GtkSelectionModel to display
 *
 * Creates a new #GtkColumnView, taking ownership of @model.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_column_view_new(GtkSelectionModel *model);
/**
 * gtk_column_view_get_columns:
 * @self: a #GtkColumnView
 *
 * Returns the list model of columns.
 *
 * Returns: (transfer none): the #GListModel of columns
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_column_view_get_columns(GtkColumnView *self);
/**
 * gtk_column_view_append_column:
 * @self: a #GtkColumnView
 * @column: a #GtkColumnViewColumn
 *
 * Appends @column to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_append_column(GtkColumnView *self,
					      GtkColumnViewColumn *column);
/**
 * gtk_column_view_remove_column:
 * @self: a #GtkColumnView
 * @column: a #GtkColumnViewColumn
 *
 * Removes @column from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_remove_column(GtkColumnView *self,
					      GtkColumnViewColumn *column);
/**
 * gtk_column_view_insert_column:
 * @self: a #GtkColumnView
 * @position: the position to insert at
 * @column: a #GtkColumnViewColumn
 *
 * Inserts @column at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_insert_column(GtkColumnView *self, guint position,
					      GtkColumnViewColumn *column);
/**
 * gtk_column_view_get_model:
 * @self: a #GtkColumnView
 *
 * Returns the model of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkSelectionModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSelectionModel *gtk_column_view_get_model(GtkColumnView *self);
/**
 * gtk_column_view_set_model:
 * @self: a #GtkColumnView
 * @model: (nullable) (transfer none): the #GtkSelectionModel
 *
 * Sets the model of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_set_model(GtkColumnView *self, GtkSelectionModel *model);
/**
 * gtk_column_view_get_show_row_separators:
 * @self: a #GtkColumnView
 *
 * Returns whether row separators are shown.
 *
 * Returns: %TRUE if row separators are shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_get_show_row_separators(GtkColumnView *self);
/**
 * gtk_column_view_set_show_row_separators:
 * @self: a #GtkColumnView
 * @show_row_separators: whether to show row separators
 *
 * Sets whether row separators are shown.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_set_show_row_separators(GtkColumnView *self,
							gboolean show_row_separators);
/**
 * gtk_column_view_get_show_column_separators:
 * @self: a #GtkColumnView
 *
 * Returns whether column separators are shown.
 *
 * Returns: %TRUE if column separators are shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_get_show_column_separators(GtkColumnView *self);
/**
 * gtk_column_view_set_show_column_separators:
 * @self: a #GtkColumnView
 * @show_column_separators: whether to show column separators
 *
 * Sets whether column separators are shown.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_set_show_column_separators(GtkColumnView *self,
							   gboolean show_column_separators);
/**
 * gtk_column_view_get_sorter:
 * @self: a #GtkColumnView
 *
 * Returns the sorter reflecting the user's sort choices.
 *
 * Returns: (transfer none): the #GtkSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSorter *gtk_column_view_get_sorter(GtkColumnView *self);
/**
 * gtk_column_view_sort_by_column:
 * @self: a #GtkColumnView
 * @column: (nullable): the column to sort by
 * @direction: the #GtkSortType
 *
 * Sets the sort column and direction of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_sort_by_column(GtkColumnView *self, GtkColumnViewColumn *column,
					       GtkSortType direction);
/**
 * gtk_column_view_set_single_click_activate:
 * @self: a #GtkColumnView
 * @single_click_activate: whether a single click activates
 *
 * Sets whether a single click activates a row.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_set_single_click_activate(GtkColumnView *self,
							  gboolean single_click_activate);
/**
 * gtk_column_view_get_single_click_activate:
 * @self: a #GtkColumnView
 *
 * Returns whether a single click activates a row.
 *
 * Returns: %TRUE if a single click activates
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_get_single_click_activate(GtkColumnView *self);
/**
 * gtk_column_view_set_reorderable:
 * @self: a #GtkColumnView
 * @reorderable: whether columns are reorderable
 *
 * Sets whether columns can be reordered. The flag is stored; interactive
 * column reordering is not implemented in DTK.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_set_reorderable(GtkColumnView *self, gboolean reorderable);
/**
 * gtk_column_view_get_reorderable:
 * @self: a #GtkColumnView
 *
 * Returns whether columns are reorderable.
 *
 * Returns: %TRUE if reorderable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_get_reorderable(GtkColumnView *self);
/**
 * gtk_column_view_set_enable_rubberband:
 * @self: a #GtkColumnView
 * @enable_rubberband: whether rubberband selection is enabled
 *
 * Sets whether rubberband selection is enabled. The flag is stored and
 * rubberband dragging is not implemented in DTK.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_set_enable_rubberband(GtkColumnView *self,
						       gboolean enable_rubberband);
/**
 * gtk_column_view_get_enable_rubberband:
 * @self: a #GtkColumnView
 *
 * Returns whether rubberband selection is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_get_enable_rubberband(GtkColumnView *self);
/**
 * gtk_column_view_set_tab_behavior:
 * @self: a #GtkColumnView
 * @tab_behavior: the #GtkListTabBehavior
 *
 * Sets the Tab key focus behavior of @self.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_column_view_set_tab_behavior(GtkColumnView *self,
						  GtkListTabBehavior tab_behavior);
/**
 * gtk_column_view_get_tab_behavior:
 * @self: a #GtkColumnView
 *
 * Returns the Tab key focus behavior of @self.
 *
 * Returns: the #GtkListTabBehavior
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkListTabBehavior gtk_column_view_get_tab_behavior(GtkColumnView *self);
/**
 * gtk_column_view_set_row_factory:
 * @self: a #GtkColumnView
 * @factory: (nullable) (transfer none): the row factory
 *
 * Sets the row factory of @self. The factory is stored for compatibility;
 * DTK builds rows from the column factories.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_column_view_set_row_factory(GtkColumnView *self,
						GtkListItemFactory *factory);
/**
 * gtk_column_view_get_row_factory:
 * @self: a #GtkColumnView
 *
 * Returns the row factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkListItemFactory *gtk_column_view_get_row_factory(GtkColumnView *self);
/**
 * gtk_column_view_set_header_factory:
 * @self: a #GtkColumnView
 * @factory: (nullable) (transfer none): the header factory
 *
 * Sets the header factory of @self. The factory is stored for compatibility;
 * DTK renders built-in column headers.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_column_view_set_header_factory(GtkColumnView *self,
						   GtkListItemFactory *factory);
/**
 * gtk_column_view_get_header_factory:
 * @self: a #GtkColumnView
 *
 * Returns the header factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkListItemFactory *gtk_column_view_get_header_factory(GtkColumnView *self);
/**
 * gtk_column_view_scroll_to:
 * @self: a #GtkColumnView
 * @pos: the row position
 * @column: (nullable): the column to scroll to
 * @flags: the #GtkListScrollFlags
 * @scroll: (nullable): scroll parameters (unused in DTK)
 *
 * Scrolls @self so that the row at @pos (and optionally @column) is visible.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_column_view_scroll_to(GtkColumnView *self, guint pos,
					  GtkColumnViewColumn *column, GtkListScrollFlags flags,
					  GtkScrollInfo *scroll);

G_END_DECLS

#endif /* __GTK_COLUMN_VIEW_H__ */
