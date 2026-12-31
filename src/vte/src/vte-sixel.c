/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional Sixel (DECSIXEL) image support for DTK VTE.
 *
 * This is a DTK extension beyond upstream libvte 0.84 (whose Sixel API is a
 * stub and never advertises feature 4). It is disabled by default like
 * upstream; enable with vte_terminal_set_enable_sixel(term, TRUE) or the
 * DTK_VTE_ENABLE_SIXEL=1 environment variable.
 *
 * Implementation subset: DCS q scanning across feed chunks, raster
 * attributes ("), color registers (#, RGB and HLS definitions), repeat (!),
 * graphics CR ($), graphics LF (-), sixel data (?..~), transparent pixels
 * and palette/color selection. Images are stored in combined-buffer
 * coordinates, render as a texture overlay at the cell grid, clip/scroll with
 * the terminal, follow the alt screen, and clear on reset/full clear.
 * Limits: 256 color registers, max 4096 px per dimension, max 4 MiPix per
 * image, max 16 retained images / 8 MiPix total (oldest dropped).
 */
#include "vte-private.h"

#include <string.h>

#define VTE_SIXEL_MAX_DIM 4096
#define VTE_SIXEL_MAX_PIXELS (4u * 1024u * 1024u)
#define VTE_SIXEL_MAX_IMAGES 16
#define VTE_SIXEL_TOTAL_PIXELS (8u * 1024u * 1024u)
#define VTE_SIXEL_MAX_PALETTE 256
#define VTE_SIXEL_MAX_DCS (2u * 1024u * 1024u)

typedef struct {
	long anchor_row;
	int col;
	int width;
	int height;
	gboolean alt_screen;
	GdkTexture *texture;
} VteSixelImage;

typedef struct {
	guint8 r, g, b, a;
} SixelColor;

typedef struct {
	guint8 *pixels; /* RGBA straight, cap_w * cap_h */
	int cap_w;
	int cap_h;
	int drawn_w;
	int drawn_h;
	int declared_w;
	int declared_h;
	int cur_x;
	int cur_y;
	int cur_color;
	SixelColor palette[VTE_SIXEL_MAX_PALETTE];
	gboolean aborted;
} SixelCanvas;

static void sixel_image_free(gpointer data)
{
	VteSixelImage *img = data;
	if (!img)
		return;
	if (img->texture)
		g_object_unref(img->texture);
	g_free(img);
}

static gsize sixel_total_pixels(VteTerminalPrivate *p)
{
	gsize total = 0;
	if (!p->sixel_images)
		return 0;
	for (guint i = 0; i < p->sixel_images->len; i++) {
		VteSixelImage *img = g_ptr_array_index(p->sixel_images, i);
		total += (gsize)img->width * (gsize)img->height;
	}
	return total;
}

void vte_priv_sixel_init(VteTerminalPrivate *p)
{
	p->sixel_images = g_ptr_array_new_with_free_func(sixel_image_free);
	p->sixel_dcs = g_string_new(NULL);
	p->sixel_scan_state = 0;
}

void vte_priv_sixel_free(VteTerminalPrivate *p)
{
	if (p->sixel_images) {
		g_ptr_array_free(p->sixel_images, TRUE);
		p->sixel_images = NULL;
	}
	if (p->sixel_dcs) {
		g_string_free(p->sixel_dcs, TRUE);
		p->sixel_dcs = NULL;
	}
	p->sixel_scan_state = 0;
}

void vte_priv_sixel_clear(VteTerminalPrivate *p)
{
	if (p->sixel_images)
		g_ptr_array_set_size(p->sixel_images, 0);
	if (p->sixel_dcs)
		g_string_truncate(p->sixel_dcs, 0);
	p->sixel_scan_state = 0;
}

void vte_priv_sixel_trim(VteTerminalPrivate *p, guint drop)
{
	if (!p || !p->sixel_images || drop == 0)
		return;
	for (guint i = 0; i < p->sixel_images->len; ) {
		VteSixelImage *img = g_ptr_array_index(p->sixel_images, i);
		if (img->anchor_row < (long)drop) {
			g_ptr_array_remove_index(p->sixel_images, i);
			continue;
		}
		img->anchor_row -= (long)drop;
		i++;
	}
}

/* ------------------------------------------------------------------ */
/* Palette / canvas helpers                                            */
/* ------------------------------------------------------------------ */

static void sixel_init_palette(SixelCanvas *c)
{
	static const guint8 base[8][3] = {
		{ 0, 0, 0 }, { 0x20, 0x20, 0xdf }, { 0xdf, 0x20, 0x20 },
		{ 0x20, 0xdf, 0x20 }, { 0xdf, 0x20, 0xdf }, { 0x20, 0xdf, 0xdf },
		{ 0xdf, 0xdf, 0x20 }, { 0xdf, 0xdf, 0xdf },
	};
	for (int i = 0; i < VTE_SIXEL_MAX_PALETTE; i++) {
		if (i < 8) {
			c->palette[i].r = base[i][0];
			c->palette[i].g = base[i][1];
			c->palette[i].b = base[i][2];
		} else {
			c->palette[i].r = c->palette[i].g = c->palette[i].b = 0;
		}
		c->palette[i].a = 255;
	}
	c->cur_color = 0;
}

static void sixel_hls_to_rgb(int h, int l, int s, guint8 *r, guint8 *g, guint8 *b)
{
	/* h 0..360, l/s 0..100 */
	double hh = (double)h / 360.0;
	double ll = (double)l / 100.0;
	double ss = (double)s / 100.0;
	double rr, gg, bb;
	if (ss == 0.0) {
		rr = gg = bb = ll;
	} else {
		double q = ll < 0.5 ? ll * (1.0 + ss) : ll + ss - ll * ss;
		double p = 2.0 * ll - q;
		double t[3] = { hh + 1.0 / 3.0, hh, hh - 1.0 / 3.0 };
		double out[3];
		for (int i = 0; i < 3; i++) {
			if (t[i] < 0.0)
				t[i] += 1.0;
			if (t[i] > 1.0)
				t[i] -= 1.0;
			if (t[i] < 1.0 / 6.0)
				out[i] = p + (q - p) * 6.0 * t[i];
			else if (t[i] < 0.5)
				out[i] = q;
			else if (t[i] < 2.0 / 3.0)
				out[i] = p + (q - p) * (2.0 / 3.0 - t[i]) * 6.0;
			else
				out[i] = p;
		}
		rr = out[0];
		gg = out[1];
		bb = out[2];
	}
	*r = (guint8)(rr * 255.0 + 0.5);
	*g = (guint8)(gg * 255.0 + 0.5);
	*b = (guint8)(bb * 255.0 + 0.5);
}

/* Ensure pixels exist for [0,need_w) x [0,need_h). Grows with headroom. */
static gboolean sixel_canvas_ensure(SixelCanvas *c, int need_w, int need_h)
{
	if (c->aborted)
		return FALSE;
	if (need_w <= c->cap_w && need_h <= c->cap_h)
		return TRUE;
	if (need_w < 0)
		need_w = 0;
	if (need_h < 0)
		need_h = 0;
	if (need_w > VTE_SIXEL_MAX_DIM || need_h > VTE_SIXEL_MAX_DIM) {
		c->aborted = TRUE;
		return FALSE;
	}
	int nw = c->cap_w > 0 ? c->cap_w : 64;
	while (nw < need_w)
		nw *= 2;
	int nh = c->cap_h > 0 ? c->cap_h : 16;
	while (nh < need_h)
		nh *= 2;
	if (nw > VTE_SIXEL_MAX_DIM)
		nw = VTE_SIXEL_MAX_DIM;
	if (nh > VTE_SIXEL_MAX_DIM)
		nh = VTE_SIXEL_MAX_DIM;
	if ((guint64)nw * (guint64)nh > VTE_SIXEL_MAX_PIXELS) {
		/* Fall back to exact fit if headroom crossed the cap. */
		nw = need_w;
		nh = need_h;
		if ((guint64)nw * (guint64)nh > VTE_SIXEL_MAX_PIXELS) {
			c->aborted = TRUE;
			return FALSE;
		}
	}
	if (nw < need_w || nh < need_h) {
		c->aborted = TRUE;
		return FALSE;
	}
	guint8 *np = g_try_malloc0((gsize)nw * (gsize)nh * 4);
	if (!np) {
		c->aborted = TRUE;
		return FALSE;
	}
	if (c->pixels) {
		int copy_w = c->cap_w < nw ? c->cap_w : nw;
		for (int y = 0; y < c->cap_h && y < nh; y++)
			memcpy(np + (gsize)y * nw * 4,
			       c->pixels + (gsize)y * c->cap_w * 4,
			       (gsize)copy_w * 4);
		g_free(c->pixels);
	}
	c->pixels = np;
	c->cap_w = nw;
	c->cap_h = nh;
	return TRUE;
}

static void sixel_put_pixel(SixelCanvas *c, int x, int y)
{
	if (c->aborted || x < 0 || y < 0)
		return;
	if (x >= VTE_SIXEL_MAX_DIM || y >= VTE_SIXEL_MAX_DIM) {
		c->aborted = TRUE;
		return;
	}
	if (!sixel_canvas_ensure(c, x + 1, y + 1))
		return;
	SixelColor col = c->palette[c->cur_color & (VTE_SIXEL_MAX_PALETTE - 1)];
	guint8 *px = c->pixels + ((gsize)y * c->cap_w + (gsize)x) * 4;
	px[0] = col.r;
	px[1] = col.g;
	px[2] = col.b;
	px[3] = col.a;
	if (x + 1 > c->drawn_w)
		c->drawn_w = x + 1;
	if (y + 1 > c->drawn_h)
		c->drawn_h = y + 1;
}

/* ------------------------------------------------------------------ */
/* Parser                                                              */
/* ------------------------------------------------------------------ */

static gboolean parse_uint(const char **pp, const char *end, int *out)
{
	const char *p = *pp;
	if (p >= end || *p < '0' || *p > '9')
		return FALSE;
	long v = 0;
	while (p < end && *p >= '0' && *p <= '9') {
		v = v * 10 + (*p - '0');
		if (v > 1000000)
			v = 1000000;
		p++;
	}
	*out = (int)v;
	*pp = p;
	return TRUE;
}

static gboolean parse_param_list(const char **pp, const char *end, int *vals, int max_vals,
				 int *count)
{
	const char *p = *pp;
	int n = 0;
	while (p < end) {
		int v = 0;
		if (p < end && *p >= '0' && *p <= '9')
			parse_uint(&p, end, &v);
		if (n < max_vals)
			vals[n++] = v;
		if (p < end && *p == ';') {
			p++;
			continue;
		}
		break;
	}
	*pp = p;
	*count = n;
	return TRUE;
}

static void sixel_paint_pattern(SixelCanvas *c, guint8 pattern, int count)
{
	if (count <= 0)
		return;
	if (count > VTE_SIXEL_MAX_DIM * 2)
		count = VTE_SIXEL_MAX_DIM * 2;
	int start_x = c->cur_x;
	for (int i = 0; i < count; i++) {
		int x = start_x + i;
		if (x >= VTE_SIXEL_MAX_DIM) {
			c->aborted = TRUE;
			break;
		}
		if (pattern == 0)
			continue;
		for (int bit = 0; bit < 6; bit++) {
			if (pattern & (1u << bit))
				sixel_put_pixel(c, x, c->cur_y + bit);
		}
		if (x + 1 > c->drawn_w && pattern != 0)
			c->drawn_w = x + 1;
	}
	if (pattern == 0 && start_x + count > c->drawn_w && start_x + count <= VTE_SIXEL_MAX_DIM)
		c->drawn_w = start_x + count;
	c->cur_x = start_x + count;
	if (c->cur_x > c->drawn_w)
		c->drawn_w = c->cur_x;
}

static VteSixelImage *sixel_parse(VteTerminalPrivate *p, const char *data, gsize len)
{
	SixelCanvas c;
	memset(&c, 0, sizeof(c));
	sixel_init_palette(&c);
	const char *ptr = data;
	const char *end = data + len;
	while (ptr < end && !c.aborted) {
		unsigned char ch = (unsigned char)*ptr;
		switch (ch) {
		case '"': {
			ptr++;
			int vals[8];
			int n = 0;
			parse_param_list(&ptr, end, vals, 8, &n);
			if (n >= 4) {
				c.declared_w = vals[2];
				c.declared_h = vals[3];
				if (c.declared_w > VTE_SIXEL_MAX_DIM ||
				    c.declared_h > VTE_SIXEL_MAX_DIM ||
				    (guint64)c.declared_w * (guint64)c.declared_h >
					    VTE_SIXEL_MAX_PIXELS) {
					c.aborted = TRUE;
					break;
				}
				if (c.declared_w > 0 && c.declared_h > 0) {
					if (!sixel_canvas_ensure(&c, c.declared_w,
								 c.declared_h)) {
						c.aborted = TRUE;
						break;
					}
				}
			}
			break;
		}
		case '#': {
			ptr++;
			int pc = 0;
			if (!parse_uint(&ptr, end, &pc)) {
				/* ignore malformed color introducer */
				break;
			}
			if (ptr < end && *ptr == ';') {
				ptr++;
				int params[8];
				int n = 0;
				parse_param_list(&ptr, end, params, 8, &n);
				if (n >= 4 && pc >= 0 && pc < VTE_SIXEL_MAX_PALETTE) {
					int pu = params[0];
					if (pu == 1) {
						sixel_hls_to_rgb(params[1] % 360,
								 params[2] % 101,
								 params[3] % 101,
								 &c.palette[pc].r,
								 &c.palette[pc].g,
								 &c.palette[pc].b);
					} else if (pu == 2) {
						int r = params[1] < 0 ? 0 :
							params[1] > 100 ? 100 : params[1];
						int g = params[2] < 0 ? 0 :
							params[2] > 100 ? 100 : params[2];
						int b = params[3] < 0 ? 0 :
							params[3] > 100 ? 100 : params[3];
						c.palette[pc].r = (guint8)((r * 255 + 50) / 100);
						c.palette[pc].g = (guint8)((g * 255 + 50) / 100);
						c.palette[pc].b = (guint8)((b * 255 + 50) / 100);
					}
					c.palette[pc].a = 255;
				}
			}
			if (pc >= 0 && pc < VTE_SIXEL_MAX_PALETTE)
				c.cur_color = pc;
			break;
		}
		case '!': {
			ptr++;
			int count = 0;
			if (!parse_uint(&ptr, end, &count))
				break;
			if (ptr >= end)
				break;
			unsigned char rep = (unsigned char)*ptr++;
			if (rep >= '?' && rep <= '~')
				sixel_paint_pattern(&c, (guint8)(rep - '?'), count);
			break;
		}
		case '$':
			c.cur_x = 0;
			ptr++;
			break;
		case '-':
			c.cur_x = 0;
			c.cur_y += 6;
			if (c.cur_y > VTE_SIXEL_MAX_DIM) {
				c.aborted = TRUE;
				break;
			}
			ptr++;
			break;
		default:
			if (ch >= '?' && ch <= '~') {
				sixel_paint_pattern(&c, (guint8)(ch - '?'), 1);
			}
			ptr++;
			break;
		}
	}
	if (c.aborted || (c.drawn_w == 0 && c.declared_w == 0) ||
	    (c.drawn_h == 0 && c.declared_h == 0)) {
		g_free(c.pixels);
		return NULL;
	}
	int fw = c.declared_w > c.drawn_w ? c.declared_w : c.drawn_w;
	int fh = c.declared_h > c.drawn_h ? c.declared_h : c.drawn_h;
	if (fw <= 0 || fh <= 0 || fw > VTE_SIXEL_MAX_DIM || fh > VTE_SIXEL_MAX_DIM ||
	    (guint64)fw * (guint64)fh > VTE_SIXEL_MAX_PIXELS) {
		g_free(c.pixels);
		return NULL;
	}
	guint8 *final = g_try_malloc0((gsize)fw * (gsize)fh * 4);
	if (!final) {
		g_free(c.pixels);
		return NULL;
	}
	if (c.pixels) {
		int cw = MIN(c.cap_w, fw);
		int chh = MIN(c.cap_h, fh);
		for (int y = 0; y < chh; y++)
			memcpy(final + (gsize)y * fw * 4,
			       c.pixels + (gsize)y * c.cap_w * 4,
			       (gsize)cw * 4);
		g_free(c.pixels);
	}
	GdkTexture *tex = gdk_texture_new_from_data(fw, fh, fw * 4,
						    GDK_MEMORY_R8G8B8A8, final);
	g_free(final);
	if (!tex)
		return NULL;
	VteSixelImage *img = g_new0(VteSixelImage, 1);
	img->width = fw;
	img->height = fh;
	img->texture = tex;
	img->alt_screen = p->alt_screen;
	VTermPos pos = { 0, 0 };
	if (p->state)
		vterm_state_get_cursorpos(p->state, &pos);
	img->anchor_row = (long)p->history_len - p->scroll_offset + pos.row;
	img->col = pos.col;
	/* Cursor advances below the image, keeping the starting column. */
	int rows_used = (fh + p->cell_h - 1) / (p->cell_h > 0 ? p->cell_h : 1);
	if (rows_used < 1)
		rows_used = 1;
	int target_row = pos.row + rows_used;
	if (target_row >= p->rows)
		target_row = p->rows - 1;
	char cup[64];
	int cup_len = g_snprintf(cup, sizeof(cup), "\x1b[%d;%dH", target_row + 1,
				 pos.col + 1);
	if (cup_len > 0 && p->vt && p->term && !p->disposed)
		vterm_input_write(p->vt, cup, (size_t)cup_len);
	return img;
}

static void sixel_commit_image(VteTerminalPrivate *p, VteSixelImage *img)
{
	if (!img)
		return;
	while (p->sixel_images->len >= VTE_SIXEL_MAX_IMAGES)
		g_ptr_array_remove_index(p->sixel_images, 0);
	g_ptr_array_add(p->sixel_images, img);
	gsize total = sixel_total_pixels(p);
	while (total > VTE_SIXEL_TOTAL_PIXELS && p->sixel_images->len > 1) {
		VteSixelImage *old = g_ptr_array_index(p->sixel_images, 0);
		total -= (gsize)old->width * (gsize)old->height;
		g_ptr_array_remove_index(p->sixel_images, 0);
	}
	if (p->term && !p->disposed)
		vte_priv_queue_redraw(p);
}

/* ------------------------------------------------------------------ */
/* Stream scanner                                                      */
/* ------------------------------------------------------------------ */

static gboolean sixel_dcs_is_sixel(const GString *dcs)
{
	/* dcs starts with ESC P and ends before ST. Final byte must be 'q'
	 * and all preceding bytes parameter bytes ('0'-'9' / ';'). */
	if (!dcs || dcs->len < 3)
		return FALSE;
	/* Strip trailing ST (ESC \ or 0x9c). */
	gsize end = dcs->len;
	if (end >= 2 && (guint8)dcs->str[end - 2] == 0x1b &&
	    (guint8)dcs->str[end - 1] == '\\')
		end -= 2;
	else if (end >= 1 && (guint8)dcs->str[end - 1] == 0x9c)
		end -= 1;
	else
		return FALSE;
	if (end <= 3)
		return FALSE;
	gsize i = 2;
	while (i < end) {
		unsigned char c = (unsigned char)dcs->str[i];
		if (c == 'q')
			return TRUE;
		if (!((c >= '0' && c <= '9') || c == ';'))
			return FALSE;
		i++;
	}
	return FALSE;
}

static void sixel_finish_dcs(VteTerminal *terminal)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	GString *dcs = p->sixel_dcs;
	if (sixel_dcs_is_sixel(dcs)) {
		gsize end = dcs->len;
		if (end >= 2 && (guint8)dcs->str[end - 2] == 0x1b &&
		    (guint8)dcs->str[end - 1] == '\\')
			end -= 2;
		else if (end >= 1 && (guint8)dcs->str[end - 1] == 0x9c)
			end -= 1;
		/* payload starts after ESC P <params> q */
		const char *q = NULL;
		for (gsize i = 2; i < end; i++) {
			unsigned char c = (unsigned char)dcs->str[i];
			if (c == 'q') {
				q = dcs->str + i;
				break;
			}
			if (!((c >= '0' && c <= '9') || c == ';'))
				break;
		}
		if (q && p->enable_sixel) {
			const char *payload = q + 1;
			gsize plen = (gsize)(dcs->str + end - payload);
			VteSixelImage *img = sixel_parse(p, payload, plen);
			sixel_commit_image(p, img);
		}
	} else if (p->vt) {
		vterm_input_write(p->vt, dcs->str, dcs->len);
	}
	g_string_truncate(dcs, 0);
	p->sixel_scan_state = 0;
}

