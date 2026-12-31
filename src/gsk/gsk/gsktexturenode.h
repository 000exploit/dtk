/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK texture node. */
#ifndef __GSK_TEXTURE_NODE_H__
#define __GSK_TEXTURE_NODE_H__

#include <gsk/gskrendernode.h>
#include <gdk/gdktexture.h>

/**
 * SECTION:gsktexturenode
 * @title: Texture Nodes
 * @short_description: Texture render nodes
 *
 * Texture render nodes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_TEXTURE_NODE:
 *
 * Gets the #GType of #GskTextureNode.
 *
 * Since: 4.0
 */
#define GSK_TYPE_TEXTURE_NODE (gsk_texture_node_get_type())
/**
 * gsk_texture_node_get_type:
 *
 * Returns the #GType identifier for #GskTextureNode.
 *
 * Returns: the #GType of #GskTextureNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_texture_node_get_type(void);
/**
 * gsk_texture_node_new:
 * @texture: a #GdkTexture
 * @bounds: the bounds to draw the texture into
 *
 * Creates a new render node drawing @texture scaled into @bounds.
 *
 * The node takes a reference on @texture and copies @bounds.
 *
 * Returns: (transfer full) a new #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_texture_node_new(GdkTexture *texture,
					       const graphene_rect_t *bounds);
/**
 * gsk_texture_node_get_texture:
 * @node: a #GskRenderNode
 *
 * Returns the texture of @node.
 *
 * Returns: (transfer none) (nullable) the texture
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkTexture *gsk_texture_node_get_texture(const GskRenderNode *node);

G_END_DECLS

#endif /* __GSK_TEXTURE_NODE_H__ */
