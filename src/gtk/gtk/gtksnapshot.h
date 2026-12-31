/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSnapshot rendering recorder. */
#ifndef __GTK_SNAPSHOT_H__
#define __GTK_SNAPSHOT_H__

#include <gtk/gtktypes.h>
#include <gdk/gdksnapshot.h>
#include <gdk/gdkrgba.h>
#include <gsk/gskrendernode.h>
#include <gsk/gskroundedrect.h>
#include <gsk/gskpath.h>
#include <gsk/gskstroke.h>
#include <gsk/gskrendernode.h>
#include <gsk/gsklineargradientnode.h>
#include <gsk/gskradialgradientnode.h>
#include <gsk/gskconicgradientnode.h>

#ifndef __DTK_CAIRO_T_DECLARED
#define __DTK_CAIRO_T_DECLARED
typedef struct _cairo cairo_t;
#endif

/**
 * SECTION:gtksnapshot
 * @title: Snapshot
 * @short_description: Rendering recorder for widgets
 *
 * Rendering recorder for widgets
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gtk_snapshot_new:
 *
 * Creates a new #GtkSnapshot.
 *
 * Returns: (transfer full) a new #GtkSnapshot
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSnapshot *gtk_snapshot_new(void);
/**
 * gtk_snapshot_free_to_node:
 * @snapshot: a #GtkSnapshot
 *
 * Frees @snapshot and returns the recorded render node.
 *
 * Returns: (transfer full) (nullable) the recorded #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gtk_snapshot_free_to_node(GtkSnapshot *snapshot);
/**
 * gtk_snapshot_to_node:
 * @snapshot: a #GtkSnapshot
 *
 * Returns the recorded render node without freeing @snapshot.
 *
 * Returns: (transfer none) (nullable) the recorded #GskRenderNode
 *
 * Since: 4.0
 */
DTK_PUBLIC GskRenderNode *gtk_snapshot_to_node(GtkSnapshot *snapshot);
DTK_PUBLIC GdkPaintable *gtk_snapshot_free_to_paintable(GtkSnapshot *snapshot,
							const graphene_size_t *size);
DTK_PUBLIC GdkPaintable *gtk_snapshot_to_paintable(GtkSnapshot *snapshot,
						   const graphene_size_t *size);
DTK_PUBLIC void gtk_snapshot_push_mask(GtkSnapshot *snapshot, GskMaskMode mask_mode);
DTK_PUBLIC void gtk_snapshot_push_cross_fade(GtkSnapshot *snapshot, double progress);
DTK_PUBLIC void gtk_snapshot_append_scaled_texture(GtkSnapshot *snapshot, GdkTexture *texture,
						   GskScalingFilter filter,
						   const graphene_rect_t *bounds);
DTK_PUBLIC void gtk_snapshot_append_inset_shadow(GtkSnapshot *snapshot,
						 const GskRoundedRect *outline,
						 const GdkRGBA *color, float dx, float dy,
						 float spread, float blur_radius);
DTK_PUBLIC void gtk_snapshot_append_outset_shadow(GtkSnapshot *snapshot,
						  const GskRoundedRect *outline,
						  const GdkRGBA *color, float dx, float dy,
						  float spread, float blur_radius);
DTK_PUBLIC void gtk_snapshot_transform_matrix(GtkSnapshot *snapshot,
					      const graphene_matrix_t *matrix);
/**
 * gtk_snapshot_save:
 * @snapshot: a #GtkSnapshot
 *
 * Saves the current snapshot state on the state stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_save(GtkSnapshot *snapshot);
/**
 * gtk_snapshot_restore:
 * @snapshot: a #GtkSnapshot
 *
 * Restores the previously saved snapshot state.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_restore(GtkSnapshot *snapshot);
/**
 * gtk_snapshot_pop:
 * @snapshot: a #GtkSnapshot
 *
 * Pops the current clip or opacity state from the stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_pop(GtkSnapshot *snapshot);
/**
 * gtk_snapshot_push_opacity:
 * @snapshot: a #GtkSnapshot
 * @opacity: the opacity factor, between 0.0 and 1.0
 *
 * Pushes an opacity group onto @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_push_opacity(GtkSnapshot *snapshot, double opacity);
/**
 * gtk_snapshot_push_clip:
 * @snapshot: a #GtkSnapshot
 * @bounds: the bounds rectangle
 *
 * Pushes a rectangular clip onto @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_push_clip(GtkSnapshot *snapshot, const graphene_rect_t *bounds);
/**
 * gtk_snapshot_push_rounded_clip:
 * @snapshot: a #GtkSnapshot
 * @bounds: the bounds rectangle
 *
 * Pushes a rounded clip onto @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_push_rounded_clip(GtkSnapshot *snapshot,
					       const GskRoundedRect *bounds);
/**
 * gtk_snapshot_append_node:
 * @snapshot: a #GtkSnapshot
 * @node: a #GskRenderNode
 *
 * Appends @node to @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_append_node(GtkSnapshot *snapshot, GskRenderNode *node);
/**
 * gtk_snapshot_append_cairo:
 * @snapshot: a #GtkSnapshot
 * @bounds: the bounds for the new Cairo context
 *
 * Creates a Cairo-compatible context that appends drawing operations to
 * @snapshot. Release it with cairo_destroy().
 *
 * Returns: (transfer full): a new drawing context
 *
 * Since: 4.0
 */
