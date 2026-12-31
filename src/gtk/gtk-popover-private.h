/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal hooks shared between GtkPopover, GtkWindow and GtkPopoverMenu. */
#ifndef DTK_GTK_POPOVER_PRIVATE_H
#define DTK_GTK_POPOVER_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

void dtk_popover_widget_unparented(GtkPopover *popover);
void dtk_popover_layout(GtkPopover *popover, GtkWindow *window);
void dtk_popover_snapshot(GtkPopover *popover, GtkSnapshot *snapshot);
gboolean dtk_popover_get_root_bounds(GtkPopover *popover, GdkRectangle *out);
gboolean dtk_popover_is_autohide(GtkPopover *popover);
gboolean dtk_popover_is_popped(GtkPopover *popover);
gboolean dtk_popover_handle_key(GtkPopover *popover, GdkEvent *event);
gboolean dtk_popover_cycle_focus(GtkPopover *popover, gboolean backward);
gboolean dtk_popover_move_focus(GtkPopover *popover, int delta);
void dtk_popover_parent_context_changed(GtkWidget *widget);

G_END_DECLS

#endif /* DTK_GTK_POPOVER_PRIVATE_H */
