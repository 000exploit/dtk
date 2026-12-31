/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK popup functionality.
 *
 * As with GdkToplevel, GdkPopup is represented by the popup GdkSurface
 * itself (cast to GdkPopup *); DTK is not ABI-compatible with upstream.
 */
#ifndef __GDK_POPUP_H__
#define __GDK_POPUP_H__

#include <gdk/gdktypes.h>
#include <gdk/gdksurface.h>
#include <gdk/gdkpopuplayout.h>

/**
 * SECTION:gdkpopup
 * @title: Popups
 * @short_description: Popup surface functionality
 *
 * Popup surface functionality
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GdkPopup:
 *
 * Popup surface functionality (implemented by #GdkSurface in DTK).
 *
 * Since: 4.0
 */
/**
 * GDK_TYPE_POPUP:
 *
 * Gets the #GType of #GdkPopup.
 *
 * Since: 4.0
 */
#define GDK_TYPE_POPUP (GDK_TYPE_SURFACE)
/**
 * GDK_POPUP:
 * @o: a #GObject
 *
 * Casts @o to a #GdkPopup.
 *
 * Since: 4.0
 */
#define GDK_POPUP(o) ((GdkPopup *)(void *)(o))
/**
 * GDK_IS_POPUP:
 * @o: a #GObject
 *
 * Checks whether @o is a #GdkPopup.
 *
 * Since: 4.0
 */
#define GDK_IS_POPUP(o) (GDK_IS_SURFACE(o))

/**
 * gdk_popup_present:
 * @popup: a #GdkPopup
 * @width: the width
 * @height: the height
 * @layout: a #GdkPopupLayout
 *
 * Presents @popup with the given size and @layout.
 *
 * Returns %TRUE if the popup was presented. Headless configures synchronously;
 * Wayland uses xdg_popup and xdg_positioner.
 *
 * Returns: %TRUE if the popup was presented
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_popup_present(GdkPopup *popup, int width, int height,
				      GdkPopupLayout *layout);
/**
 * gdk_popup_get_surface_anchor:
 * @popup: a #GdkPopup
 *
 * Returns the surface anchor of @popup.
 *
 * Returns: (transfer none) the surface anchor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkGravity gdk_popup_get_surface_anchor(GdkPopup *popup);
/**
 * gdk_popup_get_rect_anchor:
 * @popup: a #GdkPopup
 *
 * Returns the rectangle anchor of @popup.
 *
 * Returns: (transfer none) the rectangle anchor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkGravity gdk_popup_get_rect_anchor(GdkPopup *popup);
/**
 * gdk_popup_get_parent:
 * @popup: a #GdkPopup
 *
 * Returns the parent surface of @popup.
 *
 * Returns: (transfer none) (nullable) the parent #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSurface *gdk_popup_get_parent(GdkPopup *popup);
/**
 * gdk_popup_get_position_x:
 * @popup: a #GdkPopup
 *
 * Returns the horizontal position of @popup relative to its parent.
 *
 * Returns: the horizontal position
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_popup_get_position_x(GdkPopup *popup);
/**
 * gdk_popup_get_position_y:
 * @popup: a #GdkPopup
 *
 * Returns the vertical position of @popup relative to its parent.
 *
 * Returns: the vertical position
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_popup_get_position_y(GdkPopup *popup);
/**
 * gdk_popup_get_autohide:
 * @popup: a #GdkPopup
 *
 * Returns whether @popup closes automatically when it loses focus.
 *
 * Returns: the autohide state of @popup
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_popup_get_autohide(GdkPopup *popup);

G_END_DECLS

#endif /* __GDK_POPUP_H__ */
