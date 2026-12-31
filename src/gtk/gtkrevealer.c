/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkRevealer — animated child visibility.
 *
 * The shared frame-clock timeline advances a 0..1 progress value; slide
 * transitions scale the requested size along their axis and offset the
 * unscaled child, while fade transitions apply snapshot opacity. Animations
 * only run while mapped (the timeline pauses on unmap and resumes on map);
 * duration 0 / transition NONE / disabled animations switch immediately.
 * The timeline is stopped/freed on dispose and retargeting, so no callback
 * can observe a destroyed widget.
 */
#include "gtk-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <string.h>

struct _GtkRevealer {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	GtkRevealerTransitionType transition_type;
	guint transition_duration;
	double progress; /* current position 0..1 */
	double target;   /* 0 or 1 */
	DtkTimeline *timeline;
	gboolean last_child_revealed;
} GtkRevealerPrivate;

static GParamSpec *revealer_props[6];

enum {
	RPROP_0 = 0,
	RPROP_TRANSITION_TYPE,
	RPROP_TRANSITION_DURATION,
	RPROP_REVEAL_CHILD,
	RPROP_CHILD_REVEALED,
	RPROP_CHILD,
	N_REVEALER_PROPS
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkRevealer, gtk_revealer, GTK_TYPE_WIDGET)

static GtkRevealerPrivate *revealer_priv(GtkRevealer *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_REVEALER);
}

static const double revealer_pi = 3.14159265358979323846;

static gboolean revealer_compute_child_revealed(GtkRevealerPrivate *p)
{
	gboolean reveal_child = p->target != 0.0;
	gboolean animation_finished = p->target == p->progress;
	if (animation_finished)
		return reveal_child;
	return !reveal_child;
}

