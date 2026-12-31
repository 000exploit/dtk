/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwBreakpointCondition, AdwBreakpoint and AdwBreakpointBin.
 */
#include "adw-private.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Condition                                                          */
/* ------------------------------------------------------------------ */

typedef enum {
	COND_LENGTH,
	COND_RATIO,
	COND_AND,
	COND_OR,
} CondKind;

struct _AdwBreakpointCondition {
	CondKind kind;
	AdwBreakpointConditionLengthType length_type;
	AdwBreakpointConditionRatioType ratio_type;
	double value;
	AdwLengthUnit unit;
	int ratio_w, ratio_h;
	AdwBreakpointCondition *a;
	AdwBreakpointCondition *b;
};

static AdwBreakpointCondition *condition_alloc(CondKind kind)
{
	AdwBreakpointCondition *c = g_new0(AdwBreakpointCondition, 1);
	c->kind = kind;
	return c;
}

AdwBreakpointCondition *adw_breakpoint_condition_new_length(
	AdwBreakpointConditionLengthType type, double value, AdwLengthUnit unit)
{
	g_return_val_if_fail(type >= ADW_BREAKPOINT_CONDITION_MIN_WIDTH &&
				     type <= ADW_BREAKPOINT_CONDITION_MAX_HEIGHT,
			     NULL);
	if ((int)unit < ADW_LENGTH_UNIT_PX || (int)unit > ADW_LENGTH_UNIT_SP)
		unit = ADW_LENGTH_UNIT_PX;
	AdwBreakpointCondition *c = condition_alloc(COND_LENGTH);
	c->length_type = type;
	c->value = value;
	c->unit = unit;
	return c;
}

AdwBreakpointCondition *adw_breakpoint_condition_new_ratio(
	AdwBreakpointConditionRatioType type, int width, int height)
{
	g_return_val_if_fail(type == ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO ||
				     type == ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO,
			     NULL);
	if (width <= 0)
		width = 1;
	if (height <= 0)
		height = 1;
	AdwBreakpointCondition *c = condition_alloc(COND_RATIO);
	c->ratio_type = type;
	c->ratio_w = width;
	c->ratio_h = height;
	return c;
}

AdwBreakpointCondition *adw_breakpoint_condition_new_and(AdwBreakpointCondition *condition_1,
							 AdwBreakpointCondition *condition_2)
{
	g_return_val_if_fail(condition_1 != NULL, NULL);
	g_return_val_if_fail(condition_2 != NULL, NULL);
	AdwBreakpointCondition *c = condition_alloc(COND_AND);
	c->a = condition_1;
	c->b = condition_2;
	return c;
}

AdwBreakpointCondition *adw_breakpoint_condition_new_or(AdwBreakpointCondition *condition_1,
							AdwBreakpointCondition *condition_2)
{
	g_return_val_if_fail(condition_1 != NULL, NULL);
	g_return_val_if_fail(condition_2 != NULL, NULL);
	AdwBreakpointCondition *c = condition_alloc(COND_OR);
	c->a = condition_1;
	c->b = condition_2;
	return c;
}

AdwBreakpointCondition *adw_breakpoint_condition_copy(AdwBreakpointCondition *self)
{
	if (!self)
		return NULL;
	AdwBreakpointCondition *copy = condition_alloc(self->kind);
	copy->length_type = self->length_type;
	copy->ratio_type = self->ratio_type;
	copy->value = self->value;
	copy->unit = self->unit;
	copy->ratio_w = self->ratio_w;
	copy->ratio_h = self->ratio_h;
	copy->a = adw_breakpoint_condition_copy(self->a);
	copy->b = adw_breakpoint_condition_copy(self->b);
	return copy;
}

void adw_breakpoint_condition_free(AdwBreakpointCondition *self)
{
	if (!self)
		return;
	adw_breakpoint_condition_free(self->a);
	adw_breakpoint_condition_free(self->b);
	g_free(self);
}

GType adw_breakpoint_condition_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_boxed_type_register_static(
			"AdwBreakpointCondition",
			(GBoxedCopyFunc)adw_breakpoint_condition_copy,
			(GBoxedFreeFunc)adw_breakpoint_condition_free);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

/* ---- Condition string parser ---- */

typedef struct {
	const char *p;
} CondParser;

static void cp_skip_ws(CondParser *cp)
{
	while (*cp->p && g_ascii_isspace(*cp->p))
		cp->p++;
}

