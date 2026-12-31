/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GObject core semantics test (DTK and system GLib 2.90):
 * custom fundamental types + GTypeValueTable, G_VALUE_COLLECT/LCOPY,
 * GParamSpec internals/custom param specs, type qdata and GTypeModule.
 */
#include <glib-object.h>
#include <gobject/gvaluecollector.h>

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* --- custom fundamental type with a custom value table --- */

typedef struct {
	GTypeClass parent_class;
} TestFundClass;

typedef struct {
	GTypeInstance parent_instance;
	gint value;
} TestFund;

typedef struct {
	gint value;
	gint magic;
} TestPay;

static gint test_fund_class_inits;
static gint test_fund_instance_inits;

static void test_fund_class_init(gpointer klass, gpointer data)
{
	(void)data;
	(void)klass;
	test_fund_class_inits++;
}

static void test_fund_instance_init(GTypeInstance *instance, gpointer klass)
{
	(void)klass;
	TestFund *f = (TestFund *)instance;
	f->value = 7;
	test_fund_instance_inits++;
}

static void test_pay_init(GValue *value)
{
	TestPay *p = g_new0(TestPay, 1);
	p->value = 11;
	p->magic = 0x5a5a;
	value->data[0].v_pointer = p;
}

static void test_pay_free(GValue *value)
{
	g_free(value->data[0].v_pointer);
	value->data[0].v_pointer = NULL;
}

static void test_pay_copy(const GValue *src, GValue *dest)
{
	TestPay *sp = src->data[0].v_pointer;
	if (!sp) {
		dest->data[0].v_pointer = NULL;
		return;
	}
	TestPay *dp = g_new0(TestPay, 1);
	*dp = *sp;
	dest->data[0].v_pointer = dp;
}

static gpointer test_pay_peek(const GValue *value)
{
	return value->data[0].v_pointer;
}

static gchar *test_pay_collect(GValue *value, guint n, GTypeCValue *cv, guint flags)
{
	(void)n; (void)flags;
	TestPay *sp = cv[0].v_pointer;
	if (!sp) {
		value->data[0].v_pointer = NULL;
		return NULL;
	}
	TestPay *dp = g_new0(TestPay, 1);
	*dp = *sp;
	value->data[0].v_pointer = dp;
	return NULL;
}

static gchar *test_pay_lcopy(const GValue *value, guint n, GTypeCValue *cv, guint flags)
{
	(void)n;
	TestPay **out = cv[0].v_pointer;
	if (!out)
		return g_strdup("NULL location");
	TestPay *sp = value->data[0].v_pointer;
	if (!sp) {
		*out = NULL;
	} else if (flags & G_VALUE_NOCOPY_CONTENTS) {
		*out = sp;
	} else {
		TestPay *dp = g_new0(TestPay, 1);
		*dp = *sp;
		*out = dp;
	}
	return NULL;
}

static GType test_fund_get_type(void)
{
	static gsize type = 0;
	if (g_once_init_enter(&type)) {
		static const GTypeValueTable vt = {
			test_pay_init, test_pay_free, test_pay_copy, test_pay_peek,
			"p", test_pay_collect, "p", test_pay_lcopy
		};
		const GTypeInfo info = {
			.class_size = sizeof(TestFundClass),
			.class_init = test_fund_class_init,
			.instance_size = sizeof(TestFund),
			.instance_init = test_fund_instance_init,
			.value_table = &vt,
		};
		const GTypeFundamentalInfo finfo = {
			.type_flags = G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
				      G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE,
		};
		GType t = g_type_register_fundamental(g_type_fundamental_next(),
						      "TestFundamentalCore", &info,
						      &finfo, 0);
		g_once_init_leave(&type, (gsize)t);
	}
	return (GType)type;
}

/* --- custom param spec type --- */

typedef struct {
	GParamSpec parent_instance;
	gboolean valid;
} TestParamSpec;

static void test_param_set_default(GParamSpec *pspec, GValue *value)
{
	(void)pspec;
	g_value_set_int(value, 42);
}

