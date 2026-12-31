/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK path point public API. */
#ifndef __GSK_PATH_POINT_H__
#define __GSK_PATH_POINT_H__

#include <gsk/gsktypes.h>
#include <gsk/gskenums.h>

/**
 * SECTION:gskpathpoint
 * @title: GskPathPoint
 * @short_description: A location on a GskPath
 *
 * Represents a point on a path and queries its position, tangent,
 * rotation, curvature and arc distance.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_PATH_POINT:
 *
 * Boxed #GType of #GskPathPoint.
 *
 * Since: 4.14
 */
#define GSK_TYPE_PATH_POINT (gsk_path_point_get_type())

/**
 * GskPathPoint:
 * @contour: contour index
 * @idx: operation index
 * @t: parameter in the operation
 *
 * A point on a path. Stack-allocateable; does not hold a reference to the
 * path it belongs to.
 *
 * Since: 4.14
 */
G_GNUC_EXTENSION struct _GskPathPoint {
	union {
		struct {
			gsize contour;
			gsize idx;
			float t;
		};
		gpointer padding[8];
		graphene_vec4_t alignment;
	};
};

/**
 * gsk_path_point_get_type:
 *
 * Gets the boxed #GType of #GskPathPoint.
 *
 * Returns: the boxed #GType of #GskPathPoint
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_path_point_get_type(void);
/**
 * gsk_path_point_copy:
 * @point: a path point
 *
 * Copies @point.
 *
 * Returns: (transfer full) a newly allocated copy
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPathPoint *gsk_path_point_copy(GskPathPoint *point);
/**
 * gsk_path_point_free:
 * @point: a copied path point
 *
 * Frees @point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_point_free(GskPathPoint *point);
/**
 * gsk_path_point_equal:
 * @point1: a path point
 * @point2: another path point
 *
 * Returns whether two path points refer to the same location.
 *
 * Returns: %TRUE if equal
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_point_equal(const GskPathPoint *point1,
					  const GskPathPoint *point2) G_GNUC_PURE;
/**
 * gsk_path_point_compare:
 * @point1: a path point
 * @point2: another path point
 *
 * Orders two path points.
 *
 * Returns: -1, 0 or 1
 *
 * Since: 4.14
 */
DTK_PUBLIC int gsk_path_point_compare(const GskPathPoint *point1,
				       const GskPathPoint *point2) G_GNUC_PURE;
/**
 * gsk_path_point_get_position:
 * @point: a path point
 * @path: the path that @point is on
 * @position: (out caller-allocates): return location for the position
 *
 * Gets the coordinates of @point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_point_get_position(const GskPathPoint *point, GskPath *path,
					     graphene_point_t *position);
/**
 * gsk_path_point_get_tangent:
 * @point: a path point
 * @path: the path that @point is on
 * @direction: which tangent to return
 * @tangent: (out caller-allocates): return location for the tangent
 *
 * Gets the unit tangent at @point.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_point_get_tangent(const GskPathPoint *point, GskPath *path,
					    GskPathDirection direction,
					    graphene_vec2_t *tangent);
/**
 * gsk_path_point_get_rotation:
 * @point: a path point
 * @path: the path that @point is on
 * @direction: which tangent to measure
 *
 * Gets the tangent angle in degrees relative to the X axis.
 *
 * Returns: angle in degrees
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_path_point_get_rotation(const GskPathPoint *point, GskPath *path,
					      GskPathDirection direction);
/**
 * gsk_path_point_get_curvature:
 * @point: a path point
 * @path: the path that @point is on
 * @direction: which tangent side to measure
 * @center: (out caller-allocates) (optional): osculating circle center
 *
 * Gets the curvature at @point.
 *
 * Returns: the curvature
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_path_point_get_curvature(const GskPathPoint *point, GskPath *path,
					       GskPathDirection direction,
					       graphene_point_t *center);
/**
 * gsk_path_point_get_distance:
 * @point: a point on the path
 * @measure: a path measure for the path
 *
 * Gets the arc distance from the path start to @point.
 *
 * Returns: the distance
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_path_point_get_distance(const GskPathPoint *point,
					      GskPathMeasure *measure);

G_END_DECLS

#endif /* __GSK_PATH_POINT_H__ */
