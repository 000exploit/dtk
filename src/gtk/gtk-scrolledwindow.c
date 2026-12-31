/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkScrolledWindow — viewport container with clipped, translated child,
 * horizontal/vertical GtkAdjustment scroll offsets and overlay scrollbar
 * thumbs. Content is laid out at least at the viewport size (or the child's
 * minimum/natural size); scrolling adjusts the child allocation offset so
 * hit-testing and painting stay consistent.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"
#include "dtk-animation.h"
#include "dtk-kinetic-scrolling.h"

#include <math.h>

struct _GtkScrolledWindow {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	GtkAdjustment *hadjustment;
	GtkAdjustment *vadjustment;
	gulong h_handler;
	gulong v_handler;
	GtkPolicyType hpolicy;
	GtkPolicyType vpolicy;
	int min_content_width;
	int min_content_height;
	int max_content_height;
	gboolean propagate_natural_height;
	gboolean overlay_scrolling;
	int content_w;
	int content_h;
	int viewport_w;
	int viewport_h;
	gboolean in_layout;
	/* Coordination when the direct child is a GtkViewport: the viewport
	 * owns scrolling and the scrolled window mirrors its adjustments. */
	gboolean child_is_viewport;
	GtkAdjustment *vp_hadjustment; /* borrowed from viewport */
	GtkAdjustment *vp_vadjustment; /* borrowed from viewport */
	gulong vp_h_handler;
	gulong vp_v_handler;
	gboolean syncing;
	/* Smooth wheel scrolling animation. */
	DtkTimeline *scroll_timeline;
	gboolean scroll_anim_active;
	gboolean scroll_anim_syncing;
	double anim_start_x, anim_start_y;
	double anim_target_x, anim_target_y;
	/* Touch drag inertia (adapted from GTK kinetic scrolling). */
	DtkKineticScrolling *kinetic_x;
	DtkKineticScrolling *kinetic_y;
	guint kinetic_tick_id;
	gboolean kinetic_syncing;
} GtkScrolledWindowPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkScrolledWindow, gtk_scrolled_window, GTK_TYPE_WIDGET)

typedef enum {
	PROP_SCROLLED_0 = 1400,
	PROP_SCROLLED_CHILD,
	PROP_SCROLLED_HADJUSTMENT,
	PROP_SCROLLED_VADJUSTMENT,
	PROP_SCROLLED_HPOLICY,
	PROP_SCROLLED_VPOLICY,
	PROP_SCROLLED_MIN_CONTENT_WIDTH,
	PROP_SCROLLED_MIN_CONTENT_HEIGHT,
	PROP_SCROLLED_OVERLAY_SCROLLING,
	PROP_SCROLLED_MAX_CONTENT_HEIGHT,
	PROP_SCROLLED_PROPAGATE_NATURAL_HEIGHT,
	PROP_SCROLLED_PROPAGATE_NATURAL_WIDTH,
	N_SCROLLED_PROPS
} ScrolledProp;

static GParamSpec *scrolled_props[N_SCROLLED_PROPS];

static GtkScrolledWindowPrivate *sw_priv(GtkScrolledWindow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SCROLLED_WINDOW);
}

static void sw_detach_viewport(GtkScrolledWindow *self);
static void sw_sync_viewport_from_sw(GtkScrolledWindow *self);

static double sw_axis_max(GtkAdjustment *adj)
{
	if (!adj)
		return 0.0;
	double max = gtk_adjustment_get_upper(adj) - gtk_adjustment_get_lower(adj) -
		     gtk_adjustment_get_page_size(adj);
	return max > 0.0 ? max : 0.0;
}

static void sw_scroll_anim_apply(GtkScrolledWindow *self, double progress)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (progress < 0.0)
		progress = 0.0;
	if (progress > 1.0)
		progress = 1.0;
	priv->scroll_anim_syncing = TRUE;
	if (priv->hadjustment && priv->anim_target_x != priv->anim_start_x) {
		double v = priv->anim_start_x +
			   (priv->anim_target_x - priv->anim_start_x) * progress;
		gtk_adjustment_set_value(priv->hadjustment, v);
	}
	if (priv->vadjustment && priv->anim_target_y != priv->anim_start_y) {
		double v = priv->anim_start_y +
			   (priv->anim_target_y - priv->anim_start_y) * progress;
		gtk_adjustment_set_value(priv->vadjustment, v);
	}
	priv->scroll_anim_syncing = FALSE;
}

static void sw_scroll_anim_progress(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	sw_scroll_anim_apply(GTK_SCROLLED_WINDOW(data), progress);
}

static void sw_scroll_anim_done(gboolean completed, gpointer data)
{
	(void)completed;
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(data);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	priv->scroll_anim_active = FALSE;
	priv->anim_start_x = priv->anim_target_x;
	priv->anim_start_y = priv->anim_target_y;
}

static void sw_scroll_anim_cancel(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (!priv->scroll_timeline)
		return;
	if (priv->scroll_anim_active || dtk_timeline_is_active(priv->scroll_timeline))
		dtk_timeline_stop(priv->scroll_timeline);
	priv->scroll_anim_active = FALSE;
	if (priv->hadjustment)
		priv->anim_target_x = gtk_adjustment_get_value(priv->hadjustment);
	if (priv->vadjustment)
		priv->anim_target_y = gtk_adjustment_get_value(priv->vadjustment);
}

void dtk_scrolled_window_cancel_kinetic(GtkScrolledWindow *self)
{
	if (!self)
		return;
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (priv->kinetic_tick_id) {
		gtk_widget_remove_tick_callback(GTK_WIDGET(self), priv->kinetic_tick_id);
		priv->kinetic_tick_id = 0;
	}
	g_clear_pointer(&priv->kinetic_x, dtk_kinetic_scrolling_free);
	g_clear_pointer(&priv->kinetic_y, dtk_kinetic_scrolling_free);
}

