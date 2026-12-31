/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK native SVG subsystem — internal data structures and helpers.
 *
 * SVG parsing, CSS subset, animations and CPU rasterization are implemented
 * from scratch on top of DTK's paint layer, GskPath/GskStroke and GtkSnapshot.
 * No third-party SVG library is used. API/behavior references:
 * https://gitlab.gnome.org/GNOME/gtk/-/tree/main/gtk/svg and
 * https://gitlab.gnome.org/GNOME/gtk/-/tree/main/testsuite/svg (SVG 1.1/2
 * and SVG Animations specs as needed).
 */
#ifndef DTK_SVG_PRIVATE_H
#define DTK_SVG_PRIVATE_H

#include <gtk/gtk.h>
#include "paint-private.h"
#include "gsk-private.h"
#include "gsk-path-private.h"

G_BEGIN_DECLS

/* ------------------------------------------------------------------ */
/* 2D affine matrix: x' = a*x + c*y + e, y' = b*x + d*y + f            */
/* ------------------------------------------------------------------ */

typedef struct {
	double a, b, c, d, e, f;
} DtkSvgMatrix;

/* ------------------------------------------------------------------ */
/* Paint servers and computed style                                    */
/* ------------------------------------------------------------------ */

typedef enum {
	SVG_PAINT_NONE = 0,
	SVG_PAINT_COLOR,
	SVG_PAINT_CURRENT_COLOR,
	SVG_PAINT_SYMBOLIC,
	SVG_PAINT_URL
} SvgPaintKind;

typedef enum {
	SVG_SYMBOLIC_FOREGROUND = 0,
	SVG_SYMBOLIC_ERROR = 1,
	SVG_SYMBOLIC_WARNING = 2,
	SVG_SYMBOLIC_SUCCESS = 3,
	SVG_SYMBOLIC_ACCENT = 4
} SvgSymbolicColor;

typedef struct {
	SvgPaintKind kind;
	GdkRGBA color;
	int symbolic;
	char *url; /* id, without '#' or "url(#...)" wrapper */
	gboolean has_fallback;
	GdkRGBA fallback;
} SvgPaint;

typedef struct {
	SvgPaint fill;
	SvgPaint stroke;
	SvgPaint color; /* currentColor source / CSS color property */
	double fill_opacity;
	double stroke_opacity;
	double opacity;
	double stroke_width;
	double stroke_minwidth;
	double stroke_maxwidth;
	gboolean have_stroke_minmax;
	double miter_limit;
	double *dash;
	guint n_dash;
	double dash_offset;
	int fill_rule; /* GskFillRule */
	int line_cap;  /* GskLineCap */
	int line_join; /* GskLineJoin */
	gboolean display_none;
	int visibility; /* 0 visible, 1 hidden, 2 collapse */
	int font_size;
	int font_weight;
	gboolean font_italic;
	gboolean font_monospace;
	int text_anchor; /* 0 start, 1 middle, 2 end */
	int dominant_baseline; /* 0 auto, 1 middle, 2 central, 3 hanging, 4 text-before-edge */
	char *clip_path;
	char *mask;
	int vector_effect; /* 1 = non-scaling-stroke */
	SvgPaint stop_color;
	double stop_opacity;
} SvgStyle;

/* ------------------------------------------------------------------ */
/* Elements                                                            */
/* ------------------------------------------------------------------ */

typedef enum {
	SVG_EL_ROOT = 0,
	SVG_EL_G,
	SVG_EL_DEFS,
	SVG_EL_SYMBOL,
	SVG_EL_USE,
	SVG_EL_SWITCH,
	SVG_EL_RECT,
	SVG_EL_CIRCLE,
	SVG_EL_ELLIPSE,
	SVG_EL_LINE,
	SVG_EL_POLYLINE,
	SVG_EL_POLYGON,
	SVG_EL_PATH,
	SVG_EL_TEXT,
	SVG_EL_TSPAN,
	SVG_EL_IMAGE,
	SVG_EL_A,
	SVG_EL_LINEAR_GRADIENT,
	SVG_EL_RADIAL_GRADIENT,
	SVG_EL_STOP,
	SVG_EL_PATTERN,
	SVG_EL_CLIP_PATH,
	SVG_EL_MASK,
	SVG_EL_TITLE,
	SVG_EL_DESC,
	SVG_EL_STYLE,
	SVG_EL_METADATA,
	SVG_EL_ANIMATE,
	SVG_EL_ANIMATE_TRANSFORM,
	SVG_EL_ANIMATE_MOTION,
	SVG_EL_ANIMATE_COLOR,
	SVG_EL_SET,
	SVG_EL_UNKNOWN
} SvgElementKind;

