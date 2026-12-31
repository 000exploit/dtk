/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTypePlugin interface and GTypeModule dynamic module support.
 */
#include "gobject-private.h"

#include <string.h>

/* ------------------------------------------------------------------ */
/* GTypePlugin interface                                               */
/* ------------------------------------------------------------------ */

static void dtk_type_plugin_default_init(GTypePluginClass *iface)
{
	(void)iface;
}

GType g_type_plugin_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter_pointer((gpointer *)&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_INTERFACE, "GTypePlugin",
							sizeof(GTypePluginClass),
							(GClassInitFunc)(void (*)(void))dtk_type_plugin_default_init,
							0, NULL, 0);
		g_type_interface_add_prerequisite(t, G_TYPE_OBJECT);
		g_once_init_leave_pointer((gpointer *)&type_id, (gpointer)t);
	}
	return (GType)type_id;
}

void g_type_plugin_use(GTypePlugin *plugin)
{
	if (!plugin)
		return;
	GTypePluginClass *iface = G_TYPE_PLUGIN_GET_CLASS(plugin);
	if (iface && iface->use_plugin)
		iface->use_plugin(plugin);
}

void g_type_plugin_unuse(GTypePlugin *plugin)
{
	if (!plugin)
		return;
	GTypePluginClass *iface = G_TYPE_PLUGIN_GET_CLASS(plugin);
	if (iface && iface->unuse_plugin)
		iface->unuse_plugin(plugin);
}

void g_type_plugin_complete_type_info(GTypePlugin *plugin, GType g_type,
				      GTypeInfo *info, GTypeValueTable *value_table)
{
	if (info)
		memset(info, 0, sizeof(*info));
	if (value_table)
		memset(value_table, 0, sizeof(*value_table));
	if (!plugin)
		return;
	GTypePluginClass *iface = G_TYPE_PLUGIN_GET_CLASS(plugin);
	if (iface && iface->complete_type_info)
		iface->complete_type_info(plugin, g_type, info, value_table);
}

void g_type_plugin_complete_interface_info(GTypePlugin *plugin, GType instance_type,
					   GType interface_type, GInterfaceInfo *info)
{
	if (info)
		memset(info, 0, sizeof(*info));
	if (!plugin)
		return;
	GTypePluginClass *iface = G_TYPE_PLUGIN_GET_CLASS(plugin);
	if (iface && iface->complete_interface_info)
		iface->complete_interface_info(plugin, instance_type, interface_type, info);
}

/* ------------------------------------------------------------------ */
/* GTypeModule                                                         */
/* ------------------------------------------------------------------ */

typedef struct DTKModuleTypeInfo {
	gboolean loaded;
	GType type;
	GType parent_type;
	GTypeInfo info;
} DTKModuleTypeInfo;

typedef struct DTKModuleInterfaceInfo {
	gboolean loaded;
	GType instance_type;
	GType interface_type;
	GInterfaceInfo info;
} DTKModuleInterfaceInfo;

static gpointer dtk_type_module_parent_class;

static void dtk_type_module_finalize(GObject *object)
{
	GTypeModule *module = G_TYPE_MODULE(object);
	g_free(module->name);
	module->name = NULL;
	while (module->type_infos) {
		GSList *l = module->type_infos;
		module->type_infos = l->next;
		g_free(l->data);
		g_free(l);
	}
	while (module->interface_infos) {
		GSList *l = module->interface_infos;
		module->interface_infos = l->next;
		g_free(l->data);
		g_free(l);
	}
	g_free(module->priv);
	module->priv = NULL;
	G_OBJECT_CLASS(dtk_type_module_parent_class)->finalize(object);
}

static void dtk_type_module_class_init(GTypeModuleClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	dtk_type_module_parent_class = g_type_class_peek_parent(klass);
	object_class->finalize = dtk_type_module_finalize;
}

static void dtk_type_module_use_plugin(GTypePlugin *plugin)
{
	if (!g_type_module_use(G_TYPE_MODULE(plugin)))
		g_error("Could not reload previously loaded plugin");
}

static void dtk_type_module_unuse_plugin(GTypePlugin *plugin)
{
	g_type_module_unuse(G_TYPE_MODULE(plugin));
}

