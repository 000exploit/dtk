/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkCustomFilter. */
#include "gtk-private.h"
#include <gtk/gtkcustomfilter.h>

struct _GtkCustomFilter {
	GtkFilter parent_instance;
	GtkCustomFilterFunc match_func;
	gpointer user_data;
	GDestroyNotify user_destroy;
	gboolean ignore_case;
};
G_DEFINE_FINAL_TYPE(GtkCustomFilter, gtk_custom_filter, GTK_TYPE_FILTER)
static gboolean custom_filter_match(GtkFilter *filter, gpointer item)
{
	GtkCustomFilter *self = GTK_CUSTOM_FILTER(filter);
	if (!self->match_func)
		return TRUE;
	return self->match_func(item, self->user_data);
}
static GtkFilterMatch custom_filter_strictness(GtkFilter *filter)
{
	GtkCustomFilter *self = GTK_CUSTOM_FILTER(filter);
	return self->match_func ? GTK_FILTER_MATCH_SOME : GTK_FILTER_MATCH_ALL;
}
static void custom_filter_finalize(GObject *object)
{
	GtkCustomFilter *self = GTK_CUSTOM_FILTER(object);
	if (self->user_destroy) {
		self->user_destroy(self->user_data);
		self->user_destroy = NULL;
	}
	G_OBJECT_CLASS(gtk_custom_filter_parent_class)->finalize(object);
}
static void gtk_custom_filter_class_init(GtkCustomFilterClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = custom_filter_finalize;
	GTK_FILTER_CLASS(klass)->match = custom_filter_match;
	GTK_FILTER_CLASS(klass)->get_strictness = custom_filter_strictness;
}
static void gtk_custom_filter_init(GtkCustomFilter *self) { (void)self; }
GtkCustomFilter *gtk_custom_filter_new(GtkCustomFilterFunc match_func, gpointer user_data,
				       GDestroyNotify user_destroy)
{
	GtkCustomFilter *self = g_object_new(GTK_TYPE_CUSTOM_FILTER, NULL);
	self->match_func = match_func;
	self->user_data = user_data;
	self->user_destroy = user_destroy;
	return self;
}
void gtk_custom_filter_set_filter_func(GtkCustomFilter *self, GtkCustomFilterFunc match_func,
				       gpointer user_data, GDestroyNotify user_destroy)
{
	g_return_if_fail(GTK_IS_CUSTOM_FILTER(self));
	if (self->user_destroy)
		self->user_destroy(self->user_data);
	self->match_func = match_func;
	self->user_data = user_data;
	self->user_destroy = user_destroy;
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT);
}
void gtk_custom_filter_set_ignore_case(GtkCustomFilter *self, gboolean ignore_case)
{
	g_return_if_fail(GTK_IS_CUSTOM_FILTER(self));
	self->ignore_case = ignore_case != FALSE;
}
gboolean gtk_custom_filter_get_ignore_case(GtkCustomFilter *self)
{
	g_return_val_if_fail(GTK_IS_CUSTOM_FILTER(self), FALSE);
	return self->ignore_case;
}
