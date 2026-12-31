/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkCenterBox — start/center/end layout container.
 *
 * Measurement and distribution follow GTK's GtkCenterLayout rules: the
 * aligned size is min0+min1+min2 / nat1+2*max(nat0,nat2), the opposite
 * orientation distributes along the main axis and measures the children at
 * those sizes, and allocation centers the middle child while pushing it in
 * from the start/end children when space is tight or expanding.
 */
#include "gtk-private.h"

#include <string.h>

typedef struct {
	GtkWidget *start_widget;
	GtkWidget *center_widget;
	GtkWidget *end_widget;
	GtkBaselinePosition baseline_position;
	gboolean shrink_center_last;
	GtkOrientation orientation;
} GtkCenterBoxPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkCenterBox, gtk_center_box, GTK_TYPE_WIDGET)

static GParamSpec *center_props[7];

enum {
	CPROP_0 = 0,
	CPROP_START_WIDGET,
	CPROP_CENTER_WIDGET,
	CPROP_END_WIDGET,
	CPROP_BASELINE_POSITION,
	CPROP_SHRINK_CENTER_LAST,
	CPROP_ORIENTATION,
	N_CENTER_PROPS
};

static GtkCenterBoxPrivate *center_priv(GtkCenterBox *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_CENTER_BOX);
}

static int clamp_int(int v, int lo, int hi)
{
	if (v < lo)
		v = lo;
	if (v > hi)
		v = hi;
	return v;
}

static GtkWidget *center_child(const GtkCenterBoxPrivate *priv, int i)
{
	switch (i) {
	case 0:
		return priv->start_widget;
	case 1:
		return priv->center_widget;
	default:
		return priv->end_widget;
	}
}

static void center_distribute(GtkCenterBox *self, int for_size, int size, int sizes[3])
{
	GtkCenterBoxPrivate *priv = center_priv(self);
	GtkWidget *children[3] = { priv->start_widget, priv->center_widget,
				   priv->end_widget };
	int mins[3] = { 0, 0, 0 }, nats[3] = { 0, 0, 0 };
	int center_size = 0, start_size = 0, end_size = 0;
	gboolean center_expand = FALSE, start_expand = FALSE, end_expand = FALSE;

	for (int i = 0; i < 3; i++) {
		if (children[i])
			gtk_widget_measure(children[i], priv->orientation, for_size, &mins[i],
					   &nats[i], NULL, NULL);
	}
	if (priv->center_widget) {
		int avail = size - (mins[0] + mins[2]);
		int natural_size;
		if (priv->shrink_center_last)
			natural_size = nats[1];
		else
			natural_size = clamp_int(size - (nats[0] + nats[2]), mins[1], nats[1]);
		center_size = clamp_int(avail, mins[1], natural_size);
		center_expand =
			dtk_widget_compute_expand(priv->center_widget, priv->orientation);
	}
	if (priv->start_widget) {
		int avail = size - (center_size + mins[2]);
		start_size = clamp_int(avail, mins[0], nats[0]);
		start_expand = dtk_widget_compute_expand(priv->start_widget, priv->orientation);
	}
	if (priv->end_widget) {
		int avail = size - (center_size + mins[0]);
		end_size = clamp_int(avail, mins[2], nats[2]);
		end_expand = dtk_widget_compute_expand(priv->end_widget, priv->orientation);
	}
	if (priv->center_widget) {
		int center_pos = (size / 2) - (center_size / 2);
		if (start_size > 0 && start_size > center_pos) {
			center_pos = start_size;
		} else if (end_size > 0 && size - end_size < center_pos + center_size) {
			center_pos = size - center_size - end_size;
		} else if (center_expand) {
			center_size = size - 2 * (start_size > end_size ? start_size : end_size);
			if (center_size < 0)
				center_size = 0;
			center_pos = (size / 2) - (center_size / 2);
		}
		if (start_expand)
			start_size = center_pos;
		if (end_expand)
			end_size = size - (center_pos + center_size);
		if (start_size < 0)
			start_size = 0;
		if (end_size < 0)
			end_size = 0;
	} else {
		int avail = size - (start_size + end_size);
		if (avail < 0)
			avail = 0;
		if (start_expand && end_expand) {
			start_size += avail / 2;
			end_size += avail / 2;
		} else if (start_expand) {
			start_size += avail;
		} else if (end_expand) {
			end_size += avail;
		}
	}
	sizes[0] = start_size;
	sizes[1] = center_size;
	sizes[2] = end_size;
}

