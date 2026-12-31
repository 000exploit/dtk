/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GObject signal compatibility test (DTK and system GLib 2.90):
 * 10-parameter signals via emit/emit_by_name/emitv, generic return-value
 * marshalling for all core GValue kinds, G_TYPE_GTYPE and
 * g_param_spec_gtype, GListStore:item-type, swapped callbacks, detailed
 * signals, handler ordering, accumulators (true-handled, first-wins and a
 * custom accumulator), and object/string ownership semantics.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Test value object and boxed type                                    */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_SIGNAL_VALUE (test_signal_value_get_type())
G_DECLARE_FINAL_TYPE(TestSignalValue, test_signal_value, TEST, SIGNAL_VALUE, GObject)
struct _TestSignalValue {
	GObject parent_instance;
};

static gint value_finalized;

G_DEFINE_FINAL_TYPE(TestSignalValue, test_signal_value, G_TYPE_OBJECT)

static void test_signal_value_finalize(GObject *object)
{
	value_finalized++;
	G_OBJECT_CLASS(test_signal_value_parent_class)->finalize(object);
}

static void test_signal_value_class_init(TestSignalValueClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = test_signal_value_finalize;
}

static void test_signal_value_init(TestSignalValue *self)
{
	(void)self;
}

typedef struct {
	gint value;
} TestSignalBoxed;

static gpointer test_boxed_copy(gpointer boxed)
{
	TestSignalBoxed *copy = g_new(TestSignalBoxed, 1);
	copy->value = ((TestSignalBoxed *)boxed)->value;
	return copy;
}

static void test_boxed_free(gpointer boxed)
{
	g_free(boxed);
}

static GType test_signal_boxed_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter(&type_id)) {
		GType t = g_boxed_type_register_static("TestSignalBoxed", test_boxed_copy,
						       test_boxed_free);
		g_once_init_leave(&type_id, (gsize)t);
	}
	return (GType)type_id;
}
#define TEST_TYPE_SIGNAL_BOXED (test_signal_boxed_get_type())

/* ------------------------------------------------------------------ */
/* Emitter with signals for every core return kind                     */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_EMITTER (test_signal_emitter_get_type())
typedef struct _TestSignalEmitter TestSignalEmitter;
typedef struct _TestSignalEmitterClass TestSignalEmitterClass;

struct _TestSignalEmitter {
	GObject parent_instance;
};

struct _TestSignalEmitterClass {
	GObjectClass parent_class;
	gboolean (*get_boolean)(TestSignalEmitter *self);
	gchar (*get_char)(TestSignalEmitter *self);
	guchar (*get_uchar)(TestSignalEmitter *self);
	gint (*get_int)(TestSignalEmitter *self);
	guint (*get_uint)(TestSignalEmitter *self);
	glong (*get_long)(TestSignalEmitter *self);
	gulong (*get_ulong)(TestSignalEmitter *self);
	gint64 (*get_int64)(TestSignalEmitter *self);
	guint64 (*get_uint64)(TestSignalEmitter *self);
	gfloat (*get_float)(TestSignalEmitter *self);
	gdouble (*get_double)(TestSignalEmitter *self);
	gchar *(*get_string)(TestSignalEmitter *self);
	gpointer (*get_pointer)(TestSignalEmitter *self);
	TestSignalValue *(*get_object)(TestSignalEmitter *self);
	GVariant *(*get_variant)(TestSignalEmitter *self);
	TestSignalBoxed *(*get_boxed)(TestSignalEmitter *self);
	GParamSpec *(*get_param)(TestSignalEmitter *self);
	GType (*get_gtype)(TestSignalEmitter *self);
	GTlsProtocolVersion (*get_enum)(TestSignalEmitter *self);
	GTlsCertificateFlags (*get_flags)(TestSignalEmitter *self);
	gboolean (*acc_true_false)(TestSignalEmitter *self);
	gboolean (*acc_true_yes)(TestSignalEmitter *self);
	void (*order_first_cb)(TestSignalEmitter *self);
	void (*order_last_cb)(TestSignalEmitter *self);
	void (*order_cleanup_cb)(TestSignalEmitter *self);
};

GType test_signal_emitter_get_type(void);
G_DEFINE_TYPE(TestSignalEmitter, test_signal_emitter, G_TYPE_OBJECT)

static TestSignalValue *ret_object_target;
static GParamSpec *ret_param_spec;
static gint pointer_marker;

static gboolean default_get_boolean(TestSignalEmitter *self)
{
	(void)self;
	return TRUE;
}

static gchar default_get_char(TestSignalEmitter *self)
{
	(void)self;
	return 'A';
}

static guchar default_get_uchar(TestSignalEmitter *self)
{
	(void)self;
	return 200;
}

static gint default_get_int(TestSignalEmitter *self)
{
	(void)self;
	return 42;
}

static guint default_get_uint(TestSignalEmitter *self)
{
	(void)self;
	return 43;
}

static glong default_get_long(TestSignalEmitter *self)
{
	(void)self;
	return -44L;
}

static gulong default_get_ulong(TestSignalEmitter *self)
{
	(void)self;
	return 45UL;
}

