/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSingleSelection. */
#ifndef __GTK_SINGLE_SELECTION_H__
#define __GTK_SINGLE_SELECTION_H__

#include <gtk/gtkselectionmodel.h>

/**
 * SECTION:gtksingleselection
 * @title: Single Selection
 * @short_description: Single selection model wrapping a list model
 *
 * #GtkSingleSelection is a #GtkSelectionModel that allows selecting a
 * single item of a #GListModel. It supports autoselection and optional
 * unselecting of the current item.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SINGLE_SELECTION:
 *
 * Gets the #GType of #GtkSingleSelection.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SINGLE_SELECTION (gtk_single_selection_get_type())
/**
 * gtk_single_selection_get_type:
 *
 * Returns the #GType identifier for #GtkSingleSelection.
 *
 * Returns: the #GType of #GtkSingleSelection
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_single_selection_get_type(void);
/**
 * GtkSingleSelection:
 *
 * Selection model that selects at most one item.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSingleSelection, gtk_single_selection, GTK, SINGLE_SELECTION, GObject)

/**
 * gtk_single_selection_new:
 * @model: (nullable) (transfer full): the #GListModel to manage
 *
 * Creates a new #GtkSingleSelection, taking ownership of @model.
 *
 * Returns: (transfer full): a new #GtkSingleSelection
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSingleSelection *gtk_single_selection_new(GListModel *model);
/**
 * gtk_single_selection_get_model:
 * @self: a #GtkSingleSelection
 *
 * Returns the wrapped model.
 *
 * Returns: (transfer none) (nullable): the #GListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_single_selection_get_model(GtkSingleSelection *self);
/**
 * gtk_single_selection_set_model:
 * @self: a #GtkSingleSelection
 * @model: (nullable) (transfer none): the #GListModel to wrap
 *
 * Sets the model that @self wraps.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_single_selection_set_model(GtkSingleSelection *self, GListModel *model);
/**
 * gtk_single_selection_get_selected:
 * @self: a #GtkSingleSelection
 *
 * Returns the selected position or %GTK_INVALID_LIST_POSITION.
 *
 * Returns: the selected position
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_single_selection_get_selected(GtkSingleSelection *self);
/**
 * gtk_single_selection_set_selected:
 * @self: a #GtkSingleSelection
 * @position: the position to select
 *
 * Selects the item at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_single_selection_set_selected(GtkSingleSelection *self, guint position);
/**
 * gtk_single_selection_get_selected_item:
 * @self: a #GtkSingleSelection
 *
 * Returns the selected item.
 *
 * Returns: (transfer none) (nullable): the selected item
 *
 * Since: 4.0
 */
DTK_PUBLIC gpointer gtk_single_selection_get_selected_item(GtkSingleSelection *self);
/**
 * gtk_single_selection_get_autoselect:
 * @self: a #GtkSingleSelection
 *
 * Returns whether autoselection is enabled.
 *
 * Returns: %TRUE if autoselect is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_single_selection_get_autoselect(GtkSingleSelection *self);
/**
 * gtk_single_selection_set_autoselect:
 * @self: a #GtkSingleSelection
 * @autoselect: whether to always keep one item selected
 *
 * Enables or disables autoselection.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_single_selection_set_autoselect(GtkSingleSelection *self,
						    gboolean autoselect);
/**
 * gtk_single_selection_get_can_unselect:
 * @self: a #GtkSingleSelection
 *
 * Returns whether unselecting the current item is allowed.
 *
 * Returns: %TRUE if the selection can be unset
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_single_selection_get_can_unselect(GtkSingleSelection *self);
/**
 * gtk_single_selection_set_can_unselect:
 * @self: a #GtkSingleSelection
 * @can_unselect: whether the selection may be unset
 *
 * Sets whether unselecting the current item is allowed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_single_selection_set_can_unselect(GtkSingleSelection *self,
						      gboolean can_unselect);

G_END_DECLS

#endif /* __GTK_SINGLE_SELECTION_H__ */
