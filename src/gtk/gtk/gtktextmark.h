/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkTextMark text buffer mark. */
#ifndef __GTK_TEXT_MARK_H__
#define __GTK_TEXT_MARK_H__

#include <glib-object.h>

/**
 * SECTION:gtktextmark
 * @title: Text Marks
 * @short_description: Position markers in a text buffer
 *
 * A #GtkTextMark tracks a position in a #GtkTextBuffer. Marks are created
 * with gtk_text_buffer_create_mark(), can be named for later lookup and are
 * adjusted as text is inserted and deleted around them.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_TEXT_MARK:
 *
 * Gets the #GType of #GtkTextMark.
 *
 * Since: 4.0
 */
#define GTK_TYPE_TEXT_MARK (gtk_text_mark_get_type())
/**
 * gtk_text_mark_get_type:
 *
 * Returns the #GType identifier for #GtkTextMark.
 *
 * Returns: the #GType of #GtkTextMark
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_text_mark_get_type(void);
/**
 * GtkTextMark:
 *
 * Position marker in a #GtkTextBuffer.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkTextMark, gtk_text_mark, GTK, TEXT_MARK, GObject)

/**
 * gtk_text_mark_new:
 * @name: (nullable): the mark name
 * @left_gravity: whether the mark moves with text inserted at its position
 *
 * Creates a new unattached #GtkTextMark.
 *
 * Returns: (transfer full): a new #GtkTextMark
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextMark *gtk_text_mark_new(const char *name, gboolean left_gravity);
/**
 * gtk_text_mark_set_visible:
 * @mark: a #GtkTextMark
 * @setting: whether the mark is visible
 *
 * Sets whether the mark is drawn (stored only).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_mark_set_visible(GtkTextMark *mark, gboolean setting);
/**
 * gtk_text_mark_get_visible:
 * @mark: a #GtkTextMark
 *
 * Returns whether the mark is visible.
 *
 * Returns: %TRUE if visible
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_mark_get_visible(GtkTextMark *mark);
/**
 * gtk_text_mark_get_name:
 * @mark: a #GtkTextMark
 *
 * Returns the name of @mark.
 *
 * Returns: (transfer none) (nullable): the name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_text_mark_get_name(GtkTextMark *mark);
/**
 * gtk_text_mark_get_deleted:
 * @mark: a #GtkTextMark
 *
 * Returns whether @mark has been deleted.
 *
 * Returns: %TRUE if deleted
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_mark_get_deleted(GtkTextMark *mark);
/**
 * gtk_text_mark_get_buffer:
 * @mark: a #GtkTextMark
 *
 * Returns the buffer of @mark.
 *
 * Returns: (transfer none) (nullable): the #GtkTextBuffer
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextBuffer *gtk_text_mark_get_buffer(GtkTextMark *mark);
/**
 * gtk_text_mark_get_left_gravity:
 * @mark: a #GtkTextMark
 *
 * Returns the gravity of @mark.
 *
 * Returns: %TRUE for left gravity
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_text_mark_get_left_gravity(GtkTextMark *mark);

G_END_DECLS

#endif /* __GTK_TEXT_MARK_H__ */
