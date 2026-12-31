/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkActionBar — contextual action bar built from a revealer and a
 * center box with start/end boxes.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkactionbar.h>

struct _GtkActionBar {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *revealer;
	GtkWidget *center_box;
	GtkWidget *start_box;
	GtkWidget *end_box;
	GtkWidget *center_widget; /* borrowed, owned via center_box */
} GtkActionBarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkActionBar, gtk_action_bar, GTK_TYPE_WIDGET)

typedef enum {
	PROP_AB_0 = 4000,
	PROP_AB_REVEALED,
	N_AB_PROPS
} ActionBarProp;

static GParamSpec *ab_props[N_AB_PROPS];

static GtkActionBarPrivate *ab_priv(GtkActionBar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_ACTION_BAR);
}

static void gtk_action_bar_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == PROP_AB_REVEALED)
		gtk_action_bar_set_revealed(GTK_ACTION_BAR(object), g_value_get_boolean(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_action_bar_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == PROP_AB_REVEALED)
		g_value_set_boolean(value, gtk_action_bar_get_revealed(GTK_ACTION_BAR(object)));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_action_bar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				   int *minimum, int *natural, int *minimum_baseline,
				   int *natural_baseline)
{
	GtkActionBar *self = GTK_ACTION_BAR(widget);
	GtkActionBarPrivate *priv = ab_priv(self);
	int pl = 8, pr = 8, pt = 8, pb = 8;
	dtk_wx_padding(widget, 8, 8, 8, 8, &pl, &pr, &pt, &pb);
	int cmin = 0, cnat = 0, cmin_b = -1, cnat_b = -1;
	if (priv->revealer) {
		int child_for = -1;
		if (for_size >= 0) {
			child_for = for_size - (orientation == GTK_ORIENTATION_HORIZONTAL ?
							pt + pb :
							pl + pr);
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->revealer, orientation, child_for, &cmin, &cnat,
				   &cmin_b, &cnat_b);
	}
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pl + pr : pt + pb;
	int floor_size = 0;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	if (style)
		floor_size = orientation == GTK_ORIENTATION_HORIZONTAL ? style->min_width :
									  style->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor_size)
		min = floor_size;
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cmin_b;
	if (natural_baseline)
		*natural_baseline = cnat_b;
}

static void gtk_action_bar_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkActionBar *self = GTK_ACTION_BAR(widget);
	GtkActionBarPrivate *priv = ab_priv(self);
	if (!priv->revealer)
		return;
	int pl = 8, pr = 8, pt = 8, pb = 8;
	dtk_wx_padding(widget, 8, 8, 8, 8, &pl, &pr, &pt, &pb);
	int w = width - pl - pr;
	int h = height - pt - pb;
	if (w < 0)
		w = 0;
	if (h < 0)
		h = 0;
	dtk_widget_layout_child(widget, priv->revealer, pl, pt, w, h, baseline);
}

static void gtk_action_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void gtk_action_bar_dispose(GObject *object)
{
	GtkActionBar *self = GTK_ACTION_BAR(object);
	GtkActionBarPrivate *priv = ab_priv(self);
	if (priv->revealer) {
		GtkWidget *revealer = priv->revealer;
		priv->revealer = NULL;
		priv->center_box = NULL;
		priv->start_box = NULL;
		priv->end_box = NULL;
		priv->center_widget = NULL;
		gtk_widget_unparent(revealer);
	}
	G_OBJECT_CLASS(gtk_action_bar_parent_class)->dispose(object);
}

static void gtk_action_bar_class_init(GtkActionBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_action_bar_set_property;
	object_class->get_property = gtk_action_bar_get_property;
	object_class->dispose = gtk_action_bar_dispose;
	widget_class->measure = gtk_action_bar_measure;
	widget_class->size_allocate = gtk_action_bar_size_allocate;
	widget_class->snapshot = gtk_action_bar_snapshot;
	gtk_widget_class_set_css_name(widget_class, "actionbar");

	ab_props[PROP_AB_REVEALED] =
		g_param_spec_boolean("revealed", "Revealed", "Whether contents are revealed",
				     TRUE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_AB_PROPS, ab_props);
}

