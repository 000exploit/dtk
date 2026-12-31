/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — audio output sink abstraction and backends.
 */
#ifndef __DTK_MEDIA_SINK_H__
#define __DTK_MEDIA_SINK_H__

#include <dtk-media/dtk-media-types.h>

G_BEGIN_DECLS

/**
 * SECTION:dtk-media-sink
 * @title: DtkAudioSink
 * @short_description: Audio output sink base class and backends
 *
 * #DtkAudioSink is a derivable GObject base class for PCM audio output.
 * Backends included in libdtk-media are "null" (always available, used for
 * tests and headless operation), "alsa" (libasound) and "pipewire"
 * (libpipewire-0.3). The audio backend is selected explicitly with
 * dtk_audio_sink_new_for_backend() or automatically with
 * dtk_audio_sink_new_default().
 *
 * A sink is opened with a fixed sample rate, channel count and sample format
 * (host-endian interleaved S16 or F32). Writes may block (default) or be
 * non-blocking, in which case a partial frame count (possibly 0) is returned
 * when the backend cannot accept more data immediately. The null backend
 * keeps counters and simulated latency for deterministic tests.
 *
 * Threading: calls that operate on one sink (open/write/drain/close) should be
 * serialized by the caller; a dedicated playback thread performing writes
 * while another thread controls it must stop writes before closing. Backend
 * callbacks never take GLib locks (PipeWire uses its own pthread mutex/cond).
 */

/**
 * DTK_MEDIA_TYPE_AUDIO_SINK:
 *
 * Gets the #GType of #DtkAudioSink.
 *
 * Since: 0.1
 */
#define DTK_MEDIA_TYPE_AUDIO_SINK (dtk_audio_sink_get_type())
/**
 * dtk_audio_sink_get_type:
 *
 * Returns the #GType identifier for #DtkAudioSink.
 *
 * Returns: the #GType of #DtkAudioSink
 *
 * Since: 0.1
 */
DTK_MEDIA_API GType dtk_audio_sink_get_type(void);
/**
 * DtkAudioSink:
 *
 * Base class for PCM audio output sinks.
 *
 * Since: 0.1
 */
G_DECLARE_DERIVABLE_TYPE(DtkAudioSink, dtk_audio_sink, DTK_MEDIA, AUDIO_SINK, GObject)

/**
 * DtkAudioSinkClass:
 * @parent_class: parent class
 * @open: opens the backend with the given format and sample rate
 * @close: closes the backend, releasing resources
 * @is_open: reports whether the backend is open
 * @write: submits up to @n_frames PCM frames, returning accepted frames
 * @drain: blocks until submitted audio has been consumed
 * @pause: pauses or resumes playback if supported
 * @flush: discards queued audio if supported
 * @get_latency_us: returns the current output latency in microseconds
 * @get_backend_name: returns the static backend identifier
 * @padding: reserved for future expansion
 *
 * Virtual table of #DtkAudioSink. Subclasses implement the audio backend and
 * are used through the public wrapper methods.
 *
 * Since: 0.1
 */
struct _DtkAudioSinkClass {
	GObjectClass parent_class;
	gboolean (*open)(DtkAudioSink *self, guint sample_rate, guint channels,
	                 DtkMediaSampleFormat format, GError **error);
	void (*close)(DtkAudioSink *self);
	gboolean (*is_open)(DtkAudioSink *self);
	gssize (*write)(DtkAudioSink *self, gconstpointer data, gsize n_frames,
	                gboolean blocking, GError **error);
	gboolean (*drain)(DtkAudioSink *self, GError **error);
	gboolean (*pause)(DtkAudioSink *self, gboolean paused, GError **error);
	gboolean (*flush)(DtkAudioSink *self);
	guint (*get_latency_us)(DtkAudioSink *self);
	const gchar *(*get_backend_name)(DtkAudioSink *self);
	gpointer padding[8];
};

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
DTK_MEDIA_API gboolean dtk_audio_sink_open(DtkAudioSink *self,
                                         guint sample_rate,
                                         guint channels,
                                         DtkMediaSampleFormat format,
                                         GError **error);

/**
 * dtk_audio_sink_close:
 * @self: a #DtkAudioSink
 *
 * Closes the sink, dropping any queued audio. Safe to call when already
 * closed.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_audio_sink_close(DtkAudioSink *self);

/**
 * dtk_audio_sink_is_open:
 * @self: a #DtkAudioSink
 *
 * Returns: %TRUE if the sink is open
 *
 * Since: 0.1
 */
DTK_MEDIA_API gboolean dtk_audio_sink_is_open(DtkAudioSink *self);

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
DTK_MEDIA_API gssize dtk_audio_sink_write(DtkAudioSink *self,
                                        gconstpointer data,
                                        gsize n_frames,
                                        gboolean blocking,
                                        GError **error);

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
DTK_MEDIA_API gboolean dtk_audio_sink_write_all(DtkAudioSink *self,
                                              gconstpointer data,
                                              gsize n_frames,
                                              GCancellable *cancellable,
                                              GError **error);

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
DTK_MEDIA_API gboolean dtk_audio_sink_drain(DtkAudioSink *self, GError **error);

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
DTK_MEDIA_API gboolean dtk_audio_sink_pause(DtkAudioSink *self,
                                          gboolean paused,
                                          GError **error);

/**
 * dtk_audio_sink_flush:
 * @self: a #DtkAudioSink
 *
 * Discards all queued audio without closing the device.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_audio_sink_flush(DtkAudioSink *self);

/**
 * dtk_audio_sink_get_latency_us:
 * @self: a #DtkAudioSink
 *
 * Returns: estimated output latency in microseconds (0 if unknown)
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_audio_sink_get_latency_us(DtkAudioSink *self);

/**
 * dtk_audio_sink_get_backend_name:
 * @self: a #DtkAudioSink
 *
 * Returns: (transfer none): static backend identifier ("null", "alsa", "pipewire")
 *
 * Since: 0.1
 */
