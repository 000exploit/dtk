/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkCssProvider (GObject implementing GtkStyleProvider) and the
 * GtkStyleProvider interface plus display-level provider registration.
 *
 * Loading a provider replaces its previous stylesheet (as upstream GTK
 * does): a failed load leaves the provider empty and reports the error,
 * either through the DTK *_full() GError entry points or as a warning from
 * the void upstream-compatible wrappers.
 */
#include "gtkcss-private.h"

#include <string.h>

/* ------------------------------------------------------------------ */
/* GtkStyleProvider interface                                          */
/* ------------------------------------------------------------------ */

typedef struct _GtkStyleProviderInterface {
	GTypeInterface g_iface;
} GtkStyleProviderInterface;

G_DEFINE_INTERFACE(GtkStyleProvider, gtk_style_provider, G_TYPE_OBJECT)

static void gtk_style_provider_default_init(GtkStyleProviderInterface *iface)
{
	(void)iface;
}

void gtk_style_context_add_provider_for_display(GdkDisplay *display, GtkStyleProvider *provider,
						 guint priority)
{
	g_return_if_fail(display == NULL || GDK_IS_DISPLAY(display));
	g_return_if_fail(GTK_IS_STYLE_PROVIDER(provider));
	/* Providers are registered globally; the single default display (and
	 * any future display) uses the same cascade. */
	(void)display;
	dtk_css_ensure_default_theme();
	dtk_css_add_provider(provider, priority);
}

void gtk_style_context_remove_provider_for_display(GdkDisplay *display,
						    GtkStyleProvider *provider)
{
	g_return_if_fail(display == NULL || GDK_IS_DISPLAY(display));
	g_return_if_fail(GTK_IS_STYLE_PROVIDER(provider));
	(void)display;
	dtk_css_remove_provider(provider);
}

/* ------------------------------------------------------------------ */
/* GtkCssProvider                                                      */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(GTK_CSS_PROVIDER_ERROR, gtk_css_provider_error)

struct _GtkCssProviderClass {
	GObjectClass parent_class;
};

static void gtk_css_provider_finalize(GObject *object);

static void gtk_css_provider_style_provider_init(GtkStyleProviderInterface *iface)
{
	(void)iface;
}

G_DEFINE_TYPE_WITH_CODE(GtkCssProvider, gtk_css_provider, G_TYPE_OBJECT,
			G_ADD_PRIVATE(GtkCssProvider)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_STYLE_PROVIDER,
					      gtk_css_provider_style_provider_init))

static void css_provider_clear_data(GtkCssProviderPrivate *priv)
{
	if (priv->binary) {
		dtk_css_binary_free(priv->binary);
		priv->binary = NULL;
	}
	g_free(priv->last_error);
	priv->last_error = NULL;
}

static void gtk_css_provider_init(GtkCssProvider *self)
{
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(self);
	priv->prefers_color_scheme = GTK_INTERFACE_COLOR_SCHEME_DEFAULT;
	priv->prefers_contrast = GTK_INTERFACE_CONTRAST_NO_PREFERENCE;
	priv->prefers_reduced_motion = GTK_REDUCED_MOTION_NO_PREFERENCE;
}

enum {
	PROP_CSS_PROVIDER_0 = 1,
	PROP_CSS_PROVIDER_PREFERS_COLOR_SCHEME,
	PROP_CSS_PROVIDER_PREFERS_CONTRAST,
	PROP_CSS_PROVIDER_PREFERS_REDUCED_MOTION,
};

static GParamSpec *css_provider_props[PROP_CSS_PROVIDER_PREFERS_REDUCED_MOTION + 1];

