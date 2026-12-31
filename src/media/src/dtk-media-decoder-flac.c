/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — FLAC decoder using dr_flac.
 */
#include "dtk-media-private.h"

#include "../third_party/dr_flac.h"

typedef struct {
	drflac *flac;
} FlacPriv;

static gssize flac_read_frames(DtkMediaDecoder *dec, gfloat *out, guint max_frames,
                               GError **error)
{
	(void)error;
	FlacPriv *priv = dec->priv;
	drflac_uint64 got = drflac_read_pcm_frames_f32(priv->flac, max_frames, out);
	dec->position_frames += (gint64)got;
	return (gssize)got;
}

static gboolean flac_seek_frame(DtkMediaDecoder *dec, gint64 frame, GError **error)
{
	FlacPriv *priv = dec->priv;
	if (!drflac_seek_to_pcm_frame(priv->flac, (drflac_uint64)frame)) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Failed to seek in FLAC stream to frame %" G_GINT64_FORMAT, frame);
		return FALSE;
	}
	dec->position_frames = frame;
	return TRUE;
}

static void flac_destroy(DtkMediaDecoder *dec)
{
	FlacPriv *priv = dec->priv;
	if (priv) {
		if (priv->flac)
			drflac_close(priv->flac);
		g_free(priv);
	}
	if (dec->bytes)
		g_bytes_unref(dec->bytes);
	g_free(dec->format);
	g_free(dec);
}

static const DtkMediaDecoderOps flac_ops = {
	.read_frames = flac_read_frames,
	.seek_frame = flac_seek_frame,
	.destroy = flac_destroy,
};

DtkMediaDecoder *dtk_media_flac_decoder_open(GBytes *bytes, GError **error)
{
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	gsize id3 = dtk_media_id3v2_parse(data, size, NULL, NULL);
	if (size - id3 < 4 || memcmp(data + id3, "fLaC", 4) != 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid FLAC stream header");
		return NULL;
	}
	drflac *flac = drflac_open_memory(data + id3, size - id3, NULL);
	if (!flac) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid or corrupt FLAC stream");
		return NULL;
	}
	if (flac->sampleRate == 0 || flac->channels == 0) {
		drflac_close(flac);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "FLAC stream has invalid audio parameters");
		return NULL;
	}

	FlacPriv *priv = g_new0(FlacPriv, 1);
	priv->flac = flac;
	DtkMediaDecoder *dec = g_new0(DtkMediaDecoder, 1);
	dec->ops = &flac_ops;
	dec->format = g_strdup(DTK_MEDIA_FORMAT_FLAC);
	dec->bytes = g_bytes_ref(bytes);
	dec->priv = priv;
	dec->sample_rate = flac->sampleRate;
	dec->channels = flac->channels;
	dec->total_frames = (gint64)flac->totalPCMFrameCount;
	dec->position_frames = 0;
	if (dec->total_frames > 0 && dec->sample_rate > 0) {
		guint64 duration_ms = (guint64)dec->total_frames * 1000 / dec->sample_rate;
		if (duration_ms > 0)
			dec->bitrate_kbps = (guint)(((guint64)size * 8) / duration_ms);
	}
	return dec;
}
