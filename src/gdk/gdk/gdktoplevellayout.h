/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK toplevel layout description. */
#ifndef __GDK_TOPLEVEL_LAYOUT_H__
#define __GDK_TOPLEVEL_LAYOUT_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdktoplevellayout
 * @title: Toplevel Layout
 * @short_description: Description of how a toplevel should be presented
 *
 * Description of how a toplevel should be presented
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif



/**
 * GdkToplevelLayout:
 *
 * Refcounted description of how a toplevel should be presented.
 *
 * Since: 4.0
 */
/**
 * GDK_TYPE_TOPLEVEL_LAYOUT:
 *
 * Gets the #GType of #GdkToplevelLayout.
 *
 * Since: 4.0
 */
#define GDK_TYPE_TOPLEVEL_LAYOUT (gdk_toplevel_layout_get_type())
/**
 * gdk_toplevel_layout_get_type:
 *
 * Returns the #GType identifier for #GdkToplevelLayout.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_toplevel_layout_get_type(void);
/**
 * gdk_toplevel_layout_new:
 *
 * Creates a new #GdkToplevelLayout.
 *
 * Returns: (transfer none) a new object
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkToplevelLayout *gdk_toplevel_layout_new(void);
/**
 * gdk_toplevel_layout_ref:
 * @layout: a #GdkPopupLayout
 *
 * Increases the reference count of @layout.
 *
 * Returns: (transfer none) the #GdkToplevelLayout
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkToplevelLayout *gdk_toplevel_layout_ref(GdkToplevelLayout *layout);
/**
 * gdk_toplevel_layout_unref:
 * @layout: a #GdkPopupLayout
 *
 * Decreases the reference count of @layout and frees it at zero.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_layout_unref(GdkToplevelLayout *layout);
/**
 * gdk_toplevel_layout_copy:
 * @layout: a #GdkPopupLayout
 *
 * Creates a copy of @layout.
 *
 * Returns: (transfer none) the #GdkToplevelLayout
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkToplevelLayout *gdk_toplevel_layout_copy(GdkToplevelLayout *layout);
/**
 * gdk_toplevel_layout_equal:
 * @layout: a #GdkPopupLayout
 * @other: another layout
 *
 * Compares two toplevel layouts for equality.
 *
 * Returns: %TRUE if the layouts are equal, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_toplevel_layout_equal(GdkToplevelLayout *layout,
					      GdkToplevelLayout *other);
/**
 * gdk_toplevel_layout_set_maximized:
 * @layout: a #GdkPopupLayout
 * @maximized: whether to maximize
 *
 * Sets the maximized state of @layout.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_layout_set_maximized(GdkToplevelLayout *layout, gboolean maximized);
/**
 * gdk_toplevel_layout_set_fullscreen:
 * @layout: a #GdkPopupLayout
 * @fullscreen: whether to become fullscreen
 * @monitor: (nullable) a #GdkMonitor
 *
 * Sets the fullscreen state of @layout.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_layout_set_fullscreen(GdkToplevelLayout *layout, gboolean fullscreen,
						   GdkMonitor *monitor);
/**
 * gdk_toplevel_layout_get_maximized:
 * @layout: a #GdkPopupLayout
 * @maximized: (out) whether to maximize
 *
 * Gets the maximized state of @layout.
 *
 * Returns: the maximized state of @layout
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_toplevel_layout_get_maximized(GdkToplevelLayout *layout,
						      gboolean *maximized);
/**
 * gdk_toplevel_layout_get_fullscreen:
 * @layout: a #GdkPopupLayout
 * @fullscreen: (out) whether to become fullscreen
 *
 * Gets the fullscreen state of @layout.
 *
 * Returns: the fullscreen state of @layout
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_toplevel_layout_get_fullscreen(GdkToplevelLayout *layout,
						       gboolean *fullscreen);
/**
 * gdk_toplevel_layout_get_fullscreen_monitor:
 * @layout: a #GdkPopupLayout
 *
 * Gets the fullscreen monitor of @layout.
 *
 * Returns: (transfer none) (nullable) the #GdkMonitor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkMonitor *gdk_toplevel_layout_get_fullscreen_monitor(GdkToplevelLayout *layout);
/**
 * gdk_toplevel_layout_set_resizable:
 * @layout: a #GdkPopupLayout
 * @resizable: whether the surface is resizable
 *
 * Sets the resizable flag of @layout.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_toplevel_layout_set_resizable(GdkToplevelLayout *layout, gboolean resizable);
/**
 * gdk_toplevel_layout_get_resizable:
 * @layout: a #GdkPopupLayout
 *
 * Gets the resizable flag of @layout.
 *
 * Returns: the resizable setting of @layout
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_toplevel_layout_get_resizable(GdkToplevelLayout *layout);
/* DTK extension: fixed surface size hint consumed by the headless/DTK GDK. */
/**
 * gdk_toplevel_layout_set_fixed_size:
 * @layout: a #GdkPopupLayout
 * @width: the width
 * @height: the height
 *
 * Sets the fixed size of @layout.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_toplevel_layout_set_fixed_size(GdkToplevelLayout *layout, int width,
						   int height);

G_END_DECLS

#endif /* __GDK_TOPLEVEL_LAYOUT_H__ */
