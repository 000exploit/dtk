/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * dtk-media stream/decoder/metadata/cover tests (DTK and system GLib safe).
 */
#include <dtk-media/dtk-media.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef DTK_MEDIA_FIXTURE_DIR
#define DTK_MEDIA_FIXTURE_DIR "tests/fixtures"
#endif

static gint failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static gchar *fixture_path(const gchar *name)
{
	return g_build_filename(DTK_MEDIA_FIXTURE_DIR, name, NULL);
}

static gboolean check_error(GError *error, gint expected_code)
{
	if (!error) {
		fprintf(stderr, "FAIL: expected error code %d but got none\n", expected_code);
		return FALSE;
	}
	if (expected_code >= 0 && error->code != expected_code) {
		fprintf(stderr, "FAIL: expected error code %d, got %d (%s)\n",
		        expected_code, error->code, error->message);
		return FALSE;
	}
	if (error->domain != DTK_MEDIA_ERROR) {
		fprintf(stderr, "FAIL: wrong error domain %u (%s)\n",
		        error->domain, error->message);
		return FALSE;
	}
	return TRUE;
}

typedef struct {
	guint64 frames;
	guint64 peak_abs;
	gdouble rms;
} DecodeStats;

static void compute_stats(const gfloat *samples, guint frames, guint channels,
                          guint channel, DecodeStats *stats)
{
	gdouble sumsq = 0.0;
	guint64 peak = 0;
	guint64 count = 0;
	gdouble max_abs = 0.0;
	for (guint i = 0; i < frames; i++) {
		gfloat v = samples[(gsize)i * channels + channel];
		if (isnan(v))
			failures++;
		gdouble a = fabs((gdouble)v);
		if (a > max_abs)
			max_abs = a;
		sumsq += (gdouble)v * (gdouble)v;
		count++;
	}
	(void)peak;
	stats->rms = count ? sqrt(sumsq / (gdouble)count) : 0.0;
	stats->peak_abs = (guint64)(max_abs * 1000000.0);
	stats->frames = count;
}

static gboolean decode_all_f32(DtkMediaStream *stream, guint channels,
                               DecodeStats *stats, guint *frames_out)
{
	gfloat *buf = g_new(gfloat, 4096 * channels);
	GError *error = NULL;
	guint64 total = 0;
	gdouble sumsq_l = 0, sumsq_r = 0;
	guint64 count = 0;
	gboolean ok = TRUE;
	for (;;) {
		gssize got = dtk_media_stream_read_frames(stream, buf, 4096, &error);
		if (got < 0) {
			fprintf(stderr, "read_frames failed: %s\n", error ? error->message : "?");
			if (error)
				g_error_free(error);
			ok = FALSE;
			break;
		}
		if (got == 0)
			break;
		for (gssize i = 0; i < got; i++) {
			gfloat l = buf[i * channels];
			sumsq_l += (gdouble)l * (gdouble)l;
			if (channels > 1) {
				gfloat r = buf[i * channels + 1];
				sumsq_r += (gdouble)r * (gdouble)r;
			}
			if (isnan(l) || (channels > 1 && isnan(buf[i * channels + 1])))
				failures++;
		}
		total += (guint64)got;
		count += (guint64)got;
	}
	g_free(buf);
	if (ok) {
		stats[0].rms = count ? sqrt(sumsq_l / (gdouble)count) : 0.0;
		stats[0].frames = total;
		if (channels > 1) {
			stats[1].rms = count ? sqrt(sumsq_r / (gdouble)count) : 0.0;
			stats[1].frames = total;
		}
	}
	if (frames_out)
		*frames_out = (guint)total;
	return ok;
}

