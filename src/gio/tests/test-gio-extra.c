/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GIO compatibility test (DTK and system GIO 2.90):
 * GMemoryInputStream/GMemoryOutputStream, GFile async convenience APIs
 * (read/query/enumerate/load/replace/create/append/copy/move/mkdir/delete),
 * stream async APIs, cancellation and GIcon/GFileIcon.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
	volatile gint done;
	gint timed_out;
	gboolean bool_result;
	gssize ssize_result;
	GObject *object;
	char *text;
	gsize size;
	gsize bytes_done;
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
	guint guard = g_timeout_add(5000, async_guard_cb, st);
	while (!g_atomic_int_get(&st->done))
		g_main_context_iteration(NULL, TRUE);
	if (!st->timed_out)
		g_source_remove(guard);
	assert(st->timed_out == 0);
}

static void state_clear(AsyncState *st)
{
	if (st->error)
		g_error_free(st->error);
	if (st->object)
		g_object_unref(st->object);
	g_free(st->text);
	memset(st, 0, sizeof(*st));
}

static GFile *file_in_dir(const char *dir, const char *name)
{
	gchar *path = g_build_filename(dir, name, NULL);
	GFile *file = g_file_new_for_path(path);
	g_free(path);
	return file;
}

/* ------------------------------------------------------------------ */
/* Memory streams                                                      */
/* ------------------------------------------------------------------ */

static void test_memory_streams(void)
{
	GError *error = NULL;
	GMemoryInputStream *mis = G_MEMORY_INPUT_STREAM(g_memory_input_stream_new());
	assert(mis != NULL);
	g_memory_input_stream_add_data(mis, "hello ", 6, NULL);
	GBytes *bytes = g_bytes_new_static("world", 5);
	g_memory_input_stream_add_bytes(mis, bytes);
	gchar buf[32] = { 0 };
	gssize n = g_input_stream_read(G_INPUT_STREAM(mis), buf, 11, NULL, &error);
	assert(error == NULL && n == 11 && memcmp(buf, "hello world", 11) == 0);
	n = g_input_stream_read(G_INPUT_STREAM(mis), buf, sizeof(buf), NULL, &error);
	assert(error == NULL && n == 0);
	assert(g_input_stream_close(G_INPUT_STREAM(mis), NULL, &error));
	assert(error == NULL);
	assert(g_input_stream_is_closed(G_INPUT_STREAM(mis)));
	n = g_input_stream_read(G_INPUT_STREAM(mis), buf, 1, NULL, &error);
	assert(n == -1 && error != NULL);
	assert(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CLOSED));
	g_clear_error(&error);
	g_object_unref(mis);

	GInputStream *from_data = g_memory_input_stream_new_from_data("abcdef", 6, NULL);
	assert(g_input_stream_skip(from_data, 2, NULL, &error) == 2);
	assert(g_input_stream_read(from_data, buf, 10, NULL, &error) == 4);
	assert(memcmp(buf, "cdef", 4) == 0);
	g_object_unref(from_data);

	GBytes *init = g_bytes_new_static("12345", 5);
	GInputStream *from_bytes = g_memory_input_stream_new_from_bytes(init);
	assert(g_input_stream_read(from_bytes, buf, 5, NULL, &error) == 5);
	assert(memcmp(buf, "12345", 5) == 0);
	g_object_unref(from_bytes);
	g_bytes_unref(init);

	/* Resizable output stream */
	GOutputStream *mos = g_memory_output_stream_new_resizable();
	GMemoryOutputStream *mmos = G_MEMORY_OUTPUT_STREAM(mos);
	gsize written = 0;
	assert(g_output_stream_write_all(mos, "hello ", 6, &written, NULL, &error));
	assert(written == 6 && error == NULL);
	GBytes *wb = g_bytes_new_static("world", 5);
	assert(g_output_stream_write_bytes(mos, wb, NULL, &error) == 5);
	assert(g_output_stream_flush(mos, NULL, &error));
	assert(error == NULL);
	assert(g_memory_output_stream_get_data_size(mmos) == 11);
	assert(memcmp(g_memory_output_stream_get_data(mmos), "hello world", 11) == 0);
	assert(g_output_stream_close(mos, NULL, &error));
	assert(error == NULL && g_output_stream_is_closed(mos));
	GBytes *stolen = g_memory_output_stream_steal_as_bytes(mmos);
	assert(stolen != NULL);
	gsize stolen_size = 0;
	const void *stolen_data = g_bytes_get_data(stolen, &stolen_size);
	assert(stolen_size == 11 && memcmp(stolen_data, "hello world", 11) == 0);
	g_bytes_unref(stolen);
	g_object_unref(mos);
	g_bytes_unref(wb);

	/* Fixed-size output stream */
	char fixed[8] = { 0 };
	GOutputStream *fos = g_memory_output_stream_new(fixed, sizeof(fixed), NULL, NULL);
	assert(g_memory_output_stream_get_data(G_MEMORY_OUTPUT_STREAM(fos)) == fixed);
	assert(g_memory_output_stream_get_size(G_MEMORY_OUTPUT_STREAM(fos)) == 8);
	assert(g_output_stream_write_all(fos, "12345678", 8, &written, NULL, &error));
	assert(written == 8 && error == NULL);
	assert(g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(fos)) == 8);
	assert(memcmp(fixed, "12345678", 8) == 0);
	assert(!g_output_stream_write_all(fos, "x", 1, &written, NULL, &error));
	assert(error != NULL);
	g_clear_error(&error);
	g_object_unref(fos);
}

