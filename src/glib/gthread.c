/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib threading: GThread, GThreadPool, GMutex/GRecMutex/GRWLock/GCond,
 * GPrivate, GOnce and GAsyncQueue backed directly by pthreads.
 */
#include <glib.h>

#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <time.h>
#include <unistd.h>

G_DEFINE_QUARK(g-thread-error-quark, g_thread_error)

/* ------------------------------------------------------------------ */
/* Mutexes, recursive mutexes, rwlocks and conditions                  */
/* ------------------------------------------------------------------ */

void g_mutex_init(GMutex *mutex)
{
	pthread_mutex_init(&mutex->impl, NULL);
}

void g_mutex_clear(GMutex *mutex)
{
	pthread_mutex_destroy(&mutex->impl);
}

void g_mutex_lock(GMutex *mutex)
{
	pthread_mutex_lock(&mutex->impl);
}

gboolean g_mutex_trylock(GMutex *mutex)
{
	return pthread_mutex_trylock(&mutex->impl) == 0;
}

void g_mutex_unlock(GMutex *mutex)
{
	pthread_mutex_unlock(&mutex->impl);
}

void g_rec_mutex_init(GRecMutex *rec_mutex)
{
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&rec_mutex->impl, &attr);
	pthread_mutexattr_destroy(&attr);
}

void g_rec_mutex_clear(GRecMutex *rec_mutex)
{
	pthread_mutex_destroy(&rec_mutex->impl);
}

void g_rec_mutex_lock(GRecMutex *rec_mutex)
{
	pthread_mutex_lock(&rec_mutex->impl);
}

gboolean g_rec_mutex_trylock(GRecMutex *rec_mutex)
{
	return pthread_mutex_trylock(&rec_mutex->impl) == 0;
}

void g_rec_mutex_unlock(GRecMutex *rec_mutex)
{
	pthread_mutex_unlock(&rec_mutex->impl);
}

void g_rw_lock_init(GRWLock *rw_lock)
{
	pthread_rwlock_init(&rw_lock->impl, NULL);
}

void g_rw_lock_clear(GRWLock *rw_lock)
{
	pthread_rwlock_destroy(&rw_lock->impl);
}

void g_rw_lock_writer_lock(GRWLock *rw_lock)
{
	pthread_rwlock_wrlock(&rw_lock->impl);
}

gboolean g_rw_lock_writer_trylock(GRWLock *rw_lock)
{
	return pthread_rwlock_trywrlock(&rw_lock->impl) == 0;
}

void g_rw_lock_writer_unlock(GRWLock *rw_lock)
{
	pthread_rwlock_unlock(&rw_lock->impl);
}

void g_rw_lock_reader_lock(GRWLock *rw_lock)
{
	pthread_rwlock_rdlock(&rw_lock->impl);
}

gboolean g_rw_lock_reader_trylock(GRWLock *rw_lock)
{
	return pthread_rwlock_tryrdlock(&rw_lock->impl) == 0;
}

void g_rw_lock_reader_unlock(GRWLock *rw_lock)
{
	pthread_rwlock_unlock(&rw_lock->impl);
}

void g_cond_init(GCond *cond)
{
	pthread_condattr_t attr;
	pthread_condattr_init(&attr);
	pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
	pthread_cond_init(&cond->impl, &attr);
	pthread_condattr_destroy(&attr);
}

void g_cond_clear(GCond *cond)
{
	pthread_cond_destroy(&cond->impl);
}

void g_cond_wait(GCond *cond, GMutex *mutex)
{
	pthread_cond_wait(&cond->impl, &mutex->impl);
}

void g_cond_signal(GCond *cond)
{
	pthread_cond_signal(&cond->impl);
}

void g_cond_broadcast(GCond *cond)
{
	pthread_cond_broadcast(&cond->impl);
}

static void dtk_timespec_from_us(gint64 us, struct timespec *ts)
{
	if (us < 0)
		us = 0;
	ts->tv_sec = (time_t)(us / 1000000);
	ts->tv_nsec = (long)((us % 1000000) * 1000);
}

void g_cond_wait_until_us(GCond *cond, GMutex *mutex, gint64 end_time_us)
{
	struct timespec ts;
	dtk_timespec_from_us(end_time_us, &ts);
	int rc;
	do {
		rc = pthread_cond_timedwait(&cond->impl, &mutex->impl, &ts);
	} while (rc == EINTR);
}

