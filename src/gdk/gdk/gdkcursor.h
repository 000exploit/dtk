/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK cursor object (source-compatible subset of GDK 4 cursors). */
#ifndef __GDK_CURSOR_H__
#define __GDK_CURSOR_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkcursor
 * @title: Cursors
 * @short_description: Cursor objects and built-in cursor shapes
 *
 * Cursor objects and built-in cursor shapes
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_CURSOR:
 *
 * Gets the #GType of #GdkCursor.
 *
 * Since: 4.0
 */
#define GDK_TYPE_CURSOR (gdk_cursor_get_type())
/**
 * gdk_cursor_get_type:
 *
 * Returns the #GType identifier for #GdkCursor.
 *
 * Returns: the #GType of #GdkCursor
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_cursor_get_type(void);
/**
 * GdkCursor:
 *
 * Represents a cursor shape.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkCursor, gdk_cursor, GDK, CURSOR, GObject)

/**
 * gdk_cursor_new_from_name:
 * @name: the name
 * @fallback: (nullable) a fallback #GdkCursor, or %NULL
 *
 * Creates a cursor from a named cursor shape.
 *
 * DTK maps a compact built-in set of names (for example "default", "pointer",
 * "text", "crosshair", "move", "not-allowed", "wait", "ew-resize",
 * "ns-resize", "grab", "help", "context-menu", "zoom-in" and "col-resize") to
 * built-in shapes; unknown names fall back to the default arrow.
 *
 * Returns: (transfer full) (nullable) a new #GdkCursor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkCursor *gdk_cursor_new_from_name(const char *name, GdkCursor *fallback);
/**
 * gdk_cursor_new_from_texture:
 * @texture: a #GdkTexture
 * @hotspot_x: the horizontal hotspot coordinate
 * @hotspot_y: the vertical hotspot coordinate
 * @fallback: (nullable) a fallback #GdkCursor, or %NULL
 *
 * Creates a cursor from a texture.
 *
 * DTK has no texture implementation yet: the function returns a reference to
 * @fallback when given, otherwise a new default arrow cursor.
 *
 * Returns: (transfer full) a new #GdkCursor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkCursor *gdk_cursor_new_from_texture(GdkTexture *texture, int hotspot_x,
						  int hotspot_y, GdkCursor *fallback);
/**
 * gdk_cursor_get_fallback:
 * @cursor: a #GdkCursor
 *
 * Returns the fallback cursor of @cursor, or %NULL.
 *
 * Returns: (transfer none) (nullable) the fallback #GdkCursor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkCursor *gdk_cursor_get_fallback(GdkCursor *cursor);
/**
 * gdk_cursor_get_name:
 * @cursor: a #GdkCursor
 *
 * Returns the name of @cursor.
 *
 * Returns: (transfer none) (nullable) the cursor name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gdk_cursor_get_name(GdkCursor *cursor);
/**
 * gdk_cursor_get_texture:
 * @cursor: a #GdkCursor
 *
 * Returns the texture of @cursor.
 *
 * DTK does not implement texture cursors yet and always returns %NULL.
 *
 * Returns: (transfer none) (nullable) always %NULL
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkTexture *gdk_cursor_get_texture(GdkCursor *cursor);
/**
 * gdk_cursor_get_hotspot_x:
 * @cursor: a #GdkCursor
 *
 * Returns the horizontal hotspot of @cursor (always 0 in DTK).
 *
 * Returns: the hotspot x
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_cursor_get_hotspot_x(GdkCursor *cursor);
/**
 * gdk_cursor_get_hotspot_y:
 * @cursor: a #GdkCursor
 *
 * Returns the vertical hotspot of @cursor (always 0 in DTK).
 *
 * Returns: the hotspot y
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_cursor_get_hotspot_y(GdkCursor *cursor);

G_END_DECLS

#endif /* __GDK_CURSOR_H__ */
