/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSelectionFilterModel — items selected in a GtkSelectionModel. */
#include "gtk-private.h"
#include <gtk/gtkselectionfiltermodel.h>

struct _GtkSelectionFilterModel {
	GObject parent_instance;
	GtkSelectionModel *model; /* owned */
	gulong selection_handler;
	gulong items_handler;
	GArray *positions; /* guint positions into model */
};
static void sfm_iface_init(GListModelInterface *iface);
G_DEFINE_FINAL_TYPE_WITH_CODE(GtkSelectionFilterModel, gtk_selection_filter_model,
			      G_TYPE_OBJECT,
			      G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, sfm_iface_init))
static guint sfm_n_items(GListModel *model)
{
	GtkSelectionFilterModel *self = GTK_SELECTION_FILTER_MODEL(model);
	return self->positions ? self->positions->len : 0;
}
static GType sfm_item_type(GListModel *model)
{
	GtkSelectionFilterModel *self = GTK_SELECTION_FILTER_MODEL(model);
	return self->model ? g_list_model_get_item_type(G_LIST_MODEL(self->model)) :
			     G_TYPE_OBJECT;
}
static gpointer sfm_get_item(GListModel *model, guint pos)
{
	GtkSelectionFilterModel *self = GTK_SELECTION_FILTER_MODEL(model);
	if (!self->model || !self->positions || pos >= self->positions->len)
		return NULL;
	guint orig = g_array_index(self->positions, guint, pos);
	return g_list_model_get_item(G_LIST_MODEL(self->model), orig);
}
static void sfm_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = sfm_item_type;
	iface->get_n_items = sfm_n_items;
	iface->get_item = sfm_get_item;
}
static void sfm_rebuild(GtkSelectionFilterModel *self, gboolean notify)
{
	guint old_n = sfm_n_items(G_LIST_MODEL(self));
	if (self->positions)
		g_array_set_size(self->positions, 0);
	else
		self->positions = g_array_new(FALSE, FALSE, sizeof(guint));
	if (self->model) {
		guint n = g_list_model_get_n_items(G_LIST_MODEL(self->model));
		for (guint i = 0; i < n; i++) {
			if (gtk_selection_model_is_selected(self->model, i))
				g_array_append_val(self->positions, i);
		}
	}
	if (notify)
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, self->positions->len);
}
static void sfm_selection_changed(GtkSelectionModel *model, guint pos, guint n_items, gpointer data)
{
	(void)model; (void)pos; (void)n_items;
	sfm_rebuild(GTK_SELECTION_FILTER_MODEL(data), TRUE);
}
static void sfm_items_changed(GListModel *model, guint pos, guint removed, guint added, gpointer data)
{
	(void)model; (void)pos; (void)removed; (void)added;
	sfm_rebuild(GTK_SELECTION_FILTER_MODEL(data), TRUE);
}
static void gtk_selection_filter_model_dispose(GObject *object)
{
	GtkSelectionFilterModel *self = GTK_SELECTION_FILTER_MODEL(object);
	if (self->model) {
		if (self->selection_handler)
			g_signal_handler_disconnect(self->model, self->selection_handler);
		if (self->items_handler)
			g_signal_handler_disconnect(self->model, self->items_handler);
		self->selection_handler = self->items_handler = 0;
	}
	g_clear_object(&self->model);
	G_OBJECT_CLASS(gtk_selection_filter_model_parent_class)->dispose(object);
}
static void gtk_selection_filter_model_finalize(GObject *object)
{
	GtkSelectionFilterModel *self = GTK_SELECTION_FILTER_MODEL(object);
	if (self->positions)
		g_array_free(self->positions, TRUE);
	G_OBJECT_CLASS(gtk_selection_filter_model_parent_class)->finalize(object);
}
static void gtk_selection_filter_model_class_init(GtkSelectionFilterModelClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_selection_filter_model_dispose;
	G_OBJECT_CLASS(klass)->finalize = gtk_selection_filter_model_finalize;
}
static void gtk_selection_filter_model_init(GtkSelectionFilterModel *self)
{
	self->positions = g_array_new(FALSE, FALSE, sizeof(guint));
}
GtkSelectionFilterModel *gtk_selection_filter_model_new(GtkSelectionModel *model)
{
	GtkSelectionFilterModel *self = g_object_new(GTK_TYPE_SELECTION_FILTER_MODEL, NULL);
	gtk_selection_filter_model_set_model(self, model);
	return self;
}
void gtk_selection_filter_model_set_model(GtkSelectionFilterModel *self, GtkSelectionModel *model)
{
	g_return_if_fail(GTK_IS_SELECTION_FILTER_MODEL(self));
	if (self->model == model)
		return;
	if (self->model) {
		if (self->selection_handler)
			g_signal_handler_disconnect(self->model, self->selection_handler);
		if (self->items_handler)
			g_signal_handler_disconnect(self->model, self->items_handler);
		self->selection_handler = self->items_handler = 0;
		g_clear_object(&self->model);
	}
	self->model = model ? g_object_ref(model) : NULL;
	if (self->model) {
		self->selection_handler = g_signal_connect(self->model, "selection-changed",
							   G_CALLBACK(sfm_selection_changed), self);
		self->items_handler = g_signal_connect(self->model, "items-changed",
						       G_CALLBACK(sfm_items_changed), self);
	}
	sfm_rebuild(self, TRUE);
}
GtkSelectionModel *gtk_selection_filter_model_get_model(GtkSelectionFilterModel *self)
{
	g_return_val_if_fail(GTK_IS_SELECTION_FILTER_MODEL(self), NULL);
	return self->model;
}
