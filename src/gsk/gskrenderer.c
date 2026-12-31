/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK renderer abstraction and CPU implementation.
 *
 * GskRenderer is a derivable renderer with backend vfuncs in
 * GskRendererClass. The default (base) renderer is the CPU backend:
 *
 *   The renderer owns a premultiplied ARGB8888 paint surface sized from the
 *   viewport configured by GDK/GTK, or borrows a backend-owned direct-present
 *   target via dtk_gsk_renderer_set_direct_target()/set_external_target().
 *   Frames are damage-aware: only dirty rectangles are cleared and re-rendered
 *   through clipped paint canvases, untouched target pixels are preserved and
 *   nodes outside the damage clip are skipped during traversal. GDK backends
 *   obtain the target through dtk_gsk_renderer_get_target() when presenting
 *   (headless copies only damaged rects to the front buffer; Wayland renders
 *   directly into wl_shm buffers and reads dtk_gsk_renderer_get_damage()).
 *   Direct targets are borrowed, never freed by the renderer, and detaching
 *   preserves last_damage for the caller.
 *
 * GskVulkanRenderer is currently an API/selection stub: it can be created
 * (including via GSK_RENDERER=vulkan) and fails realization with a clear
 * unsupported error.
 * TODO: Vulkan - implement a real backend using the renderer vtable and a
 * backend-neutral render-target abstraction.
 */
#include "gsk-private.h"
#include "dtk-profiler.h"

#include <gdk/gdktexture.h>

typedef DtkGskRendererPrivate GskRendererPrivate;

DTK_PROFILER_COUNTER_DECL(dtk_gsk_render_calls_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_render_pixels_counter);

G_DEFINE_TYPE_WITH_PRIVATE(GskRenderer, gsk_renderer, G_TYPE_OBJECT)

DtkGskRendererPrivate *dtk_gsk_renderer_get_priv(GskRenderer *renderer)
{
	return g_type_instance_get_private((GTypeInstance *)renderer, GSK_TYPE_RENDERER);
}

static void gsk_renderer_finalize(GObject *object)
{
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(GSK_RENDERER(object));
	if (priv->target_owned && priv->target)
		dtk_paint_surface_free(priv->target);
	priv->target = NULL;
	priv->external_target = NULL;
	priv->target_owned = FALSE;
	priv->pending_damage = NULL;
	dtk_region_free(&priv->last_damage);
	G_OBJECT_CLASS(gsk_renderer_parent_class)->finalize(object);
}

/* ------------------------------------------------------------------ */
/* CPU backend vfuncs                                                  */
/* ------------------------------------------------------------------ */

static gboolean cpu_renderer_realize(GskRenderer *renderer, GdkSurface *surface, GError **error)
{
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (priv->realized)
		return TRUE;
	if (!surface)
		surface = priv->surface;
	if (!surface) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "cannot realize renderer without a surface");
		return FALSE;
	}
	priv->surface = surface;
	priv->realized = TRUE;
	return TRUE;
}

static gboolean cpu_renderer_realize_for_display(GskRenderer *renderer, GdkDisplay *display,
						 GError **error)
{
	(void)display;
	(void)error;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	priv->realized = TRUE;
	return TRUE;
}

static void cpu_renderer_unrealize(GskRenderer *renderer)
{
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	priv->realized = FALSE;
	priv->has_content = FALSE;
	if (priv->target_owned && priv->target)
		dtk_paint_surface_free(priv->target);
	priv->target = NULL;
	priv->external_target = NULL;
	priv->target_owned = FALSE;
	priv->width = 0;
	priv->height = 0;
	dtk_region_clear(&priv->last_damage);
}

