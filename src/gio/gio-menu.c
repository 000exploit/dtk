/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO menus: GMenuModel, GMenu, GMenuItem and attribute/link iterators.
 */
#include "gio-private.h"

#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* GMenuModel                                                          */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GMenuModel, g_menu_model, G_TYPE_OBJECT)

static void g_menu_model_class_init(GMenuModelClass *klass)
{
	(void)klass;
	g_signal_new("items-changed", G_TYPE_MENU_MODEL,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 3, G_TYPE_INT, G_TYPE_INT, G_TYPE_INT);
}

static void g_menu_model_init(GMenuModel *self)
{
	(void)self;
}

gboolean g_menu_model_is_mutable(GMenuModel *model)
{
	if (!model)
		return FALSE;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	return klass->is_mutable ? klass->is_mutable(model) : FALSE;
}

gint g_menu_model_get_n_items(GMenuModel *model)
{
	if (!model)
		return 0;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	return klass->get_n_items ? klass->get_n_items(model) : 0;
}

GMenuAttributeIter *g_menu_model_iterate_item_attributes(GMenuModel *model, gint item_index)
{
	if (!model)
		return NULL;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	return klass->iterate_item_attributes ? klass->iterate_item_attributes(model, item_index) :
						NULL;
}

GVariant *g_menu_model_get_item_attribute_value(GMenuModel *model, gint item_index,
						const gchar *attribute,
						const GVariantType *expected_type)
{
	if (!model || !attribute)
		return NULL;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	if (!klass->get_item_attribute_value)
		return NULL;
	GVariant *value = klass->get_item_attribute_value(model, item_index, attribute,
							  expected_type);
	if (!value)
		return NULL;
	if (expected_type && !g_variant_is_of_type(value, expected_type)) {
		g_variant_unref(value);
		return NULL;
	}
	return value;
}

static gboolean dtk_menu_format_get(GVariant *value, const gchar *format, va_list *ap)
{
	if (!format || !*format) {
		g_variant_unref(value);
		return FALSE;
	}
	gboolean ok = TRUE;
	switch (format[0]) {
	case 'b': {
		gboolean *out = va_arg(*ap, gboolean *);
		if (out) *out = g_variant_get_boolean(value);
		break;
	}
	case 'i': {
		gint *out = va_arg(*ap, gint *);
		if (out) *out = g_variant_get_int32(value);
		break;
	}
	case 'u': {
		guint *out = va_arg(*ap, guint *);
		if (out) *out = g_variant_get_uint32(value);
		break;
	}
	case 'x': {
		gint64 *out = va_arg(*ap, gint64 *);
		if (out) *out = g_variant_get_int64(value);
		break;
	}
	case 't': {
		guint64 *out = va_arg(*ap, guint64 *);
		if (out) *out = g_variant_get_uint64(value);
		break;
	}
	case 'd': {
		gdouble *out = va_arg(*ap, gdouble *);
		if (out) *out = g_variant_get_double(value);
		break;
	}
	case 's': {
		gchar **out = va_arg(*ap, gchar **);
		if (out) *out = g_variant_dup_string(value, NULL);
		break;
	}
	case 'v': {
		GVariant **out = va_arg(*ap, GVariant **);
		if (out) *out = g_variant_ref(value);
		break;
	}
	default:
		ok = FALSE;
		break;
	}
	g_variant_unref(value);
	return ok;
}

gboolean g_menu_model_get_item_attribute(GMenuModel *model, gint item_index,
					 const gchar *attribute, const gchar *format_string,
					 ...)
{
	GVariant *value = g_menu_model_get_item_attribute_value(model, item_index, attribute, NULL);
	if (!value)
		return FALSE;
	va_list ap;
	va_start(ap, format_string);
	gboolean ok = dtk_menu_format_get(value, format_string, &ap);
	va_end(ap);
	return ok;
}

GMenuLinkIter *g_menu_model_iterate_item_links(GMenuModel *model, gint item_index)
{
	if (!model)
		return NULL;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	return klass->iterate_item_links ? klass->iterate_item_links(model, item_index) : NULL;
}

GMenuModel *g_menu_model_get_item_link(GMenuModel *model, gint item_index, const gchar *link)
{
	if (!model || !link)
		return NULL;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	return klass->get_item_link ? klass->get_item_link(model, item_index, link) : NULL;
}

