/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Build-time compiler: parsed DtkCssStylesheet -> versioned .dtkcss binary.
 * Expression values are compiled to a flat fixed-opcode DAG with constant
 * folding; unsupported composite values fall back to OP_OPAQUE strings.
 */
#include "dtkcss-private.h"

#include <math.h>
#include <string.h>

typedef struct {
	guint8 op;
	guint8 unit;
	guint32 a, b, c, d, e;
	double num;
} CExpr;

typedef struct {
	GArray *nodes;
	guint depth;
	int math_depth;
	gboolean allow_color;
	gboolean failed;
} ExprBuilder;

typedef struct {
	GByteArray *strings;
	GHashTable *string_map; /* char* -> GUINT(offset+1) */
	GByteArray *classes;
	GByteArray *compounds;
	GByteArray *nots;
	GByteArray *parts;
	GByteArray *selectors;
	GByteArray *rules;
	GByteArray *decls;
	GByteArray *exprs;
	GByteArray *named;
	GByteArray *keyframes;
	GByteArray *frames;
	guint32 string_size;
} Compiler;

static void put8(GByteArray *b, guint8 v)
{
	guint8 x = v;
	g_byte_array_append(b, &x, 1);
}

static void put16(GByteArray *b, guint16 v)
{
	guint8 x[2] = { (guint8)(v & 0xff), (guint8)(v >> 8) };
	g_byte_array_append(b, x, 2);
}

static void put32(GByteArray *b, guint32 v)
{
	guint8 x[4] = { (guint8)v, (guint8)(v >> 8), (guint8)(v >> 16),
			(guint8)(v >> 24) };
	g_byte_array_append(b, x, 4);
}

static guint32 get32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) | ((guint32)p[2] << 16) |
	       ((guint32)p[3] << 24);
}

static guint16 get16(const guint8 *p)
{
	return (guint16)((guint16)p[0] | ((guint16)p[1] << 8));
}

static void putf64(GByteArray *b, double d)
{
	guint64 bits;
	memcpy(&bits, &d, sizeof(bits));
	for (int i = 0; i < 8; i++)
		put8(b, (guint8)(bits >> (8 * i)));
}

static guint32 crc32_bytes(const guint8 *data, gsize len)
{
	guint32 crc = 0xffffffffu;
	for (gsize i = 0; i < len; i++) {
		crc ^= data[i];
		for (int b = 0; b < 8; b++)
			crc = (crc >> 1) ^ (0xedb88320u & (guint32)-(gint32)(crc & 1u));
	}
	return ~crc;
}

static guint32 intern_string(Compiler *c, const char *s)
{
	if (!s)
		s = "";
	gpointer found = g_hash_table_lookup(c->string_map, s);
	if (found)
		return (guint32)GPOINTER_TO_UINT(found) - 1;
	guint32 off = c->string_size;
	gsize len = strlen(s);
	g_byte_array_append(c->strings, (const guint8 *)s, (guint)len + 1);
	c->string_size += (guint32)len + 1;
	g_hash_table_insert(c->string_map, g_strdup(s),
			    GUINT_TO_POINTER(off + 1));
	return off;
}

static guint16 prop_id_for_declaration(const DtkCssDeclaration *d)
{
	if (d->name[0] == '-' && d->name[1] == '-')
		return DTK_CSS_PROP_UNKNOWN;
	guint16 id = d->property_id;
	if (id == DTK_CSS_PROP_UNKNOWN)
		id = dtk_css_property_id_from_name(d->name);
	return id;
}

/* --- Expression compilation --- */

static guint expr_add(ExprBuilder *eb, const CExpr *n)
{
	if (eb->failed || eb->nodes->len >= 512) {
		eb->failed = TRUE;
		return 0;
	}
	guint idx = eb->nodes->len;
	g_array_append_val(eb->nodes, *n);
	return idx;
}

static CExpr *expr_node(ExprBuilder *eb, guint idx)
{
	return &g_array_index(eb->nodes, CExpr, idx);
}

static guint make_const_number(ExprBuilder *eb, double v)
{
	CExpr n = { .op = DTK_CSS_EXPR_NUMBER, .num = v };
	return expr_add(eb, &n);
}

static guint make_dimension(ExprBuilder *eb, double v, guint8 unit)
{
	CExpr n = { .op = DTK_CSS_EXPR_DIMENSION, .unit = unit, .num = v };
	return expr_add(eb, &n);
}

static guint make_percent(ExprBuilder *eb, double v)
{
	CExpr n = { .op = DTK_CSS_EXPR_PERCENT, .num = v };
	return expr_add(eb, &n);
}

static guint make_color(ExprBuilder *eb, guint32 argb)
{
	CExpr n = { .op = DTK_CSS_EXPR_COLOR, .a = argb };
	return expr_add(eb, &n);
}

static guint make_string_node(ExprBuilder *eb, guint8 op, guint32 ref)
{
	CExpr n = { .op = op, .a = ref };
	return expr_add(eb, &n);
}

/* Convert a compile-time numeric node to a double px/value.  Relative
 * units and literal percentages are left for runtime basis evaluation. */
static gboolean const_value(ExprBuilder *eb, guint idx, double *out)
{
	CExpr *n = expr_node(eb, idx);
	switch (n->op) {
	case DTK_CSS_EXPR_NUMBER:
		*out = n->num;
		return TRUE;
	case DTK_CSS_EXPR_PERCENT:
		*out = n->num / 100.0;
		return TRUE;
	case DTK_CSS_EXPR_DIMENSION: {
		double scale = 0.0;
		switch (n->unit) {
		case DTK_CSS_UNIT_PX: scale = 1.0; break;
		case DTK_CSS_UNIT_PT: scale = 96.0 / 72.0; break;
		case DTK_CSS_UNIT_PC: scale = 16.0; break;
		case DTK_CSS_UNIT_CM: scale = 96.0 / 2.54; break;
		case DTK_CSS_UNIT_MM: scale = 96.0 / 25.4; break;
		case DTK_CSS_UNIT_IN: scale = 96.0; break;
		case DTK_CSS_UNIT_PERCENT: scale = 1.0; break;
		default: return FALSE;
		}
		*out = n->num * scale;
		return TRUE;
	}
	default:
		return FALSE;
	}
}

static gboolean is_absolute_dimension(ExprBuilder *eb, guint idx)
{
	CExpr *n = expr_node(eb, idx);
	if (n->op != DTK_CSS_EXPR_DIMENSION)
		return TRUE;
	return n->unit != DTK_CSS_UNIT_EM && n->unit != DTK_CSS_UNIT_REM &&
	       n->unit != DTK_CSS_UNIT_PERCENT;
}

static guint make_arith(ExprBuilder *eb, guint8 op, guint a, guint b)
{
	double va = 0, vb = 0;
	CExpr *na = expr_node(eb, a);
	CExpr *nb = expr_node(eb, b);
	if (is_absolute_dimension(eb, a) && is_absolute_dimension(eb, b) &&
	    (na->op == DTK_CSS_EXPR_NUMBER || na->op == DTK_CSS_EXPR_DIMENSION) &&
	    (nb->op == DTK_CSS_EXPR_NUMBER || nb->op == DTK_CSS_EXPR_DIMENSION) &&
	    const_value(eb, a, &va) && const_value(eb, b, &vb)) {
		double r = 0;
		gboolean ok = TRUE;
		switch (op) {
		case DTK_CSS_EXPR_ADD: r = va + vb; break;
		case DTK_CSS_EXPR_SUB: r = va - vb; break;
		case DTK_CSS_EXPR_MUL: r = va * vb; break;
		case DTK_CSS_EXPR_DIV:
			if (vb == 0.0)
				ok = FALSE;
			else
				r = va / vb;
			break;
		case DTK_CSS_EXPR_MIN: r = va < vb ? va : vb; break;
		case DTK_CSS_EXPR_MAX: r = va > vb ? va : vb; break;
		default: ok = FALSE; break;
		}
		if (ok && isfinite(r)) {
			gboolean dim = na->op == DTK_CSS_EXPR_DIMENSION ||
				       nb->op == DTK_CSS_EXPR_DIMENSION;
			if (dim)
				return make_dimension(eb, r, DTK_CSS_UNIT_PX);
			return make_const_number(eb, r);
		}
	}
	CExpr n = { .op = op, .a = a, .b = b };
	return expr_add(eb, &n);
}

static guint make_quad(ExprBuilder *eb, guint a, guint b, guint c, guint d,
		       guint8 n_tokens)
{
	CExpr n = { .op = DTK_CSS_EXPR_QUAD, .unit = n_tokens,
		    .a = a, .b = b, .c = c, .d = d };
	return expr_add(eb, &n);
}

static guint make_border(ExprBuilder *eb, guint width, guint color, guint8 style)
{
	CExpr n = { .op = DTK_CSS_EXPR_BORDER, .unit = style,
		    .a = width, .b = color, .c = 0, .d = 0 };
	return expr_add(eb, &n);
}

static guint make_outline(ExprBuilder *eb, guint width, guint color, guint8 style)
{
	CExpr n = { .op = DTK_CSS_EXPR_OUTLINE, .unit = style,
		    .a = width, .b = color, .c = 0, .d = 0 };
	return expr_add(eb, &n);
}

static guint make_shadow_layer(ExprBuilder *eb, guint ox, guint oy, guint blur,
			       guint spread, guint color, gboolean inset)
{
	CExpr n = { .op = DTK_CSS_EXPR_SHADOW_LAYER,
		    .unit = inset ? DTK_CSS_SHADOW_INSET : 0,
		    .a = ox, .b = oy, .c = blur, .d = spread,
		    .e = color == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX : color };
	return expr_add(eb, &n);
}

static guint make_shadow_list(ExprBuilder *eb, guint layer, guint rest)
{
	CExpr n = { .op = DTK_CSS_EXPR_SHADOW_LIST, .a = layer, .b = rest };
	return expr_add(eb, &n);
}

static guint make_gradient(ExprBuilder *eb, guint c1, guint c2, guint pos1,
			   guint pos2, guint8 flags)
{
	CExpr n = { .op = DTK_CSS_EXPR_GRADIENT, .unit = flags,
		    .a = c1, .b = c2, .c = pos1, .d = pos2 };
	return expr_add(eb, &n);
}

static guint make_neg(ExprBuilder *eb, guint a)
{
	CExpr *na = expr_node(eb, a);
	if (na->op == DTK_CSS_EXPR_NUMBER) {
		double r = -na->num;
		return make_const_number(eb, r);
	}
	if (na->op == DTK_CSS_EXPR_PERCENT) {
		double r = -na->num;
		return make_percent(eb, r);
	}
	if (na->op == DTK_CSS_EXPR_DIMENSION) {
		double r = -na->num;
		return make_dimension(eb, r, na->unit);
	}
	CExpr n = { .op = DTK_CSS_EXPR_NEG, .a = a };
	return expr_add(eb, &n);
}

