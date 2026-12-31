/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK toplevel API and GdkToplevelLayout.
 *
 * GdkToplevel is represented by the toplevel GdkSurface instance itself;
 * gdk_toplevel_get_type() returns the surface type id so generic type
 * checks behave as expected in this non-ABI-compatible subset.
 */
#include "gdk-private.h"

#include <string.h>

struct _GdkToplevelLayout {
	gint ref_count;
	gboolean maximized;
	gboolean fullscreen;
	GdkMonitor *fullscreen_monitor; /* borrowed */
	gboolean resizable;
	int fixed_width;
	int fixed_height;
};

GType gdk_toplevel_get_type(void)
{
	return GDK_TYPE_SURFACE;
}

static GdkSurface *toplevel_surface(GdkToplevel *toplevel)
{
	return (GdkSurface *)(void *)toplevel;
}

void gdk_toplevel_present(GdkToplevel *toplevel, GdkToplevelLayout *layout)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (surface->destroyed)
		return;
	if (layout) {
		GdkToplevelState old_state = surface->state;
		if (layout->maximized)
			surface->state |= GDK_TOPLEVEL_STATE_MAXIMIZED;
		else
			surface->state &= ~GDK_TOPLEVEL_STATE_MAXIMIZED;
		if (layout->fullscreen)
			surface->state |= GDK_TOPLEVEL_STATE_FULLSCREEN;
		else
			surface->state &= ~GDK_TOPLEVEL_STATE_FULLSCREEN;
		const DtkGdkBackend *backend = surface->display ? surface->display->backend : NULL;
		if (backend && surface->mapped) {
			if ((old_state & GDK_TOPLEVEL_STATE_MAXIMIZED) !=
				    (surface->state & GDK_TOPLEVEL_STATE_MAXIMIZED) &&
			    backend->toplevel_set_maximized)
				backend->toplevel_set_maximized(
					surface, (surface->state & GDK_TOPLEVEL_STATE_MAXIMIZED) != 0);
			if ((old_state & GDK_TOPLEVEL_STATE_FULLSCREEN) !=
				    (surface->state & GDK_TOPLEVEL_STATE_FULLSCREEN) &&
			    backend->toplevel_set_fullscreen)
				backend->toplevel_set_fullscreen(
					surface,
					(surface->state & GDK_TOPLEVEL_STATE_FULLSCREEN) != 0);
		}
		surface->resizable = layout->resizable;
		if (layout->fixed_width > 0 && layout->fixed_height > 0)
			dtk_gdk_surface_configure(surface, layout->fixed_width, layout->fixed_height);
		if (old_state != surface->state && surface->display) {
			gdk_surface_request_layout(surface);
			gdk_surface_queue_render(surface);
		}
	}
	dtk_gdk_surface_mark_mapped(surface, TRUE);
}

void gdk_toplevel_set_title(GdkToplevel *toplevel, const char *title)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	g_free(surface->title);
	surface->title = g_strdup(title);
	if (surface->display && surface->display->backend &&
	    surface->display->backend->surface_set_title)
		surface->display->backend->surface_set_title(surface, title);
}

void gdk_toplevel_focus(GdkToplevel *toplevel, guint32 timestamp)
{
	(void)timestamp;
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->state |= GDK_TOPLEVEL_STATE_FOCUSED;
}

GdkToplevelState gdk_toplevel_get_state(GdkToplevel *toplevel)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_val_if_fail(GDK_IS_SURFACE(surface), 0);
	return surface->state;
}

void gdk_toplevel_set_transient_for(GdkToplevel *toplevel, GdkSurface *parent)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->transient_for = parent;
}

void gdk_toplevel_set_modal(GdkToplevel *toplevel, gboolean modal)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->modal = modal;
}

void gdk_toplevel_set_decorated(GdkToplevel *toplevel, gboolean decorated)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->decorated = decorated;
#ifdef DTK_GFX_ENABLE_WAYLAND
	if (surface->display && surface->display->backend &&
	    strcmp(surface->display->backend->name, "wayland") == 0)
		dtk_gdk_wayland_surface_set_decorated(surface, decorated);
#endif
}

void gdk_toplevel_set_resizable(GdkToplevel *toplevel, gboolean resizable)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->resizable = resizable;
}

gboolean gdk_toplevel_minimize(GdkToplevel *toplevel)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	if (!surface || surface->destroyed || !surface->is_toplevel || !surface->display)
		return FALSE;
	const DtkGdkBackend *backend = surface->display->backend;
	if (backend && backend->toplevel_minimize)
		return backend->toplevel_minimize(surface);
	return FALSE;
}

void gdk_toplevel_begin_move(GdkToplevel *toplevel, GdkDevice *device, int button, double x,
			     double y, guint32 timestamp)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	const DtkGdkBackend *backend;

	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (!surface->is_toplevel || surface->destroyed || !surface->display)
		return;
	backend = surface->display->backend;
	if (!backend)
		return;
	if (backend->toplevel_begin_move)
		backend->toplevel_begin_move(surface, device, button, x, y, timestamp);
	if (strcmp(backend->name, "headless") == 0)
		dtk_gdk_headless_notify_toplevel_request(surface, FALSE,
							 (GdkSurfaceEdge)0, device, button,
							 x, y, timestamp);
}

