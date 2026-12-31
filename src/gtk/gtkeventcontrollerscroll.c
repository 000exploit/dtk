/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerScroll. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkeventcontrollerscroll.h>
#include "dtk-gesture-timer.h"

#include <math.h>
#include <string.h>

#define SCROLL_END_TIMEOUT_MS 150
#define SCROLL_HISTORY_MAX 32

typedef struct {
	double dx;
	double dy;
	guint32 time_ms;
} ScrollHistoryElem;

typedef struct {
	GtkEventControllerScrollFlags flags;
	GdkScrollUnit cur_unit;
	gboolean active;
	double acc_dx;
	double acc_dy;
	double last_acc_dx;
	double last_acc_dy;
	ScrollHistoryElem history[SCROLL_HISTORY_MAX];
	guint n_history;
	DtkGestureTimer end_timer;
} GtkEventControllerScrollPrivate;

enum { PROP_0, PROP_FLAGS, N_PROPS };
enum { SIG_SCROLL_BEGIN, SIG_SCROLL, SIG_SCROLL_END, SIG_DECELERATE, N_SIGNALS };

static GParamSpec *scroll_props[N_PROPS];
static guint scroll_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkEventControllerScroll, gtk_event_controller_scroll,
			   GTK_TYPE_EVENT_CONTROLLER)

static GtkEventControllerScrollPrivate *scroll_priv(GtkEventControllerScroll *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   GTK_TYPE_EVENT_CONTROLLER_SCROLL);
}

