/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Headless render tests: tag colors and GtkSourceView highlighted pixels. */
#include <gtksourceview/gtksource.h>
#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static char *data_dir(void)
{
	const char *env = g_getenv("SV_TEST_DATA_DIR");
	if (env && g_file_test(env, G_FILE_TEST_IS_DIR))
		return g_strdup(env);
#ifdef SV_UPSTREAM_DATA_DIR
	if (g_file_test(SV_UPSTREAM_DATA_DIR, G_FILE_TEST_IS_DIR))
		return g_strdup(SV_UPSTREAM_DATA_DIR);
#endif
	const char *candidates[] = {
		"/home/flex/Projects/KernelBump/refs/gtksourceview-5.22.1/data",
		"../refs/gtksourceview-5.22.1/data", NULL
	};
	for (guint i = 0; candidates[i]; i++)
		if (g_file_test(candidates[i], G_FILE_TEST_IS_DIR))
			return g_strdup(candidates[i]);
	return NULL;
}

typedef struct {
	GdkSurface *surface;
	int w;
	int h;
	const guint8 *pixels;
	int stride;
} Shot;

static void shot_take(Shot *s, GtkWidget *window)
{
	GtkNative *native = gtk_widget_get_native(window);
	s->surface = native ? gtk_native_get_surface(native) : NULL;
	s->pixels = NULL;
	s->w = s->h = s->stride = 0;
	if (!s->surface)
		return;
	gdk_display_sync(gdk_display_get_default());
	gdk_headless_surface_get_pixels(s->surface, &s->pixels, &s->w, &s->h, &s->stride);
}

static guint32 pixel_at(const Shot *s, int x, int y)
{
	if (!s->pixels || x < 0 || y < 0 || x >= s->w || y >= s->h)
		return 0;
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride +
						(gsize)x * 4);
}

static void count_colors(const Shot *s, int *red, int *blue, int *green, int *yellow,
			 int *nonwhite, int *darkblue)
{
	*red = *blue = *green = *yellow = *nonwhite = *darkblue = 0;
	for (int y = 0; y < s->h; y++) {
		for (int x = 0; x < s->w; x++) {
			guint32 p = pixel_at(s, x, y);
			int r = (int)((p >> 16) & 0xff);
			int g = (int)((p >> 8) & 0xff);
			int b = (int)(p & 0xff);
			if (r < 245 || g < 245 || b < 245)
				(*nonwhite)++;
			if (r > 180 && g < 90 && b < 90)
				(*red)++;
			if (b > 180 && r < 90 && g < 90)
				(*blue)++;
			if (b > 160 && r < 160 && g < 180 && b > r + 50 && b > g + 30)
				(*darkblue)++;
			if (g > 100 && r < 120 && b < 140 && g > r + 30 && g > b + 10)
				(*green)++;
			if (r > 200 && g > 200 && b < 100)
				(*yellow)++;
		}
	}
}

static GtkWidget *make_window(GtkWidget *child, int w, int h)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(gdk_display_get_default());
	return window;
}

static void test_tag_rendering(void)
{
	GtkWidget *view = gtk_text_view_new();
	GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
	gtk_text_buffer_set_text(buf, "HELLO", -1);
	GtkTextIter s, e;
	gtk_text_buffer_get_bounds(buf, &s, &e);
	GtkTextTag *red_tag = gtk_text_buffer_create_tag(buf, "red",
		"foreground", "#FF0000", "weight", 700, NULL);
	gtk_text_buffer_apply_tag(buf, red_tag, &s, &e);
	GtkWidget *window = make_window(view, 160, 60);
	Shot shot;
	shot_take(&shot, window);
	int red, blue, green, yellow, nonwhite, darkblue;
	count_colors(&shot, &red, &blue, &green, &yellow, &nonwhite, &darkblue);


	CHECK(red > 10);
	CHECK(nonwhite > 20);

	gtk_window_destroy(GTK_WINDOW(window));


	/* Background tag renders a filled rectangle behind the text. */
	view = gtk_text_view_new();
	buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
	gtk_text_buffer_set_text(buf, "HELLO", -1);
	gtk_text_buffer_get_bounds(buf, &s, &e);
	red_tag = gtk_text_buffer_create_tag(buf, "red",
		"foreground", "#FF0000", "weight", 700, NULL);
	GtkTextTag *bg_tag = gtk_text_buffer_create_tag(buf, "bg",
		"background", "#FFFF00", NULL);
	gtk_text_buffer_apply_tag(buf, bg_tag, &s, &e);
	gtk_text_buffer_apply_tag(buf, red_tag, &s, &e);
	window = make_window(view, 160, 60);
	Shot shot2;
	shot_take(&shot2, window);
	int red2, blue2, green2, yellow2, nonwhite2, darkblue2;
	count_colors(&shot2, &red2, &blue2, &green2, &yellow2, &nonwhite2, &darkblue2);


	CHECK(yellow2 > 20);
	CHECK(red2 > 0);

	gtk_window_destroy(GTK_WINDOW(window));

}

