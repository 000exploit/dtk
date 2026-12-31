/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkStringObject / GtkStringList — string item object and GListModel
 * backed by an array of GtkStringObject references.
 */
#include "gtk-private.h"

#include <gtk/gtkstringlist.h>

#include <string.h>

/* ------------------------------------------------------------------ */
/* GtkStringObject                                                     */
/* ------------------------------------------------------------------ */

struct _GtkStringObject {
	GObject parent_instance;
};

typedef struct {
	char *string;
} GtkStringObjectPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkStringObject, gtk_string_object, G_TYPE_OBJECT)

enum {
	PROP_STRING_OBJECT_0,
	PROP_STRING_OBJECT_STRING,
	N_STRING_OBJECT_PROPS
};
static GParamSpec *string_object_props[N_STRING_OBJECT_PROPS];

static GtkStringObjectPrivate *string_object_priv(GtkStringObject *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_STRING_OBJECT);
}

static void gtk_string_object_set_property(GObject *object, guint prop_id,
					   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkStringObjectPrivate *priv = string_object_priv(GTK_STRING_OBJECT(object));
	switch (prop_id) {
	case PROP_STRING_OBJECT_STRING:
		g_free(priv->string);
		priv->string = g_value_dup_string(value);
		if (!priv->string)
			priv->string = g_strdup("");
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_object_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	GtkStringObjectPrivate *priv = string_object_priv(GTK_STRING_OBJECT(object));
	switch (prop_id) {
	case PROP_STRING_OBJECT_STRING:
		g_value_set_string(value, priv->string ? priv->string : "");
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_object_finalize(GObject *object)
{
	GtkStringObjectPrivate *priv = string_object_priv(GTK_STRING_OBJECT(object));
	g_free(priv->string);
	priv->string = NULL;
	G_OBJECT_CLASS(gtk_string_object_parent_class)->finalize(object);
}

static void gtk_string_object_class_init(GtkStringObjectClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_string_object_set_property;
	object_class->get_property = gtk_string_object_get_property;
	object_class->finalize = gtk_string_object_finalize;
	string_object_props[PROP_STRING_OBJECT_STRING] =
		g_param_spec_string("string", "String", "The string", "", G_PARAM_READWRITE |
							       G_PARAM_CONSTRUCT_ONLY);
	g_object_class_install_properties(object_class, N_STRING_OBJECT_PROPS,
					  string_object_props);
}

static void gtk_string_object_init(GtkStringObject *self)
{
	(void)self;
}

GtkStringObject *gtk_string_object_new(const char *string)
{
	return g_object_new(GTK_TYPE_STRING_OBJECT, "string", string ? string : "", NULL);
}

const char *gtk_string_object_get_string(GtkStringObject *self)
{
	g_return_val_if_fail(GTK_IS_STRING_OBJECT(self), NULL);
	return string_object_priv(self)->string;
}

/* ------------------------------------------------------------------ */
/* GtkStringList                                                       */
/* ------------------------------------------------------------------ */

struct _GtkStringList {
	GObject parent_instance;
};

typedef struct {
	GtkStringObject **items;
	guint n_items;
	guint alloc;
} GtkStringListPrivate;

static void string_list_model_init(GListModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkStringList, gtk_string_list, G_TYPE_OBJECT,
			      G_ADD_PRIVATE(GtkStringList)
			      G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, string_list_model_init))

enum {
	PROP_LIST_0,
	PROP_LIST_ITEM_TYPE,
	PROP_LIST_N_ITEMS,
	N_STRING_LIST_PROPS
};
static GParamSpec *string_list_props[N_STRING_LIST_PROPS];

static GtkStringListPrivate *string_list_priv(GtkStringList *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_STRING_LIST);
}

static void string_list_ensure_capacity(GtkStringListPrivate *priv, guint need)
{
	if (need <= priv->alloc)
		return;
	guint n = priv->alloc ? priv->alloc : 8;
	while (n < need) {
		if (n > G_MAXUINT / 2) {
			n = need;
			break;
		}
		n *= 2;
	}
	priv->items = g_realloc_n(priv->items, n, sizeof(GtkStringObject *));
	priv->alloc = n;
}

static void string_list_changed(GtkStringList *self, guint position, guint removed, guint added)
{
	g_list_model_items_changed(G_LIST_MODEL(self), position, removed, added);
	if (removed != added)
		g_object_notify_by_pspec(G_OBJECT(self), string_list_props[PROP_LIST_N_ITEMS]);
}

static GType string_list_get_item_type(GListModel *list)
{
	(void)list;
	return GTK_TYPE_STRING_OBJECT;
}

static guint string_list_get_n_items(GListModel *list)
{
	return string_list_priv(GTK_STRING_LIST(list))->n_items;
}

static gpointer string_list_get_item(GListModel *list, guint position)
{
	GtkStringListPrivate *priv = string_list_priv(GTK_STRING_LIST(list));
	if (position >= priv->n_items)
		return NULL;
	return g_object_ref(priv->items[position]);
}

static void string_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = string_list_get_item_type;
	iface->get_n_items = string_list_get_n_items;
	iface->get_item = string_list_get_item;
}

