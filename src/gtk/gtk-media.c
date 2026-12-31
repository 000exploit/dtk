/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal GtkMediaStream / GtkMediaFile state objects. Playback itself is
 * not implemented; streams track their source, loop/playing flags and report
 * prepared so applications can construct and manage them without crashing.
 */
#include "gtk-private.h"
#include <gtk/gtkmediafile.h>

typedef struct {
	gboolean prepared;
	gboolean has_audio;
	gboolean has_video;
	gboolean playing;
	gboolean loop;
	gboolean muted;
	double volume;
	gboolean ended;
} GtkMediaStreamPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkMediaStream, gtk_media_stream, G_TYPE_OBJECT)

static GtkMediaStreamPrivate *stream_priv(GtkMediaStream *self)
{
	return gtk_media_stream_get_instance_private(self);
}

enum {
	MS_PROP_0,
	MS_PROP_PREPARED,
	MS_PROP_HAS_AUDIO,
	MS_PROP_HAS_VIDEO,
	MS_PROP_PLAYING,
	MS_PROP_LOOP,
	MS_PROP_MUTED,
	MS_PROP_VOLUME,
	MS_PROP_ENDED,
	MS_N_PROPS
};

static GParamSpec *ms_props[MS_N_PROPS];

static void gtk_media_stream_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GtkMediaStreamPrivate *priv =
		stream_priv(GTK_MEDIA_STREAM(object));
	switch (prop_id) {
	case MS_PROP_PREPARED: g_value_set_boolean(value, priv->prepared); break;
	case MS_PROP_HAS_AUDIO: g_value_set_boolean(value, priv->has_audio); break;
	case MS_PROP_HAS_VIDEO: g_value_set_boolean(value, priv->has_video); break;
	case MS_PROP_PLAYING: g_value_set_boolean(value, priv->playing); break;
	case MS_PROP_LOOP: g_value_set_boolean(value, priv->loop); break;
	case MS_PROP_MUTED: g_value_set_boolean(value, priv->muted); break;
	case MS_PROP_VOLUME: g_value_set_double(value, priv->volume); break;
	case MS_PROP_ENDED: g_value_set_boolean(value, priv->ended); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void gtk_media_stream_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkMediaStream *self = GTK_MEDIA_STREAM(object);
	switch (prop_id) {
	case MS_PROP_PLAYING: gtk_media_stream_set_playing(self, g_value_get_boolean(value)); break;
	case MS_PROP_LOOP: gtk_media_stream_set_loop(self, g_value_get_boolean(value)); break;
	case MS_PROP_MUTED: gtk_media_stream_set_muted(self, g_value_get_boolean(value)); break;
	case MS_PROP_VOLUME: gtk_media_stream_set_volume(self, g_value_get_double(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void gtk_media_stream_class_init(GtkMediaStreamClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = gtk_media_stream_get_property;
	object_class->set_property = gtk_media_stream_set_property;
	ms_props[MS_PROP_PREPARED] = g_param_spec_boolean("prepared", NULL, NULL, FALSE,
							  G_PARAM_READABLE);
	ms_props[MS_PROP_HAS_AUDIO] = g_param_spec_boolean("has-audio", NULL, NULL, FALSE,
							   G_PARAM_READABLE);
	ms_props[MS_PROP_HAS_VIDEO] = g_param_spec_boolean("has-video", NULL, NULL, FALSE,
							   G_PARAM_READABLE);
	ms_props[MS_PROP_PLAYING] = g_param_spec_boolean("playing", NULL, NULL, FALSE,
							 G_PARAM_READWRITE);
	ms_props[MS_PROP_LOOP] = g_param_spec_boolean("loop", NULL, NULL, FALSE,
						      G_PARAM_READWRITE);
	ms_props[MS_PROP_MUTED] = g_param_spec_boolean("muted", NULL, NULL, FALSE,
						       G_PARAM_READWRITE);
	ms_props[MS_PROP_VOLUME] = g_param_spec_double("volume", NULL, NULL, 0.0, 1.0, 1.0,
						       G_PARAM_READWRITE);
	ms_props[MS_PROP_ENDED] = g_param_spec_boolean("ended", NULL, NULL, FALSE,
						       G_PARAM_READABLE);
	g_object_class_install_properties(object_class, MS_N_PROPS, ms_props);
}

static void gtk_media_stream_init(GtkMediaStream *self)
{
	GtkMediaStreamPrivate *priv = stream_priv(self);
	priv->volume = 1.0;
}

gboolean gtk_media_stream_is_prepared(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->prepared;
}

gboolean gtk_media_stream_has_audio(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->has_audio;
}

gboolean gtk_media_stream_has_video(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->has_video;
}

void gtk_media_stream_play(GtkMediaStream *self)
{
	gtk_media_stream_set_playing(self, TRUE);
}

void gtk_media_stream_pause(GtkMediaStream *self)
{
	gtk_media_stream_set_playing(self, FALSE);
}

gboolean gtk_media_stream_get_playing(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->playing;
}

void gtk_media_stream_set_playing(GtkMediaStream *self, gboolean playing)
{
	g_return_if_fail(GTK_IS_MEDIA_STREAM(self));
	GtkMediaStreamPrivate *priv = stream_priv(self);
	playing = playing != FALSE;
	if (priv->playing == playing)
		return;
	priv->playing = playing;
	g_object_notify_by_pspec(G_OBJECT(self), ms_props[MS_PROP_PLAYING]);
}

gboolean gtk_media_stream_get_ended(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->ended;
}

gint64 gtk_media_stream_get_timestamp(GtkMediaStream *self)
{
	(void)self;
	return 0;
}

gint64 gtk_media_stream_get_duration(GtkMediaStream *self)
{
	(void)self;
	return 0;
}

gboolean gtk_media_stream_is_seekable(GtkMediaStream *self)
{
	(void)self;
	return FALSE;
}

gboolean gtk_media_stream_is_seeking(GtkMediaStream *self)
{
	(void)self;
	return FALSE;
}

void gtk_media_stream_seek(GtkMediaStream *self, gint64 timestamp)
{
	(void)self;
	(void)timestamp;
}

gboolean gtk_media_stream_get_loop(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->loop;
}

void gtk_media_stream_set_loop(GtkMediaStream *self, gboolean loop)
{
	g_return_if_fail(GTK_IS_MEDIA_STREAM(self));
	GtkMediaStreamPrivate *priv = stream_priv(self);
	loop = loop != FALSE;
	if (priv->loop == loop)
		return;
	priv->loop = loop;
	g_object_notify_by_pspec(G_OBJECT(self), ms_props[MS_PROP_LOOP]);
}

gboolean gtk_media_stream_get_muted(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), FALSE);
	return stream_priv(self)->muted;
}

void gtk_media_stream_set_muted(GtkMediaStream *self, gboolean muted)
{
	g_return_if_fail(GTK_IS_MEDIA_STREAM(self));
	GtkMediaStreamPrivate *priv = stream_priv(self);
	muted = muted != FALSE;
	if (priv->muted == muted)
		return;
	priv->muted = muted;
	g_object_notify_by_pspec(G_OBJECT(self), ms_props[MS_PROP_MUTED]);
}

double gtk_media_stream_get_volume(GtkMediaStream *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_STREAM(self), 1.0);
	return stream_priv(self)->volume;
}

void gtk_media_stream_set_volume(GtkMediaStream *self, double volume)
{
	g_return_if_fail(GTK_IS_MEDIA_STREAM(self));
	GtkMediaStreamPrivate *priv = stream_priv(self);
	volume = CLAMP(volume, 0.0, 1.0);
	if (priv->volume == volume)
		return;
	priv->volume = volume;
	g_object_notify_by_pspec(G_OBJECT(self), ms_props[MS_PROP_VOLUME]);
}

/* ------------------------------------------------------------------ */
/* GtkMediaFile                                                        */
/* ------------------------------------------------------------------ */

struct _GtkMediaFile {
	GtkMediaStream parent_instance;
	GFile *file;
	GInputStream *stream;
	char *resource_path;
};

G_DEFINE_FINAL_TYPE(GtkMediaFile, gtk_media_file, GTK_TYPE_MEDIA_STREAM)

static void gtk_media_file_dispose(GObject *object)
{
	GtkMediaFile *self = GTK_MEDIA_FILE(object);
	g_clear_object(&self->file);
	g_clear_object(&self->stream);
	G_OBJECT_CLASS(gtk_media_file_parent_class)->dispose(object);
}

static void gtk_media_file_finalize(GObject *object)
{
	GtkMediaFile *self = GTK_MEDIA_FILE(object);
	g_clear_pointer(&self->resource_path, g_free);
	G_OBJECT_CLASS(gtk_media_file_parent_class)->finalize(object);
}

static void gtk_media_file_class_init(GtkMediaFileClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = gtk_media_file_dispose;
	object_class->finalize = gtk_media_file_finalize;
}

static void gtk_media_file_init(GtkMediaFile *self)
{
	self->file = NULL;
	self->stream = NULL;
	self->resource_path = NULL;
}

static void media_file_set_source_state(GtkMediaFile *self, gboolean has_source)
{
	GtkMediaStreamPrivate *priv =
		stream_priv(GTK_MEDIA_STREAM(self));
	priv->has_audio = has_source;
	priv->prepared = has_source;
	g_object_notify_by_pspec(G_OBJECT(self), ms_props[MS_PROP_HAS_AUDIO]);
	g_object_notify_by_pspec(G_OBJECT(self), ms_props[MS_PROP_PREPARED]);
}

GtkMediaStream *gtk_media_file_new(void)
{
	return g_object_new(GTK_TYPE_MEDIA_FILE, NULL);
}

GtkMediaStream *gtk_media_file_new_for_filename(const char *filename)
{
	GtkMediaFile *self = g_object_new(GTK_TYPE_MEDIA_FILE, NULL);
	gtk_media_file_set_filename(self, filename);
	return GTK_MEDIA_STREAM(self);
}

GtkMediaStream *gtk_media_file_new_for_resource(const char *resource_path)
{
	GtkMediaFile *self = g_object_new(GTK_TYPE_MEDIA_FILE, NULL);
	gtk_media_file_set_resource(self, resource_path);
	return GTK_MEDIA_STREAM(self);
}

GtkMediaStream *gtk_media_file_new_for_file(GFile *file)
{
	GtkMediaFile *self = g_object_new(GTK_TYPE_MEDIA_FILE, NULL);
	gtk_media_file_set_file(self, file);
	return GTK_MEDIA_STREAM(self);
}

GtkMediaStream *gtk_media_file_new_for_input_stream(GInputStream *stream)
{
	GtkMediaFile *self = g_object_new(GTK_TYPE_MEDIA_FILE, NULL);
	gtk_media_file_set_input_stream(self, stream);
	return GTK_MEDIA_STREAM(self);
}

void gtk_media_file_clear(GtkMediaFile *self)
{
	g_return_if_fail(GTK_IS_MEDIA_FILE(self));
	g_clear_object(&self->file);
	g_clear_object(&self->stream);
	g_clear_pointer(&self->resource_path, g_free);
	media_file_set_source_state(self, FALSE);
}

void gtk_media_file_set_filename(GtkMediaFile *self, const char *filename)
{
	g_return_if_fail(GTK_IS_MEDIA_FILE(self));
	GFile *file = filename ? g_file_new_for_commandline_arg(filename) : NULL;
	gtk_media_file_set_file(self, file);
	if (file)
		g_object_unref(file);
}

void gtk_media_file_set_resource(GtkMediaFile *self, const char *resource_path)
{
	g_return_if_fail(GTK_IS_MEDIA_FILE(self));
	g_clear_object(&self->file);
	g_clear_object(&self->stream);
	g_free(self->resource_path);
	self->resource_path = g_strdup(resource_path);
	media_file_set_source_state(self, resource_path != NULL);
}

void gtk_media_file_set_file(GtkMediaFile *self, GFile *file)
{
	g_return_if_fail(GTK_IS_MEDIA_FILE(self));
	if (self->file == file)
		return;
	g_clear_object(&self->stream);
	g_clear_pointer(&self->resource_path, g_free);
	if (self->file)
		g_object_unref(self->file);
	self->file = file ? g_object_ref(file) : NULL;
	media_file_set_source_state(self, file != NULL);
}

GFile *gtk_media_file_get_file(GtkMediaFile *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_FILE(self), NULL);
	return self->file;
}

void gtk_media_file_set_input_stream(GtkMediaFile *self, GInputStream *stream)
{
	g_return_if_fail(GTK_IS_MEDIA_FILE(self));
	if (self->stream == stream)
		return;
	g_clear_object(&self->file);
	g_clear_pointer(&self->resource_path, g_free);
	if (self->stream)
		g_object_unref(self->stream);
	self->stream = stream ? g_object_ref(stream) : NULL;
	media_file_set_source_state(self, stream != NULL);
}

GInputStream *gtk_media_file_get_input_stream(GtkMediaFile *self)
{
	g_return_val_if_fail(GTK_IS_MEDIA_FILE(self), NULL);
	return self->stream;
}
