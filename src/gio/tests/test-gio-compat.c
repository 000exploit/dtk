/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK-only tests for generic GLib/GObject/GIO APIs added for libdex and
 * D-Spy on the full DTK core stack: GSequence, null-terminated ptr arrays,
 * UTF-8 helpers, weak pointers, GBindingGroup, GTask return-on-cancel,
 * async file/stream/enumerator helpers, read_upto and unsupported stubs.
 */
#include <gio/gio.h>

#include <assert.h>
#include <string.h>

static void wait_for_flag(gboolean *flag)
{
	while (!*flag)
		g_main_context_iteration(NULL, TRUE);
}

/* ---------------- GLib helpers ---------------- */
static gint cmp_int(gconstpointer a, gconstpointer b, gpointer data)
{
	(void)data;
	return GPOINTER_TO_INT(a) - GPOINTER_TO_INT(b);
}

static void test_sequence(void)
{
	GSequence *seq = g_sequence_new(NULL);
	assert(g_sequence_get_length(seq) == 0);
	GSequenceIter *it = g_sequence_insert_sorted(seq, GINT_TO_POINTER(30), cmp_int, NULL);
	g_sequence_insert_sorted(seq, GINT_TO_POINTER(10), cmp_int, NULL);
	g_sequence_insert_sorted(seq, GINT_TO_POINTER(20), cmp_int, NULL);
	assert(g_sequence_get_length(seq) == 3);
	assert(g_sequence_get_iter_at_pos(seq, 0) != NULL);
	assert(GPOINTER_TO_INT(g_sequence_get(g_sequence_get_iter_at_pos(seq, 0))) == 10);
	assert(g_sequence_iter_get_position(it) == 2);
	it = g_sequence_lookup(seq, GINT_TO_POINTER(20), cmp_int, NULL);
	assert(!g_sequence_iter_is_end(it));
	assert(GPOINTER_TO_INT(g_sequence_get(it)) == 20);
	assert(g_sequence_iter_is_end(g_sequence_lookup(seq, GINT_TO_POINTER(99), cmp_int, NULL)));
	g_sequence_remove(it);
	assert(g_sequence_get_length(seq) == 2);
	assert(g_sequence_get_iter_at_pos(seq, 2) != NULL);
	assert(g_sequence_iter_is_end(g_sequence_get_iter_at_pos(seq, 2)));
	g_sequence_free(seq);
}

static guint cleared_handle_id;
static void handle_cleared(guint id)
{
	cleared_handle_id = id;
}

static void test_ptr_array_utf8_handle(void)
{
	GPtrArray *arr = g_ptr_array_new_null_terminated(0, g_free, TRUE);
	g_ptr_array_add(arr, g_strdup("a"));
	g_ptr_array_add(arr, g_strdup("b"));
	assert(arr->len == 2);
	assert(arr->pdata[2] == NULL);
	g_ptr_array_unref(arr);

	const char *s = "a\xc3\xa9z";
	gchar *p = g_utf8_offset_to_pointer(s, 2);
	assert(p && strcmp(p, "z") == 0);
	gchar *sub = g_utf8_substring(s, 1, 3);
	assert(sub && strcmp(sub, "\xc3\xa9z") == 0);
	g_free(sub);
	gchar *key = g_utf8_collate_key_for_filename("file.txt", -1);
	assert(key && strcmp(key, "file.txt") == 0);
	g_free(key);

	cleared_handle_id = 0;
	guint handle = 42;
	g_clear_handle_id(&handle, handle_cleared);
	assert(handle == 0 && cleared_handle_id == 42);
	handle = 7;
	g_clear_handle_id(&handle, handle_cleared);
	assert(handle == 0 && cleared_handle_id == 7);
	handle = 0;
	g_clear_handle_id(&handle, handle_cleared);
	assert(handle == 0 && cleared_handle_id == 7);
}

/* ---------------- GObject helpers ---------------- */
static gboolean action_enabled(GSimpleAction *action)
{
	gboolean enabled = FALSE;
	g_object_get(action, "enabled", &enabled, NULL);
	return enabled;
}

static void test_weak_and_binding_group(void)
{
	GObject *obj = g_object_new(G_TYPE_OBJECT, NULL);
	gpointer weak = NULL;
	assert(g_set_weak_pointer(&weak, obj));
	assert(weak == obj);
	assert(!g_set_weak_pointer(&weak, obj));
	g_clear_weak_pointer(&weak);
	assert(weak == NULL);
	assert(g_set_weak_pointer(&weak, obj));
	g_object_unref(obj);

	GSimpleAction *source = g_simple_action_new("source", NULL);
	GSimpleAction *target = g_simple_action_new("target", NULL);
	GBindingGroup *group = g_binding_group_new();
	assert(G_IS_BINDING_GROUP(group));
	(void)g_binding_group_bind(group, "enabled", target, "enabled",
				   G_BINDING_SYNC_CREATE);
	g_simple_action_set_enabled(source, FALSE);
	assert(action_enabled(target) == TRUE);
	g_binding_group_set_source(group, source);
	assert(action_enabled(target) == FALSE);
	g_simple_action_set_enabled(source, TRUE);
	assert(action_enabled(target) == TRUE);
	g_binding_group_set_source(group, NULL);
	g_simple_action_set_enabled(source, FALSE);
	assert(action_enabled(target) == TRUE);
	g_clear_object(&group);
	g_clear_object(&source);
	g_clear_object(&target);
}

