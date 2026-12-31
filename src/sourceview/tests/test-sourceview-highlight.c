/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Syntax highlighting, language/style loading and incremental update tests. */
#include <gtksourceview/gtksource.h>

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
		"../refs/gtksourceview-5.22.1/data",
		NULL
	};
	for (guint i = 0; candidates[i]; i++) {
		if (g_file_test(candidates[i], G_FILE_TEST_IS_DIR))
			return g_strdup(candidates[i]);
	}
	return NULL;
}

static int text_offset(GtkTextBuffer *buffer, const char *needle, int from)
{
	GtkTextIter s, e;
	gtk_text_buffer_get_bounds(buffer, &s, &e);
	char *text = gtk_text_buffer_get_text(buffer, &s, &e, FALSE);
	const char *hit = strstr(text + from, needle);
	int off = hit ? (int)(hit - text) : -1;
	g_free(text);
	return off;
}

static void style_at(GtkTextBuffer *buffer, int offset, char **fg_out, int *weight_out,
		     gboolean *italic_out)
{
	GtkTextIter it;
	gtk_text_buffer_get_iter_at_offset(buffer, &it, offset);
	GSList *tags = gtk_text_iter_get_tags(&it);
	char *fg = NULL;
	int weight = 400;
	gboolean italic = FALSE;
	int best = -1;
	for (GSList *l = tags; l; l = l->next) {
		GtkTextTag *tag = l->data;
		const char *name = gtk_text_tag_get_name(tag);
		if (name && strncmp(name, "gtksourceview:context-classes:", 31) == 0)
			continue;
		char *f = NULL;
		gboolean fg_set = FALSE;
		int w = 400;
		int st = 0;
		gboolean st_set = FALSE;
		g_object_get(tag, "foreground", &f, "foreground-set", &fg_set,
			     "weight", &w, "style", &st, "style-set", &st_set, NULL);
		if (fg_set && best < 1) {
			g_free(fg);
			fg = f;
			weight = w;
			italic = st_set && st != 0;
			best = 1;
		} else {
			g_free(f);
		}
	}
	if (fg_out)
		*fg_out = fg ? fg : g_strdup("");
	else
		g_free(fg);
	if (weight_out)
		*weight_out = weight;
	if (italic_out)
		*italic_out = italic;
	g_slist_free(tags);
}

static gboolean has_class(GtkSourceBuffer *buffer, int offset, const char *cls)
{
	GtkTextIter it;
	gtk_text_buffer_get_iter_at_offset(GTK_TEXT_BUFFER(buffer), &it, offset);
	return gtk_source_buffer_iter_has_context_class(buffer, &it, cls);
}

static void check_color(GtkTextBuffer *buffer, int offset, const char *expected,
			const char *what)
{
	char *fg = NULL;
	style_at(buffer, offset, &fg, NULL, NULL);
	if (strcmp(fg, expected) != 0) {
		fprintf(stderr, "FAIL color %s at %d: got '%s' expected '%s'\n",
			what, offset, fg, expected);
		failures++;
	}
	g_free(fg);
}

