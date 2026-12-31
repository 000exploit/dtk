/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK stroke public API. */
#ifndef __GSK_STROKE_H__
#define __GSK_STROKE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskenums.h>

/**
 * SECTION:gskstroke
 * @title: GskStroke
 * @short_description: Stroke parameters for GskPath
 *
 * Collects line width, cap, join, miter limit and dash parameters used
 * when stroking a path.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_STROKE:
 *
 * Boxed #GType of #GskStroke.
 *
 * Since: 4.14
 */
#define GSK_TYPE_STROKE (gsk_stroke_get_type())

/**
 * gsk_stroke_get_type:
 *
 * Gets the boxed #GType of #GskStroke.
 *
 * Returns: the boxed #GType of #GskStroke
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_stroke_get_type(void);
/**
 * gsk_stroke_new:
 * @line_width: line width, must be >= 0
 *
 * Creates a new stroke with default cap, join and miter limit.
 *
 * Returns: (transfer full) a new #GskStroke
 *
 * Since: 4.14
 */
DTK_PUBLIC GskStroke *gsk_stroke_new(float line_width);
/**
 * gsk_stroke_copy:
 * @other: the stroke to copy
 *
 * Creates a deep copy of @other.
 *
 * Returns: (transfer full) a new #GskStroke
 *
 * Since: 4.14
 */
DTK_PUBLIC GskStroke *gsk_stroke_copy(const GskStroke *other);
/**
 * gsk_stroke_free:
 * @self: a stroke
 *
 * Frees @self.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_free(GskStroke *self);
/**
 * gsk_stroke_equal:
 * @stroke1: a stroke
 * @stroke2: another stroke
 *
 * Compares two strokes for equality.
 *
 * Returns: %TRUE if equal
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_stroke_equal(gconstpointer stroke1, gconstpointer stroke2);
/**
 * gsk_stroke_set_line_width:
 * @self: a stroke
 * @line_width: width in pixels, >= 0
 *
 * Sets the line width.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_set_line_width(GskStroke *self, float line_width);
/**
 * gsk_stroke_get_line_width:
 * @self: a stroke
 *
 * Gets the line width.
 *
 * Returns: the line width
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_stroke_get_line_width(const GskStroke *self);
/**
 * gsk_stroke_set_line_cap:
 * @self: a stroke
 * @line_cap: the line cap
 *
 * Sets the line cap style.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_set_line_cap(GskStroke *self, GskLineCap line_cap);
/**
 * gsk_stroke_get_line_cap:
 * @self: a stroke
 *
 * Gets the line cap style.
 *
 * Returns: the line cap
 *
 * Since: 4.14
 */
DTK_PUBLIC GskLineCap gsk_stroke_get_line_cap(const GskStroke *self);
/**
 * gsk_stroke_set_line_join:
 * @self: a stroke
 * @line_join: the line join
 *
 * Sets the line join style.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_set_line_join(GskStroke *self, GskLineJoin line_join);
/**
 * gsk_stroke_get_line_join:
 * @self: a stroke
 *
 * Gets the line join style.
 *
 * Returns: the line join
 *
 * Since: 4.14
 */
DTK_PUBLIC GskLineJoin gsk_stroke_get_line_join(const GskStroke *self);
/**
 * gsk_stroke_set_miter_limit:
 * @self: a stroke
 * @limit: miter limit in units of half line width, >= 0
 *
 * Sets the miter limit.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_set_miter_limit(GskStroke *self, float limit);
/**
 * gsk_stroke_get_miter_limit:
 * @self: a stroke
 *
 * Gets the miter limit.
 *
 * Returns: the miter limit
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_stroke_get_miter_limit(const GskStroke *self);
/**
 * gsk_stroke_set_dash:
 * @self: a stroke
 * @dash: (array length=n_dash) (nullable): alternating on/off lengths
 * @n_dash: number of elements in @dash
 *
 * Sets the dash pattern. Negative or NaN values are rejected.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_set_dash(GskStroke *self, const float *dash, gsize n_dash);
/**
 * gsk_stroke_get_dash:
 * @self: a stroke
 * @n_dash: (out): number of elements returned
 *
 * Gets the dash array.
 *
 * Returns: (array length=n_dash) (transfer none) (nullable): the dash array
 *
 * Since: 4.14
 */
DTK_PUBLIC const float *gsk_stroke_get_dash(const GskStroke *self, gsize *n_dash);
/**
 * gsk_stroke_set_dash_offset:
 * @self: a stroke
 * @offset: offset into the dash pattern
 *
 * Sets the dash offset.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gsk_stroke_set_dash_offset(GskStroke *self, float offset);
/**
 * gsk_stroke_get_dash_offset:
 * @self: a stroke
 *
 * Gets the dash offset.
 *
 * Returns: the dash offset
 *
 * Since: 4.14
 */
DTK_PUBLIC float gsk_stroke_get_dash_offset(const GskStroke *self);

G_END_DECLS

#endif /* __GSK_STROKE_H__ */
