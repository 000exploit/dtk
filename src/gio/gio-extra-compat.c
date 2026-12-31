/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Additional generic GIO APIs used by upstream GNOME libraries (libdex):
 * async convenience wrappers, minimal GAppInfo/GMount/GNetworkMonitor/
 * GPermission/GFileIOStream/GBufferedInputStream/GDtlsConnection types.
 * Operations that require external infrastructure (portals, GIO modules,
 * DTLS) report G_IO_ERROR_NOT_SUPPORTED rather than silently succeeding.
 */
#include "gio-private.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static gpointer dtk_compat_finish_pointer(GObject *source, GAsyncResult *result, GError **error)
{
	if (!result || !g_task_is_valid(result, source)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	return g_task_propagate_pointer(G_TASK(result), error);
}

static gboolean dtk_compat_finish_boolean(GObject *source, GAsyncResult *result, GError **error)
{
	if (!result || !g_task_is_valid(result, source)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	return g_task_propagate_boolean(G_TASK(result), error);
}

static void dtk_compat_set_unsupported(GError **error, const char *what)
{
	if (error && !*error)
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			    "%s is not supported in DTK", what);
}

/* ------------------------------------------------------------------ */
/* GSrvTarget                                                           */
/* ------------------------------------------------------------------ */

GSrvTarget *g_srv_target_copy(GSrvTarget *target)
{
	if (!target)
		return NULL;
	GSrvTarget *copy = g_new0(GSrvTarget, 1);
	copy->hostname = g_strdup(target->hostname);
	copy->port = target->port;
	copy->priority = target->priority;
	copy->weight = target->weight;
	return copy;
}

void g_srv_target_free(GSrvTarget *target)
{
	if (!target)
		return;
	g_free(target->hostname);
	g_free(target);
}

/* ------------------------------------------------------------------ */
/* GFile async helpers                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *path;
} DTKTmpDirData;

static void dtk_tmp_dir_data_free(gpointer data)
{
	DTKTmpDirData *d = data;
	g_free(d->path);
	g_free(d);
}

static void dtk_new_tmp_dir_worker(GTask *task, gpointer source, gpointer data,
				   GCancellable *cancellable)
{
	(void)source;
	DTKTmpDirData *d = data;
	if (g_cancellable_set_error_if_cancelled(cancellable, NULL)) {
		GError *err = NULL;
		g_cancellable_set_error_if_cancelled(cancellable, &err);
		g_task_return_error(task, err);
		return;
	}
	gchar *pattern = d->path ? g_strdup(d->path) :
		g_build_filename(g_get_tmp_dir(), "dtk-tmp-XXXXXX", NULL);
	gchar *dir = mkdtemp(pattern);
	if (!dir) {
		gchar *msg = g_strdup_printf("Failed to create temporary directory: %s",
					     g_strerror(errno));
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "%s", msg);
		g_free(msg);
		g_free(pattern);
		return;
	}
	GFile *file = g_file_new_for_path(dir);
	g_free(pattern);
	g_task_return_pointer(task, file, g_object_unref);
}

void g_file_new_tmp_dir_async(const char *tmpl, int io_priority, GCancellable *cancellable,
			      GAsyncReadyCallback callback, gpointer user_data)
{
	DTKTmpDirData *d = g_new0(DTKTmpDirData, 1);
	d->path = g_strdup(tmpl);
	GTask *task = g_task_new(NULL, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_new_tmp_dir_async);
	g_task_set_task_data(task, d, dtk_tmp_dir_data_free);
	g_task_run_in_thread(task, dtk_new_tmp_dir_worker);
	g_object_unref(task);
}

GFile *g_file_new_tmp_dir_finish(GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_pointer(NULL, result, error);
}

void g_file_query_filesystem_info_async(GFile *file, const char *attributes, int io_priority,
					GCancellable *cancellable, GAsyncReadyCallback callback,
					gpointer user_data)
{
	(void)attributes;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_query_filesystem_info_async);
	GError *error = NULL;
	GFileInfo *info = g_file_query_filesystem_info(file, attributes, cancellable, &error);
	if (info)
		g_task_return_pointer(task, info, g_object_unref);
	else
		g_task_return_error(task, error);
	g_object_unref(task);
}

GFileInfo *g_file_query_filesystem_info(GFile *file, const char *attributes,
					GCancellable *cancellable, GError **error)
{
	(void)attributes;
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid file");
		return NULL;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	/* DTK has a single local filesystem; return an empty info object. */
	return g_file_info_new();
}

GFileInfo *g_file_query_filesystem_info_finish(GFile *file, GAsyncResult *res, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), res, error);
}

/* GMount minimal object */
G_DEFINE_TYPE(GMount, g_mount, G_TYPE_OBJECT)
static void g_mount_class_init(GMountClass *klass) { (void)klass; }
static void g_mount_init(GMount *self) { (void)self; }

GMount *g_file_find_enclosing_mount(GFile *file, GCancellable *cancellable, GError **error)
{
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid file");
		return NULL;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return NULL;
	return g_object_new(G_TYPE_MOUNT, NULL);
}

static void dtk_enclosing_mount_worker(GTask *task, gpointer source, gpointer data,
				       GCancellable *cancellable)
{
	(void)data;
	GError *error = NULL;
	GMount *mount = g_file_find_enclosing_mount(G_FILE(source), cancellable, &error);
	if (mount)
		g_task_return_pointer(task, mount, g_object_unref);
	else
		g_task_return_error(task, error);
}

void g_file_find_enclosing_mount_async(GFile *file, int io_priority, GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_find_enclosing_mount_async);
	g_task_run_in_thread(task, dtk_enclosing_mount_worker);
	g_object_unref(task);
}

GMount *g_file_find_enclosing_mount_finish(GFile *file, GAsyncResult *res, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), res, error);
}

GFile *g_file_set_display_name(GFile *file, const char *display_name, GCancellable *cancellable,
			       GError **error)
{
	if (!file || !display_name) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid arguments");
		return NULL;
	}
	GFile *parent = g_file_get_parent(file);
	GFile *dest = g_file_get_child(parent ? parent : file, display_name);
	if (parent)
		g_object_unref(parent);
	GError *local = NULL;
	if (!g_file_move(file, dest, G_FILE_COPY_NONE, cancellable, NULL, NULL, &local)) {
		g_object_unref(dest);
		if (error && !*error)
			*error = local;
		else
			g_clear_error(&local);
		return NULL;
	}
	return dest;
}

static void dtk_set_display_name_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	const char *name = data;
	GError *error = NULL;
	GFile *result = g_file_set_display_name(G_FILE(source), name, cancellable, &error);
	if (result)
		g_task_return_pointer(task, result, g_object_unref);
	else
		g_task_return_error(task, error);
}

