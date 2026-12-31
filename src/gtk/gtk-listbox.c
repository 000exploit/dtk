/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkListBox / GtkListBoxRow — vertical selectable list container.
 *
 * Rows are GtkListBoxRow children laid out vertically; selection is tracked
 * on rows (GTK_STATE_FLAG_SELECTED), with ::row-selected / ::row-activated
 * signals, click selection, keyboard Up/Down/Home/End/Enter navigation and
 * CSS ``list`` / ``row`` nodes painted through the computed style contract.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"
#include "gtk-action-private.h"

#include <math.h>

struct _GtkListBox {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	gboolean activatable;
	gboolean selectable;
	gboolean selected;
	DtkActionHelper *action_helper;
} GtkListBoxRowPrivate;

typedef struct {
	GtkSelectionMode selection_mode;
	gboolean activate_on_single_click;
	gboolean show_separators;
	int tab_behavior;
	GListModel *bound_model; /* owned */
	gulong bound_handler;
	GtkListBoxCreateWidgetFunc create_func;
	gpointer create_data;
	GDestroyNotify create_data_free;
	gboolean binding_model;
	GtkListBoxRow *cursor_row; /* borrowed */
	gboolean focused;
	char typeahead[64];
	guint typeahead_len;
	gint64 typeahead_time;
	GtkAdjustment *adjustment; /* owned */
} GtkListBoxPrivate;

static void gtk_list_box_row_actionable_iface_init(GtkActionableInterface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkListBoxRow, gtk_list_box_row, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkListBoxRow)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE,
					      gtk_list_box_row_actionable_iface_init))
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkListBox, gtk_list_box, GTK_TYPE_WIDGET)

typedef enum {
	PROP_ROW_0 = 1500,
	PROP_ROW_CHILD,
	PROP_ROW_ACTIVATABLE,
	PROP_ROW_SELECTABLE,
	PROP_ROW_ACTION_NAME,
	PROP_ROW_ACTION_TARGET,
	N_ROW_PROPS
} ListBoxRowProp;

typedef enum {
	PROP_LIST_0 = 1600,
	PROP_LIST_SELECTION_MODE,
	PROP_LIST_ACTIVATE_ON_SINGLE_CLICK,
	PROP_LIST_SHOW_SEPARATORS,
	PROP_LIST_TAB_BEHAVIOR,
	N_LIST_PROPS
} ListBoxProp;

enum {
	SIG_ROW_ACTIVATE,
	N_ROW_SIGNALS
};

enum {
	SIG_LIST_ROW_ACTIVATED,
	SIG_LIST_ROW_SELECTED,
	N_LIST_SIGNALS
};

static GParamSpec *row_props[N_ROW_PROPS];
static GParamSpec *list_props[N_LIST_PROPS];
static guint row_signals[N_ROW_SIGNALS];
static guint list_signals[N_LIST_SIGNALS];

static GtkListBoxRowPrivate *row_priv(GtkListBoxRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LIST_BOX_ROW);
}

static GtkListBoxPrivate *list_priv(GtkListBox *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LIST_BOX);
}

/* ------------------------------------------------------------------ */
/* Focus visual                                                        */
/* ------------------------------------------------------------------ */

static void listbox_update_focus_visual(GtkListBox *box)
{
	if (!box || !GTK_IS_LIST_BOX(box))
		return;
	GtkListBoxPrivate *priv = list_priv(box);
	gboolean focused = priv->focused && gtk_widget_is_focus(GTK_WIDGET(box));
	GtkListBoxRow *current = NULL;
	if (focused) {
		if (priv->cursor_row)
			current = priv->cursor_row;
		if (!current) {
			for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l;
			     l = l->next) {
				GtkWidget *child = l->data;
				if (!GTK_IS_LIST_BOX_ROW(child))
					continue;
				if (row_priv(GTK_LIST_BOX_ROW(child))->selected) {
					current = GTK_LIST_BOX_ROW(child);
					break;
				}
			}
		}
	}
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child))
			continue;
		gboolean is_current = child == GTK_WIDGET(current);
		gtk_widget_set_state_flags(child, GTK_STATE_FLAG_FOCUSED, !is_current);
		if (is_current)
			gtk_widget_add_css_class(child, "focused");
		else
			gtk_widget_remove_css_class(child, "focused");
	}
}

/* ------------------------------------------------------------------ */
/* Selection helpers                                                   */
/* ------------------------------------------------------------------ */

static void row_set_selected_internal(GtkListBoxRow *row, gboolean selected)
{
	GtkListBoxRowPrivate *priv = row_priv(row);
	selected = selected != FALSE;
	if (priv->selected == selected)
		return;
	priv->selected = selected;
	gtk_widget_set_state_flags(GTK_WIDGET(row), GTK_STATE_FLAG_SELECTED, !selected);
	gtk_widget_queue_draw(GTK_WIDGET(row));
}

static void list_emit_row_selected(GtkListBox *box, GtkListBoxRow *row)
{
	listbox_update_focus_visual(box);
	g_signal_emit(box, list_signals[SIG_LIST_ROW_SELECTED], 0, row);
}

static void list_activate_row(GtkListBox *box, GtkListBoxRow *row)
{
	if (!row || !GTK_IS_LIST_BOX_ROW(row))
		return;
	GtkListBoxRowPrivate *rpriv = row_priv(row);
	if (!rpriv->activatable)
		return;
	g_signal_emit(row, row_signals[SIG_ROW_ACTIVATE], 0);
	if (rpriv->action_helper)
		dtk_action_helper_activate(rpriv->action_helper);
	g_signal_emit(box, list_signals[SIG_LIST_ROW_ACTIVATED], 0, row);
}

void gtk_list_box_select_row(GtkListBox *box, GtkListBoxRow *row)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	GtkListBoxPrivate *priv = list_priv(box);
	if (!row) {
		priv->cursor_row = NULL;
		gtk_list_box_unselect_all(box);
		return;
	}
	g_return_if_fail(GTK_IS_LIST_BOX_ROW(row));
	if (gtk_widget_get_parent(GTK_WIDGET(row)) != GTK_WIDGET(box))
		return;
	GtkListBoxRowPrivate *rpriv = row_priv(row);
	if (priv->selection_mode == GTK_SELECTION_NONE || !rpriv->selectable)
		return;
	priv->cursor_row = row;
	if (rpriv->selected) {
		listbox_update_focus_visual(box);
		return;
	}
	if (priv->selection_mode != GTK_SELECTION_MULTIPLE) {
		for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
			GtkWidget *child = l->data;
			if (!GTK_IS_LIST_BOX_ROW(child) || child == GTK_WIDGET(row))
				continue;
			if (row_priv(GTK_LIST_BOX_ROW(child))->selected)
				row_set_selected_internal(GTK_LIST_BOX_ROW(child), FALSE);
		}
	}
	row_set_selected_internal(row, TRUE);
	list_emit_row_selected(box, row);
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

