/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Sysprof test for the future-Vulkan renderer hook points (built only when
 * -Dsysprof=enabled|auto).  Verifies the stubs emit compatible GSK marks and
 * counters while active and leave DTK_SYSPROF=0 completely silent. */
#include "gskvulkanprofiler.h"

#include <sysprof-capture.h>

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static int exercise(void)
{
	dtk_gsk_vulkan_profiler_frame(2500000, 1280, 720, 12, 2);
	dtk_gsk_vulkan_profiler_gpu_frame(1800000, 7);
	dtk_gsk_vulkan_profiler_upload(300000, 1280 * 720 * 4, 1280, 720);
	dtk_gsk_vulkan_profiler_draw(900000, 12, 2);
	dtk_gsk_vulkan_profiler_submit(150000, 0, 3);
	dtk_gsk_vulkan_profiler_present(250000, 2, TRUE);
	dtk_gsk_vulkan_profiler_pipeline(400000, FALSE);
	dtk_gsk_vulkan_profiler_pipeline(1000, TRUE);
	dtk_gsk_vulkan_profiler_memory(64 * 1024 * 1024, 17);
	return 0;
}

static char *capture_path(const char *suffix)
{
	const char *tmp = getenv("TMPDIR");
	if (!tmp || !*tmp)
		tmp = "/tmp";
	return g_strdup_printf("%s/dtk-sysprof-vulkan-%ld-%s", tmp, (long)getpid(),
			       suffix);
}

static int wait_child(pid_t pid)
{
	int status = 0;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR)
			return -1;
	}
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int run_child(const char *path, const char *force, const char *label)
{
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0)
		return 1;
	if (pid == 0) {
		unsetenv("SYSPROF_TRACE_FD");
		unsetenv("SYSPROF_CONTROL_FD");
		unsetenv("DTK_SYSPROF");
		unsetenv("DTK_SYSPROF_CAPTURE");
		if (path)
			setenv("DTK_SYSPROF_CAPTURE", path, 1);
		if (force)
			setenv("DTK_SYSPROF", force, 1);
		exit(exercise());
	}
	int rc = wait_child(pid);
	if (rc != 0)
		fprintf(stderr, "test-sysprof-vulkan: %s child failed (%d)\n", label, rc);
	return rc;
}

int main(void)
{
	alarm(60);
	char *path = capture_path("vulkan.syscap");
	unlink(path);
	CHECK(run_child(path, NULL, "capture") == 0);
	CHECK(access(path, R_OK) == 0);

	static const char *required_marks[] = {
		"vulkan.frame", "vulkan.gpu_frame", "vulkan.upload", "vulkan.draw",
		"vulkan.submit", "vulkan.present", "vulkan.pipeline", "vulkan.memory",
	};
	static const char *required_counters[] = {
		"vulkan_frames", "vulkan_gpu_time_ns", "vulkan_frame_time_ns",
		"vulkan_uploads", "vulkan_upload_bytes", "vulkan_draws",
		"vulkan_render_passes", "vulkan_submits", "vulkan_cmd_buffers",
		"vulkan_presents", "vulkan_pipeline_compiles",
		"vulkan_pipeline_cache_hits", "vulkan_memory_bytes",
		"vulkan_allocations",
	};
	GHashTable *marks = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	GHashTable *counters = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	SysprofCaptureReader *reader = sysprof_capture_reader_new(path);
	CHECK(reader != NULL);
	if (reader) {
		SysprofCaptureFrameType type;
		while (sysprof_capture_reader_peek_type(reader, &type)) {
			if (type == SYSPROF_CAPTURE_FRAME_MARK) {
				const SysprofCaptureMark *mark =
					sysprof_capture_reader_read_mark(reader);
				if (!mark)
					break;
				CHECK(strcmp(mark->group, "GSK") == 0);
				g_hash_table_replace(marks, g_strdup(mark->name),
						     GINT_TO_POINTER(1));
			} else if (type == SYSPROF_CAPTURE_FRAME_CTRDEF) {
				const SysprofCaptureCounterDefine *def =
					sysprof_capture_reader_read_counter_define(reader);
				if (!def)
					break;
				for (uint32_t i = 0; i < def->n_counters; i++)
					g_hash_table_replace(counters,
							     g_strdup(def->counters[i].name),
							     GINT_TO_POINTER(1));
			} else if (!sysprof_capture_reader_skip(reader)) {
				break;
			}
		}
		sysprof_capture_reader_unref(reader);
	}
	for (size_t i = 0; i < G_N_ELEMENTS(required_marks); i++)
		CHECK(g_hash_table_lookup(marks, required_marks[i]) != NULL);
	for (size_t i = 0; i < G_N_ELEMENTS(required_counters); i++)
		CHECK(g_hash_table_lookup(counters, required_counters[i]) != NULL);
	g_hash_table_destroy(marks);
	g_hash_table_destroy(counters);
	unlink(path);

	/* DTK_SYSPROF=0 must suppress everything. */
	unlink(path);
	CHECK(run_child(path, "0", "disabled") == 0);
	struct stat st;
	CHECK(stat(path, &st) != 0 && errno == ENOENT);

	unlink(path);
	g_free(path);
	if (failures) {
		fprintf(stderr, "test-sysprof-vulkan: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-sysprof-vulkan: all checks passed\n");
	return 0;
}
