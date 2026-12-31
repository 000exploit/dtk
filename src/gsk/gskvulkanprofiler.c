/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Sysprof hook points for the future Vulkan renderer (see header).
 *
 * No code here runs unless DTK was built with -Dsysprof=enabled|auto, the
 * Vulkan backend calls a hook, and a capture is active.  The current Vulkan
 * renderer is a stub, so this file only exists to make the hooks testable
 * and ready before the renderer lands.
 */
#include "gskvulkanprofiler.h"
#include "dtk-profiler.h"

#include <stdio.h>

DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_frames_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_gpu_time_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_frame_time_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_uploads_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_upload_bytes_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_draws_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_render_passes_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_submits_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_cmd_buffers_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_presents_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_pipeline_compiles_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_pipeline_cache_hits_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_memory_bytes_counter);
DTK_PROFILER_COUNTER_DECL(dtk_gsk_vulkan_allocations_counter);

#define VULKAN_COUNTER(counter, variable, name, description) \
	do { \
		DTK_PROFILER_COUNTER_ENSURE(variable, "GSK", name, description); \
	} while (0)

static void emit_span(guint64 duration_ns, const char *mark, const char *message)
{
	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	dtk_profiler_mark_duration("GSK", mark, (int64_t)duration_ns, message);
}

void dtk_gsk_vulkan_profiler_frame(guint64 duration_ns, guint32 width, guint32 height,
				   guint32 draw_calls, guint32 render_passes)
{
	char message[128];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(frames, dtk_gsk_vulkan_frames_counter, "vulkan_frames",
		       "cumulative Vulkan frames");
	VULKAN_COUNTER(frame_time, dtk_gsk_vulkan_frame_time_counter,
		       "vulkan_frame_time_ns", "cumulative Vulkan frame CPU time (ns)");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_frames_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_frame_time_counter, (int64_t)duration_ns);
	snprintf(message, sizeof(message), "size=%ux%u draws=%u passes=%u",
		 width, height, draw_calls, render_passes);
	emit_span(duration_ns, "vulkan.frame", message);
}

void dtk_gsk_vulkan_profiler_gpu_frame(guint64 gpu_time_ns, guint32 frame_number)
{
	char message[96];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(gpu_time, dtk_gsk_vulkan_gpu_time_counter, "vulkan_gpu_time_ns",
		       "cumulative GPU frame time (ns)");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_gpu_time_counter, (int64_t)gpu_time_ns);
	snprintf(message, sizeof(message), "frame=%u gpu_time_ns=%" G_GUINT64_FORMAT,
		 frame_number, gpu_time_ns);
	emit_span(gpu_time_ns, "vulkan.gpu_frame", message);
}

void dtk_gsk_vulkan_profiler_upload(guint64 duration_ns, gsize bytes, guint32 width,
				    guint32 height)
{
	char message[128];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(uploads, dtk_gsk_vulkan_uploads_counter, "vulkan_uploads",
		       "cumulative Vulkan texture uploads");
	VULKAN_COUNTER(upload_bytes, dtk_gsk_vulkan_upload_bytes_counter,
		       "vulkan_upload_bytes", "cumulative Vulkan upload bytes");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_uploads_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_upload_bytes_counter, (int64_t)bytes);
	snprintf(message, sizeof(message), "size=%ux%u bytes=%" G_GSIZE_FORMAT,
		 width, height, bytes);
	emit_span(duration_ns, "vulkan.upload", message);
}

void dtk_gsk_vulkan_profiler_draw(guint64 duration_ns, guint32 draw_calls,
				  guint32 render_passes)
{
	char message[96];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(draws, dtk_gsk_vulkan_draws_counter, "vulkan_draws",
		       "cumulative Vulkan draw calls");
	VULKAN_COUNTER(passes, dtk_gsk_vulkan_render_passes_counter,
		       "vulkan_render_passes", "cumulative Vulkan render passes");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_draws_counter, (int64_t)draw_calls);
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_render_passes_counter,
				 (int64_t)render_passes);
	snprintf(message, sizeof(message), "draws=%u passes=%u", draw_calls,
		 render_passes);
	emit_span(duration_ns, "vulkan.draw", message);
}

void dtk_gsk_vulkan_profiler_submit(guint64 duration_ns, guint32 queue_index,
				    guint32 command_buffers)
{
	char message[96];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(submits, dtk_gsk_vulkan_submits_counter, "vulkan_submits",
		       "cumulative Vulkan queue submits");
	VULKAN_COUNTER(cmd_buffers, dtk_gsk_vulkan_cmd_buffers_counter,
		       "vulkan_cmd_buffers", "cumulative Vulkan command buffers");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_submits_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_cmd_buffers_counter,
				 (int64_t)command_buffers);
	snprintf(message, sizeof(message), "queue=%u cmd_buffers=%u", queue_index,
		 command_buffers);
	emit_span(duration_ns, "vulkan.submit", message);
}

void dtk_gsk_vulkan_profiler_present(guint64 duration_ns, guint32 image_index,
				     gboolean direct)
{
	char message[96];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(presents, dtk_gsk_vulkan_presents_counter, "vulkan_presents",
		       "cumulative Vulkan presents");
	DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_presents_counter, 1);
	snprintf(message, sizeof(message), "image=%u direct=%d", image_index,
		 direct ? 1 : 0);
	emit_span(duration_ns, "vulkan.present", message);
}

void dtk_gsk_vulkan_profiler_pipeline(guint64 duration_ns, gboolean cache_hit)
{
	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(compiles, dtk_gsk_vulkan_pipeline_compiles_counter,
		       "vulkan_pipeline_compiles",
		       "cumulative Vulkan pipeline compilations");
	VULKAN_COUNTER(cache_hits, dtk_gsk_vulkan_pipeline_cache_hits_counter,
		       "vulkan_pipeline_cache_hits",
		       "cumulative Vulkan pipeline cache hits");
	if (cache_hit)
		DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_pipeline_cache_hits_counter, 1);
	else
		DTK_PROFILER_COUNTER_ADD(dtk_gsk_vulkan_pipeline_compiles_counter, 1);
	emit_span(duration_ns, "vulkan.pipeline",
		  cache_hit ? "cache_hit=1" : "cache_hit=0");
}

void dtk_gsk_vulkan_profiler_memory(int64_t bytes, int64_t allocations)
{
	char message[96];

	if (!DTK_PROFILER_IS_ACTIVE())
		return;
	VULKAN_COUNTER(memory, dtk_gsk_vulkan_memory_bytes_counter, "vulkan_memory_bytes",
		       "Vulkan allocated device memory bytes");
	VULKAN_COUNTER(allocs, dtk_gsk_vulkan_allocations_counter, "vulkan_allocations",
		       "Vulkan memory allocations");
	DTK_PROFILER_COUNTER_SET(dtk_gsk_vulkan_memory_bytes_counter, bytes);
	DTK_PROFILER_COUNTER_SET(dtk_gsk_vulkan_allocations_counter, allocations);
	snprintf(message, sizeof(message), "bytes=%" G_GINT64_FORMAT
		 " allocations=%" G_GINT64_FORMAT, bytes, allocations);
	dtk_profiler_markf("GSK", "vulkan.memory", "%s", message);
}
