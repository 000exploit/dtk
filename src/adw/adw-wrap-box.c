/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwWrapBox: a flow container that wraps children into lines.
 */
#include "adw-private.h"

#include <math.h>
#include <string.h>

struct _AdwWrapBox {
	GtkWidget parent_instance;
};

typedef struct {
	int child_spacing;
	AdwLengthUnit child_spacing_unit;
	AdwPackDirection pack_direction;
	float align;
	AdwJustifyMode justify;
	gboolean justify_last_line;
	int line_spacing;
	AdwLengthUnit line_spacing_unit;
	gboolean line_homogeneous;
	int natural_line_length;
	AdwLengthUnit natural_line_length_unit;
	gboolean wrap_reverse;
	AdwWrapPolicy wrap_policy;
	GtkOrientation orientation;
} AdwWrapBoxPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwWrapBox, adw_wrap_box, GTK_TYPE_WIDGET)

enum {
	WB_PROP_0 = 4800,
	WB_PROP_CHILD_SPACING,
	WB_PROP_CHILD_SPACING_UNIT,
	WB_PROP_PACK_DIRECTION,
	WB_PROP_ALIGN,
	WB_PROP_JUSTIFY,
	WB_PROP_JUSTIFY_LAST_LINE,
	WB_PROP_LINE_SPACING,
	WB_PROP_LINE_SPACING_UNIT,
	WB_PROP_LINE_HOMOGENEOUS,
	WB_PROP_NATURAL_LINE_LENGTH,
	WB_PROP_NATURAL_LINE_LENGTH_UNIT,
	WB_PROP_WRAP_REVERSE,
	WB_PROP_WRAP_POLICY,
	WB_PROP_ORIENTATION,
	N_WB_PROPS
};
static GParamSpec *wb_props[N_WB_PROPS];

static AdwWrapBoxPrivate *wb_priv(AdwWrapBox *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_WRAP_BOX);
}

