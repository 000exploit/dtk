/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib main loop: GMainContext/GMainLoop/GSource.
 *
 * Uses a recursive per-context mutex, an eventfd (or pipe fallback) for
 * cross-thread wakeups, and ppoll() so waiting is interruptible by signals.
 * Ideas adapted from the tester's core/async.c, rewritten for standard
 * GLib GSource/GMainLoop semantics.
 */
#include <glib.h>
#include "dtk-profiler.h"

#include <errno.h>
#include <inttypes.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>

struct _GMainContext {
	pthread_mutex_t lock;
	pthread_mutex_t owner_lock;
	pthread_cond_t owner_cond;
	gint ref_count;
	gboolean is_default;
	pthread_t owner_thread;
	gint owner_count;
	GSource *sources;
	guint n_sources;
	guint next_source_id;
	gint64 last_timeout_us;
	gint last_priority;
	gboolean prepared;
	gint in_check_or_prepare;
	gint dispatch_depth;
	int wake_fd;
	int wake_write_fd;
	gboolean wake_eventfd;
};

static GMainContext dtk_default_context;
static pthread_once_t dtk_default_once = PTHREAD_ONCE_INIT;
static GMainContext *dtk_default_ptr;

static void dtk_source_notify_destroy(GSource *source);
static gboolean dtk_context_acquire_locked(GMainContext *ctx);
static void dtk_context_release_locked(GMainContext *ctx);
static gboolean dtk_context_wait_ownership(GMainContext *ctx);
static void dtk_context_signal_owners(GMainContext *ctx);
static GSList *dtk_source_children(GSource *source)
{
	return source ? (GSList *)source->__reserved[1] : NULL;
}

static GMainContext *dtk_resolve_context(GMainContext *context)
{
	return context ? context : g_main_context_default();
}

static void dtk_context_init_struct(GMainContext *ctx, gboolean is_default)
{
	memset(ctx, 0, sizeof(*ctx));
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&ctx->lock, &attr);
	pthread_mutexattr_destroy(&attr);
	ctx->ref_count = 1;
	ctx->is_default = is_default;
	ctx->owner_count = 0;
	pthread_mutex_init(&ctx->owner_lock, NULL);
	pthread_cond_init(&ctx->owner_cond, NULL);
	ctx->wake_fd = -1;
	ctx->wake_write_fd = -1;
	ctx->last_timeout_us = -1;

	int fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
	if (fd >= 0) {
		ctx->wake_fd = fd;
		ctx->wake_write_fd = fd;
		ctx->wake_eventfd = TRUE;
	} else {
		int p[2];
		if (pipe2(p, O_NONBLOCK | O_CLOEXEC) == 0) {
			ctx->wake_fd = p[0];
			ctx->wake_write_fd = p[1];
			ctx->wake_eventfd = FALSE;
		}
	}
}

static void dtk_default_init(void)
{
	dtk_context_init_struct(&dtk_default_context, TRUE);
	dtk_default_ptr = &dtk_default_context;
}

GMainContext *g_main_context_default(void)
{
	pthread_once(&dtk_default_once, dtk_default_init);
	return dtk_default_ptr;
}

static void dtk_context_wake_locked(GMainContext *ctx)
{
	if (ctx->wake_write_fd < 0)
		return;
	if (ctx->wake_eventfd) {
		guint64 one = 1;
		ssize_t n = write(ctx->wake_write_fd, &one, sizeof(one));
		(void)n;
	} else {
		char b = 1;
		ssize_t n = write(ctx->wake_write_fd, &b, 1);
		(void)n;
	}
}

static void dtk_context_drain_wakeup(GMainContext *ctx)
{
	if (ctx->wake_fd < 0)
		return;
	if (ctx->wake_eventfd) {
		guint64 v;
		while (read(ctx->wake_fd, &v, sizeof(v)) == sizeof(v))
			;
	} else {
		char buf[64];
		while (read(ctx->wake_fd, buf, sizeof(buf)) > 0)
			;
	}
}

GMainContext *g_main_context_new(void)
{
	GMainContext *ctx = g_malloc0(sizeof(*ctx));
	dtk_context_init_struct(ctx, FALSE);
	return ctx;
}

GMainContext *g_main_context_ref(GMainContext *context)
{
	if (!context)
		return NULL;
	gint old = __atomic_load_n(&context->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_main_context_ref: ref_count <= 0");
			return context;
		}
		if (old == G_MAXINT) {
			g_warning("g_main_context_ref: ref_count overflow");
			return context;
		}
		if (__atomic_compare_exchange_n(&context->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return context;
	}
}

void g_main_context_unref(GMainContext *context)
{
	if (!context || context->is_default)
		return;
	gint old = __atomic_load_n(&context->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_main_context_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&context->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old != 1)
				return;
			break;
		}
	}
	{
		pthread_mutex_lock(&context->lock);
		while (context->sources) {
			GSource *s = context->sources;
			context->sources = s->next;
			s->in_context = FALSE;
			s->next = s->prev = NULL;
			s->context = NULL;
			s->destroyed = TRUE;
			pthread_mutex_unlock(&context->lock);
			dtk_source_notify_destroy(s);
			g_source_unref(s); /* context's ref */
			pthread_mutex_lock(&context->lock);
		}
		pthread_mutex_unlock(&context->lock);
		if (context->wake_write_fd >= 0 && context->wake_write_fd != context->wake_fd)
			close(context->wake_write_fd);
		if (context->wake_fd >= 0)
			close(context->wake_fd);
		pthread_cond_destroy(&context->owner_cond);
		pthread_mutex_destroy(&context->owner_lock);
		pthread_mutex_destroy(&context->lock);
		g_free(context);
	}
}

/* ------------------------------------------------------------------ */
/* Sources                                                             */
/* ------------------------------------------------------------------ */

static void dtk_source_notify_destroy(GSource *source)
{
	GDestroyNotify notify = NULL;
	gpointer data = NULL;
	/* A dispatch callback may destroy its own source (e.g. remove a
	 * timeout from inside the timeout callback).  Upstream GLib keeps the
	 * callback data referenced until the dispatch finishes, so defer the
	 * destroy notifier until the source is no longer dispatching. */
	if (source->dispatching > 0)
		return;
	if (!source->callback_destroyed) {
		notify = source->callback_destroy;
		data = source->callback_user_data;
		source->callback_destroyed = TRUE;
		source->callback_destroy = NULL;
		source->callback = NULL;
		source->callback_user_data = NULL;
	}
	if (notify)
		notify(data);
}

