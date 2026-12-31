/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GIO core async test (DTK and system GLib 2.90):
 * GAsyncResult as an interface with custom implementer, interface vfunc
 * dispatch, GTask completion contexts, propagation, cancellation/error paths.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* --- custom GAsyncResult implementer --- */

typedef struct {
	GObject parent_instance;
	gpointer user_data;
	GObject *source;
	gpointer tag;
} TestAsyncResult;

typedef struct {
	GObjectClass parent_class;
} TestAsyncResultClass;

static gpointer test_result_get_user_data(GAsyncResult *res)
{
	return ((TestAsyncResult *)res)->user_data;
}

static GObject *test_result_get_source_object(GAsyncResult *res)
{
	TestAsyncResult *self = (TestAsyncResult *)res;
	return self->source ? g_object_ref(self->source) : NULL;
}

static gboolean test_result_is_tagged(GAsyncResult *res, gpointer tag)
{
	return ((TestAsyncResult *)res)->tag == tag;
}

static void test_result_iface_init(GAsyncResultIface *iface)
{
	iface->get_user_data = test_result_get_user_data;
	iface->get_source_object = test_result_get_source_object;
	iface->is_tagged = test_result_is_tagged;
}

G_DEFINE_TYPE_WITH_CODE(TestAsyncResult, test_async_result, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ASYNC_RESULT, test_result_iface_init))
static void test_async_result_init(TestAsyncResult *self) { (void)self; }
static void test_async_result_class_init(TestAsyncResultClass *klass) { (void)klass; }

static void test_async_result_interface(void)
{
	assert(G_TYPE_IS_INTERFACE(G_TYPE_ASYNC_RESULT));
	GObject *src = g_object_new(G_TYPE_OBJECT, NULL);
	int marker = 99;
	TestAsyncResult *res = g_object_new(test_async_result_get_type(), NULL);
	res->user_data = &marker;
	res->source = src;
	res->tag = &marker;
	assert(G_IS_ASYNC_RESULT(res));
	assert(g_async_result_get_user_data(G_ASYNC_RESULT(res)) == &marker);
	assert(g_async_result_is_tagged(G_ASYNC_RESULT(res), &marker));
	assert(!g_async_result_is_tagged(G_ASYNC_RESULT(res), &res));
	GObject *got = g_async_result_get_source_object(G_ASYNC_RESULT(res));
	assert(got == src);
	g_object_unref(got);
	assert(!g_async_result_legacy_propagate_error(G_ASYNC_RESULT(res), NULL));
	g_object_unref(res);
	g_object_unref(src);
}

/* --- GTask completion, propagation and thread-default context --- */

typedef struct {
	volatile gint remaining;
	GMainContext *expected_ctx;
	gint wrong_ctx;
	gint callback_count;
	gpointer expected_tag;
} TaskTest;

static gboolean task_quit_cb(gpointer data)
{
	(void)data;
	return G_SOURCE_REMOVE;
}

static void task_int_cb(GObject *source, GAsyncResult *res, gpointer user_data)
{
	TaskTest *st = user_data;
	GError *error = NULL;
	assert(g_task_is_valid(res, source));
	assert(g_async_result_get_user_data(res) == st);
	assert(g_async_result_is_tagged(res, st->expected_tag));
	GObject *got = g_async_result_get_source_object(res);
	assert(got == source);
	g_object_unref(got);
	gssize value = g_task_propagate_int(G_TASK(res), &error);
	assert(error == NULL && value == 42);
	if (st->expected_ctx && !g_main_context_is_owner(st->expected_ctx))
		__atomic_add_fetch(&st->wrong_ctx, 1, __ATOMIC_RELAXED);
	__atomic_add_fetch(&st->callback_count, 1, __ATOMIC_RELAXED);
	__atomic_sub_fetch(&st->remaining, 1, __ATOMIC_RELAXED);
}

static void task_int_worker(GTask *task, gpointer source_object, gpointer task_data,
			    GCancellable *cancellable)
{
	(void)source_object; (void)task_data; (void)cancellable;
	g_task_return_int(task, 42);
}

static void task_error_cb(GObject *source, GAsyncResult *res, gpointer user_data)
{
	TaskTest *st = user_data;
	(void)source;
	GError *error = NULL;
	gssize value = g_task_propagate_int(G_TASK(res), &error);
	assert(value == -1);
	assert(error != NULL);
	assert(error->code == G_IO_ERROR_CANCELLED);
	g_clear_error(&error);
	__atomic_add_fetch(&st->callback_count, 1, __ATOMIC_RELAXED);
	__atomic_sub_fetch(&st->remaining, 1, __ATOMIC_RELAXED);
}

static void task_error_worker(GTask *task, gpointer source_object, gpointer task_data,
			      GCancellable *cancellable)
{
	(void)source_object; (void)task_data; (void)cancellable;
	g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_CANCELLED, "cancelled");
}