DTK_MEDIA_API const gchar *dtk_audio_sink_get_backend_name(DtkAudioSink *self);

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
DTK_MEDIA_API void dtk_audio_sink_set_device(DtkAudioSink *self, const gchar *device);

/**
 * dtk_audio_sink_get_device:
 * @self: a #DtkAudioSink
 *
 * Returns: (transfer none) (nullable): configured device hint, or %NULL
 *
 * Since: 0.1
 */
DTK_MEDIA_API const gchar *dtk_audio_sink_get_device(DtkAudioSink *self);

/**
 * dtk_audio_sink_get_sample_rate:
 * @self: a #DtkAudioSink
 *
 * Returns: configured sample rate in Hz, or 0 when closed
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_audio_sink_get_sample_rate(DtkAudioSink *self);

/**
 * dtk_audio_sink_get_channels:
 * @self: a #DtkAudioSink
 *
 * Returns: configured channel count, or 0 when closed
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_audio_sink_get_channels(DtkAudioSink *self);

/**
 * dtk_audio_sink_get_format:
 * @self: a #DtkAudioSink
 *
 * Returns: configured PCM sample format
 *
 * Since: 0.1
 */
DTK_MEDIA_API DtkMediaSampleFormat dtk_audio_sink_get_format(DtkAudioSink *self);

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
DTK_MEDIA_API const gchar *const *dtk_audio_sink_get_supported_backends(void);

/**
 * dtk_audio_sink_backend_is_supported:
 * @backend: backend identifier
 *
 * Returns: %TRUE if @backend is compiled into the library
 *
 * Since: 0.1
 */
DTK_MEDIA_API gboolean dtk_audio_sink_backend_is_supported(const gchar *backend);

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
DTK_MEDIA_API DtkAudioSink *dtk_audio_sink_new_for_backend(const gchar *backend, GError **error);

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
DTK_MEDIA_API DtkAudioSink *dtk_audio_sink_new_default(GError **error);

/**
 * DTK_MEDIA_TYPE_NULL_AUDIO_SINK:
 *
 * Gets the #GType of #DtkNullAudioSink.
 *
 * Since: 0.1
 */
#define DTK_MEDIA_TYPE_NULL_AUDIO_SINK (dtk_null_audio_sink_get_type())
/**
 * dtk_null_audio_sink_get_type:
 *
 * Returns the #GType identifier for #DtkNullAudioSink.
 *
 * Returns: the #GType of #DtkNullAudioSink
 *
 * Since: 0.1
 */
DTK_MEDIA_API GType dtk_null_audio_sink_get_type(void);
/**
 * DtkNullAudioSink:
 *
 * Null audio sink with statistics for tests. It accepts any amount of PCM
 * without hardware, counts the data written, simulates a configurable latency
 * and can limit the number of frames accepted per non-blocking write. It is
 * always available and is used for headless operation and deterministic tests.
 *
 * Since: 0.1
 */
G_DECLARE_FINAL_TYPE(DtkNullAudioSink, dtk_null_audio_sink, DTK_MEDIA, NULL_AUDIO_SINK, DtkAudioSink)

/**
 * dtk_null_audio_sink_new:
 *
 * Creates a new null audio sink.
 *
 * Returns: (transfer full): a new #DtkNullAudioSink
 *
 * Since: 0.1
 */
DTK_MEDIA_API DtkAudioSink *dtk_null_audio_sink_new(void);

/**
 * dtk_null_audio_sink_get_frames_written:
 * @self: a #DtkNullAudioSink
 *
 * Returns: total number of frames accepted since the last reset
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint64 dtk_null_audio_sink_get_frames_written(DtkNullAudioSink *self);

/**
 * dtk_null_audio_sink_get_bytes_written:
 * @self: a #DtkNullAudioSink
 *
 * Returns: total number of bytes accepted since the last reset
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint64 dtk_null_audio_sink_get_bytes_written(DtkNullAudioSink *self);

/**
 * dtk_null_audio_sink_get_drain_count:
 * @self: a #DtkNullAudioSink
 *
 * Returns: number of successful drain calls since the last reset
 *
 * Since: 0.1
 */
DTK_MEDIA_API guint dtk_null_audio_sink_get_drain_count(DtkNullAudioSink *self);

/**
 * dtk_null_audio_sink_reset_stats:
 * @self: a #DtkNullAudioSink
 *
 * Resets write counters and call counts.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_null_audio_sink_reset_stats(DtkNullAudioSink *self);

/**
 * dtk_null_audio_sink_set_write_limit:
 * @self: a #DtkNullAudioSink
 * @max_frames: maximum frames accepted by one write call, or 0 for unlimited
 *
 * Sets a per-call write limit used to exercise partial and non-blocking write
 * paths. Each call accepts at most @max_frames frames.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_null_audio_sink_set_write_limit(DtkNullAudioSink *self, guint max_frames);

/**
 * dtk_null_audio_sink_set_latency_us:
 * @self: a #DtkNullAudioSink
 * @latency_us: simulated latency reported by dtk_audio_sink_get_latency_us()
 *
 * Sets the simulated output latency.
 *
 * Since: 0.1
 */
DTK_MEDIA_API void dtk_null_audio_sink_set_latency_us(DtkNullAudioSink *self, guint latency_us);

G_END_DECLS

#endif /* __DTK_MEDIA_SINK_H__ */
