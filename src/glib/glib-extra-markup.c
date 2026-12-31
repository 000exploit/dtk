/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GMarkup — compact GLib 2.90-compatible XML-like markup parser,
 * escaping helpers and attribute collection utilities.
 */
#include <glib.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>

G_DEFINE_QUARK(g-markup-error-quark, g_markup_error)

typedef enum {
	STATE_INITIAL,
	STATE_AFTER_BOM1,
	STATE_AFTER_BOM2,
	STATE_START,
	STATE_AFTER_OPEN_ANGLE,
	STATE_AFTER_CLOSE_ANGLE,
	STATE_AFTER_ELISION_SLASH,
	STATE_INSIDE_OPEN_TAG_NAME,
	STATE_INSIDE_ATTRIBUTE_NAME,
	STATE_AFTER_ATTRIBUTE_NAME,
	STATE_BETWEEN_ATTRIBUTES,
	STATE_AFTER_ATTRIBUTE_EQUALS_SIGN,
	STATE_INSIDE_ATTRIBUTE_VALUE_SQ,
	STATE_INSIDE_ATTRIBUTE_VALUE_DQ,
	STATE_INSIDE_TEXT,
	STATE_AFTER_CLOSE_TAG_SLASH,
	STATE_INSIDE_CLOSE_TAG_NAME,
	STATE_AFTER_CLOSE_TAG_NAME,
	STATE_INSIDE_PASSTHROUGH,
	STATE_ERROR
} GMarkupParseState;

typedef struct {
	const gchar *prev_element;
	const GMarkupParser *prev_parser;
	gpointer prev_user_data;
} GMarkupRecursionTracker;

typedef struct {
	gsize lines;
	gsize chars;
	gsize offset;
} MarkupLocation;

struct _GMarkupParseContext {
	const GMarkupParser *parser;
	gint ref_count;
	GMarkupParseFlags flags;

	MarkupLocation pos;
	MarkupLocation tag_start;
	MarkupLocation attr_start;

	GMarkupParseState state;

	gpointer user_data;
	GDestroyNotify dnotify;

	GString *partial_chunk;
	GSList *tag_stack;
	GSList *tag_stack_gstr;

	GString **attr_names;
	GString **attr_values;
	MarkupLocation *attr_pos;
	MarkupLocation *attr_end;
	gint cur_attr;
	gint alloc_attrs;

	const gchar *current_text;
	const gchar *current_text_end;

	const gchar *start;
	const gchar *iter;

	guint document_empty : 1;
	guint parsing : 1;
	guint awaiting_pop : 1;
	gint balance;

	/* DOCTYPE-aware passthrough tracking */
	gchar pt_prefix[10];
	gsize pt_prefix_len;
	guint pt_doctype : 1;
	gchar pt_quote;
	gint pt_brackets;

	GSList *subparser_stack;
	const gchar *subparser_element;
	gpointer held_user_data;
};

static const GMarkupParser markup_ignore_parser = {
	NULL, NULL, NULL, NULL, NULL
};

/* ------------------------------------------------------------------ */
/* UTF-8 and character helpers                                         */
/* ------------------------------------------------------------------ */

static gsize markup_unichar_to_utf8(gunichar c, gchar *buf)
{
	if (c < 0x80) {
		buf[0] = (gchar)c;
		buf[1] = '\0';
		return 1;
	}
	if (c < 0x800) {
		buf[0] = (gchar)(0xc0 | (c >> 6));
		buf[1] = (gchar)(0x80 | (c & 0x3f));
		buf[2] = '\0';
		return 2;
	}
	if (c < 0x10000) {
		buf[0] = (gchar)(0xe0 | (c >> 12));
		buf[1] = (gchar)(0x80 | ((c >> 6) & 0x3f));
		buf[2] = (gchar)(0x80 | (c & 0x3f));
		buf[3] = '\0';
		return 3;
	}
	buf[0] = (gchar)(0xf0 | (c >> 18));
	buf[1] = (gchar)(0x80 | ((c >> 12) & 0x3f));
	buf[2] = (gchar)(0x80 | ((c >> 6) & 0x3f));
	buf[3] = (gchar)(0x80 | (c & 0x3f));
	buf[4] = '\0';
	return 4;
}

/* Decodes one valid UTF-8 character from at most len bytes.
 * Returns the byte width, or 0 on invalid or incomplete input. */
static gsize markup_utf8_decode(const gchar *s, gsize len, gunichar *out)
{
	const guchar *p = (const guchar *)s;
	gunichar c;
	gsize width;
	gunichar min;

	if (len == 0)
		return 0;
	if (p[0] < 0x80) {
		if (out)
			*out = p[0];
		return 1;
	}
	if ((p[0] & 0xe0) == 0xc0) {
		width = 2;
		c = p[0] & 0x1f;
		min = 0x80;
	} else if ((p[0] & 0xf0) == 0xe0) {
		width = 3;
		c = p[0] & 0x0f;
		min = 0x800;
	} else if ((p[0] & 0xf8) == 0xf0) {
		width = 4;
		c = p[0] & 0x07;
		min = 0x10000;
	} else {
		return 0;
	}
	if (len < width)
		return 0;
	for (gsize i = 1; i < width; i++) {
		if ((p[i] & 0xc0) != 0x80)
			return 0;
		c = (c << 6) | (p[i] & 0x3f);
	}
	if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
		return 0;
	if (out)
		*out = c;
	return width;
}

static gboolean markup_utf8_validate_len(const gchar *p, gsize len)
{
	gsize i = 0;
	while (i < len) {
		gsize w = markup_utf8_decode(p + i, len - i, NULL);
		if (w == 0)
			return FALSE;
		i += w;
	}
	return TRUE;
}

static gboolean markup_unichar_isalpha(gunichar c)
{
	if (g_ascii_isalpha((gchar)c))
		return TRUE;
	if (c < 0x80)
		return FALSE;
	/* Coarse Unicode letter ranges sufficient for markup names. */
	return (c >= 0x00c0 && c <= 0x02af) ||
	       (c >= 0x0370 && c <= 0x052f) ||
	       (c >= 0x0530 && c <= 0x058f) ||
	       (c >= 0x05d0 && c <= 0x06ff) ||
	       (c >= 0x0900 && c <= 0x0e7f) ||
	       (c >= 0x1e00 && c <= 0x1fff) ||
	       (c >= 0x2c00 && c <= 0x2dff) ||
	       (c >= 0x3040 && c <= 0x30ff) ||
	       (c >= 0x3400 && c <= 0x9fff) ||
	       (c >= 0xac00 && c <= 0xd7a3) ||
	       (c >= 0xf900 && c <= 0xfaff);
}

static gchar *markup_utf8_str(const gchar *utf8, gsize max_len, gchar *buf)
{
	gunichar c = 0;
	gsize w = markup_utf8_decode(utf8, max_len, &c);
	if (w > 0) {
		markup_unichar_to_utf8(c, buf);
		return buf;
	}
	guchar ch = max_len > 0 ? (guchar)*utf8 : 0;
	g_snprintf(buf, 8, "\\x%02x", (guint)ch);
	return buf;
}