static gboolean sw_kinetic_tick_cb(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
	(void)data;
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(widget);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	gint64 now = clock ? gdk_frame_clock_get_frame_time(clock) :
			     g_get_monotonic_time();
	double pos = 0.0;
	gboolean hx = FALSE, vy = FALSE;
	priv->kinetic_syncing = TRUE;
	if (priv->kinetic_x) {
		hx = dtk_kinetic_scrolling_tick(priv->kinetic_x, now, &pos, NULL);
		if (priv->hadjustment)
			gtk_adjustment_set_value(priv->hadjustment, pos);
		if (!hx)
			g_clear_pointer(&priv->kinetic_x, dtk_kinetic_scrolling_free);
	}
	if (priv->kinetic_y) {
		vy = dtk_kinetic_scrolling_tick(priv->kinetic_y, now, &pos, NULL);
		if (priv->vadjustment)
			gtk_adjustment_set_value(priv->vadjustment, pos);
		if (!vy)
			g_clear_pointer(&priv->kinetic_y, dtk_kinetic_scrolling_free);
	}
	priv->kinetic_syncing = FALSE;
	if (!hx && !vy) {
		priv->kinetic_tick_id = 0;
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

void dtk_scrolled_window_start_kinetic(GtkScrolledWindow *self, double vx, double vy)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(self));
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	dtk_scrolled_window_cancel_kinetic(self);
	if (!dtk_animations_enabled())
		return;
	if (fabs(vx) < 40.0)
		vx = 0.0;
	if (fabs(vy) < 40.0)
		vy = 0.0;
	if (vx == 0.0 && vy == 0.0)
		return;
	GdkFrameClock *clock = gtk_widget_get_frame_clock(GTK_WIDGET(self));
	gint64 now = clock ? gdk_frame_clock_get_frame_time(clock) :
			     g_get_monotonic_time();
	const double overshoot = 100.0, decel = 4.0, over_friction = 20.0;
	if (vx != 0.0 && priv->hadjustment) {
		double lower = gtk_adjustment_get_lower(priv->hadjustment);
		double upper = lower + sw_axis_max(priv->hadjustment);
		double pos = gtk_adjustment_get_value(priv->hadjustment);
		priv->kinetic_x = dtk_kinetic_scrolling_new(
			now, lower, upper, overshoot, decel, over_friction, pos, vx);
	}
	if (vy != 0.0 && priv->vadjustment) {
		double lower = gtk_adjustment_get_lower(priv->vadjustment);
		double upper = lower + sw_axis_max(priv->vadjustment);
		double pos = gtk_adjustment_get_value(priv->vadjustment);
		priv->kinetic_y = dtk_kinetic_scrolling_new(
			now, lower, upper, overshoot, decel, over_friction, pos, vy);
	}
	if (!priv->kinetic_x && !priv->kinetic_y)
		return;
	priv->kinetic_tick_id = gtk_widget_add_tick_callback(
		GTK_WIDGET(self), sw_kinetic_tick_cb, self, NULL);
}

static void sw_ensure_scroll_timeline(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (priv->scroll_timeline)
		return;
	priv->scroll_timeline = dtk_timeline_new(GTK_WIDGET(self));
	dtk_timeline_set_progress_func(priv->scroll_timeline, sw_scroll_anim_progress,
				       self);
	dtk_timeline_set_done_func(priv->scroll_timeline, sw_scroll_anim_done, self);
}

gboolean dtk_scrolled_window_scroll_by(GtkScrolledWindow *self, double dx, double dy,
				       gboolean smooth, double *remain_x, double *remain_y)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(self), FALSE);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (priv->kinetic_tick_id || priv->kinetic_x || priv->kinetic_y)
		dtk_scrolled_window_cancel_kinetic(self);
	double rem_x = dx, rem_y = dy;
	if (!isfinite(dx))
		dx = 0.0;
	if (!isfinite(dy))
		dy = 0.0;
	rem_x = dx;
	rem_y = dy;
	if (dx == 0.0 && dy == 0.0) {
		if (remain_x)
			*remain_x = 0.0;
		if (remain_y)
			*remain_y = 0.0;
		return FALSE;
	}
	GtkAdjustment *hadj = priv->hadjustment;
	GtkAdjustment *vadj = priv->vadjustment;
	double cur_x = hadj ? gtk_adjustment_get_value(hadj) : 0.0;
	double cur_y = vadj ? gtk_adjustment_get_value(vadj) : 0.0;
	double tgt_x = priv->scroll_anim_active ? priv->anim_target_x : cur_x;
	double tgt_y = priv->scroll_anim_active ? priv->anim_target_y : cur_y;
	double max_x = sw_axis_max(hadj);
	double max_y = sw_axis_max(vadj);
	double min_x = hadj ? gtk_adjustment_get_lower(hadj) : 0.0;
	double min_y = vadj ? gtk_adjustment_get_lower(vadj) : 0.0;
	double new_x = tgt_x, new_y = tgt_y;
	if (dx != 0.0 && hadj && max_x > 0.0) {
		new_x = tgt_x + dx;
		if (new_x < min_x)
			new_x = min_x;
		if (new_x > min_x + max_x)
			new_x = min_x + max_x;
		double used = new_x - tgt_x;
		rem_x = dx - used;
	} else if (dx != 0.0 && (!hadj || max_x <= 0.0 || tgt_x <= min_x || tgt_x >= min_x + max_x)) {
		rem_x = dx;
	}
	if (dy != 0.0 && vadj && max_y > 0.0) {
		new_y = tgt_y + dy;
		if (new_y < min_y)
			new_y = min_y;
		if (new_y > min_y + max_y)
			new_y = min_y + max_y;
		double used = new_y - tgt_y;
		rem_y = dy - used;
	} else if (dy != 0.0 && (!vadj || max_y <= 0.0 || tgt_y <= min_y || tgt_y >= min_y + max_y)) {
		rem_y = dy;
	}
	gboolean moved_x = fabs(new_x - tgt_x) > 0.001;
	gboolean moved_y = fabs(new_y - tgt_y) > 0.001;
	if (!moved_x && !moved_y) {
		if (remain_x)
			*remain_x = rem_x;
		if (remain_y)
			*remain_y = rem_y;
		return FALSE;
	}
	if (remain_x)
		*remain_x = moved_x ? rem_x : dx;
	if (remain_y)
		*remain_y = moved_y ? rem_y : dy;
	/* Keep the other axis target stable when only one axis moved. */
	if (!moved_x)
		new_x = cur_x;
	if (!moved_y)
		new_y = cur_y;
	if (smooth && dtk_animations_enabled()) {
		sw_ensure_scroll_timeline(self);
		priv->anim_start_x = cur_x;
		priv->anim_start_y = cur_y;
		priv->anim_target_x = new_x;
		priv->anim_target_y = new_y;
		if (!priv->scroll_anim_active) {
			/* Small immediate step keeps the response crisp while the
			 * timeline eases the rest (and makes single-event tests see
			 * movement immediately). */
			if (moved_x)
				priv->anim_start_x = cur_x + (new_x - cur_x) * 0.25;
			if (moved_y)
				priv->anim_start_y = cur_y + (new_y - cur_y) * 0.25;
			priv->scroll_anim_syncing = TRUE;
			if (hadj && moved_x)
				gtk_adjustment_set_value(hadj, priv->anim_start_x);
			if (vadj && moved_y)
				gtk_adjustment_set_value(vadj, priv->anim_start_y);
			priv->scroll_anim_syncing = FALSE;
		}
		priv->scroll_anim_active = TRUE;
		dtk_timeline_start(priv->scroll_timeline, 140, 0.0, 1.0,
				   dtk_ease_out_cubic);
		if (!dtk_timeline_is_active(priv->scroll_timeline)) {
			/* Animations disabled: jump directly. */
			priv->scroll_anim_syncing = TRUE;
			if (hadj && moved_x)
				gtk_adjustment_set_value(hadj, new_x);
			if (vadj && moved_y)
				gtk_adjustment_set_value(vadj, new_y);
			priv->scroll_anim_syncing = FALSE;
			priv->scroll_anim_active = FALSE;
		}
	} else {
		priv->scroll_anim_syncing = TRUE;
		if (hadj && moved_x)
			gtk_adjustment_set_value(hadj, new_x);
		if (vadj && moved_y)
			gtk_adjustment_set_value(vadj, new_y);
		priv->scroll_anim_syncing = FALSE;
		priv->anim_target_x = moved_x ? new_x : cur_x;
		priv->anim_target_y = moved_y ? new_y : cur_y;
	}
	return TRUE;
}