static void adw_wrap_box_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	AdwWrapBox *self = ADW_WRAP_BOX(object);
	AdwWrapBoxPrivate *priv = wb_priv(self);
	(void)pspec;
	switch (prop_id) {
	case WB_PROP_CHILD_SPACING:
		g_value_set_int(value, priv->child_spacing);
		break;
	case WB_PROP_CHILD_SPACING_UNIT:
		g_value_set_int(value, (int)priv->child_spacing_unit);
		break;
	case WB_PROP_PACK_DIRECTION:
		g_value_set_int(value, (int)priv->pack_direction);
		break;
	case WB_PROP_ALIGN:
		g_value_set_float(value, priv->align);
		break;
	case WB_PROP_JUSTIFY:
		g_value_set_int(value, (int)priv->justify);
		break;
	case WB_PROP_JUSTIFY_LAST_LINE:
		g_value_set_boolean(value, priv->justify_last_line);
		break;
	case WB_PROP_LINE_SPACING:
		g_value_set_int(value, priv->line_spacing);
		break;
	case WB_PROP_LINE_SPACING_UNIT:
		g_value_set_int(value, (int)priv->line_spacing_unit);
		break;
	case WB_PROP_LINE_HOMOGENEOUS:
		g_value_set_boolean(value, priv->line_homogeneous);
		break;
	case WB_PROP_NATURAL_LINE_LENGTH:
		g_value_set_int(value, priv->natural_line_length);
		break;
	case WB_PROP_NATURAL_LINE_LENGTH_UNIT:
		g_value_set_int(value, (int)priv->natural_line_length_unit);
		break;
	case WB_PROP_WRAP_REVERSE:
		g_value_set_boolean(value, priv->wrap_reverse);
		break;
	case WB_PROP_WRAP_POLICY:
		g_value_set_int(value, (int)priv->wrap_policy);
		break;
	case WB_PROP_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_wrap_box_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	AdwWrapBox *self = ADW_WRAP_BOX(object);
	AdwWrapBoxPrivate *priv = wb_priv(self);
	(void)pspec;
	switch (prop_id) {
	case WB_PROP_CHILD_SPACING:
		adw_wrap_box_set_child_spacing(self, g_value_get_int(value));
		break;
	case WB_PROP_CHILD_SPACING_UNIT:
		adw_wrap_box_set_child_spacing_unit(self, g_value_get_int(value));
		break;
	case WB_PROP_PACK_DIRECTION:
		adw_wrap_box_set_pack_direction(self, g_value_get_int(value));
		break;
	case WB_PROP_ALIGN:
		adw_wrap_box_set_align(self, g_value_get_float(value));
		break;
	case WB_PROP_JUSTIFY:
		adw_wrap_box_set_justify(self, g_value_get_int(value));
		break;
	case WB_PROP_JUSTIFY_LAST_LINE:
		adw_wrap_box_set_justify_last_line(self, g_value_get_boolean(value));
		break;
	case WB_PROP_LINE_SPACING:
		adw_wrap_box_set_line_spacing(self, g_value_get_int(value));
		break;
	case WB_PROP_LINE_SPACING_UNIT:
		adw_wrap_box_set_line_spacing_unit(self, g_value_get_int(value));
		break;
	case WB_PROP_LINE_HOMOGENEOUS:
		adw_wrap_box_set_line_homogeneous(self, g_value_get_boolean(value));
		break;
	case WB_PROP_NATURAL_LINE_LENGTH:
		adw_wrap_box_set_natural_line_length(self, g_value_get_int(value));
		break;
	case WB_PROP_NATURAL_LINE_LENGTH_UNIT:
		adw_wrap_box_set_natural_line_length_unit(self, g_value_get_int(value));
		break;
	case WB_PROP_WRAP_REVERSE:
		adw_wrap_box_set_wrap_reverse(self, g_value_get_boolean(value));
		break;
	case WB_PROP_WRAP_POLICY:
		adw_wrap_box_set_wrap_policy(self, g_value_get_int(value));
		break;
	case WB_PROP_ORIENTATION: {
		GtkOrientation o = g_value_get_int(value) == GTK_ORIENTATION_VERTICAL ?
					   GTK_ORIENTATION_VERTICAL :
					   GTK_ORIENTATION_HORIZONTAL;
		if (priv->orientation != o) {
			priv->orientation = o;
			g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_ORIENTATION]);
			dtk_adw_queue_update(GTK_WIDGET(self));
		}
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

typedef struct {
	GtkWidget *widget;
	int min_main, nat_main;
	int min_cross, nat_cross;
	int x, y, w, h; /* in main/cross coordinates before mapping */
} WrapChild;

typedef struct {
	int start; /* index into children */
	int count;
	int thickness;
} WrapLine;

typedef struct {
	WrapChild *children;
	int n_children;
	WrapLine *lines;
	int n_lines;
	int total_cross;
} WrapLayout;

static void wrap_layout_clear(WrapLayout *layout)
{
	g_free(layout->children);
	g_free(layout->lines);
	memset(layout, 0, sizeof(*layout));
}

static int wrap_px(AdwWrapBox *self, AdwLengthUnit unit, int value)
{
	return dtk_adw_unit_to_px(unit, (double)value, GTK_WIDGET(self));
}

/* Build children and lines for a given main-axis available size.
 * If available_main < 0, the natural main size is computed first. */
static void wrap_layout_build(AdwWrapBox *self, int available_main,
			      gboolean natural_sizing, WrapLayout *layout)
{
	AdwWrapBoxPrivate *priv = wb_priv(self);
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(GTK_WIDGET(self));
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	GtkOrientation main_orient = horizontal ? GTK_ORIENTATION_HORIZONTAL :
						  GTK_ORIENTATION_VERTICAL;
	GtkOrientation cross_orient = horizontal ? GTK_ORIENTATION_VERTICAL :
						   GTK_ORIENTATION_HORIZONTAL;
	int n = 0;
	for (GList *l = wpriv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!gtk_widget_should_layout(child))
			continue;
		n++;
	}
	layout->n_children = n;
	layout->n_lines = 0;
	layout->total_cross = 0;
	if (n == 0)
		return;
	layout->children = g_new0(WrapChild, n);
	int idx = 0;
	for (GList *l = wpriv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!gtk_widget_should_layout(child))
			continue;
		WrapChild *wc = &layout->children[idx++];
		wc->widget = child;
		gtk_widget_measure(child, main_orient, -1, &wc->min_main, &wc->nat_main,
				   NULL, NULL);
		gtk_widget_measure(child, cross_orient, -1, &wc->min_cross, &wc->nat_cross,
				   NULL, NULL);
	}
	int child_spacing = wrap_px(self, priv->child_spacing_unit, priv->child_spacing);
	int line_spacing = wrap_px(self, priv->line_spacing_unit, priv->line_spacing);
	gboolean use_min = priv->wrap_policy == ADW_WRAP_MINIMUM;
	int natural_limit = -1;
	if (priv->natural_line_length >= 0)
		natural_limit = wrap_px(self, priv->natural_line_length_unit,
					 priv->natural_line_length);
	if (available_main < 0) {
		if (natural_limit >= 0) {
			available_main = natural_limit;
		} else {
			int total = 0;
			for (int i = 0; i < n; i++) {
				total += layout->children[i].nat_main;
				if (i > 0)
					total += child_spacing;
			}
			available_main = total;
		}
	}
	(void)natural_sizing;
	layout->lines = g_new0(WrapLine, n);
	int line_count = 0;
	int i = 0;
	while (i < n) {
		int start = i;
		int line_main = 0;
		int count = 0;
		while (i < n) {
			int item = use_min ? layout->children[i].min_main :
					     layout->children[i].nat_main;
			if (count > 0 && line_main + child_spacing + item > available_main)
				break;
			if (count > 0)
				line_main += child_spacing;
			line_main += item;
			count++;
			i++;
		}
		if (count == 0) {
			count = 1;
			i++;
		}
		WrapLine *line = &layout->lines[line_count++];
		line->start = start;
		line->count = count;
		int thickness = 0;
		for (int k = 0; k < count; k++) {
			WrapChild *wc = &layout->children[start + k];
			int th = wc->nat_cross;
			if (th < wc->min_cross)
				th = wc->min_cross;
			if (th > thickness)
				thickness = th;
		}
		if (thickness <= 0)
			thickness = 1;
		line->thickness = thickness;
	}
	if (priv->line_homogeneous) {
		int max_thickness = 0;
		for (int li = 0; li < line_count; li++)
			max_thickness = MAX(max_thickness, layout->lines[li].thickness);
		for (int li = 0; li < line_count; li++)
			layout->lines[li].thickness = max_thickness;
	}
	layout->n_lines = line_count;
	int total_cross = 0;
	for (int li = 0; li < line_count; li++) {
		total_cross += layout->lines[li].thickness;
		if (li > 0)
			total_cross += line_spacing;
	}
	layout->total_cross = total_cross;
}

