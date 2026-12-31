/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK icon subsystem internal helpers shared by GtkIconTheme,
 * GtkIconPaintable, GtkImage, GtkButton, GtkMenuButton and GtkModelButton.
 */
#ifndef DTK_ICON_PRIVATE_H
#define DTK_ICON_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

/* Construct a paintable for a GResource path (e.g. "/app/icons/scalable/actions/foo-symbolic.svg"). */
GtkIconPaintable *_dtk_icon_paintable_new_for_resource(const char *resource_path,
						       const char *icon_name, int size,
						       int scale);
/* Construct the built-in "image-missing" placeholder paintable. */
GtkIconPaintable *_dtk_icon_paintable_new_builtin_missing(int size, int scale);
void dtk_icon_paintable_set_icon_name_internal(GtkIconPaintable *self, const char *icon_name);

/* Fill foreground, error, warning, success and accent colors from widget CSS. */
void dtk_icon_get_symbolic_colors(GtkWidget *widget, GdkRGBA colors[5]);
/* Snapshot a paintable the way GTK widgets do (symbolic colors + weight). */
void dtk_icon_snapshot_widget(GtkWidget *widget, GtkSnapshot *snapshot, GdkPaintable *paintable,
			      double width, double height);
/* Look up an icon in the theme of widget's display. Returns a new reference. */
GtkIconPaintable *dtk_icon_theme_lookup_for_widget(GtkWidget *widget, const char *icon_name,
						   int size, GtkIconLookupFlags flags);
/* Look up and snapshot a named icon at (x, y) with the given size. */
void dtk_icon_snapshot_named(GtkWidget *widget, GtkSnapshot *snapshot, const char *icon_name,
			     float x, float y, double width, double height);

G_END_DECLS

#endif /* DTK_ICON_PRIVATE_H */
