/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkLabel — plain text widget using the widget's computed CSS font
 * (embedded Adwaita Sans/Mono pipeline).
 *
 * Text is measured with dtk_widget_measure_text() and drawn through the
 * styled snapshot text node. Markup is not interpreted; Pango layouts are
 * not used. Since 4.24 the widget supports GTK4-compatible wrapping
 * (gtk_label_set_wrap/_wrap_mode), single-line ellipsizing
 * (gtk_label_set_ellipsize) and max-width-chars. Wrapping breaks at spaces
 * with a character fallback for words wider than the line, honors explicit
 * '\n' and measures height-for-width from the requested cross width.
 * Ellipsizing applies to unwrapped single-line labels; ellipsis is "...".
 * Line-break/ellipsized-text caches are rebuilt only when text, style, mode
 * or width change so snapshot does no per-frame heap allocation for normal
 * lines (long lines use a bounded stack buffer with heap fallback).
 */
#include "gtk-private.h"
#include "dtk-pango-private.h"

#include <math.h>
#include <string.h>

struct _GtkLabel {
	GtkWidget parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkLabel, gtk_label, GTK_TYPE_WIDGET)

typedef enum {
	PROP_LABEL_0 = 300,
	PROP_LABEL_TEXT,
	PROP_LABEL_XALIGN,
	PROP_LABEL_YALIGN,
	PROP_LABEL_JUSTIFY,
	PROP_LABEL_WRAP,
	PROP_LABEL_WRAP_MODE,
	PROP_LABEL_ELLIPSIZE,
	PROP_LABEL_MAX_WIDTH_CHARS,
	PROP_LABEL_USE_MARKUP,
	PROP_LABEL_WIDTH_CHARS,
	PROP_LABEL_USE_UNDERLINE,
	PROP_LABEL_ATTRIBUTES,
	PROP_LABEL_SELECTABLE,
	PROP_LABEL_SINGLE_LINE_MODE,
	PROP_LABEL_LINES,
	PROP_LABEL_MNEMONIC_WIDGET,
} LabelProp;

static GParamSpec *label_props[PROP_LABEL_MNEMONIC_WIDGET + 1];

enum {
	SIG_ACTIVATE_LINK,
	N_SIGNALS
};

static guint label_signals[N_SIGNALS];

struct DtkLabelLine {
	int start; /* byte offset into label text */
	int len;   /* byte length (excluding line break) */
	int width; /* measured pixel width */
};

static guint label_style_key(GtkWidget *widget)
{
	const DtkCssStyle *s = dtk_widget_get_css_style(widget);
	guint key = 2166136261u;
	key = (key ^ (guint)s->font_size) * 16777619u;
	key = (key ^ (guint)s->font_weight) * 16777619u;
	key = (key ^ (guint)(s->font_italic ? 1 : 0)) * 16777619u;
	key = (key ^ (guint)(s->font_monospace ? 1 : 0)) * 16777619u;
	key = (key ^ dtk_widget_get_priv(widget)->css_generation) * 16777619u;
	key = (key ^ dtk_widget_get_priv(widget)->attr_generation) * 16777619u;
	return key;
}

/* Measure a byte range of UTF-8 text with the widget's CSS font. */
static int label_measure_range(GtkWidget *widget, const char *text, int len)
{
	DtkTextStyle st;
	dtk_widget_text_style(widget, &st);
	int w = 0;
	dtk_text_measure_style_len(&st, text ? text : "", len, &w, NULL, NULL);
	return w;
}

static int label_utf8_char_len(const char *p, int remaining)
{
	if (remaining <= 0)
		return 0;
	unsigned char c = (unsigned char)*p;
	int len;
	if (c < 0x80)
		len = 1;
	else if ((c & 0xe0) == 0xc0)
		len = 2;
	else if ((c & 0xf0) == 0xe0)
		len = 3;
	else if ((c & 0xf8) == 0xf0)
		len = 4;
	else
		len = 1;
	if (len > remaining)
		len = remaining;
	return len;
}

static void label_clear_wrap_cache(GtkLabelPrivate *priv)
{
	g_clear_pointer(&priv->wrap_lines, g_free);
	priv->wrap_n_lines = 0;
	priv->wrap_height = 0;
	priv->wrap_valid = FALSE;
}

static void label_clear_ell_cache(GtkLabelPrivate *priv)
{
	g_clear_pointer(&priv->ell_text, g_free);
	priv->ell_valid = FALSE;
}

typedef struct {
	int start;
	int len;
	int size;
	int weight;
	gboolean italic;
	gboolean mono;
	int rise;
} DtkLabelMarkupRun;

typedef struct {
	int size;
	int weight;
	gboolean italic;
	gboolean mono;
	double scale;
	double rise_em;
} DtkLabelMarkupStyle;

static void label_clear_markup_cache(GtkLabelPrivate *priv)
{
	priv->markup_valid = FALSE;
	g_clear_pointer(&priv->markup_plain, g_free);
	g_clear_pointer(&priv->markup_runs, g_free);
	priv->markup_n_runs = 0;
	priv->markup_cap = 0;
}

static void label_invalidate_caches(GtkLabelPrivate *priv)
{
	priv->revision++;
	priv->metric_valid = FALSE;
	label_clear_wrap_cache(priv);
	label_clear_ell_cache(priv);
	label_clear_markup_cache(priv);
	g_clear_pointer(&priv->display_text, g_free);
	priv->display_valid = FALSE;
}

/* Decode one Pango markup entity into UTF-8. Returns bytes consumed or 0. */
static int label_append_entity(GString *out, const char *p)
{
	if (*p != '&')
		return 0;
	const char *semi = strchr(p + 1, ';');
	if (!semi || semi - p > 16)
		return 0;
	int n = (int)(semi - (p + 1));
	const char *name = p + 1;
	if (n > 1 && name[0] == '#') {
		char buf[16];
		memcpy(buf, name + 1, (gsize)(n - 1));
		buf[n - 1] = '\0';
		char *end = NULL;
		long cp = buf[0] == 'x' || buf[0] == 'X' ?
				  strtol(buf + 1, &end, 16) : strtol(buf, &end, 10);
		if (end && *end == '\0' && cp > 0 && cp <= 0x10ffff) {
			g_string_append_unichar(out, (gunichar)cp);
			return n + 2;
		}
		return 0;
	}
	struct {
		const char *name;
		gunichar cp;
	} ents[] = {
		{ "amp", '&' },   { "lt", '<' },    { "gt", '>' },
		{ "quot", '"' },  { "apos", '\'' }, { "nbsp", 0x00a0 },
		{ "copy", 0x00a9 }, { "hellip", 0x2026 },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(ents); i++) {
		if ((int)strlen(ents[i].name) == n &&
		    strncmp(name, ents[i].name, (gsize)n) == 0) {
			g_string_append_unichar(out, ents[i].cp);
			return n + 2;
		}
	}
	return 0;
}

