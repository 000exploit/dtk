/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkListView. */
#ifndef __GTK_LIST_VIEW_H__
#define __GTK_LIST_VIEW_H__

#include <gtk/gtklistitemfactory.h>
#include <gtk/gtkselectionmodel.h>
#include <gtk/gtkwidget.h>

/**
 * SECTION:gtklistview
 * @title: List View
 * @short_description: Virtualized list widget backed by a selection model
 *
 * #GtkListView presents the items of a #GtkSelectionModel as a vertically
 * scrolling list. Only visible rows are realized and row widgets are
 * recycled through a #GtkListItemFactory. It is typically placed inside a
 * #GtkScrolledWindow.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_LIST_VIEW:
 *
 * Gets the #GType of #GtkListView.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LIST_VIEW (gtk_list_view_get_type())
/**
 * gtk_list_view_get_type:
 *
 * Returns the #GType identifier for #GtkListView.
 *
 * Returns: the #GType of #GtkListView
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_list_view_get_type(void);
/**
 * GtkListView:
 *
 * Virtualized list widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkListView, gtk_list_view, GTK, LIST_VIEW, GtkWidget)

/**
 * gtk_list_view_new:
 * @model: (nullable) (transfer full): the #GtkSelectionModel to display
 * @factory: (nullable) (transfer full): the #GtkListItemFactory to use
 *
 * Creates a new #GtkListView, taking ownership of @model and @factory.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_list_view_new(GtkSelectionModel *model,
					GtkListItemFactory *factory);
/**
 * gtk_list_view_get_model:
 * @self: a #GtkListView
 *
 * Returns the model of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkSelectionModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSelectionModel *gtk_list_view_get_model(GtkListView *self);
/**
 * gtk_list_view_set_model:
 * @self: a #GtkListView
 * @model: (nullable) (transfer none): the #GtkSelectionModel
 *
 * Sets the model of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_view_set_model(GtkListView *self, GtkSelectionModel *model);
/**
 * gtk_list_view_set_factory:
 * @self: a #GtkListView
 * @factory: (nullable) (transfer none): the #GtkListItemFactory
 *
 * Sets the factory of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_view_set_factory(GtkListView *self, GtkListItemFactory *factory);
/**
 * gtk_list_view_get_factory:
 * @self: a #GtkListView
 *
 * Returns the factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkListItemFactory *gtk_list_view_get_factory(GtkListView *self);
/**
 * gtk_list_view_set_header_factory:
 * @self: a #GtkListView
 * @factory: (nullable) (transfer none): the header factory
 *
 * Sets the header factory of @self. The factory is stored for compatibility;
 * DTK does not render list headers.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_view_set_header_factory(GtkListView *self,
						 GtkListItemFactory *factory);
/**
 * gtk_list_view_get_header_factory:
 * @self: a #GtkListView
 *
 * Returns the header factory of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkListItemFactory
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkListItemFactory *gtk_list_view_get_header_factory(GtkListView *self);
/**
 * gtk_list_view_set_show_separators:
 * @self: a #GtkListView
 * @show_separators: whether to show separators
 *
 * Sets whether separators are drawn between rows.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_view_set_show_separators(GtkListView *self,
						  gboolean show_separators);
/**
 * gtk_list_view_get_show_separators:
 * @self: a #GtkListView
 *
 * Returns whether separators are drawn between rows.
 *
 * Returns: %TRUE if separators are shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_view_get_show_separators(GtkListView *self);
/**
 * gtk_list_view_set_single_click_activate:
 * @self: a #GtkListView
 * @single_click_activate: whether a single click activates
 *
 * Sets whether a single click activates a row.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_view_set_single_click_activate(GtkListView *self,
							gboolean single_click_activate);
/**
 * gtk_list_view_get_single_click_activate:
 * @self: a #GtkListView
 *
 * Returns whether a single click activates a row.
 *
 * Returns: %TRUE if a single click activates
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_view_get_single_click_activate(GtkListView *self);
/**
 * gtk_list_view_set_enable_rubberband:
 * @self: a #GtkListView
 * @enable_rubberband: whether rubberband selection is enabled
 *
 * Sets whether rubberband selection is enabled. The flag is stored and
 * rubberband dragging is not implemented in DTK.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_list_view_set_enable_rubberband(GtkListView *self,
						    gboolean enable_rubberband);
/**
 * gtk_list_view_get_enable_rubberband:
 * @self: a #GtkListView
 *
 * Returns whether rubberband selection is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_list_view_get_enable_rubberband(GtkListView *self);
/**
 * gtk_list_view_set_tab_behavior:
 * @self: a #GtkListView
 * @tab_behavior: the #GtkListTabBehavior
 *
 * Sets the Tab key focus behavior of @self.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_view_set_tab_behavior(GtkListView *self,
					       GtkListTabBehavior tab_behavior);
/**
 * gtk_list_view_get_tab_behavior:
 * @self: a #GtkListView
 *
 * Returns the Tab key focus behavior of @self.
 *
 * Returns: the #GtkListTabBehavior
 *
 * Since: 4.12
 */
DTK_PUBLIC GtkListTabBehavior gtk_list_view_get_tab_behavior(GtkListView *self);
/**
 * gtk_list_view_scroll_to:
 * @self: a #GtkListView
 * @pos: the position to scroll to
 * @flags: the #GtkListScrollFlags
 * @scroll: (nullable): scroll parameters (unused in DTK)
 *
 * Scrolls @self so that the item at @pos is visible, optionally focusing
 * and selecting it.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_list_view_scroll_to(GtkListView *self, guint pos, GtkListScrollFlags flags,
					GtkScrollInfo *scroll);

G_END_DECLS

#endif /* __GTK_LIST_VIEW_H__ */
