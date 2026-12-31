/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEntry single-line text entry widget. */
#ifndef __GTK_ENTRY_H__
#define __GTK_ENTRY_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkeditable.h>
#include <gtk/gtkentrybuffer.h>

/**
 * SECTION:gtkentry
 * @title: Entry
 * @short_description: Single-line text entry widget
 *
 * Single-line text entry widget
 */

G_BEGIN_DECLS

typedef struct _GtkEntryBuffer GtkEntryBuffer;

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_ENTRY:
 *
 * Gets the #GType of #GtkEntry.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ENTRY (gtk_entry_get_type())
/**
 * gtk_entry_get_type:
 *
 * Returns the #GType identifier for #GtkEntry.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_entry_get_type(void);
/**
 * GtkEntry:
 *
 * Single-line text entry widget implementing #GtkEditable.
 *
 * Since: 4.0
 */
typedef struct _GtkEntryClass GtkEntryClass;
struct _GtkEntryClass {
	GtkWidgetClass parent_class;
};
G_DECLARE_DERIVABLE_TYPE(GtkEntry, gtk_entry, GTK, ENTRY, GtkWidget)

/**
 * gtk_entry_new:
 *
 * Creates a new #GtkEntry.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_entry_new(void);
/**
 * gtk_entry_set_text:
 * @entry: a #GtkEntry
 * @text: the text
 *
 * Sets the text of @entry.
 *
 * This convenience API is a DTK extension; upstream GTK uses
 * gtk_editable_set_text().
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_entry_set_text(GtkEntry *entry, const char *text);

/**
 * gtk_entry_get_buffer:
 * @entry: a #GtkEntry
 *
 * Gets the text buffer of @entry.
 *
 * Returns: (transfer none): the entry buffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEntryBuffer *gtk_entry_get_buffer(GtkEntry *entry);

/**
 * gtk_entry_set_buffer:
 * @entry: a #GtkEntry
 * @buffer: a #GtkEntryBuffer
 *
 * Sets the text buffer of @entry.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_buffer(GtkEntry *entry, GtkEntryBuffer *buffer);

/**
 * gtk_entry_set_attributes:
 * @entry: a #GtkEntry
 * @attrs: (nullable): a #PangoAttrList
 *
 * Sets Pango attributes for the entry text.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_attributes(GtkEntry *entry, PangoAttrList *attrs);

/**
 * gtk_entry_get_attributes:
 * @entry: a #GtkEntry
 *
 * Returns: (transfer none) (nullable): the entry attributes
 *
 * Since: 4.0
 */
DTK_PUBLIC PangoAttrList *gtk_entry_get_attributes(GtkEntry *entry);
/**
 * gtk_entry_get_text:
 * @entry: a #GtkEntry
 *
 * Returns the text of @entry.
 *
 * This convenience API is a DTK extension; upstream GTK uses
 * gtk_editable_get_text().
 *
 * Returns: (transfer none) the text
 *
 * Since: 4.24
 */
DTK_PUBLIC const char *gtk_entry_get_text(GtkEntry *entry);
/**
 * gtk_entry_set_placeholder_text:
 * @entry: a #GtkEntry
 * @text: (nullable) the text
 *
 * Sets the placeholder text of @entry.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_placeholder_text(GtkEntry *entry, const char *text);
/**
 * gtk_entry_get_placeholder_text:
 * @entry: a #GtkEntry
 *
 * Returns the placeholder text of @entry, or %NULL.
 *
 * Returns: (transfer none) (nullable) the placeholder text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_entry_get_placeholder_text(GtkEntry *entry);
/**
 * gtk_entry_set_max_length:
 * @entry: a #GtkEntry
 * @max: the maximum value
 *
 * Sets the maximum length of @entry in characters (0 = unlimited).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_max_length(GtkEntry *entry, int max);
/**
 * gtk_entry_get_max_length:
 * @entry: a #GtkEntry
 *
 * Returns the maximum length of @entry.
 *
 * Returns: the maximum length
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_entry_get_max_length(GtkEntry *entry);
/**
 * gtk_entry_get_text_length:
 * @entry: a #GtkEntry
 *
 * Returns the number of characters in @entry.
 *
 * Returns: the text length in characters
 *
 * Since: 4.0
 */
