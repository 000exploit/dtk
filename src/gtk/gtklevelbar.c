/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkLevelBar — level indicator widget with continuous/discrete drawing
 * and named offset values.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtklevelbar.h>

#include <math.h>
#include <string.h>

struct _GtkLevelBar {
	GtkWidget parent_instance;
};

typedef struct {
	char *name;
	double value;
} DtkLevelOffset;

typedef struct {
	double value;
	double min_value;
	double max_value;
	GtkLevelBarMode mode;
	gboolean inverted;
	GPtrArray *offsets;
} GtkLevelBarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkLevelBar, gtk_level_bar, GTK_TYPE_WIDGET)

typedef enum {
	PROP_LB_0 = 3700,
	PROP_LB_VALUE,
	PROP_LB_MIN,
	PROP_LB_MAX,
	PROP_LB_MODE,
	PROP_LB_INVERTED,
	N_LB_PROPS
} LevelBarProp;

static GParamSpec *lb_props[N_LB_PROPS];

static GtkLevelBarPrivate *lb_priv(GtkLevelBar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LEVEL_BAR);
}

static void offset_free(gpointer data)
{
	DtkLevelOffset *off = data;
	if (!off)
		return;
	g_free(off->name);
	g_free(off);
}

static DtkLevelOffset *lb_find_offset(GtkLevelBarPrivate *priv, const char *name)
{
	if (!priv->offsets || !name)
		return NULL;
	for (guint i = 0; i < priv->offsets->len; i++) {
		DtkLevelOffset *off = g_ptr_array_index(priv->offsets, i);
		if (off && g_strcmp0(off->name, name) == 0)
			return off;
	}
	return NULL;
}

static void lb_clamp_to_min(GtkLevelBarPrivate *priv)
{
	if (priv->value < priv->min_value)
		priv->value = priv->min_value;
}

static void lb_clamp_to_max(GtkLevelBarPrivate *priv)
{
	if (priv->value > priv->max_value)
		priv->value = priv->max_value;
}

