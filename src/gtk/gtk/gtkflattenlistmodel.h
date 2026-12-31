/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFlattenListModel. */
#ifndef __GTK_FLATTEN_LIST_MODEL_H__
#define __GTK_FLATTEN_LIST_MODEL_H__

#include <gio/gio.h>

/**
 * SECTION:gtkflattenlistmodel
 * @title: Flatten List Model
 * @short_description: A list model that flattens a model of models
 *
 * #GtkFlattenListModel wraps a #GListModel whose items are themselves
 * #GListModel instances and exposes all items of those nested models as a
 * single flat list.  Items that are not #GListModel (including %NULL) are
 * treated as empty.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_FLATTEN_LIST_MODEL:
 *
 * Gets the #GType of #GtkFlattenListModel.
 *
 * Since: 4.0
 */
#define GTK_TYPE_FLATTEN_LIST_MODEL (gtk_flatten_list_model_get_type())
/**
 * gtk_flatten_list_model_get_type:
 *
 * Returns the #GType identifier for #GtkFlattenListModel.
 *
 * Returns: the #GType of #GtkFlattenListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_flatten_list_model_get_type(void);
/**
 * GtkFlattenListModel:
 *
 * A list model flattening a model of list models.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkFlattenListModel, gtk_flatten_list_model, GTK, FLATTEN_LIST_MODEL, GObject)

/**
 * gtk_flatten_list_model_new:
 * @model: (nullable) (transfer full): the #GListModel to flatten
 *
 * Creates a new #GtkFlattenListModel for @model.
 *
 * Returns: (transfer full): a new #GtkFlattenListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkFlattenListModel *gtk_flatten_list_model_new(GListModel *model);
/**
 * gtk_flatten_list_model_set_model:
 * @self: a #GtkFlattenListModel
 * @model: (nullable) (transfer none): the #GListModel to flatten
 *
 * Sets the model to flatten.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_flatten_list_model_set_model(GtkFlattenListModel *self, GListModel *model);
/**
 * gtk_flatten_list_model_get_model:
 * @self: a #GtkFlattenListModel
 *
 * Returns the model being flattened.
 *
 * Returns: (transfer none) (nullable): the #GListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_flatten_list_model_get_model(GtkFlattenListModel *self);
/**
 * gtk_flatten_list_model_get_model_for_item:
 * @self: a #GtkFlattenListModel
 * @position: the position in the flattened model
 *
 * Returns the nested model that contains the item at @position.
 *
 * Returns: (transfer none) (nullable): the nested #GListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_flatten_list_model_get_model_for_item(GtkFlattenListModel *self,
								 guint position);

G_END_DECLS

#endif /* __GTK_FLATTEN_LIST_MODEL_H__ */
