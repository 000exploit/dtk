/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw message dialog.h header. */
#ifndef __ADW_ADW_MESSAGE_DIALOG_H__
#define __ADW_ADW_MESSAGE_DIALOG_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-alert-dialog.h"

/**
 * SECTION:adw-message-dialog
 * @title: AdwMessageDialog
 * @short_description: Deprecated GTK-window-based alert dialog
 *
 * Deprecated GTK-window-based alert dialog
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_MESSAGE_DIALOG:
 *
 * Gets the #GType of #AdwMessageDialog.
 *
 * Since: 1.2
 */
#define ADW_TYPE_MESSAGE_DIALOG (adw_message_dialog_get_type())
/**
 * adw_message_dialog_get_type:
 *
 * Returns the #GType of #AdwMessageDialog.
 *
 * Returns: the #GType
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GType adw_message_dialog_get_type(void);
/**
 * AdwMessageDialog:
 *
 * Deprecated window-based message dialog.
 *
 * Since: 1.2
 */
G_DECLARE_DERIVABLE_TYPE(AdwMessageDialog, adw_message_dialog, ADW, MESSAGE_DIALOG, GtkWindow)

/**
 * AdwMessageDialogClass:
 * @parent_class: parent class
 * @response: default response handler
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwMessageDialog.
 *
 * Since: 1.2
 */
struct _AdwMessageDialogClass {
	GtkWindowClass parent_class;

	void (*response)(AdwMessageDialog *self, const char *response);

	gpointer padding[4];
};
/**
 * adw_message_dialog_new:
 * @parent: parameter
 * @heading: parameter
 * @body: parameter
 *
 * Creates a new #AdwMessageDialog.
 *
 * Returns: (transfer none): a new window
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget *adw_message_dialog_new(GtkWindow *parent, const char *heading, const char *body);
/**
 * adw_message_dialog_get_heading:
 * @self: parameter
 *
 * Gets the heading.
 *
 * Returns: (transfer none): the heading
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_message_dialog_get_heading(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_heading:
 * @self: parameter
 * @heading: parameter
 *
 * Sets the heading.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_heading(AdwMessageDialog *self, const char *heading);
/**
 * adw_message_dialog_get_heading_use_markup:
 * @self: parameter
 *
 * Gets whether heading markup is used.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_message_dialog_get_heading_use_markup(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_heading_use_markup:
 * @self: parameter
 * @use_markup: parameter
 *
 * Sets whether heading markup is used.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_heading_use_markup(AdwMessageDialog *self, gboolean use_markup);
/**
 * adw_message_dialog_format_heading:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted heading.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_format_heading(AdwMessageDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_message_dialog_format_heading_markup:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted markup heading.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_format_heading_markup(AdwMessageDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_message_dialog_get_body:
 * @self: parameter
 *
 * Gets the body.
 *
 * Returns: (transfer none): the body
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_message_dialog_get_body(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_body:
 * @self: parameter
 * @body: parameter
 *
 * Sets the body.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_body(AdwMessageDialog *self, const char *body);
/**
 * adw_message_dialog_get_body_use_markup:
 * @self: parameter
 *
 * Gets whether body markup is used.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_message_dialog_get_body_use_markup(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_body_use_markup:
 * @self: parameter
 * @use_markup: parameter
 *
 * Sets whether body markup is used.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_body_use_markup(AdwMessageDialog *self, gboolean use_markup);
/**
 * adw_message_dialog_format_body:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted body.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_format_body(AdwMessageDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_message_dialog_format_body_markup:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted markup body.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_format_body_markup(AdwMessageDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_message_dialog_get_extra_child:
 * @self: parameter
 *
 * Gets the extra child.
 *
 * Returns: (transfer none) (nullable): the child
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget * adw_message_dialog_get_extra_child(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_extra_child:
 * @self: parameter
 * @child: parameter
 *
 * Sets the extra child.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_extra_child(AdwMessageDialog *self, GtkWidget *child);
/**
 * adw_message_dialog_add_response:
 * @self: parameter
 * @id: parameter
 * @label: parameter
 *
 * Adds a response.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_add_response(AdwMessageDialog *self, const char *id, const char *label);
/**
 * adw_message_dialog_remove_response:
 * @self: parameter
 * @id: parameter
 *
 * Removes a response.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_remove_response(AdwMessageDialog *self, const char *id);
/**
 * adw_message_dialog_add_responses:
 * @self: parameter
 * @first_id: parameter
 * @...: variadic arguments
 *
 * Adds response id/label pairs terminated by %NULL.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_add_responses(AdwMessageDialog *self, const char *first_id, ...) G_GNUC_NULL_TERMINATED;
/**
 * adw_message_dialog_get_response_label:
 * @self: parameter
 * @response: parameter
 *
 * Gets a response label.
 *
 * Returns: (transfer none) (nullable): the label
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_message_dialog_get_response_label(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_set_response_label:
 * @self: parameter
 * @response: parameter
 * @label: parameter
 *
 * Sets a response label.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_response_label(AdwMessageDialog *self, const char *response, const char *label);
/**
 * adw_message_dialog_get_response_appearance:
 * @self: parameter
 * @response: parameter
 *
 * Gets a response appearance.
 *
 * Returns: the #AdwResponseAppearance
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 AdwResponseAppearance adw_message_dialog_get_response_appearance(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_set_response_appearance:
 * @self: parameter
 * @response: parameter
 * @appearance: parameter
 *
 * Sets a response appearance.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_response_appearance(AdwMessageDialog *self, const char *response, AdwResponseAppearance appearance);
/**
 * adw_message_dialog_get_response_enabled:
 * @self: parameter
 * @response: parameter
 *
 * Gets whether a response is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_message_dialog_get_response_enabled(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_set_response_enabled:
 * @self: parameter
 * @response: parameter
 * @enabled: parameter
 *
 * Sets whether a response is enabled.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_response_enabled(AdwMessageDialog *self, const char *response, gboolean enabled);
/**
 * adw_message_dialog_get_default_response:
 * @self: parameter
 *
 * Gets the default response.
 *
 * Returns: (transfer none) (nullable): the id
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_message_dialog_get_default_response(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_default_response:
 * @self: parameter
 * @response: parameter
 *
 * Sets the default response.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_default_response(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_get_close_response:
 * @self: parameter
 *
 * Gets the close response.
 *
 * Returns: (transfer none) (nullable): the id
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_message_dialog_get_close_response(AdwMessageDialog *self);
/**
 * adw_message_dialog_set_close_response:
 * @self: parameter
 * @response: parameter
 *
 * Sets the close response.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_set_close_response(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_response:
 * @self: parameter
 * @response: parameter
 *
 * Emits response and closes the dialog.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_response(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_has_response:
 * @self: parameter
 * @response: parameter
 *
 * Checks whether a response exists.
 *
 * Returns: %TRUE if it exists
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_message_dialog_has_response(AdwMessageDialog *self, const char *response);
/**
 * adw_message_dialog_choose:
 * @self: parameter
 * @cancellable: parameter
 * @callback: parameter
 * @user_data: parameter
 *
 * Presents the dialog and asynchronously returns the response.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_message_dialog_choose(AdwMessageDialog *self, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
/**
 * adw_message_dialog_choose_finish:
 * @self: parameter
 * @result: parameter
 *
 * Finishes choose().
 *
 * Returns: (transfer none) (nullable): the response id
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_message_dialog_choose_finish(AdwMessageDialog *self, GAsyncResult *result);

G_END_DECLS

#endif /* __ADW_ADW_MESSAGE_DIALOG_H__ */
