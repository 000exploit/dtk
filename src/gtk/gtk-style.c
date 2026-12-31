/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK style tokens and the shared computed-style widget contract.
 *
 * DtkStyle remains as a small fallback token table for widgets that still
 * consult dtk_style_get(); real computed styles come from the CSS cascade
 * (gtkcss.c) through dtk_widget_get_css_style(). dtk_widget_paint_background
 * paints the computed background and border with rounded corners using
 * GtkSnapshot primitives.
 */
#include "gtkcss-private.h"
#include <math.h>

static const DtkStyle default_style = {
	.window_bg = 0xff353535u,
	.fg = 0xffeeeeecu,
	.fg_disabled = 0xff919190u,
	.window_border = 0xff1b1b1bu,
	.button_bg = 0xff393939u,
	.button_border = 0xff1b1b1bu,
	.button_hover_bg = 0xff313131u,
	.button_hover_border = 0xff1b1b1bu,
	.button_active_bg = 0xff232323u,
	.button_active_border = 0xff1b1b1bu,
	.button_disabled_bg = 0xff323232u,
	.button_disabled_border = 0xff202020u,
	.accent = 0xff15539eu,
	.radius = 5,
	.button_pad_x = 17,
	.button_pad_y = 4,
	.button_min_width = 16,
	.button_min_height = 34,
};

const DtkStyle *dtk_style_get(void)
{
	return &default_style;
}

guint32 dtk_style_token_color(const char *name, guint32 fallback)
{
	guint32 argb = 0;
	if (name && dtk_css_lookup_named_color(name, &argb))
		return argb;
	return fallback;
}

void dtk_style_button_colors(GtkWidget *button, gboolean has_frame, guint32 *out_bg,
			     guint32 *out_border, guint32 *out_fg)
{
	guint32 bg = 0, border = 0, fg = default_style.fg;
	if (button && GTK_IS_WIDGET(button)) {
		const DtkCssStyle *style = dtk_widget_get_css_style(button);
		bg = style->background;
		border = style->border_width > 0 ? style->border_color : 0;
		fg = style->color;
		if (!has_frame) {
			GtkStateFlags state = gtk_widget_get_state_flags(button);
			gboolean insensitive = !gtk_widget_is_sensitive(button) ||
					       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
			if (insensitive ||
			    (state & (GTK_STATE_FLAG_ACTIVE | GTK_STATE_FLAG_PRELIGHT)) == 0)
				bg = 0;
			border = 0;
		}
	} else {
		const DtkStyle *style = &default_style;
		gboolean suggested = FALSE;
		(void)suggested;
		bg = style->button_bg;
		border = style->button_border;
	}
	if (out_bg)
		*out_bg = bg;
	if (out_border)
		*out_border = border;
	if (out_fg)
		*out_fg = fg;
}

/* ---- shared computed-style contract ----------------------------- */

static const DtkCssStyle fallback_css_style = {
	.color = 0xffffffffu,
	.background = 0,
	.border_color = 0,
	.border_width = 0,
	.radius = 0.0f,
	.radius_set = FALSE,
	.opacity = 1.0f,
	.transform_scale_x = 1.0f,
	.transform_scale_y = 1.0f,
	.font_size = 15,
	.root_font_size = 15,
	.icon_size = 16,
	.font_weight = 400,
	.font_italic = FALSE,
	.font_monospace = FALSE,
};

static GskRoundedRect rounded_rect_corners(float x, float y, float w, float h,
					   const float radii[4])
{
	GskRoundedRect rr = GSK_ROUNDED_RECT_INIT(x, y, w, h);
	for (int i = 0; i < 4; i++) {
		float r = radii[i] > 0.0f ? radii[i] : 0.0f;
		rr.corner[i] = (graphene_size_t)GRAPHENE_SIZE_INIT(r, r);
	}
	return rr;
}


const DtkCssStyle *dtk_widget_get_css_style(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return &fallback_css_style;
	return dtk_css_get_widget_style(widget);
}

const DtkFontFace *dtk_widget_resolve_face(GtkWidget *widget)
{
	DtkTextStyle st;
	dtk_widget_text_style(widget, &st);
	return dtk_text_style_resolve_face(&st);
}

