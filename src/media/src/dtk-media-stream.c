/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — DtkMediaStream: unified decoder, metadata and cover access.
 */
#include "dtk-media-private.h"

#include <string.h>

enum {
	PROP_0,
	PROP_URI,
	PROP_PATH,
	PROP_FORMAT,
	PROP_DURATION_US,
	PROP_POSITION_US,
	PROP_SAMPLE_RATE,
	PROP_CHANNELS,
	PROP_BITRATE_KBPS,
	PROP_SEEKABLE,
	PROP_OUTPUT_FORMAT,
	PROP_METADATA,
	PROP_COVER_MIME,
	PROP_CLOSED,
	N_PROPS
};

static GParamSpec *properties[N_PROPS];

struct _DtkMediaStream {
	GObject parent_instance;
};

typedef struct {
	gchar *uri;
	gchar *path;
	gchar *format;
	guint sample_rate;
	guint channels;
	guint bitrate_kbps;
	gint64 duration_us;
	gint64 total_frames;
	gint64 position_frames;
	gboolean seekable;
	gboolean closed;
	gboolean eof;
	gboolean error_state;
	DtkMediaSampleFormat output_format;
	DtkMediaDecoder *decoder;
	GBytes *bytes;
	GHashTable *metadata;
	GPtrArray *covers;
} DtkMediaStreamPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(DtkMediaStream, dtk_media_stream, G_TYPE_OBJECT)

static gint64 frames_to_us(gint64 frames, guint rate)
{
	if (rate == 0 || frames <= 0)
		return 0;
	gint64 sec = frames / rate;
	gint64 rem = frames % rate;
	return sec * G_GINT64_CONSTANT(1000000) + rem * G_GINT64_CONSTANT(1000000) / rate;
}

static const gchar *extension_hint(const gchar *path)
{
	if (!path)
		return NULL;
	const gchar *slash = strrchr(path, '/');
	const gchar *base = slash ? slash + 1 : path;
	const gchar *dot = strrchr(base, '.');
	if (!dot || dot[1] == '\0')
		return NULL;
	if (g_ascii_strcasecmp(dot + 1, "mp3") == 0)
		return DTK_MEDIA_FORMAT_MP3;
	if (g_ascii_strcasecmp(dot + 1, "flac") == 0)
		return DTK_MEDIA_FORMAT_FLAC;
	if (g_ascii_strcasecmp(dot + 1, "wav") == 0 ||
	    g_ascii_strcasecmp(dot + 1, "wave") == 0)
		return DTK_MEDIA_FORMAT_WAV;
	if (g_ascii_strcasecmp(dot + 1, "ogg") == 0 ||
	    g_ascii_strcasecmp(dot + 1, "oga") == 0)
		return DTK_MEDIA_FORMAT_OGG;
	return NULL;
}

static gboolean stream_setup(DtkMediaStream *self, GBytes *bytes,
                             const gchar *uri, const gchar *path,
                             const gchar *hint_format, GError **error)
{
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	priv->uri = g_strdup(uri);
	priv->path = g_strdup(path);
	const gchar *hint = hint_format ? hint_format : extension_hint(path);
	DtkMediaDecoder *dec = dtk_media_decoder_open(bytes, hint, error);
	if (!dec)
		return FALSE;
	priv->decoder = dec;
	priv->bytes = g_bytes_ref(bytes);
	priv->format = g_strdup(dec->format);
	priv->sample_rate = dec->sample_rate;
	priv->channels = dec->channels;
	priv->bitrate_kbps = dec->bitrate_kbps;
	priv->total_frames = dec->total_frames;
	priv->position_frames = 0;
	priv->duration_us = frames_to_us(dec->total_frames, dec->sample_rate);
	priv->seekable = TRUE;
	priv->output_format = DTK_MEDIA_SAMPLE_FORMAT_F32;

	priv->metadata = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	priv->covers = g_ptr_array_new_with_free_func(dtk_media_cover_free);

	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	if (strcmp(dec->format, DTK_MEDIA_FORMAT_MP3) == 0) {
		dtk_media_id3v2_parse(data, size, priv->metadata, priv->covers);
		dtk_media_id3v1_parse(data, size, priv->metadata);
	} else if (strcmp(dec->format, DTK_MEDIA_FORMAT_FLAC) == 0) {
		dtk_media_flac_parse_metadata(data, size, priv->metadata, priv->covers);
	} else if (strcmp(dec->format, DTK_MEDIA_FORMAT_WAV) == 0) {
		dtk_media_wav_info_parse(data, size, priv->metadata, priv->covers);
	} else if (strcmp(dec->format, DTK_MEDIA_FORMAT_OGG) == 0) {
		dtk_media_ogg_parse_metadata(bytes, priv->metadata, priv->covers);
	}
	return TRUE;
}

