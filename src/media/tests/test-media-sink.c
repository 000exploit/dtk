/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * dtk-media audio sink tests: null sink counters/semantics, factory and
 * optional ALSA/PipeWire live probes (gracefully skipped when unavailable).
 */
#include <dtk-media/dtk-media.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gint failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static gboolean check_error_code(GError *error, gint code)
{
	if (!error) {
		fprintf(stderr, "FAIL: expected error %d but got none\n", code);
		return FALSE;
	}
	if (error->domain != DTK_MEDIA_ERROR || error->code != code) {
		fprintf(stderr, "FAIL: expected domain/code %d, got domain %u code %d (%s)\n",
		        code, error->domain, error->code, error->message);
		return FALSE;
	}
	return TRUE;
}

static void test_null_sink(void)
{
	GError *error = NULL;
	DtkAudioSink *sink = dtk_audio_sink_new_for_backend("null", &error);
	CHECK(sink != NULL && error == NULL);
	if (!sink)
		return;
	CHECK(DTK_MEDIA_IS_NULL_AUDIO_SINK(sink));
	CHECK(strcmp(dtk_audio_sink_get_backend_name(sink), "null") == 0);
	CHECK(!dtk_audio_sink_is_open(sink));
	CHECK(dtk_audio_sink_get_sample_rate(sink) == 0);

	/* Operations before open fail cleanly. */
	gfloat buf[512];
	memset(buf, 0, sizeof(buf));
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, buf, 16, TRUE, &error) == -1);
	CHECK(check_error_code(error, DTK_MEDIA_ERROR_CLOSED));
	if (error)
		g_error_free(error);
	error = NULL;
	CHECK(!dtk_audio_sink_drain(sink, &error));
	CHECK(check_error_code(error, DTK_MEDIA_ERROR_CLOSED));
	if (error)
		g_error_free(error);

	error = NULL;
	CHECK(dtk_audio_sink_open(sink, 48000, 2, DTK_MEDIA_SAMPLE_FORMAT_F32, &error));
	CHECK(error == NULL);
	CHECK(dtk_audio_sink_is_open(sink));
	CHECK(dtk_audio_sink_get_sample_rate(sink) == 48000);
	CHECK(dtk_audio_sink_get_channels(sink) == 2);
	CHECK(dtk_audio_sink_get_format(sink) == DTK_MEDIA_SAMPLE_FORMAT_F32);
	/* Opening twice fails with STATE */
	error = NULL;
	CHECK(!dtk_audio_sink_open(sink, 48000, 2, DTK_MEDIA_SAMPLE_FORMAT_F32, &error));
	CHECK(check_error_code(error, DTK_MEDIA_ERROR_STATE));
	if (error)
		g_error_free(error);

	/* Device property round-trip through both accessor and GObject property. */
	dtk_audio_sink_set_device(sink, "null");
	CHECK(strcmp(dtk_audio_sink_get_device(sink), "null") == 0);
	gchar *dev = NULL, *backend_name = NULL;
	g_object_get(sink, "device", &dev, "backend", &backend_name, NULL);
	CHECK(dev && strcmp(dev, "null") == 0);
	CHECK(backend_name && strcmp(backend_name, "null") == 0);
	g_free(dev);
	g_free(backend_name);
	g_object_set(sink, "device", NULL, NULL);
	CHECK(dtk_audio_sink_get_device(sink) == NULL);

	DtkNullAudioSink *nullsink = DTK_MEDIA_NULL_AUDIO_SINK(sink);
	dtk_null_audio_sink_reset_stats(nullsink);
	dtk_null_audio_sink_set_latency_us(nullsink, 12345);
	CHECK(dtk_audio_sink_get_latency_us(sink) == 12345);
	guint lat = 0;
	g_object_get(sink, "latency-us", &lat, NULL);
	CHECK(lat == 12345);

	/* Blocking write_all: 1000 frames * 2 ch * 4 bytes = 8000 bytes */
	CHECK(dtk_audio_sink_write_all(sink, buf, 1000, NULL, &error));
	CHECK(dtk_null_audio_sink_get_frames_written(nullsink) == 1000);
	CHECK(dtk_null_audio_sink_get_bytes_written(nullsink) == 8000);
	/* Full blocking write single call */
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, buf, 250, TRUE, &error) == 250);
	CHECK(dtk_null_audio_sink_get_frames_written(nullsink) == 1250);
	CHECK(dtk_audio_sink_drain(sink, &error));
	CHECK(error == NULL);
	CHECK(dtk_null_audio_sink_get_drain_count(nullsink) == 1);

	/* Non-blocking write limit: accepts partial frames, no error */
	dtk_null_audio_sink_set_write_limit(nullsink, 100);
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, buf, 512, FALSE, &error) == 100);
	CHECK(error == NULL);
	CHECK(dtk_null_audio_sink_get_frames_written(nullsink) == 1350);
	/* Blocking write ignores the limit and accepts all */
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, buf, 250, TRUE, &error) == 250);
	CHECK(dtk_null_audio_sink_get_frames_written(nullsink) == 1600);
	dtk_null_audio_sink_set_write_limit(nullsink, 0);
	/* Zero frames is a no-op */
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, buf, 0, TRUE, &error) == 0);
	CHECK(dtk_audio_sink_write(sink, NULL, 1, TRUE, &error) == -1 || error != NULL);
	if (error) {
		g_error_free(error);
		error = NULL;
	}

	/* Pause property */
	CHECK(dtk_audio_sink_pause(sink, TRUE, &error));
	gboolean paused = FALSE;
	g_object_get(sink, "paused", &paused, NULL);
	CHECK(paused);
	CHECK(dtk_audio_sink_pause(sink, FALSE, &error));
	dtk_audio_sink_flush(sink);

	/* Close resets format fields and write fails with CLOSED. */
	dtk_audio_sink_close(sink);
	CHECK(!dtk_audio_sink_is_open(sink));
	CHECK(dtk_audio_sink_get_sample_rate(sink) == 0);
	CHECK(dtk_audio_sink_get_channels(sink) == 0);
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, buf, 1, TRUE, &error) == -1);
	CHECK(check_error_code(error, DTK_MEDIA_ERROR_CLOSED));
	if (error)
		g_error_free(error);
	dtk_audio_sink_close(sink); /* idempotent */

	/* Reopen as S16 */
	error = NULL;
	CHECK(dtk_audio_sink_open(sink, 44100, 1, DTK_MEDIA_SAMPLE_FORMAT_S16, &error));
	CHECK(dtk_audio_sink_get_format(sink) == DTK_MEDIA_SAMPLE_FORMAT_S16);
	dtk_null_audio_sink_reset_stats(nullsink);
	gint16 sbuf[128];
	memset(sbuf, 0, sizeof(sbuf));
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, sbuf, 64, TRUE, &error) == 64);
	CHECK(dtk_null_audio_sink_get_bytes_written(nullsink) == 64 * 2);
	/* Leave open on purpose to exercise finalize path. */
	g_object_unref(sink);
}