static void dtk_type_module_complete_type_info(GTypePlugin *plugin, GType g_type,
					       GTypeInfo *info, GTypeValueTable *value_table)
{
	GTypeModule *module = G_TYPE_MODULE(plugin);
	for (GSList *l = module->type_infos; l; l = l->next) {
		DTKModuleTypeInfo *ti = l->data;
		if (ti->type == g_type) {
			*info = ti->info;
			if (ti->info.value_table && value_table)
				*value_table = *ti->info.value_table;
			return;
		}
	}
}

static void dtk_type_module_complete_interface_info(GTypePlugin *plugin, GType instance_type,
						    GType interface_type, GInterfaceInfo *info)
{
	GTypeModule *module = G_TYPE_MODULE(plugin);
	for (GSList *l = module->interface_infos; l; l = l->next) {
		DTKModuleInterfaceInfo *ii = l->data;
		if (ii->instance_type == instance_type && ii->interface_type == interface_type) {
			*info = ii->info;
			return;
		}
	}
}

static void dtk_type_module_iface_init(GTypePluginClass *iface)
{
	iface->use_plugin = dtk_type_module_use_plugin;
	iface->unuse_plugin = dtk_type_module_unuse_plugin;
	iface->complete_type_info = dtk_type_module_complete_type_info;
	iface->complete_interface_info = dtk_type_module_complete_interface_info;
}

GType g_type_module_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter_pointer((gpointer *)&type_id)) {
		static const GInterfaceInfo iface_info = {
			(GInterfaceInitFunc)(void (*)(void))dtk_type_module_iface_init,
			NULL, NULL
		};
		GType plugin_type = g_type_plugin_get_type();
		GType t = g_type_register_static_simple(G_TYPE_OBJECT, "GTypeModule",
							sizeof(GTypeModuleClass),
							(GClassInitFunc)(void (*)(void))dtk_type_module_class_init,
							sizeof(GTypeModule), NULL,
							G_TYPE_FLAG_ABSTRACT);
		g_type_add_interface_static(t, plugin_type, &iface_info);
		g_once_init_leave_pointer((gpointer *)&type_id, (gpointer)t);
	}
	return (GType)type_id;
}

void g_type_module_set_name(GTypeModule *module, const gchar *name)
{
	if (!module || !G_IS_TYPE_MODULE(module))
		return;
	g_free(module->name);
	module->name = g_strdup(name);
}

static DTKModuleTypeInfo *dtk_module_find_type(GTypeModule *module, GType type)
{
	for (GSList *l = module->type_infos; l; l = l->next) {
		DTKModuleTypeInfo *ti = l->data;
		if (ti->type == type)
			return ti;
	}
	return NULL;
}

gboolean g_type_module_use(GTypeModule *module)
{
	if (!module || !G_IS_TYPE_MODULE(module))
		return FALSE;
	module->use_count++;
	if (module->use_count == 1) {
		GTypeModuleClass *klass = G_TYPE_MODULE_GET_CLASS(module);
		if (!klass || !klass->load || !klass->load(module)) {
			module->use_count--;
			return FALSE;
		}
		for (GSList *l = module->type_infos; l; l = l->next) {
			DTKModuleTypeInfo *ti = l->data;
			if (!ti->loaded) {
				g_critical("plugin '%s' failed to register type '%s'",
					   module->name ? module->name : "(unknown)",
					   g_type_name(ti->type) ? g_type_name(ti->type) : "?");
				module->use_count--;
				return FALSE;
			}
		}
	}
	return TRUE;
}

void g_type_module_unuse(GTypeModule *module)
{
	if (!module || !G_IS_TYPE_MODULE(module) || module->use_count == 0)
		return;
	module->use_count--;
	if (module->use_count == 0) {
		GTypeModuleClass *klass = G_TYPE_MODULE_GET_CLASS(module);
		if (klass && klass->unload)
			klass->unload(module);
		for (GSList *l = module->type_infos; l; l = l->next) {
			DTKModuleTypeInfo *ti = l->data;
			ti->loaded = FALSE;
		}
		for (GSList *l = module->interface_infos; l; l = l->next) {
			DTKModuleInterfaceInfo *ii = l->data;
			ii->loaded = FALSE;
		}
	}
}

