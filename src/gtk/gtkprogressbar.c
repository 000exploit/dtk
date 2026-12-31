/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkProgressBar — trough/fill bar with optional centered text and
 * pulse/activity mode. Painted through the shared CSS style contract with
 * DtkStyle fallback colors.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <math.h>

struct _GtkProgressBar {
	GtkWidget parent_instance;
};

typedef struct {
	double fraction;
	char *text;
	gboolean show_text;
	gboolean inverted;
	double pulse_step;
	double pulse_phase;
	gboolean pulsing;
} GtkProgressBarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkProgressBar, gtk_progress_bar, GTK_TYPE_WIDGET)

typedef enum {
	PROP_PROGRESS_0 = 1100,
	PROP_PROGRESS_FRACTION,
	PROP_PROGRESS_TEXT,
	PROP_PROGRESS_SHOW_TEXT,
	PROP_PROGRESS_INVERTED,
	PROP_PROGRESS_PULSE_STEP,
	N_PROGRESS_PROPS
} ProgressProp;

static GParamSpec *progress_props[N_PROGRESS_PROPS];

static GtkProgressBarPrivate *progress_priv(GtkProgressBar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_PROGRESS_BAR);
}

void gtk_progress_bar_set_fraction(GtkProgressBar *pbar, double fraction)
{
	g_return_if_fail(GTK_IS_PROGRESS_BAR(pbar));
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	if (fraction < 0.0)
		fraction = 0.0;
	if (fraction > 1.0)
		fraction = 1.0;
	if (priv->fraction == fraction && !priv->pulsing)
		return;
	priv->fraction = fraction;
	priv->pulsing = FALSE;
	priv->pulse_phase = 0.0;
	g_object_notify_by_pspec(G_OBJECT(pbar), progress_props[PROP_PROGRESS_FRACTION]);
	gtk_widget_queue_draw(GTK_WIDGET(pbar));
}

double gtk_progress_bar_get_fraction(GtkProgressBar *pbar)
{
	g_return_val_if_fail(GTK_IS_PROGRESS_BAR(pbar), 0.0);
	return progress_priv(pbar)->fraction;
}

void gtk_progress_bar_set_text(GtkProgressBar *pbar, const char *text)
{
	g_return_if_fail(GTK_IS_PROGRESS_BAR(pbar));
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	if (g_strcmp0(priv->text, text) == 0)
		return;
	g_free(priv->text);
	priv->text = g_strdup(text);
	g_object_notify_by_pspec(G_OBJECT(pbar), progress_props[PROP_PROGRESS_TEXT]);
	gtk_widget_queue_resize(GTK_WIDGET(pbar));
	gtk_widget_queue_draw(GTK_WIDGET(pbar));
}

const char *gtk_progress_bar_get_text(GtkProgressBar *pbar)
{
	g_return_val_if_fail(GTK_IS_PROGRESS_BAR(pbar), NULL);
	return progress_priv(pbar)->text;
}

void gtk_progress_bar_set_show_text(GtkProgressBar *pbar, gboolean show_text)
{
	g_return_if_fail(GTK_IS_PROGRESS_BAR(pbar));
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	gboolean v = show_text != FALSE;
	if (priv->show_text == v)
		return;
	priv->show_text = v;
	g_object_notify_by_pspec(G_OBJECT(pbar), progress_props[PROP_PROGRESS_SHOW_TEXT]);
	gtk_widget_queue_resize(GTK_WIDGET(pbar));
	gtk_widget_queue_draw(GTK_WIDGET(pbar));
}

gboolean gtk_progress_bar_get_show_text(GtkProgressBar *pbar)
{
	g_return_val_if_fail(GTK_IS_PROGRESS_BAR(pbar), FALSE);
	return progress_priv(pbar)->show_text;
}

void gtk_progress_bar_set_inverted(GtkProgressBar *pbar, gboolean inverted)
{
	g_return_if_fail(GTK_IS_PROGRESS_BAR(pbar));
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	gboolean v = inverted != FALSE;
	if (priv->inverted == v)
		return;
	priv->inverted = v;
	g_object_notify_by_pspec(G_OBJECT(pbar), progress_props[PROP_PROGRESS_INVERTED]);
	gtk_widget_queue_draw(GTK_WIDGET(pbar));
}

