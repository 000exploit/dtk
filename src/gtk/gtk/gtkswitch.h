/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSwitch two-state switch widget. */
#ifndef __GTK_SWITCH_H__
#define __GTK_SWITCH_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkswitch
 * @title: Switch
 * @short_description: Two-state switch widget
 *
 * Two-state switch widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SWITCH:
 *
 * Gets the #GType of #GtkSwitch.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SWITCH (gtk_switch_get_type())
/**
 * gtk_switch_get_type:
 *
 * Returns the #GType identifier for #GtkSwitch.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_switch_get_type(void);
/**
 * GtkSwitch:
 *
 * Represents the #GtkSwitch object type.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSwitch, gtk_switch, GTK, SWITCH, GtkWidget)

/**
 * gtk_switch_new:
 *
 * Creates a new #GtkSwitch.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_switch_new(void);
/**
 * gtk_switch_set_active:
 * @self: the instance
 * @is_active: whether the button is active
 *
 * Sets the active state of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_switch_set_active(GtkSwitch *self, gboolean is_active);
/**
 * gtk_switch_get_active:
 * @self: the instance
 *
 * Returns the active state of @self.
 *
 * Returns: %TRUE if active
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_switch_get_active(GtkSwitch *self);
/**
 * gtk_switch_set_state:
 * @self: the instance
 * @state: the state value
 *
 * Sets the visual state of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_switch_set_state(GtkSwitch *self, gboolean state);
/**
 * gtk_switch_get_state:
 * @self: the instance
 *
 * Returns the visual state of @self.
 *
 * Returns: %TRUE if the visual state is on
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_switch_get_state(GtkSwitch *self);

G_END_DECLS

#endif /* __GTK_SWITCH_H__ */