static void revealer_queue_update(GtkRevealer *self)
{
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

/* Returns TRUE if the public child-revealed value changed. Caller emits the
 * notify after finishing all state mutations (emission may destroy @self). */
static gboolean revealer_refresh_child_revealed(GtkRevealer *self)
{
	GtkRevealerPrivate *p = revealer_priv(self);
	gboolean revealed = revealer_compute_child_revealed(p);
	if (revealed == p->last_child_revealed)
		return FALSE;
	p->last_child_revealed = revealed;
	return TRUE;
}

static void revealer_cancel_timeout(GtkRevealer *self)
{
	GtkRevealerPrivate *p = revealer_priv(self);
	if (p->timeline)
		dtk_timeline_stop(p->timeline);
}

static void revealer_timeline_progress(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	GtkRevealer *self = data;
	GtkRevealerPrivate *p = revealer_priv(self);
	if (progress < 0.0)
		progress = 0.0;
	if (progress > 1.0)
		progress = 1.0;
	p->progress = progress;
	gboolean changed = revealer_refresh_child_revealed(self);
	revealer_queue_update(self);
	if (changed)
		g_object_notify_by_pspec(G_OBJECT(self), revealer_props[RPROP_CHILD_REVEALED]);
	/* No access to @self after notify: user code may destroy the widget. */
}

static void revealer_ensure_timeline(GtkRevealer *self)
{
	GtkRevealerPrivate *p = revealer_priv(self);
	if (p->timeline)
		return;
	p->timeline = dtk_timeline_new(GTK_WIDGET(self));
	dtk_timeline_set_progress_func(p->timeline, revealer_timeline_progress, self);
}

static void revealer_weak_notify(gpointer data, GObject *where)
{
	(void)where;
	GtkRevealer *self = GTK_REVEALER(data);
	if (!self || !GTK_IS_REVEALER(self))
		return;
	GtkRevealerPrivate *p = revealer_priv(self);
	p->child = NULL;
}

static void revealer_sync_child(GtkRevealer *self)
{
	GtkRevealerPrivate *p = revealer_priv(self);
	if (p->child && gtk_widget_get_parent(p->child) != GTK_WIDGET(self)) {
		g_object_weak_unref(G_OBJECT(p->child), revealer_weak_notify, self);
		p->child = NULL;
	}
}

static double revealer_axis_scale(GtkRevealer *self, GtkOrientation orientation)
{
	GtkRevealerPrivate *p = revealer_priv(self);
	double q = p->progress;
	if (q >= 1.0)
		return 1.0;
	if (q <= 0.0) {
		switch (p->transition_type) {
		case GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT:
		case GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT:
		case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_LEFT:
		case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_RIGHT:
		case GTK_REVEALER_TRANSITION_TYPE_SWING_LEFT:
		case GTK_REVEALER_TRANSITION_TYPE_SWING_RIGHT:
			return orientation == GTK_ORIENTATION_HORIZONTAL ? 0.0 : 1.0;
		case GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP:
		case GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN:
		case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_UP:
		case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN:
		case GTK_REVEALER_TRANSITION_TYPE_SWING_UP:
		case GTK_REVEALER_TRANSITION_TYPE_SWING_DOWN:
			return orientation == GTK_ORIENTATION_VERTICAL ? 0.0 : 1.0;
		default:
			return 1.0;
		}
	}
	switch (p->transition_type) {
	case GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT:
	case GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_LEFT:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_RIGHT:
		return orientation == GTK_ORIENTATION_HORIZONTAL ? q : 1.0;
	case GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP:
	case GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_UP:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN:
		return orientation == GTK_ORIENTATION_VERTICAL ? q : 1.0;
	case GTK_REVEALER_TRANSITION_TYPE_SWING_LEFT:
	case GTK_REVEALER_TRANSITION_TYPE_SWING_RIGHT:
		return orientation == GTK_ORIENTATION_HORIZONTAL ? sin(revealer_pi * q / 2.0) :
								  1.0;
	case GTK_REVEALER_TRANSITION_TYPE_SWING_UP:
	case GTK_REVEALER_TRANSITION_TYPE_SWING_DOWN:
		return orientation == GTK_ORIENTATION_VERTICAL ? sin(revealer_pi * q / 2.0) :
								1.0;
	default:
		return 1.0;
	}
}

static gboolean revealer_is_fade_type(GtkRevealerTransitionType type)
{
	switch (type) {
	case GTK_REVEALER_TRANSITION_TYPE_CROSSFADE:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_RIGHT:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_LEFT:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_UP:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN:
		return TRUE;
	default:
		return FALSE;
	}
}

static void gtk_revealer_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *minimum_baseline,
				 int *natural_baseline)
{
	GtkRevealer *self = GTK_REVEALER(widget);
	GtkRevealerPrivate *p = revealer_priv(self);
	revealer_sync_child(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = css->padding_left + css->padding_right;
		floor_size = css->min_width;
	} else {
		pad = css->padding_top + css->padding_bottom;
		floor_size = css->min_height;
	}
	int min = 0, nat = 0;
	if (p->child && gtk_widget_should_layout(p->child)) {
		double scale = revealer_axis_scale(self, orientation);
		double opposite_scale = revealer_axis_scale(
			self, orientation == GTK_ORIENTATION_HORIZONTAL ?
				      GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
		int child_for_size = for_size;
		if (opposite_scale <= 0.0) {
			child_for_size = -1;
		} else if (for_size >= 0 && opposite_scale < 1.0) {
			double d = floor((double)for_size / opposite_scale);
			child_for_size = d > (double)G_MAXINT ? G_MAXINT : (int)d;
		}
		int cmin = 0, cnat = 0;
		gtk_widget_measure(p->child, orientation, child_for_size, &cmin, &cnat, NULL,
				   NULL);
		if (scale > 0.0) {
			min = (int)ceil((double)cmin * scale);
			nat = (int)ceil((double)cnat * scale);
		}
	}
	min += pad;
	nat += pad;
	if (min < floor_size)
		min = floor_size;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_revealer_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkRevealer *self = GTK_REVEALER(widget);
	GtkRevealerPrivate *p = revealer_priv(self);
	revealer_sync_child(self);
	if (!p->child)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	if (p->progress <= 0.0 || !gtk_widget_should_layout(p->child)) {
		GtkAllocation zero = { 0, 0, 0, 0 };
		gtk_widget_size_allocate(p->child, &zero, -1);
		return;
	}
	double hscale = revealer_axis_scale(self, GTK_ORIENTATION_HORIZONTAL);
	double vscale = revealer_axis_scale(self, GTK_ORIENTATION_VERTICAL);
	if (hscale <= 0.0 || vscale <= 0.0) {
		GtkAllocation zero = { 0, 0, 0, 0 };
		gtk_widget_size_allocate(p->child, &zero, -1);
		return;
	}
	int child_w = inner_w, child_h = inner_h;
	if (hscale < 1.0) {
		int cmin = 0, cnat = 0;
		gtk_widget_measure(p->child, GTK_ORIENTATION_HORIZONTAL, inner_h, &cmin,
				   &cnat, NULL, NULL);
		if ((int)ceil((double)cnat * hscale) == inner_w)
			child_w = cnat;
		else if ((int)ceil((double)cmin * hscale) == inner_w)
			child_w = cmin;
		else {
			double d = floor((double)inner_w / hscale);
			child_w = d > (double)G_MAXINT ? G_MAXINT : (int)d;
		}
	} else if (vscale < 1.0) {
		int cmin = 0, cnat = 0;
		gtk_widget_measure(p->child, GTK_ORIENTATION_VERTICAL, inner_w, &cmin, &cnat,
				   NULL, NULL);
		if ((int)ceil((double)cnat * vscale) == inner_h)
			child_h = cnat;
		else if ((int)ceil((double)cmin * vscale) == inner_h)
			child_h = cmin;
		else {
			double d = floor((double)inner_h / vscale);
			child_h = d > (double)G_MAXINT ? G_MAXINT : (int)d;
		}
	}
	if (child_w < 0)
		child_w = 0;
	if (child_h < 0)
		child_h = 0;
	int x = 0, y = 0;
	switch (p->transition_type) {
	case GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_RIGHT:
		x = inner_w - child_w;
		break;
	case GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN:
	case GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN:
		y = inner_h - child_h;
		break;
	default:
		break;
	}
	dtk_widget_layout_child(widget, p->child, inner_x + x, inner_y + y, child_w, child_h,
				-1);
}

static void gtk_revealer_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkRevealer *self = GTK_REVEALER(widget);
	GtkRevealerPrivate *p = revealer_priv(self);
	revealer_sync_child(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (!p->child || !gtk_widget_should_layout(p->child) || p->progress <= 0.0)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int inner_w = w - css->padding_left - css->padding_right;
	int inner_h = h - css->padding_top - css->padding_bottom;
	if (inner_w <= 0 || inner_h <= 0)
		return;
	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)css->padding_left,
						  (float)css->padding_top, (float)inner_w,
						  (float)inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	gboolean fade = revealer_is_fade_type(p->transition_type) && p->progress < 1.0;
	if (fade)
		gtk_snapshot_push_opacity(snapshot, p->progress);
	gtk_widget_snapshot_child(widget, p->child, snapshot);
	if (fade)
		gtk_snapshot_pop(snapshot);
	gtk_snapshot_pop(snapshot);
}

