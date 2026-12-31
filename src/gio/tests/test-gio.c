/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GIO compatibility test (DTK and system GLib/GIO).
 * All filesystem operations happen in a fresh directory under /tmp.
 */
#include <gio/gio.h>

#include <assert.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static gchar *make_tmpdir(void)
{
	char tmpl[] = "/tmp/dtk-gio-test-XXXXXX";
	char *dir = mkdtemp(tmpl);
	assert(dir != NULL);
	return g_strdup(dir);
}

static void remove_tree(const char *path)
{
	struct stat st;
	if (lstat(path, &st) != 0)
		return;
	if (S_ISDIR(st.st_mode)) {
		DIR *dir = opendir(path);
		if (dir) {
			struct dirent *ent;
			while ((ent = readdir(dir)) != NULL) {
				if (strcmp(ent->d_name, ".") == 0 ||
				    strcmp(ent->d_name, "..") == 0)
					continue;
				gchar *child = g_build_filename(path, ent->d_name, NULL);
				remove_tree(child);
				g_free(child);
			}
			closedir(dir);
		}
		rmdir(path);
	} else {
		unlink(path);
	}
}

static GFile *file_in_dir(const char *dir, const char *name)
{
	gchar *path = g_build_filename(dir, name, NULL);
	GFile *file = g_file_new_for_path(path);
	g_free(path);
	return file;
}

static gboolean write_file(GFile *file, const char *text, GError **error)
{
	GFileOutputStream *out = g_file_replace(file, NULL, FALSE, G_FILE_CREATE_NONE, NULL, error);
	if (!out)
		return FALSE;
	gsize written = 0;
	gboolean ok = g_output_stream_write_all(G_OUTPUT_STREAM(out), text, strlen(text), &written, NULL, error);
	if (ok)
		ok = g_output_stream_flush(G_OUTPUT_STREAM(out), NULL, error);
	if (ok)
		ok = g_output_stream_close(G_OUTPUT_STREAM(out), NULL, error);
	else
		g_output_stream_close(G_OUTPUT_STREAM(out), NULL, NULL);
	g_object_unref(out);
	return ok;
}

static gchar *read_file(GFile *file, GError **error)
{
	GFileInputStream *in = g_file_read(file, NULL, error);
	if (!in)
		return NULL;
	char buf[512];
	gsize got = 0;
	if (!g_input_stream_read_all(G_INPUT_STREAM(in), buf, sizeof(buf) - 1, &got, NULL, error)) {
		g_input_stream_close(G_INPUT_STREAM(in), NULL, NULL);
		g_object_unref(in);
		return NULL;
	}
	buf[got] = '\0';
	g_input_stream_close(G_INPUT_STREAM(in), NULL, NULL);
	g_object_unref(in);
	return g_strdup(buf);
}

