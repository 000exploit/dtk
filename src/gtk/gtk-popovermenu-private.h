/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal hooks shared between GtkPopover, GtkPopoverMenu and GtkModelButton. */
#ifndef DTK_GTK_POPOVERMENU_PRIVATE_H
#define DTK_GTK_POPOVERMENU_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

gboolean dtk_popover_menu_handle_key(GtkWidget *popover, GdkEvent *event);
gboolean dtk_popover_menu_activate_submenu(GtkWidget *popover, GtkWidget *button);
gboolean dtk_popover_menu_go_back(GtkWidget *popover);
void dtk_popover_menu_submenu_shown(GtkWidget *popover, GtkWidget *button,
				    GtkWidget *submenu);
void dtk_popover_menu_submenu_hidden(GtkWidget *popover, GtkWidget *submenu);
GtkWidget *dtk_popover_menu_get_open_submenu(GtkWidget *popover);
void dtk_popover_menu_set_open_submenu(GtkWidget *popover, GtkWidget *submenu);
GtkWidget *dtk_popover_menu_get_parent_menu(GtkWidget *popover);
void dtk_popover_menu_set_parent_menu(GtkWidget *popover, GtkWidget *parent);
void dtk_popover_menu_set_active_item(GtkWidget *popover, GtkWidget *item);
GtkWidget *dtk_popover_menu_get_visible_page(GtkWidget *popover);
GtkWidget *dtk_popover_menu_get_main_page(GtkWidget *popover);
GtkWidget *dtk_popover_menu_get_page_parent_button(GtkWidget *popover, GtkWidget *page);
gboolean dtk_popover_menu_is_sliding_page(GtkWidget *popover, GtkWidget *page);

G_END_DECLS

#endif /* DTK_GTK_POPOVERMENU_PRIVATE_H */
