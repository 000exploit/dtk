/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK base value types: GdkRectangle and GdkRGBA. */
#include <gdk/gdk.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* GdkRectangle                                                        */
/* ------------------------------------------------------------------ */

static gpointer rectangle_copy(gpointer boxed)
{
	if (!boxed)
		return NULL;
	GdkRectangle *r = g_new(GdkRectangle, 1);
	*r = *(const GdkRectangle *)boxed;
	return r;
}

static void rectangle_free(gpointer boxed)
{
	g_free(boxed);
}

GType gdk_rectangle_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GdkRectangle", rectangle_copy,
						       rectangle_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

gboolean gdk_rectangle_equal(const GdkRectangle *rect1, const GdkRectangle *rect2)
{
	g_return_val_if_fail(rect1 != NULL, FALSE);
	g_return_val_if_fail(rect2 != NULL, FALSE);
	return rect1->x == rect2->x && rect1->y == rect2->y && rect1->width == rect2->width &&
	       rect1->height == rect2->height;
}

gboolean gdk_rectangle_intersect(const GdkRectangle *src1, const GdkRectangle *src2,
				 GdkRectangle *dest)
{
	g_return_val_if_fail(src1 != NULL, FALSE);
	g_return_val_if_fail(src2 != NULL, FALSE);
	int x1 = src1->x > src2->x ? src1->x : src2->x;
	int y1 = src1->y > src2->y ? src1->y : src2->y;
	int x2 = src1->x + src1->width, x2b = src2->x + src2->width;
	int y2 = src1->y + src1->height, y2b = src2->y + src2->height;
	if (x2b < x2)
		x2 = x2b;
	if (y2b < y2)
		y2 = y2b;
	if (x2 <= x1 || y2 <= y1) {
		if (dest)
			*dest = GDK_RECTANGLE_INIT(0, 0, 0, 0);
		return FALSE;
	}
	if (dest)
		*dest = GDK_RECTANGLE_INIT(x1, y1, x2 - x1, y2 - y1);
	return TRUE;
}

void gdk_rectangle_union(const GdkRectangle *src1, const GdkRectangle *src2, GdkRectangle *dest)
{
	g_return_if_fail(src1 != NULL);
	g_return_if_fail(src2 != NULL);
	int x1 = src1->x < src2->x ? src1->x : src2->x;
	int y1 = src1->y < src2->y ? src1->y : src2->y;
	int x2 = src1->x + src1->width, x2b = src2->x + src2->width;
	int y2 = src1->y + src1->height, y2b = src2->y + src2->height;
	if (x2b > x2)
		x2 = x2b;
	if (y2b > y2)
		y2 = y2b;
	if (dest)
		*dest = GDK_RECTANGLE_INIT(x1, y1, x2 - x1, y2 - y1);
}

gboolean gdk_rectangle_contains_point(const GdkRectangle *rect, int x, int y)
{
	g_return_val_if_fail(rect != NULL, FALSE);
	return x >= rect->x && y >= rect->y && x < rect->x + rect->width &&
	       y < rect->y + rect->height;
}

/* ------------------------------------------------------------------ */
/* GdkRGBA                                                             */
/* ------------------------------------------------------------------ */

static gpointer rgba_copy(gpointer boxed)
{
	GdkRGBA *c = g_new(GdkRGBA, 1);
	*c = *(const GdkRGBA *)boxed;
	return c;
}

GType gdk_rgba_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GdkRGBA", rgba_copy, g_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GdkRGBA *gdk_rgba_copy(const GdkRGBA *rgba)
{
	g_return_val_if_fail(rgba != NULL, NULL);
	GdkRGBA *c = g_new(GdkRGBA, 1);
	*c = *rgba;
	return c;
}

void gdk_rgba_free(GdkRGBA *rgba)
{
	g_free(rgba);
}

