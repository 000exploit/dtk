/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkAdjustment — scrollable range model with lower/upper/value and
 * step/page increments. Emits ::changed when bounds or increments change and
 * ::value-changed whenever the clamped value changes.
 */
#include "gtk-private.h"

#include <float.h>
#include <math.h>

typedef struct {
	double lower;
	double upper;
	double value;
	double step_increment;
	double page_increment;
	double page_size;
} GtkAdjustmentPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkAdjustment, gtk_adjustment, G_TYPE_INITIALLY_UNOWNED)

typedef enum {
	PROP_ADJ_0,
	PROP_ADJ_LOWER,
	PROP_ADJ_UPPER,
	PROP_ADJ_VALUE,
	PROP_ADJ_STEP_INCREMENT,
	PROP_ADJ_PAGE_INCREMENT,
	PROP_ADJ_PAGE_SIZE,
	N_ADJ_PROPS
} AdjustmentProp;

enum {
	SIG_CHANGED,
	SIG_VALUE_CHANGED,
	N_ADJ_SIGNALS
};

static GParamSpec *adj_props[N_ADJ_PROPS];
static guint adj_signals[N_ADJ_SIGNALS];

static GtkAdjustmentPrivate *adj_priv(GtkAdjustment *adj)
{
	return g_type_instance_get_private((GTypeInstance *)adj, GTK_TYPE_ADJUSTMENT);
}

static gboolean roughly_equal(double a, double b)
{
	return fabs(a - b) < 1e-9;
}

static double clamp_value(GtkAdjustmentPrivate *priv, double value)
{
	double max_value = priv->upper - priv->page_size;
	if (max_value < priv->lower)
		max_value = priv->lower;
	if (value < priv->lower)
		value = priv->lower;
	if (value > max_value)
		value = max_value;
	return value;
}

static void adjustment_emit_changed(GtkAdjustment *adj)
{
	g_signal_emit(adj, adj_signals[SIG_CHANGED], 0);
}

static void adjustment_emit_value_changed(GtkAdjustment *adj)
{
	g_signal_emit(adj, adj_signals[SIG_VALUE_CHANGED], 0);
}

static void set_value_internal(GtkAdjustment *adj, double value, gboolean notify)
{
	GtkAdjustmentPrivate *priv = adj_priv(adj);
	double clamped = clamp_value(priv, value);
	if (roughly_equal(priv->value, clamped))
		return;
	priv->value = clamped;
	if (notify) {
		g_object_notify_by_pspec(G_OBJECT(adj), adj_props[PROP_ADJ_VALUE]);
		adjustment_emit_value_changed(adj);
	}
}

static void set_bounds_internal(GtkAdjustment *adj, double lower, double upper,
				double step_increment, double page_increment, double page_size,
				gboolean notify)
{
	GtkAdjustmentPrivate *priv = adj_priv(adj);
	gboolean changed = FALSE;
	if (!roughly_equal(priv->lower, lower)) {
		priv->lower = lower;
		changed = TRUE;
		if (notify)
			g_object_notify_by_pspec(G_OBJECT(adj), adj_props[PROP_ADJ_LOWER]);
	}
	if (!roughly_equal(priv->upper, upper)) {
		priv->upper = upper;
		changed = TRUE;
		if (notify)
			g_object_notify_by_pspec(G_OBJECT(adj), adj_props[PROP_ADJ_UPPER]);
	}
	if (!roughly_equal(priv->step_increment, step_increment)) {
		priv->step_increment = step_increment;
		changed = TRUE;
		if (notify)
			g_object_notify_by_pspec(G_OBJECT(adj),
						 adj_props[PROP_ADJ_STEP_INCREMENT]);
	}
	if (!roughly_equal(priv->page_increment, page_increment)) {
		priv->page_increment = page_increment;
		changed = TRUE;
		if (notify)
			g_object_notify_by_pspec(G_OBJECT(adj),
						 adj_props[PROP_ADJ_PAGE_INCREMENT]);
	}
	if (!roughly_equal(priv->page_size, page_size)) {
		priv->page_size = page_size;
		changed = TRUE;
		if (notify)
			g_object_notify_by_pspec(G_OBJECT(adj), adj_props[PROP_ADJ_PAGE_SIZE]);
	}
	if (upper < lower) {
		/* Keep the interval well-formed without rejecting the update. */
		priv->upper = lower;
	}
	if (changed && notify)
		adjustment_emit_changed(adj);
	double old_value = priv->value;
	double clamped = clamp_value(priv, priv->value);
	if (!roughly_equal(old_value, clamped)) {
		priv->value = clamped;
		if (notify) {
			g_object_notify_by_pspec(G_OBJECT(adj), adj_props[PROP_ADJ_VALUE]);
			adjustment_emit_value_changed(adj);
		}
	}
}