static gboolean markup_xml_isspace(gchar c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

#define MARKUP_IS_COMMON_NAME_END_CHAR(c) \
	((c) == '=' || (c) == '/' || (c) == '>' || (c) == ' ')

/* ------------------------------------------------------------------ */
/* Error handling                                                      */
/* ------------------------------------------------------------------ */

static void markup_pop_subparser_stack(GMarkupParseContext *context);

static void markup_mark_error(GMarkupParseContext *context, GError *error)
{
	context->state = STATE_ERROR;

	if (context->parser->error)
		context->parser->error(context, error, context->user_data);

	while (context->subparser_stack) {
		markup_pop_subparser_stack(context);
		context->awaiting_pop = FALSE;
		if (context->parser->error)
			context->parser->error(context, error, context->user_data);
	}
}

static void markup_set_error_literal(GMarkupParseContext *context,
				     GError **error,
				     GMarkupError code,
				     const gchar *message)
{
	GError *tmp_error = g_error_new_literal(G_MARKUP_ERROR, code, message);

	g_prefix_error(&tmp_error,
		       "Error on line %zu char %zu: ",
		       (size_t)context->pos.lines,
		       (size_t)context->pos.chars);

	markup_mark_error(context, tmp_error);
	g_propagate_error(error, tmp_error);
}

static void markup_set_error(GMarkupParseContext *context,
			     GError **error,
			     GMarkupError code,
			     const gchar *format, ...) G_GNUC_PRINTF(4, 5);

static void markup_set_error(GMarkupParseContext *context,
			     GError **error,
			     GMarkupError code,
			     const gchar *format, ...)
{
	va_list args;
	va_start(args, format);
	gchar *s = g_strdup_vprintf(format, args);
	va_end(args);

	gchar *valid = g_utf8_make_valid(s, -1);
	markup_set_error_literal(context, error, code, valid);
	g_free(valid);
	g_free(s);
}

static void markup_propagate_error(GMarkupParseContext *context,
				   GError **dest,
				   GError *src)
{
	if (context->flags & G_MARKUP_PREFIX_ERROR_POSITION)
		g_prefix_error(&src,
			       "Error on line %zu char %zu: ",
			       (size_t)context->pos.lines,
			       (size_t)context->pos.chars);

	markup_mark_error(context, src);
	g_propagate_error(dest, src);
}

static void markup_set_unescape_error(GMarkupParseContext *context,
				      GError **error,
				      const gchar *remaining_text,
				      GMarkupError code,
				      const gchar *format, ...) G_GNUC_PRINTF(5, 6);

static void markup_set_unescape_error(GMarkupParseContext *context,
				      GError **error,
				      const gchar *remaining_text,
				      GMarkupError code,
				      const gchar *format, ...)
{
	gint remaining_newlines = 0;
	for (const gchar *p = remaining_text; *p != '\0'; p++) {
		if (*p == '\n')
			remaining_newlines++;
	}

	va_list args;
	va_start(args, format);
	gchar *s = g_strdup_vprintf(format, args);
	va_end(args);

	gsize line = context->pos.lines;
	if (remaining_newlines > 0 && line > (gsize)remaining_newlines)
		line -= (gsize)remaining_newlines;
	else if (remaining_newlines > 0)
		line = 1;

	gchar *msg = g_strdup_printf("Error on line %zu: %s", (size_t)line, s);
	g_free(s);

	GError *tmp_error = g_error_new_literal(G_MARKUP_ERROR, code, msg);
	g_free(msg);

	markup_mark_error(context, tmp_error);
	g_propagate_error(error, tmp_error);
}

/* ------------------------------------------------------------------ */
/* Validation                                                          */
/* ------------------------------------------------------------------ */

static gboolean markup_slow_name_validate(GMarkupParseContext *context,
					  const gchar *name,
					  GError **error)
{
	const gchar *p = name;

	if (!markup_utf8_validate_len(name, strlen(name))) {
		markup_set_error(context, error, G_MARKUP_ERROR_BAD_UTF8,
				 "Invalid UTF-8 encoded text in name — not valid “%s”",
				 name);
		return FALSE;
	}

	if (!(g_ascii_isalpha(*p) ||
	      (!MARKUP_IS_COMMON_NAME_END_CHAR(*p) &&
	       (*p == '_' || *p == ':' ||
		markup_unichar_isalpha(g_utf8_get_char(p)))))) {
		markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
				 "“%s” is not a valid name", name);
		return FALSE;
	}

	for (p = g_utf8_next_char(name); *p != '\0'; p = g_utf8_next_char(p)) {
		if (!(g_ascii_isalnum(*p) ||
		      (!MARKUP_IS_COMMON_NAME_END_CHAR(*p) &&
		       (*p == '.' || *p == '-' || *p == '_' || *p == ':' ||
			markup_unichar_isalpha(g_utf8_get_char(p)))))) {
			markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
					 "“%s” is not a valid name: “%c”",
					 name, *p);
			return FALSE;
		}
	}
	return TRUE;
}

static gboolean markup_name_validate(GMarkupParseContext *context,
				     const gchar *name,
				     GError **error)
{
	const gchar *p = name;

	if (MARKUP_IS_COMMON_NAME_END_CHAR(*p) ||
	    !(g_ascii_isalpha(*p) || *p == '_' || *p == ':'))
		return markup_slow_name_validate(context, name, error);

	for (p++; *p != '\0'; p++) {
		if (!(g_ascii_isalnum(*p) ||
		      (!MARKUP_IS_COMMON_NAME_END_CHAR(*p) &&
		       (*p == '.' || *p == '-' || *p == '_' || *p == ':'))))
			return markup_slow_name_validate(context, name, error);
		if ((guchar)*p & 0x80)
			return markup_slow_name_validate(context, name, error);
	}
	return TRUE;
}

static gboolean markup_text_validate(GMarkupParseContext *context,
				     const gchar *p,
				     gsize len,
				     GError **error)
{
	if (!markup_utf8_validate_len(p, len)) {
		markup_set_error(context, error, G_MARKUP_ERROR_BAD_UTF8,
				 "Invalid UTF-8 encoded text in name — not valid “%s”",
				 p);
		return FALSE;
	}
	return TRUE;
}

