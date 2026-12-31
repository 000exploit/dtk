/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkListBox list container and GtkListBoxRow row widget. */
#ifndef __GTK_LIST_BOX_H__
#define __GTK_LIST_BOX_H__

#include <gio/gio.h>
#include <gtk/gtkwidget.h>

/**
 * SECTION:gtklistbox
 * @title: List Box
 * @short_description: List container and row widgets
 *
 * List container and row widgets
 */

G_BEGIN_DECLS

/**
 * GtkListBoxCreateWidgetFunc:
 * @item: the item to create a widget for
 * @user_data: user data passed to gtk_list_box_bind_model()
 *
 * Prototype for a function that creates a row widget for a model item.
 *
 * Returns: (transfer none): a new row widget
 *
 * Since: 4.0
 */
typedef GtkWidget *(*GtkListBoxCreateWidgetFunc)(gpointer item, gpointer user_data);


#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_LIST_BOX_ROW:
 *
 * Gets the #GType of #GtkListBoxRow.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LIST_BOX_ROW (gtk_list_box_row_get_type())
/**
 * gtk_list_box_row_get_type:
 *
 * Returns the #GType identifier for #GtkListBoxRow.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_list_box_row_get_type(void);
/**
 * GtkListBoxRow:
 *
 * Row widget for #GtkListBox.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkListBoxRow, gtk_list_box_row, GTK, LIST_BOX_ROW, GtkWidget)

/**
 * GtkListBoxRowClass:
 * @parent_class: parent class
 * @activate: class handler for the ::activate signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkListBoxRow.
 *
 * Since: 4.0
 */
struct _GtkListBoxRowClass {
	GtkWidgetClass parent_class;

	void (*activate)(GtkListBoxRow *row);

	gpointer padding[8];
};

typedef void (*GtkListBoxUpdateHeaderFunc)(GtkListBoxRow *row, GtkListBoxRow *before,
					   gpointer user_data);

/**
 * GTK_TYPE_LIST_BOX:
 *
 * Gets the #GType of #GtkListBox.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LIST_BOX (gtk_list_box_get_type())
/**
 * gtk_list_box_get_type:
 *
 * Returns the #GType identifier for #GtkListBox.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_list_box_get_type(void);
/**
 * GtkListBox:
 *
 * Vertical list container.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkListBox, gtk_list_box, GTK, LIST_BOX, GtkWidget)

/**
 * gtk_list_box_bind_model:
 * @box: a #GtkListBox
 * @model: (nullable) (transfer none): the #GListModel to bind
 * @create_widget_func: (nullable): function to create rows for items
 * @user_data: (nullable): data passed to @create_widget_func
 * @user_data_free_func: (nullable): destroy notify for @user_data
 *
 * Binds @box to @model, creating a row for each item. Previous bindings are
 * removed automatically.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_bind_model(GtkListBox *box, GListModel *model,
					GtkListBoxCreateWidgetFunc create_widget_func,
					gpointer user_data,
					GDestroyNotify user_data_free_func);

/**
 * gtk_list_box_row_new:
 *
 * Creates a new #GtkListBoxRow.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_list_box_row_new(void);
/**
 * gtk_list_box_row_set_child:
 * @row: a #GtkListBoxRow
 * @child: (nullable) the child node or widget
 *
 * Sets the child widget of @row.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_row_set_child(GtkListBoxRow *row, GtkWidget *child);
/**
 * gtk_list_box_row_get_child:
 * @row: a #GtkListBoxRow
 *
 * Returns the child widget of @row, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_list_box_row_get_child(GtkListBoxRow *row);
/**
 * gtk_list_box_row_get_index:
 * @row: a #GtkListBoxRow
 *
 * Returns the index of @row in its parent list box, or -1.
 *
 * Returns: the row index, or -1
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_list_box_row_get_index(GtkListBoxRow *row);
/**
 * gtk_list_box_row_changed:
 * @row: a #GtkListBoxRow
 *
 * Notifies the parent list box that @row changed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_row_changed(GtkListBoxRow *row);
/**
 * gtk_list_box_row_is_selected:
 * @row: a #GtkListBoxRow
 *
 * Returns whether @row is selected.
 *
 * Returns: %TRUE if selected
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_box_row_is_selected(GtkListBoxRow *row);
/**
 * gtk_list_box_row_set_selectable:
 * @row: a #GtkListBoxRow
 * @selectable: whether the row can be selected
 *
 * Sets whether @row can be selected.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_row_set_selectable(GtkListBoxRow *row, gboolean selectable);
/**
 * gtk_list_box_row_get_selectable:
 * @row: a #GtkListBoxRow
 *
 * Returns whether @row can be selected.
 *
 * Returns: %TRUE if selectable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_box_row_get_selectable(GtkListBoxRow *row);
/**
 * gtk_list_box_row_set_activatable:
 * @row: a #GtkListBoxRow
 * @activatable: whether the row can be activated
 *
 * Sets whether @row can be activated.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_row_set_activatable(GtkListBoxRow *row, gboolean activatable);
/**
 * gtk_list_box_row_get_activatable:
 * @row: a #GtkListBoxRow
 *
 * Returns whether @row can be activated.
 *
 * Returns: %TRUE if activatable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_box_row_get_activatable(GtkListBoxRow *row);

/**
 * gtk_list_box_new:
 *
 * Creates a new #GtkListBox.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_list_box_new(void);
/**
 * gtk_list_box_prepend:
 * @box: a #GtkBox
 * @child: the child node or widget
 *
 * Prepends @child to @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_prepend(GtkListBox *box, GtkWidget *child);
/**
 * gtk_list_box_append:
 * @box: a #GtkBox
 * @child: the child node or widget
 *
 * Appends @child to @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_append(GtkListBox *box, GtkWidget *child);
/**
 * gtk_list_box_insert:
 * @box: a #GtkBox
 * @child: the child node or widget
 * @position: the cursor position
 *
 * Inserts @child at @position in @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_insert(GtkListBox *box, GtkWidget *child, int position);
/**
 * gtk_list_box_remove:
 * @box: a #GtkBox
 * @child: the child node or widget
 *
 * Removes @child from @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_remove(GtkListBox *box, GtkWidget *child);
/**
 * gtk_list_box_remove_all:
 * @box: a #GtkBox
 *
 * Removes all children from @box.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_box_remove_all(GtkListBox *box);
/**
 * gtk_list_box_get_row_at_index:
 * @box: a #GtkBox
 * @index_: the index 
 *
 * Returns the row at @index_ in @box, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GtkListBoxRow
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListBoxRow *gtk_list_box_get_row_at_index(GtkListBox *box, int index_);
/**
 * gtk_list_box_get_row_at_y:
 * @box: a #GtkBox
 * @y: the y coordinate
 *
 * Returns the row at vertical position @y in @box, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GtkListBoxRow
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListBoxRow *gtk_list_box_get_row_at_y(GtkListBox *box, int y);
/**
 * gtk_list_box_select_row:
 * @box: a #GtkBox
 * @row: (nullable) a #GtkListBoxRow
 *
 * Selects @row in @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_select_row(GtkListBox *box, GtkListBoxRow *row);
/**
 * gtk_list_box_unselect_row:
 * @box: a #GtkBox
 * @row: a #GtkListBoxRow
 *
 * Unselects @row in @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_unselect_row(GtkListBox *box, GtkListBoxRow *row);
/**
 * gtk_list_box_unselect_all:
 * @box: a #GtkBox
 *
 * Unselects all rows in @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_unselect_all(GtkListBox *box);
/**
 * gtk_list_box_select_all:
 * @box: a #GtkBox
 *
 * Selects all selectable rows in @box when in multiple selection mode.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_select_all(GtkListBox *box);
/**
 * gtk_list_box_get_selected_row:
 * @box: a #GtkBox
 *
 * Returns the selected row of @box, or %NULL.
 *
 * Returns: (transfer none) (nullable) the selected #GtkListBoxRow
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListBoxRow *gtk_list_box_get_selected_row(GtkListBox *box);
/**
 * gtk_list_box_get_selected_rows:
 * @box: a #GtkBox
 *
 * Returns a newly allocated list of selected rows of @box.
 *
 * Returns: (transfer container) a newly allocated #GList of rows
 *
 * Since: 4.0
 */
