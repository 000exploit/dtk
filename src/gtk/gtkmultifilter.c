/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMultiFilter, GtkAnyFilter and GtkEveryFilter. */
#include "gtk-private.h"

#include <gtk/gtkbuildable.h>
#include <gtk/gtkmultifilter.h>

typedef struct {
	GPtrArray *filters; /* owned GtkFilter* refs */
} GtkMultiFilterPrivate;

static void multi_filter_list_model_init(GListModelInterface *iface);
static void multi_filter_buildable_init(GtkBuildableIface *iface);
static gboolean multi_filter_changed_cb(GtkFilter *filter, GtkFilterChange change,
					gpointer data);

G_DEFINE_ABSTRACT_TYPE_WITH_CODE(GtkMultiFilter, gtk_multi_filter, GTK_TYPE_FILTER,
	G_ADD_PRIVATE(GtkMultiFilter)
	G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, multi_filter_list_model_init)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_BUILDABLE, multi_filter_buildable_init))

enum {
	MF_PROP_0,
	MF_PROP_ITEM_TYPE,
	MF_PROP_N_ITEMS,
	N_MF_PROPS
};
static GParamSpec *mf_props[N_MF_PROPS];

static GtkMultiFilterPrivate *mf_priv(GtkMultiFilter *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_MULTI_FILTER);
}

static void mf_changed(GtkMultiFilter *self, GtkFilterChange change)
{
	gtk_filter_changed(GTK_FILTER(self), change);
}

void gtk_multi_filter_append(GtkMultiFilter *self, GtkFilter *filter)
{
	g_return_if_fail(GTK_IS_MULTI_FILTER(self));
	g_return_if_fail(GTK_IS_FILTER(filter));
	GtkMultiFilterPrivate *priv = mf_priv(self);
	/* transfer full: sink a floating filter, otherwise take ownership of
	 * the caller's reference without adding another one. */
	if (g_object_is_floating(filter))
		g_object_ref_sink(filter);
	g_ptr_array_add(priv->filters, filter);
	g_signal_connect(filter, "changed", G_CALLBACK(multi_filter_changed_cb), self);
	guint pos = priv->filters->len - 1;
	g_list_model_items_changed(G_LIST_MODEL(self), pos, 0, 1);
	g_object_notify_by_pspec(G_OBJECT(self), mf_props[MF_PROP_N_ITEMS]);
	mf_changed(self, GTK_FILTER_CHANGE_DIFFERENT_REWATCH);
}

void gtk_multi_filter_remove(GtkMultiFilter *self, guint position)
{
	g_return_if_fail(GTK_IS_MULTI_FILTER(self));
	GtkMultiFilterPrivate *priv = mf_priv(self);
	if (position >= priv->filters->len)
		return;
	GtkFilter *filter = g_ptr_array_index(priv->filters, position);
	g_signal_handlers_disconnect_by_func(filter, G_CALLBACK(multi_filter_changed_cb),
					     self);
	g_ptr_array_remove_index(priv->filters, position);
	g_object_unref(filter);
	g_list_model_items_changed(G_LIST_MODEL(self), position, 1, 0);
	g_object_notify_by_pspec(G_OBJECT(self), mf_props[MF_PROP_N_ITEMS]);
	mf_changed(self, GTK_FILTER_CHANGE_DIFFERENT_REWATCH);
}

static gboolean multi_filter_changed_cb(GtkFilter *filter, GtkFilterChange change,
					gpointer data)
{
	(void)filter;
	GtkMultiFilter *self = GTK_MULTI_FILTER(data);
	mf_changed(self, change);
	return FALSE;
}

static void mf_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkMultiFilter *self = GTK_MULTI_FILTER(object);
	switch (prop_id) {
	case MF_PROP_ITEM_TYPE:
		g_value_set_gtype(value, GTK_TYPE_FILTER);
		break;
	case MF_PROP_N_ITEMS:
		g_value_set_uint(value, mf_priv(self)->filters->len);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void mf_dispose(GObject *object)
{
	GtkMultiFilter *self = GTK_MULTI_FILTER(object);
	GtkMultiFilterPrivate *priv = mf_priv(self);
	if (priv->filters) {
		for (guint i = 0; i < priv->filters->len; i++) {
			GtkFilter *filter = g_ptr_array_index(priv->filters, i);
			g_signal_handlers_disconnect_by_func(
				filter, G_CALLBACK(multi_filter_changed_cb), self);
			g_object_unref(filter);
		}
		g_ptr_array_set_size(priv->filters, 0);
	}
	G_OBJECT_CLASS(gtk_multi_filter_parent_class)->dispose(object);
}

static void mf_finalize(GObject *object)
{
	GtkMultiFilter *self = GTK_MULTI_FILTER(object);
	GtkMultiFilterPrivate *priv = mf_priv(self);
	if (priv->filters) {
		g_ptr_array_free(priv->filters, TRUE);
		priv->filters = NULL;
	}
	G_OBJECT_CLASS(gtk_multi_filter_parent_class)->finalize(object);
}

static GType mf_list_get_item_type(GListModel *list)
{
	(void)list;
	return GTK_TYPE_FILTER;
}

static guint mf_list_get_n_items(GListModel *list)
{
	return mf_priv(GTK_MULTI_FILTER(list))->filters->len;
}

static gpointer mf_list_get_item(GListModel *list, guint position)
{
	GtkMultiFilterPrivate *priv = mf_priv(GTK_MULTI_FILTER(list));
	if (position >= priv->filters->len)
		return NULL;
	return g_object_ref(g_ptr_array_index(priv->filters, position));
}

static void multi_filter_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = mf_list_get_item_type;
	iface->get_n_items = mf_list_get_n_items;
	iface->get_item = mf_list_get_item;
}

