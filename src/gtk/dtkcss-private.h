/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared CSS data model, property IDs, binary stylesheet format and CSS
 * expression opcodes.  This header only depends on GLib so the parser and
 * the build-time compiler tool can be built without the GTK/GDK libraries.
 */
#ifndef DTK_CSS_CORE_PRIVATE_H
#define DTK_CSS_CORE_PRIVATE_H

#include <glib.h>

G_BEGIN_DECLS

#define DTK_CSS_ERROR (dtk_css_error_quark())
GQuark dtk_css_error_quark(void);

/* GtkStateFlags bit values mirrored so the parser stays GTK-header-free
 * (the values are the stable GtkStateFlags ABI bits). */
#define DTK_CSS_STATE_ACTIVE        (1u << 0)
#define DTK_CSS_STATE_PRELIGHT      (1u << 1)
#define DTK_CSS_STATE_SELECTED      (1u << 2)
#define DTK_CSS_STATE_INSENSITIVE   (1u << 3)
#define DTK_CSS_STATE_INCONSISTENT  (1u << 4)
#define DTK_CSS_STATE_FOCUSED       (1u << 5)
#define DTK_CSS_STATE_BACKDROP      (1u << 6)
#define DTK_CSS_STATE_DIR_LTR       (1u << 7)
#define DTK_CSS_STATE_DIR_RTL       (1u << 8)
#define DTK_CSS_STATE_FOCUS_VISIBLE (1u << 9)
#define DTK_CSS_STATE_FOCUS_WITHIN  (1u << 10)
#define DTK_CSS_STATE_CHECKED       (1u << 11)
#define DTK_CSS_STATE_DROP_ACTIVE   (1u << 12)
#define DTK_CSS_ERROR_SYNTAX 1

/* --- Stylesheet model (text parser and compile-time input) --- */

typedef struct {
	char *name;         /* property name (lowercase, or --custom) */
	char *value;        /* raw value (var()/@name/calc() not yet resolved) */
	guint16 property_id; /* DtkCssPropertyId, 0 for custom/unknown */
	gboolean important;
	guint order;        /* declaration order within the stylesheet */
} DtkCssDeclaration;

typedef enum {
	DTK_CSS_COMB_NONE = 0,
	DTK_CSS_COMB_DESCENDANT,
	DTK_CSS_COMB_CHILD,
	DTK_CSS_COMB_NEXT_SIBLING,
	DTK_CSS_COMB_LATER_SIBLING
} DtkCssCombinator;

typedef struct _DtkCssCompound DtkCssCompound;
struct _DtkCssCompound {
	char *element;      /* NULL for universal / no type */
	char *id;           /* widget name (`#id`), NULL if unspecified */
	GPtrArray *classes; /* char* class names */
	GPtrArray *not_compounds; /* DtkCssCompound* arguments of :not(...) */
	guint32 required_states;
	guint32 forbidden_states;
	gboolean need_ltr;
	gboolean need_rtl;
	gboolean need_first_child;
	gboolean need_last_child;
	gboolean need_only_child;
	gboolean need_root;
	gboolean never_match; /* valid pseudo-class DTK cannot represent (:link) */
	guint pseudo_count;
};

typedef struct {
	DtkCssCompound compound;
	DtkCssCombinator combinator_to_next; /* links this compound to the next */
} DtkCssSelectorPart;

typedef struct {
	GPtrArray *parts; /* DtkCssSelectorPart* left-to-right */
	guint spec_id;
	guint spec_class;
	guint spec_type;
} DtkCssSelector;

typedef struct {
	GPtrArray *selectors;    /* DtkCssSelector* */
	GPtrArray *declarations; /* DtkCssDeclaration* */
} DtkCssRule;

typedef struct {
	double offset;
	GPtrArray *declarations;
} DtkCssKeyframe;

typedef struct {
	char *name;
	GPtrArray *frames; /* DtkCssKeyframe* */
} DtkCssKeyframes;

typedef struct {
	GPtrArray *rules;         /* DtkCssRule* */
	GHashTable *named_colors; /* char* name -> char* value */
	GHashTable *keyframes;    /* char* name -> DtkCssKeyframes* */
} DtkCssStylesheet;

DtkCssStylesheet *dtk_css_stylesheet_parse(const char *data, gsize length, GError **error);
void dtk_css_stylesheet_free(DtkCssStylesheet *sheet);

/* --- Known CSS property IDs --- */

