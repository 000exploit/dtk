/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GFileMonitor: Linux inotify backend integrated with GMainContext via
 * GSource unix-fd polling. Supports file and directory monitoring, moved
 * pairing, cancellation (including GCancellable) and safe destruction.
 */
#include "gio-private.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef IN_EXCL_UNLINK
#define IN_EXCL_UNLINK 0
#endif

typedef struct DTKMonitorSource {
	GSource source;
	GWeakRef monitor_weak;
	gint fd;
	gpointer tag;
} DTKMonitorSource;

typedef struct DTKRawEvent {
	guint32 mask;
	guint32 cookie;
	gchar *name;
	gboolean paired;
} DTKRawEvent;

struct _GFileMonitorPrivate {
	GMutex lock;
	GFile *file; /* monitored file/dir */
	gchar *path; /* original target path */
	gchar *watch_dir; /* directory actually watched */
	gchar *basename; /* non-NULL for file monitor */
	gboolean is_dir;
	GFileMonitorFlags flags;
	gint rate_limit;
	gboolean cancelled;
	GSource *source; /* owned reference */
	GCancellable *cancellable;
	gulong cancellable_hook;
};

G_DEFINE_TYPE(GFileMonitor, g_file_monitor, G_TYPE_OBJECT)

static guint dtk_monitor_changed_signal = 0;

GType g_file_monitor_flags_get_type(void)
{
	return G_TYPE_FLAGS;
}

GType g_file_monitor_event_get_type(void)
{
	return G_TYPE_INT;
}

static void dtk_raw_event_free(gpointer data)
{
	DTKRawEvent *e = data;
	if (!e)
		return;
	g_free(e->name);
	g_free(e);
}

static void dtk_monitor_source_finalize(GSource *source)
{
	DTKMonitorSource *s = (DTKMonitorSource *)source;
	if (s->fd >= 0) {
		close(s->fd);
		s->fd = -1;
	}
	g_weak_ref_clear(&s->monitor_weak);
}

static gboolean dtk_monitor_source_prepare(GSource *source, gint *timeout)
{
	(void)source;
	*timeout = -1;
	return FALSE;
}

static gboolean dtk_monitor_source_check(GSource *source)
{
	DTKMonitorSource *s = (DTKMonitorSource *)source;
	if (s->fd < 0 || !s->tag)
		return FALSE;
	GIOCondition cond = g_source_query_unix_fd(source, s->tag);
	return (cond & (G_IO_IN | G_IO_HUP | G_IO_ERR)) != 0;
}

static GFile *dtk_monitor_path_file(const gchar *dir, const gchar *name)
{
	if (!dir)
		return NULL;
	if (!name || !*name)
		return g_file_new_for_path(dir);
	gchar *path;
	if (strcmp(dir, "/") == 0)
		path = g_strconcat("/", name, NULL);
	else
		path = g_strconcat(dir, "/", name, NULL);
	GFile *f = g_file_new_for_path(path);
	g_free(path);
	return f;
}

static gboolean dtk_monitor_is_cancelled_internal(GFileMonitor *monitor)
{
	if (!monitor || !monitor->priv)
		return TRUE;
	return __atomic_load_n(&monitor->priv->cancelled, __ATOMIC_ACQUIRE) != 0;
}

static void dtk_monitor_emit_internal(GFileMonitor *monitor, GFile *file, GFile *other,
				      GFileMonitorEvent type)
{
	if (!monitor || dtk_monitor_is_cancelled_internal(monitor))
		return;
	g_file_monitor_emit_event(monitor, file, other, type);
}

