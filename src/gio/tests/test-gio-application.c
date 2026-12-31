/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GApplication compatibility test (DTK and system GIO 2.90):
 * local G_APPLICATION_NON_UNIQUE semantics, startup/activate/shutdown,
 * subclass vfuncs, hold/release, quit, command-line and handle-local-options
 * signals, open signal, GApplication implements GActionGroup/GActionMap,
 * properties and ID validation.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void append_char(gchar *buf, gchar c)
{
	gsize len = strlen(buf);
	buf[len] = c;
	buf[len + 1] = '\0';
}

static void order_startup(GApplication *app, gpointer data)
{
	(void)app;
	append_char(data, 'S');
}

static void order_activate(GApplication *app, gpointer data)
{
	(void)app;
	append_char(data, 'A');
}

static void order_shutdown(GApplication *app, gpointer data)
{
	(void)app;
	append_char(data, 'D');
}

static void test_basic_run(void)
{
	gchar order[16] = "";
	GApplication *app = g_application_new("org.example.DtkBasic", G_APPLICATION_NON_UNIQUE);
	assert(app != NULL);
	assert(G_IS_APPLICATION(app));
	assert(strcmp(g_application_get_application_id(app), "org.example.DtkBasic") == 0);
	g_application_set_default(app);
	assert(g_application_get_default() == app);
	g_application_set_application_id(app, "org.example.DtkBasic2");
	assert(strcmp(g_application_get_application_id(app), "org.example.DtkBasic2") == 0);
	g_application_set_application_id(app, "org.example.DtkBasic");
	assert(g_application_get_flags(app) == G_APPLICATION_NON_UNIQUE);
	g_application_set_flags(app, G_APPLICATION_NON_UNIQUE | G_APPLICATION_HANDLES_OPEN);
	assert(g_application_get_flags(app) ==
	       (G_APPLICATION_NON_UNIQUE | G_APPLICATION_HANDLES_OPEN));
	g_application_set_flags(app, G_APPLICATION_NON_UNIQUE);
	g_application_set_inactivity_timeout(app, 1234);
	assert(g_application_get_inactivity_timeout(app) == 1234);
	g_application_set_version(app, "1.2.3");
	assert(strcmp(g_application_get_version(app), "1.2.3") == 0);
	g_application_set_resource_base_path(app, "/org/example/app");
	assert(strcmp(g_application_get_resource_base_path(app), "/org/example/app") == 0);
	assert(!g_application_get_is_registered(app));
	g_signal_connect(app, "startup", G_CALLBACK(order_startup), order);
	g_signal_connect(app, "activate", G_CALLBACK(order_activate), order);
	g_signal_connect(app, "shutdown", G_CALLBACK(order_shutdown), order);
	assert(g_application_register(app, NULL, NULL));
	assert(g_application_get_is_registered(app));
	assert(!g_application_get_is_remote(app));
	/* registering twice is fine and startup fires only once */
	assert(g_application_register(app, NULL, NULL));
	assert(strcmp(order, "S") == 0);

	gchar *argv[] = { (gchar *)"dtk-basic", NULL };
	int rc = g_application_run(app, 1, argv);
	assert(rc == 0);
	assert(strcmp(order, "SAD") == 0);
	assert(!g_application_get_is_registered(app));
	g_application_set_default(NULL);
	g_object_unref(app);
}

/* ------------------------------------------------------------------ */
/* GApplication subclass                                               */
/* ------------------------------------------------------------------ */

#define TEST_TYPE_APP (test_app_get_type())
typedef struct {
	GApplication parent_instance;
} TestApp;
typedef struct {
	GApplicationClass parent_class;
} TestAppClass;

G_DEFINE_TYPE(TestApp, test_app, G_TYPE_APPLICATION)

static gint sub_activate_count;
static gint sub_shutdown_count;
static gint sub_quit_fired;
static GApplication *sub_app_ref;