static void test_paths_and_info(const char *dir)
{
	GFile *dirfile = g_file_new_for_path(dir);
	assert(dirfile != NULL);
	assert(G_IS_FILE(dirfile));
	gchar *path = g_file_get_path(dirfile);
	assert(strcmp(path, dir) == 0);
	g_free(path);
	gchar *uri = g_file_get_uri(dirfile);
	assert(g_str_has_prefix(uri, "file:///tmp/"));
	GFile *from_uri = g_file_new_for_uri(uri);
	assert(from_uri != NULL && g_file_equal(dirfile, from_uri));
	g_object_unref(from_uri);
	g_free(uri);
	gchar *scheme = g_file_get_uri_scheme(dirfile);
	assert(strcmp(scheme, "file") == 0);
	g_free(scheme);
	assert(g_file_has_uri_scheme(dirfile, "file"));
	assert(g_file_is_native(dirfile));

	GFile *file = file_in_dir(dir, "info.txt");
	gchar *base = g_file_get_basename(file);
	assert(strcmp(base, "info.txt") == 0);
	g_free(base);
	GFile *parent = g_file_get_parent(file);
	assert(parent != NULL && g_file_equal(parent, dirfile));
	g_object_unref(parent);
	GFile *child = g_file_get_child(dirfile, "info.txt");
	assert(child != NULL && g_file_equal(child, file));
	g_object_unref(child);
	GFile *resolved = g_file_resolve_relative_path(dirfile, "info.txt");
	assert(resolved != NULL && g_file_equal(resolved, file));
	g_object_unref(resolved);

	GError *error = NULL;
	assert(write_file(file, "1234567890", &error));
	assert(error == NULL);
	GFileInfo *info = g_file_query_info(file, "standard::*", G_FILE_QUERY_INFO_NONE, NULL,
					    &error);
	assert(info != NULL && error == NULL);
	assert(strcmp(g_file_info_get_name(info), "info.txt") == 0);
	assert(strcmp(g_file_info_get_display_name(info), "info.txt") == 0);
	assert(g_file_info_get_file_type(info) == G_FILE_TYPE_REGULAR);
	assert(g_file_info_get_size(info) == 10);
	assert(!g_file_info_get_is_hidden(info));
	assert(g_file_info_has_attribute(info, G_FILE_ATTRIBUTE_STANDARD_SIZE));
	assert(g_file_info_get_attribute_uint64(info, G_FILE_ATTRIBUTE_STANDARD_SIZE) == 10);
	assert(g_file_info_get_attribute_type(info, G_FILE_ATTRIBUTE_STANDARD_SIZE) ==
	       G_FILE_ATTRIBUTE_TYPE_UINT64);
	assert(g_file_info_get_attribute_boolean(info, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN) ==
	       FALSE);
	assert(strcmp(g_file_info_get_attribute_string(info, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME), "info.txt") == 0);
	g_object_unref(info);
	assert(g_file_query_exists(file, NULL));
	assert(g_file_query_file_type(file, G_FILE_QUERY_INFO_NONE, NULL) ==
	       G_FILE_TYPE_REGULAR);

	GFile *hidden = file_in_dir(dir, ".hidden");
	assert(write_file(hidden, "x", &error));
	info = g_file_query_info(hidden, "standard::*", G_FILE_QUERY_INFO_NONE, NULL, &error);
	assert(info != NULL && g_file_info_get_is_hidden(info));
	assert(g_file_info_get_attribute_boolean(info, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN));
	g_object_unref(info);
	assert(g_file_delete(hidden, NULL, &error));
	g_object_unref(hidden);

	gchar *text = read_file(file, &error);
	assert(text != NULL && strcmp(text, "1234567890") == 0);
	g_free(text);
	g_object_unref(file);
	g_object_unref(dirfile);
}

