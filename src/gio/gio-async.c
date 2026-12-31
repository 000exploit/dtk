/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO async convenience APIs (GTask worker-thread backed), memory
 * input/output streams, and related file helpers.
 */
#include "gio-private.h"

#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Generic async helpers                                               */
/* ------------------------------------------------------------------ */

static gpointer dtk_task_finish_pointer(gpointer result, gpointer source_object, GError **error)
{
	(void)source_object;
	if (!result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	return g_task_propagate_pointer((GTask *)result, error);
}

static gboolean dtk_task_finish_boolean(gpointer result, GError **error)
{
	if (!result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	return g_task_propagate_boolean((GTask *)result, error);
}

static gssize dtk_task_finish_int(gpointer result, GError **error)
{
	if (!result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return -1;
	}
	return g_task_propagate_int((GTask *)result, error);
}

/* ------------------------------------------------------------------ */
/* GFile async operations                                              */
/* ------------------------------------------------------------------ */

typedef struct {
	GFileCreateFlags flags;
	gchar *etag;
	gboolean make_backup;
	gboolean has_etag;
} DTKFileOpenData;

static void dtk_file_open_data_free(gpointer data)
{
	DTKFileOpenData *d = data;
	g_free(d->etag);
	g_free(d);
}

static void dtk_file_read_worker(GTask *task, gpointer source_object, gpointer task_data,
				 GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	GFileInputStream *stream = g_file_read(source_object, cancellable, &error);
	if (!stream)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, stream, g_object_unref);
}

void g_file_read_async(GFile *file, int io_priority, GCancellable *cancellable,
		       GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_read_async);
	g_task_run_in_thread(task, dtk_file_read_worker);
	g_object_unref(task);
}

GFileInputStream *g_file_read_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(res, file, error);
}

static void dtk_file_append_worker(GTask *task, gpointer source_object, gpointer task_data,
				   GCancellable *cancellable)
{
	DTKFileOpenData *d = task_data;
	GError *error = NULL;
	GFileOutputStream *stream = g_file_append_to(source_object, d->flags, cancellable, &error);
	if (!stream)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, stream, g_object_unref);
}

void g_file_append_to_async(GFile *file, GFileCreateFlags flags, int io_priority,
			    GCancellable *cancellable, GAsyncReadyCallback callback,
			    gpointer user_data)
{
	DTKFileOpenData *d = g_new0(DTKFileOpenData, 1);
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_append_to_async);
	g_task_set_task_data(task, d, dtk_file_open_data_free);
	g_task_run_in_thread(task, dtk_file_append_worker);
	g_object_unref(task);
}

GFileOutputStream *g_file_append_to_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(res, file, error);
}

static void dtk_file_create_worker(GTask *task, gpointer source_object, gpointer task_data,
				   GCancellable *cancellable)
{
	DTKFileOpenData *d = task_data;
	GError *error = NULL;
	GFileOutputStream *stream = g_file_create(source_object, d->flags, cancellable, &error);
	if (!stream)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, stream, g_object_unref);
}

void g_file_create_async(GFile *file, GFileCreateFlags flags, int io_priority,
			 GCancellable *cancellable, GAsyncReadyCallback callback,
			 gpointer user_data)
{
	DTKFileOpenData *d = g_new0(DTKFileOpenData, 1);
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_create_async);
	g_task_set_task_data(task, d, dtk_file_open_data_free);
	g_task_run_in_thread(task, dtk_file_create_worker);
	g_object_unref(task);
}

GFileOutputStream *g_file_create_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(res, file, error);
}

static void dtk_file_replace_worker(GTask *task, gpointer source_object, gpointer task_data,
				    GCancellable *cancellable)
{
	DTKFileOpenData *d = task_data;
	GError *error = NULL;
	GFileOutputStream *stream = g_file_replace(source_object, d->etag, d->make_backup,
						   d->flags, cancellable, &error);
	if (!stream)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, stream, g_object_unref);
}

void g_file_replace_async(GFile *file, const char *etag, gboolean make_backup,
			  GFileCreateFlags flags, int io_priority, GCancellable *cancellable,
			  GAsyncReadyCallback callback, gpointer user_data)
{
	DTKFileOpenData *d = g_new0(DTKFileOpenData, 1);
	d->flags = flags;
	d->etag = g_strdup(etag);
	d->make_backup = make_backup;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_replace_async);
	g_task_set_task_data(task, d, dtk_file_open_data_free);
	g_task_run_in_thread(task, dtk_file_replace_worker);
	g_object_unref(task);
}

GFileOutputStream *g_file_replace_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(res, file, error);
}