static guint make_clamp(ExprBuilder *eb, guint min_idx, guint val_idx, guint max_idx)
{
	CExpr *a = expr_node(eb, min_idx);
	CExpr *b = expr_node(eb, val_idx);
	CExpr *c = expr_node(eb, max_idx);
	if ((a->op == DTK_CSS_EXPR_NUMBER || a->op == DTK_CSS_EXPR_DIMENSION) &&
	    (b->op == DTK_CSS_EXPR_NUMBER || b->op == DTK_CSS_EXPR_DIMENSION) &&
	    (c->op == DTK_CSS_EXPR_NUMBER || c->op == DTK_CSS_EXPR_DIMENSION) &&
	    is_absolute_dimension(eb, min_idx) &&
	    is_absolute_dimension(eb, val_idx) &&
	    is_absolute_dimension(eb, max_idx)) {
		double va = 0, vb = 0, vc = 0;
		if (const_value(eb, min_idx, &va) && const_value(eb, val_idx, &vb) &&
		    const_value(eb, max_idx, &vc)) {
			double r = vb < va ? va : (vb > vc ? vc : vb);
			gboolean dim = a->op == DTK_CSS_EXPR_DIMENSION ||
				       b->op == DTK_CSS_EXPR_DIMENSION ||
				       c->op == DTK_CSS_EXPR_DIMENSION;
			if (dim)
				return make_dimension(eb, r, DTK_CSS_UNIT_PX);
			return make_const_number(eb, r);
		}
	}
	CExpr n = { .op = DTK_CSS_EXPR_CLAMP, .a = min_idx, .b = val_idx, .c = max_idx };
	return expr_add(eb, &n);
}

static gboolean const_factor(ExprBuilder *eb, guint idx, double *out)
{
	CExpr *n = expr_node(eb, idx);
	if (n->op == DTK_CSS_EXPR_NUMBER) {
		*out = n->num;
		return TRUE;
	}
	if (n->op == DTK_CSS_EXPR_PERCENT) {
		*out = n->num / 100.0;
		return TRUE;
	}
	if (n->op == DTK_CSS_EXPR_DIMENSION) {
		double v = 0;
		if ((n->unit == DTK_CSS_UNIT_NONE || n->unit == DTK_CSS_UNIT_PERCENT) &&
		    const_value(eb, idx, &v)) {
			*out = v;
			return TRUE;
		}
	}
	return FALSE;
}

static guint make_color_unary(ExprBuilder *eb, guint8 op, guint color)
{
	CExpr *n = expr_node(eb, color);
	if (n->op == DTK_CSS_EXPR_COLOR) {
		guint32 r = op == DTK_CSS_EXPR_LIGHTER ? dtk_css_color_shade(n->a, 1.3) :
			    op == DTK_CSS_EXPR_DARKER ? dtk_css_color_shade(n->a, 0.7) :
			    n->a;
		return make_color(eb, r);
	}
	CExpr out = { .op = op, .a = color };
	return expr_add(eb, &out);
}

static guint make_color_factor_op(ExprBuilder *eb, guint8 op, guint color, guint factor)
{
	CExpr *nc = expr_node(eb, color);
	double f = 0;
	if (nc->op == DTK_CSS_EXPR_COLOR && const_factor(eb, factor, &f)) {
		guint32 r = op == DTK_CSS_EXPR_ALPHA ? dtk_css_color_alpha(nc->a, f) :
			    dtk_css_color_shade(nc->a, f);
		return make_color(eb, r);
	}
	CExpr out = { .op = op, .a = color, .b = factor };
	return expr_add(eb, &out);
}

static guint make_color_mix(ExprBuilder *eb, guint c1, guint c2, guint factor)
{
	CExpr *n1 = expr_node(eb, c1);
	CExpr *n2 = expr_node(eb, c2);
	double f = 0;
	if (n1->op == DTK_CSS_EXPR_COLOR && n2->op == DTK_CSS_EXPR_COLOR &&
	    const_factor(eb, factor, &f))
		return make_color(eb, dtk_css_color_mix(n1->a, n2->a, f));
	CExpr out = { .op = DTK_CSS_EXPR_MIX, .a = c1, .b = c2, .c = factor };
	return expr_add(eb, &out);
}

static char *trim_dup_range(const char *s, gsize len)
{
	while (len > 0 && g_ascii_isspace(*s)) {
		s++;
		len--;
	}
	while (len > 0 && g_ascii_isspace(s[len - 1]))
		len--;
	return g_strndup(s, len);
}


static gboolean parse_expr_full(Compiler *c, ExprBuilder *eb, const char *s,
				gsize len, guint *out);
static gboolean compile_subexpr(Compiler *c, ExprBuilder *eb, const char *s,
				guint32 *out_root);

/* Split comma-separated arguments at top level. Returns GPtrArray of
 * trimmed g_strdup strings, or NULL on unbalanced parentheses. */
static GPtrArray *split_args(const char *s, gboolean *ok)
{
	GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
	int depth = 0;
	char quote = 0;
	const char *start = s;
	gboolean good = TRUE;
	for (const char *p = s;; p++) {
		char ch = *p;
		if (quote) {
			if (ch == '\\' && p[1])
				p++;
			else if (ch == quote)
				quote = 0;
			if (!ch)
				break;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			continue;
		}
		if (ch == '(')
			depth++;
		else if (ch == ')' && depth > 0)
			depth--;
		if ((ch == ',' && depth == 0) || ch == '\0') {
			if (!ch && depth != 0)
				good = FALSE;
			g_ptr_array_add(out, trim_dup_range(start, (gsize)(p - start)));
			if (!ch)
				break;
			start = p + 1;
		}
	}
	*ok = good;
	if (!good) {
		g_ptr_array_unref(out);
		return NULL;
	}
	return out;
}

static gboolean parse_function_call(const char *start, const char **end_out,
				    char **name_out, char **inner_out)
{
	/* start points at first ident char; expects '(' immediately after ident */
	const char *p = start;
	if (!(g_ascii_isalpha(*p) || *p == '_' || *p == '-'))
		return FALSE;
	p++;
	while (*p && (g_ascii_isalnum(*p) || *p == '_' || *p == '-'))
		p++;
	if (*p != '(')
		return FALSE;
	gsize name_len = (gsize)(p - start);
	const char *open = p;
	int depth = 0;
	char quote = 0;
	for (const char *q = open; *q; q++) {
		char ch = *q;
		if (quote) {
			if (ch == '\\' && q[1])
				q++;
			else if (ch == quote)
				quote = 0;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			continue;
		}
		if (ch == '(')
			depth++;
		else if (ch == ')') {
			depth--;
			if (depth == 0) {
				*name_out = g_strndup(start, name_len);
				*inner_out = g_strndup(open + 1,
						       (gsize)(q - open - 1));
				*end_out = q + 1;
				return TRUE;
			}
		}
	}
	return FALSE;
}

static gboolean compile_var(Compiler *c, ExprBuilder *eb, const char *inner,
			    guint *out)
{
	gboolean args_ok = FALSE;
	GPtrArray *args = split_args(inner, &args_ok);
	if (!args || !args_ok) {
		if (args)
			g_ptr_array_unref(args);
		return FALSE;
	}
	if (args->len < 1 || args->len > 2) {
		g_ptr_array_unref(args);
		return FALSE;
	}
	char *name = trim_dup_range(g_ptr_array_index(args, 0),
				    strlen(g_ptr_array_index(args, 0)));
	if (strncmp(name, "--", 2) != 0 || !name[2]) {
		g_free(name);
		g_ptr_array_unref(args);
		return FALSE;
	}
	for (const char *q = name + 2; *q; q++) {
		if (!(g_ascii_isalnum(*q) || *q == '_' || *q == '-' ||
		      (unsigned char)*q >= 0x80)) {
			g_free(name);
			g_ptr_array_unref(args);
			return FALSE;
		}
	}
	guint32 name_ref = intern_string(c, name);
	g_free(name);
	guint fallback = DTK_CSS_EXPR_NONE_IDX;
	if (args->len == 2) {
		const char *fb = g_ptr_array_index(args, 1);
		if (!*fb) {
			g_ptr_array_unref(args);
			return FALSE;
		}
		if (!compile_subexpr(c, eb, fb, &fallback)) {
			g_ptr_array_unref(args);
			return FALSE;
		}
	}
	g_ptr_array_unref(args);
	CExpr n = { .op = DTK_CSS_EXPR_VAR, .a = name_ref, .b = fallback };
	*out = expr_add(eb, &n);
	return !eb->failed;
}

static gboolean parse_color_arg_expr(Compiler *c, ExprBuilder *eb, const char *arg,
				     guint *out)
{
	return parse_expr_full(c, eb, arg, strlen(arg), out);
}

static gboolean parse_factor_arg_expr(Compiler *c, ExprBuilder *eb, const char *arg,
				      guint *out)
{
	return parse_expr_full(c, eb, arg, strlen(arg), out);
}

static gboolean parse_color_mix_arg(Compiler *c, ExprBuilder *eb, const char *arg,
				    guint *color_out, double *weight, gboolean *has_weight)
{
	*has_weight = FALSE;
	*weight = 0.0;
	gsize len = strlen(arg);
	gboolean ok = FALSE;
	gsize last_space = 0;
	int depth = 0;
	char quote = 0;
	for (gsize i = 0; i < len; i++) {
		char ch = arg[i];
		if (quote) {
			if (ch == '\\' && i + 1 < len)
				i++;
			else if (ch == quote)
				quote = 0;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			continue;
		}
		if (ch == '(')
			depth++;
		else if (ch == ')' && depth > 0)
			depth--;
		else if (depth == 0 && g_ascii_isspace(ch))
			last_space = i;
	}
	char *color_part = NULL;
	if (last_space) {
		gsize tok = last_space;
		while (tok < len && g_ascii_isspace(arg[tok]))
			tok++;
		if (tok < len && arg[len - 1] == '%') {
			char *num = g_strndup(arg + tok, len - tok - 1);
			char *end = NULL;
			double pct = g_ascii_strtod(num, &end);
			if (end && end != num && *end == '\0' && isfinite(pct) &&
			    pct >= 0.0 && pct <= 100.0) {
				*weight = pct / 100.0;
				*has_weight = TRUE;
				gsize keep = last_space;
				while (keep > 0 && g_ascii_isspace(arg[keep - 1]))
					keep--;
				color_part = g_strndup(arg, keep);
			}
			g_free(num);
		}
	}
	if (!color_part)
		color_part = g_strdup(arg);
	ok = parse_expr_full(c, eb, color_part, strlen(color_part), color_out);
	g_free(color_part);
	return ok;
}

