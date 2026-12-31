/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkModelButton: internal menu-item widget used by GtkPopoverMenu.
 * Registered as GtkModelButton but kept private (no public header), matching
 * upstream GTK 4 whose GtkModelButton is not public API.
 *
 * Layout follows upstream GtkModelButton: a label child renders mnemonic or
 * markup text, an accelerator label child renders the shortcut, and custom
 * painted indicators render check/radio/arrow roles.  Activation, enabled
 * state and checked/radio role are driven by DtkActionHelper from the bound
 * GAction / state.
 */
#include "gtk-private.h"
#include "gtk-action-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-modelbutton-private.h"
#include "gtk-popover-private.h"
#include "gtk-popovermenu-private.h"
#include "gtk-widgets-private.h"
#include "gtk-icon-private.h"

#include <string.h>

typedef struct _GtkModelButton GtkModelButton;
typedef struct _GtkModelButtonClass GtkModelButtonClass;

struct _GtkModelButton {
	GtkWidget parent_instance;
};

struct _GtkModelButtonClass {
	GtkWidgetClass parent_class;
	void (*clicked)(GtkModelButton *button);
};

typedef struct {
	char *text;
	char *icon_name;
	char *menu_name;
	char *accel;
	char *hidden_when;
	int role; /* 0 normal, 1 check, 2 radio, 3 title */
	gboolean active;
	gboolean use_markup;
	gboolean centered;
	gboolean actionable;
	gboolean iconic;
	GtkSizeGroup *indicator_size_group; /* owned ref */
	GtkWidget *label;                   /* internal GtkLabel child */
	GtkWidget *accel_label;             /* internal GtkLabel child */
	GtkWidget *submenu;                 /* overlay child parented to this button */
	DtkActionHelper *action_helper;
	gboolean keep_open;
	gboolean hover_opened;
} GtkModelButtonPrivate;

static void model_button_actionable_iface_init(GtkActionableInterface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkModelButton, gtk_model_button, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkModelButton)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE,
					      model_button_actionable_iface_init))

typedef enum {
	MB_PROP_0 = 1,
	MB_PROP_TEXT,
	MB_PROP_ICON_NAME,
	MB_PROP_ROLE,
	MB_PROP_ACTIVE,
	MB_PROP_MENU_NAME,
	MB_PROP_CENTERED,
	MB_PROP_INDICATOR_SIZE_GROUP,
	MB_PROP_ACTIONABLE,
	MB_PROP_USE_MARKUP,
	MB_PROP_ACCEL,
	MB_PROP_POPOVER,
	MB_PROP_ACTION_NAME,
	MB_PROP_ACTION_TARGET,
	N_MB_PROPS
} ModelButtonProp;

static GParamSpec *mb_props[N_MB_PROPS];
static guint mb_clicked_signal;

static GtkModelButtonPrivate *mb_priv(GtkModelButton *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   gtk_model_button_get_type());
}

/* ------------------------------------------------------------------ */
/* Actionable / click activation                                       */
/* ------------------------------------------------------------------ */

static const char *mb_get_action_name(GtkActionable *actionable)
{
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)actionable);
	return dtk_action_helper_get_action_name(priv->action_helper);
}

static GVariant *mb_get_action_target_value(GtkActionable *actionable)
{
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)actionable);
	return dtk_action_helper_get_target_value(priv->action_helper);
}

static void mb_set_action_name(GtkActionable *actionable, const char *action_name)
{
	GtkModelButton *self = (GtkModelButton *)actionable;
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(self));
	dtk_action_helper_set_action_name(priv->action_helper, action_name);
}

static void mb_set_action_target_value(GtkActionable *actionable, GVariant *target_value)
{
	GtkModelButton *self = (GtkModelButton *)actionable;
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(self));
	dtk_action_helper_set_target_value(priv->action_helper, target_value);
}

static void model_button_actionable_iface_init(GtkActionableInterface *iface)
{
	iface->get_action_name = mb_get_action_name;
	iface->set_action_name = mb_set_action_name;
	iface->get_action_target_value = mb_get_action_target_value;
	iface->set_action_target_value = mb_set_action_target_value;
}

static GtkWidget *mb_find_ancestor_menu(GtkWidget *widget)
{
	GtkWidget *popover = gtk_widget_get_ancestor(widget, GTK_TYPE_POPOVER);
	if (popover && GTK_IS_POPOVER_MENU(popover))
		return popover;
	return NULL;
}

static void mb_focus_into_submenu(GtkWidget *submenu)
{
	if (!submenu || !GTK_IS_WIDGET(submenu))
		return;
	if (!gtk_widget_child_focus(submenu, GTK_DIR_TAB_FORWARD)) {
		GtkWindow *window = dtk_widget_get_window(submenu);
		if (window)
			gtk_widget_grab_focus(submenu);
	}
}