static void test_format(const gchar *filename, const gchar *format,
                        guint rate, guint channels, gint64 dur_min, gint64 dur_max,
                        gdouble min_rms, gdouble max_rms)
{
	gchar *path = fixture_path(filename);
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path(path, &error);
	if (!stream) {
		fprintf(stderr, "FAIL open %s: %s\n", filename, error ? error->message : "?");
		failures++;
		if (error)
			g_error_free(error);
		g_free(path);
		return;
	}
	CHECK(error == NULL);
	CHECK(strcmp(dtk_media_stream_get_format(stream), format) == 0);
	CHECK(dtk_media_stream_get_sample_rate(stream) == rate);
	CHECK(dtk_media_stream_get_channels(stream) == channels);
	CHECK(dtk_media_stream_is_seekable(stream));
	gint64 duration = dtk_media_stream_get_duration_us(stream);
	CHECK(duration >= dur_min && duration <= dur_max);
	CHECK(strcmp(dtk_media_stream_get_path(stream), path) == 0);
	CHECK(dtk_media_stream_get_uri(stream) != NULL &&
	      strstr(dtk_media_stream_get_uri(stream), "file://") == dtk_media_stream_get_uri(stream));

	/* GObject properties */
	gint64 prop_dur = 0;
	guint prop_rate = 0, prop_channels = 0;
	gboolean prop_seekable = FALSE;
	gchar *prop_format = NULL;
	gpointer prop_meta = NULL;
	g_object_get(stream,
	             "duration-us", &prop_dur,
	             "sample-rate", &prop_rate,
	             "channels", &prop_channels,
	             "seekable", &prop_seekable,
	             "format", &prop_format,
	             "metadata", &prop_meta,
	             NULL);
	CHECK(prop_dur == duration);
	CHECK(prop_rate == rate);
	CHECK(prop_channels == channels);
	CHECK(prop_seekable);
	CHECK(prop_format && strcmp(prop_format, format) == 0);
	CHECK(prop_meta != NULL && prop_meta == (gpointer)dtk_media_stream_get_metadata(stream));
	g_free(prop_format);

	/* Full decode in F32 */
	DecodeStats stats[2] = { { 0 } };
	guint frames = 0;
	CHECK(decode_all_f32(stream, channels, stats, &frames));
	CHECK(stats[0].rms >= min_rms && stats[0].rms <= max_rms);
	if (channels > 1)
		CHECK(stats[1].rms >= min_rms * 0.3 && stats[1].rms <= max_rms);
	gint64 expected_frames = duration * rate / 1000000;
	CHECK((gint64)frames >= expected_frames - rate / 10 &&
	      (gint64)frames <= expected_frames + rate / 10);
	CHECK(dtk_media_stream_eof(stream));
	CHECK(dtk_media_stream_get_position_us(stream) >= dur_min - 10000);
	/* EOF read returns 0 repeatedly */
	gfloat tiny[16];
	CHECK(dtk_media_stream_read_frames(stream, tiny, 8, &error) == 0);
	CHECK(error == NULL);
	CHECK(dtk_media_stream_read_frames(stream, tiny, 8, &error) == 0);

	g_free(path);
	g_object_unref(stream);
}

