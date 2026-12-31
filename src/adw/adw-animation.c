/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwEasing, AdwAnimation, AdwTimedAnimation, AdwSpringAnimation and
 * animation targets.
 */
#include "adw-private.h"
#include "dtk-animation.h"

#include <float.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/* Easing                                                             */
/* ================================================================== */

static double ease_in_quad(double x) { return x * x; }
static double ease_out_quad(double x) { double t = 1.0 - x; return 1.0 - t * t; }
static double ease_in_out_quad(double x)
{
	return x < 0.5 ? 2.0 * x * x : 1.0 - pow(-2.0 * x + 2.0, 2.0) / 2.0;
}
static double ease_in_cubic(double x) { return x * x * x; }
static double ease_out_cubic(double x) { double t = 1.0 - x; return 1.0 - t * t * t; }
static double ease_in_out_cubic(double x)
{
	return x < 0.5 ? 4.0 * x * x * x : 1.0 - pow(-2.0 * x + 2.0, 3.0) / 2.0;
}
static double ease_in_quart(double x) { double t = x * x; return t * t; }
static double ease_out_quart(double x)
{
	double t = 1.0 - x;
	return 1.0 - t * t * t * t;
}
static double ease_in_out_quart(double x)
{
	return x < 0.5 ? 8.0 * x * x * x * x :
			 1.0 - pow(-2.0 * x + 2.0, 4.0) / 2.0;
}
static double ease_in_quint(double x) { double t = x * x; return t * t * x; }
static double ease_out_quint(double x)
{
	double t = 1.0 - x;
	return 1.0 - t * t * t * t * t;
}
static double ease_in_out_quint(double x)
{
	return x < 0.5 ? 16.0 * x * x * x * x * x :
			 1.0 - pow(-2.0 * x + 2.0, 5.0) / 2.0;
}
static double ease_in_sine(double x) { return 1.0 - cos((x * M_PI) / 2.0); }
static double ease_out_sine(double x) { return sin((x * M_PI) / 2.0); }
static double ease_in_out_sine(double x) { return -(cos(M_PI * x) - 1.0) / 2.0; }
static double ease_in_expo(double x)
{
	return x == 0.0 ? 0.0 : pow(2.0, 10.0 * x - 10.0);
}
static double ease_out_expo(double x)
{
	return x == 1.0 ? 1.0 : 1.0 - pow(2.0, -10.0 * x);
}
static double ease_in_out_expo(double x)
{
	if (x == 0.0)
		return 0.0;
	if (x == 1.0)
		return 1.0;
	return x < 0.5 ? pow(2.0, 20.0 * x - 10.0) / 2.0 :
			 (2.0 - pow(2.0, -20.0 * x + 10.0)) / 2.0;
}
static double ease_in_circ(double x) { return 1.0 - sqrt(1.0 - x * x); }
static double ease_out_circ(double x) { return sqrt(1.0 - (x - 1.0) * (x - 1.0)); }
static double ease_in_out_circ(double x)
{
	if (x < 0.5)
		return (1.0 - sqrt(1.0 - pow(2.0 * x, 2.0))) / 2.0;
	return (sqrt(1.0 - pow(-2.0 * x + 2.0, 2.0)) + 1.0) / 2.0;
}
static double ease_in_elastic(double x)
{
	double c4 = (2.0 * M_PI) / 3.0;
	if (x == 0.0 || x == 1.0)
		return x;
	return -pow(2.0, 10.0 * x - 10.0) * sin((x * 10.0 - 10.75) * c4);
}
static double ease_out_elastic(double x)
{
	double c4 = (2.0 * M_PI) / 3.0;
	if (x == 0.0 || x == 1.0)
		return x;
	return pow(2.0, -10.0 * x) * sin((x * 10.0 - 0.75) * c4) + 1.0;
}
static double ease_in_out_elastic(double x)
{
	double c5 = (2.0 * M_PI) / 4.5;
	if (x == 0.0 || x == 1.0)
		return x;
	if (x < 0.5)
		return -(pow(2.0, 20.0 * x - 10.0) * sin((20.0 * x - 11.125) * c5)) /
		       2.0;
	return (pow(2.0, -20.0 * x + 10.0) * sin((20.0 * x - 11.125) * c5)) /
		       2.0 + 1.0;
}
static double ease_in_back(double x)
{
	const double c1 = 1.70158;
	const double c3 = c1 + 1.0;
	return c3 * x * x * x - c1 * x * x;
}
static double ease_out_back(double x)
{
	const double c1 = 1.70158;
	const double c3 = c1 + 1.0;
	double t = x - 1.0;
	return 1.0 + c3 * t * t * t + c1 * t * t;
}
static double ease_in_out_back(double x)
{
	const double c1 = 1.70158;
	const double c2 = c1 * 1.525;
	if (x < 0.5)
		return (pow(2.0 * x, 2.0) * ((c2 + 1.0) * 2.0 * x - c2)) / 2.0;
	return (pow(2.0 * x - 2.0, 2.0) * ((c2 + 1.0) * (x * 2.0 - 2.0) + c2) + 2.0) /
	       2.0;
}
static double ease_out_bounce(double x)
{
	const double n1 = 7.5625;
	const double d1 = 2.75;
	if (x < 1.0 / d1)
		return n1 * x * x;
	if (x < 2.0 / d1) {
		x -= 1.5 / d1;
		return n1 * x * x + 0.75;
	}
	if (x < 2.5 / d1) {
		x -= 2.25 / d1;
		return n1 * x * x + 0.9375;
	}
	x -= 2.625 / d1;
	return n1 * x * x + 0.984375;
}
static double ease_in_bounce(double x) { return 1.0 - ease_out_bounce(1.0 - x); }
static double ease_in_out_bounce(double x)
{
	if (x < 0.5)
		return (1.0 - ease_out_bounce(1.0 - 2.0 * x)) / 2.0;
	return (1.0 + ease_out_bounce(2.0 * x - 1.0)) / 2.0;
}

static double cubic_bezier(double x1, double y1, double x2, double y2, double x)
{
	double lo = 0.0, hi = 1.0, t = x;
	for (int i = 0; i < 28; i++) {
		t = (lo + hi) * 0.5;
		double mt = 1.0 - t;
		double bx = 3.0 * mt * mt * t * x1 + 3.0 * mt * t * t * x2 + t * t * t;
		if (bx < x)
			lo = t;
		else
			hi = t;
	}
	t = (lo + hi) * 0.5;
	double mt = 1.0 - t;
	return 3.0 * mt * mt * t * y1 + 3.0 * mt * t * t * y2 + t * t * t;
}

