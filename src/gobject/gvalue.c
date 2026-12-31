/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GObject values and properties: compact GValue and GParamSpec subset.
 */
#include "gobject-private.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#define DTK_VALUE_NOCOPY G_VALUE_NOCOPY_CONTENTS

GType g_value_get_type(void)
{
	return G_TYPE_BOXED;
}

/* Object-like values include interface types: GObject stores object
 * pointers in interface-typed GValues, and releasing/copying them must
 * behave exactly like object values. */
static gboolean dtk_value_is_object_type(GType t)
{
	GType f = g_type_fundamental(t);
	return f == G_TYPE_OBJECT || f == G_TYPE_INTERFACE;
}

static gboolean dtk_value_is_boxed_type(GType t)
{
	GType f = g_type_fundamental(t);
	return f == G_TYPE_BOXED || f == G_TYPE_VARIANT;
}

/* ------------------------------------------------------------------ */
/* GTypeValueTable helpers for built-in fundamental types             */
/* ------------------------------------------------------------------ */

static void dtk_vt_init_scalar(GValue *v) { memset(v->data, 0, sizeof(v->data)); }
static void dtk_vt_copy_scalar(const GValue *src, GValue *dest)
{
	dest->data[0] = src->data[0];
	dest->data[1] = src->data[1];
}
static gchar *dtk_vt_collect_int(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_int = cv[0].v_int;
	return NULL;
}
static gchar *dtk_vt_collect_long(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_long = cv[0].v_long;
	return NULL;
}
static gchar *dtk_vt_collect_int64(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_int64 = cv[0].v_int64;
	return NULL;
}
static gchar *dtk_vt_collect_float(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_float = (gfloat)cv[0].v_double;
	return NULL;
}
static gchar *dtk_vt_collect_double(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_double = cv[0].v_double;
	return NULL;
}
static gchar *dtk_vt_collect_pointer(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_pointer = cv[0].v_pointer;
	return NULL;
}
static gchar *dtk_vt_lcopy_generic(const GValue *v, GTypeCValue *cv, guint flags, GType ft)
{
	(void)flags;
	if (!cv[0].v_pointer)
		return g_strdup_printf("value location for '%s' passed as NULL",
				       g_type_name(v->g_type) ? g_type_name(v->g_type) : "?");
	switch (ft) {
	case G_TYPE_CHAR: *(gint8 *)cv[0].v_pointer = (gint8)v->data[0].v_int; break;
	case G_TYPE_UCHAR: *(guchar *)cv[0].v_pointer = (guchar)v->data[0].v_uint; break;
	case G_TYPE_BOOLEAN: *(gboolean *)cv[0].v_pointer = v->data[0].v_int != 0; break;
	case G_TYPE_INT:
	case G_TYPE_ENUM: *(gint *)cv[0].v_pointer = v->data[0].v_int; break;
	case G_TYPE_UINT:
	case G_TYPE_FLAGS: *(guint *)cv[0].v_pointer = (guint)v->data[0].v_uint; break;
	case G_TYPE_LONG: *(glong *)cv[0].v_pointer = v->data[0].v_long; break;
	case G_TYPE_ULONG: *(gulong *)cv[0].v_pointer = (gulong)v->data[0].v_ulong; break;
	case G_TYPE_INT64: *(gint64 *)cv[0].v_pointer = v->data[0].v_int64; break;
	case G_TYPE_UINT64: *(guint64 *)cv[0].v_pointer = (guint64)v->data[0].v_uint64; break;
	case G_TYPE_FLOAT: *(gfloat *)cv[0].v_pointer = v->data[0].v_float; break;
	case G_TYPE_DOUBLE: *(gdouble *)cv[0].v_pointer = v->data[0].v_double; break;
	default: break;
	}
	return NULL;
}
static gchar *dtk_vt_lcopy_char(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_CHAR); }
static gchar *dtk_vt_lcopy_uchar(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_UCHAR); }
static gchar *dtk_vt_lcopy_boolean(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_BOOLEAN); }
static gchar *dtk_vt_lcopy_int(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_INT); }
static gchar *dtk_vt_lcopy_uint(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_UINT); }
static gchar *dtk_vt_lcopy_long(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_LONG); }
static gchar *dtk_vt_lcopy_int64(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_INT64); }
static gchar *dtk_vt_lcopy_float(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_FLOAT); }
static gchar *dtk_vt_lcopy_double(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_DOUBLE); }
static gchar *dtk_vt_lcopy_pointer(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; (void)f; if (!cv[0].v_pointer) return g_strdup("NULL pointer location"); *(gpointer *)cv[0].v_pointer = v->data[0].v_pointer; return NULL; }
static gchar *dtk_vt_lcopy_enum(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_ENUM); }
static gchar *dtk_vt_lcopy_flags(const GValue *v, guint n, GTypeCValue *cv, guint f) { (void)n; return dtk_vt_lcopy_generic(v, cv, f, G_TYPE_FLAGS); }

static void dtk_vt_string_init(GValue *v) { v->data[0].v_pointer = NULL; v->data[1].v_uint = 0; }
static void dtk_vt_string_free(GValue *v)
{
	if (v->data[0].v_pointer && !(v->data[1].v_uint & DTK_VALUE_NOCOPY))
		g_free(v->data[0].v_pointer);
	v->data[0].v_pointer = NULL;
	v->data[1].v_uint = 0;
}
static void dtk_vt_string_copy(const GValue *s, GValue *d)
{
	d->data[0].v_pointer = g_strdup(s->data[0].v_pointer);
	d->data[1].v_uint = 0;
}
static gpointer dtk_vt_peek_pointer(const GValue *v) { return v->data[0].v_pointer; }
static gchar *dtk_vt_string_collect(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (!cv[0].v_pointer)
		v->data[0].v_pointer = NULL;
	else if (flags & G_VALUE_NOCOPY_CONTENTS) {
		v->data[0].v_pointer = cv[0].v_pointer;
		v->data[1].v_uint = G_VALUE_NOCOPY_CONTENTS;
	} else
		v->data[0].v_pointer = g_strdup(cv[0].v_pointer);
	return NULL;
}
static gchar *dtk_vt_string_lcopy(const GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (!cv[0].v_pointer)
		return g_strdup_printf("value location for '%s' passed as NULL",
				       g_type_name(v->g_type) ? g_type_name(v->g_type) : "?");
	gchar **p = cv[0].v_pointer;
	if (!v->data[0].v_pointer)
		*p = NULL;
	else if (flags & G_VALUE_NOCOPY_CONTENTS)
		*p = v->data[0].v_pointer;
	else
		*p = g_strdup(v->data[0].v_pointer);
	return NULL;
}

static void dtk_vt_object_init(GValue *v) { v->data[0].v_pointer = NULL; v->data[1].v_uint = 0; }
static void dtk_vt_object_free(GValue *v)
{
	if (v->data[0].v_pointer)
		g_object_unref(v->data[0].v_pointer);
	v->data[0].v_pointer = NULL;
	v->data[1].v_uint = 0;
}
static void dtk_vt_object_copy(const GValue *s, GValue *d)
{
	d->data[0].v_pointer = s->data[0].v_pointer;
	if (d->data[0].v_pointer)
		g_object_ref(d->data[0].v_pointer);
	d->data[1].v_uint = 0;
}
static gchar *dtk_vt_object_collect(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	if (cv[0].v_pointer) {
		GObject *obj = cv[0].v_pointer;
		if (!obj->g_type_instance.g_class)
			return g_strdup("invalid unclassed object pointer");
		if (!g_value_type_compatible(G_OBJECT_TYPE(obj), v->g_type))
			return g_strdup("invalid object type for value");
		v->data[0].v_pointer = g_object_ref(obj);
	} else
		v->data[0].v_pointer = NULL;
	return NULL;
}
static gchar *dtk_vt_object_lcopy(const GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (!cv[0].v_pointer)
		return g_strdup("NULL object location");
	GObject **p = cv[0].v_pointer;
	if (!v->data[0].v_pointer)
		*p = NULL;
	else if (flags & G_VALUE_NOCOPY_CONTENTS)
		*p = v->data[0].v_pointer;
	else
		*p = g_object_ref(v->data[0].v_pointer);
	return NULL;
}

static void dtk_vt_variant_init(GValue *v) { v->data[0].v_pointer = NULL; v->data[1].v_uint = 0; }
static void dtk_vt_variant_free(GValue *v)
{
	if (v->data[0].v_pointer && !(v->data[1].v_uint & DTK_VALUE_NOCOPY))
		g_variant_unref(v->data[0].v_pointer);
	v->data[0].v_pointer = NULL;
	v->data[1].v_uint = 0;
}
static void dtk_vt_variant_copy(const GValue *s, GValue *d)
{
	d->data[0].v_pointer = s->data[0].v_pointer ? g_variant_ref_sink(s->data[0].v_pointer) : NULL;
	d->data[1].v_uint = 0;
}
static gchar *dtk_vt_variant_collect(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	v->data[0].v_pointer = cv[0].v_pointer ? g_variant_ref_sink(cv[0].v_pointer) : NULL;
	return NULL;
}
static gchar *dtk_vt_variant_lcopy(const GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (!cv[0].v_pointer)
		return g_strdup("NULL variant location");
	GVariant **p = cv[0].v_pointer;
	if (!v->data[0].v_pointer)
		*p = NULL;
	else if (flags & G_VALUE_NOCOPY_CONTENTS)
		*p = v->data[0].v_pointer;
	else
		*p = g_variant_ref_sink(v->data[0].v_pointer);
	return NULL;
}

static void dtk_vt_param_init(GValue *v) { v->data[0].v_pointer = NULL; v->data[1].v_uint = 0; }
static void dtk_vt_param_free(GValue *v)
{
	if (v->data[0].v_pointer)
		g_param_spec_unref(v->data[0].v_pointer);
	v->data[0].v_pointer = NULL;
	v->data[1].v_uint = 0;
}
static void dtk_vt_param_copy(const GValue *s, GValue *d)
{
	d->data[0].v_pointer = s->data[0].v_pointer;
	if (d->data[0].v_pointer)
		g_param_spec_ref(d->data[0].v_pointer);
	d->data[1].v_uint = 0;
}
static gchar *dtk_vt_param_collect(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	if (cv[0].v_pointer) {
		GParamSpec *p = cv[0].v_pointer;
		if (!g_type_is_a(G_TYPE_FROM_INSTANCE((GTypeInstance *)p), v->g_type))
			return g_strdup("invalid param spec type for value");
		v->data[0].v_pointer = g_param_spec_ref(p);
	} else
		v->data[0].v_pointer = NULL;
	return NULL;
}
static gchar *dtk_vt_param_lcopy(const GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (!cv[0].v_pointer)
		return g_strdup("NULL param location");
	GParamSpec **p = cv[0].v_pointer;
	if (!v->data[0].v_pointer)
		*p = NULL;
	else if (flags & G_VALUE_NOCOPY_CONTENTS)
		*p = v->data[0].v_pointer;
	else
		*p = g_param_spec_ref(v->data[0].v_pointer);
	return NULL;
}

