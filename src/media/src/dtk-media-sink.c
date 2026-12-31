/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — DtkAudioSink base class, DtkNullAudioSink and backend registry.
 */
#include "dtk-media-private.h"

#include <string.h>

enum {
	SINK_PROP_0,
	SINK_PROP_BACKEND,
	SINK_PROP_DEVICE,
	SINK_PROP_SAMPLE_RATE,
	SINK_PROP_CHANNELS,
	SINK_PROP_FORMAT,
	SINK_PROP_OPEN,
	SINK_PROP_PAUSED,
	SINK_PROP_LATENCY_US,
	SINK_N_PROPS
};

static GParamSpec *sink_properties[SINK_N_PROPS];

typedef struct {
	guint sample_rate;
	guint channels;
	DtkMediaSampleFormat format;
	gboolean open;
	gboolean paused;
	gchar *device;
} DtkAudioSinkPrivate;

static DtkAudioSinkPrivate *sink_get_priv(DtkAudioSink *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, DTK_MEDIA_TYPE_AUDIO_SINK);
}

G_DEFINE_TYPE_WITH_PRIVATE(DtkAudioSink, dtk_audio_sink, G_TYPE_OBJECT)

static void dtk_audio_sink_set_property(GObject *object, guint prop_id,
                                        const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DtkAudioSink *self = DTK_MEDIA_AUDIO_SINK(object);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	switch (prop_id) {
	case SINK_PROP_DEVICE: {
		const gchar *device = g_value_get_string(value);
		gchar *copy = g_strdup(device);
		g_free(priv->device);
		priv->device = copy;
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_audio_sink_get_property(GObject *object, guint prop_id,
                                        GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	DtkAudioSink *self = DTK_MEDIA_AUDIO_SINK(object);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	switch (prop_id) {
	case SINK_PROP_BACKEND:
		g_value_set_string(value, dtk_audio_sink_get_backend_name(self));
		break;
	case SINK_PROP_DEVICE:
		g_value_set_string(value, priv->device);
		break;
	case SINK_PROP_SAMPLE_RATE:
		g_value_set_uint(value, priv->sample_rate);
		break;
	case SINK_PROP_CHANNELS:
		g_value_set_uint(value, priv->channels);
		break;
	case SINK_PROP_FORMAT:
		g_value_set_int(value, (gint)priv->format);
		break;
	case SINK_PROP_OPEN:
		g_value_set_boolean(value, priv->open);
		break;
	case SINK_PROP_PAUSED:
		g_value_set_boolean(value, priv->paused);
		break;
	case SINK_PROP_LATENCY_US:
		g_value_set_uint(value, dtk_audio_sink_get_latency_us(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_audio_sink_finalize(GObject *object)
{
	DtkAudioSink *self = DTK_MEDIA_AUDIO_SINK(object);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (priv->open)
		dtk_audio_sink_finalize_close(self);
	g_free(priv->device);
	G_OBJECT_CLASS(dtk_audio_sink_parent_class)->finalize(object);
}

static void dtk_audio_sink_class_init(DtkAudioSinkClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = dtk_audio_sink_set_property;
	object_class->get_property = dtk_audio_sink_get_property;
	object_class->finalize = dtk_audio_sink_finalize;

	sink_properties[SINK_PROP_BACKEND] = g_param_spec_string("backend", "Backend",
	                                                          "Backend identifier",
	                                                          NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_DEVICE] = g_param_spec_string("device", "Device",
	                                                         "Device preference hint",
	                                                         NULL, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_SAMPLE_RATE] = g_param_spec_uint("sample-rate", "Sample rate",
	                                                           "Configured sample rate in Hz",
	                                                           0, G_MAXUINT, 0,
	                                                           G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_CHANNELS] = g_param_spec_uint("channels", "Channels",
	                                                        "Configured channel count",
	                                                        0, G_MAXUINT, 0,
	                                                        G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_FORMAT] = g_param_spec_int("format", "Format",
	                                                     "PCM sample format (0=S16, 1=F32)",
	                                                     0, 1, DTK_MEDIA_SAMPLE_FORMAT_F32,
	                                                     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_OPEN] = g_param_spec_boolean("is-open", "Is open",
	                                                       "Whether the sink is open",
	                                                       FALSE,
	                                                       G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_PAUSED] = g_param_spec_boolean("paused", "Paused",
	                                                         "Whether playback is paused",
	                                                         FALSE,
	                                                         G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	sink_properties[SINK_PROP_LATENCY_US] = g_param_spec_uint("latency-us", "Latency (us)",
	                                                          "Output latency in microseconds",
	                                                          0, G_MAXUINT, 0,
	                                                          G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);
	for (guint i = 1; i < SINK_N_PROPS; i++)
		g_object_class_install_property(object_class, i, sink_properties[i]);
}

static void dtk_audio_sink_init(DtkAudioSink *self)
{
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	priv->format = DTK_MEDIA_SAMPLE_FORMAT_F32;
}

/**
 * dtk_audio_sink_open:
 * @self: a #DtkAudioSink
 * @sample_rate: sample rate in Hz
 * @channels: number of interleaved channels
 * @format: PCM sample format
 * @error: (nullable): return location for a #GError
 *
 * Opens the sink and configures the backend for the given PCM format.
 * Opening an already open sink fails with %DTK_MEDIA_ERROR_STATE.
 *
 * Returns: %TRUE on success
 *
 * Since: 0.1
 */
gboolean dtk_audio_sink_open(DtkAudioSink *self,
                             guint sample_rate,
                             guint channels,
                             DtkMediaSampleFormat format,
                             GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), FALSE);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	if (priv->open) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_STATE,
		                    "Audio sink is already open");
		return FALSE;
	}
	if (sample_rate == 0 || channels == 0 ||
	    dtk_media_sample_format_get_bytes_per_sample(format) == 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Invalid audio format for sink");
		return FALSE;
	}
	if (!klass->open) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
		                    "Sink backend does not implement open");
		return FALSE;
	}
	if (!klass->open(self, sample_rate, channels, format, error))
		return FALSE;
	priv->sample_rate = sample_rate;
	priv->channels = channels;
	priv->format = format;
	priv->open = TRUE;
	priv->paused = FALSE;
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_SAMPLE_RATE]);
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_CHANNELS]);
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_FORMAT]);
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_OPEN]);
	return TRUE;
}

