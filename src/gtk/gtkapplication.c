/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkApplication.
 *
 * A GApplication subclass that tracks GtkWindow toplevels and holds the
 * application alive while at least one window is registered.  It is local
 * single-process like DTK's GApplication (no D-Bus uniqueness).
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"

#include <string.h>

typedef struct {
	GList *windows; /* borrowed GtkWindow pointers, one hold each */
	GHashTable *destroy_handlers; /* GtkWindow* -> GUINT_TO_POINTER(id) */
	GMenuModel *menubar; /* owned */
	GHashTable *accels; /* action name -> char** accelerators */
	guint next_window_id;
	gboolean register_session;
} GtkApplicationPrivate;

static GtkApplicationPrivate *app_get_priv(GtkApplication *application)
{
	return g_type_instance_get_private((GTypeInstance *)application,
					   GTK_TYPE_APPLICATION);
}

G_DEFINE_TYPE_WITH_PRIVATE(GtkApplication, gtk_application, G_TYPE_APPLICATION)

static void on_window_destroy(GtkWidget *widget, gpointer user_data)
{
	GtkApplication *application = user_data;
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (priv->destroy_handlers)
		g_hash_table_remove(priv->destroy_handlers, widget);
	GList *link = g_list_find(priv->windows, widget);
	if (!link)
		return;
	priv->windows = g_list_delete_link(priv->windows, link);
	dtk_window_set_application_internal(GTK_WINDOW(widget), NULL);
	g_signal_emit_by_name(application, "window-removed", widget);
	g_application_release(G_APPLICATION(application));
}

static void gtk_application_finalize(GObject *object)
{
	GtkApplication *application = GTK_APPLICATION(object);
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (priv->destroy_handlers) {
		GHashTableIter iter;
		gpointer key, value;
		g_hash_table_iter_init(&iter, priv->destroy_handlers);
		while (g_hash_table_iter_next(&iter, &key, &value)) {
			GtkWidget *widget = key;
			guint handler_id = GPOINTER_TO_UINT(value);
			if (handler_id)
				g_signal_handler_disconnect(widget, handler_id);
			if (GTK_IS_WINDOW(widget))
				dtk_window_set_application_internal(GTK_WINDOW(widget), NULL);
		}
		g_hash_table_destroy(priv->destroy_handlers);
		priv->destroy_handlers = NULL;
	}
	g_list_free(priv->windows);
	priv->windows = NULL;
	if (priv->menubar) {
		g_object_unref(priv->menubar);
		priv->menubar = NULL;
	}
	if (priv->accels) {
		g_hash_table_destroy(priv->accels);
		priv->accels = NULL;
	}
	G_OBJECT_CLASS(gtk_application_parent_class)->finalize(object);
}