static guint32 mix_argb(guint32 a, guint32 b, float t)
{
	if (t <= 0.0f)
		return a;
	if (t >= 1.0f)
		return b;
	guint32 out = 0;
	for (int shift = 0; shift < 32; shift += 8) {
		int ca = (int)((a >> shift) & 0xff);
		int cb = (int)((b >> shift) & 0xff);
		int c = (int)(ca + (cb - ca) * t + 0.5f);
		if (c < 0)
			c = 0;
		if (c > 255)
			c = 255;
		out |= ((guint32)c) << shift;
	}
	return out;
}

static void paint_outline_ring(GtkSnapshot *snapshot, float x, float y, float w, float h,
			       const float radii[4], float thickness, guint32 color)
{
	if (thickness <= 0.0f || color == 0 || w <= 0.0f || h <= 0.0f)
		return;
	float t = thickness;
	if (t > w * 0.5f)
		t = w * 0.5f;
	if (t > h * 0.5f)
		t = h * 0.5f;
	GdkRGBA c = dtk_rgba_from_argb(color);
	GskRoundedRect outer = rounded_rect_corners(x, y, w, h, radii);
	gtk_snapshot_push_rounded_clip(snapshot, &outer);
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x, y, w, t));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x, y + h - t, w, t));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x, y, t, h));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + w - t, y, t, h));
	gtk_snapshot_pop(snapshot);
}

static void paint_bg_image(GtkSnapshot *snapshot, const DtkCssStyle *style,
			   float x, float y, float w, float h,
			   float total_h, float y_offset)
{
	if (style->bg_image_kind == 0 || w <= 0.0f || h <= 0.0f)
		return;
	if (style->bg_image_kind == 3) {
		GdkRGBA c = dtk_rgba_from_argb(style->bg_image_start);
		gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x, y, w, h));
		return;
	}
	float p0 = style->bg_image_start_pos;
	float p1 = style->bg_image_end_pos;
	if (style->bg_image_start_abs && total_h > 0.0f)
		p0 = p0 / total_h;
	if (style->bg_image_end_abs && total_h > 0.0f)
		p1 = p1 / total_h;
	gboolean to_top = style->bg_image_kind == 1;
	int rows = (int)lrintf(h);
	if (rows <= 0)
		return;
	for (int ry = 0; ry < rows; ry++) {
		float outer_y = y_offset + (float)ry + 0.5f;
		float s = total_h > 0.0f ?
			(to_top ? (total_h - outer_y) / total_h : outer_y / total_h) : 0.0f;
		float t = 0.0f;
		if (p1 <= p0) {
			t = s >= p1 ? 1.0f : 0.0f;
		} else if (s <= p0) {
			t = 0.0f;
		} else if (s >= p1) {
			t = 1.0f;
		} else {
			t = (s - p0) / (p1 - p0);
		}
		guint32 argb = mix_argb(style->bg_image_start, style->bg_image_end, t);
		GdkRGBA c = dtk_rgba_from_argb(argb);
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT(x, y + (float)ry, w, 1.0f));
	}
}

void dtk_widget_paint_outline(GtkWidget *widget, GtkSnapshot *snapshot,
			      float default_radius)
{
	if (!widget || !snapshot)
		return;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	if (style->outline_width <= 0 || style->outline_color == 0)
		return;
	float radii[4];
	dtk_css_style_get_radii(style, default_radius, radii);
	float off = (float)style->outline_offset;
	if (off > 0.0f) {
		for (int i = 0; i < 4; i++)
			radii[i] += off;
	}
	paint_outline_ring(snapshot, -off, -off, w + 2.0f * off, h + 2.0f * off,
			   radii, (float)style->outline_width, style->outline_color);
}

