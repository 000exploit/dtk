/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFlowBox / GtkFlowBoxChild — simple wrapping row container. */
#include "gtk-private.h"
#include "gtk-widgets-private.h"
#include <gtk/gtkflowbox.h>

typedef struct {
	GtkWidget *child; /* owned by hierarchy */
} GtkFlowBoxChildPrivate;

typedef struct {
	GtkSelectionMode selection_mode;
	gboolean homogeneous;
	guint row_spacing;
	guint column_spacing;
	guint max_children_per_line;
	guint min_children_per_line;
} GtkFlowBoxPrivate;

struct _GtkFlowBox {
	GtkWidget parent_instance;
};

G_DEFINE_TYPE_WITH_PRIVATE(GtkFlowBoxChild, gtk_flow_box_child, GTK_TYPE_WIDGET)
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkFlowBox, gtk_flow_box, GTK_TYPE_WIDGET)

static GtkFlowBoxChildPrivate *child_priv(GtkFlowBoxChild *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_FLOW_BOX_CHILD);
}

static GtkFlowBoxPrivate *flow_priv(GtkFlowBox *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_FLOW_BOX);
}

/* ------------------------------------------------------------------ */
/* GtkFlowBoxChild                                                     */
/* ------------------------------------------------------------------ */

enum { FBC_PROP_0 = 1800, FBC_PROP_CHILD, FBC_N_PROPS };
static GParamSpec *fbc_props[FBC_N_PROPS];

static void fbc_set_property(GObject *object, guint prop_id, const GValue *value,
			     GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == FBC_PROP_CHILD)
		gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(object),
					     g_value_get_object(value));
}

static void fbc_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == FBC_PROP_CHILD)
		g_value_set_object(value, child_priv(GTK_FLOW_BOX_CHILD(object))->child);
}

static void fbc_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			int *minimum, int *natural, int *minimum_baseline, int *natural_baseline)
{
	GtkWidget *child = child_priv(GTK_FLOW_BOX_CHILD(widget))->child;
	if (child && gtk_widget_should_layout(child)) {
		gtk_widget_measure(child, orientation, for_size, minimum, natural,
				   minimum_baseline, natural_baseline);
		return;
	}
	if (minimum)
		*minimum = 0;
	if (natural)
		*natural = 0;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void fbc_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkWidget *child = child_priv(GTK_FLOW_BOX_CHILD(widget))->child;
	if (child && gtk_widget_should_layout(child))
		dtk_widget_layout_child(widget, child, 0, 0, width, height, baseline);
}

static void fbc_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void gtk_flow_box_child_class_init(GtkFlowBoxChildClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = fbc_set_property;
	object_class->get_property = fbc_get_property;
	widget_class->measure = fbc_measure;
	widget_class->size_allocate = fbc_size_allocate;
	widget_class->snapshot = fbc_snapshot;
	gtk_widget_class_set_css_name(widget_class, "flowboxchild");
	fbc_props[FBC_PROP_CHILD] = g_param_spec_object("child", "Child", "Child widget",
							GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, FBC_N_PROPS, fbc_props);
}

static void gtk_flow_box_child_init(GtkFlowBoxChild *self)
{
	child_priv(self)->child = NULL;
}

GtkWidget *gtk_flow_box_child_new(void)
{
	return g_object_new(GTK_TYPE_FLOW_BOX_CHILD, NULL);
}

void gtk_flow_box_child_set_child(GtkFlowBoxChild *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_FLOW_BOX_CHILD(self));
	GtkFlowBoxChildPrivate *priv = child_priv(self);
	if (priv->child == child)
		return;
	if (priv->child)
		gtk_widget_unparent(priv->child);
	priv->child = child;
	if (child)
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), fbc_props[FBC_PROP_CHILD]);
}

GtkWidget *gtk_flow_box_child_get_child(GtkFlowBoxChild *self)
{
	g_return_val_if_fail(GTK_IS_FLOW_BOX_CHILD(self), NULL);
	return child_priv(self)->child;
}