DTK_PUBLIC cairo_t *gtk_snapshot_append_cairo(GtkSnapshot *snapshot,
					      const graphene_rect_t *bounds);
/**
 * gtk_snapshot_append_color:
 * @snapshot: a #GtkSnapshot
 * @color: the color
 * @bounds: the bounds rectangle
 *
 * Appends a solid color rectangle to @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_append_color(GtkSnapshot *snapshot, const GdkRGBA *color,
					  const graphene_rect_t *bounds);
/**
 * gtk_snapshot_translate:
 * @snapshot: a #GtkSnapshot
 * @point: a point
 *
 * Translates the current snapshot transform by @point.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_translate(GtkSnapshot *snapshot, const graphene_point_t *point);
/**
 * gtk_snapshot_transform:
 * @snapshot: a #GtkSnapshot
 * @transform: (nullable) the transform
 *
 * Applies @transform to the current snapshot transform.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_transform(GtkSnapshot *snapshot, GskTransform *transform);
/**
 * gtk_snapshot_scale:
 * @snapshot: a #GtkSnapshot
 * @sx: the horizontal scale factor
 * @sy: the vertical scale factor
 *
 * Pushes a scale transform on @snapshot.
 *
 * DTK records the call for compatibility but the snapshot renderer currently
 * treats scale as a no-op.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_scale(GtkSnapshot *snapshot, float sx, float sy);
/**
 * gtk_snapshot_rotate:
 * @snapshot: a #GtkSnapshot
 * @angle: the rotation angle in degrees
 *
 * Pushes a rotation transform on @snapshot.
 *
 * DTK records the call for compatibility but the snapshot renderer currently
 * treats rotate as a no-op.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_rotate(GtkSnapshot *snapshot, float angle);

/* DTK extension: append a text run (used by GtkLabel/GtkButton; upstream
 * uses Pango layouts through gtk_snapshot_append_layout()). */
/**
 * gtk_snapshot_append_linear_gradient:
 * @snapshot: a #GtkSnapshot
 * @bounds: the rectangle to render the gradient into
 * @start_point: the point at which the gradient begins
 * @end_point: the point at which the gradient finishes
 * @stops: (array length=n_stops): the color stops
 * @n_stops: number of color stops
 *
 * Appends a linear gradient node to @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_append_linear_gradient(GtkSnapshot *snapshot,
						    const graphene_rect_t *bounds,
						    const graphene_point_t *start_point,
						    const graphene_point_t *end_point,
						    const GskColorStop *stops, gsize n_stops);
/**
 * gtk_snapshot_append_repeating_linear_gradient:
 * @snapshot: a #GtkSnapshot
 * @bounds: the rectangle to render the gradient into
 * @start_point: the point at which the gradient begins
 * @end_point: the point at which the gradient finishes
 * @stops: (array length=n_stops): the color stops
 * @n_stops: number of color stops
 *
 * Appends a repeating linear gradient node to @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_append_repeating_linear_gradient(GtkSnapshot *snapshot,
							      const graphene_rect_t *bounds,
							      const graphene_point_t *start_point,
							      const graphene_point_t *end_point,
							      const GskColorStop *stops,
							      gsize n_stops);
/**
 * gtk_snapshot_append_radial_gradient:
 * @snapshot: a #GtkSnapshot
 * @bounds: the rectangle to render the gradient into
 * @center: the center point for the radial gradient
 * @hradius: the horizontal radius
 * @vradius: the vertical radius
 * @start: the start position on the horizontal axis
 * @end: the end position on the horizontal axis
 * @stops: (array length=n_stops): the color stops
 * @n_stops: number of color stops
 *
 * Appends a radial gradient node to @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_append_radial_gradient(GtkSnapshot *snapshot,
						    const graphene_rect_t *bounds,
						    const graphene_point_t *center,
						    float hradius, float vradius,
						    float start, float end,
						    const GskColorStop *stops, gsize n_stops);
/**
 * gtk_snapshot_append_repeating_radial_gradient:
 * @snapshot: a #GtkSnapshot
 * @bounds: the rectangle to render the gradient into
 * @center: the center point for the radial gradient
 * @hradius: the horizontal radius
 * @vradius: the vertical radius
 * @start: the start position on the horizontal axis
 * @end: the end position on the horizontal axis
 * @stops: (array length=n_stops): the color stops
 * @n_stops: number of color stops
 *
 * Appends a repeating radial gradient node to @snapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_snapshot_append_repeating_radial_gradient(GtkSnapshot *snapshot,
							      const graphene_rect_t *bounds,
							      const graphene_point_t *center,
							      float hradius, float vradius,
							      float start, float end,
							      const GskColorStop *stops,
							      gsize n_stops);
/**
 * gtk_snapshot_append_conic_gradient:
 * @snapshot: a #GtkSnapshot
 * @bounds: the rectangle to render the gradient into
 * @center: the center point of the conic gradient
 * @rotation: clockwise rotation of the starting angle in degrees
 * @stops: (array length=n_stops): the color stops
 * @n_stops: number of color stops
 *
 * Appends a conic gradient node to @snapshot.
 *
 * Since: 4.2
 */
