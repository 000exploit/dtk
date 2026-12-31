/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK path builder public API. */
#ifndef __GSK_PATH_BUILDER_H__
#define __GSK_PATH_BUILDER_H__

#include <gsk/gsktypes.h>
#include <gsk/gskroundedrect.h>
#include <gsk/gskpath.h>

/**
 * SECTION:gskpathbuilder
 * @title: GskPathBuilder
 * @short_description: Builder for immutable GskPath objects
 *
 * Constructs #GskPath objects from move/line/curve/arc operations.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_PATH_BUILDER:
 *
 * Boxed #GType of #GskPathBuilder.
 *
 * Since: 4.14
 */
#define GSK_TYPE_PATH_BUILDER (gsk_path_builder_get_type())

/**
 * gsk_path_builder_get_type:
 *
 * Gets the boxed #GType of #GskPathBuilder.
 *
 * Returns: the boxed #GType of #GskPathBuilder
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_path_builder_get_type(void);
/**
 * gsk_path_builder_new:
 *
 * Creates a new empty path builder.
 *
 * Returns: (transfer full) a new #GskPathBuilder
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPathBuilder *gsk_path_builder_new(void);
/**
 * gsk_path_builder_ref:
 * @self: a path builder
 *
 * Increases the reference count of @self.
 *
 * Returns: (transfer full) @self
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPathBuilder *gsk_path_builder_ref(GskPathBuilder *self);
/**
 * gsk_path_builder_unref:
 * @self: a path builder
 *
 * Decreases the reference count of @self and frees it at zero.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_unref(GskPathBuilder *self);
/**
 * gsk_path_builder_free_to_path:
 * @self: (transfer full): a path builder
 *
 * Creates a path from @self and unrefs the builder.
 *
 * Returns: (transfer full) the new path
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_path_builder_free_to_path(GskPathBuilder *self) G_GNUC_WARN_UNUSED_RESULT;
/**
 * gsk_path_builder_to_path:
 * @self: a path builder
 *
 * Creates a path from @self and resets @self.
 *
 * Returns: (transfer full) the new path
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_path_builder_to_path(GskPathBuilder *self) G_GNUC_WARN_UNUSED_RESULT;
/**
 * gsk_path_builder_get_current_point:
 * @self: a path builder
 *
 * Gets the current point of @self.
 *
 * Returns: (transfer none) the current point
 *
 * Since: 4.14
 */