DTK_PUBLIC guint16 gtk_entry_get_text_length(GtkEntry *entry);
/**
 * gtk_entry_set_visibility:
 * @entry: a #GtkEntry
 * @visible: whether the widget should be visible
 *
 * Sets whether the text of @entry is displayed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_visibility(GtkEntry *entry, gboolean visible);
DTK_PUBLIC void gtk_entry_set_input_purpose(GtkEntry *entry, GtkInputPurpose purpose);
DTK_PUBLIC GtkInputPurpose gtk_entry_get_input_purpose(GtkEntry *entry);
DTK_PUBLIC void gtk_entry_set_input_hints(GtkEntry *entry, GtkInputHints hints);
DTK_PUBLIC GtkInputHints gtk_entry_get_input_hints(GtkEntry *entry);
DTK_PUBLIC void gtk_entry_set_extra_menu(GtkEntry *entry, GMenuModel *model);
DTK_PUBLIC GMenuModel *gtk_entry_get_extra_menu(GtkEntry *entry);
DTK_PUBLIC void gtk_entry_set_enable_emoji_completion(GtkEntry *entry, gboolean enable);
DTK_PUBLIC gboolean gtk_entry_get_enable_emoji_completion(GtkEntry *entry);
/**
 * gtk_entry_get_visibility:
 * @entry: a #GtkEntry
 *
 * Returns whether the text of @entry is displayed.
 *
 * Returns: %TRUE if text is visible
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_entry_get_visibility(GtkEntry *entry);
/**
 * gtk_entry_set_editable:
 * @entry: a #GtkEntry
 * @editable: whether the text is editable
 *
 * Sets whether @entry is editable.
 *
 * This is a DTK extension; upstream GTK uses gtk_editable_set_editable().
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_entry_set_editable(GtkEntry *entry, gboolean editable);
/**
 * gtk_entry_get_editable:
 * @entry: a #GtkEntry
 *
 * Returns whether @entry is editable.
 *
 * This is a DTK extension; upstream GTK uses gtk_editable_get_editable().
 *
 * Returns: %TRUE if editable
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_entry_get_editable(GtkEntry *entry);
/**
 * gtk_entry_set_alignment:
 * @entry: a #GtkEntry
 * @xalign: the horizontal alignment
 *
 * Sets the horizontal alignment of the text in @entry.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_alignment(GtkEntry *entry, float xalign);
/**
 * gtk_entry_get_alignment:
 * @entry: a #GtkEntry
 *
 * Returns the horizontal alignment of the text in @entry.
 *
 * Returns: the horizontal alignment
 *
 * Since: 4.0
 */
DTK_PUBLIC float gtk_entry_get_alignment(GtkEntry *entry);
/**
 * gtk_entry_set_has_frame:
 * @entry: a #GtkEntry
 * @setting: whether to enable the setting
 *
 * Sets whether @entry draws a frame.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_has_frame(GtkEntry *entry, gboolean setting);
/**
 * gtk_entry_get_has_frame:
 * @entry: a #GtkEntry
 *
 * Returns whether @entry draws a frame.
 *
 * Returns: %TRUE if a frame is drawn
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_entry_get_has_frame(GtkEntry *entry);
/**
 * gtk_entry_set_activates_default:
 * @entry: a #GtkEntry
 * @setting: whether to enable the setting
 *
 * Sets whether pressing Enter in @entry activates the default widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_set_activates_default(GtkEntry *entry, gboolean setting);
/**
 * gtk_entry_get_activates_default:
 * @entry: a #GtkEntry
 *
 * Returns whether pressing Enter in @entry activates the default widget.
 *
 * Returns: %TRUE if Enter activates the default
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_entry_get_activates_default(GtkEntry *entry);
/**
 * gtk_entry_set_width_chars:
 * @entry: a #GtkEntry
 * @n_chars: the width in characters
 *
 * Sets the minimum width of @entry in characters.
 *
 * This is a DTK extension.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_entry_set_width_chars(GtkEntry *entry, int n_chars);
/**
 * gtk_entry_get_width_chars:
 * @entry: a #GtkEntry
 *
 * Returns the width of @entry in characters.
 *
 * This is a DTK extension.
 *
 * Returns: the width in characters
 *
 * Since: 4.24
 */
DTK_PUBLIC int gtk_entry_get_width_chars(GtkEntry *entry);
/**
 * gtk_entry_set_max_width_chars:
 * @entry: a #GtkEntry
 * @n_chars: the width in characters
 *
 * Sets the maximum width of @entry in characters.
 *
 * This is a DTK extension.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_entry_set_max_width_chars(GtkEntry *entry, int n_chars);
/**
 * gtk_entry_get_max_width_chars:
 * @entry: a #GtkEntry
 *
 * Returns the maximum width of @entry in characters.
 *
 * This is a DTK extension.
 *
 * Returns: the maximum width in characters
 *
 * Since: 4.24
 */
DTK_PUBLIC int gtk_entry_get_max_width_chars(GtkEntry *entry);

#define GTK_ENTRY_BUFFER_MAX_SIZE 0x7fffffff
G_END_DECLS

#endif /* __GTK_ENTRY_H__ */