static void gtk_level_bar_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	GtkLevelBar *self = GTK_LEVEL_BAR(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_LB_VALUE:
		gtk_level_bar_set_value(self, g_value_get_double(value));
		break;
	case PROP_LB_MIN:
		gtk_level_bar_set_min_value(self, g_value_get_double(value));
		break;
	case PROP_LB_MAX:
		gtk_level_bar_set_max_value(self, g_value_get_double(value));
		break;
	case PROP_LB_MODE:
		gtk_level_bar_set_mode(self, (GtkLevelBarMode)g_value_get_int(value));
		break;
	case PROP_LB_INVERTED:
		gtk_level_bar_set_inverted(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_level_bar_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	GtkLevelBar *self = GTK_LEVEL_BAR(object);
	GtkLevelBarPrivate *priv = lb_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_LB_VALUE:
		g_value_set_double(value, priv->value);
		break;
	case PROP_LB_MIN:
		g_value_set_double(value, priv->min_value);
		break;
	case PROP_LB_MAX:
		g_value_set_double(value, priv->max_value);
		break;
	case PROP_LB_MODE:
		g_value_set_int(value, (int)priv->mode);
		break;
	case PROP_LB_INVERTED:
		g_value_set_boolean(value, priv->inverted);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_level_bar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				  int *minimum, int *natural, int *minimum_baseline,
				  int *natural_baseline)
{
	(void)for_size;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int min_w = style && style->min_width > 0 ? style->min_width : 40;
	int min_h = style && style->min_height > 0 ? style->min_height : 8;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = min_w;
		*natural = min_w;
	} else {
		*minimum = min_h;
		*natural = min_h;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_level_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkLevelBar *self = GTK_LEVEL_BAR(widget);
	GtkLevelBarPrivate *priv = lb_priv(self);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	guint32 bg = insensitive ? style->button_disabled_bg : style->button_bg;
	guint32 border = insensitive ? style->button_disabled_border : style->button_border;
	dtk_wx_paint_box(widget, snapshot, 6.0f, bg, border);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	int bw = css && css->border_width > 0 ? css->border_width : 1;
	float ix = (float)bw, iy = (float)bw;
	float iw = w - 2.0f * (float)bw, ih = h - 2.0f * (float)bw;
	if (iw <= 0.0f || ih <= 0.0f)
		return;
	float radius = css && css->radius > 0.0f ? css->radius : 6.0f;
	float inner_radius = radius > (float)bw ? radius - (float)bw : 0.0f;
	GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(ix, iy, iw, ih);
	clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
		(graphene_size_t)GRAPHENE_SIZE_INIT(inner_radius, inner_radius);
	gtk_snapshot_push_rounded_clip(snapshot, &clip);
	double min = priv->min_value, max = priv->max_value;
	if (max < min) {
		double tmp = min;
		min = max;
		max = tmp;
	}
	double frac = max > min ? (priv->value - min) / (max - min) : 0.0;
	if (frac < 0.0)
		frac = 0.0;
	if (frac > 1.0)
		frac = 1.0;
	guint32 fill_argb = (css && css->color && css->color != 0xffffffffu) ? css->color :
									 style->accent;
	if (insensitive)
		fill_argb = (fill_argb & 0x00ffffffu) | 0x80000000u;
	GdkRGBA fill = dtk_wx_rgba(fill_argb);
	GdkRGBA empty = dtk_wx_rgba(0x33ffffffu);
	if (priv->mode == GTK_LEVEL_BAR_MODE_CONTINUOUS) {
		float fw = (float)(frac * (double)iw);
		float fx = priv->inverted ? ix + iw - fw : ix;
		if (fw > 0.0f)
			gtk_snapshot_append_color(snapshot, &fill,
						  &GRAPHENE_RECT_INIT(fx, iy, fw, ih));
	} else {
		int blocks = (int)ceil(max - min);
		if (blocks < 1)
			blocks = 1;
		if (blocks > 200)
			blocks = 200;
		float gap = blocks > 1 ? 2.0f : 0.0f;
		float block_w = (iw - gap * (float)(blocks - 1)) / (float)blocks;
		if (block_w < 1.0f) {
			gap = 0.0f;
			block_w = iw / (float)blocks;
		}
		int filled = (int)floor(frac * (double)blocks + 0.5);
		if (filled > blocks)
			filled = blocks;
		for (int i = 0; i < blocks; i++) {
			float bx = ix + (float)i * (block_w + gap);
			gboolean is_filled = priv->inverted ? (i >= blocks - filled) : (i < filled);
			GdkRGBA c = is_filled ? fill : empty;
			dtk_wx_draw_rounded(snapshot, bx, iy, block_w, ih, 2.0f,
					    ((guint32)(c.alpha * 255.0f + 0.5f) << 24) |
						    ((guint32)(c.red * 255.0f + 0.5f) << 16) |
						    ((guint32)(c.green * 255.0f + 0.5f) << 8) |
						    (guint32)(c.blue * 255.0f + 0.5f));
		}
	}
	gtk_snapshot_pop(snapshot);
}

static void gtk_level_bar_dispose(GObject *object)
{
	GtkLevelBarPrivate *priv = lb_priv(GTK_LEVEL_BAR(object));
	if (priv->offsets) {
		g_ptr_array_free(priv->offsets, TRUE);
		priv->offsets = NULL;
	}
	G_OBJECT_CLASS(gtk_level_bar_parent_class)->dispose(object);
}

static void gtk_level_bar_class_init(GtkLevelBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_level_bar_set_property;
	object_class->get_property = gtk_level_bar_get_property;
	object_class->dispose = gtk_level_bar_dispose;
	widget_class->measure = gtk_level_bar_measure;
	widget_class->snapshot = gtk_level_bar_snapshot;
	gtk_widget_class_set_css_name(widget_class, "levelbar");

	lb_props[PROP_LB_VALUE] =
		g_param_spec_double("value", "Value", "Current value", -1e300, 1e300, 0.0,
				    G_PARAM_READWRITE);
	lb_props[PROP_LB_MIN] =
		g_param_spec_double("min-value", "Min value", "Minimum value", -1e300, 1e300, 0.0,
				    G_PARAM_READWRITE);
	lb_props[PROP_LB_MAX] =
		g_param_spec_double("max-value", "Max value", "Maximum value", -1e300, 1e300, 1.0,
				    G_PARAM_READWRITE);
	lb_props[PROP_LB_MODE] =
		g_param_spec_int("mode", "Mode", "Rendering mode", 0, 1,
				 GTK_LEVEL_BAR_MODE_CONTINUOUS, G_PARAM_READWRITE);
	lb_props[PROP_LB_INVERTED] =
		g_param_spec_boolean("inverted", "Inverted", "Invert drawing direction", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_LB_PROPS, lb_props);
}

static void gtk_level_bar_init(GtkLevelBar *self)
{
	GtkLevelBarPrivate *priv = lb_priv(self);
	priv->value = 0.0;
	priv->min_value = 0.0;
	priv->max_value = 1.0;
	priv->mode = GTK_LEVEL_BAR_MODE_CONTINUOUS;
	priv->inverted = FALSE;
	priv->offsets = g_ptr_array_new_with_free_func(offset_free);
	gtk_level_bar_add_offset_value(self, GTK_LEVEL_BAR_OFFSET_LOW, 0.25);
	gtk_level_bar_add_offset_value(self, GTK_LEVEL_BAR_OFFSET_HIGH, 0.75);
	gtk_level_bar_add_offset_value(self, GTK_LEVEL_BAR_OFFSET_FULL, 1.0);
	gtk_widget_add_css_class(GTK_WIDGET(self), "continuous");
}

GtkWidget *gtk_level_bar_new(void)
{
	return g_object_new(GTK_TYPE_LEVEL_BAR, NULL);
}

GtkWidget *gtk_level_bar_new_for_interval(double min_value, double max_value)
{
	GtkLevelBar *self = g_object_new(GTK_TYPE_LEVEL_BAR, NULL);
	gtk_level_bar_set_min_value(self, min_value);
	gtk_level_bar_set_max_value(self, max_value);
	return GTK_WIDGET(self);
}

void gtk_level_bar_set_mode(GtkLevelBar *self, GtkLevelBarMode mode)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	GtkLevelBarPrivate *priv = lb_priv(self);
	mode = mode == GTK_LEVEL_BAR_MODE_DISCRETE ? GTK_LEVEL_BAR_MODE_DISCRETE :
						     GTK_LEVEL_BAR_MODE_CONTINUOUS;
	if (priv->mode == mode)
		return;
	priv->mode = mode;
	if (mode == GTK_LEVEL_BAR_MODE_DISCRETE) {
		gtk_widget_add_css_class(GTK_WIDGET(self), "discrete");
		gtk_widget_remove_css_class(GTK_WIDGET(self), "continuous");
	} else {
		gtk_widget_add_css_class(GTK_WIDGET(self), "continuous");
		gtk_widget_remove_css_class(GTK_WIDGET(self), "discrete");
	}
	g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_MODE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkLevelBarMode gtk_level_bar_get_mode(GtkLevelBar *self)
{
	g_return_val_if_fail(GTK_IS_LEVEL_BAR(self), GTK_LEVEL_BAR_MODE_CONTINUOUS);
	return lb_priv(self)->mode;
}

void gtk_level_bar_set_value(GtkLevelBar *self, double value)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	GtkLevelBarPrivate *priv = lb_priv(self);
	if (priv->value == value)
		return;
	priv->value = value;
	g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_VALUE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

double gtk_level_bar_get_value(GtkLevelBar *self)
{
	g_return_val_if_fail(GTK_IS_LEVEL_BAR(self), 0.0);
	return lb_priv(self)->value;
}

void gtk_level_bar_set_min_value(GtkLevelBar *self, double value)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	GtkLevelBarPrivate *priv = lb_priv(self);
	if (priv->min_value == value)
		return;
	priv->min_value = value;
	double old_value = priv->value;
	lb_clamp_to_min(priv);
	g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_MIN]);
	if (priv->value != old_value)
		g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_VALUE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