void g_file_set_display_name_async(GFile *file, const char *display_name, int io_priority,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_set_display_name_async);
	g_task_set_task_data(task, g_strdup(display_name), g_free);
	g_task_run_in_thread(task, dtk_set_display_name_worker);
	g_object_unref(task);
}

GFile *g_file_set_display_name_finish(GFile *file, GAsyncResult *res, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), res, error);
}

gboolean g_file_trash(GFile *file, GCancellable *cancellable, GError **error)
{
	(void)file;
	(void)cancellable;
	dtk_compat_set_unsupported(error, "GFile trash");
	return FALSE;
}

static void dtk_trash_worker(GTask *task, gpointer source, gpointer data,
			     GCancellable *cancellable)
{
	(void)data;
	if (g_file_trash(G_FILE(source), cancellable, NULL))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					"GFile trash is not supported in DTK");
}

void g_file_trash_async(GFile *file, int io_priority, GCancellable *cancellable,
			GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_trash_async);
	g_task_run_in_thread(task, dtk_trash_worker);
	g_object_unref(task);
}

gboolean g_file_trash_finish(GFile *file, GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(file), result, error);
}

gboolean g_file_make_symbolic_link(GFile *file, const char *symlink_value,
				   GCancellable *cancellable, GError **error)
{
	if (!file || !file->path || !symlink_value) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid arguments");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (symlink(symlink_value, file->path) != 0) {
		dtk_io_set_error(error, errno, "Error creating symbolic link \"%s\"",
				 file->path);
		return FALSE;
	}
	return TRUE;
}

static void dtk_symlink_worker(GTask *task, gpointer source, gpointer data,
			       GCancellable *cancellable)
{
	const char *value = data;
	GError *error = NULL;
	if (g_file_make_symbolic_link(G_FILE(source), value, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_file_make_symbolic_link_async(GFile *file, const char *symlink_value, int io_priority,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_make_symbolic_link_async);
	g_task_set_task_data(task, g_strdup(symlink_value), g_free);
	g_task_run_in_thread(task, dtk_symlink_worker);
	g_object_unref(task);
}

gboolean g_file_make_symbolic_link_finish(GFile *file, GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(file), result, error);
}

gboolean g_file_set_attributes(GFile *file, GFileInfo *info, GFileQueryInfoFlags flags,
			       GCancellable *cancellable, GError **error)
{
	(void)flags;
	if (!file || !file->path || !info) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid arguments");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (g_file_info_has_attribute(info, "unix::mode")) {
		mode_t mode = (mode_t)g_file_info_get_attribute_uint32(info, "unix::mode");
		if (chmod(file->path, mode) != 0) {
			dtk_io_set_error(error, errno, "Error setting attributes on \"%s\"",
					 file->path);
			return FALSE;
		}
		return TRUE;
	}
	dtk_compat_set_unsupported(error, "Setting these GFile attributes");
	return FALSE;
}

typedef struct {
	GFileInfo *info;
	GFileQueryInfoFlags flags;
} DTKSetAttrData;

static void dtk_set_attr_data_free(gpointer data)
{
	DTKSetAttrData *d = data;
	if (d->info)
		g_object_unref(d->info);
	g_free(d);
}

static void dtk_set_attributes_worker(GTask *task, gpointer source, gpointer data,
				      GCancellable *cancellable)
{
	DTKSetAttrData *d = data;
	GError *error = NULL;
	if (!g_file_set_attributes(G_FILE(source), d->info, d->flags, cancellable, &error)) {
		g_task_return_error(task, error);
		return;
	}
	g_task_return_pointer(task, g_object_ref(d->info), g_object_unref);
}

void g_file_set_attributes_async(GFile *file, GFileInfo *info, GFileQueryInfoFlags flags,
				 int io_priority, GCancellable *cancellable,
				 GAsyncReadyCallback callback, gpointer user_data)
{
	DTKSetAttrData *d = g_new0(DTKSetAttrData, 1);
	d->info = g_object_ref(info);
	d->flags = flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_set_attributes_async);
	g_task_set_task_data(task, d, dtk_set_attr_data_free);
	g_task_run_in_thread(task, dtk_set_attributes_worker);
	g_object_unref(task);
}

