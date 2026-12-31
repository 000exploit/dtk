/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK linear gradient node public API. */
#ifndef __GSK_LINEAR_GRADIENT_NODE_H__
#define __GSK_LINEAR_GRADIENT_NODE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskrendernode.h>

/**
 * SECTION:gsklineargradientnode
 * @title: Linear Gradient Nodes
 * @short_description: Linear gradient render nodes
 *
 * Render nodes painting a linear gradient inside their bounds.
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskLinearGradientNode:
 *
 * A linear gradient render node.
 *
 * Since: 4.0
 */
typedef struct _GskLinearGradientNode GskLinearGradientNode;
/**
 * GskRepeatingLinearGradientNode:
 *
 * A repeating linear gradient render node.
 *
 * Since: 4.0
 */
typedef struct _GskRepeatingLinearGradientNode GskRepeatingLinearGradientNode;

/**
 * GSK_TYPE_LINEAR_GRADIENT_NODE:
 *
 * The #GType of #GskLinearGradientNode.
 *
 * Since: 4.0
 */
#define GSK_TYPE_LINEAR_GRADIENT_NODE (gsk_linear_gradient_node_get_type())
/**
 * GSK_TYPE_REPEATING_LINEAR_GRADIENT_NODE:
 *
 * The #GType of #GskRepeatingLinearGradientNode.
 *
 * Since: 4.0
 */
#define GSK_TYPE_REPEATING_LINEAR_GRADIENT_NODE (gsk_repeating_linear_gradient_node_get_type())

/**
 * gsk_linear_gradient_node_get_type:
 *
 * Gets the #GType of #GskLinearGradientNode.
 *
 * Returns: the #GType of #GskLinearGradientNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_linear_gradient_node_get_type(void);
/**
 * gsk_linear_gradient_node_new:
 * @bounds: the rectangle to render the gradient into
 * @start: the point at which the gradient begins
 * @end: the point at which the gradient finishes
 * @color_stops: (array length=n_color_stops): the color stops
 * @n_color_stops: number of color stops, at least 2
 *
 * Creates a linear gradient node.
 *
 * Returns: (transfer full) (type GskLinearGradientNode): a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_linear_gradient_node_new(const graphene_rect_t *bounds,
							const graphene_point_t *start,
							const graphene_point_t *end,
							const GskColorStop *color_stops,
							gsize n_color_stops);
/**
 * gsk_linear_gradient_node_get_snap:
 * @node: (type GskLinearGradientNode): a linear gradient node
 *
 * Gets the snap value for the node.
 *
 * Returns: the snap value
 *
 * Since: 4.24
 */
DTK_PUBLIC GskRectSnap gsk_linear_gradient_node_get_snap(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_linear_gradient_node_get_start:
 * @node: (type GskLinearGradientNode): a linear gradient node
 *
 * Retrieves the start point.
 *
 * Returns: (transfer none) the start point
 *
 * Since: 4.0
 */
DTK_PUBLIC const graphene_point_t *gsk_linear_gradient_node_get_start(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_linear_gradient_node_get_end:
 * @node: (type GskLinearGradientNode): a linear gradient node
 *
 * Retrieves the end point.
 *
 * Returns: (transfer none) the end point
 *
 * Since: 4.0
 */
DTK_PUBLIC const graphene_point_t *gsk_linear_gradient_node_get_end(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_linear_gradient_node_get_n_color_stops:
 * @node: (type GskLinearGradientNode): a linear gradient node
 *
 * Retrieves the number of color stops.
 *
 * Returns: the number of color stops
 *
 * Since: 4.0
 */
DTK_PUBLIC gsize gsk_linear_gradient_node_get_n_color_stops(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_linear_gradient_node_get_color_stops:
 * @node: (type GskLinearGradientNode): a linear gradient node
 * @n_stops: (out) (optional): number of returned stops
 *
 * Retrieves the color stops.
 *
 * Returns: (array length=n_stops): the color stops
 *
 * Since: 4.0
 */
DTK_PUBLIC const GskColorStop *gsk_linear_gradient_node_get_color_stops(const GskRenderNode *node,
									gsize *n_stops);
/**
 * gsk_repeating_linear_gradient_node_get_type:
 *
 * Gets the #GType of #GskRepeatingLinearGradientNode.
 *
 * Returns: the #GType of #GskRepeatingLinearGradientNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_repeating_linear_gradient_node_get_type(void);
/**
 * gsk_repeating_linear_gradient_node_new:
 * @bounds: the rectangle to render the gradient into
 * @start: the point at which the gradient begins
 * @end: the point at which the gradient finishes
 * @color_stops: (array length=n_color_stops): the color stops
 * @n_color_stops: number of color stops, at least 2
 *
 * Creates a repeating linear gradient node.
 *
 * Returns: (transfer full) (type GskRepeatingLinearGradientNode): a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_repeating_linear_gradient_node_new(const graphene_rect_t *bounds,
								  const graphene_point_t *start,
								  const graphene_point_t *end,
								  const GskColorStop *color_stops,
								  gsize n_color_stops);

G_END_DECLS

#endif /* __GSK_LINEAR_GRADIENT_NODE_H__ */