void g_menu_model_items_changed(GMenuModel *model, gint position, gint removed, gint added)
{
	if (model)
		g_signal_emit_by_name(model, "items-changed", position, removed, added);
}

/* ------------------------------------------------------------------ */
/* Iterators                                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	GHashTable *table; /* owns refs */
	GHashTableIter iter;
	GVariant *current;
	const gchar *current_name;
} DTKAttrIterPriv;

static gboolean menu_attribute_iter_get_next_real(GMenuAttributeIter *iter,
						  const gchar **out_name, GVariant **value);

G_DEFINE_TYPE(GMenuAttributeIter, g_menu_attribute_iter, G_TYPE_OBJECT)

static gboolean menu_attribute_iter_get_next_real(GMenuAttributeIter *iter,
						  const gchar **out_name, GVariant **value)
{
	DTKAttrIterPriv *priv = iter->priv;
	gpointer key = NULL, val = NULL;
	if (priv->current) {
		g_variant_unref(priv->current);
		priv->current = NULL;
	}
	if (!priv->table || !g_hash_table_iter_next(&priv->iter, &key, &val))
		return FALSE;
	priv->current_name = key;
	priv->current = g_variant_ref(val);
	if (out_name)
		*out_name = key;
	if (value)
		*value = g_variant_ref(priv->current);
	return TRUE;
}

static void g_menu_attribute_iter_finalize(GObject *object)
{
	GMenuAttributeIter *iter = (GMenuAttributeIter *)object;
	DTKAttrIterPriv *priv = iter->priv;
	if (priv) {
		if (priv->current)
			g_variant_unref(priv->current);
		if (priv->table)
			g_hash_table_destroy(priv->table);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_menu_attribute_iter_parent_class)->finalize(object);
}

static void g_menu_attribute_iter_class_init(GMenuAttributeIterClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_menu_attribute_iter_finalize;
	klass->get_next = menu_attribute_iter_get_next_real;
}

static void g_menu_attribute_iter_init(GMenuAttributeIter *iter)
{
	iter->priv = g_new0(DTKAttrIterPriv, 1);
}

gboolean g_menu_attribute_iter_get_next(GMenuAttributeIter *iter, const gchar **out_name,
					GVariant **value)
{
	if (!iter) {
		if (out_name) *out_name = NULL;
		if (value) *value = NULL;
		return FALSE;
	}
	const gchar *name = NULL;
	GVariant *v = NULL;
	if (!menu_attribute_iter_get_next_real(iter, &name, &v)) {
		if (out_name) *out_name = NULL;
		if (value) *value = NULL;
		return FALSE;
	}
	if (out_name)
		*out_name = name;
	if (value)
		*value = v;
	else if (v)
		g_variant_unref(v);
	return TRUE;
}

gboolean g_menu_attribute_iter_next(GMenuAttributeIter *iter)
{
	return g_menu_attribute_iter_get_next(iter, NULL, NULL);
}

const gchar *g_menu_attribute_iter_get_name(GMenuAttributeIter *iter)
{
	DTKAttrIterPriv *priv = iter && iter->priv ? iter->priv : NULL;
	return priv ? priv->current_name : NULL;
}

GVariant *g_menu_attribute_iter_get_value(GMenuAttributeIter *iter)
{
	DTKAttrIterPriv *priv = iter && iter->priv ? iter->priv : NULL;
	return priv && priv->current ? g_variant_ref(priv->current) : NULL;
}

typedef struct {
	GHashTable *table; /* owns model refs */
	GHashTableIter iter;
	GMenuModel *current;
	const gchar *current_name;
} DTKLinkIterPriv;

static gboolean menu_link_iter_get_next_real(GMenuLinkIter *iter, const gchar **out_link,
					     GMenuModel **value);

G_DEFINE_TYPE(GMenuLinkIter, g_menu_link_iter, G_TYPE_OBJECT)

static gboolean menu_link_iter_get_next_real(GMenuLinkIter *iter, const gchar **out_link,
					     GMenuModel **value)
{
	DTKLinkIterPriv *priv = iter->priv;
	gpointer key = NULL, val = NULL;
	if (priv->current) {
		g_object_unref(priv->current);
		priv->current = NULL;
	}
	if (!priv->table || !g_hash_table_iter_next(&priv->iter, &key, &val))
		return FALSE;
	priv->current_name = key;
	priv->current = val ? g_object_ref(val) : NULL;
	if (out_link)
		*out_link = key;
	if (value)
		*value = priv->current ? g_object_ref(priv->current) : NULL;
	return TRUE;
}