/**
 * dtk_audio_sink_close:
 * @self: a #DtkAudioSink
 *
 * Closes the sink, dropping any queued audio. Safe to call when already
 * closed.
 *
 * Since: 0.1
 */
void dtk_audio_sink_finalize_close(DtkAudioSink *self)
{
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open)
		return;
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	if (klass->close)
		klass->close(self);
	priv->open = FALSE;
	priv->paused = FALSE;
	priv->sample_rate = 0;
	priv->channels = 0;
}

void dtk_audio_sink_close(DtkAudioSink *self)
{
	g_return_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self));
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open)
		return;
	dtk_audio_sink_finalize_close(self);
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_SAMPLE_RATE]);
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_CHANNELS]);
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_OPEN]);
}

/**
 * dtk_audio_sink_is_open:
 * @self: a #DtkAudioSink
 *
 * Returns: %TRUE if the sink is open
 *
 * Since: 0.1
 */
gboolean dtk_audio_sink_is_open(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), FALSE);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	return priv->open;
}

/**
 * dtk_audio_sink_write:
 * @self: a #DtkAudioSink
 * @data: (array length=n_frames): interleaved PCM frames
 * @n_frames: number of PCM frames in @data
 * @blocking: if %TRUE, block until all frames are accepted or an error occurs
 * @error: (nullable): return location for a #GError
 *
 * Submits PCM frames to the sink. In blocking mode the call accepts all
 * @n_frames unless an error occurs. In non-blocking mode it returns the
 * number of frames accepted immediately, which may be 0 if the backend buffer
 * is full; 0 is not an error in that case.
 *
 * Returns: frames accepted (0..@n_frames), or -1 on error
 *
 * Since: 0.1
 */
gssize dtk_audio_sink_write(DtkAudioSink *self,
                            gconstpointer data,
                            gsize n_frames,
                            gboolean blocking,
                            GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), -1);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "Audio sink is closed");
		return -1;
	}
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	if (!klass->write) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_UNSUPPORTED,
		                    "Sink backend does not implement write");
		return -1;
	}
	if (n_frames == 0)
		return 0;
	if (!data) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Data must not be NULL");
		return -1;
	}
	return klass->write(self, data, n_frames, blocking, error);
}