gboolean g_file_set_attributes_finish(GFile *file, GAsyncResult *result, GFileInfo **info,
				      GError **error)
{
	if (info)
		*info = NULL;
	if (!result || !g_task_is_valid(result, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	GFileInfo *out = g_task_propagate_pointer(G_TASK(result), error);
	if (!out)
		return FALSE;
	if (info)
		*info = out;
	else
		g_object_unref(out);
	return TRUE;
}

typedef struct {
	char *contents;
	gsize length;
	char *etag;
} DTKBytesResult;

static void dtk_bytes_result_free(gpointer data)
{
	DTKBytesResult *r = data;
	g_free(r->contents);
	g_free(r->etag);
	g_free(r);
}

static void dtk_load_bytes_worker(GTask *task, gpointer source, gpointer data,
				  GCancellable *cancellable)
{
	(void)data;
	DTKBytesResult *r = g_new0(DTKBytesResult, 1);
	GError *error = NULL;
	if (!g_file_load_contents(G_FILE(source), cancellable, &r->contents, &r->length,
				  &r->etag, &error)) {
		dtk_bytes_result_free(r);
		g_task_return_error(task, error);
		return;
	}
	g_task_return_pointer(task, r, dtk_bytes_result_free);
}

void g_file_load_bytes_async(GFile *file, GCancellable *cancellable,
			     GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_file_load_bytes_async);
	g_task_run_in_thread(task, dtk_load_bytes_worker);
	g_object_unref(task);
}

GBytes *g_file_load_bytes_finish(GFile *file, GAsyncResult *res, gchar **etag_out,
				 GError **error)
{
	if (etag_out)
		*etag_out = NULL;
	if (!res || !g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	DTKBytesResult *r = g_task_propagate_pointer(G_TASK(res), error);
	if (!r)
		return NULL;
	GBytes *bytes = g_bytes_new_take(r->contents, r->length);
	r->contents = NULL;
	if (etag_out)
		*etag_out = g_strdup(r->etag);
	dtk_bytes_result_free(r);
	return bytes;
}

typedef struct {
	GFileReadMoreCallback callback;
	gpointer callback_data;
	GDestroyNotify callback_data_destroy;
	char *contents;
	gsize length;
	char *etag;
} DTKPartialData;

static void dtk_partial_data_free(gpointer data)
{
	DTKPartialData *d = data;
	g_free(d->contents);
	g_free(d->etag);
	if (d->callback_data_destroy)
		d->callback_data_destroy(d->callback_data);
	g_free(d);
}

static void dtk_load_partial_worker(GTask *task, gpointer source, gpointer data,
				    GCancellable *cancellable)
{
	DTKPartialData *d = data;
	GError *error = NULL;
	if (!g_file_load_contents(G_FILE(source), cancellable, &d->contents, &d->length,
				  &d->etag, &error)) {
		g_task_return_error(task, error);
		return;
	}
	if (d->callback)
		d->callback(d->contents, (goffset)d->length, d->callback_data);
	g_task_return_boolean(task, TRUE);
}

void g_file_load_partial_contents_async(GFile *file, GCancellable *cancellable,
					GFileReadMoreCallback read_more_callback,
					GAsyncReadyCallback callback, gpointer user_data)
{
	DTKPartialData *d = g_new0(DTKPartialData, 1);
	d->callback = read_more_callback;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_file_load_partial_contents_async);
	g_task_set_task_data(task, d, dtk_partial_data_free);
	g_task_run_in_thread(task, dtk_load_partial_worker);
	g_object_unref(task);
}

gboolean g_file_load_partial_contents_finish(GFile *file, GAsyncResult *res, char **contents,
					     gsize *length, char **etag_out, GError **error)
{
	if (contents)
		*contents = NULL;
	if (length)
		*length = 0;
	if (etag_out)
		*etag_out = NULL;
	if (!res || !g_task_is_valid(res, file)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	if (!g_task_propagate_boolean(G_TASK(res), error))
		return FALSE;
	DTKPartialData *d = g_task_get_task_data(G_TASK(res));
	if (!d)
		return FALSE;
	if (contents) {
		*contents = d->contents;
		d->contents = NULL;
	}
	if (length)
		*length = d->length;
	if (etag_out) {
		*etag_out = d->etag;
		d->etag = NULL;
	}
	return TRUE;
}

/* GFileIOStream: declared for source compatibility, unsupported. */
G_DEFINE_TYPE(GFileIOStream, g_file_io_stream, G_TYPE_IO_STREAM)
static void g_file_io_stream_class_init(GFileIOStreamClass *klass) { (void)klass; }
static void g_file_io_stream_init(GFileIOStream *self) { (void)self; }

GFileIOStream *g_file_open_readwrite(GFile *file, GCancellable *cancellable, GError **error)
{
	(void)file; (void)cancellable;
	dtk_compat_set_unsupported(error, "GFileIOStream");
	return NULL;
}

GFileIOStream *g_file_create_readwrite(GFile *file, GFileCreateFlags flags,
				       GCancellable *cancellable, GError **error)
{
	(void)file; (void)flags; (void)cancellable;
	dtk_compat_set_unsupported(error, "GFileIOStream");
	return NULL;
}

GFileIOStream *g_file_replace_readwrite(GFile *file, const char *etag, gboolean make_backup,
					GFileCreateFlags flags, GCancellable *cancellable,
					GError **error)
{
	(void)file; (void)etag; (void)make_backup; (void)flags; (void)cancellable;
	dtk_compat_set_unsupported(error, "GFileIOStream");
	return NULL;
}

static void dtk_file_iostream_open_worker(GTask *task, gpointer source, gpointer data,
					  GCancellable *cancellable)
{
	(void)source; (void)data; (void)cancellable;
	GError *error = NULL;
	dtk_compat_set_unsupported(&error, "GFileIOStream");
	g_task_return_error(task, error);
}

void g_file_open_readwrite_async(GFile *file, int io_priority, GCancellable *cancellable,
				 GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_open_readwrite_async);
	g_task_run_in_thread(task, dtk_file_iostream_open_worker);
	g_object_unref(task);
}

GFileIOStream *g_file_open_readwrite_finish(GFile *file, GAsyncResult *res, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), res, error);
}

void g_file_create_readwrite_async(GFile *file, GFileCreateFlags flags, int io_priority,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	(void)flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_create_readwrite_async);
	g_task_run_in_thread(task, dtk_file_iostream_open_worker);
	g_object_unref(task);
}

GFileIOStream *g_file_create_readwrite_finish(GFile *file, GAsyncResult *res, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), res, error);
}

void g_file_replace_readwrite_async(GFile *file, const char *etag, gboolean make_backup,
				    GFileCreateFlags flags, int io_priority,
				    GCancellable *cancellable, GAsyncReadyCallback callback,
				    gpointer user_data)
{
	(void)etag; (void)make_backup; (void)flags;
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_replace_readwrite_async);
	g_task_run_in_thread(task, dtk_file_iostream_open_worker);
	g_object_unref(task);
}

GFileIOStream *g_file_replace_readwrite_finish(GFile *file, GAsyncResult *res, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), res, error);
}

static void dtk_query_info_unsupported_worker(GTask *task, gpointer source, gpointer data,
					      GCancellable *cancellable)
{
	(void)source; (void)data; (void)cancellable;
	GError *error = NULL;
	dtk_compat_set_unsupported(&error, "GFile stream query info");
	g_task_return_error(task, error);
}

