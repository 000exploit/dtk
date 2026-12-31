/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkStringSorter — compares strings produced by a GtkExpression.
 */
#include "gtk-private.h"

#include <gtk/gtkstringsorter.h>

struct _GtkStringSorter {
	GtkSorter parent_instance;
};

typedef struct {
	GtkExpression *expression; /* owned */
	gboolean ignore_case;
	GtkCollation collation;
} GtkStringSorterPrivate;

enum {
	PROP_STR_0 = 0,
	PROP_STR_EXPRESSION,
	PROP_STR_IGNORE_CASE,
	PROP_STR_COLLATION,
	N_STR_PROPS
};

static GParamSpec *str_props[N_STR_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkStringSorter, gtk_string_sorter, GTK_TYPE_SORTER)

static GtkStringSorterPrivate *str_priv(GtkStringSorter *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_STRING_SORTER);
}

static char *str_sorter_get_string(GtkStringSorter *self, gpointer item)
{
	GtkStringSorterPrivate *priv = str_priv(self);
	if (item && GTK_IS_STRING_OBJECT(item))
		return g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(item)));
	if (priv->expression && item) {
		GValue value = G_VALUE_INIT;
		if (gtk_expression_evaluate(priv->expression, item, &value)) {
			char *result = NULL;
			if (G_VALUE_HOLDS_STRING(&value)) {
				const char *s = g_value_get_string(&value);
				result = g_strdup(s ? s : "");
			} else if (G_VALUE_HOLDS_OBJECT(&value) &&
				   GTK_IS_STRING_OBJECT(g_value_get_object(&value))) {
				result = g_strdup(gtk_string_object_get_string(
					GTK_STRING_OBJECT(g_value_get_object(&value))));
			}
			g_value_unset(&value);
			if (result)
				return result;
		}
	}
	return g_strdup("");
}

static GtkOrdering str_sorter_compare(GtkSorter *sorter, gpointer item1, gpointer item2)
{
	GtkStringSorter *self = GTK_STRING_SORTER(sorter);
	GtkStringSorterPrivate *priv = str_priv(self);
	char *s1 = str_sorter_get_string(self, item1);
	char *s2 = str_sorter_get_string(self, item2);
	int result;
	if (priv->ignore_case)
		result = g_ascii_strcasecmp(s1, s2);
	else
		result = g_strcmp0(s1, s2);
	g_free(s1);
	g_free(s2);
	return gtk_ordering_from_cmpfunc(result);
}

static GtkSorterOrder str_sorter_get_order(GtkSorter *sorter)
{
	(void)sorter;
	return GTK_SORTER_ORDER_PARTIAL;
}

