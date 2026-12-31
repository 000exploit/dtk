/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkInscription — compact label with sizing hints, alignment,
 * text-overflow ellipsizing and plain-text markup fallback.
 */
#include "gtk-private.h"

#include <gtk/gtkinscription.h>

#include <math.h>
#include <string.h>

struct _GtkInscription {
	GtkWidget parent_instance;
};

typedef struct {
	char *text;
	char *markup;
	GtkInscriptionOverflow overflow;
	PangoWrapMode wrap_mode;
	guint min_chars;
	guint nat_chars;
	guint min_lines;
	guint nat_lines;
	float xalign;
	float yalign;
	gboolean use_underline;
} GtkInscriptionPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkInscription, gtk_inscription, GTK_TYPE_WIDGET)

typedef enum {
	PROP_INS_0 = 3500,
	PROP_INS_TEXT,
	PROP_INS_MARKUP,
	PROP_INS_OVERFLOW,
	PROP_INS_WRAP_MODE,
	PROP_INS_MIN_CHARS,
	PROP_INS_NAT_CHARS,
	PROP_INS_MIN_LINES,
	PROP_INS_NAT_LINES,
	PROP_INS_XALIGN,
	PROP_INS_YALIGN,
	PROP_INS_USE_UNDERLINE,
	N_INS_PROPS
} InsProp;

static GParamSpec *ins_props[N_INS_PROPS];

static GtkInscriptionPrivate *ins_priv(GtkInscription *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_INSCRIPTION);
}

/* Strip simple Pango markup and decode the common entities. */
static char *strip_markup(const char *markup)
{
	if (!markup)
		return g_strdup("");
	GString *out = g_string_new(NULL);
	const char *p = markup;
	while (*p) {
		if (*p == '<') {
			const char *end = strchr(p, '>');
			if (end) {
				p = end + 1;
				continue;
			}
		}
		if (*p == '&') {
			if (strncmp(p, "&amp;", 5) == 0) {
				g_string_append_c(out, '&');
				p += 5;
				continue;
			}
			if (strncmp(p, "&lt;", 4) == 0) {
				g_string_append_c(out, '<');
				p += 4;
				continue;
			}
			if (strncmp(p, "&gt;", 4) == 0) {
				g_string_append_c(out, '>');
				p += 4;
				continue;
			}
			if (strncmp(p, "&quot;", 6) == 0) {
				g_string_append_c(out, '"');
				p += 6;
				continue;
			}
			if (strncmp(p, "&apos;", 6) == 0) {
				g_string_append_c(out, '\'');
				p += 6;
				continue;
			}
		}
		g_string_append_c(out, *p++);
	}
	return g_string_free(out, FALSE);
}

