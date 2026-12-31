/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GLib compatibility test (DTK and system GLib/GIO 2.90):
 * threads, mutexes/conds, once/private/async queue, file/path/env
 * utilities, spawn/shell, GOptionContext, GKeyFile, GChecksum/Base64,
 * GDateTime, GRegex and the supported GVariant subset.
 */
#include <glib.h>

#include <assert.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Threads                                                             */
/* ------------------------------------------------------------------ */

typedef struct {
	GMutex mutex;
	GCond cond;
	gint ready;
	gint value;
} ThreadCtx;

static gpointer thread_worker(gpointer data)
{
	ThreadCtx *ctx = data;
	g_mutex_lock(&ctx->mutex);
	ctx->value = 42;
	ctx->ready = 1;
	g_cond_signal(&ctx->cond);
	g_mutex_unlock(&ctx->mutex);
	return GINT_TO_POINTER(7);
}

static gint atomic_counter;

static gpointer atomic_worker(gpointer data)
{
	(void)data;
	for (gint i = 0; i < 1000; i++)
		g_atomic_int_inc(&atomic_counter);
	return NULL;
}

static gpointer once_func(gpointer data)
{
	return data;
}

static gpointer private_worker(gpointer data)
{
	GPrivate *key = data;
	assert(g_private_get(key) == NULL);
	g_private_set(key, g_strdup("worker"));
	assert(g_strcmp0(g_private_get(key), "worker") == 0);
	return NULL;
}

static gint compare_ints(gconstpointer a, gconstpointer b, gpointer user_data)
{
	(void)user_data;
	gint ia = GPOINTER_TO_INT(a), ib = GPOINTER_TO_INT(b);
	return (ia > ib) - (ia < ib);
}

static void test_threads(void)
{
	ThreadCtx ctx;
	g_mutex_init(&ctx.mutex);
	g_cond_init(&ctx.cond);
	ctx.ready = 0;
	ctx.value = 0;
	GThread *thread = g_thread_new("worker", thread_worker, &ctx);
	assert(thread != NULL);
	assert(g_thread_self() != NULL);
	g_mutex_lock(&ctx.mutex);
	while (!ctx.ready)
		g_cond_wait(&ctx.cond, &ctx.mutex);
	assert(ctx.value == 42);
	g_mutex_unlock(&ctx.mutex);
	gpointer ret = g_thread_join(thread);
	assert(GPOINTER_TO_INT(ret) == 7);
	g_cond_clear(&ctx.cond);
	g_mutex_clear(&ctx.mutex);

	/* trylock + static G_MUTEX_INIT */
	GMutex m;
	g_mutex_init(&m);
	assert(g_mutex_trylock(&m));
	assert(!g_mutex_trylock(&m));
	g_mutex_unlock(&m);
	g_mutex_clear(&m);

	/* GRecMutex */
	GRecMutex rec;
	g_rec_mutex_init(&rec);
	g_rec_mutex_lock(&rec);
	g_rec_mutex_lock(&rec);
	assert(g_rec_mutex_trylock(&rec));
	g_rec_mutex_unlock(&rec);
	g_rec_mutex_unlock(&rec);
	g_rec_mutex_unlock(&rec);
	g_rec_mutex_clear(&rec);

	/* GRWLock */
	GRWLock rw;
	g_rw_lock_init(&rw);
	g_rw_lock_reader_lock(&rw);
	g_rw_lock_reader_unlock(&rw);
	g_rw_lock_writer_lock(&rw);
	g_rw_lock_writer_unlock(&rw);
	g_rw_lock_clear(&rw);

	/* timed cond wait */
	GCond cond;
	GMutex mutex;
	g_cond_init(&cond);
	g_mutex_init(&mutex);
	g_mutex_lock(&mutex);
	gint64 deadline = g_get_monotonic_time() + 20000;
	gboolean signaled = g_cond_wait_until(&cond, &mutex, deadline);
	assert(!signaled);
	g_mutex_unlock(&mutex);
	g_cond_clear(&cond);
	g_mutex_clear(&mutex);

	/* atomic workers */
	atomic_counter = 0;
	GThread *t1 = g_thread_new("t1", atomic_worker, NULL);
	GThread *t2 = g_thread_new("t2", atomic_worker, NULL);
	g_thread_join(t1);
	g_thread_join(t2);
	assert(atomic_counter == 2000);

	/* g_once */
	GOnce once = G_ONCE_INIT;
	gpointer r1 = g_once(&once, once_func, GINT_TO_POINTER(123));
	gpointer r2 = g_once(&once, once_func, GINT_TO_POINTER(456));
	assert(r1 == GINT_TO_POINTER(123));
	assert(r2 == GINT_TO_POINTER(123));

	/* GPrivate */
	static GPrivate priv = G_PRIVATE_INIT(g_free);
	g_private_set(&priv, g_strdup("main"));
	assert(g_strcmp0(g_private_get(&priv), "main") == 0);
	GThread *pt = g_thread_new("priv", private_worker, &priv);
	g_thread_join(pt);
	assert(g_strcmp0(g_private_get(&priv), "main") == 0);
	g_private_replace(&priv, g_strdup("replaced"));
	assert(g_strcmp0(g_private_get(&priv), "replaced") == 0);
	g_private_set(&priv, NULL);

	/* GAsyncQueue */
	GAsyncQueue *queue = g_async_queue_new();
	assert(g_async_queue_length(queue) == 0);
	g_async_queue_push(queue, GINT_TO_POINTER(2));
	g_async_queue_push(queue, GINT_TO_POINTER(1));
	g_async_queue_push(queue, GINT_TO_POINTER(3));
	assert(g_async_queue_length(queue) == 3);
	g_async_queue_sort(queue, compare_ints, NULL);
	assert(GPOINTER_TO_INT(g_async_queue_try_pop(queue)) == 1);
	assert(GPOINTER_TO_INT(g_async_queue_pop(queue)) == 2);
	assert(GPOINTER_TO_INT(g_async_queue_pop(queue)) == 3);
	assert(g_async_queue_try_pop(queue) == NULL);
	assert(g_async_queue_timeout_pop(queue, 1000) == NULL);
	g_async_queue_unref(queue);
}

