/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkTextTagTable minimal tag table. */
#ifndef __GTK_TEXT_TAG_TABLE_H__
#define __GTK_TEXT_TAG_TABLE_H__

#include <glib-object.h>

/**
 * SECTION:gtktexttagtable
 * @title: Text Tag Tables
 * @short_description: Collection of text tags
 *
 * DTK provides a minimal #GtkTextTagTable container used by
 * #GtkTextBuffer. Tags and rich text attributes are not implemented.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkTextTag:
 *
 * A tag that can be applied to ranges of a #GtkTextBuffer.
 *
 * Since: 4.0
 */
#define GTK_TYPE_TEXT_TAG (gtk_text_tag_get_type())
/**
 * gtk_text_tag_get_type:
 *
 * Returns the #GType identifier for #GtkTextTag.
 *
 * Returns: the #GType of #GtkTextTag
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_text_tag_get_type(void);
G_DECLARE_FINAL_TYPE(GtkTextTag, gtk_text_tag, GTK, TEXT_TAG, GObject)

/**
 * gtk_text_tag_new:
 * @name: (nullable): tag name
 *
 * Creates a new #GtkTextTag.
 *
 * Returns: (transfer full): a new #GtkTextTag
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextTag *gtk_text_tag_new(const char *name);

/**
 * gtk_text_tag_get_name:
 * @tag: a #GtkTextTag
 *
 * Returns the tag name.
 *
 * Returns: (transfer none) (nullable): the tag name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_text_tag_get_name(GtkTextTag *tag);

/**
 * gtk_text_tag_set_priority:
 * @tag: a #GtkTextTag
 * @priority: the new priority
 *
 * Sets the priority of @tag. Higher priority tags override lower priority
 * tags.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_text_tag_set_priority(GtkTextTag *tag, int priority);

/**
 * gtk_text_tag_get_priority:
 * @tag: a #GtkTextTag
 *
 * Returns the priority of @tag.
 *
 * Returns: the priority
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_text_tag_get_priority(GtkTextTag *tag);

/**
 * GTK_TYPE_TEXT_TAG_TABLE:
 *
 * Gets the #GType of #GtkTextTagTable.
 *
 * Since: 4.0
 */
#define GTK_TYPE_TEXT_TAG_TABLE (gtk_text_tag_table_get_type())
/**
 * gtk_text_tag_table_get_type:
 *
 * Returns the #GType identifier for #GtkTextTagTable.
 *
 * Returns: the #GType of #GtkTextTagTable
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_text_tag_table_get_type(void);
/**
 * GtkTextTagTable:
 *
 * Minimal table of text tags.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkTextTagTable, gtk_text_tag_table, GTK, TEXT_TAG_TABLE, GObject)

/**
 * gtk_text_tag_table_new:
 *
 * Creates a new empty #GtkTextTagTable.
 *
 * Returns: (transfer full): a new #GtkTextTagTable
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextTagTable *gtk_text_tag_table_new(void);
/**
 * gtk_text_tag_table_lookup:
 * @table: a #GtkTextTagTable
 * @name: the tag name
 *
 * Looks up a tag by name (always %NULL in DTK).
 *
 * Returns: (transfer none) (nullable): the tag or %NULL
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextTag *gtk_text_tag_table_lookup(GtkTextTagTable *table, const char *name);
/**
 * gtk_text_tag_table_get_size:
 * @table: a #GtkTextTagTable
 *
 * Returns the number of tags in @table.
 *
 * Returns: the tag count
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_text_tag_table_get_size(GtkTextTagTable *table);

G_END_DECLS

#endif /* __GTK_TEXT_TAG_TABLE_H__ */
