/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkTextBuffer plain-text buffer. */
#ifndef __GTK_TEXT_BUFFER_H__
#define __GTK_TEXT_BUFFER_H__

#include <gtk/gtktextiter.h>
#include <gtk/gtktextmark.h>
#include <gtk/gtktexttagtable.h>

/**
 * SECTION:gtktextbuffer
 * @title: Text Buffers
 * @short_description: Plain text buffer for GtkTextView
 *
 * #GtkTextBuffer stores UTF-8 text with character-offset iterators, insert
 * and selection marks, selection state and modified tracking. It emits
 * ::changed, ::modified-changed, ::mark-set and ::mark-deleted signals.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_TEXT_BUFFER:
 *
 * Gets the #GType of #GtkTextBuffer.
 *
 * Since: 4.0
 */
#define GTK_TYPE_TEXT_BUFFER (gtk_text_buffer_get_type())
/**
 * gtk_text_buffer_get_type:
 *
 * Returns the #GType identifier for #GtkTextBuffer.
 *
 * Returns: the #GType of #GtkTextBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_text_buffer_get_type(void);
/**
 * GtkTextBuffer:
 *
 * Plain-text buffer with marks, selection and minimal tag support.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkTextBuffer, gtk_text_buffer, GTK, TEXT_BUFFER, GObject)

/**
 * GtkTextBufferClass:
 * @parent_class: parent class
 * @insert_text: vfunc called when text is inserted
 * @delete_range: vfunc called when a range is deleted
 *
 * Class structure for #GtkTextBuffer.  The insert/delete vfuncs match the
 * upstream signatures so Vala/C subclasses can intercept edits.
 *
 * Since: 4.0
 */
struct _GtkTextBufferClass {
	GObjectClass parent_class;

	void (*insert_text)(GtkTextBuffer *buffer, GtkTextIter *location, char *text, int len);
	void (*delete_range)(GtkTextBuffer *buffer, GtkTextIter *start, GtkTextIter *end);
};