static void label_markup_append_run(GtkLabelPrivate *priv, const GString *plain,
				    const DtkLabelMarkupStyle *st, int start, int len)
{
	int size = (int)lrint((double)st->size * st->scale);
	if (size < 8)
		size = 8;
	int rise = (int)lrint(st->rise_em * (double)st->size);
	int weight = st->weight;
	DtkLabelMarkupRun *runs = priv->markup_runs;
	if (priv->markup_n_runs > 0) {
		DtkLabelMarkupRun *last = &runs[priv->markup_n_runs - 1];
		if (last->start + last->len == start && last->size == size &&
		    last->weight == weight && last->italic == st->italic &&
		    last->mono == st->mono && last->rise == rise) {
			last->len += len;
			return;
		}
	}
	if (priv->markup_n_runs >= priv->markup_cap) {
		int cap = priv->markup_cap ? priv->markup_cap * 2 : 8;
		priv->markup_runs = g_renew(DtkLabelMarkupRun, priv->markup_runs, cap);
		priv->markup_cap = cap;
	}
	runs = priv->markup_runs;
	DtkLabelMarkupRun *run = &runs[priv->markup_n_runs++];
	run->start = start;
	run->len = len;
	run->size = size;
	run->weight = weight;
	run->italic = st->italic;
	run->mono = st->mono;
	run->rise = rise;
	(void)plain;
}

static gboolean label_tag_is(const char *name, const char *want)
{
	return g_ascii_strcasecmp(name, want) == 0;
}

static void label_markup_parse(GtkLabel *self)
{
	GtkWidget *widget = GTK_WIDGET(self);
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	guint style_key = label_style_key(widget);
	if (priv->markup_valid && priv->markup_rev == priv->revision &&
	    priv->markup_style_gen == style_key)
		return;
	label_clear_markup_cache(priv);
	priv->markup_valid = TRUE;
	priv->markup_rev = priv->revision;
	priv->markup_style_gen = style_key;

	DtkTextStyle base;
	dtk_widget_text_style(widget, &base);
	GString *plain = g_string_new(NULL);
	priv->markup_plain = g_strdup("");
	priv->markup_runs = NULL;
	priv->markup_cap = 0;
	priv->markup_n_runs = 0;

	DtkLabelMarkupStyle stack[16];
	char stack_tags[16][16];
	int depth = 0;
	DtkLabelMarkupStyle cur = {
		.size = base.font_size,
		.weight = base.font_weight,
		.italic = base.font_italic,
		.mono = base.font_monospace,
		.scale = 1.0,
		.rise_em = 0.0,
	};
	const char *p = priv->text ? priv->text : "";
	while (*p) {
		if (*p == '<' && p[1] == '!') {
			if (strncmp(p, "<!--", 4) == 0) {
				const char *end = strstr(p + 4, "-->");
				if (end) {
					p = end + 3;
					continue;
				}
			}
			const char *end = strchr(p, '>');
			if (end) {
				p = end + 1;
				continue;
			}
		}
		if (*p == '<') {
			const char *gt = strchr(p + 1, '>');
			if (!gt) {
				int start = (int)plain->len;
				g_string_append(plain, p);
				label_markup_append_run(priv, plain, &cur, start,
							(int)plain->len - start);
				break;
			}
			const char *tag_start = p + 1;
			gboolean closing = FALSE;
			if (*tag_start == '/') {
				closing = TRUE;
				tag_start++;
			}
			const char *name_end = tag_start;
			while (name_end < gt && g_ascii_isalnum(*name_end))
				name_end++;
			char name[16];
			gsize nlen = (gsize)(name_end - tag_start);
			if (nlen > sizeof(name) - 1)
				nlen = sizeof(name) - 1;
			memcpy(name, tag_start, nlen);
			name[nlen] = '\0';
			gboolean self_closing = gt > p + 1 && gt[-1] == '/';
			if (closing) {
				for (int d = depth - 1; d >= 0; d--) {
					if (strcmp(stack_tags[d], name) == 0) {
						depth = d;
						cur = stack[d];
						break;
					}
				}
				p = gt + 1;
				continue;
			}
			DtkLabelMarkupStyle next = cur;
			if (label_tag_is(name, "i") || label_tag_is(name, "em")) {
				next.italic = TRUE;
			} else if (label_tag_is(name, "b") || label_tag_is(name, "strong")) {
				next.weight = 700;
			} else if (label_tag_is(name, "tt") || label_tag_is(name, "code")) {
				next.mono = TRUE;
			} else if (label_tag_is(name, "sup")) {
				next.scale *= 0.70;
				next.rise_em += 0.31;
			} else if (label_tag_is(name, "sub")) {
				next.scale *= 0.70;
				next.rise_em -= 0.17;
			} else if (label_tag_is(name, "small")) {
				next.scale *= 0.833333;
			} else if (label_tag_is(name, "big")) {
				next.scale *= 1.2;
			} else if (label_tag_is(name, "span")) {
				const char *ap = name_end;
				while (ap < gt - 1) {
					while (ap < gt - 1 && g_ascii_isspace(*ap))
						ap++;
					const char *ks = ap;
					while (ap < gt - 1 && (g_ascii_isalnum(*ap) ||
							      *ap == '_' || *ap == '-'))
						ap++;
					if (ap == ks)
						break;
					gsize klen = (gsize)(ap - ks);
					while (ap < gt - 1 && g_ascii_isspace(*ap))
						ap++;
					if (ap >= gt - 1 || (*ap != '=' && *ap != ':')) {
						while (ap < gt - 1 && !g_ascii_isspace(*ap))
							ap++;
						continue;
					}
					ap++;
					while (ap < gt - 1 && g_ascii_isspace(*ap))
						ap++;
					char quote = 0;
					if (ap < gt - 1 && (*ap == '"' || *ap == '\''))
						quote = *ap++;
					const char *vs = ap;
					if (quote) {
						while (ap < gt - 1 && *ap != quote)
							ap++;
					} else {
						while (ap < gt - 1 && !g_ascii_isspace(*ap))
							ap++;
					}
					gsize vlen = (gsize)(ap - vs);
					char val[32];
					if (vlen > sizeof(val) - 1)
						vlen = sizeof(val) - 1;
					memcpy(val, vs, vlen);
					val[vlen] = '\0';
					if (quote && ap < gt - 1)
						ap++;
					if ((klen == 11 && strncasecmp(ks, "font_weight", 11) == 0) ||
					    (klen == 6 && strncasecmp(ks, "weight", 6) == 0)) {
						if (g_ascii_strcasecmp(val, "bold") == 0)
							next.weight = 700;
						else if (g_ascii_strcasecmp(val, "normal") == 0)
							next.weight = 400;
						else if (g_ascii_strcasecmp(val, "light") == 0)
							next.weight = 300;
						else if (g_ascii_strcasecmp(val, "heavy") == 0 ||
							 g_ascii_strcasecmp(val, "ultrabold") == 0)
							next.weight = 900;
						else {
							int w = atoi(val);
							if (w >= 100 && w <= 1000)
								next.weight = w;
						}
					} else if ((klen == 5 && strncasecmp(ks, "style", 5) == 0) ||
						   (klen == 9 &&
						    strncasecmp(ks, "font_style", 10) == 0)) {
						if (g_ascii_strcasecmp(val, "italic") == 0 ||
						    g_ascii_strcasecmp(val, "oblique") == 0)
							next.italic = TRUE;
						else if (g_ascii_strcasecmp(val, "normal") == 0)
							next.italic = FALSE;
					} else if (klen == 11 &&
						   strncasecmp(ks, "font_family", 11) == 0) {
						if (strcasestr(val, "mono"))
							next.mono = TRUE;
					} else if ((klen == 9 &&
						    strncasecmp(ks, "font_size", 9) == 0) ||
						   (klen == 4 &&
						    strncasecmp(ks, "size", 4) == 0)) {
						if (g_ascii_strcasecmp(val, "small") == 0)
							next.scale *= 0.833333;
						else if (g_ascii_strcasecmp(val, "x-small") == 0)
							next.scale *= 0.694;
						else if (g_ascii_strcasecmp(val, "xx-small") == 0)
							next.scale *= 0.579;
						else if (g_ascii_strcasecmp(val, "large") == 0)
							next.scale *= 1.2;
						else if (g_ascii_strcasecmp(val, "x-large") == 0)
							next.scale *= 1.44;
						else if (g_ascii_strcasecmp(val, "xx-large") == 0)
							next.scale *= 1.728;
					}
				}
			}
			if (!self_closing && depth < 16) {
				stack[depth] = cur;
				g_strlcpy(stack_tags[depth], name, sizeof(stack_tags[0]));
				depth++;
				cur = next;
			}
			p = gt + 1;
			continue;
		}
		if (*p == '&') {
			int start = (int)plain->len;
			int consumed = label_append_entity(plain, p);
			if (consumed > 0) {
				label_markup_append_run(priv, plain, &cur, start,
							(int)plain->len - start);
				p += consumed;
				continue;
			}
		}
		int start = (int)plain->len;
		int cl = label_utf8_char_len(p, (int)strlen(p));
		if (cl <= 0)
			cl = 1;
		g_string_append_len(plain, p, cl);
		label_markup_append_run(priv, plain, &cur, start, cl);
		p += cl;
	}
	g_free(priv->markup_plain);
	priv->markup_plain = g_string_free(plain, FALSE);
}