static gboolean test_param_validate(GParamSpec *pspec, GValue *value)
{
	(void)pspec;
	if (g_value_get_int(value) < 0) {
		g_value_set_int(value, 0);
		return TRUE;
	}
	return FALSE;
}

static gint test_param_cmp(GParamSpec *pspec, const GValue *a, const GValue *b)
{
	(void)pspec;
	gint av = g_value_get_int(a), bv = g_value_get_int(b);
	return (av > bv) - (av < bv);
}

static gboolean test_param_is_valid(GParamSpec *pspec, const GValue *value)
{
	TestParamSpec *tp = (TestParamSpec *)pspec;
	return tp->valid && g_value_get_int(value) <= 1000;
}

static GType test_param_type_get_type(void)
{
	static gsize type = 0;
	if (g_once_init_enter(&type)) {
		GParamSpecTypeInfo info = {
			.instance_size = sizeof(TestParamSpec),
			.value_type = G_TYPE_INT,
			.value_set_default = test_param_set_default,
			.value_validate = test_param_validate,
			.values_cmp = test_param_cmp,
		};
		GType t = g_param_type_register_static("TestParamSpecCore", &info);
		GParamSpecClass *klass = g_type_class_ref(t);
		klass->value_is_valid = test_param_is_valid;
		g_type_class_unref(klass);
		g_once_init_leave(&type, (gsize)t);
	}
	return (GType)type;
}

/* --- GTypeModule dynamic type --- */

static gint module_load_calls;
static gint module_unload_calls;

typedef struct {
	GObject parent_instance;
	gint marker;
} TestDynamic;
typedef struct {
	GObjectClass parent_class;
} TestDynamicClass;

G_DEFINE_DYNAMIC_TYPE(TestDynamic, test_dynamic, G_TYPE_OBJECT)

static void test_dynamic_init(TestDynamic *self)
{
	self->marker = 123;
}
static void test_dynamic_class_init(TestDynamicClass *klass)
{
	(void)klass;
	(void)test_dynamic_parent_class;
}
static void test_dynamic_class_finalize(TestDynamicClass *klass)
{
	(void)klass;
}

typedef struct {
	GTypeModule parent_instance;
} TestModule;
typedef struct {
	GTypeModuleClass parent_class;
} TestModuleClass;

G_DEFINE_TYPE(TestModule, test_module, G_TYPE_TYPE_MODULE)

static gboolean test_module_load(GTypeModule *module)
{
	module_load_calls++;
	test_dynamic_register_type(module);
	return TRUE;
}
static void test_module_unload(GTypeModule *module)
{
	(void)module;
	module_unload_calls++;
}
static void test_module_class_init(TestModuleClass *klass)
{
	GTypeModuleClass *mclass = G_TYPE_MODULE_CLASS(klass);
	mclass->load = test_module_load;
	mclass->unload = test_module_unload;
}
static void test_module_init(TestModule *self)
{
	(void)self;
}

static void collect_pay_helper(GValue *v, gchar **err, ...)
{
	va_list ap;
	va_start(ap, err);
	G_VALUE_COLLECT_INIT(v, test_fund_get_type(), ap, 0, err);
	va_end(ap);
}
static void lcopy_pay_helper(const GValue *v, gchar **err, ...)
{
	va_list ap;
	va_start(ap, err);
	G_VALUE_LCOPY(v, ap, 0, err);
	va_end(ap);
}
static void collect_int_helper(GValue *v, gchar **err, ...)
{
	va_list ap;
	va_start(ap, err);
	G_VALUE_COLLECT_INIT(v, G_TYPE_INT, ap, 0, err);
	va_end(ap);
}
static void lcopy_int_helper(const GValue *v, gchar **err, ...)
{
	va_list ap;
	va_start(ap, err);
	G_VALUE_LCOPY(v, ap, 0, err);
	va_end(ap);
}
static void collect_string_helper(GValue *v, gchar **err, ...)
{
	va_list ap;
	va_start(ap, err);
	G_VALUE_COLLECT_INIT(v, G_TYPE_STRING, ap, 0, err);
	va_end(ap);
}
static void lcopy_string_helper(const GValue *v, gchar **err, ...)
{
	va_list ap;
	va_start(ap, err);
	G_VALUE_LCOPY(v, ap, 0, err);
	va_end(ap);
}