static gboolean dtk_source_ref_alive(GSource *source)
{
	if (!source)
		return FALSE;
	guint old = __atomic_load_n(&source->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old == 0 || old == G_MAXUINT) {
			if (old == 0)
				g_warning("%s: ref_count == 0", G_STRFUNC);
			else
				g_warning("%s: ref_count overflow", G_STRFUNC);
			return FALSE;
		}
		if (__atomic_compare_exchange_n(&source->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return TRUE;
	}
}

static void dtk_source_finalize(GSource *source)
{
	/* If still attached (invalid double unref), unlink without touching
	 * the source refcount again. */
	if (source->in_context && source->context) {
		GMainContext *ctx = source->context;
		pthread_mutex_lock(&ctx->lock);
		if (source->in_context) {
			if (source->prev)
				source->prev->next = source->next;
			else if (ctx->sources == source)
				ctx->sources = source->next;
			if (source->next)
				source->next->prev = source->prev;
			source->prev = source->next = NULL;
			source->in_context = FALSE;
			if (ctx->n_sources > 0)
				ctx->n_sources--;
		}
		dtk_context_wake_locked(ctx);
		pthread_mutex_unlock(&ctx->lock);
		source->context = NULL;
		source->destroyed = TRUE;
	}
	dtk_source_notify_destroy(source);
	if (source->source_funcs && source->source_funcs->finalize)
		source->source_funcs->finalize(source);
	if (source->poll_fds) {
		g_slist_free(source->poll_fds);
		source->poll_fds = NULL;
	}
	GSList *owned = source->__reserved[0];
	for (GSList *l = owned; l; l = l->next)
		g_free(l->data);
	g_slist_free(owned);
	source->__reserved[0] = NULL;
	GSList *children = (GSList *)source->__reserved[1];
	source->__reserved[1] = NULL;
	for (GSList *l = children; l; l = l->next) {
		GSource *child = l->data;
		if (child->parent_source == source)
			child->parent_source = NULL;
		child->context = NULL;
		g_source_unref(child);
	}
	g_slist_free(children);
	g_free(source->name);
	g_free(source);
}

GSource *g_source_new(GSourceFuncs *source_funcs, guint struct_size)
{
	if (struct_size < sizeof(GSource))
		struct_size = sizeof(GSource);
	GSource *source = g_malloc0(struct_size);
	source->source_funcs = source_funcs;
	source->ref_count = 1;
	source->priority = G_PRIORITY_DEFAULT;
	source->ready_time = -1;
	return source;
}

GSource *g_source_ref(GSource *source)
{
	if (!source)
		return NULL;
	(void)dtk_source_ref_alive(source);
	return source;
}

void g_source_unref(GSource *source)
{
	if (!source)
		return;
	guint old = __atomic_load_n(&source->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old == 0) {
			g_warning("g_source_unref: ref_count == 0");
			return;
		}
		if (__atomic_compare_exchange_n(&source->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1)
				dtk_source_finalize(source);
			return;
		}
	}
}

guint g_source_attach(GSource *source, GMainContext *context)
{
	if (!source)
		return 0;
	GMainContext *ctx = dtk_resolve_context(context);
	pthread_mutex_lock(&ctx->lock);
	if (source->destroyed) {
		pthread_mutex_unlock(&ctx->lock);
		return 0;
	}
	if (source->in_context) {
		pthread_mutex_unlock(&ctx->lock);
		return source->source_id;
	}
	if (!dtk_source_ref_alive(source)) {
		pthread_mutex_unlock(&ctx->lock);
		return 0;
	}
	guint id;
	do {
		id = ++ctx->next_source_id;
		if (id == 0)
			id = ++ctx->next_source_id;
	} while (g_main_context_find_source_by_id(ctx, id) != NULL);
	source->source_id = id;
	/* The context owns a reference to the source while attached; the
	 * source only keeps a borrowed pointer so contexts and attached
	 * sources do not form a reference cycle. */
	source->context = ctx;
	source->in_context = TRUE;
	source->prev = NULL;
	source->next = ctx->sources;
	if (ctx->sources)
		ctx->sources->prev = source;
	ctx->sources = source;
	ctx->n_sources++;
	for (GSList *l = dtk_source_children(source); l; l = l->next) {
		GSource *child = l->data;
		if (child && !child->in_context && !child->destroyed)
			g_source_attach(child, ctx);
	}
	/* g_source_ref_alive above took the context's reference. */
	dtk_context_wake_locked(ctx);
	pthread_mutex_unlock(&ctx->lock);
	return id;
}

void g_source_destroy(GSource *source)
{
	if (!source)
		return;
	if (!dtk_source_ref_alive(source)) {
		g_warning("g_source_destroy: source has ref_count 0");
		return;
	}
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	gboolean first_destroy = FALSE;
	if (!source->destroyed) {
		source->destroyed = TRUE;
		first_destroy = TRUE;
		if (source->in_context && ctx) {
			if (source->prev)
				source->prev->next = source->next;
			else if (ctx->sources == source)
				ctx->sources = source->next;
			if (source->next)
				source->next->prev = source->prev;
			source->prev = source->next = NULL;
			source->in_context = FALSE;
			if (ctx->n_sources > 0)
				ctx->n_sources--;
		}
	}
	GMainContext *drop_ctx = source->context;
	source->context = NULL;
	if (drop_ctx) {
		dtk_context_wake_locked(drop_ctx);
		dtk_context_signal_owners(drop_ctx);
	}
	if (first_destroy)
		dtk_source_notify_destroy(source);
	if (drop_ctx)
		pthread_mutex_unlock(&drop_ctx->lock);
	/* Destroy child sources when their parent is destroyed. */
	GSList *children = dtk_source_children(source);
	while (children) {
		GSource *child = children->data;
		source->__reserved[1] = children = g_slist_delete_link(children, children);
		if (child->parent_source == source)
			child->parent_source = NULL;
		if (child->context || child->in_context)
			g_source_destroy(child);
		g_source_unref(child);
	}
	if (drop_ctx)
		g_source_unref(source); /* context's reference */
	g_source_unref(source); /* temporary reference */
}

void g_source_set_priority(GSource *source, gint priority)
{
	if (!source)
		return;
	if (source->parent_source) {
		g_warning("g_source_set_priority: source is a child source");
		return;
	}
	if (source->context) {
		GMainContext *ctx = source->context;
		pthread_mutex_lock(&ctx->lock);
		source->priority = priority;
		dtk_context_wake_locked(ctx);
		pthread_mutex_unlock(&ctx->lock);
	} else {
		source->priority = priority;
	}
}

gint g_source_get_priority(GSource *source)
{
	return source ? source->priority : 0;
}

void g_source_set_can_recurse(GSource *source, gboolean can_recurse)
{
	if (!source)
		return;
	source->can_recurse = can_recurse ? TRUE : FALSE;
}

gboolean g_source_get_can_recurse(GSource *source)
{
	return source ? source->can_recurse : FALSE;
}

guint g_source_get_id(GSource *source)
{
	return source ? source->source_id : 0;
}

GMainContext *g_source_get_context(GSource *source)
{
	return source ? source->context : NULL;
}

void g_source_set_callback(GSource *source, GSourceFunc func, gpointer data,
			   GDestroyNotify notify)
{
	if (!source)
		return;
	if (source->callback_destroy)
		dtk_source_notify_destroy(source);
	source->callback_destroyed = FALSE;
	source->callback = func;
	source->callback_user_data = data;
	source->callback_destroy = notify;
}

gboolean g_source_is_destroyed(GSource *source)
{
	return source ? source->destroyed : TRUE;
}

static gboolean dtk_dummy_source_callback(gpointer user_data)
{
	(void)user_data;
	return TRUE;
}

void g_source_set_dummy_callback(GSource *source)
{
	if (!source)
		return;
	g_source_set_callback(source, dtk_dummy_source_callback, NULL, NULL);
}

void g_source_set_static_name(GSource *source, const gchar *name)
{
	if (!source)
		return;
	g_free(source->name);
	source->name = name ? g_strdup(name) : NULL;
}

void g_source_add_child_source(GSource *source, GSource *child_source)
{
	if (!source || !child_source || source == child_source ||
	    child_source->parent_source || child_source->in_context) {
		g_warning("g_source_add_child_source: invalid arguments");
		return;
	}
	g_source_ref(child_source);
	GSList *children = dtk_source_children(source);
	children = g_slist_prepend(children, child_source);
	source->__reserved[1] = children;
	child_source->parent_source = source;
	child_source->priority = source->priority;
	child_source->can_recurse = source->can_recurse;
	if (source->context)
		g_source_attach(child_source, source->context);
}

void g_source_remove_child_source(GSource *source, GSource *child_source)
{
	if (!source || !child_source)
		return;
	GSList *children = dtk_source_children(source);
	if (!g_slist_find(children, child_source))
		return;
	source->__reserved[1] = g_slist_remove(children, child_source);
	if (child_source->parent_source == source)
		child_source->parent_source = NULL;
	if (child_source->in_context || child_source->context)
		g_source_destroy(child_source);
	g_source_unref(child_source);
}

