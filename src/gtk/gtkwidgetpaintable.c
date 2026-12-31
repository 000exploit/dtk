/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWidgetPaintable — snapshots a widget as a GdkPaintable. */
#include "gtk-private.h"
#include <gtk/gtkwidgetpaintable.h>

struct _GtkWidgetPaintable {
	GObject parent_instance;
	GtkWidget *widget; /* weak, cleared by weak notify */
};

enum { PROP_0, PROP_WIDGET, N_PROPS };
static GParamSpec *wp_props[N_PROPS];

static void gtk_widget_paintable_paintable_init(GdkPaintableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkWidgetPaintable, gtk_widget_paintable, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE,
					      gtk_widget_paintable_paintable_init))

static void widget_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
				      double width, double height)
{
	GtkWidgetPaintable *self = GTK_WIDGET_PAINTABLE(paintable);
	if (!self->widget || width <= 0.0 || height <= 0.0 || !gtk_widget_get_visible(self->widget))
		return;
	if (gtk_widget_get_width(self->widget) <= 0 || gtk_widget_get_height(self->widget) <= 0)
		return;
	GtkSnapshot *nested = gtk_snapshot_new();
	dtk_widget_snapshot(self->widget, nested);
	GskRenderNode *node = gtk_snapshot_free_to_node(nested);
	if (node) {
		gtk_snapshot_append_node(snapshot, node);
		gsk_render_node_unref(node);
	}
}

static int widget_paintable_get_width(GdkPaintable *paintable)
{
	GtkWidgetPaintable *self = GTK_WIDGET_PAINTABLE(paintable);
	return self->widget ? gtk_widget_get_width(self->widget) : 0;
}

static int widget_paintable_get_height(GdkPaintable *paintable)
{
	GtkWidgetPaintable *self = GTK_WIDGET_PAINTABLE(paintable);
	return self->widget ? gtk_widget_get_height(self->widget) : 0;
}

static void gtk_widget_paintable_paintable_init(GdkPaintableInterface *iface)
{
	iface->snapshot = widget_paintable_snapshot;
	iface->get_intrinsic_width = widget_paintable_get_width;
	iface->get_intrinsic_height = widget_paintable_get_height;
}

static void gtk_widget_paintable_set_property(GObject *object, guint prop_id,
					      const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == PROP_WIDGET)
		gtk_widget_paintable_set_widget(GTK_WIDGET_PAINTABLE(object),
						g_value_get_object(value));
}

static void gtk_widget_paintable_get_property(GObject *object, guint prop_id, GValue *value,
					      GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == PROP_WIDGET)
		g_value_set_object(value, GTK_WIDGET_PAINTABLE(object)->widget);
}

static void gtk_widget_paintable_class_init(GtkWidgetPaintableClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_widget_paintable_set_property;
	object_class->get_property = gtk_widget_paintable_get_property;
	wp_props[PROP_WIDGET] = g_param_spec_object("widget", "Widget", "Observed widget",
						    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PROPS, wp_props);
}

static void gtk_widget_paintable_init(GtkWidgetPaintable *self)
{
	self->widget = NULL;
}

GtkWidget *gtk_widget_paintable_get_widget(GtkWidgetPaintable *self)
{
	g_return_val_if_fail(GTK_IS_WIDGET_PAINTABLE(self), NULL);
	return self->widget;
}

void gtk_widget_paintable_set_widget(GtkWidgetPaintable *self, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET_PAINTABLE(self));
	if (self->widget == widget)
		return;
	if (self->widget) {
		g_object_remove_weak_pointer(G_OBJECT(self->widget),
					     (gpointer *)&self->widget);
		self->widget = NULL;
	}
	if (widget) {
		self->widget = widget;
		g_object_add_weak_pointer(G_OBJECT(widget), (gpointer *)&self->widget);
	}
	g_object_notify_by_pspec(G_OBJECT(self), wp_props[PROP_WIDGET]);
	if (wp_props[PROP_WIDGET])
		gdk_paintable_invalidate_size(GDK_PAINTABLE(self));
}

GdkPaintable *gtk_widget_paintable_new(GtkWidget *widget)
{
	return g_object_new(GTK_TYPE_WIDGET_PAINTABLE, "widget", widget, NULL);
}