static char *label_strip_mnemonic(const char *text)
{
	GString *out = g_string_new(NULL);
	for (const char *p = text ? text : ""; *p;) {
		if (*p == '_') {
			if (p[1] == '_') {
				g_string_append_c(out, '_');
				p += 2;
				continue;
			}
			if (p[1]) {
				p++;
				continue;
			}
		}
		g_string_append_c(out, *p++);
	}
	return g_string_free(out, FALSE);
}

static const char *label_effective_text(GtkLabel *self)
{
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	const char *base;
	if (!priv->use_markup) {
		base = priv->text ? priv->text : "";
	} else {
		label_markup_parse(self);
		base = priv->markup_plain ? priv->markup_plain : "";
	}
	if (!priv->use_underline)
		return base;
	if (priv->display_valid && priv->display_rev == priv->revision &&
	    priv->display_markup == priv->use_markup)
		return priv->display_text ? priv->display_text : "";
	g_free(priv->display_text);
	priv->display_text = label_strip_mnemonic(base);
	priv->display_valid = TRUE;
	priv->display_rev = priv->revision;
	priv->display_markup = priv->use_markup;
	return priv->display_text;
}

static int label_style_ascent(int size, int weight, gboolean italic, gboolean mono)
{
	const DtkFontFace *face = dtk_text_resolve_face(size, weight, italic, mono);
	int asc = face ? dtk_font_face_get_ascent(face) : 0;
	if (asc <= 0)
		asc = size > 0 ? size : 16;
	return asc;
}

static int label_markup_measure(GtkLabel *self, int *out_width, int *out_height)
{
	GtkWidget *widget = GTK_WIDGET(self);
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	label_markup_parse(self);
	const char *plain = priv->markup_plain ? priv->markup_plain : "";
	DtkLabelMarkupRun *runs = priv->markup_runs;
	int total = 0;
	for (int i = 0; i < priv->markup_n_runs; i++) {
		DtkLabelMarkupRun *r = &runs[i];
		if (r->len <= 0)
			continue;
		int w = 0;
		dtk_text_measure_styled(r->size, r->weight, r->italic, r->mono,
					plain + r->start, r->len, &w, NULL);
		total += w;
	}
	if (out_width)
		*out_width = total;
	if (out_height)
		*out_height = dtk_widget_text_line_height(widget);
	return total;
}

static void label_markup_snapshot(GtkWidget *widget, GtkSnapshot *snapshot, GtkLabel *self,
				  const GdkRGBA *color, float x, float y)
{
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	label_markup_parse(self);
	const char *plain = priv->markup_plain ? priv->markup_plain : "";
	DtkLabelMarkupRun *runs = priv->markup_runs;
	DtkTextStyle base;
	dtk_widget_text_style(widget, &base);
	int base_asc = label_style_ascent(base.font_size, base.font_weight,
					  base.font_italic, base.font_monospace);
	float pen = x;
	for (int i = 0; i < priv->markup_n_runs; i++) {
		DtkLabelMarkupRun *r = &runs[i];
		if (r->len <= 0)
			continue;
		int w = 0;
		dtk_text_measure_styled(r->size, r->weight, r->italic, r->mono,
					plain + r->start, r->len, &w, NULL);
		int asc = label_style_ascent(r->size, r->weight, r->italic, r->mono);
		float ry = y + (float)(base_asc - asc - r->rise);
		DtkTextStyle rst = {
			.font_size = r->size,
			.font_weight = r->weight,
			.font_italic = r->italic,
			.font_monospace = r->mono,
		};
		if (dtk_widget_text_13px_compensated(&rst))
			ry += 1.0f;
		char stack_buf[256];
		char *buf = stack_buf;
		if (r->len + 1 > (int)sizeof(stack_buf))
			buf = g_strndup(plain + r->start, (gsize)r->len);
		else {
			memcpy(buf, plain + r->start, (gsize)r->len);
			buf[r->len] = '\0';
		}
		dtk_snapshot_append_text_styled(snapshot, buf, color, pen, ry,
						r->size, r->weight, r->italic, r->mono);
		if (buf != stack_buf)
			g_free(buf);
		pen += (float)w;
	}
}

