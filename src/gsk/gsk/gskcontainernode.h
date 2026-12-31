/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK container node. */
#ifndef __GSK_CONTAINER_NODE_H__
#define __GSK_CONTAINER_NODE_H__

#include <gsk/gskrendernode.h>

/**
 * SECTION:gskcontainernode
 * @title: Container Nodes
 * @short_description: Render nodes holding child nodes
 *
 * Render nodes holding child nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gsk_container_node_new:
 * @children: (array length=n_children) the child nodes
 * @n_children: the number of children
 *
 * Creates a new container node holding @children.
 *
 * The child array is borrowed; the node takes references to all children.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_container_node_new(GskRenderNode **children, guint n_children);
/**
 * gsk_container_node_get_n_children:
 * @node: a #GskRenderNode
 *
 * Returns the number of children of @node.
 *
 * Returns: the n children
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gsk_container_node_get_n_children(const GskRenderNode *node);
/**
 * gsk_container_node_get_child:
 * @node: a #GskRenderNode
 * @idx: the idx
 *
 * Returns the child at @idx in @node.
 *
 * Returns: (transfer none) (nullable) the child at @idx
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_container_node_get_child(const GskRenderNode *node, guint idx);

G_END_DECLS

#endif /* __GSK_CONTAINER_NODE_H__ */
