/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK headless backend.
 *
 * Surfaces render into an in-memory premultiplied ARGB8888 buffer that is
 * copied from the GSK renderer target on present. Tests inject pointer,
 * touch and key events through gdk_headless_inject_*(); screenshots are
 * captured with gdk_headless_surface_write_png/ppm().
 */
#include "../gdk-private.h"
#include "dtk-profiler.h"
#include <gdk/gdkheadless.h>

#include <stdlib.h>
#include <string.h>

typedef struct {
	DtkPaintSurface *front; /* owned, premultiplied ARGB8888 */
	gchar *title;
	gboolean has_content; /* front holds a previously rendered frame */
} HeadlessSurface;

static gboolean headless_probe(GError **error)
{
	(void)error;
	return TRUE;
}

static gboolean headless_display_open(GdkDisplay *display, const char *display_name,
				      GError **error)
{
	(void)display;
	(void)display_name;
	(void)error;
	return TRUE;
}

static void headless_display_close(GdkDisplay *display)
{
	(void)display;
}

static void headless_display_flush(GdkDisplay *display)
{
	(void)display;
}

static void headless_display_sync(GdkDisplay *display)
{
	(void)display;
}

static gboolean headless_surface_create(GdkSurface *surface, GError **error)
{
	(void)error;
	HeadlessSurface *hs = g_new0(HeadlessSurface, 1);
	hs->front = dtk_paint_surface_new(surface->width, surface->height, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(hs->front, 0xff000000u);
	hs->has_content = FALSE;
	surface->backend_data = hs;
	return TRUE;
}

static void headless_surface_destroy(GdkSurface *surface)
{
	HeadlessSurface *hs = surface->backend_data;
	if (!hs)
		return;
	dtk_paint_surface_free(hs->front);
	g_free(hs->title);
	g_free(hs);
	surface->backend_data = NULL;
}

static void headless_surface_show(GdkSurface *surface)
{
	(void)surface;
}

static void headless_surface_hide(GdkSurface *surface)
{
	(void)surface;
}

static gboolean headless_surface_resize(GdkSurface *surface, int width, int height)
{
	HeadlessSurface *hs = surface->backend_data;
	if (!hs)
		return FALSE;
	dtk_paint_surface_free(hs->front);
	hs->front = dtk_paint_surface_new(width, height, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(hs->front, 0xff000000u);
	hs->has_content = FALSE;
	return TRUE;
}

static void headless_surface_set_title(GdkSurface *surface, const char *title)
{
	HeadlessSurface *hs = surface->backend_data;
	if (!hs)
		return;
	g_free(hs->title);
	hs->title = g_strdup(title);
}

static void headless_surface_present(GdkSurface *surface, const DtkRegion *damage)
{
	HeadlessSurface *hs = surface->backend_data;
	if (!hs || !hs->front)
		return;
	GskRenderer *renderer = dtk_gdk_surface_get_renderer(surface);
	DtkPaintSurface *target = dtk_gsk_renderer_get_target(renderer);
	if (!target)
		return;
	if (target == hs->front) {
		hs->has_content = TRUE;
		return;
	}
	DTK_PROFILER_SCOPE_DECL(present_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(present_scope, "GDK", "headless.present",
				  "rects=%u full=%d size=%dx%d",
				  damage ? damage->n_rects : 1u, damage ? 0 : 1,
				  target->width, target->height);
	if (!damage) {
		DtkRect clip = { 0, 0, dtk_min_int(hs->front->width, target->width),
				 dtk_min_int(hs->front->height, target->height) };
		dtk_paint_surface_copy(hs->front, target, &clip);
	} else {
		/* Copy only damaged rectangles from the renderer target into the
		 * front buffer; pixels outside the damage keep their previous values. */
		for (guint i = 0; i < damage->n_rects; i++) {
			DtkRect clip = damage->rects[i];
			if (clip.width <= 0 || clip.height <= 0)
				continue;
			dtk_paint_surface_copy(hs->front, target, &clip);
		}
	}
	DTK_PROFILER_SCOPE_END(present_scope);
}

/* Render directly into the headless front buffer instead of maintaining a
 * second renderer-owned target that must be copied on present.  The front
 * buffer is the screenshot/pixel buffer, so it holds the previous frame and
 * partial damage can be rendered incrementally into it. */
static DtkPaintSurface *headless_surface_acquire_direct(GdkSurface *surface, int width,
							int height, int scale,
							gboolean *out_preserve_pixels)
{
	HeadlessSurface *hs = surface ? surface->backend_data : NULL;
	if (out_preserve_pixels)
		*out_preserve_pixels = FALSE;
	if (!hs || !hs->front || scale != 1 || width <= 0 || height <= 0)
		return NULL;
	if (hs->front->width != width || hs->front->height != height)
		return NULL;
	if (out_preserve_pixels)
		*out_preserve_pixels = hs->has_content;
	return hs->front;
}

static gboolean headless_surface_commit_direct(GdkSurface *surface, const DtkRegion *damage)
{
	HeadlessSurface *hs = surface ? surface->backend_data : NULL;
	if (!hs || !hs->front)
		return FALSE;
	(void)damage;
	DTK_PROFILER_SCOPE_DECL(present_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(present_scope, "GDK", "headless.present",
				  "direct rects=%u size=%dx%d",
				  damage ? damage->n_rects : 0u,
				  hs->front->width, hs->front->height);
	DTK_PROFILER_SCOPE_END(present_scope);
	hs->has_content = TRUE;
	return TRUE;
}

static void headless_surface_cancel_direct(GdkSurface *surface)
{
	(void)surface;
}

static DtkPaintSurface *headless_surface_get_buffer(GdkSurface *surface)
{
	HeadlessSurface *hs = surface->backend_data;
	return hs ? hs->front : NULL;
}

static int headless_surface_get_scale(GdkSurface *surface)
{
	(void)surface;
	return 1;
}

const DtkGdkBackend dtk_gdk_backend_headless = {
	.name = "headless",
	.supports_csd = TRUE,
	.probe = headless_probe,
	.display_open = headless_display_open,
	.display_close = headless_display_close,
	.display_flush = headless_display_flush,
	.display_sync = headless_display_sync,
	.surface_create = headless_surface_create,
	.surface_destroy = headless_surface_destroy,
	.surface_show = headless_surface_show,
	.surface_hide = headless_surface_hide,
	.surface_resize = headless_surface_resize,
	.surface_set_title = headless_surface_set_title,
	.surface_present = headless_surface_present,
	.surface_acquire_direct = headless_surface_acquire_direct,
	.surface_commit_direct = headless_surface_commit_direct,
	.surface_cancel_direct = headless_surface_cancel_direct,
	.surface_get_buffer = headless_surface_get_buffer,
	.surface_get_scale = headless_surface_get_scale,
};

/* ------------------------------------------------------------------ */
/* Public DTK headless hooks                                           */
/* ------------------------------------------------------------------ */

static gboolean headless_csd_override;
static gboolean headless_csd_override_set;
static gboolean headless_csd_env_checked;
static gboolean headless_csd_env_value;

gboolean dtk_gdk_headless_csd_enabled(void)
{
	if (headless_csd_override_set)
		return headless_csd_override;
	if (!headless_csd_env_checked) {
		headless_csd_env_checked = TRUE;
		const char *env = getenv("DTK_HEADLESS_CSD");
		headless_csd_env_value = env && *env && strcmp(env, "0") != 0;
	}
	return headless_csd_env_value;
}

void gdk_headless_set_csd_enabled(gboolean enabled)
{
	headless_csd_override = enabled != FALSE;
	headless_csd_override_set = TRUE;
}

gboolean gdk_headless_get_csd_enabled(void)
{
	return dtk_gdk_headless_csd_enabled();
}

static HeadlessSurface *headless_data(GdkSurface *surface)
{
	if (!surface || surface->destroyed || !surface->display)
		return NULL;
	if (!surface->display->backend ||
	    strcmp(surface->display->backend->name, "headless") != 0)
		return NULL;
	return surface->backend_data;
}

static gboolean is_headless_surface(GdkSurface *surface)
{
	return headless_data(surface) != NULL;
}

static GdkHeadlessToplevelRequestFunc toplevel_request_func;
static gpointer toplevel_request_data;

void gdk_headless_set_toplevel_request_func(GdkHeadlessToplevelRequestFunc func,
					    gpointer user_data)
{
	toplevel_request_func = func;
	toplevel_request_data = user_data;
}

void dtk_gdk_headless_notify_toplevel_request(GdkSurface *surface, gboolean resize,
					      GdkSurfaceEdge edge, GdkDevice *device,
					      int button, double x, double y,
					      guint32 timestamp)
{
	if (!toplevel_request_func || !surface || !is_headless_surface(surface))
		return;
	toplevel_request_func(surface, resize, edge, device, button, x, y, timestamp,
			      toplevel_request_data);
}

GdkDisplay *gdk_headless_display_open(void)
{
	return gdk_display_open("headless");
}

void gdk_headless_inject_pointer_motion(GdkSurface *surface, double x, double y)
{
	if (!is_headless_surface(surface))
		return;
	GdkEvent *event = dtk_gdk_event_new_pointer(surface->display, GDK_MOTION_NOTIFY,
						    surface, x, y, 0, surface->pointer_modifiers);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_inject_pointer_button(GdkSurface *surface, guint button, gboolean press)
{
	if (!is_headless_surface(surface))
		return;
	GdkModifierType mask = button >= 1 && button <= 3 ?
				       (GdkModifierType)(1 << (7 + button)) :
				       (GdkModifierType)0;
	GdkModifierType state = press ? (surface->pointer_modifiers | mask) :
					(surface->pointer_modifiers & ~mask);
	GdkEvent *event = dtk_gdk_event_new_pointer(surface->display,
						    press ? GDK_BUTTON_PRESS : GDK_BUTTON_RELEASE,
						    surface, surface->pointer_x, surface->pointer_y,
						    button, state);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_inject_touch(GdkSurface *surface, GdkEventType type, double x, double y)
{
	if (!is_headless_surface(surface))
		return;
	if (type != GDK_TOUCH_BEGIN && type != GDK_TOUCH_UPDATE && type != GDK_TOUCH_END &&
	    type != GDK_TOUCH_CANCEL) {
		g_warning("gdk_headless_inject_touch: unsupported event type %d", (int)type);
		return;
	}
	GdkEvent *event = dtk_gdk_event_new_touch(surface->display, type, surface, x, y, 0);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_inject_key(GdkSurface *surface, gboolean press, guint keyval)
{
	if (!is_headless_surface(surface))
		return;
	GdkEvent *event = dtk_gdk_event_new_key(surface->display, press, surface, keyval,
						surface->pointer_modifiers);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_inject_key_full(GdkSurface *surface, gboolean press, guint keyval,
				  GdkModifierType state)
{
	if (!is_headless_surface(surface))
		return;
	GdkEvent *event = dtk_gdk_event_new_key(surface->display, press, surface, keyval,
						state);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_inject_scroll_ex(GdkSurface *surface, double x, double y, double delta_x,
				   double delta_y, GdkScrollDirection direction,
				   GdkScrollUnit unit, gboolean is_stop)
{
	if (!is_headless_surface(surface))
		return;
	GdkEvent *event = dtk_gdk_event_new_scroll(surface->display, surface, x, y,
						   surface->pointer_modifiers, direction,
						   delta_x, delta_y, is_stop, unit);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_inject_touch_full(GdkSurface *surface, GdkEventType type, double x, double y,
				    GdkEventSequence *sequence, gboolean emulated)
{
	if (!is_headless_surface(surface))
		return;
	if (type != GDK_TOUCH_BEGIN && type != GDK_TOUCH_UPDATE && type != GDK_TOUCH_END &&
	    type != GDK_TOUCH_CANCEL) {
		g_warning("gdk_headless_inject_touch_full: unsupported event type %d", (int)type);
		return;
	}
	if (!sequence) {
		static GdkEventSequence default_sequence;
		sequence = &default_sequence;
	}
	GdkEvent *event = dtk_gdk_event_new_touch_ex(surface->display, type, surface, x, y, 0,
						     sequence, emulated);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

void gdk_headless_advance_time(GdkSurface *surface, guint32 delta_ms)
{
	if (!surface || !surface->display)
		return;
	surface->display->event_time += delta_ms;
}

void gdk_headless_set_time(GdkSurface *surface, guint32 time_ms)
{
	if (!surface || !surface->display)
		return;
	surface->display->event_time = time_ms;
}

void gdk_headless_inject_scroll(GdkSurface *surface, double delta_x, double delta_y)
{
	if (!is_headless_surface(surface))
		return;
	GdkScrollDirection dir = GDK_SCROLL_DOWN;

	if (delta_y < 0)
		dir = GDK_SCROLL_UP;
	else if (delta_y == 0 && delta_x < 0)
		dir = GDK_SCROLL_LEFT;
	else if (delta_y == 0 && delta_x > 0)
		dir = GDK_SCROLL_RIGHT;
	GdkEvent *event = dtk_gdk_event_new_scroll(surface->display, surface,
						   surface->pointer_x, surface->pointer_y,
						   surface->pointer_modifiers, dir, delta_x,
						   delta_y, FALSE, GDK_SCROLL_UNIT_CONTINUOUS);
	dtk_gdk_event_emit(surface->display, event);
	gdk_event_unref(event);
}

gboolean gdk_headless_surface_get_pixels(GdkSurface *surface, const guint8 **pixels, int *width,
					 int *height, int *stride)
{
	HeadlessSurface *hs = headless_data(surface);
	if (!hs || !hs->front)
		return FALSE;
	if (pixels)
		*pixels = hs->front->pixels;
	if (width)
		*width = hs->front->width;
	if (height)
		*height = hs->front->height;
	if (stride)
		*stride = hs->front->stride;
	return TRUE;
}

gboolean gdk_headless_surface_write_png(GdkSurface *surface, const char *path, GError **error)
{
	HeadlessSurface *hs = headless_data(surface);
	if (!hs || !hs->front) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "surface is not a live headless surface");
		return FALSE;
	}
	return dtk_paint_surface_write_png(hs->front, path, error);
}

gboolean gdk_headless_surface_write_ppm(GdkSurface *surface, const char *path, GError **error)
{
	HeadlessSurface *hs = headless_data(surface);
	if (!hs || !hs->front) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "surface is not a live headless surface");
		return FALSE;
	}
	return dtk_paint_surface_write_ppm(hs->front, path, error);
}

GBytes *gdk_headless_surface_encode_png(GdkSurface *surface)
{
	HeadlessSurface *hs = headless_data(surface);
	if (!hs || !hs->front)
		return NULL;
	return dtk_paint_surface_encode_png(hs->front);
}

gboolean gdk_headless_surface_get_last_damage(GdkSurface *surface, GdkRectangle *out_damage)
{
	if (!surface || !is_headless_surface(surface))
		return FALSE;
	DtkRect bounds;
	if (!dtk_region_get_bounds(&surface->last_damage, &bounds))
		return FALSE;
	if (out_damage)
		*out_damage = (GdkRectangle){ bounds.x, bounds.y, bounds.width, bounds.height };
	return TRUE;
}
