/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwAvatar widget. */
#ifndef __ADW_AVATAR_H__
#define __ADW_AVATAR_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-avatar
 * @title: AdwAvatar
 * @short_description: Circular avatar widget
 *
 * Circular avatar widget.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_AVATAR:
 *
 * Gets the #GType of #AdwAvatar.
 *
 * Since: 1.0
 */
#define ADW_TYPE_AVATAR (adw_avatar_get_type())
/**
 * adw_avatar_get_type:
 *
 * Returns the #GType of #AdwAvatar.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_avatar_get_type(void);
/**
 * AdwAvatar:
 *
 * A circular avatar showing a custom image, generated initials or a
 * fallback icon. CSS node name is `avatar`.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwAvatar, adw_avatar, ADW, AVATAR, GtkWidget)

/**
 * adw_avatar_new:
 * @size: the size in pixels
 * @text: (nullable): the text used for initials and color generation
 * @show_initials: whether to show initials instead of the fallback icon
 *
 * Creates a new #AdwAvatar.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_avatar_new(int size, const char *text,
					       gboolean show_initials) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_avatar_get_icon_name:
 * @self: an #AdwAvatar
 *
 * Gets the fallback icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_avatar_get_icon_name(AdwAvatar *self);
/**
 * adw_avatar_set_icon_name:
 * @self: an #AdwAvatar
 * @icon_name: (nullable): the fallback icon name
 *
 * Sets the fallback icon name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_avatar_set_icon_name(AdwAvatar *self, const char *icon_name);
/**
 * adw_avatar_get_text:
 * @self: an #AdwAvatar
 *
 * Gets the text used for initials and color generation.
 *
 * Returns: (transfer none): the text
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_avatar_get_text(AdwAvatar *self);
/**
 * adw_avatar_set_text:
 * @self: an #AdwAvatar
 * @text: (nullable): the text
 *
 * Sets the text used for initials and color generation.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_avatar_set_text(AdwAvatar *self, const char *text);
/**
 * adw_avatar_get_show_initials:
 * @self: an #AdwAvatar
 *
 * Gets whether initials are shown instead of the fallback icon.
 *
 * Returns: %TRUE if initials are shown
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_avatar_get_show_initials(AdwAvatar *self);
/**
 * adw_avatar_set_show_initials:
 * @self: an #AdwAvatar
 * @show_initials: whether to show initials
 *
 * Sets whether initials are shown instead of the fallback icon.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_avatar_set_show_initials(AdwAvatar *self,
						       gboolean show_initials);
/**
 * adw_avatar_get_custom_image:
 * @self: an #AdwAvatar
 *
 * Gets the custom image.
 *
 * Returns: (transfer none) (nullable): the #GdkPaintable
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GdkPaintable *adw_avatar_get_custom_image(AdwAvatar *self);
/**
 * adw_avatar_set_custom_image:
 * @self: an #AdwAvatar
 * @custom_image: (nullable): a #GdkPaintable
 *
 * Sets a custom image.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_avatar_set_custom_image(AdwAvatar *self,
						      GdkPaintable *custom_image);
/**
 * adw_avatar_get_size:
 * @self: an #AdwAvatar
 *
 * Gets the avatar size in pixels.
 *
 * Returns: the size
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL int adw_avatar_get_size(AdwAvatar *self);
/**
 * adw_avatar_set_size:
 * @self: an #AdwAvatar
 * @size: the size in pixels
 *
 * Sets the avatar size in pixels.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_avatar_set_size(AdwAvatar *self, int size);
/**
 * adw_avatar_draw_to_texture:
 * @self: an #AdwAvatar
 * @scale_factor: the scale factor
 *
 * Renders @self into a #GdkTexture. DTK renders the circular background and
 * fallback color; text initials are approximated with a simple glyph.
 *
 * Returns: (transfer full): a new #GdkTexture
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GdkTexture *adw_avatar_draw_to_texture(AdwAvatar *self,
							    int scale_factor)
	G_GNUC_WARN_UNUSED_RESULT;

G_END_DECLS

#endif /* __ADW_AVATAR_H__ */