static DtkMediaStream *stream_new_from_bytes(GBytes *bytes, const gchar *uri,
                                             const gchar *path,
                                             const gchar *hint_format,
                                             GError **error)
{
	DtkMediaStream *self = g_object_new(DTK_MEDIA_TYPE_STREAM, NULL);
	if (!stream_setup(self, bytes, uri, path, hint_format, error)) {
		g_object_unref(self);
		return NULL;
	}
	return self;
}

/**
 * dtk_media_stream_new_for_path:
 * @path: (type filename): path to a local media file
 * @error: (nullable): return location for a #GError
 *
 * Opens a media stream for a local file. The file is buffered into memory,
 * sniffed and decoded. Supported formats are MP3, FLAC, WAV and Ogg Vorbis.
 *
 * Returns: (transfer full) (nullable): a new #DtkMediaStream, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaStream *dtk_media_stream_new_for_path(const gchar *path, GError **error)
{
	if (!path || !*path) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Path must not be empty");
		return NULL;
	}
	GFile *file = g_file_new_for_path(path);
	DtkMediaStream *stream = dtk_media_stream_new_for_file(file, error);
	g_object_unref(file);
	return stream;
}

/**
 * dtk_media_stream_new_for_file:
 * @file: a #GFile
 * @error: (nullable): return location for a #GError
 *
 * Opens a media stream for @file, which must be a readable local file.
 *
 * Returns: (transfer full) (nullable): a new #DtkMediaStream, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaStream *dtk_media_stream_new_for_file(GFile *file, GError **error)
{
	if (!G_IS_FILE(file)) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Not a GFile");
		return NULL;
	}
	gchar *path = g_file_get_path(file);
	gchar *uri = g_file_get_uri(file);
	gchar *contents = NULL;
	gsize len = 0;
	GError *io_error = NULL;
	if (!g_file_load_contents(file, NULL, &contents, &len, NULL, &io_error)) {
		gint code = DTK_MEDIA_ERROR_IO;
		if (io_error &&
		    g_error_matches(io_error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
			code = DTK_MEDIA_ERROR_NOT_FOUND;
		g_set_error(error, DTK_MEDIA_ERROR, code,
		            "Failed to read media file: %s",
		            io_error ? io_error->message : "unknown error");
		if (io_error)
			g_error_free(io_error);
		g_free(path);
		g_free(uri);
		return NULL;
	}
	GBytes *bytes = g_bytes_new_take(contents, len);
	DtkMediaStream *stream = stream_new_from_bytes(bytes, uri, path, NULL, error);
	g_bytes_unref(bytes);
	g_free(path);
	g_free(uri);
	return stream;
}

/**
 * dtk_media_stream_new_for_gio_stream:
 * @stream: a #GInputStream to read completely
 * @hint_format: (nullable): optional format hint ("mp3", "flac", "wav", "ogg")
 * @error: (nullable): return location for a #GError
 *
 * Reads all remaining data from @stream into memory and opens a media stream.
 * The input is consumed and closed only by the caller; the stream object takes
 * an internal copy of the bytes. Because the data is buffered, the resulting
 * stream is seekable even if @stream is not.
 *
 * Returns: (transfer full) (nullable): a new #DtkMediaStream, or %NULL on error
 *
 * Since: 0.1
 */
