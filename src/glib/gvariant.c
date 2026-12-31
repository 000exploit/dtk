/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GVariant implementation: full typed variant tree covering basic
 * types, strings, object paths, signatures, variants, maybe types, arrays,
 * tuples, dictionary entries and dictionaries, with GLib-compatible
 * floating references, builders, iterators, GVariantDict, format-string
 * conversions, text parser/printer and normal-form wire serialization.
 */
#include <glib.h>

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Internal variant representation                                     */
/* ------------------------------------------------------------------ */

typedef struct DTKSerialized {
	gsize size;
	guint8 data[];
} DTKSerialized;

struct _GVariant {
	gint ref_count;
	gboolean floating;
	gchar *type;
	GDestroyNotify destroy;
	gpointer destroy_data;
	DTKSerialized *serialized;
	union {
		gboolean b;
		guint8 y;
		gint16 n;
		guint16 q;
		gint32 i;
		guint32 u;
		gint64 x;
		guint64 t;
		gdouble d;
		gchar *s;
		struct {
			GVariant **items;
			gsize n;
		} arr;
		struct {
			guint8 *data;
			gsize n;
		} bytes; /* ay */
		GVariant *child; /* v / m */
	} u;
};

static const guint8 *dtk_variant_get_serialized_data(GVariant *value);

/* ------------------------------------------------------------------ */
/* Type string helpers                                                 */
/* ------------------------------------------------------------------ */

static gboolean dtk_type_basic_char(gchar c)
{
	return c && strchr("bynqiuxtdhsog", c) != NULL;
}

static gboolean dtk_type_scan_one(const gchar *s, const gchar *limit,
				  const gchar **end_out, gboolean allow_indefinite,
				  gint depth)
{
	if (!s || depth > 64)
		return FALSE;
	const gchar *p = s;
	if (limit && p >= limit)
		return FALSE;
	gchar c = *p;
	if (dtk_type_basic_char(c)) {
		p++;
	} else if (c == 'v') {
		p++;
	} else if (c == '*' || c == '?' || c == 'r') {
		if (!allow_indefinite)
			return FALSE;
		p++;
	} else if (c == 'a' || c == 'm') {
		p++;
		if (!dtk_type_scan_one(p, limit, &p, allow_indefinite, depth + 1))
			return FALSE;
	} else if (c == '(') {
		p++;
		while (TRUE) {
			if (limit && p >= limit)
				return FALSE;
			if (*p == ')') {
				p++;
				break;
			}
			if (!*p)
				return FALSE;
			if (!dtk_type_scan_one(p, limit, &p, allow_indefinite, depth + 1))
				return FALSE;
		}
	} else if (c == '{') {
		p++;
		if (limit && p >= limit)
			return FALSE;
		if (!dtk_type_basic_char(*p))
			return FALSE;
		p++;
		if (!dtk_type_scan_one(p, limit, &p, allow_indefinite, depth + 1))
			return FALSE;
		if (limit && p >= limit)
			return FALSE;
		if (*p != '}')
			return FALSE;
		p++;
	} else {
		return FALSE;
	}
	if (end_out)
		*end_out = p;
	return TRUE;
}

/* Length of one complete type prefix, or 0 if invalid/incomplete. */
static gsize dtk_type_len_n(const gchar *s, gsize max_len)
{
	if (!s || max_len == 0)
		return 0;
	const gchar *limit = s + max_len;
	const gchar *end = NULL;
	if (!dtk_type_scan_one(s, limit, &end, TRUE, 0))
		return 0;
	if (max_len != G_MAXSIZE && (end > limit))
		return 0;
	return (gsize)(end - s);
}

static gsize dtk_type_len(const gchar *s)
{
	if (!s)
		return 0;
	const gchar *end = NULL;
	if (!dtk_type_scan_one(s, NULL, &end, TRUE, 0))
		return 0;
	return (gsize)(end - s);
}

static gboolean dtk_type_equal_ptr(const gchar *a, const gchar *b)
{
	if (a == b)
		return TRUE;
	if (!a || !b)
		return FALSE;
	gsize la = dtk_type_len(a);
	gsize lb = dtk_type_len(b);
	if (la == 0 || lb == 0 || la != lb)
		return FALSE;
	return memcmp(a, b, la) == 0;
}

static gboolean dtk_type_exact_string(const gchar *actual, const gchar *expected)
{
	if (!actual || !expected)
		return FALSE;
	gsize la = dtk_type_len(actual);
	gsize lb = dtk_type_len(expected);
	if (la == 0 || lb == 0 || la != lb)
		return FALSE;
	return memcmp(actual, expected, la) == 0;
}

static gboolean dtk_type_is_subtype_ptr(const gchar *type, gsize tlen,
					const gchar *super, gsize slen)
{
	if (!type || !super || tlen == 0 || slen == 0)
		return FALSE;
	if (slen == 1 && super[0] == '*')
		return TRUE;
	if (slen == 1 && super[0] == '?')
		return tlen == 1 && dtk_type_basic_char(type[0]);
	if (super[0] == 'r' && slen == 1)
		return type[0] == '(';
	if (tlen == slen && memcmp(type, super, tlen) == 0)
		return TRUE;
	if (super[0] == 'a' && type[0] == 'a') {
		gsize te = dtk_type_len_n(type + 1, tlen - 1);
		gsize se = dtk_type_len_n(super + 1, slen - 1);
		if (!te || !se || te != tlen - 1 || se != slen - 1)
			return FALSE;
		return dtk_type_is_subtype_ptr(type + 1, te, super + 1, se);
	}
	if (super[0] == 'm' && type[0] == 'm') {
		gsize te = dtk_type_len_n(type + 1, tlen - 1);
		gsize se = dtk_type_len_n(super + 1, slen - 1);
		if (!te || !se || te != tlen - 1 || se != slen - 1)
			return FALSE;
		return dtk_type_is_subtype_ptr(type + 1, te, super + 1, se);
	}
	if (super[0] == '(' && type[0] == '(') {
		const gchar *tp = type + 1, *te_lim = type + tlen - 1;
		const gchar *sp = super + 1, *se_lim = super + slen - 1;
		if (*te_lim != ')' || *se_lim != ')')
			return FALSE;
		while (TRUE) {
			if (tp == te_lim || sp == se_lim)
				return tp == te_lim && sp == se_lim;
			if (tp > te_lim || sp > se_lim)
				return FALSE;
			gsize tl = dtk_type_len_n(tp, (gsize)(te_lim - tp));
			gsize sl = dtk_type_len_n(sp, (gsize)(se_lim - sp));
			if (!tl || !sl || tp + tl > te_lim || sp + sl > se_lim)
				return FALSE;
			if (!dtk_type_is_subtype_ptr(tp, tl, sp, sl))
				return FALSE;
			tp += tl;
			sp += sl;
		}
	}
	if (super[0] == '{' && type[0] == '{') {
		if (slen < 4 || tlen < 4 || type[tlen - 1] != '}' ||
		    super[slen - 1] != '}')
			return FALSE;
		/* key is a single basic char */
		if (!dtk_type_basic_char(type[1]) || !dtk_type_basic_char(super[1]))
			return FALSE;
		gboolean key_ok = super[1] == '?' ? dtk_type_basic_char(type[1]) :
						    type[1] == super[1];
		if (!key_ok)
			return FALSE;
		gsize tv = dtk_type_len_n(type + 2, tlen - 3);
		gsize sv = dtk_type_len_n(super + 2, slen - 3);
		if (!tv || !sv || tv != tlen - 3 || sv != slen - 3)
			return FALSE;
		return dtk_type_is_subtype_ptr(type + 2, tv, super + 2, sv);
	}
	return FALSE;
}

gboolean g_variant_type_string_is_valid(const gchar *type_string)
{
	if (!type_string || !*type_string)
		return FALSE;
	const gchar *end = NULL;
	if (!dtk_type_scan_one(type_string, NULL, &end, TRUE, 0))
		return FALSE;
	return *end == '\0';
}

gboolean g_variant_type_string_scan(const gchar *string, const gchar *limit,
				    const gchar **end)
{
	if (!string) {
		if (end)
			*end = NULL;
		return FALSE;
	}
	const gchar *p = NULL;
	if (!dtk_type_scan_one(string, limit, &p, TRUE, 0)) {
		if (end)
			*end = string;
		return FALSE;
	}
	if (end)
		*end = p;
	return TRUE;
}

const gchar *g_variant_type_peek_string(const GVariantType *type)
{
	return (const gchar *)type;
}

gsize g_variant_type_get_string_length(const GVariantType *type)
{
	if (!type)
		return 0;
	return dtk_type_len((const gchar *)type);
}

gchar *g_variant_type_dup_string(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return NULL;
	return g_strndup(s, len);
}

GVariantType *g_variant_type_new(const gchar *type_string)
{
	if (!type_string || !g_variant_type_string_is_valid(type_string))
		return NULL;
	return (GVariantType *)g_strdup(type_string);
}

GVariantType *g_variant_type_copy(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return NULL;
	return (GVariantType *)g_strndup(s, len);
}

GVariantType *g_variant_type_new_array(const GVariantType *element)
{
	gchar *e = g_variant_type_dup_string(element);
	if (!e)
		return NULL;
	gchar *s = g_strconcat("a", e, NULL);
	g_free(e);
	GVariantType *t = g_variant_type_new(s);
	g_free(s);
	return t;
}

GVariantType *g_variant_type_new_maybe(const GVariantType *element)
{
	gchar *e = g_variant_type_dup_string(element);
	if (!e)
		return NULL;
	gchar *s = g_strconcat("m", e, NULL);
	g_free(e);
	GVariantType *t = g_variant_type_new(s);
	g_free(s);
	return t;
}

GVariantType *g_variant_type_new_tuple(const GVariantType *const *items, gint length)
{
	if (length < 0)
		return NULL;
	GString *s = g_string_new("(");
	for (gint i = 0; i < length; i++) {
		gchar *e = g_variant_type_dup_string(items ? items[i] : NULL);
		if (!e) {
			g_string_free(s, TRUE);
			return NULL;
		}
		g_string_append(s, e);
		g_free(e);
	}
	g_string_append_c(s, ')');
	GVariantType *t = g_variant_type_new(s->str);
	g_string_free(s, TRUE);
	return t;
}

GVariantType *g_variant_type_new_dict_entry(const GVariantType *key,
					    const GVariantType *value)
{
	gchar *k = g_variant_type_dup_string(key);
	gchar *v = g_variant_type_dup_string(value);
	if (!k || !v || strlen(k) != 1 || !dtk_type_basic_char(k[0])) {
		g_free(k);
		g_free(v);
		return NULL;
	}
	gchar *s = g_strdup_printf("{%s%s}", k, v);
	g_free(k);
	g_free(v);
	GVariantType *t = g_variant_type_new(s);
	g_free(s);
	return t;
}

void g_variant_type_free(GVariantType *type)
{
	g_free(type);
}

gboolean g_variant_type_equal(gconstpointer type1, gconstpointer type2)
{
	return dtk_type_equal_ptr((const gchar *)type1, (const gchar *)type2);
}

guint g_variant_type_hash(gconstpointer type)
{
	if (!type)
		return 0;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return 0;
	guint h = 5381;
	for (gsize i = 0; i < len; i++)
		h = h * 33u + (guint8)s[i];
	return h;
}

gboolean g_variant_type_is_basic(const GVariantType *type)
{
	if (!type)
		return FALSE;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	return len == 1 && dtk_type_basic_char(s[0]);
}

gboolean g_variant_type_is_container(const GVariantType *type)
{
	if (!type)
		return FALSE;
	gchar c = ((const gchar *)type)[0];
	return c == 'a' || c == 'm' || c == '(' || c == '{' || c == 'v';
}

gboolean g_variant_type_is_array(const GVariantType *type)
{
	return type && ((const gchar *)type)[0] == 'a';
}

gboolean g_variant_type_is_maybe(const GVariantType *type)
{
	return type && ((const gchar *)type)[0] == 'm';
}

gboolean g_variant_type_is_tuple(const GVariantType *type)
{
	return type && ((const gchar *)type)[0] == '(';
}

gboolean g_variant_type_is_dict_entry(const GVariantType *type)
{
	return type && ((const gchar *)type)[0] == '{';
}

gboolean g_variant_type_is_variant(const GVariantType *type)
{
	if (!type)
		return FALSE;
	const gchar *s = (const gchar *)type;
	return dtk_type_len(s) == 1 && s[0] == 'v';
}

gboolean g_variant_type_is_definite(const GVariantType *type)
{
	if (!type)
		return FALSE;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return FALSE;
	for (gsize i = 0; i < len; i++) {
		if (s[i] == '*' || s[i] == '?')
			return FALSE;
	}
	if (len == 1 && s[0] == 'r')
		return FALSE;
	return TRUE;
}

gboolean g_variant_type_is_subtype_of(const GVariantType *type,
				      const GVariantType *supertype)
{
	if (!type || !supertype)
		return FALSE;
	const gchar *t = (const gchar *)type;
	const gchar *s = (const gchar *)supertype;
	gsize tl = dtk_type_len(t);
	gsize sl = dtk_type_len(s);
	if (!tl || !sl)
		return FALSE;
	return dtk_type_is_subtype_ptr(t, tl, s, sl);
}

const GVariantType *g_variant_type_element(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (len < 2 || (s[0] != 'a' && s[0] != 'm'))
		return NULL;
	return (const GVariantType *)(s + 1);
}

const GVariantType *g_variant_type_key(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	if (s[0] != '{')
		return NULL;
	return (const GVariantType *)(s + 1);
}

const GVariantType *g_variant_type_value(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (len < 4 || s[0] != '{')
		return NULL;
	return (const GVariantType *)(s + 2);
}

const GVariantType *g_variant_type_first(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return NULL;
	if (s[0] == '(')
		return len > 2 ? (const GVariantType *)(s + 1) : NULL;
	if (s[0] == '{')
		return len > 2 ? (const GVariantType *)(s + 1) : NULL;
	return NULL;
}

const GVariantType *g_variant_type_next(const GVariantType *type)
{
	if (!type)
		return NULL;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return NULL;
	const gchar *next = s + len;
	if (*next == ')' || *next == '}' || *next == '\0')
		return NULL;
	return (const GVariantType *)next;
}

gsize g_variant_type_n_items(const GVariantType *type)
{
	if (!type)
		return 0;
	const gchar *s = (const gchar *)type;
	gsize len = dtk_type_len(s);
	if (!len)
		return 0;
	if (s[0] == '{')
		return 2;
	if (s[0] != '(')
		return 0;
	gsize n = 0;
	const gchar *p = s + 1;
	const gchar *lim = s + len - 1;
	while (p < lim && *p != ')') {
		gsize el = dtk_type_len_n(p, (gsize)(lim - p));
		if (!el)
			break;
		p += el;
		n++;
	}
	return n;
}

/* ------------------------------------------------------------------ */
/* Variant lifecycle                                                   */
/* ------------------------------------------------------------------ */

static GVariant *dtk_variant_alloc(const gchar *type)
{
	GVariant *v = g_new0(GVariant, 1);
	v->ref_count = 1;
	v->floating = TRUE;
	if (!type) {
		v->type = g_strdup("");
		return v;
	}
	gsize tlen = dtk_type_len(type);
	v->type = tlen > 0 ? g_strndup(type, tlen) : g_strdup("");
	return v;
}

static gboolean dtk_variant_type_is_ay(const gchar *type)
{
	return type && type[0] == 'a' && type[1] == 'y' && type[2] == '\0';
}

GVariant *g_variant_ref(GVariant *value)
{
	if (!value)
		return NULL;
	gint old = __atomic_load_n(&value->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_variant_ref: ref_count <= 0");
			return value;
		}
		if (old == G_MAXINT) {
			g_warning("g_variant_ref: ref_count overflow");
			return value;
		}
		if (__atomic_compare_exchange_n(&value->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return value;
	}
}

GVariant *g_variant_ref_sink(GVariant *value)
{
	if (!value)
		return NULL;
	if (__atomic_load_n(&value->ref_count, __ATOMIC_RELAXED) <= 0) {
		g_warning("g_variant_ref_sink: ref_count <= 0");
		return value;
	}
	if (__atomic_exchange_n(&value->floating, 0, __ATOMIC_ACQ_REL))
		return value;
	return g_variant_ref(value);
}

GVariant *g_variant_take_ref(GVariant *value)
{
	return value ? g_variant_ref_sink(value) : NULL;
}

static void dtk_variant_free(GVariant *value)
{
	if (!value)
		return;
	const gchar *t = value->type ? value->type : "";
	if (t[0] == 's' || t[0] == 'o' || t[0] == 'g') {
		g_free(value->u.s);
	} else if (t[0] == 'a' || t[0] == '(' || t[0] == '{') {
		if (dtk_variant_type_is_ay(t)) {
			g_free(value->u.bytes.data);
		} else {
			for (gsize i = 0; i < value->u.arr.n; i++)
				g_variant_unref(value->u.arr.items[i]);
			g_free(value->u.arr.items);
		}
	} else if (t[0] == 'v') {
		g_variant_unref(value->u.child);
	} else if (t[0] == 'm') {
		g_variant_unref(value->u.child);
	}
	if (value->destroy)
		value->destroy(value->destroy_data);
	g_free(value->serialized);
	g_free(value->type);
	g_free(value);
}

void g_variant_unref(GVariant *value)
{
	if (!value)
		return;
	gint old = __atomic_load_n(&value->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_variant_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&value->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1)
				dtk_variant_free(value);
			return;
		}
	}
}

gboolean g_variant_is_floating(GVariant *value)
{
	return value ? value->floating != 0 : FALSE;
}

const GVariantType *g_variant_get_type(GVariant *value)
{
	return value ? (const GVariantType *)value->type : NULL;
}

const gchar *g_variant_get_type_string(GVariant *value)
{
	return value ? value->type : NULL;
}

gboolean g_variant_is_of_type(GVariant *value, const GVariantType *type)
{
	if (!value || !type || !value->type)
		return FALSE;
	const gchar *actual = value->type;
	const gchar *expected = (const gchar *)type;
	gsize al = dtk_type_len(actual);
	gsize el = dtk_type_len(expected);
	if (!al || !el)
		return FALSE;
	return dtk_type_is_subtype_ptr(actual, al, expected, el);
}

gboolean g_variant_is_container(GVariant *value)
{
	return value ? g_variant_type_is_container((const GVariantType *)value->type) : FALSE;
}

GVariantClass g_variant_classify(GVariant *value)
{
	if (!value || !value->type || !value->type[0])
		return G_VARIANT_CLASS_BOOLEAN;
	return (GVariantClass)value->type[0];
}

/* ------------------------------------------------------------------ */
/* Constructors                                                        */
/* ------------------------------------------------------------------ */

GVariant *g_variant_new_boolean(gboolean value)
{
	GVariant *v = dtk_variant_alloc("b");
	v->u.b = value ? TRUE : FALSE;
	return v;
}

GVariant *g_variant_new_byte(guint8 value)
{
	GVariant *v = dtk_variant_alloc("y");
	v->u.y = value;
	return v;
}

GVariant *g_variant_new_int16(gint16 value)
{
	GVariant *v = dtk_variant_alloc("n");
	v->u.n = value;
	return v;
}

GVariant *g_variant_new_uint16(guint16 value)
{
	GVariant *v = dtk_variant_alloc("q");
	v->u.q = value;
	return v;
}

GVariant *g_variant_new_int32(gint32 value)
{
	GVariant *v = dtk_variant_alloc("i");
	v->u.i = value;
	return v;
}

GVariant *g_variant_new_uint32(guint32 value)
{
	GVariant *v = dtk_variant_alloc("u");
	v->u.u = value;
	return v;
}

GVariant *g_variant_new_int64(gint64 value)
{
	GVariant *v = dtk_variant_alloc("x");
	v->u.x = value;
	return v;
}

GVariant *g_variant_new_uint64(guint64 value)
{
	GVariant *v = dtk_variant_alloc("t");
	v->u.t = value;
	return v;
}

GVariant *g_variant_new_handle(gint32 value)
{
	GVariant *v = dtk_variant_alloc("h");
	v->u.i = value;
	return v;
}

GVariant *g_variant_new_double(gdouble value)
{
	GVariant *v = dtk_variant_alloc("d");
	v->u.d = value;
	return v;
}

static GVariant *dtk_variant_new_string_type(const gchar *type, const gchar *string,
					     gboolean take)
{
	if (!string) {
		g_warning("g_variant_new_string: string must not be NULL");
		return NULL;
	}
	GVariant *v = dtk_variant_alloc(type);
	v->u.s = take ? (gchar *)string : g_strdup(string);
	return v;
}

GVariant *g_variant_new_string(const gchar *string)
{
	return dtk_variant_new_string_type("s", string, FALSE);
}

GVariant *g_variant_new_take_string(gchar *string)
{
	return dtk_variant_new_string_type("s", string, TRUE);
}

GVariant *g_variant_new_printf(const gchar *format_string, ...)
{
	if (!format_string) {
		g_warning("g_variant_new_printf: format string must not be NULL");
		return NULL;
	}
	va_list ap;
	va_start(ap, format_string);
	gchar *str = g_strdup_vprintf(format_string, ap);
	va_end(ap);
	return g_variant_new_take_string(str);
}

gboolean g_variant_is_object_path(const gchar *string)
{
	if (!string || string[0] != '/')
		return FALSE;
	if (string[1] == '\0')
		return TRUE;
	if (string[strlen(string) - 1] == '/')
		return FALSE;
	gboolean prev_slash = TRUE;
	for (const gchar *p = string + 1; *p; p++) {
		if (*p == '/') {
			if (prev_slash)
				return FALSE;
			prev_slash = TRUE;
			continue;
		}
		if (!(g_ascii_isalnum(*p) || *p == '_'))
			return FALSE;
		prev_slash = FALSE;
	}
	return TRUE;
}

GVariant *g_variant_new_object_path(const gchar *object_path)
{
	if (!g_variant_is_object_path(object_path)) {
		g_warning("g_variant_new_object_path: invalid object path '%s'",
			  object_path ? object_path : "(null)");
		return NULL;
	}
	return dtk_variant_new_string_type("o", object_path, FALSE);
}

gboolean g_variant_is_signature(const gchar *string)
{
	if (!string)
		return FALSE;
	if (*string == '\0')
		return TRUE;
	const gchar *p = string;
	while (*p) {
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, FALSE, 0) || end == p)
			return FALSE;
		p = end;
	}
	return TRUE;
}

GVariant *g_variant_new_signature(const gchar *signature)
{
	if (!g_variant_is_signature(signature)) {
		g_warning("g_variant_new_signature: invalid signature");
		return NULL;
	}
	return dtk_variant_new_string_type("g", signature, FALSE);
}

GVariant *g_variant_new_variant(GVariant *value)
{
	if (!value) {
		g_warning("g_variant_new_variant: value must not be NULL");
		return NULL;
	}
	GVariant *v = dtk_variant_alloc("v");
	v->u.child = g_variant_ref_sink(value);
	return v;
}

static GVariant *dtk_variant_new_ay(const guint8 *data, gsize n)
{
	GVariant *v = dtk_variant_alloc("ay");
	v->u.bytes.n = n;
	if (n > 0) {
		v->u.bytes.data = g_malloc(n);
		if (data)
			memcpy(v->u.bytes.data, data, n);
		else
			memset(v->u.bytes.data, 0, n);
	} else {
		v->u.bytes.data = NULL;
	}
	return v;
}

GVariant *g_variant_new_bytestring(const gchar *string)
{
	if (!string) {
		g_warning("g_variant_new_bytestring: string must not be NULL");
		return NULL;
	}
	gsize len = strlen(string) + 1;
	return dtk_variant_new_ay((const guint8 *)string, len);
}

static GVariant *dtk_variant_new_string_array_common(const gchar *type,
						     const gchar *elem_type,
						     const gchar *const *strv,
						     gssize length)
{
	if (length < 0) {
		length = 0;
		if (strv)
			while (strv[length])
				length++;
	}
	GVariant *v = dtk_variant_alloc(type);
	v->u.arr.n = (gsize)length;
	if (length > 0)
		v->u.arr.items = g_new(GVariant *, (gsize)length);
	for (gssize i = 0; i < length; i++) {
		const gchar *s = strv && strv[i] ? strv[i] : "";
		GVariant *child;
		if (elem_type[0] == 'o')
			child = g_variant_new_object_path(s);
		else if (elem_type[0] == 'g')
			child = g_variant_new_signature(s);
		else
			child = g_variant_new_string(s);
		if (!child) {
			for (gssize j = 0; j < i; j++)
				g_variant_unref(v->u.arr.items[j]);
			g_free(v->u.arr.items);
			v->u.arr.items = NULL;
			v->u.arr.n = 0;
			g_free(v->type);
			g_free(v);
			return NULL;
		}
		v->u.arr.items[i] = g_variant_ref_sink(child);
	}
	return v;
}

GVariant *g_variant_new_strv(const gchar *const *strv, gssize length)
{
	return dtk_variant_new_string_array_common("as", "s", strv, length);
}

GVariant *g_variant_new_objv(const gchar *const *strv, gssize length)
{
	return dtk_variant_new_string_array_common("ao", "o", strv, length);
}

GVariant *g_variant_new_bytestring_array(const gchar *const *strv, gssize length)
{
	if (length < 0) {
		length = 0;
		if (strv)
			while (strv[length])
				length++;
	}
	GVariant *v = dtk_variant_alloc("aay");
	v->u.arr.n = (gsize)length;
	if (length > 0)
		v->u.arr.items = g_new(GVariant *, (gsize)length);
	for (gssize i = 0; i < length; i++) {
		GVariant *child = g_variant_new_bytestring(strv && strv[i] ? strv[i] : "");
		if (!child) {
			for (gssize j = 0; j < i; j++)
				g_variant_unref(v->u.arr.items[j]);
			g_free(v->u.arr.items);
			v->u.arr.items = NULL;
			v->u.arr.n = 0;
			g_free(v->type);
			g_free(v);
			return NULL;
		}
		v->u.arr.items[i] = g_variant_ref_sink(child);
	}
	return v;
}

static gsize dtk_basic_fixed_size(gchar c)
{
	switch (c) {
	case 'b': case 'y': return 1;
	case 'n': case 'q': return 2;
	case 'i': case 'u': case 'h': return 4;
	case 'x': case 't': case 'd': return 8;
	default: return 0;
	}
}

