/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GObject compatibility test (DTK and system GLib 2.90):
 * interfaces (G_DECLARE_INTERFACE/G_DEFINE_INTERFACE/G_IMPLEMENT_INTERFACE),
 * raw g_type_add_interface_static, G_DEFINE_FINAL_TYPE/ABSTRACT_TYPE,
 * freeze/thaw notify, GWeakRef, g_clear_object/pointer, three-parameter
 * signals, g_signal_emit_by_name and g_signal_emitv.
 */
#include <glib-object.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* G_DECLARE_INTERFACE / G_DEFINE_INTERFACE                            */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_ANIMAL (test_animal_get_type())
G_DECLARE_INTERFACE(TestAnimal, test_animal, TEST, ANIMAL, GObject)
struct _TestAnimalInterface {
	GTypeInterface g_iface;
	const gchar *(*sound)(TestAnimal *self);
	gint (*legs)(TestAnimal *self);
};

static const gchar *default_sound(TestAnimal *self)
{
	(void)self;
	return "?";
}

static gint default_legs(TestAnimal *self)
{
	(void)self;
	return 0;
}

G_DEFINE_INTERFACE(TestAnimal, test_animal, G_TYPE_OBJECT)

static void test_animal_default_init(TestAnimalInterface *iface)
{
	iface->sound = default_sound;
	iface->legs = default_legs;
}

#define TEST_TYPE_DOG (test_dog_get_type())
#define TEST_TYPE_CAT (test_cat_get_type())
#define TEST_TYPE_EMITTER (test_emitter_get_type())
#define TEST_TYPE_ADDER (test_adder_get_type())
#define TEST_TYPE_RAW (test_raw_get_type())

/* ---- Dog implements TestAnimal ---- */
typedef struct {
	GObject parent_instance;
} TestDog;
typedef struct {
	GObjectClass parent_class;
} TestDogClass;

static const gchar *dog_sound(TestAnimal *self)
{
	(void)self;
	return "woof";
}

static gint dog_legs(TestAnimal *self)
{
	(void)self;
	return 4;
}

static void test_dog_animal_init(TestAnimalInterface *iface)
{
	iface->sound = dog_sound;
	iface->legs = dog_legs;
}

G_DEFINE_TYPE_WITH_CODE(TestDog, test_dog, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(TEST_TYPE_ANIMAL, test_dog_animal_init))

static void test_dog_init(TestDog *self)
{
	(void)self;
}

static void test_dog_class_init(TestDogClass *klass)
{
	(void)klass;
}

/* ---- Cat subclasses Dog and overrides part of the interface ---- */
typedef struct {
	TestDog parent_instance;
} TestCat;
typedef struct {
	TestDogClass parent_class;
} TestCatClass;

static gint cat_legs(TestAnimal *self)
{
	(void)self;
	return 4;
}

static void test_cat_animal_init(TestAnimalInterface *iface)
{
	iface->legs = cat_legs;
}

G_DEFINE_TYPE_WITH_CODE(TestCat, test_cat, TEST_TYPE_DOG,
			G_IMPLEMENT_INTERFACE(TEST_TYPE_ANIMAL, test_cat_animal_init))

static void test_cat_init(TestCat *self)
{
	(void)self;
}

static void test_cat_class_init(TestCatClass *klass)
{
	(void)klass;
}

/* ---- Raw g_type_add_interface_static interface ---- */
typedef struct {
	GTypeInterface g_iface;
	const gchar *(*label)(GObject *obj);
} TestNamedIface;

typedef struct {
	GObject parent_instance;
} TestRaw;
typedef struct {
	GObjectClass parent_class;
} TestRawClass;

G_DEFINE_TYPE(TestRaw, test_raw, G_TYPE_OBJECT)

static void test_raw_init(TestRaw *self)
{
	(void)self;
}

static void test_raw_class_init(TestRawClass *klass)
{
	(void)klass;
}

static const gchar *raw_label(GObject *obj)
{
	(void)obj;
	return "raw";
}

static void test_named_default_init(gpointer iface, gpointer data)
{
	(void)data;
	((TestNamedIface *)iface)->label = raw_label;
}

