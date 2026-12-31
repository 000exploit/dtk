/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK CSS engine: provider cascade, value resolution (var(), @define-color,
 * calc(), colors, lengths), style computation and the default dark theme.
 *
 * Layout mirrors the upstream GTK split conceptually:
 *   GtkCssProvider (gtkcssprovider.c) parses CSS into DtkCssStylesheet
 *   GtkStyleProvider registry / GtkStyleCascade (this file) resolves cascade
 *   GtkCssStyle computed values feed widgets through dtk_widget_get_css_style
 * The implementation is original and self-contained (no GTK/Cairo deps).
 */
#include "gtkcss-private.h"
#include "dtk-animation.h"

#include <gio/gio.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Default themes: embedded GResource bundle (theme CSS files)        */
/* ------------------------------------------------------------------ */

#define DTK_THEME_RESOURCE_PREFIX "/org/dtk/gtk/theme/"

void dtk_gtk_theme_register_resource(void);
void dtk_gtk_theme_unregister_resource(void);

/* ------------------------------------------------------------------ */
/* Provider registry                                                   */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkStyleProvider *provider; /* strong reference */
	guint priority;
	guint order;
} DtkCssProviderEntry;

static GPtrArray *provider_entries;
static guint next_provider_order;
static guint theme_generation = 1;
static gboolean theme_initialized;
static gboolean adw_enabled;
static gboolean theme_variant_dark = TRUE;
static gboolean theme_variant_hc = FALSE;
static guint32 theme_variant_accent = 0xff3584e4u;
static gboolean theme_applying;
static gboolean state_usage_valid;
static GtkStateFlags state_flags_used_any;
static GtkStateFlags state_flags_used_ancestor;

static void provider_entry_free(gpointer data)
{
	DtkCssProviderEntry *entry = data;
	if (!entry)
		return;
	if (entry->provider)
		g_object_unref(entry->provider);
	g_free(entry);
}

static void entries_ensure(void)
{
	if (!provider_entries)
		provider_entries = g_ptr_array_new_with_free_func(provider_entry_free);
}

static DtkCssProviderEntry *provider_entry_find(GtkStyleProvider *provider)
{
	if (!provider_entries)
		return NULL;
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
		if (entry->provider == provider)
			return entry;
	}
	return NULL;
}

static void theme_bump(void)
{
	theme_generation++;
	state_usage_valid = FALSE;
	if (theme_generation == 0)
		theme_generation = 1;
	dtk_widget_style_theme_changed();
}

void dtk_css_add_provider(GtkStyleProvider *provider, guint priority)
{
	if (!provider)
		return;
	entries_ensure();
	/* Replace an existing registration (priority/order update). */
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
		if (entry->provider == provider) {
			g_ptr_array_remove_index(provider_entries, i);
			break;
		}
	}
	DtkCssProviderEntry *entry = g_new0(DtkCssProviderEntry, 1);
	entry->provider = g_object_ref(provider);
	entry->priority = priority;
	entry->order = ++next_provider_order;
	/* Keep ascending priority/order so later entries win in the cascade. */
	guint pos = provider_entries->len;
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *other = g_ptr_array_index(provider_entries, i);
		if (other->priority > priority) {
			pos = i;
			break;
		}
	}
	g_ptr_array_insert(provider_entries, (gint)pos, entry);
	theme_bump();
}

void dtk_css_remove_provider(GtkStyleProvider *provider)
{
	if (!provider || !provider_entries)
		return;
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
		if (entry->provider == provider) {
			g_ptr_array_remove_index(provider_entries, i);
			theme_bump();
			return;
		}
	}
}

void dtk_css_provider_content_changed(GtkCssProvider *provider)
{
	if (!provider)
		return;
	if (provider_entry_find(GTK_STYLE_PROVIDER(provider)))
		theme_bump();
}

/* --- State-flag usage masks (selector invalidation fast path) --- */
static void dtk_css_bin_compound_states(const DtkCssBinary *bin, guint32 ci, guint32 *used)
{
	DtkCssBinCompound c;
	dtk_css_binary_compound(bin, ci, &c);
	*used |= c.required_states | c.forbidden_states;
	for (guint32 i = 0; i < c.not_count; i++) {
		guint32 inner = dtk_css_binary_not(bin, c.not_start + i);
		DtkCssBinCompound ic;
		dtk_css_binary_compound(bin, inner, &ic);
		*used |= ic.required_states | ic.forbidden_states;
	}
}

static void ensure_state_usage(void)
{
	if (state_usage_valid)
		return;
	state_flags_used_any = 0;
	state_flags_used_ancestor = 0;
	if (provider_entries) {
		for (guint i = 0; i < provider_entries->len; i++) {
			DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
			if (!GTK_IS_CSS_PROVIDER(entry->provider))
				continue;
			GtkCssProviderPrivate *pp =
				dtk_css_provider_get_priv(GTK_CSS_PROVIDER(entry->provider));
			DtkCssBinary *bin = pp->binary;
			if (bin) {
				for (guint32 r = 0; r < dtk_css_binary_rule_count(bin); r++) {
					guint32 ss = 0, sc = 0;
					dtk_css_binary_rule_selectors(bin, r, &ss, &sc);
					for (guint32 si = 0; si < sc; si++) {
						guint32 ps = 0, pc = 0;
						dtk_css_binary_selector_parts(bin, ss + si, &ps, &pc);
						for (guint32 pi = 0; pi < pc; pi++) {
							guint32 ci = 0;
							guint comb = 0;
							dtk_css_binary_part(bin, ps + pi, &ci, &comb);
							guint32 used = 0;
							dtk_css_bin_compound_states(bin, ci, &used);
							state_flags_used_any |= (GtkStateFlags)used;
							if (pi + 1 < pc ||
							    (used & (GTK_STATE_FLAG_INSENSITIVE |
								     GTK_STATE_FLAG_BACKDROP)))
								state_flags_used_ancestor |= (GtkStateFlags)used;
						}
					}
				}
			}
		}
	}
	/* Inherited states on an ancestor affect descendant effective flags. */
	state_flags_used_ancestor |=
		state_flags_used_any & (GTK_STATE_FLAG_INSENSITIVE | GTK_STATE_FLAG_BACKDROP);
	state_usage_valid = TRUE;
}

gboolean dtk_css_state_flags_affect_style(GtkStateFlags changed)
{
	ensure_state_usage();
	return (changed & state_flags_used_any) != 0;
}

gboolean dtk_css_state_flags_affect_descendants(GtkStateFlags changed)
{
	ensure_state_usage();
	return (changed & state_flags_used_ancestor) != 0;
}

/* --- Theme variant providers --- */
static GtkCssProvider *theme_provider_palette;
static GtkCssProvider *theme_provider_tokens_dark;
static GtkCssProvider *theme_provider_tokens_light;
static GtkCssProvider *theme_provider_base;
static GtkCssProvider *theme_provider_adw_tokens_dark;
static GtkCssProvider *theme_provider_adw_tokens_light;
static GtkCssProvider *theme_provider_adw;
static GtkCssProvider *theme_provider_hc;
static GtkCssProvider *theme_provider_accent;

static GtkCssProvider *css_provider_from_resource(const char *name, const char *label)
{
	char *path = g_strconcat(DTK_THEME_RESOURCE_PREFIX, name, ".dtkcss", NULL);
	GError *error = NULL;
	GBytes *bytes = g_resources_lookup_data(path, G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	GtkCssProvider *provider = g_object_new(GTK_TYPE_CSS_PROVIDER, NULL);
	if (!bytes) {
		g_warning("DTK %s theme resource %s missing: %s", label, path,
			  error ? error->message : "unknown error");
		g_clear_error(&error);
		g_free(path);
		return provider;
	}
	if (!dtk_css_provider_load_binary_bytes(provider, bytes, &error)) {
		g_warning("DTK %s theme failed to load: %s", label,
			  error ? error->message : "unknown error");
		g_clear_error(&error);
	}
	g_bytes_unref(bytes);
	g_free(path);
	return provider;
}

static void provider_entry_add_raw(GtkStyleProvider *provider, guint priority)
{
	entries_ensure();
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
		if (entry->provider == provider) {
			g_ptr_array_remove_index(provider_entries, i);
			break;
		}
	}
	DtkCssProviderEntry *entry = g_new0(DtkCssProviderEntry, 1);
	entry->provider = g_object_ref(provider);
	entry->priority = priority;
	entry->order = ++next_provider_order;
	guint pos = provider_entries->len;
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *other = g_ptr_array_index(provider_entries, i);
		if (other->priority > priority) {
			pos = i;
			break;
		}
	}
	g_ptr_array_insert(provider_entries, (gint)pos, entry);
}

static void provider_entry_remove_raw(GtkStyleProvider *provider)
{
	if (!provider || !provider_entries)
		return;
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
		if (entry->provider == provider) {
			g_ptr_array_remove_index(provider_entries, i);
			return;
		}
	}
}

/* libadwaita derives standalone accent/destructive/success colors from
 * their background colors in OKLab, clamping lightness (<=0.5 light,
 * >=0.85 dark). */
static guint8 clamp_u8_double(double v);

static double oklab_srgb_to_linear(double c)
{
	return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double oklab_linear_to_srgb(double c)
{
	double v = c <= 0.0031308 ? 12.92 * c : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
	return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static guint32 theme_standalone_color(guint32 argb, gboolean dark)
{
	double r = oklab_srgb_to_linear((double)dtk_argb_r(argb) / 255.0);
	double g = oklab_srgb_to_linear((double)dtk_argb_g(argb) / 255.0);
	double b = oklab_srgb_to_linear((double)dtk_argb_b(argb) / 255.0);
	double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
	double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
	double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
	double l_ = cbrt(l), m_ = cbrt(m), s_ = cbrt(s);
	double L = 0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_;
	double A = 1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_;
	double B = 0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_;
	if (dark) {
		if (L < 0.85)
			L = 0.85;
	} else if (L > 0.5) {
		L = 0.5;
	}
	l_ = L + 0.3963377774 * A + 0.2158037573 * B;
	m_ = L - 0.1055613458 * A - 0.0638541728 * B;
	s_ = L - 0.0894841775 * A - 1.2914855480 * B;
	l = l_ * l_ * l_;
	m = m_ * m_ * m_;
	s = s_ * s_ * s_;
	r = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
	g = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
	b = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
	guint8 rr = clamp_u8_double(oklab_linear_to_srgb(r) * 255.0);
	guint8 gg = clamp_u8_double(oklab_linear_to_srgb(g) * 255.0);
	guint8 bb = clamp_u8_double(oklab_linear_to_srgb(b) * 255.0);
	return dtk_argb(dtk_argb_a(argb), rr, gg, bb);
}

static void theme_apply_variant(void)
{
	if (!theme_initialized || theme_applying)
		return;
	theme_applying = TRUE;
	GtkStyleProvider *all[] = {
		GTK_STYLE_PROVIDER(theme_provider_palette),
		GTK_STYLE_PROVIDER(theme_provider_tokens_dark),
		GTK_STYLE_PROVIDER(theme_provider_tokens_light),
		GTK_STYLE_PROVIDER(theme_provider_base),
		GTK_STYLE_PROVIDER(theme_provider_adw_tokens_dark),
		GTK_STYLE_PROVIDER(theme_provider_adw_tokens_light),
		GTK_STYLE_PROVIDER(theme_provider_adw),
		GTK_STYLE_PROVIDER(theme_provider_hc),
		GTK_STYLE_PROVIDER(theme_provider_accent),
	};
	for (gsize i = 0; i < G_N_ELEMENTS(all); i++)
		provider_entry_remove_raw(all[i]);

	char accent_css[512];
	guint r = (theme_variant_accent >> 16) & 0xff;
	guint g = (theme_variant_accent >> 8) & 0xff;
	guint b = theme_variant_accent & 0xff;
	gboolean light_fg = (r * 299 + g * 587 + b * 114) / 1000 > 150;
	guint32 standalone = theme_standalone_color(theme_variant_accent,
						    theme_variant_dark);
	g_snprintf(accent_css, sizeof(accent_css),
		   "@define-color accent_color #%02x%02x%02x;\n"
		   "@define-color accent_bg_color #%02x%02x%02x;\n"
		   "@define-color accent_fg_color %s;\n",
		   (standalone >> 16) & 0xff, (standalone >> 8) & 0xff,
		   standalone & 0xff, r, g, b, light_fg ? "#000000" : "#ffffff");
	GError *error = NULL;
	if (!gtk_css_provider_load_from_string_full(theme_provider_accent, accent_css,
						    &error)) {
		g_warning("DTK accent provider failed to parse: %s",
			  error ? error->message : "unknown error");
		g_clear_error(&error);
	}

	provider_entry_add_raw(GTK_STYLE_PROVIDER(theme_provider_palette), 100);
	provider_entry_add_raw(GTK_STYLE_PROVIDER(theme_variant_dark ?
							  theme_provider_tokens_dark :
							  theme_provider_tokens_light),
			       150);
	provider_entry_add_raw(GTK_STYLE_PROVIDER(theme_provider_base),
			       GTK_STYLE_PROVIDER_PRIORITY_THEME);
	if (adw_enabled) {
		provider_entry_add_raw(
			GTK_STYLE_PROVIDER(theme_variant_dark ?
						   theme_provider_adw_tokens_dark :
						   theme_provider_adw_tokens_light),
			300);
		provider_entry_add_raw(GTK_STYLE_PROVIDER(theme_provider_adw), 300);
	}
	if (theme_variant_hc)
		provider_entry_add_raw(GTK_STYLE_PROVIDER(theme_provider_hc), 350);
	provider_entry_add_raw(GTK_STYLE_PROVIDER(theme_provider_accent),
			       GTK_STYLE_PROVIDER_PRIORITY_SETTINGS);
	theme_applying = FALSE;
	theme_bump();
}

void dtk_css_set_theme_variant(gboolean dark, gboolean high_contrast, guint32 accent_argb)
{
	dtk_css_ensure_default_theme();
	dark = dark != FALSE;
	high_contrast = high_contrast != FALSE;
	if (accent_argb == 0)
		accent_argb = 0xff3584e4u;
	if (theme_variant_dark == dark && theme_variant_hc == high_contrast &&
	    theme_variant_accent == accent_argb)
		return;
	theme_variant_dark = dark;
	theme_variant_hc = high_contrast;
	theme_variant_accent = accent_argb;
	theme_apply_variant();
}

void dtk_css_enable_adwaita(void)
{
	dtk_css_ensure_default_theme();
	if (adw_enabled)
		return;
	adw_enabled = TRUE;
	theme_apply_variant();
}

gboolean dtk_css_adwaita_enabled(void)
{
	return adw_enabled;
}

void dtk_css_ensure_default_theme(void)
{
	if (theme_initialized)
		return;
	theme_initialized = TRUE;
	dtk_gtk_theme_register_resource();
	theme_provider_palette = css_provider_from_resource("palette", "palette");
	theme_provider_tokens_dark = css_provider_from_resource("base-tokens-dark", "dark tokens");
	theme_provider_tokens_light = css_provider_from_resource("base-tokens-light", "light tokens");
	theme_provider_base = css_provider_from_resource("base", "base");
	theme_provider_adw_tokens_dark = css_provider_from_resource("adw-tokens-dark", "adw dark tokens");
	theme_provider_adw_tokens_light = css_provider_from_resource("adw-tokens-light", "adw light tokens");
	theme_provider_adw = css_provider_from_resource("adw", "adw");
	theme_provider_hc = css_provider_from_resource("high-contrast", "high contrast");
	theme_provider_accent = g_object_new(GTK_TYPE_CSS_PROVIDER, NULL);
	theme_apply_variant();
}

guint dtk_css_get_generation(void)
{
	dtk_css_ensure_default_theme();
	return theme_generation;
}

/* ------------------------------------------------------------------ */
/* Small string helpers                                                */
/* ------------------------------------------------------------------ */

static char *trim_copy(const char *text)
{
	if (!text)
		return g_strdup("");
	const char *start = text;
	while (*start && g_ascii_isspace(*start))
		start++;
	gsize len = strlen(start);
	while (len > 0 && g_ascii_isspace(start[len - 1]))
		len--;
	return g_strndup(start, len);
}

static gboolean is_css_ident_char(char c)
{
	return g_ascii_isalnum(c) || c == '_' || c == '-' || (unsigned char)c >= 0x80;
}

static gboolean is_css_ident_start(char c)
{
	return g_ascii_isalpha(c) || c == '_' || (unsigned char)c >= 0x80;
}

/* ------------------------------------------------------------------ */
/* Named colors and color parsing                                      */
/* ------------------------------------------------------------------ */

static char *lookup_named_color_raw_alloc(const char *name)
{
	if (!provider_entries || !name)
		return NULL;
	/* Highest priority last, and within equal priority later added later:
	 * scan backwards to get the strongest definition. */
	for (guint i = provider_entries->len; i > 0; i--) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i - 1);
		if (!GTK_IS_CSS_PROVIDER(entry->provider))
			continue;
		GtkCssProviderPrivate *pp =
			dtk_css_provider_get_priv(GTK_CSS_PROVIDER(entry->provider));
		if (pp->binary) {
			guint32 expr = 0;
			if (dtk_css_binary_lookup_named_color(pp->binary, name, &expr))
				return dtk_css_binary_expr_to_string(pp->binary, expr);
		}
	}
	return NULL;
}

typedef struct {
	const char *name;
	guint32 argb;
} CssNamedColor;

static const CssNamedColor css_named_colors[] = {
	{ "transparent", 0x00000000u },
	{ "black", 0xff000000u },
	{ "white", 0xffffffffu },
	{ "red", 0xffff0000u },
	{ "green", 0xff008000u },
	{ "blue", 0xff0000ffu },
	{ "yellow", 0xffffff00u },
	{ "cyan", 0xff00ffffu },
	{ "aqua", 0xff00ffffu },
	{ "magenta", 0xffff00ffu },
	{ "fuchsia", 0xffff00ffu },
	{ "lime", 0xff00ff00u },
	{ "gray", 0xff808080u },
	{ "grey", 0xff808080u },
	{ "silver", 0xffc0c0c0u },
	{ "maroon", 0xff800000u },
	{ "olive", 0xff808000u },
	{ "purple", 0xff800080u },
	{ "teal", 0xff008080u },
	{ "navy", 0xff000080u },
	{ "orange", 0xffffa500u },
	{ "pink", 0xffffc0cbu },
	{ "brown", 0xffa52a2au },
	{ "gold", 0xffffd700u },
	{ "indigo", 0xff4b0082u },
	{ "violet", 0xffee82eeu },
	{ "darkgray", 0xffa9a9a9u },
	{ "darkgrey", 0xffa9a9a9u },
	{ "lightgray", 0xffd3d3d3u },
	{ "lightgrey", 0xffd3d3d3u },
	{ "darkred", 0xff8b0000u },
	{ "darkgreen", 0xff006400u },
	{ "darkblue", 0xff00008bu },
	{ "darkcyan", 0xff008b8bu },
	{ "darkmagenta", 0xff8b008bu },
	{ "rebeccapurple", 0xff663399u },
};

static guint8 clamp_u8_double(double v)
{
	if (v <= 0.0)
		return 0;
	if (v >= 255.0)
		return 255;
	/* Match GTK/Cairo: GdkRGBA components are converted through a 16-bit
	 * fixed color and then truncated to 8 bits by the surface backend. */
	guint32 c16 = (guint32)(v * 257.0 + 0.5);
	return (guint8)(c16 >> 8);
}

static gboolean parse_hex_color(const char *spec, guint32 *argb)
{
	gsize len = strlen(spec);
	if (len == 3 || len == 4) {
		guint v[4] = { 0, 0, 0, 255 };
		for (gsize i = 0; i < len; i++) {
			if (!g_ascii_isxdigit(spec[i]))
				return FALSE;
			int d = g_ascii_xdigit_value(spec[i]);
			v[i] = (guint)(d * 16 + d);
		}
		*argb = dtk_argb((guint8)v[3], (guint8)v[0], (guint8)v[1], (guint8)v[2]);
		return TRUE;
	}
	if (len != 6 && len != 8)
		return FALSE;
	guint v[4] = { 0, 0, 0, 255 };
	for (gsize i = 0; i < len / 2; i++) {
		char hi = spec[i * 2], lo = spec[i * 2 + 1];
		if (!g_ascii_isxdigit(hi) || !g_ascii_isxdigit(lo))
			return FALSE;
		v[i] = (guint)(g_ascii_xdigit_value(hi) * 16 + g_ascii_xdigit_value(lo));
	}
	*argb = dtk_argb((guint8)v[3], (guint8)v[0], (guint8)v[1], (guint8)v[2]);
	return TRUE;
}

static gboolean parse_color_resolved(const char *spec, guint32 *argb);

static gboolean parse_number_or_percent_simple(const char *text, double *out, gboolean *was_percent)
{
	char *trimmed = trim_copy(text);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	gsize len = strlen(trimmed);
	gboolean pct = FALSE;
	if (len > 0 && trimmed[len - 1] == '%') {
		pct = TRUE;
		trimmed[len - 1] = '\0';
	}
	char *end = NULL;
	double v = g_ascii_strtod(trimmed, &end);
	gboolean ok = end != trimmed && end && *end == '\0';
	if (ok) {
		if (was_percent)
			*was_percent = pct;
		*out = pct ? v / 100.0 : v;
	}
	g_free(trimmed);
	return ok;
}

static gboolean function_inner(const char *trimmed, const char *prefix, char **inner)
{
	gsize plen = strlen(prefix);
	if (g_ascii_strncasecmp(trimmed, prefix, plen) != 0)
		return FALSE;
	gsize len = strlen(trimmed);
	while (len > 0 && g_ascii_isspace(trimmed[len - 1]))
		len--;
	if (len <= plen || trimmed[len - 1] != ')')
		return FALSE;
	*inner = g_strndup(trimmed + plen, len - plen - 1);
	return TRUE;
}

static gboolean split_function_args(const char *inner, char *args[], int max_args, int *out_count)
{
	int count = 0;
	int depth = 0;
	char quote = 0;
	const char *start = inner;
	for (const char *p = inner;; p++) {
		char c = *p;
		if (quote) {
			if (c == '\\' && p[1])
				p++;
			else if (c == quote)
				quote = 0;
			if (!c)
				break;
			continue;
		}
		if (c == '"' || c == '\'') {
			quote = c;
			continue;
		}
		if (c == '(') {
			depth++;
			continue;
		}
		if (c == ')' && depth > 0) {
			depth--;
			continue;
		}
		if ((c == ',' && depth == 0) || c == '\0') {
			if (count >= max_args) {
				for (int i = 0; i < count; i++)
					g_free(args[i]);
				return FALSE;
			}
			char *raw = g_strndup(start, (gsize)(p - start));
			args[count] = trim_copy(raw);
			g_free(raw);
			if (!*args[count]) {
				for (int i = 0; i <= count; i++)
					g_free(args[i]);
				return FALSE;
			}
			count++;
			if (!c)
				break;
			start = p + 1;
		}
	}
	*out_count = count;
	return count > 0;
}

static float clamp_unit(double v)
{
	if (v < 0.0)
		return 0.0f;
	if (v > 1.0)
		return 1.0f;
	return (float)v;
}

static void rgb_to_hsl(float r, float g, float b, float *h, float *s, float *l)
{
	float max = r > g ? (r > b ? r : b) : (g > b ? g : b);
	float min = r < g ? (r < b ? r : b) : (g < b ? g : b);
	float delta = max - min;
	*l = (max + min) * 0.5f;
	if (delta <= 0.0f) {
		*h = 0.0f;
		*s = 0.0f;
		return;
	}
	*s = *l > 0.5f ? delta / (2.0f - max - min) : delta / (max + min);
	if (max == r)
		*h = (g - b) / delta + (g < b ? 6.0f : 0.0f);
	else if (max == g)
		*h = (b - r) / delta + 2.0f;
	else
		*h = (r - g) / delta + 4.0f;
	*h *= 60.0f;
}

static void hsl_to_rgb(float h, float s, float l, float *r, float *g, float *b)
{
	if (s <= 0.0f) {
		*r = *g = *b = l;
		return;
	}
	float m2 = l <= 0.5f ? l * (1.0f + s) : l + s - l * s;
	float m1 = 2.0f * l - m2;
	float hh = fmodf(h, 360.0f);
	if (hh < 0.0f)
		hh += 360.0f;
	float rgb[3];
	for (int i = 0; i < 3; i++) {
		float hue = fmodf(hh + 120.0f - (float)i * 120.0f, 360.0f);
		if (hue < 0.0f)
			hue += 360.0f;
		if (hue < 60.0f)
			rgb[i] = m1 + (m2 - m1) * hue / 60.0f;
		else if (hue < 180.0f)
			rgb[i] = m2;
		else if (hue < 240.0f)
			rgb[i] = m1 + (m2 - m1) * (240.0f - hue) / 60.0f;
		else
			rgb[i] = m1;
	}
	*r = rgb[0];
	*g = rgb[1];
	*b = rgb[2];
}

static guint32 apply_alpha_argb(guint32 base, double factor)
{
	if (factor < 0.0)
		factor = 0.0;
	if (factor > 1.0)
		factor = 1.0;
	guint8 a = clamp_u8_double((double)dtk_argb_a(base) * factor);
	return dtk_argb(a, dtk_argb_r(base), dtk_argb_g(base), dtk_argb_b(base));
}

static guint32 apply_shade_argb(guint32 base, double factor)
{
	GdkRGBA rgba = dtk_rgba_from_argb(base);
	float h = 0, s = 0, l = 0;
	rgb_to_hsl(rgba.red, rgba.green, rgba.blue, &h, &s, &l);
	l = clamp_unit((double)l * factor);
	s = clamp_unit((double)s * factor);
	float r = 0, g = 0, b = 0;
	hsl_to_rgb(h, s, l, &r, &g, &b);
	GdkRGBA out = { r, g, b, rgba.alpha };
	return dtk_rgba_to_argb(&out);
}

static guint32 apply_mix_argb(guint32 c1, guint32 c2, double factor)
{
	if (factor < 0.0)
		factor = 0.0;
	if (factor > 1.0)
		factor = 1.0;
	GdkRGBA in1 = dtk_rgba_from_argb(c1);
	GdkRGBA in2 = dtk_rgba_from_argb(c2);
	GdkRGBA out;
	out.alpha = clamp_unit((double)in1.alpha + ((double)in2.alpha - in1.alpha) * factor);
	if (out.alpha <= 0.0f) {
		out.red = out.green = out.blue = 0.0f;
	} else {
		double r1 = in1.red * in1.alpha, r2 = in2.red * in2.alpha;
		double g1 = in1.green * in1.alpha, g2 = in2.green * in2.alpha;
		double b1 = in1.blue * in1.alpha, b2 = in2.blue * in2.alpha;
		out.red = clamp_unit((r1 + (r2 - r1) * factor) / out.alpha);
		out.green = clamp_unit((g1 + (g2 - g1) * factor) / out.alpha);
		out.blue = clamp_unit((b1 + (b2 - b1) * factor) / out.alpha);
	}
	return dtk_rgba_to_argb(&out);
}

static gboolean parse_rgb_function(const char *inner, gboolean has_alpha_name, guint32 *argb)
{
	double comp[4] = { 0, 0, 0, 1 };
	gboolean pct[4] = { FALSE, FALSE, FALSE, FALSE };
	int count = 0;
	const char *p = inner;
	while (*p && count < 4) {
		while (*p && (g_ascii_isspace(*p) || *p == ',' || *p == '/'))
			p++;
		if (!*p)
			break;
		const char *start = p;
		int depth = 0;
		while (*p) {
			if (*p == '(')
				depth++;
			else if (*p == ')' && depth > 0)
				depth--;
			if (depth == 0 && (g_ascii_isspace(*p) || *p == ',' || *p == '/'))
				break;
			p++;
		}
		char *tok = g_strndup(start, (gsize)(p - start));
		gboolean is_pct = FALSE;
		char *end = NULL;
		double v = g_ascii_strtod(tok, &end);
		if (end == tok) {
			g_free(tok);
			return FALSE;
		}
		if (*end == '%') {
			is_pct = TRUE;
			if (*(end + 1) != '\0') {
				g_free(tok);
				return FALSE;
			}
		} else if (*end != '\0') {
			g_free(tok);
			return FALSE;
		}
		pct[count] = is_pct;
		comp[count] = v;
		count++;
		g_free(tok);
	}
	if (count < 3 || count > 4)
		return FALSE;
	if (has_alpha_name && count < 4)
		return FALSE;
	double rgb[3];
	for (int i = 0; i < 3; i++)
		rgb[i] = pct[i] ? comp[i] * 255.0 / 100.0 : comp[i];
	double alpha = 1.0;
	if (count == 4)
		alpha = pct[3] ? comp[3] / 100.0 : comp[3];
	alpha = alpha < 0.0 ? 0.0 : (alpha > 1.0 ? 1.0 : alpha);
	guint8 r = clamp_u8_double(rgb[0]);
	guint8 g = clamp_u8_double(rgb[1]);
	guint8 b = clamp_u8_double(rgb[2]);
	guint8 a = clamp_u8_double(alpha * 255.0);
	*argb = dtk_argb(a, r, g, b);
	return TRUE;
}

