/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GSettings test (DTK and system GLib/GIO 2.90).
 * Creates a temporary schema directory (compiled with glib-compile-schemas
 * for system GLib compatibility), uses GSETTINGS_BACKEND=memory and tests
 * schemas, keys, ranges, typed accessors, signals, children, delayed mode,
 * bindings and persistent keyfile backend.
 */
#define G_SETTINGS_ENABLE_BACKEND
#include <gio/gio.h>
#include <gio/gsettingsbackend.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const gchar *schema_xml =
"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
"<schemalist>\n"
"  <enum id=\"org.dtk.TestMode\">\n"
"    <value nick=\"off-mode\" value=\"10\"/>\n"
"    <value nick=\"on-mode\" value=\"20\"/>\n"
"    <value nick=\"auto-mode\" value=\"30\"/>\n"
"  </enum>\n"
"  <flags id=\"org.dtk.TestFlags\">\n"
"    <value nick=\"flag-a\" value=\"1\"/>\n"
"    <value nick=\"flag-b\" value=\"4\"/>\n"
"    <value nick=\"flag-c\" value=\"8\"/>\n"
"  </flags>\n"
"  <schema id=\"org.dtk.Test\" path=\"/org/dtk/test/\">\n"
"    <key name=\"bool\" type=\"b\"><default>true</default><summary>Bool key</summary><description>A boolean</description></key>\n"
"    <key name=\"int\" type=\"i\"><range min=\"-10\" max=\"10\"/><default>5</default><summary>Int key</summary></key>\n"
"    <key name=\"uint\" type=\"u\"><range min=\"0\" max=\"100\"/><default>7</default></key>\n"
"    <key name=\"int64\" type=\"x\"><range min=\"-1000\" max=\"1000\"/><default>-3</default></key>\n"
"    <key name=\"uint64\" type=\"t\"><range min=\"0\" max=\"10000\"/><default>9</default></key>\n"
"    <key name=\"double\" type=\"d\"><range min=\"0.0\" max=\"10.0\"/><default>1.5</default></key>\n"
"    <key name=\"string\" type=\"s\"><default>'hello'</default></key>\n"
"    <key name=\"strv\" type=\"as\"><default>['a', 'b']</default></key>\n"
"    <key name=\"enum\" enum=\"org.dtk.TestMode\"><default>'off-mode'</default></key>\n"
"    <key name=\"flags\" flags=\"org.dtk.TestFlags\"><default>['flag-a']</default></key>\n"
"    <key name=\"dict\" type=\"a{sv}\"><default>{'x': &lt;1&gt;}</default></key>\n"
"    <child name=\"sub\" schema=\"org.dtk.TestSub\"/>\n"
"  </schema>\n"
"  <schema id=\"org.dtk.TestSub\">\n"
"    <key name=\"value\" type=\"i\"><default>42</default></key>\n"
"  </schema>\n"
"  <schema id=\"org.dtk.TestReloc\">\n"
"    <key name=\"x\" type=\"i\"><default>1</default></key>\n"
"  </schema>\n"
"</schemalist>\n";

static gboolean remove_tree(const gchar *dir)
{
	GDir *d = g_dir_open(dir, 0, NULL);
	if (!d)
		return FALSE;
	const gchar *name;
	gboolean ok = TRUE;
	while ((name = g_dir_read_name(d)) != NULL) {
		gchar *path = g_build_filename(dir, name, NULL);
		if (g_file_test(path, G_FILE_TEST_IS_DIR)) {
			if (!remove_tree(path))
				ok = FALSE;
		} else if (unlink(path) != 0) {
			ok = FALSE;
		}
		g_free(path);
	}
	g_dir_close(d);
	if (rmdir(dir) != 0)
		ok = FALSE;
	return ok;
}

/* ------------------------------------------------------------------ */
/* Test object for bindings                                            */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject parent_instance;
	gint value;
	gchar *text;
	gboolean flag;
	gboolean sensitive;
} BindingObject;

typedef struct {
	GObjectClass parent_class;
} BindingObjectClass;

#define BINDING_TYPE_OBJECT (binding_object_get_type())
G_DEFINE_TYPE(BindingObject, binding_object, G_TYPE_OBJECT)