/**
 * dtk_audio_sink_write_all:
 * @self: a #DtkAudioSink
 * @data: (array length=n_frames): interleaved PCM frames
 * @n_frames: number of PCM frames
 * @cancellable: (nullable): optional #GCancellable
 * @error: (nullable): return location for a #GError
 *
 * Writes all @n_frames using blocking writes, retrying partial writes, until
 * every frame has been accepted, @cancellable was cancelled, or an error
 * occurred.
 *
 * Returns: %TRUE if all frames were written
 *
 * Since: 0.1
 */
gboolean dtk_audio_sink_write_all(DtkAudioSink *self,
                                  gconstpointer data,
                                  gsize n_frames,
                                  GCancellable *cancellable,
                                  GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), FALSE);
	g_return_val_if_fail(data != NULL || n_frames == 0, FALSE);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	guint bytes_per_frame = priv->channels *
		dtk_media_sample_format_get_bytes_per_sample(priv->format);
	if (bytes_per_frame == 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "Audio sink is closed");
		return FALSE;
	}
	const guint8 *p = data;
	gsize written = 0;
	while (written < n_frames) {
		if (cancellable && g_cancellable_is_cancelled(cancellable)) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CANCELLED,
			                    "Operation was cancelled");
			return FALSE;
		}
		gssize got = dtk_audio_sink_write(self, p + written * bytes_per_frame,
		                                  n_frames - written, TRUE, error);
		if (got < 0)
			return FALSE;
		if (got == 0) {
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
			                    "Audio sink accepted no frames in blocking mode");
			return FALSE;
		}
		written += (gsize)got;
	}
	return TRUE;
}

/**
 * dtk_audio_sink_drain:
 * @self: a #DtkAudioSink
 * @error: (nullable): return location for a #GError
 *
 * Blocks until all submitted audio has been played or handed to the device.
 * For backends with no meaningful buffer (null) this returns immediately.
 *
 * Returns: %TRUE on success
 *
 * Since: 0.1
 */
gboolean dtk_audio_sink_drain(DtkAudioSink *self, GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), FALSE);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "Audio sink is closed");
		return FALSE;
	}
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	if (klass->drain)
		return klass->drain(self, error);
	return TRUE;
}

/**
 * dtk_audio_sink_pause:
 * @self: a #DtkAudioSink
 * @paused: %TRUE to pause, %FALSE to resume
 * @error: (nullable): return location for a #GError
 *
 * Pauses or resumes playback if the backend supports it. Backends without
 * pause support (null) track the state and return success.
 *
 * Returns: %TRUE on success
 *
 * Since: 0.1
 */
gboolean dtk_audio_sink_pause(DtkAudioSink *self, gboolean paused, GError **error)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), FALSE);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "Audio sink is closed");
		return FALSE;
	}
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	if (klass->pause && !klass->pause(self, paused, error))
		return FALSE;
	if (priv->paused != paused) {
		priv->paused = paused;
		g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_PAUSED]);
	}
	return TRUE;
}

/**
 * dtk_audio_sink_flush:
 * @self: a #DtkAudioSink
 *
 * Discards all queued audio without closing the device.
 *
 * Since: 0.1
 */
void dtk_audio_sink_flush(DtkAudioSink *self)
{
	g_return_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self));
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open)
		return;
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	if (klass->flush)
		klass->flush(self);
}

/**
 * dtk_audio_sink_get_latency_us:
 * @self: a #DtkAudioSink
 *
 * Returns: estimated output latency in microseconds (0 if unknown)
 *
 * Since: 0.1
 */
guint dtk_audio_sink_get_latency_us(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), 0);
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if (!priv->open)
		return 0;
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	return klass->get_latency_us ? klass->get_latency_us(self) : 0;
}

/**
 * dtk_audio_sink_get_backend_name:
 * @self: a #DtkAudioSink
 *
 * Returns: (transfer none): static backend identifier ("null", "alsa", "pipewire")
 *
 * Since: 0.1
 */