gboolean gtk_progress_bar_get_inverted(GtkProgressBar *pbar)
{
	g_return_val_if_fail(GTK_IS_PROGRESS_BAR(pbar), FALSE);
	return progress_priv(pbar)->inverted;
}

void gtk_progress_bar_set_pulse_step(GtkProgressBar *pbar, double fraction)
{
	g_return_if_fail(GTK_IS_PROGRESS_BAR(pbar));
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	if (fraction < 0.0)
		fraction = 0.0;
	if (fraction > 1.0)
		fraction = 1.0;
	if (priv->pulse_step == fraction)
		return;
	priv->pulse_step = fraction;
	g_object_notify_by_pspec(G_OBJECT(pbar), progress_props[PROP_PROGRESS_PULSE_STEP]);
}

double gtk_progress_bar_get_pulse_step(GtkProgressBar *pbar)
{
	g_return_val_if_fail(GTK_IS_PROGRESS_BAR(pbar), 0.1);
	return progress_priv(pbar)->pulse_step;
}

void gtk_progress_bar_pulse(GtkProgressBar *pbar)
{
	g_return_if_fail(GTK_IS_PROGRESS_BAR(pbar));
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	priv->pulsing = TRUE;
	priv->pulse_phase += priv->pulse_step;
	if (priv->pulse_phase > 1.0)
		priv->pulse_phase -= floor(priv->pulse_phase);
	if (priv->pulse_phase < 0.0)
		priv->pulse_phase = 0.0;
	gtk_widget_queue_draw(GTK_WIDGET(pbar));
}

static void gtk_progress_bar_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	(void)for_size;
	GtkProgressBar *pbar = GTK_PROGRESS_BAR(widget);
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int min_w = 152, min_h = 4;
	dtk_wx_min_size(widget, 152, 4, &min_w, &min_h);
	int tw = 0, th = 0;
	if (priv->show_text && priv->text && *priv->text)
		dtk_widget_measure_text(widget, priv->text, &tw, &th);
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min = min_w + pl + pr;
		nat = min;
		if (priv->show_text && priv->text && *priv->text) {
			int text_w = tw + pl + pr + 8;
			if (text_w > nat)
				nat = text_w;
		}
	} else {
		min = min_h + pt + pb;
		if (priv->show_text && priv->text && *priv->text) {
			int text_h = th + pt + pb;
			if (text_h > min)
				min = text_h;
		}
		nat = min;
	}
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_progress_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkProgressBar *pbar = GTK_PROGRESS_BAR(widget);
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	guint32 trough_bg = dtk_style_token_color(
		insensitive ? "dtk_button_disabled_bg" : "dtk_progress_trough_bg",
		insensitive ? style->button_disabled_bg : style->button_border);
	guint32 trough_border = dtk_style_token_color(
		insensitive ? "dtk_button_disabled_border" : "dtk_progress_trough_border",
		insensitive ? style->button_disabled_border : style->button_border);
	float radius = css && css->radius_set ? css->radius : 3.0f;
	dtk_wx_paint_box(widget, snapshot, radius, trough_bg, trough_border);
	guint32 fill_color = insensitive ?
				     dtk_style_token_color("dtk_button_disabled_bg",
							   style->fg_disabled) :
				     dtk_style_token_color("dtk_progress_fill",
							   style->accent);
	float fill_radius = radius;
	/* GTK paints the progress fill at the full trough thickness. */
	if (!insensitive && priv->pulsing) {
		float block_w = w * 0.25f;
		if (block_w < 8.0f)
			block_w = w;
		float bx = (w - block_w) * (float)priv->pulse_phase;
		if (priv->inverted)
			bx = w - block_w - bx;
		dtk_wx_draw_rounded(snapshot, bx, 0.0f, block_w, h, fill_radius,
				    fill_color);
	} else if (!insensitive && priv->fraction > 0.0) {
		float fw = w * (float)priv->fraction;
		float fx = priv->inverted ? w - fw : 0.0f;
		dtk_wx_draw_rounded(snapshot, fx, 0.0f, fw, h, fill_radius, fill_color);
	}
	if (priv->show_text && priv->text && *priv->text) {
		int tw = 0, th = 0;
		dtk_widget_measure_text(widget, priv->text, &tw, &th);
		GdkRGBA color;
		gtk_widget_get_color(widget, &color);
		float tx = roundf((w - (float)tw) * 0.5f);
		float ty = roundf((h - (float)th) * 0.5f);
		dtk_widget_append_text(widget, snapshot, priv->text, &color, tx, ty);
	}
}

