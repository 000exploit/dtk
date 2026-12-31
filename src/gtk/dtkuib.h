/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Compiled binary GtkBuilder representation (.dtkui) shared by the host
 * compiler, the runtime loader and the canonical XML serializer.
 *
 * This header only depends on GLib so the build-time tool can be compiled
 * without the GTK/GDK libraries.
 */
#ifndef DTK_UI_BINARY_PRIVATE_H
#define DTK_UI_BINARY_PRIVATE_H

#include <glib.h>

G_BEGIN_DECLS

#define DTK_UI_BINARY_MAGIC "DTKUIB01"
#define DTK_UI_BINARY_VERSION 1u
#define DTK_UI_BINARY_HEADER_SIZE 128u
#define DTK_UI_BINARY_ENDIAN_TAG 0x01020304u
#define DTK_UI_INDEX_NONE 0xffffffffu

#define DTK_UI_NODE_RECORD_SIZE 24u
#define DTK_UI_ATTR_RECORD_SIZE 8u
#define DTK_UI_VALUE_RECORD_SIZE 24u
#define DTK_UI_EXPR_RECORD_SIZE 32u

#define DTK_UI_MAX_NODES 1000000u
#define DTK_UI_MAX_DEPTH 256u
#define DTK_UI_MAX_EXPR_NODES 65536u
#define DTK_UI_MAX_EXPR_DEPTH 64u
#define DTK_UI_MAX_EXPR_ARGS 65536u
#define DTK_UI_MAX_EXPR_PARAMS 1024u

typedef enum {
	DTK_UI_NODE_INVALID = 0,
	DTK_UI_NODE_INTERFACE,
	DTK_UI_NODE_TEMPLATE,
	DTK_UI_NODE_OBJECT,
	DTK_UI_NODE_PROPERTY,
	DTK_UI_NODE_CHILD,
	DTK_UI_NODE_SIGNAL,
	DTK_UI_NODE_STYLE,
	DTK_UI_NODE_CLASS,
	DTK_UI_NODE_BINDING,
	DTK_UI_NODE_LAYOUT,
	DTK_UI_NODE_ITEMS,
	DTK_UI_NODE_ITEM,
	DTK_UI_NODE_MENU,
	DTK_UI_NODE_SECTION,
	DTK_UI_NODE_SUBMENU,
	DTK_UI_NODE_ATTRIBUTE,
	DTK_UI_NODE_CONDITION,
	DTK_UI_NODE_SETTER,
	DTK_UI_NODE_ACCESSIBILITY,
	DTK_UI_NODE_RESPONSES,
	DTK_UI_NODE_RESPONSE,
	DTK_UI_NODE_RELATION,
	DTK_UI_NODE_STATE,
	DTK_UI_NODE_WIDGETS,
	DTK_UI_NODE_WIDGET,
	DTK_UI_NODE_ATTRIBUTES,
	DTK_UI_NODE_TAG_COUNT
} DtkUiNodeTag;

typedef enum {
	DTK_UI_VALUE_RAW = 0,
	DTK_UI_VALUE_STRING,
	DTK_UI_VALUE_BOOL,
	DTK_UI_VALUE_INT,
	DTK_UI_VALUE_UINT,
	DTK_UI_VALUE_INT64,
	DTK_UI_VALUE_UINT64,
	DTK_UI_VALUE_DOUBLE,
	DTK_UI_VALUE_FLOAT,
	DTK_UI_VALUE_ENUM,
	DTK_UI_VALUE_FLAGS,
	DTK_UI_VALUE_STRING_LIST,
	DTK_UI_VALUE_OBJECT_REF,
	DTK_UI_VALUE_IDREF,
	DTK_UI_VALUE_EXPRESSION,
	DTK_UI_VALUE_BOXED_COLOR,
	DTK_UI_VALUE_KIND_COUNT
} DtkUiValueKind;

#define DTK_UI_VALUE_FLAG_ENUM_HINT (1u << 0)
#define DTK_UI_VALUE_FLAG_FLAGS_HINT (1u << 1)

