/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GApplication/GApplicationCommandLine: local single-process
 * application semantics.  There is no D-Bus uniqueness/activation; every
 * application is local and NON_UNIQUE-like even without that flag.
 */
#include "gio-private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct DTKOptionEntryBlock {
	GOptionEntry *entries;
	guint n;
} DTKOptionEntryBlock;

typedef struct DTKApplicationPriv {
	gchar *application_id;
	GApplicationFlags flags;
	guint inactivity_timeout;
	gchar *resource_base_path;
	gchar *version;
	GActionGroup *action_group;
	gboolean own_action_group;
	gsize action_group_handler_ids[4];
	GMenuModel *menubar;
	gboolean registered;
	gboolean remote;
	gboolean startup_emitted;
	gboolean shutdown_emitted;
	gboolean busy;
	gint busy_count;
	guint n_holds;
	gboolean quit_requested;
	GMainLoop *loop;
	GPtrArray *option_blocks; /* DTKOptionEntryBlock* */
	gchar *option_param_string;
	gchar *option_summary;
	gchar *option_description;
} DTKApplicationPriv;

typedef struct DTKCommandLinePriv {
	gchar **argv;
	gint argc;
	gchar *cwd;
	gchar **environ;
	GVariantDict *options;
	gint exit_status;
	gboolean is_remote;
} DTKCommandLinePriv;

static GApplication *dtk_default_application;

static void dtk_application_default_weak_notify(gpointer data, GObject *where)
{
	(void)data;
	if (dtk_default_application == (GApplication *)where)
		dtk_default_application = NULL;
}

static void dtk_app_forward_added(GObject *group, const gchar *name, gpointer app)
{
	(void)group;
	g_action_group_action_added(G_ACTION_GROUP(app), name);
}

static void dtk_app_forward_removed(GObject *group, const gchar *name, gpointer app)
{
	(void)group;
	g_action_group_action_removed(G_ACTION_GROUP(app), name);
}

static void dtk_app_forward_enabled(GObject *group, const gchar *name, gboolean enabled,
				    gpointer app)
{
	(void)group;
	g_action_group_action_enabled_changed(G_ACTION_GROUP(app), name, enabled);
}

static void dtk_app_forward_state(GObject *group, const gchar *name, GVariant *state,
				  gpointer app)
{
	(void)group;
	g_action_group_action_state_changed(G_ACTION_GROUP(app), name, state);
}

/* ------------------------------------------------------------------ */
/* GApplication action group/map vfuncs                                */
/* ------------------------------------------------------------------ */

static GActionGroup *dtk_app_get_group(GApplication *app)
{
	DTKApplicationPriv *priv = app->priv;
	if (!priv->action_group) {
		priv->action_group = G_ACTION_GROUP(g_simple_action_group_new());
		priv->own_action_group = TRUE;
	}
	return priv->action_group;
}

static void dtk_app_unbind_group_signals(GApplication *app)
{
	DTKApplicationPriv *priv = app->priv;
	if (!priv->action_group)
		return;
	for (guint i = 0; i < G_N_ELEMENTS(priv->action_group_handler_ids); i++) {
		if (priv->action_group_handler_ids[i])
			g_signal_handler_disconnect(priv->action_group,
						    priv->action_group_handler_ids[i]);
		priv->action_group_handler_ids[i] = 0;
	}
}

static void dtk_app_bind_group_signals(GApplication *app)
{
	DTKApplicationPriv *priv = app->priv;
	GActionGroup *group = priv->action_group;
	if (!group)
		return;
	priv->action_group_handler_ids[0] = g_signal_connect_data(
		group, "action-added", G_CALLBACK(dtk_app_forward_added), app, NULL, 0);
	priv->action_group_handler_ids[1] = g_signal_connect_data(
		group, "action-removed", G_CALLBACK(dtk_app_forward_removed), app, NULL, 0);
	priv->action_group_handler_ids[2] = g_signal_connect_data(
		group, "action-enabled-changed", G_CALLBACK(dtk_app_forward_enabled), app,
		NULL, 0);
	priv->action_group_handler_ids[3] = g_signal_connect_data(
		group, "action-state-changed", G_CALLBACK(dtk_app_forward_state), app, NULL, 0);
}