/* Parse "<color> [<percentage>]" used by color-mix() arguments. */
static gboolean parse_color_arg_weight(const char *arg, guint32 *argb, double *weight,
				       gboolean *has_weight)
{
	char *a = trim_copy(arg);
	*has_weight = FALSE;
	*weight = 0.0;
	/* Find the start of the last top-level whitespace-separated token. */
	const char *last_space = NULL;
	int depth = 0;
	for (const char *q = a; *q; q++) {
		if (*q == '(')
			depth++;
		else if (*q == ')' && depth > 0)
			depth--;
		else if (depth == 0 && g_ascii_isspace(*q))
			last_space = q;
	}
	if (last_space) {
		const char *tok_start = last_space;
		while (tok_start > a && g_ascii_isspace(tok_start[-1]))
			tok_start--;
		/* Find first non-space after last_space. */
		const char *tok = last_space;
		while (*tok && g_ascii_isspace(*tok))
			tok++;
		gsize tlen = strlen(tok);
		if (tlen > 0 && tok[tlen - 1] == '%' && *tok) {
			char *num = g_strndup(tok, tlen - 1);
			char *end = NULL;
			double pct = g_ascii_strtod(num, &end);
			gboolean ok = end && end != num && *end == '\0' &&
				      isfinite(pct) && pct >= 0.0 && pct <= 100.0;
			g_free(num);
			if (ok) {
				*weight = pct / 100.0;
				*has_weight = TRUE;
				gsize keep = (gsize)(tok - a);
				while (keep > 0 && g_ascii_isspace(a[keep - 1]))
					keep--;
				a[keep] = '\0';
			}
		}
	}
	gboolean ok = parse_color_resolved(a, argb);
	g_free(a);
	return ok;
}

static gboolean parse_color_resolved(const char *spec, guint32 *argb)
{
	char *trimmed = trim_copy(spec);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	gsize len = strlen(trimmed);
	gboolean ok = FALSE;
	if (trimmed[0] == '#') {
		ok = parse_hex_color(trimmed + 1, argb);
		goto done;
	}
	if (g_ascii_strcasecmp(trimmed, "transparent") == 0) {
		*argb = 0;
		ok = TRUE;
		goto done;
	}
	for (gsize i = 0; i < G_N_ELEMENTS(css_named_colors); i++) {
		if (g_ascii_strcasecmp(trimmed, css_named_colors[i].name) == 0) {
			*argb = css_named_colors[i].argb;
			ok = TRUE;
			goto done;
		}
	}
	if (g_ascii_strncasecmp(trimmed, "rgb(", 4) == 0 ||
	    g_ascii_strncasecmp(trimmed, "rgba(", 5) == 0) {
		gboolean has_alpha_name = g_ascii_strncasecmp(trimmed, "rgba(", 5) == 0;
		const char *open = strchr(trimmed, '(');
		if (!open)
			goto done;
		/* Require the closing paren at the very end (ignore whitespace). */
		gsize end = len;
		while (end > 0 && g_ascii_isspace(trimmed[end - 1]))
			end--;
		if (end == 0 || trimmed[end - 1] != ')')
			goto done;
		char *inner = g_strndup(open + 1, (gsize)(&trimmed[end - 1] - (open + 1)));
		ok = parse_rgb_function(inner, has_alpha_name, argb);
		g_free(inner);
		goto done;
	}
	{
		char *inner = NULL;
		char *args[3] = { NULL, NULL, NULL };
		int nargs = 0;
		double factor = 1.0;
		guint32 base = 0, base2 = 0;
		if (function_inner(trimmed, "lighter(", &inner)) {
			if (split_function_args(inner, args, 1, &nargs) && nargs == 1 &&
			    parse_color_resolved(args[0], &base)) {
				*argb = apply_shade_argb(base, 1.3);
				ok = TRUE;
			}
			for (int i = 0; i < nargs; i++)
				g_free(args[i]);
			g_free(inner);
		} else if (function_inner(trimmed, "darker(", &inner)) {
			if (split_function_args(inner, args, 1, &nargs) && nargs == 1 &&
			    parse_color_resolved(args[0], &base)) {
				*argb = apply_shade_argb(base, 0.7);
				ok = TRUE;
			}
			for (int i = 0; i < nargs; i++)
				g_free(args[i]);
			g_free(inner);
		} else if (function_inner(trimmed, "alpha(", &inner)) {
			if (split_function_args(inner, args, 2, &nargs) && nargs == 2 &&
			    parse_color_resolved(args[0], &base) &&
			    parse_number_or_percent_simple(args[1], &factor, NULL)) {
				*argb = apply_alpha_argb(base, factor);
				ok = TRUE;
			}
			for (int i = 0; i < nargs; i++)
				g_free(args[i]);
			g_free(inner);
		} else if (function_inner(trimmed, "shade(", &inner)) {
			if (split_function_args(inner, args, 2, &nargs) && nargs == 2 &&
			    parse_color_resolved(args[0], &base) &&
			    parse_number_or_percent_simple(args[1], &factor, NULL)) {
				*argb = apply_shade_argb(base, factor);
				ok = TRUE;
			}
			for (int i = 0; i < nargs; i++)
				g_free(args[i]);
			g_free(inner);
		} else if (function_inner(trimmed, "mix(", &inner)) {
			if (split_function_args(inner, args, 3, &nargs) && nargs == 3 &&
			    parse_color_resolved(args[0], &base) &&
			    parse_color_resolved(args[1], &base2) &&
			    parse_number_or_percent_simple(args[2], &factor, NULL)) {
				*argb = apply_mix_argb(base, base2, factor);
				ok = TRUE;
			}
			for (int i = 0; i < nargs; i++)
				g_free(args[i]);
			g_free(inner);
		} else if (function_inner(trimmed, "color-mix(", &inner)) {
			char *cargs[3] = { NULL, NULL, NULL };
			int cn = 0;
			if (split_function_args(inner, cargs, 3, &cn) && cn == 3 &&
			    g_ascii_strcasecmp(cargs[0], "in srgb") == 0) {
				guint32 c1 = 0, c2 = 0;
				double w1 = 0.0, w2 = 0.0;
				gboolean hw1 = FALSE, hw2 = FALSE;
				if (parse_color_arg_weight(cargs[1], &c1, &w1, &hw1) &&
				    parse_color_arg_weight(cargs[2], &c2, &w2, &hw2)) {
					if (!hw1 && !hw2) {
						w1 = w2 = 0.5;
					} else if (!hw1) {
						w1 = 1.0 - w2;
					} else if (!hw2) {
						w2 = 1.0 - w1;
					}
					double sum = w1 + w2;
					if (sum > 0.0) {
						double w2_norm = w2 / sum;
						*argb = apply_mix_argb(c1, c2, w2_norm);
						ok = TRUE;
					}
				}
			}
			for (int i = 0; i < cn; i++)
				g_free(cargs[i]);
			g_free(inner);
		}
	}
done:
	g_free(trimmed);
	return ok;
}

/* ------------------------------------------------------------------ */
/* var(), @define-color and calc() value resolution                    */
/* ------------------------------------------------------------------ */

static gboolean resolve_value_text(GtkWidget *widget, const char *raw, GString *out, int depth);

static GHashTable *resolve_widget_custom_props(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return NULL;
	return dtk_widget_get_priv(widget)->css_custom_props;
}

static gboolean find_matching_paren(const char *start, gsize *close_index)
{
	/* start points at '(' */
	int depth = 0;
	char quote = 0;
	for (const char *p = start; *p; p++) {
		if (quote) {
			if (*p == '\\' && p[1])
				p++;
			else if (*p == quote)
				quote = 0;
			continue;
		}
		if (*p == '"' || *p == '\'') {
			quote = *p;
			continue;
		}
		if (*p == '(')
			depth++;
		else if (*p == ')') {
			depth--;
			if (depth == 0) {
				*close_index = (gsize)(p - start);
				return TRUE;
			}
		}
	}
	return FALSE;
}

static gboolean resolve_value_text(GtkWidget *widget, const char *raw, GString *out, int depth)
{
	if (!raw)
		return FALSE;
	if (depth > 16)
		return FALSE;
	for (gsize i = 0; raw[i];) {
		char c = raw[i];
		if (c == '"' || c == '\'') {
			char quote = c;
			g_string_append_c(out, c);
			i++;
			while (raw[i]) {
				g_string_append_c(out, raw[i]);
				if (raw[i] == '\\' && raw[i + 1]) {
					g_string_append_c(out, raw[i + 1]);
					i += 2;
					continue;
				}
				if (raw[i] == quote) {
					i++;
					break;
				}
				i++;
			}
			continue;
		}
		if (c == 'v' && strncmp(raw + i, "var(", 4) == 0 &&
		    (i == 0 || !is_css_ident_char(raw[i - 1]))) {
			gsize close_off = 0;
			if (!find_matching_paren(raw + i + 3, &close_off))
				return FALSE;
			gsize content_start = i + 4;
			gsize content_len = (i + 3 + close_off) - content_start;
			char *content = g_strndup(raw + content_start, content_len);
			char *comma = NULL;
			int pdepth = 0;
			char quote = 0;
			for (char *q = content; *q; q++) {
				if (quote) {
					if (*q == '\\' && q[1])
						q++;
					else if (*q == quote)
						quote = 0;
					continue;
				}
				if (*q == '"' || *q == '\'') {
					quote = *q;
					continue;
				}
				if (*q == '(')
					pdepth++;
				else if (*q == ')' && pdepth > 0)
					pdepth--;
				else if (*q == ',' && pdepth == 0) {
					comma = q;
					break;
				}
			}
			char *name = NULL;
			char *fallback = NULL;
			if (comma) {
				*comma = '\0';
				name = trim_copy(content);
				fallback = g_strdup(comma + 1);
			} else {
				name = trim_copy(content);
			}
			gboolean resolved = FALSE;
			const char *prop_raw = NULL;
			if (name && name[0] == '-' && name[1] == '-') {
				GHashTable *props = resolve_widget_custom_props(widget);
				if (props)
					prop_raw = g_hash_table_lookup(props, name);
			}
			if (prop_raw) {
				resolved = resolve_value_text(widget, prop_raw, out, depth + 1);
			} else if (fallback) {
				char *fb = trim_copy(fallback);
				resolved = resolve_value_text(widget, fb, out, depth + 1);
				g_free(fb);
			}
			g_free(name);
			g_free(fallback);
			g_free(content);
			if (!resolved)
				return FALSE;
			i = i + 3 + close_off + 1;
			continue;
		}
		if (c == '@' && raw[i + 1] && (is_css_ident_start(raw[i + 1]) ||
					       raw[i + 1] == '-')) {
			gsize j = i + 1;
			while (raw[j] && is_css_ident_char(raw[j]))
				j++;
			char *name = g_strndup(raw + i + 1, j - (i + 1));
			char *named_raw = lookup_named_color_raw_alloc(name);
			g_free(name);
			if (!named_raw)
				return FALSE;
			gboolean ok = resolve_value_text(widget, named_raw, out, depth + 1);
			g_free(named_raw);
			if (!ok)
				return FALSE;
			i = j;
			continue;
		}
		g_string_append_c(out, c);
		i++;
	}
	return TRUE;
}

static gboolean resolve_color_value(GtkWidget *widget, const char *raw, guint32 *argb)
{
	GString *resolved = g_string_new(NULL);
	if (!resolve_value_text(widget, raw, resolved, 0)) {
		g_string_free(resolved, TRUE);
		return FALSE;
	}
	char *trimmed = trim_copy(resolved->str);
	g_string_free(resolved, TRUE);
	gboolean ok = parse_color_resolved(trimmed, argb);
	g_free(trimmed);
	return ok;
}

gboolean dtk_css_lookup_named_color(const char *name, guint32 *argb)
{
	if (!name || !argb)
		return FALSE;
	dtk_css_ensure_default_theme();
	char *raw = lookup_named_color_raw_alloc(name);
	if (!raw)
		return FALSE;
	gboolean ok = resolve_color_value(NULL, raw, argb);
	g_free(raw);
	return ok;
}

gboolean dtk_css_parse_color(const char *spec, guint32 *argb)
{
	if (!spec || !argb)
		return FALSE;
	dtk_css_ensure_default_theme();
	GString *resolved = g_string_new(NULL);
	if (!resolve_value_text(NULL, spec, resolved, 0)) {
		g_string_free(resolved, TRUE);
		return FALSE;
	}
	char *trimmed = trim_copy(resolved->str);
	g_string_free(resolved, TRUE);
	gboolean ok = parse_color_resolved(trimmed, argb);
	g_free(trimmed);
	return ok;
}

gboolean dtk_css_parse_color_for_widget(GtkWidget *widget, const char *spec, guint32 *argb)
{
	if (!spec || !argb)
		return FALSE;
	dtk_css_ensure_default_theme();
	return resolve_color_value(widget, spec, argb);
}

/* ------------------------------------------------------------------ */
/* Numeric / length / calc() evaluation                                */
/* ------------------------------------------------------------------ */

typedef struct {
	const char *s;
	gsize len;
	gsize pos;
} NumParser;

static void num_skip_ws(NumParser *n)
{
	while (n->pos < n->len && g_ascii_isspace(n->s[n->pos]))
		n->pos++;
}

static gboolean num_expr(NumParser *n, double *out);

static gboolean num_factor(NumParser *n, double *out)
{
	num_skip_ws(n);
	if (n->pos >= n->len)
		return FALSE;
	char c = n->s[n->pos];
	if (c == '+' || c == '-') {
		n->pos++;
		double v = 0;
		if (!num_factor(n, &v))
			return FALSE;
		*out = c == '-' ? -v : v;
		return TRUE;
	}
	if (c == '(') {
		n->pos++;
		if (!num_expr(n, out))
			return FALSE;
		num_skip_ws(n);
		if (n->pos >= n->len || n->s[n->pos] != ')')
			return FALSE;
		n->pos++;
		return TRUE;
	}
	if (g_ascii_isalpha(c)) {
		gsize start = n->pos;
		while (n->pos < n->len && g_ascii_isalpha(n->s[n->pos]))
			n->pos++;
		gsize idlen = n->pos - start;
		if (idlen == 4 && g_ascii_strncasecmp(n->s + start, "calc", 4) == 0) {
			num_skip_ws(n);
			if (n->pos >= n->len || n->s[n->pos] != '(')
				return FALSE;
			n->pos++;
			if (!num_expr(n, out))
				return FALSE;
			num_skip_ws(n);
			if (n->pos >= n->len || n->s[n->pos] != ')')
				return FALSE;
			n->pos++;
			return TRUE;
		}
		return FALSE;
	}
	const char *num_start = n->s + n->pos;
	char *end = NULL;
	double value = g_ascii_strtod(num_start, &end);
	if (end == num_start)
		return FALSE;
	n->pos += (gsize)(end - num_start);
	/* unit */
	double scale = 1.0;
	if (n->pos < n->len && n->s[n->pos] == '%') {
		n->pos++;
		scale = 1.0; /* percentage lengths evaluate as their numeric value */
	} else if (n->pos < n->len && g_ascii_isalpha(n->s[n->pos])) {
		gsize unit_start = n->pos;
		while (n->pos < n->len && g_ascii_isalpha(n->s[n->pos]))
			n->pos++;
		gsize ulen = n->pos - unit_start;
		if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "px", 2) == 0)
			scale = 1.0;
		else if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "pt", 2) == 0)
			scale = 96.0 / 72.0;
		else if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "pc", 2) == 0)
			scale = 16.0;
		else if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "em", 2) == 0)
			scale = 16.0;
		else if (ulen == 3 && g_ascii_strncasecmp(n->s + unit_start, "rem", 3) == 0)
			scale = 16.0;
		else if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "cm", 2) == 0)
			scale = 96.0 / 2.54;
		else if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "mm", 2) == 0)
			scale = 96.0 / 25.4;
		else if (ulen == 2 && g_ascii_strncasecmp(n->s + unit_start, "in", 2) == 0)
			scale = 96.0;
		else
			return FALSE;
	}
	*out = value * scale;
	return TRUE;
}

static gboolean num_term(NumParser *n, double *out)
{
	if (!num_factor(n, out))
		return FALSE;
	for (;;) {
		num_skip_ws(n);
		if (n->pos >= n->len)
			return TRUE;
		char c = n->s[n->pos];
		if (c != '*' && c != '/')
			return TRUE;
		n->pos++;
		double rhs = 0;
		if (!num_factor(n, &rhs))
			return FALSE;
		if (c == '*')
			*out *= rhs;
		else {
			if (rhs == 0.0)
				return FALSE;
			*out /= rhs;
		}
	}
}

static gboolean num_expr(NumParser *n, double *out)
{
	if (!num_term(n, out))
		return FALSE;
	for (;;) {
		num_skip_ws(n);
		if (n->pos >= n->len)
			return TRUE;
		char c = n->s[n->pos];
		if (c != '+' && c != '-')
			return TRUE;
		n->pos++;
		double rhs = 0;
		if (!num_term(n, &rhs))
			return FALSE;
		if (c == '+')
			*out += rhs;
		else
			*out -= rhs;
	}
}

static gboolean eval_number(const char *text, double *out)
{
	char *trimmed = trim_copy(text);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	NumParser parser = { .s = trimmed, .len = strlen(trimmed), .pos = 0 };
	double value = 0;
	gboolean ok = num_expr(&parser, &value);
	if (ok) {
		num_skip_ws(&parser);
		if (parser.pos != parser.len)
			ok = FALSE;
	}
	g_free(trimmed);
	if (ok)
		*out = value;
	return ok;
}

static gboolean parse_length(const char *text, double *out)
{
	if (!text || !*text)
		return FALSE;
	return eval_number(text, out);
}

static gboolean parse_number_percent(const char *text, double *out)
{
	char *trimmed = trim_copy(text);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	gboolean pct = FALSE;
	gsize len = strlen(trimmed);
	if (len > 0 && trimmed[len - 1] == '%') {
		pct = TRUE;
		trimmed[len - 1] = '\0';
	}
	double value = 0;
	gboolean ok = eval_number(trimmed, &value);
	if (ok) {
		if (pct)
			value /= 100.0;
		*out = value;
	}
	g_free(trimmed);
	return ok;
}

/* ------------------------------------------------------------------ */
/* Runtime binary expression evaluator                                 */
/* ------------------------------------------------------------------ */

static char *resolve_current_color_in_text(const char *text, guint32 current_color);

typedef enum {
	CSS_TV_NONE = 0,
	CSS_TV_COLOR,
	CSS_TV_NUMBER,
	CSS_TV_STRING,
} CssTypedKind;

typedef struct {
	CssTypedKind kind;
	guint32 color;
	double number;
	const char *str; /* borrowed or owned */
	char *owned;
} CssTypedValue;

typedef enum {
	CSS_EVAL_GENERIC = 0,
	CSS_EVAL_FACTOR,
	CSS_EVAL_OPACITY,
	CSS_EVAL_FONT_SIZE,
	CSS_EVAL_ICON_SIZE,
} CssEvalMode;

typedef struct {
	GtkWidget *widget;
	GHashTable *custom_props;
	guint32 current_color;
	double font_base;  /* parent font size for font-size em/% */
	double font_size;  /* computed font size for icon-size em/% */
	double root_font_size; /* computed root widget font size for rem */
} CssEvalCtx;

static void typed_clear(CssTypedValue *v)
{
	if (!v)
		return;
	g_free(v->owned);
	v->owned = NULL;
	v->str = NULL;
	v->kind = CSS_TV_NONE;
}

static gboolean eval_binary_expr(const CssEvalCtx *ctx, const DtkCssBinary *bin,
				 guint32 idx, CssEvalMode mode, gboolean top,
				 int depth, CssTypedValue *out);

static gboolean eval_named_color_value(const CssEvalCtx *ctx, const char *name,
				       int depth, guint32 *argb)
{
	if (!provider_entries || !name || depth > 24)
		return FALSE;
	for (guint i = provider_entries->len; i > 0; i--) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i - 1);
		if (!GTK_IS_CSS_PROVIDER(entry->provider))
			continue;
		GtkCssProviderPrivate *pp =
			dtk_css_provider_get_priv(GTK_CSS_PROVIDER(entry->provider));
		if (pp->binary) {
			guint32 expr = 0;
			if (dtk_css_binary_lookup_named_color(pp->binary, name, &expr)) {
				CssTypedValue v;
				memset(&v, 0, sizeof(v));
				gboolean ok = eval_binary_expr(ctx, pp->binary, expr,
							       CSS_EVAL_GENERIC, TRUE,
							       depth + 1, &v);
				if (!ok || v.kind != CSS_TV_COLOR) {
					typed_clear(&v);
					return FALSE;
				}
				*argb = v.color;
				typed_clear(&v);
				return TRUE;
			}
		}
	}
	return FALSE;
}

static gboolean eval_text_number(const CssEvalCtx *ctx, const char *resolved, CssEvalMode mode,
				 double *out)
{
	char *trimmed = trim_copy(resolved);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	gsize len = strlen(trimmed);
	double v = 0;
	gboolean ok = FALSE;
	double root_fs = ctx->root_font_size > 0.0 ? ctx->root_font_size : 15.0;
	double own_fs = ctx->font_size > 0.0 ? ctx->font_size : 16.0;
	if (mode == CSS_EVAL_FONT_SIZE) {
		if (len > 3 && g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0) {
			trimmed[len - 3] = '\0';
			ok = eval_number(trimmed, &v);
			v *= root_fs;
		} else if (len > 2 && g_ascii_strcasecmp(trimmed + len - 2, "em") == 0) {
			trimmed[len - 2] = '\0';
			ok = eval_number(trimmed, &v);
			v *= ctx->font_base;
		} else if (trimmed[len - 1] == '%') {
			trimmed[len - 1] = '\0';
			ok = eval_number(trimmed, &v);
			v = v / 100.0 * ctx->font_base;
		} else {
			ok = eval_number(trimmed, &v);
		}
	} else if (mode == CSS_EVAL_ICON_SIZE) {
		double fs = own_fs;
		if (len > 2 && g_ascii_strcasecmp(trimmed + len - 2, "em") == 0 &&
		    !(len > 3 && g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0) &&
		    !strstr(trimmed, "calc(")) {
			trimmed[len - 2] = '\0';
			ok = eval_number(trimmed, &v);
			v *= fs;
		} else if (len > 3 && g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0 &&
			   !strstr(trimmed, "calc(")) {
			trimmed[len - 3] = '\0';
			ok = eval_number(trimmed, &v);
			v *= root_fs;
		} else if (trimmed[len - 1] == '%' && !strstr(trimmed, "calc(")) {
			trimmed[len - 1] = '\0';
			ok = eval_number(trimmed, &v);
			v = v / 100.0 * fs;
		} else {
			ok = eval_number(trimmed, &v);
		}
	} else if (mode == CSS_EVAL_FACTOR || mode == CSS_EVAL_OPACITY) {
		if (trimmed[len - 1] == '%') {
			trimmed[len - 1] = '\0';
			ok = eval_number(trimmed, &v);
			v /= 100.0;
		} else {
			ok = eval_number(trimmed, &v);
		}
	} else if (!strstr(trimmed, "calc(") && len > 3 &&
		   g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0) {
		trimmed[len - 3] = '\0';
		ok = eval_number(trimmed, &v);
		v *= root_fs;
	} else if (!strstr(trimmed, "calc(") && len > 2 &&
		   g_ascii_strcasecmp(trimmed + len - 2, "em") == 0) {
		trimmed[len - 2] = '\0';
		ok = eval_number(trimmed, &v);
		v *= own_fs;
	} else {
		ok = eval_number(trimmed, &v);
	}
	g_free(trimmed);
	if (!ok || !isfinite(v))
		return FALSE;
	*out = v;
	return TRUE;
}

static gboolean eval_text_typed(const CssEvalCtx *ctx, const char *resolved, CssEvalMode mode,
				CssTypedValue *out)
{
	char *cc = resolve_current_color_in_text(resolved, ctx->current_color);
	char *trimmed = trim_copy(cc);
	g_free(cc);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	guint32 argb = 0;
	if (parse_color_resolved(trimmed, &argb)) {
		g_free(trimmed);
		out->kind = CSS_TV_COLOR;
		out->color = argb;
		return TRUE;
	}
	double num = 0;
	if (eval_text_number(ctx, trimmed, mode, &num)) {
		g_free(trimmed);
		out->kind = CSS_TV_NUMBER;
		out->number = num;
		return TRUE;
	}
	out->kind = CSS_TV_STRING;
	out->owned = trimmed;
	out->str = out->owned;
	return TRUE;
}

static gboolean eval_var_value(const CssEvalCtx *ctx, const DtkCssBinary *bin,
			       const DtkCssExprNode *n, CssEvalMode mode,
			       int depth, CssTypedValue *out)
{
	const char *name = dtk_css_binary_string(bin, n->a);
	const char *raw = NULL;
	if (ctx->custom_props && name)
		raw = g_hash_table_lookup(ctx->custom_props, name);
	if (raw) {
		GString *resolved = g_string_new(NULL);
		gboolean ok = resolve_value_text(ctx->widget, raw, resolved, 0);
		if (!ok) {
			g_string_free(resolved, TRUE);
			return FALSE;
		}
		ok = eval_text_typed(ctx, resolved->str, mode, out);
		g_string_free(resolved, TRUE);
		return ok;
	}
	if (n->b != DTK_CSS_EXPR_NONE_IDX) {
		return eval_binary_expr(ctx, bin, n->b, mode, TRUE, depth + 1, out);
	}
	return FALSE;
}

static double eval_dimension_value(const CssEvalCtx *ctx, const DtkCssExprNode *n,
				   CssEvalMode mode, gboolean top)
{
	(void)top;
	switch (n->unit) {
	case DTK_CSS_UNIT_PX: return n->num;
	case DTK_CSS_UNIT_PT: return n->num * (96.0 / 72.0);
	case DTK_CSS_UNIT_PC: return n->num * 16.0;
	case DTK_CSS_UNIT_CM: return n->num * (96.0 / 2.54);
	case DTK_CSS_UNIT_MM: return n->num * (96.0 / 25.4);
	case DTK_CSS_UNIT_IN: return n->num * 96.0;
	case DTK_CSS_UNIT_PERCENT: return n->num;
	case DTK_CSS_UNIT_EM:
		if (mode == CSS_EVAL_FONT_SIZE)
			return n->num * ctx->font_base;
		if (ctx->font_size > 0)
			return n->num * ctx->font_size;
		return n->num * 16.0;
	case DTK_CSS_UNIT_REM:
		if (ctx->root_font_size > 0)
			return n->num * ctx->root_font_size;
		return n->num * 15.0;
	default:
		return n->num;
	}
}

static gboolean eval_number_operand(const CssEvalCtx *ctx, const DtkCssBinary *bin,
				    guint32 idx, CssEvalMode mode, int depth,
				    double *out)
{
	CssTypedValue v;
	memset(&v, 0, sizeof(v));
	if (!eval_binary_expr(ctx, bin, idx, mode, FALSE, depth + 1, &v))
		return FALSE;
	if (v.kind != CSS_TV_NUMBER) {
		typed_clear(&v);
		return FALSE;
	}
	*out = v.number;
	typed_clear(&v);
	return TRUE;
}

static gboolean eval_color_operand(const CssEvalCtx *ctx, const DtkCssBinary *bin,
				   guint32 idx, int depth, guint32 *out)
{
	CssTypedValue v;
	memset(&v, 0, sizeof(v));
	if (!eval_binary_expr(ctx, bin, idx, CSS_EVAL_GENERIC, FALSE, depth + 1, &v))
		return FALSE;
	if (v.kind != CSS_TV_COLOR) {
		typed_clear(&v);
		return FALSE;
	}
	*out = v.color;
	typed_clear(&v);
	return TRUE;
}