static void test_create_read_write(const char *dir)
{
	GError *error = NULL;
	GFile *file = file_in_dir(dir, "hello.txt");
	GFileOutputStream *out = g_file_create(file, G_FILE_CREATE_NONE, NULL, &error);
	assert(out != NULL && error == NULL);
	gsize written = 0;
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(out), "hello", 5, &written, NULL, &error));
	assert(written == 5);
	assert(g_output_stream_flush(G_OUTPUT_STREAM(out), NULL, &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(out), NULL, &error));
	assert(g_output_stream_is_closed(G_OUTPUT_STREAM(out)));
	g_object_unref(out);

	/* Creating an existing file fails with EXISTS */
	out = g_file_create(file, G_FILE_CREATE_NONE, NULL, &error);
	assert(out == NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_EXISTS));
	g_clear_error(&error);

	/* Read back and check partial reads/skip */
	GFileInputStream *in = g_file_read(file, NULL, &error);
	assert(in != NULL && error == NULL);
	gchar buf[8];
	gssize n = g_input_stream_read(G_INPUT_STREAM(in), buf, 2, NULL, &error);
	assert(n == 2 && memcmp(buf, "he", 2) == 0);
	gssize skipped = g_input_stream_skip(G_INPUT_STREAM(in), 2, NULL, &error);
	assert(skipped == 2);
	n = g_input_stream_read(G_INPUT_STREAM(in), buf, 1, NULL, &error);
	assert(n == 1 && buf[0] == 'o');
	n = g_input_stream_read(G_INPUT_STREAM(in), buf, 1, NULL, &error);
	assert(n == 0);
	assert(g_input_stream_close(G_INPUT_STREAM(in), NULL, &error));
	g_object_unref(in);

	/* read_all reaches EOF and reports exact count */
	in = g_file_read(file, NULL, &error);
	assert(in != NULL);
	gsize got = 0;
	memset(buf, 0, sizeof(buf));
	assert(g_input_stream_read_all(G_INPUT_STREAM(in), buf, sizeof(buf), &got, NULL, &error));
	assert(got == 5 && memcmp(buf, "hello", 5) == 0);
	assert(g_input_stream_close(G_INPUT_STREAM(in), NULL, &error));
	g_object_unref(in);

	/* replace truncates, append appends */
	out = g_file_replace(file, NULL, FALSE, G_FILE_CREATE_NONE, NULL, &error);
	assert(out != NULL && error == NULL);
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(out), "world!", 6, &written, NULL, &error));
	assert(g_output_stream_flush(G_OUTPUT_STREAM(out), NULL, &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(out), NULL, &error));
	g_object_unref(out);
	gchar *text = read_file(file, &error);
	assert(text != NULL && strcmp(text, "world!") == 0);
	g_free(text);

	out = g_file_append_to(file, G_FILE_CREATE_NONE, NULL, &error);
	assert(out != NULL && error == NULL);
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(out), " more", 5, &written, NULL, &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(out), NULL, &error));
	g_object_unref(out);
	text = read_file(file, &error);
	assert(text != NULL && strcmp(text, "world! more") == 0);
	g_free(text);

	/* write/flush on closed stream fail with G_IO_ERROR_CLOSED */
	out = g_file_replace(file, NULL, FALSE, G_FILE_CREATE_NONE, NULL, &error);
	assert(out != NULL);
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(out), "x", 1, &written, NULL, &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(out), NULL, &error));
	gssize bad = g_output_stream_write(G_OUTPUT_STREAM(out), "y", 1, NULL, &error);
	assert(bad == -1);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CLOSED));
	g_clear_error(&error);
	assert(!g_output_stream_flush(G_OUTPUT_STREAM(out), NULL, &error));
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CLOSED));
	g_clear_error(&error);
	g_object_unref(out);

	/* Append creates a missing file */
	GFile *appended = file_in_dir(dir, "appended.txt");
	out = g_file_append_to(appended, G_FILE_CREATE_NONE, NULL, &error);
	assert(out != NULL && error == NULL);
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(out), "new", 3, &written, NULL, &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(out), NULL, &error));
	g_object_unref(out);
	text = read_file(appended, &error);
	assert(text != NULL && strcmp(text, "new") == 0);
	g_free(text);
	g_object_unref(appended);

	/* Missing file and closed read stream errors */
	GFile *missing = file_in_dir(dir, "missing.txt");
	GFileInputStream *bad_in = g_file_read(missing, NULL, &error);
	assert(bad_in == NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND));
	g_clear_error(&error);
	assert(!g_file_query_exists(missing, NULL));
	GFileInfo *bad_info = g_file_query_info(missing, "standard::*", G_FILE_QUERY_INFO_NONE,
						NULL, &error);
	assert(bad_info == NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND));
	g_clear_error(&error);
	in = g_file_read(file, NULL, &error);
	assert(in != NULL);
	assert(g_input_stream_close(G_INPUT_STREAM(in), NULL, &error));
	n = g_input_stream_read(G_INPUT_STREAM(in), buf, 1, NULL, &error);
	assert(n == -1);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CLOSED));
	g_clear_error(&error);
	g_object_unref(in);

	GFileInfo *info = g_file_query_info(missing, "standard::*", G_FILE_QUERY_INFO_NONE, NULL,
					    NULL);
	assert(info == NULL);
	g_object_unref(missing);
	g_object_unref(file);
}

