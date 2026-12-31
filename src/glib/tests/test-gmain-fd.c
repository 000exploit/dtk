/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GMainContext/GSource fd integration test (DTK and system GLib 2.90):
 * custom sources using g_source_add_poll with pipe fds, g_source_add_unix_fd
 * with socketpair/eventfd fds, blocking GMainLoop wakeups from worker threads,
 * prepare/query/check/dispatch with GPollFD arrays, priorities and timeouts.
 */
#include <glib.h>

#include <assert.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

typedef struct {
	GSource source;
	GPollFD fd;
	GMainLoop *loop;
	gint count;
	gchar last;
} PipeSource;

static gboolean pipe_prepare(GSource *source, gint *timeout)
{
	(void)source;
	*timeout = -1;
	return FALSE;
}

static gboolean pipe_check(GSource *source)
{
	PipeSource *ps = (PipeSource *)source;
	return (ps->fd.revents & G_IO_IN) != 0;
}

static gboolean pipe_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	PipeSource *ps = (PipeSource *)source;
	(void)callback;
	(void)user_data;
	if (ps->fd.revents & G_IO_IN) {
		gchar c = 0;
		ssize_t n = read(ps->fd.fd, &c, 1);
		if (n == 1) {
			ps->last = c;
			ps->count++;
		}
		if (ps->loop)
			g_main_loop_quit(ps->loop);
	}
	return G_SOURCE_CONTINUE;
}

static GSourceFuncs pipe_funcs = {
	.prepare = pipe_prepare,
	.check = pipe_check,
	.dispatch = pipe_dispatch,
	.finalize = NULL,
};

typedef struct {
	GSource source;
	gpointer tag;
	gint fd;
	GMainLoop *loop;
	gint count;
	gchar last;
} UnixFdSource;

static gboolean unix_prepare(GSource *source, gint *timeout)
{
	(void)source;
	*timeout = -1;
	return FALSE;
}

static gboolean unix_check(GSource *source)
{
	UnixFdSource *us = (UnixFdSource *)source;
	if (!us->tag)
		return FALSE;
	GIOCondition cond = g_source_query_unix_fd(source, us->tag);
	return (cond & G_IO_IN) != 0;
}

static gboolean unix_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	UnixFdSource *us = (UnixFdSource *)source;
	(void)callback;
	(void)user_data;
	if (us->tag && (g_source_query_unix_fd(source, us->tag) & G_IO_IN)) {
		gchar c = 0;
		ssize_t n = read(us->fd, &c, 1);
		if (n == 1) {
			us->last = c;
			us->count++;
		}
		if (us->loop)
			g_main_loop_quit(us->loop);
	}
	return G_SOURCE_CONTINUE;
}

static GSourceFuncs unix_funcs = {
	.prepare = unix_prepare,
	.check = unix_check,
	.dispatch = unix_dispatch,
	.finalize = NULL,
};

typedef struct {
	GSource source;
	gpointer tag;
	gint fd;
	guint64 value;
	gboolean fired;
} EventfdSource;

static gboolean eventfd_prepare(GSource *source, gint *timeout)
{
	(void)source;
	*timeout = -1;
	return FALSE;
}

static gboolean eventfd_check(GSource *source)
{
	EventfdSource *es = (EventfdSource *)source;
	return (g_source_query_unix_fd(source, es->tag) & G_IO_IN) != 0;
}

static gboolean eventfd_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	EventfdSource *es = (EventfdSource *)source;
	(void)callback;
	(void)user_data;
	guint64 v = 0;
	if (read(es->fd, &v, sizeof(v)) == (ssize_t)sizeof(v)) {
		es->value = v;
		es->fired = TRUE;
	}
	return G_SOURCE_CONTINUE;
}

static GSourceFuncs eventfd_funcs = {
	.prepare = eventfd_prepare,
	.check = eventfd_check,
	.dispatch = eventfd_dispatch,
	.finalize = NULL,
};

typedef struct {
	int fd;
	char ch;
	gint64 sleep_us;
} WriterArg;

static gpointer fd_writer_thread(gpointer data)
{
	WriterArg *arg = data;
	g_usleep((gulong)arg->sleep_us);
	if (arg->ch == 0) {
		guint64 one = 1;
		ssize_t n = write(arg->fd, &one, sizeof(one));
		(void)n;
	} else {
		ssize_t n = write(arg->fd, &arg->ch, 1);
		(void)n;
	}
	return NULL;
}

