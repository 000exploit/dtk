/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw dialog.h header. */
#ifndef __ADW_ADW_DIALOG_H__
#define __ADW_ADW_DIALOG_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-breakpoint.h"
#include "adw-enums.h"

/**
 * SECTION:adw-dialog
 * @title: AdwDialog
 * @short_description: In-window modal dialog
 *
 * In-window modal dialog
 */

G_BEGIN_DECLS

/**
 * AdwDialogPresentationMode:
 * @ADW_DIALOG_AUTO: automatically choose a presentation mode
 * @ADW_DIALOG_FLOATING: present as a floating dialog
 * @ADW_DIALOG_BOTTOM_SHEET: present as a bottom sheet
 *
 * Presentation mode of an #AdwDialog.
 *
 * Since: 1.5
 */
typedef enum {
	ADW_DIALOG_AUTO,
	ADW_DIALOG_FLOATING,
	ADW_DIALOG_BOTTOM_SHEET,
} AdwDialogPresentationMode;

/**
 * ADW_TYPE_DIALOG:
 *
 * Gets the #GType of #AdwDialog.
 *
 * Since: 1.5
 */
#define ADW_TYPE_DIALOG (adw_dialog_get_type())
/**
 * adw_dialog_get_type:
 *
 * Returns the #GType of #AdwDialog.
 *
 * Returns: the #GType
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GType adw_dialog_get_type(void);
/**
 * AdwDialog:
 *
 * An in-window modal dialog widget.
 *
 * Since: 1.5
 */
G_DECLARE_DERIVABLE_TYPE(AdwDialog, adw_dialog, ADW, DIALOG, GtkWidget)

/**
 * AdwDialogClass:
 * @parent_class: parent class
 * @close_attempt: default close attempt handler
 * @closed: closed handler
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwDialog.
 *
 * Since: 1.5
 */
struct _AdwDialogClass {
	GtkWidgetClass parent_class;

	void (*close_attempt)(AdwDialog *dialog);
	void (*closed)(AdwDialog *dialog);

	gpointer padding[4];
};
/**
 * adw_dialog_new:
 *
 * Creates a new #AdwDialog.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_dialog_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_dialog_get_child:
 * @self: parameter
 *
 * Gets the child widget.
 *
 * Returns: (transfer none) (nullable): the child
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GtkWidget *adw_dialog_get_child(AdwDialog *self);
/**
 * adw_dialog_set_child:
 * @self: parameter
 * @child: parameter
 *
 * Sets the child widget.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_child(AdwDialog *self, GtkWidget *child);
/**
 * adw_dialog_get_title:
 * @self: parameter
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_dialog_get_title(AdwDialog *self);
/**
 * adw_dialog_set_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the title.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_title(AdwDialog *self, const char *title);
/**
 * adw_dialog_get_can_close:
 * @self: parameter
 *
 * Gets whether the dialog can be closed by the user.
 *
 * Returns: %TRUE if closable
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_dialog_get_can_close(AdwDialog *self);
/**
 * adw_dialog_set_can_close:
 * @self: parameter
 * @can_close: parameter
 *
 * Sets whether the dialog can be closed by the user.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_can_close(AdwDialog *self, gboolean can_close);
/**
 * adw_dialog_get_content_width:
 * @self: parameter
 *
 * Gets the content width.
 *
 * Returns: the width in pixels
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 int adw_dialog_get_content_width(AdwDialog *self);
/**
 * adw_dialog_set_content_width:
 * @self: parameter
 * @content_width: parameter
 *
 * Sets the content width.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_content_width(AdwDialog *self, int content_width);
/**
 * adw_dialog_get_content_height:
 * @self: parameter
 *
 * Gets the content height.
 *
 * Returns: the height in pixels
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 int adw_dialog_get_content_height(AdwDialog *self);
/**
 * adw_dialog_set_content_height:
 * @self: parameter
 * @content_height: parameter
 *
 * Sets the content height.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_content_height(AdwDialog *self, int content_height);
/**
 * adw_dialog_get_follows_content_size:
 * @self: parameter
 *
 * Gets whether the dialog follows content size.
 *
 * Returns: %TRUE if following
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_dialog_get_follows_content_size(AdwDialog *self);
/**
 * adw_dialog_set_follows_content_size:
 * @self: parameter
 * @follows_content_size: parameter
 *
 * Sets whether the dialog follows content size.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_follows_content_size(AdwDialog *self, gboolean follows_content_size);
/**
 * adw_dialog_get_presentation_mode:
 * @self: parameter
 *
 * Gets the presentation mode.
 *
 * Returns: the #AdwDialogPresentationMode
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialogPresentationMode adw_dialog_get_presentation_mode(AdwDialog *self);
/**
 * adw_dialog_set_presentation_mode:
 * @self: parameter
 * @presentation_mode: parameter
 *
 * Sets the presentation mode.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_presentation_mode(AdwDialog *self, AdwDialogPresentationMode presentation_mode);
/**
 * adw_dialog_get_focus:
 * @self: parameter
 *
 * Gets the focus widget.
 *
 * Returns: (transfer none) (nullable): the focus widget
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GtkWidget *adw_dialog_get_focus(AdwDialog *self);
/**
 * adw_dialog_set_focus:
 * @self: parameter
 * @focus: parameter
 *
 * Sets the focus widget.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_focus(AdwDialog *self, GtkWidget *focus);
/**
 * adw_dialog_get_default_widget:
 * @self: parameter
 *
 * Gets the default widget.
 *
 * Returns: (transfer none) (nullable): the default widget
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GtkWidget *adw_dialog_get_default_widget(AdwDialog *self);
/**
 * adw_dialog_set_default_widget:
 * @self: parameter
 * @default_widget: parameter
 *
 * Sets the default widget.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_set_default_widget(AdwDialog *self, GtkWidget *default_widget);
/**
 * adw_dialog_close:
 * @self: parameter
 *
 * Tries to close the dialog.
 *
 * Returns: %TRUE if the dialog was closed
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_dialog_close(AdwDialog *self);
/**
 * adw_dialog_force_close:
 * @self: parameter
 *
 * Closes the dialog immediately, bypassing close-attempt.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_force_close(AdwDialog *self);
/**
 * adw_dialog_add_breakpoint:
 * @self: parameter
 * @breakpoint: parameter
 *
 * Adds a breakpoint to the dialog.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_add_breakpoint(AdwDialog *self, AdwBreakpoint *breakpoint);
/**
 * adw_dialog_get_current_breakpoint:
 * @self: parameter
 *
 * Gets the current breakpoint.
 *
 * Returns: (transfer none) (nullable): the breakpoint
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwBreakpoint *adw_dialog_get_current_breakpoint(AdwDialog *self);
/**
 * adw_dialog_present:
 * @self: parameter
 * @parent: parameter
 *
 * Presents the dialog in the window containing @parent.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_dialog_present(AdwDialog *self, GtkWidget *parent);

G_END_DECLS

#endif /* __ADW_ADW_DIALOG_H__ */
