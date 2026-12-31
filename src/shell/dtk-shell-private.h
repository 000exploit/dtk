/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal hooks shared by DtkShell, DtkShellWindow and gtk-widgets. */
#ifndef DTK_SHELL_PRIVATE_H
#define DTK_SHELL_PRIVATE_H

#include <dtk-shell/dtk-shell.h>
#include "gtk-private.h"

G_BEGIN_DECLS

/* Shell internal operations used by DtkShellWindow and input capture. */
void dtk_shell_internal_activate_window(DtkShell *self, DtkShellWindow *window, gboolean raise);
gboolean dtk_shell_internal_is_active_window(DtkShell *self, DtkShellWindow *window);
void dtk_shell_internal_window_unparented(DtkShell *self, DtkShellWindow *window);
void dtk_shell_internal_window_geometry_changed(DtkShell *self, DtkShellWindow *window);
void dtk_shell_internal_window_modal_changed(DtkShell *self, DtkShellWindow *window);
void dtk_shell_internal_window_visibility_changed(DtkShell *self, DtkShellWindow *window);
void dtk_shell_internal_window_close_requested(DtkShell *self, DtkShellWindow *window);
void dtk_shell_internal_window_disposing(DtkShell *self, DtkShellWindow *window);
GtkRoot *dtk_shell_internal_get_root(DtkShell *self);
DtkShellWindow *dtk_shell_internal_get_modal_window(DtkShell *self);

/* Shell window internal operations used by DtkShell and input capture. */
DtkShell *dtk_shell_window_internal_get_shell(DtkShellWindow *window);
void dtk_shell_window_internal_set_shell(DtkShellWindow *window, DtkShell *shell);
void dtk_shell_window_internal_set_active_flag(DtkShellWindow *window, gboolean active);
void dtk_shell_window_internal_save_focus(DtkShellWindow *window);
void dtk_shell_window_internal_restore_focus(DtkShellWindow *window);
void dtk_shell_window_internal_focus_default(DtkShellWindow *window);
gboolean dtk_shell_window_internal_is_modal(DtkShellWindow *window);
gboolean dtk_shell_window_internal_is_fullscreen(DtkShellWindow *window);
gboolean dtk_shell_window_internal_is_visible(DtkShellWindow *window);
void dtk_shell_window_internal_get_geometry(DtkShellWindow *window, int *x, int *y, int *width,
					    int *height);
gboolean dtk_shell_window_internal_emit_close_request(DtkShellWindow *window);
void dtk_shell_window_internal_emit_closed(DtkShellWindow *window);
void dtk_shell_window_internal_focus_to_window(DtkShellWindow *window);

/* Hook called from gtk_widget_unparent(). */
void dtk_shell_widget_unparented(GtkWidget *widget, GtkWidget *parent);

G_END_DECLS

#endif /* DTK_SHELL_PRIVATE_H */
