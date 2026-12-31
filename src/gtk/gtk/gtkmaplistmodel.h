/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMapListModel (GTK 4). */
#ifndef __GTK_MAP_LIST_MODEL_H__
#define __GTK_MAP_LIST_MODEL_H__

#include <gio/gio.h>
#include <gtk/gtktypes.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

typedef gpointer (*GtkMapListModelMapFunc)(gpointer item, gpointer user_data);

#define GTK_TYPE_MAP_LIST_MODEL (gtk_map_list_model_get_type())
DTK_PUBLIC GType gtk_map_list_model_get_type(void);
G_DECLARE_FINAL_TYPE(GtkMapListModel, gtk_map_list_model, GTK, MAP_LIST_MODEL, GObject)
DTK_PUBLIC GtkMapListModel *gtk_map_list_model_new(GListModel *model,
						   GtkMapListModelMapFunc map_func,
						   gpointer user_data,
						   GDestroyNotify user_destroy);
DTK_PUBLIC void gtk_map_list_model_set_map_func(GtkMapListModel *self,
						GtkMapListModelMapFunc map_func,
						gpointer user_data,
						GDestroyNotify user_destroy);
DTK_PUBLIC void gtk_map_list_model_set_model(GtkMapListModel *self, GListModel *model);
DTK_PUBLIC GListModel *gtk_map_list_model_get_model(GtkMapListModel *self);
DTK_PUBLIC gboolean gtk_map_list_model_has_map(GtkMapListModel *self);
G_END_DECLS

#endif /* __GTK_MAP_LIST_MODEL_H__ */