static gboolean parse_hex(GdkRGBA *rgba, const char *spec)
{
	size_t len = strlen(spec);
	if (len == 3 || len == 4) {
		guint v[4];
		for (size_t i = 0; i < len; i++) {
			if (!g_ascii_isxdigit(spec[i]))
				return FALSE;
			int d = g_ascii_xdigit_value(spec[i]);
			v[i] = (guint)(d * 16 + d);
		}
		rgba->red = (float)v[0] / 255.0f;
		rgba->green = (float)v[1] / 255.0f;
		rgba->blue = (float)v[2] / 255.0f;
		rgba->alpha = len == 4 ? (float)v[3] / 255.0f : 1.0f;
		return TRUE;
	}
	if (len != 6 && len != 8)
		return FALSE;
	guint v[4] = { 0, 0, 0, 255 };
	for (size_t i = 0; i < len / 2; i++) {
		char buf[3] = { spec[i * 2], spec[i * 2 + 1], 0 };
		if (!g_ascii_isxdigit(buf[0]) || !g_ascii_isxdigit(buf[1]))
			return FALSE;
		v[i] = (guint)strtoul(buf, NULL, 16);
	}
	rgba->red = (float)v[0] / 255.0f;
	rgba->green = (float)v[1] / 255.0f;
	rgba->blue = (float)v[2] / 255.0f;
	rgba->alpha = (float)v[3] / 255.0f;
	return TRUE;
}

gboolean gdk_rgba_parse(GdkRGBA *rgba, const char *spec)
{
	g_return_val_if_fail(rgba != NULL, FALSE);
	g_return_val_if_fail(spec != NULL, FALSE);
	if (spec[0] == '#')
		return parse_hex(rgba, spec + 1);
	static const struct {
		const char *name;
		guint32 argb;
	} named[] = {
		{ "transparent", 0x00000000 }, { "white", 0xffffffff },
		{ "black", 0xff000000 },       { "red", 0xffff0000 },
		{ "green", 0xff008000 },       { "blue", 0xff0000ff },
	};
	for (size_t i = 0; i < G_N_ELEMENTS(named); i++) {
		if (g_ascii_strcasecmp(spec, named[i].name) == 0) {
			guint32 v = named[i].argb;
			rgba->red = (float)((v >> 16) & 0xff) / 255.0f;
			rgba->green = (float)((v >> 8) & 0xff) / 255.0f;
			rgba->blue = (float)(v & 0xff) / 255.0f;
			rgba->alpha = (float)(v >> 24) / 255.0f;
			return TRUE;
		}
	}
	if (g_ascii_strncasecmp(spec, "rgb(", 4) == 0 ||
	    g_ascii_strncasecmp(spec, "rgba(", 5) == 0) {
		int n = 0;
		double c[4] = { 0, 0, 0, 1 };
		const char *p = strchr(spec, '(');
		if (!p)
			return FALSE;
		p++;
		while (n < 4) {
			while (*p == ' ' || *p == '\t')
				p++;
			char *end = NULL;
			double v = g_ascii_strtod(p, &end);
			if (end == p)
				break;
			if (*end == '%') {
				v /= 100.0;
				end++;
			} else if (n < 3) {
				v /= 255.0;
			}
			c[n++] = v;
			while (*end == ' ' || *end == '\t' || *end == ',')
				end++;
			if (*end == ')' || *end == '\0')
				break;
			p = end;
		}
		if (n < 3)
			return FALSE;
		rgba->red = (float)c[0];
		rgba->green = (float)c[1];
		rgba->blue = (float)c[2];
		rgba->alpha = n >= 4 ? (float)c[3] : 1.0f;
		return TRUE;
	}
	return FALSE;
}

gboolean gdk_rgba_equal(gconstpointer p1, gconstpointer p2)
{
	const GdkRGBA *a = p1, *b = p2;
	if (a == b)
		return TRUE;
	if (!a || !b)
		return FALSE;
	return fabsf(a->red - b->red) < 1e-4f && fabsf(a->green - b->green) < 1e-4f &&
	       fabsf(a->blue - b->blue) < 1e-4f && fabsf(a->alpha - b->alpha) < 1e-4f;
}

