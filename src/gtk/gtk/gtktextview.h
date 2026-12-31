/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkTextView multiline text widget. */
#ifndef __GTK_TEXT_VIEW_H__
#define __GTK_TEXT_VIEW_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtktextbuffer.h>

/**
 * SECTION:gtktextview
 * @title: Text View
 * @short_description: Multiline text editing widget
 *
 * #GtkTextView displays and edits a #GtkTextBuffer using the built-in bitmap
 * font. It supports multi-line layout, clipping, keyboard editing, cursor
 * movement, selection and simple scrolling offsets. Rich tags, Pango layout
 * and embedded widgets are not implemented.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkTextWindowType:
 * @GTK_TEXT_WINDOW_WIDGET: floating widget window
 * @GTK_TEXT_WINDOW_TEXT: text window
 * @GTK_TEXT_WINDOW_LEFT: left border window
 * @GTK_TEXT_WINDOW_RIGHT: right border window
 * @GTK_TEXT_WINDOW_TOP: top border window
 * @GTK_TEXT_WINDOW_BOTTOM: bottom border window
 *
 * Identifies the parts of a #GtkTextView.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_TEXT_WINDOW_WIDGET = 1,
	GTK_TEXT_WINDOW_TEXT,
	GTK_TEXT_WINDOW_LEFT,
	GTK_TEXT_WINDOW_RIGHT,
	GTK_TEXT_WINDOW_TOP,
	GTK_TEXT_WINDOW_BOTTOM
} GtkTextWindowType;

/**
 * GtkTextViewLayer:
 * @GTK_TEXT_VIEW_LAYER_BELOW_TEXT: below the text
 * @GTK_TEXT_VIEW_LAYER_ABOVE_TEXT: above the text
 *
 * Layers for custom text view drawing.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_TEXT_VIEW_LAYER_BELOW_TEXT,
	GTK_TEXT_VIEW_LAYER_ABOVE_TEXT
} GtkTextViewLayer;

/**
 * GtkTextExtendSelection:
 * @GTK_TEXT_EXTEND_SELECTION_WORD: select the current word
 * @GTK_TEXT_EXTEND_SELECTION_LINE: select the current line
 *
 * Granularity for selection extension.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_TEXT_EXTEND_SELECTION_WORD,
	GTK_TEXT_EXTEND_SELECTION_LINE
} GtkTextExtendSelection;

/**
 * GTK_TYPE_TEXT_VIEW:
 *
 * Gets the #GType of #GtkTextView.
 *
 * Since: 4.0
 */
#define GTK_TYPE_TEXT_VIEW (gtk_text_view_get_type())
/**
 * gtk_text_view_get_type:
 *
 * Returns the #GType identifier for #GtkTextView.
 *
 * Returns: the #GType of #GtkTextView
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_text_view_get_type(void);
/**
 * GtkTextView:
 *
 * Multiline text display and editing widget.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkTextView, gtk_text_view, GTK, TEXT_VIEW, GtkWidget)

/**
 * GtkTextViewClass:
 * @parent_class: parent class
 *
 * Class structure for #GtkTextView.
 *
 * Since: 4.0
 */
struct _GtkTextViewClass {
	GtkWidgetClass parent_class;
};

