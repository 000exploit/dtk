/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEnumList / GtkEnumListItem. */
#include "gtk-private.h"
#include <gtk/gtkenumlist.h>

struct _GtkEnumListItem {
	GObject parent_instance;
	int value;
	const char *name;
	const char *nick;
};
G_DEFINE_FINAL_TYPE(GtkEnumListItem, gtk_enum_list_item, G_TYPE_OBJECT)
static void gtk_enum_list_item_class_init(GtkEnumListItemClass *klass) { (void)klass; }
static void gtk_enum_list_item_init(GtkEnumListItem *self) { (void)self; }

int gtk_enum_list_item_get_value(GtkEnumListItem *self)
{
	return self ? self->value : 0;
}
const char *gtk_enum_list_item_get_name(GtkEnumListItem *self)
{
	return self ? self->name : NULL;
}
const char *gtk_enum_list_item_get_nick(GtkEnumListItem *self)
{
	return self ? self->nick : NULL;
}

struct _GtkEnumList {
	GObject parent_instance;
	GType enum_type;
	GArray *values; /* int */
	GPtrArray *names;
	GPtrArray *nicks;
};
static void enum_list_model_iface_init(GListModelInterface *iface);
G_DEFINE_FINAL_TYPE_WITH_CODE(GtkEnumList, gtk_enum_list, G_TYPE_OBJECT,
			      G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, enum_list_model_iface_init))
static GType enum_list_get_item_type(GListModel *model) { (void)model; return GTK_TYPE_ENUM_LIST_ITEM; }
static guint enum_list_get_n_items(GListModel *model)
{
	GtkEnumList *self = GTK_ENUM_LIST(model);
	return self->values ? self->values->len : 0;
}
static gpointer enum_list_get_item(GListModel *model, guint pos)
{
	GtkEnumList *self = GTK_ENUM_LIST(model);
	if (!self->values || pos >= self->values->len)
		return NULL;
	GtkEnumListItem *item = g_object_new(GTK_TYPE_ENUM_LIST_ITEM, NULL);
	item->value = g_array_index(self->values, int, pos);
	item->name = g_ptr_array_index(self->names, pos);
	item->nick = g_ptr_array_index(self->nicks, pos);
	return item;
}
static void enum_list_model_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = enum_list_get_item_type;
	iface->get_n_items = enum_list_get_n_items;
	iface->get_item = enum_list_get_item;
}
static void gtk_enum_list_finalize(GObject *object)
{
	GtkEnumList *self = GTK_ENUM_LIST(object);
	if (self->values) g_array_free(self->values, TRUE);
	if (self->names) g_ptr_array_free(self->names, TRUE);
	if (self->nicks) g_ptr_array_free(self->nicks, TRUE);
	G_OBJECT_CLASS(gtk_enum_list_parent_class)->finalize(object);
}
static void gtk_enum_list_class_init(GtkEnumListClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_enum_list_finalize;
}
static void gtk_enum_list_init(GtkEnumList *self)
{
	self->values = g_array_new(FALSE, FALSE, sizeof(int));
	self->names = g_ptr_array_new_with_free_func(g_free);
	self->nicks = g_ptr_array_new_with_free_func(g_free);
}
static void enum_list_populate(GtkEnumList *self)
{
	if (!self->enum_type || !G_TYPE_IS_ENUM(self->enum_type))
		return;
	GEnumClass *ec = g_type_class_ref(self->enum_type);
	if (!ec)
		return;
	g_array_set_size(self->values, 0);
	g_ptr_array_set_size(self->names, 0);
	g_ptr_array_set_size(self->nicks, 0);
	for (guint i = 0; ec->values && ec->values[i].value_name; i++) {
		g_array_append_val(self->values, ec->values[i].value);
		g_ptr_array_add(self->names, g_strdup(ec->values[i].value_name));
		g_ptr_array_add(self->nicks, g_strdup(ec->values[i].value_nick));
	}
	g_type_class_unref(ec);
}
GtkEnumList *gtk_enum_list_new(GType enum_type)
{
	GtkEnumList *self = g_object_new(GTK_TYPE_ENUM_LIST, NULL);
	self->enum_type = enum_type;
	enum_list_populate(self);
	return self;
}
GType gtk_enum_list_get_enum_type(GtkEnumList *self)
{
	return self ? self->enum_type : G_TYPE_INVALID;
}
unsigned int gtk_enum_list_find(GtkEnumList *self, int value)
{
	if (!self || !self->values)
		return 0;
	for (guint i = 0; i < self->values->len; i++)
		if (g_array_index(self->values, int, i) == value)
			return i;
	return 0;
}
