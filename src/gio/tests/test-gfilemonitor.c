/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GFileMonitor test (DTK and system GLib/GIO 2.90): inotify-backed
 * directory/file monitors, create/change/delete/rename events, SEND_MOVED /
 * WATCH_MOVES flags, cancellation and GCancellable integration.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct MonitorEvent {
	GFileMonitorEvent type;
	gchar *path;
	gchar *other;
} MonitorEvent;

typedef struct EventLog {
	GPtrArray *events;
} EventLog;

static void monitor_event_free(gpointer data)
{
	MonitorEvent *e = data;
	g_free(e->path);
	g_free(e->other);
	g_free(e);
}

static void on_monitor_changed(GFileMonitor *monitor, GFile *file, GFile *other,
			       GFileMonitorEvent event_type, gpointer user_data)
{
	(void)monitor;
	EventLog *log = user_data;
	MonitorEvent *e = g_new0(MonitorEvent, 1);
	e->type = event_type;
	e->path = file ? g_file_get_path(file) : NULL;
	e->other = other ? g_file_get_path(other) : NULL;
	g_ptr_array_add(log->events, e);
}

static void log_clear(EventLog *log)
{
	if (log->events)
		g_ptr_array_set_size(log->events, 0);
}

static gboolean log_has_event(EventLog *log, GFileMonitorEvent type, const gchar *path,
			      const gchar *other_prefix)
{
	for (guint i = 0; i < log->events->len; i++) {
		MonitorEvent *e = log->events->pdata[i];
		if (e->type != type)
			continue;
		if (path && g_strcmp0(e->path, path) != 0)
			continue;
		if (other_prefix && (!e->other || !g_str_has_prefix(e->other, other_prefix)))
			continue;
		return TRUE;
	}
	return FALSE;
}

static gboolean wait_for_event(EventLog *log, GFileMonitorEvent type, const gchar *path,
			       gint timeout_ms)
{
	gint64 deadline = g_get_monotonic_time() + (gint64)timeout_ms * 1000;
	while (g_get_monotonic_time() < deadline) {
		g_main_context_iteration(NULL, FALSE);
		if (log_has_event(log, type, path, NULL))
			return TRUE;
		g_usleep(2000);
	}
	return log_has_event(log, type, path, NULL);
}

static gboolean wait_for_any(EventLog *log, const GFileMonitorEvent *types, gsize n_types,
			     const gchar *path, gint timeout_ms)
{
	gint64 deadline = g_get_monotonic_time() + (gint64)timeout_ms * 1000;
	while (g_get_monotonic_time() < deadline) {
		g_main_context_iteration(NULL, FALSE);
		for (gsize t = 0; t < n_types; t++)
			if (log_has_event(log, types[t], path, NULL))
				return TRUE;
		g_usleep(2000);
	}
	for (gsize t = 0; t < n_types; t++)
		if (log_has_event(log, types[t], path, NULL))
			return TRUE;
	return FALSE;
}

static gboolean wait_for_rename_event(EventLog *log, GFileMonitorEvent type,
				      const gchar *from, const gchar *to, gint timeout_ms)
{
	gint64 deadline = g_get_monotonic_time() + (gint64)timeout_ms * 1000;
	while (g_get_monotonic_time() < deadline) {
		g_main_context_iteration(NULL, FALSE);
		if (log_has_event(log, type, from, to))
			return TRUE;
		g_usleep(2000);
	}
	return log_has_event(log, type, from, to);
}

static gboolean remove_tree(const gchar *dir)
{
	GDir *d = g_dir_open(dir, 0, NULL);
	if (!d)
		return FALSE;
	const gchar *name;
	gboolean ok = TRUE;
	while ((name = g_dir_read_name(d)) != NULL) {
		gchar *path = g_build_filename(dir, name, NULL);
		if (g_file_test(path, G_FILE_TEST_IS_DIR)) {
			if (!remove_tree(path))
				ok = FALSE;
		} else if (unlink(path) != 0) {
			ok = FALSE;
		}
		g_free(path);
	}
	g_dir_close(d);
	if (rmdir(dir) != 0)
		ok = FALSE;
	return ok;
}

