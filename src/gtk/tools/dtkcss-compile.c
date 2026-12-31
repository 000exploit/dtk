/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * CSS compiler / binary stylesheet dumper (host tool, no GTK dependency).
 *
 *   dtkcss-compile INPUT.css OUTPUT.dtkcss
 *   dtkcss-compile --to-css INPUT.dtkcss [OUTPUT.css]
 */
#include "dtkcss-private.h"

#include <stdio.h>
#include <string.h>

static int usage(const char *argv0)
{
	fprintf(stderr,
		"usage: %s INPUT.css OUTPUT.dtkcss\n"
		"       %s --to-css INPUT.dtkcss [OUTPUT.css]\n",
		argv0, argv0);
	return 2;
}

static int compile_css(const char *input, const char *output)
{
	char *data = NULL;
	gsize length = 0;
	GError *error = NULL;
	if (!g_file_get_contents(input, &data, &length, &error)) {
		fprintf(stderr, "dtkcss-compile: %s: %s\n", input,
			error ? error->message : "read error");
		g_clear_error(&error);
		return 1;
	}
	DtkCssStylesheet *sheet = dtk_css_stylesheet_parse(data, length, &error);
	g_free(data);
	if (!sheet) {
		fprintf(stderr, "dtkcss-compile: %s: %s\n", input,
			error ? error->message : "parse error");
		g_clear_error(&error);
		return 1;
	}
	GBytes *bytes = dtk_css_binary_compile(sheet, &error);
	dtk_css_stylesheet_free(sheet);
	if (!bytes) {
		fprintf(stderr, "dtkcss-compile: %s: %s\n", input,
			error ? error->message : "compile error");
		g_clear_error(&error);
		return 1;
	}
	gsize out_len = 0;
	const guint8 *out = g_bytes_get_data(bytes, &out_len);
	if (!g_file_set_contents(output, (const char *)out, (gssize)out_len, &error)) {
		fprintf(stderr, "dtkcss-compile: %s: %s\n", output,
			error ? error->message : "write error");
		g_clear_error(&error);
		g_bytes_unref(bytes);
		return 1;
	}
	g_bytes_unref(bytes);
	return 0;
}

static int to_css(const char *input, const char *output)
{
	char *data = NULL;
	gsize length = 0;
	GError *error = NULL;
	if (!g_file_get_contents(input, &data, &length, &error)) {
		fprintf(stderr, "dtkcss-compile: %s: %s\n", input,
			error ? error->message : "read error");
		g_clear_error(&error);
		return 1;
	}
	GBytes *bytes = g_bytes_new_take(data, length);
	DtkCssBinary *bin = dtk_css_binary_load(bytes, &error);
	g_bytes_unref(bytes);
	if (!bin) {
		fprintf(stderr, "dtkcss-compile: %s: %s\n", input,
			error ? error->message : "invalid compiled CSS");
		g_clear_error(&error);
		return 1;
	}
	char *css = dtk_css_binary_to_string(bin);
	dtk_css_binary_free(bin);
	if (!css) {
		fprintf(stderr, "dtkcss-compile: %s: serialization failed\n", input);
		return 1;
	}
	int ret = 0;
	if (output) {
		if (!g_file_set_contents(output, css, -1, &error)) {
			fprintf(stderr, "dtkcss-compile: %s: %s\n", output,
				error ? error->message : "write error");
			g_clear_error(&error);
			ret = 1;
		}
	} else if (fputs(css, stdout) == EOF) {
		fprintf(stderr, "dtkcss-compile: stdout: write error\n");
		ret = 1;
	}
	g_free(css);
	return ret;
}

int main(int argc, char **argv)
{
	if (argc == 4 && strcmp(argv[1], "--to-css") == 0)
		return to_css(argv[2], argv[3]);
	if (argc == 3 && strcmp(argv[1], "--to-css") == 0)
		return to_css(argv[2], NULL);
	if (argc == 3 && argv[1][0] != '-')
		return compile_css(argv[1], argv[2]);
	return usage(argv[0]);
}
