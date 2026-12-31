/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSeparator 1px divider widget. */
#ifndef __GTK_SEPARATOR_H__
#define __GTK_SEPARATOR_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkseparator
 * @title: Separator
 * @short_description: 1-pixel divider widget
 *
 * 1-pixel divider widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_SEPARATOR:
 *
 * Gets the #GType of #GtkSeparator.
 *
 * Since: 4.0
 */
#define GTK_TYPE_SEPARATOR (gtk_separator_get_type())
/**
 * gtk_separator_get_type:
 *
 * Returns the #GType identifier for #GtkSeparator.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_separator_get_type(void);
/**
 * GtkSeparator:
 *
 * 1-pixel divider widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkSeparator, gtk_separator, GTK, SEPARATOR, GtkWidget)

/**
 * gtk_separator_new:
 * @orientation: the #GtkOrientation
 *
 * Creates a new #GtkSeparator with the given orientation.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_separator_new(GtkOrientation orientation);

G_END_DECLS

#endif /* __GTK_SEPARATOR_H__ */
