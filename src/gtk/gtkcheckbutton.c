/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkCheckButton — check box with indicator, optional label/child,
 * ::toggled and ::activate signals, CSS ``checkbutton`` node and
 * ``GTK_STATE_FLAG_CHECKED`` synchronization.
 */
#include "gtk-private.h"
#include "gtk-action-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <math.h>
#include <string.h>

typedef struct {
	char *label;
	GtkWidget *child;
	gboolean active;
	gboolean inconsistent;
	gboolean use_underline;
	GtkCheckButton *group; /* borrowed group leader */
	DtkActionHelper *action_helper;
} GtkCheckButtonPrivate;

static void gtk_check_button_actionable_iface_init(GtkActionableInterface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkCheckButton, gtk_check_button, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkCheckButton)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE,
					      gtk_check_button_actionable_iface_init))

typedef enum {
	PROP_CHECK_0 = 700,
	PROP_CHECK_ACTIVE,
	PROP_CHECK_LABEL,
	PROP_CHECK_INCONSISTENT,
	PROP_CHECK_USE_UNDERLINE,
	PROP_CHECK_CHILD,
	PROP_CHECK_ACTION_NAME,
	PROP_CHECK_ACTION_TARGET,
	PROP_CHECK_GROUP,
	N_CHECK_PROPS
} CheckProp;

enum {
	SIG_CHECK_TOGGLED,
	SIG_CHECK_ACTIVATE,
	N_CHECK_SIGNALS
};

static GParamSpec *check_props[N_CHECK_PROPS];
static guint check_signals[N_CHECK_SIGNALS];

static GtkCheckButtonPrivate *check_priv(GtkCheckButton *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_CHECK_BUTTON);
}

static void check_emit_toggled(GtkCheckButton *self)
{
	g_signal_emit(self, check_signals[SIG_CHECK_TOGGLED], 0);
}

static void check_emit_activate(GtkCheckButton *self)
{
	g_signal_emit(self, check_signals[SIG_CHECK_ACTIVATE], 0);
}

