/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwApplication. */
#ifndef __ADW_APPLICATION_H__
#define __ADW_APPLICATION_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-style-manager.h"

/**
 * SECTION:adw-application
 * @title: AdwApplication
 * @short_description: Application subclass initializing Adwaita
 *
 * Application subclass initializing Adwaita.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_APPLICATION:
 *
 * Gets the #GType of #AdwApplication.
 *
 * Since: 1.0
 */
#define ADW_TYPE_APPLICATION (adw_application_get_type())
/**
 * adw_application_get_type:
 *
 * Returns the #GType of #AdwApplication.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_application_get_type(void);
/**
 * AdwApplication:
 *
 * A #GtkApplication subclass that initializes Adwaita styling and exposes
 * the style manager.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(AdwApplication, adw_application, ADW, APPLICATION, GtkApplication)

/**
 * AdwApplicationClass:
 * @parent_class: the parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwApplication.
 *
 * Since: 1.0
 */
struct _AdwApplicationClass {
	GtkApplicationClass parent_class;

	gpointer padding[4];
};

/**
 * adw_application_new:
 * @application_id: (nullable): the application ID
 * @flags: the application flags
 *
 * Creates a new #AdwApplication.
 *
 * Returns: (transfer full): the new application
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwApplication *
adw_application_new(const char *application_id, GApplicationFlags flags)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_application_get_style_manager:
 * @self: an #AdwApplication
 *
 * Gets the style manager for @self.
 *
 * Returns: (transfer none): the #AdwStyleManager
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwStyleManager *
adw_application_get_style_manager(AdwApplication *self);

G_END_DECLS

#endif /* __ADW_APPLICATION_H__ */