void dtk_widget_paint_background_ex(GtkWidget *widget, GtkSnapshot *snapshot,
				    float default_radius, gboolean paint_outline)
{
	if (!widget || !snapshot)
		return;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	float radii[4];
	dtk_css_style_get_radii(style, default_radius, radii);
	dtk_widget_paint_box_shadow_corners(widget, snapshot, 0.0f, 0.0f, w, h, radii);
	guint32 bg = style->background;
	int bt = dtk_css_border_top(style);
	int br = dtk_css_border_right(style);
	int bb = dtk_css_border_bottom(style);
	int bl = dtk_css_border_left(style);
	guint32 ct = dtk_css_border_top_color(style);
	guint32 cr = dtk_css_border_right_color(style);
	guint32 cb = dtk_css_border_bottom_color(style);
	guint32 cl = dtk_css_border_left_color(style);
	if (bt <= 0 || ct == 0) { bt = 0; ct = 0; }
	if (br <= 0 || cr == 0) { br = 0; cr = 0; }
	if (bb <= 0 || cb == 0) { bb = 0; cb = 0; }
	if (bl <= 0 || cl == 0) { bl = 0; cl = 0; }
	gboolean any_border = bt || br || bb || bl;
	gboolean has_image = style->bg_image_kind != 0;
	if (bg == 0 && !any_border && !has_image) {
		dtk_widget_paint_box_shadow_inset_corners(widget, snapshot, 0.0f, 0.0f,
							  w, h, radii);
		if (paint_outline)
			dtk_widget_paint_outline(widget, snapshot, default_radius);
		return;
	}
	/* CSS background paints in the border box under the border; the border
	 * itself is only an edge ring. Painting the border colour as a full
	 * rectangle below a translucent background would double-composite it. */
	if (bg != 0 || has_image) {
		GskRoundedRect outer = rounded_rect_corners(0, 0, w, h, radii);
		gtk_snapshot_push_rounded_clip(snapshot, &outer);
		if (bg != 0) {
			GdkRGBA c = dtk_rgba_from_argb(bg);
			gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(0, 0, w, h));
		}
		if (has_image)
			paint_bg_image(snapshot, style, 0.0f, 0.0f, w, h, h, 0.0f);
		gtk_snapshot_pop(snapshot);
	}
	if (any_border) {
		GskRoundedRect outer = rounded_rect_corners(0, 0, w, h, radii);
		gtk_snapshot_push_rounded_clip(snapshot, &outer);
		if (bt > 0) {
			GdkRGBA bc = dtk_rgba_from_argb(ct);
			float t = (float)bt;
			if (t > h * 0.5f)
				t = h * 0.5f;
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0, 0, w, t));
			gtk_snapshot_append_color(snapshot, &bc,
						  &GRAPHENE_RECT_INIT(0, 0, w, t));
			gtk_snapshot_pop(snapshot);
		}
		if (bb > 0) {
			GdkRGBA bc = dtk_rgba_from_argb(cb);
			float t = (float)bb;
			if (t > h * 0.5f)
				t = h * 0.5f;
			gtk_snapshot_push_clip(snapshot,
					       &GRAPHENE_RECT_INIT(0, h - t, w, t));
			gtk_snapshot_append_color(snapshot, &bc,
						  &GRAPHENE_RECT_INIT(0, h - t, w, t));
			gtk_snapshot_pop(snapshot);
		}
		if (bl > 0) {
			GdkRGBA bc = dtk_rgba_from_argb(cl);
			float t = (float)bl;
			if (t > w * 0.5f)
				t = w * 0.5f;
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0, 0, t, h));
			gtk_snapshot_append_color(snapshot, &bc,
						  &GRAPHENE_RECT_INIT(0, 0, t, h));
			gtk_snapshot_pop(snapshot);
		}
		if (br > 0) {
			GdkRGBA bc = dtk_rgba_from_argb(cr);
			float t = (float)br;
			if (t > w * 0.5f)
				t = w * 0.5f;
			gtk_snapshot_push_clip(snapshot,
					       &GRAPHENE_RECT_INIT(w - t, 0, t, h));
			gtk_snapshot_append_color(snapshot, &bc,
						  &GRAPHENE_RECT_INIT(w - t, 0, t, h));
			gtk_snapshot_pop(snapshot);
		}
		gtk_snapshot_pop(snapshot);
	}
	dtk_widget_paint_box_shadow_inset_corners(widget, snapshot, 0.0f, 0.0f, w, h,
						  radii);
	if (paint_outline)
		dtk_widget_paint_outline(widget, snapshot, default_radius);
}

void dtk_widget_paint_background(GtkWidget *widget, GtkSnapshot *snapshot, float default_radius)
{
	dtk_widget_paint_background_ex(widget, snapshot, default_radius, TRUE);
}