static gint64 default_get_int64(TestSignalEmitter *self)
{
	(void)self;
	return -(gint64)5000000000LL;
}

static guint64 default_get_uint64(TestSignalEmitter *self)
{
	(void)self;
	return (guint64)5000000000ULL;
}

static gfloat default_get_float(TestSignalEmitter *self)
{
	(void)self;
	return 1.5f;
}

static gdouble default_get_double(TestSignalEmitter *self)
{
	(void)self;
	return 2.25;
}

static gchar *default_get_string(TestSignalEmitter *self)
{
	(void)self;
	return g_strdup("class-string");
}

static gpointer default_get_pointer(TestSignalEmitter *self)
{
	(void)self;
	return &pointer_marker;
}

static TestSignalValue *default_get_object(TestSignalEmitter *self)
{
	(void)self;
	return ret_object_target ? g_object_ref(ret_object_target) : NULL;
}

static GVariant *default_get_variant(TestSignalEmitter *self)
{
	(void)self;
	return g_variant_ref_sink(g_variant_new_int32(321));
}

static TestSignalBoxed *default_get_boxed(TestSignalEmitter *self)
{
	(void)self;
	TestSignalBoxed *boxed = g_new(TestSignalBoxed, 1);
	boxed->value = 55;
	return boxed;
}

static GParamSpec *default_get_param(TestSignalEmitter *self)
{
	(void)self;
	return ret_param_spec ? g_param_spec_ref(ret_param_spec) : NULL;
}

static GType default_get_gtype(TestSignalEmitter *self)
{
	(void)self;
	return G_TYPE_STRING;
}

static GTlsProtocolVersion default_get_enum(TestSignalEmitter *self)
{
	(void)self;
	return G_TLS_PROTOCOL_VERSION_TLS_1_3;
}

static GTlsCertificateFlags default_get_flags(TestSignalEmitter *self)
{
	(void)self;
	return G_TLS_CERTIFICATE_UNKNOWN_CA | G_TLS_CERTIFICATE_BAD_IDENTITY;
}

static gint acc_class_calls;

static gboolean default_acc_true_false(TestSignalEmitter *self)
{
	(void)self;
	acc_class_calls++;
	return FALSE;
}

static gboolean default_acc_true_yes(TestSignalEmitter *self)
{
	(void)self;
	acc_class_calls++;
	return TRUE;
}

static char order_log[128];
static void order_add(const gchar *what)
{
	if (order_log[0] != '\0')
		g_strlcat(order_log, ",", sizeof(order_log));
	g_strlcat(order_log, what, sizeof(order_log));
}

static void order_first_class(TestSignalEmitter *self)
{
	(void)self;
	order_add("class");
}

static void order_last_class(TestSignalEmitter *self)
{
	(void)self;
	order_add("class");
}

static void order_cleanup_class(TestSignalEmitter *self)
{
	(void)self;
	order_add("cleanup");
}

typedef struct {
	gint calls;
	gboolean saw_first_run;
	gint last_stage;
} CustomAccState;
static CustomAccState custom_acc_state;

static gboolean custom_accumulator(GSignalInvocationHint *ihint, GValue *return_accu,
				   const GValue *handler_return, gpointer data)
{
	CustomAccState *state = data;
	assert(state == &custom_acc_state);
	if (state->calls == 0)
		assert((ihint->run_type & G_SIGNAL_ACCUMULATOR_FIRST_RUN) != 0);
	else
		assert((ihint->run_type & G_SIGNAL_ACCUMULATOR_FIRST_RUN) == 0);
	if (ihint->run_type & G_SIGNAL_ACCUMULATOR_FIRST_RUN)
		state->saw_first_run = TRUE;
	state->last_stage = ihint->run_type &
		(G_SIGNAL_RUN_FIRST | G_SIGNAL_RUN_LAST | G_SIGNAL_RUN_CLEANUP);
	state->calls++;
	gint current = g_value_get_int(return_accu);
	g_value_set_int(return_accu, current + g_value_get_int(handler_return));
	return TRUE;
}