static void dtk_monitor_process_events(GFileMonitor *monitor, GPtrArray *raw)
{
	if (!monitor || !monitor->priv || !raw)
		return;
	GFileMonitorPrivate *priv = monitor->priv;
	if (dtk_monitor_is_cancelled_internal(monitor))
		return;
	gboolean is_dir = priv->is_dir;
	gboolean watch_moves = (priv->flags & G_FILE_MONITOR_WATCH_MOVES) != 0;
	gboolean send_moved = (priv->flags & G_FILE_MONITOR_SEND_MOVED) != 0;
	for (guint i = 0; i < raw->len; i++) {
		DTKRawEvent *e = raw->pdata[i];
		if (!e || e->paired)
			continue;
		guint32 mask = e->mask;
		if (mask & IN_Q_OVERFLOW)
			continue;
		if (mask & IN_IGNORED)
			continue;
		if (is_dir) {
			if (mask & (IN_DELETE_SELF | IN_MOVE_SELF)) {
				GFile *f = g_object_ref(priv->file);
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_DELETED);
				g_object_unref(f);
				continue;
			}
			if (mask & IN_UNMOUNT) {
				GFile *f = g_object_ref(priv->file);
				if (priv->flags & G_FILE_MONITOR_WATCH_MOUNTS)
					dtk_monitor_emit_internal(monitor, f, NULL,
								  G_FILE_MONITOR_EVENT_PRE_UNMOUNT);
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_UNMOUNTED);
				g_object_unref(f);
				continue;
			}
		}
		gchar *name = e->name;
		if (!is_dir) {
			if (!name || !priv->basename || strcmp(name, priv->basename) != 0)
				continue;
		}
		if (mask & IN_MOVED_FROM) {
			DTKRawEvent *to = NULL;
			if (e->cookie) {
				for (guint j = i + 1; j < raw->len; j++) {
					DTKRawEvent *c = raw->pdata[j];
					if (c && !c->paired && (c->mask & IN_MOVED_TO) &&
					    c->cookie == e->cookie) {
						to = c;
						break;
					}
				}
			}
			GFile *from_file = is_dir ? dtk_monitor_path_file(priv->watch_dir, name) :
						    g_object_ref(priv->file);
			if (to) {
				e->paired = TRUE;
				to->paired = TRUE;
				GFile *to_file = is_dir ?
					dtk_monitor_path_file(priv->watch_dir, to->name) :
					g_object_ref(priv->file);
				if (watch_moves) {
					dtk_monitor_emit_internal(monitor, from_file, to_file,
								  G_FILE_MONITOR_EVENT_RENAMED);
				} else if (send_moved) {
					dtk_monitor_emit_internal(monitor, from_file, to_file,
								  G_FILE_MONITOR_EVENT_MOVED);
				} else {
					dtk_monitor_emit_internal(monitor, from_file, NULL,
								  G_FILE_MONITOR_EVENT_DELETED);
					dtk_monitor_emit_internal(monitor, to_file, NULL,
								  G_FILE_MONITOR_EVENT_CREATED);
				}
				if (to_file)
					g_object_unref(to_file);
			} else if (watch_moves) {
				dtk_monitor_emit_internal(monitor, from_file, NULL,
							  G_FILE_MONITOR_EVENT_MOVED_OUT);
			} else {
				dtk_monitor_emit_internal(monitor, from_file, NULL,
							  G_FILE_MONITOR_EVENT_DELETED);
			}
			if (from_file)
				g_object_unref(from_file);
		} else if (mask & IN_MOVED_TO) {
			if (e->paired)
				continue;
			GFile *to_file = is_dir ? dtk_monitor_path_file(priv->watch_dir, name) :
						  g_object_ref(priv->file);
			if (watch_moves) {
				dtk_monitor_emit_internal(monitor, to_file, NULL,
							  G_FILE_MONITOR_EVENT_MOVED_IN);
			} else {
				dtk_monitor_emit_internal(monitor, to_file, NULL,
							  G_FILE_MONITOR_EVENT_CREATED);
			}
			if (to_file)
				g_object_unref(to_file);
		} else if (mask & (IN_CREATE | IN_DELETE | IN_MODIFY | IN_CLOSE_WRITE |
				   IN_ATTRIB)) {
			GFile *f = is_dir ? dtk_monitor_path_file(priv->watch_dir, name) :
					    g_object_ref(priv->file);
			if (!f)
				continue;
			if (mask & IN_CREATE)
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_CREATED);
			if (mask & IN_DELETE)
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_DELETED);
			if (mask & IN_MODIFY)
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_CHANGED);
			if (mask & IN_CLOSE_WRITE)
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT);
			if (mask & IN_ATTRIB)
				dtk_monitor_emit_internal(monitor, f, NULL,
							  G_FILE_MONITOR_EVENT_ATTRIBUTE_CHANGED);
			g_object_unref(f);
		} else if (!is_dir && (mask & (IN_DELETE_SELF | IN_MOVE_SELF))) {
			GFile *f = g_object_ref(priv->file);
			dtk_monitor_emit_internal(monitor, f, NULL,
						  G_FILE_MONITOR_EVENT_DELETED);
			g_object_unref(f);
		}
	}
}