static gboolean dtk_app_group_has_action(GActionGroup *group, const gchar *name)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_has_action(dtk_app_get_group(app), name);
}

static gchar **dtk_app_group_list_actions(GActionGroup *group)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_list_actions(dtk_app_get_group(app));
}

static gboolean dtk_app_group_get_enabled(GActionGroup *group, const gchar *name)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_get_action_enabled(dtk_app_get_group(app), name);
}

static const GVariantType *dtk_app_group_get_param_type(GActionGroup *group, const gchar *name)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_get_action_parameter_type(dtk_app_get_group(app), name);
}

static const GVariantType *dtk_app_group_get_state_type(GActionGroup *group, const gchar *name)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_get_action_state_type(dtk_app_get_group(app), name);
}

static GVariant *dtk_app_group_get_state_hint(GActionGroup *group, const gchar *name)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_get_action_state_hint(dtk_app_get_group(app), name);
}

static GVariant *dtk_app_group_get_state(GActionGroup *group, const gchar *name)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_get_action_state(dtk_app_get_group(app), name);
}

static void dtk_app_group_change_state(GActionGroup *group, const gchar *name, GVariant *value)
{
	GApplication *app = G_APPLICATION(group);
	g_action_group_change_action_state(dtk_app_get_group(app), name, value);
}

static void dtk_app_group_activate(GActionGroup *group, const gchar *name, GVariant *parameter)
{
	GApplication *app = G_APPLICATION(group);
	g_action_group_activate_action(dtk_app_get_group(app), name, parameter);
}

static gboolean dtk_app_group_query(GActionGroup *group, const gchar *name, gboolean *enabled,
				    const GVariantType **parameter_type,
				    const GVariantType **state_type, GVariant **state_hint,
				    GVariant **state)
{
	GApplication *app = G_APPLICATION(group);
	return g_action_group_query_action(dtk_app_get_group(app), name, enabled, parameter_type,
					   state_type, state_hint, state);
}

static GAction *dtk_app_map_lookup(GActionMap *map, const gchar *name)
{
	GApplication *app = G_APPLICATION(map);
	return g_action_map_lookup_action(G_ACTION_MAP(dtk_app_get_group(app)), name);
}

static void dtk_app_map_add(GActionMap *map, GAction *action)
{
	GApplication *app = G_APPLICATION(map);
	g_action_map_add_action(G_ACTION_MAP(dtk_app_get_group(app)), action);
}

static void dtk_app_map_remove(GActionMap *map, const gchar *name)
{
	GApplication *app = G_APPLICATION(map);
	g_action_map_remove_action(G_ACTION_MAP(dtk_app_get_group(app)), name);
}

static void g_application_action_group_iface_init(GActionGroupInterface *iface)
{
	iface->has_action = dtk_app_group_has_action;
	iface->list_actions = dtk_app_group_list_actions;
	iface->get_action_enabled = dtk_app_group_get_enabled;
	iface->get_action_parameter_type = dtk_app_group_get_param_type;
	iface->get_action_state_type = dtk_app_group_get_state_type;
	iface->get_action_state_hint = dtk_app_group_get_state_hint;
	iface->get_action_state = dtk_app_group_get_state;
	iface->change_action_state = dtk_app_group_change_state;
	iface->activate_action = dtk_app_group_activate;
	iface->query_action = dtk_app_group_query;
}

static void g_application_action_map_iface_init(GActionMapInterface *iface)
{
	iface->lookup_action = dtk_app_map_lookup;
	iface->add_action = dtk_app_map_add;
	iface->remove_action = dtk_app_map_remove;
}

G_DEFINE_TYPE_WITH_CODE(GApplication, g_application, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_GROUP,
					      g_application_action_group_iface_init)
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_MAP,
					      g_application_action_map_iface_init))

enum {
	APP_PROP_0,
	APP_PROP_APPLICATION_ID,
	APP_PROP_FLAGS,
	APP_PROP_INACTIVITY_TIMEOUT,
	APP_PROP_IS_REGISTERED,
	APP_PROP_IS_REMOTE,
	APP_PROP_IS_BUSY,
	APP_PROP_RESOURCE_BASE_PATH,
	APP_PROP_VERSION,
	APP_PROP_ACTION_GROUP,
	APP_PROP_MENUBAR
};

