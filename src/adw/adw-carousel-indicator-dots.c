/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwCarouselIndicatorDots widget (compact adaptation of libadwaita). */
#include "adw-private.h"

struct _AdwCarouselIndicatorDots {
	GtkWidget parent_instance;
	AdwCarousel *carousel; /* weak */
	gulong notify_handler;
};

enum {
	PROP_0,
	PROP_CAROUSEL
};
static GParamSpec *props[PROP_CAROUSEL + 1];

G_DEFINE_FINAL_TYPE(AdwCarouselIndicatorDots, adw_carousel_indicator_dots,
		    GTK_TYPE_WIDGET)

static void cid_update(GtkWidget *widget)
{
	/* Position/n-pages changes reach us via the carousel notify::position. */
	gtk_widget_queue_draw(widget);
}

static void cid_on_carousel_notify(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwCarouselIndicatorDots *self = user_data;
	cid_update(GTK_WIDGET(self));
}

static void cid_set_carousel_internal(AdwCarouselIndicatorDots *self, AdwCarousel *carousel)
{
	if (self->carousel == carousel)
		return;
	if (self->carousel) {
		if (self->notify_handler)
			g_signal_handler_disconnect(self->carousel, self->notify_handler);
		self->notify_handler = 0;
		g_object_remove_weak_pointer(G_OBJECT(self->carousel),
					     (gpointer *)&self->carousel);
		self->carousel = NULL;
	}
	if (carousel) {
		self->carousel = carousel;
		g_object_add_weak_pointer(G_OBJECT(carousel), (gpointer *)&self->carousel);
		self->notify_handler = g_signal_connect(carousel, "notify::position",
						       G_CALLBACK(cid_on_carousel_notify), self);
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void adw_carousel_indicator_dots_get_property(GObject *object, guint prop_id,
						     GValue *value, GParamSpec *pspec)
{
	AdwCarouselIndicatorDots *self = ADW_CAROUSEL_INDICATOR_DOTS(object);
	(void)pspec;
	if (prop_id == PROP_CAROUSEL)
		g_value_set_object(value, self->carousel);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void adw_carousel_indicator_dots_set_property(GObject *object, guint prop_id,
						     const GValue *value, GParamSpec *pspec)
{
	AdwCarouselIndicatorDots *self = ADW_CAROUSEL_INDICATOR_DOTS(object);
	(void)pspec;
	if (prop_id == PROP_CAROUSEL)
		cid_set_carousel_internal(self, g_value_get_object(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void adw_carousel_indicator_dots_dispose(GObject *object)
{
	AdwCarouselIndicatorDots *self = ADW_CAROUSEL_INDICATOR_DOTS(object);
	cid_set_carousel_internal(self, NULL);
	G_OBJECT_CLASS(adw_carousel_indicator_dots_parent_class)->dispose(object);
}

static void adw_carousel_indicator_dots_measure(GtkWidget *widget, GtkOrientation orientation,
						int for_size, int *minimum, int *natural,
						int *minimum_baseline, int *natural_baseline)
{
	(void)for_size;
	AdwCarouselIndicatorDots *self = ADW_CAROUSEL_INDICATOR_DOTS(widget);
	guint n = self->carousel ? adw_carousel_get_n_pages(self->carousel) : 0;
	int count = n > 0 ? (int)n : 1;
	int size = 8;
	int spacing = 6;
	int length = count * size + (count > 1 ? (count - 1) * spacing : 0);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		if (minimum) *minimum = length;
		if (natural) *natural = length;
	} else {
		if (minimum) *minimum = size;
		if (natural) *natural = size;
	}
	if (minimum_baseline) *minimum_baseline = -1;
	if (natural_baseline) *natural_baseline = -1;
}

static void adw_carousel_indicator_dots_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwCarouselIndicatorDots *self = ADW_CAROUSEL_INDICATOR_DOTS(widget);
	if (!self->carousel)
		return;
	guint n = adw_carousel_get_n_pages(self->carousel);
	if (n == 0)
		return;
	int width = gtk_widget_get_width(widget);
	int height = gtk_widget_get_height(widget);
	int size = 8, spacing = 6;
	int total = (int)n * size + ((int)n - 1) * spacing;
	int x = (width - total) / 2;
	int y = (height - size) / 2;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	double position = adw_carousel_get_position(self->carousel);
	GdkRGBA color;
	dtk_adw_get_foreground(widget, &color);
	for (guint i = 0; i < n; i++) {
		double dist = position - (double)i;
		if (dist < 0.0) dist = -dist;
		float alpha = (float)(1.0 - dist);
		if (alpha < 0.2f) alpha = 0.2f;
		if (alpha > 1.0f) alpha = 1.0f;
		GdkRGBA dot = color;
		dot.alpha = alpha * 0.8f;
		gtk_snapshot_append_color(snapshot, &dot,
					  &GRAPHENE_RECT_INIT((float)(x + (int)i * (size + spacing)),
							      (float)y, (float)size,
							      (float)size));
	}
}

static void adw_carousel_indicator_dots_class_init(AdwCarouselIndicatorDotsClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_carousel_indicator_dots_get_property;
	object_class->set_property = adw_carousel_indicator_dots_set_property;
	object_class->dispose = adw_carousel_indicator_dots_dispose;
	widget_class->measure = adw_carousel_indicator_dots_measure;
	widget_class->snapshot = adw_carousel_indicator_dots_snapshot;
	gtk_widget_class_set_css_name(widget_class, "carouselindicatordots");
	props[PROP_CAROUSEL] =
		g_param_spec_object("carousel", "Carousel", "The carousel", ADW_TYPE_CAROUSEL,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, G_N_ELEMENTS(props), props);
}

static void adw_carousel_indicator_dots_init(AdwCarouselIndicatorDots *self)
{
	self->carousel = NULL;
	self->notify_handler = 0;
}

GtkWidget *adw_carousel_indicator_dots_new(void)
{
	return g_object_new(ADW_TYPE_CAROUSEL_INDICATOR_DOTS, NULL);
}

AdwCarousel *adw_carousel_indicator_dots_get_carousel(AdwCarouselIndicatorDots *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL_INDICATOR_DOTS(self), NULL);
	return self->carousel;
}

void adw_carousel_indicator_dots_set_carousel(AdwCarouselIndicatorDots *self,
					      AdwCarousel *carousel)
{
	g_return_if_fail(ADW_IS_CAROUSEL_INDICATOR_DOTS(self));
	g_return_if_fail(!carousel || ADW_IS_CAROUSEL(carousel));
	cid_set_carousel_internal(self, carousel);
	g_object_notify_by_pspec(G_OBJECT(self), props[PROP_CAROUSEL]);
}
