/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSeparator — one-pixel horizontal or vertical divider painted with
 * CSS border/background colors or the theme's border token.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

struct _GtkSeparator {
	GtkWidget parent_instance;
};

typedef struct {
	GtkOrientation orientation;
} GtkSeparatorPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkSeparator, gtk_separator, GTK_TYPE_WIDGET)

typedef enum {
	PROP_SEPARATOR_0 = 1300,
	PROP_SEPARATOR_ORIENTATION,
	N_SEPARATOR_PROPS
} SeparatorProp;

static GParamSpec *separator_props[N_SEPARATOR_PROPS];

static GtkSeparatorPrivate *separator_priv(GtkSeparator *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SEPARATOR);
}

static void gtk_separator_set_orientation_internal(GtkSeparator *self, GtkOrientation orientation)
{
	GtkSeparatorPrivate *priv = separator_priv(self);
	if (orientation != GTK_ORIENTATION_HORIZONTAL && orientation != GTK_ORIENTATION_VERTICAL)
		orientation = GTK_ORIENTATION_HORIZONTAL;
	if (priv->orientation == orientation)
		return;
	priv->orientation = orientation;
	gboolean horizontal = orientation == GTK_ORIENTATION_HORIZONTAL;
	gtk_widget_set_hexpand(GTK_WIDGET(self), horizontal);
	gtk_widget_set_vexpand(GTK_WIDGET(self), !horizontal);
	g_object_notify_by_pspec(G_OBJECT(self), separator_props[PROP_SEPARATOR_ORIENTATION]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void gtk_separator_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	GtkSeparator *self = GTK_SEPARATOR(object);
	switch (prop_id) {
	case PROP_SEPARATOR_ORIENTATION:
		gtk_separator_set_orientation_internal(self,
						       (GtkOrientation)g_value_get_int(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_separator_parent_class)->set_property(object, prop_id, value,
									 pspec);
		break;
	}
}

static void gtk_separator_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	GtkSeparator *self = GTK_SEPARATOR(object);
	GtkSeparatorPrivate *priv = separator_priv(self);
	switch (prop_id) {
	case PROP_SEPARATOR_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	default:
		G_OBJECT_CLASS(gtk_separator_parent_class)->get_property(object, prop_id, value,
									 pspec);
		break;
	}
}

static void gtk_separator_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				  int *minimum, int *natural, int *minimum_baseline,
				  int *natural_baseline)
{
	(void)for_size;
	GtkSeparator *self = GTK_SEPARATOR(widget);
	GtkSeparatorPrivate *priv = separator_priv(self);
	int thickness = 1;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (css && css->border_width > thickness)
		thickness = css->border_width;
	if (orientation == priv->orientation) {
		*minimum = 0;
		*natural = 0;
	} else {
		*minimum = thickness;
		*natural = thickness;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_separator_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSeparator *self = GTK_SEPARATOR(widget);
	GtkSeparatorPrivate *priv = separator_priv(self);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	if (dtk_wx_has_box(css)) {
		dtk_widget_paint_background(widget, snapshot, 0.0f);
		return;
	}
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	guint32 color = css && css->border_color != 0 ? css->border_color :
							 (insensitive ? style->button_disabled_border :
									style->button_border);
	GdkRGBA c = dtk_wx_rgba(color);
	if (priv->orientation == GTK_ORIENTATION_HORIZONTAL) {
		if (w > 0 && h > 0) {
			float y = (float)(h / 2);
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0, 0, (float)w, (float)h));
			gtk_snapshot_append_color(snapshot, &c,
						  &GRAPHENE_RECT_INIT(0, y, (float)w, 1.0f));
			gtk_snapshot_pop(snapshot);
		}
	} else {
		if (w > 0 && h > 0) {
			float x = (float)(w / 2);
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0, 0, (float)w, (float)h));
			gtk_snapshot_append_color(snapshot, &c,
						  &GRAPHENE_RECT_INIT(x, 0, 1.0f, (float)h));
			gtk_snapshot_pop(snapshot);
		}
	}
}

static void gtk_separator_class_init(GtkSeparatorClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_separator_set_property;
	object_class->get_property = gtk_separator_get_property;
	widget_class->measure = gtk_separator_measure;
	widget_class->snapshot = gtk_separator_snapshot;
	gtk_widget_class_set_css_name(widget_class, "separator");

	separator_props[PROP_SEPARATOR_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SEPARATOR_PROPS, separator_props);
}

static void gtk_separator_init(GtkSeparator *self)
{
	GtkSeparatorPrivate *priv = separator_priv(self);
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
	gtk_widget_set_hexpand(GTK_WIDGET(self), TRUE);
	gtk_widget_set_vexpand(GTK_WIDGET(self), FALSE);
}

GtkWidget *gtk_separator_new(GtkOrientation orientation)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_SEPARATOR, NULL);
	if (orientation == GTK_ORIENTATION_VERTICAL)
		gtk_separator_set_orientation_internal(GTK_SEPARATOR(widget), orientation);
	return widget;
}