static void dtk_file_delete_worker(GTask *task, gpointer source_object, gpointer task_data,
				   GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	if (g_file_delete(source_object, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_file_delete_async(GFile *file, int io_priority, GCancellable *cancellable,
			 GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_delete_async);
	g_task_run_in_thread(task, dtk_file_delete_worker);
	g_object_unref(task);
}

gboolean g_file_delete_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(res, error);
}

static void dtk_file_mkdir_worker(GTask *task, gpointer source_object, gpointer task_data,
				  GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	if (g_file_make_directory(source_object, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_file_make_directory_async(GFile *file, int io_priority, GCancellable *cancellable,
				 GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_make_directory_async);
	g_task_run_in_thread(task, dtk_file_mkdir_worker);
	g_object_unref(task);
}

gboolean g_file_make_directory_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(res, error);
}

typedef struct {
	gchar *attributes;
	GFileQueryInfoFlags flags;
} DTKQueryData;

static void dtk_query_data_free(gpointer data)
{
	DTKQueryData *d = data;
	g_free(d->attributes);
	g_free(d);
}

static void dtk_file_query_info_worker(GTask *task, gpointer source_object, gpointer task_data,
				       GCancellable *cancellable)
{
	DTKQueryData *d = task_data;
	GError *error = NULL;
	GFileInfo *info = g_file_query_info(source_object, d->attributes, d->flags, cancellable,
					    &error);
	if (!info)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, info, g_object_unref);
}

void g_file_query_info_async(GFile *file, const char *attributes, GFileQueryInfoFlags flags,
			     int io_priority, GCancellable *cancellable,
			     GAsyncReadyCallback callback, gpointer user_data)
{
	DTKQueryData *d = g_new0(DTKQueryData, 1);
	d->attributes = g_strdup(attributes);
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_query_info_async);
	g_task_set_task_data(task, d, dtk_query_data_free);
	g_task_run_in_thread(task, dtk_file_query_info_worker);
	g_object_unref(task);
}

GFileInfo *g_file_query_info_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(res, file, error);
}

static void dtk_file_enumerate_worker(GTask *task, gpointer source_object, gpointer task_data,
				      GCancellable *cancellable)
{
	DTKQueryData *d = task_data;
	GError *error = NULL;
	GFileEnumerator *en = g_file_enumerate_children(source_object, d->attributes, d->flags,
							cancellable, &error);
	if (!en)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, en, g_object_unref);
}

void g_file_enumerate_children_async(GFile *file, const char *attributes,
				     GFileQueryInfoFlags flags, int io_priority,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data)
{
	DTKQueryData *d = g_new0(DTKQueryData, 1);
	d->attributes = g_strdup(attributes);
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_enumerate_children_async);
	g_task_set_task_data(task, d, dtk_query_data_free);
	g_task_run_in_thread(task, dtk_file_enumerate_worker);
	g_object_unref(task);
}

GFileEnumerator *g_file_enumerate_children_finish(GFile *file, GAsyncResult *res,
						  GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(res, file, error);
}

typedef struct {
	gchar *contents;
	gsize length;
	gchar *etag;
} DTKLoadContentsResult;

static void dtk_load_contents_worker(GTask *task, gpointer source_object, gpointer task_data,
				     GCancellable *cancellable)
{
	(void)task_data;
	DTKLoadContentsResult *res = g_new0(DTKLoadContentsResult, 1);
	GError *error = NULL;
	if (!g_file_load_contents(source_object, cancellable, &res->contents, &res->length,
				  &res->etag, &error)) {
		g_free(res);
		g_task_return_error(task, error);
	} else {
		g_task_return_pointer(task, res, g_free);
	}
}

void g_file_load_contents_async(GFile *file, GCancellable *cancellable,
				GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_file_load_contents_async);
	g_task_run_in_thread(task, dtk_load_contents_worker);
	g_object_unref(task);
}

gboolean g_file_load_contents_finish(GFile *file, GAsyncResult *res, char **contents,
				     gsize *length, char **etag_out, GError **error)
{
	if (contents)
		*contents = NULL;
	if (length)
		*length = 0;
	if (etag_out)
		*etag_out = NULL;
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	DTKLoadContentsResult *r = g_task_propagate_pointer((GTask *)res, error);
	if (!r)
		return FALSE;
	if (contents)
		*contents = r->contents;
	else
		g_free(r->contents);
	if (length)
		*length = r->length;
	if (etag_out)
		*etag_out = r->etag;
	else
		g_free(r->etag);
	g_free(r);
	return TRUE;
}

typedef struct {
	gchar *contents;
	gsize length;
	gboolean has_length;
	gchar *etag;
	gboolean make_backup;
	GFileCreateFlags flags;
	GBytes *bytes;
} DTKReplaceData;

static void dtk_replace_data_free(gpointer data)
{
	DTKReplaceData *d = data;
	g_free(d->contents);
	g_free(d->etag);
	if (d->bytes)
		g_bytes_unref(d->bytes);
	g_free(d);
}