DtkMediaStream *dtk_media_stream_new_for_gio_stream(GInputStream *stream,
                                                    const gchar *hint_format,
                                                    GError **error)
{
	if (!G_IS_INPUT_STREAM(stream)) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Not a GInputStream");
		return NULL;
	}
	GByteArray *array = g_byte_array_new();
	guint8 buffer[65536];
	for (;;) {
		GError *io_error = NULL;
		gssize n = g_input_stream_read(stream, buffer, sizeof(buffer), NULL, &io_error);
		if (n < 0) {
			g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
			            "Failed to read media stream: %s",
			            io_error ? io_error->message : "unknown error");
			if (io_error)
				g_error_free(io_error);
			g_byte_array_unref(array);
			return NULL;
		}
		if (n == 0)
			break;
		if ((guint64)array->len + (guint64)n > G_MAXUINT32) {
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
			                    "Media stream is too large");
			g_byte_array_unref(array);
			return NULL;
		}
		g_byte_array_append(array, buffer, (guint)n);
	}
	guint len = array->len;
	guint8 *data = g_byte_array_free(array, FALSE);
	GBytes *bytes = g_bytes_new_take(data, len);
	DtkMediaStream *self = stream_new_from_bytes(bytes, NULL, NULL, hint_format, error);
	g_bytes_unref(bytes);
	return self;
}

/**
 * dtk_media_stream_read_frames:
 * @self: a #DtkMediaStream
 * @buffer: (array) (element-type guint8): destination buffer
 * @max_frames: maximum number of PCM frames to decode
 * @error: (nullable): return location for a #GError
 *
 * Decodes up to @max_frames frames into @buffer in the stream's current
 * output format (see dtk_media_stream_set_output_format()), interleaved by
 * channel and in host byte order. @buffer must have room for
 * @max_frames * channels * bytes_per_sample bytes.
 *
 * Returns: number of frames decoded, 0 at end of stream, or -1 on error
 *
 * Since: 0.1
 */
gssize dtk_media_stream_read_frames(DtkMediaStream *self,
                                    gpointer buffer,
                                    guint max_frames,
                                    GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), -1);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	if (priv->closed || !priv->decoder) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "Stream is closed");
		return -1;
	}
	if (priv->error_state) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Stream is in a decoding error state");
		return -1;
	}
	if (max_frames == 0)
		return 0;
	if (!buffer) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Buffer must not be NULL");
		return -1;
	}

	gssize produced = 0;
	if (priv->output_format == DTK_MEDIA_SAMPLE_FORMAT_F32) {
		produced = dtk_media_decoder_read_frames(priv->decoder, buffer,
		                                         max_frames, error);
		if (produced < 0) {
			priv->error_state = TRUE;
			return -1;
		}
	} else {
		guint chunk_cap = MIN(max_frames, 2048u);
		gfloat *tmp = g_new(gfloat, (gsize)chunk_cap * priv->channels);
		guint total = 0;
		while (total < max_frames) {
			guint want = MIN(chunk_cap, max_frames - total);
			gssize got = dtk_media_decoder_read_frames(priv->decoder, tmp, want, error);
			if (got < 0) {
				priv->error_state = TRUE;
				g_free(tmp);
				return -1;
			}
			if (got == 0)
				break;
			dtk_media_samples_f32_to_s16(tmp,
			                             (gint16 *)buffer + (gsize)total * priv->channels,
			                             (gsize)got * priv->channels);
			total += (guint)got;
			if ((guint)got < want)
				break;
		}
		g_free(tmp);
		produced = (gssize)total;
	}
	if (produced == 0) {
		priv->eof = TRUE;
	} else {
		priv->position_frames += produced;
		priv->eof = FALSE;
	}
	return produced;
}

/**
 * dtk_media_stream_read:
 * @self: a #DtkMediaStream
 * @buffer: (array): destination buffer
 * @max_bytes: maximum number of bytes to write to @buffer
 * @error: (nullable): return location for a #GError
 *
 * Byte-oriented convenience wrapper around dtk_media_stream_read_frames().
 * Only whole frames are decoded; @max_bytes is rounded down to a frame
 * boundary. Returns the number of bytes actually written.
 *
 * Returns: number of bytes written, 0 at end of stream, or -1 on error
 *
 * Since: 0.1
 */
