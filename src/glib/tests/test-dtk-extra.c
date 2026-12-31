/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK-only tests for the async.c-inspired ppoll/eventfd integration helpers
 * (g_main_context_poll_fd, g_main_context_next_timeout_ms, dispatch).
 */
#include <glib.h>
#include <gio/gio.h>

#include <assert.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static gint fired_count;

static gboolean fire_cb(gpointer data)
{
	(void)data;
	fired_count++;
	return G_SOURCE_REMOVE;
}

static gboolean invoke_cb(gpointer data)
{
	gint *flag = data;
	(*flag)++;
	return G_SOURCE_REMOVE;
}

static void *invoke_worker(void *arg)
{
	GMainContext *ctx = arg;
	g_usleep(25000);
	g_main_context_invoke(ctx, invoke_cb, &fired_count);
	return NULL;
}


/* --- DTK helper + fd source consistency --- */
typedef struct {
	GSource source;
	GPollFD fd;
	gint count;
} DtkPipeSource;

static gboolean dtk_pipe_prepare(GSource *source, gint *timeout)
{
	(void)source;
	*timeout = -1;
	return FALSE;
}

static gboolean dtk_pipe_check(GSource *source)
{
	DtkPipeSource *ps = (DtkPipeSource *)source;
	return (ps->fd.revents & G_IO_IN) != 0;
}

static gboolean dtk_pipe_dispatch(GSource *source, GSourceFunc cb, gpointer data)
{
	DtkPipeSource *ps = (DtkPipeSource *)source;
	(void)cb;
	(void)data;
	char buf[16];
	if (read(ps->fd.fd, buf, sizeof(buf)) > 0)
		ps->count++;
	return G_SOURCE_CONTINUE;
}

static GSourceFuncs dtk_pipe_funcs = {
	.prepare = dtk_pipe_prepare,
	.check = dtk_pipe_check,
	.dispatch = dtk_pipe_dispatch,
	.finalize = NULL,
};

static void test_fd_helpers_and_application_props(void)
{
	int p[2];
	assert(pipe(p) == 0);
	GMainContext *ctx = g_main_context_new();
	assert(ctx != NULL);
	assert(g_main_context_poll_fd(ctx) >= 0);
	DtkPipeSource *ps = (DtkPipeSource *)g_source_new(&dtk_pipe_funcs,
							  sizeof(DtkPipeSource));
	ps->fd.fd = p[0];
	ps->fd.events = G_IO_IN;
	g_source_add_poll((GSource *)ps, &ps->fd);
	g_source_attach((GSource *)ps, ctx);
	/* only an fd source: no timeout */
	assert(g_main_context_next_timeout_ms(ctx) == UINT32_MAX);

	/* timeout + fd source: helper reports timeout, query exposes fds. */
	GSource *timeout = g_timeout_source_new(1000);
	g_source_set_callback(timeout, fire_cb, NULL, NULL);
	g_source_attach(timeout, ctx);
	g_source_unref(timeout);
	gint prio = 0;
	g_main_context_prepare(ctx, &prio);
	GPollFD fds[8];
	gint to = -1;
	gint n = g_main_context_query(ctx, prio, &to, fds, 8);
	assert(n >= 2);
	assert(to >= 0 && to <= 1100);
	guint32 next_ms = g_main_context_next_timeout_ms(ctx);
	assert(next_ms != UINT32_MAX && next_ms <= 1100);
	assert(write(p[1], "x", 1) == 1);
	memset(fds, 0, sizeof(fds));
	n = g_main_context_query(ctx, prio, &to, fds, 8);
	assert(n >= 2);
	struct pollfd pfds[8];
	for (gint i = 0; i < n; i++) {
		pfds[i].fd = fds[i].fd;
		pfds[i].events = (short)fds[i].events;
		pfds[i].revents = 0;
	}
	int rc = poll(pfds, (nfds_t)n, 50);
	assert(rc > 0);
	for (gint i = 0; i < n; i++)
		fds[i].revents = (gushort)pfds[i].revents;
	assert(g_main_context_check(ctx, prio, fds, n));
	g_main_context_dispatch(ctx);
	assert(ps->count == 1);
	g_source_destroy((GSource *)ps);
	g_source_unref((GSource *)ps);
	g_main_context_unref(ctx);
	close(p[0]);
	close(p[1]);

	/* DTK extensions for GApplication properties (menubar readable). */
	GApplication *app = g_application_new("org.example.DtkProps",
					      G_APPLICATION_NON_UNIQUE);
	assert(app != NULL);
	GMenu *menu = g_menu_new();
	g_object_set(app, "menubar", menu, NULL);
	GMenuModel *got_menu = NULL;
	g_object_get(app, "menubar", &got_menu, NULL);
	assert(got_menu == G_MENU_MODEL(menu));
	g_object_unref(got_menu);
	g_object_unref(menu);
	GActionGroup *group = NULL;
	g_object_get(app, "action-group", &group, NULL);
	assert(group != NULL && G_IS_ACTION_GROUP(group));
	g_object_unref(group);
	g_object_unref(app);
}

int main(void)
{
	GMainContext *ctx = g_main_context_new();
	assert(ctx != NULL);
	int fd = g_main_context_poll_fd(ctx);
	assert(fd >= 0);

	GSource *timeout = g_timeout_source_new(25);
	g_source_set_callback(timeout, fire_cb, NULL, NULL);
	guint id = g_source_attach(timeout, ctx);
	assert(id != 0);
	g_source_unref(timeout);

	guint32 next_ms = g_main_context_next_timeout_ms(ctx);
	assert(next_ms != UINT32_MAX);
	assert(next_ms <= 100);

	gint fired_before = fired_count;
	gint64 start = g_get_monotonic_time();
	gint polls = 0;
	while (fired_count == fired_before) {
		struct pollfd pfd = { .fd = fd, .events = POLLIN };
		guint32 ms = g_main_context_next_timeout_ms(ctx);
		int wait_ms = ms == UINT32_MAX ? 100 : (int)ms + 20;
		int rc = poll(&pfd, 1, wait_ms);
		assert(rc >= 0);
		polls++;
		g_main_context_dispatch(ctx);
		assert(polls < 100);
	}
	gint64 elapsed = g_get_monotonic_time() - start;
	assert(elapsed >= 10000);
	assert(fired_count == fired_before + 1);

	/* Worker-thread invoke wakes the external poll loop via the eventfd. */
	gint before_invoke = fired_count;
	pthread_t thread;
	assert(pthread_create(&thread, NULL, invoke_worker, ctx) == 0);
	gint64 invoke_start = g_get_monotonic_time();
	while (fired_count == before_invoke) {
		struct pollfd pfd = { .fd = fd, .events = POLLIN };
		guint32 ms = g_main_context_next_timeout_ms(ctx);
		int wait_ms = ms == UINT32_MAX ? 200 : (int)ms + 20;
		int rc = poll(&pfd, 1, wait_ms);
		assert(rc >= 0);
		if (rc > 0)
			assert((pfd.revents & POLLIN) != 0);
		g_main_context_dispatch(ctx);
		assert(g_get_monotonic_time() - invoke_start < 3000000);
	}
	assert(pthread_join(thread, NULL) == 0);
	assert(fired_count == before_invoke + 1);

	g_main_context_unref(ctx);
	test_fd_helpers_and_application_props();
	printf("test-dtk-extra: OK\n");
	return 0;
}
