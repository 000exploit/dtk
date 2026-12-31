/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DtkVirtualKeyboard -> VteTerminal routing integration test: terminal
 * layout special keys, letters, arrows and Ctrl modifier feed
 * vte_terminal_feed_child() bytes to a real PTY child.
 */
#include <vte/vte.h>
#include <gtk/gtkvirtualkeyboard.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include <signal.h>
#include <stdio.h>
#include <string.h>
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
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

static gboolean contains_text(VteTerminal *term, const char *needle)
{
	char *text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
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
	info->error = error ? g_error_copy(error) : NULL;
}

int main(void)
{
	gtk_init();
	GtkWidget *term = vte_terminal_new();
	vte_terminal_set_size(VTE_TERMINAL(term), 60, 10);
	GtkWidget *kb = dtk_virtual_keyboard_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(box), term);
	gtk_box_append(GTK_BOX(box), kb);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 560, 360);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkDisplay *display = gdk_display_get_default();
	gdk_display_sync(display);

	/* Spawn a raw PTY child that dumps 25 input bytes as hex. */
	char *argv[] = { "/bin/sh", "-c",
			 "stty raw -echo; dd bs=1 count=25 2>/dev/null | od -An -tx1",
			 NULL };
	SpawnInfo info = { 0 };
	vte_terminal_spawn_async(VTE_TERMINAL(term), VTE_PTY_DEFAULT, NULL, argv, NULL,
				 G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, -1, NULL, on_spawn,
				 &info);
	for (int i = 0; i < 4000 && !info.called; i++)
		pump_ms(1);
	CHECK(info.called && info.pid > 0 && info.error == NULL);
	if (info.error)
		g_error_free(info.error);
	GPid pid = info.pid;
	pump_ms(60);

	dtk_virtual_keyboard_set_target(DTK_VIRTUAL_KEYBOARD(kb), term);
	dtk_virtual_keyboard_set_layout(DTK_VIRTUAL_KEYBOARD(kb),
					DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL);
	CHECK(dtk_virtual_keyboard_get_layout(DTK_VIRTUAL_KEYBOARD(kb)) ==
	      DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL);
	CHECK(dtk_virtual_keyboard_get_n_rows(DTK_VIRTUAL_KEYBOARD(kb)) == 6);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 0) == 9);
	CHECK(dtk_virtual_keyboard_get_n_keys(DTK_VIRTUAL_KEYBOARD(kb), 5) == 6);

	/* 25 bytes: h i A tab Up Left Home End Esc Backspace Ctrl-C c Enter Del. */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 'h'));
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 'i'));
	dtk_virtual_keyboard_set_shift(DTK_VIRTUAL_KEYBOARD(kb), TRUE);
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 'a'));
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff09)); /* Tab */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff52)); /* Up */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff51)); /* Left */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff50)); /* Home */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff57)); /* End */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff1b)); /* Esc */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff08)); /* Bksp */
	/* Ctrl is sticky one-shot: Ctrl-C -> 0x03. */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xffe3)); /* Ctrl */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 'c'));
	/* Sticky cleared: next 'c' is a plain letter (0x63). */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 'c'));
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xff0d)); /* Enter */
	CHECK(dtk_virtual_keyboard_activate_key(DTK_VIRTUAL_KEYBOARD(kb), 0xffff)); /* Del */

	CHECK(wait_for_text(VTE_TERMINAL(term), "68 69 41 09", 2500));
	CHECK(wait_for_text(VTE_TERMINAL(term), "1b 5b 41", 2500));
	CHECK(wait_for_text(VTE_TERMINAL(term), "1b 5b 44", 2500));
	CHECK(wait_for_text(VTE_TERMINAL(term), "1b 5b 48 1b 5b 46", 2500));
	CHECK(wait_for_text(VTE_TERMINAL(term), "1b 7f 03 63 0d 1b 5b 33 7e", 2500));

	if (pid > 0) {
		kill(pid, SIGTERM);
		for (int i = 0; i < 50; i++)
			pump_ms(10);
	}

	gtk_window_destroy(GTK_WINDOW(window));
	gdk_display_sync(display);
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("test-vte-osk: all checks passed\n");
	return 0;
}