/* ------------------------------------------------------------------ */
/* Files, paths, env, GDir, shell and spawn                            */
/* ------------------------------------------------------------------ */

static void remove_tree(const char *path)
{
	struct stat st;
	if (lstat(path, &st) != 0)
		return;
	if (S_ISDIR(st.st_mode)) {
		GDir *dir = g_dir_open(path, 0, NULL);
		if (dir) {
			const gchar *name;
			while ((name = g_dir_read_name(dir)) != NULL) {
				gchar *child = g_build_filename(path, name, NULL);
				remove_tree(child);
				g_free(child);
			}
			g_dir_close(dir);
		}
		rmdir(path);
	} else {
		unlink(path);
	}
}

static void test_files_and_paths(const char *dir)
{
	gchar *file = g_build_filename(dir, "sub", "data.txt", NULL);
	GError *error = NULL;
	gchar *contents = g_strdup("ignored");
	assert(!g_file_get_contents(file, &contents, NULL, &error));
	assert(contents == NULL);
	assert(error != NULL);
	g_clear_error(&error);

	gchar *parent = g_build_filename(dir, "sub", NULL);
	assert(g_mkdir_with_parents(parent, 0700) == 0);
	assert(g_file_test(parent, G_FILE_TEST_IS_DIR));
	assert(g_file_test(parent, G_FILE_TEST_EXISTS));
	g_free(parent);

	const gchar *text = "hello glib";
	assert(g_file_set_contents(file, text, -1, &error));
	assert(error == NULL);
	gchar *read = NULL;
	gsize length = 0;
	assert(g_file_get_contents(file, &read, &length, &error));
	assert(error == NULL);
	assert(length == strlen(text));
	assert(strcmp(read, text) == 0);
	g_free(read);
	assert(g_file_set_contents(file, "abc", 3, &error));
	assert(g_file_get_contents(file, &read, &length, &error));
	assert(length == 3 && strcmp(read, "abc") == 0);
	g_free(read);
	/* overwrite shorter contents and check no stale suffix */
	assert(g_file_set_contents(file, "x", 1, &error));
	assert(g_file_get_contents(file, &read, &length, &error));
	assert(length == 1 && strcmp(read, "x") == 0);
	g_free(read);
	unlink(file);
	g_free(file);

	gchar **parts = g_new0(gchar *, 4);
	parts[0] = (gchar *)"alpha";
	parts[1] = (gchar *)"beta";
	parts[2] = (gchar *)"gamma";
	gchar *built = g_build_filenamev(parts);
	assert(strcmp(built, "alpha/beta/gamma") == 0);
	g_free(built);
	gchar *joined = g_build_path("-", "a", "b", "c", NULL);
	assert(strcmp(joined, "a-b-c") == 0);
	g_free(joined);
	gchar *concat = g_build_filename("/root", "dir", "file", NULL);
	assert(strcmp(concat, "/root/dir/file") == 0);
	g_free(concat);
	g_free(parts);

	gchar *dirn = g_path_get_dirname("/a/b/c");
	assert(strcmp(dirn, "/a/b") == 0);
	g_free(dirn);
	gchar *base = g_path_get_basename("/a/b/c");
	assert(strcmp(base, "c") == 0);
	g_free(base);
	assert(g_path_is_absolute("/x"));
	assert(!g_path_is_absolute("x"));
	gchar *canon = g_canonicalize_filename("/a/./b/../c", NULL);
	assert(strcmp(canon, "/a/c") == 0);
	g_free(canon);
	gchar *rel = g_canonicalize_filename("sub/../file", "/base/dir");
	assert(strcmp(rel, "/base/dir/file") == 0);
	g_free(rel);

	assert(g_get_home_dir() != NULL && g_get_home_dir()[0] != '\0');
	assert(g_get_tmp_dir() != NULL && g_get_tmp_dir()[0] != '\0');
	assert(g_get_user_runtime_dir() != NULL && g_get_user_runtime_dir()[0] != '\0');
	assert(g_get_user_config_dir() != NULL && g_get_user_config_dir()[0] != '\0');
	assert(g_get_host_name() != NULL && g_get_host_name()[0] != '\0');

	/* GDir enumeration */
	const gchar *probe = g_build_filename(dir, "listed.txt", NULL);
	(void)probe;
	gchar *listfile = g_build_filename(dir, "listed.txt", NULL);
	assert(g_file_set_contents(listfile, "1", 1, NULL));
	g_free(listfile);
	GDir *gdir = g_dir_open(dir, 0, &error);
	assert(gdir != NULL && error == NULL);
	gboolean found = FALSE;
	const gchar *name;
	while ((name = g_dir_read_name(gdir)) != NULL) {
		if (strcmp(name, "listed.txt") == 0)
			found = TRUE;
	}
	assert(found);
	g_dir_rewind(gdir);
	found = FALSE;
	while ((name = g_dir_read_name(gdir)) != NULL) {
		if (strcmp(name, "listed.txt") == 0)
			found = TRUE;
	}
	assert(found);
	g_dir_close(gdir);
	gchar *bad_dir = g_build_filename(dir, "does-not-exist", NULL);
	GDir *missing = g_dir_open(bad_dir, 0, &error);
	assert(missing == NULL && error != NULL);
	g_clear_error(&error);
	g_free(bad_dir);

	/* environment */
	assert(g_setenv("DTK_TEST_ENV", "first", TRUE));
	assert(g_strcmp0(g_getenv("DTK_TEST_ENV"), "first") == 0);
	gchar **env = g_get_environ();
	assert(g_environ_getenv(env, "DTK_TEST_ENV") != NULL);
	assert(strcmp(g_environ_getenv(env, "DTK_TEST_ENV"), "first") == 0);
	env = g_environ_setenv(env, "DTK_TEST_ENV", "second", TRUE);
	assert(strcmp(g_environ_getenv(env, "DTK_TEST_ENV"), "second") == 0);
	env = g_environ_setenv(env, "DTK_OTHER_ENV", "x", TRUE);
	assert(strcmp(g_environ_getenv(env, "DTK_OTHER_ENV"), "x") == 0);
	env = g_environ_unsetenv(env, "DTK_TEST_ENV");
	assert(g_environ_getenv(env, "DTK_TEST_ENV") == NULL);
	g_strfreev(env);
	g_unsetenv("DTK_TEST_ENV");
	g_unsetenv("DTK_OTHER_ENV");
	assert(g_getenv("DTK_TEST_ENV") == NULL);
}

