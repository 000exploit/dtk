/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkScale — GtkRange subclass adding a value readout (digits/draw-value)
 * and the CSS ``scale`` node.
 */
#include "gtk-private.h"
#include "gtk-range-private.h"

#include <math.h>
#include <stdio.h>

typedef struct {
	int digits;
	gboolean draw_value;
	gboolean has_origin;
} GtkScalePrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkScale, gtk_scale, GTK_TYPE_RANGE)

typedef enum {
	PROP_SCALE_0 = 1000,
	PROP_SCALE_DIGITS,
	PROP_SCALE_DRAW_VALUE,
	PROP_SCALE_HAS_ORIGIN,
	N_SCALE_PROPS
} ScaleProp;

static GParamSpec *scale_props[N_SCALE_PROPS];

static GtkScalePrivate *scale_priv(GtkScale *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SCALE);
}

static void scale_format_value(GtkScale *scale, char *buf, gsize buf_size)
{
	GtkScalePrivate *priv = scale_priv(scale);
	int digits = priv->digits;
	if (digits < 0)
		digits = 0;
	if (digits > 20)
		digits = 20;
	snprintf(buf, buf_size, "%.*f", digits, gtk_range_get_value(GTK_RANGE(scale)));
}

void gtk_scale_set_digits(GtkScale *scale, int digits)
{
	g_return_if_fail(GTK_IS_SCALE(scale));
	GtkScalePrivate *priv = scale_priv(scale);
	if (digits < 0)
		digits = 0;
	if (priv->digits == digits)
		return;
	priv->digits = digits;
	g_object_notify_by_pspec(G_OBJECT(scale), scale_props[PROP_SCALE_DIGITS]);
	gtk_widget_queue_resize(GTK_WIDGET(scale));
	gtk_widget_queue_draw(GTK_WIDGET(scale));
}

int gtk_scale_get_digits(GtkScale *scale)
{
	g_return_val_if_fail(GTK_IS_SCALE(scale), 0);
	return scale_priv(scale)->digits;
}

void gtk_scale_set_draw_value(GtkScale *scale, gboolean draw_value)
{
	g_return_if_fail(GTK_IS_SCALE(scale));
	GtkScalePrivate *priv = scale_priv(scale);
	gboolean v = draw_value != FALSE;
	if (priv->draw_value == v)
		return;
	priv->draw_value = v;
	g_object_notify_by_pspec(G_OBJECT(scale), scale_props[PROP_SCALE_DRAW_VALUE]);
	gtk_widget_queue_resize(GTK_WIDGET(scale));
	gtk_widget_queue_draw(GTK_WIDGET(scale));
}

gboolean gtk_scale_get_draw_value(GtkScale *scale)
{
	g_return_val_if_fail(GTK_IS_SCALE(scale), FALSE);
	return scale_priv(scale)->draw_value;
}

void gtk_scale_set_has_origin(GtkScale *scale, gboolean has_origin)
{
	g_return_if_fail(GTK_IS_SCALE(scale));
	GtkScalePrivate *priv = scale_priv(scale);
	gboolean v = has_origin != FALSE;
	if (priv->has_origin == v)
		return;
	priv->has_origin = v;
	g_object_notify_by_pspec(G_OBJECT(scale), scale_props[PROP_SCALE_HAS_ORIGIN]);
	gtk_widget_queue_draw(GTK_WIDGET(scale));
}

gboolean gtk_scale_get_has_origin(GtkScale *scale)
{
	g_return_val_if_fail(GTK_IS_SCALE(scale), FALSE);
	return scale_priv(scale)->has_origin;
}

void gtk_scale_get_layout_offsets(GtkScale *scale, int *x, int *y)
{
	(void)scale;
	if (x)
		*x = 4;
	if (y)
		*y = 2;
}