double adw_easing_ease(AdwEasing self, double value)
{
	if (value <= 0.0)
		return value;
	if (value >= 1.0)
		return value;
	switch (self) {
	case ADW_LINEAR: return value;
	case ADW_EASE_IN_QUAD: return ease_in_quad(value);
	case ADW_EASE_OUT_QUAD: return ease_out_quad(value);
	case ADW_EASE_IN_OUT_QUAD: return ease_in_out_quad(value);
	case ADW_EASE_IN_CUBIC: return ease_in_cubic(value);
	case ADW_EASE_OUT_CUBIC: return ease_out_cubic(value);
	case ADW_EASE_IN_OUT_CUBIC: return ease_in_out_cubic(value);
	case ADW_EASE_IN_QUART: return ease_in_quart(value);
	case ADW_EASE_OUT_QUART: return ease_out_quart(value);
	case ADW_EASE_IN_OUT_QUART: return ease_in_out_quart(value);
	case ADW_EASE_IN_QUINT: return ease_in_quint(value);
	case ADW_EASE_OUT_QUINT: return ease_out_quint(value);
	case ADW_EASE_IN_OUT_QUINT: return ease_in_out_quint(value);
	case ADW_EASE_IN_SINE: return ease_in_sine(value);
	case ADW_EASE_OUT_SINE: return ease_out_sine(value);
	case ADW_EASE_IN_OUT_SINE: return ease_in_out_sine(value);
	case ADW_EASE_IN_EXPO: return ease_in_expo(value);
	case ADW_EASE_OUT_EXPO: return ease_out_expo(value);
	case ADW_EASE_IN_OUT_EXPO: return ease_in_out_expo(value);
	case ADW_EASE_IN_CIRC: return ease_in_circ(value);
	case ADW_EASE_OUT_CIRC: return ease_out_circ(value);
	case ADW_EASE_IN_OUT_CIRC: return ease_in_out_circ(value);
	case ADW_EASE_IN_ELASTIC: return ease_in_elastic(value);
	case ADW_EASE_OUT_ELASTIC: return ease_out_elastic(value);
	case ADW_EASE_IN_OUT_ELASTIC: return ease_in_out_elastic(value);
	case ADW_EASE_IN_BACK: return ease_in_back(value);
	case ADW_EASE_OUT_BACK: return ease_out_back(value);
	case ADW_EASE_IN_OUT_BACK: return ease_in_out_back(value);
	case ADW_EASE_IN_BOUNCE: return ease_in_bounce(value);
	case ADW_EASE_OUT_BOUNCE: return ease_out_bounce(value);
	case ADW_EASE_IN_OUT_BOUNCE: return ease_in_out_bounce(value);
	case ADW_EASE:
		return cubic_bezier(0.25, 0.1, 0.25, 1.0, value);
	case ADW_EASE_IN:
		return cubic_bezier(0.42, 0.0, 1.0, 1.0, value);
	case ADW_EASE_OUT:
		return cubic_bezier(0.0, 0.0, 0.58, 1.0, value);
	case ADW_EASE_IN_OUT:
		return cubic_bezier(0.42, 0.0, 0.58, 1.0, value);
	default:
		return value;
	}
}

double adw_lerp(double a, double b, double t)
{
	return a + (b - a) * t;
}

gboolean adw_get_enable_animations(GtkWidget *widget)
{
	(void)widget;
	return dtk_animations_enabled();
}

/* ================================================================== */
/* Animation targets                                                  */
/* ================================================================== */

typedef struct {
	AdwAnimationTargetFunc callback;
	gpointer user_data;
	GDestroyNotify destroy;
	gboolean destroyed;
} AdwCallbackAnimationTargetPrivate;

struct _AdwCallbackAnimationTarget {
	AdwAnimationTarget parent_instance;
};

typedef struct {
	GObject *object;
	GParamSpec *pspec;
} AdwPropertyAnimationTargetPrivate;

struct _AdwPropertyAnimationTarget {
	AdwAnimationTarget parent_instance;
};

struct _AdwNoneAnimationTarget {
	AdwAnimationTarget parent_instance;
};

typedef struct {
	GtkWidget *widget;
	AdwAnimationTarget *target;
	double value;
	AdwAnimationState state;
	gboolean follow_enable_animations;
	DtkTimeline *timeline;
	gboolean timeline_paused;
	guint8 in_tick;
} AdwAnimationPrivate;

G_DEFINE_TYPE(AdwAnimationTarget, adw_animation_target, G_TYPE_OBJECT)
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwCallbackAnimationTarget,
				  adw_callback_animation_target,
				  ADW_TYPE_ANIMATION_TARGET)
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwPropertyAnimationTarget,
				  adw_property_animation_target,
				  ADW_TYPE_ANIMATION_TARGET)
G_DEFINE_FINAL_TYPE(AdwNoneAnimationTarget, adw_none_animation_target,
		    ADW_TYPE_ANIMATION_TARGET)

static void adw_animation_target_class_init(AdwAnimationTargetClass *klass)
{
	(void)klass;
}

static void adw_animation_target_init(AdwAnimationTarget *self)
{
	(void)self;
}

static void animation_target_set_value(AdwAnimationTarget *self, double value)
{
	if (!self)
		return;
	AdwAnimationTargetClass *klass = ADW_ANIMATION_TARGET_GET_CLASS(self);
	if (klass->target_value)
		klass->target_value(self, value);
}

/* --- callback target --- */
static void callback_target_value(AdwAnimationTarget *target, double value)
{
	AdwCallbackAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)target, ADW_TYPE_CALLBACK_ANIMATION_TARGET);
	if (priv->callback && !priv->destroyed)
		priv->callback(value, priv->user_data);
}

static void callback_target_dispose(GObject *object)
{
	AdwCallbackAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)object, ADW_TYPE_CALLBACK_ANIMATION_TARGET);
	if (!priv->destroyed) {
		priv->destroyed = TRUE;
		if (priv->destroy) {
			GDestroyNotify destroy = priv->destroy;
			priv->destroy = NULL;
			destroy(priv->user_data);
		}
		priv->callback = NULL;
		priv->user_data = NULL;
	}
	G_OBJECT_CLASS(adw_callback_animation_target_parent_class)->dispose(object);
}

static void adw_callback_animation_target_class_init(AdwCallbackAnimationTargetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	AdwAnimationTargetClass *target_class = ADW_ANIMATION_TARGET_CLASS(klass);
	object_class->dispose = callback_target_dispose;
	target_class->target_value = callback_target_value;
}

static void adw_callback_animation_target_init(AdwCallbackAnimationTarget *self)
{
	(void)self;
}

AdwAnimationTarget *adw_callback_animation_target_new(AdwAnimationTargetFunc callback,
						     gpointer user_data,
						     GDestroyNotify destroy)
{
	g_return_val_if_fail(callback != NULL, NULL);
	AdwCallbackAnimationTarget *self =
		g_object_new(ADW_TYPE_CALLBACK_ANIMATION_TARGET, NULL);
	AdwCallbackAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_CALLBACK_ANIMATION_TARGET);
	priv->callback = callback;
	priv->user_data = user_data;
	priv->destroy = destroy;
	return ADW_ANIMATION_TARGET(self);
}

