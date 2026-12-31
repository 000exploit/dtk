/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Tests for GskRenderer backend selection and the GskVulkanRenderer stub. */
#include <gdk/gdk.h>
#include <gsk/gsk.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

int main(void)
{
	GdkDisplay *display = gdk_display_open("headless");
	CHECK(display != NULL);
	if (!display)
		return 1;
	GdkSurface *surface = gdk_surface_new_toplevel(display);
	CHECK(surface != NULL);

	/* Default / cpu selection gives the base CPU renderer. */
	unsetenv("GSK_RENDERER");
	GskRenderer *cpu = gsk_renderer_new_for_surface(surface);
	CHECK(cpu != NULL && GSK_IS_RENDERER(cpu));
	CHECK(!GSK_IS_VULKAN_RENDERER(cpu));
	GError *error = NULL;
	CHECK(gsk_renderer_realize(cpu, surface, &error));
	CHECK(error == NULL);
	CHECK(gsk_renderer_is_realized(cpu));
	GskRenderNode *node = gsk_color_node_new(&(GdkRGBA){ 1.0f, 0.0f, 0.0f, 1.0f },
						 &GRAPHENE_RECT_INIT(0, 0, 4, 3));
	CHECK(node != NULL);
	GdkTexture *texture = gsk_renderer_render_texture(cpu, node,
							  &GRAPHENE_RECT_INIT(0, 0, 4, 3));
	CHECK(texture != NULL);
	if (texture) {
		CHECK(gdk_texture_get_width(texture) == 4);
		CHECK(gdk_texture_get_height(texture) == 3);
		g_object_unref(texture);
	}
	gsk_render_node_unref(node);
	gsk_renderer_unrealize(cpu);
	CHECK(!gsk_renderer_is_realized(cpu));
	g_object_unref(cpu);

	/* Explicit cpu/cairo are accepted. */
	setenv("GSK_RENDERER", "cairo", 1);
	GskRenderer *cairo = gsk_renderer_new_for_surface(surface);
	CHECK(cairo != NULL && !GSK_IS_VULKAN_RENDERER(cairo));
	g_object_unref(cairo);

	/* Vulkan constructor exists and has the right type hierarchy. */
	GskRenderer *direct = gsk_vulkan_renderer_new();
	CHECK(direct != NULL);
	CHECK(GSK_IS_RENDERER(direct));
	CHECK(GSK_IS_VULKAN_RENDERER(direct));
	CHECK(g_type_is_a(GSK_TYPE_VULKAN_RENDERER, GSK_TYPE_RENDERER));
	error = NULL;
	CHECK(!gsk_renderer_realize(direct, surface, &error));
	CHECK(error != NULL && strstr(error->message, "Vulkan") != NULL &&
	      strstr(error->message, "TODO") != NULL);
	g_clear_error(&error);
	CHECK(!gsk_renderer_is_realized(direct));
	error = NULL;
	CHECK(!gsk_renderer_realize_for_display(direct, display, &error));
	CHECK(error != NULL && strstr(error->message, "Vulkan") != NULL);
	g_clear_error(&error);
	/* Rendering on an unrealized stub is a safe no-op. */
	node = gsk_color_node_new(&(GdkRGBA){ 0.0f, 1.0f, 0.0f, 1.0f },
				  &GRAPHENE_RECT_INIT(0, 0, 2, 2));
	gsk_renderer_render(direct, node, NULL);
	CHECK(gsk_renderer_render_texture(direct, node,
					  &GRAPHENE_RECT_INIT(0, 0, 2, 2)) == NULL);
	gsk_render_node_unref(node);
	gsk_renderer_unrealize(direct);
	g_object_unref(direct);

	/* GSK_RENDERER=vulkan selects the stub. */
	setenv("GSK_RENDERER", "vulkan", 1);
	GskRenderer *selected = gsk_renderer_new_for_surface(surface);
	CHECK(selected != NULL && GSK_IS_VULKAN_RENDERER(selected));
	error = NULL;
	CHECK(!gsk_renderer_realize(selected, surface, &error));
	CHECK(error != NULL && strstr(error->message, "TODO: Vulkan") != NULL);
	g_clear_error(&error);
	g_object_unref(selected);

	/* Unknown values fall back to the CPU renderer with a warning. */
	setenv("GSK_RENDERER", "no-such-renderer", 1);
	GskRenderer *fallback = gsk_renderer_new_for_surface(surface);
	CHECK(fallback != NULL && !GSK_IS_VULKAN_RENDERER(fallback));
	g_object_unref(fallback);
	unsetenv("GSK_RENDERER");

	gdk_surface_destroy(surface);
	gdk_display_close(display);
	if (failures)
		fprintf(stderr, "test-renderer-stub: %d failure(s)\n", failures);
	return failures ? 1 : 0;
}
