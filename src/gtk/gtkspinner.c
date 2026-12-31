/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSpinner — activity spinner driven by the shared frame-clock timeline
 * only while mapped and spinning. No per-widget GLib timeout is created.
 */
#include "gtk-private.h"
#include "dtk-animation.h"
#include "gtk-widgets-private.h"

#include <math.h>

struct _GtkSpinner {
	GtkWidget parent_instance;
};

typedef struct {
	gboolean spinning;
	int size;
	DtkTimeline *timeline;
	int phase;
} GtkSpinnerPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkSpinner, gtk_spinner, GTK_TYPE_WIDGET)

typedef enum {
	PROP_SPINNER_0 = 1200,
	PROP_SPINNER_SPINNING,
	N_SPINNER_PROPS
} SpinnerProp;

static GParamSpec *spinner_props[N_SPINNER_PROPS];

static GtkSpinnerPrivate *spinner_priv(GtkSpinner *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SPINNER);
}

static void spinner_timeline_progress(double progress, double elapsed_ms, gpointer data)
{
	(void)progress;
	GtkSpinner *spinner = data;
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	int phase = (int)(elapsed_ms / 80.0) % 8;
	if (phase == priv->phase)
		return;
	priv->phase = phase;
	gtk_widget_queue_draw(GTK_WIDGET(spinner));
}

static void spinner_sync_timer(GtkSpinner *spinner)
{
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	GtkWidget *widget = GTK_WIDGET(spinner);
	gboolean want = priv->spinning && gtk_widget_get_mapped(widget) &&
			dtk_animations_enabled();
	if (want) {
		if (!priv->timeline) {
			priv->timeline = dtk_timeline_new(widget);
			dtk_timeline_set_progress_func(priv->timeline,
						       spinner_timeline_progress, spinner);
		}
		if (!dtk_timeline_is_active(priv->timeline))
			dtk_timeline_start_periodic(priv->timeline, 80, 0.0, 1.0,
						    dtk_ease_linear);
	} else if (priv->timeline) {
		dtk_timeline_stop(priv->timeline);
		if (!priv->spinning)
			priv->phase = 0;
	}
}

static void spinner_set_spinning_internal(GtkSpinner *spinner, gboolean spinning,
					  gboolean notify)
{
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	spinning = spinning != FALSE;
	if (priv->spinning == spinning)
		return;
	priv->spinning = spinning;
	if (!spinning)
		priv->phase = 0;
	spinner_sync_timer(spinner);
	if (notify)
		g_object_notify_by_pspec(G_OBJECT(spinner), spinner_props[PROP_SPINNER_SPINNING]);
	gtk_widget_queue_draw(GTK_WIDGET(spinner));
}

void gtk_spinner_start(GtkSpinner *spinner)
{
	g_return_if_fail(GTK_IS_SPINNER(spinner));
	gtk_spinner_set_spinning(spinner, TRUE);
}

void gtk_spinner_stop(GtkSpinner *spinner)
{
	g_return_if_fail(GTK_IS_SPINNER(spinner));
	gtk_spinner_set_spinning(spinner, FALSE);
}

void gtk_spinner_set_spinning(GtkSpinner *spinner, gboolean spinning)
{
	g_return_if_fail(GTK_IS_SPINNER(spinner));
	spinner_set_spinning_internal(spinner, spinning, TRUE);
}

gboolean gtk_spinner_get_spinning(GtkSpinner *spinner)
{
	g_return_val_if_fail(GTK_IS_SPINNER(spinner), FALSE);
	return spinner_priv(spinner)->spinning;
}

void gtk_spinner_set_size(GtkSpinner *spinner, int size)
{
	g_return_if_fail(GTK_IS_SPINNER(spinner));
	if (size < 1)
		size = 1;
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	if (priv->size == size)
		return;
	priv->size = size;
	gtk_widget_queue_resize(GTK_WIDGET(spinner));
	gtk_widget_queue_draw(GTK_WIDGET(spinner));
}

int gtk_spinner_get_size(GtkSpinner *spinner)
{
	g_return_val_if_fail(GTK_IS_SPINNER(spinner), 16);
	return spinner_priv(spinner)->size;
}

