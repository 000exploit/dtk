/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK fill node public API. */
#ifndef __GSK_FILL_NODE_H__
#define __GSK_FILL_NODE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskrendernode.h>
#include <gsk/gskpath.h>

/**
 * SECTION:gskfillnode
 * @title: Fill Nodes
 * @short_description: Fill a path area with a child node
 *
 * A render node that draws its child clipped to a filled path.
 *
 * Since: 4.14
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskFillNode:
 *
 * A render node filling a path area with its child.
 *
 * Since: 4.14
 */
typedef struct _GskFillNode GskFillNode;

/**
 * GSK_TYPE_FILL_NODE:
 *
 * The #GType of #GskFillNode.
 *
 * Since: 4.14
 */
#define GSK_TYPE_FILL_NODE (gsk_fill_node_get_type())

/**
 * gsk_fill_node_get_type:
 *
 * Gets the #GType of #GskFillNode.
 *
 * Returns: the #GType of #GskFillNode
 *
 * Since: 4.14
 */
DTK_PUBLIC GType gsk_fill_node_get_type(void);
/**
 * gsk_fill_node_new:
 * @child: the node to fill the area with
 * @path: the path describing the area to fill
 * @fill_rule: the fill rule to use
 *
 * Creates a new fill node.
 *
 * Returns: (transfer full) (type GskFillNode): a new #GskRenderNode
 *
 * Since: 4.14
 */
DTK_PUBLIC GskRenderNode *gsk_fill_node_new(GskRenderNode *child, GskPath *path,
					     GskFillRule fill_rule);
/**
 * gsk_fill_node_get_child:
 * @node: (type GskFillNode): a fill node
 *
 * Gets the child node.
 *
 * Returns: (transfer none) the child node
 *
 * Since: 4.14
 */
DTK_PUBLIC GskRenderNode *gsk_fill_node_get_child(const GskRenderNode *node);
/**
 * gsk_fill_node_get_path:
 * @node: (type GskFillNode): a fill node
 *
 * Gets the path used to describe the filled area.
 *
 * Returns: (transfer none) the path
 *
 * Since: 4.14
 */
DTK_PUBLIC GskPath *gsk_fill_node_get_path(const GskRenderNode *node);
/**
 * gsk_fill_node_get_fill_rule:
 * @node: (type GskFillNode): a fill node
 *
 * Gets the fill rule.
 *
 * Returns: the fill rule
 *
 * Since: 4.14
 */
DTK_PUBLIC GskFillRule gsk_fill_node_get_fill_rule(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_FILL_NODE_H__ */