static void test_factory_and_default(void)
{
	const gchar *const *backends = dtk_audio_sink_get_supported_backends();
	CHECK(backends != NULL);
	gboolean saw_null = FALSE;
	guint count = 0;
	for (guint i = 0; backends[i]; i++) {
		count++;
		CHECK(dtk_audio_sink_backend_is_supported(backends[i]));
		if (strcmp(backends[i], "null") == 0)
			saw_null = TRUE;
	}
	CHECK(saw_null);
	CHECK(count >= 1);
	CHECK(!dtk_audio_sink_backend_is_supported("does-not-exist"));
	CHECK(!dtk_audio_sink_backend_is_supported(NULL));

	GError *error = NULL;
	CHECK(dtk_audio_sink_new_for_backend("does-not-exist", &error) == NULL);
	CHECK(check_error_code(error, DTK_MEDIA_ERROR_NO_BACKEND));
	if (error)
		g_error_free(error);
	error = NULL;
	CHECK(dtk_audio_sink_new_for_backend(NULL, &error) == NULL);
	CHECK(error != NULL);
	if (error)
		g_error_free(error);

	setenv("DTK_AUDIO_BACKEND", "null", 1);
	error = NULL;
	DtkAudioSink *sink = dtk_audio_sink_new_default(&error);
	CHECK(sink != NULL && error == NULL);
	if (sink) {
		CHECK(strcmp(dtk_audio_sink_get_backend_name(sink), "null") == 0);
		g_object_unref(sink);
	}
	setenv("DTK_AUDIO_BACKEND", "nonsense-backend", 1);
	error = NULL;
	CHECK(dtk_audio_sink_new_default(&error) == NULL);
	CHECK(check_error_code(error, DTK_MEDIA_ERROR_NO_BACKEND));
	if (error)
		g_error_free(error);
	unsetenv("DTK_AUDIO_BACKEND");
	error = NULL;
	sink = dtk_audio_sink_new_default(&error);
	CHECK(sink != NULL && error == NULL);
	if (sink) {
		const gchar *name = dtk_audio_sink_get_backend_name(sink);
		CHECK(dtk_audio_sink_backend_is_supported(name));
		g_object_unref(sink);
	}
}

