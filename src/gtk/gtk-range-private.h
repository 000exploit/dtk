/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkRange/GtkScale shared private state and helpers. */
#ifndef DTK_GTK_RANGE_PRIVATE_H
#define DTK_GTK_RANGE_PRIVATE_H

#include "gtk-private.h"
#include "gtk-widgets-private.h"

G_BEGIN_DECLS

typedef struct {
	GtkOrientation orientation;
	GtkAdjustment *adjustment;
	gulong value_changed_handler;
	gboolean inverted;
	gboolean flippable;
	gboolean slider_size_fixed;
	double fill_level;
	gboolean show_fill_level;
	gboolean restrict_to_fill_level;
	int round_digits;
	gboolean dragging;
} GtkRangePrivate;

static inline GtkRangePrivate *dtk_range_priv(GtkRange *range)
{
	return g_type_instance_get_private((GTypeInstance *)range, GTK_TYPE_RANGE);
}

G_GNUC_INTERNAL void dtk_range_paint_slider(GtkWidget *widget, GtkSnapshot *snapshot);

G_END_DECLS

#endif /* DTK_GTK_RANGE_PRIVATE_H */
