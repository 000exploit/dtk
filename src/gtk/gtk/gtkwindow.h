/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWindow toplevel widget. */
#ifndef __GTK_WINDOW_H__
#define __GTK_WINDOW_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtknative.h>
#include <gtk/gtkroot.h>

/**
 * SECTION:gtkwindow
 * @title: Windows
 * @short_description: Toplevel window widget
 *
 * Toplevel window widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_WINDOW:
 *
 * Gets the #GType of #GtkWindow.
 *
 * Since: 4.0
 */
#define GTK_TYPE_WINDOW (gtk_window_get_type())
/**
 * gtk_window_get_type:
 *
 * Returns the #GType identifier for #GtkWindow.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_window_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkWindow, gtk_window, GTK, WINDOW, GtkWidget)

/**
 * GtkWindowClass:
 * @parent_class: parent class
 * @activate_focus: activates the focused widget
 * @activate_default: activates the default widget
 * @keys_changed: called when the accelerator set changes
 * @enable_debugging: toggles debugging support
 * @close_request: default handler for the ::close-request signal
 * @force_close: handler for the ::force-close signal
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkWindow.
 *
 * Since: 4.0
 */
struct _GtkWindowClass {
	GtkWidgetClass parent_class;

	void (*activate_focus)(GtkWindow *window);
	void (*activate_default)(GtkWindow *window);
	void (*keys_changed)(GtkWindow *window);
	gboolean (*enable_debugging)(GtkWindow *window, gboolean enable);
	gboolean (*close_request)(GtkWindow *window);
	void (*force_close)(GtkWindow *window);

	gpointer padding[7];
};

/**
 * gtk_window_new:
 *
 * Creates a new #GtkWindow.
 *
 * The returned window has a normal reference count of 1 (it is not floating)
 * and starts hidden.
 *
 * Returns: (transfer none) a new #GtkWindow
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_window_new(void);
/**
 * gtk_window_set_title:
 * @window: a #GtkWindow
 * @title: (nullable) the title
 *
 * Sets the title of @window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_title(GtkWindow *window, const char *title);
DTK_PUBLIC void gtk_window_set_default_icon_name(const char *name);
/**
 * gtk_window_get_title:
 * @window: a #GtkWindow
 *
 * Returns the title of @window.
 *
 * Returns: (transfer none) (nullable) the title
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_window_get_title(GtkWindow *window);
/**
 * gtk_window_set_icon_name:
 * @window: a #GtkWindow
 * @name: (nullable) the icon name
 *
 * Sets the icon name of @window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_icon_name(GtkWindow *window, const char *name);
/**
 * gtk_window_get_icon_name:
 * @window: a #GtkWindow
 *
 * Returns the icon name of @window.
 *
 * Returns: (transfer none) (nullable) the icon name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_window_get_icon_name(GtkWindow *window);
/**
 * gtk_window_set_default_size:
 * @window: a #GtkWindow
 * @width: the width
 * @height: the height
 *
 * Sets the default size of @window.
 *
 * Passing 0 or a negative value leaves the corresponding dimension unset
 * (automatic sizing).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_default_size(GtkWindow *window, int width, int height);
/**
 * gtk_window_get_default_size:
 * @window: a #GtkWindow
 * @width: (nullable) (out) the width
 * @height: (nullable) (out) the height
 *
 * Retrieves the default size of @window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_get_default_size(GtkWindow *window, int *width, int *height);
/**
 * gtk_window_set_child:
 * @window: a #GtkWindow
 * @child: (nullable) the child node or widget
 *
 * Sets the child widget of @window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_child(GtkWindow *window, GtkWidget *child);
/**
 * gtk_window_get_child:
 * @window: a #GtkWindow
 *
 * Returns the child widget of @window, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_window_get_child(GtkWindow *window);
/**
 * gtk_window_set_application:
 * @window: a #GtkWindow
 * @application: (nullable) a #GtkApplication
 *
 * Associates @window with @application.
 *
 * The pointer is stored for compatibility; full application integration is
 * limited.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_application(GtkWindow *window, GtkApplication *application);
/**
 * gtk_window_get_application:
 * @window: a #GtkWindow
 *
 * Returns the #GtkApplication associated with @window, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GtkApplication
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkApplication *gtk_window_get_application(GtkWindow *window);
/**
 * gtk_window_present:
 * @window: a #GtkWindow
 *
 * Presents @window to the user.
 *
 * Realizes the GDK surface, GSK renderer and frame clock, maps the widget
 * tree, presents the toplevel and schedules a frame.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_present(GtkWindow *window);
/**
 * gtk_window_present_with_time:
 * @window: a #GtkWindow
 * @timestamp: the event timestamp
 *
 * Presents @window in response to a user interaction.
 *
 * The timestamp is ignored and the call forwards to gtk_window_present().
 *
 * Since: 4.0
 * Deprecated: 4.14
 */
