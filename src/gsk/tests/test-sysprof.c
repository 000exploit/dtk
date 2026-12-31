/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Sysprof integration test (built only with -Dsysprof=enabled|auto).
 *
 * Exercises the GLib main loop, GTK layout/paint/snapshot/render/present,
 * GSK CPU rendering and GDK event/surface paths in a headless child process,
 * then verifies the generated capture with sysprof_capture_reader:
 *   - DTK_SYSPROF_CAPTURE standalone file capture
 *   - sysprof-cli --use-trace-fd capture when the tool is installed
 *   - DTK_SYSPROF=0 produces no capture file
 *   - default inactive path runs without crash and emits no capture
 *   - DTK_SYSPROF=1 forced active path without a writer runs without crash
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include <sysprof-capture.h>

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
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

static gboolean quit_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}

static int exercise_app(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-sysprof: gtk_init_check failed\n");
		return 1;
	}
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Sysprof");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));

	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);

	/* Request every frame-clock phase once so capture verification sees the
	 * complete phase timeline, not only the phases GTK asks for. */
	gdk_frame_clock_request_phase(clock,
		GDK_FRAME_CLOCK_PHASE_FLUSH_EVENTS |
		GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT |
		GDK_FRAME_CLOCK_PHASE_UPDATE |
		GDK_FRAME_CLOCK_PHASE_LAYOUT |
		GDK_FRAME_CLOCK_PHASE_PAINT |
		GDK_FRAME_CLOCK_PHASE_RESUME_EVENTS |
		GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);

	/* Main loop iteration with timeout/idle/frame sources. */
	g_timeout_add(15, quit_cb, loop);
	g_main_loop_run(loop);

	/* Texture creation exercises GDK texture upload marks/counters. */
	static const guint8 pixels[4 * 4 * 4] = { 0xff, 0x80, 0x40, 0xff };
	GdkTexture *texture = gdk_texture_new_from_data(4, 4, 16,
							GDK_MEMORY_R8G8B8A8_PREMULTIPLIED,
							pixels);
	CHECK(texture != NULL);
	if (texture)
		g_object_unref(texture);

	/* Input dispatch through GDK for pointer/key/touch/scroll marks. */
	gdk_headless_inject_pointer_motion(surface, 40.0, 50.0);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	gdk_headless_inject_key(surface, TRUE, 'a');
	gdk_headless_inject_key(surface, FALSE, 'a');
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, 50.0, 60.0);
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, 50.0, 60.0);
	gdk_headless_inject_scroll(surface, 0.0, -10.0);

	/* Force another layout/paint/present cycle. */
	gtk_label_set_text(GTK_LABEL(label), "Changed");
	gdk_display_sync(display);
	g_timeout_add(5, quit_cb, loop);
	g_main_loop_run(loop);

	g_main_loop_unref(loop);
	gtk_window_destroy(GTK_WINDOW(window));
	return 0;
}

typedef struct {
	GHashTable *marks;
	GHashTable *counter_names;
	int total_marks;
	int span_marks;
	int counter_defs;
	int counter_sets;
	int event_motion;
	int event_button;
	int event_key;
	int event_touch;
	int event_scroll;
} CaptureInfo;

static void capture_info_clear(CaptureInfo *info)
{
	if (info->marks)
		g_hash_table_destroy(info->marks);
	if (info->counter_names)
		g_hash_table_destroy(info->counter_names);
	memset(info, 0, sizeof(*info));
}