static void gtk_adjustment_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	GtkAdjustment *adj = GTK_ADJUSTMENT(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_ADJ_LOWER:
		gtk_adjustment_set_lower(adj, g_value_get_double(value));
		break;
	case PROP_ADJ_UPPER:
		gtk_adjustment_set_upper(adj, g_value_get_double(value));
		break;
	case PROP_ADJ_VALUE:
		gtk_adjustment_set_value(adj, g_value_get_double(value));
		break;
	case PROP_ADJ_STEP_INCREMENT:
		gtk_adjustment_set_step_increment(adj, g_value_get_double(value));
		break;
	case PROP_ADJ_PAGE_INCREMENT:
		gtk_adjustment_set_page_increment(adj, g_value_get_double(value));
		break;
	case PROP_ADJ_PAGE_SIZE:
		gtk_adjustment_set_page_size(adj, g_value_get_double(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_adjustment_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	GtkAdjustment *adj = GTK_ADJUSTMENT(object);
	GtkAdjustmentPrivate *priv = adj_priv(adj);
	(void)pspec;
	switch (prop_id) {
	case PROP_ADJ_LOWER:
		g_value_set_double(value, priv->lower);
		break;
	case PROP_ADJ_UPPER:
		g_value_set_double(value, priv->upper);
		break;
	case PROP_ADJ_VALUE:
		g_value_set_double(value, priv->value);
		break;
	case PROP_ADJ_STEP_INCREMENT:
		g_value_set_double(value, priv->step_increment);
		break;
	case PROP_ADJ_PAGE_INCREMENT:
		g_value_set_double(value, priv->page_increment);
		break;
	case PROP_ADJ_PAGE_SIZE:
		g_value_set_double(value, priv->page_size);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_adjustment_class_init(GtkAdjustmentClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_adjustment_set_property;
	object_class->get_property = gtk_adjustment_get_property;

	adj_props[PROP_ADJ_LOWER] =
		g_param_spec_double("lower", "Lower", "Lower bound", -DBL_MAX,
				    DBL_MAX, 0.0, G_PARAM_READWRITE);
	adj_props[PROP_ADJ_UPPER] =
		g_param_spec_double("upper", "Upper", "Upper bound", -DBL_MAX,
				    DBL_MAX, 0.0, G_PARAM_READWRITE);
	adj_props[PROP_ADJ_VALUE] =
		g_param_spec_double("value", "Value", "Current value", -DBL_MAX,
				    DBL_MAX, 0.0, G_PARAM_READWRITE);
	adj_props[PROP_ADJ_STEP_INCREMENT] =
		g_param_spec_double("step-increment", "Step increment",
				    "Small step increment", 0.0, DBL_MAX, 1.0,
				    G_PARAM_READWRITE);
	adj_props[PROP_ADJ_PAGE_INCREMENT] =
		g_param_spec_double("page-increment", "Page increment",
				    "Page increment", 0.0, DBL_MAX, 10.0,
				    G_PARAM_READWRITE);
	adj_props[PROP_ADJ_PAGE_SIZE] =
		g_param_spec_double("page-size", "Page size", "Page size", 0.0,
				    DBL_MAX, 0.0, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_ADJ_PROPS, adj_props);

	adj_signals[SIG_CHANGED] =
		g_signal_new("changed", GTK_TYPE_ADJUSTMENT, G_SIGNAL_RUN_FIRST,
			     (guint)G_STRUCT_OFFSET(GtkAdjustmentClass, changed), NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
	adj_signals[SIG_VALUE_CHANGED] =
		g_signal_new("value-changed", GTK_TYPE_ADJUSTMENT, G_SIGNAL_RUN_FIRST,
			     (guint)G_STRUCT_OFFSET(GtkAdjustmentClass, value_changed), NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
}

static void gtk_adjustment_init(GtkAdjustment *self)
{
	GtkAdjustmentPrivate *priv = adj_priv(self);
	priv->lower = 0.0;
	priv->upper = 0.0;
	priv->value = 0.0;
	priv->step_increment = 1.0;
	priv->page_increment = 10.0;
	priv->page_size = 0.0;
}

GtkAdjustment *gtk_adjustment_new(double value, double lower, double upper,
				  double step_increment, double page_increment, double page_size)
{
	GtkAdjustment *adj = g_object_new(GTK_TYPE_ADJUSTMENT, NULL);
	GtkAdjustmentPrivate *priv = adj_priv(adj);
	priv->lower = lower;
	priv->upper = upper > lower ? upper : lower;
	priv->step_increment = step_increment >= 0.0 ? step_increment : 0.0;
	priv->page_increment = page_increment >= 0.0 ? page_increment : 0.0;
	priv->page_size = page_size >= 0.0 ? page_size : 0.0;
	priv->value = clamp_value(priv, value);
	/* Like gtk_adjustment_new() in DTK, return a normal (non-floating)
	 * reference owned by the caller. */
	return g_object_ref_sink(adj);
}

void gtk_adjustment_set_lower(GtkAdjustment *adjustment, double lower)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	set_bounds_internal(adjustment, lower, priv->upper, priv->step_increment,
			    priv->page_increment, priv->page_size, TRUE);
}

double gtk_adjustment_get_lower(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	return adj_priv(adjustment)->lower;
}

void gtk_adjustment_set_upper(GtkAdjustment *adjustment, double upper)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	set_bounds_internal(adjustment, priv->lower, upper, priv->step_increment,
			    priv->page_increment, priv->page_size, TRUE);
}

double gtk_adjustment_get_upper(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	return adj_priv(adjustment)->upper;
}

void gtk_adjustment_set_value(GtkAdjustment *adjustment, double value)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	set_value_internal(adjustment, value, TRUE);
}

double gtk_adjustment_get_value(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	return adj_priv(adjustment)->value;
}

void gtk_adjustment_set_step_increment(GtkAdjustment *adjustment, double step_increment)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	if (step_increment < 0.0)
		step_increment = 0.0;
	set_bounds_internal(adjustment, priv->lower, priv->upper, step_increment,
			    priv->page_increment, priv->page_size, TRUE);
}

double gtk_adjustment_get_step_increment(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	return adj_priv(adjustment)->step_increment;
}

void gtk_adjustment_set_page_increment(GtkAdjustment *adjustment, double page_increment)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	if (page_increment < 0.0)
		page_increment = 0.0;
	set_bounds_internal(adjustment, priv->lower, priv->upper, priv->step_increment,
			    page_increment, priv->page_size, TRUE);
}

double gtk_adjustment_get_page_increment(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	return adj_priv(adjustment)->page_increment;
}

void gtk_adjustment_set_page_size(GtkAdjustment *adjustment, double page_size)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	if (page_size < 0.0)
		page_size = 0.0;
	set_bounds_internal(adjustment, priv->lower, priv->upper, priv->step_increment,
			    priv->page_increment, page_size, TRUE);
}