static void test_pipe_poll_blocking(void)
{
	int p[2];
	assert(pipe(p) == 0);
	PipeSource *ps = (PipeSource *)g_source_new(&pipe_funcs, sizeof(PipeSource));
	ps->fd.fd = p[0];
	ps->fd.events = G_IO_IN;
	ps->fd.revents = 0;
	g_source_add_poll((GSource *)ps, &ps->fd);
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	ps->loop = loop;
	guint id = g_source_attach((GSource *)ps, NULL);
	assert(id != 0);

	WriterArg arg = { .fd = p[1], .ch = 'A', .sleep_us = 60000 };
	GThread *thread = g_thread_new("pipe-writer", fd_writer_thread, &arg);
	gint64 start = g_get_monotonic_time();
	clock_t cpu_start = clock();
	g_main_loop_run(loop);
	gint64 elapsed = g_get_monotonic_time() - start;
	double cpu_elapsed = (double)(clock() - cpu_start) / CLOCKS_PER_SEC;
	assert(ps->count == 1 && ps->last == 'A');
	assert(elapsed >= 40000);
	assert(elapsed < 2000000);
	/* Blocking poll must not spin/burn CPU while waiting. */
	assert(cpu_elapsed < 0.050);
	g_thread_join(thread);

	g_source_destroy((GSource *)ps);
	g_source_unref((GSource *)ps);
	g_main_loop_unref(loop);
	close(p[0]);
	close(p[1]);
}

static void test_unix_fd_socketpair(void)
{
	int sv[2];
	assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
	GMainContext *ctx = g_main_context_new();
	UnixFdSource *us = (UnixFdSource *)g_source_new(&unix_funcs, sizeof(UnixFdSource));
	us->fd = sv[0];
	us->tag = g_source_add_unix_fd((GSource *)us, sv[0], G_IO_IN);
	assert(us->tag != NULL);
	guint id = g_source_attach((GSource *)us, ctx);
	assert(id != 0);

	ssize_t n = write(sv[1], "X", 1);
	assert(n == 1);
	assert(g_main_context_iteration(ctx, FALSE));
	assert(us->count == 1 && us->last == 'X');

	us->loop = g_main_loop_new(ctx, FALSE);
	WriterArg arg = { .fd = sv[1], .ch = 'Y', .sleep_us = 40000 };
	GThread *thread = g_thread_new("sock-writer", fd_writer_thread, &arg);
	gint64 start = g_get_monotonic_time();
	g_main_loop_run(us->loop);
	gint64 elapsed = g_get_monotonic_time() - start;
	assert(us->count == 2 && us->last == 'Y');
	assert(elapsed >= 25000 && elapsed < 2000000);
	g_thread_join(thread);

	g_source_modify_unix_fd((GSource *)us, us->tag, G_IO_IN | G_IO_HUP);
	n = write(sv[1], "Z", 1);
	assert(n == 1);
	assert(g_main_context_iteration(ctx, FALSE));
	assert(us->count == 3 && us->last == 'Z');
	GIOCondition cond = g_source_query_unix_fd((GSource *)us, us->tag);
	(void)cond;

	g_source_remove_unix_fd((GSource *)us, us->tag);
	us->tag = NULL;
	n = write(sv[1], "W", 1);
	assert(n == 1);
	assert(!g_main_context_iteration(ctx, FALSE));

	GMainLoop *loop = us->loop;
	g_source_destroy((GSource *)us);
	g_source_unref((GSource *)us);
	g_main_loop_unref(loop);
	g_main_context_unref(ctx);
	close(sv[0]);
	close(sv[1]);
}

static void test_eventfd_source(void)
{
	int efd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
	assert(efd >= 0);
	GMainContext *ctx = g_main_context_new();
	EventfdSource *es = (EventfdSource *)g_source_new(&eventfd_funcs,
							 sizeof(EventfdSource));
	es->fd = efd;
	es->tag = g_source_add_unix_fd((GSource *)es, efd, G_IO_IN);
	g_source_attach((GSource *)es, ctx);

	WriterArg arg = { .fd = efd, .ch = 0, .sleep_us = 40000 };
	GThread *thread = g_thread_new("efd-writer", fd_writer_thread, &arg);
	gint64 start = g_get_monotonic_time();
	gboolean iterated = FALSE;
	while (!iterated)
		iterated = g_main_context_iteration(ctx, TRUE);
	gint64 elapsed = g_get_monotonic_time() - start;
	assert(es->fired && es->value == 1);
	assert(elapsed >= 25000 && elapsed < 2000000);
	g_thread_join(thread);
	g_source_destroy((GSource *)es);
	g_source_unref((GSource *)es);
	g_main_context_unref(ctx);
	close(efd);
}

static void test_prepare_query_check_dispatch(void)
{
	int p[2];
	assert(pipe(p) == 0);
	GMainContext *ctx = g_main_context_new();
	PipeSource *ps = (PipeSource *)g_source_new(&pipe_funcs, sizeof(PipeSource));
	ps->fd.fd = p[0];
	ps->fd.events = G_IO_IN;
	g_source_add_poll((GSource *)ps, &ps->fd);
	g_source_attach((GSource *)ps, ctx);
	/* Consume the attach wakeup so external poll() blocks on the pipe fd. */
	assert(!g_main_context_iteration(ctx, FALSE));

	gint priority = 0;
	g_main_context_prepare(ctx, &priority);
	GPollFD fds[8];
	gint timeout = -1;
	gint n = g_main_context_query(ctx, priority, &timeout, fds, 8);
	assert(n >= 2);
	gboolean found_fd = FALSE;
	for (gint i = 0; i < n; i++) {
		if (fds[i].fd == p[0])
			found_fd = TRUE;
	}
	assert(found_fd);

	WriterArg arg = { .fd = p[1], .ch = 'Q', .sleep_us = 30000 };
	GThread *thread = g_thread_new("poll-writer", fd_writer_thread, &arg);
	struct pollfd pfds[8];
	for (gint i = 0; i < n; i++) {
		pfds[i].fd = fds[i].fd;
		pfds[i].events = (short)fds[i].events;
		pfds[i].revents = 0;
	}
	int rc = poll(pfds, (nfds_t)n, 2000);
	assert(rc > 0);
	for (gint i = 0; i < n; i++)
		fds[i].revents = (gushort)pfds[i].revents;
	gboolean ready = g_main_context_check(ctx, priority, fds, n);
	assert(ready);
	g_main_context_dispatch(ctx);
	assert(ps->count == 1 && ps->last == 'Q');
	g_thread_join(thread);

	g_source_destroy((GSource *)ps);
	g_source_unref((GSource *)ps);
	g_main_context_unref(ctx);
	close(p[0]);
	close(p[1]);
}

