/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkPopover: in-window overlay bubble widget.
 *
 * Popovers are parented to an anchor widget via gtk_widget_set_parent(), but
 * instead of taking part in the anchor's container layout they are tracked as
 * overlay children and painted above the window contents by GtkWindow.  The
 * implementation follows the architecture of GTK 4's GtkPopover: a CSS
 * "popover" root owns an inner "contents" node (rounded background,
 * box-shadow, padding and scrolling) plus an "arrow" node, and the window
 * placement code flips/clamps the bubble around the anchor or pointing-to
 * rectangle while keeping the arrow attached to the requested point.
 */
#include "gtk-private.h"
#include "gtk-popover-private.h"
#include "gtk-popovermenu-private.h"
#include "gtk-overlay-host.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <string.h>

#define TAIL_HEIGHT 12
#define TAIL_GAP_WIDTH 24
#define POPOVER_MARGIN 4

typedef struct {
	GtkWidget *child;      /* user child, owned through contents tree */
	GtkWidget *contents;   /* CSS node "contents" (GtkBox) */
	GtkWidget *scroller;   /* internal GtkScrolledWindow for plain children */
	GtkWidget *arrow;      /* internal arrow widget, CSS node "arrow" */
	gboolean child_is_scrolled; /* user child is itself a GtkScrolledWindow */
	GdkRectangle pointing_to;
	gboolean has_pointing_to;
	GtkPositionType position;
	GtkPositionType final_position;
	gboolean autohide;
	gboolean has_arrow;
	gboolean mnemonics_visible;
	gboolean cascade_popdown;
	int offset_x;
	int offset_y;
	GtkWidget *default_widget; /* borrowed, weak pointer */
	GtkWindow *window;         /* borrowed active window */
	gboolean active;
	/* Open transition state + cached popover layer. */
	DtkTimeline *timeline;
	DtkLayer *layer;
	double anim_progress;
	gboolean animating;
	gboolean layer_valid;
	gboolean layer_capturing;
	int layer_w;
	int layer_h;
} GtkPopoverPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkPopover, gtk_popover, GTK_TYPE_WIDGET)

/* ------------------------------------------------------------------ */
/* Internal CSS arrow widget                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget parent_instance;
	GtkPositionType pos;
} DtkPopoverArrow;

typedef struct {
	GtkWidgetClass parent_class;
} DtkPopoverArrowClass;

GType dtk_popover_arrow_get_type(void);
G_DEFINE_TYPE(DtkPopoverArrow, dtk_popover_arrow, GTK_TYPE_WIDGET)

static void dtk_popover_arrow_set_position(GtkWidget *arrow, GtkPositionType pos)
{
	DtkPopoverArrow *self = (DtkPopoverArrow *)arrow;
	if (self->pos == pos)
		return;
	self->pos = pos;
	gtk_widget_queue_draw(arrow);
}

static void dtk_popover_arrow_measure(GtkWidget *widget, GtkOrientation orientation,
				      int for_size, int *minimum, int *natural,
				      int *minimum_baseline, int *natural_baseline)
{
	(void)widget;
	(void)for_size;
	(void)orientation;
	*minimum = *natural = 0;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void dtk_popover_arrow_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkPopoverArrow *self = (DtkPopoverArrow *)widget;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	guint32 bg = style ? style->background : 0;
	guint32 border = 0;
	int border_width = 0;
	if (style) {
		border_width = dtk_css_border_top(style);
		border = dtk_css_border_top_color(style);
		if (border_width <= 0 || border == 0) {
			border_width = style->border_width;
			border = style->border_color;
		}
	}
	if (bg == 0 && (border_width <= 0 || border == 0))
		return;
	GskPathBuilder *builder = gsk_path_builder_new();
	switch (self->pos) {
	case GTK_POS_TOP:
		/* Popover above anchor: arrow on the bottom edge, pointing down. */
		gsk_path_builder_move_to(builder, 0.0f, 0.0f);
		gsk_path_builder_line_to(builder, w, 0.0f);
		gsk_path_builder_line_to(builder, w * 0.5f, h);
		break;
	case GTK_POS_RIGHT:
		/* Popover to the right: arrow on the left edge, pointing left. */
		gsk_path_builder_move_to(builder, 0.0f, h * 0.5f);
		gsk_path_builder_line_to(builder, w, 0.0f);
		gsk_path_builder_line_to(builder, w, h);
		break;
	case GTK_POS_LEFT:
		/* Popover to the left: arrow on the right edge, pointing right. */
		gsk_path_builder_move_to(builder, w, h * 0.5f);
		gsk_path_builder_line_to(builder, 0.0f, 0.0f);
		gsk_path_builder_line_to(builder, 0.0f, h);
		break;
	case GTK_POS_BOTTOM:
	default:
		/* Popover below anchor: arrow on the top edge, pointing up. */
		gsk_path_builder_move_to(builder, w * 0.5f, 0.0f);
		gsk_path_builder_line_to(builder, w, h);
		gsk_path_builder_line_to(builder, 0.0f, h);
		break;
	}
	gsk_path_builder_close(builder);
	GskPath *path = gsk_path_builder_free_to_path(builder);
	if (bg != 0) {
		GdkRGBA color = dtk_rgba_from_argb(bg);
		gtk_snapshot_append_fill(snapshot, path, GSK_FILL_RULE_WINDING, &color);
	}
	if (border_width > 0 && border != 0) {
		GskStroke *stroke = gsk_stroke_new((float)border_width);
		GdkRGBA color = dtk_rgba_from_argb(border);
		gtk_snapshot_append_stroke(snapshot, path, stroke, &color);
		gsk_stroke_free(stroke);
	}
	gsk_path_unref(path);
}

static void dtk_popover_arrow_class_init(DtkPopoverArrowClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	widget_class->measure = dtk_popover_arrow_measure;
	widget_class->snapshot = dtk_popover_arrow_snapshot;
	gtk_widget_class_set_css_name(widget_class, "arrow");
}

static void dtk_popover_arrow_init(DtkPopoverArrow *self)
{
	self->pos = GTK_POS_BOTTOM;
	gtk_widget_set_can_target(GTK_WIDGET(self), FALSE);
	gtk_widget_set_visible(GTK_WIDGET(self), FALSE);
}

typedef enum {
	PROP_POPOVER_0 = 1,
	PROP_POPOVER_CHILD,
	PROP_POPOVER_POINTING_TO,
	PROP_POPOVER_POSITION,
	PROP_POPOVER_AUTOHIDE,
	PROP_POPOVER_HAS_ARROW,
	PROP_POPOVER_MNEMONICS_VISIBLE,
	PROP_POPOVER_CASCADE_POPDOWN,
	PROP_POPOVER_DEFAULT_WIDGET,
	N_POPOVER_PROPS
} PopoverProp;

static GParamSpec *popover_props[N_POPOVER_PROPS];
static guint popover_closed_signal;

static GtkPopoverPrivate *popover_priv(GtkPopover *popover)
{
	return g_type_instance_get_private((GTypeInstance *)popover, GTK_TYPE_POPOVER);
}