/* Feed terminal input, extracting complete Sixel DCS sequences. */
void vte_priv_feed_input(VteTerminal *terminal, const char *data, gsize len)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->enable_sixel) {
		vterm_input_write(p->vt, data, len);
		return;
	}
	gsize i = 0;
	while (i < len) {
		unsigned char c = (unsigned char)data[i];
		if (p->sixel_scan_state == 0) {
			/* Fast path: copy normal bytes up to ESC. */
			gsize start = i;
			while (i < len && (unsigned char)data[i] != 0x1b)
				i++;
			if (i > start && p->vt)
				vterm_input_write(p->vt, data + start, i - start);
			if (i < len) {
				p->sixel_scan_state = 1;
				i++;
			}
			continue;
		}
		if (p->sixel_scan_state == 1) {
			if (c == 'P') {
				g_string_truncate(p->sixel_dcs, 0);
				g_string_append(p->sixel_dcs, "\x1bP");
				p->sixel_scan_state = 2;
				i++;
				continue;
			}
			if (p->vt)
				vterm_input_write(p->vt, "\x1b", 1);
			p->sixel_scan_state = 0;
			if (c == 0x1b) {
				p->sixel_scan_state = 1;
				i++;
			}
			continue;
		}
		/* In DCS. */
		g_string_append_c(p->sixel_dcs, (char)c);
		i++;
		if (c == 0x9c ||
		    (c == '\\' && p->sixel_dcs->len >= 2 &&
		     p->sixel_dcs->str[p->sixel_dcs->len - 2] == 0x1b)) {
			sixel_finish_dcs(terminal);
		} else if (c == 0x18 || c == 0x1a) { /* CAN / SUB cancel */
			g_string_truncate(p->sixel_dcs, 0);
			p->sixel_scan_state = 0;
		} else if (p->sixel_dcs->len > VTE_SIXEL_MAX_DCS) {
			g_string_truncate(p->sixel_dcs, 0);
			p->sixel_scan_state = 0;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Rendering                                                           */
/* ------------------------------------------------------------------ */

void vte_priv_sixel_snapshot(VteTerminalPrivate *p, GtkSnapshot *snapshot, int ox, int oy)
{
	if (!p || !p->sixel_images || p->sixel_images->len == 0)
		return;
	long view_top = (long)p->history_len - p->scroll_offset;
	for (guint i = 0; i < p->sixel_images->len; i++) {
		VteSixelImage *img = g_ptr_array_index(p->sixel_images, i);
		if (!img->texture || img->alt_screen != p->alt_screen)
			continue;
		long vr = img->anchor_row - view_top;
		if (vr >= p->rows || vr + (img->height + p->cell_h - 1) / p->cell_h <= 0)
			continue;
		float x = (float)(ox + img->col * p->cell_w);
		float y = (float)(oy + vr * p->cell_h);
		graphene_rect_t bounds = GRAPHENE_RECT_INIT(x, y, (float)img->width,
							    (float)img->height);
		GskRenderNode *node = gsk_texture_node_new(img->texture, &bounds);
		if (node) {
			gtk_snapshot_append_node(snapshot, node);
			gsk_render_node_unref(node);
		}
	}
}
