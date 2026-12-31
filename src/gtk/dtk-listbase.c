/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal shared base for GtkListView and GtkColumnView.
 *
 * Implements row recycling/virtualization, per-position height cache with
 * stable offsets, selection-model synchronization, cursor/focus/keyboard
 * navigation, click/double-click activation through GtkGestureClick, row
 * pool management, scroll integration with a parent GtkScrolledWindow or
 * GtkViewport, sticky header layout and extensible subclass hooks.
 */
#include "dtk-listbase-private.h"
#include "gtk-widgets-private.h"
#include "gtkeventcontroller-private.h"

#include <gtk/gtkcolumnview.h>
#include <gtk/gtkgestureclick.h>
#include <gtk/gtkeventcontrollerfocus.h>

#include <gtk/gtkscrolledwindow.h>
#include <gtk/gtkviewport.h>

#include <math.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Generic cell widget (CSS node "cell")                               */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidgetClass parent_class;
} DtkListCellClass;

G_DEFINE_TYPE(DtkListCell, dtk_list_cell, GTK_TYPE_WIDGET)

static void dtk_list_cell_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				  int *minimum, int *natural, int *minimum_baseline,
				  int *natural_baseline)
{
	DtkListCell *self = (DtkListCell *)widget;
	GtkWidget *child = self->listitem ? gtk_list_item_get_child(self->listitem) : NULL;
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int cmin = 0, cnat = 0;
	if (child && gtk_widget_should_layout(child)) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			gtk_widget_measure(child, orientation, -1, &cmin, &cnat, NULL, NULL);
		} else {
			int inner = for_size > 0 ? for_size - pl - pr : -1;
			if (inner < 0)
				inner = 0;
			gtk_widget_measure(child, orientation, for_size > 0 ? inner : -1, &cmin,
					   &cnat, NULL, NULL);
		}
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = cmin + pl + pr;
		*natural = cnat + pl + pr;
	} else {
		*minimum = cmin + pt + pb;
		*natural = cnat + pt + pb;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void dtk_list_cell_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkListCell *self = (DtkListCell *)widget;
	GtkWidget *child = self->listitem ? gtk_list_item_get_child(self->listitem) : NULL;
	if (!child || !gtk_widget_should_layout(child))
		return;
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int cw = width - pl - pr;
	int ch = height - pt - pb;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, child, pl, pt, cw, ch, -1);
}

static void dtk_list_cell_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkListCell *self = (DtkListCell *)widget;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	GtkWidget *child = self->listitem ? gtk_list_item_get_child(self->listitem) : NULL;
	if (child)
		gtk_widget_snapshot_child(widget, child, snapshot);
}

static void dtk_list_cell_dispose(GObject *object)
{
	DtkListCell *self = (DtkListCell *)object;
	if (self->listitem) {
		GtkListItem *item = self->listitem;
		self->listitem = NULL;
		g_object_unref(item);
	}
	G_OBJECT_CLASS(dtk_list_cell_parent_class)->dispose(object);
}

static void dtk_list_cell_class_init(DtkListCellClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = dtk_list_cell_dispose;
	widget_class->measure = dtk_list_cell_measure;
	widget_class->size_allocate = dtk_list_cell_size_allocate;
	widget_class->snapshot = dtk_list_cell_snapshot;
	gtk_widget_class_set_css_name(widget_class, "cell");
}

static void dtk_list_cell_init(DtkListCell *self)
{
	self->listitem = NULL;
	gtk_widget_add_css_class(GTK_WIDGET(self), "cell");
}

GtkWidget *dtk_list_cell_new(GtkListItem *listitem)
{
	DtkListCell *self = g_object_new(DTK_TYPE_LIST_CELL, NULL);
	if (listitem)
		self->listitem = g_object_ref(listitem);
	return GTK_WIDGET(self);
}

GtkListItem *dtk_list_cell_get_listitem(DtkListCell *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	return self->listitem;
}

void dtk_list_cell_set_listitem(DtkListCell *self, GtkListItem *listitem)
{
	g_return_if_fail(self != NULL);
	if (self->listitem == listitem)
		return;
	if (self->listitem)
		g_object_unref(self->listitem);
	self->listitem = listitem ? g_object_ref(listitem) : NULL;
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

/* ------------------------------------------------------------------ */
/* DtkListHeaderHost: CSS node "header" hosting a factory child        */
/* ------------------------------------------------------------------ */

typedef struct _DtkListHeaderHost DtkListHeaderHost;
struct _DtkListHeaderHost {
	GtkWidget parent_instance;
};
typedef struct {
	GtkWidgetClass parent_class;
} DtkListHeaderHostClass;

G_DEFINE_TYPE(DtkListHeaderHost, dtk_list_header_host, GTK_TYPE_WIDGET)

static void dtk_list_header_host_measure(GtkWidget *widget, GtkOrientation orientation,
					 int for_size, int *minimum, int *natural,
					 int *minimum_baseline, int *natural_baseline)
{
	GtkWidget *child = gtk_widget_get_first_child(widget);
	int pl = 12, pr = 12, pt = 6, pb = 6;
	dtk_wx_padding(widget, 12, 12, 6, 6, &pl, &pr, &pt, &pb);
	int cmin = 0, cnat = 0;
	if (child && gtk_widget_should_layout(child)) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			gtk_widget_measure(child, orientation, -1, &cmin, &cnat, NULL, NULL);
		} else {
			int inner = for_size > 0 ? for_size - pl - pr : -1;
			gtk_widget_measure(child, orientation, inner, &cmin, &cnat, NULL,
					   NULL);
		}
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = cmin + pl + pr;
		*natural = cnat + pl + pr;
	} else {
		*minimum = cmin + pt + pb;
		*natural = cnat + pt + pb;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void dtk_list_header_host_size_allocate(GtkWidget *widget, int width, int height,
					       int baseline)
{
	(void)baseline;
	GtkWidget *child = gtk_widget_get_first_child(widget);
	if (!child || !gtk_widget_should_layout(child))
		return;
	int pl = 12, pr = 12, pt = 6, pb = 6;
	dtk_wx_padding(widget, 12, 12, 6, 6, &pl, &pr, &pt, &pb);
	int cw = width - pl - pr;
	int ch = height - pt - pb;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, child, pl, pt, cw, ch, -1);
}

static void dtk_list_header_host_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	GtkWidget *child = gtk_widget_get_first_child(widget);
	if (child)
		gtk_widget_snapshot_child(widget, child, snapshot);
}

static void dtk_list_header_host_class_init(DtkListHeaderHostClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	widget_class->measure = dtk_list_header_host_measure;
	widget_class->size_allocate = dtk_list_header_host_size_allocate;
	widget_class->snapshot = dtk_list_header_host_snapshot;
	gtk_widget_class_set_css_name(widget_class, "header");
}

static void dtk_list_header_host_init(DtkListHeaderHost *self)
{
	(void)self;
}

GtkWidget *dtk_list_header_host_new(void)
{
	return g_object_new(dtk_list_header_host_get_type(), NULL);
}

