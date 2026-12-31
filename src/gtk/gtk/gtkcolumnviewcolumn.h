/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkColumnViewColumn. */
#ifndef __GTK_COLUMN_VIEW_COLUMN_H__
#define __GTK_COLUMN_VIEW_COLUMN_H__

#include <gtk/gtklistitemfactory.h>
#include <gtk/gtksorter.h>
#include <gtk/gtktypes.h>
#include <gio/gio.h>

/**
 * SECTION:gtkcolumnviewcolumn
 * @title: Column View Column
 * @short_description: Column description for GtkColumnView
 *
 * #GtkColumnViewColumn describes a column of a #GtkColumnView: its title,
 * cell factory, sorter and width/visibility properties.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_COLUMN_VIEW_COLUMN:
 *
 * Gets the #GType of #GtkColumnViewColumn.
 *
 * Since: 4.0
 */
#define GTK_TYPE_COLUMN_VIEW_COLUMN (gtk_column_view_column_get_type())
/**
 * gtk_column_view_column_get_type:
 *
 * Returns the #GType identifier for #GtkColumnViewColumn.
 *
 * Returns: the #GType of #GtkColumnViewColumn
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_column_view_column_get_type(void);
/**
 * GtkColumnViewColumn:
 *
 * Column description for #GtkColumnView.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkColumnViewColumn, gtk_column_view_column, GTK, COLUMN_VIEW_COLUMN,
		     GObject)

/**
 * gtk_column_view_column_new:
 * @title: (nullable): the column title
 * @factory: (nullable) (transfer full): the cell factory
 *
 * Creates a new #GtkColumnViewColumn, taking ownership of @factory.
 *
 * Returns: (transfer full): a new #GtkColumnViewColumn
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkColumnViewColumn *gtk_column_view_column_new(const char *title,
							   GtkListItemFactory *factory);
/**
 * gtk_column_view_column_get_column_view:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the column view of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkColumnView
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkColumnView *gtk_column_view_column_get_column_view(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_factory:
 * @self: a #GtkColumnViewColumn
 * @factory: (nullable) (transfer none): the cell factory
 *
 * Sets the cell factory of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_factory(GtkColumnViewColumn *self,
						   GtkListItemFactory *factory);
/**
 * gtk_column_view_column_get_factory:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the cell factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_column_view_column_get_factory(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_title:
 * @self: a #GtkColumnViewColumn
 * @title: (nullable): the column title
 *
 * Sets the title of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_title(GtkColumnViewColumn *self, const char *title);
/**
 * gtk_column_view_column_get_title:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the title of @self.
 *
 * Returns: (transfer none) (nullable): the title
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_column_view_column_get_title(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_sorter:
 * @self: a #GtkColumnViewColumn
 * @sorter: (nullable) (transfer none): the #GtkSorter
 *
 * Sets the sorter of @self. Clicking the column header sorts with it.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_sorter(GtkColumnViewColumn *self, GtkSorter *sorter);
/**
 * gtk_column_view_column_get_sorter:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the sorter of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSorter *gtk_column_view_column_get_sorter(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_visible:
 * @self: a #GtkColumnViewColumn
 * @visible: whether the column is visible
 *
 * Sets whether the column is visible.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_visible(GtkColumnViewColumn *self, gboolean visible);
/**
 * gtk_column_view_column_get_visible:
 * @self: a #GtkColumnViewColumn
 *
 * Returns whether the column is visible.
 *
 * Returns: %TRUE if visible
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_column_get_visible(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_header_menu:
 * @self: a #GtkColumnViewColumn
 * @menu: (nullable) (transfer none): the header menu model
 *
 * Sets the header menu model of @self. It is stored; DTK does not render a
 * header menu popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_header_menu(GtkColumnViewColumn *self,
						       GMenuModel *menu);
/**
 * gtk_column_view_column_get_header_menu:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the header menu model of @self.
 *
 * Returns: (transfer none) (nullable): the #GMenuModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GMenuModel *gtk_column_view_column_get_header_menu(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_fixed_width:
 * @self: a #GtkColumnViewColumn
 * @fixed_width: the fixed width, or -1 for natural width
 *
 * Sets the fixed width of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_fixed_width(GtkColumnViewColumn *self,
						       int fixed_width);
/**
 * gtk_column_view_column_get_fixed_width:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the fixed width of @self, or -1.
 *
 * Returns: the fixed width
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_column_view_column_get_fixed_width(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_resizable:
 * @self: a #GtkColumnViewColumn
 * @resizable: whether the column is resizable
 *
 * Sets whether the column is resizable. The flag is stored; interactive
 * column resizing is not implemented in DTK.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_resizable(GtkColumnViewColumn *self,
						     gboolean resizable);
/**
 * gtk_column_view_column_get_resizable:
 * @self: a #GtkColumnViewColumn
 *
 * Returns whether the column is resizable.
 *
 * Returns: %TRUE if resizable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_column_get_resizable(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_expand:
 * @self: a #GtkColumnViewColumn
 * @expand: whether the column expands
 *
 * Sets whether the column expands to fill extra horizontal space.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_column_view_column_set_expand(GtkColumnViewColumn *self, gboolean expand);
/**
 * gtk_column_view_column_get_expand:
 * @self: a #GtkColumnViewColumn
 *
 * Returns whether the column expands.
 *
 * Returns: %TRUE if expanding
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_column_view_column_get_expand(GtkColumnViewColumn *self);
/**
 * gtk_column_view_column_set_id:
 * @self: a #GtkColumnViewColumn
 * @id: (nullable): the column id
 *
 * Sets the id of @self.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_column_view_column_set_id(GtkColumnViewColumn *self, const char *id);
/**
 * gtk_column_view_column_get_id:
 * @self: a #GtkColumnViewColumn
 *
 * Returns the id of @self.
 *
 * Returns: (transfer none) (nullable): the id
 *
 * Since: 4.10
 */
DTK_PUBLIC const char *gtk_column_view_column_get_id(GtkColumnViewColumn *self);

G_END_DECLS

#endif /* __GTK_COLUMN_VIEW_COLUMN_H__ */
