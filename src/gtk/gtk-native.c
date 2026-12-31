/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkNative / GtkRoot interfaces.
 *
 * Both are real GInterfaces compatible with upstream GTK 4.24.  GtkWindow
 * implements them through its interface vtables; other native roots can do
 * the same and register their surface with gtk_native_get_for_surface().
 */
#include "gtk-private.h"
#include "gtk-native-private.h"

#include <string.h>

typedef struct {
	GtkNative *native; /* borrowed, window owns it while realized */
	GdkSurface *surface; /* borrowed from native */
} NativeSurfaceMap;

static GSList *native_surfaces;

G_DEFINE_INTERFACE_WITH_CODE(GtkRoot, gtk_root, GTK_TYPE_WIDGET,
			     g_type_interface_add_prerequisite(g_define_type_id, GTK_TYPE_NATIVE))

static GdkDisplay *gtk_root_default_get_display(GtkRoot *self)
{
	(void)self;
	return gdk_display_get_default();
}

static GtkWidget *gtk_root_default_get_focus(GtkRoot *self)
{
	(void)self;
	return NULL;
}

static void gtk_root_default_set_focus(GtkRoot *self, GtkWidget *focus)
{
	(void)self;
	(void)focus;
}

static void gtk_root_default_init(GtkRootInterface *iface)
{
	iface->get_display = gtk_root_default_get_display;
	iface->get_focus = gtk_root_default_get_focus;
	iface->set_focus = gtk_root_default_set_focus;
}

G_DEFINE_INTERFACE(GtkNative, gtk_native, GTK_TYPE_WIDGET)

static GdkSurface *gtk_native_default_get_surface(GtkNative *self)
{
	(void)self;
	return NULL;
}

static GskRenderer *gtk_native_default_get_renderer(GtkNative *self)
{
	(void)self;
	return NULL;
}

static void gtk_native_default_get_surface_transform(GtkNative *self, double *x, double *y)
{
	(void)self;
	if (x)
		*x = 0.0;
	if (y)
		*y = 0.0;
}

static void gtk_native_default_layout(GtkNative *self, int width, int height)
{
	(void)self;
	(void)width;
	(void)height;
}

static void gtk_native_default_init(GtkNativeInterface *iface)
{
	iface->get_surface = gtk_native_default_get_surface;
	iface->get_renderer = gtk_native_default_get_renderer;
	iface->get_surface_transform = gtk_native_default_get_surface_transform;
	iface->layout = gtk_native_default_layout;
}

void dtk_native_register(GtkNative *native, GdkSurface *surface)
{
	if (!native || !surface)
		return;
	for (GSList *l = native_surfaces; l; l = l->next) {
		NativeSurfaceMap *map = l->data;
		if (map->native == native || map->surface == surface) {
			map->native = native;
			map->surface = surface;
			return;
		}
	}
	NativeSurfaceMap *map = g_new0(NativeSurfaceMap, 1);
	map->native = native;
	map->surface = surface;
	native_surfaces = g_slist_append(native_surfaces, map);
}

void dtk_native_unregister(GtkNative *native, GdkSurface *surface)
{
	GSList *l = native_surfaces;
	while (l) {
		GSList *next = l->next;
		NativeSurfaceMap *map = l->data;
		if (map->native == native || (surface && map->surface == surface)) {
			native_surfaces = g_slist_remove_link(native_surfaces, l);
			g_slist_free_1(l);
			g_free(map);
		}
		l = next;
	}
}

void gtk_native_realize(GtkNative *self)
{
	g_return_if_fail(GTK_IS_NATIVE(self));
	gtk_widget_realize(GTK_WIDGET(self));
}

void gtk_native_unrealize(GtkNative *self)
{
	g_return_if_fail(GTK_IS_NATIVE(self));
	gtk_widget_unrealize(GTK_WIDGET(self));
}

GtkNative *gtk_native_get_for_surface(GdkSurface *surface)
{
	if (!surface)
		return NULL;
	for (GSList *l = native_surfaces; l; l = l->next) {
		NativeSurfaceMap *map = l->data;
		if (map->surface == surface && map->native && GTK_IS_NATIVE(map->native))
			return map->native;
	}
	GtkWindow *window = dtk_gtk_window_for_surface(surface);
	if (window && GTK_IS_NATIVE(window))
		return GTK_NATIVE(window);
	return NULL;
}

GdkSurface *gtk_native_get_surface(GtkNative *self)
{
	g_return_val_if_fail(GTK_IS_NATIVE(self), NULL);
	GtkNativeInterface *iface = GTK_NATIVE_GET_IFACE(self);
	return iface && iface->get_surface ? iface->get_surface(self) : NULL;
}

GskRenderer *gtk_native_get_renderer(GtkNative *self)
{
	g_return_val_if_fail(GTK_IS_NATIVE(self), NULL);
	GtkNativeInterface *iface = GTK_NATIVE_GET_IFACE(self);
	return iface && iface->get_renderer ? iface->get_renderer(self) : NULL;
}

void gtk_native_get_surface_transform(GtkNative *self, double *x, double *y)
{
	g_return_if_fail(GTK_IS_NATIVE(self));
	GtkNativeInterface *iface = GTK_NATIVE_GET_IFACE(self);
	if (iface && iface->get_surface_transform)
		iface->get_surface_transform(self, x, y);
	else {
		if (x)
			*x = 0.0;
		if (y)
			*y = 0.0;
	}
}

GdkDisplay *gtk_root_get_display(GtkRoot *self)
{
	g_return_val_if_fail(GTK_IS_ROOT(self), NULL);
	GtkRootInterface *iface = GTK_ROOT_GET_IFACE(self);
	return iface && iface->get_display ? iface->get_display(self) : gdk_display_get_default();
}

void gtk_root_set_focus(GtkRoot *self, GtkWidget *focus)
{
	g_return_if_fail(GTK_IS_ROOT(self));
	g_return_if_fail(focus == NULL || GTK_IS_WIDGET(focus));
	GtkRootInterface *iface = GTK_ROOT_GET_IFACE(self);
	if (iface && iface->set_focus)
		iface->set_focus(self, focus);
}

GtkWidget *gtk_root_get_focus(GtkRoot *self)
{
	g_return_val_if_fail(GTK_IS_ROOT(self), NULL);
	GtkRootInterface *iface = GTK_ROOT_GET_IFACE(self);
	return iface && iface->get_focus ? iface->get_focus(self) : NULL;
}