gssize dtk_media_stream_read(DtkMediaStream *self,
                             gpointer buffer,
                             gsize max_bytes,
                             GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), -1);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	guint bytes_per_sample = dtk_media_sample_format_get_bytes_per_sample(priv->output_format);
	gsize frame_size = (gsize)priv->channels * bytes_per_sample;
	if (frame_size == 0)
		return 0;
	gsize frames = max_bytes / frame_size;
	if (frames > G_MAXUINT)
		frames = G_MAXUINT;
	gssize got = dtk_media_stream_read_frames(self, buffer, (guint)frames, error);
	if (got <= 0)
		return got;
	return got * (gssize)frame_size;
}

/**
 * dtk_media_stream_seek:
 * @self: a #DtkMediaStream
 * @position_us: target position in microseconds
 * @error: (nullable): return location for a #GError
 *
 * Seeks to @position_us from the start of the stream. Positions outside the
 * stream are clamped to [0, duration]. The next read starts at the requested
 * position (adjusted to the nearest decodable frame/sample).
 *
 * Returns: %TRUE on success
 *
 * Since: 0.1
 */
gboolean dtk_media_stream_seek(DtkMediaStream *self,
                               gint64 position_us,
                               GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), FALSE);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	if (priv->closed || !priv->decoder) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "Stream is closed");
		return FALSE;
	}
	if (!priv->seekable) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_NOT_SEEKABLE,
		                    "Stream is not seekable");
		return FALSE;
	}
	if (position_us < 0)
		position_us = 0;
	if (priv->duration_us > 0 && position_us > priv->duration_us)
		position_us = priv->duration_us;
	gint64 sec = position_us / G_GINT64_CONSTANT(1000000);
	gint64 rem = position_us % G_GINT64_CONSTANT(1000000);
	gint64 frame = sec * priv->sample_rate +
	               rem * priv->sample_rate / G_GINT64_CONSTANT(1000000);
	if (frame < 0)
		frame = 0;
	if (priv->total_frames >= 0) {
		if (priv->duration_us > 0 && position_us >= priv->duration_us)
			frame = priv->total_frames;
		if (frame > priv->total_frames)
			frame = priv->total_frames;
	}

	if (!dtk_media_decoder_seek_frame(priv->decoder, frame, error))
		return FALSE;
	priv->position_frames = frame;
	priv->eof = (priv->total_frames >= 0 && frame >= priv->total_frames);
	priv->error_state = FALSE;
	g_object_notify_by_pspec(G_OBJECT(self), properties[PROP_POSITION_US]);
	return TRUE;
}

/**
 * dtk_media_stream_close:
 * @self: a #DtkMediaStream
 *
 * Closes the decoder and releases buffered source data. Metadata, cover art
 * and stream properties remain accessible after closing. Calling close more
 * than once is harmless.
 *
 * Since: 0.1
 */
static void stream_release(DtkMediaStreamPrivate *priv)
{
	if (priv->closed)
		return;
	priv->closed = TRUE;
	if (priv->decoder) {
		dtk_media_decoder_free(priv->decoder);
		priv->decoder = NULL;
	}
	if (priv->bytes) {
		g_bytes_unref(priv->bytes);
		priv->bytes = NULL;
	}
}

void dtk_media_stream_close(DtkMediaStream *self)
{
	g_return_if_fail(DTK_MEDIA_IS_STREAM(self));
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	if (priv->closed)
		return;
	stream_release(priv);
	g_object_notify_by_pspec(G_OBJECT(self), properties[PROP_CLOSED]);
}

/**
 * dtk_media_stream_is_closed:
 * @self: a #DtkMediaStream
 *
 * Returns: %TRUE if the decoder has been closed
 *
 * Since: 0.1
 */
gboolean dtk_media_stream_is_closed(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), TRUE);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->closed;
}

/**
 * dtk_media_stream_eof:
 * @self: a #DtkMediaStream
 *
 * Returns: %TRUE if the last read reached end of stream
 *
 * Since: 0.1
 */
gboolean dtk_media_stream_eof(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), TRUE);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->eof;
}

/**
 * dtk_media_stream_get_position_us:
 * @self: a #DtkMediaStream
 *
 * Returns: current playback position in microseconds
 *
 * Since: 0.1
 */
gint64 dtk_media_stream_get_position_us(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), 0);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return frames_to_us(priv->position_frames, priv->sample_rate);
}

/**
 * dtk_media_stream_get_duration_us:
 * @self: a #DtkMediaStream
 *
 * Returns: total duration in microseconds, or 0 if unknown
 *
 * Since: 0.1
 */
