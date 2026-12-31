/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEditable text-editing interface. */
#ifndef __GTK_EDITABLE_H__
#define __GTK_EDITABLE_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkeditable
 * @title: Editable
 * @short_description: Text-editing interface
 *
 * Text-editing interface
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkEditable:
 *
 * Interface for editable text widgets.
 *
 * Since: 4.0
 */
/**
 * GTK_TYPE_EDITABLE:
 *
 * Gets the #GType of #GtkEditable.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EDITABLE (gtk_editable_get_type())
/**
 * gtk_editable_get_type:
 *
 * Returns the #GType identifier for #GtkEditable.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_editable_get_type(void);
G_DECLARE_INTERFACE(GtkEditable, gtk_editable, GTK, EDITABLE, GObject)

/**
 * GtkEditableInterface:
 * @base_iface: parent interface
 * @insert_text: signal handler slot for ::insert-text
 * @delete_text: signal handler slot for ::delete-text
 * @changed: signal handler slot for ::changed
 * @get_text: returns the current text
 * @do_insert_text: inserts text at a position
 * @do_delete_text: deletes a range of text
 * @get_selection_bounds: returns the selection bounds
 * @set_selection_bounds: sets the selection bounds
 * @get_delegate: returns the editable delegate
 * @get_complete_text: returns the complete text
 *
 * Interface structure for #GtkEditable.
 */
struct _GtkEditableInterface {
	GTypeInterface base_iface;

	void (*insert_text)(GtkEditable *editable, const char *text, int length,
			    int *position);
	void (*delete_text)(GtkEditable *editable, int start_pos, int end_pos);
	void (*changed)(GtkEditable *editable);

	const char *(*get_text)(GtkEditable *editable);
	void (*do_insert_text)(GtkEditable *editable, const char *text, int length,
			       int *position);
	void (*do_delete_text)(GtkEditable *editable, int start_pos, int end_pos);

	gboolean (*get_selection_bounds)(GtkEditable *editable, int *start_pos, int *end_pos);
	void (*set_selection_bounds)(GtkEditable *editable, int start_pos, int end_pos);
	GtkEditable *(*get_delegate)(GtkEditable *editable);
	char *(*get_complete_text)(GtkEditable *editable);
};

/**
 * gtk_editable_get_text:
 * @editable: whether the text is editable
 *
 * Returns the text of @editable.
 *
 * Returns: (transfer none) the text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_editable_get_text(GtkEditable *editable);
/**
 * gtk_editable_set_text:
 * @editable: whether the text is editable
 * @text: the text
 *
 * Sets the text of @editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_set_text(GtkEditable *editable, const char *text);
/**
 * gtk_editable_get_complete_text:
 * @editable: whether the text is editable
 *
 * Returns a newly allocated copy of the complete text of @editable.
 *
 * Returns: (transfer full) (nullable) a newly allocated copy of the text
 *
 * Since: 4.24
 */
DTK_PUBLIC char *gtk_editable_get_complete_text(GtkEditable *editable);
DTK_PUBLIC GtkEditable *gtk_editable_get_delegate(GtkEditable *editable);
/**
 * gtk_editable_get_chars:
 * @editable: whether the text is editable
 * @start_pos: the start position
 * @end_pos: the end position
 *
 * Returns a newly allocated substring of @editable between @start_pos and
 * @end_pos.
 *
 * Returns: (transfer full) a newly allocated substring
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_editable_get_chars(GtkEditable *editable, int start_pos, int end_pos);
/**
 * gtk_editable_insert_text:
 * @editable: whether the text is editable
 * @text: the text
 * @length: the length
 * @position: (inout) the cursor position
 *
 * Inserts @text into @editable at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_insert_text(GtkEditable *editable, const char *text, int length,
					 int *position);
/**
 * gtk_editable_delete_text:
 * @editable: whether the text is editable
 * @start_pos: the start position
 * @end_pos: the end position
 *
 * Deletes the range between @start_pos and @end_pos from @editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_delete_text(GtkEditable *editable, int start_pos, int end_pos);
/**
 * gtk_editable_get_selection_bounds:
 * @editable: whether the text is editable
 * @start_pos: (nullable) (out) the start position
 * @end_pos: (nullable) (out) the end position
 *
 * Retrieves the selection bounds of @editable.
 *
 * Returns: %TRUE if there is a selection, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_editable_get_selection_bounds(GtkEditable *editable, int *start_pos,
						      int *end_pos);
/**
 * gtk_editable_delete_selection:
 * @editable: whether the text is editable
 *
 * Deletes the selected text of @editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_delete_selection(GtkEditable *editable);
/**
 * gtk_editable_select_region:
 * @editable: whether the text is editable
 * @start_pos: the start position
 * @end_pos: the end position
 *
 * Selects the range between @start_pos and @end_pos in @editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_select_region(GtkEditable *editable, int start_pos, int end_pos);
/**
 * gtk_editable_set_position:
 * @editable: whether the text is editable
 * @position: the cursor position
 *
 * Sets the cursor position of @editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_set_position(GtkEditable *editable, int position);
/**
 * gtk_editable_get_position:
 * @editable: whether the text is editable
 *
 * Returns the cursor position of @editable.
 *
 * Returns: the cursor position
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_editable_get_position(GtkEditable *editable);
/**
 * gtk_editable_get_editable:
 * @editable: whether the text is editable
 *
 * Returns whether @editable is editable.
 *
 * Returns: %TRUE if editable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_editable_get_editable(GtkEditable *editable);
/**
 * gtk_editable_set_editable:
 * @editable: whether the text is editable
 * @is_editable: whether the text is editable
 *
 * Sets whether @editable is editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_set_editable(GtkEditable *editable, gboolean is_editable);
/**
 * gtk_editable_get_alignment:
 * @editable: whether the text is editable
 *
 * Returns the horizontal alignment of @editable.
 *
 * Returns: the alignment
 *
 * Since: 4.0
 */
