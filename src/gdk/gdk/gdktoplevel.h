/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK toplevel functionality.
 *
 * In upstream GDK, GdkToplevel is an interface implemented by toplevel
 * surfaces. DTK is not ABI-compatible; a toplevel is simply a #GdkSurface,
 * and these functions accept #GdkToplevel pointers cast from the surface.
 */
#ifndef __GDK_TOPLEVEL_H__
#define __GDK_TOPLEVEL_H__

#include <gdk/gdktypes.h>
#include <gdk/gdksurface.h>
#include <gdk/gdktoplevellayout.h>

/**
 * SECTION:gdktoplevel
 * @title: Toplevels
 * @short_description: Toplevel surface functionality
 *
 * Toplevel surface functionality
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GdkToplevel:
 *
 * Toplevel surface functionality (implemented by #GdkSurface in DTK).
 *
 * Since: 4.0
 */
/**
 * GDK_TYPE_TOPLEVEL:
 *
 * Gets the #GType of #GdkToplevel.
 *
 * Since: 4.0
 */
#define GDK_TYPE_TOPLEVEL (gdk_toplevel_get_type())
/**
 * gdk_toplevel_get_type:
 *
 * Returns the #GType identifier for #GdkToplevel.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_toplevel_get_type(void);
/**
 * GDK_TOPLEVEL:
 * @o: a #GObject
 *
 * Casts @o to a #GdkToplevel.
 *
 * Since: 4.0
 */
#define GDK_TOPLEVEL(o) ((GdkToplevel *)(void *)(o))
/**
 * GDK_IS_TOPLEVEL:
 * @o: a #GObject
 *
 * Checks whether @o is a #GdkToplevel.
 *
 * Since: 4.0
 */
#define GDK_IS_TOPLEVEL(o) (GDK_IS_SURFACE(o))

/**
 * gdk_toplevel_present:
 * @toplevel: a #GdkToplevel
 * @layout: a #GdkPopupLayout
 *
 * Presents the toplevel surface using @layout.
 *
 * Applies maximized/fullscreen/resizable state and any fixed size from
 * @layout, then marks the surface mapped. Backend present is performed by the
 * surface/frame path.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_present(GdkToplevel *toplevel, GdkToplevelLayout *layout);
/**
 * gdk_toplevel_set_title:
 * @toplevel: a #GdkToplevel
 * @title: the title
 *
 * Sets the title of @toplevel.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_set_title(GdkToplevel *toplevel, const char *title);
/**
 * gdk_toplevel_focus:
 * @toplevel: a #GdkToplevel
 * @timestamp: the event timestamp
 *
 * Marks @toplevel as focused.
 *
 * @timestamp is currently ignored; the focused state flag is set
 * synchronously.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_focus(GdkToplevel *toplevel, guint32 timestamp);
/**
 * gdk_toplevel_get_state:
 * @toplevel: a #GdkToplevel
 *
 * Returns the current #GdkToplevelState flags of @toplevel.
 *
 * Returns: the #GdkToplevelState flags
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkToplevelState gdk_toplevel_get_state(GdkToplevel *toplevel);
/**
 * gdk_toplevel_set_transient_for:
 * @toplevel: a #GdkToplevel
 * @parent: the parent widget or surface, or %NULL
 *
 * Sets @parent as the transient parent of @toplevel.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_set_transient_for(GdkToplevel *toplevel, GdkSurface *parent);
/**
 * gdk_toplevel_set_modal:
 * @toplevel: a #GdkToplevel
 * @modal: whether the surface is modal
 *
 * Sets whether @toplevel is modal.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_set_modal(GdkToplevel *toplevel, gboolean modal);
/**
 * gdk_toplevel_set_decorated:
 * @toplevel: a #GdkToplevel
 * @decorated: whether the surface should be decorated
 *
 * Sets whether @toplevel should be decorated.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_set_decorated(GdkToplevel *toplevel, gboolean decorated);
/**
 * gdk_toplevel_set_resizable:
 * @toplevel: a #GdkToplevel
 * @resizable: whether the surface is resizable
 *
 * Sets whether @toplevel can be resized.
 *
 * This is a DTK extension; upstream GDK expresses this through
 * #GdkToplevelLayout.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_toplevel_set_resizable(GdkToplevel *toplevel, gboolean resizable);
/**
 * gdk_toplevel_minimize:
 * @toplevel: a #GdkToplevel
 *
 * Requests minimization of @toplevel.
 *
 * The DTK implementation stores no minimized state and always returns %FALSE.
 *
 * Returns: %FALSE (minimization is not implemented)
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_toplevel_minimize(GdkToplevel *toplevel);
/**
 * gdk_toplevel_begin_move:
 * @toplevel: a #GdkToplevel
 * @device: (nullable): a #GdkDevice
 * @button: the button
 * @x: the x coordinate
 * @y: the y coordinate
 * @timestamp: the event timestamp
 *
 * Begins an interactive move of @toplevel.
 *
 * The request is forwarded to the display backend.  The Wayland backend
 * submits xdg_toplevel.move using the serial of the active pointer, touch
 * or keyboard input grab; backends without interactive move support
 * (headless, DRM) treat it as a no-op.  @x and @y are surface-local
 * coordinates of the input event that started the move.  A NULL @device
 * selects the latest active input on the default seat.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_begin_move(GdkToplevel *toplevel, GdkDevice *device, int button,
					double x, double y, guint32 timestamp);
/**
 * gdk_toplevel_begin_resize:
 * @toplevel: a #GdkToplevel
 * @edge: the #GdkSurfaceEdge
 * @device: (nullable) a #GdkDevice
 * @button: the button
 * @x: the x coordinate
 * @y: the y coordinate
 * @timestamp: the event timestamp
 *
 * Begins an interactive resize of @toplevel from @edge.
 *
 * The request is forwarded to the display backend.  The Wayland backend
 * submits xdg_toplevel.resize with the matching xdg-shell edge value using
 * the serial of the active input grab; backends without interactive resize
 * support (headless, DRM) treat it as a no-op.  Invalid edge values are
 * ignored.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_begin_resize(GdkToplevel *toplevel, GdkSurfaceEdge edge,
					  GdkDevice *device, int button, double x, double y,
					  guint32 timestamp);
/**
 * gdk_toplevel_set_min_size:
 * @toplevel: a #GdkToplevel
 * @width: the width
 * @height: the height
 *
 * Sets the minimum size of @toplevel.
 *
 * This is a DTK extension.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_toplevel_set_min_size(GdkToplevel *toplevel, int width, int height);
/**
 * gdk_toplevel_set_max_size:
 * @toplevel: a #GdkToplevel
 * @width: the width
 * @height: the height
 *
 * Sets the maximum size of @toplevel.
 *
 * This is a DTK extension.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_toplevel_set_max_size(GdkToplevel *toplevel, int width, int height);

G_END_DECLS

#endif /* __GDK_TOPLEVEL_H__ */
