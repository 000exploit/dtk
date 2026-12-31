/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEnumList and GtkEnumListItem (GTK 4.24). */
#ifndef __GTK_ENUM_LIST_H__
#define __GTK_ENUM_LIST_H__

#include <gtk/gtktypes.h>
#include <gtk/gtkenums.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_ENUM_LIST_ITEM (gtk_enum_list_item_get_type())
DTK_PUBLIC GType gtk_enum_list_item_get_type(void);
G_DECLARE_FINAL_TYPE(GtkEnumListItem, gtk_enum_list_item, GTK, ENUM_LIST_ITEM, GObject)
DTK_PUBLIC int gtk_enum_list_item_get_value(GtkEnumListItem *self);
DTK_PUBLIC const char *gtk_enum_list_item_get_name(GtkEnumListItem *self);
DTK_PUBLIC const char *gtk_enum_list_item_get_nick(GtkEnumListItem *self);

#define GTK_TYPE_ENUM_LIST (gtk_enum_list_get_type())
DTK_PUBLIC GType gtk_enum_list_get_type(void);
G_DECLARE_FINAL_TYPE(GtkEnumList, gtk_enum_list, GTK, ENUM_LIST, GObject)
DTK_PUBLIC GtkEnumList *gtk_enum_list_new(GType enum_type) G_GNUC_WARN_UNUSED_RESULT;
DTK_PUBLIC GType gtk_enum_list_get_enum_type(GtkEnumList *self);
DTK_PUBLIC unsigned int gtk_enum_list_find(GtkEnumList *self, int value);
G_END_DECLS

#endif /* __GTK_ENUM_LIST_H__ */