void gtk_check_button_set_active(GtkCheckButton *self, gboolean setting)
{
	g_return_if_fail(GTK_IS_CHECK_BUTTON(self));
	GtkCheckButtonPrivate *priv = check_priv(self);
	gboolean active = setting != FALSE;
	if (priv->active == active)
		return;
	priv->active = active;
	if (active && priv->group && priv->group != self)
		gtk_check_button_set_active(priv->group, FALSE);
	gtk_widget_set_state_flags(GTK_WIDGET(self), GTK_STATE_FLAG_CHECKED, !active);
	g_object_notify_by_pspec(G_OBJECT(self), check_props[PROP_CHECK_ACTIVE]);
	check_emit_toggled(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_check_button_get_active(GtkCheckButton *self)
{
	g_return_val_if_fail(GTK_IS_CHECK_BUTTON(self), FALSE);
	return check_priv(self)->active;
}

void gtk_check_button_set_label(GtkCheckButton *self, const char *label)
{
	g_return_if_fail(GTK_IS_CHECK_BUTTON(self));
	GtkCheckButtonPrivate *priv = check_priv(self);
	if (g_strcmp0(priv->label, label) == 0)
		return;
	g_free(priv->label);
	priv->label = g_strdup(label);
	g_object_notify_by_pspec(G_OBJECT(self), check_props[PROP_CHECK_LABEL]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

const char *gtk_check_button_get_label(GtkCheckButton *self)
{
	g_return_val_if_fail(GTK_IS_CHECK_BUTTON(self), NULL);
	return check_priv(self)->label;
}

void gtk_check_button_set_inconsistent(GtkCheckButton *check_button, gboolean inconsistent)
{
	g_return_if_fail(GTK_IS_CHECK_BUTTON(check_button));
	GtkCheckButtonPrivate *priv = check_priv(check_button);
	gboolean value = inconsistent != FALSE;
	if (priv->inconsistent == value)
		return;
	priv->inconsistent = value;
	gtk_widget_set_state_flags(GTK_WIDGET(check_button), GTK_STATE_FLAG_INCONSISTENT,
				   !value);
	g_object_notify_by_pspec(G_OBJECT(check_button), check_props[PROP_CHECK_INCONSISTENT]);
	gtk_widget_queue_draw(GTK_WIDGET(check_button));
}

gboolean gtk_check_button_get_inconsistent(GtkCheckButton *check_button)
{
	g_return_val_if_fail(GTK_IS_CHECK_BUTTON(check_button), FALSE);
	return check_priv(check_button)->inconsistent;
}

void gtk_check_button_set_use_underline(GtkCheckButton *check_button, gboolean setting)
{
	g_return_if_fail(GTK_IS_CHECK_BUTTON(check_button));
	GtkCheckButtonPrivate *priv = check_priv(check_button);
	priv->use_underline = setting != FALSE;
	g_object_notify_by_pspec(G_OBJECT(check_button), check_props[PROP_CHECK_USE_UNDERLINE]);
}

gboolean gtk_check_button_get_use_underline(GtkCheckButton *check_button)
{
	g_return_val_if_fail(GTK_IS_CHECK_BUTTON(check_button), FALSE);
	return check_priv(check_button)->use_underline;
}

void gtk_check_button_set_child(GtkCheckButton *button, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_CHECK_BUTTON(button));
	GtkCheckButtonPrivate *priv = check_priv(button);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(old);
	}
	if (child) {
		gtk_widget_set_parent(child, GTK_WIDGET(button));
		priv->child = child;
	}
	g_object_notify_by_pspec(G_OBJECT(button), check_props[PROP_CHECK_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(button));
	gtk_widget_queue_draw(GTK_WIDGET(button));
}

GtkWidget *gtk_check_button_get_child(GtkCheckButton *button)
{
	g_return_val_if_fail(GTK_IS_CHECK_BUTTON(button), NULL);
	return check_priv(button)->child;
}

void gtk_check_button_set_group(GtkCheckButton *check_button, GtkCheckButton *group)
{
	(void)group;
	g_return_if_fail(GTK_IS_CHECK_BUTTON(check_button));
}

/* ------------------------------------------------------------------ */
/* Properties and signals                                              */
/* ------------------------------------------------------------------ */

static void gtk_check_button_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkCheckButton *self = GTK_CHECK_BUTTON(object);
	switch (prop_id) {
	case PROP_CHECK_ACTIVE:
		gtk_check_button_set_active(self, g_value_get_boolean(value));
		break;
	case PROP_CHECK_LABEL:
		gtk_check_button_set_label(self, g_value_get_string(value));
		break;
	case PROP_CHECK_INCONSISTENT:
		gtk_check_button_set_inconsistent(self, g_value_get_boolean(value));
		break;
	case PROP_CHECK_USE_UNDERLINE:
		gtk_check_button_set_use_underline(self, g_value_get_boolean(value));
		break;
	case PROP_CHECK_CHILD:
		gtk_check_button_set_child(self, g_value_get_object(value));
		break;
	case PROP_CHECK_ACTION_NAME:
		gtk_actionable_set_action_name(GTK_ACTIONABLE(self), g_value_get_string(value));
		break;
	case PROP_CHECK_ACTION_TARGET:
		gtk_actionable_set_action_target_value(GTK_ACTIONABLE(self),
						       g_value_get_boxed(value));
		break;
	case PROP_CHECK_GROUP: {
		GtkCheckButton *group = g_value_get_object(value);
		check_priv(self)->group = group;
		break;
	}
	default:
		G_OBJECT_CLASS(gtk_check_button_parent_class)->set_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_check_button_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	GtkCheckButton *self = GTK_CHECK_BUTTON(object);
	GtkCheckButtonPrivate *priv = check_priv(self);
	switch (prop_id) {
	case PROP_CHECK_ACTIVE:
		g_value_set_boolean(value, priv->active);
		break;
	case PROP_CHECK_LABEL:
		g_value_set_string(value, priv->label);
		break;
	case PROP_CHECK_INCONSISTENT:
		g_value_set_boolean(value, priv->inconsistent);
		break;
	case PROP_CHECK_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	case PROP_CHECK_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PROP_CHECK_ACTION_NAME:
		g_value_set_string(value,
				   gtk_actionable_get_action_name(GTK_ACTIONABLE(self)));
		break;
	case PROP_CHECK_ACTION_TARGET:
		g_value_set_boxed(value,
				  gtk_actionable_get_action_target_value(GTK_ACTIONABLE(self)));
		break;
	case PROP_CHECK_GROUP:
		g_value_set_object(value, priv->group);
		break;
	default:
		G_OBJECT_CLASS(gtk_check_button_parent_class)->get_property(object, prop_id, value,
									     pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Layout and painting                                                 */
/* ------------------------------------------------------------------ */

#define CHECK_INDICATOR_SIZE 16
#define CHECK_INDICATOR_GAP 4

static void gtk_check_button_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	(void)for_size;
	GtkCheckButton *self = GTK_CHECK_BUTTON(widget);
	GtkCheckButtonPrivate *priv = check_priv(self);
	int pl = 4, pr = 4, pt = 4, pb = 4;
	dtk_wx_padding(widget, 4, 4, 4, 4, &pl, &pr, &pt, &pb);
	int cmin = 0, cnat = 0, ch = 0;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		gtk_widget_measure(priv->child, orientation, -1, &cmin, &cnat, NULL, NULL);
		if (orientation == GTK_ORIENTATION_VERTICAL)
			ch = cnat;
	} else if (priv->label && *priv->label) {
		int tw = 0, th = 0;
		dtk_widget_measure_text(widget, priv->label, &tw, &th);
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			cmin = tw;
			cnat = tw;
		} else {
			ch = th;
			cmin = th;
			cnat = th;
		}
	}
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int base = CHECK_INDICATOR_SIZE + CHECK_INDICATOR_GAP;
		gboolean has_content = (priv->child && gtk_widget_should_layout(priv->child)) ||
				       (priv->label && *priv->label);
		min = pl + pr + base + (has_content ? cmin : 0);
		nat = pl + pr + base + (has_content ? cnat : 0);
	} else {
		int content_h = ch;
		if (priv->child && gtk_widget_should_layout(priv->child)) {
			int dontcare = 0;
			gtk_widget_measure(priv->child, GTK_ORIENTATION_VERTICAL, -1, &dontcare,
					   &content_h, NULL, NULL);
		}
		int h = content_h > CHECK_INDICATOR_SIZE ? content_h : CHECK_INDICATOR_SIZE;
		min = pt + pb + h;
		nat = min;
	}
	int extra_w = 0, extra_h = 0;
	dtk_wx_min_size(widget, 0, 0, &extra_w, &extra_h);
	if (orientation == GTK_ORIENTATION_HORIZONTAL && extra_w > min) {
		if (extra_w > nat)
			nat = extra_w;
		min = extra_w;
	}
	if (orientation == GTK_ORIENTATION_VERTICAL && extra_h > min) {
		min = extra_h;
		nat = extra_h;
	}
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_check_button_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkCheckButton *self = GTK_CHECK_BUTTON(widget);
	GtkCheckButtonPrivate *priv = check_priv(self);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	int pl = 4, pr = 4, pt = 4, pb = 4;
	dtk_wx_padding(widget, 4, 4, 4, 4, &pl, &pr, &pt, &pb);
	int cx = pl + CHECK_INDICATOR_SIZE + CHECK_INDICATOR_GAP;
	int cw = width - cx - pr;
	int ch = height - pt - pb;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->child, cx, pt, cw, ch, -1);
}

static void check_draw_mark(GtkSnapshot *snapshot, float x, float y, float size,
			    const GdkRGBA *color)
{
	/* Draw a compact check mark from small squares so it does not depend
	 * on a glyph in the bitmap font. */
	static const float pts[][2] = {
		{ 0.18f, 0.52f }, { 0.32f, 0.66f }, { 0.46f, 0.80f },
		{ 0.60f, 0.66f }, { 0.74f, 0.48f }, { 0.86f, 0.28f },
	};
	float s = size * 0.18f;
	if (s < 1.5f)
		s = 1.5f;
	for (gsize i = 0; i < G_N_ELEMENTS(pts); i++) {
		float px = x + pts[i][0] * size - s * 0.5f;
		float py = y + pts[i][1] * size - s * 0.5f;
		gtk_snapshot_append_color(snapshot, color,
					  &GRAPHENE_RECT_INIT(px, py, s, s));
	}
}

static void gtk_check_button_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkCheckButton *self = GTK_CHECK_BUTTON(widget);
	GtkCheckButtonPrivate *priv = check_priv(self);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state & GTK_STATE_FLAG_FOCUSED) != 0;
	gboolean prelight = (state & GTK_STATE_FLAG_PRELIGHT) != 0;
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 6.0f);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	int pl = 4, pr = 4, pt = 4, pb = 4;
	dtk_wx_padding(widget, 4, 4, 4, 4, &pl, &pr, &pt, &pb);
	float ix = (float)pl;
	float iy = pt + roundf(((float)((int)h - pt - pb) - CHECK_INDICATOR_SIZE) * 0.5f);
	if (iy < (float)pt)
		iy = (float)pt;
	if (w > 0.0f && h > 0.0f) {
		guint32 accent = dtk_style_token_color("dtk_accent_bg", style->accent);
		guint32 fill = priv->active ?
					 dtk_style_token_color("dtk_check_checked_grad_top",
							       accent) :
					 (insensitive ? style->button_disabled_bg :
						dtk_style_token_color("dtk_check_grad_top",
								      dtk_style_token_color("dtk_check_bg",
											    style->button_bg)));
		guint32 fill_bottom = priv->active ?
					      dtk_style_token_color("dtk_check_checked_grad_bottom",
								    accent) :
					      (insensitive ? style->button_disabled_bg :
						     dtk_style_token_color("dtk_check_grad_bottom",
									   fill));
		guint32 border = priv->active ?
					 dtk_style_token_color("dtk_check_checked_border", accent) :
					 dtk_style_token_color("dtk_check_border",
							       style->button_border);
		if (insensitive)
			border = dtk_style_token_color("dtk_button_disabled_border",
						       style->button_disabled_border);
		if (prelight && !insensitive && !priv->active)
			fill = dtk_style_token_color("dtk_button_hover", fill);
		if (css && css->border_color != 0)
			border = css->border_color;
		if (focused && !insensitive)
			border = accent;
		dtk_wx_draw_rounded(snapshot, ix, iy, CHECK_INDICATOR_SIZE, CHECK_INDICATOR_SIZE,
				    3.0f, border);
		{
			float fx = ix + 1.0f, fy = iy + 1.0f;
			float fw = CHECK_INDICATOR_SIZE - 2.0f;
			float fh = CHECK_INDICATOR_SIZE - 2.0f;
			GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(fx, fy, fw, fh);
			float inner_radius = CHECK_INDICATOR_SIZE * 0.5f - 1.0f;
			if (inner_radius < 0.0f)
				inner_radius = 0.0f;
			clip.corner[0] = clip.corner[1] = clip.corner[2] = clip.corner[3] =
				(graphene_size_t)GRAPHENE_SIZE_INIT(inner_radius, inner_radius);
			gtk_snapshot_push_rounded_clip(snapshot, &clip);
			int rows = (int)fh;
			for (int ry = 0; ry < rows; ry++) {
				float t = (float)ry / (float)(rows > 1 ? rows - 1 : 1);
				if (t <= 0.20f)
					t = 0.0f;
				else if (t >= 0.90f)
					t = 1.0f;
				else
					t = (t - 0.20f) / 0.70f;
				guint32 c = 0;
				for (int sh = 0; sh < 32; sh += 8) {
					int ca = (int)((fill >> sh) & 0xff);
					int cb = (int)((fill_bottom >> sh) & 0xff);
					int cv = (int)(ca + (cb - ca) * t + 0.5f);
					c |= ((guint32)cv) << sh;
				}
				GdkRGBA rgba = dtk_rgba_from_argb(c);
				gtk_snapshot_append_color(snapshot, &rgba,
							  &GRAPHENE_RECT_INIT(fx, fy + (float)ry,
									       fw, 1.0f));
			}
			gtk_snapshot_pop(snapshot);
		}
		GdkRGBA fg;
		if (priv->active) {
			fg = dtk_rgba_from_argb(dtk_style_token_color("dtk_check_fg",
								     0xffffffffu));
		} else {
			gtk_widget_get_color(widget, &fg);
		}
		if (priv->inconsistent) {
			gtk_snapshot_append_color(snapshot, &fg,
						  &GRAPHENE_RECT_INIT(ix + 4.0f, iy + 7.0f,
								      8.0f, 2.0f));
		} else if (priv->active) {
			check_draw_mark(snapshot, ix, iy, CHECK_INDICATOR_SIZE, &fg);
		}
		if (!priv->child || !gtk_widget_should_layout(priv->child)) {
			if (priv->label && *priv->label) {
				int tw = 0, th = 0;
				dtk_widget_measure_text(widget, priv->label, &tw, &th);
				float lx = ix + CHECK_INDICATOR_SIZE + CHECK_INDICATOR_GAP;
				float ly = (float)pt + roundf(((h - pt - pb) - (float)th) * 0.5f);
				if (ly < (float)pt)
					ly = (float)pt;
				gtk_snapshot_save(snapshot);
				gtk_snapshot_push_clip(
					snapshot,
					&GRAPHENE_RECT_INIT(lx, (float)pt,
							    w - lx - pr > 0 ? w - lx - pr : 0.0f,
							    h - pt - pb));
				dtk_widget_append_text(widget, snapshot, priv->label, &fg, lx, ly);
				gtk_snapshot_pop(snapshot);
				gtk_snapshot_restore(snapshot);
			}
		}
	}
	if (priv->child && gtk_widget_should_layout(priv->child))
		dtk_widget_snapshot_children(widget, snapshot);
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