void gtk_list_box_unselect_row(GtkListBox *box, GtkListBoxRow *row)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	if (!row || !GTK_IS_LIST_BOX_ROW(row))
		return;
	if (gtk_widget_get_parent(GTK_WIDGET(row)) != GTK_WIDGET(box))
		return;
	if (!row_priv(row)->selected)
		return;
	row_set_selected_internal(row, FALSE);
	GtkListBoxRow *selected = gtk_list_box_get_selected_row(box);
	if (!selected)
		list_emit_row_selected(box, NULL);
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

void gtk_list_box_unselect_all(GtkListBox *box)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	gboolean had_selection = FALSE;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child))
			continue;
		if (row_priv(GTK_LIST_BOX_ROW(child))->selected) {
			row_set_selected_internal(GTK_LIST_BOX_ROW(child), FALSE);
			had_selection = TRUE;
		}
	}
	if (had_selection) {
		list_emit_row_selected(box, NULL);
		gtk_widget_queue_draw(GTK_WIDGET(box));
	}
}

void gtk_list_box_select_all(GtkListBox *box)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	if (list_priv(box)->selection_mode != GTK_SELECTION_MULTIPLE)
		return;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child))
			continue;
		GtkListBoxRow *row = GTK_LIST_BOX_ROW(child);
		GtkListBoxRowPrivate *rpriv = row_priv(row);
		if (!rpriv->selectable || rpriv->selected)
			continue;
		row_set_selected_internal(row, TRUE);
		list_emit_row_selected(box, row);
	}
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

GtkListBoxRow *gtk_list_box_get_selected_row(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), NULL);
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (GTK_IS_LIST_BOX_ROW(child) && row_priv(GTK_LIST_BOX_ROW(child))->selected)
			return GTK_LIST_BOX_ROW(child);
	}
	return NULL;
}

GList *gtk_list_box_get_selected_rows(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), NULL);
	GList *result = NULL;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (GTK_IS_LIST_BOX_ROW(child) && row_priv(GTK_LIST_BOX_ROW(child))->selected)
			result = g_list_append(result, child);
	}
	return result;
}

/* ------------------------------------------------------------------ */
/* GtkListBoxRow                                                       */
/* ------------------------------------------------------------------ */

void gtk_list_box_row_set_child(GtkListBoxRow *row, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_LIST_BOX_ROW(row));
	GtkListBoxRowPrivate *priv = row_priv(row);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(old);
	}
	if (child) {
		gtk_widget_set_parent(child, GTK_WIDGET(row));
		priv->child = child;
	}
	g_object_notify_by_pspec(G_OBJECT(row), row_props[PROP_ROW_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(row));
	gtk_widget_queue_draw(GTK_WIDGET(row));
}

GtkWidget *gtk_list_box_row_get_child(GtkListBoxRow *row)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX_ROW(row), NULL);
	return row_priv(row)->child;
}

void gtk_list_box_row_set_activatable(GtkListBoxRow *row, gboolean activatable)
{
	g_return_if_fail(GTK_IS_LIST_BOX_ROW(row));
	GtkListBoxRowPrivate *priv = row_priv(row);
	gboolean v = activatable != FALSE;
	if (priv->activatable == v)
		return;
	priv->activatable = v;
	g_object_notify_by_pspec(G_OBJECT(row), row_props[PROP_ROW_ACTIVATABLE]);
}

gboolean gtk_list_box_row_get_activatable(GtkListBoxRow *row)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX_ROW(row), FALSE);
	return row_priv(row)->activatable;
}

void gtk_list_box_row_set_selectable(GtkListBoxRow *row, gboolean selectable)
{
	g_return_if_fail(GTK_IS_LIST_BOX_ROW(row));
	GtkListBoxRowPrivate *priv = row_priv(row);
	gboolean v = selectable != FALSE;
	if (priv->selectable == v)
		return;
	priv->selectable = v;
	if (!v && priv->selected) {
		GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(row));
		if (parent && GTK_IS_LIST_BOX(parent))
			gtk_list_box_unselect_row(GTK_LIST_BOX(parent), row);
		else
			row_set_selected_internal(row, FALSE);
	}
	g_object_notify_by_pspec(G_OBJECT(row), row_props[PROP_ROW_SELECTABLE]);
}

gboolean gtk_list_box_row_get_selectable(GtkListBoxRow *row)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX_ROW(row), FALSE);
	return row_priv(row)->selectable;
}

int gtk_list_box_row_get_index(GtkListBoxRow *row)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX_ROW(row), -1);
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(row));
	if (!parent || !GTK_IS_LIST_BOX(parent))
		return -1;
	int index = 0;
	for (GList *l = dtk_widget_get_children(parent); l; l = l->next) {
		if (l->data == GTK_WIDGET(row))
			return index;
		if (GTK_IS_LIST_BOX_ROW(l->data))
			index++;
	}
	return -1;
}

void gtk_list_box_row_changed(GtkListBoxRow *row)
{
	g_return_if_fail(GTK_IS_LIST_BOX_ROW(row));
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(row));
	if (parent)
		gtk_widget_queue_resize(parent);
	gtk_widget_queue_resize(GTK_WIDGET(row));
	gtk_widget_queue_draw(GTK_WIDGET(row));
}

gboolean gtk_list_box_row_is_selected(GtkListBoxRow *row)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX_ROW(row), FALSE);
	return row_priv(row)->selected;
}

static void gtk_list_box_row_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(widget);
	GtkListBoxRowPrivate *priv = row_priv(row);
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int child_for = -1;
	if (for_size >= 0) {
		int cross_pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pt + pb : pl + pr;
		child_for = for_size - cross_pad;
		if (child_for < 0)
			child_for = 0;
	}
	int cmin = 0, cnat = 0;
	if (priv->child && gtk_widget_should_layout(priv->child))
		gtk_widget_measure(priv->child, orientation, child_for, &cmin, &cnat, NULL,
				   NULL);
	int extra_w = 0, extra_h = 0;
	dtk_wx_min_size(widget, 0, 0, &extra_w, &extra_h);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int min = cmin + pl + pr;
		int nat = cnat + pl + pr;
		if (extra_w > min)
			min = extra_w;
		if (extra_w > nat)
			nat = extra_w;
		*minimum = min;
		*natural = nat;
	} else {
		int min = cmin + pt + pb;
		int nat = cnat + pt + pb;
		if (min < 24)
			min = 24;
		if (nat < 24)
			nat = 24;
		if (extra_h > min)
			min = extra_h;
		if (extra_h > nat)
			nat = extra_h;
		*minimum = min;
		*natural = nat;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_list_box_row_size_allocate(GtkWidget *widget, int width, int height,
					   int baseline)
{
	(void)baseline;
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(widget);
	GtkListBoxRowPrivate *priv = row_priv(row);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int cw = width - pl - pr;
	int ch = height - pt - pb;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	int child_w = cw, child_h = ch;
	int x = pl, y = pt;
	GtkAlign halign = gtk_widget_get_halign(priv->child);
	GtkAlign valign = gtk_widget_get_valign(priv->child);
	if (halign != GTK_ALIGN_FILL) {
		int mn = 0, nat = 0;
		gtk_widget_measure(priv->child, GTK_ORIENTATION_HORIZONTAL, -1, &mn, &nat,
				   NULL, NULL);
		child_w = CLAMP(nat, 0, cw);
		if (halign == GTK_ALIGN_CENTER)
			x = pl + (cw - child_w) / 2;
		else if (halign == GTK_ALIGN_END)
			x = pl + cw - child_w;
	}
	if (valign != GTK_ALIGN_FILL) {
		int mn = 0, nat = 0;
		gtk_widget_measure(priv->child, GTK_ORIENTATION_VERTICAL, child_w, &mn, &nat,
				   NULL, NULL);
		child_h = CLAMP(nat, 0, ch);
		if (valign == GTK_ALIGN_CENTER)
			y = pt + (ch - child_h) / 2;
		else if (valign == GTK_ALIGN_END)
			y = pt + ch - child_h;
	}
	dtk_widget_layout_child(widget, priv->child, x, y, child_w, child_h, -1);
}

static void gtk_list_box_row_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(widget);
	GtkListBoxRowPrivate *priv = row_priv(row);
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean prelight = (state & GTK_STATE_FLAG_PRELIGHT) != 0;
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w > 0.0f && h > 0.0f) {
		if (dtk_wx_has_box(css)) {
			dtk_widget_paint_background(widget, snapshot, 4.0f);
		} else {
			if (priv->selected) {
				dtk_wx_draw_rounded(
					snapshot, 0.0f, 0.0f, w, h, 4.0f,
					insensitive ? style->button_disabled_bg :
						      style->accent);
			} else if (prelight && !insensitive) {
				dtk_wx_draw_rounded(snapshot, 0.0f, 0.0f, w, h, 4.0f,
						    style->button_hover_bg);
			}
			if (css && css->outline_width > 0)
				dtk_widget_paint_outline(widget, snapshot, 4.0f);
		}
	}
	dtk_widget_snapshot_children(widget, snapshot);
}

