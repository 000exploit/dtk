/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkBox — linear layout container.
 *
 * Layout is implemented directly in measure/size_allocate: spacing between
 * visible children, homogeneous equal shares, expand distribution along the
 * main axis and halign/valign on the cross axis. Margins are applied when
 * allocating each child.
 */
#include "gtk-private.h"

G_DEFINE_TYPE_WITH_CODE(GtkBox, gtk_box, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkBox)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ORIENTABLE, NULL))


typedef enum {
	PROP_BOX_0 = 200,
	PROP_BOX_ORIENTATION,
	PROP_BOX_SPACING,
	PROP_BOX_HOMOGENEOUS,
} BoxProp;

static GParamSpec *box_props[PROP_BOX_HOMOGENEOUS + 1];

static void gtk_box_set_property(GObject *object, guint prop_id, const GValue *value,
				 GParamSpec *pspec)
{
	GtkBox *box = GTK_BOX(object);
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	switch (prop_id) {
	case PROP_BOX_ORIENTATION:
		priv->orientation = g_value_get_int(value) == GTK_ORIENTATION_HORIZONTAL ?
					    GTK_ORIENTATION_HORIZONTAL :
					    GTK_ORIENTATION_VERTICAL;
		break;
	case PROP_BOX_SPACING:
		priv->spacing = g_value_get_int(value);
		break;
	case PROP_BOX_HOMOGENEOUS:
		priv->homogeneous = g_value_get_boolean(value);
		break;
	default:
		G_OBJECT_CLASS(gtk_box_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_box_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	GtkBox *box = GTK_BOX(object);
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	switch (prop_id) {
	case PROP_BOX_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	case PROP_BOX_SPACING:
		g_value_set_int(value, priv->spacing);
		break;
	case PROP_BOX_HOMOGENEOUS:
		g_value_set_boolean(value, priv->homogeneous);
		break;
	default:
		G_OBJECT_CLASS(gtk_box_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

static guint count_visible_children(GtkBox *box)
{
	GtkWidgetPrivate *widget_priv = dtk_widget_get_priv(GTK_WIDGET(box));
	guint n = 0;
	for (GList *l = widget_priv->children; l; l = l->next) {
		if (gtk_widget_should_layout(l->data))
			n++;
	}
	return n;
}

/* Cross-axis height-for-width for horizontal boxes: distribute the available
 * width among visible children the same way allocation does, then measure
 * each child's height at that width.  Passing the full box width to every
 * child underestimates wrapped labels when siblings consume horizontal space. */
static void box_measure_cross_horizontal(GtkWidget *widget, GtkBox *box, int for_size,
					 int *minimum, int *natural)
{
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(widget);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_h = css->padding_left + css->padding_right +
		    dtk_css_border_left(css) + dtk_css_border_right(css);
	int avail_w = for_size - pad_h;
	if (avail_w < 0)
		avail_w = 0;
	guint n = count_visible_children(box);
	int min = 0, nat = 0, floor = css->min_height;
	if (n > 0) {
		GtkWidget **childs = g_new0(GtkWidget *, n);
		int *mins = g_new0(int, n);
		int *nats = g_new0(int, n);
		int *widths = g_new0(int, n);
		guint idx = 0;
		int sum_min = 0, sum_nat = 0;
		for (GList *l = wpriv->children; l; l = l->next) {
			GtkWidget *child = l->data;
			if (!gtk_widget_should_layout(child))
				continue;
			childs[idx] = child;
			gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, -1, &mins[idx],
					   &nats[idx], NULL, NULL);
			sum_min += mins[idx];
			sum_nat += nats[idx];
			idx++;
		}
		int spacing = priv->spacing + css->border_spacing_x;
		int spacing_total = spacing * ((int)n - 1);
		int avail = avail_w - spacing_total;
		if (avail < 0)
			avail = 0;
		if (priv->homogeneous) {
			int share = avail / (int)n;
			int rem = avail % (int)n;
			for (guint i = 0; i < n; i++)
				widths[i] = share + ((int)i < rem ? 1 : 0);
		} else if (sum_nat > avail) {
			if (sum_min >= avail) {
				int remaining = avail;
				for (guint i = 0; i < n; i++) {
					int s = mins[i] < remaining ? mins[i] : remaining;
					if (s < 0)
						s = 0;
					widths[i] = s;
					remaining -= s;
				}
			} else {
				int remaining = avail - sum_min;
				int deficit = sum_nat - sum_min;
				int used = 0;
				for (guint i = 0; i < n; i++) {
					int extra = deficit > 0 ?
							    ((nats[i] - mins[i]) * remaining) /
								    deficit : 0;
					widths[i] = mins[i] + extra;
					used += extra;
				}
				int slack = remaining - used;
				for (guint i = 0; i < n && slack > 0; i++)
					widths[i]++, slack--;
			}
		} else {
			int extra = avail - sum_nat;
			guint expand_count = 0;
			for (guint i = 0; i < n; i++)
				if (dtk_widget_compute_expand(childs[i],
							      GTK_ORIENTATION_HORIZONTAL))
					expand_count++;
			for (guint i = 0; i < n; i++) {
				widths[i] = nats[i];
				if (expand_count > 0 && extra > 0 &&
				    dtk_widget_compute_expand(childs[i],
							      GTK_ORIENTATION_HORIZONTAL))
					widths[i] += extra / (int)expand_count;
			}
			int rem = expand_count > 0 ? extra % (int)expand_count : 0;
			for (guint i = 0; i < n && rem > 0; i++) {
				if (dtk_widget_compute_expand(childs[i],
							      GTK_ORIENTATION_HORIZONTAL)) {
					widths[i]++;
					rem--;
				}
			}
		}
		for (guint i = 0; i < n; i++) {
			int cmin = 0, cnat = 0;
			gtk_widget_measure(childs[i], GTK_ORIENTATION_VERTICAL, widths[i],
					   &cmin, &cnat, NULL, NULL);
			if (cmin > min)
				min = cmin;
			if (cnat > nat)
				nat = cnat;
		}
		g_free(childs);
		g_free(mins);
		g_free(nats);
		g_free(widths);
	}
	int pad_v = css->padding_top + css->padding_bottom +
		    dtk_css_border_top(css) + dtk_css_border_bottom(css);
	min += pad_v;
	nat += pad_v;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
}

static void gtk_box_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			    int *minimum, int *natural, int *minimum_baseline,
			    int *natural_baseline)
{
	GtkBox *box = GTK_BOX(widget);
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(widget);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	gboolean main_axis = orientation == priv->orientation;
	if (!main_axis && for_size >= 0 &&
	    priv->orientation == GTK_ORIENTATION_HORIZONTAL) {
		box_measure_cross_horizontal(widget, box, for_size, minimum, natural);
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
		return;
	}
	guint n = 0;
	int sum_min = 0, sum_nat = 0, max_min = 0, max_nat = 0;
	int child_for = -1;
	if (for_size >= 0) {
		int opp_pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
				      css->padding_top + css->padding_bottom +
					      dtk_css_border_top(css) +
					      dtk_css_border_bottom(css) :
				      css->padding_left + css->padding_right +
					      dtk_css_border_left(css) +
					      dtk_css_border_right(css);
		child_for = for_size - opp_pad;
		if (child_for < 0)
			child_for = 0;
	}
	for (GList *l = wpriv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!gtk_widget_should_layout(child))
			continue;
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, orientation, child_for, &cmin, &cnat, NULL, NULL);
		n++;
		sum_min += cmin;
		sum_nat += cnat;
		if (cmin > max_min)
			max_min = cmin;
		if (cnat > max_nat)
			max_nat = cnat;
	}
	int min = 0, nat = 0;
	if (n > 0) {
		if (!main_axis) {
			/* Cross axis: the box is as thick as its thickest child. */
			min = max_min;
			nat = max_nat;
		} else if (priv->homogeneous) {
			min = max_min * (int)n;
			nat = max_nat * (int)n;
		} else {
			min = sum_min;
			nat = sum_nat;
		}
		if (main_axis) {
			int spacing = priv->spacing +
				      (priv->orientation == GTK_ORIENTATION_HORIZONTAL ?
					       css->border_spacing_x : css->border_spacing_y);
			min += spacing * ((int)n - 1);
			nat += spacing * ((int)n - 1);
		}
	}
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = css->padding_left + css->padding_right +
		      dtk_css_border_left(css) + dtk_css_border_right(css);
		floor_size = css->min_width;
	} else {
		pad = css->padding_top + css->padding_bottom +
		      dtk_css_border_top(css) + dtk_css_border_bottom(css);
		floor_size = css->min_height;
	}
	min += pad;
	nat += pad;
	if (min < floor_size)
		min = floor_size;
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

typedef struct {
	GtkWidget *child;
	int min_main;
	int nat_main;
	int main_size;
	int nat_cross;
} BoxItem;

static void box_measure_child(GtkBox *box, GtkWidget *child, GtkOrientation orientation,
			      int for_size, int *min, int *nat)
{
	(void)box;
	gtk_widget_measure(child, orientation, for_size, min, nat, NULL, NULL);
}

static void gtk_box_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkBox *box = GTK_BOX(widget);
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(widget);
	gboolean horizontal = priv->orientation == GTK_ORIENTATION_HORIZONTAL;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_l = css->padding_left + dtk_css_border_left(css);
	int pad_r = css->padding_right + dtk_css_border_right(css);
	int pad_t = css->padding_top + dtk_css_border_top(css);
	int pad_b = css->padding_bottom + dtk_css_border_bottom(css);
	int inner_w = width - pad_l - pad_r;
	int inner_h = height - pad_t - pad_b;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	guint n = count_visible_children(box);
	if (n == 0)
		return;
	BoxItem *items = g_new0(BoxItem, n);
	guint idx = 0;
	int sum_min = 0, sum_nat = 0;
	for (GList *l = wpriv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!gtk_widget_should_layout(child))
			continue;
		BoxItem *it = &items[idx++];
		it->child = child;
		int main_for = horizontal ? inner_h : inner_w;
		int cross_for = horizontal ? inner_w : inner_h;
		box_measure_child(box, child, priv->orientation, main_for,
				  &it->min_main, &it->nat_main);
		box_measure_child(box, child,
				  horizontal ? GTK_ORIENTATION_VERTICAL :
					       GTK_ORIENTATION_HORIZONTAL,
				  cross_for, NULL, &it->nat_cross);
		sum_min += it->min_main;
		sum_nat += it->nat_main;
	}

	int main_size = horizontal ? inner_w : inner_h;
	int cross_size = horizontal ? inner_h : inner_w;
	int spacing = priv->spacing +
		      (horizontal ? css->border_spacing_x : css->border_spacing_y);
	int spacing_total = spacing * ((int)n - 1);
	int avail = main_size - spacing_total;
	if (avail < 0)
		avail = 0;

	if (priv->homogeneous) {
		int share = avail / (int)n;
		int rem = avail % (int)n;
		/* Homogeneous boxes give every child an equal share of the
		 * available main-axis space. */
		for (guint i = 0; i < n; i++)
			items[i].main_size = share + ((int)i < rem ? 1 : 0);
	} else {
		for (guint i = 0; i < n; i++)
			items[i].main_size = items[i].nat_main;
		if (sum_nat > avail) {
			if (sum_min >= avail) {
				int remaining = avail;
				for (guint i = 0; i < n; i++) {
					int s = items[i].min_main < remaining ? items[i].min_main :
										remaining;
					if (s < 0)
						s = 0;
					items[i].main_size = s;
					remaining -= s;
				}
			} else {
				int remaining = avail - sum_min;
				int total_deficit = sum_nat - sum_min;
				int used = 0;
				for (guint i = 0; i < n; i++) {
					int deficit = items[i].nat_main - items[i].min_main;
					int extra = total_deficit > 0 ?
						    (deficit * remaining) / total_deficit : 0;
					items[i].main_size = items[i].min_main + extra;
					used += extra;
				}
				int slack = remaining - used;
				for (guint i = 0; i < n && slack > 0; i++)
					items[i].main_size += 1, slack--;
			}
		} else if (sum_nat < avail) {
			int extra = avail - sum_nat;
			guint expand_count = 0;
			for (guint i = 0; i < n; i++) {
				if (dtk_widget_compute_expand(items[i].child, priv->orientation))
					expand_count++;
			}
			if (expand_count > 0) {
				int share = extra / (int)expand_count;
				int rem = extra % (int)expand_count;
				for (guint i = 0; i < n; i++) {
					if (!dtk_widget_compute_expand(items[i].child,
								       priv->orientation))
						continue;
					items[i].main_size += share;
					if (rem > 0) {
						items[i].main_size += 1;
						rem--;
					}
				}
			}
		}
	}

	/* Re-measure each child's cross-axis natural size at its actual main
	 * allocation (height-for-width for horizontal boxes). */
	for (guint i = 0; i < n; i++) {
		items[i].nat_cross = 0;
		box_measure_child(box, items[i].child,
				  horizontal ? GTK_ORIENTATION_VERTICAL :
					       GTK_ORIENTATION_HORIZONTAL,
				  items[i].main_size, NULL, &items[i].nat_cross);
	}
	int cursor = 0;
	for (guint i = 0; i < n; i++) {
		GtkWidget *child = items[i].child;
		GtkAlign align = horizontal ? gtk_widget_get_valign(child) :
					      gtk_widget_get_halign(child);
		int child_cross = cross_size;
		int cross_pos = 0;
		if (align != GTK_ALIGN_FILL) {
			child_cross = items[i].nat_cross;
			if (child_cross > cross_size)
				child_cross = cross_size;
			if (child_cross < 0)
				child_cross = 0;
			if (align == GTK_ALIGN_CENTER)
				cross_pos = (cross_size - child_cross) / 2;
			else if (align == GTK_ALIGN_END)
				cross_pos = cross_size - child_cross;
		}
		int main_pos = cursor;
		int main_alloc = items[i].main_size;
		GtkAlign main_align = horizontal ? gtk_widget_get_halign(child) :
						  gtk_widget_get_valign(child);
		if (main_align == GTK_ALIGN_CENTER || main_align == GTK_ALIGN_START ||
		    main_align == GTK_ALIGN_END) {
			int child_main = items[i].nat_main;
			if (child_main > main_alloc)
				child_main = main_alloc;
			if (child_main < 0)
				child_main = 0;
			if (main_align == GTK_ALIGN_CENTER)
				main_pos += (main_alloc - child_main) / 2;
			else if (main_align == GTK_ALIGN_END)
				main_pos += main_alloc - child_main;
			main_alloc = child_main;
		}
		int cell_x, cell_y, cell_w, cell_h;
		if (horizontal) {
			cell_x = pad_l + main_pos;
			cell_y = pad_t + cross_pos;
			cell_w = main_alloc;
			cell_h = child_cross;
		} else {
			cell_x = pad_l + cross_pos;
			cell_y = pad_t + main_pos;
			cell_w = child_cross;
			cell_h = main_alloc;
		}
		dtk_widget_layout_child(widget, child, cell_x, cell_y, cell_w, cell_h, -1);
		cursor += items[i].main_size + spacing;
	}
	g_free(items);
}

