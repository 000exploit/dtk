/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK radial gradient node public API. */
#ifndef __GSK_RADIAL_GRADIENT_NODE_H__
#define __GSK_RADIAL_GRADIENT_NODE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskrendernode.h>

/**
 * SECTION:gskradialgradientnode
 * @title: Radial Gradient Nodes
 * @short_description: Radial gradient render nodes
 *
 * Render nodes painting an elliptical radial gradient inside their bounds.
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskRadialGradientNode:
 *
 * A radial gradient render node.
 *
 * Since: 4.0
 */
typedef struct _GskRadialGradientNode GskRadialGradientNode;
/**
 * GskRepeatingRadialGradientNode:
 *
 * A repeating radial gradient render node.
 *
 * Since: 4.0
 */
typedef struct _GskRepeatingRadialGradientNode GskRepeatingRadialGradientNode;

/**
 * GSK_TYPE_RADIAL_GRADIENT_NODE:
 *
 * The #GType of #GskRadialGradientNode.
 *
 * Since: 4.0
 */
#define GSK_TYPE_RADIAL_GRADIENT_NODE (gsk_radial_gradient_node_get_type())
/**
 * GSK_TYPE_REPEATING_RADIAL_GRADIENT_NODE:
 *
 * The #GType of #GskRepeatingRadialGradientNode.
 *
 * Since: 4.0
 */
#define GSK_TYPE_REPEATING_RADIAL_GRADIENT_NODE (gsk_repeating_radial_gradient_node_get_type())

/**
 * gsk_radial_gradient_node_get_type:
 *
 * Gets the #GType of #GskRadialGradientNode.
 *
 * Returns: the #GType of #GskRadialGradientNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_radial_gradient_node_get_type(void);
/**
 * gsk_radial_gradient_node_new:
 * @bounds: the bounds of the node
 * @center: the center of the gradient
 * @hradius: the horizontal radius, must be > 0
 * @vradius: the vertical radius, must be > 0
 * @start: start position as a fraction >= 0
 * @end: end position as a fraction > start
 * @color_stops: (array length=n_color_stops): the color stops
 * @n_color_stops: number of color stops, at least 2
 *
 * Creates a radial gradient node.
 *
 * Returns: (transfer full) (type GskRadialGradientNode): a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_radial_gradient_node_new(const graphene_rect_t *bounds,
							const graphene_point_t *center,
							float hradius, float vradius,
							float start, float end,
							const GskColorStop *color_stops,
							gsize n_color_stops);
/**
 * gsk_radial_gradient_node_get_snap:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Gets the snap value for the node.
 *
 * Returns: the snap value
 *
 * Since: 4.24
 */
DTK_PUBLIC GskRectSnap gsk_radial_gradient_node_get_snap(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_radial_gradient_node_get_n_color_stops:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Retrieves the number of color stops.
 *
 * Returns: the number of color stops
 *
 * Since: 4.0
 */
DTK_PUBLIC gsize gsk_radial_gradient_node_get_n_color_stops(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_radial_gradient_node_get_color_stops:
 * @node: (type GskRadialGradientNode): a radial gradient node
 * @n_stops: (out) (optional): number of returned stops
 *
 * Retrieves the color stops.
 *
 * Returns: (array length=n_stops): the color stops
 *
 * Since: 4.0
 */
DTK_PUBLIC const GskColorStop *gsk_radial_gradient_node_get_color_stops(const GskRenderNode *node,
									gsize *n_stops);
/**
 * gsk_radial_gradient_node_get_center:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Retrieves the center point.
 *
 * Returns: (transfer none) the center
 *
 * Since: 4.0
 */
DTK_PUBLIC const graphene_point_t *gsk_radial_gradient_node_get_center(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_radial_gradient_node_get_hradius:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Retrieves the horizontal radius.
 *
 * Returns: the horizontal radius
 *
 * Since: 4.0
 */
DTK_PUBLIC float gsk_radial_gradient_node_get_hradius(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_radial_gradient_node_get_vradius:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Retrieves the vertical radius.
 *
 * Returns: the vertical radius
 *
 * Since: 4.0
 */
DTK_PUBLIC float gsk_radial_gradient_node_get_vradius(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_radial_gradient_node_get_start:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Retrieves the start fraction.
 *
 * Returns: the start fraction
 *
 * Since: 4.0
 */
DTK_PUBLIC float gsk_radial_gradient_node_get_start(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_radial_gradient_node_get_end:
 * @node: (type GskRadialGradientNode): a radial gradient node
 *
 * Retrieves the end fraction.
 *
 * Returns: the end fraction
 *
 * Since: 4.0
 */
DTK_PUBLIC float gsk_radial_gradient_node_get_end(const GskRenderNode *node) G_GNUC_PURE;
/**
 * gsk_repeating_radial_gradient_node_get_type:
 *
 * Gets the #GType of #GskRepeatingRadialGradientNode.
 *
 * Returns: the #GType of #GskRepeatingRadialGradientNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_repeating_radial_gradient_node_get_type(void);
/**
 * gsk_repeating_radial_gradient_node_new:
 * @bounds: the bounds of the node
 * @center: the center of the gradient
 * @hradius: the horizontal radius, must be > 0
 * @vradius: the vertical radius, must be > 0
 * @start: start position as a fraction >= 0
 * @end: end position as a fraction > start
 * @color_stops: (array length=n_color_stops): the color stops
 * @n_color_stops: number of color stops, at least 2
 *
 * Creates a repeating radial gradient node.
 *
 * Returns: (transfer full) (type GskRepeatingRadialGradientNode): a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_repeating_radial_gradient_node_new(const graphene_rect_t *bounds,
								  const graphene_point_t *center,
								  float hradius, float vradius,
								  float start, float end,
								  const GskColorStop *color_stops,
								  gsize n_color_stops);

G_END_DECLS

#endif /* __GSK_RADIAL_GRADIENT_NODE_H__ */
