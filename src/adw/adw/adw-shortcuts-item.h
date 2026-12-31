/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-shortcuts-item header. */
#ifndef __ADW_ADW_SHORTCUTS_ITEM_H__
#define __ADW_ADW_SHORTCUTS_ITEM_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-shortcuts-item
 * @title: AdwShortcutsItem
 * @short_description: An entry in a shortcuts section
 *
 * An entry in a shortcuts section
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SHORTCUTS_ITEM:
 *
 * Gets the #GType of #AdwShortcutsItem.
 *
 * Since: 1.8
 */
#define ADW_TYPE_SHORTCUTS_ITEM (adw_shortcuts_item_get_type())
/**
 * adw_shortcuts_item_get_type:
 *
 * Returns the #GType of #AdwShortcutsItem.
 *
 * Returns: the #GType
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 GType adw_shortcuts_item_get_type(void);
/**
 * AdwShortcutsItem:
 *
 * A shortcut action with title, subtitle and accelerator.
 *
 * Since: 1.8
 */
G_DECLARE_FINAL_TYPE(AdwShortcutsItem, adw_shortcuts_item, ADW, SHORTCUTS_ITEM, GObject)
/**
 * adw_shortcuts_item_new:
 * @title: parameter
 * @accelerator: parameter
 *
 * Creates a new item.
 *
 * Returns: (transfer full): a new item
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 AdwShortcutsItem *adw_shortcuts_item_new(const char *title, const char *accelerator) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_shortcuts_item_new_from_action:
 * @title: parameter
 * @action_name: parameter
 *
 * Creates a new item bound to an action name.
 *
 * Returns: (transfer full): a new item
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 AdwShortcutsItem *adw_shortcuts_item_new_from_action(const char *title, const char *action_name) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_shortcuts_item_get_title:
 * @self: parameter
 *
 * Gets the title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 const char *adw_shortcuts_item_get_title(AdwShortcutsItem *self);
/**
 * adw_shortcuts_item_set_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the title.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_item_set_title(AdwShortcutsItem *self, const char *title);
/**
 * adw_shortcuts_item_get_subtitle:
 * @self: parameter
 *
 * Gets the subtitle.
 *
 * Returns: (transfer none): the subtitle
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 const char *adw_shortcuts_item_get_subtitle(AdwShortcutsItem *self);
/**
 * adw_shortcuts_item_set_subtitle:
 * @self: parameter
 * @subtitle: parameter
 *
 * Sets the subtitle.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_item_set_subtitle(AdwShortcutsItem *self, const char *subtitle);
/**
 * adw_shortcuts_item_get_accelerator:
 * @self: parameter
 *
 * Gets the accelerator.
 *
 * Returns: (transfer none): the accelerator
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 const char *adw_shortcuts_item_get_accelerator(AdwShortcutsItem *self);
/**
 * adw_shortcuts_item_set_accelerator:
 * @self: parameter
 * @accelerator: parameter
 *
 * Sets the accelerator.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_item_set_accelerator(AdwShortcutsItem *self, const char *accelerator);
/**
 * adw_shortcuts_item_get_action_name:
 * @self: parameter
 *
 * Gets the action name.
 *
 * Returns: (transfer none): the action name
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 const char *adw_shortcuts_item_get_action_name(AdwShortcutsItem *self);
/**
 * adw_shortcuts_item_set_action_name:
 * @self: parameter
 * @action_name: parameter
 *
 * Sets the action name.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_item_set_action_name(AdwShortcutsItem *self, const char *action_name);
/**
 * adw_shortcuts_item_get_direction:
 * @self: parameter
 *
 * Gets the text direction.
 *
 * Returns: the #GtkTextDirection
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 GtkTextDirection adw_shortcuts_item_get_direction(AdwShortcutsItem *self);
/**
 * adw_shortcuts_item_set_direction:
 * @self: parameter
 * @direction: parameter
 *
 * Sets the text direction.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_item_set_direction(AdwShortcutsItem *self, GtkTextDirection direction);

G_END_DECLS

#endif /* __ADW_ADW_SHORTCUTS_ITEM_H__ */
