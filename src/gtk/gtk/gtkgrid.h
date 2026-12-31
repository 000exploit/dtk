/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGrid layout container. */
#ifndef __GTK_GRID_H__
#define __GTK_GRID_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkgrid
 * @title: Grid
 * @short_description: Pack widgets in rows and columns
 *
 * #GtkGrid is a container that arranges its children in a rectangular grid.
 * Children are attached to cells with gtk_grid_attach() or relative to an
 * existing sibling with gtk_grid_attach_next_to() and may span multiple rows
 * and columns. Row/column spacing, homogeneous sizing, expand distribution,
 * hidden children and CSS padding are supported.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_GRID:
 *
 * Gets the #GType of #GtkGrid.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GRID (gtk_grid_get_type())
/**
 * gtk_grid_get_type:
 *
 * Returns the #GType identifier for #GtkGrid.
 *
 * Returns: the #GType of #GtkGrid
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_grid_get_type(void);
/**
 * GtkGrid:
 *
 * Grid layout container widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGrid, gtk_grid, GTK, GRID, GtkWidget)

/**
 * GtkGridClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGrid.
 *
 * Since: 4.0
 */
struct _GtkGridClass {
	GtkWidgetClass parent_class;

	gpointer padding[8];
};

/**
 * gtk_grid_new:
 *
 * Creates a new #GtkGrid.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_grid_new(void);
/**
 * gtk_grid_attach:
 * @grid: a #GtkGrid
 * @child: the #GtkWidget to add
 * @column: the column to place @child in
 * @row: the row to place @child in
 * @width: the number of columns to span
 * @height: the number of rows to span
 *
 * Adds @child to @grid at the given cell, spanning @width columns and
 * @height rows. If @child is already attached to @grid its position is
 * updated.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_attach(GtkGrid *grid, GtkWidget *child, int column, int row,
				 int width, int height);
/**
 * gtk_grid_attach_next_to:
 * @grid: a #GtkGrid
 * @child: the #GtkWidget to add
 * @sibling: (nullable) the sibling to attach @child next to
 * @side: the side of @sibling to attach to
 * @width: the number of columns to span
 * @height: the number of rows to span
 *
 * Adds @child next to @sibling on the given @side. If @sibling is %NULL,
 * the child is placed at the start or end of the grid for the given side.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_attach_next_to(GtkGrid *grid, GtkWidget *child, GtkWidget *sibling,
					GtkPositionType side, int width, int height);
/**
 * gtk_grid_get_child_at:
 * @grid: a #GtkGrid
 * @column: the column to look at
 * @row: the row to look at
 *
 * Returns the child attached at the given cell, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_grid_get_child_at(GtkGrid *grid, int column, int row);
/**
 * gtk_grid_remove:
 * @grid: a #GtkGrid
 * @child: the #GtkWidget to remove
 *
 * Removes @child from @grid.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_remove(GtkGrid *grid, GtkWidget *child);
/**
 * gtk_grid_query_child:
 * @grid: a #GtkGrid
 * @child: a child of @grid
 * @column: (out) (nullable) return location for the column
 * @row: (out) (nullable) return location for the row
 * @width: (out) (nullable) return location for the column span
 * @height: (out) (nullable) return location for the row span
 *
 * Queries the attachment position and span of @child.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_query_child(GtkGrid *grid, GtkWidget *child, int *column, int *row,
				     int *width, int *height);
/**
 * gtk_grid_set_row_spacing:
 * @grid: a #GtkGrid
 * @spacing: the spacing in pixels
 *
 * Sets the spacing between rows of @grid.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_set_row_spacing(GtkGrid *grid, guint spacing);
/**
 * gtk_grid_get_row_spacing:
 * @grid: a #GtkGrid
 *
 * Returns the spacing between rows of @grid.
 *
 * Returns: the row spacing
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_grid_get_row_spacing(GtkGrid *grid);
/**
 * gtk_grid_set_column_spacing:
 * @grid: a #GtkGrid
 * @spacing: the spacing in pixels
 *
 * Sets the spacing between columns of @grid.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_set_column_spacing(GtkGrid *grid, guint spacing);
/**
 * gtk_grid_get_column_spacing:
 * @grid: a #GtkGrid
 *
 * Returns the spacing between columns of @grid.
 *
 * Returns: the column spacing
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_grid_get_column_spacing(GtkGrid *grid);
/**
 * gtk_grid_set_row_homogeneous:
 * @grid: a #GtkGrid
 * @homogeneous: whether all rows receive equal height
 *
 * Sets whether all rows of @grid have equal height.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_set_row_homogeneous(GtkGrid *grid, gboolean homogeneous);
/**
 * gtk_grid_get_row_homogeneous:
 * @grid: a #GtkGrid
 *
 * Returns whether all rows of @grid have equal height.
 *
 * Returns: %TRUE if rows are homogeneous
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_grid_get_row_homogeneous(GtkGrid *grid);
/**
 * gtk_grid_set_column_homogeneous:
 * @grid: a #GtkGrid
 * @homogeneous: whether all columns receive equal width
 *
 * Sets whether all columns of @grid have equal width.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_set_column_homogeneous(GtkGrid *grid, gboolean homogeneous);
/**
 * gtk_grid_get_column_homogeneous:
 * @grid: a #GtkGrid
 *
 * Returns whether all columns of @grid have equal width.
 *
 * Returns: %TRUE if columns are homogeneous
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_grid_get_column_homogeneous(GtkGrid *grid);
/**
 * gtk_grid_set_baseline_row:
 * @grid: a #GtkGrid
 * @row: the row index, or -1 for no baseline row
 *
 * Sets which row defines the global baseline of @grid.
 *
 * DTK stores the value; baseline alignment itself is not implemented.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_set_baseline_row(GtkGrid *grid, int row);
/**
 * gtk_grid_get_baseline_row:
 * @grid: a #GtkGrid
 *
 * Returns the row defining the global baseline of @grid, or -1.
 *
 * Returns: the baseline row
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_grid_get_baseline_row(GtkGrid *grid);
/**
 * gtk_grid_set_row_baseline_position:
 * @grid: a #GtkGrid
 * @row: the row index
 * @pos: the #GtkBaselinePosition
 *
 * Sets how the baseline is positioned for the given row.
 *
 * DTK stores the value per row.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_grid_set_row_baseline_position(GtkGrid *grid, int row,
						   GtkBaselinePosition pos);
/**
 * gtk_grid_get_row_baseline_position:
 * @grid: a #GtkGrid
 * @row: the row index
 *
 * Returns the stored baseline position for @row.
 *
 * Returns: the #GtkBaselinePosition
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBaselinePosition gtk_grid_get_row_baseline_position(GtkGrid *grid, int row);

G_END_DECLS

#endif /* __GTK_GRID_H__ */