static void dtk_vt_boxed_free(GValue *v)
{
	if (v->data[0].v_pointer && !(v->data[1].v_uint & DTK_VALUE_NOCOPY)) {
		DTKTypeNode *node = dtk_type_node(v->g_type);
		if (node && node->boxed_free)
			node->boxed_free(v->data[0].v_pointer);
	}
	v->data[0].v_pointer = NULL;
	v->data[1].v_uint = 0;
}
static void dtk_vt_boxed_copy(const GValue *s, GValue *d)
{
	DTKTypeNode *node = dtk_type_node(s->g_type);
	d->data[0].v_pointer = s->data[0].v_pointer && node && node->boxed_copy ?
		node->boxed_copy(s->data[0].v_pointer) : s->data[0].v_pointer;
	d->data[1].v_uint = (s->data[0].v_pointer && (!node || !node->boxed_copy)) ? DTK_VALUE_NOCOPY : 0;
}
static gchar *dtk_vt_boxed_collect(GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (cv[0].v_pointer && !(flags & G_VALUE_NOCOPY_CONTENTS)) {
		DTKTypeNode *node = dtk_type_node(v->g_type);
		v->data[0].v_pointer = node && node->boxed_copy ?
			node->boxed_copy(cv[0].v_pointer) : cv[0].v_pointer;
	} else {
		v->data[0].v_pointer = cv[0].v_pointer;
		if (cv[0].v_pointer && (flags & G_VALUE_NOCOPY_CONTENTS))
			v->data[1].v_uint = DTK_VALUE_NOCOPY;
	}
	return NULL;
}
static gchar *dtk_vt_boxed_lcopy(const GValue *v, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	if (!cv[0].v_pointer)
		return g_strdup("NULL boxed location");
	gpointer *p = cv[0].v_pointer;
	if (!v->data[0].v_pointer)
		*p = NULL;
	else if (flags & G_VALUE_NOCOPY_CONTENTS)
		*p = v->data[0].v_pointer;
	else {
		DTKTypeNode *node = dtk_type_node(v->g_type);
		*p = node && node->boxed_copy ? node->boxed_copy(v->data[0].v_pointer) : v->data[0].v_pointer;
	}
	return NULL;
}

static const GTypeValueTable dtk_vt_char = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_char };
static const GTypeValueTable dtk_vt_uchar = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_uchar };
static const GTypeValueTable dtk_vt_bool = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_boolean };
static const GTypeValueTable dtk_vt_int = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_int };
static const GTypeValueTable dtk_vt_uint = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_uint };
static const GTypeValueTable dtk_vt_long = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "l", dtk_vt_collect_long, "p", dtk_vt_lcopy_long };
static const GTypeValueTable dtk_vt_ulong = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "l", dtk_vt_collect_long, "p", dtk_vt_lcopy_long };
static const GTypeValueTable dtk_vt_int64 = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "q", dtk_vt_collect_int64, "p", dtk_vt_lcopy_int64 };
static const GTypeValueTable dtk_vt_uint64 = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "q", dtk_vt_collect_int64, "p", dtk_vt_lcopy_int64 };
static const GTypeValueTable dtk_vt_float = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "d", dtk_vt_collect_float, "p", dtk_vt_lcopy_float };
static const GTypeValueTable dtk_vt_double = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "d", dtk_vt_collect_double, "p", dtk_vt_lcopy_double };
static const GTypeValueTable dtk_vt_enum = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_enum };
static const GTypeValueTable dtk_vt_flags = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, NULL, "i", dtk_vt_collect_int, "p", dtk_vt_lcopy_flags };
static const GTypeValueTable dtk_vt_string = { dtk_vt_string_init, dtk_vt_string_free, dtk_vt_string_copy, dtk_vt_peek_pointer, "p", dtk_vt_string_collect, "p", dtk_vt_string_lcopy };
static const GTypeValueTable dtk_vt_pointer = { dtk_vt_init_scalar, NULL, dtk_vt_copy_scalar, dtk_vt_peek_pointer, "p", dtk_vt_collect_pointer, "p", dtk_vt_lcopy_pointer };
static const GTypeValueTable dtk_vt_object = { dtk_vt_object_init, dtk_vt_object_free, dtk_vt_object_copy, dtk_vt_peek_pointer, "p", dtk_vt_object_collect, "p", dtk_vt_object_lcopy };
static const GTypeValueTable dtk_vt_variant = { dtk_vt_variant_init, dtk_vt_variant_free, dtk_vt_variant_copy, dtk_vt_peek_pointer, "p", dtk_vt_variant_collect, "p", dtk_vt_variant_lcopy };
static const GTypeValueTable dtk_vt_param = { dtk_vt_param_init, dtk_vt_param_free, dtk_vt_param_copy, dtk_vt_peek_pointer, "p", dtk_vt_param_collect, "p", dtk_vt_param_lcopy };
static const GTypeValueTable dtk_vt_boxed = { dtk_vt_object_init, dtk_vt_boxed_free, dtk_vt_boxed_copy, dtk_vt_peek_pointer, "p", dtk_vt_boxed_collect, "p", dtk_vt_boxed_lcopy };

static const GTypeValueTable *dtk_custom_value_table(GType t)
{
	if (!t)
		return NULL;
	GType f = g_type_fundamental(t);
	if (!f)
		return NULL;
	guint idx = (guint)(f >> G_TYPE_FUNDAMENTAL_SHIFT);
	if (idx <= 21)
		return NULL;
	DTKTypeNode *node = dtk_type_node(f);
	if (!node || !node->value_table)
		return NULL;
	return node->value_table;
}

GTypeValueTable *g_type_value_table_peek(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return NULL;
	if (node->value_table && (node->fundamental == node->type || node->fundamental > G_TYPE_FUNDAMENTAL_MAX))
		return (GTypeValueTable *)node->value_table;
	const GTypeValueTable *custom = dtk_custom_value_table(type);
	if (custom)
		return (GTypeValueTable *)custom;
	/* Derived boxed/object types may carry their own value table; prefer it
	 * while built-in fundamentals use the tables above. */
	if (node->value_table)
		return (GTypeValueTable *)node->value_table;
	switch (g_type_fundamental(type)) {
	case G_TYPE_CHAR: return (GTypeValueTable *)&dtk_vt_char;
	case G_TYPE_UCHAR: return (GTypeValueTable *)&dtk_vt_uchar;
	case G_TYPE_BOOLEAN: return (GTypeValueTable *)&dtk_vt_bool;
	case G_TYPE_INT: return (GTypeValueTable *)&dtk_vt_int;
	case G_TYPE_UINT: return (GTypeValueTable *)&dtk_vt_uint;
	case G_TYPE_LONG: return (GTypeValueTable *)&dtk_vt_long;
	case G_TYPE_ULONG: return (GTypeValueTable *)&dtk_vt_ulong;
	case G_TYPE_INT64: return (GTypeValueTable *)&dtk_vt_int64;
	case G_TYPE_UINT64: return (GTypeValueTable *)&dtk_vt_uint64;
	case G_TYPE_FLOAT: return (GTypeValueTable *)&dtk_vt_float;
	case G_TYPE_DOUBLE: return (GTypeValueTable *)&dtk_vt_double;
	case G_TYPE_ENUM: return (GTypeValueTable *)&dtk_vt_enum;
	case G_TYPE_FLAGS: return (GTypeValueTable *)&dtk_vt_flags;
	case G_TYPE_STRING: return (GTypeValueTable *)&dtk_vt_string;
	case G_TYPE_POINTER: return (GTypeValueTable *)&dtk_vt_pointer;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE: return (GTypeValueTable *)&dtk_vt_object;
	case G_TYPE_BOXED: return (GTypeValueTable *)&dtk_vt_boxed;
	case G_TYPE_PARAM: return (GTypeValueTable *)&dtk_vt_param;
	case G_TYPE_VARIANT: return (GTypeValueTable *)&dtk_vt_variant;
	default: return NULL;
	}
}

static gboolean dtk_value_is_valid_type(GType t)
{
	if (!t || t == G_TYPE_NONE || t == G_TYPE_INVALID || t == G_TYPE_INTERFACE)
		return FALSE;
	DTKTypeNode *vnode = dtk_type_node(t);
	if (!vnode)
		return FALSE;
	if (dtk_custom_value_table(t))
		return !(vnode->flags & G_TYPE_FLAG_VALUE_ABSTRACT) &&
		       (vnode->value_table && vnode->value_table->value_init);
	switch (g_type_fundamental(t)) {
	case G_TYPE_CHAR:
	case G_TYPE_UCHAR:
	case G_TYPE_BOOLEAN:
	case G_TYPE_INT:
	case G_TYPE_UINT:
	case G_TYPE_LONG:
	case G_TYPE_ULONG:
	case G_TYPE_INT64:
	case G_TYPE_UINT64:
	case G_TYPE_ENUM:
	case G_TYPE_FLAGS:
	case G_TYPE_FLOAT:
	case G_TYPE_DOUBLE:
	case G_TYPE_STRING:
	case G_TYPE_POINTER:
	case G_TYPE_BOXED:
	case G_TYPE_PARAM:
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE:
	case G_TYPE_VARIANT:
		return TRUE;
	default:
		return FALSE;
	}
}

static gboolean dtk_value_holds_string(const GValue *value)
{
	return value && value->g_type &&
	       g_type_fundamental(value->g_type) == G_TYPE_STRING;
}

static gboolean dtk_value_holds_intlike(const GValue *value)
{
	if (!value || !value->g_type)
		return FALSE;
	GType f = g_type_fundamental(value->g_type);
	return f == G_TYPE_INT || f == G_TYPE_ENUM;
}

static gboolean dtk_value_holds_uintlike(const GValue *value)
{
	if (!value || !value->g_type)
		return FALSE;
	GType f = g_type_fundamental(value->g_type);
	return f == G_TYPE_UINT || f == G_TYPE_FLAGS;
}

static gboolean dtk_value_holds_param(const GValue *value)
{
	return value && value->g_type &&
	       g_type_fundamental(value->g_type) == G_TYPE_PARAM;
}

static gboolean dtk_value_holds_boxed(const GValue *value)
{
	return value && value->g_type && dtk_value_is_boxed_type(value->g_type);
}

static gboolean dtk_value_holds_object(const GValue *value)
{
	return value && value->g_type && dtk_value_is_object_type(value->g_type);
}

static void dtk_value_release(GValue *value)
{
	if (!value)
		return;
	GType t = value->g_type;
	if (!t) {
		memset(value->data, 0, sizeof(value->data));
		return;
	}
	const GTypeValueTable *custom = dtk_custom_value_table(t);
	if (custom) {
		if (custom->value_free)
			custom->value_free(value);
		memset(value->data, 0, sizeof(value->data));
		return;
	}
	GType f = g_type_fundamental(t);
	if (f == G_TYPE_INTERFACE) {
		if (value->data[0].v_pointer)
			g_object_unref(value->data[0].v_pointer);
	} else {
		switch (f) {
		case G_TYPE_STRING:
			if (value->data[0].v_pointer &&
			    !(value->data[1].v_uint & DTK_VALUE_NOCOPY))
				g_free(value->data[0].v_pointer);
			break;
		case G_TYPE_OBJECT:
			if (value->data[0].v_pointer)
				g_object_unref(value->data[0].v_pointer);
			break;
		case G_TYPE_BOXED:
			if (value->data[0].v_pointer &&
			    !(value->data[1].v_uint & DTK_VALUE_NOCOPY)) {
				DTKTypeNode *node = dtk_type_node(t);
				if (node && node->boxed_free)
					node->boxed_free(value->data[0].v_pointer);
			}
			break;
		case G_TYPE_VARIANT:
			if (value->data[0].v_pointer &&
			    !(value->data[1].v_uint & DTK_VALUE_NOCOPY))
				g_variant_unref(value->data[0].v_pointer);
			break;
		case G_TYPE_PARAM:
			if (value->data[0].v_pointer)
				g_param_spec_unref(value->data[0].v_pointer);
			break;
		default:
			break;
		}
	}
	memset(value->data, 0, sizeof(value->data));
}

