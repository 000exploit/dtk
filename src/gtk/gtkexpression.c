/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkExpression: compact property/constant/closure expressions with
 * dependency-tracked watches and reactive bindings.
 */
#include "gtk-private.h"

#include <gtk/gtkexpression.h>

#include <ffi.h>
#include <string.h>

struct _GtkExpression {
	GObject parent_instance;
};

typedef struct {
	GObjectClass parent_class;
} GtkExpressionClass;

typedef struct {
	GType value_type;
	GType this_type;
	char *property_name;
	GtkExpression *inner; /* owned */
	gboolean is_constant;
	GValue constant_value;
	gboolean is_cclosure;
	GCallback cclosure_callback;
	gpointer cclosure_data;
	GClosureNotify cclosure_destroy;
	guint n_params;
	GtkExpression **params; /* owned */
} GtkExpressionPrivate;

static void gtk_expression_class_init(GtkExpressionClass *klass);

G_DEFINE_TYPE_WITH_PRIVATE(GtkExpression, gtk_expression, G_TYPE_OBJECT)

static GtkExpressionPrivate *expr_priv(GtkExpression *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_EXPRESSION);
}

static void gtk_expression_finalize(GObject *object)
{
	GtkExpressionPrivate *priv = expr_priv(GTK_EXPRESSION(object));
	if (priv->is_constant && G_IS_VALUE(&priv->constant_value))
		g_value_unset(&priv->constant_value);
	priv->is_constant = FALSE;
	if (priv->inner) {
		g_object_unref(priv->inner);
		priv->inner = NULL;
	}
	if (priv->is_cclosure && priv->cclosure_destroy)
		priv->cclosure_destroy(priv->cclosure_data, NULL);
	if (priv->params) {
		for (guint i = 0; i < priv->n_params; i++) {
			if (priv->params[i])
				gtk_expression_unref(priv->params[i]);
		}
		g_free(priv->params);
		priv->params = NULL;
		priv->n_params = 0;
	}
	g_free(priv->property_name);
	priv->property_name = NULL;
	G_OBJECT_CLASS(gtk_expression_parent_class)->finalize(object);
}

static void gtk_expression_class_init(GtkExpressionClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_expression_finalize;
}

static void gtk_expression_init(GtkExpression *self)
{
	(void)self;
}

GtkExpression *gtk_expression_ref(GtkExpression *self)
{
	if (!self)
		return NULL;
	return g_object_ref(self);
}

void gtk_expression_unref(GtkExpression *self)
{
	if (self)
		g_object_unref(self);
}

GType gtk_expression_get_value_type(GtkExpression *self)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(self), G_TYPE_INVALID);
	return expr_priv(self)->value_type;
}

gboolean gtk_expression_is_static(GtkExpression *self)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(self), FALSE);
	GtkExpressionPrivate *priv = expr_priv(self);
	if (priv->is_constant)
		return TRUE;
	if (priv->property_name)
		return FALSE;
	if (priv->is_cclosure) {
		for (guint i = 0; i < priv->n_params; i++)
			if (priv->params[i] && !gtk_expression_is_static(priv->params[i]))
				return FALSE;
		return TRUE;
	}
	return FALSE;
}

typedef struct {
	GObject *object; /* borrowed during evaluation */
	char *property;
} DtkExprDepHit;

static GPtrArray *expr_dep_collector;

static void expr_dep_hit_free(gpointer data)
{
	DtkExprDepHit *hit = data;
	if (!hit)
		return;
	g_free(hit->property);
	g_free(hit);
}

static void expr_record_dep(gpointer object, const char *property)
{
	if (!expr_dep_collector || !object || !property)
		return;
	for (guint i = 0; i < expr_dep_collector->len; i++) {
		DtkExprDepHit *hit = g_ptr_array_index(expr_dep_collector, i);
		if (hit->object == object && strcmp(hit->property, property) == 0)
			return;
	}
	DtkExprDepHit *hit = g_new0(DtkExprDepHit, 1);
	hit->object = object;
	hit->property = g_strdup(property);
	g_ptr_array_add(expr_dep_collector, hit);
}

