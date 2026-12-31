/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK renderer (CPU-only implementation). */
#ifndef __GSK_RENDERER_H__
#define __GSK_RENDERER_H__

#include <gsk/gsktypes.h>
#include <gsk/gskrendernode.h>
#include <gdk/gdksurface.h>

/**
 * SECTION:gskrenderer
 * @title: Renderer
 * @short_description: CPU renderer for render node trees
 *
 * CPU renderer for render node trees
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_RENDERER:
 *
 * Gets the #GType of #GskRenderer.
 *
 * Since: 4.0
 */
#define GSK_TYPE_RENDERER (gsk_renderer_get_type())
/**
 * gsk_renderer_get_type:
 *
 * Returns the #GType identifier for #GskRenderer.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_renderer_get_type(void);
/**
 * GskRenderer:
 *
 * Renders a #GskRenderNode tree to a surface.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GskRenderer, gsk_renderer, GSK, RENDERER, GObject)

/**
 * GskRendererClass:
 * @parent_class: parent class
 * @realize: realize the renderer for a surface
 * @realize_for_display: realize the renderer without a surface
 * @unrealize: release renderer resources
 * @render_texture: render a node tree to an offscreen texture
 * @render: render a node tree
 * @padding: reserved for future class expansion
 *
 * Class structure of #GskRenderer. Subclasses implement the backend
 * virtual methods (the default #GskRenderer implementation is the CPU
 * backend; #GskVulkanRenderer is currently a stub).
 *
 * Since: 4.0
 */
struct _GskRendererClass {
	GObjectClass parent_class;

	gboolean (*realize)(GskRenderer *renderer, GdkSurface *surface, GError **error);
	gboolean (*realize_for_display)(GskRenderer *renderer, GdkDisplay *display,
					GError **error);
	void (*unrealize)(GskRenderer *renderer);
	GdkTexture *(*render_texture)(GskRenderer *renderer, GskRenderNode *root,
				      const graphene_rect_t *viewport);
	void (*render)(GskRenderer *renderer, GskRenderNode *root,
		       const cairo_region_t *region);

	gpointer padding[4];
};

/**
 * gsk_renderer_new_for_surface:
 * @surface: a #GdkSurface
 *
 * Creates a new #GskRenderer for @surface.
 *
 * The `GSK_RENDERER` environment variable selects the renderer backend:
 * `cpu` (default, also `cairo`) or `vulkan` (currently an API stub; see
 * #GskVulkanRenderer). `GSK_RENDERER=help` prints the supported values.
 * Unknown values warn and fall back to the CPU renderer.
 *
 * Returns: (transfer full) (nullable) a new #GskRenderer
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderer *gsk_renderer_new_for_surface(GdkSurface *surface);
/**
 * gsk_renderer_get_surface:
 * @renderer: a #GskRenderer
 *
 * Returns the surface associated with @renderer, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSurface *gsk_renderer_get_surface(GskRenderer *renderer);
/**
 * gsk_renderer_realize:
 * @renderer: a #GskRenderer
 * @surface: (nullable) a #GdkSurface
 * @error: (out) (nullable) return location for a #GError
 *
 * Realizes @renderer for @surface.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gsk_renderer_realize(GskRenderer *renderer, GdkSurface *surface,
					 GError **error);
/**
 * gsk_renderer_realize_for_display:
 * @renderer: a #GskRenderer
 * @display: a #GdkDisplay
 * @error: (out) (nullable) return location for a #GError
 *
 * Realizes @renderer for @display without a surface.
 *
 * Returns: %TRUE on success, %FALSE with @error set
 *
 * Since: 4.14
 */
DTK_PUBLIC gboolean gsk_renderer_realize_for_display(GskRenderer *renderer,
						     GdkDisplay *display, GError **error);
/**
 * gsk_renderer_unrealize:
 * @renderer: a #GskRenderer
 *
 * Unrealizes @renderer and releases rendering resources.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_renderer_unrealize(GskRenderer *renderer);
/**
 * gsk_renderer_render_texture:
 * @renderer: a #GskRenderer
 * @root: the root #GskRenderNode
 * @viewport: (nullable) the viewport to render, or %NULL
 *
 * Renders @root into an offscreen #GdkTexture.
 *
 * The CPU backend renders into a premultiplied ARGB surface and copies the
 * result into a #GdkTexture. The Vulkan stub does not realize and returns
 * %NULL.
 *
 * Returns: (transfer full) (nullable) a new #GdkTexture
 *
 * Since: 4.14
 */
DTK_PUBLIC GdkTexture *gsk_renderer_render_texture(GskRenderer *renderer,
						   GskRenderNode *root,
						   const graphene_rect_t *viewport);
/**
 * gsk_renderer_is_realized:
 * @renderer: a #GskRenderer
 *
 * Returns whether @renderer is realized.
 *
 * Returns: %TRUE if @renderer is realized
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gsk_renderer_is_realized(GskRenderer *renderer);
/**
 * gsk_renderer_render:
 * @renderer: a #GskRenderer
 * @root: the root #GskRenderNode
 * @region: (nullable) the damaged region, or %NULL to render the full target
 *
 * Renders @root with @renderer.
 *
 * If @region is non-%NULL only damaged rectangle areas are cleared and drawn;
 * the CPU renderer supports the implemented node types and ignores unsupported
 * ones.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_renderer_render(GskRenderer *renderer, GskRenderNode *root,
				    const cairo_region_t *region);

G_END_DECLS

#endif /* __GSK_RENDERER_H__ */
