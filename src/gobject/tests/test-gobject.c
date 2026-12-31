/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GObject compatibility test (DTK and system GLib/GObject).
 * Covers final/derivable types, private data, construct properties,
 * signals (normal/after/class handlers/stop/disconnect) and floating refs.
 */
#include <glib-object.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static gint constructed_count;
static gint dispose_count;
static gint finalize_count;
static gint default_changed_count;
static gint default_early_count;
static gint base_ping_count;
static gint derived_ping_count;
static gint event_log[64];
static gint event_count;

static void log_event(gint v)
{
	assert(event_count < (gint)G_N_ELEMENTS(event_log));
	event_log[event_count++] = v;
}

/* ------------------------------------------------------------------ */
/* TestAnimal: final type with private data, properties and signals    */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_ANIMAL test_animal_get_type()
G_DECLARE_FINAL_TYPE(TestAnimal, test_animal, TEST, ANIMAL, GObject)

typedef struct {
	gchar *name;
	gint age;
	gdouble weight;
	gboolean alive;
	GObject *companion;
	gint id;
} TestAnimalPrivate;

struct _TestAnimal {
	GObject parent_instance;
};

G_DEFINE_TYPE_WITH_PRIVATE(TestAnimal, test_animal, G_TYPE_OBJECT)

enum {
	PROP_0,
	PROP_NAME,
	PROP_AGE,
	PROP_WEIGHT,
	PROP_ALIVE,
	PROP_COMPANION,
	PROP_ID,
	N_PROPS
};

static GParamSpec *animal_props[N_PROPS];

enum {
	SIG_BIRTHDAY,
	SIG_RENAMED,
	SIG_CHANGED,
	SIG_EARLY,
	SIG_STATUS,
	N_SIGNALS
};

static guint animal_signal_ids[N_SIGNALS];