gboolean g_cond_wait_until(GCond *cond, GMutex *mutex, gint64 end_time)
{
	struct timespec ts;
	dtk_timespec_from_us(end_time, &ts);
	int rc;
	do {
		rc = pthread_cond_timedwait(&cond->impl, &mutex->impl, &ts);
	} while (rc == EINTR);
	return rc != ETIMEDOUT;
}

/* ------------------------------------------------------------------ */
/* GThread                                                             */
/* ------------------------------------------------------------------ */

struct _GThread {
	pthread_t thread;
	GThreadFunc func;
	gpointer data;
	gchar *name;
	gint ref_count;
	gboolean started;
	gboolean done;
	gboolean joinable;
	gboolean joined;
	gboolean is_main;
	gpointer retval;
	pthread_mutex_t lock;
	pthread_cond_t cond;
};

static pthread_key_t dtk_self_key;
static pthread_once_t dtk_self_once = PTHREAD_ONCE_INIT;

static void dtk_thread_set_os_name(const gchar *name)
{
	if (!name || !*name)
		return;
#ifdef __linux__
	/* pthread names are limited to 16 bytes including NUL. */
	gchar buf[16];
	g_strlcpy(buf, name, sizeof(buf));
	prctl(PR_SET_NAME, buf, 0, 0, 0);
#else
	pthread_setname_np(pthread_self(), name);
#endif
}

static void dtk_thread_finalize(GThread *thread)
{
	if (!thread->is_main && thread->started && thread->joinable && !thread->joined) {
		if (pthread_equal(pthread_self(), thread->thread))
			pthread_detach(pthread_self());
		else
			pthread_detach(thread->thread);
	}
	pthread_mutex_destroy(&thread->lock);
	pthread_cond_destroy(&thread->cond);
	g_free(thread->name);
	g_free(thread);
}

static void dtk_self_destroy(gpointer data)
{
	GThread *thread = data;
	if (!thread)
		return;
	pthread_mutex_lock(&thread->lock);
	thread->done = TRUE;
	pthread_cond_broadcast(&thread->cond);
	pthread_mutex_unlock(&thread->lock);
	g_thread_unref(thread); /* drop the running thread's self reference */
}

static void dtk_self_key_init(void)
{
	pthread_key_create(&dtk_self_key, dtk_self_destroy);
}

static void *dtk_thread_trampoline(void *arg)
{
	GThread *thread = arg;
	pthread_once(&dtk_self_once, dtk_self_key_init);
	pthread_setspecific(dtk_self_key, thread);
	if (thread->name && thread->name[0]) {
		dtk_thread_set_os_name(thread->name);
	} else {
		gchar buf[16] = "";
		if (pthread_getname_np(pthread_self(), buf, sizeof(buf)) == 0 && buf[0]) {
			pthread_mutex_lock(&thread->lock);
			g_free(thread->name);
			thread->name = g_strdup(buf);
			pthread_mutex_unlock(&thread->lock);
		}
	}
	gpointer retval = thread->func ? thread->func(thread->data) : NULL;
	pthread_mutex_lock(&thread->lock);
	thread->retval = retval;
	thread->done = TRUE;
	pthread_cond_broadcast(&thread->cond);
	pthread_mutex_unlock(&thread->lock);
	return retval;
}

static GThread *dtk_thread_alloc(const gchar *name, GThreadFunc func, gpointer data)
{
	GThread *thread = g_malloc0(sizeof(*thread));
	thread->func = func;
	thread->data = data;
	thread->name = g_strdup(name ? name : "");
	thread->ref_count = 2; /* caller + running thread */
	thread->joinable = TRUE;
	pthread_mutex_init(&thread->lock, NULL);
	pthread_cond_init(&thread->cond, NULL);
	return thread;
}

GThread *g_thread_try_new(const gchar *name, GThreadFunc func, gpointer data, GError **error)
{
	if (!func) {
		g_warning("g_thread_try_new: func is NULL");
		return NULL;
	}
	GThread *thread = dtk_thread_alloc(name, func, data);
	int rc = pthread_create(&thread->thread, NULL, dtk_thread_trampoline, thread);
	if (rc != 0) {
		pthread_mutex_destroy(&thread->lock);
		pthread_cond_destroy(&thread->cond);
		g_free(thread->name);
		g_free(thread);
		if (error && !*error)
			g_set_error(error, G_THREAD_ERROR, G_THREAD_ERROR_AGAIN,
				    "Failed to create thread: %s", g_strerror(rc));
		return NULL;
	}
	pthread_mutex_lock(&thread->lock);
	thread->started = TRUE;
	pthread_mutex_unlock(&thread->lock);
	return thread;
}