static void cpu_render_damage(GskRenderer *renderer, GskRenderNode *root, const DtkRegion *damage)
{
	DTK_PROFILER_SCOPE_DECL(render_scope);
	if (!renderer || !root)
		return;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (!priv->realized || !priv->backend_is_cpu)
		return;
	if (!priv->target) {
		int w = priv->width > 0 ? priv->width : 1;
		int h = priv->height > 0 ? priv->height : 1;
		int scale = priv->scale > 0 ? priv->scale : 1;
		priv->width = w;
		priv->height = h;
		priv->scale = scale;
		priv->target = dtk_paint_surface_new(w * scale, h * scale,
						     DTK_PAINT_ARGB8888);
		priv->target_owned = TRUE;
		priv->has_content = FALSE;
	}
	DtkPaintSurface *target = priv->target;
	if (!target || !target->pixels || target->width <= 0 || target->height <= 0 ||
	    target->stride <= 0 || (gint64)target->width * 4 > target->stride)
		return;
	DtkRect surface_rect = { 0, 0, target->width, target->height };
	DtkRegion effective;
	dtk_region_init(&effective);
	gboolean full = !priv->has_content || !damage;
	if (!full) {
		for (guint i = 0; i < damage->n_rects; i++) {
			DtkRect clipped;
			if (dtk_rect_intersect(&damage->rects[i], &surface_rect, &clipped))
				dtk_region_add(&effective, &clipped);
		}
		if (dtk_region_is_empty(&effective)) {
			/* Nothing visible changed: keep the existing target pixels. */
			dtk_region_clear(&priv->last_damage);
			dtk_region_free(&effective);
			return;
		}
	} else {
		dtk_region_add(&effective, &surface_rect);
	}

#ifdef DTK_ENABLE_SYSPROF
	guint64 effective_pixels = 0;
	for (guint i = 0; i < effective.n_rects; i++) {
		if (effective.rects[i].width > 0 && effective.rects[i].height > 0)
			effective_pixels += (guint64)effective.rects[i].width *
					    (guint64)effective.rects[i].height;
	}
#endif
	DTK_PROFILER_SCOPE_BEGINF(render_scope, "GSK", "cpu.render",
				  "rects=%u pixels=%" G_GUINT64_FORMAT " full=%d",
				  effective.n_rects, effective_pixels, full ? 1 : 0);
	DTK_PROFILER_COUNTER_ENSURE(dtk_gsk_render_calls_counter, "GSK",
				    "render_calls", "cumulative CPU render calls");
	DTK_PROFILER_COUNTER_ENSURE(dtk_gsk_render_pixels_counter, "GSK",
				    "render_pixels", "cumulative CPU rendered pixels");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_render_calls_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_render_pixels_counter,
				 (int64_t)effective_pixels);
	DTK_PROFILER_SCOPE_DECL(clear_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(clear_scope, "GSK", "cpu.clear",
				  "rects=%u pixels=%" G_GUINT64_FORMAT,
				  effective.n_rects, effective_pixels);
	if (full) {
		dtk_paint_surface_clear(target, 0);
	} else {
		for (guint i = 0; i < effective.n_rects; i++)
			dtk_paint_surface_clear_rect(target, &effective.rects[i], 0);
	}
	DTK_PROFILER_SCOPE_END(clear_scope);
	dtk_region_clear(&priv->last_damage);
	dtk_region_union(&priv->last_damage, &effective);
	DTK_PROFILER_SCOPE_DECL(draw_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(draw_scope, "GSK", "cpu.draw",
				  "rects=%u pixels=%" G_GUINT64_FORMAT,
				  effective.n_rects, effective_pixels);
	for (guint i = 0; i < effective.n_rects; i++) {
		DtkPaintCanvas canvas;
		dtk_canvas_init_with_clip(&canvas, target, &effective.rects[i]);
		dtk_gsk_render_node_draw(root, &canvas);
	}
	DTK_PROFILER_SCOPE_END(draw_scope);
	DTK_PROFILER_SCOPE_END(render_scope);
	dtk_region_free(&effective);
	priv->has_content = TRUE;
}

static void cpu_renderer_render(GskRenderer *renderer, GskRenderNode *root,
				const cairo_region_t *region)
{
	(void)region;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	cpu_render_damage(renderer, root, priv->pending_damage);
}

static GdkTexture *cpu_renderer_render_texture(GskRenderer *renderer, GskRenderNode *root,
					       const graphene_rect_t *viewport)
{
	g_return_val_if_fail(GSK_IS_RENDERER(renderer), NULL);
	if (!root)
		return NULL;
	int width = viewport ? (int)(viewport->size.width + 0.999f) : 0;
	int height = viewport ? (int)(viewport->size.height + 0.999f) : 0;
	if (width <= 0 || height <= 0 || width > 32767 || height > 32767 ||
	    (guint64)width * (guint64)height > 16u * 1024u * 1024u)
		return NULL;
	DtkPaintSurface *surface = dtk_paint_surface_new(width, height, DTK_PAINT_ARGB8888);
	if (!surface)
		return NULL;
	DTK_PROFILER_SCOPE_DECL(tex_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(tex_scope, "GSK", "render_texture",
				  "size=%dx%d", width, height);
	dtk_paint_surface_clear(surface, 0);
	DtkRect rect = { 0, 0, width, height };
	DtkPaintCanvas canvas;
	dtk_canvas_init_with_clip(&canvas, surface, &rect);
	dtk_gsk_render_node_draw(root, &canvas);
	DTK_PROFILER_SCOPE_END(tex_scope);
	/* surface->pixels is a native-endian 0xAARRGGBB word buffer: its byte
	 * order is B,G,R,A on little-endian and A,R,G,B on big-endian hosts. */
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	GdkTexture *texture = gdk_texture_new_from_data(width, height, surface->stride,
						       GDK_MEMORY_A8R8G8B8_PREMULTIPLIED,
						       surface->pixels);
#else
	GdkTexture *texture = gdk_texture_new_from_data(width, height, surface->stride,
						       GDK_MEMORY_B8G8R8A8_PREMULTIPLIED,
						       surface->pixels);
#endif
	dtk_paint_surface_free(surface);
	return texture;
}

static void gsk_renderer_class_init(GskRendererClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gsk_renderer_finalize;
	klass->realize = cpu_renderer_realize;
	klass->realize_for_display = cpu_renderer_realize_for_display;
	klass->unrealize = cpu_renderer_unrealize;
	klass->render_texture = cpu_renderer_render_texture;
	klass->render = cpu_renderer_render;
}

static void gsk_renderer_init(GskRenderer *self)
{
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(self);
	priv->scale = 1;
	priv->backend_is_cpu = TRUE;
	priv->pending_damage = NULL;
	dtk_region_init(&priv->last_damage);
}

/* ------------------------------------------------------------------ */
/* Public renderer API                                                 */
/* ------------------------------------------------------------------ */

GskRenderer *gsk_renderer_new_for_surface(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), NULL);
	const char *name = g_getenv("GSK_RENDERER");
	GskRenderer *renderer;
	if (name && g_ascii_strcasecmp(name, "vulkan") == 0) {
		renderer = gsk_vulkan_renderer_new();
	} else if (name && g_ascii_strcasecmp(name, "help") == 0) {
		g_printerr("Supported arguments for GSK_RENDERER environment variable:\n"
			   "    cpu     - Use the CPU renderer (default)\n"
			   "    cairo   - Alias for the CPU renderer\n"
			   "    vulkan  - Use the Vulkan renderer (API stub, TODO: Vulkan)\n"
			   "    help    - Print this help\n");
		renderer = g_object_new(GSK_TYPE_RENDERER, NULL);
	} else if (!name || !*name || g_ascii_strcasecmp(name, "cpu") == 0 ||
		   g_ascii_strcasecmp(name, "cairo") == 0) {
		renderer = g_object_new(GSK_TYPE_RENDERER, NULL);
	} else {
		g_warning("Unrecognized renderer \"%s\". Try GSK_RENDERER=help", name);
		renderer = g_object_new(GSK_TYPE_RENDERER, NULL);
	}
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	priv->surface = surface;
	return renderer;
}