static void test_language_manager(const char *data)
{
	char *ldir = g_build_filename(data, "language-specs", NULL);
	GtkSourceLanguageManager *lm = gtk_source_language_manager_new();
	const char *paths[] = { ldir, NULL };
	gtk_source_language_manager_set_search_path(lm, paths);

	const char *const *search = gtk_source_language_manager_get_search_path(lm);
	CHECK(search && strcmp(search[0], ldir) == 0);

	const char *const *ids = gtk_source_language_manager_get_language_ids(lm);
	guint count = 0;
	gboolean has_c = FALSE, has_py = FALSE, has_vala = FALSE, has_json = FALSE,
		 has_md = FALSE, has_sh = FALSE, has_rust = FALSE, has_js = FALSE;
	for (guint i = 0; ids && ids[i]; i++) {
		count++;
		if (strcmp(ids[i], "c") == 0) has_c = TRUE;
		if (strcmp(ids[i], "python3") == 0) has_py = TRUE;
		if (strcmp(ids[i], "vala") == 0) has_vala = TRUE;
		if (strcmp(ids[i], "json") == 0) has_json = TRUE;
		if (strcmp(ids[i], "markdown") == 0) has_md = TRUE;
		if (strcmp(ids[i], "sh") == 0) has_sh = TRUE;
		if (strcmp(ids[i], "rust") == 0) has_rust = TRUE;
		if (strcmp(ids[i], "js") == 0) has_js = TRUE;
	}
	CHECK(count >= 100);
	CHECK(has_c && has_py && has_vala && has_json && has_md && has_sh && has_rust && has_js);

	GtkSourceLanguage *c = gtk_source_language_manager_get_language(lm, "c");
	CHECK(c != NULL);
	CHECK(strcmp(gtk_source_language_get_id(c), "c") == 0);
	CHECK(strcmp(gtk_source_language_get_name(c), "C") == 0);
	CHECK(strcmp(gtk_source_language_get_section(c), "Source") == 0);
	CHECK(!gtk_source_language_get_hidden(c));
	CHECK(gtk_source_language_manager_get_language(lm, "does-not-exist") == NULL);
	char **globs = gtk_source_language_get_globs(c);
	gboolean glob_ok = FALSE;
	for (guint i = 0; globs && globs[i]; i++)
		if (strcmp(globs[i], "*.c") == 0) glob_ok = TRUE;
	CHECK(glob_ok);
	g_strfreev(globs);
	char **mimes = gtk_source_language_get_mime_types(c);
	gboolean mime_ok = FALSE;
	for (guint i = 0; mimes && mimes[i]; i++)
		if (strcmp(mimes[i], "text/x-csrc") == 0) mime_ok = TRUE;
	CHECK(mime_ok);
	g_strfreev(mimes);
	CHECK(strcmp(gtk_source_language_get_metadata(c, "line-comment-start"), "//") == 0);
	CHECK(gtk_source_language_get_style_fallback(c, "c:comment") != NULL);
	CHECK(strcmp(gtk_source_language_get_style_fallback(c, "c:comment"), "def:comment") == 0);

	GtkSourceLanguage *def = gtk_source_language_manager_get_language(lm, "def");
	CHECK(def && gtk_source_language_get_hidden(def));

	/* Filename, mime-type and content-based guessing. */
	CHECK(gtk_source_language_manager_guess_language(lm, "main.c", NULL) == c);
	GtkSourceLanguage *py = gtk_source_language_manager_guess_language(lm, "script.py", NULL);
	CHECK(py && (strcmp(gtk_source_language_get_id(py), "python3") == 0 ||
		     strcmp(gtk_source_language_get_id(py), "python") == 0));
	GtkSourceLanguage *vala = gtk_source_language_manager_guess_language(lm, "app.vala", NULL);
	CHECK(vala && strcmp(gtk_source_language_get_id(vala), "vala") == 0);
	GtkSourceLanguage *json = gtk_source_language_manager_guess_language(lm, "data.json", NULL);
	CHECK(json && strcmp(gtk_source_language_get_id(json), "json") == 0);
	GtkSourceLanguage *md = gtk_source_language_manager_guess_language(lm, "README.md", NULL);
	CHECK(md && strcmp(gtk_source_language_get_id(md), "markdown") == 0);
	GtkSourceLanguage *sh = gtk_source_language_manager_guess_language(lm, "run.sh", NULL);
	CHECK(sh && strcmp(gtk_source_language_get_id(sh), "sh") == 0);
	GtkSourceLanguage *rs = gtk_source_language_manager_guess_language(lm, "lib.rs", NULL);
	CHECK(rs && strcmp(gtk_source_language_get_id(rs), "rust") == 0);
	GtkSourceLanguage *by_mime = gtk_source_language_manager_guess_language(lm, NULL, "application/json");
	CHECK(by_mime && strcmp(gtk_source_language_get_id(by_mime), "json") == 0);
	GtkSourceLanguage *by_shebang = gtk_source_language_manager_guess_language_from_content(
		lm, NULL, "#!/bin/bash\necho hi\n");
	CHECK(by_shebang && strcmp(gtk_source_language_get_id(by_shebang), "sh") == 0);
	GtkSourceLanguage *by_py = gtk_source_language_manager_guess_language_from_content(
		lm, NULL, "#!/usr/bin/env python3\nprint(1)\n");
	CHECK(by_py && (strcmp(gtk_source_language_get_id(by_py), "python3") == 0 ||
			strcmp(gtk_source_language_get_id(by_py), "python") == 0));
	GtkSourceLanguage *by_xml = gtk_source_language_manager_guess_language_from_content(
		lm, NULL, "<?xml version=\"1.0\"?>\n<root/>\n");
	CHECK(by_xml && strcmp(gtk_source_language_get_id(by_xml), "xml") == 0);
	GtkSourceLanguage *by_html = gtk_source_language_manager_guess_language_from_content(
		lm, NULL, "<!DOCTYPE html>\n<html></html>\n");
	CHECK(by_html && strcmp(gtk_source_language_get_id(by_html), "html") == 0);
	GtkSourceLanguage *by_json = gtk_source_language_manager_guess_language_from_content(
		lm, NULL, "{\"a\": 1}\n");
	CHECK(by_json && strcmp(gtk_source_language_get_id(by_json), "json") == 0);

	CHECK(gtk_source_language_manager_guess_language(lm, NULL, NULL) == NULL);
	g_object_unref(lm);
	g_free(ldir);
}