typedef enum {
	DTK_UI_EXPR_CONSTANT = 1,
	DTK_UI_EXPR_LOOKUP,
	DTK_UI_EXPR_CLOSURE
} DtkUiExprOpcode;

typedef struct _DtkUiBinary DtkUiBinary;

typedef struct _DtkUiNode DtkUiNode;
struct _DtkUiNode {
	guint32 tag;
	const char *name;
	char **attr_names;
	char **attr_values;
	const char *text;
	GPtrArray *children; /* DtkUiNode* */
	gboolean borrowed_strings;
	const DtkUiBinary *bin; /* borrowed, non-NULL for binary nodes */
	guint32 prop_index;     /* value record index for property nodes */
	guint32 expr_index;     /* expression root index for binding nodes */
};

typedef struct {
	guint8 kind;
	guint8 flags;
	guint32 raw_ref;
	const char *raw;
	guint32 a;
	guint32 b;
	guint64 num;
	const char *s_a; /* resolved string for ENUM/FLAGS */
} DtkUiValueInfo;

typedef struct {
	guint8 opcode;
	guint8 flags;
	const char *a;
	const char *b;
	const char *d;
	guint32 c;
	guint32 arg_start;
	guint32 arg_count;
} DtkUiExprInfo;

GQuark dtk_ui_error_quark(void);
#define DTK_UI_ERROR (dtk_ui_error_quark())

/* DOM produced by either the XML parser or the binary deserializer. */
DtkUiNode *dtk_ui_parse_xml(const char *data, gsize len, GError **error);
void dtk_ui_node_free(DtkUiNode *node);
const char *dtk_ui_node_tag_name(guint32 tag);
guint32 dtk_ui_node_tag_from_name(const char *name);

/* Build-time compiler: XML -> validated .dtkui bytes. */
GBytes *dtk_ui_compile_xml(const char *data, gsize len, GError **error);

/* Runtime loader/validator and binary -> DOM decoder. */
DtkUiBinary *dtk_ui_binary_load(GBytes *bytes, GError **error);
void dtk_ui_binary_free(DtkUiBinary *bin);
DtkUiNode *dtk_ui_binary_to_tree(const DtkUiBinary *bin, GError **error);

/* Canonical XML serializer (no comments, deterministic attribute order). */
char *dtk_ui_binary_to_xml(const DtkUiBinary *bin);

/* Validated binary accessors. */
guint32 dtk_ui_binary_node_count(const DtkUiBinary *bin);
guint32 dtk_ui_binary_value_count(const DtkUiBinary *bin);
guint32 dtk_ui_binary_expr_count(const DtkUiBinary *bin);
guint32 dtk_ui_binary_root_index(const DtkUiBinary *bin);
const char *dtk_ui_binary_string(const DtkUiBinary *bin, guint32 ref);
gboolean dtk_ui_binary_value_info(const DtkUiBinary *bin, guint32 idx, DtkUiValueInfo *out);
gboolean dtk_ui_binary_value_list_item(const DtkUiBinary *bin, const DtkUiValueInfo *value,
				       guint32 i, const char **out);
gboolean dtk_ui_binary_expr_info(const DtkUiBinary *bin, guint32 idx, DtkUiExprInfo *out);
guint32 dtk_ui_binary_expr_arg(const DtkUiBinary *bin, guint32 arg_idx);

/* Shared semantic helpers used by both compiler and runtime builder. */
gboolean dtk_ui_parse_bool(const char *text, gboolean *out);
gboolean dtk_ui_parse_int_value(const char *text, gint64 *out);
gboolean dtk_ui_parse_uint_value(const char *text, guint64 *out);
gboolean dtk_ui_lookup_word_enum(const char *property_name, const char *text, int *out);
guint dtk_ui_parse_input_hints(const char *text);

G_END_DECLS

#endif /* DTK_UI_BINARY_PRIVATE_H */