static void gtk_scale_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	(void)for_size;
	GtkScale *scale = GTK_SCALE(widget);
	GtkScalePrivate *priv = scale_priv(scale);
	GtkRangePrivate *rpriv = dtk_range_priv(GTK_RANGE(scale));
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int extra_w = 0, extra_h = 0;
	dtk_wx_min_size(widget, 0, 0, &extra_w, &extra_h);
	gboolean horizontal = rpriv->orientation == GTK_ORIENTATION_HORIZONTAL;
	int def_w = horizontal ? 120 : 24;
	int def_h = horizontal ? 24 : 120;
	int min_w = extra_w > 0 ? extra_w : def_w;
	int min_h = extra_h > 0 ? extra_h : def_h;
	int tw = 0, th = 0;
	if (priv->draw_value) {
		char buf[64];
		scale_format_value(scale, buf, sizeof(buf));
		dtk_widget_measure_text(widget, buf, &tw, &th);
		if (horizontal) {
			if (min_h < 24 + th)
				min_h = 24 + th;
		} else {
			if (min_w < tw + 8)
				min_w = tw + 8;
		}
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = min_w + pl + pr;
		*natural = min_w + pl + pr;
	} else {
		*minimum = min_h + pt + pb;
		*natural = min_h + pt + pb;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_scale_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkScale *scale = GTK_SCALE(widget);
	GtkScalePrivate *priv = scale_priv(scale);
	dtk_range_paint_slider(widget, snapshot);
	if (!priv->draw_value)
		return;
	char buf[64];
	scale_format_value(scale, buf, sizeof(buf));
	if (!*buf)
		return;
	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	int x = 4, y = 2;
	dtk_widget_append_text(widget, snapshot, buf, &color, (float)x, (float)y);
}

static void gtk_scale_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkScale *scale = GTK_SCALE(object);
	switch (prop_id) {
	case PROP_SCALE_DIGITS:
		gtk_scale_set_digits(scale, g_value_get_int(value));
		break;
	case PROP_SCALE_DRAW_VALUE:
		gtk_scale_set_draw_value(scale, g_value_get_boolean(value));
		break;
	case PROP_SCALE_HAS_ORIGIN:
		gtk_scale_set_has_origin(scale, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_scale_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_scale_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkScale *scale = GTK_SCALE(object);
	GtkScalePrivate *priv = scale_priv(scale);
	switch (prop_id) {
	case PROP_SCALE_DIGITS:
		g_value_set_int(value, priv->digits);
		break;
	case PROP_SCALE_DRAW_VALUE:
		g_value_set_boolean(value, priv->draw_value);
		break;
	case PROP_SCALE_HAS_ORIGIN:
		g_value_set_boolean(value, priv->has_origin);
		break;
	default:
		G_OBJECT_CLASS(gtk_scale_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_scale_class_init(GtkScaleClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_scale_set_property;
	object_class->get_property = gtk_scale_get_property;
	widget_class->measure = gtk_scale_measure;
	widget_class->snapshot = gtk_scale_snapshot;
	klass->get_layout_offsets = NULL;
	gtk_widget_class_set_css_name(widget_class, "scale");

	scale_props[PROP_SCALE_DIGITS] =
		g_param_spec_int("digits", "Digits", "Number of decimal digits", 0, 20, 1,
				 G_PARAM_READWRITE);
	scale_props[PROP_SCALE_DRAW_VALUE] =
		g_param_spec_boolean("draw-value", "Draw value", "Draw the value readout", TRUE,
				     G_PARAM_READWRITE);
	scale_props[PROP_SCALE_HAS_ORIGIN] =
		g_param_spec_boolean("has-origin", "Has origin", "Draw an origin marker", TRUE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SCALE_PROPS, scale_props);
}

static void gtk_scale_init(GtkScale *self)
{
	GtkScalePrivate *priv = scale_priv(self);
	priv->digits = 1;
	priv->draw_value = TRUE;
	priv->has_origin = TRUE;
}

GtkWidget *gtk_scale_new(GtkOrientation orientation, GtkAdjustment *adjustment)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_SCALE, NULL);
	if (orientation != GTK_ORIENTATION_HORIZONTAL && orientation != GTK_ORIENTATION_VERTICAL)
		orientation = GTK_ORIENTATION_HORIZONTAL;
	g_object_set(widget, "orientation", (int)orientation, NULL);
	if (adjustment)
		gtk_range_set_adjustment(GTK_RANGE(widget), adjustment);
	return widget;
}

GtkWidget *gtk_scale_new_with_range(GtkOrientation orientation, double min, double max,
				    double step)
{
	if (min > max) {
		double tmp = min;
		min = max;
		max = tmp;
	}
	if (step <= 0.0)
		step = 1.0;
	double page = step * 10.0;
	GtkAdjustment *adj = gtk_adjustment_new(min, min, max, step, page, 0.0);
	GtkWidget *widget = gtk_scale_new(orientation, adj);
	g_object_unref(adj);
	return widget;
}