static void g_menu_link_iter_finalize(GObject *object)
{
	GMenuLinkIter *iter = (GMenuLinkIter *)object;
	DTKLinkIterPriv *priv = iter->priv;
	if (priv) {
		if (priv->current)
			g_object_unref(priv->current);
		if (priv->table)
			g_hash_table_destroy(priv->table);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_menu_link_iter_parent_class)->finalize(object);
}

static void g_menu_link_iter_class_init(GMenuLinkIterClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_menu_link_iter_finalize;
	klass->get_next = menu_link_iter_get_next_real;
}

static void g_menu_link_iter_init(GMenuLinkIter *iter)
{
	iter->priv = g_new0(DTKLinkIterPriv, 1);
}

gboolean g_menu_link_iter_get_next(GMenuLinkIter *iter, const gchar **out_link,
				   GMenuModel **value)
{
	if (!iter) {
		if (out_link) *out_link = NULL;
		if (value) *value = NULL;
		return FALSE;
	}
	const gchar *name = NULL;
	GMenuModel *v = NULL;
	if (!menu_link_iter_get_next_real(iter, &name, &v)) {
		if (out_link) *out_link = NULL;
		if (value) *value = NULL;
		return FALSE;
	}
	if (out_link)
		*out_link = name;
	if (value)
		*value = v;
	else if (v)
		g_object_unref(v);
	return TRUE;
}

gboolean g_menu_link_iter_next(GMenuLinkIter *iter)
{
	return g_menu_link_iter_get_next(iter, NULL, NULL);
}

const gchar *g_menu_link_iter_get_name(GMenuLinkIter *iter)
{
	DTKLinkIterPriv *priv = iter && iter->priv ? iter->priv : NULL;
	return priv ? priv->current_name : NULL;
}

GMenuModel *g_menu_link_iter_get_value(GMenuLinkIter *iter)
{
	DTKLinkIterPriv *priv = iter && iter->priv ? iter->priv : NULL;
	return priv && priv->current ? g_object_ref(priv->current) : NULL;
}

/* ------------------------------------------------------------------ */
/* GMenuItem                                                           */
/* ------------------------------------------------------------------ */

struct _GMenuItem {
	GObject parent_instance;
	GHashTable *attributes; /* name -> GVariant* (owned ref) */
	GHashTable *links; /* name -> GMenuModel* (owned ref) */
};

typedef struct _GMenuItemClass GMenuItemClass;
struct _GMenuItemClass {
	GObjectClass parent_class;
};

G_DEFINE_TYPE(GMenuItem, g_menu_item, G_TYPE_OBJECT)

static void g_menu_item_init(GMenuItem *self)
{
	self->attributes = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
						 (GDestroyNotify)g_variant_unref);
	self->links = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					    (GDestroyNotify)g_object_unref);
}

static void g_menu_item_finalize(GObject *object)
{
	GMenuItem *self = (GMenuItem *)object;
	if (self->attributes)
		g_hash_table_destroy(self->attributes);
	if (self->links)
		g_hash_table_destroy(self->links);
	G_OBJECT_CLASS(g_menu_item_parent_class)->finalize(object);
}

static void g_menu_item_class_init(GMenuItemClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_menu_item_finalize;
}

static GVariant *dtk_menu_build_variant(const gchar *format, va_list *ap)
{
	if (!format || !*format)
		return NULL;
	switch (format[0]) {
	case 'b': return g_variant_new_boolean(va_arg(*ap, gboolean));
	case 'i': return g_variant_new_int32(va_arg(*ap, gint));
	case 'u': return g_variant_new_uint32(va_arg(*ap, guint));
	case 'x': return g_variant_new_int64(va_arg(*ap, gint64));
	case 't': return g_variant_new_uint64(va_arg(*ap, guint64));
	case 'd': return g_variant_new_double(va_arg(*ap, gdouble));
	case 's': return g_variant_new_string(va_arg(*ap, const gchar *));
	case 'v': return g_variant_ref_sink(va_arg(*ap, GVariant *));
	default:
		g_warning("Unsupported menu attribute format '%s'", format);
		return NULL;
	}
}