#define DTK_STREAM_QUERY_INFO_IMPL(prefix, type) \
GFileInfo *prefix##_query_info(type *stream, const char *attributes, GCancellable *cancellable, \
			       GError **error) \
{ \
	(void)stream; (void)attributes; (void)cancellable; \
	dtk_compat_set_unsupported(error, "GFile stream query info"); \
	return NULL; \
} \
void prefix##_query_info_async(type *stream, const char *attributes, int io_priority, \
			       GCancellable *cancellable, GAsyncReadyCallback callback, \
			       gpointer user_data) \
{ \
	(void)attributes; \
	GTask *task = g_task_new(G_OBJECT(stream), cancellable, callback, user_data); \
	g_task_set_priority(task, io_priority); \
	g_task_set_source_tag(task, (gpointer)prefix##_query_info_async); \
	g_task_run_in_thread(task, dtk_query_info_unsupported_worker); \
	g_object_unref(task); \
} \
GFileInfo *prefix##_query_info_finish(type *stream, GAsyncResult *result, GError **error) \
{ \
	return dtk_compat_finish_pointer(G_OBJECT(stream), result, error); \
}

DTK_STREAM_QUERY_INFO_IMPL(g_file_io_stream, GFileIOStream)
DTK_STREAM_QUERY_INFO_IMPL(g_file_input_stream, GFileInputStream)
DTK_STREAM_QUERY_INFO_IMPL(g_file_output_stream, GFileOutputStream)

/* GFileEnumerator async */
typedef struct {
	int num_files;
} DTKNextFilesData;

static void dtk_enumerator_next_files_worker(GTask *task, gpointer source, gpointer data,
					     GCancellable *cancellable)
{
	DTKNextFilesData *d = data;
	GList *list = NULL;
	for (int i = 0; i < d->num_files; i++) {
		GError *error = NULL;
		GFileInfo *info = g_file_enumerator_next_file(G_FILE_ENUMERATOR(source),
							     cancellable, &error);
		if (!info) {
			if (error) {
				if (list) {
					g_clear_error(&error);
					break;
				}
				g_task_return_error(task, error);
				return;
			}
			break;
		}
		list = g_list_prepend(list, info);
	}
	g_task_return_pointer(task, g_list_reverse(list), NULL);
}

void g_file_enumerator_next_files_async(GFileEnumerator *enumerator, int num_files,
					int io_priority, GCancellable *cancellable,
					GAsyncReadyCallback callback, gpointer user_data)
{
	DTKNextFilesData *d = g_new0(DTKNextFilesData, 1);
	d->num_files = num_files;
	GTask *task = g_task_new(enumerator, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_enumerator_next_files_async);
	g_task_set_task_data(task, d, g_free);
	g_task_run_in_thread(task, dtk_enumerator_next_files_worker);
	g_object_unref(task);
}

GList *g_file_enumerator_next_files_finish(GFileEnumerator *enumerator, GAsyncResult *result,
					   GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(enumerator), result, error);
}

static void dtk_enumerator_close_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	(void)data;
	GError *error = NULL;
	if (g_file_enumerator_close(G_FILE_ENUMERATOR(source), cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_file_enumerator_close_async(GFileEnumerator *enumerator, int io_priority,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	GTask *task = g_task_new(enumerator, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_enumerator_close_async);
	g_task_run_in_thread(task, dtk_enumerator_close_worker);
	g_object_unref(task);
}

gboolean g_file_enumerator_close_finish(GFileEnumerator *enumerator, GAsyncResult *result,
					GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(enumerator), result, error);
}

/* ------------------------------------------------------------------ */
/* GAppInfo minimal stubs                                               */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GAppInfo, g_app_info, G_TYPE_OBJECT)
static void g_app_info_class_init(GAppInfoClass *klass) { (void)klass; }
static void g_app_info_init(GAppInfo *self) { (void)self; }

static void dtk_unsupported_async_worker(GTask *task, gpointer source, gpointer data,
					 GCancellable *cancellable)
{
	(void)source; (void)data; (void)cancellable;
	g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				"GAppInfo operations are not supported in DTK");
}

static void dtk_unsupported_async_start(GObject *source, gpointer source_tag,
					GCancellable *cancellable,
					GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(source, cancellable, callback, user_data);
	g_task_set_source_tag(task, source_tag);
	g_task_run_in_thread(task, dtk_unsupported_async_worker);
	g_object_unref(task);
}

void g_app_info_launch_uris_async(GAppInfo *appinfo, GList *uris, GAppLaunchContext *context,
				  GCancellable *cancellable, GAsyncReadyCallback callback,
				  gpointer user_data)
{
	(void)uris; (void)context;
	dtk_unsupported_async_start(G_OBJECT(appinfo), (gpointer)g_app_info_launch_uris_async,
				    cancellable, callback, user_data);
}

gboolean g_app_info_launch_uris_finish(GAppInfo *appinfo, GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(appinfo), result, error);
}

void g_app_info_get_default_for_type_async(const char *content_type, gboolean must_support_uris,
					   GCancellable *cancellable,
					   GAsyncReadyCallback callback, gpointer user_data)
{
	(void)content_type; (void)must_support_uris;
	dtk_unsupported_async_start(NULL, (gpointer)g_app_info_get_default_for_type_async,
				    cancellable, callback, user_data);
}

GAppInfo *g_app_info_get_default_for_type_finish(GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_pointer(NULL, result, error);
}

void g_app_info_get_default_for_uri_scheme_async(const char *uri_scheme,
						 GCancellable *cancellable,
						 GAsyncReadyCallback callback,
						 gpointer user_data)
{
	(void)uri_scheme;
	dtk_unsupported_async_start(NULL, (gpointer)g_app_info_get_default_for_uri_scheme_async,
				    cancellable, callback, user_data);
}

GAppInfo *g_app_info_get_default_for_uri_scheme_finish(GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_pointer(NULL, result, error);
}

void g_app_info_launch_default_for_uri_async(const char *uri, GAppLaunchContext *context,
					     GCancellable *cancellable,
					     GAsyncReadyCallback callback, gpointer user_data)
{
	(void)uri; (void)context;
	dtk_unsupported_async_start(NULL, (gpointer)g_app_info_launch_default_for_uri_async,
				    cancellable, callback, user_data);
}

gboolean g_app_info_launch_default_for_uri_finish(GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_boolean(NULL, result, error);
}

GAppInfo *g_file_query_default_handler(GFile *file, GCancellable *cancellable, GError **error)
{
	(void)file; (void)cancellable;
	dtk_compat_set_unsupported(error, "GFile default handler lookup");
	return NULL;
}

void g_file_query_default_handler_async(GFile *file, int io_priority, GCancellable *cancellable,
					GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(file, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_file_query_default_handler_async);
	g_task_run_in_thread(task, dtk_unsupported_async_worker);
	g_object_unref(task);
}

GAppInfo *g_file_query_default_handler_finish(GFile *file, GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(file), result, error);
}

/* ------------------------------------------------------------------ */
/* GOutputStream writev_all                                             */
/* ------------------------------------------------------------------ */

gboolean g_output_stream_writev_all(GOutputStream *stream, GOutputVector *vectors,
				    gsize n_vectors, gsize *bytes_written,
				    GCancellable *cancellable, GError **error)
{
	if (bytes_written)
		*bytes_written = 0;
	if (!stream || (!vectors && n_vectors > 0)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid arguments");
		return FALSE;
	}
	gsize total = 0;
	for (gsize i = 0; i < n_vectors; i++) {
		const guint8 *data = vectors[i].buffer;
		gsize len = vectors[i].size;
		gsize off = 0;
		while (off < len) {
			gssize n = g_output_stream_write(stream, data + off, len - off,
							 cancellable, error);
			if (n < 0)
				return FALSE;
			if (n == 0) {
				if (error && !*error)
					g_set_error_literal(error, G_IO_ERROR,
							    G_IO_ERROR_FAILED,
							    "Write returned zero bytes");
				return FALSE;
			}
			off += (gsize)n;
			total += (gsize)n;
		}
	}
	if (bytes_written)
		*bytes_written = total;
	return TRUE;
}

