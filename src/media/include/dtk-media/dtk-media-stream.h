/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — unified seekable audio stream.
 */
#ifndef __DTK_MEDIA_STREAM_H__
#define __DTK_MEDIA_STREAM_H__

#include <dtk-media/dtk-media-types.h>

G_BEGIN_DECLS

/**
 * SECTION:dtk-media-stream
 * @title: DtkMediaStream
 * @short_description: Unified audio decoding stream
 *
 * #DtkMediaStream decodes MP3 (minimp3), FLAC (dr_flac), WAV (dr_wav) and
 * Ogg Vorbis (stb_vorbis) into interleaved PCM with a single API. Container
 * format is sniffed from the content, with the file extension used only as a
 * hint. Metadata (ID3v1/v2, FLAC/Ogg Vorbis comments, WAV INFO) and embedded
 * cover art are extracted independently of decoding.
 *
 * The stream object is not thread-safe; use it from one thread at a time.
 * The source is buffered in memory at open time, so seeking is always
 * available for supported formats. Decoded output keeps the native sample
 * rate and channel count of the file; no resampling is performed.
 */

/**
 * DTK_MEDIA_TYPE_STREAM:
 *
 * Gets the #GType of #DtkMediaStream.
 *
 * Since: 0.1
 */
#define DTK_MEDIA_TYPE_STREAM (dtk_media_stream_get_type())
/**
 * dtk_media_stream_get_type:
 *
 * Returns the #GType identifier for #DtkMediaStream.
 *
 * Returns: the #GType of #DtkMediaStream
 *
 * Since: 0.1
 */
DTK_MEDIA_API GType dtk_media_stream_get_type(void);
/**
 * DtkMediaStream:
 *
 * Unified audio decoding stream.
 *
 * Since: 0.1
 */
G_DECLARE_FINAL_TYPE(DtkMediaStream, dtk_media_stream, DTK_MEDIA, STREAM, GObject)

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
DTK_MEDIA_API DtkMediaStream *dtk_media_stream_new_for_path(const gchar *path, GError **error);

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
DTK_MEDIA_API DtkMediaStream *dtk_media_stream_new_for_file(GFile *file, GError **error);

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
DTK_MEDIA_API DtkMediaStream *dtk_media_stream_new_for_gio_stream(GInputStream *stream,
                                                                 const gchar *hint_format,
                                                                 GError **error);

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
DTK_MEDIA_API gssize dtk_media_stream_read_frames(DtkMediaStream *self,
                                                gpointer buffer,
                                                guint max_frames,
                                                GError **error);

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
DTK_MEDIA_API gssize dtk_media_stream_read(DtkMediaStream *self,
                                         gpointer buffer,
                                         gsize max_bytes,
                                         GError **error);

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
DTK_MEDIA_API gboolean dtk_media_stream_seek(DtkMediaStream *self,
                                           gint64 position_us,
                                           GError **error);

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
DTK_MEDIA_API void dtk_media_stream_close(DtkMediaStream *self);

/**
 * dtk_media_stream_is_closed:
 * @self: a #DtkMediaStream
 *
 * Returns: %TRUE if the decoder has been closed
 *
 * Since: 0.1
 */
DTK_MEDIA_API gboolean dtk_media_stream_is_closed(DtkMediaStream *self);

/**
 * dtk_media_stream_eof:
 * @self: a #DtkMediaStream
 *
 * Returns: %TRUE if the last read reached end of stream
 *
 * Since: 0.1
 */
DTK_MEDIA_API gboolean dtk_media_stream_eof(DtkMediaStream *self);

/**
 * dtk_media_stream_get_position_us:
 * @self: a #DtkMediaStream
 *
 * Returns: current playback position in microseconds
 *
 * Since: 0.1
 */
DTK_MEDIA_API gint64 dtk_media_stream_get_position_us(DtkMediaStream *self);