static void label_ensure_metrics(GtkLabel *self)
{
	GtkWidget *widget = GTK_WIDGET(self);
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	const char *text = priv->text ? priv->text : "";
	guint style_key = label_style_key(widget);
	if (priv->metric_valid && priv->metric_rev == priv->revision &&
	    priv->metric_style_gen == style_key &&
	    priv->metric_wrap_mode == priv->wrap_mode)
		return;
	priv->metric_valid = TRUE;
	priv->metric_rev = priv->revision;
	priv->metric_style_gen = style_key;
	priv->metric_wrap_mode = priv->wrap_mode;
	priv->metric_line_height = dtk_widget_text_line_height(widget);
	gboolean markup_single = priv->use_markup && !priv->wrap && !priv->single_line_mode &&
				 priv->ellipsize == PANGO_ELLIPSIZE_NONE;
	if (priv->use_markup || priv->use_underline)
		text = label_effective_text(self);
	int full_w = 0, full_h = 0;
	if (markup_single) {
		label_markup_measure(self, &full_w, &full_h);
	} else if (*text) {
		dtk_widget_measure_text(widget, text, &full_w, &full_h);
	}
	priv->metric_nat_width = full_w;
	priv->metric_full_height = full_h;
	int char_w = label_measure_range(widget, "0", -1);
	if (char_w <= 0)
		char_w = 8;
	priv->metric_char_width = char_w;

	int len = (int)strlen(text);
	int min_w = full_w;
	if (priv->wrap && !priv->single_line_mode) {
		if (!*text) {
			min_w = 0;
		} else if (priv->wrap_mode == PANGO_WRAP_CHAR ||
			   priv->wrap_mode == PANGO_WRAP_WORD_CHAR) {
			int max_cw = 0;
			int pos = 0;
			while (pos < len) {
				int cl = label_utf8_char_len(text + pos, len - pos);
				if (cl <= 0)
					break;
				if (text[pos] != '\n' && text[pos] != '\r') {
					int cw = label_measure_range(widget, text + pos, cl);
					if (cw > max_cw)
						max_cw = cw;
				}
				pos += cl;
			}
			min_w = max_cw;
		} else {
			/* Longest word, split at whitespace and newlines. */
			int max_ww = 0;
			int pos = 0;
			while (pos < len) {
				while (pos < len && (text[pos] == ' ' || text[pos] == '\t' ||
						     text[pos] == '\n' || text[pos] == '\r'))
					pos++;
				int start = pos;
				while (pos < len && text[pos] != ' ' && text[pos] != '\t' &&
				       text[pos] != '\n' && text[pos] != '\r') {
					int cl = label_utf8_char_len(text + pos, len - pos);
					pos += cl > 0 ? cl : 1;
				}
				if (pos > start) {
					int ww = label_measure_range(widget, text + start,
								     pos - start);
					if (ww > max_ww)
						max_ww = ww;
				}
			}
			min_w = max_ww;
		}
	} else if (priv->ellipsize != PANGO_ELLIPSIZE_NONE) {
		int ew = label_measure_range(widget, "...", -1);
		min_w = ew;
	}
	if (priv->max_width_chars > 0 &&
	    (priv->wrap || priv->ellipsize != PANGO_ELLIPSIZE_NONE)) {
		int cap = priv->max_width_chars * char_w;
		if (priv->metric_nat_width > cap)
			priv->metric_nat_width = cap;
	}
	if (priv->metric_nat_width < min_w)
		priv->metric_nat_width = min_w;
	priv->metric_min_width = min_w;
}

static void label_add_line(GtkLabelPrivate *priv, int *cap, int start, int len, int width)
{
	if (priv->wrap_n_lines >= *cap) {
		int new_cap = *cap ? *cap * 2 : 8;
		priv->wrap_lines = g_renew(struct DtkLabelLine, priv->wrap_lines,
					   new_cap);
		*cap = new_cap;
	}
	struct DtkLabelLine *line = &priv->wrap_lines[priv->wrap_n_lines++];
	line->start = start;
	line->len = len;
	line->width = width;
}

static void label_wrap_paragraph(GtkLabelPrivate *priv, GtkWidget *widget,
				 const char *text, int para_start, int para_end,
				 int avail, PangoWrapMode mode, int *cap)
{
	int lines_before = priv->wrap_n_lines;
	if (para_start >= para_end) {
		label_add_line(priv, cap, para_start, 0, 0);
		return;
	}
	if (mode == PANGO_WRAP_WORD || mode == PANGO_WRAP_WORD_CHAR) {
		int pos = para_start;
		int line_start = para_start;
		int last_break = -1;
		while (pos < para_end) {
			int cl = label_utf8_char_len(text + pos, para_end - pos);
			if (cl <= 0)
				cl = 1;
			int next = pos + cl;
			int w = label_measure_range(widget, text + line_start,
						    next - line_start);
			gboolean is_space = text[pos] == ' ' || text[pos] == '\t';
			if (w <= avail || pos == line_start) {
				pos = next;
				if (is_space)
					last_break = pos;
				continue;
			}
			if (last_break > line_start) {
				int disp_end = last_break;
				while (disp_end > line_start &&
				       (text[disp_end - 1] == ' ' ||
					text[disp_end - 1] == '\t'))
					disp_end--;
				int lw = disp_end > line_start ?
						 label_measure_range(widget, text + line_start,
								     disp_end - line_start) :
						 0;
				label_add_line(priv, cap, line_start, disp_end - line_start, lw);
				int nl = last_break;
				while (nl < para_end &&
				       (text[nl] == ' ' || text[nl] == '\t'))
					nl++;
				line_start = nl;
				pos = nl;
				last_break = -1;
				continue;
			}
			/* No break opportunity: fall back to breaking before the
			 * overflowing character (long word in WORD mode). */
			int lw = label_measure_range(widget, text + line_start,
						     pos - line_start);
			label_add_line(priv, cap, line_start, pos - line_start, lw);
			line_start = pos;
			last_break = -1;
		}
		if (line_start < para_end) {
			int lw = label_measure_range(widget, text + line_start,
						     para_end - line_start);
			label_add_line(priv, cap, line_start, para_end - line_start, lw);
		} else if (priv->wrap_n_lines == lines_before) {
			label_add_line(priv, cap, para_start, 0, 0);
		}
		return;
	}
	/* PANGO_WRAP_CHAR: break between characters. */
	int pos = para_start;
	int line_start = para_start;
	while (pos < para_end) {
		int cl = label_utf8_char_len(text + pos, para_end - pos);
		if (cl <= 0)
			cl = 1;
		int next = pos + cl;
		int w = label_measure_range(widget, text + line_start, next - line_start);
		if (w <= avail || pos == line_start) {
			pos = next;
			continue;
		}
		int lw = label_measure_range(widget, text + line_start, pos - line_start);
		label_add_line(priv, cap, line_start, pos - line_start, lw);
		line_start = pos;
	}
	if (line_start < para_end) {
		int lw = label_measure_range(widget, text + line_start,
					     para_end - line_start);
		label_add_line(priv, cap, line_start, para_end - line_start, lw);
	}
}