static void test_enum_types_and_task_flag(void)
{
	assert(g_file_type_get_type() != 0);
	assert(g_io_condition_get_type() != 0);
	assert(g_subprocess_flags_get_type() != 0);
	GTask *task = g_task_new(NULL, NULL, NULL, NULL);
	assert(g_task_get_return_on_cancel(task) == FALSE);
	assert(g_task_set_return_on_cancel(task, TRUE));
	assert(g_task_get_return_on_cancel(task) == TRUE);
	g_object_unref(task);
}

/* ---------------- GIO async helpers ---------------- */
typedef struct {
	gboolean done;
	GError *error;
	GBytes *bytes;
	char *contents;
	gsize length;
	char *etag;
	GFile *file;
	GFileInfo *info;
	GMount *mount;
	GList *list;
	GInputStream *stream;
	gboolean boolean;
	gssize count;
	gsize written;
} AsyncState;

static void bytes_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	assert(source != NULL);
	st->bytes = g_file_load_bytes_finish(G_FILE(source), res, &st->etag, &st->error);
	st->done = TRUE;
}

static void partial_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	assert(g_file_load_partial_contents_finish(G_FILE(source), res, &st->contents,
						   &st->length, &st->etag, &st->error));
	st->done = TRUE;
}

static gboolean read_more_seen;
static gboolean read_more_cb(const char *contents, goffset size, gpointer data)
{
	(void)contents;
	(void)size;
	(void)data;
	read_more_seen = TRUE;
	return FALSE;
}

static void tmpdir_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	(void)source;
	st->file = g_file_new_tmp_dir_finish(res, &st->error);
	st->done = TRUE;
}

static void list_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->list = g_file_enumerator_next_files_finish(G_FILE_ENUMERATOR(source), res, &st->error);
	st->done = TRUE;
}

static void writev_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->boolean = g_output_stream_writev_all_finish(G_OUTPUT_STREAM(source), res,
							&st->written, &st->error);
	st->done = TRUE;
}

static void upto_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	st->contents = g_data_input_stream_read_upto_finish(G_DATA_INPUT_STREAM(source), res,
							    &st->length, &st->error);
	st->done = TRUE;
}

static void app_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	AsyncState *st = data;
	(void)source;
	GAppInfo *info = g_app_info_get_default_for_type_finish(res, &st->error);
	if (info)
		g_object_unref(info);
	st->done = TRUE;
}

