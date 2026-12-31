/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Build-time GtkBuilder XML -> .dtkui compiler and binary -> canonical XML
 * dumper (host tool).
 */
#include "dtkuib.h"

#include <stdio.h>
#include <string.h>

static void usage(const char *argv0)
{
	fprintf(stderr,
		"usage: %s INPUT.ui OUTPUT.dtkui\n"
		"       %s --to-xml INPUT.dtkui [OUTPUT.xml]\n",
		argv0, argv0);
}

static int dump_xml(const char *input, const char *output)
{
	char *data = NULL;
	gsize len = 0;
	GError *error = NULL;
	if (!g_file_get_contents(input, &data, &len, &error)) {
		fprintf(stderr, "dtkbuilder-compile: %s: %s\n", input,
			error ? error->message : "read error");
		g_clear_error(&error);
		return 1;
	}
	GBytes *bytes = g_bytes_new_take(data, len);
	DtkUiBinary *bin = dtk_ui_binary_load(bytes, &error);
	g_bytes_unref(bytes);
	if (!bin) {
		fprintf(stderr, "dtkbuilder-compile: %s: %s\n", input,
			error ? error->message : "invalid binary");
		g_clear_error(&error);
		return 1;
	}
	char *xml = dtk_ui_binary_to_xml(bin);
	dtk_ui_binary_free(bin);
	if (!xml) {
		fprintf(stderr, "dtkbuilder-compile: %s: dump failed\n", input);
		return 1;
	}
	int rc = 0;
	if (output) {
		if (!g_file_set_contents(output, xml, -1, &error)) {
			fprintf(stderr, "dtkbuilder-compile: %s: %s\n", output,
				error ? error->message : "write error");
			g_clear_error(&error);
			rc = 1;
		}
	} else {
		fputs(xml, stdout);
	}
	g_free(xml);
	return rc;
}

static int compile_ui(const char *input, const char *output)
{
	char *data = NULL;
	gsize len = 0;
	GError *error = NULL;
	if (!g_file_get_contents(input, &data, &len, &error)) {
		fprintf(stderr, "dtkbuilder-compile: %s: %s\n", input,
			error ? error->message : "read error");
		g_clear_error(&error);
		return 1;
	}
	GBytes *bytes = dtk_ui_compile_xml(data, len, &error);
	g_free(data);
	if (!bytes) {
		fprintf(stderr, "dtkbuilder-compile: %s: %s\n", input,
			error ? error->message : "compile error");
		g_clear_error(&error);
		return 1;
	}
	gsize out_len = 0;
	const guint8 *out = g_bytes_get_data(bytes, &out_len);
	int rc = 0;
	if (!g_file_set_contents(output, (const char *)out, (gssize)out_len, &error)) {
		fprintf(stderr, "dtkbuilder-compile: %s: %s\n", output,
			error ? error->message : "write error");
		g_clear_error(&error);
		rc = 1;
	}
	g_bytes_unref(bytes);
	return rc;
}

int main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "--to-xml") == 0)
		return dump_xml(argv[2], NULL);
	if (argc == 4 && strcmp(argv[1], "--to-xml") == 0)
		return dump_xml(argv[2], argv[3]);
	if (argc == 3 && argv[1][0] != '-')
		return compile_ui(argv[1], argv[2]);
	usage(argv[0]);
	return 2;
}