static void test_signal_emitter_class_init(TestSignalEmitterClass *klass)
{
	klass->get_boolean = default_get_boolean;
	klass->get_char = default_get_char;
	klass->get_uchar = default_get_uchar;
	klass->get_int = default_get_int;
	klass->get_uint = default_get_uint;
	klass->get_long = default_get_long;
	klass->get_ulong = default_get_ulong;
	klass->get_int64 = default_get_int64;
	klass->get_uint64 = default_get_uint64;
	klass->get_float = default_get_float;
	klass->get_double = default_get_double;
	klass->get_string = default_get_string;
	klass->get_pointer = default_get_pointer;
	klass->get_object = default_get_object;
	klass->get_variant = default_get_variant;
	klass->get_boxed = default_get_boxed;
	klass->get_param = default_get_param;
	klass->get_gtype = default_get_gtype;
	klass->get_enum = default_get_enum;
	klass->get_flags = default_get_flags;
	klass->acc_true_false = default_acc_true_false;
	klass->acc_true_yes = default_acc_true_yes;
	klass->order_first_cb = order_first_class;
	klass->order_last_cb = order_last_class;
	klass->order_cleanup_cb = order_cleanup_class;

	GType type = G_TYPE_FROM_CLASS(klass);
	GSignalFlags run_first = G_SIGNAL_RUN_FIRST;

#define REG_RET(name, field, ret_type) \
	g_signal_new(name, type, run_first, G_STRUCT_OFFSET(TestSignalEmitterClass, field), \
		     NULL, NULL, NULL, ret_type, 0)
	REG_RET("ret-boolean", get_boolean, G_TYPE_BOOLEAN);
	REG_RET("ret-char", get_char, G_TYPE_CHAR);
	REG_RET("ret-uchar", get_uchar, G_TYPE_UCHAR);
	REG_RET("ret-int", get_int, G_TYPE_INT);
	REG_RET("ret-uint", get_uint, G_TYPE_UINT);
	REG_RET("ret-long", get_long, G_TYPE_LONG);
	REG_RET("ret-ulong", get_ulong, G_TYPE_ULONG);
	REG_RET("ret-int64", get_int64, G_TYPE_INT64);
	REG_RET("ret-uint64", get_uint64, G_TYPE_UINT64);
	REG_RET("ret-float", get_float, G_TYPE_FLOAT);
	REG_RET("ret-double", get_double, G_TYPE_DOUBLE);
	REG_RET("ret-string", get_string, G_TYPE_STRING);
	REG_RET("ret-pointer", get_pointer, G_TYPE_POINTER);
	REG_RET("ret-object", get_object, G_TYPE_OBJECT);
	REG_RET("ret-gtype", get_gtype, G_TYPE_GTYPE);
	REG_RET("ret-enum", get_enum, G_TYPE_TLS_PROTOCOL_VERSION);
	REG_RET("ret-flags", get_flags, G_TYPE_TLS_CERTIFICATE_FLAGS);
#undef REG_RET
	g_signal_new("ret-variant", type, run_first,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, get_variant), NULL, NULL, NULL,
		     G_TYPE_VARIANT, 0);
	g_signal_new("ret-boxed", type, run_first,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, get_boxed), NULL, NULL, NULL,
		     TEST_TYPE_SIGNAL_BOXED, 0);
	g_signal_new("ret-param", type, run_first,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, get_param), NULL, NULL, NULL,
		     G_TYPE_PARAM, 0);

	g_signal_new("plain-int", type, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_INT, 0);

	g_signal_new("many-params", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 10, G_TYPE_INT, G_TYPE_STRING, G_TYPE_BOOLEAN,
		     G_TYPE_DOUBLE, G_TYPE_UINT, G_TYPE_OBJECT, G_TYPE_GTYPE, G_TYPE_INT64,
		     G_TYPE_POINTER, G_TYPE_FLOAT);
	g_signal_new("static-string", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_STRING | G_SIGNAL_TYPE_STATIC_SCOPE);
	g_signal_new("detail-signal", type,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_DETAILED, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_INT);
	g_signal_new("clicked", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 0);

	g_signal_new("acc-true", type, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, acc_true_false),
		     g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 0);
	g_signal_new("acc-true-default", type, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, acc_true_yes),
		     g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 0);
	g_signal_new("acc-first", type, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, get_int),
		     g_signal_accumulator_first_wins, NULL, NULL, G_TYPE_INT, 0);
	g_signal_new("acc-custom", type, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, get_int),
		     custom_accumulator, &custom_acc_state, NULL, G_TYPE_INT, 0);
	g_signal_new("order-first", type, G_SIGNAL_RUN_FIRST,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, order_first_cb), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("order-last", type, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, order_last_cb), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("order-cleanup", type, G_SIGNAL_RUN_LAST | G_SIGNAL_RUN_CLEANUP,
		     G_STRUCT_OFFSET(TestSignalEmitterClass, order_cleanup_cb), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
}

static void test_signal_emitter_init(TestSignalEmitter *self)
{
	(void)self;
}

/* ------------------------------------------------------------------ */
/* Return kind tests                                                   */
/* ------------------------------------------------------------------ */

static gboolean ret_false_bool(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return FALSE;
}

static gchar *ret_handler_string(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return g_strdup("handler-string");
}

static TestSignalValue *ret_handler_object(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return ret_object_target ? g_object_ref(ret_object_target) : NULL;
}

static GVariant *ret_handler_variant(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return g_variant_ref_sink(g_variant_new_int32(654));
}

static gfloat ret_handler_float(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return 9.5f;
}

static gint ret_handler_int(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return 777;
}

static gint ret_handler_int_late(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	return 888;
}

