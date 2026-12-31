/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBitset and GtkBitsetIter. */
#ifndef __GTK_BITSET_H__
#define __GTK_BITSET_H__

#include <glib-object.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtkbitset
 * @title: Bitset
 * @short_description: Sets of unsigned integers
 *
 * #GtkBitset represents a set of unsigned integers as a sorted list of
 * inclusive ranges. It is reference-counted and used by
 * #GtkSelectionModel to describe selection masks.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_BITSET:
 *
 * Gets the #GType of #GtkBitset.
 *
 * Since: 4.0
 */
#define GTK_TYPE_BITSET (gtk_bitset_get_type())
/**
 * gtk_bitset_get_type:
 *
 * Returns the #GType identifier for #GtkBitset.
 *
 * Returns: the #GType of #GtkBitset
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_bitset_get_type(void);
/**
 * gtk_bitset_ref:
 * @self: a #GtkBitset
 *
 * Acquires a reference on @self.
 *
 * Returns: (transfer full): @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBitset *gtk_bitset_ref(GtkBitset *self);
/**
 * gtk_bitset_unref:
 * @self: (nullable): a #GtkBitset
 *
 * Releases a reference on @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_unref(GtkBitset *self);
/**
 * gtk_bitset_contains:
 * @self: a #GtkBitset
 * @value: the value to check
 *
 * Checks whether @value is contained in @self.
 *
 * Returns: %TRUE if @value is in @self
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_contains(const GtkBitset *self, guint value);
/**
 * gtk_bitset_is_empty:
 * @self: a #GtkBitset
 *
 * Checks whether @self is empty.
 *
 * Returns: %TRUE if @self contains no values
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_is_empty(const GtkBitset *self);
/**
 * gtk_bitset_equals:
 * @self: a #GtkBitset
 * @other: another #GtkBitset
 *
 * Checks whether @self and @other contain the same values.
 *
 * Returns: %TRUE if the sets are equal
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_equals(const GtkBitset *self, const GtkBitset *other);
/**
 * gtk_bitset_get_size:
 * @self: a #GtkBitset
 *
 * Returns the number of values in @self.
 *
 * Returns: the number of values
 *
 * Since: 4.0
 */
DTK_PUBLIC guint64 gtk_bitset_get_size(const GtkBitset *self);
/**
 * gtk_bitset_get_size_in_range:
 * @self: a #GtkBitset
 * @first: the first value
 * @last: the last value
 *
 * Returns the number of values in @self between @first and @last.
 *
 * Returns: the number of values in the range
 *
 * Since: 4.0
 */
DTK_PUBLIC guint64 gtk_bitset_get_size_in_range(const GtkBitset *self, guint first, guint last);
/**
 * gtk_bitset_get_nth:
 * @self: a #GtkBitset
 * @nth: the index of the value to return
 *
 * Returns the @nth value in @self.
 *
 * Returns: the @nth value, or %0 when out of range
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_bitset_get_nth(const GtkBitset *self, guint nth);
/**
 * gtk_bitset_get_minimum:
 * @self: a #GtkBitset
 *
 * Returns the smallest value in @self.
 *
 * Returns: the smallest value, or %G_MAXUINT when empty
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_bitset_get_minimum(const GtkBitset *self);
/**
 * gtk_bitset_get_maximum:
 * @self: a #GtkBitset
 *
 * Returns the largest value in @self.
 *
 * Returns: the largest value, or %G_MAXUINT when empty
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_bitset_get_maximum(const GtkBitset *self);
/**
 * gtk_bitset_new_empty:
 *
 * Creates a new empty bitset.
 *
 * Returns: (transfer full): a new #GtkBitset
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBitset *gtk_bitset_new_empty(void);
/**
 * gtk_bitset_copy:
 * @self: a #GtkBitset
 *
 * Creates a copy of @self.
 *
 * Returns: (transfer full): a new #GtkBitset
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBitset *gtk_bitset_copy(const GtkBitset *self);
/**
 * gtk_bitset_new_range:
 * @start: the first value
 * @n_items: the number of values
 *
 * Creates a bitset containing @n_items values starting at @start.
 *
 * Returns: (transfer full): a new #GtkBitset
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBitset *gtk_bitset_new_range(guint start, guint n_items);
/**
 * gtk_bitset_remove_all:
 * @self: a #GtkBitset
 *
 * Removes all values from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_remove_all(GtkBitset *self);
/**
 * gtk_bitset_add:
 * @self: a #GtkBitset
 * @value: the value to add
 *
 * Adds @value to @self.
 *
 * Returns: %TRUE if @value was not already present
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_add(GtkBitset *self, guint value);
/**
 * gtk_bitset_remove:
 * @self: a #GtkBitset
 * @value: the value to remove
 *
 * Removes @value from @self.
 *
 * Returns: %TRUE if @value was present
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_remove(GtkBitset *self, guint value);
/**
 * gtk_bitset_add_range:
 * @self: a #GtkBitset
 * @start: the first value
 * @n_items: the number of values
 *
 * Adds all values from @start to @start + @n_items - 1 to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_add_range(GtkBitset *self, guint start, guint n_items);
/**
 * gtk_bitset_remove_range:
 * @self: a #GtkBitset
 * @start: the first value
 * @n_items: the number of values
 *
 * Removes all values from @start to @start + @n_items - 1 from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_remove_range(GtkBitset *self, guint start, guint n_items);
/**
 * gtk_bitset_add_range_closed:
 * @self: a #GtkBitset
 * @first: the first value
 * @last: the last value
 *
 * Adds all values from @first to @last inclusive to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_add_range_closed(GtkBitset *self, guint first, guint last);
/**
 * gtk_bitset_remove_range_closed:
 * @self: a #GtkBitset
 * @first: the first value
 * @last: the last value
 *
 * Removes all values from @first to @last inclusive from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_remove_range_closed(GtkBitset *self, guint first, guint last);
/**
 * gtk_bitset_add_rectangle:
 * @self: a #GtkBitset
 * @start: the first value
 * @width: the width of the rectangle
 * @height: the height of the rectangle
 * @stride: the stride between rows
 *
 * Adds the values of a rectangle to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_add_rectangle(GtkBitset *self, guint start, guint width, guint height,
					  guint stride);
/**
 * gtk_bitset_remove_rectangle:
 * @self: a #GtkBitset
 * @start: the first value
 * @width: the width of the rectangle
 * @height: the height of the rectangle
 * @stride: the stride between rows
 *
 * Removes the values of a rectangle from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_remove_rectangle(GtkBitset *self, guint start, guint width,
					    guint height, guint stride);
/**
 * gtk_bitset_union:
 * @self: a #GtkBitset
 * @other: another #GtkBitset
 *
 * Adds all values of @other to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_union(GtkBitset *self, const GtkBitset *other);
/**
 * gtk_bitset_intersect:
 * @self: a #GtkBitset
 * @other: another #GtkBitset
 *
 * Removes all values from @self that are not in @other.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_intersect(GtkBitset *self, const GtkBitset *other);
/**
 * gtk_bitset_subtract:
 * @self: a #GtkBitset
 * @other: another #GtkBitset
 *
 * Removes all values from @self that are present in @other.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_subtract(GtkBitset *self, const GtkBitset *other);
/**
 * gtk_bitset_difference:
 * @self: a #GtkBitset
 * @other: another #GtkBitset
 *
 * Sets @self to the symmetric difference of @self and @other.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_difference(GtkBitset *self, const GtkBitset *other);
/**
 * gtk_bitset_shift_left:
 * @self: a #GtkBitset
 * @amount: the shift amount
 *
 * Adds @amount to all values in @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_shift_left(GtkBitset *self, guint amount);
/**
 * gtk_bitset_shift_right:
 * @self: a #GtkBitset
 * @amount: the shift amount
 *
 * Subtracts @amount from all values in @self, removing values below 0.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_shift_right(GtkBitset *self, guint amount);
/**
 * gtk_bitset_splice:
 * @self: a #GtkBitset
 * @position: the position of the splice
 * @removed: the number of values to remove
 * @added: the number of values to add
 *
 * Removes @removed values starting at @position and adds @added values at
 * @position, shifting values after the splice accordingly.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_bitset_splice(GtkBitset *self, guint position, guint removed, guint added);

/**
 * GtkBitsetIter:
 * @private_data: private data
 *
 * Iterates over the elements of a #GtkBitset. This is an opaque,
 * stack-allocated struct.
 *
 * Since: 4.0
 */