GThread *g_thread_new(const gchar *name, GThreadFunc func, gpointer data)
{
	GError *error = NULL;
	GThread *thread = g_thread_try_new(name, func, data, &error);
	if (!thread) {
		g_warning("g_thread_new: %s", error ? error->message : "failed");
		g_clear_error(&error);
	}
	return thread;
}

GThread *g_thread_ref(GThread *thread)
{
	if (!thread)
		return NULL;
	__atomic_add_fetch(&thread->ref_count, 1, __ATOMIC_RELAXED);
	return thread;
}

void g_thread_unref(GThread *thread)
{
	if (!thread)
		return;
	if (__atomic_sub_fetch(&thread->ref_count, 1, __ATOMIC_ACQ_REL) == 0)
		dtk_thread_finalize(thread);
}

GThread *g_thread_self(void)
{
	pthread_once(&dtk_self_once, dtk_self_key_init);
	GThread *thread = pthread_getspecific(dtk_self_key);
	if (thread)
		return thread;
	thread = g_malloc0(sizeof(*thread));
	thread->thread = pthread_self();
	thread->name = g_strdup("main");
	thread->ref_count = 1;
	thread->done = TRUE;
	thread->joinable = FALSE;
	thread->is_main = TRUE;
	pthread_mutex_init(&thread->lock, NULL);
	pthread_cond_init(&thread->cond, NULL);
	/* Store without taking an extra reference: the TLS destructor releases
	 * the single reference when the thread exits. */
	pthread_setspecific(dtk_self_key, thread);
	return thread;
}

void g_thread_exit(gpointer retval)
{
	GThread *thread = pthread_getspecific(dtk_self_key);
	if (thread) {
		pthread_mutex_lock(&thread->lock);
		thread->retval = retval;
		thread->done = TRUE;
		pthread_cond_broadcast(&thread->cond);
		pthread_mutex_unlock(&thread->lock);
	}
	pthread_exit(retval);
}

gpointer g_thread_join(GThread *thread)
{
	if (!thread)
		return NULL;
	if (!thread->started && !thread->is_main)
		return NULL;
	if (!thread->joinable) {
		pthread_mutex_lock(&thread->lock);
		gpointer r = thread->retval;
		pthread_mutex_unlock(&thread->lock);
		return r;
	}
	if (pthread_equal(pthread_self(), thread->thread)) {
		/* A thread cannot join itself; return value is not yet final. */
		return thread->retval;
	}
	pthread_mutex_lock(&thread->lock);
	while (!thread->done)
		pthread_cond_wait(&thread->cond, &thread->lock);
	pthread_mutex_unlock(&thread->lock);
	gpointer retval = NULL;
	if (thread->joinable && !thread->joined) {
		pthread_join(thread->thread, &retval);
		thread->joined = TRUE;
		thread->joinable = FALSE;
	} else {
		retval = thread->retval;
	}
	g_thread_unref(thread);
	return retval;
}

void g_thread_yield(void)
{
	sched_yield();
}

const char *g_thread_get_name(GThread *thread)
{
	return thread ? thread->name : NULL;
}

guint g_get_num_processors(void)
{
	long n = sysconf(_SC_NPROCESSORS_ONLN);
	if (n < 1)
		n = 1;
	if (n > G_MAXUINT)
		n = G_MAXUINT;
	return (guint)n;
}

/* ------------------------------------------------------------------ */
/* GPrivate                                                            */
/* ------------------------------------------------------------------ */

static pthread_mutex_t dtk_private_lock = PTHREAD_MUTEX_INITIALIZER;

static void dtk_private_ensure(GPrivate *key)
{
	if (G_UNLIKELY(__atomic_load_n(&key->initialized, __ATOMIC_ACQUIRE) == 0)) {
		pthread_mutex_lock(&dtk_private_lock);
		if (!key->initialized) {
			pthread_key_create(&key->key, key->notify);
			__atomic_store_n(&key->initialized, 1, __ATOMIC_RELEASE);
		}
		pthread_mutex_unlock(&dtk_private_lock);
	}
}