static void test_return_kinds(void)
{
	TestSignalEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);
	gboolean b = FALSE;
	gchar c = 0;
	guchar uc = 0;
	gint i = 0;
	guint u = 0;
	glong l = 0;
	gulong ul = 0;
	gint64 i64 = 0;
	guint64 u64 = 0;
	gfloat f = 0.0f;
	gdouble d = 0.0;
	gchar *s = NULL;
	gpointer p = NULL;
	GType gt = 0;
	GTlsProtocolVersion ev = G_TLS_PROTOCOL_VERSION_UNKNOWN;
	GTlsCertificateFlags fl = G_TLS_CERTIFICATE_NO_FLAGS;

	assert(g_signal_lookup("ret-int", TEST_TYPE_EMITTER) != 0);

	g_signal_emit_by_name(em, "ret-boolean", &b);
	assert(b == TRUE);
	g_signal_emit_by_name(em, "ret-char", &c);
	assert(c == 'A');
	g_signal_emit_by_name(em, "ret-uchar", &uc);
	assert(uc == 200);
	g_signal_emit_by_name(em, "ret-int", &i);
	assert(i == 42);
	g_signal_emit_by_name(em, "ret-uint", &u);
	assert(u == 43);
	g_signal_emit_by_name(em, "ret-long", &l);
	assert(l == -44L);
	g_signal_emit_by_name(em, "ret-ulong", &ul);
	assert(ul == 45UL);
	g_signal_emit_by_name(em, "ret-int64", &i64);
	assert(i64 == -(gint64)5000000000LL);
	g_signal_emit_by_name(em, "ret-uint64", &u64);
	assert(u64 == (guint64)5000000000ULL);
	g_signal_emit_by_name(em, "ret-float", &f);
	assert(f == 1.5f);
	g_signal_emit_by_name(em, "ret-double", &d);
	assert(d == 2.25);
	g_signal_emit_by_name(em, "ret-string", &s);
	assert(s != NULL && strcmp(s, "class-string") == 0);
	g_free(s);
	s = NULL;
	g_signal_emit_by_name(em, "ret-pointer", &p);
	assert(p == &pointer_marker);
	g_signal_emit_by_name(em, "ret-gtype", &gt);
	assert(gt == G_TYPE_STRING);
	g_signal_emit_by_name(em, "ret-enum", &ev);
	assert(ev == G_TLS_PROTOCOL_VERSION_TLS_1_3);
	g_signal_emit_by_name(em, "ret-flags", &fl);
	assert(fl == (G_TLS_CERTIFICATE_UNKNOWN_CA | G_TLS_CERTIFICATE_BAD_IDENTITY));

	/* Handlers override the RUN_FIRST class closure; g_signal_emit too. */
	gulong hbool = g_signal_connect(em, "ret-boolean", G_CALLBACK(ret_false_bool), NULL);
	b = TRUE;
	g_signal_emit(em, g_signal_lookup("ret-boolean", TEST_TYPE_EMITTER), 0, &b);
	assert(b == FALSE);
	g_signal_handler_disconnect(em, hbool);

	gulong hint = g_signal_connect(em, "ret-int", G_CALLBACK(ret_handler_int), NULL);
	guint rid = g_signal_lookup("ret-int", TEST_TYPE_EMITTER);
	g_signal_emit(em, rid, 0, &i);
	assert(i == 777);
	gulong hint2 = g_signal_connect(em, "ret-int", G_CALLBACK(ret_handler_int_late), NULL);
	g_signal_emit(em, rid, 0, &i);
	assert(i == 888);
	g_signal_handler_disconnect(em, hint);
	g_signal_handler_disconnect(em, hint2);

	gulong hstr = g_signal_connect(em, "ret-string", G_CALLBACK(ret_handler_string), NULL);
	g_signal_emit_by_name(em, "ret-string", &s);
	assert(s != NULL && strcmp(s, "handler-string") == 0);
	g_free(s);
	s = NULL;
	g_signal_handler_disconnect(em, hstr);

	gulong hflt = g_signal_connect(em, "ret-float", G_CALLBACK(ret_handler_float), NULL);
	g_signal_emit_by_name(em, "ret-float", &f);
	assert(f == 9.5f);
	g_signal_handler_disconnect(em, hflt);

	gulong hvar = g_signal_connect(em, "ret-variant", G_CALLBACK(ret_handler_variant), NULL);
	GVariant *variant = NULL;
	g_signal_emit_by_name(em, "ret-variant", &variant);
	assert(variant != NULL && g_variant_get_int32(variant) == 654);
	g_variant_unref(variant);
	variant = NULL;
	g_signal_handler_disconnect(em, hvar);
	g_signal_emit_by_name(em, "ret-variant", &variant);
	assert(variant != NULL && g_variant_get_int32(variant) == 321);
	g_variant_unref(variant);

	TestSignalBoxed *boxed = NULL;
	g_signal_emit_by_name(em, "ret-boxed", &boxed);
	assert(boxed != NULL && boxed->value == 55);
	g_boxed_free(TEST_TYPE_SIGNAL_BOXED, boxed);

	ret_param_spec = g_param_spec_int("test-ret-param", "Param", "Param", 0, 100, 5,
					  G_PARAM_READABLE);
	g_param_spec_ref_sink(ret_param_spec);
	GParamSpec *out_param = NULL;
	g_signal_emit_by_name(em, "ret-param", &out_param);
	assert(out_param == ret_param_spec);
	g_param_spec_unref(out_param);
	g_param_spec_unref(ret_param_spec);
	ret_param_spec = NULL;

	/* Object return: class closure and handler each return a full ref. */
	value_finalized = 0;
	TestSignalValue *value = g_object_new(TEST_TYPE_SIGNAL_VALUE, NULL);
	ret_object_target = value;
	TestSignalValue *out_obj = NULL;
	g_signal_emit_by_name(em, "ret-object", &out_obj);
	assert(out_obj == value);
	g_object_unref(out_obj);
	out_obj = NULL;
	assert(value_finalized == 0);
	gulong hobj = g_signal_connect(em, "ret-object", G_CALLBACK(ret_handler_object), NULL);
	g_signal_emit_by_name(em, "ret-object", &out_obj);
	assert(out_obj == value);
	g_object_unref(out_obj);
	out_obj = NULL;
	assert(value_finalized == 0);
	g_object_unref(value);
	assert(value_finalized == 1);
	ret_object_target = NULL;
	(void)hobj;

	g_object_unref(em);
}

