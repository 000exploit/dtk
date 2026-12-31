/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GdkDisplayManager — display registry and change signals. */
#ifndef __GDK_DISPLAY_MANAGER_H__
#define __GDK_DISPLAY_MANAGER_H__

#include <gdk/gdktypes.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GDK_TYPE_DISPLAY_MANAGER (gdk_display_manager_get_type())
DTK_PUBLIC GType gdk_display_manager_get_type(void);
G_DECLARE_FINAL_TYPE(GdkDisplayManager, gdk_display_manager, GDK, DISPLAY_MANAGER, GObject)

DTK_PUBLIC GdkDisplayManager *gdk_display_manager_get(void);
DTK_PUBLIC GdkDisplay *gdk_display_manager_get_default_display(GdkDisplayManager *manager);
DTK_PUBLIC void gdk_display_manager_set_default_display(GdkDisplayManager *manager,
							 GdkDisplay *display);
DTK_PUBLIC GSList *gdk_display_manager_list_displays(GdkDisplayManager *manager);

G_END_DECLS

#endif /* __GDK_DISPLAY_MANAGER_H__ */
