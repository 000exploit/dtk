/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GLib compatibility test (DTK and system GLib 2.90):
 * GMarkup parser, flags, chunked parsing, escaping/printf helpers and
 * g_markup_collect_attributes().
 */
#include <glib.h>

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	GString *log;
	GString *text;
	GString *attrs;
	GString *passthrough;
	gint start_count;
	gint end_count;
	gint text_count;
	gint pass_count;
	gint error_count;
	gint last_error_code;
	GQuark last_error_domain;
} ParseData;

static void parse_data_init(ParseData *data)
{
	memset(data, 0, sizeof(*data));
	data->log = g_string_new(NULL);
	data->text = g_string_new(NULL);
	data->attrs = g_string_new(NULL);
	data->passthrough = g_string_new(NULL);
}

static void parse_data_clear(ParseData *data)
{
	g_string_free(data->log, TRUE);
	g_string_free(data->text, TRUE);
	g_string_free(data->attrs, TRUE);
	g_string_free(data->passthrough, TRUE);
}

static void rec_start(GMarkupParseContext *context,
		      const gchar *element_name,
		      const gchar **attribute_names,
		      const gchar **attribute_values,
		      gpointer user_data,
		      GError **error)
{
	ParseData *data = user_data;
	(void)context;
	(void)error;

	assert(element_name != NULL);
	assert(attribute_names != NULL);
	assert(attribute_values != NULL);
	assert(g_markup_parse_context_get_element(context) != NULL);
	assert(strcmp(g_markup_parse_context_get_element(context), element_name) == 0);

	data->start_count++;
	g_string_append_printf(data->log, "S:%s", element_name);
	g_string_append(data->attrs, element_name);
	for (gsize i = 0; attribute_names[i] != NULL; i++) {
		assert(attribute_values[i] != NULL);
		g_string_append_printf(data->log, "[%s=%s]",
				       attribute_names[i], attribute_values[i]);
		g_string_append_printf(data->attrs, ";%s=%s",
				       attribute_names[i], attribute_values[i]);
	}
	assert(attribute_values[0] == NULL || attribute_names[0] != NULL);
	g_string_append_c(data->attrs, '\n');
}

static void rec_end(GMarkupParseContext *context,
		    const gchar *element_name,
		    gpointer user_data,
		    GError **error)
{
	ParseData *data = user_data;
	(void)error;

	data->end_count++;
	assert(g_markup_parse_context_get_element(context) != NULL);
	assert(strcmp(g_markup_parse_context_get_element(context), element_name) == 0);
	g_string_append_printf(data->log, "E:%s", element_name);
}

static void rec_text(GMarkupParseContext *context,
		     const gchar *text,
		     gsize text_len,
		     gpointer user_data,
		     GError **error)
{
	ParseData *data = user_data;
	(void)context;
	(void)error;

	data->text_count++;
	g_string_append_printf(data->log, "T(%zu)", (size_t)text_len);
	g_string_append_len(data->text, text, (gssize)text_len);
}

static void rec_passthrough(GMarkupParseContext *context,
			    const gchar *passthrough_text,
			    gsize text_len,
			    gpointer user_data,
			    GError **error)
{
	ParseData *data = user_data;
	(void)context;
	(void)error;

	data->pass_count++;
	g_string_append_printf(data->log, "P(%zu)", (size_t)text_len);
	g_string_append_len(data->passthrough, passthrough_text, (gssize)text_len);
}

static void rec_error(GMarkupParseContext *context,
		      GError *error,
		      gpointer user_data)
{
	ParseData *data = user_data;
	(void)context;

	assert(error != NULL);
	assert(error->domain == G_MARKUP_ERROR);
	assert(error->message != NULL);
	data->error_count++;
	data->last_error_code = error->code;
	data->last_error_domain = error->domain;
}

static const GMarkupParser rec_parser = {
	rec_start,
	rec_end,
	rec_text,
	rec_passthrough,
	rec_error
};

static gboolean parse_doc(ParseData *data,
			  GMarkupParseFlags flags,
			  const gchar *doc,
			  gssize len,
			  GError **error)
{
	GMarkupParseContext *context = g_markup_parse_context_new(&rec_parser,
								  flags,
								  data,
								  NULL);
	gboolean ok = g_markup_parse_context_parse(context, doc, len, error);
	if (ok)
		ok = g_markup_parse_context_end_parse(context, error);
	g_markup_parse_context_free(context);
	return ok;
}

static gboolean parse_doc_chunks(ParseData *data,
				 GMarkupParseFlags flags,
				 const gchar *doc,
				 gsize chunk_size,
				 GError **error)
{
	GMarkupParseContext *context = g_markup_parse_context_new(&rec_parser,
								  flags,
								  data,
								  NULL);
	gsize len = strlen(doc);
	gboolean ok = TRUE;
	for (gsize i = 0; i < len && ok; i += chunk_size) {
		gsize n = len - i;
		if (n > chunk_size)
			n = chunk_size;
		ok = g_markup_parse_context_parse(context, doc + i, (gssize)n, error);
	}
	if (ok)
		ok = g_markup_parse_context_end_parse(context, error);
	g_markup_parse_context_free(context);
	return ok;
}

static void assert_str(const gchar *actual, const gchar *expected)
{
	if (g_strcmp0(actual, expected) != 0) {
		fprintf(stderr, "string mismatch:\n  actual:   [%s]\n  expected: [%s]\n",
			actual ? actual : "(null)", expected ? expected : "(null)");
		abort();
	}
}

/* ------------------------------------------------------------------ */
/* Escaping and printf helpers                                         */
/* ------------------------------------------------------------------ */

static void test_escape_text(void)
{
	gchar *s = g_markup_escape_text("a&<>\"'b", -1);
	assert_str(s, "a&amp;&lt;&gt;&quot;&apos;b");
	g_free(s);

	s = g_markup_escape_text("a&b", 2);
	assert_str(s, "a&amp;");
	g_free(s);

	s = g_markup_escape_text("abcdef", 0);
	assert_str(s, "");
	g_free(s);

	s = g_markup_escape_text("", -1);
	assert_str(s, "");
	g_free(s);

	const gchar input[] = "a\x01\x08\x09\x0a\x0b\x0c\x0d\x0e\x1f\x7f"
			      "\xc2\x80\xc2\x85\xc2\x9f" "b";
	const gchar expected[] = "a&#x1;&#x8;\t\n&#xb;&#xc;\r&#xe;&#x1f;&#x7f;"
				 "&#x80;\xc2\x85&#x9f;b";
	s = g_markup_escape_text(input, (gssize)(sizeof(input) - 1));
	assert_str(s, expected);
	g_free(s);

	/* Round-trip escaped text through the parser. */
	const gchar *roundtrip = "a&b<c>d\"e'f\x01\x1f\x7f\xc2\x80\xc2\x85z";
	gchar *escaped = g_markup_escape_text(roundtrip, -1);
	gchar *doc = g_strdup_printf("<r>%s</r>", escaped);
	ParseData data;
	parse_data_init(&data);
	GError *error = NULL;
	assert(parse_doc(&data, 0, doc, -1, &error));
	assert(error == NULL);
	assert_str(data.text->str, roundtrip);
	parse_data_clear(&data);
	g_free(doc);
	g_free(escaped);
}

static gchar *vprintf_escaped_helper(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	gchar *result = g_markup_vprintf_escaped(format, args);
	va_end(args);
	return result;
}

