/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkExpression minimal expression subset. */
#ifndef __GTK_EXPRESSION_H__
#define __GTK_EXPRESSION_H__

#include <glib-object.h>

/**
 * SECTION:gtkexpression
 * @title: Expressions
 * @short_description: Expressions for binding and evaluating values
 *
 * DTK provides a compact #GtkExpression subset: property and constant
 * expressions that can be evaluated with gtk_expression_evaluate() and used
 * by #GtkDropDown to derive display text. Watches and bindings are not
 * implemented.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_EXPRESSION:
 *
 * Gets the #GType of #GtkExpression.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EXPRESSION (gtk_expression_get_type())
/**
 * GTK_EXPRESSION:
 * @obj: an instance
 *
 * Casts @obj to #GtkExpression.
 *
 * Since: 4.0
 */
#define GTK_EXPRESSION(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_EXPRESSION, GtkExpression))
/**
 * GTK_IS_EXPRESSION:
 * @obj: an instance
 *
 * Checks whether @obj is a #GtkExpression.
 *
 * Since: 4.0
 */
#define GTK_IS_EXPRESSION(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_EXPRESSION))
/**
 * GtkExpression:
 *
 * Opaque base type of expressions.
 *
 * Since: 4.0
 */
typedef struct _GtkExpression GtkExpression;

/**
 * gtk_expression_get_type:
 *
 * Returns the #GType identifier for #GtkExpression.
 *
 * Returns: the #GType of #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_expression_get_type(void);
/**
 * gtk_expression_ref:
 * @self: a #GtkExpression
 *
 * Takes a reference on @self.
 *
 * Returns: (transfer full): @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_expression_ref(GtkExpression *self);
/**
 * gtk_expression_unref:
 * @self: (nullable): a #GtkExpression
 *
 * Releases a reference on @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_expression_unref(GtkExpression *self);
/**
 * gtk_expression_get_value_type:
 * @self: a #GtkExpression
 *
 * Returns the #GType of the value produced by @self.
 *
 * Returns: the value type
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_expression_get_value_type(GtkExpression *self);
/**
 * gtk_expression_is_static:
 * @self: a #GtkExpression
 *
 * Returns whether @self returns a constant value.
 *
 * Returns: %TRUE for constant expressions
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_expression_is_static(GtkExpression *self);
/**
 * gtk_expression_evaluate:
 * @self: a #GtkExpression
 * @this_: (nullable) (type GObject): the object to evaluate against
 * @value: (out): an initialized or empty #GValue
 *
 * Evaluates @self and stores the result in @value.
 *
 * Returns: %TRUE on success
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_expression_evaluate(GtkExpression *self, gpointer this_, GValue *value);
/**
 * gtk_property_expression_new:
 * @this_type: the type of object to evaluate on
 * @expression: (nullable) (transfer none): an inner expression
 * @property_name: the property to read
 *
 * Creates an expression reading @property_name from an object.
 *
 * Returns: (transfer full): a new #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_property_expression_new(GType this_type, GtkExpression *expression,
						      const char *property_name);
/**
 * gtk_property_expression_get_expression:
 * @expression: a property #GtkExpression
 *
 * Returns the inner expression of @expression.
 *
 * Returns: (transfer none) (nullable): the inner #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_property_expression_get_expression(GtkExpression *expression);
/**
 * gtk_constant_expression_new_for_value:
 * @value: the constant value
 *
 * Creates an expression that evaluates to a copy of @value.
 *
 * Returns: (transfer full): a new #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_constant_expression_new_for_value(const GValue *value);
/**
 * gtk_constant_expression_get_value:
 * @expression: a constant #GtkExpression
 *
 * Returns the constant value of @expression.
 *
 * Returns: (transfer none) (nullable): the #GValue
 *
 * Since: 4.0
 */
DTK_PUBLIC const GValue *gtk_constant_expression_get_value(GtkExpression *expression);

/**
 * GtkPropertyExpression:
 *
 * Property-reading expression. In DTK property expressions share the
 * #GtkExpression GType.
 *
 * Since: 4.0
 */
typedef GtkExpression GtkPropertyExpression;
/**
 * GtkCClosureExpression:
 *
 * Closure-call expression. In DTK closure expressions share the
 * #GtkExpression GType.
 *
 * Since: 4.0
 */
typedef GtkExpression GtkCClosureExpression;

/**
 * gtk_property_expression_get_type:
 *
 * Returns the #GType used for property expressions.
 *
 * Returns: the #GType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_property_expression_get_type(void);
/**
 * gtk_property_expression_get_pspec:
 * @expression: a property expression
 *
 * Returns the property spec read by @expression.
 *
 * Returns: (transfer none) (nullable): the #GParamSpec
 *
 * Since: 4.0
 */
DTK_PUBLIC GParamSpec *gtk_property_expression_get_pspec(GtkExpression *expression);
/**
 * gtk_cclosure_expression_get_type:
 *
 * Returns the #GType used for closure expressions.
 *
 * Returns: the #GType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_cclosure_expression_get_type(void);
/**
 * gtk_cclosure_expression_new:
 * @value_type: the type of the value produced
 * @marshal: (nullable): closure marshal
 * @n_params: number of parameter expressions
 * @params: (array length=n_params) (transfer full): parameter expressions
 * @callback: function called during evaluation
 * @user_data: data passed to the callback
 * @user_destroy: destroy notify for @user_data
 *
 * Creates a closure expression. DTK supports the zero-parameter case used
 * by Vala (callback is called with the evaluation object as its argument).
 *
 * Returns: (transfer full): a new #GtkExpression
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkExpression *gtk_cclosure_expression_new(GType value_type, GClosure *marshal,
						      guint n_params, GtkExpression **params,
						      GCallback callback, gpointer user_data,
						      GClosureNotify user_destroy);


/**
 * GtkExpressionWatch:
 *
 * Opaque handle for watching an expression.
 */
typedef struct _GtkExpressionWatch GtkExpressionWatch;
typedef void (*GtkExpressionNotify)(gpointer user_data);
DTK_PUBLIC GType gtk_expression_watch_get_type(void);
DTK_PUBLIC GtkExpressionWatch *gtk_expression_watch(GtkExpression *self, gpointer this_,
						     GtkExpressionNotify notify,
						     gpointer user_data,
						     GDestroyNotify user_destroy);
DTK_PUBLIC GtkExpressionWatch *gtk_expression_watch_ref(GtkExpressionWatch *watch);
DTK_PUBLIC void gtk_expression_watch_unref(GtkExpressionWatch *watch);
DTK_PUBLIC GtkExpressionWatch *gtk_expression_bind(GtkExpression *self, gpointer target,
						   const char *property, gpointer this_);
DTK_PUBLIC gboolean gtk_expression_watch_evaluate(GtkExpressionWatch *watch, GValue *value);
DTK_PUBLIC void gtk_expression_watch_unwatch(GtkExpressionWatch *watch);
DTK_PUBLIC GtkExpression *gtk_object_expression_new(GObject *object);
DTK_PUBLIC GParamSpec *gtk_param_spec_expression(const char *name, const char *nick,
						 const char *blurb, GParamFlags flags);
DTK_PUBLIC void gtk_value_set_expression(GValue *value, GtkExpression *expression);
DTK_PUBLIC GtkExpression *gtk_value_get_expression(const GValue *value);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkExpressionWatch, gtk_expression_watch_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkExpression, gtk_expression_unref)

G_END_DECLS

#endif /* __GTK_EXPRESSION_H__ */
