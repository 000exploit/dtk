/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Color helpers shared between the build-time CSS compiler (constant
 * folding) and the runtime binary expression evaluator.  The operations
 * mirror the text color parser in gtkcss.c exactly.
 */
#include "dtkcss-private.h"

#include <math.h>
#include <string.h>

static inline guint32 argb_make(guint8 a, guint8 r, guint8 g, guint8 b)
{
	return ((guint32)a << 24) | ((guint32)r << 16) | ((guint32)g << 8) | b;
}

static inline guint8 argb_a(guint32 c) { return (guint8)(c >> 24); }
static inline guint8 argb_r(guint32 c) { return (guint8)(c >> 16); }
static inline guint8 argb_g(guint32 c) { return (guint8)(c >> 8); }
static inline guint8 argb_b(guint32 c) { return (guint8)c; }

static guint8 clamp_u8_double(double v)
{
	if (v <= 0.0)
		return 0;
	if (v >= 255.0)
		return 255;
	guint32 c16 = (guint32)(v * 257.0 + 0.5);
	return (guint8)(c16 >> 8);
}

static guint8 unit_to_u8(float v)
{
	if (v <= 0.0f)
		return 0;
	if (v >= 1.0f)
		return 255;
	return (guint8)lrintf(v * 255.0f);
}

static void rgba_from_argb(guint32 argb, float rgba[4])
{
	rgba[0] = (float)argb_r(argb) / 255.0f;
	rgba[1] = (float)argb_g(argb) / 255.0f;
	rgba[2] = (float)argb_b(argb) / 255.0f;
	rgba[3] = (float)argb_a(argb) / 255.0f;
}

static guint32 rgba_to_argb(const float rgba[4])
{
	return argb_make(unit_to_u8(rgba[3]), unit_to_u8(rgba[0]),
			 unit_to_u8(rgba[1]), unit_to_u8(rgba[2]));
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

guint32 dtk_css_color_alpha(guint32 base, double factor)
{
	if (factor < 0.0)
		factor = 0.0;
	if (factor > 1.0)
		factor = 1.0;
	guint8 a = clamp_u8_double((double)argb_a(base) * factor);
	return argb_make(a, argb_r(base), argb_g(base), argb_b(base));
}

guint32 dtk_css_color_shade(guint32 base, double factor)
{
	float rgba[4];
	rgba_from_argb(base, rgba);
	float h = 0, s = 0, l = 0;
	rgb_to_hsl(rgba[0], rgba[1], rgba[2], &h, &s, &l);
	l = clamp_unit((double)l * factor);
	s = clamp_unit((double)s * factor);
	float r = 0, g = 0, b = 0;
	hsl_to_rgb(h, s, l, &r, &g, &b);
	float out[4] = { r, g, b, rgba[3] };
	return rgba_to_argb(out);
}

guint32 dtk_css_color_mix(guint32 c1, guint32 c2, double factor)
{
	if (factor < 0.0)
		factor = 0.0;
	if (factor > 1.0)
		factor = 1.0;
	float in1[4], in2[4], out[4];
	rgba_from_argb(c1, in1);
	rgba_from_argb(c2, in2);
	out[3] = clamp_unit((double)in1[3] + ((double)in2[3] - in1[3]) * factor);
	if (out[3] <= 0.0f) {
		out[0] = out[1] = out[2] = 0.0f;
	} else {
		double r1 = in1[0] * in1[3], r2 = in2[0] * in2[3];
		double g1 = in1[1] * in1[3], g2 = in2[1] * in2[3];
		double b1 = in1[2] * in1[3], b2 = in2[2] * in2[3];
		out[0] = clamp_unit((r1 + (r2 - r1) * factor) / out[3]);
		out[1] = clamp_unit((g1 + (g2 - g1) * factor) / out[3]);
		out[2] = clamp_unit((b1 + (b2 - b1) * factor) / out[3]);
	}
	return rgba_to_argb(out);
}

gboolean dtk_css_color_parse_hex(const char *hex, guint32 *argb)
{
	if (!hex || !argb)
		return FALSE;
	gsize len = strlen(hex);
	if (len == 3 || len == 4) {
		guint v[4] = { 0, 0, 0, 255 };
		for (gsize i = 0; i < len; i++) {
			if (!g_ascii_isxdigit(hex[i]))
				return FALSE;
			int d = g_ascii_xdigit_value(hex[i]);
			v[i] = (guint)(d * 16 + d);
		}
		*argb = argb_make((guint8)v[3], (guint8)v[0], (guint8)v[1], (guint8)v[2]);
		return TRUE;
	}
	if (len != 6 && len != 8)
		return FALSE;
	guint v[4] = { 0, 0, 0, 255 };
	for (gsize i = 0; i < len / 2; i++) {
		char hi = hex[i * 2], lo = hex[i * 2 + 1];
		if (!g_ascii_isxdigit(hi) || !g_ascii_isxdigit(lo))
			return FALSE;
		v[i] = (guint)(g_ascii_xdigit_value(hi) * 16 + g_ascii_xdigit_value(lo));
	}
	*argb = argb_make((guint8)v[3], (guint8)v[0], (guint8)v[1], (guint8)v[2]);
	return TRUE;
}

typedef struct {
	const char *name;
	guint32 argb;
} CssNamedColor;

static const CssNamedColor named_colors[] = {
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

gboolean dtk_css_color_named(const char *name, guint32 *argb)
{
	if (!name || !argb)
		return FALSE;
	for (gsize i = 0; i < G_N_ELEMENTS(named_colors); i++) {
		if (g_ascii_strcasecmp(name, named_colors[i].name) == 0) {
			*argb = named_colors[i].argb;
			return TRUE;
		}
	}
	return FALSE;
}

gboolean dtk_css_color_parse_rgb_function(const char *inner, gboolean has_alpha_name,
					  guint32 *argb)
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
	*argb = argb_make(a, r, g, b);
	return TRUE;
}
