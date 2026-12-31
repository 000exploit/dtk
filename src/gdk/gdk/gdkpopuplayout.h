/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK popup layout description (source-compatible subset). */
#ifndef __GDK_POPUP_LAYOUT_H__
#define __GDK_POPUP_LAYOUT_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkpopuplayout
 * @title: Popup Layout
 * @short_description: Popup positioning description
 *
 * Popup positioning description
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GdkPopupLayout:
 *
 * Refcounted description of how a popup should be positioned.
 *
 * Since: 4.0
 */
/**
 * GDK_TYPE_POPUP_LAYOUT:
 *
 * Gets the #GType of #GdkPopupLayout.
 *
 * Since: 4.0
 */
#define GDK_TYPE_POPUP_LAYOUT (gdk_popup_layout_get_type())
/**
 * gdk_popup_layout_get_type:
 *
 * Returns the #GType identifier for #GdkPopupLayout.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_popup_layout_get_type(void);
/**
 * gdk_popup_layout_new:
 * @anchor_rect: the anchor rectangle
 * @rect_anchor: the #GdkGravity anchor on the anchor rectangle
 * @surface_anchor: the #GdkGravity anchor on the popup surface
 *
 * Creates a new popup layout anchored to @anchor_rect.
 *
 * @rect_anchor and @surface_anchor default to #GDK_GRAVITY_NORTH_WEST when
 * zero.
 *
 * Returns: (transfer full) a new #GdkPopupLayout
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPopupLayout *gdk_popup_layout_new(const GdkRectangle *anchor_rect,
						GdkGravity rect_anchor,
						GdkGravity surface_anchor);
/**
 * gdk_popup_layout_ref:
 * @layout: a #GdkPopupLayout
 *
 * Increases the reference count of @layout.
 *
 * Returns: (transfer full) @layout
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPopupLayout *gdk_popup_layout_ref(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_unref:
 * @layout: a #GdkPopupLayout
 *
 * Decreases the reference count of @layout and frees it at zero.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_unref(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_copy:
 * @layout: a #GdkPopupLayout
 *
 * Creates a copy of @layout.
 *
 * Returns: (transfer full) a copy of @layout
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPopupLayout *gdk_popup_layout_copy(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_equal:
 * @layout: a #GdkPopupLayout
 * @other: another layout
 *
 * Compares two popup layouts for equality.
 *
 * Returns: %TRUE if the layouts are equal, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_popup_layout_equal(GdkPopupLayout *layout, GdkPopupLayout *other);
/**
 * gdk_popup_layout_set_anchor_rect:
 * @layout: a #GdkPopupLayout
 * @anchor_rect: the anchor rectangle
 *
 * Sets the anchor rectangle of @layout.
 *
 * A %NULL rectangle resets it to a 1x1 rectangle at (0,0).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_set_anchor_rect(GdkPopupLayout *layout,
						 const GdkRectangle *anchor_rect);
/**
 * gdk_popup_layout_get_anchor_rect:
 * @layout: a #GdkPopupLayout
 *
 * Returns the anchor rectangle of @layout.
 *
 * Returns: (transfer none) the #GdkRectangle
 *
 * Since: 4.0
 */
DTK_PUBLIC const GdkRectangle *gdk_popup_layout_get_anchor_rect(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_set_rect_anchor:
 * @layout: a #GdkPopupLayout
 * @anchor: the #GdkGravity anchor
 *
 * Sets the anchor point on the anchor rectangle.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_set_rect_anchor(GdkPopupLayout *layout, GdkGravity anchor);
/**
 * gdk_popup_layout_get_rect_anchor:
 * @layout: a #GdkPopupLayout
 *
 * Returns the anchor point on the anchor rectangle.
 *
 * Returns: (transfer none) the rectangle anchor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkGravity gdk_popup_layout_get_rect_anchor(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_set_surface_anchor:
 * @layout: a #GdkPopupLayout
 * @anchor: the #GdkGravity anchor
 *
 * Sets the anchor point on the popup surface.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_set_surface_anchor(GdkPopupLayout *layout, GdkGravity anchor);
/**
 * gdk_popup_layout_get_surface_anchor:
 * @layout: a #GdkPopupLayout
 *
 * Returns the anchor point on the popup surface.
 *
 * Returns: (transfer none) the surface anchor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkGravity gdk_popup_layout_get_surface_anchor(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_set_anchor_hints:
 * @layout: a #GdkPopupLayout
 * @anchor_hints: the #GdkAnchorHints
 *
 * Sets the positioning hints of @layout.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_set_anchor_hints(GdkPopupLayout *layout,
						  GdkAnchorHints anchor_hints);
/**
 * gdk_popup_layout_get_anchor_hints:
 * @layout: a #GdkPopupLayout
 *
 * Returns the positioning hints of @layout.
 *
 * Returns: (transfer none) the anchor hints
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkAnchorHints gdk_popup_layout_get_anchor_hints(GdkPopupLayout *layout);
/**
 * gdk_popup_layout_set_offset:
 * @layout: a #GdkPopupLayout
 * @dx: the horizontal offset
 * @dy: the vertical offset
 *
 * Sets the offset of the popup relative to the anchor.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_set_offset(GdkPopupLayout *layout, int dx, int dy);
/**
 * gdk_popup_layout_get_offset:
 * @layout: a #GdkPopupLayout
 * @dx: (out) the horizontal offset
 * @dy: (out) the vertical offset
 *
 * Returns the offset of the popup relative to the anchor.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_popup_layout_get_offset(GdkPopupLayout *layout, int *dx, int *dy);
/**
 * gdk_popup_layout_set_shadow_width:
 * @layout: a #GdkPopupLayout
 * @left: the left inset
 * @right: the right inset
 * @top: the top inset
 * @bottom: the bottom inset
 *
 * Sets the shadow width margins of @layout.
 *
 * Since: 4.2
 */
DTK_PUBLIC void gdk_popup_layout_set_shadow_width(GdkPopupLayout *layout, int left, int right,
						  int top, int bottom);
/**
 * gdk_popup_layout_get_shadow_width:
 * @layout: a #GdkPopupLayout
 * @left: (out) the left inset
 * @right: (out) the right inset
 * @top: (out) the top inset
 * @bottom: (out) the bottom inset
 *
 * Returns the shadow width margins of @layout.
 *
 * Since: 4.2
 */
DTK_PUBLIC void gdk_popup_layout_get_shadow_width(GdkPopupLayout *layout, int *left, int *right,
						  int *top, int *bottom);

G_END_DECLS

#endif /* __GDK_POPUP_LAYOUT_H__ */
