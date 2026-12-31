/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK paint layer — internal CPU rasterizer.
 *
 * This layer knows nothing about windows or GObjects: it operates on
 * premultiplied ARGB8888 surfaces (0xAARRGGBB), integer damage regions,
 * an alpha-blended canvas with a simple clip/translation state stack, the
 * embedded Adwaita Sans/Mono atlas renderer (with a legacy 8x16 Terminus16
 * bitmap fallback) and a zlib-free PNG encoder.
 */
#ifndef DTK_PAINT_PRIVATE_H
#define DTK_PAINT_PRIVATE_H

#include <glib.h>
#include <stdint.h>
#include <stddef.h>
#include "dtk-font.h"

G_BEGIN_DECLS

/* --- styled text ------------------------------------------------------- */
/* Resolved text style used by paint, GSK text nodes and GTK widgets.
 * Defaults match the CSS initial values: 16px regular upright proportional. */
typedef struct _DtkTextStyle {
	int font_size;       /* CSS px */
	int font_weight;     /* CSS numeric weight */
	gboolean font_italic;
	gboolean font_monospace;
	/* Optional font family override (e.g. Pango font attributes or the
	 * terminal's configured font). Empty selects the embedded/role face. */
	char font_family[64];
} DtkTextStyle;

#define DTK_TEXT_STYLE_DEFAULT_INIT { 16, 400, FALSE, FALSE, { 0 } }

/* --- geometry helpers --- */
typedef struct _DtkRect {
	int x;
	int y;
	int width;
	int height;
} DtkRect;

static inline int dtk_min_int(int a, int b)
{
	return a < b ? a : b;
}

static inline int dtk_max_int(int a, int b)
{
	return a > b ? a : b;
}

static inline float dtk_min_f(float a, float b)
{
	return a < b ? a : b;
}

static inline float dtk_max_f(float a, float b)
{
	return a > b ? a : b;
}