double gtk_adjustment_get_page_size(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	return adj_priv(adjustment)->page_size;
}

void gtk_adjustment_configure(GtkAdjustment *adjustment, double value, double lower,
			      double upper, double step_increment, double page_increment,
			      double page_size)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	if (step_increment < 0.0)
		step_increment = 0.0;
	if (page_increment < 0.0)
		page_increment = 0.0;
	if (page_size < 0.0)
		page_size = 0.0;
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	/* Apply all fields atomically with a single changed/value-changed
	 * notification pass. */
	gboolean changed = !roughly_equal(priv->lower, lower) ||
			   !roughly_equal(priv->upper, upper > lower ? upper : lower) ||
			   !roughly_equal(priv->step_increment, step_increment) ||
			   !roughly_equal(priv->page_increment, page_increment) ||
			   !roughly_equal(priv->page_size, page_size);
	double old_value = priv->value;
	priv->lower = lower;
	priv->upper = upper > lower ? upper : lower;
	priv->step_increment = step_increment;
	priv->page_increment = page_increment;
	priv->page_size = page_size;
	double clamped = clamp_value(priv, value);
	if (changed) {
		g_object_notify_by_pspec(G_OBJECT(adjustment), adj_props[PROP_ADJ_LOWER]);
		g_object_notify_by_pspec(G_OBJECT(adjustment), adj_props[PROP_ADJ_UPPER]);
		g_object_notify_by_pspec(G_OBJECT(adjustment),
					 adj_props[PROP_ADJ_STEP_INCREMENT]);
		g_object_notify_by_pspec(G_OBJECT(adjustment),
					 adj_props[PROP_ADJ_PAGE_INCREMENT]);
		g_object_notify_by_pspec(G_OBJECT(adjustment),
					 adj_props[PROP_ADJ_PAGE_SIZE]);
	}
	priv->value = clamped;
	if (changed)
		adjustment_emit_changed(adjustment);
	if (!roughly_equal(old_value, clamped)) {
		g_object_notify_by_pspec(G_OBJECT(adjustment), adj_props[PROP_ADJ_VALUE]);
		adjustment_emit_value_changed(adjustment);
	}
}

void gtk_adjustment_clamp_page(GtkAdjustment *adjustment, double lower, double upper)
{
	g_return_if_fail(GTK_IS_ADJUSTMENT(adjustment));
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	double new_value = priv->value;
	if (lower < new_value)
		new_value = lower;
	if (upper > new_value + priv->page_size)
		new_value = upper - priv->page_size;
	gtk_adjustment_set_value(adjustment, new_value);
}

double gtk_adjustment_get_minimum_increment(GtkAdjustment *adjustment)
{
	g_return_val_if_fail(GTK_IS_ADJUSTMENT(adjustment), 0.0);
	GtkAdjustmentPrivate *priv = adj_priv(adjustment);
	if (priv->step_increment <= 0.0)
		return priv->page_increment;
	if (priv->page_increment <= 0.0)
		return priv->step_increment;
	return priv->step_increment < priv->page_increment ? priv->step_increment :
							      priv->page_increment;
}