static void test_style_schemes(const char *data)
{
	char *sdir = g_build_filename(data, "styles", NULL);
	GtkSourceStyleSchemeManager *sm = gtk_source_style_scheme_manager_new();
	const char *paths[] = { sdir, NULL };
	gtk_source_style_scheme_manager_set_search_path(sm, paths);
	const char *const *ids = gtk_source_style_scheme_manager_get_scheme_ids(sm);
	gboolean has_classic = FALSE, has_adwaita = FALSE, has_dark = FALSE;
	for (guint i = 0; ids && ids[i]; i++) {
		if (strcmp(ids[i], "classic") == 0) has_classic = TRUE;
		if (strcmp(ids[i], "Adwaita") == 0) has_adwaita = TRUE;
		if (strcmp(ids[i], "classic-dark") == 0) has_dark = TRUE;
	}
	CHECK(has_classic && has_adwaita && has_dark);

	GtkSourceStyleScheme *classic = gtk_source_style_scheme_manager_get_scheme(sm, "classic");
	CHECK(classic != NULL);
	CHECK(strcmp(gtk_source_style_scheme_get_id(classic), "classic") == 0);
	CHECK(strcmp(gtk_source_style_scheme_get_name(classic), "Classic") == 0);
	CHECK(gtk_source_style_scheme_get_description(classic) != NULL);
	CHECK(gtk_source_style_scheme_get_filename(classic) != NULL);
	CHECK(gtk_source_style_scheme_get_authors(classic) != NULL);
	CHECK(strcmp(gtk_source_style_scheme_get_metadata(classic, "variant"), "light") == 0);
	GtkSourceStyle *comment = gtk_source_style_scheme_get_style(classic, "def:comment");
	CHECK(comment != NULL);
	char *fg = NULL;
	gboolean fg_set = FALSE;
	g_object_get(comment, "foreground", &fg, "foreground-set", &fg_set, NULL);
	CHECK(fg_set && fg && strcmp(fg, "#0000FF") == 0);
	g_free(fg);
	GtkSourceStyle *stmt = gtk_source_style_scheme_get_style(classic, "def:statement");
	CHECK(stmt != NULL);
	gboolean bold = FALSE;
	g_object_get(stmt, "bold", &bold, NULL);
	CHECK(bold);
	GtkSourceStyle *bold_type = gtk_source_style_scheme_get_style(classic, "def:type");
	CHECK(bold_type != NULL);
	char *fg_type = NULL;
	g_object_get(bold_type, "foreground", &fg_type, NULL);
	CHECK(fg_type && strcmp(fg_type, "#2E8B57") == 0);
	g_free(fg_type);
	/* use-style resolution */
	GtkSourceStyle *used = gtk_source_style_scheme_get_style(classic, "diff:special-case");
	CHECK(used != NULL);
	GtkSourceStyle *copy = gtk_source_style_copy(used);
	CHECK(copy != NULL && copy != used);
	g_object_unref(copy);

	/* Style scheme apply into tag properties. */
	GtkTextBuffer *tb = gtk_text_buffer_new(NULL);
	GtkTextTag *tag = gtk_text_buffer_create_tag(tb, "test-tag", NULL);
	gtk_source_style_apply(stmt, tag);
	int weight = 400;
	g_object_get(tag, "weight", &weight, NULL);
	CHECK(weight == 700);
	char *tag_fg = NULL;
	gboolean tag_fg_set = FALSE;
	g_object_get(tag, "foreground", &tag_fg, "foreground-set", &tag_fg_set, NULL);
	CHECK(tag_fg_set && tag_fg && strcmp(tag_fg, "#A52A2A") == 0);
	g_free(tag_fg);
	gtk_source_style_apply(NULL, tag);
	gboolean weight_set = TRUE;
	g_object_get(tag, "weight-set", &weight_set, NULL);
	CHECK(!weight_set);
	g_object_unref(tb);

	GtkSourceStyle *italic = gtk_source_style_scheme_get_style(classic, "def:emphasis");
	CHECK(italic != NULL);
	tb = gtk_text_buffer_new(NULL);
	tag = gtk_text_buffer_create_tag(tb, "italic-tag", NULL);
	gtk_source_style_apply(italic, tag);
	int style = 0;
	gboolean style_set = FALSE;
	g_object_get(tag, "style", &style, "style-set", &style_set, NULL);
	CHECK(style_set && style == 2);

	GtkSourceStyle *dark = gtk_source_style_scheme_get_style(
		gtk_source_style_scheme_manager_get_scheme(sm, "classic-dark"), "def:comment");
	CHECK(dark != NULL);
	char *dark_fg = NULL;
	g_object_get(dark, "foreground", &dark_fg, NULL);
	CHECK(dark_fg && strcmp(dark_fg, "#80A0FF") == 0);
	g_free(dark_fg);
	g_object_unref(tb);

	/* Built-in fallback schemes remain available in a fresh manager. */
	GtkSourceStyleSchemeManager *builtin = gtk_source_style_scheme_manager_new();
	GtkSourceStyleScheme *cl = gtk_source_style_scheme_manager_get_scheme(builtin, "Classic");
	GtkSourceStyleScheme *cd = gtk_source_style_scheme_manager_get_scheme(builtin, "Classic-dark");
	CHECK(cl && cd && cl != cd);
	CHECK(strcmp(gtk_source_style_scheme_get_name(cd), "Classic Dark") == 0);
	g_object_unref(builtin);

	g_object_unref(sm);
	g_free(sdir);
}

