/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "gdk-private.h"
#include <gdk/gdkapplaunchcontext.h>
struct _GdkAppLaunchContext { GAppLaunchContext parent_instance; };
G_DEFINE_TYPE(GdkAppLaunchContext, gdk_app_launch_context, G_TYPE_APP_LAUNCH_CONTEXT)
static void gdk_app_launch_context_class_init(GdkAppLaunchContextClass *klass) { (void)klass; }
static void gdk_app_launch_context_init(GdkAppLaunchContext *self) { (void)self; }
GdkAppLaunchContext *gdk_display_get_app_launch_context(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	return g_object_new(GDK_TYPE_APP_LAUNCH_CONTEXT, NULL);
}
GdkDisplay *gdk_app_launch_context_get_display(GdkAppLaunchContext *context) { (void)context; return NULL; }
void gdk_app_launch_context_set_desktop(GdkAppLaunchContext *context, int desktop) { (void)context; (void)desktop; }
void gdk_app_launch_context_set_timestamp(GdkAppLaunchContext *context, guint32 timestamp) { (void)context; (void)timestamp; }
void gdk_app_launch_context_set_icon_name(GdkAppLaunchContext *context, const char *icon_name) { (void)context; (void)icon_name; }
