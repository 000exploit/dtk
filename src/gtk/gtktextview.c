/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkTextView — multiline plain-text view over GtkTextBuffer.
 *
 * Renders lines with the built-in bitmap font, supports editable keyboard
 * input, cursor/selection navigation, clipping, simple scrolling offsets and
 * basic hit testing/cursor placement.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtktextview.h>
#include <gtk/gtkscrollable.h>

#include <math.h>
#include <string.h>

typedef struct {
	GtkTextBuffer *buffer; /* owned */
	gulong changed_handler;
	gulong mark_set_handler;
	gulong mark_deleted_handler;
	gboolean editable;
	gboolean cursor_visible;
	gboolean accepts_tab;
	gboolean overwrite;
	gboolean monospace;
	GtkWrapMode wrap_mode;
	GtkJustification justification;
	int left_margin;
	int right_margin;
	int top_margin;
	int bottom_margin;
	int pixels_above_lines;
	int pixels_below_lines;
	int pixels_inside_wrap;
	GtkInputPurpose input_purpose;
	GtkInputHints input_hints;
	double xoffset;
	double yoffset;
	gboolean selecting;
	int select_anchor;
	GtkAdjustment *hadjustment;
	GtkAdjustment *vadjustment;
	GtkScrollablePolicy hscroll_policy;
	GtkScrollablePolicy vscroll_policy;
	void *extra_menu;
} GtkTextViewPrivate;

G_DEFINE_TYPE_WITH_CODE(GtkTextView, gtk_text_view, GTK_TYPE_WIDGET,
	G_ADD_PRIVATE(GtkTextView)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_SCROLLABLE, NULL))

typedef enum {
	PROP_TV_0 = 2700,
	PROP_TV_BUFFER,
	PROP_TV_EDITABLE,
	PROP_TV_CURSOR_VISIBLE,
	PROP_TV_WRAP_MODE,
	PROP_TV_ACCEPTS_TAB,
	PROP_TV_OVERWRITE,
	PROP_TV_JUSTIFICATION,
	PROP_TV_LEFT_MARGIN,
	PROP_TV_RIGHT_MARGIN,
	PROP_TV_TOP_MARGIN,
	PROP_TV_BOTTOM_MARGIN,
	PROP_TV_PIXELS_ABOVE,
	PROP_TV_PIXELS_BELOW,
	PROP_TV_PIXELS_INSIDE_WRAP,
	PROP_TV_MONOSPACE,
	PROP_TV_INPUT_PURPOSE,
	PROP_TV_INPUT_HINTS,
	PROP_TV_HADJUSTMENT,
	PROP_TV_VADJUSTMENT,
	PROP_TV_HSCROLL_POLICY,
	PROP_TV_VSCROLL_POLICY,
	N_TV_PROPS
} TextViewProp;

static GParamSpec *tv_props[N_TV_PROPS];

static GtkTextViewPrivate *tv_priv(GtkTextView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_TEXT_VIEW);
}

/* ------------------------------------------------------------------ */
/* Display-line layout                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	char *text;
	int start_char;
	int n_chars;
	int width;
} DtkDisplayLine;

static void display_line_free(gpointer data)
{
	DtkDisplayLine *line = data;
	if (!line)
		return;
	g_free(line->text);
	g_free(line);
}

static void display_line_add(GtkWidget *widget, GPtrArray *lines, const char *text,
			     int start_char, int n_chars)
{
	DtkDisplayLine *line = g_new0(DtkDisplayLine, 1);
	line->text = g_strdup(text ? text : "");
	line->start_char = start_char;
	line->n_chars = n_chars;
	int w = 0, h = 0;
	if (*line->text)
		dtk_widget_measure_text(widget, line->text, &w, &h);
	line->width = w;
	g_ptr_array_add(lines, line);
}

static void add_wrapped_chunk(GtkWidget *widget, GPtrArray *lines, const char *text,
			      int start_char, int content_width,
			      GtkWrapMode wrap_mode)
{
	if (!text || !*text) {
		display_line_add(widget, lines, "", start_char, 0);
		return;
	}
	if (wrap_mode == GTK_WRAP_NONE || content_width <= 0) {
		display_line_add(widget, lines, text, start_char,
				 (int)g_utf8_strlen(text, -1));
		return;
	}
	const char *p = text;
	int char_base = start_char;
	char *chunk = g_strdup("");
	while (*p) {
		const char *next = p + 1;
		while (*next && ((unsigned char)*next & 0xc0) == 0x80)
			next++;
		int chunk_len = (int)strlen(chunk);
		char *candidate = g_malloc((gsize)chunk_len + (gsize)(next - p) + 1);
		memcpy(candidate, chunk, (gsize)chunk_len);
		memcpy(candidate + chunk_len, p, (gsize)(next - p));
		candidate[chunk_len + (next - p)] = '\0';
		int w = 0, h = 0;
		dtk_widget_measure_text(widget, candidate, &w, &h);
		if (w > content_width && chunk_len > 0 && !(wrap_mode == GTK_WRAP_NONE)) {
			gchar *space = NULL;
			if (wrap_mode == GTK_WRAP_WORD || wrap_mode == GTK_WRAP_WORD_CHAR)
				space = g_strrstr(chunk, " ");
			if (space && space > chunk && (wrap_mode == GTK_WRAP_WORD ||
						       wrap_mode == GTK_WRAP_WORD_CHAR)) {
				gchar *prefix = g_strndup(chunk, (gsize)(space - chunk));
				int prefix_off = (int)g_utf8_strlen(prefix, -1);
				display_line_add(widget, lines, prefix, char_base, prefix_off);
				g_free(prefix);
				/* Remaining chunk starting at space goes to next line. */
				char_base += prefix_off;
				g_free(chunk);
				chunk = g_strdup(space);
				g_free(candidate);
				if (wrap_mode == GTK_WRAP_WORD) {
					/* still consume current char later; fallthrough
					 * to loop with same p */
				}
				/* Re-evaluate current char against new chunk. */
				continue;
			}
			int chunk_chars = (int)g_utf8_strlen(chunk, -1);
			display_line_add(widget, lines, chunk, char_base, chunk_chars);
			char_base += chunk_chars;
			g_free(chunk);
			chunk = g_strdup("");
			g_free(candidate);
			continue;
		}
		g_free(chunk);
		chunk = candidate;
		p = next;
	}
	if (*chunk || char_base == start_char) {
		int chunk_chars = (int)g_utf8_strlen(chunk, -1);
		display_line_add(widget, lines, chunk, char_base, chunk_chars);
	}
	g_free(chunk);
}

static GPtrArray *tv_build_lines(GtkTextView *self, int content_width)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	GPtrArray *lines = g_ptr_array_new_with_free_func(display_line_free);
	if (!priv->buffer) {
		display_line_add(GTK_WIDGET(self), lines, "", 0, 0);
		return lines;
	}
	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(priv->buffer, &start, &end);
	char *text = gtk_text_buffer_get_text(priv->buffer, &start, &end, FALSE);
	const char *p = text ? text : "";
	int char_offset = 0;
	const char *line_start = p;
	while (TRUE) {
		const char *nl = strchr(line_start, '\n');
		gsize len = nl ? (gsize)(nl - line_start) : strlen(line_start);
		char *logical = g_strndup(line_start, len);
		int logical_chars = (int)g_utf8_strlen(logical, -1);
		if (priv->wrap_mode == GTK_WRAP_NONE || content_width <= 0)
			display_line_add(GTK_WIDGET(self), lines, logical,
					 char_offset, logical_chars);
		else
			add_wrapped_chunk(GTK_WIDGET(self), lines, logical,
					  char_offset, content_width,
					  priv->wrap_mode);
		g_free(logical);
		char_offset += logical_chars;
		if (!nl)
			break;
		char_offset++; /* newline */
		line_start = nl + 1;
	}
	g_free(text);
	return lines;
}

static int tv_line_height(GtkWidget *widget, GtkTextViewPrivate *priv)
{
	int base = widget ? dtk_widget_text_line_height(widget) : 16;
	int h = base + priv->pixels_above_lines + priv->pixels_below_lines;
	if (h < 4)
		h = 4;
	return h;
}

static int tv_content_width_for(GtkTextView *self, int for_size, int *out_pad_l, int *out_pad_r)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	const DtkCssStyle *style = dtk_widget_get_css_style(GTK_WIDGET(self));
	int pl = style ? style->padding_left : 0;
	int pr = style ? style->padding_right : 0;
	if (out_pad_l)
		*out_pad_l = pl;
	if (out_pad_r)
		*out_pad_r = pr;
	if (for_size < 0)
		return -1;
	int w = for_size - pl - pr - priv->left_margin - priv->right_margin;
	if (w < 1)
		w = 1;
	return w;
}