GValue *g_value_init(GValue *value, GType g_type)
{
	if (!value) {
		g_warning("g_value_init: value is NULL");
		return NULL;
	}
	if (value->g_type != 0) {
		g_warning("g_value_init: value already initialized");
		return value;
	}
	if (!dtk_value_is_valid_type(g_type)) {
		g_warning("g_value_init: invalid or unregistered GType");
		return value;
	}
	value->g_type = g_type;
	memset(value->data, 0, sizeof(value->data));
	const GTypeValueTable *custom = dtk_custom_value_table(g_type);
	if (custom && custom->value_init)
		custom->value_init(value);
	return value;
}

GValue *g_value_init_from_instance(GValue *value, gpointer instance)
{
	if (!value || !instance) {
		g_warning("g_value_init_from_instance: invalid argument");
		return value;
	}
	GTypeInstance *inst = instance;
	if (!inst->g_class) {
		g_warning("g_value_init_from_instance: invalid instance");
		return value;
	}
	return g_value_init(value, G_TYPE_FROM_INSTANCE(inst));
}

void g_value_unset(GValue *value)
{
	if (!value)
		return;
	dtk_value_release(value);
	value->g_type = 0;
}

void g_value_reset(GValue *value)
{
	if (!value)
		return;
	dtk_value_release(value);
}

static gpointer dtk_value_boxed_copy(GType type, gconstpointer src, gboolean *nocopy)
{
	*nocopy = FALSE;
	if (!src)
		return NULL;
	GType f = g_type_fundamental(type);
	if (f == G_TYPE_VARIANT)
		return g_variant_ref((GVariant *)src);
	DTKTypeNode *node = dtk_type_node(type);
	if (node && node->boxed_copy)
		return node->boxed_copy((gpointer)src);
	/* Without a copy function the pointed-to boxed data cannot be
	 * duplicated safely; share it as a non-owning reference. */
	*nocopy = TRUE;
	return (gpointer)src;
}

GValue *g_value_copy(const GValue *src_value, GValue *dest_value)
{
	if (!src_value || !dest_value)
		return dest_value;
	if (src_value == dest_value)
		return dest_value;
	if (src_value->g_type == 0 || !dtk_value_is_valid_type(src_value->g_type)) {
		g_warning("g_value_copy: source value is not initialized");
		return dest_value;
	}
	if (dest_value->g_type == 0) {
		if (!g_value_init(dest_value, src_value->g_type))
			return dest_value;
	} else if (dest_value->g_type != src_value->g_type &&
		   !g_value_type_compatible(src_value->g_type, dest_value->g_type)) {
		g_warning("g_value_copy: type mismatch");
		return dest_value;
	}

	const GTypeValueTable *custom = dtk_custom_value_table(src_value->g_type);
	if (custom) {
		dtk_value_release(dest_value);
		dest_value->g_type = src_value->g_type;
		if (custom->value_copy)
			custom->value_copy(src_value, dest_value);
		return dest_value;
	}
	GType f = g_type_fundamental(src_value->g_type);
	if (f == G_TYPE_STRING) {
		gchar *copy = g_strdup(src_value->data[0].v_pointer);
		dtk_value_release(dest_value);
		dest_value->data[0].v_pointer = copy;
		dest_value->data[1].v_uint = 0;
		return dest_value;
	}
	if (f == G_TYPE_OBJECT || f == G_TYPE_INTERFACE) {
		gpointer obj = src_value->data[0].v_pointer;
		if (obj)
			g_object_ref(obj);
		dtk_value_release(dest_value);
		dest_value->data[0].v_pointer = obj;
		dest_value->data[1].v_uint = 0;
		return dest_value;
	}
	if (f == G_TYPE_BOXED || f == G_TYPE_VARIANT) {
		gboolean nocopy = FALSE;
		gpointer copy = dtk_value_boxed_copy(src_value->g_type,
						     src_value->data[0].v_pointer, &nocopy);
		dtk_value_release(dest_value);
		dest_value->data[0].v_pointer = copy;
		dest_value->data[1].v_uint = nocopy ? DTK_VALUE_NOCOPY : 0;
		return dest_value;
	}
	if (f == G_TYPE_PARAM) {
		GParamSpec *pspec = src_value->data[0].v_pointer;
		if (pspec)
			g_param_spec_ref(pspec);
		dtk_value_release(dest_value);
		dest_value->data[0].v_pointer = pspec;
		dest_value->data[1].v_uint = 0;
		return dest_value;
	}
	union {
		gint v_int;
		guint v_uint;
		glong v_long;
		gulong v_ulong;
		gint64 v_int64;
		guint64 v_uint64;
		gfloat v_float;
		gdouble v_double;
		gpointer v_pointer;
	} saved[2];
	memcpy(saved, src_value->data, sizeof(saved));
	dtk_value_release(dest_value);
	memcpy(dest_value->data, saved, sizeof(saved));
	return dest_value;
}

GValue *g_value_dup(const GValue *value)
{
	if (!value)
		return NULL;
	GValue *copy = g_new0(GValue, 1);
	g_value_init(copy, value->g_type);
	g_value_copy(value, copy);
	return copy;
}

void g_value_free(GValue *value)
{
	if (!value)
		return;
	g_value_unset(value);
	g_free(value);
}

gboolean g_value_type_compatible(GType src_type, GType dest_type)
{
	return src_type == dest_type ||
	       (g_type_is_a(src_type, dest_type) &&
		(g_type_is_a(dest_type, G_TYPE_OBJECT) ||
		 g_type_fundamental(dest_type) == G_TYPE_INTERFACE ||
		 (g_type_fundamental(src_type) == G_TYPE_POINTER &&
		  g_type_fundamental(dest_type) == G_TYPE_POINTER)));
}

gboolean g_value_type_transformable(GType src_type, GType dest_type)
{
	if (g_value_type_compatible(src_type, dest_type))
		return TRUE;
	if (src_type == G_TYPE_STRING || dest_type == G_TYPE_STRING) {
		GType f = g_type_fundamental(dest_type);
		if (src_type == G_TYPE_STRING &&
		    (f == G_TYPE_INT || f == G_TYPE_UINT || f == G_TYPE_INT64 ||
		     f == G_TYPE_UINT64 || f == G_TYPE_DOUBLE || f == G_TYPE_FLOAT ||
		     f == G_TYPE_BOOLEAN || f == G_TYPE_LONG || f == G_TYPE_ULONG))
			return TRUE;
		if (dest_type == G_TYPE_STRING &&
		    (src_type == G_TYPE_INT || src_type == G_TYPE_UINT ||
		     src_type == G_TYPE_INT64 || src_type == G_TYPE_UINT64 ||
		     src_type == G_TYPE_DOUBLE || src_type == G_TYPE_FLOAT ||
		     src_type == G_TYPE_BOOLEAN || src_type == G_TYPE_LONG ||
		     src_type == G_TYPE_ULONG))
			return TRUE;
	}
	GType sf = g_type_fundamental(src_type), df = g_type_fundamental(dest_type);
	if ((sf == G_TYPE_BOOLEAN || sf == G_TYPE_INT || sf == G_TYPE_UINT ||
	     sf == G_TYPE_LONG || sf == G_TYPE_ULONG || sf == G_TYPE_INT64 ||
	     sf == G_TYPE_UINT64 || sf == G_TYPE_FLOAT || sf == G_TYPE_DOUBLE) &&
	    (df == G_TYPE_BOOLEAN || df == G_TYPE_INT || df == G_TYPE_UINT ||
	     df == G_TYPE_LONG || df == G_TYPE_ULONG || df == G_TYPE_INT64 ||
	     df == G_TYPE_UINT64 || df == G_TYPE_FLOAT || df == G_TYPE_DOUBLE))
		return TRUE;
	return FALSE;
}

static gdouble dtk_value_as_double(const GValue *v)
{
	switch (g_type_fundamental(v->g_type)) {
	case G_TYPE_BOOLEAN: return g_value_get_boolean(v) ? 1.0 : 0.0;
	case G_TYPE_INT:
	case G_TYPE_ENUM: return (gdouble)g_value_get_int(v);
	case G_TYPE_UINT:
	case G_TYPE_FLAGS: return (gdouble)g_value_get_uint(v);
	case G_TYPE_LONG: return (gdouble)g_value_get_long(v);
	case G_TYPE_ULONG: return (gdouble)g_value_get_ulong(v);
	case G_TYPE_INT64: return (gdouble)g_value_get_int64(v);
	case G_TYPE_UINT64: return (gdouble)g_value_get_uint64(v);
	case G_TYPE_FLOAT: return (gdouble)g_value_get_float(v);
	case G_TYPE_DOUBLE: return g_value_get_double(v);
	default: return 0.0;
	}
}

