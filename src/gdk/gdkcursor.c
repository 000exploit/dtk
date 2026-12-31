/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK cursor object and small built-in cursor atlas.
 *
 * No cursor theme files or libwayland-cursor are used: named cursors are
 * mapped to a compact set of shapes rendered into ARGB8888 bitmaps on
 * demand by the Wayland backend (and stored as no-op state by headless).
 */
#include "gdk-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
	CURSOR_ARROW = 0,
	CURSOR_HAND,
	CURSOR_TEXT,
	CURSOR_CROSSHAIR,
	CURSOR_MOVE,
	CURSOR_NOT_ALLOWED,
	CURSOR_WAIT,
	CURSOR_RESIZE_EW,
	CURSOR_RESIZE_NS,
	CURSOR_RESIZE_NESW,
	CURSOR_RESIZE_NWSE,
	CURSOR_GRAB,
	CURSOR_HELP,
	CURSOR_CONTEXT_MENU,
	CURSOR_ZOOM_IN,
	CURSOR_ZOOM_OUT,
	CURSOR_COL_RESIZE,
	CURSOR_ROW_RESIZE,
};

struct _GdkCursor {
	GObject parent_instance;
	char *name;
	GdkCursor *fallback;
	int shape;
};

G_DEFINE_TYPE(GdkCursor, gdk_cursor, G_TYPE_OBJECT)

static int shape_from_name(const char *name)
{
	if (!name || !*name)
		return CURSOR_ARROW;
	if (strcmp(name, "default") == 0 || strcmp(name, "arrow") == 0 ||
	    strcmp(name, "left_ptr") == 0)
		return CURSOR_ARROW;
	if (strcmp(name, "pointer") == 0 || strcmp(name, "hand") == 0 ||
	    strcmp(name, "hand2") == 0 || strcmp(name, "pointing_hand") == 0)
		return CURSOR_HAND;
	if (strcmp(name, "text") == 0 || strcmp(name, "xterm") == 0 ||
	    strcmp(name, "ibeam") == 0)
		return CURSOR_TEXT;
	if (strcmp(name, "crosshair") == 0 || strcmp(name, "cross") == 0)
		return CURSOR_CROSSHAIR;
	if (strcmp(name, "move") == 0 || strcmp(name, "fleur") == 0 ||
	    strcmp(name, "all-scroll") == 0)
		return CURSOR_MOVE;
	if (strcmp(name, "not-allowed") == 0 || strcmp(name, "no-drop") == 0 ||
	    strcmp(name, "crossed_circle") == 0)
		return CURSOR_NOT_ALLOWED;
	if (strcmp(name, "wait") == 0 || strcmp(name, "watch") == 0 ||
	    strcmp(name, "progress") == 0 || strcmp(name, "left_ptr_watch") == 0)
		return CURSOR_WAIT;
	if (strcmp(name, "ew-resize") == 0 || strcmp(name, "e-resize") == 0 ||
	    strcmp(name, "w-resize") == 0 || strcmp(name, "size_hor") == 0)
		return CURSOR_RESIZE_EW;
	if (strcmp(name, "ns-resize") == 0 || strcmp(name, "n-resize") == 0 ||
	    strcmp(name, "s-resize") == 0 || strcmp(name, "size_ver") == 0)
		return CURSOR_RESIZE_NS;
	if (strcmp(name, "nesw-resize") == 0 || strcmp(name, "ne-resize") == 0 ||
	    strcmp(name, "sw-resize") == 0)
		return CURSOR_RESIZE_NESW;
	if (strcmp(name, "nwse-resize") == 0 || strcmp(name, "nw-resize") == 0 ||
	    strcmp(name, "se-resize") == 0)
		return CURSOR_RESIZE_NWSE;
	if (strcmp(name, "grab") == 0 || strcmp(name, "grabbing") == 0 ||
	    strcmp(name, "fleur") == 0)
		return CURSOR_GRAB;
	if (strcmp(name, "help") == 0 || strcmp(name, "question_arrow") == 0)
		return CURSOR_HELP;
	if (strcmp(name, "context-menu") == 0)
		return CURSOR_CONTEXT_MENU;
	if (strcmp(name, "zoom-in") == 0)
		return CURSOR_ZOOM_IN;
	if (strcmp(name, "zoom-out") == 0)
		return CURSOR_ZOOM_OUT;
	if (strcmp(name, "col-resize") == 0)
		return CURSOR_COL_RESIZE;
	if (strcmp(name, "row-resize") == 0)
		return CURSOR_ROW_RESIZE;
	return CURSOR_ARROW;
}

