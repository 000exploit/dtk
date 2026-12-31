/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSearchBar minimal subset. */
#ifndef __GTK_SEARCH_BAR_H__
#define __GTK_SEARCH_BAR_H__

#include <gtk/gtkwidget.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_SEARCH_BAR (gtk_search_bar_get_type())
DTK_PUBLIC GType gtk_search_bar_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSearchBar, gtk_search_bar, GTK, SEARCH_BAR, GtkWidget)

DTK_PUBLIC GtkWidget *gtk_search_bar_new(void);
DTK_PUBLIC void gtk_search_bar_set_child(GtkSearchBar *bar, GtkWidget *child);
DTK_PUBLIC GtkWidget *gtk_search_bar_get_child(GtkSearchBar *bar);
DTK_PUBLIC void gtk_search_bar_connect_entry(GtkSearchBar *bar, GtkEditable *entry);
DTK_PUBLIC gboolean gtk_search_bar_get_search_mode(GtkSearchBar *bar);
DTK_PUBLIC void gtk_search_bar_set_search_mode(GtkSearchBar *bar, gboolean search_mode);
DTK_PUBLIC gboolean gtk_search_bar_get_show_close_button(GtkSearchBar *bar);
DTK_PUBLIC void gtk_search_bar_set_show_close_button(GtkSearchBar *bar, gboolean visible);
DTK_PUBLIC gboolean gtk_search_bar_handle_event(GtkSearchBar *bar, GdkEvent *event);
DTK_PUBLIC void gtk_search_bar_set_key_capture_widget(GtkSearchBar *bar, GtkWidget *widget);
DTK_PUBLIC GtkWidget *gtk_search_bar_get_key_capture_widget(GtkSearchBar *bar);

G_END_DECLS
#endif