static gboolean parse_function_expr(Compiler *c, ExprBuilder *eb, const char *name,
				    const char *inner, guint *out)
{
	if (!eb->allow_color &&
	    (g_ascii_strcasecmp(name, "rgb") == 0 ||
	     g_ascii_strcasecmp(name, "rgba") == 0 ||
	     g_ascii_strcasecmp(name, "alpha") == 0 ||
	     g_ascii_strcasecmp(name, "shade") == 0 ||
	     g_ascii_strcasecmp(name, "mix") == 0 ||
	     g_ascii_strcasecmp(name, "lighter") == 0 ||
	     g_ascii_strcasecmp(name, "darker") == 0 ||
	     g_ascii_strcasecmp(name, "color-mix") == 0))
		return FALSE;
	if (g_ascii_strcasecmp(name, "var") == 0)
		return compile_var(c, eb, inner, out);
	if (g_ascii_strcasecmp(name, "rgb") == 0 ||
	    g_ascii_strcasecmp(name, "rgba") == 0) {
		guint32 argb = 0;
		if (!dtk_css_color_parse_rgb_function(inner,
						      g_ascii_strcasecmp(name, "rgba") == 0,
						      &argb))
			return FALSE;
		*out = make_color(eb, argb);
		return TRUE;
	}
	if (g_ascii_strcasecmp(name, "calc") == 0) {
		char *t = trim_dup_range(inner, strlen(inner));
		eb->math_depth++;
		gboolean ok = parse_expr_full(c, eb, t, strlen(t), out);
		eb->math_depth--;
		g_free(t);
		return ok;
	}
	if (g_ascii_strcasecmp(name, "alpha") == 0 ||
	    g_ascii_strcasecmp(name, "shade") == 0 ||
	    g_ascii_strcasecmp(name, "mix") == 0) {
		gboolean ok = FALSE;
		GPtrArray *args = split_args(inner, &ok);
		if (!args || !ok) {
			if (args)
				g_ptr_array_unref(args);
			return FALSE;
		}
		guint res = 0;
		if (g_ascii_strcasecmp(name, "mix") == 0) {
			if (args->len != 3) {
				g_ptr_array_unref(args);
				return FALSE;
			}
			guint c1 = 0, c2 = 0, f = 0;
			if (!parse_color_arg_expr(c, eb, g_ptr_array_index(args, 0), &c1) ||
			    !parse_color_arg_expr(c, eb, g_ptr_array_index(args, 1), &c2) ||
			    !parse_factor_arg_expr(c, eb, g_ptr_array_index(args, 2), &f)) {
				g_ptr_array_unref(args);
				return FALSE;
			}
			res = make_color_mix(eb, c1, c2, f);
			ok = TRUE;
		} else {
			if (args->len != 2) {
				g_ptr_array_unref(args);
				return FALSE;
			}
			guint col = 0, factor = 0;
			if (!parse_color_arg_expr(c, eb, g_ptr_array_index(args, 0), &col) ||
			    !parse_factor_arg_expr(c, eb, g_ptr_array_index(args, 1), &factor)) {
				g_ptr_array_unref(args);
				return FALSE;
			}
			res = make_color_factor_op(eb,
				g_ascii_strcasecmp(name, "alpha") == 0 ? DTK_CSS_EXPR_ALPHA :
				DTK_CSS_EXPR_SHADE, col, factor);
			ok = TRUE;
		}
		g_ptr_array_unref(args);
		if (ok) {
			CExpr *rn = expr_node(eb, res);
			if (rn->op != DTK_CSS_EXPR_COLOR &&
			    rn->op != DTK_CSS_EXPR_ALPHA &&
			    rn->op != DTK_CSS_EXPR_SHADE &&
			    rn->op != DTK_CSS_EXPR_MIX)
				return FALSE;
			*out = res;
		}
		return ok;
	}
	if (g_ascii_strcasecmp(name, "lighter") == 0 ||
	    g_ascii_strcasecmp(name, "darker") == 0) {
		gboolean ok = FALSE;
		GPtrArray *args = split_args(inner, &ok);
		if (!args || !ok) {
			if (args)
				g_ptr_array_unref(args);
			return FALSE;
		}
		if (args->len != 1) {
			g_ptr_array_unref(args);
			return FALSE;
		}
		guint col = 0;
		gboolean good = parse_color_arg_expr(c, eb, g_ptr_array_index(args, 0), &col);
		g_ptr_array_unref(args);
		if (!good)
			return FALSE;
		*out = make_color_unary(eb,
			g_ascii_strcasecmp(name, "lighter") == 0 ? DTK_CSS_EXPR_LIGHTER :
			DTK_CSS_EXPR_DARKER, col);
		return TRUE;
	}
	if (g_ascii_strcasecmp(name, "color-mix") == 0) {
		gboolean ok = FALSE;
		GPtrArray *args = split_args(inner, &ok);
		if (!args || !ok) {
			if (args)
				g_ptr_array_unref(args);
			return FALSE;
		}
		if (args->len != 3) {
			g_ptr_array_unref(args);
			return FALSE;
		}
		const char *space = g_ptr_array_index(args, 0);
		char *sp = trim_dup_range(space, strlen(space));
		gboolean srgb = g_ascii_strcasecmp(sp, "in srgb") == 0;
		g_free(sp);
		if (!srgb) {
			g_ptr_array_unref(args);
			return FALSE;
		}
		guint c1 = 0, c2 = 0;
		double w1 = 0.0, w2 = 0.0;
		gboolean hw1 = FALSE, hw2 = FALSE;
		gboolean good = parse_color_mix_arg(c, eb, g_ptr_array_index(args, 1), &c1,
						    &w1, &hw1) &&
				parse_color_mix_arg(c, eb, g_ptr_array_index(args, 2), &c2,
						    &w2, &hw2);
		g_ptr_array_unref(args);
		if (!good)
			return FALSE;
		if (!hw1 && !hw2) {
			w1 = w2 = 0.5;
		} else if (!hw1) {
			w1 = 1.0 - w2;
		} else if (!hw2) {
			w2 = 1.0 - w1;
		}
		double sum = w1 + w2;
		if (sum <= 0.0)
			return FALSE;
		double factor = w2 / sum;
		guint f = make_const_number(eb, factor);
		*out = make_color_mix(eb, c1, c2, f);
		return TRUE;
	}
	if (g_ascii_strcasecmp(name, "min") == 0 ||
	    g_ascii_strcasecmp(name, "max") == 0 ||
	    g_ascii_strcasecmp(name, "clamp") == 0) {
		gboolean ok = FALSE;
		GPtrArray *args = split_args(inner, &ok);
		if (!args || !ok) {
			if (args)
				g_ptr_array_unref(args);
			return FALSE;
		}
		guint vals[3] = { 0, 0, 0 };
		guint n = args->len;
		gboolean good = TRUE;
		if (g_ascii_strcasecmp(name, "clamp") == 0) {
			if (n != 3)
				good = FALSE;
			else {
				eb->math_depth++;
				for (guint i = 0; i < 3; i++)
					if (!parse_expr_full(c, eb,
						     g_ptr_array_index(args, i),
						     strlen(g_ptr_array_index(args, i)),
						     &vals[i])) {
						good = FALSE;
						break;
					}
				eb->math_depth--;
			}
			if (good)
				*out = make_clamp(eb, vals[0], vals[1], vals[2]);
		} else {
			if (n < 1 || n > 8)
				good = FALSE;
			else {
				eb->math_depth++;
				for (guint i = 0; i < n; i++) {
					if (!parse_expr_full(c, eb,
						     g_ptr_array_index(args, i),
						     strlen(g_ptr_array_index(args, i)),
						     &vals[i])) {
						good = FALSE;
						break;
					}
					if (i > 0)
						vals[0] = make_arith(eb,
							g_ascii_strcasecmp(name, "min") == 0 ?
							DTK_CSS_EXPR_MIN : DTK_CSS_EXPR_MAX,
							vals[0], vals[i]);
				}
				eb->math_depth--;
			}
			if (good)
				*out = vals[0];
		}
		g_ptr_array_unref(args);
		return good;
	}
	return FALSE;
}

static gboolean parse_math_add(Compiler *c, ExprBuilder *eb, const char **pp, guint *out);

static gboolean parse_primary(Compiler *c, ExprBuilder *eb, const char **pp, guint *out)
{
	const char *p = *pp;
	while (g_ascii_isspace(*p))
		p++;
	if (!*p)
		return FALSE;
	char ch = *p;
	if (ch == '(') {
		p++;
		guint v = 0;
		eb->math_depth++;
		gboolean pok = parse_math_add(c, eb, &p, &v);
		eb->math_depth--;
		if (!pok)
			return FALSE;
		while (g_ascii_isspace(*p))
			p++;
		if (*p != ')')
			return FALSE;
		p++;
		*pp = p;
		*out = v;
		return TRUE;
	}
	if (ch == '@') {
		const char *start = p + 1;
		if (!(g_ascii_isalpha(*start) || *start == '_' || *start == '-'))
			return FALSE;
		const char *q = start + 1;
		while (*q && (g_ascii_isalnum(*q) || *q == '_' || *q == '-' ||
			      (unsigned char)*q >= 0x80))
			q++;
		char *name = g_strndup(start, (gsize)(q - start));
		guint32 ref = intern_string(c, name);
		g_free(name);
		*pp = q;
		*out = make_string_node(eb, DTK_CSS_EXPR_NAMED_COLOR, ref);
		return TRUE;
	}
	if (ch == '#') {
		const char *start = p + 1;
		const char *q = start;
		while (g_ascii_isxdigit(*q))
			q++;
		if (!eb->allow_color)
			return FALSE;
		char *hex = g_strndup(start, (gsize)(q - start));
		guint32 argb = 0;
		gboolean ok = dtk_css_color_parse_hex(hex, &argb);
		g_free(hex);
		if (!ok)
			return FALSE;
		*pp = q;
		*out = make_color(eb, argb);
		return TRUE;
	}
	if (ch == '"' || ch == '\'') {
		char quote = ch;
		const char *q = p + 1;
		while (*q) {
			if (*q == '\\' && q[1]) {
				q += 2;
				continue;
			}
			if (*q == quote) {
				q++;
				char *tok = g_strndup(p, (gsize)(q - p));
				guint32 ref = intern_string(c, tok);
				g_free(tok);
				*pp = q;
				*out = make_string_node(eb, DTK_CSS_EXPR_IDENT, ref);
				return TRUE;
			}
			q++;
		}
		return FALSE;
	}
	if (g_ascii_isdigit(ch) || ch == '.' || ch == '+') {
		char *end = NULL;
		double v = g_ascii_strtod(p, &end);
		if (!end || end == p || !isfinite(v))
			return FALSE;
		const char *q = end;
		if (*q == '%') {
			q++;
			*pp = q;
			if (eb->math_depth > 0)
				*out = make_dimension(eb, v, DTK_CSS_UNIT_PERCENT);
			else
				*out = make_percent(eb, v);
			return TRUE;
		}
		if (g_ascii_isalpha(*q)) {
			const char *ustart = q;
			while (g_ascii_isalpha(*q))
				q++;
			gsize ulen = (gsize)(q - ustart);
			guint8 unit = 255;
			struct { const char *name; guint8 unit; } units[] = {
				{ "px", DTK_CSS_UNIT_PX }, { "pt", DTK_CSS_UNIT_PT },
				{ "pc", DTK_CSS_UNIT_PC }, { "em", DTK_CSS_UNIT_EM },
				{ "rem", DTK_CSS_UNIT_REM }, { "cm", DTK_CSS_UNIT_CM },
				{ "mm", DTK_CSS_UNIT_MM }, { "in", DTK_CSS_UNIT_IN },
			};
			for (gsize i = 0; i < G_N_ELEMENTS(units); i++) {
				if (strlen(units[i].name) == ulen &&
				    g_ascii_strncasecmp(ustart, units[i].name, ulen) == 0) {
					unit = units[i].unit;
					break;
				}
			}
			if (unit == 255)
				return FALSE;
			*pp = q;
			*out = make_dimension(eb, v, unit);
			return TRUE;
		}
		*pp = q;
		*out = make_const_number(eb, v);
		return TRUE;
	}
	if (g_ascii_isalpha(ch) || ch == '_' || ch == '-') {
		const char *start = p;
		const char *q = p + 1;
		while (*q && (g_ascii_isalnum(*q) || *q == '_' || *q == '-'))
			q++;
		if (*q == '(') {
			const char *end = NULL;
			char *name = NULL, *inner = NULL;
			if (!parse_function_call(start, &end, &name, &inner))
				return FALSE;
			gboolean ok = parse_function_expr(c, eb, name, inner, out);
			g_free(name);
			g_free(inner);
			if (!ok)
				return FALSE;
			*pp = end;
			return TRUE;
		}
		char *ident = g_strndup(start, (gsize)(q - start));
		guint32 argb = 0;
		if (eb->allow_color &&
		    g_ascii_strcasecmp(ident, "currentcolor") == 0) {
			g_free(ident);
			CExpr n = { .op = DTK_CSS_EXPR_CURRENT_COLOR };
			*out = expr_add(eb, &n);
			*pp = q;
			return TRUE;
		}
		if (eb->allow_color && dtk_css_color_named(ident, &argb)) {
			g_free(ident);
			*out = make_color(eb, argb);
			*pp = q;
			return TRUE;
		}
		guint32 ref = intern_string(c, ident);
		g_free(ident);
		*pp = q;
		*out = make_string_node(eb, DTK_CSS_EXPR_IDENT, ref);
		return TRUE;
	}
	return FALSE;
}

