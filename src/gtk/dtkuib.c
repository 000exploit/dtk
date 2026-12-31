/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Compiled binary GtkBuilder representation (.dtkui).
 *
 * Contains the GMarkup-based XML DOM used by the runtime builder, the
 * build-time XML -> binary compiler, the validated binary loader/decoder and
 * the canonical binary -> XML serializer.  It only depends on GLib so the
 * host compiler tool can be built without the GTK/GDK libraries.
 */
#include "dtkuib.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

GQuark dtk_ui_error_quark(void)
{
	return g_quark_from_static_string("dtk-ui-binary-error-quark");
}

static void set_error(GError **error, const char *fmt, ...) G_GNUC_PRINTF(2, 3);
static void set_error(GError **error, const char *fmt, ...)
{
	if (!error || *error)
		return;
	va_list ap;
	va_start(ap, fmt);
	char *msg = g_strdup_vprintf(fmt, ap);
	va_end(ap);
	g_set_error(error, DTK_UI_ERROR, 1, "%s", msg);
	g_free(msg);
}

/* ------------------------------------------------------------------ */
/* Little-endian helpers                                               */
/* ------------------------------------------------------------------ */

static guint16 rd16(const guint8 *p)
{
	return (guint16)((guint16)p[0] | ((guint16)p[1] << 8));
}

static guint32 rd32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) | ((guint32)p[2] << 16) |
	       ((guint32)p[3] << 24);
}

static guint64 rd64(const guint8 *p)
{
	guint64 v = 0;
	for (int i = 7; i >= 0; i--)
		v = (v << 8) | p[i];
	return v;
}

static void wr32(guint8 *p, guint32 v)
{
	p[0] = (guint8)v;
	p[1] = (guint8)(v >> 8);
	p[2] = (guint8)(v >> 16);
	p[3] = (guint8)(v >> 24);
}

static void wr64(guint8 *p, guint64 v)
{
	for (int i = 0; i < 8; i++)
		p[i] = (guint8)(v >> (8 * i));
}

static const guint32 *crc32_table(void)
{
	static gsize init = 0;
	static guint32 table[256];
	if (g_once_init_enter(&init)) {
		for (guint i = 0; i < 256; i++) {
			guint32 c = i;
			for (int b = 0; b < 8; b++)
				c = (c >> 1) ^ (0xedb88320u & (guint32)-(gint32)(c & 1u));
			table[i] = c;
		}
		g_once_init_leave(&init, 1);
	}
	return table;
}

static guint32 crc32_bytes(const guint8 *data, gsize len)
{
	const guint32 *table = crc32_table();
	guint32 crc = 0xffffffffu;
	for (gsize i = 0; i < len; i++)
		crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
	return ~crc;
}

/* ------------------------------------------------------------------ */
/* XML DOM (GMarkup)                                                   */
/* ------------------------------------------------------------------ */

static const char *const node_tag_names[DTK_UI_NODE_TAG_COUNT] = {
	[DTK_UI_NODE_INVALID] = "",
	[DTK_UI_NODE_INTERFACE] = "interface",
	[DTK_UI_NODE_TEMPLATE] = "template",
	[DTK_UI_NODE_OBJECT] = "object",
	[DTK_UI_NODE_PROPERTY] = "property",
	[DTK_UI_NODE_CHILD] = "child",
	[DTK_UI_NODE_SIGNAL] = "signal",
	[DTK_UI_NODE_STYLE] = "style",
	[DTK_UI_NODE_CLASS] = "class",
	[DTK_UI_NODE_BINDING] = "binding",
	[DTK_UI_NODE_LAYOUT] = "layout",
	[DTK_UI_NODE_ITEMS] = "items",
	[DTK_UI_NODE_ITEM] = "item",
	[DTK_UI_NODE_MENU] = "menu",
	[DTK_UI_NODE_SECTION] = "section",
	[DTK_UI_NODE_SUBMENU] = "submenu",
	[DTK_UI_NODE_ATTRIBUTE] = "attribute",
	[DTK_UI_NODE_CONDITION] = "condition",
	[DTK_UI_NODE_SETTER] = "setter",
	[DTK_UI_NODE_ACCESSIBILITY] = "accessibility",
	[DTK_UI_NODE_RESPONSES] = "responses",
	[DTK_UI_NODE_RESPONSE] = "response",
	[DTK_UI_NODE_RELATION] = "relation",
	[DTK_UI_NODE_STATE] = "state",
	[DTK_UI_NODE_WIDGETS] = "widgets",
	[DTK_UI_NODE_WIDGET] = "widget",
	[DTK_UI_NODE_ATTRIBUTES] = "attributes",
};

const char *dtk_ui_node_tag_name(guint32 tag)
{
	if (tag >= DTK_UI_NODE_TAG_COUNT)
		return "";
	return node_tag_names[tag];
}

guint32 dtk_ui_node_tag_from_name(const char *name)
{
	if (!name)
		return DTK_UI_NODE_INVALID;
	for (guint32 i = 1; i < DTK_UI_NODE_TAG_COUNT; i++) {
		if (strcmp(node_tag_names[i], name) == 0)
			return i;
	}
	return DTK_UI_NODE_INVALID;
}

void dtk_ui_node_free(DtkUiNode *node)
{
	if (!node)
		return;
	if (node->children)
		g_ptr_array_free(node->children, TRUE);
	if (!node->borrowed_strings) {
		g_free((gpointer)node->name);
		if (node->attr_names) {
			for (guint i = 0; node->attr_names[i]; i++)
				g_free(node->attr_names[i]);
		}
		if (node->attr_values) {
			for (guint i = 0; node->attr_values[i]; i++)
				g_free(node->attr_values[i]);
		}
		g_free((gpointer)node->text);
	}
	g_free(node->attr_names);
	g_free(node->attr_values);
	g_free(node);
}

static const char *ui_node_attr(const DtkUiNode *node, const char *name)
{
	if (!node || !node->attr_names)
		return NULL;
	for (guint i = 0; node->attr_names[i]; i++) {
		if (strcmp(node->attr_names[i], name) == 0)
			return node->attr_values[i];
	}
	return NULL;
}

typedef struct {
	DtkUiNode *node;
	GString *text;
} XmlParseNode;

typedef struct {
	GPtrArray *stack; /* XmlParseNode* */
	DtkUiNode *root;
} XmlParseState;

static void xml_parse_node_free(XmlParseNode *pn)
{
	if (!pn)
		return;
	if (pn->text)
		g_string_free(pn->text, TRUE);
	g_free(pn);
}

static void xml_start_element(GMarkupParseContext *context, const char *element_name,
			      const char **attribute_names, const char **attribute_values,
			      gpointer user_data, GError **error)
{
	(void)context;
	(void)error;
	XmlParseState *state = user_data;
	DtkUiNode *node = g_new0(DtkUiNode, 1);
	node->tag = dtk_ui_node_tag_from_name(element_name);
	node->name = g_strdup(element_name);
	node->text = g_strdup("");
	node->children = g_ptr_array_new_with_free_func((GDestroyNotify)dtk_ui_node_free);
	node->prop_index = DTK_UI_INDEX_NONE;
	node->expr_index = DTK_UI_INDEX_NONE;
	guint n_attrs = 0;
	while (attribute_names && attribute_names[n_attrs])
		n_attrs++;
	node->attr_names = g_new0(char *, n_attrs + 1);
	node->attr_values = g_new0(char *, n_attrs + 1);
	for (guint i = 0; i < n_attrs; i++) {
		node->attr_names[i] = g_strdup(attribute_names[i]);
		node->attr_values[i] = g_strdup(attribute_values[i]);
	}
	if (state->stack->len > 0) {
		XmlParseNode *parent = g_ptr_array_index(state->stack, state->stack->len - 1);
		g_ptr_array_add(parent->node->children, node);
	} else if (!state->root) {
		state->root = node;
	}
	XmlParseNode *pn = g_new0(XmlParseNode, 1);
	pn->node = node;
	pn->text = g_string_new(NULL);
	g_ptr_array_add(state->stack, pn);
}

static void xml_end_element(GMarkupParseContext *context, const char *element_name,
			    gpointer user_data, GError **error)
{
	(void)context;
	(void)element_name;
	(void)error;
	XmlParseState *state = user_data;
	if (state->stack->len == 0)
		return;
	XmlParseNode *pn = g_ptr_array_index(state->stack, state->stack->len - 1);
	g_ptr_array_set_size(state->stack, state->stack->len - 1);
	char *text = g_string_free(pn->text, FALSE);
	pn->text = NULL;
	g_free((gpointer)pn->node->text);
	pn->node->text = text;
	xml_parse_node_free(pn);
}

static void xml_text_cb(GMarkupParseContext *context, const char *text, gsize text_len,
			gpointer user_data, GError **error)
{
	(void)context;
	(void)error;
	XmlParseState *state = user_data;
	if (state->stack->len == 0)
		return;
	XmlParseNode *pn = g_ptr_array_index(state->stack, state->stack->len - 1);
	g_string_append_len(pn->text, text, (gssize)text_len);
}

static const GMarkupParser xml_markup_parser = {
	xml_start_element,
	xml_end_element,
	xml_text_cb,
	NULL,
	NULL,
};

DtkUiNode *dtk_ui_parse_xml(const char *data, gsize len, GError **error)
{
	XmlParseState state;
	state.stack = g_ptr_array_new();
	state.root = NULL;
	GMarkupParseContext *context = g_markup_parse_context_new(
		&xml_markup_parser, G_MARKUP_TREAT_CDATA_AS_TEXT, &state, NULL);
	gboolean ok = g_markup_parse_context_parse(context, data, (gssize)len, error);
	if (ok)
		ok = g_markup_parse_context_end_parse(context, error);
	g_markup_parse_context_free(context);
	if (!ok) {
		for (guint i = 0; i < state.stack->len; i++)
			xml_parse_node_free(g_ptr_array_index(state.stack, i));
	}
	g_ptr_array_free(state.stack, TRUE);
	if (!ok) {
		if (state.root)
			dtk_ui_node_free(state.root);
		return NULL;
	}
	if (!state.root) {
		set_error(error, "Empty GtkBuilder document");
		return NULL;
	}
	return state.root;
}

/* ------------------------------------------------------------------ */
/* Shared parsing helpers (used by compiler and runtime builder)       */
/* ------------------------------------------------------------------ */

gboolean dtk_ui_parse_bool(const char *text, gboolean *out)
{
	if (!text)
		return FALSE;
	if (g_ascii_strcasecmp(text, "true") == 0 || g_ascii_strcasecmp(text, "yes") == 0 ||
	    strcmp(text, "1") == 0) {
		*out = TRUE;
		return TRUE;
	}
	if (g_ascii_strcasecmp(text, "false") == 0 || g_ascii_strcasecmp(text, "no") == 0 ||
	    strcmp(text, "0") == 0) {
		*out = FALSE;
		return TRUE;
	}
	return FALSE;
}

gboolean dtk_ui_parse_int_value(const char *text, gint64 *out)
{
	if (!text || !*text)
		return FALSE;
	char *end = NULL;
	errno = 0;
	gint64 v = g_ascii_strtoll(text, &end, 0);
	if (errno || end == text)
		return FALSE;
	while (end && *end && g_ascii_isspace(*end))
		end++;
	if (!end || *end)
		return FALSE;
	*out = v;
	return TRUE;
}

gboolean dtk_ui_parse_uint_value(const char *text, guint64 *out)
{
	if (!text || !*text)
		return FALSE;
	char *end = NULL;
	errno = 0;
	guint64 v = g_ascii_strtoull(text, &end, 0);
	if (errno || end == text)
		return FALSE;
	while (end && *end && g_ascii_isspace(*end))
		end++;
	if (!end || *end)
		return FALSE;
	*out = v;
	return TRUE;
}