gint64 dtk_media_stream_get_duration_us(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), 0);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->duration_us;
}

/**
 * dtk_media_stream_get_sample_rate:
 * @self: a #DtkMediaStream
 *
 * Returns: native sample rate in Hz
 *
 * Since: 0.1
 */
guint dtk_media_stream_get_sample_rate(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), 0);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->sample_rate;
}

/**
 * dtk_media_stream_get_channels:
 * @self: a #DtkMediaStream
 *
 * Returns: native channel count
 *
 * Since: 0.1
 */
guint dtk_media_stream_get_channels(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), 0);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->channels;
}

/**
 * dtk_media_stream_get_bitrate_kbps:
 * @self: a #DtkMediaStream
 *
 * Returns: average/nominal bitrate in kbps, or 0 if unknown
 *
 * Since: 0.1
 */
guint dtk_media_stream_get_bitrate_kbps(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), 0);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->bitrate_kbps;
}

/**
 * dtk_media_stream_is_seekable:
 * @self: a #DtkMediaStream
 *
 * Returns: %TRUE if the stream supports seeking
 *
 * Since: 0.1
 */
gboolean dtk_media_stream_is_seekable(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), FALSE);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->seekable;
}

/**
 * dtk_media_stream_get_format:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none): container format identifier ("mp3", "flac", "wav", "ogg")
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_format(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), NULL);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->format;
}

/**
 * dtk_media_stream_get_uri:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none) (nullable): URI of the source, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_uri(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), NULL);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->uri;
}

/**
 * dtk_media_stream_get_path:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none) (nullable): local file path of the source, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_path(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), NULL);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->path;
}

/**
 * dtk_media_stream_get_output_format:
 * @self: a #DtkMediaStream
 *
 * Returns: current PCM output format
 *
 * Since: 0.1
 */
DtkMediaSampleFormat dtk_media_stream_get_output_format(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), DTK_MEDIA_SAMPLE_FORMAT_F32);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->output_format;
}

/**
 * dtk_media_stream_set_output_format:
 * @self: a #DtkMediaStream
 * @format: desired PCM output format
 *
 * Selects the PCM format returned by dtk_media_stream_read_frames(). F32 is
 * the default. The change takes effect on the next read.
 *
 * Since: 0.1
 */
void dtk_media_stream_set_output_format(DtkMediaStream *self,
                                        DtkMediaSampleFormat format)
{
	g_return_if_fail(DTK_MEDIA_IS_STREAM(self));
	if (format != DTK_MEDIA_SAMPLE_FORMAT_S16 && format != DTK_MEDIA_SAMPLE_FORMAT_F32)
		return;
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	if (priv->output_format == format)
		return;
	priv->output_format = format;
	g_object_notify_by_pspec(G_OBJECT(self), properties[PROP_OUTPUT_FORMAT]);
}

/**
 * dtk_media_stream_get_metadata:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none): a #GHashTable mapping tag keys to UTF-8 values;
 *   the table and values are owned by @self
 *
 * Since: 0.1
 */
GHashTable *dtk_media_stream_get_metadata(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), NULL);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->metadata;
}

/**
 * dtk_media_stream_get_metadata_value:
 * @self: a #DtkMediaStream
 * @key: metadata key such as #DTK_MEDIA_TAG_TITLE
 *
 * Looks up one metadata tag. Returns %NULL if the tag is absent.
 *
 * Returns: (transfer none) (nullable): UTF-8 tag value
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_metadata_value(DtkMediaStream *self, const gchar *key)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), NULL);
	if (!key)
		return NULL;
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return g_hash_table_lookup(priv->metadata, key);
}

/**
 * dtk_media_stream_get_title:
 * @self: a #DtkMediaStream
 *
 * Convenience accessor for the "title" metadata tag.
 *
 * Returns: (transfer none) (nullable): title, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_title(DtkMediaStream *self)
{
	return dtk_media_stream_get_metadata_value(self, DTK_MEDIA_TAG_TITLE);
}

/**
 * dtk_media_stream_get_artist:
 * @self: a #DtkMediaStream
 *
 * Convenience accessor for the "artist" metadata tag.
 *
 * Returns: (transfer none) (nullable): artist, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_artist(DtkMediaStream *self)
{
	return dtk_media_stream_get_metadata_value(self, DTK_MEDIA_TAG_ARTIST);
}

/**
 * dtk_media_stream_get_album:
 * @self: a #DtkMediaStream
 *
 * Convenience accessor for the "album" metadata tag.
 *
 * Returns: (transfer none) (nullable): album, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_media_stream_get_album(DtkMediaStream *self)
{
	return dtk_media_stream_get_metadata_value(self, DTK_MEDIA_TAG_ALBUM);
}

/**
 * dtk_media_stream_get_cover_count:
 * @self: a #DtkMediaStream
 *
 * Returns the number of embedded cover art images found in the metadata
 * (ID3 APIC/PIC frames, FLAC PICTURE blocks, Ogg METADATA_BLOCK_PICTURE).
 *
 * Returns: number of embedded pictures
 *
 * Since: 0.1
 */