GVariant *g_variant_new_fixed_array(const GVariantType *element_type,
				    gconstpointer elements, gsize n_elements,
				    gsize element_size)
{
	if (!element_type) {
		g_warning("g_variant_new_fixed_array: element type must not be NULL");
		return NULL;
	}
	gchar *et = g_variant_type_dup_string(element_type);
	if (!et || !et[0] || et[1] != '\0') {
		g_free(et);
		g_warning("g_variant_new_fixed_array: element type must be basic");
		return NULL;
	}
	gsize expect = dtk_basic_fixed_size(et[0]);
	if (expect == 0 || expect != element_size) {
		g_free(et);
		g_warning("g_variant_new_fixed_array: invalid element type/size");
		return NULL;
	}
	if (n_elements > 0 && !elements) {
		g_free(et);
		return NULL;
	}
	if (et[0] == 'y') {
		GVariant *v = dtk_variant_new_ay(elements, n_elements);
		g_free(et);
		return v;
	}
	GString *ts = g_string_new("a");
	g_string_append(ts, et);
	GVariant *v = dtk_variant_alloc(ts->str);
	g_string_free(ts, TRUE);
	v->u.arr.n = n_elements;
	if (n_elements > 0) {
		if (n_elements > G_MAXSIZE / sizeof(GVariant *)) {
			g_free(et);
			g_free(v->type);
			g_free(v);
			return NULL;
		}
		v->u.arr.items = g_new0(GVariant *, n_elements);
		const guint8 *src = elements;
		for (gsize i = 0; i < n_elements; i++) {
			const guint8 *p = src + i * element_size;
			GVariant *child = NULL;
			switch (et[0]) {
			case 'b': child = g_variant_new_boolean(p[0] != 0); break;
			case 'n': { gint16 x; memcpy(&x, p, 2); child = g_variant_new_int16(x); break; }
			case 'q': { guint16 x; memcpy(&x, p, 2); child = g_variant_new_uint16(x); break; }
			case 'i': { gint32 x; memcpy(&x, p, 4); child = g_variant_new_int32(x); break; }
			case 'u': { guint32 x; memcpy(&x, p, 4); child = g_variant_new_uint32(x); break; }
			case 'h': { gint32 x; memcpy(&x, p, 4); child = g_variant_new_handle(x); break; }
			case 'x': { gint64 x; memcpy(&x, p, 8); child = g_variant_new_int64(x); break; }
			case 't': { guint64 x; memcpy(&x, p, 8); child = g_variant_new_uint64(x); break; }
			case 'd': { gdouble x; memcpy(&x, p, 8); child = g_variant_new_double(x); break; }
			default: break;
			}
			if (!child) {
				for (gsize j = 0; j < i; j++)
					g_variant_unref(v->u.arr.items[j]);
				g_free(v->u.arr.items);
				g_free(v->type);
				g_free(v);
				g_free(et);
				return NULL;
			}
			v->u.arr.items[i] = g_variant_ref_sink(child);
		}
	}
	g_free(et);
	return v;
}

static GVariant *dtk_variant_new_array_from_children(const gchar *elem_type,
						     GVariant *const *children,
						     gsize n_children,
						     gboolean built_from_format)
{
	if (!elem_type || !elem_type[0] || dtk_type_len(elem_type) != strlen(elem_type) ||
	    !g_variant_type_is_definite((const GVariantType *)elem_type)) {
		g_warning("g_variant_new_array: invalid or indefinite child type");
		return NULL;
	}
	gchar *type = g_strconcat("a", elem_type, NULL);
	if (!g_variant_type_string_is_valid(type)) {
		g_free(type);
		g_warning("g_variant_new_array: invalid array type");
		return NULL;
	}
	if (dtk_variant_type_is_ay(type)) {
		guint8 *bytes = n_children ? g_new(guint8, n_children) : NULL;
		GVariant *v = dtk_variant_alloc("ay");
		v->u.bytes.data = bytes;
		v->u.bytes.n = n_children;
		for (gsize i = 0; i < n_children; i++) {
			GVariant *c = children ? children[i] : NULL;
			if (!c || strcmp(c->type, elem_type) != 0) {
				g_warning("g_variant_new_array: child type mismatch");
				for (gsize j = 0; j < i; j++) {
					if (g_variant_is_floating(children[j])) {
						g_variant_ref_sink(children[j]);
						g_variant_unref(children[j]);
					}
				}
				g_variant_unref(v);
				g_free(type);
				return NULL;
			}
			bytes[i] = c->u.y;
		}
		for (gsize i = 0; i < n_children; i++) {
			if (g_variant_is_floating(children[i])) {
				g_variant_ref_sink(children[i]);
				g_variant_unref(children[i]);
			}
		}
		g_free(type);
		return v;
	}
	GVariant *v = dtk_variant_alloc(type);
	g_free(type);
	v->u.arr.n = n_children;
	if (n_children > 0)
		v->u.arr.items = g_new(GVariant *, n_children);
	for (gsize i = 0; i < n_children; i++) {
		GVariant *c = children ? children[i] : NULL;
		if (!c || !dtk_type_exact_string(c->type, elem_type)) {
			g_warning("g_variant_new_array: child type mismatch");
			for (gsize j = 0; j < i; j++)
				g_variant_unref(v->u.arr.items[j]);
			g_free(v->u.arr.items);
			g_free(v->type);
			g_free(v);
			return NULL;
		}
	}
	for (gsize i = 0; i < n_children; i++)
		v->u.arr.items[i] = g_variant_ref_sink(children[i]);
	(void)built_from_format;
	return v;
}

GVariant *g_variant_new_array(const GVariantType *child_type,
			      GVariant *const *children, gsize n_children)
{
	gchar *elem = NULL;
	if (child_type) {
		elem = g_variant_type_dup_string(child_type);
	} else if (n_children > 0 && children && children[0]) {
		elem = g_strdup(children[0]->type);
	} else {
		g_warning("g_variant_new_array: child type required for empty array");
		return NULL;
	}
	if (!elem)
		return NULL;
	if (n_children == 0 && children && !child_type) {
		g_free(elem);
		g_warning("g_variant_new_array: child type required");
		return NULL;
	}
	GVariant *v = dtk_variant_new_array_from_children(elem, children, n_children, FALSE);
	g_free(elem);
	return v;
}

GVariant *g_variant_new_tuple(GVariant *const *children, gsize n_children)
{
	GString *ts = g_string_new("(");
	for (gsize i = 0; i < n_children; i++) {
		GVariant *c = children ? children[i] : NULL;
		if (!c || !c->type || !g_variant_type_is_definite((const GVariantType *)c->type)) {
			g_string_free(ts, TRUE);
			g_warning("g_variant_new_tuple: invalid child");
			return NULL;
		}
		g_string_append(ts, c->type);
	}
	g_string_append_c(ts, ')');
	gchar *type = g_string_free_and_steal(ts);
	if (!g_variant_type_string_is_valid(type)) {
		g_free(type);
		g_warning("g_variant_new_tuple: invalid tuple type");
		return NULL;
	}
	GVariant *v = dtk_variant_alloc(type);
	g_free(type);
	v->u.arr.n = n_children;
	if (n_children > 0)
		v->u.arr.items = g_new(GVariant *, n_children);
	for (gsize i = 0; i < n_children; i++)
		v->u.arr.items[i] = g_variant_ref_sink(children[i]);
	return v;
}

GVariant *g_variant_new_dict_entry(GVariant *key, GVariant *value)
{
	if (!key || !value || !key->type || strlen(key->type) != 1 ||
	    !dtk_type_basic_char(key->type[0])) {
		g_warning("g_variant_new_dict_entry: key must be a basic type");
		return NULL;
	}
	if (!value->type || !g_variant_type_is_definite((const GVariantType *)value->type)) {
		g_warning("g_variant_new_dict_entry: invalid value type");
		return NULL;
	}
	gchar *type = g_strdup_printf("{%s%s}", key->type, value->type);
	if (!g_variant_type_string_is_valid(type)) {
		g_free(type);
		return NULL;
	}
	GVariant *v = dtk_variant_alloc(type);
	g_free(type);
	v->u.arr.n = 2;
	v->u.arr.items = g_new(GVariant *, 2);
	v->u.arr.items[0] = g_variant_ref_sink(key);
	v->u.arr.items[1] = g_variant_ref_sink(value);
	return v;
}

GVariant *g_variant_new_maybe(const GVariantType *child_type, GVariant *child)
{
	gchar *ct = NULL;
	if (child) {
		if (!child->type || !g_variant_type_is_definite((const GVariantType *)child->type)) {
			g_warning("g_variant_new_maybe: child type not definite");
			return NULL;
		}
		if (child_type) {
			gchar *exp = g_variant_type_dup_string(child_type);
			gboolean ok = exp && dtk_type_exact_string(child->type, exp);
			g_free(exp);
			if (!ok) {
				g_warning("g_variant_new_maybe: child type mismatch");
				return NULL;
			}
		}
		ct = g_strdup(child->type);
	} else {
		if (!child_type) {
			g_warning("g_variant_new_maybe: child type required for Nothing");
			return NULL;
		}
		ct = g_variant_type_dup_string(child_type);
		if (!ct || !g_variant_type_is_definite((const GVariantType *)ct)) {
			g_free(ct);
			g_warning("g_variant_new_maybe: invalid child type");
			return NULL;
		}
	}
	gchar *type = g_strconcat("m", ct, NULL);
	g_free(ct);
	GVariant *v = dtk_variant_alloc(type);
	g_free(type);
	v->u.child = child ? g_variant_ref_sink(child) : NULL;
	return v;
}

/* ------------------------------------------------------------------ */
/* Accessors                                                           */
/* ------------------------------------------------------------------ */

gboolean g_variant_get_boolean(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "b") != 0) {
		g_warning("g_variant_get_boolean: not a boolean");
		return FALSE;
	}
	return value->u.b;
}

guint8 g_variant_get_byte(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "y") != 0) {
		g_warning("g_variant_get_byte: not a byte");
		return 0;
	}
	return value->u.y;
}

gint16 g_variant_get_int16(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "n") != 0)
		return 0;
	return value->u.n;
}

guint16 g_variant_get_uint16(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "q") != 0)
		return 0;
	return value->u.q;
}

gint32 g_variant_get_int32(GVariant *value)
{
	if (!value || !value->type) {
		return 0;
	}
	if (value->type[0] == 'i' && value->type[1] == '\0')
		return value->u.i;
	if (value->type[0] == 'h' && value->type[1] == '\0')
		return value->u.i;
	return 0;
}

guint32 g_variant_get_uint32(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "u") != 0)
		return 0;
	return value->u.u;
}

gint64 g_variant_get_int64(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "x") != 0)
		return 0;
	return value->u.x;
}

guint64 g_variant_get_uint64(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "t") != 0)
		return 0;
	return value->u.t;
}

gint32 g_variant_get_handle(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "h") != 0)
		return 0;
	return value->u.i;
}

gdouble g_variant_get_double(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "d") != 0)
		return 0.0;
	return value->u.d;
}

GVariant *g_variant_get_variant(GVariant *value)
{
	if (!value || !value->type || strcmp(value->type, "v") != 0 || !value->u.child) {
		g_warning("g_variant_get_variant: not a variant");
		return NULL;
	}
	return g_variant_ref(value->u.child);
}

const gchar *g_variant_get_string(GVariant *value, gsize *length)
{
	if (!value || !value->type || strlen(value->type) != 1 ||
	    !strchr("sog", value->type[0])) {
		if (length)
			*length = 0;
		return NULL;
	}
	if (length)
		*length = value->u.s ? strlen(value->u.s) : 0;
	return value->u.s ? value->u.s : "";
}

gchar *g_variant_dup_string(GVariant *value, gsize *length)
{
	const gchar *s = g_variant_get_string(value, length);
	return s ? g_strdup(s) : NULL;
}

static GVariant *dtk_variant_get_array_elem(GVariant *value, gsize index)
{
	if (!value || !value->type || value->type[0] != 'a')
		return NULL;
	if (dtk_variant_type_is_ay(value->type)) {
		if (index >= value->u.bytes.n)
			return NULL;
		return g_variant_ref_sink(g_variant_new_byte(value->u.bytes.data[index]));
	}
	if (index >= value->u.arr.n)
		return NULL;
	return g_variant_ref(value->u.arr.items[index]);
}

static const gchar *dtk_variant_ay_peek(GVariant *value)
{
	if (!value || !dtk_variant_type_is_ay(value->type))
		return NULL;
	/* Serialized ay bytes are contiguous including any trailing NUL. */
	const guint8 *data = NULL;
	gsize size = 0;
	if (value->u.bytes.n == 0)
		return "";
	/* ensure data has a trailing NUL requirement: upstream warns if not. */
	data = value->u.bytes.data;
	size = value->u.bytes.n;
	if (!data)
		return NULL;
	if (size > 0 && data[size - 1] != '\0') {
		/* Not a normal bytestring; still return safe pointer to serialized cache? 
		 * Return NULL as GLib requires NUL-terminated normal form. */
		(void)size;
		return NULL;
	}
	return (const gchar *)data;
}