static void gtk_application_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkApplicationPrivate *priv = app_get_priv(GTK_APPLICATION(object));
	switch (prop_id) {
	case 1:
		g_value_set_boolean(value, priv->register_session);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_application_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkApplicationPrivate *priv = app_get_priv(GTK_APPLICATION(object));
	switch (prop_id) {
	case 1:
		priv->register_session = g_value_get_boolean(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_application_startup(GApplication *application)
{
	G_APPLICATION_CLASS(gtk_application_parent_class)->startup(application);
	if (!gtk_is_initialized())
		gtk_init();
	GdkDisplay *display = gdk_display_get_default();
	const char *base = g_application_get_resource_base_path(application);
	if (display && base && *base) {
		GtkIconTheme *theme = gtk_icon_theme_get_for_display(display);
		const char *sep = (base[strlen(base) - 1] == '/') ? "" : "/";
		char *path = g_strdup_printf("%s%sicons/", base, sep);
		gtk_icon_theme_add_resource_path(theme, path);
		g_free(path);
	}
}

static void gtk_application_class_init(GtkApplicationClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GApplicationClass *application_class = G_APPLICATION_CLASS(klass);
	object_class->finalize = gtk_application_finalize;
	object_class->get_property = gtk_application_get_property;
	object_class->set_property = gtk_application_set_property;
	g_object_class_install_property(object_class, 1,
		g_param_spec_boolean("register-session", "Register session",
				     "Register with the session manager (ignored on DTK)",
				     FALSE, G_PARAM_READWRITE));
	application_class->startup = gtk_application_startup;

	g_signal_new("window-added", GTK_TYPE_APPLICATION, G_SIGNAL_RUN_LAST,
		     0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
	g_signal_new("window-removed", GTK_TYPE_APPLICATION, G_SIGNAL_RUN_LAST,
		     0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
}

static void gtk_application_init(GtkApplication *application)
{
	GtkApplicationPrivate *priv = app_get_priv(application);
	priv->windows = NULL;
	priv->destroy_handlers = g_hash_table_new(g_direct_hash, g_direct_equal);
	priv->menubar = NULL;
	priv->accels = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
						   (GDestroyNotify)g_strfreev);
	priv->next_window_id = 1;
	priv->register_session = FALSE;
}

GtkApplication *gtk_application_new(const char *application_id, GApplicationFlags flags)
{
	g_return_val_if_fail(application_id == NULL || g_application_id_is_valid(application_id),
			     NULL);
	GtkApplication *application = g_object_new(GTK_TYPE_APPLICATION, "application-id",
						   application_id, "flags", (guint)flags, NULL);
	if (!g_application_get_default())
		g_application_set_default(G_APPLICATION(application));
	return application;
}

void gtk_application_add_window(GtkApplication *application, GtkWindow *window)
{
	g_return_if_fail(GTK_IS_APPLICATION(application));
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (g_list_find(priv->windows, window))
		return;
	priv->windows = g_list_append(priv->windows, window);
	dtk_window_set_application_internal(window, application);
	guint handler_id = g_signal_connect_data(window, "destroy", G_CALLBACK(on_window_destroy),
						 application, NULL, 0);
	g_hash_table_replace(priv->destroy_handlers, window, GUINT_TO_POINTER(handler_id));
	g_application_hold(G_APPLICATION(application));
	g_signal_emit_by_name(application, "window-added", window);
}

void gtk_application_remove_window(GtkApplication *application, GtkWindow *window)
{
	g_return_if_fail(GTK_IS_APPLICATION(application));
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkApplicationPrivate *priv = app_get_priv(application);
	GList *link = g_list_find(priv->windows, window);
	if (!link)
		return;
	priv->windows = g_list_delete_link(priv->windows, link);
	gpointer handler = g_hash_table_lookup(priv->destroy_handlers, window);
	if (handler) {
		g_hash_table_remove(priv->destroy_handlers, window);
		if (GPOINTER_TO_UINT(handler))
			g_signal_handler_disconnect(window, GPOINTER_TO_UINT(handler));
	}
	dtk_window_set_application_internal(GTK_WINDOW(window), NULL);
	g_signal_emit_by_name(application, "window-removed", window);
	g_application_release(G_APPLICATION(application));
}

GList *gtk_application_get_windows(GtkApplication *application)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), NULL);
	return g_list_copy(app_get_priv(application)->windows);
}

GMenuModel *gtk_application_get_menubar(GtkApplication *application)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), NULL);
	return app_get_priv(application)->menubar;
}

void gtk_application_set_menubar(GtkApplication *application, GMenuModel *menubar)
{
	g_return_if_fail(GTK_IS_APPLICATION(application));
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (priv->menubar == menubar)
		return;
	if (priv->menubar)
		g_object_unref(priv->menubar);
	priv->menubar = menubar ? g_object_ref(menubar) : NULL;
}

