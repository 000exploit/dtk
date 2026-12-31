/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK rectangle type and helpers. */
#ifndef __GDK_RECTANGLE_H__
#define __GDK_RECTANGLE_H__

#include <glib.h>

/**
 * SECTION:gdkrectangle
 * @title: Rectangles
 * @short_description: Axis-aligned integer rectangles and helpers
 *
 * Axis-aligned integer rectangles and helpers
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GdkRectangle:
 * @x: left coordinate
 * @y: top coordinate
 * @width: rectangle width
 * @height: rectangle height
 *
 * Axis-aligned integer rectangle. Also used as `GtkAllocation`.
 *
 * Since: 4.0
 */
struct _GdkRectangle {
	int x;
	int y;
	int width;
	int height;
};

/**
 * GDK_RECTANGLE_INIT:
 * @x_: x coordinate
 * @y_: y coordinate
 * @width_: width
 * @height_: height
 *
 * Compound literal helper for #GdkRectangle.
 *
 * Since: 4.0
 */
#define GDK_RECTANGLE_INIT(x_, y_, width_, height_) \
	((GdkRectangle){ .x = (x_), .y = (y_), .width = (width_), .height = (height_) })

/**
 * gdk_rectangle_get_type:
 *
 * Returns the #GType identifier for #GdkRectangle.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_rectangle_get_type(void);
/**
 * gdk_rectangle_equal:
 * @rect1: the first rectangle
 * @rect2: the second rectangle
 *
 * Compares two rectangles for equality.
 *
 * Returns: %TRUE if the rectangles are equal
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rectangle_equal(const GdkRectangle *rect1, const GdkRectangle *rect2);
/**
 * gdk_rectangle_intersect:
 * @src1: the first rectangle
 * @src2: the second rectangle
 * @dest: (nullable) (out) return location for the result
 *
 * Computes the intersection of @src1 and @src2.
 *
 * Returns: %TRUE if the rectangles intersect, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rectangle_intersect(const GdkRectangle *src1, const GdkRectangle *src2,
					    GdkRectangle *dest);
/**
 * gdk_rectangle_union:
 * @src1: the first rectangle
 * @src2: the second rectangle
 * @dest: (out) return location for the result
 *
 * Computes the union of @src1 and @src2.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_rectangle_union(const GdkRectangle *src1, const GdkRectangle *src2,
				    GdkRectangle *dest);
/**
 * gdk_rectangle_contains_point:
 * @rect: a #GdkRectangle
 * @x: the x coordinate
 * @y: the y coordinate
 *
 * Returns whether the point is inside @rect.
 *
 * Returns: %TRUE if the point is inside @rect
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rectangle_contains_point(const GdkRectangle *rect, int x, int y);

G_END_DECLS

#endif /* __GDK_RECTANGLE_H__ */
