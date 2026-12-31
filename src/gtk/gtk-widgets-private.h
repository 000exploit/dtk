/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK helper shared by the extended widget pack.
 *
 * The helpers route widget painting through the shared computed-style
 * contract (dtk_widget_get_css_style() / dtk_widget_paint_background()) and
 * fall back to the built-in DtkStyle tokens when no CSS box is present.
 */
#ifndef DTK_GTK_WIDGETS_PRIVATE_H
#define DTK_GTK_WIDGETS_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

/* Smooth nested-wheel scrolling helper (internal): scroll @sw by (@dx,@dy)
 * logical pixels, consuming as much as available and returning the leftover
 * delta in @remain_x/@remain_y for ancestor scrolled windows. */
gboolean dtk_scrolled_window_scroll_by(GtkScrolledWindow *sw, double dx, double dy,
				       gboolean smooth, double *remain_x, double *remain_y);
void dtk_scrolled_window_start_kinetic(GtkScrolledWindow *sw, double vx, double vy);
void dtk_scrolled_window_cancel_kinetic(GtkScrolledWindow *sw);

/* Pointer drag distance (in logical pixels) before a titlebar drag starts. */
#define DTK_WIDGET_DRAG_THRESHOLD 8.0

static inline gboolean dtk_wx_has_box(const DtkCssStyle *style)
{
	if (!style)
		return FALSE;
	return style->background != 0 ||
	       (style->border_color != 0 && style->border_width > 0);
}

/* Resolve an opaque background color for @widget by walking up to the first
 * ancestor with an opaque CSS background.  Used to fill cached transition
 * layers so transparent pages cannot bleed into each other while sliding. */
static inline guint32 dtk_wx_effective_background(GtkWidget *widget)
{
	for (GtkWidget *w = widget; w; w = gtk_widget_get_parent(w)) {
		const DtkCssStyle *style = dtk_widget_get_css_style(w);
		if (!style)
			continue;
		if ((style->background >> 24) == 0xff)
			return style->background;
		if (style->bg_image_kind == 3 &&
		    (style->bg_image_start >> 24) == 0xff)
			return style->bg_image_start;
	}
	guint32 fallback = dtk_style_token_color("window_bg_color",
						 dtk_style_get()->window_bg);
	return fallback | 0xff000000u;
}

/* Resolve CSS padding, falling back to per-widget defaults when all four
 * sides are zero. */
static inline void dtk_wx_padding(GtkWidget *widget, int dl, int dr, int dt, int db,
				  int *left, int *right, int *top, int *bottom)
{
	const DtkCssStyle *style = widget ? dtk_widget_get_css_style(widget) : NULL;
	if (style && style->padding_set) {
		if (left)
			*left = style->padding_left;
		if (right)
			*right = style->padding_right;
		if (top)
			*top = style->padding_top;
		if (bottom)
			*bottom = style->padding_bottom;
		return;
	}
	if (left)
		*left = dl;
	if (right)
		*right = dr;
	if (top)
		*top = dt;
	if (bottom)
		*bottom = db;
}

static inline void dtk_wx_min_size(GtkWidget *widget, int def_w, int def_h, int *min_w,
				   int *min_h)
{
	const DtkCssStyle *style = widget ? dtk_widget_get_css_style(widget) : NULL;
	if (min_w)
		*min_w = (style && style->min_width > 0) ? style->min_width : def_w;
	if (min_h)
		*min_h = (style && style->min_height > 0) ? style->min_height : def_h;
}

static inline void dtk_wx_draw_rounded_corners(GtkSnapshot *snapshot, float x, float y,
					       float w, float h, const float radii[4],
					       guint32 argb)
{
	if (!snapshot || !argb || w <= 0.0f || h <= 0.0f)
		return;
	GdkRGBA color = dtk_rgba_from_argb(argb);
	graphene_rect_t rect = GRAPHENE_RECT_INIT(x, y, w, h);
	gboolean any = FALSE;
	for (int i = 0; i < 4; i++)
		if (radii[i] > 0.0f)
			any = TRUE;
	if (any) {
		GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(x, y, w, h);
		for (int i = 0; i < 4; i++) {
			float r = radii[i] > 0.0f ? radii[i] : 0.0f;
			clip.corner[i] = (graphene_size_t)GRAPHENE_SIZE_INIT(r, r);
		}
		gtk_snapshot_push_rounded_clip(snapshot, &clip);
		gtk_snapshot_append_color(snapshot, &color, &rect);
		gtk_snapshot_pop(snapshot);
	} else {
		gtk_snapshot_push_clip(snapshot, &rect);
		gtk_snapshot_append_color(snapshot, &color, &rect);
		gtk_snapshot_pop(snapshot);
	}
}

static inline void dtk_wx_draw_rounded(GtkSnapshot *snapshot, float x, float y, float w,
				       float h, float radius, guint32 argb)
{
	float radii[4] = { radius, radius, radius, radius };
	dtk_wx_draw_rounded_corners(snapshot, x, y, w, h, radii, argb);
}

/* Draw the fallback rounded box using DtkStyle tokens. */
static inline void dtk_wx_paint_fallback(GtkWidget *widget, GtkSnapshot *snapshot,
					 float default_radius, guint32 bg, guint32 border)
{
	if (!widget || !snapshot)
		return;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	if (bg == 0 && border == 0)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	float radii[4];
	dtk_css_style_get_radii(style, default_radius, radii);
	if (border != 0 && bg != 0) {
		dtk_wx_draw_rounded_corners(snapshot, 0.0f, 0.0f, w, h, radii, border);
		float inner[4];
		for (int i = 0; i < 4; i++)
			inner[i] = radii[i] > 1.0f ? radii[i] - 1.0f : 0.0f;
		dtk_wx_draw_rounded_corners(snapshot, 1.0f, 1.0f, w - 2.0f, h - 2.0f,
					    inner, bg);
	} else if (border != 0) {
		dtk_wx_draw_rounded_corners(snapshot, 0.0f, 0.0f, w, h, radii, border);
	} else {
		dtk_wx_draw_rounded_corners(snapshot, 0.0f, 0.0f, w, h, radii, bg);
	}
}

/* Paint a widget box through the CSS contract when it provides a box,
 * otherwise through the legacy theme tokens. */
static inline void dtk_wx_paint_box(GtkWidget *widget, GtkSnapshot *snapshot,
				    float default_radius, guint32 fallback_bg,
				    guint32 fallback_border)
{
	if (!widget || !snapshot)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(style)) {
		dtk_widget_paint_background(widget, snapshot, default_radius);
		return;
	}
	dtk_wx_paint_fallback(widget, snapshot, default_radius, fallback_bg, fallback_border);
}

static inline GdkRGBA dtk_wx_rgba(guint32 argb)
{
	return dtk_rgba_from_argb(argb);
}

G_END_DECLS

#endif /* DTK_GTK_WIDGETS_PRIVATE_H */