GtkWindow *gtk_application_get_active_window(GtkApplication *application)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), NULL);
	GList *windows = app_get_priv(application)->windows;
	for (GList *l = windows; l; l = l->next) {
		GtkWindow *window = l->data;
		if (gtk_widget_get_mapped(GTK_WIDGET(window)))
			return window;
	}
	for (GList *l = windows; l; l = l->next) {
		GtkWindow *window = l->data;
		if (gtk_widget_get_visible(GTK_WIDGET(window)))
			return window;
	}
	return windows ? windows->data : NULL;
}

GtkWindow *gtk_application_get_window_by_id(GtkApplication *application, guint id)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), NULL);
	for (GList *l = app_get_priv(application)->windows; l; l = l->next) {
		GtkWindow *window = l->data;
		if (GTK_IS_APPLICATION_WINDOW(window) &&
		    gtk_application_window_get_id(GTK_APPLICATION_WINDOW(window)) == id)
			return window;
	}
	(void)id;
	return NULL;
}

guint gtk_application_inhibit(GtkApplication *application, GtkWindow *window, guint flags,
			      const char *reason)
{
	(void)application;
	(void)window;
	(void)flags;
	(void)reason;
	return 0;
}

void gtk_application_uninhibit(GtkApplication *application, guint cookie)
{
	(void)application;
	(void)cookie;
}

char **gtk_application_list_action_descriptions(GtkApplication *application)
{
	(void)application;
	return g_new0(char *, 1);
}

void gtk_application_set_accels_for_action(GtkApplication *application,
					   const char *detailed_action_name,
					   const char *const *accels)
{
	g_return_if_fail(GTK_IS_APPLICATION(application));
	g_return_if_fail(detailed_action_name != NULL);
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (!accels || !accels[0]) {
		if (priv->accels)
			g_hash_table_remove(priv->accels, detailed_action_name);
		return;
	}
	char **copy = g_new0(char *, 1);
	guint n = 0;
	for (const char *const *a = accels; *a; a++)
		n++;
	copy = g_new0(char *, n + 1);
	for (guint i = 0; i < n; i++)
		copy[i] = g_strdup(accels[i]);
	g_hash_table_replace(priv->accels, g_strdup(detailed_action_name), copy);
}

char **gtk_application_get_accels_for_action(GtkApplication *application,
					     const char *detailed_action_name)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), g_new0(char *, 1));
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (detailed_action_name && priv->accels) {
		char **found = g_hash_table_lookup(priv->accels, detailed_action_name);
		if (found) {
			guint n = 0;
			while (found[n])
				n++;
			char **out = g_new0(char *, n + 1);
			for (guint i = 0; i < n; i++)
				out[i] = g_strdup(found[i]);
			return out;
		}
	}
	return g_new0(char *, 1);
}

char **gtk_application_get_actions_for_accel(GtkApplication *application, const char *accel)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), g_new0(char *, 1));
	GtkApplicationPrivate *priv = app_get_priv(application);
	guint qkv = 0;
	GdkModifierType qmods = 0;
	GPtrArray *out = g_ptr_array_new();
	if (accel && priv->accels && dtk_accel_parse(accel, &qkv, &qmods)) {
		GHashTableIter iter;
		gpointer key, value;
		g_hash_table_iter_init(&iter, priv->accels);
		while (g_hash_table_iter_next(&iter, &key, &value)) {
			char **list = value;
			for (guint i = 0; list[i]; i++) {
				guint kv = 0;
				GdkModifierType mods = 0;
				if (dtk_accel_parse(list[i], &kv, &mods) && kv == qkv &&
				    mods == qmods) {
					g_ptr_array_add(out, g_strdup(key));
					break;
				}
			}
		}
	}
	g_ptr_array_add(out, NULL);
	return (char **)g_ptr_array_free(out, FALSE);
}

