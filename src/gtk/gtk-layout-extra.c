/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkBoxLayout, GtkCustomLayout and GtkRequestedSize distribution.
 */
#include "gtk-private.h"
#include <gtk/gtksizerequest.h>
#include <gtk/gtklayoutmanager.h>

/* --- gtk_distribute_natural_allocation --- */

int gtk_distribute_natural_allocation(int extra_space, guint n_requested_sizes,
				      GtkRequestedSize *sizes)
{
	g_return_val_if_fail(extra_space >= 0, 0);
	if (n_requested_sizes == 0 || extra_space == 0)
		return extra_space;
	guint *spreading = g_newa(guint, n_requested_sizes);
	for (guint i = 0; i < n_requested_sizes; i++)
		spreading[i] = i;
	/* Sort descending by gap and position. */
	/* Simple insertion sort to avoid extra allocations. */
	for (guint i = 1; i < n_requested_sizes; i++) {
		guint key = spreading[i];
		int kgap = sizes[key].natural_size - sizes[key].minimum_size;
		gint j = (gint)i - 1;
		while (j >= 0) {
			guint cur = spreading[j];
			int cgap = sizes[cur].natural_size - sizes[cur].minimum_size;
			gboolean less = (cgap < kgap) || (cgap == kgap && cur < key);
			if (!less)
				break;
			spreading[j + 1] = spreading[j];
			j--;
		}
		spreading[j + 1] = key;
	}
	for (gint i = (gint)n_requested_sizes - 1; extra_space > 0 && i >= 0; --i) {
		int glue = (extra_space + i) / (i + 1);
		guint idx = spreading[i];
		int gap = sizes[idx].natural_size - sizes[idx].minimum_size;
		int extra = MIN(glue, gap);
		if (extra < 0)
			extra = 0;
		sizes[idx].minimum_size += extra;
		extra_space -= extra;
	}
	return extra_space;
}

/* --- GtkBoxLayout --- */

struct _GtkBoxLayout {
	GtkLayoutManager parent_instance;
	GtkOrientation orientation;
	gboolean homogeneous;
	guint spacing;
	GtkBaselinePosition baseline_position;
	int baseline_child;
};

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkBoxLayout, gtk_box_layout, GTK_TYPE_LAYOUT_MANAGER,
			      G_IMPLEMENT_INTERFACE(GTK_TYPE_ORIENTABLE, NULL))

static void box_layout_collect_children(GtkWidget *widget, GPtrArray *out)
{
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (gtk_widget_should_layout(child))
			g_ptr_array_add(out, child);
	}
}

static void box_layout_measure(GtkLayoutManager *manager, GtkWidget *widget,
			       GtkOrientation orientation, int for_size, int *minimum,
			       int *natural, int *minimum_baseline, int *natural_baseline)
{
	GtkBoxLayout *self = GTK_BOX_LAYOUT(manager);
	GPtrArray *children = g_ptr_array_new();
	box_layout_collect_children(widget, children);
	gboolean main_axis = orientation == self->orientation;
	int min = 0, nat = 0;
	int max_min = 0, max_nat = 0;
	int child_for = for_size >= 0 && children->len > 0 ?
		for_size - (int)self->spacing * ((int)children->len - 1) : for_size;
	if (child_for < 0)
		child_for = 0;
	for (guint i = 0; i < children->len; i++) {
		GtkWidget *child = g_ptr_array_index(children, i);
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, orientation, child_for, &cmin, &cnat, NULL, NULL);
		if (main_axis) {
			min += cmin;
			nat += cnat;
		} else {
			if (cmin > max_min) max_min = cmin;
			if (cnat > max_nat) max_nat = cnat;
		}
	}
	if (main_axis) {
		if (children->len > 0) {
			if (self->homogeneous) {
				int max_child_min = 0, max_child_nat = 0;
				for (guint i = 0; i < children->len; i++) {
					GtkWidget *child = g_ptr_array_index(children, i);
					int cmin = 0, cnat = 0;
					gtk_widget_measure(child, orientation, child_for, &cmin, &cnat, NULL, NULL);
					if (cmin > max_child_min) max_child_min = cmin;
					if (cnat > max_child_nat) max_child_nat = cnat;
				}
				min = max_child_min * (int)children->len;
				nat = max_child_nat * (int)children->len;
			}
			min += (int)self->spacing * ((int)children->len - 1);
			nat += (int)self->spacing * ((int)children->len - 1);
		}
	} else {
		min = max_min;
		nat = max_nat;
	}
	if (children->len == 0) {
		min = 0;
		nat = 0;
	}
	g_ptr_array_free(children, TRUE);
	if (minimum) *minimum = min;
	if (natural) *natural = nat;
	if (minimum_baseline) *minimum_baseline = -1;
	if (natural_baseline) *natural_baseline = -1;
}