/* --- none target --- */
static void adw_none_animation_target_class_init(AdwNoneAnimationTargetClass *klass)
{
	(void)klass;
}
static void adw_none_animation_target_init(AdwNoneAnimationTarget *self)
{
	(void)self;
}
AdwAnimationTarget *adw_none_animation_target_new(void)
{
	return ADW_ANIMATION_TARGET(g_object_new(ADW_TYPE_NONE_ANIMATION_TARGET, NULL));
}

/* --- property target --- */
static void property_target_value(AdwAnimationTarget *target, double value)
{
	AdwPropertyAnimationTarget *self = (AdwPropertyAnimationTarget *)target;
	AdwPropertyAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)self,
							 ADW_TYPE_PROPERTY_ANIMATION_TARGET);
	if (!priv->object || !priv->pspec)
		return;
	GValue v = G_VALUE_INIT;
	if (priv->pspec->value_type == G_TYPE_DOUBLE) {
		g_value_init(&v, G_TYPE_DOUBLE);
		g_value_set_double(&v, value);
	} else if (priv->pspec->value_type == G_TYPE_INT) {
		g_value_init(&v, G_TYPE_INT);
		g_value_set_int(&v, (int)llround(value));
	} else if (priv->pspec->value_type == G_TYPE_UINT) {
		g_value_init(&v, G_TYPE_UINT);
		g_value_set_uint(&v, value > 0.0 ? (guint)llround(value) : 0);
	} else if (priv->pspec->value_type == G_TYPE_FLOAT) {
		g_value_init(&v, G_TYPE_FLOAT);
		g_value_set_float(&v, (float)value);
	} else {
		return;
	}
	g_object_set_property(priv->object, priv->pspec->name, &v);
	g_value_unset(&v);
}

static void property_target_dispose(GObject *object)
{
	AdwPropertyAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)object,
							 ADW_TYPE_PROPERTY_ANIMATION_TARGET);
	g_clear_object(&priv->object);
	priv->pspec = NULL;
	G_OBJECT_CLASS(adw_property_animation_target_parent_class)->dispose(object);
}

static void adw_property_animation_target_class_init(AdwPropertyAnimationTargetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	AdwAnimationTargetClass *target_class = ADW_ANIMATION_TARGET_CLASS(klass);
	object_class->dispose = property_target_dispose;
	target_class->target_value = property_target_value;
}

static void adw_property_animation_target_init(AdwPropertyAnimationTarget *self)
{
	(void)self;
}

AdwAnimationTarget *adw_property_animation_target_new(GObject *object,
						     const char *property_name)
{
	g_return_val_if_fail(G_IS_OBJECT(object), NULL);
	g_return_val_if_fail(property_name != NULL, NULL);
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(object),
							 property_name);
	g_return_val_if_fail(pspec != NULL, NULL);
	return adw_property_animation_target_new_for_pspec(object, pspec);
}

AdwAnimationTarget *adw_property_animation_target_new_for_pspec(GObject *object,
								GParamSpec *pspec)
{
	g_return_val_if_fail(G_IS_OBJECT(object), NULL);
	g_return_val_if_fail(pspec != NULL, NULL);
	AdwPropertyAnimationTarget *self =
		g_object_new(ADW_TYPE_PROPERTY_ANIMATION_TARGET, NULL);
	AdwPropertyAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)self,
							 ADW_TYPE_PROPERTY_ANIMATION_TARGET);
	priv->object = g_object_ref(object);
	priv->pspec = pspec;
	return ADW_ANIMATION_TARGET(self);
}

GObject *adw_property_animation_target_get_object(AdwPropertyAnimationTarget *self)
{
	g_return_val_if_fail(ADW_IS_PROPERTY_ANIMATION_TARGET(self), NULL);
	AdwPropertyAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)self,
							 ADW_TYPE_PROPERTY_ANIMATION_TARGET);
	return priv->object;
}

GParamSpec *adw_property_animation_target_get_pspec(AdwPropertyAnimationTarget *self)
{
	g_return_val_if_fail(ADW_IS_PROPERTY_ANIMATION_TARGET(self), NULL);
	AdwPropertyAnimationTargetPrivate *priv = g_type_instance_get_private((GTypeInstance *)self,
							 ADW_TYPE_PROPERTY_ANIMATION_TARGET);
	return priv->pspec;
}

/* ================================================================== */
/* AdwAnimation                                                       */
/* ================================================================== */

G_DEFINE_TYPE_WITH_PRIVATE(AdwAnimation, adw_animation, G_TYPE_OBJECT)

enum {
	ANIM_PROP_0,
	ANIM_PROP_WIDGET,
	ANIM_PROP_TARGET,
	ANIM_PROP_VALUE,
	ANIM_PROP_STATE,
	ANIM_PROP_FOLLOW_ENABLE_ANIMATIONS,
	N_ANIM_PROPS
};
static GParamSpec *anim_props[N_ANIM_PROPS];
static guint anim_done_signal;

struct _AdwTimedAnimation {
	AdwAnimation parent_instance;
};

typedef struct {
	double value_from;
	double value_to;
	guint duration;
	AdwEasing easing;
	guint repeat_count;
	gboolean reverse;
	gboolean alternate;
} AdwTimedAnimationPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwTimedAnimation, adw_timed_animation,
				 ADW_TYPE_ANIMATION)

struct _AdwSpringAnimation {
	AdwAnimation parent_instance;
};

typedef struct {
	double value_from;
	double value_to;
	AdwSpringParams *spring_params;
	double initial_velocity;
	double epsilon;
	gboolean clamp;
	double velocity;
} AdwSpringAnimationPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwSpringAnimation, adw_spring_animation,
				 ADW_TYPE_ANIMATION)

static AdwAnimationPrivate *anim_priv(AdwAnimation *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_ANIMATION);
}

static void animation_set_value_internal(AdwAnimation *self, double value,
					 gboolean invoke_target)
{
	AdwAnimationPrivate *priv = anim_priv(self);
	gboolean changed = priv->value != value;
	priv->value = value;
	if (invoke_target && priv->target)
		animation_target_set_value(priv->target, value);
	if (changed)
		g_object_notify_by_pspec(G_OBJECT(self), anim_props[ANIM_PROP_VALUE]);
}

static void animation_set_state(AdwAnimation *self, AdwAnimationState state)
{
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->state == state)
		return;
	priv->state = state;
	g_object_notify_by_pspec(G_OBJECT(self), anim_props[ANIM_PROP_STATE]);
}

static void animation_detach(AdwAnimation *self, gboolean from_callback)
{
	(void)from_callback;
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->timeline) {
		dtk_timeline_stop(priv->timeline);
		priv->timeline_paused = FALSE;
	}
}

static void animation_timeline_progress(double progress, double elapsed_ms, gpointer data);
static void animation_timeline_done(gboolean completed, gpointer data);

