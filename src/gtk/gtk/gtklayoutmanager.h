/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkLayoutManager, GtkLayoutChild and GtkGridLayoutChild subset. */
#ifndef __GTK_LAYOUT_MANAGER_H__
#define __GTK_LAYOUT_MANAGER_H__

#include <gtk/gtkwidget.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_LAYOUT_CHILD (gtk_layout_child_get_type())
DTK_PUBLIC GType gtk_layout_child_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkLayoutChild, gtk_layout_child, GTK, LAYOUT_CHILD, GObject)
struct _GtkLayoutChildClass {
	GObjectClass parent_class;
};
DTK_PUBLIC GtkLayoutManager *gtk_layout_child_get_layout_manager(GtkLayoutChild *child);
DTK_PUBLIC GtkWidget *gtk_layout_child_get_child_widget(GtkLayoutChild *child);

#define GTK_TYPE_LAYOUT_MANAGER (gtk_layout_manager_get_type())
DTK_PUBLIC GType gtk_layout_manager_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkLayoutManager, gtk_layout_manager, GTK, LAYOUT_MANAGER, GObject)
struct _GtkLayoutManagerClass {
	GObjectClass parent_class;

	GtkSizeRequestMode (*get_request_mode)(GtkLayoutManager *manager, GtkWidget *widget);
	void (*measure)(GtkLayoutManager *manager, GtkWidget *widget, GtkOrientation orientation,
			int for_size, int *minimum, int *natural, int *minimum_baseline,
			int *natural_baseline);
	void (*allocate)(GtkLayoutManager *manager, GtkWidget *widget, int width, int height,
			 int baseline);
	GType layout_child_type;
	GtkLayoutChild *(*create_layout_child)(GtkLayoutManager *manager, GtkWidget *widget,
					       GtkWidget *for_child);
	void (*root)(GtkLayoutManager *manager);
	void (*unroot)(GtkLayoutManager *manager);
	gpointer _padding[16];
};
DTK_PUBLIC GtkWidget *gtk_layout_manager_get_widget(GtkLayoutManager *manager);
DTK_PUBLIC GtkLayoutChild *gtk_layout_manager_get_layout_child(GtkLayoutManager *manager,
							       GtkWidget *child);
DTK_PUBLIC void gtk_layout_manager_measure(GtkLayoutManager *manager, GtkWidget *widget,
					   GtkOrientation orientation, int for_size,
					   int *minimum, int *natural, int *minimum_baseline,
					   int *natural_baseline);
DTK_PUBLIC void gtk_layout_manager_allocate(GtkLayoutManager *manager, GtkWidget *widget,
					    int width, int height, int baseline);
DTK_PUBLIC GtkSizeRequestMode gtk_layout_manager_get_request_mode(GtkLayoutManager *manager);
DTK_PUBLIC void gtk_layout_manager_layout_changed(GtkLayoutManager *manager);

/* --- GtkBoxLayout / GtkCustomLayout / GtkBinLayout ---------------------- */
#define GTK_TYPE_BOX_LAYOUT (gtk_box_layout_get_type())
DTK_PUBLIC GType gtk_box_layout_get_type(void);
G_DECLARE_FINAL_TYPE(GtkBoxLayout, gtk_box_layout, GTK, BOX_LAYOUT, GtkLayoutManager)
DTK_PUBLIC GtkLayoutManager *gtk_box_layout_new(GtkOrientation orientation);
DTK_PUBLIC void gtk_box_layout_set_homogeneous(GtkBoxLayout *box_layout, gboolean homogeneous);
DTK_PUBLIC gboolean gtk_box_layout_get_homogeneous(GtkBoxLayout *box_layout);
DTK_PUBLIC void gtk_box_layout_set_spacing(GtkBoxLayout *box_layout, guint spacing);
DTK_PUBLIC guint gtk_box_layout_get_spacing(GtkBoxLayout *box_layout);
DTK_PUBLIC void gtk_box_layout_set_baseline_position(GtkBoxLayout *box_layout,
						     GtkBaselinePosition position);
DTK_PUBLIC GtkBaselinePosition gtk_box_layout_get_baseline_position(GtkBoxLayout *box_layout);
DTK_PUBLIC void gtk_box_layout_set_baseline_child(GtkBoxLayout *box_layout, int child);
DTK_PUBLIC int gtk_box_layout_get_baseline_child(GtkBoxLayout *box_layout);

typedef GtkSizeRequestMode (*GtkCustomRequestModeFunc)(GtkWidget *widget);
typedef void (*GtkCustomMeasureFunc)(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline);
typedef void (*GtkCustomAllocateFunc)(GtkWidget *widget, int width, int height, int baseline);
#define GTK_TYPE_CUSTOM_LAYOUT (gtk_custom_layout_get_type())
DTK_PUBLIC GType gtk_custom_layout_get_type(void);
G_DECLARE_FINAL_TYPE(GtkCustomLayout, gtk_custom_layout, GTK, CUSTOM_LAYOUT, GtkLayoutManager)
DTK_PUBLIC GtkLayoutManager *gtk_custom_layout_new(GtkCustomRequestModeFunc request_mode,
						   GtkCustomMeasureFunc measure,
						   GtkCustomAllocateFunc allocate);

#define GTK_TYPE_GRID_LAYOUT (gtk_grid_layout_get_type())
DTK_PUBLIC GType gtk_grid_layout_get_type(void);
G_DECLARE_FINAL_TYPE(GtkGridLayout, gtk_grid_layout, GTK, GRID_LAYOUT, GtkLayoutManager)
DTK_PUBLIC GtkLayoutManager *gtk_grid_layout_new(void);

#define GTK_TYPE_GRID_LAYOUT_CHILD (gtk_grid_layout_child_get_type())
DTK_PUBLIC GType gtk_grid_layout_child_get_type(void);
G_DECLARE_FINAL_TYPE(GtkGridLayoutChild, gtk_grid_layout_child, GTK, GRID_LAYOUT_CHILD,
		     GtkLayoutChild)
DTK_PUBLIC int gtk_grid_layout_child_get_row(GtkGridLayoutChild *child);
DTK_PUBLIC void gtk_grid_layout_child_set_row(GtkGridLayoutChild *child, int row);
DTK_PUBLIC int gtk_grid_layout_child_get_column(GtkGridLayoutChild *child);
DTK_PUBLIC void gtk_grid_layout_child_set_column(GtkGridLayoutChild *child, int column);
DTK_PUBLIC int gtk_grid_layout_child_get_row_span(GtkGridLayoutChild *child);
DTK_PUBLIC void gtk_grid_layout_child_set_row_span(GtkGridLayoutChild *child, int span);
DTK_PUBLIC int gtk_grid_layout_child_get_column_span(GtkGridLayoutChild *child);
DTK_PUBLIC void gtk_grid_layout_child_set_column_span(GtkGridLayoutChild *child, int span);

G_END_DECLS

#endif /* __GTK_LAYOUT_MANAGER_H__ */
