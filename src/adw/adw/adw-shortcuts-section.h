/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw-shortcuts-section header. */
#ifndef __ADW_ADW_SHORTCUTS_SECTION_H__
#define __ADW_ADW_SHORTCUTS_SECTION_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include "adw-shortcuts-item.h"
#include <gio/gio.h>

/**
 * SECTION:adw-shortcuts-section
 * @title: AdwShortcutsSection
 * @short_description: A named list model of shortcuts
 *
 * A named list model of shortcuts
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SHORTCUTS_SECTION:
 *
 * Gets the #GType of #AdwShortcutsSection.
 *
 * Since: 1.8
 */
#define ADW_TYPE_SHORTCUTS_SECTION (adw_shortcuts_section_get_type())
/**
 * adw_shortcuts_section_get_type:
 *
 * Returns the #GType of #AdwShortcutsSection.
 *
 * Returns: the #GType
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 GType adw_shortcuts_section_get_type(void);
/**
 * AdwShortcutsSection:
 *
 * A titled list model of #AdwShortcutsItem.
 *
 * Since: 1.8
 */
G_DECLARE_FINAL_TYPE(AdwShortcutsSection, adw_shortcuts_section, ADW, SHORTCUTS_SECTION, GObject)
/**
 * adw_shortcuts_section_new:
 * @title: parameter
 *
 * Creates a new section.
 *
 * Returns: (transfer full): a new section
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 AdwShortcutsSection *adw_shortcuts_section_new(const char *title) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_shortcuts_section_get_title:
 * @self: parameter
 *
 * Gets the title.
 *
 * Returns: (transfer none) (nullable): the title
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 const char *adw_shortcuts_section_get_title(AdwShortcutsSection *self);
/**
 * adw_shortcuts_section_set_title:
 * @self: parameter
 * @title: parameter
 *
 * Sets the title.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_section_set_title(AdwShortcutsSection *self, const char *title);
/**
 * adw_shortcuts_section_add:
 * @self: parameter
 * @item: parameter
 *
 * Appends an item, taking ownership of @item.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_shortcuts_section_add(AdwShortcutsSection *self, AdwShortcutsItem *item);

G_END_DECLS

#endif /* __ADW_ADW_SHORTCUTS_SECTION_H__ */