/* ------------------------------------------------------------------ */
/* Focus helpers                                                       */
/* ------------------------------------------------------------------ */

static gboolean popover_widget_focusable(GtkWidget *widget)
{
	if (!widget || !gtk_widget_get_visible(widget) ||
	    !gtk_widget_get_child_visible(widget) || !gtk_widget_is_sensitive(widget))
		return FALSE;
	if (gtk_widget_get_can_focus(widget))
		return TRUE;
	if (GTK_IS_BUTTON(widget) || GTK_IS_CHECK_BUTTON(widget))
		return TRUE;
	return FALSE;
}

static void collect_popover_focusable(GtkWidget *widget, GPtrArray *out)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		return;
	if (GTK_IS_STACK(widget)) {
		GtkWidget *page = gtk_stack_get_visible_child(GTK_STACK(widget));
		if (page)
			collect_popover_focusable(page, out);
		return;
	}
	if (popover_widget_focusable(widget))
		g_ptr_array_add(out, widget);
	for (GList *l = priv->children; l; l = l->next)
		collect_popover_focusable(l->data, out);
}

static gboolean popover_cycle_focus_internal(GtkPopover *popover, gboolean backward, int delta,
					     gboolean absolute)
{
	GtkWidget *widget = GTK_WIDGET(popover);
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (!priv->contents)
		return FALSE;
	GPtrArray *list = g_ptr_array_new();
	collect_popover_focusable(priv->contents, list);
	if (list->len == 0) {
		g_ptr_array_free(list, TRUE);
		return FALSE;
	}
	GtkWindow *window = dtk_widget_get_window(widget);
	GtkWidget *focus = window ? gtk_window_get_focus(window) : NULL;
	int idx = -1;
	for (guint i = 0; i < list->len; i++) {
		if (g_ptr_array_index(list, i) == focus) {
			idx = (int)i;
			break;
		}
	}
	int target;
	if (absolute) {
		if (delta > 0)
			target = idx < 0 ? 0 : (idx + delta) % (int)list->len;
		else if (delta < 0)
			target = idx < 0 ? (int)list->len - 1 :
					   (idx + (int)list->len - ((-delta) % (int)list->len)) %
						   (int)list->len;
		else
			target = idx < 0 ? 0 : idx;
	} else if (backward) {
		target = idx < 0 ? (int)list->len - 1 :
				   (idx + (int)list->len - 1) % (int)list->len;
	} else {
		target = idx < 0 ? 0 : (idx + 1) % (int)list->len;
	}
	GtkWidget *next = g_ptr_array_index(list, target);
	g_ptr_array_free(list, TRUE);
	if (next == focus)
		return TRUE;
	return gtk_widget_grab_focus(next);
}

static gboolean popover_focus_first(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (!priv->contents)
		return FALSE;
	GPtrArray *list = g_ptr_array_new();
	collect_popover_focusable(priv->contents, list);
	gboolean ok = FALSE;
	if (list->len > 0)
		ok = gtk_widget_grab_focus(g_ptr_array_index(list, 0));
	g_ptr_array_free(list, TRUE);
	return ok;
}

gboolean dtk_popover_cycle_focus(GtkPopover *popover, gboolean backward)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_cycle_focus_internal(popover, backward, 0, FALSE);
}

gboolean dtk_popover_move_focus(GtkPopover *popover, int delta)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_cycle_focus_internal(popover, FALSE, delta, TRUE);
}

/* ------------------------------------------------------------------ */
/* Activation lifecycle                                                */
/* ------------------------------------------------------------------ */

static void popover_remove_from_window(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (!priv->window)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(priv->window);
	if (wp->overlay)
		dtk_overlay_host_remove(wp->overlay, GTK_WIDGET(popover));
	priv->window = NULL;
}

static void popover_anim_progress_cb(double progress, double elapsed_ms, gpointer data);
static void popover_anim_done_cb(gboolean completed, gpointer data);

static void popover_anim_queue_damage(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidget *widget = GTK_WIDGET(popover);
	if (!priv->window)
		return;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	dtk_widget_queue_damage_rect(GTK_WIDGET(priv->window), ox - 4, oy - 4,
				     w + 8, h + 8);
}

static void popover_anim_drop_layer(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->layer)
		dtk_layer_drop_surface(priv->layer);
	priv->layer_valid = FALSE;
	priv->layer_w = 0;
	priv->layer_h = 0;
}

static void popover_anim_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	GtkPopover *popover = data;
	GtkPopoverPrivate *priv = popover_priv(popover);
	priv->anim_progress = progress;
	popover_anim_queue_damage(popover);
}

static void popover_anim_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	GtkPopover *popover = data;
	GtkPopoverPrivate *priv = popover_priv(popover);
	priv->animating = FALSE;
	priv->anim_progress = 1.0;
	popover_anim_drop_layer(popover);
	popover_anim_queue_damage(popover);
}

static void popover_start_enter_animation(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidget *widget = GTK_WIDGET(popover);
	priv->anim_progress = 1.0;
	priv->animating = FALSE;
	if (!dtk_animations_enabled() || !gtk_widget_get_mapped(widget))
		return;
	if (!priv->timeline) {
		priv->timeline = dtk_timeline_new(widget);
		dtk_timeline_set_progress_func(priv->timeline, popover_anim_progress_cb,
					       popover);
		dtk_timeline_set_done_func(priv->timeline, popover_anim_done_cb, popover);
	}
	priv->animating = TRUE;
	priv->anim_progress = 0.0;
	dtk_timeline_start(priv->timeline, 140, 0.0, 1.0, dtk_ease_out_cubic);
	if (!dtk_timeline_is_active(priv->timeline)) {
		priv->animating = FALSE;
		priv->anim_progress = 1.0;
	}
}

static void popover_emit_closing_ghost(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidget *widget = GTK_WIDGET(popover);
	if (!priv->window || !dtk_animations_enabled() ||
	    !gtk_widget_get_mapped(GTK_WIDGET(priv->window)))
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(priv->window);
	if (!wp->overlay)
		return;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	DtkLayer *layer = dtk_layer_new();
	if (!dtk_layer_capture_widget(layer, w, h, widget, 0, 0)) {
		dtk_layer_unref(layer);
		return;
	}
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	GdkRectangle bounds = GDK_RECTANGLE_INIT(ox, oy, w, h);
	dtk_overlay_host_add_closing_layer(wp->overlay, layer, &bounds, 140, 0.0f, 5.0f,
					   0.96f, 0.0f, 0.0f);
	dtk_layer_unref(layer);
}