static void test_file_and_stream_async(void)
{
	GError *error = NULL;
	AsyncState st = {0};
	gchar *tmpl = g_build_filename(g_get_tmp_dir(), "dtk-compat-XXXXXX", NULL);

	g_file_new_tmp_dir_async(tmpl, G_PRIORITY_DEFAULT, NULL, tmpdir_cb, &st);
	wait_for_flag(&st.done);
	assert(st.error == NULL && st.file != NULL);
	GFile *dir = st.file;

	st.done = FALSE;
	char *path = g_build_filename(g_file_peek_path(dir), "data.txt", NULL);
	GFile *file = g_file_new_for_path(path);
	g_free(path);
	assert(g_file_replace_contents(file, "hello async world", 17, NULL, FALSE,
				       G_FILE_CREATE_NONE, NULL, NULL, &error));
	assert(error == NULL);

	st.done = FALSE;
	g_file_load_bytes_async(file, NULL, bytes_cb, &st);
	wait_for_flag(&st.done);
	assert(st.error == NULL && st.bytes != NULL);
	gsize n = 0;
	const char *data = g_bytes_get_data(st.bytes, &n);
	assert(n == 17 && memcmp(data, "hello async world", 17) == 0);
	g_clear_pointer(&st.bytes, g_bytes_unref);
	g_clear_pointer(&st.etag, g_free);

	st.done = FALSE;
	read_more_seen = FALSE;
	g_file_load_partial_contents_async(file, NULL, read_more_cb, partial_cb, &st);
	wait_for_flag(&st.done);
	assert(st.error == NULL && read_more_seen);
	assert(st.length == 17 && memcmp(st.contents, "hello async world", 17) == 0);
	g_clear_pointer(&st.contents, g_free);
	g_clear_pointer(&st.etag, g_free);

	/* enumerator next_files async */
	st.done = FALSE;
	GFileEnumerator *en = g_file_enumerate_children(dir, "standard::*",
						       G_FILE_QUERY_INFO_NONE, NULL, &error);
	assert(en != NULL && error == NULL);
	g_file_enumerator_next_files_async(en, 8, G_PRIORITY_DEFAULT, NULL, list_cb, &st);
	wait_for_flag(&st.done);
	assert(st.error == NULL && st.list != NULL && g_list_length(st.list) == 1);
	g_list_free_full(st.list, g_object_unref);
	GError *err = NULL;
	assert(g_file_enumerator_close(en, NULL, &err));
	g_object_unref(en);

	/* filesystem info + mount + network monitor + permission */
	GFileInfo *fsinfo = g_file_query_filesystem_info(file, "filesystem::*", NULL, &error);
	assert(fsinfo != NULL && error == NULL);
	g_object_unref(fsinfo);
	GMount *mount = g_file_find_enclosing_mount(file, NULL, &error);
	assert(G_IS_MOUNT(mount) && error == NULL);
	g_object_unref(mount);
	GNetworkMonitor *monitor = g_network_monitor_get_default();
	assert(G_IS_NETWORK_MONITOR(monitor));
	GSocketConnectable *addr = g_network_address_new_loopback(80);
	assert(g_network_monitor_can_reach(monitor, addr, NULL, &error));
	assert(error == NULL);
	g_object_unref(addr);
	GPermission *perm = g_object_new(G_TYPE_PERMISSION, NULL);
	assert(!g_permission_acquire(perm, NULL, &error));
	assert(error != NULL && error->domain == G_IO_ERROR &&
	       error->code == G_IO_ERROR_NOT_SUPPORTED);
	g_clear_error(&error);
	g_object_unref(perm);

	/* GFileIOStream unsupported */
	GFileIOStream *iostream = g_file_open_readwrite(file, NULL, &error);
	assert(iostream == NULL && error != NULL && error->code == G_IO_ERROR_NOT_SUPPORTED);
	g_clear_error(&error);
	/* GAppInfo default handler unsupported async */
	st.done = FALSE;
	g_app_info_get_default_for_type_async("text/plain", FALSE, NULL, app_cb, &st);
	wait_for_flag(&st.done);
	assert(st.error != NULL && st.error->domain == G_IO_ERROR &&
	       st.error->code == G_IO_ERROR_NOT_SUPPORTED);
	g_clear_error(&st.error);
	GAppInfo *ai = g_file_query_default_handler(file, NULL, &error);
	assert(ai == NULL && error != NULL);
	g_clear_error(&error);

	/* GOutputStream writev_all_async */
	GOutputStream *out = g_memory_output_stream_new_resizable();
	AsyncState wst = {0};
	const char *v1 = "abc", *v2 = "defgh";
	GOutputVector vectors[2] = { { v1, 3 }, { v2, 5 } };
	g_output_stream_writev_all_async(out, vectors, 2, G_PRIORITY_DEFAULT, NULL,
					 writev_cb, &wst);
	wait_for_flag(&wst.done);
	assert(wst.error == NULL && wst.boolean && wst.written == 8);
	assert(g_memory_output_stream_get_data_size(G_MEMORY_OUTPUT_STREAM(out)) == 8);
	g_object_unref(out);

	/* GDataInputStream read_upto_async */
	GBytes *inbytes = g_bytes_new_static("one:two", 7);
	GInputStream *memin = g_memory_input_stream_new_from_bytes(inbytes);
	GDataInputStream *dis = g_data_input_stream_new(memin);
	AsyncState ust = {0};
	gsize stop_len = 1;
	g_data_input_stream_read_upto_async(dis, ":", (gssize)stop_len, G_PRIORITY_DEFAULT,
					    NULL, upto_cb, &ust);
	wait_for_flag(&ust.done);
	assert(ust.error == NULL && ust.contents != NULL);
	assert(ust.length == 3 && strcmp(ust.contents, "one") == 0);
	g_free(ust.contents);
	/* stop char is pushed back */
	guchar next = g_data_input_stream_read_byte(dis, NULL, &error);
	assert(error == NULL && next == ':');
	g_object_unref(dis);
	g_object_unref(memin);
	g_bytes_unref(inbytes);

	error = NULL;
	g_file_delete(file, NULL, &error);
	assert(error == NULL);
	g_object_unref(file);
	assert(g_file_delete(dir, NULL, &error));
	assert(error == NULL);
	g_object_unref(dir);
	g_free(tmpl);
	(void)list_cb;
	(void)bytes_cb;
}

int main(void)
{
	test_sequence();
	test_ptr_array_utf8_handle();
	test_weak_and_binding_group();
	test_enum_types_and_task_flag();
	test_file_and_stream_async();
	return 0;
}