static void test_raw_named_init(gpointer iface, gpointer data)
{
	(void)iface;
	(void)data;
}

static gpointer interface_peek_parent_helper(gpointer iface)
{
	return g_type_interface_peek_parent(iface);
}

static void test_interfaces(void)
{
	TestDog *dog = g_object_new(TEST_TYPE_DOG, NULL);
	assert(dog != NULL);
	assert(TEST_IS_ANIMAL(dog));
	assert(TEST_ANIMAL(dog) != NULL);
	TestAnimalInterface *dog_iface = TEST_ANIMAL_GET_IFACE(dog);
	assert(dog_iface != NULL);
	assert(dog_iface->sound != NULL && strcmp(dog_iface->sound((TestAnimal *)dog), "woof") == 0);
	assert(dog_iface->legs((TestAnimal *)dog) == 4);
	assert(g_type_is_a(TEST_TYPE_DOG, TEST_TYPE_ANIMAL));
	assert(g_type_is_a(TEST_TYPE_ANIMAL, G_TYPE_OBJECT));
	assert(G_TYPE_IS_INTERFACE(TEST_TYPE_ANIMAL));
	assert(!G_TYPE_IS_INTERFACE(TEST_TYPE_DOG));
	assert(g_type_interface_peek(G_OBJECT_GET_CLASS(dog), TEST_TYPE_ANIMAL) == dog_iface);
	assert(g_type_interface_peek(G_OBJECT_GET_CLASS(dog), G_TYPE_INITIALLY_UNOWNED) == NULL);
	assert(interface_peek_parent_helper(dog_iface) == NULL);

	TestCat *cat = g_object_new(TEST_TYPE_CAT, NULL);
	assert(cat != NULL);
	assert(TEST_IS_ANIMAL(cat));
	assert(G_TYPE_CHECK_INSTANCE_TYPE(cat, TEST_TYPE_DOG));
	assert(G_TYPE_CHECK_INSTANCE_TYPE(cat, TEST_TYPE_ANIMAL));
	TestAnimalInterface *cat_iface = TEST_ANIMAL_GET_IFACE(cat);
	assert(cat_iface != NULL);
	assert(cat_iface->sound((TestAnimal *)cat) != NULL &&
	       strcmp(cat_iface->sound((TestAnimal *)cat), "woof") == 0);
	assert(cat_iface->legs((TestAnimal *)cat) == 4);
	TestAnimalInterface *cat_parent = interface_peek_parent_helper(cat_iface);
	assert(cat_parent != NULL);
	assert(cat_parent->sound((TestAnimal *)dog) != NULL &&
	       strcmp(cat_parent->sound((TestAnimal *)dog), "woof") == 0);
	g_object_unref(cat);
	g_object_unref(dog);

	/* Raw interface registration via g_type_add_interface_static */
	GTypeInfo info;
	memset(&info, 0, sizeof(info));
	info.class_size = (guint16)sizeof(TestNamedIface);
	info.class_init = test_named_default_init;
	GType raw_type = test_raw_get_type();
	GType named_type = g_type_register_static(G_TYPE_INTERFACE, "TestNamedRaw", &info, 0);
	assert(named_type != 0);
	assert(G_TYPE_IS_INTERFACE(named_type));
	GInterfaceInfo iface_info = {
		.interface_init = test_raw_named_init,
		.interface_finalize = NULL,
		.interface_data = NULL
	};
	g_type_add_interface_static(raw_type, named_type, &iface_info);
	TestRaw *raw = g_object_new(raw_type, NULL);
	assert(raw != NULL);
	assert(g_type_is_a(raw_type, named_type));
	TestNamedIface *raw_iface = g_type_interface_peek(G_OBJECT_GET_CLASS(raw), named_type);
	assert(raw_iface != NULL);
	assert(raw_iface->label(G_OBJECT(raw)) != NULL &&
	       strcmp(raw_iface->label(G_OBJECT(raw)), "raw") == 0);
	g_object_unref(raw);
}

/* ------------------------------------------------------------------ */
/* G_DECLARE_FINAL_TYPE / G_DEFINE_FINAL_TYPE / properties/notify      */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_BOX (test_box_get_type())
G_DECLARE_FINAL_TYPE(TestBox, test_box, TEST, BOX, GObject)
struct _TestBox {
	GObject parent_instance;
	gint value;
	gchar *name;
};