/**
 * gtk_text_buffer_new:
 * @table: (nullable): a #GtkTextTagTable or %NULL
 *
 * Creates a new #GtkTextBuffer.
 *
 * Returns: (transfer full): a new #GtkTextBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextBuffer *gtk_text_buffer_new(GtkTextTagTable *table);
/**
 * gtk_text_buffer_get_tag_table:
 * @buffer: a #GtkTextBuffer
 *
 * Returns the tag table of @buffer.
 *
 * Returns: (transfer none): the #GtkTextTagTable
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextTagTable *gtk_text_buffer_get_tag_table(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_get_line_count:
 * @buffer: a #GtkTextBuffer
 *
 * Returns the number of lines in @buffer.
 *
 * Returns: the line count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_buffer_get_line_count(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_get_char_count:
 * @buffer: a #GtkTextBuffer
 *
 * Returns the number of characters in @buffer.
 *
 * Returns: the character count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_buffer_get_char_count(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_set_text:
 * @buffer: a #GtkTextBuffer
 * @text: the new text
 * @len: length in bytes, or -1 for NUL-terminated text
 *
 * Replaces the contents of @buffer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_set_text(GtkTextBuffer *buffer, const char *text, int len);
/**
 * gtk_text_buffer_insert:
 * @buffer: a #GtkTextBuffer
 * @iter: (inout): insertion position, updated to the end of inserted text
 * @text: the text to insert
 * @len: length in bytes, or -1
 *
 * Inserts @text at @iter.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_insert(GtkTextBuffer *buffer, GtkTextIter *iter,
				       const char *text, int len);
/**
 * gtk_text_buffer_insert_at_cursor:
 * @buffer: a #GtkTextBuffer
 * @text: the text to insert
 * @len: length in bytes, or -1
 *
 * Inserts @text at the cursor, replacing any selection.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_insert_at_cursor(GtkTextBuffer *buffer, const char *text,
						 int len);
/**
 * gtk_text_buffer_insert_interactive:
 * @buffer: a #GtkTextBuffer
 * @iter: (inout): insertion position
 * @text: the text to insert
 * @len: length in bytes, or -1
 * @default_editable: default editability
 *
 * Inserts @text when @buffer is editable.
 *
 * Returns: %TRUE if inserted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_insert_interactive(GtkTextBuffer *buffer,
						       GtkTextIter *iter, const char *text,
						       int len, gboolean default_editable);
/**
 * gtk_text_buffer_insert_interactive_at_cursor:
 * @buffer: a #GtkTextBuffer
 * @text: the text to insert
 * @len: length in bytes, or -1
 * @default_editable: default editability
 *
 * Inserts @text at the cursor when editable.
 *
 * Returns: %TRUE if inserted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_insert_interactive_at_cursor(GtkTextBuffer *buffer,
								 const char *text, int len,
								 gboolean default_editable);
/**
 * gtk_text_buffer_delete:
 * @buffer: a #GtkTextBuffer
 * @start: (inout): range start
 * @end: (inout): range end
 *
 * Deletes the text between @start and @end.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_delete(GtkTextBuffer *buffer, GtkTextIter *start,
				       GtkTextIter *end);
/**
 * gtk_text_buffer_delete_interactive:
 * @buffer: a #GtkTextBuffer
 * @start_iter: (inout): range start
 * @end_iter: (inout): range end
 * @default_editable: default editability
 *
 * Deletes a range when editable.
 *
 * Returns: %TRUE if deleted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_delete_interactive(GtkTextBuffer *buffer,
						       GtkTextIter *start_iter,
						       GtkTextIter *end_iter,
						       gboolean default_editable);
/**
 * gtk_text_buffer_backspace:
 * @buffer: a #GtkTextBuffer
 * @iter: (inout): cursor position
 * @interactive: whether to honour editability
 * @default_editable: default editability
 *
 * Deletes the character before @iter.
 *
 * Returns: %TRUE if deleted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_backspace(GtkTextBuffer *buffer, GtkTextIter *iter,
					      gboolean interactive, gboolean default_editable);
/**
 * gtk_text_buffer_get_text:
 * @buffer: a #GtkTextBuffer
 * @start: range start
 * @end: range end
 * @include_hidden_chars: ignored in DTK
 *
 * Returns a copy of the text between @start and @end.
 *
 * Returns: (transfer full): the text
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_text_buffer_get_text(GtkTextBuffer *buffer, const GtkTextIter *start,
					  const GtkTextIter *end, gboolean include_hidden_chars);
/**
 * gtk_text_buffer_get_slice:
 * @buffer: a #GtkTextBuffer
 * @start: range start
 * @end: range end
 * @include_hidden_chars: ignored in DTK
 *
 * Returns a copy of the slice between @start and @end.
 *
 * Returns: (transfer full): the slice
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_text_buffer_get_slice(GtkTextBuffer *buffer, const GtkTextIter *start,
					   const GtkTextIter *end,
					   gboolean include_hidden_chars);
/**
 * gtk_text_buffer_get_bounds:
 * @buffer: a #GtkTextBuffer
 * @start: (out): start iterator
 * @end: (out): end iterator
 *
 * Returns iterators at the start and end of @buffer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_get_bounds(GtkTextBuffer *buffer, GtkTextIter *start,
					   GtkTextIter *end);
/**
 * gtk_text_buffer_get_start_iter:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): start iterator
 *
 * Initializes @iter at the buffer start.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_get_start_iter(GtkTextBuffer *buffer, GtkTextIter *iter);
/**
 * gtk_text_buffer_get_end_iter:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): end iterator
 *
 * Initializes @iter at the buffer end.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_get_end_iter(GtkTextBuffer *buffer, GtkTextIter *iter);
/**
 * gtk_text_buffer_get_iter_at_offset:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): iterator
 * @char_offset: character offset
 *
 * Initializes @iter at @char_offset, clamped to the buffer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_get_iter_at_offset(GtkTextBuffer *buffer, GtkTextIter *iter,
						   int char_offset);
/**
 * gtk_text_buffer_get_iter_at_line:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): iterator
 * @line_number: line number
 *
 * Initializes @iter at the start of @line_number.
 *
 * Returns: %TRUE if the line exists
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_get_iter_at_line(GtkTextBuffer *buffer,
						     GtkTextIter *iter, int line_number);
/**
 * gtk_text_buffer_get_iter_at_line_offset:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): iterator
 * @line_number: line number
 * @char_offset: character offset within the line
 *
 * Initializes @iter at a character offset within a line.
 *
 * Returns: %TRUE if the exact position exists
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_get_iter_at_line_offset(GtkTextBuffer *buffer,
							    GtkTextIter *iter,
							    int line_number, int char_offset);
/**
 * gtk_text_buffer_get_iter_at_line_index:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): iterator
 * @line_number: line number
 * @byte_index: byte index within the line
 *
 * Initializes @iter at a byte index within a line.
 *
 * Returns: %TRUE if the exact position exists
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_get_iter_at_line_index(GtkTextBuffer *buffer,
							   GtkTextIter *iter,
							   int line_number, int byte_index);
/**
 * gtk_text_buffer_get_iter_at_mark:
 * @buffer: a #GtkTextBuffer
 * @iter: (out): iterator
 * @mark: a #GtkTextMark
 *
 * Initializes @iter at the position of @mark.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_get_iter_at_mark(GtkTextBuffer *buffer, GtkTextIter *iter,
						 GtkTextMark *mark);
/**
 * gtk_text_buffer_get_modified:
 * @buffer: a #GtkTextBuffer
 *
 * Returns the modified flag of @buffer.
 *
 * Returns: %TRUE if modified
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_get_modified(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_set_modified:
 * @buffer: a #GtkTextBuffer
 * @setting: the modified flag
 *
 * Sets the modified flag, emitting ::modified-changed when it flips.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_set_modified(GtkTextBuffer *buffer, gboolean setting);
/**
 * gtk_text_buffer_get_has_selection:
 * @buffer: a #GtkTextBuffer
 *
 * Returns whether @buffer has a non-empty selection.
 *
 * Returns: %TRUE if there is a selection
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_get_has_selection(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_get_selection_bounds:
 * @buffer: a #GtkTextBuffer
 * @start: (out): selection start
 * @end: (out): selection end
 *
 * Returns the selection bounds, ordered start to end.
 *
 * Returns: %TRUE if there is a selection
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_get_selection_bounds(GtkTextBuffer *buffer,
							 GtkTextIter *start,
							 GtkTextIter *end);
/**
 * gtk_text_buffer_select_range:
 * @buffer: a #GtkTextBuffer
 * @ins: the insert mark position
 * @bound: the selection bound position
 *
 * Sets the selection to the range between @ins and @bound.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_select_range(GtkTextBuffer *buffer, const GtkTextIter *ins,
					     const GtkTextIter *bound);
/**
 * gtk_text_buffer_place_cursor:
 * @buffer: a #GtkTextBuffer
 * @where: the new cursor position
 *
 * Places the cursor at @where and clears the selection.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_place_cursor(GtkTextBuffer *buffer, const GtkTextIter *where);
/**
 * gtk_text_buffer_delete_selection:
 * @buffer: a #GtkTextBuffer
 * @interactive: whether to honour editability
 * @default_editable: default editability
 *
 * Deletes the selected text.
 *
 * Returns: %TRUE if deleted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_buffer_delete_selection(GtkTextBuffer *buffer, gboolean interactive,
						     gboolean default_editable);
/**
 * gtk_text_buffer_create_mark:
 * @buffer: a #GtkTextBuffer
 * @mark_name: (nullable): the mark name
 * @where: (nullable): the initial position
 * @left_gravity: whether the mark has left gravity
 *
 * Creates a mark attached to @buffer.
 *
 * Returns: (transfer none): the new #GtkTextMark
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextMark *gtk_text_buffer_create_mark(GtkTextBuffer *buffer,
						    const char *mark_name,
						    const GtkTextIter *where,
						    gboolean left_gravity);
/**
 * gtk_text_buffer_add_mark:
 * @buffer: a #GtkTextBuffer
 * @mark: a #GtkTextMark
 * @where: the initial position
 *
 * Attaches an existing mark to @buffer. The buffer takes a reference.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_add_mark(GtkTextBuffer *buffer, GtkTextMark *mark,
					 const GtkTextIter *where);
/**
 * gtk_text_buffer_get_mark:
 * @buffer: a #GtkTextBuffer
 * @name: the mark name
 *
 * Looks up a mark by name.
 *
 * Returns: (transfer none) (nullable): the #GtkTextMark
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextMark *gtk_text_buffer_get_mark(GtkTextBuffer *buffer, const char *name);
/**
 * gtk_text_buffer_get_insert:
 * @buffer: a #GtkTextBuffer
 *
 * Returns the insert mark of @buffer.
 *
 * Returns: (transfer none): the insert mark
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextMark *gtk_text_buffer_get_insert(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_get_selection_bound:
 * @buffer: a #GtkTextBuffer
 *
 * Returns the selection bound mark of @buffer.
 *
 * Returns: (transfer none): the selection bound mark
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextMark *gtk_text_buffer_get_selection_bound(GtkTextBuffer *buffer);
/**
 * gtk_text_buffer_move_mark:
 * @buffer: a #GtkTextBuffer
 * @mark: a #GtkTextMark
 * @where: the new position
 *
 * Moves @mark to @where.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_move_mark(GtkTextBuffer *buffer, GtkTextMark *mark,
					  const GtkTextIter *where);
/**
 * gtk_text_buffer_delete_mark:
 * @buffer: a #GtkTextBuffer
 * @mark: a #GtkTextMark
 *
 * Deletes @mark from @buffer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_delete_mark(GtkTextBuffer *buffer, GtkTextMark *mark);
/**
 * gtk_text_buffer_move_mark_by_name:
 * @buffer: a #GtkTextBuffer
 * @name: the mark name
 * @where: the new position
 *
 * Moves the named mark to @where.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_move_mark_by_name(GtkTextBuffer *buffer, const char *name,
						  const GtkTextIter *where);
/**
 * gtk_text_buffer_delete_mark_by_name:
 * @buffer: a #GtkTextBuffer
 * @name: the mark name
 *
 * Deletes the named mark.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_delete_mark_by_name(GtkTextBuffer *buffer, const char *name);

/**
 * gtk_text_buffer_create_tag:
 * @buffer: a #GtkTextBuffer
 * @tag_name: (nullable): name of the new tag
 * @first_property_name: (nullable): first property name
 * @...: property name/value pairs, terminated by %NULL
 *
 * Creates a #GtkTextTag and adds it to the buffer's tag table.
 *
 * Returns: (transfer none): the new tag
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextTag *gtk_text_buffer_create_tag(GtkTextBuffer *buffer, const char *tag_name,
						  const char *first_property_name, ...);

/**
 * gtk_text_buffer_apply_tag:
 * @buffer: a #GtkTextBuffer
 * @tag: a #GtkTextTag
 * @start: start of the range
 * @end: end of the range
 *
 * Applies @tag to the range [@start, @end).  DTK retains tag metadata but
 * does not render rich text attributes yet.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_apply_tag(GtkTextBuffer *buffer, GtkTextTag *tag,
					  const GtkTextIter *start, const GtkTextIter *end);

/**
 * gtk_text_buffer_remove_tag:
 * @buffer: a #GtkTextBuffer
 * @tag: a #GtkTextTag
 * @start: start of the range
 * @end: end of the range
 *
 * Removes @tag from the range [@start, @end).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_remove_tag(GtkTextBuffer *buffer, GtkTextTag *tag,
					   const GtkTextIter *start, const GtkTextIter *end);

/**
 * gtk_text_buffer_apply_tag_by_name:
 * @buffer: a #GtkTextBuffer
 * @name: name of a tag in the buffer's tag table
 * @start: start of range
 * @end: end of range
 *
 * Applies the tag named @name to the range [@start, @end).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_apply_tag_by_name(GtkTextBuffer *buffer, const char *name,
						   const GtkTextIter *start,
						   const GtkTextIter *end);

/**
 * gtk_text_buffer_remove_tag_by_name:
 * @buffer: a #GtkTextBuffer
 * @name: name of a tag in the buffer's tag table
 * @start: start of range
 * @end: end of range
 *
 * Removes the tag named @name from the range [@start, @end).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_remove_tag_by_name(GtkTextBuffer *buffer, const char *name,
						    const GtkTextIter *start,
						    const GtkTextIter *end);

/**
 * gtk_text_buffer_remove_all_tags:
 * @buffer: a #GtkTextBuffer
 * @start: start of range
 * @end: end of range
 *
 * Removes all tags from the range [@start, @end).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_remove_all_tags(GtkTextBuffer *buffer,
						 const GtkTextIter *start,
						 const GtkTextIter *end);

/**
 * gtk_text_iter_has_tag:
 * @iter: a #GtkTextIter
 * @tag: a #GtkTextTag
 *
 * Returns whether @tag is active at @iter.
 *
 * Returns: %TRUE if @tag applies at @iter
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_iter_has_tag(const GtkTextIter *iter, GtkTextTag *tag);

/**
 * gtk_text_iter_get_tags:
 * @iter: a #GtkTextIter
 *
 * Returns the tags active at @iter.
 *
 * Returns: (transfer container) (element-type GtkTextTag): a #GSList of tags
 *
 * Since: 4.0
 */