static void binding_object_finalize(GObject *object)
{
	BindingObject *self = (BindingObject *)object;
	g_free(self->text);
	G_OBJECT_CLASS(binding_object_parent_class)->finalize(object);
}

enum {
	BPROP_0,
	BPROP_VALUE,
	BPROP_TEXT,
	BPROP_FLAG,
	BPROP_SENSITIVE,
	BPROP_N
};

static GParamSpec *bprops[BPROP_N];

static void binding_object_set_property(GObject *object, guint prop_id,
					const GValue *value, GParamSpec *pspec)
{
	BindingObject *self = (BindingObject *)object;
	(void)pspec;
	switch (prop_id) {
	case BPROP_VALUE: self->value = g_value_get_int(value); break;
	case BPROP_TEXT:
		g_free(self->text);
		self->text = g_value_dup_string(value);
		break;
	case BPROP_FLAG: self->flag = g_value_get_boolean(value); break;
	case BPROP_SENSITIVE: self->sensitive = g_value_get_boolean(value); break;
	default: break;
	}
}

static void binding_object_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	BindingObject *self = (BindingObject *)object;
	(void)pspec;
	switch (prop_id) {
	case BPROP_VALUE: g_value_set_int(value, self->value); break;
	case BPROP_TEXT: g_value_set_string(value, self->text); break;
	case BPROP_FLAG: g_value_set_boolean(value, self->flag); break;
	case BPROP_SENSITIVE: g_value_set_boolean(value, self->sensitive); break;
	default: break;
	}
}