static int highlight_updated_count;
static void on_highlight_updated(GtkSourceBuffer *buffer, gpointer start, gpointer end,
				 gpointer data)
{
	(void)buffer; (void)start; (void)end; (void)data;
	highlight_updated_count++;
}

static void test_c_highlighting(GtkSourceLanguageManager *lm, GtkSourceStyleScheme *classic,
				GtkSourceStyleScheme *dark)
{
	GtkSourceLanguage *c = gtk_source_language_manager_get_language(lm, "c");
	GtkSourceBuffer *buffer = gtk_source_buffer_new_with_language(c);
	gtk_source_buffer_set_style_scheme(buffer, classic);
	GtkTextBuffer *tb = GTK_TEXT_BUFFER(buffer);
	const char *text =
		"int a = 1;\n"
		"/* start\n"
		"   middle\n"
		"   end */\n"
		"const char *s = \"hi\\n\";\n"
		"// tail comment\n"
		"#define X 1\n"
		"#include <stdio.h>\n"
		"int b = 2;\n";
	gtk_text_buffer_set_text(tb, text, -1);

	check_color(tb, text_offset(tb, "int a", 0), "#2E8B57", "C type");
	check_color(tb, text_offset(tb, "1;", 0), "#FF00FF", "C number");
	check_color(tb, text_offset(tb, "/* start", 0) + 3, "#0000FF", "C comment start");
	check_color(tb, text_offset(tb, "middle", 0) + 1, "#0000FF", "C comment middle line");
	check_color(tb, text_offset(tb, "end */", 0), "#0000FF", "C comment end line");
	check_color(tb, text_offset(tb, "\"hi", 0) + 1, "#FF00FF", "C string");
	check_color(tb, text_offset(tb, "\\n", 0) + 1, "#6A5ACD", "C string escape");
	check_color(tb, text_offset(tb, "tail comment", 0), "#0000FF", "C line comment");
	check_color(tb, text_offset(tb, "#define", 0), "#A020F0", "C preprocessor");
	check_color(tb, text_offset(tb, "stdio.h", 0), "#FF00FF", "C included file");
	check_color(tb, text_offset(tb, "int b", 0), "#2E8B57", "C type after include");

	CHECK(has_class(buffer, text_offset(tb, "/* start", 0) + 2, "comment"));
	CHECK(has_class(buffer, text_offset(tb, "int a", 0), "no-spell-check"));
	/* class-disabled on string removes no-spell-check inside it */
	CHECK(!has_class(buffer, text_offset(tb, "hi", 0), "no-spell-check"));
	gboolean str_class = has_class(buffer, text_offset(tb, "hi", 0), "string");
	CHECK(str_class);
	GtkTextIter cit;
	gtk_text_buffer_get_iter_at_offset(tb, &cit, text_offset(tb, "hi", 0));
	char **classes = gtk_source_buffer_get_context_classes_at_iter(buffer, &cit);
	gboolean found_string = FALSE, found_no_spell = FALSE;
	for (guint i = 0; classes && classes[i]; i++) {
		if (strcmp(classes[i], "string") == 0) found_string = TRUE;
		if (strcmp(classes[i], "no-spell-check") == 0) found_no_spell = TRUE;
	}
	CHECK(found_string && !found_no_spell);
	g_strfreev(classes);

	/* Insert a new line in the middle of the multiline comment. */
	GtkTextIter it;
	gtk_text_buffer_get_iter_at_line(tb, &it, 2);
	gtk_text_buffer_insert(tb, &it, "   inserted\n", -1);
	check_color(tb, text_offset(tb, "inserted", 0), "#0000FF", "inserted comment line");
	check_color(tb, text_offset(tb, "middle", 0), "#0000FF", "shifted comment middle");
	check_color(tb, text_offset(tb, "int b", 0), "#2E8B57", "code after shifted comment");

	/* Remove the closing marker: following code must become comment text. */
	gtk_text_buffer_get_iter_at_line_offset(tb, &it, 4, 7);
	GtkTextIter it2 = it;
	gtk_text_iter_forward_chars(&it2, 2);
	gtk_text_buffer_delete(tb, &it, &it2);
	check_color(tb, text_offset(tb, "int b", 0), "#0000FF", "code swallowed by open comment");
	CHECK(has_class(buffer, text_offset(tb, "int b", 0), "comment"));

	/* Restore the closing marker: code returns to normal. */
	gtk_text_buffer_get_iter_at_line_offset(tb, &it, 4, 7);
	gtk_text_buffer_insert(tb, &it, " */", -1);
	check_color(tb, text_offset(tb, "int b", 0), "#2E8B57", "code restored after comment close");

	/* highlight-updated signal is connectable (emitted by the updater). */
	guint sig = g_signal_connect(buffer, "highlight-updated",
		G_CALLBACK(on_highlight_updated), NULL);
	CHECK(sig > 0);
	gtk_text_buffer_get_iter_at_line(tb, &it, 1);
	gtk_text_buffer_insert(tb, &it, " ", 1);
	CHECK(highlight_updated_count > 0);

	/* Disabling syntax highlighting removes style tags and context classes. */
	gtk_source_buffer_set_highlight_syntax(buffer, FALSE);
	check_color(tb, text_offset(tb, "int b", 0), "", "syntax disabled clears tags");
	CHECK(!has_class(buffer, text_offset(tb, "int b", 0), "comment"));
	CHECK(has_class(buffer, text_offset(tb, "int b", 0), "no-spell-check") == FALSE);
	gtk_source_buffer_set_highlight_syntax(buffer, TRUE);
	check_color(tb, text_offset(tb, "int b", 0), "#2E8B57", "syntax re-enabled");

	/* Style scheme switch recolors existing highlighted text. */
	gtk_source_buffer_set_style_scheme(buffer, dark);
	check_color(tb, text_offset(tb, "tail comment", 0), "#80A0FF", "dark comment color");
	check_color(tb, text_offset(tb, "int b", 0), "#60FF60", "dark type color");
	gtk_source_buffer_set_style_scheme(buffer, classic);
	check_color(tb, text_offset(tb, "tail comment", 0), "#0000FF", "back to classic");

	/* Property access and full text replacement. */
	GtkSourceLanguage *got_lang = NULL;
	GtkSourceStyleScheme *got_scheme = NULL;
	g_object_get(buffer, "language", &got_lang, "style-scheme", &got_scheme, NULL);
	CHECK(got_lang == c);
	CHECK(got_scheme == classic);
	if (got_lang) g_object_unref(got_lang);
	if (got_scheme) g_object_unref(got_scheme);
	gtk_text_buffer_set_text(tb, "int z = 9;\n", -1);
	check_color(tb, 0, "#2E8B57", "after set_text type");
	check_color(tb, 8, "#FF00FF", "after set_text number");

	g_object_unref(buffer);
}

