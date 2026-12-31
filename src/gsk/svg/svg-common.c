/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK SVG value parsing: affine matrices, lengths, colors, paints, CSS
 * property application, style inheritance, transforms and state/time lists.
 */
#include "svg-private.h"
#include "gtkcss-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ */
/* Matrix                                                              */
/* ------------------------------------------------------------------ */

DtkSvgMatrix dtk_svg_matrix_multiply(const DtkSvgMatrix *a, const DtkSvgMatrix *b)
{
	DtkSvgMatrix r;
	r.a = a->a * b->a + a->c * b->b;
	r.c = a->a * b->c + a->c * b->d;
	r.e = a->a * b->e + a->c * b->f + a->e;
	r.b = a->b * b->a + a->d * b->b;
	r.d = a->b * b->c + a->d * b->d;
	r.f = a->b * b->e + a->d * b->f + a->f;
	return r;
}

DtkSvgMatrix dtk_svg_matrix_translate(double tx, double ty)
{
	return (DtkSvgMatrix){ 1, 0, 0, 1, tx, ty };
}

DtkSvgMatrix dtk_svg_matrix_scale(double sx, double sy)
{
	return (DtkSvgMatrix){ sx, 0, 0, sy, 0, 0 };
}

DtkSvgMatrix dtk_svg_matrix_rotate(double degrees)
{
	double rad = degrees * M_PI / 180.0;
	double c = cos(rad), s = sin(rad);
	return (DtkSvgMatrix){ c, s, -s, c, 0, 0 };
}

DtkSvgMatrix dtk_svg_matrix_skew(double ax, double ay)
{
	return (DtkSvgMatrix){ 1, tan(ay * M_PI / 180.0), tan(ax * M_PI / 180.0), 1, 0, 0 };
}

DtkSvgMatrix dtk_svg_matrix_rotate_around(double degrees, double cx, double cy)
{
	DtkSvgMatrix t1 = dtk_svg_matrix_translate(cx, cy);
	DtkSvgMatrix r = dtk_svg_matrix_rotate(degrees);
	DtkSvgMatrix t2 = dtk_svg_matrix_translate(-cx, -cy);
	DtkSvgMatrix tr = dtk_svg_matrix_multiply(&t1, &r);
	return dtk_svg_matrix_multiply(&tr, &t2);
}

gboolean dtk_svg_matrix_invert(const DtkSvgMatrix *m, DtkSvgMatrix *out)
{
	double det = m->a * m->d - m->b * m->c;
	if (!isfinite(det) || fabs(det) < 1e-18)
		return FALSE;
	DtkSvgMatrix inv;
	inv.a = m->d / det;
	inv.b = -m->b / det;
	inv.c = -m->c / det;
	inv.d = m->a / det;
	inv.e = -(inv.a * m->e + inv.c * m->f);
	inv.f = -(inv.b * m->e + inv.d * m->f);
	*out = inv;
	return TRUE;
}

void dtk_svg_matrix_apply(const DtkSvgMatrix *m, double x, double y, double *ox, double *oy)
{
	if (ox)
		*ox = m->a * x + m->c * y + m->e;
	if (oy)
		*oy = m->b * x + m->d * y + m->f;
}

void dtk_svg_matrix_bounds(const DtkSvgMatrix *m, double x, double y, double w, double h,
			   double *minx, double *miny, double *maxx, double *maxy)
{
	double xs[4], ys[4];
	const double cx[4] = { x, x + w, x + w, x };
	const double cy[4] = { y, y, y + h, y + h };
	for (int i = 0; i < 4; i++) {
		dtk_svg_matrix_apply(m, cx[i], cy[i], &xs[i], &ys[i]);
		if (!isfinite(xs[i]) || !isfinite(ys[i])) {
			*minx = *miny = *maxx = *maxy = 0;
			return;
		}
	}
	*minx = xs[0]; *maxx = xs[0]; *miny = ys[0]; *maxy = ys[0];
	for (int i = 1; i < 4; i++) {
		if (xs[i] < *minx) *minx = xs[i];
		if (xs[i] > *maxx) *maxx = xs[i];
		if (ys[i] < *miny) *miny = ys[i];
		if (ys[i] > *maxy) *maxy = ys[i];
	}
}

double dtk_svg_matrix_scale_factor(const DtkSvgMatrix *m)
{
	double det = fabs(m->a * m->d - m->b * m->c);
	return isfinite(det) ? sqrt(det) : 1.0;
}

int dtk_svg_matrix_css_category(const DtkSvgMatrix *m)
{
	/* Matches GskTransformCategory ordering. */
	if (m->a == 1 && m->b == 0 && m->c == 0 && m->d == 1) {
		if (m->e == 0 && m->f == 0)
			return 0; /* identity */
		return 1; /* 2d translate */
	}
	if (m->b == 0 && m->c == 0)
		return 2; /* 2d affine */
	return 3; /* 2d */
}

/* ------------------------------------------------------------------ */
/* Numbers, lengths, angles, times                                     */
/* ------------------------------------------------------------------ */

gboolean svg_parse_number(const char *s, double *out, const char **end)
{
	if (!s)
		return FALSE;
	while (*s && g_ascii_isspace(*s))
		s++;
	char *e = NULL;
	double v = g_ascii_strtod(s, &e);
	if (e == s || !isfinite(v))
		return FALSE;
	if (out)
		*out = v;
	if (end)
		*end = e;
	return TRUE;
}