enum {
	DTK_CSS_PROP_UNKNOWN = 0,
	DTK_CSS_PROP_COLOR,
	DTK_CSS_PROP_BACKGROUND_COLOR,
	DTK_CSS_PROP_BACKGROUND,
	DTK_CSS_PROP_BACKGROUND_IMAGE,
	DTK_CSS_PROP_BORDER_COLOR,
	DTK_CSS_PROP_BORDER_WIDTH,
	DTK_CSS_PROP_BORDER_STYLE,
	DTK_CSS_PROP_BORDER,
	DTK_CSS_PROP_BORDER_TOP,
	DTK_CSS_PROP_BORDER_RIGHT,
	DTK_CSS_PROP_BORDER_BOTTOM,
	DTK_CSS_PROP_BORDER_LEFT,
	DTK_CSS_PROP_BORDER_TOP_WIDTH,
	DTK_CSS_PROP_BORDER_RIGHT_WIDTH,
	DTK_CSS_PROP_BORDER_BOTTOM_WIDTH,
	DTK_CSS_PROP_BORDER_LEFT_WIDTH,
	DTK_CSS_PROP_BORDER_TOP_COLOR,
	DTK_CSS_PROP_BORDER_RIGHT_COLOR,
	DTK_CSS_PROP_BORDER_BOTTOM_COLOR,
	DTK_CSS_PROP_BORDER_LEFT_COLOR,
	DTK_CSS_PROP_BORDER_TOP_STYLE,
	DTK_CSS_PROP_BORDER_RIGHT_STYLE,
	DTK_CSS_PROP_BORDER_BOTTOM_STYLE,
	DTK_CSS_PROP_BORDER_LEFT_STYLE,
	DTK_CSS_PROP_BORDER_RADIUS,
	DTK_CSS_PROP_BORDER_SPACING,
	DTK_CSS_PROP_PADDING,
	DTK_CSS_PROP_MARGIN,
	DTK_CSS_PROP_PADDING_TOP,
	DTK_CSS_PROP_PADDING_RIGHT,
	DTK_CSS_PROP_PADDING_BOTTOM,
	DTK_CSS_PROP_PADDING_LEFT,
	DTK_CSS_PROP_MARGIN_TOP,
	DTK_CSS_PROP_MARGIN_RIGHT,
	DTK_CSS_PROP_MARGIN_BOTTOM,
	DTK_CSS_PROP_MARGIN_LEFT,
	DTK_CSS_PROP_MIN_WIDTH,
	DTK_CSS_PROP_MIN_HEIGHT,
	DTK_CSS_PROP_OPACITY,
	DTK_CSS_PROP_TRANSFORM,
	DTK_CSS_PROP_FONT_SIZE,
	DTK_CSS_PROP_GTK_ICON_SIZE,
	DTK_CSS_PROP_FONT_WEIGHT,
	DTK_CSS_PROP_FONT_STYLE,
	DTK_CSS_PROP_FONT_FAMILY,
	DTK_CSS_PROP_FONT,
	DTK_CSS_PROP_OUTLINE_COLOR,
	DTK_CSS_PROP_OUTLINE_WIDTH,
	DTK_CSS_PROP_OUTLINE_OFFSET,
	DTK_CSS_PROP_OUTLINE,
	DTK_CSS_PROP_BOX_SHADOW,
	DTK_CSS_PROP_TRANSITION,
	DTK_CSS_PROP_TRANSITION_PROPERTY,
	DTK_CSS_PROP_TRANSITION_DURATION,
	DTK_CSS_PROP_TRANSITION_DELAY,
	DTK_CSS_PROP_TRANSITION_TIMING_FUNCTION,
	DTK_CSS_PROP_ANIMATION,
	DTK_CSS_PROP_ANIMATION_NAME,
	DTK_CSS_PROP_ANIMATION_DURATION,
	DTK_CSS_PROP_ANIMATION_DELAY,
	DTK_CSS_PROP_ANIMATION_TIMING_FUNCTION,
	DTK_CSS_PROP_ANIMATION_ITERATION_COUNT,
	DTK_CSS_PROP_ANIMATION_DIRECTION,
	DTK_CSS_PROP_ANIMATION_FILL_MODE,
	DTK_CSS_PROP_ANIMATION_PLAY_STATE,
	DTK_CSS_PROP_BORDER_TOP_LEFT_RADIUS,
	DTK_CSS_PROP_BORDER_TOP_RIGHT_RADIUS,
	DTK_CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS,
	DTK_CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS,
	DTK_CSS_PROP_COUNT
};