static gboolean parse_unary(Compiler *c, ExprBuilder *eb, const char **pp, guint *out)
{
	const char *p = *pp;
	while (g_ascii_isspace(*p))
		p++;
	if (*p == '+') {
		p++;
		*pp = p;
		return parse_unary(c, eb, pp, out);
	}
	if (*p == '-') {
		/* Treat as unary only when not part of an identifier. */
		const char *q = p + 1;
		while (g_ascii_isspace(*q))
			q++;
		if (!(*q && (g_ascii_isalpha(*q) || *q == '_'))) {
			p++;
			if (eb->depth >= 32)
				return FALSE;
			eb->depth++;
			guint child = 0;
			gboolean ok = parse_unary(c, eb, &p, &child);
			eb->depth--;
			if (!ok)
				return FALSE;
			*pp = p;
			*out = make_neg(eb, child);
			return TRUE;
		}
	}
	if (eb->depth >= 32)
		return FALSE;
	eb->depth++;
	gboolean ok = parse_primary(c, eb, pp, out);
	eb->depth--;
	return ok;
}

static gboolean parse_binary_loop(Compiler *c, ExprBuilder *eb, const char **pp,
				  guint *out, int level)
{
	guint lhs = 0;
	if (!parse_unary(c, eb, pp, &lhs))
		return FALSE;
	for (;;) {
		const char *p = *pp;
		while (g_ascii_isspace(*p))
			p++;
		char ch = *p;
		gboolean here = FALSE;
		guint8 op = 0;
		if (level == 0) {
			if (ch == '+' || ch == '-') {
				here = TRUE;
				op = ch == '+' ? DTK_CSS_EXPR_ADD : DTK_CSS_EXPR_SUB;
			}
		} else if (ch == '*' || ch == '/') {
			here = TRUE;
			op = ch == '*' ? DTK_CSS_EXPR_MUL : DTK_CSS_EXPR_DIV;
		}
		if (!here)
			break;
		p++;
		*pp = p;
		guint rhs = 0;
		if (!parse_unary(c, eb, pp, &rhs))
			return FALSE;
		if (eb->failed)
			return FALSE;
		lhs = make_arith(eb, op, lhs, rhs);
		if (eb->failed)
			return FALSE;
	}
	*out = lhs;
	(void)c;
	return TRUE;
}

static gboolean parse_math_mul(Compiler *c, ExprBuilder *eb, const char **pp, guint *out)
{
	return parse_binary_loop(c, eb, pp, out, 1);
}

static gboolean parse_math_add(Compiler *c, ExprBuilder *eb, const char **pp, guint *out)
{
	/* level 0 loops call parse_unary directly; fix precedence by calling a
	 * helper that parses multiplication for each side. */
	guint lhs = 0;
	if (!parse_math_mul(c, eb, pp, &lhs))
		return FALSE;
	for (;;) {
		const char *p = *pp;
		while (g_ascii_isspace(*p))
			p++;
		char ch = *p;
		if (ch != '+' && ch != '-')
			break;
		p++;
		*pp = p;
		guint rhs = 0;
		if (!parse_math_mul(c, eb, pp, &rhs))
			return FALSE;
		if (eb->failed)
			return FALSE;
		lhs = make_arith(eb, ch == '+' ? DTK_CSS_EXPR_ADD : DTK_CSS_EXPR_SUB,
				 lhs, rhs);
		if (eb->failed)
			return FALSE;
	}
	*out = lhs;
	(void)c;
	return TRUE;
}

static gboolean parse_expr_full(Compiler *c, ExprBuilder *eb, const char *s,
				gsize len, guint *out)
{
	char *tmp = g_strndup(s, len);
	const char *p = tmp;
	guint root = 0;
	gboolean ok = parse_math_add(c, eb, &p, &root);
	if (ok) {
		while (g_ascii_isspace(*p))
			p++;
		if (*p != '\0')
			ok = FALSE;
	}
	if (ok)
		*out = root;
	g_free(tmp);
	return ok && !eb->failed;
}

static gboolean compile_subexpr(Compiler *c, ExprBuilder *eb, const char *s,
				 guint32 *out_root)
{
	guint root = 0;
	if (parse_expr_full(c, eb, s, strlen(s), &root)) {
		*out_root = root;
		return TRUE;
	}
	/* Composite fallback expression inside var() default. */
	guint32 ref = intern_string(c, s);
	*out_root = make_string_node(eb, DTK_CSS_EXPR_OPAQUE, ref);
	return !eb->failed;
}

static guint32 emit_expr(Compiler *c, ExprBuilder *eb, guint idx, guint32 *memo)
{
	if (memo[idx] != G_MAXUINT32)
		return memo[idx];
	CExpr *n = expr_node(eb, idx);
	guint32 a = n->a, b = n->b, cc = n->c, dd = 0, ee = 0;
	gboolean payload_words = FALSE;
	switch (n->op) {
	case DTK_CSS_EXPR_NAMED_COLOR:
	case DTK_CSS_EXPR_IDENT:
	case DTK_CSS_EXPR_OPAQUE:
		a = n->a;
		break;
	case DTK_CSS_EXPR_VAR:
		b = n->b == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		    emit_expr(c, eb, n->b, memo);
		break;
	case DTK_CSS_EXPR_ADD:
	case DTK_CSS_EXPR_SUB:
	case DTK_CSS_EXPR_MUL:
	case DTK_CSS_EXPR_DIV:
	case DTK_CSS_EXPR_MIN:
	case DTK_CSS_EXPR_MAX:
		a = emit_expr(c, eb, n->a, memo);
		b = emit_expr(c, eb, n->b, memo);
		break;
	case DTK_CSS_EXPR_NEG:
	case DTK_CSS_EXPR_ALPHA:
	case DTK_CSS_EXPR_SHADE:
		a = emit_expr(c, eb, n->a, memo);
		if (n->op == DTK_CSS_EXPR_ALPHA || n->op == DTK_CSS_EXPR_SHADE)
			b = emit_expr(c, eb, n->b, memo);
		break;
	case DTK_CSS_EXPR_LIGHTER:
	case DTK_CSS_EXPR_DARKER:
		a = emit_expr(c, eb, n->a, memo);
		break;
	case DTK_CSS_EXPR_CLAMP:
		a = emit_expr(c, eb, n->a, memo);
		b = emit_expr(c, eb, n->b, memo);
		cc = emit_expr(c, eb, n->c, memo);
		break;
	case DTK_CSS_EXPR_MIX:
		a = emit_expr(c, eb, n->a, memo);
		b = emit_expr(c, eb, n->b, memo);
		cc = emit_expr(c, eb, n->c, memo);
		break;
	case DTK_CSS_EXPR_QUAD:
		a = emit_expr(c, eb, n->a, memo);
		b = emit_expr(c, eb, n->b, memo);
		cc = emit_expr(c, eb, n->c, memo);
		dd = emit_expr(c, eb, n->d, memo);
		payload_words = TRUE;
		break;
	case DTK_CSS_EXPR_BORDER:
		a = n->a == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		    emit_expr(c, eb, n->a, memo);
		b = n->b == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		    emit_expr(c, eb, n->b, memo);
		break;
	case DTK_CSS_EXPR_OUTLINE:
		a = n->a == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		    emit_expr(c, eb, n->a, memo);
		b = n->b == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		    emit_expr(c, eb, n->b, memo);
		payload_words = TRUE;
		break;
	case DTK_CSS_EXPR_GRADIENT:
		a = emit_expr(c, eb, n->a, memo);
		b = emit_expr(c, eb, n->b, memo);
		cc = n->c == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		     emit_expr(c, eb, n->c, memo);
		dd = n->d == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		     emit_expr(c, eb, n->d, memo);
		payload_words = TRUE;
		break;
	case DTK_CSS_EXPR_SHADOW_LAYER:
		a = emit_expr(c, eb, n->a, memo);
		b = emit_expr(c, eb, n->b, memo);
		cc = emit_expr(c, eb, n->c, memo);
		dd = emit_expr(c, eb, n->d, memo);
		ee = n->e == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		     emit_expr(c, eb, n->e, memo);
		payload_words = TRUE;
		break;
	case DTK_CSS_EXPR_SHADOW_LIST:
		a = emit_expr(c, eb, n->a, memo);
		b = n->b == DTK_CSS_EXPR_NONE_IDX ? DTK_CSS_EXPR_NONE_IDX :
		    emit_expr(c, eb, n->b, memo);
		payload_words = TRUE;
		break;
	default:
		break;
	}
	guint32 global_idx = (guint32)(c->exprs->len / DTK_CSS_BIN_EXPR_SIZE);
	if (global_idx >= DTK_CSS_EXPR_MAX_NODES) {
		return G_MAXUINT32;
	}
	put8(c->exprs, n->op);
	put8(c->exprs, n->unit);
	put16(c->exprs, 0);
	put32(c->exprs, a);
	put32(c->exprs, b);
	put32(c->exprs, cc);
	if (payload_words) {
		put32(c->exprs, dd);
		put32(c->exprs, ee);
	} else {
		putf64(c->exprs, n->num);
	}
	memo[idx] = global_idx;
	return global_idx;
}

