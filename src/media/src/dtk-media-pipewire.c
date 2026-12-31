/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — PipeWire audio sink backend (libpipewire-0.3, native pw_stream).
 *
 * The sink owns a private pw_thread_loop, a pw_context/core and one output
 * pw_stream connected to the default device (or a PW_KEY_TARGET_OBJECT hint
 * from the "device" property). Callers write PCM into a ring buffer; the
 * stream process callback drains it into PipeWire buffers (filling silence on
 * underrun). A pthread mutex/cond pair protects the ring across the writer and
 * the PipeWire loop thread; no GLib locks are taken in the process callback.
 */
#include "dtk-media-private.h"

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <spa/param/audio/raw.h>
#include <spa/utils/hook.h>

#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <time.h>

typedef struct {
	DtkAudioSink parent_instance;
} DtkPipeWireAudioSink;

typedef struct {
	DtkAudioSinkClass parent_class;
} DtkPipeWireAudioSinkClass;

typedef struct {
	struct pw_thread_loop *loop;
	struct pw_context *context;
	struct pw_core *core;
	struct pw_stream *stream;
	struct spa_hook stream_listener;
	gboolean loop_started;

	guint sample_rate;
	guint channels;
	gsize bytes_per_frame;

	pthread_mutex_t lock;
	pthread_cond_t cond;
	guint8 *ring;
	gsize capacity_frames;
	gsize ring_head;
	gsize ring_tail;
	gsize ring_count;
	guint64 total_written;
	guint64 total_consumed;
	guint64 process_calls;
	guint64 silence_frames;
	guint32 last_buffer_frames;

	enum pw_stream_state stream_state;
	gboolean stream_error;
	gchar error_msg[256];
} DtkPipeWireAudioSinkPrivate;

GType dtk_pipewire_audio_sink_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(DtkPipeWireAudioSink, dtk_pipewire_audio_sink,
                           DTK_MEDIA_TYPE_AUDIO_SINK)

static DtkPipeWireAudioSinkPrivate *pw_get_priv(DtkAudioSink *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
	                                   dtk_pipewire_audio_sink_get_type());
}

static void timespec_add_ms(struct timespec *ts, gint64 ms)
{
	clock_gettime(CLOCK_REALTIME, ts);
	ts->tv_sec += ms / 1000;
	ts->tv_nsec += (ms % 1000) * 1000000L;
	if (ts->tv_nsec >= 1000000000L) {
		ts->tv_sec++;
		ts->tv_nsec -= 1000000000L;
	}
}

static void pw_state_changed(void *data, enum pw_stream_state old,
                             enum pw_stream_state state, const char *error)
{
	DtkPipeWireAudioSinkPrivate *priv = data;
	(void)old;
	pthread_mutex_lock(&priv->lock);
	priv->stream_state = state;
	if (state == PW_STREAM_STATE_ERROR) {
		priv->stream_error = TRUE;
		g_strlcpy(priv->error_msg, error ? error : "PipeWire stream error",
		          sizeof(priv->error_msg));
	}
	pthread_cond_broadcast(&priv->cond);
	pthread_mutex_unlock(&priv->lock);
}

static void pw_process(void *data)
{
	DtkPipeWireAudioSinkPrivate *priv = data;
	struct pw_stream *stream = priv->stream;
	if (!stream)
		return;
	struct pw_buffer *b = pw_stream_dequeue_buffer(stream);
	if (!b)
		return;
	struct spa_buffer *buf = b->buffer;
	if (!buf || buf->n_datas < 1 || !buf->datas[0].data || !buf->datas[0].chunk) {
		pw_stream_queue_buffer(stream, b);
		return;
	}
	gsize stride = priv->bytes_per_frame;
	guint32 max_frames = stride ? (guint32)(buf->datas[0].maxsize / stride) : 0;
	if (b->requested > 0 && b->requested < max_frames)
		max_frames = (guint32)b->requested;
	guint8 *dst = buf->datas[0].data;
	guint32 copied = 0;

	pthread_mutex_lock(&priv->lock);
	if (priv->ring_count > 0 && max_frames > 0 && priv->ring) {
		copied = (guint32)MIN((gsize)max_frames, priv->ring_count);
		gsize first = MIN((gsize)copied, priv->capacity_frames - priv->ring_head);
		memcpy(dst, priv->ring + priv->ring_head * stride, first * stride);
		if (copied > first)
			memcpy(dst + first * stride, priv->ring, (copied - first) * stride);
		priv->ring_head = (priv->ring_head + copied) % priv->capacity_frames;
		priv->ring_count -= copied;
		priv->total_consumed += copied;
	}
	if (copied < max_frames)
		memset(dst + (gsize)copied * stride, 0, (gsize)(max_frames - copied) * stride);
	priv->last_buffer_frames = max_frames;
	priv->process_calls++;
	priv->silence_frames += max_frames - copied;
	pthread_cond_broadcast(&priv->cond);
	pthread_mutex_unlock(&priv->lock);

	buf->datas[0].chunk->offset = 0;
	buf->datas[0].chunk->stride = (gint32)stride;
	buf->datas[0].chunk->size = (guint32)((gsize)max_frames * stride);
	b->size = max_frames;
	pw_stream_queue_buffer(stream, b);
}