static void animation_ensure_timeline(AdwAnimation *self)
{
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->timeline)
		return;
	priv->timeline = dtk_timeline_new(priv->widget);
	dtk_timeline_set_fallback_unmapped(priv->timeline, TRUE);
	dtk_timeline_set_progress_func(priv->timeline, animation_timeline_progress, self);
	dtk_timeline_set_done_func(priv->timeline, animation_timeline_done, self);
}

/* Forward declarations for subclass stepping. */
static double timed_value_at(AdwAnimation *self, double elapsed_ms, gboolean *finished);
static double timed_final_value(AdwAnimation *self);
static double timed_start_value(AdwAnimation *self);
static double spring_value_at(AdwAnimation *self, double elapsed_ms);
static double spring_value_raw(AdwAnimation *self, double elapsed_ms);
static double spring_velocity_at(AdwAnimation *self, double elapsed_ms);
static guint spring_estimated_duration(AdwSpringAnimation *self);

static void animation_apply_initial(AdwAnimation *self, double *out_value)
{
	if (ADW_IS_TIMED_ANIMATION(self))
		*out_value = timed_start_value(self);
	else if (ADW_IS_SPRING_ANIMATION(self))
		*out_value = ((AdwSpringAnimationPrivate *)g_type_instance_get_private(
				      (GTypeInstance *)self, ADW_TYPE_SPRING_ANIMATION))
				     ->value_from;
	else
		*out_value = 0.0;
}

static double animation_final_value(AdwAnimation *self)
{
	if (ADW_IS_TIMED_ANIMATION(self))
		return timed_final_value(self);
	if (ADW_IS_SPRING_ANIMATION(self))
		return ((AdwSpringAnimationPrivate *)g_type_instance_get_private(
				(GTypeInstance *)self, ADW_TYPE_SPRING_ANIMATION))
			->value_to;
	return 0.0;
}

static gboolean animation_advance(AdwAnimation *self, double elapsed_ms,
				  gboolean from_callback)
{
	AdwAnimationPrivate *priv = anim_priv(self);
	double value = priv->value;
	gboolean finished = FALSE;
	if (ADW_IS_TIMED_ANIMATION(self)) {
		value = timed_value_at(self, elapsed_ms, &finished);
	} else if (ADW_IS_SPRING_ANIMATION(self)) {
		AdwSpringAnimationPrivate *sp = g_type_instance_get_private(
			(GTypeInstance *)self, ADW_TYPE_SPRING_ANIMATION);
		guint estimate = spring_estimated_duration(ADW_SPRING_ANIMATION(self));
		if (estimate > 0 && elapsed_ms >= (double)estimate) {
			finished = TRUE;
			value = sp->value_to;
		} else {
			value = spring_value_at(self, elapsed_ms);
		}
		sp->velocity = finished ? 0.0 : spring_velocity_at(self, elapsed_ms);
	}
	animation_set_value_internal(self, value, TRUE);
	if (finished) {
		animation_detach(self, from_callback);
		animation_set_state(self, ADW_ANIMATION_FINISHED);
		g_signal_emit(self, anim_done_signal, 0);
	}
	return finished;
}

static void animation_timeline_progress(double progress, double elapsed_ms, gpointer data)
{
	(void)progress;
	AdwAnimation *self = data;
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->state != ADW_ANIMATION_PLAYING)
		return;
	priv->in_tick++;
	animation_advance(self, elapsed_ms, TRUE);
	priv->in_tick--;
}

static void animation_timeline_done(gboolean completed, gpointer data)
{
	(void)completed;
	(void)data;
}

static void animation_attach(AdwAnimation *self)
{
	AdwAnimationPrivate *priv = anim_priv(self);
	animation_ensure_timeline(self);
	priv->timeline_paused = FALSE;
	dtk_timeline_start_periodic(priv->timeline, 16, 0.0, 1.0, dtk_ease_linear);
}

