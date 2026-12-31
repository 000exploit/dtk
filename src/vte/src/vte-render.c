/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Terminal metrics, color resolution and cell-grid snapshot rendering.
 *
 * Rendering uses only public DTK GtkSnapshot APIs: solid color nodes for
 * cell backgrounds/cursor/underlines and dtk_snapshot_append_text_styled()
 * for glyphs from the embedded Adwaita Mono face. Cell metrics are derived
 * from dtk_text_measure_styled() so the grid follows the selected font size.
 */
#include "vte-private.h"
#include "dtk-profiler.h"

#include <math.h>
#include <string.h>

DTK_PROFILER_COUNTER_DECL(dtk_vte_render_frames_counter);
DTK_PROFILER_COUNTER_DECL(dtk_vte_render_cells_counter);

static void rgb_set(GdkRGBA *c, guint8 r, guint8 g, guint8 b)
{
	c->red = r / 255.0f;
	c->green = g / 255.0f;
	c->blue = b / 255.0f;
	c->alpha = 1.0f;
}

static gboolean rgba_equal(const GdkRGBA *a, const GdkRGBA *b)
{
	return a->red == b->red && a->green == b->green && a->blue == b->blue &&
	       a->alpha == b->alpha;
}

static gboolean vterm_color_equal(const VTermColor *a, const VTermColor *b)
{
	if (a->type != b->type)
		return FALSE;
	if (VTERM_COLOR_IS_INDEXED(a))
		return a->indexed.idx == b->indexed.idx;
	return a->rgb.red == b->rgb.red && a->rgb.green == b->rgb.green &&
	       a->rgb.blue == b->rgb.blue;
}

void vte_priv_fill_default_palette(GdkRGBA palette[16])
{
	static const guint8 colors[16][3] = {
		{ 0x00, 0x00, 0x00 }, { 0xcd, 0x31, 0x31 }, { 0x0d, 0xbc, 0x79 },
		{ 0xe5, 0xe5, 0x10 }, { 0x24, 0x72, 0xc8 }, { 0xbc, 0x3f, 0xbc },
		{ 0x11, 0xa8, 0xcd }, { 0xe5, 0xe5, 0xe5 }, { 0x66, 0x66, 0x66 },
		{ 0xf1, 0x4c, 0x4c }, { 0x23, 0xd1, 0x8b }, { 0xf5, 0xf5, 0x43 },
		{ 0x3b, 0x8e, 0xea }, { 0xd6, 0x70, 0xd6 }, { 0x29, 0xb8, 0xdb },
		{ 0xff, 0xff, 0xff },
	};
	for (int i = 0; i < 16; i++)
		rgb_set(&palette[i], colors[i][0], colors[i][1], colors[i][2]);
}

static void init_palette_256(GdkRGBA palette[256])
{
	vte_priv_fill_default_palette(palette);
	for (int i = 16; i < 232; i++) {
		int n = i - 16;
		int r = n / 36;
		int g = (n / 6) % 6;
		int b = n % 6;
		static const guint8 levels[6] = { 0, 95, 135, 175, 215, 255 };
		rgb_set(&palette[i], levels[r], levels[g], levels[b]);
	}
	for (int i = 232; i < 256; i++) {
		guint8 v = (guint8)(8 + (i - 232) * 10);
		rgb_set(&palette[i], v, v, v);
	}
}

static const char *vte_effective_font_family(const VteTerminalPrivate *p)
{
	if (p->font_family && *p->font_family)
		return p->font_family;
	if (p->font_desc_family && *p->font_desc_family)
		return p->font_desc_family;
	return NULL;
}

static int vte_effective_font_size(const VteTerminalPrivate *p)
{
	if (p->font_desc_size_px > 0)
		return p->font_desc_size_px;
	return p->font_size > 0 ? p->font_size : 16;
}

static int measure_font_advance(const char *sample, int font_size, const char *family)
{
	int w = 0;
	dtk_text_measure_styled_family(font_size, 400, FALSE, TRUE, family, sample,
				       -1, &w, NULL);
	return w;
}

