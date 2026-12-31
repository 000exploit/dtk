/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkScrollable interface. */
#ifndef __GTK_SCROLLABLE_H__
#define __GTK_SCROLLABLE_H__

#include <gtk/gtkadjustment.h>
#include <gtk/gtkborder.h>

/**
 * SECTION:gtkscrollable
 * @title: GtkScrollable
 * @short_description: Interface for scrollable widgets
 *
 * #GtkScrollable is implemented by widgets that expose horizontal and
 * vertical #GtkAdjustment objects.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SCROLLABLE:
 *
 * Gets the #GType of the #GtkScrollable interface.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SCROLLABLE (gtk_scrollable_get_type())
/**
 * GtkScrollable:
 *
 * Interface implemented by scrollable widgets.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_scrollable_get_type(void);
G_DECLARE_INTERFACE(GtkScrollable, gtk_scrollable, GTK, SCROLLABLE, GObject)

/**
 * GtkScrollableInterface:
 * @base_iface: parent interface
 * @get_border: returns the border of the scrollable area
 *
 * Interface vtable for #GtkScrollable.
 *
 * Since: 4.0
 */
struct _GtkScrollableInterface {
	GTypeInterface base_iface;

	gboolean (*get_border)(GtkScrollable *scrollable, GtkBorder *border);
};

/**
 * gtk_scrollable_get_hadjustment:
 * @scrollable: a #GtkScrollable
 *
 * Returns the horizontal adjustment.
 *
 * Returns: (transfer none) (nullable): the horizontal #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_scrollable_get_hadjustment(GtkScrollable *scrollable);
/**
 * gtk_scrollable_set_hadjustment:
 * @scrollable: a #GtkScrollable
 * @hadjustment: (nullable): a #GtkAdjustment
 *
 * Sets the horizontal adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrollable_set_hadjustment(GtkScrollable *scrollable,
					       GtkAdjustment *hadjustment);
/**
 * gtk_scrollable_get_vadjustment:
 * @scrollable: a #GtkScrollable
 *
 * Returns the vertical adjustment.
 *
 * Returns: (transfer none) (nullable): the vertical #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_scrollable_get_vadjustment(GtkScrollable *scrollable);
/**
 * gtk_scrollable_set_vadjustment:
 * @scrollable: a #GtkScrollable
 * @vadjustment: (nullable): a #GtkAdjustment
 *
 * Sets the vertical adjustment.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrollable_set_vadjustment(GtkScrollable *scrollable,
					       GtkAdjustment *vadjustment);
/**
 * gtk_scrollable_get_border:
 * @scrollable: a #GtkScrollable
 * @border: (out): location for the border
 *
 * Queries the border of @scrollable.
 *
 * Returns: %TRUE if @border was set
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_scrollable_get_border(GtkScrollable *scrollable, GtkBorder *border);

G_END_DECLS

#endif /* __GTK_SCROLLABLE_H__ */