static inline float dtk_clamp_f(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static inline gboolean dtk_rect_intersect(const DtkRect *a, const DtkRect *b, DtkRect *out)
{
	int x1 = dtk_max_int(a->x, b->x);
	int y1 = dtk_max_int(a->y, b->y);
	int x2 = dtk_min_int(a->x + a->width, b->x + b->width);
	int y2 = dtk_min_int(a->y + a->height, b->y + b->height);
	if (x2 <= x1 || y2 <= y1)
		return FALSE;
	if (out)
		*out = (DtkRect){ x1, y1, x2 - x1, y2 - y1 };
	return TRUE;
}

static inline gboolean dtk_rect_is_empty(const DtkRect *r)
{
	return !r || r->width <= 0 || r->height <= 0;
}

static inline gboolean dtk_rect_contains(const DtkRect *r, int x, int y)
{
	return r && x >= r->x && y >= r->y && x < r->x + r->width && y < r->y + r->height;
}

/* --- damage region: set of disjoint or overlapping rectangles --- */
typedef struct _DtkRegion {
	DtkRect *rects;
	guint n_rects;
	guint cap;
} DtkRegion;

void dtk_region_init(DtkRegion *region);
void dtk_region_clear(DtkRegion *region);
void dtk_region_free(DtkRegion *region);
void dtk_region_add(DtkRegion *region, const DtkRect *rect);
void dtk_region_add_xywh(DtkRegion *region, int x, int y, int width, int height);
void dtk_region_union(DtkRegion *region, const DtkRegion *other);
gboolean dtk_region_is_empty(const DtkRegion *region);
gboolean dtk_region_get_bounds(const DtkRegion *region, DtkRect *out_bounds);
void dtk_region_translate(DtkRegion *region, int dx, int dy);
void dtk_region_intersect_rect(DtkRegion *region, const DtkRect *rect);
gboolean dtk_region_intersects_rect(const DtkRegion *region, const DtkRect *rect);

/* --- surfaces --- */
typedef enum _DtkPaintFormat {
	DTK_PAINT_ARGB8888 = 0,
	DTK_PAINT_XRGB8888 = 1
} DtkPaintFormat;

typedef struct _DtkPaintSurface {
	int width;
	int height;
	int stride; /* bytes per row, always width * 4 */
	guint8 *pixels;
	DtkPaintFormat format;
} DtkPaintSurface;

DtkPaintSurface *dtk_paint_surface_new(int width, int height, DtkPaintFormat format);
void dtk_paint_surface_free(DtkPaintSurface *surface);
void dtk_paint_surface_clear(DtkPaintSurface *surface, guint32 premultiplied_argb);
void dtk_paint_surface_clear_rect(DtkPaintSurface *surface, const DtkRect *rect,
				  guint32 premultiplied_argb);
void dtk_paint_surface_copy(DtkPaintSurface *dst, const DtkPaintSurface *src,
			    const DtkRect *clip);

/* Runtime scalar switch used by tests and `dtk-perf --scalar` to compare
 * against the NEON/ifunc kernels without recompiling (-DDTK_SCALAR removes
 * the SIMD kernels at compile time as well). */
void dtk_paint_set_scalar_mode(gboolean scalar);
gboolean dtk_paint_get_scalar_mode(void);

/* --- canvas --- */
#define DTK_CANVAS_MAX_DEPTH 96
#define DTK_CANVAS_MAX_ROUNDED_CLIPS 8

typedef struct {
	float x, y, width, height; /* original clip bounds (SDF reference) */
	float radius[4]; /* TL, TR, BR, BL corner radii (CSS order) */
} DtkRoundedClip;

typedef struct _DtkCanvasState {
	DtkRect clip;          /* clip rectangle in surface pixels */
	float opacity;         /* 0..1 */
	int tx;                /* translation in surface pixels */
	int ty;
	guint8 n_rounded;      /* active nested rounded clips (0 = rectangular) */
	DtkRoundedClip rounded[DTK_CANVAS_MAX_ROUNDED_CLIPS];
} DtkCanvasState;

typedef struct _DtkPaintCanvas {
	DtkPaintSurface *surface;
	DtkCanvasState states[DTK_CANVAS_MAX_DEPTH];
	int depth;
} DtkPaintCanvas;

void dtk_canvas_init(DtkPaintCanvas *canvas, DtkPaintSurface *surface);
void dtk_canvas_init_with_clip(DtkPaintCanvas *canvas, DtkPaintSurface *surface,
			       const DtkRect *clip);
gboolean dtk_canvas_save(DtkPaintCanvas *canvas);
void dtk_canvas_restore(DtkPaintCanvas *canvas);
void dtk_canvas_translate(DtkPaintCanvas *canvas, float dx, float dy);
void dtk_canvas_push_clip(DtkPaintCanvas *canvas, float x, float y, float w, float h,
			  float radius);
/* Per-corner rounded clip: radii in CSS order (top-left, top-right,
 * bottom-right, bottom-left). */
void dtk_canvas_push_clip_radii(DtkPaintCanvas *canvas, float x, float y, float w,
				float h, const float radii[4]);
/* Anti-aliased coverage (0..1) of pixel centre (px, py) inside a rounded
 * rectangle with CSS-order corner radii (TL, TR, BR, BL). */
float dtk_rounded_rect_coverage(float px, float py, float x, float y, float w,
				float h, const float radii[4]);
void dtk_canvas_set_opacity(DtkPaintCanvas *canvas, float opacity);
guint32 dtk_canvas_get_opacity(DtkPaintCanvas *canvas);

void dtk_canvas_fill_rect(DtkPaintCanvas *canvas, float x, float y, float w, float h,
			  guint32 argb);
void dtk_canvas_fill_rounded_rect(DtkPaintCanvas *canvas, float x, float y, float w, float h,
				  float radius, guint32 argb);
void dtk_canvas_draw_text(DtkPaintCanvas *canvas, const char *text, float x, float y,
			  guint32 argb);
void dtk_canvas_blit_argb(DtkPaintCanvas *canvas, const guint8 *src, int src_width,
			  int src_height, int src_stride, float dx, float dy, float dw,
			  float dh);
/* Premultiplied surface composite with extra opacity (0..1), optional
 * nearest-neighbour scaling and clip/rounded-clip awareness.  @dx/@dy/@dw/@dh
 * are in canvas-local (pre-translation) coordinates.  Hoists opacity/clip
 * decisions out of the per-pixel loops and uses specialized span kernels. */
void dtk_canvas_draw_surface_scaled(DtkPaintCanvas *canvas, const DtkPaintSurface *src,
				    float dx, float dy, float dw, float dh,
				    float opacity);
/* Affine composite: @dest_x/y/w/h is the destination bounding box in
 * canvas-local coordinates; (xx,yx,xy,yy,dx,dy) maps a canvas-local point to
 * source surface coordinates: sx = xx*x + xy*y + dx, sy = yx*x + yy*y + dy.
 * Nearest-neighbour sampling with premultiplied alpha and extra @opacity. */
void dtk_canvas_draw_surface_affine(DtkPaintCanvas *canvas, const DtkPaintSurface *src,
				    float dest_x, float dest_y, float dest_w, float dest_h,
				    float xx, float yx, float xy, float yy,
				    float dx, float dy, float opacity);
/* Blit a premultiplied ARGB8888 surface (0xAARRGGBB words, same layout as
 * DtkPaintSurface) into @canvas with nearest-neighbour scaling. */
void dtk_canvas_blit_premultiplied(DtkPaintCanvas *canvas, const DtkPaintSurface *src,
				   float dx, float dy, float dw, float dh);
/* Composite a premultiplied RGBA colour (components 0..1) with coverage
 * @cov (0..255) at surface pixel (@px,@py), honouring canvas clip, rounded
 * clip, opacity and translation-independent surface coordinates. */
void dtk_canvas_blend_premul(DtkPaintCanvas *canvas, int px, int py,
			     float r, float g, float b, float a, guint32 cov);

/* --- text / font --- */
#define DTK_FONT_ADVANCE 8
#define DTK_FONT_LINE_HEIGHT 16

typedef struct _DtkGlyph {
	const guint8 *rows; /* 16 rows, MSB = leftmost pixel */
	int width;
	int height;
	int advance;
} DtkGlyph;

gboolean dtk_text_lookup_glyph(gunichar codepoint, DtkGlyph *out_glyph);
void dtk_text_measure(const char *text, int *width, int *height);
int dtk_text_line_count(const char *text);

/* Embedded font pipeline text API. If the font library is unavailable (for
 * example an isolated test link without the GResource), these fall back to
 * the legacy Terminus16 bitmap table. */
void dtk_text_style_init_default(DtkTextStyle *style);
const DtkFontFace *dtk_text_style_resolve_face(const DtkTextStyle *style);
const DtkFontFace *dtk_text_resolve_face(int font_size, int font_weight,
					 gboolean font_italic,
					 gboolean font_monospace);
gboolean dtk_text_measure_style_len(const DtkTextStyle *style, const char *text,
				    gssize len, int *width, int *height,
				    int *line_count);
void dtk_text_measure_style(const DtkTextStyle *style, const char *text,
			    int *width, int *height);
int dtk_text_line_height_style(const DtkTextStyle *style);
void dtk_canvas_draw_text_styled(DtkPaintCanvas *canvas, const char *text, float x,
				 float y, guint32 argb,
				 const DtkTextStyle *style);
/* Draw with an already resolved face (used by GSK text nodes). */
void dtk_canvas_draw_text_face(DtkPaintCanvas *canvas, const char *text, float x,
			       float y, guint32 argb,
			       const DtkTextStyle *style,
			       const DtkFontFace *face);
void dtk_canvas_draw_text_face_scaled(DtkPaintCanvas *canvas, const char *text,
				      float x, float y, guint32 argb,
				      const DtkTextStyle *style,
				      const DtkFontFace *face,
				      float scale_x, float scale_y);

/* Coverage gamma/contrast used for styled glyph blending. gamma = 1.0 is
 * identity (default); <1.0 fattens AA edges, >1.0 thins them. Also read from
 * DTK_TEXT_GAMMA once at first draw unless overridden. Exported from
 * libgtk-4 for DTK desktop text tuning (extension, not upstream GTK API). */
#if defined(__GNUC__)
#define DTK_TEXT_EXPORT __attribute__((visibility("default")))
#else
#define DTK_TEXT_EXPORT
#endif
DTK_TEXT_EXPORT void dtk_text_set_gamma(double gamma);
DTK_TEXT_EXPORT double dtk_text_get_gamma(void);

/* --- encoding / decoding --- */
GBytes *dtk_paint_surface_encode_png(const DtkPaintSurface *surface);
/* Decode a non-interlaced PNG (bit depths 1/2/4/8, color types 0/2/3/4/6,
 * PLTE and tRNS) into a premultiplied ARGB8888 surface. Returns NULL and sets
 * @error on malformed or oversized input. */
DtkPaintSurface *dtk_paint_surface_decode_png(const guint8 *data, gsize len, GError **error);
gboolean dtk_paint_surface_write_png(const DtkPaintSurface *surface, const char *path,
				     GError **error);
gboolean dtk_paint_surface_write_ppm(const DtkPaintSurface *surface, const char *path,
				     GError **error);
guint32 dtk_png_adler32(guint32 adler, const guint8 *data, gsize len);
guint32 dtk_png_crc32(const guint8 *data, gsize len);

/* --- color helpers --- */
static inline guint32 dtk_argb(guint8 a, guint8 r, guint8 g, guint8 b)
{
	return ((guint32)a << 24) | ((guint32)r << 16) | ((guint32)g << 8) | (guint32)b;
}

static inline guint8 dtk_argb_a(guint32 c)
{
	return (guint8)(c >> 24);
}

static inline guint8 dtk_argb_r(guint32 c)
{
	return (guint8)(c >> 16);
}

static inline guint8 dtk_argb_g(guint32 c)
{
	return (guint8)(c >> 8);
}

static inline guint8 dtk_argb_b(guint32 c)
{
	return (guint8)c;
}

G_END_DECLS

#endif /* DTK_PAINT_PRIVATE_H */
