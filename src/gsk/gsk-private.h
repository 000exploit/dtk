/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK internal node/renderer interfaces shared with GDK and GTK. */
#ifndef DTK_GSK_PRIVATE_H
#define DTK_GSK_PRIVATE_H

#include <gsk/gsk.h>
#include <gdk/gdk.h>
#include "paint-private.h"
#include "gsk-path-private.h"

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

typedef struct _DtkLayer DtkLayer;

/* Concrete node payloads. All nodes are immutable after construction. */
struct _GskRenderNode {
	gint ref_count;
	GskRenderNodeType type;
	graphene_rect_t bounds;
	union {
		struct {
			GdkRGBA color;
		} color;
		struct {
			GskRenderNode **children;
			guint n_children;
		} container;
		struct {
			GskRenderNode *child;
			graphene_rect_t clip;
		} clip;
		struct {
			GskRenderNode *child;
			GskRoundedRect clip;
		} rounded_clip;
		struct {
			GskRenderNode *child;
			GskTransform *transform;
		} transform;
		struct {
			GskRenderNode *child;
			float opacity;
		} opacity;
		struct {
			char *text;
			GdkRGBA color;
			DtkTextStyle style;
			const DtkFontFace *face; /* resolved, owned by font library */
			float scale_x;
			float scale_y;
		} text;
		struct {
			GdkTexture *texture;
		} texture;
		struct {
			GskRenderNode *child;
			GskPath *path;
			GskFillRule fill_rule;
		} fill;
		struct {
			GskRenderNode *child;
			GskPath *path;
			GskStroke *stroke;
		} stroke;
		struct {
			graphene_point_t start;
			graphene_point_t end;
			GskColorStop *stops;
			gsize n_stops;
			GskRectSnap snap;
			gboolean repeating;
		} linear;
		struct {
			graphene_point_t center;
			float hradius;
			float vradius;
			float start;
			float end;
			GskColorStop *stops;
			gsize n_stops;
			GskRectSnap snap;
			gboolean repeating;
		} radial;
		struct {
			graphene_point_t center;
			float rotation;
			float angle;
			GskColorStop *stops;
			gsize n_stops;
			GskRectSnap snap;
		} conic;
		struct {
			DtkLayer *layer;
			float x;
			float y;
			float sx;
			float sy;
			float opacity;
		} layer;
		struct {
			DtkLayer *layer;
			int src_x;
			int src_y;
			int src_w;
			int src_h;
			float x;
			float y;
			float w;
			float h;
		} layer_slice;
	} u;
};

/* Internal cached offscreen layer node types (never exposed publicly). */
#define DTK_GSK_LAYER_NODE ((GskRenderNodeType)0x4000)
#define DTK_GSK_LAYER_SLICE_NODE ((GskRenderNodeType)0x4001)

/* Reusable offscreen surface for animated subtree compositing. */
struct _DtkLayer {
	gint ref_count;
	DtkPaintSurface *surface;
	int width;
	int height;
};

DTK_PUBLIC DtkLayer *dtk_layer_new(void);
DTK_PUBLIC DtkLayer *dtk_layer_ref(DtkLayer *layer);
DTK_PUBLIC void dtk_layer_unref(DtkLayer *layer);
DTK_PUBLIC DtkPaintSurface *dtk_layer_begin_write(DtkLayer *layer, int width,
						       int height);
DTK_PUBLIC DtkPaintSurface *dtk_layer_get_surface(DtkLayer *layer);
DTK_PUBLIC void dtk_layer_drop_surface(DtkLayer *layer);
DTK_PUBLIC GskRenderNode *dtk_gsk_layer_node_new(DtkLayer *layer, float x, float y,
						      float sx, float sy, float opacity);
/* Slice of a cached layer surface stretched into a destination rectangle
 * (used by the tiled box-shadow cache). */
DTK_PUBLIC GskRenderNode *dtk_gsk_layer_slice_node_new(DtkLayer *layer, int src_x,
						       int src_y, int src_w, int src_h,
						       float x, float y, float w, float h);

