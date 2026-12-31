/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkBorder boxed type. */
#ifndef __GTK_BORDER_H__
#define __GTK_BORDER_H__

#include <glib-object.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtkborder
 * @title: Borders
 * @short_description: Border and padding rectangle
 *
 * Border and padding rectangle
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkBorder:
 * @left: left border width
 * @right: right border width
 * @top: top border width
 * @bottom: bottom border width
 *
 * A border/padding rectangle.
 *
 * Since: 4.0
 */
typedef struct _GtkBorder GtkBorder;
struct _GtkBorder {
	gint16 left;
	gint16 right;
	gint16 top;
	gint16 bottom;
};

/**
 * gtk_border_get_type:
 *
 * Returns the #GType identifier for #GtkBorder.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_border_get_type(void);
/**
 * gtk_border_new:
 *
 * Allocates a new zero-initialized #GtkBorder.
 *
 * Returns: (transfer full) a new #GtkBorder
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBorder *gtk_border_new(void) G_GNUC_MALLOC;
/**
 * gtk_border_copy:
 * @border_: the #GtkBorder
 *
 * Creates a copy of @border_.
 *
 * Returns: (transfer full) a copy of @border_
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkBorder *gtk_border_copy(const GtkBorder *border_);
/**
 * gtk_border_free:
 * @border_: the #GtkBorder
 *
 * Frees @border_.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_border_free(GtkBorder *border_);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkBorder, gtk_border_free)

G_END_DECLS

#endif /* __GTK_BORDER_H__ */
