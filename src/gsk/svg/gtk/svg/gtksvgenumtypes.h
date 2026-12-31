/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Generated-style enumeration type declarations for the native SVG support.
 * The declarations mirror the upstream GTK 4.24 gtk/svg/gtksvgenumtypes.h
 * interface (https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/svg/gtksvgenumtypes.h);
 * DTK generates the GType values in src/svg/gtksvgenumtypes.c.
 */
#ifndef __GTK_SVG_ENUM_TYPES_H__
#define __GTK_SVG_ENUM_TYPES_H__

#if !defined (__GTK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gtk/gtk.h> can be included directly."
#endif

#include <glib-object.h>
#include <gdk/gdktypes.h>

/**
 * SECTION:gtksvgenumtypes
 * @title: SVG Enumeration Types
 * @short_description: GType declarations for SVG enumerations
 *
 * GType identifiers for the #GtkSvgFeatures and #GtkSvgError enumerations.
 *
 * Since: 4.22
 */

G_BEGIN_DECLS

/* enumerations from "gtksvg.h" */
/**
 * GTK_TYPE_SVG_FEATURES:
 *
 * Gets the #GType of #GtkSvgFeatures.
 *
 * Since: 4.22
 */
#define GTK_TYPE_SVG_FEATURES (gtk_svg_features_get_type())
/**
 * gtk_svg_features_get_type:
 *
 * Returns the #GType identifier for #GtkSvgFeatures.
 *
 * Returns: the #GType of #GtkSvgFeatures
 *
 * Since: 4.22
 */
DTK_PUBLIC GType gtk_svg_features_get_type(void);
/**
 * GTK_TYPE_SVG_ERROR:
 *
 * Gets the #GType of #GtkSvgError.
 *
 * Since: 4.22
 */
#define GTK_TYPE_SVG_ERROR (gtk_svg_error_get_type())
/**
 * gtk_svg_error_get_type:
 *
 * Returns the #GType identifier for #GtkSvgError.
 *
 * Returns: the #GType of #GtkSvgError
 *
 * Since: 4.22
 */
DTK_PUBLIC GType gtk_svg_error_get_type(void);

G_END_DECLS

#endif /* __GTK_SVG_ENUM_TYPES_H__ */