/* ------------------------------------------------------------------ */
/* DtkListRow                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidgetClass parent_class;
} DtkListRowClass;

static gboolean row_has_visible_header(DtkListRow *row)
{
	return row && row->section_header &&
	       gtk_widget_get_visible(row->section_header) &&
	       gtk_widget_should_layout(row->section_header);
}

static void dtk_list_row_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *minimum_baseline,
				 int *natural_baseline)
{
	DtkListRow *row = DTK_LIST_ROW(widget);
	int pl = 2, pr = 2, pt = 2, pb = 2;
	dtk_wx_padding(widget, 2, 2, 2, 2, &pl, &pr, &pt, &pb);
	int cmin = 0, cnat = 0;
	if (row->content && gtk_widget_should_layout(row->content)) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			gtk_widget_measure(row->content, orientation, -1, &cmin, &cnat, NULL,
					   NULL);
		} else {
			int inner = for_size > 0 ? for_size - pl - pr : -1;
			if (inner < 0)
				inner = 0;
			gtk_widget_measure(row->content, orientation, for_size > 0 ? inner : -1,
					   &cmin, &cnat, NULL, NULL);
		}
	}
	int hmin_px = 0, hnat_px = 0, hmin_w = 0, hnat_w = 0;
	if (row_has_visible_header(row)) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			gtk_widget_measure(row->section_header, orientation, -1, &hmin_w,
					   &hnat_w, NULL, NULL);
		} else {
			gtk_widget_measure(row->section_header, orientation, for_size,
					   &hmin_px, &hnat_px, NULL, NULL);
		}
	}
	int wmin, hmin;
	dtk_wx_min_size(widget, 0, 0, &wmin, &hmin);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int min = cmin + pl + pr;
		int nat = cnat + pl + pr;
		if (hmin_w > min)
			min = hmin_w;
		if (hnat_w > nat)
			nat = hnat_w;
		if (wmin > min)
			min = wmin;
		if (wmin > nat)
			nat = wmin;
		*minimum = min;
		*natural = nat;
	} else {
		int min = cmin + pt + pb + hmin_px;
		int nat = cnat + pt + pb + hnat_px;
		if (min < 32)
			min = 32;
		if (nat < 32)
			nat = 32;
		if (hmin > min)
			min = hmin;
		if (hmin > nat)
			nat = hmin;
		*minimum = min;
		*natural = nat;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void dtk_list_row_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkListRow *row = DTK_LIST_ROW(widget);
	int pl = 2, pr = 2, pt = 2, pb = 2;
	dtk_wx_padding(widget, 2, 2, 2, 2, &pl, &pr, &pt, &pb);
	int header_h = 0;
	if (row_has_visible_header(row) && width > 0) {
		int hmin = 0, hnat = 0;
		gtk_widget_measure(row->section_header, GTK_ORIENTATION_VERTICAL, width,
				   &hmin, &hnat, NULL, NULL);
		header_h = hnat > hmin ? hnat : hmin;
		if (header_h > height)
			header_h = height;
		dtk_widget_layout_child(widget, row->section_header, 0, 0, width, header_h,
					-1);
	}
	if (!row->content || !gtk_widget_should_layout(row->content))
		return;
	int cw = width - pl - pr;
	int ch = height - pt - pb - header_h;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, row->content, pl, pt + header_h, cw, ch, -1);
}

static void dtk_list_row_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkListRow *row = DTK_LIST_ROW(widget);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	float header_h = 0.0f;
	if (row_has_visible_header(row))
		header_h = (float)gtk_widget_get_height(row->section_header);
	float body_h = row_has_visible_header(row) ? (h - header_h > 0.0f ? h - header_h : 0.0f) : h;
	if (header_h > 0.0f) {
		graphene_rect_t clip = GRAPHENE_RECT_INIT(0.0f, header_h, w, body_h);
		gtk_snapshot_push_clip(snapshot, &clip);
	}
	if (w > 0.0f && body_h > 0.0f) {
		if (dtk_wx_has_box(css)) {
			dtk_widget_paint_background(widget, snapshot, 6.0f);
		} else {
			if (row->selected) {
				guint32 accent = dtk_style_token_color(
					"theme_selected_bg_color", style->accent);
				dtk_wx_draw_rounded(snapshot, 0.0f, header_h, w, body_h, 6.0f,
						    accent);
			} else if (state & GTK_STATE_FLAG_PRELIGHT) {
				dtk_wx_draw_rounded(snapshot, 0.0f, header_h, w, body_h, 6.0f,
						    style->button_hover_bg);
			}
			if (css && css->outline_width > 0)
				dtk_widget_paint_outline(widget, snapshot, 6.0f);
		}
	}
	if (header_h > 0.0f)
		gtk_snapshot_pop(snapshot);
	if (row_has_visible_header(row))
		gtk_widget_snapshot_child(widget, row->section_header, snapshot);
	if (row->content)
		gtk_widget_snapshot_child(widget, row->content, snapshot);
}

static GtkScrolledWindow *list_scrolled_window(DtkListBase *base)
{
	for (GtkWidget *w = gtk_widget_get_parent(GTK_WIDGET(base)); w;
	     w = gtk_widget_get_parent(w)) {
		if (GTK_IS_SCROLLED_WINDOW(w))
			return GTK_SCROLLED_WINDOW(w);
		if (GTK_IS_VIEWPORT(w))
			continue;
	}
	return NULL;
}

static GtkAdjustment *list_vertical_adjustment(DtkListBase *base)
{
	for (GtkWidget *w = gtk_widget_get_parent(GTK_WIDGET(base)); w;
	     w = gtk_widget_get_parent(w)) {
		if (GTK_IS_SCROLLED_WINDOW(w))
			return gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(w));
		if (GTK_IS_VIEWPORT(w))
			return gtk_viewport_get_vadjustment(GTK_VIEWPORT(w));
	}
	return NULL;
}

static double list_widget_root_y(GtkWidget *widget, double y)
{
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	(void)ox;
	return (double)oy + y;
}

static gboolean list_scroll_drag_update(GtkWidget *widget, GtkAdjustment *vadj,
					double start_y, double start_value, gboolean *moved,
					double *velocity, gint64 *last_time, double y)
{
	if (!vadj)
		return FALSE;
	double root_y = list_widget_root_y(widget, y);
	double dy = root_y - start_y;
	if (!*moved) {
		if (fabs(dy) < 8.0)
			return FALSE;
		*moved = TRUE;
	}
	double lower = gtk_adjustment_get_lower(vadj);
	double max = gtk_adjustment_get_upper(vadj) - gtk_adjustment_get_page_size(vadj);
	if (max < lower)
		max = lower;
	double value = start_value - dy;
	if (value < lower)
		value = lower;
	if (value > max)
		value = max;
	double old = gtk_adjustment_get_value(vadj);
	if (fabs(old - value) > 0.01) {
		gtk_adjustment_set_value(vadj, value);
		gint64 now = g_get_monotonic_time();
		double actual = gtk_adjustment_get_value(vadj);
		if (*last_time > 0 && now > *last_time) {
			double dt = (double)(now - *last_time) / 1e6;
			double inst = (actual - old) / dt;
			*velocity = *velocity == 0.0 ? inst : (*velocity * 0.5 + inst * 0.5);
		} else {
			*velocity = 0.0;
		}
		*last_time = now;
	}
	return TRUE;
}

static void list_scroll_drag_finish(DtkListBase *base, gboolean moved, double velocity,
				    gint64 last_time)
{
	if (!moved || !base)
		return;
	gint64 now = g_get_monotonic_time();
	if (last_time == 0 || now - last_time > 180000)
		return;
	if (fabs(velocity) < 40.0)
		return;
	GtkScrolledWindow *sw = list_scrolled_window(base);
	if (sw)
		dtk_scrolled_window_start_kinetic(sw, 0.0, velocity);
}

static gboolean dtk_list_row_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	DtkListRow *row = DTK_LIST_ROW(widget);
	if (row->drag_scroll_active && row->base) {
		GtkAdjustment *vadj = list_vertical_adjustment(row->base);
		(void)list_scroll_drag_update(widget, vadj, row->drag_scroll_start_y,
					      row->drag_scroll_start_value,
					      &row->drag_scroll_moved,
					      &row->drag_scroll_velocity,
					      &row->drag_scroll_last_time, y);
	}
	return gtk_widget_is_sensitive(widget);
}

static gboolean dtk_list_row_pointer_press(GtkWidget *widget, double x, double y)
{
	DtkListRow *row = DTK_LIST_ROW(widget);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	row->drag_scroll_active = FALSE;
	row->drag_scroll_moved = FALSE;
	if (row->base) {
		GtkAdjustment *vadj = list_vertical_adjustment(row->base);
		if (vadj) {
			row->drag_scroll_active = TRUE;
			row->drag_scroll_start_y = list_widget_root_y(widget, y);
			row->drag_scroll_start_value = gtk_adjustment_get_value(vadj);
			row->drag_scroll_velocity = 0.0;
			row->drag_scroll_last_time = 0;
		}
	}
	(void)x;
	return TRUE;
}

static gboolean dtk_list_row_pointer_release(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkListRow *row = DTK_LIST_ROW(widget);
	if (row->drag_scroll_active && row->base)
		list_scroll_drag_finish(row->base, row->drag_scroll_moved,
					row->drag_scroll_velocity,
					row->drag_scroll_last_time);
	row->drag_scroll_active = FALSE;
	row->drag_scroll_moved = FALSE;
	row->drag_scroll_velocity = 0.0;
	return gtk_widget_is_sensitive(widget);
}

static void dtk_list_row_pointer_cancel(GtkWidget *widget)
{
	DtkListRow *row = DTK_LIST_ROW(widget);
	row->drag_scroll_active = FALSE;
	row->drag_scroll_moved = FALSE;
}

static void row_click_pressed(GtkGestureClick *gesture, int n_press, double x, double y,
			      gpointer data)
{
	(void)gesture;
	(void)x;
	DtkListRow *row = DTK_LIST_ROW(data);
	if (row_has_visible_header(row) &&
	    y < (double)gtk_widget_get_height(row->section_header))
		return;
	DtkListBase *base = row->base;
	if (!base || !row->bound || !gtk_widget_is_sensitive(GTK_WIDGET(row)))
		return;
	gtk_widget_grab_focus(GTK_WIDGET(base));
	dtk_list_base_set_cursor(base, row->position);
	if (row->selectable)
		dtk_list_base_select_position(base, row->position, TRUE);
	if (n_press >= 2 && !dtk_list_base_get_single_click_internal(base) &&
	    row->activatable)
		dtk_list_base_activate_position(base, row->position);
}

static void row_click_released(GtkGestureClick *gesture, int n_press, double x, double y,
			       gpointer data)
{
	(void)gesture;
	(void)x;
	(void)y;
	DtkListRow *row = DTK_LIST_ROW(data);
	DtkListBase *base = row->base;
	if (!base || !row->bound || !gtk_widget_is_sensitive(GTK_WIDGET(row)))
		return;
	if (n_press == 1 && dtk_list_base_get_single_click_internal(base) && row->activatable)
		dtk_list_base_activate_position(base, row->position);
}

static void dtk_list_row_dispose(GObject *object)
{
	DtkListRow *row = DTK_LIST_ROW(object);
	row->content = NULL;
	row->content_data = NULL;
	row->section_header = NULL;
	row->list_header = NULL;
	row->header_bound = FALSE;
	G_OBJECT_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(object)))->dispose(object);
}

static void dtk_list_row_class_init(DtkListRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = dtk_list_row_dispose;
	widget_class->measure = dtk_list_row_measure;
	widget_class->size_allocate = dtk_list_row_size_allocate;
	widget_class->snapshot = dtk_list_row_snapshot;
	widget_class->pointer_motion = dtk_list_row_pointer_motion;
	widget_class->pointer_press = dtk_list_row_pointer_press;
	widget_class->pointer_release = dtk_list_row_pointer_release;
	widget_class->pointer_cancel = dtk_list_row_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "row");
}

static void dtk_list_row_init(DtkListRow *row)
{
	row->base = NULL;
	row->position = GTK_INVALID_LIST_POSITION;
	row->bound = FALSE;
	row->selected = FALSE;
	row->selectable = TRUE;
	row->activatable = TRUE;
	row->focusable = TRUE;
	row->keep = FALSE;
	row->height = 36;
	row->content = NULL;
	row->content_data = NULL;
	row->section_header = NULL;
	row->list_header = NULL;
	row->header_bound = FALSE;
	GtkGesture *click = gtk_gesture_click_new();
	g_signal_connect(click, "pressed", G_CALLBACK(row_click_pressed), row);
	g_signal_connect(click, "released", G_CALLBACK(row_click_released), row);
	gtk_widget_add_controller(GTK_WIDGET(row), GTK_EVENT_CONTROLLER(click));
	row->click_gesture = click; /* owned by the widget's controller list */
}