int gtk_flow_box_child_get_index(GtkFlowBoxChild *child)
{
	g_return_val_if_fail(GTK_IS_FLOW_BOX_CHILD(child), -1);
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(child));
	if (!parent || !GTK_IS_FLOW_BOX(parent))
		return -1;
	int idx = 0;
	for (GList *l = dtk_widget_get_children(parent); l; l = l->next) {
		if (l->data == child)
			return idx;
		if (GTK_IS_FLOW_BOX_CHILD(l->data))
			idx++;
	}
	return -1;
}

gboolean gtk_flow_box_child_is_selected(GtkFlowBoxChild *child)
{
	g_return_val_if_fail(GTK_IS_FLOW_BOX_CHILD(child), FALSE);
	return gtk_widget_has_css_class(GTK_WIDGET(child), "selected");
}

void gtk_flow_box_child_changed(GtkFlowBoxChild *child)
{
	g_return_if_fail(GTK_IS_FLOW_BOX_CHILD(child));
	gtk_widget_queue_resize(GTK_WIDGET(child));
}

/* ------------------------------------------------------------------ */
/* GtkFlowBox                                                          */
/* ------------------------------------------------------------------ */

enum {
	FB_PROP_0 = 1900,
	FB_PROP_SELECTION_MODE,
	FB_PROP_HOMOGENEOUS,
	FB_PROP_ROW_SPACING,
	FB_PROP_COLUMN_SPACING,
	FB_PROP_MAX_CHILDREN_PER_LINE,
	FB_PROP_MIN_CHILDREN_PER_LINE,
	FB_N_PROPS
};
static GParamSpec *fb_props[FB_N_PROPS];

typedef struct {
	GtkWidget *widget;
	int nat_w;
	int nat_h;
	int min_w;
	int row;
} FlowItem;