GMenuItem *g_menu_item_new(const gchar *label, const gchar *detailed_action)
{
	GMenuItem *item = g_object_new(G_TYPE_MENU_ITEM, NULL);
	if (label)
		g_menu_item_set_label(item, label);
	if (detailed_action)
		g_menu_item_set_detailed_action(item, detailed_action);
	return item;
}

GMenuItem *g_menu_item_new_submenu(const gchar *label, GMenuModel *submenu)
{
	GMenuItem *item = g_menu_item_new(label, NULL);
	g_menu_item_set_submenu(item, submenu);
	return item;
}

GMenuItem *g_menu_item_new_section(const gchar *label, GMenuModel *section)
{
	GMenuItem *item = g_menu_item_new(label, NULL);
	g_menu_item_set_section(item, section);
	return item;
}

GMenuItem *g_menu_item_new_from_model(GMenuModel *model, gint item_index)
{
	if (!model || item_index < 0 || item_index >= g_menu_model_get_n_items(model))
		return NULL;
	GMenuItem *item = g_object_new(G_TYPE_MENU_ITEM, NULL);
	GHashTable *attrs = NULL;
	GMenuModelClass *klass = G_MENU_MODEL_GET_CLASS(model);
	if (klass->get_item_attributes) {
		klass->get_item_attributes(model, item_index, &attrs);
		if (attrs) {
			GHashTableIter it;
			gpointer key, val;
			g_hash_table_iter_init(&it, attrs);
			while (g_hash_table_iter_next(&it, &key, &val))
				g_menu_item_set_attribute_value(item, key, val);
			g_hash_table_destroy(attrs);
		}
	}
	const char *link_names[] = { G_MENU_LINK_SECTION, G_MENU_LINK_SUBMENU };
	for (guint i = 0; i < G_N_ELEMENTS(link_names); i++) {
		GMenuModel *link = g_menu_model_get_item_link(model, item_index, link_names[i]);
		if (link) {
			g_menu_item_set_link(item, link_names[i], link);
			g_object_unref(link);
		}
	}
	return item;
}

GVariant *g_menu_item_get_attribute_value(GMenuItem *menu_item, const gchar *attribute,
					  const GVariantType *expected_type)
{
	if (!menu_item || !attribute)
		return NULL;
	GVariant *v = g_hash_table_lookup(menu_item->attributes, attribute);
	if (!v)
		return NULL;
	if (expected_type && !g_variant_is_of_type(v, expected_type))
		return NULL;
	return g_variant_ref(v);
}

gboolean g_menu_item_get_attribute(GMenuItem *menu_item, const gchar *attribute,
				   const gchar *format_string, ...)
{
	GVariant *value = g_menu_item_get_attribute_value(menu_item, attribute, NULL);
	if (!value)
		return FALSE;
	va_list ap;
	va_start(ap, format_string);
	gboolean ok = dtk_menu_format_get(value, format_string, &ap);
	va_end(ap);
	return ok;
}

GMenuModel *g_menu_item_get_link(GMenuItem *menu_item, const gchar *link)
{
	if (!menu_item || !link)
		return NULL;
	GMenuModel *m = g_hash_table_lookup(menu_item->links, link);
	return m ? g_object_ref(m) : NULL;
}

void g_menu_item_set_attribute_value(GMenuItem *menu_item, const gchar *attribute,
				     GVariant *value)
{
	if (!menu_item || !attribute)
		return;
	if (!value) {
		g_hash_table_remove(menu_item->attributes, attribute);
		return;
	}
	g_hash_table_replace(menu_item->attributes, g_strdup(attribute),
			     g_variant_ref_sink(value));
}

void g_menu_item_set_attribute(GMenuItem *menu_item, const gchar *attribute,
			       const gchar *format_string, ...)
{
	va_list ap;
	va_start(ap, format_string);
	GVariant *value = dtk_menu_build_variant(format_string, &ap);
	va_end(ap);
	if (value) {
		/* set_attribute_value sinks floating values; keep a caller
		 * reference before handing ownership to the item. */
		g_variant_ref_sink(value);
		g_menu_item_set_attribute_value(menu_item, attribute, value);
		g_variant_unref(value);
	}
}

