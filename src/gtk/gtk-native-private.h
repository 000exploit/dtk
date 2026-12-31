/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal vfunc tables for the GtkRoot/GtkNative interfaces. */
#ifndef DTK_GTK_NATIVE_PRIVATE_H
#define DTK_GTK_NATIVE_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

struct _GtkRootInterface {
	GTypeInterface g_iface;

	GdkDisplay *(*get_display)(GtkRoot *self);
	GtkWidget *(*get_focus)(GtkRoot *self);
	void (*set_focus)(GtkRoot *self, GtkWidget *focus);
};

struct _GtkNativeInterface {
	GTypeInterface g_iface;

	GdkSurface *(*get_surface)(GtkNative *self);
	GskRenderer *(*get_renderer)(GtkNative *self);
	void (*get_surface_transform)(GtkNative *self, double *x, double *y);
	void (*layout)(GtkNative *self, int width, int height);
};

/* Registry used by gtk_native_get_for_surface(): native roots register their
 * surface on realize and unregister on unrealize/destroy. */
void dtk_native_register(GtkNative *native, GdkSurface *surface);
void dtk_native_unregister(GtkNative *native, GdkSurface *surface);

G_END_DECLS

#endif /* DTK_GTK_NATIVE_PRIVATE_H */
