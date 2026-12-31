/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __ADW_TAB_BUTTON_H__
#define __ADW_TAB_BUTTON_H__
#include <gtk/gtk.h>
#include <adw/adw-tab-view.h>
G_BEGIN_DECLS
#ifndef ADW_AVAILABLE_IN_ALL
#define ADW_AVAILABLE_IN_ALL
#endif
#define ADW_TYPE_TAB_BUTTON (adw_tab_button_get_type())
ADW_AVAILABLE_IN_ALL GType adw_tab_button_get_type(void);
G_DECLARE_FINAL_TYPE(AdwTabButton, adw_tab_button, ADW, TAB_BUTTON, GtkButton)
ADW_AVAILABLE_IN_ALL GtkWidget *adw_tab_button_new(void);
ADW_AVAILABLE_IN_ALL AdwTabView *adw_tab_button_get_view(AdwTabButton *self);
ADW_AVAILABLE_IN_ALL void adw_tab_button_set_view(AdwTabButton *self, AdwTabView *view);
G_END_DECLS
#endif