GType g_type_module_register_type(GTypeModule *module, GType parent_type,
				  const gchar *type_name, const GTypeInfo *type_info,
				  GTypeFlags flags)
{
	if (!type_name || !type_info)
		return 0;
	if (!module)
		return g_type_register_static_simple(parent_type, type_name, type_info->class_size,
						      type_info->class_init, type_info->instance_size,
						      type_info->instance_init, flags);
	if (!G_IS_TYPE_MODULE(module)) {
		g_warning("g_type_module_register_type: module is not a GTypeModule");
		return 0;
	}
	GType type = g_type_from_name(type_name);
	DTKModuleTypeInfo *ti = NULL;
	if (type) {
		GTypePlugin *old = g_type_get_plugin(type);
		if (old && old != G_TYPE_PLUGIN(module)) {
			g_critical("Two different plugins tried to register '%s'.", type_name);
			return 0;
		}
		ti = dtk_module_find_type(module, type);
		if (ti && ti->parent_type != parent_type) {
			g_critical("Type '%s' recreated with different parent type.", type_name);
			return 0;
		}
		if (!ti && !old) {
			g_critical("Type '%s' was previously registered statically.", type_name);
			return 0;
		}
	} else {
		type = g_type_register_static(parent_type, type_name, type_info, flags);
		if (!type)
			return 0;
		dtk_type_set_plugin(type, G_TYPE_PLUGIN(module));
	}
	if (!ti) {
		ti = g_new0(DTKModuleTypeInfo, 1);
		ti->type = type;
		ti->parent_type = parent_type;
		module->type_infos = g_slist_prepend(module->type_infos, ti);
	}
	ti->loaded = TRUE;
	ti->info = *type_info;
	if (type_info->value_table) {
		GTypeValueTable *vt = g_new(GTypeValueTable, 1);
		*vt = *type_info->value_table;
		ti->info.value_table = vt;
	}
	return type;
}

void g_type_module_add_interface(GTypeModule *module, GType instance_type,
				 GType interface_type, const GInterfaceInfo *interface_info)
{
	if (!interface_info)
		return;
	if (!module) {
		g_type_add_interface_static(instance_type, interface_type, interface_info);
		return;
	}
	if (!G_IS_TYPE_MODULE(module)) {
		g_warning("g_type_module_add_interface: module is not a GTypeModule");
		return;
	}
	DTKModuleInterfaceInfo *info = NULL;
	for (GSList *l = module->interface_infos; l; l = l->next) {
		DTKModuleInterfaceInfo *ii = l->data;
		if (ii->instance_type == instance_type && ii->interface_type == interface_type) {
			info = ii;
			break;
		}
	}
	if (!info) {
		if (g_type_is_a(instance_type, interface_type)) {
			GTypePlugin *old = g_type_interface_get_plugin(instance_type, interface_type);
			if (!old) {
				g_critical("Interface '%s' for '%s' was previously registered statically.",
					   g_type_name(interface_type), g_type_name(instance_type));
				return;
			}
			if (old != G_TYPE_PLUGIN(module)) {
				g_critical("Two different plugins tried to register interface '%s' for '%s'.",
					   g_type_name(interface_type), g_type_name(instance_type));
				return;
			}
		}
		info = g_new0(DTKModuleInterfaceInfo, 1);
		info->instance_type = instance_type;
		info->interface_type = interface_type;
		module->interface_infos = g_slist_prepend(module->interface_infos, info);
		g_type_add_interface_static(instance_type, interface_type, interface_info);
		dtk_interface_set_plugin(instance_type, interface_type, G_TYPE_PLUGIN(module));
	}
	info->loaded = TRUE;
	info->info = *interface_info;
}

GType g_type_module_register_enum(GTypeModule *module, const gchar *name,
				  const GEnumValue *const_static_values)
{
	if (!name || !const_static_values)
		return 0;
	if (module && !G_IS_TYPE_MODULE(module)) {
		g_warning("g_type_module_register_enum: invalid module");
		return 0;
	}
	GType type = g_type_from_name(name);
	if (type)
		return type;
	type = g_enum_register_static(name, const_static_values);
	if (type && module)
		dtk_type_set_plugin(type, G_TYPE_PLUGIN(module));
	return type;
}

GType g_type_module_register_flags(GTypeModule *module, const gchar *name,
				   const GFlagsValue *const_static_values)
{
	if (!name || !const_static_values)
		return 0;
	if (module && !G_IS_TYPE_MODULE(module)) {
		g_warning("g_type_module_register_flags: invalid module");
		return 0;
	}
	GType type = g_type_from_name(name);
	if (type)
		return type;
	type = g_flags_register_static(name, const_static_values);
	if (type && module)
		dtk_type_set_plugin(type, G_TYPE_PLUGIN(module));
	return type;
}