static const struct pw_stream_events stream_events = {
	PW_VERSION_STREAM_EVENTS,
	.state_changed = pw_state_changed,
	.process = pw_process,
};

/* Must be called with no PipeWire lock held. */
static void pw_sink_teardown(DtkPipeWireAudioSinkPrivate *priv)
{
	if (priv->stream) {
		if (priv->loop)
			pw_thread_loop_lock(priv->loop);
		spa_hook_remove(&priv->stream_listener);
		pw_stream_destroy(priv->stream);
		priv->stream = NULL;
		if (priv->loop)
			pw_thread_loop_unlock(priv->loop);
	}
	if (priv->context) {
		pw_context_destroy(priv->context);
		priv->context = NULL;
		priv->core = NULL;
	}
	if (priv->loop) {
		if (priv->loop_started) {
			pw_thread_loop_stop(priv->loop);
			priv->loop_started = FALSE;
		}
		pw_thread_loop_destroy(priv->loop);
		priv->loop = NULL;
	}
	g_free(priv->ring);
	priv->ring = NULL;
	priv->capacity_frames = 0;
	priv->ring_head = priv->ring_tail = priv->ring_count = 0;
}

static gboolean pw_sink_open(DtkAudioSink *self, guint sample_rate, guint channels,
                             DtkMediaSampleFormat format, GError **error)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	gsize bps = dtk_media_sample_format_get_bytes_per_sample(format);

	pthread_mutex_lock(&priv->lock);
	priv->sample_rate = sample_rate;
	priv->channels = channels;
	priv->bytes_per_frame = channels * bps;
	priv->ring_head = priv->ring_tail = priv->ring_count = 0;
	priv->total_written = priv->total_consumed = 0;
	priv->process_calls = 0;
	priv->silence_frames = 0;
	priv->last_buffer_frames = 0;
	priv->stream_error = FALSE;
	priv->error_msg[0] = '\0';
	priv->stream_state = PW_STREAM_STATE_UNCONNECTED;
	priv->capacity_frames = sample_rate;
	if (priv->capacity_frames < 4096)
		priv->capacity_frames = 4096;
	if (priv->capacity_frames > 96000)
		priv->capacity_frames = 96000;
	pthread_mutex_unlock(&priv->lock);

	priv->ring = g_malloc0(priv->capacity_frames * priv->bytes_per_frame);

	int argc = 0;
	char **argv = NULL;
	pw_init(&argc, &argv);

	priv->loop = pw_thread_loop_new("dtk-media", NULL);
	if (!priv->loop) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to create PipeWire thread loop");
		goto fail;
	}
	pw_thread_loop_lock(priv->loop);
	priv->context = pw_context_new(pw_thread_loop_get_loop(priv->loop), NULL, 0);
	if (!priv->context) {
		pw_thread_loop_unlock(priv->loop);
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to create PipeWire context: %s", g_strerror(errno));
		goto fail;
	}
	priv->core = pw_context_connect(priv->context, NULL, 0);
	if (!priv->core) {
		int saved = errno;
		pw_thread_loop_unlock(priv->loop);
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to connect to PipeWire daemon: %s", g_strerror(saved));
		goto fail;
	}
	struct pw_properties *props = pw_properties_new(
		PW_KEY_MEDIA_TYPE, "Audio",
		PW_KEY_MEDIA_CATEGORY, "Playback",
		PW_KEY_MEDIA_ROLE, "Music",
		PW_KEY_APP_NAME, "dtk-media",
		NULL);
	if (!props) {
		pw_thread_loop_unlock(priv->loop);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to allocate PipeWire properties");
		goto fail;
	}
	const gchar *device = dtk_audio_sink_get_device(self);
	if (device && *device)
		pw_properties_set(props, PW_KEY_TARGET_OBJECT, device);
	priv->stream = pw_stream_new(priv->core, "dtk-media", props);
	if (!priv->stream) {
		pw_thread_loop_unlock(priv->loop);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_FAILED,
		                    "Failed to create PipeWire stream");
		goto fail;
	}
	pw_stream_add_listener(priv->stream, &priv->stream_listener, &stream_events, priv);

	guint8 pod_buffer[1024];
	struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(pod_buffer, sizeof(pod_buffer));
	struct spa_audio_info_raw info;
	memset(&info, 0, sizeof(info));
	info.format = format == DTK_MEDIA_SAMPLE_FORMAT_F32
		? SPA_AUDIO_FORMAT_F32
		: SPA_AUDIO_FORMAT_S16;
	info.rate = sample_rate;
	info.channels = channels;
	const struct spa_pod *params[1];
	params[0] = spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &info);
	int res = pw_stream_connect(priv->stream, PW_DIRECTION_OUTPUT, PW_ID_ANY,
	                            PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS,
	                            params, 1);
	pw_thread_loop_unlock(priv->loop);
	if (res < 0) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to connect PipeWire stream: %s", g_strerror(-res));
		goto fail;
	}
	if (pw_thread_loop_start(priv->loop) < 0) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		                    "Failed to start PipeWire thread loop");
		goto fail;
	}
	priv->loop_started = TRUE;

	/* Wait for the stream to reach PAUSED/STREAMING or fail. */
	gboolean ready = FALSE;
	gboolean failed = FALSE;
	gchar msg[256] = { 0 };
	for (guint i = 0; i < 500; i++) {
		pthread_mutex_lock(&priv->lock);
		enum pw_stream_state st = priv->stream_state;
		failed = priv->stream_error;
		g_strlcpy(msg, priv->error_msg, sizeof(msg));
		pthread_mutex_unlock(&priv->lock);
		if (st == PW_STREAM_STATE_PAUSED || st == PW_STREAM_STATE_STREAMING) {
			ready = TRUE;
			break;
		}
		if (failed || st == PW_STREAM_STATE_ERROR)
			break;
		g_usleep(10000);
	}
	if (!ready) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "PipeWire stream failed to start: %s",
		            msg[0] ? msg : "timed out");
		goto fail;
	}
	return TRUE;

