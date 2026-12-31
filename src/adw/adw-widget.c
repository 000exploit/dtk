/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared private helpers for the DTK Adwaita widget layer.
 *
 * These helpers keep the individual widget files compact and route styling
 * through the DTK CSS computed-style contract (dtk_widget_get_css_style()).
 */
#include "adw-private.h"

#include <gtk/gtk.h>
#include "gtkcss-private.h"

/* Upstream libadwaita avatar color pairs (top/bottom gradient stops). */
static const guint32 avatar_gradients[][2] = {
	{ 0xff83b6ecu, 0xff337fdcu }, /* blue */
	{ 0xff7ad9f1u, 0xff0f9ac8u }, /* cyan */
	{ 0xff8de6b1u, 0xff29ae74u }, /* green */
	{ 0xffb5e98au, 0xff6ab85bu }, /* lime */
	{ 0xfff8e359u, 0xffd29d09u }, /* yellow */
	{ 0xffffcb62u, 0xffd68400u }, /* gold */
	{ 0xffffa95au, 0xffed5b00u }, /* orange */
	{ 0xfff78773u, 0xffe62d42u }, /* raspberry */
	{ 0xffe973abu, 0xffe33b6au }, /* magenta */
	{ 0xffcb78d4u, 0xff9945b5u }, /* purple */
	{ 0xff9e91e8u, 0xff7a59cau }, /* violet */
	{ 0xffe3cf9cu, 0xffb08952u }, /* beige */
	{ 0xffbe916du, 0xff785336u }, /* brown */
	{ 0xffc0bfbcu, 0xff6e6d71u }, /* gray */
};

int dtk_adw_unit_to_px(AdwLengthUnit unit, double value, GtkWidget *widget)
{
	switch (unit) {
	case ADW_LENGTH_UNIT_PX:
		break;
	case ADW_LENGTH_UNIT_PT:
		value = value * 96.0 / 72.0;
		break;
	case ADW_LENGTH_UNIT_SP: {
		int scale = widget ? gtk_widget_get_scale_factor(widget) : 1;
		if (scale < 1)
			scale = 1;
		value *= scale;
		break;
	}
	default:
		break;
	}
	return (int)llround(value);
}

void dtk_adw_queue_update(GtkWidget *widget)
{
	if (!widget)
		return;
	gtk_widget_queue_resize(widget);
	gtk_widget_queue_draw(widget);
}

GtkWidget *dtk_adw_label_new(const char *text, const char *css_class)
{
	GtkWidget *label = gtk_label_new(text ? text : "");
	if (css_class && *css_class)
		gtk_widget_add_css_class(label, css_class);
	gtk_widget_set_can_target(label, FALSE);
	return label;
}

GtkWidget *dtk_adw_image_new(const char *icon_name, int pixel_size, const char *css_class)
{
	if (!icon_name || !*icon_name)
		return NULL;
	GtkWidget *image = gtk_image_new_from_icon_name(icon_name);
	if (pixel_size > 0)
		gtk_image_set_pixel_size(GTK_IMAGE(image), pixel_size);
	if (css_class && *css_class)
		gtk_widget_add_css_class(image, css_class);
	gtk_widget_set_can_target(image, FALSE);
	return image;
}

char *dtk_adw_strip_markup(const char *markup)
{
	if (!markup)
		return g_strdup("");
	GString *out = g_string_new(NULL);
	gboolean in_tag = FALSE;
	for (const char *p = markup; *p; p++) {
		if (*p == '<') {
			in_tag = TRUE;
			continue;
		}
		if (*p == '>') {
			in_tag = FALSE;
			continue;
		}
		if (!in_tag)
			g_string_append_c(out, *p);
	}
	return g_string_free(out, FALSE);
}

void dtk_adw_set_css_class(GtkWidget *widget, const char *name, gboolean enabled)
{
	if (!widget || !name)
		return;
	if (enabled)
		gtk_widget_add_css_class(widget, name);
	else
		gtk_widget_remove_css_class(widget, name);
}

