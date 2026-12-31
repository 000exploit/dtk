/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — format sniffing and decoder dispatch.
 */
#include "dtk-media-private.h"

#include <string.h>

DtkMediaDecoder *dtk_media_decoder_open(GBytes *bytes, const gchar *hint_format,
                                        GError **error)
{
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	if (!data || size == 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Empty media input");
		return NULL;
	}

	gsize id3_len = dtk_media_id3v2_parse(data, size, NULL, NULL);
	const guint8 *probe = data + id3_len;
	gsize probe_len = size - id3_len;

	const gchar *format = NULL;
	if (probe_len >= 12 && memcmp(probe, "RIFF", 4) == 0 &&
	    memcmp(probe + 8, "WAVE", 4) == 0) {
		format = DTK_MEDIA_FORMAT_WAV;
	} else if (probe_len >= 4 && memcmp(probe, "fLaC", 4) == 0) {
		format = DTK_MEDIA_FORMAT_FLAC;
	} else if (probe_len >= 4 && memcmp(probe, "OggS", 4) == 0) {
		format = DTK_MEDIA_FORMAT_OGG;
	} else if (probe_len >= 2 && probe[0] == 0xFF && (probe[1] & 0xE0) == 0xE0) {
		format = DTK_MEDIA_FORMAT_MP3;
	} else if (id3_len > 0) {
		/* Leading ID3v2 tag followed by MPEG audio. */
		format = DTK_MEDIA_FORMAT_MP3;
	}

	if (!format && hint_format) {
		if (g_ascii_strcasecmp(hint_format, "mp3") == 0)
			format = DTK_MEDIA_FORMAT_MP3;
		else if (g_ascii_strcasecmp(hint_format, "flac") == 0)
			format = DTK_MEDIA_FORMAT_FLAC;
		else if (g_ascii_strcasecmp(hint_format, "wav") == 0 ||
		         g_ascii_strcasecmp(hint_format, "wave") == 0)
			format = DTK_MEDIA_FORMAT_WAV;
		else if (g_ascii_strcasecmp(hint_format, "ogg") == 0 ||
		         g_ascii_strcasecmp(hint_format, "oga") == 0)
			format = DTK_MEDIA_FORMAT_OGG;
	}

	if (!format) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
		                    "Unsupported or unrecognized media format");
		return NULL;
	}

	DtkMediaDecoder *dec = NULL;
	if (strcmp(format, DTK_MEDIA_FORMAT_WAV) == 0)
		dec = dtk_media_wav_decoder_open(bytes, error);
	else if (strcmp(format, DTK_MEDIA_FORMAT_FLAC) == 0)
		dec = dtk_media_flac_decoder_open(bytes, error);
	else if (strcmp(format, DTK_MEDIA_FORMAT_OGG) == 0)
		dec = dtk_media_ogg_decoder_open(bytes, error);
	else
		dec = dtk_media_mp3_decoder_open(bytes, error);
	if (!dec)
		return NULL;

	if (dec->sample_rate == 0 || dec->channels == 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Decoder reported invalid audio parameters");
		dtk_media_decoder_free(dec);
		return NULL;
	}
	return dec;
}

gssize dtk_media_decoder_read_frames(DtkMediaDecoder *dec, gfloat *out,
                                     guint max_frames, GError **error)
{
	if (!dec || !dec->ops || !dec->ops->read_frames) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Decoder is not initialized");
		return -1;
	}
	if (max_frames == 0)
		return 0;
	return dec->ops->read_frames(dec, out, max_frames, error);
}

gboolean dtk_media_decoder_seek_frame(DtkMediaDecoder *dec, gint64 frame,
                                      GError **error)
{
	if (!dec || !dec->ops || !dec->ops->seek_frame) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_NOT_SEEKABLE,
		                    "Stream is not seekable");
		return FALSE;
	}
	if (frame < 0)
		frame = 0;
	if (frame > dec->total_frames)
		frame = dec->total_frames;
	if (!dec->ops->seek_frame(dec, frame, error))
		return FALSE;
	dec->position_frames = frame;
	return TRUE;
}

void dtk_media_decoder_free(DtkMediaDecoder *dec)
{
	if (!dec)
		return;
	if (dec->ops && dec->ops->destroy) {
		dec->ops->destroy(dec);
	} else {
		if (dec->bytes)
			g_bytes_unref(dec->bytes);
		g_free(dec->format);
		g_free(dec);
	}
}