typedef struct {
	GOutputVector *vectors;
	gsize n_vectors;
	gsize bytes_written;
} DTKWritevData;

static void dtk_writev_data_free(gpointer data)
{
	DTKWritevData *d = data;
	g_free(d->vectors);
	g_free(d);
}

static void dtk_writev_worker(GTask *task, gpointer source, gpointer data,
			      GCancellable *cancellable)
{
	DTKWritevData *d = data;
	GError *error = NULL;
	if (g_output_stream_writev_all(G_OUTPUT_STREAM(source), d->vectors, d->n_vectors,
				       &d->bytes_written, cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_output_stream_writev_all_async(GOutputStream *stream, GOutputVector *vectors,
				      gsize n_vectors, int io_priority,
				      GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data)
{
	DTKWritevData *d = g_new0(DTKWritevData, 1);
	d->n_vectors = n_vectors;
	if (n_vectors > 0 && vectors)
		d->vectors = g_memdup2(vectors, sizeof(GOutputVector) * n_vectors);
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_writev_all_async);
	g_task_set_task_data(task, d, dtk_writev_data_free);
	g_task_run_in_thread(task, dtk_writev_worker);
	g_object_unref(task);
}

gboolean g_output_stream_writev_all_finish(GOutputStream *stream, GAsyncResult *result,
					   gsize *bytes_written, GError **error)
{
	if (bytes_written)
		*bytes_written = 0;
	if (!result || !g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	DTKWritevData *d = g_task_get_task_data(G_TASK(result));
	gboolean ok = g_task_propagate_boolean(G_TASK(result), error);
	if (ok && bytes_written && d)
		*bytes_written = d->bytes_written;
	return ok;
}

/* ------------------------------------------------------------------ */
/* GDataInputStream read_upto async (sync lives in gio-datastream.c)    */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *stop_chars;
	gssize stop_chars_len;
} DTKReadUptoData;

static void dtk_read_upto_data_free(gpointer data)
{
	DTKReadUptoData *d = data;
	g_free(d->stop_chars);
	g_free(d);
}

static void dtk_read_upto_worker(GTask *task, gpointer source, gpointer data,
				 GCancellable *cancellable)
{
	DTKReadUptoData *d = data;
	GError *error = NULL;
	gsize length = 0;
	char *res = g_data_input_stream_read_upto(G_DATA_INPUT_STREAM(source),
						  d->stop_chars, d->stop_chars_len,
						  &length, cancellable, &error);
	if (res) {
		g_task_return_pointer(task, res, g_free);
	} else if (error) {
		g_task_return_error(task, error);
	} else {
		g_task_return_pointer(task, NULL, NULL);
	}
}

void g_data_input_stream_read_upto_async(GDataInputStream *stream, const gchar *stop_chars,
					 gssize stop_chars_len, gint io_priority,
					 GCancellable *cancellable,
					 GAsyncReadyCallback callback, gpointer user_data)
{
	DTKReadUptoData *d = g_new0(DTKReadUptoData, 1);
	d->stop_chars = g_strdup(stop_chars);
	d->stop_chars_len = stop_chars_len;
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_data_input_stream_read_upto_async);
	g_task_set_task_data(task, d, dtk_read_upto_data_free);
	g_task_run_in_thread(task, dtk_read_upto_worker);
	g_object_unref(task);
}

char *g_data_input_stream_read_upto_finish(GDataInputStream *stream, GAsyncResult *result,
					   gsize *length, GError **error)
{
	if (length)
		*length = 0;
	if (!result || !g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	char *res = g_task_propagate_pointer(G_TASK(result), error);
	if (length && res)
		*length = strlen(res);
	return res;
}

/* ------------------------------------------------------------------ */
/* GBufferedInputStream                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	guchar *buffer;
	gsize len;
} DTKBufferedStreamPriv;

#define BIN_PRIV(self) ((DTKBufferedStreamPriv *)((GBufferedInputStream *)(self))->priv)

G_DEFINE_TYPE(GBufferedInputStream, g_buffered_input_stream, G_TYPE_FILTER_INPUT_STREAM)

static void g_buffered_input_stream_finalize(GObject *object)
{
	GBufferedInputStream *self = G_BUFFERED_INPUT_STREAM(object);
	if (self->priv) {
		g_free(BIN_PRIV(self)->buffer);
		g_free(self->priv);
	}
	G_OBJECT_CLASS(g_buffered_input_stream_parent_class)->finalize(object);
}

static void g_buffered_input_stream_class_init(GBufferedInputStreamClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_buffered_input_stream_finalize;
}

static void g_buffered_input_stream_init(GBufferedInputStream *self)
{
	self->priv = g_new0(DTKBufferedStreamPriv, 1);
}

GInputStream *g_buffered_input_stream_new(GInputStream *base_stream)
{
	if (!base_stream)
		return NULL;
	GBufferedInputStream *stream = g_object_new(G_TYPE_BUFFERED_INPUT_STREAM,
						    "base-stream", base_stream, NULL);
	return G_INPUT_STREAM(stream);
}

gssize g_buffered_input_stream_fill(GBufferedInputStream *stream, gssize count,
				    GCancellable *cancellable, GError **error)
{
	if (!stream || !G_IS_FILTER_INPUT_STREAM(stream)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid stream");
		return -1;
	}
	GFilterInputStream *filter = G_FILTER_INPUT_STREAM(stream);
	if (!filter->base_stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Stream has no base stream");
		return -1;
	}
	if (count == 0)
		return 0;
	if (count < 0)
		count = 4096;
	DTKBufferedStreamPriv *priv = BIN_PRIV(stream);
	gsize want = (gsize)count;
	guchar *buf = g_realloc(priv->buffer, want);
	priv->buffer = buf;
	gsize got = 0;
	gboolean ok = g_input_stream_read_all(filter->base_stream, buf, want, &got,
					      cancellable, error);
	if (!ok)
		return -1;
	priv->len = got;
	return (gssize)got;
}

static void dtk_buffered_fill_worker(GTask *task, gpointer source, gpointer data,
				     GCancellable *cancellable)
{
	gssize count = GPOINTER_TO_SIZE(data);
	GError *error = NULL;
	gssize n = g_buffered_input_stream_fill(G_BUFFERED_INPUT_STREAM(source), count,
						cancellable, &error);
	if (n < 0)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, n);
}

void g_buffered_input_stream_fill_async(GBufferedInputStream *stream, gssize count,
					int io_priority, GCancellable *cancellable,
					GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_buffered_input_stream_fill_async);
	g_task_set_task_data(task, GSIZE_TO_POINTER((gsize)count), NULL);
	g_task_run_in_thread(task, dtk_buffered_fill_worker);
	g_object_unref(task);
}

gssize g_buffered_input_stream_fill_finish(GBufferedInputStream *stream, GAsyncResult *result,
					   GError **error)
{
	if (!result || !g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return -1;
	}
	return g_task_propagate_int(G_TASK(result), error);
}

/* ------------------------------------------------------------------ */
/* Resolver / proxy / socket async wrappers                             */
/* ------------------------------------------------------------------ */

typedef struct {
	gchar *a;
	gchar *b;
	gchar *c;
	gpointer obj;
	gsize count;
} DTKCompatTaskData;

static void dtk_compat_task_data_free(gpointer data)
{
	DTKCompatTaskData *d = data;
	g_free(d->a);
	g_free(d->b);
	g_free(d->c);
	if (d->obj)
		g_object_unref(d->obj);
	g_free(d);
}

static void dtk_resolver_service_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	DTKCompatTaskData *d = data;
	GError *error = NULL;
	GList *res = g_resolver_lookup_service(G_RESOLVER(source), d->a, d->b, d->c,
					       cancellable, &error);
	if (res)
		g_task_return_pointer(task, res, (GDestroyNotify)g_resolver_free_targets);
	else if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, NULL, NULL);
}