/* Full 2D affine transform matrix:
 *   | xx xy dx |
 *   | yx yy dy |
 *   |  0  0  1 |
 * Applied to column vectors: x' = xx*x + xy*y + dx, y' = yx*x + yy*y + dy. */
struct _GskTransform {
	gint ref_count;
	float xx, yx, xy, yy, dx, dy;
};

/* Internal text node constructors (no Pango dependency). The styled variant
 * resolves the embedded font face once at node creation. */
GskRenderNode *dtk_gsk_text_node_new(const char *text, const GdkRGBA *color, float x, float y);
GskRenderNode *dtk_gsk_text_node_new_styled(const char *text, const GdkRGBA *color,
					    float x, float y,
					    const DtkTextStyle *style);
GskRenderNode *dtk_gsk_text_node_new_styled_scaled(const char *text, const GdkRGBA *color,
						   float x, float y,
						   const DtkTextStyle *style,
						   float scale_x, float scale_y);

/* Allocate a render node with given type and bounds (gskrendernode.c). */
G_GNUC_INTERNAL GskRenderNode *dtk_gsk_node_alloc(GskRenderNodeType type,
						   const graphene_rect_t *bounds);
/* Node draw helpers (gskfillstroke.c / gskgradient.c). */
G_GNUC_INTERNAL void dtk_gsk_draw_fill_node(GskRenderNode *node, DtkPaintCanvas *canvas);
G_GNUC_INTERNAL void dtk_gsk_draw_stroke_node(GskRenderNode *node, DtkPaintCanvas *canvas);
G_GNUC_INTERNAL void dtk_gsk_draw_gradient_node(GskRenderNode *node, DtkPaintCanvas *canvas);
G_GNUC_INTERNAL void dtk_gsk_draw_linear_gradient(GskRenderNode *node, double x, double y,
						   float *r, float *g, float *b, float *a);
G_GNUC_INTERNAL void dtk_gsk_draw_radial_gradient(GskRenderNode *node, double x, double y,
						   float *r, float *g, float *b, float *a);
G_GNUC_INTERNAL void dtk_gsk_draw_conic_gradient(GskRenderNode *node, double x, double y,
						  float *r, float *g, float *b, float *a);
/* Sample a color or gradient child node at local coordinates. Returns FALSE if
 * @node is not a directly sampleable paint node. */
G_GNUC_INTERNAL gboolean dtk_gsk_sample_paint_node(GskRenderNode *node, double x, double y,
						    float *r, float *g, float *b, float *a);
/* Rasterizer helpers (gskraster.c). */
G_GNUC_INTERNAL void dtk_gsk_rasterize_fill(GskPath *path, GskFillRule fill_rule,
					     GskRenderNode *paint, DtkPaintCanvas *canvas,
					     const graphene_rect_t *clip_bounds);
G_GNUC_INTERNAL void dtk_gsk_rasterize_stroke(GskPath *path, const GskStroke *stroke,
					       GskRenderNode *paint, DtkPaintCanvas *canvas,
					       const graphene_rect_t *clip_bounds);

/* CPU node traversal into a paint canvas. */
G_GNUC_INTERNAL void dtk_gsk_render_node_draw(GskRenderNode *node, DtkPaintCanvas *canvas);

/* GdkTexture internal surface accessor (gdktexture.c). */
DtkPaintSurface *dtk_texture_get_surface(GdkTexture *self);

/* Color conversion helpers. */
guint32 dtk_rgba_to_argb(const GdkRGBA *rgba);
guint32 dtk_rgba_to_argb_with_alpha(const GdkRGBA *rgba, float alpha);
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
DTK_PUBLIC GdkRGBA dtk_rgba_from_argb(guint32 argb);