static GtkListBox *row_get_listbox(GtkListBoxRow *row)
{
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(row));
	return parent && GTK_IS_LIST_BOX(parent) ? GTK_LIST_BOX(parent) : NULL;
}

static gboolean gtk_list_box_row_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(widget);
	GtkListBox *box = row_get_listbox(row);
	if (!box)
		return FALSE;
	gtk_widget_grab_focus(GTK_WIDGET(box));
	GtkListBoxPrivate *priv = list_priv(box);
	GtkListBoxRowPrivate *rpriv = row_priv(row);
	if (priv->selection_mode != GTK_SELECTION_NONE && rpriv->selectable) {
		if (priv->selection_mode == GTK_SELECTION_MULTIPLE && rpriv->selected)
			gtk_list_box_unselect_row(box, row);
		else
			gtk_list_box_select_row(box, row);
	}
	priv->cursor_row = row;
	listbox_update_focus_visual(box);
	return TRUE;
}

static gboolean gtk_list_box_row_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(widget);
	GtkListBox *box = row_get_listbox(row);
	if (!box)
		return FALSE;
	GtkListBoxPrivate *priv = list_priv(box);
	if (priv->activate_on_single_click)
		list_activate_row(box, row);
	return TRUE;
}

static gboolean gtk_list_box_row_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	return gtk_widget_is_sensitive(widget);
}

