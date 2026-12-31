/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkRange — base slider/range widget with an attached GtkAdjustment.
 * Provides track/fill/thumb painting, pointer dragging, keyboard stepping
 * (arrows / PageUp/Down / Home/End) and the ::value-changed signal.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-range-private.h"

#include <float.h>
#include <math.h>

typedef enum {
	PROP_RANGE_0 = 900,
	PROP_RANGE_ORIENTATION,
	PROP_RANGE_ADJUSTMENT,
	PROP_RANGE_INVERTED,
	PROP_RANGE_FILL_LEVEL,
	PROP_RANGE_SHOW_FILL_LEVEL,
	PROP_RANGE_RESTRICT_TO_FILL_LEVEL,
	PROP_RANGE_ROUND_DIGITS,
	N_RANGE_PROPS
} RangeProp;

enum {
	SIG_RANGE_VALUE_CHANGED,
	SIG_RANGE_ADJUST_BOUNDS,
	N_RANGE_SIGNALS
};

static GParamSpec *range_props[N_RANGE_PROPS];
static guint range_signals[N_RANGE_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkRange, gtk_range, GTK_TYPE_WIDGET)

static gboolean range_visual_fraction(GtkRange *range, double *out)
{
	GtkRangePrivate *priv = dtk_range_priv(range);
	GtkAdjustment *adj = priv->adjustment;
	if (!adj) {
		*out = 0.0;
		return FALSE;
	}
	double lower = gtk_adjustment_get_lower(adj);
	double upper = gtk_adjustment_get_upper(adj);
	double value = gtk_adjustment_get_value(adj);
	double frac = 0.0;
	if (upper > lower)
		frac = (value - lower) / (upper - lower);
	if (frac < 0.0)
		frac = 0.0;
	if (frac > 1.0)
		frac = 1.0;
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	double visual;
	if (horizontal)
		visual = priv->inverted ? 1.0 - frac : frac;
	else
		visual = priv->inverted ? frac : 1.0 - frac;
	*out = visual;
	return TRUE;
}

static void range_geometry(GtkWidget *widget, float *tx, float *ty, float *tw, float *th,
			   float *thumb_radius)
{
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	float r = 10.0f;
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	float inner_w = w - (float)(pl + pr);
	float inner_h = h - (float)(pt + pb);
	if (inner_w < 1.0f)
		inner_w = 1.0f;
	if (inner_h < 1.0f)
		inner_h = 1.0f;
	if (horizontal) {
		*tx = (float)pl;
		*tw = inner_w;
		*th = 4.0f;
		*ty = (float)pt + inner_h * 0.5f - *th * 0.5f;
	} else {
		*ty = (float)pt;
		*th = inner_h;
		*tw = 4.0f;
		*tx = (float)pl + inner_w * 0.5f - *tw * 0.5f;
	}
	if (thumb_radius)
		*thumb_radius = r;
}

static float range_thumb_center(GtkWidget *widget, gboolean horizontal, float tx, float ty,
				float tw, float th, double visual)
{
	(void)widget;
	if (horizontal)
		return tx + (float)visual * tw;
	return ty + (float)visual * th;
}

