/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK symbolic paintable interface, source-compatible with GTK 4.24
 * gtk/gtksymbolicpaintable.h (original API design by Benjamin Otte, 2021;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtksymbolicpaintable.h).
 */
#ifndef __GTK_SYMBOLIC_PAINTABLE_H__
#define __GTK_SYMBOLIC_PAINTABLE_H__

#if !defined (__GTK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gtk/gtk.h> can be included directly."
#endif

#include <gtk/gtktypes.h>

G_BEGIN_DECLS

/**
 * SECTION:gtksymbolicpaintable
 * @title: Symbolic Paintable
 * @short_description: An interface for paintable content with symbolic colors
 *
 * #GtkSymbolicPaintable is implemented by #GdkPaintable implementations that
 * support symbolic colors. At least five colors are passed when snapshotting
 * symbolically: foreground, error, warning, success and accent, in that order.
 * More colors may be added in the future.
 *
 * Since: 4.6
 */

/**
 * GTK_TYPE_SYMBOLIC_PAINTABLE:
 *
 * Gets the #GType of #GtkSymbolicPaintable.
 *
 * Since: 4.6
 */
#define GTK_TYPE_SYMBOLIC_PAINTABLE (gtk_symbolic_paintable_get_type())

DTK_PUBLIC GType gtk_symbolic_paintable_get_type(void);
G_DECLARE_INTERFACE(GtkSymbolicPaintable, gtk_symbolic_paintable, GTK, SYMBOLIC_PAINTABLE,
		    GdkPaintable)

/**
 * GtkSymbolicPaintableInterface:
 * @snapshot_symbolic: Snapshot the paintable using the given colors.
 *   If this function is not implemented, [vfunc@Gdk.Paintable.snapshot]
 *   will be called.
 * @snapshot_with_weight: Like @snapshot_symbolic, but additionally takes
 *   a font weight argument.
 *
 * The list of virtual functions for the #GtkSymbolicPaintable interface.
 * No function must be implemented, default implementations exist for each one.
 *
 * Since: 4.6
 */
struct _GtkSymbolicPaintableInterface {
	/*< private >*/
	GTypeInterface g_iface;

	/*< public >*/
	void (*snapshot_symbolic)(GtkSymbolicPaintable *paintable, GdkSnapshot *snapshot,
				  double width, double height, const GdkRGBA *colors,
				  gsize n_colors);
	void (*snapshot_with_weight)(GtkSymbolicPaintable *paintable, GdkSnapshot *snapshot,
				     double width, double height, const GdkRGBA *colors,
				     gsize n_colors, double weight);
};

/**
 * gtk_symbolic_paintable_snapshot_symbolic:
 * @paintable: a #GtkSymbolicPaintable
 * @snapshot: a #GdkSnapshot to snapshot to
 * @width: width to snapshot in
 * @height: height to snapshot in
 * @colors: (array length=n_colors): a pointer to an array of colors
 * @n_colors: the number of colors
 *
 * Snapshots the paintable with the given colors.
 *
 * If less than 5 colors are provided, GTK pads the array with default colors.
 *
 * Since: 4.6
 */
DTK_PUBLIC void gtk_symbolic_paintable_snapshot_symbolic(
	GtkSymbolicPaintable *paintable, GdkSnapshot *snapshot, double width, double height,
	const GdkRGBA *colors, gsize n_colors);

/**
 * gtk_symbolic_paintable_snapshot_with_weight:
 * @paintable: a #GtkSymbolicPaintable
 * @snapshot: a #GdkSnapshot to snapshot to
 * @width: width to snapshot in
 * @height: height to snapshot in
 * @colors: (array length=n_colors): a pointer to an array of colors
 * @n_colors: the number of colors
 * @weight: the font weight to use, from 1 to 1000, with default 400
 *
 * Snapshots the paintable with the given colors and weight.
 *
 * If less than 5 colors are provided, GTK pads the array with default colors.
 * If the implementation does not override `snapshot_with_weight`, the call
 * falls back to `snapshot_symbolic`.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_symbolic_paintable_snapshot_with_weight(
	GtkSymbolicPaintable *paintable, GdkSnapshot *snapshot, double width, double height,
	const GdkRGBA *colors, gsize n_colors, double weight);

G_END_DECLS

#endif /* __GTK_SYMBOLIC_PAINTABLE_H__ */