static void gtk_progress_bar_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkProgressBar *pbar = GTK_PROGRESS_BAR(object);
	switch (prop_id) {
	case PROP_PROGRESS_FRACTION:
		gtk_progress_bar_set_fraction(pbar, g_value_get_double(value));
		break;
	case PROP_PROGRESS_TEXT:
		gtk_progress_bar_set_text(pbar, g_value_get_string(value));
		break;
	case PROP_PROGRESS_SHOW_TEXT:
		gtk_progress_bar_set_show_text(pbar, g_value_get_boolean(value));
		break;
	case PROP_PROGRESS_INVERTED:
		gtk_progress_bar_set_inverted(pbar, g_value_get_boolean(value));
		break;
	case PROP_PROGRESS_PULSE_STEP:
		gtk_progress_bar_set_pulse_step(pbar, g_value_get_double(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_progress_bar_parent_class)->set_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_progress_bar_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	GtkProgressBar *pbar = GTK_PROGRESS_BAR(object);
	GtkProgressBarPrivate *priv = progress_priv(pbar);
	switch (prop_id) {
	case PROP_PROGRESS_FRACTION:
		g_value_set_double(value, priv->fraction);
		break;
	case PROP_PROGRESS_TEXT:
		g_value_set_string(value, priv->text);
		break;
	case PROP_PROGRESS_SHOW_TEXT:
		g_value_set_boolean(value, priv->show_text);
		break;
	case PROP_PROGRESS_INVERTED:
		g_value_set_boolean(value, priv->inverted);
		break;
	case PROP_PROGRESS_PULSE_STEP:
		g_value_set_double(value, priv->pulse_step);
		break;
	default:
		G_OBJECT_CLASS(gtk_progress_bar_parent_class)->get_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_progress_bar_finalize(GObject *object)
{
	GtkProgressBarPrivate *priv = progress_priv(GTK_PROGRESS_BAR(object));
	g_free(priv->text);
	G_OBJECT_CLASS(gtk_progress_bar_parent_class)->finalize(object);
}

static void gtk_progress_bar_class_init(GtkProgressBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_progress_bar_set_property;
	object_class->get_property = gtk_progress_bar_get_property;
	object_class->finalize = gtk_progress_bar_finalize;
	widget_class->measure = gtk_progress_bar_measure;
	widget_class->snapshot = gtk_progress_bar_snapshot;
	gtk_widget_class_set_css_name(widget_class, "progressbar");

	progress_props[PROP_PROGRESS_FRACTION] =
		g_param_spec_double("fraction", "Fraction", "Progress fraction", 0.0, 1.0, 0.0,
				    G_PARAM_READWRITE);
	progress_props[PROP_PROGRESS_TEXT] =
		g_param_spec_string("text", "Text", "Progress text", NULL, G_PARAM_READWRITE);
	progress_props[PROP_PROGRESS_SHOW_TEXT] =
		g_param_spec_boolean("show-text", "Show text", "Show text", FALSE,
				     G_PARAM_READWRITE);
	progress_props[PROP_PROGRESS_INVERTED] =
		g_param_spec_boolean("inverted", "Inverted", "Fill from the end", FALSE,
				     G_PARAM_READWRITE);
	progress_props[PROP_PROGRESS_PULSE_STEP] =
		g_param_spec_double("pulse-step", "Pulse step", "Pulse step", 0.0, 1.0, 0.1,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PROGRESS_PROPS, progress_props);
}

static void gtk_progress_bar_init(GtkProgressBar *self)
{
	GtkProgressBarPrivate *priv = progress_priv(self);
	priv->fraction = 0.0;
	priv->text = NULL;
	priv->show_text = FALSE;
	priv->inverted = FALSE;
	priv->pulse_step = 0.1;
	priv->pulse_phase = 0.0;
	priv->pulsing = FALSE;
}

GtkWidget *gtk_progress_bar_new(void)
{
	return g_object_new(GTK_TYPE_PROGRESS_BAR, NULL);
}