static void test_seek_and_s16(const gchar *filename, gint64 tol_us)
{
	gchar *path = fixture_path(filename);
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path(path, &error);
	CHECK(stream != NULL);
	if (!stream) {
		if (error)
			g_error_free(error);
		g_free(path);
		return;
	}
	guint channels = dtk_media_stream_get_channels(stream);
	gint64 duration = dtk_media_stream_get_duration_us(stream);

	CHECK(dtk_media_stream_seek(stream, 250000, &error));
	CHECK(error == NULL);
	gint64 pos = dtk_media_stream_get_position_us(stream);
	CHECK(pos >= 250000 - tol_us && pos <= 250000 + tol_us);
	gfloat *fbuf = g_new(gfloat, 2048 * channels);
	gssize got = dtk_media_stream_read_frames(stream, fbuf, 2048, &error);
	CHECK(got > 0);
	DecodeStats st = { 0 };
	compute_stats(fbuf, (guint)got, channels, 0, &st);
	CHECK(st.rms > 0.15);
	gint64 pos_after = dtk_media_stream_get_position_us(stream);
	CHECK(pos_after > pos);

	/* Clamp beyond end: next read yields EOF. */
	CHECK(dtk_media_stream_seek(stream, duration + 5000000, &error));
	CHECK(dtk_media_stream_get_position_us(stream) == duration);
	CHECK(dtk_media_stream_read_frames(stream, fbuf, 64, &error) == 0);
	CHECK(dtk_media_stream_eof(stream));

	/* Negative seek clamps to 0. */
	CHECK(dtk_media_stream_seek(stream, -1000, &error));
	CHECK(dtk_media_stream_get_position_us(stream) == 0);

	/* S16 output */
	dtk_media_stream_set_output_format(stream, DTK_MEDIA_SAMPLE_FORMAT_S16);
	CHECK(dtk_media_stream_get_output_format(stream) == DTK_MEDIA_SAMPLE_FORMAT_S16);
	gint16 *sbuf = g_new(gint16, 4096 * channels);
	GError *err2 = NULL;
	gsize bytes = dtk_media_stream_read(stream, sbuf, 4096 * channels * 2, &err2);
	CHECK(bytes > 0 && bytes % (channels * 2) == 0);
	CHECK(err2 == NULL);
	guint got_frames = (guint)(bytes / (channels * 2));
	gdouble sumsq = 0;
	for (guint i = 0; i < got_frames; i++) {
		gdouble v = (gdouble)sbuf[i * channels] / 32768.0;
		sumsq += v * v;
	}
	gdouble rms = got_frames ? sqrt(sumsq / got_frames) : 0.0;
	CHECK(rms > 0.15 && rms < 0.5);
	/* First S16 sample should agree with a fresh F32 read at position 0. */
	CHECK(dtk_media_stream_seek(stream, 0, &error));
	dtk_media_stream_set_output_format(stream, DTK_MEDIA_SAMPLE_FORMAT_F32);
	CHECK(dtk_media_stream_read_frames(stream, fbuf, 600, &error) == 600);
	dtk_media_stream_set_output_format(stream, DTK_MEDIA_SAMPLE_FORMAT_S16);
	CHECK(dtk_media_stream_seek(stream, 0, &error));
	CHECK(dtk_media_stream_read(stream, sbuf, 600 * channels * 2, &error) ==
	      (gssize)(600 * channels * 2));
	gint16 expected = (gint16)lrintf(fbuf[0] * 32767.0f);
	CHECK(abs((int)sbuf[0] - (int)expected) <= 2);
	/* Odd max_bytes must be rounded down to whole frames. */
	CHECK(dtk_media_stream_seek(stream, 0, &error));
	gssize odd = dtk_media_stream_read(stream, sbuf, channels * 2 + 1, &error);
	CHECK(odd == (gssize)(channels * 2));

	g_free(fbuf);
	g_free(sbuf);
	g_object_unref(stream);
	g_free(path);
}