static guint avatar_color_index(const char *text)
{
	guint hash = text ? g_str_hash(text) : 0;
	return hash % (guint)G_N_ELEMENTS(avatar_gradients);
}

GdkRGBA dtk_adw_avatar_color(const char *text)
{
	guint index = avatar_color_index(text);
	guint32 top = avatar_gradients[index][0];
	guint32 bottom = avatar_gradients[index][1];
	guint32 mid = dtk_argb(0xff,
			       (guint8)(((top >> 16 & 0xff) + (bottom >> 16 & 0xff)) / 2),
			       (guint8)(((top >> 8 & 0xff) + (bottom >> 8 & 0xff)) / 2),
			       (guint8)(((top & 0xff) + (bottom & 0xff)) / 2));
	return dtk_rgba_from_argb(mid);
}

char *dtk_adw_avatar_initials(const char *text)
{
	if (!text)
		return g_strdup("");
	while (*text && g_ascii_isspace(*text))
		text++;
	if (!*text)
		return g_strdup("");
	GString *out = g_string_new(NULL);
	gboolean word_start = TRUE;
	for (const char *p = text; *p && out->len < 8; p++) {
		unsigned char c = (unsigned char)*p;
		if (c >= 0x80) {
			/* Skip UTF-8 continuation/lead bytes as word separators. */
			word_start = TRUE;
			continue;
		}
		if (g_ascii_isalnum(c)) {
			if (word_start) {
				g_string_append_c(out, (char)g_ascii_toupper(c));
				if (out->len >= 4)
					break;
				word_start = FALSE;
			}
		} else {
			word_start = TRUE;
		}
	}
	if (out->len == 0)
		g_string_append_c(out, (char)g_ascii_toupper((unsigned char)text[0]));
	return g_string_free(out, FALSE);
}

void dtk_adw_get_foreground(GtkWidget *widget, GdkRGBA *out)
{
	guint32 argb = 0xffffffffu;
	if (widget && GTK_IS_WIDGET(widget))
		argb = dtk_widget_get_css_style(widget)->color;
	*out = dtk_rgba_from_argb(argb);
}

static void paint_circle(GtkSnapshot *snapshot, float x, float y, float size,
			 const GdkRGBA *color)
{
	if (size <= 0.0f)
		return;
	GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(x, y, size, size);
	float radius = size * 0.5f;
	clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
		(graphene_size_t)GRAPHENE_SIZE_INIT(radius, radius);
	gtk_snapshot_push_rounded_clip(snapshot, &clip);
	gtk_snapshot_append_color(snapshot, color, &GRAPHENE_RECT_INIT(x, y, size, size));
	gtk_snapshot_pop(snapshot);
}

static void paint_avatar_gradient(GtkSnapshot *snapshot, float x, float y, float size,
				  const char *text)
{
	if (size <= 0.0f)
		return;
	guint index = avatar_color_index(text);
	GdkRGBA top = dtk_rgba_from_argb(avatar_gradients[index][0]);
	GdkRGBA bottom = dtk_rgba_from_argb(avatar_gradients[index][1]);
	GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(x, y, size, size);
	float radius = size * 0.5f;
	clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
		(graphene_size_t)GRAPHENE_SIZE_INIT(radius, radius);
	gtk_snapshot_push_rounded_clip(snapshot, &clip);
	int rows = (int)ceilf(size);
	if (rows < 1)
		rows = 1;
	for (int i = 0; i < rows; i++) {
		float t = rows > 1 ? (float)i / (float)(rows - 1) : 0.0f;
		GdkRGBA c = {
			top.red + (bottom.red - top.red) * t,
			top.green + (bottom.green - top.green) * t,
			top.blue + (bottom.blue - top.blue) * t,
			top.alpha + (bottom.alpha - top.alpha) * t,
		};
		float y0 = floorf(y + (float)i);
		float y1 = floorf(y + (float)i + 1.0f);
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT(x, y0, size, y1 - y0));
	}
	gtk_snapshot_pop(snapshot);
}