void dtk_range_paint_slider(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state & GTK_STATE_FLAG_FOCUSED) != 0;
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 6.0f);
	float tx = 0, ty = 0, tw = 4, th = 4, r = 8;
	range_geometry(widget, &tx, &ty, &tw, &th, &r);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	double visual = 0.0;
	range_visual_fraction(range, &visual);
	guint32 trough = insensitive ?
				 dtk_style_token_color("dtk_button_disabled_border",
						       style->button_disabled_border) :
				 dtk_style_token_color("dtk_scale_trough_bg",
						       style->button_border);
	guint32 fill_color = insensitive ?
				     style->fg_disabled :
				     dtk_style_token_color("dtk_scale_fill", style->accent);
	float track_len = horizontal ? tw : th;
	float start = horizontal ? tx : ty;
	float center = range_thumb_center(widget, horizontal, tx, ty, tw, th, visual);
	/* Track trough. */
	dtk_wx_draw_rounded(snapshot, tx, ty, tw, th, 2.0f, trough);
	/* Optional fill-level fill. */
	double fill_visual = visual;
	if (priv->show_fill_level && priv->adjustment) {
		double lower = gtk_adjustment_get_lower(priv->adjustment);
		double upper = gtk_adjustment_get_upper(priv->adjustment);
		double frac = 0.0;
		if (upper > lower)
			frac = (priv->fill_level - lower) / (upper - lower);
		if (frac < 0.0)
			frac = 0.0;
		if (frac > 1.0)
			frac = 1.0;
		if (horizontal)
			fill_visual = priv->inverted ? 1.0 - frac : frac;
		else
			fill_visual = priv->inverted ? frac : 1.0 - frac;
	}
	float fill_pos = start + (float)fill_visual * track_len;
	if (horizontal) {
		float fx = tx;
		float fw = fill_pos - tx;
		if (priv->inverted) {
			fx = fill_pos;
			fw = tx + tw - fill_pos;
		}
		if (fw < 0.0f)
			fw = 0.0f;
		if (fw > 0.0f)
			dtk_wx_draw_rounded(snapshot, fx, ty, fw, th, 2.0f, fill_color);
	} else {
		float fy = ty;
		float fh = fill_pos - ty;
		if (priv->inverted) {
			fy = fill_pos;
			fh = ty + th - fill_pos;
		}
		if (fh < 0.0f)
			fh = 0.0f;
		if (fh > 0.0f)
			dtk_wx_draw_rounded(snapshot, tx, fy, tw, fh, 2.0f, fill_color);
	}
	/* Thumb. */
	float cx = horizontal ? center : tx + tw * 0.5f;
	float cy = horizontal ? ty + th * 0.5f : center;
	guint32 accent = dtk_style_token_color("dtk_accent_bg", style->accent);
	guint32 knob_border = insensitive ?
				      dtk_style_token_color("dtk_button_disabled_border",
							    style->button_disabled_border) :
				      dtk_style_token_color("dtk_scale_slider_border",
							    style->button_border);
	if (priv->dragging || focused)
		knob_border = accent;
	dtk_wx_draw_rounded(snapshot, cx - r, cy - r, r * 2.0f, r * 2.0f, r, knob_border);
	float inner_r = r - 1.0f;
	guint32 knob_fill = insensitive ?
				    dtk_style_token_color("dtk_button_disabled_bg",
							  style->button_disabled_bg) :
				    dtk_style_token_color("dtk_scale_slider_bg", style->fg);
	guint32 grad_top = dtk_style_token_color("dtk_button_grad_top", knob_fill);
	guint32 grad_bottom = dtk_style_token_color("dtk_button_grad_bottom", knob_fill);
	if (priv->dragging || focused)
		knob_fill = accent;
	if (!insensitive && !(priv->dragging || focused)) {
		GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(cx - inner_r, cy - inner_r,
							    inner_r * 2.0f, inner_r * 2.0f);
		clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
			(graphene_size_t)GRAPHENE_SIZE_INIT(inner_r, inner_r);
		gtk_snapshot_push_rounded_clip(snapshot, &clip);
		int ih = (int)lrintf(inner_r * 2.0f);
		for (int ry = 0; ry < ih; ry++) {
			float outer_y = 1.0f + (float)ry + 0.5f;
			float s = (2.0f * r - outer_y) / (2.0f * r);
			float t = s <= (2.0f / (2.0f * r)) ? 0.0f :
				  (s >= 1.0f ? 1.0f : (s - 2.0f / (2.0f * r)) /
							      (1.0f - 2.0f / (2.0f * r)));
			guint32 c = 0;
			for (int sh = 0; sh < 32; sh += 8) {
				int ca = (int)((grad_bottom >> sh) & 0xff);
				int cb = (int)((grad_top >> sh) & 0xff);
				int cv = (int)(ca + (cb - ca) * t + 0.5f);
				c |= ((guint32)cv) << sh;
			}
			GdkRGBA rgba = dtk_rgba_from_argb(c);
			gtk_snapshot_append_color(snapshot, &rgba,
						  &GRAPHENE_RECT_INIT(cx - inner_r,
								      cy - inner_r + (float)ry,
								      inner_r * 2.0f, 1.0f));
		}
		gtk_snapshot_pop(snapshot);
	} else {
		dtk_wx_draw_rounded(snapshot, cx - inner_r, cy - inner_r, inner_r * 2.0f,
				    inner_r * 2.0f, inner_r, knob_fill);
	}
}

static void gtk_range_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	(void)for_size;
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int extra_w = 0, extra_h = 0;
	dtk_wx_min_size(widget, 0, 0, &extra_w, &extra_h);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	int def_w = horizontal ? 120 : 24;
	int def_h = horizontal ? 24 : 120;
	int min_w = extra_w > 0 ? extra_w : def_w;
	int min_h = extra_h > 0 ? extra_h : def_h;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = min_w + pl + pr;
		*natural = min_w + pl + pr;
	} else {
		*minimum = min_h + pt + pb;
		*natural = min_h + pt + pb;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_range_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_range_paint_slider(widget, snapshot);
}