static void test_metadata_and_cover(void)
{
	GError *error = NULL;
	gchar *path = fixture_path("test.wav");
	DtkMediaStream *wav = dtk_media_stream_new_for_path(path, &error);
	CHECK(wav != NULL);
	if (wav) {
		CHECK(strcmp(dtk_media_stream_get_title(wav), "DTK Test WAV") == 0);
		CHECK(strcmp(dtk_media_stream_get_artist(wav), "DTK Tester") == 0);
		CHECK(strcmp(dtk_media_stream_get_album(wav), "Media M1") == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(wav, "track-number"), "2") == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(wav, "date"), "2026") == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(wav, "genre"), "Test") == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(wav, "comment"),
		             "Synthetic WAV fixture") == 0);
		CHECK(dtk_media_stream_get_cover_count(wav) == 0);
		CHECK(dtk_media_stream_get_cover(wav, NULL) == NULL);
		CHECK(g_hash_table_lookup(dtk_media_stream_get_metadata(wav), "title") != NULL);
		g_object_unref(wav);
	}
	g_free(path);

	struct {
		const gchar *file, *title, *artist, *album, *track, *genre, *date, *comment;
		guint cover_count;
	} cases[] = {
		{ "test.flac", "DTK Test FLAC", "DTK Tester", "Media M1", "5",
		  "Electronic", "2026", "Synthetic FLAC fixture", 1 },
		{ "test.ogg", "DTK Test OGG", "DTK Tester", "Media M1", "4",
		  "Electronic", "2026", "Synthetic OGG fixture", 1 },
		{ "test.mp3", "DTK Test MP3", "DTK Tester", "Media M1", "3",
		  "Electronic", "2026", "Synthetic MP3 fixture", 1 },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(cases); i++) {
		path = fixture_path(cases[i].file);
		error = NULL;
		DtkMediaStream *stream = dtk_media_stream_new_for_path(path, &error);
		CHECK(stream != NULL);
		if (!stream) {
			if (error)
				g_error_free(error);
			g_free(path);
			continue;
		}
		const gchar *v = dtk_media_stream_get_title(stream);
		if (!v || strcmp(v, cases[i].title) != 0) {
			fprintf(stderr, "FAIL title %s: got '%s' expected '%s'\n",
			        cases[i].file, v ? v : "(null)", cases[i].title);
			failures++;
		}
		CHECK(strcmp(dtk_media_stream_get_artist(stream), cases[i].artist) == 0);
		CHECK(strcmp(dtk_media_stream_get_album(stream), cases[i].album) == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(stream, "track-number"),
		             cases[i].track) == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(stream, "genre"),
		             cases[i].genre) == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(stream, "date"),
		             cases[i].date) == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(stream, "comment"),
		             cases[i].comment) == 0);
		CHECK(dtk_media_stream_get_cover_count(stream) == cases[i].cover_count);
		const gchar *mime = NULL, *desc = NULL;
		gint pic_type = -1;
		GBytes *cover = dtk_media_stream_get_cover_at(stream, 0, &mime, &desc, &pic_type);
		CHECK(cover != NULL);
		if (cover) {
			CHECK(mime && strcmp(mime, "image/jpeg") == 0);
			CHECK(pic_type == 3);
			CHECK(desc && strlen(desc) > 0);
			gsize csize = 0;
			g_bytes_get_data(cover, &csize);
			CHECK(csize == 888);
			/* Cover art bytes decode through the media image API. */
			DtkMediaImage *img = dtk_media_image_decode_bytes(cover, &error);
			CHECK(img != NULL);
			if (img) {
				CHECK(dtk_media_image_get_width(img) == 16);
				CHECK(dtk_media_image_get_height(img) == 16);
				CHECK(dtk_media_image_get_format(img) == DTK_MEDIA_IMAGE_FORMAT_RGBA8);
				const guint8 *px = dtk_media_image_get_pixels(img, NULL);
				CHECK(px != NULL && px[0] > 170 && px[1] < 80);
				dtk_media_image_unref(img);
			}
			g_bytes_unref(cover);
		}
		/* No second cover */
		CHECK(dtk_media_stream_get_cover_at(stream, 1, NULL, NULL, NULL) == NULL);
		/* Metadata survives close */
		dtk_media_stream_close(stream);
		CHECK(dtk_media_stream_is_closed(stream));
		CHECK(dtk_media_stream_get_title(stream) != NULL);
		CHECK(dtk_media_stream_get_duration_us(stream) > 0);
		dtk_media_stream_close(stream);
		g_object_unref(stream);
		g_free(path);
	}

	/* ID3v1-only file */
	path = fixture_path("test-id3v1.mp3");
	error = NULL;
	DtkMediaStream *v1 = dtk_media_stream_new_for_path(path, &error);
	CHECK(v1 != NULL);
	if (v1) {
		CHECK(strcmp(dtk_media_stream_get_title(v1), "DTK ID3v1 Title") == 0);
		CHECK(strcmp(dtk_media_stream_get_artist(v1), "DTK Tester") == 0);
		CHECK(strcmp(dtk_media_stream_get_album(v1), "Media M1") == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(v1, "track-number"), "7") == 0);
		CHECK(strcmp(dtk_media_stream_get_metadata_value(v1, "comment"),
		             "Synthetic ID3v1") == 0);
		CHECK(dtk_media_stream_get_metadata_value(v1, "genre") == NULL);
		g_object_unref(v1);
	}
	g_free(path);
}

static void test_mono_8bit(void)
{
	gchar *path = fixture_path("test-mono-8k.wav");
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path(path, &error);
	CHECK(stream != NULL);
	if (!stream) {
		if (error)
			g_error_free(error);
		g_free(path);
		return;
	}
	CHECK(strcmp(dtk_media_stream_get_format(stream), "wav") == 0);
	CHECK(dtk_media_stream_get_sample_rate(stream) == 8000);
	CHECK(dtk_media_stream_get_channels(stream) == 1);
	CHECK(dtk_media_stream_get_duration_us(stream) == 250000);
	gfloat buf[512];
	gsize total = 0;
	gdouble sumsq = 0;
	for (;;) {
		gssize got = dtk_media_stream_read_frames(stream, buf, 512, &error);
		CHECK(got >= 0);
		if (got <= 0)
			break;
		for (gssize i = 0; i < got; i++)
			sumsq += (gdouble)buf[i] * (gdouble)buf[i];
		total += (gsize)got;
	}
	CHECK(total == 2000);
	gdouble rms = sqrt(sumsq / (gdouble)total);
	CHECK(rms > 0.15 && rms < 0.4);
	g_object_unref(stream);
	g_free(path);
}