static void mb_open_nested_submenu(GtkModelButton *self, gboolean focus)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	GtkWidget *submenu = priv->submenu;
	if (!submenu || !GTK_IS_POPOVER(submenu))
		return;
	GtkWidget *menu = mb_find_ancestor_menu(GTK_WIDGET(self));
	if (gtk_widget_get_visible(submenu)) {
		if (focus)
			mb_focus_into_submenu(submenu);
		return;
	}
	if (menu)
		dtk_popover_menu_submenu_shown(menu, GTK_WIDGET(self), submenu);
	gtk_popover_popup(GTK_POPOVER(submenu));
	if (focus)
		mb_focus_into_submenu(submenu);
}

static void mb_close_nested_submenu(GtkModelButton *self)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	GtkWidget *submenu = priv->submenu;
	if (!submenu || !GTK_IS_POPOVER(submenu) || !gtk_widget_get_visible(submenu))
		return;
	GtkWidget *menu = mb_find_ancestor_menu(GTK_WIDGET(self));
	if (menu)
		dtk_popover_menu_submenu_hidden(menu, submenu);
	gtk_popover_popdown(GTK_POPOVER(submenu));
}

static void model_button_clicked_class(GtkModelButton *self)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (priv->submenu && GTK_IS_POPOVER(priv->submenu)) {
		if (gtk_widget_get_visible(priv->submenu)) {
			if (priv->hover_opened) {
				priv->hover_opened = FALSE;
				mb_focus_into_submenu(priv->submenu);
			} else {
				mb_close_nested_submenu(self);
			}
		} else {
			priv->hover_opened = FALSE;
			mb_open_nested_submenu(self, TRUE);
		}
		return;
	}
	if (priv->menu_name && *priv->menu_name) {
		GtkWidget *menu = mb_find_ancestor_menu(GTK_WIDGET(self));
		if (menu) {
			dtk_popover_menu_activate_submenu(menu, GTK_WIDGET(self));
			return;
		}
	}
	if (!priv->keep_open) {
		GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(self),
							     GTK_TYPE_POPOVER);
		GtkWidget *keep = popover ? g_object_ref(popover) : NULL;
		if (priv->action_helper)
			dtk_action_helper_activate(priv->action_helper);
		if (keep) {
			if (GTK_IS_POPOVER(keep) && gtk_widget_get_visible(keep))
				gtk_popover_popdown(GTK_POPOVER(keep));
			g_object_unref(keep);
		}
		return;
	}
	if (priv->action_helper)
		dtk_action_helper_activate(priv->action_helper);
}

static void mb_emit_clicked(GtkModelButton *self, gboolean keep_open)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	priv->keep_open = keep_open;
	g_signal_emit(self, mb_clicked_signal, 0);
	priv->keep_open = FALSE;
}

static gboolean mb_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkModelButton *self = (GtkModelButton *)widget;
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter ||
	    keyval == GDK_KEY_space) {
		gboolean keep = keyval == GDK_KEY_space &&
				(priv->role == 1 || priv->role == 2);
		mb_emit_clicked(self, keep);
		return TRUE;
	}
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_Down) {
		GtkWidget *ancestor = gtk_widget_get_ancestor(widget, GTK_TYPE_POPOVER);
		if (ancestor && GTK_IS_POPOVER(ancestor)) {
			dtk_popover_move_focus(GTK_POPOVER(ancestor),
					       keyval == GDK_KEY_Down ? 1 : -1);
			return TRUE;
		}
		return FALSE;
	}
	if (keyval == GDK_KEY_Right || keyval == GDK_KEY_KP_Right) {
		if ((priv->submenu || (priv->menu_name && *priv->menu_name))) {
			mb_emit_clicked(self, FALSE);
			return TRUE;
		}
		return FALSE;
	}
	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_KP_Left) {
		GtkWidget *menu = mb_find_ancestor_menu(widget);
		if (menu)
			return dtk_popover_menu_go_back(menu);
		return FALSE;
	}
	if (keyval == GDK_KEY_Escape) {
		GtkWidget *ancestor = gtk_widget_get_ancestor(widget, GTK_TYPE_POPOVER);
		if (ancestor && GTK_IS_POPOVER(ancestor)) {
			gtk_popover_popdown(GTK_POPOVER(ancestor));
			return TRUE;
		}
		return FALSE;
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Measurement / snapshot                                              */
/* ------------------------------------------------------------------ */

#define MB_INDICATOR_SIZE 16
#define MB_ICON_SIZE 16
#define MB_GAP 8
#define MB_ARROW_SLOT 16

static int mb_label_width(GtkWidget *label, int *height)
{
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	if (!label || !gtk_widget_get_visible(label))
		return 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	if (height)
		*height = nat_h > min_h ? nat_h : min_h;
	return nat_w > min_w ? nat_w : min_w;
}

static void mb_update_label(GtkModelButton *self)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (!priv->label)
		return;
	const char *text = priv->text ? priv->text : "";
	if (!*text) {
		gtk_label_set_text(GTK_LABEL(priv->label), "");
		gtk_widget_set_visible(priv->label, FALSE);
	} else {
		gtk_label_set_use_markup(GTK_LABEL(priv->label), priv->use_markup);
		gtk_label_set_use_underline(GTK_LABEL(priv->label), !priv->use_markup);
		gtk_label_set_text(GTK_LABEL(priv->label), text);
		gtk_widget_set_visible(priv->label, TRUE);
	}
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void mb_update_accel(GtkModelButton *self)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (!priv->accel_label)
		return;
	if (priv->accel && *priv->accel) {
		char *label = dtk_accel_format_label(priv->accel);
		gtk_label_set_text(GTK_LABEL(priv->accel_label), label);
		g_free(label);
		gtk_widget_set_visible(priv->accel_label, TRUE);
	} else {
		gtk_widget_set_visible(priv->accel_label, FALSE);
	}
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void mb_update_accessible(GtkModelButton *self)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	GtkAccessibleRole role = GTK_ACCESSIBLE_ROLE_MENU_ITEM;
	if (priv->role == 1)
		role = GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX;
	else if (priv->role == 2)
		role = GTK_ACCESSIBLE_ROLE_MENU_ITEM_RADIO;
	gtk_widget_set_accessible_role(GTK_WIDGET(self), role);
}