void g_source_set_name(GSource *source, const gchar *name)
{
	if (!source)
		return;
	g_free(source->name);
	source->name = g_strdup(name);
}

const gchar *g_source_get_name(GSource *source)
{
	return source ? source->name : NULL;
}

void g_source_set_name_by_id(guint tag, const gchar *name)
{
	GSource *s = g_main_context_find_source_by_id(g_main_context_default(), tag);
	if (s)
		g_source_set_name(s, name);
}

void g_source_set_ready_time(GSource *source, gint64 ready_time)
{
	if (!source || source->destroyed)
		return;
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	source->ready_time = ready_time;
	if (ctx)
		dtk_context_wake_locked(ctx);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
}

gint64 g_source_get_ready_time(GSource *source)
{
	return source ? source->ready_time : -1;
}

void g_source_set_ready_time_ns(GSource *source, guint64 ready_time_ns)
{
	if (!source || source->destroyed)
		return;
	gint64 us = ready_time_ns == 0 ? 0 : (gint64)(ready_time_ns / 1000);
	g_source_set_ready_time(source, us);
}

void g_source_clear_ready_time(GSource *source)
{
	if (!source || source->destroyed)
		return;
	g_source_set_ready_time(source, -1);
}

gint64 g_source_get_time(GSource *source)
{
	(void)source;
	return g_get_monotonic_time();
}

guint64 g_source_get_time_ns(GSource *source)
{
	(void)source;
	return (guint64)g_get_monotonic_time() * 1000ULL;
}

GMainContext *g_source_dup_context(GSource *source)
{
	if (!source || !source->context)
		return NULL;
	return g_main_context_ref(source->context);
}

static short dtk_gio_to_poll(GIOCondition condition)
{
	short events = 0;
	if (condition & G_IO_IN) events |= POLLIN;
	if (condition & G_IO_PRI) events |= POLLPRI;
	if (condition & G_IO_OUT) events |= POLLOUT;
	if (condition & G_IO_ERR) events |= POLLERR;
	if (condition & G_IO_HUP) events |= POLLHUP;
	if (condition & G_IO_NVAL) events |= POLLNVAL;
	return events;
}

static GIOCondition dtk_poll_to_gio(short revents)
{
	GIOCondition condition = 0;
	if (revents & POLLIN) condition |= G_IO_IN;
	if (revents & POLLPRI) condition |= G_IO_PRI;
	if (revents & POLLOUT) condition |= G_IO_OUT;
	if (revents & POLLERR) condition |= G_IO_ERR;
	if (revents & POLLHUP) condition |= G_IO_HUP;
	if (revents & POLLNVAL) condition |= G_IO_NVAL;
	return condition;
}

void g_source_add_poll(GSource *source, GPollFD *fd)
{
	if (!source || !fd)
		return;
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	if (!g_slist_find(source->poll_fds, fd))
		source->poll_fds = g_slist_append(source->poll_fds, fd);
	if (ctx)
		dtk_context_wake_locked(ctx);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
}

void g_source_remove_poll(GSource *source, GPollFD *fd)
{
	if (!source || !fd)
		return;
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	source->poll_fds = g_slist_remove(source->poll_fds, fd);
	if (ctx)
		dtk_context_wake_locked(ctx);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
}

static gboolean dtk_source_owns_tag_locked(GSource *source, GPollFD *pfd)
{
	for (GSList *l = source->__reserved[0]; l; l = l->next)
		if (l->data == pfd)
			return TRUE;
	return FALSE;
}

gpointer g_source_add_unix_fd(GSource *source, gint fd, GIOCondition events)
{
	if (!source || fd < 0 || source->destroyed)
		return NULL;
	GPollFD *pfd = g_new0(GPollFD, 1);
	pfd->fd = fd;
	pfd->events = (gushort)dtk_gio_to_poll(events);
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	source->poll_fds = g_slist_append(source->poll_fds, pfd);
	GSList *owned = source->__reserved[0];
	owned = g_slist_prepend(owned, pfd);
	source->__reserved[0] = owned;
	if (ctx)
		dtk_context_wake_locked(ctx);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
	return pfd;
}

void g_source_modify_unix_fd(GSource *source, gpointer tag, GIOCondition new_events)
{
	if (!source || !tag)
		return;
	GPollFD *pfd = tag;
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	if (dtk_source_owns_tag_locked(source, pfd))
		pfd->events = (gushort)dtk_gio_to_poll(new_events);
	if (ctx)
		dtk_context_wake_locked(ctx);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
}

void g_source_remove_unix_fd(GSource *source, gpointer tag)
{
	if (!source || !tag)
		return;
	GPollFD *pfd = tag;
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	if (!dtk_source_owns_tag_locked(source, pfd)) {
		if (ctx)
			pthread_mutex_unlock(&ctx->lock);
		return;
	}
	source->poll_fds = g_slist_remove(source->poll_fds, pfd);
	source->__reserved[0] = g_slist_remove(source->__reserved[0], pfd);
	if (ctx)
		dtk_context_wake_locked(ctx);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
	g_free(pfd);
}

GIOCondition g_source_query_unix_fd(GSource *source, gpointer tag)
{
	if (!source || !tag)
		return 0;
	GPollFD *pfd = tag;
	GMainContext *ctx = source->context;
	if (ctx)
		pthread_mutex_lock(&ctx->lock);
	GIOCondition result = 0;
	if (dtk_source_owns_tag_locked(source, pfd))
		result = dtk_poll_to_gio((short)pfd->revents);
	if (ctx)
		pthread_mutex_unlock(&ctx->lock);
	return result;
}

GSource *g_main_context_find_source_by_id(GMainContext *context, guint source_id)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx || source_id == 0)
		return NULL;
	pthread_mutex_lock(&ctx->lock);
	GSource *found = NULL;
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->source_id == source_id) {
			found = s;
			break;
		}
	}
	pthread_mutex_unlock(&ctx->lock);
	return found;
}

GSource *g_main_context_find_source_by_user_data(GMainContext *context, gpointer user_data)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return NULL;
	pthread_mutex_lock(&ctx->lock);
	GSource *found = NULL;
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->callback_user_data == user_data) {
			found = s;
			break;
		}
	}
	pthread_mutex_unlock(&ctx->lock);
	return found;
}

GSource *g_main_context_find_source_by_funcs_user_data(GMainContext *context,
						       GSourceFuncs *source_funcs,
						       gpointer user_data)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return NULL;
	pthread_mutex_lock(&ctx->lock);
	GSource *found = NULL;
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->source_funcs == source_funcs && s->callback_user_data == user_data) {
			found = s;
			break;
		}
	}
	pthread_mutex_unlock(&ctx->lock);
	return found;
}

/* Idle source */
static gboolean dtk_idle_prepare(GSource *source, gint *timeout_)
{
	(void)source;
	*timeout_ = 0;
	return TRUE;
}

static gboolean dtk_idle_check(GSource *source)
{
	(void)source;
	return TRUE;
}

static gboolean dtk_idle_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	(void)source;
	if (!callback)
		return G_SOURCE_REMOVE;
	return callback(user_data);
}

static GSourceFuncs dtk_idle_funcs = {
	.prepare = dtk_idle_prepare,
	.check = dtk_idle_check,
	.dispatch = dtk_idle_dispatch,
	.finalize = NULL,
};