G_DEFINE_FINAL_TYPE(TestBox, test_box, G_TYPE_OBJECT)

enum {
	BOX_PROP_0,
	BOX_PROP_VALUE,
	BOX_PROP_NAME
};

static void test_box_set_property(GObject *object, guint id, const GValue *value,
				  GParamSpec *pspec)
{
	(void)pspec;
	TestBox *box = (TestBox *)object;
	switch (id) {
	case BOX_PROP_VALUE:
		box->value = g_value_get_int(value);
		break;
	case BOX_PROP_NAME:
		g_free(box->name);
		box->name = g_value_dup_string(value);
		break;
	default:
		break;
	}
}

static void test_box_get_property(GObject *object, guint id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	TestBox *box = (TestBox *)object;
	switch (id) {
	case BOX_PROP_VALUE:
		g_value_set_int(value, box->value);
		break;
	case BOX_PROP_NAME:
		g_value_set_string(value, box->name);
		break;
	default:
		break;
	}
}

static void test_box_finalize(GObject *object)
{
	TestBox *box = (TestBox *)object;
	g_free(box->name);
	G_OBJECT_CLASS(test_box_parent_class)->finalize(object);
}

static void test_box_init(TestBox *self)
{
	self->value = 0;
	self->name = g_strdup("default");
}

static void test_box_class_init(TestBoxClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = test_box_set_property;
	object_class->get_property = test_box_get_property;
	object_class->finalize = test_box_finalize;
	g_object_class_install_property(
		object_class, BOX_PROP_VALUE,
		g_param_spec_int("value", "Value", "Value", -1000, 1000, 0,
				 G_PARAM_READWRITE | G_PARAM_CONSTRUCT));
	g_object_class_install_property(
		object_class, BOX_PROP_NAME,
		g_param_spec_string("name", "Name", "Name", "default",
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT));
}

static void box_notify_cb(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object;
	(void)pspec;
	(*(gint *)data)++;
}

/* Abstract base class test */
#define TEST_TYPE_ABS (test_abs_get_type())
#define TEST_TYPE_CONCRETE (test_concrete_get_type())
typedef struct {
	GObject parent_instance;
} TestAbs;
typedef struct {
	GObjectClass parent_class;
} TestAbsClass;
typedef struct {
	TestAbs parent_instance;
} TestConcrete;
typedef struct {
	TestAbsClass parent_class;
} TestConcreteClass;

G_DEFINE_ABSTRACT_TYPE(TestAbs, test_abs, G_TYPE_OBJECT)

static void test_abs_init(TestAbs *self)
{
	(void)self;
}

static void test_abs_class_init(TestAbsClass *klass)
{
	(void)klass;
}

G_DEFINE_TYPE(TestConcrete, test_concrete, TEST_TYPE_ABS)

static void test_concrete_init(TestConcrete *self)
{
	(void)self;
}

static void test_concrete_class_init(TestConcreteClass *klass)
{
	(void)klass;
}

/* ------------------------------------------------------------------ */
/* Signals (3 params, emit_by_name, emitv with int return)             */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject parent_instance;
} TestEmitter;
typedef struct {
	GObjectClass parent_class;
} TestEmitterClass;

G_DEFINE_TYPE(TestEmitter, test_emitter, G_TYPE_OBJECT)

static void test_emitter_init(TestEmitter *self)
{
	(void)self;
}

static void test_emitter_class_init(TestEmitterClass *klass)
{
	(void)klass;
	g_signal_new("triple", G_TYPE_FROM_CLASS(klass),
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_INT, G_TYPE_STRING);
	g_signal_new("pair", G_TYPE_FROM_CLASS(klass),
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 2, G_TYPE_INT, G_TYPE_INT);
}

static gint triple_a, triple_b;
static gchar triple_s[64];

static void on_triple(TestEmitter *self, gint a, gint b, const gchar *s, gpointer data)
{
	(void)self;
	(void)data;
	triple_a = a;
	triple_b = b;
	g_strlcpy(triple_s, s ? s : "", sizeof(triple_s));
}