const gchar **g_variant_get_strv(GVariant *value, gsize *length)
{
	if (!value || !value->type || strcmp(value->type, "as") != 0) {
		if (length)
			*length = 0;
		return NULL;
	}
	gsize n = value->u.arr.n;
	const gchar **out = g_new0(const gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = value->u.arr.items[i]->u.s;
	if (length)
		*length = n;
	return out;
}

gchar **g_variant_dup_strv(GVariant *value, gsize *length)
{
	if (!value || !value->type || strcmp(value->type, "as") != 0) {
		if (length)
			*length = 0;
		return NULL;
	}
	gsize n = value->u.arr.n;
	gchar **out = g_new0(gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = g_strdup(value->u.arr.items[i]->u.s);
	if (length)
		*length = n;
	return out;
}

const gchar **g_variant_get_objv(GVariant *value, gsize *length)
{
	if (!value || !value->type || strcmp(value->type, "ao") != 0) {
		if (length)
			*length = 0;
		return NULL;
	}
	gsize n = value->u.arr.n;
	const gchar **out = g_new0(const gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = value->u.arr.items[i]->u.s;
	if (length)
		*length = n;
	return out;
}

gchar **g_variant_dup_objv(GVariant *value, gsize *length)
{
	if (!value || !value->type || strcmp(value->type, "ao") != 0) {
		if (length)
			*length = 0;
		return NULL;
	}
	gsize n = value->u.arr.n;
	gchar **out = g_new0(gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = g_strdup(value->u.arr.items[i]->u.s);
	if (length)
		*length = n;
	return out;
}

const gchar *g_variant_get_bytestring(GVariant *value)
{
	return dtk_variant_ay_peek(value);
}

gchar *g_variant_dup_bytestring(GVariant *value, gsize *length)
{
	const gchar *s = dtk_variant_ay_peek(value);
	if (!s)
		return NULL;
	gsize n = strnlen(s, value->u.bytes.n);
	if (length)
		*length = n;
	gchar *out = g_malloc(n + 1);
	memcpy(out, s, n);
	out[n] = '\0';
	return out;
}

const gchar **g_variant_get_bytestring_array(GVariant *value, gsize *length)
{
	if (!value || !value->type || strcmp(value->type, "aay") != 0) {
		if (length)
			*length = 0;
		return NULL;
	}
	gsize n = value->u.arr.n;
	const gchar **out = g_new0(const gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = dtk_variant_ay_peek(value->u.arr.items[i]);
	if (length)
		*length = n;
	return out;
}

gchar **g_variant_dup_bytestring_array(GVariant *value, gsize *length)
{
	if (!value || !value->type || strcmp(value->type, "aay") != 0) {
		if (length)
			*length = 0;
		return NULL;
	}
	gsize n = value->u.arr.n;
	gchar **out = g_new0(gchar *, n + 1);
	for (gsize i = 0; i < n; i++) {
		gchar *s = g_variant_dup_bytestring(value->u.arr.items[i], NULL);
		out[i] = s ? s : g_strdup("");
	}
	if (length)
		*length = n;
	return out;
}

gconstpointer g_variant_get_fixed_array(GVariant *value, gsize *n_elements,
					gsize element_size)
{
	if (n_elements)
		*n_elements = 0;
	if (!value || !value->type)
		return NULL;
	if (dtk_variant_type_is_ay(value->type)) {
		if (element_size == 0)
			element_size = 1;
		if (element_size != 1)
			return NULL;
		if (n_elements)
			*n_elements = value->u.bytes.n;
		return value->u.bytes.n ? value->u.bytes.data : NULL;
	}
	if (value->type[0] != 'a')
		return NULL;
	gsize elen = dtk_type_len(value->type + 1);
	if (!elen)
		return NULL;
	const gchar *et = value->type + 1;
	gsize fs = 0;
	if (elen == 1)
		fs = dtk_basic_fixed_size(et[0]);
	if (fs == 0 || (element_size != 0 && element_size != fs))
		return NULL;
	const guint8 *data = dtk_variant_get_serialized_data(value);
	if (!data)
		return NULL;
	gsize n = value->u.arr.n;
	if (n_elements)
		*n_elements = n;
	return n ? data : NULL;
}

GVariant *g_variant_get_maybe(GVariant *value)
{
	if (!value || !value->type || value->type[0] != 'm') {
		g_warning("g_variant_get_maybe: not a maybe type");
		return NULL;
	}
	return value->u.child ? g_variant_ref(value->u.child) : NULL;
}

gsize g_variant_n_children(GVariant *value)
{
	if (!value || !value->type)
		return 0;
	const gchar *t = value->type;
	if (t[0] == 'a') {
		if (dtk_variant_type_is_ay(t))
			return value->u.bytes.n;
		return value->u.arr.n;
	}
	if (t[0] == '(' || t[0] == '{')
		return value->u.arr.n;
	if (t[0] == 'v')
		return value->u.child ? 1 : 0;
	if (t[0] == 'm')
		return value->u.child ? 1 : 0;
	return 0;
}

GVariant *g_variant_get_child_value(GVariant *value, gsize index_)
{
	if (!value || !value->type) {
		g_warning("g_variant_get_child_value: value cannot be NULL");
		return NULL;
	}
	const gchar *t = value->type;
	if (t[0] == 'a')
		return dtk_variant_get_array_elem(value, index_);
	if (t[0] == '(' || t[0] == '{') {
		if (index_ >= value->u.arr.n) {
			g_warning("g_variant_get_child_value: index out of range");
			return NULL;
		}
		return g_variant_ref(value->u.arr.items[index_]);
	}
	if (t[0] == 'v') {
		if (index_ != 0 || !value->u.child)
			return NULL;
		return g_variant_ref(value->u.child);
	}
	if (t[0] == 'm') {
		if (index_ != 0 || !value->u.child)
			return NULL;
		return g_variant_ref(value->u.child);
	}
	g_warning("g_variant_get_child_value: value is not a container");
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Equality, hashing and comparison                                    */
/* ------------------------------------------------------------------ */

static gboolean dtk_variant_equal_internal(GVariant *a, GVariant *b)
{
	if (a == b)
		return TRUE;
	if (!a || !b || !a->type || !b->type)
		return FALSE;
	if (!dtk_type_exact_string(a->type, b->type))
		return FALSE;
	gchar c = a->type[0];
	switch (c) {
	case 'b': return (a->u.b != 0) == (b->u.b != 0);
	case 'y': return a->u.y == b->u.y;
	case 'n': return a->u.n == b->u.n;
	case 'q': return a->u.q == b->u.q;
	case 'i': case 'h': return a->u.i == b->u.i;
	case 'u': return a->u.u == b->u.u;
	case 'x': return a->u.x == b->u.x;
	case 't': return a->u.t == b->u.t;
	case 'd': {
		guint64 ab, bb;
		memcpy(&ab, &a->u.d, 8);
		memcpy(&bb, &b->u.d, 8);
		return ab == bb;
	}
	case 's': case 'o': case 'g':
		return g_strcmp0(a->u.s, b->u.s) == 0;
	case 'v':
		return dtk_variant_equal_internal(a->u.child, b->u.child);
	case 'm':
		if (!a->u.child || !b->u.child)
			return a->u.child == b->u.child;
		return dtk_variant_equal_internal(a->u.child, b->u.child);
	case 'a':
		if (dtk_variant_type_is_ay(a->type)) {
			return a->u.bytes.n == b->u.bytes.n &&
			       (a->u.bytes.n == 0 ||
				memcmp(a->u.bytes.data, b->u.bytes.data, a->u.bytes.n) == 0);
		}
		/* fallthrough */
	case '(': case '{':
		if (a->u.arr.n != b->u.arr.n)
			return FALSE;
		for (gsize i = 0; i < a->u.arr.n; i++)
			if (!dtk_variant_equal_internal(a->u.arr.items[i], b->u.arr.items[i]))
				return FALSE;
		return TRUE;
	default:
		return FALSE;
	}
}

gboolean g_variant_equal(gconstpointer one, gconstpointer two)
{
	return dtk_variant_equal_internal((GVariant *)one, (GVariant *)two);
}

static guint dtk_hash_mix(guint h, guint v)
{
	return h * 31u + v;
}

static guint dtk_variant_hash_internal(GVariant *v)
{
	if (!v || !v->type)
		return 0;
	const gchar *t = v->type;
	guint h = 5381;
	for (const gchar *p = t; *p; p++)
		h = h * 33u + (guint8)*p;
	switch (t[0]) {
	case 'b': h ^= v->u.b ? 1u : 2u; break;
	case 'y': h ^= v->u.y; break;
	case 'n': h ^= (guint16)v->u.n; break;
	case 'q': h ^= v->u.q; break;
	case 'i': case 'h': h ^= (guint)v->u.i; break;
	case 'u': h ^= v->u.u; break;
	case 'x': h ^= g_int64_hash(&v->u.x); break;
	case 't': h ^= g_int64_hash(&v->u.t); break;
	case 'd': h ^= g_int64_hash(&v->u.d); break;
	case 's': case 'o': case 'g': h ^= g_str_hash(v->u.s ? v->u.s : ""); break;
	case 'v': h ^= dtk_variant_hash_internal(v->u.child); break;
	case 'm':
		h = dtk_hash_mix(h, v->u.child ? 0x9e3779b9u : 0x85ebca6bu);
		if (v->u.child)
			h ^= dtk_variant_hash_internal(v->u.child);
		break;
	case 'a':
		if (dtk_variant_type_is_ay(t)) {
			for (gsize i = 0; i < v->u.bytes.n; i++)
				h = dtk_hash_mix(h, v->u.bytes.data[i]);
		} else {
			for (gsize i = 0; i < v->u.arr.n; i++)
				h = dtk_hash_mix(h, dtk_variant_hash_internal(v->u.arr.items[i]));
		}
		break;
	case '(': case '{':
		for (gsize i = 0; i < v->u.arr.n; i++)
			h = dtk_hash_mix(h, dtk_variant_hash_internal(v->u.arr.items[i]));
		break;
	default:
		break;
	}
	return h;
}

guint g_variant_hash(gconstpointer value)
{
	return dtk_variant_hash_internal((GVariant *)value);
}

static gint dtk_cmp_double(gdouble a, gdouble b)
{
	if (a < b) return -1;
	if (a > b) return 1;
	return 0;
}

static gint dtk_variant_compare_internal(GVariant *a, GVariant *b)
{
	if (a == b)
		return 0;
	if (!a) return -1;
	if (!b) return 1;
	if (!a->type || !b->type)
		return a->type ? 1 : (b->type ? -1 : 0);
	gint tc = g_strcmp0(a->type, b->type);
	if (tc != 0)
		return tc < 0 ? -1 : 1;
	const gchar *t = a->type;
	switch (t[0]) {
	case 'b': return (gint)(a->u.b != 0) - (gint)(b->u.b != 0);
	case 'y': return (gint)a->u.y - (gint)b->u.y;
	case 'n': return (gint)a->u.n - (gint)b->u.n;
	case 'q': return (gint)a->u.q - (gint)b->u.q;
	case 'i': case 'h': return (a->u.i > b->u.i) - (a->u.i < b->u.i);
	case 'u': return (a->u.u > b->u.u) - (a->u.u < b->u.u);
	case 'x': return (a->u.x > b->u.x) - (a->u.x < b->u.x);
	case 't': return (a->u.t > b->u.t) - (a->u.t < b->u.t);
	case 'd': return dtk_cmp_double(a->u.d, b->u.d);
	case 's': case 'o': case 'g': {
		gint c = g_strcmp0(a->u.s, b->u.s);
		return c < 0 ? -1 : (c > 0 ? 1 : 0);
	}
	case 'v':
		return dtk_variant_compare_internal(a->u.child, b->u.child);
	case 'm': {
		if (!a->u.child && !b->u.child) return 0;
		if (!a->u.child) return -1;
		if (!b->u.child) return 1;
		return dtk_variant_compare_internal(a->u.child, b->u.child);
	}
	case 'a':
		if (dtk_variant_type_is_ay(t)) {
			gsize n = a->u.bytes.n < b->u.bytes.n ? a->u.bytes.n : b->u.bytes.n;
			gint c = n ? memcmp(a->u.bytes.data, b->u.bytes.data, n) : 0;
			if (c != 0) return c < 0 ? -1 : 1;
			return (a->u.bytes.n > b->u.bytes.n) - (a->u.bytes.n < b->u.bytes.n);
		}
		/* fallthrough */
	case '(': case '{': {
		gsize n = a->u.arr.n < b->u.arr.n ? a->u.arr.n : b->u.arr.n;
		for (gsize i = 0; i < n; i++) {
			gint c = dtk_variant_compare_internal(a->u.arr.items[i], b->u.arr.items[i]);
			if (c != 0)
				return c < 0 ? -1 : 1;
		}
		return (a->u.arr.n > b->u.arr.n) - (a->u.arr.n < b->u.arr.n);
	}
	default:
		return 0;
	}
}

gint g_variant_compare(gconstpointer one, gconstpointer two)
{
	return dtk_variant_compare_internal((GVariant *)one, (GVariant *)two);
}

/* ------------------------------------------------------------------ */
/* Normal-form serialization and deserialization                       */
/* ------------------------------------------------------------------ */

typedef struct DTKTypeInfo {
	gsize len;
	gsize align;
	gsize fixed;
	gboolean variable;
	gchar kind;
	gboolean is_ay;
} DTKTypeInfo;

static gsize dtk_align_up(gsize value, gsize alignment)
{
	if (alignment <= 1)
		return value;
	gsize rem = value % alignment;
	if (rem == 0)
		return value;
	if (value > G_MAXSIZE - (alignment - rem))
		return G_MAXSIZE;
	return value + (alignment - rem);
}

static gboolean dtk_type_info_ex(const gchar *t, gsize max_len, DTKTypeInfo *out, gint depth);

static gboolean dtk_type_info_basic(gchar c, DTKTypeInfo *out)
{
	out->kind = c;
	out->is_ay = FALSE;
	switch (c) {
	case 'b': case 'y':
		out->align = 1; out->fixed = 1; out->variable = FALSE; return TRUE;
	case 'n': case 'q':
		out->align = 2; out->fixed = 2; out->variable = FALSE; return TRUE;
	case 'i': case 'u': case 'h':
		out->align = 4; out->fixed = 4; out->variable = FALSE; return TRUE;
	case 'x': case 't': case 'd':
		out->align = 8; out->fixed = 8; out->variable = FALSE; return TRUE;
	case 's': case 'o': case 'g':
		out->align = 1; out->fixed = 0; out->variable = TRUE; return TRUE;
	case 'v':
		out->align = 8; out->fixed = 0; out->variable = TRUE; return TRUE;
	default:
		return FALSE;
	}
}

static gboolean dtk_type_info_ex(const gchar *t, gsize max_len, DTKTypeInfo *out, gint depth)
{
	if (!t || !out || depth > 64)
		return FALSE;
	memset(out, 0, sizeof(*out));
	gsize len = dtk_type_len_n(t, max_len);
	if (!len)
		return FALSE;
	out->len = len;
	out->kind = t[0];
	out->is_ay = FALSE;
	if (len == 1 && dtk_type_basic_char(t[0]))
		return dtk_type_info_basic(t[0], out);
	if (len == 1 && t[0] == 'v')
		return dtk_type_info_basic('v', out);
	if (t[0] == 'm') {
		DTKTypeInfo child;
		if (!dtk_type_info_ex(t + 1, len - 1, &child, depth + 1) || child.len != len - 1)
			return FALSE;
		out->align = child.align;
		out->fixed = 0;
		out->variable = TRUE;
		return TRUE;
	}
	if (t[0] == 'a') {
		DTKTypeInfo child;
		if (!dtk_type_info_ex(t + 1, len - 1, &child, depth + 1) || child.len != len - 1)
			return FALSE;
		out->align = child.align;
		out->fixed = 0;
		out->variable = TRUE;
		out->is_ay = (len == 2 && t[1] == 'y');
		return TRUE;
	}
	if (t[0] == '(') {
		gsize cursor = 1;
		gsize limit = len - 1;
		gsize align = 1;
		gsize off = 0;
		gboolean all_fixed = TRUE;
		guint members = 0;
		while (cursor < limit) {
			DTKTypeInfo child;
			if (!dtk_type_info_ex(t + cursor, limit - cursor, &child, depth + 1) ||
			    child.len == 0 || cursor + child.len > limit)
				return FALSE;
			if (child.align > align)
				align = child.align;
			off = dtk_align_up(off, child.align);
			if (child.len == 1 && t[cursor] == ')' )
				return FALSE;
			/* Empty tuple identity check: type "()" has no members. */
			if (child.len == 2 && t[cursor] == '(' && t[cursor + 1] == ')') {
				/* nested unit tuple fixed? treat as variable zero-size */
				all_fixed = FALSE;
			} else if (child.variable) {
				all_fixed = FALSE;
			} else {
				off += child.fixed;
			}
			cursor += child.len;
			members++;
		}
		if (cursor != limit)
			return FALSE;
		out->align = align;
		if (members == 0) {
			out->fixed = 0;
			out->variable = TRUE;
		} else if (all_fixed) {
			out->fixed = dtk_align_up(off, align);
			out->variable = FALSE;
		} else {
			out->fixed = 0;
			out->variable = TRUE;
		}
		return TRUE;
	}
	if (t[0] == '{') {
		if (len < 4 || t[len - 1] != '}' || !dtk_type_basic_char(t[1]))
			return FALSE;
		DTKTypeInfo key;
		if (!dtk_type_info_basic(t[1], &key))
			return FALSE;
		DTKTypeInfo val;
		if (!dtk_type_info_ex(t + 2, len - 3, &val, depth + 1) ||
		    val.len != len - 3)
			return FALSE;
		out->align = key.align > val.align ? key.align : val.align;
		if (key.variable || val.variable) {
			out->fixed = 0;
			out->variable = TRUE;
		} else {
			gsize off = dtk_align_up(0, key.align) + key.fixed;
			off = dtk_align_up(off, val.align) + val.fixed;
			out->fixed = dtk_align_up(off, out->align);
			out->variable = FALSE;
		}
		return TRUE;
	}
	return FALSE;
}

/* Append zero padding to align buf->len to alignment. */
static void dtk_buf_align(GByteArray *buf, gsize alignment)
{
	if (!buf || alignment <= 1)
		return;
	gsize rem = buf->len % alignment;
	if (rem == 0)
		return;
	gsize pad = alignment - rem;
	guint8 zeros[8] = { 0 };
	while (pad > 0) {
		gsize chunk = pad > sizeof(zeros) ? sizeof(zeros) : pad;
		g_byte_array_append(buf, zeros, (guint)chunk);
		pad -= chunk;
	}
}

static void dtk_write_le(guint8 *dst, guint64 value, gsize width)
{
	for (gsize i = 0; i < width; i++)
		dst[i] = (guint8)((value >> (8 * i)) & 0xffu);
}

static guint64 dtk_read_le(const guint8 *src, gsize width)
{
	guint64 value = 0;
	for (gsize i = 0; i < width; i++)
		value |= ((guint64)src[i]) << (8 * i);
	return value;
}

static gsize dtk_offset_width_for_size(gsize size)
{
	if (size <= 0xffu)
		return 1;
	if (size <= 0xffffu)
		return 2;
	if (size <= 0xffffffffu)
		return 4;
	return 8;
}

static gsize dtk_width_for_offsets(gsize data_len, gsize n_offsets)
{
	gsize widths[4] = { 1, 2, 4, 8 };
	gsize limits[4] = { 0xffu, 0xffffu, 0xffffffffu, G_MAXSIZE };
	for (int i = 0; i < 4; i++) {
		gsize w = widths[i];
		if (n_offsets > (G_MAXSIZE - data_len) / w)
			continue;
		gsize total = data_len + n_offsets * w;
		if (total <= limits[i])
			return w;
	}
	return 8;
}

static gboolean dtk_serialize_value(GByteArray *buf, GVariant *v);

static GByteArray *dtk_serialize_standalone(GVariant *v)
{
	GByteArray *buf = g_byte_array_new();
	if (!v || !dtk_serialize_value(buf, v)) {
		g_byte_array_free(buf, TRUE);
		return NULL;
	}
	return buf;
}

static gboolean dtk_serialize_tuple_like(GByteArray *buf, GVariant *v, const gchar *type)
{
	gsize len = dtk_type_len(type);
	if (!len)
		return FALSE;
	if (type[0] == '(' && len == 2) {
		/* Empty tuple: GLib exposes a single zero byte. */
		guint8 zero = 0;
		g_byte_array_append(buf, &zero, 1);
		return TRUE;
	}
	gsize cursor = 1;
	gsize limit = (type[0] == '(') ? len - 1 : len - 1;
	gsize n = v->u.arr.n;
	gsize idx = 0;
	gsize *frame_ends = NULL;
	gsize n_frames = 0;
	gsize frame_cap = 0;
	gboolean all_fixed = TRUE;
	gsize base = buf->len;
	/* Count members first for validation. */
	gsize members = 0;
	{
		gsize c = 1;
		while (c < limit) {
			gsize ml = dtk_type_len_n(type + c, limit - c);
			if (!ml)
				break;
			c += ml;
			members++;
		}
	}
	if (members != n)
		return FALSE;
	while (cursor < limit) {
		gsize ml = dtk_type_len_n(type + cursor, limit - cursor);
		if (!ml)
			goto fail;
		DTKTypeInfo mi;
		if (!dtk_type_info_ex(type + cursor, ml, &mi, 0))
			goto fail;
		dtk_buf_align(buf, mi.align);
		GByteArray *child = dtk_serialize_standalone(v->u.arr.items[idx]);
		if (!child)
			goto fail;
		g_byte_array_append(buf, child->data, child->len);
		g_byte_array_free(child, TRUE);
		gsize end = buf->len - base;
		gboolean is_last = (idx + 1 == n);
		if (mi.variable)
			all_fixed = FALSE;
		if (!is_last && mi.variable) {
			if (n_frames == frame_cap) {
				frame_cap = frame_cap ? frame_cap * 2 : 4;
				frame_ends = g_renew(gsize, frame_ends, frame_cap);
			}
			frame_ends[n_frames++] = end;
		}
		cursor += ml;
		idx++;
	}
	if (idx != n)
		goto fail;
	/* Fixed-size tuples include trailing padding to their alignment. */
	if (all_fixed && n > 0) {
		DTKTypeInfo ti;
		if (!dtk_type_info_ex(type, len, &ti, 0))
			goto fail;
		dtk_buf_align(buf, ti.align);
	}
	gsize data_len = buf->len - base;
	if (n_frames > 0) {
		gsize w = dtk_width_for_offsets(data_len, n_frames);
		gsize old_len = buf->len;
		gsize extra = n_frames * w;
		guint8 *tmp = g_malloc(extra);
		/* GLib stores tuple framing offsets in reverse member order. */
		for (gsize i = 0; i < n_frames; i++)
			dtk_write_le(tmp + i * w, frame_ends[n_frames - 1 - i], w);
		g_byte_array_append(buf, tmp, (guint)extra);
		g_free(tmp);
		(void)old_len;
	}
	g_free(frame_ends);
	return TRUE;
fail:
	g_free(frame_ends);
	return FALSE;
}

static gboolean dtk_serialize_value(GByteArray *buf, GVariant *v)
{
	if (!buf || !v || !v->type)
		return FALSE;
	const gchar *t = v->type;
	gsize tlen = dtk_type_len(t);
	if (!tlen)
		return FALSE;
	if (tlen == 1) {
		switch (t[0]) {
		case 'b': {
			guint8 b = v->u.b ? 1 : 0;
			g_byte_array_append(buf, &b, 1);
			return TRUE;
		}
		case 'y': g_byte_array_append(buf, &v->u.y, 1); return TRUE;
		case 'n': { guint8 tmp[2]; dtk_write_le(tmp, (guint16)v->u.n, 2); g_byte_array_append(buf, tmp, 2); return TRUE; }
		case 'q': { guint8 tmp[2]; dtk_write_le(tmp, v->u.q, 2); g_byte_array_append(buf, tmp, 2); return TRUE; }
		case 'i': case 'h': { guint8 tmp[4]; dtk_write_le(tmp, (guint32)v->u.i, 4); g_byte_array_append(buf, tmp, 4); return TRUE; }
		case 'u': { guint8 tmp[4]; dtk_write_le(tmp, v->u.u, 4); g_byte_array_append(buf, tmp, 4); return TRUE; }
		case 'x': { guint8 tmp[8]; dtk_write_le(tmp, (guint64)v->u.x, 8); g_byte_array_append(buf, tmp, 8); return TRUE; }
		case 't': { guint8 tmp[8]; dtk_write_le(tmp, v->u.t, 8); g_byte_array_append(buf, tmp, 8); return TRUE; }
		case 'd': {
			guint64 bits;
			memcpy(&bits, &v->u.d, 8);
			guint8 tmp[8];
			dtk_write_le(tmp, bits, 8);
			g_byte_array_append(buf, tmp, 8);
			return TRUE;
		}
		case 's': case 'o': case 'g': {
			const gchar *s = v->u.s ? v->u.s : "";
			g_byte_array_append(buf, (const guint8 *)s, (guint)strlen(s) + 1);
			return TRUE;
		}
		case 'v': {
			if (!v->u.child)
				return FALSE;
			GByteArray *child = dtk_serialize_standalone(v->u.child);
			if (!child)
				return FALSE;
			g_byte_array_append(buf, child->data, child->len);
			g_byte_array_free(child, TRUE);
			guint8 zero = 0;
			g_byte_array_append(buf, &zero, 1);
			g_byte_array_append(buf, (const guint8 *)v->u.child->type,
					    (guint)strlen(v->u.child->type));
			return TRUE;
		}
		default:
			return FALSE;
		}
	}
	if (t[0] == 'm') {
		if (!v->u.child)
			return TRUE; /* Nothing = zero bytes */
		DTKTypeInfo childinfo;
		if (!dtk_type_info_ex(t + 1, tlen - 1, &childinfo, 0) ||
		    childinfo.len != tlen - 1)
			return FALSE;
		GByteArray *child = dtk_serialize_standalone(v->u.child);
		if (!child)
			return FALSE;
		g_byte_array_append(buf, child->data, child->len);
		g_byte_array_free(child, TRUE);
		if (childinfo.variable) {
			guint8 zero = 0;
			g_byte_array_append(buf, &zero, 1);
		}
		return TRUE;
	}
	if (t[0] == 'a') {
		DTKTypeInfo eleminfo;
		if (!dtk_type_info_ex(t + 1, tlen - 1, &eleminfo, 0) ||
		    eleminfo.len != tlen - 1)
			return FALSE;
		if (tlen == 2 && t[1] == 'y') {
			if (v->u.bytes.n > 0 && v->u.bytes.data)
				g_byte_array_append(buf, v->u.bytes.data, (guint)v->u.bytes.n);
			return TRUE;
		}
		gsize n = v->u.arr.n;
		if (eleminfo.fixed > 0 && !eleminfo.variable) {
			for (gsize i = 0; i < n; i++) {
				GByteArray *child = dtk_serialize_standalone(v->u.arr.items[i]);
				if (!child)
					return FALSE;
				g_byte_array_append(buf, child->data, child->len);
				g_byte_array_free(child, TRUE);
			}
			return TRUE;
		}
		gsize base = buf->len;
		gsize *ends = n ? g_new(gsize, n) : NULL;
		for (gsize i = 0; i < n; i++) {
			dtk_buf_align(buf, eleminfo.align);
			GByteArray *child = dtk_serialize_standalone(v->u.arr.items[i]);
			if (!child) {
				g_free(ends);
				return FALSE;
			}
			g_byte_array_append(buf, child->data, child->len);
			g_byte_array_free(child, TRUE);
			ends[i] = buf->len - base;
		}
		if (n > 0) {
			gsize data_len = buf->len - base;
			gsize w = dtk_width_for_offsets(data_len, n);
			if (n > G_MAXSIZE / w) {
				g_free(ends);
				return FALSE;
			}
			guint8 *tmp = g_malloc(n * w);
			for (gsize i = 0; i < n; i++)
				dtk_write_le(tmp + i * w, ends[i], w);
			g_byte_array_append(buf, tmp, (guint)(n * w));
			g_free(tmp);
		}
		g_free(ends);
		return TRUE;
	}
	if (t[0] == '(' || t[0] == '{')
		return dtk_serialize_tuple_like(buf, v, t);
	return FALSE;
}

static DTKSerialized *dtk_variant_serialized_cached(GVariant *value)
{
	if (!value)
		return NULL;
	DTKSerialized *cached = __atomic_load_n(&value->serialized, __ATOMIC_ACQUIRE);
	if (cached)
		return cached;
	GByteArray *buf = dtk_serialize_standalone(value);
	if (!buf)
		return NULL;
	DTKSerialized *ser = g_malloc(sizeof(DTKSerialized) + buf->len);
	ser->size = buf->len;
	if (buf->len > 0)
		memcpy(ser->data, buf->data, buf->len);
	g_byte_array_free(buf, TRUE);
	DTKSerialized *expected = NULL;
	if (!__atomic_compare_exchange_n(&value->serialized, &expected, ser, FALSE,
					 __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		g_free(ser);
		ser = expected;
	}
	return ser;
}

static const guint8 *dtk_variant_get_serialized_data(GVariant *value)
{
	DTKSerialized *ser = dtk_variant_serialized_cached(value);
	return ser ? ser->data : NULL;
}

gsize g_variant_get_size(GVariant *value)
{
	DTKSerialized *ser = dtk_variant_serialized_cached(value);
	return ser ? ser->size : 0;
}

gconstpointer g_variant_get_data(GVariant *value)
{
	DTKSerialized *ser = dtk_variant_serialized_cached(value);
	return ser ? (gconstpointer)ser->data : NULL;
}

GBytes *g_variant_get_data_as_bytes(GVariant *value)
{
	DTKSerialized *ser = dtk_variant_serialized_cached(value);
	if (!ser)
		return NULL;
	return g_bytes_new(ser->data, ser->size);
}

void g_variant_store(GVariant *value, gpointer data)
{
	if (!value || !data)
		return;
	DTKSerialized *ser = dtk_variant_serialized_cached(value);
	if (!ser)
		return;
	if (ser->size > 0)
		memcpy(data, ser->data, ser->size);
}

static GVariant *dtk_variant_new_with_type(const gchar *type)
{
	GVariant *v = dtk_variant_alloc(type);
	return v;
}

static GVariant *dtk_deserialize_value(const gchar *type, gsize tlen,
				       const guint8 *data, gsize size, gint depth);

static GVariant *dtk_deserialize_tuple_like(const gchar *type, gsize tlen,
					    const guint8 *data, gsize size, gint depth)
{
	if (tlen < 2 || type[tlen - 1] != ')')
		return NULL;
	if (tlen == 2 && type[0] == '(') {
		if (size == 0) {
			return dtk_variant_new_with_type("()");
		}
		if (size == 1 && data && data[0] == 0)
			return dtk_variant_new_with_type("()");
		return NULL;
	}
	/* Collect member spans. */
	gsize max_members = tlen;
	gsize *member_off = g_new(gsize, max_members);
	gsize *member_len = g_new(gsize, max_members);
	DTKTypeInfo *member_info = g_new(DTKTypeInfo, max_members);
	gsize n_members = 0;
	gsize cursor = 1;
	gsize limit = tlen - 1;
	gsize n_frames = 0;
	gsize w = 0;
	gsize data_len = size;
	gsize *frames = NULL;
	while (cursor < limit) {
		gsize ml = dtk_type_len_n(type + cursor, limit - cursor);
		if (!ml || n_members >= max_members)
			goto fail;
		if (!dtk_type_info_ex(type + cursor, ml, &member_info[n_members], depth + 1))
			goto fail;
		member_off[n_members] = cursor;
		member_len[n_members] = ml;
		n_members++;
		cursor += ml;
	}
	if (cursor != limit)
		goto fail;
	for (gsize i = 0; i + 1 < n_members; i++)
		if (member_info[i].variable)
			n_frames++;
	if (n_frames > 0) {
		if (size == 0)
			goto fail;
		w = dtk_offset_width_for_size(size);
		if (n_frames > size / w)
			goto fail;
		gsize table_size = n_frames * w;
		if (size < table_size)
			goto fail;
		data_len = size - table_size;
		frames = g_new(gsize, n_frames);
		for (gsize i = 0; i < n_frames; i++)
			frames[i] = (gsize)dtk_read_le(data + data_len + i * w, w);
		/* Framing offsets are stored from last non-final member to first. */
		for (gsize i = 0; i < n_frames / 2; i++) {
			gsize tmp = frames[i];
			frames[i] = frames[n_frames - 1 - i];
			frames[n_frames - 1 - i] = tmp;
		}
	}
	GVariant *v = dtk_variant_alloc(type);
	v->u.arr.n = n_members;
	v->u.arr.items = n_members ? g_new0(GVariant *, n_members) : NULL;
	gsize pos = 0;
	gsize fi = 0;
	for (gsize i = 0; i < n_members; i++) {
		pos = dtk_align_up(pos, member_info[i].align);
		gsize start = pos;
		gsize end;
		if (member_info[i].variable) {
			if (i + 1 == n_members) {
				end = data_len;
			} else {
				if (fi >= n_frames)
					goto fail_v;
				end = frames[fi++];
			}
		} else {
			if (member_info[i].fixed == 0 ||
			    start > G_MAXSIZE - member_info[i].fixed)
				goto fail_v;
			end = start + member_info[i].fixed;
		}
		if (end < start || end > data_len)
			goto fail_v;
		GVariant *child = dtk_deserialize_value(type + member_off[i],
							member_len[i], data + start,
							end - start, depth + 1);
		if (!child)
			goto fail_v;
		v->u.arr.items[i] = g_variant_ref_sink(child);
		pos = end;
	}
	/* Validate framing offsets were all used and monotonic enough. */
	if (fi != n_frames)
		goto fail_v;
	/* Accept trailing fixed padding bytes if present (should be zero). */
	if (pos < data_len) {
		for (gsize k = pos; k < data_len; k++)
			if (data[k] != 0)
				goto fail_v;
	}
	/* For all-fixed tuples ensure size matches expected fixed size (or padding). */
	g_free(member_off);
	g_free(member_len);
	g_free(member_info);
	g_free(frames);
	return v;
fail_v:
	g_variant_unref(v);
fail:
	g_free(member_off);
	g_free(member_len);
	g_free(member_info);
	g_free(frames);
	return NULL;
}

static GVariant *dtk_deserialize_value(const gchar *type, gsize tlen,
				       const guint8 *data, gsize size, gint depth)
{
	if (depth > 64 || !type || tlen == 0)
		return NULL;
	gsize plen = dtk_type_len_n(type, tlen);
	if (!plen || plen != tlen)
		return NULL;
	if (size > 0 && !data)
		return NULL;
	DTKTypeInfo info;
	if (!dtk_type_info_ex(type, tlen, &info, depth))
		return NULL;
	if (tlen == 1) {
		switch (type[0]) {
		case 'b': {
			if (size != 1) return NULL;
			return g_variant_new_boolean(data[0] != 0);
		}
		case 'y': {
			if (size != 1) return NULL;
			return g_variant_new_byte(data[0]);
		}
		case 'n': {
			if (size != 2) return NULL;
			gint16 val = (gint16)(guint16)dtk_read_le(data, 2);
			return g_variant_new_int16(val);
		}
		case 'q': {
			if (size != 2) return NULL;
			return g_variant_new_uint16((guint16)dtk_read_le(data, 2));
		}
		case 'i': case 'h': {
			if (size != 4) return NULL;
			gint32 val = (gint32)(guint32)dtk_read_le(data, 4);
			return type[0] == 'h' ? g_variant_new_handle(val) : g_variant_new_int32(val);
		}
		case 'u': {
			if (size != 4) return NULL;
			return g_variant_new_uint32((guint32)dtk_read_le(data, 4));
		}
		case 'x': {
			if (size != 8) return NULL;
			return g_variant_new_int64((gint64)dtk_read_le(data, 8));
		}
		case 't': {
			if (size != 8) return NULL;
			return g_variant_new_uint64(dtk_read_le(data, 8));
		}
		case 'd': {
			if (size != 8) return NULL;
			guint64 bits = dtk_read_le(data, 8);
			gdouble d;
			memcpy(&d, &bits, 8);
			return g_variant_new_double(d);
		}
		case 's': case 'o': case 'g': {
			if (size == 0 || data[size - 1] != 0)
				return NULL;
			gsize slen = strnlen((const gchar *)data, size);
			if (slen != size - 1)
				return NULL;
			gchar *str = g_strndup((const gchar *)data, slen);
			GVariant *v;
			if (type[0] == 'o') {
				v = g_variant_new_object_path(str);
			} else if (type[0] == 'g') {
				v = g_variant_new_signature(str);
			} else {
				v = g_variant_new_take_string(str);
				str = NULL;
			}
			g_free(str);
			return v;
		}
		case 'v': {
			if (size < 3)
				return NULL;
			/* Find separator NUL scanning backwards from end. */
			gsize sep = size;
			while (sep > 0 && data[sep - 1] != 0)
				sep--;
			if (sep == 0)
				return NULL;
			gsize nul_pos = sep - 1;
			const gchar *child_type = (const gchar *)data + sep;
			gsize child_tlen = size - sep;
			if (child_tlen == 0)
				return NULL;
			gsize cplen = dtk_type_len_n(child_type, child_tlen);
			if (!cplen || cplen != child_tlen)
				return NULL;
			GVariant *child = dtk_deserialize_value(child_type, child_tlen,
								data, nul_pos, depth + 1);
			if (!child)
				return NULL;
			GVariant *v = dtk_variant_alloc("v");
			v->u.child = g_variant_ref_sink(child);
			return v;
		}
		default:
			return NULL;
		}
	}
	if (type[0] == 'm') {
		DTKTypeInfo childinfo;
		if (!dtk_type_info_ex(type + 1, tlen - 1, &childinfo, depth + 1) ||
		    childinfo.len != tlen - 1)
			return NULL;
		if (size == 0)
			return g_variant_new_maybe((const GVariantType *)(type + 1), NULL);
		gsize child_size = size;
		const guint8 *child_data = data;
		if (childinfo.variable) {
			if (size < 1 || data[size - 1] != 0)
				return NULL;
			child_size = size - 1;
		} else {
			if (size != childinfo.fixed)
				return NULL;
		}
		GVariant *child = dtk_deserialize_value(type + 1, tlen - 1,
							child_data, child_size, depth + 1);
		if (!child)
			return NULL;
		GVariant *v = dtk_variant_alloc(type);
		v->u.child = g_variant_ref_sink(child);
		return v;
	}
	if (type[0] == 'a') {
		DTKTypeInfo eleminfo;
		if (!dtk_type_info_ex(type + 1, tlen - 1, &eleminfo, depth + 1) ||
		    eleminfo.len != tlen - 1)
			return NULL;
		if (tlen == 2 && type[1] == 'y') {
			GVariant *v = dtk_variant_new_with_type("ay");
			v->u.bytes.n = size;
			v->u.bytes.data = size ? g_malloc(size) : NULL;
			if (size)
				memcpy(v->u.bytes.data, data, size);
			return v;
		}
		gsize n = 0;
		gsize *starts = NULL;
		gsize *ends = NULL;
		gsize w = 0;
		gsize data_len = size;
		if (eleminfo.fixed > 0 && !eleminfo.variable) {
			if (size % eleminfo.fixed != 0)
				return NULL;
			n = size / eleminfo.fixed;
			starts = n ? g_new(gsize, n) : NULL;
			ends = n ? g_new(gsize, n) : NULL;
			for (gsize i = 0; i < n; i++) {
				starts[i] = i * eleminfo.fixed;
				ends[i] = starts[i] + eleminfo.fixed;
			}
		} else {
			if (size == 0) {
				GVariant *v = dtk_variant_new_with_type(type);
				v->u.arr.n = 0;
				v->u.arr.items = NULL;
				return v;
			}
			w = dtk_offset_width_for_size(size);
			if (size < w)
				return NULL;
			gsize last_off = (gsize)dtk_read_le(data + size - w, w);
			if (last_off > size - w)
				return NULL;
			gsize table_size = size - last_off;
			if (w == 0 || table_size % w != 0)
				return NULL;
			n = table_size / w;
			if (n == 0)
				return NULL;
			data_len = last_off;
			starts = g_new(gsize, n);
			ends = g_new(gsize, n);
			gsize prev_end = 0;
			for (gsize i = 0; i < n; i++) {
				gsize start = dtk_align_up(prev_end, eleminfo.align);
				gsize end = (gsize)dtk_read_le(data + data_len + i * w, w);
				if (end < start || end > data_len) {
					g_free(starts);
					g_free(ends);
					return NULL;
				}
				starts[i] = start;
				ends[i] = end;
				prev_end = end;
			}
			if (prev_end > data_len) {
				g_free(starts);
				g_free(ends);
				return NULL;
			}
		}
		/* Preallocate children variants; for ay special raw copy. */
		if (tlen == 2 && type[1] == 'y') {
			g_free(starts);
			g_free(ends);
			return NULL;
		}
		GVariant **items = NULL;
		if (n > 0) {
			if (n > G_MAXSIZE / sizeof(GVariant *))
				goto arr_fail;
			items = g_new0(GVariant *, n);
		}
		for (gsize i = 0; i < n; i++) {
			gsize esize = ends[i] - starts[i];
			GVariant *child = dtk_deserialize_value(type + 1, tlen - 1,
								data + starts[i], esize,
								depth + 1);
			if (!child) {
				for (gsize j = 0; j < i; j++)
					g_variant_unref(items[j]);
				g_free(items);
				goto arr_fail;
			}
			items[i] = g_variant_ref_sink(child);
		}
		g_free(starts);
		g_free(ends);
		{
			GVariant *v = dtk_variant_new_with_type(type);
			v->u.arr.n = n;
			v->u.arr.items = items;
			return v;
		}
arr_fail:
		g_free(starts);
		g_free(ends);
		return NULL;
	}
	if (type[0] == '(' || type[0] == '{') {
		if (type[0] == '{') {
			if (tlen < 4 || type[tlen - 1] != '}' || !dtk_type_basic_char(type[1]))
				return NULL;
			gsize vlen = dtk_type_len_n(type + 2, tlen - 3);
			if (!vlen || vlen != tlen - 3)
				return NULL;
			DTKTypeInfo kinfo, vinfo;
			if (!dtk_type_info_basic(type[1], &kinfo) ||
			    !dtk_type_info_ex(type + 2, vlen, &vinfo, depth + 1) ||
			    vinfo.len != vlen)
				return NULL;
			gsize n_frames = kinfo.variable ? 1 : 0;
			gsize w = 0;
			gsize data_len = size;
			gsize kend;
			if (n_frames) {
				if (size == 0)
					return NULL;
				w = dtk_offset_width_for_size(size);
				if (size < w)
					return NULL;
				data_len = size - w;
				kend = (gsize)dtk_read_le(data + data_len, w);
			} else {
				kend = kinfo.fixed;
			}
			if (kend > data_len)
				return NULL;
			GVariant *key = dtk_deserialize_value(type + 1, 1, data, kend, depth + 1);
			if (!key)
				return NULL;
			gsize vstart = dtk_align_up(kend, vinfo.align);
			gsize vend;
			if (vinfo.variable) {
				vend = data_len;
			} else {
				if (vinfo.fixed == 0 || vstart > G_MAXSIZE - vinfo.fixed) {
					g_variant_unref(key);
					return NULL;
				}
				vend = vstart + vinfo.fixed;
			}
			if (vstart > data_len || vend < vstart || vend > data_len) {
				g_variant_unref(key);
				return NULL;
			}
			for (gsize k = vend; k < data_len; k++) {
				if (data[k] != 0) {
					g_variant_unref(key);
					return NULL;
				}
			}
			GVariant *val = dtk_deserialize_value(type + 2, vlen, data + vstart,
							      vend - vstart, depth + 1);
			if (!val) {
				g_variant_unref(key);
				return NULL;
			}
			GVariant *v = dtk_variant_alloc(type);
			v->u.arr.n = 2;
			v->u.arr.items = g_new(GVariant *, 2);
			v->u.arr.items[0] = g_variant_ref_sink(key);
			v->u.arr.items[1] = g_variant_ref_sink(val);
			return v;
		}
		return dtk_deserialize_tuple_like(type, tlen, data, size, depth);
	}
	return NULL;
}

GVariant *g_variant_new_from_data(const GVariantType *type, gconstpointer data,
				  gsize size, gboolean trusted,
				  GDestroyNotify notify, gpointer user_data)
{
	(void)trusted;
	if (!type) {
		g_warning("g_variant_new_from_data: type must not be NULL");
		return NULL;
	}
	gchar *ts = g_variant_type_dup_string(type);
	if (!ts || !g_variant_type_is_definite((const GVariantType *)ts)) {
		g_free(ts);
		g_warning("g_variant_new_from_data: type must be definite");
		return NULL;
	}
	if (size > 0 && !data) {
		g_free(ts);
		g_warning("g_variant_new_from_data: data is NULL with non-zero size");
		return NULL;
	}
	GVariant *v = dtk_deserialize_value(ts, strlen(ts), data, size, 0);
	g_free(ts);
	if (!v) {
		g_warning("g_variant_new_from_data: data is not in normal form");
		return NULL;
	}
	v->destroy = notify;
	v->destroy_data = user_data;
	return v;
}

GVariant *g_variant_new_from_bytes(const GVariantType *type, GBytes *bytes,
				   gboolean trusted)
{
	if (!bytes) {
		g_warning("g_variant_new_from_bytes: bytes must not be NULL");
		return NULL;
	}
	gsize size = 0;
	gconstpointer data = g_bytes_get_data(bytes, &size);
	return g_variant_new_from_data(type, data, size, trusted, NULL, NULL);
}

GVariant *g_variant_get_normal_form(GVariant *value)
{
	if (!value)
		return NULL;
	return g_variant_ref(value);
}

gboolean g_variant_is_normal_form(GVariant *value)
{
	if (!value || !value->type)
		return FALSE;
	if (!g_variant_type_is_definite((const GVariantType *)value->type))
		return FALSE;
	DTKSerialized *ser = dtk_variant_serialized_cached(value);
	return ser != NULL;
}

static GVariant *dtk_variant_byteswap_internal(GVariant *value)
{
	if (!value || !value->type)
		return NULL;
	const gchar *t = value->type;
	gsize tlen = dtk_type_len(t);
	if (!tlen)
		return NULL;
	if (tlen == 1) {
		switch (t[0]) {
		case 'b': return g_variant_new_boolean(value->u.b);
		case 'y': return g_variant_new_byte(value->u.y);
		case 'n': return g_variant_new_int16((gint16)__builtin_bswap16((guint16)value->u.n));
		case 'q': return g_variant_new_uint16(__builtin_bswap16(value->u.q));
		case 'i': return g_variant_new_int32((gint32)__builtin_bswap32((guint32)value->u.i));
		case 'h': return g_variant_new_handle((gint32)__builtin_bswap32((guint32)value->u.i));
		case 'u': return g_variant_new_uint32(__builtin_bswap32(value->u.u));
		case 'x': return g_variant_new_int64((gint64)__builtin_bswap64((guint64)value->u.x));
		case 't': return g_variant_new_uint64(__builtin_bswap64(value->u.t));
		case 'd': {
			guint64 bits;
			memcpy(&bits, &value->u.d, 8);
			bits = __builtin_bswap64(bits);
			gdouble d;
			memcpy(&d, &bits, 8);
			return g_variant_new_double(d);
		}
		case 's': case 'o': case 'g': {
			gchar *s = value->u.s ? g_strdup(value->u.s) : g_strdup("");
			GVariant *v = dtk_variant_new_string_type(t, s, TRUE);
			return v;
		}
		case 'v': {
			GVariant *child = dtk_variant_byteswap_internal(value->u.child);
			if (!child)
				return NULL;
			return g_variant_new_variant(child);
		}
		default:
			return NULL;
		}
	}
	if (t[0] == 'm') {
		if (!value->u.child) {
			gchar *ctype = g_strndup(t + 1, tlen - 1);
			GVariant *v = g_variant_new_maybe((const GVariantType *)ctype, NULL);
			g_free(ctype);
			return v;
		}
		GVariant *child = dtk_variant_byteswap_internal(value->u.child);
		if (!child)
			return NULL;
		gchar *ctype = g_strndup(t + 1, tlen - 1);
		GVariant *v = g_variant_new_maybe((const GVariantType *)ctype, child);
		g_free(ctype);
		return v;
	}
	if (t[0] == 'a') {
		if (tlen == 2 && t[1] == 'y')
			return dtk_variant_new_ay(value->u.bytes.data, value->u.bytes.n);
		gsize n = value->u.arr.n;
		GVariant **kids = n ? g_new(GVariant *, n) : NULL;
		for (gsize i = 0; i < n; i++) {
			kids[i] = dtk_variant_byteswap_internal(value->u.arr.items[i]);
			if (!kids[i]) {
				for (gsize j = 0; j < i; j++)
					g_variant_unref(kids[j]);
				g_free(kids);
				return NULL;
			}
		}
		gchar *ctype = g_strndup(t + 1, tlen - 1);
		GVariant *v = g_variant_new_array((const GVariantType *)ctype, kids, n);
		g_free(ctype);
		/* new_array consumes floating children; if any were nonfloating? ours are floating. */
		g_free(kids);
		return v;
	}
	if (t[0] == '(' || t[0] == '{') {
		gsize n = value->u.arr.n;
		GVariant **kids = n ? g_new(GVariant *, n) : NULL;
		for (gsize i = 0; i < n; i++) {
			kids[i] = dtk_variant_byteswap_internal(value->u.arr.items[i]);
			if (!kids[i]) {
				for (gsize j = 0; j < i; j++)
					g_variant_unref(kids[j]);
				g_free(kids);
				return NULL;
			}
		}
		GVariant *v;
		if (t[0] == '{') {
			if (n != 2) {
				g_free(kids);
				return NULL;
			}
			v = g_variant_new_dict_entry(kids[0], kids[1]);
		} else {
			v = g_variant_new_tuple(kids, n);
		}
		g_free(kids);
		return v;
	}
	return NULL;
}

GVariant *g_variant_byteswap(GVariant *value)
{
	if (!value)
		return NULL;
	GVariant *v = dtk_variant_byteswap_internal(value);
	return v ? g_variant_ref_sink(v) : NULL;
}

/* ------------------------------------------------------------------ */
/* Text printer                                                        */
/* ------------------------------------------------------------------ */

static void dtk_print_quoted(GString *out, const gchar *s, gchar quote)
{
	g_string_append_c(out, quote);
	if (s) {
		for (const guchar *p = (const guchar *)s; *p; p++) {
			guchar c = *p;
			if (c == (guchar)quote || c == '\\')
				g_string_append_printf(out, "\\%c", c);
			else if (c == '\n') g_string_append(out, "\\n");
			else if (c == '\r') g_string_append(out, "\\r");
			else if (c == '\t') g_string_append(out, "\\t");
			else if (c == '\b') g_string_append(out, "\\b");
			else if (c == '\f') g_string_append(out, "\\f");
			else if (c < 0x20 || c == 0x7f)
				g_string_append_printf(out, "\\x%02x", c);
			else
				g_string_append_c(out, (gchar)c);
		}
	}
	g_string_append_c(out, quote);
}

static void dtk_print_string(GString *out, const gchar *s)
{
	const gchar *str = s ? s : "";
	gboolean has_single = strchr(str, '\'') != NULL;
	gboolean has_double = strchr(str, '"') != NULL;
	if (has_single && !has_double)
		dtk_print_quoted(out, str, '"');
	else
		dtk_print_quoted(out, str, '\'');
}

static void dtk_print_bytes_quoted(GString *out, const guint8 *data, gsize n)
{
	g_string_append(out, "b'");
	for (gsize i = 0; i < n; i++) {
		guint8 c = data[i];
		if (c == '\\' || c == '\'')
			g_string_append_printf(out, "\\%c", c);
		else if (c == '\n') g_string_append(out, "\\n");
		else if (c == '\r') g_string_append(out, "\\r");
		else if (c == '\t') g_string_append(out, "\\t");
		else if (c >= 32 && c < 127)
			g_string_append_c(out, (gchar)c);
		else
			g_string_append_printf(out, "\\x%02x", c);
	}
	g_string_append_c(out, '\'');
}

static void dtk_print_value(GString *out, GVariant *value, gboolean annotate);

static gboolean dtk_variant_is_bytestring_normal(GVariant *v)
{
	if (!v || !dtk_variant_type_is_ay(v->type) || v->u.bytes.n == 0 ||
	    !v->u.bytes.data)
		return FALSE;
	if (v->u.bytes.data[v->u.bytes.n - 1] != 0)
		return FALSE;
	for (gsize i = 0; i + 1 < v->u.bytes.n; i++)
		if (v->u.bytes.data[i] == 0)
			return FALSE;
	return TRUE;
}

static void dtk_print_value(GString *out, GVariant *value, gboolean annotate)
{
	if (!value || !value->type) {
		g_string_append(out, "nothing");
		return;
	}
	const gchar *t = value->type;
	gsize tlen = dtk_type_len(t);
	if (tlen == 1) {
		switch (t[0]) {
		case 'b':
			g_string_append(out, value->u.b ? "true" : "false");
			return;
		case 'y':
			if (annotate)
				g_string_append_printf(out, "byte 0x%02x", value->u.y);
			else
				g_string_append_printf(out, "0x%02x", value->u.y);
			return;
		case 'n':
			if (annotate)
				g_string_append_printf(out, "int16 %d", value->u.n);
			else
				g_string_append_printf(out, "%d", value->u.n);
			return;
		case 'q':
			if (annotate)
				g_string_append_printf(out, "uint16 %u", value->u.q);
			else
				g_string_append_printf(out, "%u", value->u.q);
			return;
		case 'i':
			g_string_append_printf(out, "%d", value->u.i);
			return;
		case 'h':
			if (annotate)
				g_string_append_printf(out, "handle %d", value->u.i);
			else
				g_string_append_printf(out, "%d", value->u.i);
			return;
		case 'u':
			if (annotate)
				g_string_append_printf(out, "uint32 %u", value->u.u);
			else
				g_string_append_printf(out, "%u", value->u.u);
			return;
		case 'x':
			if (annotate)
				g_string_append_printf(out, "int64 %lld", (long long)value->u.x);
			else
				g_string_append_printf(out, "%lld", (long long)value->u.x);
			return;
		case 't':
			if (annotate)
				g_string_append_printf(out, "uint64 %llu",
						       (unsigned long long)value->u.t);
			else
				g_string_append_printf(out, "%llu", (unsigned long long)value->u.t);
			return;
		case 'd': {
			gchar buf[64];
			g_snprintf(buf, sizeof(buf), "%.17g", value->u.d);
			g_string_append(out, buf);
			if (strchr(buf, '.') == NULL && strchr(buf, 'e') == NULL &&
			    strchr(buf, 'E') == NULL && strchr(buf, 'n') == NULL &&
			    strchr(buf, 'i') == NULL)
				g_string_append(out, ".0");
			return;
		}
		case 's':
			dtk_print_string(out, value->u.s);
			return;
		case 'o':
			if (annotate)
				g_string_append(out, "objectpath ");
			dtk_print_string(out, value->u.s);
			return;
		case 'g':
			if (annotate)
				g_string_append(out, "signature ");
			dtk_print_string(out, value->u.s);
			return;
		case 'v':
			g_string_append_c(out, '<');
			dtk_print_value(out, value->u.child, TRUE);
			g_string_append_c(out, '>');
			return;
		default:
			break;
		}
	}
	if (t[0] == 'm') {
		if (annotate) {
			g_string_append_c(out, '@');
			g_string_append(out, t);
			g_string_append_c(out, ' ');
		}
		if (!value->u.child) {
			g_string_append(out, "nothing");
		} else {
			dtk_print_value(out, value->u.child, FALSE);
		}
		return;
	}
	if (t[0] == 'a') {
		if (dtk_variant_type_is_ay(t)) {
			if (dtk_variant_is_bytestring_normal(value)) {
				dtk_print_bytes_quoted(out, value->u.bytes.data,
						       value->u.bytes.n - 1);
			} else {
				if (annotate && value->u.bytes.n == 0) {
					g_string_append_c(out, '@');
					g_string_append(out, t);
					g_string_append_c(out, ' ');
				}
				g_string_append_c(out, '[');
				for (gsize i = 0; i < value->u.bytes.n; i++) {
					if (i)
						g_string_append(out, ", ");
					if (i == 0 && annotate)
						g_string_append(out, "byte ");
					g_string_append_printf(out, "0x%02x",
							       value->u.bytes.data[i]);
				}
				g_string_append_c(out, ']');
			}
			return;
		}
		/* Dictionary arrays (a{...}) print with colon form. */
		if (tlen > 3 && t[1] == '{') {
			if (value->u.arr.n == 0 && annotate) {
				g_string_append_c(out, '@');
				g_string_append(out, t);
				g_string_append_c(out, ' ');
			}
			g_string_append_c(out, '{');
			for (gsize i = 0; i < value->u.arr.n; i++) {
				if (i)
					g_string_append(out, ", ");
				GVariant *entry = value->u.arr.items[i];
				if (entry->u.arr.n != 2)
					continue;
				dtk_print_value(out, entry->u.arr.items[0], annotate && i == 0);
				g_string_append(out, ": ");
				dtk_print_value(out, entry->u.arr.items[1], annotate && i == 0);
			}
			g_string_append_c(out, '}');
			return;
		}
		if (value->u.arr.n == 0 && annotate) {
			g_string_append_c(out, '@');
			g_string_append(out, t);
			g_string_append_c(out, ' ');
		}
		g_string_append_c(out, '[');
		for (gsize i = 0; i < value->u.arr.n; i++) {
			if (i)
				g_string_append(out, ", ");
			dtk_print_value(out, value->u.arr.items[i], annotate && i == 0);
		}
		g_string_append_c(out, ']');
		return;
	}
	if (t[0] == '{') {
		if (value->u.arr.n != 2)
			return;
		g_string_append_c(out, '{');
		dtk_print_value(out, value->u.arr.items[0], FALSE);
		g_string_append(out, ", ");
		dtk_print_value(out, value->u.arr.items[1], annotate);
		g_string_append_c(out, '}');
		return;
	}
	if (t[0] == '(') {
		if (value->u.arr.n == 0 && annotate) {
			g_string_append_c(out, '@');
			g_string_append(out, t);
			g_string_append_c(out, ' ');
		}
		g_string_append_c(out, '(');
		for (gsize i = 0; i < value->u.arr.n; i++) {
			if (i)
				g_string_append(out, ", ");
			dtk_print_value(out, value->u.arr.items[i], annotate);
		}
		if (value->u.arr.n == 1)
			g_string_append_c(out, ',');
		g_string_append_c(out, ')');
		return;
	}
	g_string_append(out, "nothing");
}

gchar *g_variant_print(GVariant *value, gboolean type_annotate)
{
	GString *out = g_string_new(NULL);
	dtk_print_value(out, value, type_annotate);
	return g_string_free_and_steal(out);
}

GString *g_variant_print_string(GVariant *value, GString *string, gboolean type_annotate)
{
	if (string == NULL)
		string = g_string_new(NULL);
	dtk_print_value(string, value, type_annotate);
	return string;
}

/* ------------------------------------------------------------------ */
/* Text parser                                                         */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-variant-parse-error-quark, g_variant_parse_error)
G_DEFINE_QUARK(g-variant-parser-get-error-quark, g_variant_parser_get_error)

typedef struct DTKVParser {
	const gchar *p;
	const gchar *limit;
	GError **error;
	gint depth;
} DTKVParser;

static void dtk_vp_skip(DTKVParser *ps)
{
	while (ps->p < ps->limit && g_ascii_isspace(*ps->p))
		ps->p++;
}

static gboolean dtk_vp_error(DTKVParser *ps, GVariantParseError code, const gchar *msg)
{
	if (ps->error && !*ps->error)
		g_set_error_literal(ps->error, G_VARIANT_PARSE_ERROR, code, msg);
	return FALSE;
}

static gchar *dtk_vp_parse_quoted_bytes(DTKVParser *ps, guchar quote, gsize *out_len)
{
	if (ps->p >= ps->limit || (guchar)*ps->p != quote)
		return NULL;
	ps->p++;
	GByteArray *out = g_byte_array_new();
	while (ps->p < ps->limit && *ps->p && (guchar)*ps->p != quote) {
		guchar c = (guchar)*ps->p++;
		if (c == '\\') {
			if (ps->p >= ps->limit || !*ps->p) {
				g_byte_array_free(out, TRUE);
				return NULL;
			}
			gchar esc = *ps->p++;
			switch (esc) {
			case 'n': g_byte_array_append(out, (const guint8 *)"\n", 1); break;
			case 'r': g_byte_array_append(out, (const guint8 *)"\r", 1); break;
			case 't': g_byte_array_append(out, (const guint8 *)"\t", 1); break;
			case 'b': g_byte_array_append(out, (const guint8 *)"\b", 1); break;
			case 'f': g_byte_array_append(out, (const guint8 *)"\f", 1); break;
			case 'v': g_byte_array_append(out, (const guint8 *)"\v", 1); break;
			case 'a': g_byte_array_append(out, (const guint8 *)"\a", 1); break;
			case '\\': g_byte_array_append(out, (const guint8 *)"\\", 1); break;
			case '\'': g_byte_array_append(out, (const guint8 *)"'", 1); break;
			case '"': g_byte_array_append(out, (const guint8 *)"\"", 1); break;
			case 'x': {
				guint val = 0;
				gboolean ok = TRUE;
				for (int i = 0; i < 2; i++) {
					if (ps->p >= ps->limit || !g_ascii_isxdigit(*ps->p)) {
						ok = FALSE;
						break;
					}
					val = val * 16 + (guint)g_ascii_xdigit_value(*ps->p++);
				}
				if (!ok) {
					g_byte_array_free(out, TRUE);
					return NULL;
				}
				guint8 b = (guint8)val;
				g_byte_array_append(out, &b, 1);
				break;
			}
			case 'u': case 'U': {
				int digits = esc == 'u' ? 4 : 8;
				guint32 cp = 0;
				gboolean ok = TRUE;
				for (int i = 0; i < digits; i++) {
					if (ps->p >= ps->limit || !g_ascii_isxdigit(*ps->p)) {
						ok = FALSE;
						break;
					}
					cp = cp * 16 + (guint32)g_ascii_xdigit_value(*ps->p++);
				}
				if (!ok || cp > 0x10ffff) {
					g_byte_array_free(out, TRUE);
					return NULL;
				}
				guint8 utf8[4];
				gsize n = 0;
				if (cp < 0x80) {
					utf8[n++] = (guint8)cp;
				} else if (cp < 0x800) {
					utf8[n++] = (guint8)(0xc0 | (cp >> 6));
					utf8[n++] = (guint8)(0x80 | (cp & 0x3f));
				} else if (cp < 0x10000) {
					utf8[n++] = (guint8)(0xe0 | (cp >> 12));
					utf8[n++] = (guint8)(0x80 | ((cp >> 6) & 0x3f));
					utf8[n++] = (guint8)(0x80 | (cp & 0x3f));
				} else {
					utf8[n++] = (guint8)(0xf0 | (cp >> 18));
					utf8[n++] = (guint8)(0x80 | ((cp >> 12) & 0x3f));
					utf8[n++] = (guint8)(0x80 | ((cp >> 6) & 0x3f));
					utf8[n++] = (guint8)(0x80 | (cp & 0x3f));
				}
				g_byte_array_append(out, utf8, (guint)n);
				break;
			}
			default:
				g_byte_array_append(out, (const guint8 *)&esc, 1);
				break;
			}
		} else {
			g_byte_array_append(out, &c, 1);
		}
	}
	if (ps->p >= ps->limit || *ps->p != (gchar)quote) {
		g_byte_array_free(out, TRUE);
		return NULL;
	}
	ps->p++;
	guint8 zero = 0;
	g_byte_array_append(out, &zero, 1);
	if (out_len)
		*out_len = out->len - 1;
	return (gchar *)g_byte_array_free(out, FALSE);
}

static gchar *dtk_vp_parse_quoted(DTKVParser *ps)
{
	if (ps->p >= ps->limit || (*ps->p != '\'' && *ps->p != '"'))
		return NULL;
	gsize len = 0;
	gchar *res = dtk_vp_parse_quoted_bytes(ps, (guchar)*ps->p, &len);
	return res;
}

static GVariant *dtk_vp_parse_value(DTKVParser *ps, const gchar *expected);

static const gchar *dtk_parse_type_keyword(const gchar *word, gsize len)
{
	static const struct { const char *name; const char *type; } names[] = {
		{ "boolean", "b" }, { "byte", "y" }, { "int16", "n" },
		{ "uint16", "q" }, { "int32", "i" }, { "uint32", "u" },
		{ "int64", "x" }, { "uint64", "t" }, { "handle", "h" },
		{ "double", "d" }, { "string", "s" }, { "objectpath", "o" },
		{ "signature", "g" }, { "variant", "v" },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(names); i++) {
		if (strlen(names[i].name) == len && strncmp(word, names[i].name, len) == 0)
			return names[i].type;
	}
	return NULL;
}

static GVariant *dtk_vp_parse_number(DTKVParser *ps, const gchar *expected)
{
	dtk_vp_skip(ps);
	if (ps->p >= ps->limit)
		return NULL;
	const gchar *start = ps->p;
	if (*ps->p == '+' || *ps->p == '-')
		ps->p++;
	const gchar *digits = ps->p;
	if (ps->p + 1 < ps->limit && ps->p[0] == '0' &&
	    (ps->p[1] == 'x' || ps->p[1] == 'X')) {
		ps->p += 2;
		const gchar *hex_start = ps->p;
		while (ps->p < ps->limit && g_ascii_isxdigit(*ps->p))
			ps->p++;
		if (ps->p == hex_start)
			return NULL;
		guint64 val = 0;
		gboolean neg = *start == '-';
		const gchar *q = (*start == '+' || *start == '-') ? start + 3 : start + 2;
		for (; q < ps->p; q++)
			val = (val << 4) | (guint64)g_ascii_xdigit_value(*q);
		if (neg)
			val = (guint64)(-(gint64)val);
		gchar c = expected && expected[0] && expected[1] == '\0' ? expected[0] : 0;
		if (c == 'y' && val > 0xff) return NULL;
		if (c == 'n') return g_variant_new_int16((gint16)val);
		if (c == 'q') return g_variant_new_uint16((guint16)val);
		if (c == 'i') return g_variant_new_int32((gint32)val);
		if (c == 'u') return g_variant_new_uint32((guint32)val);
		if (c == 'h') return g_variant_new_handle((gint32)val);
		if (c == 'x') return g_variant_new_int64((gint64)val);
		if (c == 't') return g_variant_new_uint64(val);
		if (c == 'd') return g_variant_new_double((gdouble)val);
		if (c == 'y') return g_variant_new_byte((guint8)val);
		if (c != 0)
			return NULL;
		if (neg || val > (guint64)G_MAXINT32) {
			if (val <= (guint64)G_MAXINT64)
				return g_variant_new_int64((gint64)val);
		}
		return val <= (guint64)G_MAXINT32 ? g_variant_new_int32((gint32)val) :
		       g_variant_new_int64((gint64)val);
	}
	/* Double detection */
	const gchar *scan = digits;
	while (scan < ps->limit && g_ascii_isdigit(*scan))
		scan++;
	gboolean is_double = scan < ps->limit &&
			     (*scan == '.' || *scan == 'e' || *scan == 'E');
	gchar c = expected && expected[0] && expected[1] == '\0' ? expected[0] : 0;
	if (c == 'd')
		is_double = TRUE;
	if (is_double) {
		if (ps->p >= ps->limit)
			return NULL;
		gchar *end = NULL;
		errno = 0;
		gdouble d = g_ascii_strtod(start, &end);
		if (end == start || end > ps->limit)
			return NULL;
		ps->p = end;
		if (c != 0 && c != 'd')
			return NULL;
		return g_variant_new_double(d);
	}
	if (scan == digits)
		return NULL;
	ps->p = scan;
	errno = 0;
	gchar *end = NULL;
	if (*start == '-') {
		gint64 v = g_ascii_strtoll(start, &end, 10);
		if (end == start || end > ps->limit || errno == ERANGE)
			return NULL;
		ps->p = end;
		if (c == 0 || c == 'i') {
			if (v < G_MININT32 || v > G_MAXINT32) {
				if (c == 'i')
					return NULL;
				return g_variant_new_int64(v);
			}
			return g_variant_new_int32((gint32)v);
		}
		if (c == 'x') return g_variant_new_int64(v);
		if (c == 'n' && v >= G_MININT16 && v <= G_MAXINT16)
			return g_variant_new_int16((gint16)v);
		if (c == 'h' && v >= G_MININT32 && v <= G_MAXINT32)
			return g_variant_new_handle((gint32)v);
		if (c == 'y' && v >= 0 && v <= 255) return g_variant_new_byte((guint8)v);
		if (c == 'q' && v >= 0 && v <= G_MAXUINT16) return g_variant_new_uint16((guint16)v);
		if (c == 'u' && v >= 0 && v <= G_MAXUINT32) return g_variant_new_uint32((guint32)v);
		if (c == 't' && v >= 0) return g_variant_new_uint64((guint64)v);
		if (c == 'd') return g_variant_new_double((gdouble)v);
		return NULL;
	}
	guint64 uv = g_ascii_strtoull(start, &end, 10);
	if (end == start || end > ps->limit || errno == ERANGE)
		return NULL;
	ps->p = end;
	switch (c) {
	case 0:
		if (uv <= (guint64)G_MAXINT32)
			return g_variant_new_int32((gint32)uv);
		return g_variant_new_int64((gint64)uv);
	case 'y': return uv <= 0xff ? g_variant_new_byte((guint8)uv) : NULL;
	case 'n': return uv <= (guint64)G_MAXINT16 ? g_variant_new_int16((gint16)uv) : NULL;
	case 'q': return uv <= 0xffff ? g_variant_new_uint16((guint16)uv) : NULL;
	case 'i': return uv <= (guint64)G_MAXINT32 ? g_variant_new_int32((gint32)uv) : NULL;
	case 'u': return uv <= G_MAXUINT32 ? g_variant_new_uint32((guint32)uv) : NULL;
	case 'h': return uv <= (guint64)G_MAXINT32 ? g_variant_new_handle((gint32)uv) : NULL;
	case 'x': return uv <= (guint64)G_MAXINT64 ? g_variant_new_int64((gint64)uv) : NULL;
	case 't': return g_variant_new_uint64(uv);
	case 'd': return g_variant_new_double((gdouble)uv);
	default: return NULL;
	}
}

static gchar *dtk_expected_elem(const gchar *expected, gint *depth)
{
	if (!expected || expected[0] != 'a' || !expected[1])
		return NULL;
	gsize len = dtk_type_len(expected + 1);
	if (!len)
		return NULL;
	(*depth)++;
	return g_strndup(expected + 1, len);
}

static GVariant *dtk_vp_parse_array(DTKVParser *ps, const gchar *expected)
{
	if (ps->p >= ps->limit || *ps->p != '[')
		return NULL;
	ps->p++;
	gchar *elem_expected = dtk_expected_elem(expected, &ps->depth);
	if (expected && expected[0] == 'a' && !elem_expected) {
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_INVALID_TYPE_STRING,
			     "Invalid array type");
		return NULL;
	}
	GPtrArray *children = g_ptr_array_new_with_free_func((GDestroyNotify)g_variant_unref);
	gchar *inferred_type = NULL;
	dtk_vp_skip(ps);
	while (ps->p < ps->limit && *ps->p != ']') {
		const gchar *elem_exp = elem_expected ? elem_expected : inferred_type;
		GVariant *item = dtk_vp_parse_value(ps, elem_exp);
		if (!item) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
				     "Invalid array element");
			g_ptr_array_unref(children);
			g_free(elem_expected);
			g_free(inferred_type);
			return NULL;
		}
		if (!elem_expected && !inferred_type) {
			inferred_type = g_strdup(item->type);
			if (!g_variant_type_is_definite((const GVariantType *)inferred_type)) {
				g_variant_unref(item);
				g_ptr_array_unref(children);
				g_free(elem_expected);
				g_free(inferred_type);
				dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_CANNOT_INFER_TYPE,
					     "Cannot infer array element type");
				return NULL;
			}
		}
		if (elem_expected && !dtk_type_exact_string(item->type, elem_expected)) {
			g_variant_unref(item);
			g_ptr_array_unref(children);
			g_free(elem_expected);
			g_free(inferred_type);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
				     "Array element type mismatch");
			return NULL;
		}
		g_ptr_array_add(children, g_variant_ref_sink(item));
		dtk_vp_skip(ps);
		if (ps->p < ps->limit && *ps->p == ',') {
			ps->p++;
			dtk_vp_skip(ps);
			if (ps->p < ps->limit && *ps->p == ']')
				break;
		} else if (ps->p >= ps->limit || *ps->p != ']') {
			g_ptr_array_unref(children);
			g_free(elem_expected);
			g_free(inferred_type);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
				     "Expected ',' or ']'");
			return NULL;
		}
	}
	if (ps->p >= ps->limit || *ps->p != ']') {
		g_ptr_array_unref(children);
		g_free(elem_expected);
		g_free(inferred_type);
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN, "Unterminated array");
		return NULL;
	}
	ps->p++;
	const gchar *etype = elem_expected ? elem_expected : inferred_type;
	if (!etype) {
		g_ptr_array_unref(children);
		g_free(elem_expected);
		g_free(inferred_type);
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_CANNOT_INFER_TYPE,
			     "Cannot infer type of empty array");
		return NULL;
	}
	GVariant *v = dtk_variant_new_array_from_children(etype,
							   (GVariant *const *)children->pdata,
							   children->len, TRUE);
	g_ptr_array_unref(children);
	g_free(elem_expected);
	g_free(inferred_type);
	if (!v)
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR, "Invalid array");
	return v;
}

