/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK AdwStyleManager: color scheme, high contrast and accent color.
 *
 * The manager drives the built-in CSS theme variant through
 * dtk_css_set_theme_variant(), which swaps the dark/light base providers
 * and regenerates the accent override provider.
 */
#include "adw-private.h"
#include "gtkcss-private.h"

struct _AdwStyleManager {
	GObject parent_instance;
};

typedef struct {
	GdkDisplay *display; /* borrowed */
	AdwColorScheme color_scheme;
	gboolean dark;
	gboolean high_contrast;
	AdwAccentColor accent_color;
	gboolean system_supports_color_schemes;
	gboolean system_supports_accent_colors;
} AdwStyleManagerPrivate;

enum {
	PROP_0,
	PROP_DISPLAY,
	PROP_COLOR_SCHEME,
	PROP_SYSTEM_SUPPORTS_COLOR_SCHEMES,
	PROP_DARK,
	PROP_HIGH_CONTRAST,
	PROP_SYSTEM_SUPPORTS_ACCENT_COLORS,
	PROP_ACCENT_COLOR,
	PROP_ACCENT_COLOR_RGBA,
	PROP_DOCUMENT_FONT_NAME,
	PROP_MONOSPACE_FONT_NAME,
	N_PROPS
};

static GParamSpec *style_props[N_PROPS];
static AdwStyleManager *default_manager;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwStyleManager, adw_style_manager, G_TYPE_OBJECT)

static AdwStyleManagerPrivate *style_priv(AdwStyleManager *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_STYLE_MANAGER);
}

static void style_manager_apply(AdwStyleManager *self)
{
	AdwStyleManagerPrivate *priv = style_priv(self);
	GdkRGBA rgba;
	adw_accent_color_to_rgba(priv->accent_color, &rgba);
	guint32 argb = ((guint32)lroundf(rgba.alpha * 255.0f) << 24) |
		       ((guint32)lroundf(rgba.red * 255.0f) << 16) |
		       ((guint32)lroundf(rgba.green * 255.0f) << 8) |
		       (guint32)lroundf(rgba.blue * 255.0f);
	dtk_css_set_theme_variant(priv->dark, priv->high_contrast, argb);
}

