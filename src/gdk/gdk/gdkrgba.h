/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK RGBA color type and helpers. */
#ifndef __GDK_RGBA_H__
#define __GDK_RGBA_H__

#include <glib.h>

/**
 * SECTION:gdkrgba
 * @title: Colors
 * @short_description: Floating-point RGBA colors and helpers
 *
 * Floating-point RGBA colors and helpers
 *
 * Since: 4.0
 */

G_BEGIN_DECLS
#define GDK_TYPE_RGBA (gdk_rgba_get_type())


#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GdkRGBA:
 * @red: red component, 0..1
 * @green: green component, 0..1
 * @blue: blue component, 0..1
 * @alpha: alpha component, 0..1
 *
 * A floating-point RGBA color.
 *
 * Since: 4.0
 */
struct _GdkRGBA {
	float red;
	float green;
	float blue;
	float alpha;
};

/**
 * GDK_RGBA:
 * @r: red component, 0..1
 * @g: green component, 0..1
 * @b: blue component, 0..1
 * @a: alpha component, 0..1
 *
 * Compound literal helper for #GdkRGBA.
 *
 * Since: 4.0
 */
#define GDK_RGBA(r, g, b, a) ((GdkRGBA){ (r), (g), (b), (a) })

/**
 * gdk_rgba_get_type:
 *
 * Returns the #GType identifier for #GdkRGBA.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_rgba_get_type(void);
/**
 * gdk_rgba_copy:
 * @rgba: the #GdkRGBA to parse or use
 *
 * Creates a copy of @rgba.
 *
 * Returns: (transfer full) a newly allocated copy of @rgba
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkRGBA *gdk_rgba_copy(const GdkRGBA *rgba);
/**
 * gdk_rgba_free:
 * @rgba: the #GdkRGBA to parse or use
 *
 * Frees @rgba.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_rgba_free(GdkRGBA *rgba);
/**
 * gdk_rgba_parse:
 * @rgba: the #GdkRGBA to parse or use
 * @spec: a color specification string
 *
 * Parses a color specification into @rgba.
 *
 * Supports #rgb/#rrggbb/#rrggbbaa, rgb()/rgba(), named colors and
 * "transparent".
 *
 * Returns: %TRUE if @spec was parsed successfully, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rgba_parse(GdkRGBA *rgba, const char *spec);
/**
 * gdk_rgba_equal:
 * @p1: the first value to compare
 * @p2: the second value to compare
 *
 * Compares two #GdkRGBA values for equality.
 *
 * Returns: %TRUE if the colors are equal
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rgba_equal(gconstpointer p1, gconstpointer p2);
/**
 * gdk_rgba_hash:
 * @p: a value to hash
 *
 * Computes a hash value for a #GdkRGBA.
 *
 * Returns: a hash value for @p
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gdk_rgba_hash(gconstpointer p);
/**
 * gdk_rgba_to_string:
 * @rgba: the #GdkRGBA to parse or use
 *
 * Formats @rgba as a CSS color string.
 *
 * Returns: (transfer full) a newly allocated color string
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gdk_rgba_to_string(const GdkRGBA *rgba);
/**
 * gdk_rgba_is_clear:
 * @rgba: the #GdkRGBA to parse or use
 *
 * Returns whether @rgba is fully transparent.
 *
 * Returns: %TRUE if @rgba is fully transparent
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rgba_is_clear(const GdkRGBA *rgba);
/**
 * gdk_rgba_is_opaque:
 * @rgba: the #GdkRGBA to parse or use
 *
 * Returns whether @rgba is fully opaque.
 *
 * Returns: %TRUE if @rgba is fully opaque
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_rgba_is_opaque(const GdkRGBA *rgba);

G_END_DECLS

#endif /* __GDK_RGBA_H__ */
