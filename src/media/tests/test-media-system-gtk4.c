/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Media core built against the upstream system GTK4 development stack
 * (system GLib/GObject/GIO headers and libraries, no DTK libraries). The
 * media core itself does not link GTK; this probe verifies header coexistence
 * and that dtk-media works on the same GLib stack system GTK4 uses.
 */
#include <gtk/gtk.h>
#include <dtk-media/dtk-media.h>

#include <stdio.h>

#ifndef DTK_MEDIA_FIXTURE_DIR
#define DTK_MEDIA_FIXTURE_DIR "tests/fixtures"
#endif

int main(void)
{
	if (gtk_get_major_version() < 4) {
		fprintf(stderr, "system GTK4 not available\n");
		return 1;
	}
	gchar *wav = g_build_filename(DTK_MEDIA_FIXTURE_DIR, "test.wav", NULL);
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path(wav, &error);
	if (!stream) {
		fprintf(stderr, "open failed: %s\n", error ? error->message : "?");
		if (error)
			g_error_free(error);
		g_free(wav);
		return 1;
	}
	if (dtk_media_stream_get_sample_rate(stream) != 44100 ||
	    dtk_media_stream_get_channels(stream) != 2) {
		fprintf(stderr, "unexpected wav parameters\n");
		g_object_unref(stream);
		g_free(wav);
		return 1;
	}
	gfloat frames[128 * 2];
	gssize got = dtk_media_stream_read_frames(stream, frames, 128, &error);
	if (got != 128) {
		fprintf(stderr, "decode failed\n");
		g_object_unref(stream);
		g_free(wav);
		return 1;
	}
	g_object_unref(stream);
	g_free(wav);
	gchar *jpg = g_build_filename(DTK_MEDIA_FIXTURE_DIR, "fixture.jpg", NULL);
	DtkMediaImage *img = dtk_media_image_decode_path(jpg, &error);
	if (!img || dtk_media_image_get_width(img) != 24) {
		fprintf(stderr, "image decode failed\n");
		if (img)
			dtk_media_image_unref(img);
		g_free(jpg);
		return 1;
	}
	dtk_media_image_unref(img);
	g_free(jpg);
	DtkAudioSink *sink = dtk_audio_sink_new_for_backend("null", &error);
	if (!sink || !dtk_audio_sink_open(sink, 48000, 2, DTK_MEDIA_SAMPLE_FORMAT_F32, &error) ||
	    !dtk_audio_sink_write_all(sink, frames, 64, NULL, &error)) {
		fprintf(stderr, "sink failed\n");
		if (sink)
			g_object_unref(sink);
		return 1;
	}
	dtk_audio_sink_close(sink);
	g_object_unref(sink);
	printf("media-system-gtk4 (system GLib %u.%u, GTK %u.%u): OK\n",
	       glib_major_version, glib_minor_version,
	       gtk_get_major_version(), gtk_get_minor_version());
	return 0;
}
