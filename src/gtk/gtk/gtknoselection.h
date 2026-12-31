/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkNoSelection. */
#ifndef __GTK_NO_SELECTION_H__
#define __GTK_NO_SELECTION_H__

#include <gtk/gtkselectionmodel.h>

/**
 * SECTION:gtknoselection
 * @title: No Selection
 * @short_description: Selection model that never selects anything
 *
 * #GtkNoSelection is a #GtkSelectionModel wrapper around a #GListModel
 * that never selects any item. It is useful for list widgets that require
 * a selection model but should not offer selection.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_NO_SELECTION:
 *
 * Gets the #GType of #GtkNoSelection.
 *
 * Since: 4.0
 */
#define GTK_TYPE_NO_SELECTION (gtk_no_selection_get_type())
/**
 * gtk_no_selection_get_type:
 *
 * Returns the #GType identifier for #GtkNoSelection.
 *
 * Returns: the #GType of #GtkNoSelection
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_no_selection_get_type(void);
/**
 * GtkNoSelection:
 *
 * Selection model that never selects items.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkNoSelection, gtk_no_selection, GTK, NO_SELECTION, GObject)

/**
 * gtk_no_selection_new:
 * @model: (nullable) (transfer full): the #GListModel to wrap
 *
 * Creates a new #GtkNoSelection, taking ownership of @model.
 *
 * Returns: (transfer full): a new #GtkNoSelection
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkNoSelection *gtk_no_selection_new(GListModel *model);
/**
 * gtk_no_selection_get_model:
 * @self: a #GtkNoSelection
 *
 * Returns the wrapped model.
 *
 * Returns: (transfer none) (nullable): the #GListModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GListModel *gtk_no_selection_get_model(GtkNoSelection *self);
/**
 * gtk_no_selection_set_model:
 * @self: a #GtkNoSelection
 * @model: (nullable) (transfer none): the #GListModel to wrap
 *
 * Sets the model that @self wraps.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_no_selection_set_model(GtkNoSelection *self, GListModel *model);

G_END_DECLS

#endif /* __GTK_NO_SELECTION_H__ */
