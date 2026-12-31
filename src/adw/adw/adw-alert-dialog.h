/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw alert dialog.h header. */
#ifndef __ADW_ADW_ALERT_DIALOG_H__
#define __ADW_ADW_ALERT_DIALOG_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-dialog.h"
#include "adw-enums.h"

/**
 * SECTION:adw-alert-dialog
 * @title: AdwAlertDialog
 * @short_description: A dialog for presenting a message and choices
 *
 * A dialog for presenting a message and choices
 */

G_BEGIN_DECLS

/**
 * AdwResponseAppearance:
 * @ADW_RESPONSE_DEFAULT: default button appearance
 * @ADW_RESPONSE_SUGGESTED: suggested action appearance
 * @ADW_RESPONSE_DESTRUCTIVE: destructive action appearance
 *
 * Appearance of an alert dialog response button.
 *
 * Since: 1.5
 */
typedef enum {
	ADW_RESPONSE_DEFAULT,
	ADW_RESPONSE_SUGGESTED,
	ADW_RESPONSE_DESTRUCTIVE,
} AdwResponseAppearance;

/**
 * ADW_TYPE_ALERT_DIALOG:
 *
 * Gets the #GType of #AdwAlertDialog.
 *
 * Since: 1.5
 */
#define ADW_TYPE_ALERT_DIALOG (adw_alert_dialog_get_type())
/**
 * adw_alert_dialog_get_type:
 *
 * Returns the #GType of #AdwAlertDialog.
 *
 * Returns: the #GType
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GType adw_alert_dialog_get_type(void);
/**
 * AdwAlertDialog:
 *
 * A dialog presenting a heading, body and response buttons.
 *
 * Since: 1.5
 */
G_DECLARE_DERIVABLE_TYPE(AdwAlertDialog, adw_alert_dialog, ADW, ALERT_DIALOG, AdwDialog)

/**
 * AdwAlertDialogClass:
 * @parent_class: parent class
 * @response: default response handler
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwAlertDialog.
 *
 * Since: 1.5
 */
struct _AdwAlertDialogClass {
	AdwDialogClass parent_class;

	void (*response)(AdwAlertDialog *self, const char *response);