typedef struct _SvgDocument SvgDocument;
typedef struct _SvgElement SvgElement;

struct _SvgElement {
	SvgDocument *doc;
	SvgElement *parent;
	SvgElementKind kind;
	char *tag;
	char *id;
	char **classes;
	guint n_classes;
	GHashTable *attrs; /* char* -> char* (all raw attributes) */
	GPtrArray *children; /* SvgElement* owned */
	char *text; /* direct character data (for text/tspan/style/title) */
	char *title; /* nearest child <title> text */
	GskPath *path; /* owned, prebuilt path for basic shapes */
	GHashTable *custom_props; /* char* -> char* CSS custom properties */
	gboolean has_gpa_states;
	guint64 gpa_states;
	gboolean autofocus;
	gboolean tabindex_set;
	int tabindex;
	gboolean focusable;
};

/* ------------------------------------------------------------------ */
/* CSS subset                                                          */
/* ------------------------------------------------------------------ */

typedef struct _SvgRule SvgRule;

typedef struct {
	GPtrArray *rules; /* SvgRule* */
	guint next_order;
} SvgStylesheet;

/* ------------------------------------------------------------------ */
/* Animations                                                          */
/* ------------------------------------------------------------------ */

typedef enum {
	SVG_ANIM_ANIMATE = 0,
	SVG_ANIM_ANIMATE_TRANSFORM,
	SVG_ANIM_ANIMATE_MOTION,
	SVG_ANIM_SET
} SvgAnimKind;

typedef enum {
	SVG_CALC_LINEAR = 0,
	SVG_CALC_DISCRETE,
	SVG_CALC_SPLINE,
	SVG_CALC_PACED
} SvgCalcMode;

typedef struct {
	SvgAnimKind kind;
	SvgElement *target; /* resolved element, or parent fallback */
	char *target_id;
	char *attr_name;
	char *transform_type; /* translate/scale/rotate/skewX/skewY */
	char *from;
	char *to;
	char *by;
	char **values;
	guint n_values;
	double dur_us;
	double repeat_count; /* <0 means indefinite */
	gboolean repeat_indefinite;
	gboolean freeze;
	gboolean additive;
	gboolean accumulate;
	SvgCalcMode calc_mode;
	double *key_times;
	guint n_key_times;
	char *key_splines;
	char *begin;
	char *end;
	char *motion_path_data;
	gboolean motion_rotate_auto;
	gboolean motion_rotate_auto_reverse;
	double begin_offset_us;
	gboolean begin_indefinite;
	gboolean begin_statechange;
	guint64 sc_enter_states;
	guint64 sc_leave_states;
	double sc_offset_us;
	double begin_time_us; /* computed for plain begin at doc load */
} SvgAnimation;

/* ------------------------------------------------------------------ */
/* Document                                                            */
/* ------------------------------------------------------------------ */

struct _SvgDocument {
	GtkSvg *svg; /* owner, borrowed */
	GtkSvgFeatures features;
	guint8 *source; /* owned, NUL-terminated copy */
	gsize source_len;
	SvgElement *root;
	GHashTable *ids; /* id -> SvgElement* borrowed */
	SvgStylesheet *author_css;
	SvgStylesheet *user_css;
	GPtrArray *animations; /* SvgAnimation* owned */
	double width, height; /* intrinsic SVG size */
	double viewbox_x, viewbox_y, viewbox_w, viewbox_h;
	gboolean has_viewbox;
	int preserve_aspect_ratio; /* parsed alignment */ 
	gboolean has_preserve_aspect;
	char **state_names;
	guint n_state_names;
	unsigned int initial_state;
	gboolean has_gpa_version;
	guint gpa_version;
	gboolean symbolic_rendering;
	gboolean has_symbolic_paint;
	gboolean had_error;
	double max_animation_us; /* -1 if indefinite or none */
	gboolean has_animations;
};