static void sw_apply_scroll(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (!priv->child || priv->content_w <= 0 || priv->content_h <= 0)
		return;
	if (priv->child_is_viewport)
		return; /* the viewport translates its own child */
	double hval = priv->hadjustment ? gtk_adjustment_get_value(priv->hadjustment) : 0.0;
	double vval = priv->vadjustment ? gtk_adjustment_get_value(priv->vadjustment) : 0.0;
	int sx = (int)llround(hval);
	int sy = (int)llround(vval);
	dtk_widget_layout_child(GTK_WIDGET(self), priv->child, -sx, -sy, priv->content_w,
				priv->content_h, -1);
}

static void sw_sync_viewport_from_sw(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (!priv->child_is_viewport || !priv->child || priv->syncing)
		return;
	GtkViewport *vp = GTK_VIEWPORT(priv->child);
	GtkAdjustment *vha = gtk_viewport_get_hadjustment(vp);
	GtkAdjustment *vva = gtk_viewport_get_vadjustment(vp);
	priv->syncing = TRUE;
	if (priv->hadjustment && vha && vha != priv->hadjustment)
		gtk_adjustment_set_value(vha, gtk_adjustment_get_value(priv->hadjustment));
	if (priv->vadjustment && vva && vva != priv->vadjustment)
		gtk_adjustment_set_value(vva, gtk_adjustment_get_value(priv->vadjustment));
	priv->syncing = FALSE;
}

static void on_vp_adjustment_value_changed(GtkAdjustment *adjustment, gpointer data)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(data);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (!priv->kinetic_syncing && priv->scroll_anim_active &&
	    !priv->scroll_anim_syncing && adjustment != priv->hadjustment &&
	    adjustment != priv->vadjustment)
		sw_scroll_anim_cancel(self);
	if (priv->in_layout || priv->syncing || !priv->child_is_viewport)
		return;
	GtkAdjustment *target = adjustment == priv->vp_hadjustment ? priv->hadjustment :
								       priv->vadjustment;
	if (!target || target == adjustment) {
		gtk_widget_queue_draw(GTK_WIDGET(self));
		return;
	}
	priv->syncing = TRUE;
	gtk_adjustment_set_value(target, gtk_adjustment_get_value(adjustment));
	priv->syncing = FALSE;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void sw_detach_viewport(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (priv->vp_hadjustment && priv->vp_h_handler) {
		g_signal_handler_disconnect(priv->vp_hadjustment, priv->vp_h_handler);
	}
	if (priv->vp_vadjustment && priv->vp_v_handler) {
		g_signal_handler_disconnect(priv->vp_vadjustment, priv->vp_v_handler);
	}
	priv->vp_h_handler = 0;
	priv->vp_v_handler = 0;
	priv->vp_hadjustment = NULL;
	priv->vp_vadjustment = NULL;
	priv->child_is_viewport = FALSE;
}

static void sw_attach_viewport(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	sw_detach_viewport(self);
	if (!priv->child || !GTK_IS_VIEWPORT(priv->child))
		return;
	GtkViewport *vp = GTK_VIEWPORT(priv->child);
	GtkAdjustment *ha = gtk_viewport_get_hadjustment(vp);
	GtkAdjustment *va = gtk_viewport_get_vadjustment(vp);
	priv->child_is_viewport = TRUE;
	priv->vp_hadjustment = ha;
	priv->vp_vadjustment = va;
	if (ha)
		priv->vp_h_handler = g_signal_connect(ha, "value-changed",
						     G_CALLBACK(on_vp_adjustment_value_changed),
						     self);
	if (va)
		priv->vp_v_handler = g_signal_connect(va, "value-changed",
						     G_CALLBACK(on_vp_adjustment_value_changed),
						     self);
}