static gboolean value_get_object(gconstpointer value_ptr, gpointer *out)
{
	const GValue *value = value_ptr;
	if (!G_IS_VALUE(value))
		return FALSE;
	GType ft = g_type_fundamental(G_VALUE_TYPE(value));
	if (ft == G_TYPE_OBJECT || ft == G_TYPE_INTERFACE) {
		*out = g_value_get_object(value);
		return TRUE;
	}
	if (ft == G_TYPE_POINTER) {
		*out = g_value_get_pointer(value);
		return TRUE;
	}
	return FALSE;
}

static GParamSpec *lookup_pspec(GType type, const char *property_name)
{
	if (!property_name)
		return NULL;
	if (type != G_TYPE_INVALID && type != 0 &&
	    g_type_fundamental(type) == G_TYPE_INTERFACE)
		return NULL;
	GType class_type = type;
	if (class_type == G_TYPE_INVALID || class_type == 0)
		class_type = G_TYPE_OBJECT;
	if (g_type_fundamental(class_type) != G_TYPE_OBJECT)
		return NULL;
	gpointer klass = g_type_class_ref(class_type);
	if (!klass)
		return NULL;
	GParamSpec *pspec = g_object_class_find_property(klass, property_name);
	g_type_class_unref(klass);
	return pspec;
}

static gboolean eval_expression(GtkExpression *self, gpointer this_, GValue *value);

static gboolean eval_property(GtkExpression *self, gpointer this_, GValue *value)
{
	GtkExpressionPrivate *priv = expr_priv(self);
	gpointer target = this_;
	GValue inner_value = G_VALUE_INIT;
	if (priv->inner) {
		if (!eval_expression(priv->inner, this_, &inner_value)) {
			if (G_IS_VALUE(&inner_value))
				g_value_unset(&inner_value);
			return FALSE;
		}
		if (!value_get_object(&inner_value, &target)) {
			g_value_unset(&inner_value);
			return FALSE;
		}
	}
	if (!target || !G_IS_OBJECT(target)) {
		if (G_IS_VALUE(&inner_value))
			g_value_unset(&inner_value);
		return FALSE;
	}
	if (priv->this_type && priv->this_type != G_TYPE_INVALID) {
		gboolean check = g_type_is_a(priv->this_type, G_TYPE_OBJECT) ||
				 g_type_fundamental(priv->this_type) == G_TYPE_INTERFACE;
		if (check && !g_type_is_a(G_OBJECT_TYPE(target), priv->this_type)) {
			if (G_IS_VALUE(&inner_value))
				g_value_unset(&inner_value);
			return FALSE;
		}
	}
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(target),
							 priv->property_name);
	if (!pspec) {
		if (G_IS_VALUE(&inner_value))
			g_value_unset(&inner_value);
		return FALSE;
	}
	if (!value || (G_VALUE_TYPE(value) == G_TYPE_INVALID))
		g_value_init(value, pspec->value_type);
	else if (!g_value_type_compatible(G_VALUE_TYPE(value), pspec->value_type)) {
		if (G_IS_VALUE(&inner_value))
			g_value_unset(&inner_value);
		return FALSE;
	}
	g_object_get_property(G_OBJECT(target), priv->property_name, value);
	expr_record_dep(target, priv->property_name);
	if (G_IS_VALUE(&inner_value))
		g_value_unset(&inner_value);
	return TRUE;
}


static ffi_type *ffi_type_for_gtype(GType type, gboolean return_slot)
{
	if (type == G_TYPE_INVALID || type == 0)
		return &ffi_type_pointer;
	GType ft = g_type_fundamental(type);
	switch (ft) {
	case G_TYPE_BOOLEAN:
	case G_TYPE_INT:
	case G_TYPE_ENUM:
		return &ffi_type_sint32;
	case G_TYPE_UINT:
	case G_TYPE_FLAGS:
		return &ffi_type_uint32;
	case G_TYPE_INT64:
		return &ffi_type_sint64;
	case G_TYPE_UINT64:
		return &ffi_type_uint64;
	case G_TYPE_DOUBLE:
		return &ffi_type_double;
	case G_TYPE_FLOAT:
		return &ffi_type_float;
	case G_TYPE_NONE:
		return return_slot ? &ffi_type_void : &ffi_type_pointer;
	default:
		return &ffi_type_pointer;
	}
}