guint gdk_rgba_hash(gconstpointer p)
{
	const GdkRGBA *c = p;
	if (!c)
		return 0;
	guint h = 0;
	h = h * 31 + (guint)(c->red * 255.0f + 0.5f);
	h = h * 31 + (guint)(c->green * 255.0f + 0.5f);
	h = h * 31 + (guint)(c->blue * 255.0f + 0.5f);
	h = h * 31 + (guint)(c->alpha * 255.0f + 0.5f);
	return h;
}

char *gdk_rgba_to_string(const GdkRGBA *rgba)
{
	g_return_val_if_fail(rgba != NULL, NULL);
	return g_strdup_printf("rgb(%d,%d,%d)", (int)lrintf(rgba->red * 255.0f),
			       (int)lrintf(rgba->green * 255.0f),
			       (int)lrintf(rgba->blue * 255.0f));
}

gboolean gdk_rgba_is_clear(const GdkRGBA *rgba)
{
	return rgba && rgba->alpha <= 0.0f;
}

gboolean gdk_rgba_is_opaque(const GdkRGBA *rgba)
{
	return rgba && rgba->alpha >= 1.0f;
}

GType gdk_toplevel_state_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GFlagsValue values[] = {
			{ GDK_TOPLEVEL_STATE_MINIMIZED, "GDK_TOPLEVEL_STATE_MINIMIZED", "minimized" },
			{ GDK_TOPLEVEL_STATE_MAXIMIZED, "GDK_TOPLEVEL_STATE_MAXIMIZED", "maximized" },
			{ GDK_TOPLEVEL_STATE_STICKY, "GDK_TOPLEVEL_STATE_STICKY", "sticky" },
			{ GDK_TOPLEVEL_STATE_FULLSCREEN, "GDK_TOPLEVEL_STATE_FULLSCREEN", "fullscreen" },
			{ GDK_TOPLEVEL_STATE_ABOVE, "GDK_TOPLEVEL_STATE_ABOVE", "above" },
			{ GDK_TOPLEVEL_STATE_BELOW, "GDK_TOPLEVEL_STATE_BELOW", "below" },
			{ GDK_TOPLEVEL_STATE_FOCUSED, "GDK_TOPLEVEL_STATE_FOCUSED", "focused" },
			{ GDK_TOPLEVEL_STATE_TILED, "GDK_TOPLEVEL_STATE_TILED", "tiled" },
			{ GDK_TOPLEVEL_STATE_TOP_TILED, "GDK_TOPLEVEL_STATE_TOP_TILED", "top-tiled" },
			{ GDK_TOPLEVEL_STATE_TOP_RESIZABLE, "GDK_TOPLEVEL_STATE_TOP_RESIZABLE", "top-resizable" },
			{ GDK_TOPLEVEL_STATE_RIGHT_TILED, "GDK_TOPLEVEL_STATE_RIGHT_TILED", "right-tiled" },
			{ GDK_TOPLEVEL_STATE_RIGHT_RESIZABLE, "GDK_TOPLEVEL_STATE_RIGHT_RESIZABLE", "right-resizable" },
			{ GDK_TOPLEVEL_STATE_BOTTOM_TILED, "GDK_TOPLEVEL_STATE_BOTTOM_TILED", "bottom-tiled" },
			{ GDK_TOPLEVEL_STATE_BOTTOM_RESIZABLE, "GDK_TOPLEVEL_STATE_BOTTOM_RESIZABLE", "bottom-resizable" },
			{ GDK_TOPLEVEL_STATE_LEFT_TILED, "GDK_TOPLEVEL_STATE_LEFT_TILED", "left-tiled" },
			{ GDK_TOPLEVEL_STATE_LEFT_RESIZABLE, "GDK_TOPLEVEL_STATE_LEFT_RESIZABLE", "left-resizable" },
			{ GDK_TOPLEVEL_STATE_SUSPENDED, "GDK_TOPLEVEL_STATE_SUSPENDED", "suspended" },
			{ 0, NULL, NULL }
		};
		GType t = g_flags_register_static("GdkToplevelState", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}