void g_menu_item_set_link(GMenuItem *menu_item, const gchar *link, GMenuModel *model)
{
	if (!menu_item || !link)
		return;
	if (!model) {
		g_hash_table_remove(menu_item->links, link);
		return;
	}
	g_hash_table_replace(menu_item->links, g_strdup(link), g_object_ref(model));
}

void g_menu_item_set_label(GMenuItem *menu_item, const gchar *label)
{
	if (!label) {
		g_menu_item_set_attribute_value(menu_item, G_MENU_ATTRIBUTE_LABEL, NULL);
		return;
	}
	g_menu_item_set_attribute_value(menu_item, G_MENU_ATTRIBUTE_LABEL,
					g_variant_new_string(label));
}

void g_menu_item_set_submenu(GMenuItem *menu_item, GMenuModel *submenu)
{
	g_menu_item_set_link(menu_item, G_MENU_LINK_SUBMENU, submenu);
}

void g_menu_item_set_section(GMenuItem *menu_item, GMenuModel *section)
{
	g_menu_item_set_link(menu_item, G_MENU_LINK_SECTION, section);
}

void g_menu_item_set_action_and_target_value(GMenuItem *menu_item, const gchar *action,
					     GVariant *target_value)
{
	if (!menu_item)
		return;
	if (action) {
		g_menu_item_set_attribute_value(menu_item, G_MENU_ATTRIBUTE_ACTION,
						g_variant_new_string(action));
	} else {
		g_menu_item_set_attribute_value(menu_item, G_MENU_ATTRIBUTE_ACTION, NULL);
	}
	if (target_value) {
		g_menu_item_set_attribute_value(menu_item, G_MENU_ATTRIBUTE_TARGET, target_value);
	} else {
		g_menu_item_set_attribute_value(menu_item, G_MENU_ATTRIBUTE_TARGET, NULL);
	}
}

void g_menu_item_set_action_and_target(GMenuItem *menu_item, const gchar *action,
				       const gchar *format_string, ...)
{
	GVariant *target = NULL;
	if (format_string && *format_string) {
		va_list ap;
		va_start(ap, format_string);
		target = dtk_menu_build_variant(format_string, &ap);
		va_end(ap);
	}
	if (target) {
		g_variant_ref_sink(target);
		g_menu_item_set_action_and_target_value(menu_item, action, target);
		g_variant_unref(target);
	} else {
		g_menu_item_set_action_and_target_value(menu_item, action, NULL);
	}
}

void g_menu_item_set_detailed_action(GMenuItem *menu_item, const gchar *detailed_action)
{
	if (!menu_item)
		return;
	if (!detailed_action) {
		g_menu_item_set_action_and_target_value(menu_item, NULL, NULL);
		return;
	}
	gchar *name = NULL;
	GVariant *target = NULL;
	GError *error = NULL;
	if (!g_action_parse_detailed_name(detailed_action, &name, &target, &error)) {
		g_warning("g_menu_item_set_detailed_action: %s",
			  error ? error->message : "invalid detailed action");
		g_clear_error(&error);
		g_menu_item_set_action_and_target_value(menu_item, NULL, NULL);
		return;
	}
	if (target)
		g_variant_ref_sink(target);
	g_menu_item_set_action_and_target_value(menu_item, name, target);
	g_free(name);
	if (target)
		g_variant_unref(target);
}

/* ------------------------------------------------------------------ */
/* GMenu                                                               */
/* ------------------------------------------------------------------ */

struct _GMenu {
	GMenuModel parent_instance;
	GPtrArray *items; /* GMenuItem* refs */
	gboolean frozen;
};

typedef struct _GMenuClass GMenuClass;
struct _GMenuClass {
	GMenuModelClass parent_class;
};

G_DEFINE_TYPE(GMenu, g_menu, G_TYPE_MENU_MODEL)

static void g_menu_finalize(GObject *object)
{
	GMenu *self = (GMenu *)object;
	if (self->items)
		g_ptr_array_unref(self->items);
	G_OBJECT_CLASS(g_menu_parent_class)->finalize(object);
}

static void g_menu_init(GMenu *self)
{
	self->items = g_ptr_array_new_with_free_func(g_object_unref);
}