static void popover_do_hide(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (!priv->active)
		return;
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->animating = FALSE;
	priv->anim_progress = 1.0;
	popover_emit_closing_ghost(popover);
	popover_anim_drop_layer(popover);
	priv->active = FALSE;
	GtkWindow *window = priv->window;
	GtkWindowPrivate *wp = window ? dtk_window_get_priv(window) : NULL;
	DtkOverlayEntry *entry =
		(wp && wp->overlay) ? dtk_overlay_host_find(wp->overlay, GTK_WIDGET(popover)) :
				      NULL;
	if (entry)
		dtk_overlay_entry_restore_focus(entry);
	if (priv->arrow)
		gtk_widget_set_visible(priv->arrow, FALSE);
	popover_remove_from_window(popover);
	if (window) {
		dtk_window_request_layout(window);
		gtk_widget_queue_draw(GTK_WIDGET(window));
	}
	g_signal_emit(popover, popover_closed_signal, 0);
}

static void popover_do_show(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->active)
		return;
	GtkWidget *widget = GTK_WIDGET(popover);
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (!parent)
		return;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	DtkOverlayEntry *entry =
		wp->overlay ? dtk_overlay_host_add(wp->overlay, DTK_OVERLAY_KIND_POPOVER,
						   widget, DTK_OVERLAY_LAYER_POPOVER,
						   priv->autohide ? DTK_OVERLAY_ENTRY_AUTOHIDE : 0) :
			      NULL;
	priv->window = window;
	priv->active = TRUE;
	priv->final_position = priv->position;
	if (gtk_widget_get_mapped(GTK_WIDGET(window))) {
		if (!gtk_widget_get_realized(widget))
			gtk_widget_realize(widget);
		if (!gtk_widget_get_mapped(widget))
			gtk_widget_map(widget);
	}
	if (entry)
		dtk_overlay_entry_save_focus(entry);
	if (priv->autohide) {
		GtkWidget *target = priv->default_widget;
		if (!target || !popover_widget_focusable(target))
			popover_focus_first(popover);
		else
			gtk_widget_grab_focus(target);
	}
	dtk_window_request_layout(window);
	gtk_widget_queue_draw(GTK_WIDGET(window));
	if (gtk_widget_get_mapped(widget)) {
		dtk_window_request_paint(window);
	}
	popover_start_enter_animation(popover);
}

static void on_popover_show(GtkWidget *widget, gpointer data)
{
	(void)data;
	popover_do_show(GTK_POPOVER(widget));
}

static void on_popover_hide(GtkWidget *widget, gpointer data)
{
	(void)data;
	popover_do_hide(GTK_POPOVER(widget));
}

void dtk_popover_widget_unparented(GtkPopover *popover)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	if (gtk_widget_get_visible(GTK_WIDGET(popover)))
		gtk_widget_set_visible(GTK_WIDGET(popover), FALSE);
	popover_do_hide(popover);
}

/* ------------------------------------------------------------------ */
/* Layout and snapshot                                                 */
/* ------------------------------------------------------------------ */

static gboolean position_is_vertical(GtkPositionType pos)
{
	return pos == GTK_POS_TOP || pos == GTK_POS_BOTTOM;
}

static gboolean popover_placement_rect(GtkPopover *popover, GtkWindow *window,
				       int pw, int ph, int *out_x, int *out_y,
				       GtkPositionType *out_pos, GdkRectangle *out_anchor)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidget *widget = GTK_WIDGET(popover);
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (!parent || !gtk_widget_is_visible(parent))
		return FALSE;
	int root_ox = 0, root_oy = 0;
	dtk_widget_get_root_offset(GTK_WIDGET(window), &root_ox, &root_oy);
	int window_w = gtk_widget_get_width(GTK_WIDGET(window));
	int window_h = gtk_widget_get_height(GTK_WIDGET(window));
	int ax = 0, ay = 0;
	dtk_widget_get_root_offset(parent, &ax, &ay);
	ax -= root_ox;
	ay -= root_oy;
	GdkRectangle anchor = GDK_RECTANGLE_INIT(ax, ay, gtk_widget_get_width(parent),
						 gtk_widget_get_height(parent));
	if (priv->has_pointing_to) {
		anchor.x = ax + priv->pointing_to.x;
		anchor.y = ay + priv->pointing_to.y;
		anchor.width = priv->pointing_to.width > 0 ? priv->pointing_to.width : 1;
		anchor.height = priv->pointing_to.height > 0 ? priv->pointing_to.height : 1;
	}
	if (out_anchor)
		*out_anchor = anchor;
	GtkPositionType pos = priv->position;
	GtkAlign halign = gtk_widget_get_halign(widget);
	GtkAlign valign = gtk_widget_get_valign(widget);
	int margin = POPOVER_MARGIN;
	int max_w = window_w - 2 * margin;
	int max_h = window_h - 2 * margin;
	if (max_w < 1)
		max_w = window_w > 0 ? window_w : 1;
	if (max_h < 1)
		max_h = window_h > 0 ? window_h : 1;
	int w = pw > max_w ? max_w : pw;
	int h = ph > max_h ? max_h : ph;
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;

	int anchor_right = anchor.x + anchor.width;
	int anchor_bottom = anchor.y + anchor.height;
	int space_left = anchor.x - margin;
	int space_right = (window_w - margin) - anchor_right;
	int space_above = anchor.y - margin;
	int space_below = (window_h - margin) - anchor_bottom;
	if (space_left < 0)
		space_left = 0;
	if (space_right < 0)
		space_right = 0;
	if (space_above < 0)
		space_above = 0;
	if (space_below < 0)
		space_below = 0;

	/* Flip to the opposite side when the requested side is too small and
	 * the opposite side has more room. */
	switch (pos) {
	case GTK_POS_BOTTOM:
		if (h > space_below && space_above > space_below)
			pos = GTK_POS_TOP;
		break;
	case GTK_POS_TOP:
		if (h > space_above && space_below > space_above)
			pos = GTK_POS_BOTTOM;
		break;
	case GTK_POS_RIGHT:
		if (w > space_right && space_left > space_right)
			pos = GTK_POS_LEFT;
		break;
	case GTK_POS_LEFT:
		if (w > space_left && space_right > space_left)
			pos = GTK_POS_RIGHT;
		break;
	default:
		break;
	}

	int x = 0, y = 0;
	gboolean ltr = gtk_widget_get_direction(widget) != GTK_TEXT_DIR_RTL;
	switch (pos) {
	case GTK_POS_TOP:
	case GTK_POS_BOTTOM:
		if (halign == GTK_ALIGN_START)
			x = ltr ? anchor.x : anchor_right - w;
		else if (halign == GTK_ALIGN_END)
			x = ltr ? anchor_right - w : anchor.x;
		else
			x = anchor.x + (anchor.width - w) / 2;
		y = pos == GTK_POS_BOTTOM ? anchor_bottom : anchor.y - h;
		break;
	case GTK_POS_LEFT:
	case GTK_POS_RIGHT:
		if (valign == GTK_ALIGN_START)
			y = anchor.y;
		else if (valign == GTK_ALIGN_END)
			y = anchor_bottom - h;
		else
			y = anchor.y + (anchor.height - h) / 2;
		x = pos == GTK_POS_RIGHT ? anchor_right : anchor.x - w;
		break;
	default:
		break;
	}
	x += priv->offset_x;
	y += priv->offset_y;
	if (w <= window_w - 2 * margin) {
		if (x < margin)
			x = margin;
		if (x + w > window_w - margin)
			x = window_w - margin - w;
	} else {
		x = 0;
	}
	if (h <= window_h - 2 * margin) {
		if (y < margin)
			y = margin;
		if (y + h > window_h - margin)
			y = window_h - margin - h;
	} else {
		y = 0;
	}
	*out_x = x;
	*out_y = y;
	*out_pos = pos;
	return TRUE;
}

