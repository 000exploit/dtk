/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwToggle and AdwToggleGroup widgets. */
#ifndef __ADW_TOGGLE_GROUP_H__
#define __ADW_TOGGLE_GROUP_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-button-content.h"

/**
 * SECTION:adw-toggle-group
 * @title: AdwToggleGroup
 * @short_description: Group of mutually exclusive toggles
 *
 * Group of mutually exclusive toggles.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_TOGGLE:
 *
 * Gets the #GType of #AdwToggle.
 *
 * Since: 1.7
 */
#define ADW_TYPE_TOGGLE (adw_toggle_get_type())
/**
 * adw_toggle_get_type:
 *
 * Returns the #GType of #AdwToggle.
 *
 * Returns: the #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_toggle_get_type(void);
/**
 * AdwToggle:
 *
 * An item in an #AdwToggleGroup. AdwToggle is a plain #GObject describing
 * the label, icon, tooltip and optional custom child of one toggle.
 *
 * Since: 1.7
 */
G_DECLARE_FINAL_TYPE(AdwToggle, adw_toggle, ADW, TOGGLE, GObject)

/**
 * adw_toggle_new:
 *
 * Creates a new #AdwToggle.
 *
 * Returns: (transfer full): a new #AdwToggle
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwToggle *adw_toggle_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_toggle_get_name:
 * @self: an #AdwToggle
 *
 * Gets the optional unique name of @self.
 *
 * Returns: (transfer none) (nullable): the name
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *adw_toggle_get_name(AdwToggle *self);
/**
 * adw_toggle_set_name:
 * @self: an #AdwToggle
 * @name: (nullable): the name
 *
 * Sets the optional unique name of @self.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_name(AdwToggle *self, const char *name);
/**
 * adw_toggle_get_label:
 * @self: an #AdwToggle
 *
 * Gets the label.
 *
 * Returns: (transfer none) (nullable): the label
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *adw_toggle_get_label(AdwToggle *self);
/**
 * adw_toggle_set_label:
 * @self: an #AdwToggle
 * @label: (nullable): the label
 *
 * Sets the label.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_label(AdwToggle *self, const char *label);
/**
 * adw_toggle_get_use_underline:
 * @self: an #AdwToggle
 *
 * Gets whether the label uses underlines.
 *
 * Returns: %TRUE if underlines are used
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_toggle_get_use_underline(AdwToggle *self);
/**
 * adw_toggle_set_use_underline:
 * @self: an #AdwToggle
 * @use_underline: whether to use underlines
 *
 * Sets whether the label uses underlines.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_use_underline(AdwToggle *self,
							gboolean use_underline);
/**
 * adw_toggle_get_icon_name:
 * @self: an #AdwToggle
 *
 * Gets the icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *adw_toggle_get_icon_name(AdwToggle *self);
/**
 * adw_toggle_set_icon_name:
 * @self: an #AdwToggle
 * @icon_name: (nullable): the icon name
 *
 * Sets the icon name.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_icon_name(AdwToggle *self, const char *icon_name);
/**
 * adw_toggle_get_tooltip:
 * @self: an #AdwToggle
 *
 * Gets the tooltip text.
 *
 * Returns: (transfer none): the tooltip
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *adw_toggle_get_tooltip(AdwToggle *self);
/**
 * adw_toggle_set_tooltip:
 * @self: an #AdwToggle
 * @tooltip: (nullable): the tooltip
 *
 * Sets the tooltip text.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_tooltip(AdwToggle *self, const char *tooltip);
/**
 * adw_toggle_get_description:
 * @self: an #AdwToggle
 *
 * Gets the accessible description.
 *
 * Returns: (transfer none): the description
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 const char *adw_toggle_get_description(AdwToggle *self);
/**
 * adw_toggle_set_description:
 * @self: an #AdwToggle
 * @description: (nullable): the description
 *
 * Sets the accessible description (stored only).
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 void adw_toggle_set_description(AdwToggle *self,
						      const char *description);
/**
 * adw_toggle_get_child:
 * @self: an #AdwToggle
 *
 * Gets the custom child widget.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GtkWidget *adw_toggle_get_child(AdwToggle *self);
/**
 * adw_toggle_set_child:
 * @self: an #AdwToggle
 * @child: (nullable): a custom child widget
 *
 * Sets a custom child widget displayed inside the toggle.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_child(AdwToggle *self, GtkWidget *child);
/**
 * adw_toggle_get_enabled:
 * @self: an #AdwToggle
 *
 * Gets whether the toggle is enabled.
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_toggle_get_enabled(AdwToggle *self);
/**
 * adw_toggle_set_enabled:
 * @self: an #AdwToggle
 * @enabled: whether to enable the toggle
 *
 * Sets whether the toggle is enabled.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_set_enabled(AdwToggle *self, gboolean enabled);
/**
 * adw_toggle_get_index:
 * @self: an #AdwToggle
 *
 * Gets the index of @self in its toggle group.
 *
 * Returns: the index, or %G_MAXUINT when not in a group
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 guint adw_toggle_get_index(AdwToggle *self);

/**
 * ADW_TYPE_TOGGLE_GROUP:
 *
 * Gets the #GType of #AdwToggleGroup.
 *
 * Since: 1.7
 */
