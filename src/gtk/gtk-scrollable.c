/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkScrollable interface implementation. */
#include "gtk-private.h"

#include <gtk/gtkscrollable.h>

G_DEFINE_INTERFACE(GtkScrollable, gtk_scrollable, G_TYPE_OBJECT)

static void gtk_scrollable_default_init(GtkScrollableInterface *iface)
{
	g_object_interface_install_property(iface,
		g_param_spec_object("hadjustment", "Horizontal adjustment",
				    "Horizontal adjustment", GTK_TYPE_ADJUSTMENT,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME | G_PARAM_CONSTRUCT));
	g_object_interface_install_property(iface,
		g_param_spec_object("vadjustment", "Vertical adjustment",
				    "Vertical adjustment", GTK_TYPE_ADJUSTMENT,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME | G_PARAM_CONSTRUCT));
	g_object_interface_install_property(iface,
		g_param_spec_enum("hscroll-policy", "Horizontal scroll policy",
				  "Horizontal scroll policy", GTK_TYPE_SCROLLABLE_POLICY,
				  GTK_SCROLL_MINIMUM, G_PARAM_READWRITE | G_PARAM_STATIC_NAME));
	g_object_interface_install_property(iface,
		g_param_spec_enum("vscroll-policy", "Vertical scroll policy",
				  "Vertical scroll policy", GTK_TYPE_SCROLLABLE_POLICY,
				  GTK_SCROLL_MINIMUM, G_PARAM_READWRITE | G_PARAM_STATIC_NAME));
}

GtkAdjustment *gtk_scrollable_get_hadjustment(GtkScrollable *scrollable)
{
	g_return_val_if_fail(GTK_IS_SCROLLABLE(scrollable), NULL);
	GValue value = G_VALUE_INIT;
	g_value_init(&value, GTK_TYPE_ADJUSTMENT);
	g_object_get_property(G_OBJECT(scrollable), "hadjustment", &value);
	GtkAdjustment *adj = g_value_get_object(&value);
	g_value_unset(&value);
	return adj;
}

void gtk_scrollable_set_hadjustment(GtkScrollable *scrollable, GtkAdjustment *hadjustment)
{
	g_return_if_fail(GTK_IS_SCROLLABLE(scrollable));
	g_object_set(scrollable, "hadjustment", hadjustment, NULL);
}

GtkAdjustment *gtk_scrollable_get_vadjustment(GtkScrollable *scrollable)
{
	g_return_val_if_fail(GTK_IS_SCROLLABLE(scrollable), NULL);
	GValue value = G_VALUE_INIT;
	g_value_init(&value, GTK_TYPE_ADJUSTMENT);
	g_object_get_property(G_OBJECT(scrollable), "vadjustment", &value);
	GtkAdjustment *adj = g_value_get_object(&value);
	g_value_unset(&value);
	return adj;
}

void gtk_scrollable_set_vadjustment(GtkScrollable *scrollable, GtkAdjustment *vadjustment)
{
	g_return_if_fail(GTK_IS_SCROLLABLE(scrollable));
	g_object_set(scrollable, "vadjustment", vadjustment, NULL);
}

gboolean gtk_scrollable_get_border(GtkScrollable *scrollable, GtkBorder *border)
{
	g_return_val_if_fail(GTK_IS_SCROLLABLE(scrollable), FALSE);
	g_return_val_if_fail(border != NULL, FALSE);
	GtkScrollableInterface *iface = GTK_SCROLLABLE_GET_IFACE(scrollable);
	if (iface && iface->get_border)
		return iface->get_border(scrollable, border);
	memset(border, 0, sizeof(*border));
	return FALSE;
}
