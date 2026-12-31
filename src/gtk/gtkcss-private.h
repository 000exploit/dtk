/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK compact CSS engine internals: stylesheets, selectors, cascade and
 * provider registry. Inspired by GTK's split between GtkCssProvider,
 * GtkCssSelector/GtkCssStyle and GtkStyleCascade, but implemented as a
 * small self-contained parser with no external dependencies.
 */
#ifndef DTK_CSS_PRIVATE_H
#define DTK_CSS_PRIVATE_H

#include "gtk-private.h"
#include <gtk/gtkcssprovider.h>
#include <gtk/gtkstyleprovider.h>

G_BEGIN_DECLS

#include "dtkcss-private.h"

/* --- Provider private state --- */

typedef struct {
	DtkCssBinary *binary;         /* owned canonical compiled stylesheet */
	char *last_error;             /* owned last parse/load error message */
	int prefers_color_scheme;
	int prefers_contrast;
	int prefers_reduced_motion;
} GtkCssProviderPrivate;

/* Internal binary loader for built-in .dtkcss GResource entries. */
gboolean dtk_css_provider_load_binary_bytes(GtkCssProvider *provider, GBytes *bytes,
					    GError **error);

static inline GtkCssProviderPrivate *dtk_css_provider_get_priv(GtkCssProvider *provider)
{
	return g_type_instance_get_private((GTypeInstance *)provider, GTK_TYPE_CSS_PROVIDER);
}

/* --- Provider registry / cascade (gtkcss.c) --- */

DTK_PUBLIC void dtk_css_ensure_default_theme(void);
DTK_PUBLIC void dtk_css_enable_adwaita(void);
DTK_PUBLIC gboolean dtk_css_adwaita_enabled(void);
DTK_PUBLIC void dtk_css_set_theme_variant(gboolean dark, gboolean high_contrast,
					  guint32 accent_argb);
void dtk_css_add_provider(GtkStyleProvider *provider, guint priority);
void dtk_css_remove_provider(GtkStyleProvider *provider);
void dtk_css_provider_content_changed(GtkCssProvider *provider);
guint dtk_css_get_generation(void);
/* State-flag usage masks over all loaded stylesheets: skip style
 * invalidation for flags no selector uses, and only invalidate descendants
 * when the flag is used on an ancestor/sibling selector part (or inherited). */
gboolean dtk_css_state_flags_affect_style(GtkStateFlags changed);
gboolean dtk_css_state_flags_affect_descendants(GtkStateFlags changed);

/* Computes/caches the style for @widget. Returns the embedded DtkCssStyle. */
const DtkCssStyle *dtk_css_get_widget_style(GtkWidget *widget);
/* Same as above but exposes the inherited custom property map/font family. */
const DtkCssStyle *dtk_css_get_widget_style_full(GtkWidget *widget,
						 GHashTable **custom_props,
						 const char **font_family);

/* Resolves @name (without leading @) to ARGB using the active providers. */
gboolean dtk_css_lookup_named_color(const char *name, guint32 *argb);
/* Resolves a color string (with var/@ support if context widget provided). */
gboolean dtk_css_parse_color(const char *spec, guint32 *argb);
gboolean dtk_css_parse_color_for_widget(GtkWidget *widget, const char *spec,
					guint32 *argb);

/* Used by GtkStyleContext. */
void dtk_style_context_detach(GtkStyleContext *context);

/* CSS transition animation state cleanup (called from widget dispose). */
void dtk_widget_css_transition_clear(GtkWidget *widget);
/* CSS @keyframes animation state cleanup (called from widget dispose). */
void dtk_widget_css_animation_clear(GtkWidget *widget);
/* Interpolate two ARGB colors (for tests/helpers). */
guint32 dtk_css_color_lerp(guint32 from, guint32 to, double t);

G_END_DECLS

#endif /* DTK_CSS_PRIVATE_H */