static void ins_set_text_internal(GtkInscription *self, const char *text, const char *markup)
{
	GtkInscriptionPrivate *priv = ins_priv(self);
	gboolean text_changed = g_strcmp0(priv->text, text) != 0;
	gboolean markup_changed = g_strcmp0(priv->markup, markup) != 0;
	if (!text_changed && !markup_changed)
		return;
	g_free(priv->text);
	g_free(priv->markup);
	priv->text = g_strdup(text ? text : "");
	priv->markup = markup ? g_strdup(markup) : NULL;
	if (text_changed)
		g_object_notify_by_pspec(G_OBJECT(self), ins_props[PROP_INS_TEXT]);
	if (markup_changed)
		g_object_notify_by_pspec(G_OBJECT(self), ins_props[PROP_INS_MARKUP]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void ins_set_uint(GtkInscription *self, guint *field, guint value, GParamSpec *pspec)
{
	if (*field == value)
		return;
	*field = value;
	g_object_notify_by_pspec(G_OBJECT(self), pspec);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void ins_set_float(GtkInscription *self, float *field, float value, GParamSpec *pspec)
{
	if (value < 0.0f)
		value = 0.0f;
	if (value > 1.0f)
		value = 1.0f;
	if (*field == value)
		return;
	*field = value;
	g_object_notify_by_pspec(G_OBJECT(self), pspec);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void gtk_inscription_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	GtkInscription *self = GTK_INSCRIPTION(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_INS_TEXT:
		gtk_inscription_set_text(self, g_value_get_string(value));
		break;
	case PROP_INS_MARKUP:
		gtk_inscription_set_markup(self, g_value_get_string(value));
		break;
	case PROP_INS_OVERFLOW:
		gtk_inscription_set_text_overflow(self,
						  (GtkInscriptionOverflow)g_value_get_int(value));
		break;
	case PROP_INS_WRAP_MODE:
		gtk_inscription_set_wrap_mode(self, (PangoWrapMode)g_value_get_int(value));
		break;
	case PROP_INS_MIN_CHARS:
		gtk_inscription_set_min_chars(self, g_value_get_uint(value));
		break;
	case PROP_INS_NAT_CHARS:
		gtk_inscription_set_nat_chars(self, g_value_get_uint(value));
		break;
	case PROP_INS_MIN_LINES:
		gtk_inscription_set_min_lines(self, g_value_get_uint(value));
		break;
	case PROP_INS_NAT_LINES:
		gtk_inscription_set_nat_lines(self, g_value_get_uint(value));
		break;
	case PROP_INS_XALIGN:
		gtk_inscription_set_xalign(self, g_value_get_float(value));
		break;
	case PROP_INS_USE_UNDERLINE:
		gtk_inscription_set_use_underline(self, g_value_get_boolean(value));
		break;
	case PROP_INS_YALIGN:
		gtk_inscription_set_yalign(self, g_value_get_float(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_inscription_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	GtkInscription *self = GTK_INSCRIPTION(object);
	GtkInscriptionPrivate *priv = ins_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_INS_TEXT:
		g_value_set_string(value, priv->text);
		break;
	case PROP_INS_MARKUP:
		g_value_set_string(value, priv->markup);
		break;
	case PROP_INS_OVERFLOW:
		g_value_set_int(value, (int)priv->overflow);
		break;
	case PROP_INS_WRAP_MODE:
		g_value_set_int(value, (int)priv->wrap_mode);
		break;
	case PROP_INS_MIN_CHARS:
		g_value_set_uint(value, priv->min_chars);
		break;
	case PROP_INS_NAT_CHARS:
		g_value_set_uint(value, priv->nat_chars);
		break;
	case PROP_INS_MIN_LINES:
		g_value_set_uint(value, priv->min_lines);
		break;
	case PROP_INS_NAT_LINES:
		g_value_set_uint(value, priv->nat_lines);
		break;
	case PROP_INS_XALIGN:
		g_value_set_float(value, priv->xalign);
		break;
	case PROP_INS_YALIGN:
		g_value_set_float(value, priv->yalign);
		break;
	case PROP_INS_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_inscription_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				    int *minimum, int *natural, int *minimum_baseline,
				    int *natural_baseline)
{
	(void)for_size;
	GtkInscription *self = GTK_INSCRIPTION(widget);
	GtkInscriptionPrivate *priv = ins_priv(self);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int char_w = 0;
	dtk_widget_measure_text(widget, "0", &char_w, NULL);
	if (char_w <= 0)
		char_w = 8;
	int line_h = dtk_widget_text_line_height(widget);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int pad = (style ? style->padding_left + style->padding_right : 0);
		int min = (int)priv->min_chars * char_w;
		int nat = (int)(priv->min_chars > priv->nat_chars ? priv->min_chars :
							     priv->nat_chars) *
			  char_w;
		if (priv->min_chars == 0 && priv->nat_chars == 0) {
			min = 0;
			nat = 0;
		}
		min += pad;
		nat += pad;
		if (style && style->min_width > 0 && min < style->min_width)
			min = style->min_width;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int pad = (style ? style->padding_top + style->padding_bottom : 0);
		int min = (int)priv->min_lines * line_h;
		int nat = (int)(priv->min_lines > priv->nat_lines ? priv->min_lines :
							    priv->nat_lines) *
			  line_h;
		if (priv->min_lines == 0 && priv->nat_lines == 0) {
			min = 0;
			nat = 0;
		}
		min += pad;
		nat += pad;
		if (style && style->min_height > 0 && min < style->min_height)
			min = style->min_height;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static const char *ins_utf8_ptr(const char *text, int char_offset)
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

static char *ins_strip_mnemonic(const char *text)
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

/* Build an ellipsized string fitting into max_width pixels. */
static char *ins_ellipsize(GtkWidget *widget, const char *text, int max_width,
			   GtkInscriptionOverflow overflow)
{
	int len = (int)g_utf8_strlen(text, -1);
	int w = 0, h = 0;
	dtk_widget_measure_text(widget, text, &w, &h);
	if (w <= max_width)
		return g_strdup(text);
	if (max_width <= 0)
		return g_strdup("");
	const char *ellipsis = "...";
	int ell_w = 0, dummy = 0;
	dtk_widget_measure_text(widget, ellipsis, &ell_w, &dummy);
	if (max_width <= ell_w)
		return g_strdup(ellipsis);
	char *best = NULL;
	for (int keep = 0; keep <= len; keep++) {
		char *candidate = NULL;
		if (overflow == GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_START) {
			const char *start = ins_utf8_ptr(text, len - keep);
			candidate = g_strconcat(ellipsis, start, NULL);
		} else if (overflow == GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_MIDDLE) {
			int left = (keep + 1) / 2;
			int right = keep - left;
			const char *lend = ins_utf8_ptr(text, left);
			char *l = g_strndup(text, (gsize)(lend - text));
			const char *rstart = ins_utf8_ptr(text, len - right);
			candidate = g_strconcat(l, ellipsis, rstart, NULL);
			g_free(l);
		} else {
			const char *lend = ins_utf8_ptr(text, keep);
			char *l = g_strndup(text, (gsize)(lend - text));
			candidate = g_strconcat(l, ellipsis, NULL);
			g_free(l);
		}
		int cw = 0, ch = 0;
		dtk_widget_measure_text(widget, candidate, &cw, &ch);
		if (cw <= max_width) {
			g_free(best);
			best = candidate;
		} else {
			g_free(candidate);
			break;
		}
	}
	return best ? best : g_strdup(ellipsis);
}

static void gtk_inscription_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkInscription *self = GTK_INSCRIPTION(widget);
	GtkInscriptionPrivate *priv = ins_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int pl = style ? style->padding_left : 0;
	int pr = style ? style->padding_right : 0;
	int pt = style ? style->padding_top : 0;
	int pb = style ? style->padding_bottom : 0;
	int inner_w = w - pl - pr;
	int inner_h = h - pt - pb;
	if (inner_w <= 0 || inner_h <= 0)
		return;
	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	char *display = priv->use_underline ? ins_strip_mnemonic(priv->text) :
					      g_strdup(priv->text ? priv->text : "");
	const char *text = display;
	char *draw_text = NULL;
	if (priv->overflow != GTK_INSCRIPTION_OVERFLOW_CLIP)
		draw_text = ins_ellipsize(widget, text, inner_w, priv->overflow);
	else
		draw_text = g_strdup(text);
	g_free(display);
	int tw = 0, th = 0;
	if (*draw_text)
		dtk_widget_measure_text(widget, draw_text, &tw, &th);
	float x = (float)pl + roundf((float)(inner_w - tw) * priv->xalign);
	float y = (float)pt + roundf((float)(inner_h - th) * priv->yalign);
	if (y < (float)pt)
		y = (float)pt;
	if (x < (float)pl)
		x = (float)pl;
	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)pl, (float)pt, (float)inner_w,
						  (float)inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	if (*draw_text)
		dtk_widget_append_text(widget, snapshot, draw_text, &color, x, y);
	gtk_snapshot_pop(snapshot);
	g_free(draw_text);
}

static void gtk_inscription_finalize(GObject *object)
{
	GtkInscriptionPrivate *priv = ins_priv(GTK_INSCRIPTION(object));
	g_free(priv->text);
	g_free(priv->markup);
	priv->text = NULL;
	priv->markup = NULL;
	G_OBJECT_CLASS(gtk_inscription_parent_class)->finalize(object);
}

static void gtk_inscription_class_init(GtkInscriptionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_inscription_set_property;
	object_class->get_property = gtk_inscription_get_property;
	object_class->finalize = gtk_inscription_finalize;
	widget_class->measure = gtk_inscription_measure;
	widget_class->snapshot = gtk_inscription_snapshot;
	gtk_widget_class_set_css_name(widget_class, "label");

	ins_props[PROP_INS_TEXT] =
		g_param_spec_string("text", "Text", "Text", "", G_PARAM_READWRITE);
	ins_props[PROP_INS_MARKUP] =
		g_param_spec_string("markup", "Markup", "Markup", NULL, G_PARAM_READWRITE);
	ins_props[PROP_INS_OVERFLOW] =
		g_param_spec_int("text-overflow", "Text overflow", "Overflow mode", 0, 3,
				 GTK_INSCRIPTION_OVERFLOW_CLIP, G_PARAM_READWRITE);
	ins_props[PROP_INS_WRAP_MODE] =
		g_param_spec_int("wrap-mode", "Wrap mode", "Wrap mode", 0, 2, PANGO_WRAP_WORD_CHAR,
				 G_PARAM_READWRITE);
	ins_props[PROP_INS_MIN_CHARS] =
		g_param_spec_uint("min-chars", "Min chars", "Minimum characters", 0, 100000, 3,
				  G_PARAM_READWRITE);
	ins_props[PROP_INS_NAT_CHARS] =
		g_param_spec_uint("nat-chars", "Nat chars", "Natural characters", 0, 100000, 0,
				  G_PARAM_READWRITE);
	ins_props[PROP_INS_MIN_LINES] =
		g_param_spec_uint("min-lines", "Min lines", "Minimum lines", 0, 100000, 1,
				  G_PARAM_READWRITE);
	ins_props[PROP_INS_NAT_LINES] =
		g_param_spec_uint("nat-lines", "Nat lines", "Natural lines", 0, 100000, 0,
				  G_PARAM_READWRITE);
	ins_props[PROP_INS_XALIGN] =
		g_param_spec_float("xalign", "X align", "Horizontal alignment", 0.0f, 1.0f, 0.0f,
				   G_PARAM_READWRITE);
	ins_props[PROP_INS_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline",
				     "Interpret underscores as mnemonics", FALSE,
				     G_PARAM_READWRITE);
	ins_props[PROP_INS_YALIGN] =
		g_param_spec_float("yalign", "Y align", "Vertical alignment", 0.0f, 1.0f, 0.5f,
				   G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_INS_PROPS, ins_props);
}

static void gtk_inscription_init(GtkInscription *self)
{
	GtkInscriptionPrivate *priv = ins_priv(self);
	priv->text = g_strdup("");
	priv->markup = NULL;
	priv->overflow = GTK_INSCRIPTION_OVERFLOW_CLIP;
	priv->wrap_mode = PANGO_WRAP_WORD_CHAR;
	priv->min_chars = 3;
	priv->nat_chars = 0;
	priv->min_lines = 1;
	priv->nat_lines = 0;
	priv->xalign = 0.0f;
	priv->yalign = 0.5f;
}

GtkWidget *gtk_inscription_new(const char *text)
{
	return g_object_new(GTK_TYPE_INSCRIPTION, "text", text ? text : "", NULL);
}

const char *gtk_inscription_get_text(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), NULL);
	return ins_priv(self)->text;
}

void gtk_inscription_set_text(GtkInscription *self, const char *text)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_text_internal(self, text, NULL);
}

PangoAttrList *gtk_inscription_get_attributes(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), NULL);
	return NULL;
}