static void tv_content_line_at_offset(GPtrArray *lines, int offset, int *out_index,
				      int *out_char_in_line)
{
	int index = 0;
	int in_line = 0;
	for (guint i = 0; i < lines->len; i++) {
		DtkDisplayLine *line = g_ptr_array_index(lines, i);
		if (offset >= line->start_char && offset <= line->start_char + line->n_chars) {
			index = (int)i;
			in_line = offset - line->start_char;
			break;
		}
		index = (int)i;
		in_line = line->n_chars;
	}
	if (out_index)
		*out_index = index;
	if (out_char_in_line)
		*out_char_in_line = in_line;
}

static int tv_prefix_width(GtkWidget *widget, const char *text, int n_chars)
{
	if (!text || n_chars <= 0)
		return 0;
	int bytes = 0;
	int chars = 0;
	const char *p = text;
	while (*p && chars < n_chars) {
		const char *next = p + 1;
		while (*next && ((unsigned char)*next & 0xc0) == 0x80)
			next++;
		bytes += (int)(next - p);
		chars++;
		p = next;
	}
	char *prefix = g_strndup(text, (gsize)bytes);
	int w = 0, h = 0;
	dtk_widget_measure_text(widget, prefix, &w, &h);
	g_free(prefix);
	return w;
}

/* ------------------------------------------------------------------ */
/* Measure / allocate / snapshot                                       */
/* ------------------------------------------------------------------ */

static void gtk_text_view_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				  int *minimum, int *natural, int *minimum_baseline,
				  int *natural_baseline)
{
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pl = style ? style->padding_left : 0;
	int pr = style ? style->padding_right : 0;
	int pt = style ? style->padding_top : 0;
	int pb = style ? style->padding_bottom : 0;
	int floor_w = 40, floor_h = 40;
	dtk_wx_min_size(widget, 40, 40, &floor_w, &floor_h);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		GPtrArray *lines = tv_build_lines(self, -1);
		int maxw = 0;
		for (guint i = 0; i < lines->len; i++) {
			DtkDisplayLine *line = g_ptr_array_index(lines, i);
			if (line->width > maxw)
				maxw = line->width;
		}
		g_ptr_array_free(lines, TRUE);
		int min = maxw + pl + pr + priv->left_margin + priv->right_margin;
		if (priv->wrap_mode != GTK_WRAP_NONE) {
			min = pl + pr + priv->left_margin + priv->right_margin + 24;
			if (min > maxw + pl + pr + priv->left_margin + priv->right_margin)
				min = maxw + pl + pr + priv->left_margin + priv->right_margin;
		}
		int nat = maxw + pl + pr + priv->left_margin + priv->right_margin;
		if (nat < min)
			nat = min;
		if (min < floor_w)
			min = floor_w;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int content_width = tv_content_width_for(self, for_size, NULL, NULL);
		GPtrArray *lines = tv_build_lines(self, content_width);
		int line_h = tv_line_height(widget, priv);
		int min = (int)lines->len * line_h + pt + pb + priv->top_margin +
			  priv->bottom_margin;
		g_ptr_array_free(lines, TRUE);
		if (min < floor_h)
			min = floor_h;
		*minimum = min;
		*natural = min;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_text_view_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)height;
	(void)baseline;
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	int pl = 0, pr = 0;
	tv_content_width_for(self, width, &pl, &pr);
	/* Clamp offsets to content if possible. */
	if (priv->xoffset < 0)
		priv->xoffset = 0;
	if (priv->yoffset < 0)
		priv->yoffset = 0;
	(void)pl;
	(void)pr;
}

typedef struct {
	DtkTextStyle text;
	GdkRGBA color;
	gboolean background_set;
	GdkRGBA background;
	gboolean underline;
	int underline_style;
	gboolean strikethrough;
	double scale;
} TvRunStyle;

typedef struct {
	GtkTextTag *tag;
	int priority;
} TvActiveTag;

static int tv_active_tag_compare(gconstpointer a, gconstpointer b)
{
	const TvActiveTag *ta = a;
	const TvActiveTag *tb = b;
	if (ta->priority != tb->priority)
		return ta->priority < tb->priority ? -1 : 1;
	return 0;
}

static int tv_int_compare(gconstpointer a, gconstpointer b)
{
	int ia = *(const int *)a, ib = *(const int *)b;
	return ia < ib ? -1 : (ia > ib ? 1 : 0);
}

static void tv_compute_run_style(GtkWidget *widget, const DtkTextStyle *base,
				 const GdkRGBA *base_color, GPtrArray *ranges,
				 int line_start, int a, int b, TvRunStyle *out)
{
	out->text = *base;
	out->color = *base_color;
	out->background_set = FALSE;
	out->background = (GdkRGBA){0, 0, 0, 0};
	out->underline = FALSE;
	out->underline_style = 0;
	out->strikethrough = FALSE;
	out->scale = 1.0;
	(void)widget;
	GArray *active = g_array_new(FALSE, FALSE, sizeof(TvActiveTag));
	int gs = line_start + a, ge = line_start + b;
	for (guint i = 0; i < ranges->len; i++) {
		DtkTextTagRange *r = g_ptr_array_index(ranges, i);
		if (r->end <= gs || r->start >= ge)
			continue;
		TvActiveTag at = { r->tag, gtk_text_tag_get_priority(r->tag) };
			g_array_append_val(active, at);
		}
	if (active->len > 1)
		g_array_sort(active, tv_active_tag_compare);
	for (guint i = 0; i < active->len; i++) {
		TvActiveTag *at = &g_array_index(active, TvActiveTag, i);
			DtkTextTagAttrs attrs;
		dtk_text_tag_get_attrs(at->tag, &attrs);
			if (attrs.foreground_set)
			out->color = attrs.foreground;
		if (attrs.background_set) {
			out->background_set = TRUE;
			out->background = attrs.background;
		}
		if (attrs.weight_set)
			out->text.font_weight = attrs.weight;
		if (attrs.style_set)
			out->text.font_italic = attrs.style != 0;
		if (attrs.underline_set) {
			out->underline = attrs.underline != 0;
			out->underline_style = attrs.underline;
		}
		if (attrs.strikethrough_set)
			out->strikethrough = attrs.strikethrough;
		if (attrs.scale_set)
			out->scale = attrs.scale > 0.0 ? attrs.scale : 1.0;
		if (attrs.size_set && attrs.size > 0)
			out->text.font_size = attrs.size;
		if (attrs.family_set && attrs.family) {
			/* Family override is not mapped to the compact atlas; keep
			 * the widget face so font fallback stays deterministic. */
		}
	}
	g_array_free(active, TRUE);
}

static void tv_draw_line_styled(GtkWidget *widget, GtkSnapshot *snapshot,
				GtkTextViewPrivate *priv, DtkDisplayLine *line,
				const GdkRGBA *base_color, float lx, float ly,
				int line_h)
{
	if (!line->text || !*line->text)
		return;
	if (!priv->buffer) {
		dtk_widget_append_text(widget, snapshot, line->text, base_color, lx, ly);
		return;
	}
	GPtrArray *ranges = g_ptr_array_new();
	dtk_text_buffer_collect_tag_ranges(priv->buffer, line->start_char,
					   line->start_char + line->n_chars, ranges);
	DtkTextStyle base;
	dtk_widget_text_style(widget, &base);
	if (ranges->len == 0) {
		dtk_widget_append_text(widget, snapshot, line->text, base_color, lx, ly);
		g_ptr_array_free(ranges, TRUE);
		return;
	}
	GArray *bounds = g_array_new(FALSE, FALSE, sizeof(int));
	int zero = 0, total = line->n_chars;
	g_array_append_val(bounds, zero);
	g_array_append_val(bounds, total);
	for (guint i = 0; i < ranges->len; i++) {
		DtkTextTagRange *r = g_ptr_array_index(ranges, i);
		int s = r->start - line->start_char;
		int e = r->end - line->start_char;
		if (s < 0) s = 0;
		if (e > total) e = total;
		if (s > 0 && s < total)
			g_array_append_val(bounds, s);
		if (e > 0 && e < total)
			g_array_append_val(bounds, e);
	}
	g_array_sort(bounds, tv_int_compare);
	/* Deduplicate boundaries. */
	guint w = 1;
	for (guint i = 1; i < bounds->len; i++) {
		int v = g_array_index(bounds, int, i);
		if (v != g_array_index(bounds, int, w - 1))
			g_array_index(bounds, int, w++) = v;
	}
	g_array_set_size(bounds, w);

	/* Map character indices to byte offsets within line text. */
	int nb = strlen(line->text);
	int *char_to_byte = g_new(int, (gsize)line->n_chars + 1);
	int ci = 0;
	for (int bi = 0; bi <= nb; bi++) {
		if (ci <= line->n_chars && (bi == nb || ((unsigned char)line->text[bi] & 0xc0) != 0x80)) {
			if (ci <= line->n_chars)
				char_to_byte[ci++] = bi;
		}
	}
	while (ci <= line->n_chars)
		char_to_byte[ci++] = nb;
	float cur_x = lx;
	for (guint i = 0; i + 1 < bounds->len; i++) {
		int a = g_array_index(bounds, int, i);
		int b = g_array_index(bounds, int, i + 1);
		if (b <= a)
			continue;
		int ba = char_to_byte[a], bb = char_to_byte[b];
		char *run = g_strndup(line->text + ba, (gsize)(bb - ba));
			TvRunStyle rs;
		tv_compute_run_style(widget, &base, base_color, ranges, line->start_char,
				     a, b, &rs);
			int font_size = (int)(rs.text.font_size * rs.scale + 0.5);
		if (font_size < 1)
			font_size = 1;
		int rw = 0, rh = 0;
		dtk_text_measure_styled(font_size, rs.text.font_weight,
					rs.text.font_italic, rs.text.font_monospace,
					run, -1, &rw, &rh);
		if (rs.background_set) {
			gtk_snapshot_append_color(snapshot, &rs.background,
						  &GRAPHENE_RECT_INIT(cur_x, ly,
								      (float)rw,
								      (float)line_h));
		}
			dtk_snapshot_append_text_styled(snapshot, run, &rs.color, cur_x, ly,
						font_size, rs.text.font_weight,
						rs.text.font_italic,
						rs.text.font_monospace);
			if (rs.underline) {
			float uy = ly + (float)(font_size + 1);
			gtk_snapshot_append_color(snapshot, &rs.color,
						  &GRAPHENE_RECT_INIT(cur_x, uy,
								      (float)rw, 1.0f));
			if (rs.underline_style == 2)
				gtk_snapshot_append_color(snapshot, &rs.color,
							  &GRAPHENE_RECT_INIT(cur_x, uy + 2.0f,
									      (float)rw, 1.0f));
		}
		if (rs.strikethrough) {
			float sy = ly + (float)(font_size * 0.6f);
			gtk_snapshot_append_color(snapshot, &rs.color,
						  &GRAPHENE_RECT_INIT(cur_x, sy,
								      (float)rw, 1.0f));
		}
		cur_x += (float)rw;
		g_free(run);
	}
	g_free(char_to_byte);
	g_array_free(bounds, TRUE);
	g_ptr_array_free(ranges, TRUE);
}