static int wrap_natural_main(AdwWrapBox *self)
{
	AdwWrapBoxPrivate *priv = wb_priv(self);
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(GTK_WIDGET(self));
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	GtkOrientation main_orient = horizontal ? GTK_ORIENTATION_HORIZONTAL :
						  GTK_ORIENTATION_VERTICAL;
	int child_spacing = wrap_px(self, priv->child_spacing_unit, priv->child_spacing);
	int sum = 0;
	int count = 0;
	int max_min = 0;
	for (GList *l = wpriv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!gtk_widget_should_layout(child))
			continue;
		int mn = 0, nat = 0;
		gtk_widget_measure(child, main_orient, -1, &mn, &nat, NULL, NULL);
		sum += nat;
		max_min = MAX(max_min, mn);
		count++;
	}
	if (count > 1)
		sum += child_spacing * (count - 1);
	if (priv->natural_line_length >= 0) {
		int limit = wrap_px(self, priv->natural_line_length_unit,
				    priv->natural_line_length);
		if (limit >= 0)
			sum = limit;
	}
	return sum;
}

static void adw_wrap_box_measure(GtkWidget *widget, GtkOrientation orientation,
				 int for_size, int *minimum, int *natural,
				 int *minimum_baseline, int *natural_baseline)
{
	AdwWrapBox *self = ADW_WRAP_BOX(widget);
	AdwWrapBoxPrivate *priv = wb_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	GtkOrientation main_orient = horizontal ? GTK_ORIENTATION_HORIZONTAL :
						  GTK_ORIENTATION_VERTICAL;
	gboolean measuring_main = orientation == main_orient;
	int pad_main = horizontal ?
			       (orientation == GTK_ORIENTATION_HORIZONTAL ?
					css->padding_left + css->padding_right :
					css->padding_top + css->padding_bottom) :
			       (orientation == GTK_ORIENTATION_HORIZONTAL ?
					css->padding_left + css->padding_right :
					css->padding_top + css->padding_bottom);
	int pad_cross = horizontal ?
				(orientation == GTK_ORIENTATION_VERTICAL ?
					 css->padding_top + css->padding_bottom :
					 css->padding_left + css->padding_right) :
				(orientation == GTK_ORIENTATION_HORIZONTAL ?
					 css->padding_left + css->padding_right :
					 css->padding_top + css->padding_bottom);
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = 0, nat = 0;
	if (measuring_main) {
		GtkWidgetPrivate *wpriv = dtk_widget_get_priv(widget);
		int child_spacing = wrap_px(self, priv->child_spacing_unit,
					    priv->child_spacing);
		int sum_nat = 0;
		int max_min = 0;
		int count = 0;
		for (GList *l = wpriv->children; l; l = l->next) {
			GtkWidget *child = l->data;
			if (!gtk_widget_should_layout(child))
				continue;
			int cmn = 0, cnat = 0;
			gtk_widget_measure(child, main_orient, -1, &cmn, &cnat, NULL, NULL);
			sum_nat += cnat;
			max_min = MAX(max_min, cmn);
			count++;
		}
		if (count > 1)
			sum_nat += child_spacing * (count - 1);
		int nat_main = sum_nat;
		if (priv->natural_line_length >= 0) {
			int limit = wrap_px(self, priv->natural_line_length_unit,
					    priv->natural_line_length);
			if (limit >= 0)
				nat_main = limit;
		}
		min = max_min + pad_main;
		nat = nat_main + pad_main;
	} else {
		int avail = -1;
		if (for_size >= 0)
			avail = for_size - pad_main;
		if (avail < 0)
			avail = wrap_natural_main(self);
		WrapLayout layout;
		memset(&layout, 0, sizeof(layout));
		wrap_layout_build(self, avail, for_size < 0, &layout);
		int total_cross = layout.total_cross;
		wrap_layout_clear(&layout);
		min = total_cross + pad_cross;
		nat = total_cross + pad_cross;
	}
	if (min < floor)
		min = floor;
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

static void adw_wrap_box_size_allocate(GtkWidget *widget, int width, int height,
				       int baseline)
{
	(void)baseline;
	AdwWrapBox *self = ADW_WRAP_BOX(widget);
	AdwWrapBoxPrivate *priv = wb_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int avail_main = horizontal ? inner_w : inner_h;
	int avail_cross = horizontal ? inner_h : inner_w;
	WrapLayout layout;
	memset(&layout, 0, sizeof(layout));
	wrap_layout_build(self, avail_main, FALSE, &layout);
	if (layout.n_children == 0) {
		wrap_layout_clear(&layout);
		return;
	}
	int child_spacing = wrap_px(self, priv->child_spacing_unit, priv->child_spacing);
	int line_spacing = wrap_px(self, priv->line_spacing_unit, priv->line_spacing);
	gboolean use_min = priv->wrap_policy == ADW_WRAP_MINIMUM;
	int *line_tops = g_new0(int, layout.n_lines);
	int line_cursor = 0;
	for (int li = 0; li < layout.n_lines; li++) {
		line_tops[li] = line_cursor;
		line_cursor += layout.lines[li].thickness;
		if (li < layout.n_lines - 1)
			line_cursor += line_spacing;
	}
	for (int li = 0; li < layout.n_lines; li++) {
		WrapLine *line = &layout.lines[li];
		int thickness = line->thickness;
		int cross_cursor = priv->wrap_reverse ?
					   avail_cross - line_tops[li] - thickness :
					   line_tops[li];
		if (cross_cursor < 0)
			cross_cursor = 0;
		/* Collect child widths / gaps for this line. */
		int *widths = g_new0(int, line->count);
		int sum_widths = 0;
		for (int k = 0; k < line->count; k++) {
			WrapChild *wc = &layout.children[line->start + k];
			int w = use_min ? wc->min_main : wc->nat_main;
			if (w < 0)
				w = 0;
			if (line->count == 1 && w > avail_main)
				w = avail_main;
			widths[k] = w;
			sum_widths += w;
		}
		int total_gap = line->count > 1 ? child_spacing * (line->count - 1) : 0;
		int free_main = avail_main - sum_widths - total_gap;
		gboolean is_last = li == layout.n_lines - 1;
		gboolean justify_line = priv->justify != ADW_JUSTIFY_NONE &&
					(!is_last || priv->justify_last_line);
		int gap = child_spacing;
		int offset = 0;
		if (justify_line) {
			if (priv->justify == ADW_JUSTIFY_FILL) {
				if (free_main > 0) {
					if (line->count == 1) {
						widths[0] += free_main;
					} else {
						int extra = free_main / line->count;
						int rem = free_main % line->count;
						for (int k = 0; k < line->count; k++)
							widths[k] += extra + (k < rem ? 1 : 0);
					}
				}
			} else if (priv->justify == ADW_JUSTIFY_SPREAD) {
				if (line->count == 1) {
					if (free_main > 0)
						widths[0] += free_main;
				} else if (free_main > 0) {
					gap = child_spacing + free_main / (line->count - 1);
				}
			}
		} else if (free_main > 0) {
			offset = (int)llround((double)free_main * (double)priv->align);
		}
		gboolean reverse_pack = priv->pack_direction == ADW_PACK_END_TO_START;
		int cursor = 0;
		for (int kk = 0; kk < line->count; kk++) {
			int k = reverse_pack ? line->count - 1 - kk : kk;
			WrapChild *wc = &layout.children[line->start + k];
			int main_pos = offset + cursor;
			int main_size = widths[k];
			int cross_size;
			GtkAlign cross_align = horizontal ? gtk_widget_get_valign(wc->widget) :
							    gtk_widget_get_halign(wc->widget);
			if (cross_align == GTK_ALIGN_START || cross_align == GTK_ALIGN_CENTER ||
			    cross_align == GTK_ALIGN_END) {
				cross_size = wc->nat_cross;
				if (cross_size > thickness)
					cross_size = thickness;
			} else {
				cross_size = thickness;
			}
			int cross_pos = cross_cursor;
			if (cross_align == GTK_ALIGN_CENTER)
				cross_pos += (thickness - cross_size) / 2;
			else if (cross_align == GTK_ALIGN_END)
				cross_pos += thickness - cross_size;
			int x, y, w, h;
			if (horizontal) {
				x = inner_x + main_pos;
				y = inner_y + cross_pos;
				w = main_size;
				h = cross_size;
			} else {
				x = inner_x + cross_pos;
				y = inner_y + main_pos;
				w = cross_size;
				h = main_size;
			}
			dtk_widget_layout_child(widget, wc->widget, x, y, w, h, -1);
			cursor += main_size + gap;
		}
		g_free(widths);
	}
	g_free(line_tops);
	wrap_layout_clear(&layout);
}

static void adw_wrap_box_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_wrap_box_class_init(AdwWrapBoxClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_wrap_box_get_property;
	object_class->set_property = adw_wrap_box_set_property;
	widget_class->measure = adw_wrap_box_measure;
	widget_class->size_allocate = adw_wrap_box_size_allocate;
	widget_class->snapshot = adw_wrap_box_snapshot;
	gtk_widget_class_set_css_name(widget_class, "wrapbox");

	wb_props[WB_PROP_CHILD_SPACING] =
		g_param_spec_int("child-spacing", "Child spacing", "Child spacing", 0, 100000,
				 0, G_PARAM_READWRITE);
	wb_props[WB_PROP_CHILD_SPACING_UNIT] =
		g_param_spec_int("child-spacing-unit", "Child spacing unit",
				 "Child spacing unit", ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP,
				 ADW_LENGTH_UNIT_PX, G_PARAM_READWRITE);
	wb_props[WB_PROP_PACK_DIRECTION] =
		g_param_spec_int("pack-direction", "Pack direction", "Pack direction",
				 ADW_PACK_START_TO_END, ADW_PACK_END_TO_START,
				 ADW_PACK_START_TO_END, G_PARAM_READWRITE);
	wb_props[WB_PROP_ALIGN] =
		g_param_spec_float("align", "Align", "Line alignment", 0.0f, 1.0f, 0.0f,
				   G_PARAM_READWRITE);
	wb_props[WB_PROP_JUSTIFY] =
		g_param_spec_int("justify", "Justify", "Justify mode", ADW_JUSTIFY_NONE,
				 ADW_JUSTIFY_SPREAD, ADW_JUSTIFY_NONE, G_PARAM_READWRITE);
	wb_props[WB_PROP_JUSTIFY_LAST_LINE] =
		g_param_spec_boolean("justify-last-line", "Justify last line",
				     "Justify last line", FALSE, G_PARAM_READWRITE);
	wb_props[WB_PROP_LINE_SPACING] =
		g_param_spec_int("line-spacing", "Line spacing", "Line spacing", 0, 100000, 0,
				 G_PARAM_READWRITE);
	wb_props[WB_PROP_LINE_SPACING_UNIT] =
		g_param_spec_int("line-spacing-unit", "Line spacing unit",
				 "Line spacing unit", ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP,
				 ADW_LENGTH_UNIT_PX, G_PARAM_READWRITE);
	wb_props[WB_PROP_LINE_HOMOGENEOUS] =
		g_param_spec_boolean("line-homogeneous", "Line homogeneous",
				     "Line homogeneous", FALSE, G_PARAM_READWRITE);
	wb_props[WB_PROP_NATURAL_LINE_LENGTH] =
		g_param_spec_int("natural-line-length", "Natural line length",
				 "Natural line length", -1, 1000000, -1, G_PARAM_READWRITE);
	wb_props[WB_PROP_NATURAL_LINE_LENGTH_UNIT] =
		g_param_spec_int("natural-line-length-unit", "Natural line length unit",
				 "Natural line length unit", ADW_LENGTH_UNIT_PX,
				 ADW_LENGTH_UNIT_SP, ADW_LENGTH_UNIT_PX, G_PARAM_READWRITE);
	wb_props[WB_PROP_WRAP_REVERSE] =
		g_param_spec_boolean("wrap-reverse", "Wrap reverse", "Wrap reverse", FALSE,
				     G_PARAM_READWRITE);
	wb_props[WB_PROP_WRAP_POLICY] =
		g_param_spec_int("wrap-policy", "Wrap policy", "Wrap policy", ADW_WRAP_MINIMUM,
				 ADW_WRAP_NATURAL, ADW_WRAP_NATURAL, G_PARAM_READWRITE);
	wb_props[WB_PROP_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_WB_PROPS, wb_props);
}

static void adw_wrap_box_init(AdwWrapBox *self)
{
	AdwWrapBoxPrivate *priv = wb_priv(self);
	priv->child_spacing = 0;
	priv->child_spacing_unit = ADW_LENGTH_UNIT_PX;
	priv->pack_direction = ADW_PACK_START_TO_END;
	priv->align = 0.0f;
	priv->justify = ADW_JUSTIFY_NONE;
	priv->justify_last_line = FALSE;
	priv->line_spacing = 0;
	priv->line_spacing_unit = ADW_LENGTH_UNIT_PX;
	priv->line_homogeneous = FALSE;
	priv->natural_line_length = -1;
	priv->natural_line_length_unit = ADW_LENGTH_UNIT_PX;
	priv->wrap_reverse = FALSE;
	priv->wrap_policy = ADW_WRAP_NATURAL;
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
}

GtkWidget *adw_wrap_box_new(void)
{
	return g_object_new(ADW_TYPE_WRAP_BOX, NULL);
}

#define WB_INT_PROP_ACCESSORS(fn, field, minval) \
	int adw_wrap_box_get_##fn(AdwWrapBox *self) \
	{ \
		g_return_val_if_fail(ADW_IS_WRAP_BOX(self), 0); \
		return wb_priv(self)->field; \
	} \
	void adw_wrap_box_set_##fn(AdwWrapBox *self, int value) \
	{ \
		g_return_if_fail(ADW_IS_WRAP_BOX(self)); \
		AdwWrapBoxPrivate *priv = wb_priv(self); \
		if (value < (minval)) \
			value = (minval); \
		if (priv->field == value) \
			return; \
		priv->field = value; \
		g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_##field]); \
		dtk_adw_queue_update(GTK_WIDGET(self)); \
	}

/* Setters/getters for integer properties. */
#define WB_SIMPLE_INT(fn, field, prop, minval) \
	int adw_wrap_box_get_##fn(AdwWrapBox *self) \
	{ \
		g_return_val_if_fail(ADW_IS_WRAP_BOX(self), 0); \
		return wb_priv(self)->field; \
	} \
	void adw_wrap_box_set_##fn(AdwWrapBox *self, int value) \
	{ \
		g_return_if_fail(ADW_IS_WRAP_BOX(self)); \
		AdwWrapBoxPrivate *priv = wb_priv(self); \
		if (value < (minval)) \
			value = (minval); \
		if (priv->field == value) \
			return; \
		priv->field = value; \
		g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_##prop]); \
		dtk_adw_queue_update(GTK_WIDGET(self)); \
	}

WB_SIMPLE_INT(child_spacing, child_spacing, CHILD_SPACING, 0)
WB_SIMPLE_INT(line_spacing, line_spacing, LINE_SPACING, 0)
WB_SIMPLE_INT(natural_line_length, natural_line_length, NATURAL_LINE_LENGTH, -1)

#define WB_ENUM_ACCESSORS(fn, type, field, prop, low, high) \
	type adw_wrap_box_get_##fn(AdwWrapBox *self) \
	{ \
		g_return_val_if_fail(ADW_IS_WRAP_BOX(self), (type)(low)); \
		return wb_priv(self)->field; \
	} \
	void adw_wrap_box_set_##fn(AdwWrapBox *self, type value) \
	{ \
		g_return_if_fail(ADW_IS_WRAP_BOX(self)); \
		AdwWrapBoxPrivate *priv = wb_priv(self); \
		if ((int)value < (low) || (int)value > (high)) \
			return; \
		if (priv->field == value) \
			return; \
		priv->field = value; \
		g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_##prop]); \
		dtk_adw_queue_update(GTK_WIDGET(self)); \
	}

WB_ENUM_ACCESSORS(child_spacing_unit, AdwLengthUnit, child_spacing_unit,
		  CHILD_SPACING_UNIT, ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP)
WB_ENUM_ACCESSORS(line_spacing_unit, AdwLengthUnit, line_spacing_unit,
		  LINE_SPACING_UNIT, ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP)
WB_ENUM_ACCESSORS(natural_line_length_unit, AdwLengthUnit, natural_line_length_unit,
		  NATURAL_LINE_LENGTH_UNIT, ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP)
WB_ENUM_ACCESSORS(pack_direction, AdwPackDirection, pack_direction, PACK_DIRECTION,
		  ADW_PACK_START_TO_END, ADW_PACK_END_TO_START)
WB_ENUM_ACCESSORS(justify, AdwJustifyMode, justify, JUSTIFY, ADW_JUSTIFY_NONE,
		  ADW_JUSTIFY_SPREAD)
WB_ENUM_ACCESSORS(wrap_policy, AdwWrapPolicy, wrap_policy, WRAP_POLICY,
		  ADW_WRAP_MINIMUM, ADW_WRAP_NATURAL)

float adw_wrap_box_get_align(AdwWrapBox *self)
{
	g_return_val_if_fail(ADW_IS_WRAP_BOX(self), 0.0f);
	return wb_priv(self)->align;
}

void adw_wrap_box_set_align(AdwWrapBox *self, float align)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	if (align < 0.0f)
		align = 0.0f;
	if (align > 1.0f)
		align = 1.0f;
	AdwWrapBoxPrivate *priv = wb_priv(self);
	if (priv->align == align)
		return;
	priv->align = align;
	g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_ALIGN]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_wrap_box_get_justify_last_line(AdwWrapBox *self)
{
	g_return_val_if_fail(ADW_IS_WRAP_BOX(self), FALSE);
	return wb_priv(self)->justify_last_line;
}

