/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — Ogg Vorbis decoder using stb_vorbis.
 */
#include "dtk-media-private.h"

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "../third_party/stb_vorbis.c"

#include <limits.h>

typedef struct {
	stb_vorbis *vorbis;
} OggPriv;

static gssize ogg_read_frames(DtkMediaDecoder *dec, gfloat *out, guint max_frames,
                              GError **error)
{
	OggPriv *priv = dec->priv;
	guint total = 0;
	while (total < max_frames) {
		guint want = max_frames - total;
		if (want > 4096)
			want = 4096;
		int got = stb_vorbis_get_samples_float_interleaved(priv->vorbis,
		                                                   (int)dec->channels,
		                                                   out + (gsize)total * dec->channels,
		                                                   (int)(want * dec->channels));
		if (got < 0) {
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
			                    "Ogg Vorbis decoding failed");
			return -1;
		}
		if (got == 0)
			break;
		total += (guint)got;
		if ((guint)got < want)
			break;
	}
	dec->position_frames += total;
	return (gssize)total;
}

static gboolean ogg_seek_frame(DtkMediaDecoder *dec, gint64 frame, GError **error)
{
	OggPriv *priv = dec->priv;
	if (frame < 0 || frame > G_MAXINT ||
	    !stb_vorbis_seek(priv->vorbis, (unsigned int)frame)) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Failed to seek in Ogg Vorbis stream to frame %" G_GINT64_FORMAT,
		            frame);
		return FALSE;
	}
	dec->position_frames = frame;
	return TRUE;
}

static void ogg_destroy(DtkMediaDecoder *dec)
{
	OggPriv *priv = dec->priv;
	if (priv) {
		if (priv->vorbis)
			stb_vorbis_close(priv->vorbis);
		g_free(priv);
	}
	if (dec->bytes)
		g_bytes_unref(dec->bytes);
	g_free(dec->format);
	g_free(dec);
}

static const DtkMediaDecoderOps ogg_ops = {
	.read_frames = ogg_read_frames,
	.seek_frame = ogg_seek_frame,
	.destroy = ogg_destroy,
};

DtkMediaDecoder *dtk_media_ogg_decoder_open(GBytes *bytes, GError **error)
{
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	if (size < 4 || memcmp(data, "OggS", 4) != 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid Ogg stream header");
		return NULL;
	}
	/* Detect Ogg Opus explicitly so the error is actionable. */
	gsize scan = size < 256 ? size : 256;
	for (gsize i = 0; i + 8 <= scan; i++) {
		if (memcmp(data + i, "OpusHead", 8) == 0) {
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
			                    "Ogg Opus decoding is not supported by this build");
			return NULL;
		}
	}
	if (size > (gsize)INT_MAX) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
		                    "Ogg Vorbis input is too large");
		return NULL;
	}

	int stb_error = 0;
	stb_vorbis *vorbis = stb_vorbis_open_memory(data, (int)size, &stb_error, NULL);
	if (!vorbis) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Invalid or corrupt Ogg Vorbis stream (error %d)", stb_error);
		return NULL;
	}
	stb_vorbis_info info = stb_vorbis_get_info(vorbis);
	if (info.sample_rate == 0 || info.channels <= 0) {
		stb_vorbis_close(vorbis);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Ogg Vorbis stream has invalid audio parameters");
		return NULL;
	}
	stb_vorbis_int64 total = stb_vorbis_stream_length_in_samples64(vorbis);
	if (total < 0)
		total = 0;

	OggPriv *priv = g_new0(OggPriv, 1);
	priv->vorbis = vorbis;
	DtkMediaDecoder *dec = g_new0(DtkMediaDecoder, 1);
	dec->ops = &ogg_ops;
	dec->format = g_strdup(DTK_MEDIA_FORMAT_OGG);
	dec->bytes = g_bytes_ref(bytes);
	dec->priv = priv;
	dec->sample_rate = info.sample_rate;
	dec->channels = (guint)info.channels;
	dec->total_frames = (gint64)total;
	dec->position_frames = 0;
	if (dec->total_frames > 0 && dec->sample_rate > 0) {
		guint64 duration_ms = (guint64)dec->total_frames * 1000 / dec->sample_rate;
		if (duration_ms > 0)
			dec->bitrate_kbps = (guint)(((guint64)size * 8) / duration_ms);
	}
	return dec;
}

void dtk_media_ogg_parse_metadata(GBytes *bytes, GHashTable *tags, GPtrArray *covers)
{
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	if (!data || size < 4 || size > (gsize)INT_MAX)
		return;
	int stb_error = 0;
	stb_vorbis *vorbis = stb_vorbis_open_memory(data, (int)size, &stb_error, NULL);
	if (!vorbis)
		return;
	stb_vorbis_comment comment = stb_vorbis_get_comment(vorbis);
	for (int i = 0; i < comment.comment_list_length; i++)
		dtk_media_parse_vorbis_comment_pair(comment.comment_list[i], tags, covers);
	stb_vorbis_close(vorbis);
}