static void test_directories(const char *dir)
{
	GError *error = NULL;
	GFile *subdir = file_in_dir(dir, "sub");
	assert(g_file_make_directory(subdir, NULL, &error));
	assert(error == NULL);
	assert(!g_file_make_directory(subdir, NULL, &error));
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_EXISTS));
	g_clear_error(&error);

	GFile *a0 = file_in_dir(dir, "sub/a.txt");
	assert(write_file(a0, "A", &error));
	g_object_unref(a0);
	GFile *b = file_in_dir(dir, "sub/b.txt");
	assert(write_file(b, "BB", &error));
	GFile *inner = file_in_dir(dir, "sub/inner");
	assert(g_file_make_directory(inner, NULL, &error));

	GFileInfo *info = g_file_query_info(subdir, "standard::*", G_FILE_QUERY_INFO_NONE, NULL,
					    &error);
	assert(info != NULL);
	assert(g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY);
	assert(g_file_info_get_is_hidden(info) == FALSE);
	g_object_unref(info);

	GFileEnumerator *en = g_file_enumerate_children(subdir, "standard::*",
							 G_FILE_QUERY_INFO_NONE, NULL, &error);
	assert(en != NULL && error == NULL);
	GFile *container = g_file_enumerator_get_container(en);
	assert(container != NULL && g_file_equal(container, subdir));
	GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
	GFileInfo *entry;
	while ((entry = g_file_enumerator_next_file(en, NULL, &error)) != NULL) {
		const gchar *name = g_file_info_get_name(entry);
		assert(name != NULL);
		if (strcmp(name, "a.txt") == 0) {
			assert(g_file_info_get_file_type(entry) == G_FILE_TYPE_REGULAR);
			assert(g_file_info_get_size(entry) == 1);
		} else if (strcmp(name, "inner") == 0) {
			assert(g_file_info_get_file_type(entry) == G_FILE_TYPE_DIRECTORY);
		}
		GFile *child = g_file_enumerator_get_child(en, entry);
		assert(child != NULL);
		g_object_unref(child);
		g_ptr_array_add(names, g_strdup(name));
		g_object_unref(entry);
	}
	assert(error == NULL);
	assert(names->len == 3);
	g_ptr_array_free(names, TRUE);
	assert(g_file_enumerator_close(en, NULL, &error));
	entry = g_file_enumerator_next_file(en, NULL, &error);
	assert(entry == NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CLOSED));
	g_clear_error(&error);
	g_object_unref(en);

	GFile *a = file_in_dir(dir, "sub/a.txt");
	gchar *text = read_file(a, &error);
	assert(text != NULL && strcmp(text, "A") == 0);
	g_free(text);

	/* Non-empty directory delete fails, files delete */
	assert(!g_file_delete(subdir, NULL, &error));
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_EMPTY));
	g_clear_error(&error);
	assert(g_file_delete(a, NULL, &error));
	assert(!g_file_delete(a, NULL, &error));
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND));
	g_clear_error(&error);
	assert(g_file_delete(b, NULL, &error));
	assert(g_file_delete(inner, NULL, &error));
	assert(g_file_delete(subdir, NULL, &error));

	/* make_directory_with_parents */
	GFile *nested = file_in_dir(dir, "x/y/z");
	assert(g_file_make_directory_with_parents(nested, NULL, &error));
	assert(error == NULL);
	assert(g_file_query_file_type(nested, G_FILE_QUERY_INFO_NONE, NULL) ==
	       G_FILE_TYPE_DIRECTORY);
	g_object_unref(nested);

	g_object_unref(a);
	g_object_unref(b);
	g_object_unref(inner);
	g_object_unref(subdir);
}

