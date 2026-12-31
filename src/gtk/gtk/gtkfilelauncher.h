/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFileLauncher (GTK 4.10). */
#ifndef __GTK_FILE_LAUNCHER_H__
#define __GTK_FILE_LAUNCHER_H__
#include <gio/gio.h>
#include <gtk/gtktypes.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GTK_TYPE_FILE_LAUNCHER (gtk_file_launcher_get_type())
DTK_PUBLIC GType gtk_file_launcher_get_type(void);
G_DECLARE_FINAL_TYPE(GtkFileLauncher, gtk_file_launcher, GTK, FILE_LAUNCHER, GObject)
#define GTK_FILE_LAUNCHER(o) (G_TYPE_CHECK_INSTANCE_CAST((o), GTK_TYPE_FILE_LAUNCHER, GtkFileLauncher))
#define GTK_IS_FILE_LAUNCHER(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_FILE_LAUNCHER))
DTK_PUBLIC GtkFileLauncher *gtk_file_launcher_new(GFile *file);
DTK_PUBLIC GFile *gtk_file_launcher_get_file(GtkFileLauncher *self);
DTK_PUBLIC void gtk_file_launcher_set_file(GtkFileLauncher *self, GFile *file);
DTK_PUBLIC void gtk_file_launcher_launch(GtkFileLauncher *self, GtkWindow *parent,
					 GCancellable *cancellable,
					 GAsyncReadyCallback callback, gpointer user_data);
DTK_PUBLIC gboolean gtk_file_launcher_launch_finish(GtkFileLauncher *self, GAsyncResult *result,
						    GError **error);
G_END_DECLS
#endif
