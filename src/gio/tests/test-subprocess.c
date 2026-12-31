/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GSubprocess / GSubprocessLauncher compatibility tests.
 *
 * Uses only documented GIO APIs so the same source compiles/runs against
 * system GLib/GIO 2.90 (compat mode) and DTK.
 */
#include <gio/gio.h>
#include <glib.h>

#include <fcntl.h>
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

typedef struct {
	GMainLoop *loop;
	gboolean done;
	gboolean ok;
	gboolean check;
} AsyncWait;

static gboolean quit_timeout(gpointer data)
{
	AsyncWait *st = data;
	g_main_loop_quit(st->loop);
	return G_SOURCE_REMOVE;
}

static void wait_cb(GObject *source, GAsyncResult *result, gpointer user_data)
{
	AsyncWait *st = user_data;
	GError *error = NULL;
	if (st->check)
		st->ok = g_subprocess_wait_check_finish(G_SUBPROCESS(source), result, &error);
	else
		st->ok = g_subprocess_wait_finish(G_SUBPROCESS(source), result, &error);
	st->done = TRUE;
	g_clear_error(&error);
	g_main_loop_quit(st->loop);
}

static gboolean run_wait_async(GSubprocess *sub, gboolean check, gboolean *out_ok)
{
	AsyncWait st = { 0 };
	st.loop = g_main_loop_new(NULL, FALSE);
	st.check = check;
	if (check)
		g_subprocess_wait_check_async(sub, NULL, wait_cb, &st);
	else
		g_subprocess_wait_async(sub, NULL, wait_cb, &st);
	guint timeout = g_timeout_add(5000, quit_timeout, &st);
	g_main_loop_run(st.loop);
	g_source_remove(timeout);
	g_main_loop_unref(st.loop);
	if (out_ok)
		*out_ok = st.ok;
	return st.done;
}

typedef struct {
	GMainLoop *loop;
	gboolean done;
	gboolean ok;
	gboolean utf8;
	gchar *stdout_str;
	gchar *stderr_str;
	GBytes *stdout_bytes;
	GBytes *stderr_bytes;
} AsyncComm;

static void comm_cb(GObject *source, GAsyncResult *result, gpointer user_data)
{
	AsyncComm *st = user_data;
	GError *error = NULL;
	if (st->utf8) {
		st->ok = g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source), result,
							     &st->stdout_str, &st->stderr_str,
							     &error);
	} else {
		st->ok = g_subprocess_communicate_finish(G_SUBPROCESS(source), result,
							 &st->stdout_bytes, &st->stderr_bytes,
							 &error);
	}
	st->done = TRUE;
	g_clear_error(&error);
	g_main_loop_quit(st->loop);
}

static gchar *read_stream_to_string(GInputStream *stream)
{
	GByteArray *array = g_byte_array_new();
	guint8 chunk[256];
	for (;;) {
		gssize n = g_input_stream_read(stream, chunk, sizeof(chunk), NULL, NULL);
		if (n <= 0)
			break;
		g_byte_array_append(array, chunk, (guint)n);
	}
	guint len = array->len;
	gchar *out = g_malloc((gsize)len + 1);
	if (len)
		memcpy(out, array->data, len);
	out[len] = '\0';
	g_byte_array_free(array, TRUE);
	return out;
}

static void test_basic_wait(void)
{
	GError *error = NULL;
	const gchar *argv[] = { "/bin/sh", "-c", "exit 3", NULL };
	GSubprocess *sub = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
						  G_SUBPROCESS_FLAGS_STDERR_SILENCE,
					     &error);
	CHECK(sub != NULL);
	CHECK(error == NULL);
	if (!sub) {
		g_clear_error(&error);
		return;
	}
	CHECK(g_subprocess_get_identifier(sub) != NULL);
	CHECK(g_subprocess_wait(sub, NULL, &error));
	CHECK(error == NULL);
	CHECK(g_subprocess_get_if_exited(sub));
	CHECK(!g_subprocess_get_if_signaled(sub));
	CHECK(g_subprocess_get_exit_status(sub) == 3);
	CHECK(!g_subprocess_get_successful(sub));
	CHECK(WIFEXITED(g_subprocess_get_status(sub)));
	CHECK(WEXITSTATUS(g_subprocess_get_status(sub)) == 3);
	/* wait_check on already-waited non-zero process reports failure. */
	CHECK(!g_subprocess_wait_check(sub, NULL, &error));
	CHECK(error != NULL);
	g_clear_error(&error);
	g_object_unref(sub);

	/* Successful process. */
	const gchar *ok_argv[] = { "/bin/sh", "-c", "exit 0", NULL };
	sub = g_subprocess_newv(ok_argv, G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
					G_SUBPROCESS_FLAGS_STDERR_SILENCE, &error);
	CHECK(sub != NULL);
	if (sub) {
		CHECK(g_subprocess_wait_check(sub, NULL, &error));
		CHECK(error == NULL);
		CHECK(g_subprocess_get_successful(sub));
		CHECK(g_subprocess_get_exit_status(sub) == 0);
		g_object_unref(sub);
	}
}