static gboolean eval_binary_expr(const CssEvalCtx *ctx, const DtkCssBinary *bin,
				 guint32 idx, CssEvalMode mode, gboolean top,
				 int depth, CssTypedValue *out)
{
	memset(out, 0, sizeof(*out));
	if (depth > 64)
		return FALSE;
	DtkCssExprNode n;
	dtk_css_binary_expr_node(bin, idx, &n);
	double a = 0, b = 0, c = 0;
	switch (n.op) {
	case DTK_CSS_EXPR_COLOR:
		out->kind = CSS_TV_COLOR;
		out->color = n.a;
		return TRUE;
	case DTK_CSS_EXPR_NUMBER:
		out->kind = CSS_TV_NUMBER;
		out->number = n.num;
		return TRUE;
	case DTK_CSS_EXPR_PERCENT:
		out->kind = CSS_TV_NUMBER;
		if (!top) {
			out->number = n.num;
		} else if (mode == CSS_EVAL_FACTOR || mode == CSS_EVAL_OPACITY) {
			out->number = n.num / 100.0;
		} else if (mode == CSS_EVAL_FONT_SIZE) {
			out->number = n.num / 100.0 * ctx->font_base;
		} else if (mode == CSS_EVAL_ICON_SIZE) {
			out->number = n.num / 100.0 *
				      (ctx->font_size > 0 ? ctx->font_size : 16.0);
		} else {
			out->number = n.num;
		}
		return TRUE;
	case DTK_CSS_EXPR_DIMENSION:
		out->kind = CSS_TV_NUMBER;
		out->number = eval_dimension_value(ctx, &n, mode, top);
		return TRUE;
	case DTK_CSS_EXPR_IDENT:
	case DTK_CSS_EXPR_OPAQUE:
		out->kind = CSS_TV_STRING;
		out->str = dtk_css_binary_string(bin, n.a);
		return TRUE;
	case DTK_CSS_EXPR_NAMED_COLOR: {
		guint32 argb = 0;
		if (!eval_named_color_value(ctx, dtk_css_binary_string(bin, n.a),
					    depth, &argb))
			return FALSE;
		out->kind = CSS_TV_COLOR;
		out->color = argb;
		return TRUE;
	}
	case DTK_CSS_EXPR_VAR:
		return eval_var_value(ctx, bin, &n, mode, depth, out);
	case DTK_CSS_EXPR_CURRENT_COLOR:
		out->kind = CSS_TV_COLOR;
		out->color = ctx->current_color;
		return TRUE;
	case DTK_CSS_EXPR_ADD:
	case DTK_CSS_EXPR_SUB:
	case DTK_CSS_EXPR_MUL:
	case DTK_CSS_EXPR_DIV:
		if (!eval_number_operand(ctx, bin, n.a, mode, depth, &a) ||
		    !eval_number_operand(ctx, bin, n.b, mode, depth, &b))
			return FALSE;
		if (n.op == DTK_CSS_EXPR_DIV && b == 0.0)
			return FALSE;
		out->kind = CSS_TV_NUMBER;
		if (n.op == DTK_CSS_EXPR_ADD) out->number = a + b;
		else if (n.op == DTK_CSS_EXPR_SUB) out->number = a - b;
		else if (n.op == DTK_CSS_EXPR_MUL) out->number = a * b;
		else out->number = a / b;
		return isfinite(out->number);
	case DTK_CSS_EXPR_NEG:
		if (!eval_number_operand(ctx, bin, n.a, mode, depth, &a))
			return FALSE;
		out->kind = CSS_TV_NUMBER;
		out->number = -a;
		return TRUE;
	case DTK_CSS_EXPR_MIN:
	case DTK_CSS_EXPR_MAX:
		if (!eval_number_operand(ctx, bin, n.a, mode, depth, &a) ||
		    !eval_number_operand(ctx, bin, n.b, mode, depth, &b))
			return FALSE;
		out->kind = CSS_TV_NUMBER;
		out->number = n.op == DTK_CSS_EXPR_MIN ? (a < b ? a : b) : (a > b ? a : b);
		return TRUE;
	case DTK_CSS_EXPR_CLAMP:
		if (!eval_number_operand(ctx, bin, n.a, mode, depth, &a) ||
		    !eval_number_operand(ctx, bin, n.b, mode, depth, &b) ||
		    !eval_number_operand(ctx, bin, n.c, mode, depth, &c))
			return FALSE;
		out->kind = CSS_TV_NUMBER;
		out->number = b < a ? a : (b > c ? c : b);
		return TRUE;
	case DTK_CSS_EXPR_ALPHA:
	case DTK_CSS_EXPR_SHADE: {
		guint32 col = 0;
		if (!eval_color_operand(ctx, bin, n.a, depth, &col) ||
		    !eval_number_operand(ctx, bin, n.b, CSS_EVAL_FACTOR, depth, &b))
			return FALSE;
		out->kind = CSS_TV_COLOR;
		out->color = n.op == DTK_CSS_EXPR_ALPHA ?
			dtk_css_color_alpha(col, b) : dtk_css_color_shade(col, b);
		return TRUE;
	}
	case DTK_CSS_EXPR_LIGHTER:
	case DTK_CSS_EXPR_DARKER: {
		guint32 col = 0;
		if (!eval_color_operand(ctx, bin, n.a, depth, &col))
			return FALSE;
		out->kind = CSS_TV_COLOR;
		out->color = dtk_css_color_shade(col, n.op == DTK_CSS_EXPR_LIGHTER ?
						 1.3 : 0.7);
		return TRUE;
	}
	case DTK_CSS_EXPR_MIX: {
		guint32 col1 = 0, col2 = 0;
		if (!eval_color_operand(ctx, bin, n.a, depth, &col1) ||
		    !eval_color_operand(ctx, bin, n.b, depth, &col2) ||
		    !eval_number_operand(ctx, bin, n.c, CSS_EVAL_FACTOR, depth, &b))
			return FALSE;
		out->kind = CSS_TV_COLOR;
		out->color = dtk_css_color_mix(col1, col2, b);
		return TRUE;
	}
	default:
		return FALSE;
	}
}

/* Splits on top-level whitespace, honoring parentheses and quotes. */
static gboolean split_tokens(const char *text, char *parts[], int max_parts, int *count)
{
	int n = 0;
	const char *p = text;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		const char *start = p;
		int depth = 0;
		char quote = 0;
		while (*p) {
			if (quote) {
				if (*p == '\\' && p[1])
					p++;
				else if (*p == quote)
					quote = 0;
				p++;
				continue;
			}
			if (*p == '"' || *p == '\'') {
				quote = *p;
				p++;
				continue;
			}
			if (*p == '(') {
				depth++;
				p++;
				continue;
			}
			if (*p == ')' && depth > 0) {
				depth--;
				p++;
				continue;
			}
			if (depth == 0 && g_ascii_isspace(*p))
				break;
			p++;
		}
		if (n >= max_parts) {
			for (int i = 0; i < n; i++)
				g_free(parts[i]);
			return FALSE;
		}
		parts[n++] = g_strndup(start, (gsize)(p - start));
	}
	*count = n;
	return n > 0;
}

static void free_token_parts(char *parts[], int count)
{
	for (int i = 0; i < count; i++)
		g_free(parts[i]);
}

static gboolean parse_length_list4(const char *text, int out[4], gboolean allow_negative)
{
	char *parts[4];
	int n = 0;
	if (!split_tokens(text, parts, 4, &n))
		return FALSE;
	double vals[4];
	for (int i = 0; i < n; i++) {
		double v = 0;
		if (!parse_length(parts[i], &v)) {
			free_token_parts(parts, n);
			return FALSE;
		}
		if (!allow_negative && v < 0.0)
			v = 0.0;
		vals[i] = v;
	}
	free_token_parts(parts, n);
	switch (n) {
	case 1:
		out[0] = out[1] = out[2] = out[3] = (int)lrint(vals[0]);
		break;
	case 2:
		out[0] = out[2] = (int)lrint(vals[0]);
		out[1] = out[3] = (int)lrint(vals[1]);
		break;
	case 3:
		out[0] = (int)lrint(vals[0]);
		out[1] = out[3] = (int)lrint(vals[1]);
		out[2] = (int)lrint(vals[2]);
		break;
	case 4:
		for (int i = 0; i < 4; i++)
			out[i] = (int)lrint(vals[i]);
		break;
	default:
		return FALSE;
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Selector matching                                                   */
/* ------------------------------------------------------------------ */

static guint widget_effective_state_flags(GtkWidgetPrivate *priv)
{
	guint flags = (guint)priv->state_flags;
	if (!(priv->flags & DTK_WIDGET_FLAG_SENSITIVE))
		flags |= GTK_STATE_FLAG_INSENSITIVE;
	gboolean sensitive = (priv->flags & DTK_WIDGET_FLAG_SENSITIVE) != 0;
	gboolean backdrop = (flags & GTK_STATE_FLAG_BACKDROP) != 0;
	for (GtkWidget *p = priv->parent; p; p = dtk_widget_get_priv(p)->parent) {
		GtkWidgetPrivate *pp = dtk_widget_get_priv(p);
		if (!(pp->flags & DTK_WIDGET_FLAG_SENSITIVE))
			sensitive = FALSE;
		if (!backdrop && (pp->state_flags & GTK_STATE_FLAG_BACKDROP))
			backdrop = TRUE;
	}
	if (!sensitive)
		flags |= GTK_STATE_FLAG_INSENSITIVE;
	if (backdrop)
		flags |= GTK_STATE_FLAG_BACKDROP;
	return flags;
}

static gboolean widget_has_class_fast(GtkWidgetPrivate *priv, const char *cls)
{
	if (!priv->css_classes)
		return FALSE;
	for (guint i = 0; i < priv->css_classes->len; i++) {
		if (strcmp(g_ptr_array_index(priv->css_classes, i), cls) == 0)
			return TRUE;
	}
	return FALSE;
}

static gboolean compound_matches_bin_ex(const DtkCssBinary *bin, guint32 ci,
					 GtkWidget *widget, GtkWidgetPrivate *priv,
					 const char *element_override)
{
	DtkCssBinCompound c;
	dtk_css_binary_compound(bin, ci, &c);
	if (c.never_match)
		return FALSE;
	GtkWidget *parent = priv->parent;
	if (c.need_root && parent != NULL)
		return FALSE;
	if (c.need_first_child || c.need_last_child || c.need_only_child) {
		guint index = 0, total = 0;
		gboolean found = FALSE;
		if (parent) {
			GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
			for (GList *l = pp->children; l; l = l->next) {
				if (l->data == widget) {
					index = total;
					found = TRUE;
				}
				total++;
			}
		} else {
			index = 0;
			total = 1;
			found = TRUE;
		}
		if (!found)
			return FALSE;
		if (c.need_first_child && index != 0)
			return FALSE;
		if (c.need_last_child && index + 1 != total)
			return FALSE;
		if (c.need_only_child && total != 1)
			return FALSE;
	}
	if (c.element) {
		const char *name = element_override ? element_override :
							 dtk_widget_get_css_name_fast(widget);
		if (!name || strcmp(name, c.element) != 0)
			return FALSE;
	}
	if (c.id && (!priv->name || strcmp(priv->name, c.id) != 0))
		return FALSE;
	for (guint32 i = 0; i < c.class_count; i++) {
		const char *cls = dtk_css_binary_class(bin, c.class_start + i);
		if (!widget_has_class_fast(priv, cls))
			return FALSE;
	}
	guint states = widget_effective_state_flags(priv);
	if ((states & c.required_states) != c.required_states)
		return FALSE;
	if (c.forbidden_states && (states & c.forbidden_states) != 0)
		return FALSE;
	if (c.need_ltr && !(states & GTK_STATE_FLAG_DIR_LTR))
		return FALSE;
	if (c.need_rtl && !(states & GTK_STATE_FLAG_DIR_RTL))
		return FALSE;
	for (guint32 i = 0; i < c.not_count; i++) {
		guint32 inner = dtk_css_binary_not(bin, c.not_start + i);
		if (compound_matches_bin_ex(bin, inner, widget, priv, NULL))
			return FALSE;
	}
	return TRUE;
}

static gboolean selector_matches_bin_at(const DtkCssBinary *bin, guint32 sel,
					guint32 index, GtkWidget *widget,
					GtkWidgetPrivate *priv)
{
	if (!widget)
		return FALSE;
	guint32 ps = 0, pc = 0;
	dtk_css_binary_selector_parts(bin, sel, &ps, &pc);
	if (index >= pc)
		return FALSE;
	guint32 ci = 0;
	guint comb = 0;
	dtk_css_binary_part(bin, ps + index, &ci, &comb);
	if (!compound_matches_bin_ex(bin, ci, widget, priv, NULL))
		return FALSE;
	if (index == 0)
		return TRUE;
	guint prev_comb = 0;
	guint32 dummy = 0;
	dtk_css_binary_part(bin, ps + index - 1, &dummy, &prev_comb);
	GtkWidget *parent = priv->parent;
	if (prev_comb == DTK_CSS_COMB_CHILD)
		return selector_matches_bin_at(bin, sel, index - 1, parent,
					       parent ? dtk_widget_get_priv(parent) : NULL);
	if (prev_comb == DTK_CSS_COMB_DESCENDANT) {
		for (GtkWidget *anc = parent; anc;) {
			GtkWidgetPrivate *ap = dtk_widget_get_priv(anc);
			if (selector_matches_bin_at(bin, sel, index - 1, anc, ap))
				return TRUE;
			anc = ap->parent;
		}
	}
	if (prev_comb == DTK_CSS_COMB_NEXT_SIBLING ||
	    prev_comb == DTK_CSS_COMB_LATER_SIBLING) {
		if (!parent)
			return FALSE;
		GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
		GList *link = g_list_find(pp->children, widget);
		if (!link)
			return FALSE;
		if (prev_comb == DTK_CSS_COMB_NEXT_SIBLING) {
			if (!link->prev)
				return FALSE;
			GtkWidget *sib = link->prev->data;
			return selector_matches_bin_at(bin, sel, index - 1, sib,
						       dtk_widget_get_priv(sib));
		}
		for (GList *prev = link->prev; prev; prev = prev->prev) {
			GtkWidget *sib = prev->data;
			if (selector_matches_bin_at(bin, sel, index - 1, sib,
						    dtk_widget_get_priv(sib)))
				return TRUE;
		}
	}
	return FALSE;
}

static gboolean selector_matches_bin(const DtkCssBinary *bin, guint32 sel,
				     GtkWidget *widget, gboolean is_dropdown)
{
	guint32 ps = 0, pc = 0;
	dtk_css_binary_selector_parts(bin, sel, &ps, &pc);
	if (pc == 0)
		return FALSE;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (selector_matches_bin_at(bin, sel, pc - 1, widget, priv))
		return TRUE;
	if (is_dropdown && pc >= 2) {
		guint32 last_ci = 0, prev_ci = 0;
		guint last_comb = 0, prev_comb = 0;
		dtk_css_binary_part(bin, ps + pc - 1, &last_ci, &last_comb);
		dtk_css_binary_part(bin, ps + pc - 2, &prev_ci, &prev_comb);
		DtkCssBinCompound last;
		dtk_css_binary_compound(bin, last_ci, &last);
		if (last.element && strcmp(last.element, "button") == 0 &&
		    prev_comb == DTK_CSS_COMB_CHILD &&
		    compound_matches_bin_ex(bin, last_ci, widget, priv, "button") &&
		    selector_matches_bin_at(bin, sel, pc - 2, widget, priv))
			return TRUE;
		(void)prev_ci;
	}
	return FALSE;
}

static gboolean specificity_better(guint id, guint cls, guint type, guint best_id,
				   guint best_cls, guint best_type)
{
	if (id != best_id)
		return id > best_id;
	if (cls != best_cls)
		return cls > best_cls;
	return type > best_type;
}

/* ------------------------------------------------------------------ */
/* Cascade collection and sorting                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	const DtkCssDeclaration *decl; /* text path */
	const DtkCssBinary *bin;       /* binary path (decl == NULL) */
	guint32 bin_decl;
	const char *name;
	guint16 prop_id;
	gboolean important;
	guint decl_order;
	guint priority;
	guint provider_order;
	guint spec_id;
	guint spec_class;
	guint spec_type;
} MatchDecl;

static int compare_match_decl(gconstpointer pa, gconstpointer pb)
{
	const MatchDecl *a = pa;
	const MatchDecl *b = pb;
	if (a->important != b->important)
		return a->important ? 1 : -1;
	if (a->priority != b->priority)
		return a->priority < b->priority ? -1 : 1;
	if (a->spec_id != b->spec_id)
		return a->spec_id < b->spec_id ? -1 : 1;
	if (a->spec_class != b->spec_class)
		return a->spec_class < b->spec_class ? -1 : 1;
	if (a->spec_type != b->spec_type)
		return a->spec_type < b->spec_type ? -1 : 1;
	if (a->provider_order != b->provider_order)
		return a->provider_order < b->provider_order ? -1 : 1;
	if (a->decl_order != b->decl_order)
		return a->decl_order < b->decl_order ? -1 : 1;
	return 0;
}

static gint compare_candidate_rule(gconstpointer pa, gconstpointer pb)
{
	guint32 a = *(const guint32 *)pa;
	guint32 b = *(const guint32 *)pb;
	return a < b ? -1 : (a > b ? 1 : 0);
}

static void candidate_add_bucket(const DtkCssBinary *bin, GArray *cand,
				 guint8 kind, const char *key)
{
	guint32 start = 0, count = 0;
	if (!dtk_css_binary_index_lookup(bin, kind, key, &start, &count))
		return;
	for (guint32 i = 0; i < count; i++) {
		guint32 r = dtk_css_binary_index_rule(bin, start + i);
		g_array_append_val(cand, r);
	}
}

static void collect_candidate_rules(const DtkCssBinary *bin, GtkWidget *widget,
				    GArray *cand)
{
	cand->len = 0;
	if (bin->index_count == 0) {
		guint32 rc = dtk_css_binary_rule_count(bin);
		for (guint32 r = 0; r < rc; r++)
			g_array_append_val(cand, r);
		return;
	}
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	const char *element = dtk_widget_get_css_name_fast(widget);
	if (element)
		candidate_add_bucket(bin, cand, DTK_CSS_INDEX_TYPE, element);
	/* GtkDropDown compatibility rule: `dropdown > button` also matches the
	 * dropdown widget itself, so pull in type=button candidates. */
	if (GTK_IS_DROP_DOWN(widget))
		candidate_add_bucket(bin, cand, DTK_CSS_INDEX_TYPE, "button");
	if (priv->name && priv->name[0])
		candidate_add_bucket(bin, cand, DTK_CSS_INDEX_ID, priv->name);
	if (priv->css_classes) {
		for (guint i = 0; i < priv->css_classes->len; i++) {
			const char *cls = g_ptr_array_index(priv->css_classes, i);
			if (cls)
				candidate_add_bucket(bin, cand, DTK_CSS_INDEX_CLASS, cls);
		}
	}
	candidate_add_bucket(bin, cand, DTK_CSS_INDEX_FALLBACK, "");
	g_array_sort(cand, compare_candidate_rule);
	if (cand->len > 1) {
		guint w = 0;
		guint32 prev = 0;
		for (guint i = 0; i < cand->len; i++) {
			guint32 r = g_array_index(cand, guint32, i);
			if (w == 0 || r != prev) {
				g_array_index(cand, guint32, w) = r;
				w++;
				prev = r;
			}
		}
		cand->len = w;
	}
}

static GArray *collect_matches(GtkWidget *widget)
{
	GArray *matches = g_array_new(FALSE, TRUE, sizeof(MatchDecl));
	if (!provider_entries)
		return matches;
	GArray *cand = g_array_new(FALSE, FALSE, sizeof(guint32));
	gboolean is_dropdown = G_TYPE_CHECK_INSTANCE_TYPE(widget, GTK_TYPE_DROP_DOWN);
	for (guint i = 0; i < provider_entries->len; i++) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i);
		if (!GTK_IS_CSS_PROVIDER(entry->provider))
			continue;
		GtkCssProviderPrivate *pp =
			dtk_css_provider_get_priv(GTK_CSS_PROVIDER(entry->provider));
		DtkCssBinary *bin = pp->binary;
		if (bin) {
			collect_candidate_rules(bin, widget, cand);
			for (guint ci = 0; ci < cand->len; ci++) {
				guint32 r = g_array_index(cand, guint32, ci);
				guint32 ss = 0, sc = 0;
				dtk_css_binary_rule_selectors(bin, r, &ss, &sc);
				gboolean matched = FALSE;
				guint best_id = 0, best_class = 0, best_type = 0;
				for (guint32 s = 0; s < sc; s++) {
					guint si = ss + s;
					if (!selector_matches_bin(bin, si, widget, is_dropdown))
						continue;
					guint id = 0, cls = 0, type = 0;
					dtk_css_binary_selector_specificity(bin, si, &id, &cls,
									    &type);
					if (!matched || specificity_better(id, cls, type,
									   best_id, best_class,
									   best_type)) {
						best_id = id;
						best_class = cls;
						best_type = type;
					}
					matched = TRUE;
				}
				if (!matched)
					continue;
				guint32 ds = 0, dc = 0;
				dtk_css_binary_rule_decls(bin, r, &ds, &dc);
				for (guint32 d = 0; d < dc; d++) {
					guint32 di = ds + d;
					MatchDecl match;
					memset(&match, 0, sizeof(match));
					match.bin = bin;
					match.bin_decl = di;
					match.name = dtk_css_binary_decl_name(bin, di);
					match.prop_id = dtk_css_binary_decl_prop(bin, di);
					match.important = dtk_css_binary_decl_important(bin, di);
					match.decl_order = dtk_css_binary_decl_order(bin, di);
					match.priority = entry->priority;
					match.provider_order = entry->order;
					match.spec_id = best_id;
					match.spec_class = best_class;
					match.spec_type = best_type;
					g_array_append_val(matches, match);
				}
			}
		}
	}
	g_array_unref(cand);
	g_array_sort(matches, compare_match_decl);
	return matches;
}

/* ------------------------------------------------------------------ */
/* Declaration application                                             */
/* ------------------------------------------------------------------ */

typedef enum {
	KW_VALUE,
	KW_INHERIT,
	KW_INITIAL
} ValueKeyword;

static ValueKeyword keyword_of(const char *value)
{
	if (g_ascii_strcasecmp(value, "inherit") == 0)
		return KW_INHERIT;
	if (g_ascii_strcasecmp(value, "initial") == 0)
		return KW_INITIAL;
	return KW_VALUE;
}

static void copy_custom_prop(gpointer key, gpointer value, gpointer user_data)
{
	GHashTable *dest = user_data;
	g_hash_table_insert(dest, g_strdup(key), g_strdup(value));
}

typedef struct {
	GtkWidget *widget;
	DtkCssStyle *style;
	const DtkCssStyle *parent_style;
	GHashTable *custom_props;
	const GHashTable *parent_custom_props;
	const char *parent_font_family;
	char **font_family;
	gboolean border_style_none;
} ApplyContext;

static void css_style_refresh_radius_max(DtkCssStyle *style)
{
	float maxr = style->radius_tl;
	if (style->radius_tr > maxr)
		maxr = style->radius_tr;
	if (style->radius_br > maxr)
		maxr = style->radius_br;
	if (style->radius_bl > maxr)
		maxr = style->radius_bl;
	style->radius = maxr;
}

static void css_style_set_corner_radius(DtkCssStyle *style, int corner, float r,
					 gboolean set)
{
	if (r < 0.0f)
		r = 0.0f;
	if (!set) {
		style->radius_tl = style->radius_tr = style->radius_br =
			style->radius_bl = 0.0f;
		style->radius = 0.0f;
		style->radius_set = TRUE;
		return;
	}
	switch (corner) {
	case 0: style->radius_tl = r; break;
	case 1: style->radius_tr = r; break;
	case 2: style->radius_br = r; break;
	case 3: style->radius_bl = r; break;
	default: break;
	}
	style->radius_set = TRUE;
	css_style_refresh_radius_max(style);
}

static gboolean parse_length_list4_float(const char *text, double out[4],
					 gboolean allow_negative)
{
	char *parts[4];
	int n = 0;
	if (!split_tokens(text, parts, 4, &n))
		return FALSE;
	double vals[4];
	for (int i = 0; i < n; i++) {
		double v = 0;
		if (!parse_length(parts[i], &v)) {
			free_token_parts(parts, n);
			return FALSE;
		}
		if (!allow_negative && v < 0.0)
			v = 0.0;
		vals[i] = v;
	}
	free_token_parts(parts, n);
	switch (n) {
	case 1:
		out[0] = out[1] = out[2] = out[3] = vals[0];
		break;
	case 2:
		out[0] = out[2] = vals[0];
		out[1] = out[3] = vals[1];
		break;
	case 3:
		out[0] = vals[0];
		out[1] = out[3] = vals[1];
		out[2] = vals[2];
		break;
	case 4:
		for (int i = 0; i < 4; i++)
			out[i] = vals[i];
		break;
	default:
		return FALSE;
	}
	return TRUE;
}

static gboolean parse_padding_list(const char *value, int out[4], gboolean allow_negative)
{
	return parse_length_list4(value, out, allow_negative);
}

static gboolean parse_border_width_value(const char *value, int *out)
{
	int sides[4];
	if (!parse_length_list4(value, sides, FALSE))
		return FALSE;
	int width = 0;
	for (int i = 0; i < 4; i++)
		if (sides[i] > width)
			width = sides[i];
	*out = width;
	return TRUE;
}

static gboolean parse_border_color_value(const char *value, guint32 *out)
{
	char *parts[4];
	int n = 0;
	if (!split_tokens(value, parts, 4, &n))
		return FALSE;
	guint32 color = 0;
	gboolean ok = parse_color_resolved(parts[0], &color);
	free_token_parts(parts, n);
	if (ok)
		*out = color;
	return ok;
}

static gboolean parse_border_color_list4(const char *value, guint32 out[4])
{
	char *parts[4];
	int n = 0;
	if (!split_tokens(value, parts, 4, &n))
		return FALSE;
	guint32 cols[4] = { 0, 0, 0, 0 };
	gboolean ok = TRUE;
	for (int i = 0; i < n; i++) {
		if (!parse_color_resolved(parts[i], &cols[i])) {
			ok = FALSE;
			break;
		}
	}
	free_token_parts(parts, n);
	if (!ok)
		return FALSE;
	switch (n) {
	case 1:
		out[0] = out[1] = out[2] = out[3] = cols[0];
		break;
	case 2:
		out[0] = out[2] = cols[0];
		out[1] = out[3] = cols[1];
		break;
	case 3:
		out[0] = cols[0];
		out[1] = out[3] = cols[1];
		out[2] = cols[2];
		break;
	case 4:
		for (int i = 0; i < 4; i++)
			out[i] = cols[i];
		break;
	default:
		return FALSE;
	}
	return TRUE;
}

static void css_style_set_border_side(DtkCssStyle *style, int side, int width,
				      guint32 color)
{
	if (width < 0)
		width = 0;
	if (width == 0)
		color = 0;
	switch (side) {
	case 0:
		style->border_top_width = width;
		style->border_top_color = color;
		break;
	case 1:
		style->border_right_width = width;
		style->border_right_color = color;
		break;
	case 2:
		style->border_bottom_width = width;
		style->border_bottom_color = color;
		break;
	default:
		style->border_left_width = width;
		style->border_left_color = color;
		break;
	}
}

static void css_style_set_border_all(DtkCssStyle *style, int width, guint32 color)
{
	if (width < 0)
		width = 0;
	if (width == 0)
		color = 0;
	style->border_width = width;
	style->border_color = color;
	for (int i = 0; i < 4; i++)
		css_style_set_border_side(style, i, width, color);
}

