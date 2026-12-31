/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkPopoverMenu widget (source-compatible subset of GTK 4). */
#ifndef __GTK_POPOVER_MENU_H__
#define __GTK_POPOVER_MENU_H__

#include <gtk/gtkpopover.h>

/**
 * SECTION:gtkpopovermenu
 * @title: Popover Menu
 * @short_description: Popover that can be used as a menu
 *
 * A popover presenting a #GMenuModel as a menu.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_POPOVER_MENU:
 *
 * Gets the #GType of #GtkPopoverMenu.
 *
 * Since: 4.0
 */
#define GTK_TYPE_POPOVER_MENU (gtk_popover_menu_get_type())
/**
 * GTK_POPOVER_MENU:
 * @o: a widget instance
 *
 * Casts @o to #GtkPopoverMenu.
 *
 * Since: 4.0
 */
#define GTK_POPOVER_MENU(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), GTK_TYPE_POPOVER_MENU, GtkPopoverMenu))
/**
 * GTK_IS_POPOVER_MENU:
 * @o: a widget instance
 *
 * Checks whether @o is a #GtkPopoverMenu.
 *
 * Since: 4.0
 */
#define GTK_IS_POPOVER_MENU(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_POPOVER_MENU))

/**
 * GtkPopoverMenu:
 *
 * Menu popover widget.
 *
 * Since: 4.0
 */
typedef struct _GtkPopoverMenu GtkPopoverMenu;

/**
 * gtk_popover_menu_get_type:
 *
 * Returns the #GType identifier for #GtkPopoverMenu.
 *
 * Returns: the #GType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_popover_menu_get_type(void);
/**
 * gtk_popover_menu_new_from_model:
 * @model: (nullable): a #GMenuModel
 *
 * Creates a #GtkPopoverMenu from @model with sliding submenus.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_popover_menu_new_from_model(GMenuModel *model);
/**
 * gtk_popover_menu_new_from_model_full:
 * @model: (nullable): a #GMenuModel
 * @flags: a set of #GtkPopoverMenuFlags
 *
 * Creates a #GtkPopoverMenu from @model with the given @flags.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_popover_menu_new_from_model_full(GMenuModel *model,
							   GtkPopoverMenuFlags flags);
/**
 * gtk_popover_menu_set_menu_model:
 * @popover: a #GtkPopoverMenu
 * @model: (nullable): a #GMenuModel
 *
 * Sets the menu model of @popover and rebuilds its contents.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_menu_set_menu_model(GtkPopoverMenu *popover, GMenuModel *model);
/**
 * gtk_popover_menu_get_menu_model:
 * @popover: a #GtkPopoverMenu
 *
 * Returns the menu model of @popover.
 *
 * Returns: (transfer none) (nullable): the #GMenuModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GMenuModel *gtk_popover_menu_get_menu_model(GtkPopoverMenu *popover);
/**
 * gtk_popover_menu_set_flags:
 * @popover: a #GtkPopoverMenu
 * @flags: a set of #GtkPopoverMenuFlags
 *
 * Sets the flags of @popover.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gtk_popover_menu_set_flags(GtkPopoverMenu *popover,
					   GtkPopoverMenuFlags flags);
/**
 * gtk_popover_menu_get_flags:
 * @popover: a #GtkPopoverMenu
 *
 * Returns the flags of @popover.
 *
 * Returns: the #GtkPopoverMenuFlags
 *
 * Since: 4.14
 */
DTK_PUBLIC GtkPopoverMenuFlags gtk_popover_menu_get_flags(GtkPopoverMenu *popover);
/**
 * gtk_popover_menu_add_child:
 * @popover: a #GtkPopoverMenu
 * @child: the widget to add
 * @id: the custom ID matching a menu item's "custom" attribute
 *
 * Adds a custom widget to a generated menu.
 *
 * Returns: %TRUE if @id was found
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_menu_add_child(GtkPopoverMenu *popover, GtkWidget *child,
					       const char *id);
/**
 * gtk_popover_menu_remove_child:
 * @popover: a #GtkPopoverMenu
 * @child: the widget to remove
 *
 * Removes a custom widget added with gtk_popover_menu_add_child().
 *
 * Returns: %TRUE if the widget was removed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_menu_remove_child(GtkPopoverMenu *popover, GtkWidget *child);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkPopoverMenu, g_object_unref)

G_END_DECLS

#endif /* __GTK_POPOVER_MENU_H__ */