gboolean svg_parse_length(const char *s, double reference, double font_size, double *out)
{
	if (!s)
		return FALSE;
	while (*s && g_ascii_isspace(*s))
		s++;
	char *end = NULL;
	double v = g_ascii_strtod(s, &end);
	if (end == s || !isfinite(v))
		return FALSE;
	while (*end && g_ascii_isspace(*end))
		end++;
	double val = v;
	if (*end == '%') {
		val = v * reference / 100.0;
		end++;
	} else if (!strncmp(end, "px", 2)) {
		end += 2;
	} else if (!strncmp(end, "pt", 2)) {
		val = v * 96.0 / 72.0;
		end += 2;
	} else if (!strncmp(end, "pc", 2)) {
		val = v * 16.0;
		end += 2;
	} else if (!strncmp(end, "mm", 2)) {
		val = v * 96.0 / 25.4;
		end += 2;
	} else if (!strncmp(end, "cm", 2)) {
		val = v * 96.0 / 2.54;
		end += 2;
	} else if (!strncmp(end, "in", 2)) {
		val = v * 96.0;
		end += 2;
	} else if (!strncmp(end, "em", 2)) {
		val = v * (font_size > 0 ? font_size : 16.0);
		end += 2;
	} else if (!strncmp(end, "ex", 2)) {
		val = v * (font_size > 0 ? font_size : 16.0) * 0.5;
		end += 2;
	} else if (!strncmp(end, "rem", 3)) {
		val = v * 16.0;
		end += 3;
	} else if (!strncmp(end, "q", 1) && !g_ascii_isalpha(end[1])) {
		val = v * 96.0 / 101.6;
		end++;
	}
	while (*end && g_ascii_isspace(*end))
		end++;
	if (*end != '\0')
		return FALSE;
	if (!isfinite(val))
		return FALSE;
	if (out)
		*out = val;
	return TRUE;
}

gboolean svg_parse_angle(const char *s, double *degrees)
{
	double *out = degrees;
	if (!s)
		return FALSE;
	while (*s && g_ascii_isspace(*s))
		s++;
	char *end = NULL;
	double v = g_ascii_strtod(s, &end);
	if (end == s || !isfinite(v))
		return FALSE;
	while (*end && g_ascii_isspace(*end))
		end++;
	if (!strncmp(end, "rad", 3)) {
		v = v * 180.0 / M_PI;
		end += 3;
	} else if (!strncmp(end, "grad", 4)) {
		v = v * 0.9;
		end += 4;
	} else if (!strncmp(end, "deg", 3)) {
		end += 3;
	} else if (*end == 't' && !strncmp(end, "turn", 4)) {
		v = v * 360.0;
		end += 4;
	}
	while (*end && g_ascii_isspace(*end))
		end++;
	if (*end != '\0')
		return FALSE;
	if (out)
		*out = v;
	return TRUE;
}

gboolean svg_parse_time_us(const char *s, double *out_us, gboolean *indefinite)
{
	if (indefinite)
		*indefinite = FALSE;
	if (!s)
		return FALSE;
	while (*s && g_ascii_isspace(*s))
		s++;
	if (!strncmp(s, "indefinite", 10)) {
		if (indefinite)
			*indefinite = TRUE;
		if (out_us)
			*out_us = -1.0;
		return TRUE;
	}
	char *end = NULL;
	double v = g_ascii_strtod(s, &end);
	if (end == s || !isfinite(v))
		return FALSE;
	while (*end && g_ascii_isspace(*end))
		end++;
	double mult = 1000000.0; /* seconds default */
	if (!strncmp(end, "ms", 2)) {
		mult = 1000.0;
		end += 2;
	} else if (*end == 's') {
		mult = 1000000.0;
		end++;
	} else if (!strncmp(end, "min", 3)) {
		mult = 60000000.0;
		end += 3;
	} else if (*end == 'h') {
		mult = 3600000000.0;
		end++;
	}
	while (*end && g_ascii_isspace(*end))
		end++;
	if (*end != '\0')
		return FALSE;
	if (out_us)
		*out_us = v * mult;
	return TRUE;
}

gboolean svg_parse_number_list(const char *s, double *out, guint max, guint *n_out)
{
	if (!s)
		return FALSE;
	if (n_out)
		*n_out = 0;
	guint n = 0;
	const char *p = s;
	while (*p) {
		while (*p && (g_ascii_isspace(*p) || *p == ','))
			p++;
		if (!*p)
			break;
		char *end = NULL;
		double v = g_ascii_strtod(p, &end);
		if (end == p || !isfinite(v))
			return FALSE;
		if (n < max && out)
			out[n] = v;
		n++;
		p = end;
	}
	if (n_out)
		*n_out = n;
	return n > 0;
}

static gboolean parse_transform_op(const char *name, const double *v, int nv, DtkSvgMatrix *out)
{
	if (!strcmp(name, "matrix")) {
		if (nv != 6)
			return FALSE;
		*out = (DtkSvgMatrix){ v[0], v[1], v[2], v[3], v[4], v[5] };
	} else if (!strcmp(name, "translate")) {
		if (nv != 1 && nv != 2)
			return FALSE;
		*out = dtk_svg_matrix_translate(v[0], nv == 2 ? v[1] : 0.0);
	} else if (!strcmp(name, "scale")) {
		if (nv != 1 && nv != 2)
			return FALSE;
		*out = dtk_svg_matrix_scale(v[0], nv == 2 ? v[1] : v[0]);
	} else if (!strcmp(name, "rotate")) {
		if (nv != 1 && nv != 3)
			return FALSE;
		if (nv == 3)
			*out = dtk_svg_matrix_rotate_around(v[0], v[1], v[2]);
		else
			*out = dtk_svg_matrix_rotate(v[0]);
	} else if (!strcmp(name, "skewX")) {
		if (nv != 1)
			return FALSE;
		*out = dtk_svg_matrix_skew(v[0], 0.0);
	} else if (!strcmp(name, "skewY")) {
		if (nv != 1)
			return FALSE;
		*out = dtk_svg_matrix_skew(0.0, v[0]);
	} else {
		return FALSE;
	}
	return TRUE;
}

