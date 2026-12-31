/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK surface.
 *
 * A GdkSurface owns a frame clock, damage tracking state and backend
 * storage. Toplevel surfaces are created with gdk_surface_new_toplevel()
 * and presented through the GdkToplevel API (gdktoplevel.c).
 */
#include "gdk-private.h"
#include "dtk-profiler.h"

#include <math.h>

G_DEFINE_TYPE(GdkSurface, gdk_surface, G_TYPE_OBJECT)

static void gdk_surface_finalize(GObject *object)
{
	GdkSurface *surface = GDK_SURFACE(object);
	g_free(surface->title);
	g_clear_object(&surface->cursor);
	dtk_region_free(&surface->damage);
	dtk_region_free(&surface->last_damage);
	g_clear_object(&surface->frame_clock);
	G_OBJECT_CLASS(gdk_surface_parent_class)->finalize(object);
}

static void gdk_surface_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	GdkSurface *self = GDK_SURFACE(object);
	(void)pspec;
	if (prop_id == 1)
		g_value_set_flags(value, (guint)self->state);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gdk_surface_class_init(GdkSurfaceClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_surface_finalize;
	G_OBJECT_CLASS(klass)->get_property = gdk_surface_get_property;
	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_flags("state", "State", "Toplevel state flags",
				   GDK_TYPE_TOPLEVEL_STATE, 0, G_PARAM_READABLE));
}

static void gdk_surface_init(GdkSurface *self)
{
	self->width = 640;
	self->height = 480;
	self->scale = 1;
	self->scale_double = 1.0;
	self->resizable = TRUE;
	self->decorated = TRUE;
	dtk_region_init(&self->damage);
	dtk_region_init(&self->last_damage);
}

GdkSurface *gdk_surface_new_toplevel(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	if (display->closed) {
		g_warning("gdk_surface_new_toplevel: display is closed");
		return NULL;
	}
	GdkSurface *surface = g_object_new(GDK_TYPE_SURFACE, NULL);
	surface->display = display;
	surface->is_toplevel = TRUE;
	surface->frame_clock = dtk_gdk_frame_clock_new(surface);

	const DtkGdkBackend *backend = display->backend;
	if (backend && backend->surface_create) {
		GError *error = NULL;
		if (!backend->surface_create(surface, &error)) {
			g_warning("gdk_surface_new_toplevel: %s",
				  error ? error->message : "backend failed to create surface");
			g_clear_error(&error);
			g_clear_object(&surface->frame_clock);
			g_object_unref(surface);
			return NULL;
		}
	}
	dtk_gdk_surface_init_backend_scale(surface);
	display->surfaces = g_list_append(display->surfaces, g_object_ref(surface));
	return surface;
}

void gdk_surface_destroy(GdkSurface *surface)
{
	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (surface->destroyed)
		return;
	surface->destroyed = TRUE;
	surface->mapped = FALSE;
	GdkDisplay *display = surface->display;
	if (display) {
		/* Child popups reference their parent; tear them down first so
		 * their backend objects do not outlive it. */
		for (;;) {
			GdkSurface *child = NULL;

			for (GList *l = display->surfaces; l; l = l->next) {
				GdkSurface *candidate = l->data;

				if (candidate && candidate != surface &&
				    !candidate->destroyed && candidate->is_popup &&
				    candidate->transient_for == surface) {
					child = candidate;
					break;
				}
			}
			if (!child)
				break;
			gdk_surface_destroy(child);
		}
		if (display->backend && display->backend->surface_destroy)
			display->backend->surface_destroy(surface);
		dtk_gdk_display_remove_surface(display, surface);
		surface->display = NULL;
	}
}

void dtk_gdk_display_remove_surface(GdkDisplay *display, GdkSurface *surface)
{
	if (!display || !surface)
		return;
	GList *link = g_list_find(display->surfaces, surface);
	if (link) {
		display->surfaces = g_list_delete_link(display->surfaces, link);
		g_object_unref(surface);
	}
}

gboolean gdk_surface_is_destroyed(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), TRUE);
	return surface->destroyed;
}

