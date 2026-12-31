/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkApplicationWindow — GtkWindow associated with a GtkApplication. */
#ifndef __GTK_APPLICATION_WINDOW_H__
#define __GTK_APPLICATION_WINDOW_H__

#include <gtk/gtkwindow.h>
#include <gtk/gtkapplication.h>

/**
 * SECTION:gtkapplicationwindow
 * @title: Application Windows
 * @short_description: Window associated with an application
 *
 * Window associated with an application
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_APPLICATION_WINDOW:
 *
 * Gets the #GType of #GtkApplicationWindow.
 *
 * Since: 4.0
 */
#define GTK_TYPE_APPLICATION_WINDOW (gtk_application_window_get_type())
/**
 * gtk_application_window_get_type:
 *
 * Returns the #GType identifier for #GtkApplicationWindow.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_application_window_get_type(void);
/**
 * GtkApplicationWindow:
 *
 * A #GtkWindow associated with a #GtkApplication.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkApplicationWindow, gtk_application_window, GTK,
			 APPLICATION_WINDOW, GtkWindow)

/**
 * GtkApplicationWindowClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkApplicationWindow.
 *
 * Since: 4.0
 */
struct _GtkApplicationWindowClass {
	GtkWindowClass parent_class;

	gpointer padding[8];
};

/**
 * gtk_application_window_new:
 * @application: a #GtkApplication
 *
 * Creates a new #GtkApplicationWindow associated with @application.
 *
 * Returns: (transfer none) a new object
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_application_window_new(GtkApplication *application);
/**
 * gtk_application_window_set_show_menubar:
 * @window: a #GtkWindow
 * @show_menubar: whether to show the menubar
 *
 * Sets whether @window shows a menubar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_application_window_set_show_menubar(GtkApplicationWindow *window,
							gboolean show_menubar);
/**
 * gtk_application_window_get_show_menubar:
 * @window: a #GtkWindow
 *
 * Returns whether @window shows a menubar.
 *
 * Returns: %TRUE if the menubar is shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_application_window_get_show_menubar(GtkApplicationWindow *window);
/**
 * gtk_application_window_get_id:
 * @window: a #GtkWindow
 *
 * Returns the application-assigned ID of @window.
 *
 * Returns: the window ID
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_application_window_get_id(GtkApplicationWindow *window);

G_END_DECLS

#endif /* __GTK_APPLICATION_WINDOW_H__ */