gboolean g_value_transform(const GValue *src_value, GValue *dest_value)
{
	if (!src_value || !dest_value)
		return FALSE;
	if (!src_value->g_type || !dtk_value_is_valid_type(src_value->g_type) ||
	    !dest_value->g_type || !dtk_value_is_valid_type(dest_value->g_type))
		return FALSE;
	if (g_value_type_compatible(src_value->g_type, dest_value->g_type)) {
		g_value_copy(src_value, dest_value);
		return TRUE;
	}
	GType df = g_type_fundamental(dest_value->g_type);
	if (g_type_fundamental(src_value->g_type) == G_TYPE_STRING && df != G_TYPE_STRING) {
		const gchar *s = g_value_get_string(src_value);
		if (!s)
			s = "";
		switch (df) {
		case G_TYPE_BOOLEAN: g_value_set_boolean(dest_value, s[0] != '\0'); return TRUE;
		case G_TYPE_INT: g_value_set_int(dest_value, (gint)g_ascii_strtoll(s, NULL, 0)); return TRUE;
		case G_TYPE_UINT: g_value_set_uint(dest_value, (guint)g_ascii_strtoull(s, NULL, 0)); return TRUE;
		case G_TYPE_LONG: g_value_set_long(dest_value, (glong)g_ascii_strtoll(s, NULL, 0)); return TRUE;
		case G_TYPE_ULONG: g_value_set_ulong(dest_value, (gulong)g_ascii_strtoull(s, NULL, 0)); return TRUE;
		case G_TYPE_INT64: g_value_set_int64(dest_value, g_ascii_strtoll(s, NULL, 0)); return TRUE;
		case G_TYPE_UINT64: g_value_set_uint64(dest_value, g_ascii_strtoull(s, NULL, 0)); return TRUE;
		case G_TYPE_FLOAT: g_value_set_float(dest_value, (gfloat)g_ascii_strtod(s, NULL)); return TRUE;
		case G_TYPE_DOUBLE: g_value_set_double(dest_value, g_ascii_strtod(s, NULL)); return TRUE;
		default: break;
		}
	}
	if (dest_value->g_type == G_TYPE_STRING) {
		gchar *s = NULL;
		GType sf = g_type_fundamental(src_value->g_type);
		switch (sf) {
		case G_TYPE_BOOLEAN: s = g_strdup(g_value_get_boolean(src_value) ? "TRUE" : "FALSE"); break;
		case G_TYPE_INT:
		case G_TYPE_ENUM: s = g_strdup_printf("%d", g_value_get_int(src_value)); break;
		case G_TYPE_UINT:
		case G_TYPE_FLAGS: s = g_strdup_printf("%u", g_value_get_uint(src_value)); break;
		case G_TYPE_LONG: s = g_strdup_printf("%ld", g_value_get_long(src_value)); break;
		case G_TYPE_ULONG: s = g_strdup_printf("%lu", g_value_get_ulong(src_value)); break;
		case G_TYPE_INT64: s = g_strdup_printf("%" PRId64, g_value_get_int64(src_value)); break;
		case G_TYPE_UINT64: s = g_strdup_printf("%" PRIu64, g_value_get_uint64(src_value)); break;
		case G_TYPE_FLOAT: s = g_strdup_printf("%g", (double)g_value_get_float(src_value)); break;
		case G_TYPE_DOUBLE: s = g_strdup_printf("%g", g_value_get_double(src_value)); break;
		default: break;
		}
		if (s) {
			g_value_take_string(dest_value, s);
			return TRUE;
		}
	}
	if (!g_value_type_transformable(src_value->g_type, dest_value->g_type))
		return FALSE;
	gdouble d = dtk_value_as_double(src_value);
	switch (df) {
	case G_TYPE_BOOLEAN: g_value_set_boolean(dest_value, d != 0.0); return TRUE;
	case G_TYPE_INT: g_value_set_int(dest_value, (gint)d); return TRUE;
	case G_TYPE_UINT: g_value_set_uint(dest_value, (guint)d); return TRUE;
	case G_TYPE_LONG: g_value_set_long(dest_value, (glong)d); return TRUE;
	case G_TYPE_ULONG: g_value_set_ulong(dest_value, (gulong)d); return TRUE;
	case G_TYPE_INT64: g_value_set_int64(dest_value, (gint64)d); return TRUE;
	case G_TYPE_UINT64: g_value_set_uint64(dest_value, (guint64)d); return TRUE;
	case G_TYPE_FLOAT: g_value_set_float(dest_value, (gfloat)d); return TRUE;
	case G_TYPE_DOUBLE: g_value_set_double(dest_value, d); return TRUE;
	default: return FALSE;
	}
}

/* --- scalar getters/setters --- */
#define DTK_SCALAR_BODY(fn, member, ctype, check_expr, check_desc) \
void g_value_set_##fn(GValue *value, ctype x) \
{ \
	if (!value) { \
		g_warning("g_value_set_" #fn ": value is NULL"); \
		return; \
	} \
	if (!(check_expr)) { \
		g_warning("g_value_set_" #fn ": value does not hold %s", check_desc); \
		return; \
	} \
	value->data[0].member = x; \
} \
ctype g_value_get_##fn(const GValue *value) \
{ \
	if (!value) { \
		g_warning("g_value_get_" #fn ": value is NULL"); \
		return 0; \
	} \
	if (!(check_expr)) { \
		g_warning("g_value_get_" #fn ": value does not hold %s", check_desc); \
		return 0; \
	} \
	return value->data[0].member; \
}

#define DTK_TYPE_IS(fund) (value && value->g_type && g_type_fundamental(value->g_type) == (fund))

DTK_SCALAR_BODY(boolean, v_int, gboolean, DTK_TYPE_IS(G_TYPE_BOOLEAN), "G_TYPE_BOOLEAN")
DTK_SCALAR_BODY(char, v_int, gchar, DTK_TYPE_IS(G_TYPE_CHAR), "G_TYPE_CHAR")
DTK_SCALAR_BODY(uchar, v_uint, guchar, DTK_TYPE_IS(G_TYPE_UCHAR), "G_TYPE_UCHAR")
DTK_SCALAR_BODY(schar, v_int, gint8, DTK_TYPE_IS(G_TYPE_CHAR), "G_TYPE_CHAR")
DTK_SCALAR_BODY(long, v_long, glong, DTK_TYPE_IS(G_TYPE_LONG), "G_TYPE_LONG")
DTK_SCALAR_BODY(ulong, v_ulong, gulong, DTK_TYPE_IS(G_TYPE_ULONG), "G_TYPE_ULONG")
DTK_SCALAR_BODY(int64, v_int64, gint64, DTK_TYPE_IS(G_TYPE_INT64), "G_TYPE_INT64")
DTK_SCALAR_BODY(uint64, v_uint64, guint64, DTK_TYPE_IS(G_TYPE_UINT64), "G_TYPE_UINT64")
DTK_SCALAR_BODY(float, v_float, gfloat, DTK_TYPE_IS(G_TYPE_FLOAT), "G_TYPE_FLOAT")
DTK_SCALAR_BODY(double, v_double, gdouble, DTK_TYPE_IS(G_TYPE_DOUBLE), "G_TYPE_DOUBLE")

void g_value_set_int(GValue *value, gint x)
{
	if (!value) {
		g_warning("g_value_set_int: value is NULL");
		return;
	}
	if (!dtk_value_holds_intlike(value)) {
		g_warning("g_value_set_int: value does not hold G_TYPE_INT/G_TYPE_ENUM");
		return;
	}
	value->data[0].v_int = x;
}

gint g_value_get_int(const GValue *value)
{
	if (!value) {
		g_warning("g_value_get_int: value is NULL");
		return 0;
	}
	if (!dtk_value_holds_intlike(value)) {
		g_warning("g_value_get_int: value does not hold G_TYPE_INT/G_TYPE_ENUM");
		return 0;
	}
	return value->data[0].v_int;
}

void g_value_set_uint(GValue *value, guint x)
{
	if (!value) {
		g_warning("g_value_set_uint: value is NULL");
		return;
	}
	if (!dtk_value_holds_uintlike(value)) {
		g_warning("g_value_set_uint: value does not hold G_TYPE_UINT/G_TYPE_FLAGS");
		return;
	}
	value->data[0].v_uint = x;
}

guint g_value_get_uint(const GValue *value)
{
	if (!value) {
		g_warning("g_value_get_uint: value is NULL");
		return 0;
	}
	if (!dtk_value_holds_uintlike(value)) {
		g_warning("g_value_get_uint: value does not hold G_TYPE_UINT/G_TYPE_FLAGS");
		return 0;
	}
	return value->data[0].v_uint;
}

void g_value_set_enum(GValue *value, gint v_enum)
{
	g_value_set_int(value, v_enum);
}

gint g_value_get_enum(const GValue *value)
{
	return g_value_get_int(value);
}

void g_value_set_flags(GValue *value, guint v_flags)
{
	g_value_set_uint(value, v_flags);
}

guint g_value_get_flags(const GValue *value)
{
	return g_value_get_uint(value);
}

static gboolean dtk_value_set_valid(GValue *value, gboolean holds, const char *fn)
{
	if (!value) {
		g_warning("%s: value is NULL", fn);
		return FALSE;
	}
	if (!holds) {
		g_warning("%s: value type mismatch", fn);
		return FALSE;
	}
	return TRUE;
}

void g_value_set_string(GValue *value, const gchar *v_string)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_string(value), G_STRFUNC))
		return;
	gchar *copy = g_strdup(v_string);
	dtk_value_release(value);
	value->data[0].v_pointer = copy;
	value->data[1].v_uint = 0;
}

void g_value_set_static_string(GValue *value, const gchar *v_string)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_string(value), G_STRFUNC))
		return;
	if (value->data[0].v_pointer == v_string && v_string &&
	    !(value->data[1].v_uint & DTK_VALUE_NOCOPY)) {
		/* Same pointer already owned; keep ownership to avoid freeing
		 * data the caller now treats as static. */
		return;
	}
	dtk_value_release(value);
	value->data[0].v_pointer = (gpointer)v_string;
	value->data[1].v_uint = DTK_VALUE_NOCOPY;
}

void g_value_take_string(GValue *value, gchar *v_string)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_string(value), G_STRFUNC))
		return;
	gchar *old = value->data[0].v_pointer;
	gboolean nocopy = (value->data[1].v_uint & DTK_VALUE_NOCOPY) != 0;
	value->data[0].v_pointer = v_string;
	value->data[1].v_uint = 0;
	if (old && !nocopy)
		g_free(old);
}

const gchar *g_value_get_string(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_string(value), G_STRFUNC))
		return NULL;
	return value->data[0].v_pointer;
}

gchar *g_value_dup_string(const GValue *value)
{
	const gchar *s = g_value_get_string(value);
	return s ? g_strdup(s) : NULL;
}

void g_value_set_pointer(GValue *value, gpointer v_pointer)
{
	if (!dtk_value_set_valid(value, value && value->g_type &&
				 g_type_fundamental(value->g_type) == G_TYPE_POINTER,
				 G_STRFUNC))
		return;
	value->data[0].v_pointer = v_pointer;
}

gpointer g_value_get_pointer(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, value && value->g_type &&
				 g_type_fundamental(value->g_type) == G_TYPE_POINTER,
				 G_STRFUNC))
		return NULL;
	return value->data[0].v_pointer;
}

gboolean g_value_fits_pointer(const GValue *value)
{
	if (!value || !value->g_type)
		return FALSE;
	GType f = g_type_fundamental(value->g_type);
	return f == G_TYPE_POINTER || f == G_TYPE_OBJECT || f == G_TYPE_INTERFACE ||
	       f == G_TYPE_BOXED || f == G_TYPE_STRING || f == G_TYPE_PARAM ||
	       f == G_TYPE_VARIANT || g_type_is_a(value->g_type, G_TYPE_GTYPE);
}

gpointer g_value_peek_pointer(const GValue *value)
{
	if (!value)
		return NULL;
	const GTypeValueTable *custom = dtk_custom_value_table(value->g_type);
	if (custom && custom->value_peek_pointer)
		return custom->value_peek_pointer(value);
	return value->data[0].v_pointer;
}