guint dtk_media_stream_get_cover_count(DtkMediaStream *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), 0);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	return priv->covers ? priv->covers->len : 0;
}

/**
 * dtk_media_stream_get_cover:
 * @self: a #DtkMediaStream
 * @mime_type: (out) (optional) (transfer none): location for the image MIME type
 *
 * Returns the primary embedded cover image bytes. Cover data is returned as
 * stored in the file; decoding it to pixels belongs to the image toolkit.
 *
 * Returns: (transfer full) (nullable): cover image bytes, or %NULL
 *
 * Since: 0.1
 */
GBytes *dtk_media_stream_get_cover(DtkMediaStream *self, const gchar **mime_type)
{
	return dtk_media_stream_get_cover_at(self, 0, mime_type, NULL, NULL);
}

/**
 * dtk_media_stream_get_cover_at:
 * @self: a #DtkMediaStream
 * @index: zero-based picture index
 * @mime_type: (out) (optional) (transfer none): location for the image MIME type
 * @description: (out) (optional) (transfer none): location for the picture description
 * @picture_type: (out) (optional): location for the ID3/FLAC picture type
 *
 * Returns one embedded cover image by index. Picture types follow the
 * ID3v2/FLAC convention (3 = front cover, 4 = back cover, 0 = other).
 *
 * Returns: (transfer full) (nullable): cover image bytes, or %NULL
 *
 * Since: 0.1
 */
GBytes *dtk_media_stream_get_cover_at(DtkMediaStream *self,
                                      guint index,
                                      const gchar **mime_type,
                                      const gchar **description,
                                      gint *picture_type)
{
	g_return_val_if_fail(DTK_MEDIA_IS_STREAM(self), NULL);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	if (!priv->covers || index >= priv->covers->len)
		return NULL;
	DtkMediaCover *cover = g_ptr_array_index(priv->covers, index);
	if (mime_type)
		*mime_type = cover->mime_type;
	if (description)
		*description = cover->description;
	if (picture_type)
		*picture_type = cover->picture_type;
	return g_bytes_ref(cover->data);
}