static void test_custom_fundamental_and_value_table(void)
{
	GType type = test_fund_get_type();
	assert(type != 0);
	assert(G_TYPE_IS_FUNDAMENTAL(type));
	assert(g_type_fundamental(type) == type);
	assert(!g_type_is_a(type, G_TYPE_OBJECT));
	assert(g_type_name(type) && strcmp(g_type_name(type), "TestFundamentalCore") == 0);

	TestFund *inst = (TestFund *)g_type_create_instance(type);
	assert(inst != NULL);
	assert(inst->value == 7);
	assert(test_fund_instance_inits == 1);
	assert(test_fund_class_inits == 1);
	g_type_free_instance((GTypeInstance *)inst);

	/* GValue lifecycle with custom value table */
	GValue v = G_VALUE_INIT, v2 = G_VALUE_INIT;
	g_value_init(&v, type);
	TestPay *p = g_value_peek_pointer(&v);
	assert(p != NULL && p->value == 11 && p->magic == 0x5a5a);
	g_value_init(&v2, type);
	g_value_copy(&v, &v2);
	TestPay *p2 = g_value_peek_pointer(&v2);
	assert(p2 != NULL && p2 != p && p2->value == 11);
	g_value_unset(&v);
	assert(p2->magic == 0x5a5a);
	g_value_unset(&v2);

	/* G_VALUE_COLLECT_INIT/LCOPY with custom table and builtins */
	GValue collected = G_VALUE_INIT;
	TestPay in = { 77, 0x1234 };
	TestPay *outp = NULL;
	gchar *err = NULL;
	collect_pay_helper(&collected, &err, &in);
	assert(err == NULL);
	lcopy_pay_helper(&collected, &err, &outp);
	assert(err == NULL && outp != NULL && outp->value == 77 && outp->magic == 0x1234);
	g_free(outp);
	g_value_unset(&collected);

	GValue iv = G_VALUE_INIT;
	gint ival = 0;
	collect_int_helper(&iv, &err, 314);
	assert(err == NULL && g_value_get_int(&iv) == 314);
	lcopy_int_helper(&iv, &err, &ival);
	assert(err == NULL && ival == 314);
	g_value_unset(&iv);

	GValue sv = G_VALUE_INIT;
	gchar *sout = NULL;
	collect_string_helper(&sv, &err, (gchar *)"hello");
	assert(err == NULL && strcmp(g_value_get_string(&sv), "hello") == 0);
	lcopy_string_helper(&sv, &err, &sout);
	assert(err == NULL && sout != NULL && strcmp(sout, "hello") == 0);
	g_free(sout);
	g_value_unset(&sv);
}