void g_resolver_lookup_service_async(GResolver *resolver, const gchar *service,
				     const gchar *protocol, const gchar *domain,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data)
{
	DTKCompatTaskData *d = g_new0(DTKCompatTaskData, 1);
	d->a = g_strdup(service);
	d->b = g_strdup(protocol);
	d->c = g_strdup(domain);
	GTask *task = g_task_new(resolver, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_resolver_lookup_service_async);
	g_task_set_task_data(task, d, dtk_compat_task_data_free);
	g_task_run_in_thread(task, dtk_resolver_service_worker);
	g_object_unref(task);
}

GList *g_resolver_lookup_service_finish(GResolver *resolver, GAsyncResult *result,
					GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(resolver), result, error);
}

static void dtk_variant_list_free(GList *list)
{
	g_list_free_full(list, (GDestroyNotify)g_variant_unref);
}

static void dtk_resolver_records_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	DTKCompatTaskData *d = data;
	GError *error = NULL;
	GList *res = g_resolver_lookup_records(G_RESOLVER(source), d->a,
					       (GResolverRecordType)d->count,
					       cancellable, &error);
	if (res)
		g_task_return_pointer(task, res, (GDestroyNotify)dtk_variant_list_free);
	else if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, NULL, NULL);
}

void g_resolver_lookup_records_async(GResolver *resolver, const gchar *rrname,
				     GResolverRecordType record_type,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data)
{
	DTKCompatTaskData *d = g_new0(DTKCompatTaskData, 1);
	d->a = g_strdup(rrname);
	d->count = record_type;
	GTask *task = g_task_new(resolver, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_resolver_lookup_records_async);
	g_task_set_task_data(task, d, dtk_compat_task_data_free);
	g_task_run_in_thread(task, dtk_resolver_records_worker);
	g_object_unref(task);
}

GList *g_resolver_lookup_records_finish(GResolver *resolver, GAsyncResult *result,
					GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(resolver), result, error);
}

typedef struct {
	GIOStream *connection;
	GProxyAddress *address;
} DTKProxyData;

static void dtk_proxy_data_free(gpointer data)
{
	DTKProxyData *d = data;
	g_clear_object(&d->connection);
	g_clear_object(&d->address);
	g_free(d);
}

static void dtk_proxy_worker(GTask *task, gpointer source, gpointer data,
			     GCancellable *cancellable)
{
	DTKProxyData *d = data;
	GError *error = NULL;
	GIOStream *res = g_proxy_connect(G_PROXY(source), d->connection, d->address,
					 cancellable, &error);
	if (res)
		g_task_return_pointer(task, res, g_object_unref);
	else if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, NULL, NULL);
}

void g_proxy_connect_async(GProxy *proxy, GIOStream *connection, GProxyAddress *proxy_address,
			   GCancellable *cancellable, GAsyncReadyCallback callback,
			   gpointer user_data)
{
	DTKProxyData *d = g_new0(DTKProxyData, 1);
	d->connection = g_object_ref(connection);
	d->address = g_object_ref(proxy_address);
	GTask *task = g_task_new(proxy, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_proxy_connect_async);
	g_task_set_task_data(task, d, dtk_proxy_data_free);
	g_task_run_in_thread(task, dtk_proxy_worker);
	g_object_unref(task);
}

GIOStream *g_proxy_connect_finish(GProxy *proxy, GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(proxy), result, error);
}

static void dtk_socket_listener_worker(GTask *task, gpointer source, gpointer data,
				       GCancellable *cancellable)
{
	(void)data;
	GObject *origin = NULL;
	GError *error = NULL;
	GSocketConnection *conn = g_socket_listener_accept(G_SOCKET_LISTENER(source),
							   &origin, cancellable, &error);
	if (conn) {
		if (origin)
			g_object_set_data_full(G_OBJECT(conn), "dtk-accept-source",
					       origin, g_object_unref);
		g_task_return_pointer(task, conn, g_object_unref);
	} else if (error) {
		g_task_return_error(task, error);
	} else {
		g_task_return_pointer(task, NULL, NULL);
	}
}

void g_socket_listener_accept_async(GSocketListener *listener, GCancellable *cancellable,
				    GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(listener, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_listener_accept_async);
	g_task_run_in_thread(task, dtk_socket_listener_worker);
	g_object_unref(task);
}

GSocketConnection *g_socket_listener_accept_finish(GSocketListener *listener,
						   GAsyncResult *result,
						   GObject **source_object, GError **error)
{
	if (source_object)
		*source_object = NULL;
	if (!result || !g_task_is_valid(result, listener)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	GSocketConnection *conn = g_task_propagate_pointer(G_TASK(result), error);
	if (conn && source_object) {
		GObject *origin = g_object_get_data(G_OBJECT(conn), "dtk-accept-source");
		if (origin)
			*source_object = g_object_ref(origin);
	}
	return conn;
}

typedef struct {
	gchar *domain;
	gchar *service;
	gchar *uri;
	guint16 port;
	int mode;
} DTKSocketClientData;

static void dtk_socket_client_data_free(gpointer data)
{
	DTKSocketClientData *d = data;
	g_free(d->domain);
	g_free(d->service);
	g_free(d->uri);
	g_free(d);
}

static void dtk_socket_client_worker(GTask *task, gpointer source, gpointer data,
				     GCancellable *cancellable)
{
	DTKSocketClientData *d = data;
	GError *error = NULL;
	GSocketConnection *conn = NULL;
	if (d->mode == 0)
		conn = g_socket_client_connect_to_service(G_SOCKET_CLIENT(source),
							  d->domain, d->service,
							  cancellable, &error);
	else
		conn = g_socket_client_connect_to_uri(G_SOCKET_CLIENT(source), d->uri,
						      d->port, cancellable, &error);
	if (conn)
		g_task_return_pointer(task, conn, g_object_unref);
	else if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, NULL, NULL);
}