GdkDisplay *gdk_surface_get_display(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), NULL);
	return surface->display;
}

void gdk_surface_hide(GdkSurface *surface)
{
	g_return_if_fail(GDK_IS_SURFACE(surface));
	dtk_gdk_surface_mark_mapped(surface, FALSE);
}

gboolean gdk_surface_get_mapped(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	return surface->mapped && !surface->destroyed;
}

int gdk_surface_get_width(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), 0);
	return surface->width;
}

int gdk_surface_get_height(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), 0);
	return surface->height;
}

int gdk_surface_get_scale_factor(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), 1);
	return surface->scale > 0 ? surface->scale : 1;
}

double gdk_surface_get_scale(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), 1.0);
	if (surface->scale_double > 0.0 && isfinite(surface->scale_double))
		return surface->scale_double;
	return (double)gdk_surface_get_scale_factor(surface);
}

void dtk_gdk_surface_init_backend_scale(GdkSurface *surface)
{
	if (!surface || !surface->display || !surface->display->backend)
		return;
	const DtkGdkBackend *backend = surface->display->backend;
	if (backend->surface_get_scale) {
		int scale = backend->surface_get_scale(surface);
		if (scale > 0) {
			surface->scale = scale;
			surface->scale_double = (double)scale;
		}
	}
	if (backend->surface_get_fractional_scale) {
		double scale = backend->surface_get_fractional_scale(surface);
		if (scale > 0.0 && isfinite(scale))
			surface->scale_double = scale;
	}
}

gboolean gdk_surface_translate_coordinates(GdkSurface *from, GdkSurface *to, double *x, double *y)
{
	g_return_val_if_fail(GDK_IS_SURFACE(from), FALSE);
	g_return_val_if_fail(GDK_IS_SURFACE(to), FALSE);
	/* All surfaces are independent toplevels positioned at the origin in
	 * the backends implemented so far. */
	(void)from;
	(void)to;
	(void)x;
	(void)y;
	return TRUE;
}

gboolean gdk_surface_get_device_position(GdkSurface *surface, GdkDevice *device, double *x,
					 double *y, GdkModifierType *mask)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	(void)device;
	if (x)
		*x = surface->pointer_x;
	if (y)
		*y = surface->pointer_y;
	if (mask)
		*mask = surface->pointer_modifiers;
	return TRUE;
}

void gdk_surface_queue_render(GdkSurface *surface)
{
	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (surface->destroyed)
		return;
	if (surface->frame_clock)
		gdk_frame_clock_request_phase(surface->frame_clock, GDK_FRAME_CLOCK_PHASE_PAINT);
}

void gdk_surface_request_layout(GdkSurface *surface)
{
	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (surface->destroyed)
		return;
	if (surface->frame_clock) {
		gdk_frame_clock_request_phase(surface->frame_clock,
					      GDK_FRAME_CLOCK_PHASE_LAYOUT |
						      GDK_FRAME_CLOCK_PHASE_PAINT);
	}
}

GdkFrameClock *gdk_surface_get_frame_clock(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), NULL);
	return surface->frame_clock;
}

void gdk_surface_set_input_region(GdkSurface *surface, cairo_region_t *region)
{
	(void)surface;
	(void)region;
}

gboolean gdk_surface_get_modal_hint(GdkSurface *surface)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	return surface->modal;
}

/* ------------------------------------------------------------------ */
/* Internal hooks                                                      */
/* ------------------------------------------------------------------ */

void dtk_gdk_surface_set_renderer(GdkSurface *surface, GskRenderer *renderer)
{
	surface->renderer = renderer;
}

GskRenderer *dtk_gdk_surface_get_renderer(GdkSurface *surface)
{
	return surface ? surface->renderer : NULL;
}

void dtk_gdk_surface_set_renderer_session(GdkSurface *surface,
						  DtkRendererSession *session)
{
	if (surface)
		surface->renderer_session = session;
}

DtkRendererSession *dtk_gdk_surface_get_renderer_session(GdkSurface *surface)
{
	return surface ? surface->renderer_session : NULL;
}