void dtk_popover_layout(GtkPopover *popover, GtkWindow *window)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidget *widget = GTK_WIDGET(popover);
	if (!priv->active || !gtk_widget_get_visible(widget))
		return;
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (!parent || !gtk_widget_is_visible(parent)) {
		gtk_widget_set_visible(widget, FALSE);
		return;
	}
	GdkSurface *surface = dtk_window_get_surface(window);
	if (!surface)
		return;
	if (gtk_widget_get_mapped(GTK_WIDGET(window))) {
		if (!gtk_widget_get_realized(widget))
			gtk_widget_realize(widget);
		if (!gtk_widget_get_mapped(widget))
			gtk_widget_map(widget);
	}
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(widget, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(widget, GTK_ORIENTATION_VERTICAL, nat_w > 0 ? nat_w : -1, &min_h,
			   &nat_h, NULL, NULL);
	int root_ox = 0, root_oy = 0;
	dtk_widget_get_root_offset(GTK_WIDGET(window), &root_ox, &root_oy);
	int ax = 0, ay = 0;
	dtk_widget_get_root_offset(parent, &ax, &ay);
	ax -= root_ox;
	ay -= root_oy;

	/* Use the natural size where it fits; clamp to the window otherwise. The
	 * scroller inside lets tall contents scroll when height is constrained. */
	int window_w = gtk_widget_get_width(GTK_WIDGET(window));
	int window_h = gtk_widget_get_height(GTK_WIDGET(window));
	int pw = nat_w > 0 ? nat_w : min_w;
	int ph = nat_h > 0 ? nat_h : min_h;
	int max_w = window_w - 2 * POPOVER_MARGIN;
	int max_h = window_h - 2 * POPOVER_MARGIN;
	if (max_w < 1)
		max_w = window_w > 0 ? window_w : 1;
	if (max_h < 1)
		max_h = window_h > 0 ? window_h : 1;
	if (pw > max_w)
		pw = max_w;
	if (ph > max_h)
		ph = max_h;
	if (pw < 1)
		pw = 1;
	if (ph < 1)
		ph = 1;
	if (min_w > 0 && pw < min_w && min_w <= max_w)
		pw = min_w;

	int x = 0, y = 0;
	GtkPositionType final_pos = priv->position;
	GdkRectangle anchor = { 0 };
	if (!popover_placement_rect(popover, window, pw, ph, &x, &y, &final_pos,
				    &anchor)) {
		gtk_widget_set_visible(widget, FALSE);
		return;
	}
	priv->final_position = final_pos;

	const DtkCssStyle *content_css = priv->contents ? dtk_widget_get_css_style(priv->contents) : NULL;
	int sh_l = 0, sh_t = 0, sh_r = 0, sh_b = 0;
	dtk_css_shadow_extents(content_css, &sh_l, &sh_t, &sh_r, &sh_b);
	int tail = priv->has_arrow ? TAIL_HEIGHT : 0;
	int content_x = sh_l;
	int content_y = sh_t;
	int content_w = pw - sh_l - sh_r;
	int content_h = ph - sh_t - sh_b;
	switch (final_pos) {
	case GTK_POS_BOTTOM:
		content_y += tail;
		content_h -= tail;
		break;
	case GTK_POS_TOP:
		content_h -= tail;
		break;
	case GTK_POS_RIGHT:
		content_x += tail;
		content_w -= tail;
		break;
	case GTK_POS_LEFT:
		content_w -= tail;
		break;
	default:
		break;
	}
	if (content_w < 0)
		content_w = 0;
	if (content_h < 0)
		content_h = 0;

	GtkAllocation alloc = GDK_RECTANGLE_INIT(x - ax, y - ay, pw, ph);
	int old_w = gtk_widget_get_width(widget);
	int old_h = gtk_widget_get_height(widget);
	int old_root_x = 0, old_root_y = 0;
	dtk_widget_get_root_offset(widget, &old_root_x, &old_root_y);
	gtk_widget_size_allocate(widget, &alloc, -1);
	if (priv->contents) {
		GtkAllocation ca = GDK_RECTANGLE_INIT(content_x, content_y, content_w,
						      content_h);
		gtk_widget_size_allocate(priv->contents, &ca, -1);
	}

	/* Position the arrow along the edge facing the anchor. */
	if (priv->arrow) {
		if (priv->has_arrow) {
			int tip_pos;
			float radius = content_css && (content_css->radius_set ||
						       content_css->radius > 0.0f) ?
					       content_css->radius :
					       8.0f;
			if (position_is_vertical(final_pos)) {
				tip_pos = (int)lroundf((float)(anchor.x + anchor.width / 2) - x);
				int lo = content_x + (int)ceilf(radius) + TAIL_GAP_WIDTH / 2;
				int hi = content_x + content_w - (int)ceilf(radius) -
					 TAIL_GAP_WIDTH / 2;
				if (lo > hi)
					tip_pos = content_x + content_w / 2;
				else if (tip_pos < lo)
					tip_pos = lo;
				else if (tip_pos > hi)
					tip_pos = hi;
			} else {
				tip_pos = (int)lroundf((float)(anchor.y + anchor.height / 2) - y);
				int lo = content_y + (int)ceilf(radius) + TAIL_GAP_WIDTH / 2;
				int hi = content_y + content_h - (int)ceilf(radius) -
					 TAIL_GAP_WIDTH / 2;
				if (lo > hi)
					tip_pos = content_y + content_h / 2;
				else if (tip_pos < lo)
					tip_pos = lo;
				else if (tip_pos > hi)
					tip_pos = hi;
			}
			GtkAllocation aa;
			switch (final_pos) {
			case GTK_POS_BOTTOM:
				aa = GDK_RECTANGLE_INIT(tip_pos - TAIL_GAP_WIDTH / 2,
							sh_t, TAIL_GAP_WIDTH, tail + 1);
				break;
			case GTK_POS_TOP:
				aa = GDK_RECTANGLE_INIT(tip_pos - TAIL_GAP_WIDTH / 2,
							ph - sh_b - tail - 1,
							TAIL_GAP_WIDTH, tail + 1);
				break;
			case GTK_POS_RIGHT:
				aa = GDK_RECTANGLE_INIT(sh_l, tip_pos - TAIL_GAP_WIDTH / 2,
							tail + 1, TAIL_GAP_WIDTH);
				break;
			case GTK_POS_LEFT:
			default:
				aa = GDK_RECTANGLE_INIT(pw - sh_r - tail - 1,
							tip_pos - TAIL_GAP_WIDTH / 2,
							tail + 1, TAIL_GAP_WIDTH);
				break;
			}
			if (aa.x < 0)
				aa.x = 0;
			if (aa.y < 0)
				aa.y = 0;
			dtk_popover_arrow_set_position(priv->arrow, final_pos);
			gtk_widget_set_visible(priv->arrow, TRUE);
			gtk_widget_size_allocate(priv->arrow, &aa, -1);
		} else {
			gtk_widget_set_visible(priv->arrow, FALSE);
		}
	}

	if (old_w != pw || old_h != ph || old_root_x != x + root_ox ||
	    old_root_y != y + root_oy) {
		GdkRectangle old_rect = GDK_RECTANGLE_INIT(old_root_x, old_root_y, old_w, old_h);
		GdkRectangle new_rect = GDK_RECTANGLE_INIT(x + root_ox, y + root_oy, pw, ph);
		if (old_w > 0 && old_h > 0)
			dtk_gdk_surface_add_damage(surface, &old_rect);
		dtk_gdk_surface_add_damage(surface, &new_rect);
		GtkWindowPrivate *wp = dtk_window_get_priv(window);
		wp->needs_paint = TRUE;
		gdk_surface_queue_render(surface);
	}
}

