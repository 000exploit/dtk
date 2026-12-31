/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless behavioural and rendering tests for the DTK VteTerminal widget.
 * Exercises libvterm emulation, text/attribute extraction, scrollback,
 * selection/clipboard, input, resize/reflow, signals, layout and pixels on
 * the DTK headless GDK backend.
 */
#include <vte/vte.h>
#include <gdk/gdkheadless.h>
#include <gtk/gtk.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef HAVE_PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#endif
#ifndef PCRE2_MULTILINE
#define PCRE2_MULTILINE 0x00000400u
#endif
#ifndef PCRE2_SUBSTITUTE_GLOBAL
#define PCRE2_SUBSTITUTE_GLOBAL 0x00000100u
#endif

static int failures;

#define CHECK(cond)                                                                  \
	do {                                                                         \
		if (!(cond)) {                                                       \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                  \
		}                                                                    \
	} while (0)

static void destroy_floating(GtkWidget *widget)
{
	if (!widget)
		return;
	if (gtk_widget_get_parent(widget))
		gtk_widget_unparent(widget);
	if (g_object_is_floating(widget)) {
		g_object_ref_sink(widget);
		g_object_unref(widget);
	} else {
		g_object_unref(widget);
	}
}

static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static int count_pixels(GdkSurface *surface, int x0, int y0, int w, int h, guint32 color)
{
	int n = 0;
	for (int y = y0; y < y0 + h; y++)
		for (int x = x0; x < x0 + w; x++)
			if (pixel_at(surface, x, y) == color)
				n++;
	return n;
}

static gboolean has_pixel_matching(GdkSurface *surface, int x0, int y0, int w, int h,
				   gboolean (*pred)(guint32))
{
	for (int y = y0; y < y0 + h; y++)
		for (int x = x0; x < x0 + w; x++)
			if (pred(pixel_at(surface, x, y)))
				return TRUE;
	return FALSE;
}

static gboolean pred_red(guint32 p)
{
	unsigned r = (p >> 16) & 0xff, g = (p >> 8) & 0xff, b = p & 0xff;
	return r > 180 && g < 80 && b < 80;
}

static gboolean pred_reddish(guint32 p)
{
	unsigned r = (p >> 16) & 0xff, g = (p >> 8) & 0xff, b = p & 0xff;
	return r > 50 && g < 100 && b < 100;
}

static gboolean pred_green(guint32 p)
{
	unsigned r = (p >> 16) & 0xff, g = (p >> 8) & 0xff, b = p & 0xff;
	return g > 180 && r < 80 && b < 80;
}

static void settle(GdkSurface *surface)
{
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
}

static int signal_counts[8];
static int last_char_w, last_char_h;

static void on_bell(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[0]++;
}
static void on_title(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[1]++;
}
static void on_cursor_moved(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[2]++;
}
static void on_selection(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[3]++;
}
static void on_char_size(VteTerminal *t, guint w, guint h, gpointer d)
{
	(void)t;
	(void)d;
	last_char_w = (int)w;
	last_char_h = (int)h;
	signal_counts[4]++;
}
static void on_contents(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[5]++;
}
static void on_cwd(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[6]++;
}
static void on_cfile(VteTerminal *t, gpointer d)
{
	(void)t;
	(void)d;
	signal_counts[7]++;
}

/* ------------------------------------------------------------------ */

static void test_creation_and_properties(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	CHECK(widget != NULL);
	CHECK(VTE_IS_TERMINAL(term));
	CHECK(GTK_IS_WIDGET(widget));
	CHECK(VTE_TERMINAL_GET_CLASS(term) != NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(widget), "vte-terminal") == 0);
	CHECK(vte_terminal_get_row_count(term) == 24);
	CHECK(vte_terminal_get_column_count(term) == 80);
	CHECK(vte_terminal_get_char_width(term) == 10);
	CHECK(vte_terminal_get_char_height(term) == 21);
	CHECK(vte_terminal_get_scrollback_lines(term) == 1000);
	CHECK(vte_terminal_get_cursor_blink_mode(term) == VTE_CURSOR_BLINK_SYSTEM);
	CHECK(vte_terminal_get_cursor_shape(term) == VTE_CURSOR_SHAPE_BLOCK);
	CHECK(vte_terminal_get_input_enabled(term));
	CHECK(vte_terminal_get_allow_bold(term));
	CHECK(vte_terminal_get_bold_is_bright(term));
	CHECK(vte_terminal_get_rewrap_on_resize(term));
	CHECK(!vte_terminal_get_has_selection(term));
	CHECK(fabs(vte_terminal_get_font_scale(term) - 1.0) < 1e-9);
	CHECK(vte_terminal_get_font_size(term) == 16);
	CHECK(vte_terminal_get_xalign(term) == VTE_ALIGN_START);
	CHECK(vte_terminal_get_yalign(term) == VTE_ALIGN_START);
	CHECK(vte_terminal_get_enable_sixel(term) == FALSE);
	CHECK(vte_terminal_get_enable_a11y(term) == FALSE);
	CHECK(vte_terminal_get_enable_bidi(term) == FALSE);
	CHECK(vte_terminal_get_allow_hyperlink(term) == FALSE);
	CHECK(g_strcmp0(vte_terminal_get_encoding(term), "UTF-8") == 0);
	CHECK(VTE_CHECK_VERSION(0, 84, 0));
	CHECK(!VTE_CHECK_VERSION(1, 0, 0));
	CHECK(vte_get_major_version() == 0);
	CHECK(vte_get_minor_version() == 84);
	CHECK(vte_get_micro_version() == 3);
	char *shell = vte_get_user_shell();
	CHECK(shell && *shell);
	g_free(shell);
	CHECK(vte_get_feature_flags() == 0);
	CHECK(vte_get_features() != NULL);

	VtePtyFlags flags = VTE_PTY_DEFAULT;
	(void)flags;
	CHECK(VTE_TYPE_CURSOR_BLINK_MODE != 0);
	CHECK(VTE_TYPE_CURSOR_SHAPE != 0);
	CHECK(VTE_TYPE_TEXT_BLINK_MODE != 0);
	CHECK(VTE_TYPE_ERASE_BINDING != 0);
	CHECK(VTE_TYPE_FORMAT != 0);
	CHECK(VTE_TYPE_ALIGN != 0);
	CHECK(VTE_TYPE_PTY_FLAGS != 0);

	/* GObject properties and round-trips */
	g_object_set(term, "scrollback-lines", 321, "cursor-shape", VTE_CURSOR_SHAPE_IBEAM,
		     "cursor-blink-mode", VTE_CURSOR_BLINK_ON, "allow-bold", FALSE,
		     "bold-is-bright", FALSE, "mouse-autohide", TRUE, "input-enabled", FALSE,
		     "scroll-on-output", TRUE, "scroll-on-keystroke", FALSE,
		     "rewrap-on-resize", FALSE, "clear-background", FALSE, NULL);
	gint ival = 0;
	gboolean bval = TRUE;
	GValue v = { 0 };
	g_value_init(&v, G_TYPE_INT);
	g_object_get_property(G_OBJECT(term), "scrollback-lines", &v);
	ival = g_value_get_int(&v);
	g_value_unset(&v);
	CHECK(ival == 321);
	g_value_init(&v, G_TYPE_BOOLEAN);
	g_object_get_property(G_OBJECT(term), "allow-bold", &v);
	bval = g_value_get_boolean(&v);
	g_value_unset(&v);
	CHECK(bval == FALSE);
	g_value_init(&v, G_TYPE_BOOLEAN);
	g_object_get_property(G_OBJECT(term), "pointer-autohide", &v);
	bval = g_value_get_boolean(&v);
	g_value_unset(&v);
	CHECK(bval == TRUE);
	CHECK(vte_terminal_get_cursor_shape(term) == VTE_CURSOR_SHAPE_IBEAM);
	CHECK(vte_terminal_get_cursor_blink_mode(term) == VTE_CURSOR_BLINK_ON);
	CHECK(vte_terminal_get_scrollback_lines(term) == 321);
	CHECK(!vte_terminal_get_allow_bold(term));
	CHECK(!vte_terminal_get_bold_is_bright(term));
	CHECK(vte_terminal_get_mouse_autohide(term));
	CHECK(!vte_terminal_get_input_enabled(term));
	CHECK(vte_terminal_get_scroll_on_output(term));
	CHECK(!vte_terminal_get_scroll_on_keystroke(term));
	CHECK(!vte_terminal_get_rewrap_on_resize(term));
	g_value_init(&v, G_TYPE_INT);
	g_object_get_property(G_OBJECT(term), "column-count", &v);
	CHECK(g_value_get_int(&v) == 80);
	g_value_unset(&v);
	g_value_init(&v, G_TYPE_STRING);
	g_object_get_property(G_OBJECT(term), "window-title", &v);
	CHECK(g_strcmp0(g_value_get_string(&v), "") == 0);
	g_value_unset(&v);

	/* Scale and metrics */
	vte_terminal_set_font_scale(term, 2.0);
	CHECK(fabs(vte_terminal_get_font_scale(term) - 2.0) < 1e-9);
	CHECK(vte_terminal_get_char_width(term) == 20);
	CHECK(vte_terminal_get_char_height(term) == 42);
	vte_terminal_set_font_scale(term, 1.0);
	vte_terminal_set_font_size(term, 24);
	CHECK(vte_terminal_get_font_size(term) == 24);
	CHECK(vte_terminal_get_char_height(term) == 31);
	CHECK(vte_terminal_get_char_width(term) == 14);
	vte_terminal_set_cell_size(term, 8, 16);
	CHECK(vte_terminal_get_char_width(term) == 8);
	CHECK(vte_terminal_get_char_height(term) == 16);
	vte_terminal_set_font_family(term, "Fira Mono");
	CHECK(g_strcmp0(vte_terminal_get_font_family(term), "Fira Mono") == 0);
	vte_terminal_set_font_family(term, NULL);
	CHECK(vte_terminal_get_font_family(term) == NULL);
	vte_terminal_set_font(term, NULL);
	CHECK(vte_terminal_get_font(term) == NULL);
	vte_terminal_set_font_options(term, NULL);
	CHECK(vte_terminal_get_font_options(term) == NULL);

	vte_terminal_set_size(term, 40, 10);
	CHECK(vte_terminal_get_column_count(term) == 40);
	CHECK(vte_terminal_get_row_count(term) == 10);

	/* Encoding compatibility */
	GError *err = NULL;
	CHECK(vte_terminal_set_encoding(term, "UTF-8", &err));
	CHECK(err == NULL);
	CHECK(!vte_terminal_set_encoding(term, "ISO-8859-1", &err));
	CHECK(err != NULL);
	g_clear_error(&err);
	CHECK(vte_get_encoding_supported("utf-8"));
	CHECK(!vte_get_encoding_supported("KOI8-R"));
	char **encs = vte_get_encodings(FALSE);
	CHECK(encs && encs[0] && g_strcmp0(encs[0], "UTF-8") == 0 && encs[1] == NULL);
	g_strfreev(encs);

	destroy_floating(widget);
}