G_DEFINE_TYPE(DtkListRow, dtk_list_row, GTK_TYPE_WIDGET)

DtkListRow *dtk_list_row_new(DtkListBase *base)
{
	DtkListRow *row = g_object_new(DTK_TYPE_LIST_ROW, NULL);
	row->base = base;
	return row;
}

/* ------------------------------------------------------------------ */
/* DtkListBase private                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	guint position;
	int height;
} DtkHeightOverride;

typedef struct DtkListBasePrivate DtkListBasePrivate;
struct DtkListBasePrivate {
	GtkSelectionModel *model; /* owned */
	gulong items_handler;
	gulong selection_handler;
	GPtrArray *active_rows; /* borrowed DtkListRow* (base owns ref) */
	GPtrArray *pool_rows; /* borrowed DtkListRow* (base owns ref) */
	GArray *overrides; /* DtkHeightOverride sorted by position */
	int base_height;
	gboolean has_base_height;
	int header_height;
	int last_content_width;
	int content_width;
	int viewport_w;
	int viewport_h;
	double scroll_x;
	double scroll_y;
	int total_height;
	int n_items;
	guint cursor; /* GTK_INVALID_LIST_POSITION */
	gboolean focused;
	gboolean destroying;
	gboolean updating;
	gboolean pending_relayout;
	gboolean drag_scroll_active;
	gboolean drag_scroll_moved;
	double drag_scroll_start_y;
	double drag_scroll_start_value;
	double drag_scroll_velocity;
	gint64 drag_scroll_last_time;
	gboolean single_click_activate;
	gboolean show_separators;
	char typeahead[64];
	guint typeahead_len;
	gint64 typeahead_time;
	guint selection_anchor;
	GtkWidget *header_widget; /* owned ref + parented to owner */
	gboolean layout_update_queued;
	const DtkListBaseHooks *hooks;
};

enum {
	PROP_BASE_0 = 0,
	N_BASE_PROPS
};

G_DEFINE_TYPE_WITH_PRIVATE(DtkListBase, dtk_list_base, GTK_TYPE_WIDGET)

static DtkListBasePrivate *base_priv(DtkListBase *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, DTK_TYPE_LIST_BASE);
}

static const DtkListBaseHooks empty_hooks;

static const DtkListBaseHooks *base_class(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	return priv->hooks ? priv->hooks : &empty_hooks;
}

void dtk_list_base_set_hooks(DtkListBase *self, const DtkListBaseHooks *hooks)
{
	g_return_if_fail(self != NULL);
	base_priv(self)->hooks = hooks ? hooks : &empty_hooks;
}

DtkListRow *dtk_list_base_find_active_row(DtkListBase *self, guint position)
{
	g_return_val_if_fail(self != NULL, NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->active_rows)
		return NULL;
	for (guint i = 0; i < priv->active_rows->len; i++) {
		DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
		if (row && row->bound && row->position == position)
			return row;
	}
	return NULL;
}

static int base_default_height(void)
{
	return 36;
}

static void base_clear_heights_internal(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->overrides)
		g_array_set_size(priv->overrides, 0);
	priv->has_base_height = FALSE;
	priv->base_height = base_default_height();
	priv->total_height = 0;
}

void dtk_list_base_reset_heights(DtkListBase *self)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	base_clear_heights_internal(self);
	if (!priv->destroying)
		dtk_list_base_request_relayout(self);
}

static int base_override_find(DtkListBasePrivate *priv, guint pos, gboolean *found)
{
	if (found)
		*found = FALSE;
	if (!priv->overrides)
		return 0;
	for (guint i = 0; i < priv->overrides->len; i++) {
		DtkHeightOverride *ov = &g_array_index(priv->overrides, DtkHeightOverride, i);
		if (ov->position == pos) {
			if (found)
				*found = TRUE;
			return ov->height;
		}
		if (ov->position > pos)
			break;
	}
	return 0;
}

static void base_override_set(DtkListBasePrivate *priv, guint pos, int height, gboolean add)
{
	if (!priv->overrides)
		return;
	for (guint i = 0; i < priv->overrides->len; i++) {
		DtkHeightOverride *ov = &g_array_index(priv->overrides, DtkHeightOverride, i);
		if (ov->position == pos) {
			if (add) {
				ov->height = height;
			} else {
				g_array_remove_index(priv->overrides, i);
			}
			return;
		}
		if (ov->position > pos)
			break;
	}
	if (!add)
		return;
	DtkHeightOverride nov = { pos, height };
	guint idx = 0;
	while (idx < priv->overrides->len &&
	       g_array_index(priv->overrides, DtkHeightOverride, idx).position < pos)
		idx++;
	g_array_insert_vals(priv->overrides, idx, &nov, 1);
}

static gboolean base_update_height(DtkListBase *self, DtkListRow *row, int height)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (height < 1)
		height = 1;
	if (row->height == height && priv->has_base_height)
		return FALSE;
	row->height = height;
	if (!priv->has_base_height) {
		priv->has_base_height = TRUE;
		priv->base_height = height;
		g_array_set_size(priv->overrides, 0);
		return TRUE;
	}
	gboolean changed = FALSE;
	if (height == priv->base_height) {
		gboolean found = FALSE;
		base_override_find(priv, row->position, &found);
		if (found) {
			base_override_set(priv, row->position, 0, FALSE);
			changed = TRUE;
		}
	} else {
		gboolean found = FALSE;
		int old = base_override_find(priv, row->position, &found);
		if (!found || old != height) {
			base_override_set(priv, row->position, height, TRUE);
			changed = TRUE;
		}
	}
	return changed;
}

static int base_offset_for(DtkListBase *self, guint pos)
{
	DtkListBasePrivate *priv = base_priv(self);
	gint64 off = (gint64)pos * priv->base_height;
	if (priv->overrides) {
		for (guint i = 0; i < priv->overrides->len; i++) {
			DtkHeightOverride *ov =
				&g_array_index(priv->overrides, DtkHeightOverride, i);
			if (ov->position >= pos)
				break;
			off += ov->height - priv->base_height;
		}
	}
	if (off < 0)
		off = 0;
	if (off > G_MAXINT)
		off = G_MAXINT;
	return (int)off;
}

static int base_height_for(DtkListBase *self, guint pos)
{
	DtkListBasePrivate *priv = base_priv(self);
	gboolean found = FALSE;
	int h = base_override_find(priv, pos, &found);
	return found ? h : priv->base_height;
}

static int base_total_rows_height(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->n_items <= 0)
		return 0;
	gint64 total = (gint64)priv->n_items * priv->base_height;
	if (priv->overrides) {
		for (guint i = 0; i < priv->overrides->len; i++) {
			DtkHeightOverride *ov =
				&g_array_index(priv->overrides, DtkHeightOverride, i);
			if (ov->position < (guint)priv->n_items)
				total += ov->height - priv->base_height;
		}
	}
	if (total < 0)
		total = 0;
	if (total > G_MAXINT)
		total = G_MAXINT;
	return (int)total;
}

static void base_update_total(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	priv->total_height = base_total_rows_height(self);
}

/* ------------------------------------------------------------------ */
/* Row state / selection sync                                          */
/* ------------------------------------------------------------------ */