static guint32 append_opaque_expr(Compiler *c, const char *value)
{
	guint32 ref = intern_string(c, value ? value : "");
	guint32 result = (guint32)(c->exprs->len / DTK_CSS_BIN_EXPR_SIZE);
	if (result >= DTK_CSS_EXPR_MAX_NODES)
		return G_MAXUINT32;
	put8(c->exprs, DTK_CSS_EXPR_OPAQUE);
	put8(c->exprs, 0);
	put16(c->exprs, 0);
	put32(c->exprs, ref);
	put32(c->exprs, 0);
	put32(c->exprs, 0);
	putf64(c->exprs, 0.0);
	return result;
}

/* Split a value on top-level whitespace (quotes/parentheses respected). */
static gboolean split_value_tokens(const char *text, GPtrArray *out)
{
	const char *p = text;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		const char *start = p;
		int depth = 0;
		char quote = 0;
		while (*p) {
			char ch = *p;
			if (quote) {
				if (ch == '\\' && p[1])
					p++;
				else if (ch == quote)
					quote = 0;
				p++;
				continue;
			}
			if (ch == '"' || ch == '\'') {
				quote = ch;
				p++;
				continue;
			}
			if (ch == '(') {
				depth++;
				p++;
				continue;
			}
			if (ch == ')' && depth > 0) {
				depth--;
				p++;
				continue;
			}
			if (depth == 0 && g_ascii_isspace(ch))
				break;
			p++;
		}
		if (quote || depth != 0)
			return FALSE;
		g_ptr_array_add(out, g_strndup(start, (gsize)(p - start)));
	}
	return out->len > 0;
}

static gboolean expr_op_is_numeric_candidate(const ExprBuilder *eb, guint idx)
{
	if (idx >= eb->nodes->len)
		return FALSE;
	const CExpr *n = &g_array_index(eb->nodes, CExpr, idx);
	switch (n->op) {
	case DTK_CSS_EXPR_NUMBER:
	case DTK_CSS_EXPR_DIMENSION:
	case DTK_CSS_EXPR_PERCENT:
	case DTK_CSS_EXPR_VAR:
	case DTK_CSS_EXPR_ADD:
	case DTK_CSS_EXPR_SUB:
	case DTK_CSS_EXPR_MUL:
	case DTK_CSS_EXPR_DIV:
	case DTK_CSS_EXPR_NEG:
	case DTK_CSS_EXPR_MIN:
	case DTK_CSS_EXPR_MAX:
	case DTK_CSS_EXPR_CLAMP:
		return TRUE;
	default:
		return FALSE;
	}
}

static gboolean expr_op_is_color_candidate(const ExprBuilder *eb, guint idx)
{
	if (idx >= eb->nodes->len)
		return FALSE;
	const CExpr *n = &g_array_index(eb->nodes, CExpr, idx);
	switch (n->op) {
	case DTK_CSS_EXPR_COLOR:
	case DTK_CSS_EXPR_NAMED_COLOR:
	case DTK_CSS_EXPR_CURRENT_COLOR:
	case DTK_CSS_EXPR_VAR:
	case DTK_CSS_EXPR_ALPHA:
	case DTK_CSS_EXPR_SHADE:
	case DTK_CSS_EXPR_LIGHTER:
	case DTK_CSS_EXPR_DARKER:
	case DTK_CSS_EXPR_MIX:
		return TRUE;
	default:
		return FALSE;
	}
}

static gboolean try_parse_token_expr(Compiler *c, ExprBuilder *eb, const char *tok,
				     gboolean allow_color, gboolean want_color,
				     guint *out)
{
	gsize saved = eb->nodes->len;
	int saved_depth = eb->depth;
	gboolean saved_allow = eb->allow_color;
	gboolean saved_failed = eb->failed;
	eb->allow_color = allow_color;
	guint root = 0;
	gboolean ok = parse_expr_full(c, eb, tok, strlen(tok), &root);
	eb->allow_color = saved_allow;
	if (ok && !eb->failed &&
	    (want_color ? expr_op_is_color_candidate(eb, root) :
			  expr_op_is_numeric_candidate(eb, root))) {
		*out = root;
		return TRUE;
	}
	eb->nodes->len = saved;
	eb->depth = saved_depth;
	eb->failed = saved_failed;
	return FALSE;
}

static gboolean compile_quad_shorthand(Compiler *c, ExprBuilder *eb,
				       const char *trimmed, guint *out)
{
	GPtrArray *tokens = g_ptr_array_new_with_free_func(g_free);
	if (!split_value_tokens(trimmed, tokens) || tokens->len > 4) {
		g_ptr_array_unref(tokens);
		return FALSE;
	}
	guint vals[4] = { 0, 0, 0, 0 };
	for (guint i = 0; i < tokens->len; i++) {
		if (!try_parse_token_expr(c, eb, g_ptr_array_index(tokens, i),
					  eb->allow_color, FALSE, &vals[i])) {
			g_ptr_array_unref(tokens);
			return FALSE;
		}
	}
	guint n = tokens->len;
	g_ptr_array_unref(tokens);
	guint a = vals[0];
	guint b, cc, d;
	if (n == 1) {
		b = cc = d = a;
	} else if (n == 2) {
		b = vals[1]; cc = a; d = vals[1];
	} else if (n == 3) {
		b = vals[1]; cc = vals[2]; d = vals[1];
	} else {
		b = vals[1]; cc = vals[2]; d = vals[3];
	}
	*out = make_quad(eb, a, b, cc, d, (guint8)n);
	return !eb->failed;
}

static gboolean border_style_keyword(const char *tok, gboolean *none_out)
{
	if (g_ascii_strcasecmp(tok, "none") == 0 ||
	    g_ascii_strcasecmp(tok, "hidden") == 0) {
		*none_out = TRUE;
		return TRUE;
	}
	static const char *const solid_kw[] = {
		"solid", "dashed", "dotted", "double",
		"groove", "ridge", "inset", "outset"
	};
	for (gsize i = 0; i < G_N_ELEMENTS(solid_kw); i++) {
		if (g_ascii_strcasecmp(tok, solid_kw[i]) == 0) {
			*none_out = FALSE;
			return TRUE;
		}
	}
	return FALSE;
}

static gboolean compile_border_shorthand(Compiler *c, ExprBuilder *eb,
					 const char *trimmed, guint *out)
{
	GPtrArray *tokens = g_ptr_array_new_with_free_func(g_free);
	if (!split_value_tokens(trimmed, tokens) || tokens->len > 4) {
		g_ptr_array_unref(tokens);
		return FALSE;
	}
	gboolean width_set = FALSE, color_set = FALSE;
	gboolean style_seen = FALSE, style_none = FALSE;
	guint width = DTK_CSS_EXPR_NONE_IDX;
	guint color = DTK_CSS_EXPR_NONE_IDX;
	gboolean ok = TRUE;
	for (guint i = 0; i < tokens->len; i++) {
		const char *tok = g_ptr_array_index(tokens, i);
		if (g_ascii_strcasecmp(tok, "inherit") == 0 ||
		    g_ascii_strcasecmp(tok, "initial") == 0) {
			ok = FALSE;
			break;
		}
		gboolean is_none = FALSE;
		if (border_style_keyword(tok, &is_none)) {
			if (style_seen) {
				ok = FALSE;
				break;
			}
			style_seen = TRUE;
			style_none = is_none;
			continue;
		}
		guint idx = 0;
		if (!width_set &&
		    try_parse_token_expr(c, eb, tok, eb->allow_color, FALSE, &idx)) {
			width = idx;
			width_set = TRUE;
			continue;
		}
		if (!color_set &&
		    try_parse_token_expr(c, eb, tok, TRUE, TRUE, &idx)) {
			color = idx;
			color_set = TRUE;
			continue;
		}
		ok = FALSE;
		break;
	}
	g_ptr_array_unref(tokens);
	if (!ok)
		return FALSE;
	if (style_none && width_set) {
		/* style none forces width 0 in the runtime shorthand parser. */
		width = DTK_CSS_EXPR_NONE_IDX;
	}
	guint8 unit = style_seen ? (style_none ? DTK_CSS_BORDER_STYLE_NONE :
				    DTK_CSS_BORDER_STYLE_SOLID) :
				   DTK_CSS_BORDER_STYLE_AUTO;
	if (style_seen && !style_none && !width_set)
		width = make_const_number(eb, 3);
	*out = make_border(eb, width, color, unit);
	return !eb->failed;
}

static gboolean compile_outline_shorthand(Compiler *c, ExprBuilder *eb,
					   const char *trimmed, guint *out)
{
	if (g_ascii_strcasecmp(trimmed, "none") == 0) {
		*out = make_outline(eb, DTK_CSS_EXPR_NONE_IDX, DTK_CSS_EXPR_NONE_IDX,
				    DTK_CSS_BORDER_STYLE_NONE);
		return !eb->failed;
	}
	GPtrArray *tokens = g_ptr_array_new_with_free_func(g_free);
	if (!split_value_tokens(trimmed, tokens) || tokens->len == 0 ||
	    tokens->len > 8) {
		g_ptr_array_unref(tokens);
		return FALSE;
	}
	gboolean width_set = FALSE, color_set = FALSE, style_seen = FALSE;
	guint width = DTK_CSS_EXPR_NONE_IDX, color = DTK_CSS_EXPR_NONE_IDX;
	gboolean ok = TRUE;
	for (guint i = 0; i < tokens->len; i++) {
		const char *tok = g_ptr_array_index(tokens, i);
		if (g_ascii_strcasecmp(tok, "none") == 0) {
			ok = FALSE;
			break;
		}
		if (g_ascii_strcasecmp(tok, "solid") == 0 ||
		    g_ascii_strcasecmp(tok, "dashed") == 0 ||
		    g_ascii_strcasecmp(tok, "dotted") == 0 ||
		    g_ascii_strcasecmp(tok, "double") == 0) {
			style_seen = TRUE;
			continue;
		}
		guint idx = 0;
		if (!width_set &&
		    try_parse_token_expr(c, eb, tok, eb->allow_color, FALSE, &idx)) {
			width = idx;
			width_set = TRUE;
			continue;
		}
		if (!color_set &&
		    try_parse_token_expr(c, eb, tok, TRUE, TRUE, &idx)) {
			color = idx;
			color_set = TRUE;
			continue;
		}
		ok = FALSE;
		break;
	}
	g_ptr_array_unref(tokens);
	if (!ok || (!width_set && !color_set && !style_seen))
		return FALSE;
	*out = make_outline(eb, width, color,
			    style_seen ? DTK_CSS_BORDER_STYLE_SOLID :
					 DTK_CSS_BORDER_STYLE_AUTO);
	return !eb->failed;
}

