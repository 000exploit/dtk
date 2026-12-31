/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSortListModel. */
#ifndef __GTK_SORT_LIST_MODEL_H__
#define __GTK_SORT_LIST_MODEL_H__

#include <gio/gio.h>
#include <gtk/gtksorter.h>

/**
 * SECTION:gtksortlistmodel
 * @title: Sort List Model
 * @short_description: List model sorting another model
 *
 * #GtkSortListModel wraps a #GListModel and exposes its items ordered by a
 * #GtkSorter. Sorting is stable and keeps equal items in their source order.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SORT_LIST_MODEL:
 *
 * Gets the #GType of #GtkSortListModel.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SORT_LIST_MODEL (gtk_sort_list_model_get_type())
/**
 * gtk_sort_list_model_get_type:
 *
 * Returns the #GType identifier for #GtkSortListModel.
 *
 * Returns: the #GType of #GtkSortListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_sort_list_model_get_type(void);
/**
 * GtkSortListModel:
 *
 * List model sorting the items of another model.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSortListModel, gtk_sort_list_model, GTK, SORT_LIST_MODEL, GObject)

/**
 * gtk_sort_list_model_new:
 * @model: (nullable) (transfer full): the #GListModel to sort
 * @sorter: (nullable) (transfer full): the #GtkSorter to use
 *
 * Creates a new #GtkSortListModel, taking ownership of @model and @sorter.
 *
 * Returns: (transfer full): a new #GtkSortListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSortListModel *gtk_sort_list_model_new(GListModel *model, GtkSorter *sorter);
/**
 * gtk_sort_list_model_set_sorter:
 * @self: a #GtkSortListModel
 * @sorter: (nullable) (transfer none): the #GtkSorter to use
 *
 * Sets the sorter of @self and resorts the items.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_sort_list_model_set_sorter(GtkSortListModel *self, GtkSorter *sorter);
/**
 * gtk_sort_list_model_get_sorter:
 * @self: a #GtkSortListModel
 *
 * Returns the sorter of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSorter *gtk_sort_list_model_get_sorter(GtkSortListModel *self);
/**
 * gtk_sort_list_model_set_section_sorter:
 * @self: a #GtkSortListModel
 * @sorter: (nullable) (transfer none): the section sorter
 *
 * Sets the section sorter of @self. Section sorting is stored for
 * compatibility and does not add section headers in DTK.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_sort_list_model_set_section_sorter(GtkSortListModel *self,
						       GtkSorter *sorter);
/**
 * gtk_sort_list_model_get_section_sorter:
 * @self: a #GtkSortListModel
 *
 * Returns the section sorter of @self.
 *
 * Returns: (transfer none) (nullable): the section sorter
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkSorter *gtk_sort_list_model_get_section_sorter(GtkSortListModel *self);
/**
 * gtk_sort_list_model_set_model:
 * @self: a #GtkSortListModel
 * @model: (nullable) (transfer none): the #GListModel to sort
 *
 * Sets the model to be sorted.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_sort_list_model_set_model(GtkSortListModel *self, GListModel *model);
/**
 * gtk_sort_list_model_get_model:
 * @self: a #GtkSortListModel
 *
 * Returns the wrapped model.
 *
 * Returns: (transfer none) (nullable): the #GListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_sort_list_model_get_model(GtkSortListModel *self);
/**
 * gtk_sort_list_model_set_incremental:
 * @self: a #GtkSortListModel
 * @incremental: whether to sort incrementally
 *
 * Sets incremental sorting. DTK stores the flag and always sorts
 * immediately; no idle sorting is scheduled.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_sort_list_model_set_incremental(GtkSortListModel *self,
						    gboolean incremental);
/**
 * gtk_sort_list_model_get_incremental:
 * @self: a #GtkSortListModel
 *
 * Returns whether incremental sorting is enabled.
 *
 * Returns: %TRUE if incremental sorting is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_sort_list_model_get_incremental(GtkSortListModel *self);
/**
 * gtk_sort_list_model_get_pending:
 * @self: a #GtkSortListModel
 *
 * Returns the number of items not yet sorted.
 *
 * Returns: the pending count (always 0 in DTK)
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_sort_list_model_get_pending(GtkSortListModel *self);

G_END_DECLS

#endif /* __GTK_SORT_LIST_MODEL_H__ */