static int read_capture(const char *path, CaptureInfo *info)
{
	SysprofCaptureReader *reader;
	SysprofCaptureFrameType type;

	memset(info, 0, sizeof(*info));
	info->marks = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	info->counter_names = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	reader = sysprof_capture_reader_new(path);
	if (!reader) {
		fprintf(stderr, "test-sysprof: cannot open capture %s\n", path);
		return 1;
	}
	while (sysprof_capture_reader_peek_type(reader, &type)) {
		if (type == SYSPROF_CAPTURE_FRAME_MARK) {
			const SysprofCaptureMark *mark =
				sysprof_capture_reader_read_mark(reader);
			if (!mark)
				break;
			char *key = g_strdup_printf("%s/%s", mark->group, mark->name);
			g_hash_table_replace(info->marks, key, GINT_TO_POINTER(1));
			info->total_marks++;
			if (mark->duration > 0)
				info->span_marks++;
			if (strcmp(mark->group, "GDK") == 0 &&
			    strcmp(mark->name, "event.dispatch") == 0) {
				if (strstr(mark->message, "motion"))
					info->event_motion++;
				if (strstr(mark->message, "button"))
					info->event_button++;
				if (strstr(mark->message, "key"))
					info->event_key++;
				if (strstr(mark->message, "touch"))
					info->event_touch++;
				if (strstr(mark->message, "scroll"))
					info->event_scroll++;
			}
		} else if (type == SYSPROF_CAPTURE_FRAME_CTRDEF) {
			const SysprofCaptureCounterDefine *def =
				sysprof_capture_reader_read_counter_define(reader);
			if (!def)
				break;
			info->counter_defs++;
			for (uint32_t i = 0; i < def->n_counters; i++)
				g_hash_table_replace(info->counter_names,
						     g_strdup(def->counters[i].name),
						     GINT_TO_POINTER(1));
		} else if (type == SYSPROF_CAPTURE_FRAME_CTRSET) {
			const SysprofCaptureCounterSet *set =
				sysprof_capture_reader_read_counter_set(reader);
			if (!set)
				break;
			info->counter_sets++;
		} else {
			if (!sysprof_capture_reader_skip(reader))
				break;
		}
	}
	sysprof_capture_reader_unref(reader);
	return 0;
}

static void check_required_marks(const CaptureInfo *info, const char *label)
{
	static const char *required[] = {
		"GLib/main.iterate",
		"GLib/main.prepare",
		"GLib/main.check",
		"GLib/main.poll",
		"GLib/main.dispatch",
		"GLib/source.dispatch",
		"GTK/frame.layout",
		"GTK/frame.paint",
		"GTK/frame.snapshot",
		"GTK/frame.render",
		"GTK/frame.present",
		"GTK/frame.damage",
		"GSK/cpu.render",
		"GDK/event.dispatch",
		"GDK/display.sync",
		"GDK/surface.present",
		"GDK/frame.clock",
		"GDK/frame.advance",
		"GDK/frame.phase.flush_events",
		"GDK/frame.phase.before_paint",
		"GDK/frame.phase.update",
		"GDK/frame.phase.layout",
		"GDK/frame.phase.paint",
		"GDK/frame.phase.resume_events",
		"GDK/frame.phase.after_paint",
		"GDK/headless.present",
		"GDK/texture.upload",
		"GSK/cpu.clear",
		"GSK/cpu.draw",
	};
	static const char *required_counters[] = {
		"frames",
		"damage_pixels",
		"damage_rects",
		"layouts",
		"frame_advances",
		"texture_uploads",
		"texture_bytes",
		"render_calls",
		"render_pixels",
	};

	if (info->total_marks == 0) {
		fprintf(stderr, "test-sysprof: %s: no marks captured\n", label);
		failures++;
	}
	for (size_t i = 0; i < G_N_ELEMENTS(required); i++) {
		if (!g_hash_table_lookup(info->marks, required[i])) {
			fprintf(stderr, "test-sysprof: %s: missing mark %s\n", label,
				required[i]);
			failures++;
		}
	}
	if (info->span_marks == 0) {
		fprintf(stderr, "test-sysprof: %s: no timed spans captured\n", label);
		failures++;
	}
	if (!info->event_motion || !info->event_button || !info->event_key ||
	    !info->event_touch || !info->event_scroll) {
		fprintf(stderr,
			"test-sysprof: %s: missing GDK event labels "
			"(motion=%d button=%d key=%d touch=%d scroll=%d)\n",
			label, info->event_motion, info->event_button, info->event_key,
			info->event_touch, info->event_scroll);
		failures++;
	}
	if (info->counter_sets == 0) {
		fprintf(stderr, "test-sysprof: %s: missing counter sets (defs=%d sets=%d)\n",
			label, info->counter_defs, info->counter_sets);
		failures++;
	}
	for (size_t i = 0; i < G_N_ELEMENTS(required_counters); i++) {
		if (!g_hash_table_lookup(info->counter_names, required_counters[i])) {
			fprintf(stderr, "test-sysprof: %s: missing counter %s\n", label,
				required_counters[i]);
			failures++;
		}
	}
}

