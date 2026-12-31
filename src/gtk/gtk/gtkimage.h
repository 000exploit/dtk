/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkImage widget. */
#ifndef __GTK_IMAGE_H__
#define __GTK_IMAGE_H__

#include <gtk/gtkwidget.h>
#include <gdk/gdkpaintable.h>

/**
 * SECTION:gtkimage
 * @title: Image
 * @short_description: Widget displaying a paintable image
 *
 * #GtkImage displays a #GdkPaintable (a #GdkTexture loaded from a PNG file,
 * a #GtkSvg, or an icon looked up in the #GtkIconTheme) scaled to fit its
 * allocation while preserving aspect ratio.
 *
 * Named icons are resolved through the icon theme associated with the
 * widget's display. Their size is controlled by the "pixel-size" property,
 * the "icon-size" property style classes and the `-gtk-icon-size` CSS
 * property; symbolic icons are recolored with the widget's foreground color
 * and the theme's status colors.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_IMAGE:
 *
 * Gets the #GType of #GtkImage.
 *
 * Since: 4.0
 */
#define GTK_TYPE_IMAGE (gtk_image_get_type())
/**
 * gtk_image_get_type:
 *
 * Returns the #GType identifier for #GtkImage.
 *
 * Returns: the #GType of #GtkImage
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_image_get_type(void);
/**
 * GtkImage:
 *
 * Widget displaying a #GdkPaintable.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkImage, gtk_image, GTK, IMAGE, GtkWidget)

/**
 * gtk_image_new:
 *
 * Creates a new empty #GtkImage.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_image_new(void);
/**
 * gtk_image_new_from_file:
 * @filename: the path of a PNG file
 *
 * Creates a #GtkImage displaying the PNG file at @filename. If loading
 * fails, an empty image is returned.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_image_new_from_file(const char *filename);
/**
 * gtk_image_new_from_paintable:
 * @paintable: (nullable) a #GdkPaintable
 *
 * Creates a #GtkImage displaying @paintable.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_image_new_from_paintable(GdkPaintable *paintable);
/**
 * gtk_image_new_from_icon_name:
 * @icon_name: (nullable) the icon name
 *
 * Creates a #GtkImage displaying the icon @icon_name from the current icon
 * theme. If the icon name is not known, a "missing icon" icon is displayed.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_image_new_from_icon_name(const char *icon_name);

/**
 * gtk_image_new_from_gicon:
 * @icon: a #GIcon
 *
 * Creates a #GtkImage displaying the icon represented by @icon.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_image_new_from_gicon(GIcon *icon);

/**
 * gtk_image_new_from_resource:
 * @resource_path: the resource path of a PNG or SVG file
 *
 * Creates a #GtkImage displaying the resource @resource_path. If loading
 * fails, an empty image is returned.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_image_new_from_resource(const char *resource_path);
/**
 * gtk_image_clear:
 * @image: a #GtkImage
 *
 * Clears the image contents.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_clear(GtkImage *image);
/**
 * gtk_image_set_from_file:
 * @image: a #GtkImage
 * @filename: (nullable) the path of a PNG or SVG file
 *
 * Sets the image from a file. On failure the image becomes empty.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_from_file(GtkImage *image, const char *filename);

/**
 * gtk_image_set_from_resource:
 * @image: a #GtkImage
 * @resource_path: (nullable) the resource path of a PNG or SVG file
 *
 * Sets the image from a resource. On failure the image becomes empty.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_from_resource(GtkImage *image, const char *resource_path);
/**
 * gtk_image_set_from_paintable:
 * @image: a #GtkImage
 * @paintable: (nullable) a #GdkPaintable
 *
 * Sets the image from @paintable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_from_paintable(GtkImage *image, GdkPaintable *paintable);
/**
 * gtk_image_set_from_icon_name:
 * @image: a #GtkImage
 * @icon_name: (nullable) the icon name
 *
 * Sets the image to display the icon @icon_name from the current icon theme.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_from_icon_name(GtkImage *image, const char *icon_name);

/**
 * gtk_image_set_from_gicon:
 * @image: a #GtkImage
 * @icon: (nullable) a #GIcon
 *
 * Sets the image to display the icon represented by @icon.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_from_gicon(GtkImage *image, GIcon *icon);
/**
 * gtk_image_set_pixel_size:
 * @image: a #GtkImage
 * @pixel_size: the pixel size, or -1 to use the intrinsic size
 *
 * Sets the size in pixels at which icons or paintables are requested.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_pixel_size(GtkImage *image, int pixel_size);
/**
 * gtk_image_get_pixel_size:
 * @image: a #GtkImage
 *
 * Returns the pixel size of @image, or -1.
 *
 * Returns: the pixel size
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_image_get_pixel_size(GtkImage *image);
/**
 * gtk_image_set_icon_size:
 * @image: a #GtkImage
 * @icon_size: the #GtkIconSize
 *
 * Sets the icon size fallback used when no explicit pixel size is set.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_image_set_icon_size(GtkImage *image, GtkIconSize icon_size);
/**
 * gtk_image_get_icon_size:
 * @image: a #GtkImage
 *
 * Returns the icon size of @image.
 *
 * Returns: the #GtkIconSize
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIconSize gtk_image_get_icon_size(GtkImage *image);
/**
 * gtk_image_get_storage_type:
 * @image: a #GtkImage
 *
 * Returns how @image stores its contents.
 *
 * Returns: the #GtkImageType
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkImageType gtk_image_get_storage_type(GtkImage *image);
/**
 * gtk_image_get_paintable:
 * @image: a #GtkImage
 *
 * Returns the paintable displayed by @image, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPaintable *gtk_image_get_paintable(GtkImage *image);
/**
 * gtk_image_get_icon_name:
 * @image: a #GtkImage
 *
 * Returns the icon name of @image, or %NULL.
 *
 * Returns: (transfer none) (nullable) the icon name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_image_get_icon_name(GtkImage *image);

/**
 * gtk_image_get_gicon:
 * @image: a #GtkImage
 *
 * Gets the #GIcon being displayed by @image.
 *
 * The storage type of the image must be %GTK_IMAGE_EMPTY or
 * %GTK_IMAGE_GICON.
 *
 * Returns: (transfer none) (nullable) the #GIcon
 *
 * Since: 4.0
 */
DTK_PUBLIC GIcon *gtk_image_get_gicon(GtkImage *image);

G_END_DECLS

#endif /* __GTK_IMAGE_H__ */