void vte_priv_update_font_metrics(VteTerminalPrivate *p)
{
	int size = vte_effective_font_size(p);
	const char *family = vte_effective_font_family(p);
	/* Adwaita Mono has uniform advances; take the widest of a few
	 * representative cell glyphs so full-width/box cells stay aligned. */
	int adv = measure_font_advance("M", size, family);
	int w = measure_font_advance("W", size, family);
	if (w > adv)
		adv = w;
	w = measure_font_advance("\xe2\x94\x80", size, family); /* U+2500 box drawing */
	if (w > adv)
		adv = w;
	int line_h = 0;
	dtk_text_measure_styled_family(size, 400, FALSE, TRUE, family, "", -1, NULL,
				       &line_h);
	if (adv < 4)
		adv = size / 2 > 4 ? size / 2 : 4;
	if (line_h < 6)
		line_h = size;
	p->base_advance = adv;
	p->base_cell_w = adv;
	p->base_cell_h = line_h;
}

void vte_priv_init_metrics_and_colors(VteTerminalPrivate *p)
{
	p->font_size = 16;
	p->base_cell_w = 10;
	p->base_cell_h = 21;
	p->base_advance = 10;
	p->run_batch = FALSE;
	p->font_scale = 1.0;
	p->cell_width_scale = 1.0;
	p->cell_height_scale = 1.0;
	p->padding = 0;
	p->cell_w = 10;
	p->cell_h = 21;
	vte_priv_update_font_metrics(p);
	vte_priv_recompute_metrics(p);

	rgb_set(&p->fg, 0xff, 0xff, 0xff);
	rgb_set(&p->bg, 0x00, 0x00, 0x00);
	rgb_set(&p->bold_color, 0xff, 0xff, 0xff);
	rgb_set(&p->cursor_color, 0xff, 0xff, 0xff);
	rgb_set(&p->cursor_fg, 0x00, 0x00, 0x00);
	rgb_set(&p->highlight_bg, 0x34, 0x65, 0xa4);
	rgb_set(&p->highlight_fg, 0xff, 0xff, 0xff);
	p->opt_bold.has_color = FALSE;
	p->opt_cursor.has_color = FALSE;
	p->opt_cursor_fg.has_color = FALSE;
	p->opt_highlight_bg.has_color = FALSE;
	p->opt_highlight_fg.has_color = FALSE;
	p->palette_count = 256;
	init_palette_256(p->palette);
}

void vte_priv_recompute_metrics(VteTerminalPrivate *p)
{
	int cw = (int)lround(p->base_cell_w * p->font_scale * p->cell_width_scale);
	int ch = (int)lround(p->base_cell_h * p->font_scale * p->cell_height_scale);
	if (cw < 4)
		cw = 4;
	if (ch < 6)
		ch = 6;
	if (cw > 256)
		cw = 256;
	if (ch > 256)
		ch = 256;
	p->cell_w = cw;
	p->cell_h = ch;
	/* Monospace advances scale with the cell width, so runs stay aligned
	 * at any zoom/cell-width-scale as long as the unscaled advance filled
	 * the unscaled cell. */
	p->run_batch = (p->base_advance == p->base_cell_w);
}

void vte_priv_resolve_color(const VteTerminalPrivate *p, const VTermColor *col,
			    gboolean foreground, gboolean bold, GdkRGBA *out)
{
	if (VTERM_COLOR_IS_INDEXED(col)) {
		unsigned idx = col->indexed.idx;
		if (foreground && bold && p->bold_is_bright && idx < 8)
			idx += 8;
		if (idx < 256)
			*out = p->palette[idx];
		else
			*out = foreground ? p->fg : p->bg;
		return;
	}
	if (foreground && VTERM_COLOR_IS_DEFAULT_FG(col)) {
		*out = (bold && p->opt_bold.has_color) ? p->opt_bold.color : p->fg;
		return;
	}
	if (!foreground && VTERM_COLOR_IS_DEFAULT_BG(col)) {
		*out = p->bg;
		return;
	}
	/* Plain RGB (VTERM_COLOR_RGB has bit 0 clear). */
	rgb_set(out, col->rgb.red, col->rgb.green, col->rgb.blue);
}