static void on_sw_adjustment_value_changed(GtkAdjustment *adjustment, gpointer data)
{
	(void)adjustment;
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(data);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (!priv->kinetic_syncing) {
		if (priv->kinetic_tick_id || priv->kinetic_x || priv->kinetic_y)
			dtk_scrolled_window_cancel_kinetic(self);
		if (priv->scroll_anim_active && !priv->scroll_anim_syncing)
			sw_scroll_anim_cancel(self);
	}
	if (priv->in_layout || priv->syncing)
		return;
	if (priv->child_is_viewport) {
		sw_sync_viewport_from_sw(self);
		gtk_widget_queue_draw(GTK_WIDGET(self));
		return;
	}
	sw_apply_scroll(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void sw_configure_adjustment(GtkAdjustment *adj, double total, double page)
{
	if (!adj)
		return;
	if (total < 0.0)
		total = 0.0;
	if (page < 0.0)
		page = 0.0;
	double old_value = gtk_adjustment_get_value(adj);
	double step = gtk_adjustment_get_step_increment(adj);
	if (step <= 0.0)
		step = 24.0;
	double page_inc = round(page * 0.9);
	if (page_inc < 1.0)
		page_inc = 1.0;
	gtk_adjustment_configure(adj, old_value, 0.0, total, step, page_inc, page);
}

static void gtk_scrolled_window_measure(GtkWidget *widget, GtkOrientation orientation,
					int for_size, int *minimum, int *natural,
					int *minimum_baseline, int *natural_baseline)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(widget);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	int cmin = 0, cnat = 0;
	gboolean has_child = priv->child && gtk_widget_should_layout(priv->child);
	if (has_child) {
		int child_for = -1;
		if (orientation == GTK_ORIENTATION_VERTICAL && for_size >= 0 &&
		    priv->hpolicy == GTK_POLICY_NEVER)
			child_for = for_size;
		gtk_widget_measure(priv->child, orientation, child_for, &cmin, &cnat,
				   NULL, NULL);
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int min = priv->min_content_width;
		if (priv->hpolicy == GTK_POLICY_NEVER && cmin > min)
			min = cmin;
		int nat = priv->min_content_width;
		if (cnat > nat)
			nat = cnat;
		if (priv->hpolicy == GTK_POLICY_ALWAYS || priv->hpolicy == GTK_POLICY_NEVER ||
		    priv->hpolicy == GTK_POLICY_EXTERNAL) {
			/* natural follows content */
		}
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int min = priv->min_content_height;
		if (priv->vpolicy == GTK_POLICY_NEVER && cmin > min)
			min = cmin;
		int nat = priv->min_content_height;
		if (cnat > nat)
			nat = cnat;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_scrolled_window_size_allocate(GtkWidget *widget, int width, int height,
					      int baseline)
{
	(void)baseline;
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(widget);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (width < 0)
		width = 0;
	if (height < 0)
		height = 0;
	priv->viewport_w = width;
	priv->viewport_h = height;
	GtkWidget *child = priv->child;
	if (!child || !gtk_widget_should_layout(child)) {
		priv->content_w = width;
		priv->content_h = height;
		priv->in_layout = TRUE;
		sw_configure_adjustment(priv->hadjustment, width, width);
		sw_configure_adjustment(priv->vadjustment, height, height);
		priv->in_layout = FALSE;
		return;
	}
	if (priv->child_is_viewport) {
		GtkViewport *vp = GTK_VIEWPORT(child);
		/* The viewport owns scrolling; allocate it to the visible area and
		 * mirror its adjustment state into the scrolled window. */
		dtk_widget_layout_child(widget, child, 0, 0, width, height, -1);
		GtkAdjustment *vha = gtk_viewport_get_hadjustment(vp);
		GtkAdjustment *vva = gtk_viewport_get_vadjustment(vp);
		double page_w = vha ? gtk_adjustment_get_page_size(vha) : width;
		double upper_w = vha ? gtk_adjustment_get_upper(vha) : width;
		double page_h = vva ? gtk_adjustment_get_page_size(vva) : height;
		double upper_h = vva ? gtk_adjustment_get_upper(vva) : height;
		priv->viewport_w = (int)llround(page_w);
		priv->viewport_h = (int)llround(page_h);
		priv->content_w = (int)llround(upper_w);
		priv->content_h = (int)llround(upper_h);
		priv->in_layout = TRUE;
		priv->syncing = TRUE;
		double sw_hval = priv->hadjustment ? gtk_adjustment_get_value(priv->hadjustment) : 0.0;
		double sw_vval = priv->vadjustment ? gtk_adjustment_get_value(priv->vadjustment) : 0.0;
		double vp_hval = vha ? gtk_adjustment_get_value(vha) : 0.0;
		double vp_vval = vva ? gtk_adjustment_get_value(vva) : 0.0;
		double hval = sw_hval != 0.0 ? sw_hval : vp_hval;
		double vval = sw_vval != 0.0 ? sw_vval : vp_vval;
		if (priv->hadjustment && vha && priv->hadjustment != vha) {
			gtk_adjustment_configure(priv->hadjustment, hval,
						 gtk_adjustment_get_lower(vha), upper_w,
						 gtk_adjustment_get_step_increment(vha),
						 gtk_adjustment_get_page_increment(vha),
						 gtk_adjustment_get_page_size(vha));
		}
		if (priv->vadjustment && vva && priv->vadjustment != vva) {
			gtk_adjustment_configure(priv->vadjustment, vval,
						 gtk_adjustment_get_lower(vva), upper_h,
						 gtk_adjustment_get_step_increment(vva),
						 gtk_adjustment_get_page_increment(vva),
						 gtk_adjustment_get_page_size(vva));
		}
		priv->syncing = FALSE;
		priv->in_layout = FALSE;
		/* Make sure a value set on the scrolled window before/without
		 * viewport layout is propagated back to the viewport. */
		if (hval != vp_hval && vha)
			gtk_adjustment_set_value(vha, hval);
		if (vval != vp_vval && vva)
			gtk_adjustment_set_value(vva, vval);
		gtk_widget_queue_draw(widget);
		return;
	}
	int cmin_w = 0, cnat_w = 0, cmin_h = 0, cnat_h = 0;
	gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, -1, &cmin_w, &cnat_w, NULL, NULL);
	int content_w = width > cmin_w ? width : cmin_w;
	/* Height-for-width: wrapped content height depends on the width the
	 * child is actually allocated. */
	gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, content_w, &cmin_h, &cnat_h,
			   NULL, NULL);
	int content_h = height > cmin_h ? height : cmin_h;
	if (content_w < 0)
		content_w = 0;
	if (content_h < 0)
		content_h = 0;
	priv->content_w = content_w;
	priv->content_h = content_h;
	priv->in_layout = TRUE;
	sw_configure_adjustment(priv->hadjustment, (double)content_w, (double)width);
	sw_configure_adjustment(priv->vadjustment, (double)content_h, (double)height);
	priv->in_layout = FALSE;
	sw_apply_scroll(self);
	gtk_widget_queue_draw(widget);
}

static void sw_paint_scrollbar(GtkWidget *widget, GtkSnapshot *snapshot, gboolean vertical,
			       GtkAdjustment *adj, int content, int viewport, int x, int y,
			       int bw, int bh)
{
	if (!adj || content <= 0 || viewport <= 0)
		return;
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	int thickness = 8;
	int margin = 2;
	double upper = gtk_adjustment_get_upper(adj);
	double page_size = gtk_adjustment_get_page_size(adj);
	double value = gtk_adjustment_get_value(adj);
	double scrollable = upper - page_size;
	if (scrollable <= 0.0) {
		if (!vertical) {
			/* horizontal: track full width, thumb full length */
		}
	}
	double fraction = scrollable > 0.0 ? (value / scrollable) : 0.0;
	if (fraction < 0.0)
		fraction = 0.0;
	if (fraction > 1.0)
		fraction = 1.0;
	guint32 track_color = style->button_disabled_bg;
	guint32 thumb_color = insensitive ? style->fg_disabled : style->accent;
	if (vertical) {
		int tx = x + bw - thickness - margin;
		int ty = y + margin;
		int tw = thickness;
		int th = bh - 2 * margin;
		if (th < 4)
			return;
		dtk_wx_draw_rounded(snapshot, (float)tx, (float)ty, (float)tw, (float)th,
				    (float)tw * 0.5f, track_color);
		double ratio = upper > 0.0 ? page_size / upper : 1.0;
		int thumb_h = (int)llround((double)th * ratio);
		if (thumb_h < 12)
			thumb_h = 12;
		if (thumb_h > th)
			thumb_h = th;
		int max_y = th - thumb_h;
		int thumb_y = ty + (int)llround((double)max_y * fraction);
		dtk_wx_draw_rounded(snapshot, (float)tx, (float)thumb_y, (float)tw,
				    (float)thumb_h, (float)tw * 0.5f, thumb_color);
	} else {
		int tx = x + margin;
		int ty = y + bh - thickness - margin;
		int tw = bw - 2 * margin;
		int th = thickness;
		if (tw < 4)
			return;
		dtk_wx_draw_rounded(snapshot, (float)tx, (float)ty, (float)tw, (float)th,
				    (float)th * 0.5f, track_color);
		double ratio = upper > 0.0 ? page_size / upper : 1.0;
		int thumb_w = (int)llround((double)tw * ratio);
		if (thumb_w < 12)
			thumb_w = 12;
		if (thumb_w > tw)
			thumb_w = tw;
		int max_x = tw - thumb_w;
		int thumb_x = tx + (int)llround((double)max_x * fraction);
		dtk_wx_draw_rounded(snapshot, (float)thumb_x, (float)ty, (float)thumb_w,
				    (float)th, (float)th * 0.5f, thumb_color);
	}
}

static void gtk_scrolled_window_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(widget);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	graphene_rect_t clip = GRAPHENE_RECT_INIT(0, 0, (float)w, (float)h);
	gtk_snapshot_push_clip(snapshot, &clip);
	dtk_widget_snapshot_children(widget, snapshot);
	gtk_snapshot_pop(snapshot);
	if (!priv->overlay_scrolling) {
		/* Viewport still spans the full allocation; thumbnails are drawn
		 * overlaid in both modes (layout reserving scrollbar space is not
		 * implemented). */
	}
	gboolean show_h = priv->hpolicy == GTK_POLICY_ALWAYS ||
			  (priv->hpolicy == GTK_POLICY_AUTOMATIC &&
			   priv->content_w > priv->viewport_w);
	gboolean show_v = priv->vpolicy == GTK_POLICY_ALWAYS ||
			  (priv->vpolicy == GTK_POLICY_AUTOMATIC &&
			   priv->content_h > priv->viewport_h);
	if (priv->hpolicy == GTK_POLICY_NEVER || priv->hpolicy == GTK_POLICY_EXTERNAL)
		show_h = FALSE;
	if (priv->vpolicy == GTK_POLICY_NEVER || priv->vpolicy == GTK_POLICY_EXTERNAL)
		show_v = FALSE;
	/* Overlay scrollbars are transient indicators in GTK4: they stay hidden
	 * until the pointer enters the scrolled window or the user scrolls. */
	if (priv->overlay_scrolling) {
		GtkStateFlags sw_state = gtk_widget_get_state_flags(widget);
		if (!(sw_state & (GTK_STATE_FLAG_PRELIGHT | GTK_STATE_FLAG_ACTIVE))) {
			show_h = FALSE;
			show_v = FALSE;
		}
	}
	if (show_h)
		sw_paint_scrollbar(widget, snapshot, FALSE, priv->hadjustment, priv->content_w,
				   priv->viewport_w, 0, 0, w, h);
	if (show_v)
		sw_paint_scrollbar(widget, snapshot, TRUE, priv->vadjustment, priv->content_h,
				   priv->viewport_h, 0, 0, w, h);
}

