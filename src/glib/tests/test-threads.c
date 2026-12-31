/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared main-context and threading stress/semantics test (DTK and system
 * GLib 2.90): ownership, recursive dispatch, cross-thread invoke, GThread
 * lifetime/naming, GOnce, GCond, GAsyncQueue FIFO/timeout, GThreadPool, GRand.
 */
#include <glib.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
	GMainContext *ctx;
	gint in_dispatch;
	gint nested_b;
	gint count_a;
	gint b_pending;
} RecurseState;

typedef struct {
	GSource source;
	RecurseState *st;
} RecurseSource;

static gboolean recurse_prepare(GSource *source, gint *timeout)
{
	RecurseSource *rs = (RecurseSource *)source;
	RecurseState *st = rs->st;
	if (timeout)
		*timeout = 0;
	if (g_source_get_can_recurse(source))
		return st->in_dispatch < 2;
	return st->count_a == 0;
}

static gboolean recurse_check(GSource *source)
{
	return recurse_prepare(source, NULL);
}

static gboolean recurse_dispatch(GSource *source, GSourceFunc cb, gpointer data)
{
	(void)cb; (void)data;
	RecurseSource *rs = (RecurseSource *)source;
	RecurseState *st = rs->st;
	st->count_a++;
	if (st->count_a == 1)
		st->b_pending = 1;
	st->in_dispatch++;
	if (st->in_dispatch == 1 && g_source_get_can_recurse(source)) {
		/* Recursive source remains ready and may dispatch again, while the
		 * nested iteration also dispatches the high-priority idle B. */
		g_main_context_iteration(st->ctx, FALSE);
	} else if (st->in_dispatch == 1) {
		g_main_context_iteration(st->ctx, FALSE);
	}
	st->in_dispatch--;
	return G_SOURCE_REMOVE;
}

static GSourceFuncs recurse_funcs = {
	.prepare = recurse_prepare,
	.check = recurse_check,
	.dispatch = recurse_dispatch,
	.finalize = NULL,
};

typedef struct {
	GSource source;
	RecurseState *st;
} NestedSource;

static gboolean nested_prepare(GSource *source, gint *timeout)
{
	NestedSource *ns = (NestedSource *)source;
	if (timeout)
		*timeout = 0;
	return ns->st->b_pending != 0;
}

static gboolean nested_dispatch(GSource *source, GSourceFunc cb, gpointer data)
{
	(void)cb; (void)data;
	NestedSource *ns = (NestedSource *)source;
	ns->st->nested_b++;
	ns->st->b_pending = 0;
	return G_SOURCE_REMOVE;
}

static gboolean nested_check(GSource *source)
{
	return nested_prepare(source, NULL);
}

static GSourceFuncs nested_funcs = {
	.prepare = nested_prepare,
	.check = nested_check,
	.dispatch = nested_dispatch,
	.finalize = NULL,
};

static void test_recursive_dispatch(void)
{
	for (int allow = 0; allow <= 1; allow++) {
		GMainContext *ctx = g_main_context_new();
		RecurseState st = { .ctx = ctx };
		/* B becomes ready only while A is dispatching. */
		NestedSource *ns = (NestedSource *)g_source_new(&nested_funcs, sizeof(NestedSource));
		ns->st = &st;
		g_source_set_priority((GSource *)ns, G_PRIORITY_DEFAULT_IDLE);
		g_source_attach((GSource *)ns, ctx);
		g_source_unref((GSource *)ns);
		RecurseSource *rs = (RecurseSource *)g_source_new(&recurse_funcs, sizeof(RecurseSource));
		rs->st = &st;
		g_source_set_can_recurse((GSource *)rs, allow ? TRUE : FALSE);
		assert(g_source_get_can_recurse((GSource *)rs) == (allow ? TRUE : FALSE));
		g_source_set_priority((GSource *)rs, G_PRIORITY_HIGH);
		g_source_attach((GSource *)rs, ctx);
		g_source_unref((GSource *)rs);
		assert(g_main_context_iteration(ctx, FALSE));
		if (allow) {
			assert(st.count_a == 2);
			assert(st.nested_b == 0);
			assert(g_main_context_iteration(ctx, FALSE));
			assert(st.nested_b == 1);
		} else {
			assert(st.count_a == 1);
			assert(st.nested_b == 1);
		}
		g_main_context_unref(ctx);
	}
}

typedef struct {
	GMainContext *ctx;
	GMutex mutex;
	gint remaining;
	gint wrong_thread;
} InvokeStress;

static gboolean invoke_stress_cb(gpointer data)
{
	InvokeStress *st = data;
	if (!g_main_context_is_owner(st->ctx))
		__atomic_add_fetch(&st->wrong_thread, 1, __ATOMIC_RELAXED);
	g_mutex_lock(&st->mutex);
	st->remaining--;
	g_mutex_unlock(&st->mutex);
	return G_SOURCE_REMOVE;
}

static gpointer invoke_stress_worker(gpointer data)
{
	InvokeStress *st = data;
	for (int i = 0; i < 150; i++)
		g_main_context_invoke_full(st->ctx, G_PRIORITY_DEFAULT,
					   invoke_stress_cb, st, NULL);
	return NULL;
}