static gboolean compile_shadow_shorthand(Compiler *c, ExprBuilder *eb,
					 const char *trimmed, guint *out)
{
	gboolean args_ok = FALSE;
	GPtrArray *layers = split_args(trimmed, &args_ok);
	if (!layers || !args_ok || layers->len == 0 ||
	    layers->len > DTK_CSS_COMPILER_MAX_SHADOWS) {
		if (layers)
			g_ptr_array_unref(layers);
		return FALSE;
	}
	guint layer_nodes[DTK_CSS_COMPILER_MAX_SHADOWS];
	guint n_layers = 0;
	gboolean ok = TRUE;
	for (guint li = 0; li < layers->len && ok; li++) {
		const char *layer = g_ptr_array_index(layers, li);
		GPtrArray *tokens = g_ptr_array_new_with_free_func(g_free);
		if (!split_value_tokens(layer, tokens) || tokens->len == 0) {
			g_ptr_array_unref(tokens);
			ok = FALSE;
			break;
		}
		gboolean inset = FALSE, have_color = FALSE;
		guint lengths[4] = { DTK_CSS_EXPR_NONE_IDX, DTK_CSS_EXPR_NONE_IDX,
				     DTK_CSS_EXPR_NONE_IDX, DTK_CSS_EXPR_NONE_IDX };
		guint n_lengths = 0;
		guint color = DTK_CSS_EXPR_NONE_IDX;
		for (guint ti = 0; ti < tokens->len; ti++) {
			const char *tok = g_ptr_array_index(tokens, ti);
			if (g_ascii_strcasecmp(tok, "inset") == 0) {
				inset = TRUE;
				continue;
			}
			guint idx = 0;
			if (n_lengths < 4 &&
			    try_parse_token_expr(c, eb, tok, eb->allow_color, FALSE,
						 &idx)) {
				lengths[n_lengths++] = idx;
				continue;
			}
			if (!have_color &&
			    try_parse_token_expr(c, eb, tok, TRUE, TRUE, &idx)) {
				color = idx;
				have_color = TRUE;
				continue;
			}
			ok = FALSE;
			break;
		}
		g_ptr_array_unref(tokens);
		if (!ok || n_lengths < 2) {
			ok = FALSE;
			break;
		}
		for (guint i = n_lengths; i < 4; i++)
			lengths[i] = make_const_number(eb, 0.0);
		layer_nodes[n_layers++] = make_shadow_layer(eb,
			lengths[0], lengths[1], lengths[2], lengths[3], color,
			inset);
	}
	g_ptr_array_unref(layers);
	if (!ok || eb->failed || n_layers == 0)
		return FALSE;
	guint rest = DTK_CSS_EXPR_NONE_IDX;
	for (guint i = n_layers; i > 0; i--)
		rest = make_shadow_list(eb, layer_nodes[i - 1], rest);
	*out = rest;
	return !eb->failed;
}

static gboolean compile_gradient_position(Compiler *c, ExprBuilder *eb,
					  const char *tok, guint *out_expr,
					  gboolean *abs_out)
{
	char *t = g_strdup(tok);
	gsize len = strlen(t);
	gboolean pct = len > 0 && t[len - 1] == '%';
	if (pct)
		t[len - 1] = '\0';
	guint idx = 0;
	gboolean ok = try_parse_token_expr(c, eb, t, FALSE, FALSE, &idx);
	g_free(t);
	if (!ok)
		return FALSE;
	*out_expr = idx;
	*abs_out = !pct;
	return TRUE;
}

static gboolean compile_gradient_shorthand(Compiler *c, ExprBuilder *eb,
					   const char *trimmed, guint *out)
{
	const char *open = strchr(trimmed, '(');
	if (!open)
		return FALSE;
	gsize name_len = (gsize)(open - trimmed);
	if (name_len != 15 ||
	    g_ascii_strncasecmp(trimmed, "linear-gradient", 15) != 0)
		return FALSE;
	/* Require the closing parenthesis to match the end of the value. */
	gsize len = strlen(trimmed);
	if (len < name_len + 2 || trimmed[len - 1] != ')')
		return FALSE;
	gboolean matched = FALSE;
	{
		int depth = 0;
		for (const char *p = open; *p; p++) {
			if (*p == '(')
				depth++;
			else if (*p == ')') {
				depth--;
				if (depth == 0) {
					matched = (p == trimmed + len - 1);
					break;
				}
			}
		}
	}
	if (!matched)
		return FALSE;
	char *inner = g_strndup(open + 1, len - name_len - 2);
	gboolean seg_ok = FALSE;
	GPtrArray *segments = split_args(inner, &seg_ok);
	g_free(inner);
	if (!segments || !seg_ok || segments->len == 0) {
		if (segments)
			g_ptr_array_unref(segments);
		return FALSE;
	}
	guint first_stop = 0;
	gboolean to_top = FALSE;
	const char *seg0 = g_ptr_array_index(segments, 0);
	if (g_ascii_strncasecmp(seg0, "to ", 3) == 0) {
		first_stop = 1;
		if (strstr(seg0, "top"))
			to_top = TRUE;
		else if (strstr(seg0, "bottom"))
			to_top = FALSE;
	}
	guint nstops = segments->len - first_stop;
	if (nstops < 1 || nstops > 2) {
		g_ptr_array_unref(segments);
		return FALSE;
	}
	guint colors[2] = { 0, 0 };
	guint pos[2] = { DTK_CSS_EXPR_NONE_IDX, DTK_CSS_EXPR_NONE_IDX };
	gboolean has_pos[2] = { FALSE, FALSE }, abs_pos[2] = { FALSE, FALSE };
	gboolean ok = TRUE;
	for (guint si = 0; si < (nstops == 1 ? 1u : 2u) && ok; si++) {
		const char *stop = g_ptr_array_index(segments, first_stop + si);
		GPtrArray *tokens = g_ptr_array_new_with_free_func(g_free);
		if (!split_value_tokens(stop, tokens) || tokens->len < 1 ||
		    tokens->len > 2) {
			g_ptr_array_unref(tokens);
			ok = FALSE;
			break;
		}
		guint cidx = 0;
		if (!try_parse_token_expr(c, eb, g_ptr_array_index(tokens, 0),
					  TRUE, TRUE, &cidx)) {
			g_ptr_array_unref(tokens);
			ok = FALSE;
			break;
		}
		colors[si] = cidx;
		if (tokens->len == 2) {
			if (!compile_gradient_position(c, eb,
					g_ptr_array_index(tokens, 1),
					&pos[si], &abs_pos[si])) {
				g_ptr_array_unref(tokens);
				ok = FALSE;
				break;
			}
			has_pos[si] = TRUE;
		}
		g_ptr_array_unref(tokens);
	}
	g_ptr_array_unref(segments);
	if (!ok || eb->failed)
		return FALSE;
	if (nstops == 1) {
		colors[1] = colors[0];
		has_pos[0] = has_pos[1] = FALSE;
		pos[0] = pos[1] = DTK_CSS_EXPR_NONE_IDX;
		abs_pos[0] = abs_pos[1] = FALSE;
	}
	guint8 flags = 0;
	if (to_top)
		flags |= DTK_CSS_GRADIENT_TO_TOP;
	if (has_pos[0]) {
		flags |= DTK_CSS_GRADIENT_HAS_POS1;
		if (abs_pos[0])
			flags |= DTK_CSS_GRADIENT_ABS_POS1;
	}
	if (has_pos[1]) {
		flags |= DTK_CSS_GRADIENT_HAS_POS2;
		if (abs_pos[1])
			flags |= DTK_CSS_GRADIENT_ABS_POS2;
	}
	*out = make_gradient(eb, colors[0], colors[1], pos[0], pos[1], flags);
	return !eb->failed;
}

static guint32 compile_value_expr(Compiler *c, const char *value, gboolean allow_color,
				  guint16 prop)
{
	char *trimmed = g_strdup(value ? value : "");
	g_strstrip(trimmed);
	ExprBuilder eb = { .nodes = g_array_new(FALSE, FALSE, sizeof(CExpr)),
			   .allow_color = allow_color };
	guint32 result = G_MAXUINT32;
	guint root_local = 0;
	gboolean parsed = parse_expr_full(c, &eb, trimmed, strlen(trimmed), &root_local);
	if (parsed && !eb.failed) {
		guint32 *memo = g_new(guint32, eb.nodes->len);
		for (guint i = 0; i < eb.nodes->len; i++)
			memo[i] = G_MAXUINT32;
		result = emit_expr(c, &eb, root_local, memo);
		g_free(memo);
	}
	if (result == G_MAXUINT32) {
		eb.nodes->len = 0;
		eb.depth = 0;
		eb.failed = FALSE;
		gboolean shorthand_ok = FALSE;
		switch (prop) {
		case DTK_CSS_PROP_PADDING:
		case DTK_CSS_PROP_MARGIN:
		case DTK_CSS_PROP_BORDER_RADIUS:
		case DTK_CSS_PROP_BORDER_SPACING:
			shorthand_ok = compile_quad_shorthand(c, &eb, trimmed, &root_local);
			break;
		case DTK_CSS_PROP_BORDER:
		case DTK_CSS_PROP_BORDER_TOP:
		case DTK_CSS_PROP_BORDER_RIGHT:
		case DTK_CSS_PROP_BORDER_BOTTOM:
		case DTK_CSS_PROP_BORDER_LEFT:
			shorthand_ok = compile_border_shorthand(c, &eb, trimmed, &root_local);
			break;
		case DTK_CSS_PROP_OUTLINE:
			shorthand_ok = compile_outline_shorthand(c, &eb, trimmed, &root_local);
			break;
		case DTK_CSS_PROP_BOX_SHADOW:
			shorthand_ok = compile_shadow_shorthand(c, &eb, trimmed, &root_local);
			break;
		case DTK_CSS_PROP_BACKGROUND_IMAGE:
			shorthand_ok = compile_gradient_shorthand(c, &eb, trimmed, &root_local);
			break;
		default:
			break;
		}
		if (shorthand_ok && !eb.failed) {
			guint32 *memo = g_new(guint32, eb.nodes->len);
			for (guint i = 0; i < eb.nodes->len; i++)
				memo[i] = G_MAXUINT32;
			result = emit_expr(c, &eb, root_local, memo);
			g_free(memo);
		}
	}
	g_array_free(eb.nodes, TRUE);
	if (result == G_MAXUINT32)
		result = append_opaque_expr(c, trimmed);
	g_free(trimmed);
	return result;
}