static void gtk_list_box_row_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(object);
	switch (prop_id) {
	case PROP_ROW_CHILD:
		gtk_list_box_row_set_child(row, g_value_get_object(value));
		break;
	case PROP_ROW_ACTIVATABLE:
		gtk_list_box_row_set_activatable(row, g_value_get_boolean(value));
		break;
	case PROP_ROW_SELECTABLE:
		gtk_list_box_row_set_selectable(row, g_value_get_boolean(value));
		break;
	case PROP_ROW_ACTION_NAME:
		gtk_actionable_set_action_name(GTK_ACTIONABLE(row), g_value_get_string(value));
		break;
	case PROP_ROW_ACTION_TARGET:
		gtk_actionable_set_action_target_value(GTK_ACTIONABLE(row),
						       g_value_get_variant(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_list_box_row_parent_class)->set_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_list_box_row_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	GtkListBoxRow *row = GTK_LIST_BOX_ROW(object);
	GtkListBoxRowPrivate *priv = row_priv(row);
	switch (prop_id) {
	case PROP_ROW_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PROP_ROW_ACTIVATABLE:
		g_value_set_boolean(value, priv->activatable);
		break;
	case PROP_ROW_SELECTABLE:
		g_value_set_boolean(value, priv->selectable);
		break;
	case PROP_ROW_ACTION_NAME:
		g_value_set_string(value, gtk_actionable_get_action_name(GTK_ACTIONABLE(row)));
		break;
	case PROP_ROW_ACTION_TARGET: {
		GVariant *target = gtk_actionable_get_action_target_value(GTK_ACTIONABLE(row));
		g_value_set_variant(value, target);
		break;
	}
	default:
		G_OBJECT_CLASS(gtk_list_box_row_parent_class)->get_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_list_box_row_dispose(GObject *object)
{
	GtkListBoxRowPrivate *priv = row_priv(GTK_LIST_BOX_ROW(object));
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(child);
	}
	if (priv->action_helper) {
		DtkActionHelper *helper = priv->action_helper;
		priv->action_helper = NULL;
		dtk_action_helper_free(helper);
	}
	G_OBJECT_CLASS(gtk_list_box_row_parent_class)->dispose(object);
}

static const char *gtk_list_box_row_get_action_name(GtkActionable *actionable)
{
	GtkListBoxRowPrivate *priv = row_priv(GTK_LIST_BOX_ROW(actionable));
	return dtk_action_helper_get_action_name(priv->action_helper);
}

static GVariant *gtk_list_box_row_get_action_target_value(GtkActionable *actionable)
{
	GtkListBoxRowPrivate *priv = row_priv(GTK_LIST_BOX_ROW(actionable));
	return dtk_action_helper_get_target_value(priv->action_helper);
}

static void gtk_list_box_row_set_action_name(GtkActionable *actionable, const char *action_name)
{
	GtkListBoxRowPrivate *priv = row_priv(GTK_LIST_BOX_ROW(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_action_name(priv->action_helper, action_name);
}

static void gtk_list_box_row_set_action_target_value(GtkActionable *actionable,
						     GVariant *target_value)
{
	GtkListBoxRowPrivate *priv = row_priv(GTK_LIST_BOX_ROW(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_target_value(priv->action_helper, target_value);
}

static void gtk_list_box_row_actionable_iface_init(GtkActionableInterface *iface)
{
	iface->get_action_name = gtk_list_box_row_get_action_name;
	iface->set_action_name = gtk_list_box_row_set_action_name;
	iface->get_action_target_value = gtk_list_box_row_get_action_target_value;
	iface->set_action_target_value = gtk_list_box_row_set_action_target_value;
}

static void gtk_list_box_row_class_init(GtkListBoxRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_list_box_row_set_property;
	object_class->get_property = gtk_list_box_row_get_property;
	object_class->dispose = gtk_list_box_row_dispose;
	widget_class->measure = gtk_list_box_row_measure;
	widget_class->size_allocate = gtk_list_box_row_size_allocate;
	widget_class->snapshot = gtk_list_box_row_snapshot;
	widget_class->pointer_press = gtk_list_box_row_pointer_press;
	widget_class->pointer_release = gtk_list_box_row_pointer_release;
	widget_class->pointer_motion = gtk_list_box_row_pointer_motion;
	gtk_widget_class_set_css_name(widget_class, "row");

	row_props[PROP_ROW_CHILD] =
		g_param_spec_object("child", "Child", "Row child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	row_props[PROP_ROW_ACTIVATABLE] =
		g_param_spec_boolean("activatable", "Activatable", "Row can be activated", TRUE,
				     G_PARAM_READWRITE);
	row_props[PROP_ROW_SELECTABLE] =
		g_param_spec_boolean("selectable", "Selectable", "Row can be selected", TRUE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_ROW_PROPS, row_props);
	g_object_class_override_property(object_class, PROP_ROW_ACTION_NAME, "action-name");
	g_object_class_override_property(object_class, PROP_ROW_ACTION_TARGET, "action-target");

	row_signals[SIG_ROW_ACTIVATE] =
		g_signal_new("activate", GTK_TYPE_LIST_BOX_ROW, G_SIGNAL_RUN_FIRST,
			     (guint)G_STRUCT_OFFSET(GtkListBoxRowClass, activate), NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
}

static void gtk_list_box_row_init(GtkListBoxRow *self)
{
	GtkListBoxRowPrivate *priv = row_priv(self);
	priv->child = NULL;
	priv->activatable = TRUE;
	priv->selectable = TRUE;
	priv->selected = FALSE;
	priv->action_helper = NULL;
}

GtkWidget *gtk_list_box_row_new(void)
{
	return g_object_new(GTK_TYPE_LIST_BOX_ROW, NULL);
}

/* ------------------------------------------------------------------ */
/* GtkListBox                                                          */
/* ------------------------------------------------------------------ */

static guint count_visible_rows(GtkListBox *box)
{
	guint count = 0;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		if (GTK_IS_LIST_BOX_ROW(l->data) && gtk_widget_should_layout(l->data))
			count++;
	}
	return count;
}

static gboolean list_is_boxed(GtkWidget *widget)
{
	return widget && gtk_widget_has_css_class(widget, "boxed-list");
}

static guint list_visible_row_count(GtkWidget *widget)
{
	guint count = 0;
	for (GList *l = dtk_widget_get_children(widget); l; l = l->next) {
		if (GTK_IS_LIST_BOX_ROW(l->data) && gtk_widget_should_layout(l->data))
			count++;
	}
	return count;
}

static void gtk_list_box_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *minimum_baseline,
				 int *natural_baseline)
{
	GtkListBox *box = GTK_LIST_BOX(widget);
	GtkListBoxPrivate *priv = list_priv(box);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int child_for = -1;
	if (for_size >= 0) {
		int cross_pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pt + pb : pl + pr;
		child_for = for_size - cross_pad;
		if (child_for < 0)
			child_for = 0;
	}
	int max_min = 0, max_nat = 0, sum_min = 0, sum_nat = 0;
	guint visible = 0;
	for (GList *l = dtk_widget_get_children(widget); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child))
			continue;
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, orientation, child_for, &cmin, &cnat, NULL, NULL);
		if (cmin > max_min)
			max_min = cmin;
		if (cnat > max_nat)
			max_nat = cnat;
		sum_min += cmin;
		sum_nat += cnat;
		visible++;
	}
	int extra_w = 0, extra_h = 0;
	dtk_wx_min_size(widget, 0, 0, &extra_w, &extra_h);
	gboolean boxed = list_is_boxed(widget);
	int sep = (((priv->show_separators || boxed) && visible > 1) ? (int)visible - 1 : 0);
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min = max_min + pl + pr;
		nat = max_nat + pl + pr;
		if (extra_w > min)
			min = extra_w;
		if (extra_w > nat)
			nat = extra_w;
	} else {
		min = sum_min + pt + pb + sep;
		nat = sum_nat + pt + pb + sep;
		if (extra_h > min)
			min = extra_h;
		if (extra_h > nat)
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

static void gtk_list_box_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)height;
	(void)baseline;
	GtkListBox *box = GTK_LIST_BOX(widget);
	GtkListBoxPrivate *priv = list_priv(box);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int inner_w = width - pl - pr;
	if (inner_w < 0)
		inner_w = 0;
	int y = pt;
	gboolean boxed = list_is_boxed(widget);
	int sep = (priv->show_separators || boxed) ? 1 : 0;
	guint total = list_visible_row_count(widget);
	guint seen = 0;
	for (GList *l = dtk_widget_get_children(widget); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child))
			continue;
		int cmin_h = 0, cnat_h = 0;
		gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, inner_w, &cmin_h, &cnat_h,
				   NULL, NULL);
		int row_h = cnat_h;
		if (row_h < cmin_h)
			row_h = cmin_h;
		dtk_widget_layout_child(widget, child, pl, y, inner_w, row_h, -1);
		seen++;
		y += row_h + ((seen < total) ? sep : 0);
	}
}

static void gtk_list_box_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkListBox *box = GTK_LIST_BOX(widget);
	GtkListBoxPrivate *priv = list_priv(box);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	gboolean boxed = list_is_boxed(widget);
	gboolean clipped = FALSE;
	float radii[4];
	dtk_css_style_get_radii(css, 0.0f, radii);
	gboolean any_radius = FALSE;
	for (int i = 0; i < 4; i++)
		if (radii[i] > 0.0f)
			any_radius = TRUE;
	if (any_radius && w > 0 && h > 0) {
		GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(0.0f, 0.0f, (float)w, (float)h);
		for (int i = 0; i < 4; i++)
			clip.corner[i] = (graphene_size_t)GRAPHENE_SIZE_INIT(radii[i],
									     radii[i]);
		gtk_snapshot_push_rounded_clip(snapshot, &clip);
		clipped = TRUE;
	}
	guint total = count_visible_rows(box);
	guint seen = 0;
	for (GList *l = dtk_widget_get_children(widget); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child))
			continue;
		gtk_widget_snapshot_child(widget, child, snapshot);
		seen++;
		if ((priv->show_separators || boxed) && seen < total) {
			GtkAllocation alloc;
			gtk_widget_get_allocation(child, &alloc);
			gboolean expander = gtk_widget_has_css_class(child, "expander-row");
			guint32 line = boxed ?
					       dtk_style_token_color(expander ?
								     "dtk_nested_row_border" :
								     "dtk_row_border",
							     dtk_style_get()->button_border) :
					       dtk_style_get()->button_border;
			int ly = alloc.y + alloc.height;
			int lw = w - pl - pr;
			if (lw > 0)
				dtk_wx_draw_rounded(snapshot, (float)pl, (float)ly, (float)lw,
						    1.0f, 0.0f, line);
		}
	}
	if (clipped)
		gtk_snapshot_pop(snapshot);
}

static GtkListBoxRow *listbox_visible_selected_row(GtkListBox *box)
{
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child))
			continue;
		if (row_priv(GTK_LIST_BOX_ROW(child))->selected)
			return GTK_LIST_BOX_ROW(child);
	}
	return NULL;
}

