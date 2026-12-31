/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkUriLauncher compatibility (URI launch is a no-op without a desktop portal). */
#ifndef __GTK_URI_LAUNCHER_H__
#define __GTK_URI_LAUNCHER_H__

#include <gtk/gtkwindow.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_URI_LAUNCHER (gtk_uri_launcher_get_type())
DTK_PUBLIC GType gtk_uri_launcher_get_type(void);
G_DECLARE_FINAL_TYPE(GtkUriLauncher, gtk_uri_launcher, GTK, URI_LAUNCHER, GObject)

DTK_PUBLIC GtkUriLauncher *gtk_uri_launcher_new(const char *uri);
DTK_PUBLIC const char *gtk_uri_launcher_get_uri(GtkUriLauncher *self);
DTK_PUBLIC void gtk_uri_launcher_set_uri(GtkUriLauncher *self, const char *uri);
DTK_PUBLIC gboolean gtk_uri_launcher_can_launch(GtkUriLauncher *self, GtkWindow *parent);
DTK_PUBLIC void gtk_uri_launcher_launch(GtkUriLauncher *self, GtkWindow *parent,
					GCancellable *cancellable,
					GAsyncReadyCallback callback, gpointer user_data);
DTK_PUBLIC gboolean gtk_uri_launcher_launch_finish(GtkUriLauncher *self, GAsyncResult *result,
						   GError **error);
DTK_PUBLIC gboolean gtk_show_uri(GtkWindow *parent, const char *uri, guint32 timestamp);

G_END_DECLS

#endif /* __GTK_URI_LAUNCHER_H__ */