static void task_pointer_cb(GObject *source, GAsyncResult *res, gpointer user_data)
{
	TaskTest *st = user_data;
	(void)source;
	GError *error = NULL;
	gchar *str = g_task_propagate_pointer(G_TASK(res), &error);
	assert(error == NULL && str != NULL && strcmp(str, "payload") == 0);
	g_free(str);
	__atomic_add_fetch(&st->callback_count, 1, __ATOMIC_RELAXED);
	__atomic_sub_fetch(&st->remaining, 1, __ATOMIC_RELAXED);
}

static void task_pointer_worker(GTask *task, gpointer source_object, gpointer task_data,
				GCancellable *cancellable)
{
	(void)source_object; (void)task_data; (void)cancellable;
	g_task_return_pointer(task, g_strdup("payload"), g_free);
}

static void drain_context(GMainContext *ctx, TaskTest *st)
{
	GSource *guard = g_timeout_source_new(3000);
	g_source_set_priority(guard, G_PRIORITY_HIGH);
	g_source_set_callback(guard, task_quit_cb, NULL, NULL);
	g_source_attach(guard, ctx);
	g_source_unref(guard);
	int guard_iter = 0;
	while (__atomic_load_n(&st->remaining, __ATOMIC_ACQUIRE) > 0 && guard_iter++ < 100000) {
		g_main_context_iteration(ctx, TRUE);
	}
	assert(st->remaining == 0);
}

static void test_gtask_core(void)
{
	GObject *source = g_object_new(G_TYPE_OBJECT, NULL);
	GMainContext *ctx = g_main_context_new();
	TaskTest st = {
		.remaining = 0, .expected_ctx = ctx, .wrong_ctx = 0,
		.callback_count = 0, .expected_tag = (gpointer)task_int_cb
	};

	/* Completion delivered to the thread-default context captured at
	 * g_task_new(), on many concurrent worker tasks. */
	g_main_context_push_thread_default(ctx);
	const int N = 40;
	for (int i = 0; i < N; i++) {
		__atomic_add_fetch(&st.remaining, 1, __ATOMIC_RELAXED);
		GTask *task = g_task_new(source, NULL, task_int_cb, &st);
		g_task_set_source_tag(task, (gpointer)task_int_cb);
		g_task_run_in_thread(task, task_int_worker);
		g_object_unref(task);
	}

	for (int i = 0; i < 10; i++) {
		__atomic_add_fetch(&st.remaining, 1, __ATOMIC_RELAXED);
		GTask *task = g_task_new(source, NULL, task_pointer_cb, &st);
		g_task_set_source_tag(task, (gpointer)task_pointer_cb);
		g_task_set_task_data(task, g_strdup("task-data"), g_free);
		g_task_run_in_thread(task, task_pointer_worker);
		g_object_unref(task);
	}
	for (int i = 0; i < 10; i++) {
		__atomic_add_fetch(&st.remaining, 1, __ATOMIC_RELAXED);
		GTask *task = g_task_new(source, NULL, task_error_cb, &st);
		g_task_set_source_tag(task, (gpointer)task_error_cb);
		g_task_run_in_thread(task, task_error_worker);
		g_object_unref(task);
	}
	g_main_context_pop_thread_default(ctx);
	drain_context(ctx, &st);
	assert(st.callback_count == N + 20);
	assert(st.wrong_ctx == 0);

	/* Cancellation precheck turns a successful return into a cancel error. */
	GCancellable *cancel = g_cancellable_new();
	g_cancellable_cancel(cancel);
	__atomic_add_fetch(&st.remaining, 1, __ATOMIC_RELAXED);
	g_main_context_push_thread_default(ctx);
	GTask *ctask = g_task_new(source, cancel, task_error_cb, &st);
	g_task_set_source_tag(ctask, (gpointer)task_error_cb);
	g_task_return_boolean(ctask, TRUE);
	g_main_context_pop_thread_default(ctx);
	g_object_unref(ctask);
	drain_context(ctx, &st);
	g_object_unref(cancel);

	/* run_in_thread_sync completes synchronously; the callback is not
	 * invoked and the result is propagated directly from the caller. */
	GTask *stask = g_task_new(source, NULL, NULL, NULL);
	g_task_set_source_tag(stask, (gpointer)task_int_cb);
	g_task_run_in_thread_sync(stask, task_int_worker);
	assert(g_task_get_completed(stask));
	GError *sync_error = NULL;
	gssize sync_result = g_task_propagate_int(stask, &sync_error);
	assert(sync_error == NULL && sync_result == 42);
	g_object_unref(stask);

	/* report_new_error path */
	/* (use regular error path with source tag already covered) */

	g_object_unref(source);
	g_main_context_unref(ctx);
}

int main(void)
{
	test_async_result_interface();
	test_gtask_core();
	printf("test-gio-core: OK\n");
	return 0;
}
