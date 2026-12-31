/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMediaFile subset (stores the source file; no media backend). */
#ifndef __GTK_MEDIA_FILE_H__
#define __GTK_MEDIA_FILE_H__

#include <gtk/gtkmediastream.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_MEDIA_FILE (gtk_media_file_get_type())
DTK_PUBLIC GType gtk_media_file_get_type(void);
G_DECLARE_FINAL_TYPE(GtkMediaFile, gtk_media_file, GTK, MEDIA_FILE, GtkMediaStream)

DTK_PUBLIC GtkMediaStream *gtk_media_file_new(void);
DTK_PUBLIC GtkMediaStream *gtk_media_file_new_for_filename(const char *filename);
DTK_PUBLIC GtkMediaStream *gtk_media_file_new_for_resource(const char *resource_path);
DTK_PUBLIC GtkMediaStream *gtk_media_file_new_for_file(GFile *file);
DTK_PUBLIC GtkMediaStream *gtk_media_file_new_for_input_stream(GInputStream *stream);
DTK_PUBLIC void gtk_media_file_clear(GtkMediaFile *self);
DTK_PUBLIC void gtk_media_file_set_filename(GtkMediaFile *self, const char *filename);
DTK_PUBLIC void gtk_media_file_set_resource(GtkMediaFile *self, const char *resource_path);
DTK_PUBLIC void gtk_media_file_set_file(GtkMediaFile *self, GFile *file);
DTK_PUBLIC GFile *gtk_media_file_get_file(GtkMediaFile *self);
DTK_PUBLIC void gtk_media_file_set_input_stream(GtkMediaFile *self, GInputStream *stream);
DTK_PUBLIC GInputStream *gtk_media_file_get_input_stream(GtkMediaFile *self);

G_END_DECLS

#endif /* __GTK_MEDIA_FILE_H__ */