/* ------------------------------------------------------------------ */
/* Interaction state for CSS pseudo classes / picking                  */
/* ------------------------------------------------------------------ */

typedef struct {
	SvgElement *hover;
	SvgElement *active;
	SvgElement *focus;
	GHashTable *visited; /* SvgElement* -> GINT_TO_POINTER(1) */
} SvgInteraction;

typedef struct {
	double width;
	double height;
	unsigned int state;
	unsigned int prev_state;
	gint64 time_us;
	gint64 load_time_us;
	gint64 state_change_us;
	gboolean animations;
	gboolean playing;
	gboolean has_clock;
	const GdkRGBA *colors;
	gsize n_colors;
	double weight;
	GtkOverflow overflow;
	const SvgInteraction *interaction;
	guint64 css_revision;
} SvgRenderParams;

/* ------------------------------------------------------------------ */
/* Internal API                                                        */
/* ------------------------------------------------------------------ */

void dtk_svg_record_error_meta(const GError *error, const char *element, const char *attribute,
			       const char *input, const GtkSvgLocation *start, const GtkSvgLocation *end);
GError *dtk_svg_error_new(GtkSvg *svg, GtkSvgError code, const char *element,
			  const char *attribute, const char *input,
			  const GtkSvgLocation *start, const GtkSvgLocation *end,
			  const char *format, ...) G_GNUC_PRINTF(8, 9);

/* Matrix + value helpers (svg-common.c) */
DtkSvgMatrix dtk_svg_matrix_multiply(const DtkSvgMatrix *a, const DtkSvgMatrix *b);
DtkSvgMatrix dtk_svg_matrix_translate(double tx, double ty);
DtkSvgMatrix dtk_svg_matrix_scale(double sx, double sy);
DtkSvgMatrix dtk_svg_matrix_rotate(double degrees);
DtkSvgMatrix dtk_svg_matrix_skew(double ax, double ay);
DtkSvgMatrix dtk_svg_matrix_rotate_around(double degrees, double cx, double cy);
gboolean dtk_svg_matrix_invert(const DtkSvgMatrix *m, DtkSvgMatrix *out);
void dtk_svg_matrix_apply(const DtkSvgMatrix *m, double x, double y, double *ox, double *oy);
void dtk_svg_matrix_bounds(const DtkSvgMatrix *m, double x, double y, double w, double h,
			   double *minx, double *miny, double *maxx, double *maxy);
double dtk_svg_matrix_scale_factor(const DtkSvgMatrix *m);
int dtk_svg_matrix_css_category(const DtkSvgMatrix *m);

gboolean svg_parse_number(const char *s, double *out, const char **end);
gboolean svg_parse_length(const char *s, double reference, double font_size, double *out);
gboolean svg_parse_angle(const char *s, double *degrees);
gboolean svg_parse_transform(const char *s, DtkSvgMatrix *out);
gboolean svg_parse_color(const char *s, GdkRGBA *out, gboolean *is_current,
			 int *symbolic, gboolean *is_none);
gboolean svg_parse_states(const SvgDocument *doc, const char *text, guint64 *states);
gboolean svg_parse_state_names(SvgDocument *doc, const char *text);
int svg_find_state_name(const SvgDocument *doc, const char *name);
gboolean svg_parse_time_us(const char *s, double *out_us, gboolean *indefinite);
gboolean svg_parse_number_list(const char *s, double *out, guint max, guint *n_out);
gboolean svg_parse_preserve_aspect_ratio(const char *s, int *out);
void svg_parse_viewbox(const char *s, double *x, double *y, double *w, double *h);