gboolean svg_parse_transform(const char *s, DtkSvgMatrix *out)
{
	DtkSvgMatrix m = { 1, 0, 0, 1, 0, 0 };
	if (!s)
		return FALSE;
	const char *p = s;
	while (*p) {
		while (*p && (g_ascii_isspace(*p) || *p == ','))
			p++;
		if (!*p)
			break;
		const char *name_start = p;
		while (*p && g_ascii_isalpha(*p))
			p++;
		if (p == name_start)
			return FALSE;
		char *name = g_strndup(name_start, (gsize)(p - name_start));
		while (*p && g_ascii_isspace(*p))
			p++;
		if (*p != '(') {
			g_free(name);
			return FALSE;
		}
		p++;
		double vals[6];
		int nv = 0;
		while (*p) {
			while (*p && (g_ascii_isspace(*p) || *p == ','))
				p++;
			if (*p == ')') {
				p++;
				break;
			}
			char *end = NULL;
			double v = g_ascii_strtod(p, &end);
			if (end == p || !isfinite(v) || nv >= 6) {
				g_free(name);
				return FALSE;
			}
			vals[nv++] = v;
			p = end;
		}
		if (*p == '\0' && (p == s || p[-1] != ')')) {
			/* missing closing parenthesis */
		}
		DtkSvgMatrix op;
		gboolean ok = parse_transform_op(name, vals, nv, &op);
		g_free(name);
		if (!ok)
			return FALSE;
		m = dtk_svg_matrix_multiply(&m, &op);
	}
	if (out)
		*out = m;
	return TRUE;
}

void svg_parse_viewbox(const char *s, double *x, double *y, double *w, double *h)
{
	double v[4];
	guint n = 0;
	if (x) *x = 0;
	if (y) *y = 0;
	if (w) *w = 0;
	if (h) *h = 0;
	if (!svg_parse_number_list(s, v, 4, &n) || n < 4)
		return;
	if (x) *x = v[0];
	if (y) *y = v[1];
	if (w) *w = v[2] > 0 ? v[2] : 0;
	if (h) *h = v[3] > 0 ? v[3] : 0;
}

