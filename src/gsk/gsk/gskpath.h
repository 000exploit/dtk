/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK path public API. */
#ifndef __GSK_PATH_H__
#define __GSK_PATH_H__

#include <gsk/gsktypes.h>
#include <gsk/gskenums.h>

/**
 * SECTION:gskpath
 * @title: GskPath
 * @short_description: Immutable path geometry
 *
 * Immutable vector paths built from lines and Bezier curves.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskPathForeachFlags:
 * @GSK_PATH_FOREACH_ALLOW_ONLY_LINES: only emit line segments
 * @GSK_PATH_FOREACH_ALLOW_QUAD: allow quadratic Bezier segments
 * @GSK_PATH_FOREACH_ALLOW_CUBIC: allow cubic Bezier segments
 * @GSK_PATH_FOREACH_ALLOW_CONIC: allow conic segments
 *
 * Flags controlling the operations emitted by gsk_path_foreach().
 *
 * Since: 4.14
 */
typedef enum {
	GSK_PATH_FOREACH_ALLOW_ONLY_LINES = 0,
	GSK_PATH_FOREACH_ALLOW_QUAD = (1 << 0),
	GSK_PATH_FOREACH_ALLOW_CUBIC = (1 << 1),
	GSK_PATH_FOREACH_ALLOW_CONIC = (1 << 2)
} GskPathForeachFlags;

/**
 * GskPathForeachFunc:
 * @op: the operation
 * @pts: (array length=n_pts): the points of the operation
 * @n_pts: number of points
 * @weight: conic weight, or 0
 * @user_data: user data
 *
 * Callback type used by gsk_path_foreach().
 *
 * Returns: %TRUE to continue iterating, %FALSE to stop
 *
 * Since: 4.14
 */
typedef gboolean (*GskPathForeachFunc)(GskPathOperation op,
				       const graphene_point_t *pts,
				       gsize n_pts,
				       float weight,
				       gpointer user_data);

/**
 * GSK_TYPE_PATH:
 *
 * Boxed #GType of #GskPath.
 *
 * Since: 4.14
 */
#define GSK_TYPE_PATH (gsk_path_get_type())

/**
 * gsk_path_get_type:
 *
 * Gets the boxed #GType of #GskPath.
 *
 * Returns: the boxed #GType of #GskPath
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_path_get_type(void);
/**
 * gsk_path_ref:
 * @self: a path
 *
 * Increases the reference count of @self.
 *
 * Returns: (transfer full) @self
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_path_ref(GskPath *self);
/**
 * gsk_path_unref:
 * @self: a path
 *
 * Decreases the reference count of @self and frees it at zero.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_unref(GskPath *self);
/**
 * gsk_path_print:
 * @self: a path
 * @string: the string to append to
 *
 * Converts @self into a human-readable SVG path string.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_print(GskPath *self, GString *string);
/**
 * gsk_path_to_string:
 * @self: a path
 *
 * Converts @self into a human-readable SVG path string.
 *
 * Returns: (transfer full) a newly allocated string
 *
 * Since: 4.14
 */