static void gtk_spinner_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *minimum_baseline,
				int *natural_baseline)
{
	(void)for_size;
	(void)orientation;
	GtkSpinner *spinner = GTK_SPINNER(widget);
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	int min_w = priv->size, min_h = priv->size;
	dtk_wx_min_size(widget, priv->size, priv->size, &min_w, &min_h);
	if (min_w < priv->size)
		min_w = priv->size;
	if (min_h < priv->size)
		min_h = priv->size;
	*minimum = orientation == GTK_ORIENTATION_HORIZONTAL ? min_w : min_h;
	*natural = *minimum;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void spinner_draw_circle(GtkSnapshot *snapshot, float cx, float cy, float r,
				const GdkRGBA *color)
{
	if (r <= 0.0f)
		return;
	GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(cx - r, cy - r, r * 2.0f, r * 2.0f);
	clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
		(graphene_size_t)GRAPHENE_SIZE_INIT(r, r);
	gtk_snapshot_push_rounded_clip(snapshot, &clip);
	gtk_snapshot_append_color(snapshot, color,
				  &GRAPHENE_RECT_INIT(cx - r, cy - r, r * 2.0f, r * 2.0f));
	gtk_snapshot_pop(snapshot);
}

static void gtk_spinner_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSpinner *spinner = GTK_SPINNER(widget);
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 6.0f);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f || !priv->spinning)
		return;
	float size = w < h ? w : h;
	float r = size * 0.5f;
	float dot = size * 0.10f;
	if (dot < 1.5f)
		dot = 1.5f;
	float orbit = r - dot * 1.4f;
	if (orbit < 0.0f)
		orbit = 0.0f;
	float cx = w * 0.5f;
	float cy = h * 0.5f;
	GdkRGBA base;
	gtk_widget_get_color(widget, &base);
	if (base.alpha <= 0.0f)
		base = dtk_wx_rgba(dtk_style_get()->accent);
	for (int i = 0; i < 8; i++) {
		double angle = ((double)i * 45.0 - 90.0) * M_PI / 180.0;
		float px = cx + (float)cos(angle) * orbit;
		float py = cy + (float)sin(angle) * orbit;
		GdkRGBA c = base;
		int dist = (i + 8 - priv->phase) % 8;
		c.alpha = 0.18f + 0.82f * (float)dist / 7.0f;
		spinner_draw_circle(snapshot, px, py, dot, &c);
	}
}

static void gtk_spinner_map(GtkWidget *widget)
{
	spinner_sync_timer(GTK_SPINNER(widget));
}

static void gtk_spinner_unmap(GtkWidget *widget)
{
	GtkSpinner *spinner = GTK_SPINNER(widget);
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
}

static void gtk_spinner_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	GtkSpinner *spinner = GTK_SPINNER(object);
	switch (prop_id) {
	case PROP_SPINNER_SPINNING:
		gtk_spinner_set_spinning(spinner, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_spinner_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_spinner_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	GtkSpinner *spinner = GTK_SPINNER(object);
	switch (prop_id) {
	case PROP_SPINNER_SPINNING:
		g_value_set_boolean(value, gtk_spinner_get_spinning(spinner));
		break;
	default:
		G_OBJECT_CLASS(gtk_spinner_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_spinner_dispose(GObject *object)
{
	GtkSpinner *spinner = GTK_SPINNER(object);
	GtkSpinnerPrivate *priv = spinner_priv(spinner);
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	priv->spinning = FALSE;
	G_OBJECT_CLASS(gtk_spinner_parent_class)->dispose(object);
}

static void gtk_spinner_class_init(GtkSpinnerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_spinner_set_property;
	object_class->get_property = gtk_spinner_get_property;
	object_class->dispose = gtk_spinner_dispose;
	widget_class->measure = gtk_spinner_measure;
	widget_class->snapshot = gtk_spinner_snapshot;
	widget_class->map = gtk_spinner_map;
	widget_class->unmap = gtk_spinner_unmap;
	gtk_widget_class_set_css_name(widget_class, "spinner");

	spinner_props[PROP_SPINNER_SPINNING] =
		g_param_spec_boolean("spinning", "Spinning", "Whether the spinner is spinning",
				     FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SPINNER_PROPS, spinner_props);
}

static void gtk_spinner_init(GtkSpinner *self)
{
	GtkSpinnerPrivate *priv = spinner_priv(self);
	priv->spinning = FALSE;
	priv->size = 16;
	priv->timeline = NULL;
	priv->phase = 0;
}

GtkWidget *gtk_spinner_new(void)
{
	return g_object_new(GTK_TYPE_SPINNER, NULL);
}