static void popover_render_local(GtkPopover *popover, GtkSnapshot *snapshot)
{
	GtkWidget *widget = GTK_WIDGET(popover);
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidgetPrivate *cp = dtk_widget_get_priv(widget);
	int w = cp->allocation.width;
	int h = cp->allocation.height;
	if (w <= 0 || h <= 0)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);

	/* Paint an optional custom root background (e.g. app CSS targeting
	 * `popover` directly); the default theme keeps the root transparent. */
	if (css->background != 0 || dtk_css_border_top(css) > 0)
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->contents)
		gtk_widget_snapshot_child(widget, priv->contents, snapshot);
	if (priv->arrow && priv->has_arrow && gtk_widget_get_visible(priv->arrow))
		gtk_widget_snapshot_child(widget, priv->arrow, snapshot);
}

static void gtk_popover_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	/* Local-coordinate snapshot used when the popover is captured into a
	 * layer or snapshotted as a regular child. */
	popover_render_local(GTK_POPOVER(widget), snapshot);
}

void dtk_popover_snapshot(GtkPopover *popover, GtkSnapshot *snapshot)
{
	GtkWidget *widget = GTK_WIDGET(popover);
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidgetPrivate *cp = dtk_widget_get_priv(widget);
	if (!(cp->flags & DTK_WIDGET_FLAG_VISIBLE))
		return;
	int w = cp->allocation.width;
	int h = cp->allocation.height;
	if (w <= 0 || h <= 0)
		return;
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	float base_opacity = cp->opacity * css->opacity;

	gtk_snapshot_save(snapshot);
	gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT((float)ox, (float)oy));

	if (priv->animating && !priv->layer_capturing) {
		double p = priv->anim_progress;
		if (p < 0.0)
			p = 0.0;
		if (p > 1.0)
			p = 1.0;
		float opacity = base_opacity * (float)p;
		if (opacity <= 0.0f) {
			gtk_snapshot_restore(snapshot);
			return;
		}
		if (!priv->layer)
			priv->layer = dtk_layer_new();
		if (!priv->layer_valid || priv->layer_w != w || priv->layer_h != h) {
			priv->layer_capturing = TRUE;
			priv->layer_valid = dtk_layer_capture_widget(priv->layer, w, h,
								     widget, 0, 0);
			priv->layer_capturing = FALSE;
			priv->layer_w = w;
			priv->layer_h = h;
		}
		if (priv->layer_valid && dtk_layer_get_surface(priv->layer)) {
			float scale = (float)(0.94 + 0.06 * p);
			float sw = (float)w * scale;
			float sh = (float)h * scale;
			float x = ((float)w - sw) * 0.5f;
			float y = ((float)h - sh) * 0.5f + (float)((1.0 - p) * 4.0);
			gtk_snapshot_push_clip(snapshot,
				&GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h));
			dtk_snapshot_append_layer(snapshot, priv->layer, x, y, scale, scale,
					  opacity);
			gtk_snapshot_pop(snapshot);
			gtk_snapshot_restore(snapshot);
			return;
		}
		gtk_snapshot_push_clip(snapshot,
			&GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h));
		gtk_snapshot_push_opacity(snapshot, opacity);
		gtk_snapshot_translate(snapshot,
			&GRAPHENE_POINT_INIT(0.0f, (float)((1.0 - p) * 4.0)));
		popover_render_local(popover, snapshot);
		gtk_snapshot_pop(snapshot);
		gtk_snapshot_pop(snapshot);
		gtk_snapshot_restore(snapshot);
		return;
	}
	if (base_opacity <= 0.0f) {
		gtk_snapshot_restore(snapshot);
		return;
	}
	if (base_opacity < 1.0f)
		gtk_snapshot_push_opacity(snapshot, base_opacity);
	popover_render_local(popover, snapshot);
	if (base_opacity < 1.0f)
		gtk_snapshot_pop(snapshot);
	gtk_snapshot_restore(snapshot);
}

gboolean dtk_popover_get_root_bounds(GtkPopover *popover, GdkRectangle *out)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	g_return_val_if_fail(out != NULL, FALSE);
	GtkWidget *widget = GTK_WIDGET(popover);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE))
		return FALSE;
	int w = priv->allocation.width, h = priv->allocation.height;
	if (w <= 0 || h <= 0)
		return FALSE;
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	*out = GDK_RECTANGLE_INIT(ox, oy, w, h);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Keyboard handling                                                   */
/* ------------------------------------------------------------------ */

static void popover_activate_default_impl(GtkPopover *popover)
{
	GtkPopoverPrivate *priv = popover_priv(popover);
	GtkWidget *widget = GTK_WIDGET(popover);
	if (priv->default_widget && gtk_widget_is_sensitive(priv->default_widget)) {
		gtk_widget_activate(priv->default_widget);
		return;
	}
	GtkWindow *window = dtk_widget_get_window(widget);
	GtkWidget *focus = window ? gtk_window_get_focus(window) : NULL;
	if (focus && focus != widget && gtk_widget_is_ancestor(focus, widget))
		gtk_widget_activate(focus);
}

static void popover_activate_default_class(GtkPopover *popover)
{
	popover_activate_default_impl(popover);
}