gchar *g_strdup_value_contents(const GValue *value)
{
	if (!value || !value->g_type)
		return g_strdup("(invalid)");
	GType f = g_type_fundamental(value->g_type);
	switch (f) {
	case G_TYPE_STRING: {
		const gchar *s = g_value_get_string(value);
		if (!s)
			return g_strdup("(null)");
		gchar *escaped = g_strescape(s, NULL);
		gchar *res = g_strdup_printf("\"%s\"", escaped);
		g_free(escaped);
		return res;
	}
	case G_TYPE_BOOLEAN:
		return g_strdup(g_value_get_boolean(value) ? "TRUE" : "FALSE");
	case G_TYPE_INT:
	case G_TYPE_ENUM:
		return g_strdup_printf("%d", g_value_get_int(value));
	case G_TYPE_UINT:
	case G_TYPE_FLAGS:
		return g_strdup_printf("%u", g_value_get_uint(value));
	case G_TYPE_CHAR:
		return g_strdup_printf("%d", (gint)g_value_get_schar(value));
	case G_TYPE_UCHAR:
		return g_strdup_printf("%u", (guint)g_value_get_uchar(value));
	case G_TYPE_LONG:
		return g_strdup_printf("%ld", g_value_get_long(value));
	case G_TYPE_ULONG:
		return g_strdup_printf("%lu", g_value_get_ulong(value));
	case G_TYPE_INT64:
		return g_strdup_printf("%" G_GINT64_FORMAT, g_value_get_int64(value));
	case G_TYPE_UINT64:
		return g_strdup_printf("%" G_GUINT64_FORMAT, g_value_get_uint64(value));
	case G_TYPE_FLOAT:
		return g_strdup_printf("%g", (gdouble)g_value_get_float(value));
	case G_TYPE_DOUBLE:
		return g_strdup_printf("%g", g_value_get_double(value));
	case G_TYPE_POINTER:
		return g_strdup_printf("%p", g_value_get_pointer(value));
	default:
		if (g_type_is_a(value->g_type, G_TYPE_OBJECT)) {
			GObject *obj = g_value_get_object(value);
			return g_strdup_printf("((%s*) %p)", obj ? G_OBJECT_TYPE_NAME(obj) : "GObject",
					       (void *)obj);
		}
		return g_strdup_printf("(%s)", g_type_name(value->g_type));
	}
}

static gboolean dtk_value_holds_gtype(const GValue *value)
{
	return value && value->g_type && g_type_is_a(value->g_type, G_TYPE_GTYPE);
}

void g_value_set_gtype(GValue *value, GType v_gtype)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_gtype(value), G_STRFUNC))
		return;
	value->data[0].v_pointer = GTYPE_TO_POINTER(v_gtype);
}

GType g_value_get_gtype(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_gtype(value), G_STRFUNC))
		return 0;
	return GPOINTER_TO_TYPE(value->data[0].v_pointer);
}

static gboolean dtk_value_holds_variant(const GValue *value)
{
	return value && value->g_type &&
	       g_type_fundamental(value->g_type) == G_TYPE_VARIANT;
}

void g_value_set_variant(GValue *value, GVariant *variant)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_variant(value), G_STRFUNC))
		return;
	GVariant *ref = variant ? g_variant_ref_sink(variant) : NULL;
	dtk_value_release(value);
	value->data[0].v_pointer = ref;
	value->data[1].v_uint = 0;
}

void g_value_take_variant(GValue *value, GVariant *variant)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_variant(value), G_STRFUNC))
		return;
	if (variant && g_variant_is_floating(variant))
		g_variant_ref_sink(variant);
	dtk_value_release(value);
	value->data[0].v_pointer = variant;
	value->data[1].v_uint = 0;
}

GVariant *g_value_get_variant(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_variant(value), G_STRFUNC))
		return NULL;
	return value->data[0].v_pointer;
}

GVariant *g_value_dup_variant(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_variant(value), G_STRFUNC))
		return NULL;
	GVariant *variant = value->data[0].v_pointer;
	return variant ? g_variant_ref_sink(variant) : NULL;
}

void g_value_set_object(GValue *value, gpointer v_object)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_object(value), G_STRFUNC))
		return;
	if (v_object) {
		if (!G_IS_OBJECT(v_object)) {
			g_warning("g_value_set_object: argument is not a GObject");
			return;
		}
		g_object_ref(v_object);
	}
	dtk_value_release(value);
	value->data[0].v_pointer = v_object;
	value->data[1].v_uint = 0;
}

void g_value_take_object(GValue *value, gpointer v_object)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_object(value), G_STRFUNC))
		return;
	if (v_object && !G_IS_OBJECT(v_object)) {
		g_warning("g_value_take_object: argument is not a GObject");
		return;
	}
	dtk_value_release(value);
	value->data[0].v_pointer = v_object;
	value->data[1].v_uint = 0;
}

void g_value_set_object_take_ownership(GValue *value, gpointer v_object)
{
	g_value_take_object(value, v_object);
}

gpointer g_value_get_object(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_object(value), G_STRFUNC))
		return NULL;
	return value->data[0].v_pointer;
}

gpointer g_value_dup_object(const GValue *value)
{
	gpointer obj = g_value_get_object(value);
	return obj ? g_object_ref(obj) : NULL;
}

void g_value_set_boxed(GValue *value, gconstpointer v_boxed)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_boxed(value), G_STRFUNC))
		return;
	GType f = g_type_fundamental(value->g_type);
	if (f == G_TYPE_VARIANT) {
		gpointer ref = v_boxed ? g_variant_ref((GVariant *)v_boxed) : NULL;
		dtk_value_release(value);
		value->data[0].v_pointer = ref;
		value->data[1].v_uint = 0;
		return;
	}
	DTKTypeNode *node = dtk_type_node(value->g_type);
	if (v_boxed && node && node->boxed_copy) {
		gpointer copy = node->boxed_copy((gpointer)v_boxed);
		dtk_value_release(value);
		value->data[0].v_pointer = copy;
		value->data[1].v_uint = 0;
		return;
	}
	if (v_boxed == value->data[0].v_pointer) {
		/* Avoid releasing the same pointer we are about to store. */
		value->data[1].v_uint = 0;
		return;
	}
	dtk_value_release(value);
	value->data[0].v_pointer = (gpointer)v_boxed;
	value->data[1].v_uint = 0;
}

void g_value_set_static_boxed(GValue *value, gconstpointer v_boxed)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_boxed(value), G_STRFUNC))
		return;
	if (v_boxed && v_boxed == value->data[0].v_pointer) {
		value->data[1].v_uint = DTK_VALUE_NOCOPY;
		return;
	}
	dtk_value_release(value);
	value->data[0].v_pointer = (gpointer)v_boxed;
	value->data[1].v_uint = DTK_VALUE_NOCOPY;
}

void g_value_take_boxed(GValue *value, gconstpointer v_boxed)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_boxed(value), G_STRFUNC))
		return;
	dtk_value_release(value);
	value->data[0].v_pointer = (gpointer)v_boxed;
	value->data[1].v_uint = 0;
}

void g_value_set_boxed_take_ownership(GValue *value, gconstpointer v_boxed)
{
	g_value_take_boxed(value, v_boxed);
}

gpointer g_value_get_boxed(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_boxed(value), G_STRFUNC))
		return NULL;
	return value->data[0].v_pointer;
}

gpointer g_value_dup_boxed(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_boxed(value), G_STRFUNC))
		return NULL;
	gpointer p = value->data[0].v_pointer;
	if (!p)
		return NULL;
	GType f = g_type_fundamental(value->g_type);
	if (f == G_TYPE_VARIANT)
		return g_variant_ref((GVariant *)p);
	DTKTypeNode *node = dtk_type_node(value->g_type);
	if (node && node->boxed_copy)
		return node->boxed_copy(p);
	return p;
}

void g_value_set_param(GValue *value, GParamSpec *param)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_param(value), G_STRFUNC))
		return;
	if (param)
		g_param_spec_ref(param);
	dtk_value_release(value);
	value->data[0].v_pointer = param;
	value->data[1].v_uint = 0;
}

void g_value_take_param(GValue *value, GParamSpec *param)
{
	if (!dtk_value_set_valid(value, dtk_value_holds_param(value), G_STRFUNC))
		return;
	dtk_value_release(value);
	value->data[0].v_pointer = param;
	value->data[1].v_uint = 0;
}

GParamSpec *g_value_get_param(const GValue *value)
{
	if (!dtk_value_set_valid((GValue *)value, dtk_value_holds_param(value), G_STRFUNC))
		return NULL;
	return value->data[0].v_pointer;
}

GParamSpec *g_value_dup_param(const GValue *value)
{
	GParamSpec *p = g_value_get_param(value);
	return p ? g_param_spec_ref(p) : NULL;
}

/* ------------------------------------------------------------------ */
/* GParamSpec                                                          */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* GParamSpec type registry                                            */
/* ------------------------------------------------------------------ */

GType *g_param_spec_types;
static pthread_once_t dtk_param_types_once = PTHREAD_ONCE_INIT;
static gboolean dtk_param_types_in_progress;

typedef struct DTKParamTypeReg {
	GType type;
	GParamSpecTypeInfo info;
	struct DTKParamTypeReg *next;
} DTKParamTypeReg;

static pthread_mutex_t dtk_param_reg_lock = PTHREAD_MUTEX_INITIALIZER;
static DTKParamTypeReg *dtk_param_regs;
static GType dtk_param_type_values[23];

static void dtk_param_type_class_init(gpointer klass, gpointer class_data)
{
	GParamSpecClass *pclass = klass;
	GType value_type = (GType)(guintptr)class_data;
	pclass->value_type = value_type;
}

static void dtk_param_type_instance_init(GTypeInstance *instance, gpointer klass)
{
	GType type = G_TYPE_FROM_CLASS((GTypeClass *)klass);
	GParamSpecTypeInfo *info = NULL;
	pthread_mutex_lock(&dtk_param_reg_lock);
	for (DTKParamTypeReg *r = dtk_param_regs; r; r = r->next)
		if (r->type == type) {
			info = &r->info;
			break;
		}
	pthread_mutex_unlock(&dtk_param_reg_lock);
	if (info && info->instance_init)
		info->instance_init((GParamSpec *)instance);
}

static GType dtk_register_param_type(const gchar *name, guint instance_size, GType value_type)
{
	GType existing = g_type_from_name(name);
	if (existing)
		return existing;
	GTypeInfo info;
	memset(&info, 0, sizeof(info));
	info.class_size = sizeof(GParamSpecClass);
	info.class_init = dtk_param_type_class_init;
	info.class_data = (gpointer)(guintptr)value_type;
	info.instance_size = (guint16)instance_size;
	info.instance_init = dtk_param_type_instance_init;
	return g_type_register_static(G_TYPE_PARAM, name, &info, 0);
}

static void dtk_param_spec_types_init(void)
{
	if (dtk_param_types_in_progress)
		return;
	dtk_param_types_in_progress = TRUE;
	g_param_spec_types = g_new0(GType, 23);
	struct {
		const char *name;
		guint size;
		GType value_type;
	} defs[23] = {
		{ "GParamChar", sizeof(GParamSpecInt), G_TYPE_CHAR },
		{ "GParamUChar", sizeof(GParamSpecUInt), G_TYPE_UCHAR },
		{ "GParamBoolean", sizeof(GParamSpecBoolean), G_TYPE_BOOLEAN },
		{ "GParamInt", sizeof(GParamSpecInt), G_TYPE_INT },
		{ "GParamUInt", sizeof(GParamSpecUInt), G_TYPE_UINT },
		{ "GParamLong", sizeof(GParamSpecLong), G_TYPE_LONG },
		{ "GParamULong", sizeof(GParamSpecULong), G_TYPE_ULONG },
		{ "GParamInt64", sizeof(GParamSpecInt64), G_TYPE_INT64 },
		{ "GParamUInt64", sizeof(GParamSpecUInt64), G_TYPE_UINT64 },
		{ "GParamUnichar", sizeof(GParamSpecUnichar), G_TYPE_UINT },
		{ "GParamEnum", sizeof(GParamSpecEnum), G_TYPE_ENUM },
		{ "GParamFlags", sizeof(GParamSpecFlags), G_TYPE_FLAGS },
		{ "GParamFloat", sizeof(GParamSpecFloat), G_TYPE_FLOAT },
		{ "GParamDouble", sizeof(GParamSpecDouble), G_TYPE_DOUBLE },
		{ "GParamString", sizeof(GParamSpecString), G_TYPE_STRING },
		{ "GParamParam", sizeof(GParamSpecParam), G_TYPE_PARAM },
		{ "GParamBoxed", sizeof(GParamSpecBoxed), G_TYPE_BOXED },
		{ "GParamPointer", sizeof(GParamSpecPointer), G_TYPE_POINTER },
		{ "GParamValueArray", sizeof(GParamSpec), G_TYPE_POINTER },
		{ "GParamObject", sizeof(GParamSpecObject), G_TYPE_OBJECT },
		{ "GParamOverride", sizeof(GParamSpec), G_TYPE_NONE },
		{ "GParamGType", sizeof(GParamSpecGType), G_TYPE_GTYPE },
		{ "GParamVariant", sizeof(GParamSpecVariant), G_TYPE_VARIANT },
	};
	for (guint i = 0; i < 23; i++)
		g_param_spec_types[i] = dtk_register_param_type(defs[i].name, defs[i].size,
								defs[i].value_type);
	for (guint i = 0; i < 23; i++)
		dtk_param_type_values[i] = g_param_spec_types[i];
	dtk_param_types_in_progress = FALSE;
}