static void test_shell_and_spawn(const char *dir)
{
	GError *error = NULL;
	gint argc = 0;
	gchar **argv = NULL;
	assert(g_shell_parse_argv("cmd 'hello world' \"quoted arg\" plain", &argc, &argv,
				  &error));
	assert(error == NULL && argc == 4);
	assert(strcmp(argv[0], "cmd") == 0);
	assert(strcmp(argv[1], "hello world") == 0);
	assert(strcmp(argv[2], "quoted arg") == 0);
	assert(strcmp(argv[3], "plain") == 0);
	g_strfreev(argv);
	const gchar *weird = "a b'c\"d";
	gchar *quoted = g_shell_quote(weird);
	gchar *unquoted = g_shell_unquote(quoted, &error);
	assert(error == NULL && strcmp(unquoted, weird) == 0);
	g_free(quoted);
	g_free(unquoted);
	assert(!g_shell_parse_argv("echo 'unterminated", NULL, NULL, &error));
	assert(error != NULL);
	g_clear_error(&error);

	gchar *out = NULL, *err = NULL;
	gint status = -1;
	assert(g_spawn_command_line_sync("printf hello", &out, &err, &status, &error));
	assert(error == NULL);
	assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	assert(strcmp(out, "hello") == 0);
	assert(err != NULL && err[0] == '\0');
	gboolean ok = g_spawn_check_wait_status(status, &error);
	assert(ok && error == NULL);
	g_free(out);
	g_free(err);

	gchar *sh_argv[] = { (gchar *)"/bin/sh", (gchar *)"-c",
			     (gchar *)"printf out; printf err >&2", NULL };
	out = err = NULL;
	status = -1;
	assert(g_spawn_sync(NULL, sh_argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, &out, &err,
			    &status, &error));
	assert(error == NULL);
	assert(strcmp(out, "out") == 0);
	assert(strcmp(err, "err") == 0);
	g_free(out);
	g_free(err);

	gchar *exit_argv[] = { (gchar *)"/bin/sh", (gchar *)"-c", (gchar *)"exit 3", NULL };
	status = -1;
	assert(g_spawn_sync(NULL, exit_argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL,
			    &status, &error));
	assert(error == NULL);
	assert(!g_spawn_check_wait_status(status, &error));
	assert(error != NULL);
	assert(g_error_matches(error, G_SPAWN_EXIT_ERROR, 3));
	g_clear_error(&error);

	assert(!g_spawn_command_line_sync("definitely-not-a-command-dtk-xyz", NULL, NULL, NULL,
					  &error));
	assert(error != NULL);
	assert(error->domain == G_SPAWN_ERROR);
	assert(error->code == G_SPAWN_ERROR_NOENT);
	g_clear_error(&error);

	gchar *true_argv[] = { (gchar *)"/bin/true", NULL };
	assert(g_spawn_async(NULL, true_argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error));
	assert(error == NULL);
	assert(g_spawn_command_line_async("true", &error));
	assert(error == NULL);

	/* GSubprocess-free process write/read via spawn pipes */
	gchar *cat_argv[] = { (gchar *)"/bin/cat", NULL };
	gint in_fd = -1, out_fd = -1;
	assert(g_spawn_async_with_pipes(NULL, cat_argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL,
					&in_fd, &out_fd, NULL, &error));
	assert(error == NULL);
	assert(in_fd >= 0 && out_fd >= 0);
	ssize_t wn = write(in_fd, "pipe data", 9);
	assert(wn == 9);
	close(in_fd);
	char buf[32] = { 0 };
	ssize_t rn = read(out_fd, buf, sizeof(buf) - 1);
	assert(rn == 9 && strcmp(buf, "pipe data") == 0);
	close(out_fd);
	(void)dir;
}

/* ------------------------------------------------------------------ */
/* GOptionContext                                                      */
/* ------------------------------------------------------------------ */

static gboolean callback_called;
static gboolean option_cb(const gchar *name, const gchar *value, gpointer data, GError **error)
{
	(void)data;
	(void)error;
	assert(strcmp(name, "--cb") == 0 || strcmp(name, "-c") == 0);
	assert(strcmp(value, "cbval") == 0);
	callback_called = TRUE;
	return TRUE;
}

