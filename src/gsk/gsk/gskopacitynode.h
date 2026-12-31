/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK opacity node. */
#ifndef __GSK_OPACITY_NODE_H__
#define __GSK_OPACITY_NODE_H__

#include <gsk/gskrendernode.h>

/**
 * SECTION:gskopacitynode
 * @title: Opacity Nodes
 * @short_description: Opacity render nodes
 *
 * Opacity render nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gsk_opacity_node_new:
 * @child: the child node or widget
 * @opacity: the opacity factor, between 0.0 and 1.0
 *
 * Creates a new opacity node for @child.
 *
 * The child reference is borrowed; the node takes its own reference.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_opacity_node_new(GskRenderNode *child, float opacity);
/**
 * gsk_opacity_node_get_child:
 * @node: a #GskRenderNode
 *
 * Returns the child node of @node.
 *
 * Returns: (transfer none) the child #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_opacity_node_get_child(const GskRenderNode *node);
/**
 * gsk_opacity_node_get_opacity:
 * @node: a #GskRenderNode
 *
 * Returns the opacity value of @node.
 *
 * Returns: the opacity value
 *
 * Since: 4.0
 */
DTK_PUBLIC float gsk_opacity_node_get_opacity(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_OPACITY_NODE_H__ */
