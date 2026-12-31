/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkPicture image display widget. */
#ifndef __GTK_PICTURE_H__
#define __GTK_PICTURE_H__

#include <gtk/gtkwidget.h>
#include <gdk/gdkpaintable.h>
#include <gio/gio.h>

/**
 * SECTION:gtkpicture
 * @title: Picture
 * @short_description: Widget displaying a paintable with content-fit modes
 *
 * #GtkPicture displays a #GdkPaintable, loading PNG files into a
 * #GdkTexture. Unlike #GtkImage it supports fill, contain, cover and
 * scale-down content fitting and can shrink below its natural size.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_PICTURE:
 *
 * Gets the #GType of #GtkPicture.
 *
 * Since: 4.0
 */
#define GTK_TYPE_PICTURE (gtk_picture_get_type())
/**
 * gtk_picture_get_type:
 *
 * Returns the #GType identifier for #GtkPicture.
 *
 * Returns: the #GType of #GtkPicture
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_picture_get_type(void);
/**
 * GtkPicture:
 *
 * Widget displaying a #GdkPaintable with content-fit scaling.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkPicture, gtk_picture, GTK, PICTURE, GtkWidget)

/**
 * gtk_picture_new:
 *
 * Creates a new empty #GtkPicture.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_picture_new(void);
/**
 * gtk_picture_new_for_paintable:
 * @paintable: (nullable): a #GdkPaintable
 *
 * Creates a #GtkPicture displaying @paintable.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_picture_new_for_paintable(GdkPaintable *paintable);
/**
 * gtk_picture_new_for_file:
 * @file: (nullable): a #GFile
 *
 * Creates a #GtkPicture loading @file.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_picture_new_for_file(GFile *file);
/**
 * gtk_picture_new_for_filename:
 * @filename: (nullable): a file path
 *
 * Creates a #GtkPicture loading @filename.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_picture_new_for_filename(const char *filename);
/**
 * gtk_picture_new_for_resource:
 * @resource_path: the resource path
 *
 * Creates a #GtkPicture loading a resource.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_picture_new_for_resource(const char *resource_path);
/**
 * gtk_picture_set_paintable:
 * @self: a #GtkPicture
 * @paintable: (nullable): a #GdkPaintable
 *
 * Sets the paintable and clears any file.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_paintable(GtkPicture *self, GdkPaintable *paintable);
/**
 * gtk_picture_get_paintable:
 * @self: a #GtkPicture
 *
 * Returns the paintable of @self.
 *
 * Returns: (transfer none) (nullable): the #GdkPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPaintable *gtk_picture_get_paintable(GtkPicture *self);
/**
 * gtk_picture_set_file:
 * @self: a #GtkPicture
 * @file: (nullable): a #GFile
 *
 * Loads @file into a texture paintable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_file(GtkPicture *self, GFile *file);
/**
 * gtk_picture_get_file:
 * @self: a #GtkPicture
 *
 * Returns the file of @self.
 *
 * Returns: (transfer none) (nullable): the #GFile
 *
 * Since: 4.0
 */
DTK_PUBLIC GFile *gtk_picture_get_file(GtkPicture *self);
/**
 * gtk_picture_set_filename:
 * @self: a #GtkPicture
 * @filename: (nullable): a file path
 *
 * Loads the file at @filename.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_filename(GtkPicture *self, const char *filename);
/**
 * gtk_picture_set_resource:
 * @self: a #GtkPicture
 * @resource_path: the resource path
 *
 * Loads a registered GResource into a texture paintable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_resource(GtkPicture *self, const char *resource_path);
/**
 * gtk_picture_set_keep_aspect_ratio:
 * @self: a #GtkPicture
 * @keep_aspect_ratio: whether to preserve aspect ratio
 *
 * Compatibility setter for #GtkPicture:content-fit.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_keep_aspect_ratio(GtkPicture *self,
						  gboolean keep_aspect_ratio);
/**
 * gtk_picture_get_keep_aspect_ratio:
 * @self: a #GtkPicture
 *
 * Returns whether aspect ratio preservation is enabled.
 *
 * Returns: %TRUE unless content-fit is %GTK_CONTENT_FIT_FILL
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_picture_get_keep_aspect_ratio(GtkPicture *self);
/**
 * gtk_picture_set_can_shrink:
 * @self: a #GtkPicture
 * @can_shrink: whether content can shrink below natural size
 *
 * Sets whether @self can shrink below its content size.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_can_shrink(GtkPicture *self, gboolean can_shrink);
/**
 * gtk_picture_get_can_shrink:
 * @self: a #GtkPicture
 *
 * Returns whether @self can shrink.
 *
 * Returns: %TRUE if shrinking is allowed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_picture_get_can_shrink(GtkPicture *self);
/**
 * gtk_picture_set_content_fit:
 * @self: a #GtkPicture
 * @content_fit: the #GtkContentFit
 *
 * Sets the content fitting mode.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_picture_set_content_fit(GtkPicture *self, GtkContentFit content_fit);
/**
 * gtk_picture_get_content_fit:
 * @self: a #GtkPicture
 *
 * Returns the content fitting mode.
 *
 * Returns: the #GtkContentFit
 *
 * Since: 4.8
 */
DTK_PUBLIC GtkContentFit gtk_picture_get_content_fit(GtkPicture *self);
/**
 * gtk_picture_set_isolate_contents:
 * @self: a #GtkPicture
 * @isolate_contents: whether to isolate contents
 *
 * Stores the isolate-contents flag.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_picture_set_isolate_contents(GtkPicture *self,
						 gboolean isolate_contents);
/**
 * gtk_picture_get_isolate_contents:
 * @self: a #GtkPicture
 *
 * Returns the isolate-contents flag.
 *
 * Returns: %TRUE if contents are isolated
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gtk_picture_get_isolate_contents(GtkPicture *self);
/**
 * gtk_picture_set_alternative_text:
 * @self: a #GtkPicture
 * @alternative_text: (nullable): the alternative text
 *
 * Sets alternative text for accessibility.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_picture_set_alternative_text(GtkPicture *self,
						 const char *alternative_text);
/**
 * gtk_picture_get_alternative_text:
 * @self: a #GtkPicture
 *
 * Returns the alternative text.
 *
 * Returns: (transfer none) (nullable): the text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_picture_get_alternative_text(GtkPicture *self);

G_END_DECLS

#endif /* __GTK_PICTURE_H__ */