DTK_PUBLIC GList *gtk_list_box_get_selected_rows(GtkListBox *box);
/**
 * gtk_list_box_set_selection_mode:
 * @box: a #GtkBox
 * @mode: the mode
 *
 * Sets the #GtkSelectionMode of @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_set_selection_mode(GtkListBox *box, GtkSelectionMode mode);
/**
 * gtk_list_box_get_selection_mode:
 * @box: a #GtkBox
 *
 * Returns the #GtkSelectionMode of @box.
 *
 * Returns: the #GtkSelectionMode
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSelectionMode gtk_list_box_get_selection_mode(GtkListBox *box);
/**
 * gtk_list_box_set_activate_on_single_click:
 * @box: a #GtkBox
 * @single: whether a single click activates the row
 *
 * Sets whether a single click activates rows.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_set_activate_on_single_click(GtkListBox *box, gboolean single);
/**
 * gtk_list_box_get_activate_on_single_click:
 * @box: a #GtkBox
 *
 * Returns whether a single click activates rows.
 *
 * Returns: %TRUE if single click activates
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_box_get_activate_on_single_click(GtkListBox *box);
/**
 * gtk_list_box_set_show_separators:
 * @box: a #GtkBox
 * @show_separators: whether to show separators
 *
 * Sets whether @box draws separators between rows.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_box_set_show_separators(GtkListBox *box, gboolean show_separators);
/**
 * gtk_list_box_get_show_separators:
 * @box: a #GtkBox
 *
 * Returns whether @box draws separators between rows.
 *
 * Returns: %TRUE if separators are shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_box_get_show_separators(GtkListBox *box);
DTK_PUBLIC GtkAdjustment *gtk_list_box_get_adjustment(GtkListBox *box);
DTK_PUBLIC void gtk_list_box_set_adjustment(GtkListBox *box, GtkAdjustment *adjustment);

DTK_PUBLIC void gtk_list_box_row_set_header(GtkListBoxRow *row, GtkWidget *header);
DTK_PUBLIC GtkWidget *gtk_list_box_row_get_header(GtkListBoxRow *row);
DTK_PUBLIC void gtk_list_box_set_header_func(GtkListBox *box, GtkListBoxUpdateHeaderFunc func,
					      gpointer user_data, GDestroyNotify destroy);
DTK_PUBLIC void gtk_list_box_invalidate_headers(GtkListBox *box);
DTK_PUBLIC void gtk_list_box_set_tab_behavior(GtkListBox *box, int behavior);
DTK_PUBLIC int gtk_list_box_get_tab_behavior(GtkListBox *box);
G_END_DECLS

#endif /* __GTK_LIST_BOX_H__ */