static gboolean cp_consume_word(CondParser *cp, const char *word)
{
	cp_skip_ws(cp);
	gsize len = strlen(word);
	if (g_ascii_strncasecmp(cp->p, word, len) == 0) {
		char next = cp->p[len];
		if (next == '\0' || g_ascii_isspace(next) || next == '(') {
			cp->p += len;
			return TRUE;
		}
	}
	return FALSE;
}

static char *cp_ident(CondParser *cp)
{
	cp_skip_ws(cp);
	const char *start = cp->p;
	while (*cp->p && (g_ascii_isalnum(*cp->p) || *cp->p == '-' || *cp->p == '_'))
		cp->p++;
	if (cp->p == start)
		return NULL;
	return g_strndup(start, (gsize)(cp->p - start));
}

static gboolean cp_number(CondParser *cp, double *out)
{
	cp_skip_ws(cp);
	const char *end = NULL;
	double v = g_ascii_strtod(cp->p, (char **)&end);
	if (end == cp->p)
		return FALSE;
	cp->p = end;
	*out = v;
	return TRUE;
}

static AdwBreakpointCondition *cp_parse_expr(CondParser *cp);

static AdwBreakpointCondition *cp_parse_factor(CondParser *cp)
{
	cp_skip_ws(cp);
	if (*cp->p == '(') {
		cp->p++;
		AdwBreakpointCondition *inner = cp_parse_expr(cp);
		cp_skip_ws(cp);
		if (!inner || *cp->p != ')') {
			adw_breakpoint_condition_free(inner);
			return NULL;
		}
		cp->p++;
		return inner;
	}
	char *prop = cp_ident(cp);
	if (!prop)
		return NULL;
	for (char *s = prop; *s; s++)
		*s = g_ascii_tolower(*s);
	cp_skip_ws(cp);
	if (*cp->p != ':') {
		g_free(prop);
		return NULL;
	}
	cp->p++;
	AdwBreakpointCondition *cond = NULL;
	if (g_strcmp0(prop, "min-width") == 0 || g_strcmp0(prop, "max-width") == 0 ||
	    g_strcmp0(prop, "min-height") == 0 || g_strcmp0(prop, "max-height") == 0) {
		double val = 0;
		if (!cp_number(cp, &val)) {
			g_free(prop);
			return NULL;
		}
		cp_skip_ws(cp);
		AdwLengthUnit unit = ADW_LENGTH_UNIT_PX;
		if (g_ascii_strncasecmp(cp->p, "px", 2) == 0) {
			unit = ADW_LENGTH_UNIT_PX;
			cp->p += 2;
		} else if (g_ascii_strncasecmp(cp->p, "pt", 2) == 0) {
			unit = ADW_LENGTH_UNIT_PT;
			cp->p += 2;
		} else if (g_ascii_strncasecmp(cp->p, "sp", 2) == 0) {
			unit = ADW_LENGTH_UNIT_SP;
			cp->p += 2;
		}
		AdwBreakpointConditionLengthType lt = ADW_BREAKPOINT_CONDITION_MIN_WIDTH;
		if (g_strcmp0(prop, "max-width") == 0)
			lt = ADW_BREAKPOINT_CONDITION_MAX_WIDTH;
		else if (g_strcmp0(prop, "min-height") == 0)
			lt = ADW_BREAKPOINT_CONDITION_MIN_HEIGHT;
		else if (g_strcmp0(prop, "max-height") == 0)
			lt = ADW_BREAKPOINT_CONDITION_MAX_HEIGHT;
		cond = adw_breakpoint_condition_new_length(lt, val, unit);
	} else if (g_strcmp0(prop, "min-aspect-ratio") == 0 ||
		   g_strcmp0(prop, "max-aspect-ratio") == 0) {
		double w = 0, h = 0;
		if (!cp_number(cp, &w)) {
			g_free(prop);
			return NULL;
		}
		cp_skip_ws(cp);
		if (*cp->p != '/') {
			g_free(prop);
			return NULL;
		}
		cp->p++;
		if (!cp_number(cp, &h) || h <= 0 || w <= 0) {
			g_free(prop);
			return NULL;
		}
		AdwBreakpointConditionRatioType rt =
			g_strcmp0(prop, "min-aspect-ratio") == 0 ?
				ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO :
				ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO;
		cond = adw_breakpoint_condition_new_ratio(rt, (int)llround(w),
							  (int)llround(h));
	}
	g_free(prop);
	return cond;
}