fail:
	pw_sink_teardown(priv);
	pthread_mutex_lock(&priv->lock);
	priv->sample_rate = 0;
	priv->channels = 0;
	priv->bytes_per_frame = 0;
	pthread_mutex_unlock(&priv->lock);
	return FALSE;
}

static void pw_sink_close(DtkAudioSink *self)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	if (!priv->loop) {
		g_free(priv->ring);
		priv->ring = NULL;
		return;
	}
	pw_sink_teardown(priv);
	pthread_mutex_lock(&priv->lock);
	priv->sample_rate = 0;
	priv->channels = 0;
	priv->bytes_per_frame = 0;
	priv->ring_head = priv->ring_tail = priv->ring_count = 0;
	priv->stream_state = PW_STREAM_STATE_UNCONNECTED;
	pthread_mutex_unlock(&priv->lock);
}

static gssize pw_sink_write(DtkAudioSink *self, gconstpointer data, gsize n_frames,
                            gboolean blocking, GError **error)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	if (!priv->loop || !priv->ring) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "PipeWire sink is not open");
		return -1;
	}
	const guint8 *src = data;
	gsize stride = priv->bytes_per_frame;
	gsize written = 0;
	pthread_mutex_lock(&priv->lock);
	while (written < n_frames) {
		if (priv->stream_error) {
			if (written == 0) {
				g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
				            "PipeWire stream error: %s",
				            priv->error_msg[0] ? priv->error_msg : "unknown error");
			}
			break;
		}
		gsize space = priv->capacity_frames - priv->ring_count;
		if (space == 0) {
			if (!blocking)
				break;
			struct timespec ts;
			timespec_add_ms(&ts, 5000);
			int rc = pthread_cond_timedwait(&priv->cond, &priv->lock, &ts);
			if (rc == ETIMEDOUT) {
				if (written == 0) {
					g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
					                    "Timed out waiting for PipeWire to consume audio");
					pthread_mutex_unlock(&priv->lock);
					return -1;
				}
				break;
			}
			continue;
		}
		gsize n = MIN(space, n_frames - written);
		gsize first = MIN(n, priv->capacity_frames - priv->ring_tail);
		memcpy(priv->ring + priv->ring_tail * stride, src + written * stride,
		       first * stride);
		if (n > first) {
			memcpy(priv->ring, src + (written + first) * stride,
			       (n - first) * stride);
		}
		priv->ring_tail = (priv->ring_tail + n) % priv->capacity_frames;
		priv->ring_count += n;
		priv->total_written += n;
		written += n;
		pthread_cond_broadcast(&priv->cond);
	}
	pthread_mutex_unlock(&priv->lock);
	return (gssize)written;
}