static void range_update_from_pointer(GtkRange *range, double x, double y)
{
	GtkRangePrivate *priv = dtk_range_priv(range);
	GtkAdjustment *adj = priv->adjustment;
	if (!adj)
		return;
	GtkWidget *widget = GTK_WIDGET(range);
	float tx = 0, ty = 0, tw = 4, th = 4;
	range_geometry(widget, &tx, &ty, &tw, &th, NULL);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	double t = horizontal ? ((x - (double)tx) / (double)tw) :
				((y - (double)ty) / (double)th);
	if (t < 0.0)
		t = 0.0;
	if (t > 1.0)
		t = 1.0;
	double frac = horizontal ? (priv->inverted ? 1.0 - t : t) :
				   (priv->inverted ? t : 1.0 - t);
	double lower = gtk_adjustment_get_lower(adj);
	double upper = gtk_adjustment_get_upper(adj);
	double page_size = gtk_adjustment_get_page_size(adj);
	double max_value = upper - page_size;
	if (max_value < lower)
		max_value = lower;
	double value = lower + frac * (max_value - lower);
	gtk_adjustment_set_value(adj, value);
}

static gboolean gtk_range_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	gtk_widget_grab_focus(widget);
	priv->dragging = TRUE;
	range_update_from_pointer(range, x, y);
	gtk_widget_queue_draw(widget);
	return TRUE;
}

static gboolean gtk_range_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	if (priv->dragging) {
		range_update_from_pointer(range, x, y);
		priv->dragging = FALSE;
		gtk_widget_queue_draw(widget);
	}
	return gtk_widget_contains(widget, x, y);
}

static void gtk_range_pointer_cancel(GtkWidget *widget)
{
	GtkRangePrivate *priv = dtk_range_priv(GTK_RANGE(widget));

	priv->dragging = FALSE;
	gtk_widget_queue_draw(widget);
}

static gboolean gtk_range_pointer_motion(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	if (priv->dragging) {
		range_update_from_pointer(range, x, y);
		gtk_widget_queue_draw(widget);
	}
	return TRUE;
}

static gboolean gtk_range_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	GtkRange *range = GTK_RANGE(widget);
	GtkRangePrivate *priv = dtk_range_priv(range);
	GtkAdjustment *adj = priv->adjustment;
	if (!adj)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	double value = gtk_adjustment_get_value(adj);
	double lower = gtk_adjustment_get_lower(adj);
	double upper = gtk_adjustment_get_upper(adj);
	double page_size = gtk_adjustment_get_page_size(adj);
	double max_value = upper - page_size;
	if (max_value < lower)
		max_value = lower;
	double step = gtk_adjustment_get_step_increment(adj);
	if (step <= 0.0)
		step = 1.0;
	double page = gtk_adjustment_get_page_increment(adj);
	if (page <= 0.0)
		page = step * 10.0;
	double new_value = value;
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	switch (keyval) {
	case GDK_KEY_Right:
	case GDK_KEY_Up:
		if (!horizontal && keyval == GDK_KEY_Right)
			return FALSE;
		if (horizontal && keyval == GDK_KEY_Up)
			return FALSE;
		new_value += priv->inverted ? -step : step;
		break;
	case GDK_KEY_Left:
	case GDK_KEY_Down:
		if (!horizontal && keyval == GDK_KEY_Left)
			return FALSE;
		if (horizontal && keyval == GDK_KEY_Down)
			return FALSE;
		new_value += priv->inverted ? step : -step;
		break;
	case GDK_KEY_Page_Up:
		new_value += priv->inverted ? -page : page;
		break;
	case GDK_KEY_Page_Down:
		new_value += priv->inverted ? page : -page;
		break;
	case GDK_KEY_Home:
		new_value = lower;
		break;
	case GDK_KEY_End:
		new_value = max_value;
		break;
	default:
		return FALSE;
	}
	if (new_value < lower)
		new_value = lower;
	if (new_value > max_value)
		new_value = max_value;
	gtk_adjustment_set_value(adj, new_value);
	return TRUE;
}