void dtk_check_button_activate(GtkCheckButton *self)
{
	g_return_if_fail(GTK_IS_CHECK_BUTTON(self));
	GtkCheckButtonPrivate *priv = check_priv(self);
	if (priv->action_helper) {
		dtk_action_helper_activate(priv->action_helper);
		check_emit_activate(self);
		return;
	}
	gtk_check_button_set_active(self, !gtk_check_button_get_active(self));
	check_emit_activate(self);
}

static gboolean gtk_check_button_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval == GDK_KEY_space || keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		dtk_check_button_activate(GTK_CHECK_BUTTON(widget));
		return TRUE;
	}
	return FALSE;
}

static gboolean gtk_check_button_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_grab_focus(widget);
	return TRUE;
}

static gboolean gtk_check_button_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	dtk_check_button_activate(GTK_CHECK_BUTTON(widget));
	return TRUE;
}

static gboolean gtk_check_button_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	return gtk_widget_is_sensitive(widget);
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

static const char *check_button_get_action_name(GtkActionable *actionable)
{
	GtkCheckButtonPrivate *priv = check_priv(GTK_CHECK_BUTTON(actionable));
	return dtk_action_helper_get_action_name(priv->action_helper);
}

static GVariant *check_button_get_action_target_value(GtkActionable *actionable)
{
	GtkCheckButtonPrivate *priv = check_priv(GTK_CHECK_BUTTON(actionable));
	return dtk_action_helper_get_target_value(priv->action_helper);
}