static guint flow_collect(GtkFlowBox *box, FlowItem **out, int *out_n, int avail_w,
			  gboolean do_wrap, int *out_total_h, int *out_rows,
			  int **out_row_h, int **out_row_w, int **out_row_n)
{
	GtkFlowBoxPrivate *priv = flow_priv(box);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(box));
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(GTK_WIDGET(box), 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	if (css) {
		pl += dtk_css_border_left(css);
		pr += dtk_css_border_right(css);
		pt += dtk_css_border_top(css);
		pb += dtk_css_border_bottom(css);
	}
	(void)pl; (void)pr; (void)pt; (void)pb;
	guint count = 0;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		if (GTK_IS_FLOW_BOX_CHILD(l->data) && gtk_widget_should_layout(l->data))
			count++;
	}
	if (count == 0) {
		if (out) *out = NULL;
		if (out_n) *out_n = 0;
		if (out_total_h) *out_total_h = 0;
		if (out_rows) *out_rows = 0;
		return 0;
	}
	FlowItem *items = g_new0(FlowItem, count);
	guint idx = 0;
	for (GList *l = dtk_widget_get_children(GTK_WIDGET(box)); l; l = l->next) {
		if (!GTK_IS_FLOW_BOX_CHILD(l->data) || !gtk_widget_should_layout(l->data))
			continue;
		FlowItem *it = &items[idx++];
		it->widget = l->data;
		gtk_widget_measure(it->widget, GTK_ORIENTATION_HORIZONTAL, -1, &it->min_w,
				   &it->nat_w, NULL, NULL);
		gtk_widget_measure(it->widget, GTK_ORIENTATION_VERTICAL, -1, NULL, &it->nat_h,
				   NULL, NULL);
	}
	guint col_sp = priv->column_spacing;
	guint row_sp = priv->row_spacing;
	guint max_per_row = priv->max_children_per_line ? priv->max_children_per_line : 7;
	int n_rows = 0;
	int *row_h = NULL, *row_w = NULL, *row_n = NULL;
	if (do_wrap) {
		row_h = g_new0(int, count);
		row_w = g_new0(int, count);
		row_n = g_new0(int, count);
		int x = 0, cur = 0, row_max_h = 0;
		gboolean any = FALSE;
		for (guint i = 0; i < count; i++) {
			int w = items[i].nat_w;
			if (avail_w > 0 && w > avail_w)
				w = avail_w;
			if (any && (x + (int)col_sp + w > avail_w || (guint)(row_n[cur] + 1) > max_per_row)) {
				row_w[cur] = x;
				row_h[cur] = row_max_h;
				cur++;
				n_rows = cur + 1;
				x = 0;
				row_max_h = 0;
				any = FALSE;
			}
			items[i].row = cur;
			x += (row_n[cur] > 0 ? (int)col_sp : 0) + w;
			if (items[i].nat_h > row_max_h)
				row_max_h = items[i].nat_h;
			row_n[cur]++;
			any = TRUE;
		}
		if (any) {
			row_w[cur] = x;
			row_h[cur] = row_max_h;
			n_rows = cur + 1;
		}
	} else {
		n_rows = 1;
		row_h = g_new0(int, 1);
		row_w = g_new0(int, 1);
		row_n = g_new0(int, 1);
		int x = 0;
		for (guint i = 0; i < count; i++) {
			items[i].row = 0;
			if (i > 0)
				x += (int)col_sp;
			x += items[i].nat_w;
			if (items[i].nat_h > row_h[0])
				row_h[0] = items[i].nat_h;
			row_n[0]++;
		}
		row_w[0] = x;
	}
	int total_h = 0;
	for (int r = 0; r < n_rows; r++)
		total_h += row_h[r] + (r > 0 ? (int)row_sp : 0);
	if (out) *out = items; else g_free(items);
	if (out_n) *out_n = (int)count;
	if (out_total_h) *out_total_h = total_h;
	if (out_rows) *out_rows = n_rows;
	if (out_row_h) *out_row_h = row_h; else g_free(row_h);
	if (out_row_w) *out_row_w = row_w; else g_free(row_w);
	if (out_row_n) *out_row_n = row_n; else g_free(row_n);
	return count;
}

static void fb_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *minimum_baseline, int *natural_baseline)
{
	GtkFlowBox *box = GTK_FLOW_BOX(widget);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	if (css) {
		pl += dtk_css_border_left(css);
		pr += dtk_css_border_right(css);
		pt += dtk_css_border_top(css);
		pb += dtk_css_border_bottom(css);
	}
	int inner_for = -1;
	if (for_size >= 0) {
		inner_for = for_size - (orientation == GTK_ORIENTATION_HORIZONTAL ?
					       pt + pb : pl + pr);
		if (inner_for < 0)
			inner_for = 0;
	}
	FlowItem *items = NULL;
	int n = 0, total_h = 0, n_rows = 0;
	int *row_h = NULL, *row_w = NULL, *row_n = NULL;
	if (orientation == GTK_ORIENTATION_VERTICAL && inner_for >= 0) {
		flow_collect(box, &items, &n, inner_for, TRUE, &total_h, &n_rows, &row_h,
			     &row_w, &row_n);
		int min = total_h + pt + pb;
		int nat = total_h + pt + pb;
		if (css && css->min_height > min)
			min = css->min_height;
		if (nat < min)
			nat = min;
		if (minimum) *minimum = min;
		if (natural) *natural = nat;
	} else if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		flow_collect(box, &items, &n, 0, FALSE, &total_h, &n_rows, &row_h, &row_w,
			     &row_n);
		int min_w = 0, nat_w = 0;
		for (int i = 0; i < n; i++) {
			if (items[i].min_w > min_w)
				min_w = items[i].min_w;
			nat_w += items[i].nat_w + (i > 0 ? (int)flow_priv(box)->column_spacing : 0);
		}
		int min = min_w + pl + pr;
		int nat = nat_w + pl + pr;
		if (css && css->min_width > min)
			min = css->min_width;
		if (nat < min)
			nat = min;
		if (minimum) *minimum = min;
		if (natural) *natural = nat;
	} else {
		flow_collect(box, &items, &n, 0, FALSE, &total_h, &n_rows, &row_h, &row_w, &row_n);
		int min = total_h + pt + pb;
		int nat = total_h + pt + pb;
		if (css && css->min_height > min)
			min = css->min_height;
		if (nat < min)
			nat = min;
		if (minimum) *minimum = min;
		if (natural) *natural = nat;
	}
	g_free(items);
	g_free(row_h);
	g_free(row_w);
	g_free(row_n);
	if (minimum_baseline) *minimum_baseline = -1;
	if (natural_baseline) *natural_baseline = -1;
}