/* ------------------------------------------------------------------ */
/* Many-parameter signals and swapped callbacks                        */
/* ------------------------------------------------------------------ */

typedef struct {
	gint i;
	gchar s[32];
	gboolean b;
	gdouble d;
	guint u;
	TestSignalValue *obj;
	GType gt;
	gint64 i64;
	gpointer p;
	gfloat f;
	TestSignalEmitter *self;
	gint calls;
} ManyLog;

static void on_many(TestSignalEmitter *self, gint i, const gchar *s, gboolean b,
		    gdouble d, guint u, TestSignalValue *obj, GType gt, gint64 i64,
		    gpointer p, gfloat f, gpointer data)
{
	(void)self;
	ManyLog *log = data;
	log->i = i;
	g_strlcpy(log->s, s ? s : "", sizeof(log->s));
	log->b = b;
	log->d = d;
	log->u = u;
	log->obj = obj;
	log->gt = gt;
	log->i64 = i64;
	log->p = p;
	log->f = f;
	log->calls++;
}

static void on_many_swapped(gpointer data, gint i, const gchar *s, gboolean b,
			    gdouble d, guint u, TestSignalValue *obj, GType gt,
			    gint64 i64, gpointer p, gfloat f, TestSignalEmitter *self)
{
	ManyLog *log = data;
	log->i = i;
	g_strlcpy(log->s, s ? s : "", sizeof(log->s));
	log->b = b;
	log->d = d;
	log->u = u;
	log->obj = obj;
	log->gt = gt;
	log->i64 = i64;
	log->p = p;
	log->f = f;
	log->self = self;
	log->calls++;
}

static void assert_many_log(const ManyLog *log, TestSignalValue *obj)
{
	assert(log->i == 7);
	assert(strcmp(log->s, "hello") == 0);
	assert(log->b == TRUE);
	assert(log->d == 3.25);
	assert(log->u == 9);
	assert(log->obj == obj);
	assert(log->gt == G_TYPE_STRING);
	assert(log->i64 == -(gint64)123456789012LL);
	assert(log->p == &pointer_marker);
	assert(log->f == 4.5f);
}

static void test_many_params(void)
{
	TestSignalEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);
	TestSignalValue *obj = g_object_new(TEST_TYPE_SIGNAL_VALUE, NULL);
	ManyLog log = { 0 };
	ManyLog log2 = { 0 };
	guint id = g_signal_lookup("many-params", TEST_TYPE_EMITTER);
	assert(id != 0);

	gulong h = g_signal_connect(em, "many-params", G_CALLBACK(on_many), &log);
	g_signal_emit(em, id, 0, 7, "hello", TRUE, 3.25, 9u, obj, G_TYPE_STRING,
		      (gint64)-123456789012LL, &pointer_marker, 4.5f);
	assert(log.calls == 1);
	assert_many_log(&log, obj);

	memset(&log, 0, sizeof(log));
	g_signal_emit_by_name(em, "many-params", 7, "hello", TRUE, 3.25, 9u, obj,
			      G_TYPE_STRING, (gint64)-123456789012LL, &pointer_marker, 4.5f);
	assert(log.calls == 1);
	assert_many_log(&log, obj);

	memset(&log, 0, sizeof(log));
	GValue vals[11] = { G_VALUE_INIT };
	g_value_init(&vals[0], TEST_TYPE_EMITTER);
	g_value_set_object(&vals[0], em);
	g_value_init(&vals[1], G_TYPE_INT);
	g_value_set_int(&vals[1], 7);
	g_value_init(&vals[2], G_TYPE_STRING);
	g_value_set_string(&vals[2], "hello");
	g_value_init(&vals[3], G_TYPE_BOOLEAN);
	g_value_set_boolean(&vals[3], TRUE);
	g_value_init(&vals[4], G_TYPE_DOUBLE);
	g_value_set_double(&vals[4], 3.25);
	g_value_init(&vals[5], G_TYPE_UINT);
	g_value_set_uint(&vals[5], 9);
	g_value_init(&vals[6], G_TYPE_OBJECT);
	g_value_set_object(&vals[6], obj);
	g_value_init(&vals[7], G_TYPE_GTYPE);
	g_value_set_gtype(&vals[7], G_TYPE_STRING);
	g_value_init(&vals[8], G_TYPE_INT64);
	g_value_set_int64(&vals[8], -(gint64)123456789012LL);
	g_value_init(&vals[9], G_TYPE_POINTER);
	g_value_set_pointer(&vals[9], &pointer_marker);
	g_value_init(&vals[10], G_TYPE_FLOAT);
	g_value_set_float(&vals[10], 4.5f);
	g_signal_emitv(vals, id, 0, NULL);
	assert(log.calls == 1);
	assert_many_log(&log, obj);
	for (guint k = 0; k < 11; k++)
		g_value_unset(&vals[k]);

	/* Swapped callback receives (data, params..., instance). */
	gulong hs = g_signal_connect_swapped(em, "many-params", G_CALLBACK(on_many_swapped),
					     &log2);
	assert(hs != 0);
	g_signal_emit_by_name(em, "many-params", 7, "hello", TRUE, 3.25, 9u, obj,
			      G_TYPE_STRING, (gint64)-123456789012LL, &pointer_marker, 4.5f);
	assert(log2.calls == 1);
	assert(log2.self == em);
	assert_many_log(&log2, obj);
	assert(g_signal_handlers_disconnect_by_func(em, G_CALLBACK(on_many_swapped), &log2) == 1);
	g_signal_emit_by_name(em, "many-params", 7, "hello", TRUE, 3.25, 9u, obj,
			      G_TYPE_STRING, (gint64)-123456789012LL, &pointer_marker, 4.5f);
	assert(log2.calls == 1);

	g_signal_handler_disconnect(em, h);
	g_object_unref(obj);
	g_object_unref(em);
}