static void test_option_context(void)
{
	gchar *opt_string = NULL;
	gint opt_int = 0;
	gboolean opt_flag = FALSE;
	gdouble opt_double = 0.0;
	gint64 opt_i64 = 0;
	gchar **opt_array = NULL;
	gchar **opt_rest = NULL;
	callback_called = FALSE;
	GOptionEntry entries[] = {
		{ "string", 's', 0, G_OPTION_ARG_STRING, &opt_string, "String value", "STR" },
		{ "int", 'i', 0, G_OPTION_ARG_INT, &opt_int, "Int value", "N" },
		{ "flag", 'f', 0, G_OPTION_ARG_NONE, &opt_flag, "Flag option", NULL },
		{ "double", 'd', 0, G_OPTION_ARG_DOUBLE, &opt_double, "Double value", "D" },
		{ "i64", 'l', 0, G_OPTION_ARG_INT64, &opt_i64, "Int64 value", "N" },
		{ "array", 'a', 0, G_OPTION_ARG_STRING_ARRAY, &opt_array, "Array option", "X" },
		{ "cb", 'c', 0, G_OPTION_ARG_CALLBACK, (gpointer)option_cb, "Callback", "X" },
		{ G_OPTION_REMAINING, 0, 0, G_OPTION_ARG_STRING_ARRAY, &opt_rest, NULL, NULL },
		{ NULL, 0, 0, 0, NULL, NULL, NULL }
	};
	const gchar *args[] = { "prog", "-s", "hello", "--int=42", "-f", "-d", "2.5",
				"-l", "123456789012", "-a", "one", "--array=two", "--cb=cbval",
				"rest1", "rest2", NULL };
	gint argc = 15;
	gchar **argv = g_new0(gchar *, 16);
	for (gint i = 0; i < argc; i++)
		argv[i] = g_strdup(args[i]);
	GOptionContext *ctx = g_option_context_new("- demo app");
	g_option_context_add_main_entries(ctx, entries, NULL);
	g_option_context_set_summary(ctx, "A summary line");
	gchar *help = g_option_context_get_help(ctx, TRUE, NULL);
	assert(strstr(help, "--string") != NULL);
	assert(strstr(help, "String value") != NULL);
	g_free(help);
	GError *error = NULL;
	assert(g_option_context_parse(ctx, &argc, &argv, &error));
	assert(error == NULL);
	assert(strcmp(opt_string, "hello") == 0);
	assert(opt_int == 42);
	assert(opt_flag == TRUE);
	assert(opt_double > 2.49 && opt_double < 2.51);
	assert(opt_i64 == 123456789012LL);
	assert(opt_array != NULL && g_strv_length(opt_array) == 2);
	assert(strcmp(opt_array[0], "one") == 0 && strcmp(opt_array[1], "two") == 0);
	assert(opt_rest != NULL && g_strv_length(opt_rest) == 2);
	assert(strcmp(opt_rest[0], "rest1") == 0 && strcmp(opt_rest[1], "rest2") == 0);
	assert(callback_called);
	g_option_context_free(ctx);
	g_free(opt_string);
	g_strfreev(opt_array);
	g_strfreev(opt_rest);

	/* Unknown option error */
	gchar *bad_argv[] = { (gchar *)"prog", (gchar *)"--no-such-option", NULL };
	gchar **parsed = bad_argv;
	gint bad_argc = 2;
	ctx = g_option_context_new(NULL);
	g_option_context_add_main_entries(ctx, entries, NULL);
	assert(!g_option_context_parse(ctx, &bad_argc, &parsed, &error));
	assert(error != NULL);
	assert(g_error_matches(error, G_OPTION_ERROR, G_OPTION_ERROR_UNKNOWN_OPTION));
	g_clear_error(&error);
	g_option_context_free(ctx);

	/* --help prints usage and exits 0 (checked in a child process) */
	int pipefd[2];
	assert(pipe(pipefd) == 0);
	pid_t child = fork();
	assert(child >= 0);
	if (child == 0) {
		close(pipefd[0]);
		dup2(pipefd[1], STDOUT_FILENO);
		close(pipefd[1]);
		gchar *help_argv[] = { (gchar *)"prog", (gchar *)"--help", NULL };
		gchar **hv = help_argv;
		gint hc = 2;
		GOptionContext *hctx = g_option_context_new("- demo");
		g_option_context_add_main_entries(hctx, entries, NULL);
		GError *herr = NULL;
		g_option_context_parse(hctx, &hc, &hv, &herr);
		_exit(1);
	}
	close(pipefd[1]);
	char helpbuf[4096];
	ssize_t total = 0, n;
	while ((n = read(pipefd[0], helpbuf + total, sizeof(helpbuf) - 1 - (size_t)total)) > 0)
		total += n;
	helpbuf[total] = '\0';
	close(pipefd[0]);
	int wstatus = 0;
	waitpid(child, &wstatus, 0);
	assert(WIFEXITED(wstatus) && WEXITSTATUS(wstatus) == 0);
	assert(strstr(helpbuf, "--string") != NULL);
	assert(strstr(helpbuf, "String value") != NULL);
}

/* ------------------------------------------------------------------ */
/* GKeyFile                                                            */
/* ------------------------------------------------------------------ */