static void label_ensure_wrap(GtkLabel *self, int width)
{
	GtkWidget *widget = GTK_WIDGET(self);
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	guint style_key = label_style_key(widget);
	if (width < 0)
		width = 0;
	if (priv->wrap_valid && priv->wrap_rev == priv->revision &&
	    priv->wrap_style_gen == style_key && priv->wrap_width == width &&
	    priv->wrap_mode_key == priv->wrap_mode)
		return;
	priv->wrap_valid = TRUE;
	priv->wrap_rev = priv->revision;
	priv->wrap_style_gen = style_key;
	priv->wrap_width = width;
	priv->wrap_mode_key = priv->wrap_mode;
	priv->wrap_n_lines = 0;
	const char *text = label_effective_text(self);
	int len = (int)strlen(text);
	int cap = priv->wrap_lines ? 8 : 0;
	if (len == 0) {
		priv->wrap_height = 0;
		return;
	}
	int para_start = 0;
	for (;;) {
		int nl = -1;
		for (int i = para_start; i < len; i++) {
			if (text[i] == '\n') {
				nl = i;
				break;
			}
		}
		int para_end = nl >= 0 ? nl : len;
		label_wrap_paragraph(priv, widget, text, para_start, para_end, width,
				     priv->wrap_mode, &cap);
		if (nl < 0)
			break;
		para_start = nl + 1;
		if (para_start == len) {
			label_add_line(priv, &cap, para_start, 0, 0);
			break;
		}
	}
	priv->wrap_height = priv->wrap_n_lines * dtk_widget_text_line_height(widget);
}

static const char *label_utf8_ptr(const char *text, int char_offset)
{
	const char *p = text ? text : "";
	int c = 0;
	while (*p && c < char_offset) {
		p++;
		while (*p && ((unsigned char)*p & 0xc0) == 0x80)
			p++;
		c++;
	}
	return p;
}

static void label_ensure_ellipsize(GtkLabel *self, int width)
{
	GtkWidget *widget = GTK_WIDGET(self);
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	guint style_key = label_style_key(widget);
	if (width < 0)
		width = 0;
	if (priv->ell_valid && priv->ell_rev == priv->revision &&
	    priv->ell_style_gen == style_key && priv->ell_width == width &&
	    priv->ell_mode == priv->ellipsize)
		return;
	priv->ell_valid = TRUE;
	priv->ell_rev = priv->revision;
	priv->ell_style_gen = style_key;
	priv->ell_width = width;
	priv->ell_mode = priv->ellipsize;
	g_free(priv->ell_text);
	priv->ell_text = NULL;
	const char *text = label_effective_text(self);
	if (!*text || priv->ellipsize == PANGO_ELLIPSIZE_NONE) {
		priv->ell_text = g_strdup(text);
		return;
	}
	int full_w = 0, dummy = 0;
	dtk_widget_measure_text(widget, text, &full_w, &dummy);
	if (full_w <= width) {
		priv->ell_text = g_strdup(text);
		return;
	}
	int len = (int)g_utf8_strlen(text, -1);
	const char *ellipsis = "...";
	int ell_w = label_measure_range(widget, ellipsis, -1);
	if (width <= ell_w) {
		priv->ell_text = g_strdup(ellipsis);
		return;
	}
	char *best = NULL;
	for (int keep = 0; keep <= len; keep++) {
		char *candidate = NULL;
		if (priv->ellipsize == PANGO_ELLIPSIZE_START) {
			const char *start = label_utf8_ptr(text, len - keep);
			candidate = g_strconcat(ellipsis, start, NULL);
		} else if (priv->ellipsize == PANGO_ELLIPSIZE_MIDDLE) {
			int left = (keep + 1) / 2;
			int right = keep - left;
			const char *lend = label_utf8_ptr(text, left);
			char *l = g_strndup(text, (gsize)(lend - text));
			const char *rstart = label_utf8_ptr(text, len - right);
			candidate = g_strconcat(l, ellipsis, rstart, NULL);
			g_free(l);
		} else {
			const char *lend = label_utf8_ptr(text, keep);
			char *l = g_strndup(text, (gsize)(lend - text));
			candidate = g_strconcat(l, ellipsis, NULL);
			g_free(l);
		}
		int cw = label_measure_range(widget, candidate, -1);
		if (cw <= width) {
			g_free(best);
			best = candidate;
		} else {
			g_free(candidate);
			break;
		}
	}
	priv->ell_text = best ? best : g_strdup(ellipsis);
}

static void gtk_label_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkLabel *label = GTK_LABEL(object);
	switch (prop_id) {
	case PROP_LABEL_TEXT:
		gtk_label_set_label(label, g_value_get_string(value));
		break;
	case PROP_LABEL_XALIGN:
		gtk_label_set_xalign(label, g_value_get_float(value));
		break;
	case PROP_LABEL_YALIGN:
		gtk_label_set_yalign(label, g_value_get_float(value));
		break;
	case PROP_LABEL_JUSTIFY:
		gtk_label_set_justify(label, (GtkJustification)g_value_get_int(value));
		break;
	case PROP_LABEL_WRAP:
		gtk_label_set_wrap(label, g_value_get_boolean(value));
		break;
	case PROP_LABEL_WRAP_MODE:
		gtk_label_set_wrap_mode(label, (PangoWrapMode)g_value_get_int(value));
		break;
	case PROP_LABEL_ELLIPSIZE:
		gtk_label_set_ellipsize(label,
					(PangoEllipsizeMode)g_value_get_int(value));
		break;
	case PROP_LABEL_MAX_WIDTH_CHARS:
		gtk_label_set_max_width_chars(label, g_value_get_int(value));
		break;
	case PROP_LABEL_USE_MARKUP:
		gtk_label_set_use_markup(label, g_value_get_boolean(value));
		break;
	case PROP_LABEL_WIDTH_CHARS:
		gtk_label_set_max_width_chars(label, g_value_get_int(value));
		break;
	case PROP_LABEL_USE_UNDERLINE:
		gtk_label_set_use_underline(label, g_value_get_boolean(value));
		break;
	case PROP_LABEL_SELECTABLE:
		gtk_label_set_selectable(label, g_value_get_boolean(value));
		break;
	case PROP_LABEL_SINGLE_LINE_MODE:
		gtk_label_set_single_line_mode(label, g_value_get_boolean(value));
		break;
	case PROP_LABEL_LINES:
		gtk_label_set_lines(label, g_value_get_int(value));
		break;
	case PROP_LABEL_MNEMONIC_WIDGET:
		gtk_label_set_mnemonic_widget(label, g_value_get_object(value));
		break;
	case PROP_LABEL_ATTRIBUTES: {
		PangoAttrList *attrs = g_value_get_boxed(value);
		if (attrs) {
			PangoAttrList *copy = g_boxed_copy(G_VALUE_TYPE(value), attrs);
			gtk_label_set_attributes(label, copy);
			g_boxed_free(G_VALUE_TYPE(value), copy);
		} else {
			gtk_label_set_attributes(label, NULL);
		}
		break;
	}
	default:
		G_OBJECT_CLASS(gtk_label_parent_class)->set_property(object, prop_id, value,
								    pspec);
		break;
	}
}

