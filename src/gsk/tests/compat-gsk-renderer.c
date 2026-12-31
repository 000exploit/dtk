/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Shared source-compatibility probe for GskVulkanRenderer construction.
 * Compiles and runs against both DTK and upstream GTK 4.24. */
#include <gtk/gtk.h>

int main(void)
{
	GskRenderer *renderer = gsk_vulkan_renderer_new();
	if (!renderer)
		return 1;
	if (!GSK_IS_RENDERER(renderer) || !GSK_IS_VULKAN_RENDERER(renderer)) {
		g_object_unref(renderer);
		return 2;
	}
	if (!g_type_is_a(GSK_TYPE_VULKAN_RENDERER, GSK_TYPE_RENDERER)) {
		g_object_unref(renderer);
		return 3;
	}
	g_object_unref(renderer);
	return 0;
}
