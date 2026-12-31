/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSizeGroup — synchronize minimum/natural sizes across widgets.
 *
 * Membership is weak on both sides: the group stores raw widget pointers and
 * each widget stores raw group pointers in GtkWidgetPrivate.size_groups.
 * Widget finalization removes the widget from its groups; group finalization
 * removes the group from all widgets.
 */
#include "gtk-private.h"

struct _GtkSizeGroup {
	GObject parent_instance;
	GtkSizeGroupMode mode;
	GSList *widgets; /* raw GtkWidget*; no strong references */
};

G_DEFINE_FINAL_TYPE(GtkSizeGroup, gtk_size_group, G_TYPE_OBJECT)

enum {
	PROP_SIZE_GROUP_0,
	PROP_SIZE_GROUP_MODE,
	N_SIZE_GROUP_PROPS
};

static GParamSpec *size_group_props[N_SIZE_GROUP_PROPS];

static void size_group_queue_resize_all(GtkSizeGroup *self)
{
	for (GSList *l = self->widgets; l; l = l->next) {
		GtkWidget *widget = l->data;
		if (widget && GTK_IS_WIDGET(widget))
			dtk_widget_queue_resize_up(widget);
	}
}

void dtk_size_group_widget_destroyed(GtkSizeGroup *group, GtkWidget *widget)
{
	if (!group || !widget)
		return;
	GtkSizeGroup *self = group;
	self->widgets = g_slist_remove(self->widgets, widget);
	size_group_queue_resize_all(self);
}

gboolean dtk_size_group_affects(GtkSizeGroup *group, GtkOrientation orientation)
{
	if (!group)
		return FALSE;
	GtkSizeGroupMode mode = group->mode;
	if (mode == GTK_SIZE_GROUP_BOTH)
		return TRUE;
	if (orientation == GTK_ORIENTATION_HORIZONTAL)
		return mode == GTK_SIZE_GROUP_HORIZONTAL;
	return mode == GTK_SIZE_GROUP_VERTICAL;
}

GSList *dtk_size_group_peek_widgets(GtkSizeGroup *group)
{
	return group ? group->widgets : NULL;
}

static void gtk_size_group_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	GtkSizeGroup *self = GTK_SIZE_GROUP(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_SIZE_GROUP_MODE:
		gtk_size_group_set_mode(self, (GtkSizeGroupMode)g_value_get_int(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_size_group_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	GtkSizeGroup *self = GTK_SIZE_GROUP(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_SIZE_GROUP_MODE:
		g_value_set_int(value, (int)self->mode);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_size_group_dispose(GObject *object)
{
	GtkSizeGroup *self = GTK_SIZE_GROUP(object);
	while (self->widgets) {
		GtkWidget *widget = self->widgets->data;
		self->widgets = g_slist_delete_link(self->widgets, self->widgets);
		if (widget && GTK_IS_WIDGET(widget))
			dtk_widget_remove_size_group(widget, self);
	}
	G_OBJECT_CLASS(gtk_size_group_parent_class)->dispose(object);
}

static void gtk_size_group_class_init(GtkSizeGroupClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_size_group_set_property;
	object_class->get_property = gtk_size_group_get_property;
	object_class->dispose = gtk_size_group_dispose;

	size_group_props[PROP_SIZE_GROUP_MODE] =
		g_param_spec_int("mode", "Mode", "The directions in which the group affects sizes",
				 GTK_SIZE_GROUP_NONE, GTK_SIZE_GROUP_BOTH, GTK_SIZE_GROUP_NONE,
				 G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SIZE_GROUP_PROPS, size_group_props);
}

static void gtk_size_group_init(GtkSizeGroup *self)
{
	self->mode = GTK_SIZE_GROUP_NONE;
	self->widgets = NULL;
}

GtkSizeGroup *gtk_size_group_new(GtkSizeGroupMode mode)
{
	if (mode < GTK_SIZE_GROUP_NONE || mode > GTK_SIZE_GROUP_BOTH)
		mode = GTK_SIZE_GROUP_NONE;
	return g_object_new(GTK_TYPE_SIZE_GROUP, "mode", (int)mode, NULL);
}

void gtk_size_group_set_mode(GtkSizeGroup *size_group, GtkSizeGroupMode mode)
{
	g_return_if_fail(GTK_IS_SIZE_GROUP(size_group));
	if (mode < GTK_SIZE_GROUP_NONE || mode > GTK_SIZE_GROUP_BOTH)
		mode = GTK_SIZE_GROUP_NONE;
	if (size_group->mode == mode)
		return;
	size_group->mode = mode;
	g_object_notify_by_pspec(G_OBJECT(size_group), size_group_props[PROP_SIZE_GROUP_MODE]);
	size_group_queue_resize_all(size_group);
}

GtkSizeGroupMode gtk_size_group_get_mode(GtkSizeGroup *size_group)
{
	g_return_val_if_fail(GTK_IS_SIZE_GROUP(size_group), GTK_SIZE_GROUP_NONE);
	return size_group->mode;
}

void gtk_size_group_add_widget(GtkSizeGroup *size_group, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_SIZE_GROUP(size_group));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (g_slist_find(size_group->widgets, widget))
		return;
	size_group->widgets = g_slist_append(size_group->widgets, widget);
	dtk_widget_add_size_group(widget, size_group);
	size_group_queue_resize_all(size_group);
}

void gtk_size_group_remove_widget(GtkSizeGroup *size_group, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_SIZE_GROUP(size_group));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (!g_slist_find(size_group->widgets, widget))
		return;
	size_group->widgets = g_slist_remove(size_group->widgets, widget);
	dtk_widget_remove_size_group(widget, size_group);
	size_group_queue_resize_all(size_group);
	dtk_widget_queue_resize_up(widget);
}

GSList *gtk_size_group_get_widgets(GtkSizeGroup *size_group)
{
	g_return_val_if_fail(GTK_IS_SIZE_GROUP(size_group), NULL);
	return size_group->widgets;
}
