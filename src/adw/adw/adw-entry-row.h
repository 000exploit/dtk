/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw entry row.h header. */
#ifndef __ADW_ADW_ENTRY_ROW_H__
#define __ADW_ADW_ENTRY_ROW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-preferences-row.h"

/**
 * SECTION:adw-entry-row
 * @title: AdwEntryRow
 * @short_description: A preferences row with a text entry
 *
 * A preferences row with a text entry
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_ENTRY_ROW:
 *
 * Gets the #GType of #AdwEntryRow.
 *
 * Since: 1.2
 */
#define ADW_TYPE_ENTRY_ROW (adw_entry_row_get_type())
/**
 * adw_entry_row_get_type:
 *
 * Returns the #GType of #AdwEntryRow.
 *
 * Returns: the #GType
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GType adw_entry_row_get_type(void);
/**
 * AdwEntryRow:
 *
 * A preferences row with an editable text entry implementing #GtkEditable.
 *
 * Since: 1.2
 */
G_DECLARE_DERIVABLE_TYPE(AdwEntryRow, adw_entry_row, ADW, ENTRY_ROW, AdwPreferencesRow)

/**
 * AdwEntryRowClass:
 *
 * Class structure of #AdwEntryRow.
 *
 * Since: 1.2
 */
struct _AdwEntryRowClass {
	AdwPreferencesRowClass parent_class;
};
/**
 * adw_entry_row_new:
 *
 * Creates a new #AdwEntryRow.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkWidget *adw_entry_row_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_entry_row_add_prefix:
 * @self: parameter
 * @widget: parameter
 *
 * Adds a widget at the start of the entry.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_add_prefix(AdwEntryRow *self, GtkWidget *widget);
/**
 * adw_entry_row_add_suffix:
 * @self: parameter
 * @widget: parameter
 *
 * Adds a widget at the end of the entry.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_add_suffix(AdwEntryRow *self, GtkWidget *widget);
/**
 * adw_entry_row_remove:
 * @self: parameter
 * @widget: parameter
 *
 * Removes a prefix or suffix widget from the entry.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_remove(AdwEntryRow *self, GtkWidget *widget);
/**
 * adw_entry_row_get_show_apply_button:
 * @self: parameter
 *
 * Gets whether the apply button is shown.
 *
 * Returns: %TRUE if shown
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_entry_row_get_show_apply_button(AdwEntryRow *self);
/**
 * adw_entry_row_set_show_apply_button:
 * @self: parameter
 * @show_apply_button: parameter
 *
 * Sets whether the apply button is shown.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_set_show_apply_button(AdwEntryRow *self, gboolean show_apply_button);
/**
 * adw_entry_row_get_input_hints:
 * @self: parameter
 *
 * Gets the input hints.
 *
 * Returns: the #GtkInputHints
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkInputHints adw_entry_row_get_input_hints(AdwEntryRow *self);
/**
 * adw_entry_row_set_input_hints:
 * @self: parameter
 * @hints: parameter
 *
 * Sets the input hints.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_set_input_hints(AdwEntryRow *self, GtkInputHints hints);
/**
 * adw_entry_row_get_input_purpose:
 * @self: parameter
 *
 * Gets the input purpose.
 *
 * Returns: the #GtkInputPurpose
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 GtkInputPurpose adw_entry_row_get_input_purpose(AdwEntryRow *self);
/**
 * adw_entry_row_set_input_purpose:
 * @self: parameter
 * @purpose: parameter
 *
 * Sets the input purpose.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_set_input_purpose(AdwEntryRow *self, GtkInputPurpose purpose);
/**
 * adw_entry_row_get_enable_emoji_completion:
 * @self: parameter
 *
 * Gets whether emoji completion is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_entry_row_get_enable_emoji_completion(AdwEntryRow *self);
/**
 * adw_entry_row_set_enable_emoji_completion:
 * @self: parameter
 * @enable_emoji_completion: parameter
 *
 * Sets whether emoji completion is enabled.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_set_enable_emoji_completion(AdwEntryRow *self, gboolean enable_emoji_completion);
/**
 * adw_entry_row_get_attributes:
 * @self: parameter
 *
 * Gets the Pango attributes (stored only in DTK).
 *
 * Returns: (transfer full) (nullable): the attributes
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 PangoAttrList *adw_entry_row_get_attributes(AdwEntryRow *self);
/**
 * adw_entry_row_set_attributes:
 * @self: parameter
 * @attributes: parameter
 *
 * Sets the Pango attributes (stored only in DTK).
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_set_attributes(AdwEntryRow *self, PangoAttrList *attributes);
/**
 * adw_entry_row_get_activates_default:
 * @self: parameter
 *
 * Gets whether Enter activates the default widget.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 gboolean adw_entry_row_get_activates_default(AdwEntryRow *self);
/**
 * adw_entry_row_set_activates_default:
 * @self: parameter
 * @activates: parameter
 *
 * Sets whether Enter activates the default widget.
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 void adw_entry_row_set_activates_default(AdwEntryRow *self, gboolean activates);
/**
 * adw_entry_row_get_text_length:
 * @self: parameter
 *
 * Gets the text length.
 *
 * Returns: the length in characters
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 guint adw_entry_row_get_text_length(AdwEntryRow *self);
/**
 * adw_entry_row_get_max_length:
 * @self: parameter
 *
 * Gets the maximum text length.
 *
 * Returns: the maximum length
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 int adw_entry_row_get_max_length(AdwEntryRow *self);
/**
 * adw_entry_row_set_max_length:
 * @self: parameter
 * @max_length: parameter
 *
 * Sets the maximum text length.
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 void adw_entry_row_set_max_length(AdwEntryRow *self, int max_length);
/**
 * adw_entry_row_grab_focus_without_selecting:
 * @self: parameter
 *
 * Grabs focus without selecting the text.
 *
 * Returns: %TRUE if focused
 *
 * Since: 1.3
 */
ADW_AVAILABLE_IN_1_3 gboolean adw_entry_row_grab_focus_without_selecting(AdwEntryRow *self);

G_END_DECLS

#endif /* __ADW_ADW_ENTRY_ROW_H__ */