static void adw_animation_get_property(GObject *object, guint prop_id,
				       GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwAnimation *self = ADW_ANIMATION(object);
	AdwAnimationPrivate *priv = anim_priv(self);
	switch (prop_id) {
	case ANIM_PROP_WIDGET:
		g_value_set_object(value, priv->widget);
		break;
	case ANIM_PROP_TARGET:
		g_value_set_object(value, priv->target);
		break;
	case ANIM_PROP_VALUE:
		g_value_set_double(value, priv->value);
		break;
	case ANIM_PROP_STATE:
		g_value_set_int(value, (int)priv->state);
		break;
	case ANIM_PROP_FOLLOW_ENABLE_ANIMATIONS:
		g_value_set_boolean(value, priv->follow_enable_animations);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_animation_set_property(GObject *object, guint prop_id,
				       const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwAnimation *self = ADW_ANIMATION(object);
	AdwAnimationPrivate *priv = anim_priv(self);
	switch (prop_id) {
	case ANIM_PROP_WIDGET: {
		GtkWidget *widget = g_value_get_object(value);
		if (widget)
			g_object_ref_sink(widget);
		g_clear_object(&priv->widget);
		priv->widget = widget;
		break;
	}
	case ANIM_PROP_TARGET:
		adw_animation_set_target(self, g_value_get_object(value));
		break;
	case ANIM_PROP_FOLLOW_ENABLE_ANIMATIONS:
		adw_animation_set_follow_enable_animations_setting(
			self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_animation_dispose(GObject *object)
{
	AdwAnimationPrivate *priv = anim_priv(ADW_ANIMATION(object));
	animation_detach(ADW_ANIMATION(object), FALSE);
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	g_clear_object(&priv->target);
	g_clear_object(&priv->widget);
	G_OBJECT_CLASS(adw_animation_parent_class)->dispose(object);
}

static void adw_animation_class_init(AdwAnimationClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_animation_get_property;
	object_class->set_property = adw_animation_set_property;
	object_class->dispose = adw_animation_dispose;

	anim_props[ANIM_PROP_WIDGET] =
		g_param_spec_object("widget", "Widget", "Widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	anim_props[ANIM_PROP_TARGET] =
		g_param_spec_object("target", "Target", "Animation target",
				    ADW_TYPE_ANIMATION_TARGET,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	anim_props[ANIM_PROP_VALUE] =
		g_param_spec_double("value", "Value", "Current value", -DBL_MAX,
				    DBL_MAX, 0.0, G_PARAM_READABLE);
	anim_props[ANIM_PROP_STATE] =
		g_param_spec_int("state", "State", "Animation state",
				 ADW_ANIMATION_IDLE, ADW_ANIMATION_FINISHED,
				 ADW_ANIMATION_IDLE, G_PARAM_READABLE);
	anim_props[ANIM_PROP_FOLLOW_ENABLE_ANIMATIONS] =
		g_param_spec_boolean("follow-enable-animations-setting", "Follow setting",
				     "Follow enable-animations setting", TRUE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_ANIM_PROPS, anim_props);
	anim_done_signal = g_signal_new("done", ADW_TYPE_ANIMATION, G_SIGNAL_RUN_LAST, 0,
					NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void adw_animation_init(AdwAnimation *self)
{
	AdwAnimationPrivate *priv = anim_priv(self);
	priv->follow_enable_animations = TRUE;
	priv->state = ADW_ANIMATION_IDLE;
}

GtkWidget *adw_animation_get_widget(AdwAnimation *self)
{
	g_return_val_if_fail(ADW_IS_ANIMATION(self), NULL);
	return anim_priv(self)->widget;
}

AdwAnimationTarget *adw_animation_get_target(AdwAnimation *self)
{
	g_return_val_if_fail(ADW_IS_ANIMATION(self), NULL);
	return anim_priv(self)->target;
}

void adw_animation_set_target(AdwAnimation *self, AdwAnimationTarget *target)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->target == target)
		return;
	if (target)
		g_object_ref(target);
	if (priv->target)
		g_object_unref(priv->target);
	priv->target = target;
	if (target)
		animation_target_set_value(target, priv->value);
	g_object_notify_by_pspec(G_OBJECT(self), anim_props[ANIM_PROP_TARGET]);
}

double adw_animation_get_value(AdwAnimation *self)
{
	g_return_val_if_fail(ADW_IS_ANIMATION(self), 0.0);
	return anim_priv(self)->value;
}

AdwAnimationState adw_animation_get_state(AdwAnimation *self)
{
	g_return_val_if_fail(ADW_IS_ANIMATION(self), ADW_ANIMATION_IDLE);
	return anim_priv(self)->state;
}

void adw_animation_play(AdwAnimation *self)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	animation_detach(self, FALSE);
	double start = 0.0;
	animation_apply_initial(self, &start);
	animation_set_value_internal(self, start, TRUE);
	animation_set_state(self, ADW_ANIMATION_PLAYING);
	if (priv->follow_enable_animations &&
	    !adw_get_enable_animations(priv->widget)) {
		adw_animation_skip(self);
		return;
	}
	if (ADW_IS_TIMED_ANIMATION(self)) {
		AdwTimedAnimationPrivate *tp = g_type_instance_get_private(
			(GTypeInstance *)self, ADW_TYPE_TIMED_ANIMATION);
		if (tp->duration == 0) {
			adw_animation_skip(self);
			return;
		}
	}
	animation_advance(self, 0.0, FALSE);
	if (priv->state == ADW_ANIMATION_PLAYING)
		animation_attach(self);
}

void adw_animation_pause(AdwAnimation *self)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->state != ADW_ANIMATION_PLAYING)
		return;
	if (priv->timeline)
		dtk_timeline_pause(priv->timeline);
	priv->timeline_paused = TRUE;
	animation_set_state(self, ADW_ANIMATION_PAUSED);
}

void adw_animation_resume(AdwAnimation *self)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->state != ADW_ANIMATION_PAUSED)
		return;
	animation_set_state(self, ADW_ANIMATION_PLAYING);
	if (priv->timeline && priv->timeline_paused) {
		priv->timeline_paused = FALSE;
		dtk_timeline_resume(priv->timeline);
		if (!dtk_timeline_is_active(priv->timeline))
			animation_attach(self);
	} else {
		animation_attach(self);
	}
}

void adw_animation_reset(AdwAnimation *self)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	animation_detach(self, FALSE);
	priv->timeline_paused = FALSE;
	if (priv->state == ADW_ANIMATION_PLAYING)
		animation_set_state(self, ADW_ANIMATION_IDLE);
	else
		animation_set_state(self, ADW_ANIMATION_IDLE);
	double reset_value = 0.0;
	if (ADW_IS_TIMED_ANIMATION(self))
		reset_value = ((AdwTimedAnimationPrivate *)g_type_instance_get_private(
				       (GTypeInstance *)self, ADW_TYPE_TIMED_ANIMATION))
				      ->value_from;
	else if (ADW_IS_SPRING_ANIMATION(self)) {
		AdwSpringAnimationPrivate *sp = g_type_instance_get_private(
			(GTypeInstance *)self, ADW_TYPE_SPRING_ANIMATION);
		reset_value = sp->value_from;
		sp->velocity = 0.0;
	}
	animation_set_value_internal(self, reset_value, TRUE);
}

void adw_animation_skip(AdwAnimation *self)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	if (priv->state == ADW_ANIMATION_FINISHED)
		return;
	animation_detach(self, FALSE);
	if (ADW_IS_SPRING_ANIMATION(self)) {
		AdwSpringAnimationPrivate *sp = g_type_instance_get_private(
			(GTypeInstance *)self, ADW_TYPE_SPRING_ANIMATION);
		sp->velocity = 0.0;
	}
	animation_set_value_internal(self, animation_final_value(self), TRUE);
	animation_set_state(self, ADW_ANIMATION_FINISHED);
	g_signal_emit(self, anim_done_signal, 0);
}

gboolean adw_animation_get_follow_enable_animations_setting(AdwAnimation *self)
{
	g_return_val_if_fail(ADW_IS_ANIMATION(self), FALSE);
	return anim_priv(self)->follow_enable_animations;
}

void adw_animation_set_follow_enable_animations_setting(AdwAnimation *self,
							gboolean setting)
{
	g_return_if_fail(ADW_IS_ANIMATION(self));
	AdwAnimationPrivate *priv = anim_priv(self);
	setting = setting != FALSE;
	if (priv->follow_enable_animations == setting)
		return;
	priv->follow_enable_animations = setting;
	g_object_notify_by_pspec(G_OBJECT(self),
				 anim_props[ANIM_PROP_FOLLOW_ENABLE_ANIMATIONS]);
}

/* ================================================================== */
/* AdwTimedAnimation                                                  */
/* ================================================================== */

static AdwTimedAnimationPrivate *timed_priv(AdwTimedAnimation *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_TIMED_ANIMATION);
}

static double timed_start_value(AdwAnimation *self)
{
	AdwTimedAnimationPrivate *tp = timed_priv((AdwTimedAnimation *)self);
	return tp->reverse ? tp->value_to : tp->value_from;
}

static double timed_final_value(AdwAnimation *self)
{
	AdwTimedAnimationPrivate *tp = timed_priv((AdwTimedAnimation *)self);
	if (tp->reverse)
		return tp->value_from;
	if (tp->alternate && tp->repeat_count > 1 && ((tp->repeat_count - 1) % 2) == 1)
		return tp->value_from;
	return tp->value_to;
}