static void gtk_css_provider_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(GTK_CSS_PROVIDER(object));
	int *slot = NULL;
	switch (prop_id) {
	case PROP_CSS_PROVIDER_PREFERS_COLOR_SCHEME:
		slot = &priv->prefers_color_scheme;
		break;
	case PROP_CSS_PROVIDER_PREFERS_CONTRAST:
		slot = &priv->prefers_contrast;
		break;
	case PROP_CSS_PROVIDER_PREFERS_REDUCED_MOTION:
		slot = &priv->prefers_reduced_motion;
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		return;
	}
	int v = g_value_get_enum(value);
	if (*slot == v)
		return;
	*slot = v;
	g_object_notify_by_pspec(object, pspec);
}

static void gtk_css_provider_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(GTK_CSS_PROVIDER(object));
	switch (prop_id) {
	case PROP_CSS_PROVIDER_PREFERS_COLOR_SCHEME:
		g_value_set_enum(value, priv->prefers_color_scheme);
		break;
	case PROP_CSS_PROVIDER_PREFERS_CONTRAST:
		g_value_set_enum(value, priv->prefers_contrast);
		break;
	case PROP_CSS_PROVIDER_PREFERS_REDUCED_MOTION:
		g_value_set_enum(value, priv->prefers_reduced_motion);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_css_provider_class_init(GtkCssProviderClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = gtk_css_provider_finalize;
	object_class->set_property = gtk_css_provider_set_property;
	object_class->get_property = gtk_css_provider_get_property;
	css_provider_props[PROP_CSS_PROVIDER_PREFERS_COLOR_SCHEME] =
		g_param_spec_enum("prefers-color-scheme", "Prefers color scheme",
				  "Preferred color scheme", GTK_TYPE_INTERFACE_COLOR_SCHEME,
				  GTK_INTERFACE_COLOR_SCHEME_DEFAULT,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				  G_PARAM_EXPLICIT_NOTIFY);
	css_provider_props[PROP_CSS_PROVIDER_PREFERS_CONTRAST] =
		g_param_spec_enum("prefers-contrast", "Prefers contrast",
				  "Preferred contrast", GTK_TYPE_INTERFACE_CONTRAST,
				  GTK_INTERFACE_CONTRAST_NO_PREFERENCE,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				  G_PARAM_EXPLICIT_NOTIFY);
	css_provider_props[PROP_CSS_PROVIDER_PREFERS_REDUCED_MOTION] =
		g_param_spec_enum("prefers-reduced-motion", "Prefers reduced motion",
				  "Preferred reduced motion", GTK_TYPE_REDUCED_MOTION,
				  GTK_REDUCED_MOTION_NO_PREFERENCE,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				  G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class,
					  PROP_CSS_PROVIDER_PREFERS_REDUCED_MOTION + 1,
					  css_provider_props);
}

static void gtk_css_provider_finalize(GObject *object)
{
	GtkCssProvider *provider = GTK_CSS_PROVIDER(object);
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(provider);
	css_provider_clear_data(priv);
	G_OBJECT_CLASS(gtk_css_provider_parent_class)->finalize(object);
}

GtkCssProvider *gtk_css_provider_new(void)
{
	return g_object_new(GTK_TYPE_CSS_PROVIDER, NULL);
}

static gboolean css_provider_load_bytes_internal(GtkCssProvider *provider, const char *data,
						 gsize length, GError **error)
{
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(provider);
	css_provider_clear_data(priv);
	/* Text CSS is parsed once and compiled into the same canonical
	 * in-memory binary representation used by built-in .dtkcss themes.
	 * Raw source text and heap ASTs are not retained. */
	char *text = g_malloc(length + 1);
	if (length > 0 && data)
		memcpy(text, data, length);
	text[length] = '\0';

	GError *local_error = NULL;
	GError **errp = error ? error : &local_error;
	DtkCssStylesheet *sheet = dtk_css_stylesheet_parse(text, length, errp);
	g_free(text);
	gboolean ok = FALSE;
	if (sheet) {
		GBytes *compiled = dtk_css_binary_compile(sheet, errp);
		dtk_css_stylesheet_free(sheet);
		if (compiled) {
			DtkCssBinary *bin = dtk_css_binary_load(compiled, errp);
			g_bytes_unref(compiled);
			if (bin) {
				priv->binary = bin;
				ok = TRUE;
			}
		}
	}
	if (!ok) {
		/* Keep the message for diagnostics even when no GError was requested. */
		if (local_error && local_error->message)
			priv->last_error = g_strdup(local_error->message);
		else if (error && *error && (*error)->message)
			priv->last_error = g_strdup((*error)->message);
		if (local_error)
			g_clear_error(&local_error);
	}
	/* Loading clears previous information even on parse/compile errors. */
	dtk_css_provider_content_changed(provider);
	return ok;
}

gboolean dtk_css_provider_load_binary_bytes(GtkCssProvider *provider, GBytes *bytes,
					    GError **error)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(provider), FALSE);
	g_return_val_if_fail(bytes != NULL, FALSE);
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(provider);
	css_provider_clear_data(priv);
	GError *local_error = NULL;
	GError **errp = error ? error : &local_error;
	DtkCssBinary *bin = dtk_css_binary_load(bytes, errp);
	gboolean ok = bin != NULL;
	if (ok) {
		priv->binary = bin;
	} else {
		if (local_error && local_error->message)
			priv->last_error = g_strdup(local_error->message);
		else if (error && *error && (*error)->message)
			priv->last_error = g_strdup((*error)->message);
		if (local_error)
			g_clear_error(&local_error);
	}
	dtk_css_provider_content_changed(provider);
	return ok;
}

