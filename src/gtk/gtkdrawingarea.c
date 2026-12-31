/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDrawingArea — custom drawing through the Cairo-compatible subset. */
#include "cairo-dtk-private.h"
#include <gtk/gtkdrawingarea.h>

typedef struct {
	int content_width;
	int content_height;
	GtkDrawingAreaDrawFunc draw_func;
	gpointer draw_data;
	GDestroyNotify draw_destroy;
} GtkDrawingAreaPrivate;

enum { DA_PROP_0, DA_PROP_CONTENT_WIDTH, DA_PROP_CONTENT_HEIGHT, DA_N_PROPS };
static GParamSpec *da_props[DA_N_PROPS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkDrawingArea, gtk_drawing_area, GTK_TYPE_WIDGET)

static GtkDrawingAreaPrivate *da_priv(GtkDrawingArea *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_DRAWING_AREA);
}

static void da_set_property(GObject *object, guint prop_id, const GValue *value,
			    GParamSpec *pspec)
{
	(void)pspec;
	GtkDrawingArea *self = GTK_DRAWING_AREA(object);
	switch (prop_id) {
	case DA_PROP_CONTENT_WIDTH:
		gtk_drawing_area_set_content_width(self, g_value_get_int(value));
		break;
	case DA_PROP_CONTENT_HEIGHT:
		gtk_drawing_area_set_content_height(self, g_value_get_int(value));
		break;
	default:
		(void)0;
	}
}

static void da_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkDrawingArea *self = GTK_DRAWING_AREA(object);
	GtkDrawingAreaPrivate *priv = da_priv(self);
	switch (prop_id) {
	case DA_PROP_CONTENT_WIDTH:
		g_value_set_int(value, priv->content_width);
		break;
	case DA_PROP_CONTENT_HEIGHT:
		g_value_set_int(value, priv->content_height);
		break;
	default:
		(void)0;
	}
}

static void da_finalize(GObject *object)
{
	GtkDrawingAreaPrivate *priv = da_priv(GTK_DRAWING_AREA(object));
	if (priv->draw_destroy) {
		GDestroyNotify destroy = priv->draw_destroy;
		gpointer data = priv->draw_data;
		priv->draw_destroy = NULL;
		priv->draw_data = NULL;
		destroy(data);
	}
	G_OBJECT_CLASS(gtk_drawing_area_parent_class)->finalize(object);
}

static void da_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *minimum_baseline, int *natural_baseline)
{
	(void)for_size;
	GtkDrawingAreaPrivate *priv = da_priv(GTK_DRAWING_AREA(widget));
	int size = orientation == GTK_ORIENTATION_HORIZONTAL ? priv->content_width :
							       priv->content_height;
	if (size < 0)
		size = 0;
	if (minimum)
		*minimum = size;
	if (natural)
		*natural = size;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void da_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)widget;
	(void)width;
	(void)height;
	(void)baseline;
}

static void da_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkDrawingArea *area = GTK_DRAWING_AREA(widget);
	GtkDrawingAreaPrivate *priv = da_priv(area);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (!priv->draw_func || w <= 0 || h <= 0)
		return;
	cairo_t *cr = dtk_cairo_new_for_snapshot(snapshot);
	priv->draw_func(area, cr, w, h, priv->draw_data);
	cairo_destroy(cr);
}

static void gtk_drawing_area_class_init(GtkDrawingAreaClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = da_set_property;
	object_class->get_property = da_get_property;
	object_class->finalize = da_finalize;
	widget_class->measure = da_measure;
	widget_class->size_allocate = da_size_allocate;
	widget_class->snapshot = da_snapshot;
	gtk_widget_class_set_css_name(widget_class, "drawing-area");

	da_props[DA_PROP_CONTENT_WIDTH] = g_param_spec_int(
		"content-width", "Content width", "Minimum content width", -1, 1000000, 0,
		G_PARAM_READWRITE);
	da_props[DA_PROP_CONTENT_HEIGHT] = g_param_spec_int(
		"content-height", "Content height", "Minimum content height", -1, 1000000, 0,
		G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, DA_N_PROPS, da_props);
}

static void gtk_drawing_area_init(GtkDrawingArea *self)
{
	GtkDrawingAreaPrivate *priv = da_priv(self);
	priv->content_width = 0;
	priv->content_height = 0;
	priv->draw_func = NULL;
	priv->draw_data = NULL;
	priv->draw_destroy = NULL;
}

GtkWidget *gtk_drawing_area_new(void)
{
	return g_object_new(GTK_TYPE_DRAWING_AREA, NULL);
}

void gtk_drawing_area_set_content_width(GtkDrawingArea *self, int width)
{
	g_return_if_fail(GTK_IS_DRAWING_AREA(self));
	if (width < 0)
		width = 0;
	GtkDrawingAreaPrivate *priv = da_priv(self);
	if (priv->content_width == width)
		return;
	priv->content_width = width;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), da_props[DA_PROP_CONTENT_WIDTH]);
}

int gtk_drawing_area_get_content_width(GtkDrawingArea *self)
{
	g_return_val_if_fail(GTK_IS_DRAWING_AREA(self), 0);
	return da_priv(self)->content_width;
}

void gtk_drawing_area_set_content_height(GtkDrawingArea *self, int height)
{
	g_return_if_fail(GTK_IS_DRAWING_AREA(self));
	if (height < 0)
		height = 0;
	GtkDrawingAreaPrivate *priv = da_priv(self);
	if (priv->content_height == height)
		return;
	priv->content_height = height;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), da_props[DA_PROP_CONTENT_HEIGHT]);
}

int gtk_drawing_area_get_content_height(GtkDrawingArea *self)
{
	g_return_val_if_fail(GTK_IS_DRAWING_AREA(self), 0);
	return da_priv(self)->content_height;
}

void gtk_drawing_area_set_draw_func(GtkDrawingArea *self, GtkDrawingAreaDrawFunc draw_func,
				    gpointer user_data, GDestroyNotify destroy)
{
	g_return_if_fail(GTK_IS_DRAWING_AREA(self));
	GtkDrawingAreaPrivate *priv = da_priv(self);
	if (priv->draw_destroy)
		priv->draw_destroy(priv->draw_data);
	priv->draw_func = draw_func;
	priv->draw_data = user_data;
	priv->draw_destroy = destroy;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}