static gboolean gtk_scrolled_window_key_handler(GtkWidget *widget, GdkEvent *event,
						gpointer data)
{
	(void)data;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(widget);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (modifiers & GDK_ALT_MASK)
		return FALSE;
	gboolean ctrl = (modifiers & GDK_CONTROL_MASK) != 0;
	if ((modifiers & ~(GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_LOCK_MASK)) != 0)
		return FALSE;
	GtkAdjustment *adj = NULL;
	enum { SCROLL_STEP, SCROLL_PAGE, SCROLL_START, SCROLL_END } mode = SCROLL_STEP;
	int dir = 1;
	gboolean horizontal = FALSE;
	if (keyval == GDK_KEY_Page_Up || keyval == GDK_KEY_KP_Page_Up) {
		mode = SCROLL_PAGE;
		dir = -1;
		horizontal = ctrl;
	} else if (keyval == GDK_KEY_Page_Down || keyval == GDK_KEY_KP_Page_Down) {
		mode = SCROLL_PAGE;
		dir = 1;
		horizontal = ctrl;
	} else if (keyval == GDK_KEY_Home || keyval == GDK_KEY_KP_Home) {
		mode = SCROLL_START;
		horizontal = ctrl;
	} else if (keyval == GDK_KEY_End || keyval == GDK_KEY_KP_End) {
		mode = SCROLL_END;
		horizontal = ctrl;
	} else if (ctrl && (keyval == GDK_KEY_Left || keyval == GDK_KEY_KP_Left)) {
		horizontal = TRUE;
		dir = -1;
	} else if (ctrl && (keyval == GDK_KEY_Right || keyval == GDK_KEY_KP_Right)) {
		horizontal = TRUE;
		dir = 1;
	} else if (ctrl && (keyval == GDK_KEY_Up || keyval == GDK_KEY_KP_Up)) {
		dir = -1;
	} else if (ctrl && (keyval == GDK_KEY_Down || keyval == GDK_KEY_KP_Down)) {
		dir = 1;
	} else {
		return FALSE;
	}
	adj = horizontal ? priv->hadjustment : priv->vadjustment;
	if (!adj)
		return FALSE;
	if (horizontal && priv->hpolicy == GTK_POLICY_NEVER)
		return FALSE;
	if (!horizontal && priv->vpolicy == GTK_POLICY_NEVER)
		return FALSE;
	double lower = gtk_adjustment_get_lower(adj);
	double upper = gtk_adjustment_get_upper(adj);
	double page = gtk_adjustment_get_page_size(adj);
	double max_value = upper - page;
	if (max_value < lower)
		max_value = lower;
	double value = gtk_adjustment_get_value(adj);
	double new_value = value;
	if (mode == SCROLL_STEP) {
		double step = gtk_adjustment_get_step_increment(adj);
		if (step <= 0.0)
			step = 24.0;
		new_value = value + dir * step;
	} else if (mode == SCROLL_PAGE) {
		double inc = gtk_adjustment_get_page_increment(adj);
		if (inc <= 0.0)
			inc = page > 0.0 ? page : 48.0;
		new_value = value + dir * inc;
	} else if (mode == SCROLL_START) {
		new_value = lower;
	} else {
		new_value = max_value;
	}
	if (new_value < lower)
		new_value = lower;
	if (new_value > max_value)
		new_value = max_value;
	gtk_adjustment_set_value(adj, new_value);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void gtk_scrolled_window_set_child(GtkScrolledWindow *scrolled_window, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	GtkScrolledWindowPrivate *priv = sw_priv(scrolled_window);
	if (priv->child == child)
		return;
	sw_detach_viewport(scrolled_window);
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(old);
	}
	if (child) {
		gtk_widget_set_parent(child, GTK_WIDGET(scrolled_window));
		priv->child = child;
		sw_attach_viewport(scrolled_window);
	}
	g_object_notify_by_pspec(G_OBJECT(scrolled_window), scrolled_props[PROP_SCROLLED_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(scrolled_window));
	gtk_widget_queue_draw(GTK_WIDGET(scrolled_window));
}

GtkWidget *gtk_scrolled_window_get_child(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), NULL);
	return sw_priv(scrolled_window)->child;
}