GPrivate *g_private_new(GDestroyNotify notify)
{
	GPrivate *key = g_new0(GPrivate, 1);
	key->notify = notify;
	return key;
}

gpointer g_private_get(GPrivate *key)
{
	if (!key)
		return NULL;
	dtk_private_ensure(key);
	return pthread_getspecific(key->key);
}

void g_private_set(GPrivate *key, gpointer value)
{
	if (!key)
		return;
	dtk_private_ensure(key);
	pthread_setspecific(key->key, value);
}

void g_private_replace(GPrivate *key, gpointer value)
{
	if (!key)
		return;
	dtk_private_ensure(key);
	gpointer old = pthread_getspecific(key->key);
	if (old == value)
		return;
	pthread_setspecific(key->key, value);
	if (old && key->notify)
		key->notify(old);
}

/* ------------------------------------------------------------------ */
/* GOnce                                                               */
/* ------------------------------------------------------------------ */

static pthread_mutex_t dtk_once_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t dtk_once_cond = PTHREAD_COND_INITIALIZER;

gpointer g_once_impl(GOnce *once, GThreadFunc func, gpointer arg)
{
	pthread_mutex_lock(&dtk_once_lock);
	while (once->status == G_ONCE_STATUS_PROGRESS)
		pthread_cond_wait(&dtk_once_cond, &dtk_once_lock);
	if (once->status == G_ONCE_STATUS_READY) {
		gpointer retval = once->retval;
		pthread_mutex_unlock(&dtk_once_lock);
		return retval;
	}
	once->status = G_ONCE_STATUS_PROGRESS;
	pthread_mutex_unlock(&dtk_once_lock);

	gpointer retval = func(arg);

	pthread_mutex_lock(&dtk_once_lock);
	once->retval = retval;
	__atomic_store_n(&once->status, G_ONCE_STATUS_READY, __ATOMIC_RELEASE);
	pthread_cond_broadcast(&dtk_once_cond);
	pthread_mutex_unlock(&dtk_once_lock);
	return retval;
}

/* ------------------------------------------------------------------ */
/* GAsyncQueue                                                         */
/* ------------------------------------------------------------------ */

struct _GAsyncQueue {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	GQueue queue;
	gint length;
	gint ref_count;
	GDestroyNotify item_free;
};

static void dtk_async_queue_init(GAsyncQueue *queue, GDestroyNotify item_free)
{
	pthread_mutex_init(&queue->lock, NULL);
	pthread_condattr_t attr;
	pthread_condattr_init(&attr);
	pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
	pthread_cond_init(&queue->cond, &attr);
	pthread_condattr_destroy(&attr);
	queue->item_free = item_free;
	queue->ref_count = 1;
}

GAsyncQueue *g_async_queue_new_full(GDestroyNotify item_free_func)
{
	GAsyncQueue *queue = g_malloc0(sizeof(*queue));
	dtk_async_queue_init(queue, item_free_func);
	return queue;
}

GAsyncQueue *g_async_queue_new(void)
{
	return g_async_queue_new_full(NULL);
}

GAsyncQueue *g_async_queue_ref(GAsyncQueue *queue)
{
	if (queue)
		__atomic_add_fetch(&queue->ref_count, 1, __ATOMIC_RELAXED);
	return queue;
}

void g_async_queue_unref(GAsyncQueue *queue)
{
	if (!queue)
		return;
	if (__atomic_sub_fetch(&queue->ref_count, 1, __ATOMIC_ACQ_REL) != 0)
		return;
	g_async_queue_lock(queue);
	gpointer item;
	while ((item = g_queue_pop_head(&queue->queue)) != NULL) {
		if (queue->item_free)
			queue->item_free(item);
	}
	queue->length = 0;
	g_async_queue_unlock(queue);
	pthread_mutex_destroy(&queue->lock);
	pthread_cond_destroy(&queue->cond);
	g_free(queue);
}

void g_async_queue_lock(GAsyncQueue *queue)
{
	pthread_mutex_lock(&queue->lock);
}

void g_async_queue_unlock(GAsyncQueue *queue)
{
	pthread_mutex_unlock(&queue->lock);
}