guint16 dtk_css_property_id_from_name(const char *name);
const char *dtk_css_property_name(guint16 id);

/* --- Expression opcodes --- */

enum {
	DTK_CSS_EXPR_NONE = 0,
	DTK_CSS_EXPR_COLOR,          /* a = ARGB */
	DTK_CSS_EXPR_NUMBER,         /* num */
	DTK_CSS_EXPR_DIMENSION,      /* num, a = unit */
	DTK_CSS_EXPR_PERCENT,        /* num (top-level literal percentage) */
	DTK_CSS_EXPR_IDENT,          /* a = string ref (single keyword/ident) */
	DTK_CSS_EXPR_OPAQUE,         /* a = string ref (raw composite value) */
	DTK_CSS_EXPR_NAMED_COLOR,    /* a = string ref (@name) */
	DTK_CSS_EXPR_VAR,            /* a = string ref (--name), b = fallback expr or NONE */
	DTK_CSS_EXPR_ADD,            /* a,b */
	DTK_CSS_EXPR_SUB,            /* a,b */
	DTK_CSS_EXPR_MUL,            /* a,b */
	DTK_CSS_EXPR_DIV,            /* a,b */
	DTK_CSS_EXPR_NEG,            /* a */
	DTK_CSS_EXPR_MIN,            /* a,b */
	DTK_CSS_EXPR_MAX,            /* a,b */
	DTK_CSS_EXPR_CLAMP,          /* a=min,b=val,c=max */
	DTK_CSS_EXPR_ALPHA,          /* a=color,b=factor */
	DTK_CSS_EXPR_SHADE,          /* a=color,b=factor */
	DTK_CSS_EXPR_LIGHTER,        /* a=color */
	DTK_CSS_EXPR_DARKER,         /* a=color */
	DTK_CSS_EXPR_MIX,            /* a=color1,b=color2,c=factor */
	DTK_CSS_EXPR_QUAD,           /* a,b,c,d = four numeric exprs (payload d, unit = original token count 1..4) */
	DTK_CSS_EXPR_BORDER,         /* a=width expr/NONE, b=color expr/NONE, unit=style_none */
	DTK_CSS_EXPR_CURRENT_COLOR,  /* currentColor */
	DTK_CSS_EXPR_OUTLINE,        /* a=width expr/NONE, b=color expr/NONE, unit=style (border enum) */
	DTK_CSS_EXPR_GRADIENT,       /* a=color1, b=color2, c=pos1/NONE, d=pos2/NONE, unit=flags */
	DTK_CSS_EXPR_SHADOW_LAYER,   /* a..d=offsets/blur/spread exprs, e=color expr/NONE, unit=inset */
	DTK_CSS_EXPR_SHADOW_LIST,    /* a=layer expr, b=next list expr/NONE */
	DTK_CSS_EXPR_OP_COUNT
};

enum {
	DTK_CSS_UNIT_NONE = 0,
	DTK_CSS_UNIT_PX,
	DTK_CSS_UNIT_PT,
	DTK_CSS_UNIT_PC,
	DTK_CSS_UNIT_EM,
	DTK_CSS_UNIT_REM,
	DTK_CSS_UNIT_CM,
	DTK_CSS_UNIT_MM,
	DTK_CSS_UNIT_IN,
	DTK_CSS_UNIT_PERCENT,
	DTK_CSS_UNIT_COUNT
};

#define DTK_CSS_EXPR_NONE_IDX G_MAXUINT32
#define DTK_CSS_EXPR_MAX_NODES 65536u
#define DTK_CSS_EXPR_MAX_DEPTH 64u

/* --- Binary stylesheet format --- */

#define DTK_CSS_BINARY_MAGIC "DTKCSSB1"
#define DTK_CSS_BINARY_VERSION 2u
#define DTK_CSS_BINARY_VERSION_MIN 1u
#define DTK_CSS_BINARY_HEADER_SIZE 160u
#define DTK_CSS_BINARY_ENDIAN_TAG 0x01020304u

