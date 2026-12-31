/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw preferences page.h header. */
#ifndef __ADW_ADW_PREFERENCES_PAGE_H__
#define __ADW_ADW_PREFERENCES_PAGE_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-banner.h"
#include "adw-preferences-group.h"

/**
 * SECTION:adw-preferences-page
 * @title: AdwPreferencesPage
 * @short_description: A scrollable page of preference groups
 *
 * A scrollable page of preference groups
 */

G_BEGIN_DECLS
/**
 * ADW_TYPE_PREFERENCES_PAGE:
 *
 * Gets the #GType of #AdwPreferencesPage.
 *
 * Since: 1.0
 */
#define ADW_TYPE_PREFERENCES_PAGE (adw_preferences_page_get_type())
/**
 * adw_preferences_page_get_type:
 *
 * Returns the #GType of #AdwPreferencesPage.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_preferences_page_get_type(void);
/**
 * AdwPreferencesPage:
 *
 * A scrollable preferences page containing groups.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwPreferencesPage, adw_preferences_page, ADW, PREFERENCES_PAGE, GtkWidget)

/**
 * AdwPreferencesPageClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion

 *
 * Class structure of #AdwPreferencesPage.
 *
 * Since: 1.0
 */
struct _AdwPreferencesPageClass {
	GtkWidgetClass parent_class;

	gpointer padding[4];
};
/**
 * adw_preferences_page_new:
 *
 * Creates a new #AdwPreferencesPage.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_preferences_page_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_preferences_page_add:
 * @self: parameter
 * @group: parameter
 *
 * Adds a group to the page.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_page_add(AdwPreferencesPage *self, AdwPreferencesGroup *group);
/**
 * adw_preferences_page_remove:
 * @self: parameter
 * @group: parameter
 *
 * Removes a group from the page.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_page_remove(AdwPreferencesPage *self, AdwPreferencesGroup *group);
/**
 * adw_preferences_page_insert:
 * @self: parameter
 * @group: parameter
 * @index: parameter
 *
 * Inserts a group at @index.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_preferences_page_insert(AdwPreferencesPage *self, AdwPreferencesGroup *group, int index);
/**
 * adw_preferences_page_get_group:
 * @self: parameter
 * @index: parameter
 *
 * Gets the group at @index.
 *
 * Returns: (transfer none) (nullable): the group
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 AdwPreferencesGroup *adw_preferences_page_get_group(AdwPreferencesPage *self, guint index);
/**
 * adw_preferences_page_get_icon_name:
 * @self: parameter
 *
 * Gets the page icon name.
 *
 * Returns: (transfer none): the icon name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_preferences_page_get_icon_name(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_icon_name:
 * @self: parameter
 * @icon_name: parameter
 *
 * Sets the page icon name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_page_set_icon_name(AdwPreferencesPage *self, const char *icon_name);
/**
 * adw_preferences_page_get_title:
 * @self: parameter
 *
 * Gets the page title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_preferences_page_get_title(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the page title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_page_set_title(AdwPreferencesPage *self, const char *title);
/**
 * adw_preferences_page_get_description:
 * @self: parameter
 *
 * Gets the page description.
 *
 * Returns: (transfer none): the description
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 const char *adw_preferences_page_get_description(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_description:
 * @self: parameter
 * @description: parameter
 *
 * Sets the page description.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_preferences_page_set_description(AdwPreferencesPage *self, const char *description);
/**
 * adw_preferences_page_get_name:
 * @self: parameter
 *
 * Gets the page name.
 *
 * Returns: (transfer none) (nullable): the name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_preferences_page_get_name(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_name:
 * @self: parameter
 * @name: parameter
 *
 * Sets the page name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_page_set_name(AdwPreferencesPage *self, const char *name);
/**
 * adw_preferences_page_get_use_underline:
 * @self: parameter
 *
 * Gets whether the title uses underlines.
 *
 * Returns: %TRUE if underlines are used
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_preferences_page_get_use_underline(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_use_underline:
 * @self: parameter
 * @use_underline: parameter
 *
 * Sets whether the title uses underlines.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_preferences_page_set_use_underline(AdwPreferencesPage *self, gboolean use_underline);
/**
 * adw_preferences_page_get_description_centered:
 * @self: parameter
 *
 * Gets whether the description is centered.
 *
 * Returns: %TRUE if centered
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 gboolean adw_preferences_page_get_description_centered(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_description_centered:
 * @self: parameter
 * @centered: parameter
 *
 * Sets whether the description is centered.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_preferences_page_set_description_centered(AdwPreferencesPage *self, gboolean centered);
/**
 * adw_preferences_page_get_banner:
 * @self: parameter
 *
 * Gets the banner.
 *
 * Returns: (transfer none) (nullable): the banner
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwBanner *adw_preferences_page_get_banner(AdwPreferencesPage *self);
/**
 * adw_preferences_page_set_banner:
 * @self: parameter
 * @banner: parameter
 *
 * Sets the banner.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_preferences_page_set_banner(AdwPreferencesPage *self, AdwBanner *banner);
/**
 * adw_preferences_page_scroll_to_top:
 * @self: parameter
 *
 * Scrolls the page to the top.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_preferences_page_scroll_to_top(AdwPreferencesPage *self);

G_END_DECLS

#endif /* __ADW_ADW_PREFERENCES_PAGE_H__ */