/* ------------------------------------------------------------------ */
/* Stream async operations                                             */
/* ------------------------------------------------------------------ */

static void read_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->ssize_result = g_input_stream_read_finish(G_INPUT_STREAM(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void read_all_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_input_stream_read_all_finish(G_INPUT_STREAM(source), res,
							 &st->bytes_done, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void read_bytes_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	GBytes *bytes = g_input_stream_read_bytes_finish(G_INPUT_STREAM(source), res, &st->error);
	if (bytes) {
		gconstpointer p = g_bytes_get_data(bytes, &st->size);
		st->text = g_strndup(p, st->size);
		g_bytes_unref(bytes);
	}
	g_atomic_int_set(&st->done, 1);
}

static void close_input_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_input_stream_close_finish(G_INPUT_STREAM(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void write_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->ssize_result = g_output_stream_write_finish(G_OUTPUT_STREAM(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void write_all_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_output_stream_write_all_finish(G_OUTPUT_STREAM(source), res,
							   &st->bytes_done, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void flush_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_output_stream_flush_finish(G_OUTPUT_STREAM(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void close_output_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_output_stream_close_finish(G_OUTPUT_STREAM(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void test_stream_async(void)
{
	AsyncState st;
	GError *error = NULL;

	/* input stream async read / read_all / read_bytes / close */
	GInputStream *in = g_memory_input_stream_new_from_data("async input", 11, NULL);
	memset(&st, 0, sizeof(st));
	char buf[32] = { 0 };
	g_input_stream_read_async(in, buf, 5, G_PRIORITY_DEFAULT, NULL, read_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.ssize_result == 5);
	assert(memcmp(buf, "async", 5) == 0);
	state_clear(&st);

	memset(&st, 0, sizeof(st));
	g_input_stream_read_all_async(in, buf, 6, G_PRIORITY_DEFAULT, NULL, read_all_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	assert(st.bytes_done == 6 && memcmp(buf, " input", 6) == 0);
	state_clear(&st);

	GInputStream *in2 = g_memory_input_stream_new_from_data("bytes", 5, NULL);
	memset(&st, 0, sizeof(st));
	g_input_stream_read_bytes_async(in2, 5, G_PRIORITY_DEFAULT, NULL, read_bytes_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.text != NULL && strcmp(st.text, "bytes") == 0);
	state_clear(&st);

	memset(&st, 0, sizeof(st));
	g_input_stream_close_async(in2, G_PRIORITY_DEFAULT, NULL, close_input_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	g_object_unref(in);
	g_object_unref(in2);

	/* output stream async write / write_all / flush / close */
	GOutputStream *out = g_memory_output_stream_new_resizable();
	memset(&st, 0, sizeof(st));
	g_output_stream_write_async(out, "part1", 5, G_PRIORITY_DEFAULT, NULL, write_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.ssize_result == 5);
	state_clear(&st);

	memset(&st, 0, sizeof(st));
	g_output_stream_write_all_async(out, "part2", 5, G_PRIORITY_DEFAULT, NULL,
					write_all_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result && st.bytes_done == 5);
	state_clear(&st);

	memset(&st, 0, sizeof(st));
	g_output_stream_flush_async(out, G_PRIORITY_DEFAULT, NULL, flush_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);

	GMemoryOutputStream *mout = G_MEMORY_OUTPUT_STREAM(out);
	gsize dsize = g_memory_output_stream_get_data_size(mout);
	assert(dsize == 10);
	assert(memcmp(g_memory_output_stream_get_data(mout), "part1part2", 10) == 0);

	memset(&st, 0, sizeof(st));
	g_output_stream_close_async(out, G_PRIORITY_DEFAULT, NULL, close_output_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	assert(g_output_stream_is_closed(out));
	g_object_unref(out);
	(void)error;
}

/* ------------------------------------------------------------------ */
/* File async operations                                               */
/* ------------------------------------------------------------------ */

static void query_info_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->object = G_OBJECT(g_file_query_info_finish(G_FILE(source), res, &st->error));
	g_atomic_int_set(&st->done, 1);
}

static void read_async_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->object = G_OBJECT(g_file_read_finish(G_FILE(source), res, &st->error));
	g_atomic_int_set(&st->done, 1);
}

static void enumerate_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->object = G_OBJECT(g_file_enumerate_children_finish(G_FILE(source), res, &st->error));
	g_atomic_int_set(&st->done, 1);
}

static void load_contents_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	gsize length = 0;
	gchar *etag = NULL;
	st->bool_result = g_file_load_contents_finish(G_FILE(source), res, &st->text, &length,
						      &etag, &st->error);
	st->size = length;
	g_free(etag);
	g_atomic_int_set(&st->done, 1);
}

static void replace_contents_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_file_replace_contents_finish(G_FILE(source), res, NULL, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void create_async_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->object = G_OBJECT(g_file_create_finish(G_FILE(source), res, &st->error));
	g_atomic_int_set(&st->done, 1);
}

static void append_async_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->object = G_OBJECT(g_file_append_to_finish(G_FILE(source), res, &st->error));
	g_atomic_int_set(&st->done, 1);
}

static void bool_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	if (G_IS_FILE(source))
		st->bool_result = g_file_delete_finish(G_FILE(source), res, &st->error);
	else
		st->bool_result = g_file_make_directory_finish(G_FILE(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void mkdir_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_file_make_directory_finish(G_FILE(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void copy_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_file_copy_finish(G_FILE(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void move_done(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->bool_result = g_file_move_finish(G_FILE(source), res, &st->error);
	g_atomic_int_set(&st->done, 1);
}

static void test_file_async(const char *dir)
{
	AsyncState st;
	GError *error = NULL;
	GFile *file = file_in_dir(dir, "async-file.txt");
	GFile *other = file_in_dir(dir, "async-other.txt");
	GFile *moved = file_in_dir(dir, "async-moved.txt");
	gchar *path = g_file_get_path(file);
	assert(g_file_replace_contents(file, "initial async file", 18, NULL, FALSE,
				       G_FILE_CREATE_NONE, NULL, NULL, &error));
	assert(error == NULL);

	/* load_contents sync */
	gchar *contents = NULL;
	gsize length = 0;
	assert(g_file_load_contents(file, NULL, &contents, &length, NULL, &error));
	assert(error == NULL && length == 18 && strcmp(contents, "initial async file") == 0);
	g_free(contents);

	/* query_info_async */
	memset(&st, 0, sizeof(st));
	g_file_query_info_async(file, "standard::*", G_FILE_QUERY_INFO_NONE, G_PRIORITY_DEFAULT,
				NULL, query_info_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.object != NULL);
	GFileInfo *info = G_FILE_INFO(st.object);
	assert(strcmp(g_file_info_get_name(info), "async-file.txt") == 0);
	assert(g_file_info_get_size(info) == 18);
	state_clear(&st);

	/* read_async */
	memset(&st, 0, sizeof(st));
	g_file_read_async(file, G_PRIORITY_DEFAULT, NULL, read_async_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.object != NULL);
	GFileInputStream *fis = G_FILE_INPUT_STREAM(st.object);
	char buf[64] = { 0 };
	gsize got = 0;
	assert(g_input_stream_read_all(G_INPUT_STREAM(fis), buf, 64, &got, NULL, &error));
	assert(error == NULL && got == 18 && memcmp(buf, "initial async file", 18) == 0);
	state_clear(&st);

	/* enumerate_children_async */
	memset(&st, 0, sizeof(st));
	g_file_enumerate_children_async(file_in_dir(dir, "."), "standard::*",
					G_FILE_QUERY_INFO_NONE, G_PRIORITY_DEFAULT, NULL,
					enumerate_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.object != NULL);
	GFileEnumerator *en = G_FILE_ENUMERATOR(st.object);
	GFileInfo *child;
	gboolean found = FALSE;
	while ((child = g_file_enumerator_next_file(en, NULL, NULL)) != NULL) {
		if (strcmp(g_file_info_get_name(child), "async-file.txt") == 0)
			found = TRUE;
		g_object_unref(child);
	}
	assert(found);
	assert(g_file_enumerator_close(en, NULL, &error));
	state_clear(&st);

	/* load_contents_async */
	memset(&st, 0, sizeof(st));
	g_file_load_contents_async(file, NULL, load_contents_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result && st.size == 18);
	assert(strcmp(st.text, "initial async file") == 0);
	state_clear(&st);

	/* replace_contents_async */
	memset(&st, 0, sizeof(st));
	g_file_replace_contents_async(file, "replaced async", 14, NULL, FALSE,
				       G_FILE_CREATE_NONE, NULL, replace_contents_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	assert(g_file_load_contents(file, NULL, &contents, &length, NULL, &error));
	assert(error == NULL && length == 14 && strcmp(contents, "replaced async") == 0);
	g_free(contents);

	/* replace_contents_bytes_async */
	GBytes *b = g_bytes_new_static("bytes async", 11);
	memset(&st, 0, sizeof(st));
	g_file_replace_contents_bytes_async(file, b, NULL, FALSE, G_FILE_CREATE_NONE, NULL,
					    replace_contents_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	g_bytes_unref(b);
	assert(g_file_load_contents(file, NULL, &contents, &length, NULL, &error));
	assert(error == NULL && length == 11 && strcmp(contents, "bytes async") == 0);
	g_free(contents);

	/* create_async + append_to_async */
	memset(&st, 0, sizeof(st));
	g_file_create_async(other, G_FILE_CREATE_NONE, G_PRIORITY_DEFAULT, NULL,
			    create_async_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.object != NULL);
	GFileOutputStream *fos = G_FILE_OUTPUT_STREAM(st.object);
	gsize written = 0;
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(fos), "created", 7, &written, NULL,
					 &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(fos), NULL, &error));
	state_clear(&st);

	memset(&st, 0, sizeof(st));
	g_file_append_to_async(other, G_FILE_CREATE_NONE, G_PRIORITY_DEFAULT, NULL,
			       append_async_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.object != NULL);
	fos = G_FILE_OUTPUT_STREAM(st.object);
	assert(g_output_stream_write_all(G_OUTPUT_STREAM(fos), "-more", 5, &written, NULL,
					 &error));
	assert(g_output_stream_close(G_OUTPUT_STREAM(fos), NULL, &error));
	state_clear(&st);
	assert(g_file_load_contents(other, NULL, &contents, &length, NULL, &error));
	assert(error == NULL && strcmp(contents, "created-more") == 0);
	g_free(contents);

	/* copy_async + move_async */
	memset(&st, 0, sizeof(st));
	g_file_copy_async(other, moved, G_FILE_COPY_OVERWRITE, G_PRIORITY_DEFAULT, NULL, NULL,
			  NULL, copy_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	assert(g_file_query_exists(moved, NULL));
	assert(g_file_load_contents(moved, NULL, &contents, &length, NULL, &error));
	assert(error == NULL && strcmp(contents, "created-more") == 0);
	g_free(contents);

	GFile *moved2 = file_in_dir(dir, "async-moved2.txt");
	memset(&st, 0, sizeof(st));
	g_file_move_async(moved, moved2, G_FILE_COPY_OVERWRITE, G_PRIORITY_DEFAULT, NULL, NULL,
			  NULL, move_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	assert(!g_file_query_exists(moved, NULL));
	assert(g_file_query_exists(moved2, NULL));

	/* make_directory_async */
	GFile *newdir = file_in_dir(dir, "async-dir");
	memset(&st, 0, sizeof(st));
	g_file_make_directory_async(newdir, G_PRIORITY_DEFAULT, NULL, mkdir_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	assert(g_file_query_file_type(newdir, G_FILE_QUERY_INFO_NONE, NULL) ==
	       G_FILE_TYPE_DIRECTORY);

	/* delete_async for file + empty dir */
	memset(&st, 0, sizeof(st));
	g_file_delete_async(moved2, G_PRIORITY_DEFAULT, NULL, bool_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);
	assert(!g_file_query_exists(moved2, NULL));
	memset(&st, 0, sizeof(st));
	g_file_delete_async(newdir, G_PRIORITY_DEFAULT, NULL, bool_done, &st);
	wait_async(&st);
	assert(st.error == NULL && st.bool_result);
	state_clear(&st);

	/* cancellation */
	memset(&st, 0, sizeof(st));
	GCancellable *cancellable = g_cancellable_new();
	g_cancellable_cancel(cancellable);
	g_file_read_async(file, G_PRIORITY_DEFAULT, cancellable, read_async_done, &st);
	wait_async(&st);
	assert(st.object == NULL && st.error != NULL);
	assert(g_error_matches(st.error, G_IO_ERROR, G_IO_ERROR_CANCELLED));
	state_clear(&st);
	g_object_unref(cancellable);

	/* error path: reading a missing file asynchronously */
	GFile *missing = file_in_dir(dir, "missing-async-file.txt");
	memset(&st, 0, sizeof(st));
	g_file_read_async(missing, G_PRIORITY_DEFAULT, NULL, read_async_done, &st);
	wait_async(&st);
	assert(st.object == NULL && st.error != NULL);
	assert(g_error_matches(st.error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND));
	state_clear(&st);
	g_object_unref(missing);

	/* file icon / filename URI conversion */
	GIcon *icon = g_file_icon_new(other);
	assert(icon != NULL && G_IS_ICON(icon));
	GFile *icon_file = g_file_icon_get_file(G_FILE_ICON(icon));
	assert(icon_file != NULL && g_file_equal(icon_file, other));
	gchar *icon_str = g_icon_to_string(icon);
	assert(icon_str != NULL && icon_str[0] != '\0');
	GIcon *icon2 = g_icon_new_for_string(icon_str, &error);
	assert(icon2 != NULL && error == NULL);
	assert(g_icon_equal(icon, icon2));
	g_free(icon_str);
	g_object_unref(icon2);
	g_object_unref(icon);

	gchar *uri = g_filename_to_uri(path, NULL, &error);
	assert(uri != NULL && error == NULL && g_str_has_prefix(uri, "file://"));
	gchar *back = g_filename_from_uri(uri, NULL, &error);
	assert(back != NULL && error == NULL && strcmp(back, path) == 0);
	g_free(uri);
	g_free(back);

	g_free(path);
	g_object_unref(moved2);
	g_object_unref(newdir);
	g_object_unref(moved);
	g_object_unref(other);
	g_object_unref(file);
}


static void test_file_info_attributes(void)
{
	GFileInfo *info = g_file_info_new();
	assert(info != NULL && G_IS_FILE_INFO(info));
	g_file_info_set_name(info, "file.txt");
	g_file_info_set_display_name(info, "File");
	g_file_info_set_edit_name(info, "file");
	g_file_info_set_content_type(info, "text/plain");
	g_file_info_set_file_type(info, G_FILE_TYPE_REGULAR);
	g_file_info_set_size(info, 1234);
	g_file_info_set_is_hidden(info, TRUE);
	g_file_info_set_is_symlink(info, TRUE);
	g_file_info_set_symlink_target(info, "target");
	assert(strcmp(g_file_info_get_name(info), "file.txt") == 0);
	assert(strcmp(g_file_info_get_display_name(info), "File") == 0);
	assert(strcmp(g_file_info_get_edit_name(info), "file") == 0);
	assert(strcmp(g_file_info_get_content_type(info), "text/plain") == 0);
	assert(g_file_info_get_file_type(info) == G_FILE_TYPE_REGULAR);
	assert(g_file_info_get_size(info) == 1234);
	assert(g_file_info_get_is_hidden(info));
	assert(!g_file_info_get_is_backup(info));
	assert(g_file_info_get_is_symlink(info));
	assert(strcmp(g_file_info_get_symlink_target(info), "target") == 0);
	assert(g_file_info_has_attribute(info, G_FILE_ATTRIBUTE_STANDARD_NAME));
	assert(g_file_info_get_attribute_type(info, G_FILE_ATTRIBUTE_STANDARD_SIZE) ==
	       G_FILE_ATTRIBUTE_TYPE_UINT64);
	assert(g_file_info_get_attribute_uint64(info, G_FILE_ATTRIBUTE_STANDARD_SIZE) == 1234);
	assert(g_file_info_get_attribute_uint32(info, G_FILE_ATTRIBUTE_STANDARD_TYPE) ==
	       (guint32)G_FILE_TYPE_REGULAR);

	g_file_info_set_attribute_string(info, "test::string", "value");
	g_file_info_set_attribute_boolean(info, "test::bool", TRUE);
	g_file_info_set_attribute_uint32(info, "test::u32", 77);
	g_file_info_set_attribute_int32(info, "test::i32", -5);
	g_file_info_set_attribute_uint64(info, "test::u64", G_MAXUINT64 - 1);
	g_file_info_set_attribute_int64(info, "test::i64", G_MININT64 + 1);
	char *strv[] = { (char *)"one", (char *)"two", NULL };
	g_file_info_set_attribute_stringv(info, "test::strv", strv);
	assert(g_file_info_get_attribute_type(info, "test::string") == G_FILE_ATTRIBUTE_TYPE_STRING);
	assert(strcmp(g_file_info_get_attribute_string(info, "test::string"), "value") == 0);
	assert(g_file_info_get_attribute_boolean(info, "test::bool"));
	assert(g_file_info_get_attribute_uint32(info, "test::u32") == 77);
	assert(g_file_info_get_attribute_int32(info, "test::i32") == -5);
	assert(g_file_info_get_attribute_uint64(info, "test::u64") == G_MAXUINT64 - 1);
	assert(g_file_info_get_attribute_int64(info, "test::i64") == G_MININT64 + 1);
	char **gotv = g_file_info_get_attribute_stringv(info, "test::strv");
	assert(gotv != NULL && strcmp(gotv[0], "one") == 0 && strcmp(gotv[1], "two") == 0);
	gchar *as_str = g_file_info_get_attribute_as_string(info, "test::u32");
	assert(as_str != NULL && strcmp(as_str, "77") == 0);
	g_free(as_str);

	GFileInfo *copy = g_file_info_new();
	g_file_info_copy_into(info, copy);
	assert(strcmp(g_file_info_get_name(copy), "file.txt") == 0);
	assert(g_file_info_get_size(copy) == 1234);
	assert(strcmp(g_file_info_get_attribute_string(copy, "test::string"), "value") == 0);
	g_file_info_remove_attribute(copy, "test::string");
	assert(!g_file_info_has_attribute(copy, "test::string"));
	g_file_info_remove_attribute(copy, "test::missing");
	g_object_unref(copy);
	g_object_unref(info);
}

int main(void)
{
	test_file_info_attributes();
	test_memory_streams();
	test_stream_async();
	char tmpl[] = "/tmp/dtk-gio-extra-XXXXXX";
	char *dir = mkdtemp(tmpl);
	assert(dir != NULL);
	test_file_async(dir);
	char *cmd = g_strdup_printf("rm -rf '%s'", dir);
	assert(system(cmd) == 0);
	g_free(cmd);
	printf("test-gio-extra: OK\n");
	return 0;
}