static void test_gio_stream_and_file(void)
{
	gchar *path = fixture_path("test.wav");
	GError *error = NULL;
	GFile *file = g_file_new_for_path(path);
	CHECK(file != NULL);
	/* new_for_file */
	DtkMediaStream *s1 = dtk_media_stream_new_for_file(file, &error);
	CHECK(s1 != NULL);
	if (s1) {
		CHECK(strcmp(dtk_media_stream_get_format(s1), "wav") == 0);
		CHECK(dtk_media_stream_get_path(s1) != NULL);
		g_object_unref(s1);
	}
	/* new_for_gio_stream from GFileInputStream */
	GFileInputStream *fis = g_file_read(file, NULL, &error);
	CHECK(fis != NULL);
	if (fis) {
		DtkMediaStream *s2 = dtk_media_stream_new_for_gio_stream(G_INPUT_STREAM(fis), NULL, &error);
		CHECK(s2 != NULL);
		if (s2) {
			CHECK(strcmp(dtk_media_stream_get_format(s2), "wav") == 0);
			CHECK(dtk_media_stream_get_path(s2) == NULL);
			CHECK(dtk_media_stream_get_uri(s2) == NULL);
			gfloat frame[2];
			CHECK(dtk_media_stream_read_frames(s2, frame, 1, &error) == 1);
			CHECK(dtk_media_stream_seek(s2, 250000, &error));
			gfloat buf[8];
			CHECK(dtk_media_stream_read_frames(s2, buf, 4, &error) == 4);
			g_object_unref(s2);
		}
		g_object_unref(fis);
	}
	/* new_for_gio_stream from GBytes via GMemoryInputStream + hint */
	gchar *contents = NULL;
	gsize len = 0;
	CHECK(g_file_get_contents(path, &contents, &len, NULL));
	GBytes *bytes = g_bytes_new(contents, len);
	GInputStream *mis = g_memory_input_stream_new_from_bytes(bytes);
	DtkMediaStream *s3 = dtk_media_stream_new_for_gio_stream(mis, "wav", &error);
	CHECK(s3 != NULL);
	if (s3) {
		CHECK(strcmp(dtk_media_stream_get_format(s3), "wav") == 0);
		CHECK(dtk_media_stream_get_duration_us(s3) == 500000);
		g_object_unref(s3);
	}
	g_object_unref(mis);
	g_bytes_unref(bytes);
	g_free(contents);
	g_object_unref(file);
	g_free(path);
}