static void test_feed_text_utf8_cursor_signals(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 20, 5);
	signal_counts[0] = signal_counts[1] = signal_counts[2] = 0;
	signal_counts[3] = signal_counts[4] = signal_counts[5] = 0;
	signal_counts[6] = signal_counts[7] = 0;
	last_char_w = last_char_h = 0;
	g_signal_connect(term, "bell", G_CALLBACK(on_bell), NULL);
	g_signal_connect(term, "window-title-changed", G_CALLBACK(on_title), NULL);
	g_signal_connect(term, "cursor-moved", G_CALLBACK(on_cursor_moved), NULL);
	g_signal_connect(term, "selection-changed", G_CALLBACK(on_selection), NULL);
	g_signal_connect(term, "char-size-changed", G_CALLBACK(on_char_size), NULL);
	g_signal_connect(term, "contents-changed", G_CALLBACK(on_contents), NULL);
	g_signal_connect(term, "current-directory-uri-changed", G_CALLBACK(on_cwd), NULL);
	g_signal_connect(term, "current-file-uri-changed", G_CALLBACK(on_cfile), NULL);

	vte_terminal_feed(term, "Hello, world!\r\n", -1);
	char *text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text && strstr(text, "Hello, world!\n") != NULL);
	g_free(text);
	glong col = -1, row = -1;
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(col == 0 && row == 1);

	/* UTF-8 (including wide) */
	vte_terminal_feed(term, "Привет Ω 漢", -1);
	text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text && strstr(text, "Привет Ω 漢") != NULL);
	g_free(text);
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(row == 1);
	CHECK(col == 11); /* 6 cyrillic + space + Ω + space + wide 漢 */

	/* Cursor movement and erase */
	vte_terminal_feed(term, "\r\x1b[K\x1b[2;3H", -1);
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(col == 2 && row == 1);
	CHECK(signal_counts[2] > 0);
	CHECK(signal_counts[5] > 0);
	text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text && strstr(text, "Hello, world!") != NULL);
	g_free(text);

	/* BEL, OSC title, OSC 7 cwd, OSC 6 file URI */
	vte_terminal_feed(term, "\a", 1);
	CHECK(signal_counts[0] == 1);
	vte_terminal_feed(term, "\x1b]0;My Terminal\a", -1);
	CHECK(signal_counts[1] >= 1);
	CHECK(g_strcmp0(vte_terminal_get_window_title(term), "My Terminal") == 0);
	char *prop = NULL;
	g_object_get(term, "window-title", &prop, NULL);
	CHECK(g_strcmp0(prop, "My Terminal") == 0);
	g_free(prop);
	vte_terminal_feed(term, "\x1b]7;file://host/tmp/dir\x1b\\", -1);
	CHECK(g_strcmp0(vte_terminal_get_current_directory_uri(term), "file://host/tmp/dir") == 0);
	CHECK(signal_counts[6] == 1);
	vte_terminal_feed(term, "\x1b]6;file://host/tmp/dir/file.txt\x1b\\", -1);
	CHECK(g_strcmp0(vte_terminal_get_current_file_uri(term),
			"file://host/tmp/dir/file.txt") == 0);
	CHECK(signal_counts[7] == 1);

	/* char-size-changed */
	vte_terminal_set_font_scale(term, 2.0);
	CHECK(signal_counts[4] == 1);
	CHECK(last_char_w == 20 && last_char_h == 42);
	vte_terminal_set_font_scale(term, 1.0);
	CHECK(signal_counts[4] == 2);

	/* Reset clears screen and history; title stays as terminal state until changed */
	vte_terminal_feed(term, "\x1b]0;After\x07\x1b]7;\x1b]6;\x07", -1);
	vte_terminal_reset(term, TRUE, TRUE);
	text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text != NULL);
	CHECK(strstr(text, "Hello") == NULL);
	g_free(text);
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(col == 0 && row == 0);

	destroy_floating(widget);
}