static double timed_value_at(AdwAnimation *self, double elapsed_ms, gboolean *finished)
{
	AdwTimedAnimationPrivate *tp = timed_priv((AdwTimedAnimation *)self);
	guint repeats = tp->repeat_count ? tp->repeat_count : 1;
	double from = tp->reverse ? tp->value_to : tp->value_from;
	double to = tp->reverse ? tp->value_from : tp->value_to;
	if (tp->duration == ADW_DURATION_INFINITE) {
		if (finished)
			*finished = FALSE;
		double t = fmod(elapsed_ms / 1000.0, 1.0);
		if (tp->alternate) {
			double cyc = floor(elapsed_ms / 1000.0);
			if (((long long)cyc) & 1) {
				double tmp = from;
				from = to;
				to = tmp;
			}
		}
		double eased = adw_easing_ease(tp->easing, t);
		return adw_lerp(from, to, eased);
	}
	double total = (double)tp->duration * (double)repeats;
	gboolean done = elapsed_ms >= total;
	if (finished)
		*finished = done;
	double t;
	guint cycle;
	if (done) {
		cycle = repeats - 1;
		t = 1.0;
	} else {
		cycle = (guint)(elapsed_ms / (double)tp->duration);
		t = fmod(elapsed_ms, (double)tp->duration) / (double)tp->duration;
	}
	if (tp->alternate && (cycle % 2) == 1) {
		double tmp = from;
		from = to;
		to = tmp;
	}
	double eased = adw_easing_ease(tp->easing, t);
	return adw_lerp(from, to, eased);
}

static void timed_get_property(GObject *object, guint prop_id, GValue *value,
			       GParamSpec *pspec)
{
	(void)pspec;
	AdwTimedAnimation *self = ADW_TIMED_ANIMATION(object);
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	switch (prop_id) {
	case 1: g_value_set_double(value, tp->value_from); break;
	case 2: g_value_set_double(value, tp->value_to); break;
	case 3: g_value_set_uint(value, tp->duration); break;
	case 4: g_value_set_int(value, (int)tp->easing); break;
	case 5: g_value_set_uint(value, tp->repeat_count); break;
	case 6: g_value_set_boolean(value, tp->reverse); break;
	case 7: g_value_set_boolean(value, tp->alternate); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void timed_set_property(GObject *object, guint prop_id, const GValue *value,
			       GParamSpec *pspec)
{
	(void)pspec;
	AdwTimedAnimation *self = ADW_TIMED_ANIMATION(object);
	switch (prop_id) {
	case 1: adw_timed_animation_set_value_from(self, g_value_get_double(value)); break;
	case 2: adw_timed_animation_set_value_to(self, g_value_get_double(value)); break;
	case 3: adw_timed_animation_set_duration(self, g_value_get_uint(value)); break;
	case 4: adw_timed_animation_set_easing(self, g_value_get_int(value)); break;
	case 5: adw_timed_animation_set_repeat_count(self, g_value_get_uint(value)); break;
	case 6: adw_timed_animation_set_reverse(self, g_value_get_boolean(value)); break;
	case 7: adw_timed_animation_set_alternate(self, g_value_get_boolean(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static GParamSpec *timed_props[8];

static void adw_timed_animation_class_init(AdwTimedAnimationClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = timed_get_property;
	object_class->set_property = timed_set_property;
	timed_props[1] = g_param_spec_double("value-from", "Value from", "Value from",
					     -DBL_MAX, DBL_MAX, 0.0,
					     G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	timed_props[2] = g_param_spec_double("value-to", "Value to", "Value to",
					     -DBL_MAX, DBL_MAX, 0.0,
					     G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	timed_props[3] = g_param_spec_uint("duration", "Duration", "Duration in ms", 0,
					   G_MAXUINT, 0,
					   G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	timed_props[4] = g_param_spec_int("easing", "Easing", "Easing function", 0,
					  ADW_EASE_IN_OUT, ADW_EASE_OUT_CUBIC,
					  G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	timed_props[5] = g_param_spec_uint("repeat-count", "Repeat count",
					   "Number of repeats", 1, G_MAXUINT, 1,
					   G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	timed_props[6] = g_param_spec_boolean("reverse", "Reverse", "Reverse", FALSE,
					      G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	timed_props[7] = g_param_spec_boolean("alternate", "Alternate", "Alternate",
					      FALSE, G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	g_object_class_install_properties(object_class, 8, timed_props);
}

static void adw_timed_animation_init(AdwTimedAnimation *self)
{
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	tp->easing = ADW_EASE_OUT_CUBIC;
	tp->repeat_count = 1;
}

AdwAnimation *adw_timed_animation_new(GtkWidget *widget, double from, double to,
				      guint duration, AdwAnimationTarget *target)
{
	g_return_val_if_fail(widget == NULL || GTK_IS_WIDGET(widget), NULL);
	g_return_val_if_fail(target == NULL || ADW_IS_ANIMATION_TARGET(target), NULL);
	AdwTimedAnimation *self = g_object_new(ADW_TYPE_TIMED_ANIMATION,
					       "widget", widget,
					       "value-from", from,
					       "value-to", to,
					       "duration", duration, NULL);
	AdwAnimationPrivate *ap = anim_priv(ADW_ANIMATION(self));
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	ap->value = tp->value_from;
	/* Constructors take ownership of the target reference (transfer full). */
	ap->target = target;
	return ADW_ANIMATION(self);
}

double adw_timed_animation_get_value_from(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), 0.0);
	return timed_priv(self)->value_from;
}
void adw_timed_animation_set_value_from(AdwTimedAnimation *self, double value)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->value_from == value)
		return;
	tp->value_from = value;
	if (adw_animation_get_state(ADW_ANIMATION(self)) == ADW_ANIMATION_IDLE)
		anim_priv(ADW_ANIMATION(self))->value = value;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[1]);
}
double adw_timed_animation_get_value_to(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), 0.0);
	return timed_priv(self)->value_to;
}
void adw_timed_animation_set_value_to(AdwTimedAnimation *self, double value)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->value_to == value)
		return;
	tp->value_to = value;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[2]);
}
guint adw_timed_animation_get_duration(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), 0);
	return timed_priv(self)->duration;
}
void adw_timed_animation_set_duration(AdwTimedAnimation *self, guint duration)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->duration == duration)
		return;
	tp->duration = duration;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[3]);
}
AdwEasing adw_timed_animation_get_easing(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), ADW_LINEAR);
	return timed_priv(self)->easing;
}
void adw_timed_animation_set_easing(AdwTimedAnimation *self, AdwEasing easing)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->easing == easing)
		return;
	tp->easing = easing;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[4]);
}
guint adw_timed_animation_get_repeat_count(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), 1);
	return timed_priv(self)->repeat_count;
}
void adw_timed_animation_set_repeat_count(AdwTimedAnimation *self, guint repeat_count)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	if (repeat_count < 1)
		repeat_count = 1;
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->repeat_count == repeat_count)
		return;
	tp->repeat_count = repeat_count;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[5]);
}
gboolean adw_timed_animation_get_reverse(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), FALSE);
	return timed_priv(self)->reverse;
}
void adw_timed_animation_set_reverse(AdwTimedAnimation *self, gboolean reverse)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	reverse = reverse != FALSE;
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->reverse == reverse)
		return;
	tp->reverse = reverse;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[6]);
}
gboolean adw_timed_animation_get_alternate(AdwTimedAnimation *self)
{
	g_return_val_if_fail(ADW_IS_TIMED_ANIMATION(self), FALSE);
	return timed_priv(self)->alternate;
}
void adw_timed_animation_set_alternate(AdwTimedAnimation *self, gboolean alternate)
{
	g_return_if_fail(ADW_IS_TIMED_ANIMATION(self));
	alternate = alternate != FALSE;
	AdwTimedAnimationPrivate *tp = timed_priv(self);
	if (tp->alternate == alternate)
		return;
	tp->alternate = alternate;
	g_object_notify_by_pspec(G_OBJECT(self), timed_props[7]);
}