static gboolean parse_border_style_value(const char *value, gboolean *style_none)
{
	char *parts[4];
	int n = 0;
	if (!split_tokens(value, parts, 4, &n))
		return FALSE;
	gboolean any_solid = FALSE, any_none = FALSE, ok = TRUE;
	for (int i = 0; i < n; i++) {
		if (g_ascii_strcasecmp(parts[i], "none") == 0 ||
		    g_ascii_strcasecmp(parts[i], "hidden") == 0)
			any_none = TRUE;
		else if (g_ascii_strcasecmp(parts[i], "solid") == 0 ||
			 g_ascii_strcasecmp(parts[i], "dashed") == 0 ||
			 g_ascii_strcasecmp(parts[i], "dotted") == 0 ||
			 g_ascii_strcasecmp(parts[i], "double") == 0 ||
			 g_ascii_strcasecmp(parts[i], "groove") == 0 ||
			 g_ascii_strcasecmp(parts[i], "ridge") == 0 ||
			 g_ascii_strcasecmp(parts[i], "inset") == 0 ||
			 g_ascii_strcasecmp(parts[i], "outset") == 0)
			any_solid = TRUE;
		else
			ok = FALSE;
	}
	free_token_parts(parts, n);
	if (!ok || (!any_solid && !any_none))
		return FALSE;
	*style_none = any_none && !any_solid;
	return TRUE;
}

static gboolean parse_border_shorthand_vals(ApplyContext *ctx, const char *value,
					     int *out_width, guint32 *out_color,
					     gboolean *out_style_none)
{
	char *parts[8];
	int n = 0;
	if (!split_tokens(value, parts, 8, &n))
		return FALSE;
	gboolean width_set = FALSE, style_seen = FALSE, color_set = FALSE;
	int width = 0;
	gboolean style_none = FALSE;
	guint32 color = ctx->style->color;
	gboolean recognized = FALSE;
	for (int i = 0; i < n; i++) {
		const char *tok = parts[i];
		if (g_ascii_strcasecmp(tok, "none") == 0 ||
		    g_ascii_strcasecmp(tok, "hidden") == 0) {
			style_seen = TRUE;
			style_none = TRUE;
			recognized = TRUE;
			continue;
		}
		if (g_ascii_strcasecmp(tok, "solid") == 0 ||
		    g_ascii_strcasecmp(tok, "dashed") == 0 ||
		    g_ascii_strcasecmp(tok, "dotted") == 0 ||
		    g_ascii_strcasecmp(tok, "double") == 0 ||
		    g_ascii_strcasecmp(tok, "groove") == 0 ||
		    g_ascii_strcasecmp(tok, "ridge") == 0 ||
		    g_ascii_strcasecmp(tok, "inset") == 0 ||
		    g_ascii_strcasecmp(tok, "outset") == 0) {
			style_seen = TRUE;
			style_none = FALSE;
			recognized = TRUE;
			continue;
		}
		double len = 0;
		if (parse_length(tok, &len)) {
			width = len < 0 ? 0 : (int)lrint(len);
			width_set = TRUE;
			recognized = TRUE;
			continue;
		}
		guint32 c = 0;
		if (parse_color_resolved(tok, &c)) {
			color = c;
			color_set = TRUE;
			recognized = TRUE;
			continue;
		}
		/* Unknown token in shorthand: ignore the token if we already
		 * recognized parts, otherwise reject the declaration. */
	}
	free_token_parts(parts, n);
	if (!recognized)
		return FALSE;
	if (!width_set) {
		if (style_seen && !style_none)
			width = 3; /* CSS 'medium' */
		else
			width = 0;
	}
	if (style_none)
		width = 0;
	if (out_width)
		*out_width = width;
	if (out_color)
		*out_color = color_set ? color : (width > 0 ? ctx->style->color : 0);
	if (out_style_none)
		*out_style_none = style_none;
	return TRUE;
}

static gboolean parse_border_shorthand(ApplyContext *ctx, const char *value, guint32 *out_color)
{
	int width = 0;
	guint32 color = 0;
	gboolean style_none = FALSE;
	if (!parse_border_shorthand_vals(ctx, value, &width, &color, &style_none))
		return FALSE;
	ctx->border_style_none = style_none;
	css_style_set_border_all(ctx->style, width, color);
	*out_color = ctx->style->border_color;
	return TRUE;
}

static gboolean parse_gradient_stop(const char *text, guint32 *out_color,
				    float *out_pos, gboolean *out_abs, gboolean *has_pos)
{
	char *parts[4];
	int n = 0;
	if (!split_tokens(text, parts, 4, &n) || n < 1 || n > 2) {
		free_token_parts(parts, n);
		return FALSE;
	}
	guint32 color = 0;
	if (!parse_color_resolved(parts[0], &color)) {
		free_token_parts(parts, n);
		return FALSE;
	}
	float pos = 0.0f;
	gboolean abs = FALSE, has = FALSE;
	if (n == 2) {
		char *t = trim_copy(parts[1]);
		gsize len = strlen(t);
		gboolean pct = len > 0 && t[len - 1] == '%';
		if (pct)
			t[len - 1] = '\0';
		double v = 0.0;
		if (parse_length(t, &v)) {
			has = TRUE;
			if (pct) {
				pos = (float)(v / 100.0);
				abs = FALSE;
			} else {
				pos = (float)v;
				abs = TRUE;
			}
		}
		g_free(t);
	}
	free_token_parts(parts, n);
	if (out_color)
		*out_color = color;
	if (out_pos)
		*out_pos = pos;
	if (out_abs)
		*out_abs = abs;
	if (has_pos)
		*has_pos = has;
	return TRUE;
}

static gboolean apply_background_image_value(DtkCssStyle *style, const char *value)
{
	char *v = trim_copy(value ? value : "");
	if (g_ascii_strncasecmp(v, "none", 4) == 0 && (v[4] == '\0' || v[4] == ' ')) {
		style->bg_image_kind = 0;
		style->bg_image_start = style->bg_image_end = 0;
		g_free(v);
		return TRUE;
	}
	const char *open = strchr(v, '(');
	if (!open) {
		g_free(v);
		return FALSE;
	}
	gsize len = strlen(v);
	gsize close = len;
	while (close > (gsize)(open - v) && v[close - 1] != ')')
		close--;
	if (close <= (gsize)(open - v)) {
		g_free(v);
		return FALSE;
	}
	char *inner = g_strndup(open + 1, close - (open - v) - 2);
	if (g_ascii_strncasecmp(v, "image(", 6) == 0) {
		char *t = trim_copy(inner);
		guint32 c = 0;
		gboolean ok = parse_color_resolved(t, &c);
		g_free(t);
		g_free(inner);
		g_free(v);
		if (!ok)
			return FALSE;
		style->bg_image_kind = 3;
		style->bg_image_start = style->bg_image_end = c;
		style->bg_image_start_pos = 0.0f;
		style->bg_image_end_pos = 0.0f;
		style->bg_image_start_abs = style->bg_image_end_abs = FALSE;
		return TRUE;
	}
	if (g_ascii_strncasecmp(v, "linear-gradient(", 16) != 0) {
		g_free(inner);
		g_free(v);
		return FALSE;
	}
	gboolean to_top = FALSE;
	GPtrArray *segments = g_ptr_array_new_with_free_func(g_free);
	{
		const char *p = inner;
		int depth = 0;
		const char *start = p;
		while (TRUE) {
			char c = *p;
			if (c == '(')
				depth++;
			else if (c == ')' && depth > 0)
				depth--;
			if (c == '\0' || (c == ',' && depth == 0)) {
				char *seg = g_strndup(start, (gsize)(p - start));
				g_ptr_array_add(segments, trim_copy(seg));
				g_free(seg);
				if (c == '\0')
					break;
				start = p + 1;
			}
			if (c == '\0')
				break;
			p++;
		}
	}
	g_free(inner);
	guint first_stop = 0;
	if (segments->len > 0) {
		const char *seg0 = g_ptr_array_index(segments, 0);
		if (g_ascii_strncasecmp(seg0, "to ", 3) == 0) {
			first_stop = 1;
			if (strstr(seg0, "top"))
				to_top = TRUE;
			else if (strstr(seg0, "bottom"))
				to_top = FALSE;
		}
	}
	guint nstops = segments->len - first_stop;
	guint32 c0 = 0, c1 = 0;
	float p0 = 0.0f, p1 = 1.0f;
	gboolean a0 = FALSE, a1 = FALSE, hp0 = FALSE, hp1 = FALSE;
	gboolean ok = FALSE;
	if (nstops >= 2) {
		const char *s0 = g_ptr_array_index(segments, first_stop);
		const char *s1 = g_ptr_array_index(segments, segments->len - 1);
		if (parse_gradient_stop(s0, &c0, &p0, &a0, &hp0) &&
		    parse_gradient_stop(s1, &c1, &p1, &a1, &hp1)) {
			if (!hp0) {
				p0 = 0.0f;
				a0 = FALSE;
			}
			if (!hp1) {
				p1 = 1.0f;
				a1 = FALSE;
			}
			ok = TRUE;
		}
	} else if (nstops == 1) {
		const char *s0 = g_ptr_array_index(segments, first_stop);
		if (parse_gradient_stop(s0, &c0, &p0, &a0, &hp0)) {
			c1 = c0;
			p0 = 0.0f;
			p1 = 1.0f;
			a0 = a1 = FALSE;
			ok = TRUE;
		}
	}
	g_ptr_array_unref(segments);
	g_free(v);
	if (!ok)
		return FALSE;
	style->bg_image_kind = to_top ? 1 : 2;
	style->bg_image_start = c0;
	style->bg_image_end = c1;
	style->bg_image_start_pos = p0;
	style->bg_image_end_pos = p1;
	style->bg_image_start_abs = a0;
	style->bg_image_end_abs = a1;
	return TRUE;
}

static gboolean parse_background_shorthand(ApplyContext *ctx, const char *value, guint32 *out_bg)
{
	char *parts[12];
	int n = 0;
	if (!split_tokens(value, parts, 12, &n))
		return FALSE;
	gboolean found = FALSE, saw_image = FALSE;
	guint32 color = 0;
	for (int i = 0; i < n; i++) {
		const char *tok = parts[i];
		if (g_ascii_strcasecmp(tok, "none") == 0) {
			color = 0;
			found = TRUE;
			saw_image = TRUE;
			continue;
		}
		if (g_ascii_strncasecmp(tok, "url(", 4) == 0 ||
		    strstr(tok, "gradient(") != NULL) {
			g_debug("dtk css: background image '%s' unsupported, ignored", tok);
			found = TRUE;
			saw_image = TRUE;
			continue;
		}
		guint32 c = 0;
		if (parse_color_resolved(tok, &c)) {
			color = c;
			found = TRUE;
			continue;
		}
		/* Position/repeat/attachment tokens are accepted and ignored. */
		if (g_ascii_strcasecmp(tok, "repeat") == 0 ||
		    g_ascii_strcasecmp(tok, "no-repeat") == 0 ||
		    g_ascii_strcasecmp(tok, "repeat-x") == 0 ||
		    g_ascii_strcasecmp(tok, "repeat-y") == 0 ||
		    g_ascii_strcasecmp(tok, "center") == 0 ||
		    g_ascii_strcasecmp(tok, "top") == 0 ||
		    g_ascii_strcasecmp(tok, "bottom") == 0 ||
		    g_ascii_strcasecmp(tok, "left") == 0 ||
		    g_ascii_strcasecmp(tok, "right") == 0 ||
		    g_ascii_strcasecmp(tok, "cover") == 0 ||
		    g_ascii_strcasecmp(tok, "contain") == 0 ||
		    g_ascii_strcasecmp(tok, "fixed") == 0 ||
		    g_ascii_strcasecmp(tok, "scroll") == 0)
			continue;
	}
	free_token_parts(parts, n);
	if (!found && !saw_image)
		return FALSE;
	ctx->style->background = color;
	*out_bg = color;
	return TRUE;
}

static gboolean font_family_is_monospace(const char *family)
{
	if (!family || !*family)
		return FALSE;
	char *lower = g_ascii_strdown(family, -1);
	static const char *const mono_names[] = {
		"mono", "monospace", "courier", "consolas", "menlo", "monaco",
		"fixed", "typewriter",
	};
	gboolean found = FALSE;
	for (gsize i = 0; i < G_N_ELEMENTS(mono_names) && !found; i++) {
		if (strstr(lower, mono_names[i]) != NULL)
			found = TRUE;
	}
	g_free(lower);
	return found;
}

static gboolean parse_font_weight_value(const char *value, int *out)
{
	if (g_ascii_strcasecmp(value, "normal") == 0) {
		*out = 400;
		return TRUE;
	}
	if (g_ascii_strcasecmp(value, "bold") == 0) {
		*out = 700;
		return TRUE;
	}
	if (g_ascii_strcasecmp(value, "bolder") == 0) {
		*out = 700;
		return TRUE;
	}
	if (g_ascii_strcasecmp(value, "lighter") == 0) {
		*out = 300;
		return TRUE;
	}
	double v = 0;
	if (parse_number_percent(value, &v)) {
		int w = (int)lrint(v <= 1.0 ? v * 1000.0 : v);
		if (w < 1)
			w = 1;
		if (w > 1000)
			w = 1000;
		*out = w;
		return TRUE;
	}
	return FALSE;
}

static void parse_font_shorthand(ApplyContext *ctx, const char *value)
{
	char *parts[8];
	int n = 0;
	if (!split_tokens(value, parts, 8, &n))
		return;
	gsize family_start = 0;
	/* Find size token index */
	int size_index = -1;
	for (int i = 0; i < n; i++) {
		double len = 0;
		if (parse_length(parts[i], &len) && len > 0) {
			size_index = i;
			break;
		}
	}
	for (int i = 0; i < n; i++) {
		if (g_ascii_strcasecmp(parts[i], "italic") == 0 ||
		    g_ascii_strcasecmp(parts[i], "oblique") == 0)
			ctx->style->font_italic = TRUE;
		else if (g_ascii_strcasecmp(parts[i], "normal") == 0 &&
			 i < (size_index < 0 ? n : size_index))
			ctx->style->font_italic = FALSE;
		else if (i < (size_index < 0 ? n : size_index)) {
			int w = 0;
			if (parse_font_weight_value(parts[i], &w))
				ctx->style->font_weight = w;
		}
	}
	if (size_index >= 0) {
		double len = 0;
		if (parse_length(parts[size_index], &len) && len > 0)
			ctx->style->font_size = (int)lrint(len);
		/* optional line-height token after size (e.g. 16px/1.2) */
		if (size_index + 1 < n) {
			const char *fam = parts[size_index + 1];
			if (strchr(fam, '/') != NULL || parse_length(fam, &len))
				family_start = (gsize)(size_index + 2);
			else
				family_start = (gsize)(size_index + 1);
		} else {
			family_start = (gsize)n;
		}
	}
	if (n > 0 && family_start < (gsize)n) {
		GString *family = g_string_new(NULL);
		for (gsize i = family_start; i < (gsize)n; i++) {
			if (family->len)
				g_string_append_c(family, ' ');
			g_string_append(family, parts[i]);
		}
		g_free(*ctx->font_family);
		*ctx->font_family = g_string_free(family, FALSE);
	}
	free_token_parts(parts, n);
}

static int parse_icon_size_value(const char *value, int font_size)
{
	char *trimmed = trim_copy(value);
	if (!*trimmed) {
		g_free(trimmed);
		return 0;
	}
	int result = 0;
	gsize len = strlen(trimmed);
	if (len > 2 && g_ascii_strcasecmp(trimmed + len - 2, "em") == 0 &&
	    !(len > 3 && g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0) &&
	    !strstr(trimmed, "calc(")) {
		trimmed[len - 2] = '\0';
		double v = 0;
		if (eval_number(trimmed, &v) && v > 0.0)
			result = (int)lrint(v * (double)(font_size > 0 ? font_size : 16));
	} else if (len > 3 && g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0 &&
		   !strstr(trimmed, "calc(")) {
		trimmed[len - 3] = '\0';
		double v = 0;
		if (eval_number(trimmed, &v) && v > 0.0)
			result = (int)lrint(v * 16.0);
	} else if (len > 0 && trimmed[len - 1] == '%' && !strstr(trimmed, "calc(")) {
		trimmed[len - 1] = '\0';
		double v = 0;
		if (eval_number(trimmed, &v) && v > 0.0)
			result = (int)lrint(v / 100.0 * (double)(font_size > 0 ? font_size : 16));
	} else {
		double v = 0;
		if (parse_length(trimmed, &v) && v > 0.0)
			result = (int)lrint(v);
	}
	g_free(trimmed);
	if (result < 1)
		result = 0;
	if (result > 4096)
		result = 4096;
	return result;
}

/* ------------------------------------------------------------------ */
/* CSS transition parsing helpers                                      */
/* ------------------------------------------------------------------ */

static char *css_trim_dup(const char *s)
{
	if (!s)
		return g_strdup("");
	while (*s && g_ascii_isspace(*s))
		s++;
	gsize n = strlen(s);
	while (n > 0 && g_ascii_isspace(s[n - 1]))
		n--;
	return g_strndup(s, n);
}

static GPtrArray *css_split_top_level(const char *value, char sep)
{
	GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
	if (!value)
		return out;
	int depth = 0;
	const char *start = value;
	for (const char *p = value;; p++) {
		char c = *p;
		if (c == '(')
			depth++;
		else if (c == ')' && depth > 0)
			depth--;
		if ((c == sep && depth == 0) || c == '\0') {
			char *part = g_strndup(start, (gsize)(p - start));
			char *trimmed = css_trim_dup(part);
			g_free(part);
			g_ptr_array_add(out, trimmed);
			if (c == '\0')
				break;
			start = p + 1;
		}
	}
	return out;
}

static GPtrArray *css_tokenize_top_level(const char *value)
{
	GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
	if (!value)
		return out;
	const char *p = value;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		const char *start = p;
		int depth = 0;
		while (*p) {
			char c = *p;
			if (c == '(')
				depth++;
			else if (c == ')' && depth > 0)
				depth--;
			else if (g_ascii_isspace(c) && depth == 0)
				break;
			p++;
		}
		g_ptr_array_add(out, g_strndup(start, (gsize)(p - start)));
	}
	return out;
}

static gboolean css_parse_time(const char *token, guint32 *out_ms)
{
	if (!token)
		return FALSE;
	while (*token && g_ascii_isspace(*token))
		token++;
	gsize n = strlen(token);
	while (n > 0 && g_ascii_isspace(token[n - 1]))
		n--;
	if (n < 2)
		return FALSE;
	char *trimmed = g_strndup(token, n);
	double mult = 0.0;
	if (n >= 2 && g_ascii_strcasecmp(trimmed + n - 2, "ms") == 0) {
		trimmed[n - 2] = '\0';
		mult = 1.0;
	} else if (trimmed[n - 1] == 's') {
		trimmed[n - 1] = '\0';
		mult = 1000.0;
	} else {
		g_free(trimmed);
		return FALSE;
	}
	char *end = NULL;
	double v = g_ascii_strtod(trimmed, &end);
	gboolean ok = end && *end == '\0' && v >= 0.0 && isfinite(v);
	if (ok && out_ms) {
		double ms = v * mult;
		if (ms > 600000.0)
			ms = 600000.0;
		*out_ms = (guint32)llround(ms);
	}
	g_free(trimmed);
	return ok;
}

static gboolean css_parse_timing(const char *token, float *x1, float *y1, float *x2,
				 float *y2)
{
	if (!token)
		return FALSE;
	char *t = css_trim_dup(token);
	gboolean ok = TRUE;
	if (g_ascii_strcasecmp(t, "linear") == 0) {
		*x1 = 0.0f; *y1 = 0.0f; *x2 = 1.0f; *y2 = 1.0f;
	} else if (g_ascii_strcasecmp(t, "ease") == 0) {
		*x1 = 0.25f; *y1 = 0.1f; *x2 = 0.25f; *y2 = 1.0f;
	} else if (g_ascii_strcasecmp(t, "ease-in") == 0) {
		*x1 = 0.42f; *y1 = 0.0f; *x2 = 1.0f; *y2 = 1.0f;
	} else if (g_ascii_strcasecmp(t, "ease-out") == 0) {
		*x1 = 0.0f; *y1 = 0.0f; *x2 = 0.58f; *y2 = 1.0f;
	} else if (g_ascii_strcasecmp(t, "ease-in-out") == 0) {
		*x1 = 0.42f; *y1 = 0.0f; *x2 = 0.58f; *y2 = 1.0f;
	} else if (g_ascii_strncasecmp(t, "cubic-bezier(", 13) == 0) {
		gsize len = strlen(t);
		char *inner = NULL;
		if (len > 14 && t[len - 1] == ')')
			inner = g_strndup(t + 13, len - 14);
		else
			ok = FALSE;
		if (inner) {
			GPtrArray *parts = css_split_top_level(inner, ',');
			g_free(inner);
			if (parts->len != 4)
				ok = FALSE;
			if (ok) {
				double vals[4];
				for (int i = 0; i < 4; i++) {
					const char *part = g_ptr_array_index(parts, i);
					char *end = NULL;
					vals[i] = g_ascii_strtod(part, &end);
					if (!end || *end != '\0' || !isfinite(vals[i]))
						ok = FALSE;
				}
				if (ok) {
					*x1 = (float)vals[0];
					*y1 = (float)vals[1];
					*x2 = (float)vals[2];
					*y2 = (float)vals[3];
				}
			}
			g_ptr_array_unref(parts);
		}
	} else if (g_ascii_strncasecmp(t, "steps(", 6) == 0 ||
		   g_ascii_strcasecmp(t, "step-start") == 0 ||
		   g_ascii_strcasecmp(t, "step-end") == 0) {
		*x1 = 0.0f; *y1 = 0.0f; *x2 = 1.0f; *y2 = 1.0f;
	} else {
		ok = FALSE;
	}
	g_free(t);
	return ok;
}

static int css_parse_transition_property(const char *token)
{
	char *t = css_trim_dup(token);
	int result = -1;
	if (g_ascii_strcasecmp(t, "all") == 0)
		result = DTK_CSS_TRANSITION_ALL;
	else if (g_ascii_strcasecmp(t, "none") == 0)
		result = DTK_CSS_TRANSITION_NONE;
	else if (g_ascii_strcasecmp(t, "opacity") == 0)
		result = DTK_CSS_TRANSITION_OPACITY;
	else if (g_ascii_strcasecmp(t, "color") == 0)
		result = DTK_CSS_TRANSITION_COLOR;
	else if (g_ascii_strcasecmp(t, "background-color") == 0 ||
		 g_ascii_strcasecmp(t, "background") == 0)
		result = DTK_CSS_TRANSITION_BACKGROUND_COLOR;
	else if (g_ascii_strcasecmp(t, "border-color") == 0)
		result = DTK_CSS_TRANSITION_BORDER_COLOR;
	else if (g_ascii_strcasecmp(t, "border-width") == 0)
		result = DTK_CSS_TRANSITION_BORDER_WIDTH;
	else if (g_ascii_strcasecmp(t, "border-radius") == 0)
		result = DTK_CSS_TRANSITION_BORDER_RADIUS;
	else if (g_ascii_strcasecmp(t, "outline-color") == 0)
		result = DTK_CSS_TRANSITION_OUTLINE_COLOR;
	else if (g_ascii_strcasecmp(t, "outline-width") == 0)
		result = DTK_CSS_TRANSITION_OUTLINE_WIDTH;
	else if (g_ascii_strcasecmp(t, "outline-offset") == 0)
		result = DTK_CSS_TRANSITION_OUTLINE_OFFSET;
	g_free(t);
	return result;
}

static void css_transition_default_spec(DtkCssTransitionSpec *spec)
{
	spec->property = DTK_CSS_TRANSITION_ALL;
	spec->duration_ms = 0;
	spec->delay_ms = 0;
	spec->x1 = 0.25f;
	spec->y1 = 0.1f;
	spec->x2 = 0.25f;
	spec->y2 = 1.0f;
}

static void css_transition_ensure_entries(DtkCssStyle *style, guint n)
{
	if (n > 8)
		n = 8;
	while (style->n_transitions < n) {
		css_transition_default_spec(&style->transitions[style->n_transitions]);
		style->n_transitions++;
	}
}

static void css_apply_transition_shorthand(DtkCssStyle *style, const char *value)
{
	char *trimmed = css_trim_dup(value);
	if (g_ascii_strcasecmp(trimmed, "none") == 0 || trimmed[0] == '\0') {
		g_free(trimmed);
		style->n_transitions = 0;
		return;
	}
	g_free(trimmed);
	GPtrArray *items = css_split_top_level(value, ',');
	style->n_transitions = 0;
	for (guint i = 0; i < items->len && style->n_transitions < 8; i++) {
		const char *item = g_ptr_array_index(items, i);
		if (!*item)
			continue;
		DtkCssTransitionSpec spec;
		css_transition_default_spec(&spec);
		gboolean is_none = FALSE;
		GPtrArray *tokens = css_tokenize_top_level(item);
		gboolean have_duration = FALSE;
		for (guint t = 0; t < tokens->len; t++) {
			const char *tok = g_ptr_array_index(tokens, t);
			guint32 ms = 0;
			float x1, y1, x2, y2;
			if (css_parse_time(tok, &ms)) {
				if (!have_duration) {
					spec.duration_ms = ms;
					have_duration = TRUE;
				} else {
					spec.delay_ms = ms;
				}
				continue;
			}
			if (css_parse_timing(tok, &x1, &y1, &x2, &y2)) {
				spec.x1 = x1; spec.y1 = y1; spec.x2 = x2; spec.y2 = y2;
				continue;
			}
			int prop = css_parse_transition_property(tok);
			if (prop == DTK_CSS_TRANSITION_NONE) {
				is_none = TRUE;
				continue;
			}
			if (prop >= 0) {
				spec.property = (guint8)prop;
				continue;
			}
		}
		g_ptr_array_unref(tokens);
		if (!is_none)
			style->transitions[style->n_transitions++] = spec;
	}
	g_ptr_array_unref(items);
}

static void css_apply_transition_longhand(DtkCssStyle *style, const char *name,
					  const char *value)
{
	GPtrArray *items = css_split_top_level(value, ',');
	if (items->len == 0) {
		g_ptr_array_unref(items);
		return;
	}
	if (strcmp(name, "transition-property") == 0) {
		char *first = css_trim_dup(g_ptr_array_index(items, 0));
		if (g_ascii_strcasecmp(first, "none") == 0) {
			g_free(first);
			style->n_transitions = 0;
			g_ptr_array_unref(items);
			return;
		}
		g_free(first);
		css_transition_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_transitions; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			int prop = css_parse_transition_property(tok);
			if (prop >= 0)
				style->transitions[i].property = (guint8)prop;
		}
	} else if (strcmp(name, "transition-duration") == 0 ||
		   strcmp(name, "transition-delay") == 0) {
		css_transition_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_transitions; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			guint32 ms = 0;
			if (css_parse_time(tok, &ms)) {
				if (strcmp(name, "transition-duration") == 0)
					style->transitions[i].duration_ms = ms;
				else
					style->transitions[i].delay_ms = ms;
			}
		}
	} else if (strcmp(name, "transition-timing-function") == 0) {
		css_transition_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_transitions; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			float x1, y1, x2, y2;
			if (css_parse_timing(tok, &x1, &y1, &x2, &y2)) {
				style->transitions[i].x1 = x1;
				style->transitions[i].y1 = y1;
				style->transitions[i].x2 = x2;
				style->transitions[i].y2 = y2;
			}
		}
	}
	g_ptr_array_unref(items);
}

/* ------------------------------------------------------------------ */
/* CSS animation parsing helpers (@keyframes/animations)               */
/* ------------------------------------------------------------------ */

static void css_animation_default_spec(DtkCssAnimationSpec *spec)
{
	memset(spec, 0, sizeof(*spec));
	spec->duration_ms = 0;
	spec->delay_ms = 0;
	spec->x1 = 0.25f;
	spec->y1 = 0.1f;
	spec->x2 = 0.25f;
	spec->y2 = 1.0f;
	spec->iteration_count = 1.0;
	spec->direction = DTK_CSS_ANIM_DIRECTION_NORMAL;
	spec->fill_mode = DTK_CSS_ANIM_FILL_NONE;
	spec->play_state = DTK_CSS_ANIM_PLAY_RUNNING;
}

static void css_animation_ensure_entries(DtkCssStyle *style, guint n)
{
	if (n > DTK_CSS_MAX_ANIMATIONS)
		n = DTK_CSS_MAX_ANIMATIONS;
	while (style->n_animations < n) {
		css_animation_default_spec(&style->animations[style->n_animations]);
		style->n_animations++;
	}
}