static void dtk_file_replace_contents_worker(GTask *task, gpointer source_object,
					     gpointer task_data, GCancellable *cancellable)
{
	DTKReplaceData *d = task_data;
	GError *error = NULL;
	const char *contents = d->contents;
	gsize length = d->length;
	gconstpointer bytes_data = NULL;
	if (d->bytes) {
		contents = g_bytes_get_data(d->bytes, &length);
		bytes_data = contents;
		(void)bytes_data;
	}
	gchar *new_etag = NULL;
	if (g_file_replace_contents(source_object, contents, length, d->etag, d->make_backup,
				    d->flags, &new_etag, cancellable, &error)) {
		g_task_return_pointer(task, new_etag, g_free);
	} else {
		g_free(new_etag);
		g_task_return_error(task, error);
	}
}

void g_file_replace_contents_async(GFile *file, const char *contents, gsize length,
				   const char *etag, gboolean make_backup,
				   GFileCreateFlags flags, GCancellable *cancellable,
				   GAsyncReadyCallback callback, gpointer user_data)
{
	DTKReplaceData *d = g_new0(DTKReplaceData, 1);
	d->contents = g_memdup2(contents, length);
	d->length = length;
	d->etag = g_strdup(etag);
	d->make_backup = make_backup;
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_file_replace_contents_async);
	g_task_set_task_data(task, d, dtk_replace_data_free);
	g_task_run_in_thread(task, dtk_file_replace_contents_worker);
	g_object_unref(task);
}

void g_file_replace_contents_bytes_async(GFile *file, GBytes *contents, const char *etag,
					 gboolean make_backup, GFileCreateFlags flags,
					 GCancellable *cancellable,
					 GAsyncReadyCallback callback, gpointer user_data)
{
	DTKReplaceData *d = g_new0(DTKReplaceData, 1);
	d->bytes = g_bytes_ref(contents);
	d->etag = g_strdup(etag);
	d->make_backup = make_backup;
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_file_replace_contents_bytes_async);
	g_task_set_task_data(task, d, dtk_replace_data_free);
	g_task_run_in_thread(task, dtk_file_replace_contents_worker);
	g_object_unref(task);
}

gboolean g_file_replace_contents_finish(GFile *file, GAsyncResult *res, char **new_etag,
					GError **error)
{
	if (new_etag)
		*new_etag = NULL;
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	gchar *etag = g_task_propagate_pointer((GTask *)res, error);
	if (g_task_had_error((GTask *)res)) {
		g_free(etag);
		return FALSE;
	}
	if (new_etag)
		*new_etag = etag;
	else
		g_free(etag);
	return TRUE;
}

typedef struct {
	GFile *destination;
	GFileCopyFlags flags;
} DTKCopyMoveData;

static void dtk_copy_move_data_free(gpointer data)
{
	DTKCopyMoveData *d = data;
	if (d->destination)
		g_object_unref(d->destination);
	g_free(d);
}