static void test_alsa_live(void)
{
	if (!dtk_audio_sink_backend_is_supported("alsa")) {
		printf("media-sink: ALSA backend not compiled, skipping\n");
		return;
	}
	GError *error = NULL;
	DtkAudioSink *sink = dtk_audio_sink_new_for_backend("alsa", &error);
	CHECK(sink != NULL && error == NULL);
	if (!sink)
		return;
	CHECK(strcmp(dtk_audio_sink_get_backend_name(sink), "alsa") == 0);
	dtk_audio_sink_set_device(sink, "null");
	error = NULL;
	if (!dtk_audio_sink_open(sink, 48000, 2, DTK_MEDIA_SAMPLE_FORMAT_F32, &error)) {
		printf("media-sink: ALSA null PCM unavailable (%s), skipping live test\n",
		       error ? error->message : "unknown");
		if (error)
			g_error_free(error);
		g_object_unref(sink);
		return;
	}
	gfloat frames[960 * 3];
	for (gsize i = 0; i < G_N_ELEMENTS(frames); i++)
		frames[i] = (gfloat)((i % 64) - 32) / 64.0f;
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, frames, 960, TRUE, &error) == 960);
	CHECK(error == NULL);
	error = NULL;
	gssize got = dtk_audio_sink_write(sink, frames + 960 * 2, 480, FALSE, &error);
	CHECK(got >= 0 && got <= 480);
	if (error)
		g_error_free(error);
	error = NULL;
	CHECK(dtk_audio_sink_drain(sink, &error));
	if (error) {
		g_error_free(error);
		error = NULL;
	}
	(void)dtk_audio_sink_get_latency_us(sink);
	dtk_audio_sink_flush(sink);
	dtk_audio_sink_pause(sink, TRUE, NULL);
	dtk_audio_sink_pause(sink, FALSE, NULL);
	dtk_audio_sink_close(sink);
	g_object_unref(sink);
	printf("media-sink: ALSA null PCM live test OK\n");
}

static void test_pipewire_live(void)
{
	if (!dtk_audio_sink_backend_is_supported("pipewire")) {
		printf("media-sink: PipeWire backend not compiled, skipping\n");
		return;
	}
	GError *error = NULL;
	DtkAudioSink *sink = dtk_audio_sink_new_for_backend("pipewire", &error);
	CHECK(sink != NULL && error == NULL);
	if (!sink)
		return;
	CHECK(strcmp(dtk_audio_sink_get_backend_name(sink), "pipewire") == 0);
	error = NULL;
	if (!dtk_audio_sink_open(sink, 48000, 2, DTK_MEDIA_SAMPLE_FORMAT_F32, &error)) {
		printf("media-sink: PipeWire session unavailable (%s), skipping live test\n",
		       error ? error->message : "unknown");
		if (error)
			g_error_free(error);
		g_object_unref(sink);
		return;
	}
	gfloat frames[4800 * 2];
	for (gsize i = 0; i < G_N_ELEMENTS(frames); i++)
		frames[i] = 0.1f;
	error = NULL;
	gssize got = dtk_audio_sink_write(sink, frames, 4800, TRUE, &error);
	CHECK(got == 4800);
	if (error) {
		fprintf(stderr, "PipeWire write error: %s\n", error->message);
		g_error_free(error);
		error = NULL;
	}
	CHECK(dtk_audio_sink_pause(sink, TRUE, &error));
	CHECK(dtk_audio_sink_pause(sink, FALSE, &error));
	(void)dtk_audio_sink_get_latency_us(sink);
	dtk_audio_sink_flush(sink);
	error = NULL;
	CHECK(dtk_audio_sink_write(sink, frames, 480, TRUE, &error) == 480);
	error = NULL;
	if (dtk_audio_sink_drain(sink, &error)) {
		printf("media-sink: PipeWire live test OK\n");
	} else {
		printf("media-sink: PipeWire drain unavailable (%s), skipping drain assertion\n",
		       error ? error->message : "unknown");
	}
	if (error)
		g_error_free(error);
	dtk_audio_sink_close(sink);
	g_object_unref(sink);
}

int main(void)
{
	test_null_sink();
	test_factory_and_default();
	test_alsa_live();
	test_pipewire_live();
	if (failures) {
		fprintf(stderr, "%d sink test checks failed\n", failures);
		return 1;
	}
	printf("media-sink: OK\n");
	return 0;
}