const gchar *dtk_audio_sink_get_backend_name(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), NULL);
	DtkAudioSinkClass *klass = DTK_MEDIA_AUDIO_SINK_GET_CLASS(self);
	return klass->get_backend_name ? klass->get_backend_name(self) : "unknown";
}

/**
 * dtk_audio_sink_set_device:
 * @self: a #DtkAudioSink
 * @device: (nullable): backend-specific device hint
 *
 * Sets a device preference for the next open: an ALSA PCM name (for example
 * "default", "null", "hw:0,0") or a PipeWire target node name/serial. Passing
 * %NULL restores the default routing.
 *
 * Since: 0.1
 */
void dtk_audio_sink_set_device(DtkAudioSink *self, const gchar *device)
{
	g_return_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self));
	DtkAudioSinkPrivate *priv = sink_get_priv(self);
	if ((priv->device == NULL && device == NULL) ||
	    (priv->device && device && strcmp(priv->device, device) == 0))
		return;
	gchar *copy = g_strdup(device);
	g_free(priv->device);
	priv->device = copy;
	g_object_notify_by_pspec(G_OBJECT(self), sink_properties[SINK_PROP_DEVICE]);
}

/**
 * dtk_audio_sink_get_device:
 * @self: a #DtkAudioSink
 *
 * Returns: (transfer none) (nullable): configured device hint, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_audio_sink_get_device(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), NULL);
	return sink_get_priv(self)->device;
}

/**
 * dtk_audio_sink_get_sample_rate:
 * @self: a #DtkAudioSink
 *
 * Returns: configured sample rate in Hz, or 0 when closed
 *
 * Since: 0.1
 */
guint dtk_audio_sink_get_sample_rate(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), 0);
	return sink_get_priv(self)->sample_rate;
}

/**
 * dtk_audio_sink_get_channels:
 * @self: a #DtkAudioSink
 *
 * Returns: configured channel count, or 0 when closed
 *
 * Since: 0.1
 */
guint dtk_audio_sink_get_channels(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), 0);
	return sink_get_priv(self)->channels;
}

/**
 * dtk_audio_sink_get_format:
 * @self: a #DtkAudioSink
 *
 * Returns: configured PCM sample format
 *
 * Since: 0.1
 */
DtkMediaSampleFormat dtk_audio_sink_get_format(DtkAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_AUDIO_SINK(self), DTK_MEDIA_SAMPLE_FORMAT_F32);
	return sink_get_priv(self)->format;
}

/* --- null sink ----------------------------------------------------------- */

struct _DtkNullAudioSink {
	DtkAudioSink parent_instance;
};

typedef struct {
	GMutex mutex;
	guint64 frames_written;
	guint64 bytes_written;
	guint drain_count;
	guint open_count;
	guint close_count;
	guint flush_count;
	guint write_limit;
	guint latency_us;
	guint bytes_per_frame;
} DtkNullAudioSinkPrivate;

static DtkNullAudioSinkPrivate *null_sink_get_priv(DtkNullAudioSink *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
	                                   DTK_MEDIA_TYPE_NULL_AUDIO_SINK);
}

G_DEFINE_TYPE_WITH_PRIVATE(DtkNullAudioSink, dtk_null_audio_sink, DTK_MEDIA_TYPE_AUDIO_SINK)

static gboolean null_sink_open(DtkAudioSink *self, guint sample_rate, guint channels,
                               DtkMediaSampleFormat format, GError **error)
{
	(void)sample_rate;
	(void)error;
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(DTK_MEDIA_NULL_AUDIO_SINK(self));
	g_mutex_lock(&priv->mutex);
	priv->bytes_per_frame = channels * dtk_media_sample_format_get_bytes_per_sample(format);
	priv->open_count++;
	g_mutex_unlock(&priv->mutex);
	return TRUE;
}

static void null_sink_close(DtkAudioSink *self)
{
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(DTK_MEDIA_NULL_AUDIO_SINK(self));
	g_mutex_lock(&priv->mutex);
	priv->close_count++;
	g_mutex_unlock(&priv->mutex);
}

