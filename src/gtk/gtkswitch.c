/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSwitch — pill-shaped on/off switch drawn with CSS/accent colors.
 * Clicking or Space/Enter toggles the active state; the visual state follows
 * the "state" property (kept in sync with active on user toggles).
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"
#include "gtk-action-private.h"

struct _GtkSwitch {
	GtkWidget parent_instance;
};

typedef struct {
	gboolean active;
	gboolean state;
	DtkActionHelper *action_helper;
} GtkSwitchPrivate;

static void gtk_switch_actionable_iface_init(GtkActionableInterface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkSwitch, gtk_switch, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkSwitch)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE,
					      gtk_switch_actionable_iface_init))

typedef enum {
	PROP_SWITCH_0 = 800,
	PROP_SWITCH_ACTIVE,
	PROP_SWITCH_STATE,
	PROP_SWITCH_ACTION_NAME,
	PROP_SWITCH_ACTION_TARGET,
	N_SWITCH_PROPS
} SwitchProp;

static GParamSpec *switch_props[N_SWITCH_PROPS];

static GtkSwitchPrivate *switch_priv(GtkSwitch *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SWITCH);
}

static void switch_set_state_internal(GtkSwitch *self, gboolean state, gboolean notify)
{
	GtkSwitchPrivate *priv = switch_priv(self);
	state = state != FALSE;
	if (priv->state == state)
		return;
	priv->state = state;
	if (notify)
		g_object_notify_by_pspec(G_OBJECT(self), switch_props[PROP_SWITCH_STATE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

void gtk_switch_set_active(GtkSwitch *self, gboolean is_active)
{
	g_return_if_fail(GTK_IS_SWITCH(self));
	GtkSwitchPrivate *priv = switch_priv(self);
	gboolean active = is_active != FALSE;
	if (priv->active == active)
		return;
	priv->active = active;
	gtk_widget_set_state_flags(GTK_WIDGET(self), GTK_STATE_FLAG_CHECKED, !active);
	g_object_notify_by_pspec(G_OBJECT(self), switch_props[PROP_SWITCH_ACTIVE]);
	switch_set_state_internal(self, active, TRUE);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_switch_get_active(GtkSwitch *self)
{
	g_return_val_if_fail(GTK_IS_SWITCH(self), FALSE);
	return switch_priv(self)->active;
}

void gtk_switch_set_state(GtkSwitch *self, gboolean state)
{
	g_return_if_fail(GTK_IS_SWITCH(self));
	switch_set_state_internal(self, state, TRUE);
}

gboolean gtk_switch_get_state(GtkSwitch *self)
{
	g_return_val_if_fail(GTK_IS_SWITCH(self), FALSE);
	return switch_priv(self)->state;
}

static void gtk_switch_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	GtkSwitch *self = GTK_SWITCH(object);
	switch (prop_id) {
	case PROP_SWITCH_ACTIVE:
		gtk_switch_set_active(self, g_value_get_boolean(value));
		break;
	case PROP_SWITCH_STATE:
		gtk_switch_set_state(self, g_value_get_boolean(value));
		break;
	case PROP_SWITCH_ACTION_NAME:
		gtk_actionable_set_action_name(GTK_ACTIONABLE(self), g_value_get_string(value));
		break;
	case PROP_SWITCH_ACTION_TARGET:
		gtk_actionable_set_action_target_value(GTK_ACTIONABLE(self),
						       g_value_get_variant(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_switch_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_switch_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	GtkSwitch *self = GTK_SWITCH(object);
	GtkSwitchPrivate *priv = switch_priv(self);
	switch (prop_id) {
	case PROP_SWITCH_ACTIVE:
		g_value_set_boolean(value, priv->active);
		break;
	case PROP_SWITCH_STATE:
		g_value_set_boolean(value, priv->state);
		break;
	case PROP_SWITCH_ACTION_NAME:
		g_value_set_string(value, gtk_actionable_get_action_name(GTK_ACTIONABLE(self)));
		break;
	case PROP_SWITCH_ACTION_TARGET:
		g_value_set_variant(value, gtk_actionable_get_action_target_value(GTK_ACTIONABLE(self)));
		break;
	default:
		G_OBJECT_CLASS(gtk_switch_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_switch_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	(void)for_size;
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int min_w = 44, min_h = 24;
	dtk_wx_min_size(widget, 44, 24, &min_w, &min_h);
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

static void gtk_switch_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSwitch *self = GTK_SWITCH(widget);
	GtkSwitchPrivate *priv = switch_priv(self);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state_flags = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state_flags & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state_flags & GTK_STATE_FLAG_FOCUSED) != 0;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	float tx = (float)pl;
	float ty = (float)pt;
	float tw = w - (float)(pl + pr);
	float th = h - (float)(pt + pb);
	if (tw <= 0.0f || th <= 0.0f)
		return;
	/* Optional CSS background on the whole widget. */
	int bw = css ? css->border_width : 1;
	if (bw < 0)
		bw = 0;
	guint32 accent = dtk_style_token_color("dtk_accent_bg", style->accent);
	guint32 track_bg;
	guint32 track_border;
	if (insensitive) {
		track_bg = dtk_style_token_color("dtk_button_disabled_bg",
						 style->button_disabled_bg);
		track_border = dtk_style_token_color("dtk_button_disabled_border",
						     style->button_disabled_border);
	} else if (priv->state) {
		track_bg = accent;
		track_border = accent;
	} else {
		track_bg = dtk_style_token_color("dtk_switch_track_bg", style->button_bg);
		track_border = dtk_style_token_color("dtk_switch_track_border",
						     style->button_border);
	}
	if (css && css->background != 0)
		track_bg = css->background;
	if (css && css->border_color != 0 && bw > 0)
		track_border = css->border_color;
	if (focused && !insensitive)
		track_border = accent;
	float radius = th * 0.5f;
	if (css && css->radius > 0.0f && css->radius < radius)
		radius = css->radius;
	if (bw > 0) {
		dtk_wx_draw_rounded(snapshot, tx, ty, tw, th, radius, track_border);
		dtk_wx_draw_rounded(snapshot, tx + (float)bw, ty + (float)bw,
				    tw - 2.0f * (float)bw, th - 2.0f * (float)bw,
				    radius > (float)bw ? radius - (float)bw : 0.0f,
				    track_bg);
	} else {
		dtk_wx_draw_rounded(snapshot, tx, ty, tw, th, radius, track_bg);
	}
	float inset = bw > 0 ? (float)bw : 3.0f;
	float thumb_h = th - 2.0f * inset;
	float thumb_w = bw > 0 ? thumb_h : 20.0f;
	if (bw == 0 && thumb_w > tw - 2.0f * inset)
		thumb_w = tw - 2.0f * inset;
	if (thumb_h < 4.0f || thumb_w < 4.0f) {
		inset = 0.0f;
		thumb_h = th;
		thumb_w = bw > 0 ? th : (tw < 20.0f ? tw : 20.0f);
	}
	float thumb_x = priv->state ? tx + tw - inset - thumb_w : tx + inset;
	float thumb_y = ty + inset;
	float thumb_radius = (thumb_w < thumb_h ? thumb_w : thumb_h) * 0.5f;
	float inner_w = thumb_w - 2.0f;
	float inner_h = thumb_h - 2.0f;
	float inner_radius = (inner_w < inner_h ? inner_w : inner_h) * 0.5f;
	guint32 slider_bg = dtk_style_token_color("dtk_switch_slider_bg",
						  style->button_bg);
	guint32 slider_border = dtk_style_token_color("dtk_switch_slider_border",
						      style->button_border);
	if (insensitive) {
		slider_bg = dtk_style_token_color("dtk_button_disabled_bg",
						  style->button_disabled_bg);
		slider_border = dtk_style_token_color("dtk_button_disabled_border",
						      style->button_disabled_border);
	}
	dtk_wx_draw_rounded(snapshot, thumb_x, thumb_y, thumb_w, thumb_h,
			    thumb_radius, slider_border);
	dtk_wx_draw_rounded(snapshot, thumb_x + 1.0f, thumb_y + 1.0f,
			    inner_w, inner_h, inner_radius, slider_bg);
}

static void switch_toggle(GtkSwitch *self)
{
	gtk_switch_set_active(self, !gtk_switch_get_active(self));
}

static gboolean gtk_switch_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	guint keyval = gdk_key_event_get_keyval(event);
	GtkSwitch *self = GTK_SWITCH(widget);
	if (keyval == GDK_KEY_space || keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		switch_toggle(self);
		return TRUE;
	}
	if (keyval == GDK_KEY_Right || keyval == GDK_KEY_Up) {
		gtk_switch_set_active(self, TRUE);
		return TRUE;
	}
	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_Down) {
		gtk_switch_set_active(self, FALSE);
		return TRUE;
	}
	return FALSE;
}

static gboolean gtk_switch_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_grab_focus(widget);
	return TRUE;
}

static gboolean gtk_switch_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	switch_toggle(GTK_SWITCH(widget));
	return TRUE;
}

static gboolean gtk_switch_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	return gtk_widget_is_sensitive(widget);
}

static const char *gtk_switch_get_action_name(GtkActionable *actionable)
{
	return dtk_action_helper_get_action_name(switch_priv(GTK_SWITCH(actionable))->action_helper);
}

static GVariant *gtk_switch_get_action_target_value(GtkActionable *actionable)
{
	return dtk_action_helper_get_target_value(switch_priv(GTK_SWITCH(actionable))->action_helper);
}

static void gtk_switch_set_action_name(GtkActionable *actionable, const char *action_name)
{
	GtkSwitchPrivate *priv = switch_priv(GTK_SWITCH(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_action_name(priv->action_helper, action_name);
}

static void gtk_switch_set_action_target_value(GtkActionable *actionable, GVariant *target)
{
	GtkSwitchPrivate *priv = switch_priv(GTK_SWITCH(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_target_value(priv->action_helper, target);
}

static void gtk_switch_actionable_iface_init(GtkActionableInterface *iface)
{
	iface->get_action_name = gtk_switch_get_action_name;
	iface->set_action_name = gtk_switch_set_action_name;
	iface->get_action_target_value = gtk_switch_get_action_target_value;
	iface->set_action_target_value = gtk_switch_set_action_target_value;
}

static void gtk_switch_dispose(GObject *object)
{
	GtkSwitchPrivate *priv = switch_priv(GTK_SWITCH(object));
	if (priv->action_helper) {
		DtkActionHelper *helper = priv->action_helper;
		priv->action_helper = NULL;
		dtk_action_helper_free(helper);
	}
	G_OBJECT_CLASS(gtk_switch_parent_class)->dispose(object);
}

static void gtk_switch_class_init(GtkSwitchClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_switch_set_property;
	object_class->get_property = gtk_switch_get_property;
	object_class->dispose = gtk_switch_dispose;
	widget_class->measure = gtk_switch_measure;
	widget_class->snapshot = gtk_switch_snapshot;
	widget_class->pointer_press = gtk_switch_pointer_press;
	widget_class->pointer_release = gtk_switch_pointer_release;
	widget_class->pointer_motion = gtk_switch_pointer_motion;
	gtk_widget_class_set_css_name(widget_class, "switch");

	switch_props[PROP_SWITCH_ACTIVE] =
		g_param_spec_boolean("active", "Active", "Whether the switch is active", FALSE,
				     G_PARAM_READWRITE);
	switch_props[PROP_SWITCH_STATE] =
		g_param_spec_boolean("state", "State", "Visual state of the switch", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SWITCH_PROPS, switch_props);
	g_object_class_override_property(object_class, PROP_SWITCH_ACTION_NAME, "action-name");
	g_object_class_override_property(object_class, PROP_SWITCH_ACTION_TARGET, "action-target");
}

static void gtk_switch_init(GtkSwitch *self)
{
	GtkSwitchPrivate *priv = switch_priv(self);
	priv->active = FALSE;
	priv->state = FALSE;
	priv->action_helper = NULL;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_switch_key_handler, NULL);
}

GtkWidget *gtk_switch_new(void)
{
	return g_object_new(GTK_TYPE_SWITCH, NULL);
}
