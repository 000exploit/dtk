/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Differential GType compatibility test (DTK GObject and system GLib 2.90):
 * fundamentals, flags, G_TYPE_GTYPE, g_type_query, class data, field types,
 * enums/flags, boxed/pointer/interface types and private offsets.
 */
#include <glib-object.h>
#include <gio/gio.h>

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Fundamental types and G_TYPE_GTYPE                                  */
/* ------------------------------------------------------------------ */

static void test_fundamentals(void)
{
	assert(G_TYPE_INVALID == G_TYPE_MAKE_FUNDAMENTAL(0));
	assert(G_TYPE_NONE == G_TYPE_MAKE_FUNDAMENTAL(1));
	assert(G_TYPE_OBJECT == G_TYPE_MAKE_FUNDAMENTAL(20));
	assert(G_TYPE_VARIANT == G_TYPE_MAKE_FUNDAMENTAL(21));
	assert(G_TYPE_FUNDAMENTAL_SHIFT == 2);
	assert(G_TYPE_FUNDAMENTAL_MAX == (255 << 2));
	assert(G_TYPE_IS_FUNDAMENTAL(G_TYPE_INT));
	assert(!G_TYPE_IS_FUNDAMENTAL(G_TYPE_GTYPE));
	assert(G_TYPE_IS_DERIVED(G_TYPE_GTYPE));

	/* Fundamental names, depth and parent relations. */
	assert(strcmp(g_type_name(G_TYPE_NONE), "void") == 0);
	assert(strcmp(g_type_name(G_TYPE_INTERFACE), "GInterface") == 0);
	assert(strcmp(g_type_name(G_TYPE_INT), "gint") == 0);
	assert(strcmp(g_type_name(G_TYPE_UINT64), "guint64") == 0);
	assert(strcmp(g_type_name(G_TYPE_STRING), "gchararray") == 0);
	assert(strcmp(g_type_name(G_TYPE_BOXED), "GBoxed") == 0);
	assert(strcmp(g_type_name(G_TYPE_PARAM), "GParam") == 0);
	assert(strcmp(g_type_name(G_TYPE_OBJECT), "GObject") == 0);
	assert(strcmp(g_type_name(G_TYPE_VARIANT), "GVariant") == 0);
	assert(g_type_from_name("GObject") == G_TYPE_OBJECT);
	assert(g_type_from_name("gint") == G_TYPE_INT);
	assert(g_type_qname(G_TYPE_OBJECT) == g_quark_from_string("GObject"));

	for (guint i = 1; i <= 21; i++) {
		GType t = G_TYPE_MAKE_FUNDAMENTAL(i);
		assert(g_type_fundamental(t) == t);
		assert(g_type_parent(t) == 0);
		assert(g_type_depth(t) == 1);
	}
	assert(g_type_depth(G_TYPE_INVALID) == 0);
	assert(g_type_name((GType)0) == NULL);
	assert(g_type_fundamental((GType)0) == 0);

	/* Fundamental flag matrix. */
	assert(G_TYPE_IS_DERIVABLE(G_TYPE_INT));
	assert(!G_TYPE_IS_CLASSED(G_TYPE_INT));
	assert(G_TYPE_IS_DERIVABLE(G_TYPE_INTERFACE));
	assert(!G_TYPE_IS_CLASSED(G_TYPE_INTERFACE));
	assert(G_TYPE_IS_CLASSED(G_TYPE_ENUM));
	assert(G_TYPE_IS_ABSTRACT(G_TYPE_ENUM));
	assert(G_TYPE_IS_VALUE_ABSTRACT(G_TYPE_ENUM));
	assert(G_TYPE_IS_CLASSED(G_TYPE_FLAGS));
	assert(G_TYPE_IS_VALUE_ABSTRACT(G_TYPE_BOXED));
	assert(G_TYPE_IS_CLASSED(G_TYPE_PARAM));
	assert(G_TYPE_IS_INSTANTIATABLE(G_TYPE_PARAM));
	assert(G_TYPE_IS_ABSTRACT(G_TYPE_PARAM));
	assert(G_TYPE_IS_CLASSED(G_TYPE_OBJECT));
	assert(G_TYPE_IS_INSTANTIATABLE(G_TYPE_OBJECT));
	assert(G_TYPE_IS_DERIVABLE(G_TYPE_OBJECT));
	assert(G_TYPE_IS_DEEP_DERIVABLE(G_TYPE_OBJECT));
	assert(!G_TYPE_IS_ABSTRACT(G_TYPE_OBJECT));
	assert(!G_TYPE_IS_FINAL(G_TYPE_OBJECT));

	assert(G_TYPE_IS_VALUE_TYPE(G_TYPE_INT));
	assert(G_TYPE_IS_VALUE_TYPE(G_TYPE_STRING));
	assert(G_TYPE_IS_VALUE_TYPE(G_TYPE_VARIANT));
	assert(G_TYPE_IS_VALUE_TYPE(G_TYPE_OBJECT));
	assert(!G_TYPE_IS_VALUE_TYPE(G_TYPE_NONE));
	assert(!G_TYPE_IS_VALUE_TYPE(G_TYPE_INTERFACE));
	assert(!G_TYPE_IS_VALUE_TYPE(G_TYPE_ENUM));
	assert(!G_TYPE_IS_VALUE_TYPE(G_TYPE_BOXED));

	/* G_TYPE_GTYPE behaves like a pointer-derived named type. */
	GType gt = G_TYPE_GTYPE;
	assert(gt != 0);
	assert(strcmp(g_type_name(gt), "GType") == 0);
	assert(g_type_from_name("GType") == gt);
	assert(g_type_qname(gt) == g_quark_from_string("GType"));
	assert(g_type_fundamental(gt) == G_TYPE_POINTER);
	assert(g_type_is_a(gt, G_TYPE_POINTER));
	assert(G_TYPE_IS_DERIVED(gt));
	assert(g_type_depth(gt) == 2);
	assert(g_type_parent(gt) == G_TYPE_POINTER);
	assert(G_TYPE_IS_VALUE_TYPE(gt));
	assert(!G_TYPE_IS_CLASSED(gt));
	assert(g_value_type_compatible(gt, G_TYPE_POINTER));
	assert(!g_value_type_compatible(G_TYPE_POINTER, gt));

	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_GTYPE);
	assert(G_VALUE_HOLDS_GTYPE(&v));
	assert(G_VALUE_HOLDS_POINTER(&v));
	assert(g_value_get_gtype(&v) == 0);
	g_value_set_gtype(&v, G_TYPE_INT);
	assert(g_value_get_gtype(&v) == G_TYPE_INT);
	GValue copy = G_VALUE_INIT;
	g_value_init(&copy, G_TYPE_GTYPE);
	g_value_copy(&v, &copy);
	assert(g_value_get_gtype(&copy) == G_TYPE_INT);
	g_value_reset(&copy);
	assert(g_value_get_gtype(&copy) == 0);
	g_value_unset(&copy);
	GValue ptr = G_VALUE_INIT;
	g_value_init(&ptr, G_TYPE_POINTER);
	g_value_copy(&v, &ptr);
	assert(g_value_get_pointer(&ptr) == GTYPE_TO_POINTER(G_TYPE_INT));
	g_value_unset(&ptr);
	g_value_unset(&v);

	GParamSpec *ps = g_param_spec_gtype("gtype-prop", "GType", "A GType property",
					    G_TYPE_OBJECT, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	assert(ps != NULL);
	assert(G_IS_PARAM_SPEC_GTYPE(ps));
	assert(G_PARAM_SPEC_VALUE_TYPE(ps) == G_TYPE_GTYPE);
	assert(G_PARAM_SPEC_GTYPE(ps)->is_a_type == G_TYPE_OBJECT);
	assert(g_value_get_gtype(g_param_spec_get_default_value(ps)) == G_TYPE_OBJECT);
	g_param_spec_unref(ps);

	/* g_type_query: classed types report fields; others have type == 0. */
	GTypeQuery q;
	memset(&q, 0, sizeof(q));
	g_type_query(G_TYPE_OBJECT, &q);
	assert(q.type == G_TYPE_OBJECT);
	assert(q.type_name && strcmp(q.type_name, "GObject") == 0);
	assert(q.class_size == sizeof(GObjectClass));
	assert(q.instance_size == sizeof(GObject));

	memset(&q, 0, sizeof(q));
	g_type_query(G_TYPE_INT, &q);
	assert(q.type == 0);
	memset(&q, 0, sizeof(q));
	g_type_query(G_TYPE_BOXED, &q);
	assert(q.type == 0);
	memset(&q, 0, sizeof(q));
	g_type_query(G_TYPE_GTYPE, &q);
	assert(q.type == 0);
}

