/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkStringList and GtkStringObject list model types. */
#ifndef __GTK_STRING_LIST_H__
#define __GTK_STRING_LIST_H__

#include <gio/gio.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtkstringlist
 * @title: String List
 * @short_description: List model of strings
 *
 * #GtkStringList is a #GListModel whose items are #GtkStringObject
 * instances. It provides a compact mutable string list with
 * ::items-changed notifications.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_STRING_OBJECT:
 *
 * Gets the #GType of #GtkStringObject.
 *
 * Since: 4.0
 */
#define GTK_TYPE_STRING_OBJECT (gtk_string_object_get_type())
/**
 * gtk_string_object_get_type:
 *
 * Returns the #GType identifier for #GtkStringObject.
 *
 * Returns: the #GType of #GtkStringObject
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_string_object_get_type(void);
/**
 * GtkStringObject:
 *
 * Object holding an immutable string, used as a #GtkStringList item.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkStringObject, gtk_string_object, GTK, STRING_OBJECT, GObject)

/**
 * gtk_string_object_new:
 * @string: the string to wrap
 *
 * Creates a new #GtkStringObject.
 *
 * Returns: (transfer full): a new #GtkStringObject
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStringObject *gtk_string_object_new(const char *string);
/**
 * gtk_string_object_get_string:
 * @self: a #GtkStringObject
 *
 * Returns the string of @self.
 *
 * Returns: (transfer none): the string
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_string_object_get_string(GtkStringObject *self);

/**
 * GTK_TYPE_STRING_LIST:
 *
 * Gets the #GType of #GtkStringList.
 *
 * Since: 4.0
 */
#define GTK_TYPE_STRING_LIST (gtk_string_list_get_type())
/**
 * gtk_string_list_get_type:
 *
 * Returns the #GType identifier for #GtkStringList.
 *
 * Returns: the #GType of #GtkStringList
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_string_list_get_type(void);
/**
 * GtkStringList:
 *
 * A #GListModel containing #GtkStringObject items.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkStringList, gtk_string_list, GTK, STRING_LIST, GObject)

/**
 * gtk_string_list_new:
 * @strings: (array zero-terminated=1) (nullable): strings to add
 *
 * Creates a new #GtkStringList containing copies of @strings.
 *
 * Returns: (transfer full): a new #GtkStringList
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStringList *gtk_string_list_new(const char *const *strings);
/**
 * gtk_string_list_append:
 * @self: a #GtkStringList
 * @string: the string to append
 *
 * Appends a copy of @string to @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_string_list_append(GtkStringList *self, const char *string);
/**
 * gtk_string_list_take:
 * @self: a #GtkStringList
 * @string: (transfer full): an owned string to append
 *
 * Appends @string to @self, taking ownership of it.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_string_list_take(GtkStringList *self, char *string);
/**
 * gtk_string_list_remove:
 * @self: a #GtkStringList
 * @position: the position to remove
 *
 * Removes the item at @position from @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_string_list_remove(GtkStringList *self, guint position);
/**
 * gtk_string_list_splice:
 * @self: a #GtkStringList
 * @position: the position to modify
 * @n_removals: the number of items to remove
 * @additions: (array zero-terminated=1) (nullable): strings to insert
 *
 * Removes @n_removals items and inserts copies of @additions at @position.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_string_list_splice(GtkStringList *self, guint position,
				       guint n_removals, const char *const *additions);
/**
 * gtk_string_list_get_string:
 * @self: a #GtkStringList
 * @position: the position to query
 *
 * Returns the string at @position.
 *
 * Returns: (transfer none) (nullable): the string, or %NULL when out of range
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_string_list_get_string(GtkStringList *self, guint position);
/**
 * gtk_string_list_find:
 * @self: a #GtkStringList
 * @string: the string to search for
 *
 * Finds the first position containing @string.
 *
 * Returns: the position, or %G_MAXUINT when not found
 *
 * Since: 4.18
 */
DTK_PUBLIC guint gtk_string_list_find(GtkStringList *self, const char *string);

G_END_DECLS

#endif /* __GTK_STRING_LIST_H__ */