GdkSurface *gsk_renderer_get_surface(GskRenderer *renderer)
{
	g_return_val_if_fail(GSK_IS_RENDERER(renderer), NULL);
	return dtk_gsk_renderer_get_priv(renderer)->surface;
}

gboolean gsk_renderer_realize(GskRenderer *renderer, GdkSurface *surface, GError **error)
{
	g_return_val_if_fail(GSK_IS_RENDERER(renderer), FALSE);
	GskRendererClass *klass = GSK_RENDERER_GET_CLASS(renderer);
	if (!klass->realize) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "renderer backend does not implement realize");
		return FALSE;
	}
	return klass->realize(renderer, surface, error);
}

gboolean gsk_renderer_realize_for_display(GskRenderer *renderer, GdkDisplay *display,
					  GError **error)
{
	g_return_val_if_fail(GSK_IS_RENDERER(renderer), FALSE);
	GskRendererClass *klass = GSK_RENDERER_GET_CLASS(renderer);
	if (!klass->realize_for_display) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "renderer backend does not implement realize_for_display");
		return FALSE;
	}
	return klass->realize_for_display(renderer, display, error);
}

void gsk_renderer_unrealize(GskRenderer *renderer)
{
	g_return_if_fail(GSK_IS_RENDERER(renderer));
	GskRendererClass *klass = GSK_RENDERER_GET_CLASS(renderer);
	if (klass->unrealize)
		klass->unrealize(renderer);
}