static gboolean property_allows_color(guint16 prop)
{
	switch (prop) {
	case DTK_CSS_PROP_COLOR:
	case DTK_CSS_PROP_BACKGROUND_COLOR:
	case DTK_CSS_PROP_BACKGROUND:
	case DTK_CSS_PROP_BORDER_COLOR:
	case DTK_CSS_PROP_BORDER_TOP_COLOR:
	case DTK_CSS_PROP_BORDER_RIGHT_COLOR:
	case DTK_CSS_PROP_BORDER_BOTTOM_COLOR:
	case DTK_CSS_PROP_BORDER_LEFT_COLOR:
	case DTK_CSS_PROP_OUTLINE_COLOR:
		return TRUE;
	default:
		return FALSE;
	}
}

/* --- Selector / declaration / rule compilation --- */

static guint32 add_compound(Compiler *c, const DtkCssCompound *cp)
{
	guint32 class_start = c->classes->len / 4;
	guint16 class_count = cp->classes ? (guint16)cp->classes->len : 0;
	for (guint i = 0; i < class_count; i++)
		put32(c->classes, intern_string(c, g_ptr_array_index(cp->classes, i)));
	guint32 not_start = c->nots->len / 4;
	guint16 not_count = cp->not_compounds ? (guint16)cp->not_compounds->len : 0;
	for (guint i = 0; i < not_count; i++) {
		const DtkCssCompound *inner = g_ptr_array_index(cp->not_compounds, i);
		put32(c->nots, add_compound(c, inner));
	}
	guint32 idx = c->compounds->len / DTK_CSS_BIN_COMPOUND_SIZE;
	guint16 flags = 0;
	if (cp->need_ltr) flags |= 1;
	if (cp->need_rtl) flags |= 2;
	if (cp->need_first_child) flags |= 4;
	if (cp->need_last_child) flags |= 8;
	if (cp->need_only_child) flags |= 16;
	if (cp->need_root) flags |= 32;
	if (cp->never_match) flags |= 64;
	put32(c->compounds, cp->element ? intern_string(c, cp->element) : 0);
	put32(c->compounds, cp->id ? intern_string(c, cp->id) : 0);
	put32(c->compounds, class_start);
	put32(c->compounds, not_start);
	put32(c->compounds, (guint32)cp->required_states);
	put32(c->compounds, (guint32)cp->forbidden_states);
	put16(c->compounds, class_count);
	put16(c->compounds, not_count);
	put16(c->compounds, (guint16)cp->pseudo_count);
	put16(c->compounds, flags);
	return idx;
}

static guint32 add_selector(Compiler *c, const DtkCssSelector *sel)
{
	guint32 part_start = c->parts->len / DTK_CSS_BIN_PART_SIZE;
	guint16 part_count = (guint16)sel->parts->len;
	for (guint i = 0; i < sel->parts->len; i++) {
		const DtkCssSelectorPart *part = g_ptr_array_index(sel->parts, i);
		guint32 ci = add_compound(c, &part->compound);
		put32(c->parts, ci);
		put8(c->parts, (guint8)part->combinator_to_next);
		put8(c->parts, 0);
		put8(c->parts, 0);
		put8(c->parts, 0);
	}
	guint32 sel_idx = c->selectors->len / DTK_CSS_BIN_SELECTOR_SIZE;
	put32(c->selectors, part_start);
	put16(c->selectors, part_count);
	put16(c->selectors, 0);
	put32(c->selectors, sel->spec_id);
	put32(c->selectors, sel->spec_class);
	put32(c->selectors, sel->spec_type);
	put32(c->selectors, 0);
	return sel_idx;
}

static gboolean add_declaration(Compiler *c, const DtkCssDeclaration *d, GError **error)
{
	guint16 prop = prop_id_for_declaration(d);
	guint32 name_ref = 0;
	if (prop == DTK_CSS_PROP_UNKNOWN)
		name_ref = intern_string(c, d->name);
	guint32 expr;
	if (prop == DTK_CSS_PROP_UNKNOWN)
		expr = append_opaque_expr(c, d->value);
	else
		expr = compile_value_expr(c, d->value, property_allows_color(prop), prop);
	if (expr == G_MAXUINT32) {
		if (error && !*error)
			g_set_error(error, DTK_CSS_ERROR, 0,
				    "compiled CSS expression limit exceeded");
		return FALSE;
	}
	put32(c->decls, name_ref);
	put32(c->decls, expr);
	/* Use the canonical emission index for cascade order: keyframe and
	 * rule declarations are emitted in deterministic sorted/source order,
	 * independent of where @keyframes appeared in the input CSS.  This keeps
	 * XML-like canonical CSS recompilation byte-identical. */
	put32(c->decls, (guint32)(c->decls->len / DTK_CSS_BIN_DECL_SIZE));
	put16(c->decls, prop);
	put8(c->decls, d->important ? 1 : 0);
	put8(c->decls, 0);
	return TRUE;
}

static gint compare_strptr(gconstpointer a, gconstpointer b)
{
	const char *sa = *(const char *const *)a;
	const char *sb = *(const char *const *)b;
	return strcmp(sa, sb);
}

static gboolean compile_all(Compiler *c, const DtkCssStylesheet *sheet, GError **error)
{
	/* Named colors sorted by name (binary search at runtime). */
	guint n_named = g_hash_table_size(sheet->named_colors);
	if (n_named > 0) {
		GPtrArray *names = g_ptr_array_new();
		GHashTableIter iter;
		gpointer key, value;
		g_hash_table_iter_init(&iter, sheet->named_colors);
		while (g_hash_table_iter_next(&iter, &key, &value))
			g_ptr_array_add(names, key);
		g_ptr_array_sort(names, compare_strptr);
		for (guint i = 0; i < names->len; i++) {
			const char *name = g_ptr_array_index(names, i);
			const char *val = g_hash_table_lookup(sheet->named_colors, name);
			guint32 expr = compile_value_expr(c, val, TRUE,
							  DTK_CSS_PROP_UNKNOWN);
			if (expr == G_MAXUINT32) {
				g_ptr_array_unref(names);
				if (error && !*error)
					g_set_error(error, DTK_CSS_ERROR, 0,
						    "compiled CSS expression limit exceeded");
				return FALSE;
			}
			put32(c->named, intern_string(c, name));
			put32(c->named, expr);
		}
		g_ptr_array_unref(names);
	}
	/* Keyframes sorted by name. */
	guint n_kf = g_hash_table_size(sheet->keyframes);
	if (n_kf > 0) {
		GPtrArray *names = g_ptr_array_new();
		GHashTableIter iter;
		gpointer key, value;
		g_hash_table_iter_init(&iter, sheet->keyframes);
		while (g_hash_table_iter_next(&iter, &key, &value))
			g_ptr_array_add(names, key);
		g_ptr_array_sort(names, compare_strptr);
		for (guint i = 0; i < names->len; i++) {
			const char *name = g_ptr_array_index(names, i);
			const DtkCssKeyframes *kf = g_hash_table_lookup(sheet->keyframes, name);
			guint32 frame_start = c->frames->len / DTK_CSS_BIN_FRAME_SIZE;
			for (guint f = 0; f < kf->frames->len; f++) {
				const DtkCssKeyframe *frame = g_ptr_array_index(kf->frames, f);
				guint32 decl_start = c->decls->len / DTK_CSS_BIN_DECL_SIZE;
				for (guint d = 0; d < frame->declarations->len; d++) {
					const DtkCssDeclaration *decl =
						g_ptr_array_index(frame->declarations, d);
					if (!add_declaration(c, decl, error)) {
						g_ptr_array_unref(names);
						return FALSE;
					}
				}
				guint32 decl_count = c->decls->len / DTK_CSS_BIN_DECL_SIZE - decl_start;
				putf64(c->frames, frame->offset);
				put32(c->frames, decl_start);
				put32(c->frames, decl_count);
			}
			guint32 frame_count = c->frames->len / DTK_CSS_BIN_FRAME_SIZE - frame_start;
			put32(c->keyframes, intern_string(c, name));
			put32(c->keyframes, frame_start);
			put32(c->keyframes, frame_count);
		}
		g_ptr_array_unref(names);
	}
	for (guint r = 0; r < sheet->rules->len; r++) {
		const DtkCssRule *rule = g_ptr_array_index(sheet->rules, r);
		guint32 sel_start = c->selectors->len / DTK_CSS_BIN_SELECTOR_SIZE;
		for (guint s = 0; s < rule->selectors->len; s++)
			add_selector(c, g_ptr_array_index(rule->selectors, s));
		guint32 sel_count = c->selectors->len / DTK_CSS_BIN_SELECTOR_SIZE - sel_start;
		guint32 decl_start = c->decls->len / DTK_CSS_BIN_DECL_SIZE;
		for (guint d = 0; d < rule->declarations->len; d++) {
			const DtkCssDeclaration *decl = g_ptr_array_index(rule->declarations, d);
			if (!add_declaration(c, decl, error))
				return FALSE;
		}
		guint32 decl_count = c->decls->len / DTK_CSS_BIN_DECL_SIZE - decl_start;
		put32(c->rules, sel_start);
		put32(c->rules, sel_count);
		put32(c->rules, decl_start);
		put32(c->rules, decl_count);
	}
	return TRUE;
}

typedef struct {
	guint8 kind;
	guint32 key_ref;
	GArray *rules;
} SelectorBucket;

static gint compare_bucket(gconstpointer pa, gconstpointer pb, gpointer data)
{
	const SelectorBucket *a = *(SelectorBucket * const *)pa;
	const SelectorBucket *b = *(SelectorBucket * const *)pb;
	const Compiler *c = data;
	if (a->kind != b->kind)
		return a->kind < b->kind ? -1 : 1;
	return strcmp((const char *)(c->strings->data + a->key_ref),
		      (const char *)(c->strings->data + b->key_ref));
}

static gint compare_u32(gconstpointer pa, gconstpointer pb)
{
	guint32 a = *(const guint32 *)pa;
	guint32 b = *(const guint32 *)pb;
	return a < b ? -1 : (a > b ? 1 : 0);
}