/**
 * gtk_text_view_new:
 *
 * Creates a new #GtkTextView with a fresh buffer.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_text_view_new(void);
/**
 * gtk_text_view_new_with_buffer:
 * @buffer: a #GtkTextBuffer
 *
 * Creates a new #GtkTextView displaying @buffer.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_text_view_new_with_buffer(GtkTextBuffer *buffer);
/**
 * gtk_text_view_set_buffer:
 * @text_view: a #GtkTextView
 * @buffer: (nullable): a #GtkTextBuffer
 *
 * Sets the buffer displayed by @text_view.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_buffer(GtkTextView *text_view, GtkTextBuffer *buffer);
/**
 * gtk_text_view_get_buffer:
 * @text_view: a #GtkTextView
 *
 * Returns the buffer displayed by @text_view.
 *
 * Returns: (transfer none): the #GtkTextBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextBuffer *gtk_text_view_get_buffer(GtkTextView *text_view);
/**
 * gtk_text_view_set_editable:
 * @text_view: a #GtkTextView
 * @setting: whether text can be edited
 *
 * Sets whether @text_view is editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_editable(GtkTextView *text_view, gboolean setting);
/**
 * gtk_text_view_get_editable:
 * @text_view: a #GtkTextView
 *
 * Returns whether @text_view is editable.
 *
 * Returns: %TRUE if editable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_editable(GtkTextView *text_view);
/**
 * gtk_text_view_set_cursor_visible:
 * @text_view: a #GtkTextView
 * @setting: whether the cursor is visible
 *
 * Sets whether the cursor is drawn when focused.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_cursor_visible(GtkTextView *text_view, gboolean setting);
/**
 * gtk_text_view_get_cursor_visible:
 * @text_view: a #GtkTextView
 *
 * Returns whether the cursor is visible.
 *
 * Returns: %TRUE if visible
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_cursor_visible(GtkTextView *text_view);
/**
 * gtk_text_view_set_wrap_mode:
 * @text_view: a #GtkTextView
 * @wrap_mode: the #GtkWrapMode
 *
 * Sets the line wrapping mode.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_wrap_mode(GtkTextView *text_view, GtkWrapMode wrap_mode);
/**
 * gtk_text_view_get_wrap_mode:
 * @text_view: a #GtkTextView
 *
 * Returns the line wrapping mode.
 *
 * Returns: the #GtkWrapMode
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWrapMode gtk_text_view_get_wrap_mode(GtkTextView *text_view);
/**
 * gtk_text_view_set_overwrite:
 * @text_view: a #GtkTextView
 * @overwrite: whether typed text overwrites
 *
 * Sets overwrite mode.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_overwrite(GtkTextView *text_view, gboolean overwrite);
/**
 * gtk_text_view_get_overwrite:
 * @text_view: a #GtkTextView
 *
 * Returns overwrite mode.
 *
 * Returns: %TRUE if overwrite is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_overwrite(GtkTextView *text_view);
/**
 * gtk_text_view_set_accepts_tab:
 * @text_view: a #GtkTextView
 * @accepts_tab: whether Tab inserts a tab character
 *
 * Sets whether Tab inserts a tab instead of moving focus.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_accepts_tab(GtkTextView *text_view, gboolean accepts_tab);
/**
 * gtk_text_view_get_accepts_tab:
 * @text_view: a #GtkTextView
 *
 * Returns whether Tab inserts a tab character.
 *
 * Returns: %TRUE if Tab is accepted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_accepts_tab(GtkTextView *text_view);
/**
 * gtk_text_view_set_pixels_above_lines:
 * @text_view: a #GtkTextView
 * @pixels_above_lines: pixels above each line
 *
 * Sets the space above each line.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_pixels_above_lines(GtkTextView *text_view,
						     int pixels_above_lines);
/**
 * gtk_text_view_get_pixels_above_lines:
 * @text_view: a #GtkTextView
 *
 * Returns the space above each line.
 *
 * Returns: the pixel count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_pixels_above_lines(GtkTextView *text_view);
/**
 * gtk_text_view_set_pixels_below_lines:
 * @text_view: a #GtkTextView
 * @pixels_below_lines: pixels below each line
 *
 * Sets the space below each line.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_pixels_below_lines(GtkTextView *text_view,
						     int pixels_below_lines);
/**
 * gtk_text_view_get_pixels_below_lines:
 * @text_view: a #GtkTextView
 *
 * Returns the space below each line.
 *
 * Returns: the pixel count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_pixels_below_lines(GtkTextView *text_view);
/**
 * gtk_text_view_set_pixels_inside_wrap:
 * @text_view: a #GtkTextView
 * @pixels_inside_wrap: pixels inside wrapped lines
 *
 * Sets the spacing inside wrapped lines (stored).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_pixels_inside_wrap(GtkTextView *text_view,
						     int pixels_inside_wrap);
/**
 * gtk_text_view_get_pixels_inside_wrap:
 * @text_view: a #GtkTextView
 *
 * Returns the spacing inside wrapped lines.
 *
 * Returns: the pixel count
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_pixels_inside_wrap(GtkTextView *text_view);
/**
 * gtk_text_view_set_justification:
 * @text_view: a #GtkTextView
 * @justification: the #GtkJustification
 *
 * Sets paragraph justification.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_justification(GtkTextView *text_view,
						GtkJustification justification);
/**
 * gtk_text_view_get_justification:
 * @text_view: a #GtkTextView
 *
 * Returns the justification.
 *
 * Returns: the #GtkJustification
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkJustification gtk_text_view_get_justification(GtkTextView *text_view);
/**
 * gtk_text_view_set_left_margin:
 * @text_view: a #GtkTextView
 * @left_margin: left margin in pixels
 *
 * Sets the left margin.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_left_margin(GtkTextView *text_view, int left_margin);
/**
 * gtk_text_view_get_left_margin:
 * @text_view: a #GtkTextView
 *
 * Returns the left margin.
 *
 * Returns: the margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_left_margin(GtkTextView *text_view);
/**
 * gtk_text_view_set_right_margin:
 * @text_view: a #GtkTextView
 * @right_margin: right margin in pixels
 *
 * Sets the right margin.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_right_margin(GtkTextView *text_view, int right_margin);
/**
 * gtk_text_view_get_right_margin:
 * @text_view: a #GtkTextView
 *
 * Returns the right margin.
 *
 * Returns: the margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_right_margin(GtkTextView *text_view);
/**
 * gtk_text_view_set_top_margin:
 * @text_view: a #GtkTextView
 * @top_margin: top margin in pixels
 *
 * Sets the top margin.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_top_margin(GtkTextView *text_view, int top_margin);
/**
 * gtk_text_view_get_top_margin:
 * @text_view: a #GtkTextView
 *
 * Returns the top margin.
 *
 * Returns: the margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_top_margin(GtkTextView *text_view);
/**
 * gtk_text_view_set_bottom_margin:
 * @text_view: a #GtkTextView
 * @bottom_margin: bottom margin in pixels
 *
 * Sets the bottom margin.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_bottom_margin(GtkTextView *text_view, int bottom_margin);
/**
 * gtk_text_view_get_bottom_margin:
 * @text_view: a #GtkTextView
 *
 * Returns the bottom margin.
 *
 * Returns: the margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_view_get_bottom_margin(GtkTextView *text_view);
/**
 * gtk_text_view_set_monospace:
 * @text_view: a #GtkTextView
 * @monospace: whether to request monospace styling
 *
 * Toggles the `.monospace` CSS class.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_monospace(GtkTextView *text_view, gboolean monospace);
/**
 * gtk_text_view_get_monospace:
 * @text_view: a #GtkTextView
 *
 * Returns whether `.monospace` styling is requested.
 *
 * Returns: %TRUE if monospace
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_monospace(GtkTextView *text_view);
/**
 * gtk_text_view_set_input_purpose:
 * @text_view: a #GtkTextView
 * @purpose: the #GtkInputPurpose
 *
 * Sets the input purpose (stored).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_input_purpose(GtkTextView *text_view,
						GtkInputPurpose purpose);
/**
 * gtk_text_view_get_input_purpose:
 * @text_view: a #GtkTextView
 *
 * Returns the input purpose.
 *
 * Returns: the #GtkInputPurpose
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkInputPurpose gtk_text_view_get_input_purpose(GtkTextView *text_view);
/**
 * gtk_text_view_set_input_hints:
 * @text_view: a #GtkTextView
 * @hints: the #GtkInputHints
 *
 * Sets the input hints (stored).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_input_hints(GtkTextView *text_view, GtkInputHints hints);
/**
 * gtk_text_view_get_input_hints:
 * @text_view: a #GtkTextView
 *
 * Returns the input hints.
 *
 * Returns: the #GtkInputHints
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkInputHints gtk_text_view_get_input_hints(GtkTextView *text_view);
/**
 * gtk_text_view_scroll_to_iter:
 * @text_view: a #GtkTextView
 * @iter: the target iterator
 * @within_margin: margin fraction
 * @use_align: whether to use alignment values
 * @xalign: horizontal alignment
 * @yalign: vertical alignment
 *
 * Scrolls @text_view so @iter is visible.
 *
 * Returns: %TRUE if scrolled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_scroll_to_iter(GtkTextView *text_view, GtkTextIter *iter,
						 double within_margin, gboolean use_align,
						 double xalign, double yalign);
/**
 * gtk_text_view_scroll_to_mark:
 * @text_view: a #GtkTextView
 * @mark: the mark to scroll to
 * @within_margin: margin fraction
 * @use_align: whether to use alignment values
 * @xalign: horizontal alignment
 * @yalign: vertical alignment
 *
 * Scrolls @text_view to @mark.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_scroll_to_mark(GtkTextView *text_view, GtkTextMark *mark,
					     double within_margin, gboolean use_align,
					     double xalign, double yalign);
/**
 * gtk_text_view_scroll_mark_onscreen:
 * @text_view: a #GtkTextView
 * @mark: the mark to scroll to
 *
 * Scrolls @text_view to bring @mark onscreen.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_scroll_mark_onscreen(GtkTextView *text_view, GtkTextMark *mark);
/**
 * gtk_text_view_move_mark_onscreen:
 * @text_view: a #GtkTextView
 * @mark: a #GtkTextMark
 *
 * Moves @mark onscreen if needed.
 *
 * Returns: %TRUE if the mark moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_move_mark_onscreen(GtkTextView *text_view, GtkTextMark *mark);
/**
 * gtk_text_view_place_cursor_onscreen:
 * @text_view: a #GtkTextView
 *
 * Scrolls the insert mark onscreen.
 *
 * Returns: %TRUE if the cursor moved
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_place_cursor_onscreen(GtkTextView *text_view);
/**
 * gtk_text_view_get_visible_rect:
 * @text_view: a #GtkTextView
 * @visible_rect: (out): visible rectangle
 *
 * Returns the visible region in buffer coordinates.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_get_visible_rect(GtkTextView *text_view,
					       GdkRectangle *visible_rect);
/**
 * gtk_text_view_get_visible_offset:
 * @text_view: a #GtkTextView
 * @x_offset: (out) (optional): horizontal offset
 * @y_offset: (out) (optional): vertical offset
 *
 * Returns the top-left scroll offset.
 *
 * Since: 4.18
 */