static void gtk_revealer_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkRevealer *self = GTK_REVEALER(widget);
	GtkRevealerPrivate *p = revealer_priv(self);
	revealer_sync_child(self);
	if (p->child) {
		if (dtk_widget_compute_expand(p->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(p->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void gtk_revealer_unmap(GtkWidget *widget)
{
	GtkWidgetClass *parent_class = GTK_WIDGET_CLASS(gtk_revealer_parent_class);
	if (parent_class->unmap)
		parent_class->unmap(widget);
	/* The shared timeline observes the widget unmap signal and pauses,
	 * resuming the same progress on remap. */
}

static void gtk_revealer_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	GtkRevealer *self = GTK_REVEALER(object);
	GtkRevealerPrivate *p = revealer_priv(self);
	(void)pspec;
	switch (prop_id) {
	case RPROP_TRANSITION_TYPE:
		g_value_set_int(value, (int)p->transition_type);
		break;
	case RPROP_TRANSITION_DURATION:
		g_value_set_uint(value, p->transition_duration);
		break;
	case RPROP_REVEAL_CHILD:
		g_value_set_boolean(value, p->target != 0.0);
		break;
	case RPROP_CHILD_REVEALED:
		g_value_set_boolean(value, revealer_compute_child_revealed(p));
		break;
	case RPROP_CHILD:
		revealer_sync_child(self);
		g_value_set_object(value, p->child);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_revealer_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	GtkRevealer *self = GTK_REVEALER(object);
	(void)pspec;
	switch (prop_id) {
	case RPROP_TRANSITION_TYPE:
		gtk_revealer_set_transition_type(self,
						 (GtkRevealerTransitionType)g_value_get_int(value));
		break;
	case RPROP_TRANSITION_DURATION:
		gtk_revealer_set_transition_duration(self, g_value_get_uint(value));
		break;
	case RPROP_REVEAL_CHILD:
		gtk_revealer_set_reveal_child(self, g_value_get_boolean(value));
		break;
	case RPROP_CHILD:
		gtk_revealer_set_child(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_revealer_dispose(GObject *object)
{
	GtkRevealer *self = GTK_REVEALER(object);
	GtkRevealerPrivate *p = revealer_priv(self);
	if (p->timeline) {
		dtk_timeline_free(p->timeline);
		p->timeline = NULL;
	}
	revealer_sync_child(self);
	if (p->child) {
		GtkWidget *child = p->child;
		p->child = NULL;
		g_object_weak_unref(G_OBJECT(child), revealer_weak_notify, self);
		if (gtk_widget_get_parent(child) == GTK_WIDGET(self))
			gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_revealer_parent_class)->dispose(object);
}

static void gtk_revealer_class_init(GtkRevealerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = gtk_revealer_get_property;
	object_class->set_property = gtk_revealer_set_property;
	object_class->dispose = gtk_revealer_dispose;
	widget_class->measure = gtk_revealer_measure;
	widget_class->size_allocate = gtk_revealer_size_allocate;
	widget_class->snapshot = gtk_revealer_snapshot;
	widget_class->compute_expand = gtk_revealer_compute_expand;
	widget_class->unmap = gtk_revealer_unmap;
	gtk_widget_class_set_css_name(widget_class, "revealer");

	revealer_props[RPROP_TRANSITION_TYPE] =
		g_param_spec_int("transition-type", "Transition type", "Transition type",
				 GTK_REVEALER_TRANSITION_TYPE_NONE,
				 GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN,
				 GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN, G_PARAM_READWRITE);
	revealer_props[RPROP_TRANSITION_DURATION] =
		g_param_spec_uint("transition-duration", "Transition duration",
				  "Transition duration in milliseconds", 0, G_MAXUINT, 250,
				  G_PARAM_READWRITE);
	revealer_props[RPROP_REVEAL_CHILD] =
		g_param_spec_boolean("reveal-child", "Reveal child",
				     "Whether the child should be revealed", FALSE,
				     G_PARAM_READWRITE);
	revealer_props[RPROP_CHILD_REVEALED] =
		g_param_spec_boolean("child-revealed", "Child revealed",
				     "Whether the child is fully revealed", FALSE,
				     G_PARAM_READABLE);
	revealer_props[RPROP_CHILD] =
		g_param_spec_object("child", "Child", "The child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_REVEALER_PROPS, revealer_props);
}

static void gtk_revealer_init(GtkRevealer *self)
{
	GtkRevealerPrivate *p = revealer_priv(self);
	p->child = NULL;
	p->transition_type = GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN;
	p->transition_duration = 250;
	p->progress = 0.0;
	p->target = 0.0;
	p->timeline = NULL;
	p->last_child_revealed = FALSE;
}

GtkWidget *gtk_revealer_new(void)
{
	return g_object_new(GTK_TYPE_REVEALER, NULL);
}

void gtk_revealer_set_child(GtkRevealer *revealer, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_REVEALER(revealer));
	GtkRevealerPrivate *p = revealer_priv(revealer);
	revealer_sync_child(revealer);
	if (child && gtk_widget_get_parent(child) != NULL &&
	    gtk_widget_get_parent(child) != GTK_WIDGET(revealer)) {
		g_warning("gtk_revealer_set_child: child already has a different parent");
		return;
	}
	if (p->child == child)
		return;
	if (p->child) {
		GtkWidget *old = p->child;
		p->child = NULL;
		g_object_weak_unref(G_OBJECT(old), revealer_weak_notify, revealer);
		if (gtk_widget_get_parent(old) == GTK_WIDGET(revealer))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) == NULL)
			gtk_widget_set_parent(child, GTK_WIDGET(revealer));
		p->child = child;
		g_object_weak_ref(G_OBJECT(child), revealer_weak_notify, revealer);
	}
	gtk_widget_queue_resize(GTK_WIDGET(revealer));
	gtk_widget_queue_draw(GTK_WIDGET(revealer));
	g_object_notify_by_pspec(G_OBJECT(revealer), revealer_props[RPROP_CHILD]);
}

GtkWidget *gtk_revealer_get_child(GtkRevealer *revealer)
{
	g_return_val_if_fail(GTK_IS_REVEALER(revealer), NULL);
	revealer_sync_child(revealer);
	return revealer_priv(revealer)->child;
}

void gtk_revealer_set_reveal_child(GtkRevealer *revealer, gboolean reveal_child)
{
	g_return_if_fail(GTK_IS_REVEALER(revealer));
	GtkRevealerPrivate *p = revealer_priv(revealer);
	double target = reveal_child ? 1.0 : 0.0;
	if (p->target == target)
		return;
	p->target = target;
	g_object_notify_by_pspec(G_OBJECT(revealer), revealer_props[RPROP_REVEAL_CHILD]);
	GtkWidget *widget = GTK_WIDGET(revealer);
	gboolean animate = p->transition_type != GTK_REVEALER_TRANSITION_TYPE_NONE &&
			   p->transition_duration > 0 && gtk_widget_get_mapped(widget) &&
			   dtk_animations_enabled();
	if (!animate || p->progress == target) {
		revealer_cancel_timeout(revealer);
		p->progress = target;
	} else {
		revealer_ensure_timeline(revealer);
		dtk_timeline_start(p->timeline, p->transition_duration, p->progress,
				   target, dtk_ease_out_cubic);
	}
	gboolean changed = revealer_refresh_child_revealed(revealer);
	revealer_queue_update(revealer);
	if (changed)
		g_object_notify_by_pspec(G_OBJECT(revealer), revealer_props[RPROP_CHILD_REVEALED]);
}

gboolean gtk_revealer_get_reveal_child(GtkRevealer *revealer)
{
	g_return_val_if_fail(GTK_IS_REVEALER(revealer), FALSE);
	return revealer_priv(revealer)->target != 0.0;
}

gboolean gtk_revealer_get_child_revealed(GtkRevealer *revealer)
{
	g_return_val_if_fail(GTK_IS_REVEALER(revealer), FALSE);
	return revealer_compute_child_revealed(revealer_priv(revealer));
}

void gtk_revealer_set_transition_duration(GtkRevealer *revealer, guint duration)
{
	g_return_if_fail(GTK_IS_REVEALER(revealer));
	GtkRevealerPrivate *p = revealer_priv(revealer);
	if (p->transition_duration == duration)
		return;
	p->transition_duration = duration;
	g_object_notify_by_pspec(G_OBJECT(revealer), revealer_props[RPROP_TRANSITION_DURATION]);
}

guint gtk_revealer_get_transition_duration(GtkRevealer *revealer)
{
	g_return_val_if_fail(GTK_IS_REVEALER(revealer), 0);
	return revealer_priv(revealer)->transition_duration;
}

void gtk_revealer_set_transition_type(GtkRevealer *revealer, GtkRevealerTransitionType transition)
{
	g_return_if_fail(GTK_IS_REVEALER(revealer));
	GtkRevealerPrivate *p = revealer_priv(revealer);
	if (transition < GTK_REVEALER_TRANSITION_TYPE_NONE ||
	    transition > GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN)
		transition = GTK_REVEALER_TRANSITION_TYPE_NONE;
	if (p->transition_type == transition)
		return;
	p->transition_type = transition;
	g_object_notify_by_pspec(G_OBJECT(revealer), revealer_props[RPROP_TRANSITION_TYPE]);
	revealer_queue_update(revealer);
}

GtkRevealerTransitionType gtk_revealer_get_transition_type(GtkRevealer *revealer)
{
	g_return_val_if_fail(GTK_IS_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_NONE);
	return revealer_priv(revealer)->transition_type;
}

double dtk_revealer_get_progress(GtkRevealer *revealer)
{
	g_return_val_if_fail(GTK_IS_REVEALER(revealer), 0.0);
	return revealer_priv(revealer)->progress;
}