static gboolean markup_unescape_gstring_inplace(GMarkupParseContext *context,
						GString *string,
						gboolean *is_ascii,
						GError **error)
{
	gboolean normalize_attribute;
	guchar mask = 0;

	*is_ascii = FALSE;

	normalize_attribute =
		context->state == STATE_INSIDE_ATTRIBUTE_VALUE_SQ ||
		context->state == STATE_INSIDE_ATTRIBUTE_VALUE_DQ;

	const gchar *from = string->str;
	gchar *to = string->str;

	for (; *from != '\0'; from++, to++) {
		guchar orig = (guchar)*from;
		gchar c = (gchar)orig;

		mask |= orig;
		if (normalize_attribute && (c == '\t' || c == '\n'))
			c = ' ';
		if (c == '\r') {
			c = normalize_attribute ? ' ' : '\n';
			if (from[1] == '\n')
				from++;
		}
		*to = c;

		if (*from == '&') {
			from++;
			if (*from == '#') {
				gint base = 10;
				gulong l;
				gchar *end = NULL;

				from++;
				if (*from == 'x') {
					base = 16;
					from++;
				}

				errno = 0;
				l = strtoul(from, &end, base);
				if (end == from || errno != 0) {
					markup_set_unescape_error(context, error,
								  from,
								  G_MARKUP_ERROR_PARSE,
								  "Failed to parse “%-.*s”, which should have been a digit inside a character reference (&#234; for example) — perhaps the digit is too large",
								  (int)(end - from), from);
					return FALSE;
				} else if (*end != ';') {
					markup_set_unescape_error(context, error,
								  from,
								  G_MARKUP_ERROR_PARSE,
								  "Character reference did not end with a semicolon; most likely you used an ampersand character without intending to start an entity — escape ampersand as &amp;");
					return FALSE;
				} else if ((0 < l && l <= 0xD7FF) ||
					   (0xE000 <= l && l <= 0xFFFD) ||
					   (0x10000 <= l && l <= 0x10FFFF)) {
					gchar buf[8];
					markup_unichar_to_utf8((gunichar)l, buf);
					strcpy(to, buf);
					to += strlen(buf) - 1;
					from = end;
					if (l >= 0x80)
						mask |= 0x80;
				} else {
					markup_set_unescape_error(context, error,
								  from,
								  G_MARKUP_ERROR_PARSE,
								  "Character reference “%-.*s” does not encode a permitted character",
								  (int)(end - from), from);
					return FALSE;
				}
			} else if (strncmp(from, "lt;", 3) == 0) {
				*to = '<';
				from += 2;
			} else if (strncmp(from, "gt;", 3) == 0) {
				*to = '>';
				from += 2;
			} else if (strncmp(from, "amp;", 4) == 0) {
				*to = '&';
				from += 3;
			} else if (strncmp(from, "quot;", 5) == 0) {
				*to = '"';
				from += 4;
			} else if (strncmp(from, "apos;", 5) == 0) {
				*to = '\'';
				from += 4;
			} else {
				if (*from == ';') {
					markup_set_unescape_error(context, error,
								  from,
								  G_MARKUP_ERROR_PARSE,
								  "Empty entity “&;” seen; valid entities are: &amp; &quot; &lt; &gt; &apos;");
				} else {
					const gchar *end = strchr(from, ';');
					if (end) {
						markup_set_unescape_error(context, error,
									  from,
									  G_MARKUP_ERROR_PARSE,
									  "Entity name “%-.*s” is not known",
									  (int)(end - from), from);
					} else {
						markup_set_unescape_error(context, error,
									  from,
									  G_MARKUP_ERROR_PARSE,
									  "Entity did not end with a semicolon; most likely you used an ampersand character without intending to start an entity — escape ampersand as &amp;");
					}
				}
				return FALSE;
			}
		}
	}

	if ((gsize)(to - string->str) != string->len)
		g_string_truncate(string, (gsize)(to - string->str));

	*is_ascii = !(mask & 0x80);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Parse context internals                                             */
/* ------------------------------------------------------------------ */

static inline gboolean markup_advance_char(GMarkupParseContext *context)
{
	context->iter++;
	context->pos.chars++;
	context->pos.offset++;

	if (G_UNLIKELY(context->iter == context->current_text_end)) {
		return FALSE;
	} else if (G_UNLIKELY(*context->iter == '\n')) {
		context->pos.lines++;
		context->pos.chars = 1;
	}
	return TRUE;
}

static void markup_skip_spaces(GMarkupParseContext *context)
{
	do {
		if (!markup_xml_isspace(*context->iter))
			return;
	} while (markup_advance_char(context));
}

static void markup_advance_to_name_end(GMarkupParseContext *context)
{
	do {
		if (MARKUP_IS_COMMON_NAME_END_CHAR(*context->iter))
			return;
		if (markup_xml_isspace(*context->iter))
			return;
	} while (markup_advance_char(context));
}

static void markup_add_to_partial(GMarkupParseContext *context,
				  const gchar *text_start,
				  const gchar *text_end)
{
	if (context->partial_chunk == NULL) {
		gsize hint = text_end > text_start ? (gsize)(text_end - text_start) : 0;
		context->partial_chunk = g_string_sized_new(hint > 28 ? hint : 28);
	}
	if (text_end > text_start)
		g_string_append_len(context->partial_chunk, text_start,
				    (gssize)(text_end - text_start));
}

static inline void markup_truncate_partial(GMarkupParseContext *context)
{
	if (context->partial_chunk != NULL)
		g_string_truncate(context->partial_chunk, 0);
}

static inline const gchar *markup_current_element(GMarkupParseContext *context)
{
	return context->tag_stack->data;
}

static void markup_pop_subparser_stack(GMarkupParseContext *context)
{
	g_assert(context->subparser_stack != NULL);
	GMarkupRecursionTracker *tracker = context->subparser_stack->data;

	context->awaiting_pop = TRUE;
	context->held_user_data = context->user_data;
	context->user_data = tracker->prev_user_data;
	context->parser = tracker->prev_parser;
	context->subparser_element = tracker->prev_element;
	g_free(tracker);
	context->subparser_stack =
		g_slist_delete_link(context->subparser_stack, context->subparser_stack);
}

static void markup_push_partial_as_tag(GMarkupParseContext *context)
{
	GString *str = context->partial_chunk;
	context->tag_stack = g_slist_prepend(context->tag_stack, str->str);
	context->tag_stack_gstr = g_slist_prepend(context->tag_stack_gstr, str);
	context->partial_chunk = NULL;
}

static void markup_pop_tag(GMarkupParseContext *context)
{
	GSList *nodea = context->tag_stack;
	GSList *nodeb = context->tag_stack_gstr;

	g_assert(nodea != NULL && nodeb != NULL);
	g_string_free((GString *)nodeb->data, TRUE);
	context->tag_stack = g_slist_delete_link(context->tag_stack, nodea);
	context->tag_stack_gstr = g_slist_delete_link(context->tag_stack_gstr, nodeb);
}

static void markup_possibly_finish_subparser(GMarkupParseContext *context)
{
	if (context->tag_stack &&
	    markup_current_element(context) == context->subparser_element)
		markup_pop_subparser_stack(context);
}

static void markup_ensure_no_outstanding_subparser(GMarkupParseContext *context)
{
	if (context->awaiting_pop)
		g_critical("During the first end_element call after invoking a subparser you must pop the subparser stack and handle the freeing of the subparser user_data. This can be done by calling the end function of the subparser. Very probably, your program just leaked memory.");
	context->held_user_data = NULL;
	context->awaiting_pop = FALSE;
}

static const gchar *markup_current_attribute(GMarkupParseContext *context)
{
	g_assert(context->cur_attr >= 0);
	return context->attr_names[context->cur_attr]->str;
}

static gboolean markup_add_attribute(GMarkupParseContext *context, GString *str)
{
	if (context->cur_attr >= 1000)
		return FALSE;

	if (context->cur_attr + 2 >= context->alloc_attrs) {
		context->alloc_attrs += 5;
		context->attr_names = g_realloc_n(context->attr_names,
						 (gsize)context->alloc_attrs,
						 sizeof(GString *));
		context->attr_values = g_realloc_n(context->attr_values,
						  (gsize)context->alloc_attrs,
						  sizeof(GString *));
		context->attr_pos = g_realloc_n(context->attr_pos,
					       (gsize)context->alloc_attrs,
					       sizeof(MarkupLocation));
		context->attr_end = g_realloc_n(context->attr_end,
					       (gsize)context->alloc_attrs,
					       sizeof(MarkupLocation));
	}
	context->cur_attr++;
	context->attr_names[context->cur_attr] = str;
	context->attr_values[context->cur_attr] = NULL;
	context->attr_names[context->cur_attr + 1] = NULL;
	context->attr_values[context->cur_attr + 1] = NULL;
	context->attr_pos[context->cur_attr] = context->attr_start;
	context->attr_end[context->cur_attr] = context->pos;
	return TRUE;
}

static void markup_clear_attributes(GMarkupParseContext *context)
{
	for (; context->cur_attr >= 0; context->cur_attr--) {
		gint pos = context->cur_attr;
		if (context->attr_names[pos])
			g_string_free(context->attr_names[pos], TRUE);
		if (context->attr_values[pos])
			g_string_free(context->attr_values[pos], TRUE);
		context->attr_names[pos] = NULL;
		context->attr_values[pos] = NULL;
	}
}

static void markup_emit_start_element(GMarkupParseContext *context, GError **error)
{
	if ((context->flags & G_MARKUP_IGNORE_QUALIFIED) &&
	    strchr(markup_current_element(context), ':')) {
		g_markup_parse_context_push(context, &markup_ignore_parser, NULL);
		markup_clear_attributes(context);
		return;
	}

	gint count = context->cur_attr + 1;
	const gchar **attr_names = g_new0(const gchar *, (gsize)count + 1);
	const gchar **attr_values = g_new0(const gchar *, (gsize)count + 1);
	gint j = 0;

	for (gint i = 0; i < count; i++) {
		if ((context->flags & G_MARKUP_IGNORE_QUALIFIED) &&
		    strchr(context->attr_names[i]->str, ':'))
			continue;
		attr_names[j] = context->attr_names[i]->str;
		attr_values[j] = context->attr_values[i] ?
			context->attr_values[i]->str : "";
		context->attr_pos[j] = context->attr_pos[i];
		context->attr_end[j] = context->attr_end[i];
		j++;
	}
	attr_names[j] = NULL;
	attr_values[j] = NULL;

	const gchar *start_name = markup_current_element(context);
	if (!markup_name_validate(context, start_name, error)) {
		g_free(attr_names);
		g_free(attr_values);
		return;
	}

	GError *tmp_error = NULL;
	if (context->parser->start_element) {
		context->parser->start_element(context, start_name,
					       attr_names, attr_values,
					       context->user_data, &tmp_error);
	}

	g_free(attr_names);
	g_free(attr_values);
	markup_clear_attributes(context);

	if (tmp_error != NULL)
		markup_propagate_error(context, error, tmp_error);
}

static void markup_emit_end_element(GMarkupParseContext *context, GError **error)
{
	GError *tmp_error = NULL;

	g_assert(context->tag_stack != NULL);

	markup_possibly_finish_subparser(context);

	if ((context->flags & G_MARKUP_IGNORE_QUALIFIED) &&
	    strchr(markup_current_element(context), ':')) {
		g_markup_parse_context_pop(context);
		markup_pop_tag(context);
		return;
	}

	if (context->parser->end_element) {
		context->parser->end_element(context,
					     markup_current_element(context),
					     context->user_data, &tmp_error);
	}

	markup_ensure_no_outstanding_subparser(context);

	if (tmp_error) {
		markup_mark_error(context, tmp_error);
		g_propagate_error(error, tmp_error);
	}

	markup_pop_tag(context);
}

/* DOCTYPE-aware tracking for passthrough sections. The '<' that opened the
 * passthrough has already been consumed; the next visited character is '?'
 * or '!'. */
static void markup_passthrough_begin(GMarkupParseContext *context)
{
	context->pt_prefix[0] = '<';
	context->pt_prefix_len = 1;
	context->pt_doctype = FALSE;
	context->pt_quote = 0;
	context->pt_brackets = 0;
}

static void markup_passthrough_track_char(GMarkupParseContext *context, gchar c)
{
	if (!context->pt_doctype) {
		if (context->pt_prefix_len < 9) {
			context->pt_prefix[context->pt_prefix_len++] = c;
			if (context->pt_prefix_len == 9 &&
			    memcmp(context->pt_prefix, "<!DOCTYPE", 9) == 0)
				context->pt_doctype = TRUE;
		}
		return;
	}

	if (context->pt_quote) {
		if (c == context->pt_quote)
			context->pt_quote = 0;
	} else if (c == '"' || c == '\'') {
		context->pt_quote = c;
	} else if (c == '[') {
		context->pt_brackets++;
	} else if (c == ']') {
		if (context->pt_brackets > 0)
			context->pt_brackets--;
	}
}

/* ------------------------------------------------------------------ */
/* Public parse context API                                            */
/* ------------------------------------------------------------------ */

GMarkupParseContext *g_markup_parse_context_new(const GMarkupParser *parser,
						GMarkupParseFlags flags,
						gpointer user_data,
						GDestroyNotify user_data_dnotify)
{
	g_return_val_if_fail(parser != NULL, NULL);

	GMarkupParseContext *context = g_new0(GMarkupParseContext, 1);
	context->ref_count = 1;
	context->parser = parser;
	context->flags = flags;
	context->user_data = user_data;
	context->dnotify = user_data_dnotify;

	context->pos.lines = 1;
	context->pos.chars = 1;
	context->pos.offset = 0;
	context->tag_start = context->pos;
	context->attr_start = context->pos;

	context->state = STATE_INITIAL;
	context->cur_attr = -1;
	context->document_empty = TRUE;
	return context;
}

GMarkupParseContext *g_markup_parse_context_ref(GMarkupParseContext *context)
{
	g_return_val_if_fail(context != NULL, NULL);
	g_return_val_if_fail(context->ref_count > 0, NULL);
	g_atomic_int_inc(&context->ref_count);
	return context;
}

void g_markup_parse_context_unref(GMarkupParseContext *context)
{
	g_return_if_fail(context != NULL);
	g_return_if_fail(context->ref_count > 0);
	if (g_atomic_int_dec_and_test(&context->ref_count))
		g_markup_parse_context_free(context);
}

static void markup_free_gstring(gpointer data)
{
	g_string_free((GString *)data, TRUE);
}

void g_markup_parse_context_free(GMarkupParseContext *context)
{
	g_return_if_fail(context != NULL);
	g_return_if_fail(!context->parsing);
	g_return_if_fail(!context->subparser_stack);
	g_return_if_fail(!context->awaiting_pop);

	if (context->dnotify)
		context->dnotify(context->user_data);

	markup_clear_attributes(context);
	g_free(context->attr_names);
	g_free(context->attr_values);
	g_free(context->attr_pos);
	g_free(context->attr_end);

	g_slist_free_full(context->tag_stack_gstr, markup_free_gstring);
	g_slist_free(context->tag_stack);

	if (context->partial_chunk)
		g_string_free(context->partial_chunk, TRUE);

	g_free(context);
}

gboolean g_markup_parse_context_parse(GMarkupParseContext *context,
				      const gchar *text,
				      gssize text_len,
				      GError **error)
{
	g_return_val_if_fail(context != NULL, FALSE);
	g_return_val_if_fail(text != NULL, FALSE);
	g_return_val_if_fail(context->state != STATE_ERROR, FALSE);
	g_return_val_if_fail(!context->parsing, FALSE);

	if (text_len < 0)
		text_len = (gssize)strlen(text);
	if (text_len == 0)
		return TRUE;

	context->parsing = TRUE;
	context->current_text = text;
	context->current_text_end = text + text_len;
	context->iter = context->current_text;
	context->start = context->iter;

	while (context->iter != context->current_text_end) {
		switch (context->state) {
		case STATE_INITIAL:
			if ((guchar)*context->iter == 0xef) {
				markup_advance_char(context);
				context->state = STATE_AFTER_BOM1;
			} else {
				context->state = STATE_START;
			}
			break;

		case STATE_AFTER_BOM1:
			if ((guchar)*context->iter == 0xbb) {
				markup_advance_char(context);
				context->state = STATE_AFTER_BOM2;
			} else {
				markup_set_error_literal(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Invalid byte order mark");
			}
			break;

		case STATE_AFTER_BOM2:
			if ((guchar)*context->iter == 0xbf) {
				markup_advance_char(context);
				context->state = STATE_START;
			} else {
				markup_set_error_literal(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Invalid byte order mark");
			}
			break;

		case STATE_START:
			markup_skip_spaces(context);
			if (context->iter != context->current_text_end) {
				if (*context->iter == '<') {
					markup_advance_char(context);
					context->state = STATE_AFTER_OPEN_ANGLE;
					context->start = context->iter;
					context->document_empty = FALSE;
				} else {
					markup_set_error_literal(context, error,
								 G_MARKUP_ERROR_PARSE,
								 "Document must begin with an element (e.g. <book>)");
				}
			}
			break;

		case STATE_AFTER_OPEN_ANGLE:
			context->tag_start.lines = context->pos.lines;
			context->tag_start.chars = context->pos.chars - 1;
			context->tag_start.offset = context->pos.offset - 1;

			if (*context->iter == '?' || *context->iter == '!') {
				const gchar *openangle = "<";
				markup_add_to_partial(context, openangle, openangle + 1);
				markup_passthrough_begin(context);
				context->start = context->iter;
				context->balance = 1;
				context->state = STATE_INSIDE_PASSTHROUGH;
			} else if (*context->iter == '/') {
				markup_advance_char(context);
				context->state = STATE_AFTER_CLOSE_TAG_SLASH;
			} else if (!MARKUP_IS_COMMON_NAME_END_CHAR(*context->iter)) {
				context->state = STATE_INSIDE_OPEN_TAG_NAME;
				context->start = context->iter;
			} else {
				gchar buf[8];
				markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
						 "“%s” is not a valid character following a “<” character; it may not begin an element name",
						 markup_utf8_str(context->iter,
								 (gsize)(context->current_text_end - context->iter),
								 buf));
			}
			break;

		case STATE_AFTER_CLOSE_ANGLE:
			if (context->tag_stack == NULL) {
				context->start = NULL;
				context->state = STATE_START;
			} else {
				context->start = context->iter;
				context->state = STATE_INSIDE_TEXT;
			}
			break;

		case STATE_AFTER_ELISION_SLASH:
			if (*context->iter == '>') {
				markup_advance_char(context);
				context->state = STATE_AFTER_CLOSE_ANGLE;
				markup_emit_end_element(context, error);
			} else {
				gchar buf[8];
				markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
						 "Odd character “%s”, expected a “>” character to end the empty-element tag “%s”",
						 markup_utf8_str(context->iter,
								 (gsize)(context->current_text_end - context->iter),
								 buf),
						 markup_current_element(context));
			}
			break;

		case STATE_INSIDE_OPEN_TAG_NAME:
			markup_advance_to_name_end(context);
			if (context->iter == context->current_text_end) {
				markup_add_to_partial(context, context->start, context->iter);
			} else {
				markup_add_to_partial(context, context->start, context->iter);
				markup_push_partial_as_tag(context);
				context->state = STATE_BETWEEN_ATTRIBUTES;
				context->start = NULL;
			}
			break;

		case STATE_INSIDE_ATTRIBUTE_NAME:
			if (!context->partial_chunk || context->partial_chunk->len == 0)
				context->attr_start = context->pos;
			markup_advance_to_name_end(context);
			markup_add_to_partial(context, context->start, context->iter);
			if (context->iter != context->current_text_end)
				context->state = STATE_AFTER_ATTRIBUTE_NAME;
			break;

		case STATE_AFTER_ATTRIBUTE_NAME:
			markup_skip_spaces(context);
			if (context->iter != context->current_text_end) {
				if (!markup_name_validate(context,
							  context->partial_chunk->str,
							  error))
					break;
				if (!markup_add_attribute(context, context->partial_chunk)) {
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Too many attributes in element “%s”",
							 markup_current_element(context));
					break;
				}
				context->partial_chunk = NULL;
				context->start = NULL;

				if (*context->iter == '=') {
					markup_advance_char(context);
					context->state = STATE_AFTER_ATTRIBUTE_EQUALS_SIGN;
				} else {
					gchar buf[8];
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Odd character “%s”, expected a “=” after attribute name “%s” of element “%s”",
							 markup_utf8_str(context->iter,
									 (gsize)(context->current_text_end - context->iter),
									 buf),
							 markup_current_attribute(context),
							 markup_current_element(context));
				}
			}
			break;

		case STATE_BETWEEN_ATTRIBUTES:
			markup_skip_spaces(context);
			if (context->iter != context->current_text_end) {
				if (*context->iter == '/') {
					markup_advance_char(context);
					context->state = STATE_AFTER_ELISION_SLASH;
				} else if (*context->iter == '>') {
					markup_advance_char(context);
					context->state = STATE_AFTER_CLOSE_ANGLE;
				} else if (!MARKUP_IS_COMMON_NAME_END_CHAR(*context->iter)) {
					context->state = STATE_INSIDE_ATTRIBUTE_NAME;
					context->start = context->iter;
				} else {
					gchar buf[8];
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Odd character “%s”, expected a “>” or “/” character to end the start tag of element “%s”, or optionally an attribute; perhaps you used an invalid character in an attribute name",
							 markup_utf8_str(context->iter,
									 (gsize)(context->current_text_end - context->iter),
									 buf),
							 markup_current_element(context));
				}

				if (context->state == STATE_AFTER_ELISION_SLASH ||
				    context->state == STATE_AFTER_CLOSE_ANGLE)
					markup_emit_start_element(context, error);
			}
			break;

		case STATE_AFTER_ATTRIBUTE_EQUALS_SIGN:
			markup_skip_spaces(context);
			if (context->iter != context->current_text_end) {
				if (*context->iter == '"') {
					markup_advance_char(context);
					context->state = STATE_INSIDE_ATTRIBUTE_VALUE_DQ;
					context->start = context->iter;
				} else if (*context->iter == '\'') {
					markup_advance_char(context);
					context->state = STATE_INSIDE_ATTRIBUTE_VALUE_SQ;
					context->start = context->iter;
				} else {
					gchar buf[8];
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Odd character “%s”, expected an open quote mark after the equals sign when giving value for attribute “%s” of element “%s”",
							 markup_utf8_str(context->iter,
									 (gsize)(context->current_text_end - context->iter),
									 buf),
							 markup_current_attribute(context),
							 markup_current_element(context));
				}
			}
			break;

		case STATE_INSIDE_ATTRIBUTE_VALUE_SQ:
		case STATE_INSIDE_ATTRIBUTE_VALUE_DQ: {
			gchar delim = context->state == STATE_INSIDE_ATTRIBUTE_VALUE_SQ ?
				'\'' : '"';

			do {
				if (*context->iter == delim)
					break;
			} while (markup_advance_char(context));

			if (context->iter == context->current_text_end) {
				markup_add_to_partial(context, context->start, context->iter);
			} else {
				gboolean is_ascii;
				markup_add_to_partial(context, context->start, context->iter);

				g_assert(context->cur_attr >= 0);
				if (markup_unescape_gstring_inplace(context,
								    context->partial_chunk,
								    &is_ascii, error) &&
				    (is_ascii ||
				     markup_text_validate(context,
							  context->partial_chunk->str,
							  context->partial_chunk->len,
							  error))) {
					context->attr_values[context->cur_attr] = context->partial_chunk;
					context->partial_chunk = NULL;
					markup_advance_char(context);
					context->attr_end[context->cur_attr] = context->pos;
					context->state = STATE_BETWEEN_ATTRIBUTES;
					context->start = NULL;
				}
				markup_truncate_partial(context);
			}
			break;
		}

		case STATE_INSIDE_TEXT:
			do {
				if (*context->iter == '<')
					break;
			} while (markup_advance_char(context));

			markup_add_to_partial(context, context->start, context->iter);

			if (context->iter != context->current_text_end) {
				gboolean is_ascii;

				if (markup_unescape_gstring_inplace(context,
								    context->partial_chunk,
								    &is_ascii, error) &&
				    (is_ascii ||
				     markup_text_validate(context,
							  context->partial_chunk->str,
							  context->partial_chunk->len,
							  error))) {
					GError *tmp_error = NULL;
					if (context->parser->text) {
						context->parser->text(context,
								      context->partial_chunk->str,
								      context->partial_chunk->len,
								      context->user_data,
								      &tmp_error);
					}
					if (tmp_error == NULL) {
						markup_advance_char(context);
						context->state = STATE_AFTER_OPEN_ANGLE;
						context->start = context->iter;
					} else {
						markup_propagate_error(context, error, tmp_error);
					}
				}
				markup_truncate_partial(context);
			}
			break;

		case STATE_AFTER_CLOSE_TAG_SLASH:
			if (!MARKUP_IS_COMMON_NAME_END_CHAR(*context->iter)) {
				context->state = STATE_INSIDE_CLOSE_TAG_NAME;
				context->start = context->iter;
			} else {
				gchar buf[8];
				const gchar *maybe_name =
					markup_utf8_str(context->iter,
							(gsize)(context->current_text_end - context->iter),
							buf);
				markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
						 "“%s” is not a valid character following the characters “</”; “%s” may not begin an element name",
						 maybe_name, maybe_name);
			}
			break;

		case STATE_INSIDE_CLOSE_TAG_NAME:
			markup_advance_to_name_end(context);
			markup_add_to_partial(context, context->start, context->iter);
			if (context->iter != context->current_text_end)
				context->state = STATE_AFTER_CLOSE_TAG_NAME;
			break;

		case STATE_AFTER_CLOSE_TAG_NAME:
			markup_skip_spaces(context);
			if (context->iter != context->current_text_end) {
				GString *close_name = context->partial_chunk;
				context->partial_chunk = NULL;

				if (*context->iter != '>') {
					gchar buf[8];
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "“%s” is not a valid character following the close element name “%s”; the allowed character is “>”",
							 markup_utf8_str(context->iter,
									 (gsize)(context->current_text_end - context->iter),
									 buf),
							 close_name->str);
				} else if (context->tag_stack == NULL) {
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Element “%s” was closed, no element is currently open",
							 close_name->str);
				} else if (strcmp(close_name->str,
						  markup_current_element(context)) != 0) {
					markup_set_error(context, error,
							 G_MARKUP_ERROR_PARSE,
							 "Element “%s” was closed, but the currently open element is “%s”",
							 close_name->str,
							 markup_current_element(context));
				} else {
					markup_advance_char(context);
					context->state = STATE_AFTER_CLOSE_ANGLE;
					context->start = NULL;
					markup_emit_end_element(context, error);
				}
				context->partial_chunk = close_name;
				markup_truncate_partial(context);
			}
			break;

		case STATE_INSIDE_PASSTHROUGH:
			do {
				markup_passthrough_track_char(context, *context->iter);

				if (*context->iter == '<')
					context->balance++;
				if (*context->iter == '>') {
					gboolean terminate = FALSE;

					context->balance--;
					markup_add_to_partial(context, context->start,
							      context->iter);
					context->start = context->iter;

					const gchar *str = context->partial_chunk->str;
					gsize len = context->partial_chunk->len;

					if (context->pt_doctype) {
						if (!context->pt_quote &&
						    context->pt_brackets == 0)
							terminate = TRUE;
					} else if (len >= 2 && str[1] == '?' &&
						   str[len - 1] == '?') {
						terminate = TRUE;
					} else if (len >= 4 &&
						   memcmp(str, "<!--", 4) == 0 &&
						   len >= 2 &&
						   memcmp(str + len - 2, "--", 2) == 0) {
						terminate = TRUE;
					} else if (len >= 11 &&
						   memcmp(str, "<![CDATA[", 9) == 0 &&
						   memcmp(str + len - 2, "]]", 2) == 0) {
						terminate = TRUE;
					} else if (len >= 9 &&
						   memcmp(str, "<!DOCTYPE", 9) == 0 &&
						   context->balance == 0) {
						terminate = TRUE;
					}

					if (terminate)
						break;
				}
			} while (markup_advance_char(context));

			if (context->iter == context->current_text_end) {
				markup_add_to_partial(context, context->start,
						      context->iter);
			} else {
				GError *tmp_error = NULL;

				markup_advance_char(context);
				markup_add_to_partial(context, context->start,
						      context->iter);

				gsize len = context->partial_chunk->len;
				const gchar *str = context->partial_chunk->str;

				if ((context->flags & G_MARKUP_TREAT_CDATA_AS_TEXT) &&
				    len >= 12 &&
				    memcmp(str, "<![CDATA[", 9) == 0) {
					if (context->parser->text &&
					    markup_text_validate(context,
								 str + 9,
								 len - 12,
								 error)) {
						context->parser->text(context,
								      str + 9,
								      len - 12,
								      context->user_data,
								      &tmp_error);
					}
				} else if (context->parser->passthrough &&
					   markup_text_validate(context,
								str, len, error)) {
					context->parser->passthrough(context,
								     str, len,
								     context->user_data,
								     &tmp_error);
				}

				markup_truncate_partial(context);

				if (tmp_error == NULL) {
					if (context->state != STATE_ERROR) {
						context->state = STATE_AFTER_CLOSE_ANGLE;
						context->start = context->iter;
					}
				} else {
					markup_propagate_error(context, error, tmp_error);
				}
			}
			break;

		case STATE_ERROR:
			goto finished;

		default:
			g_assert_not_reached();
			break;
		}
	}