DTK_PUBLIC void gtk_text_view_get_visible_offset(GtkTextView *text_view, double *x_offset,
						 double *y_offset);
/**
 * gtk_text_view_reset_cursor_blink:
 * @text_view: a #GtkTextView
 *
 * Resets cursor blinking (no-op in DTK).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_reset_cursor_blink(GtkTextView *text_view);
/**
 * gtk_text_view_get_iter_location:
 * @text_view: a #GtkTextView
 * @iter: a #GtkTextIter
 * @location: (out): location in buffer coordinates
 *
 * Returns the location of @iter.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_get_iter_location(GtkTextView *text_view,
						const GtkTextIter *iter,
						GdkRectangle *location);
/**
 * gtk_text_view_get_cursor_locations:
 * @text_view: a #GtkTextView
 * @iter: (nullable): an iterator or %NULL for the cursor
 * @strong: (out) (optional): strong cursor location
 * @weak: (out) (optional): weak cursor location
 *
 * Returns cursor locations for @iter.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_get_cursor_locations(GtkTextView *text_view,
						   const GtkTextIter *iter,
						   GdkRectangle *strong, GdkRectangle *weak);
/**
 * gtk_text_view_get_iter_at_location:
 * @text_view: a #GtkTextView
 * @iter: (out): iterator
 * @x: x coordinate in buffer coordinates
 * @y: y coordinate in buffer coordinates
 *
 * Finds the iterator at @x, @y.
 *
 * Returns: %TRUE if found
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_iter_at_location(GtkTextView *text_view,
						       GtkTextIter *iter, int x, int y);
/**
 * gtk_text_view_get_iter_at_position:
 * @text_view: a #GtkTextView
 * @iter: (out): iterator
 * @trailing: (out) (optional): trailing character flag
 * @x: x coordinate in buffer coordinates
 * @y: y coordinate in buffer coordinates
 *
 * Finds the iterator at @x, @y and reports trailing position.
 *
 * Returns: %TRUE if found
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_view_get_iter_at_position(GtkTextView *text_view,
						       GtkTextIter *iter, int *trailing,
						       int x, int y);
/**
 * gtk_text_view_get_line_yrange:
 * @text_view: a #GtkTextView
 * @iter: a #GtkTextIter
 * @y: (out): line top
 * @height: (out): line height
 *
 * Returns the vertical range of the line containing @iter.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_get_line_yrange(GtkTextView *text_view,
					      const GtkTextIter *iter, int *y, int *height);
/**
 * gtk_text_view_get_line_at_y:
 * @text_view: a #GtkTextView
 * @target_iter: (out): iterator at the line start
 * @y: y coordinate in buffer coordinates
 * @line_top: (out): line top
 *
 * Finds the line at @y.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_get_line_at_y(GtkTextView *text_view, GtkTextIter *target_iter,
					    int y, int *line_top);
/**
 * gtk_text_view_buffer_to_window_coords:
 * @text_view: a #GtkTextView
 * @win: the #GtkTextWindowType
 * @buffer_x: buffer x coordinate
 * @buffer_y: buffer y coordinate
 * @window_x: (out) (optional): window x coordinate
 * @window_y: (out) (optional): window y coordinate
 *
 * Converts buffer coordinates to widget coordinates.
 *
 * Since: 4.0
 */
