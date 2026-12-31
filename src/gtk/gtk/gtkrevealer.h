/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkRevealer widget. */
#ifndef __GTK_REVEALER_H__
#define __GTK_REVEALER_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkrevealer
 * @title: Revealer
 * @short_description: Animate the visibility of a child widget
 *
 * #GtkRevealer animates a child from hidden to visible (or back) using a
 * fade and/or slide transition. Transitions with duration 0 or type
 * %GTK_REVEALER_TRANSITION_TYPE_NONE switch immediately. Animations are
 * driven by a GLib timeout source that is cancelled when the widget is
 * unmapped, disposed or the direction is reversed.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_REVEALER:
 *
 * Gets the #GType of #GtkRevealer.
 *
 * Since: 4.0
 */
#define GTK_TYPE_REVEALER (gtk_revealer_get_type())
/**
 * gtk_revealer_get_type:
 *
 * Returns the #GType identifier for #GtkRevealer.
 *
 * Returns: the #GType of #GtkRevealer
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_revealer_get_type(void);
/**
 * GtkRevealer:
 *
 * Widget animating a child between hidden and revealed states.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkRevealer, gtk_revealer, GTK, REVEALER, GtkWidget)

/**
 * gtk_revealer_new:
 *
 * Creates a new #GtkRevealer. The child starts hidden; call
 * gtk_revealer_set_child() and gtk_revealer_set_reveal_child().
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_revealer_new(void);
/**
 * gtk_revealer_get_reveal_child:
 * @revealer: a #GtkRevealer
 *
 * Returns whether the revealer is set to reveal its child.
 *
 * Returns: %TRUE if the reveal target is visible
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_revealer_get_reveal_child(GtkRevealer *revealer);
/**
 * gtk_revealer_set_reveal_child:
 * @revealer: a #GtkRevealer
 * @reveal_child: whether to reveal the child
 *
 * Starts revealing or hiding the child of @revealer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_revealer_set_reveal_child(GtkRevealer *revealer, gboolean reveal_child);
/**
 * gtk_revealer_get_child_revealed:
 * @revealer: a #GtkRevealer
 *
 * Returns whether the child is fully revealed and the transition completed.
 *
 * Returns: %TRUE if the child is fully revealed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_revealer_get_child_revealed(GtkRevealer *revealer);
/**
 * gtk_revealer_get_transition_duration:
 * @revealer: a #GtkRevealer
 *
 * Returns the transition duration in milliseconds.
 *
 * Returns: the duration
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_revealer_get_transition_duration(GtkRevealer *revealer);
/**
 * gtk_revealer_set_transition_duration:
 * @revealer: a #GtkRevealer
 * @duration: the duration in milliseconds
 *
 * Sets the transition duration in milliseconds.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_revealer_set_transition_duration(GtkRevealer *revealer, guint duration);
/**
 * gtk_revealer_get_transition_type:
 * @revealer: a #GtkRevealer
 *
 * Returns the transition type of @revealer.
 *
 * Returns: the #GtkRevealerTransitionType
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkRevealerTransitionType gtk_revealer_get_transition_type(GtkRevealer *revealer);
/**
 * gtk_revealer_set_transition_type:
 * @revealer: a #GtkRevealer
 * @transition: the #GtkRevealerTransitionType
 *
 * Sets the transition type of @revealer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_revealer_set_transition_type(GtkRevealer *revealer,
						 GtkRevealerTransitionType transition);
/**
 * gtk_revealer_set_child:
 * @revealer: a #GtkRevealer
 * @child: (nullable) the child widget
 *
 * Sets the child of @revealer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_revealer_set_child(GtkRevealer *revealer, GtkWidget *child);
/**
 * gtk_revealer_get_child:
 * @revealer: a #GtkRevealer
 *
 * Returns the child of @revealer, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_revealer_get_child(GtkRevealer *revealer);

G_END_DECLS

#endif /* __GTK_REVEALER_H__ */