static void g_application_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	GApplication *self = G_APPLICATION(object);
	DTKApplicationPriv *priv = self->priv;
	switch (prop_id) {
	case APP_PROP_APPLICATION_ID:
		g_free(priv->application_id);
		priv->application_id = g_value_dup_string(value);
		break;
	case APP_PROP_FLAGS:
		priv->flags = (GApplicationFlags)g_value_get_uint(value);
		break;
	case APP_PROP_INACTIVITY_TIMEOUT:
		priv->inactivity_timeout = g_value_get_uint(value);
		break;
	case APP_PROP_RESOURCE_BASE_PATH:
		g_free(priv->resource_base_path);
		priv->resource_base_path = g_value_dup_string(value);
		break;
	case APP_PROP_VERSION:
		g_free(priv->version);
		priv->version = g_value_dup_string(value);
		break;
	case APP_PROP_ACTION_GROUP:
		g_application_set_action_group(self, g_value_get_object(value));
		break;
	case APP_PROP_MENUBAR:
		if (priv->menubar)
			g_object_unref(priv->menubar);
		priv->menubar = g_value_dup_object(value);
		break;
	default:
		break;
	}
}

static void g_application_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	GApplication *self = G_APPLICATION(object);
	DTKApplicationPriv *priv = self->priv;
	switch (prop_id) {
	case APP_PROP_APPLICATION_ID:
		g_value_set_string(value, priv->application_id);
		break;
	case APP_PROP_FLAGS:
		g_value_set_uint(value, (guint)priv->flags);
		break;
	case APP_PROP_INACTIVITY_TIMEOUT:
		g_value_set_uint(value, priv->inactivity_timeout);
		break;
	case APP_PROP_IS_REGISTERED:
		g_value_set_boolean(value, priv->registered);
		break;
	case APP_PROP_IS_REMOTE:
		g_value_set_boolean(value, priv->remote);
		break;
	case APP_PROP_IS_BUSY:
		g_value_set_boolean(value, priv->busy);
		break;
	case APP_PROP_RESOURCE_BASE_PATH:
		g_value_set_string(value, priv->resource_base_path);
		break;
	case APP_PROP_VERSION:
		g_value_set_string(value, priv->version);
		break;
	case APP_PROP_ACTION_GROUP:
		g_value_set_object(value, dtk_app_get_group(self));
		break;
	case APP_PROP_MENUBAR:
		g_value_set_object(value, priv->menubar);
		break;
	default:
		break;
	}
}

static void g_application_finalize(GObject *object)
{
	GApplication *self = G_APPLICATION(object);
	DTKApplicationPriv *priv = self->priv;
	if (priv) {
		if (priv->loop) {
			g_main_loop_unref(priv->loop);
			priv->loop = NULL;
		}
		if (priv->action_group) {
			dtk_app_unbind_group_signals(self);
			g_object_unref(priv->action_group);
			priv->action_group = NULL;
		}
		if (priv->menubar)
			g_object_unref(priv->menubar);
		if (priv->option_blocks) {
			for (guint i = 0; i < priv->option_blocks->len; i++) {
				DTKOptionEntryBlock *b = priv->option_blocks->pdata[i];
				g_free(b->entries);
				g_free(b);
			}
			g_ptr_array_unref(priv->option_blocks);
		}
		g_free(priv->application_id);
		g_free(priv->resource_base_path);
		g_free(priv->version);
		g_free(priv->option_param_string);
		g_free(priv->option_summary);
		g_free(priv->option_description);
		g_free(priv);
	}
	if (dtk_default_application == self)
		dtk_default_application = NULL;
	G_OBJECT_CLASS(g_application_parent_class)->finalize(object);
}

static void g_application_real_startup(GApplication *application)
{
	(void)application;
}