static void test_corrupt_and_errors(void)
{
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path("/nonexistent/dtk-media-missing.wav", &error);
	CHECK(stream == NULL);
	CHECK(error != NULL);
	CHECK(error->code == DTK_MEDIA_ERROR_NOT_FOUND);
	if (error)
		g_error_free(error);

	/* Garbage bytes */
	gchar *tmp = NULL;
	gint fd = g_file_open_tmp("dtk-media-test-XXXXXX", &tmp, &error);
	CHECK(fd >= 0 && tmp != NULL);
	if (fd >= 0) {
		close(fd);
		const gchar *garbage = "this is definitely not a media file at all";
		CHECK(g_file_set_contents(tmp, garbage, -1, NULL));
		error = NULL;
		stream = dtk_media_stream_new_for_path(tmp, &error);
		CHECK(stream == NULL);
		CHECK(check_error(error, DTK_MEDIA_ERROR_UNSUPPORTED));
		if (error)
			g_error_free(error);
		/* Empty file */
		CHECK(g_file_set_contents(tmp, "", 0, NULL));
		error = NULL;
		stream = dtk_media_stream_new_for_path(tmp, &error);
		CHECK(stream == NULL);
		CHECK(check_error(error, DTK_MEDIA_ERROR_INVALID_DATA));
		if (error)
			g_error_free(error);
		/* Truncated WAV */
		gchar *wav_path = fixture_path("test.wav");
		gchar *wav = NULL;
		gsize wav_len = 0;
		CHECK(g_file_get_contents(wav_path, &wav, &wav_len, NULL));
		CHECK(g_file_set_contents(tmp, wav, 64, NULL));
		error = NULL;
		stream = dtk_media_stream_new_for_path(tmp, &error);
		CHECK(stream == NULL);
		CHECK(check_error(error, DTK_MEDIA_ERROR_INVALID_DATA));
		if (error)
			g_error_free(error);
		/* Truncated FLAC */
		gchar *flac_path = fixture_path("test.flac");
		gchar *flac = NULL;
		gsize flac_len = 0;
		CHECK(g_file_get_contents(flac_path, &flac, &flac_len, NULL));
		CHECK(g_file_set_contents(tmp, flac, 128, NULL));
		error = NULL;
		stream = dtk_media_stream_new_for_path(tmp, &error);
		CHECK(stream == NULL);
		CHECK(check_error(error, DTK_MEDIA_ERROR_INVALID_DATA));
		if (error)
			g_error_free(error);
		/* Truncated garbage MP3 */
		CHECK(g_file_set_contents(tmp, "\xFF\xFB\x90\x00garbage", 11, NULL));
		error = NULL;
		stream = dtk_media_stream_new_for_path(tmp, &error);
		/* Either rejected at open or reports corrupt at first read. */
		if (stream) {
			gfloat buf[64];
			error = NULL;
			gssize got = dtk_media_stream_read_frames(stream, buf, 32, &error);
			CHECK(got <= 0);
			CHECK(error != NULL);
			if (error)
				g_error_free(error);
			/* once in error state, subsequent reads stay failed */
			error = NULL;
			CHECK(dtk_media_stream_read_frames(stream, buf, 32, &error) == -1);
			CHECK(error != NULL);
			if (error)
				g_error_free(error);
			g_object_unref(stream);
		} else {
			CHECK(error != NULL);
			if (error)
				g_error_free(error);
		}
		g_free(wav_path);
		g_free(wav);
		g_free(flac_path);
		g_free(flac);
		g_unlink(tmp);
		g_free(tmp);
	}

	/* Closed stream behaviour + invalid args */
	gchar *path = fixture_path("test.wav");
	stream = dtk_media_stream_new_for_path(path, &error);
	CHECK(stream != NULL);
	if (stream) {
		dtk_media_stream_close(stream);
		gfloat buf[8];
		error = NULL;
		CHECK(dtk_media_stream_read_frames(stream, buf, 4, &error) == -1);
		CHECK(check_error(error, DTK_MEDIA_ERROR_CLOSED));
		if (error)
			g_error_free(error);
		error = NULL;
		CHECK(!dtk_media_stream_seek(stream, 0, &error));
		CHECK(check_error(error, DTK_MEDIA_ERROR_CLOSED));
		if (error)
			g_error_free(error);
		g_object_unref(stream);
	}
	error = NULL;
	CHECK(dtk_media_stream_new_for_path(NULL, &error) == NULL);
	CHECK(error != NULL);
	if (error)
		g_error_free(error);
	g_free(path);
}

int main(void)
{
	test_format("test.wav", "wav", 44100, 2, 495000, 505000, 0.30, 0.40);
	test_format("test.flac", "flac", 44100, 2, 495000, 505000, 0.30, 0.40);
	test_format("test.ogg", "ogg", 44100, 2, 480000, 520000, 0.28, 0.42);
	test_format("test.mp3", "mp3", 44100, 2, 440000, 620000, 0.25, 0.45);
	test_seek_and_s16("test.wav", 1000);
	test_seek_and_s16("test.flac", 2000);
	test_seek_and_s16("test.ogg", 8000);
	test_seek_and_s16("test.mp3", 30000);
	test_metadata_and_cover();
	test_mono_8bit();
	test_gio_stream_and_file();
	test_corrupt_and_errors();
	if (failures) {
		fprintf(stderr, "%d stream test checks failed\n", failures);
		return 1;
	}
	printf("media-stream: OK\n");
	return 0;
}
