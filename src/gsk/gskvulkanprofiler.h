/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal Sysprof hook points for the future Vulkan renderer.
 *
 * The Vulkan renderer itself is still a stub.  These helpers give the future
 * backend a stable, already-tested set of marks/spans and counters in the
 * GSK group, while compiling to empty inline no-ops when DTK is built with
 * -Dsysprof=disabled and doing nothing until a capture is active.
 *
 * Marks/spans (all have a duration in nanoseconds):
 *   GSK/vulkan.frame       CPU frame record/submit span (size, passes, draws)
 *   GSK/vulkan.gpu_frame   device/GPU timestamp span (frame, gpu ns)
 *   GSK/vulkan.upload      texture/staging upload (bytes, dimensions)
 *   GSK/vulkan.draw        render-pass draw recording/execution
 *   GSK/vulkan.submit      queue submit (queue, command buffers)
 *   GSK/vulkan.present     swapchain acquire/present (image, direct)
 *   GSK/vulkan.pipeline    pipeline/shader compilation or lookup (cache hit)
 *   GSK/vulkan.memory      memory accounting snapshot (bytes, allocations)
 *
 * Counters (category GSK): vulkan_frames, vulkan_gpu_time_ns,
 * vulkan_frame_time_ns, vulkan_uploads, vulkan_upload_bytes,
 * vulkan_draws, vulkan_render_passes, vulkan_submits, vulkan_cmd_buffers,
 * vulkan_presents, vulkan_pipeline_compiles, vulkan_pipeline_cache_hits,
 * vulkan_memory_bytes, vulkan_allocations.
 */
#ifndef DTK_GSK_VULKAN_PROFILER_H
#define DTK_GSK_VULKAN_PROFILER_H

#include <glib.h>

G_BEGIN_DECLS

#ifdef DTK_ENABLE_SYSPROF

void dtk_gsk_vulkan_profiler_frame(guint64 duration_ns, guint32 width, guint32 height,
				   guint32 draw_calls, guint32 render_passes);
void dtk_gsk_vulkan_profiler_gpu_frame(guint64 gpu_time_ns, guint32 frame_number);
void dtk_gsk_vulkan_profiler_upload(guint64 duration_ns, gsize bytes, guint32 width,
				    guint32 height);
void dtk_gsk_vulkan_profiler_draw(guint64 duration_ns, guint32 draw_calls,
				  guint32 render_passes);
void dtk_gsk_vulkan_profiler_submit(guint64 duration_ns, guint32 queue_index,
				    guint32 command_buffers);
void dtk_gsk_vulkan_profiler_present(guint64 duration_ns, guint32 image_index,
				     gboolean direct);
void dtk_gsk_vulkan_profiler_pipeline(guint64 duration_ns, gboolean cache_hit);
void dtk_gsk_vulkan_profiler_memory(int64_t bytes, int64_t allocations);

#else /* !DTK_ENABLE_SYSPROF */

static inline void dtk_gsk_vulkan_profiler_frame(guint64 duration_ns, guint32 width,
						 guint32 height, guint32 draw_calls,
						 guint32 render_passes)
{
	(void)duration_ns; (void)width; (void)height; (void)draw_calls; (void)render_passes;
}
static inline void dtk_gsk_vulkan_profiler_gpu_frame(guint64 gpu_time_ns, guint32 frame_number)
{
	(void)gpu_time_ns; (void)frame_number;
}
static inline void dtk_gsk_vulkan_profiler_upload(guint64 duration_ns, gsize bytes,
						  guint32 width, guint32 height)
{
	(void)duration_ns; (void)bytes; (void)width; (void)height;
}
static inline void dtk_gsk_vulkan_profiler_draw(guint64 duration_ns, guint32 draw_calls,
						guint32 render_passes)
{
	(void)duration_ns; (void)draw_calls; (void)render_passes;
}
static inline void dtk_gsk_vulkan_profiler_submit(guint64 duration_ns, guint32 queue_index,
						  guint32 command_buffers)
{
	(void)duration_ns; (void)queue_index; (void)command_buffers;
}
static inline void dtk_gsk_vulkan_profiler_present(guint64 duration_ns, guint32 image_index,
						   gboolean direct)
{
	(void)duration_ns; (void)image_index; (void)direct;
}
static inline void dtk_gsk_vulkan_profiler_pipeline(guint64 duration_ns, gboolean cache_hit)
{
	(void)duration_ns; (void)cache_hit;
}
static inline void dtk_gsk_vulkan_profiler_memory(int64_t bytes, int64_t allocations)
{
	(void)bytes; (void)allocations;
}

#endif /* DTK_ENABLE_SYSPROF */

G_END_DECLS

#endif /* DTK_GSK_VULKAN_PROFILER_H */