GType gtk_event_controller_scroll_flags_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GFlagsValue values[] = {
			{ GTK_EVENT_CONTROLLER_SCROLL_VERTICAL, "GTK_EVENT_CONTROLLER_SCROLL_VERTICAL", "vertical" },
			{ GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL, "GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL", "horizontal" },
			{ GTK_EVENT_CONTROLLER_SCROLL_DISCRETE, "GTK_EVENT_CONTROLLER_SCROLL_DISCRETE", "discrete" },
			{ GTK_EVENT_CONTROLLER_SCROLL_KINETIC, "GTK_EVENT_CONTROLLER_SCROLL_KINETIC", "kinetic" },
			{ GTK_EVENT_CONTROLLER_SCROLL_PHYSICAL_DIRECTION, "GTK_EVENT_CONTROLLER_SCROLL_PHYSICAL_DIRECTION", "physical-direction" },
			{ 0, NULL, NULL }
		};
		GType t = g_flags_register_static("GtkEventControllerScrollFlags", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

static void scroll_history_reset(GtkEventControllerScrollPrivate *priv)
{
	priv->n_history = 0;
}

static void scroll_history_push(GtkEventControllerScrollPrivate *priv, double dx, double dy,
				guint32 time_ms)
{
	if (priv->n_history == SCROLL_HISTORY_MAX) {
		memmove(&priv->history[0], &priv->history[1],
			sizeof(ScrollHistoryElem) * (SCROLL_HISTORY_MAX - 1));
		priv->n_history--;
	}
	priv->history[priv->n_history].dx = dx;
	priv->history[priv->n_history].dy = dy;
	priv->history[priv->n_history].time_ms = time_ms;
	priv->n_history++;
}

static void scroll_history_finish(GtkEventControllerScrollPrivate *priv, double *velocity_x,
				  double *velocity_y)
{
	*velocity_x = 0.0;
	*velocity_y = 0.0;
	if (priv->n_history == 0)
		return;
	guint32 first = priv->history[0].time_ms;
	guint32 last = priv->history[priv->n_history - 1].time_ms;
	double sum_x = 0.0, sum_y = 0.0;
	for (guint i = 0; i < priv->n_history; i++) {
		sum_x += priv->history[i].dx;
		sum_y += priv->history[i].dy;
	}
	if (last > first) {
		*velocity_x = sum_x / (double)(last - first);
		*velocity_y = sum_y / (double)(last - first);
	}
	scroll_history_reset(priv);
}

static void scroll_emit_end(GtkEventControllerScroll *scroller)
{
	GtkEventControllerScrollPrivate *priv = scroll_priv(scroller);
	if (!priv->active)
		return;
	g_signal_emit(scroller, scroll_signals[SIG_SCROLL_END], 0);
	priv->active = FALSE;
	if (priv->flags & GTK_EVENT_CONTROLLER_SCROLL_KINETIC) {
		double vx = 0.0, vy = 0.0;
		scroll_history_finish(priv, &vx, &vy);
		g_signal_emit(scroller, scroll_signals[SIG_DECELERATE], 0, vx, vy);
	} else {
		scroll_history_reset(priv);
	}
}

static void scroll_end_timeout(gpointer data)
{
	scroll_emit_end(GTK_EVENT_CONTROLLER_SCROLL(data));
}

static void scroll_begin(GtkEventControllerScroll *scroller)
{
	GtkEventControllerScrollPrivate *priv = scroll_priv(scroller);
	if (priv->active)
		return;
	priv->active = TRUE;
	scroll_history_reset(priv);
	g_signal_emit(scroller, scroll_signals[SIG_SCROLL_BEGIN], 0);
}

static void scroll_finalize(GObject *object)
{
	GtkEventControllerScrollPrivate *priv =
		scroll_priv(GTK_EVENT_CONTROLLER_SCROLL(object));
	dtk_gesture_timer_stop(&priv->end_timer);
	G_OBJECT_CLASS(gtk_event_controller_scroll_parent_class)->finalize(object);
}

static void scroll_reset(GtkEventController *controller)
{
	GtkEventControllerScrollPrivate *priv =
		scroll_priv(GTK_EVENT_CONTROLLER_SCROLL(controller));
	dtk_gesture_timer_stop(&priv->end_timer);
	priv->active = FALSE;
	priv->acc_dx = priv->acc_dy = 0.0;
	priv->last_acc_dx = priv->last_acc_dy = 0.0;
	scroll_history_reset(priv);
	GTK_EVENT_CONTROLLER_CLASS(gtk_event_controller_scroll_parent_class)->reset(controller);
}

static double scroll_discrete_step(double *acc, double raw)
{
	double step = 0.0;
	*acc += raw;
	if (fabs(*acc) >= 0.5) {
		step = trunc(*acc);
		if (step == 0.0)
			step = *acc > 0.0 ? 1.0 : -1.0;
		*acc -= step;
	}
	return step;
}

static gboolean scroll_handle_event(GtkEventController *controller, GdkEvent *event, double x,
				    double y)
{
	(void)x;
	(void)y;
	if (gdk_event_get_event_type(event) != GDK_SCROLL)
		return FALSE;
	GtkEventControllerScroll *scroller = GTK_EVENT_CONTROLLER_SCROLL(controller);
	GtkEventControllerScrollPrivate *priv = scroll_priv(scroller);
	if ((priv->flags & (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL |
			    GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL)) == 0)
		return FALSE;
	double dx = 0.0, dy = 0.0;
	gdk_scroll_event_get_deltas(event, &dx, &dy);
	if ((priv->flags & GTK_EVENT_CONTROLLER_SCROLL_VERTICAL) == 0)
		dy = 0.0;
	if ((priv->flags & GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL) == 0)
		dx = 0.0;
	GdkScrollUnit unit = gdk_scroll_event_get_unit(event);
	priv->cur_unit = unit;
	if (priv->flags & GTK_EVENT_CONTROLLER_SCROLL_DISCRETE) {
		double sx = 0.0, sy = 0.0;
		if (dx != 0.0) {
			if (priv->last_acc_dx != 0.0 &&
			    ((dx < 0.0 && priv->last_acc_dx > 0.0) ||
			     (dx > 0.0 && priv->last_acc_dx < 0.0)))
				priv->acc_dx = 0.0;
			priv->last_acc_dx = dx;
			sx = scroll_discrete_step(&priv->acc_dx, dx);
		}
		if (dy != 0.0) {
			if (priv->last_acc_dy != 0.0 &&
			    ((dy < 0.0 && priv->last_acc_dy > 0.0) ||
			     (dy > 0.0 && priv->last_acc_dy < 0.0)))
				priv->acc_dy = 0.0;
			priv->last_acc_dy = dy;
			sy = scroll_discrete_step(&priv->acc_dy, dy);
		}
		dx = sx;
		dy = sy;
	}

	gboolean wheel = unit == GDK_SCROLL_UNIT_WHEEL;
	gboolean handled = FALSE;
	if (wheel) {
		/* Discrete wheel events synthesize begin/scroll/end. */
		scroll_begin(scroller);
		if (dx != 0.0 || dy != 0.0) {
			gboolean ret = FALSE;
			g_signal_emit(scroller, scroll_signals[SIG_SCROLL], 0, dx, dy, &ret);
			handled = ret;
		}
		scroll_emit_end(scroller);
		return handled;
	}

	scroll_begin(scroller);
	dtk_gesture_timer_stop(&priv->end_timer);
	dtk_gesture_timer_start(&priv->end_timer,
				gtk_event_controller_get_widget(controller),
				SCROLL_END_TIMEOUT_MS, scroll_end_timeout, scroller);
	if (dx != 0.0 || dy != 0.0) {
		gboolean ret = FALSE;
		g_signal_emit(scroller, scroll_signals[SIG_SCROLL], 0, dx, dy, &ret);
		handled = ret;
	}
	if (priv->flags & GTK_EVENT_CONTROLLER_SCROLL_KINETIC)
		scroll_history_push(priv, dx, dy, gdk_event_get_time(event));
	if (gdk_scroll_event_is_stop(event)) {
		dtk_gesture_timer_stop(&priv->end_timer);
		scroll_emit_end(scroller);
		handled = FALSE;
	}
	return handled;
}

static void scroll_set_property(GObject *object, guint prop_id, const GValue *value,
				GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	switch (prop_id) {
	case PROP_FLAGS:
		gtk_event_controller_scroll_set_flags(GTK_EVENT_CONTROLLER_SCROLL(object),
						      g_value_get_flags(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void scroll_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	switch (prop_id) {
	case PROP_FLAGS:
		g_value_set_flags(value,
				  gtk_event_controller_scroll_get_flags(
					  GTK_EVENT_CONTROLLER_SCROLL(object)));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_event_controller_scroll_class_init(GtkEventControllerScrollClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	object_class->finalize = scroll_finalize;
	object_class->set_property = scroll_set_property;
	object_class->get_property = scroll_get_property;
	controller_class->handle_event = scroll_handle_event;
	controller_class->reset = scroll_reset;

	scroll_props[PROP_FLAGS] =
		g_param_spec_flags("flags", NULL, NULL,
				   GTK_TYPE_EVENT_CONTROLLER_SCROLL_FLAGS,
				   GTK_EVENT_CONTROLLER_SCROLL_NONE,
				   G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					   G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, N_PROPS, scroll_props);

	scroll_signals[SIG_SCROLL_BEGIN] =
		g_signal_new("scroll-begin", GTK_TYPE_EVENT_CONTROLLER_SCROLL,
			     G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	scroll_signals[SIG_SCROLL] =
		g_signal_new("scroll", GTK_TYPE_EVENT_CONTROLLER_SCROLL, G_SIGNAL_RUN_LAST, 0,
			     g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN,
			     2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	scroll_signals[SIG_SCROLL_END] =
		g_signal_new("scroll-end", GTK_TYPE_EVENT_CONTROLLER_SCROLL,
			     G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	scroll_signals[SIG_DECELERATE] =
		g_signal_new("decelerate", GTK_TYPE_EVENT_CONTROLLER_SCROLL,
			     G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE, 2,
			     G_TYPE_DOUBLE, G_TYPE_DOUBLE);
}

static void gtk_event_controller_scroll_init(GtkEventControllerScroll *scroll)
{
	GtkEventControllerScrollPrivate *priv = scroll_priv(scroll);
	priv->flags = GTK_EVENT_CONTROLLER_SCROLL_NONE;
	priv->cur_unit = GDK_SCROLL_UNIT_WHEEL;
	priv->active = FALSE;
	priv->n_history = 0;
	memset(&priv->end_timer, 0, sizeof(priv->end_timer));
}

GtkEventController *gtk_event_controller_scroll_new(GtkEventControllerScrollFlags flags)
{
	return g_object_new(GTK_TYPE_EVENT_CONTROLLER_SCROLL, "flags", flags, NULL);
}

void gtk_event_controller_scroll_set_flags(GtkEventControllerScroll *scroll,
					   GtkEventControllerScrollFlags flags)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER_SCROLL(scroll));
	GtkEventControllerScrollPrivate *priv = scroll_priv(scroll);
	if (priv->flags == flags)
		return;
	priv->flags = flags;
	if (scroll_props[PROP_FLAGS])
		g_object_notify_by_pspec(G_OBJECT(scroll), scroll_props[PROP_FLAGS]);
}

GtkEventControllerScrollFlags gtk_event_controller_scroll_get_flags(GtkEventControllerScroll *scroll)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_SCROLL(scroll),
			     GTK_EVENT_CONTROLLER_SCROLL_NONE);
	return scroll_priv(scroll)->flags;
}

GdkScrollUnit gtk_event_controller_scroll_get_unit(GtkEventControllerScroll *scroll)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_SCROLL(scroll), GDK_SCROLL_UNIT_WHEEL);
	GtkEventControllerScrollPrivate *priv = scroll_priv(scroll);
	if (priv->flags & GTK_EVENT_CONTROLLER_SCROLL_DISCRETE)
		return GDK_SCROLL_UNIT_WHEEL;
	return priv->cur_unit;
}