double gtk_level_bar_get_min_value(GtkLevelBar *self)
{
	g_return_val_if_fail(GTK_IS_LEVEL_BAR(self), 0.0);
	return lb_priv(self)->min_value;
}

void gtk_level_bar_set_max_value(GtkLevelBar *self, double value)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	GtkLevelBarPrivate *priv = lb_priv(self);
	if (priv->max_value == value)
		return;
	priv->max_value = value;
	double old_value = priv->value;
	lb_clamp_to_max(priv);
	g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_MAX]);
	if (priv->value != old_value)
		g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_VALUE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

double gtk_level_bar_get_max_value(GtkLevelBar *self)
{
	g_return_val_if_fail(GTK_IS_LEVEL_BAR(self), 1.0);
	return lb_priv(self)->max_value;
}

void gtk_level_bar_set_inverted(GtkLevelBar *self, gboolean inverted)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	GtkLevelBarPrivate *priv = lb_priv(self);
	inverted = inverted != FALSE;
	if (priv->inverted == inverted)
		return;
	priv->inverted = inverted;
	g_object_notify_by_pspec(G_OBJECT(self), lb_props[PROP_LB_INVERTED]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_level_bar_get_inverted(GtkLevelBar *self)
{
	g_return_val_if_fail(GTK_IS_LEVEL_BAR(self), FALSE);
	return lb_priv(self)->inverted;
}

void gtk_level_bar_add_offset_value(GtkLevelBar *self, const char *name, double value)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	g_return_if_fail(name != NULL);
	GtkLevelBarPrivate *priv = lb_priv(self);
	DtkLevelOffset *off = lb_find_offset(priv, name);
	if (off) {
		off->value = value;
		return;
	}
	off = g_new0(DtkLevelOffset, 1);
	off->name = g_strdup(name);
	off->value = value;
	g_ptr_array_add(priv->offsets, off);
}

void gtk_level_bar_remove_offset_value(GtkLevelBar *self, const char *name)
{
	g_return_if_fail(GTK_IS_LEVEL_BAR(self));
	if (!name)
		return;
	GtkLevelBarPrivate *priv = lb_priv(self);
	for (guint i = 0; i < priv->offsets->len; i++) {
		DtkLevelOffset *off = g_ptr_array_index(priv->offsets, i);
		if (off && g_strcmp0(off->name, name) == 0) {
			g_ptr_array_remove_index(priv->offsets, i);
			return;
		}
	}
}

gboolean gtk_level_bar_get_offset_value(GtkLevelBar *self, const char *name, double *value)
{
	g_return_val_if_fail(GTK_IS_LEVEL_BAR(self), FALSE);
	DtkLevelOffset *off = lb_find_offset(lb_priv(self), name);
	if (!off)
		return FALSE;
	if (value)
		*value = off->value;
	return TRUE;
}