typedef union {
	gint32 i32;
	guint32 u32;
	gint64 i64;
	guint64 u64;
	double d;
	float f;
	gpointer p;
} DtkFfiSlot;

static void closure_put_param(DtkFfiSlot *slot, const GValue *value)
{
	GType ft = g_type_fundamental(G_VALUE_TYPE(value));
	switch (ft) {
	case G_TYPE_BOOLEAN:
		slot->i32 = g_value_get_boolean(value) ? 1 : 0;
		break;
	case G_TYPE_INT:
		slot->i32 = g_value_get_int(value);
		break;
	case G_TYPE_ENUM:
		slot->i32 = g_value_get_enum(value);
		break;
	case G_TYPE_UINT:
		slot->u32 = g_value_get_uint(value);
		break;
	case G_TYPE_FLAGS:
		slot->u32 = g_value_get_flags(value);
		break;
	case G_TYPE_INT64:
		slot->i64 = g_value_get_int64(value);
		break;
	case G_TYPE_UINT64:
		slot->u64 = g_value_get_uint64(value);
		break;
	case G_TYPE_DOUBLE:
		slot->d = g_value_get_double(value);
		break;
	case G_TYPE_FLOAT:
		slot->f = g_value_get_float(value);
		break;
	case G_TYPE_STRING:
		slot->p = (gpointer)g_value_get_string(value);
		break;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE:
		slot->p = g_value_get_object(value);
		break;
	case G_TYPE_BOXED:
		slot->p = g_value_get_boxed(value);
		break;
	case G_TYPE_POINTER:
		slot->p = g_value_get_pointer(value);
		break;
	default:
		slot->p = NULL;
		break;
	}
}

static gboolean eval_closure(GtkExpression *self, gpointer this_, GValue *value)
{
	GtkExpressionPrivate *priv = expr_priv(self);
	if (!priv->cclosure_callback)
		return FALSE;
	if (G_VALUE_TYPE(value) == G_TYPE_INVALID)
		g_value_init(value, priv->value_type ? priv->value_type : G_TYPE_POINTER);
	GType target_type = G_VALUE_TYPE(value);
	guint n_args = priv->n_params + 1;
	ffi_type **arg_types = g_new0(ffi_type *, n_args);
	DtkFfiSlot *arg_slots = g_new0(DtkFfiSlot, n_args);
	GValue *param_values = g_new0(GValue, priv->n_params);
	gboolean ok = TRUE;
	arg_types[0] = &ffi_type_pointer;
	arg_slots[0].p = this_;
	for (guint i = 0; i < priv->n_params; i++) {
		if (!priv->params[i] ||
		    !eval_expression(priv->params[i], this_, &param_values[i])) {
			ok = FALSE;
			break;
		}
		arg_types[i + 1] = ffi_type_for_gtype(G_VALUE_TYPE(&param_values[i]), FALSE);
		closure_put_param(&arg_slots[i + 1], &param_values[i]);
	}
	if (ok) {
		ffi_type *ret_type = ffi_type_for_gtype(target_type, TRUE);
		ffi_cif cif;
		if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, n_args, ret_type, arg_types) != FFI_OK) {
			ok = FALSE;
		} else {
			DtkFfiSlot ret;
			memset(&ret, 0, sizeof(ret));
			void **args = g_new0(void *, n_args);
			for (guint i = 0; i < n_args; i++)
				args[i] = &arg_slots[i];
			ffi_call(&cif, FFI_FN(priv->cclosure_callback), &ret, args);
			g_free(args);
			GType ft = g_type_fundamental(target_type);
			switch (ft) {
			case G_TYPE_STRING:
				if (ret.p)
					g_value_take_string(value, (char *)ret.p);
				else
					g_value_set_string(value, NULL);
				break;
			case G_TYPE_BOOLEAN:
				g_value_set_boolean(value, ret.i32 != 0);
				break;
			case G_TYPE_INT:
				g_value_set_int(value, ret.i32);
				break;
			case G_TYPE_ENUM:
				g_value_set_enum(value, ret.i32);
				break;
			case G_TYPE_UINT:
				g_value_set_uint(value, ret.u32);
				break;
			case G_TYPE_FLAGS:
				g_value_set_flags(value, ret.u32);
				break;
			case G_TYPE_INT64:
				g_value_set_int64(value, ret.i64);
				break;
			case G_TYPE_UINT64:
				g_value_set_uint64(value, ret.u64);
				break;
			case G_TYPE_DOUBLE:
				g_value_set_double(value, ret.d);
				break;
			case G_TYPE_FLOAT:
				g_value_set_float(value, ret.f);
				break;
			case G_TYPE_OBJECT:
			case G_TYPE_INTERFACE:
				if (ret.p)
					g_value_take_object(value, ret.p);
				else
					g_value_set_object(value, NULL);
				break;
			case G_TYPE_BOXED:
				if (ret.p)
					g_value_take_boxed(value, ret.p);
				else
					g_value_set_boxed(value, NULL);
				break;
			case G_TYPE_VARIANT:
				if (ret.p)
					g_value_take_variant(value, (GVariant *)ret.p);
				else
					g_value_set_variant(value, NULL);
				break;
			case G_TYPE_POINTER:
				g_value_set_pointer(value, ret.p);
				break;
			default:
				ok = FALSE;
				break;
			}
		}
	}
	for (guint i = 0; i < priv->n_params; i++)
		if (G_IS_VALUE(&param_values[i]))
			g_value_unset(&param_values[i]);
	g_free(param_values);
	g_free(arg_slots);
	g_free(arg_types);
	return ok;
}

