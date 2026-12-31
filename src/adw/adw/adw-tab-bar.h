/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __ADW_TAB_BAR_H__
#define __ADW_TAB_BAR_H__
#include <gtk/gtk.h>
#include <adw/adw-tab-view.h>
G_BEGIN_DECLS
#ifndef ADW_AVAILABLE_IN_ALL
#define ADW_AVAILABLE_IN_ALL
#endif
#define ADW_TYPE_TAB_BAR (adw_tab_bar_get_type())
ADW_AVAILABLE_IN_ALL GType adw_tab_bar_get_type(void);
G_DECLARE_FINAL_TYPE(AdwTabBar, adw_tab_bar, ADW, TAB_BAR, GtkWidget)
ADW_AVAILABLE_IN_ALL AdwTabBar *adw_tab_bar_new(void);
ADW_AVAILABLE_IN_ALL AdwTabView *adw_tab_bar_get_view(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_view(AdwTabBar *self, AdwTabView *view);
ADW_AVAILABLE_IN_ALL GtkWidget *adw_tab_bar_get_start_action_widget(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_start_action_widget(AdwTabBar *self, GtkWidget *widget);
ADW_AVAILABLE_IN_ALL GtkWidget *adw_tab_bar_get_end_action_widget(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_end_action_widget(AdwTabBar *self, GtkWidget *widget);
ADW_AVAILABLE_IN_ALL gboolean adw_tab_bar_get_autohide(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_autohide(AdwTabBar *self, gboolean autohide);
ADW_AVAILABLE_IN_ALL gboolean adw_tab_bar_get_tabs_revealed(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL gboolean adw_tab_bar_get_expand_tabs(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_expand_tabs(AdwTabBar *self, gboolean expand_tabs);
ADW_AVAILABLE_IN_ALL gboolean adw_tab_bar_get_inverted(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_inverted(AdwTabBar *self, gboolean inverted);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_setup_extra_drop_target(AdwTabBar *self, GdkDragAction actions, GType *types, gsize n_types);
ADW_AVAILABLE_IN_ALL GdkDragAction adw_tab_bar_get_extra_drag_preferred_action(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL gboolean adw_tab_bar_get_extra_drag_preload(AdwTabBar *self);
ADW_AVAILABLE_IN_ALL void adw_tab_bar_set_extra_drag_preload(AdwTabBar *self, gboolean preload);
ADW_AVAILABLE_IN_ALL gboolean adw_tab_bar_get_is_overflowing(AdwTabBar *self);
G_END_DECLS
#endif