static int wait_child(pid_t pid)
{
	int status = 0;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR)
			return -1;
	}
	if (!WIFEXITED(status))
		return -1;
	return WEXITSTATUS(status);
}

static int run_env_child(const char *capture, const char *force, const char *label)
{
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) {
		fprintf(stderr, "test-sysprof: fork failed for %s\n", label);
		return 1;
	}
	if (pid == 0) {
		unsetenv("SYSPROF_TRACE_FD");
		unsetenv("SYSPROF_CONTROL_FD");
		unsetenv("DTK_SYSPROF");
		unsetenv("DTK_SYSPROF_CAPTURE");
		if (capture)
			setenv("DTK_SYSPROF_CAPTURE", capture, 1);
		if (force)
			setenv("DTK_SYSPROF", force, 1);
		setenv("GDK_BACKEND", "headless", 1);
		setenv("GSK_RENDERER", "cpu", 1);
		int rc = exercise_app();
		fflush(NULL);
		exit(rc);
	}
	int rc = wait_child(pid);
	if (rc != 0) {
		fprintf(stderr, "test-sysprof: %s child failed (status=%d)\n", label, rc);
		return 1;
	}
	return 0;
}

static char *find_program(const char *name)
{
	const char *path = getenv("PATH");
	char *copy;
	char *save = NULL;
	char *result = NULL;

	if (!path)
		path = "/usr/bin:/bin";
	copy = strdup(path);
	if (!copy)
		return NULL;
	for (char *tok = strtok_r(copy, ":", &save); tok; tok = strtok_r(NULL, ":", &save)) {
		char candidate[PATH_MAX];
		if (snprintf(candidate, sizeof(candidate), "%s/%s", tok, name) >=
		    (int)sizeof(candidate))
			continue;
		if (access(candidate, X_OK) == 0) {
			result = strdup(candidate);
			break;
		}
	}
	free(copy);
	return result;
}

static int run_under_sysprof_cli(const char *cli, const char *self, const char *capture)
{
	char *ld_env = NULL;
	const char *ld_path = getenv("LD_LIBRARY_PATH");

	if (ld_path && *ld_path)
		ld_env = g_strdup_printf("LD_LIBRARY_PATH=%s", ld_path);
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) {
		g_free(ld_env);
		return 1;
	}
	if (pid == 0) {
		/* Keep DTK's uninstalled LD_LIBRARY_PATH away from sysprof-cli
		 * (which must use system GLib), but pass it to our exercise child
		 * through sysprof-cli's --env option. */
		unsetenv("LD_LIBRARY_PATH");
		unsetenv("DTK_SYSPROF");
		unsetenv("DTK_SYSPROF_CAPTURE");
		unsetenv("SYSPROF_TRACE_FD");
		unsetenv("SYSPROF_CONTROL_FD");
		setenv("GDK_BACKEND", "headless", 1);
		setenv("GSK_RENDERER", "cpu", 1);
		if (ld_env) {
			execl(cli, cli, "--use-trace-fd", "--no-perf", "--no-decode",
			      "--no-sysprofd", "--no-cpu", "--no-disk", "--no-memory",
			      "--no-network", "--no-battery", "--force", capture, "-e",
			      ld_env, "--", self, "--exercise", (char *)NULL);
		} else {
			execl(cli, cli, "--use-trace-fd", "--no-perf", "--no-decode",
			      "--no-sysprofd", "--no-cpu", "--no-disk", "--no-memory",
			      "--no-network", "--no-battery", "--force", capture, "--",
			      self, "--exercise", (char *)NULL);
		}
		_exit(127);
	}
	int rc = wait_child(pid);
	g_free(ld_env);
	return rc;
}

static char *temp_capture_path(const char *suffix)
{
	static unsigned int counter;
	const char *tmp = getenv("TMPDIR");
	if (!tmp || !*tmp)
		tmp = "/tmp";
	return g_strdup_printf("%s/dtk-sysprof-%ld-%u-%s", tmp, (long)getpid(),
			       ++counter, suffix);
}

static void remove_file(const char *path)
{
	if (path)
		unlink(path);
}

