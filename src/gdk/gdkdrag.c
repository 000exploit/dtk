/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GdkDrag — in-process drag handle (no platform DnD negotiation). */
#include "gdk-private.h"

struct _GdkDrag {
	GObject parent_instance;
	GdkSurface *surface; /* borrowed */
	GdkDevice *device; /* borrowed */
	GdkContentProvider *content; /* owned */
	GdkDragAction actions;
	GdkDragAction selected_action;
	int hot_x;
	int hot_y;
};

G_DEFINE_FINAL_TYPE(GdkDrag, gdk_drag, G_TYPE_OBJECT)

static void gdk_drag_finalize(GObject *object)
{
	GdkDrag *self = GDK_DRAG(object);
	g_clear_object(&self->content);
	G_OBJECT_CLASS(gdk_drag_parent_class)->finalize(object);
}

static void gdk_drag_class_init(GdkDragClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_drag_finalize;
}

static void gdk_drag_init(GdkDrag *self)
{
	(void)self;
}

GdkDrag *gdk_drag_begin(GdkSurface *surface, GdkDevice *device, GdkContentProvider *content,
			GdkDragAction actions, double dx, double dy)
{
	GdkDrag *self = g_object_new(GDK_TYPE_DRAG, NULL);
	self->surface = surface;
	self->device = device;
	self->content = content ? g_object_ref(content) : NULL;
	self->actions = actions;
	self->selected_action = actions;
	self->hot_x = (int)dx;
	self->hot_y = (int)dy;
	return self;
}

void gdk_drag_drop_done(GdkDrag *drag, gboolean success)
{
	g_return_if_fail(GDK_IS_DRAG(drag));
	if (!success)
		drag->selected_action = GDK_ACTION_NONE;
}

void gdk_drag_set_hotspot(GdkDrag *drag, int hot_x, int hot_y)
{
	g_return_if_fail(GDK_IS_DRAG(drag));
	drag->hot_x = hot_x;
	drag->hot_y = hot_y;
}

GdkContentProvider *gdk_drag_get_content(GdkDrag *drag)
{
	g_return_val_if_fail(GDK_IS_DRAG(drag), NULL);
	return drag->content;
}

GdkSurface *gdk_drag_get_surface(GdkDrag *drag)
{
	g_return_val_if_fail(GDK_IS_DRAG(drag), NULL);
	return drag->surface;
}

GdkDevice *gdk_drag_get_device(GdkDrag *drag)
{
	g_return_val_if_fail(GDK_IS_DRAG(drag), NULL);
	return drag->device;
}

GdkDragAction gdk_drag_get_actions(GdkDrag *drag)
{
	g_return_val_if_fail(GDK_IS_DRAG(drag), GDK_ACTION_NONE);
	return drag->actions;
}

GdkDragAction gdk_drag_get_selected_action(GdkDrag *drag)
{
	g_return_val_if_fail(GDK_IS_DRAG(drag), GDK_ACTION_NONE);
	return drag->selected_action;
}