static void test_directory_monitor(const gchar *dir)
{
	gchar *dir_path = g_build_filename(dir, "dir", NULL);
	assert(g_mkdir_with_parents(dir_path, 0700) == 0);
	GFile *dir_file = g_file_new_for_path(dir_path);
	GError *err = NULL;
	EventLog log = { g_ptr_array_new_with_free_func(monitor_event_free) };

	GFileMonitor *monitor = g_file_monitor_directory(dir_file, G_FILE_MONITOR_NONE,
							 NULL, &err);
	assert(monitor != NULL && err == NULL);
	gulong handler = g_signal_connect(monitor, "changed",
					  G_CALLBACK(on_monitor_changed), &log);

	gchar *file_path = g_build_filename(dir_path, "a.txt", NULL);
	assert(g_file_set_contents(file_path, "hello", -1, NULL));
	assert(wait_for_event(&log, G_FILE_MONITOR_EVENT_CREATED, file_path, 2000));

	log_clear(&log);
	assert(g_file_set_contents(file_path, "updated content", -1, NULL));
	/* Atomic g_file_set_contents() replaces the file via rename; GIO
	 * implementations may report this as CHANGED/CHANGES_DONE_HINT or as
	 * CREATED for the directory monitor. */
	const GFileMonitorEvent change_types[] = {
		G_FILE_MONITOR_EVENT_CHANGED,
		G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT,
		G_FILE_MONITOR_EVENT_CREATED
	};
	assert(wait_for_any(&log, change_types, G_N_ELEMENTS(change_types), file_path,
			    2000));

	log_clear(&log);
	assert(g_file_set_contents(file_path, "second update", -1, NULL));
	assert(wait_for_any(&log, change_types, G_N_ELEMENTS(change_types), file_path,
			    2000));

	log_clear(&log);
	assert(unlink(file_path) == 0);
	assert(wait_for_event(&log, G_FILE_MONITOR_EVENT_DELETED, file_path, 2000));

	// Plain rename without move flags: DELETED + CREATED (or RENAMED/MOVED).
	gchar *src_path = g_build_filename(dir_path, "old.txt", NULL);
	gchar *dst_path = g_build_filename(dir_path, "new.txt", NULL);
	assert(g_file_set_contents(src_path, "data", -1, NULL));
	log_clear(&log);
	g_usleep(20000);
	for (gint i = 0; i < 20; i++)
		g_main_context_iteration(NULL, FALSE);
	assert(rename(src_path, dst_path) == 0);
	const GFileMonitorEvent from_types[] = {
		G_FILE_MONITOR_EVENT_DELETED,
		G_FILE_MONITOR_EVENT_MOVED,
		G_FILE_MONITOR_EVENT_RENAMED,
		G_FILE_MONITOR_EVENT_MOVED_OUT
	};
	const GFileMonitorEvent to_types[] = {
		G_FILE_MONITOR_EVENT_CREATED,
		G_FILE_MONITOR_EVENT_MOVED,
		G_FILE_MONITOR_EVENT_RENAMED,
		G_FILE_MONITOR_EVENT_MOVED_IN
	};
	assert(wait_for_any(&log, from_types, G_N_ELEMENTS(from_types), src_path, 2000));
	assert(wait_for_any(&log, to_types, G_N_ELEMENTS(to_types), dst_path, 2000));

	// Cancellation
	assert(g_file_monitor_cancel(monitor));
	assert(g_file_monitor_is_cancelled(monitor));
	log_clear(&log);
	assert(unlink(dst_path) == 0);
	for (gint i = 0; i < 20; i++) {
		g_main_context_iteration(NULL, FALSE);
		g_usleep(2000);
	}
	assert(log.events->len == 0);

	g_signal_handler_disconnect(monitor, handler);
	g_object_unref(monitor);
	g_free(src_path);
	g_free(dst_path);
	g_free(file_path);
	g_ptr_array_unref(log.events);
	g_object_unref(dir_file);
	g_free(dir_path);
}

static void test_monitor_moves(const gchar *dir)
{
	gchar *base = g_build_filename(dir, "moves", NULL);
	assert(g_mkdir_with_parents(base, 0700) == 0);
	GFile *dir_file = g_file_new_for_path(base);
	GError *err = NULL;

	// SEND_MOVED pairs rename into MOVED.
	EventLog log = { g_ptr_array_new_with_free_func(monitor_event_free) };
	GFileMonitor *mon = g_file_monitor_directory(dir_file, G_FILE_MONITOR_SEND_MOVED,
						      NULL, &err);
	assert(mon != NULL && err == NULL);
	g_signal_connect(mon, "changed", G_CALLBACK(on_monitor_changed), &log);
	gchar *old_path = g_build_filename(base, "from.txt", NULL);
	gchar *new_path = g_build_filename(base, "to.txt", NULL);
	assert(g_file_set_contents(old_path, "move me", -1, NULL));
	log_clear(&log);
	g_usleep(20000);
	for (gint i = 0; i < 20; i++)
		g_main_context_iteration(NULL, FALSE);
	assert(rename(old_path, new_path) == 0);
	assert(wait_for_rename_event(&log, G_FILE_MONITOR_EVENT_MOVED, old_path, new_path,
				     2000));
	g_file_monitor_cancel(mon);
	g_object_unref(mon);
	g_ptr_array_unref(log.events);

	// WATCH_MOVES emits RENAMED.
	log.events = g_ptr_array_new_with_free_func(monitor_event_free);
	mon = g_file_monitor_directory(dir_file, G_FILE_MONITOR_WATCH_MOVES, NULL, &err);
	assert(mon != NULL && err == NULL);
	g_signal_connect(mon, "changed", G_CALLBACK(on_monitor_changed), &log);
	gchar *old2 = g_build_filename(base, "rename-me.txt", NULL);
	gchar *new2 = g_build_filename(base, "renamed.txt", NULL);
	assert(g_file_set_contents(old2, "rename", -1, NULL));
	log_clear(&log);
	g_usleep(20000);
	for (gint i = 0; i < 20; i++)
		g_main_context_iteration(NULL, FALSE);
	assert(rename(old2, new2) == 0);
	GFileMonitorEvent rename_event = G_FILE_MONITOR_EVENT_RENAMED;
	gint64 deadline = g_get_monotonic_time() + 2000000;
	gboolean got_rename = FALSE;
	while (g_get_monotonic_time() < deadline) {
		g_main_context_iteration(NULL, FALSE);
		if (log_has_event(&log, G_FILE_MONITOR_EVENT_RENAMED, old2, new2)) {
			got_rename = TRUE;
			break;
		}
		g_usleep(2000);
	}
	(void)rename_event;
	assert(got_rename);
	g_file_monitor_cancel(mon);
	g_object_unref(mon);
	g_ptr_array_unref(log.events);

	g_free(old_path);
	g_free(new_path);
	g_free(old2);
	g_free(new2);
	g_object_unref(dir_file);
	g_free(base);
}

