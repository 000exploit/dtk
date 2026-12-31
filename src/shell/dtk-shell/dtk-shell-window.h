/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Shell window widget: a window-like surface hosted inside a DtkShell.
 * This is a DTK extension (namespace DtkShell/dtk_shell_*), not part of
 * upstream GTK or libadwaita.
 */
#ifndef __DTK_SHELL_WINDOW_H__
#define __DTK_SHELL_WINDOW_H__

#include <gtk/gtkwidget.h>

typedef struct _DtkShell DtkShell;

/**
 * SECTION:dtk-shell-window
 * @title: DtkShellWindow
 * @short_description: Window-like surface hosted inside a #DtkShell
 *
 * A #DtkShellWindow is a GtkWidget that behaves like an application window
 * inside a #DtkShell: it has a content tree, optional header/decoration,
 * explicit position and size, stacking, activation, focus and optional
 * in-shell dragging/resizing. It is rendered within the shell's single
 * surface (and can therefore be used for recovery UIs or desktop-like tests
 * on headless, Wayland and DRM backends).
 *
 * Since: 1.0
 */

G_BEGIN_DECLS

/**
 * DTK_TYPE_SHELL_WINDOW:
 *
 * Gets the #GType of #DtkShellWindow.
 *
 * Since: 1.0
 */
#define DTK_TYPE_SHELL_WINDOW (dtk_shell_window_get_type())
/**
 * DTK_SHELL_WINDOW_TYPE:
 *
 * Alias for %DTK_TYPE_SHELL_WINDOW.
 *
 * Since: 1.0
 */
#define DTK_SHELL_WINDOW_TYPE DTK_TYPE_SHELL_WINDOW
/**
 * dtk_shell_window_get_type:
 *
 * Returns the #GType identifier for #DtkShellWindow.
 *
 * Returns: the #GType of #DtkShellWindow
 *
 * Since: 1.0
 */
DTK_PUBLIC GType dtk_shell_window_get_type(void);
/**
 * DtkShellWindow:
 *
 * A window-like surface widget hosted inside a #DtkShell.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(DtkShellWindow, dtk_shell_window, DTK, SHELL_WINDOW, GtkWidget)

/**
 * DtkShellWindowDecoration:
 * @DTK_SHELL_WINDOW_DECORATION_NONE: no header; the content fills the window
 * @DTK_SHELL_WINDOW_DECORATION_SIMPLE: built-in header with title and close button
 * @DTK_SHELL_WINDOW_DECORATION_CUSTOM: built-in header hosting a custom title widget
 *
 * Decoration/header mode for a #DtkShellWindow.
 *
 * Since: 1.0
 */
typedef enum {
	DTK_SHELL_WINDOW_DECORATION_NONE,
	DTK_SHELL_WINDOW_DECORATION_SIMPLE,
	DTK_SHELL_WINDOW_DECORATION_CUSTOM
} DtkShellWindowDecoration;

/**
 * DtkShellWindowClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #DtkShellWindow. Subclasses may override widget
 * vfuncs; the class is derivable for application-side shells built on DTK.
 *
 * Since: 1.0
 */
struct _DtkShellWindowClass {
	GtkWidgetClass parent_class;

	gpointer padding[8];
};

/**
 * dtk_shell_window_new:
 *
 * Creates a new #DtkShellWindow. The widget is initially floating and has a
 * default size of 320x200 logical pixels at position (0, 0).
 *
 * Returns: (transfer full): the new #DtkShellWindow as a #GtkWidget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_window_new(void);
/**
 * dtk_shell_window_set_content:
 * @self: a #DtkShellWindow
 * @content: (nullable): the content widget, or %NULL
 *
 * Sets the content widget shown inside @self. The content is clipped to the
 * window body and is laid out below the header when decoration is enabled.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_content(DtkShellWindow *self, GtkWidget *content);
/**
 * dtk_shell_window_get_content:
 * @self: a #DtkShellWindow
 *
 * Returns the content widget of @self.
 *
 * Returns: (transfer none) (nullable): the content widget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_window_get_content(DtkShellWindow *self);
/**
 * dtk_shell_window_set_child:
 * @self: a #DtkShellWindow
 * @child: (nullable): the content widget, or %NULL
 *
 * Alias for dtk_shell_window_set_content().
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_child(DtkShellWindow *self, GtkWidget *child);
/**
 * dtk_shell_window_get_child:
 * @self: a #DtkShellWindow
 *
 * Alias for dtk_shell_window_get_content().
 *
 * Returns: (transfer none) (nullable): the content widget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_window_get_child(DtkShellWindow *self);
/**
 * dtk_shell_window_set_title:
 * @self: a #DtkShellWindow
 * @title: (nullable): the window title
 *
 * Sets the title displayed in the built-in header.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_title(DtkShellWindow *self, const char *title);
/**
 * dtk_shell_window_get_title:
 * @self: a #DtkShellWindow
 *
 * Returns the title of @self.
 *
 * Returns: (nullable): the title
 *
 * Since: 1.0
 */
