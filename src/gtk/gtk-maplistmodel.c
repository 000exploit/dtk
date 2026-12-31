/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMapListModel. */
#include "gtk-private.h"
#include <gtk/gtkmaplistmodel.h>

struct _GtkMapListModel {
	GObject parent_instance;
	GListModel *model;
	gulong model_handler;
	GtkMapListModelMapFunc map_func;
	gpointer user_data;
	GDestroyNotify user_destroy;
	GPtrArray *items; /* mapped items, owned refs */
	GType item_type;
	guint n_items;
};
static void map_model_iface_init(GListModelInterface *iface);
G_DEFINE_FINAL_TYPE_WITH_CODE(GtkMapListModel, gtk_map_list_model, G_TYPE_OBJECT,
			      G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, map_model_iface_init))
static void map_free_item(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		g_object_unref(item);
}
static gpointer map_ref_item(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		return g_object_ref(item);
	return item;
}
static void map_rebuild(GtkMapListModel *self, gboolean notify)
{
	guint old_n = self->n_items;
	self->n_items = 0;
	if (self->items) {
		g_ptr_array_set_size(self->items, 0);
	} else {
		self->items = g_ptr_array_new_with_free_func(map_free_item);
	}
	GType new_type = G_TYPE_INVALID;
	if (self->model) {
		guint n = g_list_model_get_n_items(self->model);
		for (guint i = 0; i < n; i++) {
			gpointer item = g_list_model_get_item(self->model, i);
			gpointer mapped = self->map_func ? self->map_func(item, self->user_data) : item;
			if (mapped != item)
				g_ptr_array_add(self->items, map_ref_item(mapped));
			else
				g_ptr_array_add(self->items, map_ref_item(item));
			if (item && G_IS_OBJECT(item) && mapped != item)
				g_object_unref(item);
			if (new_type == G_TYPE_INVALID && mapped)
				new_type = G_TYPE_CHECK_INSTANCE_TYPE(mapped, G_TYPE_OBJECT) ?
					G_OBJECT_TYPE(mapped) : G_TYPE_POINTER;
		}
	}
	self->n_items = self->items->len;
	if (new_type != G_TYPE_INVALID && new_type != self->item_type)
		self->item_type = new_type;
	if (notify && (old_n > 0 || self->n_items > 0))
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, self->n_items);
}
static void map_model_items_changed(GListModel *model, guint pos, guint removed, guint added,
				    gpointer data)
{
	(void)model; (void)pos; (void)removed; (void)added;
	map_rebuild(GTK_MAP_LIST_MODEL(data), TRUE);
}
static GType map_get_item_type(GListModel *model)
{
	GtkMapListModel *self = GTK_MAP_LIST_MODEL(model);
	return self->item_type != G_TYPE_INVALID ? self->item_type : G_TYPE_OBJECT;
}
static guint map_get_n_items(GListModel *model)
{
	return GTK_MAP_LIST_MODEL(model)->n_items;
}
static gpointer map_get_item(GListModel *model, guint pos)
{
	GtkMapListModel *self = GTK_MAP_LIST_MODEL(model);
	if (!self->items || pos >= self->items->len)
		return NULL;
	gpointer item = g_ptr_array_index(self->items, pos);
	return map_ref_item(item);
}
static void map_model_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = map_get_item_type;
	iface->get_n_items = map_get_n_items;
	iface->get_item = map_get_item;
}
static void gtk_map_list_model_dispose(GObject *object)
{
	GtkMapListModel *self = GTK_MAP_LIST_MODEL(object);
	if (self->model && self->model_handler) {
		g_signal_handler_disconnect(self->model, self->model_handler);
		self->model_handler = 0;
	}
	g_clear_object(&self->model);
	if (self->items) {
		g_ptr_array_set_size(self->items, 0);
	}
	G_OBJECT_CLASS(gtk_map_list_model_parent_class)->dispose(object);
}
static void gtk_map_list_model_finalize(GObject *object)
{
	GtkMapListModel *self = GTK_MAP_LIST_MODEL(object);
	g_clear_pointer(&self->items, g_ptr_array_unref);
	if (self->user_destroy) {
		self->user_destroy(self->user_data);
		self->user_destroy = NULL;
	}
	G_OBJECT_CLASS(gtk_map_list_model_parent_class)->finalize(object);
}
static void gtk_map_list_model_class_init(GtkMapListModelClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_map_list_model_dispose;
	G_OBJECT_CLASS(klass)->finalize = gtk_map_list_model_finalize;
}
static void gtk_map_list_model_init(GtkMapListModel *self)
{
	self->item_type = G_TYPE_INVALID;
	self->items = g_ptr_array_new_with_free_func(map_free_item);
}
GtkMapListModel *gtk_map_list_model_new(GListModel *model, GtkMapListModelMapFunc map_func,
					gpointer user_data, GDestroyNotify user_destroy)
{
	GtkMapListModel *self = g_object_new(GTK_TYPE_MAP_LIST_MODEL, NULL);
	self->map_func = map_func;
	self->user_data = user_data;
	self->user_destroy = user_destroy;
	gtk_map_list_model_set_model(self, model);
	return self;
}
void gtk_map_list_model_set_map_func(GtkMapListModel *self, GtkMapListModelMapFunc map_func,
				     gpointer user_data, GDestroyNotify user_destroy)
{
	g_return_if_fail(GTK_IS_MAP_LIST_MODEL(self));
	if (self->user_destroy)
		self->user_destroy(self->user_data);
	self->map_func = map_func;
	self->user_data = user_data;
	self->user_destroy = user_destroy;
	map_rebuild(self, TRUE);
}
void gtk_map_list_model_set_model(GtkMapListModel *self, GListModel *model)
{
	g_return_if_fail(GTK_IS_MAP_LIST_MODEL(self));
	if (self->model == model)
		return;
	if (self->model && self->model_handler) {
		g_signal_handler_disconnect(self->model, self->model_handler);
		self->model_handler = 0;
	}
	g_clear_object(&self->model);
	self->model = model ? g_object_ref(model) : NULL;
	if (self->model)
		self->model_handler = g_signal_connect(self->model, "items-changed",
						       G_CALLBACK(map_model_items_changed), self);
	map_rebuild(self, TRUE);
}
GListModel *gtk_map_list_model_get_model(GtkMapListModel *self)
{
	g_return_val_if_fail(GTK_IS_MAP_LIST_MODEL(self), NULL);
	return self->model;
}
gboolean gtk_map_list_model_has_map(GtkMapListModel *self)
{
	g_return_val_if_fail(GTK_IS_MAP_LIST_MODEL(self), FALSE);
	return self->map_func != NULL;
}