static void gtk_string_list_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkStringListPrivate *priv = string_list_priv(GTK_STRING_LIST(object));
	switch (prop_id) {
	case PROP_LIST_ITEM_TYPE:
		g_value_set_gtype(value, GTK_TYPE_STRING_OBJECT);
		break;
	case PROP_LIST_N_ITEMS:
		g_value_set_uint(value, priv->n_items);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_list_dispose(GObject *object)
{
	GtkStringListPrivate *priv = string_list_priv(GTK_STRING_LIST(object));
	if (priv->items) {
		for (guint i = 0; i < priv->n_items; i++)
			g_clear_object(&priv->items[i]);
		g_free(priv->items);
		priv->items = NULL;
	}
	priv->n_items = 0;
	priv->alloc = 0;
	G_OBJECT_CLASS(gtk_string_list_parent_class)->dispose(object);
}

static void gtk_string_list_class_init(GtkStringListClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = gtk_string_list_get_property;
	object_class->dispose = gtk_string_list_dispose;
	string_list_props[PROP_LIST_ITEM_TYPE] =
		g_param_spec_gtype("item-type", "Item type", "Type of items", G_TYPE_OBJECT,
				   G_PARAM_READABLE);
	string_list_props[PROP_LIST_N_ITEMS] =
		g_param_spec_uint("n-items", "N items", "Number of items", 0, G_MAXUINT, 0,
				  G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_STRING_LIST_PROPS, string_list_props);
}

static void gtk_string_list_init(GtkStringList *self)
{
	(void)self;
}

GtkStringList *gtk_string_list_new(const char *const *strings)
{
	GtkStringList *self = g_object_new(GTK_TYPE_STRING_LIST, NULL);
	if (strings) {
		for (guint i = 0; strings[i]; i++)
			gtk_string_list_append(self, strings[i]);
	}
	return self;
}

static void string_list_insert_object(GtkStringListPrivate *priv, guint position,
				      GtkStringObject *object)
{
	string_list_ensure_capacity(priv, priv->n_items + 1);
	if (position < priv->n_items) {
		memmove(priv->items + position + 1, priv->items + position,
			(gsize)(priv->n_items - position) * sizeof(GtkStringObject *));
	}
	priv->items[position] = object;
	priv->n_items++;
}

void gtk_string_list_append(GtkStringList *self, const char *string)
{
	g_return_if_fail(GTK_IS_STRING_LIST(self));
	gtk_string_list_take(self, g_strdup(string ? string : ""));
}

void gtk_string_list_take(GtkStringList *self, char *string)
{
	g_return_if_fail(GTK_IS_STRING_LIST(self));
	GtkStringListPrivate *priv = string_list_priv(self);
	GtkStringObject *object = gtk_string_object_new(string ? string : "");
	g_free(string);
	guint pos = priv->n_items;
	string_list_insert_object(priv, pos, object);
	string_list_changed(self, pos, 0, 1);
}

void gtk_string_list_remove(GtkStringList *self, guint position)
{
	g_return_if_fail(GTK_IS_STRING_LIST(self));
	GtkStringListPrivate *priv = string_list_priv(self);
	if (position >= priv->n_items)
		return;
	g_clear_object(&priv->items[position]);
	if (position + 1 < priv->n_items) {
		memmove(priv->items + position, priv->items + position + 1,
			(gsize)(priv->n_items - position - 1) * sizeof(GtkStringObject *));
	}
	priv->n_items--;
	priv->items[priv->n_items] = NULL;
	string_list_changed(self, position, 1, 0);
}

void gtk_string_list_splice(GtkStringList *self, guint position, guint n_removals,
			    const char *const *additions)
{
	g_return_if_fail(GTK_IS_STRING_LIST(self));
	GtkStringListPrivate *priv = string_list_priv(self);
	if (position > priv->n_items)
		return;
	if (n_removals > priv->n_items - position)
		n_removals = priv->n_items - position;
	guint n_additions = 0;
	if (additions) {
		while (additions[n_additions])
			n_additions++;
	}
	if (n_removals == 0 && n_additions == 0)
		return;
	guint new_n = priv->n_items - n_removals + n_additions;
	GtkStringObject **new_items = new_n ? g_new(GtkStringObject *, new_n) : NULL;
	for (guint i = 0; i < position; i++)
		new_items[i] = priv->items[i];
	for (guint i = 0; i < n_additions; i++)
		new_items[position + i] = gtk_string_object_new(additions[i]);
	for (guint i = position + n_removals; i < priv->n_items; i++)
		new_items[position + n_additions + (i - position - n_removals)] = priv->items[i];
	for (guint i = 0; i < n_removals; i++)
		g_clear_object(&priv->items[position + i]);
	g_free(priv->items);
	priv->items = new_items;
	priv->n_items = new_n;
	priv->alloc = new_n;
	string_list_changed(self, position, n_removals, n_additions);
}

const char *gtk_string_list_get_string(GtkStringList *self, guint position)
{
	g_return_val_if_fail(GTK_IS_STRING_LIST(self), NULL);
	GtkStringListPrivate *priv = string_list_priv(self);
	if (position >= priv->n_items)
		return NULL;
	return gtk_string_object_get_string(priv->items[position]);
}

guint gtk_string_list_find(GtkStringList *self, const char *string)
{
	g_return_val_if_fail(GTK_IS_STRING_LIST(self), G_MAXUINT);
	GtkStringListPrivate *priv = string_list_priv(self);
	for (guint i = 0; i < priv->n_items; i++) {
		if (g_strcmp0(gtk_string_object_get_string(priv->items[i]), string) == 0)
			return i;
	}
	return G_MAXUINT;
}