gboolean dtk_ui_lookup_word_enum(const char *property_name, const char *text, int *out)
{
	if (!property_name || !text)
		return FALSE;
	static const struct {
		const char *prop;
		const char *word;
		int value;
	} table[] = {
		{ "overflow", "visible", 0 }, { "overflow", "hidden", 1 }, { "overflow", "scroll", 2 },
		{ "halign", "fill", 0 }, { "halign", "start", 1 }, { "halign", "end", 2 },
		{ "halign", "center", 3 }, { "halign", "baseline-fill", 4 },
		{ "halign", "baseline-center", 5 }, { "halign", "baseline-start", 6 },
		{ "halign", "baseline-end", 7 },
		{ "valign", "fill", 0 }, { "valign", "start", 1 }, { "valign", "end", 2 },
		{ "valign", "center", 3 }, { "valign", "baseline-fill", 4 },
		{ "valign", "baseline-center", 5 }, { "valign", "baseline-start", 6 },
		{ "valign", "baseline-end", 7 },
		{ "orientation", "horizontal", 0 }, { "orientation", "vertical", 1 },
		{ "justify", "left", 0 }, { "justify", "right", 1 }, { "justify", "center", 2 },
		{ "justify", "fill", 3 },
		{ "justification", "left", 0 }, { "justification", "right", 1 },
		{ "justification", "center", 2 }, { "justification", "fill", 3 },
		{ "ellipsize", "none", 0 }, { "ellipsize", "start", 1 },
		{ "ellipsize", "middle", 2 }, { "ellipsize", "end", 3 },
		{ "wrap-mode", "word", 0 }, { "wrap-mode", "char", 1 },
		{ "wrap-mode", "word-char", 2 }, { "wrap-mode", "word_char", 2 },
		{ "direction", "ltr", 1 }, { "direction", "rtl", 2 },
		{ "propagation-phase", "none", 0 }, { "propagation-phase", "capture", 1 },
		{ "propagation-phase", "bubble", 2 }, { "propagation-phase", "target", 3 },
		{ "hscrollbar-policy", "always", 0 }, { "hscrollbar-policy", "automatic", 1 },
		{ "hscrollbar-policy", "never", 2 }, { "hscrollbar-policy", "external", 3 },
		{ "vscrollbar-policy", "always", 0 }, { "vscrollbar-policy", "automatic", 1 },
		{ "vscrollbar-policy", "never", 2 }, { "vscrollbar-policy", "external", 3 },
		{ "top-bar-style", "flat", 0 }, { "top-bar-style", "raised", 1 },
		{ "top-bar-style", "raised-border", 2 },
		{ "bottom-bar-style", "flat", 0 }, { "bottom-bar-style", "raised", 1 },
		{ "bottom-bar-style", "raised-border", 2 },
		{ "transition-type", "none", 0 }, { "transition-type", "crossfade", 1 },
		{ "transition-type", "slide-left", 2 }, { "transition-type", "slide-right", 3 },
		{ "transition-type", "slide-up", 4 }, { "transition-type", "slide-down", 5 },
		{ "transition-type", "swing-right", 6 }, { "transition-type", "swing-left", 7 },
		{ "transition-type", "swing-up", 8 }, { "transition-type", "swing-down", 9 },
		{ "transition-type", "fade-slide-right", 10 },
		{ "transition-type", "fade-slide-left", 11 },
		{ "transition-type", "fade-slide-up", 12 },
		{ "transition-type", "fade-slide-down", 13 },
		{ "policy", "narrow", 0 }, { "policy", "wide", 1 },
		{ "selection-mode", "none", 0 }, { "selection-mode", "single", 1 },
		{ "selection-mode", "browse", 2 }, { "selection-mode", "multiple", 3 },
		{ "mode", "none", 0 }, { "mode", "horizontal", 1 },
		{ "mode", "vertical", 2 }, { "mode", "both", 3 },
	};
	for (guint i = 0; i < G_N_ELEMENTS(table); i++) {
		if (g_strcmp0(table[i].prop, property_name) == 0 &&
		    g_ascii_strcasecmp(table[i].word, text) == 0) {
			*out = table[i].value;
			return TRUE;
		}
	}
	return FALSE;
}

guint dtk_ui_parse_input_hints(const char *text)
{
	guint hints = 0;
	if (!text)
		return 0;
	char **parts = g_strsplit(text, "|", -1);
	for (guint i = 0; parts && parts[i]; i++) {
		char *w = g_strstrip(g_strdup(parts[i]));
		if (strcmp(w, "spellcheck") == 0) hints |= 1u << 0;
		else if (strcmp(w, "no-spellcheck") == 0) hints |= 1u << 1;
		else if (strcmp(w, "word-completion") == 0) hints |= 1u << 2;
		else if (strcmp(w, "lowercase") == 0) hints |= 1u << 3;
		else if (strcmp(w, "uppercase-chars") == 0) hints |= 1u << 4;
		else if (strcmp(w, "uppercase-words") == 0) hints |= 1u << 5;
		else if (strcmp(w, "uppercase-sentences") == 0) hints |= 1u << 6;
		else if (strcmp(w, "inhibit-osk") == 0) hints |= 1u << 7;
		else if (strcmp(w, "vertical-writing") == 0) hints |= 1u << 8;
		else if (strcmp(w, "emoji") == 0) hints |= 1u << 9;
		else if (strcmp(w, "no-emoji") == 0) hints |= 1u << 10;
		else if (strcmp(w, "private") == 0) hints |= 1u << 11;
		else if (strcmp(w, "none") != 0) {
			gint64 n = 0;
			if (dtk_ui_parse_int_value(w, &n))
				hints |= (guint)n;
		}
		g_free(w);
	}
	g_strfreev(parts);
	return hints;
}

/* ------------------------------------------------------------------ */
/* Compiler: XML DOM -> binary IR                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	const char *name;
	const char *value;
} CAttr;

typedef struct {
	guint32 tag;
	GArray *attrs;    /* CAttr */
	GArray *children; /* guint32 node indices */
	guint32 text_ref;
	guint32 extra;
} CNode;

typedef struct {
	guint8 kind;
	guint8 flags;
	guint32 raw_ref;
	guint32 a, b;
	guint64 num;
} CValue;

typedef struct {
	guint8 opcode;
	guint8 flags;
	guint32 a, b, c, d;
	guint32 arg_start;
	guint32 arg_count;
} CExpr;

typedef struct {
	GString *strings;
	GHashTable *string_map;
	GPtrArray *nodes; /* CNode* */
	GArray *values;   /* CValue */
	GArray *exprs;    /* CExpr */
	GArray *expr_args;   /* guint32 */
	GArray *list_items;  /* guint32 */
} CompileCtx;

static guint32 intern_string(CompileCtx *ctx, const char *s)
{
	if (!s || !*s)
		return 0;
	gpointer found = g_hash_table_lookup(ctx->string_map, s);
	if (found)
		return GPOINTER_TO_UINT(found) - 1;
	guint32 offset = (guint32)ctx->strings->len;
	g_string_append(ctx->strings, s);
	g_string_append_c(ctx->strings, '\0');
	g_hash_table_insert(ctx->string_map, g_strdup(s),
			    GUINT_TO_POINTER((guint)offset + 1));
	return offset;
}

static void compile_ctx_free(CompileCtx *ctx)
{
	if (!ctx)
		return;
	for (guint i = 0; i < ctx->nodes->len; i++) {
		CNode *n = g_ptr_array_index(ctx->nodes, i);
		if (n) {
			g_array_free(n->attrs, TRUE);
			g_array_free(n->children, TRUE);
			g_free(n);
		}
	}
	g_ptr_array_free(ctx->nodes, TRUE);
	g_array_free(ctx->values, TRUE);
	g_array_free(ctx->exprs, TRUE);
	g_array_free(ctx->expr_args, TRUE);
	g_array_free(ctx->list_items, TRUE);
	g_hash_table_destroy(ctx->string_map);
	g_string_free(ctx->strings, TRUE);
	g_free(ctx);
}

static CompileCtx *compile_ctx_new(void)
{
	CompileCtx *ctx = g_new0(CompileCtx, 1);
	ctx->strings = g_string_new_len("\0", 1);
	ctx->string_map = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	ctx->nodes = g_ptr_array_new();
	ctx->values = g_array_new(FALSE, TRUE, sizeof(CValue));
	ctx->exprs = g_array_new(FALSE, TRUE, sizeof(CExpr));
	ctx->expr_args = g_array_new(FALSE, TRUE, sizeof(guint32));
	ctx->list_items = g_array_new(FALSE, TRUE, sizeof(guint32));
	return ctx;
}

static const char *canonical_prop_name(const char *name)
{
	static char buf[128];
	if (!name)
		return "";
	if (strlen(name) >= sizeof(buf))
		return name;
	gsize n = strlen(name);
	memcpy(buf, name, n + 1);
	for (char *p = buf; *p; p++) {
		if (*p == '_')
			*p = '-';
	}
	return buf;
}

typedef enum {
	HINT_NONE = 0,
	HINT_BOOL,
	HINT_INT,
	HINT_UINT,
	HINT_INT64,
	HINT_UINT64,
	HINT_DOUBLE,
	HINT_FLOAT,
	HINT_STRING,
	HINT_ENUM,
	HINT_FLAGS,
	HINT_OBJECT,
	HINT_COLOR,
} PropHint;

static PropHint lookup_prop_hint(const char *name)
{
	static const struct {
		const char *name;
		PropHint hint;
	} table[] = {
		/* booleans */
		{ "visible", HINT_BOOL }, { "sensitive", HINT_BOOL }, { "can-focus", HINT_BOOL },
		{ "can-target", HINT_BOOL }, { "focusable", HINT_BOOL }, { "has-focus", HINT_BOOL },
		{ "hexpand", HINT_BOOL }, { "vexpand", HINT_BOOL }, { "hexpand-set", HINT_BOOL },
		{ "vexpand-set", HINT_BOOL }, { "receives-default", HINT_BOOL },
		{ "use-underline", HINT_BOOL }, { "focus-on-click", HINT_BOOL },
		{ "active", HINT_BOOL }, { "editable", HINT_BOOL }, { "selectable", HINT_BOOL },
		{ "cursor-visible", HINT_BOOL }, { "wrap", HINT_BOOL }, { "use-markup", HINT_BOOL },
		{ "single-line-mode", HINT_BOOL }, { "homogeneous", HINT_BOOL },
		{ "can-shrink", HINT_BOOL }, { "has-frame", HINT_BOOL },
		{ "propagate-natural-height", HINT_BOOL }, { "propagate-natural-width", HINT_BOOL },
		{ "propagate-text-width", HINT_BOOL }, { "child-visible", HINT_BOOL },
		{ "has-tooltip", HINT_BOOL }, { "maximized", HINT_BOOL }, { "decorated", HINT_BOOL },
		{ "resizable", HINT_BOOL }, { "modal", HINT_BOOL }, { "hide-on-close", HINT_BOOL },
		{ "fullscreen", HINT_BOOL }, { "activatable", HINT_BOOL },
		{ "body-use-markup", HINT_BOOL }, { "heading-use-markup", HINT_BOOL },
		/* integers */
		{ "spacing", HINT_INT }, { "margin-start", HINT_INT }, { "margin-end", HINT_INT },
		{ "margin-top", HINT_INT }, { "margin-bottom", HINT_INT }, { "margin", HINT_INT },
		{ "width-request", HINT_INT }, { "height-request", HINT_INT },
		{ "min-content-width", HINT_INT }, { "min-content-height", HINT_INT },
		{ "max-content-width", HINT_INT }, { "max-content-height", HINT_INT },
		{ "max-width-chars", HINT_INT }, { "width-chars", HINT_INT },
		{ "pixels-above-lines", HINT_INT }, { "pixels-below-lines", HINT_INT },
		{ "pixels-inside-wrap", HINT_INT }, { "left-margin", HINT_INT },
		{ "right-margin", HINT_INT }, { "top-margin", HINT_INT },
		{ "bottom-margin", HINT_INT }, { "indent", HINT_INT },
		{ "licence-type", HINT_INT }, { "license-type", HINT_INT },
		/* unsigned integers */
		{ "transition-duration", HINT_UINT }, { "transition-delay", HINT_UINT },
		{ "n-items", HINT_UINT }, { "timeout", HINT_UINT },
		/* doubles / floats */
		{ "opacity", HINT_DOUBLE }, { "xalign", HINT_FLOAT }, { "yalign", HINT_FLOAT },
		{ "damage-x", HINT_DOUBLE }, { "damage-y", HINT_DOUBLE },
		/* strings */
		{ "label", HINT_STRING }, { "title", HINT_STRING }, { "subtitle", HINT_STRING },
		{ "text", HINT_STRING }, { "markup", HINT_STRING }, { "name", HINT_STRING },
		{ "icon-name", HINT_STRING }, { "tooltip-text", HINT_STRING },
		{ "tooltip-markup", HINT_STRING }, { "action-name", HINT_STRING },
		{ "placeholder-text", HINT_STRING }, { "description", HINT_STRING },
		{ "heading", HINT_STRING }, { "body", HINT_STRING },
		{ "application-name", HINT_STRING }, { "application-icon", HINT_STRING },
		{ "version", HINT_STRING }, { "website", HINT_STRING },
		{ "support-url", HINT_STRING }, { "issue-url", HINT_STRING },
		{ "comments", HINT_STRING }, { "copyright", HINT_STRING },
		{ "license", HINT_STRING }, { "developer-name", HINT_STRING },
		{ "translator-credits", HINT_STRING }, { "other-apps-title", HINT_STRING },
		{ "resource-path", HINT_STRING }, { "icon-names", HINT_STRING },
		{ "subtitle-selectable", HINT_BOOL }, { "use-underline", HINT_BOOL },
		/* enum-like words (int or GEnum properties) */
		{ "overflow", HINT_ENUM }, { "halign", HINT_ENUM }, { "valign", HINT_ENUM },
		{ "orientation", HINT_ENUM }, { "justify", HINT_ENUM },
		{ "justification", HINT_ENUM }, { "ellipsize", HINT_ENUM },
		{ "wrap-mode", HINT_ENUM }, { "direction", HINT_ENUM },
		{ "propagation-phase", HINT_ENUM }, { "propagation-limit", HINT_ENUM },
		{ "hscrollbar-policy", HINT_ENUM }, { "vscrollbar-policy", HINT_ENUM },
		{ "top-bar-style", HINT_ENUM }, { "bottom-bar-style", HINT_ENUM },
		{ "transition-type", HINT_ENUM }, { "policy", HINT_ENUM },
		{ "selection-mode", HINT_ENUM }, { "mode", HINT_ENUM },
		{ "tab-behavior", HINT_ENUM }, { "scope", HINT_ENUM },
		{ "match-mode", HINT_ENUM }, { "collation", HINT_ENUM },
		{ "side", HINT_ENUM }, { "color-scheme", HINT_ENUM },
		{ "primary-sort-order", HINT_ENUM }, { "sort-order", HINT_ENUM },
		{ "accessible-role", HINT_ENUM }, { "filter-match", HINT_ENUM },
		/* flags */
		{ "input-hints", HINT_FLAGS }, { "input-purpose", HINT_ENUM },
		/* object references (resolved through GtkBuilder object ids) */
		{ "buffer", HINT_OBJECT }, { "model", HINT_OBJECT }, { "adjustment", HINT_OBJECT },
		{ "paintable", HINT_OBJECT }, { "child", HINT_OBJECT }, { "content", HINT_OBJECT },
		{ "menu-model", HINT_OBJECT }, { "layout-manager", HINT_OBJECT },
		{ "application", HINT_OBJECT }, { "group", HINT_OBJECT },
		{ "popover", HINT_OBJECT }, { "window", HINT_OBJECT },
		/* GdkRGBA boxed properties */
		{ "foreground-rgba", HINT_COLOR }, { "background-rgba", HINT_COLOR },
		{ "underline-rgba", HINT_COLOR }, { "accent-color-rgba", HINT_COLOR },
		{ "color", HINT_COLOR }, { "rgba", HINT_COLOR },
	};
	for (guint i = 0; i < G_N_ELEMENTS(table); i++) {
		if (strcmp(table[i].name, name) == 0)
			return table[i].hint;
	}
	return HINT_NONE;
}