static void dtk_file_copy_worker(GTask *task, gpointer source_object, gpointer task_data,
				 GCancellable *cancellable)
{
	DTKCopyMoveData *d = task_data;
	GError *error = NULL;
	if (g_file_copy(source_object, d->destination, d->flags, cancellable, NULL, NULL, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_file_copy_async(GFile *source, GFile *destination, GFileCopyFlags flags, int io_priority,
		       GCancellable *cancellable, void *progress_callback,
		       gpointer progress_callback_data, GAsyncReadyCallback callback,
		       gpointer user_data)
{
	(void)progress_callback;
	(void)progress_callback_data;
	DTKCopyMoveData *d = g_new0(DTKCopyMoveData, 1);
	d->destination = g_object_ref(destination);
	d->flags = flags;
	GTask *task = g_task_new(source, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_copy_async);
	g_task_set_task_data(task, d, dtk_copy_move_data_free);
	g_task_run_in_thread(task, dtk_file_copy_worker);
	g_object_unref(task);
}

gboolean g_file_copy_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(res, error);
}

static void dtk_file_move_worker(GTask *task, gpointer source_object, gpointer task_data,
				 GCancellable *cancellable)
{
	DTKCopyMoveData *d = task_data;
	GError *error = NULL;
	if (g_file_move(source_object, d->destination, d->flags, cancellable, NULL, NULL, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_file_move_async(GFile *source, GFile *destination, GFileCopyFlags flags, int io_priority,
		       GCancellable *cancellable, void *progress_callback,
		       gpointer progress_callback_data, GAsyncReadyCallback callback,
		       gpointer user_data)
{
	(void)progress_callback;
	(void)progress_callback_data;
	DTKCopyMoveData *d = g_new0(DTKCopyMoveData, 1);
	d->destination = g_object_ref(destination);
	d->flags = flags;
	GTask *task = g_task_new(source, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_move_async);
	g_task_set_task_data(task, d, dtk_copy_move_data_free);
	g_task_run_in_thread(task, dtk_file_move_worker);
	g_object_unref(task);
}

gboolean g_file_move_finish(GFile *file, GAsyncResult *res, GError **error)
{
	if (!g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(res, error);
}

/* ------------------------------------------------------------------ */
/* Stream async operations                                             */
/* ------------------------------------------------------------------ */

typedef struct {
	void *buffer;
	gsize count;
	gsize bytes_done;
} DTKStreamBufferData;

static void dtk_stream_buffer_data_free(gpointer data)
{
	g_free(data);
}

static void dtk_input_read_worker(GTask *task, gpointer source_object, gpointer task_data,
				  GCancellable *cancellable)
{
	DTKStreamBufferData *d = task_data;
	GError *error = NULL;
	gssize n = g_input_stream_read(source_object, d->buffer, d->count, cancellable, &error);
	if (n < 0)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, n);
}

void g_input_stream_read_async(GInputStream *stream, void *buffer, gsize count,
			       int io_priority, GCancellable *cancellable,
			       GAsyncReadyCallback callback, gpointer user_data)
{
	DTKStreamBufferData *d = g_new0(DTKStreamBufferData, 1);
	d->buffer = buffer;
	d->count = count;
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_input_stream_read_async);
	g_task_set_task_data(task, d, dtk_stream_buffer_data_free);
	g_task_run_in_thread(task, dtk_input_read_worker);
	g_object_unref(task);
}

gssize g_input_stream_read_finish(GInputStream *stream, GAsyncResult *result, GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return -1;
	}
	return dtk_task_finish_int(result, error);
}

static void dtk_input_read_all_worker(GTask *task, gpointer source_object, gpointer task_data,
				      GCancellable *cancellable)
{
	DTKStreamBufferData *d = task_data;
	GError *error = NULL;
	gsize bytes_read = 0;
	if (!g_input_stream_read_all(source_object, d->buffer, d->count, &bytes_read,
				     cancellable, &error)) {
		d->bytes_done = bytes_read;
		g_task_return_error(task, error);
	} else {
		d->bytes_done = bytes_read;
		g_task_return_boolean(task, TRUE);
	}
}

void g_input_stream_read_all_async(GInputStream *stream, void *buffer, gsize count,
				   int io_priority, GCancellable *cancellable,
				   GAsyncReadyCallback callback, gpointer user_data)
{
	DTKStreamBufferData *d = g_new0(DTKStreamBufferData, 1);
	d->buffer = buffer;
	d->count = count;
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_input_stream_read_all_async);
	g_task_set_task_data(task, d, dtk_stream_buffer_data_free);
	g_task_run_in_thread(task, dtk_input_read_all_worker);
	g_object_unref(task);
}

gboolean g_input_stream_read_all_finish(GInputStream *stream, GAsyncResult *result,
					gsize *bytes_read, GError **error)
{
	if (bytes_read)
		*bytes_read = 0;
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	DTKStreamBufferData *d = g_task_get_task_data((GTask *)result);
	gboolean ok = g_task_propagate_boolean((GTask *)result, error);
	if (bytes_read && d)
		*bytes_read = d->bytes_done;
	return ok;
}

static void dtk_input_read_bytes_worker(GTask *task, gpointer source_object, gpointer task_data,
					GCancellable *cancellable)
{
	gsize count = GPOINTER_TO_SIZE(task_data);
	GError *error = NULL;
	GBytes *bytes = g_input_stream_read_bytes(source_object, count, cancellable, &error);
	if (!bytes)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, bytes, (GDestroyNotify)g_bytes_unref);
}

void g_input_stream_read_bytes_async(GInputStream *stream, gsize count, int io_priority,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_input_stream_read_bytes_async);
	g_task_set_task_data(task, GSIZE_TO_POINTER(count), NULL);
	g_task_run_in_thread(task, dtk_input_read_bytes_worker);
	g_object_unref(task);
}

GBytes *g_input_stream_read_bytes_finish(GInputStream *stream, GAsyncResult *result,
					 GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return NULL;
	}
	return dtk_task_finish_pointer(result, stream, error);
}

static void dtk_input_skip_worker(GTask *task, gpointer source_object, gpointer task_data,
				  GCancellable *cancellable)
{
	gsize count = GPOINTER_TO_SIZE(task_data);
	GError *error = NULL;
	gssize n = g_input_stream_skip(source_object, count, cancellable, &error);
	if (n < 0)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, n);
}

void g_input_stream_skip_async(GInputStream *stream, gsize count, int io_priority,
			       GCancellable *cancellable, GAsyncReadyCallback callback,
			       gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_input_stream_skip_async);
	g_task_set_task_data(task, GSIZE_TO_POINTER(count), NULL);
	g_task_run_in_thread(task, dtk_input_skip_worker);
	g_object_unref(task);
}

