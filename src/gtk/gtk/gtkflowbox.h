/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFlowBox / GtkFlowBoxChild — source-compatible subset of GTK 4. */
#ifndef __GTK_FLOW_BOX_H__
#define __GTK_FLOW_BOX_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkenums.h>

G_BEGIN_DECLS

typedef struct _GtkFlowBoxChild GtkFlowBoxChild;
typedef struct _GtkFlowBoxChildClass GtkFlowBoxChildClass;

/**
 * GTK_TYPE_FLOW_BOX_CHILD:
 *
 * Gets the #GType of #GtkFlowBoxChild.
 *
 * Since: 4.0
 */
#define GTK_TYPE_FLOW_BOX_CHILD (gtk_flow_box_child_get_type())
#define GTK_FLOW_BOX_CHILD(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_FLOW_BOX_CHILD, GtkFlowBoxChild))
#define GTK_IS_FLOW_BOX_CHILD(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_FLOW_BOX_CHILD))
#define GTK_FLOW_BOX_CHILD_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), GTK_TYPE_FLOW_BOX_CHILD, GtkFlowBoxChildClass))
#define GTK_IS_FLOW_BOX_CHILD_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GTK_TYPE_FLOW_BOX_CHILD))
#define GTK_FLOW_BOX_CHILD_GET_CLASS(obj) (G_TYPE_INSTANCE_GET_CLASS((obj), GTK_TYPE_FLOW_BOX_CHILD, GtkFlowBoxChildClass))

DTK_PUBLIC GType gtk_flow_box_child_get_type(void);

/**
 * GtkFlowBoxChild:
 *
 * Child container for #GtkFlowBox.
 *
 * Since: 4.0
 */
struct _GtkFlowBoxChild {
	GtkWidget parent_instance;
};

struct _GtkFlowBoxChildClass {
	GtkWidgetClass parent_class;
	void (*activate)(GtkFlowBoxChild *child);
	gpointer padding[8];
};

DTK_PUBLIC GtkWidget *gtk_flow_box_child_new(void);
DTK_PUBLIC void gtk_flow_box_child_set_child(GtkFlowBoxChild *self, GtkWidget *child);
DTK_PUBLIC GtkWidget *gtk_flow_box_child_get_child(GtkFlowBoxChild *self);
DTK_PUBLIC int gtk_flow_box_child_get_index(GtkFlowBoxChild *child);
DTK_PUBLIC gboolean gtk_flow_box_child_is_selected(GtkFlowBoxChild *child);
DTK_PUBLIC void gtk_flow_box_child_changed(GtkFlowBoxChild *child);

/**
 * GTK_TYPE_FLOW_BOX:
 *
 * Gets the #GType of #GtkFlowBox.
 *
 * Since: 4.0
 */
#define GTK_TYPE_FLOW_BOX (gtk_flow_box_get_type())

DTK_PUBLIC GType gtk_flow_box_get_type(void);

/**
 * GtkFlowBox:
 *
 * Container that lays out children in wrapping rows.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkFlowBox, gtk_flow_box, GTK, FLOW_BOX, GtkWidget)

DTK_PUBLIC GtkWidget *gtk_flow_box_new(void);
DTK_PUBLIC void gtk_flow_box_append(GtkFlowBox *box, GtkWidget *child);
DTK_PUBLIC void gtk_flow_box_prepend(GtkFlowBox *box, GtkWidget *child);
DTK_PUBLIC void gtk_flow_box_insert(GtkFlowBox *box, GtkWidget *child, int position);
DTK_PUBLIC void gtk_flow_box_remove(GtkFlowBox *box, GtkWidget *child);
DTK_PUBLIC void gtk_flow_box_remove_all(GtkFlowBox *box);
DTK_PUBLIC void gtk_flow_box_set_homogeneous(GtkFlowBox *box, gboolean homogeneous);
DTK_PUBLIC gboolean gtk_flow_box_get_homogeneous(GtkFlowBox *box);
DTK_PUBLIC void gtk_flow_box_set_row_spacing(GtkFlowBox *box, guint spacing);
DTK_PUBLIC guint gtk_flow_box_get_row_spacing(GtkFlowBox *box);
DTK_PUBLIC void gtk_flow_box_set_column_spacing(GtkFlowBox *box, guint spacing);
DTK_PUBLIC guint gtk_flow_box_get_column_spacing(GtkFlowBox *box);
DTK_PUBLIC void gtk_flow_box_set_max_children_per_line(GtkFlowBox *box, guint n_children);
DTK_PUBLIC guint gtk_flow_box_get_max_children_per_line(GtkFlowBox *box);
DTK_PUBLIC void gtk_flow_box_set_min_children_per_line(GtkFlowBox *box, guint n_children);
DTK_PUBLIC guint gtk_flow_box_get_min_children_per_line(GtkFlowBox *box);
DTK_PUBLIC void gtk_flow_box_set_selection_mode(GtkFlowBox *box, GtkSelectionMode mode);
DTK_PUBLIC GtkSelectionMode gtk_flow_box_get_selection_mode(GtkFlowBox *box);

G_END_DECLS

#endif /* __GTK_FLOW_BOX_H__ */