/* ================================================================== */
/* AdwSpringAnimation                                                 */
/* ================================================================== */

static AdwSpringAnimationPrivate *spring_priv(AdwSpringAnimation *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_SPRING_ANIMATION);
}

typedef struct {
	double x0, v0, omega0, zeta, omega_d;
} SpringState;

static gboolean spring_setup(AdwSpringAnimation *self, SpringState *st)
{
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (!sp->spring_params)
		return FALSE;
	double damping = adw_spring_params_get_damping(sp->spring_params);
	double mass = adw_spring_params_get_mass(sp->spring_params);
	double stiffness = adw_spring_params_get_stiffness(sp->spring_params);
	if (mass <= 0.0 || stiffness <= 0.0)
		return FALSE;
	st->x0 = sp->value_from - sp->value_to;
	st->v0 = sp->initial_velocity;
	st->omega0 = sqrt(stiffness / mass);
	st->zeta = damping / (2.0 * sqrt(stiffness * mass));
	return TRUE;
}

static void spring_eval(SpringState *st, double t, double *out_x, double *out_v)
{
	double x, v;
	if (st->zeta < 1.0 - 1e-6) {
		double wd = st->omega0 * sqrt(1.0 - st->zeta * st->zeta);
		double env = exp(-st->zeta * st->omega0 * t);
		double c = (st->v0 + st->zeta * st->omega0 * st->x0) / wd;
		double cs = cos(wd * t), sn = sin(wd * t);
		x = env * (st->x0 * cs + c * sn);
		v = env * ((-st->zeta * st->omega0) * (st->x0 * cs + c * sn) +
			   (-st->x0 * wd * sn + c * wd * cs));
	} else if (st->zeta <= 1.0 + 1e-6) {
		double env = exp(-st->omega0 * t);
		double b = st->v0 + st->omega0 * st->x0;
		x = env * (st->x0 + b * t);
		v = env * (b - st->omega0 * (st->x0 + b * t));
	} else {
		double s = st->omega0 * sqrt(st->zeta * st->zeta - 1.0);
		double r1 = -st->zeta * st->omega0 + s;
		double r2 = -st->zeta * st->omega0 - s;
		double a = (st->v0 - r2 * st->x0) / (r1 - r2);
		double b = st->x0 - a;
		double e1 = exp(r1 * t), e2 = exp(r2 * t);
		x = a * e1 + b * e2;
		v = a * r1 * e1 + b * r2 * e2;
	}
	if (out_x)
		*out_x = x;
	if (out_v)
		*out_v = v;
}

static double spring_value_raw(AdwAnimation *self, double elapsed_ms)
{
	AdwSpringAnimation *sa = ADW_SPRING_ANIMATION(self);
	AdwSpringAnimationPrivate *sp = spring_priv(sa);
	SpringState st;
	if (!spring_setup(sa, &st))
		return sp->value_from;
	double x, v;
	spring_eval(&st, elapsed_ms / 1000.0, &x, &v);
	return sp->value_to + x;
}

static double spring_value_at(AdwAnimation *self, double elapsed_ms)
{
	AdwSpringAnimationPrivate *sp = spring_priv(ADW_SPRING_ANIMATION(self));
	double value = spring_value_raw(self, elapsed_ms);
	if (sp->clamp) {
		double lo = MIN(sp->value_from, sp->value_to);
		double hi = MAX(sp->value_from, sp->value_to);
		if (value < lo)
			value = lo;
		if (value > hi)
			value = hi;
	}
	return value;
}

static double spring_velocity_at(AdwAnimation *self, double elapsed_ms)
{
	AdwSpringAnimation *sa = ADW_SPRING_ANIMATION(self);
	AdwSpringAnimationPrivate *sp = spring_priv(sa);
	SpringState st;
	if (!spring_setup(sa, &st))
		return 0.0;
	double x, v;
	spring_eval(&st, elapsed_ms / 1000.0, &x, &v);
	(void)sp;
	return v;
}

static guint spring_estimated_duration(AdwSpringAnimation *self)
{
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (!sp->spring_params)
		return 0;
	double damping = adw_spring_params_get_damping(sp->spring_params);
	double mass = adw_spring_params_get_mass(sp->spring_params);
	double stiffness = adw_spring_params_get_stiffness(sp->spring_params);
	if (mass <= 0.0 || stiffness <= 0.0)
		return 0;
	double omega0 = sqrt(stiffness / mass);
	double zeta = damping / (2.0 * sqrt(stiffness * mass));
	double eps = sp->epsilon > 0.0 ? sp->epsilon : 0.001;
	double rate;
	if (zeta < 1.0 - 1e-6)
		rate = zeta * omega0;
	else if (zeta <= 1.0 + 1e-6)
		rate = omega0;
	else
		rate = zeta * omega0 - omega0 * sqrt(zeta * zeta - 1.0);
	if (rate <= 0.0)
		return 0;
	double t = -log(eps) / rate;
	if (t < 0.0)
		t = 0.0;
	return (guint)(t * 1000.0);
}

static GParamSpec *spring_props[9];