/* Returns 1 for a valid custom ident, 0 for `none`, -1 for invalid. */
static int css_parse_animation_name_token(const char *token, char *out, gsize out_size)
{
	char *t = css_trim_dup(token);
	if (!*t) {
		g_free(t);
		return -1;
	}
	if (g_ascii_strcasecmp(t, "none") == 0) {
		out[0] = '\0';
		g_free(t);
		return 0;
	}
	if (g_ascii_strcasecmp(t, "initial") == 0 ||
	    g_ascii_strcasecmp(t, "inherit") == 0 ||
	    g_ascii_strcasecmp(t, "unset") == 0) {
		g_free(t);
		return 0;
	}
	char c = t[0];
	if (!(g_ascii_isalpha(c) || c == '_' || c == '-' || (unsigned char)c >= 0x80)) {
		g_free(t);
		return -1;
	}
	for (const char *q = t; *q; q++) {
		char ch = *q;
		if (!(g_ascii_isalnum(ch) || ch == '_' || ch == '-' ||
		      (unsigned char)ch >= 0x80)) {
			g_free(t);
			return -1;
		}
	}
	gsize len = strlen(t);
	if (len + 1 > out_size) {
		g_free(t);
		return -1;
	}
	memcpy(out, t, len + 1);
	g_free(t);
	return 1;
}

static gboolean css_parse_animation_float(const char *token, double *out)
{
	char *t = css_trim_dup(token);
	if (!*t) {
		g_free(t);
		return FALSE;
	}
	char *end = NULL;
	double v = g_ascii_strtod(t, &end);
	gboolean ok = end && end != t && *end == '\0' && isfinite(v);
	g_free(t);
	if (ok && out)
		*out = v;
	return ok;
}

static void css_apply_animation_shorthand(DtkCssStyle *style, const char *value)
{
	char *trimmed = css_trim_dup(value);
	if (g_ascii_strcasecmp(trimmed, "none") == 0 || trimmed[0] == '\0') {
		g_free(trimmed);
		style->n_animations = 0;
		return;
	}
	g_free(trimmed);
	GPtrArray *items = css_split_top_level(value, ',');
	style->n_animations = 0;
	for (guint i = 0; i < items->len && style->n_animations < DTK_CSS_MAX_ANIMATIONS; i++) {
		const char *item = g_ptr_array_index(items, i);
		if (!*item)
			continue;
		DtkCssAnimationSpec spec;
		css_animation_default_spec(&spec);
		GPtrArray *tokens = css_tokenize_top_level(item);
		gboolean have_duration = FALSE;
		gboolean have_name = FALSE;
		gboolean have_iter = FALSE;
		gboolean have_direction = FALSE;
		gboolean have_fill = FALSE;
		gboolean have_play = FALSE;
		for (guint t = 0; t < tokens->len; t++) {
			const char *tok = g_ptr_array_index(tokens, t);
			guint32 ms = 0;
			float x1, y1, x2, y2;
			if (css_parse_time(tok, &ms)) {
				if (!have_duration) {
					spec.duration_ms = ms;
					have_duration = TRUE;
				} else {
					spec.delay_ms = ms;
				}
				continue;
			}
			if (css_parse_timing(tok, &x1, &y1, &x2, &y2)) {
				spec.x1 = x1; spec.y1 = y1; spec.x2 = x2; spec.y2 = y2;
				continue;
			}
			if (!have_iter && g_ascii_strcasecmp(tok, "infinite") == 0) {
				spec.infinite = TRUE;
				spec.iteration_count = 1.0;
				have_iter = TRUE;
				continue;
			}
			if (!have_iter) {
				double num = 0.0;
				if (css_parse_animation_float(tok, &num) && num >= 0.0) {
					spec.iteration_count = num;
					spec.infinite = FALSE;
					have_iter = TRUE;
					continue;
				}
			}
			if (!have_direction && g_ascii_strcasecmp(tok, "normal") == 0) {
				spec.direction = DTK_CSS_ANIM_DIRECTION_NORMAL;
				have_direction = TRUE;
				continue;
			}
			if (!have_direction && g_ascii_strcasecmp(tok, "reverse") == 0) {
				spec.direction = DTK_CSS_ANIM_DIRECTION_REVERSE;
				have_direction = TRUE;
				continue;
			}
			if (!have_direction && g_ascii_strcasecmp(tok, "alternate") == 0) {
				spec.direction = DTK_CSS_ANIM_DIRECTION_ALTERNATE;
				have_direction = TRUE;
				continue;
			}
			if (!have_direction &&
			    g_ascii_strcasecmp(tok, "alternate-reverse") == 0) {
				spec.direction = DTK_CSS_ANIM_DIRECTION_ALTERNATE_REVERSE;
				have_direction = TRUE;
				continue;
			}
			if (!have_fill && g_ascii_strcasecmp(tok, "forwards") == 0) {
				spec.fill_mode = DTK_CSS_ANIM_FILL_FORWARDS;
				have_fill = TRUE;
				continue;
			}
			if (!have_fill && g_ascii_strcasecmp(tok, "backwards") == 0) {
				spec.fill_mode = DTK_CSS_ANIM_FILL_BACKWARDS;
				have_fill = TRUE;
				continue;
			}
			if (!have_fill && g_ascii_strcasecmp(tok, "both") == 0) {
				spec.fill_mode = DTK_CSS_ANIM_FILL_BOTH;
				have_fill = TRUE;
				continue;
			}
			if (!have_play && g_ascii_strcasecmp(tok, "running") == 0) {
				spec.play_state = DTK_CSS_ANIM_PLAY_RUNNING;
				have_play = TRUE;
				continue;
			}
			if (!have_play && g_ascii_strcasecmp(tok, "paused") == 0) {
				spec.play_state = DTK_CSS_ANIM_PLAY_PAUSED;
				have_play = TRUE;
				continue;
			}
			if (!have_fill && g_ascii_strcasecmp(tok, "none") == 0 &&
			    have_name) {
				spec.fill_mode = DTK_CSS_ANIM_FILL_NONE;
				have_fill = TRUE;
				continue;
			}
			if (!have_name) {
				char name[DTK_CSS_ANIM_NAME_MAX];
				int r = css_parse_animation_name_token(tok, name, sizeof(name));
				if (r >= 0) {
					memcpy(spec.name, name, sizeof(spec.name));
					have_name = TRUE;
					continue;
				}
			}
		}
		g_ptr_array_unref(tokens);
		if (spec.name[0] != '\0')
			style->animations[style->n_animations++] = spec;
	}
	g_ptr_array_unref(items);
}

static void css_apply_animation_longhand(DtkCssStyle *style, const char *name,
					 const char *value)
{
	GPtrArray *items = css_split_top_level(value, ',');
	if (items->len == 0) {
		g_ptr_array_unref(items);
		return;
	}
	if (strcmp(name, "animation-name") == 0) {
		char *first = css_trim_dup(g_ptr_array_index(items, 0));
		if (g_ascii_strcasecmp(first, "none") == 0 && items->len == 1) {
			g_free(first);
			style->n_animations = 0;
			g_ptr_array_unref(items);
			return;
		}
		g_free(first);
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			char tmp[DTK_CSS_ANIM_NAME_MAX];
			int r = css_parse_animation_name_token(tok, tmp, sizeof(tmp));
			if (r >= 0) {
				memcpy(style->animations[i].name, tmp, sizeof(tmp));
			}
		}
		/* Drop trailing entries with empty names only when all are empty. */
		gboolean any = FALSE;
		for (guint i = 0; i < style->n_animations; i++) {
			if (style->animations[i].name[0] != '\0') {
				any = TRUE;
				break;
			}
		}
		if (!any)
			style->n_animations = 0;
	} else if (strcmp(name, "animation-duration") == 0 ||
		   strcmp(name, "animation-delay") == 0) {
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			guint32 ms = 0;
			if (css_parse_time(tok, &ms)) {
				if (strcmp(name, "animation-duration") == 0)
					style->animations[i].duration_ms = ms;
				else
					style->animations[i].delay_ms = ms;
			}
		}
	} else if (strcmp(name, "animation-timing-function") == 0) {
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			float x1, y1, x2, y2;
			if (css_parse_timing(tok, &x1, &y1, &x2, &y2)) {
				style->animations[i].x1 = x1;
				style->animations[i].y1 = y1;
				style->animations[i].x2 = x2;
				style->animations[i].y2 = y2;
			}
		}
	} else if (strcmp(name, "animation-iteration-count") == 0) {
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			if (g_ascii_strcasecmp(tok, "infinite") == 0) {
				style->animations[i].infinite = TRUE;
				style->animations[i].iteration_count = 1.0;
			} else {
				double num = 0.0;
				if (css_parse_animation_float(tok, &num) && num >= 0.0) {
					style->animations[i].iteration_count = num;
					style->animations[i].infinite = FALSE;
				}
			}
		}
	} else if (strcmp(name, "animation-direction") == 0) {
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			if (g_ascii_strcasecmp(tok, "normal") == 0)
				style->animations[i].direction = DTK_CSS_ANIM_DIRECTION_NORMAL;
			else if (g_ascii_strcasecmp(tok, "reverse") == 0)
				style->animations[i].direction = DTK_CSS_ANIM_DIRECTION_REVERSE;
			else if (g_ascii_strcasecmp(tok, "alternate") == 0)
				style->animations[i].direction =
					DTK_CSS_ANIM_DIRECTION_ALTERNATE;
			else if (g_ascii_strcasecmp(tok, "alternate-reverse") == 0)
				style->animations[i].direction =
					DTK_CSS_ANIM_DIRECTION_ALTERNATE_REVERSE;
		}
	} else if (strcmp(name, "animation-fill-mode") == 0) {
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			if (g_ascii_strcasecmp(tok, "none") == 0)
				style->animations[i].fill_mode = DTK_CSS_ANIM_FILL_NONE;
			else if (g_ascii_strcasecmp(tok, "forwards") == 0)
				style->animations[i].fill_mode = DTK_CSS_ANIM_FILL_FORWARDS;
			else if (g_ascii_strcasecmp(tok, "backwards") == 0)
				style->animations[i].fill_mode = DTK_CSS_ANIM_FILL_BACKWARDS;
			else if (g_ascii_strcasecmp(tok, "both") == 0)
				style->animations[i].fill_mode = DTK_CSS_ANIM_FILL_BOTH;
		}
	} else if (strcmp(name, "animation-play-state") == 0) {
		css_animation_ensure_entries(style, items->len);
		for (guint i = 0; i < style->n_animations; i++) {
			const char *tok = g_ptr_array_index(items, i % items->len);
			if (g_ascii_strcasecmp(tok, "running") == 0)
				style->animations[i].play_state = DTK_CSS_ANIM_PLAY_RUNNING;
			else if (g_ascii_strcasecmp(tok, "paused") == 0)
				style->animations[i].play_state = DTK_CSS_ANIM_PLAY_PAUSED;
		}
	}
	g_ptr_array_unref(items);
}

static void css_animation_reset_longhand(DtkCssStyle *style, const char *name)
{
	if (strcmp(name, "animation-name") == 0) {
		style->n_animations = 0;
		return;
	}
	for (guint i = 0; i < style->n_animations; i++) {
		DtkCssAnimationSpec *spec = &style->animations[i];
		if (strcmp(name, "animation-duration") == 0)
			spec->duration_ms = 0;
		else if (strcmp(name, "animation-delay") == 0)
			spec->delay_ms = 0;
		else if (strcmp(name, "animation-timing-function") == 0) {
			spec->x1 = 0.25f;
			spec->y1 = 0.1f;
			spec->x2 = 0.25f;
			spec->y2 = 1.0f;
		} else if (strcmp(name, "animation-iteration-count") == 0) {
			spec->iteration_count = 1.0;
			spec->infinite = FALSE;
		} else if (strcmp(name, "animation-direction") == 0)
			spec->direction = DTK_CSS_ANIM_DIRECTION_NORMAL;
		else if (strcmp(name, "animation-fill-mode") == 0)
			spec->fill_mode = DTK_CSS_ANIM_FILL_NONE;
		else if (strcmp(name, "animation-play-state") == 0)
			spec->play_state = DTK_CSS_ANIM_PLAY_RUNNING;
	}
}

static void css_apply_box_shadow(DtkCssStyle *style, const char *value)
{
	char *trimmed = css_trim_dup(value);
	if (!trimmed || !*trimmed || g_ascii_strcasecmp(trimmed, "none") == 0) {
		g_free(trimmed);
		style->n_shadows = 0;
		return;
	}
	g_free(trimmed);
	style->n_shadows = 0;
	GPtrArray *items = css_split_top_level(value, ',');
	for (guint i = 0; i < items->len && style->n_shadows < DTK_CSS_MAX_SHADOWS; i++) {
		const char *item = g_ptr_array_index(items, i);
		if (!item || !*item)
			continue;
		GPtrArray *tokens = css_tokenize_top_level(item);
		float lengths[4] = { 0, 0, 0, 0 };
		int n_lengths = 0;
		gboolean inset = FALSE;
		gboolean have_color = FALSE;
		guint32 color = style->color;
		for (guint t = 0; t < tokens->len; t++) {
			const char *tok = g_ptr_array_index(tokens, t);
			if (g_ascii_strcasecmp(tok, "inset") == 0) {
				inset = TRUE;
				continue;
			}
			double len = 0;
			if (n_lengths < 4 && parse_length(tok, &len) && isfinite(len)) {
				lengths[n_lengths++] = (float)len;
				continue;
			}
			guint32 c = 0;
			if (!have_color && parse_color_resolved(tok, &c)) {
				color = c;
				have_color = TRUE;
				continue;
			}
		}
		g_ptr_array_unref(tokens);
		if (n_lengths < 2)
			continue;
		DtkCssShadow *sh = &style->shadows[style->n_shadows++];
		sh->offset_x = lengths[0];
		sh->offset_y = lengths[1];
		sh->blur = lengths[2] > 0.0f ? lengths[2] : 0.0f;
		sh->spread = lengths[3];
		sh->color = color;
		sh->inset = inset;
	}
	g_ptr_array_unref(items);
}

static void css_apply_outline_shorthand(ApplyContext *ctx, const char *value)
{
	GPtrArray *tokens = css_tokenize_top_level(value);
	gboolean set_width = FALSE, set_color = FALSE;
	for (guint i = 0; i < tokens->len; i++) {
		const char *tok = g_ptr_array_index(tokens, i);
		if (g_ascii_strcasecmp(tok, "none") == 0) {
			ctx->style->outline_width = 0;
			ctx->style->outline_color = 0;
			set_width = set_color = TRUE;
			continue;
		}
		if (g_ascii_strcasecmp(tok, "solid") == 0 ||
		    g_ascii_strcasecmp(tok, "dashed") == 0 ||
		    g_ascii_strcasecmp(tok, "dotted") == 0 ||
		    g_ascii_strcasecmp(tok, "double") == 0)
			continue;
		int w = 0;
		if (!set_width && parse_border_width_value(tok, &w)) {
			ctx->style->outline_width = w;
			set_width = TRUE;
			continue;
		}
		guint32 c = 0;
		if (!set_color && parse_border_color_value(tok, &c)) {
			ctx->style->outline_color = c;
			set_color = TRUE;
			continue;
		}
	}
	g_ptr_array_unref(tokens);
}

static gboolean typed_color(const CssTypedValue *tv, guint32 *color)
{
	if (tv && tv->kind == CSS_TV_COLOR) {
		*color = tv->color;
		return TRUE;
	}
	return FALSE;
}

static gboolean typed_number(const CssTypedValue *tv, double *number)
{
	if (tv && tv->kind == CSS_TV_NUMBER) {
		*number = tv->number;
		return TRUE;
	}
	return FALSE;
}

/* Expand numeric em/rem tokens in a resolved text value to px using the
 * current element font size (em) and root widget font size (rem).  This keeps
 * the text provider path consistent with the compiled binary expression
 * evaluator, which resolves the same units at runtime. */
static char *expand_relative_lengths_text(const ApplyContext *ctx, guint16 prop_id,
					  const char *value)
{
	if (!value || (!strstr(value, "em") && !strstr(value, "EM") &&
		       !strstr(value, "Em") && !strstr(value, "rem") &&
		       !strstr(value, "REM") && !strstr(value, "Rem")))
		return NULL;
	GString *out = g_string_new(NULL);
	const char *p = value;
	while (*p) {
		const char *q = p;
		if (*q == '+' || *q == '-')
			q++;
		gboolean digits = FALSE;
		while (g_ascii_isdigit(*q) || *q == '.') {
			if (g_ascii_isdigit(*q))
				digits = TRUE;
			q++;
		}
		gsize unit_len = 0;
		if (digits && g_ascii_strncasecmp(q, "rem", 3) == 0)
			unit_len = 3;
		else if (digits && g_ascii_strncasecmp(q, "em", 2) == 0)
			unit_len = 2;
		if (digits && unit_len > 0 && !is_css_ident_char(q[unit_len])) {
			char *num = g_strndup(p, (gsize)(q - p));
			double v = 0;
			gboolean ok = eval_number(num, &v);
			g_free(num);
			if (ok) {
				double base;
				if (unit_len == 3)
					base = (ctx->parent_style &&
						ctx->parent_style->root_font_size > 0) ?
						       ctx->parent_style->root_font_size : 15;
				else if (prop_id == DTK_CSS_PROP_FONT_SIZE)
					base = ctx->parent_style ? ctx->parent_style->font_size : 15;
				else
					base = ctx->style->font_size > 0 ? ctx->style->font_size : 16;
				g_string_append_printf(out, "%ldpx", lrint(v * base));
				p = q + unit_len;
				continue;
			}
		}
		g_string_append_c(out, *p++);
	}
	return g_string_free(out, FALSE);
}