gboolean dtk_gdk_surface_configure(GdkSurface *surface, int width, int height)
{
	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (surface->width == width && surface->height == height)
		return FALSE;
	surface->width = width;
	surface->height = height;
	GdkDisplay *display = surface->display;
	if (display && display->backend && display->backend->surface_resize)
		display->backend->surface_resize(surface, width, height);
	dtk_region_clear(&surface->damage);
	dtk_region_add_xywh(&surface->damage, 0, 0, width, height);
	return TRUE;
}

void dtk_gdk_surface_add_damage(GdkSurface *surface, const GdkRectangle *rect)
{
	if (!surface || !rect || surface->destroyed)
		return;
	DtkRect r = { rect->x, rect->y, rect->width, rect->height };
	if (r.x < 0) {
		r.width += r.x;
		r.x = 0;
	}
	if (r.y < 0) {
		r.height += r.y;
		r.y = 0;
	}
	if (r.x + r.width > surface->width)
		r.width = surface->width - r.x;
	if (r.y + r.height > surface->height)
		r.height = surface->height - r.y;
	dtk_region_add(&surface->damage, &r);
}

void dtk_gdk_surface_mark_mapped(GdkSurface *surface, gboolean mapped)
{
	if (!surface || surface->destroyed)
		return;
	GdkDisplay *display = surface->display;
	if (mapped == surface->mapped)
		return;
	surface->mapped = mapped;
	if (!display || !display->backend)
		return;
	if (mapped) {
		surface->state |= GDK_TOPLEVEL_STATE_FOCUSED;
		if (display->backend->surface_show)
			display->backend->surface_show(surface);
	} else {
		surface->state &= ~GDK_TOPLEVEL_STATE_FOCUSED;
		if (display->backend->surface_hide)
			display->backend->surface_hide(surface);
	}
}

void dtk_gdk_surface_present_damage(GdkSurface *surface)
{
	if (!surface || surface->destroyed)
		return;
	GdkDisplay *display = surface->display;
	if (!display || !display->backend || !display->backend->surface_present)
		return;
	DTK_PROFILER_SCOPE("GDK", "surface.present", "present damage");
	if (dtk_region_is_empty(&surface->damage)) {
		/* Nothing damaged: still allow the backend to present a frame
		 * after a resize-less first map if it has pending content. */
		if (!surface->mapped)
			return;
	}
	/* Clamp the presented region to the current surface bounds. */
	DtkRect bounds = { 0, 0, surface->width, surface->height };
	dtk_region_intersect_rect(&surface->damage, &bounds);
	display->backend->surface_present(surface, &surface->damage);
	dtk_region_clear(&surface->last_damage);
	dtk_region_union(&surface->last_damage, &surface->damage);
	dtk_region_clear(&surface->damage);
}

void dtk_gdk_surface_presented_direct(GdkSurface *surface, const DtkRegion *damage)
{
	if (!surface || surface->destroyed)
		return;
	DTK_PROFILER_SCOPE("GDK", "surface.present", "present direct damage");
	DTK_PROFILER_SCOPE("GDK", "surface.present_direct", "present direct damage");
	DtkRect bounds = { 0, 0, surface->width, surface->height };
	DtkRegion effective;
	dtk_region_init(&effective);
	if (damage) {
		for (guint i = 0; i < damage->n_rects; i++) {
			DtkRect clipped;
			if (dtk_rect_intersect(&damage->rects[i], &bounds, &clipped))
				dtk_region_add(&effective, &clipped);
		}
	}
	if (dtk_region_is_empty(&effective) && bounds.width > 0 && bounds.height > 0)
		dtk_region_add(&effective, &bounds);
	dtk_region_clear(&surface->last_damage);
	dtk_region_union(&surface->last_damage, &effective);
	dtk_region_free(&effective);
	dtk_region_clear(&surface->damage);
}

DtkPaintSurface *dtk_gdk_surface_get_buffer(GdkSurface *surface)
{
	if (!surface || !surface->display || !surface->display->backend ||
	    !surface->display->backend->surface_get_buffer)
		return NULL;
	return surface->display->backend->surface_get_buffer(surface);
}
