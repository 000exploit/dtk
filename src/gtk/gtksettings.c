/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSettings — default settings object with core GTK properties. */
#include "gtk-private.h"
#include <gtk/gtksettings.h>

struct _GtkSettings {
	GObject parent_instance;
	char *decoration_layout;
	char *theme_name;
	char *font_name;
	char *icon_theme_name;
	gboolean enable_animations;
	int xft_dpi;
	int dnd_drag_threshold;
	GtkInterfaceColorScheme color_scheme;
	GtkInterfaceContrast contrast;
	GtkReducedMotion reduced_motion;
	gboolean application_prefer_dark_theme;
};

G_DEFINE_FINAL_TYPE(GtkSettings, gtk_settings, G_TYPE_OBJECT)
static GtkSettings *default_settings;

enum {
	SET_PROP_0,
	SET_PROP_DECORATION_LAYOUT,
	SET_PROP_THEME_NAME,
	SET_PROP_FONT_NAME,
	SET_PROP_ICON_THEME_NAME,
	SET_PROP_ENABLE_ANIMATIONS,
	SET_PROP_XFT_DPI,
	SET_PROP_DND_DRAG_THRESHOLD,
	SET_PROP_COLOR_SCHEME,
	SET_PROP_CONTRAST,
	SET_PROP_REDUCED_MOTION,
	SET_PROP_PREFER_DARK,
	SET_N_PROPS
};
static GParamSpec *set_props[SET_N_PROPS];

static void settings_set_string(char **field, const GValue *v, GObject *obj, GParamSpec *pspec)
{
	const char *s = g_value_get_string(v);
	if (g_strcmp0(*field, s) == 0)
		return;
	g_free(*field);
	*field = g_strdup(s);
	g_object_notify_by_pspec(obj, pspec);
}