/* ------------------------------------------------------------------ */
/* GTask / GCancellable async tests                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	volatile gint done;
	gint timed_out;
	gssize int_result;
	gboolean bool_result;
	gchar *text;
	GError *error;
} AsyncState;

static gboolean async_guard_cb(gpointer data)
{
	AsyncState *st = data;
	st->timed_out = 1;
	g_atomic_int_set(&st->done, 1);
	return G_SOURCE_REMOVE;
}

static void wait_async(AsyncState *st)
{
	guint guard = g_timeout_add(3000, async_guard_cb, st);
	while (!g_atomic_int_get(&st->done))
		g_main_context_iteration(NULL, TRUE);
	if (!st->timed_out)
		g_source_remove(guard);
	assert(st->timed_out == 0);
}

static void sum_task_thread(GTask *task, gpointer source_object, gpointer task_data,
			    GCancellable *cancellable)
{
	(void)source_object;
	(void)cancellable;
	gint *nums = task_data;
	gint sum = 0;
	for (gint i = 0; i < 10; i++)
		sum += nums[i];
	g_task_return_int(task, sum);
}

typedef struct {
	AsyncState *state;
	GObject *expected_source;
} SumResultCtx;

static void sum_task_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	SumResultCtx *ctx = user_data;
	AsyncState *st = ctx->state;
	assert(G_IS_TASK(res));
	assert(g_task_is_valid(res, source));
	assert(g_async_result_get_user_data(res) == ctx);
	GObject *src = g_async_result_get_source_object(res);
	assert(src == ctx->expected_source);
	g_object_unref(src);
	st->int_result = g_task_propagate_int(G_TASK(res), &st->error);
	assert(!g_task_had_error(G_TASK(res)));
	g_atomic_int_set(&st->done, 1);
}

static void bool_task_thread(GTask *task, gpointer source_object, gpointer task_data,
			     GCancellable *cancellable)
{
	(void)source_object;
	(void)task_data;
	(void)cancellable;
	g_task_return_boolean(task, TRUE);
}

static void bool_task_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncState *st = user_data;
	(void)source;
	st->bool_result = g_task_propagate_boolean(G_TASK(res), &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void error_task_thread(GTask *task, gpointer source_object, gpointer task_data,
			      GCancellable *cancellable)
{
	(void)source_object;
	(void)task_data;
	(void)cancellable;
	g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "boom %d", 7);
}

static void error_task_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncState *st = user_data;
	(void)source;
	assert(g_task_had_error(G_TASK(res)));
	st->int_result = g_task_propagate_int(G_TASK(res), &st->error);
	assert(st->int_result == -1);
	assert(st->error != NULL);
	g_atomic_int_set(&st->done, 1);
}

static void cancel_task_thread(GTask *task, gpointer source_object, gpointer task_data,
			       GCancellable *cancellable)
{
	(void)source_object;
	(void)task_data;
	for (gint i = 0; i < 2000; i++) {
		if (g_cancellable_is_cancelled(cancellable))
			break;
		g_usleep(1000);
	}
	if (g_task_return_error_if_cancelled(task))
		return;
	g_task_return_int(task, 1);
}

static void cancel_task_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncState *st = user_data;
	(void)source;
	st->int_result = g_task_propagate_int(G_TASK(res), &st->error);
	assert(st->int_result == -1);
	g_atomic_int_set(&st->done, 1);
}

static gboolean cancel_timer_fired;
static gboolean cancel_timeout_cb(gpointer data)
{
	cancel_timer_fired = TRUE;
	g_cancellable_cancel(G_CANCELLABLE(data));
	return G_SOURCE_REMOVE;
}

static void precheck_thread(GTask *task, gpointer source_object, gpointer task_data,
			    GCancellable *cancellable)
{
	(void)source_object;
	(void)cancellable;
	gint *called = task_data;
	g_atomic_int_set(called, 1);
	g_task_return_int(task, 5);
}

static void precheck_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncState *st = user_data;
	(void)source;
	st->int_result = g_task_propagate_int(G_TASK(res), &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void async_read_thread(GTask *task, gpointer source_object, gpointer task_data,
			      GCancellable *cancellable)
{
	(void)source_object;
	(void)cancellable;
	const gchar *path = task_data;
	gint fd = open(path, O_RDONLY);
	if (fd < 0) {
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
					"cannot open %s", path);
		return;
	}
	char buf[256];
	ssize_t n = read(fd, buf, sizeof(buf));
	close(fd);
	if (n < 0) {
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "read failed");
		return;
	}
	g_task_return_pointer(task, g_strndup(buf, (gsize)n), g_free);
}

static void async_read_done(GObject *source, GAsyncResult *res, gpointer user_data)
{
	AsyncState *st = user_data;
	(void)source;
	st->text = g_task_propagate_pointer(G_TASK(res), &st->error);
	g_atomic_int_set(&st->done, 1);
}

static gint cancel_hook_count;
static void cancel_hook_cb(gpointer data)
{
	(void)data;
	cancel_hook_count++;
}

static void test_async_and_cancellable(const char *dir)
{
	/* int result + task data + source object */
	GObject *source_obj = g_object_new(G_TYPE_OBJECT, NULL);
	AsyncState st = { 0 };
	SumResultCtx ctx = { .state = &st, .expected_source = source_obj };
	GTask *task = g_task_new(source_obj, NULL, sum_task_done, &ctx);
	assert(task != NULL);
	gint *nums = g_new(gint, 10);
	for (gint i = 0; i < 10; i++)
		nums[i] = i + 1;
	g_task_set_task_data(task, nums, g_free);
	assert(g_task_get_task_data(task) == nums);
	assert(g_task_get_source_object(task) == source_obj);
	assert(g_task_get_cancellable(task) == NULL);
	g_task_run_in_thread(task, sum_task_thread);
	g_object_unref(task);
	wait_async(&st);
	assert(st.int_result == 55);
	assert(st.error == NULL);
	g_object_unref(source_obj);

	/* boolean result */
	AsyncState bst = { 0 };
	task = g_task_new(NULL, NULL, bool_task_done, &bst);
	g_task_run_in_thread(task, bool_task_thread);
	g_object_unref(task);
	wait_async(&bst);
	assert(bst.bool_result == TRUE);
	assert(bst.error == NULL);

	/* error result */
	AsyncState est = { 0 };
	task = g_task_new(NULL, NULL, error_task_done, &est);
	g_task_run_in_thread(task, error_task_thread);
	g_object_unref(task);
	wait_async(&est);
	assert(g_error_matches(est.error, G_IO_ERROR, G_IO_ERROR_FAILED));
	assert(strcmp(est.error->message, "boom 7") == 0);
	g_clear_error(&est.error);

	/* worker cancels while running */
	GCancellable *cancellable = g_cancellable_new();
	assert(cancellable != NULL);
	assert(!g_cancellable_is_cancelled(cancellable));
	cancel_hook_count = 0;
	gulong hook = g_cancellable_connect(cancellable, G_CALLBACK(cancel_hook_cb), NULL, NULL);
	assert(hook != 0);
	AsyncState cst = { 0 };
	task = g_task_new(NULL, cancellable, cancel_task_done, &cst);
	assert(g_task_get_cancellable(task) == cancellable);
	cancel_timer_fired = FALSE;
	guint cancel_timer = g_timeout_add(20, cancel_timeout_cb, cancellable);
	g_task_run_in_thread(task, cancel_task_thread);
	g_object_unref(task);
	wait_async(&cst);
	if (!cancel_timer_fired)
		g_source_remove(cancel_timer);
	assert(cst.int_result == -1);
	assert(g_error_matches(cst.error, G_IO_ERROR, G_IO_ERROR_CANCELLED));
	g_clear_error(&cst.error);
	assert(g_cancellable_is_cancelled(cancellable));
	assert(cancel_hook_count == 1);
	g_cancellable_disconnect(cancellable, hook);
	GError *cancel_error = NULL;
	assert(g_cancellable_set_error_if_cancelled(cancellable, &cancel_error));
	assert(g_error_matches(cancel_error, G_IO_ERROR, G_IO_ERROR_CANCELLED));
	g_clear_error(&cancel_error);
	g_cancellable_reset(cancellable);
	assert(!g_cancellable_is_cancelled(cancellable));
	g_object_unref(cancellable);

	/* pre-cancelled task still invokes the worker, but returns CANCELLED */
	GCancellable *pre = g_cancellable_new();
	g_cancellable_cancel(pre);
	volatile gint worker_called = 0;
	AsyncState pst = { 0 };
	task = g_task_new(NULL, pre, precheck_done, &pst);
	g_task_set_task_data(task, (gpointer)&worker_called, NULL);
	g_task_run_in_thread(task, precheck_thread);
	g_object_unref(task);
	wait_async(&pst);
	assert(worker_called == 1);
	assert(pst.int_result == -1);
	assert(g_error_matches(pst.error, G_IO_ERROR, G_IO_ERROR_CANCELLED));
	g_clear_error(&pst.error);
	g_object_unref(pre);

	/* async file read returning a pointer via GTask */
	GError *error = NULL;
	GFile *file = file_in_dir(dir, "async.txt");
	assert(write_file(file, "async data", &error));
	gchar *path = g_file_get_path(file);
	AsyncState ast = { 0 };
	task = g_task_new(NULL, NULL, async_read_done, &ast);
	g_task_set_task_data(task, path, g_free);
	g_task_run_in_thread(task, async_read_thread);
	g_object_unref(task);
	wait_async(&ast);
	assert(ast.error == NULL);
	assert(ast.text != NULL && strcmp(ast.text, "async data") == 0);
	g_free(ast.text);
	g_object_unref(file);

	/* worker returning error on missing file */
	GFile *missing = file_in_dir(dir, "no-such-async.txt");
	gchar *missing_path = g_file_get_path(missing);
	AsyncState mst = { 0 };
	task = g_task_new(NULL, NULL, async_read_done, &mst);
	g_task_set_task_data(task, missing_path, g_free);
	g_task_run_in_thread(task, async_read_thread);
	g_object_unref(task);
	wait_async(&mst);
	assert(mst.text == NULL);
	assert(g_error_matches(mst.error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND));
	g_clear_error(&mst.error);
	g_object_unref(missing);
}

int main(void)
{
	gchar *dir = make_tmpdir();
	test_paths_and_info(dir);
	test_create_read_write(dir);
	test_directories(dir);
	test_async_and_cancellable(dir);
	remove_tree(dir);
	g_free(dir);
	printf("test-gio: OK\n");
	return 0;
}