static void test_new_varargs_and_failure(void)
{
	GError *error = NULL;
	GSubprocess *sub = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE, &error,
					    "/bin/echo", "hello", NULL);
	CHECK(sub != NULL);
	CHECK(error == NULL);
	if (sub) {
		GInputStream *out = g_subprocess_get_stdout_pipe(sub);
		CHECK(out != NULL);
		gchar *text = read_stream_to_string(out);
		CHECK(text != NULL && strcmp(text, "hello\n") == 0);
		g_free(text);
		CHECK(g_subprocess_wait(sub, NULL, &error));
		CHECK(g_subprocess_get_successful(sub));
		g_object_unref(sub);
	}

	sub = g_subprocess_newv((const gchar *[]){ "/definitely/not/a/program", NULL },
				G_SUBPROCESS_FLAGS_NONE, &error);
	CHECK(sub == NULL);
	CHECK(error != NULL);
	g_clear_error(&error);

	sub = g_subprocess_newv(NULL, G_SUBPROCESS_FLAGS_NONE, &error);
	CHECK(sub == NULL);
	g_clear_error(&error);
}

static void test_communicate_utf8(void)
{
	GError *error = NULL;
	const gchar *argv[] = { "/bin/sh", "-c", "cat; printf err >&2", NULL };
	GSubprocess *sub = g_subprocess_newv(argv,
					     G_SUBPROCESS_FLAGS_STDIN_PIPE |
					     G_SUBPROCESS_FLAGS_STDOUT_PIPE |
					     G_SUBPROCESS_FLAGS_STDERR_PIPE,
					     &error);
	CHECK(sub != NULL);
	if (!sub) {
		g_clear_error(&error);
		return;
	}
	CHECK(g_subprocess_get_stdin_pipe(sub) != NULL);
	CHECK(g_subprocess_get_stdout_pipe(sub) != NULL);
	CHECK(g_subprocess_get_stderr_pipe(sub) != NULL);
	gchar *out = NULL, *err = NULL;
	CHECK(g_subprocess_communicate_utf8(sub, "hello", NULL, &out, &err, &error));
	CHECK(error == NULL);
	CHECK(out != NULL && strcmp(out, "hello") == 0);
	CHECK(err != NULL && strcmp(err, "err") == 0);
	g_free(out);
	g_free(err);
	CHECK(g_subprocess_wait(sub, NULL, &error));
	CHECK(g_subprocess_get_successful(sub));
	g_object_unref(sub);
}

static void test_communicate_bytes_and_async(void)
{
	GError *error = NULL;
	const gchar *cat_argv[] = { "/bin/cat", NULL };
	GSubprocess *sub = g_subprocess_newv(cat_argv,
					     G_SUBPROCESS_FLAGS_STDIN_PIPE |
					     G_SUBPROCESS_FLAGS_STDOUT_PIPE,
					     &error);
	CHECK(sub != NULL);
	if (sub) {
		GBytes *in = g_bytes_new_static("abc", 3);
		GBytes *out = NULL, *err = NULL;
		CHECK(g_subprocess_communicate(sub, in, NULL, &out, &err, &error));
		CHECK(error == NULL);
		CHECK(out != NULL && g_bytes_get_size(out) == 3);
		gsize size = 0;
		const gchar *data = out ? g_bytes_get_data(out, &size) : NULL;
		CHECK(data != NULL && size == 3 && memcmp(data, "abc", 3) == 0);
		CHECK(err == NULL);
		if (out)
			g_bytes_unref(out);
		if (err)
			g_bytes_unref(err);
		g_bytes_unref(in);
		CHECK(g_subprocess_wait(sub, NULL, &error));
		g_object_unref(sub);
	}

	/* Async wait. */
	const gchar *exit_argv[] = { "/bin/sh", "-c", "exit 0", NULL };
	sub = g_subprocess_newv(exit_argv, G_SUBPROCESS_FLAGS_NONE, &error);
	CHECK(sub != NULL);
	if (sub) {
		gboolean ok = FALSE;
		CHECK(run_wait_async(sub, TRUE, &ok));
		CHECK(ok);
		g_object_unref(sub);
	}

	/* Async wait_check failure. */
	const gchar *fail_argv[] = { "/bin/sh", "-c", "exit 7", NULL };
	sub = g_subprocess_newv(fail_argv, G_SUBPROCESS_FLAGS_NONE, &error);
	CHECK(sub != NULL);
	if (sub) {
		gboolean ok = TRUE;
		CHECK(run_wait_async(sub, TRUE, &ok));
		CHECK(!ok);
		g_object_unref(sub);
	}

	/* Async communicate. */
	const gchar *shell_argv[] = { "/bin/sh", "-c", "cat; printf e >&2", NULL };
	sub = g_subprocess_newv(shell_argv, G_SUBPROCESS_FLAGS_STDIN_PIPE |
					       G_SUBPROCESS_FLAGS_STDOUT_PIPE |
					       G_SUBPROCESS_FLAGS_STDERR_PIPE,
				&error);
	CHECK(sub != NULL);
	if (sub) {
		AsyncComm st = { 0 };
		st.loop = g_main_loop_new(NULL, FALSE);
		st.utf8 = TRUE;
		g_subprocess_communicate_utf8_async(sub, "ping", NULL, comm_cb, &st);
		guint timeout = g_timeout_add(5000, quit_timeout, &st);
		g_main_loop_run(st.loop);
		g_source_remove(timeout);
		g_main_loop_unref(st.loop);
		CHECK(st.done);
		CHECK(st.ok);
		CHECK(st.stdout_str && strcmp(st.stdout_str, "ping") == 0);
		CHECK(st.stderr_str && strcmp(st.stderr_str, "e") == 0);
		g_free(st.stdout_str);
		g_free(st.stderr_str);
		CHECK(g_subprocess_wait(sub, NULL, &error));
		g_object_unref(sub);
	}
}