static AdwBreakpointCondition *cp_parse_term(CondParser *cp)
{
	AdwBreakpointCondition *left = cp_parse_factor(cp);
	if (!left)
		return NULL;
	for (;;) {
		cp_skip_ws(cp);
		const char *save = cp->p;
		if (!cp_consume_word(cp, "and")) {
			cp->p = save;
			break;
		}
		AdwBreakpointCondition *right = cp_parse_factor(cp);
		if (!right) {
			adw_breakpoint_condition_free(left);
			return NULL;
		}
		left = adw_breakpoint_condition_new_and(left, right);
	}
	return left;
}

static AdwBreakpointCondition *cp_parse_expr(CondParser *cp)
{
	AdwBreakpointCondition *left = cp_parse_term(cp);
	if (!left)
		return NULL;
	for (;;) {
		cp_skip_ws(cp);
		const char *save = cp->p;
		if (!cp_consume_word(cp, "or")) {
			cp->p = save;
			break;
		}
		AdwBreakpointCondition *right = cp_parse_term(cp);
		if (!right) {
			adw_breakpoint_condition_free(left);
			return NULL;
		}
		left = adw_breakpoint_condition_new_or(left, right);
	}
	return left;
}

AdwBreakpointCondition *adw_breakpoint_condition_parse(const char *str)
{
	g_return_val_if_fail(str != NULL, NULL);
	CondParser cp = { str };
	AdwBreakpointCondition *cond = cp_parse_expr(&cp);
	if (!cond)
		return NULL;
	cp_skip_ws(&cp);
	if (*cp.p != '\0') {
		adw_breakpoint_condition_free(cond);
		return NULL;
	}
	return cond;
}

static void cond_to_string_rec(AdwBreakpointCondition *self, GString *out)
{
	if (!self)
		return;
	const char *unit_str = "px";
	switch (self->kind) {
	case COND_LENGTH:
		if (self->unit == ADW_LENGTH_UNIT_PT)
			unit_str = "pt";
		else if (self->unit == ADW_LENGTH_UNIT_SP)
			unit_str = "sp";
		switch (self->length_type) {
		case ADW_BREAKPOINT_CONDITION_MIN_WIDTH:
			g_string_append(out, "min-width: ");
			break;
		case ADW_BREAKPOINT_CONDITION_MAX_WIDTH:
			g_string_append(out, "max-width: ");
			break;
		case ADW_BREAKPOINT_CONDITION_MIN_HEIGHT:
			g_string_append(out, "min-height: ");
			break;
		case ADW_BREAKPOINT_CONDITION_MAX_HEIGHT:
			g_string_append(out, "max-height: ");
			break;
		}
		if (self->value == (double)(long long)self->value)
			g_string_append_printf(out, "%lld", (long long)self->value);
		else
			g_string_append_printf(out, "%g", self->value);
		g_string_append(out, unit_str);
		break;
	case COND_RATIO:
		g_string_append(out, self->ratio_type ==
						     ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO ?
					     "min-aspect-ratio: " :
					     "max-aspect-ratio: ");
		g_string_append_printf(out, "%d/%d", self->ratio_w, self->ratio_h);
		break;
	case COND_AND:
	case COND_OR: {
		gboolean need_parens = self->a && (self->a->kind == COND_AND ||
						   self->a->kind == COND_OR);
		if (need_parens)
			g_string_append_c(out, '(');
		cond_to_string_rec(self->a, out);
		if (need_parens)
			g_string_append_c(out, ')');
		g_string_append(out, self->kind == COND_AND ? " and " : " or ");
		need_parens = self->b && (self->b->kind == COND_AND || self->b->kind == COND_OR);
		if (need_parens)
			g_string_append_c(out, '(');
		cond_to_string_rec(self->b, out);
		if (need_parens)
			g_string_append_c(out, ')');
		break;
	}
	}
}

char *adw_breakpoint_condition_to_string(AdwBreakpointCondition *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	GString *out = g_string_new(NULL);
	cond_to_string_rec(self, out);
	return g_string_free(out, FALSE);
}

static double cond_length_px(AdwBreakpointCondition *c, double scale)
{
	switch (c->unit) {
	case ADW_LENGTH_UNIT_PT:
		return c->value * 96.0 / 72.0;
	case ADW_LENGTH_UNIT_SP:
		return c->value * scale;
	case ADW_LENGTH_UNIT_PX:
	default:
		return c->value;
	}
}

