/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerScroll. */
#ifndef __GTK_EVENT_CONTROLLER_SCROLL_H__
#define __GTK_EVENT_CONTROLLER_SCROLL_H__

#include <gdk/gdk.h>
#include <gtk/gtkeventcontroller.h>

/**
 * SECTION:gtkeventcontrollerscroll
 * @title: Event Controller Scroll
 * @short_description: Event controller for scroll events
 *
 * Handles scroll events from mice and touchpads, emitting scroll,
 * scroll-begin, scroll-end and decelerate signals.
 */

G_BEGIN_DECLS

/**
 * GtkEventControllerScrollFlags:
 * @GTK_EVENT_CONTROLLER_SCROLL_NONE: Don't emit scroll.
 * @GTK_EVENT_CONTROLLER_SCROLL_VERTICAL: Emit scroll with vertical deltas.
 * @GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL: Emit scroll with horizontal deltas.
 * @GTK_EVENT_CONTROLLER_SCROLL_DISCRETE: Only emit deltas that are multiples of 1.
 * @GTK_EVENT_CONTROLLER_SCROLL_KINETIC: Emit decelerate after continuous scroll finishes.
 * @GTK_EVENT_CONTROLLER_SCROLL_PHYSICAL_DIRECTION: Prefer physical direction over logical direction.
 * @GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES: Emit scroll on both axes.
 *
 * Describes the behavior of a #GtkEventControllerScroll.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_EVENT_CONTROLLER_SCROLL_NONE = 0,
	GTK_EVENT_CONTROLLER_SCROLL_VERTICAL = 1 << 0,
	GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL = 1 << 1,
	GTK_EVENT_CONTROLLER_SCROLL_DISCRETE = 1 << 2,
	GTK_EVENT_CONTROLLER_SCROLL_KINETIC = 1 << 3,
	GTK_EVENT_CONTROLLER_SCROLL_PHYSICAL_DIRECTION = 1 << 4,
	GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES =
		(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL | GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL)
} GtkEventControllerScrollFlags;

/**
 * GTK_TYPE_EVENT_CONTROLLER_SCROLL:
 *
 * Gets the #GType of #GtkEventControllerScroll.
 *
 * Since: 4.0
 */
#define GTK_TYPE_EVENT_CONTROLLER_SCROLL (gtk_event_controller_scroll_get_type())
/**
 * gtk_event_controller_scroll_get_type:
 *
 * Returns the #GType identifier for #GtkEventControllerScroll.
 *
 * Returns: the #GType of #GtkEventControllerScroll
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_event_controller_scroll_get_type(void);
/**
 * GTK_TYPE_EVENT_CONTROLLER_SCROLL_FLAGS:
 *
 * Gets the #GType of #GtkEventControllerScrollFlags.
 *
 * Since: 4.24
 */
#define GTK_TYPE_EVENT_CONTROLLER_SCROLL_FLAGS (gtk_event_controller_scroll_flags_get_type())
/**
 * gtk_event_controller_scroll_flags_get_type:
 *
 * Returns the #GType identifier for #GtkEventControllerScrollFlags.
 *
 * Returns: the #GType of #GtkEventControllerScrollFlags
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_event_controller_scroll_flags_get_type(void);
/**
 * GtkEventControllerScroll:
 *
 * Event controller that handles scroll events.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkEventControllerScroll, gtk_event_controller_scroll, GTK,
			 EVENT_CONTROLLER_SCROLL, GtkEventController)
/**
 * GtkEventControllerScrollClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkEventControllerScroll.
 *
 * Since: 4.24
 */
struct _GtkEventControllerScrollClass {
	GtkEventControllerClass parent_class;
	gpointer padding[8];
};

/**
 * gtk_event_controller_scroll_new:
 * @flags: the #GtkEventControllerScrollFlags
 *
 * Creates a new scroll event controller.
 *
 * Returns: (transfer full): a new #GtkEventControllerScroll
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEventController *gtk_event_controller_scroll_new(GtkEventControllerScrollFlags flags);
/**
 * gtk_event_controller_scroll_set_flags:
 * @scroll: a #GtkEventControllerScroll
 * @flags: the new #GtkEventControllerScrollFlags
 *
 * Sets the flags conditioning @scroll behavior.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_event_controller_scroll_set_flags(GtkEventControllerScroll *scroll,
						       GtkEventControllerScrollFlags flags);
/**
 * gtk_event_controller_scroll_get_flags:
 * @scroll: a #GtkEventControllerScroll
 *
 * Gets the flags conditioning @scroll behavior.
 *
 * Returns: the #GtkEventControllerScrollFlags
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEventControllerScrollFlags gtk_event_controller_scroll_get_flags(GtkEventControllerScroll *scroll);
/**
 * gtk_event_controller_scroll_get_unit:
 * @scroll: a #GtkEventControllerScroll
 *
 * Gets the scroll unit of the last scroll signal received.
 *
 * Returns: the #GdkScrollUnit
 *
 * Since: 4.8
 */
DTK_PUBLIC GdkScrollUnit gtk_event_controller_scroll_get_unit(GtkEventControllerScroll *scroll);

G_END_DECLS

#endif /* __GTK_EVENT_CONTROLLER_SCROLL_H__ */
