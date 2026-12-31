/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwApplication, AdwApplicationWindow and AdwWindow.
 */
#include "adw-private.h"

typedef struct {
	GtkWidget *bin; /* internal AdwBreakpointBin, owned by GtkWindow */
	gboolean adaptive_preview;
} AdwWindowPrivate;

/* ================================================================== */
/* AdwApplication                                                     */
/* ================================================================== */

typedef struct {
	GtkStyleProvider *base_style_provider;
	GtkStyleProvider *dark_style_provider;
	GtkStyleProvider *hc_style_provider;
	GtkStyleProvider *hc_dark_style_provider;
	char *shortcuts_dialog_path;
} AdwApplicationPrivate;

static AdwApplicationPrivate *adw_application_get_priv(AdwApplication *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_APPLICATION);
}

G_DEFINE_TYPE_WITH_PRIVATE(AdwApplication, adw_application, GTK_TYPE_APPLICATION)

enum {
	APP_PROP_0,
	APP_PROP_STYLE_MANAGER,
	N_APP_PROPS
};
static GParamSpec *app_props[N_APP_PROPS];

static void adw_application_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	switch (prop_id) {
	case APP_PROP_STYLE_MANAGER:
		g_value_set_object(value, adw_style_manager_get_default());
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_application_set_provider_enabled(GtkStyleProvider *provider, gboolean enabled)
{
	if (!provider)
		return;
	GdkDisplay *display = gdk_display_get_default();
	if (!display)
		return;
	if (enabled)
		gtk_style_context_add_provider_for_display(display, provider,
							   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	else
		gtk_style_context_remove_provider_for_display(display, provider);
}

static void adw_application_update_stylesheet(AdwApplication *self)
{
	AdwApplicationPrivate *priv = adw_application_get_priv(self);
	AdwStyleManager *manager = adw_style_manager_get_default();
	gboolean is_dark = adw_style_manager_get_dark(manager);
	gboolean is_hc = adw_style_manager_get_high_contrast(manager);
	adw_application_set_provider_enabled(priv->base_style_provider, TRUE);
	adw_application_set_provider_enabled(priv->dark_style_provider, is_dark);
	adw_application_set_provider_enabled(priv->hc_style_provider, is_hc);
	adw_application_set_provider_enabled(priv->hc_dark_style_provider, is_hc && is_dark);
}

static GtkStyleProvider *adw_application_provider_from_resource(const char *base_path,
								const char *name)
{
	if (!base_path || !*base_path)
		return NULL;
	gsize len = strlen(base_path);
	while (len > 1 && base_path[len - 1] == '/')
		len--;
	char *path = (base_path[0] == '/')
		? g_strdup_printf("%.*s/%s", (int)len, base_path, name)
		: g_strdup_printf("/%.*s/%s", (int)len, base_path, name);
	GBytes *bytes = g_resources_lookup_data(path, 0, NULL);
	if (!bytes) {
		g_free(path);
		return NULL;
	}
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_bytes(provider, bytes);
	g_bytes_unref(bytes);
	g_free(path);
	return GTK_STYLE_PROVIDER(provider);
}

static void adw_application_on_style_changed(GObject *object, GParamSpec *pspec,
					     gpointer user_data)
{
	(void)object;
	(void)pspec;
	adw_application_update_stylesheet(ADW_APPLICATION(user_data));
}

static void adw_application_disable_shortcuts(AdwApplication *self)
{
	GAction *action = g_action_map_lookup_action(G_ACTION_MAP(self), "shortcuts");
	if (action && G_IS_SIMPLE_ACTION(action))
		g_simple_action_set_enabled(G_SIMPLE_ACTION(action), FALSE);
}

static void adw_application_shortcuts_activated(GSimpleAction *action, GVariant *parameter,
						gpointer data)
{
	(void)action;
	(void)parameter;
	AdwApplication *self = data;
	AdwApplicationPrivate *priv = adw_application_get_priv(self);
	if (!priv->shortcuts_dialog_path)
		return;
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	if (!gtk_builder_add_from_resource(builder, priv->shortcuts_dialog_path, &error)) {
		g_critical("Failed to create shortcuts window: %s",
			   error ? error->message : "unknown error");
		g_clear_error(&error);
		adw_application_disable_shortcuts(self);
		g_object_unref(builder);
		return;
	}
	GObject *dialog = gtk_builder_get_object(builder, "shortcuts_dialog");
	if (!dialog || !ADW_IS_DIALOG(dialog)) {
		adw_application_disable_shortcuts(self);
		g_object_unref(builder);
		return;
	}
	GtkWindow *window = gtk_application_get_active_window(GTK_APPLICATION(self));
	adw_dialog_present(ADW_DIALOG(dialog), window ? GTK_WIDGET(window) : NULL);
	g_object_unref(builder);
}

static void adw_application_init_shortcuts_dialog(AdwApplication *self)
{
	AdwApplicationPrivate *priv = adw_application_get_priv(self);
	if (g_action_map_lookup_action(G_ACTION_MAP(self), "shortcuts") != NULL)
		return;
	const char *base_path = g_application_get_resource_base_path(G_APPLICATION(self));
	if (!base_path || !*base_path)
		return;
	gsize len = strlen(base_path);
	while (len > 1 && base_path[len - 1] == '/')
		len--;
	char *path = base_path[0] == '/' ?
		g_strdup_printf("%.*s/shortcuts-dialog.ui", (int)len, base_path) :
		g_strdup_printf("/%.*s/shortcuts-dialog.ui", (int)len, base_path);
	GBytes *probe = g_resources_lookup_data(path, 0, NULL);
	if (!probe) {
		g_free(path);
		return;
	}
	g_bytes_unref(probe);
	priv->shortcuts_dialog_path = path;
	GSimpleAction *action = g_simple_action_new("shortcuts", NULL);
	g_signal_connect(action, "activate",
			 G_CALLBACK(adw_application_shortcuts_activated), self);
	g_action_map_add_action(G_ACTION_MAP(self), G_ACTION(action));
	const char *accels[] = { "<Control>question", NULL };
	gtk_application_set_accels_for_action(GTK_APPLICATION(self), "app.shortcuts", accels);
	g_object_unref(action);
}

static void adw_application_startup(GApplication *application)
{
	G_APPLICATION_CLASS(adw_application_parent_class)->startup(application);
	AdwApplication *self = ADW_APPLICATION(application);
	AdwApplicationPrivate *priv = adw_application_get_priv(self);
	const char *base_path = g_application_get_resource_base_path(application);
	if (!base_path || !*base_path)
		return;
	adw_application_init_shortcuts_dialog(self);
	priv->base_style_provider =
		adw_application_provider_from_resource(base_path, "style.css");
	priv->dark_style_provider =
		adw_application_provider_from_resource(base_path, "style-dark.css");
	priv->hc_style_provider =
		adw_application_provider_from_resource(base_path, "style-hc.css");
	priv->hc_dark_style_provider =
		adw_application_provider_from_resource(base_path, "style-hc-dark.css");
	if (priv->base_style_provider)
		gtk_style_context_add_provider_for_display(gdk_display_get_default(),
							   priv->base_style_provider,
							   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	AdwStyleManager *manager = adw_style_manager_get_default();
	g_signal_connect(manager, "notify::dark", G_CALLBACK(adw_application_on_style_changed),
			 self);
	g_signal_connect(manager, "notify::high-contrast",
			 G_CALLBACK(adw_application_on_style_changed), self);
	adw_application_update_stylesheet(self);
}

static void adw_application_dispose(GObject *object)
{
	AdwApplication *self = ADW_APPLICATION(object);
	AdwApplicationPrivate *priv = adw_application_get_priv(self);
	AdwStyleManager *manager = adw_style_manager_get_default();
	g_signal_handlers_disconnect_by_data(manager, self);
	GtkStyleProvider *providers[] = {
		priv->base_style_provider, priv->dark_style_provider,
		priv->hc_style_provider, priv->hc_dark_style_provider,
	};
	for (gsize i = 0; i < G_N_ELEMENTS(providers); i++) {
		if (!providers[i])
			continue;
		GdkDisplay *display = gdk_display_get_default();
		if (display)
			gtk_style_context_remove_provider_for_display(display, providers[i]);
	}
	g_clear_object(&priv->base_style_provider);
	g_clear_object(&priv->dark_style_provider);
	g_clear_object(&priv->hc_style_provider);
	g_clear_object(&priv->hc_dark_style_provider);
	g_free(priv->shortcuts_dialog_path);
	priv->shortcuts_dialog_path = NULL;
	G_OBJECT_CLASS(adw_application_parent_class)->dispose(object);
}

static void adw_application_class_init(AdwApplicationClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GApplicationClass *application_class = G_APPLICATION_CLASS(klass);
	object_class->get_property = adw_application_get_property;
	object_class->dispose = adw_application_dispose;
	application_class->startup = adw_application_startup;
	app_props[APP_PROP_STYLE_MANAGER] =
		g_param_spec_object("style-manager", "Style manager", "Style manager",
				    ADW_TYPE_STYLE_MANAGER, G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_APP_PROPS, app_props);
}

static void adw_application_init(AdwApplication *self)
{
	AdwApplicationPrivate *priv = adw_application_get_priv(self);
	priv->base_style_provider = NULL;
	priv->dark_style_provider = NULL;
	priv->hc_style_provider = NULL;
	priv->hc_dark_style_provider = NULL;
}

AdwApplication *adw_application_new(const char *application_id, GApplicationFlags flags)
{
	g_return_val_if_fail(application_id == NULL || g_application_id_is_valid(application_id),
			     NULL);
	adw_init();
	AdwApplication *application = g_object_new(ADW_TYPE_APPLICATION, "application-id",
						   application_id, "flags", (guint)flags, NULL);
	if (!g_application_get_default())
		g_application_set_default(G_APPLICATION(application));
	return application;
}

AdwStyleManager *adw_application_get_style_manager(AdwApplication *self)
{
	g_return_val_if_fail(ADW_IS_APPLICATION(self), NULL);
	return adw_style_manager_get_default();
}

/* ================================================================== */
/* AdwWindow                                                          */
/* ================================================================== */

G_DEFINE_TYPE_WITH_PRIVATE(AdwWindow, adw_window, GTK_TYPE_WINDOW)

enum {
	WIN_PROP_0 = 4600,
	WIN_PROP_CONTENT,
	WIN_PROP_CURRENT_BREAKPOINT,
	WIN_PROP_DIALOGS,
	WIN_PROP_VISIBLE_DIALOG,
	WIN_PROP_ADAPTIVE_PREVIEW,
	N_WIN_PROPS
};
static GParamSpec *win_props[N_WIN_PROPS];

static AdwWindowPrivate *win_priv(AdwWindow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_WINDOW);
}

static GtkWidget *win_internal_bin(AdwWindow *self)
{
	AdwWindowPrivate *priv = win_priv(self);
	if (!priv->bin)
		return NULL;
	if (gtk_window_get_child(GTK_WINDOW(self)) != priv->bin)
		return NULL;
	return priv->bin;
}

static void adw_window_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwWindow *self = ADW_WINDOW(object);
	AdwWindowPrivate *priv = win_priv(self);
	switch (prop_id) {
	case WIN_PROP_CONTENT: {
		GtkWidget *bin = win_internal_bin(self);
		g_value_set_object(value, bin ?
						  adw_breakpoint_bin_get_child(
							  ADW_BREAKPOINT_BIN(bin)) :
						  NULL);
		break;
	}
	case WIN_PROP_CURRENT_BREAKPOINT: {
		GtkWidget *bin = win_internal_bin(self);
		g_value_set_object(value, bin ?
						  adw_breakpoint_bin_get_current_breakpoint(
							  ADW_BREAKPOINT_BIN(bin)) :
						  NULL);
		break;
	}
	case WIN_PROP_DIALOGS:
		g_value_set_object(value, adw_window_get_dialogs(self));
		break;
	case WIN_PROP_VISIBLE_DIALOG:
		g_value_set_object(value, adw_window_get_visible_dialog(self));
		break;
	case WIN_PROP_ADAPTIVE_PREVIEW:
		g_value_set_boolean(value, priv->adaptive_preview);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_window_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwWindow *self = ADW_WINDOW(object);
	switch (prop_id) {
	case WIN_PROP_CONTENT:
		adw_window_set_content(self, g_value_get_object(value));
		break;
	case WIN_PROP_ADAPTIVE_PREVIEW:
		adw_window_set_adaptive_preview(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_window_dispose(GObject *object)
{
	AdwWindow *self = ADW_WINDOW(object);
	win_priv(self)->bin = NULL;
	G_OBJECT_CLASS(adw_window_parent_class)->dispose(object);
}

static void adw_window_class_init(AdwWindowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_window_get_property;
	object_class->set_property = adw_window_set_property;
	object_class->dispose = adw_window_dispose;

	win_props[WIN_PROP_CONTENT] =
		g_param_spec_object("content", "Content", "Content widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	win_props[WIN_PROP_CURRENT_BREAKPOINT] =
		g_param_spec_object("current-breakpoint", "Current breakpoint",
				    "Current breakpoint", ADW_TYPE_BREAKPOINT,
				    G_PARAM_READABLE);
	win_props[WIN_PROP_DIALOGS] =
		g_param_spec_object("dialogs", "Dialogs", "Open dialogs",
				    G_TYPE_LIST_MODEL, G_PARAM_READABLE);
	win_props[WIN_PROP_VISIBLE_DIALOG] =
		g_param_spec_object("visible-dialog", "Visible dialog",
				    "Visible dialog", ADW_TYPE_DIALOG,
				    G_PARAM_READABLE);
	win_props[WIN_PROP_ADAPTIVE_PREVIEW] =
		g_param_spec_boolean("adaptive-preview", "Adaptive preview",
				     "Adaptive preview", FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_WIN_PROPS, win_props);
}

static void adw_window_init(AdwWindow *self)
{
	AdwWindowPrivate *priv = win_priv(self);
	priv->adaptive_preview = FALSE;
	priv->bin = g_object_new(ADW_TYPE_BREAKPOINT_BIN, NULL);
	gtk_window_set_child(GTK_WINDOW(self), priv->bin);
}

GtkWidget *adw_window_new(void)
{
	AdwWindow *self = g_object_new(ADW_TYPE_WINDOW, NULL);
	g_object_ref_sink(self);
	return GTK_WIDGET(self);
}

GtkWidget *adw_window_get_content(AdwWindow *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW(self), NULL);
	GtkWidget *bin = win_internal_bin(self);
	return bin ? adw_breakpoint_bin_get_child(ADW_BREAKPOINT_BIN(bin)) : NULL;
}

void adw_window_set_content(AdwWindow *self, GtkWidget *content)
{
	g_return_if_fail(ADW_IS_WINDOW(self));
	g_return_if_fail(!content || GTK_IS_WIDGET(content));
	GtkWidget *bin = win_internal_bin(self);
	if (!bin)
		return;
	if (adw_breakpoint_bin_get_child(ADW_BREAKPOINT_BIN(bin)) == content)
		return;
	adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin), content);
	g_object_notify_by_pspec(G_OBJECT(self), win_props[WIN_PROP_CONTENT]);
}

void adw_window_add_breakpoint(AdwWindow *self, AdwBreakpoint *breakpoint)
{
	g_return_if_fail(ADW_IS_WINDOW(self));
	g_return_if_fail(ADW_IS_BREAKPOINT(breakpoint));
	GtkWidget *bin = win_internal_bin(self);
	if (bin)
		adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin), breakpoint);
	else
		g_object_unref(breakpoint);
}

AdwBreakpoint *adw_window_get_current_breakpoint(AdwWindow *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW(self), NULL);
	GtkWidget *bin = win_internal_bin(self);
	return bin ? adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) :
		     NULL;
}

