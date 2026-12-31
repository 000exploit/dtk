/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal GIO extension point registry and D-Bus compatibility surface.
 * DTK GIO has no D-Bus transport; proxy constructors report an error so
 * callers fall back to non-portal paths.
 */
#include <gio/gio.h>
#include <string.h>

struct _GIOExtension {
	char *name;
	GType type;
	int priority;
};

struct _GIOExtensionPoint {
	char *name;
	GType required_type;
	GPtrArray *extensions;
};

static GPtrArray *dtk_extension_points;

static void extension_free(gpointer data)
{
	GIOExtension *ext = data;
	g_free(ext->name);
	g_free(ext);
}

static void extension_point_free(gpointer data)
{
	GIOExtensionPoint *ep = data;
	g_free(ep->name);
	g_ptr_array_free(ep->extensions, TRUE);
	g_free(ep);
}

GIOExtensionPoint *g_io_extension_point_lookup(const char *name)
{
	if (!name || !dtk_extension_points)
		return NULL;
	for (guint i = 0; i < dtk_extension_points->len; i++) {
		GIOExtensionPoint *ep = g_ptr_array_index(dtk_extension_points, i);
		if (strcmp(ep->name, name) == 0)
			return ep;
	}
	return NULL;
}

GIOExtensionPoint *g_io_extension_point_register(const char *name)
{
	if (!name)
		return NULL;
	GIOExtensionPoint *ep = g_io_extension_point_lookup(name);
	if (ep)
		return ep;
	if (!dtk_extension_points)
		dtk_extension_points = g_ptr_array_new_with_free_func(extension_point_free);
	ep = g_new0(GIOExtensionPoint, 1);
	ep->name = g_strdup(name);
	ep->extensions = g_ptr_array_new_with_free_func(extension_free);
	g_ptr_array_add(dtk_extension_points, ep);
	return ep;
}

GIOExtension *g_io_extension_point_implement(const char *extension_point_name, GType type,
					     const char *extension_name, int priority)
{
	GIOExtensionPoint *ep = g_io_extension_point_lookup(extension_point_name);
	if (!ep || !extension_name)
		return NULL;
	GIOExtension *ext = g_new0(GIOExtension, 1);
	ext->name = g_strdup(extension_name);
	ext->type = type;
	ext->priority = priority;
	g_ptr_array_add(ep->extensions, ext);
	return ext;
}

GType g_io_extension_get_type(GIOExtension *extension)
{
	return extension ? extension->type : G_TYPE_INVALID;
}

const char *g_io_extension_get_name(GIOExtension *extension)
{
	return extension ? extension->name : NULL;
}

/* --- GDBusProxy / GDBusError minimal compatibility --- */

GQuark g_dbus_error_quark(void)
{
	return g_quark_from_static_string("g-dbus-error-quark");
}

gboolean g_dbus_error_is_remote_error(const GError *error)
{
	return error && error->domain == G_DBUS_ERROR &&
	       error->code >= G_DBUS_ERROR_FAILED && error->code <= G_DBUS_ERROR_UNKNOWN_OBJECT;
}

char *g_dbus_error_get_remote_error(const GError *error)
{
	(void)error;
	return NULL;
}

GType g_dbus_proxy_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_type_register_static_simple(G_TYPE_OBJECT, "GDBusProxy",
						       sizeof(GDBusProxyClass), NULL,
						       sizeof(GDBusProxy), NULL, 0);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GDBusProxy *g_dbus_proxy_new_for_bus_sync(GBusType bus_type, GDBusProxyFlags flags,
					  void *info, const char *name,
					  const char *object_path,
					  const char *interface_name,
					  void *cancellable, GError **error)
{
	(void)bus_type; (void)flags; (void)info; (void)name;
	(void)object_path; (void)interface_name; (void)cancellable;
	if (error && !*error)
		g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN,
				    "D-Bus is not available in this DTK GIO build");
	return NULL;
}

GVariant *g_dbus_proxy_call_sync(GDBusProxy *proxy, const char *method_name,
				 GVariant *parameters, GDBusCallFlags flags,
				 int timeout_msec, void *cancellable, GError **error)
{
	(void)proxy; (void)method_name; (void)parameters; (void)flags;
	(void)timeout_msec; (void)cancellable;
	if (error && !*error)
		g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN,
				    "D-Bus is not available in this DTK GIO build");
	return NULL;
}
