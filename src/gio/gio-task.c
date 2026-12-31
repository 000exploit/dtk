/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO async layer: errors, GCancellable, GAsyncResult and GTask.
 * The GTask ownership and callback delivery model matches upstream GLib:
 * callers own the reference returned by g_task_new() and release it with
 * g_object_unref() after starting or returning the task; completion callbacks
 * are invoked in the GMainContext captured at g_task_new().
 */
#include "gio-private.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Errors                                                              */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-io-error-quark, g_io_error)

GIOErrorEnum g_io_error_from_errno(gint error)
{
	switch (error) {
	case 0: return G_IO_ERROR_FAILED;
	case ENOENT: return G_IO_ERROR_NOT_FOUND;
	case EEXIST: return G_IO_ERROR_EXISTS;
	case EISDIR: return G_IO_ERROR_IS_DIRECTORY;
	case ENOTDIR: return G_IO_ERROR_NOT_DIRECTORY;
	case ENOTEMPTY: return G_IO_ERROR_NOT_EMPTY;
	case EACCES:
	case EPERM: return G_IO_ERROR_PERMISSION_DENIED;
	case ENOSPC:
#ifdef EDQUOT
	case EDQUOT:
#endif
		return G_IO_ERROR_NO_SPACE;
	case EROFS: return G_IO_ERROR_READ_ONLY;
	case EINVAL: return G_IO_ERROR_INVALID_ARGUMENT;
	case ENAMETOOLONG: return G_IO_ERROR_FILENAME_TOO_LONG;
	case ELOOP: return G_IO_ERROR_TOO_MANY_LINKS;
	case EMFILE:
	case ENFILE: return G_IO_ERROR_TOO_MANY_OPEN_FILES;
	case ENODEV:
	case ENXIO: return G_IO_ERROR_NO_SUCH_DEVICE;
	case EOPNOTSUPP:
	case ENOSYS: return G_IO_ERROR_NOT_SUPPORTED;
	case EBUSY: return G_IO_ERROR_BUSY;
	case ETIMEDOUT: return G_IO_ERROR_TIMED_OUT;
#if EWOULDBLOCK != EAGAIN
	case EWOULDBLOCK:
#endif
	case EAGAIN: return G_IO_ERROR_WOULD_BLOCK;
	case EPIPE: return G_IO_ERROR_BROKEN_PIPE;
	case ENOTCONN: return G_IO_ERROR_NOT_CONNECTED;
	case ECONNREFUSED: return G_IO_ERROR_CONNECTION_REFUSED;
	case EHOSTUNREACH: return G_IO_ERROR_HOST_UNREACHABLE;
	case ENETUNREACH: return G_IO_ERROR_NETWORK_UNREACHABLE;
	case EADDRINUSE: return G_IO_ERROR_ADDRESS_IN_USE;
	default: return G_IO_ERROR_FAILED;
	}
}

void dtk_io_set_error(GError **error, gint errnum, const gchar *format, ...)
{
	if (!error || *error)
		return;
	va_list ap;
	va_start(ap, format);
	gchar *prefix = g_strdup_vprintf(format, ap);
	va_end(ap);
	gchar *msg = g_strdup_printf("%s: %s", prefix, g_strerror(errnum));
	g_set_error_literal(error, G_IO_ERROR, g_io_error_from_errno(errnum), msg);
	g_free(msg);
	g_free(prefix);
}

/* ------------------------------------------------------------------ */
/* GCancellable                                                        */
/* ------------------------------------------------------------------ */

typedef struct DTKCancelHook {
	gulong id;
	GCallback callback;
	gpointer data;
	GDestroyNotify destroy;
	struct DTKCancelHook *next;
} DTKCancelHook;

typedef struct DTKCancellablePriv {
	gint cancelled;
	pthread_mutex_t lock;
	DTKCancelHook *hooks;
} DTKCancellablePriv;

G_DEFINE_TYPE(GCancellable, g_cancellable, G_TYPE_OBJECT)

static void g_cancellable_init(GCancellable *self)
{
	DTKCancellablePriv *priv = g_malloc0(sizeof(*priv));
	pthread_mutex_init(&priv->lock, NULL);
	self->priv = priv;
}