static gboolean eval_expression(GtkExpression *self, gpointer this_, GValue *value)
{
	GtkExpressionPrivate *priv = expr_priv(self);
	if (priv->is_constant) {
		if (!G_IS_VALUE(&priv->constant_value))
			return FALSE;
		if (!value || G_VALUE_TYPE(value) == G_TYPE_INVALID)
			g_value_init(value, G_VALUE_TYPE(&priv->constant_value));
		if (!g_value_type_compatible(G_VALUE_TYPE(value),
					     G_VALUE_TYPE(&priv->constant_value)))
			return FALSE;
		g_value_copy(&priv->constant_value, value);
		return TRUE;
	}
	if (priv->is_cclosure)
		return eval_closure(self, this_, value);
	if (priv->property_name)
		return eval_property(self, this_, value);
	return FALSE;
}

gboolean gtk_expression_evaluate(GtkExpression *self, gpointer this_, GValue *value)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(self), FALSE);
	g_return_val_if_fail(value != NULL, FALSE);
	return eval_expression(self, this_, value);
}

GtkExpression *gtk_property_expression_new(GType this_type, GtkExpression *expression,
					   const char *property_name)
{
	g_return_val_if_fail(property_name != NULL, NULL);
	GtkExpression *self = g_object_new(GTK_TYPE_EXPRESSION, NULL);
	GtkExpressionPrivate *priv = expr_priv(self);
	priv->this_type = this_type;
	priv->property_name = g_strdup(property_name);
	if (expression)
		priv->inner = g_object_ref(expression);
	priv->value_type = G_TYPE_STRING;
	GType lookup_type = this_type;
	if ((lookup_type == G_TYPE_INVALID || lookup_type == 0) && expression)
		lookup_type = gtk_expression_get_value_type(expression);
	GParamSpec *pspec = lookup_pspec(lookup_type, property_name);
	if (pspec)
		priv->value_type = pspec->value_type;
	return self;
}

GtkExpression *gtk_property_expression_get_expression(GtkExpression *expression)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(expression), NULL);
	return expr_priv(expression)->inner;
}

GtkExpression *gtk_constant_expression_new_for_value(const GValue *value)
{
	g_return_val_if_fail(value != NULL, NULL);
	g_return_val_if_fail(G_IS_VALUE(value), NULL);
	GtkExpression *self = g_object_new(GTK_TYPE_EXPRESSION, NULL);
	GtkExpressionPrivate *priv = expr_priv(self);
	priv->is_constant = TRUE;
	priv->value_type = G_VALUE_TYPE(value);
	g_value_init(&priv->constant_value, G_VALUE_TYPE(value));
	g_value_copy(value, &priv->constant_value);
	return self;
}

