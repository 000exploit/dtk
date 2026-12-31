/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * PTY integration tests for DTK VteTerminal and VtePty.
 *
 * Uses the headless GDK backend for key/pointer injection and GLib main-loop
 * pumping for async spawn, PTY reads, child watch and GSubprocess reaping.
 */
#include <vte/vte.h>
#include <gdk/gdkheadless.h>
#include <gtk/gtk.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

#define CHECK(cond)                                                                  \
	do {                                                                         \
		if (!(cond)) {                                                       \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                  \
		}                                                                    \
	} while (0)

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void pump_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	guint id = g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
	(void)id;
}

static gboolean contains_text(VteTerminal *term, const char *needle)
{
	char *text = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 500, 0,
							NULL);
	gboolean found = text && strstr(text, needle) != NULL;
	g_free(text);
	return found;
}

static gboolean wait_for_text(VteTerminal *term, const char *needle, int timeout_ms)
{
	for (int elapsed = 0; elapsed < timeout_ms; elapsed += 10) {
		if (contains_text(term, needle))
			return TRUE;
		pump_ms(10);
	}
	return contains_text(term, needle);
}

typedef struct {
	GMainLoop *loop;
	gboolean exited;
	int status;
	int count;
	int timeout_hit;
	guint timeout_id;
} ExitWait;

static void on_child_exited(VteTerminal *term, gint status, gpointer data)
{
	(void)term;
	ExitWait *w = data;
	w->exited = TRUE;
	w->status = status;
	w->count++;
	if (w->loop)
		g_main_loop_quit(w->loop);
}

static gboolean on_exit_timeout(gpointer data)
{
	ExitWait *w = data;
	w->timeout_hit = 1;
	if (w->loop)
		g_main_loop_quit(w->loop);
	return G_SOURCE_REMOVE;
}

static gulong exit_watch_attach(VteTerminal *term, ExitWait *w)
{
	memset(w, 0, sizeof(*w));
	return g_signal_connect(term, "child-exited", G_CALLBACK(on_child_exited), w);
}

static gboolean exit_watch_wait(ExitWait *w, int timeout_ms)
{
	if (w->exited)
		return TRUE;
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	w->loop = loop;
	w->timeout_hit = 0;
	w->timeout_id = g_timeout_add((guint)timeout_ms, on_exit_timeout, w);
	g_main_loop_run(loop);
	if (!w->timeout_hit && w->timeout_id)
		g_source_remove(w->timeout_id);
	w->timeout_id = 0;
	w->loop = NULL;
	g_main_loop_unref(loop);
	return w->exited;
}

typedef struct {
	gboolean called;
	GPid pid;
	GError *error;
} SpawnInfo;

static void on_spawn(VteTerminal *terminal, GPid pid, GError *error, gpointer data)
{
	(void)terminal;
	SpawnInfo *info = data;
	info->called = TRUE;
	info->pid = pid;
	if (info->error)
		g_error_free(info->error);
	info->error = error ? g_error_copy(error) : NULL;
}

static void spawn_info_clear(SpawnInfo *info)
{
	if (info->error)
		g_error_free(info->error);
	info->error = NULL;
}

static VteTerminal *new_terminal(int cols, int rows)
{
	VteTerminal *term = VTE_TERMINAL(g_object_ref_sink(vte_terminal_new()));
	vte_terminal_set_size(term, cols, rows);
	return term;
}

static int count_open_fds(void)
{
	DIR *d = opendir("/proc/self/fd");
	if (!d)
		return -1;
	int n = 0;
	struct dirent *e;
	while ((e = readdir(d))) {
		if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
			n++;
	}
	closedir(d);
	return n;
}

static int count_open_fds(void);

static gboolean wait_for_fds(int baseline)
{
	for (int i = 0; i < 100; i++) {
		if (count_open_fds() <= baseline)
			return TRUE;
		pump_ms(10);
	}
	return count_open_fds() <= baseline;
}