struct _GtkBitsetIter {
	gpointer private_data[10];
};
/**
 * GTK_TYPE_BITSET_ITER:
 *
 * Gets the #GType of #GtkBitsetIter.
 *
 * Since: 4.6
 */
#define GTK_TYPE_BITSET_ITER (gtk_bitset_iter_get_type())
/**
 * gtk_bitset_iter_get_type:
 *
 * Returns the #GType identifier for #GtkBitsetIter.
 *
 * Returns: the #GType of #GtkBitsetIter
 *
 * Since: 4.6
 */
DTK_PUBLIC GType gtk_bitset_iter_get_type(void);
/**
 * gtk_bitset_iter_init_first:
 * @iter: a #GtkBitsetIter
 * @set: a #GtkBitset
 * @value: (out) (optional): the first value
 *
 * Initializes @iter to point to the first value in @set.
 *
 * Returns: %TRUE if there was a value
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_iter_init_first(GtkBitsetIter *iter, const GtkBitset *set,
					       guint *value);
/**
 * gtk_bitset_iter_init_last:
 * @iter: a #GtkBitsetIter
 * @set: a #GtkBitset
 * @value: (out) (optional): the last value
 *
 * Initializes @iter to point to the last value in @set.
 *
 * Returns: %TRUE if there was a value
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_iter_init_last(GtkBitsetIter *iter, const GtkBitset *set,
					      guint *value);
/**
 * gtk_bitset_iter_init_at:
 * @iter: a #GtkBitsetIter
 * @set: a #GtkBitset
 * @target: the target value
 * @value: (out) (optional): the found value
 *
 * Initializes @iter to point to the first value at or after @target.
 *
 * Returns: %TRUE if a value was found
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_iter_init_at(GtkBitsetIter *iter, const GtkBitset *set,
					    guint target, guint *value);
/**
 * gtk_bitset_iter_next:
 * @iter: a #GtkBitsetIter
 * @value: (out) (optional): the next value
 *
 * Advances @iter to the next value.
 *
 * Returns: %TRUE if there was a next value
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_iter_next(GtkBitsetIter *iter, guint *value);
/**
 * gtk_bitset_iter_previous:
 * @iter: a #GtkBitsetIter
 * @value: (out) (optional): the previous value
 *
 * Moves @iter to the previous value.
 *
 * Returns: %TRUE if there was a previous value
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_iter_previous(GtkBitsetIter *iter, guint *value);
/**
 * gtk_bitset_iter_get_value:
 * @iter: a #GtkBitsetIter
 *
 * Returns the value @iter points to.
 *
 * Returns: the current value
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_bitset_iter_get_value(const GtkBitsetIter *iter);
/**
 * gtk_bitset_iter_is_valid:
 * @iter: a #GtkBitsetIter
 *
 * Checks whether @iter points to a valid value.
 *
 * Returns: %TRUE if valid
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_bitset_iter_is_valid(const GtkBitsetIter *iter);

G_END_DECLS

#endif /* __GTK_BITSET_H__ */