gboolean gtk_css_provider_load_from_data_full(GtkCssProvider *css_provider, const char *data,
					      gssize length, GError **error)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(css_provider), FALSE);
	g_return_val_if_fail(data != NULL, FALSE);
	if (length < 0)
		length = (gssize)strlen(data);
	return css_provider_load_bytes_internal(css_provider, data, (gsize)length, error);
}

gboolean gtk_css_provider_load_from_string_full(GtkCssProvider *css_provider,
						const char *string, GError **error)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(css_provider), FALSE);
	g_return_val_if_fail(string != NULL, FALSE);
	return css_provider_load_bytes_internal(css_provider, string, strlen(string), error);
}

gboolean gtk_css_provider_load_from_bytes_full(GtkCssProvider *css_provider, GBytes *data,
					       GError **error)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(css_provider), FALSE);
	g_return_val_if_fail(data != NULL, FALSE);
	gsize size = 0;
	const char *bytes = g_bytes_get_data(data, &size);
	return css_provider_load_bytes_internal(css_provider, bytes, size, error);
}

gboolean gtk_css_provider_load_from_file_full(GtkCssProvider *css_provider, GFile *file,
					      GError **error)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(css_provider), FALSE);
	g_return_val_if_fail(G_IS_FILE(file), FALSE);
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(css_provider);
	char *contents = NULL;
	gsize length = 0;
	GError *local_error = NULL;
	GError **errp = error ? error : &local_error;
	if (!g_file_load_contents(file, NULL, &contents, &length, NULL, errp)) {
		/* Upstream clears previously loaded information before reading. */
		css_provider_clear_data(priv);
		if (local_error) {
			if (local_error->message)
				priv->last_error = g_strdup(local_error->message);
			g_clear_error(&local_error);
		} else if (error && *error && (*error)->message) {
			priv->last_error = g_strdup((*error)->message);
		}
		dtk_css_provider_content_changed(css_provider);
		return FALSE;
	}
	gboolean ok = css_provider_load_bytes_internal(css_provider, contents, length, error);
	g_free(contents);
	return ok;
}

gboolean gtk_css_provider_load_from_path_full(GtkCssProvider *css_provider, const char *path,
					      GError **error)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(css_provider), FALSE);
	g_return_val_if_fail(path != NULL, FALSE);
	GFile *file = g_file_new_for_path(path);
	gboolean ok = gtk_css_provider_load_from_file_full(css_provider, file, error);
	g_object_unref(file);
	return ok;
}

