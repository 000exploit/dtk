/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkNative interface, source-compatible with GTK 4.24 gtk/gtknative.h
 * (original upstream interface design by Matthias Clasen;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtknative.h).
 */
#ifndef __GTK_NATIVE_H__
#define __GTK_NATIVE_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtknative
 * @title: Native
 * @short_description: Interface for widgets with their own surface
 *
 * #GtkNative is an interface for widgets that have their own #GdkSurface and
 * #GskRenderer. #GtkWindow implements it by default. Every widget that is not
 * itself a native is contained in one, retrievable with
 * gtk_widget_get_native().
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_NATIVE:
 *
 * Gets the #GType of #GtkNative.
 *
 * Since: 4.0
 */
#define GTK_TYPE_NATIVE (gtk_native_get_type())
/**
 * gtk_native_get_type:
 *
 * Returns the #GType identifier for #GtkNative.
 *
 * Returns: the #GType of #GtkNative
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_native_get_type(void);

/**
 * GtkNative:
 *
 * Interface for native widgets with their own surface.
 *
 * Since: 4.0
 */
G_DECLARE_INTERFACE(GtkNative, gtk_native, GTK, NATIVE, GtkWidget)

/**
 * gtk_native_realize:
 * @self: the instance
 *
 * Realizes the native @self.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_native_realize(GtkNative *self);
/**
 * gtk_native_unrealize:
 * @self: the instance
 *
 * Unrealizes the native @self.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_native_unrealize(GtkNative *self);
/**
 * gtk_native_get_for_surface:
 * @surface: a #GdkSurface
 *
 * Returns the native widget associated with @surface.
 *
 * Returns: (transfer none) (nullable) the native widget
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkNative *gtk_native_get_for_surface(GdkSurface *surface);
/**
 * gtk_native_get_surface:
 * @self: the instance
 *
 * Returns the #GdkSurface of @self.
 *
 * Returns: (transfer none) (nullable) the #GdkSurface
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkSurface *gtk_native_get_surface(GtkNative *self);
/**
 * gtk_native_get_renderer:
 * @self: the instance
 *
 * Returns the #GskRenderer of @self.
 *
 * Returns: (transfer none) (nullable) the #GskRenderer
 *
 * Since: 4.24
 */
DTK_PUBLIC GskRenderer *gtk_native_get_renderer(GtkNative *self);
/**
 * gtk_native_get_surface_transform:
 * @self: the instance
 * @x: (out) the x coordinate
 * @y: (out) the y coordinate
 *
 * Stores the surface transform offsets of @self.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_native_get_surface_transform(GtkNative *self, double *x, double *y);

G_END_DECLS

#endif /* __GTK_NATIVE_H__ */