static void g_application_class_init(GApplicationClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	klass->startup = g_application_real_startup;
	object_class->set_property = g_application_set_property;
	object_class->get_property = g_application_get_property;
	object_class->finalize = g_application_finalize;
	g_object_class_install_property(
		object_class, APP_PROP_APPLICATION_ID,
		g_param_spec_string("application-id", "Application ID", "Application ID", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_FLAGS,
		g_param_spec_uint("flags", "Flags", "Application flags", 0, 0xffffffffu, 0,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_INACTIVITY_TIMEOUT,
		g_param_spec_uint("inactivity-timeout", "Inactivity timeout",
				  "Inactivity timeout in milliseconds", 0, 0xffffffffu, 0,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_IS_REGISTERED,
		g_param_spec_boolean("is-registered", "Is registered", "Whether registered", FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_IS_REMOTE,
		g_param_spec_boolean("is-remote", "Is remote", "Whether remote", FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_IS_BUSY,
		g_param_spec_boolean("is-busy", "Is busy", "Whether busy", FALSE,
				     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_RESOURCE_BASE_PATH,
		g_param_spec_string("resource-base-path", "Resource base path",
				    "Resource base path", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_VERSION,
		g_param_spec_string("version", "Version", "Application version", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_ACTION_GROUP,
		g_param_spec_object("action-group", "Action group", "Action group",
				    G_TYPE_ACTION_GROUP,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, APP_PROP_MENUBAR,
		g_param_spec_object("menubar", "Menubar", "Application menubar model",
				    G_TYPE_MENU_MODEL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

	GSignalFlags sig_flags = G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS;
	g_signal_new("startup", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, startup), NULL, NULL, NULL, G_TYPE_NONE,
		     0);
	g_signal_new("activate", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, activate), NULL, NULL, NULL, G_TYPE_NONE,
		     0);
	g_signal_new("open", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, open), NULL, NULL, NULL, G_TYPE_NONE, 3,
		     G_TYPE_POINTER, G_TYPE_INT, G_TYPE_STRING);
	g_signal_new("command-line", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, command_line), NULL, NULL, NULL,
		     G_TYPE_INT, 1, G_TYPE_APPLICATION_COMMAND_LINE);
	g_signal_new("handle-local-options", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, handle_local_options), NULL, NULL, NULL,
		     G_TYPE_INT, 1, G_TYPE_POINTER);
	g_signal_new("before-emit", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, before_emit), NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_VARIANT);
	g_signal_new("after-emit", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, after_emit), NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_VARIANT);
	g_signal_new("shutdown", G_TYPE_APPLICATION, sig_flags,
		     G_STRUCT_OFFSET(GApplicationClass, shutdown), NULL, NULL, NULL, G_TYPE_NONE,
		     0);
}

static void g_application_init(GApplication *self)
{
	DTKApplicationPriv *priv = g_new0(DTKApplicationPriv, 1);
	self->priv = priv;
	priv->option_blocks = g_ptr_array_new();
}

gboolean g_application_id_is_valid(const gchar *application_id)
{
	if (!application_id || !*application_id)
		return FALSE;
	gsize len = strlen(application_id);
	if (len > 255 || application_id[0] == '.' || application_id[len - 1] == '.')
		return FALSE;
	gint elements = 0;
	const gchar *p = application_id;
	while (*p) {
		const gchar *dot = strchr(p, '.');
		gsize elen = dot ? (gsize)(dot - p) : strlen(p);
		if (elen == 0)
			return FALSE;
		if (!(g_ascii_isalpha(p[0]) || p[0] == '_'))
			return FALSE;
		for (gsize i = 0; i < elen; i++) {
			guchar c = (guchar)p[i];
			if (!(g_ascii_isalnum((gchar)c) || c == '-' || c == '_'))
				return FALSE;
		}
		elements++;
		if (!dot)
			break;
		p = dot + 1;
	}
	return elements >= 2;
}

GApplication *g_application_new(const gchar *application_id, GApplicationFlags flags)
{
	g_return_val_if_fail(application_id == NULL || g_application_id_is_valid(application_id),
			     NULL);
	GApplication *app = g_object_new(G_TYPE_APPLICATION, NULL);
	DTKApplicationPriv *priv = app->priv;
	priv->application_id = g_strdup(application_id);
	priv->flags = flags;
	if (!dtk_default_application)
		g_application_set_default(app);
	return app;
}

const gchar *g_application_get_application_id(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->application_id :
		       NULL;
}

void g_application_set_application_id(GApplication *application, const gchar *application_id)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	g_free(priv->application_id);
	priv->application_id = g_strdup(application_id);
}

const gchar *g_application_get_version(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->version : NULL;
}

void g_application_set_version(GApplication *application, const gchar *version)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	g_free(priv->version);
	priv->version = g_strdup(version);
}

const gchar *g_application_get_resource_base_path(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->resource_base_path : NULL;
}

void g_application_set_resource_base_path(GApplication *application, const gchar *resource_path)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	g_free(priv->resource_base_path);
	priv->resource_base_path = g_strdup(resource_path);
}

guint g_application_get_inactivity_timeout(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->inactivity_timeout : 0;
}

void g_application_set_inactivity_timeout(GApplication *application, guint inactivity_timeout)
{
	if (application && application->priv)
		((DTKApplicationPriv *)application->priv)->inactivity_timeout =
			inactivity_timeout;
}

GApplicationFlags g_application_get_flags(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->flags :
		       G_APPLICATION_DEFAULT_FLAGS;
}

void g_application_set_flags(GApplication *application, GApplicationFlags flags)
{
	if (application && application->priv)
		((DTKApplicationPriv *)application->priv)->flags = flags;
}

void g_application_set_action_group(GApplication *application, GActionGroup *action_group)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	if (priv->action_group == action_group)
		return;
	dtk_app_unbind_group_signals(application);
	if (priv->action_group && priv->own_action_group)
		g_object_unref(priv->action_group);
	priv->action_group = NULL;
	priv->own_action_group = FALSE;
	if (action_group) {
		priv->action_group = action_group;
		priv->own_action_group = FALSE;
	} else {
		priv->action_group = G_ACTION_GROUP(g_simple_action_group_new());
		priv->own_action_group = TRUE;
	}
	dtk_app_bind_group_signals(application);
}