static gboolean menu_is_mutable(GMenuModel *model);
static gint menu_get_n_items(GMenuModel *model);
static void menu_get_item_attributes(GMenuModel *model, gint item_index, GHashTable **attributes);
static GMenuAttributeIter *menu_iterate_item_attributes(GMenuModel *model, gint item_index);
static GVariant *menu_get_item_attribute_value(GMenuModel *model, gint item_index,
					       const gchar *attribute,
					       const GVariantType *expected_type);
static void menu_get_item_links(GMenuModel *model, gint item_index, GHashTable **links);
static GMenuLinkIter *menu_iterate_item_links(GMenuModel *model, gint item_index);
static GMenuModel *menu_get_item_link(GMenuModel *model, gint item_index, const gchar *link);

static void g_menu_class_init(GMenuClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_menu_finalize;
	GMenuModelClass *model_class = G_MENU_MODEL_CLASS(klass);
	model_class->is_mutable = menu_is_mutable;
	model_class->get_n_items = menu_get_n_items;
	model_class->get_item_attributes = menu_get_item_attributes;
	model_class->iterate_item_attributes = menu_iterate_item_attributes;
	model_class->get_item_attribute_value = menu_get_item_attribute_value;
	model_class->get_item_links = menu_get_item_links;
	model_class->iterate_item_links = menu_iterate_item_links;
	model_class->get_item_link = menu_get_item_link;
}

GMenu *g_menu_new(void)
{
	return g_object_new(G_TYPE_MENU, NULL);
}

static gboolean menu_is_mutable(GMenuModel *model)
{
	return !((GMenu *)model)->frozen;
}

static gint menu_get_n_items(GMenuModel *model)
{
	return (gint)((GMenu *)model)->items->len;
}

static GVariant *menu_get_item_attribute_value(GMenuModel *model, gint item_index,
					       const gchar *attribute,
					       const GVariantType *expected_type)
{
	GMenu *self = (GMenu *)model;
	if (item_index < 0 || (guint)item_index >= self->items->len)
		return NULL;
	GMenuItem *item = self->items->pdata[item_index];
	return g_menu_item_get_attribute_value(item, attribute, expected_type);
}

static GMenuAttributeIter *menu_iterate_item_attributes(GMenuModel *model, gint item_index)
{
	GMenu *self = (GMenu *)model;
	if (item_index < 0 || (guint)item_index >= self->items->len)
		return NULL;
	GMenuItem *item = self->items->pdata[item_index];
	GMenuAttributeIter *iter = g_object_new(G_TYPE_MENU_ATTRIBUTE_ITER, NULL);
	DTKAttrIterPriv *priv = iter->priv;
	priv->table = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					    (GDestroyNotify)g_variant_unref);
	GHashTableIter it;
	gpointer key, val;
	g_hash_table_iter_init(&it, item->attributes);
	while (g_hash_table_iter_next(&it, &key, &val))
		g_hash_table_insert(priv->table, g_strdup(key), g_variant_ref(val));
	g_hash_table_iter_init(&priv->iter, priv->table);
	return iter;
}

static GMenuLinkIter *menu_iterate_item_links(GMenuModel *model, gint item_index)
{
	GMenu *self = (GMenu *)model;
	if (item_index < 0 || (guint)item_index >= self->items->len)
		return NULL;
	GMenuItem *item = self->items->pdata[item_index];
	GMenuLinkIter *iter = g_object_new(G_TYPE_MENU_LINK_ITER, NULL);
	DTKLinkIterPriv *priv = iter->priv;
	priv->table = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					    (GDestroyNotify)g_object_unref);
	GHashTableIter it;
	gpointer key, val;
	g_hash_table_iter_init(&it, item->links);
	while (g_hash_table_iter_next(&it, &key, &val))
		g_hash_table_insert(priv->table, g_strdup(key), g_object_ref(val));
	g_hash_table_iter_init(&priv->iter, priv->table);
	return iter;
}

static GMenuModel *menu_get_item_link(GMenuModel *model, gint item_index, const gchar *link)
{
	GMenu *self = (GMenu *)model;
	if (item_index < 0 || (guint)item_index >= self->items->len)
		return NULL;
	GMenuItem *item = self->items->pdata[item_index];
	return g_menu_item_get_link(item, link);
}