/* ------------------------------------------------------------------ */
/* Registration, class data, queries and flags                         */
/* ------------------------------------------------------------------ */

static gpointer seen_class_data;
static gint seen_class_init;

static void probe_class_init(gpointer klass, gpointer class_data)
{
	((GTypeClass *)klass)->g_type = G_TYPE_FROM_CLASS(klass);
	seen_class_data = class_data;
	seen_class_init++;
}

static void test_registration(void)
{
	int marker = 42;
	GTypeInfo info;
	memset(&info, 0, sizeof(info));
	info.class_size = (guint16)sizeof(GObjectClass);
	info.class_init = probe_class_init;
	info.class_data = &marker;
	info.instance_size = (guint16)sizeof(GObject);
	GType t = g_type_register_static(G_TYPE_OBJECT, "TestGTypeCompatProbe", &info, 0);
	assert(t != 0);
	assert(g_type_from_name("TestGTypeCompatProbe") == t);
	assert(g_type_parent(t) == G_TYPE_OBJECT);
	assert(g_type_depth(t) == 2);
	assert(g_type_fundamental(t) == G_TYPE_OBJECT);
	assert(g_type_is_a(t, G_TYPE_OBJECT));
	assert(G_TYPE_IS_CLASSED(t));
	assert(G_TYPE_IS_INSTANTIATABLE(t));
	assert(G_TYPE_IS_DERIVABLE(t));
	assert(G_TYPE_IS_DEEP_DERIVABLE(t));
	assert(!G_TYPE_IS_ABSTRACT(t));

	seen_class_init = 0;
	seen_class_data = NULL;
	gpointer klass = g_type_class_ref(t);
	assert(klass != NULL);
	assert(seen_class_init == 1);
	assert(seen_class_data == &marker);
	assert(g_type_class_peek(t) == klass);
	assert(G_TYPE_FROM_CLASS(klass) == t);
	assert(g_type_class_peek_parent(klass) == g_type_class_peek(G_TYPE_OBJECT));
	g_type_class_unref(klass);

	GTypeQuery q;
	memset(&q, 0, sizeof(q));
	g_type_query(t, &q);
	assert(q.type == t);
	assert(q.type_name && strcmp(q.type_name, "TestGTypeCompatProbe") == 0);
	assert(q.class_size == sizeof(GObjectClass));
	assert(q.instance_size == sizeof(GObject));
}

