/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK color node. */
#ifndef __GSK_COLOR_NODE_H__
#define __GSK_COLOR_NODE_H__

#include <gsk/gskrendernode.h>
#include <gdk/gdkrgba.h>

/**
 * SECTION:gskcolornode
 * @title: Color Nodes
 * @short_description: Solid color render nodes
 *
 * Solid color render nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gsk_color_node_new:
 * @rgba: the #GdkRGBA to parse or use
 * @bounds: the bounds rectangle
 *
 * Creates a new solid color node.
 *
 * The @rgba and @bounds parameters are copied.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_color_node_new(const GdkRGBA *rgba,
					     const graphene_rect_t *bounds);
/**
 * gsk_color_node_get_color:
 * @node: a #GskRenderNode
 *
 * Returns the color of @node.
 *
 * Returns: (transfer none) the color of @node
 *
 * Since: 4.0
 */
DTK_PUBLIC const GdkRGBA *gsk_color_node_get_color(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_COLOR_NODE_H__ */