static void base_apply_row_state(DtkListBase *self, DtkListRow *row)
{
	DtkListBasePrivate *priv = base_priv(self);
	GtkWidget *widget = GTK_WIDGET(row);
	if (!row->bound) {
		/* The row is hidden in the recycle pool; leave its state/classes
		 * untouched so rebinding a pooled row does not invalidate and
		 * recompute its whole style subtree.  base_apply_row_state()
		 * syncs them on the next bind. */
		return;
	}
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_SELECTED, !row->selected);
	gboolean focused = priv->focused && priv->cursor == row->position;
	if (focused)
		gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_FOCUSED, FALSE);
	else
		gtk_widget_unset_state_flags(widget, GTK_STATE_FLAG_FOCUSED);
	if (priv->cursor == row->position)
		gtk_widget_add_css_class(widget, "focused");
	else
		gtk_widget_remove_css_class(widget, "focused");
	if (row->activatable)
		gtk_widget_add_css_class(widget, "activatable");
	else
		gtk_widget_remove_css_class(widget, "activatable");
	gtk_widget_queue_draw(widget);
}

static void base_row_set_selected(DtkListBase *self, DtkListRow *row, gboolean selected)
{
	const DtkListBaseHooks *klass = base_class(self);
	selected = selected != FALSE;
	row->selected = selected;
	if (klass->row_set_selected)
		klass->row_set_selected(self, row, selected);
	base_apply_row_state(self, row);
}

static void base_update_row_states_all(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->active_rows)
		return;
	for (guint i = 0; i < priv->active_rows->len; i++) {
		DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
		if (row && row->bound)
			base_apply_row_state(self, row);
	}
}

static void base_refresh_row_selection(DtkListBase *self, DtkListRow *row)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (!row || !row->bound)
		return;
	gboolean selected = FALSE;
	if (priv->model && row->position < (guint)priv->n_items)
		selected = gtk_selection_model_is_selected(priv->model, row->position);
	if (selected != row->selected || TRUE)
		base_row_set_selected(self, row, selected);
}

void dtk_list_base_refresh_selection(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->active_rows)
		return;
	for (guint i = 0; i < priv->active_rows->len; i++)
		base_refresh_row_selection(self, g_ptr_array_index(priv->active_rows, i));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

/* ------------------------------------------------------------------ */
/* Row lifecycle                                                       */
/* ------------------------------------------------------------------ */

static void base_row_attach(DtkListBase *self, DtkListRow *row)
{
	GtkWidget *w = GTK_WIDGET(row);
	if (gtk_widget_get_parent(w) != GTK_WIDGET(self)) {
		/* Prepend row before any header child so the header stays last and
		 * is picked first on overlap. */
		gtk_widget_insert_after(w, GTK_WIDGET(self), NULL);
	}
	/* Recycled pool rows stay parented (hidden) so reuse does not invalidate
	 * their style subtree / rebuild styles on every scroll step. */
	gtk_widget_set_child_visible(w, TRUE);
	if (gtk_widget_get_realized(GTK_WIDGET(self))) {
		if (!gtk_widget_get_realized(w))
			gtk_widget_realize(w);
		if (gtk_widget_get_mapped(GTK_WIDGET(self)) &&
		    !gtk_widget_get_mapped(w))
			gtk_widget_map(w);
	}
}

static void base_row_detach(DtkListBase *self, DtkListRow *row)
{
	GtkWidget *w = GTK_WIDGET(row);
	if (gtk_widget_get_parent(w) == GTK_WIDGET(self))
		gtk_widget_unparent(w);
}

static DtkListRow *base_create_row(DtkListBase *self)
{
	const DtkListBaseHooks *klass = base_class(self);
	DtkListRow *row = dtk_list_row_new(self);
	g_object_ref_sink(row); /* base owns one reference */
	row->base = self;
	row->height = base_priv(self)->base_height;
	if (klass->row_create_content)
		row->content = klass->row_create_content(self, row);
	return row;
}

static void base_bind_row(DtkListBase *self, DtkListRow *row, guint position)
{
	DtkListBasePrivate *priv = base_priv(self);
	const DtkListBaseHooks *klass = base_class(self);
	gpointer item = NULL;
	if (priv->model)
		item = g_list_model_get_item(G_LIST_MODEL(priv->model), position);
	row->position = position;
	row->bound = TRUE;
	row->selected = priv->model ?
		gtk_selection_model_is_selected(priv->model, position) : FALSE;
	row->selectable = TRUE;
	row->activatable = TRUE;
	row->focusable = TRUE;
	if (klass->row_bind)
		klass->row_bind(self, row, position, item);
	if (item && G_IS_OBJECT(item))
		g_object_unref(item);
	if (klass->row_query_flags)
		klass->row_query_flags(self, row);
	row->selected = priv->model ?
		gtk_selection_model_is_selected(priv->model, position) : FALSE;
	if (klass->row_set_selected)
		klass->row_set_selected(self, row, row->selected);
	base_apply_row_state(self, row);
	base_row_attach(self, row);
}

static void base_unbind_row_internal(DtkListBase *self, DtkListRow *row)
{
	const DtkListBaseHooks *klass = base_class(self);
	if (!row || !row->bound)
		return;
	if (klass->row_set_selected)
		klass->row_set_selected(self, row, FALSE);
	if (klass->row_unbind)
		klass->row_unbind(self, row);
	row->bound = FALSE;
	row->position = GTK_INVALID_LIST_POSITION;
	row->selected = FALSE;
	base_apply_row_state(self, row);
	/* Keep the row attached but hidden while it sits in the recycle pool;
	 * detached rows are still unparented in base_teardown_row(). */
	gtk_widget_set_child_visible(GTK_WIDGET(row), FALSE);
}

static void base_teardown_row(DtkListBase *self, DtkListRow *row)
{
	const DtkListBaseHooks *klass = base_class(self);
	if (!row)
		return;
	if (row->bound)
		base_unbind_row_internal(self, row);
	if (klass->row_teardown)
		klass->row_teardown(self, row);
	base_row_detach(self, row);
	g_object_unref(row);
}

static void base_teardown_all_rows(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->active_rows) {
		for (guint i = 0; i < priv->active_rows->len; i++)
			base_teardown_row(self, g_ptr_array_index(priv->active_rows, i));
		g_ptr_array_set_size(priv->active_rows, 0);
	}
	if (priv->pool_rows) {
		for (guint i = 0; i < priv->pool_rows->len; i++)
			base_teardown_row(self, g_ptr_array_index(priv->pool_rows, i));
		g_ptr_array_set_size(priv->pool_rows, 0);
	}
}

static void base_recycle_active_to_pool(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->active_rows)
		return;
	for (guint i = 0; i < priv->active_rows->len; i++) {
		DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
		base_unbind_row_internal(self, row);
		if (priv->pool_rows)
			g_ptr_array_add(priv->pool_rows, row);
		else
			base_teardown_row(self, row);
	}
	g_ptr_array_set_size(priv->active_rows, 0);
}

static void base_trim_pool(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->pool_rows)
		return;
	while (priv->pool_rows->len > 32) {
		DtkListRow *row = g_ptr_array_remove_index(priv->pool_rows,
							 priv->pool_rows->len - 1);
		base_teardown_row(self, row);
	}
}

void dtk_list_base_rebuild_rows(DtkListBase *self)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	base_teardown_all_rows(self);
	base_clear_heights_internal(self);
	if (!priv->destroying) {
		priv->pending_relayout = TRUE;
		dtk_list_base_request_relayout(self);
	}
}

/* ------------------------------------------------------------------ */
/* Model signal handlers                                               */
/* ------------------------------------------------------------------ */

static void base_model_items_changed(GListModel *model, guint position, guint removed,
				     guint added, gpointer data)
{
	(void)model;
	DtkListBase *self = DTK_LIST_BASE(data);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	int old_n = priv->n_items;
	int new_n = old_n - (int)removed + (int)added;
	if (new_n < 0)
		new_n = 0;
	priv->n_items = new_n;
	/* Positions shift; clear per-position heights and rebind visible rows. */
	if (priv->overrides)
		g_array_set_size(priv->overrides, 0);
	if (priv->cursor != GTK_INVALID_LIST_POSITION) {
		if (priv->cursor < position) {
			/* unchanged */
		} else if (priv->cursor >= position + removed) {
			priv->cursor = priv->cursor + added - removed;
		} else {
			priv->cursor = (guint)position < (guint)new_n ? position :
				(new_n > 0 ? (guint)new_n - 1 : GTK_INVALID_LIST_POSITION);
		}
		if (priv->cursor >= (guint)new_n)
			priv->cursor = new_n > 0 ? (guint)new_n - 1 : GTK_INVALID_LIST_POSITION;
	}
	base_recycle_active_to_pool(self);
	base_update_total(self);
	priv->pending_relayout = TRUE;
	dtk_list_base_request_relayout(self);
}