static void test_file_monitor(const gchar *dir)
{
	gchar *path = g_build_filename(dir, "watched.txt", NULL);
	assert(g_file_set_contents(path, "initial", -1, NULL));
	GFile *file = g_file_new_for_path(path);
	GError *err = NULL;
	EventLog log = { g_ptr_array_new_with_free_func(monitor_event_free) };
	GFileMonitor *mon = g_file_monitor_file(file, G_FILE_MONITOR_NONE, NULL, &err);
	assert(mon != NULL && err == NULL);
	g_signal_connect(mon, "changed", G_CALLBACK(on_monitor_changed), &log);

	assert(g_file_set_contents(path, "changed", -1, NULL));
	const GFileMonitorEvent change_types[] = {
		G_FILE_MONITOR_EVENT_CHANGED,
		G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT,
		G_FILE_MONITOR_EVENT_CREATED
	};
	assert(wait_for_any(&log, change_types, G_N_ELEMENTS(change_types), path, 2000));

	log_clear(&log);
	assert(g_file_set_contents(path, "changed again", -1, NULL));
	assert(wait_for_any(&log, change_types, G_N_ELEMENTS(change_types), path, 2000));

	log_clear(&log);
	assert(unlink(path) == 0);
	assert(wait_for_event(&log, G_FILE_MONITOR_EVENT_DELETED, path, 2000));

	assert(g_file_monitor_cancel(mon));
	g_object_unref(mon);
	g_ptr_array_unref(log.events);

	// Generic g_file_monitor chooses directory vs file.
	GFileMonitor *generic = g_file_monitor(file, G_FILE_MONITOR_NONE, NULL, &err);
	assert(generic != NULL && err == NULL);
	assert(g_file_monitor_cancel(generic));
	g_object_unref(generic);
	g_object_unref(file);
	g_free(path);
}

static void test_cancellable_and_errors(const gchar *dir)
{
	gchar *missing = g_build_filename(dir, "missing-dir", NULL);
	GFile *missing_file = g_file_new_for_path(missing);
	GError *err = NULL;
	GFileMonitor *mon = g_file_monitor_directory(missing_file, G_FILE_MONITOR_NONE,
						     NULL, &err);
	/* Implementations differ: report an error or return a monitor. */
	assert((mon == NULL) == (err != NULL));
	if (mon) {
		assert(g_file_monitor_cancel(mon));
		g_object_unref(mon);
	}
	g_clear_error(&err);
	g_object_unref(missing_file);
	g_free(missing);

	GCancellable *c = g_cancellable_new();
	g_cancellable_cancel(c);
	GFile *dir_file = g_file_new_for_path(dir);
	mon = g_file_monitor_directory(dir_file, G_FILE_MONITOR_NONE, c, &err);
	assert(mon == NULL && err != NULL);
	g_clear_error(&err);
	g_object_unref(c);

	// A live cancellable may or may not cancel the monitor after creation
	// (upstream uses it for the startup operation); both are acceptable.
	c = g_cancellable_new();
	mon = g_file_monitor_directory(dir_file, G_FILE_MONITOR_NONE, c, &err);
	assert(mon != NULL && err == NULL);
	assert(!g_file_monitor_is_cancelled(mon));
	g_cancellable_cancel(c);
	g_usleep(10000);
	g_main_context_iteration(NULL, FALSE);
	g_file_monitor_cancel(mon);
	g_object_unref(mon);
	g_object_unref(c);
	g_object_unref(dir_file);
}

int main(void)
{
	gchar tmpl[] = "/tmp/opencode/dtk-monitor-XXXXXX";
	gchar *dir = g_mkdtemp(tmpl);
	assert(dir != NULL);

	test_directory_monitor(dir);
	test_monitor_moves(dir);
	test_file_monitor(dir);
	test_cancellable_and_errors(dir);

	assert(remove_tree(dir));
	printf("test-gfilemonitor: OK\n");
	return 0;
}