static void dtk_async_queue_push_locked(GAsyncQueue *queue, gpointer data)
{
	g_queue_push_tail(&queue->queue, data);
	queue->length++;
	pthread_cond_signal(&queue->cond);
}

static void dtk_async_queue_push_sorted_locked(GAsyncQueue *queue, gpointer data,
					       GCompareDataFunc func, gpointer user_data)
{
	GList *l = queue->queue.head;
	while (l && func(l->data, data, user_data) <= 0)
		l = l->next;
	if (!l) {
		g_queue_push_tail(&queue->queue, data);
	} else if (l->prev) {
		g_queue_insert_after(&queue->queue, l->prev, data);
	} else {
		g_queue_push_head(&queue->queue, data);
	}
	queue->length++;
	pthread_cond_signal(&queue->cond);
}

void g_async_queue_push_unlocked(GAsyncQueue *queue, gpointer data)
{
	dtk_async_queue_push_locked(queue, data);
}

void g_async_queue_push(GAsyncQueue *queue, gpointer data)
{
	g_async_queue_lock(queue);
	dtk_async_queue_push_locked(queue, data);
	g_async_queue_unlock(queue);
}

void g_async_queue_push_front(GAsyncQueue *queue, gpointer item)
{
	g_async_queue_lock(queue);
	g_queue_push_head(&queue->queue, item);
	queue->length++;
	pthread_cond_signal(&queue->cond);
	g_async_queue_unlock(queue);
}

void g_async_queue_push_front_unlocked(GAsyncQueue *queue, gpointer item)
{
	g_queue_push_head(&queue->queue, item);
	queue->length++;
	pthread_cond_signal(&queue->cond);
}

void g_async_queue_push_sorted(GAsyncQueue *queue, gpointer data, GCompareDataFunc func,
			       gpointer user_data)
{
	g_async_queue_lock(queue);
	dtk_async_queue_push_sorted_locked(queue, data, func, user_data);
	g_async_queue_unlock(queue);
}

void g_async_queue_push_sorted_unlocked(GAsyncQueue *queue, gpointer data,
					GCompareDataFunc func, gpointer user_data)
{
	dtk_async_queue_push_sorted_locked(queue, data, func, user_data);
}

static gpointer dtk_async_queue_pop_locked(GAsyncQueue *queue, gboolean block,
					   gint64 deadline_us)
{
	while (!queue->queue.head) {
		if (!block)
			return NULL;
		if (deadline_us >= 0) {
			struct timespec ts;
			dtk_timespec_from_us(deadline_us, &ts);
			int rc = pthread_cond_timedwait(&queue->cond, &queue->lock, &ts);
			if (rc == ETIMEDOUT && !queue->queue.head)
				return NULL;
		} else {
			pthread_cond_wait(&queue->cond, &queue->lock);
		}
	}
	gpointer data = g_queue_pop_head(&queue->queue);
	queue->length--;
	return data;
}

gpointer g_async_queue_pop_unlocked(GAsyncQueue *queue)
{
	return dtk_async_queue_pop_locked(queue, TRUE, -1);
}

gpointer g_async_queue_pop(GAsyncQueue *queue)
{
	g_async_queue_lock(queue);
	gpointer data = dtk_async_queue_pop_locked(queue, TRUE, -1);
	g_async_queue_unlock(queue);
	return data;
}

gpointer g_async_queue_try_pop_unlocked(GAsyncQueue *queue)
{
	return dtk_async_queue_pop_locked(queue, FALSE, -1);
}

gpointer g_async_queue_try_pop(GAsyncQueue *queue)
{
	g_async_queue_lock(queue);
	gpointer data = dtk_async_queue_pop_locked(queue, FALSE, -1);
	g_async_queue_unlock(queue);
	return data;
}

gpointer g_async_queue_timeout_pop_unlocked(GAsyncQueue *queue, guint64 timeout_us)
{
	gint64 deadline = g_get_monotonic_time() + (gint64)timeout_us;
	return dtk_async_queue_pop_locked(queue, TRUE, deadline);
}

gpointer g_async_queue_timeout_pop(GAsyncQueue *queue, guint64 timeout_us)
{
	g_async_queue_lock(queue);
	gpointer data = g_async_queue_timeout_pop_unlocked(queue, timeout_us);
	g_async_queue_unlock(queue);
	return data;
}