const char *dtk_application_lookup_accel(GtkApplication *application, GdkEvent *event)
{
	if (!application || !event)
		return NULL;
	GtkApplicationPrivate *priv = app_get_priv(application);
	if (!priv->accels)
		return NULL;
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, priv->accels);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		char **list = value;
		for (guint i = 0; list[i]; i++) {
			guint kv = 0;
			GdkModifierType mods = 0;
			if (dtk_accel_parse(list[i], &kv, &mods) &&
			    dtk_key_event_matches_accel(event, kv, mods))
				return key;
		}
	}
	return NULL;
}

/* ---- GtkApplicationWindow ---------------------------------------- */

typedef struct {
	gboolean show_menubar;
	guint id;
	GSimpleActionGroup *actions;
	guint signals[4];
} GtkApplicationWindowPrivate;

static GtkApplicationWindowPrivate *app_window_get_priv(GtkApplicationWindow *window)
{
	return g_type_instance_get_private((GTypeInstance *)window,
					   GTK_TYPE_APPLICATION_WINDOW);
}

static void window_action_group_iface_init(GActionGroupInterface *iface);
static void window_action_map_iface_init(GActionMapInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkApplicationWindow, gtk_application_window, GTK_TYPE_WINDOW,
			G_ADD_PRIVATE(GtkApplicationWindow)
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_GROUP,
					      window_action_group_iface_init)
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_MAP,
					      window_action_map_iface_init))

/* ---- GActionGroup / GActionMap delegation ------------------------ */

static gboolean window_group_has_action(GActionGroup *group, const char *name)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(group));
	return priv->actions && g_action_group_has_action(G_ACTION_GROUP(priv->actions), name);
}

static char **window_group_list_actions(GActionGroup *group)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(group));
	return priv->actions ? g_action_group_list_actions(G_ACTION_GROUP(priv->actions)) : NULL;
}

static gboolean window_group_query_action(GActionGroup *group, const char *name,
					  gboolean *enabled, const GVariantType **parameter_type,
					  const GVariantType **state_type, GVariant **state,
					  GVariant **state_hint)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(group));
	return priv->actions && g_action_group_query_action(G_ACTION_GROUP(priv->actions), name,
							      enabled, parameter_type,
							      state_type, state, state_hint);
}

static void window_group_activate_action(GActionGroup *group, const char *name, GVariant *parameter)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(group));
	if (priv->actions)
		g_action_group_activate_action(G_ACTION_GROUP(priv->actions), name, parameter);
}

static void window_group_change_action_state(GActionGroup *group, const char *name,
					     GVariant *value)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(group));
	if (priv->actions)
		g_action_group_change_action_state(G_ACTION_GROUP(priv->actions), name, value);
}

static void window_group_signal_forward(GSimpleActionGroup *actions, const char *name,
					gpointer user_data)
{
	(void)actions;
	guint id = g_signal_lookup("action-added", G_TYPE_ACTION_GROUP);
	if (id)
		g_signal_emit(user_data, id, 0, name);
}

static void window_group_removed_forward(GSimpleActionGroup *actions, const char *name,
					 gpointer user_data)
{
	(void)actions;
	guint id = g_signal_lookup("action-removed", G_TYPE_ACTION_GROUP);
	if (id)
		g_signal_emit(user_data, id, 0, name);
}

static void window_group_enabled_forward(GSimpleActionGroup *actions, const char *name,
					 gboolean enabled, gpointer user_data)
{
	(void)actions;
	guint id = g_signal_lookup("action-enabled-changed", G_TYPE_ACTION_GROUP);
	if (id)
		g_signal_emit(user_data, id, 0, name, enabled);
}

static void window_group_state_forward(GSimpleActionGroup *actions, const char *name,
				       GVariant *state, gpointer user_data)
{
	(void)actions;
	guint id = g_signal_lookup("action-state-changed", G_TYPE_ACTION_GROUP);
	if (id)
		g_signal_emit(user_data, id, 0, name, state);
}