static void sw_set_adjustment(GtkScrolledWindow *self, gboolean horizontal,
			      GtkAdjustment *adjustment)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	GtkAdjustment **slot = horizontal ? &priv->hadjustment : &priv->vadjustment;
	gulong *handler = horizontal ? &priv->h_handler : &priv->v_handler;
	guint prop_id = horizontal ? PROP_SCROLLED_HADJUSTMENT : PROP_SCROLLED_VADJUSTMENT;
	gboolean created = FALSE;
	if (!adjustment) {
		adjustment = gtk_adjustment_new(0, 0, 0, 24, 48, 0);
		created = TRUE;
	}
	if (*slot == adjustment) {
		if (created)
			g_object_unref(adjustment);
		return;
	}
	if (*slot) {
		if (*handler)
			g_signal_handler_disconnect(*slot, *handler);
		g_object_unref(*slot);
	}
	*slot = g_object_ref(adjustment);
	if (created)
		g_object_unref(adjustment);
	*handler = g_signal_connect(adjustment, "value-changed",
				    G_CALLBACK(on_sw_adjustment_value_changed), self);
	g_object_notify_by_pspec(G_OBJECT(self), scrolled_props[prop_id]);
	priv->in_layout = FALSE;
	if (priv->child_is_viewport)
		sw_sync_viewport_from_sw(self);
	else
		sw_apply_scroll(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

void gtk_scrolled_window_set_hadjustment(GtkScrolledWindow *scrolled_window,
					 GtkAdjustment *hadjustment)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	sw_set_adjustment(scrolled_window, TRUE, hadjustment);
}

void gtk_scrolled_window_set_vadjustment(GtkScrolledWindow *scrolled_window,
					 GtkAdjustment *vadjustment)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	sw_set_adjustment(scrolled_window, FALSE, vadjustment);
}

GtkAdjustment *gtk_scrolled_window_get_hadjustment(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), NULL);
	return sw_priv(scrolled_window)->hadjustment;
}

GtkAdjustment *gtk_scrolled_window_get_vadjustment(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), NULL);
	return sw_priv(scrolled_window)->vadjustment;
}

static void sw_set_policy_internal(GtkScrolledWindow *self, GtkPolicyType hpolicy,
				   GtkPolicyType vpolicy)
{
	if (hpolicy < GTK_POLICY_ALWAYS || hpolicy > GTK_POLICY_EXTERNAL)
		hpolicy = GTK_POLICY_AUTOMATIC;
	if (vpolicy < GTK_POLICY_ALWAYS || vpolicy > GTK_POLICY_EXTERNAL)
		vpolicy = GTK_POLICY_AUTOMATIC;
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	gboolean changed = FALSE;
	if (priv->hpolicy != hpolicy) {
		priv->hpolicy = hpolicy;
		g_object_notify_by_pspec(G_OBJECT(self), scrolled_props[PROP_SCROLLED_HPOLICY]);
		changed = TRUE;
	}
	if (priv->vpolicy != vpolicy) {
		priv->vpolicy = vpolicy;
		g_object_notify_by_pspec(G_OBJECT(self), scrolled_props[PROP_SCROLLED_VPOLICY]);
		changed = TRUE;
	}
	if (changed) {
		gtk_widget_queue_resize(GTK_WIDGET(self));
		gtk_widget_queue_draw(GTK_WIDGET(self));
	}
}

void gtk_scrolled_window_set_policy(GtkScrolledWindow *scrolled_window,
				    GtkPolicyType hscrollbar_policy,
				    GtkPolicyType vscrollbar_policy)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	sw_set_policy_internal(scrolled_window, hscrollbar_policy, vscrollbar_policy);
}

void gtk_scrolled_window_get_policy(GtkScrolledWindow *scrolled_window,
				    GtkPolicyType *hscrollbar_policy,
				    GtkPolicyType *vscrollbar_policy)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	GtkScrolledWindowPrivate *priv = sw_priv(scrolled_window);
	if (hscrollbar_policy)
		*hscrollbar_policy = priv->hpolicy;
	if (vscrollbar_policy)
		*vscrollbar_policy = priv->vpolicy;
}