static gboolean parse_color_hex(const char *spec, guint32 *argb_out)
{
	if (!spec || spec[0] != '#')
		return FALSE;
	const char *s = spec + 1;
	size_t len = strlen(s);
	guint v[4] = { 0, 0, 0, 255 };
	if (len == 3 || len == 4) {
		for (size_t i = 0; i < len; i++) {
			if (!g_ascii_isxdigit(s[i]))
				return FALSE;
			int d = g_ascii_xdigit_value(s[i]);
			v[i] = (guint)(d * 16 + d);
		}
	} else if (len == 6 || len == 8) {
		for (size_t i = 0; i < len / 2; i++) {
			if (!g_ascii_isxdigit(s[i * 2]) || !g_ascii_isxdigit(s[i * 2 + 1]))
				return FALSE;
			char buf[3] = { s[i * 2], s[i * 2 + 1], 0 };
			v[i] = (guint)strtoul(buf, NULL, 16);
		}
	} else {
		return FALSE;
	}
	if (len == 3 || len == 6)
		v[3] = 255;
	*argb_out = (v[3] << 24) | (v[0] << 16) | (v[1] << 8) | v[2];
	return TRUE;
}

static gboolean parse_color_literal(const char *spec, guint32 *argb_out)
{
	if (!spec || !*spec)
		return FALSE;
	if (parse_color_hex(spec, argb_out))
		return TRUE;
	static const struct {
		const char *name;
		guint32 argb;
	} named[] = {
		{ "transparent", 0x00000000u }, { "white", 0xffffffffu },
		{ "black", 0xff000000u }, { "red", 0xffff0000u },
		{ "green", 0xff008000u }, { "blue", 0xff0000ffu },
	};
	for (guint i = 0; i < G_N_ELEMENTS(named); i++) {
		if (g_ascii_strcasecmp(spec, named[i].name) == 0) {
			*argb_out = named[i].argb;
			return TRUE;
		}
	}
	return FALSE;
}

static gboolean parse_double_full(const char *text, double *out)
{
	if (!text || !*text)
		return FALSE;
	char *end = NULL;
	double d = g_ascii_strtod(text, &end);
	if (end == text)
		return FALSE;
	while (*end && g_ascii_isspace(*end))
		end++;
	if (*end)
		return FALSE;
	guint64 bits = 0;
	memcpy(&bits, &d, sizeof(bits));
	if ((bits & 0x7ff0000000000000ULL) == 0x7ff0000000000000ULL)
		return FALSE;
	*out = d;
	return TRUE;
}

static gboolean parse_integer_literal(const char *text, guint64 *bits_out)
{
	if (!text || !*text)
		return FALSE;
	if (text[0] == '-') {
		gint64 iv = 0;
		if (!dtk_ui_parse_int_value(text, &iv))
			return FALSE;
		*bits_out = (guint64)iv;
		return TRUE;
	}
	guint64 uv = 0;
	if (!dtk_ui_parse_uint_value(text, &uv))
		return FALSE;
	*bits_out = uv;
	return TRUE;
}

static CValue make_property_value(CompileCtx *ctx, const char *prop_name, const char *text)
{
	CValue v;
	memset(&v, 0, sizeof(v));
	const char *norm = canonical_prop_name(prop_name);
	PropHint hint = lookup_prop_hint(norm);
	v.raw_ref = intern_string(ctx, text);
	v.kind = DTK_UI_VALUE_RAW;
	if (hint == HINT_BOOL) {
		gboolean b = FALSE;
		if (dtk_ui_parse_bool(text, &b)) {
			v.kind = DTK_UI_VALUE_BOOL;
			v.num = b ? 1 : 0;
		}
	} else if (hint == HINT_INT || hint == HINT_UINT || hint == HINT_INT64 ||
		   hint == HINT_UINT64) {
		guint64 bits = 0;
		if (parse_integer_literal(text, &bits)) {
			if (hint == HINT_UINT)
				v.kind = DTK_UI_VALUE_UINT;
			else if (hint == HINT_INT64)
				v.kind = DTK_UI_VALUE_INT64;
			else if (hint == HINT_UINT64)
				v.kind = DTK_UI_VALUE_UINT64;
			else
				v.kind = DTK_UI_VALUE_INT;
			v.num = bits;
		}
	} else if (hint == HINT_DOUBLE || hint == HINT_FLOAT) {
		double d = 0;
		if (parse_double_full(text, &d)) {
			v.kind = hint == HINT_FLOAT ? DTK_UI_VALUE_FLOAT :
						      DTK_UI_VALUE_DOUBLE;
			memcpy(&v.num, &d, sizeof(d));
		}
	} else if (hint == HINT_STRING) {
		v.kind = DTK_UI_VALUE_STRING;
	} else if (hint == HINT_ENUM) {
		guint64 bits = 0;
		if (parse_integer_literal(text, &bits)) {
			v.kind = DTK_UI_VALUE_INT;
			v.num = bits;
		} else if (text && *text) {
			v.kind = DTK_UI_VALUE_ENUM;
			v.a = intern_string(ctx, text);
			int word = 0;
			if (dtk_ui_lookup_word_enum(norm, text, &word)) {
				v.flags |= DTK_UI_VALUE_FLAG_ENUM_HINT;
				v.b = (guint32)word;
			}
		}
	} else if (hint == HINT_FLAGS) {
		if (strcmp(norm, "input-hints") == 0) {
			v.kind = DTK_UI_VALUE_FLAGS;
			v.flags |= DTK_UI_VALUE_FLAG_FLAGS_HINT;
			v.b = dtk_ui_parse_input_hints(text);
		} else {
			guint64 bits = 0;
			if (parse_integer_literal(text, &bits)) {
				v.kind = DTK_UI_VALUE_INT;
				v.num = bits;
			}
		}
	} else if (hint == HINT_OBJECT) {
		v.kind = DTK_UI_VALUE_OBJECT_REF;
		v.a = v.raw_ref;
	} else if (hint == HINT_COLOR) {
		guint32 argb = 0;
		if (parse_color_literal(text, &argb)) {
			v.kind = DTK_UI_VALUE_BOXED_COLOR;
			v.num = argb;
		}
	}
	return v;
}

static guint32 add_value(CompileCtx *ctx, const CValue *value)
{
	guint32 idx = (guint32)ctx->values->len;
	g_array_append_val(ctx->values, *value);
	return idx;
}

static gboolean attr_allowed(guint32 tag, const char *name)
{
	static const char *const interface_attrs[] = { NULL };
	static const char *const template_attrs[] = { "class", "parent", NULL };
	static const char *const object_attrs[] = { "class", "id", NULL };
	static const char *const property_attrs[] = { "name", "bind-source", "bind-property",
						      "bind-flags", "translatable", "comments",
						      "context", NULL };
	static const char *const child_attrs[] = { "type", NULL };
	static const char *const signal_attrs[] = { "name", "handler", "object", "after",
						    "swapped", NULL };
	static const char *const style_attrs[] = { NULL };
	static const char *const class_attrs[] = { "name", NULL };
	static const char *const binding_attrs[] = { "name", "object", NULL };
	static const char *const layout_attrs[] = { NULL };
	static const char *const items_attrs[] = { NULL };
	static const char *const item_attrs[] = { NULL };
	static const char *const menu_attrs[] = { "id", NULL };
	static const char *const section_attrs[] = { NULL };
	static const char *const submenu_attrs[] = { "label", NULL };
	static const char *const attribute_attrs[] = { "name", "value", "translatable",
							"comments", "context", NULL };
	static const char *const condition_attrs[] = { NULL };
	static const char *const setter_attrs[] = { "object", "property", NULL };
	static const char *const accessibility_attrs[] = { NULL };
	static const char *const responses_attrs[] = { NULL };
	static const char *const response_attrs[] = { "id", "appearance", "translatable",
						      "comments", "context", NULL };
	static const char *const relation_attrs[] = { "name", NULL };
	static const char *const state_attrs[] = { "name", NULL };
	static const char *const widgets_attrs[] = { NULL };
	static const char *const widget_attrs[] = { "name", NULL };
	static const char *const attributes_attrs[] = { NULL };
	const char *const *allowed = NULL;
	switch (tag) {
	case DTK_UI_NODE_INTERFACE: allowed = interface_attrs; break;
	case DTK_UI_NODE_TEMPLATE: allowed = template_attrs; break;
	case DTK_UI_NODE_OBJECT: allowed = object_attrs; break;
	case DTK_UI_NODE_PROPERTY: allowed = property_attrs; break;
	case DTK_UI_NODE_CHILD: allowed = child_attrs; break;
	case DTK_UI_NODE_SIGNAL: allowed = signal_attrs; break;
	case DTK_UI_NODE_STYLE: allowed = style_attrs; break;
	case DTK_UI_NODE_CLASS: allowed = class_attrs; break;
	case DTK_UI_NODE_BINDING: allowed = binding_attrs; break;
	case DTK_UI_NODE_LAYOUT: allowed = layout_attrs; break;
	case DTK_UI_NODE_ITEMS: allowed = items_attrs; break;
	case DTK_UI_NODE_ITEM: allowed = item_attrs; break;
	case DTK_UI_NODE_MENU: allowed = menu_attrs; break;
	case DTK_UI_NODE_SECTION: allowed = section_attrs; break;
	case DTK_UI_NODE_SUBMENU: allowed = submenu_attrs; break;
	case DTK_UI_NODE_ATTRIBUTE: allowed = attribute_attrs; break;
	case DTK_UI_NODE_CONDITION: allowed = condition_attrs; break;
	case DTK_UI_NODE_SETTER: allowed = setter_attrs; break;
	case DTK_UI_NODE_ACCESSIBILITY: allowed = accessibility_attrs; break;
	case DTK_UI_NODE_RESPONSES: allowed = responses_attrs; break;
	case DTK_UI_NODE_RESPONSE: allowed = response_attrs; break;
	case DTK_UI_NODE_RELATION: allowed = relation_attrs; break;
	case DTK_UI_NODE_STATE: allowed = state_attrs; break;
	case DTK_UI_NODE_WIDGETS: allowed = widgets_attrs; break;
	case DTK_UI_NODE_WIDGET: allowed = widget_attrs; break;
	case DTK_UI_NODE_ATTRIBUTES: allowed = attributes_attrs; break;
	default: return FALSE;
	}
	for (guint i = 0; allowed[i]; i++) {
		if (strcmp(allowed[i], name) == 0)
			return TRUE;
	}
	return FALSE;
}