static void g_cancellable_finalize(GObject *object)
{
	GCancellable *self = (GCancellable *)object;
	DTKCancellablePriv *priv = self->priv;
	if (priv) {
		DTKCancelHook *h = priv->hooks;
		while (h) {
			DTKCancelHook *next = h->next;
			if (h->destroy)
				h->destroy(h->data);
			g_free(h);
			h = next;
		}
		pthread_mutex_destroy(&priv->lock);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_cancellable_parent_class)->finalize(object);
}

static void g_cancellable_class_init(GCancellableClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS(klass);
	gobject_class->finalize = g_cancellable_finalize;
	g_signal_new("cancelled", G_TYPE_CANCELLABLE,
		     G_SIGNAL_RUN_CLEANUP | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS,
		     0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

GCancellable *g_cancellable_new(void)
{
	return g_object_new(G_TYPE_CANCELLABLE, NULL);
}

gboolean g_cancellable_is_cancelled(GCancellable *cancellable)
{
	if (!cancellable)
		return FALSE;
	DTKCancellablePriv *priv = cancellable->priv;
	return __atomic_load_n(&priv->cancelled, __ATOMIC_ACQUIRE) != 0;
}

gboolean g_cancellable_set_error_if_cancelled(GCancellable *cancellable, GError **error)
{
	if (!g_cancellable_is_cancelled(cancellable))
		return FALSE;
	if (error && !*error)
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CANCELLED,
				    "Operation was cancelled");
	return TRUE;
}

void g_cancellable_cancel(GCancellable *cancellable)
{
	if (!cancellable)
		return;
	DTKCancellablePriv *priv = cancellable->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->cancelled) {
		pthread_mutex_unlock(&priv->lock);
		return;
	}
	__atomic_store_n(&priv->cancelled, 1, __ATOMIC_RELEASE);
	DTKCancelHook *hooks = priv->hooks;
	priv->hooks = NULL;
	pthread_mutex_unlock(&priv->lock);
	while (hooks) {
		DTKCancelHook *next = hooks->next;
		if (hooks->callback)
			((void (*)(gpointer))(gpointer)hooks->callback)(hooks->data);
		if (hooks->destroy)
			hooks->destroy(hooks->data);
		g_free(hooks);
		hooks = next;
	}
	g_object_ref(cancellable);
	g_signal_emit_by_name(cancellable, "cancelled");
	g_object_unref(cancellable);
}

void g_cancellable_reset(GCancellable *cancellable)
{
	if (!cancellable)
		return;
	DTKCancellablePriv *priv = cancellable->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->cancelled) {
		/* recreate lock to reset state cleanly */
		__atomic_store_n(&priv->cancelled, 0, __ATOMIC_RELEASE);
	}
	pthread_mutex_unlock(&priv->lock);
}

gulong g_cancellable_connect(GCancellable *cancellable, GCallback callback, gpointer data,
			     GDestroyNotify data_destroy)
{
	if (!cancellable || !callback)
		return 0;
	DTKCancellablePriv *priv = cancellable->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->cancelled) {
		pthread_mutex_unlock(&priv->lock);
		((void (*)(gpointer))(gpointer)callback)(data);
		if (data_destroy)
			data_destroy(data);
		return 0;
	}
	static gulong next_hook_id = 1;
	DTKCancelHook *h = g_malloc0(sizeof(*h));
	gulong hook_id = 0;
	for (;;) {
		gulong candidate = __atomic_fetch_add(&next_hook_id, 1, __ATOMIC_RELAXED);
		if (!candidate)
			continue;
		gboolean dup = FALSE;
		for (DTKCancelHook *c = priv->hooks; c; c = c->next)
			if (c->id == candidate) {
				dup = TRUE;
				break;
			}
		if (!dup) {
			hook_id = candidate;
			break;
		}
	}
	h->id = hook_id;
	h->callback = callback;
	h->data = data;
	h->destroy = data_destroy;
	h->next = priv->hooks;
	priv->hooks = h;
	gulong id = h->id;
	pthread_mutex_unlock(&priv->lock);
	return id;
}

