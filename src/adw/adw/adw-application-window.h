/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwApplicationWindow. */
#ifndef __ADW_APPLICATION_WINDOW_H__
#define __ADW_APPLICATION_WINDOW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-breakpoint.h"
#include "adw-dialog.h"

/**
 * SECTION:adw-application-window
 * @title: AdwApplicationWindow
 * @short_description: Application window with Adwaita enhancements
 *
 * Application window with Adwaita enhancements.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_APPLICATION_WINDOW:
 *
 * Gets the #GType of #AdwApplicationWindow.
 *
 * Since: 1.0
 */
#define ADW_TYPE_APPLICATION_WINDOW (adw_application_window_get_type())
/**
 * adw_application_window_get_type:
 *
 * Returns the #GType of #AdwApplicationWindow.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_application_window_get_type(void);
/**
 * AdwApplicationWindow:
 *
 * A #GtkApplicationWindow with a content property and responsive
 * breakpoints. CSS node name is `window`.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwApplicationWindow, adw_application_window, ADW,
			 APPLICATION_WINDOW, GtkApplicationWindow)

/**
 * AdwApplicationWindowClass:
 * @parent_class: the parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwApplicationWindow.
 *
 * Since: 1.0
 */
struct _AdwApplicationWindowClass {
	GtkApplicationWindowClass parent_class;

	gpointer padding[4];
};

/**
 * adw_application_window_new:
 * @app: a #GtkApplication
 *
 * Creates a new #AdwApplicationWindow.
 *
 * Returns: (transfer none): a new window
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *
adw_application_window_new(GtkApplication *app) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_application_window_set_content:
 * @self: an #AdwApplicationWindow
 * @content: (nullable): the content widget
 *
 * Sets the content widget.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_application_window_set_content(AdwApplicationWindow *self,
							      GtkWidget *content);
/**
 * adw_application_window_get_content:
 * @self: an #AdwApplicationWindow
 *
 * Gets the content widget.
 *
 * Returns: (transfer none) (nullable): the content widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *
adw_application_window_get_content(AdwApplicationWindow *self);
/**
 * adw_application_window_add_breakpoint:
 * @self: an #AdwApplicationWindow
 * @breakpoint: (transfer full): the breakpoint to add
 *
 * Adds @breakpoint, taking ownership of it.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_application_window_add_breakpoint(
	AdwApplicationWindow *self, AdwBreakpoint *breakpoint);
/**
 * adw_application_window_get_current_breakpoint:
 * @self: an #AdwApplicationWindow
 *
 * Gets the currently applied breakpoint.
 *
 * Returns: (transfer none) (nullable): the current #AdwBreakpoint
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpoint *
adw_application_window_get_current_breakpoint(AdwApplicationWindow *self);

/**
 * adw_application_window_get_dialogs:
 * @self: a #AdwApplicationWindow
 *
 * Returns a #GListModel that contains the open dialogs of @self.
 *
 * Returns: (transfer none): a list model for the dialogs of @self
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GListModel *adw_application_window_get_dialogs(AdwApplicationWindow *self);
/**
 * adw_application_window_get_visible_dialog:
 * @self: a #AdwApplicationWindow
 *
 * Returns the currently visible dialog in @self, if there's one.
 *
 * Returns: (transfer none) (nullable): the visible dialog
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_application_window_get_visible_dialog(AdwApplicationWindow *self);
/**
 * adw_application_window_get_adaptive_preview:
 * @self: an #AdwApplicationWindow
 *
 * Gets whether adaptive preview is enabled (stored only).
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean
adw_application_window_get_adaptive_preview(AdwApplicationWindow *self);
/**
 * adw_application_window_set_adaptive_preview:
 * @self: an #AdwApplicationWindow
 * @adaptive_preview: whether to enable adaptive preview
 *
 * Sets whether adaptive preview is enabled (stored only).
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_application_window_set_adaptive_preview(
	AdwApplicationWindow *self, gboolean adaptive_preview);

G_END_DECLS

#endif /* __ADW_APPLICATION_WINDOW_H__ */