static void base_model_selection_changed(GtkSelectionModel *model, guint position,
					 guint n_items, gpointer data)
{
	(void)model;
	(void)position;
	(void)n_items;
	DtkListBase *self = DTK_LIST_BASE(data);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	dtk_list_base_refresh_selection(self);
	if (priv->cursor == GTK_INVALID_LIST_POSITION && priv->focused && priv->model) {
		GtkBitset *bits = gtk_selection_model_get_selection(priv->model);
		if (bits && !gtk_bitset_is_empty(bits)) {
			guint min = gtk_bitset_get_minimum(bits);
			if (min < (guint)priv->n_items) {
				priv->cursor = min;
				base_update_row_states_all(self);
			}
		}
		if (bits)
			gtk_bitset_unref(bits);
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

void dtk_list_base_set_model_internal(DtkListBase *self, GtkSelectionModel *model)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->model == model)
		return;
	if (priv->model) {
		if (priv->items_handler)
			g_signal_handler_disconnect(priv->model, priv->items_handler);
		if (priv->selection_handler)
			g_signal_handler_disconnect(priv->model, priv->selection_handler);
		priv->items_handler = 0;
		priv->selection_handler = 0;
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	priv->model = model ? g_object_ref(model) : NULL;
	if (priv->model) {
		priv->items_handler =
			g_signal_connect(priv->model, "items-changed",
					 G_CALLBACK(base_model_items_changed), self);
		priv->selection_handler =
			g_signal_connect(priv->model, "selection-changed",
					 G_CALLBACK(base_model_selection_changed), self);
	}
	priv->n_items = priv->model ? (int)g_list_model_get_n_items(G_LIST_MODEL(priv->model)) : 0;
	priv->cursor = GTK_INVALID_LIST_POSITION;
	if (priv->overrides)
		g_array_set_size(priv->overrides, 0);
	base_recycle_active_to_pool(self);
	base_update_total(self);
	priv->last_content_width = -1;
	if (!priv->destroying)
		dtk_list_base_request_relayout(self);
}

GtkSelectionModel *dtk_list_base_get_model_internal(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	return base_priv(self)->model;
}

/* ------------------------------------------------------------------ */
/* Focus / cursor / selection / activation                             */
/* ------------------------------------------------------------------ */

guint dtk_list_base_n_items(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, 0);
	DtkListBasePrivate *priv = base_priv(self);
	return priv->n_items > 0 ? (guint)priv->n_items : 0;
}

guint dtk_list_base_get_cursor(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, GTK_INVALID_LIST_POSITION);
	return base_priv(self)->cursor;
}

void dtk_list_base_set_cursor(DtkListBase *self, guint pos)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (pos >= dtk_list_base_n_items(self))
		pos = GTK_INVALID_LIST_POSITION;
	if (priv->cursor == pos)
		return;
	priv->cursor = pos;
	base_update_row_states_all(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

void dtk_list_base_select_position(DtkListBase *self, guint pos, gboolean unselect_rest)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->model || pos >= dtk_list_base_n_items(self))
		return;
	gtk_selection_model_select_item(priv->model, pos, unselect_rest);
	priv->selection_anchor = pos;
	dtk_list_base_refresh_selection(self);
}

gboolean dtk_list_base_position_selected(DtkListBase *self, guint pos)
{
	g_return_val_if_fail(self != NULL, FALSE);
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->model || pos >= dtk_list_base_n_items(self))
		return FALSE;
	return gtk_selection_model_is_selected(priv->model, pos);
}

void dtk_list_base_activate_position(DtkListBase *self, guint pos)
{
	g_return_if_fail(self != NULL);
	if (pos >= dtk_list_base_n_items(self))
		return;
	const DtkListBaseHooks *klass = base_class(self);
	if (klass->row_is_activatable_at &&
	    !klass->row_is_activatable_at(self, pos))
		return;
	g_signal_emit_by_name(GTK_WIDGET(self), "activate", pos);
}