void g_cancellable_disconnect(GCancellable *cancellable, gulong handler_id)
{
	if (!cancellable || !handler_id)
		return;
	DTKCancellablePriv *priv = cancellable->priv;
	pthread_mutex_lock(&priv->lock);
	DTKCancelHook **pp = &priv->hooks;
	DTKCancelHook *found = NULL;
	while (*pp) {
		if ((*pp)->id == handler_id) {
			found = *pp;
			*pp = found->next;
			break;
		}
		pp = &(*pp)->next;
	}
	pthread_mutex_unlock(&priv->lock);
	if (found) {
		if (found->destroy)
			found->destroy(found->data);
		g_free(found);
	}
}

typedef struct DTKCancelStack {
	GCancellable *cancellable;
	struct DTKCancelStack *prev;
} DTKCancelStack;
static __thread DTKCancelStack *dtk_cancel_stack;

GCancellable *g_cancellable_get_current(void)
{
	if (!dtk_cancel_stack)
		return NULL;
	return g_object_ref(dtk_cancel_stack->cancellable);
}

void g_cancellable_push_current(GCancellable *cancellable)
{
	if (!cancellable)
		return;
	DTKCancelStack *node = g_malloc(sizeof(*node));
	node->cancellable = g_object_ref(cancellable);
	node->prev = dtk_cancel_stack;
	dtk_cancel_stack = node;
}

void g_cancellable_pop_current(GCancellable *cancellable)
{
	if (!dtk_cancel_stack || dtk_cancel_stack->cancellable != cancellable)
		return;
	DTKCancelStack *node = dtk_cancel_stack;
	dtk_cancel_stack = node->prev;
	g_object_unref(node->cancellable);
	g_free(node);
}

/* ------------------------------------------------------------------ */
/* GAsyncResult / GTask                                                */
/* ------------------------------------------------------------------ */

typedef struct DTKTaskPriv {
	gpointer source_object;
	GCancellable *cancellable;
	GMainContext *context;
	GAsyncReadyCallback callback;
	gpointer callback_data;
	gpointer task_data;
	GDestroyNotify task_data_destroy;
	gpointer result;
	GDestroyNotify result_destroy;
	gboolean result_is_pointer;
	gboolean bool_result;
	gssize int_result;
	GError *error;
	gboolean completed;
	gboolean had_error;
	gpointer source_tag;
	gchar *name;
	gboolean name_owned;
	gint priority;
	gboolean check_cancellable;
	gboolean return_on_cancel;
	gboolean synchronous;
	pthread_mutex_t lock;
} DTKTaskPriv;

static inline DTKTaskPriv *dtk_task_priv(GTask *task)
{
	return (DTKTaskPriv *)task->priv;
}

GType g_async_result_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter(&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_INTERFACE, "GAsyncResult",
							sizeof(GAsyncResultIface), NULL, 0,
							NULL, 0);
		g_type_interface_add_prerequisite(t, G_TYPE_OBJECT);
		g_once_init_leave(&type_id, (gsize)(t));
	}
	return (GType)type_id;
}

static gpointer dtk_task_get_user_data(GAsyncResult *res);
static GObject *dtk_task_get_source_object(GAsyncResult *res);
static gboolean dtk_task_is_tagged(GAsyncResult *res, gpointer source_tag);
static void dtk_task_async_result_iface_init(GAsyncResultIface *iface)
{
	iface->get_user_data = dtk_task_get_user_data;
	iface->get_source_object = dtk_task_get_source_object;
	iface->is_tagged = dtk_task_is_tagged;
}

G_DEFINE_TYPE_WITH_CODE(GTask, g_task, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ASYNC_RESULT, dtk_task_async_result_iface_init))

static void g_task_init(GTask *self)
{
	DTKTaskPriv *priv = g_malloc0(sizeof(*priv));
	pthread_mutex_init(&priv->lock, NULL);
	priv->check_cancellable = TRUE;
	priv->priority = G_IO_PRIORITY_DEFAULT;
	self->priv = priv;
}

static void g_task_finalize(GObject *object)
{
	GTask *self = (GTask *)object;
	DTKTaskPriv *priv = self->priv;
	if (priv) {
		if (priv->task_data_destroy && priv->task_data)
			priv->task_data_destroy(priv->task_data);
		if (priv->result_destroy && priv->result)
			priv->result_destroy(priv->result);
		if (priv->error)
			g_error_free(priv->error);
		if (priv->source_object && G_IS_OBJECT(priv->source_object))
			g_object_unref(priv->source_object);
		if (priv->cancellable)
			g_object_unref(priv->cancellable);
		if (priv->context)
			g_main_context_unref(priv->context);
		if (priv->name_owned)
			g_free(priv->name);
		pthread_mutex_destroy(&priv->lock);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_task_parent_class)->finalize(object);
}