static void test_attributes_and_colors_api(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 20, 4);
	GdkRGBA fg = { 0.9f, 0.9f, 0.9f, 1.0f };
	GdkRGBA bg = { 0.05f, 0.05f, 0.08f, 1.0f };
	GdkRGBA pal[256];
	for (int i = 0; i < 16; i++) {
		pal[i].red = (float)i / 16.0f;
		pal[i].green = 0.25f;
		pal[i].blue = 0.75f;
		pal[i].alpha = 1.0f;
	}
	pal[1].red = 1.0f;
	pal[1].green = 0.0f;
	pal[1].blue = 0.0f;
	pal[9].red = 1.0f;
	pal[9].green = 0.0f;
	pal[9].blue = 0.0f;
	pal[2].red = 0.0f;
	pal[2].green = 1.0f;
	pal[2].blue = 0.0f;
	vte_terminal_set_colors(term, &fg, &bg, pal, 16);
	GdkRGBA draw_bg;
	vte_terminal_get_color_background_for_draw(term, &draw_bg);
	CHECK(fabs(draw_bg.red - bg.red) < 1e-6);
	CHECK(fabs(draw_bg.green - bg.green) < 1e-6);
	CHECK(fabs(draw_bg.blue - bg.blue) < 1e-6);

	/* Font attributes, palette, bright, truecolor and 256-color */
	vte_terminal_feed(term,
			  "\x1b[1;4;31mA\x1b[0;3;9mB\x1b[0;38;2;10;20;30mC"
			  "\x1b[0;48;5;21mD\x1b[0m <&>",
			  -1);
	GArray *attrs = g_array_new(FALSE, FALSE, sizeof(VteCharAttributes));
	char *text = vte_terminal_get_text(term, NULL, NULL, attrs);
	CHECK(text != NULL && strstr(text, "ABCD <&>") != NULL);
	CHECK(attrs->len >= 5);
	VteCharAttributes *a = &g_array_index(attrs, VteCharAttributes, 0);
	CHECK(a->underline == 1);
	CHECK(a->strikethrough == 0);
	CHECK(a->fore.red > 60000 && a->fore.green < 1000);
	a = &g_array_index(attrs, VteCharAttributes, 1);
	CHECK(a->underline == 0);
	CHECK(a->strikethrough == 1);
	a = &g_array_index(attrs, VteCharAttributes, 2);
	CHECK(a->fore.red > 2000 && a->fore.red < 3000);
	CHECK(a->fore.green > 4000 && a->fore.green < 6000);
	CHECK(a->fore.blue > 7000 && a->fore.blue < 8000);
	/* 256-color 21 = 0000ff background */
	a = &g_array_index(attrs, VteCharAttributes, 3);
	CHECK(a->back.blue > 64000 && a->back.red < 100 && a->back.green < 100);
	g_free(text);
	g_array_free(attrs, TRUE);

	/* Selection text in text and HTML formats, escaped markup */
	vte_terminal_select_all(term);
	CHECK(vte_terminal_get_has_selection(term));
	text = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(text && strstr(text, "ABCD <&>") != NULL);
	CHECK(text && strchr(text, '\n') != NULL);
	g_free(text);
	text = vte_terminal_get_text_selected(term, VTE_FORMAT_HTML);
	CHECK(text && strstr(text, "<pre>") != NULL && strstr(text, "&lt;&amp;&gt;") != NULL);
	g_free(text);
	text = vte_terminal_get_text_format(term, VTE_FORMAT_HTML);
	CHECK(text && strstr(text, "<pre>") != NULL && strstr(text, "&lt;&amp;&gt;") != NULL);
	g_free(text);
	gsize len = 0;
	text = vte_terminal_get_text_selected_full(term, VTE_FORMAT_TEXT, &len);
	CHECK(text && len == strlen(text) && len > 0);
	g_free(text);
	/* Range extraction: row 0, cols 0..2 -> "ABC" */
	text = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 0, 3, &len);
	CHECK(text && g_strcmp0(text, "ABC") == 0 && len == 3);
	g_free(text);
	/* Range full screen (rows 0..3 boundary end_col 0): includes trailing newline */
	text = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 4, 0, NULL);
	CHECK(text && strstr(text, "ABCD <&>") != NULL);
	g_free(text);
	vte_terminal_reset(term, FALSE, FALSE);
	CHECK(!vte_terminal_get_has_selection(term));
	vte_terminal_set_default_colors(term);
	vte_terminal_get_color_background_for_draw(term, &draw_bg);
	CHECK(fabs(draw_bg.red - 0.0f) < 1e-6 && fabs(draw_bg.green - 0.0f) < 1e-6 &&
	      fabs(draw_bg.blue - 0.0f) < 1e-6);

	/* write_contents_sync */
	GOutputStream *mem = g_memory_output_stream_new_resizable();
	vte_terminal_feed(term, "stream me\n", -1);
	GError *err = NULL;
	CHECK(vte_terminal_write_contents_sync(term, mem, VTE_WRITE_DEFAULT, NULL, &err));
	CHECK(err == NULL);
	GBytes *bytes = g_memory_output_stream_steal_as_bytes(G_MEMORY_OUTPUT_STREAM(mem));
	gsize blen = 0;
	const char *bdata = g_bytes_get_data(bytes, &blen);
	CHECK(bdata && blen > 0 && memmem(bdata, blen, "stream me", 9) != NULL);
	g_bytes_unref(bytes);
	g_object_unref(mem);

	destroy_floating(widget);
}

static void feed_lines(VteTerminal *term, int n)
{
	for (int i = 1; i <= n; i++) {
		char buf[32];
		int len = snprintf(buf, sizeof(buf), "L%d%s", i, i < n ? "\r\n" : "");
		vte_terminal_feed(term, buf, len);
	}
}

static void test_scrollback_and_viewport(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_set_scrollback_lines(term, 100);
	feed_lines(term, 10);
	char *view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L7") && strstr(view, "L10") && !strstr(view, "L1\n"));
	g_free(view);
	gsize len = 0;
	char *all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0,
						       (long)vte_terminal_get_row_count(term) + 20,
						       0, &len);
	CHECK(all && strstr(all, "L1") && strstr(all, "L10") && len > 0);
	g_free(all);
	/* Scroll back two lines into history */
	vte_terminal_scroll(term, 2);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L5") && strstr(view, "L8") && !strstr(view, "L10"));
	g_free(view);
	vte_terminal_scroll_to_bottom(term);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L10"));
	g_free(view);

	/* Trim history to 3 lines */
	vte_terminal_set_scrollback_lines(term, 3);
	all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 20, 0, NULL);
	CHECK(all && !strstr(all, "L1\n") && !strstr(all, "L2\n") && strstr(all, "L10"));
	g_free(all);

	/* New output while scrolled up keeps or follows policy */
	vte_terminal_set_scrollback_lines(term, 100);
	feed_lines(term, 12);
	vte_terminal_scroll(term, 3);
	vte_terminal_set_scroll_on_output(term, TRUE);
	vte_terminal_feed(term, "\r\nL13", -1);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L13"));
	g_free(view);

	/* Reset without history clear keeps scrollback; with clear removes it */
	vte_terminal_reset(term, TRUE, FALSE);
	all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 30, 0, NULL);
	CHECK(all && strstr(all, "L10"));
	g_free(all);
	vte_terminal_reset(term, TRUE, TRUE);
	all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 30, 0, NULL);
	CHECK(all && !strstr(all, "L10"));
	g_free(all);

	/* Ring-buffer scrollback wrap: exactly limit lines retained in order. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_set_scrollback_lines(term, 5);
	feed_lines(term, 20);
	all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 20, 0, NULL);
	CHECK(all != NULL);
	CHECK(all && strstr(all, "L16") && strstr(all, "L20"));
	CHECK(all && !strstr(all, "L11\n") && !strstr(all, "L1\n"));
	g_free(all);
	vte_terminal_scroll(term, 4);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L13") && strstr(view, "L16"));
	g_free(view);
	vte_terminal_scroll_to_bottom(term);

	/* Zero scrollback */
	vte_terminal_set_scrollback_lines(term, 0);
	feed_lines(term, 8);
	all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 20, 0, NULL);
	CHECK(all && !strstr(all, "L1\n") && strstr(all, "L8"));
	g_free(all);
	vte_terminal_set_scrollback_lines(term, 1000);

	destroy_floating(widget);
}

static void test_alt_screen_and_resize(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_feed(term, "MAIN", -1);
	vte_terminal_feed(term, "\x1b[?1049h", -1);
	vte_terminal_feed(term, "\x1b[2J\x1b[HALT", -1);
	char *view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "ALT") && !strstr(view, "MAIN"));
	g_free(view);
	vte_terminal_feed(term, "\x1b[?1049l", -1);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "MAIN") && !strstr(view, "ALT"));
	g_free(view);

	/* Wrapping and resize */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_set_rewrap_on_resize(term, TRUE);
	CHECK(vte_terminal_get_rewrap_on_resize(term));
	vte_terminal_feed(term, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", -1);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != NULL);
	g_free(view);
	g_object_set(term, "scrollback-lines", 100, NULL);
	vte_terminal_set_size(term, 10, 4);
	view = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 12, 0, NULL);
	/* Soft-wrapped pieces join without newline */
	CHECK(view && strstr(view, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != NULL);
	g_free(view);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_set_rewrap_on_resize(term, FALSE);
	CHECK(!vte_terminal_get_rewrap_on_resize(term));
	vte_terminal_set_rewrap_on_resize(term, TRUE);

	/* Tabs, backspace, carriage return, erase/insert/delete basics */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_feed(term, "abc\tX\rY\x1b[2Cz\x08W", -1);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view != NULL && view[0] == 'Y');
	g_free(view);

	destroy_floating(widget);
}

