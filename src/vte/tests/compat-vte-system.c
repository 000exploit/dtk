/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared VTE compatibility probe. The same source is compiled against DTK
 * libvte-2.91-gtk4 (with -DDTK_VTE_COMPAT_DTK) and against a system
 * libvte-2.91-gtk4 + GTK4 (when pkg-config finds it). Exits 77 (skip) when
 * the system GTK display cannot be opened.
 */
#include <vte/vte.h>
#include <gtk/gtk.h>
#include <glib.h>

#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

static int failures;

#define CHECK(cond)                                                                  \
	do {                                                                         \
		if (!(cond)) {                                                       \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                  \
		}                                                                    \
	} while (0)

typedef struct {
	GMainLoop *loop;
	gboolean spawn_called;
	GPid pid;
	gboolean spawn_error;
	gboolean exited;
	int status;
	int exit_count;
} SpawnWait;

static void on_spawn(VteTerminal *term, GPid pid, GError *error, gpointer data)
{
	(void)term;
	SpawnWait *w = data;
	w->spawn_called = TRUE;
	w->pid = pid;
	w->spawn_error = error != NULL;
}

static void on_child_exited(VteTerminal *term, int status, gpointer data)
{
	(void)term;
	SpawnWait *w = data;
	w->exited = TRUE;
	w->status = status;
	w->exit_count++;
	if (w->loop)
		g_main_loop_quit(w->loop);
}

static gboolean on_timeout(gpointer data)
{
	SpawnWait *w = data;
	if (w->loop)
		g_main_loop_quit(w->loop);
	return G_SOURCE_REMOVE;
}

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void pump_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

int main(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "compat-vte-system: no display; skipping\n");
		return 77;
	}
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 20 * 8, 4 * 16);
	VteTerminal *term = VTE_TERMINAL(vte_terminal_new());
	CHECK(term != NULL);
	CHECK(VTE_IS_TERMINAL(term));
	CHECK(GTK_IS_WIDGET(term));
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(term));
	gtk_window_present(GTK_WINDOW(window));
	pump_ms(120);
	vte_terminal_set_size(term, 20, 4);
	CHECK(vte_terminal_get_column_count(term) == 20);
	CHECK(vte_terminal_get_row_count(term) == 4);

	GdkRGBA fg = { 0.9f, 0.9f, 0.9f, 1.0f };
	GdkRGBA bg = { 0.05f, 0.05f, 0.08f, 1.0f };
	GdkRGBA pal[16];
	for (int i = 0; i < 16; i++) {
		pal[i].red = (float)i / 16.0f;
		pal[i].green = 0.2f;
		pal[i].blue = 0.6f;
		pal[i].alpha = 1.0f;
	}
	vte_terminal_set_colors(term, &fg, &bg, pal, 16);
	vte_terminal_set_scrollback_lines(term, 200);
	vte_terminal_set_cursor_shape(term, VTE_CURSOR_SHAPE_UNDERLINE);
	vte_terminal_set_cursor_blink_mode(term, VTE_CURSOR_BLINK_OFF);
	vte_terminal_set_mouse_autohide(term, TRUE);
	vte_terminal_set_clear_background(term, TRUE);
	CHECK(vte_terminal_get_cursor_shape(term) == VTE_CURSOR_SHAPE_UNDERLINE);
	CHECK(vte_terminal_get_cursor_blink_mode(term) == VTE_CURSOR_BLINK_OFF);
	CHECK(vte_terminal_get_scrollback_lines(term) == 200);
	CHECK(vte_terminal_get_mouse_autohide(term));

	vte_terminal_feed(term, "Hello VTE\r\n\x1b[31mred\x1b[0m \xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82",
			  -1);
	/* Upstream libvte processes feed data from an idle handler; DTK
	 * processes synchronously. Pump the loop so both see the text. */
	pump_ms(250);
	gsize len = 0;
	char *text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text != NULL);
	CHECK(text != NULL && strstr(text, "red") != NULL);
	CHECK(text != NULL && strstr(text, "\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82") != NULL);
	g_free(text);
	text = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 4, 0, &len);
	CHECK(text != NULL && len > 0 && strstr(text, "Hello VTE") != NULL);
	g_free(text);
	glong col = -1, row = -1;
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(row == 1 && col >= 0);

	vte_terminal_select_all(term);
	CHECK(vte_terminal_get_has_selection(term));
	text = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(text != NULL && strstr(text, "Hello VTE") != NULL);
	g_free(text);
	vte_terminal_unselect_all(term);
	CHECK(!vte_terminal_get_has_selection(term));

	/* Spawn through PTY and wait for child-exited. */
	SpawnWait w;
	memset(&w, 0, sizeof(w));
	w.loop = g_main_loop_new(NULL, FALSE);
	gulong hid = g_signal_connect(term, "child-exited", G_CALLBACK(on_child_exited), &w);
	char *argv[] = { "/bin/echo", "compat-pty-ok", NULL };
	vte_terminal_spawn_async(term, VTE_PTY_DEFAULT, NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
				 NULL, NULL, NULL, -1, NULL, on_spawn, &w);
	guint tid = g_timeout_add(5000, on_timeout, &w);
	g_main_loop_run(w.loop);
	g_source_remove(tid);
	g_signal_handler_disconnect(term, hid);
	g_main_loop_unref(w.loop);
	CHECK(w.spawn_called);
	CHECK(w.pid > 0);
	CHECK(!w.spawn_error);
	CHECK(w.exited);
	CHECK(w.exit_count == 1);
	if (w.exited) {
		CHECK(WIFEXITED(w.status) && WEXITSTATUS(w.status) == 0);
	}
	text = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 20, 0, NULL);
	CHECK(text != NULL && strstr(text, "compat-pty-ok") != NULL);
	g_free(text);

	gtk_window_destroy(GTK_WINDOW(window));
	if (failures) {
		fprintf(stderr, "compat-vte: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-vte: all checks passed\n");
	return 0;
}
