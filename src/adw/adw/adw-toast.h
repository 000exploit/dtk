/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw toast.h header. */
#ifndef __ADW_ADW_TOAST_H__
#define __ADW_ADW_TOAST_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-enums.h"

/**
 * SECTION:adw-toast
 * @title: AdwToast
 * @short_description: A transient notification widget
 *
 * A transient notification widget
 */

G_BEGIN_DECLS

/**
 * AdwToastPriority:
 * @ADW_TOAST_PRIORITY_NORMAL: normal priority
 * @ADW_TOAST_PRIORITY_HIGH: high priority
 *
 * Priority of a toast.
 *
 * Since: 1.0
 */
typedef enum {
	ADW_TOAST_PRIORITY_NORMAL,
	ADW_TOAST_PRIORITY_HIGH,
} AdwToastPriority;

/**
 * ADW_TYPE_TOAST:
 *
 * Gets the #GType of #AdwToast.
 *
 * Since: 1.0
 */
#define ADW_TYPE_TOAST (adw_toast_get_type())
/**
 * adw_toast_get_type:
 *
 * Returns the #GType of #AdwToast.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_toast_get_type(void);
/**
 * AdwToast:
 *
 * A transient notification with optional action button.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwToast, adw_toast, ADW, TOAST, GObject)
/**
 * adw_toast_new:
 * @title: parameter
 *
 * Creates a new #AdwToast.
 *
 * Returns: (transfer full): a new toast
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwToast *adw_toast_new(const char *title) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_toast_new_format:
 * @format: parameter
 * @...: variadic arguments
 *
 * Creates a new toast with a formatted title.
 *
 * Returns: (transfer full): a new toast
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 AdwToast *adw_toast_new_format(const char *format, ...) G_GNUC_PRINTF(1, 2) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_toast_get_title:
 * @self: parameter
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_toast_get_title(AdwToast *self);
/**
 * adw_toast_set_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_title(AdwToast *self, const char *title);
/**
 * adw_toast_get_button_label:
 * @self: parameter
 *
 * Gets the button label.
 *
 * Returns: (transfer none) (nullable): the label
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_toast_get_button_label(AdwToast *self);
/**
 * adw_toast_set_button_label:
 * @self: parameter
 * @button_label: parameter
 *
 * Sets the button label.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_button_label(AdwToast *self, const char *button_label);
/**
 * adw_toast_get_action_name:
 * @self: parameter
 *
 * Gets the action name.
 *
 * Returns: (transfer none) (nullable): the action name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_toast_get_action_name(AdwToast *self);
/**
 * adw_toast_set_action_name:
 * @self: parameter
 * @action_name: parameter
 *
 * Sets the action name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_action_name(AdwToast *self, const char *action_name);
/**
 * adw_toast_get_action_target_value:
 * @self: parameter
 *
 * Gets the action target value.
 *
 * Returns: (transfer none) (nullable): the variant
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GVariant *adw_toast_get_action_target_value(AdwToast *self);
/**
 * adw_toast_set_action_target_value:
 * @self: parameter
 * @action_target: parameter
 *
 * Sets the action target value.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_action_target_value(AdwToast *self, GVariant *action_target);
/**
 * adw_toast_set_action_target:
 * @self: parameter
 * @format_string: parameter
 * @...: variadic arguments
 *
 * Sets the action target from a format string.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_action_target(AdwToast *self, const char *format_string, ...);
/**
 * adw_toast_set_detailed_action_name:
 * @self: parameter
 * @detailed_action_name: parameter
 *
 * Sets a detailed action name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_detailed_action_name(AdwToast *self, const char *detailed_action_name);
/**
 * adw_toast_get_priority:
 * @self: parameter
 *
 * Gets the priority.
 *
 * Returns: the #AdwToastPriority
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwToastPriority adw_toast_get_priority(AdwToast *self);
/**
 * adw_toast_set_priority:
 * @self: parameter
 * @priority: parameter
 *
 * Sets the priority.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_priority(AdwToast *self, AdwToastPriority priority);
/**
 * adw_toast_get_timeout:
 * @self: parameter
 *
 * Gets the timeout in seconds.
 *
 * Returns: the timeout
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_toast_get_timeout(AdwToast *self);
/**
 * adw_toast_set_timeout:
 * @self: parameter
 * @timeout: parameter
 *
 * Sets the timeout in seconds (0 means never).
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_set_timeout(AdwToast *self, guint timeout);
/**
 * adw_toast_get_custom_title:
 * @self: parameter
 *
 * Gets the custom title widget.
 *
 * Returns: (transfer none) (nullable): the widget
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget *adw_toast_get_custom_title(AdwToast *self);
/**
 * adw_toast_set_custom_title:
 * @self: parameter
 * @widget: parameter
 *
 * Sets a custom title widget.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_toast_set_custom_title(AdwToast *self, GtkWidget *widget);
/**
 * adw_toast_get_use_markup:
 * @self: parameter
 *
 * Gets whether the title uses markup.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_toast_get_use_markup(AdwToast *self);
/**
 * adw_toast_set_use_markup:
 * @self: parameter
 * @use_markup: parameter
 *
 * Sets whether the title uses markup.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_toast_set_use_markup(AdwToast *self, gboolean use_markup);
/**
 * adw_toast_dismiss:
 * @self: parameter
 *
 * Dismisses the toast.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_dismiss(AdwToast *self);

G_END_DECLS

#endif /* __ADW_ADW_TOAST_H__ */