const GValue *gtk_constant_expression_get_value(GtkExpression *expression)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(expression), NULL);
	GtkExpressionPrivate *priv = expr_priv(expression);
	if (!priv->is_constant || !G_IS_VALUE(&priv->constant_value))
		return NULL;
	return &priv->constant_value;
}

GType gtk_property_expression_get_type(void)
{
	return GTK_TYPE_EXPRESSION;
}

GParamSpec *gtk_property_expression_get_pspec(GtkExpression *expression)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(expression), NULL);
	GtkExpressionPrivate *priv = expr_priv(expression);
	if (!priv->property_name)
		return NULL;
	GType type = priv->this_type;
	if ((!type || type == G_TYPE_INVALID) && priv->inner)
		type = gtk_expression_get_value_type(priv->inner);
	if (!type || type == G_TYPE_INVALID)
		return NULL;
	return lookup_pspec(type, priv->property_name);
}

GType gtk_cclosure_expression_get_type(void)
{
	return GTK_TYPE_EXPRESSION;
}

GtkExpression *gtk_cclosure_expression_new(GType value_type, GClosure *marshal, guint n_params,
					   GtkExpression **params, GCallback callback,
					   gpointer user_data, GClosureNotify user_destroy)
{
	(void)marshal;
	GtkExpression *self = g_object_new(GTK_TYPE_EXPRESSION, NULL);
	GtkExpressionPrivate *priv = expr_priv(self);
	priv->is_cclosure = TRUE;
	priv->value_type = value_type ? value_type : G_TYPE_STRING;
	priv->cclosure_callback = callback;
	priv->cclosure_data = user_data;
	priv->cclosure_destroy = user_destroy;
	priv->n_params = n_params;
	if (n_params && params) {
		priv->params = g_new0(GtkExpression *, n_params);
		for (guint i = 0; i < n_params; i++)
			priv->params[i] = params[i]; /* takes ownership */
	}
	g_free(params);
	return self;
}

/* ---- expression watches and bindings ---- */
typedef struct _GtkExpressionWatch GtkExpressionWatch;
typedef struct {
	GObject *object; /* borrowed or owned depending on owns_ref */
	char *property;
	gulong handler;
	gboolean owns_ref;
} ExprWatchDep;

struct _GtkExpressionWatch {
	gint refcount;
	GtkExpression *expression;
	GObject *this_object; /* owned */
	GtkExpressionNotify callback;
	gpointer user_data;
	GDestroyNotify user_destroy;
	GObject *target; /* borrowed for bindings */
	char *target_property;
	GPtrArray *deps; /* ExprWatchDep* */
	gboolean watched;
	gboolean updating;
	/* Last value this watch wrote to its target property.  When the target
	 * depends on its own property (a self-referential binding), GLib may
	 * deliver the resulting notify after expr_watch_update() returns; compare
	 * the property against this value to suppress the feedback loop. */
	GValue last_set_value;
	gboolean last_set_valid;
};

static void expr_watch_dep_free(gpointer data)
{
	ExprWatchDep *dep = data;
	if (!dep)
		return;
	g_free(dep->property);
	g_free(dep);
}

static void expr_watch_dep_unsubscribe(ExprWatchDep *dep)
{
	if (!dep)
		return;
	if (dep->object && dep->handler)
		g_signal_handler_disconnect(dep->object, dep->handler);
	if (dep->owns_ref && dep->object)
		g_object_unref(dep->object);
	dep->object = NULL;
	dep->handler = 0;
}

static void expr_watch_notify(GObject *object, GParamSpec *pspec, gpointer data);

static void expr_watch_update(GtkExpressionWatch *watch, gboolean initial);

