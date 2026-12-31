/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwEnumListModel and AdwEnumListItem compatibility types. */
#ifndef __ADW_ENUM_LIST_MODEL_H__
#define __ADW_ENUM_LIST_MODEL_H__

#include <gio/gio.h>

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

G_BEGIN_DECLS

DTK_PUBLIC GType adw_enum_list_item_get_type(void);
#define ADW_TYPE_ENUM_LIST_ITEM (adw_enum_list_item_get_type())
G_DECLARE_FINAL_TYPE(AdwEnumListItem, adw_enum_list_item, ADW, ENUM_LIST_ITEM, GObject)

DTK_PUBLIC int adw_enum_list_item_get_value(AdwEnumListItem *self);
DTK_PUBLIC const char *adw_enum_list_item_get_name(AdwEnumListItem *self);
DTK_PUBLIC const char *adw_enum_list_item_get_nick(AdwEnumListItem *self);

DTK_PUBLIC GType adw_enum_list_model_get_type(void);
#define ADW_TYPE_ENUM_LIST_MODEL (adw_enum_list_model_get_type())
G_DECLARE_FINAL_TYPE(AdwEnumListModel, adw_enum_list_model, ADW, ENUM_LIST_MODEL, GObject)

DTK_PUBLIC AdwEnumListModel *adw_enum_list_model_new(GType enum_type) G_GNUC_WARN_UNUSED_RESULT;
DTK_PUBLIC GType adw_enum_list_model_get_enum_type(AdwEnumListModel *self);
DTK_PUBLIC guint adw_enum_list_model_find_position(AdwEnumListModel *self, int value);

G_END_DECLS

#endif /* __ADW_ENUM_LIST_MODEL_H__ */