gpointer g_async_queue_timed_pop_unlocked(GAsyncQueue *queue, GTimeVal *end_time)
{
	if (!end_time)
		return dtk_async_queue_pop_locked(queue, TRUE, -1);
	gint64 deadline = (gint64)end_time->tv_sec * 1000000 + end_time->tv_usec;
	return dtk_async_queue_pop_locked(queue, TRUE, deadline);
}

gpointer g_async_queue_timed_pop(GAsyncQueue *queue, GTimeVal *end_time)
{
	g_async_queue_lock(queue);
	gpointer data = g_async_queue_timed_pop_unlocked(queue, end_time);
	g_async_queue_unlock(queue);
	return data;
}

gint g_async_queue_length_unlocked(GAsyncQueue *queue)
{
	return queue->length;
}

gint g_async_queue_length(GAsyncQueue *queue)
{
	g_async_queue_lock(queue);
	gint len = queue->length;
	g_async_queue_unlock(queue);
	return len;
}

void g_async_queue_sort_unlocked(GAsyncQueue *queue, GCompareDataFunc func, gpointer user_data)
{
	g_queue_sort(&queue->queue, func, user_data);
}

void g_async_queue_sort(GAsyncQueue *queue, GCompareDataFunc func, gpointer user_data)
{
	g_async_queue_lock(queue);
	g_async_queue_sort_unlocked(queue, func, user_data);
	g_async_queue_unlock(queue);
}

gboolean g_async_queue_remove_unlocked(GAsyncQueue *queue, gpointer item)
{
	GList *link = g_queue_find_link(&queue->queue, item);
	if (!link)
		return FALSE;
	g_queue_delete_link(&queue->queue, link);
	queue->length--;
	return TRUE;
}

gboolean g_async_queue_remove(GAsyncQueue *queue, gpointer item)
{
	g_async_queue_lock(queue);
	gboolean removed = g_async_queue_remove_unlocked(queue, item);
	g_async_queue_unlock(queue);
	return removed;
}

/* ------------------------------------------------------------------ */
/* GThreadPool                                                         */
/* ------------------------------------------------------------------ */

typedef struct DTKPoolPriv {
	GFunc func;
	gpointer user_data;
	GMutex lock;
	GCond cond;
	GQueue queue;
	gint max_threads;
	guint num_threads;
	gint ref_count;
	gboolean running;
	GCompareDataFunc sort_func;
	gpointer sort_data;
} DTKPoolPriv;

static void dtk_pool_priv_unref(DTKPoolPriv *priv)
{
	gint old = __atomic_sub_fetch(&priv->ref_count, 1, __ATOMIC_ACQ_REL);
	if (old != 0)
		return;
	g_mutex_clear(&priv->lock);
	g_cond_clear(&priv->cond);
	g_queue_clear(&priv->queue);
	g_free(priv);
}

static gpointer dtk_pool_worker(gpointer data)
{
	DTKPoolPriv *priv = data;
	g_mutex_lock(&priv->lock);
	for (;;) {
		while (!priv->queue.head && priv->running)
			g_cond_wait(&priv->cond, &priv->lock);
		if (!priv->queue.head && !priv->running)
			break;
		gpointer item = g_queue_pop_head(&priv->queue);
		GFunc func = priv->func;
		gpointer user_data = priv->user_data;
		g_mutex_unlock(&priv->lock);
		func(item, user_data);
		g_mutex_lock(&priv->lock);
	}
	priv->num_threads--;
	g_cond_broadcast(&priv->cond);
	g_mutex_unlock(&priv->lock);
	dtk_pool_priv_unref(priv);
	return NULL;
}

static gboolean dtk_pool_start_thread_locked(DTKPoolPriv *priv, GError **error)
{
	if (priv->max_threads >= 0 && priv->num_threads >= (guint)priv->max_threads)
		return TRUE;
	priv->num_threads++;
	__atomic_add_fetch(&priv->ref_count, 1, __ATOMIC_RELAXED);
	g_mutex_unlock(&priv->lock);
	GThread *thread = g_thread_try_new("gthread-pool", dtk_pool_worker, priv, error);
	g_mutex_lock(&priv->lock);
	if (!thread) {
		priv->num_threads--;
		dtk_pool_priv_unref(priv);
		return FALSE;
	}
	g_thread_unref(thread);
	return TRUE;
}