/* ------------------------------------------------------------------ */
/* Static string, detailed signals, swapped zero-param callbacks       */
/* ------------------------------------------------------------------ */

static const gchar *static_recv;
static void on_static_string(TestSignalEmitter *self, const gchar *text, gpointer data)
{
	(void)self;
	(void)data;
	static_recv = text;
}

static gint detail_alpha_count, detail_any_count, detail_last;
static void on_detail_alpha(TestSignalEmitter *self, gint value, gpointer data)
{
	(void)self;
	(void)data;
	detail_alpha_count++;
	detail_last = value;
}

static void on_detail_any(TestSignalEmitter *self, gint value, gpointer data)
{
	(void)self;
	(void)data;
	detail_any_count++;
	detail_last = value;
}

typedef struct {
	TestSignalEmitter *self;
	gint calls;
} SwappedCtx;

static void on_clicked_swapped(gpointer data, TestSignalEmitter *self)
{
	SwappedCtx *ctx = data;
	ctx->self = self;
	ctx->calls++;
}

static void test_swapped_and_details(void)
{
	TestSignalEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);
	static const gchar literal[] = "static-literal";
	gulong hs = g_signal_connect(em, "static-string", G_CALLBACK(on_static_string), NULL);
	g_signal_emit_by_name(em, "static-string", literal);
	assert(static_recv == literal);
	g_signal_handler_disconnect(em, hs);

	gulong ha = g_signal_connect(em, "detail-signal::alpha", G_CALLBACK(on_detail_alpha),
				     NULL);
	gulong hany = g_signal_connect(em, "detail-signal", G_CALLBACK(on_detail_any), NULL);
	guint did = g_signal_lookup("detail-signal", TEST_TYPE_EMITTER);
	g_signal_emit_by_name(em, "detail-signal::alpha", 5);
	assert(detail_alpha_count == 1 && detail_any_count == 1 && detail_last == 5);
	g_signal_emit_by_name(em, "detail-signal::beta", 6);
	assert(detail_alpha_count == 1 && detail_any_count == 2 && detail_last == 6);
	g_signal_emit(em, did, g_quark_from_static_string("alpha"), 7);
	assert(detail_alpha_count == 2 && detail_any_count == 3 && detail_last == 7);
	g_signal_handler_disconnect(em, ha);
	g_signal_handler_disconnect(em, hany);

	SwappedCtx ctx = { NULL, 0 };
	gulong hc = g_signal_connect_swapped(em, "clicked", G_CALLBACK(on_clicked_swapped), &ctx);
	g_signal_emit_by_name(em, "clicked");
	assert(ctx.calls == 1 && ctx.self == em);
	assert(g_signal_handlers_disconnect_by_func(em, G_CALLBACK(on_clicked_swapped), &ctx) == 1);
	g_signal_emit_by_name(em, "clicked");
	assert(ctx.calls == 1);
	assert(g_signal_handler_is_connected(em, hc) == FALSE);
	g_object_unref(em);
}

/* ------------------------------------------------------------------ */
/* emitv return ownership and no-handler semantics                     */
/* ------------------------------------------------------------------ */