void g_socket_client_connect_to_service_async(GSocketClient *client, const gchar *domain,
					      const gchar *service, GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data)
{
	DTKSocketClientData *d = g_new0(DTKSocketClientData, 1);
	d->domain = g_strdup(domain);
	d->service = g_strdup(service);
	d->mode = 0;
	GTask *task = g_task_new(client, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_client_connect_to_service_async);
	g_task_set_task_data(task, d, dtk_socket_client_data_free);
	g_task_run_in_thread(task, dtk_socket_client_worker);
	g_object_unref(task);
}

GSocketConnection *g_socket_client_connect_to_service_finish(GSocketClient *client,
							     GAsyncResult *result,
							     GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(client), result, error);
}

void g_socket_client_connect_to_uri_async(GSocketClient *client, const gchar *uri,
					  guint16 default_port, GCancellable *cancellable,
					  GAsyncReadyCallback callback, gpointer user_data)
{
	DTKSocketClientData *d = g_new0(DTKSocketClientData, 1);
	d->uri = g_strdup(uri);
	d->port = default_port;
	d->mode = 1;
	GTask *task = g_task_new(client, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_client_connect_to_uri_async);
	g_task_set_task_data(task, d, dtk_socket_client_data_free);
	g_task_run_in_thread(task, dtk_socket_client_worker);
	g_object_unref(task);
}

GSocketConnection *g_socket_client_connect_to_uri_finish(GSocketClient *client,
							 GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(client), result, error);
}

gboolean g_socket_connection_connect(GSocketConnection *connection, GSocketAddress *address,
				     GCancellable *cancellable, GError **error)
{
	if (!connection || !address) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid arguments");
		return FALSE;
	}
	GSocket *socket = g_socket_connection_get_socket(connection);
	if (!socket) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Connection has no socket");
		return FALSE;
	}
	return g_socket_connect(socket, address, cancellable, error);
}

typedef struct {
	GSocketAddress *address;
} DTKConnectData;

static void dtk_connect_data_free(gpointer data)
{
	DTKConnectData *d = data;
	if (d->address)
		g_object_unref(d->address);
	g_free(d);
}

static void dtk_connection_connect_worker(GTask *task, gpointer source, gpointer data,
					  GCancellable *cancellable)
{
	DTKConnectData *d = data;
	GError *error = NULL;
	if (g_socket_connection_connect(G_SOCKET_CONNECTION(source), d->address,
					cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_socket_connection_connect_async(GSocketConnection *connection, GSocketAddress *address,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	DTKConnectData *d = g_new0(DTKConnectData, 1);
	d->address = g_object_ref(address);
	GTask *task = g_task_new(connection, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_socket_connection_connect_async);
	g_task_set_task_data(task, d, dtk_connect_data_free);
	g_task_run_in_thread(task, dtk_connection_connect_worker);
	g_object_unref(task);
}

gboolean g_socket_connection_connect_finish(GSocketConnection *connection,
					    GAsyncResult *result, GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(connection), result, error);
}

/* ------------------------------------------------------------------ */
/* GNetworkMonitor / GPermission minimal objects                        */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GNetworkMonitor, g_network_monitor, G_TYPE_OBJECT)
static void g_network_monitor_class_init(GNetworkMonitorClass *klass) { (void)klass; }
static void g_network_monitor_init(GNetworkMonitor *self) { (void)self; }

GNetworkMonitor *g_network_monitor_get_default(void)
{
	static GNetworkMonitor *default_monitor;
	if (!default_monitor)
		default_monitor = g_object_new(G_TYPE_NETWORK_MONITOR, NULL);
	return default_monitor;
}

gboolean g_network_monitor_get_network_available(GNetworkMonitor *monitor)
{
	(void)monitor;
	return TRUE;
}

gboolean g_network_monitor_can_reach(GNetworkMonitor *monitor, GSocketConnectable *connectable,
				     GCancellable *cancellable, GError **error)
{
	(void)monitor;
	if (!connectable) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "connectable is NULL");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	/* DTK assumes the host network is reachable; actual connects report errors. */
	return TRUE;
}

typedef struct {
	GSocketConnectable *connectable;
} DTKCanReachData;

static void dtk_can_reach_data_free(gpointer data)
{
	DTKCanReachData *d = data;
	if (d->connectable)
		g_object_unref(d->connectable);
	g_free(d);
}

static void dtk_can_reach_worker(GTask *task, gpointer source, gpointer data,
				 GCancellable *cancellable)
{
	DTKCanReachData *d = data;
	GError *error = NULL;
	if (g_network_monitor_can_reach(G_NETWORK_MONITOR(source), d->connectable,
					cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_network_monitor_can_reach_async(GNetworkMonitor *monitor, GSocketConnectable *connectable,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	DTKCanReachData *d = g_new0(DTKCanReachData, 1);
	d->connectable = g_object_ref(connectable);
	GTask *task = g_task_new(monitor, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_network_monitor_can_reach_async);
	g_task_set_task_data(task, d, dtk_can_reach_data_free);
	g_task_run_in_thread(task, dtk_can_reach_worker);
	g_object_unref(task);
}

gboolean g_network_monitor_can_reach_finish(GNetworkMonitor *monitor, GAsyncResult *result,
					    GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(monitor), result, error);
}

G_DEFINE_TYPE(GPermission, g_permission, G_TYPE_OBJECT)
static void g_permission_class_init(GPermissionClass *klass) { (void)klass; }
static void g_permission_init(GPermission *self) { (void)self; }
gboolean g_permission_get_allowed(GPermission *p) { (void)p; return FALSE; }
gboolean g_permission_get_can_acquire(GPermission *p) { (void)p; return FALSE; }
gboolean g_permission_get_can_release(GPermission *p) { (void)p; return FALSE; }

gboolean g_permission_acquire(GPermission *permission, GCancellable *cancellable,
			      GError **error)
{
	(void)permission; (void)cancellable;
	dtk_compat_set_unsupported(error, "GPermission acquire");
	return FALSE;
}

static void dtk_permission_unsupported_worker(GTask *task, gpointer source, gpointer data,
					      GCancellable *cancellable)
{
	(void)source; (void)data; (void)cancellable;
	g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				"GPermission operations are not supported in DTK");
}

void g_permission_acquire_async(GPermission *permission, GCancellable *cancellable,
				GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(permission, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_permission_acquire_async);
	g_task_run_in_thread(task, dtk_permission_unsupported_worker);
	g_object_unref(task);
}

gboolean g_permission_acquire_finish(GPermission *permission, GAsyncResult *result,
				     GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(permission), result, error);
}