static void dtk_pool_insert_locked(DTKPoolPriv *priv, gpointer data)
{
	if (priv->sort_func) {
		GList *l = priv->queue.head;
		while (l && priv->sort_func(l->data, data, priv->sort_data) <= 0)
			l = l->next;
		if (!l)
			g_queue_push_tail(&priv->queue, data);
		else if (l->prev)
			g_queue_insert_after(&priv->queue, l->prev, data);
		else
			g_queue_push_head(&priv->queue, data);
	} else {
		g_queue_push_tail(&priv->queue, data);
	}
	g_cond_signal(&priv->cond);
}

GThreadPool *g_thread_pool_new_full(GFunc func, gpointer user_data, GDestroyNotify item_free,
				    gint max_threads, gboolean exclusive, GError **error)
{
	(void)item_free;
	if (!func) {
		if (error)
			g_set_error_literal(error, G_THREAD_ERROR, G_THREAD_ERROR_AGAIN,
					    "Thread pool function is NULL");
		return NULL;
	}
	GThreadPool *pool = g_malloc0(sizeof(*pool));
	pool->func = func;
	pool->user_data = user_data;
	pool->exclusive = exclusive;
	DTKPoolPriv *priv = g_malloc0(sizeof(*priv));
	priv->func = func;
	priv->user_data = user_data;
	pool->priv = priv;
	g_mutex_init(&priv->lock);
	g_cond_init(&priv->cond);
	priv->max_threads = max_threads == -1 ? -1 : (max_threads < 1 ? 1 : max_threads);
	priv->running = TRUE;
	priv->ref_count = 1;
	if (exclusive) {
		gint target = max_threads < 1 ? 1 : max_threads;
		priv->max_threads = target;
		g_mutex_lock(&priv->lock);
		for (gint i = 0; i < target; i++) {
			if (!dtk_pool_start_thread_locked(priv, error)) {
				g_mutex_unlock(&priv->lock);
				pool->priv = NULL;
				g_mutex_lock(&priv->lock);
				priv->running = FALSE;
				g_cond_broadcast(&priv->cond);
				g_mutex_unlock(&priv->lock);
				/* Existing workers hold refs and will free priv. */
				g_free(pool);
				return NULL;
			}
		}
		g_mutex_unlock(&priv->lock);
	}
	return pool;
}

GThreadPool *g_thread_pool_new(GFunc func, gpointer user_data, gint max_threads,
			       gboolean exclusive, GError **error)
{
	return g_thread_pool_new_full(func, user_data, NULL, max_threads, exclusive, error);
}

void g_thread_pool_free(GThreadPool *pool, gboolean immediate, gboolean wait_)
{
	if (!pool)
		return;
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	priv->running = FALSE;
	if (immediate)
		g_queue_clear(&priv->queue);
	g_cond_broadcast(&priv->cond);
	if (wait_) {
		while (priv->num_threads > 0)
			g_cond_wait(&priv->cond, &priv->lock);
	}
	g_mutex_unlock(&priv->lock);
	dtk_pool_priv_unref(priv);
	g_free(pool);
}

gboolean g_thread_pool_push(GThreadPool *pool, gpointer data, GError **error)
{
	if (!pool) {
		if (error && !*error)
			g_set_error_literal(error, G_THREAD_ERROR, G_THREAD_ERROR_AGAIN,
					    "Thread pool is NULL");
		return FALSE;
	}
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	if (!priv->running) {
		g_mutex_unlock(&priv->lock);
		if (error && !*error)
			g_set_error_literal(error, G_THREAD_ERROR, G_THREAD_ERROR_AGAIN,
					    "Thread pool is not running");
		return FALSE;
	}
	dtk_pool_insert_locked(priv, data);
	if (!dtk_pool_start_thread_locked(priv, error)) {
		/* Remove the item we just queued if no worker could be started. */
		GList *link = g_queue_find_link(&priv->queue, data);
		if (link)
			g_queue_delete_link(&priv->queue, link);
		g_mutex_unlock(&priv->lock);
		return FALSE;
	}
	g_mutex_unlock(&priv->lock);
	return TRUE;
}

guint g_thread_pool_unprocessed(GThreadPool *pool)
{
	if (!pool)
		return 0;
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	guint n = priv->queue.length;
	g_mutex_unlock(&priv->lock);
	return n;
}