DTK_PUBLIC GSList *gtk_text_iter_get_tags(const GtkTextIter *iter);

/**
 * gtk_text_buffer_insert_with_tags:
 * @buffer: a #GtkTextBuffer
 * @iter: (inout): insertion position
 * @text: text to insert
 * @len: length in bytes, or -1
 * @first_tag: first tag to apply
 * @...: more tags, terminated by %NULL
 *
 * Inserts text and applies the given tags to the inserted range.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_insert_with_tags_by_name(GtkTextBuffer *buffer,
							    GtkTextIter *iter,
							    const char *text, int len,
							    const char *first_tag_name, ...);
DTK_PUBLIC void gtk_text_buffer_insert_with_tags(GtkTextBuffer *buffer, GtkTextIter *iter,
						 const char *text, int len, GtkTextTag *first_tag,
						 ...);

/**
 * gtk_text_buffer_begin_user_action:
 * @buffer: a #GtkTextBuffer
 *
 * Marks the start of a user action (nesting is tracked; undo is not
 * implemented).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_begin_user_action(GtkTextBuffer *buffer);

/**
 * gtk_text_buffer_end_user_action:
 * @buffer: a #GtkTextBuffer
 *
 * Marks the end of a user action.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_buffer_end_user_action(GtkTextBuffer *buffer);

G_END_DECLS

#endif /* __GTK_TEXT_BUFFER_H__ */
