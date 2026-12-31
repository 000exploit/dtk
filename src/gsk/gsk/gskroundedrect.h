/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK rounded rectangle helper. */
#ifndef __GSK_ROUNDED_RECT_H__
#define __GSK_ROUNDED_RECT_H__

#include <gsk/gsktypes.h>

/**
 * SECTION:gskroundedrect
 * @title: Rounded Rectangles
 * @short_description: Rounded rectangle geometry helpers
 *
 * Rounded rectangle geometry helpers
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskRoundedRect:
 * @bounds: the rectangle
 * @corner: sizes of the four rounded corners (top-left, top-right,
 *   bottom-right, bottom-left)
 *
 * A rounded rectangle described by a bounding rectangle and per-corner
 * radii.
 *
 * Since: 4.0
 */
struct _GskRoundedRect {
	graphene_rect_t bounds;
	graphene_size_t corner[4];
};

/**
 * GSK_ROUNDED_RECT_INIT:
 * @x_: x coordinate
 * @y_: y coordinate
 * @w_: width
 * @h_: height
 *
 * Compound literal helper for #GskRoundedRect.
 *
 * Since: 4.0
 */
#define GSK_ROUNDED_RECT_INIT(x_, y_, w_, h_) \
	((GskRoundedRect){ { { (x_), (y_) }, { (w_), (h_) } }, \
			   { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } })

/**
 * gsk_rounded_rect_init:
 * @self: the instance
 * @bounds: the bounds rectangle
 * @top_left: the top-left corner size
 * @top_right: the top-right corner size
 * @bottom_right: the bottom-right corner size
 * @bottom_left: the bottom-left corner size
 *
 * Initializes @self with @bounds and per-corner radii.
 *
 * Returns: (transfer none) @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRoundedRect *gsk_rounded_rect_init(GskRoundedRect *self,
						 const graphene_rect_t *bounds,
						 const graphene_size_t *top_left,
						 const graphene_size_t *top_right,
						 const graphene_size_t *bottom_right,
						 const graphene_size_t *bottom_left);
/**
 * gsk_rounded_rect_init_from_rect:
 * @self: the instance
 * @bounds: the bounds rectangle
 * @radius: the corner radius
 *
 * Initializes @self with @bounds and a uniform @radius on all corners.
 *
 * Returns: (transfer none) @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRoundedRect *gsk_rounded_rect_init_from_rect(GskRoundedRect *self,
							   const graphene_rect_t *bounds,
							   float radius);
/**
 * gsk_rounded_rect_normalize:
 * @self: the instance
 *
 * Normalizes @self so corner radii do not exceed the bounds.
 *
 * Returns: (transfer none) @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRoundedRect *gsk_rounded_rect_normalize(GskRoundedRect *self);
/**
 * gsk_rounded_rect_offset:
 * @self: the instance
 * @dx: the horizontal offset
 * @dy: the vertical offset
 *
 * Offsets @self by @dx and @dy.
 *
 * Returns: (transfer none) @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRoundedRect *gsk_rounded_rect_offset(GskRoundedRect *self, float dx, float dy);
/**
 * gsk_rounded_rect_shrink:
 * @self: the instance
 * @top: the top inset
 * @right: the right inset
 * @bottom: the bottom inset
 * @left: the left inset
 *
 * Shrinks @self by the given insets.
 *
 * Returns: (transfer none) @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRoundedRect *gsk_rounded_rect_shrink(GskRoundedRect *self, float top, float right,
						   float bottom, float left);
/**
 * gsk_rounded_rect_contains_point:
 * @self: the instance
 * @point: a point
 *
 * Tests whether @point lies inside @self.
 *
 * Returns: %TRUE if @point is inside @self
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gsk_rounded_rect_contains_point(const GskRoundedRect *self,
						    const graphene_point_t *point);
/**
 * gsk_rounded_rect_intersects_rect:
 * @self: the instance
 * @rect: a #GdkRectangle
 *
 * Tests whether @rect intersects @self.
 *
 * Returns: %TRUE if @rect intersects @self
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gsk_rounded_rect_intersects_rect(const GskRoundedRect *self,
						     const graphene_rect_t *rect);
/**
 * gsk_rounded_rect_is_empty:
 * @self: the instance
 *
 * Returns whether @self has zero width or height.
 *
 * This is a DTK extension.
 *
 * Returns: %TRUE if @self is empty
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gsk_rounded_rect_is_empty(const GskRoundedRect *self);

G_END_DECLS

#endif /* __GSK_ROUNDED_RECT_H__ */
