/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkStringSorter. */
#ifndef __GTK_STRING_SORTER_H__
#define __GTK_STRING_SORTER_H__

#include <gtk/gtkexpression.h>
#include <gtk/gtksorter.h>

/**
 * SECTION:gtkstringsorter
 * @title: String Sorter
 * @short_description: Sorter comparing strings from an expression
 *
 * #GtkStringSorter evaluates a #GtkExpression on each item and sorts the
 * resulting strings, optionally ignoring case.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_STRING_SORTER:
 *
 * Gets the #GType of #GtkStringSorter.
 *
 * Since: 4.0
 */
#define GTK_TYPE_STRING_SORTER (gtk_string_sorter_get_type())
/**
 * gtk_string_sorter_get_type:
 *
 * Returns the #GType identifier for #GtkStringSorter.
 *
 * Returns: the #GType of #GtkStringSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_string_sorter_get_type(void);
/**
 * GtkStringSorter:
 *
 * Sorter comparing string values.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkStringSorter, gtk_string_sorter, GTK, STRING_SORTER, GtkSorter)

/**
 * gtk_string_sorter_new:
 * @expression: (nullable) (transfer full): the expression to evaluate
 *
 * Creates a new #GtkStringSorter, taking ownership of @expression.
 *
 * Returns: (transfer full): a new #GtkStringSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStringSorter *gtk_string_sorter_new(GtkExpression *expression);
/**
 * gtk_string_sorter_get_expression:
 * @self: a #GtkStringSorter
 *
 * Returns the expression of @self.
 *
 * Returns: (transfer none) (nullable): the #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_string_sorter_get_expression(GtkStringSorter *self);
/**
 * gtk_string_sorter_set_expression:
 * @self: a #GtkStringSorter
 * @expression: (nullable) (transfer none): the expression to evaluate
 *
 * Sets the expression of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_string_sorter_set_expression(GtkStringSorter *self,
						 GtkExpression *expression);
/**
 * gtk_string_sorter_get_ignore_case:
 * @self: a #GtkStringSorter
 *
 * Returns whether case is ignored.
 *
 * Returns: %TRUE if comparison ignores case
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_string_sorter_get_ignore_case(GtkStringSorter *self);
/**
 * gtk_string_sorter_set_ignore_case:
 * @self: a #GtkStringSorter
 * @ignore_case: whether to ignore case
 *
 * Sets whether comparison ignores case.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_string_sorter_set_ignore_case(GtkStringSorter *self, gboolean ignore_case);
/**
 * gtk_string_sorter_get_collation:
 * @self: a #GtkStringSorter
 *
 * Returns the collation mode of @self.
 *
 * Returns: the #GtkCollation
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkCollation gtk_string_sorter_get_collation(GtkStringSorter *self);
/**
 * gtk_string_sorter_set_collation:
 * @self: a #GtkStringSorter
 * @collation: the collation mode
 *
 * Sets the collation mode of @self.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_string_sorter_set_collation(GtkStringSorter *self, GtkCollation collation);

G_END_DECLS

#endif /* __GTK_STRING_SORTER_H__ */