static gint pair_a, pair_b;

static void on_pair(TestEmitter *self, gint a, gint b, gpointer data)
{
	(void)self;
	(void)data;
	pair_a = a;
	pair_b = b;
}

typedef struct {
	GObject parent_instance;
} TestAdder;
typedef struct {
	GObjectClass parent_class;
	gint (*sum)(TestAdder *self, gint a, gint b);
} TestAdderClass;

G_DEFINE_TYPE(TestAdder, test_adder, G_TYPE_OBJECT)

static gint adder_sum(TestAdder *self, gint a, gint b)
{
	(void)self;
	return a + b;
}

static void test_adder_init(TestAdder *self)
{
	(void)self;
}

static void test_adder_class_init(TestAdderClass *klass)
{
	klass->sum = adder_sum;
	g_signal_new("sum", G_TYPE_FROM_CLASS(klass),
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS,
		     G_STRUCT_OFFSET(TestAdderClass, sum), NULL, NULL, NULL, G_TYPE_INT, 2,
		     G_TYPE_INT, G_TYPE_INT);
}

static void test_signals(void)
{
	TestEmitter *em = g_object_new(TEST_TYPE_EMITTER, NULL);
	assert(em != NULL);
	g_signal_connect(em, "triple", G_CALLBACK(on_triple), NULL);
	g_signal_connect(em, "pair", G_CALLBACK(on_pair), NULL);
	g_signal_emit_by_name(em, "triple", 3, 4, "abc");
	assert(triple_a == 3 && triple_b == 4 && strcmp(triple_s, "abc") == 0);

	GValue params[3] = { G_VALUE_INIT, G_VALUE_INIT, G_VALUE_INIT };
	g_value_init(&params[0], TEST_TYPE_EMITTER);
	g_value_set_object(&params[0], em);
	g_value_init(&params[1], G_TYPE_INT);
	g_value_set_int(&params[1], 10);
	g_value_init(&params[2], G_TYPE_INT);
	g_value_set_int(&params[2], 20);
	guint pair_id = g_signal_lookup("pair", TEST_TYPE_EMITTER);
	assert(pair_id != 0);
	g_signal_emitv(params, pair_id, 0, NULL);
	assert(pair_a == 10 && pair_b == 20);
	for (guint i = 0; i < 3; i++)
		g_value_unset(&params[i]);
	g_object_unref(em);

	TestAdder *adder = g_object_new(TEST_TYPE_ADDER, NULL);
	GValue sum_params[3] = { G_VALUE_INIT, G_VALUE_INIT, G_VALUE_INIT };
	g_value_init(&sum_params[0], TEST_TYPE_ADDER);
	g_value_set_object(&sum_params[0], adder);
	g_value_init(&sum_params[1], G_TYPE_INT);
	g_value_set_int(&sum_params[1], 3);
	g_value_init(&sum_params[2], G_TYPE_INT);
	g_value_set_int(&sum_params[2], 4);
	GValue rv = G_VALUE_INIT;
	g_value_init(&rv, G_TYPE_INT);
	guint sum_id = g_signal_lookup("sum", TEST_TYPE_ADDER);
	assert(sum_id != 0);
	g_signal_emitv(sum_params, sum_id, 0, &rv);
	assert(G_VALUE_HOLDS_INT(&rv) && g_value_get_int(&rv) == 7);
	g_value_unset(&rv);
	for (guint i = 0; i < 3; i++)
		g_value_unset(&sum_params[i]);
	g_object_unref(adder);
}

