/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMultiFilter, GtkAnyFilter and GtkEveryFilter. */
#ifndef __GTK_MULTI_FILTER_H__
#define __GTK_MULTI_FILTER_H__

#include <gtk/gtkstringfilter.h>
#include <gtk/gtktypes.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_MULTI_FILTER:
 *
 * Gets the #GType of #GtkMultiFilter.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_multi_filter_get_type(void);

#define GTK_TYPE_MULTI_FILTER (gtk_multi_filter_get_type())

/**
 * GtkMultiFilter:
 *
 * Base class for filters that combine multiple filters.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkMultiFilter, gtk_multi_filter, GTK, MULTI_FILTER, GtkFilter)

/**
 * GtkMultiFilterClass:
 * @parent_class: parent class
 *
 * The class structure for #GtkMultiFilter.
 *
 * Since: 4.0
 */
struct _GtkMultiFilterClass {
	GtkFilterClass parent_class;
};

/**
 * gtk_multi_filter_append:
 * @self: a #GtkMultiFilter
 * @filter: (transfer full): a filter to add
 *
 * Adds a filter to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_multi_filter_append(GtkMultiFilter *self, GtkFilter *filter);

/**
 * gtk_multi_filter_remove:
 * @self: a #GtkMultiFilter
 * @position: position of the filter to remove
 *
 * Removes a filter from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_multi_filter_remove(GtkMultiFilter *self, guint position);

/**
 * GTK_TYPE_ANY_FILTER:
 *
 * Gets the #GType of #GtkAnyFilter.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_any_filter_get_type(void);

#define GTK_TYPE_ANY_FILTER (gtk_any_filter_get_type())

/**
 * GtkAnyFilter:
 *
 * Matches an item when at least one of its filters matches.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkAnyFilter, gtk_any_filter, GTK, ANY_FILTER, GtkMultiFilter)

/**
 * gtk_any_filter_new:
 *
 * Creates a new empty "any" filter.
 *
 * Returns: (transfer full): a new #GtkAnyFilter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAnyFilter *gtk_any_filter_new(void);

/**
 * GTK_TYPE_EVERY_FILTER:
 *
 * Gets the #GType of #GtkEveryFilter.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_every_filter_get_type(void);

#define GTK_TYPE_EVERY_FILTER (gtk_every_filter_get_type())

/**
 * GtkEveryFilter:
 *
 * Matches an item when each of its filters matches.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkEveryFilter, gtk_every_filter, GTK, EVERY_FILTER, GtkMultiFilter)

/**
 * gtk_every_filter_new:
 *
 * Creates a new empty "every" filter.
 *
 * Returns: (transfer full): a new #GtkEveryFilter
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEveryFilter *gtk_every_filter_new(void);

G_END_DECLS

#endif /* __GTK_MULTI_FILTER_H__ */