DTK_PUBLIC void gtk_window_present_with_time(GtkWindow *window, guint32 timestamp)
	G_GNUC_DEPRECATED;
/**
 * gtk_window_destroy:
 * @window: a #GtkWindow
 *
 * Destroys @window.
 *
 * Like GTK 4 this consumes the reference returned by gtk_window_new(); take an
 * extra reference first if you need to keep the window alive.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_destroy(GtkWindow *window);
/**
 * gtk_window_close:
 * @window: a #GtkWindow
 *
 * Requests closing @window.
 *
 * When a close-request handler is connected it is given responsibility for
 * closing; otherwise the window is destroyed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_close(GtkWindow *window);
/**
 * gtk_window_set_hide_on_close:
 * @window: a #GtkWindow
 * @hide_on_close: whether closing hides the window
 *
 * Sets whether closing @window hides it instead of destroying it.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_hide_on_close(GtkWindow *window, gboolean hide_on_close);
/**
 * gtk_window_get_hide_on_close:
 * @window: a #GtkWindow
 *
 * Returns whether closing @window hides it.
 *
 * Returns: %TRUE if closing hides the window
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_window_get_hide_on_close(GtkWindow *window);
/**
 * gtk_window_set_resizable:
 * @window: a #GtkWindow
 * @resizable: whether the surface is resizable
 *
 * Sets whether @window is resizable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_resizable(GtkWindow *window, gboolean resizable);
/**
 * gtk_window_get_resizable:
 * @window: a #GtkWindow
 *
 * Returns whether @window is resizable.
 *
 * Returns: %TRUE if @window is resizable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_window_get_resizable(GtkWindow *window);
DTK_PUBLIC void gtk_window_set_deletable(GtkWindow *window, gboolean setting);
DTK_PUBLIC gboolean gtk_window_get_deletable(GtkWindow *window);
/**
 * gtk_window_set_decorated:
 * @window: a #GtkWindow
 * @setting: whether to enable the setting
 *
 * Sets whether @window is decorated.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_decorated(GtkWindow *window, gboolean setting);
/**
 * gtk_window_get_decorated:
 * @window: a #GtkWindow
 *
 * Returns whether @window is decorated.
 *
 * Returns: %TRUE if @window is decorated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_window_get_decorated(GtkWindow *window);
/**
 * gtk_window_set_modal:
 * @window: a #GtkWindow
 * @modal: whether the surface is modal
 *
 * Sets whether @window is modal.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_modal(GtkWindow *window, gboolean modal);
/**
 * gtk_window_get_modal:
 * @window: a #GtkWindow
 *
 * Returns whether @window is modal.
 *
 * Returns: %TRUE if @window is modal
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_window_get_modal(GtkWindow *window);
/**
 * gtk_window_get_focus:
 * @window: a #GtkWindow
 *
 * Returns the focused widget of @window, or %NULL.
 *
 * Returns: (transfer none) (nullable) the focused #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_window_get_focus(GtkWindow *window);
/**
 * gtk_window_set_focus:
 * @window: a #GtkWindow
 * @focus: (nullable) a #GtkWidget, or %NULL
 *
 * Sets the focused widget of @window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_set_focus(GtkWindow *window, GtkWidget *focus);
/**
 * gtk_window_get_surface:
 * @window: a #GtkWindow
 *
 * Returns the #GdkSurface of @window, or %NULL.
 *
 * This is a DTK extension; upstream GTK uses gtk_native_get_surface().
 *
 * Returns: (transfer none) (nullable) the #GdkSurface
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkSurface *gtk_window_get_surface(GtkWindow *window);
/**
 * gtk_window_maximize:
 * @window: a #GtkWindow
 *
 * Asks to maximize @window. The window state changes immediately on
 * backends without a compositor; on Wayland the request is forwarded through
 * xdg_toplevel.set_maximized and the resulting state follows configure events.
 * Client-side decoration shadow margins are dropped while maximized.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_window_maximize(GtkWindow *window);
/**
 * gtk_window_unmaximize:
 * @window: a #GtkWindow
 *
 * Asks to unmaximize @window and restore client-side shadow margins.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_window_unmaximize(GtkWindow *window);
/**
 * gtk_window_is_maximized:
 * @window: a #GtkWindow
 *
 * Returns whether @window is maximized.
 *
 * Returns: %TRUE if maximized
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_window_is_maximized(GtkWindow *window);
/**
 * gtk_window_fullscreen:
 * @window: a #GtkWindow
 *
 * Asks to make @window fullscreen. Fullscreen windows are content-only with
 * no shadow margins or rounded corners.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_window_fullscreen(GtkWindow *window);
/**
 * gtk_window_unfullscreen:
 * @window: a #GtkWindow
 *
 * Asks to leave fullscreen mode.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_window_unfullscreen(GtkWindow *window);
/**
 * gtk_window_is_fullscreen:
 * @window: a #GtkWindow
 *
 * Returns whether @window is fullscreen.
 *
 * Returns: %TRUE if fullscreen
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_window_is_fullscreen(GtkWindow *window);
/**
 * gtk_window_is_active:
 * @window: a #GtkWindow
 *
 * Returns whether @window is the active (focused) toplevel window.
 *
 * Returns: %TRUE if active
 */
