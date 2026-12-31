/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK conic gradient node public API. */
#ifndef __GSK_CONIC_GRADIENT_NODE_H__
#define __GSK_CONIC_GRADIENT_NODE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskrendernode.h>

/**
 * SECTION:gskconicgradientnode
 * @title: Conic Gradient Nodes
 * @short_description: Conic gradient render nodes
 *
 * Render nodes painting a conic gradient around a center point.
 *
 * Since: 4.2
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskConicGradientNode:
 *
 * A conic gradient render node.
 *
 * Since: 4.2
 */
typedef struct _GskConicGradientNode GskConicGradientNode;

/**
 * GSK_TYPE_CONIC_GRADIENT_NODE:
 *
 * The #GType of #GskConicGradientNode.
 *
 * Since: 4.2
 */
#define GSK_TYPE_CONIC_GRADIENT_NODE (gsk_conic_gradient_node_get_type())

/**
 * gsk_conic_gradient_node_get_type:
 *
 * Gets the #GType of #GskConicGradientNode.
 *
 * Returns: the #GType of #GskConicGradientNode
 *
 * Since: 4.2
 */
DTK_PUBLIC GType gsk_conic_gradient_node_get_type(void);
/**
 * gsk_conic_gradient_node_new:
 * @bounds: the bounds of the node
 * @center: the center of the gradient
 * @rotation: clockwise rotation of the starting angle in degrees
 * @color_stops: (array length=n_color_stops): the color stops
 * @n_color_stops: number of color stops, at least 2
 *
 * Creates a conic gradient node.
 *
 * Returns: (transfer full) (type GskConicGradientNode): a new #GskRenderNode
 *
 * Since: 4.2
 */
DTK_PUBLIC GskRenderNode *gsk_conic_gradient_node_new(const graphene_rect_t *bounds,
							const graphene_point_t *center,
							float rotation,
							const GskColorStop *color_stops,
							gsize n_color_stops);
/**
 * gsk_conic_gradient_node_get_snap:
 * @node: (type GskConicGradientNode): a conic gradient node
 *
 * Gets the snap value for the node.
 *
 * Returns: the snap value
 *
 * Since: 4.24
 */
DTK_PUBLIC GskRectSnap gsk_conic_gradient_node_get_snap(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_conic_gradient_node_get_center:
 * @node: (type GskConicGradientNode): a conic gradient node
 *
 * Retrieves the center point.
 *
 * Returns: (transfer none) the center
 *
 * Since: 4.2
 */
DTK_PUBLIC const graphene_point_t *gsk_conic_gradient_node_get_center(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_conic_gradient_node_get_rotation:
 * @node: (type GskConicGradientNode): a conic gradient node
 *
 * Retrieves the rotation in degrees.
 *
 * Returns: the rotation
 *
 * Since: 4.2
 */
DTK_PUBLIC float gsk_conic_gradient_node_get_rotation(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_conic_gradient_node_get_angle:
 * @node: (type GskConicGradientNode): a conic gradient node
 *
 * Retrieves the starting angle in radians normalized to [0, 2*PI].
 *
 * Returns: the angle
 *
 * Since: 4.2
 */
DTK_PUBLIC float gsk_conic_gradient_node_get_angle(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_conic_gradient_node_get_n_color_stops:
 * @node: (type GskConicGradientNode): a conic gradient node
 *
 * Retrieves the number of color stops.
 *
 * Returns: the number of color stops
 *
 * Since: 4.2
 */
DTK_PUBLIC gsize gsk_conic_gradient_node_get_n_color_stops(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_conic_gradient_node_get_color_stops:
 * @node: (type GskConicGradientNode): a conic gradient node
 * @n_stops: (out) (optional): number of returned stops
 *
 * Retrieves the color stops.
 *
 * Returns: (array length=n_stops): the color stops
 *
 * Since: 4.2
 */
DTK_PUBLIC const GskColorStop *gsk_conic_gradient_node_get_color_stops(const GskRenderNode *node,
									gsize *n_stops);

G_END_DECLS

#endif /* __GSK_CONIC_GRADIENT_NODE_H__ */