static void on_adjustment_value_changed(GtkAdjustment *adjustment, gpointer data)
{
	(void)adjustment;
	GtkRange *range = GTK_RANGE(data);
	g_signal_emit(range, range_signals[SIG_RANGE_VALUE_CHANGED], 0);
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void gtk_range_set_orientation_internal(GtkRange *range, GtkOrientation orientation)
{
	GtkRangePrivate *priv = dtk_range_priv(range);
	if (orientation != GTK_ORIENTATION_HORIZONTAL && orientation != GTK_ORIENTATION_VERTICAL)
		orientation = GTK_ORIENTATION_HORIZONTAL;
	if (priv->orientation == orientation)
		return;
	priv->orientation = orientation;
	g_object_notify_by_pspec(G_OBJECT(range), range_props[PROP_RANGE_ORIENTATION]);
	gtk_widget_queue_resize(GTK_WIDGET(range));
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

static void gtk_range_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkRange *range = GTK_RANGE(object);
	switch (prop_id) {
	case PROP_RANGE_ORIENTATION:
		gtk_range_set_orientation_internal(range,
						   (GtkOrientation)g_value_get_int(value));
		break;
	case PROP_RANGE_ADJUSTMENT:
		gtk_range_set_adjustment(range, g_value_get_object(value));
		break;
	case PROP_RANGE_INVERTED:
		gtk_range_set_inverted(range, g_value_get_boolean(value));
		break;
	case PROP_RANGE_FILL_LEVEL:
		gtk_range_set_fill_level(range, g_value_get_double(value));
		break;
	case PROP_RANGE_SHOW_FILL_LEVEL:
		gtk_range_set_show_fill_level(range, g_value_get_boolean(value));
		break;
	case PROP_RANGE_RESTRICT_TO_FILL_LEVEL:
		gtk_range_set_restrict_to_fill_level(range, g_value_get_boolean(value));
		break;
	case PROP_RANGE_ROUND_DIGITS:
		gtk_range_set_round_digits(range, g_value_get_int(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_range_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_range_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkRange *range = GTK_RANGE(object);
	GtkRangePrivate *priv = dtk_range_priv(range);
	switch (prop_id) {
	case PROP_RANGE_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	case PROP_RANGE_ADJUSTMENT:
		g_value_set_object(value, priv->adjustment);
		break;
	case PROP_RANGE_INVERTED:
		g_value_set_boolean(value, priv->inverted);
		break;
	case PROP_RANGE_FILL_LEVEL:
		g_value_set_double(value, priv->fill_level);
		break;
	case PROP_RANGE_SHOW_FILL_LEVEL:
		g_value_set_boolean(value, priv->show_fill_level);
		break;
	case PROP_RANGE_RESTRICT_TO_FILL_LEVEL:
		g_value_set_boolean(value, priv->restrict_to_fill_level);
		break;
	case PROP_RANGE_ROUND_DIGITS:
		g_value_set_int(value, priv->round_digits);
		break;
	default:
		G_OBJECT_CLASS(gtk_range_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void gtk_range_set_adjustment(GtkRange *range, GtkAdjustment *adjustment)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	gboolean created = FALSE;
	if (!adjustment) {
		adjustment = gtk_adjustment_new(0, 0, 0, 1, 10, 0);
		created = TRUE;
	}
	if (priv->adjustment == adjustment) {
		if (created)
			g_object_unref(adjustment);
		return;
	}
	if (priv->adjustment) {
		if (priv->value_changed_handler)
			g_signal_handler_disconnect(priv->adjustment,
						    priv->value_changed_handler);
		g_object_unref(priv->adjustment);
	}
	priv->adjustment = g_object_ref(adjustment);
	if (created)
		g_object_unref(adjustment);
	priv->value_changed_handler = g_signal_connect(adjustment, "value-changed",
						       G_CALLBACK(on_adjustment_value_changed),
						       range);
	g_object_notify_by_pspec(G_OBJECT(range), range_props[PROP_RANGE_ADJUSTMENT]);
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

GtkAdjustment *gtk_range_get_adjustment(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), NULL);
	GtkRangePrivate *priv = dtk_range_priv(range);
	if (!priv->adjustment) {
		priv->adjustment = gtk_adjustment_new(0, 0, 0, 1, 10, 0);
		priv->value_changed_handler =
			g_signal_connect(priv->adjustment, "value-changed",
					 G_CALLBACK(on_adjustment_value_changed), range);
	}
	return priv->adjustment;
}

void gtk_range_set_inverted(GtkRange *range, gboolean setting)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	gboolean v = setting != FALSE;
	if (priv->inverted == v)
		return;
	priv->inverted = v;
	g_object_notify_by_pspec(G_OBJECT(range), range_props[PROP_RANGE_INVERTED]);
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

gboolean gtk_range_get_inverted(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), FALSE);
	return dtk_range_priv(range)->inverted;
}

void gtk_range_set_flippable(GtkRange *range, gboolean flippable)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	dtk_range_priv(range)->flippable = flippable != FALSE;
}

gboolean gtk_range_get_flippable(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), FALSE);
	return dtk_range_priv(range)->flippable;
}