gssize g_input_stream_skip_finish(GInputStream *stream, GAsyncResult *result, GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return -1;
	}
	return dtk_task_finish_int(result, error);
}

static void dtk_input_close_worker(GTask *task, gpointer source_object, gpointer task_data,
				   GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	if (g_input_stream_close(source_object, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_input_stream_close_async(GInputStream *stream, int io_priority,
				GCancellable *cancellable, GAsyncReadyCallback callback,
				gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_input_stream_close_async);
	g_task_run_in_thread(task, dtk_input_close_worker);
	g_object_unref(task);
}

gboolean g_input_stream_close_finish(GInputStream *stream, GAsyncResult *result, GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(result, error);
}

static void dtk_output_write_worker(GTask *task, gpointer source_object, gpointer task_data,
				    GCancellable *cancellable)
{
	DTKStreamBufferData *d = task_data;
	GError *error = NULL;
	gssize n = g_output_stream_write(source_object, d->buffer, d->count, cancellable, &error);
	if (n < 0)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, n);
}

void g_output_stream_write_async(GOutputStream *stream, const void *buffer, gsize count,
				 int io_priority, GCancellable *cancellable,
				 GAsyncReadyCallback callback, gpointer user_data)
{
	DTKStreamBufferData *d = g_new0(DTKStreamBufferData, 1);
	d->buffer = (void *)buffer;
	d->count = count;
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_write_async);
	g_task_set_task_data(task, d, dtk_stream_buffer_data_free);
	g_task_run_in_thread(task, dtk_output_write_worker);
	g_object_unref(task);
}

gssize g_output_stream_write_finish(GOutputStream *stream, GAsyncResult *result, GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return -1;
	}
	return dtk_task_finish_int(result, error);
}

static void dtk_output_write_all_worker(GTask *task, gpointer source_object, gpointer task_data,
					GCancellable *cancellable)
{
	DTKStreamBufferData *d = task_data;
	GError *error = NULL;
	gsize written = 0;
	if (!g_output_stream_write_all(source_object, d->buffer, d->count, &written,
				       cancellable, &error)) {
		d->bytes_done = written;
		g_task_return_error(task, error);
	} else {
		d->bytes_done = written;
		g_task_return_boolean(task, TRUE);
	}
}

void g_output_stream_write_all_async(GOutputStream *stream, const void *buffer, gsize count,
				     int io_priority, GCancellable *cancellable,
				     GAsyncReadyCallback callback, gpointer user_data)
{
	DTKStreamBufferData *d = g_new0(DTKStreamBufferData, 1);
	d->buffer = (void *)buffer;
	d->count = count;
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_write_all_async);
	g_task_set_task_data(task, d, dtk_stream_buffer_data_free);
	g_task_run_in_thread(task, dtk_output_write_all_worker);
	g_object_unref(task);
}

gboolean g_output_stream_write_all_finish(GOutputStream *stream, GAsyncResult *result,
					  gsize *bytes_written, GError **error)
{
	if (bytes_written)
		*bytes_written = 0;
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	DTKStreamBufferData *d = g_task_get_task_data((GTask *)result);
	gboolean ok = g_task_propagate_boolean((GTask *)result, error);
	if (bytes_written && d)
		*bytes_written = d->bytes_done;
	return ok;
}

static void dtk_bytes_data_free(gpointer data)
{
	if (data)
		g_bytes_unref(data);
}

static void dtk_output_write_bytes_worker(GTask *task, gpointer source_object, gpointer task_data,
					  GCancellable *cancellable)
{
	GBytes *bytes = task_data;
	GError *error = NULL;
	gssize n = g_output_stream_write_bytes(source_object, bytes, cancellable, &error);
	if (n < 0)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, n);
}

void g_output_stream_write_bytes_async(GOutputStream *stream, GBytes *bytes, int io_priority,
				       GCancellable *cancellable, GAsyncReadyCallback callback,
				       gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_write_bytes_async);
	g_task_set_task_data(task, g_bytes_ref(bytes), dtk_bytes_data_free);
	g_task_run_in_thread(task, dtk_output_write_bytes_worker);
	g_object_unref(task);
}

gssize g_output_stream_write_bytes_finish(GOutputStream *stream, GAsyncResult *result,
					  GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return -1;
	}
	return dtk_task_finish_int(result, error);
}