gboolean dtk_adw_breakpoint_condition_evaluate(AdwBreakpointCondition *condition,
					       double width, double height,
					       double scale)
{
	if (!condition)
		return FALSE;
	if (scale <= 0.0)
		scale = 1.0;
	switch (condition->kind) {
	case COND_LENGTH: {
		double px = cond_length_px(condition, scale);
		switch (condition->length_type) {
		case ADW_BREAKPOINT_CONDITION_MIN_WIDTH:
			return width >= px - 1e-6;
		case ADW_BREAKPOINT_CONDITION_MAX_WIDTH:
			return width <= px + 1e-6;
		case ADW_BREAKPOINT_CONDITION_MIN_HEIGHT:
			return height >= px - 1e-6;
		case ADW_BREAKPOINT_CONDITION_MAX_HEIGHT:
			return height <= px + 1e-6;
		}
		return FALSE;
	}
	case COND_RATIO: {
		if (height <= 0.0)
			return FALSE;
		double ratio = width / height;
		double target = (double)condition->ratio_w / (double)condition->ratio_h;
		if (condition->ratio_type == ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO)
			return ratio >= target - 1e-9;
		return ratio <= target + 1e-9;
	}
	case COND_AND:
		return dtk_adw_breakpoint_condition_evaluate(condition->a, width, height,
							      scale) &&
		       dtk_adw_breakpoint_condition_evaluate(condition->b, width, height,
							      scale);
	case COND_OR:
		return dtk_adw_breakpoint_condition_evaluate(condition->a, width, height,
							      scale) ||
		       dtk_adw_breakpoint_condition_evaluate(condition->b, width, height,
							      scale);
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Breakpoint                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject *object; /* strong ref */
	char *property;
	GValue value;
	GValue original;
	gboolean has_original;
} BreakpointSetter;

struct _AdwBreakpoint {
	GObject parent_instance;
	AdwBreakpointCondition *condition;
	GPtrArray *setters; /* BreakpointSetter* */
	gboolean applied;
};

G_DEFINE_FINAL_TYPE(AdwBreakpoint, adw_breakpoint, G_TYPE_OBJECT)

enum {
	BP_PROP_0,
	BP_PROP_CONDITION,
	N_BP_PROPS
};
enum {
	BP_SIG_APPLY,
	BP_SIG_UNAPPLY,
	N_BP_SIGNALS
};
static GParamSpec *bp_props[N_BP_PROPS];
static guint bp_signals[N_BP_SIGNALS];

static void breakpoint_setter_free(gpointer data)
{
	BreakpointSetter *setter = data;
	if (!setter)
		return;
	if (setter->has_original) {
		g_value_unset(&setter->original);
		setter->has_original = FALSE;
	}
	g_value_unset(&setter->value);
	g_clear_object(&setter->object);
	g_free(setter->property);
	g_free(setter);
}

static void adw_breakpoint_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwBreakpoint *self = ADW_BREAKPOINT(object);
	switch (prop_id) {
	case BP_PROP_CONDITION:
		g_value_set_boxed(value, self->condition);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_breakpoint_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwBreakpoint *self = ADW_BREAKPOINT(object);
	switch (prop_id) {
	case BP_PROP_CONDITION:
		adw_breakpoint_set_condition(self, g_value_get_boxed(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_breakpoint_finalize(GObject *object)
{
	AdwBreakpoint *self = ADW_BREAKPOINT(object);
	if (self->applied)
		dtk_adw_breakpoint_unapply(self);
	if (self->setters) {
		g_ptr_array_unref(self->setters);
		self->setters = NULL;
	}
	adw_breakpoint_condition_free(self->condition);
	self->condition = NULL;
	G_OBJECT_CLASS(adw_breakpoint_parent_class)->finalize(object);
}

static void adw_breakpoint_class_init(AdwBreakpointClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_breakpoint_get_property;
	object_class->set_property = adw_breakpoint_set_property;
	object_class->finalize = adw_breakpoint_finalize;

	bp_props[BP_PROP_CONDITION] =
		g_param_spec_boxed("condition", "Condition", "Breakpoint condition",
				   ADW_TYPE_BREAKPOINT_CONDITION, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_BP_PROPS, bp_props);
	bp_signals[BP_SIG_APPLY] = g_signal_new("apply", ADW_TYPE_BREAKPOINT,
						G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
						G_TYPE_NONE, 0);
	bp_signals[BP_SIG_UNAPPLY] = g_signal_new("unapply", ADW_TYPE_BREAKPOINT,
						  G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
						  G_TYPE_NONE, 0);
}

static void adw_breakpoint_init(AdwBreakpoint *self)
{
	self->condition = NULL;
	self->setters = g_ptr_array_new_with_free_func(breakpoint_setter_free);
	self->applied = FALSE;
}

AdwBreakpoint *adw_breakpoint_new(AdwBreakpointCondition *condition)
{
	AdwBreakpoint *self = g_object_new(ADW_TYPE_BREAKPOINT, NULL);
	self->condition = condition;
	return self;
}

AdwBreakpointCondition *adw_breakpoint_get_condition(AdwBreakpoint *self)
{
	g_return_val_if_fail(ADW_IS_BREAKPOINT(self), NULL);
	return self->condition;
}

void adw_breakpoint_set_condition(AdwBreakpoint *self, AdwBreakpointCondition *condition)
{
	g_return_if_fail(ADW_IS_BREAKPOINT(self));
	if (self->condition == condition)
		return;
	AdwBreakpointCondition *copy = adw_breakpoint_condition_copy(condition);
	if (self->applied)
		dtk_adw_breakpoint_unapply(self);
	adw_breakpoint_condition_free(self->condition);
	self->condition = copy;
	g_object_notify_by_pspec(G_OBJECT(self), bp_props[BP_PROP_CONDITION]);
}

typedef struct {
	BreakpointSetter *setter;
	guint index;
} SetterRef;

static void breakpoint_apply_one(AdwBreakpoint *self, BreakpointSetter *setter)
{
	(void)self;
	if (!setter->object || !setter->property)
		return;
	if (!setter->has_original) {
		memset(&setter->original, 0, sizeof(GValue));
		g_object_get_property(setter->object, setter->property,
				      &setter->original);
		setter->has_original = TRUE;
	}
	g_object_set_property(setter->object, setter->property, &setter->value);
}

static void breakpoint_unapply_one(BreakpointSetter *setter)
{
	if (!setter->object || !setter->property || !setter->has_original)
		return;
	g_object_set_property(setter->object, setter->property, &setter->original);
	g_value_unset(&setter->original);
	memset(&setter->original, 0, sizeof(GValue));
	setter->has_original = FALSE;
}

void dtk_adw_breakpoint_apply(AdwBreakpoint *self)
{
	if (!self || self->applied)
		return;
	self->applied = TRUE;
	for (guint i = 0; i < self->setters->len; i++) {
		BreakpointSetter *setter = g_ptr_array_index(self->setters, i);
		breakpoint_apply_one(self, setter);
	}
	g_signal_emit(self, bp_signals[BP_SIG_APPLY], 0);
}

void dtk_adw_breakpoint_unapply(AdwBreakpoint *self)
{
	if (!self || !self->applied)
		return;
	for (guint i = self->setters->len; i > 0; i--) {
		BreakpointSetter *setter = g_ptr_array_index(self->setters, i - 1);
		breakpoint_unapply_one(setter);
	}
	self->applied = FALSE;
	g_signal_emit(self, bp_signals[BP_SIG_UNAPPLY], 0);
}

gboolean dtk_adw_breakpoint_is_applied(AdwBreakpoint *breakpoint)
{
	return breakpoint && breakpoint->applied;
}

void adw_breakpoint_add_setter(AdwBreakpoint *self, GObject *object,
			       const char *property, const GValue *value)
{
	g_return_if_fail(ADW_IS_BREAKPOINT(self));
	g_return_if_fail(G_IS_OBJECT(object));
	g_return_if_fail(property != NULL);
	g_return_if_fail(value != NULL);
	char *norm = g_strdup(property);
	for (char *p = norm; *p; p++) {
		if (*p == '_')
			*p = '-';
	}
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object), norm);
	if (!pspec) {
		g_warning("adw_breakpoint_add_setter: object type '%s' has no property '%s'",
			  G_OBJECT_TYPE_NAME(object), norm);
		g_free(norm);
		return;
	}
	BreakpointSetter *setter = g_new0(BreakpointSetter, 1);
	setter->object = g_object_ref(object);
	setter->property = norm;
	g_value_init(&setter->value, pspec->value_type);
	if (value->g_type == pspec->value_type) {
		g_value_copy(value, &setter->value);
	} else if (!g_value_transform(value, &setter->value)) {
		g_warning("adw_breakpoint_add_setter: cannot convert value for property '%s'",
			  norm);
		g_value_unset(&setter->value);
		/* free manually without unsetting original */
		g_clear_object(&setter->object);
		g_free(setter->property);
		g_free(setter);
		return;
	}
	g_ptr_array_add(self->setters, setter);
}

ADW_AVAILABLE_IN_1_4 void adw_breakpoint_add_settersv(AdwBreakpoint *self, int n_setters,
						      GObject *objects[],
						      const char *names[],
						      const GValue *values[])
{
	g_return_if_fail(ADW_IS_BREAKPOINT(self));
	if (n_setters < 0)
		return;
	for (int i = 0; i < n_setters; i++) {
		if (!objects || !names || !values || !objects[i] || !names[i] || !values[i])
			continue;
		adw_breakpoint_add_setter(self, objects[i], names[i], values[i]);
	}
}

static gboolean breakpoint_collect_vararg(GObject *object, const char *property,
					  va_list *args, GValue *out)
{
	char *norm = g_strdup(property ? property : "");
	for (char *p = norm; *p; p++) {
		if (*p == '_')
			*p = '-';
	}
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object), norm);
	g_free(norm);
	if (!pspec) {
		g_warning("adw_breakpoint_add_setters: object type '%s' has no property '%s'",
			  G_OBJECT_TYPE_NAME(object), property ? property : "(null)");
		return FALSE;
	}
	memset(out, 0, sizeof(GValue));
	g_value_init(out, pspec->value_type);
	GType f = g_type_fundamental(pspec->value_type);
	switch (f) {
	case G_TYPE_BOOLEAN:
		g_value_set_boolean(out, va_arg(*args, int) != 0);
		break;
	case G_TYPE_CHAR:
	case G_TYPE_UCHAR:
	case G_TYPE_INT:
		g_value_set_int(out, va_arg(*args, int));
		break;
	case G_TYPE_UINT:
		g_value_set_uint(out, va_arg(*args, unsigned int));
		break;
	case G_TYPE_LONG:
		g_value_set_long(out, va_arg(*args, long));
		break;
	case G_TYPE_ULONG:
		g_value_set_ulong(out, va_arg(*args, unsigned long));
		break;
	case G_TYPE_INT64:
		g_value_set_int64(out, va_arg(*args, gint64));
		break;
	case G_TYPE_UINT64:
		g_value_set_uint64(out, va_arg(*args, guint64));
		break;
	case G_TYPE_FLOAT:
		g_value_set_float(out, (float)va_arg(*args, double));
		break;
	case G_TYPE_DOUBLE:
		g_value_set_double(out, va_arg(*args, double));
		break;
	case G_TYPE_STRING:
		g_value_set_string(out, va_arg(*args, const char *));
		break;
	case G_TYPE_ENUM:
	case G_TYPE_FLAGS:
		g_value_set_int(out, va_arg(*args, int));
		break;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE:
		g_value_set_object(out, va_arg(*args, gpointer));
		break;
	case G_TYPE_POINTER:
		g_value_set_pointer(out, va_arg(*args, gpointer));
		break;
	case G_TYPE_BOXED:
		g_value_set_boxed(out, va_arg(*args, gconstpointer));
		break;
	case G_TYPE_VARIANT:
		g_value_set_variant(out, va_arg(*args, GVariant *));
		break;
	default: {
		/* Fallback: treat as pointer and try boxed assignment. */
		gconstpointer ptr = va_arg(*args, gconstpointer);
		if (!g_value_type_compatible(G_TYPE_POINTER, pspec->value_type))
			g_value_set_boxed(out, ptr);
		break;
	}
	}
	return TRUE;
}

void adw_breakpoint_add_setters_valist(AdwBreakpoint *self, GObject *first_object,
				       const char *first_property, va_list args)
{
	g_return_if_fail(ADW_IS_BREAKPOINT(self));
	GObject *object = first_object;
	const char *property = first_property;
	while (object && property) {
		GValue value;
		if (!breakpoint_collect_vararg(object, property, &args, &value))
			break;
		adw_breakpoint_add_setter(self, object, property, &value);
		g_value_unset(&value);
		object = va_arg(args, GObject *);
		if (!object)
			break;
		property = va_arg(args, const char *);
	}
}

void adw_breakpoint_add_setters(AdwBreakpoint *self, GObject *first_object,
				const char *first_property, ...)
{
	g_return_if_fail(ADW_IS_BREAKPOINT(self));
	va_list args;
	va_start(args, first_property);
	adw_breakpoint_add_setters_valist(self, first_object, first_property, args);
	va_end(args);
}

/* ------------------------------------------------------------------ */
/* BreakpointBin                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget *child;
	GPtrArray *breakpoints; /* AdwBreakpoint* owned (no free func) */
	AdwBreakpoint *current_breakpoint; /* borrowed from breakpoints */
	double last_width;
	double last_height;
	double last_scale;
	gboolean has_last_size;
	gboolean updating;
} AdwBreakpointBinPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwBreakpointBin, adw_breakpoint_bin, GTK_TYPE_WIDGET)