static gboolean tag_allowed_child(guint32 parent, guint32 child)
{
	switch (parent) {
	case 0:
		return child == DTK_UI_NODE_INTERFACE;
	case DTK_UI_NODE_INTERFACE:
		return child == DTK_UI_NODE_OBJECT || child == DTK_UI_NODE_MENU ||
		       child == DTK_UI_NODE_TEMPLATE;
	case DTK_UI_NODE_TEMPLATE:
		return child == DTK_UI_NODE_PROPERTY || child == DTK_UI_NODE_CHILD ||
		       child == DTK_UI_NODE_SIGNAL || child == DTK_UI_NODE_STYLE ||
		       child == DTK_UI_NODE_BINDING || child == DTK_UI_NODE_ACCESSIBILITY ||
		       child == DTK_UI_NODE_RESPONSES || child == DTK_UI_NODE_WIDGETS ||
		       child == DTK_UI_NODE_ATTRIBUTES;
	case DTK_UI_NODE_OBJECT:
		return child == DTK_UI_NODE_PROPERTY || child == DTK_UI_NODE_CHILD ||
		       child == DTK_UI_NODE_SIGNAL || child == DTK_UI_NODE_STYLE ||
		       child == DTK_UI_NODE_BINDING || child == DTK_UI_NODE_LAYOUT ||
		       child == DTK_UI_NODE_ITEMS || child == DTK_UI_NODE_CONDITION ||
		       child == DTK_UI_NODE_SETTER || child == DTK_UI_NODE_ACCESSIBILITY ||
		       child == DTK_UI_NODE_RESPONSES || child == DTK_UI_NODE_WIDGETS ||
		       child == DTK_UI_NODE_ATTRIBUTES;
	case DTK_UI_NODE_PROPERTY:
		return child == DTK_UI_NODE_OBJECT || child == DTK_UI_NODE_MENU;
	case DTK_UI_NODE_CHILD:
		return child == DTK_UI_NODE_OBJECT;
	case DTK_UI_NODE_STYLE:
		return child == DTK_UI_NODE_CLASS;
	case DTK_UI_NODE_BINDING:
		return FALSE;
	case DTK_UI_NODE_LAYOUT:
		return child == DTK_UI_NODE_PROPERTY;
	case DTK_UI_NODE_ITEMS:
		return child == DTK_UI_NODE_ITEM;
	case DTK_UI_NODE_ITEM:
		return child == DTK_UI_NODE_ATTRIBUTE;
	case DTK_UI_NODE_MENU:
	case DTK_UI_NODE_SECTION:
	case DTK_UI_NODE_SUBMENU:
		return child == DTK_UI_NODE_ITEM || child == DTK_UI_NODE_SECTION ||
		       child == DTK_UI_NODE_SUBMENU ||
		       (parent == DTK_UI_NODE_SECTION && child == DTK_UI_NODE_ATTRIBUTE);
	case DTK_UI_NODE_ACCESSIBILITY:
		return child == DTK_UI_NODE_PROPERTY || child == DTK_UI_NODE_RELATION ||
		       child == DTK_UI_NODE_STATE;
	case DTK_UI_NODE_RESPONSES:
		return child == DTK_UI_NODE_RESPONSE;
	case DTK_UI_NODE_WIDGETS:
		return child == DTK_UI_NODE_WIDGET;
	case DTK_UI_NODE_WIDGET:
		return FALSE;
	case DTK_UI_NODE_ATTRIBUTES:
		return child == DTK_UI_NODE_ATTRIBUTE;
	case DTK_UI_NODE_RESPONSE:
	case DTK_UI_NODE_RELATION:
	case DTK_UI_NODE_STATE:
		return FALSE;
	default:
		return FALSE;
	}
}

static gboolean is_expr_name(const char *name)
{
	return name && (strcmp(name, "constant") == 0 || strcmp(name, "lookup") == 0 ||
			strcmp(name, "closure") == 0);
}

static gboolean has_nonwhitespace(const char *text)
{
	if (!text)
		return FALSE;
	for (const char *p = text; *p; p++) {
		if (!g_ascii_isspace(*p))
			return TRUE;
	}
	return FALSE;
}

static gboolean validate_attrs_simple(const DtkUiNode *node, const char *const *allowed,
				      GError **error)
{
	for (guint i = 0; node->attr_names && node->attr_names[i]; i++) {
		const char *name = node->attr_names[i];
		gboolean ok = FALSE;
		for (guint j = 0; allowed[j]; j++) {
			if (strcmp(allowed[j], name) == 0) {
				ok = TRUE;
				break;
			}
		}
		if (!ok) {
			set_error(error, "unsupported attribute '%s' on <%s>", name,
				  node->name);
			return FALSE;
		}
		for (guint j = 0; j < i; j++) {
			if (strcmp(node->attr_names[j], name) == 0) {
				set_error(error, "duplicate attribute '%s' on <%s>", name,
					  node->name);
				return FALSE;
			}
		}
	}
	return TRUE;
}

static gboolean validate_node_attrs(const DtkUiNode *node, guint32 tag, GError **error)
{
	for (guint i = 0; node->attr_names && node->attr_names[i]; i++) {
		const char *name = node->attr_names[i];
		if (!attr_allowed(tag, name)) {
			set_error(error, "unsupported attribute '%s' on <%s>", name,
				  node->name);
			return FALSE;
		}
		for (guint j = 0; j < i; j++) {
			if (strcmp(node->attr_names[j], name) == 0) {
				set_error(error, "duplicate attribute '%s' on <%s>", name,
					  node->name);
				return FALSE;
			}
		}
	}
	return TRUE;
}