static gssize null_sink_write(DtkAudioSink *self, gconstpointer data, gsize n_frames,
                              gboolean blocking, GError **error)
{
	(void)data;
	(void)error;
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(DTK_MEDIA_NULL_AUDIO_SINK(self));
	g_mutex_lock(&priv->mutex);
	gsize accepted = n_frames;
	if (!blocking && priv->write_limit > 0 && accepted > priv->write_limit)
		accepted = priv->write_limit;
	if (blocking && priv->write_limit > 0) {
		/* Blocking writes accept everything, in chunks bounded by the
		 * limit, updating the counters for each chunk. */
		priv->frames_written += n_frames;
		priv->bytes_written += (guint64)n_frames * priv->bytes_per_frame;
		g_mutex_unlock(&priv->mutex);
		return (gssize)n_frames;
	}
	priv->frames_written += accepted;
	priv->bytes_written += (guint64)accepted * priv->bytes_per_frame;
	g_mutex_unlock(&priv->mutex);
	return (gssize)accepted;
}

static gboolean null_sink_drain(DtkAudioSink *self, GError **error)
{
	(void)error;
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(DTK_MEDIA_NULL_AUDIO_SINK(self));
	g_mutex_lock(&priv->mutex);
	priv->drain_count++;
	g_mutex_unlock(&priv->mutex);
	return TRUE;
}

static gboolean null_sink_flush(DtkAudioSink *self)
{
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(DTK_MEDIA_NULL_AUDIO_SINK(self));
	g_mutex_lock(&priv->mutex);
	priv->flush_count++;
	g_mutex_unlock(&priv->mutex);
	return TRUE;
}

static guint null_sink_latency(DtkAudioSink *self)
{
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(DTK_MEDIA_NULL_AUDIO_SINK(self));
	g_mutex_lock(&priv->mutex);
	guint value = priv->latency_us;
	g_mutex_unlock(&priv->mutex);
	return value;
}

static const gchar *null_sink_backend_name(DtkAudioSink *self)
{
	(void)self;
	return "null";
}

static void dtk_null_audio_sink_finalize(GObject *object)
{
	DtkNullAudioSink *self = DTK_MEDIA_NULL_AUDIO_SINK(object);
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	dtk_audio_sink_finalize_close(DTK_MEDIA_AUDIO_SINK(self));
	g_mutex_clear(&priv->mutex);
	G_OBJECT_CLASS(dtk_null_audio_sink_parent_class)->finalize(object);
}

static void dtk_null_audio_sink_class_init(DtkNullAudioSinkClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = dtk_null_audio_sink_finalize;
	DtkAudioSinkClass *sink_class = DTK_MEDIA_AUDIO_SINK_CLASS(klass);
	sink_class->open = null_sink_open;
	sink_class->close = null_sink_close;
	sink_class->write = null_sink_write;
	sink_class->drain = null_sink_drain;
	sink_class->flush = null_sink_flush;
	sink_class->get_latency_us = null_sink_latency;
	sink_class->get_backend_name = null_sink_backend_name;
}

static void dtk_null_audio_sink_init(DtkNullAudioSink *self)
{
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_init(&priv->mutex);
}

/**
 * dtk_null_audio_sink_new:
 *
 * Creates a new null audio sink.
 *
 * Returns: (transfer full): a new #DtkNullAudioSink
 *
 * Since: 0.1
 */
DtkAudioSink *dtk_null_audio_sink_new(void)
{
	return DTK_MEDIA_AUDIO_SINK(g_object_new(DTK_MEDIA_TYPE_NULL_AUDIO_SINK, NULL));
}

/**
 * dtk_null_audio_sink_get_frames_written:
 * @self: a #DtkNullAudioSink
 *
 * Returns: total number of frames accepted since the last reset
 *
 * Since: 0.1
 */
guint64 dtk_null_audio_sink_get_frames_written(DtkNullAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_NULL_AUDIO_SINK(self), 0);
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_lock(&priv->mutex);
	guint64 v = priv->frames_written;
	g_mutex_unlock(&priv->mutex);
	return v;
}

/**
 * dtk_null_audio_sink_get_bytes_written:
 * @self: a #DtkNullAudioSink
 *
 * Returns: total number of bytes accepted since the last reset
 *
 * Since: 0.1
 */
guint64 dtk_null_audio_sink_get_bytes_written(DtkNullAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_NULL_AUDIO_SINK(self), 0);
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_lock(&priv->mutex);
	guint64 v = priv->bytes_written;
	g_mutex_unlock(&priv->mutex);
	return v;
}