enum {
	BB_PROP_0 = 4300,
	BB_PROP_CHILD,
	BB_PROP_CURRENT_BREAKPOINT,
	N_BB_PROPS
};
static GParamSpec *bb_props[N_BB_PROPS];

static AdwBreakpointBinPrivate *bb_priv(AdwBreakpointBin *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_BREAKPOINT_BIN);
}

static void bb_evaluate(AdwBreakpointBin *self, double w, double h, double scale)
{
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	if (priv->updating)
		return;
	priv->updating = TRUE;
	AdwBreakpoint *new_current = NULL;
	gboolean changed = FALSE;
	for (guint i = 0; priv->breakpoints && i < priv->breakpoints->len; i++) {
		AdwBreakpoint *bp = g_ptr_array_index(priv->breakpoints, i);
		gboolean match = bp->condition &&
				 dtk_adw_breakpoint_condition_evaluate(bp->condition, w,
								       h, scale);
		if (match) {
			new_current = bp;
			if (!bp->applied) {
				dtk_adw_breakpoint_apply(bp);
				changed = TRUE;
			}
		} else if (bp->applied) {
			dtk_adw_breakpoint_unapply(bp);
			changed = TRUE;
		}
	}
	if (priv->current_breakpoint != new_current) {
		priv->current_breakpoint = new_current;
		g_object_notify_by_pspec(G_OBJECT(self), bb_props[BB_PROP_CURRENT_BREAKPOINT]);
	}
	priv->updating = FALSE;
	if (changed)
		gtk_widget_queue_resize(GTK_WIDGET(self));
}