static GVariant *dtk_vp_parse_tuple(DTKVParser *ps, const gchar *expected, gint depth);

static GVariant *dtk_vp_parse_dict_braces(DTKVParser *ps, const gchar *expected)
{
	if (ps->p >= ps->limit || *ps->p != '{')
		return NULL;
	ps->p++;
	gboolean is_array = FALSE;
	gboolean infer = FALSE;
	gchar *entry_type = NULL;
	if (expected) {
		if (expected[0] == 'a' && expected[1] == '{') {
			is_array = TRUE;
			entry_type = g_strdup(expected + 1);
		} else if (expected[0] == '{') {
			entry_type = g_strdup(expected);
		} else {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
				     "Dictionary expected");
			return NULL;
		}
	} else {
		infer = TRUE;
		is_array = TRUE;
	}
	gchar *key_type = NULL;
	gchar *val_type = NULL;
	if (!infer) {
		gsize elen = dtk_type_len(entry_type);
		if (!elen || entry_type[0] != '{' || elen < 4 ||
		    entry_type[elen - 1] != '}' || !dtk_type_basic_char(entry_type[1])) {
			g_free(entry_type);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_INVALID_TYPE_STRING,
				     "Invalid dictionary type");
			return NULL;
		}
		key_type = g_strndup(entry_type + 1, 1);
		val_type = g_strndup(entry_type + 2, elen - 3);
	}
	GPtrArray *entries = g_ptr_array_new_with_free_func((GDestroyNotify)g_variant_unref);
	dtk_vp_skip(ps);
	if (!is_array && (ps->p >= ps->limit || *ps->p == '}')) {
		g_ptr_array_unref(entries);
		g_free(entry_type);
		g_free(key_type);
		g_free(val_type);
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
			     "Expected dictionary entry");
		return NULL;
	}
	while (ps->p < ps->limit && *ps->p != '}') {
		GVariant *key = dtk_vp_parse_value(ps, key_type);
		if (!key) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
				     "Invalid dictionary key");
			goto fail;
		}
		dtk_vp_skip(ps);
		if (ps->p >= ps->limit || (*ps->p != ':' && *ps->p != ',')) {
			g_variant_unref(key);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
				     "Expected ':' in dictionary entry");
			goto fail;
		}
		ps->p++;
		GVariant *val = dtk_vp_parse_value(ps, val_type);
		if (!val) {
			g_variant_unref(key);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
				     "Invalid dictionary value");
			goto fail;
		}
		if (infer) {
			key_type = g_strdup(key->type);
			val_type = g_strdup(val->type);
			entry_type = g_strdup_printf("{%s%s}", key_type, val_type);
			infer = FALSE;
		}
		GVariant *entry = g_variant_new_dict_entry(key, val);
		if (!entry) {
			g_variant_unref(key);
			g_variant_unref(val);
			goto fail;
		}
		g_ptr_array_add(entries, g_variant_ref_sink(entry));
		if (!is_array)
			break;
		dtk_vp_skip(ps);
		if (ps->p < ps->limit && *ps->p == ',') {
			ps->p++;
			dtk_vp_skip(ps);
			if (ps->p < ps->limit && *ps->p == '}')
				break;
		} else if (ps->p >= ps->limit || *ps->p != '}') {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
				     "Expected ',' or '}'");
			goto fail;
		}
	}
	if (ps->p >= ps->limit || *ps->p != '}') {
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
			     "Unterminated dictionary");
		goto fail;
	}
	ps->p++;
	if (!is_array) {
		if (entries->len != 1) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
				     "Expected single dictionary entry");
			goto fail;
		}
		GVariant *entry = (({ GVariant *_e = entries->pdata[0]; entries->pdata[0] = NULL; _e; }));
		/* The array held a non-floating reference; transfer it as a
		 * freshly constructed floating reference for consistency. */
		__atomic_store_n(&entry->floating, TRUE, __ATOMIC_RELEASE);
		g_ptr_array_unref(entries);
		g_free(entry_type);
		g_free(key_type);
		g_free(val_type);
		return entry;
	}
	GVariant *v = dtk_variant_new_array_from_children(entry_type,
							   (GVariant *const *)entries->pdata,
							   entries->len, TRUE);
	g_ptr_array_unref(entries);
	g_free(entry_type);
	g_free(key_type);
	g_free(val_type);
	if (!v)
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR, "Invalid dictionary");
	return v;