static void listbox_collect_selectable_rows(GtkListBox *box, GPtrArray *rows)
{
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child))
			continue;
		if (!gtk_widget_is_sensitive(child))
			continue;
		if (!row_priv(GTK_LIST_BOX_ROW(child))->selectable)
			continue;
		g_ptr_array_add(rows, child);
	}
}

static GtkListBoxRow *listbox_row_by_text_prefix(GtkListBox *box, const char *prefix,
						  GtkListBoxRow *start_after)
{
	GList *children = dtk_widget_get_children(GTK_WIDGET(box));
	GtkListBoxRow *first = NULL;
	GtkListBoxRow *found = NULL;
	gsize plen = strlen(prefix);
	if (!prefix || plen == 0)
		return NULL;
	for (GList *l = children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child) ||
		    !gtk_widget_is_sensitive(child))
			continue;
		GtkListBoxRow *row = GTK_LIST_BOX_ROW(child);
		if (!row_priv(row)->selectable)
			continue;
		char *text = dtk_widget_collect_text(child);
		if (!text)
			continue;
		char *p = text;
		while (*p && g_ascii_isspace(*p))
			p++;
		gboolean match = g_ascii_strncasecmp(p, prefix, plen) == 0;
		g_free(text);
		if (!match)
			continue;
		if (!first)
			first = row;
		if (start_after) {
			/* Accept matches after the start row (wrap around below). */
			GList *start_link = g_list_find(children, start_after);
			if (start_link && l == start_link)
				continue;
		}
		found = row;
		break;
	}
	if (found)
		return found;
	if (start_after) {
		/* Wrap: find first matching row before start (already found as first
		 * would be start if it matches; scan from beginning skipping start). */
		for (GList *l = children; l; l = l->next) {
			GtkWidget *child = l->data;
			if (!GTK_IS_LIST_BOX_ROW(child) ||
			    !gtk_widget_should_layout(child) ||
			    !gtk_widget_is_sensitive(child))
				continue;
			GtkListBoxRow *row = GTK_LIST_BOX_ROW(child);
			if (row == start_after || !row_priv(row)->selectable)
				continue;
			char *text = dtk_widget_collect_text(child);
			if (!text)
				continue;
			char *p = text;
			while (*p && g_ascii_isspace(*p))
				p++;
			gboolean match = g_ascii_strncasecmp(p, prefix, plen) == 0;
			g_free(text);
			if (match) {
				found = row;
				break;
			}
		}
	}
	return found ? found : first;
}

static void listbox_scroll_to_row(GtkListBox *box, GtkListBoxRow *row)
{
	if (!box || !row)
		return;
	GtkWidget *sw_widget = gtk_widget_get_ancestor(GTK_WIDGET(box),
						       GTK_TYPE_SCROLLED_WINDOW);
	if (!sw_widget)
		return;
	GtkAdjustment *vadj =
		gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw_widget));
	if (!vadj)
		return;
	graphene_rect_t bounds;
	if (!gtk_widget_compute_bounds(GTK_WIDGET(row), sw_widget, &bounds))
		return;
	double value = gtk_adjustment_get_value(vadj);
	double page = gtk_adjustment_get_page_size(vadj);
	if (page <= 0.0)
		page = (double)gtk_widget_get_height(sw_widget);
	double upper = gtk_adjustment_get_upper(vadj);
	if (page <= 0.0)
		return;
	double new_value = value;
	if (bounds.origin.y < 0.0)
		new_value = value + bounds.origin.y;
	else if (bounds.origin.y + bounds.size.height > page)
		new_value = value + (bounds.origin.y + bounds.size.height - page);
	double max_value = upper - page;
	if (max_value < 0.0)
		max_value = 0.0;
	if (new_value < 0.0)
		new_value = 0.0;
	if (new_value > max_value)
		new_value = max_value;
	if (fabs(new_value - value) > 0.5)
		gtk_adjustment_set_value(vadj, new_value);
}

static int listbox_page_size(GtkListBox *box, GPtrArray *rows, int current_index)
{
	int row_h = 24;
	if (current_index >= 0 && current_index < (int)rows->len) {
		GtkWidget *row = g_ptr_array_index(rows, (guint)current_index);
		int h = gtk_widget_get_height(row);
		if (h > 0)
			row_h = h;
	} else if (rows->len > 0) {
		int h = gtk_widget_get_height(g_ptr_array_index(rows, 0));
		if (h > 0)
			row_h = h;
	}
	int visible_h = 0;
	GtkWidget *sw_widget = gtk_widget_get_ancestor(GTK_WIDGET(box),
						       GTK_TYPE_SCROLLED_WINDOW);
	if (sw_widget)
		visible_h = gtk_widget_get_height(sw_widget);
	if (visible_h <= 0)
		return 5;
	int page = visible_h / (row_h > 0 ? row_h : 24);
	if (page < 1)
		page = 1;
	return page;
}

static GtkListBoxRow *listbox_current_row(GtkListBox *box)
{
	GtkListBoxPrivate *priv = list_priv(box);
	if (priv->cursor_row)
		return priv->cursor_row;
	return listbox_visible_selected_row(box);
}

static void listbox_move_focus_out(GtkListBox *box, gboolean backward)
{
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(box));
	while (parent && !GTK_IS_ROOT(parent))
		parent = gtk_widget_get_parent(parent);
	if (!parent)
		return;
	gtk_widget_child_focus(parent,
			       backward ? GTK_DIR_TAB_BACKWARD : GTK_DIR_TAB_FORWARD);
}

static void listbox_select_with_modifiers(GtkListBox *box, GtkListBoxRow *row,
					  gboolean extend, gboolean modify)
{
	GtkListBoxPrivate *priv = list_priv(box);
	if (!row)
		return;
	GtkListBoxRow *anchor = listbox_visible_selected_row(box);
	if (priv->selection_mode == GTK_SELECTION_MULTIPLE && extend && anchor &&
	    anchor != row) {
		int a = gtk_list_box_row_get_index(anchor);
		int b = gtk_list_box_row_get_index(row);
		if (a > b) {
			int tmp = a;
			a = b;
			b = tmp;
		}
		gtk_list_box_unselect_all(box);
		for (int i = a; i <= b; i++) {
			GtkListBoxRow *r = gtk_list_box_get_row_at_index(box, i);
			if (r && row_priv(r)->selectable)
				gtk_list_box_select_row(box, r);
		}
		gtk_list_box_select_row(box, row);
		return;
	}
	if (priv->selection_mode == GTK_SELECTION_MULTIPLE) {
		if (modify) {
			if (row_priv(row)->selected)
				gtk_list_box_unselect_row(box, row);
			else
				gtk_list_box_select_row(box, row);
		} else if (!row_priv(row)->selected) {
			gtk_list_box_unselect_all(box);
			gtk_list_box_select_row(box, row);
		} else {
			gtk_list_box_select_row(box, row);
		}
		return;
	}
	if (modify) {
		gboolean was = row_priv(row)->selected;
		if (was)
			gtk_list_box_unselect_row(box, row);
		else
			gtk_list_box_select_row(box, row);
	} else {
		gtk_list_box_select_row(box, row);
	}
}