/* Encoded fixed record sizes. */
#define DTK_CSS_BIN_COMPOUND_SIZE 32u
#define DTK_CSS_BIN_PART_SIZE 8u
#define DTK_CSS_BIN_SELECTOR_SIZE 24u
#define DTK_CSS_BIN_RULE_SIZE 16u
#define DTK_CSS_BIN_DECL_SIZE 16u
#define DTK_CSS_BIN_EXPR_SIZE 24u
#define DTK_CSS_BIN_NAMED_SIZE 8u
#define DTK_CSS_BIN_KEYFRAMES_SIZE 12u
#define DTK_CSS_BIN_FRAME_SIZE 16u

/* Optional selector bucket index (v2).  Header index_offset/index_count
 * point at a byte region: 8-byte magic, u32 bucket_count, u32 rule_count,
 * u32 reserved, then bucket records (16 B each) and u32 rule indices. */
#define DTK_CSS_BIN_INDEX_MAGIC "DTKIDX1"
#define DTK_CSS_BIN_INDEX_MAGIC_SIZE 8u
#define DTK_CSS_BIN_INDEX_HEADER_SIZE 20u
#define DTK_CSS_BIN_INDEX_BUCKET_SIZE 16u
enum {
	DTK_CSS_INDEX_FALLBACK = 0,
	DTK_CSS_INDEX_TYPE = 1,
	DTK_CSS_INDEX_ID = 2,
	DTK_CSS_INDEX_CLASS = 3
};
/* DTK_CSS_EXPR_BORDER/DTK_CSS_EXPR_OUTLINE unit payload. */
enum {
	DTK_CSS_BORDER_STYLE_AUTO = 0,
	DTK_CSS_BORDER_STYLE_NONE = 1,
	DTK_CSS_BORDER_STYLE_SOLID = 2
};
/* DTK_CSS_EXPR_SHADOW_LAYER unit payload bit. */
#define DTK_CSS_SHADOW_INSET 1u
/* DTK_CSS_EXPR_GRADIENT unit payload flags. */
#define DTK_CSS_GRADIENT_TO_TOP   (1u << 0)
#define DTK_CSS_GRADIENT_HAS_POS1 (1u << 1)
#define DTK_CSS_GRADIENT_ABS_POS1 (1u << 2)
#define DTK_CSS_GRADIENT_HAS_POS2 (1u << 3)
#define DTK_CSS_GRADIENT_ABS_POS2 (1u << 4)
#define DTK_CSS_GRADIENT_FLAG_MASK 0x1fu
/* Maximum shadow layers compiled/retained (matches DTK_CSS_MAX_SHADOWS). */
#define DTK_CSS_COMPILER_MAX_SHADOWS 8u

typedef struct {
	GBytes *bytes; /* immutable binary payload (owned reference) */
	const guint8 *data;
	gsize len;
	const guint8 *strings;
	guint32 strings_size;
	const guint8 *classes;      /* u32 string refs */
	guint32 class_count;
	const guint8 *compounds;
	guint32 compound_count;
	const guint8 *nots;         /* u32 compound indices */
	guint32 not_count;
	const guint8 *parts;
	guint32 part_count;
	const guint8 *selectors;
	guint32 selector_count;
	const guint8 *rules;
	guint32 rule_count;
	const guint8 *decls;
	guint32 decl_count;
	const guint8 *exprs;
	guint32 expr_count;
	const guint8 *named_colors;
	guint32 named_color_count;
	const guint8 *keyframes;
	guint32 keyframe_count;
	const guint8 *frames;
	guint32 frame_count;
	const guint8 *index;        /* optional selector index section */
	guint32 index_count;        /* index section size in bytes (0 for v1) */
	guint32 index_bucket_count;
	guint32 index_rule_count;
	guint32 version;
} DtkCssBinary;

DtkCssBinary *dtk_css_binary_load(GBytes *bytes, GError **error);
void dtk_css_binary_free(DtkCssBinary *bin);

/* Binary -> canonical CSS (no comments). */
char *dtk_css_binary_to_string(const DtkCssBinary *bin);
char *dtk_css_binary_expr_to_string(const DtkCssBinary *bin, guint32 expr_idx);

/* Styled-sheet read accessors. */
guint32 dtk_css_binary_rule_count(const DtkCssBinary *bin);
void dtk_css_binary_rule_selectors(const DtkCssBinary *bin, guint32 rule,
				   guint32 *start, guint32 *count);
void dtk_css_binary_rule_decls(const DtkCssBinary *bin, guint32 rule,
			       guint32 *start, guint32 *count);
void dtk_css_binary_selector_parts(const DtkCssBinary *bin, guint32 sel,
				   guint32 *start, guint32 *count);