void dtk_adw_paint_avatar(GtkSnapshot *snapshot, int width, int height, const char *text,
			  gboolean show_initials, GdkPaintable *custom_image,
			  const char *icon_name)
{
	float w = (float)width, h = (float)height;
	float side = w < h ? w : h;
	if (side <= 0.0f)
		return;
	float ox = (w - side) * 0.5f;
	float oy = (h - side) * 0.5f;
	GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(ox, oy, side, side);
	float radius = side * 0.5f;
	clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
		(graphene_size_t)GRAPHENE_SIZE_INIT(radius, radius);

	if (custom_image) {
		gtk_snapshot_push_rounded_clip(snapshot, &clip);
		gdk_paintable_snapshot(custom_image, snapshot, side, side);
		gtk_snapshot_pop(snapshot);
		/* Border ring. */
		return;
	}

	paint_avatar_gradient(snapshot, ox, oy, side, text);
	if (!show_initials) {
		/* Simple person silhouette as the fallback icon placeholder. */
		GdkRGBA fg = { 1.0f, 1.0f, 1.0f, 0.95f };
		float head = side * 0.28f;
		float hx = ox + (side - head) * 0.5f;
		float hy = oy + side * 0.20f;
		paint_circle(snapshot, hx, hy, head, &fg);
		float bw = side * 0.52f;
		float bh = side * 0.30f;
		float bx = ox + (side - bw) * 0.5f;
		float by = oy + side * 0.55f;
		GskRoundedRect body = GSK_ROUNDED_RECT_INIT(bx, by, bw, bh);
		float br = bh * 0.5f;
		body.corner[0] = body.corner[1] = body.corner[2] = body.corner[3] =
			(graphene_size_t)GRAPHENE_SIZE_INIT(br, br);
		gtk_snapshot_push_rounded_clip(snapshot, &body);
		gtk_snapshot_append_color(snapshot, &fg, &GRAPHENE_RECT_INIT(bx, by, bw, bh));
		gtk_snapshot_pop(snapshot);
		(void)icon_name;
		return;
	}

	char *initials = dtk_adw_avatar_initials(text);
	if (initials && *initials) {
		int font_size = 16;
		int tw = 0, th = 0;
		dtk_text_measure_styled(font_size, 700, FALSE, FALSE, initials, -1,
					&tw, &th);
		/* Fit the initials inside the circle by scaling the font down,
		 * matching libadwaita rather than dropping the second glyph. */
		if (tw > 0 && th > 0) {
			float inscribed = side / 1.4142f;
			float padding = side * 0.4f - 5.0f;
			if (padding < 0.0f)
				padding = 0.0f;
			float max_size = inscribed - padding;
			if (max_size < 1.0f)
				max_size = 1.0f;
			float scale_w = max_size / (float)tw;
			float scale_h = max_size / (float)th;
			float scale = scale_w < scale_h ? scale_w : scale_h;
			if (scale < 1.0f) {
				int scaled = (int)floorf((float)font_size * scale);
				font_size = scaled < 1 ? 1 : scaled;
				dtk_text_measure_styled(font_size, 700, FALSE, FALSE,
							initials, -1, &tw, &th);
			}
		}
		GdkRGBA fg = { 1.0f, 1.0f, 1.0f, 1.0f };
		float tx = ox + (side - (float)tw) * 0.5f;
		float ty = oy + (side - (float)th) * 0.5f;
		dtk_snapshot_append_text_styled(snapshot, initials, &fg, tx, ty,
						font_size, 700, FALSE, FALSE);
	}
	g_free(initials);
}

void dtk_adw_weak_ptr(GObject *object, GtkWidget **slot)
{
	if (object && slot)
		g_object_add_weak_pointer(object, (gpointer *)slot);
}

void dtk_adw_clear_weak_ptr(GtkWidget **slot)
{
	if (!slot || !*slot)
		return;
	g_object_remove_weak_pointer(G_OBJECT(*slot), (gpointer *)slot);
	*slot = NULL;
}
