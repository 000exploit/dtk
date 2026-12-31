/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-about-dialog header. */
#ifndef __ADW_ADW_ABOUT_DIALOG_H__
#define __ADW_ADW_ABOUT_DIALOG_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>
#include "adw-dialog.h"

/**
 * SECTION:adw-about-dialog
 * @title: AdwAboutDialog
 * @short_description: A dialog showing information about an application
 *
 * A dialog showing information about an application
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_ABOUT_DIALOG:
 *
 * Gets the #GType of #AdwAboutDialog.
 *
 * Since: 1.5
 */
#define ADW_TYPE_ABOUT_DIALOG (adw_about_dialog_get_type())
/**
 * adw_about_dialog_get_type:
 *
 * Returns the #GType of #AdwAboutDialog.
 *
 * Returns: the #GType
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GType adw_about_dialog_get_type(void);
/**
 * AdwAboutDialog:
 *
 * A dialog showing application name, version, credits and legal info.
 *
 * Since: 1.5
 */
G_DECLARE_FINAL_TYPE(AdwAboutDialog, adw_about_dialog, ADW, ABOUT_DIALOG, AdwDialog)
/**
 * adw_about_dialog_new:
 *
 * Creates a new #AdwAboutDialog.
 *
 * Returns: (transfer none): a new floating dialog
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_about_dialog_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_about_dialog_new_from_appdata:
 * @resource_path: parameter
 * @release_notes_version: parameter
 *
 * Creates a dialog from appdata (path stored only in DTK).
 *
 * Returns: (transfer none): a new floating dialog
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 AdwDialog *adw_about_dialog_new_from_appdata(const char *resource_path, const char *release_notes_version) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_about_dialog_get_appdata_resource_path:
 * @self: parameter
 *
 * Gets the appdata resource path.
 *
 * Returns: (transfer none) (nullable): the path
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 const char *adw_about_dialog_get_appdata_resource_path(AdwAboutDialog *self);
/**
 * adw_about_dialog_get_application_name:
 * @self: parameter
 *
 * Gets the application name.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_application_name(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_application_name:
 * @self: parameter
 * @application_name: parameter
 *
 * Sets the application name.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_application_name(AdwAboutDialog *self, const char * application_name);
/**
 * adw_about_dialog_get_application_icon:
 * @self: parameter
 *
 * Gets the application icon.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_application_icon(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_application_icon:
 * @self: parameter
 * @application_icon: parameter
 *
 * Sets the application icon.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_application_icon(AdwAboutDialog *self, const char * application_icon);
/**
 * adw_about_dialog_get_developer_name:
 * @self: parameter
 *
 * Gets the developer name.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_developer_name(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_developer_name:
 * @self: parameter
 * @developer_name: parameter
 *
 * Sets the developer name.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_developer_name(AdwAboutDialog *self, const char * developer_name);
/**
 * adw_about_dialog_get_version:
 * @self: parameter
 *
 * Gets the version.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_version(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_version:
 * @self: parameter
 * @version: parameter
 *
 * Sets the version.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_version(AdwAboutDialog *self, const char * version);
/**
 * adw_about_dialog_get_release_notes_version:
 * @self: parameter
 *
 * Gets the release notes version.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_release_notes_version(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_release_notes_version:
 * @self: parameter
 * @release_notes_version: parameter
 *
 * Sets the release notes version.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_release_notes_version(AdwAboutDialog *self, const char * release_notes_version);
/**
 * adw_about_dialog_get_release_notes:
 * @self: parameter
 *
 * Gets the release notes.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_release_notes(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_release_notes:
 * @self: parameter
 * @release_notes: parameter
 *
 * Sets the release notes.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_release_notes(AdwAboutDialog *self, const char * release_notes);
/**
 * adw_about_dialog_get_comments:
 * @self: parameter
 *
 * Gets the comments.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_comments(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_comments:
 * @self: parameter
 * @comments: parameter
 *
 * Sets the comments.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_comments(AdwAboutDialog *self, const char * comments);
/**
 * adw_about_dialog_get_website:
 * @self: parameter
 *
 * Gets the website.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_website(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_website:
 * @self: parameter
 * @website: parameter
 *
 * Sets the website.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_website(AdwAboutDialog *self, const char * website);
/**
 * adw_about_dialog_get_support_url:
 * @self: parameter
 *
 * Gets the support url.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_support_url(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_support_url:
 * @self: parameter
 * @support_url: parameter
 *
 * Sets the support url.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_support_url(AdwAboutDialog *self, const char * support_url);
/**
 * adw_about_dialog_get_issue_url:
 * @self: parameter
 *
 * Gets the issue url.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_issue_url(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_issue_url:
 * @self: parameter
 * @issue_url: parameter
 *
 * Sets the issue url.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_issue_url(AdwAboutDialog *self, const char * issue_url);
/**
 * adw_about_dialog_get_debug_info:
 * @self: parameter
 *
 * Gets the debug info.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_debug_info(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_debug_info:
 * @self: parameter
 * @debug_info: parameter
 *
 * Sets the debug info.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_debug_info(AdwAboutDialog *self, const char * debug_info);
/**
 * adw_about_dialog_get_debug_info_filename:
 * @self: parameter
 *
 * Gets the debug info filename.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_debug_info_filename(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_debug_info_filename:
 * @self: parameter
 * @debug_info_filename: parameter
 *
 * Sets the debug info filename.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_debug_info_filename(AdwAboutDialog *self, const char * debug_info_filename);
/**
 * adw_about_dialog_get_translator_credits:
 * @self: parameter
 *
 * Gets the translator credits.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_translator_credits(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_translator_credits:
 * @self: parameter
 * @translator_credits: parameter
 *
 * Sets the translator credits.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_translator_credits(AdwAboutDialog *self, const char * translator_credits);
/**
 * adw_about_dialog_get_copyright:
 * @self: parameter
 *
 * Gets the copyright.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_copyright(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_copyright:
 * @self: parameter
 * @copyright: parameter
 *
 * Sets the copyright.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_copyright(AdwAboutDialog *self, const char * copyright);
/**
 * adw_about_dialog_get_license:
 * @self: parameter
 *
 * Gets the license.
 *
 * Returns: (transfer none): the value
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * adw_about_dialog_get_license(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_license:
 * @self: parameter
 * @license: parameter
 *
 * Sets the license.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_license(AdwAboutDialog *self, const char * license);
/**
 * adw_about_dialog_get_developers:
 * @self: parameter
 *
 * Gets the developers list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * const *adw_about_dialog_get_developers(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_developers:
 * @self: parameter
 * @developers: parameter
 *
 * Sets the developers list.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_developers(AdwAboutDialog *self, const char **developers);
/**
 * adw_about_dialog_get_designers:
 * @self: parameter
 *
 * Gets the designers list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * const *adw_about_dialog_get_designers(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_designers:
 * @self: parameter
 * @designers: parameter
 *
 * Sets the designers list.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_designers(AdwAboutDialog *self, const char **designers);
/**
 * adw_about_dialog_get_artists:
 * @self: parameter
 *
 * Gets the artists list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * const *adw_about_dialog_get_artists(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_artists:
 * @self: parameter
 * @artists: parameter
 *
 * Sets the artists list.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_artists(AdwAboutDialog *self, const char **artists);
/**
 * adw_about_dialog_get_documenters:
 * @self: parameter
 *
 * Gets the documenters list.
 *
 * Returns: (transfer none) (array zero-terminated=1) (nullable): the list
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 const char * const *adw_about_dialog_get_documenters(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_documenters:
 * @self: parameter
 * @documenters: parameter
 *
 * Sets the documenters list.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_documenters(AdwAboutDialog *self, const char **documenters);
/**
 * adw_about_dialog_add_link:
 * @self: parameter
 * @title: parameter
 * @url: parameter
 *
 * Adds a link.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_add_link(AdwAboutDialog *self, const char *title, const char *url);
/**
 * adw_about_dialog_add_credit_section:
 * @self: parameter
 * @name: parameter
 * @people: parameter
 *
 * Adds a credit section.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_add_credit_section(AdwAboutDialog *self, const char *name, const char **people);
/**
 * adw_about_dialog_add_acknowledgement_section:
 * @self: parameter
 * @name: parameter
 * @people: parameter
 *
 * Adds an acknowledgement section.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_add_acknowledgement_section(AdwAboutDialog *self, const char *name, const char **people);
/**
 * adw_about_dialog_get_license_type:
 * @self: parameter
 *
 * Gets the license type.
 *
 * Returns: the #GtkLicense
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 GtkLicense adw_about_dialog_get_license_type(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_license_type:
 * @self: parameter
 * @license_type: parameter
 *
 * Sets the license type.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_set_license_type(AdwAboutDialog *self, GtkLicense license_type);
/**
 * adw_about_dialog_add_legal_section:
 * @self: parameter
 * @title: parameter
 * @copyright: parameter
 * @license_type: parameter
 * @license: parameter
 *
 * Adds a legal section.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_about_dialog_add_legal_section(AdwAboutDialog *self, const char *title, const char *copyright, GtkLicense license_type, const char *license);
/**
 * adw_about_dialog_add_other_app:
 * @self: parameter
 * @appid: parameter
 * @name: parameter
 * @summary: parameter
 *
 * Adds another app entry.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_about_dialog_add_other_app(AdwAboutDialog *self, const char *appid, const char *name, const char *summary);
/**
 * adw_about_dialog_get_other_apps_title:
 * @self: parameter
 *
 * Gets the other apps section title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.10
 */
ADW_AVAILABLE_IN_1_10 const char *adw_about_dialog_get_other_apps_title(AdwAboutDialog *self);
/**
 * adw_about_dialog_set_other_apps_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the other apps section title.
 *
 * Since: 1.10
 */
ADW_AVAILABLE_IN_1_10 void adw_about_dialog_set_other_apps_title(AdwAboutDialog *self, const char *title);
/**
 * adw_show_about_dialog:
 * @parent: parameter
 * @first_property_name: parameter
 * @...: variadic arguments
 *
 * Creates and presents an about dialog.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_show_about_dialog(GtkWidget *parent, const char *first_property_name, ...) G_GNUC_NULL_TERMINATED;
/**
 * adw_show_about_dialog_from_appdata:
 * @parent: parameter
 * @resource_path: parameter
 * @release_notes_version: parameter
 * @first_property_name: parameter
 * @...: variadic arguments
 *
 * Creates and presents an about dialog from appdata.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_show_about_dialog_from_appdata(GtkWidget *parent, const char *resource_path, const char *release_notes_version, const char *first_property_name, ...) G_GNUC_NULL_TERMINATED;

G_END_DECLS

#endif /* __ADW_ADW_ABOUT_DIALOG_H__ */
