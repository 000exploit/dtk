/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — ALSA audio sink backend (libasound).
 */
#include "dtk-media-private.h"

#include <alsa/asoundlib.h>
#include <string.h>

typedef struct {
	DtkAudioSink parent_instance;
} DtkAlsaAudioSink;

typedef struct {
	DtkAudioSinkClass parent_class;
} DtkAlsaAudioSinkClass;

typedef struct {
	snd_pcm_t *pcm;
	guint bytes_per_frame;
	guint buffer_frames;
} DtkAlsaAudioSinkPrivate;

GType dtk_alsa_audio_sink_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(DtkAlsaAudioSink, dtk_alsa_audio_sink, DTK_MEDIA_TYPE_AUDIO_SINK)

static DtkAlsaAudioSinkPrivate *alsa_get_priv(DtkAudioSink *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
	                                   dtk_alsa_audio_sink_get_type());
}

static void dtk_alsa_audio_sink_init(DtkAlsaAudioSink *self)
{
	(void)self;
}

static gboolean alsa_sink_open(DtkAudioSink *self, guint sample_rate, guint channels,
                               DtkMediaSampleFormat format, GError **error)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	const gchar *device = dtk_audio_sink_get_device(self);
	if (!device || !*device)
		device = "default";
	snd_pcm_format_t pcm_format = format == DTK_MEDIA_SAMPLE_FORMAT_F32
		? SND_PCM_FORMAT_FLOAT
		: SND_PCM_FORMAT_S16;
	int err = snd_pcm_open(&priv->pcm, device, SND_PCM_STREAM_PLAYBACK, 0);
	if (err < 0) {
		priv->pcm = NULL;
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to open ALSA PCM device '%s': %s",
		            device, snd_strerror(err));
		return FALSE;
	}
	err = snd_pcm_set_params(priv->pcm, pcm_format, SND_PCM_ACCESS_RW_INTERLEAVED,
	                         channels, sample_rate, 1, 200000);
	if (err < 0) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to configure ALSA PCM device '%s': %s",
		            device, snd_strerror(err));
		snd_pcm_close(priv->pcm);
		priv->pcm = NULL;
		return FALSE;
	}
	snd_pcm_uframes_t bsize = 0, psize = 0;
	if (snd_pcm_get_params(priv->pcm, &bsize, &psize) == 0)
		priv->buffer_frames = (guint)bsize;
	else
		priv->buffer_frames = 0;
	priv->bytes_per_frame = channels * dtk_media_sample_format_get_bytes_per_sample(format);
	err = snd_pcm_prepare(priv->pcm);
	if (err < 0) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to prepare ALSA PCM device '%s': %s",
		            device, snd_strerror(err));
		snd_pcm_close(priv->pcm);
		priv->pcm = NULL;
		return FALSE;
	}
	return TRUE;
}

static void alsa_sink_close(DtkAudioSink *self)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	if (!priv->pcm)
		return;
	snd_pcm_drop(priv->pcm);
	snd_pcm_close(priv->pcm);
	priv->pcm = NULL;
	priv->buffer_frames = 0;
}

static gssize alsa_sink_write(DtkAudioSink *self, gconstpointer data, gsize n_frames,
                              gboolean blocking, GError **error)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	if (!priv->pcm) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "ALSA sink is not open");
		return -1;
	}
	snd_pcm_nonblock(priv->pcm, blocking ? 0 : 1);
	const guint8 *ptr = data;
	gsize remaining = n_frames;
	gsize written = 0;
	while (remaining > 0) {
		snd_pcm_sframes_t n = snd_pcm_writei(priv->pcm, ptr, remaining);
		if (n < 0) {
			if (n == -EAGAIN || n == -EINTR) {
				if (!blocking)
					break;
				continue;
			}
			n = snd_pcm_recover(priv->pcm, (int)n, 1);
			if (n < 0) {
				if (written > 0)
					return (gssize)written;
				g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
				            "ALSA write failed: %s", snd_strerror((int)n));
				return -1;
			}
			continue;
		}
		if (n == 0) {
			if (!blocking)
				break;
			continue;
		}
		written += (gsize)n;
		remaining -= (gsize)n;
		ptr += (gsize)n * priv->bytes_per_frame;
		if (!blocking)
			break;
	}
	if (blocking)
		snd_pcm_nonblock(priv->pcm, 0);
	return (gssize)written;
}

static gboolean alsa_sink_drain(DtkAudioSink *self, GError **error)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	if (!priv->pcm) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "ALSA sink is not open");
		return FALSE;
	}
	int err = snd_pcm_drain(priv->pcm);
	if (err < 0) {
		err = snd_pcm_recover(priv->pcm, err, 1);
		if (err < 0) {
			g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
			            "ALSA drain failed: %s", snd_strerror(err));
			return FALSE;
		}
	}
	return TRUE;
}

static gboolean alsa_sink_pause(DtkAudioSink *self, gboolean paused, GError **error)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	if (!priv->pcm) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "ALSA sink is not open");
		return FALSE;
	}
	int err = snd_pcm_pause(priv->pcm, paused ? 1 : 0);
	if (err < 0) {
		/* Some PCM plugins do not implement pause; emulate with prepare/drop. */
		if (paused) {
			snd_pcm_drop(priv->pcm);
		} else {
			err = snd_pcm_prepare(priv->pcm);
			if (err < 0) {
				g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
				            "ALSA prepare failed: %s", snd_strerror(err));
				return FALSE;
			}
		}
	}
	return TRUE;
}

static gboolean alsa_sink_flush(DtkAudioSink *self)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	if (!priv->pcm)
		return FALSE;
	snd_pcm_drop(priv->pcm);
	snd_pcm_prepare(priv->pcm);
	return TRUE;
}

static guint alsa_sink_latency(DtkAudioSink *self)
{
	DtkAlsaAudioSinkPrivate *priv = alsa_get_priv(self);
	if (!priv->pcm)
		return 0;
	guint rate = dtk_audio_sink_get_sample_rate(self);
	if (rate == 0)
		return 0;
	snd_pcm_sframes_t delay = 0;
	if (snd_pcm_delay(priv->pcm, &delay) == 0 && delay > 0)
		return (guint)((guint64)delay * 1000000 / rate);
	if (priv->buffer_frames > 0)
		return (guint)((guint64)priv->buffer_frames * 1000000 / rate);
	return 0;
}

static const gchar *alsa_sink_backend_name(DtkAudioSink *self)
{
	(void)self;
	return "alsa";
}

static void dtk_alsa_audio_sink_class_init(DtkAlsaAudioSinkClass *klass)
{
	DtkAudioSinkClass *sink_class = DTK_MEDIA_AUDIO_SINK_CLASS(klass);
	sink_class->open = alsa_sink_open;
	sink_class->close = alsa_sink_close;
	sink_class->write = alsa_sink_write;
	sink_class->drain = alsa_sink_drain;
	sink_class->pause = alsa_sink_pause;
	sink_class->flush = alsa_sink_flush;
	sink_class->get_latency_us = alsa_sink_latency;
	sink_class->get_backend_name = alsa_sink_backend_name;
}

DtkAudioSink *dtk_alsa_audio_sink_new(void)
{
	return DTK_MEDIA_AUDIO_SINK(g_object_new(dtk_alsa_audio_sink_get_type(), NULL));
}