void gtk_scrolled_window_set_min_content_width(GtkScrolledWindow *scrolled_window, int width)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	if (width < 0)
		width = 0;
	GtkScrolledWindowPrivate *priv = sw_priv(scrolled_window);
	if (priv->min_content_width == width)
		return;
	priv->min_content_width = width;
	g_object_notify_by_pspec(G_OBJECT(scrolled_window),
				 scrolled_props[PROP_SCROLLED_MIN_CONTENT_WIDTH]);
	gtk_widget_queue_resize(GTK_WIDGET(scrolled_window));
}

int gtk_scrolled_window_get_min_content_width(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), 0);
	return sw_priv(scrolled_window)->min_content_width;
}

void gtk_scrolled_window_set_min_content_height(GtkScrolledWindow *scrolled_window, int height)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	if (height < 0)
		height = 0;
	GtkScrolledWindowPrivate *priv = sw_priv(scrolled_window);
	if (priv->min_content_height == height)
		return;
	priv->min_content_height = height;
	g_object_notify_by_pspec(G_OBJECT(scrolled_window),
				 scrolled_props[PROP_SCROLLED_MIN_CONTENT_HEIGHT]);
	gtk_widget_queue_resize(GTK_WIDGET(scrolled_window));
}

int gtk_scrolled_window_get_min_content_height(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), 0);
	return sw_priv(scrolled_window)->min_content_height;
}

void gtk_scrolled_window_set_overlay_scrolling(GtkScrolledWindow *scrolled_window,
					       gboolean overlay_scrolling)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	GtkScrolledWindowPrivate *priv = sw_priv(scrolled_window);
	gboolean v = overlay_scrolling != FALSE;
	if (priv->overlay_scrolling == v)
		return;
	priv->overlay_scrolling = v;
	g_object_notify_by_pspec(G_OBJECT(scrolled_window),
				 scrolled_props[PROP_SCROLLED_OVERLAY_SCROLLING]);
	gtk_widget_queue_resize(GTK_WIDGET(scrolled_window));
}

gboolean gtk_scrolled_window_get_overlay_scrolling(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), TRUE);
	return sw_priv(scrolled_window)->overlay_scrolling;
}

/* ------------------------------------------------------------------ */
/* Properties / lifecycle                                              */
/* ------------------------------------------------------------------ */

static void gtk_scrolled_window_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(object);
	switch (prop_id) {
	case PROP_SCROLLED_CHILD:
		gtk_scrolled_window_set_child(self, g_value_get_object(value));
		break;
	case PROP_SCROLLED_HADJUSTMENT:
		gtk_scrolled_window_set_hadjustment(self, g_value_get_object(value));
		break;
	case PROP_SCROLLED_VADJUSTMENT:
		gtk_scrolled_window_set_vadjustment(self, g_value_get_object(value));
		break;
	case PROP_SCROLLED_HPOLICY:
		sw_set_policy_internal(self, (GtkPolicyType)g_value_get_int(value),
				       sw_priv(self)->vpolicy);
		break;
	case PROP_SCROLLED_VPOLICY:
		sw_set_policy_internal(self, sw_priv(self)->hpolicy,
				       (GtkPolicyType)g_value_get_int(value));
		break;
	case PROP_SCROLLED_MIN_CONTENT_WIDTH:
		gtk_scrolled_window_set_min_content_width(self, g_value_get_int(value));
		break;
	case PROP_SCROLLED_MIN_CONTENT_HEIGHT:
		gtk_scrolled_window_set_min_content_height(self, g_value_get_int(value));
		break;
	case PROP_SCROLLED_OVERLAY_SCROLLING:
		gtk_scrolled_window_set_overlay_scrolling(self, g_value_get_boolean(value));
		break;
	case PROP_SCROLLED_MAX_CONTENT_HEIGHT:
		gtk_scrolled_window_set_max_content_height(self, g_value_get_int(value));
		break;
	case PROP_SCROLLED_PROPAGATE_NATURAL_HEIGHT:
	case PROP_SCROLLED_PROPAGATE_NATURAL_WIDTH:
		gtk_scrolled_window_set_propagate_natural_height(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_scrolled_window_parent_class)->set_property(object, prop_id,
									       value, pspec);
		break;
	}
}

static void gtk_scrolled_window_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(object);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	switch (prop_id) {
	case PROP_SCROLLED_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PROP_SCROLLED_HADJUSTMENT:
		g_value_set_object(value, priv->hadjustment);
		break;
	case PROP_SCROLLED_VADJUSTMENT:
		g_value_set_object(value, priv->vadjustment);
		break;
	case PROP_SCROLLED_HPOLICY:
		g_value_set_int(value, (int)priv->hpolicy);
		break;
	case PROP_SCROLLED_VPOLICY:
		g_value_set_int(value, (int)priv->vpolicy);
		break;
	case PROP_SCROLLED_MIN_CONTENT_WIDTH:
		g_value_set_int(value, priv->min_content_width);
		break;
	case PROP_SCROLLED_MIN_CONTENT_HEIGHT:
		g_value_set_int(value, priv->min_content_height);
		break;
	case PROP_SCROLLED_OVERLAY_SCROLLING:
		g_value_set_boolean(value, priv->overlay_scrolling);
		break;
	case PROP_SCROLLED_MAX_CONTENT_HEIGHT:
		g_value_set_int(value, priv->max_content_height);
		break;
	case PROP_SCROLLED_PROPAGATE_NATURAL_HEIGHT:
	case PROP_SCROLLED_PROPAGATE_NATURAL_WIDTH:
		g_value_set_boolean(value, priv->propagate_natural_height);
		break;
	default:
		G_OBJECT_CLASS(gtk_scrolled_window_parent_class)->get_property(object, prop_id,
									       value, pspec);
		break;
	}
}

static void gtk_scrolled_window_dispose(GObject *object)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(object);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	dtk_scrolled_window_cancel_kinetic(self);
	if (priv->scroll_timeline) {
		dtk_timeline_free(priv->scroll_timeline);
		priv->scroll_timeline = NULL;
	}
	priv->scroll_anim_active = FALSE;
	sw_detach_viewport(self);
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_scrolled_window_parent_class)->dispose(object);
}

