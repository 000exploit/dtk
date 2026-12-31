/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFrame widget. */
#ifndef __GTK_FRAME_H__
#define __GTK_FRAME_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkframe
 * @title: Frame
 * @short_description: Container with a decorative frame and optional label
 *
 * #GtkFrame draws a decorative box around its child and shows an optional
 * text label or label widget at the top-left inside the frame. The frame box
 * is painted through the shared CSS contract (the built-in dark theme
 * provides background, border, radius and padding for `frame`).
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_FRAME:
 *
 * Gets the #GType of #GtkFrame.
 *
 * Since: 4.0
 */
#define GTK_TYPE_FRAME (gtk_frame_get_type())
/**
 * gtk_frame_get_type:
 *
 * Returns the #GType identifier for #GtkFrame.
 *
 * Returns: the #GType of #GtkFrame
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_frame_get_type(void);
/**
 * GtkFrame:
 *
 * Container with a decorative frame and optional label.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkFrame, gtk_frame, GTK, FRAME, GtkWidget)

/**
 * GtkFrameClass:
 * @parent_class: parent class
 * @compute_child_allocation: adjusts the child allocation before allocation
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkFrame.
 *
 * Since: 4.0
 */
struct _GtkFrameClass {
	GtkWidgetClass parent_class;

	void (*compute_child_allocation)(GtkFrame *frame, GtkAllocation *allocation);

	gpointer padding[8];
};

/**
 * gtk_frame_new:
 * @label: (nullable) the text to display as label
 *
 * Creates a new #GtkFrame with an optional text label.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_frame_new(const char *label);
/**
 * gtk_frame_set_label:
 * @frame: a #GtkFrame
 * @label: (nullable) the label text
 *
 * Sets the text label of @frame. Passing %NULL removes the label.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_frame_set_label(GtkFrame *frame, const char *label);
/**
 * gtk_frame_get_label:
 * @frame: a #GtkFrame
 *
 * Returns the text label of @frame, or %NULL.
 *
 * Returns: (transfer none) (nullable) the label text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_frame_get_label(GtkFrame *frame);
/**
 * gtk_frame_set_label_widget:
 * @frame: a #GtkFrame
 * @label_widget: (nullable) the widget to use as label
 *
 * Sets an arbitrary widget as the label of @frame. Takes ownership through
 * parenting; passing %NULL removes the label widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_frame_set_label_widget(GtkFrame *frame, GtkWidget *label_widget);
/**
 * gtk_frame_get_label_widget:
 * @frame: a #GtkFrame
 *
 * Returns the label widget of @frame, or %NULL.
 *
 * Returns: (transfer none) (nullable) the label widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_frame_get_label_widget(GtkFrame *frame);
/**
 * gtk_frame_set_label_xalign:
 * @frame: a #GtkFrame
 * @xalign: horizontal alignment of the label, 0.0 (start) to 1.0 (end)
 *
 * Sets the horizontal alignment of the label within the frame width.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_frame_set_label_xalign(GtkFrame *frame, float xalign);
/**
 * gtk_frame_get_label_xalign:
 * @frame: a #GtkFrame
 *
 * Returns the horizontal alignment of the label.
 *
 * Returns: the x alignment
 *
 * Since: 4.24
 */
DTK_PUBLIC float gtk_frame_get_label_xalign(GtkFrame *frame);
/**
 * gtk_frame_set_label_yalign:
 * @frame: a #GtkFrame
 * @yalign: vertical alignment of the label, 0.0 (top) to 1.0 (bottom)
 *
 * Sets the vertical alignment of the label in its label area.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_frame_set_label_yalign(GtkFrame *frame, float yalign);
/**
 * gtk_frame_get_label_yalign:
 * @frame: a #GtkFrame
 *
 * Returns the vertical alignment of the label.
 *
 * Returns: the y alignment
 *
 * Since: 4.24
 */
DTK_PUBLIC float gtk_frame_get_label_yalign(GtkFrame *frame);
/**
 * gtk_frame_set_label_align:
 * @frame: a #GtkFrame
 * @xalign: horizontal alignment of the label, 0.0 (start) to 1.0 (end)
 *
 * Sets the horizontal alignment of the label (upstream compatibility alias
 * for gtk_frame_set_label_xalign()).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_frame_set_label_align(GtkFrame *frame, float xalign);
/**
 * gtk_frame_get_label_align:
 * @frame: a #GtkFrame
 *
 * Returns the horizontal alignment of the label.
 *
 * Returns: the x alignment
 *
 * Since: 4.0
 */
DTK_PUBLIC float gtk_frame_get_label_align(GtkFrame *frame);
/**
 * gtk_frame_set_child:
 * @frame: a #GtkFrame
 * @child: (nullable) the child widget
 *
 * Sets the child widget of @frame.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_frame_set_child(GtkFrame *frame, GtkWidget *child);
/**
 * gtk_frame_get_child:
 * @frame: a #GtkFrame
 *
 * Returns the child widget of @frame, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_frame_get_child(GtkFrame *frame);

G_END_DECLS

#endif /* __GTK_FRAME_H__ */
