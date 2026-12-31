/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkApplication — GApplication subclass tracking GtkWindow toplevels. */
#ifndef __GTK_APPLICATION_H__
#define __GTK_APPLICATION_H__

#include <gio/gio.h>
#include <gtk/gtkwindow.h>

/**
 * SECTION:gtkapplication
 * @title: Applications
 * @short_description: Application object tracking windows
 *
 * Application object tracking windows
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_APPLICATION:
 *
 * Gets the #GType of #GtkApplication.
 *
 * Since: 4.0
 */
#define GTK_TYPE_APPLICATION (gtk_application_get_type())
/**
 * gtk_application_get_type:
 *
 * Returns the #GType identifier for #GtkApplication.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_application_get_type(void);
/**
 * GtkApplication:
 *
 * Application object tracking application windows.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkApplication, gtk_application, GTK, APPLICATION, GApplication)

/**
 * GtkApplicationClass:
 * @parent_class: parent class
 * @window_added: emitted when a window is added to the application
 * @window_removed: emitted when a window is removed from the application
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkApplication.
 *
 * Since: 4.0
 */
struct _GtkApplicationClass {
	GApplicationClass parent_class;

	void (*window_added)(GtkApplication *application, GtkWindow *window);
	void (*window_removed)(GtkApplication *application, GtkWindow *window);

	gpointer padding[8];
};

/**
 * gtk_application_new:
 * @application_id: (nullable) the application identifier, or %NULL
 * @flags: the flags
 *
 * Creates a new #GtkApplication.
 *
 * DTK implements local single-process application semantics only; there is no
 * D-Bus uniqueness.
 *
 * Returns: (transfer none) a new object
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkApplication *gtk_application_new(const char *application_id,
					       GApplicationFlags flags);
/**
 * gtk_application_add_window:
 * @application: a #GtkApplication
 * @window: a #GtkWindow
 *
 * Adds @window to @application.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_application_add_window(GtkApplication *application,
					   GtkWindow *window);
/**
 * gtk_application_remove_window:
 * @application: a #GtkApplication
 * @window: a #GtkWindow
 *
 * Removes @window from @application.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_application_remove_window(GtkApplication *application,
					      GtkWindow *window);
/**
 * gtk_application_get_windows:
 * @application: a #GtkApplication
 *
 * Returns the list of windows associated with @application.
 *
 * The list is owned by @application.
 *
 * Returns: (transfer none) the #GList of windows
 *
 * Since: 4.0
 */
DTK_PUBLIC GList *gtk_application_get_windows(GtkApplication *application);
/**
 * gtk_application_get_menubar:
 * @application: a #GtkApplication
 *
 * Returns the menubar stored on @application, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GMenuModel
 *
 * Since: 4.0
 */
DTK_PUBLIC GMenuModel *gtk_application_get_menubar(GtkApplication *application);
/**
 * gtk_application_set_menubar:
 * @application: a #GtkApplication
 * @menubar: (nullable) a #GMenuModel
 *
 * Stores @menubar on @application.
 *
 * DTK stores the pointer for compatibility; full #GMenuModel rendering is not
 * implemented.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_application_set_menubar(GtkApplication *application,
					    GMenuModel *menubar);
/**
 * gtk_application_get_window_by_id:
 * @application: a #GtkApplication
 * @id: the identifier
 *
 * Returns the application window with @id, or %NULL.
 *
 * IDs are assigned to #GtkApplicationWindow instances created for the
 * application.
 *
 * Returns: (transfer none) (nullable) the #GtkWindow
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWindow *gtk_application_get_window_by_id(GtkApplication *application,
						       guint id);
/**
 * gtk_application_get_active_window:
 * @application: a #GtkApplication
 *
 * Returns the active window of @application, or %NULL.
 *
 * Returns: (transfer none) (nullable) the active #GtkWindow
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWindow *gtk_application_get_active_window(GtkApplication *application);
/**
 * gtk_application_inhibit:
 * @application: a #GtkApplication
 * @window: (nullable) a #GtkWindow
 * @flags: the flags
 * @reason: (nullable) the reason string
 *
 * Inhibits session actions for @application.
 *
 * DTK does not implement inhibit portals and always returns 0.
 *
 * Returns: an inhibit cookie (always 0 in DTK)
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_application_inhibit(GtkApplication *application, GtkWindow *window,
					 guint flags, const char *reason);
/**
 * gtk_application_uninhibit:
 * @application: a #GtkApplication
 * @cookie: the uninhibit cookie returned by gtk_application_inhibit()
 *
 * Removes an inhibit cookie previously returned by gtk_application_inhibit().
 *
 * DTK treats this as a no-op.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_application_uninhibit(GtkApplication *application, guint cookie);
/**
 * gtk_application_list_action_descriptions:
 * @application: a #GtkApplication
 *
 * Returns a %NULL-terminated array of action descriptions.
 *
 * DTK returns an empty array as a compatibility stub.
 *
 * Returns: (transfer full) a newly allocated empty array
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_application_list_action_descriptions(GtkApplication *application);
/**
 * gtk_application_set_accels_for_action:
 * @application: a #GtkApplication
 * @detailed_action_name: the detailed action name
 * @accels: a %NULL-terminated array of accelerator strings, or %NULL
 *
 * Sets accelerators for a detailed action name.
 *
 * DTK stores no accelerator table; this function is a compatibility no-op.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_application_set_accels_for_action(GtkApplication *application,
						      const char *detailed_action_name,
						      const char *const *accels);
/**
 * gtk_application_get_accels_for_action:
 * @application: a #GtkApplication
 * @detailed_action_name: the detailed action name
 *
 * Returns the accelerators registered for @detailed_action_name.
 *
 * DTK returns an empty %NULL-terminated array.
 *
 * Returns: (transfer full) a newly allocated empty array
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_application_get_accels_for_action(GtkApplication *application,
							 const char *detailed_action_name);
/**
 * gtk_application_get_actions_for_accel:
 * @application: a #GtkApplication
 * @accel: the accelerator string
 *
 * Returns action names associated with @accel.
 *
 * DTK returns an empty %NULL-terminated array.
 *
 * Returns: (transfer full) a newly allocated empty array
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_application_get_actions_for_accel(GtkApplication *application,
							 const char *accel);

G_END_DECLS

#endif /* __GTK_APPLICATION_H__ */