static void gtk_text_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state & GTK_STATE_FLAG_FOCUSED) != 0;
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pl = css ? css->padding_left : 0;
	int pr = css ? css->padding_right : 0;
	int pt = css ? css->padding_top : 0;
	int pb = css ? css->padding_bottom : 0;
	int content_width = w - pl - pr - priv->left_margin - priv->right_margin;
	if (content_width < 1)
		content_width = 1;
	int content_height = h - pt - pb - priv->top_margin - priv->bottom_margin;
	if (content_height < 1)
		content_height = 1;
	GPtrArray *lines = tv_build_lines(self, content_width);
	int line_h = tv_line_height(widget, priv);
	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	if (insensitive)
		color.alpha *= 0.6f;

	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)pl, (float)pt, (float)(w - pl - pr),
						  (float)(h - pt - pb));
	gtk_snapshot_push_clip(snapshot, &clip);

	int sel_start = -1, sel_end = -1;
	if (priv->buffer && gtk_text_buffer_get_has_selection(priv->buffer)) {
		GtkTextIter s, e;
		if (gtk_text_buffer_get_selection_bounds(priv->buffer, &s, &e)) {
			sel_start = gtk_text_iter_get_offset(&s);
			sel_end = gtk_text_iter_get_offset(&e);
		}
	}
	int cursor_offset = 0;
	if (priv->buffer) {
		GtkTextIter it;
		gtk_text_buffer_get_iter_at_mark(priv->buffer, &it,
						 gtk_text_buffer_get_insert(priv->buffer));
		cursor_offset = gtk_text_iter_get_offset(&it);
	}
	GdkRGBA accent = dtk_wx_rgba(style->accent);
	accent.alpha = 0.35f;
	float base_x = (float)(pl + priv->left_margin) - (float)priv->xoffset;
	float base_y = (float)(pt + priv->top_margin) - (float)priv->yoffset;
	for (guint i = 0; i < lines->len; i++) {
		DtkDisplayLine *line = g_ptr_array_index(lines, i);
		float ly = base_y + (float)((int)i * line_h) + (float)priv->pixels_above_lines;
		int lx_off = 0;
		if (priv->justification == GTK_JUSTIFY_RIGHT)
			lx_off = content_width - line->width;
		else if (priv->justification == GTK_JUSTIFY_CENTER)
			lx_off = (content_width - line->width) / 2;
		if (lx_off < 0)
			lx_off = 0;
		float lx = base_x + (float)lx_off;
		if (sel_start >= 0 && sel_end > sel_start) {
			int line_s = line->start_char;
			int line_e = line->start_char + line->n_chars;
			int ov_s = sel_start > line_s ? sel_start : line_s;
			int ov_e = sel_end < line_e ? sel_end : line_e;
			if (ov_e > ov_s) {
				int x0 = tv_prefix_width(widget, line->text, ov_s - line_s);
				int x1 = tv_prefix_width(widget, line->text, ov_e - line_s);
				gtk_snapshot_append_color(snapshot, &accent,
							  &GRAPHENE_RECT_INIT(
								  lx + (float)x0, ly,
								  (float)(x1 - x0),
								  (float)line_h));
			}
		}
		if (line->text && *line->text && ly + (float)line_h > (float)pt &&
		    ly < (float)(pt + h - pb)) {
			tv_draw_line_styled(widget, snapshot, priv, line, &color, lx, ly,
					    line_h);
		}
	}
	if (focused && priv->cursor_visible) {
		int line_index = 0, in_line = 0;
		tv_content_line_at_offset(lines, cursor_offset, &line_index, &in_line);
		if (line_index >= 0 && (guint)line_index < lines->len) {
			DtkDisplayLine *line = g_ptr_array_index(lines, line_index);
			float ly = base_y + (float)(line_index * line_h) +
				   (float)priv->pixels_above_lines;
			float lx = base_x + (float)tv_prefix_width(widget, line->text, in_line);
			gtk_snapshot_append_color(snapshot, &color,
						  &GRAPHENE_RECT_INIT(lx, ly, 2.0f,
								      (float)line_h));
		}
	}
	gtk_snapshot_pop(snapshot);
	g_ptr_array_free(lines, TRUE);
}

/* ------------------------------------------------------------------ */
/* Buffer management and properties                                    */
/* ------------------------------------------------------------------ */

