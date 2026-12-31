/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "sv-xml.h"
#include <string.h>

typedef struct {
	SvXmlNode *root;
	GPtrArray *stack;
} SvXmlParser;

static void node_free(gpointer data)
{
	SvXmlNode *n = data;
	if (!n)
		return;
	g_free(n->name);
	if (n->attr_names) {
		for (guint i = 0; n->attr_names[i]; i++)
			g_free(n->attr_names[i]);
		g_free(n->attr_names);
	}
	if (n->attr_values) {
		for (guint i = 0; n->attr_values[i]; i++)
			g_free(n->attr_values[i]);
		g_free(n->attr_values);
	}
	if (n->text)
		g_string_free(n->text, TRUE);
	if (n->children)
		g_ptr_array_free(n->children, TRUE);
	g_free(n);
}

void sv_xml_node_free(SvXmlNode *node)
{
	node_free(node);
}

const char *sv_xml_attr(SvXmlNode *node, const char *name)
{
	if (!node || !name)
		return NULL;
	for (guint i = 0; node->attr_names && node->attr_names[i]; i++) {
		if (strcmp(node->attr_names[i], name) == 0)
			return node->attr_values[i];
	}
	return NULL;
}

char *sv_xml_text(SvXmlNode *node)
{
	if (!node)
		return g_strdup("");
	return g_strdup(node->text ? node->text->str : "");
}

static void on_start(GMarkupParseContext *ctx, const char *name, const char **names,
		     const char **values, gpointer data, GError **error)
{
	(void)ctx;
	(void)error;
	SvXmlParser *p = data;
	SvXmlNode *node = g_new0(SvXmlNode, 1);
	node->name = g_strdup(name);
	node->text = g_string_new(NULL);
	node->children = g_ptr_array_new_with_free_func(node_free);
	guint n = 0;
	while (names && names[n])
		n++;
	node->attr_names = g_new0(char *, n + 1);
	node->attr_values = g_new0(char *, n + 1);
	for (guint i = 0; i < n; i++) {
		node->attr_names[i] = g_strdup(names[i]);
		node->attr_values[i] = g_strdup(values && values[i] ? values[i] : "");
	}
	if (p->stack->len > 0) {
		SvXmlNode *parent = g_ptr_array_index(p->stack, p->stack->len - 1);
		g_ptr_array_add(parent->children, node);
	} else if (!p->root) {
		p->root = node;
	}
	g_ptr_array_add(p->stack, node);
}

static void on_end(GMarkupParseContext *ctx, const char *name, gpointer data, GError **error)
{
	(void)ctx;
	(void)name;
	(void)error;
	SvXmlParser *p = data;
	if (p->stack->len > 0)
		g_ptr_array_set_size(p->stack, p->stack->len - 1);
}

static void on_text(GMarkupParseContext *ctx, const char *text, gsize len, gpointer data,
		    GError **error)
{
	(void)ctx;
	(void)error;
	SvXmlParser *p = data;
	if (p->stack->len == 0)
		return;
	SvXmlNode *node = g_ptr_array_index(p->stack, p->stack->len - 1);
	if (node->text)
		g_string_append_len(node->text, text, (gssize)len);
}

SvXmlNode *sv_xml_parse_file(const char *filename, GError **error)
{
	char *contents = NULL;
	gsize len = 0;
	if (!g_file_get_contents(filename, &contents, &len, error))
		return NULL;
	GMarkupParser parser = {
		.start_element = on_start,
		.end_element = on_end,
		.text = on_text,
		.passthrough = NULL,
		.error = NULL
	};
	SvXmlParser state = { NULL, g_ptr_array_new() };
	GMarkupParseContext *ctx = g_markup_parse_context_new(
		&parser, G_MARKUP_TREAT_CDATA_AS_TEXT, &state, NULL);
	gboolean ok = g_markup_parse_context_parse(ctx, contents, (gssize)len, error);
	if (ok)
		ok = g_markup_parse_context_end_parse(ctx, error);
	g_markup_parse_context_free(ctx);
	g_ptr_array_free(state.stack, TRUE);
	g_free(contents);
	if (!ok) {
		if (state.root)
			node_free(state.root);
		return NULL;
	}
	return state.root;
}