static gboolean popover_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkPopover *popover = GTK_POPOVER(widget);
	GdkEventType type = gdk_event_get_event_type(event);
	guint keyval = gdk_key_event_get_keyval(event);
	if (type == GDK_KEY_RELEASE) {
		if (keyval == GDK_KEY_Alt_L || keyval == GDK_KEY_Alt_R)
			gtk_popover_set_mnemonics_visible(popover, FALSE);
		return FALSE;
	}
	if (type != GDK_KEY_PRESS)
		return FALSE;
	if (keyval == GDK_KEY_Alt_L || keyval == GDK_KEY_Alt_R) {
		gtk_popover_set_mnemonics_visible(popover, TRUE);
		return FALSE;
	}
	if (keyval == GDK_KEY_Escape) {
		gtk_popover_popdown(popover);
		return TRUE;
	}
	if (GTK_IS_POPOVER_MENU(widget) && dtk_popover_menu_handle_key(widget, event))
		return TRUE;
	if (keyval == GDK_KEY_Down || keyval == GDK_KEY_Right || keyval == GDK_KEY_Tab) {
		return dtk_popover_cycle_focus(popover, FALSE);
	}
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_Left ||
	    keyval == GDK_KEY_ISO_Left_Tab) {
		return dtk_popover_cycle_focus(popover, TRUE);
	}
	if (keyval == GDK_KEY_Home)
		return dtk_popover_move_focus(popover, 0);
	if (keyval == GDK_KEY_End)
		return dtk_popover_move_focus(popover, -1);
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter || keyval == GDK_KEY_space) {
		g_signal_emit_by_name(popover, "activate-default");
		return TRUE;
	}
	return FALSE;
}

gboolean dtk_popover_handle_key(GtkPopover *popover, GdkEvent *event)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_key_handler(GTK_WIDGET(popover), event, NULL);
}

gboolean dtk_popover_is_autohide(GtkPopover *popover)
{
	return popover ? popover_priv(popover)->autohide : FALSE;
}

gboolean dtk_popover_is_popped(GtkPopover *popover)
{
	return popover && popover_priv(popover)->active;
}

/* ------------------------------------------------------------------ */
/* Child / contents layout                                             */
/* ------------------------------------------------------------------ */

static void gtk_popover_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *minimum_baseline,
				int *natural_baseline)
{
	GtkPopoverPrivate *priv = popover_priv(GTK_POPOVER(widget));
	int min = 0, nat = 0;
	const DtkCssStyle *content_css =
		priv->contents ? dtk_widget_get_css_style(priv->contents) : NULL;
	int sh_l = 0, sh_t = 0, sh_r = 0, sh_b = 0;
	dtk_css_shadow_extents(content_css, &sh_l, &sh_t, &sh_r, &sh_b);
	int tail = priv->has_arrow ? TAIL_HEIGHT : 0;
	int content_for = for_size;
	if (content_for >= 0) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL)
			content_for -= sh_l + sh_r;
		else
			content_for -= sh_t + sh_b;
		if (content_for >= 0) {
			if (position_is_vertical(priv->position) &&
			    orientation == GTK_ORIENTATION_VERTICAL)
				content_for -= tail;
			else if (!position_is_vertical(priv->position) &&
				 orientation == GTK_ORIENTATION_HORIZONTAL)
				content_for -= tail;
		}
	}
	if (content_for < 0)
		content_for = -1;
	if (priv->contents && gtk_widget_get_visible(priv->contents))
		gtk_widget_measure(priv->contents, orientation, content_for, &min, &nat, NULL,
				   NULL);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min += sh_l + sh_r;
		nat += sh_l + sh_r;
		if (!position_is_vertical(priv->position)) {
			min += tail;
			nat += tail;
		}
	} else {
		min += sh_t + sh_b;
		nat += sh_t + sh_b;
		if (position_is_vertical(priv->position)) {
			min += tail;
			nat += tail;
		}
	}
	if (min < 1)
		min = 1;
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_popover_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)widget;
	(void)width;
	(void)height;
	(void)baseline;
	/* Children are positioned by dtk_popover_layout() so the arrow and
	 * contents can be placed independent of the generic bin layout. */
}

static gboolean popover_contains(GtkWidget *widget, double x, double y)
{
	(void)widget;
	(void)x;
	(void)y;
	/* The popover root captures all pointer input within its surface so
	 * clicks never leak through to the window below. */
	return TRUE;
}

static gboolean popover_pointer_press(GtkWidget *widget, double x, double y)
{
	return gtk_widget_contains(widget, x, y) ? TRUE : FALSE;
}

static gboolean popover_pointer_release(GtkWidget *widget, double x, double y)
{
	return gtk_widget_contains(widget, x, y) ? TRUE : FALSE;
}

