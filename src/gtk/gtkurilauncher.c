/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkUriLauncher minimal implementation. */
#include "gtk-private.h"

#include <gtk/gtkurilauncher.h>

struct _GtkUriLauncher {
	GObject parent_instance;
	char *uri;
};

G_DEFINE_FINAL_TYPE(GtkUriLauncher, gtk_uri_launcher, G_TYPE_OBJECT)

static void gtk_uri_launcher_finalize(GObject *object)
{
	GtkUriLauncher *self = GTK_URI_LAUNCHER(object);
	g_free(self->uri);
	G_OBJECT_CLASS(gtk_uri_launcher_parent_class)->finalize(object);
}

static void gtk_uri_launcher_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	GtkUriLauncher *self = GTK_URI_LAUNCHER(object);
	(void)pspec;
	if (prop_id == 1)
		g_value_set_string(value, self->uri ? self->uri : "");
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_uri_launcher_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkUriLauncher *self = GTK_URI_LAUNCHER(object);
	(void)pspec;
	if (prop_id == 1) {
		g_free(self->uri);
		self->uri = g_value_dup_string(value);
	} else {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
	}
}

static void gtk_uri_launcher_class_init(GtkUriLauncherClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_uri_launcher_finalize;
	G_OBJECT_CLASS(klass)->get_property = gtk_uri_launcher_get_property;
	G_OBJECT_CLASS(klass)->set_property = gtk_uri_launcher_set_property;
	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_string("uri", "URI", "URI", NULL, G_PARAM_READWRITE));
}

static void gtk_uri_launcher_init(GtkUriLauncher *self)
{
	self->uri = NULL;
}

GtkUriLauncher *gtk_uri_launcher_new(const char *uri)
{
	return g_object_new(GTK_TYPE_URI_LAUNCHER, "uri", uri, NULL);
}

const char *gtk_uri_launcher_get_uri(GtkUriLauncher *self)
{
	g_return_val_if_fail(GTK_IS_URI_LAUNCHER(self), NULL);
	return self->uri;
}

void gtk_uri_launcher_set_uri(GtkUriLauncher *self, const char *uri)
{
	g_return_if_fail(GTK_IS_URI_LAUNCHER(self));
	g_free(self->uri);
	self->uri = g_strdup(uri);
}

gboolean gtk_uri_launcher_can_launch(GtkUriLauncher *self, GtkWindow *parent)
{
	(void)self;
	(void)parent;
	return FALSE;
}

void gtk_uri_launcher_launch(GtkUriLauncher *self, GtkWindow *parent, GCancellable *cancellable,
			     GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(GTK_IS_URI_LAUNCHER(self));
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_return_boolean(task, FALSE);
	g_object_unref(task);
	(void)parent;
}

gboolean gtk_uri_launcher_launch_finish(GtkUriLauncher *self, GAsyncResult *result,
					GError **error)
{
	(void)self;
	(void)result;
	if (error)
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			    "URI launching is not supported");
	return FALSE;
}

gboolean gtk_show_uri(GtkWindow *parent, const char *uri, guint32 timestamp)
{
	(void)parent;
	(void)uri;
	(void)timestamp;
	return FALSE;
}
