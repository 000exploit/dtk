/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSelectionModel interface. */
#ifndef __GTK_SELECTION_MODEL_H__
#define __GTK_SELECTION_MODEL_H__

#include <gio/gio.h>
#include <gtk/gtkbitset.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtkselectionmodel
 * @title: Selection Model
 * @short_description: Interface for selection in list models
 *
 * #GtkSelectionModel is an interface implemented by list models that
 * support selection. It extends #GListModel and adds selection queries,
 * mutation methods and the ::selection-changed signal.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SELECTION_MODEL:
 *
 * Gets the #GType of #GtkSelectionModel.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SELECTION_MODEL (gtk_selection_model_get_type())
/**
 * gtk_selection_model_get_type:
 *
 * Returns the #GType identifier for #GtkSelectionModel.
 *
 * Returns: the #GType of #GtkSelectionModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_selection_model_get_type(void);

/**
 * GtkSelectionModel:
 *
 * Interface for list models with selection.
 *
 * Since: 4.0
 */
G_DECLARE_INTERFACE(GtkSelectionModel, gtk_selection_model, GTK, SELECTION_MODEL, GListModel)

/**
 * GtkSelectionModelInterface:
 * @g_iface: parent interface
 * @is_selected: return whether the item at @position is selected
 * @get_selection_in_range: return a bitset of selected items in a range
 * @select_item: select one item
 * @unselect_item: unselect one item
 * @select_range: select a range of items
 * @unselect_range: unselect a range of items
 * @select_all: select all items
 * @unselect_all: unselect all items
 * @set_selection: set the selection state described by selected and mask
 *
 * The virtual function table for #GtkSelectionModel.
 *
 * Since: 4.0
 */
struct _GtkSelectionModelInterface {
	GTypeInterface g_iface;

	gboolean (*is_selected)(GtkSelectionModel *model, guint position);
	GtkBitset *(*get_selection_in_range)(GtkSelectionModel *model, guint position,
					     guint n_items);
	gboolean (*select_item)(GtkSelectionModel *model, guint position,
				gboolean unselect_rest);
	gboolean (*unselect_item)(GtkSelectionModel *model, guint position);
	gboolean (*select_range)(GtkSelectionModel *model, guint position, guint n_items,
				 gboolean unselect_rest);
	gboolean (*unselect_range)(GtkSelectionModel *model, guint position, guint n_items);
	gboolean (*select_all)(GtkSelectionModel *model);
	gboolean (*unselect_all)(GtkSelectionModel *model);
	gboolean (*set_selection)(GtkSelectionModel *model, GtkBitset *selected,
				  GtkBitset *mask);
};

/**
 * gtk_selection_model_is_selected:
 * @model: a #GtkSelectionModel
 * @position: the position to query
 *
 * Checks whether the item at @position is selected.
 *
 * Returns: %TRUE if the item is selected
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_is_selected(GtkSelectionModel *model, guint position);
/**
 * gtk_selection_model_get_selection:
 * @model: a #GtkSelectionModel
 *
 * Returns a bitset with all selected items.
 *
 * Returns: (transfer full): a new #GtkBitset
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBitset *gtk_selection_model_get_selection(GtkSelectionModel *model);
/**
 * gtk_selection_model_get_selection_in_range:
 * @model: a #GtkSelectionModel
 * @position: the first position
 * @n_items: the number of items
 *
 * Returns a bitset with selected items in the given range.
 *
 * Returns: (transfer full): a new #GtkBitset
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBitset *gtk_selection_model_get_selection_in_range(GtkSelectionModel *model,
								guint position, guint n_items);
/**
 * gtk_selection_model_select_item:
 * @model: a #GtkSelectionModel
 * @position: the position to select
 * @unselect_rest: whether to unselect all other items
 *
 * Selects the item at @position.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_select_item(GtkSelectionModel *model, guint position,
						    gboolean unselect_rest);
/**
 * gtk_selection_model_unselect_item:
 * @model: a #GtkSelectionModel
 * @position: the position to unselect
 *
 * Unselects the item at @position.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_unselect_item(GtkSelectionModel *model, guint position);
/**
 * gtk_selection_model_select_range:
 * @model: a #GtkSelectionModel
 * @position: the first position
 * @n_items: the number of items
 * @unselect_rest: whether to unselect all other items
 *
 * Selects a range of items.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_select_range(GtkSelectionModel *model, guint position,
						     guint n_items, gboolean unselect_rest);
/**
 * gtk_selection_model_unselect_range:
 * @model: a #GtkSelectionModel
 * @position: the first position
 * @n_items: the number of items
 *
 * Unselects a range of items.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_unselect_range(GtkSelectionModel *model, guint position,
						       guint n_items);
/**
 * gtk_selection_model_select_all:
 * @model: a #GtkSelectionModel
 *
 * Selects all items.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_select_all(GtkSelectionModel *model);
/**
 * gtk_selection_model_unselect_all:
 * @model: a #GtkSelectionModel
 *
 * Unselects all items.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_unselect_all(GtkSelectionModel *model);
/**
 * gtk_selection_model_set_selection:
 * @model: a #GtkSelectionModel
 * @selected: the selected items
 * @mask: the items whose selection state should be changed
 *
 * Changes the selection state of all items in @mask to match @selected.
 *
 * Returns: %TRUE if the operation succeeded
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_selection_model_set_selection(GtkSelectionModel *model,
						      GtkBitset *selected, GtkBitset *mask);
/**
 * gtk_selection_model_selection_changed:
 * @model: a #GtkSelectionModel
 * @position: the first changed position
 * @n_items: the number of changed items
 *
 * Emits the ::selection-changed signal.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_selection_model_selection_changed(GtkSelectionModel *model, guint position,
						      guint n_items);

G_END_DECLS

#endif /* __GTK_SELECTION_MODEL_H__ */
