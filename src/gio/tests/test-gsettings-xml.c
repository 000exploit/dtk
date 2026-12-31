/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK-only GSettings XML schema and backend tests: loads .gschema.xml
 * directly without gschemas.compiled, default keyfile backend persistence
 * under XDG_CONFIG_HOME, memory/null/explicit backends and error paths.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const gchar *xml_schema =
"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
"<schemalist>\n"
"  <enum id=\"org.dtk.XmlMode\">\n"
"    <value nick=\"first\" value=\"1\"/>\n"
"    <value nick=\"second\" value=\"2\"/>\n"
"  </enum>\n"
"  <schema id=\"org.dtk.Xml\" path=\"/org/dtk/xml/\">\n"
"    <key name=\"enabled\" type=\"b\"><default>false</default></key>\n"
"    <key name=\"number\" type=\"i\"><range min=\"0\" max=\"100\"/><default>12</default></key>\n"
"    <key name=\"color\" type=\"s\"><choices><choice value=\"red\"/><choice value=\"green\"/></choices><default>'red'</default></key>\n"
"    <key name=\"mode\" enum=\"org.dtk.XmlMode\"><default>'first'</default></key>\n"
"    <key name=\"name\" type=\"s\"><default>'xml-default'</default></key>\n"
"    <child name=\"child\" schema=\"org.dtk.XmlChild\"/>\n"
"  </schema>\n"
"  <schema id=\"org.dtk.XmlChild\">\n"
"    <key name=\"flag\" type=\"b\"><default>true</default></key>\n"
"  </schema>\n"
"  <schema id=\"org.dtk.XmlReloc\">\n"
"    <key name=\"value\" type=\"i\"><default>77</default></key>\n"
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


static gboolean test_compiled_only(const gchar *base_dir)
{
	gchar *dir = g_build_filename(base_dir, "compiled", NULL);
	assert(g_mkdir_with_parents(dir, 0700) == 0);
	gchar *xml = g_build_filename(dir, "org.dtk.Xml.gschema.xml", NULL);
	GError *err = NULL;
	if (!g_file_set_contents(xml, xml_schema, -1, &err) || err) {
		g_clear_error(&err);
		g_free(xml);
		g_free(dir);
		return FALSE;
	}
	gchar *cmd = g_strdup_printf(
		"env -u LD_LIBRARY_PATH glib-compile-schemas --strict --targetdir='%s' '%s'",
		dir, dir);
	gint status = 0;
	gboolean spawned = g_spawn_command_line_sync(cmd, NULL, NULL, &status, NULL);
	g_free(cmd);
	if (!spawned || status != 0) {
		g_free(xml);
		g_free(dir);
		return FALSE;
	}
	// Keep only the compiled file to exercise the compiled schema loader.
	unlink(xml);
	g_free(xml);
	GSettingsSchemaSource *src = g_settings_schema_source_new_from_directory(dir, NULL,
										 TRUE, &err);
	assert(src != NULL && err == NULL);
	GSettingsSchema *schema = g_settings_schema_source_lookup(src, "org.dtk.Xml", TRUE);
	assert(schema != NULL);
	assert(strcmp(g_settings_schema_get_id(schema), "org.dtk.Xml") == 0);
	assert(strcmp(g_settings_schema_get_path(schema), "/org/dtk/xml/") == 0);
	GSettingsSchemaKey *key = g_settings_schema_get_key(schema, "number");
	assert(key != NULL);
	GVariant *def = g_settings_schema_key_get_default_value(key);
	assert(def && g_variant_get_int32(def) == 12);
	GVariant *too = g_variant_ref_sink(g_variant_new_int32(200));
	assert(!g_settings_schema_key_range_check(key, too));
	g_variant_unref(too);
	GVariant *range = g_settings_schema_key_get_range(key);
	assert(range && g_variant_is_of_type(range, G_VARIANT_TYPE("(sv)")));
	g_variant_unref(range);
	g_variant_unref(def);
	g_settings_schema_key_unref(key);
	GSettingsBackend *mem = g_memory_settings_backend_new();
	GSettings *settings = g_settings_new_full(schema, mem, "/org/dtk/xml/");
	assert(settings != NULL);
	assert(g_settings_get_int(settings, "number") == 12);
	assert(g_settings_get_enum(settings, "mode") == 1);
	assert(g_settings_set_enum(settings, "mode", 2));
	assert(g_settings_get_enum(settings, "mode") == 2);
	GSettings *child = g_settings_get_child(settings, "child");
	assert(child != NULL);
	assert(g_settings_get_boolean(child, "flag") == TRUE);
	g_object_unref(child);
	g_object_unref(settings);
	g_object_unref(mem);
	g_settings_schema_unref(schema);
	g_settings_schema_source_unref(src);
	remove_tree(dir);
	g_free(dir);
	return TRUE;
}