static gboolean dtk_monitor_source_dispatch(GSource *source, GSourceFunc callback,
					    gpointer user_data)
{
	(void)callback;
	(void)user_data;
	DTKMonitorSource *s = (DTKMonitorSource *)source;
	GFileMonitor *monitor = g_weak_ref_get(&s->monitor_weak);
	if (!monitor)
		return G_SOURCE_REMOVE;
	if (dtk_monitor_is_cancelled_internal(monitor)) {
		g_object_unref(monitor);
		return G_SOURCE_CONTINUE;
	}
	GPtrArray *raw = g_ptr_array_new_with_free_func(dtk_raw_event_free);
	union {
		struct inotify_event ev;
		guint8 data[16384];
	} buf;
	for (;;) {
		ssize_t len = read(s->fd, buf.data, sizeof(buf.data));
		if (len < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (len == 0)
			break;
		gsize off = 0;
		while (off + sizeof(struct inotify_event) <= (gsize)len) {
			struct inotify_event *iev = (struct inotify_event *)(buf.data + off);
			gsize ev_size = sizeof(struct inotify_event) + iev->len;
			if (off + ev_size > (gsize)len)
				break;
			DTKRawEvent *e = g_new0(DTKRawEvent, 1);
			e->mask = iev->mask;
			e->cookie = iev->cookie;
			if (iev->len > 0 && iev->name[0])
				e->name = g_strdup(iev->name);
			g_ptr_array_add(raw, e);
			off += ev_size;
		}
	}
	dtk_monitor_process_events(monitor, raw);
	g_ptr_array_unref(raw);
	g_object_unref(monitor);
	return G_SOURCE_CONTINUE;
}

static GSourceFuncs dtk_monitor_source_funcs = {
	.prepare = dtk_monitor_source_prepare,
	.check = dtk_monitor_source_check,
	.dispatch = dtk_monitor_source_dispatch,
	.finalize = dtk_monitor_source_finalize,
};

/* ------------------------------------------------------------------ */
/* GFileMonitor implementation                                         */
/* ------------------------------------------------------------------ */

static gboolean dtk_file_monitor_cancel_internal(GFileMonitor *monitor);

static void dtk_monitor_cancellable_cb(gpointer data)
{
	GFileMonitor *monitor = data;
	if (monitor)
		dtk_file_monitor_cancel_internal(monitor);
}

static void g_file_monitor_finalize(GObject *object)
{
	GFileMonitor *monitor = (GFileMonitor *)object;
	GFileMonitorPrivate *priv = monitor ? monitor->priv : NULL;
	if (priv) {
		dtk_file_monitor_cancel_internal(monitor);
		if (priv->cancellable) {
			if (priv->cancellable_hook)
				g_cancellable_disconnect(priv->cancellable, priv->cancellable_hook);
			g_object_unref(priv->cancellable);
		}
		if (priv->file)
			g_object_unref(priv->file);
		g_free(priv->path);
		g_free(priv->watch_dir);
		g_free(priv->basename);
		g_mutex_clear(&priv->lock);
		g_free(priv);
		monitor->priv = NULL;
	}
	G_OBJECT_CLASS(g_file_monitor_parent_class)->finalize(object);
}

static void g_file_monitor_init(GFileMonitor *self)
{
	GFileMonitorPrivate *priv = g_new0(GFileMonitorPrivate, 1);
	g_mutex_init(&priv->lock);
	self->priv = priv;
}

static void g_file_monitor_class_init(GFileMonitorClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_file_monitor_finalize;
	dtk_monitor_changed_signal = g_signal_new("changed", G_TYPE_FILE_MONITOR,
		G_SIGNAL_RUN_LAST, G_STRUCT_OFFSET(GFileMonitorClass, changed),
		NULL, NULL, NULL, G_TYPE_NONE, 3,
		G_TYPE_FILE, G_TYPE_FILE, G_TYPE_FILE_MONITOR_EVENT);
}

gboolean g_file_monitor_cancel(GFileMonitor *monitor)
{
	if (!monitor || !monitor->priv)
		return FALSE;
	return dtk_file_monitor_cancel_internal(monitor);
}

static gboolean dtk_file_monitor_cancel_internal(GFileMonitor *monitor)
{
	if (!monitor || !monitor->priv)
		return FALSE;
	GFileMonitorPrivate *priv = monitor->priv;
	g_mutex_lock(&priv->lock);
	if (priv->cancelled) {
		g_mutex_unlock(&priv->lock);
		return FALSE;
	}
	priv->cancelled = TRUE;
	__atomic_store_n(&priv->cancelled, TRUE, __ATOMIC_RELEASE);
	GSource *src = priv->source;
	priv->source = NULL;
	g_mutex_unlock(&priv->lock);
	if (src) {
		g_source_destroy(src);
		g_source_unref(src);
	}
	return TRUE;
}

gboolean g_file_monitor_is_cancelled(GFileMonitor *monitor)
{
	if (!monitor || !monitor->priv)
		return TRUE;
	return __atomic_load_n(&monitor->priv->cancelled, __ATOMIC_ACQUIRE) != 0;
}

void g_file_monitor_set_rate_limit(GFileMonitor *monitor, gint limit_msecs)
{
	if (!monitor || !monitor->priv)
		return;
	g_mutex_lock(&monitor->priv->lock);
	monitor->priv->rate_limit = limit_msecs > 0 ? limit_msecs : 0;
	g_mutex_unlock(&monitor->priv->lock);
}

void g_file_monitor_emit_event(GFileMonitor *monitor, GFile *child, GFile *other_file,
			       GFileMonitorEvent event_type)
{
	if (!monitor || !monitor->priv)
		return;
	if (!dtk_monitor_changed_signal)
		dtk_monitor_changed_signal = g_signal_lookup("changed", G_TYPE_FILE_MONITOR);
	if (!dtk_monitor_changed_signal)
		return;
	g_signal_emit(monitor, dtk_monitor_changed_signal, 0, child, other_file,
		      (gint)event_type);
}

static void dtk_monitor_set_errno(GError **error, gint errnum, const gchar *prefix)
{
	if (!error || *error)
		return;
	const gchar *str = g_strerror(errnum ? errnum : EIO);
	gchar *msg = g_strdup_printf("%s: %s", prefix, str ? str : "error");
	g_set_error_literal(error, G_IO_ERROR, g_io_error_from_errno(errnum), msg);
	g_free(msg);
}

static GFileMonitor *dtk_file_monitor_create(GFile *file, GFileMonitorFlags flags,
					     GCancellable *cancellable, gboolean is_dir,
					     GError **error)
{
	if (!file) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "File must not be NULL");
		return NULL;
	}
	if (cancellable && g_cancellable_is_cancelled(cancellable)) {
		g_cancellable_set_error_if_cancelled(cancellable, error);
		return NULL;
	}
	gchar *path = g_file_get_path(file);
	if (!path || !*path) {
		g_free(path);
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Only local files can be monitored");
		return NULL;
	}
	gchar *watch_dir = NULL;
	gchar *basename = NULL;
	if (is_dir) {
		struct stat st;
		if (stat(path, &st) != 0) {
			dtk_monitor_set_errno(error, errno, "Failed to monitor directory");
			g_free(path);
			return NULL;
		}
		if (!S_ISDIR(st.st_mode)) {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_DIRECTORY,
						    "Path is not a directory");
			g_free(path);
			return NULL;
		}
		watch_dir = g_strdup(path);
	} else {
		struct stat st;
		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
			/* Explicit file monitor of a directory watches the directory. */
			is_dir = TRUE;
			watch_dir = g_strdup(path);
		} else {
			watch_dir = g_path_get_dirname(path);
			basename = g_path_get_basename(path);
			struct stat dst;
			if (!watch_dir || stat(watch_dir, &dst) != 0 || !S_ISDIR(dst.st_mode)) {
				dtk_monitor_set_errno(error, errno ? errno : ENOTDIR, "Failed to monitor file");
				g_free(path);
				g_free(watch_dir);
				g_free(basename);
				return NULL;
			}
		}
	}
	int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	if (fd < 0) {
		dtk_monitor_set_errno(error, errno, "inotify_init1 failed");
		g_free(path);
		g_free(watch_dir);
		g_free(basename);
		return NULL;
	}
	guint32 mask = IN_CREATE | IN_DELETE | IN_MODIFY | IN_CLOSE_WRITE | IN_ATTRIB |
		       IN_MOVED_FROM | IN_MOVED_TO | IN_DELETE_SELF | IN_MOVE_SELF |
		       IN_UNMOUNT;
	int wd = inotify_add_watch(fd, watch_dir, mask);
	if (wd < 0) {
		dtk_monitor_set_errno(error, errno, "inotify_add_watch failed");
		close(fd);
		g_free(path);
		g_free(watch_dir);
		g_free(basename);
		return NULL;
	}
	GFileMonitor *monitor = g_object_new(G_TYPE_FILE_MONITOR, NULL);
	GFileMonitorPrivate *priv = monitor->priv;
	priv->file = g_object_ref(file);
	priv->path = path;
	priv->watch_dir = watch_dir;
	priv->basename = basename;
	priv->is_dir = is_dir;
	priv->flags = flags;
	priv->rate_limit = 0;
	priv->cancelled = FALSE;
	if (cancellable) {
		priv->cancellable = g_object_ref(cancellable);
		priv->cancellable_hook = g_cancellable_connect(cancellable,
							       G_CALLBACK(dtk_monitor_cancellable_cb),
							       monitor, NULL);
	}
	DTKMonitorSource *src = (DTKMonitorSource *)g_source_new(&dtk_monitor_source_funcs,
								 sizeof(DTKMonitorSource));
	g_weak_ref_init(&src->monitor_weak, monitor);
	src->fd = fd;
	src->tag = g_source_add_unix_fd((GSource *)src, fd, G_IO_IN);
	g_source_set_name((GSource *)src, "GFileMonitor");
	GMainContext *ctx = g_main_context_get_thread_default();
	if (!ctx)
		ctx = g_main_context_default();
	g_source_attach((GSource *)src, ctx);
	priv->source = (GSource *)src;
	return monitor;
}

GFileMonitor *g_file_monitor_file(GFile *file, GFileMonitorFlags flags,
				  GCancellable *cancellable, GError **error)
{
	return dtk_file_monitor_create(file, flags, cancellable, FALSE, error);
}

GFileMonitor *g_file_monitor_directory(GFile *file, GFileMonitorFlags flags,
				       GCancellable *cancellable, GError **error)
{
	return dtk_file_monitor_create(file, flags, cancellable, TRUE, error);
}

GFileMonitor *g_file_monitor(GFile *file, GFileMonitorFlags flags,
			     GCancellable *cancellable, GError **error)
{
	if (!file)
		return NULL;
	gchar *path = g_file_get_path(file);
	gboolean is_dir = FALSE;
	if (path) {
		struct stat st;
		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
			is_dir = TRUE;
		g_free(path);
	}
	return dtk_file_monitor_create(file, flags, cancellable, is_dir, error);
}