static void binding_object_class_init(BindingObjectClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = binding_object_set_property;
	object_class->get_property = binding_object_get_property;
	object_class->finalize = binding_object_finalize;
	bprops[BPROP_VALUE] = g_param_spec_int("value", "Value", "Value", -100, 100, 0,
					       G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	bprops[BPROP_TEXT] = g_param_spec_string("text", "Text", "Text", "",
						 G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	bprops[BPROP_FLAG] = g_param_spec_boolean("flag", "Flag", "Flag", FALSE,
						  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	bprops[BPROP_SENSITIVE] = g_param_spec_boolean("sensitive", "Sensitive", "Sensitive",
						       TRUE,
						       G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	g_object_class_install_properties(object_class, BPROP_N, bprops);
}

static void binding_object_init(BindingObject *self)
{
	(void)self;
	self->value = 0;
	self->text = g_strdup("");
	self->flag = FALSE;
	self->sensitive = TRUE;
}

/* ------------------------------------------------------------------ */
/* Signal counters                                                     */
/* ------------------------------------------------------------------ */

static gint changed_plain_count;
static gint changed_detail_count;
static glong changed_detail_key_ok;
static gint changed_second_count;
static gchar changed_last_key[64];

static void on_changed(GSettings *settings, const gchar *key, gpointer data)
{
	(void)settings;
	gint *counter = data;
	if (counter)
		(*counter)++;
	g_strlcpy(changed_last_key, key, sizeof(changed_last_key));
}

static void on_changed_int_detail(GSettings *settings, const gchar *key, gpointer data)
{
	(void)settings;
	(void)data;
	changed_detail_count++;
	if (key && strcmp(key, "int") == 0)
		changed_detail_key_ok++;
}

static GVariant *custom_set_mapping(const GValue *value, const GVariantType *expected_type,
				    gpointer user_data)
{
	assert(expected_type && g_variant_type_equal(expected_type, G_VARIANT_TYPE_INT32));
	gint *scale = user_data;
	return g_variant_new_int32(g_value_get_int(value) * (*scale));
}

static gboolean custom_get_mapping(GValue *value, GVariant *variant, gpointer user_data)
{
	if (!g_variant_is_of_type(variant, G_VARIANT_TYPE_INT32))
		return FALSE;
	gint *scale = user_data;
	g_value_set_int(value, g_variant_get_int32(variant) / (*scale));
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Tests                                                               */
/* ------------------------------------------------------------------ */

static void test_schema_api(const gchar *dir)
{
	GError *err = NULL;
	GSettingsSchemaSource *src = g_settings_schema_source_new_from_directory(dir, NULL,
										 TRUE, &err);
	assert(src != NULL && err == NULL);

	assert(g_settings_schema_source_lookup(src, "does.not.exist", TRUE) == NULL);
	GSettingsSchema *schema = g_settings_schema_source_lookup(src, "org.dtk.Test", TRUE);
	assert(schema != NULL);
	assert(strcmp(g_settings_schema_get_id(schema), "org.dtk.Test") == 0);
	assert(strcmp(g_settings_schema_get_path(schema), "/org/dtk/test/") == 0);
	assert(g_settings_schema_has_key(schema, "bool"));
	assert(!g_settings_schema_has_key(schema, "nope"));

	gchar **keys = g_settings_schema_list_keys(schema);
	assert(keys != NULL);
	gboolean saw_bool = FALSE, saw_dict = FALSE;
	for (guint i = 0; keys && keys[i]; i++) {
		if (strcmp(keys[i], "bool") == 0) saw_bool = TRUE;
		if (strcmp(keys[i], "dict") == 0) saw_dict = TRUE;
	}
	assert(saw_bool && saw_dict);
	g_strfreev(keys);
	gchar **children = g_settings_schema_list_children(schema);
	assert(children != NULL && children[0] && strcmp(children[0], "sub") == 0 &&
	       children[1] == NULL);
	g_strfreev(children);

	GSettingsSchemaKey *k = g_settings_schema_get_key(schema, "int");
	assert(k != NULL);
	assert(strcmp(g_settings_schema_key_get_name(k), "int") == 0);
	assert(g_variant_type_equal(g_settings_schema_key_get_value_type(k),
				    G_VARIANT_TYPE_INT32));
	assert(g_settings_schema_key_get_summary(k) &&
	       strcmp(g_settings_schema_key_get_summary(k), "Int key") == 0);
	GVariant *def = g_settings_schema_key_get_default_value(k);
	assert(def && g_variant_get_int32(def) == 5);
	assert(g_settings_schema_key_range_check(k, def));
	GVariant *bad = g_variant_ref_sink(g_variant_new_int32(20));
	assert(!g_settings_schema_key_range_check(k, bad));
	GVariant *zero = g_variant_ref_sink(g_variant_new_int32(0));
	assert(g_settings_schema_key_range_check(k, zero));
	g_variant_unref(zero);
	g_variant_unref(bad);
	GVariant *range = g_settings_schema_key_get_range(k);
	assert(range && g_variant_is_of_type(range, G_VARIANT_TYPE("(sv)")));
	g_variant_unref(range);
	g_variant_unref(def);
	g_settings_schema_key_unref(k);

	k = g_settings_schema_get_key(schema, "bool");
	def = g_settings_schema_key_get_default_value(k);
	assert(def && g_variant_get_boolean(def) == TRUE);
	assert(g_settings_schema_key_get_description(k) &&
	       strcmp(g_settings_schema_key_get_description(k), "A boolean") == 0);
	range = g_settings_schema_key_get_range(k);
	assert(range && g_variant_is_of_type(range, G_VARIANT_TYPE("(sv)")));
	g_variant_unref(range);
	g_variant_unref(def);
	g_settings_schema_key_unref(k);

	k = g_settings_schema_get_key(schema, "enum");
	def = g_settings_schema_key_get_default_value(k);
	assert(def && g_variant_is_of_type(def, G_VARIANT_TYPE_STRING) &&
	       strcmp(g_variant_get_string(def, NULL), "off-mode") == 0);
	range = g_settings_schema_key_get_range(k);
	assert(range && g_variant_is_of_type(range, G_VARIANT_TYPE("(sv)")));
	g_variant_unref(range);
	g_variant_unref(def);
	g_settings_schema_key_unref(k);

	gchar **nr = NULL, **rel = NULL;
	g_settings_schema_source_list_schemas(src, TRUE, &nr, &rel);
	assert(nr && rel);
	gboolean saw_main = FALSE, saw_reloc = FALSE;
	for (guint i = 0; nr[i]; i++)
		if (strcmp(nr[i], "org.dtk.Test") == 0)
			saw_main = TRUE;
	for (guint i = 0; rel[i]; i++)
		if (strcmp(rel[i], "org.dtk.TestReloc") == 0)
			saw_reloc = TRUE;
	assert(saw_main && saw_reloc);
	g_strfreev(nr);
	g_strfreev(rel);

	GSettingsSchema *sub = g_settings_schema_source_lookup(src, "org.dtk.TestSub", TRUE);
	assert(sub != NULL);
	assert(g_settings_schema_get_path(sub) == NULL);
	g_settings_schema_unref(sub);

	GSettingsSchemaSource *copy = g_settings_schema_source_ref(src);
	assert(copy == src);
	g_settings_schema_source_unref(copy);
	g_settings_schema_unref(schema);
	g_settings_schema_source_unref(src);

	GSettingsSchemaSource *bad_src = g_settings_schema_source_new_from_directory(
		"/tmp/opencode/definitely-not-a-schema-dir", NULL, TRUE, &err);
	assert(bad_src == NULL && err != NULL);
	g_clear_error(&err);
}

static void test_settings_basics(void)
{
	GSettings *s = g_settings_new("org.dtk.Test");
	assert(s != NULL);
	assert(g_settings_get_boolean(s, "bool") == TRUE);
	assert(g_settings_get_int(s, "int") == 5);
	assert(g_settings_get_uint(s, "uint") == 7);
	assert(g_settings_get_int64(s, "int64") == -3);
	assert(g_settings_get_uint64(s, "uint64") == 9);
	assert(g_settings_get_double(s, "double") == 1.5);
	gchar *str = g_settings_get_string(s, "string");
	assert(str && strcmp(str, "hello") == 0);
	g_free(str);
	gchar **strv = g_settings_get_strv(s, "strv");
	assert(strv && strv[0] && strcmp(strv[0], "a") == 0 && strv[1] &&
	       strcmp(strv[1], "b") == 0 && strv[2] == NULL);
	g_strfreev(strv);
	assert(g_settings_get_enum(s, "enum") == 10);
	assert(g_settings_get_flags(s, "flags") == 1);

	assert(g_settings_is_writable(s, "int"));

	assert(g_settings_set_boolean(s, "bool", FALSE));
	assert(!g_settings_get_boolean(s, "bool"));
	assert(g_settings_set_int(s, "int", 8));
	assert(g_settings_get_int(s, "int") == 8);
	assert(!g_settings_set_int(s, "int", 20)); // out of range
	assert(g_settings_get_int(s, "int") == 8);
	assert(g_settings_set_uint(s, "uint", 42));
	assert(g_settings_get_uint(s, "uint") == 42);
	assert(g_settings_set_int64(s, "int64", -500));
	assert(g_settings_get_int64(s, "int64") == -500);
	assert(g_settings_set_uint64(s, "uint64", 5000));
	assert(g_settings_get_uint64(s, "uint64") == 5000);
	assert(g_settings_set_double(s, "double", 3.25));
	assert(g_settings_get_double(s, "double") == 3.25);
	assert(g_settings_set_string(s, "string", "world"));
	str = g_settings_get_string(s, "string");
	assert(str && strcmp(str, "world") == 0);
	g_free(str);
	assert(g_settings_set_strv(s, "strv", (const gchar *[]){ "x", "y", "z", NULL }));
	strv = g_settings_get_strv(s, "strv");
	assert(strv && strv[0] && strcmp(strv[0], "x") == 0 && strv[2] &&
	       strcmp(strv[2], "z") == 0);
	g_strfreev(strv);
	assert(g_settings_set_enum(s, "enum", 30));
	assert(g_settings_get_enum(s, "enum") == 30);
	assert(!g_settings_set_enum(s, "enum", 999));
	assert(g_settings_set_flags(s, "flags", 12));
	assert(g_settings_get_flags(s, "flags") == 12);
	assert(g_settings_set(s, "int", "i", 4));
	gint got_i = 0;
	g_settings_get(s, "int", "i", &got_i);
	assert(got_i == 4);

	GVariant *uv = g_settings_get_user_value(s, "int");
	assert(uv && g_variant_get_int32(uv) == 4);
	g_variant_unref(uv);
	GVariant *dv = g_settings_get_default_value(s, "int");
	assert(dv && g_variant_get_int32(dv) == 5);
	g_variant_unref(dv);
	assert(g_settings_set_value(s, "int", g_variant_new_string("bad")) == FALSE);

	g_settings_reset(s, "int");
	assert(g_settings_get_int(s, "int") == 5);
	assert(g_settings_get_user_value(s, "int") == NULL);

	// wrong-type generic get returns default? just ensure set_value validation
	GVariant *dv2 = g_settings_get_value(s, "dict");
	assert(dv2 && g_variant_is_of_type(dv2, G_VARIANT_TYPE_VARDICT));
	GVariant *xval = g_variant_lookup_value(dv2, "x", G_VARIANT_TYPE_INT32);
	assert(xval && g_variant_get_int32(xval) == 1);
	g_variant_unref(xval);
	g_variant_unref(dv2);

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	gchar **keys = g_settings_list_keys(s);
	G_GNUC_END_IGNORE_DEPRECATIONS
	assert(keys && keys[0]);
	g_strfreev(keys);
	gchar **children = g_settings_list_children(s);
	assert(children && children[0] && strcmp(children[0], "sub") == 0 &&
	       children[1] == NULL);
	g_strfreev(children);

	GSettings *child = g_settings_get_child(s, "sub");
	assert(child != NULL);
	assert(g_settings_get_int(child, "value") == 42);
	assert(g_settings_set_int(child, "value", 43));
	assert(g_settings_get_int(child, "value") == 43);
	g_object_unref(child);

	GSettingsSchemaSource *src = g_settings_schema_source_get_default();
	GSettingsSchema *reloc_schema = g_settings_schema_source_lookup(src,
		"org.dtk.TestReloc", TRUE);
	assert(reloc_schema != NULL);
	GSettings *reloc = g_settings_new_full(reloc_schema, NULL, "/custom/reloc/");
	assert(reloc != NULL);
	GSettings *reloc2 = g_settings_new_with_path("org.dtk.TestReloc", "/second/reloc/");
	assert(reloc2 != NULL);
	assert(g_settings_get_int(reloc, "x") == 1);
	assert(g_settings_set_int(reloc, "x", 9));
	assert(g_settings_get_int(reloc2, "x") == 1); // distinct path
	g_object_unref(reloc);
	g_object_unref(reloc2);
	g_settings_schema_unref(reloc_schema);

	g_object_unref(s);
}

static void test_signals_and_shared_backend(void)
{
	GSettings *s1 = g_settings_new("org.dtk.Test");
	GSettings *s2 = g_settings_new("org.dtk.Test");
	assert(s1 && s2);
	g_settings_reset(s1, "int");

	changed_plain_count = 0;
	changed_detail_count = 0;
	changed_detail_key_ok = 0;
	changed_second_count = 0;
	g_signal_connect(s1, "changed", G_CALLBACK(on_changed), &changed_plain_count);
	g_signal_connect(s1, "changed::int", G_CALLBACK(on_changed_int_detail), NULL);
	g_signal_connect(s2, "changed", G_CALLBACK(on_changed), &changed_second_count);

	assert(g_settings_set_int(s1, "int", 8));
	assert(changed_plain_count == 1);
	assert(changed_detail_count == 1 && changed_detail_key_ok == 1);
	assert(strcmp(changed_last_key, "int") == 0);
	assert(changed_second_count == 1);
	assert(g_settings_get_int(s2, "int") == 8);

	// Setting the same value does not emit changed.
	assert(g_settings_set_int(s1, "int", 8));
	assert(changed_plain_count == 1);
	assert(changed_second_count == 1);

	g_settings_reset(s1, "int");
	assert(changed_plain_count == 2);
	assert(changed_second_count == 2);
	assert(g_settings_get_int(s2, "int") == 5);

	g_object_unref(s1);
	g_object_unref(s2);
}

static void test_delay_apply_revert(void)
{
	GSettings *s = g_settings_new("org.dtk.Test");
	GSettings *observer = g_settings_new("org.dtk.Test");
	g_settings_reset(s, "int");
	changed_plain_count = 0;
	g_signal_connect(s, "changed", G_CALLBACK(on_changed), &changed_plain_count);

	g_settings_delay(s);
	assert(!g_settings_get_has_unapplied(s));
	assert(g_settings_set_int(s, "int", 9));
	assert(g_settings_get_has_unapplied(s));
	assert(g_settings_get_int(s, "int") == 9);
	assert(changed_plain_count == 1);
	GVariant *uv = g_settings_get_user_value(s, "int");
	assert(uv && g_variant_get_int32(uv) == 9);
	g_variant_unref(uv);
	// Observer does not see delayed value yet.
	assert(g_settings_get_int(observer, "int") == 5);
	g_settings_apply(s);
	assert(!g_settings_get_has_unapplied(s));
	assert(g_settings_get_int(s, "int") == 9);
	assert(g_settings_get_int(observer, "int") == 9);
	// Delay mode stays enabled after apply.
	assert(g_settings_set_int(s, "int", 4));
	assert(g_settings_get_has_unapplied(s));
	assert(g_settings_get_int(observer, "int") == 9);
	g_settings_revert(s);
	assert(!g_settings_get_has_unapplied(s));
	assert(g_settings_get_int(s, "int") == 9);
	assert(g_settings_get_int(observer, "int") == 9);
	assert(changed_plain_count >= 2);
	g_settings_apply(s);

	g_object_unref(observer);
	g_object_unref(s);
}

static void test_bindings(void)
{
	GSettings *s = g_settings_new("org.dtk.Test");
	g_settings_reset(s, "int");
	g_settings_reset(s, "string");
	g_settings_reset(s, "bool");
	assert(g_settings_set_int(s, "int", 6));
	assert(g_settings_set_string(s, "string", "abc"));
	assert(g_settings_set_boolean(s, "bool", TRUE));

	BindingObject *obj = g_object_new(BINDING_TYPE_OBJECT, NULL);
	g_settings_bind(s, "int", obj, "value", G_SETTINGS_BIND_DEFAULT);
	assert(obj->value == 6);
	assert(g_settings_set_int(s, "int", 7));
	assert(obj->value == 7);
	obj->value = 3;
	g_object_set(obj, "value", 3, NULL);
	assert(g_settings_get_int(s, "int") == 3);
	g_settings_unbind(obj, "value");
	g_settings_set_int(s, "int", 2);
	assert(obj->value == 3);
	g_object_set(obj, "value", 1, NULL);
	assert(g_settings_get_int(s, "int") == 2);

	// GET only
	g_settings_bind(s, "string", obj, "text", G_SETTINGS_BIND_GET);
	assert(strcmp(obj->text, "abc") == 0);
	g_settings_set_string(s, "string", "def");
	assert(strcmp(obj->text, "def") == 0);
	g_object_set(obj, "text", "ignored", NULL);
	gchar *bound_string = g_settings_get_string(s, "string");
	assert(bound_string && strcmp(bound_string, "def") == 0);
	g_free(bound_string);
	g_settings_unbind(obj, "text");
	g_object_unref(obj);

	// Inverted boolean binding
	obj = g_object_new(BINDING_TYPE_OBJECT, NULL);
	assert(g_settings_set_boolean(s, "bool", TRUE));
	g_settings_bind(s, "bool", obj, "flag", G_SETTINGS_BIND_DEFAULT |
			G_SETTINGS_BIND_INVERT_BOOLEAN);
	assert(obj->flag == FALSE);
	assert(g_settings_set_boolean(s, "bool", FALSE));
	assert(obj->flag == TRUE);
	g_object_set(obj, "flag", FALSE, NULL);
	assert(g_settings_get_boolean(s, "bool") == TRUE);
	g_settings_unbind(obj, "flag");
	g_object_unref(obj);

	// Custom mapping
	obj = g_object_new(BINDING_TYPE_OBJECT, NULL);
	gint scale = 2;
	g_settings_bind_with_mapping(s, "int", obj, "value", G_SETTINGS_BIND_DEFAULT,
				     custom_get_mapping, custom_set_mapping, &scale, NULL);
	gint setting_int = g_settings_get_int(s, "int");
	assert(obj->value == setting_int / 2);
	g_object_set(obj, "value", 2, NULL);
	assert(g_settings_get_int(s, "int") == 4);
	g_settings_unbind(obj, "value");
	g_object_unref(obj);

	// Writable binding
	obj = g_object_new(BINDING_TYPE_OBJECT, "sensitive", FALSE, NULL);
	g_settings_bind_writable(s, "int", obj, "sensitive", FALSE);
	assert(obj->sensitive == TRUE);
	g_settings_unbind(obj, "sensitive");
	g_object_unref(obj);

	g_object_unref(s);
}

static void test_keyfile_backend(const gchar *dir)
{
	gchar *path = g_build_filename(dir, "settings.keyfile", NULL);
	unlink(path);
	GSettingsBackend *b = g_keyfile_settings_backend_new(path, "/org/dtk/", "settings");
	assert(b != NULL);
	GSettings *s = g_settings_new_with_backend("org.dtk.Test", b);
	assert(s != NULL);
	GSettings *observer = g_settings_new_with_backend("org.dtk.Test", b);
	assert(observer != NULL);
	g_settings_reset(s, "int");
	assert(g_settings_set_int(s, "int", 8));
	assert(g_settings_set_boolean(s, "bool", FALSE));
	assert(g_settings_set_string(s, "string", "persisted"));
	g_settings_sync();
	assert(g_file_test(path, G_FILE_TEST_IS_REGULAR));
	assert(g_settings_get_int(observer, "int") == 8);
	gchar *obs_str = g_settings_get_string(observer, "string");
	assert(obs_str && strcmp(obs_str, "persisted") == 0);
	g_free(obs_str);
	g_object_unref(observer);
	g_object_unref(s);
	g_object_unref(b);

	// Reopen from disk.
	GSettingsBackend *b2 = g_keyfile_settings_backend_new(path, "/org/dtk/", "settings");
	assert(b2 != NULL);
	GSettings *s2 = g_settings_new_with_backend("org.dtk.Test", b2);
	assert(s2 != NULL);
	assert(g_settings_get_int(s2, "int") == 8);
	assert(g_settings_get_boolean(s2, "bool") == FALSE);
	gchar *check_bool = g_settings_get_string(s2, "string");
	assert(check_bool && strcmp(check_bool, "persisted") == 0);
	g_free(check_bool);
	gchar *str = g_settings_get_string(s2, "string");
	assert(str && strcmp(str, "persisted") == 0);
	g_free(str);
	g_settings_reset(s2, "int");
	assert(g_settings_get_int(s2, "int") == 5);
	g_settings_sync();
	g_object_unref(s2);
	g_object_unref(b2);

	GSettingsBackend *b3 = g_keyfile_settings_backend_new(path, "/org/dtk/", "settings");
	GSettings *s3 = g_settings_new_with_backend("org.dtk.Test", b3);
	assert(g_settings_get_int(s3, "int") == 5);
	g_object_unref(s3);
	g_object_unref(b3);
	g_free(path);
}

int main(void)
{
	gchar tmpl[] = "/tmp/opencode/dtk-settings-XXXXXX";
	gchar *dir = g_mkdtemp(tmpl);
	assert(dir != NULL);
	gchar *xml_path = g_build_filename(dir, "org.dtk.Test.gschema.xml", NULL);
	GError *err = NULL;
	assert(g_file_set_contents(xml_path, schema_xml, -1, &err));
	assert(err == NULL);
	g_free(xml_path);
#if !defined(DTK_GLIB_BUILD) && !defined(DTK_GIO_BUILD)
	// System GLib requires compiled schemas; DTK parses .gschema.xml directly.
	gchar *cmd = g_strdup_printf("glib-compile-schemas --strict --targetdir='%s' '%s'",
				     dir, dir);
	gint status = 0;
	assert(g_spawn_command_line_sync(cmd, NULL, NULL, &status, NULL));
	g_free(cmd);
	assert(g_spawn_check_wait_status(status, &err));
	assert(err == NULL);
#endif

	g_setenv("GSETTINGS_SCHEMA_DIR", dir, TRUE);
	g_setenv("GSETTINGS_BACKEND", "memory", TRUE);
	gchar *xdg = g_build_filename(dir, "xdg", NULL);
	g_mkdir_with_parents(xdg, 0700);
	g_setenv("XDG_CONFIG_HOME", xdg, TRUE);

	test_schema_api(dir);
	test_settings_basics();
	test_signals_and_shared_backend();
	test_delay_apply_revert();
	test_bindings();
	test_keyfile_backend(dir);

	g_free(xdg);
	assert(remove_tree(dir));
	printf("test-gsettings: OK\n");
	return 0;
}