static void g_task_class_init(GTaskClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = g_task_finalize;
}

static gboolean dtk_task_complete_cb(gpointer data)
{
	GTask *task = data;
	DTKTaskPriv *priv = task->priv;
	GAsyncReadyCallback cb = priv->callback;
	gpointer callback_data = priv->callback_data;
	gpointer source_object = priv->source_object;
	priv->callback = NULL;
	if (cb)
		cb((GObject *)source_object, (GAsyncResult *)task, callback_data);
	return G_SOURCE_REMOVE;
}

static void dtk_task_queue_completion(GTask *task)
{
	DTKTaskPriv *priv = task->priv;
	if (priv->synchronous)
		return;
	GMainContext *ctx = priv->context ? priv->context : g_main_context_default();
	/* Always deliver completion through an idle source on the captured
	 * context; never run the callback inline in a worker thread even when
	 * the context happens to be unowned at that moment. */
	GSource *source = g_idle_source_new();
	g_source_set_priority(source, priv->priority);
	g_source_set_callback(source, dtk_task_complete_cb, g_object_ref(task),
			      g_object_unref);
	g_source_attach(source, ctx);
	g_source_unref(source);
}

GTask *g_task_new(gpointer source_object, GCancellable *cancellable,
		  GAsyncReadyCallback callback, gpointer callback_data)
{
	if (source_object && !G_IS_OBJECT(source_object)) {
		g_warning("g_task_new: source_object is not a GObject");
		source_object = NULL;
	}
	GTask *task = g_object_new(G_TYPE_TASK, NULL);
	DTKTaskPriv *priv = task->priv;
	priv->source_object = source_object;
	if (source_object)
		g_object_ref(source_object);
	priv->cancellable = cancellable ? g_object_ref(cancellable) : NULL;
	priv->context = g_main_context_ref_thread_default();
	priv->callback = callback;
	priv->callback_data = callback_data;
	return task;
}

void g_task_report_error(gpointer source_object, GAsyncReadyCallback callback,
			 gpointer callback_data, gpointer source_tag, GError *error)
{
	GTask *task = g_task_new(source_object, NULL, callback, callback_data);
	g_task_set_source_tag(task, source_tag);
	g_task_return_error(task, error);
	g_object_unref(task);
}

void g_task_report_new_error(gpointer source_object, GAsyncReadyCallback callback,
			     gpointer callback_data, gpointer source_tag, GQuark domain,
			     gint code, const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	GError *error = g_error_new_valist(domain, code, format, ap);
	va_end(ap);
	g_task_report_error(source_object, callback, callback_data, source_tag, error);
}

void g_task_set_task_data(GTask *task, gpointer task_data, GDestroyNotify task_data_destroy)
{
	if (!task)
		return;
	DTKTaskPriv *priv = task->priv;
	gpointer old_data;
	GDestroyNotify old_destroy;
	pthread_mutex_lock(&priv->lock);
	old_data = priv->task_data;
	old_destroy = priv->task_data_destroy;
	priv->task_data = task_data;
	priv->task_data_destroy = task_data_destroy;
	pthread_mutex_unlock(&priv->lock);
	if (old_destroy && old_data)
		old_destroy(old_data);
}

gpointer g_task_get_task_data(GTask *task)
{
	return task ? dtk_task_priv(task)->task_data : NULL;
}

void g_task_set_priority(GTask *task, gint priority)
{
	if (task)
		dtk_task_priv(task)->priority = priority;
}

gint g_task_get_priority(GTask *task)
{
	return task ? dtk_task_priv(task)->priority : G_IO_PRIORITY_DEFAULT;
}

void g_task_set_check_cancellable(GTask *task, gboolean check_cancellable)
{
	if (task)
		dtk_task_priv(task)->check_cancellable = check_cancellable ? TRUE : FALSE;
}