typedef struct {
	GMainContext *ctx;
	gboolean acquired;
} OwnerProbe;

static gpointer owner_probe_worker(gpointer data)
{
	OwnerProbe *p = data;
	p->acquired = g_main_context_acquire(p->ctx);
	if (p->acquired)
		g_main_context_release(p->ctx);
	return NULL;
}

static void test_context_ownership_and_invoke_stress(void)
{
	GMainContext *ctx = g_main_context_new();
	assert(!g_main_context_is_owner(ctx));
	assert(g_main_context_acquire(ctx));
	assert(g_main_context_is_owner(ctx));
	assert(g_main_context_acquire(ctx)); /* recursive */
	assert(g_main_context_is_owner(ctx));
	g_main_context_release(ctx);
	assert(g_main_context_is_owner(ctx));
	g_main_context_release(ctx);
	assert(!g_main_context_is_owner(ctx));

	/* Pop/push thread-default stack. */
	GMainContext *ctx2 = g_main_context_new();
	g_main_context_push_thread_default(ctx);
	assert(g_main_context_get_thread_default() == ctx);
	g_main_context_push_thread_default(ctx2);
	assert(g_main_context_get_thread_default() == ctx2);
	g_main_context_pop_thread_default(ctx2);
	assert(g_main_context_get_thread_default() == ctx);
	g_main_context_pop_thread_default(ctx);

	InvokeStress st = { .ctx = ctx, .remaining = 4 * 150 };
	g_mutex_init(&st.mutex);
	GThread *workers[4];
	for (int i = 0; i < 4; i++)
		workers[i] = g_thread_new("invoke-worker", invoke_stress_worker, &st);
	int iterations = 0;
	while (st.remaining > 0 && iterations++ < 200000) {
		/* Blocking iteration must wait until an invoke arrives. */
		g_main_context_iteration(ctx, TRUE);
	}
	assert(st.remaining == 0);
	assert(st.wrong_thread == 0);
	for (int i = 0; i < 4; i++)
		g_thread_join(workers[i]);
	g_mutex_clear(&st.mutex);

	/* Worker acquire must fail while main owns the context. */
	assert(g_main_context_acquire(ctx));
	OwnerProbe probe = { .ctx = ctx, .acquired = TRUE };
	GThread *t = g_thread_new("owner-probe", owner_probe_worker, &probe);
	g_thread_join(t);
	assert(!probe.acquired);
	g_main_context_release(ctx);

	/* A worker invoke must wake a blocking main context iteration and the
	 * callback must run while the context is owned by this thread. */
	gint woke = 0;
	InvokeStress single = { .ctx = ctx, .remaining = 150 };
	g_mutex_init(&single.mutex);
	GThread *w = g_thread_new("single-invoke", invoke_stress_worker, &single);
	while (single.remaining > 0)
		(void)g_main_context_iteration(ctx, TRUE);
	g_thread_join(w);
	assert(single.remaining == 0 && single.wrong_thread == 0);
	g_mutex_clear(&single.mutex);
	(void)woke;

	g_main_context_unref(ctx2);
	g_main_context_unref(ctx);
}

static gpointer named_thread_func(gpointer data)
{
	(void)data;
	gchar name[32] = "";
	const gchar *n = g_thread_get_name(g_thread_self());
	if (n)
		g_strlcpy(name, n, sizeof(name));
	assert(strcmp(name, "named-thread") == 0);
	return (gpointer)0x1234;
}

static gpointer sleeper_thread(gpointer data)
{
	(void)data;
	g_usleep(1000);
	return NULL;
}

static void test_thread_lifetime_and_names(void)
{
	GThread *t = g_thread_new("named-thread", named_thread_func, NULL);
	assert(t != NULL);
	gpointer ret = g_thread_join(t);
	assert(ret == (gpointer)0x1234);

	/* Unref running threads before they finish: TLS destructor releases the
	 * last self reference and detaches cleanly. */
	for (int i = 0; i < 64; i++) {
		GThread *r = g_thread_new("short", sleeper_thread, NULL);
		if (r)
			g_thread_unref(r);
	}
	g_usleep(50000);
}

static gint once_hits;
static GMutex once_mutex;
static gpointer once_func(gpointer data)
{
	(void)data;
	g_usleep(2000);
	g_mutex_lock(&once_mutex);
	once_hits++;
	g_mutex_unlock(&once_mutex);
	return (gpointer)0x5555;
}
static GOnce once = G_ONCE_INIT;
static gpointer once_worker(gpointer data)
{
	(void)data;
	return g_once(&once, once_func, NULL);
}
static void test_once_concurrent(void)
{
	GThread *threads[8];
	for (int i = 0; i < 8; i++)
		threads[i] = g_thread_new("once", once_worker, NULL);
	for (int i = 0; i < 8; i++)
		assert(g_thread_join(threads[i]) == (gpointer)0x5555);
	assert(once_hits == 1);
}

