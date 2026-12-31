/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkViewport scrollable container. */
#ifndef __GTK_VIEWPORT_H__
#define __GTK_VIEWPORT_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkadjustment.h>

/**
 * SECTION:gtkviewport
 * @title: Viewport
 * @short_description: Scrollable clipping container
 *
 * #GtkViewport clips its child to its own allocation and scrolls it using a
 * pair of #GtkAdjustment objects. The viewport measures its child normally,
 * configures the adjustments from the child's size and translates/clips the
 * child according to the adjustment values.
 *
 * # Interaction with GtkScrolledWindow
 *
 * When a #GtkScrolledWindow contains a #GtkViewport, DTK lets the viewport
 * own scrolling: the scrolled window allocates the viewport to its visible
 * area and mirrors its adjustments to the viewport's adjustments instead of
 * translating the viewport itself. This avoids double scrolling regardless
 * of whether the same adjustment objects are shared.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_VIEWPORT:
 *
 * Gets the #GType of #GtkViewport.
 *
 * Since: 4.0
 */
#define GTK_TYPE_VIEWPORT (gtk_viewport_get_type())
/**
 * gtk_viewport_get_type:
 *
 * Returns the #GType identifier for #GtkViewport.
 *
 * Returns: the #GType of #GtkViewport
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_viewport_get_type(void);
/**
 * GtkViewport:
 *
 * Scrollable clipping container.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkViewport, gtk_viewport, GTK, VIEWPORT, GtkWidget)

/**
 * gtk_viewport_new:
 * @hadjustment: (nullable) the horizontal #GtkAdjustment
 * @vadjustment: (nullable) the vertical #GtkAdjustment
 *
 * Creates a new #GtkViewport. Missing adjustments are created internally.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_viewport_new(GtkAdjustment *hadjustment, GtkAdjustment *vadjustment);
/**
 * gtk_viewport_get_scroll_to_focus:
 * @viewport: a #GtkViewport
 *
 * Returns whether @viewport scrolls to newly focused descendants.
 *
 * Returns: %TRUE if scroll-to-focus is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_viewport_get_scroll_to_focus(GtkViewport *viewport);
/**
 * gtk_viewport_set_scroll_to_focus:
 * @viewport: a #GtkViewport
 * @scroll_to_focus: whether to scroll to focused children
 *
 * Sets whether @viewport should scroll to newly focused descendants. The
 * flag is stored for compatibility; focus scrolling is not implemented.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_viewport_set_scroll_to_focus(GtkViewport *viewport,
						 gboolean scroll_to_focus);
/**
 * gtk_viewport_set_child:
 * @viewport: a #GtkViewport
 * @child: (nullable) the child widget
 *
 * Sets the child widget of @viewport.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_viewport_set_child(GtkViewport *viewport, GtkWidget *child);
/**
 * gtk_viewport_get_child:
 * @viewport: a #GtkViewport
 *
 * Returns the child widget of @viewport, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_viewport_get_child(GtkViewport *viewport);
/**
 * gtk_viewport_get_hadjustment:
 * @viewport: a #GtkViewport
 *
 * Returns the horizontal adjustment of @viewport (DTK extension).
 *
 * Returns: (transfer none) the horizontal #GtkAdjustment
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkAdjustment *gtk_viewport_get_hadjustment(GtkViewport *viewport);
/**
 * gtk_viewport_get_vadjustment:
 * @viewport: a #GtkViewport
 *
 * Returns the vertical adjustment of @viewport (DTK extension).
 *
 * Returns: (transfer none) the vertical #GtkAdjustment
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkAdjustment *gtk_viewport_get_vadjustment(GtkViewport *viewport);

G_END_DECLS

#endif /* __GTK_VIEWPORT_H__ */
