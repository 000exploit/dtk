/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDropControllerMotion — drop motion tracking controller subset. */
#include "gtk-private.h"
#include <gtk/gtkdropcontrollermotion.h>

struct _GtkDropControllerMotion {
	GtkEventController parent_instance;
	GdkDrop *drop;
	gboolean contains_pointer;
	gboolean is_pointer;
};
G_DEFINE_FINAL_TYPE(GtkDropControllerMotion, gtk_drop_controller_motion,
		    GTK_TYPE_EVENT_CONTROLLER)
static void gtk_drop_controller_motion_class_init(GtkDropControllerMotionClass *klass)
{
	(void)klass;
	g_signal_new("enter", GTK_TYPE_DROP_CONTROLLER_MOTION, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	g_signal_new("leave", GTK_TYPE_DROP_CONTROLLER_MOTION, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("motion", GTK_TYPE_DROP_CONTROLLER_MOTION, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
}
static void gtk_drop_controller_motion_init(GtkDropControllerMotion *self) { (void)self; }
GtkEventController *gtk_drop_controller_motion_new(void)
{
	return g_object_new(GTK_TYPE_DROP_CONTROLLER_MOTION, NULL);
}
gboolean gtk_drop_controller_motion_contains_pointer(GtkDropControllerMotion *self)
{
	return self ? self->contains_pointer : FALSE;
}
GdkDrop *gtk_drop_controller_motion_get_drop(GtkDropControllerMotion *self)
{
	return self ? self->drop : NULL;
}
gboolean gtk_drop_controller_motion_is_pointer(GtkDropControllerMotion *self)
{
	return self ? self->is_pointer : FALSE;
}