/* Timeout source */
static gboolean dtk_timeout_prepare(GSource *source, gint *timeout_)
{
	gint64 now = g_get_monotonic_time();
	if (source->ready_time >= 0 && source->ready_time <= now) {
		*timeout_ = 0;
		return TRUE;
	}
	if (source->ready_time < 0) {
		*timeout_ = -1;
		return FALSE;
	}
	gint64 diff_us = source->ready_time - now;
	gint ms = (gint)((diff_us + 999) / 1000);
	*timeout_ = ms > 0 ? ms : 1;
	return FALSE;
}

static gboolean dtk_timeout_check(GSource *source)
{
	return source->ready_time >= 0 && source->ready_time <= g_get_monotonic_time();
}

static gboolean dtk_timeout_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	gboolean keep = callback ? callback(user_data) : FALSE;
	if (keep && source->interval_us > 0) {
		gint64 now = g_get_monotonic_time();
		source->ready_time = now + source->interval_us;
		if (source->ready_time <= now)
			source->ready_time = now + 1;
		return TRUE;
	}
	return FALSE;
}

static GSourceFuncs dtk_timeout_funcs = {
	.prepare = dtk_timeout_prepare,
	.check = dtk_timeout_check,
	.dispatch = dtk_timeout_dispatch,
	.finalize = NULL,
};

GSource *g_idle_source_new(void)
{
	GSource *source = g_source_new(&dtk_idle_funcs, sizeof(GSource));
	source->priority = G_PRIORITY_DEFAULT_IDLE;
	return source;
}

static GSource *dtk_timeout_source_new_us(guint64 interval_us)
{
	GSource *source = g_source_new(&dtk_timeout_funcs, sizeof(GSource));
	source->interval_us = (gint64)interval_us;
	source->ready_time = g_get_monotonic_time() + (gint64)interval_us;
	return source;
}

GSource *g_timeout_source_new(guint interval)
{
	guint64 us = (guint64)interval * 1000ULL;
	if (interval == 0)
		us = 1000;
	return dtk_timeout_source_new_us(us);
}

GSource *g_timeout_source_new_seconds(guint interval)
{
	return dtk_timeout_source_new_us((guint64)interval * 1000000ULL);
}

GSource *g_timeout_source_new_ns(guint64 interval)
{
	guint64 us = interval / 1000ULL;
	if (us == 0)
		us = 1;
	return dtk_timeout_source_new_us(us);
}

guint g_idle_add_full(gint priority, GSourceFunc function, gpointer data, GDestroyNotify notify)
{
	GSource *source = g_idle_source_new();
	g_source_set_priority(source, priority);
	g_source_set_callback(source, function, data, notify);
	guint id = g_source_attach(source, g_main_context_default());
	g_source_unref(source);
	return id;
}

guint g_idle_add(GSourceFunc function, gpointer data)
{
	return g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, function, data, NULL);
}

typedef struct {
	GSourceOnceFunc function;
	gpointer data;
} DTKOnceClosure;

static gboolean dtk_once_cb(gpointer data)
{
	DTKOnceClosure *closure = data;
	closure->function(closure->data);
	return G_SOURCE_REMOVE;
}

static void dtk_once_free(gpointer data)
{
	g_free(data);
}

guint g_idle_add_once(GSourceOnceFunc function, gpointer data)
{
	DTKOnceClosure *closure = g_new0(DTKOnceClosure, 1);
	closure->function = function;
	closure->data = data;
	GSource *source = g_idle_source_new();
	g_source_set_priority(source, G_PRIORITY_DEFAULT_IDLE);
	g_source_set_callback(source, dtk_once_cb, closure, dtk_once_free);
	guint id = g_source_attach(source, g_main_context_default());
	g_source_unref(source);
	return id;
}

guint g_timeout_add_full(gint priority, guint interval, GSourceFunc function, gpointer data,
			 GDestroyNotify notify)
{
	GSource *source = g_timeout_source_new(interval);
	g_source_set_priority(source, priority);
	g_source_set_callback(source, function, data, notify);
	guint id = g_source_attach(source, g_main_context_default());
	g_source_unref(source);
	return id;
}

guint g_timeout_add(guint interval, GSourceFunc function, gpointer data)
{
	return g_timeout_add_full(G_PRIORITY_DEFAULT, interval, function, data, NULL);
}

guint g_timeout_add_seconds_full(gint priority, guint interval, GSourceFunc function,
				 gpointer data, GDestroyNotify notify)
{
	return g_timeout_add_full(priority, interval * 1000, function, data, notify);
}

guint g_timeout_add_seconds(guint interval, GSourceFunc function, gpointer data)
{
	return g_timeout_add_seconds_full(G_PRIORITY_DEFAULT, interval, function, data, NULL);
}

guint g_timeout_add_once(guint interval, GSourceOnceFunc function, gpointer data)
{
	DTKOnceClosure *closure = g_new0(DTKOnceClosure, 1);
	closure->function = function;
	closure->data = data;
	GSource *source = g_timeout_source_new(interval);
	g_source_set_callback(source, dtk_once_cb, closure, dtk_once_free);
	guint id = g_source_attach(source, g_main_context_default());
	g_source_unref(source);
	return id;
}



gboolean g_source_remove(guint tag)
{
	if (tag == 0)
		return FALSE;
	GMainContext *ctx = g_main_context_default();
	GSource *found = NULL;
	pthread_mutex_lock(&ctx->lock);
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->source_id == tag) {
			found = s;
			break;
		}
	}
	if (found)
		g_source_ref(found);
	pthread_mutex_unlock(&ctx->lock);
	if (!found)
		return FALSE;
	g_source_destroy(found);
	g_source_unref(found);
	return TRUE;
}

gboolean g_source_remove_by_user_data(gpointer user_data)
{
	GMainContext *ctx = g_main_context_default();
	GSource *s = g_main_context_find_source_by_user_data(ctx, user_data);
	if (!s)
		return FALSE;
	g_source_ref(s);
	g_source_destroy(s);
	g_source_unref(s);
	return TRUE;
}

gboolean g_source_remove_by_funcs_user_data(GSourceFuncs *funcs, gpointer user_data)
{
	GMainContext *ctx = g_main_context_default();
	GSource *s = g_main_context_find_source_by_funcs_user_data(ctx, funcs, user_data);
	if (!s)
		return FALSE;
	g_source_ref(s);
	g_source_destroy(s);
	g_source_unref(s);
	return TRUE;
}

gboolean g_idle_remove_by_data(gpointer data)
{
	return g_source_remove_by_funcs_user_data(&dtk_idle_funcs, data);
}

/* ------------------------------------------------------------------ */
/* Context iteration                                                   */
/* ------------------------------------------------------------------ */

static gboolean dtk_source_default_prepare(GSource *source, gint *timeout_)
{
	if (source->ready_time < 0) {
		*timeout_ = -1;
		return FALSE;
	}
	gint64 now = g_get_monotonic_time();
	if (source->ready_time <= now) {
		*timeout_ = 0;
		return TRUE;
	}
	gint64 diff = source->ready_time - now;
	gint ms = (gint)((diff + 999) / 1000);
	*timeout_ = ms > 0 ? ms : 1;
	return FALSE;
}

static gboolean dtk_source_default_check(GSource *source)
{
	return source->ready_time >= 0 && source->ready_time <= g_get_monotonic_time();
}

static gboolean dtk_source_default_dispatch(GSource *source, GSourceFunc callback,
					    gpointer user_data)
{
	(void)source;
	return callback ? callback(user_data) : G_SOURCE_REMOVE;
}

static GSourceFuncs dtk_default_source_funcs = {
	.prepare = dtk_source_default_prepare,
	.check = dtk_source_default_check,
	.dispatch = dtk_source_default_dispatch,
	.finalize = NULL,
};

static const GSourceFuncs *dtk_source_funcs(GSource *source)
{
	return source->source_funcs ? source->source_funcs : &dtk_default_source_funcs;
}