static void check_button_set_action_name(GtkActionable *actionable, const char *action_name)
{
	GtkCheckButtonPrivate *priv = check_priv(GTK_CHECK_BUTTON(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_action_name(priv->action_helper, action_name);
}

static void check_button_set_action_target_value(GtkActionable *actionable, GVariant *target_value)
{
	GtkCheckButtonPrivate *priv = check_priv(GTK_CHECK_BUTTON(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_target_value(priv->action_helper, target_value);
}

static void gtk_check_button_actionable_iface_init(GtkActionableInterface *iface)
{
	iface->get_action_name = check_button_get_action_name;
	iface->set_action_name = check_button_set_action_name;
	iface->get_action_target_value = check_button_get_action_target_value;
	iface->set_action_target_value = check_button_set_action_target_value;
}

static void gtk_check_button_dispose(GObject *object)
{
	GtkCheckButtonPrivate *priv = check_priv(GTK_CHECK_BUTTON(object));
	if (priv->action_helper) {
		DtkActionHelper *helper = priv->action_helper;
		priv->action_helper = NULL;
		dtk_action_helper_free(helper);
	}
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_check_button_parent_class)->dispose(object);
}

static void gtk_check_button_finalize(GObject *object)
{
	GtkCheckButtonPrivate *priv = check_priv(GTK_CHECK_BUTTON(object));
	g_free(priv->label);
	G_OBJECT_CLASS(gtk_check_button_parent_class)->finalize(object);
}

static void gtk_check_button_class_init(GtkCheckButtonClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_check_button_set_property;
	object_class->get_property = gtk_check_button_get_property;
	object_class->dispose = gtk_check_button_dispose;
	object_class->finalize = gtk_check_button_finalize;
	widget_class->measure = gtk_check_button_measure;
	widget_class->size_allocate = gtk_check_button_size_allocate;
	widget_class->snapshot = gtk_check_button_snapshot;
	widget_class->pointer_press = gtk_check_button_pointer_press;
	widget_class->pointer_release = gtk_check_button_pointer_release;
	widget_class->pointer_motion = gtk_check_button_pointer_motion;
	gtk_widget_class_set_css_name(widget_class, "checkbutton");

	check_props[PROP_CHECK_ACTIVE] =
		g_param_spec_boolean("active", "Active", "Whether the check button is active",
				     FALSE, G_PARAM_READWRITE);
	check_props[PROP_CHECK_LABEL] =
		g_param_spec_string("label", "Label", "Label text", NULL, G_PARAM_READWRITE);
	check_props[PROP_CHECK_INCONSISTENT] =
		g_param_spec_boolean("inconsistent", "Inconsistent", "Show an inconsistent state",
				     FALSE, G_PARAM_READWRITE);
	check_props[PROP_CHECK_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Interpret underscores",
				     FALSE, G_PARAM_READWRITE);
	check_props[PROP_CHECK_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	check_props[PROP_CHECK_ACTION_NAME] =
		g_param_spec_string("action-name", "Action name", "Action name", NULL,
				    G_PARAM_READWRITE);
	check_props[PROP_CHECK_ACTION_TARGET] =
		g_param_spec_boxed("action-target", "Action target", "Action target",
				   dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	check_props[PROP_CHECK_GROUP] =
		g_param_spec_object("group", "Group", "Radio group leader",
				    GTK_TYPE_CHECK_BUTTON, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CHECK_PROPS, check_props);

	check_signals[SIG_CHECK_TOGGLED] =
		g_signal_new("toggled", GTK_TYPE_CHECK_BUTTON,
			     G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
			     (guint)G_STRUCT_OFFSET(GtkCheckButtonClass, toggled), NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	check_signals[SIG_CHECK_ACTIVATE] =
		g_signal_new("activate", GTK_TYPE_CHECK_BUTTON,
			     G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
			     (guint)G_STRUCT_OFFSET(GtkCheckButtonClass, activate), NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
}

static void gtk_check_button_init(GtkCheckButton *self)
{
	GtkCheckButtonPrivate *priv = check_priv(self);
	priv->label = NULL;
	priv->child = NULL;
	priv->active = FALSE;
	priv->inconsistent = FALSE;
	priv->use_underline = FALSE;
	priv->group = NULL;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_check_button_key_handler, NULL);
}

GtkWidget *gtk_check_button_new(void)
{
	return g_object_new(GTK_TYPE_CHECK_BUTTON, NULL);
}

GtkWidget *gtk_check_button_new_with_label(const char *label)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_CHECK_BUTTON, NULL);
	if (label)
		gtk_check_button_set_label(GTK_CHECK_BUTTON(widget), label);
	return widget;
}

GtkWidget *gtk_check_button_new_with_mnemonic(const char *label)
{
	GtkWidget *widget = gtk_check_button_new_with_label(label);
	gtk_check_button_set_use_underline(GTK_CHECK_BUTTON(widget), TRUE);
	return widget;
}
