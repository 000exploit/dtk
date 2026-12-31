/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __GTK_MOUNT_OPERATION_H__
#define __GTK_MOUNT_OPERATION_H__
#include <gtk/gtkwindow.h>
#include <gio/gio.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
DTK_PUBLIC GMountOperation *gtk_mount_operation_new(GtkWindow *parent);
G_END_DECLS
#endif