static void gtk_box_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void gtk_box_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkWidgetPrivate *wpriv = dtk_widget_get_priv(widget);
	for (GList *l = wpriv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!gtk_widget_should_layout(child))
			continue;
		if (dtk_widget_compute_expand(child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void gtk_box_class_init(GtkBoxClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_box_set_property;
	object_class->get_property = gtk_box_get_property;
	widget_class->measure = gtk_box_measure;
	widget_class->size_allocate = gtk_box_size_allocate;
	widget_class->snapshot = gtk_box_snapshot;
	widget_class->compute_expand = gtk_box_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "box");

	box_props[PROP_BOX_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	box_props[PROP_BOX_SPACING] = g_param_spec_int("spacing", "Spacing", "Spacing", 0, 100000,
						       0, G_PARAM_READWRITE);
	box_props[PROP_BOX_HOMOGENEOUS] = g_param_spec_boolean("homogeneous", "Homogeneous",
							       "Homogeneous", FALSE,
							       G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, G_N_ELEMENTS(box_props), box_props);
}

static void gtk_box_init(GtkBox *self)
{
	GtkBoxPrivate *priv = dtk_box_get_priv(self);
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
	priv->spacing = 0;
	priv->homogeneous = FALSE;
}

GtkWidget *gtk_box_new(GtkOrientation orientation, int spacing)
{
	if (orientation != GTK_ORIENTATION_HORIZONTAL)
		orientation = GTK_ORIENTATION_VERTICAL;
	return g_object_new(GTK_TYPE_BOX, "orientation", (int)orientation, "spacing", spacing,
			    NULL);
}

void gtk_box_append(GtkBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) == GTK_WIDGET(box))
		return;
	gtk_widget_set_parent(child, GTK_WIDGET(box));
}

