/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK rectangular clip node. */
#ifndef __GSK_CLIP_NODE_H__
#define __GSK_CLIP_NODE_H__

#include <gsk/gskrendernode.h>

/**
 * SECTION:gskclipnode
 * @title: Clip Nodes
 * @short_description: Rectangular clip render nodes
 *
 * Rectangular clip render nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gsk_clip_node_new:
 * @child: the child node or widget
 * @clip: the clip rectangle
 *
 * Creates a new rectangular clip node around @child.
 *
 * The child reference is borrowed; the node takes its own reference.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_clip_node_new(GskRenderNode *child,
					    const graphene_rect_t *clip);
/**
 * gsk_clip_node_get_child:
 * @node: a #GskRenderNode
 *
 * Returns the child node of @node.
 *
 * Returns: (transfer none) the child #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_clip_node_get_child(const GskRenderNode *node);
/**
 * gsk_clip_node_get_clip:
 * @node: a #GskRenderNode
 *
 * Returns the clip rectangle of @node.
 *
 * Returns: (transfer none) the clip rectangle
 *
 * Since: 4.0
 */
DTK_PUBLIC const graphene_rect_t *gsk_clip_node_get_clip(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_CLIP_NODE_H__ */