DTK_PUBLIC void gtk_snapshot_append_conic_gradient(GtkSnapshot *snapshot,
						   const graphene_rect_t *bounds,
						   const graphene_point_t *center,
						   float rotation,
						   const GskColorStop *stops, gsize n_stops);
/**
 * gtk_snapshot_append_fill:
 * @snapshot: a #GtkSnapshot
 * @path: the path describing the area to fill
 * @fill_rule: the fill rule to use
 * @color: the color to fill the path with
 *
 * Appends a path filled with @color to @snapshot.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gtk_snapshot_append_fill(GtkSnapshot *snapshot, GskPath *path,
					 GskFillRule fill_rule, const GdkRGBA *color);
/**
 * gtk_snapshot_append_stroke:
 * @snapshot: a #GtkSnapshot
 * @path: the path describing the area to stroke
 * @stroke: the stroke attributes
 * @color: the color to fill the stroke with
 *
 * Appends a stroked path filled with @color to @snapshot.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gtk_snapshot_append_stroke(GtkSnapshot *snapshot, GskPath *path,
					   const GskStroke *stroke, const GdkRGBA *color);

/**
 * dtk_snapshot_append_text:
 * @snapshot: a #GtkSnapshot
 * @text: the text
 * @color: the color
 * @x: the x coordinate
 * @y: the y coordinate
 *
 * Appends a text run to @snapshot.
 *
 * This is a DTK extension used by #GtkLabel and #GtkButton; upstream GTK uses
 * Pango layouts through its layout snapshot API.
 *
 * Since: 4.24
 */
DTK_PUBLIC void dtk_snapshot_append_text(GtkSnapshot *snapshot, const char *text,
					 const GdkRGBA *color, float x, float y);

/**
 * dtk_snapshot_append_text_styled:
 * @snapshot: a #GtkSnapshot
 * @text: the UTF-8 text
 * @color: the color
 * @x: the x coordinate of the first line's top-left
 * @y: the y coordinate of the first line's top-left
 * @font_size: font pixel size (CSS px, <= 0 selects the default 16)
 * @font_weight: CSS numeric font weight (<= 0 selects 400)
 * @font_italic: whether to select an italic face
 * @font_monospace: whether to select the monospace face
 *
 * Appends a styled text run using DTK's embedded font pipeline.
 * Newlines start a new line; tabs expand to four spaces. Missing glyphs use
 * the face fallback chain and finally the .notdef placeholder.
 *
 * Since: 4.24
 */
DTK_PUBLIC void dtk_snapshot_append_text_styled(GtkSnapshot *snapshot,
						const char *text,
						const GdkRGBA *color, float x, float y,
						int font_size, int font_weight,
						gboolean font_italic,
						gboolean font_monospace);

/**
 * dtk_snapshot_append_text_styled_scaled:
 * @snapshot: a #GtkSnapshot
 * @text: the UTF-8 text
 * @color: the color
 * @x: the x coordinate of the first line's top-left
 * @y: the y coordinate of the first line's top-left
 * @font_size: base font pixel size (<= 0 selects the default 16)
 * @font_weight: CSS numeric font weight (<= 0 selects 400)
 * @font_italic: whether to select an italic face
 * @font_monospace: whether to select the monospace face
 * @scale_x: horizontal glyph scale factor (1.0 = unscaled)
 * @scale_y: vertical glyph scale factor (1.0 = unscaled)
 *
 * Appends a styled text run whose glyph bitmaps and advances are resampled
 * by @scale_x and @scale_y from the face selected for @font_size. Used for
 * terminal font zoom/cell scaling without requiring every font size to be
 * embedded. Non-positive scale values are treated as 1.0.
 *
 * Since: 4.24
 */