/**
 * dtk_null_audio_sink_get_drain_count:
 * @self: a #DtkNullAudioSink
 *
 * Returns: number of successful drain calls since the last reset
 *
 * Since: 0.1
 */
guint dtk_null_audio_sink_get_drain_count(DtkNullAudioSink *self)
{
	g_return_val_if_fail(DTK_MEDIA_IS_NULL_AUDIO_SINK(self), 0);
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_lock(&priv->mutex);
	guint v = priv->drain_count;
	g_mutex_unlock(&priv->mutex);
	return v;
}

/**
 * dtk_null_audio_sink_reset_stats:
 * @self: a #DtkNullAudioSink
 *
 * Resets write counters and call counts.
 *
 * Since: 0.1
 */
void dtk_null_audio_sink_reset_stats(DtkNullAudioSink *self)
{
	g_return_if_fail(DTK_MEDIA_IS_NULL_AUDIO_SINK(self));
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_lock(&priv->mutex);
	priv->frames_written = 0;
	priv->bytes_written = 0;
	priv->drain_count = 0;
	priv->flush_count = 0;
	priv->open_count = 0;
	priv->close_count = 0;
	g_mutex_unlock(&priv->mutex);
}

/**
 * dtk_null_audio_sink_set_write_limit:
 * @self: a #DtkNullAudioSink
 * @max_frames: maximum frames accepted by one non-blocking write call, or 0
 *
 * Sets a per-call write limit used to exercise partial and non-blocking write
 * paths. Non-blocking calls accept at most @max_frames frames; blocking calls
 * accept all frames.
 *
 * Since: 0.1
 */
void dtk_null_audio_sink_set_write_limit(DtkNullAudioSink *self, guint max_frames)
{
	g_return_if_fail(DTK_MEDIA_IS_NULL_AUDIO_SINK(self));
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_lock(&priv->mutex);
	priv->write_limit = max_frames;
	g_mutex_unlock(&priv->mutex);
}

/**
 * dtk_null_audio_sink_set_latency_us:
 * @self: a #DtkNullAudioSink
 * @latency_us: simulated latency reported by dtk_audio_sink_get_latency_us()
 *
 * Sets the simulated output latency.
 *
 * Since: 0.1
 */
void dtk_null_audio_sink_set_latency_us(DtkNullAudioSink *self, guint latency_us)
{
	g_return_if_fail(DTK_MEDIA_IS_NULL_AUDIO_SINK(self));
	DtkNullAudioSinkPrivate *priv = null_sink_get_priv(self);
	g_mutex_lock(&priv->mutex);
	priv->latency_us = latency_us;
	g_mutex_unlock(&priv->mutex);
}

/* --- backend registry ---------------------------------------------------- */

static const gchar *supported_backends[5];
static guint supported_count;

static void init_supported_backends(void)
{
	if (supported_count > 0)
		return;
#ifdef DTK_MEDIA_HAVE_PIPEWIRE
	supported_backends[supported_count++] = "pipewire";
#endif
#ifdef DTK_MEDIA_HAVE_ALSA
	supported_backends[supported_count++] = "alsa";
#endif
	supported_backends[supported_count++] = "null";
	supported_backends[supported_count] = NULL;
}

/**
 * dtk_audio_sink_get_supported_backends:
 *
 * Returns the backend identifiers compiled into the library, in default
 * preference order, terminated by %NULL. "null" is always present.
 *
 * Returns: (transfer none) (array zero-terminated=1): static string array
 *
 * Since: 0.1
 */
const gchar *const *dtk_audio_sink_get_supported_backends(void)
{
	init_supported_backends();
	return supported_backends;
}

/**
 * dtk_audio_sink_backend_is_supported:
 * @backend: backend identifier
 *
 * Returns: %TRUE if @backend is compiled into the library
 *
 * Since: 0.1
 */
gboolean dtk_audio_sink_backend_is_supported(const gchar *backend)
{
	if (!backend)
		return FALSE;
	const gchar *const *list = dtk_audio_sink_get_supported_backends();
	for (guint i = 0; list[i]; i++) {
		if (strcmp(list[i], backend) == 0)
			return TRUE;
	}
	return FALSE;
}

