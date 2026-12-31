/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK render node base API. */
#ifndef __GSK_RENDER_NODE_H__
#define __GSK_RENDER_NODE_H__

#include <gsk/gsktypes.h>
#include <gsk/gskenums.h>
#include <gsk/gskroundedrect.h>
#include <gdk/gdkrgba.h>

/**
 * SECTION:gskrendernode
 * @title: Render Nodes
 * @short_description: Base render node API
 *
 * Base render node API
 */

G_BEGIN_DECLS

/**
 * GskColorStop:
 * @offset: the offset of the color stop, in the range 0..1
 * @color: the color at the given offset
 *
 * A color stop in a gradient node.
 *
 * Since: 4.0
 */
typedef struct _GskColorStop GskColorStop;
struct _GskColorStop {
	float offset;
	GdkRGBA color;
};


#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskRenderNode:
 *
 * Base type for render tree nodes.
 *
 * Since: 4.0
 */
/**
 * GSK_TYPE_RENDER_NODE:
 *
 * Gets the #GType of #GskRenderNode.
 *
 * Since: 4.0
 */
#define GSK_TYPE_RENDER_NODE (gsk_render_node_get_type())
/**
 * gsk_render_node_get_type:
 *
 * Returns the boxed #GType of #GskRenderNode.
 *
 * Returns: the #GType of #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_render_node_get_type(void);

/**
 * gsk_render_node_ref:
 * @node: a #GskRenderNode
 *
 * Increases the reference count of @node.
 *
 * Returns: (transfer full) @node
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gsk_render_node_ref(GskRenderNode *node);
/**
 * gsk_render_node_unref:
 * @node: a #GskRenderNode
 *
 * Decreases the reference count of @node and frees it at zero.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_render_node_unref(GskRenderNode *node);
/**
 * gsk_render_node_get_node_type:
 * @node: a #GskRenderNode
 *
 * Returns the #GskRenderNodeType of @node.
 *
 * Returns: the #GskRenderNodeType
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNodeType gsk_render_node_get_node_type(const GskRenderNode *node);
/**
 * gsk_render_node_get_bounds:
 * @node: a #GskRenderNode
 * @bounds: (out) return location for the bounds
 *
 * Retrieves the bounding rectangle of @node.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_render_node_get_bounds(GskRenderNode *node, graphene_rect_t *bounds);
/**
 * gsk_render_node_get_children:
 * @self: the instance
 * @n_children: (out) the number of children
 *
 * Returns the child nodes of @node.
 *
 * The returned array is owned by @node; @n_children receives the child count.
 *
 * Returns: (transfer none) (nullable) the array of child nodes, or %NULL
 *
 * Since: 4.22
 */
DTK_PUBLIC GskRenderNode **gsk_render_node_get_children(GskRenderNode *self, gsize *n_children);
/**
 * gsk_render_node_get_opaque_rect:
 * @self: the instance
 * @out_opaque: (out) return location for the out opaque
 *
 * Retrieves the largest opaque rectangle inside @node, if any.
 *
 * Returns: %TRUE if an opaque rectangle was found
 *
 * Since: 4.16
 */
DTK_PUBLIC gboolean gsk_render_node_get_opaque_rect(GskRenderNode *self,
						    graphene_rect_t *out_opaque);
/**
 * gsk_render_node_serialize:
 * @node: a #GskRenderNode
 *
 * Serializes @node to a #GBytes.
 *
 * Serialization is not implemented in DTK yet and this function always returns
 * %NULL.
 *
 * Returns: (transfer full) (nullable) always %NULL because serialization is not implemented
 *
 * Since: 4.0
 */
DTK_PUBLIC GBytes *gsk_render_node_serialize(GskRenderNode *node);
/**
 * gsk_render_node_write_to_file:
 * @node: a #GskRenderNode
 * @filename: the filename
 * @error: (out) (nullable) return location for a #GError
 *
 * Serializes @node to a file.
 *
 * Serialization is not implemented in DTK yet; this function sets @error and
 * returns %FALSE.
 *
 * Returns: %FALSE with @error set because serialization is not implemented
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gsk_render_node_write_to_file(GskRenderNode *node, const char *filename,
						  GError **error);

G_END_DECLS

#endif /* __GSK_RENDER_NODE_H__ */