static void base_focus_enter(GtkEventControllerFocus *controller, gpointer data)
{
	(void)controller;
	DtkListBase *self = DTK_LIST_BASE(data);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	priv->focused = TRUE;
	if (priv->cursor == GTK_INVALID_LIST_POSITION && priv->n_items > 0) {
		guint cursor = 0;
		if (priv->model) {
			GtkBitset *bits = gtk_selection_model_get_selection(priv->model);
			if (bits && !gtk_bitset_is_empty(bits))
				cursor = gtk_bitset_get_minimum(bits);
			if (bits)
				gtk_bitset_unref(bits);
		}
		if (cursor < (guint)priv->n_items)
			priv->cursor = cursor;
	}
	base_update_row_states_all(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void base_focus_leave(GtkEventControllerFocus *controller, gpointer data)
{
	(void)controller;
	DtkListBase *self = DTK_LIST_BASE(data);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	priv->focused = FALSE;
	base_update_row_states_all(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

/* ------------------------------------------------------------------ */
/* Scrolling / layout                                                  */
/* ------------------------------------------------------------------ */

static void base_get_scroll_info(DtkListBase *self, int *viewport_w, int *viewport_h,
				 double *scroll_x, double *scroll_y, GtkAdjustment **hadj,
				 GtkAdjustment **vadj)
{
	GtkWidget *owner = GTK_WIDGET(self);
	GtkWidget *parent = gtk_widget_get_parent(owner);
	*viewport_w = gtk_widget_get_width(owner);
	*viewport_h = gtk_widget_get_height(owner);
	*scroll_x = 0.0;
	*scroll_y = 0.0;
	*hadj = NULL;
	*vadj = NULL;
	if (parent && GTK_IS_SCROLLED_WINDOW(parent)) {
		GtkScrolledWindow *sw = GTK_SCROLLED_WINDOW(parent);
		*hadj = gtk_scrolled_window_get_hadjustment(sw);
		*vadj = gtk_scrolled_window_get_vadjustment(sw);
		*viewport_w = gtk_widget_get_width(parent);
		*viewport_h = gtk_widget_get_height(parent);
		if (*hadj)
			*scroll_x = gtk_adjustment_get_value(*hadj);
		if (*vadj)
			*scroll_y = gtk_adjustment_get_value(*vadj);
	} else if (parent && GTK_IS_VIEWPORT(parent)) {
		GtkViewport *vp = GTK_VIEWPORT(parent);
		*hadj = gtk_viewport_get_hadjustment(vp);
		*vadj = gtk_viewport_get_vadjustment(vp);
		*viewport_w = gtk_widget_get_width(parent);
		*viewport_h = gtk_widget_get_height(parent);
		if (*hadj)
			*scroll_x = gtk_adjustment_get_value(*hadj);
		if (*vadj)
			*scroll_y = gtk_adjustment_get_value(*vadj);
	}
	if (*viewport_w < 0)
		*viewport_w = 0;
	if (*viewport_h < 0)
		*viewport_h = 0;
}

void dtk_list_base_request_relayout(DtkListBase *self)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	priv->pending_relayout = TRUE;
	dtk_widget_queue_resize_up(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static int base_find_first_visible(DtkListBase *self, int top)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->n_items <= 0)
		return 0;
	int lo = 0, hi = priv->n_items - 1;
	int result = priv->n_items;
	while (lo <= hi) {
		int mid = lo + (hi - lo) / 2;
		int bottom = base_offset_for(self, (guint)mid) + base_height_for(self, (guint)mid);
		if (bottom > top) {
			result = mid;
			hi = mid - 1;
		} else {
			lo = mid + 1;
		}
	}
	return result;
}

static int base_find_last_visible(DtkListBase *self, int bottom)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->n_items <= 0)
		return -1;
	int lo = 0, hi = priv->n_items - 1;
	int result = -1;
	while (lo <= hi) {
		int mid = lo + (hi - lo) / 2;
		int top = base_offset_for(self, (guint)mid);
		if (top < bottom) {
			result = mid;
			lo = mid + 1;
		} else {
			hi = mid - 1;
		}
	}
	return result;
}

static void base_layout_rows(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (!priv->active_rows)
		return;
	int header_h = priv->header_height;
	for (guint i = 0; i < priv->active_rows->len; i++) {
		DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
		if (!row || !row->bound)
			continue;
		int y = header_h + base_offset_for(self, row->position);
		int h = base_height_for(self, row->position);
		if (h < 1)
			h = 1;
		row->height = h;
		dtk_widget_layout_child(GTK_WIDGET(self), GTK_WIDGET(row), 0, y,
					priv->content_width, h, -1);
	}
	if (priv->header_widget && priv->header_height > 0) {
		dtk_widget_layout_child(GTK_WIDGET(self), priv->header_widget, 0,
					(int)llround(priv->scroll_y), priv->content_width,
					priv->header_height, -1);
	}
}

static void base_update_visible(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	if (priv->updating) {
		priv->pending_relayout = TRUE;
		return;
	}
	priv->updating = TRUE;
	priv->pending_relayout = FALSE;
	const DtkListBaseHooks *klass = base_class(self);
	int viewport_w = 0, viewport_h = 0;
	double scroll_x = 0.0, scroll_y = 0.0;
	GtkAdjustment *hadj = NULL, *vadj = NULL;
	base_get_scroll_info(self, &viewport_w, &viewport_h, &scroll_x, &scroll_y, &hadj,
			     &vadj);
	priv->viewport_w = viewport_w;
	priv->viewport_h = viewport_h;
	priv->scroll_x = scroll_x;
	priv->scroll_y = scroll_y;
	int content_width = gtk_widget_get_width(GTK_WIDGET(self));
	if (content_width <= 0)
		content_width = viewport_w;
	priv->content_width = content_width;
	if (content_width > 0 && content_width != priv->last_content_width) {
		base_clear_heights_internal(self);
		priv->last_content_width = content_width;
	}
	if (klass->update_geometry)
		klass->update_geometry(self, content_width, viewport_w);
	priv->header_height = klass->get_header_height ? klass->get_header_height(self) : 0;
	base_update_total(self);
	gboolean heights_changed = FALSE;

	if (priv->n_items <= 0 || content_width <= 0 || viewport_w <= 0 || viewport_h <= 0) {
		base_recycle_active_to_pool(self);
		base_trim_pool(self);
		base_layout_rows(self);
		priv->updating = FALSE;
		if (priv->pending_relayout) {
			priv->pending_relayout = FALSE;
			dtk_widget_queue_resize_up(GTK_WIDGET(self));
		}
		gtk_widget_queue_draw(GTK_WIDGET(self));
		return;
	}

	/* Clamp scroll so stale adjustment values do not leave blank space. */
	int total_content = priv->header_height + priv->total_height;
	int max_scroll = total_content - viewport_h;
	if (max_scroll < 0)
		max_scroll = 0;
	if (priv->scroll_y < 0.0)
		priv->scroll_y = 0.0;
	if (priv->scroll_y > (double)max_scroll)
		priv->scroll_y = (double)max_scroll;

	int rows_top = (int)llround(priv->scroll_y) + priv->header_height;
	int rows_bottom = (int)llround(priv->scroll_y) + viewport_h;
	int first = base_find_first_visible(self, rows_top);
	int last = base_find_last_visible(self, rows_bottom);
	if (first >= priv->n_items)
		first = priv->n_items - 1;
	if (last < first)
		last = first;
	/* Small overscan for smoother scrolling. */
	if (first > 0)
		first--;
	if (last < priv->n_items - 1)
		last++;
	if (first < 0)
		first = 0;
	if (last >= priv->n_items)
		last = priv->n_items - 1;

	GPtrArray *old_active = priv->active_rows;
	if (old_active) {
		for (guint i = 0; i < old_active->len; i++) {
			DtkListRow *row = g_ptr_array_index(old_active, i);
			if (!row)
				continue;
			row->keep = row->bound && row->position >= (guint)first &&
				    row->position <= (guint)last;
		}
		/* Recycle rows leaving the visible range first so their widgets are
		 * immediately available in the pool for newly visible positions. */
		for (guint i = 0; i < old_active->len; i++) {
			DtkListRow *row = g_ptr_array_index(old_active, i);
			if (!row || row->keep)
				continue;
			base_unbind_row_internal(self, row);
			if (priv->pool_rows)
				g_ptr_array_add(priv->pool_rows, row);
			else
				base_teardown_row(self, row);
		}
	}
	GPtrArray *new_active = g_ptr_array_new();
	for (int pos = first; pos <= last; pos++) {
		DtkListRow *found = NULL;
		if (old_active) {
			for (guint i = 0; i < old_active->len; i++) {
				DtkListRow *row = g_ptr_array_index(old_active, i);
				if (row && row->keep && row->bound &&
				    row->position == (guint)pos) {
					found = row;
					break;
				}
			}
		}
		if (found) {
			found->keep = FALSE; /* consumed into new_active */
			g_ptr_array_add(new_active, found);
			continue;
		}
		DtkListRow *row = NULL;
		if (priv->pool_rows && priv->pool_rows->len > 0) {
			row = g_ptr_array_remove_index(priv->pool_rows,
						     priv->pool_rows->len - 1);
		} else {
			row = base_create_row(self);
		}
		if (!row)
			continue;
		base_bind_row(self, row, (guint)pos);
		g_ptr_array_add(new_active, row);
	}
	if (old_active)
		g_ptr_array_unref(old_active);
	priv->active_rows = new_active;

	/* Measure all realized rows to update the height cache. */
	for (guint i = 0; i < new_active->len; i++) {
		DtkListRow *row = g_ptr_array_index(new_active, i);
		if (!row || !row->bound)
			continue;
		int min_h = 0, nat_h = 0;
		gtk_widget_measure(GTK_WIDGET(row), GTK_ORIENTATION_VERTICAL, content_width,
				   &min_h, &nat_h, NULL, NULL);
		int h = nat_h > min_h ? nat_h : min_h;
		if (base_update_height(self, row, h))
			heights_changed = TRUE;
	}
	if (heights_changed) {
		base_update_total(self);
		/* Range may have shifted after height changes; next layout iteration
		 * will settle, but lay out the current rows with fresh offsets now. */
	}
	base_trim_pool(self);
	base_layout_rows(self);
	for (guint i = 0; i < new_active->len; i++) {
		DtkListRow *row = g_ptr_array_index(new_active, i);
		if (row && row->bound)
			base_refresh_row_selection(self, row);
	}
	priv->updating = FALSE;
	if (heights_changed || priv->pending_relayout) {
		priv->pending_relayout = FALSE;
		dtk_widget_queue_resize_up(GTK_WIDGET(self));
	}
	if (priv->header_widget)
		gtk_widget_queue_draw(priv->header_widget);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

/* ------------------------------------------------------------------ */
/* Keyboard                                                            */
/* ------------------------------------------------------------------ */

static char *base_position_text(DtkListBase *self, guint pos)
{
	DtkListBasePrivate *priv = base_priv(self);
	DtkListRow *row = dtk_list_base_find_active_row(self, pos);
	if (row && row->content) {
		char *text = dtk_widget_collect_text(row->content);
		if (text && *text)
			return text;
		g_free(text);
	}
	/* For unbound/off-screen rows, support common model item text shapes. */
	if (priv->model) {
		gpointer item = g_list_model_get_item(G_LIST_MODEL(priv->model), pos);
		if (item) {
			char *text = NULL;
			if (G_IS_OBJECT(item)) {
				static const char *props[] = { "string", "name", "title",
							       "label" };
				for (gsize i = 0; i < G_N_ELEMENTS(props); i++) {
					if (!g_object_class_find_property(
						    G_OBJECT_GET_CLASS(item), props[i]))
						continue;
					g_object_get(item, props[i], &text, NULL);
					break;
				}
			}
			if (G_IS_OBJECT(item))
				g_object_unref(item);
			if (text && *text)
				return text;
			g_free(text);
		}
	}
	return NULL;
}

static gboolean base_typeahead_find(DtkListBase *self, const char *prefix, guint start,
				    guint *out_pos)
{
	DtkListBasePrivate *priv = base_priv(self);
	guint n = (guint)priv->n_items;
	if (n == 0)
		return FALSE;
	gsize plen = strlen(prefix);
	for (guint step = 0; step < n; step++) {
		guint pos = (start + step) % n;
		char *text = base_position_text(self, pos);
		if (!text)
			continue;
		char *p = text;
		while (*p && g_ascii_isspace(*p))
			p++;
		gboolean match = g_ascii_strncasecmp(p, prefix, plen) == 0;
		g_free(text);
		if (match) {
			*out_pos = pos;
			return TRUE;
		}
	}
	return FALSE;
}

static void base_select_key(DtkListBase *self, guint target, gboolean select,
			    gboolean modify, gboolean extend)
{
	DtkListBasePrivate *priv = base_priv(self);
	if (target >= (guint)priv->n_items)
		return;
	if (!select) {
		dtk_list_base_set_cursor(self, target);
		return;
	}
	guint anchor = priv->selection_anchor;
	if (anchor == GTK_INVALID_LIST_POSITION)
		anchor = target;
	if (extend && priv->model && anchor < (guint)priv->n_items) {
		guint min = anchor < target ? anchor : target;
		guint max = anchor < target ? target : anchor;
		gboolean ok = FALSE;
		if (modify) {
			if (gtk_selection_model_is_selected(priv->model, anchor))
				ok = gtk_selection_model_select_range(priv->model, min,
								     max - min + 1,
								     FALSE);
			else
				ok = gtk_selection_model_unselect_range(priv->model, min,
								       max - min + 1);
		} else {
			ok = gtk_selection_model_select_range(priv->model, min,
							     max - min + 1, TRUE);
		}
		if (ok) {
			dtk_list_base_refresh_selection(self);
			gtk_widget_queue_draw(GTK_WIDGET(self));
			return;
		}
	}
	if (modify && priv->model) {
		if (gtk_selection_model_is_selected(priv->model, target))
			gtk_selection_model_unselect_item(priv->model, target);
		else
			dtk_list_base_select_position(self, target, FALSE);
		dtk_list_base_refresh_selection(self);
		gtk_widget_queue_draw(GTK_WIDGET(self));
	} else {
		dtk_list_base_select_position(self, target, TRUE);
	}
	if (!extend)
		priv->selection_anchor = target;
}

static gboolean base_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (modifiers & GDK_ALT_MASK)
		return FALSE;
	const DtkListBaseHooks *klass = base_class(self);
	if (klass->key_extra && klass->key_extra(self, keyval, modifiers))
		return TRUE;
	if (!priv->model || priv->n_items <= 0)
		return FALSE;
	guint n = (guint)priv->n_items;
	guint cursor = priv->cursor;
	int page = 1;
	if (priv->viewport_h > 0) {
		int usable = priv->viewport_h - priv->header_height;
		if (usable < 1)
			usable = 1;
		page = usable / (priv->base_height > 0 ? priv->base_height : 36);
		if (page < 1)
			page = 1;
	}
	gboolean move = FALSE;
	guint target = cursor;
	switch (keyval) {
	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		target = cursor == GTK_INVALID_LIST_POSITION || cursor == 0 ? 0 : cursor - 1;
		move = TRUE;
		break;
	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		target = cursor == GTK_INVALID_LIST_POSITION ? 0 :
			(cursor + 1 < n ? cursor + 1 : n - 1);
		move = TRUE;
		break;
	case GDK_KEY_Home:
	case GDK_KEY_KP_Home:
		target = 0;
		move = TRUE;
		break;
	case GDK_KEY_End:
	case GDK_KEY_KP_End:
		target = n - 1;
		move = TRUE;
		break;
	case GDK_KEY_Page_Up:
	case GDK_KEY_KP_Page_Up:
		if (cursor == GTK_INVALID_LIST_POSITION)
			target = 0;
		else
			target = cursor > (guint)page ? cursor - page : 0;
		move = TRUE;
		break;
	case GDK_KEY_Page_Down:
	case GDK_KEY_KP_Page_Down:
		if (cursor == GTK_INVALID_LIST_POSITION)
			target = 0;
		else
			target = (cursor + page < n) ? cursor + page : n - 1;
		move = TRUE;
		break;
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
		if (cursor != GTK_INVALID_LIST_POSITION)
			dtk_list_base_activate_position(self, cursor);
		return TRUE;
	case GDK_KEY_space:
		if (cursor != GTK_INVALID_LIST_POSITION) {
			DtkListRow *row = NULL;
			for (guint i = 0; i < priv->active_rows->len; i++) {
				DtkListRow *r = g_ptr_array_index(priv->active_rows, i);
				if (r && r->bound && r->position == cursor) {
					row = r;
					break;
				}
			}
			if (row && !row->selectable)
				return TRUE;
			base_select_key(self, cursor, TRUE, TRUE, FALSE);
		}
		return TRUE;
	default:
		break;
	}
	if ((modifiers & GDK_CONTROL_MASK) &&
	    (keyval == 'a' || keyval == 'A')) {
		if (modifiers & GDK_SHIFT_MASK)
			gtk_selection_model_unselect_all(priv->model);
		else
			gtk_selection_model_select_all(priv->model);
		return TRUE;
	}
	if (!move) {
		if (!(modifiers & (GDK_CONTROL_MASK | GDK_ALT_MASK)) &&
		    keyval >= 0x20 && keyval < 0x7f) {
			gint64 now = g_get_monotonic_time();
			if (now - priv->typeahead_time > 1000000)
				priv->typeahead_len = 0;
			if (priv->typeahead_len + 1 >= sizeof(priv->typeahead))
				priv->typeahead_len = 0;
			priv->typeahead[priv->typeahead_len++] =
				(char)g_ascii_tolower((int)keyval);
			priv->typeahead[priv->typeahead_len] = '\0';
			priv->typeahead_time = now;
			guint start = cursor == GTK_INVALID_LIST_POSITION ? 0 :
									  cursor + 1;
			guint found = 0;
			if (base_typeahead_find(self, priv->typeahead, start, &found)) {
				dtk_list_base_set_cursor(self, found);
				dtk_list_base_select_position(self, found, TRUE);
				priv->selection_anchor = found;
				dtk_list_base_scroll_to_internal(self, found,
								GTK_LIST_SCROLL_NONE, NULL);
				return TRUE;
			}
		}
		return FALSE;
	}
	if (keyval != GDK_KEY_space)
		priv->typeahead_len = 0;
	gboolean ctrl = (modifiers & GDK_CONTROL_MASK) != 0;
	gboolean shift = (modifiers & GDK_SHIFT_MASK) != 0;
	gboolean select = !ctrl;
	/* Match GTK list bindings: plain selects, Ctrl moves focus only,
	 * Shift extends from the anchor, Ctrl+Shift toggles the range. */
	if (target != cursor) {
		dtk_list_base_set_cursor(self, target);
		base_select_key(self, target, select, ctrl && shift, shift);
		dtk_list_base_scroll_to_internal(self, target, GTK_LIST_SCROLL_NONE, NULL);
	} else if (select) {
		base_select_key(self, target, TRUE, ctrl && shift, shift);
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Scroll to                                                           */
/* ------------------------------------------------------------------ */

void dtk_list_base_scroll_to_internal(DtkListBase *self, guint pos, GtkListScrollFlags flags,
				      GtkScrollInfo *scroll)
{
	(void)scroll;
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (pos >= dtk_list_base_n_items(self))
		return;
	if (flags & GTK_LIST_SCROLL_FOCUS)
		dtk_list_base_set_cursor(self, pos);
	if (flags & GTK_LIST_SCROLL_SELECT)
		dtk_list_base_select_position(self, pos, TRUE);

	int viewport_w = 0, viewport_h = 0;
	double scroll_x = 0.0, scroll_y = 0.0;
	GtkAdjustment *hadj = NULL, *vadj = NULL;
	base_get_scroll_info(self, &viewport_w, &viewport_h, &scroll_x, &scroll_y, &hadj,
			     &vadj);
	if (viewport_h <= 0)
		return;
	int header_h = base_class(self)->get_header_height ?
		base_class(self)->get_header_height(self) : 0;
	base_update_total(self);
	int row_top = header_h + base_offset_for(self, pos);
	int row_h = base_height_for(self, pos);
	int row_bottom = row_top + row_h;
	int visible_top = (int)llround(scroll_y) + header_h;
	int visible_bottom = (int)llround(scroll_y) + viewport_h;
	double new_y = scroll_y;
	if (row_top < visible_top)
		new_y = row_top - header_h;
	else if (row_bottom > visible_bottom)
		new_y = row_bottom - viewport_h;
	double max_scroll = (double)(header_h + priv->total_height - viewport_h);
	if (max_scroll < 0.0)
		max_scroll = 0.0;
	if (new_y < 0.0)
		new_y = 0.0;
	if (new_y > max_scroll)
		new_y = max_scroll;
	if (vadj) {
		if (fabs(gtk_adjustment_get_value(vadj) - new_y) > 0.01)
			gtk_adjustment_set_value(vadj, new_y);
	} else if (fabs(scroll_y - new_y) > 0.01) {
		priv->scroll_y = new_y;
		priv->pending_relayout = TRUE;
		dtk_widget_queue_resize_up(GTK_WIDGET(self));
	}
	/* ColumnView may additionally scroll horizontally in its scroll_to. */
	(void)hadj;
}

/* ------------------------------------------------------------------ */
/* Flags                                                               */
/* ------------------------------------------------------------------ */

void dtk_list_base_set_single_click_internal(DtkListBase *self, gboolean single_click)
{
	g_return_if_fail(self != NULL);
	base_priv(self)->single_click_activate = single_click != FALSE;
}

gboolean dtk_list_base_get_single_click_internal(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, FALSE);
	return base_priv(self)->single_click_activate;
}

void dtk_list_base_set_show_separators_internal(DtkListBase *self, gboolean show)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	show = show != FALSE;
	if (priv->show_separators == show)
		return;
	priv->show_separators = show;
	if (show)
		gtk_widget_add_css_class(GTK_WIDGET(self), "separators");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(self), "separators");
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_list_base_get_show_separators_internal(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, FALSE);
	return base_priv(self)->show_separators;
}