/**
 * dtk_audio_sink_new_for_backend:
 * @backend: "null", "alsa" or "pipewire"
 * @error: (nullable): return location for a #GError
 *
 * Creates a sink for the named backend. The sink is returned closed; call
 * dtk_audio_sink_open() afterwards. If the backend is not compiled in,
 * %DTK_MEDIA_ERROR_NO_BACKEND is returned.
 *
 * Returns: (transfer full) (nullable): a new #DtkAudioSink, or %NULL on error
 *
 * Since: 0.1
 */
DtkAudioSink *dtk_audio_sink_new_for_backend(const gchar *backend, GError **error)
{
	if (!backend) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_ARGUMENT,
		                    "Backend name must not be NULL");
		return NULL;
	}
	if (strcmp(backend, "null") == 0)
		return dtk_null_audio_sink_new();
#ifdef DTK_MEDIA_HAVE_ALSA
	if (strcmp(backend, "alsa") == 0)
		return dtk_alsa_audio_sink_new();
#endif
#ifdef DTK_MEDIA_HAVE_PIPEWIRE
	if (strcmp(backend, "pipewire") == 0)
		return dtk_pipewire_audio_sink_new();
#endif
	g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_NO_BACKEND,
	            "Audio backend '%s' is not available in this build", backend);
	return NULL;
}

#ifdef DTK_MEDIA_HAVE_PIPEWIRE
static gboolean pipewire_runtime_present(void)
{
	const gchar *runtime = g_getenv("PIPEWIRE_RUNTIME_DIR");
	if (!runtime || !*runtime)
		runtime = g_getenv("XDG_RUNTIME_DIR");
	if (!runtime || !*runtime)
		return FALSE;
	gchar *path = g_build_filename(runtime, "pipewire-0", NULL);
	gboolean exists = g_file_test(path, G_FILE_TEST_EXISTS);
	g_free(path);
	return exists;
}
#endif

#ifdef DTK_MEDIA_HAVE_ALSA
static gboolean alsa_device_present(void)
{
	gchar *contents = NULL;
	gsize len = 0;
	if (g_file_test("/dev/snd", G_FILE_TEST_EXISTS))
		return TRUE;
	if (g_file_get_contents("/proc/asound/cards", &contents, &len, NULL)) {
		g_strstrip(contents);
		gboolean present = len > 0 && contents[0] != '\0';
		g_free(contents);
		return present;
	}
	return FALSE;
}
#endif

/**
 * dtk_audio_sink_new_default:
 * @error: (nullable): return location for a #GError
 *
 * Creates the default sink. Selection policy is deterministic:
 *
 * 1. If the %DTK_AUDIO_BACKEND environment variable is set, that backend is
 *    used strictly; an unknown or unavailable backend is an error.
 * 2. Otherwise PipeWire is chosen when compiled in and a PipeWire runtime
 *    socket is present, then ALSA when compiled in and a sound card or
 *    /dev/snd is present, and finally the "null" sink.
 *
 * The returned sink is not opened; opening may still fail (for example when a
 * PipeWire server refuses the connection) and callers can fall back to
 * dtk_audio_sink_new_for_backend("null", NULL).
 *
 * Returns: (transfer full) (nullable): a new #DtkAudioSink, or %NULL on error
 *
 * Since: 0.1
 */
DtkAudioSink *dtk_audio_sink_new_default(GError **error)
{
	const gchar *env = g_getenv("DTK_AUDIO_BACKEND");
	if (env && *env) {
		if (!dtk_audio_sink_backend_is_supported(env)) {
			g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_NO_BACKEND,
			            "DTK_AUDIO_BACKEND='%s' is not available in this build", env);
			return NULL;
		}
		return dtk_audio_sink_new_for_backend(env, error);
	}
#ifdef DTK_MEDIA_HAVE_PIPEWIRE
	if (pipewire_runtime_present())
		return dtk_pipewire_audio_sink_new();
#endif
#ifdef DTK_MEDIA_HAVE_ALSA
	if (alsa_device_present())
		return dtk_alsa_audio_sink_new();
#endif
	return dtk_null_audio_sink_new();
}