static gboolean validate_required_attrs(const DtkUiNode *node, guint32 tag, guint32 parent_tag,
					GError **error)
{
	const char *class_name = ui_node_attr(node, "class");
	const char *name = ui_node_attr(node, "name");
	const char *handler = ui_node_attr(node, "handler");
	if (tag == DTK_UI_NODE_OBJECT && (!class_name || !*class_name)) {
		set_error(error, "<object> is missing a class attribute");
		return FALSE;
	}
	if (tag == DTK_UI_NODE_TEMPLATE && (!class_name || !*class_name)) {
		set_error(error, "<template> is missing a class attribute");
		return FALSE;
	}
	if ((tag == DTK_UI_NODE_PROPERTY || tag == DTK_UI_NODE_CLASS ||
	     tag == DTK_UI_NODE_ATTRIBUTE || tag == DTK_UI_NODE_BINDING ||
	     tag == DTK_UI_NODE_RELATION || tag == DTK_UI_NODE_STATE ||
	     tag == DTK_UI_NODE_WIDGET) &&
	    (!name || !*name)) {
		set_error(error, "<%s> is missing a name attribute", node->name);
		return FALSE;
	}
	if (tag == DTK_UI_NODE_SIGNAL && (!name || !*name || !handler || !*handler)) {
		set_error(error, "<signal> requires name and handler attributes");
		return FALSE;
	}
	if (tag == DTK_UI_NODE_RESPONSE) {
		const char *response_id = ui_node_attr(node, "id");
		if (!response_id || !*response_id) {
			set_error(error, "<response> requires an id attribute");
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_RELATION || tag == DTK_UI_NODE_STATE) {
		if (!has_nonwhitespace(node->text)) {
			set_error(error, "<%s> requires text content", node->name);
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_ATTRIBUTE && parent_tag == DTK_UI_NODE_ATTRIBUTES) {
		const char *value = ui_node_attr(node, "value");
		if (!value) {
			set_error(error, "<attribute> inside <attributes> requires a value attribute");
			return FALSE;
		}
	}
	return TRUE;
}

static gboolean compile_expression(CompileCtx *ctx, const DtkUiNode *node, guint32 depth,
				   GError **error, guint32 *out_idx);

static gboolean compile_expression_attrs(const DtkUiNode *node, GError **error)
{
	if (strcmp(node->name, "constant") == 0) {
		static const char *const allowed[] = { "type", "translatable",
							"comments", "context", NULL };
		return validate_attrs_simple(node, allowed, error);
	}
	if (strcmp(node->name, "lookup") == 0) {
		static const char *const allowed[] = { "name", "type", NULL };
		if (!validate_attrs_simple(node, allowed, error))
			return FALSE;
		const char *name = ui_node_attr(node, "name");
		if (!name || !*name) {
			set_error(error, "<lookup> requires a name attribute");
			return FALSE;
		}
		return TRUE;
	}
	if (strcmp(node->name, "closure") == 0) {
		static const char *const allowed[] = { "function", "type", NULL };
		if (!validate_attrs_simple(node, allowed, error))
			return FALSE;
		const char *fn = ui_node_attr(node, "function");
		const char *type = ui_node_attr(node, "type");
		if (!fn || !*fn) {
			set_error(error, "<closure> requires a function attribute");
			return FALSE;
		}
		if (!type || !*type) {
			set_error(error, "<closure> requires a type attribute");
			return FALSE;
		}
		return TRUE;
	}
	set_error(error, "internal: unknown expression <%s>", node->name);
	return FALSE;
}

static gboolean compile_expression(CompileCtx *ctx, const DtkUiNode *node, guint32 depth,
				   GError **error, guint32 *out_idx)
{
	if (!is_expr_name(node->name)) {
		set_error(error, "expected expression element, found <%s>", node->name);
		return FALSE;
	}
	if (depth > DTK_UI_MAX_EXPR_DEPTH) {
		set_error(error, "expression nesting exceeds limit (%u)", DTK_UI_MAX_EXPR_DEPTH);
		return FALSE;
	}
	if (ctx->exprs->len >= DTK_UI_MAX_EXPR_NODES) {
		set_error(error, "expression node limit exceeded (%u)", DTK_UI_MAX_EXPR_NODES);
		return FALSE;
	}
	if (!compile_expression_attrs(node, error))
		return FALSE;
	guint n_expr_children = 0;
	for (guint i = 0; node->children && i < node->children->len; i++) {
		const DtkUiNode *ch = g_ptr_array_index(node->children, i);
		if (is_expr_name(ch->name))
			n_expr_children++;
		else {
			set_error(error, "unsupported element <%s> inside <%s>", ch->name,
				  node->name);
			return FALSE;
		}
	}
	CExpr e;
	memset(&e, 0, sizeof(e));
	if (strcmp(node->name, "constant") == 0) {
		if (n_expr_children != 0) {
			set_error(error, "<constant> cannot contain expressions");
			return FALSE;
		}
		e.opcode = DTK_UI_EXPR_CONSTANT;
		e.a = intern_string(ctx, ui_node_attr(node, "type"));
		e.b = intern_string(ctx, node->text ? node->text : "");
		e.c = 0;
		e.d = 0;
		guint32 idx = (guint32)ctx->exprs->len;
		g_array_append_val(ctx->exprs, e);
		*out_idx = idx;
		return TRUE;
	}
	if (strcmp(node->name, "lookup") == 0) {
		if (n_expr_children > 1) {
			set_error(error, "<lookup> cannot contain more than one expression");
			return FALSE;
		}
		if (n_expr_children == 1 && has_nonwhitespace(node->text)) {
			set_error(error, "<lookup> cannot mix text and child expression");
			return FALSE;
		}
		guint32 inner = DTK_UI_INDEX_NONE;
		for (guint i = 0; node->children && i < node->children->len; i++) {
			const DtkUiNode *ch = g_ptr_array_index(node->children, i);
			if (!is_expr_name(ch->name))
				continue;
			if (!compile_expression(ctx, ch, depth + 1, error, &inner))
				return FALSE;
		}
		e.opcode = DTK_UI_EXPR_LOOKUP;
		e.a = intern_string(ctx, ui_node_attr(node, "name"));
		e.b = intern_string(ctx, ui_node_attr(node, "type"));
		e.c = inner;
		if (inner == DTK_UI_INDEX_NONE) {
			char *text = g_strstrip(g_strdup(node->text ? node->text : ""));
			e.d = intern_string(ctx, text);
			g_free(text);
		} else {
			e.d = 0;
		}
		guint32 idx = (guint32)ctx->exprs->len;
		g_array_append_val(ctx->exprs, e);
		*out_idx = idx;
		return TRUE;
	}
	/* closure */
	if (has_nonwhitespace(node->text)) {
		set_error(error, "<closure> cannot contain text");
		return FALSE;
	}
	if (n_expr_children > DTK_UI_MAX_EXPR_PARAMS) {
		set_error(error, "<closure> parameter limit exceeded (%u)",
			  DTK_UI_MAX_EXPR_PARAMS);
		return FALSE;
	}
	guint32 arg_start = (guint32)ctx->expr_args->len;
	if (arg_start + n_expr_children > DTK_UI_MAX_EXPR_ARGS) {
		set_error(error, "expression argument limit exceeded (%u)", DTK_UI_MAX_EXPR_ARGS);
		return FALSE;
	}
	for (guint i = 0; node->children && i < node->children->len; i++) {
		const DtkUiNode *ch = g_ptr_array_index(node->children, i);
		if (!is_expr_name(ch->name))
			continue;
		guint32 arg_idx = 0;
		if (!compile_expression(ctx, ch, depth + 1, error, &arg_idx))
			return FALSE;
		g_array_append_val(ctx->expr_args, arg_idx);
	}
	e.opcode = DTK_UI_EXPR_CLOSURE;
	e.a = intern_string(ctx, ui_node_attr(node, "function"));
	e.b = intern_string(ctx, ui_node_attr(node, "type"));
	e.c = 0;
	e.d = 0;
	e.arg_start = arg_start;
	e.arg_count = n_expr_children;
	guint32 idx = (guint32)ctx->exprs->len;
	g_array_append_val(ctx->exprs, e);
	*out_idx = idx;
	return TRUE;
}

static gboolean compile_node(CompileCtx *ctx, const DtkUiNode *node, guint32 parent_tag,
			     guint32 depth, GError **error, guint32 *out_idx);

static gboolean compile_children(CompileCtx *ctx, const DtkUiNode *node, guint32 tag,
				 guint32 depth, GArray *child_indices, GError **error)
{
	for (guint i = 0; node->children && i < node->children->len; i++) {
		const DtkUiNode *ch = g_ptr_array_index(node->children, i);
		if (strcmp(ch->name, "requires") == 0) {
			if (tag != DTK_UI_NODE_INTERFACE) {
				set_error(error, "unsupported element <requires> inside <%s>",
					  node->name);
				return FALSE;
			}
			static const char *const allowed[] = { "lib", "version", NULL };
			if (!validate_attrs_simple(ch, allowed, error))
				return FALSE;
			if (ch->children && ch->children->len > 0) {
				set_error(error, "<requires> cannot contain elements");
				return FALSE;
			}
			if (has_nonwhitespace(ch->text)) {
				set_error(error, "<requires> cannot contain text");
				return FALSE;
			}
			continue;
		}
		if (is_expr_name(ch->name)) {
			set_error(error,
				  "expression element <%s> is only allowed inside <property> or <binding>",
				  ch->name);
			return FALSE;
		}
		guint32 child_tag = dtk_ui_node_tag_from_name(ch->name);
		if (child_tag == DTK_UI_NODE_INVALID) {
			set_error(error, "unsupported GtkBuilder element <%s>", ch->name);
			return FALSE;
		}
		if (!tag_allowed_child(tag, child_tag)) {
			set_error(error, "element <%s> is not allowed inside <%s>", ch->name,
				  node->name);
			return FALSE;
		}
		guint32 child_idx = 0;
		if (!compile_node(ctx, ch, tag, depth + 1, error, &child_idx))
			return FALSE;
		g_array_append_val(child_indices, child_idx);
	}
	return TRUE;
}

static gboolean compile_node(CompileCtx *ctx, const DtkUiNode *node, guint32 parent_tag,
			     guint32 depth, GError **error, guint32 *out_idx)
{
	if (depth > DTK_UI_MAX_DEPTH) {
		set_error(error, "GtkBuilder element nesting exceeds limit (%u)",
			  DTK_UI_MAX_DEPTH);
		return FALSE;
	}
	if (ctx->nodes->len >= DTK_UI_MAX_NODES) {
		set_error(error, "GtkBuilder element limit exceeded (%u)", DTK_UI_MAX_NODES);
		return FALSE;
	}
	guint32 tag = dtk_ui_node_tag_from_name(node->name);
	if (tag == DTK_UI_NODE_INVALID) {
		set_error(error, "unsupported GtkBuilder element <%s>", node->name);
		return FALSE;
	}
	if (!tag_allowed_child(parent_tag, tag)) {
		if (parent_tag == 0)
			set_error(error, "root element must be <interface>");
		else
			set_error(error, "element <%s> is not allowed inside <%s>", node->name,
				  dtk_ui_node_tag_name(parent_tag));
		return FALSE;
	}
	if (!validate_node_attrs(node, tag, error))
		return FALSE;
	if (!validate_required_attrs(node, tag, parent_tag, error))
		return FALSE;
	CNode *cn = g_new0(CNode, 1);
	cn->tag = tag;
	cn->attrs = g_array_new(FALSE, FALSE, sizeof(CAttr));
	cn->children = g_array_new(FALSE, FALSE, sizeof(guint32));
	cn->text_ref = 0;
	cn->extra = DTK_UI_INDEX_NONE;
	/* Collect and sort attributes for a canonical binary. */
	for (guint i = 0; node->attr_names && node->attr_names[i]; i++) {
		CAttr a = { node->attr_names[i], node->attr_values[i] };
		g_array_append_val(cn->attrs, a);
	}
	guint32 node_idx = (guint32)ctx->nodes->len;
	g_ptr_array_add(ctx->nodes, cn);
	*out_idx = node_idx;
	/* Sort attrs by name (canonical order). */
	for (guint ai = 0; ai < cn->attrs->len; ai++) {
		for (guint aj = ai + 1; aj < cn->attrs->len; aj++) {
			CAttr *aa = &g_array_index(cn->attrs, CAttr, ai);
			CAttr *ab = &g_array_index(cn->attrs, CAttr, aj);
			if (strcmp(aa->name, ab->name) > 0) {
				CAttr tmp = *aa;
				*aa = *ab;
				*ab = tmp;
			}
		}
	}

	if (tag == DTK_UI_NODE_PROPERTY) {
		guint n_expr = 0, n_obj = 0;
		for (guint i = 0; node->children && i < node->children->len; i++) {
			const DtkUiNode *ch = g_ptr_array_index(node->children, i);
			if (is_expr_name(ch->name))
				n_expr++;
			else if (strcmp(ch->name, "object") == 0 ||
				 strcmp(ch->name, "menu") == 0)
				n_obj++;
			else {
				set_error(error, "unsupported element <%s> inside <property>",
					  ch->name);
				return FALSE;
			}
		}
		if (n_expr > 1 || (n_expr && n_obj) || n_obj > 1) {
			set_error(error,
				  "<property> can contain at most one nested object or expression");
			return FALSE;
		}
		if (n_expr == 1) {
			if (has_nonwhitespace(node->text)) {
				set_error(error, "<property> cannot mix text and expression");
				return FALSE;
			}
			guint32 expr_idx = 0;
			const DtkUiNode *expr_node = NULL;
			for (guint i = 0; node->children && i < node->children->len; i++) {
				const DtkUiNode *ch = g_ptr_array_index(node->children, i);
				if (is_expr_name(ch->name)) {
					expr_node = ch;
					break;
				}
			}
			if (!compile_expression(ctx, expr_node, 1, error, &expr_idx))
				return FALSE;
			CValue v;
			memset(&v, 0, sizeof(v));
			v.kind = DTK_UI_VALUE_EXPRESSION;
			v.a = expr_idx;
			cn->extra = add_value(ctx, &v);
			cn->text_ref = 0;
			return TRUE;
		}
		if (n_obj == 1) {
			if (has_nonwhitespace(node->text)) {
				set_error(error, "<property> cannot mix text and a nested object");
				return FALSE;
			}
			CValue v;
			memset(&v, 0, sizeof(v));
			v.kind = DTK_UI_VALUE_RAW;
			v.raw_ref = 0;
			cn->extra = add_value(ctx, &v);
			if (!compile_children(ctx, node, tag, depth, cn->children, error))
				return FALSE;
			return TRUE;
		}
		char *text = g_strstrip(g_strdup(node->text ? node->text : ""));
		const char *prop_name = ui_node_attr(node, "name");
		CValue v = make_property_value(ctx, prop_name, text);
		cn->text_ref = intern_string(ctx, text);
		cn->extra = add_value(ctx, &v);
		g_free(text);
		return TRUE;
	}
	if (tag == DTK_UI_NODE_BINDING) {
		guint n_expr = 0;
		const DtkUiNode *expr_node = NULL;
		for (guint i = 0; node->children && i < node->children->len; i++) {
			const DtkUiNode *ch = g_ptr_array_index(node->children, i);
			if (is_expr_name(ch->name)) {
				n_expr++;
				expr_node = ch;
			} else {
				set_error(error, "unsupported element <%s> inside <binding>",
					  ch->name);
				return FALSE;
			}
		}
		if (n_expr != 1) {
			set_error(error, "<binding> requires exactly one expression child");
			return FALSE;
		}
		if (has_nonwhitespace(node->text)) {
			set_error(error, "<binding> cannot contain text");
			return FALSE;
		}
		guint32 expr_idx = 0;
		if (!compile_expression(ctx, expr_node, 1, error, &expr_idx))
			return FALSE;
		cn->extra = expr_idx;
		cn->text_ref = 0;
		return TRUE;
	}
	/* Leaf/text-bearing and generic container nodes. */
	const char *stored_text = "";
	if (tag == DTK_UI_NODE_ATTRIBUTE) {
		stored_text = node->text ? node->text : "";
	} else if (tag == DTK_UI_NODE_CONDITION || tag == DTK_UI_NODE_SETTER) {
		char *strip = g_strstrip(g_strdup(node->text ? node->text : ""));
		cn->text_ref = intern_string(ctx, strip);
		g_free(strip);
		stored_text = NULL;
	} else if (tag == DTK_UI_NODE_RESPONSE) {
		stored_text = node->text ? node->text : "";
	} else if (tag == DTK_UI_NODE_RELATION || tag == DTK_UI_NODE_STATE) {
		stored_text = node->text ? node->text : "";
		if (node->children && node->children->len > 0) {
			set_error(error, "<%s> cannot contain elements", node->name);
			return FALSE;
		}
	} else if (tag == DTK_UI_NODE_ITEM && parent_tag == DTK_UI_NODE_ITEMS) {
		/* GtkStringList <items><item>text</item> items carry text. */
		stored_text = node->text ? node->text : "";
		if (node->children && node->children->len > 0) {
			set_error(error, "<item> inside <items> cannot contain elements");
			return FALSE;
		}
	} else {
		if (has_nonwhitespace(node->text)) {
			set_error(error, "unexpected text content inside <%s>", node->name);
			return FALSE;
		}
		if (tag == DTK_UI_NODE_ITEM) {
			/* menu item text is not consumed by the builder */
			stored_text = "";
		}
	}
	if (stored_text)
		cn->text_ref = intern_string(ctx, stored_text);
	if (!compile_children(ctx, node, tag, depth, cn->children, error))
		return FALSE;
	if (tag == DTK_UI_NODE_CHILD) {
		if (cn->children->len != 1) {
			set_error(error, "<child> must contain exactly one <object>");
			return FALSE;
		}
	}
	return TRUE;
}

static void append_u32(GByteArray *buf, guint32 v)
{
	guint8 tmp[4];
	wr32(tmp, v);
	g_byte_array_append(buf, tmp, 4);
}

static GBytes *compile_serialize(CompileCtx *ctx)
{
	guint node_count = ctx->nodes->len;
	GByteArray *attr_buf = g_byte_array_new();
	GByteArray *child_buf = g_byte_array_new();
	GByteArray *node_buf = g_byte_array_new();
	GByteArray *value_buf = g_byte_array_new();
	GByteArray *expr_buf = g_byte_array_new();
	GByteArray *expr_arg_buf = g_byte_array_new();
	GByteArray *list_buf = g_byte_array_new();
	GArray *attr_start = g_array_new(FALSE, TRUE, sizeof(guint32));
	GArray *attr_count = g_array_new(FALSE, TRUE, sizeof(guint32));
	GArray *child_start = g_array_new(FALSE, TRUE, sizeof(guint32));
	GArray *child_count = g_array_new(FALSE, TRUE, sizeof(guint32));

	for (guint i = 0; i < node_count; i++) {
		CNode *cn = g_ptr_array_index(ctx->nodes, i);
		guint32 as = (guint32)attr_buf->len / 8;
		guint32 ac = cn->attrs->len;
		for (guint j = 0; j < cn->attrs->len; j++) {
			CAttr *a = &g_array_index(cn->attrs, CAttr, j);
			append_u32(attr_buf, intern_string(ctx, a->name));
			append_u32(attr_buf, intern_string(ctx, a->value));
		}
		guint32 cs = (guint32)child_buf->len / 4;
		guint32 cc = cn->children->len;
		for (guint j = 0; j < cn->children->len; j++) {
			guint32 child_idx = g_array_index(cn->children, guint32, j);
			append_u32(child_buf, child_idx);
		}
		g_array_append_val(attr_start, as);
		g_array_append_val(attr_count, ac);
		g_array_append_val(child_start, cs);
		g_array_append_val(child_count, cc);
	}
	for (guint i = 0; i < node_count; i++) {
		CNode *cn = g_ptr_array_index(ctx->nodes, i);
		guint8 rec[DTK_UI_NODE_RECORD_SIZE];
		memset(rec, 0, sizeof(rec));
		rec[0] = (guint8)cn->tag;
		rec[1] = 0; /* flags */
		guint16 ac = (guint16)g_array_index(attr_count, guint32, i);
		guint16 cc = (guint16)g_array_index(child_count, guint32, i);
		rec[2] = (guint8)ac;
		rec[3] = (guint8)(ac >> 8);
		rec[4] = (guint8)cc;
		rec[5] = (guint8)(cc >> 8);
		wr32(rec + 8, g_array_index(attr_start, guint32, i));
		wr32(rec + 12, g_array_index(child_start, guint32, i));
		wr32(rec + 16, cn->text_ref);
		wr32(rec + 20, cn->extra);
		g_byte_array_append(node_buf, rec, sizeof(rec));
	}
	for (guint i = 0; i < ctx->values->len; i++) {
		CValue *v = &g_array_index(ctx->values, CValue, i);
		guint8 rec[DTK_UI_VALUE_RECORD_SIZE];
		memset(rec, 0, sizeof(rec));
		rec[0] = v->kind;
		rec[1] = v->flags;
		wr32(rec + 4, v->raw_ref);
		wr32(rec + 8, v->a);
		wr32(rec + 12, v->b);
		wr64(rec + 16, v->num);
		g_byte_array_append(value_buf, rec, sizeof(rec));
	}
	for (guint i = 0; i < ctx->exprs->len; i++) {
		CExpr *e = &g_array_index(ctx->exprs, CExpr, i);
		guint8 rec[DTK_UI_EXPR_RECORD_SIZE];
		memset(rec, 0, sizeof(rec));
		rec[0] = e->opcode;
		rec[1] = e->flags;
		wr32(rec + 4, e->a);
		wr32(rec + 8, e->b);
		wr32(rec + 12, e->c);
		wr32(rec + 16, e->d);
		wr32(rec + 20, e->arg_start);
		wr32(rec + 24, e->arg_count);
		g_byte_array_append(expr_buf, rec, sizeof(rec));
	}
	for (guint i = 0; i < ctx->expr_args->len; i++)
		append_u32(expr_arg_buf, g_array_index(ctx->expr_args, guint32, i));
	for (guint i = 0; i < ctx->list_items->len; i++)
		append_u32(list_buf, g_array_index(ctx->list_items, guint32, i));

	guint32 offsets[8];
	guint32 sizes[8];
	GByteArray *sections[8] = {
		NULL, /* strings handled separately */
		node_buf, attr_buf, child_buf, value_buf, expr_buf, expr_arg_buf, list_buf,
	};
	guint32 payload_len = 0;
	offsets[0] = DTK_UI_BINARY_HEADER_SIZE;
	sizes[0] = (guint32)ctx->strings->len;
	payload_len += sizes[0];
	for (guint i = 1; i < 8; i++) {
		offsets[i] = DTK_UI_BINARY_HEADER_SIZE + payload_len;
		sizes[i] = sections[i]->len;
		payload_len += sizes[i];
	}
	guint32 total_size = DTK_UI_BINARY_HEADER_SIZE + payload_len;
	GByteArray *payload = g_byte_array_sized_new(payload_len);
	g_byte_array_append(payload, (const guint8 *)ctx->strings->str, sizes[0]);
	for (guint i = 1; i < 8; i++)
		g_byte_array_append(payload, sections[i]->data, sizes[i]);
	guint32 crc = crc32_bytes(payload->data, payload->len);
	guint8 header[DTK_UI_BINARY_HEADER_SIZE];
	memset(header, 0, sizeof(header));
	memcpy(header, DTK_UI_BINARY_MAGIC, 8);
	wr32(header + 8, DTK_UI_BINARY_VERSION);
	wr32(header + 12, DTK_UI_BINARY_HEADER_SIZE);
	wr32(header + 16, total_size);
	wr32(header + 20, crc);
	wr32(header + 24, DTK_UI_BINARY_ENDIAN_TAG);
	wr32(header + 28, 0);
	wr32(header + 32, offsets[0]);
	wr32(header + 36, sizes[0]);
	wr32(header + 40, offsets[1]); /* nodes */
	wr32(header + 44, node_count);
	wr32(header + 48, offsets[2]); /* attrs */
	wr32(header + 52, attr_buf->len / 8);
	wr32(header + 56, offsets[3]); /* children */
	wr32(header + 60, child_buf->len / 4);
	wr32(header + 64, offsets[4]); /* values */
	wr32(header + 68, ctx->values->len);
	wr32(header + 72, offsets[5]); /* exprs */
	wr32(header + 76, ctx->exprs->len);
	wr32(header + 80, offsets[6]); /* expr args */
	wr32(header + 84, ctx->expr_args->len);
	wr32(header + 88, offsets[7]); /* list items */
	wr32(header + 92, ctx->list_items->len);
	wr32(header + 96, 0); /* root node index: interface is emitted first */
	wr32(header + 100, 0);

	GByteArray *out = g_byte_array_sized_new(total_size);
	g_byte_array_append(out, header, sizeof(header));
	g_byte_array_append(out, payload->data, payload->len);
	GBytes *bytes = g_bytes_new_take(g_byte_array_free(out, FALSE), total_size);
	g_byte_array_unref(payload);
	g_byte_array_unref(attr_buf);
	g_byte_array_unref(child_buf);
	g_byte_array_unref(node_buf);
	g_byte_array_unref(value_buf);
	g_byte_array_unref(expr_buf);
	g_byte_array_unref(expr_arg_buf);
	g_byte_array_unref(list_buf);
	g_array_free(attr_start, TRUE);
	g_array_free(attr_count, TRUE);
	g_array_free(child_start, TRUE);
	g_array_free(child_count, TRUE);
	return bytes;
}

GBytes *dtk_ui_compile_xml(const char *data, gsize len, GError **error)
{
	DtkUiNode *root = dtk_ui_parse_xml(data, len, error);
	if (!root)
		return NULL;
	CompileCtx *ctx = compile_ctx_new();
	guint32 root_idx = 0;
	gboolean ok = compile_node(ctx, root, 0, 0, error, &root_idx);
	if (ok && root_idx != 0) {
		/* Interface is always emitted first by compile_node. */
		set_error(error, "internal: unexpected root node index");
		ok = FALSE;
	}
	GBytes *bytes = ok ? compile_serialize(ctx) : NULL;
	compile_ctx_free(ctx);
	dtk_ui_node_free(root);
	return bytes;
}

/* ------------------------------------------------------------------ */
/* Binary loader / validator                                           */
/* ------------------------------------------------------------------ */

struct _DtkUiBinary {
	GBytes *bytes;
	const guint8 *data;
	gsize len;
	const guint8 *strings;
	guint32 strings_size;
	const guint8 *nodes;
	guint32 node_count;
	const guint8 *attrs;
	guint32 attr_count;
	const guint8 *children;
	guint32 child_count;
	const guint8 *values;
	guint32 value_count;
	const guint8 *exprs;
	guint32 expr_count;
	const guint8 *expr_args;
	guint32 expr_arg_count;
	const guint8 *list_items;
	guint32 list_item_count;
	guint32 root_index;
};

static gboolean string_ref_ok(const DtkUiBinary *bin, guint32 ref)
{
	if (!bin->strings || ref >= bin->strings_size)
		return FALSE;
	if (ref != 0 && bin->strings[ref - 1] != '\0')
		return FALSE;
	return memchr(bin->strings + ref, '\0', bin->strings_size - ref) != NULL;
}

static gboolean section_ok(gsize total, guint32 off, guint32 count, guint32 elem,
			   const guint8 **ptr, GError **error, const char *name)
{
	guint64 start = off;
	guint64 end = start + (guint64)count * elem;
	if (start < DTK_UI_BINARY_HEADER_SIZE || start > total || end > total) {
		set_error(error, "invalid compiled GtkBuilder: %s section out of bounds",
			  name);
		return FALSE;
	}
	*ptr = NULL;
	return TRUE;
}

static const char *bin_node_attr(const DtkUiBinary *bin, guint32 node_idx, const char *name)
{
	const guint8 *rec = bin->nodes + (gsize)node_idx * DTK_UI_NODE_RECORD_SIZE;
	guint32 as = rd32(rec + 8);
	guint32 ac = rd32(rec + 12);
	for (guint32 i = 0; i < ac; i++) {
		const guint8 *a = bin->attrs + (gsize)(as + i) * DTK_UI_ATTR_RECORD_SIZE;
		const char *an = (const char *)(bin->strings + rd32(a + 0));
		if (strcmp(an, name) == 0)
			return (const char *)(bin->strings + rd32(a + 4));
	}
	return NULL;
}

static gboolean loader_attr_allowed(guint32 tag, const char *name)
{
	return attr_allowed(tag, name);
}

static gboolean validate_node_tree(const DtkUiBinary *bin, guint32 idx, guint32 depth,
				   guint8 *state, guint32 *visited, GError **error)
{
	if (idx >= bin->node_count) {
		set_error(error, "invalid compiled GtkBuilder: node index out of range");
		return FALSE;
	}
	if (state[idx] != 0) {
		set_error(error, "invalid compiled GtkBuilder: cyclic or shared node reference");
		return FALSE;
	}
	if (depth > DTK_UI_MAX_DEPTH) {
		set_error(error, "invalid compiled GtkBuilder: node nesting too deep");
		return FALSE;
	}
	state[idx] = 1;
	(*visited)++;
	const guint8 *rec = bin->nodes + (gsize)idx * DTK_UI_NODE_RECORD_SIZE;
	guint32 tag = rec[0];
	guint32 flags = rec[1];
	guint32 attr_count = rd16(rec + 2);
	guint32 child_count = rd16(rec + 4);
	guint32 attr_start = rd32(rec + 8);
	guint32 child_start = rd32(rec + 12);
	guint32 text_ref = rd32(rec + 16);
	guint32 extra = rd32(rec + 20);
	if (tag == DTK_UI_NODE_INVALID || tag >= DTK_UI_NODE_TAG_COUNT) {
		set_error(error, "invalid compiled GtkBuilder: unknown node tag %u", tag);
		return FALSE;
	}
	if (flags != 0 || rd16(rec + 6) != 0) {
		set_error(error, "invalid compiled GtkBuilder: non-zero node flags");
		return FALSE;
	}
	if ((guint64)attr_start + attr_count > bin->attr_count) {
		set_error(error, "invalid compiled GtkBuilder: attribute range out of bounds");
		return FALSE;
	}
	if ((guint64)child_start + child_count > bin->child_count) {
		set_error(error, "invalid compiled GtkBuilder: child range out of bounds");
		return FALSE;
	}
	if (!string_ref_ok(bin, text_ref)) {
		set_error(error, "invalid compiled GtkBuilder: invalid node text string reference");
		return FALSE;
	}
	for (guint32 i = 0; i < attr_count; i++) {
		const guint8 *a = bin->attrs + (gsize)(attr_start + i) * DTK_UI_ATTR_RECORD_SIZE;
		guint32 nr = rd32(a + 0);
		guint32 vr = rd32(a + 4);
		if (!string_ref_ok(bin, nr) || !string_ref_ok(bin, vr)) {
			set_error(error, "invalid compiled GtkBuilder: invalid attribute string reference");
			return FALSE;
		}
		const char *an = (const char *)(bin->strings + nr);
		if (!loader_attr_allowed(tag, an)) {
			set_error(error, "invalid compiled GtkBuilder: unsupported attribute '%s'",
				  an);
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_OBJECT) {
		const char *cls = bin_node_attr(bin, idx, "class");
		if (!cls || !*cls) {
			set_error(error, "invalid compiled GtkBuilder: <object> without class");
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_TEMPLATE) {
		const char *cls = bin_node_attr(bin, idx, "class");
		if (!cls || !*cls) {
			set_error(error, "invalid compiled GtkBuilder: <template> without class");
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_PROPERTY || tag == DTK_UI_NODE_BINDING ||
	    tag == DTK_UI_NODE_CLASS || tag == DTK_UI_NODE_ATTRIBUTE ||
	    tag == DTK_UI_NODE_RELATION || tag == DTK_UI_NODE_STATE ||
	    tag == DTK_UI_NODE_WIDGET) {
		const char *name = bin_node_attr(bin, idx, "name");
		if (!name || !*name) {
			set_error(error, "invalid compiled GtkBuilder: <%s> without name",
				  dtk_ui_node_tag_name(tag));
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_SIGNAL) {
		const char *name = bin_node_attr(bin, idx, "name");
		const char *handler = bin_node_attr(bin, idx, "handler");
		if (!name || !*name || !handler || !*handler) {
			set_error(error, "invalid compiled GtkBuilder: <signal> missing name/handler");
			return FALSE;
		}
	}
	if (tag == DTK_UI_NODE_PROPERTY) {
		if (extra >= bin->value_count) {
			set_error(error, "invalid compiled GtkBuilder: property value index out of range");
			return FALSE;
		}
	} else if (tag == DTK_UI_NODE_BINDING) {
		if (extra >= bin->expr_count) {
			set_error(error, "invalid compiled GtkBuilder: binding expression index out of range");
			return FALSE;
		}
	} else if (extra != DTK_UI_INDEX_NONE) {
		set_error(error, "invalid compiled GtkBuilder: unexpected node extra field");
		return FALSE;
	}
	if (tag == DTK_UI_NODE_CHILD && child_count != 1) {
		set_error(error, "invalid compiled GtkBuilder: <child> must contain one object");
		return FALSE;
	}
	for (guint32 i = 0; i < child_count; i++) {
		guint32 cidx = rd32(bin->children + (gsize)(child_start + i) * 4);
		if (cidx >= bin->node_count) {
			set_error(error, "invalid compiled GtkBuilder: child node index out of range");
			return FALSE;
		}
		const guint8 *crec = bin->nodes + (gsize)cidx * DTK_UI_NODE_RECORD_SIZE;
		guint32 ctag = crec[0];
		if (!tag_allowed_child(tag, ctag)) {
			set_error(error, "invalid compiled GtkBuilder: invalid child <%s> inside <%s>",
				  ctag >= DTK_UI_NODE_TAG_COUNT ? "?" :
								       dtk_ui_node_tag_name(ctag),
				  dtk_ui_node_tag_name(tag));
			return FALSE;
		}
		if (!validate_node_tree(bin, cidx, depth + 1, state, visited, error))
			return FALSE;
	}
	state[idx] = 2;
	return TRUE;
}

static gboolean validate_value_record(const DtkUiBinary *bin, guint32 idx, GError **error)
{
	const guint8 *rec = bin->values + (gsize)idx * DTK_UI_VALUE_RECORD_SIZE;
	guint8 kind = rec[0];
	guint8 flags = rec[1];
	guint16 reserved = rd16(rec + 2);
	guint32 raw_ref = rd32(rec + 4);
	guint32 a = rd32(rec + 8);
	guint32 b = rd32(rec + 12);
	if (kind >= DTK_UI_VALUE_KIND_COUNT) {
		set_error(error, "invalid compiled GtkBuilder: bad value kind %u", kind);
		return FALSE;
	}
	if (reserved != 0 || (flags & ~0x03u) != 0) {
		set_error(error, "invalid compiled GtkBuilder: invalid value flags/reserved field");
		return FALSE;
	}
	if (!string_ref_ok(bin, raw_ref)) {
		set_error(error, "invalid compiled GtkBuilder: invalid value raw string reference");
		return FALSE;
	}
	switch (kind) {
	case DTK_UI_VALUE_ENUM:
		if (!string_ref_ok(bin, a)) {
			set_error(error, "invalid compiled GtkBuilder: invalid enum word reference");
			return FALSE;
		}
		break;
	case DTK_UI_VALUE_STRING_LIST:
		if ((guint64)a + b > bin->list_item_count) {
			set_error(error, "invalid compiled GtkBuilder: string list range out of bounds");
			return FALSE;
		}
		break;
	case DTK_UI_VALUE_EXPRESSION:
		if (a >= bin->expr_count) {
			set_error(error, "invalid compiled GtkBuilder: expression value index out of range");
			return FALSE;
		}
		break;
	default:
		break;
	}
	(void)flags;
	return TRUE;
}

static gboolean validate_expressions(const DtkUiBinary *bin, GError **error)
{
	if (bin->expr_count > DTK_UI_MAX_EXPR_NODES) {
		set_error(error, "invalid compiled GtkBuilder: too many expressions");
		return FALSE;
	}
	if (bin->expr_arg_count > DTK_UI_MAX_EXPR_ARGS) {
		set_error(error, "invalid compiled GtkBuilder: too many expression arguments");
		return FALSE;
	}
	for (guint32 i = 0; i < bin->expr_arg_count; i++) {
		guint32 arg = rd32(bin->expr_args + (gsize)i * 4);
		if (arg >= bin->expr_count) {
			set_error(error, "invalid compiled GtkBuilder: expression argument out of range");
			return FALSE;
		}
	}
	GArray *depths = g_array_new(FALSE, TRUE, sizeof(guint16));
	for (guint32 i = 0; i < bin->expr_count; i++) {
		const guint8 *rec = bin->exprs + (gsize)i * DTK_UI_EXPR_RECORD_SIZE;
		guint8 opcode = rec[0];
		guint8 flags = rec[1];
		guint32 a = rd32(rec + 4);
		guint32 b = rd32(rec + 8);
		guint32 c = rd32(rec + 12);
		guint32 d = rd32(rec + 16);
		guint32 arg_start = rd32(rec + 20);
		guint32 arg_count = rd32(rec + 24);
		guint32 reserved = rd32(rec + 28);
		if (flags != 0 || reserved != 0) {
			set_error(error, "invalid compiled GtkBuilder: non-zero expression flags");
			g_array_free(depths, TRUE);
			return FALSE;
		}
		if (opcode < DTK_UI_EXPR_CONSTANT || opcode > DTK_UI_EXPR_CLOSURE) {
			set_error(error, "invalid compiled GtkBuilder: bad expression opcode %u",
				  opcode);
			g_array_free(depths, TRUE);
			return FALSE;
		}
		guint32 max_depth = 0;
		if (opcode == DTK_UI_EXPR_CONSTANT) {
			if (!string_ref_ok(bin, a) || !string_ref_ok(bin, b) ||
			    arg_count != 0 || arg_start != 0 || c != 0 || d != 0) {
				set_error(error, "invalid compiled GtkBuilder: malformed constant expression");
				g_array_free(depths, TRUE);
				return FALSE;
			}
		} else if (opcode == DTK_UI_EXPR_LOOKUP) {
			if (!string_ref_ok(bin, a) || !string_ref_ok(bin, b) ||
			    !string_ref_ok(bin, d) || arg_count != 0 || arg_start != 0) {
				set_error(error, "invalid compiled GtkBuilder: malformed lookup expression");
				g_array_free(depths, TRUE);
				return FALSE;
			}
			if (c != DTK_UI_INDEX_NONE) {
				if (c >= i) {
					set_error(error, "invalid compiled GtkBuilder: lookup expression is not acyclic");
					g_array_free(depths, TRUE);
					return FALSE;
				}
				max_depth = g_array_index(depths, guint16, c);
			}
		} else {
			if (!string_ref_ok(bin, a) || !string_ref_ok(bin, b) ||
			    c != 0 || d != 0 ||
			    arg_count > DTK_UI_MAX_EXPR_PARAMS ||
			    (guint64)arg_start + arg_count > bin->expr_arg_count) {
				set_error(error, "invalid compiled GtkBuilder: malformed closure expression");
				g_array_free(depths, TRUE);
				return FALSE;
			}
			for (guint32 j = 0; j < arg_count; j++) {
				guint32 arg = rd32(bin->expr_args +
						   (gsize)(arg_start + j) * 4);
				if (arg >= i) {
					set_error(error, "invalid compiled GtkBuilder: closure expression is not acyclic");
					g_array_free(depths, TRUE);
					return FALSE;
				}
				guint16 ad = g_array_index(depths, guint16, arg);
				if (ad > max_depth)
					max_depth = ad;
			}
		}
		guint32 depth = max_depth + 1;
		if (depth > DTK_UI_MAX_EXPR_DEPTH) {
			set_error(error, "invalid compiled GtkBuilder: expression depth too large");
			g_array_free(depths, TRUE);
			return FALSE;
		}
		guint16 d16 = (guint16)depth;
		g_array_append_val(depths, d16);
	}
	g_array_free(depths, TRUE);
	return TRUE;
}

DtkUiBinary *dtk_ui_binary_load(GBytes *bytes, GError **error)
{
	if (!bytes) {
		set_error(error, "invalid compiled GtkBuilder: no data");
		return NULL;
	}
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	if (!data || len < DTK_UI_BINARY_HEADER_SIZE) {
		set_error(error, "invalid compiled GtkBuilder: truncated header");
		return NULL;
	}
	if (memcmp(data, DTK_UI_BINARY_MAGIC, 8) != 0) {
		set_error(error, "invalid compiled GtkBuilder: bad magic");
		return NULL;
	}
	if (rd32(data + 8) != DTK_UI_BINARY_VERSION) {
		set_error(error, "invalid compiled GtkBuilder: unsupported version %u",
			  rd32(data + 8));
		return NULL;
	}
	if (rd32(data + 12) != DTK_UI_BINARY_HEADER_SIZE) {
		set_error(error, "invalid compiled GtkBuilder: bad header size");
		return NULL;
	}
	if (rd32(data + 24) != DTK_UI_BINARY_ENDIAN_TAG) {
		set_error(error, "invalid compiled GtkBuilder: bad endian tag");
		return NULL;
	}
	if (rd32(data + 28) != 0) {
		set_error(error, "invalid compiled GtkBuilder: unsupported flags");
		return NULL;
	}
	if (len > G_MAXUINT32 || rd32(data + 16) != len) {
		set_error(error, "invalid compiled GtkBuilder: size mismatch");
		return NULL;
	}
	guint32 crc = rd32(data + 20);
	if (crc != crc32_bytes(data + DTK_UI_BINARY_HEADER_SIZE,
			       len - DTK_UI_BINARY_HEADER_SIZE)) {
		set_error(error, "invalid compiled GtkBuilder: CRC mismatch");
		return NULL;
	}
	for (gsize i = 100; i < DTK_UI_BINARY_HEADER_SIZE; i++) {
		if (data[i] != 0) {
			set_error(error, "invalid compiled GtkBuilder: non-zero reserved header");
			return NULL;
		}
	}
	DtkUiBinary *bin = g_new0(DtkUiBinary, 1);
	bin->bytes = g_bytes_ref(bytes);
	bin->data = data;
	bin->len = len;
	bin->strings_size = rd32(data + 36);
	bin->node_count = rd32(data + 44);
	bin->attr_count = rd32(data + 52);
	bin->child_count = rd32(data + 60);
	bin->value_count = rd32(data + 68);
	bin->expr_count = rd32(data + 76);
	bin->expr_arg_count = rd32(data + 84);
	bin->list_item_count = rd32(data + 92);
	bin->root_index = rd32(data + 96);
	const guint8 *ptr = NULL;
	gboolean ok =
		section_ok(len, rd32(data + 32), bin->strings_size, 1, &ptr, error,
			   "strings") &&
		section_ok(len, rd32(data + 40), bin->node_count,
			   DTK_UI_NODE_RECORD_SIZE, &ptr, error, "nodes") &&
		section_ok(len, rd32(data + 48), bin->attr_count,
			   DTK_UI_ATTR_RECORD_SIZE, &ptr, error, "attributes") &&
		section_ok(len, rd32(data + 56), bin->child_count, 4, &ptr, error,
			   "children") &&
		section_ok(len, rd32(data + 64), bin->value_count,
			   DTK_UI_VALUE_RECORD_SIZE, &ptr, error, "values") &&
		section_ok(len, rd32(data + 72), bin->expr_count,
			   DTK_UI_EXPR_RECORD_SIZE, &ptr, error, "expressions") &&
		section_ok(len, rd32(data + 80), bin->expr_arg_count, 4, &ptr, error,
			   "expression arguments") &&
		section_ok(len, rd32(data + 88), bin->list_item_count, 4, &ptr, error,
			   "string list items");
	if (!ok) {
		dtk_ui_binary_free(bin);
		return NULL;
	}
	{
		struct {
			guint32 off;
			guint32 count;
			guint32 elem;
		} secs[] = {
			{ rd32(data + 32), bin->strings_size, 1 },
			{ rd32(data + 40), bin->node_count, DTK_UI_NODE_RECORD_SIZE },
			{ rd32(data + 48), bin->attr_count, DTK_UI_ATTR_RECORD_SIZE },
			{ rd32(data + 56), bin->child_count, 4 },
			{ rd32(data + 64), bin->value_count, DTK_UI_VALUE_RECORD_SIZE },
			{ rd32(data + 72), bin->expr_count, DTK_UI_EXPR_RECORD_SIZE },
			{ rd32(data + 80), bin->expr_arg_count, 4 },
			{ rd32(data + 88), bin->list_item_count, 4 },
		};
		for (gsize i = 0; i < G_N_ELEMENTS(secs); i++) {
			if (!secs[i].count)
				continue;
			guint64 a0 = secs[i].off;
			guint64 a1 = a0 + (guint64)secs[i].count * secs[i].elem;
			for (gsize j = i + 1; j < G_N_ELEMENTS(secs); j++) {
				if (!secs[j].count)
					continue;
				guint64 b0 = secs[j].off;
				guint64 b1 = b0 + (guint64)secs[j].count * secs[j].elem;
				if (a0 < b1 && b0 < a1) {
					set_error(error, "invalid compiled GtkBuilder: overlapping sections");
					dtk_ui_binary_free(bin);
					return NULL;
				}
			}
		}
	}
	bin->strings = data + rd32(data + 32);
	bin->nodes = data + rd32(data + 40);
	bin->attrs = data + rd32(data + 48);
	bin->children = data + rd32(data + 56);
	bin->values = data + rd32(data + 64);
	bin->exprs = data + rd32(data + 72);
	bin->expr_args = data + rd32(data + 80);
	bin->list_items = data + rd32(data + 88);
	if (bin->strings_size == 0 || bin->strings[0] != '\0') {
		set_error(error, "invalid compiled GtkBuilder: malformed string pool");
		dtk_ui_binary_free(bin);
		return NULL;
	}
	if (bin->node_count == 0 || bin->node_count > DTK_UI_MAX_NODES ||
	    bin->root_index >= bin->node_count) {
		set_error(error, "invalid compiled GtkBuilder: invalid root node");
		dtk_ui_binary_free(bin);
		return NULL;
	}
	for (guint32 i = 0; i < bin->attr_count && ok; i++) {
		const guint8 *a = bin->attrs + (gsize)i * DTK_UI_ATTR_RECORD_SIZE;
		if (!string_ref_ok(bin, rd32(a)) || !string_ref_ok(bin, rd32(a + 4))) {
			set_error(error, "invalid compiled GtkBuilder: invalid attribute reference");
			ok = FALSE;
		}
	}
	for (guint32 i = 0; i < bin->list_item_count && ok; i++) {
		if (!string_ref_ok(bin, rd32(bin->list_items + (gsize)i * 4))) {
			set_error(error, "invalid compiled GtkBuilder: invalid string list reference");
			ok = FALSE;
		}
	}
	for (guint32 i = 0; i < bin->value_count && ok; i++) {
		if (!validate_value_record(bin, i, error))
			ok = FALSE;
	}
	if (ok && !validate_expressions(bin, error))
		ok = FALSE;
	if (ok) {
		guint8 *state = g_new0(guint8, bin->node_count);
		guint32 visited = 0;
		ok = validate_node_tree(bin, bin->root_index, 0, state, &visited, error);
		if (ok && visited != bin->node_count) {
			set_error(error, "invalid compiled GtkBuilder: unreachable nodes");
			ok = FALSE;
		}
		g_free(state);
	}
	if (ok) {
		const guint8 *root_rec =
			bin->nodes + (gsize)bin->root_index * DTK_UI_NODE_RECORD_SIZE;
		if (root_rec[0] != DTK_UI_NODE_INTERFACE) {
			set_error(error, "invalid compiled GtkBuilder: root is not <interface>");
			ok = FALSE;
		}
	}
	if (!ok) {
		dtk_ui_binary_free(bin);
		return NULL;
	}
	return bin;
}

void dtk_ui_binary_free(DtkUiBinary *bin)
{
	if (!bin)
		return;
	g_clear_pointer(&bin->bytes, g_bytes_unref);
	g_free(bin);
}

static DtkUiNode *decode_node(const DtkUiBinary *bin, guint32 idx, GError **error)
{
	if (idx >= bin->node_count) {
		set_error(error, "invalid compiled GtkBuilder: node index out of range");
		return NULL;
	}
	const guint8 *rec = bin->nodes + (gsize)idx * DTK_UI_NODE_RECORD_SIZE;
	guint32 tag = rec[0];
	guint32 attr_start = rd32(rec + 8);
	guint32 attr_count = rd16(rec + 2);
	guint32 child_start = rd32(rec + 12);
	guint32 child_count = rd16(rec + 4);
	guint32 text_ref = rd32(rec + 16);
	guint32 extra = rd32(rec + 20);
	DtkUiNode *node = g_new0(DtkUiNode, 1);
	node->tag = tag;
	node->name = dtk_ui_node_tag_name(tag);
	node->borrowed_strings = TRUE;
	node->bin = bin;
	node->text = (const char *)(bin->strings + text_ref);
	if (attr_count) {
		node->attr_names = g_new0(char *, attr_count + 1);
		node->attr_values = g_new0(char *, attr_count + 1);
		for (guint32 i = 0; i < attr_count; i++) {
			const guint8 *a =
				bin->attrs + (gsize)(attr_start + i) * DTK_UI_ATTR_RECORD_SIZE;
			node->attr_names[i] = (char *)(bin->strings + rd32(a + 0));
			node->attr_values[i] = (char *)(bin->strings + rd32(a + 4));
		}
	}
	if (child_count > 0 || tag == DTK_UI_NODE_INTERFACE)
		node->children =
			g_ptr_array_new_with_free_func((GDestroyNotify)dtk_ui_node_free);
	for (guint32 i = 0; i < child_count; i++) {
		guint32 cidx = rd32(bin->children + (gsize)(child_start + i) * 4);
		DtkUiNode *child = decode_node(bin, cidx, error);
		if (!child) {
			dtk_ui_node_free(node);
			return NULL;
		}
		g_ptr_array_add(node->children, child);
	}
	node->prop_index = tag == DTK_UI_NODE_PROPERTY ? extra : DTK_UI_INDEX_NONE;
	node->expr_index = tag == DTK_UI_NODE_BINDING ? extra : DTK_UI_INDEX_NONE;
	return node;
}

DtkUiNode *dtk_ui_binary_to_tree(const DtkUiBinary *bin, GError **error)
{
	if (!bin) {
		set_error(error, "invalid compiled GtkBuilder: no binary");
		return NULL;
	}
	return decode_node(bin, bin->root_index, error);
}

/* ------------------------------------------------------------------ */
/* Validated binary accessors                                          */
/* ------------------------------------------------------------------ */

guint32 dtk_ui_binary_node_count(const DtkUiBinary *bin)
{
	return bin ? bin->node_count : 0;
}

guint32 dtk_ui_binary_value_count(const DtkUiBinary *bin)
{
	return bin ? bin->value_count : 0;
}

guint32 dtk_ui_binary_expr_count(const DtkUiBinary *bin)
{
	return bin ? bin->expr_count : 0;
}

guint32 dtk_ui_binary_root_index(const DtkUiBinary *bin)
{
	return bin ? bin->root_index : DTK_UI_INDEX_NONE;
}

const char *dtk_ui_binary_string(const DtkUiBinary *bin, guint32 ref)
{
	if (!bin || !bin->strings || ref >= bin->strings_size)
		return "";
	return (const char *)(bin->strings + ref);
}

gboolean dtk_ui_binary_value_info(const DtkUiBinary *bin, guint32 idx, DtkUiValueInfo *out)
{
	if (!bin || !out || idx >= bin->value_count)
		return FALSE;
	const guint8 *rec = bin->values + (gsize)idx * DTK_UI_VALUE_RECORD_SIZE;
	memset(out, 0, sizeof(*out));
	out->kind = rec[0];
	out->flags = rec[1];
	out->raw_ref = rd32(rec + 4);
	out->raw = dtk_ui_binary_string(bin, out->raw_ref);
	out->a = rd32(rec + 8);
	out->b = rd32(rec + 12);
	out->num = rd64(rec + 16);
	if (out->kind == DTK_UI_VALUE_ENUM)
		out->s_a = dtk_ui_binary_string(bin, out->a);
	return TRUE;
}

gboolean dtk_ui_binary_value_list_item(const DtkUiBinary *bin, const DtkUiValueInfo *value,
				       guint32 i, const char **out)
{
	if (!bin || !value || !out || value->kind != DTK_UI_VALUE_STRING_LIST ||
	    i >= value->b)
		return FALSE;
	guint32 pos = value->a + i;
	if (pos >= bin->list_item_count)
		return FALSE;
	guint32 ref = rd32(bin->list_items + (gsize)pos * 4);
	*out = dtk_ui_binary_string(bin, ref);
	return TRUE;
}

gboolean dtk_ui_binary_expr_info(const DtkUiBinary *bin, guint32 idx, DtkUiExprInfo *out)
{
	if (!bin || !out || idx >= bin->expr_count)
		return FALSE;
	const guint8 *rec = bin->exprs + (gsize)idx * DTK_UI_EXPR_RECORD_SIZE;
	memset(out, 0, sizeof(*out));
	out->opcode = rec[0];
	out->flags = rec[1];
	guint32 a = rd32(rec + 4);
	guint32 b = rd32(rec + 8);
	out->c = rd32(rec + 12);
	guint32 d = rd32(rec + 16);
	out->arg_start = rd32(rec + 20);
	out->arg_count = rd32(rec + 24);
	out->a = dtk_ui_binary_string(bin, a);
	out->b = dtk_ui_binary_string(bin, b);
	out->d = (out->opcode == DTK_UI_EXPR_LOOKUP) ? dtk_ui_binary_string(bin, d) : "";
	return TRUE;
}

guint32 dtk_ui_binary_expr_arg(const DtkUiBinary *bin, guint32 arg_idx)
{
	if (!bin || arg_idx >= bin->expr_arg_count)
		return DTK_UI_INDEX_NONE;
	return rd32(bin->expr_args + (gsize)arg_idx * 4);
}

/* ------------------------------------------------------------------ */
/* Canonical binary -> XML serializer                                  */
/* ------------------------------------------------------------------ */

static void xml_append_escaped(GString *out, const char *s, gboolean attr)
{
	if (!s)
		return;
	for (const char *p = s; *p; p++) {
		switch (*p) {
		case '&': g_string_append(out, "&amp;"); break;
		case '<': g_string_append(out, "&lt;"); break;
		case '>': g_string_append(out, "&gt;"); break;
		case '"':
			if (attr)
				g_string_append(out, "&quot;");
			else
				g_string_append_c(out, '"');
			break;
		default: g_string_append_c(out, *p); break;
		}
	}
}

static void xml_append_indent(GString *out, guint depth)
{
	for (guint i = 0; i < depth; i++)
		g_string_append(out, "  ");
}

typedef struct {
	const char *name;
	const char *value;
} BinAttr;

static int bin_attr_compare(const void *pa, const void *pb)
{
	const BinAttr *a = pa;
	const BinAttr *b = pb;
	return strcmp(a->name, b->name);
}

static void serialize_expr(GString *out, const DtkUiBinary *bin, guint32 idx, guint depth);

static void serialize_node(GString *out, const DtkUiBinary *bin, guint32 idx, guint depth)
{
	const guint8 *rec = bin->nodes + (gsize)idx * DTK_UI_NODE_RECORD_SIZE;
	guint32 tag = rec[0];
	guint32 attr_start = rd32(rec + 8);
	guint32 attr_count = rd16(rec + 2);
	guint32 child_start = rd32(rec + 12);
	guint32 child_count = rd16(rec + 4);
	guint32 text_ref = rd32(rec + 16);
	guint32 extra = rd32(rec + 20);
	const char *tag_name = dtk_ui_node_tag_name(tag);
	BinAttr *attrs = attr_count ? g_new(BinAttr, attr_count) : NULL;
	for (guint32 i = 0; i < attr_count; i++) {
		const guint8 *a =
			bin->attrs + (gsize)(attr_start + i) * DTK_UI_ATTR_RECORD_SIZE;
		attrs[i].name = dtk_ui_binary_string(bin, rd32(a + 0));
		attrs[i].value = dtk_ui_binary_string(bin, rd32(a + 4));
	}
	if (attr_count > 1)
		qsort(attrs, attr_count, sizeof(BinAttr), bin_attr_compare);
	xml_append_indent(out, depth);
	g_string_append_printf(out, "<%s", tag_name);
	for (guint32 i = 0; i < attr_count; i++) {
		g_string_append_printf(out, " %s=\"", attrs[i].name);
		xml_append_escaped(out, attrs[i].value, TRUE);
		g_string_append_c(out, '"');
	}
	g_free(attrs);

	if (tag == DTK_UI_NODE_PROPERTY) {
		DtkUiValueInfo v;
		if (!dtk_ui_binary_value_info(bin, extra, &v))
			memset(&v, 0, sizeof(v));
		if (v.kind == DTK_UI_VALUE_EXPRESSION) {
			g_string_append(out, ">\n");
			serialize_expr(out, bin, v.a, depth + 1);
			xml_append_indent(out, depth);
			g_string_append(out, "</property>\n");
			return;
		}
		if (child_count > 0) {
			g_string_append(out, ">\n");
			for (guint32 i = 0; i < child_count; i++) {
				guint32 cidx =
					rd32(bin->children + (gsize)(child_start + i) * 4);
				serialize_node(out, bin, cidx, depth + 1);
			}
			xml_append_indent(out, depth);
			g_string_append(out, "</property>\n");
			return;
		}
		const char *raw = v.raw ? v.raw : "";
		if (*raw) {
			g_string_append_c(out, '>');
			xml_append_escaped(out, raw, FALSE);
			g_string_append(out, "</property>\n");
		} else {
			g_string_append(out, "/>\n");
		}
		return;
	}
	if (tag == DTK_UI_NODE_BINDING) {
		g_string_append(out, ">\n");
		serialize_expr(out, bin, extra, depth + 1);
		xml_append_indent(out, depth);
		g_string_append(out, "</binding>\n");
		return;
	}
	if (child_count > 0) {
		g_string_append(out, ">\n");
		for (guint32 i = 0; i < child_count; i++) {
			guint32 cidx = rd32(bin->children + (gsize)(child_start + i) * 4);
			serialize_node(out, bin, cidx, depth + 1);
		}
		xml_append_indent(out, depth);
		g_string_append_printf(out, "</%s>\n", tag_name);
		return;
	}
	const char *text = dtk_ui_binary_string(bin, text_ref);
	if (text && *text) {
		g_string_append_c(out, '>');
		xml_append_escaped(out, text, FALSE);
		g_string_append_printf(out, "</%s>\n", tag_name);
	} else {
		g_string_append(out, "/>\n");
	}
}

static void serialize_expr(GString *out, const DtkUiBinary *bin, guint32 idx, guint depth)
{
	const guint8 *rec = bin->exprs + (gsize)idx * DTK_UI_EXPR_RECORD_SIZE;
	guint8 opcode = rec[0];
	guint32 a = rd32(rec + 4);
	guint32 b = rd32(rec + 8);
	guint32 c = rd32(rec + 12);
	guint32 d = rd32(rec + 16);
	guint32 arg_start = rd32(rec + 20);
	guint32 arg_count = rd32(rec + 24);
	xml_append_indent(out, depth);
	if (opcode == DTK_UI_EXPR_CONSTANT) {
		const char *type = dtk_ui_binary_string(bin, a);
		const char *text = dtk_ui_binary_string(bin, b);
		g_string_append(out, "<constant");
		if (*type) {
			g_string_append(out, " type=\"");
			xml_append_escaped(out, type, TRUE);
			g_string_append_c(out, '"');
		}
		if (*text) {
			g_string_append_c(out, '>');
			xml_append_escaped(out, text, FALSE);
			g_string_append(out, "</constant>\n");
		} else {
			g_string_append(out, "/>\n");
		}
		return;
	}
	if (opcode == DTK_UI_EXPR_LOOKUP) {
		const char *name = dtk_ui_binary_string(bin, a);
		const char *type = dtk_ui_binary_string(bin, b);
		const char *fallback = dtk_ui_binary_string(bin, d);
		g_string_append(out, "<lookup name=\"");
		xml_append_escaped(out, name, TRUE);
		g_string_append_c(out, '"');
		if (*type) {
			g_string_append(out, " type=\"");
			xml_append_escaped(out, type, TRUE);
			g_string_append_c(out, '"');
		}
		if (c != DTK_UI_INDEX_NONE) {
			g_string_append(out, ">\n");
			serialize_expr(out, bin, c, depth + 1);
			xml_append_indent(out, depth);
			g_string_append(out, "</lookup>\n");
		} else if (*fallback) {
			g_string_append_c(out, '>');
			xml_append_escaped(out, fallback, FALSE);
			g_string_append(out, "</lookup>\n");
		} else {
			g_string_append(out, "/>\n");
		}
		return;
	}
	const char *fn = dtk_ui_binary_string(bin, a);
	const char *type = dtk_ui_binary_string(bin, b);
	g_string_append(out, "<closure function=\"");
	xml_append_escaped(out, fn, TRUE);
	g_string_append(out, "\" type=\"");
	xml_append_escaped(out, type, TRUE);
	g_string_append_c(out, '"');
	if (arg_count > 0) {
		g_string_append(out, ">\n");
		for (guint32 i = 0; i < arg_count; i++) {
			guint32 arg = rd32(bin->expr_args + (gsize)(arg_start + i) * 4);
			serialize_expr(out, bin, arg, depth + 1);
		}
		xml_append_indent(out, depth);
		g_string_append(out, "</closure>\n");
	} else {
		g_string_append(out, "/>\n");
	}
}

char *dtk_ui_binary_to_xml(const DtkUiBinary *bin)
{
	if (!bin)
		return NULL;
	GString *out = g_string_new("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
	serialize_node(out, bin, bin->root_index, 0);
	return g_string_free(out, FALSE);
}