gboolean g_application_get_is_registered(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->registered : FALSE;
}

gboolean g_application_get_is_remote(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->remote : FALSE;
}

gboolean g_application_register(GApplication *application, GCancellable *cancellable,
				GError **error)
{
	if (!application || !application->priv)
		return FALSE;
	DTKApplicationPriv *priv = application->priv;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (priv->registered)
		return TRUE;
	if (priv->application_id && !g_application_id_is_valid(priv->application_id)) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid application ID '%s'", priv->application_id);
		return FALSE;
	}
	priv->registered = TRUE;
	priv->remote = FALSE;
	if (!priv->startup_emitted) {
		priv->startup_emitted = TRUE;
		g_signal_emit_by_name(application, "startup");
	}
	return TRUE;
}

void g_application_hold(GApplication *application)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	if (priv->n_holds == G_MAXINT) {
		g_warning("g_application_hold: hold count overflow");
		return;
	}
	priv->n_holds++;
}

void g_application_release(GApplication *application)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	if (priv->n_holds == 0) {
		g_warning("g_application_release: assertion 'application->priv->use_count > 0' failed");
		return;
	}
	priv->n_holds--;
	if (priv->n_holds == 0 && priv->loop)
		g_main_loop_quit(priv->loop);
}

void g_application_activate(GApplication *application)
{
	if (!application)
		return;
	if (!g_application_get_is_registered(application))
		g_application_register(application, NULL, NULL);
	g_signal_emit_by_name(application, "activate");
}

void g_application_open(GApplication *application, GFile **files, gint n_files,
			const gchar *hint)
{
	if (!application)
		return;
	if (!g_application_get_is_registered(application))
		g_application_register(application, NULL, NULL);
	g_signal_emit_by_name(application, "open", files, n_files, hint ? hint : "");
}

void g_application_quit(GApplication *application)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	priv->quit_requested = TRUE;
	if (priv->loop)
		g_main_loop_quit(priv->loop);
}

GApplication *g_application_get_default(void)
{
	return dtk_default_application;
}

void g_application_set_default(GApplication *application)
{
	if (dtk_default_application == application)
		return;
	dtk_default_application = application;
	if (application)
		g_object_weak_ref(G_OBJECT(application), dtk_application_default_weak_notify, NULL);
}

void g_application_mark_busy(GApplication *application)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	if (priv->busy_count == G_MAXINT) {
		g_warning("g_application_mark_busy: busy count overflow");
		return;
	}
	priv->busy_count++;
	if (priv->busy_count == 1) {
		priv->busy = TRUE;
		g_object_notify(G_OBJECT(application), "is-busy");
	}
}