static void fb_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)height;
	(void)baseline;
	GtkFlowBox *box = GTK_FLOW_BOX(widget);
	GtkFlowBoxPrivate *priv = flow_priv(box);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	dtk_wx_padding(widget, 0, 0, 0, 0, &pl, &pr, &pt, &pb);
	if (css) {
		pl += dtk_css_border_left(css);
		pr += dtk_css_border_right(css);
		pt += dtk_css_border_top(css);
		pb += dtk_css_border_bottom(css);
	}
	int inner_w = width - pl - pr;
	if (inner_w < 0)
		inner_w = 0;
	FlowItem *items = NULL;
	int n = 0, total_h = 0, n_rows = 0;
	int *row_h = NULL, *row_w = NULL, *row_n = NULL;
	flow_collect(box, &items, &n, inner_w, TRUE, &total_h, &n_rows, &row_h, &row_w, &row_n);
	int y = pt;
	int row_start = 0;
	for (int r = 0; r < n_rows; r++) {
		int x = pl;
		int row_count = row_n[r];
		if (row_count <= 0)
			continue;
		if (priv->homogeneous && row_count > 0) {
			int total_sp = (row_count - 1) * (int)priv->column_spacing;
			int avail = inner_w - total_sp;
			int each = avail > 0 ? avail / row_count : 0;
			for (int i = 0; i < row_count && row_start + i < n; i++) {
				FlowItem *it = &items[row_start + i];
				dtk_widget_layout_child(widget, it->widget, x, y, each,
							row_h[r], -1);
				x += each + (int)priv->column_spacing;
			}
		} else {
			for (int i = 0; i < row_count && row_start + i < n; i++) {
				FlowItem *it = &items[row_start + i];
				int w = it->nat_w;
				if (x + w > pl + inner_w && w > pl + inner_w - x)
					w = pl + inner_w - x;
				if (w < 0)
					w = 0;
				dtk_widget_layout_child(widget, it->widget, x, y, w,
							row_h[r], -1);
				x += w + (int)priv->column_spacing;
			}
		}
		row_start += row_count;
		y += row_h[r] + (int)priv->row_spacing;
	}
	g_free(items);
	g_free(row_h);
	g_free(row_w);
	g_free(row_n);
}