finished:
	context->parsing = FALSE;
	return context->state != STATE_ERROR;
}

gboolean g_markup_parse_context_end_parse(GMarkupParseContext *context, GError **error)
{
	g_return_val_if_fail(context != NULL, FALSE);
	g_return_val_if_fail(!context->parsing, FALSE);
	g_return_val_if_fail(context->state != STATE_ERROR, FALSE);

	if (context->partial_chunk != NULL) {
		g_string_free(context->partial_chunk, TRUE);
		context->partial_chunk = NULL;
	}

	if (context->document_empty) {
		markup_set_error_literal(context, error, G_MARKUP_ERROR_EMPTY,
					 "Document was empty or contained only whitespace");
		return FALSE;
	}

	context->parsing = TRUE;

	switch (context->state) {
	case STATE_START:
		break;

	case STATE_AFTER_OPEN_ANGLE:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly just after an open angle bracket “<”");
		break;

	case STATE_AFTER_CLOSE_ANGLE:
		if (context->tag_stack != NULL)
			markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly with elements still open — “%s” was the last element opened",
					 markup_current_element(context));
		break;

	case STATE_AFTER_ELISION_SLASH:
		markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
				 "Document ended unexpectedly, expected to see a close angle bracket ending the tag <%s/>",
				 markup_current_element(context));
		break;

	case STATE_INSIDE_OPEN_TAG_NAME:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly inside an element name");
		break;

	case STATE_INSIDE_ATTRIBUTE_NAME:
	case STATE_AFTER_ATTRIBUTE_NAME:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly inside an attribute name");
		break;

	case STATE_BETWEEN_ATTRIBUTES:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly inside an element-opening tag.");
		break;

	case STATE_AFTER_ATTRIBUTE_EQUALS_SIGN:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly after the equals sign following an attribute name; no attribute value");
		break;

	case STATE_INSIDE_ATTRIBUTE_VALUE_SQ:
	case STATE_INSIDE_ATTRIBUTE_VALUE_DQ:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly while inside an attribute value");
		break;

	case STATE_INSIDE_TEXT:
		g_assert(context->tag_stack != NULL);
		markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
				 "Document ended unexpectedly with elements still open — “%s” was the last element opened",
				 markup_current_element(context));
		break;

	case STATE_AFTER_CLOSE_TAG_SLASH:
	case STATE_INSIDE_CLOSE_TAG_NAME:
	case STATE_AFTER_CLOSE_TAG_NAME:
		if (context->tag_stack != NULL)
			markup_set_error(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly inside the close tag for element “%s”",
					 markup_current_element(context));
		else
			markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
						 "Document ended unexpectedly inside the close tag for an unopened element");
		break;

	case STATE_INSIDE_PASSTHROUGH:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly inside a comment or processing instruction");
		break;

	case STATE_INITIAL:
	case STATE_AFTER_BOM1:
	case STATE_AFTER_BOM2:
		markup_set_error_literal(context, error, G_MARKUP_ERROR_PARSE,
					 "Document ended unexpectedly inside a byte order mark");
		break;

	case STATE_ERROR:
	default:
		g_assert_not_reached();
		break;
	}

	context->parsing = FALSE;
	return context->state != STATE_ERROR;
}