#define ADW_TYPE_TOGGLE_GROUP (adw_toggle_group_get_type())
/**
 * adw_toggle_group_get_type:
 *
 * Returns the #GType of #AdwToggleGroup.
 *
 * Returns: the #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_toggle_group_get_type(void);
/**
 * AdwToggleGroup:
 *
 * A group of exclusive toggles. CSS node name is `toggle-group`, and the
 * internal toggle buttons carry the `toggle` class.
 *
 * Since: 1.7
 */
G_DECLARE_FINAL_TYPE(AdwToggleGroup, adw_toggle_group, ADW, TOGGLE_GROUP, GtkWidget)

/**
 * adw_toggle_group_new:
 *
 * Creates a new #AdwToggleGroup.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GtkWidget *adw_toggle_group_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_toggle_group_add:
 * @self: an #AdwToggleGroup
 * @toggle: (transfer full): the toggle to add
 *
 * Adds @toggle to @self, taking ownership of it.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_add(AdwToggleGroup *self, AdwToggle *toggle);
/**
 * adw_toggle_group_remove:
 * @self: an #AdwToggleGroup
 * @toggle: the toggle to remove
 *
 * Removes @toggle from @self and destroys it.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_remove(AdwToggleGroup *self, AdwToggle *toggle);
/**
 * adw_toggle_group_remove_all:
 * @self: an #AdwToggleGroup
 *
 * Removes and destroys all toggles.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_remove_all(AdwToggleGroup *self);
/**
 * adw_toggle_group_get_toggle:
 * @self: an #AdwToggleGroup
 * @index: the toggle index
 *
 * Gets the toggle at @index.
 *
 * Returns: (transfer none) (nullable): the #AdwToggle
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwToggle *adw_toggle_group_get_toggle(AdwToggleGroup *self,
							    guint index);
/**
 * adw_toggle_group_get_toggle_by_name:
 * @self: an #AdwToggleGroup
 * @name: the toggle name
 *
 * Gets the toggle with @name.
 *
 * Returns: (transfer none) (nullable): the #AdwToggle
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwToggle *adw_toggle_group_get_toggle_by_name(AdwToggleGroup *self,
								    const char *name);
/**
 * adw_toggle_group_get_n_toggles:
 * @self: an #AdwToggleGroup
 *
 * Gets the number of toggles.
 *
 * Returns: the count
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 guint adw_toggle_group_get_n_toggles(AdwToggleGroup *self);
/**
 * adw_toggle_group_get_active:
 * @self: an #AdwToggleGroup
 *
 * Gets the active toggle index.
 *
 * Returns: the index, or %G_MAXUINT if none is active
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 guint adw_toggle_group_get_active(AdwToggleGroup *self);
/**
 * adw_toggle_group_set_active:
 * @self: an #AdwToggleGroup
 * @active: the new active index, or %G_MAXUINT for none
 *
 * Sets the active toggle.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_set_active(AdwToggleGroup *self, guint active);
/**
 * adw_toggle_group_get_active_name:
 * @self: an #AdwToggleGroup
 *
 * Gets the name of the active toggle.
 *
 * Returns: (transfer none) (nullable): the active name
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *adw_toggle_group_get_active_name(AdwToggleGroup *self);
/**
 * adw_toggle_group_set_active_name:
 * @self: an #AdwToggleGroup
 * @name: (nullable): the toggle name
 *
 * Sets the active toggle by name, or clears it when @name is %NULL.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_set_active_name(AdwToggleGroup *self,
							    const char *name);
/**
 * adw_toggle_group_get_homogeneous:
 * @self: an #AdwToggleGroup
 *
 * Gets whether toggles have equal size.
 *
 * Returns: %TRUE if homogeneous
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_toggle_group_get_homogeneous(AdwToggleGroup *self);
/**
 * adw_toggle_group_set_homogeneous:
 * @self: an #AdwToggleGroup
 * @homogeneous: whether toggles have equal size
 *
 * Sets whether toggles have equal size.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_set_homogeneous(AdwToggleGroup *self,
							    gboolean homogeneous);
/**
 * adw_toggle_group_get_can_shrink:
 * @self: an #AdwToggleGroup
 *
 * Gets whether toggles can shrink.
 *
 * Returns: %TRUE if they can shrink
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_toggle_group_get_can_shrink(AdwToggleGroup *self);
/**
 * adw_toggle_group_set_can_shrink:
 * @self: an #AdwToggleGroup
 * @can_shrink: whether toggles can shrink
 *
 * Sets whether toggles can shrink (stored only).
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toggle_group_set_can_shrink(AdwToggleGroup *self,
							   gboolean can_shrink);
/**
 * adw_toggle_group_get_toggles:
 * @self: an #AdwToggleGroup
 *
 * Gets a selection model of toggles. DTK does not implement
 * #GtkSelectionModel and returns %NULL.
 *
 * Returns: (transfer full) (nullable): %NULL
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GtkSelectionModel *adw_toggle_group_get_toggles(AdwToggleGroup *self)
	G_GNUC_WARN_UNUSED_RESULT;

G_END_DECLS

#endif /* __ADW_TOGGLE_GROUP_H__ */