static void gtk_label_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkLabel *label = GTK_LABEL(object);
	GtkLabelPrivate *priv = dtk_label_get_priv(label);
	switch (prop_id) {
	case PROP_LABEL_TEXT:
		g_value_set_string(value, priv->text);
		break;
	case PROP_LABEL_XALIGN:
		g_value_set_float(value, priv->xalign);
		break;
	case PROP_LABEL_YALIGN:
		g_value_set_float(value, priv->yalign);
		break;
	case PROP_LABEL_JUSTIFY:
		g_value_set_int(value, (int)priv->justify);
		break;
	case PROP_LABEL_WRAP:
		g_value_set_boolean(value, priv->wrap);
		break;
	case PROP_LABEL_WRAP_MODE:
		g_value_set_int(value, (int)priv->wrap_mode);
		break;
	case PROP_LABEL_ELLIPSIZE:
		g_value_set_int(value, (int)priv->ellipsize);
		break;
	case PROP_LABEL_MAX_WIDTH_CHARS:
		g_value_set_int(value, priv->max_width_chars);
		break;
	case PROP_LABEL_USE_MARKUP:
		g_value_set_boolean(value, priv->use_markup);
		break;
	case PROP_LABEL_WIDTH_CHARS:
		g_value_set_int(value, priv->max_width_chars);
		break;
	case PROP_LABEL_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	case PROP_LABEL_ATTRIBUTES:
		g_value_set_boxed(value, priv->attributes);
		break;
	case PROP_LABEL_SELECTABLE:
		g_value_set_boolean(value, priv->selectable);
		break;
	case PROP_LABEL_SINGLE_LINE_MODE:
		g_value_set_boolean(value, priv->single_line_mode);
		break;
	case PROP_LABEL_LINES:
		g_value_set_int(value, priv->lines);
		break;
	case PROP_LABEL_MNEMONIC_WIDGET:
		g_value_set_object(value, priv->mnemonic_widget);
		break;
	default:
		G_OBJECT_CLASS(gtk_label_parent_class)->get_property(object, prop_id, value,
								    pspec);
		break;
	}
}

static void gtk_label_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	GtkLabel *label = GTK_LABEL(widget);
	GtkLabelPrivate *priv = dtk_label_get_priv(label);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	label_ensure_metrics(label);
	int min = 0, nat = 0;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int pad = style->padding_left + style->padding_right;
		min = priv->metric_min_width + pad;
		nat = priv->metric_nat_width + pad;
		if (min < style->min_width)
			min = style->min_width;
		if (nat < min)
			nat = min;
	} else {
		int pad = style->padding_top + style->padding_bottom;
		if (priv->wrap && !priv->single_line_mode && for_size >= 0) {
			int avail = for_size - style->padding_left - style->padding_right;
			if (avail < 0)
				avail = 0;
			label_ensure_wrap(label, avail);
			int h = priv->wrap_height + pad;
			min = h;
			nat = h;
		} else {
			int h = priv->text && *priv->text ? priv->metric_full_height : 0;
			h += pad;
			min = h;
			nat = h;
		}
		if (min < style->min_height)
			min = style->min_height;
		if (nat < min)
			nat = min;
	}
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void label_append_range(GtkWidget *widget, GtkSnapshot *snapshot,
			       const char *text, int start, int len, const GdkRGBA *color,
			       float x, float y)
{
	char stack_buf[256];
	char *buf = stack_buf;
	if (len + 1 > (int)sizeof(stack_buf))
		buf = g_strndup(text + start, (gsize)len);
	else {
		memcpy(buf, text + start, (gsize)len);
		buf[len] = '\0';
	}
	dtk_widget_append_text(widget, snapshot, buf, color, x, y);
	if (buf != stack_buf)
		g_free(buf);
}

static void gtk_label_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkLabel *label = GTK_LABEL(widget);
	GtkLabelPrivate *priv = dtk_label_get_priv(label);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (!priv->text || !*priv->text)
		return;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pl = style->padding_left;
	int pt = style->padding_top;
	int cw = w - style->padding_left - style->padding_right;
	int ch = h - style->padding_top - style->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	gboolean markup_single = priv->use_markup && !priv->wrap && !priv->single_line_mode &&
				 priv->ellipsize == PANGO_ELLIPSIZE_NONE;
	if (markup_single) {
		int tw = 0, th = 0;
		label_markup_measure(label, &tw, &th);
		float x = (float)pl + roundf((float)(cw - tw) * priv->xalign);
		float y = (float)pt + roundf((float)(ch - th) * priv->yalign);
		if (x < (float)pl)
			x = (float)pl;
		if (y < (float)pt)
			y = (float)pt;
		label_markup_snapshot(widget, snapshot, label, &color, x, y);
		return;
	}
	const char *effective = label_effective_text(label);

	if (priv->wrap && !priv->single_line_mode) {
		label_ensure_wrap(label, cw);
		int n = priv->wrap_n_lines;
		if (n <= 0)
			return;
		int block_w = 0;
		for (int i = 0; i < n; i++) {
			if (priv->wrap_lines[i].width > block_w)
				block_w = priv->wrap_lines[i].width;
		}
		int line_h = dtk_widget_text_line_height(widget);
		int total_h = priv->wrap_height;
		float block_x = (float)pl + roundf((float)(cw - block_w) * priv->xalign);
		float y = (float)pt + roundf((float)(ch - total_h) * priv->yalign);
		if (block_x < (float)pl)
			block_x = (float)pl;
		if (y < (float)pt)
			y = (float)pt;
		graphene_rect_t clip =
			GRAPHENE_RECT_INIT((float)pl, (float)pt, (float)cw, (float)ch);
		gtk_snapshot_push_clip(snapshot, &clip);
		for (int i = 0; i < n; i++) {
			const struct DtkLabelLine *line = &priv->wrap_lines[i];
			float lx = block_x;
			if (priv->justify == GTK_JUSTIFY_CENTER)
				lx = block_x + roundf((float)(block_w - line->width) * 0.5f);
			else if (priv->justify == GTK_JUSTIFY_RIGHT ||
				 priv->justify == GTK_JUSTIFY_FILL)
				lx = block_x + (float)(block_w - line->width);
			if (line->len > 0)
				label_append_range(widget, snapshot, effective, line->start,
						   line->len, &color, lx,
						   y + (float)(i * line_h));
		}
		gtk_snapshot_pop(snapshot);
		return;
	}

	if (priv->ellipsize != PANGO_ELLIPSIZE_NONE) {
		label_ensure_ellipsize(label, cw);
		const char *draw_text = priv->ell_text ? priv->ell_text : "";
		int tw = 0, th = 0;
		if (*draw_text)
			dtk_widget_measure_text(widget, draw_text, &tw, &th);
		float x = (float)pl + roundf((float)(cw - tw) * priv->xalign);
		float y = (float)pt + roundf((float)(ch - th) * priv->yalign);
		if (x < (float)pl)
			x = (float)pl;
		if (y < (float)pt)
			y = (float)pt;
		graphene_rect_t clip =
			GRAPHENE_RECT_INIT((float)pl, (float)pt, (float)cw, (float)ch);
		gtk_snapshot_push_clip(snapshot, &clip);
		if (*draw_text)
			dtk_widget_append_text(widget, snapshot, draw_text, &color, x, y);
		gtk_snapshot_pop(snapshot);
		return;
	}

	/* Default single-line, unwrapped path (unchanged legacy geometry). */
	int tw = 0, th = 0;
	dtk_widget_measure_text(widget, effective, &tw, &th);
	float x = (float)pl + roundf((float)(cw - tw) * priv->xalign);
	float y = (float)pt + roundf((float)(ch - th) * priv->yalign);
	if (x < (float)pl)
		x = (float)pl;
	if (y < (float)pt)
		y = (float)pt;
	dtk_widget_append_text(widget, snapshot, effective, &color, x, y);
}