static void gtk_center_box_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				   int *minimum, int *natural, int *minimum_baseline,
				   int *natural_baseline)
{
	GtkCenterBox *self = GTK_CENTER_BOX(widget);
	GtkCenterBoxPrivate *priv = center_priv(self);
	int min = 0, nat = 0;
	if (priv->orientation == orientation) {
		int mins[3] = { 0, 0, 0 }, nats[3] = { 0, 0, 0 };
		for (int i = 0; i < 3; i++) {
			GtkWidget *child = center_child(priv, i);
			if (child)
				gtk_widget_measure(child, orientation, for_size, &mins[i],
						   &nats[i], NULL, NULL);
		}
		min = mins[0] + mins[1] + mins[2];
		nat = nats[1] + 2 * (nats[0] > nats[2] ? nats[0] : nats[2]);
	} else {
		int sizes[3] = { 0, 0, 0 };
		if (for_size >= 0)
			center_distribute(self, -1, for_size, sizes);
		for (int i = 0; i < 3; i++) {
			GtkWidget *child = center_child(priv, i);
			if (!child)
				continue;
			int cmin = 0, cnat = 0;
			gtk_widget_measure(child, orientation,
					   for_size >= 0 ? sizes[i] : -1, &cmin, &cnat, NULL,
					   NULL);
			if (cmin > min)
				min = cmin;
			if (cnat > nat)
				nat = cnat;
		}
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = css->padding_left + css->padding_right;
		floor_size = css->min_width;
	} else {
		pad = css->padding_top + css->padding_bottom;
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

static void gtk_center_box_size_allocate(GtkWidget *widget, int width, int height,
					 int baseline)
{
	(void)baseline;
	GtkCenterBox *self = GTK_CENTER_BOX(widget);
	GtkCenterBoxPrivate *priv = center_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	GtkWidget *children[3] = { priv->start_widget, priv->center_widget,
				   priv->end_widget };
	int sizes[3] = { 0, 0, 0 };
	if (priv->orientation == GTK_ORIENTATION_HORIZONTAL)
		center_distribute(self, inner_h, inner_w, sizes);
	else
		center_distribute(self, inner_w, inner_h, sizes);
	int pos[3];
	int main_size = priv->orientation == GTK_ORIENTATION_HORIZONTAL ? inner_w : inner_h;
	pos[0] = 0;
	pos[1] = (main_size / 2) - (sizes[1] / 2);
	pos[2] = main_size - sizes[2];
	if (children[1]) {
		if (sizes[0] > 0 && sizes[0] > pos[1])
			pos[1] = sizes[0];
		else if (sizes[2] > 0 && main_size - sizes[2] < pos[1] + sizes[1])
			pos[1] = main_size - sizes[1] - sizes[2];
		if (pos[1] < 0)
			pos[1] = 0;
	}
	for (int i = 0; i < 3; i++) {
		if (!children[i] || !gtk_widget_should_layout(children[i]))
			continue;
		if (priv->orientation == GTK_ORIENTATION_HORIZONTAL) {
			dtk_widget_layout_child(widget, children[i], inner_x + pos[i], inner_y,
						sizes[i], inner_h, -1);
		} else {
			dtk_widget_layout_child(widget, children[i], inner_x, inner_y + pos[i],
						inner_w, sizes[i], -1);
		}
	}
}

static void gtk_center_box_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkCenterBox *self = GTK_CENTER_BOX(widget);
	GtkCenterBoxPrivate *priv = center_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->start_widget)
		gtk_widget_snapshot_child(widget, priv->start_widget, snapshot);
	if (priv->center_widget)
		gtk_widget_snapshot_child(widget, priv->center_widget, snapshot);
	if (priv->end_widget)
		gtk_widget_snapshot_child(widget, priv->end_widget, snapshot);
}