DTK_PUBLIC const graphene_point_t *gsk_path_builder_get_current_point(GskPathBuilder *self);
/**
 * gsk_path_builder_add_path:
 * @self: a path builder
 * @path: the path to append
 *
 * Appends all contours of @path to @self.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_add_path(GskPathBuilder *self, GskPath *path);
/**
 * gsk_path_builder_add_reverse_path:
 * @self: a path builder
 * @path: the path to append in reverse
 *
 * Appends all contours of @path in reverse order.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_add_reverse_path(GskPathBuilder *self, GskPath *path);
/**
 * gsk_path_builder_add_rect:
 * @self: a path builder
 * @rect: the rectangle
 *
 * Adds a rectangle contour.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_add_rect(GskPathBuilder *self, const graphene_rect_t *rect);
/**
 * gsk_path_builder_add_rounded_rect:
 * @self: a path builder
 * @rect: the rounded rectangle
 *
 * Adds a rounded rectangle contour.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_add_rounded_rect(GskPathBuilder *self,
						   const GskRoundedRect *rect);
/**
 * gsk_path_builder_add_circle:
 * @self: a path builder
 * @center: the center
 * @radius: the radius
 *
 * Adds a circle contour.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_add_circle(GskPathBuilder *self,
					     const graphene_point_t *center, float radius);
/**
 * gsk_path_builder_add_segment:
 * @self: a path builder
 * @path: a path
 * @start: the start point on @path
 * @end: the end point on @path
 *
 * Adds the portion of @path between @start and @end.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_add_segment(GskPathBuilder *self, GskPath *path,
					     const GskPathPoint *start, const GskPathPoint *end);
/**
 * gsk_path_builder_move_to:
 * @self: a path builder
 * @x: x coordinate
 * @y: y coordinate
 *
 * Starts a new contour at (@x, @y).
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_move_to(GskPathBuilder *self, float x, float y);
/**
 * gsk_path_builder_rel_move_to:
 * @self: a path builder
 * @x: x offset
 * @y: y offset
 *
 * Starts a new contour relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_move_to(GskPathBuilder *self, float x, float y);
/**
 * gsk_path_builder_line_to:
 * @self: a path builder
 * @x: x coordinate
 * @y: y coordinate
 *
 * Adds a line to (@x, @y).
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_line_to(GskPathBuilder *self, float x, float y);
/**
 * gsk_path_builder_rel_line_to:
 * @self: a path builder
 * @x: x offset
 * @y: y offset
 *
 * Adds a line relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_line_to(GskPathBuilder *self, float x, float y);
/**
 * gsk_path_builder_quad_to:
 * @self: a path builder
 * @x1: control point x
 * @y1: control point y
 * @x2: end point x
 * @y2: end point y
 *
 * Adds a quadratic Bezier curve.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_quad_to(GskPathBuilder *self, float x1, float y1,
					  float x2, float y2);
/**
 * gsk_path_builder_rel_quad_to:
 * @self: a path builder
 * @x1: control point x offset
 * @y1: control point y offset
 * @x2: end point x offset
 * @y2: end point y offset
 *
 * Adds a quadratic Bezier curve relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_quad_to(GskPathBuilder *self, float x1, float y1,
					      float x2, float y2);
/**
 * gsk_path_builder_cubic_to:
 * @self: a path builder
 * @x1: first control point x
 * @y1: first control point y
 * @x2: second control point x
 * @y2: second control point y
 * @x3: end point x
 * @y3: end point y
 *
 * Adds a cubic Bezier curve.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_cubic_to(GskPathBuilder *self, float x1, float y1,
					   float x2, float y2, float x3, float y3);
/**
 * gsk_path_builder_rel_cubic_to:
 * @self: a path builder
 * @x1: first control point x offset
 * @y1: first control point y offset
 * @x2: second control point x offset
 * @y2: second control point y offset
 * @x3: end point x offset
 * @y3: end point y offset
 *
 * Adds a cubic Bezier curve relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_cubic_to(GskPathBuilder *self, float x1, float y1,
					       float x2, float y2, float x3, float y3);
/**
 * gsk_path_builder_conic_to:
 * @self: a path builder
 * @x1: control point x
 * @y1: control point y
 * @x2: end point x
 * @y2: end point y
 * @weight: conic weight
 *
 * Adds a rational quadratic Bezier curve.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_conic_to(GskPathBuilder *self, float x1, float y1,
					   float x2, float y2, float weight);
/**
 * gsk_path_builder_rel_conic_to:
 * @self: a path builder
 * @x1: control point x offset
 * @y1: control point y offset
 * @x2: end point x offset
 * @y2: end point y offset
 * @weight: conic weight
 *
 * Adds a rational quadratic Bezier curve relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_conic_to(GskPathBuilder *self, float x1, float y1,
					       float x2, float y2, float weight);
/**
 * gsk_path_builder_arc_to:
 * @self: a path builder
 * @x1: first control point x
 * @y1: first control point y
 * @x2: end point x
 * @y2: end point y
 *
 * Adds a tangent arc from the current point to (@x2, @y2).
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_arc_to(GskPathBuilder *self, float x1, float y1,
					 float x2, float y2);
/**
 * gsk_path_builder_rel_arc_to:
 * @self: a path builder
 * @x1: first control point x offset
 * @y1: first control point y offset
 * @x2: end point x offset
 * @y2: end point y offset
 *
 * Adds a tangent arc relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_arc_to(GskPathBuilder *self, float x1, float y1,
					     float x2, float y2);
/**
 * gsk_path_builder_svg_arc_to:
 * @self: a path builder
 * @rx: x radius
 * @ry: y radius
 * @x_axis_rotation: ellipse rotation in degrees
 * @large_arc: whether to take the large arc
 * @positive_sweep: whether to sweep in positive direction
 * @x: end point x
 * @y: end point y
 *
 * Adds an elliptical arc following the SVG specification.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_svg_arc_to(GskPathBuilder *self, float rx, float ry,
					     float x_axis_rotation, gboolean large_arc,
					     gboolean positive_sweep, float x, float y);
/**
 * gsk_path_builder_rel_svg_arc_to:
 * @self: a path builder
 * @rx: x radius
 * @ry: y radius
 * @x_axis_rotation: ellipse rotation in degrees
 * @large_arc: whether to take the large arc
 * @positive_sweep: whether to sweep in positive direction
 * @x: end point x offset
 * @y: end point y offset
 *
 * Adds an SVG arc relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_svg_arc_to(GskPathBuilder *self, float rx, float ry,
						 float x_axis_rotation, gboolean large_arc,
						 gboolean positive_sweep, float x, float y);
/**
 * gsk_path_builder_html_arc_to:
 * @self: a path builder
 * @x1: first control point x
 * @y1: first control point y
 * @x2: end point x
 * @y2: end point y
 * @radius: corner radius
 *
 * Adds an HTML canvas style tangent arc.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_html_arc_to(GskPathBuilder *self, float x1, float y1,
					      float x2, float y2, float radius);
/**
 * gsk_path_builder_rel_html_arc_to:
 * @self: a path builder
 * @x1: first control point x offset
 * @y1: first control point y offset
 * @x2: end point x offset
 * @y2: end point y offset
 * @radius: corner radius
 *
 * Adds an HTML canvas style tangent arc relative to the current point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_rel_html_arc_to(GskPathBuilder *self, float x1, float y1,
						  float x2, float y2, float radius);
/**
 * gsk_path_builder_close:
 * @self: a path builder
 *
 * Closes the current contour with a line back to its start.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_builder_close(GskPathBuilder *self);

G_END_DECLS

#endif /* __GSK_PATH_BUILDER_H__ */