static void mf_buildable_add_child(GtkBuildable *buildable, GtkBuilder *builder,
				   GObject *child, const char *type)
{
	(void)builder;
	(void)type;
	if (GTK_IS_FILTER(child))
		gtk_multi_filter_append(GTK_MULTI_FILTER(buildable),
					GTK_FILTER(g_object_ref(child)));
}

static void multi_filter_buildable_init(GtkBuildableIface *iface)
{
	iface->add_child = mf_buildable_add_child;
}

static void gtk_multi_filter_class_init(GtkMultiFilterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = mf_get_property;
	object_class->dispose = mf_dispose;
	object_class->finalize = mf_finalize;
	mf_props[MF_PROP_ITEM_TYPE] = g_param_spec_gtype("item-type", "Item type",
							 "Type of items", GTK_TYPE_FILTER,
							 G_PARAM_READABLE);
	mf_props[MF_PROP_N_ITEMS] = g_param_spec_uint("n-items", "N items",
						      "Number of filters", 0, G_MAXUINT, 0,
						      G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_MF_PROPS, mf_props);
}

static void gtk_multi_filter_init(GtkMultiFilter *self)
{
	mf_priv(self)->filters = g_ptr_array_new();
}

/* --- AnyFilter ---------------------------------------------------- */

struct _GtkAnyFilter {
	GtkMultiFilter parent_instance;
};
G_DEFINE_FINAL_TYPE(GtkAnyFilter, gtk_any_filter, GTK_TYPE_MULTI_FILTER)

static gboolean any_filter_match(GtkFilter *filter, gpointer item)
{
	GtkMultiFilterPrivate *priv = mf_priv(GTK_MULTI_FILTER(filter));
	for (guint i = 0; i < priv->filters->len; i++) {
		GtkFilter *child = g_ptr_array_index(priv->filters, i);
		if (gtk_filter_match(child, item))
			return TRUE;
	}
	return FALSE;
}

static GtkFilterMatch any_filter_strictness(GtkFilter *filter)
{
	GtkMultiFilterPrivate *priv = mf_priv(GTK_MULTI_FILTER(filter));
	GtkFilterMatch result = GTK_FILTER_MATCH_NONE;
	for (guint i = 0; i < priv->filters->len; i++) {
		GtkFilter *child = g_ptr_array_index(priv->filters, i);
		GtkFilterMatch s = gtk_filter_get_strictness(child);
		if (s == GTK_FILTER_MATCH_ALL)
			return GTK_FILTER_MATCH_ALL;
		if (s == GTK_FILTER_MATCH_SOME)
			result = GTK_FILTER_MATCH_SOME;
	}
	return result;
}

static void gtk_any_filter_class_init(GtkAnyFilterClass *klass)
{
	GTK_FILTER_CLASS(klass)->match = any_filter_match;
	GTK_FILTER_CLASS(klass)->get_strictness = any_filter_strictness;
}

static void gtk_any_filter_init(GtkAnyFilter *self)
{
	(void)self;
}

GtkAnyFilter *gtk_any_filter_new(void)
{
	return g_object_new(GTK_TYPE_ANY_FILTER, NULL);
}

/* --- EveryFilter -------------------------------------------------- */

struct _GtkEveryFilter {
	GtkMultiFilter parent_instance;
};
G_DEFINE_FINAL_TYPE(GtkEveryFilter, gtk_every_filter, GTK_TYPE_MULTI_FILTER)

static gboolean every_filter_match(GtkFilter *filter, gpointer item)
{
	GtkMultiFilterPrivate *priv = mf_priv(GTK_MULTI_FILTER(filter));
	for (guint i = 0; i < priv->filters->len; i++) {
		GtkFilter *child = g_ptr_array_index(priv->filters, i);
		if (!gtk_filter_match(child, item))
			return FALSE;
	}
	return TRUE;
}

static GtkFilterMatch every_filter_strictness(GtkFilter *filter)
{
	GtkMultiFilterPrivate *priv = mf_priv(GTK_MULTI_FILTER(filter));
	GtkFilterMatch result = GTK_FILTER_MATCH_ALL;
	for (guint i = 0; i < priv->filters->len; i++) {
		GtkFilter *child = g_ptr_array_index(priv->filters, i);
		GtkFilterMatch s = gtk_filter_get_strictness(child);
		if (s == GTK_FILTER_MATCH_NONE)
			return GTK_FILTER_MATCH_NONE;
		if (s == GTK_FILTER_MATCH_SOME)
			result = GTK_FILTER_MATCH_SOME;
	}
	return result;
}

static void gtk_every_filter_class_init(GtkEveryFilterClass *klass)
{
	GTK_FILTER_CLASS(klass)->match = every_filter_match;
	GTK_FILTER_CLASS(klass)->get_strictness = every_filter_strictness;
}

static void gtk_every_filter_init(GtkEveryFilter *self)
{
	(void)self;
}

GtkEveryFilter *gtk_every_filter_new(void)
{
	return g_object_new(GTK_TYPE_EVERY_FILTER, NULL);
}
