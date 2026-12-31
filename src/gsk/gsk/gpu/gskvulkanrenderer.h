/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK Vulkan renderer (API stub for future backend).
 *
 * The type and constructor exist so applications, tests and renderer
 * selection code can be written ahead of the actual Vulkan backend.
 * TODO: Vulkan - implement a real GskVulkanRenderer backend (device/queue
 * selection, pipelines for GSK node types, offscreen layers, WSI/DRM
 * presentation and CPU readback fallback).
 */
#ifndef __GSK_VULKAN_RENDERER_H__
#define __GSK_VULKAN_RENDERER_H__

#include <gsk/gsktypes.h>

/**
 * SECTION:gskvulkanrenderer
 * @title: Vulkan Renderer
 * @short_description: Vulkan renderer API stub for future GPU acceleration
 *
 * Vulkan renderer API stub. The public type and constructor follow GTK 4.24
 * so renderer selection and application code can be written today; the
 * actual Vulkan backend is not implemented yet (TODO: Vulkan) and
 * realization fails cleanly with an unsupported error.
 *
 * Since: 4.24
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GSK_TYPE_VULKAN_RENDERER:
 *
 * Gets the #GType of #GskVulkanRenderer.
 *
 * Since: 4.24
 */
#define GSK_TYPE_VULKAN_RENDERER (gsk_vulkan_renderer_get_type())
/**
 * GSK_VULKAN_RENDERER:
 * @obj: a #GskRenderer
 *
 * Casts @obj to a #GskVulkanRenderer.
 *
 * Since: 4.24
 */
#define GSK_VULKAN_RENDERER(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), GSK_TYPE_VULKAN_RENDERER, GskVulkanRenderer))
/**
 * GSK_IS_VULKAN_RENDERER:
 * @obj: a #GskRenderer
 *
 * Checks whether @obj is a #GskVulkanRenderer.
 *
 * Since: 4.24
 */
#define GSK_IS_VULKAN_RENDERER(obj) \
	(G_TYPE_CHECK_INSTANCE_TYPE((obj), GSK_TYPE_VULKAN_RENDERER))
/**
 * GSK_VULKAN_RENDERER_CLASS:
 * @klass: a #GskRendererClass
 *
 * Casts @klass to a #GskVulkanRendererClass.
 *
 * Since: 4.24
 */
#define GSK_VULKAN_RENDERER_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), GSK_TYPE_VULKAN_RENDERER, GskVulkanRendererClass))
/**
 * GSK_IS_VULKAN_RENDERER_CLASS:
 * @klass: a #GskRendererClass
 *
 * Checks whether @klass is a #GskVulkanRendererClass.
 *
 * Since: 4.24
 */
#define GSK_IS_VULKAN_RENDERER_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_TYPE((klass), GSK_TYPE_VULKAN_RENDERER))
/**
 * GSK_VULKAN_RENDERER_GET_CLASS:
 * @obj: a #GskRenderer
 *
 * Gets the class structure of @obj.
 *
 * Since: 4.24
 */
#define GSK_VULKAN_RENDERER_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), GSK_TYPE_VULKAN_RENDERER, GskVulkanRendererClass))

/**
 * GskVulkanRenderer:
 *
 * A #GskRenderer that renders render node trees with Vulkan.
 *
 * In DTK this is currently an API/selection stub: the type can be
 * instantiated, including through `GSK_RENDERER=vulkan`, but realization
 * fails cleanly with an unsupported error until the backend is implemented.
 *
 * Since: 4.24
 */
typedef struct _GskVulkanRenderer GskVulkanRenderer;
/**
 * GskVulkanRendererClass:
 *
 * Class structure of #GskVulkanRenderer.
 *
 * Since: 4.24
 */
typedef struct _GskVulkanRendererClass GskVulkanRendererClass;

/**
 * gsk_vulkan_renderer_get_type:
 *
 * Returns the #GType identifier of #GskVulkanRenderer.
 *
 * Returns: the #GType of #GskVulkanRenderer
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gsk_vulkan_renderer_get_type(void);
/**
 * gsk_vulkan_renderer_new:
 *
 * Creates a new #GskVulkanRenderer.
 *
 * The returned renderer can be constructed and inspected, but realization
 * currently fails with an unsupported error because the Vulkan backend is
 * not implemented yet.
 *
 * Returns: (transfer full) a new #GskVulkanRenderer
 *
 * Since: 4.24
 */
DTK_PUBLIC GskRenderer *gsk_vulkan_renderer_new(void);

G_END_DECLS

#endif /* __GSK_VULKAN_RENDERER_H__ */