/* ------------------------------------------------------------------ */
/* Boxed / pointer / enum / flags                                      */
/* ------------------------------------------------------------------ */

static gpointer probe_boxed_copy(gpointer boxed)
{
	if (!boxed)
		return NULL;
	gint *copy = g_new(gint, 1);
	*copy = *(gint *)boxed;
	return copy;
}

static void probe_boxed_free(gpointer boxed)
{
	g_free(boxed);
}

static const GEnumValue probe_enum_values[] = {
	{ 1, "PROBE_ENUM_ONE", "one" },
	{ 2, "PROBE_ENUM_TWO", "two" },
	{ 9, "PROBE_ENUM_NINE", "nine" },
	{ 0, NULL, NULL }
};

static const GFlagsValue probe_flags_values[] = {
	{ 1, "PROBE_FLAGS_A", "a" },
	{ 2, "PROBE_FLAGS_B", "b" },
	{ 4, "PROBE_FLAGS_C", "c" },
	{ 0, NULL, NULL }
};

static void test_boxed_enum_flags(void)
{
	GType boxed = g_boxed_type_register_static("TestGTypeCompatBoxed",
						   probe_boxed_copy, probe_boxed_free);
	assert(boxed != 0);
	assert(g_type_from_name("TestGTypeCompatBoxed") == boxed);
	assert(strcmp(g_type_name(boxed), "TestGTypeCompatBoxed") == 0);
	assert(g_type_fundamental(boxed) == G_TYPE_BOXED);
	assert(g_type_parent(boxed) == G_TYPE_BOXED);
	assert(g_type_is_a(boxed, G_TYPE_BOXED));
	assert(G_TYPE_IS_DERIVED(boxed));
	assert(g_type_depth(boxed) == 2);
	assert(G_TYPE_IS_DERIVABLE(boxed));
	assert(!G_TYPE_IS_CLASSED(boxed));
	assert(!G_TYPE_IS_INSTANTIATABLE(boxed));
	assert(!G_TYPE_IS_ABSTRACT(boxed));
	assert(!G_TYPE_IS_VALUE_ABSTRACT(boxed));
	assert(G_TYPE_IS_VALUE_TYPE(boxed));

	gint src_value = 77;
	gint *copy = g_boxed_copy(boxed, &src_value);
	assert(copy != NULL && copy != &src_value && *copy == 77);
	g_boxed_free(boxed, copy);

	GValue bv = G_VALUE_INIT;
	g_value_init(&bv, boxed);
	assert(G_VALUE_HOLDS_BOXED(&bv));
	gint input = 123;
	g_value_set_boxed(&bv, &input);
	gint *got = g_value_get_boxed(&bv);
	assert(got && *got == 123);
	gint *dup = g_value_dup_boxed(&bv);
	assert(dup != got && *dup == 123);
	g_boxed_free(boxed, dup);
	g_value_unset(&bv);

	GType pointer_type = g_pointer_type_register_static("TestGTypeCompatPointer");
	assert(pointer_type != 0);
	assert(g_type_fundamental(pointer_type) == G_TYPE_POINTER);
	assert(g_type_parent(pointer_type) == G_TYPE_POINTER);
	assert(g_type_is_a(pointer_type, G_TYPE_POINTER));
	assert(G_TYPE_IS_DERIVED(pointer_type));
	assert(g_type_depth(pointer_type) == 2);
	assert(G_TYPE_IS_DERIVABLE(pointer_type));
	assert(!G_TYPE_IS_CLASSED(pointer_type));
	assert(G_TYPE_IS_VALUE_TYPE(pointer_type));

	GType en = g_enum_register_static("TestGTypeCompatEnum", probe_enum_values);
	assert(en != 0);
	assert(g_type_from_name("TestGTypeCompatEnum") == en);
	assert(strcmp(g_type_name(en), "TestGTypeCompatEnum") == 0);
	assert(g_type_fundamental(en) == G_TYPE_ENUM);
	assert(g_type_parent(en) == G_TYPE_ENUM);
	assert(g_type_is_a(en, G_TYPE_ENUM));
	assert(G_TYPE_IS_DERIVED(en));
	assert(g_type_depth(en) == 2);
	assert(G_TYPE_IS_CLASSED(en));
	assert(G_TYPE_IS_DERIVABLE(en));
	assert(!G_TYPE_IS_INSTANTIATABLE(en));
	assert(!G_TYPE_IS_ABSTRACT(en));
	assert(!G_TYPE_IS_VALUE_ABSTRACT(en));
	assert(G_TYPE_IS_VALUE_TYPE(en));

	GEnumClass *ec = g_type_class_ref(en);
	assert(ec != NULL);
	assert(ec->minimum == 1 && ec->maximum == 9);
	assert(ec->n_values == 3);
	assert(ec->values != NULL);
	GEnumValue *ev = g_enum_get_value(ec, 9);
	assert(ev && strcmp(ev->value_name, "PROBE_ENUM_NINE") == 0 && strcmp(ev->value_nick, "nine") == 0);
	assert(g_enum_get_value(ec, 7) == NULL);
	assert(strcmp(g_enum_get_value_by_name(ec, "PROBE_ENUM_TWO")->value_nick, "two") == 0);
	assert(g_enum_get_value_by_name(ec, "NOPE") == NULL);
	assert(g_enum_get_value_by_nick(ec, "one")->value == 1);
	assert(g_enum_get_value_by_nick(ec, "nope") == NULL);
	GTypeQuery q;
	memset(&q, 0, sizeof(q));
	g_type_query(en, &q);
	assert(q.type == en);
	assert(q.type_name && strcmp(q.type_name, "TestGTypeCompatEnum") == 0);
	assert(q.class_size == sizeof(GEnumClass));
	assert(q.instance_size == 0);
	g_type_class_unref(ec);

	GType fl = g_flags_register_static("TestGTypeCompatFlags", probe_flags_values);
	assert(fl != 0);
	assert(g_type_fundamental(fl) == G_TYPE_FLAGS);
	assert(g_type_parent(fl) == G_TYPE_FLAGS);
	assert(g_type_is_a(fl, G_TYPE_FLAGS));
	assert(G_TYPE_IS_DERIVED(fl));
	assert(g_type_depth(fl) == 2);
	assert(G_TYPE_IS_CLASSED(fl));
	assert(G_TYPE_IS_DERIVABLE(fl));
	assert(!G_TYPE_IS_INSTANTIATABLE(fl));
	assert(!G_TYPE_IS_ABSTRACT(fl));
	assert(!G_TYPE_IS_VALUE_ABSTRACT(fl));
	assert(G_TYPE_IS_VALUE_TYPE(fl));

	GFlagsClass *fc = g_type_class_ref(fl);
	assert(fc != NULL);
	assert(fc->mask == 7);
	assert(fc->n_values == 3);
	assert(fc->values != NULL);
	assert(strcmp(g_flags_get_first_value(fc, 0b011)->value_name, "PROBE_FLAGS_A") == 0);
	assert(strcmp(g_flags_get_first_value(fc, 0b110)->value_name, "PROBE_FLAGS_B") == 0);
	assert(g_flags_get_first_value(fc, 0b1000) == NULL);
	assert(strcmp(g_flags_get_value_by_name(fc, "PROBE_FLAGS_C")->value_nick, "c") == 0);
	assert(g_flags_get_value_by_name(fc, "NOPE") == NULL);
	assert(strcmp(g_flags_get_value_by_nick(fc, "b")->value_name, "PROBE_FLAGS_B") == 0);
	assert(g_flags_get_value_by_nick(fc, "nope") == NULL);
	g_type_class_unref(fc);

	/* Enum/flags GValues and parameter specifications. */
	GValue evv = G_VALUE_INIT;
	g_value_init(&evv, en);
	assert(G_VALUE_HOLDS_ENUM(&evv));
	assert(g_value_get_enum(&evv) == 0);
	g_value_set_enum(&evv, 9);
	assert(g_value_get_enum(&evv) == 9);
	g_value_unset(&evv);

	GValue flv = G_VALUE_INIT;
	g_value_init(&flv, fl);
	assert(G_VALUE_HOLDS_FLAGS(&flv));
	g_value_set_flags(&flv, 5);
	assert(g_value_get_flags(&flv) == 5);
	g_value_unset(&flv);

	GParamSpec *pe = g_param_spec_enum("compat-enum", "Enum", "Enum property",
					   en, 2, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	assert(pe != NULL);
	assert(G_IS_PARAM_SPEC_ENUM(pe));
	assert(!G_IS_PARAM_SPEC_FLAGS(pe));
	assert(G_PARAM_SPEC_VALUE_TYPE(pe) == en);
	assert(g_value_get_enum(g_param_spec_get_default_value(pe)) == 2);
	g_value_init(&evv, en);
	g_value_set_enum(&evv, 9);
	assert(!g_param_value_validate(pe, &evv));
	assert(g_value_get_enum(&evv) == 9);
	g_value_set_enum(&evv, 7);
	assert(g_param_value_validate(pe, &evv));
	assert(g_value_get_enum(&evv) == 2);
	g_value_unset(&evv);
	g_param_spec_unref(pe);

	GParamSpec *pf = g_param_spec_flags("compat-flags", "Flags", "Flags property",
					    fl, 1, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	assert(pf != NULL);
	assert(G_IS_PARAM_SPEC_FLAGS(pf));
	assert(G_PARAM_SPEC_VALUE_TYPE(pf) == fl);
	assert(g_value_get_flags(g_param_spec_get_default_value(pf)) == 1);
	g_value_init(&flv, fl);
	g_value_set_flags(&flv, 6);
	assert(!g_param_value_validate(pf, &flv));
	g_value_set_flags(&flv, 8);
	assert(g_param_value_validate(pf, &flv));
	assert(g_value_get_flags(&flv) == 0);
	g_value_unset(&flv);
	g_param_spec_unref(pf);

	/* GListStore's GType-typed item-type property. */
	GListStore *store = g_object_new(G_TYPE_LIST_STORE, "item-type", G_TYPE_OBJECT, NULL);
	assert(store != NULL);
	GType item_type = 0;
	g_object_get(store, "item-type", &item_type, NULL);
	assert(item_type == G_TYPE_OBJECT);
	assert(g_list_model_get_item_type(G_LIST_MODEL(store)) == G_TYPE_OBJECT);
	g_object_unref(store);
}

/* ------------------------------------------------------------------ */
/* Interfaces, abstract/final types and private data                   */
/* ------------------------------------------------------------------ */

#define COMPAT_TYPE_IFACE (compat_iface_get_type())
G_DECLARE_INTERFACE(CompatIface, compat_iface, COMPAT, IFACE, GObject)
struct _CompatIfaceInterface {
	GTypeInterface g_iface;
	gint (*value)(CompatIface *self);
};

static gint compat_iface_default_value(CompatIface *self)
{
	(void)self;
	return 0;
}

G_DEFINE_INTERFACE(CompatIface, compat_iface, G_TYPE_OBJECT)
static void compat_iface_default_init(CompatIfaceInterface *iface)
{
	iface->value = compat_iface_default_value;
}

#define COMPAT_TYPE_OBJ (compat_obj_get_type())
typedef struct { GObject parent_instance; } CompatObj;
typedef struct { GObjectClass parent_class; } CompatObjClass;
GType compat_obj_get_type(void);
static gint compat_obj_value(CompatIface *self) { (void)self; return 11; }
static void compat_obj_iface_init(CompatIfaceInterface *iface) { iface->value = compat_obj_value; }
G_DEFINE_TYPE_WITH_CODE(CompatObj, compat_obj, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(COMPAT_TYPE_IFACE, compat_obj_iface_init))
static void compat_obj_init(CompatObj *self) { (void)self; }
static void compat_obj_class_init(CompatObjClass *klass) { (void)klass; }

static void test_interfaces(void)
{
	GType iface = COMPAT_TYPE_IFACE;
	assert(iface != 0);
	assert(G_TYPE_IS_INTERFACE(iface));
	assert(G_TYPE_FUNDAMENTAL(iface) == G_TYPE_INTERFACE);
	assert(g_type_fundamental(iface) == G_TYPE_INTERFACE);
	assert(g_type_parent(iface) == G_TYPE_INTERFACE);
	assert(g_type_is_a(iface, G_TYPE_INTERFACE));
	assert(g_type_is_a(iface, G_TYPE_OBJECT));
	assert(!G_TYPE_IS_CLASSED(iface));
	assert(G_TYPE_IS_DERIVABLE(iface));
	assert(!G_TYPE_IS_INSTANTIATABLE(iface));
	assert(G_TYPE_IS_VALUE_TYPE(iface));
	assert(g_type_depth(iface) == 2);
	GTypeQuery q;
	memset(&q, 0, sizeof(q));
	g_type_query(iface, &q);
	assert(q.type == 0);

	gpointer iface_class = g_type_default_interface_ref(iface);
	assert(iface_class != NULL);
	assert(g_type_default_interface_peek(iface) == iface_class);
	assert(g_type_interface_peek_parent(iface_class) == NULL);
	g_type_default_interface_unref(iface_class);

	CompatObj *obj = g_object_new(COMPAT_TYPE_OBJ, NULL);
	assert(obj != NULL);
	assert(COMPAT_IS_IFACE(obj));
	CompatIface *cast = COMPAT_IFACE(obj);
	assert(cast != NULL);
	CompatIfaceInterface *obj_iface = COMPAT_IFACE_GET_IFACE(obj);
	assert(obj_iface != NULL && obj_iface->value(cast) == 11);
	assert(g_type_interface_peek(G_OBJECT_GET_CLASS(obj), iface) == obj_iface);
	assert(g_type_interface_peek(G_OBJECT_GET_CLASS(obj), G_TYPE_INITIALLY_UNOWNED) == NULL);
	g_object_unref(obj);

	/* Default interface prerequisite API. */
	guint n = 0;
	GType *prereqs = g_type_interface_prerequisites(iface, &n);
	assert(n == 1 && prereqs != NULL && prereqs[0] == G_TYPE_OBJECT);
	g_free(prereqs);
}

#define COMPAT_TYPE_FINAL (compat_final_get_type())
G_DECLARE_FINAL_TYPE(CompatFinal, compat_final, COMPAT, FINAL, GObject)
struct _CompatFinal { GObject parent_instance; };
G_DEFINE_FINAL_TYPE(CompatFinal, compat_final, G_TYPE_OBJECT)
static void compat_final_init(CompatFinal *self) { (void)self; }
static void compat_final_class_init(CompatFinalClass *klass) { (void)klass; }

#define COMPAT_TYPE_ABSTRACT (compat_abstract_get_type())
typedef struct { GObject parent_instance; } CompatAbstract;
typedef struct { GObjectClass parent_class; } CompatAbstractClass;
GType compat_abstract_get_type(void);
G_DEFINE_ABSTRACT_TYPE(CompatAbstract, compat_abstract, G_TYPE_OBJECT)
static void compat_abstract_init(CompatAbstract *self) { (void)self; }
static void compat_abstract_class_init(CompatAbstractClass *klass) { (void)klass; }

static void test_final_abstract(void)
{
	GType f = COMPAT_TYPE_FINAL;
	assert(f != 0);
	assert(G_TYPE_IS_FINAL(f));
	assert(!G_TYPE_IS_ABSTRACT(f));
	assert(G_TYPE_IS_CLASSED(f));
	assert(G_TYPE_IS_INSTANTIATABLE(f));
	assert(G_TYPE_IS_DERIVABLE(f));
	CompatFinal *fo = g_object_new(f, NULL);
	assert(fo != NULL);
	assert(G_TYPE_CHECK_INSTANCE_TYPE(fo, G_TYPE_OBJECT));
	g_object_unref(fo);

	GType a = COMPAT_TYPE_ABSTRACT;
	assert(a != 0);
	assert(G_TYPE_IS_ABSTRACT(a));
	assert(!G_TYPE_IS_FINAL(a));
	assert(G_TYPE_IS_CLASSED(a));
	assert(G_TYPE_IS_INSTANTIATABLE(a));
	assert(G_TYPE_IS_DERIVABLE(a));
}

/* Private data offsets: add returns aligned positive size; class adjust turns
 * it into the negative total offset; derived types inherit parent privates. */
typedef struct {
	CompatObj parent_instance;
} CompatPrivBase;
typedef struct {
	CompatObjClass parent_class;
} CompatPrivBaseClass;
typedef struct {
	gint magic;
	gint value;
} CompatPrivBasePrivate;
#define COMPAT_TYPE_PRIV_BASE (compat_priv_base_get_type())
GType compat_priv_base_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(CompatPrivBase, compat_priv_base, COMPAT_TYPE_OBJ)
static void compat_priv_base_init(CompatPrivBase *self)
{
	CompatPrivBasePrivate *p = g_type_instance_get_private((GTypeInstance *)self,
							       COMPAT_TYPE_PRIV_BASE);
	assert(p != NULL);
	p->magic = 0x5a5a;
	p->value = 99;
}
static void compat_priv_base_class_init(CompatPrivBaseClass *klass)
{
	(void)klass;
}

typedef struct {
	CompatPrivBase parent_instance;
} CompatPrivChild;
typedef struct {
	CompatPrivBaseClass parent_class;
} CompatPrivChildClass;
#define COMPAT_TYPE_PRIV_CHILD (compat_priv_child_get_type())
GType compat_priv_child_get_type(void);
G_DEFINE_TYPE(CompatPrivChild, compat_priv_child, COMPAT_TYPE_PRIV_BASE)
static void compat_priv_child_init(CompatPrivChild *self) { (void)self; }
static void compat_priv_child_class_init(CompatPrivChildClass *klass) { (void)klass; }

typedef struct {
	CompatPrivChild parent_instance;
} CompatPrivGrand;
typedef struct {
	CompatPrivChildClass parent_class;
} CompatPrivGrandClass;
typedef struct {
	gint grand_value;
} CompatPrivGrandPrivate;
#define COMPAT_TYPE_PRIV_GRAND (compat_priv_grand_get_type())
GType compat_priv_grand_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(CompatPrivGrand, compat_priv_grand, COMPAT_TYPE_PRIV_CHILD)
static void compat_priv_grand_init(CompatPrivGrand *self)
{
	CompatPrivGrandPrivate *p = g_type_instance_get_private((GTypeInstance *)self,
								COMPAT_TYPE_PRIV_GRAND);
	assert(p != NULL);
	p->grand_value = 1234;
}
static void compat_priv_grand_class_init(CompatPrivGrandClass *klass) { (void)klass; }

static void test_private_offsets(void)
{
	GType custom = g_type_register_static_simple(G_TYPE_OBJECT, "TestGTypeCompatPrivSimple",
						     sizeof(GObjectClass), NULL,
						     sizeof(GObject), NULL, 0);
	gint off = g_type_add_instance_private(custom, sizeof(double));
	assert(off > 0);
	assert((gsize)off >= sizeof(double));
	gint adjusted = off;
	gpointer klass = g_type_class_ref(custom);
	g_type_class_adjust_private_offset(klass, &adjusted);
	assert(adjusted < 0);
	assert((gsize)(-adjusted) >= (gsize)off);
	g_type_class_adjust_private_offset(klass, NULL);
	g_type_class_unref(klass);

	CompatPrivChild *child = g_object_new(COMPAT_TYPE_PRIV_CHILD, NULL);
	assert(child != NULL);
	CompatPrivBasePrivate *bp = g_type_instance_get_private((GTypeInstance *)child,
								COMPAT_TYPE_PRIV_BASE);
	assert(bp != NULL && bp->magic == 0x5a5a && bp->value == 99);
	g_object_unref(child);

	CompatPrivGrand *grand = g_object_new(COMPAT_TYPE_PRIV_GRAND, NULL);
	assert(grand != NULL);
	bp = g_type_instance_get_private((GTypeInstance *)grand, COMPAT_TYPE_PRIV_BASE);
	CompatPrivGrandPrivate *gp = g_type_instance_get_private((GTypeInstance *)grand,
								 COMPAT_TYPE_PRIV_GRAND);
	assert(bp != NULL && gp != NULL);
	assert(bp->magic == 0x5a5a && bp->value == 99);
	assert(gp->grand_value == 1234);
	assert((guchar *)bp != (guchar *)gp);
	g_object_unref(grand);

}

int main(void)
{
	test_fundamentals();
	test_registration();
	test_boxed_enum_flags();
	test_interfaces();
	test_final_abstract();
	test_private_offsets();
	printf("test-gtype-compat: OK\n");
	return 0;
}