static gchar *idle_order;
static gint idle_step;

static gboolean idle_high_cb(gpointer data)
{
	(void)data;
	idle_order[idle_step++] = 'H';
	return G_SOURCE_REMOVE;
}

static gboolean idle_low_cb(gpointer data)
{
	(void)data;
	idle_order[idle_step++] = 'L';
	return G_SOURCE_REMOVE;
}

static gboolean timeout_quit_cb(gpointer data)
{
	GMainLoop *loop = data;
	g_main_loop_quit(loop);
	return G_SOURCE_CONTINUE;
}

typedef struct {
	GMainContext *ctx;
	GMainLoop *loop;
	gint count;
} InvokeCtx;

static gboolean invoke_loop_cb(gpointer data)
{
	InvokeCtx *ic = data;
	ic->count++;
	g_main_loop_quit(ic->loop);
	return G_SOURCE_REMOVE;
}

static gpointer invoke_thread(gpointer data)
{
	InvokeCtx *ic = data;
	g_usleep(40000);
	g_main_context_invoke(ic->ctx, invoke_loop_cb, ic);
	return NULL;
}

static void test_priorities_and_timeout(void)
{
	GMainContext *ctx = g_main_context_new();
	char order_buf[8] = "";
	idle_order = order_buf;
	idle_step = 0;
	GSource *high = g_idle_source_new();
	g_source_set_priority(high, G_PRIORITY_HIGH);
	g_source_set_callback(high, idle_high_cb, NULL, NULL);
	g_source_attach(high, ctx);
	g_source_unref(high);
	GSource *low = g_idle_source_new();
	g_source_set_priority(low, G_PRIORITY_DEFAULT);
	g_source_set_callback(low, idle_low_cb, NULL, NULL);
	g_source_attach(low, ctx);
	g_source_unref(low);
	gint iterations = 0;
	while (idle_step < 2 && iterations < 10) {
		g_main_context_iteration(ctx, TRUE);
		iterations++;
	}
	order_buf[idle_step] = '\0';
	assert(strcmp(order_buf, "HL") == 0);
	g_main_context_unref(ctx);

	/* timeout + inactive fd source: loop must wake on timeout */
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	int p[2];
	assert(pipe(p) == 0);
	PipeSource *ps = (PipeSource *)g_source_new(&pipe_funcs, sizeof(PipeSource));
	ps->fd.fd = p[0];
	ps->fd.events = G_IO_IN;
	g_source_add_poll((GSource *)ps, &ps->fd);
	g_source_attach((GSource *)ps, NULL);
	g_timeout_add(25, timeout_quit_cb, loop);
	gint64 start = g_get_monotonic_time();
	g_main_loop_run(loop);
	gint64 elapsed = g_get_monotonic_time() - start;
	assert(elapsed >= 15000 && elapsed < 2000000);
	assert(ps->count == 0);
	g_source_destroy((GSource *)ps);
	g_source_unref((GSource *)ps);
	g_main_loop_unref(loop);
	close(p[0]);
	close(p[1]);

	/* cross-thread invoke wakes a blocked main loop */
	GMainContext *ctx2 = g_main_context_new();
	GMainLoop *loop2 = g_main_loop_new(ctx2, FALSE);
	InvokeCtx ic = { .ctx = ctx2, .loop = loop2, .count = 0 };
	GSource *guard = g_timeout_source_new(5000);
	g_source_set_callback(guard, timeout_quit_cb, loop2, NULL);
	g_source_attach(guard, ctx2);
	g_source_unref(guard);
	GThread *t = g_thread_new("invoke-writer", invoke_thread, &ic);
	start = g_get_monotonic_time();
	g_main_loop_run(loop2);
	elapsed = g_get_monotonic_time() - start;
	assert(ic.count == 1);
	assert(elapsed >= 25000 && elapsed < 2000000);
	g_thread_join(t);
	g_main_loop_unref(loop2);
	g_main_context_unref(ctx2);
}

int main(void)
{
	test_pipe_poll_blocking();
	test_unix_fd_socketpair();
	test_eventfd_source();
	test_prepare_query_check_dispatch();
	test_priorities_and_timeout();
	printf("test-gmain-fd: OK\n");
	return 0;
}