void svg_paint_init_none(SvgPaint *p);
void svg_paint_clear(SvgPaint *p);
void svg_paint_copy(SvgPaint *dst, const SvgPaint *src);
gboolean svg_paint_parse(SvgPaint *p, const char *value, gboolean gpa_mode);
void svg_style_init_default(SvgStyle *style);
void svg_style_clear(SvgStyle *style);
void svg_style_inherit(SvgStyle *style, const SvgStyle *parent);
gboolean svg_style_apply_property(SvgStyle *style, const char *name, const char *value,
				  SvgDocument *doc, SvgElement *el,
				  gboolean from_gpa);
GdkRGBA svg_resolve_color_paint(const SvgPaint *p, const SvgStyle *style,
				const GdkRGBA *colors, gsize n_colors, gboolean *is_visible);
void svg_default_symbolic_colors(GdkRGBA out[5]);
gboolean svg_paint_is_symbolic(const SvgPaint *p);
double svg_style_effective_stroke_width(const SvgStyle *style, double weight);

/* CSS engine (svg-css.c) */
SvgStylesheet *svg_stylesheet_parse(GtkSvg *svg, const char *data, gsize len,
				    const char *input, gboolean user_sheet);
void svg_stylesheet_free(SvgStylesheet *sheet);
void svg_compute_style(SvgDocument *doc, SvgElement *el, const SvgStyle *parent_style,
		       SvgStyle *out, const SvgInteraction *interaction);
gboolean svg_element_has_class(const SvgElement *el, const char *name);

/* Element helpers (svg-parse.c) */
const char *svg_element_get_attr(const SvgElement *el, const char *name);
gboolean svg_element_has_attr(const SvgElement *el, const char *name);
SvgElement *svg_document_lookup_id(SvgDocument *doc, const char *id);
gboolean svg_element_is_shape(const SvgElement *el);
gboolean svg_element_is_container(const SvgElement *el);
gboolean svg_element_ancestor_of(const SvgElement *ancestor, const SvgElement *el);

SvgDocument *svg_document_parse(GtkSvg *svg, const guint8 *data, gsize len,
				GtkSvgFeatures features, const char *user_css,
				gsize user_css_len);
void svg_document_free(SvgDocument *doc);
void svg_document_get_intrinsic(SvgDocument *doc, double *width, double *height,
				double *aspect_ratio);

/* Rasterizing (svg-raster.c) */
void svg_document_render(SvgDocument *doc, DtkPaintSurface *surface,
			 const SvgRenderParams *params);
gboolean svg_document_has_running_animations(SvgDocument *doc, const SvgRenderParams *params);
SvgElement *svg_document_pick(SvgDocument *doc, double x, double y,
			      const SvgRenderParams *params, double *out_x, double *out_y);
void svg_document_find_links(SvgDocument *doc, GPtrArray *out);

/* GtkSvg internal hooks used by GtkSvgWidget */
void dtk_svg_emit_error_internal(GtkSvg *svg, const GError *error);
GtkSvg *dtk_svg_new_internal(void);
void dtk_svg_set_interaction(GtkSvg *svg, const SvgInteraction *interaction);
void dtk_svg_invalidate_interaction(GtkSvg *svg);
gboolean dtk_svg_is_playing(GtkSvg *svg);
void dtk_svg_advance_to(GtkSvg *svg, gint64 time_us);
gint64 dtk_svg_get_time(GtkSvg *svg);
gint64 dtk_svg_get_load_time(GtkSvg *svg);
GtkSvgFeatures dtk_svg_get_features_internal(GtkSvg *svg);
SvgDocument *dtk_svg_get_document(GtkSvg *svg);
void dtk_svg_mark_visited(GtkSvg *svg, SvgElement *el);
gboolean dtk_svg_get_size(GtkSvg *svg, double *width, double *height);
SvgElement *dtk_svg_pick_element(GtkSvg *svg, double x, double y, double width, double height,
				 double *out_x, double *out_y);

G_END_DECLS

#endif /* DTK_SVG_PRIVATE_H */