static void bb_on_breakpoint_condition_changed(GObject *object, GParamSpec *pspec,
					       gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(user_data);
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	if (priv->has_last_size)
		bb_evaluate(self, priv->last_width, priv->last_height, priv->last_scale);
}

static void adw_breakpoint_bin_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(object);
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	switch (prop_id) {
	case BB_PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case BB_PROP_CURRENT_BREAKPOINT:
		g_value_set_object(value, priv->current_breakpoint);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_breakpoint_bin_set_property(GObject *object, guint prop_id,
					    const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(object);
	switch (prop_id) {
	case BB_PROP_CHILD:
		adw_breakpoint_bin_set_child(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_breakpoint_bin_measure(GtkWidget *widget, GtkOrientation orientation,
				       int for_size, int *minimum, int *natural,
				       int *minimum_baseline, int *natural_baseline)
{
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(widget);
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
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

static void adw_breakpoint_bin_size_allocate(GtkWidget *widget, int width, int height,
					     int baseline)
{
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(widget);
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	if (priv->child && gtk_widget_should_layout(priv->child))
		dtk_widget_layout_child(widget, priv->child, css->padding_left,
					css->padding_top, inner_w, inner_h, baseline);
	priv->last_width = width;
	priv->last_height = height;
	priv->last_scale = gtk_widget_get_scale_factor(widget);
	if (priv->last_scale <= 0)
		priv->last_scale = 1;
	priv->has_last_size = TRUE;
	bb_evaluate(self, width, height, priv->last_scale);
}

static void adw_breakpoint_bin_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_breakpoint_bin_dispose(GObject *object)
{
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(object);
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	priv->child = NULL;
	if (priv->breakpoints) {
		for (guint i = 0; i < priv->breakpoints->len; i++) {
			AdwBreakpoint *bp = g_ptr_array_index(priv->breakpoints, i);
			if (!bp)
				continue;
			if (bp->applied)
				dtk_adw_breakpoint_unapply(bp);
			g_object_unref(bp);
		}
		g_ptr_array_set_size(priv->breakpoints, 0);
	}
	priv->current_breakpoint = NULL;
	G_OBJECT_CLASS(adw_breakpoint_bin_parent_class)->dispose(object);
}

static void adw_breakpoint_bin_finalize(GObject *object)
{
	AdwBreakpointBin *self = ADW_BREAKPOINT_BIN(object);
	g_clear_pointer(&bb_priv(self)->breakpoints, g_ptr_array_unref);
	G_OBJECT_CLASS(adw_breakpoint_bin_parent_class)->finalize(object);
}

static void adw_breakpoint_bin_class_init(AdwBreakpointBinClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_breakpoint_bin_get_property;
	object_class->set_property = adw_breakpoint_bin_set_property;
	object_class->dispose = adw_breakpoint_bin_dispose;
	object_class->finalize = adw_breakpoint_bin_finalize;
	widget_class->measure = adw_breakpoint_bin_measure;
	widget_class->size_allocate = adw_breakpoint_bin_size_allocate;
	widget_class->snapshot = adw_breakpoint_bin_snapshot;
	gtk_widget_class_set_css_name(widget_class, "breakpointbin");

	bb_props[BB_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	bb_props[BB_PROP_CURRENT_BREAKPOINT] =
		g_param_spec_object("current-breakpoint", "Current breakpoint",
				    "Current breakpoint", ADW_TYPE_BREAKPOINT,
				    G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_BB_PROPS, bb_props);
}

static void adw_breakpoint_bin_init(AdwBreakpointBin *self)
{
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	priv->child = NULL;
	priv->breakpoints = g_ptr_array_new();
	priv->current_breakpoint = NULL;
	priv->last_width = 0;
	priv->last_height = 0;
	priv->last_scale = 1;
	priv->has_last_size = FALSE;
	priv->updating = FALSE;
}

GtkWidget *adw_breakpoint_bin_new(void)
{
	return g_object_new(ADW_TYPE_BREAKPOINT_BIN, NULL);
}

GtkWidget *adw_breakpoint_bin_get_child(AdwBreakpointBin *self)
{
	g_return_val_if_fail(ADW_IS_BREAKPOINT_BIN(self), NULL);
	return bb_priv(self)->child;
}

void adw_breakpoint_bin_set_child(AdwBreakpointBin *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_BREAKPOINT_BIN(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwBreakpointBinPrivate *priv = bb_priv(self);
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
			g_warning("adw_breakpoint_bin_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), bb_props[BB_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_breakpoint_bin_add_breakpoint(AdwBreakpointBin *self,
				       AdwBreakpoint *breakpoint)
{
	g_return_if_fail(ADW_IS_BREAKPOINT_BIN(self));
	g_return_if_fail(ADW_IS_BREAKPOINT(breakpoint));
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	if (g_ptr_array_find(priv->breakpoints, breakpoint, NULL))
		return;
	/* Takes ownership of the caller's reference. */
	g_ptr_array_add(priv->breakpoints, breakpoint);
	g_signal_connect_object(breakpoint, "notify::condition",
				G_CALLBACK(bb_on_breakpoint_condition_changed), self, 0);
	if (priv->has_last_size)
		bb_evaluate(self, priv->last_width, priv->last_height, priv->last_scale);
}

void adw_breakpoint_bin_remove_breakpoint(AdwBreakpointBin *self,
					  AdwBreakpoint *breakpoint)
{
	g_return_if_fail(ADW_IS_BREAKPOINT_BIN(self));
	g_return_if_fail(ADW_IS_BREAKPOINT(breakpoint));
	AdwBreakpointBinPrivate *priv = bb_priv(self);
	guint idx;
	if (!g_ptr_array_find(priv->breakpoints, breakpoint, &idx))
		return;
	if (breakpoint->applied)
		dtk_adw_breakpoint_unapply(breakpoint);
	if (priv->current_breakpoint == breakpoint) {
		priv->current_breakpoint = NULL;
		g_object_notify_by_pspec(G_OBJECT(self), bb_props[BB_PROP_CURRENT_BREAKPOINT]);
	}
	g_ptr_array_remove_index(priv->breakpoints, idx);
	g_object_unref(breakpoint);
}

AdwBreakpoint *adw_breakpoint_bin_get_current_breakpoint(AdwBreakpointBin *self)
{
	g_return_val_if_fail(ADW_IS_BREAKPOINT_BIN(self), NULL);
	return bb_priv(self)->current_breakpoint;
}
