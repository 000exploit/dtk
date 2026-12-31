/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkTextIter text buffer iterator. */
#ifndef __GTK_TEXT_ITER_H__
#define __GTK_TEXT_ITER_H__

#include <glib.h>

/**
 * SECTION:gtktextiter
 * @title: Text Iterators
 * @short_description: Iterator over positions in a text buffer
 *
 * A #GtkTextIter represents a character position between two characters in a
 * #GtkTextBuffer. Iterators are obtained from buffer functions and remain
 * valid as plain offset values in DTK.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkTextSearchFlags:
 * @GTK_TEXT_SEARCH_VISIBLE_ONLY: search only visible text
 * @GTK_TEXT_SEARCH_TEXT_ONLY: search only text
 * @GTK_TEXT_SEARCH_CASE_INSENSITIVE: ignore case
 *
 * Flags affecting text searches.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_TEXT_SEARCH_VISIBLE_ONLY = 1 << 0,
	GTK_TEXT_SEARCH_TEXT_ONLY = 1 << 1,
	GTK_TEXT_SEARCH_CASE_INSENSITIVE = 1 << 2
} GtkTextSearchFlags;

/**
 * GtkTextBuffer:
 *
 * Forward declaration of the text buffer type.
 *
 * Since: 4.0
 */
typedef struct _GtkTextBuffer GtkTextBuffer;

/**
 * GtkTextIter:
 * @dummy1: private buffer pointer
 * @dummy2: reserved
 * @dummy3: private character offset
 * @dummy4: reserved
 * @dummy5: reserved
 * @dummy6: reserved
 * @dummy7: reserved
 * @dummy8: reserved
 * @dummy9: reserved
 * @dummy10: reserved
 * @dummy11: reserved
 * @dummy12: reserved
 * @dummy13: reserved
 * @dummy14: reserved
 *
 * Iterator representing a position in a #GtkTextBuffer. Treat the fields as
 * opaque; initialize it with gtk_text_buffer_get_iter_at_offset() and
 * friends.
 *
 * Since: 4.0
 */
typedef struct _GtkTextIter {
	gpointer dummy1;
	gpointer dummy2;
	int dummy3;
	int dummy4;
	int dummy5;
	int dummy6;
	int dummy7;
	int dummy8;
	gpointer dummy9;
	gpointer dummy10;
	int dummy11;
	int dummy12;
	int dummy13;
	gpointer dummy14;
} GtkTextIter;

/**
 * gtk_text_iter_get_buffer:
 * @iter: a #GtkTextIter
 *
 * Returns the buffer this iterator refers to.
 *
 * Returns: (transfer none) (nullable): the #GtkTextBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextBuffer *gtk_text_iter_get_buffer(const GtkTextIter *iter);
/**
 * gtk_text_iter_copy:
 * @iter: a #GtkTextIter
 *
 * Copies @iter into a newly allocated iterator.
 *
 * Returns: (transfer full): the copy
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextIter *gtk_text_iter_copy(const GtkTextIter *iter);
/**
 * gtk_text_iter_free:
 * @iter: (nullable): an iterator
 *
 * Frees an iterator allocated with gtk_text_iter_copy().
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_free(GtkTextIter *iter);
/**
 * gtk_text_iter_assign:
 * @iter: a #GtkTextIter
 * @other: the source iterator
 *
 * Copies the value of @other into @iter.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_assign(GtkTextIter *iter, const GtkTextIter *other);
/**
 * gtk_text_iter_get_offset:
 * @iter: a #GtkTextIter
 *
 * Returns the character offset of @iter.
 *
 * Returns: the offset
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_get_offset(const GtkTextIter *iter);
/**
 * gtk_text_iter_get_line:
 * @iter: a #GtkTextIter
 *
 * Returns the line containing @iter.
 *
 * Returns: the line number
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_get_line(const GtkTextIter *iter);
/**
 * gtk_text_iter_get_line_offset:
 * @iter: a #GtkTextIter
 *
 * Returns the character offset from the start of the line.
 *
 * Returns: the line offset
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_get_line_offset(const GtkTextIter *iter);
/**
 * gtk_text_iter_get_line_index:
 * @iter: a #GtkTextIter
 *
 * Returns the byte offset from the start of the line.
 *
 * Returns: the byte index
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_get_line_index(const GtkTextIter *iter);
/**
 * gtk_text_iter_get_char:
 * @iter: a #GtkTextIter
 *
 * Returns the Unicode character at @iter, or 0 at the end.
 *
 * Returns: the character
 *
 * Since: 4.0
 */
