/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwWindowTitle widget. */
#ifndef __ADW_WINDOW_TITLE_H__
#define __ADW_WINDOW_TITLE_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-window-title
 * @title: AdwWindowTitle
 * @short_description: Window title with subtitle widget
 *
 * Window title with subtitle widget.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_WINDOW_TITLE:
 *
 * Gets the #GType of #AdwWindowTitle.
 *
 * Since: 1.0
 */
#define ADW_TYPE_WINDOW_TITLE (adw_window_title_get_type())
/**
 * adw_window_title_get_type:
 *
 * Returns the #GType of #AdwWindowTitle.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_window_title_get_type(void);
/**
 * AdwWindowTitle:
 *
 * A title and optional subtitle widget. CSS node name is `windowtitle`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwWindowTitle, adw_window_title, ADW, WINDOW_TITLE, GtkWidget)

/**
 * adw_window_title_new:
 * @title: the title
 * @subtitle: (nullable): the subtitle
 *
 * Creates a new #AdwWindowTitle.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_window_title_new(const char *title,
						     const char *subtitle)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_window_title_get_title:
 * @self: an #AdwWindowTitle
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_window_title_get_title(AdwWindowTitle *self);
/**
 * adw_window_title_set_title:
 * @self: an #AdwWindowTitle
 * @title: the title
 *
 * Sets the title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_window_title_set_title(AdwWindowTitle *self,
						     const char *title);
/**
 * adw_window_title_get_subtitle:
 * @self: an #AdwWindowTitle
 *
 * Gets the subtitle.
 *
 * Returns: (transfer none) (nullable): the subtitle
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_window_title_get_subtitle(AdwWindowTitle *self);
/**
 * adw_window_title_set_subtitle:
 * @self: an #AdwWindowTitle
 * @subtitle: (nullable): the subtitle
 *
 * Sets the subtitle.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_window_title_set_subtitle(AdwWindowTitle *self,
							const char *subtitle);

G_END_DECLS

#endif /* __ADW_WINDOW_TITLE_H__ */
