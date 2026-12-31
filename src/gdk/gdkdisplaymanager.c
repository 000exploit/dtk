/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GdkDisplayManager — singleton registry for open GdkDisplay objects.
 */
#include "gdk-private.h"

struct _GdkDisplayManager {
	GObject parent_instance;
	GPtrArray *displays; /* weak references to GdkDisplay */
	GdkDisplay *default_display; /* weak */
};

G_DEFINE_FINAL_TYPE(GdkDisplayManager, gdk_display_manager, G_TYPE_OBJECT)

static GdkDisplayManager *default_manager;

static void display_destroyed(gpointer data, GObject *where)
{
	GdkDisplayManager *self = data;
	if (!self->displays)
		return;
	for (guint i = 0; i < self->displays->len; i++) {
		if (g_ptr_array_index(self->displays, i) == where) {
			g_ptr_array_remove_index(self->displays, i);
			break;
		}
	}
	if (self->default_display == (GdkDisplay *)where)
		self->default_display = NULL;
}

void dtk_display_manager_display_opened(GdkDisplay *display)
{
	if (!default_manager || !display)
		return;
	for (guint i = 0; i < default_manager->displays->len; i++)
		if (g_ptr_array_index(default_manager->displays, i) == display)
			return;
	g_ptr_array_add(default_manager->displays, display);
	g_object_weak_ref(G_OBJECT(display), display_destroyed, default_manager);
	g_signal_emit_by_name(default_manager, "display-opened", display);
}

void dtk_display_manager_display_closed(GdkDisplay *display)
{
	if (!default_manager || !display)
		return;
	if (default_manager->default_display == display)
		default_manager->default_display = NULL;
	g_signal_emit_by_name(default_manager, "display-closed", display);
}

static void gdk_display_manager_dispose(GObject *object)
{
	GdkDisplayManager *self = GDK_DISPLAY_MANAGER(object);
	if (self->displays) {
		for (guint i = 0; i < self->displays->len; i++) {
			GdkDisplay *d = g_ptr_array_index(self->displays, i);
			if (d)
				g_object_weak_unref(G_OBJECT(d), display_destroyed, self);
		}
		g_ptr_array_free(self->displays, TRUE);
		self->displays = NULL;
	}
	G_OBJECT_CLASS(gdk_display_manager_parent_class)->dispose(object);
}

static void gdk_display_manager_class_init(GdkDisplayManagerClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gdk_display_manager_dispose;
	g_signal_new("display-opened", GDK_TYPE_DISPLAY_MANAGER, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 1, GDK_TYPE_DISPLAY);
	g_signal_new("display-closed", GDK_TYPE_DISPLAY_MANAGER, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 1, GDK_TYPE_DISPLAY);
}

static void gdk_display_manager_init(GdkDisplayManager *self)
{
	self->displays = g_ptr_array_new();
}

GdkDisplayManager *gdk_display_manager_get(void)
{
	if (!default_manager) {
		default_manager = g_object_new(GDK_TYPE_DISPLAY_MANAGER, NULL);
		/* Ensure an open default display is registered. */
		GdkDisplay *display = gdk_display_get_default();
		if (display)
			dtk_display_manager_display_opened(display);
	}
	return default_manager;
}

GdkDisplay *gdk_display_manager_get_default_display(GdkDisplayManager *manager)
{
	g_return_val_if_fail(GDK_IS_DISPLAY_MANAGER(manager), NULL);
	if (!manager->default_display) {
		GdkDisplay *d = gdk_display_get_default();
		if (d)
			manager->default_display = d;
	}
	return manager->default_display;
}

void gdk_display_manager_set_default_display(GdkDisplayManager *manager, GdkDisplay *display)
{
	g_return_if_fail(GDK_IS_DISPLAY_MANAGER(manager));
	manager->default_display = display;
}

GSList *gdk_display_manager_list_displays(GdkDisplayManager *manager)
{
	g_return_val_if_fail(GDK_IS_DISPLAY_MANAGER(manager), NULL);
	GdkDisplay *d = gdk_display_get_default();
	if (d)
		dtk_display_manager_display_opened(d);
	GSList *list = NULL;
	if (manager->displays) {
		for (guint i = 0; i < manager->displays->len; i++) {
			GdkDisplay *display = g_ptr_array_index(manager->displays, i);
			if (display)
				list = g_slist_prepend(list, display);
		}
	}
	return g_slist_reverse(list);
}