void g_thread_pool_set_sort_function(GThreadPool *pool, GCompareDataFunc func, gpointer user_data)
{
	if (!pool)
		return;
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	priv->sort_func = func;
	priv->sort_data = user_data;
	if (func && priv->queue.length > 1)
		g_queue_sort(&priv->queue, func, user_data);
	g_mutex_unlock(&priv->lock);
}

gboolean g_thread_pool_move_to_front(GThreadPool *pool, gpointer data)
{
	if (!pool)
		return FALSE;
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	GList *link = g_queue_find_link(&priv->queue, data);
	if (!link) {
		g_mutex_unlock(&priv->lock);
		return FALSE;
	}
	g_queue_unlink(&priv->queue, link);
	g_queue_push_head_link(&priv->queue, link);
	g_cond_signal(&priv->cond);
	g_mutex_unlock(&priv->lock);
	return TRUE;
}

gboolean g_thread_pool_set_max_threads(GThreadPool *pool, gint max_threads, GError **error)
{
	if (!pool)
		return FALSE;
	DTKPoolPriv *priv = pool->priv;
	if (max_threads < -1) {
		if (error && !*error)
			g_set_error_literal(error, G_THREAD_ERROR, G_THREAD_ERROR_AGAIN,
					    "Invalid max_threads value");
		return FALSE;
	}
	g_mutex_lock(&priv->lock);
	priv->max_threads = max_threads == -1 ? -1 : (max_threads < 1 ? 1 : max_threads);
	g_mutex_unlock(&priv->lock);
	return TRUE;
}

gint g_thread_pool_get_max_threads(GThreadPool *pool)
{
	if (!pool)
		return 0;
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	gint n = priv->max_threads;
	g_mutex_unlock(&priv->lock);
	return n;
}

guint g_thread_pool_get_num_threads(GThreadPool *pool)
{
	if (!pool)
		return 0;
	DTKPoolPriv *priv = pool->priv;
	g_mutex_lock(&priv->lock);
	guint n = priv->num_threads;
	g_mutex_unlock(&priv->lock);
	return n;
}

static GMutex dtk_pool_global_lock;
static gint dtk_max_unused_threads = 8;
static guint dtk_max_idle_time = 15 * 1000;

void g_thread_pool_set_max_unused_threads(gint max_threads)
{
	g_mutex_lock(&dtk_pool_global_lock);
	dtk_max_unused_threads = max_threads;
	g_mutex_unlock(&dtk_pool_global_lock);
}

gint g_thread_pool_get_max_unused_threads(void)
{
	g_mutex_lock(&dtk_pool_global_lock);
	gint n = dtk_max_unused_threads;
	g_mutex_unlock(&dtk_pool_global_lock);
	return n;
}

guint g_thread_pool_get_num_unused_threads(void)
{
	return 0;
}

void g_thread_pool_stop_unused_threads(void)
{
}

void g_thread_pool_set_max_idle_time(guint interval)
{
	g_mutex_lock(&dtk_pool_global_lock);
	dtk_max_idle_time = interval;
	g_mutex_unlock(&dtk_pool_global_lock);
}

guint g_thread_pool_get_max_idle_time(void)
{
	g_mutex_lock(&dtk_pool_global_lock);
	guint n = dtk_max_idle_time;
	g_mutex_unlock(&dtk_pool_global_lock);
	return n;
}

/* ------------------------------------------------------------------ */
/* Deprecated static mutex/private compatibility                       */
/* ------------------------------------------------------------------ */

void g_static_mutex_lock(GStaticMutex *mutex)
{
	pthread_mutex_lock(&mutex->impl);
}

gboolean g_static_mutex_trylock(GStaticMutex *mutex)
{
	return pthread_mutex_trylock(&mutex->impl) == 0;
}

void g_static_mutex_unlock(GStaticMutex *mutex)
{
	pthread_mutex_unlock(&mutex->impl);
}

gpointer g_static_private_get(GStaticPrivate *private_key)
{
	if (!private_key)
		return NULL;
	return g_private_get(&private_key->priv);
}

void g_static_private_set(GStaticPrivate *private_key, gpointer data, GDestroyNotify notify)
{
	if (!private_key)
		return;
	if (notify && !private_key->priv.notify)
		private_key->priv.notify = notify;
	g_private_set(&private_key->priv, data);
}

void g_static_private_free(GStaticPrivate *private_key)
{
	(void)private_key;
}
