/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSorter base class. */
#ifndef __GTK_SORTER_H__
#define __GTK_SORTER_H__

#include <gtk/gtkenums.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtksorter
 * @title: Sorter
 * @short_description: Base class for sorting items
 *
 * #GtkSorter is an abstract base class for objects that compare two items
 * and report a #GtkOrdering. Sorters emit ::changed when their comparison
 * changes, which #GtkSortListModel uses to resort its items.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SORTER:
 *
 * Gets the #GType of #GtkSorter.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SORTER (gtk_sorter_get_type())
/**
 * gtk_sorter_get_type:
 *
 * Returns the #GType identifier for #GtkSorter.
 *
 * Returns: the #GType of #GtkSorter
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_sorter_get_type(void);
/**
 * GtkSorter:
 *
 * Abstract base class for sorters.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkSorter, gtk_sorter, GTK, SORTER, GObject)

/**
 * GtkSorterClass:
 * @parent_class: parent class
 * @compare: compares two items
 * @get_order: returns the order produced by this sorter
 * @_gtk_reserved1: reserved
 * @_gtk_reserved2: reserved
 * @_gtk_reserved3: reserved
 * @_gtk_reserved4: reserved
 * @_gtk_reserved5: reserved
 * @_gtk_reserved6: reserved
 * @_gtk_reserved7: reserved
 * @_gtk_reserved8: reserved
 *
 * The virtual function table for #GtkSorter.
 *
 * Since: 4.0
 */
struct _GtkSorterClass {
	GObjectClass parent_class;

	GtkOrdering (*compare)(GtkSorter *self, gpointer item1, gpointer item2);
	GtkSorterOrder (*get_order)(GtkSorter *self);

	void (*_gtk_reserved1)(void);
	void (*_gtk_reserved2)(void);
	void (*_gtk_reserved3)(void);
	void (*_gtk_reserved4)(void);
	void (*_gtk_reserved5)(void);
	void (*_gtk_reserved6)(void);
	void (*_gtk_reserved7)(void);
	void (*_gtk_reserved8)(void);
};

/**
 * gtk_sorter_compare:
 * @self: a #GtkSorter
 * @item1: first item
 * @item2: second item
 *
 * Compares two items.
 *
 * Returns: the #GtkOrdering of @item1 relative to @item2
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkOrdering gtk_sorter_compare(GtkSorter *self, gpointer item1, gpointer item2);
/**
 * gtk_sorter_get_order:
 * @self: a #GtkSorter
 *
 * Returns the #GtkSorterOrder produced by @self.
 *
 * Returns: the sorter order
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSorterOrder gtk_sorter_get_order(GtkSorter *self);
/**
 * gtk_sorter_changed:
 * @self: a #GtkSorter
 * @change: the kind of change
 *
 * Emits the ::changed signal with @change.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_sorter_changed(GtkSorter *self, GtkSorterChange change);

G_END_DECLS

#endif /* __GTK_SORTER_H__ */