/**
 * gtk_text_view_set_extra_menu:
 * @text_view: a #GtkTextView
 * @menu: (nullable): a #GMenuModel
 *
 * Sets the context menu model (stored only in DTK).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_set_extra_menu(GtkTextView *text_view, void *menu);

/**
 * gtk_text_view_get_extra_menu:
 * @text_view: a #GtkTextView
 *
 * Returns the context menu model.
 *
 * Returns: (transfer none) (nullable): the menu model
 *
 * Since: 4.0
 */
DTK_PUBLIC void *gtk_text_view_get_extra_menu(GtkTextView *text_view);

DTK_PUBLIC GtkAdjustment *gtk_text_view_get_hadjustment(GtkTextView *text_view);
DTK_PUBLIC void gtk_text_view_set_hadjustment(GtkTextView *text_view, GtkAdjustment *hadjustment);
DTK_PUBLIC GtkAdjustment *gtk_text_view_get_vadjustment(GtkTextView *text_view);
DTK_PUBLIC void gtk_text_view_set_vadjustment(GtkTextView *text_view, GtkAdjustment *vadjustment);

DTK_PUBLIC void gtk_text_view_buffer_to_window_coords(GtkTextView *text_view,
						      GtkTextWindowType win, int buffer_x,
						      int buffer_y, int *window_x,
						      int *window_y);
/**
 * gtk_text_view_window_to_buffer_coords:
 * @text_view: a #GtkTextView
 * @win: the #GtkTextWindowType
 * @window_x: window x coordinate
 * @window_y: window y coordinate
 * @buffer_x: (out) (optional): buffer x coordinate
 * @buffer_y: (out) (optional): buffer y coordinate
 *
 * Converts widget coordinates to buffer coordinates.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_view_window_to_buffer_coords(GtkTextView *text_view,
						      GtkTextWindowType win, int window_x,
						      int window_y, int *buffer_x,
						      int *buffer_y);

G_END_DECLS

#endif /* __GTK_TEXT_VIEW_H__ */