fail:
	g_ptr_array_unref(entries);
	g_free(entry_type);
	g_free(key_type);
	g_free(val_type);
	return NULL;
}

static GVariant *dtk_vp_parse_tuple(DTKVParser *ps, const gchar *expected, gint depth)
{
	(void)depth;
	if (ps->p >= ps->limit || *ps->p != '(')
		return NULL;
	ps->p++;
	GPtrArray *children = g_ptr_array_new_with_free_func((GDestroyNotify)g_variant_unref);
	gsize exp_cursor = 0;
	gsize exp_len = 0;
	gboolean exp_is_r = FALSE;
	if (expected) {
		exp_len = dtk_type_len(expected);
		if (expected[0] == '(' && exp_len >= 2 && expected[exp_len - 1] == ')') {
			exp_cursor = 1;
		} else if (expected[0] == 'r' && exp_len == 1) {
			exp_is_r = TRUE;
		} else {
			g_ptr_array_unref(children);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
				     "Tuple expected");
			return NULL;
		}
	}
	dtk_vp_skip(ps);
	while (ps->p < ps->limit && *ps->p != ')') {
		gchar *member_exp = NULL;
		if (expected && !exp_is_r) {
			if (exp_cursor >= exp_len - 1) {
				g_ptr_array_unref(children);
				dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
					     "Too many tuple members");
				return NULL;
			}
			gsize ml = dtk_type_len_n(expected + exp_cursor,
						  exp_len - 1 - exp_cursor);
			if (!ml) {
				g_ptr_array_unref(children);
				dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
					     "Invalid tuple type");
				return NULL;
			}
			member_exp = g_strndup(expected + exp_cursor, ml);
			exp_cursor += ml;
		}
		GVariant *item = dtk_vp_parse_value(ps, member_exp);
		g_free(member_exp);
		if (!item) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
				     "Invalid tuple element");
			g_ptr_array_unref(children);
			return NULL;
		}
		g_ptr_array_add(children, g_variant_ref_sink(item));
		dtk_vp_skip(ps);
		if (ps->p < ps->limit && *ps->p == ',') {
			ps->p++;
			dtk_vp_skip(ps);
			if (ps->p < ps->limit && *ps->p == ')')
				break;
		} else if (ps->p >= ps->limit || *ps->p != ')') {
			g_ptr_array_unref(children);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
				     "Expected ',' or ')'");
			return NULL;
		}
	}
	if (ps->p >= ps->limit || *ps->p != ')') {
		g_ptr_array_unref(children);
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
			     "Unterminated tuple");
		return NULL;
	}
	ps->p++;
	if (expected && !exp_is_r && exp_cursor != exp_len - 1) {
		g_ptr_array_unref(children);
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
			     "Too few tuple members");
		return NULL;
	}
	GVariant *v = g_variant_new_tuple((GVariant *const *)children->pdata,
					  children->len);
	g_ptr_array_unref(children);
	if (!v)
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR, "Invalid tuple");
	return v;
}

static GVariant *dtk_vp_parse_value(DTKVParser *ps, const gchar *expected)
{
	dtk_vp_skip(ps);
	if (ps->p >= ps->limit || !*ps->p) {
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED, "Expected value");
		return NULL;
	}
	if (++ps->depth > 64) {
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_RECURSION, "Recursion limit");
		return NULL;
	}
	GVariant *result = NULL;
	gchar *owned_expected = NULL;
	/* Maybe type handling for non-explicit tokens */
	if (expected && expected[0] == 'm' && expected[1] && *ps->p != '@') {
		gchar *child_exp = g_strdup(expected + 1);
		if (g_str_has_prefix(ps->p, "nothing") &&
		    (ps->p + 7 >= ps->limit || !g_ascii_isalnum(ps->p[7]))) {
			ps->p += 7;
			result = g_variant_new_maybe((const GVariantType *)child_exp, NULL);
			g_free(child_exp);
			ps->depth--;
			return result;
		}
		if (g_str_has_prefix(ps->p, "just") &&
		    (ps->p + 4 >= ps->limit || !g_ascii_isalnum(ps->p[4]))) {
			ps->p += 4;
		}
		GVariant *child = dtk_vp_parse_value(ps, child_exp);
		if (!child) {
			g_free(child_exp);
			ps->depth--;
			return NULL;
		}
		result = g_variant_new_maybe((const GVariantType *)child_exp, child);
		g_free(child_exp);
		ps->depth--;
		return result;
	}
	if (expected && !expected[0])
		expected = NULL;
	gchar c = *ps->p;
	if (c == '@') {
		ps->p++;
		const gchar *start = ps->p;
		const gchar *end = NULL;
		if (!dtk_type_scan_one(start, ps->limit, &end, FALSE, 0) || end == start) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_INVALID_TYPE_STRING,
				     "Invalid type annotation");
			ps->depth--;
			return NULL;
		}
		owned_expected = g_strndup(start, (gsize)(end - start));
		ps->p = end;
		if (expected && !dtk_type_exact_string(owned_expected, expected)) {
			g_free(owned_expected);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
				     "Type annotation mismatch");
			ps->depth--;
			return NULL;
		}
		expected = owned_expected;
		result = dtk_vp_parse_value(ps, expected);
		g_free(owned_expected);
		ps->depth--;
		return result;
	}
	if (c == '<') {
		ps->p++;
		GVariant *inner = dtk_vp_parse_value(ps, NULL);
		if (!inner) {
			ps->depth--;
			return NULL;
		}
		dtk_vp_skip(ps);
		if (ps->p >= ps->limit || *ps->p != '>') {
			g_variant_unref(inner);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
				     "Expected '>'");
			ps->depth--;
			return NULL;
		}
		ps->p++;
		result = g_variant_new_variant(inner);
		if (!result)
			g_variant_unref(inner);
		ps->depth--;
		return result;
	}
	if (c == 'b' && ps->p + 1 < ps->limit &&
	    (ps->p[1] == '\'' || ps->p[1] == '"')) {
		ps->p++;
		gsize len = 0;
		gchar *bytes = dtk_vp_parse_quoted_bytes(ps, (guchar)*ps->p, &len);
		if (!bytes) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNTERMINATED_STRING_CONSTANT,
				     "Invalid bytestring");
			ps->depth--;
			return NULL;
		}
		if (expected && !dtk_type_exact_string(expected, "ay")) {
			g_free(bytes);
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
				     "Bytestring type mismatch");
			ps->depth--;
			return NULL;
		}
		result = dtk_variant_new_ay((const guint8 *)bytes, len + 1);
		g_free(bytes);
		ps->depth--;
		return result;
	}
	if (c == '\'' || c == '"') {
		gchar *str = dtk_vp_parse_quoted(ps);
		if (!str) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNTERMINATED_STRING_CONSTANT,
				     "Unterminated string");
			ps->depth--;
			return NULL;
		}
		const gchar *t = expected ? expected : "s";
		if (t[0] == 'o' && t[1] == '\0') {
			result = g_variant_new_object_path(str);
		} else if (t[0] == 'g' && t[1] == '\0') {
			result = g_variant_new_signature(str);
		} else if (t[0] == 's' && t[1] == '\0') {
			result = g_variant_new_string(str);
		} else if (expected == NULL) {
			result = g_variant_new_string(str);
		} else {
			result = NULL;
		}
		g_free(str);
		if (!result)
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_INVALID_CHARACTER,
				     "String type mismatch");
		ps->depth--;
		return result;
	}
	if (c == '[') {
		result = dtk_vp_parse_array(ps, expected);
		ps->depth--;
		return result;
	}
	if (c == '{') {
		result = dtk_vp_parse_dict_braces(ps, expected);
		ps->depth--;
		return result;
	}
	if (c == '(') {
		result = dtk_vp_parse_tuple(ps, expected, ps->depth);
		ps->depth--;
		return result;
	}
	if (g_ascii_isalpha(c)) {
		const gchar *start = ps->p;
		while (ps->p < ps->limit && (g_ascii_isalnum(*ps->p) || *ps->p == '_'))
			ps->p++;
		gsize len = (gsize)(ps->p - start);
		if (len == 4 && strncmp(start, "true", 4) == 0) {
			if (expected && !(expected[0] == 'b' && expected[1] == '\0')) {
				dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
					     "Boolean expected");
				ps->depth--;
				return NULL;
			}
			result = g_variant_new_boolean(TRUE);
			ps->depth--;
			return result;
		}
		if (len == 5 && strncmp(start, "false", 5) == 0) {
			if (expected && !(expected[0] == 'b' && expected[1] == '\0')) {
				dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
					     "Boolean expected");
				ps->depth--;
				return NULL;
			}
			result = g_variant_new_boolean(FALSE);
			ps->depth--;
			return result;
		}
		if (len == 7 && strncmp(start, "nothing", 7) == 0) {
			if (expected && expected[0] == 'm') {
				gchar *child_exp = g_strdup(expected + 1);
				result = g_variant_new_maybe((const GVariantType *)child_exp, NULL);
				g_free(child_exp);
				ps->depth--;
				return result;
			}
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
				     "nothing requires a maybe type");
			ps->depth--;
			return NULL;
		}
		const gchar *kwtype = dtk_parse_type_keyword(start, len);
		if (kwtype) {
			if (expected && !dtk_type_exact_string(kwtype, expected)) {
				dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
					     "Type keyword mismatch");
				ps->depth--;
				return NULL;
			}
			result = dtk_vp_parse_value(ps, kwtype);
			ps->depth--;
			return result;
		}
		ps->p = start;
		dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_UNKNOWN_KEYWORD,
			     "Unknown keyword");
		ps->depth--;
		return NULL;
	}
	if (g_ascii_isdigit(c) ||
	    ((c == '-' || c == '+' || c == '.') && ps->p + 1 < ps->limit &&
	     (g_ascii_isdigit(ps->p[1]) || ps->p[1] == '.'))) {
		if (expected && !(expected[0] && expected[1] == '\0' &&
				  strchr("bynqiuxthd", expected[0]))) {
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_TYPE_ERROR,
				     "Numeric type expected");
			ps->depth--;
			return NULL;
		}
		result = dtk_vp_parse_number(ps, expected);
		if (!result)
			dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_NUMBER_OUT_OF_RANGE,
				     "Invalid number");
		ps->depth--;
		return result;
	}
	dtk_vp_error(ps, G_VARIANT_PARSE_ERROR_VALUE_EXPECTED, "Expected value");
	ps->depth--;
	return NULL;
}

static GVariant *dtk_variant_parse_internal(const gchar *type_str, const gchar *text,
					    const gchar *limit, const gchar **endptr,
					    GError **error)
{
	if (!text) {
		if (error && !*error)
			g_set_error_literal(error, G_VARIANT_PARSE_ERROR,
					    G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
					    "Text must not be NULL");
		return NULL;
	}
	gchar *type_copy = NULL;
	if (type_str) {
		gsize tl = dtk_type_len_n(type_str, strlen(type_str));
		if (!tl || type_str[tl] != '\0') {
			if (error && !*error)
				g_set_error_literal(error, G_VARIANT_PARSE_ERROR,
						    G_VARIANT_PARSE_ERROR_INVALID_TYPE_STRING,
						    "Invalid expected type");
			return NULL;
		}
		if (!(tl == 1 && type_str[0] == '*'))
			type_copy = g_strdup(type_str);
	}
	const gchar *lim = limit ? limit : text + strlen(text);
	if (lim < text)
		lim = text;
	DTKVParser ps = { text, lim, error, 0 };
	dtk_vp_skip(&ps);
	GVariant *result = dtk_vp_parse_value(&ps, type_copy);
	g_free(type_copy);
	if (!result)
		return NULL;
	dtk_vp_skip(&ps);
	gboolean at_end = ps.p >= ps.limit || *ps.p == '\0';
	if (at_end) {
		if (endptr)
			*endptr = ps.p;
	} else if (endptr) {
		*endptr = ps.p;
	} else {
		dtk_vp_error(&ps, G_VARIANT_PARSE_ERROR_INPUT_NOT_AT_END, "Trailing data");
		g_variant_unref(result);
		return NULL;
	}
	return result;
}

GVariant *g_variant_parse(const GVariantType *type, const gchar *text, const gchar *limit,
			  const gchar **endptr, GError **error)
{
	gchar *ts = type ? g_variant_type_dup_string(type) : NULL;
	GVariant *v = dtk_variant_parse_internal(ts, text, limit, endptr, error);
	g_free(ts);
	if (v)
		g_variant_ref_sink(v);
	return v;
}

static GVariant *dtk_new_parsed_from_text(const gchar *format, va_list *app, gboolean *ok)
{
	*ok = TRUE;
	if (!format) {
		*ok = FALSE;
		return NULL;
	}
	GString *out = g_string_new(NULL);
	for (const gchar *p = format; *p; p++) {
		if (*p != '%') {
			g_string_append_c(out, *p);
			continue;
		}
		p++;
		if (*p == '\0') {
			*ok = FALSE;
			break;
		}
		if (*p == '%') {
			g_string_append_c(out, '%');
			continue;
		}
		/* Optional format modifiers common in examples are not expected. */
		switch (*p) {
		case 's': {
			const gchar *s = va_arg(*app, const gchar *);
			dtk_print_string(out, s ? s : "");
			break;
		}
		case 'o': {
			const gchar *s = va_arg(*app, const gchar *);
			g_string_append(out, "objectpath ");
			dtk_print_string(out, s ? s : "/");
			break;
		}
		case 'g': {
			const gchar *s = va_arg(*app, const gchar *);
			g_string_append(out, "signature ");
			dtk_print_string(out, s ? s : "");
			break;
		}
		case 'b': {
			gboolean b = va_arg(*app, gboolean);
			g_string_append(out, b ? "true" : "false");
			break;
		}
		case 'y': {
			guint v = va_arg(*app, guint);
			g_string_append_printf(out, "byte 0x%02x", v & 0xffu);
			break;
		}
		case 'n': {
			gint v = va_arg(*app, gint);
			g_string_append_printf(out, "int16 %d", (gint16)v);
			break;
		}
		case 'q': {
			guint v = va_arg(*app, guint);
			g_string_append_printf(out, "uint16 %u", (guint16)v);
			break;
		}
		case 'i': {
			gint v = va_arg(*app, gint);
			g_string_append_printf(out, "%d", v);
			break;
		}
		case 'u': {
			guint v = va_arg(*app, guint);
			g_string_append_printf(out, "uint32 %u", v);
			break;
		}
		case 'x': {
			gint64 v = va_arg(*app, gint64);
			g_string_append_printf(out, "int64 %lld", (long long)v);
			break;
		}
		case 't': {
			guint64 v = va_arg(*app, guint64);
			g_string_append_printf(out, "uint64 %llu", (unsigned long long)v);
			break;
		}
		case 'h': {
			gint v = va_arg(*app, gint);
			g_string_append_printf(out, "handle %d", v);
			break;
		}
		case 'd': {
			gdouble v = va_arg(*app, gdouble);
			gchar buf[64];
			g_snprintf(buf, sizeof(buf), "%.17g", v);
			g_string_append(out, buf);
			break;
		}
		case 'v': {
			GVariant *v = va_arg(*app, GVariant *);
			if (!v) {
				*ok = FALSE;
				break;
			}
			gchar *pr = g_variant_print(v, TRUE);
			g_string_append(out, pr);
			g_free(pr);
			break;
		}
		default:
			*ok = FALSE;
			break;
		}
		if (!*ok)
			break;
	}
	if (!*ok) {
		g_string_free(out, TRUE);
		return NULL;
	}
	GError *local = NULL;
	GVariant *v = dtk_variant_parse_internal(NULL, out->str, NULL, NULL, &local);
	g_string_free(out, TRUE);
	if (!v) {
		if (local)
			g_error_free(local);
		*ok = FALSE;
	}
	return v;
}