static void test_param_spec_internals(void)
{
	GType ptype = test_param_type_get_type();
	assert(ptype != 0 && G_TYPE_IS_PARAM(ptype));
	GParamSpec *pspec = g_param_spec_internal(ptype, "test-prop", "Test", "Blurb",
						  G_PARAM_READABLE);
	assert(pspec != NULL);
	assert(G_IS_PARAM_SPEC(pspec));
	assert(G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_INT);
	assert(strcmp(g_param_spec_get_name(pspec), "test-prop") == 0);
	assert(strcmp(g_param_spec_get_nick(pspec), "Test") == 0);
	assert(strcmp(g_param_spec_get_blurb(pspec), "Blurb") == 0);
	((TestParamSpec *)pspec)->valid = TRUE;

	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_INT);
	g_param_value_set_default(pspec, &v);
	assert(g_value_get_int(&v) == 42);
	g_value_set_int(&v, -5);
	assert(g_param_value_validate(pspec, &v));
	assert(g_value_get_int(&v) == 0);
	g_value_set_int(&v, 7);
	assert(!g_param_value_validate(pspec, &v));
	assert(g_param_value_is_valid(pspec, &v));
	g_value_set_int(&v, 2000);
	assert(!g_param_value_is_valid(pspec, &v));
	g_value_set_int(&v, 5);
	GValue v2 = G_VALUE_INIT;
	g_value_init(&v2, G_TYPE_INT);
	g_value_set_int(&v2, 9);
	assert(g_param_values_cmp(pspec, &v, &v2) < 0);
	g_value_unset(&v);
	g_value_unset(&v2);

	GQuark q = g_quark_from_static_string("test-pspec-qdata");
	g_param_spec_set_qdata(pspec, q, GINT_TO_POINTER(88));
	assert(GPOINTER_TO_INT(g_param_spec_get_qdata(pspec, q)) == 88);
	assert(g_param_spec_steal_qdata(pspec, q) == GINT_TO_POINTER(88));
	assert(g_param_spec_get_qdata(pspec, q) == NULL);
	g_param_spec_unref(pspec);

	/* Built-in G_TYPE_PARAM_OBJECT specs */
	GParamSpec *ospec = g_param_spec_internal(G_TYPE_PARAM_OBJECT, "obj-prop",
						  "Obj", "Object prop", G_PARAM_READWRITE);
	assert(ospec != NULL);
	assert(G_TYPE_FUNDAMENTAL(G_PARAM_SPEC_VALUE_TYPE(ospec)) == G_TYPE_OBJECT);
	assert(G_IS_PARAM_SPEC_OBJECT(ospec));
	GValue objv = G_VALUE_INIT;
	g_value_init(&objv, G_TYPE_OBJECT);
	GObject *obj = g_object_new(G_TYPE_OBJECT, NULL);
	g_value_set_object(&objv, obj);
	assert(g_value_get_object(&objv) == obj);
	g_value_unset(&objv);
	g_object_unref(obj);
	g_param_spec_unref(ospec);
}

static void test_type_qdata(void)
{
	GType type = test_fund_get_type();
	GQuark q = g_quark_from_static_string("test-type-qdata");
	assert(g_type_get_qdata(type, q) == NULL);
	g_type_set_qdata(type, q, GINT_TO_POINTER(1234));
	assert(GPOINTER_TO_INT(g_type_get_qdata(type, q)) == 1234);
	g_type_set_qdata(type, q, GINT_TO_POINTER(5678));
	assert(GPOINTER_TO_INT(g_type_get_qdata(type, q)) == 5678);
}

static void test_type_module(void)
{
	TestModule *module = g_object_new(test_module_get_type(), NULL);
	GTypeModule *gmodule = G_TYPE_MODULE(module);
	assert(module != NULL && G_IS_TYPE_MODULE(module));
	g_type_module_set_name(gmodule, "TestModuleCore");
	assert(module_load_calls == 0 && module_unload_calls == 0);

	/* Initial load registers the dynamic type; unuse unloads it. */
	assert(g_type_module_use(gmodule));
	assert(module_load_calls == 1);
	GType dtype = test_dynamic_get_type();
	assert(dtype != 0 && g_type_name(dtype) &&
	       strcmp(g_type_name(dtype), "TestDynamic") == 0);
	g_type_module_unuse(gmodule);
	assert(module_unload_calls == 1);

	/* Reload runs load() and re-registers the existing type. */
	assert(g_type_module_use(gmodule));
	assert(module_load_calls == 2);
	TestDynamic *dyn = g_object_new(dtype, NULL);
	assert(dyn != NULL && dyn->marker == 123);
	g_object_unref(dyn);
	/* Upstream may keep the module loaded while the dynamic class is
	 * instantiated; do not assert unload count here. */
	g_type_module_unuse(gmodule);
	g_object_unref(module);
}

int main(void)
{
	test_custom_fundamental_and_value_table();
	test_param_spec_internals();
	test_type_qdata();
	test_type_module();
	printf("test-gtype-core: OK\n");
	return 0;
}