static void on_buffer_changed(GtkTextBuffer *buffer, gpointer data)
{
	(void)buffer;
	GtkTextView *self = GTK_TEXT_VIEW(data);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void on_buffer_mark_set(GtkTextBuffer *buffer, gpointer iter, GtkTextMark *mark,
			       gpointer data)
{
	(void)buffer;
	(void)iter;
	(void)mark;
	GtkTextView *self = GTK_TEXT_VIEW(data);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void on_buffer_mark_deleted(GtkTextBuffer *buffer, GtkTextMark *mark, gpointer data)
{
	(void)buffer;
	(void)mark;
	GtkTextView *self = GTK_TEXT_VIEW(data);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void tv_connect_buffer(GtkTextView *self, GtkTextBuffer *buffer)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	if (!buffer)
		return;
	priv->changed_handler = g_signal_connect(buffer, "changed", G_CALLBACK(on_buffer_changed),
						 self);
	priv->mark_set_handler =
		g_signal_connect(buffer, "mark-set", G_CALLBACK(on_buffer_mark_set), self);
	priv->mark_deleted_handler =
		g_signal_connect(buffer, "mark-deleted", G_CALLBACK(on_buffer_mark_deleted), self);
}

static void tv_disconnect_buffer(GtkTextView *self)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	if (!priv->buffer)
		return;
	if (priv->changed_handler) {
		g_signal_handler_disconnect(priv->buffer, priv->changed_handler);
		priv->changed_handler = 0;
	}
	if (priv->mark_set_handler) {
		g_signal_handler_disconnect(priv->buffer, priv->mark_set_handler);
		priv->mark_set_handler = 0;
	}
	if (priv->mark_deleted_handler) {
		g_signal_handler_disconnect(priv->buffer, priv->mark_deleted_handler);
		priv->mark_deleted_handler = 0;
	}
}

static void gtk_text_view_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	GtkTextView *self = GTK_TEXT_VIEW(object);
	GtkTextViewPrivate *priv = tv_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_TV_BUFFER:
		gtk_text_view_set_buffer(self, g_value_get_object(value));
		break;
	case PROP_TV_EDITABLE:
		gtk_text_view_set_editable(self, g_value_get_boolean(value));
		break;
	case PROP_TV_CURSOR_VISIBLE:
		gtk_text_view_set_cursor_visible(self, g_value_get_boolean(value));
		break;
	case PROP_TV_WRAP_MODE:
		gtk_text_view_set_wrap_mode(self, (GtkWrapMode)g_value_get_int(value));
		break;
	case PROP_TV_ACCEPTS_TAB:
		gtk_text_view_set_accepts_tab(self, g_value_get_boolean(value));
		break;
	case PROP_TV_OVERWRITE:
		gtk_text_view_set_overwrite(self, g_value_get_boolean(value));
		break;
	case PROP_TV_JUSTIFICATION:
		gtk_text_view_set_justification(self, (GtkJustification)g_value_get_int(value));
		break;
	case PROP_TV_LEFT_MARGIN:
		gtk_text_view_set_left_margin(self, g_value_get_int(value));
		break;
	case PROP_TV_RIGHT_MARGIN:
		gtk_text_view_set_right_margin(self, g_value_get_int(value));
		break;
	case PROP_TV_TOP_MARGIN:
		gtk_text_view_set_top_margin(self, g_value_get_int(value));
		break;
	case PROP_TV_BOTTOM_MARGIN:
		gtk_text_view_set_bottom_margin(self, g_value_get_int(value));
		break;
	case PROP_TV_PIXELS_ABOVE:
		gtk_text_view_set_pixels_above_lines(self, g_value_get_int(value));
		break;
	case PROP_TV_PIXELS_BELOW:
		gtk_text_view_set_pixels_below_lines(self, g_value_get_int(value));
		break;
	case PROP_TV_PIXELS_INSIDE_WRAP:
		gtk_text_view_set_pixels_inside_wrap(self, g_value_get_int(value));
		break;
	case PROP_TV_MONOSPACE:
		gtk_text_view_set_monospace(self, g_value_get_boolean(value));
		break;
	case PROP_TV_INPUT_PURPOSE:
		gtk_text_view_set_input_purpose(self, (GtkInputPurpose)g_value_get_int(value));
		break;
	case PROP_TV_INPUT_HINTS:
		gtk_text_view_set_input_hints(self, (GtkInputHints)g_value_get_int(value));
		break;
	case PROP_TV_HSCROLL_POLICY:
		priv->hscroll_policy = (GtkScrollablePolicy)g_value_get_int(value);
		break;
	case PROP_TV_VSCROLL_POLICY:
		priv->vscroll_policy = (GtkScrollablePolicy)g_value_get_int(value);
		break;
	case PROP_TV_HADJUSTMENT:
	case PROP_TV_VADJUSTMENT: {
		GtkAdjustment *adj = g_value_get_object(value);
		GtkAdjustment **slot = prop_id == PROP_TV_HADJUSTMENT ? &priv->hadjustment :
								       &priv->vadjustment;
		if (*slot != adj) {
			if (*slot)
				g_object_unref(*slot);
			*slot = adj ? g_object_ref(adj) : NULL;
		}
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_text_view_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	GtkTextView *self = GTK_TEXT_VIEW(object);
	GtkTextViewPrivate *priv = tv_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_TV_BUFFER:
		g_value_set_object(value, priv->buffer);
		break;
	case PROP_TV_EDITABLE:
		g_value_set_boolean(value, priv->editable);
		break;
	case PROP_TV_CURSOR_VISIBLE:
		g_value_set_boolean(value, priv->cursor_visible);
		break;
	case PROP_TV_WRAP_MODE:
		g_value_set_int(value, (int)priv->wrap_mode);
		break;
	case PROP_TV_ACCEPTS_TAB:
		g_value_set_boolean(value, priv->accepts_tab);
		break;
	case PROP_TV_OVERWRITE:
		g_value_set_boolean(value, priv->overwrite);
		break;
	case PROP_TV_JUSTIFICATION:
		g_value_set_int(value, (int)priv->justification);
		break;
	case PROP_TV_LEFT_MARGIN:
		g_value_set_int(value, priv->left_margin);
		break;
	case PROP_TV_RIGHT_MARGIN:
		g_value_set_int(value, priv->right_margin);
		break;
	case PROP_TV_TOP_MARGIN:
		g_value_set_int(value, priv->top_margin);
		break;
	case PROP_TV_BOTTOM_MARGIN:
		g_value_set_int(value, priv->bottom_margin);
		break;
	case PROP_TV_PIXELS_ABOVE:
		g_value_set_int(value, priv->pixels_above_lines);
		break;
	case PROP_TV_PIXELS_BELOW:
		g_value_set_int(value, priv->pixels_below_lines);
		break;
	case PROP_TV_PIXELS_INSIDE_WRAP:
		g_value_set_int(value, priv->pixels_inside_wrap);
		break;
	case PROP_TV_MONOSPACE:
		g_value_set_boolean(value, priv->monospace);
		break;
	case PROP_TV_INPUT_PURPOSE:
		g_value_set_int(value, (int)priv->input_purpose);
		break;
	case PROP_TV_INPUT_HINTS:
		g_value_set_int(value, (int)priv->input_hints);
		break;
	case PROP_TV_HADJUSTMENT:
		g_value_set_object(value, priv->hadjustment);
		break;
	case PROP_TV_VADJUSTMENT:
		g_value_set_object(value, priv->vadjustment);
		break;
	case PROP_TV_HSCROLL_POLICY:
		g_value_set_int(value, (int)priv->hscroll_policy);
		break;
	case PROP_TV_VSCROLL_POLICY:
		g_value_set_int(value, (int)priv->vscroll_policy);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

static void tv_move_cursor(GtkTextView *self, int new_offset, gboolean extend)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	if (!priv->buffer)
		return;
	if (new_offset < 0)
		new_offset = 0;
	int len = gtk_text_buffer_get_char_count(priv->buffer);
	if (new_offset > len)
		new_offset = len;
	GtkTextIter dest;
	gtk_text_buffer_get_iter_at_offset(priv->buffer, &dest, new_offset);
	if (extend && gtk_text_buffer_get_insert(priv->buffer) &&
	    gtk_text_buffer_get_selection_bound(priv->buffer)) {
		GtkTextMark *bound = gtk_text_buffer_get_selection_bound(priv->buffer);
		GtkTextIter bound_iter;
		gtk_text_buffer_get_iter_at_mark(priv->buffer, &bound_iter, bound);
		int old_insert = 0;
		{
			GtkTextIter ins;
			gtk_text_buffer_get_iter_at_mark(priv->buffer, &ins,
							 gtk_text_buffer_get_insert(priv->buffer));
			old_insert = gtk_text_iter_get_offset(&ins);
		}
		/* If there was no selection, anchor at the old cursor. */
		if (gtk_text_iter_get_offset(&bound_iter) == old_insert) {
			gtk_text_buffer_get_iter_at_offset(priv->buffer, &bound_iter,
							   old_insert);
		}
		gtk_text_buffer_select_range(priv->buffer, &dest, &bound_iter);
	} else {
		gtk_text_buffer_place_cursor(priv->buffer, &dest);
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void tv_delete_range(GtkTextView *self, int start, int end)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	if (!priv->buffer || !priv->editable || end <= start)
		return;
	GtkTextIter s, e;
	gtk_text_buffer_get_iter_at_offset(priv->buffer, &s, start);
	gtk_text_buffer_get_iter_at_offset(priv->buffer, &e, end);
	gtk_text_buffer_delete(priv->buffer, &s, &e);
}

static gboolean tv_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!priv->buffer)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (modifiers & GDK_ALT_MASK)
		return FALSE;
	gboolean ctrl = (modifiers & GDK_CONTROL_MASK) != 0;
	gboolean shift = (modifiers & GDK_SHIFT_MASK) != 0;
	GtkTextBuffer *buffer = priv->buffer;
	GtkTextIter ins;
	gtk_text_buffer_get_iter_at_mark(buffer, &ins, gtk_text_buffer_get_insert(buffer));
	int offset = gtk_text_iter_get_offset(&ins);
	int len = gtk_text_buffer_get_char_count(buffer);
	gboolean has_sel = gtk_text_buffer_get_has_selection(buffer);

	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_KP_Left) {
		if (has_sel && !shift) {
			GtkTextIter s, e;
			gtk_text_buffer_get_selection_bounds(buffer, &s, &e);
			tv_move_cursor(self, gtk_text_iter_get_offset(&s), FALSE);
		} else if (ctrl) {
			int target = offset;
			while (target > 0) {
				target--;
				GtkTextIter it;
				gtk_text_buffer_get_iter_at_offset(buffer, &it, target);
				gunichar ch = gtk_text_iter_get_char(&it);
				if (ch == ' ' || ch == '\n' || ch == '\t')
					break;
			}
			tv_move_cursor(self, target, shift);
		} else {
			tv_move_cursor(self, offset > 0 ? offset - 1 : 0, shift);
		}
		return TRUE;
	}
	if (keyval == GDK_KEY_Right || keyval == GDK_KEY_KP_Right) {
		if (has_sel && !shift) {
			GtkTextIter s, e;
			gtk_text_buffer_get_selection_bounds(buffer, &s, &e);
			tv_move_cursor(self, gtk_text_iter_get_offset(&e), FALSE);
		} else if (ctrl) {
			int target = offset;
			while (target < len) {
				target++;
				GtkTextIter it;
				gtk_text_buffer_get_iter_at_offset(buffer, &it, target);
				gunichar ch = gtk_text_iter_get_char(&it);
				gboolean at_end = target == len;
				if (!at_end && (ch == ' ' || ch == '\n' || ch == '\t'))
					break;
			}
			tv_move_cursor(self, target, shift);
		} else {
			tv_move_cursor(self, offset < len ? offset + 1 : len, shift);
		}
		return TRUE;
	}
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_KP_Up || keyval == GDK_KEY_Down ||
	    keyval == GDK_KEY_KP_Down) {
		int line = gtk_text_iter_get_line(&ins);
		int line_off = gtk_text_iter_get_line_offset(&ins);
		int target_line = line + ((keyval == GDK_KEY_Down || keyval == GDK_KEY_KP_Down) ? 1 :
													 -1);
		int lines = gtk_text_buffer_get_line_count(buffer);
		if (target_line < 0)
			target_line = 0;
		if (target_line >= lines)
			target_line = lines - 1;
		GtkTextIter target;
		gtk_text_buffer_get_iter_at_line(buffer, &target, target_line);
		if (has_sel && !shift) {
			GtkTextIter s, e;
			gtk_text_buffer_get_selection_bounds(buffer, &s, &e);
			line = gtk_text_iter_get_line(&s);
			line_off = gtk_text_iter_get_line_offset(&s);
			target_line = line + ((keyval == GDK_KEY_Down ||
					       keyval == GDK_KEY_KP_Down) ?
						      1 :
						      -1);
			if (target_line < 0)
				target_line = 0;
			if (target_line >= lines)
				target_line = lines - 1;
			gtk_text_buffer_get_iter_at_line(buffer, &target, target_line);
		}
		gtk_text_buffer_get_iter_at_line_offset(buffer, &target, target_line, line_off);
		tv_move_cursor(self, gtk_text_iter_get_offset(&target), shift);
		return TRUE;
	}
	if (keyval == GDK_KEY_Home || keyval == GDK_KEY_KP_Home) {
		tv_move_cursor(self, ctrl ? 0 : offset - gtk_text_iter_get_line_offset(&ins), shift);
		return TRUE;
	}
	if (keyval == GDK_KEY_End || keyval == GDK_KEY_KP_End) {
		if (ctrl) {
			tv_move_cursor(self, len, shift);
		} else {
			int line = gtk_text_iter_get_line(&ins);
			GtkTextIter it;
			gtk_text_buffer_get_iter_at_line(buffer, &it, line);
			gtk_text_iter_forward_to_line_end(&it);
			tv_move_cursor(self, gtk_text_iter_get_offset(&it), shift);
		}
		return TRUE;
	}
	if (keyval == GDK_KEY_BackSpace) {
		if (!priv->editable)
			return TRUE;
		if (has_sel) {
			gtk_text_buffer_delete_selection(buffer, FALSE, TRUE);
		} else if (offset > 0) {
			tv_delete_range(self, offset - 1, offset);
		}
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval == GDK_KEY_Delete) {
		if (!priv->editable)
			return TRUE;
		if (has_sel) {
			gtk_text_buffer_delete_selection(buffer, FALSE, TRUE);
		} else if (offset < len) {
			tv_delete_range(self, offset, offset + 1);
		}
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		if (priv->editable)
			gtk_text_buffer_insert_at_cursor(buffer, "\n", 1);
		return TRUE;
	}
	if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) {
		if (priv->accepts_tab && priv->editable) {
			if (keyval == GDK_KEY_ISO_Left_Tab)
				return TRUE;
			gtk_text_buffer_insert_at_cursor(buffer, "\t", 1);
			return TRUE;
		}
		return FALSE;
	}
	if (ctrl && (keyval == 'a' || keyval == 'A')) {
		GtkTextIter s, e;
		gtk_text_buffer_get_bounds(buffer, &s, &e);
		gtk_text_buffer_select_range(buffer, &e, &s);
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval < 0x20 || keyval == 0x7f || keyval > 0x10ffff || keyval >= 0xff00)
		return FALSE;
	if (ctrl || (modifiers & GDK_ALT_MASK))
		return TRUE;
	if (!priv->editable)
		return TRUE;
	char encoded[5];
	int enc_len = 0;
	gunichar uch = (gunichar)keyval;
	if (uch < 0x80) {
		encoded[enc_len++] = (char)uch;
	} else if (uch < 0x800) {
		encoded[enc_len++] = (char)(0xc0 | (uch >> 6));
		encoded[enc_len++] = (char)(0x80 | (uch & 0x3f));
	} else if (uch < 0x10000) {
		encoded[enc_len++] = (char)(0xe0 | (uch >> 12));
		encoded[enc_len++] = (char)(0x80 | ((uch >> 6) & 0x3f));
		encoded[enc_len++] = (char)(0x80 | (uch & 0x3f));
	} else {
		encoded[enc_len++] = (char)(0xf0 | (uch >> 18));
		encoded[enc_len++] = (char)(0x80 | ((uch >> 12) & 0x3f));
		encoded[enc_len++] = (char)(0x80 | ((uch >> 6) & 0x3f));
		encoded[enc_len++] = (char)(0x80 | (uch & 0x3f));
	}
	encoded[enc_len] = '\0';
	if (has_sel)
		gtk_text_buffer_delete_selection(buffer, FALSE, TRUE);
	else if (priv->overwrite && offset < len)
		tv_delete_range(self, offset, offset + 1);
	gtk_text_buffer_insert_at_cursor(buffer, encoded, enc_len);
	gtk_widget_queue_draw(widget);
	return TRUE;
}