static void adw_style_manager_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	AdwStyleManager *self = ADW_STYLE_MANAGER(object);
	AdwStyleManagerPrivate *priv = style_priv(self);
	switch (prop_id) {
	case PROP_DISPLAY:
		g_value_set_object(value, priv->display);
		break;
	case PROP_COLOR_SCHEME:
		g_value_set_enum(value, (gint)priv->color_scheme);
		break;
	case PROP_SYSTEM_SUPPORTS_COLOR_SCHEMES:
		g_value_set_boolean(value, priv->system_supports_color_schemes);
		break;
	case PROP_DARK:
		g_value_set_boolean(value, priv->dark);
		break;
	case PROP_HIGH_CONTRAST:
		g_value_set_boolean(value, priv->high_contrast);
		break;
	case PROP_SYSTEM_SUPPORTS_ACCENT_COLORS:
		g_value_set_boolean(value, priv->system_supports_accent_colors);
		break;
	case PROP_ACCENT_COLOR:
		g_value_set_int(value, (int)priv->accent_color);
		break;
	case PROP_ACCENT_COLOR_RGBA: {
		GdkRGBA *rgba = adw_style_manager_get_accent_color_rgba(self);
		g_value_take_boxed(value, rgba);
		break;
	}
	case PROP_DOCUMENT_FONT_NAME:
		g_value_set_string(value, "Sans 10");
		break;
	case PROP_MONOSPACE_FONT_NAME:
		g_value_set_string(value, "Monospace 10");
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_style_manager_set_property(GObject *object, guint prop_id,
					   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwStyleManager *self = ADW_STYLE_MANAGER(object);
	switch (prop_id) {
	case PROP_COLOR_SCHEME:
		adw_style_manager_set_color_scheme(self, (AdwColorScheme)g_value_get_enum(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_style_manager_class_init(AdwStyleManagerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_style_manager_get_property;
	object_class->set_property = adw_style_manager_set_property;

	style_props[PROP_DISPLAY] =
		g_param_spec_object("display", "Display", "Display", GDK_TYPE_DISPLAY,
				    G_PARAM_READABLE);
	style_props[PROP_COLOR_SCHEME] =
		g_param_spec_enum("color-scheme", "Color scheme", "Color scheme preference",
				  ADW_TYPE_COLOR_SCHEME, ADW_COLOR_SCHEME_DEFAULT, G_PARAM_READWRITE);
	style_props[PROP_SYSTEM_SUPPORTS_COLOR_SCHEMES] =
		g_param_spec_boolean("system-supports-color-schemes",
				     "System supports color schemes",
				     "Whether the system supports color schemes", FALSE,
				     G_PARAM_READABLE);
	style_props[PROP_DARK] = g_param_spec_boolean("dark", "Dark", "Dark mode active",
						      TRUE, G_PARAM_READABLE);
	style_props[PROP_HIGH_CONTRAST] =
		g_param_spec_boolean("high-contrast", "High contrast",
				     "High contrast active", FALSE, G_PARAM_READABLE);
	style_props[PROP_SYSTEM_SUPPORTS_ACCENT_COLORS] =
		g_param_spec_boolean("system-supports-accent-colors",
				     "System supports accent colors",
				     "Whether the system supports accent colors", FALSE,
				     G_PARAM_READABLE);
	style_props[PROP_ACCENT_COLOR] =
		g_param_spec_int("accent-color", "Accent color", "Accent color",
				 ADW_ACCENT_COLOR_BLUE, ADW_ACCENT_COLOR_SLATE,
				 ADW_ACCENT_COLOR_BLUE, G_PARAM_READABLE);
	style_props[PROP_ACCENT_COLOR_RGBA] =
		g_param_spec_boxed("accent-color-rgba", "Accent color RGBA",
				   "Accent color as GdkRGBA", gdk_rgba_get_type(), G_PARAM_READABLE);
	style_props[PROP_DOCUMENT_FONT_NAME] =
		g_param_spec_string("document-font-name", "Document font name",
				    "Document font name", "Sans 10", G_PARAM_READABLE);
	style_props[PROP_MONOSPACE_FONT_NAME] =
		g_param_spec_string("monospace-font-name", "Monospace font name",
				    "Monospace font name", "Monospace 10", G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_PROPS, style_props);
}

static void adw_style_manager_init(AdwStyleManager *self)
{
	AdwStyleManagerPrivate *priv = style_priv(self);
	priv->display = gdk_display_get_default();
	priv->color_scheme = ADW_COLOR_SCHEME_DEFAULT;
	priv->dark = TRUE; /* DTK default theme is dark */
	priv->high_contrast = FALSE;
	priv->accent_color = ADW_ACCENT_COLOR_BLUE;
	priv->system_supports_color_schemes = FALSE;
	priv->system_supports_accent_colors = FALSE;
	style_manager_apply(self);
}

AdwStyleManager *adw_style_manager_get_default(void)
{
	if (!default_manager) {
		dtk_css_ensure_default_theme();
		dtk_css_enable_adwaita();
		default_manager = g_object_new(ADW_TYPE_STYLE_MANAGER, NULL);
	}
	return default_manager;
}

AdwStyleManager *adw_style_manager_get_for_display(GdkDisplay *display)
{
	if (!display)
		return adw_style_manager_get_default();
	return adw_style_manager_get_default();
}

GdkDisplay *adw_style_manager_get_display(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), NULL);
	AdwStyleManagerPrivate *priv = style_priv(self);
	if (!priv->display)
		priv->display = gdk_display_get_default();
	return priv->display;
}

AdwColorScheme adw_style_manager_get_color_scheme(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), ADW_COLOR_SCHEME_DEFAULT);
	return style_priv(self)->color_scheme;
}

void adw_style_manager_set_color_scheme(AdwStyleManager *self, AdwColorScheme color_scheme)
{
	g_return_if_fail(ADW_IS_STYLE_MANAGER(self));
	if ((int)color_scheme < ADW_COLOR_SCHEME_DEFAULT ||
	    (int)color_scheme > ADW_COLOR_SCHEME_FORCE_DARK)
		return;
	AdwStyleManagerPrivate *priv = style_priv(self);
	gboolean dark;
	switch (color_scheme) {
	case ADW_COLOR_SCHEME_FORCE_LIGHT:
	case ADW_COLOR_SCHEME_PREFER_LIGHT:
		dark = FALSE;
		break;
	case ADW_COLOR_SCHEME_FORCE_DARK:
	case ADW_COLOR_SCHEME_PREFER_DARK:
		dark = TRUE;
		break;
	case ADW_COLOR_SCHEME_DEFAULT:
	default:
		dark = TRUE; /* DTK has no system portal, default dark */
		break;
	}
	gboolean scheme_changed = priv->color_scheme != color_scheme;
	gboolean dark_changed = priv->dark != dark;
	priv->color_scheme = color_scheme;
	priv->dark = dark;
	if (scheme_changed)
		g_object_notify_by_pspec(G_OBJECT(self), style_props[PROP_COLOR_SCHEME]);
	if (dark_changed)
		g_object_notify_by_pspec(G_OBJECT(self), style_props[PROP_DARK]);
	if (scheme_changed || dark_changed)
		style_manager_apply(self);
}

gboolean adw_style_manager_get_system_supports_color_schemes(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), FALSE);
	return style_priv(self)->system_supports_color_schemes;
}

