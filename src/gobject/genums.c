/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GEnum/GFlags runtime registration and lookup. */
#include <glib-object.h>
#include <string.h>

static void dtk_enum_class_init(gpointer klass, gpointer class_data)
{
	GEnumClass *ec = klass;
	const GEnumValue *values = class_data;

	if (!values)
		return;
	ec->values = (GEnumValue *)(guintptr)values;
	gboolean first = TRUE;
	guint n = 0;
	for (const GEnumValue *v = values; v->value_name; v++) {
		if (first) {
			ec->minimum = v->value;
			ec->maximum = v->value;
			first = FALSE;
		} else {
			if (v->value < ec->minimum)
				ec->minimum = v->value;
			if (v->value > ec->maximum)
				ec->maximum = v->value;
		}
		n++;
	}
	ec->n_values = n;
}

static void dtk_flags_class_init(gpointer klass, gpointer class_data)
{
	GFlagsClass *fc = klass;
	const GFlagsValue *values = class_data;

	if (!values)
		return;
	fc->values = (GFlagsValue *)(guintptr)values;
	fc->mask = 0;
	guint n = 0;
	for (const GFlagsValue *v = values; v->value_name; v++) {
		fc->mask |= v->value;
		n++;
	}
	fc->n_values = n;
}

static GType dtk_register_enum_or_flags(GType parent, const gchar *name,
					gconstpointer values, GClassInitFunc class_init,
					gsize class_size)
{
	if (!name || !*name || !values)
		return 0;
	GType existing = g_type_from_name(name);
	if (existing)
		return existing;
	GTypeInfo info;
	memset(&info, 0, sizeof(info));
	info.class_size = (guint16)class_size;
	info.class_init = class_init;
	info.class_data = values;
	return g_type_register_static(parent, name, &info, 0);
}

GType g_enum_register_static(const gchar *name, const GEnumValue *const_static_values)
{
	return dtk_register_enum_or_flags(G_TYPE_ENUM, name, const_static_values,
					  dtk_enum_class_init, sizeof(GEnumClass));
}

GType g_flags_register_static(const gchar *name, const GFlagsValue *const_static_values)
{
	return dtk_register_enum_or_flags(G_TYPE_FLAGS, name, const_static_values,
					  dtk_flags_class_init, sizeof(GFlagsClass));
}

GEnumValue *g_enum_get_value(GEnumClass *enum_class, gint value)
{
	if (!enum_class || !enum_class->values)
		return NULL;
	for (guint i = 0; enum_class->values[i].value_name; i++)
		if (enum_class->values[i].value == value)
			return &enum_class->values[i];
	return NULL;
}

GEnumValue *g_enum_get_value_by_name(GEnumClass *enum_class, const gchar *name)
{
	if (!enum_class || !name || !enum_class->values)
		return NULL;
	for (guint i = 0; enum_class->values[i].value_name; i++)
		if (strcmp(enum_class->values[i].value_name, name) == 0)
			return &enum_class->values[i];
	return NULL;
}

GEnumValue *g_enum_get_value_by_nick(GEnumClass *enum_class, const gchar *nick)
{
	if (!enum_class || !nick || !enum_class->values)
		return NULL;
	for (guint i = 0; enum_class->values[i].value_name; i++)
		if (enum_class->values[i].value_nick &&
		    strcmp(enum_class->values[i].value_nick, nick) == 0)
			return &enum_class->values[i];
	return NULL;
}

GFlagsValue *g_flags_get_first_value(GFlagsClass *flags_class, guint value)
{
	if (!flags_class || !flags_class->values)
		return NULL;
	for (guint i = 0; flags_class->values[i].value_name; i++)
		if ((flags_class->values[i].value & ~value) == 0)
			return &flags_class->values[i];
	return NULL;
}

GFlagsValue *g_flags_get_value_by_name(GFlagsClass *flags_class, const gchar *name)
{
	if (!flags_class || !name || !flags_class->values)
		return NULL;
	for (guint i = 0; flags_class->values[i].value_name; i++)
		if (strcmp(flags_class->values[i].value_name, name) == 0)
			return &flags_class->values[i];
	return NULL;
}

GFlagsValue *g_flags_get_value_by_nick(GFlagsClass *flags_class, const gchar *nick)
{
	if (!flags_class || !nick || !flags_class->values)
		return NULL;
	for (guint i = 0; flags_class->values[i].value_name; i++)
		if (flags_class->values[i].value_nick &&
		    strcmp(flags_class->values[i].value_nick, nick) == 0)
			return &flags_class->values[i];
	return NULL;
}

const gchar *g_type_name_from_instance(GTypeInstance *instance)
{
	return instance ? g_type_name(G_TYPE_FROM_INSTANCE(instance)) : NULL;
}

const gchar *g_type_name_from_class(GTypeClass *g_class)
{
	return g_class ? g_type_name(G_TYPE_FROM_CLASS(g_class)) : NULL;
}