static void dtk_media_stream_set_property(GObject *object, guint prop_id,
                                          const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DtkMediaStream *self = DTK_MEDIA_STREAM(object);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	switch (prop_id) {
	case PROP_OUTPUT_FORMAT: {
		gint v = g_value_get_int(value);
		if (v == DTK_MEDIA_SAMPLE_FORMAT_S16 || v == DTK_MEDIA_SAMPLE_FORMAT_F32)
			priv->output_format = (DtkMediaSampleFormat)v;
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_media_stream_get_property(GObject *object, guint prop_id,
                                          GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DtkMediaStream *self = DTK_MEDIA_STREAM(object);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	switch (prop_id) {
	case PROP_URI:
		g_value_set_string(value, priv->uri);
		break;
	case PROP_PATH:
		g_value_set_string(value, priv->path);
		break;
	case PROP_FORMAT:
		g_value_set_string(value, priv->format);
		break;
	case PROP_DURATION_US:
		g_value_set_int64(value, priv->duration_us);
		break;
	case PROP_POSITION_US:
		g_value_set_int64(value, frames_to_us(priv->position_frames, priv->sample_rate));
		break;
	case PROP_SAMPLE_RATE:
		g_value_set_uint(value, priv->sample_rate);
		break;
	case PROP_CHANNELS:
		g_value_set_uint(value, priv->channels);
		break;
	case PROP_BITRATE_KBPS:
		g_value_set_uint(value, priv->bitrate_kbps);
		break;
	case PROP_SEEKABLE:
		g_value_set_boolean(value, priv->seekable);
		break;
	case PROP_OUTPUT_FORMAT:
		g_value_set_int(value, (gint)priv->output_format);
		break;
	case PROP_METADATA:
		g_value_set_pointer(value, priv->metadata);
		break;
	case PROP_COVER_MIME:
		g_value_set_string(value,
		                   (priv->covers && priv->covers->len > 0)
		                       ? ((DtkMediaCover *)g_ptr_array_index(priv->covers, 0))->mime_type
		                       : NULL);
		break;
	case PROP_CLOSED:
		g_value_set_boolean(value, priv->closed);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_media_stream_finalize(GObject *object)
{
	DtkMediaStream *self = DTK_MEDIA_STREAM(object);
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	if (!priv->closed)
		stream_release(priv);
	g_free(priv->uri);
	g_free(priv->path);
	g_free(priv->format);
	if (priv->metadata)
		g_hash_table_destroy(priv->metadata);
	if (priv->covers)
		g_ptr_array_unref(priv->covers);
	G_OBJECT_CLASS(dtk_media_stream_parent_class)->finalize(object);
}

static void dtk_media_stream_class_init(DtkMediaStreamClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = dtk_media_stream_set_property;
	object_class->get_property = dtk_media_stream_get_property;
	object_class->finalize = dtk_media_stream_finalize;

	properties[PROP_URI] = g_param_spec_string("uri", "URI", "Source URI",
	                                           NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_PATH] = g_param_spec_string("path", "Path", "Local file path",
	                                            NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_FORMAT] = g_param_spec_string("format", "Format", "Container format",
	                                              NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_DURATION_US] = g_param_spec_int64("duration-us", "Duration (us)",
	                                                  "Duration in microseconds",
	                                                  0, G_MAXINT64, 0,
	                                                  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_POSITION_US] = g_param_spec_int64("position-us", "Position (us)",
	                                                  "Current position in microseconds",
	                                                  0, G_MAXINT64, 0,
	                                                  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_SAMPLE_RATE] = g_param_spec_uint("sample-rate", "Sample rate",
	                                                 "Native sample rate in Hz",
	                                                 0, G_MAXUINT, 0,
	                                                 G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_CHANNELS] = g_param_spec_uint("channels", "Channels",
	                                              "Native channel count",
	                                              0, G_MAXUINT, 0,
	                                              G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_BITRATE_KBPS] = g_param_spec_uint("bitrate-kbps", "Bitrate (kbps)",
	                                                  "Average bitrate in kbps",
	                                                  0, G_MAXUINT, 0,
	                                                  G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_SEEKABLE] = g_param_spec_boolean("seekable", "Seekable",
	                                                 "Whether seeking is supported",
	                                                 TRUE,
	                                                 G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_OUTPUT_FORMAT] = g_param_spec_int("output-format", "Output format",
	                                                  "PCM output format (0=S16, 1=F32)",
	                                                  0, 1, DTK_MEDIA_SAMPLE_FORMAT_F32,
	                                                  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	properties[PROP_METADATA] = g_param_spec_pointer("metadata", "Metadata",
	                                                 "Metadata hash table (borrowed)",
	                                                 G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_COVER_MIME] = g_param_spec_string("cover-mime", "Cover MIME",
	                                                   "MIME type of the primary cover image",
	                                                   NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	properties[PROP_CLOSED] = g_param_spec_boolean("closed", "Closed",
	                                                "Whether the stream is closed",
	                                                FALSE,
	                                                G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	for (guint i = 1; i < N_PROPS; i++)
		g_object_class_install_property(object_class, i, properties[i]);
}

static void dtk_media_stream_init(DtkMediaStream *self)
{
	DtkMediaStreamPrivate *priv = dtk_media_stream_get_instance_private(self);
	priv->output_format = DTK_MEDIA_SAMPLE_FORMAT_F32;
	priv->seekable = TRUE;
}
