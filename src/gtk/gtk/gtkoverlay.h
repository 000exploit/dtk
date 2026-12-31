/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkOverlay container. */
#ifndef __GTK_OVERLAY_H__
#define __GTK_OVERLAY_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkoverlay
 * @title: Overlay
 * @short_description: Stack widgets on top of a main child
 *
 * #GtkOverlay places a main child filling the whole allocation and any
 * number of overlay children on top of it. Overlay children are measured
 * independently and allocated according to their halign/valign and margins.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_OVERLAY:
 *
 * Gets the #GType of #GtkOverlay.
 *
 * Since: 4.0
 */
#define GTK_TYPE_OVERLAY (gtk_overlay_get_type())
/**
 * gtk_overlay_get_type:
 *
 * Returns the #GType identifier for #GtkOverlay.
 *
 * Returns: the #GType of #GtkOverlay
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_overlay_get_type(void);
/**
 * GtkOverlay:
 *
 * Container stacking overlay children over a main child.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkOverlay, gtk_overlay, GTK, OVERLAY, GtkWidget)

/**
 * gtk_overlay_new:
 *
 * Creates a new #GtkOverlay.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_overlay_new(void);
/**
 * gtk_overlay_add_overlay:
 * @overlay: a #GtkOverlay
 * @widget: the #GtkWidget to add as overlay
 *
 * Adds @widget as an overlay child on top of the main child.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_overlay_add_overlay(GtkOverlay *overlay, GtkWidget *widget);
/**
 * gtk_overlay_remove_overlay:
 * @overlay: a #GtkOverlay
 * @widget: the overlay child to remove
 *
 * Removes @widget from the overlay children and unparents it.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_overlay_remove_overlay(GtkOverlay *overlay, GtkWidget *widget);
/**
 * gtk_overlay_set_child:
 * @overlay: a #GtkOverlay
 * @child: (nullable) the main child widget
 *
 * Sets the main child of @overlay.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_overlay_set_child(GtkOverlay *overlay, GtkWidget *child);
/**
 * gtk_overlay_get_child:
 * @overlay: a #GtkOverlay
 *
 * Returns the main child of @overlay, or %NULL.
 *
 * Returns: (transfer none) (nullable) the main child
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_overlay_get_child(GtkOverlay *overlay);
/**
 * gtk_overlay_get_measure_overlay:
 * @overlay: a #GtkOverlay
 * @widget: an overlay child of @overlay
 *
 * Returns whether @widget contributes to the measurement of @overlay.
 *
 * Returns: %TRUE if @widget is measured
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_overlay_get_measure_overlay(GtkOverlay *overlay, GtkWidget *widget);
/**
 * gtk_overlay_set_measure_overlay:
 * @overlay: a #GtkOverlay
 * @widget: an overlay child of @overlay
 * @measure: whether @widget should be included in measurement
 *
 * Sets whether @widget contributes to the measurement of @overlay.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_overlay_set_measure_overlay(GtkOverlay *overlay, GtkWidget *widget,
						gboolean measure);
/**
 * gtk_overlay_get_clip_overlay:
 * @overlay: a #GtkOverlay
 * @widget: an overlay child of @overlay
 *
 * Returns whether @widget is clipped to the overlay bounds.
 *
 * Returns: %TRUE if clipped
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_overlay_get_clip_overlay(GtkOverlay *overlay, GtkWidget *widget);
/**
 * gtk_overlay_set_clip_overlay:
 * @overlay: a #GtkOverlay
 * @widget: an overlay child of @overlay
 * @clip: whether to clip @widget to the overlay bounds
 *
 * Sets whether @widget is clipped to the overlay bounds.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_overlay_set_clip_overlay(GtkOverlay *overlay, GtkWidget *widget,
					     gboolean clip);

G_END_DECLS

#endif /* __GTK_OVERLAY_H__ */