static gboolean popover_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)widget;
	(void)x;
	(void)y;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void gtk_popover_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkPopover *popover = GTK_POPOVER(object);
	switch (prop_id) {
	case PROP_POPOVER_CHILD:
		gtk_popover_set_child(popover, g_value_get_object(value));
		break;
	case PROP_POPOVER_POINTING_TO:
		gtk_popover_set_pointing_to(popover, g_value_get_boxed(value));
		break;
	case PROP_POPOVER_POSITION:
		gtk_popover_set_position(popover, (GtkPositionType)g_value_get_int(value));
		break;
	case PROP_POPOVER_AUTOHIDE:
		gtk_popover_set_autohide(popover, g_value_get_boolean(value));
		break;
	case PROP_POPOVER_HAS_ARROW:
		gtk_popover_set_has_arrow(popover, g_value_get_boolean(value));
		break;
	case PROP_POPOVER_MNEMONICS_VISIBLE:
		gtk_popover_set_mnemonics_visible(popover, g_value_get_boolean(value));
		break;
	case PROP_POPOVER_CASCADE_POPDOWN:
		gtk_popover_set_cascade_popdown(popover, g_value_get_boolean(value));
		break;
	case PROP_POPOVER_DEFAULT_WIDGET:
		gtk_popover_set_default_widget(popover, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_popover_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkPopover *popover = GTK_POPOVER(object);
	GtkPopoverPrivate *priv = popover_priv(popover);
	switch (prop_id) {
	case PROP_POPOVER_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PROP_POPOVER_POINTING_TO:
		g_value_set_boxed(value, &priv->pointing_to);
		break;
	case PROP_POPOVER_POSITION:
		g_value_set_int(value, (int)priv->position);
		break;
	case PROP_POPOVER_AUTOHIDE:
		g_value_set_boolean(value, priv->autohide);
		break;
	case PROP_POPOVER_HAS_ARROW:
		g_value_set_boolean(value, priv->has_arrow);
		break;
	case PROP_POPOVER_MNEMONICS_VISIBLE:
		g_value_set_boolean(value, priv->mnemonics_visible);
		break;
	case PROP_POPOVER_CASCADE_POPDOWN:
		g_value_set_boolean(value, priv->cascade_popdown);
		break;
	case PROP_POPOVER_DEFAULT_WIDGET:
		g_value_set_object(value, priv->default_widget);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_popover_dispose(GObject *object)
{
	GtkPopover *popover = GTK_POPOVER(object);
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	if (priv->layer) {
		dtk_layer_unref(priv->layer);
		priv->layer = NULL;
	}
	priv->animating = FALSE;
	if (gtk_widget_get_visible(GTK_WIDGET(popover)))
		gtk_widget_set_visible(GTK_WIDGET(popover), FALSE);
	popover_do_hide(popover);
	if (priv->default_widget) {
		g_object_remove_weak_pointer(G_OBJECT(priv->default_widget),
					     (gpointer *)&priv->default_widget);
		priv->default_widget = NULL;
	}
	priv->child = NULL;
	if (priv->arrow) {
		GtkWidget *arrow = priv->arrow;
		priv->arrow = NULL;
		gtk_widget_unparent(arrow);
	}
	if (priv->scroller) {
		GtkWidget *scroller = priv->scroller;
		priv->scroller = NULL;
		gtk_widget_unparent(scroller);
	}
	if (priv->contents) {
		GtkWidget *contents = priv->contents;
		priv->contents = NULL;
		gtk_widget_unparent(contents);
	}
	G_OBJECT_CLASS(gtk_popover_parent_class)->dispose(object);
}

static void gtk_popover_class_init(GtkPopoverClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_popover_set_property;
	object_class->get_property = gtk_popover_get_property;
	object_class->dispose = gtk_popover_dispose;
	widget_class->measure = gtk_popover_measure;
	widget_class->size_allocate = gtk_popover_size_allocate;
	widget_class->snapshot = gtk_popover_snapshot;
	widget_class->contains = popover_contains;
	widget_class->pointer_press = popover_pointer_press;
	widget_class->pointer_release = popover_pointer_release;
	widget_class->pointer_motion = popover_pointer_motion;
	gtk_widget_class_set_css_name(widget_class, "popover");
	dtk_widget_class_set_overlay(widget_class, TRUE);

	popover_props[PROP_POPOVER_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_POINTING_TO] =
		g_param_spec_boxed("pointing-to", "Pointing to", "Pointing-to rectangle",
				   GDK_TYPE_RECTANGLE, G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_POSITION] =
		g_param_spec_int("position", "Position", "Preferred position", 0, 3, GTK_POS_BOTTOM,
				 G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_AUTOHIDE] =
		g_param_spec_boolean("autohide", "Autohide", "Dismiss on outside clicks", TRUE,
				     G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_HAS_ARROW] =
		g_param_spec_boolean("has-arrow", "Has arrow", "Draw an arrow", TRUE,
				     G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_MNEMONICS_VISIBLE] =
		g_param_spec_boolean("mnemonics-visible", "Mnemonics visible",
				     "Whether mnemonics are visible", FALSE, G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_CASCADE_POPDOWN] =
		g_param_spec_boolean("cascade-popdown", "Cascade popdown",
				     "Close parent popover when closed", FALSE, G_PARAM_READWRITE);
	popover_props[PROP_POPOVER_DEFAULT_WIDGET] =
		g_param_spec_object("default-widget", "Default widget", "Default widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_POPOVER_PROPS, popover_props);

	popover_closed_signal =
		g_signal_new("closed", GTK_TYPE_POPOVER, G_SIGNAL_RUN_LAST,
			     (guint)G_STRUCT_OFFSET(GtkPopoverClass, closed), NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	klass->activate_default = popover_activate_default_class;
	g_signal_new("activate-default", GTK_TYPE_POPOVER, G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
		     (guint)G_STRUCT_OFFSET(GtkPopoverClass, activate_default), NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
}

static void gtk_popover_init(GtkPopover *self)
{
	GtkPopoverPrivate *priv = popover_priv(self);
	priv->position = GTK_POS_BOTTOM;
	priv->final_position = GTK_POS_BOTTOM;
	priv->autohide = TRUE;
	priv->has_arrow = TRUE;
	priv->mnemonics_visible = FALSE;
	priv->cascade_popdown = FALSE;
	GtkWidget *widget = GTK_WIDGET(self);
	gtk_widget_set_visible(widget, FALSE);
	gtk_widget_add_css_class(widget, "background");

	priv->contents = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_css_name(priv->contents, "contents");
	gtk_widget_set_can_target(priv->contents, FALSE);
	gtk_widget_set_parent(priv->contents, widget);

	priv->scroller = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(priv->scroller),
				       GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_parent(priv->scroller, priv->contents);

	priv->arrow = g_object_new(dtk_popover_arrow_get_type(), NULL);
	gtk_widget_set_parent(priv->arrow, widget);

	dtk_widget_set_key_handler(widget, popover_key_handler, NULL);
	g_signal_connect(self, "show", G_CALLBACK(on_popover_show), NULL);
	g_signal_connect(self, "hide", G_CALLBACK(on_popover_hide), NULL);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_popover_new(void)
{
	return g_object_new(GTK_TYPE_POPOVER, NULL);
}

void gtk_popover_set_child(GtkPopover *popover, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	g_return_if_fail(child == NULL || GTK_IS_WIDGET(child));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (priv->child_is_scrolled) {
			if (gtk_widget_get_parent(old))
				gtk_widget_unparent(old);
		} else if (priv->scroller &&
			   gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(priv->scroller)) == old) {
			gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(priv->scroller), NULL);
		} else if (gtk_widget_get_parent(old)) {
			gtk_widget_unparent(old);
		}
	}
	priv->child = child;
	if (child) {
		gboolean is_sw = GTK_IS_SCROLLED_WINDOW(child);
		priv->child_is_scrolled = is_sw;
		if (is_sw) {
			gtk_widget_set_visible(priv->scroller, FALSE);
			if (gtk_widget_get_parent(child) == NULL)
				gtk_widget_set_parent(child, priv->contents);
		} else {
			gtk_widget_set_visible(priv->scroller, TRUE);
			if (gtk_widget_get_parent(child) == NULL)
				gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(priv->scroller),
							      child);
		}
	}
	if (popover_props[PROP_POPOVER_CHILD])
		g_object_notify_by_pspec(G_OBJECT(popover), popover_props[PROP_POPOVER_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(popover));
	gtk_widget_queue_draw(GTK_WIDGET(popover));
}

GtkWidget *gtk_popover_get_child(GtkPopover *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), NULL);
	return popover_priv(popover)->child;
}

void gtk_popover_set_pointing_to(GtkPopover *popover, const GdkRectangle *rect)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	gboolean had = priv->has_pointing_to;
	if (rect) {
		priv->pointing_to = *rect;
		if (priv->pointing_to.width < 1)
			priv->pointing_to.width = 1;
		if (priv->pointing_to.height < 1)
			priv->pointing_to.height = 1;
		priv->has_pointing_to = TRUE;
	} else {
		priv->has_pointing_to = FALSE;
	}
	if (popover_props[PROP_POPOVER_POINTING_TO])
		g_object_notify_by_pspec(G_OBJECT(popover), popover_props[PROP_POPOVER_POINTING_TO]);
	if (priv->active && (had != priv->has_pointing_to)) {
		GtkWindow *window = priv->window;
		if (window) {
			dtk_window_request_layout(window);
			gtk_widget_queue_draw(GTK_WIDGET(popover));
		}
	} else if (priv->active && priv->window) {
		dtk_window_request_layout(priv->window);
	}
}

gboolean gtk_popover_get_pointing_to(GtkPopover *popover, GdkRectangle *rect)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	g_return_val_if_fail(rect != NULL, FALSE);
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->has_pointing_to) {
		*rect = priv->pointing_to;
	} else {
		GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(popover));
		*rect = GDK_RECTANGLE_INIT(0, 0, parent ? gtk_widget_get_width(parent) : 0,
					   parent ? gtk_widget_get_height(parent) : 0);
	}
	return priv->has_pointing_to;
}

