/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkShortcutManager interface. */
#ifndef __GTK_SHORTCUT_MANAGER_H__
#define __GTK_SHORTCUT_MANAGER_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkshortcut.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
typedef struct _GtkShortcutManager GtkShortcutManager;
typedef struct _GtkShortcutManagerInterface GtkShortcutManagerInterface;
#define GTK_TYPE_SHORTCUT_MANAGER (gtk_shortcut_manager_get_type())
DTK_PUBLIC GType gtk_shortcut_manager_get_type(void);
struct _GtkShortcutManagerInterface {
	GTypeInterface g_iface;
	void (*add_controller)(GtkShortcutManager *self, GtkShortcutController *controller);
	void (*remove_controller)(GtkShortcutManager *self, GtkShortcutController *controller);
};
G_END_DECLS

#endif /* __GTK_SHORTCUT_MANAGER_H__ */
