/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — portable media toolkit core types.
 *
 * This library is independent of GTK/Pango/Cairo and uses only GLib/GObject/
 * GIO so it can be built against either DTK or system GLib.
 */
#ifndef __DTK_MEDIA_TYPES_H__
#define __DTK_MEDIA_TYPES_H__

#include <glib.h>
#include <glib-object.h>
#include <gio/gio.h>

G_BEGIN_DECLS

#ifndef DTK_MEDIA_API
#define DTK_MEDIA_API __attribute__((__visibility__("default")))
#endif

/**
 * DTK_MEDIA_MAJOR_VERSION:
 *
 * Major version number of the DTK Media library.
 */
#define DTK_MEDIA_MAJOR_VERSION 0
/**
 * DTK_MEDIA_MINOR_VERSION:
 *
 * Minor version number of the DTK Media library.
 */
#define DTK_MEDIA_MINOR_VERSION 1
/**
 * DTK_MEDIA_MICRO_VERSION:
 *
 * Micro version number of the DTK Media library.
 */
#define DTK_MEDIA_MICRO_VERSION 0
/**
 * DTK_MEDIA_VERSION_S:
 *
 * Version of the DTK Media library as a string.
 */
#define DTK_MEDIA_VERSION_S "0.1.0"

/**
 * DTK_MEDIA_ERROR:
 *
 * Error domain for DTK Media operations. Errors in this domain use
 * #DtkMediaErrorCode values.
 */
#define DTK_MEDIA_ERROR (dtk_media_error_quark())

/**
 * DtkMediaErrorCode:
 * @DTK_MEDIA_ERROR_FAILED: generic operation failure
 * @DTK_MEDIA_ERROR_UNSUPPORTED: format or feature is not supported
 * @DTK_MEDIA_ERROR_INVALID_DATA: malformed or corrupt media data
 * @DTK_MEDIA_ERROR_NOT_FOUND: resource was not found
 * @DTK_MEDIA_ERROR_IO: input/output error
 * @DTK_MEDIA_ERROR_EOF: end of stream reached
 * @DTK_MEDIA_ERROR_NOT_SEEKABLE: stream does not support seeking
 * @DTK_MEDIA_ERROR_CLOSED: stream or sink is closed
 * @DTK_MEDIA_ERROR_NO_BACKEND: requested audio backend is not available
 * @DTK_MEDIA_ERROR_INVALID_ARGUMENT: invalid argument
 * @DTK_MEDIA_ERROR_STATE: operation is invalid in the current state
 *
 * Error codes for the #DTK_MEDIA_ERROR domain.
 */
typedef enum {
	DTK_MEDIA_ERROR_FAILED = 0,
	DTK_MEDIA_ERROR_UNSUPPORTED,
	DTK_MEDIA_ERROR_INVALID_DATA,
	DTK_MEDIA_ERROR_NOT_FOUND,
	DTK_MEDIA_ERROR_IO,
	DTK_MEDIA_ERROR_EOF,
	DTK_MEDIA_ERROR_NOT_SEEKABLE,
	DTK_MEDIA_ERROR_CLOSED,
	DTK_MEDIA_ERROR_NO_BACKEND,
	DTK_MEDIA_ERROR_INVALID_ARGUMENT,
	DTK_MEDIA_ERROR_STATE,
} DtkMediaErrorCode;

/**
 * dtk_media_error_quark:
 *
 * Returns the #GQuark for the #DTK_MEDIA_ERROR domain.
 *
 * Returns: the error domain quark
 *
 * Since: 0.1
 */
DTK_MEDIA_API GQuark dtk_media_error_quark(void);

/**
 * DtkMediaSampleFormat:
 * @DTK_MEDIA_SAMPLE_FORMAT_S16: interleaved signed 16-bit integer PCM
 * @DTK_MEDIA_SAMPLE_FORMAT_F32: interleaved 32-bit float PCM in [-1.0, 1.0]
 *
 * Sample format of interleaved PCM data exchanged with streams and sinks.
 * Samples are always in host native byte order.
 */
typedef enum {
	DTK_MEDIA_SAMPLE_FORMAT_S16 = 0,
	DTK_MEDIA_SAMPLE_FORMAT_F32 = 1,
} DtkMediaSampleFormat;

/**
 * dtk_media_sample_format_get_bytes_per_sample:
 * @format: a #DtkMediaSampleFormat
 *
 * Returns the number of bytes occupied by one sample in @format.
 *
 * Returns: bytes per sample, or 0 for an unknown format
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_media_sample_format_get_bytes_per_sample(DtkMediaSampleFormat format);

/**
 * dtk_media_sample_format_to_string:
 * @format: a #DtkMediaSampleFormat
 *
 * Returns a static human-readable name for @format ("s16" or "f32").
 *
 * Returns: (transfer none): static string, or %NULL
 *
 * Since: 0.1
 */