GVariant *g_variant_new_parsed_va(const gchar *format, va_list *app)
{
	gboolean ok = TRUE;
	GVariant *v = dtk_new_parsed_from_text(format, app, &ok);
	if (!v)
		g_warning("g_variant_new_parsed: invalid or unsupported format");
	return v;
}

GVariant *g_variant_new_parsed(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	GVariant *v = g_variant_new_parsed_va(format, &ap);
	va_end(ap);
	return v;
}

gchar *g_variant_parse_error_print_context(GError *error, const gchar *source_str)
{
	if (!error)
		return g_strdup("");
	if (!source_str)
		return g_strdup(error->message ? error->message : "");
	return g_strdup_printf("%s\n%s", error->message ? error->message : "", source_str);
}

/* ------------------------------------------------------------------ */
/* Format-string conversions                                           */
/* ------------------------------------------------------------------ */

typedef enum {
	DTK_CARET_NONE,
	DTK_CARET_AS_DUP,
	DTK_CARET_AS_BORROW,
	DTK_CARET_AO_DUP,
	DTK_CARET_AO_BORROW,
	DTK_CARET_AY_DUP,
	DTK_CARET_AY_BORROW,
	DTK_CARET_AAY_DUP,
	DTK_CARET_AAY_BORROW
} DTKCaretKind;

static DTKCaretKind dtk_parse_caret_token(const gchar *p, const gchar **after)
{
	if (!p)
		return DTK_CARET_NONE;
	static const struct { const gchar *tok; DTKCaretKind kind; } toks[] = {
		{ "a&ay", DTK_CARET_AAY_BORROW },
		{ "aay", DTK_CARET_AAY_DUP },
		{ "a&s", DTK_CARET_AS_BORROW },
		{ "a&o", DTK_CARET_AO_BORROW },
		{ "as", DTK_CARET_AS_DUP },
		{ "ao", DTK_CARET_AO_DUP },
		{ "&ay", DTK_CARET_AY_BORROW },
		{ "ay", DTK_CARET_AY_DUP },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(toks); i++) {
		gsize len = strlen(toks[i].tok);
		if (strncmp(p, toks[i].tok, len) == 0) {
			if (after)
				*after = p + len;
			return toks[i].kind;
		}
	}
	return DTK_CARET_NONE;
}

static gboolean dtk_format_is_pointer_style(gchar c)
{
	return c == 'a' || c == 's' || c == 'o' || c == 'g' || c == 'v' ||
	       c == '@' || c == '*' || c == '?' || c == 'r' || c == '&' ||
	       c == '^';
}

static gboolean dtk_format_type_from_conv(const gchar **fp, const gchar **type_out,
					  const gchar **after_out)
{
	const gchar *p = *fp;
	if (!p || !*p)
		return FALSE;
	if (*p == '&') {
		p++;
		if (*p != 's' && *p != 'o' && *p != 'g')
			return FALSE;
		if (type_out)
			*type_out = (*p == 's') ? "s" : (*p == 'o' ? "o" : "g");
		if (after_out)
			*after_out = p + 1;
		return TRUE;
	}
	if (*p == '^') {
		const gchar *after = NULL;
		DTKCaretKind kind = dtk_parse_caret_token(p + 1, &after);
		switch (kind) {
		case DTK_CARET_AS_DUP:
		case DTK_CARET_AS_BORROW: if (type_out) *type_out = "as"; break;
		case DTK_CARET_AO_DUP:
		case DTK_CARET_AO_BORROW: if (type_out) *type_out = "ao"; break;
		case DTK_CARET_AY_DUP:
		case DTK_CARET_AY_BORROW: if (type_out) *type_out = "ay"; break;
		case DTK_CARET_AAY_DUP:
		case DTK_CARET_AAY_BORROW: if (type_out) *type_out = "aay"; break;
		default: return FALSE;
		}
		if (after_out)
			*after_out = after;
		return TRUE;
	}
	if (*p == '@') {
		p++;
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p)
			return FALSE;
		gchar *t = g_strndup(p, (gsize)(end - p));
		if (type_out)
			*type_out = t;
		else
			g_free(t);
		if (after_out)
			*after_out = end;
		return TRUE;
	}
	if (*p == '*' || *p == '?' || *p == 'r') {
		if (type_out)
			*type_out = (*p == '*') ? "*" : (*p == '?' ? "?" : "r");
		if (after_out)
			*after_out = p + 1;
		return TRUE;
	}
	if (*p == 'a') {
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p)
			return FALSE;
		if (type_out) {
			gchar *t = g_strndup(p, (gsize)(end - p));
			*type_out = t;
		}
		if (after_out)
			*after_out = end;
		return TRUE;
	}
	if (*p == 's' || *p == 'o' || *p == 'g' || *p == 'v') {
		if (type_out)
			*type_out = (*p == 's') ? "s" : (*p == 'o') ? "o" :
				    (*p == 'g') ? "g" : "v";
		if (after_out)
			*after_out = p + 1;
		return TRUE;
	}
	return FALSE;
}

static GVariant *dtk_new_format(const gchar **fp, va_list *app)
{
	const gchar *p = *fp;
	if (!p || !*p) {
		g_warning("g_variant_new: empty format string");
		return NULL;
	}
	gchar c = *p;
	if (c == '@') {
		p++;
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p) {
			g_warning("g_variant_new: invalid @ format type");
			*fp = p;
			return NULL;
		}
		gchar *type = g_strndup(p, (gsize)(end - p));
		GVariant *value = va_arg(*app, GVariant *);
		p = end;
		*fp = p;
		if (!value) {
			g_free(type);
			g_warning("g_variant_new: @ requires non-NULL GVariant");
			return NULL;
		}
		if (!g_variant_is_of_type(value, (const GVariantType *)type)) {
			g_free(type);
			g_warning("g_variant_new: @ value type mismatch");
			return NULL;
		}
		g_free(type);
		return g_variant_ref_sink(value);
	}
	if (c == '*' || c == '?' || c == 'r') {
		GVariant *value = va_arg(*app, GVariant *);
		p++;
		*fp = p;
		if (!value) {
			g_warning("g_variant_new: format requires non-NULL GVariant");
			return NULL;
		}
		if (c == '?' && !g_variant_type_is_basic(g_variant_get_type(value))) {
			g_warning("g_variant_new: basic type expected");
			return NULL;
		}
		if (c == 'r' && !g_variant_type_is_tuple(g_variant_get_type(value))) {
			g_warning("g_variant_new: tuple type expected");
			return NULL;
		}
		return g_variant_ref_sink(value);
	}
	if (c == 'm') {
		p++;
		if (!*p) {
			g_warning("g_variant_new: incomplete maybe format");
			*fp = p;
			return NULL;
		}
		if (dtk_format_is_pointer_style(*p)) {
			/* Collect child type for NULL/Nothing case when derivable. */
			const gchar *child_type = NULL;
			gchar *owned_type = NULL;
			const gchar *after = p;
			if (*p == '@') {
				const gchar *end = NULL;
				if (!dtk_type_scan_one(p + 1, NULL, &end, FALSE, 0) || end == p + 1) {
					g_warning("g_variant_new: invalid maybe @ type");
					*fp = p;
					return NULL;
				}
				owned_type = g_strndup(p + 1, (gsize)(end - (p + 1)));
				child_type = owned_type;
				after = end;
			} else if (dtk_format_type_from_conv(&p, &child_type, &after)) {
				if (child_type && (child_type[0] == '?' || child_type[0] == '*' ||
						   child_type[0] == 'r')) {
					child_type = NULL;
				} else if (child_type && child_type != owned_type) {
					owned_type = g_strdup(child_type);
					child_type = owned_type;
				}
			}
			const gchar *fmt_start = p;
			gchar nxt = *p;
			gpointer ptr = NULL;
			if (nxt == 's' || nxt == 'o' || nxt == 'g' || nxt == 'v') {
				ptr = (gpointer)va_arg(*app, gpointer);
				/* read as gpointer is inappropriate for pointer-to? these are direct string/variant pointers */
			} else if (nxt == '@') {
				ptr = (gpointer)va_arg(*app, GVariant *);
			} else if (nxt == '*' || nxt == '?' || nxt == 'r') {
				ptr = (gpointer)va_arg(*app, GVariant *);
			} else if (nxt == 'a') {
				ptr = (gpointer)va_arg(*app, GVariantBuilder *);
			} else if (nxt == '&') {
				gchar nc = p[1];
				if (nc == 's' || nc == 'o' || nc == 'g')
					ptr = (gpointer)va_arg(*app, const gchar *);
				else
					ptr = (gpointer)va_arg(*app, gpointer);
			} else if (nxt == '^') {
				const gchar *q = p + 1;
				gboolean amp = FALSE;
				if (*q == '&') { amp = TRUE; q++; }
				if (*q == 'a' && q[1] == 'a' && q[2] == 'y')
					ptr = (gpointer)va_arg(*app, const gchar *const *);
				else if (*q == 'a' && q[1] == '&' && q[2] == 'a' && q[3] == 'y')
					ptr = (gpointer)va_arg(*app, const gchar *const *);
				else if (*q == 'a' && q[1] == 's' && !amp)
					ptr = (gpointer)va_arg(*app, const gchar *const *);
				else if (*q == 'a' && q[1] == 's')
					ptr = (gpointer)va_arg(*app, const gchar *const *);
				else if (*q == 'a' && q[1] == 'o')
					ptr = (gpointer)va_arg(*app, const gchar *const *);
				else if (*q == 'a' && q[1] == 'y')
					ptr = (gpointer)va_arg(*app, const gchar *);
				else if (*q == '&' && q[1] == 'a' && q[2] == 'y')
					ptr = (gpointer)va_arg(*app, const gchar *);
				else
					ptr = (gpointer)va_arg(*app, gpointer);
			}
			if (!ptr) {
				*fp = after ? after : p;
				GVariant *v = NULL;
				if (child_type)
					v = g_variant_new_maybe((const GVariantType *)child_type, NULL);
				g_free(owned_type);
				if (!v)
					g_warning("g_variant_new: cannot create Nothing without child type");
				return v;
			}
			/* Child present: construct child from arguments. */
			GVariant *child = NULL;
			if (nxt == '@' || nxt == '*' || nxt == '?' || nxt == 'r') {
				GVariant *val = (GVariant *)ptr;
				if (nxt == '@') {
					if (!g_variant_is_of_type(val, (const GVariantType *)child_type)) {
						g_warning("g_variant_new: maybe @ type mismatch");
						g_free(owned_type);
						*fp = after ? after : p;
						return NULL;
					}
				}
				child = g_variant_ref_sink(val);
				*fp = after ? after : p;
				/* child is owned non-floating; new_maybe below adds a ref,
				 * so release our temporary reference afterwards. */
				GVariant *maybe = g_variant_new_maybe(NULL, child);
				g_variant_unref(child);
				g_free(owned_type);
				return maybe;
			} else if (nxt == 's' || nxt == 'o' || nxt == 'g') {
				const gchar *str = (const gchar *)ptr;
				if (nxt == 's') child = g_variant_new_string(str);
				else if (nxt == 'o') child = g_variant_new_object_path(str);
				else child = g_variant_new_signature(str);
				*fp = p + 1;
			} else if (nxt == '&') {
				const gchar *str = (const gchar *)ptr;
				gchar t = p[1];
				if (t == 's') child = g_variant_new_string(str);
				else if (t == 'o') child = g_variant_new_object_path(str);
				else child = g_variant_new_signature(str);
				*fp = p + 2;
			} else if (nxt == 'v') {
				GVariant *inner = (GVariant *)ptr;
				child = g_variant_new_variant(inner);
				*fp = p + 1;
			} else if (nxt == 'a') {
				GVariantBuilder *builder = (GVariantBuilder *)ptr;
				child = g_variant_builder_end(builder);
				*fp = after ? after : fmt_start;
			} else { /* ^ convenience */
				const gchar *q = p;
				/* Reconstruct by using a small helper: pointer was already consumed */
				if (q[1] == 'a' && q[2] == 'a' && q[3] == 'y') {
					child = g_variant_new_bytestring_array((const gchar *const *)ptr,
									       -1);
					*fp = q + 4;
				} else if (q[1] == 'a' && q[2] == '&' && q[3] == 'a' && q[4] == 'y') {
					child = g_variant_new_bytestring_array((const gchar *const *)ptr,
									       -1);
					*fp = q + 5;
				} else if (q[1] == 'a' && q[2] == 's') {
					child = g_variant_new_strv((const gchar *const *)ptr, -1);
					*fp = q + 3;
				} else if (q[1] == 'a' && q[2] == '&' && q[3] == 's') {
					child = g_variant_new_strv((const gchar *const *)ptr, -1);
					*fp = q + 4;
				} else if (q[1] == 'a' && q[2] == 'o') {
					child = g_variant_new_objv((const gchar *const *)ptr, -1);
					*fp = q + 3;
				} else if (q[1] == 'a' && q[2] == '&' && q[3] == 'o') {
					child = g_variant_new_objv((const gchar *const *)ptr, -1);
					*fp = q + 4;
				} else if (q[1] == '&' && q[2] == 'a' && q[3] == 'y') {
					child = g_variant_new_bytestring((const gchar *)ptr);
					*fp = q + 4;
				} else if (q[1] == 'a' && q[2] == 'y') {
					child = g_variant_new_bytestring((const gchar *)ptr);
					*fp = q + 3;
				} else {
					*fp = q + 1;
				}
			}
			g_free(owned_type);
			if (!child) {
				g_warning("g_variant_new: invalid maybe format");
				return NULL;
			}
			GVariant *v = g_variant_new_maybe(NULL, child);
			return v;
		}
		/* Non-pointer maybe format: collect gboolean just first, then child args. */
		gboolean just = va_arg(*app, gboolean) ? TRUE : FALSE;
		GVariant *child = dtk_new_format(&p, app);
		*fp = p;
		if (!child) {
			g_warning("g_variant_new: invalid maybe child value");
			return NULL;
		}
		gchar *ctype = g_strdup(child->type);
		if (!just) {
			g_variant_unref(g_variant_ref_sink(child));
			GVariant *v = g_variant_new_maybe((const GVariantType *)ctype, NULL);
			g_free(ctype);
			return v;
		}
		GVariant *v = g_variant_new_maybe((const GVariantType *)ctype, child);
		g_free(ctype);
		return v;
	}
	if (c == '&') {
		p++;
		if (*p != 's' && *p != 'o' && *p != 'g') {
			g_warning("g_variant_new: invalid '&' format");
			*fp = p;
			return NULL;
		}
		const gchar *str = va_arg(*app, const gchar *);
		gchar t = *p++;
		*fp = p;
		if (t == 's') return g_variant_new_string(str);
		if (t == 'o') return g_variant_new_object_path(str);
		return g_variant_new_signature(str);
	}
	if (c == '^') {
		const gchar *after = NULL;
		DTKCaretKind kind = dtk_parse_caret_token(p + 1, &after);
		GVariant *v = NULL;
		switch (kind) {
		case DTK_CARET_AS_DUP:
		case DTK_CARET_AS_BORROW: {
			const gchar *const *strv = va_arg(*app, const gchar *const *);
			v = g_variant_new_strv(strv, -1);
			break;
		}
		case DTK_CARET_AO_DUP:
		case DTK_CARET_AO_BORROW: {
			const gchar *const *strv = va_arg(*app, const gchar *const *);
			v = g_variant_new_objv(strv, -1);
			break;
		}
		case DTK_CARET_AY_DUP:
		case DTK_CARET_AY_BORROW: {
			const gchar *str = va_arg(*app, const gchar *);
			v = g_variant_new_bytestring(str);
			break;
		}
		case DTK_CARET_AAY_DUP:
		case DTK_CARET_AAY_BORROW: {
			const gchar *const *strv = va_arg(*app, const gchar *const *);
			v = g_variant_new_bytestring_array(strv, -1);
			break;
		}
		default:
			g_warning("g_variant_new: unsupported '^' format");
			*fp = p + 1;
			return NULL;
		}
		*fp = after;
		return v;
	}
	if (c == 'a') {
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, FALSE, 0) || end == p) {
			g_warning("g_variant_new: invalid array format");
			*fp = p + 1;
			return NULL;
		}
		gchar *type = g_strndup(p, (gsize)(end - p));
		GVariantBuilder *builder = va_arg(*app, GVariantBuilder *);
		*fp = end;
		if (!builder) {
			/* Definite type -> empty array. */
			gsize tl = strlen(type);
			if (tl < 2) {
				g_free(type);
				return NULL;
			}
			gchar *elem = g_strndup(type + 1, tl - 1);
			GVariant *v = g_variant_new_array((const GVariantType *)elem, NULL, 0);
			g_free(elem);
			g_free(type);
			return v;
		}
		GVariant *v = g_variant_builder_end(builder);
		g_free(type);
		return v;
	}
	if (c == 'v') {
		GVariant *inner = va_arg(*app, GVariant *);
		*fp = p + 1;
		if (!inner) {
			g_warning("g_variant_new: v requires non-NULL GVariant");
			return NULL;
		}
		return g_variant_new_variant(inner);
	}
	if (c == '(') {
		p++;
		GPtrArray *children = g_ptr_array_new_with_free_func((GDestroyNotify)g_variant_unref);
		while (*p && *p != ')') {
			GVariant *child = dtk_new_format(&p, app);
			if (!child) {
				g_ptr_array_unref(children);
				*fp = p;
				return NULL;
			}
			g_ptr_array_add(children, g_variant_ref_sink(child));
		}
		if (*p != ')') {
			g_ptr_array_unref(children);
			g_warning("g_variant_new: unterminated tuple format");
			*fp = p;
			return NULL;
		}
		p++;
		*fp = p;
		GVariant *v = g_variant_new_tuple((GVariant *const *)children->pdata,
						  children->len);
		/* new_tuple takes refs (ref_sink), so drop our refs */
		g_ptr_array_unref(children);
		return v;
	}
	if (c == '{') {
		p++;
		GVariant *key = dtk_new_format(&p, app);
		if (!key) {
			*fp = p;
			return NULL;
		}
		GVariant *val = dtk_new_format(&p, app);
		if (!val) {
			g_variant_unref(g_variant_ref_sink(key));
			*fp = p;
			return NULL;
		}
		if (*p != '}') {
			g_variant_unref(g_variant_ref_sink(key));
			g_variant_unref(g_variant_ref_sink(val));
			g_warning("g_variant_new: unterminated dict entry format");
			*fp = p;
			return NULL;
		}
		p++;
		*fp = p;
		GVariant *k = g_variant_ref_sink(key);
		GVariant *v = g_variant_ref_sink(val);
		GVariant *entry = g_variant_new_dict_entry(k, v);
		g_variant_unref(k);
		g_variant_unref(v);
		return entry;
	}
	switch (c) {
	case 'b': {
		gboolean v = va_arg(*app, gboolean);
		*fp = p + 1;
		return g_variant_new_boolean(v);
	}
	case 'y': {
		guint v = va_arg(*app, guint);
		*fp = p + 1;
		return g_variant_new_byte((guint8)v);
	}
	case 'n': {
		gint v = va_arg(*app, gint);
		*fp = p + 1;
		return g_variant_new_int16((gint16)v);
	}
	case 'q': {
		guint v = va_arg(*app, guint);
		*fp = p + 1;
		return g_variant_new_uint16((guint16)v);
	}
	case 'i': {
		gint32 v = va_arg(*app, gint32);
		*fp = p + 1;
		return g_variant_new_int32(v);
	}
	case 'u': {
		guint32 v = va_arg(*app, guint32);
		*fp = p + 1;
		return g_variant_new_uint32(v);
	}
	case 'x': {
		gint64 v = va_arg(*app, gint64);
		*fp = p + 1;
		return g_variant_new_int64(v);
	}
	case 't': {
		guint64 v = va_arg(*app, guint64);
		*fp = p + 1;
		return g_variant_new_uint64(v);
	}
	case 'h': {
		gint32 v = va_arg(*app, gint32);
		*fp = p + 1;
		return g_variant_new_handle(v);
	}
	case 'd': {
		gdouble v = va_arg(*app, gdouble);
		*fp = p + 1;
		return g_variant_new_double(v);
	}
	case 's': case 'o': case 'g': {
		const gchar *s = va_arg(*app, const gchar *);
		*fp = p + 1;
		if (c == 's') return g_variant_new_string(s);
		if (c == 'o') return g_variant_new_object_path(s);
		return g_variant_new_signature(s);
	}
	default:
		g_warning("g_variant_new: unsupported format character '%c'", c);
		*fp = p + 1;
		return NULL;
	}
}

GVariant *g_variant_new_va(const gchar *format_string, const gchar **endptr, va_list *app)
{
	if (!format_string || !app)
		return NULL;
	const gchar *p = format_string;
	GVariant *v = dtk_new_format(&p, app);
	if (endptr)
		*endptr = p;
	return v;
}

GVariant *g_variant_new(const gchar *format_string, ...)
{
	va_list ap;
	va_start(ap, format_string);
	GVariant *v = g_variant_new_va(format_string, NULL, &ap);
	va_end(ap);
	return v;
}

/* ------------------------------------------------------------------ */
/* Format-string deconstruction                                        */
/* ------------------------------------------------------------------ */

static void dtk_zero_format(const gchar **fp, va_list *app);

static void dtk_zero_pointer_slot(va_list *app, gboolean const_ptr, gboolean string_dup)
{
	if (string_dup) {
		if (const_ptr) {
			const gchar **out = va_arg(*app, const gchar **);
			if (out)
				*out = NULL;
		} else {
			gchar **out = va_arg(*app, gchar **);
			if (out)
				*out = NULL;
		}
	} else {
		gpointer *slot = va_arg(*app, gpointer *);
		if (slot)
			*slot = NULL;
	}
}

static void dtk_skip_format_one(const gchar **fp);

static void dtk_zero_format(const gchar **fp, va_list *app)
{
	const gchar *p = *fp;
	if (!p || !*p) {
		*fp = p;
		return;
	}
	if (*p == 'm') {
		p++;
		if (!*p) {
			*fp = p;
			return;
		}
		if (dtk_format_is_pointer_style(*p)) {
			/* pointer-style maybe has one output pointer */
			const gchar *q = p;
			dtk_skip_format_one(&q);
			if (*p == '&') {
				dtk_zero_pointer_slot(app, TRUE, TRUE);
			} else if (*p == 's' || *p == 'o' || *p == 'g') {
				dtk_zero_pointer_slot(app, FALSE, FALSE);
			} else {
				dtk_zero_pointer_slot(app, FALSE, FALSE);
			}
			*fp = q;
			return;
		}
		gboolean *just = va_arg(*app, gboolean *);
		if (just)
			*just = FALSE;
		dtk_zero_format(&p, app);
		*fp = p;
		return;
	}
	gchar c = *p;
	if (c == '@' || c == '*' || c == '?' || c == 'r') {
		const gchar *q = p;
		dtk_skip_format_one(&q);
		GVariant **out = va_arg(*app, GVariant **);
		if (out)
			*out = NULL;
		*fp = q;
		return;
	}
	if (c == '&') {
		dtk_zero_pointer_slot(app, TRUE, TRUE);
		p += 2;
		*fp = p;
		return;
	}
	if (c == '^') {
		const gchar *after = NULL;
		if (dtk_parse_caret_token(p + 1, &after) == DTK_CARET_NONE) {
			*fp = p + 1;
			return;
		}
		gpointer *slot = va_arg(*app, gpointer *);
		if (slot)
			*slot = NULL;
		*fp = after;
		return;
	}
	if (c == 'a') {
		const gchar *q = p;
		dtk_skip_format_one(&q);
		GVariantIter **out = va_arg(*app, GVariantIter **);
		if (out)
			*out = NULL;
		*fp = q;
		return;
	}
	if (c == 'v') {
		GVariant **out = va_arg(*app, GVariant **);
		if (out)
			*out = NULL;
		*fp = p + 1;
		return;
	}
	if (c == 's' || c == 'o' || c == 'g') {
		gchar **out = va_arg(*app, gchar **);
		if (out)
			*out = NULL;
		*fp = p + 1;
		return;
	}
	if (c == '(') {
		p++;
		while (*p && *p != ')') {
			dtk_zero_format(&p, app);
		}
		if (*p == ')')
			p++;
		*fp = p;
		return;
	}
	if (c == '{') {
		p++;
		dtk_zero_format(&p, app);
		dtk_zero_format(&p, app);
		if (*p == '}')
			p++;
		*fp = p;
		return;
	}
	switch (c) {
	case 'b': { gboolean *o = va_arg(*app, gboolean *); if (o) *o = FALSE; break; }
	case 'y': { guint8 *o = va_arg(*app, guint8 *); if (o) *o = 0; break; }
	case 'n': { gint16 *o = va_arg(*app, gint16 *); if (o) *o = 0; break; }
	case 'q': { guint16 *o = va_arg(*app, guint16 *); if (o) *o = 0; break; }
	case 'i': { gint32 *o = va_arg(*app, gint32 *); if (o) *o = 0; break; }
	case 'u': { guint32 *o = va_arg(*app, guint32 *); if (o) *o = 0; break; }
	case 'x': { gint64 *o = va_arg(*app, gint64 *); if (o) *o = 0; break; }
	case 't': { guint64 *o = va_arg(*app, guint64 *); if (o) *o = 0; break; }
	case 'h': { gint32 *o = va_arg(*app, gint32 *); if (o) *o = 0; break; }
	case 'd': { gdouble *o = va_arg(*app, gdouble *); if (o) *o = 0.0; break; }
	default: break;
	}
	*fp = p + 1;
}