static void mb_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *minimum_baseline, int *natural_baseline)
{
	(void)for_size;
	GtkModelButton *self = (GtkModelButton *)widget;
	GtkModelButtonPrivate *priv = mb_priv(self);
	int pl = 10, pr = 10, pt = 6, pb = 6;
	dtk_wx_padding(widget, 10, 10, 6, 6, &pl, &pr, &pt, &pb);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int icon_px = css && css->icon_size > 0 ? css->icon_size : MB_ICON_SIZE;
	int tw = 0, th = 0;
	if (priv->text && *priv->text)
		tw = mb_label_width(priv->label, &th);
	int lead = 0;
	if (priv->role == 1 || priv->role == 2)
		lead += MB_INDICATOR_SIZE + MB_GAP;
	if (priv->icon_name && *priv->icon_name && priv->role != 3)
		lead += icon_px + MB_GAP;
	if (priv->role == 3 && priv->menu_name && *priv->menu_name)
		lead += MB_ARROW_SLOT + MB_GAP;
	int trail = 0;
	int aw = 0, ah = 0;
	if (priv->accel && *priv->accel && priv->accel_label &&
	    gtk_widget_get_visible(priv->accel_label)) {
		aw = mb_label_width(priv->accel_label, &ah);
		const DtkCssStyle *acss = dtk_widget_get_css_style(priv->accel_label);
		int margin = acss ? acss->margin_left : 0;
		if (margin > 0)
			aw -= margin;
		if (aw < 0)
			aw = 0;
		trail += (margin > 0 ? margin : 12) + aw;
	}
	if ((priv->menu_name && *priv->menu_name) || priv->submenu) {
		if (priv->role != 3 && priv->role != 1 && priv->role != 2)
			trail += MB_ARROW_SLOT + 2;
	}
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min = pl + pr + lead + tw + trail;
		nat = min;
	} else {
		int content_h = th > MB_INDICATOR_SIZE ? th : MB_INDICATOR_SIZE;
		if (ah > content_h)
			content_h = ah;
		min = pt + pb + content_h;
		nat = min;
	}
	int extra_w = 0, extra_h = 0;
	dtk_wx_min_size(widget, 0, 0, &extra_w, &extra_h);
	if (orientation == GTK_ORIENTATION_HORIZONTAL && extra_w > min)
		min = nat = extra_w;
	if (orientation == GTK_ORIENTATION_VERTICAL && extra_h > min)
		min = nat = extra_h;
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void mb_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkModelButton *self = (GtkModelButton *)widget;
	GtkModelButtonPrivate *priv = mb_priv(self);
	int pl = 10, pr = 10, pt = 6, pb = 6;
	dtk_wx_padding(widget, 10, 10, 6, 6, &pl, &pr, &pt, &pb);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int icon_px = css && css->icon_size > 0 ? css->icon_size : MB_ICON_SIZE;
	int x = pl;
	if (priv->role == 1 || priv->role == 2)
		x += MB_INDICATOR_SIZE + MB_GAP;
	if (priv->icon_name && *priv->icon_name && priv->role != 3)
		x += icon_px + MB_GAP;
	if (priv->role == 3 && priv->menu_name && *priv->menu_name)
		x += MB_ARROW_SLOT + MB_GAP;
	int content_y = pt;
	int content_h = height - pt - pb;
	if (content_h < 0)
		content_h = 0;
	int right = width - pr;
	if (priv->accel && *priv->accel && priv->accel_label &&
	    gtk_widget_get_visible(priv->accel_label)) {
		int aw = 0, ah = 0;
		aw = mb_label_width(priv->accel_label, &ah);
		const DtkCssStyle *acss = dtk_widget_get_css_style(priv->accel_label);
		int margin = acss ? acss->margin_left : 0;
		if (margin > 0)
			aw -= margin;
		if (aw < 0)
			aw = 0;
		int gap = margin > 0 ? margin : 12;
		int ax = right - gap - aw;
		int ay = content_y + (content_h - ah) / 2;
		if (ay < content_y)
			ay = content_y;
		GtkAllocation aa = GDK_RECTANGLE_INIT(ax, ay, aw, ah);
		gtk_widget_size_allocate(priv->accel_label, &aa, -1);
		right -= gap + aw;
	}
	int arrow_slot = 0;
	if ((priv->menu_name && *priv->menu_name) || priv->submenu) {
		if (priv->role != 3 && priv->role != 1 && priv->role != 2)
			arrow_slot = MB_ARROW_SLOT + 2;
	}
	right -= arrow_slot;
	if (right < x)
		right = x;
	if (priv->label && gtk_widget_get_visible(priv->label)) {
		int tw = 0, th = 0;
		tw = mb_label_width(priv->label, &th);
		(void)tw;
		int lx = x;
		int lw = right - x;
		if (lw < 0)
			lw = 0;
		if (priv->centered || priv->role == 3) {
			float xalign = (priv->centered || priv->role == 3) ? 0.5f : 0.0f;
			gtk_label_set_xalign(GTK_LABEL(priv->label), xalign);
		} else {
			gtk_label_set_xalign(GTK_LABEL(priv->label), 0.0f);
		}
		int ly = content_y + (content_h - th) / 2;
		if (ly < content_y)
			ly = content_y;
		GtkAllocation la = GDK_RECTANGLE_INIT(lx, ly, lw, th > 0 ? th : content_h);
		gtk_widget_size_allocate(priv->label, &la, -1);
	}
}

