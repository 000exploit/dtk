/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK path measure public API. */
#ifndef __GSK_PATH_MEASURE_H__
#define __GSK_PATH_MEASURE_H__

#include <gsk/gskpath.h>
#include <gsk/gskpathpoint.h>

/**
 * SECTION:gskpathmeasure
 * @title: GskPathMeasure
 * @short_description: Measurement of a GskPath
 *
 * Computes the length of a path and locates points at arc distances.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_PATH_MEASURE:
 *
 * Boxed #GType of #GskPathMeasure.
 *
 * Since: 4.14
 */
#define GSK_TYPE_PATH_MEASURE (gsk_path_measure_get_type())

/**
 * gsk_path_measure_get_type:
 *
 * Gets the boxed #GType of #GskPathMeasure.
 *
 * Returns: the boxed #GType of #GskPathMeasure
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_path_measure_get_type(void);
/**
 * gsk_path_measure_new:
 * @path: the path to measure
 *
 * Creates a measure for @path using the default tolerance.
 *
 * Returns: (transfer full) a new #GskPathMeasure
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPathMeasure *gsk_path_measure_new(GskPath *path);
/**
 * gsk_path_measure_new_with_tolerance:
 * @path: the path to measure
 * @tolerance: the measuring tolerance, must be > 0
 *
 * Creates a measure for @path with the given tolerance.
 *
 * Returns: (transfer full) a new #GskPathMeasure
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPathMeasure *gsk_path_measure_new_with_tolerance(GskPath *path, float tolerance);
/**
 * gsk_path_measure_ref:
 * @self: a path measure
 *
 * Increases the reference count of @self.
 *
 * Returns: (transfer full) @self
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPathMeasure *gsk_path_measure_ref(GskPathMeasure *self);
/**
 * gsk_path_measure_unref:
 * @self: a path measure
 *
 * Decreases the reference count of @self and frees it at zero.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_path_measure_unref(GskPathMeasure *self);
/**
 * gsk_path_measure_get_path:
 * @self: a path measure
 *
 * Returns the measured path.
 *
 * Returns: (transfer none) the path
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_path_measure_get_path(GskPathMeasure *self) G_GNUC_PURE;
/**
 * gsk_path_measure_get_tolerance:
 * @self: a path measure
 *
 * Returns the measuring tolerance.
 *
 * Returns: the tolerance
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_path_measure_get_tolerance(GskPathMeasure *self) G_GNUC_PURE;
/**
 * gsk_path_measure_get_length:
 * @self: a path measure
 *
 * Gets the length of the measured path.
 *
 * Returns: the length
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_path_measure_get_length(GskPathMeasure *self);
/**
 * gsk_path_measure_get_point:
 * @self: a path measure
 * @distance: distance along the path, clamped to the path length
 * @result: (out caller-allocates): return location for the point
 *
 * Gets the point at @distance along the path.
 *
 * Returns: %TRUE if @result was set, %FALSE for an empty path
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_path_measure_get_point(GskPathMeasure *self, float distance,
						GskPathPoint *result);

G_END_DECLS

#endif /* __GSK_PATH_MEASURE_H__ */