static void box_layout_allocate(GtkLayoutManager *manager, GtkWidget *widget,
				int width, int height, int baseline)
{
	GtkBoxLayout *self = GTK_BOX_LAYOUT(manager);
	GPtrArray *children = g_ptr_array_new();
	box_layout_collect_children(widget, children);
	guint n = children->len;
	if (n == 0) {
		g_ptr_array_free(children, TRUE);
		return;
	}
	gboolean horizontal = self->orientation == GTK_ORIENTATION_HORIZONTAL;
	int main_size = horizontal ? width : height;
	int cross_size = horizontal ? height : width;
	int spacing = (int)self->spacing;
	int avail = main_size - spacing * ((int)n - 1);
	if (avail < 0)
		avail = 0;
	GtkRequestedSize *sizes = g_new0(GtkRequestedSize, n);
	int sum_min = 0, sum_nat = 0;
	for (guint i = 0; i < n; i++) {
		GtkWidget *child = g_ptr_array_index(children, i);
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, self->orientation, cross_size, &cmin, &cnat, NULL, NULL);
		sizes[i].data = child;
		sizes[i].minimum_size = cmin;
		sizes[i].natural_size = cnat;
		sum_min += cmin;
		sum_nat += cnat;
	}
	if (self->homogeneous) {
		int share = avail / (int)n;
		for (guint i = 0; i < n; i++)
			sizes[i].minimum_size = share;
	} else if (sum_min > avail && sum_min > 0) {
		int remaining = avail;
		for (guint i = 0; i < n; i++) {
			int s = sizes[i].minimum_size * avail / sum_min;
			if (s > remaining) s = remaining;
			if (s < 0) s = 0;
			sizes[i].minimum_size = s;
			remaining -= s;
		}
	} else if (sum_nat <= avail) {
		int extra = avail - sum_nat;
		int total_expand = 0;
		for (guint i = 0; i < n; i++) {
			GtkWidget *child = sizes[i].data;
			if (dtk_widget_compute_expand(child, horizontal ? GTK_ORIENTATION_HORIZONTAL :
								      GTK_ORIENTATION_VERTICAL))
				total_expand++;
			sizes[i].minimum_size = sizes[i].natural_size;
		}
		if (total_expand > 0) {
			int share = extra / total_expand;
			int rem = extra % total_expand;
			for (guint i = 0; i < n; i++) {
				GtkWidget *child = sizes[i].data;
				if (dtk_widget_compute_expand(child, horizontal ? GTK_ORIENTATION_HORIZONTAL :
									      GTK_ORIENTATION_VERTICAL)) {
					sizes[i].minimum_size += share + (rem-- > 0 ? 1 : 0);
				}
			}
		} else {
			int share = extra / (int)n;
			int rem = extra % (int)n;
			for (guint i = 0; i < n; i++)
				sizes[i].minimum_size += share + ((int)i < rem ? 1 : 0);
		}
	} else {
		/* avail between sum_min and sum_nat: distribute extra among sizes */
		gtk_distribute_natural_allocation(avail - sum_min, n, sizes);
	}
	int pos = 0;
	for (guint i = 0; i < n; i++) {
		GtkWidget *child = sizes[i].data;
		int child_size = sizes[i].minimum_size;
		if (horizontal)
			dtk_widget_layout_child(widget, child, pos, 0, child_size, height,
						baseline);
		else
			dtk_widget_layout_child(widget, child, 0, pos, width, child_size,
						baseline);
		pos += child_size + spacing;
	}
	g_free(sizes);
	g_ptr_array_free(children, TRUE);
}