static void mb_draw_check(GtkSnapshot *snapshot, float x, float y, float size, const GdkRGBA *fg)
{
	static const float pts[][2] = {
		{ 0.16f, 0.52f }, { 0.30f, 0.66f }, { 0.44f, 0.80f },
		{ 0.58f, 0.66f }, { 0.72f, 0.48f }, { 0.86f, 0.28f },
	};
	float s = size * 0.17f;
	if (s < 1.5f)
		s = 1.5f;
	for (gsize i = 0; i < G_N_ELEMENTS(pts); i++) {
		float px = x + pts[i][0] * size - s * 0.5f;
		float py = y + pts[i][1] * size - s * 0.5f;
		gtk_snapshot_append_color(snapshot, fg, &GRAPHENE_RECT_INIT(px, py, s, s));
	}
}

static void mb_draw_arrow(GtkSnapshot *snapshot, float x, float y, gboolean right,
			  const GdkRGBA *fg)
{
	if (right) {
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x, y - 5.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 2.0f, y - 3.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 4.0f, y - 1.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 2.0f, y + 1.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x, y + 3.0f, 2.0f, 2.0f));
	} else {
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 4.0f, y - 5.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 2.0f, y - 3.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x, y - 1.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 2.0f, y + 1.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, fg,
					  &GRAPHENE_RECT_INIT(x + 4.0f, y + 3.0f, 2.0f, 2.0f));
	}
}

static void mb_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkModelButton *self = (GtkModelButton *)widget;
	GtkModelButtonPrivate *priv = mb_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	dtk_widget_paint_background(widget, snapshot, 6.0f);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	int pl = 10, pr = 10, pt = 6, pb = 6;
	dtk_wx_padding(widget, 10, 10, 6, 6, &pl, &pr, &pt, &pb);
	GdkRGBA fg;
	gtk_widget_get_color(widget, &fg);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = (state & GTK_STATE_FLAG_INSENSITIVE) != 0 ||
			       !gtk_widget_is_sensitive(widget);
	const DtkStyle *style = dtk_style_get();
	float content_y = (float)pt;
	float content_h = h - pt - pb;
	float x = (float)pl;
	if (priv->role == 3 && priv->menu_name && *priv->menu_name) {
		float ay = content_y + content_h * 0.5f;
		mb_draw_arrow(snapshot, x + 5.0f, ay, FALSE, &fg);
		x += MB_ARROW_SLOT + MB_GAP;
	}
	/* Check/radio indicator */
	if (priv->role == 1 || priv->role == 2) {
		float iy = content_y + (content_h - MB_INDICATOR_SIZE) * 0.5f;
		if (iy < content_y)
			iy = content_y;
		guint32 accent = style->accent;
		guint32 border = insensitive ? style->button_disabled_border : style->button_border;
		guint32 fill = priv->active ? accent : (insensitive ? style->button_disabled_bg : style->button_bg);
		if (priv->role == 2) {
			dtk_wx_draw_rounded(snapshot, x, iy, MB_INDICATOR_SIZE, MB_INDICATOR_SIZE,
					    MB_INDICATOR_SIZE * 0.5f, border);
			dtk_wx_draw_rounded(snapshot, x + 1.0f, iy + 1.0f, MB_INDICATOR_SIZE - 2.0f,
					    MB_INDICATOR_SIZE - 2.0f, (MB_INDICATOR_SIZE - 2.0f) * 0.5f,
					    fill);
			if (priv->active) {
				dtk_wx_draw_rounded(snapshot, x + 4.0f, iy + 4.0f,
						    MB_INDICATOR_SIZE - 8.0f,
						    MB_INDICATOR_SIZE - 8.0f,
						    (MB_INDICATOR_SIZE - 8.0f) * 0.5f,
						    fg.alpha > 0 ? 0xffffffffu : accent);
			}
		} else {
			dtk_wx_draw_rounded(snapshot, x, iy, MB_INDICATOR_SIZE, MB_INDICATOR_SIZE, 4.0f,
					    border);
			dtk_wx_draw_rounded(snapshot, x + 1.0f, iy + 1.0f, MB_INDICATOR_SIZE - 2.0f,
					    MB_INDICATOR_SIZE - 2.0f, 3.0f, fill);
			if (priv->active)
				mb_draw_check(snapshot, x, iy, MB_INDICATOR_SIZE, &fg);
		}
		x += MB_INDICATOR_SIZE + MB_GAP;
	}
	/* Icon */
	if (priv->icon_name && *priv->icon_name && priv->role != 3) {
		int icon_px = css->icon_size > 0 ? css->icon_size : MB_ICON_SIZE;
		float iy = content_y + (content_h - icon_px) * 0.5f;
		if (iy < content_y)
			iy = content_y;
		dtk_icon_snapshot_named(widget, snapshot, priv->icon_name, x, iy,
					(double)icon_px, (double)icon_px);
		x += icon_px + MB_GAP;
	}
	/* Label and accelerator are real child widgets with CSS styling. */
	if (priv->label && gtk_widget_get_visible(priv->label))
		gtk_widget_snapshot_child(widget, priv->label, snapshot);
	if (priv->accel_label && gtk_widget_get_visible(priv->accel_label))
		gtk_widget_snapshot_child(widget, priv->accel_label, snapshot);
	/* Submenu arrow */
	if ((priv->menu_name && *priv->menu_name) || priv->submenu) {
		if (priv->role != 3 && priv->role != 1 && priv->role != 2) {
			float ax = w - (float)pr - 14.0f;
			float ay = content_y + content_h * 0.5f;
			GdkRGBA arrow = fg;
			if (insensitive)
				arrow.alpha *= 0.5f;
			mb_draw_arrow(snapshot, ax, ay, TRUE, &arrow);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

static gboolean mb_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_grab_focus(widget);
	return TRUE;
}

static gboolean mb_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	mb_emit_clicked((GtkModelButton *)widget, FALSE);
	return TRUE;
}