static void test_selection_clipboard_pointer(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 20 * cw, 4 * ch);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_set_scrollback_lines(term, 1000);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle(surface);
	CHECK(gtk_widget_get_width(widget) == 20 * cw);
	CHECK(gtk_widget_get_height(widget) == 4 * ch);
	CHECK(vte_terminal_get_column_count(term) == 20);
	CHECK(vte_terminal_get_row_count(term) == 4);

	vte_terminal_feed(term, "abcdef\r\nsecond line\r\n", -1);
	vte_terminal_feed(term, "third", -1);
	gdk_display_sync(gdk_surface_get_display(surface));

	/* Drag from cell (1,0) to cell (3,0): selects "bcd" */
	gdk_headless_inject_pointer_motion(surface, 1.5 * cw, 0.5 * ch);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, 3.5 * cw, 0.5 * ch);
	CHECK(vte_terminal_get_has_selection(term));
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	CHECK(vte_terminal_get_has_selection(term));
	char *sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel && g_strcmp0(sel, "bcd") == 0);
	g_free(sel);
	vte_terminal_copy_clipboard_format(term, VTE_FORMAT_TEXT);
	GdkClipboard *clipboard = gtk_widget_get_clipboard(widget);
	CHECK(clipboard != NULL);
	char *clip = gdk_clipboard_get_text(clipboard);
	CHECK(clip && g_strcmp0(clip, "bcd") == 0);
	g_free(clip);
	vte_terminal_copy_primary(term);
	clip = gdk_clipboard_get_text(clipboard);
	CHECK(clip && g_strcmp0(clip, "bcd") == 0);
	g_free(clip);
	vte_terminal_select_all(term);
	sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel && strstr(sel, "abcdef") && strstr(sel, "second line") && strstr(sel, "third"));
	g_free(sel);
	vte_terminal_unselect_all(term);
	CHECK(!vte_terminal_get_has_selection(term));
	CHECK(vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT) == NULL);

	/* Click without drag clears selection */
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	CHECK(!vte_terminal_get_has_selection(term));

	/* Multi-row drag selection */
	gdk_headless_inject_pointer_motion(surface, 0.5 * cw, 0.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, 2.5 * cw, 1.25 * ch); /* cell 2,1 */
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel != NULL && strstr(sel, "abc") && strstr(sel, "sec"));
	g_free(sel);

	/* Selection while terminal is focused and key input toggles nothing */
	vte_terminal_unselect_all(term);
	g_object_set(term, "input-enabled", FALSE, NULL);
	CHECK(!vte_terminal_get_input_enabled(term));
	g_object_set(term, "input-enabled", TRUE, NULL);
	CHECK(vte_terminal_get_input_enabled(term));

	/* Mouse reporting mode consumes clicks and selects nothing */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[?1000h\x1b[?1006h", -1);
	gdk_headless_inject_pointer_motion(surface, 1.5 * cw, 0.5 * ch);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	CHECK(!vte_terminal_get_has_selection(term));
	vte_terminal_feed(term, "\x1b[?1000l", -1);

	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_render(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	GtkWidget *window = gtk_window_new();
	/* 10 cols x 3 rows using the embedded Adwaita Mono cell metrics. */
	gtk_window_set_default_size(GTK_WINDOW(window), 10 * cw, 3 * ch);
	vte_terminal_set_size(term, 10, 3);
	vte_terminal_set_scrollback_lines(term, 10);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle(surface);
	CHECK(gtk_widget_get_width(widget) == 10 * cw);
	CHECK(gtk_widget_get_height(widget) == 3 * ch);
	CHECK(vte_terminal_get_column_count(term) == 10);
	CHECK(vte_terminal_get_row_count(term) == 3);

	/* Background + palette cell + truecolor cell */
	GdkRGBA fg = { 1.0f, 1.0f, 1.0f, 1.0f };
	GdkRGBA bg = { 0x10 / 255.0f, 0x20 / 255.0f, 0x30 / 255.0f, 1.0f };
	GdkRGBA pal[256];
	for (int i = 0; i < 16; i++) {
		pal[i].red = 0; pal[i].green = 0; pal[i].blue = 0; pal[i].alpha = 1;
	}
	pal[1].red = 1.0f; pal[1].green = 0.0f; pal[1].blue = 0.0f;
	pal[2].red = 0.0f; pal[2].green = 1.0f; pal[2].blue = 0.0f;
	pal[4].red = 0.0f; pal[4].green = 0.0f; pal[4].blue = 1.0f;
	pal[196].red = 1.0f; pal[196].green = 0.0f; pal[196].blue = 0.0f;
	pal[196].alpha = 1.0f;
	vte_terminal_set_colors(term, &fg, &bg, pal, 256);
	vte_terminal_set_cursor_blink_mode(term, VTE_CURSOR_BLINK_OFF);
	vte_terminal_set_clear_background(term, TRUE);
	vte_terminal_feed(term, "\x1b[41m \x1b[0;48;2;10;20;30m \x1b[0m", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	guint32 bgpix = 0xff102030u;
	CHECK(pixel_at(surface, 10 * cw - 1, 3 * ch - 1) == bgpix);
	/* cell (0,0) background red */
	CHECK(pixel_at(surface, 1, 1) == 0xffff0000u);
	/* cell (1,0) background truecolor #0a141e */
	CHECK(pixel_at(surface, cw + 1, 1) == 0xff0a141e);

	/* Foreground glyph pixels: cell (2,0) green 'A' on default bg */
	vte_terminal_feed(term, "\x1b[0;38;2;0;255;0mA", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(has_pixel_matching(surface, 2 * cw, 0, cw, ch, pred_green));

	/* 256-color indexed foreground cell (3,0): palette[196] red 'B' */
	vte_terminal_feed(term, "\x1b[0;38;5;196mB", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(has_pixel_matching(surface, 3 * cw, 0, cw, ch, pred_red));

	/* Underline and strike */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[4mU\x1b[0;9mS", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	/* underline at the cell's underline row should have fg pixels */
	CHECK(count_pixels(surface, 0, ch - 2, cw, 1, 0xffffffffu) > 0);
	/* strike at the middle row for cell (1,0) */
	CHECK(count_pixels(surface, cw, ch / 2, cw, 1, 0xffffffffu) > 0);

	/* Cursor shapes */
	vte_terminal_set_cursor_shape(term, VTE_CURSOR_SHAPE_BLOCK);
	GdkRGBA cursor = { 0.0f, 1.0f, 1.0f, 1.0f }; /* #00ffff */
	vte_terminal_set_color_cursor(term, &cursor);
	vte_terminal_reset(term, TRUE, TRUE);
	gdk_display_sync(gdk_surface_get_display(surface));
	/* cursor at (0,0), empty cell: first rows pixels cyan */
	CHECK(pixel_at(surface, 2, 1) == 0xff00ffffu);
	vte_terminal_set_cursor_shape(term, VTE_CURSOR_SHAPE_UNDERLINE);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 1) == bgpix);
	CHECK(pixel_at(surface, 2, ch - 1) == 0xff00ffffu);
	vte_terminal_set_cursor_shape(term, VTE_CURSOR_SHAPE_IBEAM);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 0, 1) == 0xff00ffffu);
	CHECK(pixel_at(surface, 4, 1) == bgpix);
	vte_terminal_set_cursor_shape(term, VTE_CURSOR_SHAPE_BLOCK);
	/* Cursor invisible via DECTCEM ?25l */
	vte_terminal_feed(term, "\x1b[?25l", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 1) == bgpix);
	vte_terminal_feed(term, "\x1b[?25h", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 1) == 0xff00ffffu);

	/* Selection highlight */
	GdkRGBA hb = { 1.0f, 0.0f, 1.0f, 1.0f }; /* magenta */
	vte_terminal_set_color_highlight(term, &hb);
	vte_terminal_select_all(term);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 5 * cw + 2, ch / 2) == 0xffff00ffu);
	vte_terminal_unselect_all(term);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 5 * cw + 2, ch / 2) == bgpix);

	/* Bold synthetic double-strike and blink/hidden text */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[1mI", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(has_pixel_matching(surface, 0, 0, cw, ch, pred_red) == FALSE); /* white fg */
	/* Blink hidden: SGR 5 with text-blink-mode ALWAYS and blink phase */
	vte_terminal_set_text_blink_mode(term, VTE_TEXT_BLINK_NEVER);
	/* clear-background false keeps margin transparent */
	vte_terminal_set_clear_background(term, FALSE);
	vte_terminal_reset(term, TRUE, TRUE);
	gdk_display_sync(gdk_surface_get_display(surface));
	/* cell (0,0) default background is now not painted; only cursor etc. */
	char *rt = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(rt != NULL);
	g_free(rt);
	vte_terminal_set_clear_background(term, TRUE);

	/* Reset defaults / transparency */
	vte_terminal_set_default_colors(term);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_rich_text_and_unicode_width(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_feed(term, "A\x1b[31mR\x1b[0m \xe6\xbc\xa2!", -1);
	char *text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text && strstr(text, "AR 漢!") != NULL);
	g_free(text);
	glong col = 0, row = 0;
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(row == 0 && col == 6); /* A,R,space,wide漢(2),! => 6 */
	/* erase in line and delete chars */
	vte_terminal_feed(term, "\r\x1b[3C\x1b[P\x1b[@", -1);
	text = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(text != NULL);
	g_free(text);
	destroy_floating(widget);
}