DTK_PUBLIC float gtk_editable_get_alignment(GtkEditable *editable);
/**
 * gtk_editable_set_alignment:
 * @editable: whether the text is editable
 * @xalign: the horizontal alignment
 *
 * Sets the horizontal alignment of @editable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_set_alignment(GtkEditable *editable, float xalign);
/**
 * gtk_editable_get_width_chars:
 * @editable: whether the text is editable
 *
 * Returns the width of @editable in characters.
 *
 * Returns: the width in characters
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_editable_get_width_chars(GtkEditable *editable);
/**
 * gtk_editable_set_width_chars:
 * @editable: whether the text is editable
 * @n_chars: the width in characters
 *
 * Sets the width of @editable in characters.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_set_width_chars(GtkEditable *editable, int n_chars);
/**
 * gtk_editable_get_max_width_chars:
 * @editable: whether the text is editable
 *
 * Returns the maximum width of @editable in characters.
 *
 * Returns: the maximum width in characters
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_editable_get_max_width_chars(GtkEditable *editable);
/**
 * gtk_editable_set_max_width_chars:
 * @editable: whether the text is editable
 * @n_chars: the width in characters
 *
 * Sets the maximum width of @editable in characters.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_editable_set_max_width_chars(GtkEditable *editable, int n_chars);
DTK_PUBLIC void gtk_editable_set_enable_undo(GtkEditable *editable, gboolean enable_undo);
DTK_PUBLIC gboolean gtk_editable_get_enable_undo(GtkEditable *editable);
typedef enum {
	GTK_EDITABLE_PROP_TEXT,
	GTK_EDITABLE_PROP_CURSOR_POSITION,
	GTK_EDITABLE_PROP_SELECTION_BOUND,
	GTK_EDITABLE_PROP_EDITABLE,
	GTK_EDITABLE_PROP_WIDTH_CHARS,
	GTK_EDITABLE_PROP_MAX_WIDTH_CHARS,
	GTK_EDITABLE_PROP_XALIGN,
	GTK_EDITABLE_PROP_ENABLE_UNDO,
	GTK_EDITABLE_PROP_COMPLETE_TEXT,
	GTK_EDITABLE_PROP_INPUT_INTERCEPTOR,
	GTK_EDITABLE_NUM_PROPERTIES
} GtkEditableProperties;
DTK_PUBLIC guint gtk_editable_install_properties(GObjectClass *object_class, guint first_prop);
DTK_PUBLIC void gtk_editable_init_delegate(GtkEditable *editable);
DTK_PUBLIC void gtk_editable_finish_delegate(GtkEditable *editable);
DTK_PUBLIC gboolean gtk_editable_delegate_set_property(GObject *object, guint prop_id,
						       const GValue *value, GParamSpec *pspec);
DTK_PUBLIC gboolean gtk_editable_delegate_get_property(GObject *object, guint prop_id,
						       GValue *value, GParamSpec *pspec);
DTK_PUBLIC gboolean gtk_editable_delegate_get_accessible_platform_state(
	GtkEditable *editable, GtkAccessiblePlatformState state);
DTK_PUBLIC void gtk_editable_set_input_interceptor(GtkEditable *editable, GtkWidget *interceptor);
DTK_PUBLIC GtkWidget *gtk_editable_get_input_interceptor(GtkEditable *editable);

G_END_DECLS

#endif /* __GTK_EDITABLE_H__ */
