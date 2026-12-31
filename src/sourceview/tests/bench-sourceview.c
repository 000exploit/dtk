/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Synthetic highlighting benchmark: full initial highlight and incremental edits. */
#include <gtksourceview/gtksource.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

static double now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static char *data_dir(void)
{
#ifdef SV_UPSTREAM_DATA_DIR
	if (g_file_test(SV_UPSTREAM_DATA_DIR, G_FILE_TEST_IS_DIR))
		return g_strdup(SV_UPSTREAM_DATA_DIR);
#endif
	const char *env = g_getenv("SV_TEST_DATA_DIR");
	if (env && g_file_test(env, G_FILE_TEST_IS_DIR))
		return g_strdup(env);
	const char *fallback = "/home/flex/Projects/KernelBump/refs/gtksourceview-5.22.1/data";
	if (g_file_test(fallback, G_FILE_TEST_IS_DIR))
		return g_strdup(fallback);
	return NULL;
}

int main(void)
{
	gtk_source_init();
	char *data = data_dir();
	if (!data) {
		fprintf(stderr, "upstream data dir not found\n");
		return 1;
	}
	char *ldir = g_build_filename(data, "language-specs", NULL);
	char *sdir = g_build_filename(data, "styles", NULL);
	GtkSourceLanguageManager *lm = gtk_source_language_manager_new();
	const char *lpaths[] = { ldir, NULL };
	gtk_source_language_manager_set_search_path(lm, lpaths);
	GtkSourceStyleSchemeManager *sm = gtk_source_style_scheme_manager_new();
	const char *spaths[] = { sdir, NULL };
	gtk_source_style_scheme_manager_set_search_path(sm, spaths);
	GtkSourceLanguage *c = gtk_source_language_manager_get_language(lm, "c");
	GtkSourceStyleScheme *classic = gtk_source_style_scheme_manager_get_scheme(sm, "classic");

	GString *big = g_string_new(NULL);
	for (int i = 0; i < 4000; i++)
		g_string_append_printf(big, "int value_%d = %d; // comment %d\n", i, i, i);

	GtkSourceBuffer *b = gtk_source_buffer_new_with_language(c);
	gtk_source_buffer_set_style_scheme(b, classic);
	double t0 = now_ms();
	gtk_text_buffer_set_text(GTK_TEXT_BUFFER(b), big->str, (int)big->len);
	double t1 = now_ms();
	printf("initial_highlight_ms=%.2f lines=%d bytes=%d\n", t1 - t0,
	       gtk_text_buffer_get_line_count(GTK_TEXT_BUFFER(b)), (int)big->len);

	double total = 0.0;
	int edits = 20;
	for (int k = 0; k < edits; k++) {
		GtkTextIter it;
		gtk_text_buffer_get_iter_at_line(GTK_TEXT_BUFFER(b), &it, 100 + k * 180);
		gtk_text_iter_set_line_offset(&it, 10);
		double s = now_ms();
		gtk_text_buffer_insert(GTK_TEXT_BUFFER(b), &it, "x", 1);
		total += now_ms() - s;
	}
	printf("incremental_single_insert_avg_ms=%.3f edits=%d\n", total / edits, edits);

	/* Full replacement of a small multi-line comment edit near the top. */
	double total2 = 0.0;
	for (int k = 0; k < edits; k++) {
		GtkTextIter it;
		gtk_text_buffer_get_iter_at_line(GTK_TEXT_BUFFER(b), &it, 5 + k * 180);
		double s = now_ms();
		gtk_text_buffer_insert(GTK_TEXT_BUFFER(b), &it, "/* open\n", -1);
		total2 += now_ms() - s;
	}
	printf("multiline_comment_open_avg_ms=%.3f edits=%d\n", total2 / edits, edits);

	g_string_free(big, TRUE);
	g_object_unref(b);
	g_object_unref(sm);
	g_object_unref(lm);
	g_free(sdir);
	g_free(ldir);
	g_free(data);
	return 0;
}