gpointer g_markup_parse_context_get_user_data(GMarkupParseContext *context)
{
	g_return_val_if_fail(context != NULL, NULL);
	return context->user_data;
}

const gchar *g_markup_parse_context_get_element(GMarkupParseContext *context)
{
	g_return_val_if_fail(context != NULL, NULL);
	if (context->tag_stack == NULL)
		return NULL;
	return markup_current_element(context);
}

const GSList *g_markup_parse_context_get_element_stack(GMarkupParseContext *context)
{
	g_return_val_if_fail(context != NULL, NULL);
	return context->tag_stack;
}

void g_markup_parse_context_get_position(GMarkupParseContext *context,
					 gint *line_number,
					 gint *char_number)
{
	g_return_if_fail(context != NULL);
	if (line_number)
		*line_number = (gint)context->pos.lines;
	if (char_number)
		*char_number = (gint)context->pos.chars;
}

gsize g_markup_parse_context_get_offset(GMarkupParseContext *context)
{
	g_return_val_if_fail(context != NULL, 0);
	return context->pos.offset;
}

void g_markup_parse_context_get_tag_start(GMarkupParseContext *context,
					  gsize *line_number,
					  gsize *char_number,
					  gsize *offset)
{
	g_return_if_fail(context != NULL);
	g_return_if_fail(line_number != NULL);
	g_return_if_fail(char_number != NULL);
	g_return_if_fail(offset != NULL);

	*line_number = context->tag_start.lines;
	*char_number = context->tag_start.chars;
	*offset = context->tag_start.offset;
}