static void dtk_source_propagate_ready(GSource *source)
{
	for (GSource *p = source; p; p = p->parent_source)
		p->ready = TRUE;
}

static gboolean dtk_source_is_blocked(const GSource *source)
{
	return source->blocked ||
	       (source->dispatching && !source->can_recurse);
}

static gboolean dtk_source_prepare_one(GSource *source, gint *timeout_ms)
{
	const GSourceFuncs *funcs = dtk_source_funcs(source);
	gboolean ready = FALSE;
	gint local_timeout = -1;
	if (funcs->prepare)
		ready = funcs->prepare(source, &local_timeout);
	if (!ready && source->ready_time >= 0) {
		gint64 now = g_get_monotonic_time();
		if (source->ready_time <= now) {
			ready = TRUE;
			local_timeout = 0;
		} else {
			gint64 diff = source->ready_time - now;
			gint ms = (gint)((diff + 999) / 1000);
			if (ms < 1)
				ms = 1;
			if (local_timeout < 0 || ms < local_timeout)
				local_timeout = ms;
		}
	}
	if (local_timeout >= 0 && (*timeout_ms < 0 || local_timeout < *timeout_ms))
		*timeout_ms = local_timeout;
	return ready;
}

static void dtk_source_poll_fill(GSource *source, GPollFD *fds, gint max_fds, gint *total)
{
	for (GSList *l = source->poll_fds; l; l = l->next) {
		GPollFD *pfd = l->data;
		if (!pfd)
			continue;
		pfd->revents = 0;
		if (fds && *total < max_fds) {
			fds[*total].fd = pfd->fd;
			fds[*total].events = pfd->events;
			fds[*total].revents = 0;
		}
		(*total)++;
	}
}

static void dtk_source_copy_revents(GSource *source, GPollFD *fds, gint n_fds)
{
	for (GSList *l = source->poll_fds; l; l = l->next) {
		GPollFD *pfd = l->data;
		if (!pfd)
			continue;
		guint16 revents = 0;
		for (gint i = 0; i < n_fds; i++)
			if (fds[i].fd == pfd->fd)
				revents |= fds[i].revents;
		pfd->revents = revents & (pfd->events | G_IO_ERR | G_IO_HUP | G_IO_NVAL);
	}
}

static gboolean dtk_source_check_one(GSource *source)
{
	const GSourceFuncs *funcs = dtk_source_funcs(source);
	gboolean ready = FALSE;
	if (funcs->check)
		ready = funcs->check(source);
	if (!ready) {
		for (GSList *l = source->poll_fds; l; l = l->next) {
			GPollFD *pfd = l->data;
			if (pfd && pfd->revents) {
				ready = TRUE;
				break;
			}
		}
	}
	if (!ready && source->ready_time >= 0 &&
	    source->ready_time <= g_get_monotonic_time())
		ready = TRUE;
	return ready;
}

/* Call source prepare callbacks and compute the poll timeout/priority.
 * Must be called with ctx->lock held.  Returns number of sources that are
 * immediately ready (prepare returned TRUE or ready_time expired). */
static guint dtk_context_prepare_locked(GMainContext *ctx)
{
	DTK_PROFILER_SCOPE_DECL(prepare_scope);
	DTK_PROFILER_SCOPE_BEGINF(prepare_scope, "GLib", "main.prepare",
				  "sources=%u ready=%u", ctx->n_sources, 0);
	if (ctx->in_check_or_prepare) {
		DTK_PROFILER_SCOPE_END(prepare_scope);
		return 0;
	}
	gint64 best_timeout_us = -1;
	gint best_priority = G_MAXINT;
	guint ready_count = 0;
	ctx->in_check_or_prepare++;
	for (GSource *s = ctx->sources; s; s = s->next) {
		s->ready = FALSE;
		if (s->destroyed || dtk_source_is_blocked(s))
			continue;
		gint timeout_ms = -1;
		gboolean prep_ready = dtk_source_prepare_one(s, &timeout_ms);
		if (prep_ready) {
			dtk_source_propagate_ready(s);
		}
		if (timeout_ms >= 0) {
			gint64 us = (gint64)timeout_ms * 1000;
			if (best_timeout_us < 0 || us < best_timeout_us)
				best_timeout_us = us;
		}
	}
	ctx->in_check_or_prepare--;
	/* Only sources at the highest ready priority are dispatched this round. */
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (!s->ready || s->destroyed || dtk_source_is_blocked(s))
			continue;
		ready_count++;
		if (s->priority < best_priority)
			best_priority = s->priority;
	}
	if (ready_count) {
		/* Un-ready lower priority sources so dispatch only sees top group. */
		for (GSource *s = ctx->sources; s; s = s->next)
			if (s->ready && s->priority > best_priority && !s->parent_source)
				s->ready = FALSE;
		for (GSource *s = ctx->sources; s; s = s->next) {
			if (s->ready && s->priority > best_priority && s->parent_source) {
				gboolean parent_ready = FALSE;
				for (GSource *p = s; p; p = p->parent_source)
					if (p->priority <= best_priority)
						parent_ready = TRUE;
				if (!parent_ready)
					s->ready = FALSE;
			}
		}
		ready_count = 0;
		for (GSource *s = ctx->sources; s; s = s->next)
			if (s->ready && s->priority <= best_priority && !dtk_source_is_blocked(s))
				ready_count++;
		best_timeout_us = 0;
	}
	ctx->last_timeout_us = best_timeout_us;
	ctx->last_priority = ready_count ? best_priority : G_MAXINT;
	ctx->prepared = TRUE;
	DTK_PROFILER_SCOPE_END(prepare_scope);
	return ready_count;
}

/* Fill fds array (wakeup fd first, then source poll fds), like GLib's
 * g_main_context_query. Returns total number of fds. */
static gint dtk_context_query_locked(GMainContext *ctx, gint max_priority,
				     gint *timeout_ms, GPollFD *fds, gint max_fds)
{
	if (!ctx->prepared)
		dtk_context_prepare_locked(ctx);
	gint64 us = ctx->last_timeout_us;
	if (timeout_ms) {
		if (us < 0)
			*timeout_ms = -1;
		else {
			gint64 ms = (us + 999) / 1000;
			*timeout_ms = ms > G_MAXINT ? G_MAXINT : (gint)ms;
		}
	}
	gint total = 0;
	if (ctx->wake_fd >= 0) {
		if (total < max_fds && fds) {
			fds[total].fd = ctx->wake_fd;
			fds[total].events = G_IO_IN;
			fds[total].revents = 0;
		}
		total++;
	}
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->destroyed || dtk_source_is_blocked(s))
			continue;
		if (max_priority != G_MAXINT && s->priority > max_priority)
			continue;
		dtk_source_poll_fill(s, fds, max_fds, &total);
	}
	return total;
}

static void dtk_copy_revents_locked(GMainContext *ctx, gint max_priority, GPollFD *fds,
				    gint n_fds)
{
	if (!fds || n_fds <= 0)
		return;
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->destroyed || dtk_source_is_blocked(s))
			continue;
		if (max_priority != G_MAXINT && s->priority > max_priority)
			continue;
		dtk_source_copy_revents(s, fds, n_fds);
	}
}

/* Copy revents from fds (if given) and run source check callbacks.
 * Returns number of ready sources.  Must be called with ctx->lock held. */