static gboolean gtk_list_box_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return type == GDK_KEY_RELEASE;
	GtkListBox *box = GTK_LIST_BOX(widget);
	GtkListBoxPrivate *priv = list_priv(box);
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (modifiers & GDK_ALT_MASK)
		return FALSE;
	if ((modifiers & GDK_CONTROL_MASK) && (keyval == 'a' || keyval == 'A')) {
		if (priv->selection_mode == GTK_SELECTION_MULTIPLE) {
			if (modifiers & GDK_SHIFT_MASK)
				gtk_list_box_unselect_all(box);
			else
				gtk_list_box_select_all(box);
			return TRUE;
		}
		return FALSE;
	}
	gboolean ctrl = (modifiers & GDK_CONTROL_MASK) != 0;
	gboolean shift = (modifiers & GDK_SHIFT_MASK) != 0;
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter ||
	    keyval == GDK_KEY_space) {
		GtkListBoxRow *current = listbox_current_row(box);
		if (!current)
			return FALSE;
		if (keyval == GDK_KEY_space && ctrl) {
			/* Toggle cursor row selection like GTK's toggle-cursor-row. */
			if (priv->selection_mode == GTK_SELECTION_MULTIPLE ||
			    priv->selection_mode == GTK_SELECTION_SINGLE) {
				if (row_priv(current)->selected &&
				    priv->selection_mode == GTK_SELECTION_MULTIPLE)
					gtk_list_box_unselect_row(box, current);
				else
					listbox_select_with_modifiers(box, current, FALSE,
								      TRUE);
				return TRUE;
			}
			return TRUE;
		}
		if (priv->selection_mode != GTK_SELECTION_NONE)
			gtk_list_box_select_row(box, current);
		list_activate_row(box, current);
		return TRUE;
	}
	GPtrArray *rows = g_ptr_array_new();
	listbox_collect_selectable_rows(box, rows);
	if (rows->len == 0) {
		g_ptr_array_free(rows, TRUE);
		return FALSE;
	}
	GtkListBoxRow *current = listbox_current_row(box);
	int index = -1;
	for (guint i = 0; i < rows->len; i++) {
		if (g_ptr_array_index(rows, i) == current) {
			index = (int)i;
			break;
		}
	}
	int target = index;
	gboolean handled = TRUE;
	gboolean vertical_move = FALSE;
	switch (keyval) {
	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		target = index < 0 ? (int)rows->len - 1 : index - 1;
		vertical_move = TRUE;
		break;
	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		target = index < 0 ? 0 : index + 1;
		vertical_move = TRUE;
		break;
	case GDK_KEY_Home:
	case GDK_KEY_KP_Home:
		target = 0;
		break;
	case GDK_KEY_End:
	case GDK_KEY_KP_End:
		target = (int)rows->len - 1;
		break;
	case GDK_KEY_Page_Up:
	case GDK_KEY_KP_Page_Up: {
		int page = listbox_page_size(box, rows, index);
		target = index < 0 ? 0 : index - page;
		vertical_move = TRUE;
		break;
	}
	case GDK_KEY_Page_Down:
	case GDK_KEY_KP_Page_Down: {
		int page = listbox_page_size(box, rows, index);
		target = index < 0 ? 0 : index + page;
		vertical_move = TRUE;
		break;
	}
	default:
		handled = FALSE;
		break;
	}
	if (handled) {
		if (target < 0)
			target = 0;
		if (target >= (int)rows->len)
			target = (int)rows->len - 1;
		if (vertical_move && index >= 0 && target == index) {
			/* Reached the edge: let keyboard focus leave the list. */
			g_ptr_array_free(rows, TRUE);
			listbox_move_focus_out(box, keyval == GDK_KEY_Up ||
						    keyval == GDK_KEY_KP_Up ||
						    keyval == GDK_KEY_Page_Up ||
						    keyval == GDK_KEY_KP_Page_Up);
			return TRUE;
		}
		GtkListBoxRow *row = GTK_LIST_BOX_ROW(g_ptr_array_index(rows, (guint)target));
		priv->cursor_row = row;
		if (!ctrl)
			listbox_select_with_modifiers(box, row, shift, FALSE);
		listbox_update_focus_visual(box);
		listbox_scroll_to_row(box, row);
		priv->typeahead_len = 0;
		priv->typeahead[0] = '\0';
		g_ptr_array_free(rows, TRUE);
		return TRUE;
	}
	g_ptr_array_free(rows, TRUE);
	/* Typeahead search over selectable rows. */
	if (!(modifiers & (GDK_CONTROL_MASK | GDK_ALT_MASK)) &&
	    keyval >= 0x20 && keyval < 0x7f && keyval != GDK_KEY_space) {
		gint64 now = g_get_monotonic_time();
		if (now - priv->typeahead_time > 1000000)
			priv->typeahead_len = 0;
		if (priv->typeahead_len + 1 >= sizeof(priv->typeahead))
			priv->typeahead_len = 0;
		priv->typeahead[priv->typeahead_len++] =
			(char)g_ascii_tolower((int)keyval);
		priv->typeahead[priv->typeahead_len] = '\0';
		priv->typeahead_time = now;
		GtkListBoxRow *match =
			listbox_row_by_text_prefix(box, priv->typeahead,
						   index >= 0 ? current : NULL);
		if (match) {
			priv->cursor_row = match;
			gtk_list_box_select_row(box, match);
			listbox_update_focus_visual(box);
			listbox_scroll_to_row(box, match);
		}
		return TRUE;
	}
	return FALSE;
}

/* Match GTK 4.24: non-GtkListBoxRow children are wrapped in an implicit
 * GtkListBoxRow on insert/append/prepend. */
static GtkListBoxRow *list_box_row_from_widget(GtkWidget *widget)
{
	if (!widget)
		return NULL;
	if (GTK_IS_LIST_BOX_ROW(widget))
		return GTK_LIST_BOX_ROW(widget);
	GtkWidget *row = gtk_list_box_row_new();
	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), widget);
	return GTK_LIST_BOX_ROW(row);
}

static void listbox_insert_at(GtkListBox *box, GtkWidget *child, int position)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && parent != GTK_WIDGET(box)) {
		g_warning("gtk_list_box_insert: row already has a different parent");
		return;
	}
	GtkListBoxRow *row = list_box_row_from_widget(child);
	GtkWidget *row_widget = GTK_WIDGET(row);
	if (!gtk_widget_get_parent(row_widget))
		gtk_widget_set_parent(row_widget, GTK_WIDGET(box));
	GtkWidgetPrivate *pp = dtk_widget_get_priv(GTK_WIDGET(box));
	int n = (int)g_list_length(pp->children);
	if (position < 0 || position >= n)
		return;
	pp->children = g_list_remove(pp->children, row_widget);
	pp->children = g_list_insert(pp->children, row_widget, position);
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

void gtk_list_box_prepend(GtkListBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	listbox_insert_at(box, child, 0);
}