static void test_font_metrics_and_alignment(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	int mw = 0, mh = 0, box_w = 0;
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	/* Default cell metrics come from the embedded Adwaita Mono 16px face. */
	CHECK(dtk_text_measure_styled(16, 400, FALSE, TRUE, "M", -1, &mw, &mh));
	CHECK(dtk_text_measure_styled(16, 400, FALSE, TRUE, "\xe2\x94\x80",
				      -1, &box_w, NULL));
	CHECK(cw == mw && cw == box_w && ch == mh);
	CHECK(cw == 10 && ch == 21);
	vte_terminal_set_font_size(term, 24);
	CHECK(vte_terminal_get_char_width(term) == 14);
	CHECK(vte_terminal_get_char_height(term) == 31);
	vte_terminal_set_font_size(term, 16);
	CHECK(vte_terminal_get_char_width(term) == 10);
	CHECK(vte_terminal_get_char_height(term) == 21);
	/* Optional Fontconfig/FreeType family lookup changes VTE cell metrics;
	 * without that backend the family request falls back to the atlas. */
	int fw = 0, fh = 0;
	dtk_text_measure_styled_family(16, 400, FALSE, TRUE, "DejaVu Sans Mono",
				       "M", -1, &fw, &fh);
	CHECK(fw > 0 && fh > 0);
	if (fw != vte_terminal_get_char_width(term) ||
	    fh != vte_terminal_get_char_height(term)) {
		vte_terminal_set_font_family(term, "DejaVu Sans Mono");
		CHECK((int)vte_terminal_get_char_width(term) == fw);
		CHECK((int)vte_terminal_get_char_height(term) == fh);
		vte_terminal_set_font_family(term, NULL);
		CHECK(vte_terminal_get_char_width(term) == 10);
		CHECK(vte_terminal_get_char_height(term) == 21);
	}
	cw = (int)vte_terminal_get_char_width(term);
	ch = (int)vte_terminal_get_char_height(term);

	/* Render a 4x2 grid of monospace glyphs; every cell keeps its glyph
	 * aligned to the grid and cells do not bleed outside the grid bounds. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 4 * cw, 2 * ch);
	vte_terminal_set_size(term, 4, 2);
	vte_terminal_set_scrollback_lines(term, 0);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle(surface);
	vte_terminal_feed(term, "\x1b[?25l\x1b[31m" "iiii\r\nWWWW", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	for (int row = 0; row < 2; row++) {
		for (int col = 0; col < 4; col++) {
			CHECK(has_pixel_matching(surface, col * cw, row * ch, cw, ch,
						 pred_reddish) == TRUE);
		}
	}
	gtk_window_destroy(GTK_WINDOW(window));
}


static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void pump_ms_local(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

static void click_at(GdkSurface *surface, double x, double y, guint button)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, button, TRUE);
	gdk_headless_inject_pointer_button(surface, button, FALSE);
}

static void test_selection_advanced_and_scroll(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 20 * cw, 4 * ch);
	vte_terminal_set_size(term, 20, 4);
	vte_terminal_set_scrollback_lines(term, 100);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle(surface);
	vte_terminal_feed(term, "alpha beta gamma\r\nsecond line here\r\nthird", -1);
	gdk_display_sync(gdk_surface_get_display(surface));

	GdkClipboard *cb = gtk_widget_get_clipboard(widget);
	GdkClipboard *primary = gdk_display_get_primary_clipboard(
		gdk_clipboard_get_display(cb));

	/* Double-click selects a word. */
	double wx = 7.5 * cw, wy = 0.5 * ch;
	click_at(surface, wx, wy, GDK_BUTTON_PRIMARY);
	CHECK(!vte_terminal_get_has_selection(term));
	click_at(surface, wx, wy, GDK_BUTTON_PRIMARY);
	CHECK(vte_terminal_get_has_selection(term));
	char *sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel && g_strcmp0(sel, "beta") == 0);
	g_free(sel);
	char *ptext = gdk_clipboard_get_text(primary);
	CHECK(ptext && g_strcmp0(ptext, "beta") == 0);
	g_free(ptext);

	/* Triple-click selects the line. */
	click_at(surface, wx, wy, GDK_BUTTON_PRIMARY);
	sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel && g_strcmp0(sel, "alpha beta gamma") == 0);
	g_free(sel);

	/* Regular clipboard is distinct from primary. */
	gdk_clipboard_set_text(cb, "regular");
	gdk_clipboard_set_text(primary, "primary-value");
	char *rtext = gdk_clipboard_get_text(cb);
	CHECK(rtext && g_strcmp0(rtext, "regular") == 0);
	g_free(rtext);
	vte_terminal_copy_primary(term);
	ptext = gdk_clipboard_get_text(primary);
	CHECK(ptext && g_strcmp0(ptext, "alpha beta gamma") == 0);
	g_free(ptext);
	rtext = gdk_clipboard_get_text(cb);
	CHECK(rtext && g_strcmp0(rtext, "regular") == 0);
	g_free(rtext);
	vte_terminal_copy_clipboard(term);
	rtext = gdk_clipboard_get_text(cb);
	CHECK(rtext && g_strcmp0(rtext, "alpha beta gamma") == 0);
	g_free(rtext);

	/* First-click on a new cell starts a fresh gesture. */
	gdk_headless_advance_time(surface, 1000);
	click_at(surface, 0.5 * cw, 0.5 * ch, GDK_BUTTON_PRIMARY);
	CHECK(!vte_terminal_get_has_selection(term));

	/* Drag selection and autoscroll into scrollback. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "L1\r\nL2\r\nL3\r\nL4\r\nL5\r\nL6\r\nL7\r\nL8\r\nL9\r\nL10", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	gdk_headless_inject_pointer_motion(surface, 0.5 * cw, 0.5 * ch);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, 0.5 * cw, -8.0);
	pump_ms_local(220);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel != NULL && strstr(sel, "L7") != NULL);
	CHECK(sel != NULL && (strstr(sel, "L5") != NULL || strstr(sel, "L4") != NULL ||
			      strstr(sel, "L3") != NULL || strstr(sel, "L2") != NULL));
	g_free(sel);
	vte_terminal_unselect_all(term);

	/* Wheel scrolling is routed to the terminal. */
	vte_terminal_scroll_to_bottom(term);
	char *view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L10") != NULL);
	g_free(view);
	gdk_headless_inject_pointer_motion(surface, 5.5 * cw, 1.5 * ch);
	gdk_headless_inject_scroll_ex(surface, 5.5 * cw, 1.5 * ch, 0.0, -1.0,
				      GDK_SCROLL_UP, GDK_SCROLL_UNIT_WHEEL, FALSE);
	gdk_display_sync(gdk_surface_get_display(surface));
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L9") != NULL && strstr(view, "L10") == NULL);
	g_free(view);
	/* Keyboard scroll bindings. */
	gdk_headless_inject_key_full(surface, TRUE, GDK_KEY_End, GDK_SHIFT_MASK);
	gdk_headless_inject_key_full(surface, FALSE, GDK_KEY_End, GDK_SHIFT_MASK);
	gdk_display_sync(gdk_surface_get_display(surface));
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "L10") != NULL);
	g_free(view);

	/* Ctrl+Shift+C copies to the regular clipboard; Ctrl+Shift+A selects all. */
	gdk_clipboard_set_text(cb, "");
	vte_terminal_select_all(term);
	gdk_headless_inject_key_full(surface, TRUE, GDK_KEY_c, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
	gdk_headless_inject_key_full(surface, FALSE, GDK_KEY_c, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
	rtext = gdk_clipboard_get_text(cb);
	CHECK(rtext && strstr(rtext, "L1") != NULL && strstr(rtext, "L10") != NULL);
	g_free(rtext);
	vte_terminal_unselect_all(term);
	gdk_headless_inject_key_full(surface, TRUE, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
	gdk_headless_inject_key_full(surface, FALSE, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
	CHECK(vte_terminal_get_has_selection(term));

	/* Primary pasting with Shift+Insert is observed through the commit signal
	 * (fed to the child, no PTY attached). */
	(void)0;
	gtk_window_destroy(GTK_WINDOW(window));
}

typedef struct {
	int cwd_count;
	int cwf_count;
	int setup_count;
	double setup_x, setup_y;
	gboolean setup_has_coords;
	GdkEventType setup_type;
} SignalCapture;

static void on_termprop_cwd(VteTerminal *t, const char *name, gpointer data)
{
	(void)t;
	(void)name;
	SignalCapture *cap = data;
	cap->cwd_count++;
}

static void on_termprop_cwf(VteTerminal *t, const char *name, gpointer data)
{
	(void)t;
	(void)name;
	SignalCapture *cap = data;
	cap->cwf_count++;
}

static void on_setup_context_menu(VteTerminal *t, VteEventContext const *context, gpointer data)
{
	(void)t;
	SignalCapture *cap = data;
	cap->setup_count++;
	cap->setup_has_coords = vte_event_context_get_coordinates(context, &cap->setup_x,
								 &cap->setup_y);
	GdkEvent *ev = vte_event_context_get_event(context);
	cap->setup_type = ev ? gdk_event_get_event_type(ev) : GDK_NOTHING;
}

static void test_regex_search_match_hyperlink_termprops(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	vte_terminal_set_size(term, 40, 6);
	vte_terminal_feed(term, "visit https://example.com/path now\r\n"
				"needle here needle there\r\n", -1);

	/* Regex compile: valid, invalid, match vs search purpose. */
	GError *err = NULL;
	VteRegex *bad = vte_regex_new_for_match("(", -1, PCRE2_MULTILINE, &err);
	CHECK(bad == NULL && err != NULL);
	CHECK(err && err->domain == VTE_REGEX_ERROR);
	g_clear_error(&err);
	VteRegex *mre = vte_regex_new_for_match("https?://[^ ]+", -1, PCRE2_MULTILINE, &err);
	CHECK(mre != NULL && err == NULL);
	CHECK(vte_regex_get_type() != 0);
	VteRegex *ref = vte_regex_ref(mre);
	vte_regex_unref(ref);

	/* Match at cell inside URL. */
	int tag = vte_terminal_match_add_regex(term, mre, 0);
	CHECK(tag >= 0);
	vte_terminal_match_set_cursor_name(term, tag, "pointer");
	int out_tag = -99;
	char *match = vte_terminal_check_match_at(term, (10.5) * cw, 0.5 * ch, &out_tag);
	CHECK(match != NULL && out_tag == tag);
	CHECK(match && g_strcmp0(match, "https://example.com/path") == 0);
	g_free(match);
	match = vte_terminal_check_match_at(term, 0.5 * cw, 0.5 * ch, &out_tag);
	CHECK(match == NULL && out_tag == -1);
	g_free(match);
	/* Wrong purpose is rejected. */
	VteRegex *sre = vte_regex_new_for_search("needle", -1, PCRE2_MULTILINE, &err);
	CHECK(sre != NULL && err == NULL);
	CHECK(vte_terminal_match_add_regex(term, sre, 0) == -1);
	vte_terminal_match_remove(term, tag);
	match = vte_terminal_check_match_at(term, (10.5) * cw, 0.5 * ch, &out_tag);
	CHECK(match == NULL);
	g_free(match);
	CHECK(vte_terminal_match_add_regex(term, mre, 0) >= 0);
	vte_terminal_match_remove_all(term);
	match = vte_terminal_check_match_at(term, (10.5) * cw, 0.5 * ch, &out_tag);
	CHECK(match == NULL);
	g_free(match);

	/* Substitute. */
	char *sub = vte_regex_substitute(sre, "one needle two needle", "X", PCRE2_SUBSTITUTE_GLOBAL, &err);
	CHECK(sub != NULL && err == NULL && g_strcmp0(sub, "one X two X") == 0);
	g_free(sub);

	/* Search next/previous + wrap. */
	vte_terminal_search_set_wrap_around(term, TRUE);
	CHECK(vte_terminal_search_get_wrap_around(term));
	vte_terminal_search_set_regex(term, sre, 0);
	CHECK(vte_terminal_search_get_regex(term) == sre);
	CHECK(vte_terminal_search_find_next(term));
	char *sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel && g_strcmp0(sel, "needle") == 0);
	g_free(sel);
	glong scol = 0, srow = 0;
	/* Second match on the same line. */
	CHECK(vte_terminal_search_find_next(term));
	vte_terminal_get_cursor_position(term, &scol, &srow);
	char *sel2 = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel2 && g_strcmp0(sel2, "needle") == 0);
	g_free(sel2);
	/* Wrap back to the first match. */
	CHECK(vte_terminal_search_find_next(term));
	/* Previous wraps to the last match. */
	CHECK(vte_terminal_search_find_previous(term));
	/* Without wrap there is no match after the last one. */
	vte_terminal_search_set_wrap_around(term, FALSE);
	CHECK(!vte_terminal_search_get_wrap_around(term));
	vte_terminal_search_set_regex(term, sre, 0);
	vte_terminal_unselect_all(term);
	CHECK(vte_terminal_search_find_next(term)); /* selects first */
	CHECK(vte_terminal_search_find_next(term)); /* selects second */
	CHECK(!vte_terminal_search_find_next(term)); /* no wrap -> false */
	CHECK(!vte_terminal_get_has_selection(term));
	vte_terminal_search_set_regex(term, NULL, 0);
	CHECK(vte_terminal_search_get_regex(term) == NULL);
	vte_terminal_unselect_all(term);

	/* OSC 8 hyperlinks. */
	vte_terminal_set_allow_hyperlink(term, TRUE);
	CHECK(vte_terminal_get_allow_hyperlink(term));
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[2J\x1b[H\x1b]8;;https://example.org/doc\x1b\\link"
				"\x1b]8;;\x1b\\", -1);
	char *uri = vte_terminal_check_hyperlink_at(term, (1.5) * cw, 0.5 * ch);
	CHECK(uri != NULL && g_strcmp0(uri, "https://example.org/doc") == 0);
	g_free(uri);
	uri = vte_terminal_check_hyperlink_at(term, (8.5) * cw, 0.5 * ch);
	CHECK(uri == NULL);
	g_free(uri);
	vte_terminal_set_allow_hyperlink(term, FALSE);
	uri = vte_terminal_check_hyperlink_at(term, (1.5) * cw, 0.5 * ch);
	CHECK(uri == NULL);

	/* Termprops + detailed termprop-changed signal. */
	SignalCapture cap;
	memset(&cap, 0, sizeof(cap));
	g_signal_connect(term, "termprop-changed::vte.cwd", G_CALLBACK(on_termprop_cwd), &cap);
	g_signal_connect(term, "termprop-changed::vte.cwf", G_CALLBACK(on_termprop_cwf), &cap);
	vte_terminal_feed(term, "\x1b]7;file://host/tmp/dir\x07", -1);
	CHECK(cap.cwd_count == 1);
	vte_terminal_feed(term, "\x1b]6;file://host/tmp/dir/file.txt\x1b\\", -1);
	CHECK(cap.cwf_count == 1);
	GUri *guri = vte_terminal_ref_termprop_uri(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI);
	CHECK(guri != NULL);
	CHECK(guri && g_strcmp0(g_uri_get_scheme(guri), "file") == 0);
	CHECK(guri && g_strcmp0(g_uri_get_path(guri), "/tmp/dir") == 0);
	if (guri)
		g_uri_unref(guri);
	size_t slen = 0;
	const char *sprop = vte_terminal_get_termprop_string(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI,
							     &slen);
	CHECK(sprop != NULL && strstr(sprop, "file://host/tmp/dir") != NULL && slen > 0);
	char *dups = vte_terminal_dup_termprop_string(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI, NULL);
	CHECK(dups && g_strcmp0(dups, sprop) == 0);
	g_free(dups);
	GVariant *var = vte_terminal_ref_termprop_variant(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI);
	CHECK(var != NULL && g_variant_is_of_type(var, G_VARIANT_TYPE_STRING));
	if (var)
		g_variant_unref(var);
	GValue gval = G_VALUE_INIT;
	CHECK(vte_terminal_get_termprop_value(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI, &gval));
	CHECK(g_value_get_string(&gval) != NULL);
	g_value_unset(&gval);
	vte_terminal_reset_termprop(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI);
	CHECK(vte_terminal_ref_termprop_uri(term, VTE_TERMPROP_CURRENT_DIRECTORY_URI) == NULL);
	vte_terminal_feed(term, "\x1b]0;Title Here\x07", -1);
	sprop = vte_terminal_get_termprop_string(term, VTE_TERMPROP_XTERM_TITLE, &slen);
	CHECK(sprop && g_strcmp0(sprop, "Title Here") == 0);
	CHECK(vte_query_termprop(VTE_TERMPROP_XTERM_TITLE, NULL, NULL, NULL, NULL));
	int custom = vte_install_termprop("vte.ext.dtk-test", VTE_PROPERTY_STRING,
					  VTE_PROPERTY_FLAG_NONE);
	CHECK(custom >= 0);
	const char *rname = NULL;
	int rid = -1;
	VtePropertyType rtype = VTE_PROPERTY_INVALID;
	CHECK(vte_query_termprop("vte.ext.dtk-test", &rname, &rid, &rtype, NULL));
	CHECK(rid == custom && rtype == VTE_PROPERTY_STRING && g_strcmp0(rname, "vte.ext.dtk-test") == 0);
	gsize nt = 0;
	const char **names = vte_get_termprops(&nt);
	CHECK(names != NULL && nt > 0);
	g_free(names);

	/* Context menu signal + coordinates on right click. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 40 * cw, 6 * ch);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle(surface);
	GMenu *menu = g_menu_new();
	g_menu_append(menu, "Copy", "vte.copy");
	vte_terminal_set_context_menu_model(term, G_MENU_MODEL(menu));
	CHECK(vte_terminal_get_context_menu_model(term) == G_MENU_MODEL(menu));
	g_object_unref(menu);
	g_signal_connect(term, "setup-context-menu", G_CALLBACK(on_setup_context_menu), &cap);
	double rx = 5.5 * cw, ry = 1.5 * ch;
	click_at(surface, rx, ry, GDK_BUTTON_SECONDARY);
	CHECK(cap.setup_count == 1);
	CHECK(cap.setup_has_coords);
	CHECK(fabs(cap.setup_x - rx) < 2.0 && fabs(cap.setup_y - ry) < 2.0);
	CHECK(cap.setup_type == GDK_BUTTON_PRESS);
	/* Escape closes the popover. */
	gdk_headless_inject_key_full(surface, TRUE, GDK_KEY_Escape, 0);
	gdk_headless_inject_key_full(surface, FALSE, GDK_KEY_Escape, 0);
	gtk_window_destroy(GTK_WINDOW(window));

	(void)tag;
	(void)scol;
	(void)srow;
	vte_regex_unref(mre);
	vte_regex_unref(sre);
}

static int glyph_bbox_height(GdkSurface *surface, int x0, int y0, int w, int h, int *out_w)
{
	int minx = 10000, maxx = -1, miny = 10000, maxy = -1;
	for (int y = y0; y < y0 + h; y++) {
		for (int x = x0; x < x0 + w; x++) {
			guint32 p = pixel_at(surface, x, y);
			unsigned r = (p >> 16) & 0xff, g = (p >> 8) & 0xff, b = p & 0xff;
			if (r > 32 || g > 32 || b > 32) {
				if (x < minx) minx = x;
				if (x > maxx) maxx = x;
				if (y < miny) miny = y;
				if (y > maxy) maxy = y;
			}
		}
	}
	if (maxy < miny) {
		if (out_w)
			*out_w = 0;
		return 0;
	}
	if (out_w)
		*out_w = maxx - minx + 1;
	return maxy - miny + 1;
}

static void test_font_zoom_rendering(void)
{
	static const double scales[] = { 0.5, 1.0, 1.5, 2.0, 4.0 };
	int heights[5];
	int widths[5];
	for (int i = 0; i < 5; i++) {
		GtkWidget *widget = vte_terminal_new();
		VteTerminal *term = VTE_TERMINAL(widget);
		vte_terminal_set_font_scale(term, scales[i]);
		CHECK(fabs(vte_terminal_get_font_scale(term) - scales[i]) < 1e-9);
		int cw = (int)vte_terminal_get_char_width(term);
		int ch = (int)vte_terminal_get_char_height(term);
		CHECK(cw == (int)lround(10 * scales[i]));
		CHECK(ch == (int)lround(21 * scales[i]));
		GtkWidget *window = gtk_window_new();
		gtk_window_set_default_size(GTK_WINDOW(window), 3 * cw, 2 * ch);
		vte_terminal_set_size(term, 3, 2);
		vte_terminal_set_scrollback_lines(term, 0);
		GdkRGBA fg = { 1.0f, 1.0f, 1.0f, 1.0f };
		GdkRGBA bg = { 0.0f, 0.0f, 0.0f, 1.0f };
		vte_terminal_set_colors(term, &fg, &bg, NULL, 0);
		vte_terminal_set_cursor_blink_mode(term, VTE_CURSOR_BLINK_OFF);
		gtk_window_set_child(GTK_WINDOW(window), widget);
		gtk_window_present(GTK_WINDOW(window));
		GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
		settle(surface);
		vte_terminal_feed(term, "\x1b[?25l" "M", -1);
		gdk_display_sync(gdk_surface_get_display(surface));
		int bw = 0;
		heights[i] = glyph_bbox_height(surface, 0, 0, cw, ch, &bw);
		widths[i] = bw;
		CHECK(heights[i] > 0);
		CHECK(bw > 0 && bw <= cw);
		gtk_window_destroy(GTK_WINDOW(window));
	}
	for (int i = 1; i < 5; i++) {
		CHECK(heights[i] > heights[i - 1]);
		CHECK(widths[i] > widths[i - 1]);
	}
	/* Clamping to upstream VTE range [0.25, 4.0]. */
	GtkWidget *w = vte_terminal_new();
	VteTerminal *t = VTE_TERMINAL(w);
	vte_terminal_set_font_scale(t, 0.01);
	CHECK(fabs(vte_terminal_get_font_scale(t) - 0.25) < 1e-9);
	vte_terminal_set_font_scale(t, 99.0);
	CHECK(fabs(vte_terminal_get_font_scale(t) - 4.0) < 1e-9);
	destroy_floating(w);
}


static void test_sixel(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	int cw = (int)vte_terminal_get_char_width(term);
	int ch = (int)vte_terminal_get_char_height(term);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 20 * cw, 8 * ch);
	vte_terminal_set_size(term, 20, 8);
	vte_terminal_set_scrollback_lines(term, 20);
	GdkRGBA fg = { 1.0f, 1.0f, 1.0f, 1.0f };
	GdkRGBA bg = { 0x10 / 255.0f, 0x20 / 255.0f, 0x30 / 255.0f, 1.0f };
	vte_terminal_set_colors(term, &fg, &bg, NULL, 0);
	vte_terminal_set_cursor_blink_mode(term, VTE_CURSOR_BLINK_OFF);
	gtk_window_set_child(GTK_WINDOW(window), widget);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle(surface);
	guint32 bgpix = 0xff102030u;
	const char *payload =
		"\x1bPq\"1;1;10;12#0;2;100;0;0!10~-!10~\x1b\\";

	/* Default disabled (upstream-compatible): consumes DCS, draws no image. */
	CHECK(!vte_terminal_get_enable_sixel(term));
	vte_terminal_feed(term, "\x1b[?25l", -1);
	vte_terminal_feed(term, payload, -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == bgpix);
	CHECK(count_pixels(surface, 0, 0, 10, 12, 0xffff0000u) == 0);

	/* Enable: red 10x12 block rendered via raster + repeat + graphics LF. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_enable_sixel(term, TRUE);
	CHECK(vte_terminal_get_enable_sixel(term));
	vte_terminal_feed(term, "\x1b[?25l", -1);
	vte_terminal_feed(term, payload, -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == 0xffff0000u);
	CHECK(pixel_at(surface, 9, 10) == 0xffff0000u);
	CHECK(pixel_at(surface, 12, 2) == bgpix);
	/* Cursor advanced below the image at the starting column. */
	glong cur_col = -1, cur_row = -1;
	vte_terminal_get_cursor_position(term, &cur_col, &cur_row);
	CHECK(cur_col == 0);
	CHECK(cur_row == 1);

	/* Color register selection, graphics CR ($) and overwrite. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[?25l", -1);
	vte_terminal_feed(term,
			  "\x1bPq\"1;1;6;6#2;2;0;0;100!6~$#3;2;100;0;0!3~\x1b\\",
			  -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 0, 0) == 0xffff0000u);
	CHECK(pixel_at(surface, 2, 0) == 0xffff0000u);
	CHECK(pixel_at(surface, 3, 0) == 0xff0000ffu);
	CHECK(pixel_at(surface, 5, 5) == 0xff0000ffu);
	CHECK(pixel_at(surface, 6, 0) == bgpix);

	/* Chunk-split DCS and transparent unpainted pixels. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[?25l", -1);
	const char *p1 = "\x1bPq\"1;1;4;6#1;2;0;100;0#1!2~";
	for (const char *q = p1; *q; q++)
		vte_terminal_feed(term, q, 1);
	vte_terminal_feed(term, "!2?\x1b\\", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 0, 0) == 0xff00ff00u);
	CHECK(pixel_at(surface, 1, 5) == 0xff00ff00u);
	CHECK(pixel_at(surface, 3, 0) == bgpix); /* transparent pattern */

	/* Alt screen hides main-screen images, returning restores them. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[?25l", -1);
	vte_terminal_feed(term, payload, -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == 0xffff0000u);
	vte_terminal_feed(term, "\x1b[?1049h", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == bgpix);
	vte_terminal_feed(term, "\x1b[?1049l", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == 0xffff0000u);

	/* Reset/full clear removes images. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_feed(term, "\x1b[?25l", -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == bgpix);

	/* Oversized raster is rejected without crashing or allocating. */
	vte_terminal_feed(term,
			  "\x1bPq\"1;1;5000;5000#0;2;100;0;0!10~\x1b\\",
			  -1);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(pixel_at(surface, 2, 2) == bgpix);

	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_scroll_rotation_and_ascii_batch(void)
{
	GtkWidget *widget = vte_terminal_new();
	VteTerminal *term = VTE_TERMINAL(widget);
	vte_terminal_set_size(term, 8, 4);
	vte_terminal_set_scrollback_lines(term, 1000);

	/* Full-screen scrolls rotate the row window; resize/reflow must
	 * normalize it and preserve recent history order. */
	char line[64];
	for (int i = 1; i <= 30; i++) {
		g_snprintf(line, sizeof(line), "L%02d\r\n", i);
		vte_terminal_feed(term, line, -1);
	}
	vte_terminal_set_size(term, 12, 5);
	gsize len = 0;
	char *all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0,
						       100, 0, &len);
	CHECK(all != NULL);
	char *p25 = all ? strstr(all, "L25") : NULL;
	char *p30 = all ? strstr(all, "L30") : NULL;
	CHECK(p25 && p30 && p25 < p30);
	g_free(all);

	/* Rotating the alt screen must not disturb the primary buffer. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 8, 4);
	vte_terminal_feed(term, "PRIMARY", -1);
	vte_terminal_feed(term, "\x1b[?1049h", -1);
	for (int i = 1; i <= 12; i++) {
		g_snprintf(line, sizeof(line), "ALT%02d\r\n", i);
		vte_terminal_feed(term, line, -1);
	}
	char *view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "ALT12") && !strstr(view, "PRIMARY"));
	g_free(view);
	vte_terminal_feed(term, "\x1b[?1049l", -1);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "PRIMARY") && !strstr(view, "ALT12"));
	g_free(view);

	/* Batched printable ASCII: row wrap and combining mark after a run. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 5, 3);
	vte_terminal_feed(term, "abcde", -1);
	glong col = -1, row = -1;
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(col == 4 && row == 0);
	vte_terminal_feed(term, "f", -1);
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(col == 1 && row == 1);
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 8, 3);
	vte_terminal_feed(term, "e\xcc\x81x", -1);
	vte_terminal_get_cursor_position(term, &col, &row);
	CHECK(col == 2 && row == 0);
	view = vte_terminal_get_text_format(term, VTE_FORMAT_TEXT);
	CHECK(view && strstr(view, "e\xcc\x81x") != NULL);
	g_free(view);

	/* Scrollback rows with trailing default blanks are truncated for
	 * storage but still read back as blanks; text/selection remain aligned. */
	vte_terminal_reset(term, TRUE, TRUE);
	vte_terminal_set_size(term, 8, 3);
	vte_terminal_set_scrollback_lines(term, 20);
	vte_terminal_feed(term, "short\r\n", -1);
	for (int i = 0; i < 8; i++)
		vte_terminal_feed(term, "x\r\n", -1);
	all = vte_terminal_get_text_range_format(term, VTE_FORMAT_TEXT, 0, 0, 20, 0, &len);
	CHECK(all && strstr(all, "short"));
	g_free(all);
	vte_terminal_select_all(term);
	char *sel = vte_terminal_get_text_selected(term, VTE_FORMAT_TEXT);
	CHECK(sel && strstr(sel, "short"));
	g_free(sel);
	vte_terminal_unselect_all(term);

	destroy_floating(widget);
}

int main(void)
{
	alarm(30);
	if (!gtk_init_check()) {
		fprintf(stderr, "test-vte-terminal: gtk_init_check failed\n");
		return 1;
	}
	test_creation_and_properties();
	test_font_metrics_and_alignment();
	test_feed_text_utf8_cursor_signals();
	test_attributes_and_colors_api();
	test_scrollback_and_viewport();
	test_alt_screen_and_resize();
	test_selection_clipboard_pointer();
	test_selection_advanced_and_scroll();
	test_regex_search_match_hyperlink_termprops();
	test_font_zoom_rendering();
	test_render();
	test_sixel();
	test_scroll_rotation_and_ascii_batch();
	test_rich_text_and_unicode_width();
	if (failures) {
		fprintf(stderr, "test-vte-terminal: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-vte-terminal: all checks passed\n");
	return 0;
}
