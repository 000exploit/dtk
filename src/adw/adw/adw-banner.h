/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwBanner widget. */
#ifndef __ADW_BANNER_H__
#define __ADW_BANNER_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-enums.h"

/**
 * SECTION:adw-banner
 * @title: AdwBanner
 * @short_description: Revealable notification banner
 *
 * Revealable notification banner.
 */

G_BEGIN_DECLS

/**
 * AdwBannerButtonStyle:
 * @ADW_BANNER_BUTTON_DEFAULT: default styling
 * @ADW_BANNER_BUTTON_SUGGESTED: suggested-action styling
 *
 * Style of the banner button.
 *
 * Since: 1.7
 */
typedef enum {
	ADW_BANNER_BUTTON_DEFAULT,
	ADW_BANNER_BUTTON_SUGGESTED,
} AdwBannerButtonStyle;

/**
 * ADW_TYPE_BANNER:
 *
 * Gets the #GType of #AdwBanner.
 *
 * Since: 1.3
 */
#define ADW_TYPE_BANNER (adw_banner_get_type())
/**
 * adw_banner_get_type:
 *
 * Returns the #GType of #AdwBanner.
 *
 * Returns: the #GType
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 GType adw_banner_get_type(void);
/**
 * AdwBanner:
 *
 * A banner bar with a title and an optional action button. CSS node name
 * is `banner`.
 *
 * Since: 1.3
 */
G_DECLARE_FINAL_TYPE(AdwBanner, adw_banner, ADW, BANNER, GtkWidget)

/**
 * adw_banner_new:
 * @title: the banner title
 *
 * Creates a new #AdwBanner.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 GtkWidget *adw_banner_new(const char *title) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_banner_get_title:
 * @self: an #AdwBanner
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 const char *adw_banner_get_title(AdwBanner *self);
/**
 * adw_banner_set_title:
 * @self: an #AdwBanner
 * @title: the title
 *
 * Sets the title.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_banner_set_title(AdwBanner *self, const char *title);
/**
 * adw_banner_get_button_label:
 * @self: an #AdwBanner
 *
 * Gets the button label.
 *
 * Returns: (transfer none) (nullable): the button label
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 const char *adw_banner_get_button_label(AdwBanner *self);
/**
 * adw_banner_set_button_label:
 * @self: an #AdwBanner
 * @label: (nullable): the button label
 *
 * Sets the button label. The button is hidden when the label is empty.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_banner_set_button_label(AdwBanner *self, const char *label);
/**
 * adw_banner_get_revealed:
 * @self: an #AdwBanner
 *
 * Gets whether the banner is revealed.
 *
 * Returns: %TRUE if revealed
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 gboolean adw_banner_get_revealed(AdwBanner *self);
/**
 * adw_banner_set_revealed:
 * @self: an #AdwBanner
 * @revealed: whether to reveal the banner
 *
 * Sets whether the banner is revealed.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_banner_set_revealed(AdwBanner *self, gboolean revealed);
/**
 * adw_banner_get_use_markup:
 * @self: an #AdwBanner
 *
 * Gets whether the title is interpreted as markup.
 *
 * Returns: %TRUE if markup is used
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 gboolean adw_banner_get_use_markup(AdwBanner *self);
/**
 * adw_banner_set_use_markup:
 * @self: an #AdwBanner
 * @use_markup: whether to use markup
 *
 * Sets whether the title is interpreted as markup. DTK strips markup tags
 * for display because its label renderer is plain text.
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 void adw_banner_set_use_markup(AdwBanner *self, gboolean use_markup);
/**
 * adw_banner_get_button_style:
 * @self: an #AdwBanner
 *
 * Gets the button style.
 *
 * Returns: the #AdwBannerButtonStyle
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwBannerButtonStyle adw_banner_get_button_style(AdwBanner *self);
/**
 * adw_banner_set_button_style:
 * @self: an #AdwBanner
 * @style: the #AdwBannerButtonStyle
 *
 * Sets the button style.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_banner_set_button_style(AdwBanner *self,
						       AdwBannerButtonStyle style);

G_END_DECLS

#endif /* __ADW_BANNER_H__ */
