/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwBin, AdwClamp, AdwClampScrollable, AdwStatusPage and AdwSpinner.
 */
#include "adw-private.h"

#include <math.h>
#include <string.h>

/* ================================================================== */
/* AdwBin                                                             */
/* ================================================================== */

typedef struct {
	GtkWidget *child;
} AdwBinPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwBin, adw_bin, GTK_TYPE_WIDGET)

enum {
	BIN_PROP_0 = 2000,
	BIN_PROP_CHILD,
	N_BIN_PROPS
};
static GParamSpec *bin_props[N_BIN_PROPS];

static AdwBinPrivate *bin_priv(AdwBin *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_BIN);
}

static void adw_bin_get_property(GObject *object, guint prop_id, GValue *value,
				 GParamSpec *pspec)
{
	(void)pspec;
	AdwBin *self = ADW_BIN(object);
	switch (prop_id) {
	case BIN_PROP_CHILD:
		g_value_set_object(value, adw_bin_get_child(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_bin_set_property(GObject *object, guint prop_id, const GValue *value,
				 GParamSpec *pspec)
{
	(void)pspec;
	AdwBin *self = ADW_BIN(object);
	switch (prop_id) {
	case BIN_PROP_CHILD:
		adw_bin_set_child(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_bin_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			    int *minimum, int *natural, int *minimum_baseline,
			    int *natural_baseline)
{
	AdwBin *self = ADW_BIN(widget);
	AdwBinPrivate *priv = bin_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		int child_for = for_size;
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->child, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_bin_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	AdwBin *self = ADW_BIN(widget);
	AdwBinPrivate *priv = bin_priv(self);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->child, css->padding_left, css->padding_top, cw,
				ch, baseline);
}

static void adw_bin_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_bin_dispose(GObject *object)
{
	AdwBin *self = ADW_BIN(object);
	AdwBinPrivate *priv = bin_priv(self);
	priv->child = NULL; /* unparented by GtkWidget dispose */
	G_OBJECT_CLASS(adw_bin_parent_class)->dispose(object);
}

static void adw_bin_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	AdwBin *self = ADW_BIN(widget);
	AdwBinPrivate *priv = bin_priv(self);
	if (priv->child) {
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void adw_bin_class_init(AdwBinClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_bin_get_property;
	object_class->set_property = adw_bin_set_property;
	object_class->dispose = adw_bin_dispose;
	widget_class->measure = adw_bin_measure;
	widget_class->size_allocate = adw_bin_size_allocate;
	widget_class->snapshot = adw_bin_snapshot;
	widget_class->compute_expand = adw_bin_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "widget");

	bin_props[BIN_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_BIN_PROPS, bin_props);
}

static void adw_bin_init(AdwBin *self)
{
	bin_priv(self)->child = NULL;
}

GtkWidget *adw_bin_new(void)
{
	return g_object_new(ADW_TYPE_BIN, NULL);
}

GtkWidget *adw_bin_get_child(AdwBin *self)
{
	g_return_val_if_fail(ADW_IS_BIN(self), NULL);
	return bin_priv(self)->child;
}

void adw_bin_set_child(AdwBin *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_BIN(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwBinPrivate *priv = bin_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("adw_bin_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), bin_props[BIN_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwClamp                                                           */
/* ================================================================== */

struct _AdwClamp {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	int maximum_size;
	int tightening_threshold;
	AdwLengthUnit unit;
	GtkOrientation orientation;
} AdwClampPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwClamp, adw_clamp, GTK_TYPE_WIDGET)

enum {
	CLAMP_PROP_0 = 2100,
	CLAMP_PROP_CHILD,
	CLAMP_PROP_MAXIMUM_SIZE,
	CLAMP_PROP_TIGHTENING_THRESHOLD,
	CLAMP_PROP_UNIT,
	CLAMP_PROP_ORIENTATION,
	N_CLAMP_PROPS
};
static GParamSpec *clamp_props[N_CLAMP_PROPS];

static AdwClampPrivate *clamp_priv(AdwClamp *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_CLAMP);
}

static int clamp_max_px(AdwClamp *self)
{
	AdwClampPrivate *priv = clamp_priv(self);
	return MAX(0, dtk_adw_unit_to_px(priv->unit, priv->maximum_size, GTK_WIDGET(self)));
}

static int clamp_threshold_px(AdwClamp *self)
{
	AdwClampPrivate *priv = clamp_priv(self);
	return MAX(0, dtk_adw_unit_to_px(priv->unit, priv->tightening_threshold,
					 GTK_WIDGET(self)));
}

static double clamp_ease_out_cubic(double t)
{
	if (t <= 0.0)
		return 0.0;
	if (t >= 1.0)
		return 1.0;
	double inv = 1.0 - t;
	return 1.0 - inv * inv * inv;
}

/* Map a child's measured min/nat size to the clamped size (AdwClampLayout::clamp_size_from_child). */
static int clamp_size_from_child(GtkWidget *child, GtkOrientation orientation,
				 int max_px, int threshold_px, int child_size)
{
	int cmin = 0, cnat = 0;
	gtk_widget_measure(child, orientation, -1, &cmin, &cnat, NULL, NULL);
	double maxv = MAX(0, max_px);
	double thr = MAX(0, threshold_px);
	double lower = MAX(MIN(thr, maxv), (double)cmin);
	double top = MAX(lower, maxv);
	double upper = lower + 3.0 * (top - lower);
	if (child_size <= lower)
		return child_size;
	if (child_size >= top)
		return (int)ceil(upper);
	double ease = ((double)child_size - lower) / (top - lower);
	double progress = 1.0 + cbrt(ease - 1.0);
	return (int)ceil(lower + (upper - lower) * progress);
}

/* Map available clamp size to child allocation size (AdwClampLayout::child_size_from_clamp). */
static int clamp_child_from_available(GtkWidget *child, GtkOrientation orientation,
				      int max_px, int threshold_px, int for_size,
				      int *child_maximum)
{
	int cmin = 0, cnat = 0;
	gtk_widget_measure(child, orientation, -1, &cmin, &cnat, NULL, NULL);
	double maxv = MAX(0, max_px);
	double thr = MAX(0, threshold_px);
	double lower = MAX(MIN(thr, maxv), (double)cmin);
	double top = MAX(lower, maxv);
	double upper = lower + 3.0 * (top - lower);
	if (child_maximum)
		*child_maximum = (int)ceil(top);
	if (for_size < 0)
		return MIN(cnat, (int)ceil(top));
	if (for_size <= lower)
		return for_size;
	if (for_size >= upper)
		return (int)ceil(top);
	double progress = ((double)for_size - lower) / (upper - lower);
	return (int)floor(lower + (top - lower) * clamp_ease_out_cubic(progress));
}

static void adw_clamp_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	(void)pspec;
	AdwClamp *self = ADW_CLAMP(object);
	AdwClampPrivate *priv = clamp_priv(self);
	switch (prop_id) {
	case CLAMP_PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case CLAMP_PROP_MAXIMUM_SIZE:
		g_value_set_int(value, priv->maximum_size);
		break;
	case CLAMP_PROP_TIGHTENING_THRESHOLD:
		g_value_set_int(value, priv->tightening_threshold);
		break;
	case CLAMP_PROP_UNIT:
		g_value_set_int(value, (int)priv->unit);
		break;
	case CLAMP_PROP_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_clamp_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	(void)pspec;
	AdwClamp *self = ADW_CLAMP(object);
	switch (prop_id) {
	case CLAMP_PROP_CHILD:
		adw_clamp_set_child(self, g_value_get_object(value));
		break;
	case CLAMP_PROP_MAXIMUM_SIZE:
		adw_clamp_set_maximum_size(self, g_value_get_int(value));
		break;
	case CLAMP_PROP_TIGHTENING_THRESHOLD:
		adw_clamp_set_tightening_threshold(self, g_value_get_int(value));
		break;
	case CLAMP_PROP_UNIT:
		adw_clamp_set_unit(self, g_value_get_int(value));
		break;
	case CLAMP_PROP_ORIENTATION: {
		int o = g_value_get_int(value) == GTK_ORIENTATION_VERTICAL ?
				GTK_ORIENTATION_VERTICAL :
				GTK_ORIENTATION_HORIZONTAL;
		if ((int)clamp_priv(self)->orientation != o) {
			clamp_priv(self)->orientation = o;
			dtk_adw_queue_update(GTK_WIDGET(self));
		}
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_clamp_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	AdwClamp *self = ADW_CLAMP(widget);
	AdwClampPrivate *priv = clamp_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		int child_for = for_size;
		if (for_size >= 0) {
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		if (orientation == priv->orientation) {
			int max_px = clamp_max_px(self);
			int thr_px = clamp_threshold_px(self);
			int child_min = 0, child_nat = 0;
			gtk_widget_measure(priv->child, orientation, child_for, &child_min,
					   &child_nat, &cminb, &cnatb);
			cmin = clamp_size_from_child(priv->child, orientation, max_px,
						     thr_px, child_min);
			cnat = clamp_size_from_child(priv->child, orientation, max_px,
						     thr_px, child_nat);
			if (cminb > -1)
				cminb += (cmin - child_min) / 2;
			if (cnatb > -1)
				cnatb += (cnat - child_nat) / 2;
		} else {
			int max_px = clamp_max_px(self);
			int thr_px = clamp_threshold_px(self);
			int child_max = 0;
			int child_size = clamp_child_from_available(
				priv->child, priv->orientation, max_px, thr_px,
				for_size < 0 ? -1 : child_for, &child_max);
			gtk_widget_measure(priv->child, orientation, child_size, &cmin,
					   &cnat, &cminb, &cnatb);
			if (for_size == -1 && child_size < child_max) {
				gtk_widget_measure(priv->child, orientation, child_max,
						   &cmin, NULL, NULL, NULL);
			}
		}
	}
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_clamp_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	AdwClamp *self = ADW_CLAMP(widget);
	AdwClampPrivate *priv = clamp_priv(self);
	if (!priv->child || !gtk_widget_should_layout(priv->child)) {
		if (priv->child) {
			gtk_widget_remove_css_class(priv->child, "small");
			gtk_widget_remove_css_class(priv->child, "medium");
			gtk_widget_remove_css_class(priv->child, "large");
		}
		return;
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int max_px = clamp_max_px(self);
	int thr_px = clamp_threshold_px(self);
	int child_max = 0;
	int cw = inner_w, ch = inner_h;
	int x = inner_x, y = inner_y;
	int clamped = 0;
	if (priv->orientation == GTK_ORIENTATION_HORIZONTAL) {
		cw = clamp_child_from_available(priv->child, GTK_ORIENTATION_HORIZONTAL,
						max_px, thr_px, inner_w, &child_max);
		x = inner_x + (inner_w - cw) / 2;
		clamped = cw;
	} else {
		ch = clamp_child_from_available(priv->child, GTK_ORIENTATION_VERTICAL,
						max_px, thr_px, inner_h, &child_max);
		y = inner_y + (inner_h - ch) / 2;
		clamped = ch;
	}
	int child_min = 0, child_nat = 0;
	gtk_widget_measure(priv->child, priv->orientation, -1, &child_min, &child_nat, NULL,
			   NULL);
	int lower = MAX(MIN(thr_px, max_px), child_min);
	int top = MAX(lower, max_px);
	if (clamped >= top) {
		gtk_widget_remove_css_class(priv->child, "small");
		gtk_widget_remove_css_class(priv->child, "medium");
		gtk_widget_add_css_class(priv->child, "large");
	} else if (clamped <= lower) {
		gtk_widget_add_css_class(priv->child, "small");
		gtk_widget_remove_css_class(priv->child, "medium");
		gtk_widget_remove_css_class(priv->child, "large");
	} else {
		gtk_widget_remove_css_class(priv->child, "small");
		gtk_widget_add_css_class(priv->child, "medium");
		gtk_widget_remove_css_class(priv->child, "large");
	}
	dtk_widget_layout_child(widget, priv->child, x, y, cw, ch, baseline);
}

static void adw_clamp_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_clamp_dispose(GObject *object)
{
	AdwClamp *self = ADW_CLAMP(object);
	clamp_priv(self)->child = NULL;
	G_OBJECT_CLASS(adw_clamp_parent_class)->dispose(object);
}

static void adw_clamp_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	AdwClamp *self = ADW_CLAMP(widget);
	AdwClampPrivate *priv = clamp_priv(self);
	if (priv->child) {
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void adw_clamp_class_init(AdwClampClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_clamp_get_property;
	object_class->set_property = adw_clamp_set_property;
	object_class->dispose = adw_clamp_dispose;
	widget_class->measure = adw_clamp_measure;
	widget_class->size_allocate = adw_clamp_size_allocate;
	widget_class->snapshot = adw_clamp_snapshot;
	widget_class->compute_expand = adw_clamp_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "clamp");

	clamp_props[CLAMP_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	clamp_props[CLAMP_PROP_MAXIMUM_SIZE] =
		g_param_spec_int("maximum-size", "Maximum size", "Maximum size", 0, 1000000,
				 600, G_PARAM_READWRITE);
	clamp_props[CLAMP_PROP_TIGHTENING_THRESHOLD] =
		g_param_spec_int("tightening-threshold", "Tightening threshold",
				 "Tightening threshold", 0, 1000000, 400, G_PARAM_READWRITE);
	clamp_props[CLAMP_PROP_UNIT] =
		g_param_spec_int("unit", "Unit", "Length unit", ADW_LENGTH_UNIT_PX,
				 ADW_LENGTH_UNIT_SP, ADW_LENGTH_UNIT_SP, G_PARAM_READWRITE);
	clamp_props[CLAMP_PROP_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CLAMP_PROPS, clamp_props);
}

static void adw_clamp_init(AdwClamp *self)
{
	AdwClampPrivate *priv = clamp_priv(self);
	priv->child = NULL;
	priv->maximum_size = 600;
	priv->tightening_threshold = 400;
	priv->unit = ADW_LENGTH_UNIT_SP;
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
}

GtkWidget *adw_clamp_new(void)
{
	return g_object_new(ADW_TYPE_CLAMP, NULL);
}

GtkWidget *adw_clamp_get_child(AdwClamp *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP(self), NULL);
	return clamp_priv(self)->child;
}

void adw_clamp_set_child(AdwClamp *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_CLAMP(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwClampPrivate *priv = clamp_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("adw_clamp_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), clamp_props[CLAMP_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

int adw_clamp_get_maximum_size(AdwClamp *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP(self), 0);
	return clamp_priv(self)->maximum_size;
}

void adw_clamp_set_maximum_size(AdwClamp *self, int maximum_size)
{
	g_return_if_fail(ADW_IS_CLAMP(self));
	AdwClampPrivate *priv = clamp_priv(self);
	if (maximum_size < 0)
		maximum_size = 0;
	if (priv->maximum_size == maximum_size)
		return;
	priv->maximum_size = maximum_size;
	g_object_notify_by_pspec(G_OBJECT(self), clamp_props[CLAMP_PROP_MAXIMUM_SIZE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

int adw_clamp_get_tightening_threshold(AdwClamp *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP(self), 0);
	return clamp_priv(self)->tightening_threshold;
}

void adw_clamp_set_tightening_threshold(AdwClamp *self, int tightening_threshold)
{
	g_return_if_fail(ADW_IS_CLAMP(self));
	AdwClampPrivate *priv = clamp_priv(self);
	if (tightening_threshold < 0)
		tightening_threshold = 0;
	if (priv->tightening_threshold == tightening_threshold)
		return;
	priv->tightening_threshold = tightening_threshold;
	g_object_notify_by_pspec(G_OBJECT(self), clamp_props[CLAMP_PROP_TIGHTENING_THRESHOLD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwLengthUnit adw_clamp_get_unit(AdwClamp *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP(self), ADW_LENGTH_UNIT_PX);
	return clamp_priv(self)->unit;
}

void adw_clamp_set_unit(AdwClamp *self, AdwLengthUnit unit)
{
	g_return_if_fail(ADW_IS_CLAMP(self));
	AdwClampPrivate *priv = clamp_priv(self);
	if ((int)unit < ADW_LENGTH_UNIT_PX || (int)unit > ADW_LENGTH_UNIT_SP)
		return;
	if (priv->unit == unit)
		return;
	priv->unit = unit;
	g_object_notify_by_pspec(G_OBJECT(self), clamp_props[CLAMP_PROP_UNIT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwClampScrollable                                                 */
/* ================================================================== */

struct _AdwClampScrollable {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	GtkAdjustment *hadjustment;
	GtkAdjustment *vadjustment;
	int maximum_size;
	int tightening_threshold;
	AdwLengthUnit unit;
	GtkOrientation orientation;
} AdwClampScrollablePrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwClampScrollable, adw_clamp_scrollable, GTK_TYPE_WIDGET)

enum {
	CLAMP_SCROLL_PROP_0 = 2200,
	CLAMP_SCROLL_PROP_CHILD,
	CLAMP_SCROLL_PROP_HADJUSTMENT,
	CLAMP_SCROLL_PROP_VADJUSTMENT,
	CLAMP_SCROLL_PROP_MAXIMUM_SIZE,
	CLAMP_SCROLL_PROP_TIGHTENING_THRESHOLD,
	CLAMP_SCROLL_PROP_UNIT,
	CLAMP_SCROLL_PROP_ORIENTATION,
	N_CLAMP_SCROLL_PROPS
};
static GParamSpec *clamp_scroll_props[N_CLAMP_SCROLL_PROPS];

static AdwClampScrollablePrivate *clamp_scroll_priv(AdwClampScrollable *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_CLAMP_SCROLLABLE);
}

static int clamp_scroll_max_px(AdwClampScrollable *self)
{
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	return MAX(0, dtk_adw_unit_to_px(priv->unit, priv->maximum_size, GTK_WIDGET(self)));
}

static void adw_clamp_scrollable_get_property(GObject *object, guint prop_id, GValue *value,
					      GParamSpec *pspec)
{
	(void)pspec;
	AdwClampScrollable *self = ADW_CLAMP_SCROLLABLE(object);
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	switch (prop_id) {
	case CLAMP_SCROLL_PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case CLAMP_SCROLL_PROP_HADJUSTMENT:
		g_value_set_object(value, priv->hadjustment);
		break;
	case CLAMP_SCROLL_PROP_VADJUSTMENT:
		g_value_set_object(value, priv->vadjustment);
		break;
	case CLAMP_SCROLL_PROP_MAXIMUM_SIZE:
		g_value_set_int(value, priv->maximum_size);
		break;
	case CLAMP_SCROLL_PROP_TIGHTENING_THRESHOLD:
		g_value_set_int(value, priv->tightening_threshold);
		break;
	case CLAMP_SCROLL_PROP_UNIT:
		g_value_set_int(value, (int)priv->unit);
		break;
	case CLAMP_SCROLL_PROP_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_clamp_scrollable_set_property(GObject *object, guint prop_id,
					      const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwClampScrollable *self = ADW_CLAMP_SCROLLABLE(object);
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	switch (prop_id) {
	case CLAMP_SCROLL_PROP_CHILD:
		adw_clamp_scrollable_set_child(self, g_value_get_object(value));
		break;
	case CLAMP_SCROLL_PROP_HADJUSTMENT: {
		GtkAdjustment *adj = g_value_get_object(value);
		if (adj == priv->hadjustment)
			return;
		g_clear_object(&priv->hadjustment);
		priv->hadjustment = adj ? g_object_ref(adj) : NULL;
		g_object_notify_by_pspec(G_OBJECT(self),
					 clamp_scroll_props[CLAMP_SCROLL_PROP_HADJUSTMENT]);
		dtk_adw_queue_update(GTK_WIDGET(self));
		break;
	}
	case CLAMP_SCROLL_PROP_VADJUSTMENT: {
		GtkAdjustment *adj = g_value_get_object(value);
		if (adj == priv->vadjustment)
			return;
		g_clear_object(&priv->vadjustment);
		priv->vadjustment = adj ? g_object_ref(adj) : NULL;
		g_object_notify_by_pspec(G_OBJECT(self),
					 clamp_scroll_props[CLAMP_SCROLL_PROP_VADJUSTMENT]);
		dtk_adw_queue_update(GTK_WIDGET(self));
		break;
	}
	case CLAMP_SCROLL_PROP_MAXIMUM_SIZE:
		adw_clamp_scrollable_set_maximum_size(self, g_value_get_int(value));
		break;
	case CLAMP_SCROLL_PROP_TIGHTENING_THRESHOLD:
		adw_clamp_scrollable_set_tightening_threshold(self, g_value_get_int(value));
		break;
	case CLAMP_SCROLL_PROP_UNIT:
		adw_clamp_scrollable_set_unit(self, g_value_get_int(value));
		break;
	case CLAMP_SCROLL_PROP_ORIENTATION: {
		int o = g_value_get_int(value) == GTK_ORIENTATION_VERTICAL ?
				GTK_ORIENTATION_VERTICAL :
				GTK_ORIENTATION_HORIZONTAL;
		if ((int)priv->orientation != o) {
			priv->orientation = o;
			dtk_adw_queue_update(GTK_WIDGET(self));
		}
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_clamp_scrollable_measure(GtkWidget *widget, GtkOrientation orientation,
					 int for_size, int *minimum, int *natural,
					 int *minimum_baseline, int *natural_baseline)
{
	AdwClampScrollable *self = ADW_CLAMP_SCROLLABLE(widget);
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		int child_for = for_size;
		if (for_size >= 0) {
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		if (orientation == priv->orientation) {
			int max_px = clamp_scroll_max_px(self);
			int thr_px = dtk_adw_unit_to_px(priv->unit,
							priv->tightening_threshold,
							widget);
			int child_min = 0, child_nat = 0;
			gtk_widget_measure(priv->child, orientation, child_for, &child_min,
					   &child_nat, &cminb, &cnatb);
			cmin = clamp_size_from_child(priv->child, orientation, max_px,
						     MAX(0, thr_px), child_min);
			cnat = clamp_size_from_child(priv->child, orientation, max_px,
						     MAX(0, thr_px), child_nat);
			if (cminb > -1)
				cminb += (cmin - child_min) / 2;
			if (cnatb > -1)
				cnatb += (cnat - child_nat) / 2;
		} else {
			int max_px = clamp_scroll_max_px(self);
			int thr_px = MAX(0, dtk_adw_unit_to_px(priv->unit,
							       priv->tightening_threshold,
							       widget));
			int child_max = 0;
			int child_size = clamp_child_from_available(
				priv->child, priv->orientation, max_px, thr_px,
				for_size < 0 ? -1 : child_for, &child_max);
			gtk_widget_measure(priv->child, orientation, child_size, &cmin,
					   &cnat, &cminb, &cnatb);
			if (for_size == -1 && child_size < child_max)
				gtk_widget_measure(priv->child, orientation, child_max,
						   &cmin, NULL, NULL, NULL);
		}
	}
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_clamp_scrollable_size_allocate(GtkWidget *widget, int width, int height,
					       int baseline)
{
	AdwClampScrollable *self = ADW_CLAMP_SCROLLABLE(widget);
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	if (!priv->child || !gtk_widget_should_layout(priv->child)) {
		if (priv->child) {
			gtk_widget_remove_css_class(priv->child, "small");
			gtk_widget_remove_css_class(priv->child, "medium");
			gtk_widget_remove_css_class(priv->child, "large");
		}
		return;
	}
	int cnat_w = 0, cnat_h = 0;
	gtk_widget_measure(priv->child, GTK_ORIENTATION_HORIZONTAL, -1, NULL, &cnat_w,
			   NULL, NULL);
	gtk_widget_measure(priv->child, GTK_ORIENTATION_VERTICAL, -1, NULL, &cnat_h, NULL,
			   NULL);
	int max_px = clamp_scroll_max_px(self);
	int thr_px = MAX(0, dtk_adw_unit_to_px(priv->unit, priv->tightening_threshold,
					       widget));
	int cw = inner_w, ch = inner_h;
	int child_max = 0;
	int clamped = 0;
	if (priv->orientation == GTK_ORIENTATION_HORIZONTAL) {
		cw = clamp_child_from_available(priv->child, GTK_ORIENTATION_HORIZONTAL,
						max_px, thr_px, inner_w, &child_max);
		ch = MAX(inner_h, cnat_h);
		clamped = cw;
	} else {
		ch = clamp_child_from_available(priv->child, GTK_ORIENTATION_VERTICAL,
						max_px, thr_px, inner_h, &child_max);
		cw = MAX(inner_w, cnat_w);
		clamped = ch;
	}
	int child_min = 0;
	gtk_widget_measure(priv->child, priv->orientation, -1, &child_min, NULL, NULL,
			   NULL);
	int lower = MAX(MIN(thr_px, max_px), child_min);
	int top = MAX(lower, max_px);
	if (clamped >= top) {
		gtk_widget_remove_css_class(priv->child, "small");
		gtk_widget_remove_css_class(priv->child, "medium");
		gtk_widget_add_css_class(priv->child, "large");
	} else if (clamped <= lower) {
		gtk_widget_add_css_class(priv->child, "small");
		gtk_widget_remove_css_class(priv->child, "medium");
		gtk_widget_remove_css_class(priv->child, "large");
	} else {
		gtk_widget_remove_css_class(priv->child, "small");
		gtk_widget_add_css_class(priv->child, "medium");
		gtk_widget_remove_css_class(priv->child, "large");
	}
	double hv = priv->hadjustment ? gtk_adjustment_get_value(priv->hadjustment) : 0.0;
	double vv = priv->vadjustment ? gtk_adjustment_get_value(priv->vadjustment) : 0.0;
	int x = inner_x + (inner_w - cw) / 2;
	int y = inner_y + (inner_h - ch) / 2;
	if (cw > inner_w)
		x = inner_x - (int)llround(hv);
	if (ch > inner_h)
		y = inner_y - (int)llround(vv);
	if (priv->hadjustment) {
		gtk_adjustment_set_page_size(priv->hadjustment, inner_w);
		gtk_adjustment_set_upper(priv->hadjustment, MAX(inner_w, cw));
	}
	if (priv->vadjustment) {
		gtk_adjustment_set_page_size(priv->vadjustment, inner_h);
		gtk_adjustment_set_upper(priv->vadjustment, MAX(inner_h, ch));
	}
	dtk_widget_layout_child(widget, priv->child, x, y, cw, ch, baseline);
}

static void adw_clamp_scrollable_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h);
	gtk_snapshot_push_clip(snapshot, &bounds);
	dtk_widget_snapshot_children(widget, snapshot);
	gtk_snapshot_pop(snapshot);
}

static void adw_clamp_scrollable_dispose(GObject *object)
{
	AdwClampScrollable *self = ADW_CLAMP_SCROLLABLE(object);
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	priv->child = NULL;
	g_clear_object(&priv->hadjustment);
	g_clear_object(&priv->vadjustment);
	G_OBJECT_CLASS(adw_clamp_scrollable_parent_class)->dispose(object);
}

static void adw_clamp_scrollable_class_init(AdwClampScrollableClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_clamp_scrollable_get_property;
	object_class->set_property = adw_clamp_scrollable_set_property;
	object_class->dispose = adw_clamp_scrollable_dispose;
	widget_class->measure = adw_clamp_scrollable_measure;
	widget_class->size_allocate = adw_clamp_scrollable_size_allocate;
	widget_class->snapshot = adw_clamp_scrollable_snapshot;
	gtk_widget_class_set_css_name(widget_class, "clamp");

	clamp_scroll_props[CLAMP_SCROLL_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	clamp_scroll_props[CLAMP_SCROLL_PROP_HADJUSTMENT] =
		g_param_spec_object("hadjustment", "Horizontal adjustment",
				    "Horizontal adjustment", GTK_TYPE_ADJUSTMENT,
				    G_PARAM_READWRITE);
	clamp_scroll_props[CLAMP_SCROLL_PROP_VADJUSTMENT] =
		g_param_spec_object("vadjustment", "Vertical adjustment",
				    "Vertical adjustment", GTK_TYPE_ADJUSTMENT,
				    G_PARAM_READWRITE);
	clamp_scroll_props[CLAMP_SCROLL_PROP_MAXIMUM_SIZE] =
		g_param_spec_int("maximum-size", "Maximum size", "Maximum size", 0, 1000000,
				 600, G_PARAM_READWRITE);
	clamp_scroll_props[CLAMP_SCROLL_PROP_TIGHTENING_THRESHOLD] =
		g_param_spec_int("tightening-threshold", "Tightening threshold",
				 "Tightening threshold", 0, 1000000, 400, G_PARAM_READWRITE);
	clamp_scroll_props[CLAMP_SCROLL_PROP_UNIT] =
		g_param_spec_int("unit", "Unit", "Length unit", ADW_LENGTH_UNIT_PX,
				 ADW_LENGTH_UNIT_SP, ADW_LENGTH_UNIT_SP, G_PARAM_READWRITE);
	clamp_scroll_props[CLAMP_SCROLL_PROP_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CLAMP_SCROLL_PROPS,
					  clamp_scroll_props);
}

static void adw_clamp_scrollable_init(AdwClampScrollable *self)
{
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	priv->child = NULL;
	priv->maximum_size = 600;
	priv->tightening_threshold = 400;
	priv->unit = ADW_LENGTH_UNIT_SP;
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
	priv->hadjustment = gtk_adjustment_new(0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
	priv->vadjustment = gtk_adjustment_new(0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
}

GtkWidget *adw_clamp_scrollable_new(void)
{
	return g_object_new(ADW_TYPE_CLAMP_SCROLLABLE, NULL);
}

GtkWidget *adw_clamp_scrollable_get_child(AdwClampScrollable *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP_SCROLLABLE(self), NULL);
	return clamp_scroll_priv(self)->child;
}

void adw_clamp_scrollable_set_child(AdwClampScrollable *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_CLAMP_SCROLLABLE(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("adw_clamp_scrollable_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), clamp_scroll_props[CLAMP_SCROLL_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

int adw_clamp_scrollable_get_maximum_size(AdwClampScrollable *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP_SCROLLABLE(self), 0);
	return clamp_scroll_priv(self)->maximum_size;
}

void adw_clamp_scrollable_set_maximum_size(AdwClampScrollable *self, int maximum_size)
{
	g_return_if_fail(ADW_IS_CLAMP_SCROLLABLE(self));
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	if (maximum_size < 0)
		maximum_size = 0;
	if (priv->maximum_size == maximum_size)
		return;
	priv->maximum_size = maximum_size;
	g_object_notify_by_pspec(G_OBJECT(self),
				 clamp_scroll_props[CLAMP_SCROLL_PROP_MAXIMUM_SIZE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

int adw_clamp_scrollable_get_tightening_threshold(AdwClampScrollable *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP_SCROLLABLE(self), 0);
	return clamp_scroll_priv(self)->tightening_threshold;
}

void adw_clamp_scrollable_set_tightening_threshold(AdwClampScrollable *self,
						   int tightening_threshold)
{
	g_return_if_fail(ADW_IS_CLAMP_SCROLLABLE(self));
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	if (tightening_threshold < 0)
		tightening_threshold = 0;
	if (priv->tightening_threshold == tightening_threshold)
		return;
	priv->tightening_threshold = tightening_threshold;
	g_object_notify_by_pspec(
		G_OBJECT(self),
		clamp_scroll_props[CLAMP_SCROLL_PROP_TIGHTENING_THRESHOLD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwLengthUnit adw_clamp_scrollable_get_unit(AdwClampScrollable *self)
{
	g_return_val_if_fail(ADW_IS_CLAMP_SCROLLABLE(self), ADW_LENGTH_UNIT_PX);
	return clamp_scroll_priv(self)->unit;
}

void adw_clamp_scrollable_set_unit(AdwClampScrollable *self, AdwLengthUnit unit)
{
	g_return_if_fail(ADW_IS_CLAMP_SCROLLABLE(self));
	AdwClampScrollablePrivate *priv = clamp_scroll_priv(self);
	if ((int)unit < ADW_LENGTH_UNIT_PX || (int)unit > ADW_LENGTH_UNIT_SP)
		return;
	if (priv->unit == unit)
		return;
	priv->unit = unit;
	g_object_notify_by_pspec(G_OBJECT(self), clamp_scroll_props[CLAMP_SCROLL_PROP_UNIT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwStatusPage                                                      */
/* ================================================================== */

struct _AdwStatusPage {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *icon_image;
	GtkWidget *title_label;
	GtkWidget *desc_label;
	GtkWidget *child;
	char *icon_name;
	GdkPaintable *paintable; /* owned */
	char *title;
	char *description;
} AdwStatusPagePrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwStatusPage, adw_status_page, GTK_TYPE_WIDGET)

enum {
	SP_PROP_0 = 2300,
	SP_PROP_ICON_NAME,
	SP_PROP_PAINTABLE,
	SP_PROP_TITLE,
	SP_PROP_DESCRIPTION,
	SP_PROP_CHILD,
	N_SP_PROPS
};
static GParamSpec *sp_props[N_SP_PROPS];

static AdwStatusPagePrivate *sp_priv(AdwStatusPage *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_STATUS_PAGE);
}

static gboolean sp_has_icon(AdwStatusPage *self)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	return (priv->icon_name && *priv->icon_name) || priv->paintable != NULL;
}

static void sp_update_visibility(AdwStatusPage *self)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (priv->icon_image)
		gtk_widget_set_visible(priv->icon_image, sp_has_icon(self));
	if (priv->title_label)
		gtk_widget_set_visible(priv->title_label, priv->title && *priv->title);
	if (priv->desc_label)
		gtk_widget_set_visible(priv->desc_label,
				       priv->description && *priv->description);
	if (priv->child)
		gtk_widget_set_visible(priv->child, TRUE);
}

static void sp_sync_icon(AdwStatusPage *self)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (!priv->icon_image)
		return;
	if (priv->paintable)
		gtk_image_set_from_paintable(GTK_IMAGE(priv->icon_image), priv->paintable);
	else if (priv->icon_name && *priv->icon_name)
		gtk_image_set_from_icon_name(GTK_IMAGE(priv->icon_image), priv->icon_name);
	sp_update_visibility(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void adw_status_page_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	AdwStatusPage *self = ADW_STATUS_PAGE(object);
	AdwStatusPagePrivate *priv = sp_priv(self);
	switch (prop_id) {
	case SP_PROP_ICON_NAME:
		g_value_set_string(value, priv->icon_name);
		break;
	case SP_PROP_PAINTABLE:
		g_value_set_object(value, priv->paintable);
		break;
	case SP_PROP_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case SP_PROP_DESCRIPTION:
		g_value_set_string(value, priv->description);
		break;
	case SP_PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_status_page_set_property(GObject *object, guint prop_id,
					 const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwStatusPage *self = ADW_STATUS_PAGE(object);
	switch (prop_id) {
	case SP_PROP_ICON_NAME:
		adw_status_page_set_icon_name(self, g_value_get_string(value));
		break;
	case SP_PROP_PAINTABLE:
		adw_status_page_set_paintable(self, g_value_get_object(value));
		break;
	case SP_PROP_TITLE:
		adw_status_page_set_title(self, g_value_get_string(value));
		break;
	case SP_PROP_DESCRIPTION:
		adw_status_page_set_description(self, g_value_get_string(value));
		break;
	case SP_PROP_CHILD:
		adw_status_page_set_child(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

struct SpPart {
	GtkWidget *widget;
	int min_w, nat_w, min_h, nat_h;
};

static int sp_collect_parts(AdwStatusPage *self, struct SpPart *parts, int max_parts)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	struct SpPart all[4] = {
		{ priv->icon_image, 0, 0, 0, 0 },
		{ priv->title_label, 0, 0, 0, 0 },
		{ priv->desc_label, 0, 0, 0, 0 },
		{ priv->child, 0, 0, 0, 0 },
	};
	int n = 0;
	for (int i = 0; i < 4; i++) {
		GtkWidget *w = all[i].widget;
		if (!w || !gtk_widget_get_visible(w))
			continue;
		if (gtk_widget_get_parent(w) != GTK_WIDGET(self))
			continue;
		if (gtk_widget_get_child_visible(w) == FALSE && w != priv->child)
			continue;
		if (n < max_parts)
			parts[n] = all[i];
		n++;
	}
	return n;
}

#define SP_SPACING 16
#define SP_SECTION_SPACING 37
#define SP_COMPACT_SPACING 4
#define SP_COMPACT_SECTION_SPACING 8

static int sp_part_kind(AdwStatusPage *self, struct SpPart *part)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (part->widget == priv->icon_image)
		return 0;
	if (part->widget == priv->child)
		return 2;
	return 1;
}

static int sp_gap_for(gboolean compact, int prev_kind, int kind)
{
	if (prev_kind < 0)
		return 0;
	if (prev_kind == 1 && kind == 1)
		return compact ? SP_COMPACT_SPACING : SP_SPACING;
	return compact ? SP_COMPACT_SECTION_SPACING : SP_SECTION_SPACING;
}

/* Compact status pages use the same ancestor .compact class that the
 * window adds automatically on small logical surfaces. */
static gboolean sp_is_compact(AdwStatusPage *self)
{
	for (GtkWidget *w = GTK_WIDGET(self); w; w = gtk_widget_get_parent(w))
		if (gtk_widget_has_css_class(w, "compact"))
			return TRUE;
	return FALSE;
}

static void sp_sync_icon_size(AdwStatusPage *self, gboolean compact)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (!priv->icon_image)
		return;
	int size = compact ? 36 : 96;
	if (gtk_image_get_pixel_size(GTK_IMAGE(priv->icon_image)) != size)
		gtk_image_set_pixel_size(GTK_IMAGE(priv->icon_image), size);
}

static void adw_status_page_measure(GtkWidget *widget, GtkOrientation orientation,
				    int for_size, int *minimum, int *natural,
				    int *minimum_baseline, int *natural_baseline)
{
	AdwStatusPage *self = ADW_STATUS_PAGE(widget);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	gboolean compact = sp_is_compact(self);
	sp_sync_icon_size(self, compact);
	struct SpPart parts[4];
	int n = sp_collect_parts(self, parts, 4);
	int pad_h = css->padding_left + css->padding_right;
	int pad_v = css->padding_top + css->padding_bottom;
	int min = 0, nat = 0;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int max_min = 0, max_nat = 0;
		for (int i = 0; i < n; i++) {
			gtk_widget_measure(parts[i].widget, orientation, -1, &parts[i].min_w,
					   &parts[i].nat_w, NULL, NULL);
			max_min = MAX(max_min, parts[i].min_w);
			max_nat = MAX(max_nat, parts[i].nat_w);
		}
		if (max_nat > 480)
			max_nat = MAX(max_min, 480);
		min = max_min + pad_h;
		nat = max_nat + pad_h;
		min = MAX(min, css->min_width);
		nat = MAX(nat, min);
	} else {
		int child_for = -1;
		if (for_size >= 0) {
			child_for = for_size - pad_h;
			if (child_for < 0)
				child_for = 0;
			if (child_for > 480)
				child_for = 480;
		}
		int sum_nat = 0, text_total = 0;
		int prev_kind = -1;
		for (int i = 0; i < n; i++) {
			int kind = sp_part_kind(self, &parts[i]);
			int gap = sp_gap_for(compact, prev_kind, kind);
			sum_nat += gap;
			gtk_widget_measure(parts[i].widget, orientation, child_for,
					   &parts[i].min_h, &parts[i].nat_h, NULL, NULL);
			sum_nat += parts[i].nat_h;
			if (kind == 1) {
				if (prev_kind == 1)
					text_total += gap;
				text_total += parts[i].nat_h;
			}
			prev_kind = kind;
		}
		nat = sum_nat + pad_v;
		/* Mirrors the upstream scrolled-window minimum: the text block
		 * can shrink while margins, spacing and the child clip. */
		min = text_total > 0 ? text_total : nat;
		min = MAX(min, css->min_height);
		nat = MAX(nat, min);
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

static void adw_status_page_size_allocate(GtkWidget *widget, int width, int height,
					  int baseline)
{
	(void)baseline;
	AdwStatusPage *self = ADW_STATUS_PAGE(widget);
	AdwStatusPagePrivate *priv = sp_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	gboolean compact = sp_is_compact(self);
	sp_sync_icon_size(self, compact);
	struct SpPart parts[4];
	int n = sp_collect_parts(self, parts, 4);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int col_w = inner_w > 480 ? 480 : inner_w;
	int col_x = inner_x + (inner_w - col_w) / 2;
	for (int i = 0; i < n; i++) {
		gtk_widget_measure(parts[i].widget, GTK_ORIENTATION_HORIZONTAL, -1,
				   &parts[i].min_w, &parts[i].nat_w, NULL, NULL);
		gtk_widget_measure(parts[i].widget, GTK_ORIENTATION_VERTICAL, col_w,
				   &parts[i].min_h, &parts[i].nat_h, NULL, NULL);
		parts[i].nat_h = MAX(parts[i].nat_h, parts[i].min_h);
	}
	int start = 0;
	gboolean tight = FALSE;
	int total_h = 0;
	/* Measure with gaps, optionally skipping the decorative icon if the
	 * compact content would still overflow the available height. */
	for (;;) {
		total_h = 0;
		int prev_kind = -1;
		for (int i = start; i < n; i++) {
			int kind = sp_part_kind(self, &parts[i]);
			total_h += tight ? 0 : sp_gap_for(compact, prev_kind, kind);
			total_h += parts[i].nat_h;
			prev_kind = kind;
		}
		if (compact && total_h > inner_h && start == 0 && n > 0 &&
		    parts[0].widget == priv->icon_image) {
			start = 1;
			continue;
		}
		if (compact && total_h > inner_h && !tight) {
			tight = TRUE;
			continue;
		}
		break;
	}
	if (start > 0 && priv->icon_image)
		dtk_widget_layout_child(widget, priv->icon_image, 0, 0, 0, 0, -1);
	int y = inner_y;
	if (total_h < inner_h)
		y += (inner_h - total_h) / 2;
	int prev_kind = -1;
	for (int i = start; i < n; i++) {
		int kind = sp_part_kind(self, &parts[i]);
		if (!tight)
			y += sp_gap_for(compact, prev_kind, kind);
		int part_w = col_w;
		int part_x = col_x;
		if (parts[i].widget == priv->child) {
			GtkAlign halign = gtk_widget_get_halign(parts[i].widget);
			if (halign != GTK_ALIGN_FILL) {
				part_w = MIN(col_w, parts[i].nat_w);
				if (part_w < parts[i].min_w)
					part_w = MIN(col_w, parts[i].min_w);
				if (halign == GTK_ALIGN_CENTER)
					part_x = col_x + (col_w - part_w) / 2;
				else if (halign == GTK_ALIGN_END)
					part_x = col_x + col_w - part_w;
			}
		}
		dtk_widget_layout_child(widget, parts[i].widget, part_x, y, part_w,
					parts[i].nat_h, -1);
		y += parts[i].nat_h;
		prev_kind = kind;
	}
}

static void adw_status_page_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	graphene_rect_t clip = GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h);
	gtk_snapshot_push_clip(snapshot, &clip);
	dtk_widget_snapshot_children(widget, snapshot);
	gtk_snapshot_pop(snapshot);
}

static void adw_status_page_dispose(GObject *object)
{
	AdwStatusPage *self = ADW_STATUS_PAGE(object);
	AdwStatusPagePrivate *priv = sp_priv(self);
	priv->child = NULL;
	priv->icon_image = NULL;
	priv->title_label = NULL;
	priv->desc_label = NULL;
	g_clear_object(&priv->paintable);
	g_clear_pointer(&priv->icon_name, g_free);
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->description, g_free);
	G_OBJECT_CLASS(adw_status_page_parent_class)->dispose(object);
}

static void adw_status_page_class_init(AdwStatusPageClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_status_page_get_property;
	object_class->set_property = adw_status_page_set_property;
	object_class->dispose = adw_status_page_dispose;
	widget_class->measure = adw_status_page_measure;
	widget_class->size_allocate = adw_status_page_size_allocate;
	widget_class->snapshot = adw_status_page_snapshot;
	gtk_widget_class_set_css_name(widget_class, "statuspage");

	sp_props[SP_PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL,
				    G_PARAM_READWRITE);
	sp_props[SP_PROP_PAINTABLE] =
		g_param_spec_object("paintable", "Paintable", "Icon paintable",
				    GDK_TYPE_PAINTABLE, G_PARAM_READWRITE);
	sp_props[SP_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Title", "", G_PARAM_READWRITE);
	sp_props[SP_PROP_DESCRIPTION] =
		g_param_spec_string("description", "Description", "Description", "",
				    G_PARAM_READWRITE);
	sp_props[SP_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SP_PROPS, sp_props);
}

static void adw_status_page_init(AdwStatusPage *self)
{
	AdwStatusPagePrivate *priv = sp_priv(self);
	priv->icon_name = NULL;
	priv->paintable = NULL;
	priv->title = g_strdup("");
	priv->description = g_strdup("");
	priv->child = NULL;

	priv->icon_image = gtk_image_new_from_icon_name("");
	gtk_widget_add_css_class(priv->icon_image, "icon");
	gtk_widget_set_can_target(priv->icon_image, FALSE);
	gtk_widget_set_visible(priv->icon_image, FALSE);
	gtk_widget_set_parent(priv->icon_image, GTK_WIDGET(self));

	priv->title_label = dtk_adw_label_new("", "title");
	gtk_widget_add_css_class(priv->title_label, "title-1");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(priv->title_label), GTK_JUSTIFY_CENTER);
	gtk_label_set_wrap(GTK_LABEL(priv->title_label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(priv->title_label), PANGO_WRAP_WORD_CHAR);
	gtk_widget_set_visible(priv->title_label, FALSE);
	gtk_widget_set_parent(priv->title_label, GTK_WIDGET(self));

	priv->desc_label = dtk_adw_label_new("", "description");
	gtk_label_set_xalign(GTK_LABEL(priv->desc_label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(priv->desc_label), GTK_JUSTIFY_CENTER);
	gtk_label_set_wrap(GTK_LABEL(priv->desc_label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(priv->desc_label), PANGO_WRAP_WORD_CHAR);
	gtk_widget_set_visible(priv->desc_label, FALSE);
	gtk_widget_set_parent(priv->desc_label, GTK_WIDGET(self));
}

GtkWidget *adw_status_page_new(void)
{
	return g_object_new(ADW_TYPE_STATUS_PAGE, NULL);
}

const char *adw_status_page_get_icon_name(AdwStatusPage *self)
{
	g_return_val_if_fail(ADW_IS_STATUS_PAGE(self), NULL);
	return sp_priv(self)->icon_name;
}

void adw_status_page_set_icon_name(AdwStatusPage *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_STATUS_PAGE(self));
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (icon_name && !*icon_name)
		icon_name = NULL;
	if (g_strcmp0(priv->icon_name, icon_name) == 0 && !priv->paintable)
		return;
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	g_clear_object(&priv->paintable);
	sp_sync_icon(self);
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_ICON_NAME]);
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_PAINTABLE]);
}

GdkPaintable *adw_status_page_get_paintable(AdwStatusPage *self)
{
	g_return_val_if_fail(ADW_IS_STATUS_PAGE(self), NULL);
	return sp_priv(self)->paintable;
}

void adw_status_page_set_paintable(AdwStatusPage *self, GdkPaintable *paintable)
{
	g_return_if_fail(ADW_IS_STATUS_PAGE(self));
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (priv->paintable == paintable && !(priv->icon_name && *priv->icon_name))
		return;
	g_clear_object(&priv->paintable);
	if (paintable)
		priv->paintable = g_object_ref(paintable);
	g_clear_pointer(&priv->icon_name, g_free);
	if (priv->paintable && priv->icon_image)
		sp_sync_icon_size(self, sp_is_compact(self));
	sp_sync_icon(self);
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_PAINTABLE]);
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_ICON_NAME]);
}

const char *adw_status_page_get_title(AdwStatusPage *self)
{
	g_return_val_if_fail(ADW_IS_STATUS_PAGE(self), NULL);
	return sp_priv(self)->title;
}

void adw_status_page_set_title(AdwStatusPage *self, const char *title)
{
	g_return_if_fail(ADW_IS_STATUS_PAGE(self));
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	gtk_label_set_text(GTK_LABEL(priv->title_label), title);
	sp_update_visibility(self);
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_TITLE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

const char *adw_status_page_get_description(AdwStatusPage *self)
{
	g_return_val_if_fail(ADW_IS_STATUS_PAGE(self), NULL);
	return sp_priv(self)->description;
}

void adw_status_page_set_description(AdwStatusPage *self, const char *description)
{
	g_return_if_fail(ADW_IS_STATUS_PAGE(self));
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (!description)
		description = "";
	if (g_strcmp0(priv->description, description) == 0)
		return;
	g_free(priv->description);
	priv->description = g_strdup(description);
	gtk_label_set_text(GTK_LABEL(priv->desc_label), description);
	sp_update_visibility(self);
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_DESCRIPTION]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

GtkWidget *adw_status_page_get_child(AdwStatusPage *self)
{
	g_return_val_if_fail(ADW_IS_STATUS_PAGE(self), NULL);
	return sp_priv(self)->child;
}

void adw_status_page_set_child(AdwStatusPage *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_STATUS_PAGE(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwStatusPagePrivate *priv = sp_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("adw_status_page_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), sp_props[SP_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwSpinner                                                         */
/* ================================================================== */

struct _AdwSpinner {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *spinner;
} AdwSpinnerPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwSpinner, adw_spinner, GTK_TYPE_WIDGET)

static AdwSpinnerPrivate *spinner_priv(AdwSpinner *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_SPINNER);
}

static void adw_spinner_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *minimum_baseline,
				int *natural_baseline)
{
	AdwSpinner *self = ADW_SPINNER(widget);
	AdwSpinnerPrivate *priv = spinner_priv(self);
	int cmin = 0, cnat = 0;
	if (priv->spinner)
		gtk_widget_measure(priv->spinner, orientation, for_size, &cmin, &cnat, NULL,
				   NULL);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void adw_spinner_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	AdwSpinner *self = ADW_SPINNER(widget);
	AdwSpinnerPrivate *priv = spinner_priv(self);
	if (!priv->spinner)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(priv->spinner, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w,
			   NULL, NULL);
	gtk_widget_measure(priv->spinner, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL,
			   NULL);
	int sw = MIN(inner_w, MAX(min_w, nat_w));
	int sh = MIN(inner_h, MAX(min_h, nat_h));
	dtk_widget_layout_child(widget, priv->spinner, inner_x + (inner_w - sw) / 2,
				inner_y + (inner_h - sh) / 2, sw, sh, baseline);
}

static void adw_spinner_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_spinner_dispose(GObject *object)
{
	spinner_priv(ADW_SPINNER(object))->spinner = NULL;
	G_OBJECT_CLASS(adw_spinner_parent_class)->dispose(object);
}

static void adw_spinner_class_init(AdwSpinnerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = adw_spinner_dispose;
	widget_class->measure = adw_spinner_measure;
	widget_class->size_allocate = adw_spinner_size_allocate;
	widget_class->snapshot = adw_spinner_snapshot;
	gtk_widget_class_set_css_name(widget_class, "spinner");
}

static void adw_spinner_init(AdwSpinner *self)
{
	AdwSpinnerPrivate *priv = spinner_priv(self);
	priv->spinner = gtk_spinner_new();
	gtk_widget_set_can_target(priv->spinner, FALSE);
	gtk_spinner_start(GTK_SPINNER(priv->spinner));
	gtk_widget_set_parent(priv->spinner, GTK_WIDGET(self));
}

GtkWidget *adw_spinner_new(void)
{
	return g_object_new(ADW_TYPE_SPINNER, NULL);
}
