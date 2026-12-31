/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK internal keyboard/focus dispatch helpers.
 *
 * GtkWindow calls dtk_keyboard_handle_key() for GDK_KEY_PRESS/RELEASE events.
 * Widgets register a per-widget key handler with dtk_widget_set_key_handler();
 * the dispatcher invokes the focused widget's handler first and then bubbles
 * unhandled keys up the parent chain, before falling back to Tab focus
 * traversal and Enter/Space activation of buttons.
 */
#ifndef DTK_GTK_KEYBOARD_PRIVATE_H
#define DTK_GTK_KEYBOARD_PRIVATE_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Upstream-compatible subset of gdkkeysyms.h used by DTK widgets/tests. */
#ifndef GDK_KEY_space
#define GDK_KEY_space 0x020
#endif
#ifndef GDK_KEY_Home
#define GDK_KEY_Home 0xff50
#endif
#ifndef GDK_KEY_Left
#define GDK_KEY_Left 0xff51
#endif
#ifndef GDK_KEY_Up
#define GDK_KEY_Up 0xff52
#endif
#ifndef GDK_KEY_Right
#define GDK_KEY_Right 0xff53
#endif
#ifndef GDK_KEY_Down
#define GDK_KEY_Down 0xff54
#endif
#ifndef GDK_KEY_Page_Up
#define GDK_KEY_Page_Up 0xff55
#endif
#ifndef GDK_KEY_Page_Down
#define GDK_KEY_Page_Down 0xff56
#endif
#ifndef GDK_KEY_End
#define GDK_KEY_End 0xff57
#endif
#ifndef GDK_KEY_BackSpace
#define GDK_KEY_BackSpace 0xff08
#endif
#ifndef GDK_KEY_Tab
#define GDK_KEY_Tab 0xff09
#endif
#ifndef GDK_KEY_Return
#define GDK_KEY_Return 0xff0d
#endif
#ifndef GDK_KEY_Escape
#define GDK_KEY_Escape 0xff1b
#endif
#ifndef GDK_KEY_Delete
#define GDK_KEY_Delete 0xffff
#endif
#ifndef GDK_KEY_KP_Enter
#define GDK_KEY_KP_Enter 0xff8d
#endif
#ifndef GDK_KEY_ISO_Left_Tab
#define GDK_KEY_ISO_Left_Tab 0xfe20
#endif
#ifndef GDK_KEY_Back
#define GDK_KEY_Back 0xff1a
#endif
#ifndef GDK_KEY_Forward
#define GDK_KEY_Forward 0xff1b
#endif
#ifndef GDK_KEY_KP_Left
#define GDK_KEY_KP_Left 0xff96
#endif
#ifndef GDK_KEY_KP_Right
#define GDK_KEY_KP_Right 0xff98
#endif
#ifndef GDK_KEY_KP_Up
#define GDK_KEY_KP_Up 0xff97
#endif
#ifndef GDK_KEY_KP_Down
#define GDK_KEY_KP_Down 0xff99
#endif
#ifndef GDK_KEY_KP_Page_Up
#define GDK_KEY_KP_Page_Up 0xff9a
#endif
#ifndef GDK_KEY_KP_Page_Down
#define GDK_KEY_KP_Page_Down 0xff9b
#endif
#ifndef GDK_KEY_KP_Home
#define GDK_KEY_KP_Home 0xff95
#endif
#ifndef GDK_KEY_KP_End
#define GDK_KEY_KP_End 0xff9c
#endif

/**
 * DtkWidgetKeyHandler:
 * @widget: the widget whose handler was invoked
 * @event: the key event
 * @data: user data passed to dtk_widget_set_key_handler()
 *
 * Returns: %TRUE if the key event was consumed.
 */
typedef gboolean (*DtkWidgetKeyHandler)(GtkWidget *widget, GdkEvent *event, gpointer data);

/* Accel/trigger parsing shared by GtkShortcutController and application
 * accelerators. */
G_GNUC_INTERNAL gboolean dtk_accel_parse(const char *accel, guint *keyval,
					 GdkModifierType *mods);
G_GNUC_INTERNAL char *dtk_accel_format_label(const char *accel);
G_GNUC_INTERNAL gboolean dtk_key_event_matches_accel(GdkEvent *event, guint keyval,
						     GdkModifierType mods);
G_GNUC_INTERNAL const char *dtk_application_lookup_accel(GtkApplication *application,
							 GdkEvent *event);

G_GNUC_INTERNAL gboolean dtk_keyboard_handle_key(GtkWindow *window, GdkEvent *event);
DTK_PUBLIC void dtk_widget_set_key_handler(GtkWidget *widget,
					   DtkWidgetKeyHandler handler, gpointer data);
G_GNUC_INTERNAL gboolean dtk_widget_handle_key(GtkWidget *widget, GdkEvent *event);
/* Collect visible label/editable text in a widget subtree (for typeahead). */
G_GNUC_INTERNAL char *dtk_widget_collect_text(GtkWidget *widget);

G_END_DECLS

#endif /* DTK_GTK_KEYBOARD_PRIVATE_H */