static void dtk_param_types_ensure(void)
{
	pthread_once(&dtk_param_types_once, dtk_param_spec_types_init);
}

__attribute__((constructor)) static void dtk_param_types_ctor(void)
{
	dtk_param_types_ensure();
}

GType g_param_type_register_static(const gchar *name, const GParamSpecTypeInfo *pspec_info)
{
	dtk_param_types_ensure();
	if (!name || !pspec_info)
		return 0;
	if (g_type_from_name(name))
		return 0;
	DTKParamTypeReg *reg = g_new0(DTKParamTypeReg, 1);
	reg->info = *pspec_info;
	GTypeInfo info;
	memset(&info, 0, sizeof(info));
	info.class_size = sizeof(GParamSpecClass);
	info.class_init = dtk_param_type_class_init;
	info.class_data = (gpointer)(guintptr)pspec_info->value_type;
	info.instance_size = pspec_info->instance_size < sizeof(GParamSpec) ?
		sizeof(GParamSpec) : pspec_info->instance_size;
	info.instance_init = dtk_param_type_instance_init;
	GType type = g_type_register_static(G_TYPE_PARAM, name, &info, 0);
	if (!type) {
		g_free(reg);
		return 0;
	}
	GParamSpecClass *pclass = g_type_class_ref(type);
	pclass->value_type = pspec_info->value_type;
	pclass->finalize = pspec_info->finalize;
	pclass->value_set_default = pspec_info->value_set_default;
	pclass->value_validate = pspec_info->value_validate;
	pclass->values_cmp = pspec_info->values_cmp;
	g_type_class_unref(pclass);
	reg->type = type;
	pthread_mutex_lock(&dtk_param_reg_lock);
	reg->next = dtk_param_regs;
	dtk_param_regs = reg;
	pthread_mutex_unlock(&dtk_param_reg_lock);
	return type;
}

static GType dtk_param_type_for_value_type(GType value_type)
{
	if (!value_type)
		return G_TYPE_PARAM_POINTER;
	if (value_type == G_TYPE_GTYPE)
		return G_TYPE_PARAM_GTYPE;
	switch (g_type_fundamental(value_type)) {
	case G_TYPE_CHAR: return G_TYPE_PARAM_CHAR;
	case G_TYPE_UCHAR: return G_TYPE_PARAM_UCHAR;
	case G_TYPE_BOOLEAN: return G_TYPE_PARAM_BOOLEAN;
	case G_TYPE_INT: return G_TYPE_PARAM_INT;
	case G_TYPE_UINT: return G_TYPE_PARAM_UINT;
	case G_TYPE_LONG: return G_TYPE_PARAM_LONG;
	case G_TYPE_ULONG: return G_TYPE_PARAM_ULONG;
	case G_TYPE_INT64: return G_TYPE_PARAM_INT64;
	case G_TYPE_UINT64: return G_TYPE_PARAM_UINT64;
	case G_TYPE_ENUM: return G_TYPE_PARAM_ENUM;
	case G_TYPE_FLAGS: return G_TYPE_PARAM_FLAGS;
	case G_TYPE_FLOAT: return G_TYPE_PARAM_FLOAT;
	case G_TYPE_DOUBLE: return G_TYPE_PARAM_DOUBLE;
	case G_TYPE_STRING: return G_TYPE_PARAM_STRING;
	case G_TYPE_PARAM: return G_TYPE_PARAM_PARAM;
	case G_TYPE_BOXED: return G_TYPE_PARAM_BOXED;
	case G_TYPE_POINTER: return G_TYPE_PARAM_POINTER;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE: return G_TYPE_PARAM_OBJECT;
	case G_TYPE_VARIANT: return G_TYPE_PARAM_VARIANT;
	default: return G_TYPE_PARAM_POINTER;
	}
}

gboolean g_param_spec_is_valid_name(const gchar *name)
{
	const gchar *p;
	if (!name || !*name)
		return FALSE;
	if (!((name[0] >= 'A' && name[0] <= 'Z') ||
	      (name[0] >= 'a' && name[0] <= 'z')))
		return FALSE;
	for (p = name; *p; p++) {
		const gchar c = *p;
		if (c != '-' && c != '_' &&
		    !(c >= '0' && c <= '9') &&
		    !(c >= 'A' && c <= 'Z') &&
		    !(c >= 'a' && c <= 'z'))
			return FALSE;
	}
	return TRUE;
}

gpointer g_param_spec_internal(GType param_type, const gchar *name, const gchar *nick,
			       const gchar *blurb, GParamFlags flags)
{
	dtk_param_types_ensure();
	if (!param_type || param_type == G_TYPE_PARAM ||
	    g_type_fundamental(param_type) != G_TYPE_PARAM || !name) {
		g_warning("g_param_spec_internal: invalid param type or name");
		return NULL;
	}
	GParamSpecClass *pclass = g_type_class_ref(param_type);
	if (!pclass)
		return NULL;
	GType value_type = pclass->value_type;
	g_type_class_unref(pclass);
	GParamSpec *pspec = (GParamSpec *)(void *)g_type_create_instance(param_type);
	if (!pspec)
		return NULL;
	pspec->name = g_intern_string(name);
	pspec->flags = flags;
	pspec->value_type = value_type;
	pspec->owner_type = 0;
	pspec->_nick = g_strdup(nick ? nick : (name ? name : ""));
	pspec->_blurb = g_strdup(blurb ? blurb : "");
	pspec->_default_value = NULL;
	pspec->_ref_count = 1;
	pspec->_floating = TRUE;
	pspec->_installed = FALSE;
	pspec->_qdata = NULL;
	return pspec;
}

typedef struct DTKParamQData {
	GQuark quark;
	gpointer data;
	GDestroyNotify destroy;
	struct DTKParamQData *next;
} DTKParamQData;

gpointer g_param_spec_get_qdata(GParamSpec *pspec, GQuark quark)
{
	if (!pspec)
		return NULL;
	DTKParamQData *q = pspec->_qdata;
	for (; q; q = q->next)
		if (q->quark == quark)
			return q->data;
	return NULL;
}

void g_param_spec_set_qdata(GParamSpec *pspec, GQuark quark, gpointer data)
{
	if (!pspec)
		return;
	for (DTKParamQData *q = pspec->_qdata; q; q = q->next)
		if (q->quark == quark) {
			q->data = data;
			q->destroy = NULL;
			return;
		}
	DTKParamQData *q = g_new0(DTKParamQData, 1);
	q->quark = quark;
	q->data = data;
	q->next = pspec->_qdata;
	pspec->_qdata = q;
}

void g_param_spec_set_qdata_full(GParamSpec *pspec, GQuark quark, gpointer data,
				 GDestroyNotify destroy)
{
	if (!pspec)
		return;
	if (destroy)
		destroy(data);
	for (DTKParamQData *q = pspec->_qdata; q; q = q->next)
		if (q->quark == quark) {
			q->data = data;
			q->destroy = destroy;
			return;
		}
	DTKParamQData *q = g_new0(DTKParamQData, 1);
	q->quark = quark;
	q->data = data;
	q->destroy = destroy;
	q->next = pspec->_qdata;
	pspec->_qdata = q;
}

gpointer g_param_spec_steal_qdata(GParamSpec *pspec, GQuark quark)
{
	if (!pspec)
		return NULL;
	DTKParamQData **pp = (DTKParamQData **)&pspec->_qdata;
	while (*pp) {
		if ((*pp)->quark == quark) {
			DTKParamQData *q = *pp;
			*pp = q->next;
			gpointer data = q->data;
			g_free(q);
			return data;
		}
		pp = &(*pp)->next;
	}
	return NULL;
}

static void dtk_pspec_ensure_default(GParamSpec *pspec)
{
	if (!pspec || pspec->_default_value)
		return;
	GValue *v = g_new0(GValue, 1);
	g_value_init(v, pspec->value_type);
	/* Call the concrete class's value_set_default if available. */
	if (pspec->g_type_instance.g_class) {
		GType ptype = G_TYPE_FROM_INSTANCE(&pspec->g_type_instance);
		GParamSpecClass *pc = g_type_class_peek(ptype);
		if (pc && pc->value_set_default)
			pc->value_set_default(pspec, v);
	}
	pspec->_default_value = v;
}

static GParamSpec *dtk_pspec_alloc(gsize size, GType value_type, const gchar *name,
				   const gchar *nick, const gchar *blurb, GParamFlags flags)
{
	(void)size;
	dtk_param_types_ensure();
	GType param_type = dtk_param_type_for_value_type(value_type);
	if (value_type == G_TYPE_NONE)
		param_type = G_TYPE_PARAM_OVERRIDE;
	GTypeInstance *inst = g_type_create_instance(param_type);
	if (!inst)
		return NULL;
	GParamSpec *pspec = (GParamSpec *)(void *)inst;
	pspec->name = g_intern_string(name ? name : "");
	pspec->flags = flags;
	pspec->value_type = value_type;
	pspec->owner_type = 0;
	pspec->_nick = g_strdup(nick ? nick : (name ? name : ""));
	pspec->_blurb = g_strdup(blurb ? blurb : "");
	pspec->_ref_count = 1;
	pspec->_floating = TRUE;
	pspec->_installed = FALSE;
	pspec->_qdata = NULL;
	pspec->_default_value = g_new0(GValue, 1);
	return pspec;
}

static void dtk_pspec_setup_default(GParamSpec *pspec)
{
	g_value_init((GValue *)pspec->_default_value, pspec->value_type);
}

GParamSpec *g_param_spec_boolean(const gchar *name, const gchar *nick, const gchar *blurb,
				 gboolean default_value, GParamFlags flags)
{
	GParamSpecBoolean *p = (GParamSpecBoolean *)dtk_pspec_alloc(sizeof(*p), G_TYPE_BOOLEAN,
								    name, nick, blurb, flags);
	p->default_value = default_value ? TRUE : FALSE;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_boolean((GValue *)p->parent_instance._default_value, p->default_value);
	return &p->parent_instance;
}

