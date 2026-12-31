/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkOrientable interface implementation with property fallback. */
#include "gtk-private.h"
#include <gtk/gtkorientable.h>

G_DEFINE_INTERFACE(GtkOrientable, gtk_orientable, G_TYPE_OBJECT)

static void gtk_orientable_default_init(GtkOrientableInterface *iface)
{
	g_object_interface_install_property(iface,
		g_param_spec_enum("orientation", "Orientation", "Orientation",
				  GTK_TYPE_ORIENTATION, GTK_ORIENTATION_HORIZONTAL,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				  G_PARAM_EXPLICIT_NOTIFY));
}

GtkOrientation gtk_orientable_get_orientation(GtkOrientable *orientable)
{
	g_return_val_if_fail(GTK_IS_ORIENTABLE(orientable), GTK_ORIENTATION_HORIZONTAL);
	GtkOrientableInterface *iface = GTK_ORIENTABLE_GET_IFACE(orientable);
	if (iface && iface->get_orientation)
		return iface->get_orientation(orientable);
	GObject *obj = G_OBJECT(orientable);
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(obj),
							 "orientation");
	if (pspec) {
		int value = GTK_ORIENTATION_HORIZONTAL;
		g_object_get(obj, "orientation", &value, NULL);
		return value == GTK_ORIENTATION_VERTICAL ? GTK_ORIENTATION_VERTICAL :
							   GTK_ORIENTATION_HORIZONTAL;
	}
	gpointer stored = g_object_get_data(obj, "dtk-orientable-orientation");
	return GPOINTER_TO_INT(stored) == GTK_ORIENTATION_VERTICAL ?
		GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL;
}

void gtk_orientable_set_orientation(GtkOrientable *orientable, GtkOrientation orientation)
{
	g_return_if_fail(GTK_IS_ORIENTABLE(orientable));
	g_return_if_fail(orientation == GTK_ORIENTATION_HORIZONTAL ||
			 orientation == GTK_ORIENTATION_VERTICAL);
	GtkOrientableInterface *iface = GTK_ORIENTABLE_GET_IFACE(orientable);
	if (iface && iface->set_orientation) {
		iface->set_orientation(orientable, orientation);
		return;
	}
	GObject *obj = G_OBJECT(orientable);
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(obj),
							 "orientation");
	if (pspec) {
		g_object_set(obj, "orientation", (int)orientation, NULL);
		return;
	}
	if (GPOINTER_TO_INT(g_object_get_data(obj, "dtk-orientable-orientation")) ==
	    (int)orientation)
		return;
	g_object_set_data(obj, "dtk-orientable-orientation",
			  GINT_TO_POINTER((int)orientation));
	g_object_notify_by_pspec(obj, pspec);
}