static void bucket_add(Compiler *c, GPtrArray *buckets, GHashTable *map,
		       guint8 kind, guint32 key_ref, guint32 rule)
{
	guint64 key = ((guint64)kind << 32) | key_ref;
	gpointer found = g_hash_table_lookup(map, &key);
	SelectorBucket *b = NULL;
	if (found) {
		b = found;
	} else {
		b = g_new0(SelectorBucket, 1);
		b->kind = kind;
		b->key_ref = key_ref;
		b->rules = g_array_new(FALSE, FALSE, sizeof(guint32));
		g_hash_table_insert(map, g_memdup2(&key, sizeof(key)), b);
		g_ptr_array_add(buckets, b);
	}
	g_array_append_val(b->rules, rule);
	(void)c;
}

static void bucket_free(gpointer data)
{
	SelectorBucket *b = data;
	if (!b)
		return;
	g_array_unref(b->rules);
	g_free(b);
}

static GByteArray *build_selector_index(Compiler *c)
{
	GPtrArray *buckets = g_ptr_array_new_with_free_func(bucket_free);
	GHashTable *map = g_hash_table_new_full(g_int64_hash, g_int64_equal,
						g_free, NULL);
	guint32 rule_count = c->rules->len / DTK_CSS_BIN_RULE_SIZE;
	for (guint32 r = 0; r < rule_count; r++) {
		const guint8 *rp = c->rules->data + (gsize)r * DTK_CSS_BIN_RULE_SIZE;
		guint32 ss = get32(rp);
		guint32 sc = get32(rp + 4);
		for (guint32 s = 0; s < sc; s++) {
			const guint8 *sp = c->selectors->data +
					   (gsize)(ss + s) * DTK_CSS_BIN_SELECTOR_SIZE;
			guint32 ps = get32(sp);
			guint16 pc = get16(sp + 4);
			if (pc == 0)
				continue;
			const guint8 *part = c->parts->data +
					     (gsize)(ps + pc - 1) * DTK_CSS_BIN_PART_SIZE;
			guint32 ci = get32(part);
			const guint8 *cp = c->compounds->data +
					   (gsize)ci * DTK_CSS_BIN_COMPOUND_SIZE;
			guint32 element_ref = get32(cp);
			guint32 id_ref = get32(cp + 4);
			guint32 class_start = get32(cp + 8);
			guint16 class_count = get16(cp + 24);
			gboolean any = FALSE;
			if (element_ref) {
				bucket_add(c, buckets, map, DTK_CSS_INDEX_TYPE,
					   element_ref, r);
				any = TRUE;
			}
			if (id_ref) {
				bucket_add(c, buckets, map, DTK_CSS_INDEX_ID, id_ref, r);
				any = TRUE;
			}
			for (guint16 i = 0; i < class_count; i++) {
				guint32 cref = get32(c->classes->data +
						     (gsize)(class_start + i) * 4);
				bucket_add(c, buckets, map, DTK_CSS_INDEX_CLASS,
					   cref, r);
				any = TRUE;
			}
			if (!any)
				bucket_add(c, buckets, map, DTK_CSS_INDEX_FALLBACK,
					   0, r);
		}
	}
	g_ptr_array_sort_with_data(buckets, compare_bucket, c);
	guint32 total_rules = 0;
	for (guint i = 0; i < buckets->len; i++) {
		SelectorBucket *b = g_ptr_array_index(buckets, i);
		g_array_sort(b->rules, compare_u32);
		guint32 w = 0;
		guint32 prev = 0;
		for (guint j = 0; j < b->rules->len; j++) {
			guint32 v = g_array_index(b->rules, guint32, j);
			if (w == 0 || v != prev) {
				g_array_index(b->rules, guint32, w) = v;
				w++;
				prev = v;
			}
		}
		g_array_set_size(b->rules, w);
		total_rules += w;
	}
	GByteArray *idx = g_byte_array_new();
	g_byte_array_append(idx, (const guint8 *)DTK_CSS_BIN_INDEX_MAGIC, 8);
	put32(idx, (guint32)buckets->len);
	put32(idx, total_rules);
	put32(idx, 0);
	guint32 rule_off = 0;
	for (guint i = 0; i < buckets->len; i++) {
		SelectorBucket *b = g_ptr_array_index(buckets, i);
		put8(idx, b->kind);
		put8(idx, 0);
		put8(idx, 0);
		put8(idx, 0);
		put32(idx, b->key_ref);
		put32(idx, rule_off);
		put32(idx, b->rules->len);
		rule_off += b->rules->len;
	}
	for (guint i = 0; i < buckets->len; i++) {
		SelectorBucket *b = g_ptr_array_index(buckets, i);
		for (guint j = 0; j < b->rules->len; j++)
			put32(idx, g_array_index(b->rules, guint32, j));
	}
	g_ptr_array_unref(buckets);
	g_hash_table_unref(map);
	return idx;
}

GBytes *dtk_css_binary_compile(const DtkCssStylesheet *sheet, GError **error)
{
	if (!sheet) {
		if (error && !*error)
			g_set_error(error, DTK_CSS_ERROR, 0, "no stylesheet to compile");
		return NULL;
	}
	Compiler c;
	memset(&c, 0, sizeof(c));
	c.strings = g_byte_array_new();
	c.string_map = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	c.classes = g_byte_array_new();
	c.compounds = g_byte_array_new();
	c.nots = g_byte_array_new();
	c.parts = g_byte_array_new();
	c.selectors = g_byte_array_new();
	c.rules = g_byte_array_new();
	c.decls = g_byte_array_new();
	c.exprs = g_byte_array_new();
	c.named = g_byte_array_new();
	c.keyframes = g_byte_array_new();
	c.frames = g_byte_array_new();
	/* String pool begins with an empty string at offset 0. */
	put8(c.strings, 0);
	c.string_size = 1;
	g_hash_table_insert(c.string_map, g_strdup(""), GUINT_TO_POINTER(1));
	gboolean ok = compile_all(&c, sheet, error);
	if (!ok) {
		g_byte_array_unref(c.strings);
		g_hash_table_unref(c.string_map);
		g_byte_array_unref(c.classes);
		g_byte_array_unref(c.compounds);
		g_byte_array_unref(c.nots);
		g_byte_array_unref(c.parts);
		g_byte_array_unref(c.selectors);
		g_byte_array_unref(c.rules);
		g_byte_array_unref(c.decls);
		g_byte_array_unref(c.exprs);
		g_byte_array_unref(c.named);
		g_byte_array_unref(c.keyframes);
		g_byte_array_unref(c.frames);
		return NULL;
	}
	/* Layout sections after the 160 byte header. */
	GByteArray *out = g_byte_array_new();
	GByteArray *selector_index = build_selector_index(&c);
	GByteArray sections[] = {
		*c.strings, *c.classes, *c.compounds, *c.nots, *c.parts,
		*c.selectors, *c.rules, *c.decls, *c.exprs, *c.named,
		*c.keyframes, *c.frames
	};
	guint32 offs[G_N_ELEMENTS(sections)];
	guint32 counts[G_N_ELEMENTS(sections)];
	guint32 cur = DTK_CSS_BINARY_HEADER_SIZE;
	for (gsize i = 0; i < G_N_ELEMENTS(sections); i++) {
		offs[i] = cur;
		counts[i] = 0;
		if (i == 0) {
			counts[i] = c.string_size;
		} else {
			guint32 stride = DTK_CSS_BIN_EXPR_SIZE;
			switch (i) {
			case 1: stride = 4; break;                    /* classes */
			case 2: stride = DTK_CSS_BIN_COMPOUND_SIZE; break;
			case 3: stride = 4; break;                    /* nots */
			case 4: stride = DTK_CSS_BIN_PART_SIZE; break;
			case 5: stride = DTK_CSS_BIN_SELECTOR_SIZE; break;
			case 6: stride = DTK_CSS_BIN_RULE_SIZE; break;
			case 7: stride = DTK_CSS_BIN_DECL_SIZE; break;
			case 8: stride = DTK_CSS_BIN_EXPR_SIZE; break;
			case 9: stride = DTK_CSS_BIN_NAMED_SIZE; break;
			case 10: stride = DTK_CSS_BIN_KEYFRAMES_SIZE; break;
			case 11: stride = DTK_CSS_BIN_FRAME_SIZE; break;
			}
			counts[i] = sections[i].len / stride;
		}
		cur += sections[i].len;
	}
	guint32 index_off = cur;
	guint32 index_count = selector_index->len;
	cur += index_count;
	guint32 total = cur;
	/* Header. */
	GByteArray *hdr = g_byte_array_new();
	g_byte_array_append(hdr, (const guint8 *)DTK_CSS_BINARY_MAGIC, 8);
	put32(hdr, DTK_CSS_BINARY_VERSION);
	put32(hdr, DTK_CSS_BINARY_HEADER_SIZE);
	put32(hdr, total);
	put32(hdr, 0); /* checksum placeholder */
	put32(hdr, DTK_CSS_BINARY_ENDIAN_TAG);
	put32(hdr, 0); /* flags */
	/* Section table: strings, classes, compounds, nots, parts, selectors,
	 * rules, decls, exprs, named colors, keyframes, frames. */
	for (gsize i = 0; i < G_N_ELEMENTS(sections); i++) {
		put32(hdr, offs[i]);
		put32(hdr, counts[i]);
	}
	/* Selector bucket index section (v2, bytes). */
	put32(hdr, index_off);
	put32(hdr, index_count);
	while (hdr->len < DTK_CSS_BINARY_HEADER_SIZE)
		put32(hdr, 0);
	g_assert(hdr->len == DTK_CSS_BINARY_HEADER_SIZE);
	g_byte_array_append(out, hdr->data, hdr->len);
	for (gsize i = 0; i < G_N_ELEMENTS(sections); i++)
		g_byte_array_append(out, sections[i].data, sections[i].len);
	g_byte_array_append(out, selector_index->data, selector_index->len);
	g_byte_array_unref(selector_index);
	guint32 checksum = crc32_bytes(out->data + DTK_CSS_BINARY_HEADER_SIZE,
				       out->len - DTK_CSS_BINARY_HEADER_SIZE);
	/* Patch checksum at offset 20. */
	out->data[20] = (guint8)checksum;
	out->data[21] = (guint8)(checksum >> 8);
	out->data[22] = (guint8)(checksum >> 16);
	out->data[23] = (guint8)(checksum >> 24);
	g_byte_array_unref(hdr);
	gsize final_len = out->len;
	guint8 *final_data = g_byte_array_free(out, FALSE);
	g_hash_table_unref(c.string_map);
	g_byte_array_unref(c.strings);
	g_byte_array_unref(c.classes);
	g_byte_array_unref(c.compounds);
	g_byte_array_unref(c.nots);
	g_byte_array_unref(c.parts);
	g_byte_array_unref(c.selectors);
	g_byte_array_unref(c.rules);
	g_byte_array_unref(c.decls);
	g_byte_array_unref(c.exprs);
	g_byte_array_unref(c.named);
	g_byte_array_unref(c.keyframes);
	g_byte_array_unref(c.frames);
	return g_bytes_new_take(final_data, final_len);
}