static int test_sysprof_cli_merge(const char *input)
{
	char *cli = find_program("sysprof-cli");
	char *merged = temp_capture_path("cli-merge.syscap");
	CaptureInfo info;

	if (!cli) {
		g_free(merged);
		return 0;
	}
	remove_file(merged);
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) {
		g_free(cli);
		g_free(merged);
		return 1;
	}
	if (pid == 0) {
		int fd = open(merged, O_WRONLY | O_CREAT | O_TRUNC, 0600);
		if (fd < 0)
			_exit(126);
		dup2(fd, STDOUT_FILENO);
		close(fd);
		unsetenv("LD_LIBRARY_PATH");
		execl(cli, cli, "--merge", input, input, (char *)NULL);
		_exit(127);
	}
	int rc = wait_child(pid);
	if (rc == 0) {
		CHECK(access(merged, R_OK) == 0);
		if (read_capture(merged, &info) == 0) {
			check_required_marks(&info, "sysprof-cli-merge");
			capture_info_clear(&info);
		} else {
			failures++;
		}
	} else {
		fprintf(stderr, "test-sysprof: sysprof-cli --merge failed (status=%d)\n", rc);
		failures++;
	}
	remove_file(merged);
	g_free(cli);
	g_free(merged);
	return 0;
}

static int test_env_capture(void)
{
	char *path = temp_capture_path("env.syscap");
	CaptureInfo info;

	remove_file(path);
	if (run_env_child(path, NULL, "env-capture") != 0) {
		remove_file(path);
		g_free(path);
		return 1;
	}
	CHECK(access(path, R_OK) == 0);
	if (read_capture(path, &info) == 0) {
		check_required_marks(&info, "env-capture");
		capture_info_clear(&info);
	} else {
		failures++;
	}
	test_sysprof_cli_merge(path);
	remove_file(path);
	g_free(path);
	return 0;
}

static int test_sysprof_cli(const char *self)
{
	char *cli = find_program("sysprof-cli");
	char *path = temp_capture_path("cli.syscap");
	CaptureInfo info;

	if (!cli) {
		printf("test-sysprof: sysprof-cli not found, skipping trace-fd check\n");
		g_free(path);
		return 0;
	}
	remove_file(path);
	int rc = run_under_sysprof_cli(cli, self, path);
	if (rc == 127) {
		printf("test-sysprof: sysprof-cli could not execute, skipping\n");
	} else if (rc != 0) {
		fprintf(stderr, "test-sysprof: sysprof-cli failed (status=%d)\n", rc);
		failures++;
	} else {
		CHECK(access(path, R_OK) == 0);
		if (read_capture(path, &info) == 0) {
			check_required_marks(&info, "sysprof-cli");
			capture_info_clear(&info);
		} else {
			failures++;
		}
	}
	remove_file(path);
	g_free(path);
	g_free(cli);
	return 0;
}

static int test_disabled_and_inactive(void)
{
	char *path = temp_capture_path("disabled.syscap");

	/* DTK_SYSPROF=0 must not create or write a capture. */
	remove_file(path);
	if (run_env_child(path, "0", "disabled-env") != 0) {
		remove_file(path);
		g_free(path);
		return 1;
	}
	struct stat st;
	CHECK(stat(path, &st) != 0 && errno == ENOENT);

	/* Forced active path without a writer must not crash. */
	remove_file(path);
	if (run_env_child(NULL, "1", "forced-active") != 0) {
		remove_file(path);
		g_free(path);
		return 1;
	}

	/* Default inactive path with no capture environment must not crash. */
	if (run_env_child(NULL, NULL, "inactive") != 0) {
		remove_file(path);
		g_free(path);
		return 1;
	}
	remove_file(path);
	g_free(path);
	return 0;
}

int main(int argc, char **argv)
{
	alarm(90);
	if (argc > 1 && strcmp(argv[1], "--exercise") == 0)
		return exercise_app();

	char self[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
	if (n > 0) {
		self[n] = '\0';
	} else if (!realpath(argv[0], self)) {
		fprintf(stderr, "test-sysprof: cannot resolve self path\n");
		return 1;
	}

	test_env_capture();
	test_sysprof_cli(self);
	test_disabled_and_inactive();

	if (failures) {
		fprintf(stderr, "test-sysprof: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-sysprof: all checks passed\n");
	return 0;
}