static int tv_offset_at_xy(GtkTextView *self, double x, double y)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	if (!priv->buffer)
		return 0;
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(self));
	int pl = css ? css->padding_left : 0;
	int pt = css ? css->padding_top : 0;
	int pr = css ? css->padding_right : 0;
	int width = gtk_widget_get_width(GTK_WIDGET(self));
	int content_width = width - pl - pr - priv->left_margin - priv->right_margin;
	if (content_width < 1)
		content_width = 1;
	GPtrArray *lines = tv_build_lines(self, content_width);
	int line_h = tv_line_height(GTK_WIDGET(self), priv);
	int bx = (int)x + (int)priv->xoffset - pl - priv->left_margin;
	int by = (int)y + (int)priv->yoffset - pt - priv->top_margin - priv->pixels_above_lines;
	int line_index = by >= 0 ? by / line_h : 0;
	if (line_index < 0)
		line_index = 0;
	if ((guint)line_index >= lines->len)
		line_index = (int)lines->len - 1;
	int target_offset = 0;
	if (line_index >= 0 && (guint)line_index < lines->len) {
		DtkDisplayLine *line = g_ptr_array_index(lines, line_index);
		int col = 0;
		int best_diff = 0x7fffffff;
		for (int c = 0; c <= line->n_chars; c++) {
			int w = tv_prefix_width(GTK_WIDGET(self), line->text, c);
			int diff = abs(w - bx);
			if (diff < best_diff) {
				best_diff = diff;
				col = c;
			}
		}
		target_offset = line->start_char + col;
	}
	g_ptr_array_free(lines, TRUE);
	if (target_offset < 0)
		target_offset = 0;
	int n = gtk_text_buffer_get_char_count(priv->buffer);
	if (target_offset > n)
		target_offset = n;
	return target_offset;
}

static gboolean gtk_text_view_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	gtk_widget_grab_focus(widget);
	if (!priv->buffer)
		return TRUE;
	int target_offset = tv_offset_at_xy(self, x, y);
	GtkTextIter it;
	gtk_text_buffer_get_iter_at_offset(priv->buffer, &it, target_offset);
	gtk_text_buffer_place_cursor(priv->buffer, &it);
	priv->selecting = TRUE;
	priv->select_anchor = target_offset;
	gtk_widget_queue_draw(widget);
	return TRUE;
}

static gboolean gtk_text_view_pointer_motion(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	if (priv->selecting && priv->buffer) {
		int target = tv_offset_at_xy(self, x, y);
		if (target != priv->select_anchor) {
			GtkTextIter ins, bound;
			gtk_text_buffer_get_iter_at_offset(priv->buffer, &ins, target);
			gtk_text_buffer_get_iter_at_offset(priv->buffer, &bound,
							   priv->select_anchor);
			gtk_text_buffer_select_range(priv->buffer, &ins, &bound);
		} else {
			GtkTextIter it;
			gtk_text_buffer_get_iter_at_offset(priv->buffer, &it, target);
			gtk_text_buffer_place_cursor(priv->buffer, &it);
		}
		gtk_widget_queue_draw(widget);
	}
	return TRUE;
}

static gboolean gtk_text_view_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	GtkTextViewPrivate *priv = tv_priv(self);
	if (priv->selecting) {
		gtk_text_view_pointer_motion(widget, x, y);
		priv->selecting = FALSE;
	}
	return gtk_widget_contains(widget, x, y);
}

static void gtk_text_view_pointer_cancel(GtkWidget *widget)
{
	GtkTextView *self = GTK_TEXT_VIEW(widget);
	tv_priv(self)->selecting = FALSE;
}

/* ------------------------------------------------------------------ */
/* Object lifecycle                                                    */
/* ------------------------------------------------------------------ */