void adw_wrap_box_set_justify_last_line(AdwWrapBox *self, gboolean justify_last_line)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	AdwWrapBoxPrivate *priv = wb_priv(self);
	justify_last_line = justify_last_line != FALSE;
	if (priv->justify_last_line == justify_last_line)
		return;
	priv->justify_last_line = justify_last_line;
	g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_JUSTIFY_LAST_LINE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_wrap_box_get_line_homogeneous(AdwWrapBox *self)
{
	g_return_val_if_fail(ADW_IS_WRAP_BOX(self), FALSE);
	return wb_priv(self)->line_homogeneous;
}

void adw_wrap_box_set_line_homogeneous(AdwWrapBox *self, gboolean homogeneous)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	AdwWrapBoxPrivate *priv = wb_priv(self);
	homogeneous = homogeneous != FALSE;
	if (priv->line_homogeneous == homogeneous)
		return;
	priv->line_homogeneous = homogeneous;
	g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_LINE_HOMOGENEOUS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_wrap_box_get_wrap_reverse(AdwWrapBox *self)
{
	g_return_val_if_fail(ADW_IS_WRAP_BOX(self), FALSE);
	return wb_priv(self)->wrap_reverse;
}

void adw_wrap_box_set_wrap_reverse(AdwWrapBox *self, gboolean wrap_reverse)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	AdwWrapBoxPrivate *priv = wb_priv(self);
	wrap_reverse = wrap_reverse != FALSE;
	if (priv->wrap_reverse == wrap_reverse)
		return;
	priv->wrap_reverse = wrap_reverse;
	g_object_notify_by_pspec(G_OBJECT(self), wb_props[WB_PROP_WRAP_REVERSE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_wrap_box_insert_child_after(AdwWrapBox *self, GtkWidget *child, GtkWidget *sibling)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	g_return_if_fail(!sibling || GTK_IS_WIDGET(sibling));
	if (sibling && gtk_widget_get_parent(sibling) != GTK_WIDGET(self)) {
		g_warning("adw_wrap_box_insert_child_after: sibling is not a child");
		return;
	}
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && parent != GTK_WIDGET(self)) {
		g_warning("adw_wrap_box_insert_child_after: child already has a parent");
		return;
	}
	gtk_widget_insert_after(child, GTK_WIDGET(self), sibling);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_wrap_box_reorder_child_after(AdwWrapBox *self, GtkWidget *child, GtkWidget *sibling)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	g_return_if_fail(!sibling || GTK_IS_WIDGET(sibling));
	if (gtk_widget_get_parent(child) != GTK_WIDGET(self))
		return;
	if (sibling && gtk_widget_get_parent(sibling) != GTK_WIDGET(self))
		return;
	gtk_widget_insert_after(child, GTK_WIDGET(self), sibling);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_wrap_box_append(AdwWrapBox *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && parent != GTK_WIDGET(self)) {
		g_warning("adw_wrap_box_append: child already has a parent");
		return;
	}
	if (!parent)
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	else
		gtk_widget_insert_before(child, GTK_WIDGET(self), NULL);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_wrap_box_prepend(AdwWrapBox *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && parent != GTK_WIDGET(self)) {
		g_warning("adw_wrap_box_prepend: child already has a parent");
		return;
	}
	if (!parent)
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	gtk_widget_insert_after(child, GTK_WIDGET(self), NULL); /* prepends */
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_wrap_box_remove(AdwWrapBox *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) == GTK_WIDGET(self)) {
		gtk_widget_unparent(child);
		dtk_adw_queue_update(GTK_WIDGET(self));
	}
}

void adw_wrap_box_remove_all(AdwWrapBox *self)
{
	g_return_if_fail(ADW_IS_WRAP_BOX(self));
	GtkWidget *child;
	while ((child = gtk_widget_get_first_child(GTK_WIDGET(self))) != NULL)
		gtk_widget_unparent(child);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