static void test_other_languages(GtkSourceLanguageManager *lm, GtkSourceStyleScheme *classic)
{
	struct {
		const char *id;
		const char *text;
		const char *token;
		const char *color;
	} cases[] = {
		{ "python3", "def f(x):\n    # note\n    return \"ok\"\n", "def", "#A52A2A" },
		{ "python3", "def f(x):\n    # note\n    return \"ok\"\n", "note", "#0000FF" },
		{ "python3", "def f(x):\n    # note\n    return \"ok\"\n", "ok", "#FF00FF" },
		{ "python3", "x = 3.14\n", "3.14", "#FF00FF" },
		{ "vala", "public class A : Object {\n  string s = \"a\"; // c\n}\n", "class", "#A52A2A" },
		{ "vala", "public class A : Object {\n  string s = \"a\"; // c\n}\n", "// c", "#0000FF" },
		{ "vala", "public class A : Object {\n  string s = \"a\"; // c\n}\n", "\"a\"", "#FF00FF" },
		{ "json", "{\"key\": 123, \"b\": true, \"arr\": [1, null, \"str\"]}\n", "key", "#008A8C" },
		{ "json", "{\"key\": 123, \"b\": true, \"arr\": [1, null, \"str\"]}\n", "123", "#FF00FF" },
		{ "json", "{\"key\": 123, \"b\": true, \"arr\": [1, null, \"str\"]}\n", "true", "#FF00FF" },
		{ "json", "{\"key\": 123, \"b\": true, \"arr\": [1, null, \"str\"]}\n", "str", "#FF00FF" },
		{ "markdown", "# Heading\n\nSome **bold** and `code`.\n", "Heading", "#2E8B57" },
		{ "markdown", "# Heading\n\nSome **bold** and `code`.\n", "bold", "#A52A2A" },
		{ "markdown", "# Heading\n\nSome **bold** and `code`.\n", "code", "#008A8C" },
		{ "sh", "#!/bin/bash\n# comment\necho \"hello $USER\"\n", "#!/bin/bash", "#0000FF" },
		{ "sh", "#!/bin/bash\n# comment\necho \"hello $USER\"\n", "echo", "#A52A2A" },
		{ "sh", "#!/bin/bash\n# comment\necho \"hello $USER\"\n", "hello", "#FF00FF" },
		{ "rust", "fn main() {\n  // comment\n  let x: i32 = 42;\n}\n", "fn", "#A52A2A" },
		{ "rust", "fn main() {\n  // comment\n  let x: i32 = 42;\n}\n", "comment", "#0000FF" },
		{ "rust", "fn main() {\n  // comment\n  let x: i32 = 42;\n}\n", "i32", "#2E8B57" },
		{ "rust", "fn main() {\n  // comment\n  let x: i32 = 42;\n}\n", "42", "#FF00FF" },
	};
	for (guint i = 0; i < G_N_ELEMENTS(cases); i++) {
		GtkSourceLanguage *lang = gtk_source_language_manager_get_language(lm, cases[i].id);
		CHECK(lang != NULL);
		if (!lang)
			continue;
		GtkSourceBuffer *b = gtk_source_buffer_new_with_language(lang);
		gtk_source_buffer_set_style_scheme(b, classic);
		gtk_text_buffer_set_text(GTK_TEXT_BUFFER(b), cases[i].text, -1);
		int off = text_offset(GTK_TEXT_BUFFER(b), cases[i].token, 0);
		CHECK(off >= 0);
		char *fg = NULL;
		style_at(GTK_TEXT_BUFFER(b), off, &fg, NULL, NULL);
		if (strcmp(fg, cases[i].color) != 0) {
			fprintf(stderr, "FAIL %s '%s' at %d: got '%s' expected '%s'\n",
				cases[i].id, cases[i].token, off, fg, cases[i].color);
			failures++;
		}
		g_free(fg);
		g_object_unref(b);
	}

	/* Python multiline triple-quoted string updates across lines. */
	GtkSourceLanguage *py = gtk_source_language_manager_get_language(lm, "python3");
	GtkSourceBuffer *pb = gtk_source_buffer_new_with_language(py);
	gtk_source_buffer_set_style_scheme(pb, classic);
	gtk_text_buffer_set_text(GTK_TEXT_BUFFER(pb),
		"x = \"\"\"line1\nline2\nline3\"\"\"\nreturn x\n", -1);
	check_color(GTK_TEXT_BUFFER(pb), text_offset(GTK_TEXT_BUFFER(pb), "line2", 0), "#FF00FF",
		    "triple string middle line");
	check_color(GTK_TEXT_BUFFER(pb), text_offset(GTK_TEXT_BUFFER(pb), "line3", 0), "#FF00FF",
		    "triple string end line");
	GtkTextIter pit;
	gtk_text_buffer_get_iter_at_line(GTK_TEXT_BUFFER(pb), &pit, 1);
	gtk_text_buffer_insert(GTK_TEXT_BUFFER(pb), &pit, "added\n", -1);
	check_color(GTK_TEXT_BUFFER(pb), text_offset(GTK_TEXT_BUFFER(pb), "added", 0), "#FF00FF",
		    "inserted triple string line");
	check_color(GTK_TEXT_BUFFER(pb), text_offset(GTK_TEXT_BUFFER(pb), "line3", 0), "#FF00FF",
		    "shifted triple string end");
	g_object_unref(pb);
}