gboolean gsk_renderer_is_realized(GskRenderer *renderer)
{
	g_return_val_if_fail(GSK_IS_RENDERER(renderer), FALSE);
	return dtk_gsk_renderer_get_priv(renderer)->realized;
}

GdkTexture *gsk_renderer_render_texture(GskRenderer *renderer, GskRenderNode *root,
					const graphene_rect_t *viewport)
{
	g_return_val_if_fail(GSK_IS_RENDERER(renderer), NULL);
	GskRendererClass *klass = GSK_RENDERER_GET_CLASS(renderer);
	if (!klass->render_texture)
		return NULL;
	return klass->render_texture(renderer, root, viewport);
}

/* ------------------------------------------------------------------ */
/* Internal rendering/direct-present hooks (CPU target management)     */
/* ------------------------------------------------------------------ */

void dtk_gsk_renderer_set_viewport(GskRenderer *renderer, int width, int height, int scale)
{
	if (!renderer)
		return;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (!priv->backend_is_cpu)
		return;
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (scale < 1)
		scale = 1;
	if (priv->width == width && priv->height == height && priv->scale == scale) {
		if (priv->target)
			return;
		if (priv->direct_capable)
			return;
	}
	if (scale > 0 && (gint64)width * scale > G_MAXINT)
		return;
	if (scale > 0 && (gint64)height * scale > G_MAXINT)
		return;
	priv->width = width;
	priv->height = height;
	priv->scale = scale;
	if (priv->external_target) {
		gint64 expected_w = (gint64)width * scale;
		gint64 expected_h = (gint64)height * scale;
		if (priv->external_target->width == expected_w &&
		    priv->external_target->height == expected_h) {
			/* Same target geometry, but viewport changed: force a full
			 * redraw and keep the borrowed target attached. */
			priv->has_content = FALSE;
			return;
		}
		/* The borrowed external target no longer matches the viewport.
		 * Detach it without freeing it and fall back to an owned target
		 * of the new size. */
		priv->external_target = NULL;
		priv->target = NULL;
		priv->target_owned = FALSE;
	}
	if (priv->target_owned && priv->target)
		dtk_paint_surface_free(priv->target);
	priv->target = NULL;
	priv->target_owned = FALSE;
	priv->has_content = FALSE;
	if (priv->direct_capable)
		return;
	/* Integer scaling is encoded into the target size; the canvas draws
	 * in unscaled logical coordinates, so non-1 scales are not yet
	 * supported by the rasterizer (GDK backends report scale 1). */
	priv->target = dtk_paint_surface_new(width * scale, height * scale,
					     DTK_PAINT_ARGB8888);
	priv->target_owned = TRUE;
}

void dtk_gsk_renderer_set_direct_capable(GskRenderer *renderer, gboolean capable)
{
	if (!renderer)
		return;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	priv->direct_capable = capable != FALSE;
}