void gtk_range_set_slider_size_fixed(GtkRange *range, gboolean size_fixed)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	dtk_range_priv(range)->slider_size_fixed = size_fixed != FALSE;
}

gboolean gtk_range_get_slider_size_fixed(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), FALSE);
	return dtk_range_priv(range)->slider_size_fixed;
}

void gtk_range_get_range_rect(GtkRange *range, GdkRectangle *range_rect)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	g_return_if_fail(range_rect != NULL);
	float tx = 0, ty = 0, tw = 4, th = 4;
	range_geometry(GTK_WIDGET(range), &tx, &ty, &tw, &th, NULL);
	range_rect->x = (int)roundf(tx);
	range_rect->y = (int)roundf(ty);
	range_rect->width = (int)roundf(tw);
	range_rect->height = (int)roundf(th);
}

void gtk_range_get_slider_range(GtkRange *range, int *slider_start, int *slider_end)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	float tx = 0, ty = 0, tw = 4, th = 4, r = 8;
	range_geometry(GTK_WIDGET(range), &tx, &ty, &tw, &th, &r);
	double visual = 0.0;
	range_visual_fraction(range, &visual);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	float center = range_thumb_center(GTK_WIDGET(range), horizontal, tx, ty, tw, th,
					  visual);
	int start = (int)roundf(center - r);
	int end = (int)roundf(center + r);
	if (slider_start)
		*slider_start = start;
	if (slider_end)
		*slider_end = end;
}

void gtk_range_set_increments(GtkRange *range, double step, double page)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkAdjustment *adj = gtk_range_get_adjustment(range);
	gtk_adjustment_set_step_increment(adj, step);
	gtk_adjustment_set_page_increment(adj, page);
}

void gtk_range_set_range(GtkRange *range, double min, double max)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkAdjustment *adj = gtk_range_get_adjustment(range);
	if (max < min)
		max = min;
	gtk_adjustment_configure(adj, gtk_adjustment_get_value(adj), min, max,
				 gtk_adjustment_get_step_increment(adj),
				 gtk_adjustment_get_page_increment(adj),
				 gtk_adjustment_get_page_size(adj));
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

void gtk_range_set_value(GtkRange *range, double value)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkAdjustment *adj = gtk_range_get_adjustment(range);
	gtk_adjustment_set_value(adj, value);
}

double gtk_range_get_value(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), 0.0);
	GtkAdjustment *adj = gtk_range_get_adjustment(range);
	return gtk_adjustment_get_value(adj);
}

void gtk_range_set_show_fill_level(GtkRange *range, gboolean show_fill_level)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	gboolean v = show_fill_level != FALSE;
	if (priv->show_fill_level == v)
		return;
	priv->show_fill_level = v;
	g_object_notify_by_pspec(G_OBJECT(range), range_props[PROP_RANGE_SHOW_FILL_LEVEL]);
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

gboolean gtk_range_get_show_fill_level(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), FALSE);
	return dtk_range_priv(range)->show_fill_level;
}

void gtk_range_set_restrict_to_fill_level(GtkRange *range, gboolean restrict_to_fill_level)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	priv->restrict_to_fill_level = restrict_to_fill_level != FALSE;
	g_object_notify_by_pspec(G_OBJECT(range),
				 range_props[PROP_RANGE_RESTRICT_TO_FILL_LEVEL]);
}

gboolean gtk_range_get_restrict_to_fill_level(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), FALSE);
	return dtk_range_priv(range)->restrict_to_fill_level;
}

void gtk_range_set_fill_level(GtkRange *range, double fill_level)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	if (priv->fill_level == fill_level)
		return;
	priv->fill_level = fill_level;
	g_object_notify_by_pspec(G_OBJECT(range), range_props[PROP_RANGE_FILL_LEVEL]);
	gtk_widget_queue_draw(GTK_WIDGET(range));
}

double gtk_range_get_fill_level(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), 0.0);
	return dtk_range_priv(range)->fill_level;
}