static void gdk_cursor_dispose(GObject *object)
{
	GdkCursor *cursor = GDK_CURSOR(object);

	g_clear_object(&cursor->fallback);
	G_OBJECT_CLASS(gdk_cursor_parent_class)->dispose(object);
}

static void gdk_cursor_finalize(GObject *object)
{
	GdkCursor *cursor = GDK_CURSOR(object);

	g_free(cursor->name);
	G_OBJECT_CLASS(gdk_cursor_parent_class)->finalize(object);
}

static void gdk_cursor_class_init(GdkCursorClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gdk_cursor_dispose;
	G_OBJECT_CLASS(klass)->finalize = gdk_cursor_finalize;
}

static void gdk_cursor_init(GdkCursor *self)
{
	(void)self;
}

GdkCursor *gdk_cursor_new_from_name(const char *name, GdkCursor *fallback)
{
	const char *effective = (name && *name) ? name : "default";
	GdkCursor *cursor = g_object_new(GDK_TYPE_CURSOR, NULL);

	cursor->name = g_strdup(effective);
	cursor->shape = shape_from_name(effective);
	if (fallback)
		cursor->fallback = g_object_ref(fallback);
	return cursor;
}

GdkCursor *gdk_cursor_new_from_texture(GdkTexture *texture, int hotspot_x, int hotspot_y,
				       GdkCursor *fallback)
{
	(void)texture;
	(void)hotspot_x;
	(void)hotspot_y;
	if (fallback)
		return g_object_ref(fallback);
	return gdk_cursor_new_from_name("default", NULL);
}

GdkCursor *gdk_cursor_get_fallback(GdkCursor *cursor)
{
	g_return_val_if_fail(GDK_IS_CURSOR(cursor), NULL);
	return cursor->fallback;
}

const char *gdk_cursor_get_name(GdkCursor *cursor)
{
	g_return_val_if_fail(GDK_IS_CURSOR(cursor), NULL);
	return cursor->name;
}

GdkTexture *gdk_cursor_get_texture(GdkCursor *cursor)
{
	g_return_val_if_fail(GDK_IS_CURSOR(cursor), NULL);
	return NULL;
}

int gdk_cursor_get_hotspot_x(GdkCursor *cursor)
{
	(void)cursor;
	return 0;
}