static void window_action_group_iface_init(GActionGroupInterface *iface)
{
	iface->has_action = window_group_has_action;
	iface->list_actions = window_group_list_actions;
	iface->query_action = window_group_query_action;
	iface->activate_action = window_group_activate_action;
	iface->change_action_state = window_group_change_action_state;
}

static void window_map_add_action(GActionMap *map, GAction *action)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(map));
	if (priv->actions)
		g_action_map_add_action(G_ACTION_MAP(priv->actions), action);
}

static void window_map_remove_action(GActionMap *map, const char *name)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(map));
	if (priv->actions)
		g_action_map_remove_action(G_ACTION_MAP(priv->actions), name);
}

static GAction *window_map_lookup_action(GActionMap *map, const char *name)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(map));
	return priv->actions ? g_action_map_lookup_action(G_ACTION_MAP(priv->actions), name) : NULL;
}

static void window_action_map_iface_init(GActionMapInterface *iface)
{
	iface->add_action = window_map_add_action;
	iface->remove_action = window_map_remove_action;
	iface->lookup_action = window_map_lookup_action;
}

static void gtk_application_window_dispose(GObject *object)
{
	GtkApplicationWindow *window = GTK_APPLICATION_WINDOW(object);
	GtkApplicationWindowPrivate *priv = app_window_get_priv(window);
	if (priv->actions) {
		g_signal_handlers_disconnect_by_data(priv->actions, window);
		g_clear_object(&priv->actions);
	}
	G_OBJECT_CLASS(gtk_application_window_parent_class)->dispose(object);
}

static guint window_counter;

static void gtk_application_window_class_init(GtkApplicationWindowClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_application_window_dispose;
}

static void gtk_application_window_init(GtkApplicationWindow *window)
{
	GtkApplicationWindowPrivate *priv = app_window_get_priv(window);
	priv->show_menubar = FALSE;
	priv->id = ++window_counter;
	priv->actions = g_simple_action_group_new();
	g_signal_connect(priv->actions, "action-added",
			 G_CALLBACK(window_group_signal_forward), window);
	g_signal_connect(priv->actions, "action-removed",
			 G_CALLBACK(window_group_removed_forward), window);
	g_signal_connect(priv->actions, "action-enabled-changed",
			 G_CALLBACK(window_group_enabled_forward), window);
	g_signal_connect(priv->actions, "action-state-changed",
			 G_CALLBACK(window_group_state_forward), window);
	/* Window actions use the conventional "win." prefix. */
	gtk_widget_insert_action_group(GTK_WIDGET(window), "win",
				       G_ACTION_GROUP(priv->actions));
}

GtkWidget *gtk_application_window_new(GtkApplication *application)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(application), NULL);
	GtkWidget *widget = g_object_new(GTK_TYPE_APPLICATION_WINDOW, NULL);
	GtkApplicationWindowPrivate *priv = app_window_get_priv(GTK_APPLICATION_WINDOW(widget));
	if (priv->id == 0)
		priv->id = ++window_counter;
	/* GTK4 toplevels are returned non-floating with one caller reference. */
	g_object_ref_sink(widget);
	gtk_application_add_window(application, GTK_WINDOW(widget));
	return widget;
}

void gtk_application_window_set_show_menubar(GtkApplicationWindow *window, gboolean show_menubar)
{
	g_return_if_fail(GTK_IS_APPLICATION_WINDOW(window));
	app_window_get_priv(window)->show_menubar = show_menubar != FALSE;
}

gboolean gtk_application_window_get_show_menubar(GtkApplicationWindow *window)
{
	g_return_val_if_fail(GTK_IS_APPLICATION_WINDOW(window), FALSE);
	return app_window_get_priv(window)->show_menubar;
}

guint gtk_application_window_get_id(GtkApplicationWindow *window)
{
	g_return_val_if_fail(GTK_IS_APPLICATION_WINDOW(window), 0);
	return app_window_get_priv(window)->id;
}