static void test_printf_escaped(void)
{
	gchar *s = g_markup_printf_escaped("<%s|%d|%c|%5s|%-5s|%*s>",
					   "a&b", 5, '<', "x", "y", 3, "z");
	assert_str(s, "<a&amp;b|5|&lt;|    x|y    |  z>");
	g_free(s);

	s = g_markup_printf_escaped("%% %s %c", "<&>", '"');
	assert_str(s, "% &lt;&amp;&gt; &quot;");
	g_free(s);

	s = g_markup_printf_escaped("%.2s", "a&b");
	assert_str(s, "a&amp;");
	g_free(s);

	s = g_markup_printf_escaped("plain text");
	assert_str(s, "plain text");
	g_free(s);

	s = vprintf_escaped_helper("%s=%d", "x<y", 42);
	assert_str(s, "x&lt;y=42");
	g_free(s);

	s = vprintf_escaped_helper("%s", "");
	assert_str(s, "");
	g_free(s);
}

/* ------------------------------------------------------------------ */
/* Basic parser semantics                                              */
/* ------------------------------------------------------------------ */

static void test_parser_basic(void)
{
	ParseData data;
	GError *error = NULL;

	parse_data_init(&data);
	assert(parse_doc(&data, 0,
			 "<root a=\"1\" b='2'>text<child/>tail</root>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:root[a=1][b=2]T(4)S:childE:childT(4)E:root");
	assert_str(data.text->str, "texttail");
	assert_str(data.attrs->str, "root;a=1;b=2\nchild\n");
	assert(data.start_count == 2 && data.end_count == 2 && data.text_count == 2);
	assert(data.error_count == 0);
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<a></a>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aT(0)E:a");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<a/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aE:a");
	parse_data_clear(&data);

	/* Entities and numeric character references. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0,
			 "<a>&amp;&lt;&gt;&quot;&apos; &#65; &#x42; &#x1F600;</a>",
			 -1, &error));
	assert(error == NULL);
	assert_str(data.text->str, "&<>\"' A B \xf0\x9f\x98\x80");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, 0,
			 "<a>&#65;&#x20AC;&#xFFFD;&#x1F600;&#x10FFFF;</a>",
			 -1, &error));
	assert(error == NULL);
	assert_str(data.text->str, "A\xe2\x82\xac\xef\xbf\xbd\xf0\x9f\x98\x80\xf4\x8f\xbf\xbf");
	parse_data_clear(&data);

	/* Attribute whitespace/newline normalization. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0,
			 "<a x=\"line1\nline2\tend\r\ncrlf\" y='single &amp; &#65;'/>",
			 -1, &error));
	assert(error == NULL);
	assert_str(data.attrs->str, "a;x=line1 line2 end crlf;y=single & A\n");
	assert_str(data.log->str, "S:a[x=line1 line2 end crlf][y=single & A]E:a");
	parse_data_clear(&data);

	/* Text line ending normalization. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<a>line1\r\nline2\rline3</a>", -1, &error));
	assert(error == NULL);
	assert_str(data.text->str, "line1\nline2\nline3");
	parse_data_clear(&data);

	/* Comments, processing instructions and DOCTYPE passthrough. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0,
			 "<?xml version=\"1.0\"?><!--c--><!DOCTYPE root><a/>",
			 -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "P(21)P(8)P(15)S:aE:a");
	assert_str(data.passthrough->str,
		   "<?xml version=\"1.0\"?><!--c--><!DOCTYPE root>");
	parse_data_clear(&data);

	parse_data_init(&data);
	const gchar *doctype = "<!DOCTYPE a [ <!ELEMENT a \"x\"> ]>";
	gchar *doc = g_strconcat(doctype, "<a/>", NULL);
	assert(parse_doc(&data, 0, doc, -1, &error));
	assert(error == NULL);
	assert_str(data.passthrough->str, doctype);
	assert_str(data.log->str, "P(33)S:aE:a");
	parse_data_clear(&data);
	g_free(doc);

#ifdef DTK_GLIB_BUILD
	/* DTK handles '>' inside quoted DOCTYPE literals in internal subsets. */
	parse_data_init(&data);
	const gchar *quoted_doctype = "<!DOCTYPE root [ <!ENTITY x \"a>b\"> ]>";
	doc = g_strconcat(quoted_doctype, "<a/>", NULL);
	assert(parse_doc(&data, 0, doc, -1, &error));
	assert(error == NULL);
	assert_str(data.passthrough->str, quoted_doctype);
	assert_str(data.log->str, "P(37)S:aE:a");
	parse_data_clear(&data);
	g_free(doc);
#endif

	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<!-- x -- y --><a/>", -1, &error));
	assert(error == NULL);
	assert_str(data.passthrough->str, "<!-- x -- y -->");
	parse_data_clear(&data);

	/* Duplicate attributes are passed through by the parser itself. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<a b=\"1\" b=\"2\"/>", -1, &error));
	assert(error == NULL);
	assert_str(data.attrs->str, "a;b=1;b=2\n");
	parse_data_clear(&data);

	/* Multiple top-level elements and trailing whitespace. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0, "  <a/> <b></b>  ", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aE:aS:bT(0)E:b");
	parse_data_clear(&data);

	/* UTF-8 BOM. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0, "\xef\xbb\xbf<a/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aE:a");
	parse_data_clear(&data);

	/* Non-ASCII element and attribute names. */
	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<caf\xc3\xa9 na\xc3\xafve=\"ok\"/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:caf\xc3\xa9[na\xc3\xafve=ok]E:caf\xc3\xa9");
	parse_data_clear(&data);
}

static void test_cdata(void)
{
	ParseData data;
	GError *error = NULL;

	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<a><![CDATA[x<y&z]]></a>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aT(0)P(17)T(0)E:a");
	assert_str(data.passthrough->str, "<![CDATA[x<y&z]]>");
	assert_str(data.text->str, "");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, G_MARKUP_TREAT_CDATA_AS_TEXT,
			 "<a><![CDATA[x<y&z]]></a>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aT(0)T(5)T(0)E:a");
	assert_str(data.text->str, "x<y&z");
	assert_str(data.passthrough->str, "");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, G_MARKUP_TREAT_CDATA_AS_TEXT,
			 "<![CDATA[]]><a/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "T(0)S:aE:a");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<![CDATA[x<y&z]]><a/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "P(17)S:aE:a");
	parse_data_clear(&data);
}

static void test_flags_ignore_qualified(void)
{
	ParseData data;
	GError *error = NULL;

	parse_data_init(&data);
	assert(parse_doc(&data, G_MARKUP_IGNORE_QUALIFIED,
			 "<?xml version=\"1.0\"?><ns:a ns:x=\"1\" y=\"2\">hi"
			 "<ns:inner/>text</ns:a><b z=\"3\"/>",
			 -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "P(21)S:b[z=3]E:b");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, G_MARKUP_IGNORE_QUALIFIED, "<a ns:x=\"1\" y=\"2\"/>",
			 -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:a[y=2]E:a");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, 0, "<a ns:x=\"1\" y=\"2\"/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:a[ns:x=1][y=2]E:a");
	parse_data_clear(&data);

	parse_data_init(&data);
	assert(parse_doc(&data, G_MARKUP_IGNORE_QUALIFIED, "<ns:a/>", -1, &error));
	assert(error == NULL);
	assert_str(data.log->str, "");
	parse_data_clear(&data);
}