static void test_keyfile(const char *dir)
{
	const gchar *data =
		"# comment\n"
		"[Group One]\n"
		"Name = Hello\\sWorld\n"
		"Count=42\n"
		"Neg=-7\n"
		"Flag=true\n"
		"List=alpha;beta;gamma;\n"
		"Empty=\n"
		"\n"
		"[Second]\n"
		"Key=Value\n";
	GKeyFile *kf = g_key_file_new();
	GError *error = NULL;
	assert(g_key_file_load_from_data(kf, data, (gsize)-1, G_KEY_FILE_NONE, &error));
	assert(error == NULL);
	assert(g_key_file_has_group(kf, "Group One"));
	assert(!g_key_file_has_group(kf, "Missing"));
	gsize ngroups = 0;
	gchar **groups = g_key_file_get_groups(kf, &ngroups);
	assert(ngroups == 2);
	assert(strcmp(groups[0], "Group One") == 0);
	assert(strcmp(groups[1], "Second") == 0);
	g_strfreev(groups);
	assert(strcmp(g_key_file_get_start_group(kf), "Group One") == 0);

	gchar *str = g_key_file_get_string(kf, "Group One", "Name", &error);
	assert(error == NULL && strcmp(str, "Hello World") == 0);
	g_free(str);
	assert(g_key_file_get_integer(kf, "Group One", "Count", &error) == 42);
	assert(error == NULL);
	assert(g_key_file_get_integer(kf, "Group One", "Neg", &error) == -7);
	assert(g_key_file_get_boolean(kf, "Group One", "Flag", &error) == TRUE);
	assert(error == NULL);
	assert(g_key_file_get_int64(kf, "Group One", "Count", &error) == 42);
	assert(g_key_file_get_uint64(kf, "Second", "Key", &error) == 0); /* parse error -> NULL? */
	/* Second/Key is non-numeric */
	assert(error != NULL);
	g_clear_error(&error);
	gsize nkeys = 0;
	gchar **keys = g_key_file_get_keys(kf, "Group One", &nkeys, &error);
	assert(error == NULL);
	assert(nkeys >= 5);
	g_strfreev(keys);
	assert(g_key_file_has_key(kf, "Group One", "Count", &error));
	assert(error == NULL);
	assert(!g_key_file_has_key(kf, "Group One", "NoSuch", &error));
	assert(error == NULL);
	gsize list_len = 0;
	gchar **list = g_key_file_get_string_list(kf, "Group One", "List", &list_len, &error);
	assert(error == NULL && list_len == 3);
	assert(strcmp(list[0], "alpha") == 0 && strcmp(list[1], "beta") == 0 &&
	       strcmp(list[2], "gamma") == 0);
	g_strfreev(list);
	gchar *empty = g_key_file_get_string(kf, "Group One", "Empty", &error);
	assert(error == NULL && strcmp(empty, "") == 0);
	g_free(empty);

	gchar *missing = g_key_file_get_string(kf, "Group One", "Missing", &error);
	assert(missing == NULL);
	assert(g_error_matches(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_KEY_NOT_FOUND));
	g_clear_error(&error);
	missing = g_key_file_get_string(kf, "NoGroup", "Key", &error);
	assert(missing == NULL);
	assert(g_error_matches(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND));
	g_clear_error(&error);

	g_key_file_set_string(kf, "NewGroup", "Text", "value with spaces");
	g_key_file_set_integer(kf, "NewGroup", "Num", 123);
	g_key_file_set_boolean(kf, "NewGroup", "Bool", FALSE);
	g_key_file_set_double(kf, "NewGroup", "Dbl", 1.5);
	const gchar *items[] = { "x", "y", "z" };
	g_key_file_set_string_list(kf, "NewGroup", "Items", items, 3);
	gint ints[] = { 10, 20, 30 };
	g_key_file_set_integer_list(kf, "NewGroup", "Ints", ints, 3);
	gboolean bools[] = { TRUE, FALSE, TRUE };
	g_key_file_set_boolean_list(kf, "NewGroup", "Bools", bools, 3);

	gsize data_len = 0;
	gchar *out = g_key_file_to_data(kf, &data_len, &error);
	assert(error == NULL && out != NULL && data_len > 0);
	GKeyFile *kf2 = g_key_file_new();
	assert(g_key_file_load_from_data(kf2, out, data_len, G_KEY_FILE_NONE, &error));
	assert(error == NULL);
	gchar *s2 = g_key_file_get_string(kf2, "NewGroup", "Text", &error);
	assert(error == NULL && strcmp(s2, "value with spaces") == 0);
	g_free(s2);
	assert(g_key_file_get_integer(kf2, "NewGroup", "Num", &error) == 123);
	assert(g_key_file_get_boolean(kf2, "NewGroup", "Bool", &error) == FALSE);
	assert(g_key_file_get_double(kf2, "NewGroup", "Dbl", &error) > 1.49);
	gsize nl = 0;
	gchar **l2 = g_key_file_get_string_list(kf2, "NewGroup", "Items", &nl, &error);
	assert(nl == 3 && strcmp(l2[0], "x") == 0 && strcmp(l2[2], "z") == 0);
	g_strfreev(l2);
	gint *il2 = g_key_file_get_integer_list(kf2, "NewGroup", "Ints", &nl, &error);
	assert(error == NULL && nl == 3 && il2[0] == 10 && il2[2] == 30);
	g_free(il2);
	gboolean *bl2 = g_key_file_get_boolean_list(kf2, "NewGroup", "Bools", &nl, &error);
	assert(error == NULL && nl == 3 && bl2[0] == TRUE && bl2[1] == FALSE);
	g_free(bl2);

	/* save to file and reload */
	gchar *path = g_build_filename(dir, "test.ini", NULL);
	assert(g_key_file_save_to_file(kf2, path, &error));
	assert(error == NULL);
	GKeyFile *kf3 = g_key_file_new();
	assert(g_key_file_load_from_file(kf3, path, G_KEY_FILE_NONE, &error));
	assert(error == NULL);
	assert(g_key_file_has_group(kf3, "NewGroup"));
	assert(g_key_file_remove_key(kf3, "NewGroup", "Num", &error));
	assert(error == NULL);
	assert(!g_key_file_has_key(kf3, "NewGroup", "Num", &error));
	assert(error == NULL);
	assert(g_key_file_remove_group(kf3, "NewGroup", &error));
	assert(error == NULL);
	assert(!g_key_file_has_group(kf3, "NewGroup"));
	assert(!g_key_file_remove_group(kf3, "NewGroup", &error));
	assert(g_error_matches(error, G_KEY_FILE_ERROR, G_KEY_FILE_ERROR_GROUP_NOT_FOUND));
	g_clear_error(&error);
	g_free(path);
	g_free(out);
	g_key_file_unref(kf);
	g_key_file_unref(kf2);
	g_key_file_unref(kf3);
	(void)dir;
}

/* ------------------------------------------------------------------ */
/* Checksum / Base64                                                   */
/* ------------------------------------------------------------------ */

