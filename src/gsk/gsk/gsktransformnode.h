/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK transform node. */
#ifndef __GSK_TRANSFORM_NODE_H__
#define __GSK_TRANSFORM_NODE_H__

#include <gsk/gskrendernode.h>
#include <gsk/gsktransform.h>

/**
 * SECTION:gsktransformnode
 * @title: Transform Nodes
 * @short_description: Transform render nodes
 *
 * Transform render nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gsk_transform_node_new:
 * @child: the child node or widget
 * @transform: (nullable) the transform
 *
 * Creates a new transform node applying @transform to @child.
 *
 * The node takes a reference to @transform and @child.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_transform_node_new(GskRenderNode *child, GskTransform *transform);
/**
 * gsk_transform_node_get_child:
 * @node: a #GskRenderNode
 *
 * Returns the child node of @node.
 *
 * Returns: (transfer none) the child #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_transform_node_get_child(const GskRenderNode *node);
/**
 * gsk_transform_node_get_transform:
 * @node: a #GskRenderNode
 *
 * Returns the transform of @node.
 *
 * Returns: (transfer none) the #GskTransform
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransform *gsk_transform_node_get_transform(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_TRANSFORM_NODE_H__ */
