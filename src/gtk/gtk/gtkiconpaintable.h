/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkIconPaintable, source-compatible with GTK 4.24
 * gtk/gtkiconpaintable.h (original API design by Red Hat, 2002-2003;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtkiconpaintable.h).
 */
#ifndef __GTK_ICON_PAINTABLE_H__
#define __GTK_ICON_PAINTABLE_H__

#if !defined (__GTK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gtk/gtk.h> can be included directly."
#endif

#include <gdk/gdk.h>
#include <gtk/gtkenums.h>

G_BEGIN_DECLS

/**
 * SECTION:gtkiconpaintable
 * @title: Icon Paintable
 * @short_description: An icon loaded from an icon theme or a file
 *
 * #GtkIconPaintable contains information found when looking up an icon in
 * a #GtkIconTheme or loading it from a file. It implements #GdkPaintable
 * and #GtkSymbolicPaintable; SVG icons are rendered natively through
 * #GtkSvg and PNG icons through #GdkTexture. Symbolic icons are recolored
 * with the foreground and status colors passed to the symbolic paintable
 * snapshot API.
 */

/**
 * GTK_TYPE_ICON_PAINTABLE:
 *
 * Gets the #GType of #GtkIconPaintable.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ICON_PAINTABLE (gtk_icon_paintable_get_type())

/**
 * gtk_icon_paintable_get_type:
 *
 * Returns the #GType identifier for #GtkIconPaintable.
 *
 * Returns: the #GType of #GtkIconPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_icon_paintable_get_type(void);
/**
 * GtkIconPaintable:
 *
 * An icon loaded from an icon theme or a file.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkIconPaintable, gtk_icon_paintable, GTK, ICON_PAINTABLE, GObject)

/**
 * gtk_icon_paintable_new_for_file:
 * @file: a #GFile
 * @size: desired icon size, in application pixels
 * @scale: the desired scale
 *
 * Creates a #GtkIconPaintable for a file with a given size and scale.
 *
 * The icon can then be rendered by using it as a #GdkPaintable.
 *
 * Returns: (transfer full): a new #GtkIconPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIconPaintable *gtk_icon_paintable_new_for_file(GFile *file, int size, int scale);

/**
 * gtk_icon_paintable_get_file:
 * @self: a #GtkIconPaintable
 *
 * Gets the #GFile that was used to load the icon.
 *
 * Returns %NULL if the icon was not loaded from a file.
 *
 * Returns: (nullable) (transfer full): the #GFile for the icon
 *
 * Since: 4.0
 */
DTK_PUBLIC GFile *gtk_icon_paintable_get_file(GtkIconPaintable *self);

/**
 * gtk_icon_paintable_get_icon_name:
 * @self: a #GtkIconPaintable
 *
 * Get the icon name being used for this icon.
 *
 * When an icon looked up in the icon theme was not available, the icon
 * theme may use fallback icons - either those specified to
 * gtk_icon_theme_lookup_icon() or the always-available "image-missing".
 * The icon chosen is returned by this function.
 *
 * If the icon was created without an icon theme, this function returns
 * %NULL.
 *
 * Returns: (nullable): the themed icon name, or %NULL if it is not a
 *   themed icon
 *
 * Deprecated since GTK 4.20; the corresponding properties remain available.
 */
DTK_PUBLIC const char *gtk_icon_paintable_get_icon_name(GtkIconPaintable *self);

/**
 * gtk_icon_paintable_is_symbolic:
 * @self: a #GtkIconPaintable
 *
 * Checks if the icon is symbolic or not.
 *
 * This currently uses only the file name and not the file contents for
 * determining this. This behaviour may change in the future.
 *
 * Returns: %TRUE if the icon is symbolic, %FALSE otherwise
 *
 * Deprecated since GTK 4.20; the corresponding properties remain available.
 */
DTK_PUBLIC gboolean gtk_icon_paintable_is_symbolic(GtkIconPaintable *self);

G_END_DECLS

#endif /* __GTK_ICON_PAINTABLE_H__ */
