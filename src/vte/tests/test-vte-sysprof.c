/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* VTE Sysprof capture test (built only with -Dsysprof=enabled|auto). */
#include <vte/vte.h>
#include <gtk/gtk.h>
#include <sysprof-capture.h>

#include <errno.h>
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

static gboolean quit_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}

static int exercise(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-vte-sysprof: gtk_init_check failed\n");
		return 1;
	}
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 200);
	VteTerminal *term = VTE_TERMINAL(vte_terminal_new());
	vte_terminal_set_size(term, 40, 10);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(term));
	gtk_window_present(GTK_WINDOW(window));
	const char *text = "hello sysprof\r\nsecond line\r\n";
	vte_terminal_feed(term, text, (gssize)strlen(text));
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(25, quit_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
	gtk_window_destroy(GTK_WINDOW(window));
	return 0;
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

int main(int argc, char **argv)
{
	alarm(60);
	if (argc > 1 && strcmp(argv[1], "--exercise") == 0)
		return exercise();
	const char *tmp = getenv("TMPDIR");
	if (!tmp || !*tmp)
		tmp = "/tmp";
	char path[512];
	snprintf(path, sizeof(path), "%s/dtk-vte-sysprof-%ld.syscap", tmp,
		 (long)getpid());
	unlink(path);
	fflush(NULL);
	pid_t pid = fork();
	if (pid == 0) {
		unsetenv("SYSPROF_TRACE_FD");
		unsetenv("SYSPROF_CONTROL_FD");
		unsetenv("DTK_SYSPROF");
		setenv("DTK_SYSPROF_CAPTURE", path, 1);
		exit(exercise());
	}
	CHECK(pid >= 0 && wait_child(pid) == 0);
	CHECK(access(path, R_OK) == 0);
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
				if (strcmp(mark->group, "VTE") == 0) {
					char *key = g_strdup_printf("VTE/%s", mark->name);
					g_hash_table_replace(marks, key,
							     GINT_TO_POINTER(1));
				}
			} else if (type == SYSPROF_CAPTURE_FRAME_CTRDEF) {
				const SysprofCaptureCounterDefine *def =
					sysprof_capture_reader_read_counter_define(reader);
				if (!def)
					break;
				for (uint32_t i = 0; i < def->n_counters; i++) {
					if (strcmp(def->counters[i].category, "VTE") == 0)
						g_hash_table_replace(counters,
								     g_strdup(def->counters[i].name),
								     GINT_TO_POINTER(1));
				}
			} else if (!sysprof_capture_reader_skip(reader)) {
				break;
			}
		}
		sysprof_capture_reader_unref(reader);
	}
	CHECK(g_hash_table_lookup(marks, "VTE/feed") != NULL);
	CHECK(g_hash_table_lookup(marks, "VTE/render") != NULL);
	static const char *required_counters[] = {
		"feed_calls", "feed_bytes", "render_frames", "render_cells",
	};
	for (size_t i = 0; i < G_N_ELEMENTS(required_counters); i++)
		CHECK(g_hash_table_lookup(counters, required_counters[i]) != NULL);
	g_hash_table_destroy(marks);
	g_hash_table_destroy(counters);
	unlink(path);
	if (failures) {
		fprintf(stderr, "test-vte-sysprof: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-vte-sysprof: all checks passed\n");
	return 0;
}