static void spring_get_property(GObject *object, guint prop_id, GValue *value,
				GParamSpec *pspec)
{
	(void)pspec;
	AdwSpringAnimation *self = ADW_SPRING_ANIMATION(object);
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	switch (prop_id) {
	case 1: g_value_set_double(value, sp->value_from); break;
	case 2: g_value_set_double(value, sp->value_to); break;
	case 3: g_value_set_boxed(value, sp->spring_params); break;
	case 4: g_value_set_double(value, sp->initial_velocity); break;
	case 5: g_value_set_double(value, sp->epsilon); break;
	case 6: g_value_set_boolean(value, sp->clamp); break;
	case 7: g_value_set_uint(value, spring_estimated_duration(self)); break;
	case 8: g_value_set_double(value, sp->velocity); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void spring_set_property(GObject *object, guint prop_id, const GValue *value,
				GParamSpec *pspec)
{
	(void)pspec;
	AdwSpringAnimation *self = ADW_SPRING_ANIMATION(object);
	switch (prop_id) {
	case 1: adw_spring_animation_set_value_from(self, g_value_get_double(value)); break;
	case 2: adw_spring_animation_set_value_to(self, g_value_get_double(value)); break;
	case 3: adw_spring_animation_set_spring_params(self, g_value_get_boxed(value)); break;
	case 4: adw_spring_animation_set_initial_velocity(self, g_value_get_double(value)); break;
	case 5: adw_spring_animation_set_epsilon(self, g_value_get_double(value)); break;
	case 6: adw_spring_animation_set_clamp(self, g_value_get_boolean(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void spring_dispose(GObject *object)
{
	AdwSpringAnimationPrivate *sp = spring_priv(ADW_SPRING_ANIMATION(object));
	if (sp->spring_params) {
		AdwSpringParams *p = sp->spring_params;
		sp->spring_params = NULL;
		adw_spring_params_unref(p);
	}
	G_OBJECT_CLASS(adw_spring_animation_parent_class)->dispose(object);
}

static void adw_spring_animation_class_init(AdwSpringAnimationClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = spring_get_property;
	object_class->set_property = spring_set_property;
	object_class->dispose = spring_dispose;
	spring_props[1] = g_param_spec_double("value-from", "Value from", "Value from",
					      -DBL_MAX, DBL_MAX, 0.0,
					      G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	spring_props[2] = g_param_spec_double("value-to", "Value to", "Value to",
					      -DBL_MAX, DBL_MAX, 0.0,
					      G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	spring_props[3] = g_param_spec_boxed("spring-params", "Spring params",
					     "Spring parameters", ADW_TYPE_SPRING_PARAMS,
					     G_PARAM_READWRITE);
	spring_props[4] = g_param_spec_double("initial-velocity", "Initial velocity",
					      "Initial velocity", -DBL_MAX,
					      DBL_MAX, 0.0,
					      G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	spring_props[5] = g_param_spec_double("epsilon", "Epsilon", "Epsilon", 0.0,
					      DBL_MAX, 0.001,
					      G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	spring_props[6] = g_param_spec_boolean("clamp", "Clamp", "Clamp", FALSE,
					       G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
	spring_props[7] = g_param_spec_uint("estimated-duration", "Estimated duration",
					    "Estimated duration", 0, G_MAXUINT, 0,
					    G_PARAM_READABLE);
	spring_props[8] = g_param_spec_double("velocity", "Velocity", "Velocity",
					      -DBL_MAX, DBL_MAX, 0.0,
					      G_PARAM_READABLE);
	g_object_class_install_properties(object_class, 9, spring_props);
}

static void adw_spring_animation_init(AdwSpringAnimation *self)
{
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	sp->epsilon = 0.001;
}

AdwAnimation *adw_spring_animation_new(GtkWidget *widget, double from, double to,
				       AdwSpringParams *spring_params,
				       AdwAnimationTarget *target)
{
	g_return_val_if_fail(widget == NULL || GTK_IS_WIDGET(widget), NULL);
	g_return_val_if_fail(spring_params != NULL, NULL);
	g_return_val_if_fail(target != NULL && ADW_IS_ANIMATION_TARGET(target), NULL);
	AdwSpringAnimation *self = g_object_new(ADW_TYPE_SPRING_ANIMATION,
						"widget", widget,
						"value-from", from,
						"value-to", to, NULL);
	AdwAnimationPrivate *ap = anim_priv(ADW_ANIMATION(self));
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	ap->value = from;
	/* Constructors take ownership of spring_params and target (full). */
	sp->spring_params = spring_params;
	ap->target = target;
	return ADW_ANIMATION(self);
}

double adw_spring_animation_get_value_from(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_priv(self)->value_from;
}
void adw_spring_animation_set_value_from(AdwSpringAnimation *self, double value)
{
	g_return_if_fail(ADW_IS_SPRING_ANIMATION(self));
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (sp->value_from == value)
		return;
	sp->value_from = value;
	if (adw_animation_get_state(ADW_ANIMATION(self)) == ADW_ANIMATION_IDLE)
		anim_priv(ADW_ANIMATION(self))->value = value;
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[1]);
}
double adw_spring_animation_get_value_to(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_priv(self)->value_to;
}
void adw_spring_animation_set_value_to(AdwSpringAnimation *self, double value)
{
	g_return_if_fail(ADW_IS_SPRING_ANIMATION(self));
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (sp->value_to == value)
		return;
	sp->value_to = value;
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[2]);
}
AdwSpringParams *adw_spring_animation_get_spring_params(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), NULL);
	return spring_priv(self)->spring_params;
}
void adw_spring_animation_set_spring_params(AdwSpringAnimation *self,
					    AdwSpringParams *spring_params)
{
	g_return_if_fail(ADW_IS_SPRING_ANIMATION(self));
	g_return_if_fail(spring_params != NULL);
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (sp->spring_params == spring_params)
		return;
	AdwSpringParams *old = sp->spring_params;
	sp->spring_params = adw_spring_params_ref(spring_params);
	if (old)
		adw_spring_params_unref(old);
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[3]);
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[7]);
}
double adw_spring_animation_get_initial_velocity(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_priv(self)->initial_velocity;
}
void adw_spring_animation_set_initial_velocity(AdwSpringAnimation *self,
						double velocity)
{
	g_return_if_fail(ADW_IS_SPRING_ANIMATION(self));
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (sp->initial_velocity == velocity)
		return;
	sp->initial_velocity = velocity;
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[4]);
}
double adw_spring_animation_get_epsilon(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_priv(self)->epsilon;
}
void adw_spring_animation_set_epsilon(AdwSpringAnimation *self, double epsilon)
{
	g_return_if_fail(ADW_IS_SPRING_ANIMATION(self));
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (sp->epsilon == epsilon)
		return;
	sp->epsilon = epsilon;
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[5]);
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[7]);
}
gboolean adw_spring_animation_get_clamp(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), FALSE);
	return spring_priv(self)->clamp;
}
void adw_spring_animation_set_clamp(AdwSpringAnimation *self, gboolean clamp)
{
	g_return_if_fail(ADW_IS_SPRING_ANIMATION(self));
	clamp = clamp != FALSE;
	AdwSpringAnimationPrivate *sp = spring_priv(self);
	if (sp->clamp == clamp)
		return;
	sp->clamp = clamp;
	g_object_notify_by_pspec(G_OBJECT(self), spring_props[6]);
}
guint adw_spring_animation_get_estimated_duration(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0);
	return spring_estimated_duration(self);
}
double adw_spring_animation_get_velocity(AdwSpringAnimation *self)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_priv(self)->velocity;
}
double adw_spring_animation_calculate_value(AdwSpringAnimation *self, guint time)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_value_raw(ADW_ANIMATION(self), (double)time);
}
double adw_spring_animation_calculate_velocity(AdwSpringAnimation *self, guint time)
{
	g_return_val_if_fail(ADW_IS_SPRING_ANIMATION(self), 0.0);
	return spring_velocity_at(ADW_ANIMATION(self), (double)time);
}