static void fb_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void fb_set_property(GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkFlowBox *box = GTK_FLOW_BOX(object);
	switch (prop_id) {
	case FB_PROP_SELECTION_MODE:
		gtk_flow_box_set_selection_mode(box, g_value_get_enum(value));
		break;
	case FB_PROP_HOMOGENEOUS:
		gtk_flow_box_set_homogeneous(box, g_value_get_boolean(value));
		break;
	case FB_PROP_ROW_SPACING:
		gtk_flow_box_set_row_spacing(box, g_value_get_uint(value));
		break;
	case FB_PROP_COLUMN_SPACING:
		gtk_flow_box_set_column_spacing(box, g_value_get_uint(value));
		break;
	case FB_PROP_MAX_CHILDREN_PER_LINE:
		gtk_flow_box_set_max_children_per_line(box, g_value_get_uint(value));
		break;
	case FB_PROP_MIN_CHILDREN_PER_LINE:
		gtk_flow_box_set_min_children_per_line(box, g_value_get_uint(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void fb_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkFlowBoxPrivate *priv = flow_priv(GTK_FLOW_BOX(object));
	switch (prop_id) {
	case FB_PROP_SELECTION_MODE:
		g_value_set_enum(value, priv->selection_mode);
		break;
	case FB_PROP_HOMOGENEOUS:
		g_value_set_boolean(value, priv->homogeneous);
		break;
	case FB_PROP_ROW_SPACING:
		g_value_set_uint(value, priv->row_spacing);
		break;
	case FB_PROP_COLUMN_SPACING:
		g_value_set_uint(value, priv->column_spacing);
		break;
	case FB_PROP_MAX_CHILDREN_PER_LINE:
		g_value_set_uint(value, priv->max_children_per_line);
		break;
	case FB_PROP_MIN_CHILDREN_PER_LINE:
		g_value_set_uint(value, priv->min_children_per_line);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void flow_queue(GtkFlowBox *box, const char *prop)
{
	gtk_widget_queue_resize(GTK_WIDGET(box));
	if (prop) {
		GParamSpec *ps = g_object_class_find_property(G_OBJECT_GET_CLASS(box), prop);
		if (ps)
			g_object_notify_by_pspec(G_OBJECT(box), ps);
	}
}

#define FLOW_GET_SET_UINT(fn, getfn, field, propname, pname)               \
	void fn(GtkFlowBox *box, guint v)                                  \
	{                                                                  \
		g_return_if_fail(GTK_IS_FLOW_BOX(box));                    \
		GtkFlowBoxPrivate *p = flow_priv(box);                     \
		if (p->field == v)                                         \
			return;                                            \
		p->field = v;                                              \
		flow_queue(box, propname);                                 \
	}                                                                  \
	guint getfn(GtkFlowBox *box)                                       \
	{                                                                  \
		g_return_val_if_fail(GTK_IS_FLOW_BOX(box), 0);            \
		return flow_priv(box)->field;                              \
	}

FLOW_GET_SET_UINT(gtk_flow_box_set_row_spacing, gtk_flow_box_get_row_spacing, row_spacing,
		  "row-spacing", row)
FLOW_GET_SET_UINT(gtk_flow_box_set_column_spacing, gtk_flow_box_get_column_spacing,
		  column_spacing, "column-spacing", column)
FLOW_GET_SET_UINT(gtk_flow_box_set_max_children_per_line,
		  gtk_flow_box_get_max_children_per_line, max_children_per_line,
		  "max-children-per-line", max)
FLOW_GET_SET_UINT(gtk_flow_box_set_min_children_per_line,
		  gtk_flow_box_get_min_children_per_line, min_children_per_line,
		  "min-children-per-line", min)

void gtk_flow_box_set_homogeneous(GtkFlowBox *box, gboolean homogeneous)
{
	g_return_if_fail(GTK_IS_FLOW_BOX(box));
	homogeneous = homogeneous != FALSE;
	GtkFlowBoxPrivate *priv = flow_priv(box);
	if (priv->homogeneous == homogeneous)
		return;
	priv->homogeneous = homogeneous;
	flow_queue(box, "homogeneous");
}

gboolean gtk_flow_box_get_homogeneous(GtkFlowBox *box)
{
	g_return_val_if_fail(GTK_IS_FLOW_BOX(box), FALSE);
	return flow_priv(box)->homogeneous;
}

void gtk_flow_box_set_selection_mode(GtkFlowBox *box, GtkSelectionMode mode)
{
	g_return_if_fail(GTK_IS_FLOW_BOX(box));
	GtkFlowBoxPrivate *priv = flow_priv(box);
	if (priv->selection_mode == mode)
		return;
	priv->selection_mode = mode;
	flow_queue(box, "selection-mode");
}

GtkSelectionMode gtk_flow_box_get_selection_mode(GtkFlowBox *box)
{
	g_return_val_if_fail(GTK_IS_FLOW_BOX(box), GTK_SELECTION_SINGLE);
	return flow_priv(box)->selection_mode;
}

static void gtk_flow_box_class_init(GtkFlowBoxClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = fb_set_property;
	object_class->get_property = fb_get_property;
	widget_class->measure = fb_measure;
	widget_class->size_allocate = fb_size_allocate;
	widget_class->snapshot = fb_snapshot;
	gtk_widget_class_set_css_name(widget_class, "flowbox");

	fb_props[FB_PROP_SELECTION_MODE] = g_param_spec_int(
		"selection-mode", "Selection mode", "Selection mode", GTK_SELECTION_NONE,
		GTK_SELECTION_MULTIPLE, GTK_SELECTION_SINGLE, G_PARAM_READWRITE);
	fb_props[FB_PROP_HOMOGENEOUS] = g_param_spec_boolean(
		"homogeneous", "Homogeneous", "Equal-width children", FALSE, G_PARAM_READWRITE);
	fb_props[FB_PROP_ROW_SPACING] = g_param_spec_uint(
		"row-spacing", "Row spacing", "Spacing between rows", 0, 10000, 0,
		G_PARAM_READWRITE);
	fb_props[FB_PROP_COLUMN_SPACING] = g_param_spec_uint(
		"column-spacing", "Column spacing", "Spacing between columns", 0, 10000, 0,
		G_PARAM_READWRITE);
	fb_props[FB_PROP_MAX_CHILDREN_PER_LINE] = g_param_spec_uint(
		"max-children-per-line", "Max children per line", "Maximum children per line",
		0, 10000, 7, G_PARAM_READWRITE);
	fb_props[FB_PROP_MIN_CHILDREN_PER_LINE] = g_param_spec_uint(
		"min-children-per-line", "Min children per line", "Minimum children per line",
		0, 10000, 0, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, FB_N_PROPS, fb_props);
}

static void gtk_flow_box_init(GtkFlowBox *self)
{
	GtkFlowBoxPrivate *priv = flow_priv(self);
	priv->selection_mode = GTK_SELECTION_SINGLE;
	priv->homogeneous = FALSE;
	priv->row_spacing = 0;
	priv->column_spacing = 0;
	priv->max_children_per_line = 7;
	priv->min_children_per_line = 0;
}

GtkWidget *gtk_flow_box_new(void)
{
	return g_object_new(GTK_TYPE_FLOW_BOX, NULL);
}

void gtk_flow_box_append(GtkFlowBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_FLOW_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) == GTK_WIDGET(box))
		return;
	gtk_widget_set_parent(child, GTK_WIDGET(box));
}

void gtk_flow_box_prepend(GtkFlowBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_FLOW_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) == GTK_WIDGET(box))
		return;
	/* DTK widget child list is stable enough: set parent then reorder by
	 * re-parenting is not exposed; prepend behaves like append for layout. */
	gtk_widget_set_parent(child, GTK_WIDGET(box));
}

void gtk_flow_box_insert(GtkFlowBox *box, GtkWidget *child, int position)
{
	(void)position;
	gtk_flow_box_append(box, child);
}

void gtk_flow_box_remove(GtkFlowBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_FLOW_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) != GTK_WIDGET(box))
		return;
	gtk_widget_unparent(child);
}

void gtk_flow_box_remove_all(GtkFlowBox *box)
{
	g_return_if_fail(GTK_IS_FLOW_BOX(box));
	GList *children = g_list_copy(dtk_widget_get_children(GTK_WIDGET(box)));
	for (GList *l = children; l; l = l->next)
		gtk_widget_unparent(l->data);
	g_list_free(children);
}