static void expr_watch_clear_deps(GtkExpressionWatch *watch)
{
	if (!watch->deps)
		return;
	for (guint i = 0; i < watch->deps->len; i++) {
		ExprWatchDep *dep = g_ptr_array_index(watch->deps, i);
		if (!dep)
			continue;
		expr_watch_dep_unsubscribe(dep);
		expr_watch_dep_free(dep);
		g_ptr_array_index(watch->deps, i) = NULL;
	}
	g_ptr_array_set_size(watch->deps, 0);
}

static gboolean expr_watch_find_dep(GtkExpressionWatch *watch, GObject *object,
				    const char *property, ExprWatchDep **out)
{
	if (!watch->deps)
		return FALSE;
	for (guint i = 0; i < watch->deps->len; i++) {
		ExprWatchDep *dep = g_ptr_array_index(watch->deps, i);
		if (dep && dep->object == object && strcmp(dep->property, property) == 0) {
			*out = dep;
			return TRUE;
		}
	}
	return FALSE;
}

static void expr_watch_apply_deps(GtkExpressionWatch *watch, GPtrArray *hits)
{
	GPtrArray *new_deps = g_ptr_array_new_with_free_func(expr_watch_dep_free);
	for (guint i = 0; i < hits->len; i++) {
		DtkExprDepHit *hit = g_ptr_array_index(hits, i);
		ExprWatchDep *existing = NULL;
		if (expr_watch_find_dep(watch, hit->object, hit->property, &existing)) {
			/* Move the existing dep out of the old array so it survives. */
			for (guint j = 0; j < watch->deps->len; j++) {
				if (g_ptr_array_index(watch->deps, j) == existing) {
					g_ptr_array_index(watch->deps, j) = NULL;
					break;
				}
			}
			g_ptr_array_add(new_deps, existing);
			continue;
		}
		ExprWatchDep *dep = g_new0(ExprWatchDep, 1);
		dep->object = hit->object;
		dep->property = g_strdup(hit->property);
		dep->owns_ref = (dep->object != watch->target);
		if (dep->owns_ref)
			g_object_ref(dep->object);
		char *signal = g_strdup_printf("notify::%s", dep->property);
		dep->handler = g_signal_connect_data(dep->object, signal,
						     G_CALLBACK(expr_watch_notify), watch,
						     NULL, 0);
		g_free(signal);
		g_ptr_array_add(new_deps, dep);
	}
	if (watch->deps) {
		for (guint i = 0; i < watch->deps->len; i++) {
			ExprWatchDep *old = g_ptr_array_index(watch->deps, i);
			if (!old)
				continue;
			expr_watch_dep_unsubscribe(old);
			g_ptr_array_index(watch->deps, i) = NULL;
			expr_watch_dep_free(old);
		}
		g_ptr_array_unref(watch->deps);
	}
	watch->deps = new_deps;
}

static void expr_watch_set_target(GtkExpressionWatch *watch, const GValue *value)
{
	if (G_IS_VALUE(&watch->last_set_value))
		g_value_unset(&watch->last_set_value);
	g_value_init(&watch->last_set_value, G_VALUE_TYPE(value));
	g_value_copy(value, &watch->last_set_value);
	watch->last_set_valid = TRUE;
	g_object_set_property(watch->target, watch->target_property, value);
}