int main(void)
{
	gtk_source_init();
	char *data = data_dir();
	if (!data) {
		printf("test-sourceview-highlight: upstream data not found, skipping\n");
		return 0;
	}
	test_language_manager(data);
	test_style_schemes(data);

	char *ldir = g_build_filename(data, "language-specs", NULL);
	char *sdir = g_build_filename(data, "styles", NULL);
	GtkSourceLanguageManager *lm = gtk_source_language_manager_new();
	const char *lpaths[] = { ldir, NULL };
	gtk_source_language_manager_set_search_path(lm, lpaths);
	GtkSourceStyleSchemeManager *sm = gtk_source_style_scheme_manager_new();
	const char *spaths[] = { sdir, NULL };
	gtk_source_style_scheme_manager_set_search_path(sm, spaths);
	GtkSourceStyleScheme *classic = gtk_source_style_scheme_manager_get_scheme(sm, "classic");
	GtkSourceStyleScheme *dark = gtk_source_style_scheme_manager_get_scheme(sm, "classic-dark");
	CHECK(classic != NULL && dark != NULL);
	if (classic && dark) {
		test_c_highlighting(lm, classic, dark);
		test_other_languages(lm, classic);
	}
	g_object_unref(sm);
	g_object_unref(lm);
	g_free(sdir);
	g_free(ldir);
	g_free(data);
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("sourceview-highlight OK\n");
	return 0;
}