static void test_emitv_returns(void)
{
	TestSignalEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);
	GValue inst = G_VALUE_INIT;
	g_value_init(&inst, TEST_TYPE_EMITTER);
	g_value_set_object(&inst, em);

	/* String return replaces an existing return GValue value. */
	guint str_id = g_signal_lookup("ret-string", TEST_TYPE_EMITTER);
	GValue sr = G_VALUE_INIT;
	g_value_init(&sr, G_TYPE_STRING);
	g_value_set_string(&sr, "before");
	g_signal_emitv(&inst, str_id, 0, &sr);
	assert(G_VALUE_HOLDS_STRING(&sr));
	const gchar *sval = g_value_get_string(&sr);
	assert(sval != NULL && strcmp(sval, "class-string") == 0);
	g_value_unset(&sr);

	/* Object return through emitv owns the class handler reference. */
	value_finalized = 0;
	TestSignalValue *value = g_object_new(TEST_TYPE_SIGNAL_VALUE, NULL);
	ret_object_target = value;
	guint obj_id = g_signal_lookup("ret-object", TEST_TYPE_EMITTER);
	GValue orv = G_VALUE_INIT;
	g_value_init(&orv, G_TYPE_OBJECT);
	g_signal_emitv(&inst, obj_id, 0, &orv);
	assert(g_value_get_object(&orv) == value);
	g_value_unset(&orv);
	assert(value_finalized == 0);
	g_object_unref(value);
	assert(value_finalized == 1);
	ret_object_target = NULL;

	/* No handlers: emitv leaves the initialized return value untouched. */
	guint plain_id = g_signal_lookup("plain-int", TEST_TYPE_EMITTER);
	GValue ir = G_VALUE_INIT;
	g_value_init(&ir, G_TYPE_INT);
	g_value_set_int(&ir, 77);
	g_signal_emitv(&inst, plain_id, 0, &ir);
	assert(g_value_get_int(&ir) == 77);
	g_value_unset(&ir);

	/* Varargs emit resets to the default value when there are no handlers. */
	gint outi = 99;
	g_signal_emit_by_name(em, "plain-int", &outi);
	assert(outi == 0);
	guint64 outu64 = 99;
	g_signal_emit_by_name(em, "ret-uint64", &outu64);
	assert(outu64 == (guint64)5000000000ULL);

	g_value_unset(&inst);
	g_object_unref(em);
}

/* ------------------------------------------------------------------ */
/* Ordering and accumulators                                           */
/* ------------------------------------------------------------------ */

static void on_order_normal(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	order_add((const gchar *)data);
}

static void on_order_stop(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	order_add("stop");
	g_signal_stop_emission_by_name(self, "order-cleanup");
}

static gboolean acc_hfalse_called;
static gboolean acc_htrue_called;
static gboolean acc_hafter_called;
static gboolean acc_hfalse(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	acc_hfalse_called = TRUE;
	return FALSE;
}
static gboolean acc_htrue(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	acc_htrue_called = TRUE;
	return TRUE;
}
static gboolean acc_hafter(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	acc_hafter_called = TRUE;
	return FALSE;
}

static gint fw_h1_calls, fw_h2_calls;
static gint fw_h1(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	fw_h1_calls++;
	return 100;
}
static gint fw_h2(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	fw_h2_calls++;
	return 200;
}

static gint custom_h20_calls, custom_h30_calls;
static gint custom_h20(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	custom_h20_calls++;
	return 20;
}
static gint custom_h30(TestSignalEmitter *self, gpointer data)
{
	(void)self;
	(void)data;
	custom_h30_calls++;
	return 30;
}

static void test_ordering(void)
{
	TestSignalEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);
	gulong hn1 = g_signal_connect(em, "order-first", G_CALLBACK(on_order_normal),
				      (gpointer)"n1");
	gulong hn2 = g_signal_connect(em, "order-first", G_CALLBACK(on_order_normal),
				      (gpointer)"n2");
	gulong ha = g_signal_connect_after(em, "order-first", G_CALLBACK(on_order_normal),
					   (gpointer)"a");
	order_log[0] = '\0';
	g_signal_emit_by_name(em, "order-first");
	assert(strcmp(order_log, "class,n1,n2,a") == 0);
	g_signal_handler_disconnect(em, hn1);
	g_signal_handler_disconnect(em, hn2);
	g_signal_handler_disconnect(em, ha);

	hn1 = g_signal_connect(em, "order-last", G_CALLBACK(on_order_normal), (gpointer)"n");
	ha = g_signal_connect_after(em, "order-last", G_CALLBACK(on_order_normal), (gpointer)"a");
	order_log[0] = '\0';
	g_signal_emit_by_name(em, "order-last");
	assert(strcmp(order_log, "n,class,a") == 0);
	g_signal_handler_disconnect(em, hn1);
	g_signal_handler_disconnect(em, ha);

	hn1 = g_signal_connect(em, "order-cleanup", G_CALLBACK(on_order_stop), NULL);
	order_log[0] = '\0';
	g_signal_emit_by_name(em, "order-cleanup");
	assert(strcmp(order_log, "stop,cleanup") == 0);
	g_signal_handler_disconnect(em, hn1);
	g_object_unref(em);
}