void vte_priv_cell_colors(const VteTerminalPrivate *p, const VTermScreenCell *cell,
			  gboolean selected, GdkRGBA *fg, GdkRGBA *bg)
{
	GdkRGBA f, b;
	vte_priv_resolve_color(p, &cell->fg, TRUE, cell->attrs.bold, &f);
	vte_priv_resolve_color(p, &cell->bg, FALSE, FALSE, &b);
	if (p->opt_bold.has_color && cell->attrs.bold)
		f = p->opt_bold.color;
	if (cell->attrs.reverse) {
		GdkRGBA t = f;
		f = b;
		b = t;
	}
	if (cell->attrs.conceal)
		f = b;
	if (selected) {
		b = p->opt_highlight_bg.has_color ? p->opt_highlight_bg.color : p->highlight_bg;
		f = p->opt_highlight_fg.has_color ? p->opt_highlight_fg.color : p->highlight_fg;
	}
	*fg = f;
	*bg = b;
}

static void append_utf8(char *buf, gsize *len, gunichar c)
{
	if (c == 0 || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
		c = '?';
	if (c < 0x80) {
		buf[(*len)++] = (char)c;
	} else if (c < 0x800) {
		buf[(*len)++] = (char)(0xc0 | (c >> 6));
		buf[(*len)++] = (char)(0x80 | (c & 0x3f));
	} else if (c < 0x10000) {
		buf[(*len)++] = (char)(0xe0 | (c >> 12));
		buf[(*len)++] = (char)(0x80 | ((c >> 6) & 0x3f));
		buf[(*len)++] = (char)(0x80 | (c & 0x3f));
	} else {
		buf[(*len)++] = (char)(0xf0 | (c >> 18));
		buf[(*len)++] = (char)(0x80 | ((c >> 12) & 0x3f));
		buf[(*len)++] = (char)(0x80 | ((c >> 6) & 0x3f));
		buf[(*len)++] = (char)(0x80 | (c & 0x3f));
	}
	buf[*len] = '\0';
}

static void append_rect(GtkSnapshot *snapshot, const GdkRGBA *color, float x, float y,
			float w, float h)
{
	if (w <= 0 || h <= 0)
		return;
	graphene_rect_t r = GRAPHENE_RECT_INIT(x, y, w, h);
	gtk_snapshot_append_color(snapshot, color, &r);
}

static void append_glyph_run(GtkSnapshot *snapshot, const VteTerminalPrivate *p,
			     const char *text, gsize len, const GdkRGBA *fg,
			     float x, float y, gboolean bold, gboolean italic)
{
	if (len == 0)
		return;
	int weight = bold && p->allow_bold ? 700 : 400;
	int size = vte_effective_font_size(p);
	const char *family = vte_effective_font_family(p);
	float sx = p->base_cell_w > 0 ? (float)p->cell_w / (float)p->base_cell_w : 1.0f;
	float sy = p->base_cell_h > 0 ? (float)p->cell_h / (float)p->base_cell_h : 1.0f;
	if (sx == 1.0f && sy == 1.0f)
		dtk_snapshot_append_text_styled_family(snapshot, text, fg, x, y,
						       size, weight, italic, TRUE, family);
	else
		dtk_snapshot_append_text_styled_family_scaled(snapshot, text, fg, x, y,
							      size, weight, italic,
							      TRUE, family, sx, sy);
}

static gboolean cursor_blinking_active(const VteTerminalPrivate *p)
{
	if (p->cursor_blink_mode == VTE_CURSOR_BLINK_OFF)
		return FALSE;
	if (p->cursor_blink_mode == VTE_CURSOR_BLINK_ON)
		return p->vt_cursor_blink || TRUE;
	if (p->cursor_blink_mode == VTE_CURSOR_BLINK_SYSTEM)
		return FALSE; /* deterministic default: no desktop settings */
	return FALSE;
}

static gboolean text_blink_visible(const VteTerminalPrivate *p, GtkWidget *widget,
				   const VTermScreenCell *cell)
{
	if (!cell->attrs.blink)
		return TRUE;
	gboolean focused = gtk_widget_has_focus(widget);
	switch (p->text_blink_mode) {
	case VTE_TEXT_BLINK_NEVER:
		return TRUE;
	case VTE_TEXT_BLINK_FOCUSED:
		return !focused ? TRUE : p->blink_phase;
	case VTE_TEXT_BLINK_UNFOCUSED:
		return focused ? TRUE : p->blink_phase;
	case VTE_TEXT_BLINK_ALWAYS:
	default:
		return p->blink_phase;
	}
}

static gboolean cell_selected(const VteTerminalPrivate *p, long row, long col)
{
	if (!p->has_sel)
		return FALSE;
	long sr = p->sel_start_row, sc = p->sel_start_col;
	long er = p->sel_end_row, ec = p->sel_end_col;
	if (row < sr || row > er)
		return FALSE;
	if (p->sel_block)
		return col >= sc && col <= ec;
	if (sr == er)
		return col >= sc && col <= ec;
	if (row == sr)
		return col >= sc;
	if (row == er)
		return col <= ec;
	return TRUE;
}

static gboolean cell_in_hover_match(const VteTerminalPrivate *p, long row, long col)
{
	if (!p || p->hover_match_start_row < 0)
		return FALSE;
	if (row < p->hover_match_start_row || row > p->hover_match_end_row)
		return FALSE;
	if (row == p->hover_match_start_row && col < p->hover_match_start_col)
		return FALSE;
	if (row == p->hover_match_end_row && col > p->hover_match_end_col)
		return FALSE;
	return TRUE;
}

static void draw_cell_glyph(GtkSnapshot *snapshot, const VteTerminalPrivate *p,
			    const VTermScreenCell *cell, const GdkRGBA *fg, float x,
			    float y, gboolean allow_bold, gboolean text_visible)
{
	if (!text_visible)
		return;
	gunichar c = cell->chars[0];
	if (c == 0 || c == 0xffffffffU)
		return;
	char buf[8];
	gsize len = 0;
	append_utf8(buf, &len, c);
	/* Combining characters: only the base glyph is rendered. */
	append_glyph_run(snapshot, p, buf, len, fg, x, y,
			 allow_bold && cell->attrs.bold, cell->attrs.italic);
}

void vte_priv_snapshot(VteTerminal *terminal, GtkSnapshot *snapshot)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	int width = gtk_widget_get_width(GTK_WIDGET(terminal));
	int height = gtk_widget_get_height(GTK_WIDGET(terminal));
	if (width <= 0 || height <= 0 || p->disposed)
		return;
	DTK_PROFILER_COUNTER_ENSURE(dtk_vte_render_frames_counter, "VTE", "render_frames",
				    "cumulative VTE snapshot renders");
	DTK_PROFILER_COUNTER_ENSURE(dtk_vte_render_cells_counter, "VTE", "render_cells",
				    "cumulative VTE rendered grid cells");
	DTK_PROFILER_COUNTER_ADD(dtk_vte_render_frames_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_vte_render_cells_counter,
				 (int64_t)p->cols * (int64_t)p->rows);
	DTK_PROFILER_SCOPE_DECL(render_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(render_scope, "VTE", "render",
				  "cols=%d rows=%d size=%dx%d",
				  p->cols, p->rows, width, height);

	int grid_w = p->cols * p->cell_w;
	int grid_h = p->rows * p->cell_h;
	int inner_w = width - 2 * p->padding;
	int inner_h = height - 2 * p->padding;
	/* When the cell grid covers the whole widget, each cell-row background
	 * run paints every pixel; skip the redundant full-surface fill. */
	gboolean dense_bg = p->clear_background && inner_w > 0 && inner_h > 0 &&
			    grid_w >= inner_w && grid_h >= inner_h;

	/* Background fill for padding/letterboxed areas. */
	if (p->clear_background && !dense_bg) {
		GdkRGBA bg = p->bg;
		append_rect(snapshot, &bg, 0.0f, 0.0f, (float)width, (float)height);
	}
	int ox = p->padding, oy = p->padding;
	if (inner_w > grid_w) {
		int slack = inner_w - grid_w;
		if (p->xalign == VTE_ALIGN_CENTER)
			ox += slack / 2;
		else if (p->xalign == VTE_ALIGN_END)
			ox += slack;
	}
	if (inner_h > grid_h) {
		int slack = inner_h - grid_h;
		if (p->yalign == VTE_ALIGN_CENTER)
			oy += slack / 2;
		else if (p->yalign == VTE_ALIGN_END)
			ox += 0, oy += slack;
	}
	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)p->padding, (float)p->padding,
						  (float)(inner_w > 0 ? inner_w : 0),
						  (float)(inner_h > 0 ? inner_h : 0));
	gtk_snapshot_push_clip(snapshot, &clip);

	VTermPos curpos = { 0, 0 };
	if (p->state)
		vterm_state_get_cursorpos(p->state, &curpos);
	gboolean cursor_enabled = p->cursor_visible && p->scroll_offset == 0;
	if (cursor_enabled && cursor_blinking_active(p) && !p->blink_phase)
		cursor_enabled = FALSE;

	GdkRGBA cursor_color =
		p->opt_cursor.has_color ? p->opt_cursor.color : p->cursor_color;
	GdkRGBA cursor_fg = p->opt_cursor_fg.has_color ? p->opt_cursor_fg.color : p->cursor_fg;

	/* Pre-resolve cursor shape: DECSCUSR may override. */
	VteCursorShape shape = p->cursor_shape;
	if (p->vt_cursor_shape_set) {
		if (p->vt_cursor_shape == VTERM_PROP_CURSORSHAPE_UNDERLINE)
			shape = VTE_CURSOR_SHAPE_UNDERLINE;
		else if (p->vt_cursor_shape == VTERM_PROP_CURSORSHAPE_BAR_LEFT)
			shape = VTE_CURSOR_SHAPE_IBEAM;
		else if (p->vt_cursor_shape == VTERM_PROP_CURSORSHAPE_BLOCK)
			shape = VTE_CURSOR_SHAPE_BLOCK;
	}

	/* Ensure scratch buffers for batched runs and cached row cells. */
	gsize need = (gsize)p->cols * 4 + 8;
	if (p->row_buf_cap < need) {
		g_free(p->row_buf);
		p->row_buf = g_malloc(need);
		p->row_buf_cap = need;
	}
	if (p->row_cells_cap < (guint)p->cols) {
		g_free(p->row_cells);
		p->row_cells = g_new(VTermScreenCell, (gsize)p->cols);
		p->row_cells_cap = (guint)p->cols;
	}
	if (p->row_style_cap < (guint)p->cols) {
		g_free(p->row_fg);
		g_free(p->row_bg);
		g_free(p->row_flags);
		p->row_fg = g_new(GdkRGBA, (gsize)p->cols);
		p->row_bg = g_new(GdkRGBA, (gsize)p->cols);
		p->row_flags = g_new(guint8, (gsize)p->cols);
		p->row_style_cap = (guint)p->cols;
	}

	long base_crow = (long)p->history_len - p->scroll_offset;

	for (int r = 0; r < p->rows; r++) {
		long crow = base_crow + r;
		float y = (float)(oy + r * p->cell_h);

		/* Pass 1: cache row cells, resolve styles and paint batched
		 * background runs. Pass 2 reuses the resolved colors. */
		vte_priv_get_row(p, crow, p->row_cells);

		int bg_run_start = -1;
		int bg_run_cells = 0;
		GdkRGBA bg_run_color = { 0, 0, 0, 0 };
		gboolean style_valid = FALSE;
		VTermColor style_fg_col = { 0 }, style_bg_col = { 0 };
		gboolean style_bold = FALSE, style_reverse = FALSE, style_conceal = FALSE;
		gboolean style_selected = FALSE;
		GdkRGBA style_fg = { 0 }, style_bg = { 0 };
		for (int c = 0; c < p->cols; c++) {
			VTermScreenCell *cell = &p->row_cells[c];
			gunichar ch = cell->chars[0];
			gboolean continuation = (ch == 0xffffffffU);
			int cw = cell->width >= 2 ? 2 : 1;
			gboolean selected = cell_selected(p, crow, c);
			GdkRGBA fg, bg;
			gboolean same_style = style_valid &&
				style_selected == selected &&
				style_bold == (cell->attrs.bold != 0) &&
				style_reverse == (cell->attrs.reverse != 0) &&
				style_conceal == (cell->attrs.conceal != 0) &&
				vterm_color_equal(&style_fg_col, &cell->fg) &&
				vterm_color_equal(&style_bg_col, &cell->bg);
			if (same_style) {
				fg = style_fg;
				bg = style_bg;
			} else {
				vte_priv_cell_colors(p, cell, selected, &fg, &bg);
				style_valid = TRUE;
				style_selected = selected;
				style_bold = cell->attrs.bold != 0;
				style_reverse = cell->attrs.reverse != 0;
				style_conceal = cell->attrs.conceal != 0;
				style_fg_col = cell->fg;
				style_bg_col = cell->bg;
				style_fg = fg;
				style_bg = bg;
			}
			gboolean is_cursor = cursor_enabled && c == curpos.col && r == curpos.row;
			p->row_fg[c] = fg;
			if (is_cursor && shape == VTE_CURSOR_SHAPE_BLOCK)
				bg = cursor_color;
			gboolean paint_bg = dense_bg ? TRUE :
				(p->clear_background ? !rgba_equal(&bg, &p->bg) : TRUE);
			if (is_cursor && shape == VTE_CURSOR_SHAPE_BLOCK)
				paint_bg = TRUE;
			p->row_bg[c] = bg;
			p->row_flags[c] = (is_cursor ? 2 : 0) |
					  ((is_cursor && shape == VTE_CURSOR_SHAPE_BLOCK) ? 1 : 0);
			int span = continuation ? 1 : cw;
			if (!paint_bg) {
				if (bg_run_start >= 0) {
					append_rect(snapshot, &bg_run_color,
						    (float)(ox + bg_run_start * p->cell_w), y,
						    (float)(bg_run_cells * p->cell_w),
						    (float)p->cell_h);
				}
				bg_run_start = -1;
				bg_run_cells = 0;
			} else if (bg_run_start >= 0 && rgba_equal(&bg, &bg_run_color)) {
				bg_run_cells += span;
			} else {
				if (bg_run_start >= 0) {
					append_rect(snapshot, &bg_run_color,
						    (float)(ox + bg_run_start * p->cell_w), y,
						    (float)(bg_run_cells * p->cell_w),
						    (float)p->cell_h);
				}
				bg_run_start = c;
				bg_run_cells = span;
				bg_run_color = bg;
			}
			if (!continuation && cw == 2) {
				c++; /* wide cell covers continuation column */
				if (bg_run_start >= 0 && paint_bg && c + 1 < p->cols) {
					/* continuation column already counted in span=2 */
				}
			}
		}
		if (bg_run_start >= 0) {
			append_rect(snapshot, &bg_run_color,
				    (float)(ox + bg_run_start * p->cell_w), y,
				    (float)(bg_run_cells * p->cell_w), (float)p->cell_h);
		}

		/* Pass 2: glyph runs, decorations and cursor shapes. */
		gsize run_len = 0;
		int run_start_col = -1;
		GdkRGBA run_fg = { 0, 0, 0, 0 };
		gboolean run_bold = FALSE;
		gboolean run_italic = FALSE;
		gboolean run_active = FALSE;

#define FLUSH_RUN()                                                              \
		do {                                                                     \
			if (run_active && run_len > 0) {                                 \
				float rx = (float)(ox + run_start_col * p->cell_w);      \
				append_glyph_run(snapshot, p, p->row_buf, run_len, &run_fg, \
						 rx, y, run_bold && p->allow_bold, run_italic); \
			}                                                                \
			run_len = 0;                                                     \
			run_start_col = -1;                                              \
			run_active = FALSE;                                              \
		} while (0)

		for (int c = 0; c < p->cols; c++) {
			VTermScreenCell *cell = &p->row_cells[c];
			float x = (float)(ox + c * p->cell_w);
			gunichar ch = cell->chars[0];
			gboolean continuation = (ch == 0xffffffffU);
			int cw = cell->width >= 2 ? 2 : 1;
			if (continuation)
				cw = 1;

			GdkRGBA fg = p->row_fg[c];
			GdkRGBA draw_fg = fg;
			if (p->row_flags[c] & 1)
				draw_fg = cursor_fg;

			gboolean tvis = !cell->attrs.blink ||
					text_blink_visible(p, GTK_WIDGET(terminal), cell);
			if (!continuation && ch != 0 && tvis) {
				if (p->run_batch && cw == 1) {
					if (run_active &&
					    (!rgba_equal(&run_fg, &draw_fg) ||
					     run_bold != (p->allow_bold && cell->attrs.bold) ||
					     run_italic != (cell->attrs.italic != 0))) {
						FLUSH_RUN();
					}
					if (!run_active) {
						run_active = TRUE;
						run_start_col = c;
						run_fg = draw_fg;
						run_bold = p->allow_bold && cell->attrs.bold;
						run_italic = cell->attrs.italic != 0;
						run_len = 0;
					}
					if (run_len + 8 < p->row_buf_cap) {
						if (ch < 0x80) {
							p->row_buf[run_len++] = (char)ch;
							p->row_buf[run_len] = '\0';
						} else {
							append_utf8(p->row_buf, &run_len, ch);
						}
					}
				} else {
					FLUSH_RUN();
					draw_cell_glyph(snapshot, p, cell, &draw_fg, x, y,
							p->allow_bold, TRUE);
				}
			} else if (p->run_batch && cw == 1 && run_active) {
				if (!continuation && (ch == 0 || !tvis) &&
				    rgba_equal(&run_fg, &draw_fg) &&
				    run_bold == (p->allow_bold && cell->attrs.bold) &&
				    run_italic == (cell->attrs.italic != 0)) {
					if (run_len + 8 < p->row_buf_cap) {
						p->row_buf[run_len++] = ' ';
						p->row_buf[run_len] = '\0';
					}
				} else {
					FLUSH_RUN();
				}
			}

			if (!continuation && tvis &&
			    (cell->attrs.underline || cell_in_hover_match(p, crow, c))) {
				FLUSH_RUN();
				int uy = oy + r * p->cell_h + p->cell_h - 2;
				append_rect(snapshot, &draw_fg, x, (float)uy,
					    (float)(p->cell_w * cw), 1.0f);
				if (cell->attrs.underline >= 2)
					append_rect(snapshot, &draw_fg, x, (float)(uy + 1),
						    (float)(p->cell_w * cw), 1.0f);
			}
			if (!continuation && cell->attrs.strike && tvis) {
				FLUSH_RUN();
				int sy = oy + r * p->cell_h + p->cell_h / 2;
				append_rect(snapshot, &draw_fg, x, (float)sy,
					    (float)(p->cell_w * cw), 1.0f);
			}

			if ((p->row_flags[c] & 2) && shape != VTE_CURSOR_SHAPE_BLOCK) {
				FLUSH_RUN();
				if (shape == VTE_CURSOR_SHAPE_UNDERLINE) {
					append_rect(snapshot, &cursor_color, x,
						    y + (float)p->cell_h - 2.0f,
						    (float)p->cell_w, 2.0f);
				} else { /* IBEAM */
					append_rect(snapshot, &cursor_color, x, y, 2.0f,
						    (float)p->cell_h);
				}
			}

			if (cw == 2) {
				FLUSH_RUN();
				c++;
			}
		}
		FLUSH_RUN();
#undef FLUSH_RUN
	}

	vte_priv_sixel_snapshot(p, snapshot, ox, oy);
	gtk_snapshot_pop(snapshot);
	DTK_PROFILER_SCOPE_END(render_scope);
}
