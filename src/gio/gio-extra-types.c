/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "gio-private.h"
#include <gio/gio.h>
#ifndef DTK_GIO_SYSTEM_CORE
G_DEFINE_TYPE(GMountOperation, g_mount_operation, G_TYPE_OBJECT)
static void g_mount_operation_class_init(GMountOperationClass *klass) { (void)klass; }
static void g_mount_operation_init(GMountOperation *self) { (void)self; }
GMountOperation *g_mount_operation_new(void)
{
	return g_object_new(G_TYPE_MOUNT_OPERATION, NULL);
}
G_DEFINE_TYPE(GAppLaunchContext, g_app_launch_context, G_TYPE_OBJECT)
static void g_app_launch_context_class_init(GAppLaunchContextClass *klass) { (void)klass; }
static void g_app_launch_context_init(GAppLaunchContext *self) { (void)self; }
GAppLaunchContext *g_app_launch_context_new(void)
{
	return g_object_new(G_TYPE_APP_LAUNCH_CONTEXT, NULL);
}
#endif