gboolean g_task_set_return_on_cancel(GTask *task, gboolean return_on_cancel)
{
	if (!task)
		return FALSE;
	DTKTaskPriv *priv = dtk_task_priv(task);
	pthread_mutex_lock(&priv->lock);
	if (priv->completed || priv->had_error ||
	    (priv->cancellable && g_cancellable_is_cancelled(priv->cancellable) &&
	     !priv->return_on_cancel)) {
		pthread_mutex_unlock(&priv->lock);
		return FALSE;
	}
	priv->return_on_cancel = return_on_cancel ? TRUE : FALSE;
	pthread_mutex_unlock(&priv->lock);
	return TRUE;
}

gboolean g_task_get_return_on_cancel(GTask *task)
{
	if (!task)
		return FALSE;
	return dtk_task_priv(task)->return_on_cancel;
}

gboolean g_task_get_check_cancellable(GTask *task)
{
	return task ? dtk_task_priv(task)->check_cancellable : FALSE;
}

void g_task_set_source_tag(GTask *task, gpointer source_tag)
{
	if (task)
		dtk_task_priv(task)->source_tag = source_tag;
}

gpointer g_task_get_source_tag(GTask *task)
{
	return task ? dtk_task_priv(task)->source_tag : NULL;
}

void g_task_set_name(GTask *task, const gchar *name)
{
	if (!task)
		return;
	DTKTaskPriv *priv = task->priv;
	if (priv->name_owned)
		g_free(priv->name);
	priv->name = g_strdup(name);
	priv->name_owned = TRUE;
}

void g_task_set_static_name(GTask *task, const gchar *name)
{
	if (!task)
		return;
	DTKTaskPriv *priv = task->priv;
	if (priv->name_owned)
		g_free(priv->name);
	priv->name = (gchar *)name;
	priv->name_owned = FALSE;
}

const gchar *g_task_get_name(GTask *task)
{
	return task ? dtk_task_priv(task)->name : NULL;
}

gpointer g_task_get_source_object(GTask *task)
{
	return task ? dtk_task_priv(task)->source_object : NULL;
}

GMainContext *g_task_get_context(GTask *task)
{
	return task ? dtk_task_priv(task)->context : NULL;
}

GCancellable *g_task_get_cancellable(GTask *task)
{
	return task ? dtk_task_priv(task)->cancellable : NULL;
}

gboolean g_task_is_valid(gpointer result, gpointer source_object)
{
	if (!result || !G_IS_TASK(result))
		return FALSE;
	GTask *task = result;
	if (source_object && dtk_task_priv(task)->source_object != source_object)
		return FALSE;
	return TRUE;
}

static void dtk_task_finish_error_common(GTask *task, GError *error)
{
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->completed) {
		pthread_mutex_unlock(&priv->lock);
		if (error)
			g_error_free(error);
		return;
	}
	priv->completed = TRUE;
	priv->had_error = TRUE;
	priv->error = error;
	pthread_mutex_unlock(&priv->lock);
	dtk_task_queue_completion(task);
}

void g_task_return_error(GTask *task, GError *error)
{
	if (!task) {
		if (error)
			g_error_free(error);
		return;
	}
	dtk_task_finish_error_common(task, error);
}

void g_task_return_new_error_literal(GTask *task, GQuark domain, gint code,
				     const char *message)
{
	g_task_return_error(task, g_error_new_literal(domain, code, message));
}

void g_task_return_new_error(GTask *task, GQuark domain, gint code, const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	GError *error = g_error_new_valist(domain, code, format, ap);
	va_end(ap);
	g_task_return_error(task, error);
}

void g_task_return_prefixed_error(GTask *task, GError *error, const char *format, ...)
{
	if (error) {
		va_list ap;
		va_start(ap, format);
		gchar *prefix = g_strdup_vprintf(format, ap);
		va_end(ap);
		gchar *msg = g_strconcat(prefix, error->message, NULL);
		g_free(prefix);
		g_free(error->message);
		error->message = msg;
	}
	g_task_return_error(task, error);
}

static gboolean dtk_task_precheck_cancel(GTask *task)
{
	DTKTaskPriv *priv = task->priv;
	if (!priv->check_cancellable || !priv->cancellable)
		return FALSE;
	if (!g_cancellable_is_cancelled(priv->cancellable))
		return FALSE;
	/* Completed already or not, return cancellation error. */
	dtk_task_finish_error_common(task, g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CANCELLED,
							       "Operation was cancelled"));
	return TRUE;
}

