/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Standalone media test compiled against system GLib/GObject/GIO (not DTK).
 * Exercises the public headers, stream decoding, metadata/cover extraction,
 * the image decoder and the null audio sink.
 */
#include <dtk-media/dtk-media.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef DTK_MEDIA_FIXTURE_DIR
#define DTK_MEDIA_FIXTURE_DIR "tests/fixtures"
#endif

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static gchar *fixture(const gchar *name)
{
	return g_build_filename(DTK_MEDIA_FIXTURE_DIR, name, NULL);
}

static void check_stream(const gchar *file, const gchar *format, const gchar *title,
                         guint expected_covers)
{
	gchar *path = fixture(file);
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path(path, &error);
	CHECK(stream != NULL && error == NULL);
	if (!stream) {
		if (error)
			g_error_free(error);
		g_free(path);
		return;
	}
	CHECK(strcmp(dtk_media_stream_get_format(stream), format) == 0);
	CHECK(dtk_media_stream_get_sample_rate(stream) == 44100);
	CHECK(dtk_media_stream_get_channels(stream) == 2);
	CHECK(dtk_media_stream_get_duration_us(stream) > 400000);
	CHECK(dtk_media_stream_get_title(stream) != NULL);
	if (title) {
		const gchar *t = dtk_media_stream_get_title(stream);
		if (!t || strcmp(t, title) != 0)
			CHECK(t && strcmp(t, title) == 0);
	}
	gfloat buf[512 * 2];
	gdouble sumsq = 0;
	guint total = 0;
	for (;;) {
		error = NULL;
		gssize got = dtk_media_stream_read_frames(stream, buf, 512, &error);
		CHECK(got >= 0 && error == NULL);
		if (got <= 0)
			break;
		for (gsize i = 0; i < (gsize)got * 2; i++)
			sumsq += (gdouble)buf[i] * (gdouble)buf[i];
		total += (guint)got;
	}
	CHECK(total > 18000);
	CHECK(total > 0 && sqrt(sumsq / (total * 2)) > 0.1);
	CHECK(dtk_media_stream_seek(stream, 250000, &error));
	error = NULL;
	CHECK(dtk_media_stream_read_frames(stream, buf, 64, &error) > 0);
	CHECK(dtk_media_stream_get_cover_count(stream) == expected_covers);
	const gchar *mime = NULL;
	GBytes *cover = dtk_media_stream_get_cover(stream, &mime);
	if (expected_covers > 0) {
		CHECK(cover != NULL && mime && strcmp(mime, "image/jpeg") == 0);
		if (cover) {
			DtkMediaImage *img = dtk_media_image_decode_bytes(cover, &error);
			CHECK(img != NULL);
			if (img) {
				CHECK(dtk_media_image_get_width(img) == 16);
				dtk_media_image_unref(img);
			}
			g_bytes_unref(cover);
		}
	} else {
		CHECK(cover == NULL);
	}
	dtk_media_stream_close(stream);
	g_object_unref(stream);
	g_free(path);
}

int main(void)
{
	check_stream("test.wav", "wav", "DTK Test WAV", 0);
	check_stream("test.flac", "flac", "DTK Test FLAC", 1);
	check_stream("test.ogg", "ogg", "DTK Test OGG", 1);
	check_stream("test.mp3", "mp3", "DTK Test MP3", 1);

	/* Image decode (system GLib build uses stb_image fallback) */
	gchar *jpg_path = fixture("fixture.jpg");
	GError *error = NULL;
	DtkMediaImage *img = dtk_media_image_decode_path(jpg_path, &error);
	CHECK(img != NULL && error == NULL);
	if (img) {
		CHECK(dtk_media_image_get_width(img) == 24);
		CHECK(dtk_media_image_get_height(img) == 16);
		CHECK(dtk_media_image_get_stride(img) == 96);
		dtk_media_image_unref(img);
	}
	g_free(jpg_path);

	/* Null audio sink */
	DtkAudioSink *sink = dtk_audio_sink_new_for_backend("null", &error);
	CHECK(sink != NULL && error == NULL);
	if (sink) {
		CHECK(dtk_audio_sink_open(sink, 48000, 2, DTK_MEDIA_SAMPLE_FORMAT_F32, &error));
		gfloat frames[64 * 2];
		memset(frames, 0, sizeof(frames));
		CHECK(dtk_audio_sink_write_all(sink, frames, 64, NULL, &error));
		CHECK(dtk_null_audio_sink_get_frames_written(DTK_MEDIA_NULL_AUDIO_SINK(sink)) == 64);
		CHECK(dtk_audio_sink_drain(sink, &error));
		dtk_audio_sink_close(sink);
		g_object_unref(sink);
	}
	if (failures) {
		fprintf(stderr, "%d system-glib media checks failed\n", failures);
		return 1;
	}
	printf("media-system-glib: OK\n");
	return 0;
}
