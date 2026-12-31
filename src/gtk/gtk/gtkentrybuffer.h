/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEntryBuffer — text storage for GtkEntry. */
#ifndef __GTK_ENTRY_BUFFER_H__
#define __GTK_ENTRY_BUFFER_H__

#include <glib-object.h>
#include <gtk/gtktypes.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_ENTRY_BUFFER:
 *
 * Gets the #GType of #GtkEntryBuffer.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ENTRY_BUFFER (gtk_entry_buffer_get_type())

/**
 * gtk_entry_buffer_get_type:
 *
 * Returns: the #GType of #GtkEntryBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_entry_buffer_get_type(void);

/**
 * GtkEntryBuffer:
 *
 * Holds the text displayed by a #GtkEntry.
 *
 * Since: 4.0
 */
typedef struct _GtkEntryBufferClass GtkEntryBufferClass;
struct _GtkEntryBufferClass {
	GObjectClass parent_class;
};
G_DECLARE_DERIVABLE_TYPE(GtkEntryBuffer, gtk_entry_buffer, GTK, ENTRY_BUFFER, GObject)

/**
 * gtk_entry_buffer_new:
 * @initial_text: (nullable): initial contents
 * @n_initial_chars: number of characters, or -1 for the whole string
 *
 * Creates a new entry buffer.
 *
 * Returns: (transfer full): a new #GtkEntryBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEntryBuffer *gtk_entry_buffer_new(const char *initial_text,
						int n_initial_chars);

/**
 * gtk_entry_buffer_get_text:
 * @buffer: a #GtkEntryBuffer
 *
 * Returns: (transfer none): the buffer text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_entry_buffer_get_text(GtkEntryBuffer *buffer);

/**
 * gtk_entry_buffer_set_text:
 * @buffer: a #GtkEntryBuffer
 * @text: the new text
 * @n_chars: number of characters, or -1
 *
 * Sets the buffer text and emits #GtkEntryBuffer::changed.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_buffer_set_text(GtkEntryBuffer *buffer, const char *text,
					  int n_chars);

/**
 * gtk_entry_buffer_get_length:
 * @buffer: a #GtkEntryBuffer
 *
 * Returns: the text length in characters
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_entry_buffer_get_length(GtkEntryBuffer *buffer);

/**
 * gtk_entry_buffer_get_max_length:
 * @buffer: a #GtkEntryBuffer
 *
 * Returns: the maximum length, or 0 for unlimited
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_entry_buffer_get_max_length(GtkEntryBuffer *buffer);

/**
 * gtk_entry_buffer_set_max_length:
 * @buffer: a #GtkEntryBuffer
 * @max_length: maximum length, or 0 for unlimited
 *
 * Sets the maximum text length.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_entry_buffer_set_max_length(GtkEntryBuffer *buffer, int max_length);

G_END_DECLS

#endif /* __GTK_ENTRY_BUFFER_H__ */