gboolean svg_parse_preserve_aspect_ratio(const char *s, int *out)
{
	int align = 5; /* xMidYMid */
	int slice = 0;
	if (!s) {
		if (out) *out = align;
		return TRUE;
	}
	char **tokens = g_strsplit_set(s, " \t\r\n", -1);
	int state = 0;
	for (int i = 0; tokens && tokens[i]; i++) {
		const char *t = tokens[i];
		if (!*t)
			continue;
		if (!strcmp(t, "defer")) {
			continue;
		} else if (!strcmp(t, "none")) {
			if (state != 0) { g_strfreev(tokens); return FALSE; }
			align = 0; state = 1;
		} else if (!strcmp(t, "xMinYMin")) { align = 1; state = 1; }
		else if (!strcmp(t, "xMidYMin")) { align = 2; state = 1; }
		else if (!strcmp(t, "xMaxYMin")) { align = 3; state = 1; }
		else if (!strcmp(t, "xMinYMid")) { align = 4; state = 1; }
		else if (!strcmp(t, "xMidYMid")) { align = 5; state = 1; }
		else if (!strcmp(t, "xMaxYMid")) { align = 6; state = 1; }
		else if (!strcmp(t, "xMinYMax")) { align = 7; state = 1; }
		else if (!strcmp(t, "xMidYMax")) { align = 8; state = 1; }
		else if (!strcmp(t, "xMaxYMax")) { align = 9; state = 1; }
		else if (!strcmp(t, "meet")) { slice = 0; state = 2; }
		else if (!strcmp(t, "slice")) { slice = 1; state = 2; }
		else { g_strfreev(tokens); return FALSE; }
	}
	g_strfreev(tokens);
	if (out)
		*out = align | (slice ? 16 : 0);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Colors, symbolic colors and paints                                  */
/* ------------------------------------------------------------------ */

void svg_default_symbolic_colors(GdkRGBA out[5])
{
	GdkRGBA defaults[5] = {
		{ 0.7450980392156863, 0.7450980392156863, 0.7450980392156863, 1.0 },
		{ 0.796887159533074, 0.0, 0.0, 1.0 },
		{ 0.9570458533607996, 0.47266346227206835, 0.2421911955443656, 1.0 },
		{ 0.3046921492332342, 0.6015716792553597, 0.023437857633325704, 1.0 },
		{ 0.208, 0.518, 0.894, 1.0 },
	};
	memcpy(out, defaults, sizeof(defaults));
}

static int symbolic_from_name(const char *s, gboolean gpa_mode)
{
	if (!s)
		return -1;
	if (!g_ascii_strcasecmp(s, "foreground") ||
	    !g_ascii_strcasecmp(s, "symbolicforeground"))
		return SVG_SYMBOLIC_FOREGROUND;
	if (!g_ascii_strcasecmp(s, "error") || !g_ascii_strcasecmp(s, "symbolicerror"))
		return SVG_SYMBOLIC_ERROR;
	if (!g_ascii_strcasecmp(s, "warning") || !g_ascii_strcasecmp(s, "symbolicwarning"))
		return SVG_SYMBOLIC_WARNING;
	if (!g_ascii_strcasecmp(s, "success") || !g_ascii_strcasecmp(s, "symbolicsuccess"))
		return SVG_SYMBOLIC_SUCCESS;
	if (!g_ascii_strcasecmp(s, "accent") || !g_ascii_strcasecmp(s, "symbolicaccent"))
		return SVG_SYMBOLIC_ACCENT;
	(void)gpa_mode;
	return -1;
}

gboolean svg_parse_color(const char *s, GdkRGBA *out, gboolean *is_current, int *symbolic,
			 gboolean *is_none)
{
	if (is_current) *is_current = FALSE;
	if (symbolic) *symbolic = -1;
	if (is_none) *is_none = FALSE;
	if (out) *out = (GdkRGBA){ 0, 0, 0, 1 };
	if (!s)
		return FALSE;
	char *trimmed = g_strdup(s);
	g_strstrip(trimmed);
	gboolean ok = FALSE;
	if (!g_ascii_strcasecmp(trimmed, "none")) {
		if (is_none) *is_none = TRUE;
		ok = TRUE;
	} else if (!g_ascii_strcasecmp(trimmed, "currentcolor")) {
		if (is_current) *is_current = TRUE;
		ok = TRUE;
	} else if (!g_ascii_strcasecmp(trimmed, "transparent")) {
		if (out) *out = (GdkRGBA){ 0, 0, 0, 0 };
		ok = TRUE;
	} else {
		int sym = symbolic_from_name(trimmed, FALSE);
		if (sym >= 0) {
			if (symbolic) *symbolic = sym;
			ok = TRUE;
		} else {
			guint32 argb = 0;
			if (dtk_css_parse_color(trimmed, &argb)) {
				if (out)
					*out = (GdkRGBA){
						((argb >> 16) & 0xff) / 255.0f,
						((argb >> 8) & 0xff) / 255.0f,
						(argb & 0xff) / 255.0f,
						((argb >> 24) & 0xff) / 255.0f
					};
				ok = TRUE;
			}
		}
	}
	g_free(trimmed);
	return ok;
}

void svg_paint_init_none(SvgPaint *p)
{
	if (!p)
		return;
	memset(p, 0, sizeof(*p));
	p->kind = SVG_PAINT_NONE;
	p->color = (GdkRGBA){ 0, 0, 0, 1 };
	p->fallback = (GdkRGBA){ 0, 0, 0, 1 };
	p->symbolic = -1;
}

void svg_paint_clear(SvgPaint *p)
{
	if (!p)
		return;
	g_free(p->url);
	svg_paint_init_none(p);
}

void svg_paint_copy(SvgPaint *dst, const SvgPaint *src)
{
	if (!dst || !src)
		return;
	*dst = *src;
	dst->url = src->url ? g_strdup(src->url) : NULL;
}

/* Extract id from url(#foo), url("#foo") or url('#foo'). */
static char *parse_url_id(const char *value, const char **rest)
{
	if (rest)
		*rest = NULL;
	if (!value)
		return NULL;
	while (*value && g_ascii_isspace(*value))
		value++;
	if (g_ascii_strncasecmp(value, "url(", 4) != 0)
		return NULL;
	value += 4;
	while (*value && g_ascii_isspace(*value))
		value++;
	char quote = 0;
	if (*value == '"' || *value == '\'')
		quote = *value++;
	const char *start = value;
	const char *p = value;
	while (*p) {
		if (quote) {
			if (*p == quote)
				break;
		} else if (*p == ')' || g_ascii_isspace(*p)) {
			break;
		}
		p++;
	}
	char *inside = g_strndup(start, (gsize)(p - start));
	if (quote && *p == quote)
		p++;
	while (*p && g_ascii_isspace(*p))
		p++;
	if (*p == ')')
		p++;
	if (rest)
		*rest = p;
	/* strip leading '#' if present */
	char *id = inside;
	if (*id == '#')
		memmove(id, id + 1, strlen(id));
	if (!*id) {
		g_free(inside);
		return NULL;
	}
	return id;
}

gboolean svg_paint_parse(SvgPaint *p, const char *value, gboolean gpa_mode)
{
	if (!p)
		return FALSE;
	svg_paint_init_none(p);
	if (!value)
		return FALSE;
	char *trimmed = g_strdup(value);
	g_strstrip(trimmed);
	if (!*trimmed) {
		g_free(trimmed);
		return FALSE;
	}
	gboolean ok = FALSE;
	const char *rest = NULL;
	char *id = parse_url_id(trimmed, &rest);
	if (id) {
		if (!strncmp(id, "gpa:", 4)) {
			int sym = symbolic_from_name(id + 4, TRUE);
			if (sym >= 0) {
				p->kind = SVG_PAINT_SYMBOLIC;
				p->symbolic = sym;
				ok = TRUE;
			}
		} else {
			p->kind = SVG_PAINT_URL;
			p->url = g_strdup(id);
			ok = TRUE;
		}
		if (ok && rest) {
			while (*rest && g_ascii_isspace(*rest))
				rest++;
			if (*rest && strcmp(rest, "none")) {
				GdkRGBA fb;
				gboolean is_cur = FALSE, is_none = FALSE;
				int sym = -1;
				if (svg_parse_color(rest, &fb, &is_cur, &sym, &is_none) && !is_none &&
				    !is_cur && sym < 0) {
					p->has_fallback = TRUE;
					p->fallback = fb;
				}
			}
		}
		g_free(id);
	}
	if (!ok) {
		gboolean is_cur = FALSE, is_none = FALSE;
		int sym = -1;
		GdkRGBA c;
		if (svg_parse_color(trimmed, &c, &is_cur, &sym, &is_none)) {
			if (is_none) {
				p->kind = SVG_PAINT_NONE;
			} else if (is_cur) {
				p->kind = SVG_PAINT_CURRENT_COLOR;
			} else if (sym >= 0) {
				p->kind = SVG_PAINT_SYMBOLIC;
				p->symbolic = sym;
			} else {
				p->kind = SVG_PAINT_COLOR;
				p->color = c;
			}
			ok = TRUE;
		} else if (gpa_mode) {
			int gsym = symbolic_from_name(trimmed, TRUE);
			if (gsym >= 0) {
				p->kind = SVG_PAINT_SYMBOLIC;
				p->symbolic = gsym;
				ok = TRUE;
			}
		}
	}
	g_free(trimmed);
	return ok;
}

gboolean svg_paint_is_symbolic(const SvgPaint *p)
{
	if (!p)
		return FALSE;
	return p->kind == SVG_PAINT_SYMBOLIC || p->kind == SVG_PAINT_CURRENT_COLOR;
}

GdkRGBA svg_resolve_color_paint(const SvgPaint *p, const SvgStyle *style,
				const GdkRGBA *colors, gsize n_colors, gboolean *is_visible)
{
	GdkRGBA result = { 0, 0, 0, 0 };
	gboolean visible = FALSE;
	if (p) {
		switch (p->kind) {
		case SVG_PAINT_COLOR:
			result = p->color;
			visible = TRUE;
			break;
		case SVG_PAINT_CURRENT_COLOR:
			if (style && style->color.kind != SVG_PAINT_CURRENT_COLOR) {
				result = svg_resolve_color_paint(&style->color, NULL, colors,
								 n_colors, &visible);
			} else {
				result = (GdkRGBA){ 0, 0, 0, 1 };
				visible = TRUE;
			}
			break;
		case SVG_PAINT_SYMBOLIC: {
			GdkRGBA defaults[5];
			svg_default_symbolic_colors(defaults);
			int idx = p->symbolic;
			if (idx < 0 || idx > 4)
				idx = 0;
			if (colors && (gsize)idx < n_colors)
				result = colors[idx];
			else
				result = defaults[idx];
			visible = TRUE;
			break;
		}
		case SVG_PAINT_URL:
			if (p->has_fallback) {
				result = p->fallback;
				visible = TRUE;
			}
			break;
		case SVG_PAINT_NONE:
		default:
			break;
		}
	}
	if (result.alpha <= 0.0f)
		visible = FALSE;
	if (is_visible)
		*is_visible = visible;
	return result;
}

/* ------------------------------------------------------------------ */
/* State names and gpa state lists                                     */
/* ------------------------------------------------------------------ */

static gboolean valid_state_name(const char *name)
{
	if (!name || !*name)
		return FALSE;
	if (!strcmp(name, "all") || !strcmp(name, "none") || !strcmp(name, "not"))
		return FALSE;
	if (!g_ascii_isalpha(name[0]))
		return FALSE;
	for (const char *p = name; *p; p++) {
		if (!(g_ascii_isalnum(*p) || *p == '-'))
			return FALSE;
	}
	return TRUE;
}

gboolean svg_parse_state_names(SvgDocument *doc, const char *text)
{
	if (!doc || !text)
		return FALSE;
	char **tokens = g_strsplit_set(text, " \t\r\n", -1);
	GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
	gboolean ok = TRUE;
	for (int i = 0; tokens && tokens[i]; i++) {
		if (!*tokens[i])
			continue;
		if (!valid_state_name(tokens[i])) {
			ok = FALSE;
			break;
		}
		for (guint j = 0; j < names->len; j++) {
			if (!strcmp(g_ptr_array_index(names, j), tokens[i])) {
				ok = FALSE;
				break;
			}
		}
		if (!ok)
			break;
		g_ptr_array_add(names, g_strdup(tokens[i]));
	}
	g_strfreev(tokens);
	if (!ok) {
		g_ptr_array_free(names, TRUE);
		return FALSE;
	}
	if (doc->state_names) {
		g_strfreev(doc->state_names);
		doc->state_names = NULL;
		doc->n_state_names = 0;
	}
	doc->state_names = g_new0(char *, names->len + 1);
	for (guint i = 0; i < names->len; i++)
		doc->state_names[i] = g_strdup(g_ptr_array_index(names, i));
	doc->n_state_names = names->len;
	g_ptr_array_free(names, TRUE);
	return TRUE;
}

int svg_find_state_name(const SvgDocument *doc, const char *name)
{
	if (!doc || !name)
		return -1;
	for (guint i = 0; i < doc->n_state_names; i++) {
		if (doc->state_names[i] && !strcmp(doc->state_names[i], name))
			return (int)i;
	}
	return -1;
}

gboolean svg_parse_states(const SvgDocument *doc, const char *text, guint64 *states)
{
	if (!doc || !text || !states)
		return FALSE;
	const char *p = text;
	while (*p && g_ascii_isspace(*p))
		p++;
	if (!strncmp(p, "all", 3) && (g_ascii_isspace(p[3]) || !p[3])) {
		*states = ~(guint64)0;
		return TRUE;
	}
	if (!strncmp(p, "none", 4) && (g_ascii_isspace(p[4]) || !p[4])) {
		*states = 0;
		return TRUE;
	}
	gboolean negated = FALSE;
	if (!strncmp(p, "not", 3) && g_ascii_isspace(p[3])) {
		negated = TRUE;
		p += 3;
	}
	guint64 mask = 0;
	gboolean any = FALSE;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		const char *start = p;
		while (*p && !g_ascii_isspace(*p))
			p++;
		char *tok = g_strndup(start, (gsize)(p - start));
		char *end = NULL;
		long v = strtol(tok, &end, 10);
		if (end && *end == '\0' && end != tok) {
			if (v < 0 || v > 63) {
				g_free(tok);
				return FALSE;
			}
			mask |= ((guint64)1) << (unsigned)v;
			any = TRUE;
		} else {
			int idx = svg_find_state_name(doc, tok);
			if (idx < 0 || idx > 63) {
				g_free(tok);
				return FALSE;
			}
			mask |= ((guint64)1) << (unsigned)idx;
			any = TRUE;
		}
		g_free(tok);
	}
	if (any && negated)
		mask = ~mask;
	if (negated && !any)
		return FALSE;
	*states = mask;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Style                                                               */
/* ------------------------------------------------------------------ */

void svg_style_init_default(SvgStyle *style)
{
	memset(style, 0, sizeof(*style));
	svg_paint_init_none(&style->fill);
	style->fill.kind = SVG_PAINT_COLOR;
	style->fill.color = (GdkRGBA){ 0, 0, 0, 1 };
	svg_paint_init_none(&style->stroke);
	svg_paint_init_none(&style->color);
	style->color.kind = SVG_PAINT_COLOR;
	style->color.color = (GdkRGBA){ 0, 0, 0, 1 };
	style->fill_opacity = 1.0;
	style->stroke_opacity = 1.0;
	style->opacity = 1.0;
	style->stroke_width = 1.0;
	style->stroke_minwidth = 25.0; /* upstream default percentage-ish? keep nominal */
	style->have_stroke_minmax = FALSE;
	style->miter_limit = 4.0;
	style->fill_rule = GSK_FILL_RULE_WINDING;
	style->line_cap = GSK_LINE_CAP_BUTT;
	style->line_join = GSK_LINE_JOIN_MITER;
	style->visibility = 0;
	style->font_size = 16;
	style->font_weight = 400;
	style->text_anchor = 0;
	style->dominant_baseline = 0;
	style->vector_effect = 0;
	svg_paint_init_none(&style->stop_color);
	style->stop_color.kind = SVG_PAINT_COLOR;
	style->stop_color.color = (GdkRGBA){ 0, 0, 0, 1 };
	style->stop_opacity = 1.0;
}

void svg_style_clear(SvgStyle *style)
{
	if (!style)
		return;
	svg_paint_clear(&style->fill);
	svg_paint_clear(&style->stroke);
	svg_paint_clear(&style->color);
	svg_paint_clear(&style->stop_color);
	g_free(style->dash);
	g_free(style->clip_path);
	g_free(style->mask);
	memset(style, 0, sizeof(*style));
}

static void copy_paint_into(SvgPaint *dst, const SvgPaint *src)
{
	svg_paint_clear(dst);
	svg_paint_copy(dst, src);
}

void svg_style_inherit(SvgStyle *style, const SvgStyle *parent)
{
	svg_style_init_default(style);
	if (!parent)
		return;
	copy_paint_into(&style->fill, &parent->fill);
	copy_paint_into(&style->stroke, &parent->stroke);
	copy_paint_into(&style->color, &parent->color);
	style->fill_opacity = parent->fill_opacity;
	style->stroke_opacity = parent->stroke_opacity;
	style->stroke_width = parent->stroke_width;
	style->stroke_minwidth = parent->stroke_minwidth;
	style->stroke_maxwidth = parent->stroke_maxwidth;
	style->have_stroke_minmax = parent->have_stroke_minmax;
	style->miter_limit = parent->miter_limit;
	style->n_dash = parent->n_dash;
	g_free(style->dash);
	if (parent->n_dash && parent->dash) {
		style->dash = g_new(double, parent->n_dash);
		memcpy(style->dash, parent->dash, sizeof(double) * parent->n_dash);
	}
	style->dash_offset = parent->dash_offset;
	style->fill_rule = parent->fill_rule;
	style->line_cap = parent->line_cap;
	style->line_join = parent->line_join;
	style->visibility = parent->visibility;
	style->font_size = parent->font_size;
	style->font_weight = parent->font_weight;
	style->font_italic = parent->font_italic;
	style->font_monospace = parent->font_monospace;
	style->text_anchor = parent->text_anchor;
	style->dominant_baseline = parent->dominant_baseline;
	copy_paint_into(&style->stop_color, &parent->stop_color);
	style->stop_opacity = parent->stop_opacity;
	/* non-inherited values keep defaults: opacity=1, display, clip/mask */
}

static gboolean parse_opacity_value(const char *value, double *out)
{
	if (!value)
		return FALSE;
	char *trimmed = g_strdup(value);
	g_strstrip(trimmed);
	double v;
	const char *end = NULL;
	gboolean ok = FALSE;
	if (*trimmed && trimmed[strlen(trimmed) - 1] == '%') {
		if (svg_parse_number(trimmed, &v, &end) && end && *end == '%') {
			v /= 100.0;
			ok = TRUE;
		}
	} else if (svg_parse_number(trimmed, &v, &end) && end && *end == '\0') {
		ok = TRUE;
	}
	g_free(trimmed);
	if (!ok)
		return FALSE;
	if (v < 0.0) v = 0.0;
	if (v > 1.0) v = 1.0;
	*out = v;
	return TRUE;
}

static gboolean parse_url_property(const char *value, char **out)
{
	if (!value)
		return FALSE;
	char *trimmed = g_strdup(value);
	g_strstrip(trimmed);
	gboolean ok = TRUE;
	g_free(*out);
	*out = NULL;
	if (!g_ascii_strcasecmp(trimmed, "none")) {
		ok = TRUE;
	} else {
		const char *rest = NULL;
		char *id = parse_url_id(trimmed, &rest);
		if (id) {
			*out = id;
		} else {
			ok = FALSE;
		}
	}
	g_free(trimmed);
	return ok;
}

static gboolean parse_dasharray(const char *value, SvgStyle *style)
{
	char *trimmed = g_strdup(value ? value : "");
	g_strstrip(trimmed);
	if (!*trimmed || !g_ascii_strcasecmp(trimmed, "none")) {
		g_free(trimmed);
		g_free(style->dash);
		style->dash = NULL;
		style->n_dash = 0;
		return TRUE;
	}
	double vals[64];
	guint n = 0;
	const char *p = trimmed;
	gboolean ok = TRUE;
	while (*p) {
		while (*p && (g_ascii_isspace(*p) || *p == ','))
			p++;
		if (!*p)
			break;
		const char *start = p;
		while (*p && !g_ascii_isspace(*p) && *p != ',')
			p++;
		char *tok = g_strndup(start, (gsize)(p - start));
		double v;
		if (!svg_parse_length(tok, 1.0, style->font_size, &v) || v < 0.0 || n >= 64) {
			g_free(tok);
			ok = FALSE;
			break;
		}
		vals[n++] = v;
		g_free(tok);
	}
	g_free(trimmed);
	if (!ok)
		return FALSE;
	g_free(style->dash);
	style->dash = NULL;
	style->n_dash = 0;
	if (n > 0) {
		style->dash = g_new(double, n);
		memcpy(style->dash, vals, sizeof(double) * n);
		style->n_dash = n;
	}
	return TRUE;
}

double svg_style_effective_stroke_width(const SvgStyle *style, double weight)
{
	if (!style)
		return 1.0;
	double width = style->stroke_width;
	if (style->have_stroke_minmax) {
		if (weight < 1.0)
			weight = 1.0;
		if (weight < 400.0) {
			double f = (400.0 - weight) / (400.0 - 1.0);
			width = style->stroke_width + f * (style->stroke_minwidth - style->stroke_width);
		} else if (weight > 400.0) {
			double f = (weight - 400.0) / (1000.0 - 400.0);
			if (f > 1.0) f = 1.0;
			width = style->stroke_width + f * (style->stroke_maxwidth - style->stroke_width);
		}
	}
	if (width < 0.0 || !isfinite(width))
		return 0.0;
	return width;
}

gboolean svg_style_apply_property(SvgStyle *style, const char *name, const char *value,
				  SvgDocument *doc, SvgElement *el,
				  gboolean from_gpa)
{
	if (!style || !name || !value)
		return FALSE;
	(void)el;
	char *trimmed = g_strdup(value);
	g_strstrip(trimmed);
	double ref_w = doc ? (doc->has_viewbox ? doc->viewbox_w : doc->width) : 100.0;
	double ref_h = doc ? (doc->has_viewbox ? doc->viewbox_h : doc->height) : 100.0;
	double diag = sqrt((ref_w * ref_w + ref_h * ref_h) / 2.0);
	if (!(diag > 0.0))
		diag = 100.0;
	gboolean ok = TRUE;

	if (from_gpa && !strcmp(name, "gpa:fill")) {
		SvgPaint p;
		ok = svg_paint_parse(&p, trimmed, TRUE);
		if (ok) {
			svg_paint_clear(&style->fill);
			style->fill = p;
		}
	} else if (from_gpa && !strcmp(name, "gpa:stroke")) {
		SvgPaint p;
		ok = svg_paint_parse(&p, trimmed, TRUE);
		if (ok) {
			svg_paint_clear(&style->stroke);
			style->stroke = p;
		}
	} else if (from_gpa && !strcmp(name, "gpa:stroke-width")) {
		double v[3];
		guint nv = 0;
		if (svg_parse_number_list(trimmed, v, 3, &nv) && nv == 3) {
			style->stroke_minwidth = v[0];
			style->stroke_width = v[1];
			style->stroke_maxwidth = v[2];
			style->have_stroke_minmax = TRUE;
		} else {
			ok = FALSE;
		}
	} else if (!strcmp(name, "gpa:stroke-minwidth")) {
		double v;
		if (svg_parse_length(trimmed, diag, style->font_size, &v)) {
			style->stroke_minwidth = v;
		} else {
			ok = FALSE;
		}
	} else if (!strcmp(name, "fill") || !strcmp(name, "stroke")) {
		SvgPaint p;
		ok = svg_paint_parse(&p, trimmed, FALSE);
		if (ok) {
			if (!strcmp(name, "fill")) {
				svg_paint_clear(&style->fill);
				style->fill = p;
			} else {
				svg_paint_clear(&style->stroke);
				style->stroke = p;
			}
		}
	} else if (!strcmp(name, "fill-opacity")) {
		ok = parse_opacity_value(trimmed, &style->fill_opacity);
	} else if (!strcmp(name, "stroke-opacity")) {
		ok = parse_opacity_value(trimmed, &style->stroke_opacity);
	} else if (!strcmp(name, "opacity")) {
		ok = parse_opacity_value(trimmed, &style->opacity);
	} else if (!strcmp(name, "color")) {
		SvgPaint p;
		if (svg_paint_parse(&p, trimmed, FALSE) && p.kind != SVG_PAINT_URL &&
		    p.kind != SVG_PAINT_NONE) {
			svg_paint_clear(&style->color);
			style->color = p;
		} else {
			svg_paint_clear(&p);
			ok = FALSE;
		}
	} else if (!strcmp(name, "fill-rule") || !strcmp(name, "clip-rule")) {
		if (!g_ascii_strcasecmp(trimmed, "nonzero"))
			style->fill_rule = GSK_FILL_RULE_WINDING;
		else if (!g_ascii_strcasecmp(trimmed, "evenodd"))
			style->fill_rule = GSK_FILL_RULE_EVEN_ODD;
		else
			ok = FALSE;
	} else if (!strcmp(name, "stroke-width")) {
		double v;
		if (svg_parse_length(trimmed, diag, style->font_size, &v) && v >= 0.0)
			style->stroke_width = v;
		else
			ok = FALSE;
	} else if (!strcmp(name, "stroke-linecap")) {
		if (!g_ascii_strcasecmp(trimmed, "butt"))
			style->line_cap = GSK_LINE_CAP_BUTT;
		else if (!g_ascii_strcasecmp(trimmed, "round"))
			style->line_cap = GSK_LINE_CAP_ROUND;
		else if (!g_ascii_strcasecmp(trimmed, "square"))
			style->line_cap = GSK_LINE_CAP_SQUARE;
		else
			ok = FALSE;
	} else if (!strcmp(name, "stroke-linejoin")) {
		if (!g_ascii_strcasecmp(trimmed, "miter"))
			style->line_join = GSK_LINE_JOIN_MITER;
		else if (!g_ascii_strcasecmp(trimmed, "round"))
			style->line_join = GSK_LINE_JOIN_ROUND;
		else if (!g_ascii_strcasecmp(trimmed, "bevel"))
			style->line_join = GSK_LINE_JOIN_BEVEL;
		else
			ok = FALSE;
	} else if (!strcmp(name, "stroke-miterlimit")) {
		double v;
		const char *end = NULL;
		if (svg_parse_number(trimmed, &v, &end) && end && *end == '\0' && v >= 1.0)
			style->miter_limit = v;
		else
			ok = FALSE;
	} else if (!strcmp(name, "stroke-dasharray")) {
		ok = parse_dasharray(trimmed, style);
	} else if (!strcmp(name, "stroke-dashoffset")) {
		double v;
		if (svg_parse_length(trimmed, diag, style->font_size, &v))
			style->dash_offset = v;
		else
			ok = FALSE;
	} else if (!strcmp(name, "display")) {
		style->display_none = !g_ascii_strcasecmp(trimmed, "none");
	} else if (!strcmp(name, "visibility")) {
		if (!g_ascii_strcasecmp(trimmed, "visible"))
			style->visibility = 0;
		else if (!g_ascii_strcasecmp(trimmed, "hidden"))
			style->visibility = 1;
		else if (!g_ascii_strcasecmp(trimmed, "collapse"))
			style->visibility = 2;
		else
			ok = FALSE;
	} else if (!strcmp(name, "font-size")) {
		double v;
		if (!g_ascii_strcasecmp(trimmed, "small")) style->font_size = 13;
		else if (!g_ascii_strcasecmp(trimmed, "medium")) style->font_size = 16;
		else if (!g_ascii_strcasecmp(trimmed, "large")) style->font_size = 18;
		else if (!g_ascii_strcasecmp(trimmed, "x-small")) style->font_size = 10;
		else if (!g_ascii_strcasecmp(trimmed, "x-large")) style->font_size = 24;
		else if (!g_ascii_strcasecmp(trimmed, "smaller")) style->font_size = (int)(style->font_size * 0.833);
		else if (!g_ascii_strcasecmp(trimmed, "larger")) style->font_size = (int)(style->font_size * 1.2);
		else if (svg_parse_length(trimmed, 16.0, style->font_size, &v) && v > 0.0)
			style->font_size = (int)lrint(v);
		else
			ok = FALSE;
	} else if (!strcmp(name, "font-weight")) {
		if (!g_ascii_strcasecmp(trimmed, "normal")) style->font_weight = 400;
		else if (!g_ascii_strcasecmp(trimmed, "bold")) style->font_weight = 700;
		else if (!g_ascii_strcasecmp(trimmed, "bolder")) style->font_weight = 700;
		else if (!g_ascii_strcasecmp(trimmed, "lighter")) style->font_weight = 300;
		else {
			double v;
			const char *end = NULL;
			if (svg_parse_number(trimmed, &v, &end) && end && *end == '\0' && v >= 1 && v <= 1000)
				style->font_weight = (int)lrint(v);
			else
				ok = FALSE;
		}
	} else if (!strcmp(name, "font-style")) {
		style->font_italic = !g_ascii_strcasecmp(trimmed, "italic") ||
				     !g_ascii_strcasecmp(trimmed, "oblique");
	} else if (!strcmp(name, "font-family")) {
		char *lower = g_ascii_strdown(trimmed, -1);
		style->font_monospace = strstr(lower, "mono") || strstr(lower, "courier") ||
					strstr(lower, "consolas") || strstr(lower, "code") ||
					strstr(lower, "fixed") || strstr(lower, "terminal");
		g_free(lower);
	} else if (!strcmp(name, "text-anchor")) {
		if (!g_ascii_strcasecmp(trimmed, "start")) style->text_anchor = 0;
		else if (!g_ascii_strcasecmp(trimmed, "middle")) style->text_anchor = 1;
		else if (!g_ascii_strcasecmp(trimmed, "end")) style->text_anchor = 2;
		else ok = FALSE;
	} else if (!strcmp(name, "dominant-baseline")) {
		if (!g_ascii_strcasecmp(trimmed, "auto") || !g_ascii_strcasecmp(trimmed, "alphabetic"))
			style->dominant_baseline = 0;
		else if (!g_ascii_strcasecmp(trimmed, "middle"))
			style->dominant_baseline = 1;
		else if (!g_ascii_strcasecmp(trimmed, "central"))
			style->dominant_baseline = 2;
		else if (!g_ascii_strcasecmp(trimmed, "hanging"))
			style->dominant_baseline = 3;
		else if (!g_ascii_strcasecmp(trimmed, "text-before-edge") ||
			 !g_ascii_strcasecmp(trimmed, "ideographic"))
			style->dominant_baseline = 4;
		else
			ok = FALSE;
	} else if (!strcmp(name, "stop-color")) {
		SvgPaint p;
		if (svg_paint_parse(&p, trimmed, FALSE) && p.kind != SVG_PAINT_URL &&
		    p.kind != SVG_PAINT_NONE) {
			svg_paint_clear(&style->stop_color);
			style->stop_color = p;
		} else {
			svg_paint_clear(&p);
			ok = FALSE;
		}
	} else if (!strcmp(name, "stop-opacity")) {
		ok = parse_opacity_value(trimmed, &style->stop_opacity);
	} else if (!strcmp(name, "clip-path")) {
		ok = parse_url_property(trimmed, &style->clip_path);
	} else if (!strcmp(name, "mask")) {
		ok = parse_url_property(trimmed, &style->mask);
	} else if (!strcmp(name, "vector-effect")) {
		style->vector_effect = !g_ascii_strcasecmp(trimmed, "non-scaling-stroke");
	} else if (!strcmp(name, "transform-origin") || !strcmp(name, "transform-box") ||
		   !strcmp(name, "stop-color-interpolation")) {
		/* accepted, handled elsewhere */
	} else {
		ok = FALSE;
	}
	g_free(trimmed);
	return ok;
}