#define DTK_PSPEC_ENUM(N, T, ST, FT, GET, SET) \
GParamSpec *g_param_spec_##N(const gchar *name, const gchar *nick, const gchar *blurb, \
			     T minimum, T maximum, T default_value, GParamFlags flags) \
{ \
	ST *p = (ST *)dtk_pspec_alloc(sizeof(*p), FT, name, nick, blurb, flags); \
	if (minimum > maximum) { \
		T tmp = minimum; minimum = maximum; maximum = tmp; \
	} \
	if (default_value < minimum) default_value = minimum; \
	if (default_value > maximum) default_value = maximum; \
	p->minimum = minimum; p->maximum = maximum; p->default_value = default_value; \
	dtk_pspec_setup_default(&p->parent_instance); \
	g_value_##SET((GValue *)p->parent_instance._default_value, default_value); \
	return &p->parent_instance; \
}

DTK_PSPEC_ENUM(int, gint, GParamSpecInt, G_TYPE_INT, get_int, set_int)
DTK_PSPEC_ENUM(uint, guint, GParamSpecUInt, G_TYPE_UINT, get_uint, set_uint)
DTK_PSPEC_ENUM(long, glong, GParamSpecLong, G_TYPE_LONG, get_long, set_long)
DTK_PSPEC_ENUM(ulong, gulong, GParamSpecULong, G_TYPE_ULONG, get_ulong, set_ulong)
DTK_PSPEC_ENUM(int64, gint64, GParamSpecInt64, G_TYPE_INT64, get_int64, set_int64)
DTK_PSPEC_ENUM(uint64, guint64, GParamSpecUInt64, G_TYPE_UINT64, get_uint64, set_uint64)