DTK_PUBLIC char *gsk_path_to_string(GskPath *self);
/**
 * gsk_path_parse:
 * @string: an SVG path string
 *
 * Parses an SVG path string into a path.
 *
 * Returns: (transfer full) (nullable) a new path, or %NULL on parse error
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_path_parse(const char *string);
/**
 * gsk_path_is_empty:
 * @self: a path
 *
 * Checks whether @self contains no contours.
 *
 * Returns: %TRUE if empty
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_is_empty(GskPath *self);
/**
 * gsk_path_is_closed:
 * @self: a path
 *
 * Returns whether @self is a single closed contour.
 *
 * Returns: %TRUE if @self is one closed contour
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_is_closed(GskPath *self);
/**
 * gsk_path_get_bounds:
 * @self: a path
 * @bounds: (out caller-allocates): return location for the bounds
 *
 * Computes conservative bounds of @self.
 *
 * Returns: %TRUE if @self has bounds, %FALSE if empty
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_get_bounds(GskPath *self, graphene_rect_t *bounds) G_GNUC_WARN_UNUSED_RESULT;
/**
 * gsk_path_get_tight_bounds:
 * @self: a path
 * @bounds: (out caller-allocates): return location for the bounds
 *
 * Computes tight bounds of @self.
 *
 * Returns: %TRUE if @self has bounds, %FALSE if empty
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gsk_path_get_tight_bounds(GskPath *self, graphene_rect_t *bounds) G_GNUC_WARN_UNUSED_RESULT;
/**
 * gsk_path_get_stroke_bounds:
 * @self: a path
 * @stroke: stroke parameters
 * @bounds: (out caller-allocates): return location for the bounds
 *
 * Computes bounds guaranteed to contain the stroked path.
 *
 * Returns: %TRUE if @self has bounds, %FALSE if empty
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_get_stroke_bounds(GskPath *self, const GskStroke *stroke,
					       graphene_rect_t *bounds);
/**
 * gsk_path_in_fill:
 * @self: a path
 * @point: the point to test
 * @fill_rule: the fill rule
 *
 * Returns whether @point is inside the fill area of @self.
 *
 * Returns: %TRUE if @point is inside
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_in_fill(GskPath *self, const graphene_point_t *point,
				     GskFillRule fill_rule);
/**
 * gsk_path_get_start_point:
 * @self: a path
 * @result: (out caller-allocates): return location for the point
 *
 * Gets the start point of @self.
 *
 * Returns: %TRUE if @result was filled
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_get_start_point(GskPath *self, GskPathPoint *result);
/**
 * gsk_path_get_end_point:
 * @self: a path
 * @result: (out caller-allocates): return location for the point
 *
 * Gets the end point of @self.
 *
 * Returns: %TRUE if @result was filled
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_get_end_point(GskPath *self, GskPathPoint *result);
/**
 * gsk_path_get_next:
 * @self: a path
 * @point: (inout): the current point
 *
 * Moves @point to the next vertex on @self.
 *
 * Returns: %TRUE if @point was advanced
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gsk_path_get_next(GskPath *self, GskPathPoint *point);
/**
 * gsk_path_get_previous:
 * @self: a path
 * @point: (inout): the current point
 *
 * Moves @point to the previous vertex on @self.
 *
 * Returns: %TRUE if @point was moved back
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gsk_path_get_previous(GskPath *self, GskPathPoint *point);
/**
 * gsk_path_get_closest_point:
 * @self: a path
 * @point: the point to find the closest point to
 * @threshold: maximum allowed distance
 * @result: (out caller-allocates): return location for the point
 * @distance: (out) (optional): return location for the distance
 *
 * Finds the closest point on @self within @threshold.
 *
 * Returns: %TRUE if a point closer than @threshold was found
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_get_closest_point(GskPath *self, const graphene_point_t *point,
					       float threshold, GskPathPoint *result,
					       float *distance);
/**
 * gsk_path_foreach:
 * @self: a path
 * @flags: decomposition flags
 * @func: (scope call) (closure user_data): callback to call for each operation
 * @user_data: (nullable): user data passed to @func
 *
 * Calls @func for every operation of @self.
 *
 * Returns: %FALSE if @func returned %FALSE, %TRUE otherwise
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_foreach(GskPath *self, GskPathForeachFlags flags,
				     GskPathForeachFunc func, gpointer user_data);
/**
 * gsk_path_equal:
 * @path1: a path
 * @path2: another path
 *
 * Compares two paths for structural equality.
 *
 * Returns: %TRUE if both paths have identical structure
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gsk_path_equal(const GskPath *path1, const GskPath *path2);

G_END_DECLS

#endif /* __GSK_PATH_H__ */