static void test_animal_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	TestAnimalPrivate *priv = test_animal_get_instance_private(TEST_ANIMAL(object));
	(void)pspec;
	switch (prop_id) {
	case PROP_NAME: {
		const gchar *new_name = g_value_get_string(value);
		if (g_strcmp0(priv->name, new_name) != 0) {
			g_free(priv->name);
			priv->name = g_value_dup_string(value);
		}
		break;
	}
	case PROP_AGE:
		priv->age = g_value_get_int(value);
		break;
	case PROP_WEIGHT:
		priv->weight = g_value_get_double(value);
		break;
	case PROP_ALIVE:
		priv->alive = g_value_get_boolean(value);
		break;
	case PROP_COMPANION: {
		GObject *companion = g_value_get_object(value);
		if (companion != priv->companion) {
			g_clear_object(&priv->companion);
			priv->companion = companion ? g_object_ref(companion) : NULL;
		}
		break;
	}
	case PROP_ID:
		priv->id = g_value_get_int(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void test_animal_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	TestAnimalPrivate *priv = test_animal_get_instance_private(TEST_ANIMAL(object));
	(void)pspec;
	switch (prop_id) {
	case PROP_NAME:
		g_value_set_string(value, priv->name);
		break;
	case PROP_AGE:
		g_value_set_int(value, priv->age);
		break;
	case PROP_WEIGHT:
		g_value_set_double(value, priv->weight);
		break;
	case PROP_ALIVE:
		g_value_set_boolean(value, priv->alive);
		break;
	case PROP_COMPANION:
		g_value_set_object(value, priv->companion);
		break;
	case PROP_ID:
		g_value_set_int(value, priv->id);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void test_animal_dispose(GObject *object)
{
	TestAnimalPrivate *priv = test_animal_get_instance_private(TEST_ANIMAL(object));
	dispose_count++;
	g_clear_object(&priv->companion);
	G_OBJECT_CLASS(test_animal_parent_class)->dispose(object);
}

static void test_animal_finalize(GObject *object)
{
	TestAnimalPrivate *priv = test_animal_get_instance_private(TEST_ANIMAL(object));
	finalize_count++;
	g_free(priv->name);
	priv->name = NULL;
	G_OBJECT_CLASS(test_animal_parent_class)->finalize(object);
}

static void test_animal_constructed(GObject *object)
{
	TestAnimalPrivate *priv = test_animal_get_instance_private(TEST_ANIMAL(object));
	constructed_count++;
	/* Construct properties must already be applied at this point. */
	assert(priv->age >= 0);
	G_OBJECT_CLASS(test_animal_parent_class)->constructed(object);
}

static void test_animal_default_changed(TestAnimal *self)
{
	(void)self;
	default_changed_count++;
	log_event(10);
}

static void test_animal_default_early(TestAnimal *self)
{
	(void)self;
	default_early_count++;
	log_event(20);
}

static void test_animal_class_init(TestAnimalClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = test_animal_set_property;
	object_class->get_property = test_animal_get_property;
	object_class->dispose = test_animal_dispose;
	object_class->finalize = test_animal_finalize;
	object_class->constructed = test_animal_constructed;

	animal_props[PROP_NAME] = g_param_spec_string("name", "Name", "Animal name",
						      "unnamed",
						      G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	animal_props[PROP_AGE] = g_param_spec_int("age", "Age", "Animal age", 0, 200, 1,
						   G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	animal_props[PROP_WEIGHT] = g_param_spec_double("weight", "Weight", "Animal weight",
							0.0, 10000.0, 1.0,
							G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	animal_props[PROP_ALIVE] = g_param_spec_boolean("alive", "Alive", "Is alive", TRUE,
							G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	animal_props[PROP_COMPANION] = g_param_spec_object("companion", "Companion",
							   "Companion object", G_TYPE_OBJECT,
							   G_PARAM_READWRITE);
	animal_props[PROP_ID] = g_param_spec_int("id", "Id", "Construct-only id", -1, G_MAXINT,
						 0, G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	g_object_class_install_properties(object_class, N_PROPS, animal_props);

	animal_signal_ids[SIG_BIRTHDAY] =
		g_signal_new("birthday", TEST_TYPE_ANIMAL, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 1, G_TYPE_INT);
	animal_signal_ids[SIG_RENAMED] =
		g_signal_new("renamed", TEST_TYPE_ANIMAL, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
	animal_signal_ids[SIG_CHANGED] =
		g_signal_new_class_handler("changed", TEST_TYPE_ANIMAL, G_SIGNAL_RUN_LAST,
					   G_CALLBACK(test_animal_default_changed), NULL, NULL,
					   NULL, G_TYPE_NONE, 0);
	animal_signal_ids[SIG_EARLY] =
		g_signal_new_class_handler("early", TEST_TYPE_ANIMAL, G_SIGNAL_RUN_FIRST,
					   G_CALLBACK(test_animal_default_early), NULL, NULL,
					   NULL, G_TYPE_NONE, 0);
	animal_signal_ids[SIG_STATUS] =
		g_signal_new("status", TEST_TYPE_ANIMAL, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 2, G_TYPE_STRING, G_TYPE_INT);
}

static void test_animal_init(TestAnimal *self)
{
	TestAnimalPrivate *priv = test_animal_get_instance_private(self);
	priv->name = NULL;
	priv->age = -1;
	priv->weight = 0.0;
	priv->alive = FALSE;
	priv->companion = NULL;
	priv->id = -1;
}

/* ------------------------------------------------------------------ */
/* TestBase (derivable) and TestDerived (final)                        */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_BASE test_base_get_type()
G_DECLARE_DERIVABLE_TYPE(TestBase, test_base, TEST, BASE, GObject)

struct _TestBaseClass {
	GObjectClass parent_class;
	gint (*compute)(TestBase *self, gint x);
	void (*ping)(TestBase *self);
};

G_DEFINE_TYPE(TestBase, test_base, G_TYPE_OBJECT)

static gint test_base_compute(TestBase *self, gint x)
{
	(void)self;
	return x + 1;
}

static void test_base_ping(TestBase *self)
{
	(void)self;
	base_ping_count++;
	log_event(31);
}

static void test_base_class_init(TestBaseClass *klass)
{
	klass->compute = test_base_compute;
	klass->ping = test_base_ping;
	g_signal_new("ping", TEST_TYPE_BASE, G_SIGNAL_RUN_LAST,
		     G_STRUCT_OFFSET(TestBaseClass, ping), NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void test_base_init(TestBase *self)
{
	(void)self;
}

#define TEST_TYPE_DERIVED test_derived_get_type()
G_DECLARE_FINAL_TYPE(TestDerived, test_derived, TEST, DERIVED, TestBase)

struct _TestDerived {
	TestBase parent_instance;
};

G_DEFINE_TYPE(TestDerived, test_derived, TEST_TYPE_BASE)

static gint test_derived_compute(TestBase *self, gint x)
{
	(void)self;
	return x + 10;
}

static void test_derived_ping(TestBase *self)
{
	(void)self;
	derived_ping_count++;
	log_event(32);
}

static void test_derived_class_init(TestDerivedClass *klass)
{
	TEST_BASE_CLASS(klass)->compute = test_derived_compute;
	TEST_BASE_CLASS(klass)->ping = test_derived_ping;
}

static void test_derived_init(TestDerived *self)
{
	(void)self;
}

/* ------------------------------------------------------------------ */
/* Floating-reference type derived from GInitiallyUnowned              */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_FLOATBOX test_floatbox_get_type()
G_DECLARE_FINAL_TYPE(TestFloatBox, test_floatbox, TEST, FLOATBOX, GInitiallyUnowned)

struct _TestFloatBox {
	GInitiallyUnowned parent_instance;
};

G_DEFINE_TYPE(TestFloatBox, test_floatbox, G_TYPE_INITIALLY_UNOWNED)

static void test_floatbox_class_init(TestFloatBoxClass *klass)
{
	(void)klass;
}

static void test_floatbox_init(TestFloatBox *self)
{
	(void)self;
}

/* ------------------------------------------------------------------ */
/* Signal handler callbacks                                            */
/* ------------------------------------------------------------------ */

static gint birthday_calls;
static gint last_birthday_age;
static gchar *last_renamed;
static gchar *last_status;
static gint last_status_code;

static void on_birthday(TestAnimal *self, gint new_age, gpointer user_data)
{
	(void)self;
	(void)user_data;
	birthday_calls++;
	last_birthday_age = new_age;
	log_event(1);
}

static void on_birthday_after(TestAnimal *self, gint new_age, gpointer user_data)
{
	(void)self;
	(void)new_age;
	(void)user_data;
	log_event(2);
}

static void on_renamed(TestAnimal *self, const gchar *new_name, gpointer user_data)
{
	(void)self;
	(void)user_data;
	g_free(last_renamed);
	last_renamed = g_strdup(new_name);
}

static void on_status(TestAnimal *self, const gchar *status, gint code, gpointer user_data)
{
	(void)self;
	(void)user_data;
	g_free(last_status);
	last_status = g_strdup(status);
	last_status_code = code;
}

static void on_changed_normal(TestAnimal *self, gpointer user_data)
{
	(void)self;
	(void)user_data;
	log_event(1);
}

static void on_changed_after(TestAnimal *self, gpointer user_data)
{
	(void)self;
	(void)user_data;
	log_event(2);
}

static void on_changed_stop(TestAnimal *self, gpointer user_data)
{
	(void)user_data;
	log_event(5);
	g_signal_stop_emission_by_name(self, "changed");
}

static void on_early_handler(TestAnimal *self, gpointer user_data)
{
	(void)self;
	(void)user_data;
	log_event(3);
}

static void on_notify_name(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)object;
	gint *count = user_data;
	(*count)++;
	assert(strcmp(g_param_spec_get_name(pspec), "name") == 0);
}

static gint generic_calls;
static void on_birthday_generic(TestAnimal *self, gint age, gpointer user_data)
{
	(void)self;
	(void)age;
	(void)user_data;
	generic_calls++;
}

static void on_handler_destroy(gpointer data, GClosure *closure)
{
	(void)closure;
	(*(gint *)data)++;
}

/* ------------------------------------------------------------------ */
/* Tests                                                               */
/* ------------------------------------------------------------------ */

static void test_types_and_properties(void)
{
	assert(g_type_name(TEST_TYPE_ANIMAL) != NULL);
	assert(strcmp(g_type_name(TEST_TYPE_ANIMAL), "TestAnimal") == 0);
	assert(g_type_from_name("TestAnimal") == TEST_TYPE_ANIMAL);
	assert(g_type_is_a(TEST_TYPE_ANIMAL, G_TYPE_OBJECT));
	assert(g_type_parent(TEST_TYPE_ANIMAL) == G_TYPE_OBJECT);
	assert(g_type_fundamental(TEST_TYPE_ANIMAL) == G_TYPE_OBJECT);
	assert(g_type_depth(TEST_TYPE_ANIMAL) >= 2);

	GObject *companion = g_object_new(G_TYPE_OBJECT, NULL);
	assert(companion != NULL);
	GObject *weak_companion = companion;
	g_object_add_weak_pointer(companion, (gpointer *)&weak_companion);

	TestAnimal *animal = g_object_new(TEST_TYPE_ANIMAL, "name", "Rex", "age", 5, "weight",
					  12.5, "alive", TRUE, "id", 77, "companion", companion,
					  NULL);
	assert(animal != NULL);
	assert(constructed_count == 1);
	assert(TEST_IS_ANIMAL(animal));
	assert(TEST_ANIMAL(animal) == animal);
	assert(G_OBJECT(animal) == (GObject *)animal);
	assert(G_IS_OBJECT(animal));
	assert(G_OBJECT_TYPE(animal) == TEST_TYPE_ANIMAL);
	assert(G_OBJECT_CLASS_TYPE(G_OBJECT_GET_CLASS(animal)) == TEST_TYPE_ANIMAL);
	assert(G_TYPE_CHECK_INSTANCE_TYPE(animal, G_TYPE_OBJECT));
	assert(G_TYPE_CHECK_INSTANCE_TYPE(animal, TEST_TYPE_ANIMAL));
	assert(!G_TYPE_CHECK_INSTANCE_TYPE(animal, G_TYPE_INITIALLY_UNOWNED));

	gchar *name = NULL;
	gint age = 0, id = 0;
	gdouble weight = 0.0;
	gboolean alive = FALSE;
	GObject *got_companion = NULL;
	g_object_get(animal, "name", &name, "age", &age, "weight", &weight, "alive", &alive,
		     "id", &id, "companion", &got_companion, NULL);
	assert(strcmp(name, "Rex") == 0);
	assert(age == 5);
	assert(weight == 12.5);
	assert(alive == TRUE);
	assert(id == 77);
	assert(got_companion == companion);
	g_free(name);
	g_object_unref(got_companion);

	g_object_set(animal, "name", "Max", "age", 6, "weight", 13.25, "alive", FALSE, NULL);
	name = NULL;
	g_object_get(animal, "name", &name, "age", &age, "weight", &weight, "alive", &alive,
		     NULL);
	assert(strcmp(name, "Max") == 0);
	assert(age == 6);
	assert(weight == 13.25);
	assert(alive == FALSE);
	g_free(name);

	GParamSpec *age_pspec =
		g_object_class_find_property(G_OBJECT_GET_CLASS(animal), "age");
	assert(age_pspec != NULL);
	assert(strcmp(g_param_spec_get_name(age_pspec), "age") == 0);
	assert(G_PARAM_SPEC_VALUE_TYPE(age_pspec) == G_TYPE_INT);
	assert(g_object_class_find_property(G_OBJECT_GET_CLASS(animal), "no-such-property") ==
	       NULL);
	guint n_props = 0;
	GParamSpec **props = g_object_class_list_properties(G_OBJECT_GET_CLASS(animal), &n_props);
	assert(props != NULL);
	assert(n_props >= N_PROPS - 1);
	g_free(props);

	/* GValue basics */
	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_STRING);
	g_value_set_string(&v, "hello");
	GValue v2 = G_VALUE_INIT;
	g_value_init(&v2, G_TYPE_STRING);
	g_value_copy(&v, &v2);
	g_value_set_string(&v, "changed");
	assert(strcmp(g_value_get_string(&v2), "hello") == 0);
	gchar *dup_str = g_value_dup_string(&v);
	assert(strcmp(dup_str, "changed") == 0);
	g_free(dup_str);
	g_value_unset(&v);
	g_value_unset(&v2);

	gint iv = 0;
	GValue vint = G_VALUE_INIT;
	g_value_init(&vint, G_TYPE_INT);
	g_value_set_int(&vint, 1234);
	iv = g_value_get_int(&vint);
	assert(iv == 1234);
	assert(g_value_type_compatible(G_TYPE_INT, G_TYPE_INT));
	assert(!g_value_type_compatible(G_TYPE_INT, G_TYPE_STRING));
	g_value_unset(&vint);

	/* Weak references and object data */
	GWeakRef weak_ref;
	g_weak_ref_init(&weak_ref, animal);
	GObject *strong = g_weak_ref_get(&weak_ref);
	assert(strong == G_OBJECT(animal));
	g_object_unref(strong);
	g_object_set_data(G_OBJECT(animal), "answer", GINT_TO_POINTER(42));
	assert(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(animal), "answer")) == 42);
	assert(g_object_get_data(G_OBJECT(animal), "missing") == NULL);

	/* Drop our reference to companion; animal still keeps it alive. */
	g_object_unref(companion);
	assert(weak_companion == companion);

	g_object_run_dispose(G_OBJECT(animal));
	assert(dispose_count >= 1);
	g_object_unref(animal);
	assert(finalize_count == 1);
	assert(weak_companion == NULL);
	assert(g_weak_ref_get(&weak_ref) == NULL);
	g_weak_ref_clear(&weak_ref);

	/* A plain GObject type with no custom properties still works. */
	GObject *plain = g_object_new(G_TYPE_OBJECT, NULL);
	assert(plain != NULL && G_IS_OBJECT(plain));
	g_object_unref(plain);
}

static void test_signals(void)
{
	TestAnimal *animal = g_object_new(TEST_TYPE_ANIMAL, NULL);
	assert(animal != NULL);
	assert(g_signal_lookup("birthday", TEST_TYPE_ANIMAL) == animal_signal_ids[SIG_BIRTHDAY]);
	assert(strcmp(g_signal_name(animal_signal_ids[SIG_BIRTHDAY]), "birthday") == 0);

	/* Single argument signals with normal/after ordering */
	birthday_calls = 0;
	event_count = 0;
	gulong h1 = g_signal_connect(animal, "birthday", G_CALLBACK(on_birthday), NULL);
	gulong h2 = g_signal_connect_after(animal, "birthday", G_CALLBACK(on_birthday_after),
					   NULL);
	assert(h1 != 0 && h2 != 0);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 7);
	assert(birthday_calls == 1);
	assert(last_birthday_age == 7);
	assert(event_count == 2 && event_log[0] == 1 && event_log[1] == 2);
	birthday_calls = 0;
	g_signal_emit_by_name(animal, "birthday", 8);
	assert(birthday_calls == 1 && last_birthday_age == 8);
	g_signal_handler_disconnect(animal, h1);
	g_signal_handler_disconnect(animal, h2);
	assert(!g_signal_handler_is_connected(animal, h1));

	gulong hr = g_signal_connect(animal, "renamed", G_CALLBACK(on_renamed), NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_RENAMED], 0, "Bella");
	assert(last_renamed != NULL && strcmp(last_renamed, "Bella") == 0);
	g_signal_handler_disconnect(animal, hr);

	gulong hs = g_signal_connect(animal, "status", G_CALLBACK(on_status), NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_STATUS], 0, "ok", 42);
	assert(last_status != NULL && strcmp(last_status, "ok") == 0);
	assert(last_status_code == 42);
	g_signal_handler_disconnect(animal, hs);

	/* RUN_LAST class handler order: normal handlers, default, after handlers */
	event_count = 0;
	gint before_default = default_changed_count;
	gulong hc1 = g_signal_connect(animal, "changed", G_CALLBACK(on_changed_normal), NULL);
	gulong hc2 = g_signal_connect_after(animal, "changed", G_CALLBACK(on_changed_after),
					    NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_CHANGED], 0);
	assert(default_changed_count == before_default + 1);
	assert(event_count == 3 && event_log[0] == 1 && event_log[1] == 10 &&
	       event_log[2] == 2);
	g_signal_handler_disconnect(animal, hc1);
	g_signal_handler_disconnect(animal, hc2);

	/* Stop emission from a handler prevents the default handler from running */
	before_default = default_changed_count;
	event_count = 0;
	gulong hstop = g_signal_connect(animal, "changed", G_CALLBACK(on_changed_stop), NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_CHANGED], 0);
	assert(event_count == 1 && event_log[0] == 5);
	assert(default_changed_count == before_default);
	g_signal_handler_disconnect(animal, hstop);
	event_count = 0;
	g_signal_emit(animal, animal_signal_ids[SIG_CHANGED], 0);
	assert(default_changed_count == before_default + 1);
	assert(event_count == 1 && event_log[0] == 10);

	/* RUN_FIRST class handler runs before normal handlers */
	event_count = 0;
	gint before_early = default_early_count;
	gulong he = g_signal_connect(animal, "early", G_CALLBACK(on_early_handler), NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_EARLY], 0);
	assert(default_early_count == before_early + 1);
	assert(event_count == 2 && event_log[0] == 20 && event_log[1] == 3);
	g_signal_handler_disconnect(animal, he);

	/* Disconnect all handlers by data */
	struct {
		gint calls;
	} data_ctx = { 0 };
	birthday_calls = 0;
	g_signal_connect(animal, "birthday", G_CALLBACK(on_birthday_generic), &data_ctx);
	g_signal_connect(animal, "birthday", G_CALLBACK(on_birthday_generic), &data_ctx);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 1);
	assert(generic_calls == 2);
	guint disconnected = g_signal_handlers_disconnect_by_data(animal, &data_ctx);
	assert(disconnected == 2);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 2);
	assert(generic_calls == 2);

	/* Disconnect all handlers by function and data */
	generic_calls = 0;
	g_signal_connect(animal, "birthday", G_CALLBACK(on_birthday_generic), &data_ctx);
	g_signal_connect(animal, "birthday", G_CALLBACK(on_birthday_generic), NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 3);
	assert(generic_calls == 2);
	disconnected = g_signal_handlers_disconnect_by_func(
		animal, G_CALLBACK(on_birthday_generic), &data_ctx);
	assert(disconnected == 1);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 4);
	assert(generic_calls == 3);
	assert(g_signal_handlers_disconnect_by_func(animal, G_CALLBACK(on_birthday_generic),
						    NULL) == 1);

	/* Block / unblock a handler */
	generic_calls = 0;
	gulong hb = g_signal_connect(animal, "birthday", G_CALLBACK(on_birthday_generic), NULL);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 1);
	assert(generic_calls == 1);
	g_signal_handler_block(animal, hb);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 2);
	assert(generic_calls == 1);
	g_signal_handler_unblock(animal, hb);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 3);
	assert(generic_calls == 2);
	g_signal_handler_disconnect(animal, hb);

	/* connect_data destroy notify is called on disconnect */
	gint destroy_count = 0;
	gulong hd = g_signal_connect_data(animal, "renamed", G_CALLBACK(on_renamed),
					  &destroy_count, on_handler_destroy, 0);
	assert(g_signal_handler_is_connected(animal, hd));
	assert(destroy_count == 0);
	g_signal_handler_disconnect(animal, hd);
	assert(destroy_count == 1);
	assert(!g_signal_handler_is_connected(animal, hd));

	/* watch object weak-disconnects g_signal_connect_object */
	GObject *watched = g_object_new(G_TYPE_OBJECT, NULL);
	birthday_calls = 0;
	gulong ho = g_signal_connect_object(animal, "birthday", G_CALLBACK(on_birthday),
					    watched, 0);
	assert(ho != 0);
	g_object_unref(watched);
	g_signal_emit(animal, animal_signal_ids[SIG_BIRTHDAY], 0, 9);
	assert(birthday_calls == 0);

	/* Notify signals, including details and g_object_set auto-notify */
	gint notify_count = 0;
	gulong hn = g_signal_connect(animal, "notify::name", G_CALLBACK(on_notify_name),
				     &notify_count);
	g_object_notify(G_OBJECT(animal), "name");
	assert(notify_count == 1);
	g_object_set(animal, "name", "Auto", NULL);
	assert(notify_count == 2);
	g_object_set(animal, "age", 10, NULL);
	assert(notify_count == 2);
	g_signal_handler_disconnect(animal, hn);

	g_object_unref(animal);
}

