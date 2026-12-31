/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkScrolledWindow container with clipped, translated child viewport. */
#ifndef __GTK_SCROLLED_WINDOW_H__
#define __GTK_SCROLLED_WINDOW_H__

#include <gtk/gtkwidget.h>
#include <gtk/gtkadjustment.h>

/**
 * SECTION:gtkscrolledwindow
 * @title: Scrolled Window
 * @short_description: Container with a clipped, scrolled viewport
 *
 * Container with a clipped, scrolled viewport
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SCROLLED_WINDOW:
 *
 * Gets the #GType of #GtkScrolledWindow.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SCROLLED_WINDOW (gtk_scrolled_window_get_type())
/**
 * gtk_scrolled_window_get_type:
 *
 * Returns the #GType identifier for #GtkScrolledWindow.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_scrolled_window_get_type(void);
/**
 * GtkScrolledWindow:
 *
 * Container with a clipped, scrolled child viewport.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkScrolledWindow, gtk_scrolled_window, GTK, SCROLLED_WINDOW, GtkWidget)

/**
 * gtk_scrolled_window_new:
 *
 * Creates a new #GtkScrolledWindow.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_scrolled_window_new(void);
/**
 * gtk_scrolled_window_set_child:
 * @scrolled_window: a #GtkScrolledWindow
 * @child: (nullable) the child node or widget
 *
 * Sets the child widget of @scrolled_window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_child(GtkScrolledWindow *scrolled_window,
					      GtkWidget *child);
/**
 * gtk_scrolled_window_get_child:
 * @scrolled_window: a #GtkScrolledWindow
 *
 * Returns the child widget of @scrolled_window, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_scrolled_window_get_child(GtkScrolledWindow *scrolled_window);
/**
 * gtk_scrolled_window_set_hadjustment:
 * @scrolled_window: a #GtkScrolledWindow
 * @hadjustment: (nullable) a #GtkAdjustment
 *
 * Sets the horizontal adjustment of @scrolled_window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_hadjustment(GtkScrolledWindow *scrolled_window,
						    GtkAdjustment *hadjustment);
/**
 * gtk_scrolled_window_set_vadjustment:
 * @scrolled_window: a #GtkScrolledWindow
 * @vadjustment: (nullable) a #GtkAdjustment
 *
 * Sets the vertical adjustment of @scrolled_window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_vadjustment(GtkScrolledWindow *scrolled_window,
						    GtkAdjustment *vadjustment);
/**
 * gtk_scrolled_window_get_hadjustment:
 * @scrolled_window: a #GtkScrolledWindow
 *
 * Returns the horizontal adjustment of @scrolled_window.
 *
 * Returns: (transfer none) the horizontal #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_scrolled_window_get_hadjustment(
	GtkScrolledWindow *scrolled_window);
/**
 * gtk_scrolled_window_get_vadjustment:
 * @scrolled_window: a #GtkScrolledWindow
 *
 * Returns the vertical adjustment of @scrolled_window.
 *
 * Returns: (transfer none) the vertical #GtkAdjustment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAdjustment *gtk_scrolled_window_get_vadjustment(
	GtkScrolledWindow *scrolled_window);
/**
 * gtk_scrolled_window_set_policy:
 * @scrolled_window: a #GtkScrolledWindow
 * @hscrollbar_policy: the horizontal scrollbar #GtkPolicyType
 * @vscrollbar_policy: the vertical scrollbar #GtkPolicyType
 *
 * Sets the horizontal and vertical scrollbar policies.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_policy(GtkScrolledWindow *scrolled_window,
					       GtkPolicyType hscrollbar_policy,
					       GtkPolicyType vscrollbar_policy);
/**
 * gtk_scrolled_window_get_policy:
 * @scrolled_window: a #GtkScrolledWindow
 * @hscrollbar_policy: (nullable) (out) the horizontal scrollbar #GtkPolicyType
 * @vscrollbar_policy: (nullable) (out) the vertical scrollbar #GtkPolicyType
 *
 * Retrieves the horizontal and vertical scrollbar policies.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_get_policy(GtkScrolledWindow *scrolled_window,
					       GtkPolicyType *hscrollbar_policy,
					       GtkPolicyType *vscrollbar_policy);
/**
 * gtk_scrolled_window_get_min_content_width:
 * @scrolled_window: a #GtkScrolledWindow
 *
 * Returns the minimum content width of @scrolled_window.
 *
 * Returns: the minimum content width
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_scrolled_window_get_min_content_width(GtkScrolledWindow *scrolled_window);
/**
 * gtk_scrolled_window_set_min_content_width:
 * @scrolled_window: a #GtkScrolledWindow
 * @width: the width
 *
 * Sets the minimum content width of @scrolled_window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_min_content_width(GtkScrolledWindow *scrolled_window,
							  int width);
/**
 * gtk_scrolled_window_get_min_content_height:
 * @scrolled_window: a #GtkScrolledWindow
 *
 * Returns the minimum content height of @scrolled_window.
 *
 * Returns: the minimum content height
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_scrolled_window_get_min_content_height(GtkScrolledWindow *scrolled_window);
DTK_PUBLIC void gtk_scrolled_window_set_max_content_height(GtkScrolledWindow *scrolled_window,
							   int height);
DTK_PUBLIC int gtk_scrolled_window_get_max_content_height(GtkScrolledWindow *scrolled_window);
DTK_PUBLIC void gtk_scrolled_window_set_propagate_natural_height(GtkScrolledWindow *window_,
								 gboolean propagate);
DTK_PUBLIC gboolean gtk_scrolled_window_get_propagate_natural_height(
	GtkScrolledWindow *window_);
/**
 * gtk_scrolled_window_set_min_content_height:
 * @scrolled_window: a #GtkScrolledWindow
 * @height: the height
 *
 * Sets the minimum content height of @scrolled_window.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_min_content_height(GtkScrolledWindow *scrolled_window,
							   int height);
/**
 * gtk_scrolled_window_set_overlay_scrolling:
 * @scrolled_window: a #GtkScrolledWindow
 * @overlay_scrolling: whether scrolling overlays the content
 *
 * Sets whether scrollbars overlay the content.
 *
 * The value is stored for compatibility; DTK always draws scrollbars inside
 * the allocation.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_scrolled_window_set_overlay_scrolling(GtkScrolledWindow *scrolled_window,
							  gboolean overlay_scrolling);
/**
 * gtk_scrolled_window_get_overlay_scrolling:
 * @scrolled_window: a #GtkScrolledWindow
 *
 * Returns whether scrollbars overlay the content.
 *
 * Returns: %TRUE if overlay scrolling is set
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_scrolled_window_get_overlay_scrolling(
	GtkScrolledWindow *scrolled_window);

DTK_PUBLIC void gtk_scrolled_window_set_kinetic_scrolling(GtkScrolledWindow *self, gboolean kinetic);
DTK_PUBLIC gboolean gtk_scrolled_window_get_kinetic_scrolling(GtkScrolledWindow *self);
G_END_DECLS

#endif /* __GTK_SCROLLED_WINDOW_H__ */