static guint dtk_context_check_locked(GMainContext *ctx, gint max_priority, GPollFD *fds,
				      gint n_fds)
{
	DTK_PROFILER_SCOPE_DECL(check_scope);
	DTK_PROFILER_SCOPE_BEGINF(check_scope, "GLib", "main.check",
				  "max_priority=%d fds=%d", max_priority, n_fds);
	if (ctx->in_check_or_prepare) {
		ctx->prepared = FALSE;
		DTK_PROFILER_SCOPE_END(check_scope);
		return 0;
	}
	dtk_copy_revents_locked(ctx, max_priority, fds, n_fds);
	ctx->in_check_or_prepare++;
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->destroyed || dtk_source_is_blocked(s))
			continue;
		if (max_priority != G_MAXINT && s->priority > max_priority)
			continue;
		if (!s->ready && dtk_source_check_one(s))
			dtk_source_propagate_ready(s);
	}
	ctx->in_check_or_prepare--;
	guint ready_count = 0;
	for (GSource *s = ctx->sources; s; s = s->next)
		if (s->ready && !s->destroyed && !dtk_source_is_blocked(s))
			ready_count++;
	ctx->prepared = FALSE;
	DTK_PROFILER_SCOPE_END(check_scope);
	return ready_count;
}

static gboolean dtk_source_dispatch_one(GSource *source)
{
	DTK_PROFILER_SCOPE_DECL(dispatch_scope);
	const GSourceFuncs *funcs = dtk_source_funcs(source);
	gboolean keep = FALSE;
	DTK_PROFILER_SCOPE_BEGINF(dispatch_scope, "GLib", "source.dispatch",
				  "id=%u kind=%s priority=%d", source->source_id,
				  source->name ? source->name :
				  (source->source_funcs == &dtk_timeout_funcs ? "timeout" :
				   (source->source_funcs == &dtk_idle_funcs ? "idle" :
				    "source")),
				  source->priority);
	if (funcs->dispatch) {
		keep = funcs->dispatch(source, source->callback, source->callback_user_data);
	} else if (source->callback) {
		keep = source->callback(source->callback_user_data);
	}
	DTK_PROFILER_SCOPE_END(dispatch_scope);
	return keep;
}

typedef struct {
	GSource *source;
	gint priority;
	guint id;
} DTKDispatchEntry;

static int dtk_dispatch_entry_cmp(const void *a, const void *b)
{
	const DTKDispatchEntry *ea = a, *eb = b;
	if (ea->priority != eb->priority)
		return ea->priority < eb->priority ? -1 : 1;
	if (ea->id != eb->id)
		return ea->id < eb->id ? -1 : 1;
	return 0;
}

/* Dispatch currently ready sources at the highest ready priority.
 * Returns number dispatched. */
static guint dtk_context_dispatch_ready(GMainContext *ctx)
{
	DTK_PROFILER_SCOPE("GLib", "main.dispatch", "ready sources");
	pthread_mutex_lock(&ctx->lock);
	gint best_priority = G_MAXINT;
	guint n = 0;
	for (GSource *s = ctx->sources; s; s = s->next) {
		if (s->ready && !s->destroyed && !dtk_source_is_blocked(s)) {
			if (s->priority < best_priority)
				best_priority = s->priority;
		}
	}
	if (best_priority == G_MAXINT) {
		pthread_mutex_unlock(&ctx->lock);
		return 0;
	}
	for (GSource *s = ctx->sources; s; s = s->next)
		if (s->ready && !s->destroyed && s->priority == best_priority &&
		    !dtk_source_is_blocked(s))
			n++;
	if (n == 0) {
		pthread_mutex_unlock(&ctx->lock);
		return 0;
	}
	DTKDispatchEntry *list = g_new(DTKDispatchEntry, n);
	guint count = 0;
	for (GSource *s = ctx->sources; s && count < n; s = s->next) {
		if (s->ready && !s->destroyed && s->priority == best_priority &&
		    !dtk_source_is_blocked(s)) {
			list[count].source = g_source_ref(s);
			list[count].priority = s->priority;
			list[count].id = s->source_id;
			count++;
			s->ready = FALSE;
		}
	}
	pthread_mutex_unlock(&ctx->lock);

	if (count > 1)
		qsort(list, count, sizeof(*list), dtk_dispatch_entry_cmp);

	guint dispatched = 0;
	for (guint i = 0; i < count; i++) {
		GSource *s = list[i].source;
		pthread_mutex_lock(&ctx->lock);
		if (s->destroyed || dtk_source_is_blocked(s)) {
			pthread_mutex_unlock(&ctx->lock);
			g_source_unref(s);
			continue;
		}
		s->dispatching++;
		if (!s->can_recurse)
			s->blocked = TRUE;
		ctx->dispatch_depth++;
		pthread_mutex_unlock(&ctx->lock);

		gboolean keep = dtk_source_dispatch_one(s);
		dispatched++;

		pthread_mutex_lock(&ctx->lock);
		ctx->dispatch_depth--;
		s->dispatching--;
		if (!s->can_recurse)
			s->blocked = FALSE;
		pthread_mutex_unlock(&ctx->lock);
		if (!keep)
			g_source_destroy(s);
		if (s->destroyed && s->dispatching == 0)
			dtk_source_notify_destroy(s);
		g_source_unref(s);
	}
	g_free(list);
	return dispatched;
}

static void dtk_timespec_from_us(gint64 us, struct timespec *ts)
{
	if (us < 0)
		us = 0;
	ts->tv_sec = (time_t)(us / 1000000);
	ts->tv_nsec = (long)((us % 1000000) * 1000);
}

static gboolean dtk_context_iterate(GMainContext *ctx, gboolean may_block)
{
	DTK_PROFILER_SCOPE("GLib", "main.iterate",
			   may_block ? "blocking" : "nonblocking");
	gboolean acquired_here = FALSE;
	if (!g_main_context_is_owner(ctx)) {
		if (dtk_context_acquire_locked(ctx)) {
			acquired_here = TRUE;
		} else if (!may_block) {
			return FALSE;
		} else {
			dtk_context_wait_ownership(ctx);
			acquired_here = TRUE;
		}
	}
	gboolean result = FALSE;
	for (;;) {
		pthread_mutex_lock(&ctx->lock);
		if (ctx->n_sources == 0) {
			ctx->prepared = FALSE;
			pthread_mutex_unlock(&ctx->lock);
			result = FALSE;
			break;
		}
		dtk_context_prepare_locked(ctx);
		gint priority = ctx->last_priority;
		gint64 timeout_us = ctx->last_timeout_us;
		if (!may_block)
			timeout_us = 0;
		gint n_fds = dtk_context_query_locked(ctx, priority, NULL, NULL, 0);
		if (n_fds < 1)
			n_fds = 1;
		GPollFD *gfds = g_new0(GPollFD, (gsize)n_fds);
		gint got_fds = dtk_context_query_locked(ctx, priority, NULL, gfds, n_fds);
		if (got_fds < n_fds)
			n_fds = got_fds;
		struct pollfd *pfds = g_new0(struct pollfd, (gsize)(n_fds ? n_fds : 1));
		for (gint i = 0; i < n_fds; i++) {
			pfds[i].fd = gfds[i].fd;
			pfds[i].events = (short)gfds[i].events;
		}
		int wake_fd = ctx->wake_fd;
		pthread_mutex_unlock(&ctx->lock);

		struct timespec ts;
		struct timespec *tsp = NULL;
		if (timeout_us >= 0) {
			dtk_timespec_from_us(timeout_us, &ts);
			tsp = &ts;
		}
		DTK_PROFILER_SCOPE_DECL(poll_scope);
		DTK_PROFILER_SCOPE_BEGINF(poll_scope, "GLib", "main.poll",
					  "timeout_us=%" PRId64 " fds=%d",
					  timeout_us, n_fds);
		int rc = ppoll(pfds, (nfds_t)n_fds, tsp, NULL);
		int saved_errno = errno;
		DTK_PROFILER_SCOPE_END(poll_scope);
		pthread_mutex_lock(&ctx->lock);
		if (rc > 0) {
			for (gint i = 0; i < n_fds; i++)
				gfds[i].revents = (gushort)pfds[i].revents;
			if (wake_fd >= 0) {
				for (gint i = 0; i < n_fds; i++) {
					if (gfds[i].fd == wake_fd && (gfds[i].revents & POLLIN)) {
						dtk_context_drain_wakeup(ctx);
						break;
					}
				}
			}
			dtk_context_check_locked(ctx, priority, gfds, n_fds);
		} else {
			ctx->prepared = FALSE;
		}
		gboolean any_ready = FALSE;
		for (GSource *s = ctx->sources; s; s = s->next)
			if (s->ready && !s->destroyed && !dtk_source_is_blocked(s)) {
				any_ready = TRUE;
				break;
			}
		pthread_mutex_unlock(&ctx->lock);
		g_free(pfds);
		g_free(gfds);

		if (rc < 0 && saved_errno == EINTR) {
			result = FALSE;
			break;
		}
		if (any_ready) {
			guint dispatched = dtk_context_dispatch_ready(ctx);
			result = dispatched > 0;
			break;
		}
		if (rc < 0 && saved_errno != EINTR) {
			result = FALSE;
			break;
		}
		if (!may_block) {
			result = FALSE;
			break;
		}
		/* Woken by attach/destroy/wakeup or timer rounding: re-prepare
		 * and poll again rather than returning with work pending. */
	}
	if (acquired_here)
		dtk_context_release_locked(ctx);
	return result;
}