void g_application_unmark_busy(GApplication *application)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	if (priv->busy_count <= 0) {
		g_warning("g_application_unmark_busy: assertion failed");
		return;
	}
	priv->busy_count--;
	if (priv->busy_count == 0) {
		priv->busy = FALSE;
		g_object_notify(G_OBJECT(application), "is-busy");
	}
}

gboolean g_application_get_is_busy(GApplication *application)
{
	return application && application->priv ?
		       ((DTKApplicationPriv *)application->priv)->busy : FALSE;
}

void g_application_add_main_option_entries(GApplication *application,
					   const GOptionEntry *entries)
{
	if (!application || !entries || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	guint n = 0;
	while (entries[n].long_name != NULL)
		n++;
	if (n == 0)
		return;
	DTKOptionEntryBlock *block = g_new0(DTKOptionEntryBlock, 1);
	block->n = n;
	block->entries = g_new0(GOptionEntry, n + 1);
	for (guint i = 0; i < n; i++) {
		block->entries[i] = entries[i];
		if (entries[i].long_name)
			block->entries[i].long_name = g_intern_string(entries[i].long_name);
		if (entries[i].description)
			block->entries[i].description = g_intern_string(entries[i].description);
		if (entries[i].arg_description)
			block->entries[i].arg_description =
				g_intern_string(entries[i].arg_description);
	}
	g_ptr_array_add(priv->option_blocks, block);
}

void g_application_add_main_option(GApplication *application, const char *long_name,
				   char short_name, GOptionFlags flags, GOptionArg arg,
				   const char *description, const char *arg_description)
{
	GOptionEntry entry = {
		.long_name = long_name,
		.short_name = short_name,
		.flags = (gint)flags,
		.arg = arg,
		.arg_data = NULL,
		.description = description,
		.arg_description = arg_description
	};
	GOptionEntry entries[2] = { entry, { .long_name = NULL } };
	g_application_add_main_option_entries(application, entries);
}

void g_application_set_option_context_parameter_string(GApplication *application,
						       const gchar *str)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	g_free(priv->option_param_string);
	priv->option_param_string = g_strdup(str);
}

void g_application_set_option_context_summary(GApplication *application, const gchar *summary)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	g_free(priv->option_summary);
	priv->option_summary = g_strdup(summary);
}

void g_application_set_option_context_description(GApplication *application,
						  const gchar *description)
{
	if (!application || !application->priv)
		return;
	DTKApplicationPriv *priv = application->priv;
	g_free(priv->option_description);
	priv->option_description = g_strdup(description);
}