static gboolean wait_pid_gone(GPid pid, int timeout_ms)
{
	for (int elapsed = 0; elapsed < timeout_ms; elapsed += 10) {
		if (kill(pid, 0) != 0 && errno == ESRCH)
			return TRUE;
		pump_ms(10);
	}
	return kill(pid, 0) != 0 && errno == ESRCH;
}

static void check_reaped(GPid pid)
{
	int st = 0;
	pid_t r = waitpid(pid, &st, WNOHANG);
	CHECK(r == -1 && errno == ECHILD);
}

/* ------------------------------------------------------------------ */

static void test_echo_exit_status_and_reap(void)
{
	VteTerminal *term = new_terminal(40, 8);
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "printf 'hello-pty\\n'; exit 7", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	/* Callback must be asynchronous, never invoked inside spawn_async(). */
	CHECK(!info.called);
	/* pump until spawn callback fires */
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called);
	CHECK(info.pid > 0);
	CHECK(info.error == NULL);
	CHECK(vte_terminal_get_pid(term) == info.pid || ew.exited);
	gboolean exited = exit_watch_wait(&ew, 5000);
	CHECK(exited);
	CHECK(ew.count == 1);
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 7);
	CHECK(wait_for_text(term, "hello-pty", 1000));
	CHECK(vte_terminal_get_pid(term) == -1);
	/* Terminal PTY is detached after child exit */
	CHECK(vte_terminal_get_pty(term) == NULL);
	/* No second child-exited emission and no zombie. */
	pump_ms(80);
	CHECK(ew.count == 1);
	check_reaped(info.pid);
	g_signal_handler_disconnect(term, ehid);
	spawn_info_clear(&info);
	g_object_unref(term);
}

static void test_env_cwd_and_no_parent_env(void)
{
	VteTerminal *term = new_terminal(60, 8);
	SpawnInfo info = { 0 };
	char *argv[] = {
		"/bin/sh", "-c",
		"printf '%s|%s|%s|%s|%s\\n' \"$TERM\" \"$COLORTERM\" \"$PWD\" \"$FOO\" \"$VTE_VERSION\"; pwd",
		NULL
	};
	char *envv[] = { "FOO=bar", "TERM=myterm", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, "/tmp", argv, envv, 0, NULL, NULL,
				 NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "myterm|truecolor|/tmp|bar|8403", 500));
	CHECK(wait_for_text(term, "/tmp", 200));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);
	g_object_unref(term);

	/* VTE_SPAWN_NO_PARENT_ENVV: parent env is not inherited. */
	g_setenv("DTK_VTE_PARENT_ONLY", "should-not-leak", TRUE);
	term = new_terminal(50, 6);
	info = (SpawnInfo){ 0 };
	char *argv2[] = { "/bin/sh", "-c",
			  "printf 'P=%s T=%s V=%s\\n' \"$DTK_VTE_PARENT_ONLY\" \"$TERM\" \"$PATH\"",
			  NULL };
	char *envv2[] = { "PATH=/usr/bin:/bin", NULL };
	ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv2, envv2,
				 VTE_SPAWN_NO_PARENT_ENVV, NULL, NULL, NULL, -1, NULL,
				 on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "P= T=xterm-256color V=/usr/bin:/bin", 500));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);
	g_object_unref(term);
	g_unsetenv("DTK_VTE_PARENT_ONLY");
}

static void test_spawn_failure(void)
{
	VteTerminal *term = new_terminal(40, 6);
	SpawnInfo info = { 0 };
	char *argv[] = { "/nonexistent/dtk-vte-no-such-program", NULL };
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, 0, NULL, NULL, NULL,
				 -1, NULL, on_spawn, &info);
	CHECK(!info.called);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called);
	CHECK(info.pid == -1);
	CHECK(info.error != NULL);
	if (info.error) {
		CHECK(info.error->domain == G_SPAWN_ERROR || info.error->domain == G_IO_ERROR);
		CHECK(info.error->code != 0);
	}
	/* Terminal remains usable for direct feed after failed spawn. */
	vte_terminal_feed(term, "fallback", -1);
	CHECK(wait_for_text(term, "fallback", 100));
	spawn_info_clear(&info);
	g_object_unref(term);
}