static gboolean sub_quit_cb(gpointer data)
{
	GApplication *app = data;
	sub_quit_fired++;
	g_application_quit(app);
	return G_SOURCE_REMOVE;
}

static void test_app_activate(GApplication *app)
{
	sub_activate_count++;
	sub_app_ref = app;
	g_application_hold(app);
	g_timeout_add(20, sub_quit_cb, app);
}

static void test_app_shutdown(GApplication *app)
{
	sub_shutdown_count++;
	GApplicationClass *parent = G_APPLICATION_CLASS(test_app_parent_class);
	if (parent && parent->shutdown)
		parent->shutdown(app);
}

static void test_app_init(TestApp *self)
{
	(void)self;
}

static void test_app_class_init(TestAppClass *klass)
{
	GApplicationClass *app_class = G_APPLICATION_CLASS(klass);
	app_class->activate = test_app_activate;
	app_class->shutdown = test_app_shutdown;
}

static void test_subclass_run(void)
{
	sub_activate_count = 0;
	sub_shutdown_count = 0;
	sub_quit_fired = 0;
	sub_app_ref = NULL;
	GApplication *app = g_object_new(TEST_TYPE_APP,
					 "application-id", "org.example.DtkSub",
					 "flags", (guint)G_APPLICATION_NON_UNIQUE,
					 NULL);
	assert(app != NULL);
	assert(G_IS_APPLICATION(app));
	gchar *argv[] = { (gchar *)"dtk-sub", NULL };
	int rc = g_application_run(app, 1, argv);
	assert(rc == 0);
	assert(sub_activate_count == 1);
	assert(sub_quit_fired == 1);
	assert(sub_shutdown_count == 1);
	assert(sub_app_ref == app);
	g_object_unref(app);
}

/* ------------------------------------------------------------------ */
/* Hold / release                                                      */
/* ------------------------------------------------------------------ */

static gint hold_release_fired;
static gint hold_shutdown_count;

static gboolean hold_release_cb(gpointer data)
{
	GApplication *app = data;
	hold_release_fired++;
	g_application_release(app);
	return G_SOURCE_REMOVE;
}

static void hold_activate(GApplication *app, gpointer data)
{
	(void)data;
	g_application_hold(app);
	g_timeout_add(20, hold_release_cb, app);
}

static void hold_shutdown(GApplication *app, gpointer data)
{
	(void)app;
	(void)data;
	hold_shutdown_count++;
}

static void test_hold_release(void)
{
	hold_release_fired = 0;
	hold_shutdown_count = 0;
	GApplication *app = g_application_new("org.example.DtkHold", G_APPLICATION_NON_UNIQUE);
	g_signal_connect(app, "activate", G_CALLBACK(hold_activate), NULL);
	g_signal_connect(app, "shutdown", G_CALLBACK(hold_shutdown), NULL);
	gchar *argv[] = { (gchar *)"dtk-hold", NULL };
	int rc = g_application_run(app, 1, argv);
	assert(rc == 0);
	assert(hold_release_fired == 1);
	assert(hold_shutdown_count == 1);
	g_object_unref(app);
}

/* ------------------------------------------------------------------ */
/* Command line / local options                                        */
/* ------------------------------------------------------------------ */

static gint cmd_local_options_count;
static gint cmd_line_count;
static gint cmd_shutdown_count;

static gint cmd_local_options(GApplication *app, GVariantDict *options, gpointer data)
{
	(void)app;
	(void)data;
	assert(options != NULL);
	cmd_local_options_count++;
	return -1;
}