void gdk_toplevel_begin_resize(GdkToplevel *toplevel, GdkSurfaceEdge edge, GdkDevice *device,
			       int button, double x, double y, guint32 timestamp)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	const DtkGdkBackend *backend;

	g_return_if_fail(GDK_IS_SURFACE(surface));
	if (!surface->is_toplevel || surface->destroyed || !surface->display)
		return;
	if ((int)edge < (int)GDK_SURFACE_EDGE_NORTH_WEST ||
	    (int)edge > (int)GDK_SURFACE_EDGE_SOUTH_EAST)
		return;
	backend = surface->display->backend;
	if (!backend)
		return;
	if (backend->toplevel_begin_resize)
		backend->toplevel_begin_resize(surface, edge, device, button, x, y,
					       timestamp);
	if (strcmp(backend->name, "headless") == 0)
		dtk_gdk_headless_notify_toplevel_request(surface, TRUE, edge, device, button,
							 x, y, timestamp);
}

void gdk_toplevel_set_min_size(GdkToplevel *toplevel, int width, int height)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->min_width = width;
	surface->min_height = height;
}

void gdk_toplevel_set_max_size(GdkToplevel *toplevel, int width, int height)
{
	GdkSurface *surface = toplevel_surface(toplevel);
	g_return_if_fail(GDK_IS_SURFACE(surface));
	surface->max_width = width;
	surface->max_height = height;
}

/* ------------------------------------------------------------------ */
/* GdkToplevelLayout                                                   */
/* ------------------------------------------------------------------ */

static gpointer toplevel_layout_boxed_copy(gpointer boxed)
{
	return gdk_toplevel_layout_ref(boxed);
}

static void toplevel_layout_boxed_free(gpointer boxed)
{
	gdk_toplevel_layout_unref(boxed);
}

GType gdk_toplevel_layout_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GdkToplevelLayout",
						       toplevel_layout_boxed_copy,
						       toplevel_layout_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GdkToplevelLayout *gdk_toplevel_layout_new(void)
{
	GdkToplevelLayout *layout = g_new0(GdkToplevelLayout, 1);
	layout->ref_count = 1;
	layout->resizable = TRUE;
	return layout;
}

GdkToplevelLayout *gdk_toplevel_layout_ref(GdkToplevelLayout *layout)
{
	if (layout)
		layout->ref_count++;
	return layout;
}

void gdk_toplevel_layout_unref(GdkToplevelLayout *layout)
{
	if (!layout)
		return;
	if (--layout->ref_count <= 0)
		g_free(layout);
}

GdkToplevelLayout *gdk_toplevel_layout_copy(GdkToplevelLayout *layout)
{
	g_return_val_if_fail(layout != NULL, NULL);
	GdkToplevelLayout *copy = g_new(GdkToplevelLayout, 1);
	*copy = *layout;
	copy->ref_count = 1;
	return copy;
}

gboolean gdk_toplevel_layout_equal(GdkToplevelLayout *layout, GdkToplevelLayout *other)
{
	if (layout == other)
		return TRUE;
	if (!layout || !other)
		return FALSE;
	return layout->maximized == other->maximized &&
	       layout->fullscreen == other->fullscreen &&
	       layout->fullscreen_monitor == other->fullscreen_monitor &&
	       layout->resizable == other->resizable &&
	       layout->fixed_width == other->fixed_width &&
	       layout->fixed_height == other->fixed_height;
}

void gdk_toplevel_layout_set_maximized(GdkToplevelLayout *layout, gboolean maximized)
{
	g_return_if_fail(layout != NULL);
	layout->maximized = maximized;
}

void gdk_toplevel_layout_set_fullscreen(GdkToplevelLayout *layout, gboolean fullscreen,
					GdkMonitor *monitor)
{
	g_return_if_fail(layout != NULL);
	layout->fullscreen = fullscreen != FALSE;
	layout->fullscreen_monitor = monitor;
}

void gdk_toplevel_layout_set_resizable(GdkToplevelLayout *layout, gboolean resizable)
{
	g_return_if_fail(layout != NULL);
	layout->resizable = resizable;
}

gboolean gdk_toplevel_layout_get_resizable(GdkToplevelLayout *layout)
{
	g_return_val_if_fail(layout != NULL, FALSE);
	return layout->resizable;
}

gboolean gdk_toplevel_layout_get_maximized(GdkToplevelLayout *layout, gboolean *maximized)
{
	g_return_val_if_fail(layout != NULL, FALSE);
	if (maximized)
		*maximized = layout->maximized;
	return layout->maximized;
}

gboolean gdk_toplevel_layout_get_fullscreen(GdkToplevelLayout *layout, gboolean *fullscreen)
{
	g_return_val_if_fail(layout != NULL, FALSE);
	if (fullscreen)
		*fullscreen = layout->fullscreen;
	return layout->fullscreen;
}

GdkMonitor *gdk_toplevel_layout_get_fullscreen_monitor(GdkToplevelLayout *layout)
{
	g_return_val_if_fail(layout != NULL, NULL);
	return layout->fullscreen_monitor;
}

void gdk_toplevel_layout_set_fixed_size(GdkToplevelLayout *layout, int width, int height)
{
	g_return_if_fail(layout != NULL);
	layout->fixed_width = width;
	layout->fixed_height = height;
}
