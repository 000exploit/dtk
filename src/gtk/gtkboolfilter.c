/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBoolFilter — boolean expression filter. */
#include "gtk-private.h"

#include <gtk/gtkboolfilter.h>

struct _GtkBoolFilter {
	GtkFilter parent_instance;
};

typedef struct {
	GtkExpression *expression;
	gboolean invert;
} GtkBoolFilterPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkBoolFilter, gtk_bool_filter, GTK_TYPE_FILTER)

enum {
	BF_PROP_0,
	BF_PROP_EXPRESSION,
	BF_PROP_INVERT,
	N_BF_PROPS
};
static GParamSpec *bf_props[N_BF_PROPS];

static GtkBoolFilterPrivate *bf_priv(GtkBoolFilter *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_BOOL_FILTER);
}

static gboolean bool_filter_match(GtkFilter *filter, gpointer item)
{
	GtkBoolFilterPrivate *priv = bf_priv(GTK_BOOL_FILTER(filter));
	if (!priv->expression)
		return FALSE;
	GValue value = G_VALUE_INIT;
	gboolean result = FALSE;
	if (gtk_expression_evaluate(priv->expression, item, &value)) {
		if (G_VALUE_HOLDS_BOOLEAN(&value))
			result = g_value_get_boolean(&value) != FALSE;
		g_value_unset(&value);
	}
	return priv->invert ? !result : result;
}

static GtkFilterMatch bool_filter_strictness(GtkFilter *filter)
{
	GtkBoolFilterPrivate *priv = bf_priv(GTK_BOOL_FILTER(filter));
	return priv->expression ? GTK_FILTER_MATCH_SOME : GTK_FILTER_MATCH_NONE;
}

static void bool_filter_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkBoolFilter *self = GTK_BOOL_FILTER(object);
	switch (prop_id) {
	case BF_PROP_EXPRESSION:
		gtk_bool_filter_set_expression(self, g_value_get_object(value));
		break;
	case BF_PROP_INVERT:
		gtk_bool_filter_set_invert(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void bool_filter_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkBoolFilter *self = GTK_BOOL_FILTER(object);
	GtkBoolFilterPrivate *priv = bf_priv(self);
	switch (prop_id) {
	case BF_PROP_EXPRESSION:
		g_value_set_object(value, priv->expression);
		break;
	case BF_PROP_INVERT:
		g_value_set_boolean(value, priv->invert);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void bool_filter_dispose(GObject *object)
{
	GtkBoolFilterPrivate *priv = bf_priv(GTK_BOOL_FILTER(object));
	if (priv->expression) {
		gtk_expression_unref(priv->expression);
		priv->expression = NULL;
	}
	G_OBJECT_CLASS(gtk_bool_filter_parent_class)->dispose(object);
}

static void gtk_bool_filter_class_init(GtkBoolFilterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GTK_FILTER_CLASS(klass)->match = bool_filter_match;
	GTK_FILTER_CLASS(klass)->get_strictness = bool_filter_strictness;
	object_class->set_property = bool_filter_set_property;
	object_class->get_property = bool_filter_get_property;
	object_class->dispose = bool_filter_dispose;
	bf_props[BF_PROP_EXPRESSION] = g_param_spec_object("expression", "Expression",
							   "Boolean expression",
							   GTK_TYPE_EXPRESSION,
							   G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	bf_props[BF_PROP_INVERT] = g_param_spec_boolean("invert", "Invert",
							"Invert the expression result", FALSE,
							G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, N_BF_PROPS, bf_props);
}

static void gtk_bool_filter_init(GtkBoolFilter *self)
{
	(void)self;
}

GtkBoolFilter *gtk_bool_filter_new(GtkExpression *expression)
{
	GtkBoolFilter *self = g_object_new(GTK_TYPE_BOOL_FILTER, NULL);
	if (expression) {
		gtk_bool_filter_set_expression(self, expression);
		gtk_expression_unref(expression);
	}
	return self;
}

GtkExpression *gtk_bool_filter_get_expression(GtkBoolFilter *self)
{
	g_return_val_if_fail(GTK_IS_BOOL_FILTER(self), NULL);
	return bf_priv(self)->expression;
}

void gtk_bool_filter_set_expression(GtkBoolFilter *self, GtkExpression *expression)
{
	g_return_if_fail(GTK_IS_BOOL_FILTER(self));
	GtkBoolFilterPrivate *priv = bf_priv(self);
	if (priv->expression == expression)
		return;
	if (priv->expression)
		gtk_expression_unref(priv->expression);
	priv->expression = expression ? gtk_expression_ref(expression) : NULL;
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT_REWATCH);
	g_object_notify_by_pspec(G_OBJECT(self), bf_props[BF_PROP_EXPRESSION]);
}

gboolean gtk_bool_filter_get_invert(GtkBoolFilter *self)
{
	g_return_val_if_fail(GTK_IS_BOOL_FILTER(self), FALSE);
	return bf_priv(self)->invert;
}

void gtk_bool_filter_set_invert(GtkBoolFilter *self, gboolean invert)
{
	g_return_if_fail(GTK_IS_BOOL_FILTER(self));
	GtkBoolFilterPrivate *priv = bf_priv(self);
	invert = invert != FALSE;
	if (priv->invert == invert)
		return;
	priv->invert = invert;
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT);
	g_object_notify_by_pspec(G_OBJECT(self), bf_props[BF_PROP_INVERT]);
}
