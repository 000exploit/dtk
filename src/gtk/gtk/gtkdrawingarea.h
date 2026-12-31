/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDrawingArea — source-compatible subset of GTK 4. */
#ifndef __GTK_DRAWING_AREA_H__
#define __GTK_DRAWING_AREA_H__

#include <gtk/gtkwidget.h>
#include <cairo.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_DRAWING_AREA:
 *
 * Gets the #GType of #GtkDrawingArea.
 *
 * Since: 4.0
 */
#define GTK_TYPE_DRAWING_AREA (gtk_drawing_area_get_type())

/**
 * gtk_drawing_area_get_type:
 *
 * Returns the #GType identifier for #GtkDrawingArea.
 *
 * Returns: the #GType of #GtkDrawingArea
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_drawing_area_get_type(void);

/**
 * GtkDrawingArea:
 *
 * A widget for custom drawing with a Cairo-compatible context.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkDrawingArea, gtk_drawing_area, GTK, DRAWING_AREA, GtkWidget)

/**
 * GtkDrawingAreaClass:
 * @parent_class: parent class
 * @resize: class handler for ::resize
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkDrawingArea.
 *
 * Since: 4.24
 */
struct _GtkDrawingAreaClass {
	GtkWidgetClass parent_class;

	void (*resize)(GtkDrawingArea *area, int width, int height);

	gpointer padding[8];
};

/**
 * GtkDrawingAreaDrawFunc:
 * @drawing_area: the #GtkDrawingArea to redraw
 * @cr: the context to draw to
 * @width: width of the area
 * @height: height of the area
 * @user_data: user data
 *
 * Callback invoked whenever the drawing area needs to be redrawn.
 *
 * Since: 4.0
 */
typedef void (*GtkDrawingAreaDrawFunc)(GtkDrawingArea *drawing_area, cairo_t *cr,
				       int width, int height, gpointer user_data);

DTK_PUBLIC GtkWidget *gtk_drawing_area_new(void);
DTK_PUBLIC void gtk_drawing_area_set_content_width(GtkDrawingArea *self, int width);
DTK_PUBLIC int gtk_drawing_area_get_content_width(GtkDrawingArea *self);
DTK_PUBLIC void gtk_drawing_area_set_content_height(GtkDrawingArea *self, int height);
DTK_PUBLIC int gtk_drawing_area_get_content_height(GtkDrawingArea *self);
DTK_PUBLIC void gtk_drawing_area_set_draw_func(GtkDrawingArea *self,
					       GtkDrawingAreaDrawFunc draw_func,
					       gpointer user_data, GDestroyNotify destroy);

G_END_DECLS

#endif /* __GTK_DRAWING_AREA_H__ */