	gpointer padding[4];
};
/**
 * adw_alert_dialog_new:
 * @heading: parameter
 * @body: parameter
 *
 * Creates a new #AdwAlertDialog.
 *
 * Returns: (transfer none): a new floating dialog
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_alert_dialog_new(const char *heading, const char *body);
/**
 * adw_alert_dialog_get_heading:
 * @self: parameter
 *
 * Gets the heading.
 *
 * Returns: (transfer none): the heading
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_alert_dialog_get_heading(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_heading:
 * @self: parameter
 * @heading: parameter
 *
 * Sets the heading.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_heading(AdwAlertDialog *self, const char *heading);
/**
 * adw_alert_dialog_get_heading_use_markup:
 * @self: parameter
 *
 * Gets whether the heading uses markup.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_alert_dialog_get_heading_use_markup(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_heading_use_markup:
 * @self: parameter
 * @use_markup: parameter
 *
 * Sets whether the heading uses markup.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_heading_use_markup(AdwAlertDialog *self, gboolean use_markup);
/**
 * adw_alert_dialog_format_heading:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted heading.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_format_heading(AdwAlertDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_alert_dialog_format_heading_markup:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted markup heading.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_format_heading_markup(AdwAlertDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_alert_dialog_get_body:
 * @self: parameter
 *
 * Gets the body.
 *
 * Returns: (transfer none): the body
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_alert_dialog_get_body(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_body:
 * @self: parameter
 * @body: parameter
 *
 * Sets the body.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_body(AdwAlertDialog *self, const char *body);
/**
 * adw_alert_dialog_get_body_use_markup:
 * @self: parameter
 *
 * Gets whether the body uses markup.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_alert_dialog_get_body_use_markup(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_body_use_markup:
 * @self: parameter
 * @use_markup: parameter
 *
 * Sets whether the body uses markup.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_body_use_markup(AdwAlertDialog *self, gboolean use_markup);
/**
 * adw_alert_dialog_format_body:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted body.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_format_body(AdwAlertDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_alert_dialog_format_body_markup:
 * @self: parameter
 * @format: parameter
 * @...: variadic arguments
 *
 * Sets a formatted markup body.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_format_body_markup(AdwAlertDialog *self, const char *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * adw_alert_dialog_get_extra_child:
 * @self: parameter
 *
 * Gets the extra child.
 *
 * Returns: (transfer none) (nullable): the extra child
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GtkWidget *adw_alert_dialog_get_extra_child(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_extra_child:
 * @self: parameter
 * @child: parameter
 *
 * Sets the extra child.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_extra_child(AdwAlertDialog *self, GtkWidget *child);
/**
 * adw_alert_dialog_get_prefer_wide_layout:
 * @self: parameter
 *
 * Gets whether a wide layout is preferred.
 *
 * Returns: %TRUE if wide layout is preferred
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 gboolean adw_alert_dialog_get_prefer_wide_layout(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_prefer_wide_layout:
 * @self: parameter
 * @prefer_wide_layout: parameter
 *
 * Sets whether a wide layout is preferred.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_alert_dialog_set_prefer_wide_layout(AdwAlertDialog *self, gboolean prefer_wide_layout);
/**
 * adw_alert_dialog_add_response:
 * @self: parameter
 * @id: parameter
 * @label: parameter
 *
 * Adds a response button.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_add_response(AdwAlertDialog *self, const char *id, const char *label);
/**
 * adw_alert_dialog_add_responses:
 * @self: parameter
 * @first_id: parameter
 * @...: variadic arguments
 *
 * Adds response id/label pairs terminated by %NULL.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_add_responses(AdwAlertDialog *self, const char *first_id, ...) G_GNUC_NULL_TERMINATED;
/**
 * adw_alert_dialog_remove_response:
 * @self: parameter
 * @id: parameter
 *
 * Removes a response.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_remove_response(AdwAlertDialog *self, const char *id);
/**
 * adw_alert_dialog_get_response_label:
 * @self: parameter
 * @response: parameter
 *
 * Gets a response label.
 *
 * Returns: (transfer none) (nullable): the label
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_alert_dialog_get_response_label(AdwAlertDialog *self, const char *response);
/**
 * adw_alert_dialog_set_response_label:
 * @self: parameter
 * @response: parameter
 * @label: parameter
 *
 * Sets a response label.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_response_label(AdwAlertDialog *self, const char *response, const char *label);
/**
 * adw_alert_dialog_get_response_appearance:
 * @self: parameter
 * @response: parameter
 *
 * Gets a response appearance.
 *
 * Returns: the #AdwResponseAppearance
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwResponseAppearance adw_alert_dialog_get_response_appearance(AdwAlertDialog *self, const char *response);
/**
 * adw_alert_dialog_set_response_appearance:
 * @self: parameter
 * @response: parameter
 * @appearance: parameter
 *
 * Sets a response appearance.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_response_appearance(AdwAlertDialog *self, const char *response, AdwResponseAppearance appearance);
/**
 * adw_alert_dialog_get_response_enabled:
 * @self: parameter
 * @response: parameter
 *
 * Gets whether a response is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_alert_dialog_get_response_enabled(AdwAlertDialog *self, const char *response);
/**
 * adw_alert_dialog_set_response_enabled:
 * @self: parameter
 * @response: parameter
 * @enabled: parameter
 *
 * Sets whether a response is enabled.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_response_enabled(AdwAlertDialog *self, const char *response, gboolean enabled);
/**
 * adw_alert_dialog_get_default_response:
 * @self: parameter
 *
 * Gets the default response.
 *
 * Returns: (transfer none) (nullable): the response id
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_alert_dialog_get_default_response(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_default_response:
 * @self: parameter
 * @response: parameter
 *
 * Sets the default response.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_default_response(AdwAlertDialog *self, const char *response);
/**
 * adw_alert_dialog_get_close_response:
 * @self: parameter
 *
 * Gets the close response.
 *
 * Returns: (transfer none) (nullable): the response id
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_alert_dialog_get_close_response(AdwAlertDialog *self);
/**
 * adw_alert_dialog_set_close_response:
 * @self: parameter
 * @response: parameter
 *
 * Sets the close response.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_set_close_response(AdwAlertDialog *self, const char *response);
/**
 * adw_alert_dialog_has_response:
 * @self: parameter
 * @response: parameter
 *
 * Checks whether a response exists.
 *
 * Returns: %TRUE if it exists
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 gboolean adw_alert_dialog_has_response(AdwAlertDialog *self, const char *response);
/**
 * adw_alert_dialog_choose:
 * @self: parameter
 * @parent: parameter
 * @cancellable: parameter
 * @callback: parameter
 * @user_data: parameter
 *
 * Presents the dialog and asynchronously returns the chosen response.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_alert_dialog_choose(AdwAlertDialog *self, GtkWidget *parent, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
/**
 * adw_alert_dialog_choose_finish:
 * @self: parameter
 * @result: parameter
 *
 * Finishes choose().
 *
 * Returns: (transfer none) (nullable): the response id
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char *adw_alert_dialog_choose_finish(AdwAlertDialog *self, GAsyncResult *result);

G_END_DECLS

#endif /* __ADW_ADW_ALERT_DIALOG_H__ */