static gint cmp_int_data(gconstpointer a, gconstpointer b, gpointer user_data)
{
	(void)user_data;
	return GPOINTER_TO_INT(a) - GPOINTER_TO_INT(b);
}

static void test_cond_and_async_queue(void)
{
	GCond cond;
	GMutex mutex;
	g_mutex_init(&mutex);
	g_cond_init(&cond);
	gint64 start = g_get_monotonic_time();
	g_mutex_lock(&mutex);
	gboolean signalled = g_cond_wait_until(&cond, &mutex, g_get_monotonic_time() + 25000);
	g_mutex_unlock(&mutex);
	gint64 elapsed = g_get_monotonic_time() - start;
	assert(!signalled);
	assert(elapsed >= 15000 && elapsed < 2000000);
	g_cond_clear(&cond);
	g_mutex_clear(&mutex);

	GAsyncQueue *q = g_async_queue_new();
	g_async_queue_push(q, GINT_TO_POINTER(10));
	g_async_queue_push(q, GINT_TO_POINTER(20));
	g_async_queue_push_front(q, GINT_TO_POINTER(5));
	assert(GPOINTER_TO_INT(g_async_queue_pop(q)) == 5);
	assert(GPOINTER_TO_INT(g_async_queue_pop(q)) == 10);
	assert(GPOINTER_TO_INT(g_async_queue_pop(q)) == 20);
	g_async_queue_lock(q);
	g_async_queue_push_unlocked(q, GINT_TO_POINTER(40));
	g_async_queue_push_unlocked(q, GINT_TO_POINTER(20));
	g_async_queue_push_unlocked(q, GINT_TO_POINTER(30));
	g_async_queue_sort_unlocked(q, cmp_int_data, NULL);
	g_async_queue_unlock(q);
	assert(GPOINTER_TO_INT(g_async_queue_pop(q)) == 20);
	assert(GPOINTER_TO_INT(g_async_queue_pop(q)) == 30);
	assert(GPOINTER_TO_INT(g_async_queue_pop(q)) == 40);
	start = g_get_monotonic_time();
	assert(g_async_queue_timeout_pop(q, 20000) == NULL);
	elapsed = g_get_monotonic_time() - start;
	assert(elapsed >= 10000 && elapsed < 2000000);
	g_async_queue_unref(q);
}

typedef struct {
	gint total;
	volatile gint processed;
} PoolState;

static void pool_task(gpointer data, gpointer user_data)
{
	PoolState *st = user_data;
	(void)data;
	g_usleep(50);
	__atomic_add_fetch(&st->processed, 1, __ATOMIC_RELAXED);
}

static void test_thread_pool(void)
{
	PoolState st = { .total = 400, .processed = 0 };
	GError *error = NULL;
	GThreadPool *pool = g_thread_pool_new(pool_task, &st, 4, FALSE, &error);
	assert(pool != NULL && error == NULL);
	for (int i = 0; i < st.total; i++) {
		assert(g_thread_pool_push(pool, GINT_TO_POINTER(i + 1), &error));
		assert(error == NULL);
	}
	int guard = 0;
	while (__atomic_load_n(&st.processed, __ATOMIC_RELAXED) < st.total && guard++ < 5000)
		g_usleep(1000);
	assert(st.processed == st.total);
	assert(g_thread_pool_unprocessed(pool) == 0);
	g_thread_pool_free(pool, FALSE, TRUE);
}

static gint log_count;
static gchar log_last[64];
static void test_log_handler(const gchar *domain, GLogLevelFlags level,
			     const gchar *message, gpointer data)
{
	(void)domain; (void)level; (void)data;
	log_count++;
	g_strlcpy(log_last, message, sizeof(log_last));
}

static void test_rand_and_log(void)
{
	GRand *a = g_rand_new_with_seed(42);
	GRand *b = g_rand_new_with_seed(42);
	for (int i = 0; i < 100; i++)
		assert(g_rand_int(a) == g_rand_int(b));
	GRand *c = g_rand_copy(a);
	assert(g_rand_int(a) == g_rand_int(c));
	for (int i = 0; i < 100; i++) {
		gint32 v = g_rand_int_range(a, 10, 20);
		assert(v >= 10 && v < 20);
		gdouble d = g_rand_double_range(a, -2.0, 3.0);
		assert(d >= -2.0 && d < 3.0);
	}
	g_rand_free(a);
	g_rand_free(b);
	g_rand_free(c);

	guint id = g_log_set_handler("core-test", G_LOG_LEVEL_WARNING, test_log_handler, NULL);
	g_log("core-test", G_LOG_LEVEL_WARNING, "boom %d", 7);
	assert(log_count == 1);
	assert(strcmp(log_last, "boom 7") == 0);
	g_log_remove_handler("core-test", id);
}

int main(void)
{
	test_context_ownership_and_invoke_stress();
	test_recursive_dispatch();
	test_thread_lifetime_and_names();
	test_once_concurrent();
	test_cond_and_async_queue();
	test_thread_pool();
	test_rand_and_log();
	printf("test-threads: OK\n");
	return 0;
}
