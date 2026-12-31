/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBinLayout — single-child layout manager. */
#include "gtk-private.h"
#include <gtk/gtkbinlayout.h>

struct _GtkBinLayout { GtkLayoutManager parent_instance; };

G_DEFINE_FINAL_TYPE(GtkBinLayout, gtk_bin_layout, GTK_TYPE_LAYOUT_MANAGER)

static GtkWidget *bin_layout_first_child(GtkWidget *widget)
{
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (gtk_widget_should_layout(child))
			return child;
	}
	return NULL;
}

static void bin_layout_measure(GtkLayoutManager *manager, GtkWidget *widget,
			       GtkOrientation orientation, int for_size, int *minimum,
			       int *natural, int *minimum_baseline, int *natural_baseline)
{
	(void)manager;
	GtkWidget *child = bin_layout_first_child(widget);
	if (!child) {
		if (minimum) *minimum = 0;
		if (natural) *natural = 0;
		if (minimum_baseline) *minimum_baseline = -1;
		if (natural_baseline) *natural_baseline = -1;
		return;
	}
	gtk_widget_measure(child, orientation, for_size, minimum, natural,
			   minimum_baseline, natural_baseline);
}

static void bin_layout_allocate(GtkLayoutManager *manager, GtkWidget *widget,
				int width, int height, int baseline)
{
	(void)manager;
	GtkWidget *child = bin_layout_first_child(widget);
	if (child)
		dtk_widget_layout_child(widget, child, 0, 0, width, height, baseline);
}

static void gtk_bin_layout_class_init(GtkBinLayoutClass *klass)
{
	GtkLayoutManagerClass *lm = GTK_LAYOUT_MANAGER_CLASS(klass);
	lm->measure = bin_layout_measure;
	lm->allocate = bin_layout_allocate;
}

static void gtk_bin_layout_init(GtkBinLayout *self)
{
	(void)self;
}

GtkLayoutManager *gtk_bin_layout_new(void)
{
	return g_object_new(GTK_TYPE_BIN_LAYOUT, NULL);
}