gboolean g_main_context_iteration(GMainContext *context, gboolean may_block)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return FALSE;
	return dtk_context_iterate(ctx, may_block);
}

gboolean g_main_context_pending(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return FALSE;
	pthread_mutex_lock(&ctx->lock);
	if (ctx->n_sources == 0) {
		ctx->prepared = FALSE;
		pthread_mutex_unlock(&ctx->lock);
		return FALSE;
	}
	dtk_context_prepare_locked(ctx);
	gint priority = ctx->last_priority;
	gint n_fds = dtk_context_query_locked(ctx, priority, NULL, NULL, 0);
	if (n_fds < 1)
		n_fds = 1;
	GPollFD *gfds = g_new0(GPollFD, (gsize)n_fds);
	gint got_fds = dtk_context_query_locked(ctx, priority, NULL, gfds, n_fds);
	if (got_fds < n_fds)
		n_fds = got_fds;
	struct pollfd *pfds = g_new0(struct pollfd, (gsize)(n_fds ? n_fds : 1));
	for (gint i = 0; i < n_fds; i++) {
		pfds[i].fd = gfds[i].fd;
		pfds[i].events = (short)gfds[i].events;
	}
	int wake_fd = ctx->wake_fd;
	pthread_mutex_unlock(&ctx->lock);
	int rc = poll(pfds, (nfds_t)n_fds, 0);
	pthread_mutex_lock(&ctx->lock);
	if (rc > 0) {
		for (gint i = 0; i < n_fds; i++)
			gfds[i].revents = (gushort)pfds[i].revents;
		if (wake_fd >= 0) {
			for (gint i = 0; i < n_fds; i++) {
				if (gfds[i].fd == wake_fd && (gfds[i].revents & POLLIN)) {
					dtk_context_drain_wakeup(ctx);
					break;
				}
			}
		}
	}
	guint ready = dtk_context_check_locked(ctx, priority, rc > 0 ? gfds : NULL,
					       rc > 0 ? n_fds : 0);
	pthread_mutex_unlock(&ctx->lock);
	g_free(pfds);
	g_free(gfds);
	return ready > 0;
}

gboolean g_main_context_prepare(GMainContext *context, gint *priority)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return FALSE;
	pthread_mutex_lock(&ctx->lock);
	guint ready = dtk_context_prepare_locked(ctx);
	gint prio = ctx->last_priority;
	pthread_mutex_unlock(&ctx->lock);
	if (priority)
		*priority = prio;
	return ready > 0;
}

gint g_main_context_query(GMainContext *context, gint max_priority, gint *timeout_,
			  GPollFD *fds, gint n_fds)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return 0;
	pthread_mutex_lock(&ctx->lock);
	if (!ctx->prepared)
		dtk_context_prepare_locked(ctx);
	gint n = dtk_context_query_locked(ctx, max_priority, timeout_, fds, n_fds);
	pthread_mutex_unlock(&ctx->lock);
	return n;
}

gboolean g_main_context_check(GMainContext *context, gint max_priority, GPollFD *fds,
			      gint n_fds)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return FALSE;
	pthread_mutex_lock(&ctx->lock);
	int wake_fd = ctx->wake_fd;
	if (fds && n_fds > 0 && wake_fd >= 0) {
		for (gint i = 0; i < n_fds; i++)
			if (fds[i].fd == wake_fd && (fds[i].revents & POLLIN))
				dtk_context_drain_wakeup(ctx);
	}
	guint ready = dtk_context_check_locked(ctx, max_priority, fds, n_fds);
	pthread_mutex_unlock(&ctx->lock);
	return ready > 0;
}

void g_main_context_dispatch(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return;
	pthread_mutex_lock(&ctx->lock);
	dtk_context_drain_wakeup(ctx);
	gboolean at_top_level = ctx->dispatch_depth == 0 && !ctx->in_check_or_prepare;
	pthread_mutex_unlock(&ctx->lock);
	if (dtk_context_dispatch_ready(ctx) > 0)
		return;
	if (at_top_level) {
		/* Support external loops that call dispatch directly after polling
		 * only the wakeup fd / timeout: discover due/ready sources now. */
		dtk_context_iterate(ctx, FALSE);
	}
}

void g_main_context_wakeup(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return;
	pthread_mutex_lock(&ctx->lock);
	dtk_context_wake_locked(ctx);
	pthread_mutex_unlock(&ctx->lock);
}

static gboolean dtk_context_acquire_locked(GMainContext *ctx)
{
	pthread_t self = pthread_self();
	gboolean ok = FALSE;
	pthread_mutex_lock(&ctx->owner_lock);
	if (ctx->owner_count == 0) {
		ctx->owner_thread = self;
		ctx->owner_count = 1;
		ok = TRUE;
	} else if (pthread_equal(ctx->owner_thread, self)) {
		ctx->owner_count++;
		ok = TRUE;
	}
	pthread_mutex_unlock(&ctx->owner_lock);
	return ok;
}

static void dtk_context_release_locked(GMainContext *ctx)
{
	pthread_mutex_lock(&ctx->owner_lock);
	if (ctx->owner_count > 0) {
		ctx->owner_count--;
		if (ctx->owner_count == 0)
			pthread_cond_broadcast(&ctx->owner_cond);
	}
	pthread_mutex_unlock(&ctx->owner_lock);
}

static gboolean dtk_context_wait_ownership(GMainContext *ctx)
{
	pthread_t self = pthread_self();
	pthread_mutex_lock(&ctx->owner_lock);
	while (ctx->owner_count > 0 && !pthread_equal(ctx->owner_thread, self))
		pthread_cond_wait(&ctx->owner_cond, &ctx->owner_lock);
	if (ctx->owner_count == 0) {
		ctx->owner_thread = self;
		ctx->owner_count = 1;
	} else {
		ctx->owner_count++;
	}
	pthread_mutex_unlock(&ctx->owner_lock);
	return TRUE;
}

static void dtk_context_signal_owners(GMainContext *ctx)
{
	pthread_mutex_lock(&ctx->owner_lock);
	pthread_cond_broadcast(&ctx->owner_cond);
	pthread_mutex_unlock(&ctx->owner_lock);
}

gboolean g_main_context_acquire(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	return ctx ? dtk_context_acquire_locked(ctx) : FALSE;
}