static void apply_declaration_value_inner(ApplyContext *ctx, guint16 prop_id,
					  const char *name, const char *value,
					  const CssTypedValue *tv)
{
	DtkCssStyle *style = ctx->style;
	const DtkCssStyle *parent = ctx->parent_style;
	ValueKeyword kw = KW_VALUE;
	if (value)
		kw = keyword_of(value);
	else if (tv && tv->kind == CSS_TV_STRING && tv->str)
		kw = keyword_of(tv->str);
	guint32 tc = 0;
	double tn = 0;
	gboolean have_tc = typed_color(tv, &tc);
	gboolean have_tn = typed_number(tv, &tn);

	switch (prop_id) {
	case DTK_CSS_PROP_COLOR:
		if (kw == KW_INHERIT)
			style->color = parent ? parent->color : 0xffffffffu;
		else if (kw == KW_INITIAL)
			style->color = 0xffffffffu;
		else {
			guint32 c = 0;
			if (have_tc || (value && parse_color_resolved(value, &c)))
				style->color = have_tc ? tc : c;
		}
		return;

	case DTK_CSS_PROP_BACKGROUND_COLOR:
		if (kw == KW_INHERIT)
			style->background = parent ? parent->background : 0;
		else if (kw == KW_INITIAL)
			style->background = 0;
		else {
			guint32 c = 0;
			if (have_tc || (value && parse_color_resolved(value, &c)))
				style->background = have_tc ? tc : c;
		}
		return;

	case DTK_CSS_PROP_BACKGROUND:
		if (kw == KW_INHERIT)
			style->background = parent ? parent->background : 0;
		else if (kw == KW_INITIAL)
			style->background = 0;
		else if (have_tc)
			style->background = tc;
		else if (value) {
			guint32 c = 0;
			if (parse_background_shorthand(ctx, value, &c))
				style->background = c;
		}
		return;

	case DTK_CSS_PROP_BACKGROUND_IMAGE:
		if (kw == KW_INHERIT) {
			if (parent) {
				style->bg_image_kind = parent->bg_image_kind;
				style->bg_image_start = parent->bg_image_start;
				style->bg_image_end = parent->bg_image_end;
				style->bg_image_start_pos = parent->bg_image_start_pos;
				style->bg_image_end_pos = parent->bg_image_end_pos;
				style->bg_image_start_abs = parent->bg_image_start_abs;
				style->bg_image_end_abs = parent->bg_image_end_abs;
			}
		} else if (kw == KW_INITIAL) {
			style->bg_image_kind = 0;
			style->bg_image_start = style->bg_image_end = 0;
		} else if (value && !apply_background_image_value(style, value)) {
			g_debug("dtk css: background-image '%s' ignored", value);
		}
		return;

	case DTK_CSS_PROP_BORDER_COLOR: {
		if (kw == KW_INHERIT) {
			guint32 temp[4] = { 0, 0, 0, 0 };
			if (parent) {
				temp[0] = dtk_css_border_top_color(parent);
				temp[1] = dtk_css_border_right_color(parent);
				temp[2] = dtk_css_border_bottom_color(parent);
				temp[3] = dtk_css_border_left_color(parent);
			}
			style->border_color = temp[0];
			for (int i = 0; i < 4; i++)
				css_style_set_border_side(style, i,
							  i == 0 ? dtk_css_border_top(style) :
							  i == 1 ? dtk_css_border_right(style) :
							  i == 2 ? dtk_css_border_bottom(style) :
								   dtk_css_border_left(style),
							  temp[i]);
		} else if (kw == KW_INITIAL) {
			int lw = dtk_css_border_left(style);
			int rw = dtk_css_border_right(style);
			int tw = dtk_css_border_top(style);
			int bw2 = dtk_css_border_bottom(style);
			style->border_color = 0;
			css_style_set_border_side(style, 0, tw, 0);
			css_style_set_border_side(style, 1, rw, 0);
			css_style_set_border_side(style, 2, bw2, 0);
			css_style_set_border_side(style, 3, lw, 0);
		} else {
			guint32 cols[4];
			gboolean ok = FALSE;
			if (have_tc) {
				cols[0] = cols[1] = cols[2] = cols[3] = tc;
				ok = TRUE;
			} else if (value) {
				ok = parse_border_color_list4(value, cols);
			}
			if (ok) {
				guint32 widths[4] = {
					(guint32)dtk_css_border_top(style),
					(guint32)dtk_css_border_right(style),
					(guint32)dtk_css_border_bottom(style),
					(guint32)dtk_css_border_left(style)
				};
				style->border_color = cols[0];
				for (int i = 0; i < 4; i++)
					css_style_set_border_side(style, i, (int)widths[i],
								  cols[i]);
			}
		}
		return;
	}

	case DTK_CSS_PROP_BORDER_WIDTH: {
		if (kw == KW_INHERIT) {
			int temp[4] = { 0, 0, 0, 0 };
			if (parent) {
				temp[0] = dtk_css_border_top(parent);
				temp[1] = dtk_css_border_right(parent);
				temp[2] = dtk_css_border_bottom(parent);
				temp[3] = dtk_css_border_left(parent);
			}
			style->border_width = temp[0];
			for (int i = 0; i < 4; i++)
				css_style_set_border_side(style, i, temp[i],
							  i == 0 ? dtk_css_border_top_color(style) :
							  i == 1 ? dtk_css_border_right_color(style) :
							  i == 2 ? dtk_css_border_bottom_color(style) :
								   dtk_css_border_left_color(style));
		} else if (kw == KW_INITIAL) {
			css_style_set_border_all(style, 0, 0);
		} else {
			int widths[4];
			gboolean ok = FALSE;
			if (have_tn) {
				int v = tn < 0 ? 0 : (int)lrint(tn);
				widths[0] = widths[1] = widths[2] = widths[3] = v;
				ok = TRUE;
			} else if (value) {
				ok = parse_length_list4(value, widths, FALSE);
			}
			if (ok) {
				guint32 cols[4] = {
					dtk_css_border_top_color(style),
					dtk_css_border_right_color(style),
					dtk_css_border_bottom_color(style),
					dtk_css_border_left_color(style)
				};
				style->border_width = widths[0];
				for (int i = 0; i < 4; i++)
					css_style_set_border_side(style, i, widths[i],
								  cols[i]);
			}
		}
		return;
	}

	case DTK_CSS_PROP_BORDER_STYLE: {
		if (kw == KW_INHERIT) {
			ctx->border_style_none = parent ? parent->border_width <= 0 : FALSE;
		} else if (kw == KW_INITIAL) {
			ctx->border_style_none = TRUE;
		} else if (value) {
			gboolean none = FALSE;
			if (parse_border_style_value(value, &none))
				ctx->border_style_none = none;
		}
		return;
	}

	case DTK_CSS_PROP_BORDER:
		if (kw == KW_INHERIT) {
			css_style_set_border_all(style,
						 parent ? dtk_css_border_top(parent) : 0,
						 parent ? dtk_css_border_top_color(parent) : 0);
			ctx->border_style_none = FALSE;
		} else if (kw == KW_INITIAL) {
			css_style_set_border_all(style, 0, 0);
			ctx->border_style_none = TRUE;
		} else if (value) {
			guint32 c = 0;
			if (parse_border_shorthand(ctx, value, &c))
				style->border_color = c;
		}
		return;

	case DTK_CSS_PROP_BORDER_TOP:
	case DTK_CSS_PROP_BORDER_RIGHT:
	case DTK_CSS_PROP_BORDER_BOTTOM:
	case DTK_CSS_PROP_BORDER_LEFT: {
		int si = (int)prop_id - (int)DTK_CSS_PROP_BORDER_TOP;
		int sw = 0;
		guint32 sc = 0;
		gboolean sn = FALSE;
		if (kw == KW_INHERIT && parent) {
			sw = si == 0 ? dtk_css_border_top(parent) :
			     si == 1 ? dtk_css_border_right(parent) :
			     si == 2 ? dtk_css_border_bottom(parent) :
				       dtk_css_border_left(parent);
			sc = si == 0 ? dtk_css_border_top_color(parent) :
			     si == 1 ? dtk_css_border_right_color(parent) :
			     si == 2 ? dtk_css_border_bottom_color(parent) :
				       dtk_css_border_left_color(parent);
			css_style_set_border_side(style, si, sw, sc);
		} else if (kw == KW_INITIAL) {
			css_style_set_border_side(style, si, 0, 0);
		} else if (value && parse_border_shorthand_vals(ctx, value, &sw, &sc, &sn)) {
			css_style_set_border_side(style, si, sw, sc);
		}
		return;
	}

	case DTK_CSS_PROP_BORDER_TOP_WIDTH:
	case DTK_CSS_PROP_BORDER_RIGHT_WIDTH:
	case DTK_CSS_PROP_BORDER_BOTTOM_WIDTH:
	case DTK_CSS_PROP_BORDER_LEFT_WIDTH: {
		int si = (int)prop_id - (int)DTK_CSS_PROP_BORDER_TOP_WIDTH;
		if (kw == KW_INHERIT && parent) {
			int sw = si == 0 ? dtk_css_border_top(parent) :
				 si == 2 ? dtk_css_border_bottom(parent) :
				 si == 1 ? dtk_css_border_right(parent) :
					   dtk_css_border_left(parent);
			css_style_set_border_side(style, si, sw,
						  si == 0 ? dtk_css_border_top_color(style) :
						  si == 1 ? dtk_css_border_right_color(style) :
						  si == 2 ? dtk_css_border_bottom_color(style) :
							   dtk_css_border_left_color(style));
		} else if (kw == KW_INITIAL) {
			css_style_set_border_side(style, si, 0,
						  si == 0 ? dtk_css_border_top_color(style) :
						  si == 1 ? dtk_css_border_right_color(style) :
						  si == 2 ? dtk_css_border_bottom_color(style) :
							   dtk_css_border_left_color(style));
		} else {
			int sw = 0;
			gboolean ok = FALSE;
			if (have_tn) {
				sw = tn < 0 ? 0 : (int)lrint(tn);
				ok = TRUE;
			} else if (value) {
				ok = parse_border_width_value(value, &sw);
			}
			if (ok)
				css_style_set_border_side(style, si, sw,
							  si == 0 ? dtk_css_border_top_color(style) :
							  si == 1 ? dtk_css_border_right_color(style) :
							  si == 2 ? dtk_css_border_bottom_color(style) :
								   dtk_css_border_left_color(style));
		}
		return;
	}

	case DTK_CSS_PROP_BORDER_TOP_COLOR:
	case DTK_CSS_PROP_BORDER_RIGHT_COLOR:
	case DTK_CSS_PROP_BORDER_BOTTOM_COLOR:
	case DTK_CSS_PROP_BORDER_LEFT_COLOR: {
		int si = (int)prop_id - (int)DTK_CSS_PROP_BORDER_TOP_COLOR;
		guint32 sc = 0;
		if (kw == KW_INHERIT && parent) {
			sc = si == 0 ? dtk_css_border_top_color(parent) :
			     si == 1 ? dtk_css_border_right_color(parent) :
			     si == 2 ? dtk_css_border_bottom_color(parent) :
				       dtk_css_border_left_color(parent);
			css_style_set_border_side(style, si,
						  si == 0 ? dtk_css_border_top(style) :
						  si == 1 ? dtk_css_border_right(style) :
						  si == 2 ? dtk_css_border_bottom(style) :
							   dtk_css_border_left(style),
						  sc);
		} else if (kw == KW_INITIAL) {
			css_style_set_border_side(style, si,
						  si == 0 ? dtk_css_border_top(style) :
						  si == 1 ? dtk_css_border_right(style) :
						  si == 2 ? dtk_css_border_bottom(style) :
							   dtk_css_border_left(style),
						  0);
		} else if (have_tc || (value && parse_border_color_value(value, &sc))) {
			css_style_set_border_side(style, si,
						  si == 0 ? dtk_css_border_top(style) :
						  si == 1 ? dtk_css_border_right(style) :
						  si == 2 ? dtk_css_border_bottom(style) :
							   dtk_css_border_left(style),
						  have_tc ? tc : sc);
		}
		return;
	}

	case DTK_CSS_PROP_BORDER_TOP_STYLE:
	case DTK_CSS_PROP_BORDER_RIGHT_STYLE:
	case DTK_CSS_PROP_BORDER_BOTTOM_STYLE:
	case DTK_CSS_PROP_BORDER_LEFT_STYLE: {
		int si = (int)prop_id - (int)DTK_CSS_PROP_BORDER_TOP_STYLE;
		gboolean none = FALSE;
		if (value && parse_border_style_value(value, &none) && none)
			css_style_set_border_side(style, si, 0, 0);
		return;
	}

	case DTK_CSS_PROP_BORDER_RADIUS:
		if (kw == KW_INHERIT) {
			style->radius = parent ? parent->radius : 0.0f;
			style->radius_tl = parent ? parent->radius_tl : 0.0f;
			style->radius_tr = parent ? parent->radius_tr : 0.0f;
			style->radius_br = parent ? parent->radius_br : 0.0f;
			style->radius_bl = parent ? parent->radius_bl : 0.0f;
			style->radius_set = parent ? parent->radius_set : FALSE;
		} else if (kw == KW_INITIAL) {
			style->radius = 0.0f;
			style->radius_tl = style->radius_tr = style->radius_br =
				style->radius_bl = 0.0f;
			style->radius_set = TRUE;
		} else if (have_tn) {
			float r = tn < 0 ? 0.0f : (float)tn;
			style->radius = r;
			style->radius_tl = style->radius_tr = style->radius_br =
				style->radius_bl = r;
			style->radius_set = TRUE;
		} else if (value) {
			double radii[4];
			if (parse_length_list4_float(value, radii, FALSE)) {
				float maxr = 0.0f;
				for (int i = 0; i < 4; i++)
					if ((float)radii[i] > maxr)
						maxr = (float)radii[i];
				style->radius = maxr;
				style->radius_tl = (float)radii[0];
				style->radius_tr = (float)radii[1];
				style->radius_br = (float)radii[2];
				style->radius_bl = (float)radii[3];
				style->radius_set = TRUE;
			}
		}
		return;

	case DTK_CSS_PROP_BORDER_TOP_LEFT_RADIUS:
	case DTK_CSS_PROP_BORDER_TOP_RIGHT_RADIUS:
	case DTK_CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS:
	case DTK_CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS: {
		int corner = (int)prop_id - (int)DTK_CSS_PROP_BORDER_TOP_LEFT_RADIUS;
		if (kw == KW_INHERIT) {
			float src[4] = { style->radius_tl, style->radius_tr,
					 style->radius_br, style->radius_bl };
			if (parent) {
				src[0] = parent->radius_tl;
				src[1] = parent->radius_tr;
				src[2] = parent->radius_br;
				src[3] = parent->radius_bl;
			}
			style->radius_tl = src[0];
			style->radius_tr = src[1];
			style->radius_br = src[2];
			style->radius_bl = src[3];
			style->radius_set = parent ? parent->radius_set : FALSE;
			css_style_refresh_radius_max(style);
		} else if (kw == KW_INITIAL) {
			css_style_set_corner_radius(style, corner, 0.0f, TRUE);
		} else if (have_tn) {
			css_style_set_corner_radius(style, corner, (float)tn, TRUE);
		} else if (value) {
			float r = 0.0f;
			double v = 0;
			if (parse_length(value, &v)) {
				if (v < 0.0)
					v = 0.0;
				r = (float)v;
				css_style_set_corner_radius(style, corner, r, TRUE);
			} else {
				double list[4];
				if (parse_length_list4_float(value, list, FALSE))
					css_style_set_corner_radius(style, corner,
								    (float)list[0],
								    TRUE);
			}
		}
		return;
	}

	case DTK_CSS_PROP_BORDER_SPACING:
		if (kw == KW_INHERIT) {
			style->border_spacing_x = parent ? parent->border_spacing_x : 0;
			style->border_spacing_y = parent ? parent->border_spacing_y : 0;
		} else if (kw == KW_INITIAL) {
			style->border_spacing_x = 0;
			style->border_spacing_y = 0;
		} else if (have_tn) {
			int s = tn < 0 ? 0 : (int)lrint(tn);
			style->border_spacing_x = s;
			style->border_spacing_y = s;
		} else if (value) {
			int spacing[4];
			if (parse_length_list4(value, spacing, FALSE)) {
				style->border_spacing_x = spacing[0];
				style->border_spacing_y = spacing[1];
			}
		}
		return;

	case DTK_CSS_PROP_PADDING:
		if (kw == KW_INHERIT) {
			if (parent) {
				style->padding_top = parent->padding_top;
				style->padding_right = parent->padding_right;
				style->padding_bottom = parent->padding_bottom;
				style->padding_left = parent->padding_left;
				style->padding_set = parent->padding_set;
			}
		} else if (kw == KW_INITIAL) {
			style->padding_top = style->padding_right = style->padding_bottom =
				style->padding_left = 0;
			style->padding_set = TRUE;
		} else if (have_tn) {
			int v = tn < 0 ? 0 : (int)lrint(tn);
			style->padding_top = style->padding_right = style->padding_bottom =
				style->padding_left = v;
			style->padding_set = TRUE;
		} else if (value) {
			int p[4];
			if (parse_padding_list(value, p, FALSE)) {
				style->padding_top = p[0];
				style->padding_right = p[1];
				style->padding_bottom = p[2];
				style->padding_left = p[3];
				style->padding_set = TRUE;
			}
		}
		return;

	case DTK_CSS_PROP_MARGIN:
		if (kw == KW_INHERIT) {
			if (parent) {
				style->margin_top = parent->margin_top;
				style->margin_right = parent->margin_right;
				style->margin_bottom = parent->margin_bottom;
				style->margin_left = parent->margin_left;
			}
		} else if (kw == KW_INITIAL) {
			style->margin_top = style->margin_right = style->margin_bottom =
				style->margin_left = 0;
		} else if (have_tn) {
			int v = (int)lrint(tn);
			style->margin_top = style->margin_right = style->margin_bottom =
				style->margin_left = v;
		} else if (value) {
			int m[4];
			if (parse_length_list4(value, m, TRUE)) {
				style->margin_top = m[0];
				style->margin_right = m[1];
				style->margin_bottom = m[2];
				style->margin_left = m[3];
			}
		}
		return;

	case DTK_CSS_PROP_PADDING_TOP:
	case DTK_CSS_PROP_PADDING_RIGHT:
	case DTK_CSS_PROP_PADDING_BOTTOM:
	case DTK_CSS_PROP_PADDING_LEFT:
	case DTK_CSS_PROP_MARGIN_TOP:
	case DTK_CSS_PROP_MARGIN_RIGHT:
	case DTK_CSS_PROP_MARGIN_BOTTOM:
	case DTK_CSS_PROP_MARGIN_LEFT: {
		int idx = (int)prop_id - (int)DTK_CSS_PROP_PADDING_TOP;
		int *target = NULL;
		int fallback = 0;
		gboolean inherited = idx < 4;
		gboolean nonnegative = idx < 4;
		switch (idx) {
		case 0: target = &style->padding_top; break;
		case 1: target = &style->padding_right; break;
		case 2: target = &style->padding_bottom; break;
		case 3: target = &style->padding_left; break;
		case 4: target = &style->margin_top; break;
		case 5: target = &style->margin_right; break;
		case 6: target = &style->margin_bottom; break;
		default: target = &style->margin_left; break;
		}
		if (parent) {
			if (idx == 0) fallback = parent->padding_top;
			else if (idx == 1) fallback = parent->padding_right;
			else if (idx == 2) fallback = parent->padding_bottom;
			else if (idx == 3) fallback = parent->padding_left;
			else if (idx == 4) fallback = parent->margin_top;
			else if (idx == 5) fallback = parent->margin_right;
			else if (idx == 6) fallback = parent->margin_bottom;
			else fallback = parent->margin_left;
		}
		if (kw == KW_INHERIT) {
			*target = fallback;
			if (inherited)
				style->padding_set = parent ? parent->padding_set : FALSE;
		} else if (kw == KW_INITIAL) {
			*target = 0;
			if (inherited)
				style->padding_set = TRUE;
		} else if (have_tn) {
			double v = tn;
			if (nonnegative && v < 0)
				v = 0;
			*target = (int)lrint(v);
			if (inherited)
				style->padding_set = TRUE;
		} else if (value) {
			double v = 0;
			if (parse_length(value, &v)) {
				if (nonnegative && v < 0)
					v = 0;
				*target = (int)lrint(v);
				if (inherited)
					style->padding_set = TRUE;
			}
		}
		return;
	}

	case DTK_CSS_PROP_MIN_WIDTH:
	case DTK_CSS_PROP_MIN_HEIGHT: {
		int *target = prop_id == DTK_CSS_PROP_MIN_WIDTH ? &style->min_width :
								 &style->min_height;
		if (kw == KW_INHERIT) {
			*target = parent ? (prop_id == DTK_CSS_PROP_MIN_WIDTH ?
						   parent->min_width : parent->min_height) : 0;
		} else if (kw == KW_INITIAL) {
			*target = 0;
		} else if (have_tn) {
			double v = tn < 0 ? 0 : tn;
			*target = (int)lrint(v);
		} else if (value) {
			double v = 0;
			if (parse_length(value, &v)) {
				if (v < 0)
					v = 0;
				*target = (int)lrint(v);
			}
		}
		return;
	}

	case DTK_CSS_PROP_OPACITY:
		if (kw == KW_INHERIT) {
			style->opacity = parent ? parent->opacity : 1.0f;
		} else if (kw == KW_INITIAL) {
			style->opacity = 1.0f;
		} else {
			double v = 0;
			if ((have_tn || (value && parse_number_percent(value, &v)))) {
				if (have_tn)
					v = tn;
				if (v < 0.0)
					v = 0.0;
				if (v > 1.0)
					v = 1.0;
				style->opacity = (float)v;
			}
		}
		return;

	case DTK_CSS_PROP_TRANSFORM:
		style->transform_scale_x = 1.0f;
		style->transform_scale_y = 1.0f;
		if (kw == KW_INHERIT) {
			style->transform_scale_x = parent ? parent->transform_scale_x : 1.0f;
			style->transform_scale_y = parent ? parent->transform_scale_y : 1.0f;
		} else if (kw == KW_INITIAL) {
			style->transform_scale_x = 1.0f;
			style->transform_scale_y = 1.0f;
		} else if (value) {
			char *trimmed = trim_copy(value);
			const char *arg = NULL;
			float *target = NULL;
			if (g_ascii_strncasecmp(trimmed, "scaley(", 7) == 0) {
				arg = trimmed + 7;
				target = &style->transform_scale_y;
			} else if (g_ascii_strncasecmp(trimmed, "scalex(", 7) == 0) {
				arg = trimmed + 7;
				target = &style->transform_scale_x;
			}
			if (arg) {
				gsize len = strlen(arg);
				if (len > 0 && arg[len - 1] == ')') {
					char *inner = g_strndup(arg, len - 1);
					double v = 0;
					if (eval_number(inner, &v))
						*target = (float)v;
					g_free(inner);
				}
			} else if (g_ascii_strncasecmp(trimmed, "scale(", 6) == 0) {
				gsize len = strlen(trimmed);
				if (len > 7 && trimmed[len - 1] == ')') {
					char *inner = g_strndup(trimmed + 6, len - 7);
					char **parts = g_strsplit_set(inner, ", ", -1);
					double sx = 0, sy = 0;
					guint n = 0;
					for (guint i = 0; parts[i] && n < 2; i++) {
						if (!*parts[i])
							continue;
						double v = 0;
						if (!eval_number(parts[i], &v))
							break;
						if (n == 0)
							sx = v;
						else
							sy = v;
						n++;
					}
					if (n >= 1) {
						if (n == 1)
							sy = sx;
						style->transform_scale_x = (float)sx;
						style->transform_scale_y = (float)sy;
					}
					g_strfreev(parts);
					g_free(inner);
				}
			}
			g_free(trimmed);
		}
		return;

	case DTK_CSS_PROP_FONT_SIZE:
		if (kw == KW_INHERIT) {
			style->font_size = parent ? parent->font_size : 15;
		} else if (kw == KW_INITIAL) {
			style->font_size = 15;
		} else if (have_tn) {
			if (tn > 0.0)
				style->font_size = (int)lrint(tn);
		} else if (value) {
			char *trimmed = trim_copy(value);
			gsize len = strlen(trimmed);
			double base = parent ? parent->font_size : 15;
			double root_fs = parent && parent->root_font_size > 0 ?
						 parent->root_font_size : 15;
			double v = 0;
			gboolean ok = FALSE;
			if (len > 3 && g_ascii_strcasecmp(trimmed + len - 3, "rem") == 0) {
				trimmed[len - 3] = '\0';
				if (eval_number(trimmed, &v))
					ok = TRUE;
				v *= root_fs;
			} else if (len > 2 && g_ascii_strcasecmp(trimmed + len - 2, "em") == 0) {
				trimmed[len - 2] = '\0';
				if (eval_number(trimmed, &v))
					ok = TRUE;
				v *= base;
			} else if (len > 0 && trimmed[len - 1] == '%') {
				trimmed[len - 1] = '\0';
				if (eval_number(trimmed, &v))
					ok = TRUE;
				v = v / 100.0 * base;
			} else if (parse_length(trimmed, &v)) {
				ok = TRUE;
			}
			g_free(trimmed);
			if (ok && v > 0.0)
				style->font_size = (int)lrint(v);
		}
		return;

	case DTK_CSS_PROP_GTK_ICON_SIZE:
		if (kw == KW_INHERIT) {
			style->icon_size = parent ? parent->icon_size : 16;
		} else if (kw == KW_INITIAL) {
			style->icon_size = 16;
		} else if (have_tn) {
			int px = (int)lrint(tn);
			if (px < 1)
				px = 0;
			if (px > 4096)
				px = 4096;
			if (px > 0)
				style->icon_size = px;
		} else if (value) {
			int px = parse_icon_size_value(value, style->font_size);
			if (px > 0)
				style->icon_size = px;
		}
		return;

	case DTK_CSS_PROP_FONT_WEIGHT:
		if (kw == KW_INHERIT) {
			style->font_weight = parent ? parent->font_weight : 400;
		} else if (kw == KW_INITIAL) {
			style->font_weight = 400;
		} else if (have_tn) {
			int w = (int)lrint(tn <= 1.0 ? tn * 1000.0 : tn);
			if (w < 1)
				w = 1;
			if (w > 1000)
				w = 1000;
			style->font_weight = w;
		} else if (value) {
			int w = 400;
			if (parse_font_weight_value(value, &w))
				style->font_weight = w;
		}
		return;

	case DTK_CSS_PROP_FONT_STYLE:
		if (kw == KW_INHERIT)
			style->font_italic = parent ? parent->font_italic : FALSE;
		else if (kw == KW_INITIAL)
			style->font_italic = FALSE;
		else if (value && (g_ascii_strcasecmp(value, "italic") == 0 ||
				   g_ascii_strcasecmp(value, "oblique") == 0))
			style->font_italic = TRUE;
		else if (value && g_ascii_strcasecmp(value, "normal") == 0)
			style->font_italic = FALSE;
		return;

	case DTK_CSS_PROP_FONT_FAMILY:
		if (kw == KW_INHERIT) {
			g_free(*ctx->font_family);
			*ctx->font_family = ctx->parent_font_family ?
						    g_strdup(ctx->parent_font_family) : NULL;
		} else if (kw == KW_INITIAL) {
			g_free(*ctx->font_family);
			*ctx->font_family = NULL;
		} else if (value || (tv && tv->kind == CSS_TV_STRING && tv->str)) {
			g_free(*ctx->font_family);
			*ctx->font_family = g_strdup(value ? value : tv->str);
		}
		return;

	case DTK_CSS_PROP_FONT:
		if (kw == KW_INHERIT) {
			if (parent) {
				style->font_size = parent->font_size;
				style->font_weight = parent->font_weight;
				style->font_italic = parent->font_italic;
			}
			g_free(*ctx->font_family);
			*ctx->font_family = ctx->parent_font_family ?
						    g_strdup(ctx->parent_font_family) : NULL;
		} else if (kw == KW_INITIAL) {
			style->font_size = 15;
			style->font_weight = 400;
			style->font_italic = FALSE;
			g_free(*ctx->font_family);
			*ctx->font_family = NULL;
		} else if (value) {
			parse_font_shorthand(ctx, value);
		}
		return;

	case DTK_CSS_PROP_OUTLINE_COLOR: {
		guint32 c = 0;
		if (have_tc || (value && parse_border_color_value(value, &c)))
			style->outline_color = have_tc ? tc : c;
		return;
	}

	case DTK_CSS_PROP_OUTLINE_WIDTH: {
		int w = 0;
		if (have_tn) {
			w = tn < 0 ? 0 : (int)lrint(tn);
			style->outline_width = w;
		} else if (value && parse_border_width_value(value, &w)) {
			style->outline_width = w;
		}
		return;
	}

	case DTK_CSS_PROP_OUTLINE_OFFSET:
		if (have_tn) {
			style->outline_offset = (int)lrint(tn);
		} else if (value) {
			double v = 0;
			if (parse_length(value, &v))
				style->outline_offset = (int)lrint(v);
		}
		return;

	case DTK_CSS_PROP_OUTLINE:
		if (kw == KW_INITIAL) {
			style->outline_width = 0;
			style->outline_color = 0;
			style->outline_offset = 0;
		} else if (kw != KW_INHERIT && value) {
			css_apply_outline_shorthand(ctx, value);
		}
		return;

	case DTK_CSS_PROP_BOX_SHADOW:
		if (kw == KW_INITIAL) {
			style->n_shadows = 0;
		} else if (kw != KW_INHERIT && value) {
			css_apply_box_shadow(style, value);
		}
		return;

	case DTK_CSS_PROP_TRANSITION:
		if (kw == KW_INITIAL || kw == KW_INHERIT)
			style->n_transitions = 0;
		else if (value)
			css_apply_transition_shorthand(style, value);
		return;

	case DTK_CSS_PROP_TRANSITION_PROPERTY:
	case DTK_CSS_PROP_TRANSITION_DURATION:
	case DTK_CSS_PROP_TRANSITION_DELAY:
	case DTK_CSS_PROP_TRANSITION_TIMING_FUNCTION:
		if (kw == KW_INITIAL || kw == KW_INHERIT)
			style->n_transitions = 0;
		else if (value)
			css_apply_transition_longhand(style, name, value);
		return;

	case DTK_CSS_PROP_ANIMATION:
		if (kw == KW_INITIAL || kw == KW_INHERIT)
			style->n_animations = 0;
		else if (value)
			css_apply_animation_shorthand(style, value);
		return;

	case DTK_CSS_PROP_ANIMATION_NAME:
	case DTK_CSS_PROP_ANIMATION_DURATION:
	case DTK_CSS_PROP_ANIMATION_DELAY:
	case DTK_CSS_PROP_ANIMATION_TIMING_FUNCTION:
	case DTK_CSS_PROP_ANIMATION_ITERATION_COUNT:
	case DTK_CSS_PROP_ANIMATION_DIRECTION:
	case DTK_CSS_PROP_ANIMATION_FILL_MODE:
	case DTK_CSS_PROP_ANIMATION_PLAY_STATE:
		if (kw == KW_INITIAL || kw == KW_INHERIT)
			css_animation_reset_longhand(style, name);
		else if (value)
			css_apply_animation_longhand(style, name, value);
		return;

	default:
		/* Unknown properties are ignored (CSS-compatible forward compatibility). */
		return;
	}
}

static gboolean text_value_needs_resolution(const char *raw, gboolean replace_current)
{
	if (!raw)
		return FALSE;
	for (const char *p = raw; *p; p++) {
		if (*p == '@')
			return TRUE;
		if (*p == 'v' && strncmp(p, "var(", 4) == 0)
			return TRUE;
		if (replace_current && (*p == 'c' || *p == 'C') &&
		    g_ascii_strncasecmp(p, "currentcolor", 12) == 0)
			return TRUE;
	}
	return FALSE;
}

static void apply_declaration_value(ApplyContext *ctx, guint16 prop_id,
				    const char *name, const char *value,
				    const CssTypedValue *tv)
{
	char *expanded = value ? expand_relative_lengths_text(ctx, prop_id, value) : NULL;
	apply_declaration_value_inner(ctx, prop_id, name, expanded ? expanded : value, tv);
	g_free(expanded);
}

/* Apply a text value after var()/@define-color/currentColor resolution. */
static void apply_text_declaration(ApplyContext *ctx, GtkWidget *widget,
				   guint16 prop_id, const char *name,
				   const char *raw, gboolean replace_current)
{
	if (!raw)
		return;
	gsize raw_len = strlen(raw);
	if (raw_len == 0)
		return;
	if (!text_value_needs_resolution(raw, replace_current) &&
	    !g_ascii_isspace(raw[0]) && !g_ascii_isspace(raw[raw_len - 1])) {
		/* Fast path: plain text needs no var/@/currentColor rewrite or
		 * trimming, so apply it directly without GString allocations. */
		apply_declaration_value(ctx, prop_id, name, raw, NULL);
		return;
	}
	GString *resolved = g_string_new(NULL);
	if (!resolve_value_text(widget, raw, resolved, 0)) {
		g_string_free(resolved, TRUE);
		return;
	}
	char *trimmed_raw = trim_copy(resolved->str);
	g_string_free(resolved, TRUE);
	char *trimmed = replace_current ?
		resolve_current_color_in_text(trimmed_raw, ctx->style->color) :
		g_strdup(trimmed_raw);
	g_free(trimmed_raw);
	if (*trimmed)
		apply_declaration_value(ctx, prop_id, name, trimmed, NULL);
	g_free(trimmed);
}

static const char *binary_decl_raw_value(const DtkCssBinary *bin, guint32 di,
					 char **owned)
{
	guint32 expr = dtk_css_binary_decl_expr(bin, di);
	DtkCssExprNode n;
	dtk_css_binary_expr_node(bin, expr, &n);
	*owned = NULL;
	if (n.op == DTK_CSS_EXPR_OPAQUE || n.op == DTK_CSS_EXPR_IDENT) {
		/* IDENT of a multi-token raw value is not produced by the compiler;
		 * both single identifiers and opaque strings map directly to pool. */
		return dtk_css_binary_string(bin, n.a);
	}
	*owned = dtk_css_binary_expr_to_string(bin, expr);
	return *owned;
}

static gboolean binary_prop_scalar_mode(guint16 prop_id, CssEvalMode *mode,
					gboolean *want_color)
{
	*want_color = FALSE;
	switch (prop_id) {
	case DTK_CSS_PROP_COLOR:
	case DTK_CSS_PROP_BACKGROUND_COLOR:
	case DTK_CSS_PROP_BACKGROUND:
	case DTK_CSS_PROP_BORDER_COLOR:
	case DTK_CSS_PROP_BORDER_TOP_COLOR:
	case DTK_CSS_PROP_BORDER_RIGHT_COLOR:
	case DTK_CSS_PROP_BORDER_BOTTOM_COLOR:
	case DTK_CSS_PROP_BORDER_LEFT_COLOR:
	case DTK_CSS_PROP_OUTLINE_COLOR:
		*mode = CSS_EVAL_GENERIC;
		*want_color = TRUE;
		return TRUE;
	case DTK_CSS_PROP_BORDER_WIDTH:
	case DTK_CSS_PROP_BORDER_TOP_WIDTH:
	case DTK_CSS_PROP_BORDER_RIGHT_WIDTH:
	case DTK_CSS_PROP_BORDER_BOTTOM_WIDTH:
	case DTK_CSS_PROP_BORDER_LEFT_WIDTH:
	case DTK_CSS_PROP_BORDER_RADIUS:
	case DTK_CSS_PROP_BORDER_TOP_LEFT_RADIUS:
	case DTK_CSS_PROP_BORDER_TOP_RIGHT_RADIUS:
	case DTK_CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS:
	case DTK_CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS:
	case DTK_CSS_PROP_BORDER_SPACING:
	case DTK_CSS_PROP_PADDING:
	case DTK_CSS_PROP_MARGIN:
	case DTK_CSS_PROP_PADDING_TOP:
	case DTK_CSS_PROP_PADDING_RIGHT:
	case DTK_CSS_PROP_PADDING_BOTTOM:
	case DTK_CSS_PROP_PADDING_LEFT:
	case DTK_CSS_PROP_MARGIN_TOP:
	case DTK_CSS_PROP_MARGIN_RIGHT:
	case DTK_CSS_PROP_MARGIN_BOTTOM:
	case DTK_CSS_PROP_MARGIN_LEFT:
	case DTK_CSS_PROP_MIN_WIDTH:
	case DTK_CSS_PROP_MIN_HEIGHT:
	case DTK_CSS_PROP_FONT_WEIGHT:
	case DTK_CSS_PROP_OUTLINE_WIDTH:
	case DTK_CSS_PROP_OUTLINE_OFFSET:
		*mode = CSS_EVAL_GENERIC;
		return TRUE;
	case DTK_CSS_PROP_OPACITY:
		*mode = CSS_EVAL_OPACITY;
		return TRUE;
	case DTK_CSS_PROP_FONT_SIZE:
		*mode = CSS_EVAL_FONT_SIZE;
		return TRUE;
	case DTK_CSS_PROP_GTK_ICON_SIZE:
		*mode = CSS_EVAL_ICON_SIZE;
		return TRUE;
	default:
		return FALSE;
	}
}

static void binary_eval_ctx_init(CssEvalCtx *ec, ApplyContext *ctx, GtkWidget *widget)
{
	memset(ec, 0, sizeof(*ec));
	ec->widget = widget;
	ec->custom_props = ctx->custom_props;
	ec->current_color = ctx->style->color;
	ec->font_base = ctx->parent_style ? ctx->parent_style->font_size : 15;
	ec->font_size = ctx->style->font_size;
	ec->root_font_size = ctx->parent_style && ctx->parent_style->root_font_size > 0 ?
				     ctx->parent_style->root_font_size : 15;
}

static gboolean binary_eval_child_number(const CssEvalCtx *ec, const DtkCssBinary *bin,
					 guint32 idx, double *out)
{
	CssTypedValue tv;
	memset(&tv, 0, sizeof(tv));
	if (idx == DTK_CSS_EXPR_NONE_IDX ||
	    !eval_binary_expr(ec, bin, idx, CSS_EVAL_GENERIC, FALSE, 0, &tv))
		return FALSE;
	gboolean ok = tv.kind == CSS_TV_NUMBER && isfinite(tv.number);
	if (ok)
		*out = tv.number;
	typed_clear(&tv);
	return ok;
}

static gboolean binary_eval_child_color(const CssEvalCtx *ec, const DtkCssBinary *bin,
					guint32 idx, guint32 *out)
{
	CssTypedValue tv;
	memset(&tv, 0, sizeof(tv));
	if (idx == DTK_CSS_EXPR_NONE_IDX ||
	    !eval_binary_expr(ec, bin, idx, CSS_EVAL_GENERIC, TRUE, 0, &tv))
		return FALSE;
	gboolean ok = tv.kind == CSS_TV_COLOR;
	if (ok)
		*out = tv.color;
	typed_clear(&tv);
	return ok;
}