static void test_element_stack(void)
{
	ParseData data;
	GError *error = NULL;
	parse_data_init(&data);

	GMarkupParseContext *context = g_markup_parse_context_new(&rec_parser, 0,
								  &data, NULL);
	const gchar *doc = "<a><b x=\"1\"><c/></b></a>";
	assert(g_markup_parse_context_parse(context, doc, -1, &error));
	assert(error == NULL);

	/* Stack is empty between tags and holds full ancestry during callbacks. */
	assert(g_markup_parse_context_get_element(context) == NULL);
	const GSList *stack = g_markup_parse_context_get_element_stack(context);
	assert(stack == NULL);

	assert(g_markup_parse_context_end_parse(context, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_get_element(context) == NULL);
	assert(g_markup_parse_context_get_element_stack(context) == NULL);
	assert_str(data.log->str,
		   "S:aT(0)S:b[x=1]T(0)S:cE:cT(0)E:bT(0)E:a");
	parse_data_clear(&data);
	g_markup_parse_context_free(context);
}

typedef struct {
	gint depth;
	gint max_depth;
	gint start_events;
	gint end_events;
} StackInfo;

static void stack_start(GMarkupParseContext *context,
			const gchar *element_name,
			const gchar **attribute_names,
			const gchar **attribute_values,
			gpointer user_data,
			GError **error)
{
	StackInfo *info = user_data;
	(void)attribute_names;
	(void)attribute_values;
	(void)error;

	gint n = 0;
	const GSList *stack = g_markup_parse_context_get_element_stack(context);
	assert(stack != NULL);
	assert(strcmp((const gchar *)stack->data, element_name) == 0);
	for (const GSList *l = stack; l; l = l->next) {
		assert(l->data != NULL);
		n++;
	}
	info->depth++;
	assert(n == info->depth);
	if (info->depth > info->max_depth)
		info->max_depth = info->depth;
	assert(strcmp(g_markup_parse_context_get_element(context), element_name) == 0);
	info->start_events++;
}

static void stack_end(GMarkupParseContext *context,
		      const gchar *element_name,
		      gpointer user_data,
		      GError **error)
{
	StackInfo *info = user_data;
	(void)error;

	gint n = 0;
	const GSList *stack = g_markup_parse_context_get_element_stack(context);
	assert(stack != NULL);
	assert(strcmp((const gchar *)stack->data, element_name) == 0);
	for (const GSList *l = stack; l; l = l->next)
		n++;
	assert(n == info->depth);
	info->depth--;
	info->end_events++;
}

static const GMarkupParser stack_parser = {
	stack_start,
	stack_end,
	NULL,
	NULL,
	NULL
};

static void test_stack_callbacks_and_depth(void)
{
	GError *error = NULL;
	StackInfo info = { 0, 0, 0, 0 };

	GMarkupParseContext *context = g_markup_parse_context_new(&stack_parser, 0,
								  &info, NULL);
	assert(g_markup_parse_context_parse(context, "<a><b><c/></b></a>", -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(context, &error));
	assert(error == NULL);
	assert(info.depth == 0 && info.max_depth == 3);
	assert(info.start_events == 3 && info.end_events == 3);
	g_markup_parse_context_free(context);

	/* Deeply nested input is handled iteratively (no recursion). */
	GString *deep = g_string_new(NULL);
	for (gint i = 0; i < 2048; i++)
		g_string_append(deep, "<n>");
	for (gint i = 0; i < 2048; i++)
		g_string_append(deep, "</n>");

	StackInfo deep_info = { 0, 0, 0, 0 };
	context = g_markup_parse_context_new(&stack_parser, 0, &deep_info, NULL);
	assert(g_markup_parse_context_parse(context, deep->str, (gssize)deep->len, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(context, &error));
	assert(error == NULL);
	assert(deep_info.max_depth == 2048);
	assert(deep_info.start_events == 2048 && deep_info.end_events == 2048);
	g_markup_parse_context_free(context);
	g_string_free(deep, TRUE);
}

static void test_positions(void)
{
	ParseData data;
	GError *error = NULL;
	parse_data_init(&data);

	GMarkupParseContext *context = g_markup_parse_context_new(&rec_parser, 0,
								  &data, NULL);
	assert(g_markup_parse_context_parse(context, "<a x=\"1\"", 8, &error));
	assert(error == NULL);
	/* Context is mid-tag; feed remainder in a second call. */
	assert(g_markup_parse_context_parse(context, "/>", 2, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(context, &error));
	assert(error == NULL);
	parse_data_clear(&data);
	g_markup_parse_context_free(context);
}

typedef struct {
	gint starts;
	gint ends;
} PosInfo;

static void pos_start(GMarkupParseContext *context,
		      const gchar *element_name,
		      const gchar **attribute_names,
		      const gchar **attribute_values,
		      gpointer user_data,
		      GError **error)
{
	PosInfo *info = user_data;
	(void)attribute_names;
	(void)attribute_values;
	(void)error;

	gint line = 0, ch = 0;
	g_markup_parse_context_get_position(context, &line, &ch);
	gsize tl = 0, tc = 0, to = 0;
	g_markup_parse_context_get_tag_start(context, &tl, &tc, &to);

	if (strcmp(element_name, "a") == 0 && info->starts == 0) {
		assert(line == 1 && ch == 16);
		assert(g_markup_parse_context_get_offset(context) == 15);
		assert(tl == 1 && tc == 1 && to == 0);

		size_t sl, sc, so, el, ec, eo;
		g_markup_parse_context_get_attribute_position(context, 0,
							      &sl, &sc, &so,
							      &el, &ec, &eo);
		assert(sl == 1 && sc == 4 && so == 3);
		assert(el == 1 && ec == 9 && eo == 8);
		g_markup_parse_context_get_attribute_position(context, 1,
							      &sl, &sc, &so,
							      &el, &ec, &eo);
		assert(sl == 1 && sc == 10 && so == 9);
		assert(el == 1 && ec == 15 && eo == 14);
		/* Optional output pointers may be NULL. */
		size_t only_start = 0, only_end = 0;
		g_markup_parse_context_get_attribute_position(context, 0,
							      NULL, NULL, &only_start,
							      NULL, NULL, &only_end);
		assert(only_start == 3 && only_end == 8);
	}
	info->starts++;
}

static void pos_end(GMarkupParseContext *context,
		    const gchar *element_name,
		    gpointer user_data,
		    GError **error)
{
	PosInfo *info = user_data;
	(void)element_name;
	(void)error;

	gint line = 0, ch = 0;
	g_markup_parse_context_get_position(context, &line, &ch);
	gsize tl = 0, tc = 0, to = 0;
	g_markup_parse_context_get_tag_start(context, &tl, &tc, &to);
	assert(line == 1 && ch == 24);
	assert(g_markup_parse_context_get_offset(context) == 23);
	assert(tl == 1 && tc == 20 && to == 19);
	info->ends++;
}

static const GMarkupParser pos_parser = {
	pos_start,
	NULL,
	NULL,
	NULL,
	NULL
};

static const GMarkupParser pos_end_parser = {
	NULL,
	pos_end,
	NULL,
	NULL,
	NULL
};

static void test_positions_callbacks(void)
{
	GError *error = NULL;
	PosInfo info = { 0, 0 };
	GMarkupParseContext *c = g_markup_parse_context_new(&pos_parser, 0,
							    &info, NULL);
	assert(g_markup_parse_context_parse(c,
					    "<a x=\"1\" y='2'>text</a>", -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert(info.starts == 1);
	g_markup_parse_context_free(c);

	PosInfo end_info = { 0, 0 };
	/* Use a callback with both start and end? start would assert too early,
	 * so verify end position via a dedicated end-only parser. */
	c = g_markup_parse_context_new(&pos_end_parser, 0, &end_info, NULL);
	assert(g_markup_parse_context_parse(c,
					    "<a x=\"1\" y='2'>text</a>", -1,
					    &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert(end_info.ends == 1);
	g_markup_parse_context_free(c);

}

typedef struct {
	gboolean checked;
} MultiInfo;

static void multi_start(GMarkupParseContext *context,
			const gchar *element_name,
			const gchar **attribute_names,
			const gchar **attribute_values,
			gpointer user_data,
			GError **error)
{
	MultiInfo *info = user_data;
	(void)element_name;
	(void)error;

	assert(attribute_names[0] != NULL);
	assert(attribute_names[1] == NULL);
	assert_str(attribute_values[0], "line1 line2 end");

	gint line = 0, ch = 0;
	g_markup_parse_context_get_position(context, &line, &ch);
	gsize tl, tc, to;
	g_markup_parse_context_get_tag_start(context, &tl, &tc, &to);
	assert(line == 3 && ch == 14);
	assert(g_markup_parse_context_get_offset(context) == 28);
	assert(tl == 1 && tc == 1 && to == 0);

	size_t sl, sc, so, el, ec, eo;
	g_markup_parse_context_get_attribute_position(context, 0,
						      &sl, &sc, &so,
						      &el, &ec, &eo);
	assert(sl == 2 && sc == 4 && so == 5);
	assert(el == 3 && ec == 12 && eo == 26);
	info->checked = TRUE;
}

static const GMarkupParser multi_parser = {
	multi_start, NULL, NULL, NULL, NULL
};

static void test_positions_multiline(void)
{
	GError *error = NULL;
	MultiInfo info = { FALSE };
	GMarkupParseContext *c = g_markup_parse_context_new(&multi_parser, 0,
							    &info, NULL);
	const gchar *doc = "<a\n  x = \"line1\nline2\tend\" />";
	assert(g_markup_parse_context_parse(c, doc, -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert(info.checked);
	g_markup_parse_context_free(c);
}

/* ------------------------------------------------------------------ */
/* Chunked parsing                                                     */
/* ------------------------------------------------------------------ */

static void test_chunked_parsing(void)
{
	const gchar *doc =
		"\xef\xbb\xbf<?xml version=\"1.0\"?><!--comment-->"
		"<!DOCTYPE root [<!ELEMENT root ANY>]>"
		"<root attr=\"a&amp;b\nline\" other='x&#65;y'>"
		"Text &lt;utf8 h\xc3\xa9llo&gt; \xf0\x9f\x98\x80"
		"<child/>tail<![CDATA[raw <&>]]></root>";

	for (int cdata = 0; cdata <= 1; cdata++) {
		GMarkupParseFlags flags = cdata ? G_MARKUP_TREAT_CDATA_AS_TEXT : 0;
		ParseData whole;
		GError *error = NULL;
		parse_data_init(&whole);
		assert(parse_doc(&whole, flags, doc, -1, &error));
		assert(error == NULL);

		const gsize chunk_sizes[] = { 1, 2, 3, 5, 7, 13 };
		for (gsize i = 0; i < G_N_ELEMENTS(chunk_sizes); i++) {
			ParseData chunked;
			parse_data_init(&chunked);
			assert(parse_doc_chunks(&chunked, flags, doc,
						chunk_sizes[i], &error));
			assert(error == NULL);
			assert_str(chunked.log->str, whole.log->str);
			assert_str(chunked.text->str, whole.text->str);
			assert_str(chunked.attrs->str, whole.attrs->str);
			assert_str(chunked.passthrough->str, whole.passthrough->str);
			assert(chunked.start_count == whole.start_count);
			assert(chunked.end_count == whole.end_count);
			assert(chunked.text_count == whole.text_count);
			assert(chunked.pass_count == whole.pass_count);
			parse_data_clear(&chunked);
		}
		parse_data_clear(&whole);
	}

	/* Split BOM across three calls. */
	ParseData data;
	GError *error = NULL;
	parse_data_init(&data);
	GMarkupParseContext *c = g_markup_parse_context_new(&rec_parser, 0,
							    &data, NULL);
	assert(g_markup_parse_context_parse(c, "\xef", 1, &error));
	assert(g_markup_parse_context_parse(c, "\xbb", 1, &error));
	assert(g_markup_parse_context_parse(c, "\xbf<a/>", -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aE:a");
	parse_data_clear(&data);
	g_markup_parse_context_free(c);

	/* Split UTF-8 text and entity across chunks. */
	parse_data_init(&data);
	c = g_markup_parse_context_new(&rec_parser, 0, &data, NULL);
	const gchar *pieces[] = { "<a>h\xc3", "\xa9llo &am", "p; \xf0\x9f", "\x98\x80</a>" };
	for (gsize i = 0; i < G_N_ELEMENTS(pieces); i++) {
		assert(g_markup_parse_context_parse(c, pieces[i], -1, &error));
		assert(error == NULL);
	}
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert_str(data.text->str, "h\xc3\xa9llo & \xf0\x9f\x98\x80");
	parse_data_clear(&data);
	g_markup_parse_context_free(c);

	/* Zero-length chunks are accepted and do nothing. */
	parse_data_init(&data);
	c = g_markup_parse_context_new(&rec_parser, 0, &data, NULL);
	assert(g_markup_parse_context_parse(c, "", 0, &error));
	assert(g_markup_parse_context_parse(c, "ignored", 0, &error));
	assert(g_markup_parse_context_parse(c, "<a/>", -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert_str(data.log->str, "S:aE:a");
	parse_data_clear(&data);
	g_markup_parse_context_free(c);
}

/* ------------------------------------------------------------------ */
/* Errors, flags and callbacks                                         */
/* ------------------------------------------------------------------ */

static void expect_parse_error(const gchar *doc, GMarkupParseFlags flags,
			       GMarkupError expected_code)
{
	ParseData data;
	parse_data_init(&data);
	GError *error = NULL;
	gboolean ok = parse_doc(&data, flags, doc, -1, &error);
	assert(!ok);
	assert(error != NULL);
	assert(error->domain == G_MARKUP_ERROR);
	assert(error->code == (gint)expected_code);
	assert(data.error_count >= 1);
	assert(data.last_error_domain == G_MARKUP_ERROR);
	assert(data.last_error_code == (gint)expected_code);
	g_error_free(error);
	parse_data_clear(&data);
}

static void test_errors(void)
{
	expect_parse_error("", 0, G_MARKUP_ERROR_EMPTY);
	expect_parse_error("   \n\t ", 0, G_MARKUP_ERROR_EMPTY);

	const gchar *bad_utf8[] = {
		"<a>\xff</a>",
		"<a b=\"\xff\"/>",
		"<a b='\xc3'/>",
		"<\xff/>",
	};
	for (gsize i = 0; i < G_N_ELEMENTS(bad_utf8); i++)
		expect_parse_error(bad_utf8[i], 0, G_MARKUP_ERROR_BAD_UTF8);

	const gchar *bad_parse[] = {
		"text",
		"<",
		"<a",
		"<a>",
		"<a><b></a></b>",
		"<a></b>",
		"</a>",
		"<>",
		"<a b/>",
		"<a b=1/>",
		"<a b=\"1>",
		"<a b='1>",
		"<a b=\"1\"/",
		"<a/ >",
		"<a><b></a>",
		"<a x=\"1\"",
		"<a x",
		"<a x =",
		"<1a/>",
		"<a !/>",
		"<a>&bogus;</a>",
		"<a>&;</a>",
		"<a>&amp</a>",
		"<a>&</a>",
		"<a>&#;</a>",
		"<a>&#x;</a>",
		"<a>&#0;</a>",
		"<a>&#xD800;</a>",
		"<a>&#x110000;</a>",
		"<a>&#12</a>",
		"<!--unterminated",
		"<?pi",
		"<![CDATA[abc",
		"<!DOCTYPE a [ <!ELEMENT a \"x\">",
		"\xef<a/>",
		"\xef\xbb<a/>",
	};
	for (gsize i = 0; i < G_N_ELEMENTS(bad_parse); i++)
		expect_parse_error(bad_parse[i], 0, G_MARKUP_ERROR_PARSE);

	/* Empty error message prefix checks. */
	ParseData data;
	parse_data_init(&data);
	GError *error = NULL;
	assert(!parse_doc(&data, 0, "", -1, &error));
	assert(error != NULL && error->code == G_MARKUP_ERROR_EMPTY);
	assert(g_str_has_prefix(error->message, "Error on line 1 char 1: "));
	g_error_free(error);
	parse_data_clear(&data);


}

typedef struct {
	gint errors;
	GMarkupError code;
	gchar *message;
} CallbackErrorData;

static void cb_start_error(GMarkupParseContext *context,
			   const gchar *element_name,
			   const gchar **attribute_names,
			   const gchar **attribute_values,
			   gpointer user_data,
			   GError **error)
{
	CallbackErrorData *data = user_data;
	(void)context;
	(void)attribute_names;
	(void)attribute_values;

	if (strcmp(element_name, "bad") == 0)
		g_set_error(error, G_MARKUP_ERROR, G_MARKUP_ERROR_UNKNOWN_ELEMENT,
			    "custom failure");
	(void)data;
}

static void cb_text_error(GMarkupParseContext *context,
			  const gchar *text,
			  gsize text_len,
			  gpointer user_data,
			  GError **error)
{
	CallbackErrorData *data = user_data;
	(void)context;
	(void)data;

	if (text_len == 4 && memcmp(text, "boom", 4) == 0)
		g_set_error(error, G_MARKUP_ERROR, G_MARKUP_ERROR_INVALID_CONTENT,
			    "bad content");
}

static void cb_end_error(GMarkupParseContext *context,
			 const gchar *element_name,
			 gpointer user_data,
			 GError **error)
{
	CallbackErrorData *data = user_data;
	(void)context;

	if (strcmp(element_name, "bad") == 0)
		g_set_error(error, G_MARKUP_ERROR, G_MARKUP_ERROR_INVALID_CONTENT,
			    "bad end");
	(void)data;
}

static void cb_error_record(GMarkupParseContext *context,
			    GError *error,
			    gpointer user_data)
{
	CallbackErrorData *data = user_data;
	(void)context;
	data->errors++;
	data->code = (GMarkupError)error->code;
	g_free(data->message);
	data->message = g_strdup(error->message);
}

static const GMarkupParser cb_start_error_parser = {
	cb_start_error, NULL, NULL, NULL, cb_error_record
};

static const GMarkupParser cb_text_error_parser = {
	NULL, NULL, cb_text_error, NULL, cb_error_record
};

static const GMarkupParser cb_end_error_parser = {
	NULL, cb_end_error, NULL, NULL, cb_error_record
};

static void test_callback_errors_and_prefix_flag(void)
{
	CallbackErrorData data = { 0, 0, NULL };
	GError *error = NULL;

	g_free(data.message);
	data.message = NULL;
	data.errors = 0;
	error = NULL;
	GMarkupParseContext *c = g_markup_parse_context_new(&cb_start_error_parser,
							    0, &data, NULL);
	assert(!g_markup_parse_context_parse(c, "<ok><bad/></ok>", -1, &error));
	assert(error != NULL);
	assert(error->domain == G_MARKUP_ERROR &&
	       error->code == G_MARKUP_ERROR_UNKNOWN_ELEMENT);
	assert_str(error->message, "custom failure");
	assert(data.errors == 1 && data.code == G_MARKUP_ERROR_UNKNOWN_ELEMENT);
	assert_str(data.message, "custom failure");
	g_error_free(error);
	g_markup_parse_context_free(c);

	g_free(data.message);
	data.message = NULL;
	data.errors = 0;
	error = NULL;
	c = g_markup_parse_context_new(&cb_start_error_parser,
				       G_MARKUP_PREFIX_ERROR_POSITION,
				       &data, NULL);
	assert(!g_markup_parse_context_parse(c, "<ok>\n<bad/></ok>", -1, &error));
	assert(error != NULL);
	assert(error->code == G_MARKUP_ERROR_UNKNOWN_ELEMENT);
	assert(g_str_has_prefix(error->message, "Error on line 2 char "));
	assert(g_str_has_suffix(error->message, ": custom failure"));
	assert(data.errors == 1);
	g_error_free(error);
	g_markup_parse_context_free(c);
	g_free(data.message);

	/* Text callback error propagation. */
	data.message = NULL;
	data.errors = 0;
	error = NULL;
	c = g_markup_parse_context_new(&cb_text_error_parser, 0, &data, NULL);
	assert(!g_markup_parse_context_parse(c, "<a>boom</a>", -1, &error));
	assert(error != NULL &&
	       error->code == G_MARKUP_ERROR_INVALID_CONTENT);
	assert_str(error->message, "bad content");
	assert(data.errors == 1);
	g_error_free(error);
	g_markup_parse_context_free(c);
	g_free(data.message);

	/* End callback error propagation. */
	data.message = NULL;
	data.errors = 0;
	error = NULL;
	c = g_markup_parse_context_new(&cb_end_error_parser, 0, &data, NULL);
	assert(!g_markup_parse_context_parse(c, "<bad></bad>", -1, &error));
	assert(error != NULL &&
	       error->code == G_MARKUP_ERROR_INVALID_CONTENT);
	assert_str(error->message, "bad end");
	assert(data.errors == 1);
	g_error_free(error);
	g_markup_parse_context_free(c);
	g_free(data.message);
}

/* ------------------------------------------------------------------ */
/* Lifecycle, user data and subparsers                                 */
/* ------------------------------------------------------------------ */

static gint destroy_count;
static gpointer destroyed_user_data;

static void user_data_destroy(gpointer data)
{
	destroy_count++;
	destroyed_user_data = data;
}

typedef struct {
	gint start;
	gint end;
	gint text;
	gint pass;
} CountData;

static void count_start(GMarkupParseContext *c, const gchar *name,
			const gchar **names, const gchar **values,
			gpointer user_data, GError **error)
{
	CountData *d = user_data;
	(void)c; (void)name; (void)names; (void)values; (void)error;
	d->start++;
}
static void count_end(GMarkupParseContext *c, const gchar *name,
		      gpointer user_data, GError **error)
{
	CountData *d = user_data;
	(void)c; (void)name; (void)error;
	d->end++;
}
static void count_text(GMarkupParseContext *c, const gchar *t, gsize l,
		       gpointer user_data, GError **error)
{
	CountData *d = user_data;
	(void)c; (void)t; (void)l; (void)error;
	d->text++;
}
static void count_pass(GMarkupParseContext *c, const gchar *t, gsize l,
		       gpointer user_data, GError **error)
{
	CountData *d = user_data;
	(void)c; (void)t; (void)l; (void)error;
	d->pass++;
}

static const GMarkupParser count_parser = {
	count_start, count_end, count_text, count_pass, NULL
};

static void test_lifecycle(void)
{
	destroy_count = 0;
	destroyed_user_data = NULL;
	CountData count = { 0, 0, 0, 0 };

	GMarkupParseContext *c = g_markup_parse_context_new(&count_parser,
							     G_MARKUP_TREAT_CDATA_AS_TEXT,
							     &count,
							     user_data_destroy);
	assert(g_markup_parse_context_get_user_data(c) == &count);
	assert(g_markup_parse_context_ref(c) == c);
	assert(destroy_count == 0);

	GError *error = NULL;
	assert(g_markup_parse_context_parse(c, "<a><![CDATA[x]]></a>", -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert(count.start == 1 && count.end == 1 && count.text == 3);

	g_markup_parse_context_unref(c);
	assert(destroy_count == 0);
	g_markup_parse_context_unref(c);
	assert(destroy_count == 1);
	assert(destroyed_user_data == &count);
}

/* Subparser test. */
typedef struct {
	GString *log;
	gint starts;
	gint ends;
	gint texts;
} SubInfo;

typedef struct {
	GString *log;
	GError *saved_error;
	gint errors;
} ParentInfo;

static const GMarkupParser sub_parser;

static void sub_start(GMarkupParseContext *c, const gchar *name,
		      const gchar **names, const gchar **values,
		      gpointer user_data, GError **error)
{
	SubInfo *sub = user_data;
	(void)c; (void)names; (void)values; (void)error;
	sub->starts++;
	g_string_append_printf(sub->log, "SS:%s;", name);
}

static void sub_end(GMarkupParseContext *c, const gchar *name,
		    gpointer user_data, GError **error)
{
	SubInfo *sub = user_data;
	(void)c; (void)error;
	sub->ends++;
	g_string_append_printf(sub->log, "SE:%s;", name);
}

static void sub_text(GMarkupParseContext *c, const gchar *text, gsize len,
		     gpointer user_data, GError **error)
{
	SubInfo *sub = user_data;
	(void)c; (void)error;
	sub->texts++;
	g_string_append_printf(sub->log, "ST:%.*s;", (int)len, text);
}

static const GMarkupParser sub_parser = {
	sub_start, sub_end, sub_text, NULL, NULL
};

static void parent_start(GMarkupParseContext *c, const gchar *name,
			 const gchar **names, const gchar **values,
			 gpointer user_data, GError **error)
{
	ParentInfo *parent = user_data;
	(void)names; (void)values; (void)error;
	if (strcmp(name, "sub") == 0) {
		SubInfo *sub = g_new0(SubInfo, 1);
		sub->log = parent->log;
		g_markup_parse_context_push(c, &sub_parser, sub);
		g_string_append(parent->log, "PUSH;");
	} else {
		g_string_append_printf(parent->log, "PS:%s;", name);
	}
}

static void parent_end(GMarkupParseContext *c, const gchar *name,
		       gpointer user_data, GError **error)
{
	ParentInfo *parent = user_data;
	(void)error;
	if (strcmp(name, "sub") == 0) {
		SubInfo *sub = g_markup_parse_context_pop(c);
		assert(sub != NULL);
		assert(g_markup_parse_context_get_user_data(c) == parent);
		g_string_append_printf(parent->log, "POP:%d,%d,%d;",
				       sub->starts, sub->ends, sub->texts);
		g_free(sub);
	} else {
		g_string_append_printf(parent->log, "PE:%s;", name);
	}
}

static void parent_text(GMarkupParseContext *c, const gchar *text, gsize len,
			gpointer user_data, GError **error)
{
	ParentInfo *parent = user_data;
	(void)c; (void)error;
	g_string_append_printf(parent->log, "PT:%.*s;", (int)len, text);
}

static const GMarkupParser parent_parser = {
	parent_start, parent_end, parent_text, NULL, NULL
};

static void test_subparsers(void)
{
	GString *log = g_string_new(NULL);
	ParentInfo parent = { log, NULL, 0 };
	GError *error = NULL;

	GMarkupParseContext *c = g_markup_parse_context_new(&parent_parser, 0,
							     &parent, NULL);
	assert(g_markup_parse_context_parse(c,
					    "<root>a<sub><x/>b</sub>c<y/></root>",
					    -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert_str(log->str,
		   "PS:root;PT:a;PUSH;ST:;SS:x;SE:x;ST:b;POP:1,1,2;PT:c;PS:y;PE:y;PT:;PE:root;");
	g_markup_parse_context_free(c);
	g_string_free(log, TRUE);
}

typedef struct {
	GString *log;
	gint sub_errors;
	gint parent_errors;
} SubErrData;

static void se_sub_error(GMarkupParseContext *c, GError *error,
			 gpointer user_data)
{
	SubErrData *d = user_data;
	(void)c; (void)error;
	d->sub_errors++;
}

static void sub_bad_start(GMarkupParseContext *c, const gchar *name,
			  const gchar **names, const gchar **values,
			  gpointer user_data, GError **error)
{
	(void)c; (void)names; (void)values; (void)user_data;
	if (strcmp(name, "bad") == 0)
		g_set_error(error, G_MARKUP_ERROR, G_MARKUP_ERROR_UNKNOWN_ELEMENT,
			    "sub bad element");
}

static const GMarkupParser sub_bad_parser = {
	sub_bad_start, NULL, NULL, NULL, se_sub_error
};

static void se_parent_start(GMarkupParseContext *c, const gchar *name,
			    const gchar **names, const gchar **values,
			    gpointer user_data, GError **error)
{
	SubErrData *d = user_data;
	(void)names; (void)values; (void)error;
	g_string_append_printf(d->log, "PS:%s;", name);
	if (strcmp(name, "sub") == 0)
		g_markup_parse_context_push(c, &sub_bad_parser, d);
}

static void se_parent_error(GMarkupParseContext *c, GError *error,
			    gpointer user_data)
{
	SubErrData *d = user_data;
	(void)c; (void)error;
	d->parent_errors++;
}

static const GMarkupParser se_parent_parser = {
	se_parent_start, NULL, NULL, NULL, se_parent_error
};

static void test_subparser_errors(void)
{
	GString *log = g_string_new(NULL);
	SubErrData d = { log, 0, 0 };
	GError *error = NULL;

	GMarkupParseContext *c = g_markup_parse_context_new(&se_parent_parser, 0,
							     &d, NULL);
	assert(!g_markup_parse_context_parse(c, "<root><sub><bad/></sub></root>",
					     -1, &error));
	assert(error != NULL);
	assert(error->domain == G_MARKUP_ERROR &&
	       error->code == G_MARKUP_ERROR_UNKNOWN_ELEMENT);
	assert(d.sub_errors == 1);
	assert(d.parent_errors == 1);
	assert_str(log->str, "PS:root;PS:sub;");
	g_error_free(error);
	g_markup_parse_context_free(c);
	g_string_free(log, TRUE);

}

/* ------------------------------------------------------------------ */
/* Attribute collection                                                */
/* ------------------------------------------------------------------ */

static void test_collect_attributes(void)
{
	GError *error = NULL;

	const gchar *names[] = { "s", "d", "b", "t", NULL };
	const gchar *values[] = { "str", "dup", "Yes", "no", NULL };

	const gchar *str_val = NULL;
	gchar *dup_val = NULL;
	gboolean bool_val = FALSE;
	gboolean tri_val = FALSE;
	assert(g_markup_collect_attributes("elem", names, values, &error,
					   G_MARKUP_COLLECT_STRING, "s", &str_val,
					   G_MARKUP_COLLECT_STRDUP, "d", &dup_val,
					   G_MARKUP_COLLECT_BOOLEAN, "b", &bool_val,
					   G_MARKUP_COLLECT_TRISTATE, "t", &tri_val,
					   G_MARKUP_COLLECT_INVALID));
	assert(error == NULL);
	assert_str(str_val, "str");
	assert_str(dup_val, "dup");
	assert(bool_val == TRUE);
	assert(tri_val == FALSE);
	g_free(dup_val);

	/* NULL output pointers are accepted for all types. */
	assert(g_markup_collect_attributes("elem", names, values, &error,
					   G_MARKUP_COLLECT_STRING, "s", NULL,
					   G_MARKUP_COLLECT_STRDUP, "d", NULL,
					   G_MARKUP_COLLECT_BOOLEAN, "b", NULL,
					   G_MARKUP_COLLECT_TRISTATE, "t", NULL,
					   G_MARKUP_COLLECT_INVALID));
	assert(error == NULL);

	/* Optional and missing attributes. */
	const gchar *opt_names[] = { "present", NULL };
	const gchar *opt_values[] = { "value", NULL };
	const gchar *opt_str = "sentinel";
	const gchar *missing_str = "sentinel";
	gchar *opt_dup = (gchar *)"sentinel";
	gboolean missing_bool = TRUE;
	gboolean missing_tri = TRUE;
	assert(g_markup_collect_attributes("elem", opt_names, opt_values, &error,
					   G_MARKUP_COLLECT_STRING |
					   G_MARKUP_COLLECT_OPTIONAL, "present",
					   &opt_str,
					   G_MARKUP_COLLECT_STRING |
					   G_MARKUP_COLLECT_OPTIONAL, "absent",
					   &missing_str,
					   G_MARKUP_COLLECT_STRDUP |
					   G_MARKUP_COLLECT_OPTIONAL, "absent",
					   &opt_dup,
					   G_MARKUP_COLLECT_BOOLEAN |
					   G_MARKUP_COLLECT_OPTIONAL, "absent",
					   &missing_bool,
					   G_MARKUP_COLLECT_TRISTATE, "absent",
					   &missing_tri,
					   G_MARKUP_COLLECT_INVALID));
	assert(error == NULL);
	assert_str(opt_str, "value");
	assert(missing_str == NULL);
	assert(opt_dup == NULL);
	assert(missing_bool == FALSE);
	assert(missing_tri == -1);

	/* Present tristate boolean. */
	const gchar *tri_names[] = { "t", NULL };
	const gchar *tri_values[] = { "yes", NULL };
	gboolean opt_tri = FALSE;
	assert(g_markup_collect_attributes("elem", tri_names, tri_values, &error,
					   G_MARKUP_COLLECT_TRISTATE, "t", &opt_tri,
					   G_MARKUP_COLLECT_INVALID));
	assert(error == NULL && opt_tri == TRUE);

	/* All accepted boolean spellings. */
	const gchar *truthy[] = { "true", "TRUE", "t", "yes", "y", "1" };
	const gchar *falsy[] = { "false", "False", "f", "no", "n", "0" };
	for (gsize i = 0; i < G_N_ELEMENTS(truthy); i++) {
		const gchar *n[] = { "v", NULL };
		const gchar *v[] = { truthy[i], NULL };
		gboolean result = FALSE;
		assert(g_markup_collect_attributes("elem", n, v, &error,
						   G_MARKUP_COLLECT_BOOLEAN, "v",
						   &result,
						   G_MARKUP_COLLECT_INVALID));
		assert(result == TRUE);
	}
	for (gsize i = 0; i < G_N_ELEMENTS(falsy); i++) {
		const gchar *n[] = { "v", NULL };
		const gchar *v[] = { falsy[i], NULL };
		gboolean result = TRUE;
		assert(g_markup_collect_attributes("elem", n, v, &error,
						   G_MARKUP_COLLECT_BOOLEAN, "v",
						   &result,
						   G_MARKUP_COLLECT_INVALID));
		assert(result == FALSE);
	}

	/* Empty attribute set with no specs succeeds. */
	const gchar *empty_names[] = { NULL };
	const gchar *empty_values[] = { NULL };
	assert(g_markup_collect_attributes("elem", empty_names, empty_values,
					   &error, G_MARKUP_COLLECT_INVALID, NULL));
	assert(error == NULL);

	/* Missing required attribute. */
	{
		const gchar *n[] = { "other", NULL };
		const gchar *v[] = { "1", NULL };
		const gchar *s = "sentinel";
		assert(!g_markup_collect_attributes("elem", n, v, &error,
						    G_MARKUP_COLLECT_STRING, "s", &s,
						    G_MARKUP_COLLECT_INVALID));
		assert(error != NULL);
		assert(error->domain == G_MARKUP_ERROR);
		assert(error->code == G_MARKUP_ERROR_MISSING_ATTRIBUTE);
		g_error_free(error);
		error = NULL;
	}

	/* Unknown attribute. */
	{
		const gchar *n[] = { "s", "extra", NULL };
		const gchar *v[] = { "1", "2", NULL };
		const gchar *s = NULL;
		assert(!g_markup_collect_attributes("elem", n, v, &error,
						    G_MARKUP_COLLECT_STRING, "s", &s,
						    G_MARKUP_COLLECT_INVALID));
		assert(error != NULL);
		assert(error->code == G_MARKUP_ERROR_UNKNOWN_ATTRIBUTE);
		assert(s == NULL);
		g_error_free(error);
		error = NULL;
	}

	/* Duplicate attribute name. */
	{
		const gchar *n[] = { "s", "s", NULL };
		const gchar *v[] = { "1", "2", NULL };
		const gchar *s = NULL;
		assert(!g_markup_collect_attributes("elem", n, v, &error,
						    G_MARKUP_COLLECT_STRING, "s", &s,
						    G_MARKUP_COLLECT_INVALID));
		assert(error != NULL);
		assert(error->code == G_MARKUP_ERROR_INVALID_CONTENT);
		g_error_free(error);
		error = NULL;
	}

	/* Invalid boolean. */
	{
		const gchar *n[] = { "b", NULL };
		const gchar *v[] = { "maybe", NULL };
		gboolean b = TRUE;
		assert(!g_markup_collect_attributes("elem", n, v, &error,
						    G_MARKUP_COLLECT_BOOLEAN, "b", &b,
						    G_MARKUP_COLLECT_INVALID));
		assert(error != NULL);
		assert(error->code == G_MARKUP_ERROR_INVALID_CONTENT);
		assert(b == FALSE);
		g_error_free(error);
		error = NULL;
	}

	/* Failure frees strdup'd values and resets outputs. */
	{
		const gchar *n[] = { "d", "x", NULL };
		const gchar *v[] = { "value", "extra", NULL };
		gchar *d = NULL;
		assert(!g_markup_collect_attributes("elem", n, v, &error,
						    G_MARKUP_COLLECT_STRDUP, "d", &d,
						    G_MARKUP_COLLECT_INVALID));
		assert(error != NULL);
		assert(error->code == G_MARKUP_ERROR_UNKNOWN_ATTRIBUTE);
		assert(d == NULL);
		g_error_free(error);
		error = NULL;
	}

	/* Failure cleanup when a required spec is missing. */
	{
		const gchar *n[] = { "d", NULL };
		const gchar *v[] = { "value", NULL };
		gchar *d = NULL;
		const gchar *s = NULL;
		assert(!g_markup_collect_attributes("elem", n, v, &error,
						    G_MARKUP_COLLECT_STRDUP, "d", &d,
						    G_MARKUP_COLLECT_STRING, "s", &s,
						    G_MARKUP_COLLECT_INVALID));
		assert(error != NULL);
		assert(error->code == G_MARKUP_ERROR_MISSING_ATTRIBUTE);
		assert(d == NULL && s == NULL);
		g_error_free(error);
		error = NULL;
	}

	/* NULL error pointer must not crash. */
	{
		const gchar *n[] = { "x", NULL };
		const gchar *v[] = { "1", NULL };
		assert(!g_markup_collect_attributes("elem", n, v, NULL,
						    G_MARKUP_COLLECT_INVALID, NULL));
	}
}

typedef struct {
	gchar *name;
	gchar *path;
	gboolean hidden;
	gboolean enabled;
	gint errors;
} CollectParserData;

static void collect_start(GMarkupParseContext *context,
			  const gchar *element_name,
			  const gchar **attribute_names,
			  const gchar **attribute_values,
			  gpointer user_data,
			  GError **error)
{
	CollectParserData *d = user_data;
	(void)context;

	if (strcmp(element_name, "button") != 0)
		return;
	g_markup_collect_attributes(element_name,
				    attribute_names, attribute_values, error,
				    G_MARKUP_COLLECT_STRDUP, "name", &d->name,
				    G_MARKUP_COLLECT_STRDUP, "path", &d->path,
				    G_MARKUP_COLLECT_BOOLEAN |
				    G_MARKUP_COLLECT_OPTIONAL, "hidden",
				    &d->hidden,
				    G_MARKUP_COLLECT_TRISTATE, "enabled",
				    &d->enabled,
				    G_MARKUP_COLLECT_INVALID);
}

static void collect_error(GMarkupParseContext *context, GError *error,
			  gpointer user_data)
{
	CollectParserData *d = user_data;
	(void)context;
	(void)error;
	d->errors++;
}

static const GMarkupParser collect_parser = {
	collect_start, NULL, NULL, NULL, collect_error
};

static void test_collect_attributes_in_parser(void)
{
	GError *error = NULL;
	CollectParserData d = { 0 };
	GMarkupParseContext *c = g_markup_parse_context_new(&collect_parser, 0,
							     &d, NULL);
	assert(g_markup_parse_context_parse(c,
					    "<button name=\"ok\" path=\"icons/a.svg\" enabled=\"yes\"/>",
					    -1, &error));
	assert(error == NULL);
	assert(g_markup_parse_context_end_parse(c, &error));
	assert(error == NULL);
	assert_str(d.name, "ok");
	assert_str(d.path, "icons/a.svg");
	assert(d.hidden == FALSE);
	assert(d.enabled == TRUE);
	g_free(d.name);
	g_free(d.path);
	d.name = NULL;
	d.path = NULL;
	g_markup_parse_context_free(c);

	/* Missing required attribute propagated from the callback. */
	d.errors = 0;
	error = NULL;
	c = g_markup_parse_context_new(&collect_parser, 0, &d, NULL);
	assert(!g_markup_parse_context_parse(c, "<button name=\"ok\"/>", -1,
					     &error));
	assert(error != NULL);
	assert(error->domain == G_MARKUP_ERROR);
	assert(error->code == G_MARKUP_ERROR_MISSING_ATTRIBUTE);
	assert(d.errors == 1);
	assert(d.name == NULL && d.path == NULL);
	g_error_free(error);
	g_markup_parse_context_free(c);

	/* Unknown attribute propagated from the callback. */
	d.errors = 0;
	error = NULL;
	c = g_markup_parse_context_new(&collect_parser, 0, &d, NULL);
	assert(!g_markup_parse_context_parse(c,
					     "<button name=\"ok\" path=\"p\" enabled=\"no\" extra=\"1\"/>",
					     -1, &error));
	assert(error != NULL && error->code == G_MARKUP_ERROR_UNKNOWN_ATTRIBUTE);
	assert(d.errors == 1);
	assert(d.name == NULL && d.path == NULL);
	g_error_free(error);
	g_markup_parse_context_free(c);
}

/* ------------------------------------------------------------------ */
/* Malformed and boundary inputs                                       */
/* ------------------------------------------------------------------ */

static void test_malformed_and_limits(void)
{
	ParseData data;
	GError *error = NULL;

	/* Many attributes are accepted up to the parser limit. */
	GString *many = g_string_new("<a");
	for (gint i = 0; i < 64; i++)
		g_string_append_printf(many, " a%d=\"%d\"", i, i);
	g_string_append(many, "/>");
	parse_data_init(&data);
	assert(parse_doc(&data, 0, many->str, -1, &error));
	assert(error == NULL);
	assert(data.start_count == 1 && data.end_count == 1);
	parse_data_clear(&data);
	g_string_free(many, TRUE);

	/* Too many attributes report a parse error rather than overflowing. */
	GString *too_many = g_string_new("<a");
	for (gint i = 0; i < 1005; i++)
		g_string_append_printf(too_many, " a%d=\"%d\"", i, i);
	g_string_append(too_many, "/>");
	parse_data_init(&data);
	assert(!parse_doc(&data, 0, too_many->str, -1, &error));
	assert(error != NULL && error->code == G_MARKUP_ERROR_PARSE);
	g_error_free(error);
	error = NULL;
	parse_data_clear(&data);
	g_string_free(too_many, TRUE);

	/* Repeated invalid opens do not crash or hang. */
	GString *bad = g_string_new(NULL);
	for (gint i = 0; i < 5000; i++)
		g_string_append_c(bad, '<');
	parse_data_init(&data);
	assert(!parse_doc(&data, 0, bad->str, -1, &error));
	assert(error != NULL && error->code == G_MARKUP_ERROR_PARSE);
	g_error_free(error);
	error = NULL;
	parse_data_clear(&data);
	g_string_free(bad, TRUE);

	/* Unclosed deep nesting fails cleanly at end_parse. */
	GString *unclosed = g_string_new(NULL);
	for (gint i = 0; i < 512; i++)
		g_string_append(unclosed, "<n>");
	parse_data_init(&data);
	assert(!parse_doc(&data, 0, unclosed->str, -1, &error));
	assert(error != NULL && error->code == G_MARKUP_ERROR_PARSE);
	g_error_free(error);
	error = NULL;
	parse_data_clear(&data);
	g_string_free(unclosed, TRUE);

	/* Invalid UTF-8 split across chunks is still detected. */
	parse_data_init(&data);
	GMarkupParseContext *c = g_markup_parse_context_new(&rec_parser, 0,
							     &data, NULL);
	assert(g_markup_parse_context_parse(c, "<a>\xc3", -1, &error));
	assert(error == NULL);
	assert(!g_markup_parse_context_parse(c, "\x28</a>", -1, &error));
	assert(error != NULL && error->code == G_MARKUP_ERROR_BAD_UTF8);
	g_error_free(error);
	error = NULL;
	g_markup_parse_context_free(c);
	parse_data_clear(&data);
}

int main(void)
{
	test_escape_text();
	test_printf_escaped();
	test_parser_basic();
	test_cdata();
	test_flags_ignore_qualified();
	test_element_stack();
	test_stack_callbacks_and_depth();
	test_positions();
	test_positions_callbacks();
	test_positions_multiline();
	test_chunked_parsing();
	test_errors();
	test_callback_errors_and_prefix_flag();
	test_lifecycle();
	test_subparsers();
	test_subparser_errors();
	test_collect_attributes();
	test_collect_attributes_in_parser();
	test_malformed_and_limits();
	printf("test-gmarkup: OK\n");
	return 0;
}