DTK_PUBLIC gboolean gtk_window_is_active(GtkWindow *window);
/**
 * dtk_window_screenshot_texture:
 * @window: a #GtkWindow
 * @error: (out) (nullable): return location for a #GError
 *
 * Renders the current window contents (including decorations, overlays and
 * popovers) into an offscreen #GdkTexture using the window's GSK renderer.
 * Works independent of the GDK backend (headless, Wayland or DRM) and does
 * not use X11 or backend framebuffer readback.
 *
 * This is a DTK extension.
 *
 * Returns: (transfer full) (nullable): a new #GdkTexture, or %NULL with
 *   @error set
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkTexture *dtk_window_screenshot_texture(GtkWindow *window, GError **error);
/**
 * dtk_window_screenshot:
 * @window: a #GtkWindow
 * @path: filesystem path for the PNG image
 * @error: (out) (nullable): return location for a #GError
 *
 * Captures the window contents and writes them to @path as a PNG image.
 *
 * This is a DTK extension.
 *
 * Returns: %TRUE on success, %FALSE with @error set on failure
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean dtk_window_screenshot(GtkWindow *window, const char *path,
					  GError **error);

DTK_PUBLIC void gtk_window_set_titlebar(GtkWindow *window, GtkWidget *titlebar);
DTK_PUBLIC GtkWidget *gtk_window_get_titlebar(GtkWindow *window);
DTK_PUBLIC void gtk_window_set_transient_for(GtkWindow *window, GtkWindow *parent);
DTK_PUBLIC GtkWindow *gtk_window_get_transient_for(GtkWindow *window);
DTK_PUBLIC void gtk_window_set_destroy_with_parent(GtkWindow *window, gboolean setting);
DTK_PUBLIC gboolean gtk_window_get_destroy_with_parent(GtkWindow *window);
DTK_PUBLIC void gtk_window_set_default_widget(GtkWindow *window, GtkWidget *default_widget);
DTK_PUBLIC GtkWidget *gtk_window_get_default_widget(GtkWindow *window);
DTK_PUBLIC void gtk_window_set_focus_visible(GtkWindow *window, gboolean setting);
DTK_PUBLIC gboolean gtk_window_get_focus_visible(GtkWindow *window);
DTK_PUBLIC GListModel *gtk_window_get_toplevels(void);
DTK_PUBLIC gboolean gtk_accelerator_parse(const char *accelerator, guint *accelerator_key,
					   GdkModifierType *accelerator_mods);
DTK_PUBLIC char *gtk_accelerator_get_label(guint accelerator_key, GdkModifierType accelerator_mods);
DTK_PUBLIC char *gtk_accelerator_get_accessible_label(guint accelerator_key,
						      GdkModifierType accelerator_mods);
G_END_DECLS

#endif /* __GTK_WINDOW_H__ */