static void test_derived_and_floating(void)
{
	TestBase *base = g_object_new(TEST_TYPE_BASE, NULL);
	assert(base != NULL);
	assert(TEST_IS_BASE(base));
	assert(G_TYPE_CHECK_INSTANCE_TYPE(base, TEST_TYPE_BASE));
	assert(TEST_BASE_GET_CLASS(base)->compute(base, 5) == 6);
	guint ping_id = g_signal_lookup("ping", TEST_TYPE_BASE);
	assert(ping_id != 0);
	base_ping_count = derived_ping_count = 0;
	g_signal_emit(base, ping_id, 0);
	assert(base_ping_count == 1 && derived_ping_count == 0);
	g_object_unref(base);

	TestDerived *derived = g_object_new(TEST_TYPE_DERIVED, NULL);
	assert(derived != NULL);
	assert(TEST_IS_DERIVED(derived));
	assert(TEST_IS_BASE(derived));
	assert(G_TYPE_CHECK_INSTANCE_TYPE(derived, TEST_TYPE_BASE));
	assert(TEST_BASE_GET_CLASS(derived)->compute(TEST_BASE(derived), 5) == 15);
	base_ping_count = derived_ping_count = 0;
	g_signal_emit(derived, ping_id, 0);
	assert(base_ping_count == 0 && derived_ping_count == 1);
	g_object_unref(derived);

	/* GInitiallyUnowned floating reference semantics */
	GObject *unowned = g_object_new(G_TYPE_INITIALLY_UNOWNED, NULL);
	assert(unowned != NULL);
	assert(G_IS_INITIALLY_UNOWNED(unowned));
	assert(g_object_is_floating(unowned));
	GObject *weak_unowned = unowned;
	g_object_add_weak_pointer(unowned, (gpointer *)&weak_unowned);
	GInitiallyUnowned *sunk = g_object_ref_sink(unowned);
	assert((GObject *)sunk == unowned);
	assert(!g_object_is_floating(unowned));
	GInitiallyUnowned *sunk_again = g_object_ref_sink(unowned);
	assert((GObject *)sunk_again == unowned);
	g_object_unref(unowned);
	assert(weak_unowned == unowned);
	g_object_unref(unowned);
	assert(weak_unowned == NULL);

	TestFloatBox *fb = g_object_new(TEST_TYPE_FLOATBOX, NULL);
	assert(fb != NULL);
	assert(TEST_IS_FLOATBOX(fb));
	assert(G_IS_INITIALLY_UNOWNED(fb));
	assert(g_object_is_floating(fb));
	GObject *weak_fb = G_OBJECT(fb);
	g_object_add_weak_pointer(G_OBJECT(fb), (gpointer *)&weak_fb);
	assert(G_OBJECT(g_object_ref_sink(fb)) == G_OBJECT(fb));
	assert(!g_object_is_floating(fb));
	g_object_unref(fb);
	assert(weak_fb == NULL);

	GObject *forced = g_object_new(G_TYPE_OBJECT, NULL);
	assert(!g_object_is_floating(forced));
	g_object_force_floating(forced);
	assert(g_object_is_floating(forced));
	g_object_ref_sink(forced);
	assert(!g_object_is_floating(forced));
	g_object_unref(forced);
}

int main(void)
{
	test_types_and_properties();
	test_signals();
	test_derived_and_floating();
	printf("test-gobject: OK\n");
	return 0;
}
