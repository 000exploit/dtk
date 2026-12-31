/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSearchEntry search entry widget. */
#ifndef __GTK_SEARCH_ENTRY_H__
#define __GTK_SEARCH_ENTRY_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkeditable.h>
#include <gtk/gtkentry.h>

/**
 * SECTION:gtksearchentry
 * @title: Search Entry
 * @short_description: Entry widget for search input
 *
 * #GtkSearchEntry wraps a single-line entry with a search icon, a clear
 * button and search-specific signals. It implements #GtkEditable by
 * delegating all text operations to its internal entry.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SEARCH_ENTRY:
 *
 * Gets the #GType of #GtkSearchEntry.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SEARCH_ENTRY (gtk_search_entry_get_type())
/**
 * gtk_search_entry_get_type:
 *
 * Returns the #GType identifier for #GtkSearchEntry.
 *
 * Returns: the #GType of #GtkSearchEntry
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_search_entry_get_type(void);
/**
 * GtkSearchEntry:
 *
 * Search entry widget implementing #GtkEditable.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSearchEntry, gtk_search_entry, GTK, SEARCH_ENTRY, GtkWidget)

/**
 * gtk_search_entry_new:
 *
 * Creates a new #GtkSearchEntry.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_search_entry_new(void);
/**
 * gtk_search_entry_set_key_capture_widget:
 * @entry: a #GtkSearchEntry
 * @widget: (nullable): the widget to capture keys from
 *
 * Sets the widget that forwards key events to @entry. DTK stores the weak
 * reference; application-level key interception is not implemented.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_search_entry_set_key_capture_widget(GtkSearchEntry *entry,
							GtkWidget *widget);
/**
 * gtk_search_entry_get_key_capture_widget:
 * @entry: a #GtkSearchEntry
 *
 * Returns the key capture widget of @entry.
 *
 * Returns: (transfer none) (nullable): the capture #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_search_entry_get_key_capture_widget(GtkSearchEntry *entry);
/**
 * gtk_search_entry_set_search_delay:
 * @entry: a #GtkSearchEntry
 * @delay: delay in milliseconds
 *
 * Sets the delay between the last edit and the ::search-changed signal.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_search_entry_set_search_delay(GtkSearchEntry *entry, guint delay);
/**
 * gtk_search_entry_get_search_delay:
 * @entry: a #GtkSearchEntry
 *
 * Returns the search delay of @entry in milliseconds.
 *
 * Returns: the delay
 *
 * Since: 4.8
 */
DTK_PUBLIC guint gtk_search_entry_get_search_delay(GtkSearchEntry *entry);
/**
 * gtk_search_entry_set_placeholder_text:
 * @entry: a #GtkSearchEntry
 * @text: (nullable): the placeholder text
 *
 * Sets the placeholder text of @entry.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_search_entry_set_placeholder_text(GtkSearchEntry *entry,
						      const char *text);
/**
 * gtk_search_entry_get_placeholder_text:
 * @entry: a #GtkSearchEntry
 *
 * Returns the placeholder text of @entry.
 *
 * Returns: (transfer none) (nullable): the placeholder text
 *
 * Since: 4.10
 */
DTK_PUBLIC const char *gtk_search_entry_get_placeholder_text(GtkSearchEntry *entry);
/**
 * gtk_search_entry_set_input_purpose:
 * @entry: a #GtkSearchEntry
 * @purpose: the #GtkInputPurpose
 *
 * Sets the input purpose of @entry.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gtk_search_entry_set_input_purpose(GtkSearchEntry *entry,
						   GtkInputPurpose purpose);
/**
 * gtk_search_entry_get_input_purpose:
 * @entry: a #GtkSearchEntry
 *
 * Returns the input purpose of @entry.
 *
 * Returns: the #GtkInputPurpose
 *
 * Since: 4.14
 */
DTK_PUBLIC GtkInputPurpose gtk_search_entry_get_input_purpose(GtkSearchEntry *entry);
/**
 * gtk_search_entry_set_input_hints:
 * @entry: a #GtkSearchEntry
 * @hints: the #GtkInputHints
 *
 * Sets the input hints of @entry.
 *
 * Since: 4.14
 */
DTK_PUBLIC void gtk_search_entry_set_input_hints(GtkSearchEntry *entry,
						 GtkInputHints hints);
/**
 * gtk_search_entry_get_input_hints:
 * @entry: a #GtkSearchEntry
 *
 * Returns the input hints of @entry.
 *
 * Returns: the #GtkInputHints
 *
 * Since: 4.14
 */
DTK_PUBLIC GtkInputHints gtk_search_entry_get_input_hints(GtkSearchEntry *entry);

G_END_DECLS

#endif /* __GTK_SEARCH_ENTRY_H__ */