static gboolean pw_sink_drain(DtkAudioSink *self, GError **error)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	if (!priv->loop) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "PipeWire sink is not open");
		return FALSE;
	}
	pthread_mutex_lock(&priv->lock);
	struct timespec ts;
	timespec_add_ms(&ts, 5000);
	while (priv->ring_count > 0) {
		if (priv->stream_error) {
			g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
			            "PipeWire stream error: %s",
			            priv->error_msg[0] ? priv->error_msg : "unknown error");
			pthread_mutex_unlock(&priv->lock);
			return FALSE;
		}
		if (pthread_cond_timedwait(&priv->cond, &priv->lock, &ts) == ETIMEDOUT) {
			g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
			                    "Timed out draining PipeWire sink");
			pthread_mutex_unlock(&priv->lock);
			return FALSE;
		}
	}
	/* Give the last queued buffer one process cycle to finish playing. */
	guint64 seen = priv->process_calls;
	timespec_add_ms(&ts, 2000);
	while (priv->process_calls == seen && !priv->stream_error) {
		if (pthread_cond_timedwait(&priv->cond, &priv->lock, &ts) == ETIMEDOUT)
			break;
	}
	gboolean ok = !priv->stream_error;
	if (!ok)
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "PipeWire stream error: %s",
		            priv->error_msg[0] ? priv->error_msg : "unknown error");
	pthread_mutex_unlock(&priv->lock);
	return ok;
}

static gboolean pw_sink_pause(DtkAudioSink *self, gboolean paused, GError **error)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	if (!priv->loop || !priv->stream) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_CLOSED,
		                    "PipeWire sink is not open");
		return FALSE;
	}
	pw_thread_loop_lock(priv->loop);
	int res = pw_stream_set_active(priv->stream, !paused);
	pw_thread_loop_unlock(priv->loop);
	if (res < 0) {
		g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_IO,
		            "Failed to %s PipeWire stream: %s",
		            paused ? "pause" : "resume", g_strerror(-res));
		return FALSE;
	}
	return TRUE;
}

static gboolean pw_sink_flush(DtkAudioSink *self)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	if (!priv->loop)
		return FALSE;
	pthread_mutex_lock(&priv->lock);
	priv->total_consumed += priv->ring_count;
	priv->ring_head = priv->ring_tail = priv->ring_count = 0;
	pthread_cond_broadcast(&priv->cond);
	pthread_mutex_unlock(&priv->lock);
	return TRUE;
}

static guint pw_sink_latency(DtkAudioSink *self)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(self);
	pthread_mutex_lock(&priv->lock);
	guint frames = priv->last_buffer_frames;
	guint rate = priv->sample_rate;
	pthread_mutex_unlock(&priv->lock);
	if (frames == 0 || rate == 0)
		return 0;
	return (guint)((guint64)frames * 1000000 / rate);
}

static const gchar *pw_sink_backend_name(DtkAudioSink *self)
{
	(void)self;
	return "pipewire";
}

static void dtk_pipewire_audio_sink_finalize(GObject *object)
{
	DtkPipeWireAudioSink *self = (DtkPipeWireAudioSink *)object;
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(DTK_MEDIA_AUDIO_SINK(self));
	dtk_audio_sink_finalize_close(DTK_MEDIA_AUDIO_SINK(self));
	pthread_mutex_destroy(&priv->lock);
	pthread_cond_destroy(&priv->cond);
	G_OBJECT_CLASS(dtk_pipewire_audio_sink_parent_class)->finalize(object);
}

static void dtk_pipewire_audio_sink_class_init(DtkPipeWireAudioSinkClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = dtk_pipewire_audio_sink_finalize;
	DtkAudioSinkClass *sink_class = DTK_MEDIA_AUDIO_SINK_CLASS(klass);
	sink_class->open = pw_sink_open;
	sink_class->close = pw_sink_close;
	sink_class->write = pw_sink_write;
	sink_class->drain = pw_sink_drain;
	sink_class->pause = pw_sink_pause;
	sink_class->flush = pw_sink_flush;
	sink_class->get_latency_us = pw_sink_latency;
	sink_class->get_backend_name = pw_sink_backend_name;
}

static void dtk_pipewire_audio_sink_init(DtkPipeWireAudioSink *self)
{
	DtkPipeWireAudioSinkPrivate *priv = pw_get_priv(DTK_MEDIA_AUDIO_SINK(self));
	pthread_mutex_init(&priv->lock, NULL);
	pthread_cond_init(&priv->cond, NULL);
	priv->stream_state = PW_STREAM_STATE_UNCONNECTED;
}

DtkAudioSink *dtk_pipewire_audio_sink_new(void)
{
	return DTK_MEDIA_AUDIO_SINK(g_object_new(dtk_pipewire_audio_sink_get_type(), NULL));
}
