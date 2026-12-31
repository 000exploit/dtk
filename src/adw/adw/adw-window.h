/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwWindow. */
#ifndef __ADW_WINDOW_H__
#define __ADW_WINDOW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-breakpoint.h"
#include "adw-dialog.h"

/**
 * SECTION:adw-window
 * @title: AdwWindow
 * @short_description: Window with Adwaita enhancements
 *
 * Window with Adwaita enhancements.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_WINDOW:
 *
 * Gets the #GType of #AdwWindow.
 *
 * Since: 1.0
 */
#define ADW_TYPE_WINDOW (adw_window_get_type())
/**
 * adw_window_get_type:
 *
 * Returns the #GType of #AdwWindow.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_window_get_type(void);
/**
 * AdwWindow:
 *
 * A #GtkWindow with a content property and responsive breakpoints. CSS
 * node name is `window`.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwWindow, adw_window, ADW, WINDOW, GtkWindow)

/**
 * AdwWindowClass:
 * @parent_class: the parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwWindow.
 *
 * Since: 1.0
 */
struct _AdwWindowClass {
	GtkWindowClass parent_class;

	gpointer padding[4];
};

/**
 * adw_window_new:
 *
 * Creates a new #AdwWindow.
 *
 * Returns: (transfer none): a new window
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_window_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_window_get_content:
 * @self: an #AdwWindow
 *
 * Gets the content widget.
 *
 * Returns: (transfer none) (nullable): the content widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_window_get_content(AdwWindow *self);
/**
 * adw_window_set_content:
 * @self: an #AdwWindow
 * @content: (nullable): the content widget
 *
 * Sets the content widget.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_window_set_content(AdwWindow *self, GtkWidget *content);
/**
 * adw_window_add_breakpoint:
 * @self: an #AdwWindow
 * @breakpoint: (transfer full): the breakpoint to add
 *
 * Adds @breakpoint, taking ownership of it.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_window_add_breakpoint(AdwWindow *self,
						     AdwBreakpoint *breakpoint);
/**
 * adw_window_get_current_breakpoint:
 * @self: an #AdwWindow
 *
 * Gets the currently applied breakpoint.
 *
 * Returns: (transfer none) (nullable): the current #AdwBreakpoint
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpoint *
adw_window_get_current_breakpoint(AdwWindow *self);

/**
 * adw_window_get_dialogs:
 * @self: a #AdwWindow
 *
 * Returns a #GListModel that contains the open dialogs of @self.
 *
 * Returns: (transfer none): a list model for the dialogs of @self
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GListModel *adw_window_get_dialogs(AdwWindow *self);
/**
 * adw_window_get_visible_dialog:
 * @self: a #AdwWindow
 *
 * Returns the currently visible dialog in @self, if there's one.
 *
 * Returns: (transfer none) (nullable): the visible dialog
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_window_get_visible_dialog(AdwWindow *self);
/**
 * adw_window_get_adaptive_preview:
 * @self: an #AdwWindow
 *
 * Gets whether adaptive preview is enabled (stored only).
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_window_get_adaptive_preview(AdwWindow *self);
/**
 * adw_window_set_adaptive_preview:
 * @self: an #AdwWindow
 * @adaptive_preview: whether to enable adaptive preview
 *
 * Sets whether adaptive preview is enabled (stored only).
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_window_set_adaptive_preview(AdwWindow *self,
							  gboolean adaptive_preview);

G_END_DECLS

#endif /* __ADW_WINDOW_H__ */