DTK_MEDIA_API const gchar *dtk_media_sample_format_to_string(DtkMediaSampleFormat format);

/**
 * dtk_media_samples_f32_to_s16:
 * @src: (array length=n_samples): interleaved float samples
 * @dst: (array length=n_samples): destination for interleaved S16 samples
 * @n_samples: number of samples (frames multiplied by channels)
 *
 * Converts interleaved float PCM in [-1.0, 1.0] to signed 16-bit PCM,
 * clamping out-of-range values.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_media_samples_f32_to_s16(const gfloat *src, gint16 *dst, gsize n_samples);

/**
 * dtk_media_samples_s16_to_f32:
 * @src: (array length=n_samples): interleaved S16 samples
 * @dst: (array length=n_samples): destination for interleaved float samples
 * @n_samples: number of samples (frames multiplied by channels)
 *
 * Converts interleaved signed 16-bit PCM to float PCM in [-1.0, 1.0].
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_media_samples_s16_to_f32(const gint16 *src, gfloat *dst, gsize n_samples);

/* Well-known metadata keys used by dtk_media_stream_get_metadata(). */
/**
 * DTK_MEDIA_TAG_TITLE:
 *
 * Metadata key for the track title.
 */
#define DTK_MEDIA_TAG_TITLE "title"
/**
 * DTK_MEDIA_TAG_ARTIST:
 *
 * Metadata key for the artist name.
 */
#define DTK_MEDIA_TAG_ARTIST "artist"
/**
 * DTK_MEDIA_TAG_ALBUM:
 *
 * Metadata key for the album name.
 */
#define DTK_MEDIA_TAG_ALBUM "album"
/**
 * DTK_MEDIA_TAG_ALBUM_ARTIST:
 *
 * Metadata key for the album artist.
 */
#define DTK_MEDIA_TAG_ALBUM_ARTIST "album-artist"
/**
 * DTK_MEDIA_TAG_GENRE:
 *
 * Metadata key for the genre.
 */
#define DTK_MEDIA_TAG_GENRE "genre"
/**
 * DTK_MEDIA_TAG_DATE:
 *
 * Metadata key for the release date or year.
 */
#define DTK_MEDIA_TAG_DATE "date"
/**
 * DTK_MEDIA_TAG_TRACK_NUMBER:
 *
 * Metadata key for the track number.
 */
#define DTK_MEDIA_TAG_TRACK_NUMBER "track-number"
/**
 * DTK_MEDIA_TAG_DISC_NUMBER:
 *
 * Metadata key for the disc number.
 */
#define DTK_MEDIA_TAG_DISC_NUMBER "disc-number"
/**
 * DTK_MEDIA_TAG_COMMENT:
 *
 * Metadata key for a comment.
 */
#define DTK_MEDIA_TAG_COMMENT "comment"
/**
 * DTK_MEDIA_TAG_COMPOSER:
 *
 * Metadata key for the composer.
 */
#define DTK_MEDIA_TAG_COMPOSER "composer"
/**
 * DTK_MEDIA_TAG_COPYRIGHT:
 *
 * Metadata key for the copyright notice.
 */
#define DTK_MEDIA_TAG_COPYRIGHT "copyright"
/**
 * DTK_MEDIA_TAG_ENCODER:
 *
 * Metadata key for the encoder software name.
 */
#define DTK_MEDIA_TAG_ENCODER "encoder"

/* Container format identifiers returned by dtk_media_stream_get_format(). */
/**
 * DTK_MEDIA_FORMAT_MP3:
 *
 * Container format identifier for MPEG audio (MP3).
 */
#define DTK_MEDIA_FORMAT_MP3 "mp3"
/**
 * DTK_MEDIA_FORMAT_FLAC:
 *
 * Container format identifier for FLAC.
 */
#define DTK_MEDIA_FORMAT_FLAC "flac"
/**
 * DTK_MEDIA_FORMAT_WAV:
 *
 * Container format identifier for WAV.
 */
#define DTK_MEDIA_FORMAT_WAV "wav"
/**
 * DTK_MEDIA_FORMAT_OGG:
 *
 * Container format identifier for Ogg Vorbis.
 */
#define DTK_MEDIA_FORMAT_OGG "ogg"

G_END_DECLS

#endif /* __DTK_MEDIA_TYPES_H__ */