int gdk_cursor_get_hotspot_y(GdkCursor *cursor)
{
	(void)cursor;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Built-in bitmap rendering                                           */
/* ------------------------------------------------------------------ */

typedef struct CursorCanvas {
	guint32 *px;
	int w;
	int h;
} CursorCanvas;

static void c_put(CursorCanvas *c, int x, int y, guint32 px)
{
	if (x < 0 || y < 0 || x >= c->w || y >= c->h)
		return;
	c->px[(size_t)y * (size_t)c->w + (size_t)x] = px;
}

static void c_fill_rect(CursorCanvas *c, int x, int y, int w, int h, guint32 px)
{
	for (int yy = y; yy < y + h; yy++)
		for (int xx = x; xx < x + w; xx++)
			c_put(c, xx, yy, px);
}

static void c_rect_outline(CursorCanvas *c, int x, int y, int w, int h, guint32 px)
{
	for (int i = 0; i < w; i++) {
		c_put(c, x + i, y, px);
		c_put(c, x + i, y + h - 1, px);
	}
	for (int i = 0; i < h; i++) {
		c_put(c, x, y + i, px);
		c_put(c, x + w - 1, y + i, px);
	}
}

static void c_line(CursorCanvas *c, int x0, int y0, int x1, int y1, guint32 px)
{
	int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;

	for (;;) {
		c_put(c, x0, y0, px);
		if (x0 == x1 && y0 == y1)
			break;
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
}

static void c_fill_poly(CursorCanvas *c, const int *pts, int n, guint32 px)
{
	int min_y = c->h, max_y = -1;

	for (int i = 0; i < n; i++) {
		if (pts[i * 2 + 1] < min_y)
			min_y = pts[i * 2 + 1];
		if (pts[i * 2 + 1] > max_y)
			max_y = pts[i * 2 + 1];
	}
	for (int y = min_y; y <= max_y; y++) {
		for (int x = 0; x < c->w; x++) {
			int inside = 0;
			float sx = x + 0.5f, sy = y + 0.5f;

			for (int i = 0, j = n - 1; i < n; j = i++) {
				float xi = pts[i * 2], yi = pts[i * 2 + 1];
				float xj = pts[j * 2], yj = pts[j * 2 + 1];

				if ((yi > sy) != (yj > sy) &&
				    sx < (xj - xi) * (sy - yi) / (yj - yi) + xi)
					inside = !inside;
			}
			if (inside)
				c_put(c, x, y, px);
		}
	}
}

static void c_poly_outline(CursorCanvas *c, const int *pts, int n, guint32 px)
{
	for (int i = 0; i < n; i++) {
		int j = (i + 1) % n;

		c_line(c, pts[i * 2], pts[i * 2 + 1], pts[j * 2], pts[j * 2 + 1], px);
	}
}

static void c_circle(CursorCanvas *c, int cx, int cy, int r, int thick, guint32 px)
{
	for (int y = cy - r - thick; y <= cy + r + thick; y++) {
		for (int x = cx - r - thick; x <= cx + r + thick; x++) {
			float d = sqrtf((float)(x - cx) * (x - cx) + (float)(y - cy) * (y - cy));
			float inner = (float)(r - thick);

			if (d <= (float)r && d >= inner)
				c_put(c, x, y, px);
		}
	}
}

static void draw_arrow(CursorCanvas *c, int s)
{
	const int poly[] = { 2, 2, 2, 20, 7, 15, 11, 23, 14, 21, 10, 13, 18, 13 };
	int pts[14];

	for (int i = 0; i < 7; i++) {
		pts[i * 2] = (poly[i * 2] * (s - 1)) / 23;
		pts[i * 2 + 1] = (poly[i * 2 + 1] * (s - 1)) / 23;
	}
	c_fill_poly(c, pts, 7, 0xffffffffu);
	c_poly_outline(c, pts, 7, 0xff000000u);
}

static void draw_hand(CursorCanvas *c, int s)
{
	int x0 = s / 4, y0 = s / 12;

	c_fill_rect(c, x0 + 3, y0 + 2, s / 5, s * 3 / 5, 0xffffffffu);
	c_rect_outline(c, x0 + 3, y0 + 2, s / 5, s * 3 / 5, 0xff000000u);
	c_fill_rect(c, x0, y0 + s / 3, s * 3 / 5, s / 3 + 1, 0xffffffffu);
	c_rect_outline(c, x0, y0 + s / 3, s * 3 / 5, s / 3 + 1, 0xff000000u);
	c_fill_rect(c, x0 + s / 5, y0 + 1, s / 7, s / 3, 0xffffffffu);
	c_rect_outline(c, x0 + s / 5, y0 + 1, s / 7, s / 3, 0xff000000u);
}

static void draw_text(CursorCanvas *c, int s)
{
	int cx = s / 2;

	c_fill_rect(c, cx - 1, s / 6, 3, s - s / 3, 0xffffffffu);
	c_rect_outline(c, cx - 1, s / 6, 3, s - s / 3, 0xff000000u);
	c_fill_rect(c, s / 4, s / 6, s / 2, 2, 0xff000000u);
	c_fill_rect(c, s / 4, s - s / 6 - 2, s / 2, 2, 0xff000000u);
}

static void draw_crosshair(CursorCanvas *c, int s)
{
	int cx = s / 2, cy = s / 2;

	c_fill_rect(c, cx - 1, 2, 3, s - 4, 0xffffffffu);
	c_fill_rect(c, 2, cy - 1, s - 4, 3, 0xffffffffu);
	c_fill_rect(c, cx - 1, 2, 1, s - 4, 0xff000000u);
	c_fill_rect(c, cx + 1, 2, 1, s - 4, 0xff000000u);
	c_fill_rect(c, 2, cy - 1, s - 4, 1, 0xff000000u);
	c_fill_rect(c, 2, cy + 1, s - 4, 1, 0xff000000u);
}

static void draw_move(CursorCanvas *c, int s)
{
	int cx = s / 2, cy = s / 2;

	draw_crosshair(c, s);
	c_fill_poly(c, (const int[]){ cx, 1, cx - 3, 5, cx + 3, 5 }, 3, 0xff000000u);
	c_fill_poly(c, (const int[]){ cx, s - 2, cx - 3, s - 6, cx + 3, s - 6 }, 3,
		    0xff000000u);
	c_fill_poly(c, (const int[]){ 1, cy, 5, cy - 3, 5, cy + 3 }, 3, 0xff000000u);
	c_fill_poly(c, (const int[]){ s - 2, cy, s - 6, cy - 3, s - 6, cy + 3 }, 3,
		    0xff000000u);
}

static void draw_not_allowed(CursorCanvas *c, int s)
{
	int cx = s / 2, cy = s / 2, r = s / 2 - 2;

	c_circle(c, cx, cy, r, 3, 0xffe01b24u);
	c_line(c, cx - r + 2, cy - r + 2, cx + r - 2, cy + r - 2, 0xffe01b24u);
	c_line(c, cx - r + 3, cy - r + 2, cx + r - 2, cy + r - 3, 0xffe01b24u);
}

static void draw_wait(CursorCanvas *c, int s)
{
	int cx = s / 2, cy = s / 2, r = s / 2 - 3;

	c_circle(c, cx, cy, r, 2, 0xff000000u);
	c_line(c, cx, cy, cx + r / 2, cy - r / 2, 0xff000000u);
	c_line(c, cx, cy, cx - r / 3, cy + r / 2, 0xff000000u);
}

static void draw_resize(CursorCanvas *c, int s, int horizontal, int vertical)
{
	int cx = s / 2, cy = s / 2;

	if (horizontal) {
		c_line(c, 2, cy, s - 2, cy, 0xffffffffu);
		c_line(c, 2, cy + 1, s - 2, cy + 1, 0xff000000u);
		c_fill_poly(c, (const int[]){ 1, cy, 6, cy - 4, 6, cy + 4 }, 3, 0xff000000u);
		c_fill_poly(c, (const int[]){ s - 2, cy, s - 7, cy - 4, s - 7, cy + 4 }, 3,
			    0xff000000u);
	}
	if (vertical) {
		c_line(c, cx, 2, cx, s - 2, 0xffffffffu);
		c_line(c, cx + 1, 2, cx + 1, s - 2, 0xff000000u);
		c_fill_poly(c, (const int[]){ cx, 1, cx - 4, 6, cx + 4, 6 }, 3, 0xff000000u);
		c_fill_poly(c, (const int[]){ cx, s - 2, cx - 4, s - 7, cx + 4, s - 7 }, 3,
			    0xff000000u);
	}
}

static void draw_grab(CursorCanvas *c, int s)
{
	draw_hand(c, s);
	c_line(c, 2, s - 3, s / 2, s / 2, 0xff000000u);
	c_line(c, s - 3, s - 3, s / 2, s / 2, 0xff000000u);
}

static void draw_help(CursorCanvas *c, int s)
{
	int cx = s / 2, cy = s / 2, r = s / 2 - 2;

	c_circle(c, cx, cy, r, 2, 0xff000000u);
	c_fill_rect(c, cx - 2, cy - r / 2, 5, 2, 0xff000000u);
	c_fill_rect(c, cx + 1, cy - r / 2 + 2, 2, r / 3, 0xff000000u);
	c_fill_rect(c, cx - 2, cy + 1, 4, 2, 0xff000000u);
	c_fill_rect(c, cx - 1, cy + r / 2, 3, 3, 0xff000000u);
}

static void draw_context_menu(CursorCanvas *c, int s)
{
	c_fill_rect(c, 3, 4, s - 7, s - 8, 0xffffffffu);
	c_rect_outline(c, 3, 4, s - 7, s - 8, 0xff000000u);
	for (int i = 0; i < 3; i++)
		c_fill_rect(c, 6, 7 + i * ((s - 12) / 3), s - 13, 2, 0xff000000u);
}

static void draw_zoom(CursorCanvas *c, int s, int plus)
{
	int cx = s / 2 - 2, cy = s / 2 - 2, r = s / 3;

	c_circle(c, cx, cy, r, 2, 0xff000000u);
	c_line(c, cx + r - 1, cy + r - 1, s - 3, s - 3, 0xff000000u);
	c_line(c, cx - r / 2, cy, cx + r / 2, cy, 0xff000000u);
	if (plus)
		c_line(c, cx, cy - r / 2, cx, cy + r / 2, 0xff000000u);
}

gboolean dtk_gdk_cursor_get_pixels(GdkCursor *cursor, int size, int scale, DtkCursorPixels *out)
{
	g_return_val_if_fail(out != NULL, FALSE);
	memset(out, 0, sizeof(*out));
	if (!cursor)
		return FALSE;
	if (size < 8)
		size = 8;
	if (size > 64)
		size = 64;
	if (scale < 1)
		scale = 1;
	if (scale > 2)
		scale = 2;
	int dim = size * scale;

	CursorCanvas canvas = {
		.px = g_new0(guint32, (size_t)dim * (size_t)dim),
		.w = dim,
		.h = dim,
	};
	int hx = 0, hy = 0;

	switch (cursor->shape) {
	case CURSOR_HAND:
		draw_hand(&canvas, dim);
		hx = dim / 4 + dim / 10;
		hy = dim / 12 + 2;
		break;
	case CURSOR_TEXT:
		draw_text(&canvas, dim);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_CROSSHAIR:
		draw_crosshair(&canvas, dim);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_MOVE:
		draw_move(&canvas, dim);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_NOT_ALLOWED:
		draw_not_allowed(&canvas, dim);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_WAIT:
		draw_wait(&canvas, dim);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_RESIZE_EW:
	case CURSOR_COL_RESIZE:
		draw_resize(&canvas, dim, 1, 0);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_RESIZE_NS:
	case CURSOR_ROW_RESIZE:
		draw_resize(&canvas, dim, 0, 1);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_RESIZE_NESW:
		draw_resize(&canvas, dim, 1, 1);
		c_line(&canvas, dim / 2, dim / 2, dim - 4, 4, 0xff000000u);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_RESIZE_NWSE:
		draw_resize(&canvas, dim, 1, 1);
		c_line(&canvas, dim / 2, dim / 2, dim - 4, dim - 4, 0xff000000u);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_GRAB:
		draw_grab(&canvas, dim);
		hx = dim / 4;
		hy = dim / 2;
		break;
	case CURSOR_HELP:
		draw_help(&canvas, dim);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_CONTEXT_MENU:
		draw_context_menu(&canvas, dim);
		hx = 4;
		hy = 4;
		break;
	case CURSOR_ZOOM_IN:
		draw_zoom(&canvas, dim, 1);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_ZOOM_OUT:
		draw_zoom(&canvas, dim, 0);
		hx = dim / 2;
		hy = dim / 2;
		break;
	case CURSOR_ARROW:
	default:
		draw_arrow(&canvas, dim);
		hx = (2 * (dim - 1)) / 23;
		hy = (2 * (dim - 1)) / 23;
		break;
	}
	out->width = dim;
	out->height = dim;
	out->hotspot_x = hx;
	out->hotspot_y = hy;
	out->pixels = (guint8 *)canvas.px;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Surface/display cursor API                                          */
/* ------------------------------------------------------------------ */

void gdk_surface_set_cursor(GdkSurface *surface, GdkCursor *cursor)
{
	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (surface->cursor == cursor)
		return;
	if (cursor)
		g_object_ref(cursor);
	g_clear_object(&surface->cursor);
	surface->cursor = cursor;
#ifdef DTK_GFX_ENABLE_WAYLAND
	if (surface->display && surface->display->backend &&
	    strcmp(surface->display->backend->name, "wayland") == 0)
		dtk_gdk_wayland_surface_set_cursor(surface, cursor);
#endif
}

GdkCursor *gdk_surface_get_cursor(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), NULL);
	return surface->cursor;
}

void gdk_surface_set_device_cursor(GdkSurface *surface, GdkDevice *device, GdkCursor *cursor)
{
	g_return_if_fail(GDK_IS_SURFACE(surface));
	(void)device;
	gdk_surface_set_cursor(surface, cursor);
}

GdkCursor *gdk_surface_get_device_cursor(GdkSurface *surface, GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), NULL);
	(void)device;
	return surface->cursor;
}

int gdk_display_get_default_cursor_size(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), 24);
	return 24;
}

void gdk_display_get_maximal_cursor_size(GdkDisplay *display, int *width, int *height)
{
	g_return_if_fail(GDK_IS_DISPLAY(display));
	if (width)
		*width = 64;
	if (height)
		*height = 64;
}