GListModel *adw_window_get_dialogs(AdwWindow *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW(self), NULL);
	return dtk_adw_window_get_dialogs(GTK_WINDOW(self));
}

AdwDialog *adw_window_get_visible_dialog(AdwWindow *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW(self), NULL);
	return dtk_adw_window_get_visible_dialog(GTK_WINDOW(self));
}

gboolean adw_window_get_adaptive_preview(AdwWindow *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW(self), FALSE);
	return win_priv(self)->adaptive_preview;
}

void adw_window_set_adaptive_preview(AdwWindow *self, gboolean adaptive_preview)
{
	g_return_if_fail(ADW_IS_WINDOW(self));
	AdwWindowPrivate *priv = win_priv(self);
	adaptive_preview = adaptive_preview != FALSE;
	if (priv->adaptive_preview == adaptive_preview)
		return;
	priv->adaptive_preview = adaptive_preview;
	g_object_notify_by_pspec(G_OBJECT(self), win_props[WIN_PROP_ADAPTIVE_PREVIEW]);
}

/* ================================================================== */
/* AdwApplicationWindow                                               */
/* ================================================================== */

typedef struct {
	GtkWidget *bin; /* internal AdwBreakpointBin */
	gboolean adaptive_preview;
} AdwApplicationWindowPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwApplicationWindow, adw_application_window,
			   GTK_TYPE_APPLICATION_WINDOW)