GParamSpec *g_param_spec_char(const gchar *name, const gchar *nick, const gchar *blurb,
			      gint8 minimum, gint8 maximum, gint8 default_value,
			      GParamFlags flags)
{
	GParamSpecInt *p = (GParamSpecInt *)dtk_pspec_alloc(sizeof(GParamSpecInt), G_TYPE_CHAR,
							    name, nick, blurb, flags);
	if (minimum > maximum) {
		gint8 tmp = minimum;
		minimum = maximum;
		maximum = tmp;
	}
	if (default_value < minimum) default_value = minimum;
	if (default_value > maximum) default_value = maximum;
	p->minimum = minimum;
	p->maximum = maximum;
	p->default_value = default_value;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_char((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_uchar(const gchar *name, const gchar *nick, const gchar *blurb,
			       guint8 minimum, guint8 maximum, guint8 default_value,
			       GParamFlags flags)
{
	GParamSpecUInt *p = (GParamSpecUInt *)dtk_pspec_alloc(sizeof(GParamSpecUInt), G_TYPE_UCHAR,
							      name, nick, blurb, flags);
	if (minimum > maximum) {
		guint8 tmp = minimum;
		minimum = maximum;
		maximum = tmp;
	}
	if (default_value < minimum) default_value = minimum;
	if (default_value > maximum) default_value = maximum;
	p->minimum = minimum;
	p->maximum = maximum;
	p->default_value = default_value;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_uchar((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_unichar(const gchar *name, const gchar *nick, const gchar *blurb,
				gunichar default_value, GParamFlags flags)
{
	GParamSpecUnichar *p = (GParamSpecUnichar *)dtk_pspec_alloc(sizeof(*p), G_TYPE_UINT,
								    name, nick, blurb, flags);
	if (p) {
		GTypeClass *klass = g_type_class_ref(G_TYPE_PARAM_UNICHAR);
		if (klass) {
			p->parent_instance.g_type_instance.g_class = klass;
		}
	}
	p->default_value = default_value;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_uint((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_float(const gchar *name, const gchar *nick, const gchar *blurb,
			       gfloat minimum, gfloat maximum, gfloat default_value,
			       GParamFlags flags)
{
	GParamSpecFloat *p = (GParamSpecFloat *)dtk_pspec_alloc(sizeof(*p), G_TYPE_FLOAT, name,
								nick, blurb, flags);
	if (minimum > maximum) {
		gfloat tmp = minimum;
		minimum = maximum;
		maximum = tmp;
	}
	if (default_value < minimum) default_value = minimum;
	if (default_value > maximum) default_value = maximum;
	p->minimum = minimum;
	p->maximum = maximum;
	p->default_value = default_value;
	p->epsilon = 1e-30f;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_float((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_double(const gchar *name, const gchar *nick, const gchar *blurb,
				gdouble minimum, gdouble maximum, gdouble default_value,
				GParamFlags flags)
{
	GParamSpecDouble *p = (GParamSpecDouble *)dtk_pspec_alloc(sizeof(*p), G_TYPE_DOUBLE,
								  name, nick, blurb, flags);
	if (minimum > maximum) {
		gdouble tmp = minimum;
		minimum = maximum;
		maximum = tmp;
	}
	if (default_value < minimum) default_value = minimum;
	if (default_value > maximum) default_value = maximum;
	p->minimum = minimum;
	p->maximum = maximum;
	p->default_value = default_value;
	p->epsilon = 1e-30;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_double((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_string(const gchar *name, const gchar *nick, const gchar *blurb,
				const gchar *default_value, GParamFlags flags)
{
	GParamSpecString *p = (GParamSpecString *)dtk_pspec_alloc(sizeof(*p), G_TYPE_STRING,
								  name, nick, blurb, flags);
	p->default_value = g_strdup(default_value);
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_string((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_object(const gchar *name, const gchar *nick, const gchar *blurb,
				GType object_type, GParamFlags flags)
{
	GParamSpecObject *p = (GParamSpecObject *)dtk_pspec_alloc(sizeof(*p), object_type, name,
								  nick, blurb, flags);
	p->object_type = object_type;
	dtk_pspec_setup_default(&p->parent_instance);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_pointer(const gchar *name, const gchar *nick, const gchar *blurb,
				 GParamFlags flags)
{
	GParamSpecPointer *p = (GParamSpecPointer *)dtk_pspec_alloc(sizeof(*p), G_TYPE_POINTER,
								    name, nick, blurb, flags);
	dtk_pspec_setup_default(&p->parent_instance);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_boxed(const gchar *name, const gchar *nick, const gchar *blurb,
			       GType boxed_type, GParamFlags flags)
{
	GParamSpecBoxed *p = (GParamSpecBoxed *)dtk_pspec_alloc(sizeof(*p), boxed_type, name,
								nick, blurb, flags);
	dtk_pspec_setup_default(&p->parent_instance);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_param(const gchar *name, const gchar *nick, const gchar *blurb,
			       GType param_type, GParamFlags flags)
{
	GParamSpecParam *p = (GParamSpecParam *)dtk_pspec_alloc(sizeof(*p), param_type, name,
								nick, blurb, flags);
	dtk_pspec_setup_default(&p->parent_instance);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_gtype(const gchar *name, const gchar *nick, const gchar *blurb,
			       GType is_a_type, GParamFlags flags)
{
	GParamSpecGType *p = (GParamSpecGType *)dtk_pspec_alloc(sizeof(*p), G_TYPE_GTYPE, name,
								nick, blurb, flags);
	if (p) {
		GTypeClass *klass = g_type_class_ref(G_TYPE_PARAM_GTYPE);
		if (klass)
			p->parent_instance.g_type_instance.g_class = klass;
	}
	p->is_a_type = is_a_type;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_gtype((GValue *)p->parent_instance._default_value, is_a_type);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_enum(const gchar *name, const gchar *nick, const gchar *blurb,
			      GType enum_type, gint default_value, GParamFlags flags)
{
	if (!enum_type || G_TYPE_FUNDAMENTAL(enum_type) != G_TYPE_ENUM) {
		g_warning("g_param_spec_enum: enum_type is not an enum");
		return NULL;
	}
	GEnumClass *ec = g_type_class_ref(enum_type);
	if (!ec || !g_enum_get_value(ec, default_value)) {
		g_warning("g_param_spec_enum: invalid default value %d for enum '%s'",
			  default_value, g_type_name(enum_type) ? g_type_name(enum_type) : "?");
		if (ec)
			g_type_class_unref(ec);
		return NULL;
	}
	GParamSpecEnum *p = (GParamSpecEnum *)dtk_pspec_alloc(sizeof(*p), enum_type, name, nick,
							      blurb, flags);
	p->enum_class = ec;
	p->default_value = default_value;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_enum((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_flags(const gchar *name, const gchar *nick, const gchar *blurb,
			       GType flags_type, guint default_value, GParamFlags flags)
{
	if (!flags_type || G_TYPE_FUNDAMENTAL(flags_type) != G_TYPE_FLAGS) {
		g_warning("g_param_spec_flags: flags_type is not a flags type");
		return NULL;
	}
	GFlagsClass *fc = g_type_class_ref(flags_type);
	if (!fc) {
		g_warning("g_param_spec_flags: failed to initialize flags class");
		return NULL;
	}
	GParamSpecFlags *p = (GParamSpecFlags *)dtk_pspec_alloc(sizeof(*p), flags_type, name,
								nick, blurb, flags);
	p->flags_class = fc;
	p->default_value = default_value;
	dtk_pspec_setup_default(&p->parent_instance);
	g_value_set_flags((GValue *)p->parent_instance._default_value, default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_variant(const gchar *name, const gchar *nick, const gchar *blurb,
				 const GVariantType *type, GVariant *default_value,
				 GParamFlags flags)
{
	GParamSpecVariant *p = (GParamSpecVariant *)dtk_pspec_alloc(sizeof(*p), G_TYPE_VARIANT,
								    name, nick, blurb, flags);
	p->type = type ? g_variant_type_copy(type) : NULL;
	p->default_value = default_value ? g_variant_ref_sink(default_value) : NULL;
	dtk_pspec_setup_default(&p->parent_instance);
	if (p->default_value)
		g_value_set_variant((GValue *)p->parent_instance._default_value, p->default_value);
	return &p->parent_instance;
}

GParamSpec *g_param_spec_ref(GParamSpec *pspec)
{
	if (!pspec)
		return NULL;
	gint old = __atomic_load_n(&pspec->_ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_param_spec_ref: ref_count <= 0");
			return pspec;
		}
		if (old == G_MAXINT) {
			g_warning("g_param_spec_ref: ref_count overflow");
			return pspec;
		}
		if (__atomic_compare_exchange_n(&pspec->_ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return pspec;
	}
}

void g_param_spec_sink(GParamSpec *pspec)
{
	if (!pspec)
		return;
	if (__atomic_load_n(&pspec->_ref_count, __ATOMIC_RELAXED) <= 0) {
		g_warning("g_param_spec_sink: ref_count <= 0");
		return;
	}
	__atomic_store_n(&pspec->_floating, FALSE, __ATOMIC_RELEASE);
}

GParamSpec *g_param_spec_ref_sink(GParamSpec *pspec)
{
	if (!pspec)
		return NULL;
	if (__atomic_load_n(&pspec->_ref_count, __ATOMIC_RELAXED) <= 0) {
		g_warning("g_param_spec_ref_sink: ref_count <= 0");
		return pspec;
	}
	if (__atomic_exchange_n(&pspec->_floating, FALSE, __ATOMIC_ACQ_REL))
		return pspec;
	return g_param_spec_ref(pspec);
}

void g_param_spec_unref(GParamSpec *pspec)
{
	if (!pspec)
		return;
	gint old = __atomic_load_n(&pspec->_ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_param_spec_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&pspec->_ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old != 1)
				return;
			break;
		}
	}
	GType ptype = G_TYPE_FROM_INSTANCE(&pspec->g_type_instance);
	GParamSpecClass *pclass = ptype ? g_type_class_peek(ptype) : NULL;
	if (pclass && pclass->finalize)
		pclass->finalize(pspec);
	if (pspec->value_type == G_TYPE_STRING) {
		GParamSpecString *sp = (GParamSpecString *)pspec;
		g_free(sp->default_value);
	}
	if (pspec->_default_value) {
		g_value_unset((GValue *)pspec->_default_value);
		g_free(pspec->_default_value);
	}
	while (pspec->_qdata) {
		DTKParamQData *q = pspec->_qdata;
		pspec->_qdata = q->next;
		if (q->destroy)
			q->destroy(q->data);
		g_free(q);
	}
	if (G_IS_PARAM_SPEC_VARIANT(pspec)) {
		GParamSpecVariant *vp = (GParamSpecVariant *)pspec;
		if (vp->type)
			g_variant_type_free(vp->type);
		if (vp->default_value)
			g_variant_unref(vp->default_value);
	} else if (G_IS_PARAM_SPEC_ENUM(pspec)) {
		GParamSpecEnum *ep = (GParamSpecEnum *)pspec;
		if (ep->enum_class)
			g_type_class_unref(ep->enum_class);
	} else if (G_IS_PARAM_SPEC_FLAGS(pspec)) {
		GParamSpecFlags *fp = (GParamSpecFlags *)pspec;
		if (fp->flags_class)
			g_type_class_unref(fp->flags_class);
	}
	g_free(pspec->_nick);
	g_free(pspec->_blurb);
	if (ptype)
		g_type_free_instance((GTypeInstance *)pspec);
	else
		g_free(pspec);
}

const gchar *g_param_spec_get_name(GParamSpec *pspec)
{
	return pspec ? pspec->name : NULL;
}

const gchar *g_param_spec_get_nick(GParamSpec *pspec)
{
	return pspec ? pspec->_nick : NULL;
}

const gchar *g_param_spec_get_blurb(GParamSpec *pspec)
{
	return pspec ? pspec->_blurb : NULL;
}

GParamFlags g_param_spec_get_flags(GParamSpec *pspec)
{
	return pspec ? pspec->flags : 0;
}

GType g_param_spec_get_value_type(GParamSpec *pspec)
{
	return pspec ? pspec->value_type : 0;
}

GType g_param_spec_get_owner_type(GParamSpec *pspec)
{
	return pspec ? pspec->owner_type : 0;
}

const GValue *g_param_spec_get_default_value(GParamSpec *pspec)
{
	if (!pspec)
		return NULL;
	dtk_pspec_ensure_default(pspec);
	return pspec->_default_value;
}

gboolean g_param_value_defaults(GParamSpec *pspec, const GValue *value)
{
	if (!pspec || !value)
		return FALSE;
	dtk_pspec_ensure_default(pspec);
	if (!pspec->_default_value)
		return FALSE;
	const GValue *def = pspec->_default_value;
	if (value->g_type != def->g_type || !value->g_type)
		return FALSE;
	switch (g_type_fundamental(def->g_type)) {
	case G_TYPE_BOOLEAN: return g_value_get_boolean(value) == g_value_get_boolean(def);
	case G_TYPE_INT: return g_value_get_int(value) == g_value_get_int(def);
	case G_TYPE_UINT: return g_value_get_uint(value) == g_value_get_uint(def);
	case G_TYPE_LONG: return g_value_get_long(value) == g_value_get_long(def);
	case G_TYPE_ULONG: return g_value_get_ulong(value) == g_value_get_ulong(def);
	case G_TYPE_INT64: return g_value_get_int64(value) == g_value_get_int64(def);
	case G_TYPE_UINT64: return g_value_get_uint64(value) == g_value_get_uint64(def);
	case G_TYPE_FLOAT: return g_value_get_float(value) == g_value_get_float(def);
	case G_TYPE_DOUBLE: return g_value_get_double(value) == g_value_get_double(def);
	case G_TYPE_STRING: return g_strcmp0(g_value_get_string(value), g_value_get_string(def)) == 0;
	default: return value->data[0].v_pointer == def->data[0].v_pointer;
	}
}

gboolean g_param_value_validate(GParamSpec *pspec, GValue *value)
{
	if (!pspec || !value || !value->g_type || !pspec->value_type)
		return FALSE;
	if (value->g_type != pspec->value_type)
		return FALSE;
	if (pspec->g_type_instance.g_class) {
		GParamSpecClass *pclass = g_type_class_peek(
			G_TYPE_FROM_INSTANCE(&pspec->g_type_instance));
		if (pclass && pclass->value_validate)
			return pclass->value_validate(pspec, value);
	}
	if (pspec->value_type == G_TYPE_GTYPE) {
		GParamSpecGType *p = (GParamSpecGType *)pspec;
		GType type = g_value_get_gtype(value);
		if (p->is_a_type != G_TYPE_NONE && !g_type_is_a(type, p->is_a_type)) {
			g_value_set_gtype(value, p->is_a_type);
			return TRUE;
		}
		return FALSE;
	}
	switch (g_type_fundamental(value->g_type)) {
	case G_TYPE_ENUM: {
		GParamSpecEnum *ep = (GParamSpecEnum *)pspec;
		gint v = g_value_get_enum(value);
		if (ep->enum_class && !g_enum_get_value(ep->enum_class, v)) {
			g_value_set_enum(value, ep->default_value);
			return TRUE;
		}
		return FALSE;
	}
	case G_TYPE_FLAGS: {
		GParamSpecFlags *fp = (GParamSpecFlags *)pspec;
		guint v = g_value_get_flags(value);
		if (fp->flags_class && (v & ~fp->flags_class->mask)) {
			g_value_set_flags(value, v & fp->flags_class->mask);
			return TRUE;
		}
		return FALSE;
	}
	case G_TYPE_INT: {
		GParamSpecInt *p = (GParamSpecInt *)pspec;
		gint v = g_value_get_int(value);
		gint c = v < p->minimum ? p->minimum : (v > p->maximum ? p->maximum : v);
		if (c != v) {
			g_value_set_int(value, c);
			return TRUE;
		}
		return FALSE;
	}
	case G_TYPE_UINT: {
		GParamSpecUInt *p = (GParamSpecUInt *)pspec;
		guint v = g_value_get_uint(value);
		guint c = v < p->minimum ? p->minimum : (v > p->maximum ? p->maximum : v);
		if (c != v) {
			g_value_set_uint(value, c);
			return TRUE;
		}
		return FALSE;
	}
	case G_TYPE_DOUBLE: {
		GParamSpecDouble *p = (GParamSpecDouble *)pspec;
		gdouble v = g_value_get_double(value);
		gdouble c = v < p->minimum ? p->minimum : (v > p->maximum ? p->maximum : v);
		if (c != v) {
			g_value_set_double(value, c);
			return TRUE;
		}
		return FALSE;
	}
	case G_TYPE_BOOLEAN: {
		gint v = value->data[0].v_int;
		if (v != 0 && v != 1) {
			g_value_set_boolean(value, v != 0);
			return TRUE;
		}
		return FALSE;
	}
	default:
		return FALSE;
	}
}

void g_param_value_set_default(GParamSpec *pspec, GValue *value)
{
	if (!pspec || !value)
		return;
	if (value->g_type != pspec->value_type) {
		if (value->g_type)
			g_value_unset(value);
		g_value_init(value, pspec->value_type);
	}
	GParamSpecClass *pclass = pspec->g_type_instance.g_class ?
		g_type_class_peek(G_TYPE_FROM_INSTANCE(&pspec->g_type_instance)) : NULL;
	if (pclass && pclass->value_set_default)
		pclass->value_set_default(pspec, value);
	else
		g_value_reset(value);
}

gboolean g_param_value_is_valid(GParamSpec *pspec, const GValue *value)
{
	if (!pspec || !value)
		return FALSE;
	if (value->g_type != pspec->value_type)
		return FALSE;
	GParamSpecClass *pclass = pspec->g_type_instance.g_class ?
		g_type_class_peek(G_TYPE_FROM_INSTANCE(&pspec->g_type_instance)) : NULL;
	if (pclass && pclass->value_is_valid)
		return pclass->value_is_valid(pspec, value);
	if (pclass && pclass->value_validate) {
		GValue copy = G_VALUE_INIT;
		g_value_init(&copy, value->g_type);
		g_value_copy(value, &copy);
		gboolean changed = pclass->value_validate(pspec, &copy);
		g_value_unset(&copy);
		return !changed;
	}
	return TRUE;
}

gboolean g_param_value_convert(GParamSpec *pspec, const GValue *src_value,
			       GValue *dest_value, gboolean strict_validation)
{
	if (!pspec || !src_value || !dest_value)
		return FALSE;
	if (dest_value->g_type == 0)
		g_value_init(dest_value, pspec->value_type);
	if (dest_value->g_type != pspec->value_type)
		return FALSE;
	if (!g_value_transform(src_value, dest_value))
		return FALSE;
	if (strict_validation && g_param_value_validate(pspec, dest_value))
		return FALSE;
	return g_param_value_is_valid(pspec, dest_value);
}

gint g_param_values_cmp(GParamSpec *pspec, const GValue *value1, const GValue *value2)
{
	if (!pspec || !value1 || !value2)
		return 0;
	GParamSpecClass *pclass = pspec->g_type_instance.g_class ?
		g_type_class_peek(G_TYPE_FROM_INSTANCE(&pspec->g_type_instance)) : NULL;
	if (pclass && pclass->values_cmp)
		return pclass->values_cmp(pspec, value1, value2);
	if (value1->g_type != value2->g_type)
		return value1->g_type < value2->g_type ? -1 : 1;
	switch (g_type_fundamental(value1->g_type)) {
	case G_TYPE_INT:
	case G_TYPE_ENUM:
	case G_TYPE_BOOLEAN: {
		gint a = g_value_get_int(value1), b = g_value_get_int(value2);
		return (a > b) - (a < b);
	}
	case G_TYPE_UINT:
	case G_TYPE_FLAGS: {
		guint a = g_value_get_uint(value1), b = g_value_get_uint(value2);
		return (a > b) - (a < b);
	}
	case G_TYPE_INT64: {
		gint64 a = g_value_get_int64(value1), b = g_value_get_int64(value2);
		return (a > b) - (a < b);
	}
	case G_TYPE_UINT64: {
		guint64 a = g_value_get_uint64(value1), b = g_value_get_uint64(value2);
		return (a > b) - (a < b);
	}
	case G_TYPE_FLOAT: {
		gfloat a = g_value_get_float(value1), b = g_value_get_float(value2);
		return (a > b) - (a < b);
	}
	case G_TYPE_DOUBLE: {
		gdouble a = g_value_get_double(value1), b = g_value_get_double(value2);
		return (a > b) - (a < b);
	}
	case G_TYPE_STRING: {
		const gchar *a = g_value_get_string(value1), *b = g_value_get_string(value2);
		return g_strcmp0(a, b);
	}
	default: {
		gpointer a = g_value_peek_pointer(value1), b = g_value_peek_pointer(value2);
		return (a > b) - (a < b);
	}
	}
}