static void gtk_settings_set_prop(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	GtkSettings *self = GTK_SETTINGS(obj);
	(void)pspec;
	switch (id) {
	case SET_PROP_DECORATION_LAYOUT:
		settings_set_string(&self->decoration_layout, v, obj, pspec);
		break;
	case SET_PROP_THEME_NAME:
		settings_set_string(&self->theme_name, v, obj, pspec);
		break;
	case SET_PROP_FONT_NAME:
		settings_set_string(&self->font_name, v, obj, pspec);
		break;
	case SET_PROP_ICON_THEME_NAME:
		settings_set_string(&self->icon_theme_name, v, obj, pspec);
		break;
	case SET_PROP_ENABLE_ANIMATIONS:
		if (self->enable_animations != (g_value_get_boolean(v) != FALSE)) {
			self->enable_animations = g_value_get_boolean(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	case SET_PROP_XFT_DPI:
		if (self->xft_dpi != g_value_get_int(v)) {
			self->xft_dpi = g_value_get_int(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	case SET_PROP_DND_DRAG_THRESHOLD:
		if (self->dnd_drag_threshold != g_value_get_int(v)) {
			self->dnd_drag_threshold = g_value_get_int(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	case SET_PROP_COLOR_SCHEME:
		if (self->color_scheme != (GtkInterfaceColorScheme)g_value_get_enum(v)) {
			self->color_scheme = g_value_get_enum(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	case SET_PROP_CONTRAST:
		if (self->contrast != (GtkInterfaceContrast)g_value_get_enum(v)) {
			self->contrast = g_value_get_enum(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	case SET_PROP_REDUCED_MOTION:
		if (self->reduced_motion != (GtkReducedMotion)g_value_get_enum(v)) {
			self->reduced_motion = g_value_get_enum(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	case SET_PROP_PREFER_DARK:
		if (self->application_prefer_dark_theme != (g_value_get_boolean(v) != FALSE)) {
			self->application_prefer_dark_theme = g_value_get_boolean(v);
			g_object_notify_by_pspec(obj, pspec);
		}
		break;
	default:
		break;
	}
}

static void gtk_settings_get_prop(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	GtkSettings *self = GTK_SETTINGS(obj);
	(void)pspec;
	switch (id) {
	case SET_PROP_DECORATION_LAYOUT: g_value_set_string(v, self->decoration_layout); break;
	case SET_PROP_THEME_NAME: g_value_set_string(v, self->theme_name); break;
	case SET_PROP_FONT_NAME: g_value_set_string(v, self->font_name); break;
	case SET_PROP_ICON_THEME_NAME: g_value_set_string(v, self->icon_theme_name); break;
	case SET_PROP_ENABLE_ANIMATIONS: g_value_set_boolean(v, self->enable_animations); break;
	case SET_PROP_XFT_DPI: g_value_set_int(v, self->xft_dpi); break;
	case SET_PROP_DND_DRAG_THRESHOLD: g_value_set_int(v, self->dnd_drag_threshold); break;
	case SET_PROP_COLOR_SCHEME: g_value_set_enum(v, (int)self->color_scheme); break;
	case SET_PROP_CONTRAST: g_value_set_enum(v, (int)self->contrast); break;
	case SET_PROP_REDUCED_MOTION: g_value_set_enum(v, (int)self->reduced_motion); break;
	case SET_PROP_PREFER_DARK: g_value_set_boolean(v, self->application_prefer_dark_theme); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, id, pspec); break;
	}
}

static void gtk_settings_finalize(GObject *obj)
{
	GtkSettings *self = GTK_SETTINGS(obj);
	g_free(self->decoration_layout);
	g_free(self->theme_name);
	g_free(self->font_name);
	g_free(self->icon_theme_name);
	G_OBJECT_CLASS(gtk_settings_parent_class)->finalize(obj);
}

static void gtk_settings_class_init(GtkSettingsClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = gtk_settings_set_prop;
	oc->get_property = gtk_settings_get_prop;
	oc->finalize = gtk_settings_finalize;
	set_props[SET_PROP_DECORATION_LAYOUT] = g_param_spec_string("gtk-decoration-layout",
		NULL, NULL, "menu:minimize,maximize,close", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_THEME_NAME] = g_param_spec_string("gtk-theme-name",
		NULL, NULL, "Adwaita", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_FONT_NAME] = g_param_spec_string("gtk-font-name",
		NULL, NULL, "Sans 10", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_ICON_THEME_NAME] = g_param_spec_string("gtk-icon-theme-name",
		NULL, NULL, "Adwaita", G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_ENABLE_ANIMATIONS] = g_param_spec_boolean("gtk-enable-animations",
		NULL, NULL, TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_XFT_DPI] = g_param_spec_int("gtk-xft-dpi",
		NULL, NULL, -1, G_MAXINT, 96 * 1024, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_DND_DRAG_THRESHOLD] = g_param_spec_int("gtk-dnd-drag-threshold",
		NULL, NULL, 1, 1000, 8, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_COLOR_SCHEME] = g_param_spec_enum("gtk-interface-color-scheme",
		NULL, NULL, GTK_TYPE_INTERFACE_COLOR_SCHEME,
		GTK_INTERFACE_COLOR_SCHEME_DEFAULT, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_CONTRAST] = g_param_spec_enum("gtk-interface-contrast",
		NULL, NULL, GTK_TYPE_INTERFACE_CONTRAST,
		GTK_INTERFACE_CONTRAST_NO_PREFERENCE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_REDUCED_MOTION] = g_param_spec_enum("gtk-interface-reduced-motion",
		NULL, NULL, GTK_TYPE_REDUCED_MOTION,
		GTK_REDUCED_MOTION_NO_PREFERENCE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	set_props[SET_PROP_PREFER_DARK] = g_param_spec_boolean("gtk-application-prefer-dark-theme",
		NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, SET_N_PROPS, set_props);
}

static void gtk_settings_init(GtkSettings *self)
{
	self->decoration_layout = g_strdup("menu:minimize,maximize,close");
	self->theme_name = g_strdup("Adwaita");
	self->font_name = g_strdup("Sans 10");
	self->icon_theme_name = g_strdup("Adwaita");
	self->enable_animations = TRUE;
	self->xft_dpi = 96 * 1024;
	self->dnd_drag_threshold = 8;
	self->color_scheme = GTK_INTERFACE_COLOR_SCHEME_DEFAULT;
	self->contrast = GTK_INTERFACE_CONTRAST_NO_PREFERENCE;
	self->reduced_motion = GTK_REDUCED_MOTION_NO_PREFERENCE;
	self->application_prefer_dark_theme = FALSE;
}

GtkSettings *gtk_settings_get_default(void)
{
	if (!default_settings)
		default_settings = g_object_new(GTK_TYPE_SETTINGS, NULL);
	return default_settings;
}

GtkSettings *gtk_settings_get_for_display(GdkDisplay *display)
{
	(void)display;
	return gtk_settings_get_default();
}

void gtk_settings_reset_property(GtkSettings *settings, const char *name)
{
	g_return_if_fail(GTK_IS_SETTINGS(settings));
	if (!name)
		return;
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(settings), name);
	if (pspec)
		g_object_set_property(G_OBJECT(settings), name, g_param_spec_get_default_value(pspec));
}

void gtk_settings_set_string_property(GtkSettings *settings, const char *name,
				     const char *v_string, const char *origin)
{
	(void)origin;
	g_return_if_fail(GTK_IS_SETTINGS(settings));
	if (!name)
		return;
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(settings), name);
	if (pspec && pspec->value_type == G_TYPE_STRING)
		g_object_set(settings, name, v_string, NULL);
}