gboolean g_permission_release(GPermission *permission, GCancellable *cancellable,
			      GError **error)
{
	(void)permission; (void)cancellable;
	dtk_compat_set_unsupported(error, "GPermission release");
	return FALSE;
}

void g_permission_release_async(GPermission *permission, GCancellable *cancellable,
				GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(permission, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_permission_release_async);
	g_task_run_in_thread(task, dtk_permission_unsupported_worker);
	g_object_unref(task);
}

gboolean g_permission_release_finish(GPermission *permission, GAsyncResult *result,
				     GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(permission), result, error);
}

/* ------------------------------------------------------------------ */
/* GTlsDatabase additional async stubs                                  */
/* ------------------------------------------------------------------ */

static void dtk_tls_async_unsupported_worker(GTask *task, gpointer source, gpointer data,
					     GCancellable *cancellable)
{
	(void)source; (void)data; (void)cancellable;
	g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				"TLS database operation is not supported in DTK");
}

void g_tls_database_lookup_certificate_for_handle_async(GTlsDatabase *self, const gchar *handle,
							GTlsInteraction *interaction,
							GTlsDatabaseLookupFlags flags,
							GCancellable *cancellable,
							GAsyncReadyCallback callback,
							gpointer user_data)
{
	(void)handle; (void)interaction; (void)flags;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_tls_database_lookup_certificate_for_handle_async);
	g_task_run_in_thread(task, dtk_tls_async_unsupported_worker);
	g_object_unref(task);
}

GTlsCertificate *g_tls_database_lookup_certificate_for_handle_finish(GTlsDatabase *self,
								     GAsyncResult *result,
								     GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(self), result, error);
}

void g_tls_database_lookup_certificate_issuer_async(GTlsDatabase *self,
						    GTlsCertificate *certificate,
						    GTlsInteraction *interaction,
						    GTlsDatabaseLookupFlags flags,
						    GCancellable *cancellable,
						    GAsyncReadyCallback callback,
						    gpointer user_data)
{
	(void)certificate; (void)interaction; (void)flags;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)g_tls_database_lookup_certificate_issuer_async);
	g_task_run_in_thread(task, dtk_tls_async_unsupported_worker);
	g_object_unref(task);
}

GTlsCertificate *g_tls_database_lookup_certificate_issuer_finish(GTlsDatabase *self,
								 GAsyncResult *result,
								 GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(self), result, error);
}

void g_tls_database_lookup_certificates_issued_by_async(GTlsDatabase *self,
							GByteArray *issuer_raw_dn,
							GTlsInteraction *interaction,
							GTlsDatabaseLookupFlags flags,
							GCancellable *cancellable,
							GAsyncReadyCallback callback,
							gpointer user_data)
{
	(void)issuer_raw_dn; (void)interaction; (void)flags;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task,
			      (gpointer)g_tls_database_lookup_certificates_issued_by_async);
	g_task_run_in_thread(task, dtk_tls_async_unsupported_worker);
	g_object_unref(task);
}

GList *g_tls_database_lookup_certificates_issued_by_finish(GTlsDatabase *self,
							   GAsyncResult *result,
							   GError **error)
{
	return dtk_compat_finish_pointer(G_OBJECT(self), result, error);
}

/* ------------------------------------------------------------------ */
/* GDtlsConnection unsupported stub                                     */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GDtlsConnection, g_dtls_connection, G_TYPE_IO_STREAM)
static void g_dtls_connection_class_init(GDtlsConnectionClass *klass) { (void)klass; }
static void g_dtls_connection_init(GDtlsConnection *self) { (void)self; }

gboolean g_dtls_connection_handshake(GDtlsConnection *conn, GCancellable *cancellable,
				     GError **error)
{
	(void)conn; (void)cancellable;
	dtk_compat_set_unsupported(error, "DTLS handshake");
	return FALSE;
}

static void dtk_dtls_unsupported_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	(void)source; (void)data; (void)cancellable;
	g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				"DTLS is not supported in DTK");
}

void g_dtls_connection_handshake_async(GDtlsConnection *conn, int io_priority,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(conn, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_dtls_connection_handshake_async);
	g_task_run_in_thread(task, dtk_dtls_unsupported_worker);
	g_object_unref(task);
}

gboolean g_dtls_connection_handshake_finish(GDtlsConnection *conn, GAsyncResult *result,
					    GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(conn), result, error);
}

gboolean g_dtls_connection_shutdown(GDtlsConnection *conn, gboolean shutdown_read,
				    gboolean shutdown_write, GCancellable *cancellable,
				    GError **error)
{
	(void)conn; (void)shutdown_read; (void)shutdown_write; (void)cancellable;
	dtk_compat_set_unsupported(error, "DTLS shutdown");
	return FALSE;
}

void g_dtls_connection_shutdown_async(GDtlsConnection *conn, gboolean shutdown_read,
				      gboolean shutdown_write, int io_priority,
				      GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data)
{
	(void)shutdown_read; (void)shutdown_write;
	GTask *task = g_task_new(conn, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_dtls_connection_shutdown_async);
	g_task_run_in_thread(task, dtk_dtls_unsupported_worker);
	g_object_unref(task);
}

gboolean g_dtls_connection_shutdown_finish(GDtlsConnection *conn, GAsyncResult *result,
					   GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(conn), result, error);
}

gboolean g_dtls_connection_close(GDtlsConnection *conn, GCancellable *cancellable,
				 GError **error)
{
	(void)conn; (void)cancellable;
	dtk_compat_set_unsupported(error, "DTLS close");
	return FALSE;
}

void g_dtls_connection_close_async(GDtlsConnection *conn, int io_priority,
				   GCancellable *cancellable,
				   GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(conn, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_dtls_connection_close_async);
	g_task_run_in_thread(task, dtk_dtls_unsupported_worker);
	g_object_unref(task);
}

gboolean g_dtls_connection_close_finish(GDtlsConnection *conn, GAsyncResult *result,
					GError **error)
{
	return dtk_compat_finish_boolean(G_OBJECT(conn), result, error);
}