static void test_flags_merge_and_silence(void)
{
	GError *error = NULL;
	const gchar *argv[] = { "/bin/sh", "-c", "printf out; printf err >&2", NULL };
	GSubprocess *sub = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDOUT_PIPE |
						  G_SUBPROCESS_FLAGS_STDERR_MERGE,
					     &error);
	CHECK(sub != NULL);
	if (sub) {
		GInputStream *out = g_subprocess_get_stdout_pipe(sub);
		CHECK(g_subprocess_get_stderr_pipe(sub) == NULL);
		gchar *text = read_stream_to_string(out);
		CHECK(text != NULL);
		CHECK(text && strstr(text, "out") != NULL);
		CHECK(text && strstr(text, "err") != NULL);
		g_free(text);
		CHECK(g_subprocess_wait(sub, NULL, &error));
		g_object_unref(sub);
	}

	sub = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
				     G_SUBPROCESS_FLAGS_STDERR_SILENCE, &error);
	CHECK(sub != NULL);
	if (sub) {
		CHECK(g_subprocess_wait_check(sub, NULL, &error));
		g_object_unref(sub);
	}
}

static void test_signals(void)
{
	GError *error = NULL;
	const gchar *argv[] = { "/bin/sh", "-c", "exec sleep 5", NULL };
	GSubprocess *sub = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
						  G_SUBPROCESS_FLAGS_STDERR_SILENCE,
					     &error);
	CHECK(sub != NULL);
	if (sub) {
		g_subprocess_send_signal(sub, SIGTERM);
		CHECK(g_subprocess_wait(sub, NULL, &error));
		CHECK(g_subprocess_get_if_signaled(sub));
		CHECK(g_subprocess_get_term_sig(sub) == SIGTERM);
		CHECK(!g_subprocess_get_successful(sub));
		g_object_unref(sub);
	}

	sub = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
				     G_SUBPROCESS_FLAGS_STDERR_SILENCE, &error);
	CHECK(sub != NULL);
	if (sub) {
		g_subprocess_force_exit(sub);
		CHECK(g_subprocess_wait(sub, NULL, &error));
		CHECK(g_subprocess_get_if_signaled(sub));
		CHECK(g_subprocess_get_term_sig(sub) != 0);
		g_object_unref(sub);
	}
}