void g_markup_parse_context_get_attribute_position(GMarkupParseContext *context,
						   unsigned int attr,
						   size_t *start_lines,
						   size_t *start_chars,
						   size_t *start_offset,
						   size_t *end_lines,
						   size_t *end_chars,
						   size_t *end_offset)
{
	g_return_if_fail(context != NULL);
	g_return_if_fail(context->cur_attr >= 0 &&
			 attr <= (unsigned int)context->cur_attr);

	if (start_lines)
		*start_lines = (size_t)context->attr_pos[attr].lines;
	if (start_chars)
		*start_chars = (size_t)context->attr_pos[attr].chars;
	if (start_offset)
		*start_offset = (size_t)context->attr_pos[attr].offset;
	if (end_lines)
		*end_lines = (size_t)context->attr_end[attr].lines;
	if (end_chars)
		*end_chars = (size_t)context->attr_end[attr].chars;
	if (end_offset)
		*end_offset = (size_t)context->attr_end[attr].offset;
}

void g_markup_parse_context_push(GMarkupParseContext *context,
				 const GMarkupParser *parser,
				 gpointer user_data)
{
	g_return_if_fail(context != NULL);
	g_return_if_fail(parser != NULL);
	g_return_if_fail(context->tag_stack != NULL);

	GMarkupRecursionTracker *tracker = g_new(GMarkupRecursionTracker, 1);
	tracker->prev_element = context->subparser_element;
	tracker->prev_parser = context->parser;
	tracker->prev_user_data = context->user_data;

	context->subparser_element = markup_current_element(context);
	context->parser = parser;
	context->user_data = user_data;
	context->subparser_stack =
		g_slist_prepend(context->subparser_stack, tracker);
}

