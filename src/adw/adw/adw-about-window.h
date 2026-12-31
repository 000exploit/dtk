/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-about-window header. */
#ifndef __ADW_ADW_ABOUT_WINDOW_H__
#define __ADW_ADW_ABOUT_WINDOW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-window.h"

/**
 * SECTION:adw-about-window
 * @title: AdwAboutWindow
 * @short_description: Deprecated window showing application info
 *
 * Deprecated window showing application info
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_ABOUT_WINDOW:
 *
 * Gets the #GType of #AdwAboutWindow.
 *
 * Since: 1.2
 */
#define ADW_TYPE_ABOUT_WINDOW (adw_about_window_get_type())
/**
 * adw_about_window_get_type:
 *
 * Returns the #GType of #AdwAboutWindow.
 *
 * Returns: the #GType
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GType adw_about_window_get_type(void);
/**
 * AdwAboutWindow:
 *
 * Deprecated window showing application information.
 *
 * Since: 1.2
 */
G_DECLARE_FINAL_TYPE(AdwAboutWindow, adw_about_window, ADW, ABOUT_WINDOW, AdwWindow)
/**
 * adw_about_window_new:
 *
 * Creates a new #AdwAboutWindow.
 *
 * Returns: (transfer none): a new window
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget *adw_about_window_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_about_window_new_from_appdata:
 * @resource_path: parameter
 * @release_notes_version: parameter
 *
 * Creates a window from appdata.
 *
 * Returns: (transfer none): a new window
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget *adw_about_window_new_from_appdata(const char *resource_path, const char *release_notes_version) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_about_window_get_application_name:
 * @self: parameter
 *
 * Gets the application name.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_application_name(AdwAboutWindow *self);
/**
 * adw_about_window_set_application_name:
 * @self: parameter
 * @application_name: parameter
 *
 * Sets the application name.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_application_name(AdwAboutWindow *self, const char * application_name);
/**
 * adw_about_window_get_application_icon:
 * @self: parameter
 *
 * Gets the application icon.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_application_icon(AdwAboutWindow *self);
/**
 * adw_about_window_set_application_icon:
 * @self: parameter
 * @application_icon: parameter
 *
 * Sets the application icon.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_application_icon(AdwAboutWindow *self, const char * application_icon);
/**
 * adw_about_window_get_developer_name:
 * @self: parameter
 *
 * Gets the developer name.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_developer_name(AdwAboutWindow *self);
/**
 * adw_about_window_set_developer_name:
 * @self: parameter
 * @developer_name: parameter
 *
 * Sets the developer name.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_developer_name(AdwAboutWindow *self, const char * developer_name);
/**
 * adw_about_window_get_version:
 * @self: parameter
 *
 * Gets the version.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_version(AdwAboutWindow *self);
/**
 * adw_about_window_set_version:
 * @self: parameter
 * @version: parameter
 *
 * Sets the version.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_version(AdwAboutWindow *self, const char * version);
/**
 * adw_about_window_get_release_notes_version:
 * @self: parameter
 *
 * Gets the release notes version.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_release_notes_version(AdwAboutWindow *self);
/**
 * adw_about_window_set_release_notes_version:
 * @self: parameter
 * @release_notes_version: parameter
 *
 * Sets the release notes version.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_release_notes_version(AdwAboutWindow *self, const char * release_notes_version);
/**
 * adw_about_window_get_release_notes:
 * @self: parameter
 *
 * Gets the release notes.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_release_notes(AdwAboutWindow *self);
/**
 * adw_about_window_set_release_notes:
 * @self: parameter
 * @release_notes: parameter
 *
 * Sets the release notes.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_release_notes(AdwAboutWindow *self, const char * release_notes);
/**
 * adw_about_window_get_comments:
 * @self: parameter
 *
 * Gets the comments.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_comments(AdwAboutWindow *self);
/**
 * adw_about_window_set_comments:
 * @self: parameter
 * @comments: parameter
 *
 * Sets the comments.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_comments(AdwAboutWindow *self, const char * comments);
/**
 * adw_about_window_get_website:
 * @self: parameter
 *
 * Gets the website.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_website(AdwAboutWindow *self);
/**
 * adw_about_window_set_website:
 * @self: parameter
 * @website: parameter
 *
 * Sets the website.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_website(AdwAboutWindow *self, const char * website);
/**
 * adw_about_window_get_support_url:
 * @self: parameter
 *
 * Gets the support url.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_support_url(AdwAboutWindow *self);
/**
 * adw_about_window_set_support_url:
 * @self: parameter
 * @support_url: parameter
 *
 * Sets the support url.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_support_url(AdwAboutWindow *self, const char * support_url);
/**
 * adw_about_window_get_issue_url:
 * @self: parameter
 *
 * Gets the issue url.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_issue_url(AdwAboutWindow *self);
/**
 * adw_about_window_set_issue_url:
 * @self: parameter
 * @issue_url: parameter
 *
 * Sets the issue url.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_issue_url(AdwAboutWindow *self, const char * issue_url);
/**
 * adw_about_window_get_debug_info:
 * @self: parameter
 *
 * Gets the debug info.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_debug_info(AdwAboutWindow *self);
/**
 * adw_about_window_set_debug_info:
 * @self: parameter
 * @debug_info: parameter
 *
 * Sets the debug info.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_debug_info(AdwAboutWindow *self, const char * debug_info);
/**
 * adw_about_window_get_debug_info_filename:
 * @self: parameter
 *
 * Gets the debug info filename.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_debug_info_filename(AdwAboutWindow *self);
/**
 * adw_about_window_set_debug_info_filename:
 * @self: parameter
 * @debug_info_filename: parameter
 *
 * Sets the debug info filename.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_debug_info_filename(AdwAboutWindow *self, const char * debug_info_filename);
/**
 * adw_about_window_get_translator_credits:
 * @self: parameter
 *
 * Gets the translator credits.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_translator_credits(AdwAboutWindow *self);
/**
 * adw_about_window_set_translator_credits:
 * @self: parameter
 * @translator_credits: parameter
 *
 * Sets the translator credits.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_translator_credits(AdwAboutWindow *self, const char * translator_credits);
/**
 * adw_about_window_get_copyright:
 * @self: parameter
 *
 * Gets the copyright.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_copyright(AdwAboutWindow *self);
/**
 * adw_about_window_set_copyright:
 * @self: parameter
 * @copyright: parameter
 *
 * Sets the copyright.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_copyright(AdwAboutWindow *self, const char * copyright);
/**
 * adw_about_window_get_license:
 * @self: parameter
 *
 * Gets the license.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * adw_about_window_get_license(AdwAboutWindow *self);
/**
 * adw_about_window_set_license:
 * @self: parameter
 * @license: parameter
 *
 * Sets the license.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_license(AdwAboutWindow *self, const char * license);
/**
 * adw_about_window_get_developers:
 * @self: parameter
 *
 * Gets the developers list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * const *adw_about_window_get_developers(AdwAboutWindow *self);
/**
 * adw_about_window_set_developers:
 * @self: parameter
 * @developers: parameter
 *
 * Sets the developers list.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_developers(AdwAboutWindow *self, const char **developers);
/**
 * adw_about_window_get_designers:
 * @self: parameter
 *
 * Gets the designers list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * const *adw_about_window_get_designers(AdwAboutWindow *self);
/**
 * adw_about_window_set_designers:
 * @self: parameter
 * @designers: parameter
 *
 * Sets the designers list.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_designers(AdwAboutWindow *self, const char **designers);
/**
 * adw_about_window_get_artists:
 * @self: parameter
 *
 * Gets the artists list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * const *adw_about_window_get_artists(AdwAboutWindow *self);
/**
 * adw_about_window_set_artists:
 * @self: parameter
 * @artists: parameter
 *
 * Sets the artists list.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_artists(AdwAboutWindow *self, const char **artists);
/**
 * adw_about_window_get_documenters:
 * @self: parameter
 *
 * Gets the documenters list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 const char * const *adw_about_window_get_documenters(AdwAboutWindow *self);
/**
 * adw_about_window_set_documenters:
 * @self: parameter
 * @documenters: parameter
 *
 * Sets the documenters list.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_documenters(AdwAboutWindow *self, const char **documenters);
/**
 * adw_about_window_add_link:
 * @self: parameter
 * @title: parameter
 * @url: parameter
 *
 * Adds a link.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_add_link(AdwAboutWindow *self, const char *title, const char *url);
/**
 * adw_about_window_add_credit_section:
 * @self: parameter
 * @name: parameter
 * @people: parameter
 *
 * Adds a credit section.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_add_credit_section(AdwAboutWindow *self, const char *name, const char **people);
/**
 * adw_about_window_add_acknowledgement_section:
 * @self: parameter
 * @name: parameter
 * @people: parameter
 *
 * Adds an acknowledgement section.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_add_acknowledgement_section(AdwAboutWindow *self, const char *name, const char **people);
/**
 * adw_about_window_get_license_type:
 * @self: parameter
 *
 * Gets the license type.
 *
 * Returns: the #GtkLicense
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkLicense adw_about_window_get_license_type(AdwAboutWindow *self);
/**
 * adw_about_window_set_license_type:
 * @self: parameter
 * @license_type: parameter
 *
 * Sets the license type.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_set_license_type(AdwAboutWindow *self, GtkLicense license_type);
/**
 * adw_about_window_add_legal_section:
 * @self: parameter
 * @title: parameter
 * @copyright: parameter
 * @license_type: parameter
 * @license: parameter
 *
 * Adds a legal section.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_about_window_add_legal_section(AdwAboutWindow *self, const char *title, const char *copyright, GtkLicense license_type, const char *license);
/**
 * adw_show_about_window:
 * @parent: parameter
 * @first_property_name: parameter
 * @...: variadic arguments
 *
 * Creates and presents an about window.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_show_about_window(GtkWindow *parent, const char *first_property_name, ...) G_GNUC_NULL_TERMINATED;
/**
 * adw_show_about_window_from_appdata:
 * @parent: parameter
 * @resource_path: parameter
 * @release_notes_version: parameter
 * @first_property_name: parameter
 * @...: variadic arguments
 *
 * Creates and presents an about window from appdata.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_show_about_window_from_appdata(GtkWindow *parent, const char *resource_path, const char *release_notes_version, const char *first_property_name, ...) G_GNUC_NULL_TERMINATED;

G_END_DECLS

#endif /* __ADW_ADW_ABOUT_WINDOW_H__ */