static void expr_watch_update(GtkExpressionWatch *watch, gboolean initial)
{
	if (!watch || !watch->watched || watch->updating)
		return;
	watch->updating = TRUE;
	GPtrArray *hits = g_ptr_array_new_with_free_func(expr_dep_hit_free);
	GPtrArray *previous_collector = expr_dep_collector;
	expr_dep_collector = hits;
	GValue value = G_VALUE_INIT;
	gboolean ok = gtk_expression_evaluate(watch->expression, watch->this_object, &value);
	expr_dep_collector = previous_collector;
	if (watch->target && watch->target_property && ok) {
		GParamSpec *pspec = g_object_class_find_property(
			G_OBJECT_GET_CLASS(watch->target), watch->target_property);
		if (pspec) {
			if (G_VALUE_TYPE(&value) == pspec->value_type ||
			    g_value_type_compatible(G_VALUE_TYPE(&value), pspec->value_type)) {
				if (G_VALUE_TYPE(&value) != pspec->value_type) {
					GValue converted = G_VALUE_INIT;
					g_value_init(&converted, pspec->value_type);
					if (g_value_transform(&value, &converted))
						expr_watch_set_target(watch, &converted);
					g_value_unset(&converted);
				} else {
					expr_watch_set_target(watch, &value);
				}
			} else if (G_VALUE_TYPE(&value) == G_TYPE_INT &&
				   g_type_fundamental(pspec->value_type) == G_TYPE_ENUM) {
				GValue converted = G_VALUE_INIT;
				g_value_init(&converted, pspec->value_type);
				g_value_set_int(&converted, g_value_get_int(&value));
				expr_watch_set_target(watch, &converted);
				g_value_unset(&converted);
			} else {
				GType vt = g_type_fundamental(G_VALUE_TYPE(&value));
				GType pt = g_type_fundamental(pspec->value_type);
				if ((vt == G_TYPE_OBJECT || vt == G_TYPE_INTERFACE) &&
				    (pt == G_TYPE_OBJECT || pt == G_TYPE_INTERFACE)) {
					GValue converted = G_VALUE_INIT;
					g_value_init(&converted, pspec->value_type);
					g_value_set_object(&converted, g_value_get_object(&value));
					expr_watch_set_target(watch, &converted);
					g_value_unset(&converted);
				}
			}
		}
	}
	if (G_IS_VALUE(&value))
		g_value_unset(&value);
	if (watch->watched)
		expr_watch_apply_deps(watch, hits);
	g_ptr_array_unref(hits);
	if (!initial && ok && watch->callback)
		watch->callback(watch->user_data);
	watch->updating = FALSE;
}

static void expr_watch_notify(GObject *object, GParamSpec *pspec, gpointer data)
{
	GtkExpressionWatch *watch = data;
	if (!watch || !pspec)
		return;
	if (object == watch->target && watch->target_property && watch->last_set_valid &&
	    strcmp(pspec->name, watch->target_property) == 0) {
		GValue current = G_VALUE_INIT;
		g_value_init(&current, pspec->value_type);
		g_object_get_property(object, watch->target_property, &current);
		gboolean own = g_param_values_cmp(pspec, &current,
						  &watch->last_set_value) == 0;
		g_value_unset(&current);
		if (own) {
			watch->last_set_valid = FALSE;
			return;
		}
	}
	expr_watch_update(watch, FALSE);
}

GType gtk_expression_watch_get_type(void)
{
	return gtk_expression_get_type();
}

GtkExpressionWatch *gtk_expression_watch_ref(GtkExpressionWatch *watch)
{
	if (watch)
		g_atomic_int_inc(&watch->refcount);
	return watch;
}

void gtk_expression_watch_unref(GtkExpressionWatch *watch)
{
	if (!watch)
		return;
	if (!g_atomic_int_dec_and_test(&watch->refcount))
		return;
	if (watch->watched)
		gtk_expression_watch_unwatch(watch);
	if (watch->deps) {
		g_ptr_array_unref(watch->deps);
		watch->deps = NULL;
	}
	g_free(watch->target_property);
	if (G_IS_VALUE(&watch->last_set_value))
		g_value_unset(&watch->last_set_value);
	if (watch->expression)
		gtk_expression_unref(watch->expression);
	if (watch->this_object)
		g_object_unref(watch->this_object);
	g_free(watch);
}

GtkExpressionWatch *gtk_expression_watch(GtkExpression *self, gpointer this_,
					 GtkExpressionNotify callback, gpointer user_data,
					 GDestroyNotify user_destroy)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(self), NULL);
	GtkExpressionWatch *w = g_new0(GtkExpressionWatch, 1);
	w->refcount = 1;
	w->expression = gtk_expression_ref(self);
	w->this_object = (this_ && G_IS_OBJECT(this_)) ? g_object_ref(this_) : NULL;
	w->callback = callback;
	w->user_data = user_data;
	w->user_destroy = user_destroy;
	w->deps = g_ptr_array_new_with_free_func(expr_watch_dep_free);
	w->watched = TRUE;
	expr_watch_update(w, TRUE);
	return w;
}

