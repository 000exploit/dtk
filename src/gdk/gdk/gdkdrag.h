/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GdkDrag — source-side drag-and-drop handle. */
#ifndef __GDK_DRAG_H__
#define __GDK_DRAG_H__

#include <gdk/gdktypes.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GDK_TYPE_DRAG (gdk_drag_get_type())
DTK_PUBLIC GType gdk_drag_get_type(void);
G_DECLARE_FINAL_TYPE(GdkDrag, gdk_drag, GDK, DRAG, GObject)

DTK_PUBLIC GdkDrag *gdk_drag_begin(GdkSurface *surface, GdkDevice *device,
				   GdkContentProvider *content, GdkDragAction actions,
				   double dx, double dy);
DTK_PUBLIC void gdk_drag_drop_done(GdkDrag *drag, gboolean success);
DTK_PUBLIC void gdk_drag_set_hotspot(GdkDrag *drag, int hot_x, int hot_y);
DTK_PUBLIC GdkContentProvider *gdk_drag_get_content(GdkDrag *drag);
DTK_PUBLIC GdkSurface *gdk_drag_get_surface(GdkDrag *drag);
DTK_PUBLIC GdkDevice *gdk_drag_get_device(GdkDrag *drag);
DTK_PUBLIC GdkDragAction gdk_drag_get_actions(GdkDrag *drag);
DTK_PUBLIC GdkDragAction gdk_drag_get_selected_action(GdkDrag *drag);

G_END_DECLS

#endif /* __GDK_DRAG_H__ */
