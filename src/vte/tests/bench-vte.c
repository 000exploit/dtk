/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Terminal output/render benchmark usable with DTK libvte and system libvte.
 * Usage: bench-vte [--cols N] [--rows N] [--frames N] [--feed-mb N] [--scale S]
 */
#include <vte/vte.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static guint64 now_us(void) { return g_get_monotonic_time(); }

static guint64 now_cpu_us(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
	return (guint64)ts.tv_sec * 1000000u + (guint64)ts.tv_nsec / 1000u;
}

static void pump_ms(int ms)
{
	guint64 end = now_us() + (guint64)ms * 1000;
	do {
		while (g_main_context_iteration(NULL, FALSE)) {}
		if (now_us() >= end)
			break;
		g_usleep(1000);
	} while (1);
}

int main(int argc, char **argv)
{
	int cols = 80, rows = 24, frames = 200;
	double scale = 1.0;
	int feed_kb = 4096;
	const char *mode = "full";
	int settle_ms = 200;
	int feed_pump = 64;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--cols") && i + 1 < argc) cols = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--rows") && i + 1 < argc) rows = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--feed-kb") && i + 1 < argc) feed_kb = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atof(argv[++i]);
		else if (!strcmp(argv[i], "--mode") && i + 1 < argc) mode = argv[++i];
		else if (!strcmp(argv[i], "--settle-ms") && i + 1 < argc) settle_ms = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--feed-pump") && i + 1 < argc) feed_pump = atoi(argv[++i]);
	}
	if (!gtk_init_check()) {
		fprintf(stderr, "bench-vte: no display\n");
		return 77;
	}
	GtkWidget *window = gtk_window_new();
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, cols, rows);
	vte_terminal_set_scrollback_lines(term, 1000);
	vte_terminal_set_font_scale(term, scale);
	vte_terminal_set_cursor_blink_mode(term, VTE_CURSOR_BLINK_OFF);
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	gtk_window_set_default_size(GTK_WINDOW(window), cols * cw, rows * ch);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	for (int i = 0; i < 200; i++) {
		while (g_main_context_iteration(NULL, FALSE)) {}
		if (gtk_widget_get_mapped(widget))
			break;
		g_usleep(5000);
	}
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	pump_ms(settle_ms > 0 ? settle_ms : 1);
	gdk_display_sync(display);
	while (g_main_context_iteration(NULL, FALSE)) {}

	GdkRGBA fg = { 0.92f, 0.92f, 0.92f, 1.0f };
	GdkRGBA bg = { 0.06f, 0.07f, 0.09f, 1.0f };
	vte_terminal_set_colors(term, &fg, &bg, NULL, 0);

	/* Feed throughput: colored lines with cursor moves. */
	GString *chunk = g_string_new(NULL);
	if (!strcmp(mode, "logs")) {
		for (int l = 0; l < 20; l++) {
			const char *lvl = l % 4 == 0 ? "\x1b[31mERROR" :
					  l % 4 == 1 ? "\x1b[33mWARN " :
					  l % 4 == 2 ? "\x1b[32mINFO " : "\x1b[36mDEBUG";
			g_string_append_printf(chunk,
				"\x1b[90m2026-12-30T12:%02d:%02d.%03dZ\x1b[0m %s\x1b[0m "
				"service[%d]: request id=%08x latency=%dms path=/api/v1/items/%d\r\n",
				l, (l * 7) % 60, l * 13 % 1000, lvl, 1000 + l,
				(l * 2654435761u) % 0xffffffffu, l * 3 % 250, l);
		}
	} else if (!strcmp(mode, "unicode")) {
		for (int l = 0; l < 20; l++) {
			g_string_append_printf(chunk,
				"\x1b[3%dm┌─┬─┐ │%d│ ╔═╦═╗ ▁▂▃▄▅▆▇█ ░▒▓█ 日本語 한글 ◦•●◉\x1b[0m\r\n",
				l % 8, l);
		}
	} else if (!strcmp(mode, "scroll")) {
		for (int l = 0; l < 20; l++) {
			g_string_append_printf(chunk,
				"\x1b[%d;1H\x1b[48;2;%d;%d;%dm %*s %05d \x1b[0m",
				(l % rows) + 1, (l * 37) % 256, (l * 73) % 256,
				(l * 113) % 256, cols > 20 ? cols - 10 : 4, "", l);
		}
	} else if (!strcmp(mode, "tui")) {
		for (int r = 0; r < rows; r++) {
			g_string_append_printf(chunk,
				"\x1b[%d;1H\x1b[48;2;%d;%d;%dm\x1b[38;2;%d;%d;%dm",
				r + 1, (r * 53) % 256, (r * 97) % 256, (r * 29) % 256,
				255 - (r * 31) % 256, (r * 61) % 256, 128);
			for (int c = 0; c < cols; c++)
				g_string_append_c(chunk,
					" .:-=+*#%@"[(r * 3 + c) % 10]);
			g_string_append(chunk, "\x1b[0m");
		}
	} else {
		for (int l = 0; l < 20; l++) {
			g_string_append_printf(chunk, "\x1b[3%dm line %05d \x1b[0m"
				"\x1b[48;2;%d;%d;%dm                \x1b[0m\r\n",
				l % 8, l, (l * 37) % 256, (l * 73) % 256, (l * 113) % 256);
		}
	}
	int lines = (feed_kb * 1024) / (int)chunk->len + 1;
	guint64 t0 = now_us();
	guint64 c0 = now_cpu_us();
	for (int i = 0; i < lines; i++) {
		vte_terminal_feed(term, chunk->str, (gssize)chunk->len);
		if (feed_pump > 0 && (i % feed_pump) == 0) {
			while (g_main_context_iteration(NULL, FALSE)) {}
		}
	}
	while (g_main_context_iteration(NULL, FALSE)) {}
	gdk_display_sync(display);
	guint64 t1 = now_us();
	guint64 c1 = now_cpu_us();
	double feed_bytes = (double)lines * (double)chunk->len;
	double feed_ms = (double)(t1 - t0) / 1000.0;
	double feed_cpu_ms = (double)(c1 - c0) / 1000.0;
	printf("mode=%s ", mode);
	printf("feed: %.1f MB in %.2f ms = %.1f MB/s (%.2f ms cpu, %dx%d cells, scale %.2f, %dx%d px)\n",
	       feed_bytes / (1024.0 * 1024.0), feed_ms,
	       feed_bytes / (1024.0 * 1024.0) / (feed_ms / 1000.0), feed_cpu_ms,
	       cols, rows, scale, cols * cw, rows * ch);

	/* Full-screen TUI frame updates: clear + colored rows + text. */
	GString *frame = g_string_new(NULL);
	if (!strcmp(mode, "tui")) {
		for (int r = 0; r < rows; r++) {
			g_string_append_printf(frame,
				"\x1b[%d;1H\x1b[48;2;%d;%d;%dm\x1b[38;2;%d;%d;%dm",
				r + 1, (r * 53) % 256, (r * 97) % 256, (r * 29) % 256,
				255 - (r * 31) % 256, (r * 61) % 256, 128);
			for (int c = 0; c < cols; c++)
				g_string_append_c(frame,
					" .:-=+*#%@"[(r * 3 + c) % 10]);
			g_string_append(frame, "\x1b[0m");
		}
	} else if (!strcmp(mode, "unicode")) {
		for (int r = 0; r < rows; r++) {
			g_string_append_printf(frame,
				"\x1b[%d;1H\x1b[3%dm│%-*s│\x1b[0m",
				r + 1, (r % 8), cols - 2, "┌─┬─┐ ╔═╦═╗ ▁▂▃▄▅▆▇█ 日本語 한글");
		}
	} else {
		for (int r = 0; r < rows; r++) {
			g_string_append_printf(frame, "\x1b[%d;1H\x1b[48;2;%d;%d;%dm",
					       r + 1, (r * 53) % 256, (r * 97) % 256,
					       (r * 29) % 256);
			for (int c = 0; c < cols; c += 16)
				g_string_append(frame, "0123456789abcdef");
			g_string_append(frame, "\x1b[0m");
		}
	}
	/* Warm-up frame. */
	vte_terminal_feed(term, frame->str, (gssize)frame->len);
	while (g_main_context_iteration(NULL, FALSE)) {}
	gdk_display_sync(display);
	t0 = now_us();
	c0 = now_cpu_us();
	for (int f = 0; f < frames; f++) {
		vte_terminal_feed(term, frame->str, (gssize)frame->len);
		while (g_main_context_iteration(NULL, FALSE)) {}
		gdk_display_sync(display);
	}
	t1 = now_us();
	c1 = now_cpu_us();
	double frame_ms = (double)(t1 - t0) / 1000.0 / (double)frames;
	double frame_cpu_ms = (double)(c1 - c0) / 1000.0 / (double)frames;
	double frame_bytes = (double)frame->len;
	printf("render: %.3f ms/frame (%.3f ms cpu/frame, %d frames), %.1f MB/s input, %.2f Mpix/frame\n",
	       frame_ms, frame_cpu_ms, frames,
	       frame_bytes / (1024.0 * 1024.0) / (frame_ms / 1000.0),
	       ((double)cols * cw * (double)rows * ch) / 1e6);
	printf("throughput: %.1f frames/s\n", 1000.0 / frame_ms);
	g_string_free(frame, TRUE);
	g_string_free(chunk, TRUE);
	gtk_window_destroy(GTK_WINDOW(window));
	return 0;
}