gpointer g_markup_parse_context_pop(GMarkupParseContext *context)
{
	g_return_val_if_fail(context != NULL, NULL);

	if (!context->awaiting_pop)
		markup_possibly_finish_subparser(context);

	g_return_val_if_fail(context->awaiting_pop, NULL);
	context->awaiting_pop = FALSE;

	gpointer user_data = context->held_user_data;
	context->held_user_data = NULL;
	return user_data;
}

/* ------------------------------------------------------------------ */
/* Escaping helpers                                                    */
/* ------------------------------------------------------------------ */

static void markup_append_escaped_text(GString *str, const gchar *text, gssize length)
{
	gsize len = (gsize)length;
	gsize i = 0;

	while (i < len) {
		guchar c = (guchar)text[i];
		switch (c) {
		case '&':
			g_string_append(str, "&amp;");
			i++;
			break;
		case '<':
			g_string_append(str, "&lt;");
			i++;
			break;
		case '>':
			g_string_append(str, "&gt;");
			i++;
			break;
		case '\'':
			g_string_append(str, "&apos;");
			i++;
			break;
		case '"':
			g_string_append(str, "&quot;");
			i++;
			break;
		default:
			if ((0x1 <= c && c <= 0x8) ||
			    (0xb <= c && c <= 0xc) ||
			    (0xe <= c && c <= 0x1f) ||
			    c == 0x7f) {
				g_string_append_printf(str, "&#x%x;", (guint)c);
				i++;
			} else if (c == 0xc2) {
				gunichar u = 0;
				gsize w = markup_utf8_decode(text + i, len - i, &u);
				if (w == 2 &&
				    ((0x7f < u && u <= 0x84) ||
				     (0x86 <= u && u <= 0x9f))) {
					g_string_append_printf(str, "&#x%x;", (guint)u);
					i += 2;
				} else {
					g_string_append_len(str, text + i, 1);
					i++;
				}
			} else {
				g_string_append_len(str, text + i, 1);
				i++;
			}
			break;
		}
	}
}

gchar *g_markup_escape_text(const gchar *text, gssize length)
{
	g_return_val_if_fail(text != NULL, NULL);

	if (length < 0)
		length = (gssize)strlen(text);

	GString *str = g_string_sized_new((gsize)length);
	markup_append_escaped_text(str, text, length);
	return g_string_free(str, FALSE);
}