/**
 * dtk_media_stream_get_duration_us:
 * @self: a #DtkMediaStream
 *
 * Returns: total duration in microseconds, or 0 if unknown
 *
 * Since: 0.1
 */
DTK_MEDIA_API gint64 dtk_media_stream_get_duration_us(DtkMediaStream *self);

/**
 * dtk_media_stream_get_sample_rate:
 * @self: a #DtkMediaStream
 *
 * Returns: native sample rate in Hz
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_stream_get_sample_rate(DtkMediaStream *self);

/**
 * dtk_media_stream_get_channels:
 * @self: a #DtkMediaStream
 *
 * Returns: native channel count
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_stream_get_channels(DtkMediaStream *self);

/**
 * dtk_media_stream_get_bitrate_kbps:
 * @self: a #DtkMediaStream
 *
 * Returns: average/nominal bitrate in kbps, or 0 if unknown
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_stream_get_bitrate_kbps(DtkMediaStream *self);

/**
 * dtk_media_stream_is_seekable:
 * @self: a #DtkMediaStream
 *
 * Returns: %TRUE if the stream supports seeking
 *
 * Since: 0.1
 */
DTK_MEDIA_API gboolean dtk_media_stream_is_seekable(DtkMediaStream *self);

/**
 * dtk_media_stream_get_format:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none): container format identifier ("mp3", "flac", "wav", "ogg")
 *
 * Since: 0.1
 */
DTK_MEDIA_API const gchar *dtk_media_stream_get_format(DtkMediaStream *self);

/**
 * dtk_media_stream_get_uri:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none) (nullable): URI of the source, or %NULL
 *
 * Since: 0.1
 */
DTK_MEDIA_API const gchar *dtk_media_stream_get_uri(DtkMediaStream *self);

/**
 * dtk_media_stream_get_path:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none) (nullable): local file path of the source, or %NULL
 *
 * Since: 0.1
 */
DTK_MEDIA_API const gchar *dtk_media_stream_get_path(DtkMediaStream *self);

/**
 * dtk_media_stream_get_output_format:
 * @self: a #DtkMediaStream
 *
 * Returns: current PCM output format
 *
 * Since: 0.1
 */
DTK_MEDIA_API DtkMediaSampleFormat dtk_media_stream_get_output_format(DtkMediaStream *self);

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
DTK_MEDIA_API void dtk_media_stream_set_output_format(DtkMediaStream *self,
                                                    DtkMediaSampleFormat format);

/**
 * dtk_media_stream_get_metadata:
 * @self: a #DtkMediaStream
 *
 * Returns: (transfer none): a #GHashTable mapping tag keys to UTF-8 values;
 *   the table and values are owned by @self
 *
 * Since: 0.1
 */
DTK_MEDIA_API GHashTable *dtk_media_stream_get_metadata(DtkMediaStream *self);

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
DTK_MEDIA_API const gchar *dtk_media_stream_get_metadata_value(DtkMediaStream *self,
                                                             const gchar *key);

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
DTK_MEDIA_API const gchar *dtk_media_stream_get_title(DtkMediaStream *self);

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
DTK_MEDIA_API const gchar *dtk_media_stream_get_artist(DtkMediaStream *self);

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
DTK_MEDIA_API const gchar *dtk_media_stream_get_album(DtkMediaStream *self);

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
DTK_MEDIA_API guint dtk_media_stream_get_cover_count(DtkMediaStream *self);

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
DTK_MEDIA_API GBytes *dtk_media_stream_get_cover(DtkMediaStream *self,
                                               const gchar **mime_type);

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
DTK_MEDIA_API GBytes *dtk_media_stream_get_cover_at(DtkMediaStream *self,
                                                  guint index,
                                                  const gchar **mime_type,
                                                  const gchar **description,
                                                  gint *picture_type);

G_END_DECLS

#endif /* __DTK_MEDIA_STREAM_H__ */
