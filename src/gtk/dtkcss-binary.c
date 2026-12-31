/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Runtime loader/validator and canonical CSS serializer for the compiled
 * .dtkcss binary stylesheet format.  All multi-byte fields are little
 * endian; every section offset/count, string reference, table index and
 * expression edge is validated before a stylesheet becomes usable.
 */
#include "dtkcss-private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static guint16 rd16(const guint8 *p)
{
	return (guint16)((guint16)p[0] | ((guint16)p[1] << 8));
}

static guint32 rd32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) | ((guint32)p[2] << 16) |
	       ((guint32)p[3] << 24);
}

static double rdf64(const guint8 *p)
{
	guint64 bits = 0;
	for (int i = 0; i < 8; i++)
		bits |= ((guint64)p[i]) << (8 * i);
	double d;
	memcpy(&d, &bits, sizeof(d));
	return d;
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

static gboolean fail_bin(GError **error, const char *msg)
{
	if (error && !*error)
		g_set_error(error, DTK_CSS_ERROR, 0, "invalid compiled CSS: %s", msg);
	return FALSE;
}

static gboolean section_ok(gsize total, guint32 off, guint32 count, guint32 elem,
			   const guint8 **ptr_out, GError **error, const char *name)
{
	guint64 end = (guint64)off + (guint64)count * elem;
	if (off < DTK_CSS_BINARY_HEADER_SIZE || end > total || off > total) {
		char msg[96];
		g_snprintf(msg, sizeof(msg), "%s section out of bounds", name);
		return fail_bin(error, msg);
	}
	*ptr_out = NULL;
	return TRUE;
}

static gboolean string_ref_ok(const DtkCssBinary *bin, guint32 ref)
{
	if (ref >= bin->strings_size)
		return FALSE;
	if (ref != 0 && bin->strings[ref - 1] != '\0')
		return FALSE;
	return memchr(bin->strings + ref, '\0', bin->strings_size - ref) != NULL;
}

static gboolean validate_expr(const DtkCssBinary *bin, guint32 idx, guint16 *depth,
			      int stack_depth, GError **error, const char *where)
{
	if (idx >= bin->expr_count)
		return fail_bin(error, where);
	if (stack_depth > (int)DTK_CSS_EXPR_MAX_DEPTH + 2)
		return fail_bin(error, "expression nesting exceeds limit");
	if (depth[idx] != 0)
		return TRUE;
	const guint8 *p = bin->exprs + (gsize)idx * DTK_CSS_BIN_EXPR_SIZE;
	guint8 op = p[0];
	guint8 unit = p[1];
	guint32 a = rd32(p + 4);
	guint32 b = rd32(p + 8);
	guint32 c = rd32(p + 12);
	guint32 extra = rd32(p + 16);
	guint32 extra2 = rd32(p + 20);
	double num = rdf64(p + 16);
	guint16 d = 1;
	if (op <= DTK_CSS_EXPR_NONE || op >= DTK_CSS_EXPR_OP_COUNT)
		return fail_bin(error, "unknown expression opcode");
	switch (op) {
	case DTK_CSS_EXPR_COLOR:
		break;
	case DTK_CSS_EXPR_NUMBER:
		if (!isfinite(num))
			return fail_bin(error, "non-finite expression number");
		break;
	case DTK_CSS_EXPR_DIMENSION:
		if (unit >= DTK_CSS_UNIT_COUNT || !isfinite(num))
			return fail_bin(error, "bad dimension expression");
		break;
	case DTK_CSS_EXPR_PERCENT:
		if (!isfinite(num))
			return fail_bin(error, "non-finite percentage");
		break;
	case DTK_CSS_EXPR_IDENT:
	case DTK_CSS_EXPR_OPAQUE:
	case DTK_CSS_EXPR_NAMED_COLOR:
		if (!string_ref_ok(bin, a))
			return fail_bin(error, "bad expression string reference");
		break;
	case DTK_CSS_EXPR_VAR:
		if (!string_ref_ok(bin, a))
			return fail_bin(error, "bad var() name reference");
		if (b != DTK_CSS_EXPR_NONE_IDX) {
			if (b >= idx)
				return fail_bin(error, "var() fallback must precede node");
			if (!validate_expr(bin, b, depth, stack_depth + 1, error, "bad var() fallback"))
				return FALSE;
			if ((guint32)depth[b] + 1 > d)
				d = (guint16)(depth[b] + 1);
		}
		break;
	case DTK_CSS_EXPR_ADD:
	case DTK_CSS_EXPR_SUB:
	case DTK_CSS_EXPR_MUL:
	case DTK_CSS_EXPR_DIV:
	case DTK_CSS_EXPR_MIN:
	case DTK_CSS_EXPR_MAX:
		if (a >= idx || b >= idx)
			return fail_bin(error, "expression operand must precede node");
		if (!validate_expr(bin, a, depth, stack_depth + 1, error, "bad expression operand") ||
		    !validate_expr(bin, b, depth, stack_depth + 1, error, "bad expression operand"))
			return FALSE;
		d = (guint16)(MAX(depth[a], depth[b]) + 1);
		break;
	case DTK_CSS_EXPR_NEG:
	case DTK_CSS_EXPR_ALPHA:
	case DTK_CSS_EXPR_SHADE:
	case DTK_CSS_EXPR_LIGHTER:
	case DTK_CSS_EXPR_DARKER:
		if (a >= idx)
			return fail_bin(error, "expression operand must precede node");
		if (!validate_expr(bin, a, depth, stack_depth + 1, error, "bad expression operand"))
			return FALSE;
		if (op == DTK_CSS_EXPR_ALPHA || op == DTK_CSS_EXPR_SHADE) {
			if (b >= idx)
				return fail_bin(error, "expression operand must precede node");
			if (!validate_expr(bin, b, depth, stack_depth + 1, error, "bad expression operand"))
				return FALSE;
			d = (guint16)(MAX(depth[a], depth[b]) + 1);
		} else {
			d = (guint16)(depth[a] + 1);
		}
		break;
	case DTK_CSS_EXPR_CLAMP:
	case DTK_CSS_EXPR_MIX:
		if (a >= idx || b >= idx || c >= idx)
			return fail_bin(error, "expression operand must precede node");
		if (!validate_expr(bin, a, depth, stack_depth + 1, error, "bad expression operand") ||
		    !validate_expr(bin, b, depth, stack_depth + 1, error, "bad expression operand") ||
		    !validate_expr(bin, c, depth, stack_depth + 1, error, "bad expression operand"))
			return FALSE;
		d = (guint16)(MAX(MAX(depth[a], depth[b]), depth[c]) + 1);
		break;
	case DTK_CSS_EXPR_QUAD:
		if (unit < 1 || unit > 4 || rd32(p + 20) != 0)
			return fail_bin(error, "bad quad expression payload");
		if (a >= idx || b >= idx || c >= idx || extra >= idx)
			return fail_bin(error, "expression operand must precede node");
		if (!validate_expr(bin, a, depth, stack_depth + 1, error, "bad expression operand") ||
		    !validate_expr(bin, b, depth, stack_depth + 1, error, "bad expression operand") ||
		    !validate_expr(bin, c, depth, stack_depth + 1, error, "bad expression operand") ||
		    !validate_expr(bin, extra, depth, stack_depth + 1, error, "bad expression operand"))
			return FALSE;
		d = (guint16)(MAX(MAX(depth[a], depth[b]),
				  MAX(depth[c], depth[extra])) + 1);
		break;
	case DTK_CSS_EXPR_BORDER:
		if (unit > DTK_CSS_BORDER_STYLE_SOLID || c != 0 ||
		    rd32(p + 20) != 0)
			return fail_bin(error, "bad border expression payload");
		d = 1;
		if (a != DTK_CSS_EXPR_NONE_IDX) {
			if (a >= idx)
				return fail_bin(error, "expression operand must precede node");
			if (!validate_expr(bin, a, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[a] + 1 > d)
				d = (guint16)(depth[a] + 1);
		}
		if (b != DTK_CSS_EXPR_NONE_IDX) {
			if (b >= idx)
				return fail_bin(error, "expression operand must precede node");
			if (!validate_expr(bin, b, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[b] + 1 > d)
				d = (guint16)(depth[b] + 1);
		}
		break;
	case DTK_CSS_EXPR_CURRENT_COLOR:
		break;
	case DTK_CSS_EXPR_OUTLINE:
		if (unit > DTK_CSS_BORDER_STYLE_SOLID || c != 0 || extra != 0 ||
		    extra2 != 0)
			return fail_bin(error, "bad outline expression payload");
		d = 1;
		if (a != DTK_CSS_EXPR_NONE_IDX) {
			if (a >= idx ||
			    !validate_expr(bin, a, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[a] + 1 > d)
				d = (guint16)(depth[a] + 1);
		}
		if (b != DTK_CSS_EXPR_NONE_IDX) {
			if (b >= idx ||
			    !validate_expr(bin, b, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[b] + 1 > d)
				d = (guint16)(depth[b] + 1);
		}
		break;
	case DTK_CSS_EXPR_GRADIENT:
		if ((unit & ~DTK_CSS_GRADIENT_FLAG_MASK) != 0 || extra2 != 0)
			return fail_bin(error, "bad gradient expression payload");
		if (a >= idx || b >= idx ||
		    !validate_expr(bin, a, depth, stack_depth + 1, error,
				   "bad expression operand") ||
		    !validate_expr(bin, b, depth, stack_depth + 1, error,
				   "bad expression operand"))
			return FALSE;
		d = (guint16)(MAX(depth[a], depth[b]) + 1);
		if (c != DTK_CSS_EXPR_NONE_IDX) {
			if (c >= idx ||
			    !validate_expr(bin, c, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[c] + 1 > d)
				d = (guint16)(depth[c] + 1);
		}
		if (extra != DTK_CSS_EXPR_NONE_IDX) {
			if (extra >= idx ||
			    !validate_expr(bin, extra, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[extra] + 1 > d)
				d = (guint16)(depth[extra] + 1);
		}
		break;
	case DTK_CSS_EXPR_SHADOW_LAYER:
		if (unit > DTK_CSS_SHADOW_INSET)
			return fail_bin(error, "bad shadow layer payload");
		if (a >= idx || b >= idx || c >= idx || extra >= idx ||
		    !validate_expr(bin, a, depth, stack_depth + 1, error,
				   "bad expression operand") ||
		    !validate_expr(bin, b, depth, stack_depth + 1, error,
				   "bad expression operand") ||
		    !validate_expr(bin, c, depth, stack_depth + 1, error,
				   "bad expression operand") ||
		    !validate_expr(bin, extra, depth, stack_depth + 1, error,
				   "bad expression operand"))
			return FALSE;
		d = (guint16)(MAX(MAX(depth[a], depth[b]),
				  MAX(depth[c], depth[extra])) + 1);
		if (extra2 != DTK_CSS_EXPR_NONE_IDX) {
			if (extra2 >= idx ||
			    !validate_expr(bin, extra2, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[extra2] + 1 > d)
				d = (guint16)(depth[extra2] + 1);
		}
		break;
	case DTK_CSS_EXPR_SHADOW_LIST:
		if (unit != 0 || c != 0 || extra != 0 || extra2 != 0)
			return fail_bin(error, "bad shadow list payload");
		if (a >= idx ||
		    !validate_expr(bin, a, depth, stack_depth + 1, error,
				   "bad expression operand"))
			return FALSE;
		d = (guint16)(depth[a] + 1);
		if (b != DTK_CSS_EXPR_NONE_IDX) {
			if (b >= idx ||
			    !validate_expr(bin, b, depth, stack_depth + 1, error,
					   "bad expression operand"))
				return FALSE;
			if ((guint32)depth[b] + 1 > d)
				d = (guint16)(depth[b] + 1);
		}
		break;
	default:
		return fail_bin(error, "unknown expression opcode");
	}
	if (d > DTK_CSS_EXPR_MAX_DEPTH)
		return fail_bin(error, "expression exceeds maximum depth");
	depth[idx] = d;
	return TRUE;
}

static gboolean validate_compound(const DtkCssBinary *bin, guint32 ci, GError **error)
{
	if (ci >= bin->compound_count)
		return fail_bin(error, "compound index out of range");
	const guint8 *p = bin->compounds + (gsize)ci * DTK_CSS_BIN_COMPOUND_SIZE;
	guint32 element_ref = rd32(p + 0);
	guint32 id_ref = rd32(p + 4);
	guint32 class_start = rd32(p + 8);
	guint32 not_start = rd32(p + 12);
	guint16 class_count = rd16(p + 24);
	guint16 not_count = rd16(p + 26);
	if (element_ref && !string_ref_ok(bin, element_ref))
		return fail_bin(error, "bad compound element reference");
	if (id_ref && !string_ref_ok(bin, id_ref))
		return fail_bin(error, "bad compound id reference");
	if ((guint64)class_start + class_count > bin->class_count)
		return fail_bin(error, "compound class range out of bounds");
	if ((guint64)not_start + not_count > bin->not_count)
		return fail_bin(error, "compound :not() range out of bounds");
	for (guint i = 0; i < class_count; i++) {
		guint32 ref = rd32(bin->classes + (gsize)(class_start + i) * 4);
		if (!string_ref_ok(bin, ref))
			return fail_bin(error, "bad class string reference");
	}
	return TRUE;
}

DtkCssBinary *dtk_css_binary_load(GBytes *bytes, GError **error)
{
	if (!bytes)
		return NULL;
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	if (!data || len < DTK_CSS_BINARY_HEADER_SIZE) {
		fail_bin(error, "truncated header");
		return NULL;
	}
	if (memcmp(data, DTK_CSS_BINARY_MAGIC, 8) != 0) {
		fail_bin(error, "bad magic");
		return NULL;
	}
	guint32 version = rd32(data + 8);
	guint32 header_size = rd32(data + 12);
	guint32 total_size = rd32(data + 16);
	guint32 checksum = rd32(data + 20);
	guint32 endian = rd32(data + 24);
	if (version < DTK_CSS_BINARY_VERSION_MIN || version > DTK_CSS_BINARY_VERSION) {
		fail_bin(error, "unsupported version");
		return NULL;
	}
	if (endian != DTK_CSS_BINARY_ENDIAN_TAG) {
		fail_bin(error, "bad endianness tag");
		return NULL;
	}
	if (header_size != DTK_CSS_BINARY_HEADER_SIZE || total_size != len ||
	    total_size < header_size) {
		fail_bin(error, "bad header/total size");
		return NULL;
	}
	if (crc32_bytes(data + header_size, total_size - header_size) != checksum) {
		fail_bin(error, "checksum mismatch");
		return NULL;
	}

	DtkCssBinary *bin = g_new0(DtkCssBinary, 1);
	bin->bytes = g_bytes_ref(bytes);
	bin->data = data;
	bin->len = len;
	bin->version = version;
	guint32 off;
	guint32 count;
#define LOAD_SECTION(field, off_field, cnt_field, elem, name)                 \
	off = rd32(data + (off_field));                                       \
	count = rd32(data + (cnt_field));                                     \
	if (!section_ok(total_size, off, count, (elem), &bin->field, error,   \
			(name))) {                                            \
		dtk_css_binary_free(bin);                                     \
		return NULL;                                                  \
	}                                                                     \
	if (off < total_size || count == 0)                                   \
		bin->field = data + off;

	/* strings */
	off = rd32(data + 32);
	count = rd32(data + 36);
	if (!section_ok(total_size, off, count, 1, &bin->strings, error, "string")) {
		dtk_css_binary_free(bin);
		return NULL;
	}
	bin->strings = data + off;
	bin->strings_size = count;
	if (count == 0 || bin->strings[0] != '\0') {
		fail_bin(error, "string pool must start with NUL");
		dtk_css_binary_free(bin);
		return NULL;
	}

	LOAD_SECTION(classes, 40, 44, 4, "class");
	bin->class_count = rd32(data + 44);
	LOAD_SECTION(compounds, 48, 52, DTK_CSS_BIN_COMPOUND_SIZE, "compound");
	bin->compound_count = rd32(data + 52);
	LOAD_SECTION(nots, 56, 60, 4, "not");
	bin->not_count = rd32(data + 60);
	LOAD_SECTION(parts, 64, 68, DTK_CSS_BIN_PART_SIZE, "selector part");
	bin->part_count = rd32(data + 68);
	LOAD_SECTION(selectors, 72, 76, DTK_CSS_BIN_SELECTOR_SIZE, "selector");
	bin->selector_count = rd32(data + 76);
	LOAD_SECTION(rules, 80, 84, DTK_CSS_BIN_RULE_SIZE, "rule");
	bin->rule_count = rd32(data + 84);
	LOAD_SECTION(decls, 88, 92, DTK_CSS_BIN_DECL_SIZE, "declaration");
	bin->decl_count = rd32(data + 92);
	LOAD_SECTION(exprs, 96, 100, DTK_CSS_BIN_EXPR_SIZE, "expression");
	bin->expr_count = rd32(data + 100);
	LOAD_SECTION(named_colors, 104, 108, DTK_CSS_BIN_NAMED_SIZE, "named color");
	bin->named_color_count = rd32(data + 108);
	LOAD_SECTION(keyframes, 112, 116, DTK_CSS_BIN_KEYFRAMES_SIZE, "keyframes");
	bin->keyframe_count = rd32(data + 116);
	LOAD_SECTION(frames, 120, 124, DTK_CSS_BIN_FRAME_SIZE, "keyframe frame");
	bin->frame_count = rd32(data + 124);
	off = rd32(data + 128);
	count = rd32(data + 132);
	if (version == 1) {
		if (count != 0) {
			fail_bin(error, "v1 stylesheet must not contain selector index");
			dtk_css_binary_free(bin);
			return NULL;
		}
	} else {
		if (count == 0 || !section_ok(total_size, off, count, 1, &bin->index,
					      error, "selector index")) {
			fail_bin(error, "missing or invalid selector index");
			dtk_css_binary_free(bin);
			return NULL;
		}
		bin->index = data + off;
		bin->index_count = count;
	}
	/* Empty sections still point inside the buffer (never dereferenced). */
	if (bin->classes == NULL) bin->classes = data + header_size;
	if (bin->compounds == NULL) bin->compounds = data + header_size;
	if (bin->nots == NULL) bin->nots = data + header_size;
	if (bin->parts == NULL) bin->parts = data + header_size;
	if (bin->selectors == NULL) bin->selectors = data + header_size;
	if (bin->rules == NULL) bin->rules = data + header_size;
	if (bin->decls == NULL) bin->decls = data + header_size;
	if (bin->exprs == NULL) bin->exprs = data + header_size;
	if (bin->named_colors == NULL) bin->named_colors = data + header_size;
	if (bin->keyframes == NULL) bin->keyframes = data + header_size;
	if (bin->frames == NULL) bin->frames = data + header_size;

	if (bin->expr_count > DTK_CSS_EXPR_MAX_NODES) {
		fail_bin(error, "too many expression nodes");
		dtk_css_binary_free(bin);
		return NULL;
	}

	/* Validate classes/nots/compounds/parts/selectors/rules/decls. */
	for (guint32 i = 0; i < bin->class_count; i++) {
		guint32 ref = rd32(bin->classes + (gsize)i * 4);
		if (!string_ref_ok(bin, ref)) {
			fail_bin(error, "bad class string reference");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->not_count; i++) {
		guint32 ci = rd32(bin->nots + (gsize)i * 4);
		if (ci >= bin->compound_count) {
			fail_bin(error, "not compound index out of range");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->compound_count; i++) {
		if (!validate_compound(bin, i, error)) {
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	/* :not() arguments must themselves be simple compounds (no nested). */
	for (guint32 i = 0; i < bin->not_count; i++) {
		guint32 ci = rd32(bin->nots + (gsize)i * 4);
		const guint8 *cp = bin->compounds + (gsize)ci * DTK_CSS_BIN_COMPOUND_SIZE;
		if (rd16(cp + 26) != 0) {
			fail_bin(error, "nested :not() compound");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->part_count; i++) {
		const guint8 *p = bin->parts + (gsize)i * DTK_CSS_BIN_PART_SIZE;
		if (rd32(p) >= bin->compound_count || p[4] > DTK_CSS_COMB_LATER_SIBLING) {
			fail_bin(error, "bad selector part");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->selector_count; i++) {
		const guint8 *p = bin->selectors + (gsize)i * DTK_CSS_BIN_SELECTOR_SIZE;
		guint32 start = rd32(p);
		guint16 n = rd16(p + 4);
		if (n == 0 || (guint64)start + n > bin->part_count) {
			fail_bin(error, "selector part range out of bounds");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->rule_count; i++) {
		const guint8 *p = bin->rules + (gsize)i * DTK_CSS_BIN_RULE_SIZE;
		guint32 ss = rd32(p), sc = rd32(p + 4), ds = rd32(p + 8), dc = rd32(p + 12);
		if (sc == 0 || dc == 0 || (guint64)ss + sc > bin->selector_count ||
		    (guint64)ds + dc > bin->decl_count) {
			fail_bin(error, "rule range out of bounds");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	guint16 *depth = g_new0(guint16, bin->expr_count ? bin->expr_count : 1);
	for (guint32 i = 0; i < bin->expr_count; i++) {
		if (!validate_expr(bin, i, depth, 0, error, "expression node invalid")) {
			g_free(depth);
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	g_free(depth);
	for (guint32 i = 0; i < bin->expr_count; i++) {
		const guint8 *p = bin->exprs + (gsize)i * DTK_CSS_BIN_EXPR_SIZE;
		guint8 op = p[0];
		guint32 a = rd32(p + 4), b = rd32(p + 8), c = rd32(p + 12);
		if (op == DTK_CSS_EXPR_VAR && b != DTK_CSS_EXPR_NONE_IDX &&
		    b >= i) {
			fail_bin(error, "bad var fallback index");
			dtk_css_binary_free(bin);
			return NULL;
		}
		if ((op == DTK_CSS_EXPR_CLAMP || op == DTK_CSS_EXPR_MIX) &&
		    (a >= i || b >= i || c >= i)) {
			fail_bin(error, "bad expr child index");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->decl_count; i++) {
		const guint8 *p = bin->decls + (gsize)i * DTK_CSS_BIN_DECL_SIZE;
		guint32 name_ref = rd32(p), expr = rd32(p + 4);
		guint16 prop = rd16(p + 12);
		if (prop >= DTK_CSS_PROP_COUNT || expr >= bin->expr_count) {
			fail_bin(error, "bad declaration property/expression");
			dtk_css_binary_free(bin);
			return NULL;
		}
		if (prop == DTK_CSS_PROP_UNKNOWN &&
		    (!string_ref_ok(bin, name_ref) || name_ref == 0 ||
		     bin->strings[name_ref] == '\0')) {
			fail_bin(error, "bad declaration name reference");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->named_color_count; i++) {
		const guint8 *p = bin->named_colors + (gsize)i * DTK_CSS_BIN_NAMED_SIZE;
		guint32 nref = rd32(p), expr = rd32(p + 4);
		if (!string_ref_ok(bin, nref) || nref == 0 || bin->strings[nref] == '\0' ||
		    expr >= bin->expr_count) {
			fail_bin(error, "bad named color entry");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->keyframe_count; i++) {
		const guint8 *p = bin->keyframes + (gsize)i * DTK_CSS_BIN_KEYFRAMES_SIZE;
		guint32 nref = rd32(p), fs = rd32(p + 4), fc = rd32(p + 8);
		if (!string_ref_ok(bin, nref) || nref == 0 || bin->strings[nref] == '\0' ||
		    (guint64)fs + fc > bin->frame_count) {
			fail_bin(error, "bad keyframes entry");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	for (guint32 i = 0; i < bin->frame_count; i++) {
		const guint8 *p = bin->frames + (gsize)i * DTK_CSS_BIN_FRAME_SIZE;
		double offset = rdf64(p);
		guint32 ds = rd32(p + 8), dc = rd32(p + 12);
		if (!isfinite(offset) || offset < 0.0 || offset > 1.0 || dc == 0 ||
		    (guint64)ds + dc > bin->decl_count) {
			fail_bin(error, "bad keyframe frame");
			dtk_css_binary_free(bin);
			return NULL;
		}
	}
	if (bin->index_count > 0) {
		if (bin->index_count < DTK_CSS_BIN_INDEX_HEADER_SIZE ||
		    memcmp(bin->index, DTK_CSS_BIN_INDEX_MAGIC,
			   DTK_CSS_BIN_INDEX_MAGIC_SIZE) != 0) {
			fail_bin(error, "bad selector index header");
			dtk_css_binary_free(bin);
			return NULL;
		}
		guint32 bucket_count = rd32(bin->index + 8);
		guint32 rule_count = rd32(bin->index + 12);
		guint32 reserved = rd32(bin->index + 16);
		guint64 expected = (guint64)DTK_CSS_BIN_INDEX_HEADER_SIZE +
				   (guint64)bucket_count * DTK_CSS_BIN_INDEX_BUCKET_SIZE +
				   (guint64)rule_count * 4;
		if (reserved != 0 || expected != bin->index_count ||
		    (guint64)bucket_count * DTK_CSS_BIN_INDEX_BUCKET_SIZE >
			    G_MAXUINT32) {
			fail_bin(error, "bad selector index size");
			dtk_css_binary_free(bin);
			return NULL;
		}
		const guint8 *buckets = bin->index + DTK_CSS_BIN_INDEX_HEADER_SIZE;
		const guint8 *rules = buckets +
				      (gsize)bucket_count * DTK_CSS_BIN_INDEX_BUCKET_SIZE;
		guint8 *seen = g_new0(guint8, bin->rule_count ? bin->rule_count : 1);
		guint8 prev_kind = 0;
		const char *prev_key = NULL;
		gboolean first = TRUE;
		gboolean index_ok = TRUE;
		for (guint32 i = 0; i < bucket_count && index_ok; i++) {
			const guint8 *bp = buckets + (gsize)i * DTK_CSS_BIN_INDEX_BUCKET_SIZE;
			guint8 kind = bp[0];
			guint32 key_ref = rd32(bp + 4);
			guint32 rs = rd32(bp + 8);
			guint32 rc = rd32(bp + 12);
			if (bp[1] || bp[2] || bp[3] || kind > DTK_CSS_INDEX_CLASS) {
				index_ok = FALSE;
				break;
			}
			const char *key = NULL;
			if (kind == DTK_CSS_INDEX_FALLBACK) {
				if (key_ref != 0) {
					index_ok = FALSE;
					break;
				}
			} else {
				if (key_ref == 0 || !string_ref_ok(bin, key_ref) ||
				    bin->strings[key_ref] == '\0') {
					index_ok = FALSE;
					break;
				}
				key = (const char *)(bin->strings + key_ref);
			}
			if (!first) {
				int cmp = kind == prev_kind ? strcmp(key ? key : "",
								     prev_key ? prev_key : "") :
							      (kind < prev_kind ? -1 : 1);
				if (cmp <= 0) {
					index_ok = FALSE;
					break;
				}
			}
			first = FALSE;
			prev_kind = kind;
			prev_key = key;
			if ((guint64)rs + rc > rule_count ||
			    (rc == 0 && kind != DTK_CSS_INDEX_FALLBACK)) {
				index_ok = FALSE;
				break;
			}
			guint32 prev_rule = 0;
			for (guint32 j = 0; j < rc; j++) {
				guint32 r = rd32(rules + (gsize)(rs + j) * 4);
				if (r >= bin->rule_count || (j > 0 && r <= prev_rule)) {
					index_ok = FALSE;
					break;
				}
				prev_rule = r;
				seen[r] = 1;
			}
		}
		for (guint32 r = 0; r < bin->rule_count && index_ok; r++) {
			if (!seen[r])
				index_ok = FALSE;
		}
		g_free(seen);
		if (!index_ok) {
			fail_bin(error, "invalid selector index entries");
			dtk_css_binary_free(bin);
			return NULL;
		}
		bin->index_bucket_count = bucket_count;
		bin->index_rule_count = rule_count;
	}
	return bin;
}

void dtk_css_binary_free(DtkCssBinary *bin)
{
	if (!bin)
		return;
	if (bin->bytes)
		g_bytes_unref(bin->bytes);
	g_free(bin);
}

/* --- Accessors --- */

guint32 dtk_css_binary_rule_count(const DtkCssBinary *bin) { return bin ? bin->rule_count : 0; }

void dtk_css_binary_rule_selectors(const DtkCssBinary *bin, guint32 rule,
				   guint32 *start, guint32 *count)
{
	const guint8 *p = bin->rules + (gsize)rule * DTK_CSS_BIN_RULE_SIZE;
	if (start) *start = rd32(p);
	if (count) *count = rd32(p + 4);
}

void dtk_css_binary_rule_decls(const DtkCssBinary *bin, guint32 rule,
			       guint32 *start, guint32 *count)
{
	const guint8 *p = bin->rules + (gsize)rule * DTK_CSS_BIN_RULE_SIZE;
	if (start) *start = rd32(p + 8);
	if (count) *count = rd32(p + 12);
}

void dtk_css_binary_selector_parts(const DtkCssBinary *bin, guint32 sel,
				   guint32 *start, guint32 *count)
{
	const guint8 *p = bin->selectors + (gsize)sel * DTK_CSS_BIN_SELECTOR_SIZE;
	if (start) *start = rd32(p);
	if (count) *count = rd16(p + 4);
}

void dtk_css_binary_selector_specificity(const DtkCssBinary *bin, guint32 sel,
					 guint *spec_id, guint *spec_class,
					 guint *spec_type)
{
	const guint8 *p = bin->selectors + (gsize)sel * DTK_CSS_BIN_SELECTOR_SIZE;
	if (spec_id) *spec_id = rd32(p + 8);
	if (spec_class) *spec_class = rd32(p + 12);
	if (spec_type) *spec_type = rd32(p + 16);
}

void dtk_css_binary_part(const DtkCssBinary *bin, guint32 part,
			 guint32 *compound_idx, guint *combinator)
{
	const guint8 *p = bin->parts + (gsize)part * DTK_CSS_BIN_PART_SIZE;
	if (compound_idx) *compound_idx = rd32(p);
	if (combinator) *combinator = p[4];
}

void dtk_css_binary_compound(const DtkCssBinary *bin, guint32 ci,
			     DtkCssBinCompound *out)
{
	const guint8 *p = bin->compounds + (gsize)ci * DTK_CSS_BIN_COMPOUND_SIZE;
	guint32 element_ref = rd32(p + 0);
	guint32 id_ref = rd32(p + 4);
	guint16 flags = rd16(p + 30);
	memset(out, 0, sizeof(*out));
	out->element = element_ref ? (const char *)(bin->strings + element_ref) : NULL;
	out->id = id_ref ? (const char *)(bin->strings + id_ref) : NULL;
	out->class_start = rd32(p + 8);
	out->class_count = rd16(p + 24);
	out->not_start = rd32(p + 12);
	out->not_count = rd16(p + 26);
	out->required_states = rd32(p + 16);
	out->forbidden_states = rd32(p + 20);
	out->pseudo_count = rd16(p + 28);
	out->need_ltr = (flags & 1) != 0;
	out->need_rtl = (flags & 2) != 0;
	out->need_first_child = (flags & 4) != 0;
	out->need_last_child = (flags & 8) != 0;
	out->need_only_child = (flags & 16) != 0;
	out->need_root = (flags & 32) != 0;
	out->never_match = (flags & 64) != 0;
}

const char *dtk_css_binary_class(const DtkCssBinary *bin, guint32 class_idx)
{
	guint32 ref = rd32(bin->classes + (gsize)class_idx * 4);
	return (const char *)(bin->strings + ref);
}

guint32 dtk_css_binary_not(const DtkCssBinary *bin, guint32 not_idx)
{
	return rd32(bin->nots + (gsize)not_idx * 4);
}

guint16 dtk_css_binary_decl_prop(const DtkCssBinary *bin, guint32 decl)
{
	return rd16(bin->decls + (gsize)decl * DTK_CSS_BIN_DECL_SIZE + 12);
}

const char *dtk_css_binary_decl_name(const DtkCssBinary *bin, guint32 decl)
{
	const guint8 *p = bin->decls + (gsize)decl * DTK_CSS_BIN_DECL_SIZE;
	guint16 prop = rd16(p + 12);
	if (prop != DTK_CSS_PROP_UNKNOWN) {
		const char *name = dtk_css_property_name(prop);
		if (name)
			return name;
	}
	guint32 ref = rd32(p + 0);
	return (const char *)(bin->strings + ref);
}

gboolean dtk_css_binary_decl_important(const DtkCssBinary *bin, guint32 decl)
{
	return (bin->decls[(gsize)decl * DTK_CSS_BIN_DECL_SIZE + 14] & 1) != 0;
}

guint32 dtk_css_binary_decl_order(const DtkCssBinary *bin, guint32 decl)
{
	return rd32(bin->decls + (gsize)decl * DTK_CSS_BIN_DECL_SIZE + 8);
}

guint32 dtk_css_binary_decl_expr(const DtkCssBinary *bin, guint32 decl)
{
	return rd32(bin->decls + (gsize)decl * DTK_CSS_BIN_DECL_SIZE + 4);
}

static gboolean expr_uses_payload_words(guint8 op)
{
	switch (op) {
	case DTK_CSS_EXPR_QUAD:
	case DTK_CSS_EXPR_OUTLINE:
	case DTK_CSS_EXPR_GRADIENT:
	case DTK_CSS_EXPR_SHADOW_LAYER:
	case DTK_CSS_EXPR_SHADOW_LIST:
		return TRUE;
	default:
		return FALSE;
	}
}

void dtk_css_binary_expr_node(const DtkCssBinary *bin, guint32 idx, DtkCssExprNode *out)
{
	const guint8 *p = bin->exprs + (gsize)idx * DTK_CSS_BIN_EXPR_SIZE;
	out->op = p[0];
	out->unit = p[1];
	out->a = rd32(p + 4);
	out->b = rd32(p + 8);
	out->c = rd32(p + 12);
	gboolean payload = expr_uses_payload_words(out->op);
	out->d = payload ? rd32(p + 16) : 0;
	out->e = payload ? rd32(p + 20) : 0;
	out->num = payload ? 0.0 : rdf64(p + 16);
}

const char *dtk_css_binary_string(const DtkCssBinary *bin, guint32 ref)
{
	return (const char *)(bin->strings + ref);
}

guint32 dtk_css_binary_named_color_count(const DtkCssBinary *bin)
{
	return bin->named_color_count;
}

const char *dtk_css_binary_named_color_name(const DtkCssBinary *bin, guint32 idx)
{
	return (const char *)(bin->strings + rd32(bin->named_colors + (gsize)idx * DTK_CSS_BIN_NAMED_SIZE));
}

guint32 dtk_css_binary_named_color_expr(const DtkCssBinary *bin, guint32 idx)
{
	return rd32(bin->named_colors + (gsize)idx * DTK_CSS_BIN_NAMED_SIZE + 4);
}

gboolean dtk_css_binary_lookup_named_color(const DtkCssBinary *bin, const char *name,
					   guint32 *expr_idx)
{
	if (!bin || !name)
		return FALSE;
	guint32 lo = 0, hi = bin->named_color_count;
	while (lo < hi) {
		guint32 mid = lo + (hi - lo) / 2;
		const char *cur = dtk_css_binary_named_color_name(bin, mid);
		int cmp = strcmp(name, cur);
		if (cmp == 0) {
			if (expr_idx)
				*expr_idx = dtk_css_binary_named_color_expr(bin, mid);
			return TRUE;
		}
		if (cmp < 0)
			hi = mid;
		else
			lo = mid + 1;
	}
	return FALSE;
}

guint32 dtk_css_binary_keyframes_count(const DtkCssBinary *bin)
{
	return bin->keyframe_count;
}

const char *dtk_css_binary_keyframes_name(const DtkCssBinary *bin, guint32 idx)
{
	return (const char *)(bin->strings + rd32(bin->keyframes + (gsize)idx * DTK_CSS_BIN_KEYFRAMES_SIZE));
}

void dtk_css_binary_keyframes_frames(const DtkCssBinary *bin, guint32 idx,
				     guint32 *start, guint32 *count)
{
	const guint8 *p = bin->keyframes + (gsize)idx * DTK_CSS_BIN_KEYFRAMES_SIZE;
	if (start) *start = rd32(p + 4);
	if (count) *count = rd32(p + 8);
}

gboolean dtk_css_binary_lookup_keyframes(const DtkCssBinary *bin, const char *name,
					 guint32 *kf_idx)
{
	if (!bin || !name)
		return FALSE;
	guint32 lo = 0, hi = bin->keyframe_count;
	while (lo < hi) {
		guint32 mid = lo + (hi - lo) / 2;
		const char *cur = dtk_css_binary_keyframes_name(bin, mid);
		int cmp = strcmp(name, cur);
		if (cmp == 0) {
			if (kf_idx)
				*kf_idx = mid;
			return TRUE;
		}
		if (cmp < 0)
			hi = mid;
		else
			lo = mid + 1;
	}
	return FALSE;
}

double dtk_css_binary_frame_offset(const DtkCssBinary *bin, guint32 frame)
{
	return rdf64(bin->frames + (gsize)frame * DTK_CSS_BIN_FRAME_SIZE);
}

void dtk_css_binary_frame_decls(const DtkCssBinary *bin, guint32 frame,
				guint32 *start, guint32 *count)
{
	const guint8 *p = bin->frames + (gsize)frame * DTK_CSS_BIN_FRAME_SIZE;
	if (start) *start = rd32(p + 8);
	if (count) *count = rd32(p + 12);
}

/* --- Selector bucket index accessors --- */

guint32 dtk_css_binary_index_bucket_count(const DtkCssBinary *bin)
{
	return bin ? bin->index_bucket_count : 0;
}

gboolean dtk_css_binary_index_lookup(const DtkCssBinary *bin, guint8 kind,
				     const char *key, guint32 *rule_start,
				     guint32 *rule_count)
{
	if (!bin || !bin->index || bin->index_count == 0)
		return FALSE;
	if (kind == DTK_CSS_INDEX_FALLBACK)
		key = "";
	if (!key)
		return FALSE;
	const guint8 *buckets = bin->index + DTK_CSS_BIN_INDEX_HEADER_SIZE;
	guint32 lo = 0, hi = bin->index_bucket_count;
	while (lo < hi) {
		guint32 mid = lo + (hi - lo) / 2;
		const guint8 *bp = buckets + (gsize)mid * DTK_CSS_BIN_INDEX_BUCKET_SIZE;
		guint8 mk = bp[0];
		const char *mk_key = mk == DTK_CSS_INDEX_FALLBACK ? "" :
			(const char *)(bin->strings + rd32(bp + 4));
		int cmp = kind == mk ? strcmp(key, mk_key) : (kind < mk ? -1 : 1);
		if (cmp == 0) {
			if (rule_start)
				*rule_start = rd32(bp + 8);
			if (rule_count)
				*rule_count = rd32(bp + 12);
			return TRUE;
		}
		if (cmp < 0)
			hi = mid;
		else
			lo = mid + 1;
	}
	return FALSE;
}

guint32 dtk_css_binary_index_rule(const DtkCssBinary *bin, guint32 idx)
{
	const guint8 *rules = bin->index + DTK_CSS_BIN_INDEX_HEADER_SIZE +
			      (gsize)bin->index_bucket_count *
				      DTK_CSS_BIN_INDEX_BUCKET_SIZE;
	return rd32(rules + (gsize)idx * 4);
}

/* --- Canonical CSS serialization --- */

static void append_number(GString *out, double num)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), "%.10g", num);
	g_string_append(out, buf);
}

static void append_expr_string(const DtkCssBinary *bin, guint32 idx, GString *out);

static void append_expr_string(const DtkCssBinary *bin, guint32 idx, GString *out)
{
	DtkCssExprNode n;
	dtk_css_binary_expr_node(bin, idx, &n);
	switch (n.op) {
	case DTK_CSS_EXPR_COLOR:
		if ((n.a >> 24) == 0xffu)
			g_string_append_printf(out, "#%02x%02x%02x",
					       (n.a >> 16) & 0xffu,
					       (n.a >> 8) & 0xffu,
					       n.a & 0xffu);
		else
			g_string_append_printf(out, "#%02x%02x%02x%02x",
					       (n.a >> 16) & 0xffu,
					       (n.a >> 8) & 0xffu,
					       n.a & 0xffu,
					       (n.a >> 24) & 0xffu);
		break;
	case DTK_CSS_EXPR_NUMBER:
		append_number(out, n.num);
		break;
	case DTK_CSS_EXPR_PERCENT:
		append_number(out, n.num);
		g_string_append_c(out, '%');
		break;
	case DTK_CSS_EXPR_DIMENSION: {
		append_number(out, n.num);
		static const char *const units[] = {
			"", "px", "pt", "pc", "em", "rem", "cm", "mm", "in", "%"
		};
		if (n.unit < G_N_ELEMENTS(units))
			g_string_append(out, units[n.unit]);
		break;
	}
	case DTK_CSS_EXPR_IDENT:
	case DTK_CSS_EXPR_OPAQUE:
		g_string_append(out, dtk_css_binary_string(bin, n.a));
		break;
	case DTK_CSS_EXPR_NAMED_COLOR:
		g_string_append_printf(out, "@%s", dtk_css_binary_string(bin, n.a));
		break;
	case DTK_CSS_EXPR_VAR:
		g_string_append_printf(out, "var(%s", dtk_css_binary_string(bin, n.a));
		if (n.b != DTK_CSS_EXPR_NONE_IDX) {
			g_string_append(out, ", ");
			append_expr_string(bin, n.b, out);
		}
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_ADD:
		g_string_append(out, "calc((");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ") + (");
		append_expr_string(bin, n.b, out);
		g_string_append(out, "))");
		break;
	case DTK_CSS_EXPR_SUB:
		g_string_append(out, "calc((");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ") - (");
		append_expr_string(bin, n.b, out);
		g_string_append(out, "))");
		break;
	case DTK_CSS_EXPR_MUL:
		g_string_append(out, "calc((");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ") * (");
		append_expr_string(bin, n.b, out);
		g_string_append(out, "))");
		break;
	case DTK_CSS_EXPR_DIV:
		g_string_append(out, "calc((");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ") / (");
		append_expr_string(bin, n.b, out);
		g_string_append(out, "))");
		break;
	case DTK_CSS_EXPR_NEG:
		g_string_append(out, "calc(-(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, "))");
		break;
	case DTK_CSS_EXPR_MIN:
		g_string_append(out, "min(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_MAX:
		g_string_append(out, "max(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_CLAMP:
		g_string_append(out, "clamp(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.c, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_ALPHA:
		g_string_append(out, "alpha(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_SHADE:
		g_string_append(out, "shade(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_LIGHTER:
		g_string_append(out, "lighter(");
		append_expr_string(bin, n.a, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_DARKER:
		g_string_append(out, "darker(");
		append_expr_string(bin, n.a, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_MIX:
		g_string_append(out, "mix(");
		append_expr_string(bin, n.a, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		g_string_append(out, ", ");
		append_expr_string(bin, n.c, out);
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_QUAD:
		append_expr_string(bin, n.a, out);
		if (n.unit >= 2) {
			g_string_append_c(out, ' ');
			append_expr_string(bin, n.b, out);
		}
		if (n.unit >= 3) {
			g_string_append_c(out, ' ');
			append_expr_string(bin, n.c, out);
		}
		if (n.unit >= 4) {
			g_string_append_c(out, ' ');
			append_expr_string(bin, n.d, out);
		}
		break;
	case DTK_CSS_EXPR_BORDER:
		if (n.unit == DTK_CSS_BORDER_STYLE_NONE) {
			g_string_append(out, "none");
		} else {
			gboolean any = FALSE;
			if (n.a != DTK_CSS_EXPR_NONE_IDX) {
				append_expr_string(bin, n.a, out);
				any = TRUE;
			}
			if (n.unit == DTK_CSS_BORDER_STYLE_SOLID) {
				if (any)
					g_string_append_c(out, ' ');
				g_string_append(out, "solid");
				any = TRUE;
			}
			if (n.b != DTK_CSS_EXPR_NONE_IDX) {
				if (any)
					g_string_append_c(out, ' ');
				append_expr_string(bin, n.b, out);
			}
		}
		break;
	case DTK_CSS_EXPR_CURRENT_COLOR:
		g_string_append(out, "currentColor");
		break;
	case DTK_CSS_EXPR_OUTLINE:
		if (n.unit == DTK_CSS_BORDER_STYLE_NONE) {
			g_string_append(out, "none");
		} else {
			gboolean any = FALSE;
			if (n.a != DTK_CSS_EXPR_NONE_IDX) {
				append_expr_string(bin, n.a, out);
				any = TRUE;
			}
			if (n.unit == DTK_CSS_BORDER_STYLE_SOLID) {
				if (any)
					g_string_append_c(out, ' ');
				g_string_append(out, "solid");
				any = TRUE;
			}
			if (n.b != DTK_CSS_EXPR_NONE_IDX) {
				if (any)
					g_string_append_c(out, ' ');
				append_expr_string(bin, n.b, out);
			}
		}
		break;
	case DTK_CSS_EXPR_GRADIENT:
		g_string_append(out, "linear-gradient(");
		if (n.unit & DTK_CSS_GRADIENT_TO_TOP)
			g_string_append(out, "to top, ");
		append_expr_string(bin, n.a, out);
		if (n.unit & DTK_CSS_GRADIENT_HAS_POS1) {
			g_string_append_c(out, ' ');
			append_expr_string(bin, n.c, out);
			if (!(n.unit & DTK_CSS_GRADIENT_ABS_POS1))
				g_string_append_c(out, '%');
		}
		g_string_append(out, ", ");
		append_expr_string(bin, n.b, out);
		if (n.unit & DTK_CSS_GRADIENT_HAS_POS2) {
			g_string_append_c(out, ' ');
			append_expr_string(bin, n.d, out);
			if (!(n.unit & DTK_CSS_GRADIENT_ABS_POS2))
				g_string_append_c(out, '%');
		}
		g_string_append_c(out, ')');
		break;
	case DTK_CSS_EXPR_SHADOW_LAYER:
		if (n.unit & DTK_CSS_SHADOW_INSET)
			g_string_append(out, "inset ");
		append_expr_string(bin, n.a, out);
		g_string_append_c(out, ' ');
		append_expr_string(bin, n.b, out);
		g_string_append_c(out, ' ');
		append_expr_string(bin, n.c, out);
		g_string_append_c(out, ' ');
		append_expr_string(bin, n.d, out);
		if (n.e != DTK_CSS_EXPR_NONE_IDX) {
			g_string_append_c(out, ' ');
			append_expr_string(bin, n.e, out);
		}
		break;
	case DTK_CSS_EXPR_SHADOW_LIST:
		append_expr_string(bin, n.a, out);
		if (n.b != DTK_CSS_EXPR_NONE_IDX) {
			g_string_append(out, ", ");
			append_expr_string(bin, n.b, out);
		}
		break;
	default:
		break;
	}
}

char *dtk_css_binary_expr_to_string(const DtkCssBinary *bin, guint32 expr_idx)
{
	GString *out = g_string_new(NULL);
	append_expr_string(bin, expr_idx, out);
	return g_string_free(out, FALSE);
}

static void append_compound(const DtkCssBinary *bin, guint32 ci, GString *out);

static void append_compound(const DtkCssBinary *bin, guint32 ci, GString *out)
{
	DtkCssBinCompound c;
	dtk_css_binary_compound(bin, ci, &c);
	gboolean any = FALSE;
	if (c.element) {
		g_string_append(out, c.element);
		any = TRUE;
	}
	if (c.id) {
		g_string_append_c(out, '#');
		g_string_append(out, c.id);
		any = TRUE;
	}
	for (guint32 i = 0; i < c.class_count; i++) {
		g_string_append_c(out, '.');
		g_string_append(out, dtk_css_binary_class(bin, c.class_start + i));
		any = TRUE;
	}
	struct {
		guint32 bit;
		const char *pseudo;
	} states[] = {
		{ DTK_CSS_STATE_ACTIVE, ":active" },
		{ DTK_CSS_STATE_PRELIGHT, ":hover" },
		{ DTK_CSS_STATE_SELECTED, ":selected" },
		{ DTK_CSS_STATE_INSENSITIVE, ":disabled" },
		{ DTK_CSS_STATE_INCONSISTENT, ":indeterminate" },
		{ DTK_CSS_STATE_FOCUSED, ":focus" },
		{ DTK_CSS_STATE_BACKDROP, ":backdrop" },
		{ DTK_CSS_STATE_FOCUS_VISIBLE, ":focus-visible" },
		{ DTK_CSS_STATE_FOCUS_WITHIN, ":focus-within" },
		{ DTK_CSS_STATE_CHECKED, ":checked" },
		{ DTK_CSS_STATE_DROP_ACTIVE, ":drop(active)" },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(states); i++) {
		if (c.required_states & states[i].bit) {
			g_string_append(out, states[i].pseudo);
			any = TRUE;
		}
	}
	if (c.need_ltr) {
		g_string_append(out, ":dir(ltr)");
		any = TRUE;
	}
	if (c.need_rtl) {
		g_string_append(out, ":dir(rtl)");
		any = TRUE;
	}
	if (c.need_first_child) {
		g_string_append(out, ":first-child");
		any = TRUE;
	}
	if (c.need_last_child) {
		g_string_append(out, ":last-child");
		any = TRUE;
	}
	if (c.need_only_child) {
		g_string_append(out, ":only-child");
		any = TRUE;
	}
	if (c.need_root) {
		g_string_append(out, ":root");
		any = TRUE;
	}
	if (c.never_match) {
		g_string_append(out, ":link");
		any = TRUE;
	}
	for (guint32 i = 0; i < c.not_count; i++) {
		guint32 inner = dtk_css_binary_not(bin, c.not_start + i);
		g_string_append(out, ":not(");
		append_compound(bin, inner, out);
		g_string_append_c(out, ')');
		any = TRUE;
	}
	if (!any)
		g_string_append_c(out, '*');
}

static void append_selector(const DtkCssBinary *bin, guint32 sel, GString *out)
{
	guint32 start = 0, count = 0;
	dtk_css_binary_selector_parts(bin, sel, &start, &count);
	for (guint32 i = 0; i < count; i++) {
		guint32 ci = 0;
		guint comb = 0;
		dtk_css_binary_part(bin, start + i, &ci, &comb);
		if (i > 0) {
			guint prev_comb = 0;
			guint32 dummy = 0;
			dtk_css_binary_part(bin, start + i - 1, &dummy, &prev_comb);
			switch (prev_comb) {
			case DTK_CSS_COMB_DESCENDANT: g_string_append_c(out, ' '); break;
			case DTK_CSS_COMB_CHILD: g_string_append(out, " > "); break;
			case DTK_CSS_COMB_NEXT_SIBLING: g_string_append(out, " + "); break;
			case DTK_CSS_COMB_LATER_SIBLING: g_string_append(out, " ~ "); break;
			default: break;
			}
		}
		append_compound(bin, ci, out);
	}
}

char *dtk_css_binary_to_string(const DtkCssBinary *bin)
{
	GString *out = g_string_new(NULL);
	for (guint32 i = 0; i < bin->named_color_count; i++) {
		guint32 expr = dtk_css_binary_named_color_expr(bin, i);
		g_string_append_printf(out, "@define-color %s ",
				       dtk_css_binary_named_color_name(bin, i));
		append_expr_string(bin, expr, out);
		g_string_append(out, ";\n");
	}
	for (guint32 i = 0; i < bin->keyframe_count; i++) {
		guint32 fs = 0, fc = 0;
		dtk_css_binary_keyframes_frames(bin, i, &fs, &fc);
		g_string_append_printf(out, "@keyframes %s {\n",
				       dtk_css_binary_keyframes_name(bin, i));
		for (guint32 f = 0; f < fc; f++) {
			guint32 ds = 0, dc = 0;
			dtk_css_binary_frame_decls(bin, fs + f, &ds, &dc);
			double off = dtk_css_binary_frame_offset(bin, fs + f);
			g_string_append(out, "  ");
			append_number(out, off * 100.0);
			g_string_append(out, "% {\n");
			for (guint32 d = 0; d < dc; d++) {
				guint32 di = ds + d;
				g_string_append_printf(out, "    %s: ",
						       dtk_css_binary_decl_name(bin, di));
				append_expr_string(bin, dtk_css_binary_decl_expr(bin, di), out);
				if (dtk_css_binary_decl_important(bin, di))
					g_string_append(out, " !important");
				g_string_append(out, ";\n");
			}
			g_string_append(out, "  }\n");
		}
		g_string_append(out, "}\n");
	}
	for (guint32 r = 0; r < bin->rule_count; r++) {
		guint32 ss = 0, sc = 0, ds = 0, dc = 0;
		dtk_css_binary_rule_selectors(bin, r, &ss, &sc);
		dtk_css_binary_rule_decls(bin, r, &ds, &dc);
		for (guint32 s = 0; s < sc; s++) {
			if (s)
				g_string_append(out, ", ");
			append_selector(bin, ss + s, out);
		}
		g_string_append(out, " {\n");
		for (guint32 d = 0; d < dc; d++) {
			guint32 di = ds + d;
			g_string_append_printf(out, "  %s: ",
					       dtk_css_binary_decl_name(bin, di));
			append_expr_string(bin, dtk_css_binary_decl_expr(bin, di), out);
			if (dtk_css_binary_decl_important(bin, di))
				g_string_append(out, " !important");
			g_string_append(out, ";\n");
		}
		g_string_append(out, "}\n");
	}
	return g_string_free(out, FALSE);
}