enum {
	AWIN_PROP_0 = 4700,
	AWIN_PROP_CONTENT,
	AWIN_PROP_CURRENT_BREAKPOINT,
	AWIN_PROP_DIALOGS,
	AWIN_PROP_VISIBLE_DIALOG,
	AWIN_PROP_ADAPTIVE_PREVIEW,
	N_AWIN_PROPS
};
static GParamSpec *awin_props[N_AWIN_PROPS];

static AdwApplicationWindowPrivate *awin_priv(AdwApplicationWindow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_APPLICATION_WINDOW);
}

static GtkWidget *awin_internal_bin(AdwApplicationWindow *self)
{
	AdwApplicationWindowPrivate *priv = awin_priv(self);
	if (!priv->bin)
		return NULL;
	if (gtk_window_get_child(GTK_WINDOW(self)) != priv->bin)
		return NULL;
	return priv->bin;
}

static void adw_application_window_get_property(GObject *object, guint prop_id,
						GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwApplicationWindow *self = ADW_APPLICATION_WINDOW(object);
	AdwApplicationWindowPrivate *priv = awin_priv(self);
	switch (prop_id) {
	case AWIN_PROP_CONTENT: {
		GtkWidget *bin = awin_internal_bin(self);
		g_value_set_object(value, bin ?
						  adw_breakpoint_bin_get_child(
							  ADW_BREAKPOINT_BIN(bin)) :
						  NULL);
		break;
	}
	case AWIN_PROP_CURRENT_BREAKPOINT: {
		GtkWidget *bin = awin_internal_bin(self);
		g_value_set_object(value, bin ?
						  adw_breakpoint_bin_get_current_breakpoint(
							  ADW_BREAKPOINT_BIN(bin)) :
						  NULL);
		break;
	}
	case AWIN_PROP_DIALOGS:
		g_value_set_object(value, adw_application_window_get_dialogs(self));
		break;
	case AWIN_PROP_VISIBLE_DIALOG:
		g_value_set_object(value,
				   adw_application_window_get_visible_dialog(self));
		break;
	case AWIN_PROP_ADAPTIVE_PREVIEW:
		g_value_set_boolean(value, priv->adaptive_preview);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_application_window_set_property(GObject *object, guint prop_id,
						const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwApplicationWindow *self = ADW_APPLICATION_WINDOW(object);
	switch (prop_id) {
	case AWIN_PROP_CONTENT:
		adw_application_window_set_content(self, g_value_get_object(value));
		break;
	case AWIN_PROP_ADAPTIVE_PREVIEW:
		adw_application_window_set_adaptive_preview(self,
							    g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_application_window_dispose(GObject *object)
{
	AdwApplicationWindow *self = ADW_APPLICATION_WINDOW(object);
	awin_priv(self)->bin = NULL;
	G_OBJECT_CLASS(adw_application_window_parent_class)->dispose(object);
}

static void adw_application_window_class_init(AdwApplicationWindowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_application_window_get_property;
	object_class->set_property = adw_application_window_set_property;
	object_class->dispose = adw_application_window_dispose;

	awin_props[AWIN_PROP_CONTENT] =
		g_param_spec_object("content", "Content", "Content widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	awin_props[AWIN_PROP_CURRENT_BREAKPOINT] =
		g_param_spec_object("current-breakpoint", "Current breakpoint",
				    "Current breakpoint", ADW_TYPE_BREAKPOINT,
				    G_PARAM_READABLE);
	awin_props[AWIN_PROP_DIALOGS] =
		g_param_spec_object("dialogs", "Dialogs", "Open dialogs",
				    G_TYPE_LIST_MODEL, G_PARAM_READABLE);
	awin_props[AWIN_PROP_VISIBLE_DIALOG] =
		g_param_spec_object("visible-dialog", "Visible dialog",
				    "Visible dialog", ADW_TYPE_DIALOG,
				    G_PARAM_READABLE);
	awin_props[AWIN_PROP_ADAPTIVE_PREVIEW] =
		g_param_spec_boolean("adaptive-preview", "Adaptive preview",
				     "Adaptive preview", FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_AWIN_PROPS, awin_props);
}

static void adw_application_window_init(AdwApplicationWindow *self)
{
	AdwApplicationWindowPrivate *priv = awin_priv(self);
	priv->adaptive_preview = FALSE;
	priv->bin = g_object_new(ADW_TYPE_BREAKPOINT_BIN, NULL);
	gtk_window_set_child(GTK_WINDOW(self), priv->bin);
}

GtkWidget *adw_application_window_new(GtkApplication *app)
{
	g_return_val_if_fail(GTK_IS_APPLICATION(app), NULL);
	adw_init();
	AdwApplicationWindow *self = g_object_new(ADW_TYPE_APPLICATION_WINDOW, NULL);
	g_object_ref_sink(self);
	gtk_application_add_window(app, GTK_WINDOW(self));
	return GTK_WIDGET(self);
}

void adw_application_window_set_content(AdwApplicationWindow *self, GtkWidget *content)
{
	g_return_if_fail(ADW_IS_APPLICATION_WINDOW(self));
	g_return_if_fail(!content || GTK_IS_WIDGET(content));
	GtkWidget *bin = awin_internal_bin(self);
	if (!bin)
		return;
	if (adw_breakpoint_bin_get_child(ADW_BREAKPOINT_BIN(bin)) == content)
		return;
	adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin), content);
	g_object_notify_by_pspec(G_OBJECT(self), awin_props[AWIN_PROP_CONTENT]);
}

GtkWidget *adw_application_window_get_content(AdwApplicationWindow *self)
{
	g_return_val_if_fail(ADW_IS_APPLICATION_WINDOW(self), NULL);
	GtkWidget *bin = awin_internal_bin(self);
	return bin ? adw_breakpoint_bin_get_child(ADW_BREAKPOINT_BIN(bin)) : NULL;
}

void adw_application_window_add_breakpoint(AdwApplicationWindow *self,
					   AdwBreakpoint *breakpoint)
{
	g_return_if_fail(ADW_IS_APPLICATION_WINDOW(self));
	g_return_if_fail(ADW_IS_BREAKPOINT(breakpoint));
	GtkWidget *bin = awin_internal_bin(self);
	if (bin)
		adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin), breakpoint);
	else
		g_object_unref(breakpoint);
}

AdwBreakpoint *
adw_application_window_get_current_breakpoint(AdwApplicationWindow *self)
{
	g_return_val_if_fail(ADW_IS_APPLICATION_WINDOW(self), NULL);
	GtkWidget *bin = awin_internal_bin(self);
	return bin ? adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) :
		     NULL;
}

GListModel *adw_application_window_get_dialogs(AdwApplicationWindow *self)
{
	g_return_val_if_fail(ADW_IS_APPLICATION_WINDOW(self), NULL);
	return dtk_adw_window_get_dialogs(GTK_WINDOW(self));
}

AdwDialog *adw_application_window_get_visible_dialog(AdwApplicationWindow *self)
{
	g_return_val_if_fail(ADW_IS_APPLICATION_WINDOW(self), NULL);
	return dtk_adw_window_get_visible_dialog(GTK_WINDOW(self));
}

gboolean adw_application_window_get_adaptive_preview(AdwApplicationWindow *self)
{
	g_return_val_if_fail(ADW_IS_APPLICATION_WINDOW(self), FALSE);
	return awin_priv(self)->adaptive_preview;
}

void adw_application_window_set_adaptive_preview(AdwApplicationWindow *self,
						 gboolean adaptive_preview)
{
	g_return_if_fail(ADW_IS_APPLICATION_WINDOW(self));
	AdwApplicationWindowPrivate *priv = awin_priv(self);
	adaptive_preview = adaptive_preview != FALSE;
	if (priv->adaptive_preview == adaptive_preview)
		return;
	priv->adaptive_preview = adaptive_preview;
	g_object_notify_by_pspec(G_OBJECT(self), awin_props[AWIN_PROP_ADAPTIVE_PREVIEW]);
}