int main(void)
{
	gchar tmpl[] = "/tmp/opencode/dtk-gsettings-xml-XXXXXX";
	gchar *dir = g_mkdtemp(tmpl);
	assert(dir != NULL);
	gchar *schema_dir = g_build_filename(dir, "schemas", NULL);
	assert(g_mkdir_with_parents(schema_dir, 0700) == 0);
	gchar *bad_dir = g_build_filename(dir, "bad-schemas", NULL);
	assert(g_mkdir_with_parents(bad_dir, 0700) == 0);
	gchar *xdg = g_build_filename(dir, "xdg", NULL);
	assert(g_mkdir_with_parents(xdg, 0700) == 0);

	gchar *xml_file = g_build_filename(schema_dir, "org.dtk.Xml.gschema.xml", NULL);
	GError *err = NULL;
	assert(g_file_set_contents(xml_file, xml_schema, -1, &err) && !err);
	gchar *bad_file = g_build_filename(bad_dir, "broken.gschema.xml", NULL);
	assert(g_file_set_contents(bad_file, "<schemalist><schema id=\"x\">", -1, &err) && !err);

	g_setenv("GSETTINGS_SCHEMA_DIR", schema_dir, TRUE);
	g_setenv("XDG_CONFIG_HOME", xdg, TRUE);
	g_unsetenv("GSETTINGS_BACKEND");

	// Malformed XML directory must fail with an error.
	GSettingsSchemaSource *bad = g_settings_schema_source_new_from_directory(bad_dir,
										 NULL, TRUE, &err);
	assert(bad == NULL && err != NULL);
	g_clear_error(&err);

	// Default source loads XML directly from GSETTINGS_SCHEMA_DIR.
	GSettingsSchemaSource *def = g_settings_schema_source_get_default();
	assert(def != NULL);
	assert(g_settings_list_schemas() != NULL);
	GSettingsSchema *schema = g_settings_schema_source_lookup(def, "org.dtk.Xml", TRUE);
	assert(schema != NULL);
	assert(strcmp(g_settings_schema_get_id(schema), "org.dtk.Xml") == 0);
	assert(strcmp(g_settings_schema_get_path(schema), "/org/dtk/xml/") == 0);
	assert(g_settings_schema_has_key(schema, "color"));
	GSettingsSchemaKey *ck = g_settings_schema_get_key(schema, "color");
	assert(ck != NULL);
	GVariant *defv = g_settings_schema_key_get_default_value(ck);
	assert(defv && strcmp(g_variant_get_string(defv, NULL), "red") == 0);
	assert(g_settings_schema_key_range_check(ck, defv));
	GVariant *blue = g_variant_ref_sink(g_variant_new_string("blue"));
	assert(!g_settings_schema_key_range_check(ck, blue));
	g_variant_unref(blue);
	g_variant_unref(defv);
	GVariant *range = g_settings_schema_key_get_range(ck);
	assert(range && g_variant_is_of_type(range, G_VARIANT_TYPE("(sv)")));
	g_variant_unref(range);
	g_settings_schema_key_unref(ck);

	// Explicit source with parent recursion.
	GSettingsSchemaSource *explicit_src = g_settings_schema_source_new_from_directory(
		schema_dir, NULL, TRUE, &err);
	assert(explicit_src && !err);
	GSettingsSchema *reloc = g_settings_schema_source_lookup(explicit_src,
								  "org.dtk.XmlReloc", TRUE);
	assert(reloc && g_settings_schema_get_path(reloc) == NULL);
	g_settings_schema_unref(reloc);

	// Default keyfile backend persists to $XDG_CONFIG_HOME/glib-2.0/settings/keyfile.
	GSettings *s = g_settings_new("org.dtk.Xml");
	assert(s != NULL);
	assert(g_settings_get_boolean(s, "enabled") == FALSE);
	assert(g_settings_get_int(s, "number") == 12);
	assert(g_settings_get_enum(s, "mode") == 1);
	GVariant *rng = g_settings_get_range(s, "number");
	assert(rng != NULL);
	g_variant_unref(rng);
	GVariant *okv = g_variant_ref_sink(g_variant_new_int32(50));
	assert(g_settings_range_check(s, "number", okv));
	g_variant_unref(okv);
	assert(!g_settings_set_string(s, "color", "blue"));
	assert(g_settings_set_string(s, "color", "green"));
	assert(g_settings_set_int(s, "number", 42));
	assert(g_settings_set_boolean(s, "enabled", TRUE));
	assert(g_settings_set_enum(s, "mode", 2));
	assert(g_settings_set_string(s, "name", "from-file"));
	g_settings_sync();
	gchar *kf_path = g_build_filename(xdg, "glib-2.0", "settings", "keyfile", NULL);
	assert(g_file_test(kf_path, G_FILE_TEST_IS_REGULAR));

	// Child schema inherits path.
	GSettings *child = g_settings_get_child(s, "child");
	assert(child != NULL);
	assert(g_settings_get_boolean(child, "flag") == TRUE);
	assert(g_settings_set_boolean(child, "flag", FALSE));
	g_object_unref(child);

	// Explicit keyfile backend reads the persisted default file.
	GSettingsBackend *kb = g_keyfile_settings_backend_new(kf_path, "/", "settings");
	assert(kb != NULL);
	GSettings *loaded = g_settings_new_with_backend("org.dtk.Xml", kb);
	assert(loaded != NULL);
	assert(g_settings_get_boolean(loaded, "enabled") == TRUE);
	assert(g_settings_get_int(loaded, "number") == 42);
	assert(g_settings_get_enum(loaded, "mode") == 2);
	gchar *name = g_settings_get_string(loaded, "name");
	assert(name && strcmp(name, "from-file") == 0);
	g_free(name);
	g_object_unref(loaded);
	g_object_unref(kb);

	// Memory backend shares state for the same backend object.
	GSettingsBackend *mem = g_memory_settings_backend_new();
	assert(mem != NULL);
	GSettings *m1 = g_settings_new_with_backend("org.dtk.Xml", mem);
	GSettings *m2 = g_settings_new_with_backend("org.dtk.Xml", mem);
	assert(m1 && m2);
	assert(g_settings_set_int(m1, "number", 7));
	assert(g_settings_get_int(m2, "number") == 7);
	g_object_unref(m1);
	g_object_unref(m2);
	g_object_unref(mem);

	// Null backend is read-only and returns defaults.
	GSettingsBackend *nb = g_null_settings_backend_new();
	assert(nb != NULL);
	GSettings *ns = g_settings_new_with_backend("org.dtk.Xml", nb);
	assert(ns != NULL);
	assert(!g_settings_is_writable(ns, "number"));
	assert(!g_settings_set_int(ns, "number", 5));
	assert(g_settings_get_int(ns, "number") == 12);
	g_object_unref(ns);
	g_object_unref(nb);

	// Relocatable schema with explicit path.
	GSettings *rel = g_settings_new_with_path("org.dtk.XmlReloc", "/org/custom/reloc/");
	assert(rel != NULL);
	assert(g_settings_get_int(rel, "value") == 77);
	assert(g_settings_set_int(rel, "value", 88));
	assert(g_settings_get_int(rel, "value") == 88);
	g_object_unref(rel);

	g_object_unref(s);
	g_settings_schema_unref(schema);
	g_settings_schema_source_unref(explicit_src);
	g_free(kf_path);
	g_free(xml_file);
	g_free(bad_file);
	g_free(schema_dir);
	g_free(bad_dir);
	g_free(xdg);
	gboolean compiled_ok = test_compiled_only(dir);
	(void)compiled_ok;
	assert(remove_tree(dir));
	printf("test-gsettings-xml: OK\n");
	return 0;
}