void gtk_list_box_append(GtkListBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkListBoxRow *row = list_box_row_from_widget(child);
	GtkWidget *row_widget = GTK_WIDGET(row);
	if (!gtk_widget_get_parent(row_widget))
		gtk_widget_set_parent(row_widget, GTK_WIDGET(box));
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

void gtk_list_box_insert(GtkListBox *box, GtkWidget *child, int position)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (position < 0) {
		gtk_list_box_append(box, child);
		return;
	}
	listbox_insert_at(box, child, position);
}

void gtk_list_box_remove(GtkListBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) != GTK_WIDGET(box))
		return;
	GtkListBox *box_priv = GTK_LIST_BOX(box);
	if (list_priv(box_priv)->cursor_row == GTK_LIST_BOX_ROW(child))
		list_priv(box_priv)->cursor_row = NULL;
	gboolean was_selected = GTK_IS_LIST_BOX_ROW(child) &&
				row_priv(GTK_LIST_BOX_ROW(child))->selected;
	if (GTK_IS_LIST_BOX_ROW(child))
		row_set_selected_internal(GTK_LIST_BOX_ROW(child), FALSE);
	gtk_widget_unparent(child);
	if (was_selected) {
		GtkListBoxRow *selected = gtk_list_box_get_selected_row(box);
		list_emit_row_selected(box, selected);
	}
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

void gtk_list_box_remove_all(GtkListBox *box)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	gtk_list_box_unselect_all(box);
	while (1) {
		GtkWidget *first = NULL;
		for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
			if (GTK_IS_LIST_BOX_ROW(l->data)) {
				first = l->data;
				break;
			}
		}
		if (!first)
			break;
		gtk_widget_unparent(first);
	}
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

GtkListBoxRow *gtk_list_box_get_row_at_index(GtkListBox *box, int index_)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), NULL);
	if (index_ < 0)
		return NULL;
	int index = 0;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		if (!GTK_IS_LIST_BOX_ROW(l->data))
			continue;
		if (index == index_)
			return GTK_LIST_BOX_ROW(l->data);
		index++;
	}
	return NULL;
}

GtkListBoxRow *gtk_list_box_get_row_at_y(GtkListBox *box, int y)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), NULL);
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		GtkWidget *child = l->data;
		if (!GTK_IS_LIST_BOX_ROW(child) || !gtk_widget_should_layout(child))
			continue;
		GtkAllocation alloc;
		gtk_widget_get_allocation(child, &alloc);
		if (y >= alloc.y && y < alloc.y + alloc.height)
			return GTK_LIST_BOX_ROW(child);
	}
	return NULL;
}

void gtk_list_box_set_selection_mode(GtkListBox *box, GtkSelectionMode mode)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	GtkListBoxPrivate *priv = list_priv(box);
	if (priv->selection_mode == mode)
		return;
	priv->selection_mode = mode;
	if (mode == GTK_SELECTION_NONE) {
		gtk_list_box_unselect_all(box);
	} else if (mode != GTK_SELECTION_MULTIPLE) {
		/* Keep at most the first selected row. */
		GtkListBoxRow *keep = NULL;
		for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
			GtkWidget *child = l->data;
			if (!GTK_IS_LIST_BOX_ROW(child) || !row_priv(GTK_LIST_BOX_ROW(child))->selected)
				continue;
			if (!keep)
				keep = GTK_LIST_BOX_ROW(child);
			else
				row_set_selected_internal(GTK_LIST_BOX_ROW(child), FALSE);
		}
	}
	g_object_notify_by_pspec(G_OBJECT(box), list_props[PROP_LIST_SELECTION_MODE]);
}

GtkSelectionMode gtk_list_box_get_selection_mode(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), GTK_SELECTION_SINGLE);
	return list_priv(box)->selection_mode;
}

void gtk_list_box_set_activate_on_single_click(GtkListBox *box, gboolean single)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	GtkListBoxPrivate *priv = list_priv(box);
	gboolean v = single != FALSE;
	if (priv->activate_on_single_click == v)
		return;
	priv->activate_on_single_click = v;
	g_object_notify_by_pspec(G_OBJECT(box),
				 list_props[PROP_LIST_ACTIVATE_ON_SINGLE_CLICK]);
}

gboolean gtk_list_box_get_activate_on_single_click(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), TRUE);
	return list_priv(box)->activate_on_single_click;
}

void gtk_list_box_set_show_separators(GtkListBox *box, gboolean show_separators)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	GtkListBoxPrivate *priv = list_priv(box);
	gboolean v = show_separators != FALSE;
	if (priv->show_separators == v)
		return;
	priv->show_separators = v;
	g_object_notify_by_pspec(G_OBJECT(box), list_props[PROP_LIST_SHOW_SEPARATORS]);
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

gboolean gtk_list_box_get_show_separators(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), FALSE);
	return list_priv(box)->show_separators;
}

static void list_box_unbind_model(GtkListBox *box)
{
	GtkListBoxPrivate *priv = list_priv(box);
	if (priv->bound_model) {
		if (priv->bound_handler)
			g_signal_handler_disconnect(priv->bound_model, priv->bound_handler);
		priv->bound_handler = 0;
		g_clear_object(&priv->bound_model);
	}
	if (priv->create_data_free) {
		priv->create_data_free(priv->create_data);
	}
	priv->create_data_free = NULL;
	priv->create_data = NULL;
	priv->create_func = NULL;
}

static void list_box_bind_create_row(GtkListBox *box, gpointer item, int position)
{
	GtkListBoxPrivate *priv = list_priv(box);
	if (!priv->create_func)
		return;
	GtkWidget *widget = priv->create_func(item, priv->create_data);
	if (!widget)
		return;
	GtkListBoxRow *row = list_box_row_from_widget(widget);
	if (!row)
		return;
	if (position < 0)
		gtk_list_box_append(box, GTK_WIDGET(row));
	else
		gtk_list_box_insert(box, GTK_WIDGET(row), position);
}

static void list_box_model_items_changed(GListModel *model, guint position, guint removed,
					 guint added, gpointer data)
{
	GtkListBox *box = GTK_LIST_BOX(data);
	GtkListBoxPrivate *priv = list_priv(box);
	if (priv->binding_model)
		return;
	for (guint i = 0; i < removed; i++) {
		GtkListBoxRow *row = gtk_list_box_get_row_at_index(box, (int)position);
		if (!row)
			break;
		gtk_list_box_remove(box, GTK_WIDGET(row));
	}
	guint base = position;
	for (guint i = 0; i < added; i++) {
		gpointer item = g_list_model_get_item(model, base + i);
		if (!item)
			continue;
		list_box_bind_create_row(box, item, (int)(base + i));
		if (G_IS_OBJECT(item))
			g_object_unref(item);
	}
}