static gboolean apply_quad_binary(ApplyContext *ctx, GtkWidget *widget,
				  const DtkCssBinary *bin,
				  const DtkCssExprNode *root, guint16 prop)
{
	if (prop != DTK_CSS_PROP_PADDING && prop != DTK_CSS_PROP_MARGIN &&
	    prop != DTK_CSS_PROP_BORDER_RADIUS && prop != DTK_CSS_PROP_BORDER_SPACING)
		return FALSE;
	CssEvalCtx ec;
	binary_eval_ctx_init(&ec, ctx, widget);
	guint32 idxs[4] = { root->a, root->b, root->c, root->d };
	double vals[4];
	for (int i = 0; i < 4; i++) {
		if (!binary_eval_child_number(&ec, bin, idxs[i], &vals[i]))
			return FALSE;
	}
	DtkCssStyle *style = ctx->style;
	if (prop == DTK_CSS_PROP_PADDING) {
		for (int i = 0; i < 4; i++) {
			if (vals[i] < 0.0)
				vals[i] = 0.0;
		}
		style->padding_top = (int)lrint(vals[0]);
		style->padding_right = (int)lrint(vals[1]);
		style->padding_bottom = (int)lrint(vals[2]);
		style->padding_left = (int)lrint(vals[3]);
		style->padding_set = TRUE;
		return TRUE;
	}
	if (prop == DTK_CSS_PROP_MARGIN) {
		style->margin_top = (int)lrint(vals[0]);
		style->margin_right = (int)lrint(vals[1]);
		style->margin_bottom = (int)lrint(vals[2]);
		style->margin_left = (int)lrint(vals[3]);
		return TRUE;
	}
	if (prop == DTK_CSS_PROP_BORDER_RADIUS) {
		float radii[4];
		float maxr = 0.0f;
		for (int i = 0; i < 4; i++) {
			if (vals[i] < 0.0)
				vals[i] = 0.0;
			radii[i] = (float)vals[i];
			if (radii[i] > maxr)
				maxr = radii[i];
		}
		style->radius = maxr;
		style->radius_tl = radii[0];
		style->radius_tr = radii[1];
		style->radius_br = radii[2];
		style->radius_bl = radii[3];
		style->radius_set = TRUE;
		return TRUE;
	}
	if (vals[0] < 0.0)
		vals[0] = 0.0;
	if (vals[1] < 0.0)
		vals[1] = 0.0;
	style->border_spacing_x = (int)lrint(vals[0]);
	style->border_spacing_y = (int)lrint(vals[1]);
	return TRUE;
}

static gboolean apply_border_binary(ApplyContext *ctx, GtkWidget *widget,
				    const DtkCssBinary *bin,
				    const DtkCssExprNode *root, guint16 prop)
{
	gboolean is_all = prop == DTK_CSS_PROP_BORDER;
	gboolean is_side = prop >= DTK_CSS_PROP_BORDER_TOP &&
			   prop <= DTK_CSS_PROP_BORDER_LEFT;
	if (!is_all && !is_side)
		return FALSE;
	CssEvalCtx ec;
	binary_eval_ctx_init(&ec, ctx, widget);
	int width = 0;
	if (root->a != DTK_CSS_EXPR_NONE_IDX) {
		double v = 0;
		if (!binary_eval_child_number(&ec, bin, root->a, &v))
			return FALSE;
		width = v < 0.0 ? 0 : (int)lrint(v);
	}
	if (root->unit == DTK_CSS_BORDER_STYLE_NONE)
		width = 0;
	else if (root->a == DTK_CSS_EXPR_NONE_IDX &&
		 root->unit == DTK_CSS_BORDER_STYLE_SOLID)
		width = 3;
	guint32 color = 0;
	if (root->b != DTK_CSS_EXPR_NONE_IDX) {
		if (!binary_eval_child_color(&ec, bin, root->b, &color))
			return FALSE;
	} else {
		color = width > 0 ? ctx->style->color : 0;
	}
	if (is_all) {
		ctx->border_style_none = root->unit == DTK_CSS_BORDER_STYLE_NONE;
		css_style_set_border_all(ctx->style, width, color);
	} else {
		int si = (int)prop - (int)DTK_CSS_PROP_BORDER_TOP;
		css_style_set_border_side(ctx->style, si, width, color);
	}
	return TRUE;
}

static gboolean apply_outline_binary(ApplyContext *ctx, GtkWidget *widget,
				     const DtkCssBinary *bin,
				     const DtkCssExprNode *root, guint16 prop)
{
	if (prop != DTK_CSS_PROP_OUTLINE)
		return FALSE;
	CssEvalCtx ec;
	binary_eval_ctx_init(&ec, ctx, widget);
	if (root->unit == DTK_CSS_BORDER_STYLE_NONE) {
		ctx->style->outline_width = 0;
		ctx->style->outline_color = 0;
		return TRUE;
	}
	if (root->a != DTK_CSS_EXPR_NONE_IDX) {
		double v = 0;
		if (!binary_eval_child_number(&ec, bin, root->a, &v))
			return FALSE;
		ctx->style->outline_width = v < 0.0 ? 0 : (int)lrint(v);
	}
	if (root->b != DTK_CSS_EXPR_NONE_IDX) {
		guint32 color = 0;
		if (!binary_eval_child_color(&ec, bin, root->b, &color))
			return FALSE;
		ctx->style->outline_color = color;
	}
	return TRUE;
}

static gboolean apply_gradient_binary(ApplyContext *ctx, GtkWidget *widget,
				      const DtkCssBinary *bin,
				      const DtkCssExprNode *root, guint16 prop)
{
	if (prop != DTK_CSS_PROP_BACKGROUND_IMAGE)
		return FALSE;
	CssEvalCtx ec;
	binary_eval_ctx_init(&ec, ctx, widget);
	guint32 c1 = 0, c2 = 0;
	if (!binary_eval_child_color(&ec, bin, root->a, &c1) ||
	    !binary_eval_child_color(&ec, bin, root->b, &c2))
		return FALSE;
	float p1 = 0.0f, p2 = 1.0f;
	gboolean abs1 = FALSE, abs2 = FALSE;
	if (root->unit & DTK_CSS_GRADIENT_HAS_POS1) {
		double v = 0;
		if (!binary_eval_child_number(&ec, bin, root->c, &v))
			return FALSE;
		abs1 = (root->unit & DTK_CSS_GRADIENT_ABS_POS1) != 0;
		p1 = (float)(abs1 ? v : v / 100.0);
	}
	if (root->unit & DTK_CSS_GRADIENT_HAS_POS2) {
		double v = 0;
		if (!binary_eval_child_number(&ec, bin, root->d, &v))
			return FALSE;
		abs2 = (root->unit & DTK_CSS_GRADIENT_ABS_POS2) != 0;
		p2 = (float)(abs2 ? v : v / 100.0);
	}
	DtkCssStyle *style = ctx->style;
	style->bg_image_kind = (root->unit & DTK_CSS_GRADIENT_TO_TOP) ? 1 : 2;
	style->bg_image_start = c1;
	style->bg_image_end = c2;
	style->bg_image_start_pos = p1;
	style->bg_image_end_pos = p2;
	style->bg_image_start_abs = abs1;
	style->bg_image_end_abs = abs2;
	return TRUE;
}

static gboolean apply_shadow_list_binary(ApplyContext *ctx, GtkWidget *widget,
					 const DtkCssBinary *bin, guint32 idx,
					 int depth)
{
	if (depth > (int)DTK_CSS_EXPR_MAX_DEPTH)
		return FALSE;
	DtkCssExprNode n;
	dtk_css_binary_expr_node(bin, idx, &n);
	if (n.op == DTK_CSS_EXPR_SHADOW_LAYER) {
		if (ctx->style->n_shadows >= DTK_CSS_MAX_SHADOWS)
			return TRUE;
		CssEvalCtx ec;
		binary_eval_ctx_init(&ec, ctx, widget);
		double vals[4];
		guint32 idxs[4] = { n.a, n.b, n.c, n.d };
		for (int i = 0; i < 4; i++) {
			if (!binary_eval_child_number(&ec, bin, idxs[i], &vals[i]))
				return FALSE;
		}
		guint32 color = ctx->style->color;
		if (n.e != DTK_CSS_EXPR_NONE_IDX &&
		    !binary_eval_child_color(&ec, bin, n.e, &color))
			return FALSE;
		DtkCssShadow *sh = &ctx->style->shadows[ctx->style->n_shadows++];
		sh->offset_x = (float)vals[0];
		sh->offset_y = (float)vals[1];
		sh->blur = vals[2] > 0.0 ? (float)vals[2] : 0.0f;
		sh->spread = (float)vals[3];
		sh->color = color;
		sh->inset = (n.unit & DTK_CSS_SHADOW_INSET) != 0;
		return TRUE;
	}
	if (n.op == DTK_CSS_EXPR_SHADOW_LIST) {
		if (!apply_shadow_list_binary(ctx, widget, bin, n.a, depth + 1))
			return FALSE;
		if (n.b != DTK_CSS_EXPR_NONE_IDX &&
		    !apply_shadow_list_binary(ctx, widget, bin, n.b, depth + 1))
			return FALSE;
		return TRUE;
	}
	return FALSE;
}

static gboolean apply_shadow_binary(ApplyContext *ctx, GtkWidget *widget,
				    const DtkCssBinary *bin,
				    const DtkCssExprNode *root, guint16 prop, guint32 expr)
{
	if (prop != DTK_CSS_PROP_BOX_SHADOW)
		return FALSE;
	/* Preserve an all-or-nothing conversion: evaluate into a temporary
	 * style so a failing child falls back to the canonical text path
	 * without leaving partial shadow state behind. */
	DtkCssStyle tmp = *ctx->style;
	tmp.n_shadows = 0;
	ApplyContext sub = *ctx;
	sub.style = &tmp;
	if (!apply_shadow_list_binary(&sub, widget, bin, expr, 0))
		return FALSE;
	ctx->style->n_shadows = tmp.n_shadows;
	memcpy(ctx->style->shadows, tmp.shadows,
	       sizeof(DtkCssShadow) * tmp.n_shadows);
	(void)root;
	return TRUE;
}

static void apply_binary_declaration(ApplyContext *ctx, GtkWidget *widget,
				     const DtkCssBinary *bin, guint32 di,
				     gboolean replace_current)
{
	guint16 prop = dtk_css_binary_decl_prop(bin, di);
	const char *name = dtk_css_binary_decl_name(bin, di);
	guint32 expr = dtk_css_binary_decl_expr(bin, di);
	DtkCssExprNode root;
	dtk_css_binary_expr_node(bin, expr, &root);
	if (root.op == DTK_CSS_EXPR_QUAD) {
		if (apply_quad_binary(ctx, widget, bin, &root, prop))
			return;
	}
	if (root.op == DTK_CSS_EXPR_BORDER) {
		if (apply_border_binary(ctx, widget, bin, &root, prop))
			return;
	}
	if (root.op == DTK_CSS_EXPR_OUTLINE) {
		if (apply_outline_binary(ctx, widget, bin, &root, prop))
			return;
	}
	if (root.op == DTK_CSS_EXPR_GRADIENT) {
		if (apply_gradient_binary(ctx, widget, bin, &root, prop))
			return;
	}
	if (root.op == DTK_CSS_EXPR_SHADOW_LIST) {
		if (apply_shadow_binary(ctx, widget, bin, &root, prop, expr))
			return;
	}
	if (root.op == DTK_CSS_EXPR_OPAQUE || root.op == DTK_CSS_EXPR_IDENT) {
		apply_text_declaration(ctx, widget, prop, name,
				       dtk_css_binary_string(bin, root.a),
				       replace_current);
		return;
	}
	CssEvalMode mode = CSS_EVAL_GENERIC;
	gboolean want_color = FALSE;
	gboolean scalar = binary_prop_scalar_mode(prop, &mode, &want_color);
	if (scalar) {
		CssEvalCtx ec;
		memset(&ec, 0, sizeof(ec));
		ec.widget = widget;
		ec.custom_props = ctx->custom_props;
		ec.current_color = ctx->style->color;
		ec.font_base = ctx->parent_style ? ctx->parent_style->font_size : 15;
		ec.font_size = ctx->style->font_size;
		ec.root_font_size = ctx->parent_style && ctx->parent_style->root_font_size > 0 ?
					    ctx->parent_style->root_font_size : 15;
		CssTypedValue tv;
		memset(&tv, 0, sizeof(tv));
		if (eval_binary_expr(&ec, bin, expr, mode, TRUE, 0, &tv)) {
			if ((want_color && tv.kind == CSS_TV_COLOR) ||
			    (!want_color && tv.kind == CSS_TV_NUMBER)) {
				apply_declaration_value(ctx, prop, name, NULL, &tv);
				typed_clear(&tv);
				return;
			}
			if (tv.kind == CSS_TV_STRING && tv.str) {
				char *trimmed_raw = trim_copy(tv.str);
				char *trimmed = replace_current ?
					resolve_current_color_in_text(trimmed_raw,
								      ctx->style->color) :
					g_strdup(trimmed_raw);
				g_free(trimmed_raw);
				if (*trimmed)
					apply_declaration_value(ctx, prop, name, trimmed,
								NULL);
				g_free(trimmed);
				typed_clear(&tv);
				return;
			}
			typed_clear(&tv);
		}
	}
	char *owned = NULL;
	const char *raw = binary_decl_raw_value(bin, di, &owned);
	apply_text_declaration(ctx, widget, prop, name, raw, replace_current);
	g_free(owned);
}

/* ------------------------------------------------------------------ */
/* Widget style computation                                            */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* CSS transition runtime state                                        */
/* ------------------------------------------------------------------ */

typedef struct {
	guint8 property;
	guint32 duration_ms;
	guint32 delay_ms;
	float x1, y1, x2, y2;
} CssAnimProp;

struct _DtkWidgetCssTransition {
	GtkWidget *widget; /* borrowed */
	DtkTimeline *timeline; /* owned */
	DtkCssStyle from;
	DtkCssStyle to;
	CssAnimProp props[8];
	guint n_props;
	guint32 total_ms;
	gboolean active;
};

guint32 dtk_css_color_lerp(guint32 from, guint32 to, double t)
{
	if (t <= 0.0)
		return from;
	if (t >= 1.0)
		return to;
	guint32 out = 0;
	for (int shift = 0; shift < 32; shift += 8) {
		int ca = (int)((from >> shift) & 0xffu);
		int cb = (int)((to >> shift) & 0xffu);
		int c = (int)lrint((double)ca + ((double)cb - (double)ca) * t);
		if (c < 0)
			c = 0;
		if (c > 255)
			c = 255;
		out |= ((guint32)c) << shift;
	}
	return out;
}

static double css_lerp(double a, double b, double t)
{
	return a + (b - a) * t;
}

void dtk_widget_css_transition_clear(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkWidgetCssTransition *state = priv->css_transition;
	if (!state)
		return;
	priv->css_transition = NULL;
	state->active = FALSE;
	state->widget = NULL;
	if (state->timeline) {
		DtkTimeline *tl = state->timeline;
		state->timeline = NULL;
		dtk_timeline_free(tl);
	}
	g_free(state);
}

static const DtkCssTransitionSpec *css_find_transition_spec(const DtkCssStyle *style,
							     int property)
{
	const DtkCssTransitionSpec *found = NULL;
	for (guint i = 0; i < style->n_transitions && i < 8; i++) {
		const DtkCssTransitionSpec *spec = &style->transitions[i];
		if (spec->property == DTK_CSS_TRANSITION_NONE)
			continue;
		if (spec->property == (guint8)property ||
		    spec->property == DTK_CSS_TRANSITION_ALL)
			found = spec;
	}
	return found;
}

static void css_transition_apply_at(DtkWidgetCssTransition *state,
				    GtkWidget *widget, double elapsed_ms)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkCssStyle *cur = &priv->css_style;
	*cur = state->to;
	for (guint i = 0; i < state->n_props; i++) {
		const CssAnimProp *p = &state->props[i];
		double local = elapsed_ms - (double)p->delay_ms;
		double t;
		if (local <= 0.0)
			t = 0.0;
		else if (p->duration_ms == 0 || local >= (double)p->duration_ms)
			t = 1.0;
		else
			t = local / (double)p->duration_ms;
		double e = dtk_ease_cubic_bezier(p->x1, p->y1, p->x2, p->y2, t);
		switch (p->property) {
		case DTK_CSS_TRANSITION_OPACITY:
			cur->opacity = (float)css_lerp(state->from.opacity,
						       state->to.opacity, e);
			break;
		case DTK_CSS_TRANSITION_COLOR:
			cur->color = dtk_css_color_lerp(state->from.color, state->to.color,
							e);
			break;
		case DTK_CSS_TRANSITION_BACKGROUND_COLOR:
			cur->background = dtk_css_color_lerp(state->from.background,
							     state->to.background, e);
			break;
		case DTK_CSS_TRANSITION_BORDER_COLOR:
			cur->border_color = dtk_css_color_lerp(state->from.border_color,
							       state->to.border_color, e);
			break;
		case DTK_CSS_TRANSITION_BORDER_WIDTH:
			cur->border_width = (int)lrint(css_lerp(state->from.border_width,
								state->to.border_width, e));
			break;
		case DTK_CSS_TRANSITION_BORDER_RADIUS:
			cur->radius = (float)css_lerp(state->from.radius, state->to.radius,
						      e);
			cur->radius_tl = (float)css_lerp(state->from.radius_tl,
							 state->to.radius_tl, e);
			cur->radius_tr = (float)css_lerp(state->from.radius_tr,
							 state->to.radius_tr, e);
			cur->radius_br = (float)css_lerp(state->from.radius_br,
							 state->to.radius_br, e);
			cur->radius_bl = (float)css_lerp(state->from.radius_bl,
							 state->to.radius_bl, e);
			break;
		case DTK_CSS_TRANSITION_OUTLINE_COLOR:
			cur->outline_color = dtk_css_color_lerp(state->from.outline_color,
								state->to.outline_color,
								e);
			break;
		case DTK_CSS_TRANSITION_OUTLINE_WIDTH:
			cur->outline_width = (int)lrint(css_lerp(state->from.outline_width,
								 state->to.outline_width, e));
			break;
		case DTK_CSS_TRANSITION_OUTLINE_OFFSET:
			cur->outline_offset = (int)lrint(css_lerp(state->from.outline_offset,
								  state->to.outline_offset, e));
			break;
		default:
			break;
		}
	}
	/* Interpolated values must not be mistaken for a new transition target. */
	cur->n_transitions = state->to.n_transitions;
	for (guint i = 0; i < state->to.n_transitions && i < 8; i++)
		cur->transitions[i] = state->to.transitions[i];
}

static void css_transition_progress_cb(double progress, double elapsed_ms,
				       gpointer data)
{
	(void)progress;
	DtkWidgetCssTransition *state = data;
	if (!state || !state->active || !state->widget)
		return;
	GtkWidget *widget = state->widget;
	g_object_ref(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->css_transition == state) {
		css_transition_apply_at(state, widget, elapsed_ms);
		priv->css_valid = TRUE;
		priv->css_generation = theme_generation;
		gtk_widget_queue_draw(widget);
	}
	g_object_unref(widget);
}

static void css_transition_done_cb(gboolean completed, gpointer data)
{
	DtkWidgetCssTransition *state = data;
	if (!state || !state->active || !state->widget)
		return;
	if (!completed)
		return;
	GtkWidget *widget = state->widget;
	g_object_ref(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->css_transition == state) {
		priv->css_style = state->to;
		priv->css_valid = TRUE;
		priv->css_generation = theme_generation;
		dtk_widget_css_transition_clear(widget);
		gtk_widget_queue_draw(widget);
	}
	g_object_unref(widget);
}

static void css_transition_maybe_start(GtkWidget *widget, const DtkCssStyle *from,
				       const DtkCssStyle *to)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	if (!dtk_animations_enabled() || !gtk_widget_get_mapped(widget) ||
	    to->n_transitions == 0)
		return;
	DtkWidgetCssTransition *state = g_new0(DtkWidgetCssTransition, 1);
	state->widget = widget;
	state->from = *from;
	state->to = *to;
	guint32 total = 0;
	struct {
		int prop;
		gboolean changed;
	} checks[] = {
		{ DTK_CSS_TRANSITION_OPACITY,
		  fabsf(from->opacity - to->opacity) > 1e-4f },
		{ DTK_CSS_TRANSITION_COLOR, from->color != to->color },
		{ DTK_CSS_TRANSITION_BACKGROUND_COLOR,
		  from->background != to->background },
		{ DTK_CSS_TRANSITION_BORDER_COLOR, from->border_color != to->border_color },
		{ DTK_CSS_TRANSITION_BORDER_WIDTH, from->border_width != to->border_width },
		{ DTK_CSS_TRANSITION_BORDER_RADIUS,
		  fabsf(from->radius - to->radius) > 1e-4f ||
		    fabsf(from->radius_tl - to->radius_tl) > 1e-4f ||
		    fabsf(from->radius_tr - to->radius_tr) > 1e-4f ||
		    fabsf(from->radius_br - to->radius_br) > 1e-4f ||
		    fabsf(from->radius_bl - to->radius_bl) > 1e-4f },
		{ DTK_CSS_TRANSITION_OUTLINE_COLOR,
		  from->outline_color != to->outline_color },
		{ DTK_CSS_TRANSITION_OUTLINE_WIDTH,
		  from->outline_width != to->outline_width },
		{ DTK_CSS_TRANSITION_OUTLINE_OFFSET,
		  from->outline_offset != to->outline_offset },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(checks); i++) {
		if (!checks[i].changed)
			continue;
		const DtkCssTransitionSpec *spec = css_find_transition_spec(to, checks[i].prop);
		if (!spec)
			continue;
		if (spec->duration_ms == 0 && spec->delay_ms == 0)
			continue;
		if (state->n_props >= 8)
			break;
		CssAnimProp *p = &state->props[state->n_props++];
		p->property = (guint8)checks[i].prop;
		p->duration_ms = spec->duration_ms;
		p->delay_ms = spec->delay_ms;
		p->x1 = spec->x1;
		p->y1 = spec->y1;
		p->x2 = spec->x2;
		p->y2 = spec->y2;
		guint32 end = spec->delay_ms + spec->duration_ms;
		if (end > total)
			total = end;
	}
	if (state->n_props == 0 || total == 0) {
		g_free(state);
		return;
	}
	state->total_ms = total;
	state->active = TRUE;
	state->timeline = dtk_timeline_new(widget);
	dtk_timeline_set_progress_func(state->timeline, css_transition_progress_cb, state);
	dtk_timeline_set_done_func(state->timeline, css_transition_done_cb, state);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->css_transition = state;
	/* At t=0 animated properties stay at their old values; non-animated
	 * properties already take the new computed value. */
	css_transition_apply_at(state, widget, 0.0);
	dtk_timeline_start(state->timeline, total, 0.0, 1.0, dtk_ease_linear);
	if (!dtk_timeline_is_active(state->timeline)) {
		/* Immediate completion path (e.g. unmapped mid-start). */
		priv->css_style = state->to;
		priv->css_valid = TRUE;
		priv->css_generation = theme_generation;
		dtk_widget_css_transition_clear(widget);
	}
}

/* ------------------------------------------------------------------ */
/* CSS @keyframes animation runtime                                    */
/* ------------------------------------------------------------------ */

#define DTK_CSS_ANIM_TRACK_COUNT (DTK_CSS_TRANSITION_OUTLINE_OFFSET + 1)
#define DTK_CSS_ANIM_MAX_STOPS 16

typedef struct {
	guint8 n;
	double offset[DTK_CSS_ANIM_MAX_STOPS];
	double value[DTK_CSS_ANIM_MAX_STOPS];
} CssAnimTrack;

typedef struct {
	DtkCssAnimationSpec spec;
	gboolean valid;
	CssAnimTrack tracks[DTK_CSS_ANIM_TRACK_COUNT];
	gboolean finished;
	gboolean paused;
	double paused_at_ms;
	double shift_ms;
} CssAnimRun;

struct _DtkWidgetCssAnimation {
	GtkWidget *widget; /* borrowed */
	DtkTimeline *timeline; /* owned lazily */
	DtkCssStyle base;
	CssAnimRun runs[DTK_CSS_MAX_ANIMATIONS];
	guint n_runs;
	double timeline_base_ms;
	double current_ms;
	gboolean timeline_started;
	gboolean completed;
	gboolean disabled;
	guint generation;
};

static gboolean css_lookup_keyframes_any(const char *name, const DtkCssBinary **bin_out,
					 guint32 *kf_out)
{
	if (!provider_entries || !name || !*name)
		return FALSE;
	for (guint i = provider_entries->len; i > 0; i--) {
		DtkCssProviderEntry *entry = g_ptr_array_index(provider_entries, i - 1);
		if (!GTK_IS_CSS_PROVIDER(entry->provider))
			continue;
		GtkCssProviderPrivate *pp =
			dtk_css_provider_get_priv(GTK_CSS_PROVIDER(entry->provider));
		if (pp->binary) {
			guint32 idx = 0;
			if (dtk_css_binary_lookup_keyframes(pp->binary, name, &idx)) {
				*bin_out = pp->binary;
				*kf_out = idx;
				return TRUE;
			}
		}
	}
	return FALSE;
}

static double css_anim_base_value(const DtkCssStyle *style, int prop)
{
	switch (prop) {
	case DTK_CSS_TRANSITION_OPACITY:
		return (double)style->opacity;
	case DTK_CSS_TRANSITION_COLOR:
		return (double)style->color;
	case DTK_CSS_TRANSITION_BACKGROUND_COLOR:
		return (double)style->background;
	case DTK_CSS_TRANSITION_BORDER_COLOR:
		return (double)style->border_color;
	case DTK_CSS_TRANSITION_BORDER_WIDTH:
		return (double)style->border_width;
	case DTK_CSS_TRANSITION_BORDER_RADIUS:
		return (double)style->radius;
	case DTK_CSS_TRANSITION_OUTLINE_COLOR:
		return (double)style->outline_color;
	case DTK_CSS_TRANSITION_OUTLINE_WIDTH:
		return (double)style->outline_width;
	case DTK_CSS_TRANSITION_OUTLINE_OFFSET:
		return (double)style->outline_offset;
	default:
		return 0.0;
	}
}

static guint css_anim_props_for_declaration(const char *name)
{
	if (strcmp(name, "opacity") == 0)
		return 1u << DTK_CSS_TRANSITION_OPACITY;
	if (strcmp(name, "color") == 0)
		return 1u << DTK_CSS_TRANSITION_COLOR;
	if (strcmp(name, "background-color") == 0 || strcmp(name, "background") == 0)
		return 1u << DTK_CSS_TRANSITION_BACKGROUND_COLOR;
	if (strcmp(name, "border-color") == 0)
		return 1u << DTK_CSS_TRANSITION_BORDER_COLOR;
	if (strcmp(name, "border-width") == 0)
		return 1u << DTK_CSS_TRANSITION_BORDER_WIDTH;
	if (strcmp(name, "border") == 0)
		return (1u << DTK_CSS_TRANSITION_BORDER_COLOR) |
		       (1u << DTK_CSS_TRANSITION_BORDER_WIDTH);
	if (strcmp(name, "border-radius") == 0)
		return 1u << DTK_CSS_TRANSITION_BORDER_RADIUS;
	if (strcmp(name, "outline-color") == 0)
		return 1u << DTK_CSS_TRANSITION_OUTLINE_COLOR;
	if (strcmp(name, "outline-width") == 0)
		return 1u << DTK_CSS_TRANSITION_OUTLINE_WIDTH;
	if (strcmp(name, "outline-offset") == 0)
		return 1u << DTK_CSS_TRANSITION_OUTLINE_OFFSET;
	if (strcmp(name, "outline") == 0)
		return (1u << DTK_CSS_TRANSITION_OUTLINE_COLOR) |
		       (1u << DTK_CSS_TRANSITION_OUTLINE_WIDTH) |
		       (1u << DTK_CSS_TRANSITION_OUTLINE_OFFSET);
	return 0;
}

