/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __GDK_APP_LAUNCH_CONTEXT_H__
#define __GDK_APP_LAUNCH_CONTEXT_H__
#include <gdk/gdktypes.h>
#include <gio/gio.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GDK_TYPE_APP_LAUNCH_CONTEXT (gdk_app_launch_context_get_type())
DTK_PUBLIC GType gdk_app_launch_context_get_type(void);
G_DECLARE_FINAL_TYPE(GdkAppLaunchContext, gdk_app_launch_context, GDK, APP_LAUNCH_CONTEXT, GAppLaunchContext)
DTK_PUBLIC GdkDisplay *gdk_app_launch_context_get_display(GdkAppLaunchContext *context);
DTK_PUBLIC void gdk_app_launch_context_set_desktop(GdkAppLaunchContext *context, int desktop);
DTK_PUBLIC void gdk_app_launch_context_set_timestamp(GdkAppLaunchContext *context, guint32 timestamp);
DTK_PUBLIC void gdk_app_launch_context_set_icon_name(GdkAppLaunchContext *context, const char *icon_name);
G_END_DECLS
#endif