static void test_launcher(void)
{
	char dir_tmpl[] = "/tmp/dtk-subprocess-XXXXXX";
	char *dir = mkdtemp(dir_tmpl);
	CHECK(dir != NULL);
	if (!dir)
		return;
	GError *error = NULL;
	GSubprocessLauncher *launcher = g_subprocess_launcher_new(
		G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE);
	g_subprocess_launcher_set_cwd(launcher, dir);
	g_subprocess_launcher_setenv(launcher, "DTK_SUB_TEST", "value", TRUE);
	CHECK(g_strcmp0(g_subprocess_launcher_getenv(launcher, "DTK_SUB_TEST"), "value") == 0);
	g_subprocess_launcher_unsetenv(launcher, "DTK_UNSET_ME");
	CHECK(g_subprocess_launcher_getenv(launcher, "DTK_UNSET_ME") == NULL);
	g_subprocess_launcher_set_flags(launcher, G_SUBPROCESS_FLAGS_STDOUT_PIPE |
						 G_SUBPROCESS_FLAGS_STDERR_PIPE);
	const gchar *argv[] = { "/bin/sh", "-c",
				"printf '%s|' \"$DTK_SUB_TEST\"; pwd; printf 'x' >&2", NULL };
	GSubprocess *sub = g_subprocess_launcher_spawnv(launcher, argv, &error);
	CHECK(sub != NULL);
	if (sub) {
		gchar *out = NULL, *err = NULL;
		CHECK(g_subprocess_communicate_utf8(sub, NULL, NULL, &out, &err, &error));
		CHECK(error == NULL);
		CHECK(out && strstr(out, "value|") != NULL);
		CHECK(out && strstr(out, dir) != NULL);
		CHECK(err && strcmp(err, "x") == 0);
		g_free(out);
		g_free(err);
		g_object_unref(sub);
	}
	CHECK(g_subprocess_launcher_getenv(launcher, "DTK_SUB_TEST") != NULL);
	g_object_unref(launcher);

	/* stdout/stderr file redirection through launcher. */
	char *out_path = g_build_filename(dir, "out.txt", NULL);
	char *err_path = g_build_filename(dir, "err.txt", NULL);
	launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
	g_subprocess_launcher_set_stdout_file_path(launcher, out_path);
	g_subprocess_launcher_set_stderr_file_path(launcher, err_path);
	sub = g_subprocess_launcher_spawn(launcher, &error, "/bin/sh", "-c",
					  "printf out; printf err >&2", NULL);
	CHECK(sub != NULL);
	if (sub) {
		CHECK(g_subprocess_wait_check(sub, NULL, &error));
		g_object_unref(sub);
	}
	g_object_unref(launcher);
	gchar *contents = NULL;
	gsize len = 0;
	CHECK(g_file_get_contents(out_path, &contents, &len, &error));
	CHECK(contents && len == 3 && memcmp(contents, "out", 3) == 0);
	g_free(contents);
	contents = NULL;
	CHECK(g_file_get_contents(err_path, &contents, &len, &error));
	CHECK(contents && len == 3 && memcmp(contents, "err", 3) == 0);
	g_free(contents);
	unlink(out_path);
	unlink(err_path);
	g_free(out_path);
	g_free(err_path);

	/* take_stdout_fd + launcher close. */
	char *fd_path = g_build_filename(dir, "fd.txt", NULL);
	int fd = open(fd_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	CHECK(fd >= 0);
	if (fd >= 0) {
		launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
		g_subprocess_launcher_take_stdout_fd(launcher, fd);
		sub = g_subprocess_launcher_spawn(launcher, &error, "/bin/echo",
						   "fdout", NULL);
		CHECK(sub != NULL);
		if (sub) {
			CHECK(g_subprocess_wait_check(sub, NULL, &error));
			g_object_unref(sub);
		}
		g_subprocess_launcher_close(launcher);
		g_object_unref(launcher);
		contents = NULL;
		CHECK(g_file_get_contents(fd_path, &contents, &len, &error));
		CHECK(contents && strcmp(contents, "fdout\n") == 0);
		g_free(contents);
		unlink(fd_path);
	}
	g_free(fd_path);

	/* take_fd arbitrary descriptor mapping. */
	int pipefd[2];
	CHECK(pipe(pipefd) == 0);
	launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE);
	g_subprocess_launcher_take_fd(launcher, pipefd[1], 3);
	sub = g_subprocess_launcher_spawn(launcher, &error, "/bin/sh", "-c",
					  "printf hello >&3", NULL);
	CHECK(sub != NULL);
	if (sub) {
		gchar *out = NULL, *err = NULL;
		CHECK(g_subprocess_communicate_utf8(sub, NULL, NULL, &out, &err, &error));
		CHECK(err == NULL);
		gchar buf[32] = { 0 };
		ssize_t n = read(pipefd[0], buf, sizeof(buf) - 1);
		CHECK(n == 5 && memcmp(buf, "hello", 5) == 0);
		g_free(out);
		g_object_unref(sub);
	}
	close(pipefd[0]);
	g_subprocess_launcher_close(launcher);
	g_object_unref(launcher);

	/* Cleanup temp directory. */
	char *out_clean = g_build_filename(dir, "out.txt", NULL);
	unlink(out_clean);
	g_free(out_clean);
	rmdir(dir);
}

int main(void)
{
	test_basic_wait();
	test_new_varargs_and_failure();
	test_communicate_utf8();
	test_communicate_bytes_and_async();
	test_flags_merge_and_silence();
	test_signals();
	test_launcher();
	if (failures) {
		fprintf(stderr, "test-subprocess: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-subprocess: all checks passed\n");
	return 0;
}