static void dtk_skip_format_one(const gchar **fp)
{
	const gchar *p = *fp;
	if (!p || !*p) {
		*fp = p;
		return;
	}
	if (*p == 'm') {
		p++;
		dtk_skip_format_one(&p);
		*fp = p;
		return;
	}
	if (*p == '@') {
		p++;
		const gchar *end = NULL;
		if (dtk_type_scan_one(p, NULL, &end, TRUE, 0))
			p = end;
		else
			p++;
		*fp = p;
		return;
	}
	if (*p == '*' || *p == '?' || *p == 'r' || *p == 's' || *p == 'o' ||
	    *p == 'g' || *p == 'v' || (*p >= 'b' && *p <= 'd') || *p == 'i' ||
	    *p == 'u' || *p == 'x' || *p == 't' || *p == 'h') {
		*fp = p + 1;
		return;
	}
	if (*p == '&') {
		*fp = p + 2;
		return;
	}
	if (*p == '^') {
		const gchar *after = NULL;
		if (dtk_parse_caret_token(p + 1, &after) == DTK_CARET_NONE) {
			*fp = p + 1;
			return;
		}
		*fp = after;
		return;
	}
	if (*p == 'a') {
		const gchar *end = NULL;
		if (dtk_type_scan_one(p, NULL, &end, TRUE, 0))
			p = end;
		else
			p++;
		*fp = p;
		return;
	}
	if (*p == '(') {
		p++;
		while (*p && *p != ')')
			dtk_skip_format_one(&p);
		if (*p == ')')
			p++;
		*fp = p;
		return;
	}
	if (*p == '{') {
		p++;
		dtk_skip_format_one(&p);
		dtk_skip_format_one(&p);
		if (*p == '}')
			p++;
		*fp = p;
		return;
	}
	*fp = p + 1;
}

static gboolean dtk_get_string_output(GVariant *value, const gchar **out_str, gsize *len)
{
	if (!value || !value->type || strlen(value->type) != 1 ||
	    !strchr("sog", value->type[0]))
		return FALSE;
	if (out_str)
		*out_str = value->u.s ? value->u.s : "";
	if (len)
		*len = value->u.s ? strlen(value->u.s) : 0;
	return TRUE;
}

static void dtk_get_format(GVariant *value, const gchar **fp, va_list *app, gboolean loop)
{
	const gchar *p = *fp;
	if (!p || !*p) {
		*fp = p;
		return;
	}
	if (!value || !value->type) {
		g_warning("g_variant_get: value is NULL");
		*fp = p;
		return;
	}
	if (*p == 'm') {
		p++;
		if (value->type[0] != 'm') {
			g_warning("g_variant_get: expected maybe value for format 'm'");
			const gchar *q = p;
			dtk_zero_format(&q, app);
			*fp = q;
			return;
		}
		if (!*p) {
			*fp = p;
			return;
		}
		if (dtk_format_is_pointer_style(*p)) {
			if (!value->u.child) {
				const gchar *q = p;
				dtk_zero_format(&q, app);
				*fp = q;
				return;
			}
			dtk_get_format(value->u.child, &p, app, loop);
			*fp = p;
			return;
		}
		gboolean *just = va_arg(*app, gboolean *);
		if (just)
			*just = value->u.child != NULL;
		if (!value->u.child) {
			dtk_zero_format(&p, app);
			*fp = p;
			return;
		}
		dtk_get_format(value->u.child, &p, app, loop);
		*fp = p;
		return;
	}
	gchar c = *p;
	if (c == '@') {
		p++;
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p) {
			g_warning("g_variant_get: invalid @ format type");
			*fp = p;
			return;
		}
		gchar *type = g_strndup(p, (gsize)(end - p));
		GVariant **out = va_arg(*app, GVariant **);
		if (out) {
			if (g_variant_is_of_type(value, (const GVariantType *)type))
				*out = g_variant_ref(value);
			else {
				g_warning("g_variant_get: @ format type mismatch");
				*out = NULL;
			}
		}
		g_free(type);
		*fp = end;
		return;
	}
	if (c == '*' || c == '?' || c == 'r') {
		GVariant **out = va_arg(*app, GVariant **);
		if (out) {
			gboolean ok = TRUE;
			if (c == '?' && !g_variant_type_is_basic(g_variant_get_type(value)))
				ok = FALSE;
			if (c == 'r' && !g_variant_type_is_tuple(g_variant_get_type(value)))
				ok = FALSE;
			*out = ok ? g_variant_ref(value) : NULL;
			if (!ok)
				g_warning("g_variant_get: format type mismatch");
		}
		*fp = p + 1;
		return;
	}
	if (c == '&') {
		gchar t = p[1];
		const gchar *str = NULL;
		if (t == 's' || t == 'o' || t == 'g') {
			if (dtk_get_string_output(value, &str, NULL)) {
				const gchar **out = va_arg(*app, const gchar **);
				if (out)
					*out = str;
			} else {
				const gchar **out = va_arg(*app, const gchar **);
				if (out)
					*out = NULL;
				g_warning("g_variant_get: &%c type mismatch", t);
			}
			*fp = p + 2;
			return;
		}
		*fp = p + 1;
		return;
	}
	if (c == '^') {
		const gchar *after = NULL;
		DTKCaretKind kind = dtk_parse_caret_token(p + 1, &after);
		switch (kind) {
		case DTK_CARET_AS_DUP: {
			gchar ***out = va_arg(*app, gchar ***);
			if (out)
				*out = strcmp(value->type, "as") == 0 ?
				       g_variant_dup_strv(value, NULL) : NULL;
			break;
		}
		case DTK_CARET_AS_BORROW: {
			const gchar ***out = va_arg(*app, const gchar ***);
			if (out)
				*out = strcmp(value->type, "as") == 0 ?
				       g_variant_get_strv(value, NULL) : NULL;
			break;
		}
		case DTK_CARET_AO_DUP: {
			gchar ***out = va_arg(*app, gchar ***);
			if (out)
				*out = strcmp(value->type, "ao") == 0 ?
				       g_variant_dup_objv(value, NULL) : NULL;
			break;
		}
		case DTK_CARET_AO_BORROW: {
			const gchar ***out = va_arg(*app, const gchar ***);
			if (out)
				*out = strcmp(value->type, "ao") == 0 ?
				       g_variant_get_objv(value, NULL) : NULL;
			break;
		}
		case DTK_CARET_AY_DUP: {
			gchar **out = va_arg(*app, gchar **);
			if (out)
				*out = dtk_variant_type_is_ay(value->type) ?
				       g_variant_dup_bytestring(value, NULL) : NULL;
			break;
		}
		case DTK_CARET_AY_BORROW: {
			const gchar **out = va_arg(*app, const gchar **);
			if (out)
				*out = dtk_variant_type_is_ay(value->type) ?
				       g_variant_get_bytestring(value) : NULL;
			break;
		}
		case DTK_CARET_AAY_DUP: {
			gchar ***out = va_arg(*app, gchar ***);
			if (out)
				*out = strcmp(value->type, "aay") == 0 ?
				       g_variant_dup_bytestring_array(value, NULL) : NULL;
			break;
		}
		case DTK_CARET_AAY_BORROW: {
			const gchar ***out = va_arg(*app, const gchar ***);
			if (out)
				*out = strcmp(value->type, "aay") == 0 ?
				       g_variant_get_bytestring_array(value, NULL) : NULL;
			break;
		}
		default:
			g_warning("g_variant_get: unsupported '^' format");
			break;
		}
		*fp = after ? after : p + 1;
		return;
	}
	if (c == 'a') {
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p) {
			g_warning("g_variant_get: invalid array format");
			*fp = p + 1;
			return;
		}
		gchar *type = g_strndup(p, (gsize)(end - p));
		GVariantIter **out = va_arg(*app, GVariantIter **);
		if (out) {
			if (g_variant_is_of_type(value, (const GVariantType *)type))
				*out = g_variant_iter_new(value);
			else {
				g_warning("g_variant_get: array format type mismatch");
				*out = NULL;
			}
		}
		g_free(type);
		*fp = end;
		return;
	}
	if (c == 'v') {
		GVariant **out = va_arg(*app, GVariant **);
		if (out) {
			if (value->type[0] == 'v')
				*out = g_variant_get_variant(value);
			else {
				g_warning("g_variant_get: v format requires variant value");
				*out = NULL;
			}
		}
		*fp = p + 1;
		return;
	}
	if (c == 's' || c == 'o' || c == 'g') {
		gchar **out = va_arg(*app, gchar **);
		const gchar *str = NULL;
		if (out) {
			if (dtk_get_string_output(value, &str, NULL)) {
				if (loop)
					*out = (gchar *)str;
				else
					*out = g_strdup(str);
			} else {
				*out = NULL;
				g_warning("g_variant_get: string format type mismatch");
			}
		}
		*fp = p + 1;
		return;
	}
	if (c == '(') {
		p++;
		if (value->type[0] != '(') {
			g_warning("g_variant_get: tuple format on non-tuple");
			const gchar *q = p;
			while (*q && *q != ')')
				dtk_skip_format_one(&q);
			if (*q == ')')
				q++;
			*fp = q;
			return;
		}
		gsize idx = 0;
		while (*p && *p != ')') {
			if (idx < value->u.arr.n) {
				GVariant *child = value->u.arr.items[idx];
				dtk_get_format(child, &p, app, loop);
			} else {
				dtk_zero_format(&p, app);
			}
			idx++;
		}
		while (idx < value->u.arr.n)
			idx++;
		if (*p == ')')
			p++;
		*fp = p;
		return;
	}
	if (c == '{') {
		p++;
		if (value->type[0] != '{') {
			g_warning("g_variant_get: dict entry format on non-entry");
			const gchar *q = p;
			dtk_skip_format_one(&q);
			dtk_skip_format_one(&q);
			if (*q == '}')
				q++;
			*fp = q;
			return;
		}
		if (value->u.arr.n >= 2) {
			dtk_get_format(value->u.arr.items[0], &p, app, loop);
			dtk_get_format(value->u.arr.items[1], &p, app, loop);
		} else {
			dtk_zero_format(&p, app);
			dtk_zero_format(&p, app);
		}
		if (*p == '}')
			p++;
		*fp = p;
		return;
	}
	switch (c) {
	case 'b': {
		gboolean *out = va_arg(*app, gboolean *);
		if (out) *out = (value->type[0] == 'b') ? value->u.b : FALSE;
		break;
	}
	case 'y': {
		guint8 *out = va_arg(*app, guint8 *);
		if (out) *out = (value->type[0] == 'y') ? value->u.y : 0;
		break;
	}
	case 'n': {
		gint16 *out = va_arg(*app, gint16 *);
		if (out) *out = (value->type[0] == 'n') ? value->u.n : 0;
		break;
	}
	case 'q': {
		guint16 *out = va_arg(*app, guint16 *);
		if (out) *out = (value->type[0] == 'q') ? value->u.q : 0;
		break;
	}
	case 'i': {
		gint32 *out = va_arg(*app, gint32 *);
		if (out) *out = (value->type[0] == 'i') ? value->u.i : 0;
		break;
	}
	case 'u': {
		guint32 *out = va_arg(*app, guint32 *);
		if (out) *out = (value->type[0] == 'u') ? value->u.u : 0;
		break;
	}
	case 'x': {
		gint64 *out = va_arg(*app, gint64 *);
		if (out) *out = (value->type[0] == 'x') ? value->u.x : 0;
		break;
	}
	case 't': {
		guint64 *out = va_arg(*app, guint64 *);
		if (out) *out = (value->type[0] == 't') ? value->u.t : 0;
		break;
	}
	case 'h': {
		gint32 *out = va_arg(*app, gint32 *);
		if (out) *out = (value->type[0] == 'h') ? value->u.i : 0;
		break;
	}
	case 'd': {
		gdouble *out = va_arg(*app, gdouble *);
		if (out) *out = (value->type[0] == 'd') ? value->u.d : 0.0;
		break;
	}
	default:
		g_warning("g_variant_get: unsupported format character '%c'", c);
		break;
	}
	*fp = p + 1;
}

void g_variant_get_va(GVariant *value, const gchar *format_string, const gchar **endptr,
		      va_list *app)
{
	if (!format_string || !app)
		return;
	const gchar *p = format_string;
	dtk_get_format(value, &p, app, FALSE);
	if (endptr)
		*endptr = p;
}

void g_variant_get(GVariant *value, const gchar *format_string, ...)
{
	va_list ap;
	va_start(ap, format_string);
	g_variant_get_va(value, format_string, NULL, &ap);
	va_end(ap);
}

void g_variant_get_child(GVariant *value, gsize index_, const gchar *format_string, ...)
{
	if (!value || !format_string)
		return;
	GVariant *child = g_variant_get_child_value(value, index_);
	if (!child) {
		g_warning("g_variant_get_child: invalid child index");
		return;
	}
	va_list ap;
	va_start(ap, format_string);
	const gchar *p = format_string;
	dtk_get_format(child, &p, &ap, FALSE);
	va_end(ap);
	g_variant_unref(child);
}

static gboolean dtk_check_format_value(GVariant *value, const gchar **fp, gboolean copy_only);

static gboolean dtk_check_format_one_value(GVariant *value, const gchar **fp, gboolean copy_only)
{
	const gchar *p = *fp;
	if (!p || !*p || !value || !value->type)
		return FALSE;
	if (*p == 'm') {
		p++;
		if (value->type[0] != 'm')
			return FALSE;
		if (!*p) {
			*fp = p;
			return FALSE;
		}
		if (!value->u.child) {
			if (dtk_format_is_pointer_style(*p)) {
				const gchar *q = p;
				dtk_skip_format_one(&q);
				*fp = q;
				return TRUE;
			}
			/* For non-pointer style, still validate format shape. */
			const gchar *q = p;
			dtk_skip_format_one(&q);
			*fp = q;
			return TRUE;
		}
		return dtk_check_format_value(value->u.child, fp, copy_only);
	}
	gchar c = *p;
	if (c == '@') {
		p++;
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p)
			return FALSE;
		gchar *type = g_strndup(p, (gsize)(end - p));
		gboolean ok = g_variant_is_of_type(value, (const GVariantType *)type);
		g_free(type);
		*fp = end;
		return ok;
	}
	if (c == '*' || c == '?' || c == 'r') {
		*fp = p + 1;
		if (c == '?' && !g_variant_type_is_basic(g_variant_get_type(value)))
			return FALSE;
		if (c == 'r' && !g_variant_type_is_tuple(g_variant_get_type(value)))
			return FALSE;
		return TRUE;
	}
	if (c == '&') {
		if (copy_only)
			return FALSE;
		gchar t = p[1];
		if (t != 's' && t != 'o' && t != 'g')
			return FALSE;
		if (strlen(value->type) != 1 || value->type[0] != t)
			return FALSE;
		*fp = p + 2;
		return TRUE;
	}
	if (c == '^') {
		const gchar *after = NULL;
		DTKCaretKind kind = dtk_parse_caret_token(p + 1, &after);
		gboolean borrow = kind == DTK_CARET_AS_BORROW ||
				  kind == DTK_CARET_AO_BORROW ||
				  kind == DTK_CARET_AY_BORROW ||
				  kind == DTK_CARET_AAY_BORROW;
		if (kind == DTK_CARET_NONE)
			return FALSE;
		if (borrow && copy_only)
			return FALSE;
		*fp = after;
		switch (kind) {
		case DTK_CARET_AS_DUP:
		case DTK_CARET_AS_BORROW:
			return strcmp(value->type, "as") == 0;
		case DTK_CARET_AO_DUP:
		case DTK_CARET_AO_BORROW:
			return strcmp(value->type, "ao") == 0;
		case DTK_CARET_AY_DUP:
		case DTK_CARET_AY_BORROW:
			return strcmp(value->type, "ay") == 0;
		case DTK_CARET_AAY_DUP:
		case DTK_CARET_AAY_BORROW:
			return strcmp(value->type, "aay") == 0;
		default:
			return FALSE;
		}
	}
	if (c == 'a') {
		const gchar *end = NULL;
		if (!dtk_type_scan_one(p, NULL, &end, TRUE, 0) || end == p)
			return FALSE;
		gchar *type = g_strndup(p, (gsize)(end - p));
		gboolean ok = g_variant_is_of_type(value, (const GVariantType *)type);
		g_free(type);
		*fp = end;
		return ok;
	}
	if (c == 's' || c == 'o' || c == 'g' || c == 'v' || (c >= 'b' && c <= 'd') ||
	    c == 'i' || c == 'u' || c == 'x' || c == 't' || c == 'h') {
		if (strlen(value->type) != 1 || value->type[0] != c)
			return FALSE;
		*fp = p + 1;
		return TRUE;
	}
	if (c == '(') {
		if (value->type[0] != '(')
			return FALSE;
		p++;
		gsize idx = 0;
		while (*p && *p != ')') {
			if (idx >= value->u.arr.n)
				return FALSE;
			if (!dtk_check_format_value(value->u.arr.items[idx], &p, copy_only))
				return FALSE;
			idx++;
		}
		if (*p != ')' || idx != value->u.arr.n)
			return FALSE;
		*fp = p + 1;
		return TRUE;
	}
	if (c == '{') {
		if (value->type[0] != '{' || value->u.arr.n != 2)
			return FALSE;
		p++;
		if (!dtk_check_format_value(value->u.arr.items[0], &p, copy_only))
			return FALSE;
		if (!dtk_check_format_value(value->u.arr.items[1], &p, copy_only))
			return FALSE;
		if (*p != '}')
			return FALSE;
		*fp = p + 1;
		return TRUE;
	}
	return FALSE;
}

static gboolean dtk_check_format_value(GVariant *value, const gchar **fp, gboolean copy_only)
{
	return dtk_check_format_one_value(value, fp, copy_only);
}

gboolean g_variant_check_format_string(GVariant *value, const gchar *format_string,
				       gboolean copy_only)
{
	if (!value || !format_string)
		return FALSE;
	const gchar *p = format_string;
	if (!dtk_check_format_value(value, &p, copy_only))
		return FALSE;
	return *p == '\0';
}

/* ------------------------------------------------------------------ */
/* Dictionary lookups                                                  */
/* ------------------------------------------------------------------ */

static GVariant *dtk_dict_find_value(GVariant *dict, const gchar *key, gboolean *found)
{
	if (found)
		*found = FALSE;
	if (!dict || !dict->type || !key)
		return NULL;
	const gchar *t = dict->type;
	gsize tlen = dtk_type_len(t);
	if (tlen < 4 || t[0] != 'a' || t[1] != '{' || t[tlen - 1] != '}')
		return NULL;
	gchar kt = t[2];
	gchar *key_type = g_strndup(t + 2, 1);
	GVariant *parsed_key = NULL;
	if (kt != 's' && kt != 'o' && kt != 'g') {
		GError *err = NULL;
		GVariant *pk = g_variant_parse((const GVariantType *)key_type, key, NULL,
					       NULL, &err);
		g_clear_error(&err);
		if (pk)
			parsed_key = pk; /* non-floating from g_variant_parse */
	}
	for (gsize i = 0; i < dict->u.arr.n; i++) {
		GVariant *entry = dict->u.arr.items[i];
		if (!entry || entry->u.arr.n != 2)
			continue;
		GVariant *k = entry->u.arr.items[0];
		gboolean match = FALSE;
		if (kt == 's' || kt == 'o' || kt == 'g') {
			match = k && k->type && strlen(k->type) == 1 && k->type[0] == kt &&
				g_strcmp0(k->u.s, key) == 0;
		} else if (parsed_key) {
			match = g_variant_equal(k, parsed_key);
		}
		if (match) {
			if (found)
				*found = TRUE;
			GVariant *v = entry->u.arr.items[1];
			if (parsed_key)
				g_variant_unref(parsed_key);
			g_free(key_type);
			return v;
		}
	}
	if (parsed_key)
		g_variant_unref(parsed_key);
	g_free(key_type);
	return NULL;
}

GVariant *g_variant_lookup_value(GVariant *dictionary, const gchar *key,
				 const GVariantType *expected_type)
{
	if (!dictionary || !key)
		return NULL;
	if (!dictionary->type || dtk_type_len(dictionary->type) < 4 ||
	    dictionary->type[0] != 'a' || dictionary->type[1] != '{' ||
	    (dictionary->type[2] != 's' && dictionary->type[2] != 'o')) {
		g_warning("g_variant_lookup_value: dictionary must be a{s*} or a{o*}");
		return NULL;
	}
	gboolean found = FALSE;
	GVariant *stored = dtk_dict_find_value(dictionary, key, &found);
	if (!found || !stored)
		return NULL;
	GVariant *value;
	if (stored->type && stored->type[0] == 'v' && stored->type[1] == '\0') {
		if (!stored->u.child)
			return NULL;
		value = g_variant_ref(stored->u.child);
	} else {
		value = g_variant_ref(stored);
	}
	if (expected_type && !g_variant_is_of_type(value, expected_type)) {
		g_variant_unref(value);
		return NULL;
	}
	return value;
}