static void dtk_output_flush_worker(GTask *task, gpointer source_object, gpointer task_data,
				    GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	if (g_output_stream_flush(source_object, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_output_stream_flush_async(GOutputStream *stream, int io_priority,
				 GCancellable *cancellable, GAsyncReadyCallback callback,
				 gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_flush_async);
	g_task_run_in_thread(task, dtk_output_flush_worker);
	g_object_unref(task);
}

gboolean g_output_stream_flush_finish(GOutputStream *stream, GAsyncResult *result,
				      GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(result, error);
}

static void dtk_output_close_worker(GTask *task, gpointer source_object, gpointer task_data,
				    GCancellable *cancellable)
{
	(void)task_data;
	GError *error = NULL;
	if (g_output_stream_close(source_object, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_output_stream_close_async(GOutputStream *stream, int io_priority,
				 GCancellable *cancellable, GAsyncReadyCallback callback,
				 gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_close_async);
	g_task_run_in_thread(task, dtk_output_close_worker);
	g_object_unref(task);
}

gboolean g_output_stream_close_finish(GOutputStream *stream, GAsyncResult *result,
				      GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	return dtk_task_finish_boolean(result, error);
}

/* ------------------------------------------------------------------ */
/* GMemoryInputStream                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	const guint8 *data;
	gsize len;
	GDestroyNotify destroy;
	GBytes *bytes_ref;
} DTKMemChunk;

typedef struct {
	GPtrArray *chunks;
	gsize total;
	gsize pos;
	gboolean closed;
} DTKMemInputStreamPriv;

G_DEFINE_TYPE(GMemoryInputStream, g_memory_input_stream, G_TYPE_INPUT_STREAM)

static void dtk_mem_chunk_free(gpointer data)
{
	DTKMemChunk *c = data;
	if (c->bytes_ref)
		g_bytes_unref(c->bytes_ref);
	else if (c->destroy)
		c->destroy((gpointer)c->data);
	g_free(c);
}

static void g_memory_input_stream_finalize(GObject *object)
{
	GMemoryInputStream *self = (GMemoryInputStream *)object;
	DTKMemInputStreamPriv *priv = self->priv;
	if (priv) {
		if (priv->chunks)
			g_ptr_array_unref(priv->chunks);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_memory_input_stream_parent_class)->finalize(object);
}

static gssize dtk_mem_input_read(GInputStream *stream, void *buffer, gsize count,
				 GCancellable *cancellable, GError **error)
{
	GMemoryInputStream *self = (GMemoryInputStream *)stream;
	DTKMemInputStreamPriv *priv = self->priv;
	if (priv->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	if (count == 0 || priv->pos >= priv->total)
		return 0;
	gsize remain = priv->total - priv->pos;
	if (count > remain)
		count = remain;
	gsize copied = 0;
	guint8 *out = buffer;
	gsize offset = 0;
	for (guint i = 0; i < priv->chunks->len && copied < count; i++) {
		DTKMemChunk *c = priv->chunks->pdata[i];
		if (priv->pos >= offset && c->len <= priv->pos - offset) {
			offset += c->len;
			continue;
		}
		gsize in_chunk = priv->pos > offset ? priv->pos - offset : 0;
		if (in_chunk >= c->len) {
			offset += c->len;
			continue;
		}
		gsize take = c->len - in_chunk;
		if (take > count - copied)
			take = count - copied;
		if (c->data)
			memcpy(out + copied, c->data + in_chunk, take);
		copied += take;
		priv->pos += take;
		offset += c->len;
	}
	return (gssize)copied;
}

static gssize dtk_mem_input_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
				 GError **error)
{
	GMemoryInputStream *self = (GMemoryInputStream *)stream;
	DTKMemInputStreamPriv *priv = self->priv;
	if (priv->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	gsize remain = priv->total - priv->pos;
	if (count > remain)
		count = remain;
	priv->pos += count;
	return (gssize)count;
}

static gboolean dtk_mem_input_close(GInputStream *stream, GCancellable *cancellable,
				    GError **error)
{
	(void)cancellable;
	(void)error;
	DTKMemInputStreamPriv *priv = ((GMemoryInputStream *)stream)->priv;
	priv->closed = TRUE;
	return TRUE;
}

static void g_memory_input_stream_class_init(GMemoryInputStreamClass *klass)
{
	GInputStreamClass *in_class = G_INPUT_STREAM_CLASS(klass);
	in_class->read_fn = dtk_mem_input_read;
	in_class->skip_fn = dtk_mem_input_skip;
	in_class->close_fn = dtk_mem_input_close;
	G_OBJECT_CLASS(klass)->finalize = g_memory_input_stream_finalize;
}

static void g_memory_input_stream_init(GMemoryInputStream *self)
{
	DTKMemInputStreamPriv *priv = g_new0(DTKMemInputStreamPriv, 1);
	priv->chunks = g_ptr_array_new_with_free_func(dtk_mem_chunk_free);
	self->priv = priv;
}

static void dtk_mem_input_add_internal(GMemoryInputStream *stream, const void *data, gssize len,
				       GDestroyNotify destroy, GBytes *bytes_ref)
{
	if (!stream || (!bytes_ref && (!data || len < 0)))
		return;
	DTKMemInputStreamPriv *priv = stream->priv;
	DTKMemChunk *c = g_new0(DTKMemChunk, 1);
	if (bytes_ref) {
		gsize blen = 0;
		c->data = g_bytes_get_data(bytes_ref, &blen);
		c->len = blen;
		c->bytes_ref = g_bytes_ref(bytes_ref);
	} else if (destroy) {
		c->data = data;
		c->len = (gsize)len;
		c->destroy = destroy;
	} else {
		c->data = g_memdup2(data, (gsize)len);
		c->len = (gsize)len;
		c->destroy = g_free;
	}
	if (c->len > G_MAXSIZE - priv->total) {
		g_warning("g_memory_input_stream: total data size overflow");
		if (c->bytes_ref)
			g_bytes_unref(c->bytes_ref);
		else if (c->destroy)
			c->destroy((gpointer)c->data);
		g_free(c);
		return;
	}
	priv->total += c->len;
	g_ptr_array_add(priv->chunks, c);
}

GInputStream *g_memory_input_stream_new(void)
{
	return g_object_new(G_TYPE_MEMORY_INPUT_STREAM, NULL);
}

GInputStream *g_memory_input_stream_new_from_data(const void *data, gssize len,
						  GDestroyNotify destroy)
{
	GInputStream *stream = g_memory_input_stream_new();
	if (data && len != 0) {
		if (len < 0)
			len = (gssize)strlen(data);
		dtk_mem_input_add_internal((GMemoryInputStream *)stream, data, len, destroy,
					   NULL);
	} else if (destroy && data) {
		/* Nothing stored; release caller data as documented when len == 0 */
		destroy((gpointer)data);
	}
	return stream;
}

GInputStream *g_memory_input_stream_new_from_bytes(GBytes *bytes)
{
	GInputStream *stream = g_memory_input_stream_new();
	if (bytes)
		g_memory_input_stream_add_bytes((GMemoryInputStream *)stream, bytes);
	return stream;
}

void g_memory_input_stream_add_data(GMemoryInputStream *stream, const void *data, gssize len,
				    GDestroyNotify destroy)
{
	if (!stream || !data)
		return;
	if (len < 0)
		len = (gssize)strlen(data);
	dtk_mem_input_add_internal(stream, data, len, destroy, NULL);
}

void g_memory_input_stream_add_bytes(GMemoryInputStream *stream, GBytes *bytes)
{
	if (!stream || !bytes)
		return;
	dtk_mem_input_add_internal(stream, NULL, 0, NULL, bytes);
}

/* ------------------------------------------------------------------ */
/* GMemoryOutputStream                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	guint8 *data;
	gsize size; /* capacity */
	gsize pos; /* data size */
	GReallocFunc realloc_func;
	GDestroyNotify destroy_func;
	gboolean resizable;
	gboolean closed;
} DTKMemOutputStreamPriv;

G_DEFINE_TYPE(GMemoryOutputStream, g_memory_output_stream, G_TYPE_OUTPUT_STREAM)

static void g_memory_output_stream_finalize(GObject *object)
{
	GMemoryOutputStream *self = (GMemoryOutputStream *)object;
	DTKMemOutputStreamPriv *priv = self->priv;
	if (priv) {
		if (priv->data && priv->destroy_func)
			priv->destroy_func(priv->data);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_memory_output_stream_parent_class)->finalize(object);
}

static gssize dtk_mem_output_write(GOutputStream *stream, const void *buffer, gsize count,
				   GCancellable *cancellable, GError **error)
{
	GMemoryOutputStream *self = (GMemoryOutputStream *)stream;
	DTKMemOutputStreamPriv *priv = self->priv;
	if (priv->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	if (count == 0)
		return 0;
	if (!buffer || (!priv->data && priv->size > 0)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid buffer");
		return -1;
	}
	if (count > G_MAXSIZE - priv->pos) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
				    "Memory output stream size overflow");
		return -1;
	}
	gsize need = priv->pos + count;
	if (need > priv->size) {
		if (!priv->resizable) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
					    "Tried to write more than allocated size");
			return -1;
		}
		gsize new_size = priv->size ? priv->size : 64;
		while (new_size < need) {
			if (new_size > G_MAXSIZE / 2) {
				new_size = need;
				break;
			}
			new_size *= 2;
		}
		if (new_size < need)
			new_size = need;
		GReallocFunc realloc_func = priv->realloc_func ? priv->realloc_func : g_realloc;
		guint8 *new_data = realloc_func(priv->data, new_size);
		if (!new_data) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE,
					    "Out of memory growing memory output stream");
			return -1;
		}
		priv->data = new_data;
		priv->size = new_size;
	}
	if (priv->data)
		memcpy(priv->data + priv->pos, buffer, count);
	priv->pos += count;
	return (gssize)count;
}