void gtk_list_box_bind_model(GtkListBox *box, GListModel *model,
			     GtkListBoxCreateWidgetFunc create_widget_func, gpointer user_data,
			     GDestroyNotify user_data_free_func)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	GtkListBoxPrivate *priv = list_priv(box);
	list_box_unbind_model(box);
	gtk_list_box_remove_all(box);
	if (!model || !create_widget_func) {
		return;
	}
	priv->bound_model = g_object_ref(model);
	priv->create_func = create_widget_func;
	priv->create_data = user_data;
	priv->create_data_free = user_data_free_func;
	priv->binding_model = TRUE;
	guint n = g_list_model_get_n_items(model);
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(model, i);
		if (!item)
			continue;
		list_box_bind_create_row(box, item, (int)i);
		if (G_IS_OBJECT(item))
			g_object_unref(item);
	}
	priv->bound_handler = g_signal_connect(model, "items-changed",
					       G_CALLBACK(list_box_model_items_changed), box);
	priv->binding_model = FALSE;
}

static void gtk_list_box_dispose(GObject *object)
{
	GtkListBox *box = GTK_LIST_BOX(object);
	list_box_unbind_model(box);
	g_clear_object(&list_priv(box)->adjustment);
	G_OBJECT_CLASS(gtk_list_box_parent_class)->dispose(object);
}

/* ------------------------------------------------------------------ */
/* GObject plumbing                                                    */
/* ------------------------------------------------------------------ */

static void gtk_list_box_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	GtkListBox *box = GTK_LIST_BOX(object);
	GtkListBoxPrivate *priv = list_priv(box);
	switch (prop_id) {
	case PROP_LIST_SELECTION_MODE:
		gtk_list_box_set_selection_mode(box, (GtkSelectionMode)g_value_get_int(value));
		break;
	case PROP_LIST_ACTIVATE_ON_SINGLE_CLICK:
		gtk_list_box_set_activate_on_single_click(box, g_value_get_boolean(value));
		break;
	case PROP_LIST_SHOW_SEPARATORS:
		gtk_list_box_set_show_separators(box, g_value_get_boolean(value));
		break;
	case PROP_LIST_TAB_BEHAVIOR:
		priv->tab_behavior = g_value_get_int(value);
		break;
	default:
		G_OBJECT_CLASS(gtk_list_box_parent_class)->set_property(object, prop_id, value,
									 pspec);
		break;
	}
}

static void gtk_list_box_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	GtkListBox *box = GTK_LIST_BOX(object);
	GtkListBoxPrivate *priv = list_priv(box);
	switch (prop_id) {
	case PROP_LIST_SELECTION_MODE:
		g_value_set_int(value, (int)priv->selection_mode);
		break;
	case PROP_LIST_ACTIVATE_ON_SINGLE_CLICK:
		g_value_set_boolean(value, priv->activate_on_single_click);
		break;
	case PROP_LIST_SHOW_SEPARATORS:
		g_value_set_boolean(value, priv->show_separators);
		break;
	case PROP_LIST_TAB_BEHAVIOR:
		g_value_set_int(value, priv->tab_behavior);
		break;
	default:
		G_OBJECT_CLASS(gtk_list_box_parent_class)->get_property(object, prop_id, value,
									 pspec);
		break;
	}
}

static void gtk_list_box_class_init(GtkListBoxClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_list_box_set_property;
	object_class->get_property = gtk_list_box_get_property;
	object_class->dispose = gtk_list_box_dispose;
	widget_class->measure = gtk_list_box_measure;
	widget_class->size_allocate = gtk_list_box_size_allocate;
	widget_class->snapshot = gtk_list_box_snapshot;
	gtk_widget_class_set_css_name(widget_class, "list");

	list_props[PROP_LIST_SELECTION_MODE] =
		g_param_spec_int("selection-mode", "Selection mode", "Selection mode",
				 GTK_SELECTION_NONE, GTK_SELECTION_MULTIPLE,
				 GTK_SELECTION_SINGLE, G_PARAM_READWRITE);
	list_props[PROP_LIST_ACTIVATE_ON_SINGLE_CLICK] =
		g_param_spec_boolean("activate-on-single-click", "Activate on single click",
				     "Activate rows on single click", TRUE, G_PARAM_READWRITE);
	list_props[PROP_LIST_SHOW_SEPARATORS] =
		g_param_spec_boolean("show-separators", "Show separators",
				     "Show separators between rows", FALSE, G_PARAM_READWRITE);
	list_props[PROP_LIST_TAB_BEHAVIOR] =
		g_param_spec_int("tab-behavior", "Tab behavior", "Tab behavior", 0, 1, 0,
				 G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_LIST_PROPS, list_props);

	list_signals[SIG_LIST_ROW_ACTIVATED] =
		g_signal_new("row-activated", GTK_TYPE_LIST_BOX, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 1, GTK_TYPE_LIST_BOX_ROW);
	list_signals[SIG_LIST_ROW_SELECTED] =
		g_signal_new("row-selected", GTK_TYPE_LIST_BOX, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 1, GTK_TYPE_LIST_BOX_ROW);
}

static void listbox_focus_enter(GtkEventControllerFocus *controller, gpointer data)
{
	(void)controller;
	GtkListBox *box = GTK_LIST_BOX(data);
	list_priv(box)->focused = TRUE;
	listbox_update_focus_visual(box);
}

static void listbox_focus_leave(GtkEventControllerFocus *controller, gpointer data)
{
	(void)controller;
	GtkListBox *box = GTK_LIST_BOX(data);
	list_priv(box)->focused = FALSE;
	listbox_update_focus_visual(box);
}

static void gtk_list_box_init(GtkListBox *self)
{
	GtkListBoxPrivate *priv = list_priv(self);
	priv->selection_mode = GTK_SELECTION_SINGLE;
	priv->activate_on_single_click = TRUE;
	priv->show_separators = FALSE;
	priv->tab_behavior = 0;
	priv->cursor_row = NULL;
	priv->bound_model = NULL;
	priv->bound_handler = 0;
	priv->create_func = NULL;
	priv->create_data = NULL;
	priv->create_data_free = NULL;
	priv->binding_model = FALSE;
	priv->adjustment = gtk_adjustment_new(0, 0, 1, 1, 10, 0);
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_list_box_key_handler, NULL);
	GtkEventController *focus = gtk_event_controller_focus_new();
	g_signal_connect(focus, "enter", G_CALLBACK(listbox_focus_enter), self);
	g_signal_connect(focus, "leave", G_CALLBACK(listbox_focus_leave), self);
	gtk_widget_add_controller(GTK_WIDGET(self), focus);
}

GtkWidget *gtk_list_box_new(void)
{
	return g_object_new(GTK_TYPE_LIST_BOX, NULL);
}

GtkAdjustment *gtk_list_box_get_adjustment(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), NULL);
	GtkListBoxPrivate *priv = list_priv(box);
	if (!priv->adjustment)
		priv->adjustment = gtk_adjustment_new(0, 0, 1, 1, 10, 0);
	return priv->adjustment;
}

void gtk_list_box_set_adjustment(GtkListBox *box, GtkAdjustment *adjustment)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	GtkListBoxPrivate *priv = list_priv(box);
	if (priv->adjustment == adjustment)
		return;
	if (priv->adjustment)
		g_object_unref(priv->adjustment);
	priv->adjustment = adjustment ? g_object_ref(adjustment) : NULL;
}