void g_main_context_release(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (ctx)
		dtk_context_release_locked(ctx);
}

gint g_main_context_poll_fd(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	return ctx ? ctx->wake_fd : -1;
}

gboolean g_main_context_is_owner(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return FALSE;
	pthread_mutex_lock(&ctx->owner_lock);
	gboolean is_owner = ctx->owner_count > 0 &&
		pthread_equal(ctx->owner_thread, pthread_self());
	pthread_mutex_unlock(&ctx->owner_lock);
	return is_owner;
}

guint32 g_main_context_next_timeout_ms(GMainContext *context)
{
	GMainContext *ctx = dtk_resolve_context(context);
	if (!ctx)
		return UINT32_MAX;
	pthread_mutex_lock(&ctx->lock);
	dtk_context_prepare_locked(ctx);
	gint64 us = ctx->last_timeout_us;
	pthread_mutex_unlock(&ctx->lock);
	if (us < 0)
		return UINT32_MAX;
	gint64 ms = (us + 999) / 1000;
	return ms > UINT32_MAX ? UINT32_MAX : (guint32)ms;
}

/* ------------------------------------------------------------------ */
/* Thread-default context stack                                        */
/* ------------------------------------------------------------------ */

typedef struct DTKContextStack {
	GMainContext *context; /* NULL represents the global default */
	struct DTKContextStack *prev;
} DTKContextStack;

static __thread DTKContextStack *dtk_tls_context_stack;

void g_main_context_push_thread_default(GMainContext *context)
{
	GMainContext *ctx = context ? context : g_main_context_default();
	if (!g_main_context_acquire(ctx)) {
		g_warning("g_main_context_push_thread_default: failed to acquire context");
		return;
	}
	DTKContextStack *node = g_malloc0(sizeof(*node));
	if (ctx != g_main_context_default()) {
		node->context = g_main_context_ref(ctx);
	} else {
		node->context = NULL;
	}
	node->prev = dtk_tls_context_stack;
	dtk_tls_context_stack = node;
}

void g_main_context_pop_thread_default(GMainContext *context)
{
	GMainContext *ctx = context ? context : g_main_context_default();
	if (!dtk_tls_context_stack) {
		g_warning("g_main_context_pop_thread_default: no context pushed");
		return;
	}
	DTKContextStack *node = dtk_tls_context_stack;
	GMainContext *node_ctx = node->context ? node->context : g_main_context_default();
	if (node_ctx != ctx) {
		g_warning("g_main_context_pop_thread_default: context is not on top of stack");
		return;
	}
	dtk_tls_context_stack = node->prev;
	g_main_context_release(ctx);
	if (node->context)
		g_main_context_unref(node->context);
	g_free(node);
}

GMainContext *g_main_context_get_thread_default(void)
{
	return dtk_tls_context_stack ? dtk_tls_context_stack->context : NULL;
}

GMainContext *g_main_context_ref_thread_default(void)
{
	GMainContext *ctx = g_main_context_get_thread_default();
	if (!ctx)
		ctx = g_main_context_default();
	return g_main_context_ref(ctx);
}

void g_main_context_invoke_full(GMainContext *context, gint priority, GSourceFunc function,
				gpointer data, GDestroyNotify notify)
{
	if (!function)
		return;
	GMainContext *ctx = dtk_resolve_context(context);
	if (g_main_context_is_owner(ctx)) {
		while (function(data))
			;
		if (notify)
			notify(data);
		return;
	}
	GMainContext *thread_default = g_main_context_get_thread_default();
	if (!thread_default)
		thread_default = g_main_context_default();
	if (thread_default == ctx && dtk_context_acquire_locked(ctx)) {
		while (function(data))
			;
		dtk_context_release_locked(ctx);
		if (notify)
			notify(data);
		return;
	}
	GSource *source = g_idle_source_new();
	g_source_set_priority(source, priority);
	g_source_set_callback(source, function, data, notify);
	g_source_attach(source, ctx);
	g_source_unref(source);
}

void g_main_context_invoke(GMainContext *context, GSourceFunc function, gpointer data)
{
	g_main_context_invoke_full(context, G_PRIORITY_DEFAULT, function, data, NULL);
}

/* ------------------------------------------------------------------ */
/* GMainLoop                                                           */
/* ------------------------------------------------------------------ */

GMainLoop *g_main_loop_new(GMainContext *context, gboolean is_running)
{
	GMainLoop *loop = g_malloc0(sizeof(*loop));
	loop->context = context ? g_main_context_ref(context) : g_main_context_ref(g_main_context_default());
	loop->ref_count = 1;
	loop->is_running = is_running ? TRUE : FALSE;
	return loop;
}

GMainLoop *g_main_loop_ref(GMainLoop *loop)
{
	if (!loop)
		return NULL;
	gint old = __atomic_load_n(&loop->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_main_loop_ref: ref_count <= 0");
			return loop;
		}
		if (old == G_MAXINT) {
			g_warning("g_main_loop_ref: ref_count overflow");
			return loop;
		}
		if (__atomic_compare_exchange_n(&loop->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return loop;
	}
}

void g_main_loop_unref(GMainLoop *loop)
{
	if (!loop)
		return;
	gint old = __atomic_load_n(&loop->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_main_loop_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&loop->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1) {
				g_main_context_unref(loop->context);
				g_free(loop);
			}
			return;
		}
	}
}

void g_main_loop_run(GMainLoop *loop)
{
	if (!loop)
		return;
	GMainContext *ctx = loop->context;
	g_main_loop_ref(loop);
	__atomic_store_n(&loop->is_running, TRUE, __ATOMIC_SEQ_CST);
	gboolean acquired = dtk_context_acquire_locked(ctx);
	if (!acquired) {
		/* Another thread owns the context: wait until it releases or the
		 * loop is quit from another thread. */
		pthread_t self = pthread_self();
		pthread_mutex_lock(&ctx->owner_lock);
		while (__atomic_load_n(&loop->is_running, __ATOMIC_SEQ_CST) &&
		       ctx->owner_count > 0 &&
		       !pthread_equal(ctx->owner_thread, self))
			pthread_cond_wait(&ctx->owner_cond, &ctx->owner_lock);
		if (__atomic_load_n(&loop->is_running, __ATOMIC_SEQ_CST)) {
			if (ctx->owner_count == 0) {
				ctx->owner_thread = self;
				ctx->owner_count = 1;
				acquired = TRUE;
			} else if (pthread_equal(ctx->owner_thread, self)) {
				ctx->owner_count++;
				acquired = TRUE;
			}
		}
		pthread_mutex_unlock(&ctx->owner_lock);
	}
	if (!acquired) {
		g_main_loop_unref(loop);
		return;
	}
	while (__atomic_load_n(&loop->is_running, __ATOMIC_SEQ_CST))
		dtk_context_iterate(ctx, TRUE);
	dtk_context_release_locked(ctx);
	g_main_loop_unref(loop);
}

void g_main_loop_quit(GMainLoop *loop)
{
	if (!loop)
		return;
	__atomic_store_n(&loop->is_running, FALSE, __ATOMIC_SEQ_CST);
	dtk_context_signal_owners(loop->context);
	g_main_context_wakeup(loop->context);
}

gboolean g_main_loop_is_running(GMainLoop *loop)
{
	return loop && __atomic_load_n(&loop->is_running, __ATOMIC_SEQ_CST);
}

GMainContext *g_main_loop_get_context(GMainLoop *loop)
{
	return loop ? loop->context : NULL;
}

/* Exposed for compatibility if code takes addresses of funcs. */
GSourceFuncs *dtk_gmain_idle_funcs = &dtk_idle_funcs;
GSourceFuncs *dtk_gmain_timeout_funcs = &dtk_timeout_funcs;