void dtk_css_binary_selector_specificity(const DtkCssBinary *bin, guint32 sel,
					 guint *spec_id, guint *spec_class,
					 guint *spec_type);
void dtk_css_binary_part(const DtkCssBinary *bin, guint32 part,
			 guint32 *compound_idx, guint *combinator);

typedef struct {
	const char *element; /* NULL for universal/none */
	const char *id;      /* NULL for none */
	guint32 class_start;
	guint32 class_count;
	guint32 not_start;
	guint32 not_count;
	guint32 required_states;
	guint32 forbidden_states;
	guint16 pseudo_count;
	gboolean need_ltr;
	gboolean need_rtl;
	gboolean need_first_child;
	gboolean need_last_child;
	gboolean need_only_child;
	gboolean need_root;
	gboolean never_match;
} DtkCssBinCompound;

void dtk_css_binary_compound(const DtkCssBinary *bin, guint32 compound_idx,
			     DtkCssBinCompound *out);
const char *dtk_css_binary_class(const DtkCssBinary *bin, guint32 class_idx);
guint32 dtk_css_binary_not(const DtkCssBinary *bin, guint32 not_idx);

guint16 dtk_css_binary_decl_prop(const DtkCssBinary *bin, guint32 decl);
const char *dtk_css_binary_decl_name(const DtkCssBinary *bin, guint32 decl);
gboolean dtk_css_binary_decl_important(const DtkCssBinary *bin, guint32 decl);
guint32 dtk_css_binary_decl_order(const DtkCssBinary *bin, guint32 decl);
guint32 dtk_css_binary_decl_expr(const DtkCssBinary *bin, guint32 decl);

typedef struct {
	guint8 op;
	guint8 unit;
	guint32 a, b, c, d;
	guint32 e; /* extra child index for opcodes with two payload words */
	double num;
} DtkCssExprNode;

void dtk_css_binary_expr_node(const DtkCssBinary *bin, guint32 idx, DtkCssExprNode *out);
const char *dtk_css_binary_string(const DtkCssBinary *bin, guint32 ref);

guint32 dtk_css_binary_named_color_count(const DtkCssBinary *bin);
const char *dtk_css_binary_named_color_name(const DtkCssBinary *bin, guint32 idx);
guint32 dtk_css_binary_named_color_expr(const DtkCssBinary *bin, guint32 idx);
gboolean dtk_css_binary_lookup_named_color(const DtkCssBinary *bin, const char *name,
					   guint32 *expr_idx);

guint32 dtk_css_binary_keyframes_count(const DtkCssBinary *bin);
const char *dtk_css_binary_keyframes_name(const DtkCssBinary *bin, guint32 idx);
void dtk_css_binary_keyframes_frames(const DtkCssBinary *bin, guint32 idx,
				     guint32 *start, guint32 *count);
gboolean dtk_css_binary_lookup_keyframes(const DtkCssBinary *bin, const char *name,
					 guint32 *kf_idx);
guint32 dtk_css_binary_index_bucket_count(const DtkCssBinary *bin);
gboolean dtk_css_binary_index_lookup(const DtkCssBinary *bin, guint8 kind,
				     const char *key, guint32 *rule_start,
				     guint32 *rule_count);
guint32 dtk_css_binary_index_rule(const DtkCssBinary *bin, guint32 idx);
double dtk_css_binary_frame_offset(const DtkCssBinary *bin, guint32 frame);
void dtk_css_binary_frame_decls(const DtkCssBinary *bin, guint32 frame,
				guint32 *start, guint32 *count);

/* Compile-time serializer (dtkcss-compile.c; linked into the host tool). */
GBytes *dtk_css_binary_compile(const DtkCssStylesheet *sheet, GError **error);

/* Shared color helpers used by compiler folding and binary evaluation. */
guint32 dtk_css_color_alpha(guint32 base, double factor);
guint32 dtk_css_color_shade(guint32 base, double factor);
guint32 dtk_css_color_mix(guint32 c1, guint32 c2, double factor);

G_END_DECLS

#endif /* DTK_CSS_CORE_PRIVATE_H */

/* Literal color parsing helpers shared with the compiler. */
gboolean dtk_css_color_parse_hex(const char *hex, guint32 *argb);
gboolean dtk_css_color_named(const char *name, guint32 *argb);
gboolean dtk_css_color_parse_rgb_function(const char *inner, gboolean has_alpha_name,
					  guint32 *argb);
