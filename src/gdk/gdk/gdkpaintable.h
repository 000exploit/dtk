/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK paintable interface. */
#ifndef __GDK_PAINTABLE_H__
#define __GDK_PAINTABLE_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkpaintable
 * @title: Paintables
 * @short_description: Drawable content with intrinsic size
 *
 * Interface for objects that can be drawn into a #GdkSnapshot at an
 * arbitrary size, such as #GdkTexture.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_PAINTABLE:
 *
 * Gets the #GType of #GdkPaintable.
 *
 * Since: 4.0
 */
#define GDK_TYPE_PAINTABLE (gdk_paintable_get_type())
/**
 * gdk_paintable_get_type:
 *
 * Returns the #GType identifier for #GdkPaintable.
 *
 * Returns: the #GType of #GdkPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_paintable_get_type(void);
/**
 * GdkPaintable:
 *
 * Interface for drawable content.
 *
 * Since: 4.0
 */
G_DECLARE_INTERFACE(GdkPaintable, gdk_paintable, GDK, PAINTABLE, GObject)

/**
 * GdkPaintableFlags:
 * @GDK_PAINTABLE_STATIC_SIZE: the size is immutable
 * @GDK_PAINTABLE_STATIC_CONTENTS: the contents are immutable
 *
 * Flags describing optimization hints of a #GdkPaintable.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_PAINTABLE_STATIC_SIZE = 1 << 0,
	GDK_PAINTABLE_STATIC_CONTENTS = 1 << 1
} GdkPaintableFlags;

/**
 * GdkPaintableInterface:
 * @g_iface: parent interface
 * @snapshot: draws the paintable at (0,0) with the given size
 * @get_current_image: returns an immutable image of the current contents
 * @get_flags: returns optimization flags
 * @get_intrinsic_width: returns the preferred width, or 0
 * @get_intrinsic_height: returns the preferred height, or 0
 * @get_intrinsic_aspect_ratio: returns the preferred aspect ratio, or 0
 *
 * Interface vtable for #GdkPaintable. Only @snapshot is mandatory.
 *
 * Since: 4.0
 */
struct _GdkPaintableInterface {
	GTypeInterface g_iface;

	void (*snapshot)(GdkPaintable *paintable, GdkSnapshot *snapshot, double width,
			 double height);
	GdkPaintable *(*get_current_image)(GdkPaintable *paintable);
	GdkPaintableFlags (*get_flags)(GdkPaintable *paintable);
	int (*get_intrinsic_width)(GdkPaintable *paintable);
	int (*get_intrinsic_height)(GdkPaintable *paintable);
	double (*get_intrinsic_aspect_ratio)(GdkPaintable *paintable);
};

/**
 * gdk_paintable_snapshot:
 * @paintable: a #GdkPaintable
 * @snapshot: a #GdkSnapshot
 * @width: the width to draw at, greater than 0
 * @height: the height to draw at, greater than 0
 *
 * Snaps the contents of @paintable into @snapshot at (0,0) with the given
 * size.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
				       double width, double height);
/**
 * gdk_paintable_get_current_image:
 * @paintable: a #GdkPaintable
 *
 * Returns an immutable #GdkPaintable representing the current contents.
 *
 * Returns: (transfer full) (nullable) a new #GdkPaintable, or %NULL
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPaintable *gdk_paintable_get_current_image(GdkPaintable *paintable);
/**
 * gdk_paintable_get_flags:
 * @paintable: a #GdkPaintable
 *
 * Returns the optimization flags of @paintable.
 *
 * Returns: the #GdkPaintableFlags
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPaintableFlags gdk_paintable_get_flags(GdkPaintable *paintable);
/**
 * gdk_paintable_get_intrinsic_width:
 * @paintable: a #GdkPaintable
 *
 * Returns the preferred width of @paintable, or 0 if none.
 *
 * Returns: the intrinsic width
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_paintable_get_intrinsic_width(GdkPaintable *paintable);
/**
 * gdk_paintable_get_intrinsic_height:
 * @paintable: a #GdkPaintable
 *
 * Returns the preferred height of @paintable, or 0 if none.
 *
 * Returns: the intrinsic height
 *
 * Since: 4.0
 */
DTK_PUBLIC int gdk_paintable_get_intrinsic_height(GdkPaintable *paintable);
/**
 * gdk_paintable_get_intrinsic_aspect_ratio:
 * @paintable: a #GdkPaintable
 *
 * Returns the preferred aspect ratio (width / height) of @paintable, or 0.
 *
 * Returns: the intrinsic aspect ratio
 *
 * Since: 4.0
 */
DTK_PUBLIC double gdk_paintable_get_intrinsic_aspect_ratio(GdkPaintable *paintable);
/**
 * gdk_paintable_compute_concrete_size:
 * @paintable: a #GdkPaintable
 * @specified_width: the width to use, or 0/negative for self-sizing
 * @specified_height: the height to use, or 0/negative for self-sizing
 * @default_width: the fallback width
 * @default_height: the fallback height
 * @concrete_width: (out) return location for the computed width
 * @concrete_height: (out) return location for the computed height
 *
 * Computes a concrete size for @paintable from specified and default sizes.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_paintable_compute_concrete_size(GdkPaintable *paintable,
						    double specified_width,
						    double specified_height,
						    double default_width,
						    double default_height,
						    double *concrete_width,
						    double *concrete_height);
/**
 * gdk_paintable_invalidate_contents:
 * @paintable: a #GdkPaintable
 *
 * Signals that the contents of @paintable changed.
 *
 * DTK emits an "invalidate-contents" signal on the object if any handler is
 * connected; it does not track invalidation state.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_paintable_invalidate_contents(GdkPaintable *paintable);
/**
 * gdk_paintable_invalidate_size:
 * @paintable: a #GdkPaintable
 *
 * Signals that the intrinsic size of @paintable changed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_paintable_invalidate_size(GdkPaintable *paintable);
/**
 * gdk_paintable_new_empty:
 * @intrinsic_width: the intrinsic width, or 0
 * @intrinsic_height: the intrinsic height, or 0
 *
 * Creates an empty #GdkPaintable with the given intrinsic size that draws
 * nothing.
 *
 * Returns: (transfer full) a new #GdkPaintable
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkPaintable *gdk_paintable_new_empty(int intrinsic_width, int intrinsic_height);

G_END_DECLS

#endif /* __GDK_PAINTABLE_H__ */