void gtk_inscription_set_attributes(GtkInscription *self, PangoAttrList *attrs)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	(void)attrs;
}

void gtk_inscription_set_markup(GtkInscription *self, const char *markup)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	char *plain = strip_markup(markup);
	ins_set_text_internal(self, plain, markup);
	g_free(plain);
}

const char *gtk_inscription_get_markup(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), NULL);
	return ins_priv(self)->markup;
}

GtkInscriptionOverflow gtk_inscription_get_text_overflow(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), GTK_INSCRIPTION_OVERFLOW_CLIP);
	return ins_priv(self)->overflow;
}

void gtk_inscription_set_text_overflow(GtkInscription *self, GtkInscriptionOverflow overflow)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	GtkInscriptionPrivate *priv = ins_priv(self);
	if (priv->overflow == overflow)
		return;
	priv->overflow = overflow;
	g_object_notify_by_pspec(G_OBJECT(self), ins_props[PROP_INS_OVERFLOW]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

PangoWrapMode gtk_inscription_get_wrap_mode(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), PANGO_WRAP_WORD_CHAR);
	return ins_priv(self)->wrap_mode;
}

void gtk_inscription_set_wrap_mode(GtkInscription *self, PangoWrapMode wrap_mode)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	GtkInscriptionPrivate *priv = ins_priv(self);
	if (priv->wrap_mode == wrap_mode)
		return;
	priv->wrap_mode = wrap_mode;
	g_object_notify_by_pspec(G_OBJECT(self), ins_props[PROP_INS_WRAP_MODE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

guint gtk_inscription_get_min_chars(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), 0);
	return ins_priv(self)->min_chars;
}

