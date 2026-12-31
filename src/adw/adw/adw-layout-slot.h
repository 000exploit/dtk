/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwLayoutSlot widget. */
#ifndef __ADW_LAYOUT_SLOT_H__
#define __ADW_LAYOUT_SLOT_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-layout-slot
 * @title: AdwLayoutSlot
 * @short_description: Slot inside an AdwLayout
 *
 * Slot inside an AdwLayout.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_LAYOUT_SLOT:
 *
 * Gets the #GType of #AdwLayoutSlot.
 *
 * Since: 1.6
 */
#define ADW_TYPE_LAYOUT_SLOT (adw_layout_slot_get_type())
/**
 * adw_layout_slot_get_type:
 *
 * Returns the #GType of #AdwLayoutSlot.
 *
 * Returns: the #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_layout_slot_get_type(void);
/**
 * AdwLayoutSlot:
 *
 * A placeholder widget inside an #AdwLayout that receives a child from
 * #AdwMultiLayoutView by matching id. CSS node name is `layoutslot`.
 *
 * Since: 1.6
 */
G_DECLARE_FINAL_TYPE(AdwLayoutSlot, adw_layout_slot, ADW, LAYOUT_SLOT, GtkWidget)

/**
 * adw_layout_slot_new:
 * @id: the slot ID
 *
 * Creates a new #AdwLayoutSlot.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkWidget *adw_layout_slot_new(const char *id);
/**
 * adw_layout_slot_get_slot_id:
 * @self: an #AdwLayoutSlot
 *
 * Gets the slot ID.
 *
 * Returns: (transfer none): the slot ID
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 const char *adw_layout_slot_get_slot_id(AdwLayoutSlot *self);

G_END_DECLS

#endif /* __ADW_LAYOUT_SLOT_H__ */