void dtk_gsk_renderer_set_external_target(GskRenderer *renderer, DtkPaintSurface *target)
{
	if (!renderer)
		return;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (!priv->backend_is_cpu)
		return;
	if (target == priv->external_target && (target != NULL || priv->target == NULL))
		return;
	if (target == NULL) {
		if (!priv->external_target)
			return;
		priv->external_target = NULL;
		priv->target = NULL;
		priv->target_owned = FALSE;
		priv->has_content = FALSE;
		dtk_region_clear(&priv->last_damage);
		if (priv->width > 0 && priv->height > 0) {
			priv->target = dtk_paint_surface_new(
				priv->width * (priv->scale > 0 ? priv->scale : 1),
				priv->height * (priv->scale > 0 ? priv->scale : 1),
				DTK_PAINT_ARGB8888);
			priv->target_owned = TRUE;
		}
		return;
	}
	if (priv->target_owned && priv->target)
		dtk_paint_surface_free(priv->target);
	priv->external_target = target;
	priv->target = target;
	priv->target_owned = FALSE;
	priv->has_content = FALSE;
	dtk_region_clear(&priv->last_damage);
}

gboolean dtk_gsk_renderer_set_direct_target(GskRenderer *renderer,
					    DtkPaintSurface *target, int width,
					    int height, int scale,
					    gboolean has_content)
{
	if (!renderer || !target)
		return FALSE;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (!priv->backend_is_cpu)
		return FALSE;
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (scale < 1)
		scale = 1;
	if ((gint64)width * scale > G_MAXINT || (gint64)height * scale > G_MAXINT)
		return FALSE;
	int expected_w = width * scale;
	int expected_h = height * scale;
	if (target->width != expected_w || target->height != expected_h)
		return FALSE;
	if (target->width <= 0 || target->height <= 0 || target->stride <= 0 ||
	    !target->pixels || (gint64)target->width * 4 > target->stride)
		return FALSE;
	if (priv->target_owned && priv->target) {
		dtk_paint_surface_free(priv->target);
		priv->target = NULL;
		priv->target_owned = FALSE;
	}
	if (priv->external_target != target)
		dtk_region_clear(&priv->last_damage);
	priv->external_target = target;
	priv->target = target;
	priv->target_owned = FALSE;
	priv->width = width;
	priv->height = height;
	priv->scale = scale;
	priv->has_content = has_content != FALSE;
	return TRUE;
}

void dtk_gsk_renderer_detach_external_target(GskRenderer *renderer)
{
	if (!renderer)
		return;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (!priv->external_target)
		return;
	priv->external_target = NULL;
	if (!priv->target_owned)
		priv->target = NULL;
	priv->target_owned = FALSE;
	priv->has_content = FALSE;
	/* Keep width/height/scale and last_damage; the next render lazily
	 * allocates an owned target of the same viewport size. */
}

gboolean dtk_gsk_renderer_has_content(GskRenderer *renderer)
{
	if (!renderer)
		return FALSE;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	return priv->backend_is_cpu && priv->target != NULL &&
	       priv->target->pixels != NULL && priv->has_content;
}

DtkPaintSurface *dtk_gsk_renderer_get_target(GskRenderer *renderer)
{
	if (!renderer)
		return NULL;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	return priv->backend_is_cpu ? priv->target : NULL;
}

const DtkRegion *dtk_gsk_renderer_get_damage(GskRenderer *renderer)
{
	if (!renderer)
		return NULL;
	return &dtk_gsk_renderer_get_priv(renderer)->last_damage;
}

void dtk_gsk_renderer_render(GskRenderer *renderer, GskRenderNode *root, const DtkRegion *damage)
{
	if (!renderer || !root)
		return;
	DtkGskRendererPrivate *priv = dtk_gsk_renderer_get_priv(renderer);
	if (!priv->realized)
		return;
	GskRendererClass *klass = GSK_RENDERER_GET_CLASS(renderer);
	if (!klass->render)
		return;
	priv->pending_damage = damage;
	klass->render(renderer, root, NULL);
	priv->pending_damage = NULL;
}