static const gchar *markup_find_conversion(const gchar *format, const gchar **after)
{
	const gchar *start = format;
	while (*start != '\0' && *start != '%')
		start++;
	if (*start == '\0') {
		*after = start;
		return NULL;
	}

	const gchar *cp = start + 1;
	if (*cp == '\0') {
		*after = cp;
		return NULL;
	}

	if (*cp >= '0' && *cp <= '9') {
		const gchar *np;
		for (np = cp; *np >= '0' && *np <= '9'; np++)
			;
		if (*np == '$')
			cp = np + 1;
	}

	for (;;) {
		if (*cp == '\'' || *cp == '-' || *cp == '+' || *cp == ' ' ||
		    *cp == '#' || *cp == '0')
			cp++;
		else
			break;
	}

	if (*cp == '*') {
		cp++;
		if (*cp >= '0' && *cp <= '9') {
			const gchar *np;
			for (np = cp; *np >= '0' && *np <= '9'; np++)
				;
			if (*np == '$')
				cp = np + 1;
		}
	} else {
		for (; *cp >= '0' && *cp <= '9'; cp++)
			;
	}

	if (*cp == '.') {
		cp++;
		if (*cp == '*') {
			if (*cp >= '0' && *cp <= '9') {
				const gchar *np;
				for (np = cp; *np >= '0' && *np <= '9'; np++)
					;
				if (*np == '$')
					cp = np + 1;
			}
		} else {
			for (; *cp >= '0' && *cp <= '9'; cp++)
				;
		}
	}

	while (*cp == 'h' || *cp == 'L' || *cp == 'l' || *cp == 'j' ||
	       *cp == 'z' || *cp == 'Z' || *cp == 't')
		cp++;

	cp++;
	*after = cp;
	return start;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"

gchar *g_markup_vprintf_escaped(const char *format, va_list args)
{
	GString *format1 = g_string_new(NULL);
	GString *format2 = g_string_new(NULL);
	GString *result = NULL;
	gchar *output1 = NULL;
	gchar *output2 = NULL;
	va_list args2;

	const gchar *p = format;
	for (;;) {
		const gchar *after;
		const gchar *conv = markup_find_conversion(p, &after);
		if (!conv)
			break;
		g_string_append_len(format1, conv, (gssize)(after - conv));
		g_string_append_c(format1, 'X');
		g_string_append_len(format2, conv, (gssize)(after - conv));
		g_string_append_c(format2, 'Y');
		p = after;
	}

	va_copy(args2, args);
	output1 = g_strdup_vprintf(format1->str, args);
	if (!output1) {
		va_end(args2);
		goto cleanup;
	}
	output2 = g_strdup_vprintf(format2->str, args2);
	va_end(args2);
	if (!output2)
		goto cleanup;

	result = g_string_new(NULL);
	const gchar *op1 = output1;
	const gchar *op2 = output2;
	p = format;
	for (;;) {
		const gchar *after;
		const gchar *conv = markup_find_conversion(p, &after);
		if (!conv) {
			g_string_append_len(result, p, (gssize)(after - p));
			break;
		}

		g_string_append_len(result, p, (gssize)(conv - p));
		const gchar *output_start = op1;
		while (*op1 == *op2) {
			op1++;
			op2++;
		}
		gchar *escaped = g_markup_escape_text(output_start,
						      (gssize)(op1 - output_start));
		g_string_append(result, escaped);
		g_free(escaped);

		p = after;
		op1++;
		op2++;
	}

cleanup:
	g_string_free(format1, TRUE);
	g_string_free(format2, TRUE);
	g_free(output1);
	g_free(output2);
	if (result)
		return g_string_free(result, FALSE);
	return NULL;
}

#pragma GCC diagnostic pop

gchar *g_markup_printf_escaped(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	gchar *result = g_markup_vprintf_escaped(format, args);
	va_end(args);
	return result;
}

/* ------------------------------------------------------------------ */
/* Attribute collection helper                                         */
/* ------------------------------------------------------------------ */

static gboolean markup_parse_boolean(const gchar *string, gboolean *value)
{
	static const gchar *const falses[] = { "false", "f", "no", "n", "0" };
	static const gchar *const trues[] = { "true", "t", "yes", "y", "1" };

	for (gsize i = 0; i < G_N_ELEMENTS(falses); i++) {
		if (g_ascii_strcasecmp(string, falses[i]) == 0) {
			if (value)
				*value = FALSE;
			return TRUE;
		}
	}
	for (gsize i = 0; i < G_N_ELEMENTS(trues); i++) {
		if (g_ascii_strcasecmp(string, trues[i]) == 0) {
			if (value)
				*value = TRUE;
			return TRUE;
		}
	}
	return FALSE;
}

static void markup_collect_error(GError **error, gint code, const gchar *format, ...)
		G_GNUC_PRINTF(3, 4);

static void markup_collect_error(GError **error, gint code, const gchar *format, ...)
{
	if (!error || *error)
		return;
	va_list ap;
	va_start(ap, format);
	GError *e = g_error_new_valist(G_MARKUP_ERROR, code, format, ap);
	va_end(ap);
	*error = e;
}

gboolean g_markup_collect_attributes(const gchar *element_name,
				     const gchar **attribute_names,
				     const gchar **attribute_values,
				     GError **error,
				     GMarkupCollectType first_type,
				     const gchar *first_attr,
				     ...)
{
	GMarkupCollectType type = first_type;
	const gchar *attr = first_attr;
	guint64 collected = 0;
	gint written = 0;
	va_list ap;

	va_start(ap, first_attr);
	while (type != G_MARKUP_COLLECT_INVALID) {
		gboolean mandatory = !(type & G_MARKUP_COLLECT_OPTIONAL);
		type = (GMarkupCollectType)(type & (G_MARKUP_COLLECT_OPTIONAL - 1));

		if (type == G_MARKUP_COLLECT_TRISTATE)
			mandatory = FALSE;

		gint i;
		for (i = 0; attribute_names[i]; i++) {
			if (i >= 40 || !(collected & ((guint64)1 << i))) {
				if (!strcmp(attribute_names[i], attr))
					break;
			}
		}

		if (i < 40)
			collected |= ((guint64)1 << i);

		const gchar *value = attribute_values[i];

		if (value == NULL && mandatory) {
			markup_collect_error(error,
					     G_MARKUP_ERROR_MISSING_ATTRIBUTE,
					     "element '%s' requires attribute '%s'",
					     element_name, attr);
			va_end(ap);
			goto failure;
		}

		switch (type) {
		case G_MARKUP_COLLECT_STRING: {
			const char **str_ptr = va_arg(ap, const char **);
			if (str_ptr)
				*str_ptr = value;
			break;
		}
		case G_MARKUP_COLLECT_STRDUP: {
			char **str_ptr = va_arg(ap, char **);
			if (str_ptr)
				*str_ptr = g_strdup(value);
			break;
		}
		case G_MARKUP_COLLECT_BOOLEAN:
		case G_MARKUP_COLLECT_TRISTATE:
			if (value == NULL) {
				gboolean *bool_ptr = va_arg(ap, gboolean *);
				if (bool_ptr) {
					if (type == G_MARKUP_COLLECT_TRISTATE)
						*bool_ptr = -1;
					else
						*bool_ptr = FALSE;
				}
			} else {
				gboolean *bool_ptr = va_arg(ap, gboolean *);
				if (!markup_parse_boolean(value, bool_ptr)) {
					markup_collect_error(error,
							     G_MARKUP_ERROR_INVALID_CONTENT,
							     "element '%s', attribute '%s', value '%s' cannot be parsed as a boolean value",
							     element_name, attr, value);
					va_end(ap);
					goto failure;
				}
			}
			break;
		default:
			markup_collect_error(error, G_MARKUP_ERROR_INVALID_CONTENT,
					     "element '%s', invalid collect type for attribute '%s'",
					     element_name, attr);
			va_end(ap);
			goto failure;
		}

		written++;
		type = (GMarkupCollectType)va_arg(ap, int);
		if (type != G_MARKUP_COLLECT_INVALID)
			attr = va_arg(ap, const char *);
	}
	va_end(ap);

	for (gint i = 0; attribute_names[i]; i++) {
		if (i < 40 && (collected & ((guint64)1 << i)))
			continue;

		gint j;
		for (j = 0; j < i; j++) {
			if (strcmp(attribute_names[i], attribute_names[j]) == 0)
				break;
		}
		if (i == j) {
			markup_collect_error(error,
					     G_MARKUP_ERROR_UNKNOWN_ATTRIBUTE,
					     "attribute '%s' invalid for element '%s'",
					     attribute_names[i], element_name);
		} else {
			markup_collect_error(error,
					     G_MARKUP_ERROR_INVALID_CONTENT,
					     "attribute '%s' given multiple times for element '%s'",
					     attribute_names[i], element_name);
		}
		goto failure;
	}

	return TRUE;

failure:
	type = first_type;
	va_start(ap, first_attr);
	gint remaining = written;
	while (type != G_MARKUP_COLLECT_INVALID) {
		gpointer ptr = va_arg(ap, gpointer);
		if (ptr != NULL) {
			switch (type & (G_MARKUP_COLLECT_OPTIONAL - 1)) {
			case G_MARKUP_COLLECT_STRDUP:
				if (remaining > 0)
					g_free(*(char **)ptr);
				*(char **)ptr = NULL;
				break;
			case G_MARKUP_COLLECT_STRING:
				*(const char **)ptr = NULL;
				break;
			case G_MARKUP_COLLECT_BOOLEAN:
				*(gboolean *)ptr = FALSE;
				break;
			case G_MARKUP_COLLECT_TRISTATE:
				*(gboolean *)ptr = -1;
				break;
			default:
				break;
			}
		}
		if (remaining > 0)
			remaining--;
		type = (GMarkupCollectType)va_arg(ap, int);
		if (type != G_MARKUP_COLLECT_INVALID) {
			attr = va_arg(ap, const char *);
			(void)attr;
		}
	}
	va_end(ap);
	return FALSE;
}