static gboolean dtk_mem_output_flush(GOutputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	(void)stream;
	return TRUE;
}

static gboolean dtk_mem_output_close(GOutputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	(void)cancellable;
	(void)error;
	DTKMemOutputStreamPriv *priv = ((GMemoryOutputStream *)stream)->priv;
	priv->closed = TRUE;
	return TRUE;
}

static void g_memory_output_stream_class_init(GMemoryOutputStreamClass *klass)
{
	GOutputStreamClass *out_class = G_OUTPUT_STREAM_CLASS(klass);
	out_class->write_fn = dtk_mem_output_write;
	out_class->flush_fn = dtk_mem_output_flush;
	out_class->close_fn = dtk_mem_output_close;
	G_OBJECT_CLASS(klass)->finalize = g_memory_output_stream_finalize;
}

static void g_memory_output_stream_init(GMemoryOutputStream *self)
{
	self->priv = g_new0(DTKMemOutputStreamPriv, 1);
}

GOutputStream *g_memory_output_stream_new(gpointer data, gsize size,
					  GReallocFunc realloc_function,
					  GDestroyNotify destroy_function)
{
	if (!data && size > 0) {
		g_warning("g_memory_output_stream_new: NULL data with non-zero size");
		size = 0;
	}
	GOutputStream *stream = g_object_new(G_TYPE_MEMORY_OUTPUT_STREAM, NULL);
	DTKMemOutputStreamPriv *priv = ((GMemoryOutputStream *)stream)->priv;
	priv->data = data;
	priv->size = size;
	priv->pos = 0;
	priv->realloc_func = realloc_function;
	priv->destroy_func = destroy_function;
	priv->resizable = realloc_function != NULL;
	return stream;
}

