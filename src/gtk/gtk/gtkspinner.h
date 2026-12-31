/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSpinner activity indicator widget. */
#ifndef __GTK_SPINNER_H__
#define __GTK_SPINNER_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkspinner
 * @title: Spinner
 * @short_description: Activity indicator widget
 *
 * Activity indicator widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SPINNER:
 *
 * Gets the #GType of #GtkSpinner.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SPINNER (gtk_spinner_get_type())
/**
 * gtk_spinner_get_type:
 *
 * Returns the #GType identifier for #GtkSpinner.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_spinner_get_type(void);
/**
 * GtkSpinner:
 *
 * Activity indicator widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSpinner, gtk_spinner, GTK, SPINNER, GtkWidget)

/**
 * gtk_spinner_new:
 *
 * Creates a new #GtkSpinner.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_spinner_new(void);
/**
 * gtk_spinner_start:
 * @spinner: a #GtkSpinner
 *
 * Starts the animation of @spinner.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spinner_start(GtkSpinner *spinner);
/**
 * gtk_spinner_stop:
 * @spinner: a #GtkSpinner
 *
 * Stops the animation of @spinner.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spinner_stop(GtkSpinner *spinner);
/**
 * gtk_spinner_set_spinning:
 * @spinner: a #GtkSpinner
 * @spinning: whether the spinner is spinning
 *
 * Sets whether @spinner is spinning.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_spinner_set_spinning(GtkSpinner *spinner, gboolean spinning);
/**
 * gtk_spinner_get_spinning:
 * @spinner: a #GtkSpinner
 *
 * Returns whether @spinner is spinning.
 *
 * Returns: %TRUE if spinning
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_spinner_get_spinning(GtkSpinner *spinner);
/**
 * gtk_spinner_set_size:
 * @spinner: a #GtkSpinner
 * @size: the size
 *
 * Sets the requested size of @spinner in pixels.
 *
 * This is a DTK extension.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_spinner_set_size(GtkSpinner *spinner, int size);
/**
 * gtk_spinner_get_size:
 * @spinner: a #GtkSpinner
 *
 * Returns the requested size of @spinner in pixels.
 *
 * This is a DTK extension.
 *
 * Returns: the requested size in pixels
 *
 * Since: 4.24
 */
DTK_PUBLIC int gtk_spinner_get_size(GtkSpinner *spinner);

G_END_DECLS

#endif /* __GTK_SPINNER_H__ */