DTK_PUBLIC gunichar gtk_text_iter_get_char(const GtkTextIter *iter);
/**
 * gtk_text_iter_get_slice:
 * @start: the start iterator
 * @end: the end iterator
 *
 * Returns the text between @start and @end.
 *
 * Returns: (transfer full): the slice
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_text_iter_get_slice(const GtkTextIter *start, const GtkTextIter *end);
/**
 * gtk_text_iter_get_text:
 * @start: the start iterator
 * @end: the end iterator
 *
 * Returns the text between @start and @end.
 *
 * Returns: (transfer full): the text
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_text_iter_get_text(const GtkTextIter *start, const GtkTextIter *end);
/**
 * gtk_text_iter_get_chars_in_line:
 * @iter: a #GtkTextIter
 *
 * Returns the number of characters in the line.
 *
 * Returns: the character count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_get_chars_in_line(const GtkTextIter *iter);
/**
 * gtk_text_iter_get_bytes_in_line:
 * @iter: a #GtkTextIter
 *
 * Returns the number of bytes in the line.
 *
 * Returns: the byte count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_get_bytes_in_line(const GtkTextIter *iter);
/**
 * gtk_text_iter_starts_line:
 * @iter: a #GtkTextIter
 *
 * Returns whether @iter is at the start of a line.
 *
 * Returns: %TRUE at line start
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_starts_line(const GtkTextIter *iter);
/**
 * gtk_text_iter_ends_line:
 * @iter: a #GtkTextIter
 *
 * Returns whether @iter is at the end of a line.
 *
 * Returns: %TRUE at line end
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_ends_line(const GtkTextIter *iter);
/**
 * gtk_text_iter_is_start:
 * @iter: a #GtkTextIter
 *
 * Returns whether @iter is the start of the buffer.
 *
 * Returns: %TRUE at buffer start
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_is_start(const GtkTextIter *iter);
/**
 * gtk_text_iter_is_end:
 * @iter: a #GtkTextIter
 *
 * Returns whether @iter is the end of the buffer.
 *
 * Returns: %TRUE at buffer end
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_is_end(const GtkTextIter *iter);
/**
 * gtk_text_iter_forward_char:
 * @iter: a #GtkTextIter
 *
 * Moves @iter one character forward.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_forward_char(GtkTextIter *iter);
/**
 * gtk_text_iter_backward_char:
 * @iter: a #GtkTextIter
 *
 * Moves @iter one character backward.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_backward_char(GtkTextIter *iter);
/**
 * gtk_text_iter_forward_chars:
 * @iter: a #GtkTextIter
 * @count: number of characters
 *
 * Moves @iter @count characters forward.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_forward_chars(GtkTextIter *iter, int count);
/**
 * gtk_text_iter_backward_chars:
 * @iter: a #GtkTextIter
 * @count: number of characters
 *
 * Moves @iter @count characters backward.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_backward_chars(GtkTextIter *iter, int count);
/**
 * gtk_text_iter_forward_line:
 * @iter: a #GtkTextIter
 *
 * Moves @iter to the start of the next line.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_forward_line(GtkTextIter *iter);
/**
 * gtk_text_iter_backward_line:
 * @iter: a #GtkTextIter
 *
 * Moves @iter to the start of the previous line.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_backward_line(GtkTextIter *iter);
/**
 * gtk_text_iter_forward_to_line_end:
 * @iter: a #GtkTextIter
 *
 * Moves @iter to the end of its line.
 *
 * Returns: %TRUE if moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_forward_to_line_end(GtkTextIter *iter);
/**
 * gtk_text_iter_forward_to_end:
 * @iter: a #GtkTextIter
 *
 * Moves @iter to the buffer end.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_forward_to_end(GtkTextIter *iter);
/**
 * gtk_text_iter_set_offset:
 * @iter: a #GtkTextIter
 * @char_offset: the character offset
 *
 * Moves @iter to @char_offset.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_set_offset(GtkTextIter *iter, int char_offset);
/**
 * gtk_text_iter_set_line:
 * @iter: a #GtkTextIter
 * @line_number: the line number
 *
 * Moves @iter to the start of @line_number.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_set_line(GtkTextIter *iter, int line_number);
/**
 * gtk_text_iter_set_line_offset:
 * @iter: a #GtkTextIter
 * @char_on_line: the character offset within the line
 *
 * Moves @iter within its line.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_set_line_offset(GtkTextIter *iter, int char_on_line);
/**
 * gtk_text_iter_equal:
 * @lhs: an iterator
 * @rhs: an iterator
 *
 * Returns whether two iterators point to the same position.
 *
 * Returns: %TRUE if equal
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_equal(const GtkTextIter *lhs, const GtkTextIter *rhs);
/**
 * gtk_text_iter_compare:
 * @lhs: an iterator
 * @rhs: an iterator
 *
 * Compares two iterators.
 *
 * Returns: negative, zero or positive
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_iter_compare(const GtkTextIter *lhs, const GtkTextIter *rhs);
/**
 * gtk_text_iter_order:
 * @first: an iterator
 * @second: another iterator
 *
 * Swaps @first and @second when @first is after @second.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_iter_order(GtkTextIter *first, GtkTextIter *second);

/**
 * gtk_text_iter_forward_search:
 * @iter: start position
 * @str: search string
 * @flags: search flags
 * @match_start: (out) (optional): start of the match
 * @match_end: (out) (optional): end of the match
 * @limit: (nullable): upper bound for the search
 *
 * Searches forward from @iter for @str.
 *
 * Returns: %TRUE if a match was found
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_forward_search(const GtkTextIter *iter, const char *str,
						 GtkTextSearchFlags flags,
						 GtkTextIter *match_start, GtkTextIter *match_end,
						 const GtkTextIter *limit);

G_END_DECLS

#endif /* __GTK_TEXT_ITER_H__ */