void gtk_box_prepend(GtkBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && parent != GTK_WIDGET(box)) {
		g_warning("gtk_box_prepend: widget already has a different parent");
		return;
	}
	if (!parent) {
		gtk_widget_set_parent(child, GTK_WIDGET(box));
	}
	GtkWidgetPrivate *pp = dtk_widget_get_priv(GTK_WIDGET(box));
	pp->children = g_list_remove(pp->children, child);
	pp->children = g_list_prepend(pp->children, child);
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}

void gtk_box_remove(GtkBox *box, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) != GTK_WIDGET(box))
		return;
	gtk_widget_unparent(child);
}

void gtk_box_set_spacing(GtkBox *box, int spacing)
{
	g_return_if_fail(GTK_IS_BOX(box));
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	if (priv->spacing == spacing)
		return;
	priv->spacing = spacing;
	gtk_widget_queue_resize(GTK_WIDGET(box));
}

int gtk_box_get_spacing(GtkBox *box)
{
	g_return_val_if_fail(GTK_IS_BOX(box), 0);
	return dtk_box_get_priv(box)->spacing;
}

void gtk_box_set_homogeneous(GtkBox *box, gboolean homogeneous)
{
	g_return_if_fail(GTK_IS_BOX(box));
	GtkBoxPrivate *priv = dtk_box_get_priv(box);
	if (priv->homogeneous == (homogeneous != FALSE))
		return;
	priv->homogeneous = homogeneous != FALSE;
	gtk_widget_queue_resize(GTK_WIDGET(box));
}

gboolean gtk_box_get_homogeneous(GtkBox *box)
{
	g_return_val_if_fail(GTK_IS_BOX(box), FALSE);
	return dtk_box_get_priv(box)->homogeneous;
}

void gtk_box_insert_child_after(GtkBox *box, GtkWidget *child, GtkWidget *sibling)
{
	g_return_if_fail(GTK_IS_BOX(box));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child) && gtk_widget_get_parent(child) != GTK_WIDGET(box)) {
		g_warning("gtk_box_insert_child_after: widget already has a different parent");
		return;
	}
	if (!gtk_widget_get_parent(child))
		gtk_widget_set_parent(child, GTK_WIDGET(box));
	GtkWidgetPrivate *pp = dtk_widget_get_priv(GTK_WIDGET(box));
	pp->children = g_list_remove(pp->children, child);
	if (!sibling) {
		pp->children = g_list_append(pp->children, child);
	} else {
		GList *link = g_list_find(pp->children, sibling);
		if (link)
			pp->children = g_list_insert_before(pp->children, link->next, child);
		else
			pp->children = g_list_append(pp->children, child);
	}
	gtk_widget_queue_resize(GTK_WIDGET(box));
	gtk_widget_queue_draw(GTK_WIDGET(box));
}