DTK_PUBLIC void dtk_snapshot_append_text_styled_scaled(GtkSnapshot *snapshot,
							const char *text,
							const GdkRGBA *color,
							float x, float y,
							int font_size,
							int font_weight,
							gboolean font_italic,
							gboolean font_monospace,
							float scale_x,
							float scale_y);

/**
 * dtk_text_measure_styled:
 * @font_size: font pixel size (CSS px, <= 0 selects the default 16)
 * @font_weight: CSS numeric font weight (<= 0 selects 400)
 * @font_italic: whether to select an italic face
 * @font_monospace: whether to select the monospace face
 * @text: (nullable): UTF-8 text
 * @len: byte length of @text, or -1 for NUL-terminated
 * @width: (out) (optional): widest line advance in pixels
 * @height: (out) (optional): total height (line count * line height) in pixels
 *
 * Measures text with DTK's embedded font pipeline. Newlines start a new
 * line, tabs expand to four spaces, invalid UTF-8 bytes count as U+FFFD.
 *
 * Returns: %TRUE if the embedded font face was available, %FALSE if the
 *   legacy bitmap fallback metrics were used.
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean dtk_text_measure_styled(int font_size, int font_weight,
					    gboolean font_italic,
					    gboolean font_monospace,
					    const char *text, gssize len,
					    int *width, int *height);

/**
 * dtk_snapshot_append_text_styled_family:
 * @snapshot: a #GtkSnapshot
 * @text: the UTF-8 text
 * @color: the color
 * @x: the x coordinate of the first line's top-left
 * @y: the y coordinate of the first line's top-left
 * @font_size: font pixel size (CSS px, <= 0 selects the default 16)
 * @font_weight: CSS numeric font weight (<= 0 selects 400)
 * @font_italic: whether to select an italic face
 * @font_monospace: whether to select the monospace face
 * @font_family: (nullable): optional family name resolved through the
 *   optional Fontconfig/FreeType backend, or %NULL/empty for the embedded face
 *
 * Like dtk_snapshot_append_text_styled(), but allows requesting a system font
 * family when DTK was built with Fontconfig/FreeType. Without those optional
 * backends the family request falls back to the embedded Adwaita atlas.
 *
 * Since: 4.24
 */
DTK_PUBLIC void dtk_snapshot_append_text_styled_family(GtkSnapshot *snapshot,
						       const char *text,
						       const GdkRGBA *color,
						       float x, float y,
						       int font_size, int font_weight,
						       gboolean font_italic,
						       gboolean font_monospace,
						       const char *font_family);

/**
 * dtk_snapshot_append_text_styled_family_scaled:
 * @snapshot: a #GtkSnapshot
 * @text: the UTF-8 text
 * @color: the color
 * @x: the x coordinate of the first line's top-left
 * @y: the y coordinate of the first line's top-left
 * @font_size: base font pixel size (<= 0 selects the default 16)
 * @font_weight: CSS numeric font weight (<= 0 selects 400)
 * @font_italic: whether to select an italic face
 * @font_monospace: whether to select the monospace face
 * @font_family: (nullable): optional family name
 * @scale_x: horizontal glyph scale factor (1.0 = unscaled)
 * @scale_y: vertical glyph scale factor (1.0 = unscaled)
 *
 * Scaled variant of dtk_snapshot_append_text_styled_family().
 *
 * Since: 4.24
 */
DTK_PUBLIC void dtk_snapshot_append_text_styled_family_scaled(GtkSnapshot *snapshot,
							      const char *text,
							      const GdkRGBA *color,
							      float x, float y,
							      int font_size,
							      int font_weight,
							      gboolean font_italic,
							      gboolean font_monospace,
							      const char *font_family,
							      float scale_x,
							      float scale_y);

/**
 * dtk_text_measure_styled_family:
 * @font_size: font pixel size (CSS px, <= 0 selects the default 16)
 * @font_weight: CSS numeric font weight (<= 0 selects 400)
 * @font_italic: whether to select an italic face
 * @font_monospace: whether to select the monospace face
 * @font_family: (nullable): optional family name
 * @text: (nullable): UTF-8 text
 * @len: byte length of @text, or -1 for NUL-terminated
 * @width: (out) (optional): widest line advance in pixels
 * @height: (out) (optional): total height in pixels
 *
 * Family-aware variant of dtk_text_measure_styled().
 *
 * Returns: %TRUE if a face was available, %FALSE for legacy fallback metrics.
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean dtk_text_measure_styled_family(int font_size, int font_weight,
						   gboolean font_italic,
						   gboolean font_monospace,
						   const char *font_family,
						   const char *text, gssize len,
						   int *width, int *height);

G_END_DECLS

#endif /* __GTK_SNAPSHOT_H__ */