static GtkSizeRequestMode box_layout_get_request_mode(GtkLayoutManager *manager,
						      GtkWidget *widget)
{
	(void)widget;
	GtkBoxLayout *self = GTK_BOX_LAYOUT(manager);
	if (self->orientation == GTK_ORIENTATION_HORIZONTAL)
		return GTK_SIZE_REQUEST_HEIGHT_FOR_WIDTH;
	return GTK_SIZE_REQUEST_WIDTH_FOR_HEIGHT;
}

static void gtk_box_layout_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	GtkBoxLayout *self = GTK_BOX_LAYOUT(object);
	(void)pspec;
	switch (prop_id) {
	case 1: self->orientation = g_value_get_enum(value); break;
	case 2: self->homogeneous = g_value_get_boolean(value); break;
	case 3: self->spacing = (guint)g_value_get_uint(value); break;
	case 4: self->baseline_position = g_value_get_enum(value); break;
	case 5: self->baseline_child = g_value_get_int(value); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
	gtk_layout_manager_layout_changed(GTK_LAYOUT_MANAGER(self));
}

static void gtk_box_layout_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	GtkBoxLayout *self = GTK_BOX_LAYOUT(object);
	(void)pspec;
	switch (prop_id) {
	case 1: g_value_set_enum(value, self->orientation); break;
	case 2: g_value_set_boolean(value, self->homogeneous); break;
	case 3: g_value_set_uint(value, self->spacing); break;
	case 4: g_value_set_enum(value, self->baseline_position); break;
	case 5: g_value_set_int(value, self->baseline_child); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void gtk_box_layout_class_init(GtkBoxLayoutClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = gtk_box_layout_set_property;
	oc->get_property = gtk_box_layout_get_property;
	g_object_class_install_property(oc, 1,
		g_param_spec_enum("orientation", NULL, NULL, GTK_TYPE_ORIENTATION,
				  GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE));
	g_object_class_install_property(oc, 2,
		g_param_spec_boolean("homogeneous", NULL, NULL, FALSE, G_PARAM_READWRITE));
	g_object_class_install_property(oc, 3,
		g_param_spec_uint("spacing", NULL, NULL, 0, G_MAXUINT, 0, G_PARAM_READWRITE));
	g_object_class_install_property(oc, 4,
		g_param_spec_enum("baseline-position", NULL, NULL, GTK_TYPE_BASELINE_POSITION,
				  GTK_BASELINE_POSITION_CENTER, G_PARAM_READWRITE));
	g_object_class_install_property(oc, 5,
		g_param_spec_int("baseline-child", NULL, NULL, -1, G_MAXINT, -1, G_PARAM_READWRITE));
	GtkLayoutManagerClass *lm = GTK_LAYOUT_MANAGER_CLASS(klass);
	lm->measure = box_layout_measure;
	lm->allocate = box_layout_allocate;
	lm->get_request_mode = box_layout_get_request_mode;
}

static void gtk_box_layout_init(GtkBoxLayout *self)
{
	self->orientation = GTK_ORIENTATION_HORIZONTAL;
	self->homogeneous = FALSE;
	self->spacing = 0;
	self->baseline_position = GTK_BASELINE_POSITION_CENTER;
	self->baseline_child = -1;
}

GtkLayoutManager *gtk_box_layout_new(GtkOrientation orientation)
{
	return g_object_new(GTK_TYPE_BOX_LAYOUT, "orientation", orientation, NULL);
}

void gtk_box_layout_set_homogeneous(GtkBoxLayout *self, gboolean homogeneous)
{
	g_return_if_fail(GTK_IS_BOX_LAYOUT(self));
	g_object_set(self, "homogeneous", homogeneous != FALSE, NULL);
}

gboolean gtk_box_layout_get_homogeneous(GtkBoxLayout *self)
{
	g_return_val_if_fail(GTK_IS_BOX_LAYOUT(self), FALSE);
	return self->homogeneous;
}

void gtk_box_layout_set_spacing(GtkBoxLayout *self, guint spacing)
{
	g_return_if_fail(GTK_IS_BOX_LAYOUT(self));
	g_object_set(self, "spacing", spacing, NULL);
}

guint gtk_box_layout_get_spacing(GtkBoxLayout *self)
{
	g_return_val_if_fail(GTK_IS_BOX_LAYOUT(self), 0);
	return self->spacing;
}

void gtk_box_layout_set_baseline_position(GtkBoxLayout *self, GtkBaselinePosition position)
{
	g_return_if_fail(GTK_IS_BOX_LAYOUT(self));
	g_object_set(self, "baseline-position", position, NULL);
}

GtkBaselinePosition gtk_box_layout_get_baseline_position(GtkBoxLayout *self)
{
	g_return_val_if_fail(GTK_IS_BOX_LAYOUT(self), GTK_BASELINE_POSITION_CENTER);
	return self->baseline_position;
}

void gtk_box_layout_set_baseline_child(GtkBoxLayout *self, int child)
{
	g_return_if_fail(GTK_IS_BOX_LAYOUT(self));
	g_object_set(self, "baseline-child", child, NULL);
}

int gtk_box_layout_get_baseline_child(GtkBoxLayout *self)
{
	g_return_val_if_fail(GTK_IS_BOX_LAYOUT(self), -1);
	return self->baseline_child;
}

/* --- GtkCustomLayout --- */

struct _GtkCustomLayout {
	GtkLayoutManager parent_instance;
	GtkCustomRequestModeFunc request_mode_func;
	GtkCustomMeasureFunc measure_func;
	GtkCustomAllocateFunc allocate_func;
};

G_DEFINE_FINAL_TYPE(GtkCustomLayout, gtk_custom_layout, GTK_TYPE_LAYOUT_MANAGER)

static GtkSizeRequestMode custom_layout_get_request_mode(GtkLayoutManager *manager,
							 GtkWidget *widget)
{
	GtkCustomLayout *self = GTK_CUSTOM_LAYOUT(manager);
	if (self->request_mode_func)
		return self->request_mode_func(widget);
	return GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

static void custom_layout_measure(GtkLayoutManager *manager, GtkWidget *widget,
				  GtkOrientation orientation, int for_size, int *minimum,
				  int *natural, int *minimum_baseline, int *natural_baseline)
{
	GtkCustomLayout *self = GTK_CUSTOM_LAYOUT(manager);
	if (self->measure_func)
		self->measure_func(widget, orientation, for_size, minimum, natural,
				   minimum_baseline, natural_baseline);
}

static void custom_layout_allocate(GtkLayoutManager *manager, GtkWidget *widget,
				   int width, int height, int baseline)
{
	GtkCustomLayout *self = GTK_CUSTOM_LAYOUT(manager);
	if (self->allocate_func)
		self->allocate_func(widget, width, height, baseline);
}

static void gtk_custom_layout_class_init(GtkCustomLayoutClass *klass)
{
	GtkLayoutManagerClass *lm = GTK_LAYOUT_MANAGER_CLASS(klass);
	lm->get_request_mode = custom_layout_get_request_mode;
	lm->measure = custom_layout_measure;
	lm->allocate = custom_layout_allocate;
}

static void gtk_custom_layout_init(GtkCustomLayout *self)
{
	self->request_mode_func = NULL;
	self->measure_func = NULL;
	self->allocate_func = NULL;
}

GtkLayoutManager *gtk_custom_layout_new(GtkCustomRequestModeFunc request_mode,
					GtkCustomMeasureFunc measure,
					GtkCustomAllocateFunc allocate)
{
	g_return_val_if_fail(measure != NULL, NULL);
	g_return_val_if_fail(allocate != NULL, NULL);
	GtkCustomLayout *self = g_object_new(GTK_TYPE_CUSTOM_LAYOUT, NULL);
	self->request_mode_func = request_mode;
	self->measure_func = measure;
	self->allocate_func = allocate;
	return GTK_LAYOUT_MANAGER(self);
}