static gboolean mb_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	GtkModelButton *self = (GtkModelButton *)widget;
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (priv->submenu && GTK_IS_POPOVER(priv->submenu) &&
	    !gtk_widget_get_visible(priv->submenu)) {
		mb_open_nested_submenu(self, FALSE);
		priv->hover_opened = TRUE;
	}
	if (priv->role == 3 || priv->submenu || (priv->menu_name && *priv->menu_name)) {
		GtkWidget *menu = mb_find_ancestor_menu(widget);
		if (menu)
			dtk_popover_menu_set_active_item(menu, widget);
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Properties / lifecycle                                              */
/* ------------------------------------------------------------------ */

static void mb_set_text(GtkModelButton *self, const char *text)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	const char *value = text ? text : "";
	if (g_strcmp0(priv->text, value) == 0)
		return;
	g_free(priv->text);
	priv->text = g_strdup(value);
	mb_update_label(self);
	if (mb_props[MB_PROP_TEXT])
		g_object_notify_by_pspec(G_OBJECT(self), mb_props[MB_PROP_TEXT]);
}

static void mb_set_role(GtkModelButton *self, int role)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (role < 0 || role > 3)
		return;
	if (priv->role == role)
		return;
	priv->role = role;
	if (role == 3)
		gtk_widget_add_css_class(GTK_WIDGET(self), "title");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(self), "title");
	mb_update_accessible(self);
	if (mb_props[MB_PROP_ROLE])
		g_object_notify_by_pspec(G_OBJECT(self), mb_props[MB_PROP_ROLE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void mb_set_property(GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkModelButton *self = (GtkModelButton *)object;
	GtkModelButtonPrivate *priv = mb_priv(self);
	switch (prop_id) {
	case MB_PROP_TEXT:
		mb_set_text(self, g_value_get_string(value));
		break;
	case MB_PROP_ICON_NAME: {
		const char *name = g_value_get_string(value);
		if (g_strcmp0(priv->icon_name, name) != 0) {
			g_free(priv->icon_name);
			priv->icon_name = g_strdup(name);
			g_object_notify_by_pspec(object, mb_props[MB_PROP_ICON_NAME]);
			gtk_widget_queue_resize(GTK_WIDGET(self));
			gtk_widget_queue_draw(GTK_WIDGET(self));
		}
		break;
	}
	case MB_PROP_ROLE:
		mb_set_role(self, g_value_get_int(value));
		break;
	case MB_PROP_ACTIVE: {
		gboolean active = g_value_get_boolean(value);
		if (priv->active != active) {
			priv->active = active;
			g_object_notify_by_pspec(object, mb_props[MB_PROP_ACTIVE]);
			gtk_widget_queue_draw(GTK_WIDGET(self));
		}
		break;
	}
	case MB_PROP_MENU_NAME: {
		const char *name = g_value_get_string(value);
		if (g_strcmp0(priv->menu_name, name) != 0) {
			g_free(priv->menu_name);
			priv->menu_name = g_strdup(name);
			g_object_notify_by_pspec(object, mb_props[MB_PROP_MENU_NAME]);
			gtk_widget_queue_resize(GTK_WIDGET(self));
			gtk_widget_queue_draw(GTK_WIDGET(self));
		}
		break;
	}
	case MB_PROP_CENTERED:
		priv->centered = g_value_get_boolean(value);
		if (mb_props[MB_PROP_CENTERED])
			g_object_notify_by_pspec(object, mb_props[MB_PROP_CENTERED]);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		gtk_widget_queue_draw(GTK_WIDGET(self));
		break;
	case MB_PROP_INDICATOR_SIZE_GROUP: {
		GtkSizeGroup *group = g_value_get_object(value);
		if (priv->indicator_size_group == group)
			break;
		g_clear_object(&priv->indicator_size_group);
		if (group)
			priv->indicator_size_group = g_object_ref(group);
		if (mb_props[MB_PROP_INDICATOR_SIZE_GROUP])
			g_object_notify_by_pspec(object, mb_props[MB_PROP_INDICATOR_SIZE_GROUP]);
		break;
	}
	case MB_PROP_ACTIONABLE:
		priv->actionable = g_value_get_boolean(value);
		if (mb_props[MB_PROP_ACTIONABLE])
			g_object_notify_by_pspec(object, mb_props[MB_PROP_ACTIONABLE]);
		gtk_widget_queue_draw(GTK_WIDGET(self));
		break;
	case MB_PROP_USE_MARKUP:
		if (priv->use_markup != g_value_get_boolean(value)) {
			priv->use_markup = g_value_get_boolean(value);
			mb_update_label(self);
			if (mb_props[MB_PROP_USE_MARKUP])
				g_object_notify_by_pspec(object, mb_props[MB_PROP_USE_MARKUP]);
		}
		break;
	case MB_PROP_ACCEL: {
		const char *accel = g_value_get_string(value);
		if (g_strcmp0(priv->accel, accel) != 0) {
			g_free(priv->accel);
			priv->accel = g_strdup(accel);
			mb_update_accel(self);
			if (mb_props[MB_PROP_ACCEL])
				g_object_notify_by_pspec(object, mb_props[MB_PROP_ACCEL]);
		}
		break;
	}
	case MB_PROP_POPOVER:
		dtk_model_button_set_submenu(GTK_WIDGET(self), g_value_get_object(value));
		break;
	case MB_PROP_ACTION_NAME:
		mb_set_action_name(GTK_ACTIONABLE(self), g_value_get_string(value));
		break;
	case MB_PROP_ACTION_TARGET:
		mb_set_action_target_value(GTK_ACTIONABLE(self), g_value_get_boxed(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void mb_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkModelButton *self = (GtkModelButton *)object;
	GtkModelButtonPrivate *priv = mb_priv(self);
	switch (prop_id) {
	case MB_PROP_TEXT:
		g_value_set_string(value, priv->text ? priv->text : "");
		break;
	case MB_PROP_ICON_NAME:
		g_value_set_string(value, priv->icon_name);
		break;
	case MB_PROP_ROLE:
		g_value_set_int(value, priv->role);
		break;
	case MB_PROP_ACTIVE:
		g_value_set_boolean(value, priv->active);
		break;
	case MB_PROP_MENU_NAME:
		g_value_set_string(value, priv->menu_name);
		break;
	case MB_PROP_CENTERED:
		g_value_set_boolean(value, priv->centered);
		break;
	case MB_PROP_INDICATOR_SIZE_GROUP:
		g_value_set_object(value, priv->indicator_size_group);
		break;
	case MB_PROP_ACTIONABLE:
		g_value_set_boolean(value, priv->actionable);
		break;
	case MB_PROP_USE_MARKUP:
		g_value_set_boolean(value, priv->use_markup);
		break;
	case MB_PROP_ACCEL:
		g_value_set_string(value, priv->accel);
		break;
	case MB_PROP_POPOVER:
		g_value_set_object(value, priv->submenu);
		break;
	case MB_PROP_ACTION_NAME:
		g_value_set_string(value, mb_get_action_name(GTK_ACTIONABLE(self)));
		break;
	case MB_PROP_ACTION_TARGET:
		g_value_set_boxed(value, mb_get_action_target_value(GTK_ACTIONABLE(self)));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void mb_dispose(GObject *object)
{
	GtkModelButton *self = (GtkModelButton *)object;
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (priv->action_helper) {
		DtkActionHelper *helper = priv->action_helper;
		priv->action_helper = NULL;
		dtk_action_helper_free(helper);
	}
	if (priv->submenu) {
		GtkWidget *submenu = priv->submenu;
		priv->submenu = NULL;
		if (gtk_widget_get_parent(submenu) == GTK_WIDGET(self))
			gtk_widget_unparent(submenu);
	}
	if (priv->label) {
		GtkWidget *label = priv->label;
		priv->label = NULL;
		if (gtk_widget_get_parent(label) == GTK_WIDGET(self))
			gtk_widget_unparent(label);
	}
	if (priv->accel_label) {
		GtkWidget *label = priv->accel_label;
		priv->accel_label = NULL;
		if (gtk_widget_get_parent(label) == GTK_WIDGET(self))
			gtk_widget_unparent(label);
	}
	g_clear_object(&priv->indicator_size_group);
	G_OBJECT_CLASS(gtk_model_button_parent_class)->dispose(object);
}

static void mb_finalize(GObject *object)
{
	GtkModelButton *self = (GtkModelButton *)object;
	GtkModelButtonPrivate *priv = mb_priv(self);
	g_free(priv->text);
	g_free(priv->icon_name);
	g_free(priv->menu_name);
	g_free(priv->accel);
	g_free(priv->hidden_when);
	G_OBJECT_CLASS(gtk_model_button_parent_class)->finalize(object);
}

static void mb_state_flags_changed(GtkWidget *widget, GtkStateFlags previous_flags)
{
	GtkModelButton *self = (GtkModelButton *)widget;
	GtkWidgetClass *parent_class =
		GTK_WIDGET_CLASS(gtk_model_button_parent_class);
	if (parent_class && parent_class->state_flags_changed)
		parent_class->state_flags_changed(widget, previous_flags);
	GtkStateFlags flags = gtk_widget_get_state_flags(widget);
	if ((flags & GTK_STATE_FLAG_FOCUSED) &&
	    !(previous_flags & GTK_STATE_FLAG_FOCUSED)) {
		GtkWidget *menu = mb_find_ancestor_menu(widget);
		if (menu)
			dtk_popover_menu_set_active_item(menu, widget);
	}
	if (!(flags & GTK_STATE_FLAG_PRELIGHT) &&
	    (previous_flags & GTK_STATE_FLAG_PRELIGHT)) {
		(void)self;
	}
}

static void gtk_model_button_class_init(GtkModelButtonClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = mb_set_property;
	object_class->get_property = mb_get_property;
	object_class->dispose = mb_dispose;
	object_class->finalize = mb_finalize;
	widget_class->measure = mb_measure;
	widget_class->size_allocate = mb_size_allocate;
	widget_class->snapshot = mb_snapshot;
	widget_class->pointer_press = mb_pointer_press;
	widget_class->pointer_release = mb_pointer_release;
	widget_class->pointer_motion = mb_pointer_motion;
	widget_class->state_flags_changed = mb_state_flags_changed;
	klass->clicked = model_button_clicked_class;
	gtk_widget_class_set_css_name(widget_class, "modelbutton");
	gtk_widget_class_set_accessible_role(widget_class, GTK_ACCESSIBLE_ROLE_MENU_ITEM);

	mb_props[MB_PROP_TEXT] = g_param_spec_string("text", "Text", "Label text", "", G_PARAM_READWRITE);
	mb_props[MB_PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL, G_PARAM_READWRITE);
	mb_props[MB_PROP_ROLE] = g_param_spec_int("role", "Role", "Button role", 0, 3, 0,
						  G_PARAM_READWRITE);
	mb_props[MB_PROP_ACTIVE] =
		g_param_spec_boolean("active", "Active", "Active state", FALSE, G_PARAM_READWRITE);
	mb_props[MB_PROP_MENU_NAME] =
		g_param_spec_string("menu-name", "Menu name", "Submenu name", NULL, G_PARAM_READWRITE);
	mb_props[MB_PROP_CENTERED] =
		g_param_spec_boolean("centered", "Centered", "Center content", FALSE, G_PARAM_READWRITE);
	mb_props[MB_PROP_INDICATOR_SIZE_GROUP] =
		g_param_spec_object("indicator-size-group", "Indicator size group",
				    "Indicator size group", GTK_TYPE_SIZE_GROUP, G_PARAM_READWRITE);
	mb_props[MB_PROP_ACTIONABLE] =
		g_param_spec_boolean("actionable", "Actionable", "Whether the button is actionable",
				     TRUE, G_PARAM_READWRITE);
	mb_props[MB_PROP_USE_MARKUP] =
		g_param_spec_boolean("use-markup", "Use markup", "Use markup", FALSE, G_PARAM_READWRITE);
	mb_props[MB_PROP_ACCEL] =
		g_param_spec_string("accel", "Accel", "Accelerator", NULL, G_PARAM_READWRITE);
	mb_props[MB_PROP_POPOVER] =
		g_param_spec_object("popover", "Popover", "Submenu popover", GTK_TYPE_POPOVER,
				    G_PARAM_READWRITE);
	mb_props[MB_PROP_ACTION_NAME] =
		g_param_spec_string("action-name", "Action name", "Action name", NULL, G_PARAM_READWRITE);
	mb_props[MB_PROP_ACTION_TARGET] =
		g_param_spec_boxed("action-target", "Action target", "Action target",
				   dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_MB_PROPS, mb_props);

	mb_clicked_signal =
		g_signal_new("clicked", gtk_model_button_get_type(),
			     G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
			     (guint)G_STRUCT_OFFSET(GtkModelButtonClass, clicked), NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
}

static void gtk_model_button_init(GtkModelButton *self)
{
	GtkModelButtonPrivate *priv = mb_priv(self);
	priv->text = g_strdup("");
	priv->role = 0;
	priv->actionable = TRUE;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	gtk_widget_set_focusable(GTK_WIDGET(self), TRUE);
	gtk_widget_add_css_class(GTK_WIDGET(self), "flat");

	priv->label = gtk_label_new("");
	gtk_widget_set_can_target(priv->label, FALSE);
	gtk_widget_set_can_focus(priv->label, FALSE);
	gtk_widget_set_visible(priv->label, FALSE);
	gtk_widget_set_parent(priv->label, GTK_WIDGET(self));

	priv->accel_label = gtk_label_new("");
	gtk_widget_set_css_name(priv->accel_label, "accelerator");
	gtk_widget_set_can_target(priv->accel_label, FALSE);
	gtk_widget_set_can_focus(priv->accel_label, FALSE);
	gtk_label_set_xalign(GTK_LABEL(priv->accel_label), 1.0f);
	gtk_widget_set_visible(priv->accel_label, FALSE);
	gtk_widget_set_parent(priv->accel_label, GTK_WIDGET(self));

	dtk_widget_set_key_handler(GTK_WIDGET(self), mb_key_handler, NULL);
	mb_update_accessible(self);
}

GtkWidget *dtk_model_button_new(void)
{
	return g_object_new(gtk_model_button_get_type(), NULL);
}

void dtk_model_button_set_submenu(GtkWidget *button, GtkWidget *submenu)
{
	g_return_if_fail(GTK_IS_WIDGET(button));
	GtkModelButton *self = (GtkModelButton *)button;
	GtkModelButtonPrivate *priv = mb_priv(self);
	if (priv->submenu == submenu)
		return;
	if (priv->submenu) {
		GtkWidget *old = priv->submenu;
		priv->submenu = NULL;
		if (gtk_widget_get_parent(old) == button)
			gtk_widget_unparent(old);
	}
	if (submenu) {
		priv->submenu = submenu;
		if (gtk_widget_get_parent(submenu) == NULL)
			gtk_widget_set_parent(submenu, button);
	}
	if (mb_props[MB_PROP_POPOVER])
		g_object_notify_by_pspec(G_OBJECT(button), mb_props[MB_PROP_POPOVER]);
	gtk_widget_queue_resize(button);
	gtk_widget_queue_draw(button);
}

void dtk_model_button_set_menu_name(GtkWidget *button, const char *name)
{
	g_object_set(button, "menu-name", name, NULL);
}

gboolean dtk_model_button_action_present(GtkWidget *button)
{
	if (!button || !G_TYPE_CHECK_INSTANCE_TYPE(button, gtk_model_button_get_type()))
		return FALSE;
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)button);
	return priv->action_helper && dtk_action_helper_get_present(priv->action_helper);
}

gboolean dtk_model_button_action_enabled(GtkWidget *button)
{
	if (!button || !G_TYPE_CHECK_INSTANCE_TYPE(button, gtk_model_button_get_type()))
		return FALSE;
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)button);
	return priv->action_helper && dtk_action_helper_get_enabled(priv->action_helper);
}

void dtk_model_button_set_hidden_when(GtkWidget *button, const char *hidden_when)
{
	if (!button || !G_TYPE_CHECK_INSTANCE_TYPE(button, gtk_model_button_get_type()))
		return;
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)button);
	if (g_strcmp0(priv->hidden_when, hidden_when) == 0)
		return;
	g_free(priv->hidden_when);
	priv->hidden_when = g_strdup(hidden_when);
	if (priv->hidden_when)
		gtk_widget_set_visible(button, FALSE);
	else
		gtk_widget_set_visible(button, TRUE);
}

void dtk_model_button_refresh_hidden_when(GtkWidget *widget)
{
	if (!widget || !G_TYPE_CHECK_INSTANCE_TYPE(widget, gtk_model_button_get_type()))
		return;
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)widget);
	if (!priv->hidden_when)
		return;
	gboolean visible = TRUE;
	gboolean present = priv->action_helper && dtk_action_helper_get_present(priv->action_helper);
	gboolean enabled = priv->action_helper && dtk_action_helper_get_enabled(priv->action_helper);
	if (strcmp(priv->hidden_when, "action-missing") == 0)
		visible = present;
	else if (strcmp(priv->hidden_when, "action-disabled") == 0)
		visible = present && enabled;
	if (gtk_widget_get_visible(widget) != visible)
		gtk_widget_set_visible(widget, visible);
}

char *dtk_model_button_get_accel(GtkWidget *button, char **text)
{
	if (!button || !G_TYPE_CHECK_INSTANCE_TYPE(button, gtk_model_button_get_type())) {
		if (text)
			*text = NULL;
		return NULL;
	}
	GtkModelButtonPrivate *priv = mb_priv((GtkModelButton *)button);
	if (text)
		*text = g_strdup(priv->text);
	return g_strdup(priv->accel);
}