GOutputStream *g_memory_output_stream_new_resizable(void)
{
	GOutputStream *stream = g_object_new(G_TYPE_MEMORY_OUTPUT_STREAM, NULL);
	DTKMemOutputStreamPriv *priv = ((GMemoryOutputStream *)stream)->priv;
	priv->realloc_func = g_realloc;
	priv->destroy_func = g_free;
	priv->resizable = TRUE;
	priv->size = 0;
	priv->pos = 0;
	priv->data = NULL;
	return stream;
}

gpointer g_memory_output_stream_get_data(GMemoryOutputStream *ostream)
{
	return ostream && ostream->priv ? ((DTKMemOutputStreamPriv *)ostream->priv)->data : NULL;
}

gsize g_memory_output_stream_get_size(GMemoryOutputStream *ostream)
{
	return ostream && ostream->priv ? ((DTKMemOutputStreamPriv *)ostream->priv)->size : 0;
}

gsize g_memory_output_stream_get_data_size(GMemoryOutputStream *ostream)
{
	return ostream && ostream->priv ? ((DTKMemOutputStreamPriv *)ostream->priv)->pos : 0;
}

gpointer g_memory_output_stream_steal_data(GMemoryOutputStream *ostream)
{
	if (!ostream || !ostream->priv)
		return NULL;
	DTKMemOutputStreamPriv *priv = ostream->priv;
	gpointer data = priv->data;
	priv->data = NULL;
	priv->size = 0;
	priv->pos = 0;
	priv->destroy_func = NULL;
	return data;
}

GBytes *g_memory_output_stream_steal_as_bytes(GMemoryOutputStream *ostream)
{
	if (!ostream || !ostream->priv)
		return NULL;
	DTKMemOutputStreamPriv *priv = ostream->priv;
	gsize size = priv->pos;
	guint8 *data = priv->data;
	if (priv->resizable && data && priv->destroy_func == g_free) {
		gpointer stolen = g_memory_output_stream_steal_data(ostream);
		return g_bytes_new_take(stolen, size);
	}
	/* Copy data for fixed/external buffers or custom allocators. */
	GBytes *bytes = g_bytes_new(data, size);
	if (priv->data && priv->destroy_func)
		priv->destroy_func(priv->data);
	priv->data = NULL;
	priv->size = 0;
	priv->pos = 0;
	priv->destroy_func = NULL;
	return bytes;
}


gboolean dtk_memory_input_stream_is_closed(GInputStream *stream)
{
	if (!stream || !G_IS_MEMORY_INPUT_STREAM(stream))
		return FALSE;
	DTKMemInputStreamPriv *priv = ((GMemoryInputStream *)stream)->priv;
	return priv ? priv->closed : FALSE;
}

gboolean dtk_memory_output_stream_is_closed(GOutputStream *stream)
{
	if (!stream || !G_IS_MEMORY_OUTPUT_STREAM(stream))
		return FALSE;
	DTKMemOutputStreamPriv *priv = ((GMemoryOutputStream *)stream)->priv;
	return priv ? priv->closed : FALSE;
}
