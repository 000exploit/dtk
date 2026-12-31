/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkActionable interface (source-compatible subset of GTK 4).
 */
#ifndef __GTK_ACTIONABLE_H__
#define __GTK_ACTIONABLE_H__

#include <glib-object.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtkactionable
 * @title: GtkActionable
 * @short_description: Interface for widgets associated with a GAction
 *
 * The #GtkActionable interface associates a widget with a named #GAction
 * and an optional target value.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_ACTIONABLE:
 *
 * Gets the #GType of the #GtkActionable interface.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ACTIONABLE (gtk_actionable_get_type())
/**
 * GTK_ACTIONABLE:
 * @inst: a widget instance
 *
 * Casts @inst to #GtkActionable.
 *
 * Since: 4.0
 */
#define GTK_ACTIONABLE(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), GTK_TYPE_ACTIONABLE, GtkActionable))
/**
 * GTK_IS_ACTIONABLE:
 * @inst: a widget instance
 *
 * Checks whether @inst implements #GtkActionable.
 *
 * Since: 4.0
 */
#define GTK_IS_ACTIONABLE(inst) \
	(G_TYPE_CHECK_INSTANCE_TYPE((inst), GTK_TYPE_ACTIONABLE))
/**
 * GTK_ACTIONABLE_GET_IFACE:
 * @inst: a widget instance
 *
 * Returns the #GtkActionableInterface of @inst.
 *
 * Since: 4.0
 */
#define GTK_ACTIONABLE_GET_IFACE(inst) \
	(G_TYPE_INSTANCE_GET_INTERFACE((inst), GTK_TYPE_ACTIONABLE, GtkActionableInterface))

/**
 * GtkActionable:
 *
 * Opaque type for a widget implementing #GtkActionable.
 *
 * Since: 4.0
 */
typedef struct _GtkActionable GtkActionable;
/**
 * GtkActionableInterface:
 * @g_iface: parent interface
 * @get_action_name: returns the action name
 * @set_action_name: sets the action name
 * @get_action_target_value: returns the action target value
 * @set_action_target_value: sets the action target value
 *
 * Interface vtable for #GtkActionable.
 *
 * Since: 4.0
 */
typedef struct _GtkActionableInterface {
	GTypeInterface g_iface;

	const char *(*get_action_name)(GtkActionable *actionable);
	void (*set_action_name)(GtkActionable *actionable, const char *action_name);
	GVariant *(*get_action_target_value)(GtkActionable *actionable);
	void (*set_action_target_value)(GtkActionable *actionable, GVariant *target_value);
} GtkActionableInterface;

/**
 * gtk_actionable_get_type:
 *
 * Returns the #GType of the #GtkActionable interface.
 *
 * Returns: the interface #GType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_actionable_get_type(void);
/**
 * gtk_actionable_get_action_name:
 * @actionable: a #GtkActionable
 *
 * Returns the action name associated with @actionable.
 *
 * Returns: (transfer none) (nullable): the action name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_actionable_get_action_name(GtkActionable *actionable);
/**
 * gtk_actionable_set_action_name:
 * @actionable: a #GtkActionable
 * @action_name: (nullable): an action name
 *
 * Sets the action name associated with @actionable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_actionable_set_action_name(GtkActionable *actionable,
					       const char *action_name);
/**
 * gtk_actionable_get_action_target_value:
 * @actionable: a #GtkActionable
 *
 * Returns the action target value of @actionable.
 *
 * Returns: (transfer none) (nullable): the target #GVariant
 *
 * Since: 4.0
 */
DTK_PUBLIC GVariant *gtk_actionable_get_action_target_value(GtkActionable *actionable);
/**
 * gtk_actionable_set_action_target_value:
 * @actionable: a #GtkActionable
 * @target_value: (nullable): a #GVariant target value
 *
 * Sets the action target value of @actionable.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_actionable_set_action_target_value(GtkActionable *actionable,
						       GVariant *target_value);
/**
 * gtk_actionable_set_action_target:
 * @actionable: a #GtkActionable
 * @format_string: a #GVariant format string
 * @...: arguments for @format_string
 *
 * Sets the target value of @actionable from a variant format string.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_actionable_set_action_target(GtkActionable *actionable,
						 const char *format_string, ...);
/**
 * gtk_actionable_set_detailed_action_name:
 * @actionable: a #GtkActionable
 * @detailed_action_name: (nullable): a detailed action name
 *
 * Sets the action name and target value of @actionable from a detailed
 * action name.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_actionable_set_detailed_action_name(GtkActionable *actionable,
							const char *detailed_action_name);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkActionable, g_object_unref)

G_END_DECLS

#endif /* __GTK_ACTIONABLE_H__ */