void gtk_label_set_attributes(GtkLabel *self, PangoAttrList *attrs)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->attributes == attrs)
		return;
	if (priv->attributes) {
		g_boxed_free(dtk_pango_attr_list_type(), priv->attributes);
		priv->attributes = NULL;
	}
	if (attrs)
		priv->attributes = g_boxed_copy(dtk_pango_attr_list_type(), attrs);
	dtk_widget_apply_font_attributes(GTK_WIDGET(self), priv->attributes);
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_ATTRIBUTES]);
}

PangoAttrList *gtk_label_get_attributes(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), NULL);
	return dtk_label_get_priv(self)->attributes;
}

static void gtk_label_finalize(GObject *object)
{
	GtkLabelPrivate *priv = dtk_label_get_priv(GTK_LABEL(object));
	g_free(priv->text);
	priv->text = NULL;
	g_clear_pointer(&priv->wrap_lines, g_free);
	g_clear_pointer(&priv->ell_text, g_free);
	label_clear_markup_cache(priv);
	g_clear_pointer(&priv->display_text, g_free);
	if (priv->attributes) {
		g_boxed_free(dtk_pango_attr_list_type(), priv->attributes);
		priv->attributes = NULL;
	}
	G_OBJECT_CLASS(gtk_label_parent_class)->finalize(object);
}

static void gtk_label_class_init(GtkLabelClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_label_set_property;
	object_class->get_property = gtk_label_get_property;
	object_class->finalize = gtk_label_finalize;
	widget_class->measure = gtk_label_measure;
	widget_class->snapshot = gtk_label_snapshot;
	widget_class->contains = NULL;
	gtk_widget_class_set_css_name(widget_class, "label");
	label_signals[SIG_ACTIVATE_LINK] =
		g_signal_new("activate-link", GTK_TYPE_LABEL,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
			     0,
			     g_signal_accumulator_true_handled, NULL, NULL,
			     G_TYPE_BOOLEAN, 1, G_TYPE_STRING);

	label_props[PROP_LABEL_TEXT] = g_param_spec_string("label", "Label", "Label text", "",
							   G_PARAM_READWRITE);
	label_props[PROP_LABEL_XALIGN] =
		g_param_spec_float("xalign", "X align", "Horizontal alignment", 0.0f, 1.0f, 0.5f,
				   G_PARAM_READWRITE);
	label_props[PROP_LABEL_YALIGN] =
		g_param_spec_float("yalign", "Y align", "Vertical alignment", 0.0f, 1.0f, 0.5f,
				   G_PARAM_READWRITE);
	label_props[PROP_LABEL_JUSTIFY] =
		g_param_spec_int("justify", "Justify", "Justification", GTK_JUSTIFY_LEFT,
				 GTK_JUSTIFY_FILL, GTK_JUSTIFY_LEFT, G_PARAM_READWRITE);
	label_props[PROP_LABEL_WRAP] =
		g_param_spec_boolean("wrap", "Wrap", "Wrap the text", FALSE,
				     G_PARAM_READWRITE);
	label_props[PROP_LABEL_WRAP_MODE] =
		g_param_spec_int("wrap-mode", "Wrap mode", "Wrap mode", PANGO_WRAP_WORD,
				 PANGO_WRAP_WORD_CHAR, PANGO_WRAP_WORD_CHAR,
				 G_PARAM_READWRITE);
	label_props[PROP_LABEL_ELLIPSIZE] =
		g_param_spec_int("ellipsize", "Ellipsize", "Ellipsize mode",
				 PANGO_ELLIPSIZE_NONE, PANGO_ELLIPSIZE_END,
				 PANGO_ELLIPSIZE_NONE, G_PARAM_READWRITE);
	label_props[PROP_LABEL_MAX_WIDTH_CHARS] =
		g_param_spec_int("max-width-chars", "Max width chars",
				 "Maximum natural width in characters", -1, 100000, -1,
				 G_PARAM_READWRITE);
	label_props[PROP_LABEL_USE_MARKUP] =
		g_param_spec_boolean("use-markup", "Use markup", "Interpret label as Pango markup",
				     FALSE, G_PARAM_READWRITE);
	label_props[PROP_LABEL_WIDTH_CHARS] =
		g_param_spec_int("width-chars", "Width chars",
				 "Natural width in characters", -1, 100000, -1,
				 G_PARAM_READWRITE);
	label_props[PROP_LABEL_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline",
				     "Interpret underscores as mnemonics", FALSE,
				     G_PARAM_READWRITE);
	label_props[PROP_LABEL_ATTRIBUTES] =
		g_param_spec_boxed("attributes", "Attributes", "Pango text attributes",
				   dtk_pango_attr_list_type(), G_PARAM_READWRITE);
	label_props[PROP_LABEL_SELECTABLE] =
		g_param_spec_boolean("selectable", "Selectable", "Whether the label is selectable",
				     FALSE, G_PARAM_READWRITE);
	label_props[PROP_LABEL_SINGLE_LINE_MODE] =
		g_param_spec_boolean("single-line-mode", "Single line mode",
				     "Whether the label is in single-line mode", FALSE,
				     G_PARAM_READWRITE);
	label_props[PROP_LABEL_LINES] =
		g_param_spec_int("lines", "Lines", "Maximum number of lines", -1, G_MAXINT, -1,
				 G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				 G_PARAM_EXPLICIT_NOTIFY);
	label_props[PROP_LABEL_MNEMONIC_WIDGET] =
		g_param_spec_object("mnemonic-widget", "Mnemonic widget",
				    "Widget activated by the label mnemonic", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				    G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, G_N_ELEMENTS(label_props), label_props);
}

static void gtk_label_init(GtkLabel *self)
{
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	priv->text = g_strdup("");
	priv->xalign = 0.5f;
	priv->yalign = 0.5f;
	priv->justify = GTK_JUSTIFY_LEFT;
	priv->wrap = FALSE;
	priv->wrap_mode = PANGO_WRAP_WORD_CHAR;
	priv->ellipsize = PANGO_ELLIPSIZE_NONE;
	priv->max_width_chars = -1;
	priv->use_underline = FALSE;
	priv->selectable = FALSE;
	priv->single_line_mode = FALSE;
	priv->lines = -1;
	priv->mnemonic_widget = NULL;
	priv->revision = 1;
}