static void test_spawn_sync_and_pty_object(void)
{
	VteTerminal *term = new_terminal(40, 6);
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/echo", "sync-ok", NULL };
	GPid pid = -1;
	GError *err = NULL;
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	CHECK(vte_terminal_spawn_sync(term, VTE_PTY_DEFAULT, NULL, argv, NULL,
				      G_SPAWN_SEARCH_PATH, NULL, NULL, &pid, NULL, &err));
	CHECK(err == NULL && pid > 0);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "sync-ok", 500));
	check_reaped(pid);
	g_signal_handler_disconnect(term, ehid);
	spawn_info_clear(&info);
	g_object_unref(term);

	/* VtePty allocation, sizing, utf8, foreign fd. */
	term = new_terminal(30, 5);
	VtePty *pty = vte_terminal_pty_new_sync(term, VTE_PTY_DEFAULT, NULL, &err);
	CHECK(err == NULL && pty != NULL && VTE_IS_PTY(pty));
	CHECK(vte_pty_get_fd(pty) >= 0);
	int rows = 0, cols = 0;
	CHECK(vte_pty_get_size(pty, &rows, &cols, &err));
	CHECK(err == NULL && rows == 5 && cols == 30);
	CHECK(vte_pty_set_size(pty, 12, 40, &err));
	CHECK(err == NULL);
	CHECK(vte_pty_get_size(pty, &rows, &cols, &err));
	CHECK(rows == 12 && cols == 40);
	CHECK(vte_pty_set_utf8(pty, TRUE, &err));
	CHECK(err == NULL);
	vte_terminal_set_pty(term, pty);
	VtePty *got = vte_terminal_get_pty(term);
	CHECK(got == pty);
	if (got)
		g_object_unref(got);
	vte_terminal_set_pty(term, NULL);
	CHECK(vte_terminal_get_pty(term) == NULL);
	int fd2 = dup(vte_pty_get_fd(pty));
	CHECK(fd2 >= 0);
	VtePty *foreign = vte_pty_new_foreign_sync(fd2, NULL, &err);
	CHECK(err == NULL && foreign != NULL);
	CHECK(vte_pty_get_fd(foreign) == fd2);
	g_object_unref(foreign);
	g_object_unref(pty);
	/* Invalid foreign fd */
	CHECK(vte_pty_new_foreign_sync(-1, NULL, &err) == NULL);
	CHECK(err != NULL);
	g_clear_error(&err);
	g_object_unref(term);
}

