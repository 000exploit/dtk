/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkSymbolicPaintable interface, source-compatible with GTK 4.24.
 *
 * The default implementations fall back to GdkPaintable::snapshot, and pad
 * the symbolic color array to at least five entries (foreground, error,
 * warning, success, accent) just like upstream GTK.
 */
#include "gtk-private.h"

#include <string.h>

G_DEFINE_INTERFACE(GtkSymbolicPaintable, gtk_symbolic_paintable, GDK_TYPE_PAINTABLE)

static void gtk_symbolic_paintable_default_snapshot_symbolic(GtkSymbolicPaintable *paintable,
							     GdkSnapshot *snapshot,
							     double width, double height,
							     const GdkRGBA *colors,
							     gsize n_colors)
{
	(void)colors;
	(void)n_colors;
	gdk_paintable_snapshot(GDK_PAINTABLE(paintable), snapshot, width, height);
}

static void gtk_symbolic_paintable_default_init(GtkSymbolicPaintableInterface *iface)
{
	iface->snapshot_symbolic = gtk_symbolic_paintable_default_snapshot_symbolic;
	iface->snapshot_with_weight = NULL;
}

static const GdkRGBA *pad_colors(GdkRGBA col[5], const GdkRGBA *colors, gsize n_colors)
{
	GdkRGBA defaults[5] = {
		{ 0.7450980392156863, 0.7450980392156863, 0.7450980392156863, 1.0 },
		{ 0.796887159533074, 0.0, 0.0, 1.0 },
		{ 0.9570458533607996, 0.47266346227206835, 0.2421911955443656, 1.0 },
		{ 0.3046921492332342, 0.6015716792553597, 0.023437857633325704, 1.0 },
		{ 0.208, 0.518, 0.894, 1.0 },
	};
	memcpy(col, defaults, sizeof(defaults));
	if (n_colors != 0 && colors)
		memcpy(col, colors, sizeof(GdkRGBA) * (n_colors < 5 ? n_colors : 5));
	return col;
}

void gtk_symbolic_paintable_snapshot_symbolic(GtkSymbolicPaintable *paintable,
					      GdkSnapshot *snapshot, double width,
					      double height, const GdkRGBA *colors,
					      gsize n_colors)
{
	g_return_if_fail(GTK_IS_SYMBOLIC_PAINTABLE(paintable));
	g_return_if_fail(snapshot != NULL);
	g_return_if_fail(colors != NULL || n_colors == 0);
	if (width <= 0.0 || height <= 0.0)
		return;
	GtkSymbolicPaintableInterface *iface = GTK_SYMBOLIC_PAINTABLE_GET_IFACE(paintable);
	if (!iface || !iface->snapshot_symbolic)
		return;
	GdkRGBA real_colors[5];
	const GdkRGBA *col = colors;
	gsize n_col = n_colors;
	if (n_colors < 5) {
		col = pad_colors(real_colors, colors, n_colors);
		n_col = 5;
	}
	iface->snapshot_symbolic(paintable, snapshot, width, height, col, n_col);
}

void gtk_symbolic_paintable_snapshot_with_weight(GtkSymbolicPaintable *paintable,
						 GdkSnapshot *snapshot, double width,
						 double height, const GdkRGBA *colors,
						 gsize n_colors, double weight)
{
	g_return_if_fail(GTK_IS_SYMBOLIC_PAINTABLE(paintable));
	g_return_if_fail(snapshot != NULL);
	g_return_if_fail(colors != NULL || n_colors == 0);
	g_return_if_fail(weight >= 1.0 && weight <= 1000.0);
	if (width <= 0.0 || height <= 0.0)
		return;
	GtkSymbolicPaintableInterface *iface = GTK_SYMBOLIC_PAINTABLE_GET_IFACE(paintable);
	if (!iface)
		return;
	GdkRGBA real_colors[5];
	const GdkRGBA *col = colors;
	gsize n_col = n_colors;
	if (n_colors < 5) {
		col = pad_colors(real_colors, colors, n_colors);
		n_col = 5;
	}
	if (iface->snapshot_with_weight)
		iface->snapshot_with_weight(paintable, snapshot, width, height, col, n_col,
					    weight);
	else if (iface->snapshot_symbolic)
		iface->snapshot_symbolic(paintable, snapshot, width, height, col, n_col);
}
