/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwStatusPage empty-state widget. */
#ifndef __ADW_STATUS_PAGE_H__
#define __ADW_STATUS_PAGE_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-status-page
 * @title: AdwStatusPage
 * @short_description: Empty-state placeholder page
 *
 * Empty-state placeholder page.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_STATUS_PAGE:
 *
 * Gets the #GType of #AdwStatusPage.
 *
 * Since: 1.0
 */
#define ADW_TYPE_STATUS_PAGE (adw_status_page_get_type())
/**
 * adw_status_page_get_type:
 *
 * Returns the #GType of #AdwStatusPage.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_status_page_get_type(void);
/**
 * AdwStatusPage:
 *
 * A page for empty or error states with an icon, title, description and an
 * optional child widget. CSS node name is `statuspage`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwStatusPage, adw_status_page, ADW, STATUS_PAGE, GtkWidget)

/**
 * adw_status_page_new:
 *
 * Creates a new #AdwStatusPage.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_status_page_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_status_page_get_icon_name:
 * @self: an #AdwStatusPage
 *
 * Gets the icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_status_page_get_icon_name(AdwStatusPage *self);
/**
 * adw_status_page_set_icon_name:
 * @self: an #AdwStatusPage
 * @icon_name: (nullable): the icon name
 *
 * Sets the icon name and clears any paintable.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_status_page_set_icon_name(AdwStatusPage *self,
						       const char *icon_name);
/**
 * adw_status_page_get_paintable:
 * @self: an #AdwStatusPage
 *
 * Gets the icon paintable.
 *
 * Returns: (transfer none) (nullable): the #GdkPaintable
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GdkPaintable *adw_status_page_get_paintable(AdwStatusPage *self);
/**
 * adw_status_page_set_paintable:
 * @self: an #AdwStatusPage
 * @paintable: (nullable): a #GdkPaintable
 *
 * Sets the icon paintable and clears any icon name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_status_page_set_paintable(AdwStatusPage *self,
							GdkPaintable *paintable);
/**
 * adw_status_page_get_title:
 * @self: an #AdwStatusPage
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_status_page_get_title(AdwStatusPage *self);
/**
 * adw_status_page_set_title:
 * @self: an #AdwStatusPage
 * @title: (nullable): the title
 *
 * Sets the title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_status_page_set_title(AdwStatusPage *self, const char *title);
/**
 * adw_status_page_get_description:
 * @self: an #AdwStatusPage
 *
 * Gets the description.
 *
 * Returns: (transfer none): the description
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_status_page_get_description(AdwStatusPage *self);
/**
 * adw_status_page_set_description:
 * @self: an #AdwStatusPage
 * @description: (nullable): the description
 *
 * Sets the description.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_status_page_set_description(AdwStatusPage *self,
							  const char *description);
/**
 * adw_status_page_get_child:
 * @self: an #AdwStatusPage
 *
 * Gets the child widget.
 *
 * Returns: (transfer none) (nullable): the child
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_status_page_get_child(AdwStatusPage *self);
/**
 * adw_status_page_set_child:
 * @self: an #AdwStatusPage
 * @child: (nullable): the child widget
 *
 * Sets the child widget displayed below the description.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_status_page_set_child(AdwStatusPage *self, GtkWidget *child);

G_END_DECLS

#endif /* __ADW_STATUS_PAGE_H__ */