static void gtk_text_view_dispose(GObject *object)
{
	GtkTextView *self = GTK_TEXT_VIEW(object);
	GtkTextViewPrivate *priv = tv_priv(self);
	tv_disconnect_buffer(self);
	if (priv->buffer) {
		g_object_unref(priv->buffer);
		priv->buffer = NULL;
	}
	if (priv->hadjustment) {
		g_object_unref(priv->hadjustment);
		priv->hadjustment = NULL;
	}
	if (priv->vadjustment) {
		g_object_unref(priv->vadjustment);
		priv->vadjustment = NULL;
	}
	G_OBJECT_CLASS(gtk_text_view_parent_class)->dispose(object);
}

static void gtk_text_view_class_init(GtkTextViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_text_view_set_property;
	object_class->get_property = gtk_text_view_get_property;
	object_class->dispose = gtk_text_view_dispose;
	widget_class->measure = gtk_text_view_measure;
	widget_class->size_allocate = gtk_text_view_size_allocate;
	widget_class->snapshot = gtk_text_view_snapshot;
	widget_class->pointer_press = gtk_text_view_pointer_press;
	widget_class->pointer_motion = gtk_text_view_pointer_motion;
	widget_class->pointer_release = gtk_text_view_pointer_release;
	widget_class->pointer_cancel = gtk_text_view_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "textview");
	g_signal_new("move-cursor", GTK_TYPE_TEXT_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_INT, G_TYPE_BOOLEAN);
	g_signal_new("paste-clipboard", GTK_TYPE_TEXT_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("copy-clipboard", GTK_TYPE_TEXT_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("cut-clipboard", GTK_TYPE_TEXT_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 0);

	tv_props[PROP_TV_BUFFER] =
		g_param_spec_object("buffer", "Buffer", "Text buffer", GTK_TYPE_TEXT_BUFFER,
				    G_PARAM_READWRITE);
	tv_props[PROP_TV_EDITABLE] =
		g_param_spec_boolean("editable", "Editable", "Editable", TRUE, G_PARAM_READWRITE);
	tv_props[PROP_TV_CURSOR_VISIBLE] =
		g_param_spec_boolean("cursor-visible", "Cursor visible", "Cursor visible", TRUE,
				     G_PARAM_READWRITE);
	tv_props[PROP_TV_WRAP_MODE] =
		g_param_spec_int("wrap-mode", "Wrap mode", "Wrap mode", 0, 3, GTK_WRAP_NONE,
				 G_PARAM_READWRITE);
	tv_props[PROP_TV_ACCEPTS_TAB] =
		g_param_spec_boolean("accepts-tab", "Accepts tab", "Accepts tab", TRUE,
				     G_PARAM_READWRITE);
	tv_props[PROP_TV_OVERWRITE] =
		g_param_spec_boolean("overwrite", "Overwrite", "Overwrite mode", FALSE,
				     G_PARAM_READWRITE);
	tv_props[PROP_TV_JUSTIFICATION] =
		g_param_spec_int("justification", "Justification", "Justification", 0, 3,
				 GTK_JUSTIFY_LEFT, G_PARAM_READWRITE);
	tv_props[PROP_TV_LEFT_MARGIN] =
		g_param_spec_int("left-margin", "Left margin", "Left margin", 0, G_MAXINT, 0,
				 G_PARAM_READWRITE);
	tv_props[PROP_TV_RIGHT_MARGIN] =
		g_param_spec_int("right-margin", "Right margin", "Right margin", 0, G_MAXINT, 0,
				 G_PARAM_READWRITE);
	tv_props[PROP_TV_TOP_MARGIN] =
		g_param_spec_int("top-margin", "Top margin", "Top margin", 0, G_MAXINT, 0,
				 G_PARAM_READWRITE);
	tv_props[PROP_TV_BOTTOM_MARGIN] =
		g_param_spec_int("bottom-margin", "Bottom margin", "Bottom margin", 0, G_MAXINT,
				 0, G_PARAM_READWRITE);
	tv_props[PROP_TV_PIXELS_ABOVE] =
		g_param_spec_int("pixels-above-lines", "Pixels above", "Pixels above lines", 0,
				 G_MAXINT, 0, G_PARAM_READWRITE);
	tv_props[PROP_TV_PIXELS_BELOW] =
		g_param_spec_int("pixels-below-lines", "Pixels below", "Pixels below lines", 0,
				 G_MAXINT, 0, G_PARAM_READWRITE);
	tv_props[PROP_TV_PIXELS_INSIDE_WRAP] =
		g_param_spec_int("pixels-inside-wrap", "Pixels inside wrap", "Wrap pixels", 0,
				 G_MAXINT, 0, G_PARAM_READWRITE);
	tv_props[PROP_TV_MONOSPACE] =
		g_param_spec_boolean("monospace", "Monospace", "Monospace", FALSE,
				     G_PARAM_READWRITE);
	tv_props[PROP_TV_INPUT_PURPOSE] =
		g_param_spec_int("input-purpose", "Input purpose", "Input purpose",
				 GTK_INPUT_PURPOSE_FREE_FORM, GTK_INPUT_PURPOSE_TERMINAL,
				 GTK_INPUT_PURPOSE_FREE_FORM, G_PARAM_READWRITE);
	tv_props[PROP_TV_INPUT_HINTS] =
		g_param_spec_int("input-hints", "Input hints", "Input hints", 0, 0x7fffffff,
				 GTK_INPUT_HINT_NONE, G_PARAM_READWRITE);
	tv_props[PROP_TV_HADJUSTMENT] =
		g_param_spec_object("hadjustment", "H adjustment", "Horizontal adjustment",
				    GTK_TYPE_ADJUSTMENT, G_PARAM_READWRITE);
	tv_props[PROP_TV_VADJUSTMENT] =
		g_param_spec_object("vadjustment", "V adjustment", "Vertical adjustment",
				    GTK_TYPE_ADJUSTMENT, G_PARAM_READWRITE);
	tv_props[PROP_TV_HSCROLL_POLICY] =
		g_param_spec_int("hscroll-policy", "H scroll policy", "Horizontal scroll policy",
				 GTK_SCROLL_MINIMUM, GTK_SCROLL_NATURAL, GTK_SCROLL_MINIMUM,
				 G_PARAM_READWRITE);
	tv_props[PROP_TV_VSCROLL_POLICY] =
		g_param_spec_int("vscroll-policy", "V scroll policy", "Vertical scroll policy",
				 GTK_SCROLL_MINIMUM, GTK_SCROLL_NATURAL, GTK_SCROLL_MINIMUM,
				 G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_TV_PROPS, tv_props);
}

static void gtk_text_view_init(GtkTextView *self)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	priv->editable = TRUE;
	priv->cursor_visible = TRUE;
	priv->accepts_tab = TRUE;
	priv->overwrite = FALSE;
	priv->monospace = FALSE;
	priv->wrap_mode = GTK_WRAP_NONE;
	priv->justification = GTK_JUSTIFY_LEFT;
	priv->input_purpose = GTK_INPUT_PURPOSE_FREE_FORM;
	priv->input_hints = GTK_INPUT_HINT_NONE;
	priv->hadjustment = gtk_adjustment_new(0, 0, 0, 0, 0, 0);
	priv->hscroll_policy = GTK_SCROLL_MINIMUM;
	priv->vscroll_policy = GTK_SCROLL_MINIMUM;
	priv->vadjustment = gtk_adjustment_new(0, 0, 0, 0, 0, 0);
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), tv_key_handler, NULL);
	GtkTextBuffer *buffer = gtk_text_buffer_new(NULL);
	priv->buffer = buffer; /* view owns this reference */
	tv_connect_buffer(self, buffer);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_text_view_new(void)
{
	return g_object_new(GTK_TYPE_TEXT_VIEW, NULL);
}

GtkWidget *gtk_text_view_new_with_buffer(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(buffer == NULL || GTK_IS_TEXT_BUFFER(buffer), NULL);
	GtkTextView *self = g_object_new(GTK_TYPE_TEXT_VIEW, NULL);
	if (buffer)
		gtk_text_view_set_buffer(self, buffer);
	return GTK_WIDGET(self);
}

void gtk_text_view_set_buffer(GtkTextView *text_view, GtkTextBuffer *buffer)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->buffer == buffer)
		return;
	tv_disconnect_buffer(text_view);
	if (priv->buffer) {
		g_object_unref(priv->buffer);
		priv->buffer = NULL;
	}
	if (!buffer)
		buffer = gtk_text_buffer_new(NULL);
	else
		g_object_ref(buffer);
	priv->buffer = buffer;
	tv_connect_buffer(text_view, buffer);
	priv->xoffset = 0;
	priv->yoffset = 0;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_BUFFER]);
	gtk_widget_queue_resize(GTK_WIDGET(text_view));
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

GtkTextBuffer *gtk_text_view_get_buffer(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), NULL);
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (!priv->buffer) {
		priv->buffer = gtk_text_buffer_new(NULL);
		tv_connect_buffer(text_view, priv->buffer);
	}
	return priv->buffer;
}

void gtk_text_view_set_editable(GtkTextView *text_view, gboolean setting)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->editable == (setting != FALSE))
		return;
	priv->editable = setting != FALSE;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_EDITABLE]);
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