GtkWidget *gtk_label_new(const char *str)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_LABEL, NULL);
	if (str)
		gtk_label_set_text(GTK_LABEL(widget), str);
	return widget;
}

void gtk_label_set_text(GtkLabel *self, const char *str)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (!str)
		str = "";
	if (g_strcmp0(priv->text, str) == 0)
		return;
	g_free(priv->text);
	priv->text = g_strdup(str);
	gboolean had_markup = priv->use_markup;
	priv->use_markup = FALSE;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (label_props[PROP_LABEL_TEXT])
		g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_TEXT]);
	if (had_markup && label_props[PROP_LABEL_USE_MARKUP])
		g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_USE_MARKUP]);
}

const char *gtk_label_get_text(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), NULL);
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->use_markup || priv->use_underline)
		return label_effective_text(self);
	return priv->text;
}

void gtk_label_set_label(GtkLabel *self, const char *str)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (!str)
		str = "";
	if (g_strcmp0(priv->text, str) == 0)
		return;
	g_free(priv->text);
	priv->text = g_strdup(str);
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (label_props[PROP_LABEL_TEXT])
		g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_TEXT]);
}

void gtk_label_set_markup(GtkLabel *self, const char *str)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (!str)
		str = "";
	gboolean changed = FALSE;
	if (g_strcmp0(priv->text, str) != 0) {
		g_free(priv->text);
		priv->text = g_strdup(str);
		changed = TRUE;
		if (label_props[PROP_LABEL_TEXT])
			g_object_notify_by_pspec(G_OBJECT(self),
						 label_props[PROP_LABEL_TEXT]);
	}
	if (!priv->use_markup) {
		priv->use_markup = TRUE;
		changed = TRUE;
		if (label_props[PROP_LABEL_USE_MARKUP])
			g_object_notify_by_pspec(G_OBJECT(self),
						 label_props[PROP_LABEL_USE_MARKUP]);
	}
	if (changed) {
		label_invalidate_caches(priv);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		gtk_widget_queue_draw(GTK_WIDGET(self));
	}
}

const char *gtk_label_get_label(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), NULL);
	return dtk_label_get_priv(self)->text;
}

void gtk_label_set_xalign(GtkLabel *self, float xalign)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (xalign < 0.0f)
		xalign = 0.0f;
	if (xalign > 1.0f)
		xalign = 1.0f;
	if (priv->xalign == xalign)
		return;
	priv->xalign = xalign;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

float gtk_label_get_xalign(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), 0.0f);
	return dtk_label_get_priv(self)->xalign;
}

void gtk_label_set_yalign(GtkLabel *self, float yalign)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (yalign < 0.0f)
		yalign = 0.0f;
	if (yalign > 1.0f)
		yalign = 1.0f;
	if (priv->yalign == yalign)
		return;
	priv->yalign = yalign;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

float gtk_label_get_yalign(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), 0.0f);
	return dtk_label_get_priv(self)->yalign;
}

void gtk_label_set_justify(GtkLabel *self, GtkJustification jtype)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->justify == jtype)
		return;
	priv->justify = jtype;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkJustification gtk_label_get_justify(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), GTK_JUSTIFY_LEFT);
	return dtk_label_get_priv(self)->justify;
}

void gtk_label_set_wrap(GtkLabel *self, gboolean wrap)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	wrap = wrap != FALSE;
	if (priv->wrap == wrap)
		return;
	priv->wrap = wrap;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_label_get_wrap(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), FALSE);
	return dtk_label_get_priv(self)->wrap;
}

void gtk_label_set_wrap_mode(GtkLabel *self, PangoWrapMode wrap_mode)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	if (wrap_mode != PANGO_WRAP_WORD && wrap_mode != PANGO_WRAP_CHAR &&
	    wrap_mode != PANGO_WRAP_WORD_CHAR)
		return;
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->wrap_mode == wrap_mode)
		return;
	priv->wrap_mode = wrap_mode;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

PangoWrapMode gtk_label_get_wrap_mode(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), PANGO_WRAP_WORD_CHAR);
	return dtk_label_get_priv(self)->wrap_mode;
}

void gtk_label_set_ellipsize(GtkLabel *self, PangoEllipsizeMode mode)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	if (mode != PANGO_ELLIPSIZE_NONE && mode != PANGO_ELLIPSIZE_START &&
	    mode != PANGO_ELLIPSIZE_MIDDLE && mode != PANGO_ELLIPSIZE_END)
		return;
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->ellipsize == mode)
		return;
	priv->ellipsize = mode;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

PangoEllipsizeMode gtk_label_get_ellipsize(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), PANGO_ELLIPSIZE_NONE);
	return dtk_label_get_priv(self)->ellipsize;
}

void gtk_label_set_max_width_chars(GtkLabel *self, int n_chars)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	if (n_chars < 1)
		n_chars = -1;
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->max_width_chars == n_chars)
		return;
	priv->max_width_chars = n_chars;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

int gtk_label_get_max_width_chars(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), -1);
	return dtk_label_get_priv(self)->max_width_chars;
}

void gtk_label_set_use_markup(GtkLabel *self, gboolean use_markup)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	use_markup = use_markup != FALSE;
	if (priv->use_markup == use_markup)
		return;
	priv->use_markup = use_markup;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (label_props[PROP_LABEL_USE_MARKUP])
		g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_USE_MARKUP]);
}

gboolean gtk_label_get_use_markup(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), FALSE);
	return dtk_label_get_priv(self)->use_markup;
}

void gtk_label_set_use_underline(GtkLabel *self, gboolean use_underline)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	use_underline = use_underline != FALSE;
	if (priv->use_underline == use_underline)
		return;
	priv->use_underline = use_underline;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (label_props[PROP_LABEL_USE_UNDERLINE])
		g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_USE_UNDERLINE]);
}

gboolean gtk_label_get_use_underline(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), FALSE);
	return dtk_label_get_priv(self)->use_underline;
}

void gtk_label_set_selectable(GtkLabel *self, gboolean selectable)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	selectable = selectable != FALSE;
	if (priv->selectable == selectable)
		return;
	priv->selectable = selectable;
	gtk_widget_set_can_focus(GTK_WIDGET(self), selectable);
	if (selectable)
		gtk_widget_add_css_class(GTK_WIDGET(self), "selectable");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(self), "selectable");
	g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_SELECTABLE]);
}

gboolean gtk_label_get_selectable(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), FALSE);
	return dtk_label_get_priv(self)->selectable;
}

void gtk_label_set_single_line_mode(GtkLabel *self, gboolean single_line_mode)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	single_line_mode = single_line_mode != FALSE;
	if (priv->single_line_mode == single_line_mode)
		return;
	priv->single_line_mode = single_line_mode;
	label_invalidate_caches(priv);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (label_props[PROP_LABEL_SINGLE_LINE_MODE])
		g_object_notify_by_pspec(G_OBJECT(self), label_props[PROP_LABEL_SINGLE_LINE_MODE]);
}

gboolean gtk_label_get_single_line_mode(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), FALSE);
	return dtk_label_get_priv(self)->single_line_mode;
}
