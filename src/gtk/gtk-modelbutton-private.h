/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal GtkModelButton widget used by GtkPopoverMenu (not public API). */
#ifndef DTK_GTK_MODELBUTTON_PRIVATE_H
#define DTK_GTK_MODELBUTTON_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

GType gtk_model_button_get_type(void);
GtkWidget *dtk_model_button_new(void);
void dtk_model_button_set_submenu(GtkWidget *button, GtkWidget *submenu);
void dtk_model_button_set_menu_name(GtkWidget *button, const char *name);
gboolean dtk_model_button_action_present(GtkWidget *button);
gboolean dtk_model_button_action_enabled(GtkWidget *button);
void dtk_model_button_set_hidden_when(GtkWidget *button, const char *hidden_when);
void dtk_model_button_refresh_hidden_when(GtkWidget *widget);
char *dtk_model_button_get_accel(GtkWidget *button, char **text);

G_END_DECLS

#endif /* DTK_GTK_MODELBUTTON_PRIVATE_H */
