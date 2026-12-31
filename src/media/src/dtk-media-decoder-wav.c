/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — WAV decoder using dr_wav.
 */
#include "dtk-media-private.h"

#include "../third_party/dr_wav.h"

typedef struct {
	drwav wav;
} WavPriv;

static gssize wav_read_frames(DtkMediaDecoder *dec, gfloat *out, guint max_frames,
                              GError **error)
{
	(void)error;
	WavPriv *priv = dec->priv;
	drwav_uint64 got = drwav_read_pcm_frames_f32(&priv->wav, max_frames, out);
	dec->position_frames += (gint64)got;
	return (gssize)got;
}

static gboolean wav_seek_frame(DtkMediaDecoder *dec, gint64 frame, GError **error)
{
	WavPriv *priv = dec->priv;
	if (!drwav_seek_to_pcm_frame(&priv->wav, (drwav_uint64)frame)) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		            "Failed to seek in WAV stream to frame %" G_GINT64_FORMAT, frame);
		return FALSE;
	}
	dec->position_frames = frame;
	return TRUE;
}

static void wav_destroy(DtkMediaDecoder *dec)
{
	WavPriv *priv = dec->priv;
	if (priv) {
		drwav_uninit(&priv->wav);
		g_free(priv);
	}
	if (dec->bytes)
		g_bytes_unref(dec->bytes);
	g_free(dec->format);
	g_free(dec);
}

static const DtkMediaDecoderOps wav_ops = {
	.read_frames = wav_read_frames,
	.seek_frame = wav_seek_frame,
	.destroy = wav_destroy,
};

DtkMediaDecoder *dtk_media_wav_decoder_open(GBytes *bytes, GError **error)
{
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	WavPriv *priv = g_new0(WavPriv, 1);
	if (!drwav_init_memory(&priv->wav, data, size, NULL)) {
		g_free(priv);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid or unsupported WAV data");
		return NULL;
	}
	if (priv->wav.sampleRate == 0 || priv->wav.channels == 0) {
		drwav_uninit(&priv->wav);
		g_free(priv);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "WAV stream has invalid audio parameters");
		return NULL;
	}

	DtkMediaDecoder *dec = g_new0(DtkMediaDecoder, 1);
	dec->ops = &wav_ops;
	dec->format = g_strdup(DTK_MEDIA_FORMAT_WAV);
	dec->bytes = g_bytes_ref(bytes);
	dec->priv = priv;
	dec->sample_rate = priv->wav.sampleRate;
	dec->channels = priv->wav.channels;
	dec->total_frames = (gint64)priv->wav.totalPCMFrameCount;
	dec->position_frames = 0;
	if (dec->total_frames > 0 && dec->sample_rate > 0) {
		guint64 duration_ms = (guint64)dec->total_frames * 1000 / dec->sample_rate;
		if (duration_ms > 0)
			dec->bitrate_kbps = (guint)(((guint64)size * 8) / duration_ms);
	}
	return dec;
}