void gtk_popover_set_position(GtkPopover *popover, GtkPositionType position)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (position < GTK_POS_LEFT || position > GTK_POS_BOTTOM)
		return;
	if (priv->position == position)
		return;
	priv->position = position;
	if (popover_props[PROP_POPOVER_POSITION])
		g_object_notify_by_pspec(G_OBJECT(popover), popover_props[PROP_POPOVER_POSITION]);
	gtk_widget_queue_resize(GTK_WIDGET(popover));
	if (priv->active && priv->window)
		dtk_window_request_layout(priv->window);
}

GtkPositionType gtk_popover_get_position(GtkPopover *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), GTK_POS_BOTTOM);
	return popover_priv(popover)->position;
}

void gtk_popover_set_autohide(GtkPopover *popover, gboolean autohide)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->autohide == (autohide != FALSE))
		return;
	priv->autohide = autohide != FALSE;
	if (popover_props[PROP_POPOVER_AUTOHIDE])
		g_object_notify_by_pspec(G_OBJECT(popover), popover_props[PROP_POPOVER_AUTOHIDE]);
}

gboolean gtk_popover_get_autohide(GtkPopover *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_priv(popover)->autohide;
}

void gtk_popover_set_has_arrow(GtkPopover *popover, gboolean has_arrow)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	has_arrow = has_arrow != FALSE;
	if (priv->has_arrow == has_arrow)
		return;
	priv->has_arrow = has_arrow;
	if (popover_props[PROP_POPOVER_HAS_ARROW])
		g_object_notify_by_pspec(G_OBJECT(popover), popover_props[PROP_POPOVER_HAS_ARROW]);
	gtk_widget_queue_resize(GTK_WIDGET(popover));
	if (priv->active && priv->window)
		dtk_window_request_layout(priv->window);
	gtk_widget_queue_draw(GTK_WIDGET(popover));
}

gboolean gtk_popover_get_has_arrow(GtkPopover *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_priv(popover)->has_arrow;
}

void gtk_popover_set_mnemonics_visible(GtkPopover *popover, gboolean mnemonics_visible)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	mnemonics_visible = mnemonics_visible != FALSE;
	if (priv->mnemonics_visible == mnemonics_visible)
		return;
	priv->mnemonics_visible = mnemonics_visible;
	if (popover_props[PROP_POPOVER_MNEMONICS_VISIBLE])
		g_object_notify_by_pspec(G_OBJECT(popover),
					 popover_props[PROP_POPOVER_MNEMONICS_VISIBLE]);
	gtk_widget_queue_draw(GTK_WIDGET(popover));
}

gboolean gtk_popover_get_mnemonics_visible(GtkPopover *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_priv(popover)->mnemonics_visible;
}

void gtk_popover_popup(GtkPopover *popover)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	if (!gtk_widget_get_parent(GTK_WIDGET(popover)))
		return;
	if (!gtk_widget_get_visible(GTK_WIDGET(popover)))
		gtk_widget_set_visible(GTK_WIDGET(popover), TRUE);
	else
		popover_do_show(popover);
}

static void popover_cascade_popdown(GtkPopover *popover)
{
	if (!gtk_popover_get_autohide(popover))
		return;
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(popover));
	while (parent && !GTK_IS_POPOVER(parent))
		parent = gtk_widget_get_parent(parent);
	if (parent && GTK_IS_POPOVER(parent)) {
		GtkPopover *parent_popover = GTK_POPOVER(parent);
		if (gtk_popover_get_cascade_popdown(parent_popover))
			gtk_popover_popdown(parent_popover);
	}
}

void gtk_popover_popdown(GtkPopover *popover)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	gboolean was_visible = gtk_widget_get_visible(GTK_WIDGET(popover));
	gboolean was_active = popover_priv(popover)->active;
	if (!was_visible && !was_active)
		return;
	if (was_visible)
		gtk_widget_set_visible(GTK_WIDGET(popover), FALSE);
	popover_do_hide(popover);
	if (was_visible || was_active)
		popover_cascade_popdown(popover);
}

void gtk_popover_set_offset(GtkPopover *popover, int x_offset, int y_offset)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->offset_x == x_offset && priv->offset_y == y_offset)
		return;
	priv->offset_x = x_offset;
	priv->offset_y = y_offset;
	if (priv->active && priv->window) {
		dtk_window_request_layout(priv->window);
		gtk_widget_queue_draw(GTK_WIDGET(popover));
	}
}

void gtk_popover_get_offset(GtkPopover *popover, int *x_offset, int *y_offset)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (x_offset)
		*x_offset = priv->offset_x;
	if (y_offset)
		*y_offset = priv->offset_y;
}

void gtk_popover_set_cascade_popdown(GtkPopover *popover, gboolean cascade_popdown)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->cascade_popdown == (cascade_popdown != FALSE))
		return;
	priv->cascade_popdown = cascade_popdown != FALSE;
	if (popover_props[PROP_POPOVER_CASCADE_POPDOWN])
		g_object_notify_by_pspec(G_OBJECT(popover),
					 popover_props[PROP_POPOVER_CASCADE_POPDOWN]);
}

gboolean gtk_popover_get_cascade_popdown(GtkPopover *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER(popover), FALSE);
	return popover_priv(popover)->cascade_popdown;
}

void gtk_popover_set_default_widget(GtkPopover *popover, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->default_widget == widget)
		return;
	if (priv->default_widget) {
		g_object_remove_weak_pointer(G_OBJECT(priv->default_widget),
					     (gpointer *)&priv->default_widget);
		priv->default_widget = NULL;
	}
	if (widget) {
		priv->default_widget = widget;
		g_object_add_weak_pointer(G_OBJECT(widget), (gpointer *)&priv->default_widget);
	}
	if (popover_props[PROP_POPOVER_DEFAULT_WIDGET])
		g_object_notify_by_pspec(G_OBJECT(popover),
					 popover_props[PROP_POPOVER_DEFAULT_WIDGET]);
}

void gtk_popover_present(GtkPopover *popover)
{
	g_return_if_fail(GTK_IS_POPOVER(popover));
	GtkPopoverPrivate *priv = popover_priv(popover);
	if (priv->active && priv->window) {
		dtk_window_request_layout(priv->window);
		gtk_widget_queue_draw(GTK_WIDGET(popover));
	}
}

void dtk_popover_parent_context_changed(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->overlays; l; l = l->next) {
		GtkWidget *overlay = l->data;
		if (!GTK_IS_POPOVER(overlay))
			continue;
		GtkPopover *popover = GTK_POPOVER(overlay);
		GtkPopoverPrivate *pp = popover_priv(popover);
		if (pp->active && pp->window)
			dtk_window_request_layout(pp->window);
	}
}
