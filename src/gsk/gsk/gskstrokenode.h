/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK stroke node public API. */
#ifndef __GSK_STROKE_NODE_H__
#define __GSK_STROKE_NODE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskrendernode.h>
#include <gsk/gskpath.h>
#include <gsk/gskstroke.h>

/**
 * SECTION:gskstrokenode
 * @title: Stroke Nodes
 * @short_description: Stroke a path area with a child node
 *
 * A render node that draws its child clipped to a stroked path.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskStrokeNode:
 *
 * A render node stroking a path with its child.
 *
 * Since: 4.14
 */
typedef struct _GskStrokeNode GskStrokeNode;

/**
 * GSK_TYPE_STROKE_NODE:
 *
 * The #GType of #GskStrokeNode.
 *
 * Since: 4.14
 */
#define GSK_TYPE_STROKE_NODE (gsk_stroke_node_get_type())

/**
 * gsk_stroke_node_get_type:
 *
 * Gets the #GType of #GskStrokeNode.
 *
 * Returns: the #GType of #GskStrokeNode
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_stroke_node_get_type(void);
/**
 * gsk_stroke_node_new:
 * @child: the node to fill the stroke area with
 * @path: the path to stroke
 * @stroke: the stroke parameters
 *
 * Creates a new stroke node.
 *
 * Returns: (transfer full) (type GskStrokeNode): a new #GskRenderNode
 *
 * Since: 4.14
 */
DTK_PUBLIC GskRenderNode *gsk_stroke_node_new(GskRenderNode *child, GskPath *path,
					       const GskStroke *stroke);
/**
 * gsk_stroke_node_get_child:
 * @node: (type GskStrokeNode): a stroke node
 *
 * Gets the child node.
 *
 * Returns: (transfer none) the child node
 *
 * Since: 4.14
 */
DTK_PUBLIC GskRenderNode *gsk_stroke_node_get_child(const GskRenderNode *node);
/**
 * gsk_stroke_node_get_path:
 * @node: (type GskStrokeNode): a stroke node
 *
 * Gets the stroked path.
 *
 * Returns: (transfer none) the path
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_stroke_node_get_path(const GskRenderNode *node);
/**
 * gsk_stroke_node_get_stroke:
 * @node: (type GskStrokeNode): a stroke node
 *
 * Gets the stroke parameters.
 *
 * Returns: (transfer none) the stroke
 *
 * Since: 4.14
 */
DTK_PUBLIC const GskStroke *gsk_stroke_node_get_stroke(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_STROKE_NODE_H__ */
