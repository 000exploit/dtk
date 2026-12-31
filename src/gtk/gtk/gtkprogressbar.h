/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkProgressBar progress indicator widget. */
#ifndef __GTK_PROGRESS_BAR_H__
#define __GTK_PROGRESS_BAR_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkprogressbar
 * @title: Progress Bar
 * @short_description: Progress indicator widget
 *
 * Progress indicator widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_PROGRESS_BAR:
 *
 * Gets the #GType of #GtkProgressBar.
 *
 * Since: 4.0
 */
#define GTK_TYPE_PROGRESS_BAR (gtk_progress_bar_get_type())
/**
 * gtk_progress_bar_get_type:
 *
 * Returns the #GType identifier for #GtkProgressBar.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_progress_bar_get_type(void);
/**
 * GtkProgressBar:
 *
 * Progress indicator widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkProgressBar, gtk_progress_bar, GTK, PROGRESS_BAR, GtkWidget)

/**
 * gtk_progress_bar_new:
 *
 * Creates a new #GtkProgressBar.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_progress_bar_new(void);
/**
 * gtk_progress_bar_pulse:
 * @pbar: a #GtkProgressBar
 *
 * Advances the pulse animation of @pbar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_progress_bar_pulse(GtkProgressBar *pbar);
/**
 * gtk_progress_bar_set_text:
 * @pbar: a #GtkProgressBar
 * @text: (nullable) the text
 *
 * Sets the text displayed by @pbar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_progress_bar_set_text(GtkProgressBar *pbar, const char *text);
/**
 * gtk_progress_bar_get_text:
 * @pbar: a #GtkProgressBar
 *
 * Returns the text of @pbar, or %NULL.
 *
 * Returns: (transfer none) (nullable) the text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_progress_bar_get_text(GtkProgressBar *pbar);
/**
 * gtk_progress_bar_set_fraction:
 * @pbar: a #GtkProgressBar
 * @fraction: the fraction, between 0.0 and 1.0
 *
 * Sets the progress fraction of @pbar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_progress_bar_set_fraction(GtkProgressBar *pbar, double fraction);
/**
 * gtk_progress_bar_get_fraction:
 * @pbar: a #GtkProgressBar
 *
 * Returns the progress fraction of @pbar.
 *
 * Returns: the progress fraction
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_progress_bar_get_fraction(GtkProgressBar *pbar);
/**
 * gtk_progress_bar_set_show_text:
 * @pbar: a #GtkProgressBar
 * @show_text: whether to show the progress text
 *
 * Sets whether @pbar displays its text.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_progress_bar_set_show_text(GtkProgressBar *pbar, gboolean show_text);
/**
 * gtk_progress_bar_get_show_text:
 * @pbar: a #GtkProgressBar
 *
 * Returns whether @pbar displays its text.
 *
 * Returns: %TRUE if text is shown
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_progress_bar_get_show_text(GtkProgressBar *pbar);
/**
 * gtk_progress_bar_set_inverted:
 * @pbar: a #GtkProgressBar
 * @inverted: whether to invert
 *
 * Sets whether @pbar grows in the reverse direction.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_progress_bar_set_inverted(GtkProgressBar *pbar, gboolean inverted);
/**
 * gtk_progress_bar_get_inverted:
 * @pbar: a #GtkProgressBar
 *
 * Returns whether @pbar is inverted.
 *
 * Returns: %TRUE if inverted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_progress_bar_get_inverted(GtkProgressBar *pbar);
/**
 * gtk_progress_bar_set_pulse_step:
 * @pbar: a #GtkProgressBar
 * @fraction: the fraction, between 0.0 and 1.0
 *
 * Sets the pulse step of @pbar.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_progress_bar_set_pulse_step(GtkProgressBar *pbar, double fraction);
/**
 * gtk_progress_bar_get_pulse_step:
 * @pbar: a #GtkProgressBar
 *
 * Returns the pulse step of @pbar.
 *
 * Returns: the pulse step
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_progress_bar_get_pulse_step(GtkProgressBar *pbar);

G_END_DECLS

#endif /* __GTK_PROGRESS_BAR_H__ */