static gint cmd_line(GApplication *app, GApplicationCommandLine *cl, gpointer data)
{
	(void)app;
	(void)data;
	cmd_line_count++;
	int argc = 0;
	gchar **argv = g_application_command_line_get_arguments(cl, &argc);
	assert(argv != NULL);
	assert(argc == 4);
	assert(argv[0] != NULL && argv[0][0] != '\0');
	assert(strcmp(argv[1], "one") == 0);
	assert(strcmp(argv[2], "two") == 0);
	assert(strcmp(argv[3], "three") == 0);
	assert(g_application_command_line_get_cwd(cl) != NULL);
	assert(g_application_command_line_get_cwd(cl)[0] == '/');
	assert(g_application_command_line_get_environ(cl) != NULL);
	assert(!g_application_command_line_get_is_remote(cl));
	GVariantDict *opts = g_application_command_line_get_options_dict(cl);
	assert(opts != NULL);
	GFile *file = g_application_command_line_create_file_for_arg(cl, "relative-arg");
	assert(file != NULL);
	gchar *path = g_file_get_path(file);
	assert(path != NULL && g_str_has_suffix(path, "relative-arg"));
	g_free(path);
	g_object_unref(file);
	gchar *formatted = g_strdup_printf("%s", "printed");
	assert(formatted != NULL);
	g_free(formatted);
	g_application_command_line_set_exit_status(cl, 9);
	assert(g_application_command_line_get_exit_status(cl) == 9);
	assert(g_application_command_line_get_platform_data(cl) == NULL);
	g_strfreev(argv);
	return 42;
}

static void cmd_shutdown(GApplication *app, gpointer data)
{
	(void)app;
	(void)data;
	cmd_shutdown_count++;
}

static void test_command_line(void)
{
	cmd_local_options_count = 0;
	cmd_line_count = 0;
	cmd_shutdown_count = 0;
	GApplication *app = g_application_new(
		"org.example.DtkCmd",
		G_APPLICATION_HANDLES_COMMAND_LINE | G_APPLICATION_NON_UNIQUE);
	assert(app != NULL);
	g_signal_connect(app, "handle-local-options", G_CALLBACK(cmd_local_options), NULL);
	g_signal_connect(app, "command-line", G_CALLBACK(cmd_line), NULL);
	g_signal_connect(app, "shutdown", G_CALLBACK(cmd_shutdown), NULL);
	gchar *argv[] = { (gchar *)"dtk-cmd", (gchar *)"one", (gchar *)"two",
			  (gchar *)"three", NULL };
	int rc = g_application_run(app, 4, argv);
	assert(rc == 42);
	assert(cmd_local_options_count == 1);
	assert(cmd_line_count == 1);
	assert(cmd_shutdown_count == 1);
	g_object_unref(app);
}

static gint local_only_activate_count;
static gint local_only_shutdown_count;
static gint local_only_value;

static gint local_only_options(GApplication *app, GVariantDict *options, gpointer data)
{
	(void)app;
	(void)options;
	(void)data;
	return local_only_value;
}

static void local_only_activate(GApplication *app, gpointer data)
{
	(void)app;
	(void)data;
	local_only_activate_count++;
}

static void local_only_shutdown(GApplication *app, gpointer data)
{
	(void)app;
	(void)data;
	local_only_shutdown_count++;
}

static void test_handle_local_options(void)
{
	local_only_activate_count = 0;
	local_only_shutdown_count = 0;
	local_only_value = 5;
	GApplication *app = g_application_new("org.example.DtkLocalOnly",
					      G_APPLICATION_NON_UNIQUE);
	g_signal_connect(app, "handle-local-options", G_CALLBACK(local_only_options), NULL);
	g_signal_connect(app, "activate", G_CALLBACK(local_only_activate), NULL);
	g_signal_connect(app, "shutdown", G_CALLBACK(local_only_shutdown), NULL);
	gchar *argv[] = { (gchar *)"dtk-local", NULL };
	int rc = g_application_run(app, 1, argv);
	assert(rc == 5);
	assert(local_only_activate_count == 0);
	(void)local_only_shutdown_count;
	g_object_unref(app);
}

/* ------------------------------------------------------------------ */
/* Open handling                                                       */
/* ------------------------------------------------------------------ */