gboolean gtk_text_view_get_editable(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	return tv_priv(text_view)->editable;
}

void gtk_text_view_set_cursor_visible(GtkTextView *text_view, gboolean setting)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->cursor_visible == (setting != FALSE))
		return;
	priv->cursor_visible = setting != FALSE;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_CURSOR_VISIBLE]);
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

gboolean gtk_text_view_get_cursor_visible(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	return tv_priv(text_view)->cursor_visible;
}

void gtk_text_view_set_wrap_mode(GtkTextView *text_view, GtkWrapMode wrap_mode)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->wrap_mode == wrap_mode)
		return;
	priv->wrap_mode = wrap_mode;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_WRAP_MODE]);
	gtk_widget_queue_resize(GTK_WIDGET(text_view));
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

GtkWrapMode gtk_text_view_get_wrap_mode(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), GTK_WRAP_NONE);
	return tv_priv(text_view)->wrap_mode;
}

void gtk_text_view_set_overwrite(GtkTextView *text_view, gboolean overwrite)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->overwrite == (overwrite != FALSE))
		return;
	priv->overwrite = overwrite != FALSE;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_OVERWRITE]);
}

gboolean gtk_text_view_get_overwrite(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	return tv_priv(text_view)->overwrite;
}

void gtk_text_view_set_accepts_tab(GtkTextView *text_view, gboolean accepts_tab)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->accepts_tab == (accepts_tab != FALSE))
		return;
	priv->accepts_tab = accepts_tab != FALSE;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_ACCEPTS_TAB]);
}

gboolean gtk_text_view_get_accepts_tab(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), TRUE);
	return tv_priv(text_view)->accepts_tab;
}

static void set_int_field(GtkTextView *text_view, int *field, int value, GParamSpec *pspec)
{
	if (value < 0)
		value = 0;
	if (*field == value)
		return;
	*field = value;
	g_object_notify_by_pspec(G_OBJECT(text_view), pspec);
	gtk_widget_queue_resize(GTK_WIDGET(text_view));
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

void gtk_text_view_set_pixels_above_lines(GtkTextView *text_view, int pixels)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->pixels_above_lines, pixels,
		      tv_props[PROP_TV_PIXELS_ABOVE]);
}
int gtk_text_view_get_pixels_above_lines(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->pixels_above_lines;
}
void gtk_text_view_set_pixels_below_lines(GtkTextView *text_view, int pixels)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->pixels_below_lines, pixels,
		      tv_props[PROP_TV_PIXELS_BELOW]);
}
int gtk_text_view_get_pixels_below_lines(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->pixels_below_lines;
}
void gtk_text_view_set_pixels_inside_wrap(GtkTextView *text_view, int pixels)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->pixels_inside_wrap, pixels,
		      tv_props[PROP_TV_PIXELS_INSIDE_WRAP]);
}
int gtk_text_view_get_pixels_inside_wrap(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->pixels_inside_wrap;
}
void gtk_text_view_set_justification(GtkTextView *text_view, GtkJustification justification)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->justification == justification)
		return;
	priv->justification = justification;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_JUSTIFICATION]);
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}
GtkJustification gtk_text_view_get_justification(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), GTK_JUSTIFY_LEFT);
	return tv_priv(text_view)->justification;
}
void gtk_text_view_set_left_margin(GtkTextView *text_view, int margin)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->left_margin, margin,
		      tv_props[PROP_TV_LEFT_MARGIN]);
}
int gtk_text_view_get_left_margin(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->left_margin;
}
void gtk_text_view_set_right_margin(GtkTextView *text_view, int margin)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->right_margin, margin,
		      tv_props[PROP_TV_RIGHT_MARGIN]);
}
int gtk_text_view_get_right_margin(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->right_margin;
}
void gtk_text_view_set_top_margin(GtkTextView *text_view, int margin)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->top_margin, margin,
		      tv_props[PROP_TV_TOP_MARGIN]);
}
int gtk_text_view_get_top_margin(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->top_margin;
}
void gtk_text_view_set_bottom_margin(GtkTextView *text_view, int margin)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	set_int_field(text_view, &tv_priv(text_view)->bottom_margin, margin,
		      tv_props[PROP_TV_BOTTOM_MARGIN]);
}
int gtk_text_view_get_bottom_margin(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), 0);
	return tv_priv(text_view)->bottom_margin;
}

void gtk_text_view_set_monospace(GtkTextView *text_view, gboolean monospace)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	monospace = monospace != FALSE;
	if (priv->monospace == monospace)
		return;
	priv->monospace = monospace;
	if (monospace)
		gtk_widget_add_css_class(GTK_WIDGET(text_view), "monospace");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(text_view), "monospace");
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_MONOSPACE]);
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

gboolean gtk_text_view_get_monospace(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	return tv_priv(text_view)->monospace;
}

void gtk_text_view_set_input_purpose(GtkTextView *text_view, GtkInputPurpose purpose)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->input_purpose == purpose)
		return;
	priv->input_purpose = purpose;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_INPUT_PURPOSE]);
}
GtkInputPurpose gtk_text_view_get_input_purpose(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), GTK_INPUT_PURPOSE_FREE_FORM);
	return tv_priv(text_view)->input_purpose;
}
void gtk_text_view_set_input_hints(GtkTextView *text_view, GtkInputHints hints)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (priv->input_hints == hints)
		return;
	priv->input_hints = hints;
	g_object_notify_by_pspec(G_OBJECT(text_view), tv_props[PROP_TV_INPUT_HINTS]);
}
GtkInputHints gtk_text_view_get_input_hints(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), GTK_INPUT_HINT_NONE);
	return tv_priv(text_view)->input_hints;
}

/* ------------------------------------------------------------------ */
/* Scrolling and geometry                                              */
/* ------------------------------------------------------------------ */

static int tv_visible_content_width(GtkTextView *self)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(self));
	int pl = css ? css->padding_left : 0;
	int pr = css ? css->padding_right : 0;
	int w = gtk_widget_get_width(GTK_WIDGET(self));
	int cw = w - pl - pr - priv->left_margin - priv->right_margin;
	return cw > 0 ? cw : 1;
}

static int tv_line_y_for_offset(GtkTextView *self, int offset, int *out_line_height)
{
	GtkTextViewPrivate *priv = tv_priv(self);
	int line_h = tv_line_height(GTK_WIDGET(self), priv);
	GPtrArray *lines = tv_build_lines(self, tv_visible_content_width(self));
	int index = 0, in_line = 0;
	tv_content_line_at_offset(lines, offset, &index, &in_line);
	g_ptr_array_free(lines, TRUE);
	if (out_line_height)
		*out_line_height = line_h;
	return index * line_h;
}

gboolean gtk_text_view_scroll_to_iter(GtkTextView *text_view, GtkTextIter *iter,
				      double within_margin, gboolean use_align, double xalign,
				      double yalign)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (!iter || gtk_text_iter_get_buffer(iter) != priv->buffer)
		return FALSE;
	(void)within_margin;
	int offset = gtk_text_iter_get_offset(iter);
	int line_h = tv_line_height(GTK_WIDGET(text_view), priv);
	int line_y = tv_line_y_for_offset(text_view, offset, NULL);
	int view_h = gtk_widget_get_height(GTK_WIDGET(text_view));
	double new_y = priv->yoffset;
	if (use_align) {
		new_y = (double)line_y - yalign * (double)(view_h - line_h);
	} else if (line_y < (int)priv->yoffset) {
		new_y = (double)line_y;
	} else if (line_y + line_h > (int)(priv->yoffset + (double)view_h)) {
		new_y = (double)(line_y + line_h - view_h);
	}
	if (new_y < 0)
		new_y = 0;
	double new_x = priv->xoffset;
	if (use_align && xalign > 0.0)
		new_x = 0;
	if (new_x < 0)
		new_x = 0;
	if (new_x != priv->xoffset || new_y != priv->yoffset) {
		priv->xoffset = new_x;
		priv->yoffset = new_y;
		gtk_widget_queue_draw(GTK_WIDGET(text_view));
	}
	return TRUE;
}

void gtk_text_view_scroll_to_mark(GtkTextView *text_view, GtkTextMark *mark, double within_margin,
				  gboolean use_align, double xalign, double yalign)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (!priv->buffer || !mark)
		return;
	GtkTextIter iter;
	gtk_text_buffer_get_iter_at_mark(priv->buffer, &iter, mark);
	gtk_text_view_scroll_to_iter(text_view, &iter, within_margin, use_align, xalign, yalign);
}

void gtk_text_view_scroll_mark_onscreen(GtkTextView *text_view, GtkTextMark *mark)
{
	gtk_text_view_scroll_to_mark(text_view, mark, 0.0, FALSE, 0.0, 0.0);
}

gboolean gtk_text_view_move_mark_onscreen(GtkTextView *text_view, GtkTextMark *mark)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	double old_y = tv_priv(text_view)->yoffset;
	gtk_text_view_scroll_mark_onscreen(text_view, mark);
	return tv_priv(text_view)->yoffset != old_y;
}