void gsk_renderer_render(GskRenderer *renderer, GskRenderNode *root, const cairo_region_t *region)
{
	g_return_if_fail(GSK_IS_RENDERER(renderer));
	GskRendererClass *klass = GSK_RENDERER_GET_CLASS(renderer);
	if (!klass->render)
		return;
	klass->render(renderer, root, region);
}

/* ------------------------------------------------------------------ */
/* Vulkan renderer stub (TODO: Vulkan)                                 */
/* ------------------------------------------------------------------ */

struct _GskVulkanRenderer {
	GskRenderer parent_instance;
};

struct _GskVulkanRendererClass {
	GskRendererClass parent_class;
};

G_DEFINE_TYPE(GskVulkanRenderer, gsk_vulkan_renderer, GSK_TYPE_RENDERER)

static gboolean gsk_vulkan_renderer_realize(GskRenderer *renderer, GdkSurface *surface,
					    GError **error)
{
	(void)renderer;
	(void)surface;
	/* TODO: Vulkan - create VkInstance/device/queue, pipelines, WSI and
	 * render-target support. Until then realization fails cleanly. */
	g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "Vulkan renderer is not implemented yet (TODO: Vulkan)");
	return FALSE;
}

static gboolean gsk_vulkan_renderer_realize_for_display(GskRenderer *renderer,
							GdkDisplay *display,
							GError **error)
{
	(void)renderer;
	(void)display;
	/* TODO: Vulkan - offscreen realization without a surface. */
	g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "Vulkan renderer is not implemented yet (TODO: Vulkan)");
	return FALSE;
}

static void gsk_vulkan_renderer_unrealize(GskRenderer *renderer)
{
	/* TODO: Vulkan - destroy device resources. */
	if (GSK_RENDERER_CLASS(gsk_vulkan_renderer_parent_class)->unrealize)
		GSK_RENDERER_CLASS(gsk_vulkan_renderer_parent_class)->unrealize(renderer);
}

static void gsk_vulkan_renderer_render(GskRenderer *renderer, GskRenderNode *root,
				       const cairo_region_t *region)
{
	(void)renderer;
	(void)root;
	(void)region;
	/* TODO: Vulkan - encode/record and submit a frame.  Once implemented,
	 * wrap the frame/upload/draw/submit/present/pipeline/memory steps with
	 * the hook points in gskvulkanprofiler.h (GSK/vulkan.* marks and
	 * vulkan_* counters; compiled out when -Dsysprof=disabled). */
}

static GdkTexture *gsk_vulkan_renderer_render_texture(GskRenderer *renderer,
						      GskRenderNode *root,
						      const graphene_rect_t *viewport)
{
	(void)renderer;
	(void)root;
	(void)viewport;
	/* TODO: Vulkan - render offscreen and read back into GdkTexture. */
	return NULL;
}

static void gsk_vulkan_renderer_class_init(GskVulkanRendererClass *klass)
{
	GskRendererClass *renderer_class = GSK_RENDERER_CLASS(klass);
	renderer_class->realize = gsk_vulkan_renderer_realize;
	renderer_class->realize_for_display = gsk_vulkan_renderer_realize_for_display;
	renderer_class->unrealize = gsk_vulkan_renderer_unrealize;
	renderer_class->render = gsk_vulkan_renderer_render;
	renderer_class->render_texture = gsk_vulkan_renderer_render_texture;
}

static void gsk_vulkan_renderer_init(GskVulkanRenderer *self)
{
	DtkGskRendererPrivate *priv =
		dtk_gsk_renderer_get_priv(GSK_RENDERER(self));
	priv->backend_is_cpu = FALSE;
	priv->realized = FALSE;
	priv->target = NULL;
	priv->external_target = NULL;
	priv->target_owned = FALSE;
	priv->has_content = FALSE;
}

GskRenderer *gsk_vulkan_renderer_new(void)
{
	return GSK_RENDERER(g_object_new(GSK_TYPE_VULKAN_RENDERER, NULL));
}