void dtk_list_base_set_header_widget(DtkListBase *self, GtkWidget *header)
{
	g_return_if_fail(self != NULL);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->header_widget == header)
		return;
	if (priv->header_widget) {
		GtkWidget *old = priv->header_widget;
		priv->header_widget = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
		g_object_unref(old);
	}
	if (header) {
		priv->header_widget = g_object_ref_sink(header);
		if (gtk_widget_get_parent(header) == NULL)
			gtk_widget_set_parent(header, GTK_WIDGET(self));
		gtk_widget_insert_before(header, GTK_WIDGET(self), NULL);
	}
	dtk_list_base_request_relayout(self);
}

guint dtk_list_base_get_active_row_count(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, 0);
	DtkListBasePrivate *priv = base_priv(self);
	guint count = 0;
	if (priv->active_rows) {
		for (guint i = 0; i < priv->active_rows->len; i++) {
			DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
			if (row && row->bound)
				count++;
		}
	}
	return count;
}

guint dtk_list_base_get_pool_row_count(DtkListBase *self)
{
	g_return_val_if_fail(self != NULL, 0);
	DtkListBasePrivate *priv = base_priv(self);
	return priv->pool_rows ? priv->pool_rows->len : 0;
}

/* ------------------------------------------------------------------ */
/* GtkWidget vfuncs                                                    */
/* ------------------------------------------------------------------ */

