/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkShortcut / GtkShortcutTrigger / GtkShortcutAction / GtkShortcutController subset. */
#ifndef __GTK_SHORTCUT_H__
#define __GTK_SHORTCUT_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkeventcontroller.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkShortcutScope:
 * @GTK_SHORTCUT_SCOPE_LOCAL: local scope
 * @GTK_SHORTCUT_SCOPE_MANAGED: managed scope
 * @GTK_SHORTCUT_SCOPE_GLOBAL: global scope
 *
 * Scope of a #GtkShortcutController.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SHORTCUT_SCOPE_LOCAL,
	GTK_SHORTCUT_SCOPE_MANAGED,
	GTK_SHORTCUT_SCOPE_GLOBAL
} GtkShortcutScope;

DTK_PUBLIC GType gtk_shortcut_scope_get_type(void);
#define GTK_TYPE_SHORTCUT_TRIGGER (gtk_shortcut_trigger_get_type())
DTK_PUBLIC GType gtk_shortcut_trigger_get_type(void);
G_DECLARE_FINAL_TYPE(GtkShortcutTrigger, gtk_shortcut_trigger, GTK, SHORTCUT_TRIGGER, GObject)
DTK_PUBLIC GtkShortcutTrigger *gtk_keyval_trigger_new(guint keyval, GdkModifierType modifiers);
DTK_PUBLIC GtkShortcutTrigger *gtk_alternative_trigger_new(GtkShortcutTrigger *first,
							   GtkShortcutTrigger *second);
DTK_PUBLIC GtkShortcutTrigger *gtk_shortcut_trigger_parse_string(const char *str);
DTK_PUBLIC char *gtk_shortcut_trigger_to_string(GtkShortcutTrigger *self);
DTK_PUBLIC char *gtk_shortcut_trigger_to_label(GtkShortcutTrigger *self, GdkDisplay *display);

#define GTK_TYPE_SHORTCUT_ACTION (gtk_shortcut_action_get_type())
DTK_PUBLIC GType gtk_shortcut_action_get_type(void);
G_DECLARE_FINAL_TYPE(GtkShortcutAction, gtk_shortcut_action, GTK, SHORTCUT_ACTION, GObject)
DTK_PUBLIC GtkShortcutAction *gtk_callback_action_new(GtkShortcutFunc callback,
							gpointer data, GDestroyNotify destroy);
DTK_PUBLIC GtkShortcutAction *gtk_signal_action_new(const char *signal_name);
DTK_PUBLIC GtkShortcutAction *gtk_shortcut_action_parse_string(const char *str);
DTK_PUBLIC char *gtk_shortcut_action_to_string(GtkShortcutAction *self);

#define GTK_TYPE_SHORTCUT (gtk_shortcut_get_type())
DTK_PUBLIC GType gtk_shortcut_get_type(void);
G_DECLARE_FINAL_TYPE(GtkShortcut, gtk_shortcut, GTK, SHORTCUT, GObject)
DTK_PUBLIC GtkShortcut *gtk_shortcut_new(GtkShortcutTrigger *trigger, GtkShortcutAction *action);
DTK_PUBLIC GtkShortcut *gtk_shortcut_new_with_arguments(GtkShortcutTrigger *trigger,
							 GtkShortcutAction *action,
							 const char *format_string, ...);
DTK_PUBLIC GtkShortcutTrigger *gtk_shortcut_get_trigger(GtkShortcut *self);
DTK_PUBLIC void gtk_shortcut_set_trigger(GtkShortcut *self, GtkShortcutTrigger *trigger);
DTK_PUBLIC GtkShortcutAction *gtk_shortcut_get_action(GtkShortcut *self);
DTK_PUBLIC void gtk_shortcut_set_action(GtkShortcut *self, GtkShortcutAction *action);
DTK_PUBLIC GVariant *gtk_shortcut_get_arguments(GtkShortcut *self);
DTK_PUBLIC void gtk_shortcut_set_arguments(GtkShortcut *self, GVariant *args);

#define GTK_TYPE_SHORTCUT_CONTROLLER (gtk_shortcut_controller_get_type())
DTK_PUBLIC GType gtk_shortcut_controller_get_type(void);
G_DECLARE_FINAL_TYPE(GtkShortcutController, gtk_shortcut_controller, GTK,
		     SHORTCUT_CONTROLLER, GtkEventController)
DTK_PUBLIC GtkEventController *gtk_shortcut_controller_new(void);
DTK_PUBLIC void gtk_shortcut_controller_add_shortcut(GtkShortcutController *self,
						     GtkShortcut *shortcut);
DTK_PUBLIC void gtk_shortcut_controller_remove_shortcut(GtkShortcutController *self,
							GtkShortcut *shortcut);
DTK_PUBLIC GtkShortcutScope gtk_shortcut_controller_get_scope(GtkShortcutController *self);
DTK_PUBLIC void gtk_shortcut_controller_set_scope(GtkShortcutController *self,
						  GtkShortcutScope scope);

G_END_DECLS

#endif /* __GTK_SHORTCUT_H__ */