static void gtk_scrolled_window_finalize(GObject *object)
{
	GtkScrolledWindowPrivate *priv = sw_priv(GTK_SCROLLED_WINDOW(object));
	if (priv->hadjustment) {
		if (priv->h_handler)
			g_signal_handler_disconnect(priv->hadjustment, priv->h_handler);
		priv->h_handler = 0;
		g_object_unref(priv->hadjustment);
		priv->hadjustment = NULL;
	}
	if (priv->vadjustment) {
		if (priv->v_handler)
			g_signal_handler_disconnect(priv->vadjustment, priv->v_handler);
		priv->v_handler = 0;
		g_object_unref(priv->vadjustment);
		priv->vadjustment = NULL;
	}
	G_OBJECT_CLASS(gtk_scrolled_window_parent_class)->finalize(object);
}

static void gtk_scrolled_window_compute_expand(GtkWidget *widget, gboolean *hexpand,
					       gboolean *vexpand)
{
	GtkScrolledWindow *self = GTK_SCROLLED_WINDOW(widget);
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	if (priv->child) {
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void gtk_scrolled_window_class_init(GtkScrolledWindowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_scrolled_window_set_property;
	object_class->get_property = gtk_scrolled_window_get_property;
	object_class->dispose = gtk_scrolled_window_dispose;
	object_class->finalize = gtk_scrolled_window_finalize;
	widget_class->measure = gtk_scrolled_window_measure;
	widget_class->size_allocate = gtk_scrolled_window_size_allocate;
	widget_class->snapshot = gtk_scrolled_window_snapshot;
	widget_class->compute_expand = gtk_scrolled_window_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "scrolledwindow");

	scrolled_props[PROP_SCROLLED_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_HADJUSTMENT] =
		g_param_spec_object("hadjustment", "H adjustment", "Horizontal adjustment",
				    GTK_TYPE_ADJUSTMENT, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_VADJUSTMENT] =
		g_param_spec_object("vadjustment", "V adjustment", "Vertical adjustment",
				    GTK_TYPE_ADJUSTMENT, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_HPOLICY] =
		g_param_spec_int("hscrollbar-policy", "H scrollbar policy",
				 "Horizontal scrollbar policy", GTK_POLICY_ALWAYS,
				 GTK_POLICY_EXTERNAL, GTK_POLICY_AUTOMATIC, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_VPOLICY] =
		g_param_spec_int("vscrollbar-policy", "V scrollbar policy",
				 "Vertical scrollbar policy", GTK_POLICY_ALWAYS,
				 GTK_POLICY_EXTERNAL, GTK_POLICY_AUTOMATIC, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_MIN_CONTENT_WIDTH] =
		g_param_spec_int("min-content-width", "Min content width",
				 "Minimum content width", 0, 100000, 0, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_MIN_CONTENT_HEIGHT] =
		g_param_spec_int("min-content-height", "Min content height",
				 "Minimum content height", 0, 100000, 0, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_OVERLAY_SCROLLING] =
		g_param_spec_boolean("overlay-scrolling", "Overlay scrolling",
				     "Overlay scrollbars on the content", TRUE,
				     G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_MAX_CONTENT_HEIGHT] =
		g_param_spec_int("max-content-height", "Max content height",
				 "Maximum content height", -1, 100000, -1, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_PROPAGATE_NATURAL_HEIGHT] =
		g_param_spec_boolean("propagate-natural-height", "Propagate natural height",
				     "Propagate natural height", FALSE, G_PARAM_READWRITE);
	scrolled_props[PROP_SCROLLED_PROPAGATE_NATURAL_WIDTH] =
		g_param_spec_boolean("propagate-natural-width", "Propagate natural width",
				     "Propagate natural width", FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SCROLLED_PROPS, scrolled_props);
}

static void gtk_scrolled_window_init(GtkScrolledWindow *self)
{
	GtkScrolledWindowPrivate *priv = sw_priv(self);
	priv->child = NULL;
	priv->hpolicy = GTK_POLICY_AUTOMATIC;
	priv->vpolicy = GTK_POLICY_AUTOMATIC;
	priv->min_content_width = 0;
	priv->min_content_height = 0;
	priv->max_content_height = -1;
	priv->propagate_natural_height = FALSE;
	priv->overlay_scrolling = TRUE;
	priv->content_w = 0;
	priv->content_h = 0;
	priv->viewport_w = 0;
	priv->viewport_h = 0;
	priv->in_layout = FALSE;
	priv->child_is_viewport = FALSE;
	priv->vp_hadjustment = NULL;
	priv->vp_vadjustment = NULL;
	priv->vp_h_handler = 0;
	priv->vp_v_handler = 0;
	priv->syncing = FALSE;
	priv->scroll_timeline = NULL;
	priv->scroll_anim_active = FALSE;
	priv->scroll_anim_syncing = FALSE;
	priv->anim_start_x = priv->anim_start_y = 0.0;
	priv->anim_target_x = priv->anim_target_y = 0.0;
	priv->kinetic_x = NULL;
	priv->kinetic_y = NULL;
	priv->kinetic_tick_id = 0;
	priv->kinetic_syncing = FALSE;
	/* Pre-create internal adjustments; properties may replace them. */
	sw_set_adjustment(self, TRUE, NULL);
	sw_set_adjustment(self, FALSE, NULL);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_scrolled_window_key_handler, NULL);
}

GtkWidget *gtk_scrolled_window_new(void)
{
	return g_object_new(GTK_TYPE_SCROLLED_WINDOW, NULL);
}

void gtk_scrolled_window_set_max_content_height(GtkScrolledWindow *scrolled_window, int height)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window));
	GtkScrolledWindowPrivate *priv = sw_priv(scrolled_window);
	if (priv->max_content_height == height)
		return;
	priv->max_content_height = height;
	gtk_widget_queue_resize(GTK_WIDGET(scrolled_window));
}

int gtk_scrolled_window_get_max_content_height(GtkScrolledWindow *scrolled_window)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(scrolled_window), -1);
	return sw_priv(scrolled_window)->max_content_height;
}

void gtk_scrolled_window_set_propagate_natural_height(GtkScrolledWindow *window_,
						      gboolean propagate)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(window_));
	GtkScrolledWindowPrivate *priv = sw_priv(window_);
	if (priv->propagate_natural_height == (propagate != FALSE))
		return;
	priv->propagate_natural_height = propagate != FALSE;
	gtk_widget_queue_resize(GTK_WIDGET(window_));
}

gboolean gtk_scrolled_window_get_propagate_natural_height(GtkScrolledWindow *window_)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(window_), FALSE);
	return sw_priv(window_)->propagate_natural_height;
}
