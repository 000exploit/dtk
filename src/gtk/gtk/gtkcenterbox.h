/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkCenterBox container. */
#ifndef __GTK_CENTER_BOX_H__
#define __GTK_CENTER_BOX_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkcenterbox
 * @title: Center Box
 * @short_description: Three-child container with a centered middle child
 *
 * #GtkCenterBox arranges up to three children: start and end at the edges
 * and center kept centered in the middle as well as possible. Sizing follows
 * GTK's center layout rules, including shrink-center-last conflict handling
 * and child expand flags.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_CENTER_BOX:
 *
 * Gets the #GType of #GtkCenterBox.
 *
 * Since: 4.0
 */
#define GTK_TYPE_CENTER_BOX (gtk_center_box_get_type())
/**
 * gtk_center_box_get_type:
 *
 * Returns the #GType identifier for #GtkCenterBox.
 *
 * Returns: the #GType of #GtkCenterBox
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_center_box_get_type(void);
/**
 * GtkCenterBox:
 *
 * Three-child container with a centered middle child.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkCenterBox, gtk_center_box, GTK, CENTER_BOX, GtkWidget)

/**
 * GtkCenterBoxClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkCenterBox.
 *
 * Since: 4.0
 */
struct _GtkCenterBoxClass {
	GtkWidgetClass parent_class;

	gpointer padding[8];
};

/**
 * gtk_center_box_new:
 *
 * Creates a new #GtkCenterBox.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_center_box_new(void);
/**
 * gtk_center_box_set_start_widget:
 * @self: a #GtkCenterBox
 * @child: (nullable) the widget to place at the start
 *
 * Sets the start widget of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_center_box_set_start_widget(GtkCenterBox *self, GtkWidget *child);
/**
 * gtk_center_box_set_center_widget:
 * @self: a #GtkCenterBox
 * @child: (nullable) the widget to place in the center
 *
 * Sets the center widget of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_center_box_set_center_widget(GtkCenterBox *self, GtkWidget *child);
/**
 * gtk_center_box_set_end_widget:
 * @self: a #GtkCenterBox
 * @child: (nullable) the widget to place at the end
 *
 * Sets the end widget of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_center_box_set_end_widget(GtkCenterBox *self, GtkWidget *child);
/**
 * gtk_center_box_get_start_widget:
 * @self: a #GtkCenterBox
 *
 * Returns the start widget of @self, or %NULL.
 *
 * Returns: (transfer none) (nullable) the start widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_center_box_get_start_widget(GtkCenterBox *self);
/**
 * gtk_center_box_get_center_widget:
 * @self: a #GtkCenterBox
 *
 * Returns the center widget of @self, or %NULL.
 *
 * Returns: (transfer none) (nullable) the center widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_center_box_get_center_widget(GtkCenterBox *self);
/**
 * gtk_center_box_get_end_widget:
 * @self: a #GtkCenterBox
 *
 * Returns the end widget of @self, or %NULL.
 *
 * Returns: (transfer none) (nullable) the end widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_center_box_get_end_widget(GtkCenterBox *self);
/**
 * gtk_center_box_set_baseline_position:
 * @self: a #GtkCenterBox
 * @position: the #GtkBaselinePosition
 *
 * Sets the baseline position used when extra vertical space is available.
 * The position is stored; DTK widgets do not report text baselines yet.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_center_box_set_baseline_position(GtkCenterBox *self,
						     GtkBaselinePosition position);
/**
 * gtk_center_box_get_baseline_position:
 * @self: a #GtkCenterBox
 *
 * Returns the baseline position of @self.
 *
 * Returns: the #GtkBaselinePosition
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBaselinePosition gtk_center_box_get_baseline_position(GtkCenterBox *self);
/**
 * gtk_center_box_set_shrink_center_last:
 * @self: a #GtkCenterBox
 * @shrink_center_last: whether the center widget shrinks after the others
 *
 * Sets whether the center widget shrinks after the start and end widgets
 * when there is not enough space for all natural widths.
 *
 * Since: 4.12
 */
DTK_PUBLIC void gtk_center_box_set_shrink_center_last(GtkCenterBox *self,
						       gboolean shrink_center_last);
/**
 * gtk_center_box_get_shrink_center_last:
 * @self: a #GtkCenterBox
 *
 * Returns whether the center widget shrinks after the others.
 *
 * Returns: %TRUE if the center shrinks last
 *
 * Since: 4.12
 */
DTK_PUBLIC gboolean gtk_center_box_get_shrink_center_last(GtkCenterBox *self);
/**
 * gtk_center_box_set_orientation:
 * @self: a #GtkCenterBox
 * @orientation: the #GtkOrientation
 *
 * Sets the orientation of @self (DTK extension exposing the upstream
 * GtkOrientable property without an interface).
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_center_box_set_orientation(GtkCenterBox *self, GtkOrientation orientation);
/**
 * gtk_center_box_get_orientation:
 * @self: a #GtkCenterBox
 *
 * Returns the orientation of @self.
 *
 * Returns: the #GtkOrientation
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkOrientation gtk_center_box_get_orientation(GtkCenterBox *self);

G_END_DECLS

#endif /* __GTK_CENTER_BOX_H__ */