static void test_freeze_notify(void)
{
	TestBox *box = g_object_new(TEST_TYPE_BOX, "value", 5, "name", "hello", NULL);
	assert(box != NULL);
	assert(TEST_IS_BOX(box));
	gint value = 0;
	gchar *name = NULL;
	g_object_get(box, "value", &value, "name", &name, NULL);
	assert(value == 5 && strcmp(name, "hello") == 0);
	g_free(name);
	g_object_set(box, "value", 10, NULL);
	g_object_get(box, "value", &value, NULL);
	assert(value == 10);
	assert(G_OBJECT_GET_CLASS(box) != NULL);

	gint count = 0;
	g_signal_connect(box, "notify::value", G_CALLBACK(box_notify_cb), &count);
	g_object_freeze_notify(G_OBJECT(box));
	g_object_freeze_notify(G_OBJECT(box));
	g_object_set(box, "value", 1, NULL);
	g_object_set(box, "value", 2, NULL);
	assert(count == 0);
	g_object_thaw_notify(G_OBJECT(box));
	assert(count == 0);
	g_object_thaw_notify(G_OBJECT(box));
	assert(count >= 1);
	gint baseline = count;
	g_object_set(box, "value", 3, NULL);
	assert(count == baseline + 1);
	g_object_get(box, "value", &value, NULL);
	assert(value == 3);
	g_object_unref(box);

	GWeakRef weak;
	TestBox *obj = g_object_new(TEST_TYPE_BOX, NULL);
	g_weak_ref_init(&weak, obj);
	gpointer strong = g_weak_ref_get(&weak);
	assert(strong == obj);
	g_object_unref(strong);
	g_object_unref(obj);
	assert(g_weak_ref_get(&weak) == NULL);
	g_weak_ref_clear(&weak);

	TestBox *clear_box = g_object_new(TEST_TYPE_BOX, NULL);
	g_clear_object(&clear_box);
	assert(clear_box == NULL);
	gchar *ptr = g_strdup("x");
	g_clear_pointer(&ptr, g_free);
	assert(ptr == NULL);
	gchar *stolen_src = g_strdup("y");
	gchar *stolen = g_steal_pointer(&stolen_src);
	assert(stolen_src == NULL && strcmp(stolen, "y") == 0);
	g_free(stolen);

	assert(G_TYPE_IS_ABSTRACT(TEST_TYPE_ABS));
	assert(!G_TYPE_IS_ABSTRACT(TEST_TYPE_CONCRETE));
	TestConcrete *concrete = g_object_new(TEST_TYPE_CONCRETE, NULL);
	assert(concrete != NULL);
	assert(G_TYPE_CHECK_INSTANCE_TYPE(concrete, TEST_TYPE_ABS));
	g_object_unref(concrete);
}


/* ---- Inherited private data when a subclass has no G_ADD_PRIVATE ---- */
typedef struct {
	TestDog parent_instance;
} TestPrivBase;
typedef struct {
	gint magic;
	gint value;
} TestPrivBasePrivate;
typedef struct {
	TestDogClass parent_class;
} TestPrivBaseClass;

typedef struct {
	TestPrivBase parent_instance;
} TestPrivChild;
typedef struct {
	TestPrivBaseClass parent_class;
} TestPrivChildClass;

typedef struct {
	TestPrivChild parent_instance;
} TestPrivGrandchild;
typedef struct {
	gint child_value;
} TestPrivGrandchildPrivate;
typedef struct {
	TestPrivChildClass parent_class;
} TestPrivGrandchildClass;

#define TEST_TYPE_PRIV_BASE (test_priv_base_get_type())
#define TEST_TYPE_PRIV_CHILD (test_priv_child_get_type())
#define TEST_TYPE_PRIV_GRANDCHILD (test_priv_grandchild_get_type())
GType test_priv_base_get_type(void);
GType test_priv_child_get_type(void);
GType test_priv_grandchild_get_type(void);

G_DEFINE_TYPE_WITH_PRIVATE(TestPrivBase, test_priv_base, TEST_TYPE_DOG)
G_DEFINE_TYPE(TestPrivChild, test_priv_child, TEST_TYPE_PRIV_BASE)
G_DEFINE_TYPE_WITH_PRIVATE(TestPrivGrandchild, test_priv_grandchild,
			   TEST_TYPE_PRIV_CHILD)

static void test_priv_base_init(TestPrivBase *self)
{
	TestPrivBasePrivate *priv = g_type_instance_get_private((GTypeInstance *)self,
								TEST_TYPE_PRIV_BASE);
	assert(priv != NULL);
	priv->magic = 0x5a5a;
	priv->value = 42;
}

static void test_priv_base_class_init(TestPrivBaseClass *klass)
{
	(void)klass;
}

static void test_priv_child_init(TestPrivChild *self)
{
	(void)self;
}