static gchar **dtk_app_copy_argv(gint argc, gchar **argv, gint *out_argc)
{
	if (argc < 0 || (argc > 0 && !argv))
		argc = 0;
	gsize n = (gsize)argc;
	if (n == G_MAXSIZE)
		return NULL;
	gchar **copy = g_new0(gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		copy[i] = g_strdup(argv[i] ? argv[i] : "");
	if (out_argc)
		*out_argc = (gint)n;
	return copy;
}

static DTKCommandLinePriv *dtk_cmdline_setup(GApplicationCommandLine *cl, gint argc,
					     gchar **argv)
{
	DTKCommandLinePriv *priv = cl->priv;
	priv->argc = argc;
	priv->argv = dtk_app_copy_argv(argc, argv, NULL);
	priv->cwd = g_get_current_dir();
	priv->environ = g_get_environ();
	priv->options = g_variant_dict_new(NULL);
	priv->is_remote = FALSE;
	return priv;
}

static gint dtk_app_dispatch(GApplication *application, gint argc, gchar **argv)
{
	DTKApplicationPriv *priv = application->priv;
	GVariantDict *options_dict = g_variant_dict_new(NULL);
	gint handled = -1;
	guint hlo_id = g_signal_lookup("handle-local-options", G_TYPE_APPLICATION);
	GApplicationClass *klass = G_APPLICATION_GET_CLASS(application);
	if ((hlo_id && g_signal_has_handler_pending(application, hlo_id, 0, TRUE)) ||
	    (klass && klass->handle_local_options))
		g_signal_emit_by_name(application, "handle-local-options", options_dict, &handled);
	g_variant_dict_unref(options_dict);
	if (handled != -1)
		return handled;
	if (priv->flags & G_APPLICATION_HANDLES_COMMAND_LINE) {
		GApplicationCommandLine *cl = g_object_new(G_TYPE_APPLICATION_COMMAND_LINE, NULL);
		dtk_cmdline_setup(cl, argc, argv);
		gint status = 0;
		g_signal_emit_by_name(application, "command-line", cl, &status);
		g_object_unref(cl);
		return status;
	}
	if ((priv->flags & G_APPLICATION_HANDLES_OPEN) && argc > 1) {
		GPtrArray *files = g_ptr_array_new_with_free_func(g_object_unref);
		for (gint i = 1; i < argc; i++) {
			if (!argv || !argv[i])
				continue;
			GFile *f = g_file_new_for_commandline_arg(argv[i]);
			if (f)
				g_ptr_array_add(files, f);
		}
		g_signal_emit_by_name(application, "open",
				      (GFile **)files->pdata, (gint)files->len, "");
		g_ptr_array_unref(files);
	} else {
		g_signal_emit_by_name(application, "activate");
	}
	return 0;
}

int g_application_run(GApplication *application, int argc, char **argv)
{
	if (!application || !application->priv)
		return 0;
	DTKApplicationPriv *priv = application->priv;
	priv->quit_requested = FALSE;
	if (argc > 0 && argv && argv[0]) {
		gchar *base = g_path_get_basename(argv[0]);
		g_set_prgname(base);
		g_free(base);
	}
	GError *error = NULL;
	if (!g_application_register(application, NULL, &error)) {
		if (error) {
			g_printerr("%s\n", error->message);
			g_error_free(error);
		}
		return 1;
	}
	gint app_argc = argc;
	gchar **app_argv = dtk_app_copy_argv(argc, argv, NULL);
	if (!app_argv) {
		g_printerr("Invalid argument list\n");
		return 1;
	}
	gint status = 0;
	/* Parse GApplication-added options if any. */
	if (priv->option_blocks && priv->option_blocks->len > 0) {
		GOptionContext *ctx = g_option_context_new(priv->option_param_string);
		if (priv->option_summary)
			g_option_context_set_summary(ctx, priv->option_summary);
		if (priv->option_description)
			g_option_context_set_description(ctx, priv->option_description);
		for (guint i = 0; i < priv->option_blocks->len; i++) {
			DTKOptionEntryBlock *b = priv->option_blocks->pdata[i];
			g_option_context_add_main_entries(ctx, b->entries, NULL);
		}
		GError *opt_error = NULL;
		if (!g_option_context_parse(ctx, &app_argc, &app_argv, &opt_error)) {
			if (opt_error) {
				g_printerr("%s\n", opt_error->message);
				g_error_free(opt_error);
			}
			g_option_context_free(ctx);
			g_strfreev(app_argv);
			return 1;
		}
		g_option_context_free(ctx);
	}
	status = dtk_app_dispatch(application, app_argc, app_argv);
	g_strfreev(app_argv);
	if (!priv->quit_requested && priv->n_holds > 0) {
		priv->loop = g_main_loop_new(NULL, FALSE);
		g_main_loop_run(priv->loop);
		g_main_loop_unref(priv->loop);
		priv->loop = NULL;
	}
	priv->shutdown_emitted = TRUE;
	g_signal_emit_by_name(application, "shutdown");
	priv->registered = FALSE;
	priv->startup_emitted = FALSE;
	priv->shutdown_emitted = FALSE;
	priv->remote = FALSE;
	return status;
}

/* ------------------------------------------------------------------ */
/* GApplicationCommandLine                                             */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GApplicationCommandLine, g_application_command_line, G_TYPE_OBJECT)

static void g_application_command_line_finalize(GObject *object)
{
	GApplicationCommandLine *self = (GApplicationCommandLine *)object;
	DTKCommandLinePriv *priv = self->priv;
	if (priv) {
		g_strfreev(priv->argv);
		g_free(priv->cwd);
		g_strfreev(priv->environ);
		if (priv->options)
			g_variant_dict_unref(priv->options);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_application_command_line_parent_class)->finalize(object);
}

static void g_application_command_line_class_init(GApplicationCommandLineClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_application_command_line_finalize;
}