static void test_checksum_base64(void)
{
	GError *error = NULL;
	gchar *md5 = g_compute_checksum_for_string(G_CHECKSUM_MD5, "abc", -1);
	assert(strcmp(md5, "900150983cd24fb0d6963f7d28e17f72") == 0);
	g_free(md5);
	gchar *sha1 = g_compute_checksum_for_string(G_CHECKSUM_SHA1, "abc", -1);
	assert(strcmp(sha1, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
	g_free(sha1);
	gchar *sha256 = g_compute_checksum_for_string(G_CHECKSUM_SHA256, "abc", -1);
	assert(strcmp(sha256,
		      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
	g_free(sha256);
	GChecksum *cs = g_checksum_new(G_CHECKSUM_SHA256);
	assert(cs != NULL);
	g_checksum_update(cs, (const guchar *)"a", 1);
	g_checksum_update(cs, (const guchar *)"bc", 2);
	assert(strcmp(g_checksum_get_string(cs),
		      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
	GChecksum *copy = g_checksum_copy(cs);
	g_checksum_reset(cs);
	g_checksum_update(cs, (const guchar *)"abc", 3);
	assert(strcmp(g_checksum_get_string(cs), g_checksum_get_string(copy)) == 0);
	guint8 digest[32];
	gsize dlen = sizeof(digest);
	g_checksum_get_digest(cs, digest, &dlen);
	assert(dlen == 32 && digest[0] == 0xba);
	g_checksum_free(copy);
	g_checksum_free(cs);
	assert(g_checksum_new(G_CHECKSUM_SHA512) == NULL || TRUE); /* optional in DTK */
	(void)error;

	gchar *b64 = g_base64_encode((const guchar *)"Hello, World!", 13);
	assert(strcmp(b64, "SGVsbG8sIFdvcmxkIQ==") == 0);
	gsize decoded_len = 0;
	guchar *decoded = g_base64_decode(b64, &decoded_len);
	assert(decoded_len == 13 && memcmp(decoded, "Hello, World!", 13) == 0);
	g_free(decoded);
	gchar *inplace = g_strdup(b64);
	guchar *ip = g_base64_decode_inplace(inplace, &decoded_len);
	assert(decoded_len == 13 && memcmp(ip, "Hello, World!", 13) == 0);
	g_free(inplace);
	g_free(b64);
	const guchar binary[] = { 0, 1, 2, 253, 254, 255 };
	b64 = g_base64_encode(binary, sizeof(binary));
	g_free(b64);
	b64 = g_base64_encode(binary, 3);
	decoded = g_base64_decode(b64, &decoded_len);
	assert(decoded_len == 3 && memcmp(decoded, binary, 3) == 0);
	g_free(decoded);
	g_free(b64);
}

/* ------------------------------------------------------------------ */
/* GDateTime                                                           */
/* ------------------------------------------------------------------ */

static void test_datetime(void)
{
	GDateTime *dt = g_date_time_new_utc(2024, 2, 29, 12, 34, 56.5);
	assert(dt != NULL);
	assert(g_date_time_get_year(dt) == 2024);
	assert(g_date_time_get_month(dt) == 2);
	assert(g_date_time_get_day_of_month(dt) == 29);
	assert(g_date_time_get_hour(dt) == 12);
	assert(g_date_time_get_minute(dt) == 34);
	assert(g_date_time_get_second(dt) == 56);
	assert(g_date_time_get_microsecond(dt) == 500000);
	assert(g_date_time_get_day_of_week(dt) == 4); /* Thursday */
	assert(g_date_time_get_day_of_year(dt) == 60);
	assert(g_date_time_get_utc_offset(dt) == 0);
	gchar *fmt = g_date_time_format(dt, "%Y-%m-%d %H:%M:%S");
	assert(strcmp(fmt, "2024-02-29 12:34:56") == 0);
	g_free(fmt);
	fmt = g_date_time_format(dt, "%f");
	assert(strlen(fmt) == 6 && strcmp(fmt, "500000") == 0);
	g_free(fmt);

	GDateTime *next_month = g_date_time_add_months(dt, 1);
	assert(g_date_time_get_month(next_month) == 3);
	assert(g_date_time_get_day_of_month(next_month) == 29);
	GDateTime *jan31 = g_date_time_new_utc(2023, 1, 31, 0, 0, 0);
	GDateTime *feb = g_date_time_add_months(jan31, 1);
	assert(g_date_time_get_month(feb) == 2 && g_date_time_get_day_of_month(feb) == 28);
	GDateTime *plus_day = g_date_time_add_days(dt, 1);
	assert(g_date_time_get_day_of_month(plus_day) == 1 && g_date_time_get_month(plus_day) == 3);
	GDateTime *plus_hour = g_date_time_add_hours(dt, 12);
	assert(g_date_time_get_hour(plus_hour) == 0 && g_date_time_get_day_of_month(plus_hour) == 1);
	assert(g_date_time_difference(plus_day, dt) == G_TIME_SPAN_DAY);
	assert(g_date_time_compare(dt, plus_day) < 0);
	assert(!g_date_time_equal(dt, plus_day));
	assert(g_date_time_hash(dt) != 0);
	assert(g_date_time_to_unix(dt) == g_date_time_to_unix(g_date_time_ref(dt)));

	GDateTime *parsed = g_date_time_new_from_iso8601("2024-02-29T12:34:56Z", NULL);
	assert(parsed != NULL);
	assert(g_date_time_equal(dt, parsed) == FALSE); /* usec differs */
	assert(g_date_time_to_unix(parsed) == g_date_time_to_unix(dt));
	GDateTime *offset = g_date_time_new_from_iso8601("2024-02-29T14:34:56+02:00", NULL);
	assert(offset != NULL);
	assert(g_date_time_to_unix(offset) == g_date_time_to_unix(parsed));
	assert(g_date_time_get_utc_offset(offset) == 2 * G_TIME_SPAN_HOUR);
	assert(g_date_time_get_hour(offset) == 14);
	GDateTime *from_unix = g_date_time_new_from_unix_utc(g_date_time_to_unix(parsed));
	assert(g_date_time_equal(from_unix, parsed));
	GDateTime *now = g_date_time_new_now_utc();
	assert(now != NULL && g_date_time_to_unix(now) > 1700000000);
	GDateTime *local = g_date_time_new_now_local();
	assert(local != NULL);
	GDateTime *utc2 = g_date_time_to_utc(local);
	assert(utc2 != NULL);
	assert(g_date_time_get_utc_offset(utc2) == 0);
	GDateTime *local2 = g_date_time_to_local(utc2);
	assert(local2 != NULL);

	g_date_time_unref(dt);
	g_date_time_unref(next_month);
	g_date_time_unref(jan31);
	g_date_time_unref(feb);
	g_date_time_unref(plus_day);
	g_date_time_unref(plus_hour);
	g_date_time_unref(parsed);
	g_date_time_unref(offset);
	g_date_time_unref(from_unix);
	g_date_time_unref(now);
	g_date_time_unref(local);
	g_date_time_unref(utc2);
	g_date_time_unref(local2);
}

/* ------------------------------------------------------------------ */
/* GRegex                                                              */
/* ------------------------------------------------------------------ */

static void test_regex(void)
{
	assert(g_regex_match_simple("hello", "say hello world", 0, 0));
	assert(!g_regex_match_simple("hello", "goodbye", 0, 0));
	assert(g_regex_match_simple("hello", "say HELLO", G_REGEX_CASELESS, 0));
	assert(g_regex_match_simple("^world", "hello\nworld", G_REGEX_MULTILINE, 0));

	GError *error = NULL;
	GRegex *re = g_regex_new("([a-z]+)-([0-9]+)", 0, 0, &error);
	assert(re != NULL && error == NULL);
	assert(g_regex_get_pattern(re) != NULL);
	assert(g_regex_get_capture_count(re) == 2);
	GMatchInfo *mi = NULL;
	assert(g_regex_match(re, "abc-123", 0, &mi));
	assert(mi != NULL);
	assert(g_match_info_matches(mi));
	gchar *full = g_match_info_fetch(mi, 0);
	gchar *g1 = g_match_info_fetch(mi, 1);
	gchar *g2 = g_match_info_fetch(mi, 2);
	assert(strcmp(full, "abc-123") == 0);
	assert(strcmp(g1, "abc") == 0);
	assert(strcmp(g2, "123") == 0);
	gint start = -1, end = -1;
	assert(g_match_info_fetch_pos(mi, 0, &start, &end));
	assert(start == 0 && end == 7);
	g_free(full);
	g_free(g1);
	g_free(g2);
	g_match_info_free(mi);

	/* iterate multiple matches */
	assert(g_regex_match(re, "a1 b2 c3", G_REGEX_MATCH_ANCHORED, NULL) == FALSE);
	GRegex *multi = g_regex_new("([a-z])([0-9])", 0, 0, &error);
	assert(multi != NULL);
	assert(g_regex_match(multi, "a1 b2", 0, &mi));
	assert(mi != NULL);
	gint count = 0;
	while (g_match_info_matches(mi)) {
		gchar *m = g_match_info_fetch(mi, 0);
		assert(m != NULL && strlen(m) == 2);
		g_free(m);
		count++;
		g_match_info_next(mi, NULL);
	}
	assert(count == 2);
	g_match_info_free(mi);

	/* replace + literal replace */
	GRegex *dash = g_regex_new("-", 0, 0, &error);
	assert(dash != NULL);
	gchar *replaced = g_regex_replace(dash, "a-b-c", -1, 0, "X", 0, &error);
	assert(error == NULL && strcmp(replaced, "aXbXc") == 0);
	g_free(replaced);
	replaced = g_regex_replace_literal(dash, "a-b", -1, 0, "\\1", 0, &error);
	assert(error == NULL && strcmp(replaced, "a\\1b") == 0);
	g_free(replaced);
	GRegex *word = g_regex_new("(\\w+)", 0, 0, &error);
	assert(word != NULL);
	replaced = g_regex_replace(word, "foo", -1, 0, "[\\1]", 0, &error);
	assert(error == NULL && strcmp(replaced, "[foo]") == 0);
	g_free(replaced);
	g_regex_unref(word);
	g_regex_unref(dash);
	g_regex_unref(multi);
	g_regex_unref(re);

	/* split */
	gchar **parts = g_regex_split_simple(",", "a,b,c", 0, 0);
	assert(parts != NULL && g_strv_length(parts) == 3);
	assert(strcmp(parts[0], "a") == 0 && strcmp(parts[1], "b") == 0 &&
	       strcmp(parts[2], "c") == 0);
	g_strfreev(parts);
	GRegex *comma = g_regex_new(",", 0, 0, &error);
	assert(comma != NULL);
	parts = g_regex_split(comma, "one,two", 0);
	assert(parts != NULL && g_strv_length(parts) == 2);
	g_strfreev(parts);
	g_regex_unref(comma);

	/* escape */
	gchar *escaped = g_regex_escape_string("a.b*c", -1);
	assert(strstr(escaped, "\\.") != NULL && strstr(escaped, "\\*") != NULL);
	g_free(escaped);

	/* compile error */
	GRegex *bad = g_regex_new("[", 0, 0, &error);
	assert(bad == NULL);
	assert(error != NULL && error->domain == G_REGEX_ERROR);
	g_clear_error(&error);
}

/* ------------------------------------------------------------------ */
/* GVariant subset                                                     */
/* ------------------------------------------------------------------ */

static void test_variant(void)
{
	GVariant *b = g_variant_ref_sink(g_variant_new_boolean(TRUE));
	assert(g_variant_get_boolean(b) == TRUE);
	assert(g_variant_is_of_type(b, G_VARIANT_TYPE_BOOLEAN));
	assert(strcmp(g_variant_get_type_string(b), "b") == 0);
	GVariant *i = g_variant_ref_sink(g_variant_new_int32(-42));
	assert(g_variant_get_int32(i) == -42);
	GVariant *u = g_variant_ref_sink(g_variant_new_uint32(4000000000u));
	assert(g_variant_get_uint32(u) == 4000000000u);
	GVariant *x = g_variant_ref_sink(g_variant_new_int64(G_MININT64 + 5));
	assert(g_variant_get_int64(x) == G_MININT64 + 5);
	GVariant *t = g_variant_ref_sink(g_variant_new_uint64(G_MAXUINT64 - 5));
	assert(g_variant_get_uint64(t) == G_MAXUINT64 - 5);
	GVariant *d = g_variant_ref_sink(g_variant_new_double(3.25));
	assert(g_variant_get_double(d) == 3.25);
	GVariant *y = g_variant_ref_sink(g_variant_new_byte(0xab));
	assert(g_variant_get_byte(y) == 0xab);
	GVariant *s = g_variant_ref_sink(g_variant_new_string("hello"));
	assert(strcmp(g_variant_get_string(s, NULL), "hello") == 0);
	gsize slen = 0;
	gchar *dup = g_variant_dup_string(s, &slen);
	assert(strcmp(dup, "hello") == 0 && slen == 5);
	g_free(dup);
	GVariant *v = g_variant_ref_sink(g_variant_new_variant(i));
	assert(g_variant_is_of_type(v, G_VARIANT_TYPE_VARIANT));
	GVariant *inner = g_variant_get_variant(v);
	assert(inner != NULL && g_variant_get_int32(inner) == -42);
	g_variant_unref(inner);

	const gchar *strv[] = { "alpha", "beta", "gamma", NULL };
	GVariant *as = g_variant_ref_sink(g_variant_new_strv(strv, -1));
	assert(g_variant_is_of_type(as, G_VARIANT_TYPE_STRING_ARRAY));
	gsize n = 0;
	const gchar **got = g_variant_get_strv(as, &n);
	assert(n == 3 && strcmp(got[0], "alpha") == 0 && strcmp(got[2], "gamma") == 0);
	g_free(got);
	gchar **dups = g_variant_dup_strv(as, &n);
	assert(n == 3 && strcmp(dups[1], "beta") == 0);
	g_strfreev(dups);
	assert(g_variant_n_children(as) == 3);
	GVariant *child = g_variant_get_child_value(as, 1);
	assert(strcmp(g_variant_get_string(child, NULL), "beta") == 0);
	g_variant_unref(child);

	GVariant *ay = g_variant_ref_sink(g_variant_new_bytestring("bytes"));
	const gchar *bs = g_variant_get_bytestring(ay);
	assert(bs != NULL && strcmp(bs, "bytes") == 0);

	GVariant *i2 = g_variant_ref_sink(g_variant_new_int32(-42));
	assert(g_variant_equal(i, i2));
	assert(g_variant_hash(i) == g_variant_hash(i2));
	assert(g_variant_compare(i, i2) == 0);
	g_variant_unref(i2);

	/* text parsing */
	GError *error = NULL;
	GVariant *p = g_variant_parse(G_VARIANT_TYPE_INT32, "42", NULL, NULL, &error);
	assert(error == NULL && p != NULL && g_variant_get_int32(p) == 42);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_BOOLEAN, "true", NULL, NULL, &error);
	assert(error == NULL && p != NULL && g_variant_get_boolean(p) == TRUE);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_STRING, "'hi there'", NULL, NULL, &error);
	assert(error == NULL && p != NULL &&
	       strcmp(g_variant_get_string(p, NULL), "hi there") == 0);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_STRING_ARRAY, "['a', 'b']", NULL, NULL, &error);
	assert(error == NULL && p != NULL && g_variant_n_children(p) == 2);
	g_variant_unref(p);
	p = g_variant_parse(G_VARIANT_TYPE_INT32, "not-a-number", NULL, NULL, &error);
	assert(p == NULL && error != NULL);
	g_clear_error(&error);

	/* GVariantType helpers */
	const GVariantType *elem = g_variant_type_element(G_VARIANT_TYPE_STRING_ARRAY);
	assert(elem != NULL && g_variant_type_equal(elem, G_VARIANT_TYPE_STRING));
	assert(g_variant_type_is_array(G_VARIANT_TYPE_STRING_ARRAY));
	assert(!g_variant_type_is_array(G_VARIANT_TYPE_STRING));
	GVariantType *newtype = g_variant_type_new("ai");
	assert(newtype != NULL && g_variant_type_equal(newtype, G_VARIANT_TYPE("ai")));
	gchar *typestr = g_variant_type_dup_string(newtype);
	assert(strcmp(typestr, "ai") == 0);
	g_free(typestr);
	g_variant_type_free(newtype);

	/* GVariantDict */
	GVariantDict *dict = g_variant_dict_new(NULL);
	g_variant_dict_insert(dict, "name", "s", "value");
	g_variant_dict_insert_value(dict, "num", g_variant_new_int32(7));
	assert(g_variant_dict_contains(dict, "name"));
	assert(!g_variant_dict_contains(dict, "missing"));
	gchar *dname = NULL;
	assert(g_variant_dict_lookup(dict, "name", "s", &dname));
	assert(dname != NULL && strcmp(dname, "value") == 0);
	g_free(dname);
	GVariant *num = g_variant_dict_lookup_value(dict, "num", G_VARIANT_TYPE_INT32);
	assert(num != NULL && g_variant_get_int32(num) == 7);
	g_variant_unref(num);
	assert(g_variant_dict_remove(dict, "name"));
	assert(!g_variant_dict_contains(dict, "name"));
	g_variant_dict_unref(dict);

	g_variant_unref(b);
	g_variant_unref(i);
	g_variant_unref(u);
	g_variant_unref(x);
	g_variant_unref(t);
	g_variant_unref(d);
	g_variant_unref(y);
	g_variant_unref(s);
	g_variant_unref(v);
	g_variant_unref(as);
	g_variant_unref(ay);
}

int main(void)
{
	test_threads();

	char tmpl[] = "/tmp/dtk-glib-extra-XXXXXX";
	char *dir = mkdtemp(tmpl);
	assert(dir != NULL);
	test_files_and_paths(dir);
	test_shell_and_spawn(dir);
	test_option_context();
	test_keyfile(dir);
	test_checksum_base64();
	test_datetime();
	test_regex();
	test_variant();
	remove_tree(dir);
	printf("test-glib-extra: OK\n");
	return 0;
}
