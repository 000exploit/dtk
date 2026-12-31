/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK popup surfaces and GdkPopupLayout. */
#include "gdk-private.h"

#include <string.h>

struct _GdkPopupLayout {
	gint ref_count;
	GdkRectangle anchor_rect;
	GdkGravity rect_anchor;
	GdkGravity surface_anchor;
	GdkAnchorHints anchor_hints;
	int dx;
	int dy;
	int shadow_left, shadow_right, shadow_top, shadow_bottom;
};

static gpointer popup_layout_boxed_copy(gpointer boxed)
{
	return gdk_popup_layout_ref(boxed);
}

static void popup_layout_boxed_free(gpointer boxed)
{
	gdk_popup_layout_unref(boxed);
}

GType gdk_popup_layout_get_type(void)
{
	static gsize id;

	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GdkPopupLayout",
						       popup_layout_boxed_copy,
						       popup_layout_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GdkPopupLayout *gdk_popup_layout_new(const GdkRectangle *anchor_rect, GdkGravity rect_anchor,
				     GdkGravity surface_anchor)
{
	GdkPopupLayout *layout = g_new0(GdkPopupLayout, 1);

	layout->ref_count = 1;
	if (anchor_rect)
		layout->anchor_rect = *anchor_rect;
	layout->rect_anchor = rect_anchor ? rect_anchor : GDK_GRAVITY_NORTH_WEST;
	layout->surface_anchor = surface_anchor ? surface_anchor : GDK_GRAVITY_NORTH_WEST;
	return layout;
}

GdkPopupLayout *gdk_popup_layout_ref(GdkPopupLayout *layout)
{
	if (layout)
		layout->ref_count++;
	return layout;
}

void gdk_popup_layout_unref(GdkPopupLayout *layout)
{
	if (!layout)
		return;
	if (--layout->ref_count <= 0)
		g_free(layout);
}

GdkPopupLayout *gdk_popup_layout_copy(GdkPopupLayout *layout)
{
	g_return_val_if_fail(layout != NULL, NULL);
	GdkPopupLayout *copy = g_new(GdkPopupLayout, 1);

	*copy = *layout;
	copy->ref_count = 1;
	return copy;
}

gboolean gdk_popup_layout_equal(GdkPopupLayout *layout, GdkPopupLayout *other)
{
	if (layout == other)
		return TRUE;
	if (!layout || !other)
		return FALSE;
	return gdk_rectangle_equal(&layout->anchor_rect, &other->anchor_rect) &&
	       layout->rect_anchor == other->rect_anchor &&
	       layout->surface_anchor == other->surface_anchor &&
	       layout->anchor_hints == other->anchor_hints && layout->dx == other->dx &&
	       layout->dy == other->dy && layout->shadow_left == other->shadow_left &&
	       layout->shadow_right == other->shadow_right &&
	       layout->shadow_top == other->shadow_top &&
	       layout->shadow_bottom == other->shadow_bottom;
}

void gdk_popup_layout_set_anchor_rect(GdkPopupLayout *layout, const GdkRectangle *anchor_rect)
{
	g_return_if_fail(layout != NULL);
	if (anchor_rect)
		layout->anchor_rect = *anchor_rect;
	else
		layout->anchor_rect = GDK_RECTANGLE_INIT(0, 0, 1, 1);
}

const GdkRectangle *gdk_popup_layout_get_anchor_rect(GdkPopupLayout *layout)
{
	g_return_val_if_fail(layout != NULL, NULL);
	return &layout->anchor_rect;
}

void gdk_popup_layout_set_rect_anchor(GdkPopupLayout *layout, GdkGravity anchor)
{
	g_return_if_fail(layout != NULL);
	layout->rect_anchor = anchor;
}

GdkGravity gdk_popup_layout_get_rect_anchor(GdkPopupLayout *layout)
{
	g_return_val_if_fail(layout != NULL, GDK_GRAVITY_NORTH_WEST);
	return layout->rect_anchor;
}

void gdk_popup_layout_set_surface_anchor(GdkPopupLayout *layout, GdkGravity anchor)
{
	g_return_if_fail(layout != NULL);
	layout->surface_anchor = anchor;
}

GdkGravity gdk_popup_layout_get_surface_anchor(GdkPopupLayout *layout)
{
	g_return_val_if_fail(layout != NULL, GDK_GRAVITY_NORTH_WEST);
	return layout->surface_anchor;
}

void gdk_popup_layout_set_anchor_hints(GdkPopupLayout *layout, GdkAnchorHints anchor_hints)
{
	g_return_if_fail(layout != NULL);
	layout->anchor_hints = anchor_hints;
}

GdkAnchorHints gdk_popup_layout_get_anchor_hints(GdkPopupLayout *layout)
{
	g_return_val_if_fail(layout != NULL, 0);
	return layout->anchor_hints;
}

void gdk_popup_layout_set_offset(GdkPopupLayout *layout, int dx, int dy)
{
	g_return_if_fail(layout != NULL);
	layout->dx = dx;
	layout->dy = dy;
}

void gdk_popup_layout_get_offset(GdkPopupLayout *layout, int *dx, int *dy)
{
	g_return_if_fail(layout != NULL);
	if (dx)
		*dx = layout->dx;
	if (dy)
		*dy = layout->dy;
}

void gdk_popup_layout_set_shadow_width(GdkPopupLayout *layout, int left, int right, int top,
				       int bottom)
{
	g_return_if_fail(layout != NULL);
	layout->shadow_left = left;
	layout->shadow_right = right;
	layout->shadow_top = top;
	layout->shadow_bottom = bottom;
}

void gdk_popup_layout_get_shadow_width(GdkPopupLayout *layout, int *left, int *right, int *top,
				       int *bottom)
{
	g_return_if_fail(layout != NULL);
	if (left)
		*left = layout->shadow_left;
	if (right)
		*right = layout->shadow_right;
	if (top)
		*top = layout->shadow_top;
	if (bottom)
		*bottom = layout->shadow_bottom;
}

/* ------------------------------------------------------------------ */
/* Popup surfaces                                                      */
/* ------------------------------------------------------------------ */

void dtk_gdk_surface_set_popup_layout(GdkSurface *surface, int width, int height,
				      const GdkRectangle *anchor_rect, GdkGravity rect_anchor,
				      GdkGravity surface_anchor, GdkAnchorHints hints,
				      int offset_x, int offset_y)
{
	if (!surface)
		return;
	surface->popup_width = width;
	surface->popup_height = height;
	if (anchor_rect)
		surface->popup_anchor_rect = *anchor_rect;
	else
		surface->popup_anchor_rect = GDK_RECTANGLE_INIT(0, 0, 1, 1);
	surface->popup_rect_anchor = rect_anchor;
	surface->popup_surface_anchor = surface_anchor;
	surface->popup_anchor_hints = hints;
	surface->popup_offset_x = offset_x;
	surface->popup_offset_y = offset_y;
}

GdkSurface *gdk_surface_new_popup(GdkSurface *parent, gboolean autohide)
{
	g_return_val_if_fail(GDK_IS_SURFACE(parent), NULL);
	GdkDisplay *display = parent->display;

	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	if (display->closed) {
		g_warning("gdk_surface_new_popup: display is closed");
		return NULL;
	}
	if (parent->destroyed) {
		g_warning("gdk_surface_new_popup: parent is destroyed");
		return NULL;
	}
	GdkSurface *surface = g_object_new(GDK_TYPE_SURFACE, NULL);

	surface->display = display;
	surface->is_toplevel = FALSE;
	surface->is_popup = TRUE;
	surface->popup_autohide = autohide != FALSE;
	surface->transient_for = parent;
	surface->decorated = FALSE;
	surface->width = 1;
	surface->height = 1;
	surface->frame_clock = dtk_gdk_frame_clock_new(surface);
	const DtkGdkBackend *backend = display->backend;

	if (backend && backend->surface_create) {
		GError *error = NULL;

		if (!backend->surface_create(surface, &error)) {
			g_warning("gdk_surface_new_popup: %s",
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

static uint32_t anchor_to_xdg(GdkGravity gravity)
{
	switch (gravity) {
	case GDK_GRAVITY_NORTH_WEST:
		return 5; /* top_left */
	case GDK_GRAVITY_NORTH:
		return 1; /* top */
	case GDK_GRAVITY_NORTH_EAST:
		return 7; /* top_right */
	case GDK_GRAVITY_WEST:
		return 3; /* left */
	case GDK_GRAVITY_CENTER:
		return 0; /* none */
	case GDK_GRAVITY_EAST:
		return 4; /* right */
	case GDK_GRAVITY_SOUTH_WEST:
		return 6; /* bottom_left */
	case GDK_GRAVITY_SOUTH:
		return 2; /* bottom */
	case GDK_GRAVITY_SOUTH_EAST:
		return 8; /* bottom_right */
	case GDK_GRAVITY_STATIC:
	default:
		return 5;
	}
}

gboolean gdk_popup_present(GdkPopup *popup, int width, int height, GdkPopupLayout *layout)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	g_return_val_if_fail(surface->is_popup, FALSE);
	if (surface->destroyed || !surface->display || surface->display->closed)
		return FALSE;
	if (width <= 0 || height <= 0)
		return FALSE;
	GdkRectangle anchor = layout ? *gdk_popup_layout_get_anchor_rect(layout) :
				       GDK_RECTANGLE_INIT(0, 0, 1, 1);
	GdkGravity rect_anchor = layout ? gdk_popup_layout_get_rect_anchor(layout) :
					  GDK_GRAVITY_NORTH_WEST;
	GdkGravity surf_anchor = layout ? gdk_popup_layout_get_surface_anchor(layout) :
					  GDK_GRAVITY_NORTH_WEST;
	GdkAnchorHints hints = layout ? gdk_popup_layout_get_anchor_hints(layout) : 0;
	int dx = 0, dy = 0;

	if (layout)
		gdk_popup_layout_get_offset(layout, &dx, &dy);
	dtk_gdk_surface_set_popup_layout(surface, width, height, &anchor,
					 rect_anchor, surf_anchor, hints, dx, dy);
	(void)anchor_to_xdg;
	if (!surface->mapped) {
		surface->popup_x = anchor.x + dx;
		surface->popup_y = anchor.y + dy;
		dtk_gdk_surface_configure(surface, width, height);
		dtk_gdk_surface_mark_mapped(surface, TRUE);
	} else {
		/* Update requested size and trigger a reposition where supported. */
		surface->width = width;
		surface->height = height;
		surface->popup_x = anchor.x + dx;
		surface->popup_y = anchor.y + dy;
#ifdef DTK_GFX_ENABLE_WAYLAND
		if (surface->display->backend &&
		    strcmp(surface->display->backend->name, "wayland") == 0) {
			if (!dtk_gdk_wayland_popup_present(surface))
				return FALSE;
		}
#endif
		gdk_surface_request_layout(surface);
		gdk_surface_queue_render(surface);
	}
	return TRUE;
}

GdkGravity gdk_popup_get_surface_anchor(GdkPopup *popup)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), GDK_GRAVITY_NORTH_WEST);
	return surface->popup_surface_anchor ? surface->popup_surface_anchor :
					       GDK_GRAVITY_NORTH_WEST;
}

GdkGravity gdk_popup_get_rect_anchor(GdkPopup *popup)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), GDK_GRAVITY_NORTH_WEST);
	return surface->popup_rect_anchor ? surface->popup_rect_anchor : GDK_GRAVITY_NORTH_WEST;
}

GdkSurface *gdk_popup_get_parent(GdkPopup *popup)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), NULL);
	return surface->transient_for;
}

int gdk_popup_get_position_x(GdkPopup *popup)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), 0);
	return surface->popup_x;
}

int gdk_popup_get_position_y(GdkPopup *popup)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), 0);
	return surface->popup_y;
}

gboolean gdk_popup_get_autohide(GdkPopup *popup)
{
	GdkSurface *surface = (GdkSurface *)(void *)popup;

	g_return_val_if_fail(GDK_IS_SURFACE(surface), FALSE);
	return surface->popup_autohide;
}
