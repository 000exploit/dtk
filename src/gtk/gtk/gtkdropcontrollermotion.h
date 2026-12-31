/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDropControllerMotion (GTK 4). */
#ifndef __GTK_DROP_CONTROLLER_MOTION_H__
#define __GTK_DROP_CONTROLLER_MOTION_H__

#include <gtk/gtkeventcontroller.h>
#include <gdk/gdk.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_DROP_CONTROLLER_MOTION (gtk_drop_controller_motion_get_type())
DTK_PUBLIC GType gtk_drop_controller_motion_get_type(void);
G_DECLARE_FINAL_TYPE(GtkDropControllerMotion, gtk_drop_controller_motion, GTK,
		     DROP_CONTROLLER_MOTION, GtkEventController)
DTK_PUBLIC GtkEventController *gtk_drop_controller_motion_new(void);
DTK_PUBLIC gboolean gtk_drop_controller_motion_contains_pointer(
	GtkDropControllerMotion *self);
DTK_PUBLIC GdkDrop *gtk_drop_controller_motion_get_drop(GtkDropControllerMotion *self);
DTK_PUBLIC gboolean gtk_drop_controller_motion_is_pointer(GtkDropControllerMotion *self);
G_END_DECLS

#endif /* __GTK_DROP_CONTROLLER_MOTION_H__ */