gboolean adw_style_manager_get_dark(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), TRUE);
	return style_priv(self)->dark;
}

gboolean adw_style_manager_get_high_contrast(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), FALSE);
	return style_priv(self)->high_contrast;
}

gboolean adw_style_manager_get_system_supports_accent_colors(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), FALSE);
	return style_priv(self)->system_supports_accent_colors;
}

AdwAccentColor adw_style_manager_get_accent_color(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), ADW_ACCENT_COLOR_BLUE);
	return style_priv(self)->accent_color;
}

GdkRGBA *adw_style_manager_get_accent_color_rgba(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), NULL);
	GdkRGBA *rgba = g_new0(GdkRGBA, 1);
	adw_accent_color_to_rgba(style_priv(self)->accent_color, rgba);
	return rgba;
}

const char *adw_style_manager_get_document_font_name(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), NULL);
	return "Sans 10";
}

const char *adw_style_manager_get_monospace_font_name(AdwStyleManager *self)
{
	g_return_val_if_fail(ADW_IS_STYLE_MANAGER(self), NULL);
	return "Monospace 10";
}

void adw_style_manager_set_accent_color(AdwStyleManager *self, AdwAccentColor accent_color)
{
	g_return_if_fail(ADW_IS_STYLE_MANAGER(self));
	if ((int)accent_color < ADW_ACCENT_COLOR_BLUE ||
	    (int)accent_color > ADW_ACCENT_COLOR_SLATE)
		return;
	AdwStyleManagerPrivate *priv = style_priv(self);
	if (priv->accent_color == accent_color)
		return;
	priv->accent_color = accent_color;
	g_object_notify_by_pspec(G_OBJECT(self), style_props[PROP_ACCENT_COLOR]);
	g_object_notify_by_pspec(G_OBJECT(self), style_props[PROP_ACCENT_COLOR_RGBA]);
	style_manager_apply(self);
}

void adw_style_manager_set_high_contrast(AdwStyleManager *self, gboolean high_contrast)
{
	g_return_if_fail(ADW_IS_STYLE_MANAGER(self));
	AdwStyleManagerPrivate *priv = style_priv(self);
	high_contrast = high_contrast != FALSE;
	if (priv->high_contrast == high_contrast)
		return;
	priv->high_contrast = high_contrast;
	g_object_notify_by_pspec(G_OBJECT(self), style_props[PROP_HIGH_CONTRAST]);
	style_manager_apply(self);
}
