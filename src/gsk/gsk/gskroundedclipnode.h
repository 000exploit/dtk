/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK rounded clip node. */
#ifndef __GSK_ROUNDED_CLIP_NODE_H__
#define __GSK_ROUNDED_CLIP_NODE_H__

#include <gsk/gskrendernode.h>

/**
 * SECTION:gskroundedclipnode
 * @title: Rounded Clip Nodes
 * @short_description: Rounded clip render nodes
 *
 * Rounded clip render nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gsk_rounded_clip_node_new:
 * @child: the child node or widget
 * @clip: the clip rectangle
 *
 * Creates a new rounded clip node around @child.
 *
 * The clip is copied and the child reference is borrowed.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_rounded_clip_node_new(GskRenderNode *child,
						    const GskRoundedRect *clip);
/**
 * gsk_rounded_clip_node_get_child:
 * @node: a #GskRenderNode
 *
 * Returns the child node of @node.
 *
 * Returns: (transfer none) the child #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_rounded_clip_node_get_child(const GskRenderNode *node);
/**
 * gsk_rounded_clip_node_get_clip:
 * @node: a #GskRenderNode
 *
 * Returns the rounded clip of @node.
 *
 * Returns: (transfer none) the rounded clip
 *
 * Since: 4.0
 */
DTK_PUBLIC const GskRoundedRect *gsk_rounded_clip_node_get_clip(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_ROUNDED_CLIP_NODE_H__ */