static void test_sourceview_rendering(const char *data)
{
	char *ldir = g_build_filename(data, "language-specs", NULL);
	char *sdir = g_build_filename(data, "styles", NULL);
	GtkSourceLanguageManager *lm = gtk_source_language_manager_new();
	const char *lpaths[] = { ldir, NULL };
	gtk_source_language_manager_set_search_path(lm, lpaths);
	GtkSourceLanguage *c = gtk_source_language_manager_get_language(lm, "c");
	GtkSourceStyleSchemeManager *sm = gtk_source_style_scheme_manager_new();
	const char *spaths[] = { sdir, NULL };
	gtk_source_style_scheme_manager_set_search_path(sm, spaths);
	GtkSourceStyleScheme *classic = gtk_source_style_scheme_manager_get_scheme(sm, "classic");
	GtkSourceStyleScheme *dark = gtk_source_style_scheme_manager_get_scheme(sm, "classic-dark");
	CHECK(c != NULL && classic != NULL && dark != NULL);
	if (!c || !classic || !dark) {
		g_object_unref(sm);
		g_object_unref(lm);
		g_free(ldir);
		g_free(sdir);
		return;
	}
	GtkSourceBuffer *buffer = gtk_source_buffer_new_with_language(c);
	gtk_source_buffer_set_style_scheme(buffer, classic);
	gtk_text_buffer_set_text(GTK_TEXT_BUFFER(buffer), "int value = 42; // comment", -1);
	GtkWidget *view = gtk_source_view_new_with_buffer(buffer);
	GtkWidget *window = make_window(view, 320, 100);
	Shot shot;
	shot_take(&shot, window);
	int red, blue, green, yellow, nonwhite, darkblue;
	count_colors(&shot, &red, &blue, &green, &yellow, &nonwhite, &darkblue);


	CHECK(nonwhite > 30);
	CHECK(blue > 5);      /* light classic comment #0000FF */
	CHECK(green > 5);     /* keyword/type #2E8B57 */

	/* Switch to classic-dark and repaint: dark blue comment #80A0FF. */
	gtk_source_buffer_set_style_scheme(buffer, dark);
	gtk_widget_queue_draw(view);
	gdk_display_sync(gdk_display_get_default());
	Shot shot2;
	shot_take(&shot2, window);
	int red2, blue2, green2, yellow2, nonwhite2, darkblue2;
	count_colors(&shot2, &red2, &blue2, &green2, &yellow2, &nonwhite2, &darkblue2);
	CHECK(darkblue2 > 5);

	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(buffer);
	g_object_unref(sm);
	g_object_unref(lm);
	g_free(ldir);
	g_free(sdir);
}

int main(void)
{
	if (!gtk_init_check()) return 77;
	gtk_source_init();
	test_tag_rendering();
	char *data = data_dir();
	if (data) {
		test_sourceview_rendering(data);
		g_free(data);
	} else {
		printf("test-sourceview-render: upstream data not found, skipping sourceview render\n");
	}
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("sourceview-render OK\n");
	return 0;
}