/* Renderer private state (GskRenderer uses G_DEFINE_TYPE_WITH_PRIVATE). */
typedef struct {
	GdkSurface *surface; /* borrowed */
	gboolean realized;
	/* FALSE for non-CPU renderer subclasses (the Vulkan stub today).
	 * TODO: Vulkan - replace this flag with a full backend vtable /
	 * render-target abstraction instead of CPU-specific target fields. */
	gboolean backend_is_cpu;
	/* Backend can provide a direct render target per frame (Wayland wl_shm,
	 * headless front buffer); skip allocating an owned target up front. */
	gboolean direct_capable;
	/* Transient damage passed to the class render vfunc by
	 * dtk_gsk_renderer_render(); the public GskRendererClass::render
	 * signature uses the upstream cairo_region_t type. */
	const DtkRegion *pending_damage;
	int width;
	int height;
	int scale;
	DtkPaintSurface *target; /* current render target (owned or external) */
	DtkPaintSurface *external_target; /* borrowed direct-present target */
	gboolean target_owned;
	gboolean has_content;
	DtkRegion last_damage; /* effective region rendered by the last frame */
} DtkGskRendererPrivate;

DtkGskRendererPrivate *dtk_gsk_renderer_get_priv(GskRenderer *renderer);
G_GNUC_INTERNAL void dtk_gsk_renderer_set_viewport(GskRenderer *renderer, int width, int height,
						   int scale);
/* Mark the renderer as backed by a direct-present backend so viewport changes
 * do not eagerly allocate an owned target; one is created only if a frame
 * falls back to normal rendering. */
G_GNUC_INTERNAL void dtk_gsk_renderer_set_direct_capable(GskRenderer *renderer,
							 gboolean capable);
G_GNUC_INTERNAL DtkPaintSurface *dtk_gsk_renderer_get_target(GskRenderer *renderer);
/* Damage-aware render: clears and redraws only @damage rects (clipped),
 * preserving target pixels outside the region.  @damage == NULL forces a
 * full redraw; an empty region is a no-op once the target has content. */
G_GNUC_INTERNAL void dtk_gsk_renderer_render(GskRenderer *renderer, GskRenderNode *root,
					     const DtkRegion *damage);
/* Direct-present hook: attach a backend-owned surface as render target
 * (e.g. a wl_shm/DRM buffer) instead of the renderer-owned copy target.
 * Pass NULL to detach and return to the owned target.  The surface is
 * borrowed and must stay alive until detached/unrealized. */
G_GNUC_INTERNAL void dtk_gsk_renderer_set_external_target(GskRenderer *renderer,
							  DtkPaintSurface *target);
/* Validated direct-frame attachment used by GDK backends.  Unlike
 * set_external_target(), the caller explicitly states whether the target
 * already holds the last complete frame (@has_content == TRUE, allowing
 * partial damage rendering that preserves pixels outside the damage), or
 * must be fully repainted (@has_content == FALSE).  Target dimensions must
 * match width*scale x height*scale; returns FALSE without changing state on
 * mismatch.  The target remains borrowed (never freed by the renderer). */
G_GNUC_INTERNAL gboolean dtk_gsk_renderer_set_direct_target(GskRenderer *renderer,
							    DtkPaintSurface *target,
							    int width, int height,
							    int scale,
							    gboolean has_content);
/* Detach a direct/external target without allocating an owned replacement
 * and without clearing last_damage.  Safe to call when no external target
 * is attached; the next render lazily allocates the owned target. */
G_GNUC_INTERNAL void dtk_gsk_renderer_detach_external_target(GskRenderer *renderer);
/* TRUE when the current target can be rendered incrementally (has content
 * from an earlier frame and pixels outside the next damage may be kept). */
G_GNUC_INTERNAL gboolean dtk_gsk_renderer_has_content(GskRenderer *renderer);
/* Effective damage (in target pixels) rendered by the last frame; valid
 * until the next render/unrealize. */
G_GNUC_INTERNAL const DtkRegion *dtk_gsk_renderer_get_damage(GskRenderer *renderer);

G_END_DECLS

#endif /* DTK_GSK_PRIVATE_H */