void g_task_return_pointer(GTask *task, gpointer result, GDestroyNotify result_destroy)
{
	if (!task) {
		if (result_destroy && result)
			result_destroy(result);
		return;
	}
	if (dtk_task_precheck_cancel(task)) {
		if (result_destroy && result)
			result_destroy(result);
		return;
	}
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->completed) {
		pthread_mutex_unlock(&priv->lock);
		if (result_destroy && result)
			result_destroy(result);
		return;
	}
	priv->completed = TRUE;
	priv->had_error = FALSE;
	priv->result = result;
	priv->result_destroy = result_destroy;
	priv->result_is_pointer = TRUE;
	pthread_mutex_unlock(&priv->lock);
	dtk_task_queue_completion(task);
}

void g_task_return_boolean(GTask *task, gboolean result)
{
	if (!task)
		return;
	if (dtk_task_precheck_cancel(task))
		return;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->completed) {
		pthread_mutex_unlock(&priv->lock);
		return;
	}
	priv->completed = TRUE;
	priv->had_error = FALSE;
	priv->bool_result = result ? TRUE : FALSE;
	priv->result_is_pointer = FALSE;
	pthread_mutex_unlock(&priv->lock);
	dtk_task_queue_completion(task);
}

void g_task_return_int(GTask *task, gssize result)
{
	if (!task)
		return;
	if (dtk_task_precheck_cancel(task))
		return;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (priv->completed) {
		pthread_mutex_unlock(&priv->lock);
		return;
	}
	priv->completed = TRUE;
	priv->had_error = FALSE;
	priv->int_result = result;
	priv->result_is_pointer = FALSE;
	pthread_mutex_unlock(&priv->lock);
	dtk_task_queue_completion(task);
}

gboolean g_task_return_error_if_cancelled(GTask *task)
{
	if (!task)
		return FALSE;
	DTKTaskPriv *priv = task->priv;
	if (!priv->cancellable || !g_cancellable_is_cancelled(priv->cancellable))
		return FALSE;
	dtk_task_finish_error_common(task, g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CANCELLED,
							       "Operation was cancelled"));
	return TRUE;
}

gboolean g_task_had_error(GTask *task)
{
	if (!task)
		return FALSE;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	gboolean had = priv->had_error;
	pthread_mutex_unlock(&priv->lock);
	return had;
}

gboolean g_task_get_completed(GTask *task)
{
	if (!task)
		return FALSE;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	gboolean completed = priv->completed;
	pthread_mutex_unlock(&priv->lock);
	return completed;
}

static gboolean dtk_task_propagate_error_locked(DTKTaskPriv *priv, GError **error)
{
	if (!priv->had_error)
		return FALSE;
	if (error) {
		if (*error == NULL)
			*error = priv->error;
		else
			g_error_free(priv->error);
	} else {
		g_error_free(priv->error);
	}
	priv->error = NULL;
	return TRUE;
}

gssize g_task_propagate_int(GTask *task, GError **error)
{
	if (!task)
		return -1;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (dtk_task_propagate_error_locked(priv, error)) {
		pthread_mutex_unlock(&priv->lock);
		return -1;
	}
	gssize result = priv->int_result;
	pthread_mutex_unlock(&priv->lock);
	return result;
}

gboolean g_task_propagate_boolean(GTask *task, GError **error)
{
	if (!task)
		return FALSE;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (dtk_task_propagate_error_locked(priv, error)) {
		pthread_mutex_unlock(&priv->lock);
		return FALSE;
	}
	gboolean result = priv->bool_result;
	pthread_mutex_unlock(&priv->lock);
	return result;
}

gpointer g_task_propagate_pointer(GTask *task, GError **error)
{
	if (!task)
		return NULL;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (dtk_task_propagate_error_locked(priv, error)) {
		pthread_mutex_unlock(&priv->lock);
		return NULL;
	}
	gpointer result = priv->result;
	priv->result = NULL;
	priv->result_destroy = NULL;
	pthread_mutex_unlock(&priv->lock);
	return result;
}

/* Thread runner */
typedef struct DTKTaskThreadArg {
	GTask *task;
	GTaskThreadFunc func;
} DTKTaskThreadArg;