void gtk_expression_watch_unwatch(GtkExpressionWatch *watch)
{
	if (!watch || !watch->watched)
		return;
	watch->watched = FALSE;
	expr_watch_clear_deps(watch);
	if (watch->user_destroy) {
		watch->user_destroy(watch->user_data);
		watch->user_data = NULL;
		watch->user_destroy = NULL;
	}
}

gboolean gtk_expression_watch_evaluate(GtkExpressionWatch *watch, GValue *value)
{
	g_return_val_if_fail(watch != NULL, FALSE);
	g_return_val_if_fail(value != NULL, FALSE);
	return gtk_expression_evaluate(watch->expression, watch->this_object, value);
}

GtkExpression *gtk_object_expression_new(GObject *object)
{
	g_return_val_if_fail(G_IS_OBJECT(object) || object == NULL, NULL);
	GValue v = G_VALUE_INIT;
	g_value_init(&v, object ? G_OBJECT_TYPE(object) : G_TYPE_OBJECT);
	g_value_set_object(&v, object);
	GtkExpression *e = gtk_constant_expression_new_for_value(&v);
	g_value_unset(&v);
	return e;
}

static void expr_binding_list_free(gpointer data)
{
	GPtrArray *list = data;
	if (!list)
		return;
	for (guint i = 0; i < list->len; i++) {
		GtkExpressionWatch *watch = g_ptr_array_index(list, i);
		if (watch) {
			gtk_expression_watch_unwatch(watch);
			gtk_expression_watch_unref(watch);
		}
	}
	g_ptr_array_free(list, TRUE);
}

GtkExpressionWatch *gtk_expression_bind(GtkExpression *self, gpointer target,
					const char *property, gpointer this_)
{
	g_return_val_if_fail(GTK_IS_EXPRESSION(self), NULL);
	g_return_val_if_fail(G_IS_OBJECT(target), NULL);
	g_return_val_if_fail(property != NULL, NULL);
	g_return_val_if_fail(this_ == NULL || G_IS_OBJECT(this_), NULL);
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(target), property);
	if (!pspec) {
		g_critical("%s: Class '%s' has no property named '%s'", G_STRFUNC,
			   G_OBJECT_TYPE_NAME(target), property);
		gtk_expression_unref(self);
		return NULL;
	}
	if (!(pspec->flags & G_PARAM_WRITABLE)) {
		g_critical("%s: property '%s' of class '%s' is not writable", G_STRFUNC,
			   pspec->name, G_OBJECT_TYPE_NAME(target));
		gtk_expression_unref(self);
		return NULL;
	}
	GtkExpressionWatch *watch = g_new0(GtkExpressionWatch, 1);
	watch->refcount = 1;
	watch->expression = gtk_expression_ref(self);
	watch->this_object = this_ ? g_object_ref(this_) : NULL;
	watch->target = target;
	watch->target_property = g_strdup(property);
	watch->deps = g_ptr_array_new_with_free_func(expr_watch_dep_free);
	watch->watched = TRUE;
	gtk_expression_unref(self);
	expr_watch_update(watch, TRUE);

	static GQuark binds_quark;
	if (!binds_quark)
		binds_quark = g_quark_from_static_string("dtk-gtk-expression-binds");
	GPtrArray *list = g_object_get_qdata(target, binds_quark);
	if (!list) {
		list = g_ptr_array_new();
		g_object_set_qdata_full(target, binds_quark, list, expr_binding_list_free);
	}
	/* The target owns the binding; return a borrowed handle like upstream. */
	g_ptr_array_add(list, watch);
	return watch;
}

static GType expression_gtype(void)
{
	return GTK_TYPE_EXPRESSION;
}

GParamSpec *gtk_param_spec_expression(const char *name, const char *nick, const char *blurb,
				      GParamFlags flags)
{
	return g_param_spec_object(name, nick, blurb, expression_gtype(), flags);
}

void gtk_value_set_expression(GValue *value, GtkExpression *expression)
{
	g_return_if_fail(value != NULL);
	g_value_set_object(value, expression);
}

GtkExpression *gtk_value_get_expression(const GValue *value)
{
	g_return_val_if_fail(value != NULL, NULL);
	return g_value_get_object(value);
}
