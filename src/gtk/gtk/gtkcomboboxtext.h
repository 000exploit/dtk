/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkComboBoxText compatibility widget. */
#ifndef __GTK_COMBO_BOX_TEXT_H__
#define __GTK_COMBO_BOX_TEXT_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkcomboboxtext
 * @title: Combo Box Text
 * @short_description: Text-only combo box compatibility widget
 *
 * #GtkComboBoxText is a compact compatibility implementation of the
 * deprecated GTK 4 combo box text widget. It wraps a #GtkDropDown and an
 * optional #GtkEntry for editable combo boxes. The ::changed signal is
 * emitted when the active item changes.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_COMBO_BOX_TEXT:
 *
 * Gets the #GType of #GtkComboBoxText.
 *
 * Since: 4.0
 */
#define GTK_TYPE_COMBO_BOX_TEXT (gtk_combo_box_text_get_type())
/**
 * gtk_combo_box_text_get_type:
 *
 * Returns the #GType identifier for #GtkComboBoxText.
 *
 * Returns: the #GType of #GtkComboBoxText
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_combo_box_text_get_type(void);
/**
 * GtkComboBoxText:
 *
 * Text-only combo box widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkComboBoxText, gtk_combo_box_text, GTK, COMBO_BOX_TEXT, GtkWidget)

/**
 * GtkComboBox:
 *
 * Deprecated compatibility alias for #GtkComboBoxText.
 *
 * Since: 4.24
 */
typedef GtkComboBoxText GtkComboBox;
/**
 * GTK_TYPE_COMBO_BOX:
 *
 * Compatibility alias for %GTK_TYPE_COMBO_BOX_TEXT.
 *
 * Since: 4.24
 */
#define GTK_TYPE_COMBO_BOX GTK_TYPE_COMBO_BOX_TEXT
/**
 * GTK_COMBO_BOX:
 * @obj: a #GtkComboBoxText
 *
 * Casts @obj to #GtkComboBox.
 *
 * Since: 4.24
 */
#define GTK_COMBO_BOX(obj) GTK_COMBO_BOX_TEXT(obj)
/**
 * GTK_IS_COMBO_BOX:
 * @obj: an instance
 *
 * Checks whether @obj is a #GtkComboBoxText.
 *
 * Since: 4.24
 */
#define GTK_IS_COMBO_BOX(obj) GTK_IS_COMBO_BOX_TEXT(obj)

/**
 * gtk_combo_box_text_new:
 *
 * Creates a new non-editable #GtkComboBoxText.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_combo_box_text_new(void);
/**
 * gtk_combo_box_text_new_with_entry:
 *
 * Creates a new editable #GtkComboBoxText with an entry.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_combo_box_text_new_with_entry(void);
/**
 * gtk_combo_box_text_append:
 * @combo_box: a #GtkComboBoxText
 * @id: (nullable): the item id
 * @text: the item text
 *
 * Appends an item with @id and @text.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_append(GtkComboBoxText *combo_box, const char *id,
					  const char *text);
/**
 * gtk_combo_box_text_prepend:
 * @combo_box: a #GtkComboBoxText
 * @id: (nullable): the item id
 * @text: the item text
 *
 * Prepends an item with @id and @text.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_prepend(GtkComboBoxText *combo_box, const char *id,
					   const char *text);
/**
 * gtk_combo_box_text_insert:
 * @combo_box: a #GtkComboBoxText
 * @position: the position to insert at
 * @id: (nullable): the item id
 * @text: the item text
 *
 * Inserts an item at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_insert(GtkComboBoxText *combo_box, int position,
					  const char *id, const char *text);
/**
 * gtk_combo_box_text_append_text:
 * @combo_box: a #GtkComboBoxText
 * @text: the item text
 *
 * Appends an item without an id.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_append_text(GtkComboBoxText *combo_box, const char *text);
/**
 * gtk_combo_box_text_prepend_text:
 * @combo_box: a #GtkComboBoxText
 * @text: the item text
 *
 * Prepends an item without an id.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_prepend_text(GtkComboBoxText *combo_box, const char *text);
/**
 * gtk_combo_box_text_insert_text:
 * @combo_box: a #GtkComboBoxText
 * @position: the position to insert at
 * @text: the item text
 *
 * Inserts an item without an id at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_insert_text(GtkComboBoxText *combo_box, int position,
					       const char *text);
/**
 * gtk_combo_box_text_remove:
 * @combo_box: a #GtkComboBoxText
 * @position: the position to remove
 *
 * Removes the item at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_remove(GtkComboBoxText *combo_box, int position);
/**
 * gtk_combo_box_text_remove_all:
 * @combo_box: a #GtkComboBoxText
 *
 * Removes all items.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_text_remove_all(GtkComboBoxText *combo_box);
/**
 * gtk_combo_box_text_get_active_text:
 * @combo_box: a #GtkComboBoxText
 *
 * Returns the text of the active item, or the entry text for editable boxes.
 *
 * Returns: (transfer full) (nullable): the active text
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_combo_box_text_get_active_text(GtkComboBoxText *combo_box);
/**
 * gtk_combo_box_get_active:
 * @combo_box: a #GtkComboBoxText
 *
 * Returns the active item index, or -1.
 *
 * Returns: the active index
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_combo_box_get_active(GtkComboBoxText *combo_box);
/**
 * gtk_combo_box_set_active:
 * @combo_box: a #GtkComboBoxText
 * @index: the item index or -1
 *
 * Sets the active item index.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_combo_box_set_active(GtkComboBoxText *combo_box, int index);
/**
 * gtk_combo_box_get_active_id:
 * @combo_box: a #GtkComboBoxText
 *
 * Returns the id of the active item, or %NULL.
 *
 * Returns: (transfer none) (nullable): the active id
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_combo_box_get_active_id(GtkComboBoxText *combo_box);
/**
 * gtk_combo_box_set_active_id:
 * @combo_box: a #GtkComboBoxText
 * @active_id: (nullable): the id to activate
 *
 * Activates the item with @active_id.
 *
 * Returns: %TRUE if an item was activated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_combo_box_set_active_id(GtkComboBoxText *combo_box,
						const char *active_id);
/**
 * gtk_combo_box_get_entry:
 * @combo_box: a #GtkComboBoxText
 *
 * Returns the entry of an editable combo box.
 *
 * Returns: (transfer none) (nullable): the #GtkWidget entry
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_combo_box_get_entry(GtkComboBoxText *combo_box);
/**
 * gtk_combo_box_get_has_entry:
 * @combo_box: a #GtkComboBoxText
 *
 * Returns whether the combo box has an entry.
 *
 * Returns: %TRUE if the combo box is editable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_combo_box_get_has_entry(GtkComboBoxText *combo_box);

G_END_DECLS

#endif /* __GTK_COMBO_BOX_TEXT_H__ */