static void *dtk_task_worker(void *data)
{
	DTKTaskThreadArg *arg = data;
	GTask *task = arg->task;
	GTaskThreadFunc func = arg->func;
	g_free(arg);
	DTKTaskPriv *priv = task->priv;
	func(task, priv->source_object, priv->task_data, priv->cancellable);
	pthread_mutex_lock(&priv->lock);
	gboolean done = priv->completed;
	pthread_mutex_unlock(&priv->lock);
	if (!done)
		g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_FAILED,
						"Task did not return a result");
	g_object_unref(task); /* worker reference */
	return NULL;
}

void g_task_run_in_thread(GTask *task, GTaskThreadFunc task_func)
{
	if (!task || !task_func)
		return;
	DTKTaskThreadArg *arg = g_malloc(sizeof(*arg));
	arg->task = g_object_ref(task);
	arg->func = task_func;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	pthread_t tid;
	int rc = pthread_create(&tid, &attr, dtk_task_worker, arg);
	pthread_attr_destroy(&attr);
	if (rc != 0) {
		g_object_unref(arg->task);
		g_free(arg);
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED,
					"Failed to start worker thread");
	}
}

void g_task_run_in_thread_sync(GTask *task, GTaskThreadFunc task_func)
{
	if (!task || !task_func)
		return;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	priv->synchronous = TRUE;
	pthread_mutex_unlock(&priv->lock);
	task_func(task, priv->source_object, priv->task_data, priv->cancellable);
	pthread_mutex_lock(&priv->lock);
	gboolean done = priv->completed;
	pthread_mutex_unlock(&priv->lock);
	if (!done)
		g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_FAILED,
						"Task did not return a result");
}

/* GAsyncResult accessors (implemented on GTask via GAsyncResult interface) */
static gpointer dtk_task_get_user_data(GAsyncResult *res)
{
	GTask *task = (GTask *)res;
	DTKTaskPriv *priv = task ? dtk_task_priv(task) : NULL;
	return priv ? priv->callback_data : NULL;
}

static GObject *dtk_task_get_source_object(GAsyncResult *res)
{
	GTask *task = (GTask *)res;
	DTKTaskPriv *priv = task ? dtk_task_priv(task) : NULL;
	if (!priv || !priv->source_object)
		return NULL;
	return G_IS_OBJECT(priv->source_object) ? g_object_ref(priv->source_object) : NULL;
}

static gboolean dtk_task_is_tagged(GAsyncResult *res, gpointer source_tag)
{
	GTask *task = (GTask *)res;
	DTKTaskPriv *priv = task ? dtk_task_priv(task) : NULL;
	return priv && priv->source_tag == source_tag;
}

gpointer g_async_result_get_user_data(GAsyncResult *res)
{
	if (!res || !G_IS_ASYNC_RESULT(res))
		return NULL;
	GAsyncResultIface *iface = G_ASYNC_RESULT_GET_IFACE(res);
	return (iface && iface->get_user_data) ? iface->get_user_data(res) : NULL;
}

GObject *g_async_result_get_source_object(GAsyncResult *res)
{
	if (!res || !G_IS_ASYNC_RESULT(res))
		return NULL;
	GAsyncResultIface *iface = G_ASYNC_RESULT_GET_IFACE(res);
	return (iface && iface->get_source_object) ? iface->get_source_object(res) : NULL;
}

gboolean g_async_result_is_tagged(GAsyncResult *res, gpointer source_tag)
{
	if (!res || !G_IS_ASYNC_RESULT(res))
		return FALSE;
	GAsyncResultIface *iface = G_ASYNC_RESULT_GET_IFACE(res);
	if (iface && iface->is_tagged)
		return iface->is_tagged(res, source_tag);
	return FALSE;
}

gboolean g_async_result_legacy_propagate_error(GAsyncResult *res, GError **error)
{
	if (!res || !G_IS_TASK(res))
		return FALSE;
	GTask *task = (GTask *)res;
	DTKTaskPriv *priv = task->priv;
	pthread_mutex_lock(&priv->lock);
	if (!priv->had_error) {
		pthread_mutex_unlock(&priv->lock);
		return FALSE;
	}
	gboolean had = dtk_task_propagate_error_locked(priv, error);
	pthread_mutex_unlock(&priv->lock);
	return had;
}