static void gtk_center_box_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkCenterBox *self = GTK_CENTER_BOX(widget);
	GtkCenterBoxPrivate *priv = center_priv(self);
	GtkWidget *children[3] = { priv->start_widget, priv->center_widget,
				   priv->end_widget };
	for (int i = 0; i < 3; i++) {
		if (!children[i])
			continue;
		if (dtk_widget_compute_expand(children[i], GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(children[i], GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void center_set_widget(GtkCenterBox *self, int slot, GtkWidget *child, guint prop_id)
{
	GtkCenterBoxPrivate *priv = center_priv(self);
	GtkWidget **slot_ptr;
	if (slot == 0)
		slot_ptr = &priv->start_widget;
	else if (slot == 1)
		slot_ptr = &priv->center_widget;
	else
		slot_ptr = &priv->end_widget;
	if (*slot_ptr == child)
		return;
	if (child && gtk_widget_get_parent(child) != NULL &&
	    gtk_widget_get_parent(child) != GTK_WIDGET(self)) {
		g_warning("gtk_center_box: child already has a different parent");
		return;
	}
	if (*slot_ptr) {
		GtkWidget *old = *slot_ptr;
		*slot_ptr = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) == NULL)
			gtk_widget_set_parent(child, GTK_WIDGET(self));
		*slot_ptr = child;
	}
	g_object_notify_by_pspec(G_OBJECT(self), center_props[prop_id]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

void gtk_center_box_set_start_widget(GtkCenterBox *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_CENTER_BOX(self));
	center_set_widget(self, 0, child, CPROP_START_WIDGET);
}

void gtk_center_box_set_center_widget(GtkCenterBox *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_CENTER_BOX(self));
	center_set_widget(self, 1, child, CPROP_CENTER_WIDGET);
}

void gtk_center_box_set_end_widget(GtkCenterBox *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_CENTER_BOX(self));
	center_set_widget(self, 2, child, CPROP_END_WIDGET);
}

GtkWidget *gtk_center_box_get_start_widget(GtkCenterBox *self)
{
	g_return_val_if_fail(GTK_IS_CENTER_BOX(self), NULL);
	return center_priv(self)->start_widget;
}

GtkWidget *gtk_center_box_get_center_widget(GtkCenterBox *self)
{
	g_return_val_if_fail(GTK_IS_CENTER_BOX(self), NULL);
	return center_priv(self)->center_widget;
}

GtkWidget *gtk_center_box_get_end_widget(GtkCenterBox *self)
{
	g_return_val_if_fail(GTK_IS_CENTER_BOX(self), NULL);
	return center_priv(self)->end_widget;
}

void gtk_center_box_set_baseline_position(GtkCenterBox *self, GtkBaselinePosition position)
{
	g_return_if_fail(GTK_IS_CENTER_BOX(self));
	GtkCenterBoxPrivate *priv = center_priv(self);
	if (position < GTK_BASELINE_POSITION_TOP || position > GTK_BASELINE_POSITION_BOTTOM)
		position = GTK_BASELINE_POSITION_CENTER;
	if (priv->baseline_position == position)
		return;
	priv->baseline_position = position;
	g_object_notify_by_pspec(G_OBJECT(self), center_props[CPROP_BASELINE_POSITION]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

GtkBaselinePosition gtk_center_box_get_baseline_position(GtkCenterBox *self)
{
	g_return_val_if_fail(GTK_IS_CENTER_BOX(self), GTK_BASELINE_POSITION_CENTER);
	return center_priv(self)->baseline_position;
}

void gtk_center_box_set_shrink_center_last(GtkCenterBox *self, gboolean shrink_center_last)
{
	g_return_if_fail(GTK_IS_CENTER_BOX(self));
	GtkCenterBoxPrivate *priv = center_priv(self);
	shrink_center_last = shrink_center_last != FALSE;
	if (priv->shrink_center_last == shrink_center_last)
		return;
	priv->shrink_center_last = shrink_center_last;
	g_object_notify_by_pspec(G_OBJECT(self), center_props[CPROP_SHRINK_CENTER_LAST]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

gboolean gtk_center_box_get_shrink_center_last(GtkCenterBox *self)
{
	g_return_val_if_fail(GTK_IS_CENTER_BOX(self), TRUE);
	return center_priv(self)->shrink_center_last;
}

void gtk_center_box_set_orientation(GtkCenterBox *self, GtkOrientation orientation)
{
	g_return_if_fail(GTK_IS_CENTER_BOX(self));
	if (orientation != GTK_ORIENTATION_HORIZONTAL)
		orientation = GTK_ORIENTATION_VERTICAL;
	GtkCenterBoxPrivate *priv = center_priv(self);
	if (priv->orientation == orientation)
		return;
	priv->orientation = orientation;
	g_object_notify_by_pspec(G_OBJECT(self), center_props[CPROP_ORIENTATION]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

GtkOrientation gtk_center_box_get_orientation(GtkCenterBox *self)
{
	g_return_val_if_fail(GTK_IS_CENTER_BOX(self), GTK_ORIENTATION_HORIZONTAL);
	return center_priv(self)->orientation;
}

static void gtk_center_box_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	GtkCenterBox *self = GTK_CENTER_BOX(object);
	switch (prop_id) {
	case CPROP_START_WIDGET:
		gtk_center_box_set_start_widget(self, g_value_get_object(value));
		break;
	case CPROP_CENTER_WIDGET:
		gtk_center_box_set_center_widget(self, g_value_get_object(value));
		break;
	case CPROP_END_WIDGET:
		gtk_center_box_set_end_widget(self, g_value_get_object(value));
		break;
	case CPROP_BASELINE_POSITION:
		gtk_center_box_set_baseline_position(self,
						     (GtkBaselinePosition)g_value_get_int(value));
		break;
	case CPROP_SHRINK_CENTER_LAST:
		gtk_center_box_set_shrink_center_last(self, g_value_get_boolean(value));
		break;
	case CPROP_ORIENTATION:
		gtk_center_box_set_orientation(self, (GtkOrientation)g_value_get_int(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_center_box_parent_class)->set_property(object, prop_id,
									 value, pspec);
		break;
	}
}

static void gtk_center_box_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	GtkCenterBox *self = GTK_CENTER_BOX(object);
	GtkCenterBoxPrivate *priv = center_priv(self);
	switch (prop_id) {
	case CPROP_START_WIDGET:
		g_value_set_object(value, priv->start_widget);
		break;
	case CPROP_CENTER_WIDGET:
		g_value_set_object(value, priv->center_widget);
		break;
	case CPROP_END_WIDGET:
		g_value_set_object(value, priv->end_widget);
		break;
	case CPROP_BASELINE_POSITION:
		g_value_set_int(value, (int)priv->baseline_position);
		break;
	case CPROP_SHRINK_CENTER_LAST:
		g_value_set_boolean(value, priv->shrink_center_last);
		break;
	case CPROP_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	default:
		G_OBJECT_CLASS(gtk_center_box_parent_class)->get_property(object, prop_id,
									 value, pspec);
		break;
	}
}

static void gtk_center_box_dispose(GObject *object)
{
	GtkCenterBox *self = GTK_CENTER_BOX(object);
	GtkCenterBoxPrivate *priv = center_priv(self);
	GtkWidget **slots[3] = { &priv->start_widget, &priv->center_widget,
				 &priv->end_widget };
	for (int i = 0; i < 3; i++) {
		if (*slots[i]) {
			GtkWidget *child = *slots[i];
			*slots[i] = NULL;
			if (gtk_widget_get_parent(child) == GTK_WIDGET(self))
				gtk_widget_unparent(child);
		}
	}
	G_OBJECT_CLASS(gtk_center_box_parent_class)->dispose(object);
}

static void gtk_center_box_class_init(GtkCenterBoxClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_center_box_set_property;
	object_class->get_property = gtk_center_box_get_property;
	object_class->dispose = gtk_center_box_dispose;
	widget_class->measure = gtk_center_box_measure;
	widget_class->size_allocate = gtk_center_box_size_allocate;
	widget_class->snapshot = gtk_center_box_snapshot;
	widget_class->compute_expand = gtk_center_box_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "centerbox");

	center_props[CPROP_START_WIDGET] =
		g_param_spec_object("start-widget", "Start widget", "The start widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	center_props[CPROP_CENTER_WIDGET] =
		g_param_spec_object("center-widget", "Center widget", "The center widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	center_props[CPROP_END_WIDGET] =
		g_param_spec_object("end-widget", "End widget", "The end widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	center_props[CPROP_BASELINE_POSITION] =
		g_param_spec_int("baseline-position", "Baseline position",
				 "The baseline position", GTK_BASELINE_POSITION_TOP,
				 GTK_BASELINE_POSITION_BOTTOM, GTK_BASELINE_POSITION_CENTER,
				 G_PARAM_READWRITE);
	center_props[CPROP_SHRINK_CENTER_LAST] =
		g_param_spec_boolean("shrink-center-last", "Shrink center last",
				     "Whether the center widget shrinks last", TRUE,
				     G_PARAM_READWRITE);
	center_props[CPROP_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "The orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CENTER_PROPS, center_props);
}

static void gtk_center_box_init(GtkCenterBox *self)
{
	GtkCenterBoxPrivate *priv = center_priv(self);
	priv->start_widget = NULL;
	priv->center_widget = NULL;
	priv->end_widget = NULL;
	priv->baseline_position = GTK_BASELINE_POSITION_CENTER;
	priv->shrink_center_last = TRUE;
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
}

GtkWidget *gtk_center_box_new(void)
{
	return g_object_new(GTK_TYPE_CENTER_BOX, NULL);
}
