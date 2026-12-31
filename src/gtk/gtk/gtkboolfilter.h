/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBoolFilter. */
#ifndef __GTK_BOOL_FILTER_H__
#define __GTK_BOOL_FILTER_H__

#include <gtk/gtkexpression.h>
#include <gtk/gtkstringfilter.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_BOOL_FILTER:
 *
 * Gets the #GType of #GtkBoolFilter.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_bool_filter_get_type(void);

#define GTK_TYPE_BOOL_FILTER (gtk_bool_filter_get_type())

/**
 * GtkBoolFilter:
 *
 * Evaluates a boolean expression to determine whether to include items.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkBoolFilter, gtk_bool_filter, GTK, BOOL_FILTER, GtkFilter)

/**
 * gtk_bool_filter_new:
 * @expression: (nullable) (transfer full): the expression to evaluate
 *
 * Creates a new bool filter.
 *
 * Returns: (transfer full): a new #GtkBoolFilter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBoolFilter *gtk_bool_filter_new(GtkExpression *expression);

/**
 * gtk_bool_filter_get_expression:
 * @self: a #GtkBoolFilter
 *
 * Gets the expression evaluated for each item.
 *
 * Returns: (transfer none) (nullable): the expression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_bool_filter_get_expression(GtkBoolFilter *self);

/**
 * gtk_bool_filter_set_expression:
 * @self: a #GtkBoolFilter
 * @expression: (nullable): the expression
 *
 * Sets the boolean expression evaluated for each item.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bool_filter_set_expression(GtkBoolFilter *self,
					       GtkExpression *expression);

/**
 * gtk_bool_filter_get_invert:
 * @self: a #GtkBoolFilter
 *
 * Returns: whether the filter inverts the expression
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bool_filter_get_invert(GtkBoolFilter *self);

/**
 * gtk_bool_filter_set_invert:
 * @self: a #GtkBoolFilter
 * @invert: whether to invert the expression result
 *
 * Sets whether the filter inverts the expression.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bool_filter_set_invert(GtkBoolFilter *self, gboolean invert);

G_END_DECLS

#endif /* __GTK_BOOL_FILTER_H__ */
