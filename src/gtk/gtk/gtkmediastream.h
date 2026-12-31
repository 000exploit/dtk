/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkMediaStream subset (state only; no audio/video backend). */
#ifndef __GTK_MEDIA_STREAM_H__
#define __GTK_MEDIA_STREAM_H__

#include <gtk/gtktypes.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_MEDIA_STREAM (gtk_media_stream_get_type())
DTK_PUBLIC GType gtk_media_stream_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkMediaStream, gtk_media_stream, GTK, MEDIA_STREAM, GObject)

struct _GtkMediaStreamClass {
	GObjectClass parent_class;
	gpointer padding[8];
};

DTK_PUBLIC gboolean gtk_media_stream_is_prepared(GtkMediaStream *self);
DTK_PUBLIC gboolean gtk_media_stream_has_audio(GtkMediaStream *self);
DTK_PUBLIC gboolean gtk_media_stream_has_video(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_play(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_pause(GtkMediaStream *self);
DTK_PUBLIC gboolean gtk_media_stream_get_playing(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_set_playing(GtkMediaStream *self, gboolean playing);
DTK_PUBLIC gboolean gtk_media_stream_get_ended(GtkMediaStream *self);
DTK_PUBLIC gint64 gtk_media_stream_get_timestamp(GtkMediaStream *self);
DTK_PUBLIC gint64 gtk_media_stream_get_duration(GtkMediaStream *self);
DTK_PUBLIC gboolean gtk_media_stream_is_seekable(GtkMediaStream *self);
DTK_PUBLIC gboolean gtk_media_stream_is_seeking(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_seek(GtkMediaStream *self, gint64 timestamp);
DTK_PUBLIC gboolean gtk_media_stream_get_loop(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_set_loop(GtkMediaStream *self, gboolean loop);
DTK_PUBLIC gboolean gtk_media_stream_get_muted(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_set_muted(GtkMediaStream *self, gboolean muted);
DTK_PUBLIC double gtk_media_stream_get_volume(GtkMediaStream *self);
DTK_PUBLIC void gtk_media_stream_set_volume(GtkMediaStream *self, double volume);

G_END_DECLS

#endif /* __GTK_MEDIA_STREAM_H__ */