char *gtk_css_provider_to_string(GtkCssProvider *provider)
{
	g_return_val_if_fail(GTK_IS_CSS_PROVIDER(provider), NULL);
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(provider);
	if (priv->binary)
		return dtk_css_binary_to_string(priv->binary);
	return g_strdup("");
}

void gtk_css_provider_load_from_data(GtkCssProvider *css_provider, const char *data,
				     gssize length)
{
	GError *error = NULL;
	if (!gtk_css_provider_load_from_data_full(css_provider, data, length, &error)) {
		g_warning("gtk_css_provider_load_from_data: %s",
			  error ? error->message : "parse error");
		g_clear_error(&error);
	}
}

void gtk_css_provider_load_from_string(GtkCssProvider *css_provider, const char *string)
{
	GError *error = NULL;
	if (!gtk_css_provider_load_from_string_full(css_provider, string, &error)) {
		g_warning("gtk_css_provider_load_from_string: %s",
			  error ? error->message : "parse error");
		g_clear_error(&error);
	}
}

void gtk_css_provider_load_from_bytes(GtkCssProvider *css_provider, GBytes *data)
{
	GError *error = NULL;
	if (!gtk_css_provider_load_from_bytes_full(css_provider, data, &error)) {
		g_warning("gtk_css_provider_load_from_bytes: %s",
			  error ? error->message : "parse error");
		g_clear_error(&error);
	}
}

void gtk_css_provider_load_from_file(GtkCssProvider *css_provider, GFile *file)
{
	GError *error = NULL;
	if (!gtk_css_provider_load_from_file_full(css_provider, file, &error)) {
		g_warning("gtk_css_provider_load_from_file: %s",
			  error ? error->message : "load error");
		g_clear_error(&error);
	}
}

void gtk_css_provider_load_from_path(GtkCssProvider *css_provider, const char *path)
{
	GError *error = NULL;
	if (!gtk_css_provider_load_from_path_full(css_provider, path, &error)) {
		g_warning("gtk_css_provider_load_from_path: %s",
			  error ? error->message : "load error");
		g_clear_error(&error);
	}
}

void gtk_css_provider_load_from_resource(GtkCssProvider *css_provider, const char *resource_path)
{
	g_return_if_fail(GTK_IS_CSS_PROVIDER(css_provider));
	g_return_if_fail(resource_path != NULL);
	GError *error = NULL;
	GBytes *bytes = g_resources_lookup_data(resource_path, 0, &error);
	if (!bytes) {
		GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(css_provider);
		css_provider_clear_data(priv);
		priv->last_error = g_strdup(error && error->message ? error->message :
						    "Resource not found");
		g_warning("gtk_css_provider_load_from_resource: %s: %s", resource_path,
			  error && error->message ? error->message : "Resource not found");
		g_clear_error(&error);
		dtk_css_provider_content_changed(css_provider);
		return;
	}
	GBytes *local_error = NULL;
	(void)local_error;
	gsize size = 0;
	const char *data = g_bytes_get_data(bytes, &size);
	if (!gtk_css_provider_load_from_data_full(css_provider, data, (gssize)size, &error)) {
		if (error) {
			g_warning("gtk_css_provider_load_from_resource: %s: %s", resource_path,
				  error->message);
			g_clear_error(&error);
		}
	}
	g_bytes_unref(bytes);
}

void gtk_css_provider_load_named(GtkCssProvider *provider, const char *name, const char *variant)
{
	g_return_if_fail(GTK_IS_CSS_PROVIDER(provider));
	g_warning("gtk_css_provider_load_named: named theme loading is not supported in DTK (%s%s%s)",
		  name ? name : "", variant ? "/" : "", variant ? variant : "");
}