void gtk_range_set_round_digits(GtkRange *range, int round_digits)
{
	g_return_if_fail(GTK_IS_RANGE(range));
	GtkRangePrivate *priv = dtk_range_priv(range);
	priv->round_digits = round_digits;
	g_object_notify_by_pspec(G_OBJECT(range), range_props[PROP_RANGE_ROUND_DIGITS]);
}

int gtk_range_get_round_digits(GtkRange *range)
{
	g_return_val_if_fail(GTK_IS_RANGE(range), -1);
	return dtk_range_priv(range)->round_digits;
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

static void gtk_range_finalize(GObject *object)
{
	GtkRange *range = GTK_RANGE(object);
	GtkRangePrivate *priv = dtk_range_priv(range);
	if (priv->adjustment) {
		if (priv->value_changed_handler)
			g_signal_handler_disconnect(priv->adjustment,
						    priv->value_changed_handler);
		priv->value_changed_handler = 0;
		g_object_unref(priv->adjustment);
		priv->adjustment = NULL;
	}
	G_OBJECT_CLASS(gtk_range_parent_class)->finalize(object);
}

static void gtk_range_class_init(GtkRangeClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_range_set_property;
	object_class->get_property = gtk_range_get_property;
	object_class->finalize = gtk_range_finalize;
	widget_class->measure = gtk_range_measure;
	widget_class->snapshot = gtk_range_snapshot;
	widget_class->pointer_press = gtk_range_pointer_press;
	widget_class->pointer_release = gtk_range_pointer_release;
	widget_class->pointer_motion = gtk_range_pointer_motion;
	widget_class->pointer_cancel = gtk_range_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "range");

	range_props[PROP_RANGE_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	range_props[PROP_RANGE_ADJUSTMENT] =
		g_param_spec_object("adjustment", "Adjustment", "Adjustment", GTK_TYPE_ADJUSTMENT,
				    G_PARAM_READWRITE);
	range_props[PROP_RANGE_INVERTED] =
		g_param_spec_boolean("inverted", "Inverted", "Invert the range direction",
				     FALSE, G_PARAM_READWRITE);
	range_props[PROP_RANGE_FILL_LEVEL] =
		g_param_spec_double("fill-level", "Fill level", "Fill level", -DBL_MAX,
				    DBL_MAX, 0.0, G_PARAM_READWRITE);
	range_props[PROP_RANGE_SHOW_FILL_LEVEL] =
		g_param_spec_boolean("show-fill-level", "Show fill level",
				     "Show the fill level", FALSE, G_PARAM_READWRITE);
	range_props[PROP_RANGE_RESTRICT_TO_FILL_LEVEL] =
		g_param_spec_boolean("restrict-to-fill-level", "Restrict to fill level",
				     "Restrict slider to fill level", TRUE,
				     G_PARAM_READWRITE);
	range_props[PROP_RANGE_ROUND_DIGITS] =
		g_param_spec_int("round-digits", "Round digits", "Round value digits", -1, 100, -1,
				 G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_RANGE_PROPS, range_props);

	range_signals[SIG_RANGE_VALUE_CHANGED] =
		g_signal_new("value-changed", GTK_TYPE_RANGE, G_SIGNAL_RUN_FIRST,
			     (guint)G_STRUCT_OFFSET(GtkRangeClass, value_changed), NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
	range_signals[SIG_RANGE_ADJUST_BOUNDS] =
		g_signal_new("adjust-bounds", GTK_TYPE_RANGE, G_SIGNAL_RUN_FIRST,
			     (guint)G_STRUCT_OFFSET(GtkRangeClass, adjust_bounds), NULL, NULL,
			     NULL, G_TYPE_NONE, 1, G_TYPE_DOUBLE);
}

static void gtk_range_init(GtkRange *self)
{
	GtkRangePrivate *priv = dtk_range_priv(self);
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
	priv->inverted = FALSE;
	priv->flippable = TRUE;
	priv->slider_size_fixed = FALSE;
	priv->fill_level = 0.0;
	priv->show_fill_level = FALSE;
	priv->restrict_to_fill_level = TRUE;
	priv->round_digits = -1;
	priv->dragging = FALSE;
	priv->adjustment = gtk_adjustment_new(0, 0, 0, 1, 10, 0);
	priv->value_changed_handler =
		g_signal_connect(priv->adjustment, "value-changed",
				 G_CALLBACK(on_adjustment_value_changed), self);
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_range_key_handler, NULL);
}
