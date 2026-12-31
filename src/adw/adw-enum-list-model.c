/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwEnumListModel and AdwEnumListItem (adapted from libadwaita 1.10). */
#include <adwaita.h>
#include <adw/adw-enum-list-model.h>

struct _AdwEnumListItem {
	GObject parent_instance;
	GEnumValue enum_value;
};

enum {
	ITEM_PROP_0,
	ITEM_PROP_VALUE,
	ITEM_PROP_NAME,
	ITEM_PROP_NICK,
	N_ITEM_PROPS
};
static GParamSpec *item_props[N_ITEM_PROPS];

G_DEFINE_FINAL_TYPE(AdwEnumListItem, adw_enum_list_item, G_TYPE_OBJECT)

static void adw_enum_list_item_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	AdwEnumListItem *self = ADW_ENUM_LIST_ITEM(object);
	(void)pspec;
	switch (prop_id) {
	case ITEM_PROP_VALUE:
		g_value_set_int(value, self->enum_value.value);
		break;
	case ITEM_PROP_NAME:
		g_value_set_string(value, self->enum_value.value_name);
		break;
	case ITEM_PROP_NICK:
		g_value_set_string(value, self->enum_value.value_nick);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_enum_list_item_class_init(AdwEnumListItemClass *klass)
{
	G_OBJECT_CLASS(klass)->get_property = adw_enum_list_item_get_property;
	item_props[ITEM_PROP_VALUE] = g_param_spec_int("value", NULL, NULL, G_MININT, G_MAXINT, 0,
						       G_PARAM_READABLE);
	item_props[ITEM_PROP_NAME] = g_param_spec_string("name", NULL, NULL, NULL,
							 G_PARAM_READABLE);
	item_props[ITEM_PROP_NICK] = g_param_spec_string("nick", NULL, NULL, NULL,
							 G_PARAM_READABLE);
	g_object_class_install_properties(G_OBJECT_CLASS(klass), N_ITEM_PROPS, item_props);
}

static void adw_enum_list_item_init(AdwEnumListItem *self)
{
	(void)self;
}

int adw_enum_list_item_get_value(AdwEnumListItem *self)
{
	g_return_val_if_fail(ADW_IS_ENUM_LIST_ITEM(self), 0);
	return self->enum_value.value;
}

const char *adw_enum_list_item_get_name(AdwEnumListItem *self)
{
	g_return_val_if_fail(ADW_IS_ENUM_LIST_ITEM(self), NULL);
	return self->enum_value.value_name;
}

const char *adw_enum_list_item_get_nick(AdwEnumListItem *self)
{
	g_return_val_if_fail(ADW_IS_ENUM_LIST_ITEM(self), NULL);
	return self->enum_value.value_nick;
}

struct _AdwEnumListModel {
	GObject parent_instance;
	GType enum_type;
	GEnumClass *enum_class;
	AdwEnumListItem **objects;
};

enum {
	PROP_0,
	PROP_ENUM_TYPE,
	PROP_ITEM_TYPE,
	PROP_N_ITEMS,
	N_PROPS
};
static GParamSpec *props[N_PROPS];

static void adw_enum_list_model_list_model_init(GListModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(AdwEnumListModel, adw_enum_list_model, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, adw_enum_list_model_list_model_init))

static void adw_enum_list_model_constructed(GObject *object)
{
	AdwEnumListModel *self = ADW_ENUM_LIST_MODEL(object);
	if (self->enum_type)
		self->enum_class = g_type_class_ref(self->enum_type);
	if (self->enum_class) {
		self->objects = g_new0(AdwEnumListItem *, self->enum_class->n_values);
		for (guint i = 0; i < self->enum_class->n_values; i++) {
			AdwEnumListItem *item = g_object_new(ADW_TYPE_ENUM_LIST_ITEM, NULL);
			item->enum_value = self->enum_class->values[i];
			self->objects[i] = item;
		}
	}
	if (G_OBJECT_CLASS(adw_enum_list_model_parent_class)->constructed)
		G_OBJECT_CLASS(adw_enum_list_model_parent_class)->constructed(object);
}

static void adw_enum_list_model_finalize(GObject *object)
{
	AdwEnumListModel *self = ADW_ENUM_LIST_MODEL(object);
	if (self->enum_class && self->objects) {
		for (guint i = 0; i < self->enum_class->n_values; i++)
			g_clear_object(&self->objects[i]);
	}
	g_free(self->objects);
	self->objects = NULL;
	if (self->enum_class) {
		g_type_class_unref(self->enum_class);
		self->enum_class = NULL;
	}
	G_OBJECT_CLASS(adw_enum_list_model_parent_class)->finalize(object);
}

static void adw_enum_list_model_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	AdwEnumListModel *self = ADW_ENUM_LIST_MODEL(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_ENUM_TYPE:
		g_value_set_gtype(value, self->enum_type);
		break;
	case PROP_ITEM_TYPE:
		g_value_set_gtype(value, ADW_TYPE_ENUM_LIST_ITEM);
		break;
	case PROP_N_ITEMS:
		g_value_set_uint(value, g_list_model_get_n_items(G_LIST_MODEL(self)));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_enum_list_model_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	AdwEnumListModel *self = ADW_ENUM_LIST_MODEL(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_ENUM_TYPE:
		self->enum_type = g_value_get_gtype(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_enum_list_model_class_init(AdwEnumListModelClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->constructed = adw_enum_list_model_constructed;
	object_class->finalize = adw_enum_list_model_finalize;
	object_class->get_property = adw_enum_list_model_get_property;
	object_class->set_property = adw_enum_list_model_set_property;

	props[PROP_ENUM_TYPE] = g_param_spec_gtype("enum-type", NULL, NULL, G_TYPE_ENUM,
						   G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	props[PROP_ITEM_TYPE] = g_param_spec_gtype("item-type", NULL, NULL,
						   ADW_TYPE_ENUM_LIST_ITEM, G_PARAM_READABLE);
	props[PROP_N_ITEMS] = g_param_spec_uint("n-items", NULL, NULL, 0, G_MAXUINT, 0,
						G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_PROPS, props);
}

static void adw_enum_list_model_init(AdwEnumListModel *self)
{
	(void)self;
}

static GType adw_enum_list_model_get_item_type(GListModel *list)
{
	(void)list;
	return ADW_TYPE_ENUM_LIST_ITEM;
}

static guint adw_enum_list_model_get_n_items(GListModel *list)
{
	AdwEnumListModel *self = ADW_ENUM_LIST_MODEL(list);
	return self->enum_class ? self->enum_class->n_values : 0;
}

static gpointer adw_enum_list_model_get_item(GListModel *list, guint position)
{
	AdwEnumListModel *self = ADW_ENUM_LIST_MODEL(list);
	if (!self->objects || !self->enum_class || position >= self->enum_class->n_values)
		return NULL;
	return g_object_ref(self->objects[position]);
}

static void adw_enum_list_model_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = adw_enum_list_model_get_item_type;
	iface->get_n_items = adw_enum_list_model_get_n_items;
	iface->get_item = adw_enum_list_model_get_item;
}

AdwEnumListModel *adw_enum_list_model_new(GType enum_type)
{
	return g_object_new(ADW_TYPE_ENUM_LIST_MODEL, "enum-type", enum_type, NULL);
}

GType adw_enum_list_model_get_enum_type(AdwEnumListModel *self)
{
	g_return_val_if_fail(ADW_IS_ENUM_LIST_MODEL(self), G_TYPE_INVALID);
	return self->enum_type;
}

guint adw_enum_list_model_find_position(AdwEnumListModel *self, int value)
{
	g_return_val_if_fail(ADW_IS_ENUM_LIST_MODEL(self), 0);
	if (!self->enum_class)
		return 0;
	for (guint i = 0; i < self->enum_class->n_values; i++) {
		if (self->enum_class->values[i].value == value)
			return i;
	}
	return G_MAXUINT;
}