gboolean g_variant_lookup(GVariant *dictionary, const gchar *key,
			  const gchar *format_string, ...)
{
	if (!dictionary || !key || !format_string)
		return FALSE;
	gboolean found = FALSE;
	GVariant *stored = dtk_dict_find_value(dictionary, key, &found);
	if (!found || !stored)
		return FALSE;
	GVariant *value;
	if (stored->type && stored->type[0] == 'v' && stored->type[1] == '\0') {
		if (!stored->u.child)
			return FALSE;
		value = g_variant_ref(stored->u.child);
	} else {
		value = g_variant_ref(stored);
	}
	va_list ap;
	va_start(ap, format_string);
	const gchar *p = format_string;
	dtk_get_format(value, &p, &ap, FALSE);
	va_end(ap);
	g_variant_unref(value);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GVariantIter                                                        */
/* ------------------------------------------------------------------ */

#define DTK_ITER_MAGIC 0x47564954u

gsize g_variant_iter_init(GVariantIter *iter, GVariant *value)
{
	if (!iter)
		return 0;
	memset(iter, 0, sizeof(*iter));
	if (!value)
		return 0;
	gsize n = g_variant_n_children(value);
	iter->x[0] = DTK_ITER_MAGIC;
	iter->x[1] = (guintptr)(uintptr_t)value;
	iter->x[2] = 0; /* index */
	iter->x[3] = n; /* total */
	iter->x[4] = 0; /* owned */
	return n;
}

GVariantIter *g_variant_iter_new(GVariant *value)
{
	if (!value) {
		g_warning("g_variant_iter_new: value must not be NULL");
		return NULL;
	}
	GVariantIter *iter = g_new0(GVariantIter, 1);
	g_variant_iter_init(iter, value);
	iter->x[1] = (guintptr)(uintptr_t)g_variant_ref(value);
	iter->x[4] = 1;
	return iter;
}

GVariantIter *g_variant_iter_copy(GVariantIter *iter)
{
	if (!iter || iter->x[0] != DTK_ITER_MAGIC)
		return NULL;
	GVariantIter *copy = g_new0(GVariantIter, 1);
	memcpy(copy, iter, sizeof(*copy));
	GVariant *value = (GVariant *)(uintptr_t)copy->x[1];
	if (value)
		g_variant_ref(value);
	copy->x[4] = 1;
	return copy;
}

gsize g_variant_iter_n_children(GVariantIter *iter)
{
	if (!iter || iter->x[0] != DTK_ITER_MAGIC)
		return 0;
	return (gsize)iter->x[3];
}

void g_variant_iter_free(GVariantIter *iter)
{
	if (!iter)
		return;
	if (iter->x[0] == DTK_ITER_MAGIC) {
		if (iter->x[4]) {
			GVariant *value = (GVariant *)(uintptr_t)iter->x[1];
			if (value)
				g_variant_unref(value);
		}
		iter->x[0] = 0;
	}
	g_free(iter);
}

GVariant *g_variant_iter_next_value(GVariantIter *iter)
{
	if (!iter || iter->x[0] != DTK_ITER_MAGIC)
		return NULL;
	GVariant *value = (GVariant *)(uintptr_t)iter->x[1];
	gsize index = (gsize)iter->x[2];
	gsize total = (gsize)iter->x[3];
	if (!value || index >= total)
		return NULL;
	iter->x[2] = index + 1;
	return g_variant_get_child_value(value, index);
}

gboolean g_variant_iter_next(GVariantIter *iter, const gchar *format_string, ...)
{
	if (!iter || !format_string)
		return FALSE;
	GVariant *child = g_variant_iter_next_value(iter);
	if (!child)
		return FALSE;
	va_list ap;
	va_start(ap, format_string);
	const gchar *p = format_string;
	dtk_get_format(child, &p, &ap, FALSE);
	va_end(ap);
	g_variant_unref(child);
	return TRUE;
}

gboolean g_variant_iter_loop(GVariantIter *iter, const gchar *format_string, ...)
{
	if (!iter || !format_string)
		return FALSE;
	GVariant *child = g_variant_iter_next_value(iter);
	if (!child)
		return FALSE;
	va_list ap;
	va_start(ap, format_string);
	const gchar *p = format_string;
	dtk_get_format(child, &p, &ap, TRUE);
	va_end(ap);
	g_variant_unref(child);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GVariantBuilder                                                     */
/* ------------------------------------------------------------------ */

#define DTK_BUILDER_MAGIC_PARTIAL 2942751021u
#define DTK_BUILDER_MAGIC 0x47564231u

typedef struct DTKBuilderFrame {
	gchar *type;
	GPtrArray *children; /* owned non-floating GVariant references */
	gsize index;
} DTKBuilderFrame;

typedef struct DTKBuilderState {
	gint ref_count;
	gboolean heap;
	GVariantBuilder *wrapper;
	gboolean valid;
	gboolean ended;
	GPtrArray *frames; /* DTKBuilderFrame* */
} DTKBuilderState;

static void dtk_builder_frame_free(gpointer data)
{
	DTKBuilderFrame *frame = data;
	if (!frame)
		return;
	g_free(frame->type);
	if (frame->children)
		g_ptr_array_unref(frame->children);
	g_free(frame);
}

static DTKBuilderFrame *dtk_builder_frame_new(const gchar *type)
{
	if (!type || !type[0] || !g_variant_type_string_is_valid(type) ||
	    !g_variant_type_is_definite((const GVariantType *)type))
		return NULL;
	DTKBuilderFrame *frame = g_new0(DTKBuilderFrame, 1);
	frame->type = g_strdup(type);
	frame->children = g_ptr_array_new_with_free_func((GDestroyNotify)g_variant_unref);
	return frame;
}

static gchar *dtk_builder_frame_expected(DTKBuilderFrame *frame)
{
	if (!frame || !frame->type)
		return NULL;
	const gchar *t = frame->type;
	gsize tlen = dtk_type_len(t);
	if (!tlen)
		return NULL;
	if (t[0] == 'a') {
		if (tlen < 2)
			return NULL;
		return g_strndup(t + 1, tlen - 1);
	}
	if (t[0] == 'm') {
		if (frame->index != 0 || tlen < 2)
			return NULL;
		return g_strndup(t + 1, tlen - 1);
	}
	if (t[0] == '{') {
		if (tlen < 4 || t[tlen - 1] != '}')
			return NULL;
		if (frame->index == 0)
			return g_strndup(t + 1, 1);
		if (frame->index == 1)
			return g_strndup(t + 2, tlen - 3);
		return NULL;
	}
	if (t[0] == '(') {
		gsize cursor = 1;
		gsize limit = tlen - 1;
		gsize idx = 0;
		while (cursor < limit) {
			gsize ml = dtk_type_len_n(t + cursor, limit - cursor);
			if (!ml)
				return NULL;
			if (idx == frame->index)
				return g_strndup(t + cursor, ml);
			cursor += ml;
			idx++;
		}
		return NULL;
	}
	return NULL;
}

static gsize dtk_builder_frame_n_members(DTKBuilderFrame *frame)
{
	if (!frame || !frame->type)
		return 0;
	const gchar *t = frame->type;
	gsize tlen = dtk_type_len(t);
	if (t[0] == '{')
		return 2;
	if (t[0] == 'm')
		return 1;
	if (t[0] != '(')
		return 0;
	gsize n = 0;
	gsize cursor = 1;
	gsize limit = tlen - 1;
	while (cursor < limit) {
		gsize ml = dtk_type_len_n(t + cursor, limit - cursor);
		if (!ml)
			break;
		cursor += ml;
		n++;
	}
	return n;
}

static GVariant *dtk_builder_frame_build(DTKBuilderFrame *frame)
{
	if (!frame || !frame->type)
		return NULL;
	const gchar *t = frame->type;
	gsize tlen = dtk_type_len(t);
	if (t[0] == 'a') {
		gchar *elem = g_strndup(t + 1, tlen - 1);
		GVariant *v = dtk_variant_new_array_from_children(elem,
								   (GVariant *const *)frame->children->pdata,
								   frame->children->len, TRUE);
		g_free(elem);
		return v;
	}
	if (t[0] == '(') {
		if (frame->children->len != dtk_builder_frame_n_members(frame)) {
			g_warning("g_variant_builder_end: tuple has wrong number of members");
			return NULL;
		}
		return g_variant_new_tuple((GVariant *const *)frame->children->pdata,
					   frame->children->len);
	}
	if (t[0] == '{') {
		if (frame->children->len != 2) {
			g_warning("g_variant_builder_end: dictionary entry requires two members");
			return NULL;
		}
		return g_variant_new_dict_entry(frame->children->pdata[0],
						frame->children->pdata[1]);
	}
	if (t[0] == 'm') {
		gchar *ctype = g_strndup(t + 1, tlen - 1);
		GVariant *v;
		if (frame->children->len == 0)
			v = g_variant_new_maybe((const GVariantType *)ctype, NULL);
		else if (frame->children->len == 1)
			v = g_variant_new_maybe((const GVariantType *)ctype,
						frame->children->pdata[0]);
		else {
			g_warning("g_variant_builder_end: maybe has too many values");
			v = NULL;
		}
		g_free(ctype);
		return v;
	}
	return NULL;
}

static gboolean dtk_frame_add_value(DTKBuilderFrame *frame, GVariant *value)
{
	if (!frame || !value) {
		g_warning("g_variant_builder_add_value: invalid arguments");
		return FALSE;
	}
	gchar *expected = dtk_builder_frame_expected(frame);
	if (!expected) {
		g_warning("g_variant_builder_add_value: too many elements for tuple/maybe");
		if (g_variant_is_floating(value)) {
			g_variant_ref_sink(value);
			g_variant_unref(value);
		}
		return FALSE;
	}
	gboolean ok = dtk_type_exact_string(value->type, expected);
	g_free(expected);
	if (!ok) {
		g_warning("g_variant_builder_add_value: value type mismatch");
		if (g_variant_is_floating(value)) {
			g_variant_ref_sink(value);
			g_variant_unref(value);
		}
		return FALSE;
	}
	g_ptr_array_add(frame->children, g_variant_ref_sink(value));
	frame->index++;
	return TRUE;
}

static DTKBuilderState *dtk_builder_state_new(gboolean heap, GVariantBuilder *wrapper,
					      const gchar *type)
{
	if (!type || !type[0] || !g_variant_type_string_is_valid(type) ||
	    !g_variant_type_is_definite((const GVariantType *)type)) {
		g_warning("g_variant_builder_init: type must be definite and valid");
		return NULL;
	}
	DTKBuilderFrame *root = dtk_builder_frame_new(type);
	if (!root)
		return NULL;
	DTKBuilderState *st = g_new0(DTKBuilderState, 1);
	st->ref_count = 1;
	st->heap = heap;
	st->wrapper = wrapper;
	st->valid = TRUE;
	st->frames = g_ptr_array_new_with_free_func(dtk_builder_frame_free);
	g_ptr_array_add(st->frames, root);
	return st;
}

static DTKBuilderState *dtk_builder_get_state(GVariantBuilder *builder, gboolean init_partial)
{
	if (!builder)
		return NULL;
	gsize magic = builder->u.s.partial_magic;
	if (magic == DTK_BUILDER_MAGIC_PARTIAL) {
		if (!init_partial) {
			g_warning("g_variant_builder: uninitialized builder");
			return NULL;
		}
		const GVariantType *type = builder->u.s.type;
		if (!type) {
			g_warning("g_variant_builder: builder type is NULL");
			builder->u.s.partial_magic = 0;
			return NULL;
		}
		gchar *ts = g_variant_type_dup_string(type);
		builder->u.s.partial_magic = 0;
		builder->u.s.type = NULL;
		builder->u.s.y[0] = 0;
		DTKBuilderState *st = dtk_builder_state_new(FALSE, builder, ts);
		g_free(ts);
		if (!st)
			return NULL;
		builder->u.s.y[0] = (guintptr)(uintptr_t)st;
		builder->u.s.partial_magic = DTK_BUILDER_MAGIC;
		return st;
	}
	if (magic == DTK_BUILDER_MAGIC) {
		DTKBuilderState *st = (DTKBuilderState *)(uintptr_t)builder->u.s.y[0];
		if (!st || !st->valid) {
			g_warning("g_variant_builder: builder is not initialized");
			return NULL;
		}
		return st;
	}
	g_warning("g_variant_builder: builder is not initialized");
	return NULL;
}

void g_variant_builder_init(GVariantBuilder *builder, const GVariantType *type)
{
	if (!builder || !type)
		return;
	gchar *ts = g_variant_type_dup_string(type);
	if (!ts)
		return;
	/* If previously initialized, drop the old state first. */
	gsize old_magic = builder->u.s.partial_magic;
	if (old_magic == DTK_BUILDER_MAGIC) {
		DTKBuilderState *old = (DTKBuilderState *)(uintptr_t)builder->u.s.y[0];
		if (old && old->valid) {
			if (old->frames)
				g_ptr_array_set_size(old->frames, 0);
			DTKBuilderFrame *root = dtk_builder_frame_new(ts);
			if (root)
				g_ptr_array_add(old->frames, root);
			old->ended = FALSE;
			g_free(ts);
			return;
		}
	}
	memset(builder, 0, sizeof(*builder));
	DTKBuilderState *st = dtk_builder_state_new(FALSE, builder, ts);
	g_free(ts);
	if (!st)
		return;
	builder->u.s.y[0] = (guintptr)(uintptr_t)st;
	builder->u.s.partial_magic = DTK_BUILDER_MAGIC;
}

void g_variant_builder_init_static(GVariantBuilder *builder, const GVariantType *type)
{
	g_variant_builder_init(builder, type);
}

GVariantBuilder *g_variant_builder_new(const GVariantType *type)
{
	if (!type)
		return NULL;
	gchar *ts = g_variant_type_dup_string(type);
	if (!ts)
		return NULL;
	GVariantBuilder *builder = g_new0(GVariantBuilder, 1);
	DTKBuilderState *st = dtk_builder_state_new(TRUE, builder, ts);
	g_free(ts);
	if (!st) {
		g_free(builder);
		return NULL;
	}
	builder->u.s.y[0] = (guintptr)(uintptr_t)st;
	builder->u.s.partial_magic = DTK_BUILDER_MAGIC;
	return builder;
}

GVariantBuilder *g_variant_builder_ref(GVariantBuilder *builder)
{
	DTKBuilderState *st = dtk_builder_get_state(builder, TRUE);
	if (!st)
		return NULL;
	gint old = __atomic_load_n(&st->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_variant_builder_ref: ref_count <= 0");
			return builder;
		}
		if (old == G_MAXINT) {
			g_warning("g_variant_builder_ref: ref_count overflow");
			return builder;
		}
		if (__atomic_compare_exchange_n(&st->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return builder;
	}
}

static void dtk_builder_state_free(DTKBuilderState *st)
{
	if (!st)
		return;
	if (st->frames)
		g_ptr_array_unref(st->frames);
	if (st->heap && st->wrapper)
		g_free(st->wrapper);
	g_free(st);
}

void g_variant_builder_unref(GVariantBuilder *builder)
{
	if (!builder)
		return;
	if (builder->u.s.partial_magic != DTK_BUILDER_MAGIC) {
		/* Uninitialized/cleared builder: nothing to release. */
		return;
	}
	DTKBuilderState *st = (DTKBuilderState *)(uintptr_t)builder->u.s.y[0];
	if (!st)
		return;
	gint old = __atomic_load_n(&st->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_variant_builder_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&st->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1)
				dtk_builder_state_free(st);
			return;
		}
	}
}

void g_variant_builder_clear(GVariantBuilder *builder)
{
	if (!builder)
		return;
	gsize magic = builder->u.s.partial_magic;
	if (magic == 0) {
		memset(builder, 0, sizeof(*builder));
		return;
	}
	if (magic == DTK_BUILDER_MAGIC_PARTIAL) {
		memset(builder, 0, sizeof(*builder));
		return;
	}
	if (magic != DTK_BUILDER_MAGIC) {
		memset(builder, 0, sizeof(*builder));
		return;
	}
	DTKBuilderState *st = (DTKBuilderState *)(uintptr_t)builder->u.s.y[0];
	if (!st) {
		memset(builder, 0, sizeof(*builder));
		return;
	}
	if (st->frames)
		g_ptr_array_set_size(st->frames, 0);
	st->valid = FALSE;
	st->ended = TRUE;
	if (st->heap) {
		/* Keep the heap wrapper/state alive for g_variant_builder_unref(). */
		return;
	}
	memset(builder, 0, sizeof(*builder));
	dtk_builder_state_free(st);
}

void g_variant_builder_add_value(GVariantBuilder *builder, GVariant *value)
{
	if (!value) {
		g_warning("g_variant_builder_add_value: value must not be NULL");
		return;
	}
	DTKBuilderState *st = dtk_builder_get_state(builder, TRUE);
	if (!st)
		return;
	if (st->ended) {
		g_warning("g_variant_builder_add_value: builder already ended");
		if (g_variant_is_floating(value)) {
			g_variant_ref_sink(value);
			g_variant_unref(value);
		}
		return;
	}
	if (!st->frames || st->frames->len == 0)
		return;
	DTKBuilderFrame *frame = g_ptr_array_index(st->frames, st->frames->len - 1);
	dtk_frame_add_value(frame, value);
}

void g_variant_builder_open(GVariantBuilder *builder, const GVariantType *type)
{
	if (!type)
		return;
	DTKBuilderState *st = dtk_builder_get_state(builder, TRUE);
	if (!st)
		return;
	if (st->ended) {
		g_warning("g_variant_builder_open: builder already ended");
		return;
	}
	gchar *ts = g_variant_type_dup_string(type);
	if (!ts)
		return;
	DTKBuilderFrame *parent = g_ptr_array_index(st->frames, st->frames->len - 1);
	gchar *expected = dtk_builder_frame_expected(parent);
	if (!expected || !dtk_type_exact_string(ts, expected)) {
		g_warning("g_variant_builder_open: type does not match expected child type");
		g_free(expected);
		g_free(ts);
		return;
	}
	g_free(expected);
	DTKBuilderFrame *frame = dtk_builder_frame_new(ts);
	g_free(ts);
	if (!frame)
		return;
	g_ptr_array_add(st->frames, frame);
}

void g_variant_builder_close(GVariantBuilder *builder)
{
	DTKBuilderState *st = dtk_builder_get_state(builder, TRUE);
	if (!st)
		return;
	if (st->ended) {
		g_warning("g_variant_builder_close: builder already ended");
		return;
	}
	if (!st->frames || st->frames->len <= 1) {
		g_warning("g_variant_builder_close: no open container");
		return;
	}
	DTKBuilderFrame *frame = st->frames->pdata[st->frames->len - 1];
	st->frames->pdata[st->frames->len - 1] = NULL;
	st->frames->len--;
	GVariant *child = dtk_builder_frame_build(frame);
	dtk_builder_frame_free(frame);
	if (!child) {
		g_warning("g_variant_builder_close: failed to build child");
		return;
	}
	DTKBuilderFrame *parent = g_ptr_array_index(st->frames, st->frames->len - 1);
	dtk_frame_add_value(parent, child);
}

GVariant *g_variant_builder_end(GVariantBuilder *builder)
{
	DTKBuilderState *st = dtk_builder_get_state(builder, TRUE);
	if (!st)
		return NULL;
	if (st->ended) {
		g_warning("g_variant_builder_end: builder already ended");
		return NULL;
	}
	if (!st->frames || st->frames->len != 1) {
		g_warning("g_variant_builder_end: builder has unclosed containers");
		return NULL;
	}
	DTKBuilderFrame *root = g_ptr_array_index(st->frames, 0);
	GVariant *v = dtk_builder_frame_build(root);
	st->ended = TRUE;
	if (st->frames)
		g_ptr_array_set_size(st->frames, 0);
	return v;
}

void g_variant_builder_add(GVariantBuilder *builder, const gchar *format_string, ...)
{
	if (!builder || !format_string)
		return;
	va_list ap;
	va_start(ap, format_string);
	const gchar *p = format_string;
	GVariant *v = dtk_new_format(&p, &ap);
	va_end(ap);
	if (!v) {
		g_warning("g_variant_builder_add: invalid format");
		return;
	}
	g_variant_builder_add_value(builder, v);
}

void g_variant_builder_add_parsed(GVariantBuilder *builder, const gchar *format, ...)
{
	if (!builder || !format)
		return;
	va_list ap;
	va_start(ap, format);
	gboolean ok = TRUE;
	GVariant *v = dtk_new_parsed_from_text(format, &ap, &ok);
	va_end(ap);
	if (!v) {
		g_warning("g_variant_builder_add_parsed: invalid text");
		return;
	}
	g_variant_builder_add_value(builder, v);
}

/* ------------------------------------------------------------------ */
/* GVariantDict                                                        */
/* ------------------------------------------------------------------ */

#define DTK_DICT_MAGIC_PARTIAL 3488698669u
#define DTK_DICT_MAGIC 0x47564431u

typedef struct DTKDictState {
	gint ref_count;
	gboolean heap;
	GVariantDict *wrapper;
	GHashTable *values; /* gchar* -> GVariant* owned non-floating */
} DTKDictState;

static void dtk_dict_populate_from_asv(DTKDictState *st, GVariant *from_asv)
{
	if (!st || !st->values || !from_asv)
		return;
	if (!from_asv->type || dtk_type_len(from_asv->type) < 5 ||
	    from_asv->type[0] != 'a' || from_asv->type[1] != '{' ||
	    from_asv->type[2] != 's' || from_asv->type[3] != 'v' ||
	    from_asv->type[4] != '}') {
		g_warning("g_variant_dict_init: dictionary must have type a{sv}");
		return;
	}
	for (gsize i = 0; i < from_asv->u.arr.n; i++) {
		GVariant *entry = from_asv->u.arr.items[i];
		if (!entry || entry->u.arr.n != 2)
			continue;
		GVariant *keyv = entry->u.arr.items[0];
		GVariant *valv = entry->u.arr.items[1];
		if (!keyv || !valv || !keyv->type || keyv->type[0] != 's')
			continue;
		GVariant *inner;
		if (valv->type && valv->type[0] == 'v' && valv->type[1] == '\0') {
			if (!valv->u.child)
				continue;
			inner = g_variant_ref(valv->u.child);
		} else {
			inner = g_variant_ref(valv);
		}
		g_hash_table_replace(st->values, g_strdup(keyv->u.s), inner);
	}
}

static DTKDictState *dtk_dict_state_new(gboolean heap, GVariantDict *wrapper, GVariant *from_asv)
{
	DTKDictState *st = g_new0(DTKDictState, 1);
	st->ref_count = 1;
	st->heap = heap;
	st->wrapper = wrapper;
	st->values = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					   (GDestroyNotify)g_variant_unref);
	if (from_asv)
		dtk_dict_populate_from_asv(st, from_asv);
	return st;
}

static DTKDictState *dtk_dict_get_state(GVariantDict *dict, gboolean init_partial)
{
	if (!dict)
		return NULL;
	gsize magic = dict->u.s.partial_magic;
	if (magic == DTK_DICT_MAGIC_PARTIAL) {
		if (!init_partial) {
			g_warning("g_variant_dict: uninitialized dictionary");
			return NULL;
		}
		GVariant *asv = dict->u.s.asv;
		/* asv is borrowed from macro; populate synchronously. */
		DTKDictState *st = dtk_dict_state_new(FALSE, dict, asv);
		memset(dict, 0, sizeof(*dict));
		dict->u.s.partial_magic = DTK_DICT_MAGIC;
		dict->u.s.y[0] = (guintptr)(uintptr_t)st;
		return st;
	}
	if (magic == DTK_DICT_MAGIC) {
		DTKDictState *st = (DTKDictState *)(uintptr_t)dict->u.s.y[0];
		if (!st) {
			g_warning("g_variant_dict: uninitialized dictionary");
			return NULL;
		}
		return st;
	}
	g_warning("g_variant_dict: uninitialized dictionary");
	return NULL;
}

void g_variant_dict_init(GVariantDict *dict, GVariant *from_asv)
{
	if (!dict)
		return;
	gsize old_magic = dict->u.s.partial_magic;
	if (old_magic == DTK_DICT_MAGIC) {
		DTKDictState *old = (DTKDictState *)(uintptr_t)dict->u.s.y[0];
		if (old && old->values) {
			g_hash_table_remove_all(old->values);
			if (from_asv)
				dtk_dict_populate_from_asv(old, from_asv);
			return;
		}
	}
	memset(dict, 0, sizeof(*dict));
	DTKDictState *st = dtk_dict_state_new(FALSE, dict, from_asv);
	dict->u.s.partial_magic = DTK_DICT_MAGIC;
	dict->u.s.y[0] = (guintptr)(uintptr_t)st;
}

GVariantDict *g_variant_dict_new(GVariant *from_asv)
{
	GVariantDict *dict = g_new0(GVariantDict, 1);
	DTKDictState *st = dtk_dict_state_new(TRUE, dict, from_asv);
	dict->u.s.partial_magic = DTK_DICT_MAGIC;
	dict->u.s.y[0] = (guintptr)(uintptr_t)st;
	return dict;
}

GVariantDict *g_variant_dict_ref(GVariantDict *dict)
{
	DTKDictState *st = dtk_dict_get_state(dict, TRUE);
	if (!st)
		return NULL;
	gint old = __atomic_load_n(&st->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_variant_dict_ref: ref_count <= 0");
			return dict;
		}
		if (old == G_MAXINT) {
			g_warning("g_variant_dict_ref: ref_count overflow");
			return dict;
		}
		if (__atomic_compare_exchange_n(&st->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return dict;
	}
}

static void dtk_dict_state_free(DTKDictState *st)
{
	if (!st)
		return;
	if (st->values)
		g_hash_table_unref(st->values);
	if (st->heap && st->wrapper)
		g_free(st->wrapper);
	g_free(st);
}

void g_variant_dict_unref(GVariantDict *dict)
{
	if (!dict)
		return;
	if (dict->u.s.partial_magic != DTK_DICT_MAGIC)
		return;
	DTKDictState *st = (DTKDictState *)(uintptr_t)dict->u.s.y[0];
	if (!st)
		return;
	gint old = __atomic_load_n(&st->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_variant_dict_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&st->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1)
				dtk_dict_state_free(st);
			return;
		}
	}
}

gboolean g_variant_dict_contains(GVariantDict *dict, const gchar *key)
{
	if (!dict || !key)
		return FALSE;
	DTKDictState *st = dtk_dict_get_state(dict, TRUE);
	if (!st || !st->values)
		return FALSE;
	return g_hash_table_contains(st->values, key);
}

GVariant *g_variant_dict_lookup_value(GVariantDict *dict, const gchar *key,
				      const GVariantType *expected_type)
{
	if (!dict || !key)
		return NULL;
	DTKDictState *st = dtk_dict_get_state(dict, TRUE);
	if (!st || !st->values)
		return NULL;
	GVariant *v = g_hash_table_lookup(st->values, key);
	if (!v)
		return NULL;
	if (expected_type && !g_variant_is_of_type(v, expected_type))
		return NULL;
	return g_variant_ref(v);
}

gboolean g_variant_dict_lookup(GVariantDict *dict, const gchar *key,
			       const gchar *format_string, ...)
{
	if (!dict || !key || !format_string)
		return FALSE;
	GVariant *v = g_variant_dict_lookup_value(dict, key, NULL);
	if (!v)
		return FALSE;
	va_list ap;
	va_start(ap, format_string);
	const gchar *p = format_string;
	dtk_get_format(v, &p, &ap, FALSE);
	va_end(ap);
	g_variant_unref(v);
	return TRUE;
}

void g_variant_dict_insert_value(GVariantDict *dict, const gchar *key, GVariant *value)
{
	if (!dict || !key || !value)
		return;
	DTKDictState *st = dtk_dict_get_state(dict, TRUE);
	if (!st || !st->values)
		return;
	g_hash_table_replace(st->values, g_strdup(key), g_variant_ref_sink(value));
}

void g_variant_dict_insert(GVariantDict *dict, const gchar *key,
			   const gchar *format_string, ...)
{
	if (!dict || !key || !format_string)
		return;
	va_list ap;
	va_start(ap, format_string);
	GVariant *v = g_variant_new_va(format_string, NULL, &ap);
	va_end(ap);
	if (!v) {
		g_warning("g_variant_dict_insert: invalid format");
		return;
	}
	g_variant_dict_insert_value(dict, key, v);
}

gboolean g_variant_dict_remove(GVariantDict *dict, const gchar *key)
{
	if (!dict || !key)
		return FALSE;
	DTKDictState *st = dtk_dict_get_state(dict, TRUE);
	if (!st || !st->values)
		return FALSE;
	return g_hash_table_remove(st->values, key);
}

void g_variant_dict_clear(GVariantDict *dict)
{
	if (!dict)
		return;
	gsize magic = dict->u.s.partial_magic;
	if (magic == 0) {
		memset(dict, 0, sizeof(*dict));
		return;
	}
	if (magic == DTK_DICT_MAGIC_PARTIAL) {
		memset(dict, 0, sizeof(*dict));
		return;
	}
	if (magic != DTK_DICT_MAGIC) {
		memset(dict, 0, sizeof(*dict));
		return;
	}
	DTKDictState *st = (DTKDictState *)(uintptr_t)dict->u.s.y[0];
	if (!st) {
		memset(dict, 0, sizeof(*dict));
		return;
	}
	if (st->values)
		g_hash_table_remove_all(st->values);
	if (st->heap)
		return;
	memset(dict, 0, sizeof(*dict));
	dtk_dict_state_free(st);
}

GVariant *g_variant_dict_end(GVariantDict *dict)
{
	if (!dict)
		return NULL;
	DTKDictState *st = dtk_dict_get_state(dict, TRUE);
	if (!st || !st->values)
		return NULL;
	GPtrArray *entries = g_ptr_array_new_with_free_func((GDestroyNotify)g_variant_unref);
	GHashTableIter iter;
	gpointer key, val;
	g_hash_table_iter_init(&iter, st->values);
	while (g_hash_table_iter_next(&iter, &key, &val)) {
		const gchar *k = key;
		GVariant *v = val;
		GVariant *keyv = g_variant_new_string(k);
		if (!keyv) {
			g_ptr_array_unref(entries);
			return NULL;
		}
		GVariant *wrapped = g_variant_new_variant(v);
		if (!wrapped) {
			g_variant_unref(g_variant_ref_sink(keyv));
			g_ptr_array_unref(entries);
			return NULL;
		}
		GVariant *entry = g_variant_new_dict_entry(keyv, wrapped);
		if (!entry) {
			g_variant_unref(g_variant_ref_sink(keyv));
			g_variant_unref(g_variant_ref_sink(wrapped));
			g_ptr_array_unref(entries);
			return NULL;
		}
		g_ptr_array_add(entries, g_variant_ref_sink(entry));
	}
	GVariant *array = dtk_variant_new_array_from_children("{sv}",
							   (GVariant *const *)entries->pdata,
							   entries->len, TRUE);
	g_ptr_array_unref(entries);
	if (!array) {
		g_warning("g_variant_dict_end: failed to build dictionary");
		return NULL;
	}
	g_hash_table_remove_all(st->values);
	return array;
}


gsize g_variant_type_string_get_depth_(const gchar *type_string)
{
	if (!type_string || !g_variant_type_string_is_valid(type_string))
		return 0;
	gsize depth = 0, max_depth = 0;
	for (const gchar *p = type_string; *p; p++) {
		if (*p == '(' || *p == '{') {
			depth++;
			if (depth > max_depth)
				max_depth = depth;
		} else if (*p == ')' || *p == '}') {
			if (depth > 0)
				depth--;
		}
	}
	return max_depth + 1;
}