static void test_accumulators(void)
{
	TestSignalEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);

	/* true-handled: false handlers continue; true stops before RUN_LAST class. */
	acc_class_calls = 0;
	acc_hfalse_called = acc_htrue_called = acc_hafter_called = FALSE;
	gboolean result = FALSE;
	g_signal_emit_by_name(em, "acc-true", &result);
	assert(result == FALSE && acc_class_calls == 1);
	gulong hf = g_signal_connect(em, "acc-true", G_CALLBACK(acc_hfalse), NULL);
	gulong ht = g_signal_connect(em, "acc-true", G_CALLBACK(acc_htrue), NULL);
	gulong ha = g_signal_connect(em, "acc-true", G_CALLBACK(acc_hafter), NULL);
	acc_class_calls = 0;
	acc_hfalse_called = acc_htrue_called = acc_hafter_called = FALSE;
	result = FALSE;
	g_signal_emit_by_name(em, "acc-true", &result);
	assert(result == TRUE);
	assert(acc_hfalse_called && acc_htrue_called && !acc_hafter_called);
	assert(acc_class_calls == 0);
	g_signal_handler_disconnect(em, hf);
	g_signal_handler_disconnect(em, ht);
	g_signal_handler_disconnect(em, ha);

	/* All handlers false -> class RUN_LAST handler still runs and wins. */
	acc_class_calls = 0;
	gulong hfd = g_signal_connect(em, "acc-true-default", G_CALLBACK(acc_hfalse), NULL);
	result = FALSE;
	g_signal_emit_by_name(em, "acc-true-default", &result);
	assert(result == TRUE && acc_class_calls == 1);
	g_signal_handler_disconnect(em, hfd);

	/* first-wins keeps the first handler value and stops emission. */
	gulong f1 = g_signal_connect(em, "acc-first", G_CALLBACK(fw_h1), NULL);
	gulong f2 = g_signal_connect(em, "acc-first", G_CALLBACK(fw_h2), NULL);
	fw_h1_calls = fw_h2_calls = 0;
	gint ival = 0;
	g_signal_emit_by_name(em, "acc-first", &ival);
	assert(ival == 100 && fw_h1_calls == 1 && fw_h2_calls == 0);
	g_signal_handler_disconnect(em, f1);
	g_signal_handler_disconnect(em, f2);
	fw_h1_calls = fw_h2_calls = 0;
	g_signal_emit_by_name(em, "acc-first", &ival);
	assert(ival == 42 && fw_h1_calls == 0 && fw_h2_calls == 0);

	/* Custom accumulator sees FIRST_RUN once and sums handler + class values. */
	memset(&custom_acc_state, 0, sizeof(custom_acc_state));
	gulong c1 = g_signal_connect(em, "acc-custom", G_CALLBACK(custom_h20), NULL);
	gulong c2 = g_signal_connect(em, "acc-custom", G_CALLBACK(custom_h30), NULL);
	custom_h20_calls = custom_h30_calls = 0;
	ival = 0;
	g_signal_emit_by_name(em, "acc-custom", &ival);
	assert(ival == 92);
	assert(custom_acc_state.calls == 3 && custom_acc_state.saw_first_run);
	assert(custom_acc_state.last_stage == G_SIGNAL_RUN_LAST);
	assert(custom_h20_calls == 1 && custom_h30_calls == 1);
	g_signal_handler_disconnect(em, c1);
	g_signal_handler_disconnect(em, c2);
	g_object_unref(em);
}

/* ------------------------------------------------------------------ */
/* G_TYPE_GTYPE and GListStore item-type                               */
/* ------------------------------------------------------------------ */

static void test_gtype_values(void)
{
	GType gtype_type = G_TYPE_GTYPE;
	assert(gtype_type != 0);
	assert(strcmp(g_type_name(gtype_type), "GType") == 0);
	assert(g_type_from_name("GType") == gtype_type);
	assert(g_type_fundamental(gtype_type) == G_TYPE_POINTER);
	assert(g_type_is_a(gtype_type, G_TYPE_POINTER));
	assert(G_TYPE_IS_DERIVED(gtype_type));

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

	assert(g_value_type_compatible(G_TYPE_GTYPE, G_TYPE_POINTER));
	assert(!g_value_type_compatible(G_TYPE_POINTER, G_TYPE_GTYPE));
	GValue ptr = G_VALUE_INIT;
	g_value_init(&ptr, G_TYPE_POINTER);
	g_value_copy(&v, &ptr);
	assert(g_value_get_pointer(&ptr) == GTYPE_TO_POINTER(G_TYPE_INT));
	g_value_unset(&ptr);
	g_value_unset(&v);

	GParamSpec *pspec = g_param_spec_gtype("gtype-prop", "GType", "A GType property",
					       G_TYPE_OBJECT,
					       G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	assert(pspec != NULL);
	assert(G_IS_PARAM_SPEC_GTYPE(pspec));
	assert(G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_GTYPE);
	assert(G_PARAM_SPEC_GTYPE(pspec)->is_a_type == G_TYPE_OBJECT);
	assert(g_value_get_gtype(g_param_spec_get_default_value(pspec)) == G_TYPE_OBJECT);
	g_param_spec_unref(pspec);

	GListStore *store = g_object_new(G_TYPE_LIST_STORE, "item-type",
					 TEST_TYPE_SIGNAL_VALUE, NULL);
	assert(store != NULL);
	GType item_type = 0;
	g_object_get(store, "item-type", &item_type, NULL);
	assert(item_type == TEST_TYPE_SIGNAL_VALUE);
	assert(g_list_model_get_item_type(G_LIST_MODEL(store)) == TEST_TYPE_SIGNAL_VALUE);
	g_object_unref(store);
}

int main(void)
{
	test_gtype_values();
	test_return_kinds();
	test_many_params();
	test_swapped_and_details();
	test_emitv_returns();
	test_ordering();
	test_accumulators();
	printf("test-signals-extra: OK\n");
	return 0;
}