static void test_priv_child_class_init(TestPrivChildClass *klass)
{
	(void)klass;
}

static void test_priv_grandchild_init(TestPrivGrandchild *self)
{
	TestPrivGrandchildPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)self, TEST_TYPE_PRIV_GRANDCHILD);
	assert(priv != NULL);
	priv->child_value = 7;
}

static void test_priv_grandchild_class_init(TestPrivGrandchildClass *klass)
{
	(void)klass;
}

static void test_private_inheritance(void)
{
	TestPrivChild *child = g_object_new(TEST_TYPE_PRIV_CHILD, NULL);
	TestPrivBasePrivate *priv =
		g_type_instance_get_private((GTypeInstance *)child, TEST_TYPE_PRIV_BASE);
	assert(priv != NULL);
	assert(priv->magic == 0x5a5a);
	assert(priv->value == 42);
	g_object_unref(child);

	TestPrivGrandchild *grand = g_object_new(TEST_TYPE_PRIV_GRANDCHILD, NULL);
	priv = g_type_instance_get_private((GTypeInstance *)grand, TEST_TYPE_PRIV_BASE);
	TestPrivGrandchildPrivate *gpriv =
		g_type_instance_get_private((GTypeInstance *)grand, TEST_TYPE_PRIV_GRANDCHILD);
	assert(priv != NULL && gpriv != NULL);
	assert(priv->magic == 0x5a5a && priv->value == 42);
	assert(gpriv->child_value == 7);
	g_object_unref(grand);
}

static void test_binding(void)
{
	TestBox *src = g_object_new(TEST_TYPE_BOX, "value", 12, NULL);
	TestBox *dst = g_object_new(TEST_TYPE_BOX, "value", 0, NULL);
	GBinding *binding = g_object_bind_property(src, "value", dst, "value",
						   G_BINDING_SYNC_CREATE | G_BINDING_BIDIRECTIONAL);
	assert(binding != NULL);
	assert(G_IS_BINDING(binding));
	GObject *bound_src = g_binding_dup_source(binding);
	GObject *bound_dst = g_binding_dup_target(binding);
	assert(bound_src == G_OBJECT(src) && bound_dst == G_OBJECT(dst));
	g_object_unref(bound_src);
	g_object_unref(bound_dst);
	assert(strcmp(g_binding_get_source_property(binding), "value") == 0);
	assert(strcmp(g_binding_get_target_property(binding), "value") == 0);
	assert(g_binding_get_flags(binding) ==
	       (G_BINDING_SYNC_CREATE | G_BINDING_BIDIRECTIONAL));
	gint value = 0;
	g_object_get(dst, "value", &value, NULL);
	assert(value == 12);
	g_object_set(src, "value", 33, NULL);
	g_object_get(dst, "value", &value, NULL);
	assert(value == 33);
	g_object_set(dst, "value", 44, NULL);
	g_object_get(src, "value", &value, NULL);
	assert(value == 44);
	g_binding_unbind(binding);
	g_object_set(src, "value", 55, NULL);
	g_object_get(dst, "value", &value, NULL);
	assert(value == 44);
	g_object_unref(src);
	g_object_unref(dst);

	/* one-way binding without initial sync */
	src = g_object_new(TEST_TYPE_BOX, "value", 7, NULL);
	dst = g_object_new(TEST_TYPE_BOX, "value", 1, NULL);
	binding = g_object_bind_property(src, "value", dst, "value", G_BINDING_DEFAULT);
	assert(binding != NULL);
	g_object_get(dst, "value", &value, NULL);
	assert(value == 1);
	g_object_set(src, "value", 8, NULL);
	g_object_get(dst, "value", &value, NULL);
	assert(value == 8);
	g_object_set(dst, "value", 9, NULL);
	g_object_get(src, "value", &value, NULL);
	assert(value == 8);
	/* object destruction unbinds automatically */
	g_object_unref(src);
	g_object_get(dst, "value", &value, NULL);
	assert(value == 9);
	g_object_unref(dst);
}

int main(void)
{
	test_interfaces();
	test_signals();
	test_freeze_notify();
	test_private_inheritance();
	test_binding();
	printf("test-gobject-extra: OK\n");
	return 0;
}