gboolean gtk_text_view_place_cursor_onscreen(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (!priv->buffer)
		return FALSE;
	gtk_text_view_scroll_mark_onscreen(text_view, gtk_text_buffer_get_insert(priv->buffer));
	return TRUE;
}

void gtk_text_view_get_visible_rect(GtkTextView *text_view, GdkRectangle *visible_rect)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	if (!visible_rect)
		return;
	GtkTextViewPrivate *priv = tv_priv(text_view);
	visible_rect->x = (int)priv->xoffset;
	visible_rect->y = (int)priv->yoffset;
	visible_rect->width = gtk_widget_get_width(GTK_WIDGET(text_view));
	visible_rect->height = gtk_widget_get_height(GTK_WIDGET(text_view));
}

void gtk_text_view_get_visible_offset(GtkTextView *text_view, double *x_offset, double *y_offset)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (x_offset)
		*x_offset = priv->xoffset;
	if (y_offset)
		*y_offset = priv->yoffset;
}

void gtk_text_view_reset_cursor_blink(GtkTextView *text_view)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	gtk_widget_queue_draw(GTK_WIDGET(text_view));
}

void gtk_text_view_get_cursor_locations(GtkTextView *text_view, const GtkTextIter *iter,
					GdkRectangle *strong, GdkRectangle *weak)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	GdkRectangle loc = { 0, 0, 2, dtk_widget_text_line_height(GTK_WIDGET(text_view)) };
	int offset = 0;
	if (priv->buffer) {
		if (iter) {
			offset = gtk_text_iter_get_offset(iter);
		} else {
			GtkTextIter ins;
			gtk_text_buffer_get_iter_at_mark(priv->buffer, &ins,
							 gtk_text_buffer_get_insert(priv->buffer));
			offset = gtk_text_iter_get_offset(&ins);
		}
	}
	GPtrArray *lines = tv_build_lines(text_view, tv_visible_content_width(text_view));
	int index = 0, in_line = 0;
	tv_content_line_at_offset(lines, offset, &index, &in_line);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(text_view));
	int pl = css ? css->padding_left : 0;
	int pt = css ? css->padding_top : 0;
	if (index >= 0 && (guint)index < lines->len) {
		DtkDisplayLine *line = g_ptr_array_index(lines, index);
		loc.x = pl + priv->left_margin + tv_prefix_width(GTK_WIDGET(text_view), line->text, in_line);
		loc.y = pt + priv->top_margin + index * tv_line_height(GTK_WIDGET(text_view), priv) +
			priv->pixels_above_lines;
		loc.height = dtk_widget_text_line_height(GTK_WIDGET(text_view));
	}
	g_ptr_array_free(lines, TRUE);
	if (strong)
		*strong = loc;
	if (weak)
		*weak = loc;
}

void gtk_text_view_get_iter_location(GtkTextView *text_view, const GtkTextIter *iter,
				     GdkRectangle *location)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	if (!location)
		return;
	gtk_text_view_get_cursor_locations(text_view, iter, location, NULL);
	int w = 0;
	dtk_widget_measure_text(GTK_WIDGET(text_view), "0", &w, NULL);
	if (w <= 0)
		w = 8;
	if (iter) {
		GtkTextBuffer *buffer = gtk_text_iter_get_buffer(iter);
		if (buffer) {
			GtkTextIter next = *iter;
			if (gtk_text_iter_forward_char(&next))
				(void)next;
		}
	}
	location->width = w;
}

gboolean gtk_text_view_get_iter_at_location(GtkTextView *text_view, GtkTextIter *iter, int x, int y)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	return gtk_text_view_get_iter_at_position(text_view, iter, NULL, x, y);
}

gboolean gtk_text_view_get_iter_at_position(GtkTextView *text_view, GtkTextIter *iter,
					    int *trailing, int x, int y)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), FALSE);
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (!priv->buffer || !iter)
		return FALSE;
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(text_view));
	int pl = css ? css->padding_left : 0;
	int pt = css ? css->padding_top : 0;
	GPtrArray *lines = tv_build_lines(text_view, tv_visible_content_width(text_view));
	int line_h = tv_line_height(GTK_WIDGET(text_view), priv);
	int line_index = y - pt - priv->top_margin - priv->pixels_above_lines;
	line_index = line_index >= 0 ? line_index / line_h : 0;
	if ((guint)line_index >= lines->len)
		line_index = (int)lines->len - 1;
	int target_offset = 0;
	if (line_index >= 0 && (guint)line_index < lines->len) {
		DtkDisplayLine *line = g_ptr_array_index(lines, line_index);
		int bx = x - pl - priv->left_margin;
		int col = 0, best = 0x7fffffff;
		for (int c = 0; c <= line->n_chars; c++) {
			int w = tv_prefix_width(GTK_WIDGET(text_view), line->text, c);
			int d = abs(w - bx);
			if (d < best) {
				best = d;
				col = c;
			}
		}
		target_offset = line->start_char + col;
	}
	g_ptr_array_free(lines, TRUE);
	gtk_text_buffer_get_iter_at_offset(priv->buffer, iter, target_offset);
	if (trailing)
		*trailing = 0;
	return TRUE;
}

void gtk_text_view_get_line_yrange(GtkTextView *text_view, const GtkTextIter *iter, int *y,
				   int *height)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	int line_h = tv_line_height(GTK_WIDGET(text_view), priv);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(text_view));
	int pt = css ? css->padding_top : 0;
	int offset = iter ? gtk_text_iter_get_offset(iter) : 0;
	int ly = pt + tv_line_y_for_offset(text_view, offset, NULL);
	if (y)
		*y = ly;
	if (height)
		*height = line_h;
}

void gtk_text_view_get_line_at_y(GtkTextView *text_view, GtkTextIter *target_iter, int y,
				 int *line_top)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	if (!priv->buffer || !target_iter)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(text_view));
	int pt = css ? css->padding_top : 0;
	int line_h = tv_line_height(GTK_WIDGET(text_view), priv);
	GPtrArray *lines = tv_build_lines(text_view, tv_visible_content_width(text_view));
	int index = y - pt - priv->top_margin;
	index = index >= 0 ? index / line_h : 0;
	if ((guint)index >= lines->len)
		index = (int)lines->len - 1;
	if (index < 0) {
		index = 0;
		gtk_text_buffer_get_start_iter(priv->buffer, target_iter);
	} else if ((guint)index < lines->len) {
		DtkDisplayLine *line = g_ptr_array_index(lines, index);
		gtk_text_buffer_get_iter_at_offset(priv->buffer, target_iter, line->start_char);
	} else {
		gtk_text_buffer_get_end_iter(priv->buffer, target_iter);
	}
	if (line_top)
		*line_top = pt + priv->top_margin + index * line_h;
	g_ptr_array_free(lines, TRUE);
}

void gtk_text_view_buffer_to_window_coords(GtkTextView *text_view, GtkTextWindowType win, int buffer_x,
					   int buffer_y, int *window_x, int *window_y)
{
	(void)win;
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(text_view));
	int pl = css ? css->padding_left : 0;
	int pt = css ? css->padding_top : 0;
	if (window_x)
		*window_x = buffer_x - (int)priv->xoffset + pl + priv->left_margin;
	if (window_y)
		*window_y = buffer_y - (int)priv->yoffset + pt + priv->top_margin;
}

void gtk_text_view_window_to_buffer_coords(GtkTextView *text_view, GtkTextWindowType win,
					   int window_x, int window_y, int *buffer_x,
					   int *buffer_y)
{
	(void)win;
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	GtkTextViewPrivate *priv = tv_priv(text_view);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(text_view));
	int pl = css ? css->padding_left : 0;
	int pt = css ? css->padding_top : 0;
	if (buffer_x)
		*buffer_x = window_x + (int)priv->xoffset - pl - priv->left_margin;
	if (buffer_y)
		*buffer_y = window_y + (int)priv->yoffset - pt - priv->top_margin;
}

void gtk_text_view_set_extra_menu(GtkTextView *text_view, void *menu)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	tv_priv(text_view)->extra_menu = menu;
}

void *gtk_text_view_get_extra_menu(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), NULL);
	return tv_priv(text_view)->extra_menu;
}

GtkAdjustment *gtk_text_view_get_hadjustment(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), NULL);
	return tv_priv(text_view)->hadjustment;
}

void gtk_text_view_set_hadjustment(GtkTextView *text_view, GtkAdjustment *hadjustment)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	g_object_set(text_view, "hadjustment", hadjustment, NULL);
}

GtkAdjustment *gtk_text_view_get_vadjustment(GtkTextView *text_view)
{
	g_return_val_if_fail(GTK_IS_TEXT_VIEW(text_view), NULL);
	return tv_priv(text_view)->vadjustment;
}

void gtk_text_view_set_vadjustment(GtkTextView *text_view, GtkAdjustment *vadjustment)
{
	g_return_if_fail(GTK_IS_TEXT_VIEW(text_view));
	g_object_set(text_view, "vadjustment", vadjustment, NULL);
}