static void dtk_list_base_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				  int *minimum, int *natural, int *minimum_baseline,
				  int *natural_baseline)
{
	(void)for_size;
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	const DtkListBaseHooks *klass = base_class(self);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int min = klass->get_min_width ? klass->get_min_width(self) : 0;
		int nat = klass->get_nat_width ? klass->get_nat_width(self) : min;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int header_h = klass->get_header_height ? klass->get_header_height(self) : 0;
		base_update_total(self);
		gint64 total = (gint64)header_h + priv->total_height;
		if (total > G_MAXINT)
			total = G_MAXINT;
		*minimum = (int)total;
		*natural = (int)total;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void dtk_list_base_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->destroying)
		return;
	/* Trigger layout update synchronously so scrolling/row realization stays in
	 * sync with hit-testing and painting. */
	base_update_visible(self);
	/* If queue_resize was requested during update, let the window run another
	 * layout pass; avoid re-entrant size_allocate. */
	(void)width;
	(void)height;
}

static void dtk_list_base_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	const DtkListBaseHooks *klass = base_class(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 0.0f);

	int x0 = (int)llround(priv->scroll_x);
	int y0 = (int)llround(priv->scroll_y);
	int header_h = priv->header_height;
	int rows_x = x0;
	int rows_y = y0 + header_h;
	int rows_w = priv->viewport_w;
	int rows_h = priv->viewport_h - header_h;
	if (rows_w < 0)
		rows_w = 0;
	if (rows_h < 0)
		rows_h = 0;

	if (rows_w > 0 && rows_h > 0 && priv->active_rows) {
		graphene_rect_t clip = GRAPHENE_RECT_INIT((float)rows_x, (float)rows_y,
							  (float)rows_w, (float)rows_h);
		gtk_snapshot_push_clip(snapshot, &clip);
		for (guint i = 0; i < priv->active_rows->len; i++) {
			DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
			if (!row || !row->bound)
				continue;
			if (row->position + 1 < (guint)priv->n_items &&
			    priv->show_separators) {
				const DtkStyle *style = dtk_style_get();
				guint32 line = dtk_style_token_color("dtk_row_border",
								     style->button_border);
				dtk_wx_draw_rounded(
					snapshot, 0.0f,
					(float)(header_h + base_offset_for(self, row->position) +
						base_height_for(self, row->position) - 1),
					(float)priv->content_width, 1.0f, 0.0f, line);
			}
		}
		for (guint i = 0; i < priv->active_rows->len; i++) {
			DtkListRow *row = g_ptr_array_index(priv->active_rows, i);
			if (row && row->bound)
				gtk_widget_snapshot_child(widget, GTK_WIDGET(row),
							  snapshot);
		}
		if (klass->snapshot_extra)
			klass->snapshot_extra(self, snapshot, rows_x, rows_y, rows_w,
					      rows_h);
		gtk_snapshot_pop(snapshot);
	}
	if (priv->header_widget && header_h > 0 && priv->viewport_w > 0) {
		graphene_rect_t clip = GRAPHENE_RECT_INIT((float)x0, (float)y0,
							  (float)priv->viewport_w,
							  (float)header_h);
		gtk_snapshot_push_clip(snapshot, &clip);
		gtk_widget_snapshot_child(widget, priv->header_widget, snapshot);
		gtk_snapshot_pop(snapshot);
	}
}

static gboolean dtk_list_base_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)x;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	gtk_widget_grab_focus(widget);
	priv->drag_scroll_active = FALSE;
	priv->drag_scroll_moved = FALSE;
	GtkAdjustment *vadj = list_vertical_adjustment(self);
	if (vadj) {
		priv->drag_scroll_active = TRUE;
		priv->drag_scroll_start_y = list_widget_root_y(widget, y);
		priv->drag_scroll_start_value = gtk_adjustment_get_value(vadj);
		priv->drag_scroll_velocity = 0.0;
		priv->drag_scroll_last_time = 0;
	}
	return TRUE;
}

static gboolean dtk_list_base_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->drag_scroll_active) {
		GtkAdjustment *vadj = list_vertical_adjustment(self);
		(void)list_scroll_drag_update(widget, vadj, priv->drag_scroll_start_y,
					      priv->drag_scroll_start_value,
					      &priv->drag_scroll_moved,
					      &priv->drag_scroll_velocity,
					      &priv->drag_scroll_last_time, y);
	}
	return gtk_widget_is_sensitive(widget);
}

static gboolean dtk_list_base_pointer_release(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->drag_scroll_active)
		list_scroll_drag_finish(self, priv->drag_scroll_moved,
					priv->drag_scroll_velocity,
					priv->drag_scroll_last_time);
	priv->drag_scroll_active = FALSE;
	priv->drag_scroll_moved = FALSE;
	priv->drag_scroll_velocity = 0.0;
	return gtk_widget_is_sensitive(widget);
}

static void dtk_list_base_pointer_cancel(GtkWidget *widget)
{
	DtkListBase *self = DTK_LIST_BASE(widget);
	DtkListBasePrivate *priv = base_priv(self);
	priv->drag_scroll_active = FALSE;
	priv->drag_scroll_moved = FALSE;
}

static void dtk_list_base_dispose(GObject *object)
{
	DtkListBase *self = DTK_LIST_BASE(object);
	DtkListBasePrivate *priv = base_priv(self);
	const DtkListBaseHooks *klass = base_class(self);
	if (priv->destroying) {
		G_OBJECT_CLASS(dtk_list_base_parent_class)->dispose(object);
		return;
	}
	priv->destroying = TRUE;
	if (priv->model) {
		if (priv->items_handler)
			g_signal_handler_disconnect(priv->model, priv->items_handler);
		if (priv->selection_handler)
			g_signal_handler_disconnect(priv->model, priv->selection_handler);
		priv->items_handler = 0;
		priv->selection_handler = 0;
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	base_teardown_all_rows(self);
	if (priv->header_widget) {
		GtkWidget *header = priv->header_widget;
		priv->header_widget = NULL;
		if (gtk_widget_get_parent(header) == GTK_WIDGET(self))
			gtk_widget_unparent(header);
		g_object_unref(header);
	}
	if (klass->dispose_extra)
		klass->dispose_extra(self);
	if (priv->active_rows) {
		g_ptr_array_unref(priv->active_rows);
		priv->active_rows = NULL;
	}
	if (priv->pool_rows) {
		g_ptr_array_unref(priv->pool_rows);
		priv->pool_rows = NULL;
	}
	G_OBJECT_CLASS(dtk_list_base_parent_class)->dispose(object);
}

static void dtk_list_base_finalize(GObject *object)
{
	DtkListBase *self = DTK_LIST_BASE(object);
	DtkListBasePrivate *priv = base_priv(self);
	if (priv->overrides) {
		g_array_unref(priv->overrides);
		priv->overrides = NULL;
	}
	G_OBJECT_CLASS(dtk_list_base_parent_class)->finalize(object);
}

static void dtk_list_base_class_init(DtkListBaseClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = dtk_list_base_dispose;
	object_class->finalize = dtk_list_base_finalize;
	widget_class->measure = dtk_list_base_measure;
	widget_class->size_allocate = dtk_list_base_size_allocate;
	widget_class->snapshot = dtk_list_base_snapshot;
	widget_class->pointer_press = dtk_list_base_pointer_press;
	widget_class->pointer_motion = dtk_list_base_pointer_motion;
	widget_class->pointer_release = dtk_list_base_pointer_release;
	widget_class->pointer_cancel = dtk_list_base_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "listbase");
}

static void dtk_list_base_init(DtkListBase *self)
{
	DtkListBasePrivate *priv = base_priv(self);
	priv->active_rows = g_ptr_array_new();
	priv->pool_rows = g_ptr_array_new();
	priv->overrides = g_array_new(FALSE, FALSE, sizeof(DtkHeightOverride));
	priv->base_height = base_default_height();
	priv->has_base_height = FALSE;
	priv->last_content_width = -1;
	priv->content_width = 0;
	priv->viewport_w = 0;
	priv->viewport_h = 0;
	priv->scroll_x = 0.0;
	priv->scroll_y = 0.0;
	priv->drag_scroll_active = FALSE;
	priv->drag_scroll_moved = FALSE;
	priv->drag_scroll_start_y = 0.0;
	priv->drag_scroll_start_value = 0.0;
	priv->drag_scroll_velocity = 0.0;
	priv->drag_scroll_last_time = 0;
	priv->total_height = 0;
	priv->n_items = 0;
	priv->cursor = GTK_INVALID_LIST_POSITION;
	priv->focused = FALSE;
	priv->destroying = FALSE;
	priv->updating = FALSE;
	priv->pending_relayout = FALSE;
	priv->single_click_activate = FALSE;
	priv->show_separators = FALSE;
	priv->typeahead[0] = '\0';
	priv->typeahead_len = 0;
	priv->typeahead_time = 0;
	priv->selection_anchor = GTK_INVALID_LIST_POSITION;
	priv->header_widget = NULL;
	priv->hooks = &empty_hooks;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	gtk_widget_set_focusable(GTK_WIDGET(self), TRUE);
	gtk_widget_set_hexpand(GTK_WIDGET(self), TRUE);
	gtk_widget_set_vexpand(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), base_key_handler, NULL);
	GtkEventController *focus = gtk_event_controller_focus_new();
	g_signal_connect(focus, "enter", G_CALLBACK(base_focus_enter), self);
	g_signal_connect(focus, "leave", G_CALLBACK(base_focus_leave), self);
	gtk_widget_add_controller(GTK_WIDGET(self), focus);
}