static void test_key_input_and_feed_child(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 128);
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 40, 8);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	gdk_display_sync(gdk_surface_get_display(surface));
	gtk_widget_grab_focus(widget);
	gdk_display_sync(gdk_surface_get_display(surface));

	/* Key events -> child line input -> output. */
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "IFS= read -r line; printf 'GOT:%s\\n' \"$line\"",
			 NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	gdk_headless_inject_key(surface, TRUE, 'h');
	gdk_headless_inject_key(surface, FALSE, 'h');
	gdk_headless_inject_key(surface, TRUE, 'i');
	gdk_headless_inject_key(surface, FALSE, 'i');
	gdk_headless_inject_key(surface, TRUE, 0xff0d); /* Return */
	gdk_headless_inject_key(surface, FALSE, 0xff0d);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "GOT:hi", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);

	/* feed_child writes line to a fresh shell. */
	vte_terminal_reset(term, TRUE, TRUE);
	info = (SpawnInfo){ 0 };
	char *argv2[] = { "/bin/sh", "-c", "IFS= read -r line; printf 'FEED:%s\\n' \"$line\"",
			  NULL };
	ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv2, NULL,
				 G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, -1, NULL, on_spawn,
				 &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	vte_terminal_feed_child(term, "xyz\n", 4);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "FEED:xyz", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);

	/* Input disabled ignores keys; re-enabled works. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_input_enabled(term, FALSE);
	info = (SpawnInfo){ 0 };
	ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv2, NULL,
				 G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, -1, NULL, on_spawn,
				 &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	gdk_headless_inject_key(surface, TRUE, 'a');
	gdk_headless_inject_key(surface, FALSE, 'a');
	/* feed_child still works regardless of input-enabled. */
	vte_terminal_feed_child(term, "ok\n", 3);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(wait_for_text(term, "FEED:ok", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);
	vte_terminal_set_input_enabled(term, TRUE);

	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_bracketed_paste_and_mouse_reporting(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 128);
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 40, 8);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	gdk_display_sync(gdk_surface_get_display(surface));
	gtk_widget_grab_focus(widget);

	/* Bracketed paste: ESC[200~ + "ab" + ESC[201~ = 14 bytes. */
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "stty raw -echo; dd bs=1 count=14 2>/dev/null | od -An -tx1 -v | tr -d ' \\n'", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	vte_terminal_feed(term, "\x1b[?2004h", -1);
	vte_terminal_paste_text(term, "ab");
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "1b5b3230307e61621b5b3230317e", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);

	/* Mouse SGR reporting press+release of primary button at cell 0,0. */
	vte_terminal_reset(term, TRUE, TRUE);
	info = (SpawnInfo){ 0 };
	char *argv2[] = { "/bin/sh", "-c", "stty raw -echo; dd bs=1 count=18 2>/dev/null | od -An -tx1 -v | tr -d ' \\n'", NULL };
	ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv2, NULL,
				 G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, -1, NULL, on_spawn,
				 &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	vte_terminal_feed(term, "\x1b[?1000h\x1b[?1006h", -1);
	gdk_headless_inject_pointer_motion(surface, 4.0, 8.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(wait_for_text(term, "1b5b3c303b313b314d1b5b3c303b313b316d", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);

	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_resize_sigwinch(void)
{
	VteTerminal *term = new_terminal(30, 5);
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "stty size; sleep 0.25; stty size", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	CHECK(wait_for_text(term, "5 30", 2000));
	vte_terminal_set_size(term, 40, 6);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(wait_for_text(term, "6 40", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);
	g_object_unref(term);
}


static void test_clipboard_paste_and_middle_click(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 480, 200);
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	gdk_display_sync(gdk_surface_get_display(surface));
	gtk_widget_grab_focus(widget);

	GdkClipboard *cb = gtk_widget_get_clipboard(widget);
	GdkClipboard *primary = gdk_display_get_primary_clipboard(gdk_clipboard_get_display(cb));

	/* Clipboard paste via vte_terminal_paste_clipboard -> child line. */
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c",
			 "IFS= read -r line; printf 'PASTE:%s\\n' \"$line\"", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	gdk_clipboard_set_text(cb, "clip-ok\n");
	vte_terminal_paste_clipboard(term);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(wait_for_text(term, "PASTE:clip-ok", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);

	/* Middle-click pastes the primary selection. */
	vte_terminal_reset(term, TRUE, TRUE);
	gdk_display_sync(gdk_surface_get_display(surface));
	info = (SpawnInfo){ 0 };
	ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	gdk_clipboard_set_text(primary, "mid-ok\n");
	gdk_headless_inject_pointer_motion(surface, 20.0, 20.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_MIDDLE, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_MIDDLE, FALSE);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(wait_for_text(term, "PASTE:mid-ok", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);

	/* OSC 52 set writes the clipboard. */
	gdk_clipboard_set_text(cb, "before");
	vte_terminal_feed(term, "\x1b]52;c;b3NjNTItb2s=\x07", -1);
	char *clip = gdk_clipboard_get_text(cb);
	CHECK(clip && g_strcmp0(clip, "osc52-ok") == 0);
	g_free(clip);

	gtk_window_destroy(GTK_WINDOW(window));
}


static void test_zoom_recomputes_grid_and_pty(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 126);
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	CHECK(vte_terminal_get_column_count(term) == 30);
	CHECK(vte_terminal_get_row_count(term) == 6);

	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "stty size; sleep 0.6; stty size", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	CHECK(wait_for_text(term, "6 30", 2000));
	vte_terminal_set_font_scale(term, 2.0);
	gdk_display_sync(display);
	pump_ms(50);
	CHECK(vte_terminal_get_column_count(term) == 15);
	CHECK(vte_terminal_get_row_count(term) == 3);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(wait_for_text(term, "3 15", 1000));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_dispose_child_alive_no_leaks(void)
{
	int baseline_fds = count_open_fds();
	CHECK(baseline_fds > 0);
	VteTerminal *term = new_terminal(30, 5);
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "sleep 30", NULL };
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	GPid pid = info.pid;
	pump_ms(20);
	CHECK(count_open_fds() > baseline_fds);
	g_object_unref(term);
	CHECK(wait_pid_gone(pid, 2000));
	CHECK(wait_for_fds(baseline_fds));
	spawn_info_clear(&info);
}

/* Header-level smoke test for VtePty spawn_finish error path and VteTerminal
 * spawn_with_fds_async (mapping a CLOEXEC pipe fd into the child). */
static void test_spawn_with_fds(void)
{
	VteTerminal *term = new_terminal(40, 6);
	int p[2];
	CHECK(pipe(p) == 0);
	/* fd passed to child must have FD_CLOEXEC set */
	int flags = fcntl(p[0], F_GETFD);
	CHECK(flags >= 0);
	fcntl(p[0], F_SETFD, flags | FD_CLOEXEC);
	/* Write a line into the pipe before spawn. */
	CHECK(write(p[1], "fd-ok\n", 6) == 6);
	close(p[1]);
	int fds[1] = { p[0] };
	int map[1] = { 3 };
	SpawnInfo info = { 0 };
	char *argv[] = { "/bin/sh", "-c", "cat <&3", NULL };
	ExitWait ew;
	gulong ehid = exit_watch_attach(term, &ew);
	vte_terminal_spawn_with_fds_async(term, VTE_PTY_DEFAULT, NULL,
					   (const char *const *)argv, NULL, fds, 1, map, 1,
					   0, NULL, NULL, NULL, -1, NULL, on_spawn, &info);
	for (int i = 0; i < 200 && !info.called; i++)
		pump_ms(5);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	CHECK(exit_watch_wait(&ew, 5000));
	CHECK(WIFEXITED(ew.status) && WEXITSTATUS(ew.status) == 0);
	CHECK(wait_for_text(term, "fd-ok", 500));
	spawn_info_clear(&info);
	g_signal_handler_disconnect(term, ehid);
	g_object_unref(term);
}

int main(void)
{
	alarm(45);
	if (!gtk_init_check()) {
		fprintf(stderr, "test-vte-pty: gtk_init_check failed\n");
		return 1;
	}
	test_echo_exit_status_and_reap();
	test_env_cwd_and_no_parent_env();
	test_spawn_failure();
	test_spawn_sync_and_pty_object();
	test_key_input_and_feed_child();
	test_bracketed_paste_and_mouse_reporting();
	test_resize_sigwinch();
	test_clipboard_paste_and_middle_click();
	test_zoom_recomputes_grid_and_pty();
	test_spawn_with_fds();
	test_dispose_child_alive_no_leaks();
	if (failures) {
		fprintf(stderr, "test-vte-pty: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-vte-pty: all checks passed\n");
	return 0;
}