static void gtk_action_bar_init(GtkActionBar *self)
{
	GtkActionBarPrivate *priv = ab_priv(self);
	priv->revealer = gtk_revealer_new();
	gtk_revealer_set_transition_type(GTK_REVEALER(priv->revealer),
					 GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP);
	gtk_revealer_set_transition_duration(GTK_REVEALER(priv->revealer), 200);
	gtk_revealer_set_reveal_child(GTK_REVEALER(priv->revealer), TRUE);
	gtk_widget_set_parent(priv->revealer, GTK_WIDGET(self));

	priv->center_box = gtk_center_box_new();
	priv->start_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	priv->end_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(priv->start_box, "start");
	gtk_widget_add_css_class(priv->end_box, "end");
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(priv->center_box), priv->start_box);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(priv->center_box), priv->end_box);
	gtk_revealer_set_child(GTK_REVEALER(priv->revealer), priv->center_box);
}

GtkWidget *gtk_action_bar_new(void)
{
	return g_object_new(GTK_TYPE_ACTION_BAR, NULL);
}

GtkWidget *gtk_action_bar_get_center_widget(GtkActionBar *action_bar)
{
	g_return_val_if_fail(GTK_IS_ACTION_BAR(action_bar), NULL);
	return ab_priv(action_bar)->center_widget;
}

void gtk_action_bar_set_center_widget(GtkActionBar *action_bar, GtkWidget *center_widget)
{
	g_return_if_fail(GTK_IS_ACTION_BAR(action_bar));
	GtkActionBarPrivate *priv = ab_priv(action_bar);
	if (priv->center_widget == center_widget)
		return;
	priv->center_widget = center_widget;
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box), center_widget);
	gtk_widget_queue_resize(GTK_WIDGET(action_bar));
}

void gtk_action_bar_set_child(GtkActionBar *action_bar, GtkWidget *child)
{
	gtk_action_bar_set_center_widget(action_bar, child);
}

GtkWidget *gtk_action_bar_get_child(GtkActionBar *action_bar)
{
	return gtk_action_bar_get_center_widget(action_bar);
}

void gtk_action_bar_pack_start(GtkActionBar *action_bar, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_ACTION_BAR(action_bar));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkActionBarPrivate *priv = ab_priv(action_bar);
	gtk_box_append(GTK_BOX(priv->start_box), child);
}

void gtk_action_bar_pack_end(GtkActionBar *action_bar, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_ACTION_BAR(action_bar));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkActionBarPrivate *priv = ab_priv(action_bar);
	gtk_box_append(GTK_BOX(priv->end_box), child);
}

void gtk_action_bar_remove(GtkActionBar *action_bar, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_ACTION_BAR(action_bar));
	if (!child)
		return;
	GtkActionBarPrivate *priv = ab_priv(action_bar);
	if (priv->center_widget == child) {
		gtk_action_bar_set_center_widget(action_bar, NULL);
		return;
	}
	if (gtk_widget_get_parent(child) == priv->start_box)
		gtk_box_remove(GTK_BOX(priv->start_box), child);
	else if (gtk_widget_get_parent(child) == priv->end_box)
		gtk_box_remove(GTK_BOX(priv->end_box), child);
}

void gtk_action_bar_set_revealed(GtkActionBar *action_bar, gboolean revealed)
{
	g_return_if_fail(GTK_IS_ACTION_BAR(action_bar));
	GtkActionBarPrivate *priv = ab_priv(action_bar);
	if (!priv->revealer)
		return;
	revealed = revealed != FALSE;
	if (gtk_revealer_get_reveal_child(GTK_REVEALER(priv->revealer)) == revealed)
		return;
	gtk_revealer_set_reveal_child(GTK_REVEALER(priv->revealer), revealed);
	g_object_notify_by_pspec(G_OBJECT(action_bar), ab_props[PROP_AB_REVEALED]);
	gtk_widget_queue_resize(GTK_WIDGET(action_bar));
	gtk_widget_queue_draw(GTK_WIDGET(action_bar));
}

gboolean gtk_action_bar_get_revealed(GtkActionBar *action_bar)
{
	g_return_val_if_fail(GTK_IS_ACTION_BAR(action_bar), FALSE);
	GtkActionBarPrivate *priv = ab_priv(action_bar);
	if (!priv->revealer)
		return FALSE;
	return gtk_revealer_get_reveal_child(GTK_REVEALER(priv->revealer));
}