static void g_application_command_line_init(GApplicationCommandLine *self)
{
	DTKCommandLinePriv *priv = g_new0(DTKCommandLinePriv, 1);
	self->priv = priv;
}

gchar **g_application_command_line_get_arguments(GApplicationCommandLine *cmdline, int *argc)
{
	if (!cmdline || !cmdline->priv) {
		if (argc) *argc = 0;
		return NULL;
	}
	DTKCommandLinePriv *priv = cmdline->priv;
	if (argc)
		*argc = priv->argc;
	return dtk_app_copy_argv(priv->argc, priv->argv, NULL);
}

GVariantDict *g_application_command_line_get_options_dict(GApplicationCommandLine *cmdline)
{
	return cmdline && cmdline->priv ? ((DTKCommandLinePriv *)cmdline->priv)->options : NULL;
}

GInputStream *g_application_command_line_get_stdin(GApplicationCommandLine *cmdline)
{
	(void)cmdline;
	return NULL;
}

const gchar *const *g_application_command_line_get_environ(GApplicationCommandLine *cmdline)
{
	return cmdline && cmdline->priv ?
		       (const gchar *const *)((DTKCommandLinePriv *)cmdline->priv)->environ :
		       NULL;
}

const gchar *g_application_command_line_getenv(GApplicationCommandLine *cmdline,
						const gchar *name)
{
	if (!cmdline || !cmdline->priv)
		return NULL;
	return g_environ_getenv(((DTKCommandLinePriv *)cmdline->priv)->environ, name);
}

const gchar *g_application_command_line_get_cwd(GApplicationCommandLine *cmdline)
{
	return cmdline && cmdline->priv ?
		       ((DTKCommandLinePriv *)cmdline->priv)->cwd : NULL;
}

gboolean g_application_command_line_get_is_remote(GApplicationCommandLine *cmdline)
{
	return cmdline && cmdline->priv ?
		       ((DTKCommandLinePriv *)cmdline->priv)->is_remote : FALSE;
}

void g_application_command_line_print_literal(GApplicationCommandLine *cmdline,
					       const gchar *message)
{
	(void)cmdline;
	if (message)
		fputs(message, stdout);
}

void g_application_command_line_printerr_literal(GApplicationCommandLine *cmdline,
						  const gchar *message)
{
	(void)cmdline;
	if (message)
		fputs(message, stderr);
}

void g_application_command_line_print(GApplicationCommandLine *cmdline, const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	gchar *msg = g_strdup_vprintf(format, ap);
	va_end(ap);
	g_application_command_line_print_literal(cmdline, msg);
	g_free(msg);
}

void g_application_command_line_printerr(GApplicationCommandLine *cmdline,
					 const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	gchar *msg = g_strdup_vprintf(format, ap);
	va_end(ap);
	g_application_command_line_printerr_literal(cmdline, msg);
	g_free(msg);
}

int g_application_command_line_get_exit_status(GApplicationCommandLine *cmdline)
{
	return cmdline && cmdline->priv ?
		       ((DTKCommandLinePriv *)cmdline->priv)->exit_status : 0;
}

void g_application_command_line_set_exit_status(GApplicationCommandLine *cmdline,
						 int exit_status)
{
	if (cmdline && cmdline->priv)
		((DTKCommandLinePriv *)cmdline->priv)->exit_status = exit_status;
}

GVariant *g_application_command_line_get_platform_data(GApplicationCommandLine *cmdline)
{
	(void)cmdline;
	return NULL;
}

GFile *g_application_command_line_create_file_for_arg(GApplicationCommandLine *cmdline,
						       const gchar *arg)
{
	if (!arg)
		return NULL;
	if (g_path_is_absolute(arg))
		return g_file_new_for_path(arg);
	DTKCommandLinePriv *priv = cmdline && cmdline->priv ? cmdline->priv : NULL;
	if (priv && priv->cwd) {
		gchar *path = g_build_filename(priv->cwd, arg, NULL);
		GFile *file = g_file_new_for_path(path);
		g_free(path);
		return file;
	}
	return g_file_new_for_path(arg);
}

void g_application_command_line_done(GApplicationCommandLine *cmdline)
{
	(void)cmdline;
}
