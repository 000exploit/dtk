/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkOrientable interface. */
#ifndef __GTK_ORIENTABLE_H__
#define __GTK_ORIENTABLE_H__

#include <gtk/gtktypes.h>
#include <gtk/gtkenums.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_ORIENTABLE (gtk_orientable_get_type())
DTK_PUBLIC GType gtk_orientable_get_type(void) G_GNUC_CONST;
G_DECLARE_INTERFACE(GtkOrientable, gtk_orientable, GTK, ORIENTABLE, GObject)

struct _GtkOrientableInterface {
	GTypeInterface g_iface;

	GtkOrientation (*get_orientation)(GtkOrientable *orientable);
	void (*set_orientation)(GtkOrientable *orientable, GtkOrientation orientation);
};

DTK_PUBLIC GtkOrientation gtk_orientable_get_orientation(GtkOrientable *orientable);
DTK_PUBLIC void gtk_orientable_set_orientation(GtkOrientable *orientable,
					       GtkOrientation orientation);

G_END_DECLS

#endif /* __GTK_ORIENTABLE_H__ */
