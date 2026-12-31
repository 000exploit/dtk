/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBox layout container. */
#ifndef __GTK_BOX_H__
#define __GTK_BOX_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkbox
 * @title: Box
 * @short_description: Linear layout container
 *
 * Linear layout container
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_BOX:
 *
 * Gets the #GType of #GtkBox.
 *
 * Since: 4.0
 */
#define GTK_TYPE_BOX (gtk_box_get_type())
/**
 * gtk_box_get_type:
 *
 * Returns the #GType identifier for #GtkBox.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_box_get_type(void);
/**
 * GtkBox:
 *
 * Linear layout container widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkBox, gtk_box, GTK, BOX, GtkWidget)

/**
 * GtkBoxClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkBox.
 *
 * Since: 4.0
 */
struct _GtkBoxClass {
	GtkWidgetClass parent_class;

	gpointer padding[8];
};

/**
 * gtk_box_new:
 * @orientation: the #GtkOrientation
 * @spacing: the spacing in pixels
 *
 * Creates a new #GtkBox with the given orientation and spacing.
 *
 * Returns: (transfer none) a new object
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_box_new(GtkOrientation orientation, int spacing);
/**
 * gtk_box_append:
 * @box: a #GtkBox
 * @child: the child node or widget
 *
 * Appends @child to the end of @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_box_append(GtkBox *box, GtkWidget *child);
/**
 * gtk_box_prepend:
 * @box: a #GtkBox
 * @child: the child node or widget
 *
 * Prepends @child to the start of @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_box_prepend(GtkBox *box, GtkWidget *child);
/**
 * gtk_box_remove:
 * @box: a #GtkBox
 * @child: the child node or widget
 *
 * Removes @child from @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_box_remove(GtkBox *box, GtkWidget *child);
/**
 * gtk_box_set_spacing:
 * @box: a #GtkBox
 * @spacing: the spacing in pixels
 *
 * Sets the spacing between children of @box.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_box_set_spacing(GtkBox *box, int spacing);
/**
 * gtk_box_get_spacing:
 * @box: a #GtkBox
 *
 * Returns the spacing between children of @box.
 *
 * Returns: the spacing
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_box_get_spacing(GtkBox *box);
/**
 * gtk_box_set_homogeneous:
 * @box: a #GtkBox
 * @homogeneous: whether children receive equal space
 *
 * Sets whether all children of @box receive equal space.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_box_set_homogeneous(GtkBox *box, gboolean homogeneous);
/**
 * gtk_box_get_homogeneous:
 * @box: a #GtkBox
 *
 * Returns whether children of @box have equal space.
 *
 * Returns: %TRUE if children receive equal space
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_box_get_homogeneous(GtkBox *box);

DTK_PUBLIC void gtk_box_insert_child_after(GtkBox *box, GtkWidget *child, GtkWidget *sibling);
G_END_DECLS

#endif /* __GTK_BOX_H__ */