static void menu_get_item_attributes(GMenuModel *model, gint item_index, GHashTable **attributes)
{
	*attributes = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					    (GDestroyNotify)g_variant_unref);
	GMenu *self = (GMenu *)model;
	if (item_index < 0 || (guint)item_index >= self->items->len)
		return;
	GMenuItem *item = self->items->pdata[item_index];
	GHashTableIter it;
	gpointer key, val;
	g_hash_table_iter_init(&it, item->attributes);
	while (g_hash_table_iter_next(&it, &key, &val))
		g_hash_table_insert(*attributes, g_strdup(key), g_variant_ref(val));
}

static void menu_get_item_links(GMenuModel *model, gint item_index, GHashTable **links)
{
	*links = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
				       (GDestroyNotify)g_object_unref);
	GMenu *self = (GMenu *)model;
	if (item_index < 0 || (guint)item_index >= self->items->len)
		return;
	GMenuItem *item = self->items->pdata[item_index];
	GHashTableIter it;
	gpointer key, val;
	g_hash_table_iter_init(&it, item->links);
	while (g_hash_table_iter_next(&it, &key, &val))
		g_hash_table_insert(*links, g_strdup(key), g_object_ref(val));
}

void g_menu_freeze(GMenu *menu)
{
	if (menu)
		menu->frozen = TRUE;
}

void g_menu_insert_item(GMenu *menu, gint position, GMenuItem *item)
{
	if (!menu || !item)
		return;
	if (position < 0 || (guint)position > menu->items->len)
		position = (gint)menu->items->len;
	g_ptr_array_insert(menu->items, position, g_object_ref(item));
	g_menu_model_items_changed(G_MENU_MODEL(menu), position, 0, 1);
}

void g_menu_prepend_item(GMenu *menu, GMenuItem *item)
{
	g_menu_insert_item(menu, 0, item);
}

void g_menu_append_item(GMenu *menu, GMenuItem *item)
{
	g_menu_insert_item(menu, -1, item);
}

void g_menu_remove(GMenu *menu, gint position)
{
	if (!menu || position < 0 || (guint)position >= menu->items->len)
		return;
	g_ptr_array_remove_index(menu->items, (guint)position);
	g_menu_model_items_changed(G_MENU_MODEL(menu), position, 1, 0);
}

void g_menu_remove_all(GMenu *menu)
{
	if (!menu)
		return;
	gint n = (gint)menu->items->len;
	if (n == 0)
		return;
	g_ptr_array_set_size(menu->items, 0);
	g_menu_model_items_changed(G_MENU_MODEL(menu), 0, n, 0);
}

void g_menu_insert(GMenu *menu, gint position, const gchar *label, const gchar *detailed_action)
{
	GMenuItem *item = g_menu_item_new(label, detailed_action);
	g_menu_insert_item(menu, position, item);
	g_object_unref(item);
}

void g_menu_prepend(GMenu *menu, const gchar *label, const gchar *detailed_action)
{
	g_menu_insert(menu, 0, label, detailed_action);
}

void g_menu_append(GMenu *menu, const gchar *label, const gchar *detailed_action)
{
	g_menu_insert(menu, -1, label, detailed_action);
}

void g_menu_insert_section(GMenu *menu, gint position, const gchar *label, GMenuModel *section)
{
	GMenuItem *item = g_menu_item_new_section(label, section);
	g_menu_insert_item(menu, position, item);
	g_object_unref(item);
}

void g_menu_prepend_section(GMenu *menu, const gchar *label, GMenuModel *section)
{
	g_menu_insert_section(menu, 0, label, section);
}

void g_menu_append_section(GMenu *menu, const gchar *label, GMenuModel *section)
{
	g_menu_insert_section(menu, -1, label, section);
}

void g_menu_insert_submenu(GMenu *menu, gint position, const gchar *label, GMenuModel *submenu)
{
	GMenuItem *item = g_menu_item_new_submenu(label, submenu);
	g_menu_insert_item(menu, position, item);
	g_object_unref(item);
}

void g_menu_prepend_submenu(GMenu *menu, const gchar *label, GMenuModel *submenu)
{
	g_menu_insert_submenu(menu, 0, label, submenu);
}

void g_menu_append_submenu(GMenu *menu, const gchar *label, GMenuModel *submenu)
{
	g_menu_insert_submenu(menu, -1, label, submenu);
}