static void css_anim_track_add(CssAnimTrack *track, double offset, double value)
{
	guint idx = 0;
	while (idx < track->n && track->offset[idx] < offset - 1e-9)
		idx++;
	if (idx < track->n && fabs(track->offset[idx] - offset) <= 1e-9) {
		track->value[idx] = value;
		return;
	}
	if (track->n >= DTK_CSS_ANIM_MAX_STOPS)
		return;
	for (guint i = track->n; i > idx; i--) {
		track->offset[i] = track->offset[i - 1];
		track->value[i] = track->value[i - 1];
	}
	track->offset[idx] = offset;
	track->value[idx] = value;
	track->n++;
}


static void css_anim_collect_frame_decls(GtkWidget *widget, const DtkCssStyle *base,
					 const DtkCssStyle *parent_style,
					 const DtkCssBinary *bin,
					 guint32 decl_start, guint32 decl_count,
					 double offset, CssAnimRun *run)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkCssStyle temp = *base;
	char *font_family = NULL;
	ApplyContext ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.widget = widget;
	ctx.style = &temp;
	ctx.parent_style = parent_style ? parent_style : base;
	ctx.custom_props = priv->css_custom_props;
	ctx.parent_custom_props = priv->css_custom_props;
	ctx.parent_font_family = NULL;
	ctx.font_family = &font_family;
	ctx.border_style_none = FALSE;
	guint mask = 0;
	for (guint32 d = 0; d < decl_count; d++) {
		guint32 di = decl_start + d;
		const char *name = dtk_css_binary_decl_name(bin, di);
		if (strncmp(name, "--", 2) == 0)
			continue;
		apply_binary_declaration(&ctx, widget, bin, di, FALSE);
		mask |= css_anim_props_for_declaration(name);
	}
	if (ctx.border_style_none || temp.border_width < 0)
		temp.border_width = 0;
	if (temp.radius < 0.0f)
		temp.radius = 0.0f;
	if (temp.radius_tl < 0.0f)
		temp.radius_tl = 0.0f;
	if (temp.radius_tr < 0.0f)
		temp.radius_tr = 0.0f;
	if (temp.radius_br < 0.0f)
		temp.radius_br = 0.0f;
	if (temp.radius_bl < 0.0f)
		temp.radius_bl = 0.0f;
	g_free(font_family);
	if (mask == 0)
		return;
	for (int prop = 0; prop < DTK_CSS_ANIM_TRACK_COUNT; prop++) {
		if (!(mask & (1u << prop)))
			continue;
		double val = css_anim_base_value(&temp, prop);
		css_anim_track_add(&run->tracks[prop], offset, val);
	}
}

static void css_anim_build_run(DtkWidgetCssAnimation *state, GtkWidget *widget,
			       CssAnimRun *run, const DtkCssAnimationSpec *spec,
			       const DtkCssStyle *parent_style)
{
	memset(run, 0, sizeof(*run));
	run->spec = *spec;
	run->paused = spec->play_state == DTK_CSS_ANIM_PLAY_PAUSED;
	if (spec->name[0] == '\0')
		return;
	const DtkCssBinary *kf_bin = NULL;
	guint32 kf_idx = 0;
	if (!css_lookup_keyframes_any(spec->name, &kf_bin, &kf_idx))
		return;
	guint32 fs = 0, fc = 0;
	dtk_css_binary_keyframes_frames(kf_bin, kf_idx, &fs, &fc);
	if (fc == 0)
		return;
	for (guint32 f = 0; f < fc; f++) {
		guint32 frame = fs + f;
		double off = CLAMP(dtk_css_binary_frame_offset(kf_bin, frame), 0.0, 1.0);
		guint32 ds = 0, dc = 0;
		dtk_css_binary_frame_decls(kf_bin, frame, &ds, &dc);
		css_anim_collect_frame_decls(widget, &state->base, parent_style,
					     kf_bin, ds, dc, off, run);
	}
	gboolean any = FALSE;
	for (int prop = 0; prop < DTK_CSS_ANIM_TRACK_COUNT; prop++) {
		if (run->tracks[prop].n > 0) {
			any = TRUE;
			break;
		}
	}
	run->valid = any;
}

static double css_anim_direction_phase(gboolean odd_iteration, double frac, guint8 direction)
{
	switch (direction) {
	case DTK_CSS_ANIM_DIRECTION_REVERSE:
		return 1.0 - frac;
	case DTK_CSS_ANIM_DIRECTION_ALTERNATE:
		return odd_iteration ? 1.0 - frac : frac;
	case DTK_CSS_ANIM_DIRECTION_ALTERNATE_REVERSE:
		return odd_iteration ? frac : 1.0 - frac;
	case DTK_CSS_ANIM_DIRECTION_NORMAL:
	default:
		return frac;
	}
}

static double css_anim_final_phase(const DtkCssAnimationSpec *spec)
{
	if (spec->iteration_count <= 0.0)
		return 0.0;
	double count = spec->iteration_count;
	double iter_index;
	double frac;
	if (count >= 1.0) {
		iter_index = ceil(count) - 1.0;
		frac = count - iter_index;
		if (frac <= 0.0)
			frac = 1.0;
	} else {
		iter_index = 0.0;
		frac = count;
	}
	if (spec->duration_ms == 0)
		frac = 1.0;
	gboolean odd = fmod(floor(iter_index + 1e-9), 2.0) >= 1.0;
	return css_anim_direction_phase(odd, frac, spec->direction);
}

/* Evaluate run timing. Returns TRUE when the animation supplies values. */
static gboolean css_anim_eval_run(CssAnimRun *run, const DtkCssStyle *base,
				  double now_ms, gboolean disabled, double *out_phase,
				  gboolean *out_finished)
{
	const DtkCssAnimationSpec *spec = &run->spec;
	gboolean fill_fwd = spec->fill_mode == DTK_CSS_ANIM_FILL_FORWARDS ||
			    spec->fill_mode == DTK_CSS_ANIM_FILL_BOTH;
	gboolean fill_back = spec->fill_mode == DTK_CSS_ANIM_FILL_BACKWARDS ||
			     spec->fill_mode == DTK_CSS_ANIM_FILL_BOTH;
	(void)base;
	if (disabled) {
		*out_finished = TRUE;
		if (fill_fwd && spec->iteration_count > 0.0) {
			*out_phase = css_anim_final_phase(spec);
			return TRUE;
		}
		return FALSE;
	}
	if (spec->iteration_count <= 0.0) {
		*out_finished = TRUE;
		return FALSE;
	}
	double effective = run->paused ? (run->paused_at_ms - run->shift_ms) :
					 (now_ms - run->shift_ms);
	double local = effective - (double)spec->delay_ms;
	if (local < -1e-9) {
		*out_finished = FALSE;
		if (fill_back) {
			*out_phase = css_anim_direction_phase(FALSE, 0.0,
							      spec->direction);
			return TRUE;
		}
		return FALSE;
	}
	if (local < 0.0)
		local = 0.0;
	double duration = (double)spec->duration_ms;
	if (duration <= 0.0) {
		*out_finished = TRUE;
		if (fill_fwd || spec->infinite) {
			*out_phase = css_anim_final_phase(spec);
			return TRUE;
		}
		return FALSE;
	}
	if (!spec->infinite) {
		double total = duration * spec->iteration_count;
		if (local >= total - 1e-9) {
			*out_finished = TRUE;
			if (fill_fwd) {
				*out_phase = css_anim_final_phase(spec);
				return TRUE;
			}
			return FALSE;
		}
	}
	double pos = local / duration;
	double iter_d = floor(pos);
	double frac = pos - iter_d;
	if (frac < 0.0)
		frac = 0.0;
	if (frac > 1.0)
		frac = 1.0;
	gboolean odd = fmod(iter_d, 2.0) >= 1.0;
	*out_phase = css_anim_direction_phase(odd, frac, spec->direction);
	*out_finished = FALSE;
	return TRUE;
}


static double css_anim_track_eval(const CssAnimTrack *track, int prop,
				  const DtkCssStyle *base, double phase)
{
	double base_val = css_anim_base_value(base, prop);
	if (track->n == 0)
		return base_val;
	if (phase <= 0.0) {
		if (track->offset[0] <= 1e-9)
			return track->value[0];
		double r_off = track->offset[0];
		double f = r_off > 0.0 ? 0.0 / r_off : 0.0;
		return base_val + (track->value[0] - base_val) * f;
	}
	if (phase >= 1.0) {
		guint last = track->n - 1;
		if (track->offset[last] >= 1.0 - 1e-9)
			return track->value[last];
		double l_off = track->offset[last];
		double f = (1.0 - l_off) > 0.0 ? (1.0 - l_off) / (1.0 - l_off) : 1.0;
		return track->value[last] + (base_val - track->value[last]) * f;
	}
	for (guint i = 0; i < track->n; i++) {
		if (fabs(track->offset[i] - phase) <= 1e-9)
			return track->value[i];
	}
	double l_off = 0.0, l_val = base_val;
	double r_off = 1.0, r_val = base_val;
	if (phase <= track->offset[0]) {
		r_off = track->offset[0];
		r_val = track->value[0];
	} else if (phase >= track->offset[track->n - 1]) {
		l_off = track->offset[track->n - 1];
		l_val = track->value[track->n - 1];
	} else {
		for (guint i = 0; i + 1 < track->n; i++) {
			if (phase > track->offset[i] &&
			    phase < track->offset[i + 1]) {
				l_off = track->offset[i];
				l_val = track->value[i];
				r_off = track->offset[i + 1];
				r_val = track->value[i + 1];
				break;
			}
		}
	}
	double frac = r_off > l_off ? (phase - l_off) / (r_off - l_off) : 1.0;
	if (frac < 0.0)
		frac = 0.0;
	if (frac > 1.0)
		frac = 1.0;
	if (prop == DTK_CSS_TRANSITION_COLOR ||
	    prop == DTK_CSS_TRANSITION_BACKGROUND_COLOR ||
	    prop == DTK_CSS_TRANSITION_BORDER_COLOR ||
	    prop == DTK_CSS_TRANSITION_OUTLINE_COLOR) {
		guint32 a = (guint32)l_val;
		guint32 b = (guint32)r_val;
		return (double)dtk_css_color_lerp(a, b, frac);
	}
	return l_val + (r_val - l_val) * frac;
}

static void css_anim_apply_value(DtkCssStyle *style, int prop, double val)
{
	switch (prop) {
	case DTK_CSS_TRANSITION_OPACITY:
		style->opacity = (float)val;
		break;
	case DTK_CSS_TRANSITION_COLOR:
		style->color = (guint32)val;
		break;
	case DTK_CSS_TRANSITION_BACKGROUND_COLOR:
		style->background = (guint32)val;
		break;
	case DTK_CSS_TRANSITION_BORDER_COLOR:
		style->border_color = (guint32)val;
		break;
	case DTK_CSS_TRANSITION_BORDER_WIDTH:
		style->border_width = (int)lrint(val);
		break;
	case DTK_CSS_TRANSITION_BORDER_RADIUS:
		style->radius = (float)val;
		style->radius_tl = style->radius_tr = style->radius_br =
			style->radius_bl = (float)val;
		style->radius_set = TRUE;
		break;
	case DTK_CSS_TRANSITION_OUTLINE_COLOR:
		style->outline_color = (guint32)val;
		break;
	case DTK_CSS_TRANSITION_OUTLINE_WIDTH:
		style->outline_width = (int)lrint(val);
		break;
	case DTK_CSS_TRANSITION_OUTLINE_OFFSET:
		style->outline_offset = (int)lrint(val);
		break;
	default:
		break;
	}
}

static gboolean css_animation_apply_at(DtkWidgetCssAnimation *state, GtkWidget *widget,
				       double now_ms, gboolean *all_finished_out)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkCssStyle out = state->base;
	gboolean all_finished = TRUE;
	gboolean disabled = !dtk_animations_enabled();
	for (guint i = 0; i < state->n_runs; i++) {
		CssAnimRun *run = &state->runs[i];
		if (!run->valid) {
			run->finished = TRUE;
			continue;
		}
		double phase = 0.0;
		gboolean finished = FALSE;
		gboolean override = css_anim_eval_run(run, &state->base, now_ms,
						      disabled, &phase, &finished);
		run->finished = finished;
		if (!finished)
			all_finished = FALSE;
		if (!override)
			continue;
		/* Like GTK, the timing function transforms the iteration progress
		 * before keyframe interpolation (gtk_css_animation_apply_values). */
		double ephase = disabled ? phase :
			dtk_ease_cubic_bezier(run->spec.x1, run->spec.y1,
					      run->spec.x2, run->spec.y2, phase);
		for (int prop = 0; prop < DTK_CSS_ANIM_TRACK_COUNT; prop++) {
			const CssAnimTrack *track = &run->tracks[prop];
			if (track->n == 0)
				continue;
			double val = css_anim_track_eval(track, prop, &state->base,
							 ephase);
			css_anim_apply_value(&out, prop, val);
		}
	}
	priv->css_style = out;
	priv->css_valid = TRUE;
	priv->css_generation = theme_generation;
	if (all_finished_out)
		*all_finished_out = all_finished;
	return all_finished;
}

static gboolean css_animation_state_has_valid_run(const DtkWidgetCssAnimation *state)
{
	for (guint i = 0; i < state->n_runs; i++) {
		if (state->runs[i].valid)
			return TRUE;
	}
	return FALSE;
}

static void css_animation_sync_now(DtkWidgetCssAnimation *state)
{
	if (state->timeline_started && state->timeline)
		state->current_ms = state->timeline_base_ms +
				    dtk_timeline_get_elapsed_ms(state->timeline);
}

static void css_animation_tick_cb(double progress, double elapsed_ms, gpointer data);

static void css_animation_update_timeline(DtkWidgetCssAnimation *state)
{
	if (!state || !state->widget)
		return;
	gboolean any_running = FALSE;
	for (guint i = 0; i < state->n_runs; i++) {
		CssAnimRun *run = &state->runs[i];
		if (!run->valid || run->finished)
			continue;
		if (!run->paused) {
			any_running = TRUE;
			break;
		}
	}
	gboolean animations_on = dtk_animations_enabled();
	if (!animations_on || !any_running) {
		if (state->timeline_started && state->timeline) {
			css_animation_sync_now(state);
			dtk_timeline_stop(state->timeline);
		}
		state->timeline_started = FALSE;
		return;
	}
	if (!state->timeline_started) {
		state->timeline_base_ms = state->current_ms;
		if (!state->timeline) {
			state->timeline = dtk_timeline_new(state->widget);
			dtk_timeline_set_progress_func(state->timeline,
						       css_animation_tick_cb, state);
		}
		dtk_timeline_start_periodic(state->timeline, 16, 0.0, 0.0,
					    dtk_ease_linear);
		state->timeline_started = TRUE;
	}
}

static void css_animation_tick_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)progress;
	DtkWidgetCssAnimation *state = data;
	if (!state || !state->widget)
		return;
	GtkWidget *widget = state->widget;
	g_object_ref(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->css_animation == state) {
		state->current_ms = state->timeline_base_ms + elapsed_ms;
		gboolean all_finished = FALSE;
		css_animation_apply_at(state, widget, state->current_ms, &all_finished);
		state->completed = all_finished;
		css_animation_update_timeline(state);
		gtk_widget_queue_draw(widget);
	}
	g_object_unref(widget);
}

static void css_animation_state_free(DtkWidgetCssAnimation *state)
{
	if (!state)
		return;
	if (state->timeline) {
		DtkTimeline *tl = state->timeline;
		state->timeline = NULL;
		dtk_timeline_free(tl);
	}
	g_free(state);
}

void dtk_widget_css_animation_clear(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkWidgetCssAnimation *state = priv->css_animation;
	if (!state)
		return;
	priv->css_animation = NULL;
	state->widget = NULL;
	css_animation_state_free(state);
}

static DtkWidgetCssAnimation *css_animation_create(GtkWidget *widget,
						   const DtkCssStyle *base,
						   const DtkCssStyle *parent_style)
{
	DtkWidgetCssAnimation *state = g_new0(DtkWidgetCssAnimation, 1);
	state->widget = widget;
	state->base = *base;
	state->generation = theme_generation;
	state->disabled = !dtk_animations_enabled();
	state->n_runs = base->n_animations > DTK_CSS_MAX_ANIMATIONS ?
				DTK_CSS_MAX_ANIMATIONS : base->n_animations;
	for (guint i = 0; i < state->n_runs; i++)
		css_anim_build_run(state, widget, &state->runs[i],
				   &base->animations[i], parent_style);
	if (!css_animation_state_has_valid_run(state)) {
		css_animation_state_free(state);
		return NULL;
	}
	gboolean all_finished = FALSE;
	css_animation_apply_at(state, widget, 0.0, &all_finished);
	state->completed = all_finished;
	if (!all_finished && dtk_animations_enabled())
		css_animation_update_timeline(state);
	return state;
}

static void css_animation_update_state(DtkWidgetCssAnimation *state, GtkWidget *widget,
				       const DtkCssStyle *base)
{
	double now = 0.0;
	css_animation_sync_now(state);
	now = state->current_ms;
	state->base = *base;
	for (guint i = 0; i < state->n_runs && i < base->n_animations; i++) {
		CssAnimRun *run = &state->runs[i];
		const DtkCssAnimationSpec *spec = &base->animations[i];
		gboolean old_paused = run->paused;
		run->spec = *spec;
		if (!run->valid)
			continue;
		gboolean new_paused = spec->play_state == DTK_CSS_ANIM_PLAY_PAUSED;
		if (!old_paused && new_paused) {
			run->paused_at_ms = now;
			run->paused = TRUE;
		} else if (old_paused && !new_paused) {
			run->shift_ms += now - run->paused_at_ms;
			run->paused = FALSE;
			run->paused_at_ms = 0.0;
		}
	}
	gboolean all_finished = FALSE;
	css_animation_apply_at(state, widget, now, &all_finished);
	state->completed = all_finished;
	css_animation_update_timeline(state);
	gtk_widget_queue_draw(widget);
}

static gboolean css_animation_specs_same(const DtkCssStyle *a, const DtkCssStyle *b)
{
	if (a->n_animations != b->n_animations)
		return FALSE;
	for (guint i = 0; i < a->n_animations; i++) {
		const DtkCssAnimationSpec *sa = &a->animations[i];
		const DtkCssAnimationSpec *sb = &b->animations[i];
		if (strcmp(sa->name, sb->name) != 0 || sa->duration_ms != sb->duration_ms ||
		    sa->delay_ms != sb->delay_ms || sa->x1 != sb->x1 ||
		    sa->y1 != sb->y1 || sa->x2 != sb->x2 || sa->y2 != sb->y2 ||
		    sa->iteration_count != sb->iteration_count ||
		    sa->infinite != sb->infinite || sa->direction != sb->direction ||
		    sa->fill_mode != sb->fill_mode)
			return FALSE;
	}
	return TRUE;
}

static gboolean ident_is_current_color(const char *s, gsize len, gsize *consumed)
{
	static const char kw[] = "currentcolor";
	if (len < sizeof(kw) - 1)
		return FALSE;
	for (gsize i = 0; i < sizeof(kw) - 1; i++)
		if (g_ascii_tolower(s[i]) != kw[i])
			return FALSE;
	*consumed = sizeof(kw) - 1;
	return TRUE;
}

static char *resolve_current_color_in_text(const char *text, guint32 current_color)
{
	GString *out = g_string_new(NULL);
	for (const char *p = text; p && *p;) {
		if (g_ascii_isalpha(*p) || *p == '_') {
			gsize consumed = 0;
			if (ident_is_current_color(p, strlen(p), &consumed) &&
			    (p[consumed] == '\0' || !(g_ascii_isalnum(p[consumed]) ||
						       p[consumed] == '_' || p[consumed] == '-'))) {
				g_string_append_printf(out, "rgba(%u, %u, %u, %.6f)",
						       dtk_argb_r(current_color),
						       dtk_argb_g(current_color),
						       dtk_argb_b(current_color),
						       (double)dtk_argb_a(current_color) / 255.0);
				p += consumed;
				continue;
			}
		}
		g_string_append_c(out, *p++);
	}
	return g_string_free(out, FALSE);
}

static void compute_widget_style(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	GtkWidget *parent_widget = gtk_widget_get_parent(widget);
	const DtkCssStyle *parent_style = NULL;
	GHashTable *parent_custom = NULL;
	const char *parent_font = NULL;
	GtkWidgetPrivate *parent_priv = NULL;

	if (parent_widget) {
		/* Recursively ensures ancestors are up-to-date. */
		dtk_css_get_widget_style_full(parent_widget, NULL, NULL);
		parent_priv = dtk_widget_get_priv(parent_widget);
		parent_style = &parent_priv->css_style;
		parent_custom = parent_priv->css_custom_props;
		parent_font = parent_priv->css_font_family;
	}

	GHashTable *custom = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	if (parent_custom)
		g_hash_table_foreach(parent_custom, copy_custom_prop, custom);

	GArray *matches = collect_matches(widget);

	/* Phase A: custom properties (inherited from parent, then cascaded). */
	for (guint i = 0; i < matches->len; i++) {
		MatchDecl *m = &g_array_index(matches, MatchDecl, i);
		const char *name = m->name;
		if (strncmp(name, "--", 2) != 0)
			continue;
		char *owned = NULL;
		const char *val = binary_decl_raw_value(m->bin, m->bin_decl, &owned);
		if (g_ascii_strcasecmp(val, "inherit") == 0) {
			const char *parent_val = parent_custom ?
							 g_hash_table_lookup(parent_custom, name) :
							 NULL;
			if (parent_val)
				g_hash_table_replace(custom, g_strdup(name),
						     g_strdup(parent_val));
			else
				g_hash_table_remove(custom, name);
		} else if (g_ascii_strcasecmp(val, "initial") == 0) {
			g_hash_table_remove(custom, name);
		} else {
			g_hash_table_replace(custom, g_strdup(name), g_strdup(val));
		}
		g_free(owned);
	}

	/* Make custom properties visible to var() resolution in phase B. */
	if (priv->css_custom_props)
		g_hash_table_unref(priv->css_custom_props);
	priv->css_custom_props = custom;

	DtkCssStyle style;
	memset(&style, 0, sizeof(style));
	if (parent_style) {
		style.color = parent_style->color;
		style.font_size = parent_style->font_size;
		style.root_font_size = parent_style->root_font_size > 0 ?
					       parent_style->root_font_size : 15;
		style.icon_size = parent_style->icon_size;
		style.font_weight = parent_style->font_weight;
		style.font_italic = parent_style->font_italic;
		style.font_monospace = parent_style->font_monospace;
	} else {
		style.color = 0xffffffffu;
		style.font_size = 15;
		style.root_font_size = 15;
		style.icon_size = 16;
		style.font_weight = 400;
		style.font_italic = FALSE;
		style.font_monospace = FALSE;
	}
	style.background = 0;
	style.border_color = 0;
	style.border_width = 0;
	style.radius = 0.0f;
	style.radius_tl = style.radius_tr = style.radius_br = style.radius_bl = 0.0f;
	style.radius_set = FALSE;
	style.padding_top = style.padding_right = style.padding_bottom = style.padding_left = 0;
	style.padding_set = FALSE;
	style.min_width = 0;
	style.min_height = 0;
	style.opacity = 1.0f;
	style.transform_scale_x = 1.0f;
	style.transform_scale_y = 1.0f;
	style.margin_top = style.margin_right = style.margin_bottom = style.margin_left = 0;

	char *font_family = parent_font ? g_strdup(parent_font) : NULL;
	ApplyContext ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.widget = widget;
	ctx.style = &style;
	ctx.parent_style = parent_style;
	ctx.custom_props = custom;
	ctx.parent_custom_props = parent_custom;
	ctx.parent_font_family = parent_font;
	ctx.font_family = &font_family;
	ctx.border_style_none = FALSE;

	/* Phase B: regular declarations in cascade order. -gtk-icon-size is
	 * deferred until all font properties are known so em/rem/% resolve
	 * against the final computed font-size regardless of declaration order. */
	GPtrArray *icon_sizes = g_ptr_array_new_with_free_func(g_free);
	for (guint i = 0; i < matches->len; i++) {
		MatchDecl *m = &g_array_index(matches, MatchDecl, i);
		const char *name = m->name;
		if (strncmp(name, "--", 2) == 0)
			continue;
		if (m->prop_id == DTK_CSS_PROP_GTK_ICON_SIZE) {
			char *owned = NULL;
			const char *raw_val =
				binary_decl_raw_value(m->bin, m->bin_decl, &owned);
			GString *resolved = g_string_new(NULL);
			if (resolve_value_text(widget, raw_val, resolved, 0)) {
				char *trimmed_raw = trim_copy(resolved->str);
				char *trimmed = resolve_current_color_in_text(trimmed_raw,
									      style.color);
				g_free(trimmed_raw);
				if (*trimmed)
					g_ptr_array_add(icon_sizes, g_strdup(trimmed));
				g_free(trimmed);
			}
			g_string_free(resolved, TRUE);
			g_free(owned);
			continue;
		}
		apply_binary_declaration(&ctx, widget, m->bin, m->bin_decl, TRUE);
	}
	for (guint i = 0; i < icon_sizes->len; i++)
		apply_declaration_value(&ctx, DTK_CSS_PROP_GTK_ICON_SIZE,
					"-gtk-icon-size", g_ptr_array_index(icon_sizes, i),
					NULL);
	g_ptr_array_unref(icon_sizes);

	g_array_unref(matches);

	if (ctx.border_style_none || style.border_width < 0) {
		style.border_width = 0;
		if (ctx.border_style_none) {
			style.border_top_width = style.border_right_width = 0;
			style.border_bottom_width = style.border_left_width = 0;
		}
	}
	if (style.border_top_width < 0)
		style.border_top_width = 0;
	if (style.border_right_width < 0)
		style.border_right_width = 0;
	if (style.border_bottom_width < 0)
		style.border_bottom_width = 0;
	if (style.border_left_width < 0)
		style.border_left_width = 0;
	if (style.radius < 0.0f)
		style.radius = 0.0f;
	if (style.radius_tl < 0.0f)
		style.radius_tl = 0.0f;
	if (style.radius_tr < 0.0f)
		style.radius_tr = 0.0f;
	if (style.radius_br < 0.0f)
		style.radius_br = 0.0f;
	if (style.radius_bl < 0.0f)
		style.radius_bl = 0.0f;
	/* The number of animations is defined by the animation-name list; values
	 * in other longhand lists beyond the name list are ignored. */
	while (style.n_animations > 0 &&
	       style.animations[style.n_animations - 1].name[0] == '\0')
		style.n_animations--;

	/* The root widget defines the rem basis; a .compact container is also a
	 * scoped rem root so explicitly compact subviews use the compact token
	 * scale even inside a normal-density window. */
	if ((GTK_IS_WINDOW(widget) || gtk_widget_has_css_class(widget, "compact")) &&
	    style.font_size > 0)
		style.root_font_size = style.font_size;
	style.font_monospace = font_family_is_monospace(font_family);
	g_free(priv->css_font_family);
	priv->css_font_family = font_family;
	DtkCssStyle previous = priv->css_style;
	gboolean had_previous = priv->css_generation != 0;
	if (priv->css_transition)
		dtk_widget_css_transition_clear(widget);
	priv->css_style = style;
	priv->css_valid = TRUE;
	priv->css_generation = theme_generation;

	if (priv->css_animation) {
		DtkWidgetCssAnimation *state = priv->css_animation;
		gboolean disabled_now = !dtk_animations_enabled();
		if (state->generation == theme_generation &&
		    state->disabled == disabled_now && style.n_animations > 0 &&
		    css_animation_specs_same(&state->base, &style)) {
			css_animation_update_state(state, widget, &style);
			return;
		}
		dtk_widget_css_animation_clear(widget);
	}
	if (style.n_animations > 0) {
		DtkWidgetCssAnimation *state =
			css_animation_create(widget, &style, parent_style);
		if (state) {
			priv->css_animation = state;
			return;
		}
	}
	if (had_previous)
		css_transition_maybe_start(widget, &previous, &style);
}

const DtkCssStyle *dtk_css_get_widget_style_full(GtkWidget *widget, GHashTable **custom_props,
						 const char **font_family)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	dtk_css_ensure_default_theme();
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	guint generation = theme_generation;
	if (!priv->css_valid || priv->css_generation != generation)
		compute_widget_style(widget);
	if (custom_props)
		*custom_props = priv->css_custom_props;
	if (font_family)
		*font_family = priv->css_font_family;
	return &priv->css_style;
}

const DtkCssStyle *dtk_css_get_widget_style(GtkWidget *widget)
{
	return dtk_css_get_widget_style_full(widget, NULL, NULL);
}
