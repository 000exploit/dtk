/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK rect snap helpers. */
#ifndef __GSK_RECT_SNAP_H__
#define __GSK_RECT_SNAP_H__

#include <gsk/gsktypes.h>
#include <gsk/gskenums.h>

/**
 * SECTION:gskrectsnap
 * @title: Rectangle Snapping
 * @short_description: Per-side pixel-grid snapping descriptions
 *
 * Encodes how each side of a rectangle is snapped to the pixel grid.
 *
 * Since: 4.24
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_RECT_SNAP_INIT:
 * @top: how to snap the top edge
 * @right: how to snap the right edge
 * @bottom: how to snap the bottom edge
 * @left: how to snap the left edge
 *
 * Builds a #GskRectSnap value from four directions.
 *
 * Since: 4.24
 */
#define GSK_RECT_SNAP_INIT(top, right, bottom, left) \
	(((((((left) << 8) | (bottom)) << 8) | (right)) << 8) | (top))
/**
 * GSK_RECT_SNAP_NONE:
 *
 * Does not snap the rectangle at all.
 *
 * Since: 4.24
 */
#define GSK_RECT_SNAP_NONE 0
/**
 * GSK_RECT_SNAP_GROW:
 *
 * Makes the rectangle grow on every side.
 *
 * Since: 4.24
 */
#define GSK_RECT_SNAP_GROW 0x01020201
/**
 * GSK_RECT_SNAP_SHRINK:
 *
 * Makes the rectangle shrink on every side.
 *
 * Since: 4.24
 */
#define GSK_RECT_SNAP_SHRINK 0x02010102
/**
 * GSK_RECT_SNAP_ROUND:
 *
 * Rounds every side to the nearest pixel edge.
 *
 * Since: 4.24
 */
#define GSK_RECT_SNAP_ROUND 0x03030303

/**
 * gsk_rect_snap_new:
 * @top: snap direction for the top side
 * @right: snap direction for the right side
 * @bottom: snap direction for the bottom side
 * @left: snap direction for the left side
 *
 * Creates a new #GskRectSnap value.
 *
 * Returns: the packed snap description
 *
 * Since: 4.24
 */
DTK_PUBLIC GskRectSnap gsk_rect_snap_new(GskSnapDirection top, GskSnapDirection right,
					 GskSnapDirection bottom, GskSnapDirection left);
/**
 * gsk_rect_snap_get_direction:
 * @snap: a snap description
 * @side: the side to query
 *
 * Gets the snap direction for one side.
 *
 * Returns: the snap direction
 *
 * Since: 4.24
 */
DTK_PUBLIC GskSnapDirection gsk_rect_snap_get_direction(GskRectSnap snap, GskSide side);

G_END_DECLS

#endif /* __GSK_RECT_SNAP_H__ */
