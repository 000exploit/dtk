/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFileDialog — source-compatible subset of GTK 4. */
#ifndef __GTK_FILE_DIALOG_H__
#define __GTK_FILE_DIALOG_H__

#include <gtk/gtkwindow.h>
#include <gtk/gtkfilefilter.h>
#include <gtk/gtkdialogerror.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_FILE_DIALOG:
 *
 * Gets the #GType of #GtkFileDialog.
 *
 * Since: 4.10
 */
#define GTK_TYPE_FILE_DIALOG (gtk_file_dialog_get_type())

DTK_PUBLIC GType gtk_file_dialog_get_type(void);

/**
 * GtkFileDialog:
 *
 * Asynchronous file chooser dialog.
 *
 * Since: 4.10
 */
G_DECLARE_FINAL_TYPE(GtkFileDialog, gtk_file_dialog, GTK, FILE_DIALOG, GObject)

DTK_PUBLIC GtkFileDialog *gtk_file_dialog_new(void);
DTK_PUBLIC const char *gtk_file_dialog_get_title(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_title(GtkFileDialog *self, const char *title);
DTK_PUBLIC gboolean gtk_file_dialog_get_modal(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_modal(GtkFileDialog *self, gboolean modal);
DTK_PUBLIC GListModel *gtk_file_dialog_get_filters(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_filters(GtkFileDialog *self, GListModel *filters);
DTK_PUBLIC GtkFileFilter *gtk_file_dialog_get_default_filter(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_default_filter(GtkFileDialog *self, GtkFileFilter *filter);
DTK_PUBLIC GFile *gtk_file_dialog_get_initial_folder(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_initial_folder(GtkFileDialog *self, GFile *folder);
DTK_PUBLIC const char *gtk_file_dialog_get_initial_name(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_initial_name(GtkFileDialog *self, const char *name);
DTK_PUBLIC GFile *gtk_file_dialog_get_initial_file(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_initial_file(GtkFileDialog *self, GFile *file);
DTK_PUBLIC const char *gtk_file_dialog_get_accept_label(GtkFileDialog *self);
DTK_PUBLIC void gtk_file_dialog_set_accept_label(GtkFileDialog *self, const char *accept_label);
DTK_PUBLIC void gtk_file_dialog_open(GtkFileDialog *self, GtkWindow *parent,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data);
DTK_PUBLIC GFile *gtk_file_dialog_open_finish(GtkFileDialog *self, GAsyncResult *result,
					      GError **error);
DTK_PUBLIC void gtk_file_dialog_select_folder(GtkFileDialog *self, GtkWindow *parent,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data);
DTK_PUBLIC GFile *gtk_file_dialog_select_folder_finish(GtkFileDialog *self,
						       GAsyncResult *result, GError **error);
DTK_PUBLIC void gtk_file_dialog_save(GtkFileDialog *self, GtkWindow *parent,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data);
DTK_PUBLIC GFile *gtk_file_dialog_save_finish(GtkFileDialog *self, GAsyncResult *result,
					      GError **error);
DTK_PUBLIC void gtk_file_dialog_open_multiple(GtkFileDialog *self, GtkWindow *parent,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data);
DTK_PUBLIC GListModel *gtk_file_dialog_open_multiple_finish(GtkFileDialog *self,
							    GAsyncResult *result,
							    GError **error);

G_END_DECLS

#endif /* __GTK_FILE_DIALOG_H__ */