DTK_PUBLIC const char *dtk_shell_window_get_title(DtkShellWindow *self);
/**
 * dtk_shell_window_set_position:
 * @self: a #DtkShellWindow
 * @x: horizontal position inside the shell
 * @y: vertical position inside the shell
 *
 * Sets the position of @self inside its shell.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_position(DtkShellWindow *self, int x, int y);
/**
 * dtk_shell_window_get_position:
 * @self: a #DtkShellWindow
 * @x: (out) (nullable): return location for the x coordinate
 * @y: (out) (nullable): return location for the y coordinate
 *
 * Returns the position of @self inside its shell.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_get_position(DtkShellWindow *self, int *x, int *y);
/**
 * dtk_shell_window_set_size:
 * @self: a #DtkShellWindow
 * @width: window width
 * @height: window height
 *
 * Sets the explicit size of @self.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_size(DtkShellWindow *self, int width, int height);
/**
 * dtk_shell_window_get_size:
 * @self: a #DtkShellWindow
 * @width: (out) (nullable): return location for the width
 * @height: (out) (nullable): return location for the height
 *
 * Returns the current explicit size of @self.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_get_size(DtkShellWindow *self, int *width, int *height);
/**
 * dtk_shell_window_set_geometry:
 * @self: a #DtkShellWindow
 * @x: horizontal position
 * @y: vertical position
 * @width: width
 * @height: height
 *
 * Convenience setter for position and size.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_geometry(DtkShellWindow *self, int x, int y, int width,
					      int height);
/**
 * dtk_shell_window_get_active:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self is the active window of its shell.
 *
 * Returns: %TRUE if @self is active
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_active(DtkShellWindow *self);
/**
 * dtk_shell_window_get_focused:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self is active and currently owns keyboard focus.
 *
 * Returns: %TRUE if @self is focused
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_focused(DtkShellWindow *self);
/**
 * dtk_shell_window_set_active:
 * @self: a #DtkShellWindow
 * @active: whether to activate @self
 *
 * Sets whether @self is active. Setting %TRUE activates @self in its shell;
 * setting %FALSE deactivates it if it was active.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_active(DtkShellWindow *self, gboolean active);
/**
 * dtk_shell_window_set_modal:
 * @self: a #DtkShellWindow
 * @modal: whether @self is modal
 *
 * Marks @self as modal. A modal window blocks pointer input to lower
 * windows/layers and traps keyboard focus inside its content.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_modal(DtkShellWindow *self, gboolean modal);
/**
 * dtk_shell_window_get_modal:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self is modal.
 *
 * Returns: %TRUE if @self is modal
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_modal(DtkShellWindow *self);
/**
 * dtk_shell_window_set_resizable:
 * @self: a #DtkShellWindow
 * @resizable: whether edge/corner resizing is enabled
 *
 * Enables or disables interactive resizing of @self.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_resizable(DtkShellWindow *self, gboolean resizable);
/**
 * dtk_shell_window_get_resizable:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self is resizable.
 *
 * Returns: %TRUE if @self is resizable
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_resizable(DtkShellWindow *self);
/**
 * dtk_shell_window_set_movable:
 * @self: a #DtkShellWindow
 * @movable: whether dragging is enabled
 *
 * Enables or disables interactive dragging of @self.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_movable(DtkShellWindow *self, gboolean movable);
/**
 * dtk_shell_window_get_movable:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self is movable.
 *
 * Returns: %TRUE if @self is movable
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_movable(DtkShellWindow *self);
/**
 * dtk_shell_window_set_fullscreen:
 * @self: a #DtkShellWindow
 * @fullscreen: whether @self fills the whole shell area
 *
 * Sets fullscreen mode: @self ignores its position/size and fills the shell.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_fullscreen(DtkShellWindow *self, gboolean fullscreen);
/**
 * dtk_shell_window_get_fullscreen:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self is in fullscreen mode.
 *
 * Returns: %TRUE if @self fills the shell
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_fullscreen(DtkShellWindow *self);
/**
 * dtk_shell_window_set_decoration:
 * @self: a #DtkShellWindow
 * @decoration: a #DtkShellWindowDecoration
 *
 * Sets the decoration/header mode of @self.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_decoration(DtkShellWindow *self,
						  DtkShellWindowDecoration decoration);
/**
 * dtk_shell_window_get_decoration:
 * @self: a #DtkShellWindow
 *
 * Returns the decoration/header mode of @self.
 *
 * Returns: the #DtkShellWindowDecoration
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShellWindowDecoration dtk_shell_window_get_decoration(DtkShellWindow *self);
/**
 * dtk_shell_window_set_custom_title:
 * @self: a #DtkShellWindow
 * @title_widget: (nullable): a custom title widget
 *
 * Sets the widget used as title in %DTK_SHELL_WINDOW_DECORATION_CUSTOM mode.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_custom_title(DtkShellWindow *self, GtkWidget *title_widget);
/**
 * dtk_shell_window_get_custom_title:
 * @self: a #DtkShellWindow
 *
 * Returns the custom title widget of @self, or %NULL.
 *
 * Returns: (transfer none) (nullable): the custom title widget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_window_get_custom_title(DtkShellWindow *self);
/**
 * dtk_shell_window_set_closable:
 * @self: a #DtkShellWindow
 * @closable: whether the close button is shown
 *
 * Controls whether decorated windows show a close button.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_set_closable(DtkShellWindow *self, gboolean closable);
/**
 * dtk_shell_window_get_closable:
 * @self: a #DtkShellWindow
 *
 * Returns whether @self shows a close button.
 *
 * Returns: %TRUE if closable
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_window_get_closable(DtkShellWindow *self);
/**
 * dtk_shell_window_close:
 * @self: a #DtkShellWindow
 *
 * Requests closing @self. Emits #DtkShellWindow::close-request; unless a
 * handler stops it, the window is removed from its shell (emitting
 * #DtkShellWindow::closed).
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_window_close(DtkShellWindow *self);
/**
 * dtk_shell_window_get_shell:
 * @self: a #DtkShellWindow
 *
 * Returns the #DtkShell hosting @self, or %NULL.
 *
 * Returns: (transfer none) (nullable): the hosting #DtkShell
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShell *dtk_shell_window_get_shell(DtkShellWindow *self);

G_END_DECLS

#endif /* __DTK_SHELL_WINDOW_H__ */