static gint open_count;
static gint open_files;
static gchar *open_name1;
static gchar *open_name2;

static void on_open(GApplication *app, GFile **files, gint n_files, const gchar *hint,
		    gpointer data)
{
	(void)app;
	(void)data;
	assert(hint != NULL);
	open_count++;
	open_files = n_files;
	if (n_files >= 1)
		open_name1 = g_file_get_basename(files[0]);
	if (n_files >= 2)
		open_name2 = g_file_get_basename(files[1]);
}

static void test_open(void)
{
	open_count = 0;
	open_files = 0;
	g_clear_pointer(&open_name1, g_free);
	g_clear_pointer(&open_name2, g_free);
	GApplication *app = g_application_new(
		"org.example.DtkOpen",
		G_APPLICATION_HANDLES_OPEN | G_APPLICATION_NON_UNIQUE);
	g_signal_connect(app, "open", G_CALLBACK(on_open), NULL);
	gchar *argv[] = { (gchar *)"dtk-open", (gchar *)"/tmp/file-one.txt",
			  (gchar *)"/tmp/file-two.txt", NULL };
	int rc = g_application_run(app, 3, argv);
	assert(rc == 0);
	assert(open_count == 1);
	assert(open_files == 2);
	assert(g_strcmp0(open_name1, "file-one.txt") == 0);
	assert(g_strcmp0(open_name2, "file-two.txt") == 0);
	g_object_unref(app);
}

/* ------------------------------------------------------------------ */
/* GActionGroup / GActionMap on GApplication                           */
/* ------------------------------------------------------------------ */

static gint app_action_activated;

static void app_action_cb(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)parameter;
	(void)data;
	app_action_activated++;
}

static void test_app_actions(void)
{
	app_action_activated = 0;
	GApplication *app = g_application_new("org.example.DtkActions",
					      G_APPLICATION_NON_UNIQUE);
	assert(app != NULL);
	assert(g_application_register(app, NULL, NULL));
	assert(G_IS_ACTION_GROUP(app));
	assert(G_IS_ACTION_MAP(app));
	GActionGroup *ag = G_ACTION_GROUP(app);
	GActionMap *am = G_ACTION_MAP(app);
	GSimpleAction *action = g_simple_action_new("do-thing", NULL);
	g_signal_connect(action, "activate", G_CALLBACK(app_action_cb), NULL);
	g_action_map_add_action(am, G_ACTION(action));
	assert(g_action_group_has_action(ag, "do-thing"));
	assert(g_action_map_lookup_action(am, "do-thing") == G_ACTION(action));
	gchar **actions = g_action_group_list_actions(ag);
	assert(actions != NULL && g_strv_contains((const gchar *const *)actions, "do-thing"));
	g_strfreev(actions);
	g_action_group_activate_action(ag, "do-thing", NULL);
	assert(app_action_activated == 1);
	GVariant *state = g_action_group_get_action_state(ag, "do-thing");
	assert(state == NULL);
	g_action_map_remove_action(am, "do-thing");
	assert(!g_action_group_has_action(ag, "do-thing"));
	g_object_unref(action);
	g_object_unref(app);
}

static void test_id_validation(void)
{
	assert(g_application_id_is_valid("org.example.Test"));
	assert(g_application_id_is_valid("a.b"));
	assert(!g_application_id_is_valid("foo"));
	assert(!g_application_id_is_valid("org..example"));
	assert(!g_application_id_is_valid("org.1example"));
	assert(!g_application_id_is_valid(""));
	assert(g_application_id_is_valid("org.x-y"));
}

int main(void)
{
	test_id_validation();
	test_basic_run();
	test_subclass_run();
	test_hold_release();
	test_command_line();
	test_handle_local_options();
	test_open();
	test_app_actions();
	printf("test-gio-application: OK\n");
	return 0;
}