void gtk_inscription_set_min_chars(GtkInscription *self, guint min_chars)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_uint(self, &ins_priv(self)->min_chars, min_chars,
		     ins_props[PROP_INS_MIN_CHARS]);
}

guint gtk_inscription_get_nat_chars(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), 0);
	return ins_priv(self)->nat_chars;
}

void gtk_inscription_set_nat_chars(GtkInscription *self, guint nat_chars)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_uint(self, &ins_priv(self)->nat_chars, nat_chars,
		     ins_props[PROP_INS_NAT_CHARS]);
}

guint gtk_inscription_get_min_lines(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), 0);
	return ins_priv(self)->min_lines;
}

void gtk_inscription_set_min_lines(GtkInscription *self, guint min_lines)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_uint(self, &ins_priv(self)->min_lines, min_lines,
		     ins_props[PROP_INS_MIN_LINES]);
}

guint gtk_inscription_get_nat_lines(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), 0);
	return ins_priv(self)->nat_lines;
}

void gtk_inscription_set_nat_lines(GtkInscription *self, guint nat_lines)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_uint(self, &ins_priv(self)->nat_lines, nat_lines,
		     ins_props[PROP_INS_NAT_LINES]);
}

float gtk_inscription_get_xalign(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), 0.0f);
	return ins_priv(self)->xalign;
}

void gtk_inscription_set_xalign(GtkInscription *self, float xalign)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_float(self, &ins_priv(self)->xalign, xalign, ins_props[PROP_INS_XALIGN]);
}

float gtk_inscription_get_yalign(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), 0.0f);
	return ins_priv(self)->yalign;
}

void gtk_inscription_set_yalign(GtkInscription *self, float yalign)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	ins_set_float(self, &ins_priv(self)->yalign, yalign, ins_props[PROP_INS_YALIGN]);
}

void gtk_inscription_set_use_underline(GtkInscription *self, gboolean use_underline)
{
	g_return_if_fail(GTK_IS_INSCRIPTION(self));
	GtkInscriptionPrivate *priv = ins_priv(self);
	use_underline = use_underline != FALSE;
	if (priv->use_underline == use_underline)
		return;
	priv->use_underline = use_underline;
	g_object_notify_by_pspec(G_OBJECT(self), ins_props[PROP_INS_USE_UNDERLINE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_inscription_get_use_underline(GtkInscription *self)
{
	g_return_val_if_fail(GTK_IS_INSCRIPTION(self), FALSE);
	return ins_priv(self)->use_underline;
}