static void gtk_string_sorter_set_property(GObject *object, guint prop_id,
					   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkStringSorter *self = GTK_STRING_SORTER(object);
	switch (prop_id) {
	case PROP_STR_EXPRESSION:
		gtk_string_sorter_set_expression(self, g_value_get_object(value));
		break;
	case PROP_STR_IGNORE_CASE:
		gtk_string_sorter_set_ignore_case(self, g_value_get_boolean(value));
		break;
	case PROP_STR_COLLATION:
		gtk_string_sorter_set_collation(self, (GtkCollation)g_value_get_enum(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_sorter_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	GtkStringSorter *self = GTK_STRING_SORTER(object);
	GtkStringSorterPrivate *priv = str_priv(self);
	switch (prop_id) {
	case PROP_STR_EXPRESSION:
		g_value_set_object(value, priv->expression);
		break;
	case PROP_STR_IGNORE_CASE:
		g_value_set_boolean(value, priv->ignore_case);
		break;
	case PROP_STR_COLLATION:
		g_value_set_enum(value, (int)priv->collation);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_sorter_finalize(GObject *object)
{
	GtkStringSorterPrivate *priv = str_priv(GTK_STRING_SORTER(object));
	if (priv->expression) {
		gtk_expression_unref(priv->expression);
		priv->expression = NULL;
	}
	G_OBJECT_CLASS(gtk_string_sorter_parent_class)->finalize(object);
}

static void gtk_string_sorter_class_init(GtkStringSorterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkSorterClass *sorter_class = GTK_SORTER_CLASS(klass);
	object_class->set_property = gtk_string_sorter_set_property;
	object_class->get_property = gtk_string_sorter_get_property;
	object_class->finalize = gtk_string_sorter_finalize;
	sorter_class->compare = str_sorter_compare;
	sorter_class->get_order = str_sorter_get_order;

	str_props[PROP_STR_EXPRESSION] =
		g_param_spec_object("expression", "Expression", "Expression to evaluate",
				    GTK_TYPE_EXPRESSION, G_PARAM_READWRITE);
	str_props[PROP_STR_IGNORE_CASE] =
		g_param_spec_boolean("ignore-case", "Ignore case", "Compare case-insensitively",
				     TRUE, G_PARAM_READWRITE);
	str_props[PROP_STR_COLLATION] =
		g_param_spec_enum("collation", "Collation", "String collation mode",
				  GTK_TYPE_COLLATION, GTK_COLLATION_UNICODE,
				  G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_STR_PROPS, str_props);
}

static void gtk_string_sorter_init(GtkStringSorter *self)
{
	GtkStringSorterPrivate *priv = str_priv(self);
	priv->expression = NULL;
	priv->ignore_case = TRUE;
	priv->collation = GTK_COLLATION_UNICODE;
}

GtkStringSorter *gtk_string_sorter_new(GtkExpression *expression)
{
	GtkStringSorter *self = g_object_new(GTK_TYPE_STRING_SORTER, NULL);
	gtk_string_sorter_set_expression(self, expression);
	/* The constructor consumes the caller's expression reference. */
	if (expression)
		gtk_expression_unref(expression);
	return self;
}

GtkExpression *gtk_string_sorter_get_expression(GtkStringSorter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_SORTER(self), NULL);
	return str_priv(self)->expression;
}

void gtk_string_sorter_set_expression(GtkStringSorter *self, GtkExpression *expression)
{
	g_return_if_fail(GTK_IS_STRING_SORTER(self));
	GtkStringSorterPrivate *priv = str_priv(self);
	if (priv->expression == expression)
		return;
	if (priv->expression)
		gtk_expression_unref(priv->expression);
	priv->expression = expression ? gtk_expression_ref(expression) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), str_props[PROP_STR_EXPRESSION]);
	gtk_sorter_changed(GTK_SORTER(self), GTK_SORTER_CHANGE_DIFFERENT);
}

gboolean gtk_string_sorter_get_ignore_case(GtkStringSorter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_SORTER(self), TRUE);
	return str_priv(self)->ignore_case;
}

void gtk_string_sorter_set_ignore_case(GtkStringSorter *self, gboolean ignore_case)
{
	g_return_if_fail(GTK_IS_STRING_SORTER(self));
	GtkStringSorterPrivate *priv = str_priv(self);
	ignore_case = ignore_case != FALSE;
	if (priv->ignore_case == ignore_case)
		return;
	priv->ignore_case = ignore_case;
	g_object_notify_by_pspec(G_OBJECT(self), str_props[PROP_STR_IGNORE_CASE]);
	gtk_sorter_changed(GTK_SORTER(self), GTK_SORTER_CHANGE_DIFFERENT);
}

GtkCollation gtk_string_sorter_get_collation(GtkStringSorter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_SORTER(self), GTK_COLLATION_UNICODE);
	return str_priv(self)->collation;
}

void gtk_string_sorter_set_collation(GtkStringSorter *self, GtkCollation collation)
{
	g_return_if_fail(GTK_IS_STRING_SORTER(self));
	GtkStringSorterPrivate *priv = str_priv(self);
	if (priv->collation == collation)
		return;
	priv->collation = collation;
	g_object_notify_by_pspec(G_OBJECT(self), str_props[PROP_STR_COLLATION]);
	gtk_sorter_changed(GTK_SORTER(self), GTK_SORTER_CHANGE_DIFFERENT);
}
