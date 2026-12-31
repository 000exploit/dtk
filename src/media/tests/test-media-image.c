/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * dtk-media image codec, registry, boundary and malformed-input tests.
 */
#include <dtk-media/dtk-media.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static gboolean read_fixture(const gchar *name, guint8 **data, gsize *size)
{
	gchar *path = fixture_path(name);
	gchar *contents = NULL;
	if (!g_file_get_contents(path, &contents, size, NULL)) {
		g_free(path);
		return FALSE;
	}
	g_free(path);
	*data = (guint8 *)contents;
	return TRUE;
}

static const guint8 *pixel_at(DtkMediaImage *img, guint x, guint y)
{
	const guint8 *px = dtk_media_image_get_pixels(img, NULL);
	guint stride = dtk_media_image_get_stride(img);
	return px + (gsize)y * stride + (gsize)x * 4;
}

static gboolean near(guint8 a, guint8 b, gint tol)
{
	return abs((int)a - (int)b) <= tol;
}

static void check_pixel(DtkMediaImage *img, guint x, guint y, guint r, guint g, guint b,
                        gint tol, const gchar *label)
{
	const guint8 *p = pixel_at(img, x, y);
	if (!near(p[0], r, tol) || !near(p[1], g, tol) || !near(p[2], b, tol) ||
	    p[3] != 255) {
		fprintf(stderr, "FAIL %s pixel (%u,%u) = %u,%u,%u,%u expected %u,%u,%u,255\n",
		        label, x, y, p[0], p[1], p[2], p[3], r, g, b);
		failures++;
	}
}

static void check_quadrants(DtkMediaImage *img, gint tol, const gchar *label)
{
	/* 24x16 RGBA: quadrants red, green, blue, yellow (with green 20,200,120 center overlay)
	 * Wait: fixture.png/jpg/bmp have pure quadrants; cover has rectangle. */
	guint w = dtk_media_image_get_width(img);
	guint h = dtk_media_image_get_height(img);
	CHECK(w == 24 && h == 16);
	CHECK(dtk_media_image_get_format(img) == DTK_MEDIA_IMAGE_FORMAT_RGBA8);
	CHECK(dtk_media_image_get_stride(img) == 24 * 4);
	check_pixel(img, 2, 2, 255, 0, 0, tol, label);
	check_pixel(img, 21, 2, 0, 255, 0, tol, label);
	check_pixel(img, 2, 13, 0, 0, 255, tol, label);
	check_pixel(img, 21, 13, 255, 255, 0, tol, label);
}

static void test_fixture_format(const gchar *file, const gchar *expected_name,
                                gint tol, gboolean is_gif)
{
	guint8 *data = NULL;
	gsize size = 0;
	if (!read_fixture(file, &data, &size)) {
		fprintf(stderr, "FAIL missing fixture %s\n", file);
		failures++;
		return;
	}
	const gchar *probe = dtk_media_image_probe(data, size);
	if (!probe || strcmp(probe, expected_name) != 0) {
		fprintf(stderr, "FAIL probe %s: got '%s' expected '%s'\n",
		        file, probe ? probe : "(null)", expected_name);
		failures++;
	}
	const DtkMediaImageCodec *codec = dtk_media_image_find_codec(expected_name);
	CHECK(codec != NULL);
	if (codec) {
		CHECK(codec->backend != NULL && *codec->backend != '\0');
		CHECK(codec->mime_type != NULL && strstr(codec->mime_type, "image/") != NULL);
		CHECK(codec->extensions != NULL && *codec->extensions != '\0');
	}
	GError *error = NULL;
	DtkMediaImage *img = dtk_media_image_decode(data, size, &error);
	CHECK(error == NULL);
	if (!img) {
		fprintf(stderr, "FAIL decode %s: %s\n", file, error ? error->message : "?");
		failures++;
		if (error)
			g_error_free(error);
		g_free(data);
		return;
	}
	if (is_gif) {
		CHECK(dtk_media_image_get_width(img) == 24);
		CHECK(dtk_media_image_get_height(img) == 16);
		/* First frame of the two-frame GIF is solid red. */
		check_pixel(img, 2, 2, 255, 0, 0, 2, file);
		check_pixel(img, 21, 13, 255, 0, 0, 2, file);
	} else {
		check_quadrants(img, tol, file);
	}
	/* decode_path / decode_file */
	gchar *path = fixture_path(file);
	GFile *gfile = g_file_new_for_path(path);
	error = NULL;
	DtkMediaImage *img2 = dtk_media_image_decode_file(gfile, &error);
	CHECK(img2 != NULL);
	if (img2)
		dtk_media_image_unref(img2);
	error = NULL;
	DtkMediaImage *img3 = dtk_media_image_decode_path(path, &error);
	CHECK(img3 != NULL);
	if (img3)
		dtk_media_image_unref(img3);
	/* Ref/unref and steal pixels */
	DtkMediaImage *ref = dtk_media_image_ref(img);
	CHECK(ref == img);
	gsize stolen_size = 0;
	guint8 *stolen = dtk_media_image_steal_pixels(img, &stolen_size);
	CHECK(stolen != NULL && stolen_size == 24 * 16 * 4);
	CHECK(dtk_media_image_get_pixels(img, NULL) == NULL);
	CHECK(dtk_media_image_steal_pixels(img, NULL) == NULL);
	g_free(stolen);
	dtk_media_image_unref(img);
	dtk_media_image_unref(ref);
	g_object_unref(gfile);
	g_free(path);
	g_free(data);
}

static gboolean test_png_can_decode(const guint8 *data, gsize size, gpointer user_data)
{
	(void)user_data;
	static const guint8 sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	return data && size >= 8 && memcmp(data, sig, 8) == 0;
}

static DtkMediaImage *test_png_decode(const guint8 *data, gsize size, GError **error,
                                      gpointer user_data)
{
	(void)data;
	(void)size;
	(void)error;
	(void)user_data;
	DtkMediaImage *img = dtk_media_image_new(4, 4, DTK_MEDIA_IMAGE_FORMAT_RGBA8);
	if (!img)
		return NULL;
	guint8 *px = img->pixels;
	for (gsize i = 0; i < img->pixels_size; i += 4) {
		px[i + 0] = 255;
		px[i + 1] = 0;
		px[i + 2] = 255;
		px[i + 3] = 255;
	}
	return img;
}

static void test_png_core_boundary_and_registry(void)
{
	guint8 *data = NULL;
	gsize size = 0;
	CHECK(read_fixture("fixture.png", &data, &size));
	GError *error = NULL;
	/* PNG is core-owned and not built into dtk-media: unrecognized here. */
	CHECK(dtk_media_image_probe(data, size) == NULL);
	DtkMediaImage *img = dtk_media_image_decode(data, size, &error);
	CHECK(img == NULL);
	CHECK(error != NULL && error->code == DTK_MEDIA_ERROR_UNSUPPORTED);
	if (error)
		g_error_free(error);

	/* Register a stand-in core PNG codec through the public registry API. */
	DtkMediaImageCodec codec = {
		.name = "png",
		.backend = "test-core",
		.mime_type = "image/png",
		.extensions = "png",
		.priority = 200,
		.can_decode = test_png_can_decode,
		.decode = test_png_decode,
		.user_data = NULL,
	};
	error = NULL;
	CHECK(dtk_media_image_codec_register(&codec, &error));
	CHECK(error == NULL);
	const gchar *probe = dtk_media_image_probe(data, size);
	CHECK(probe != NULL && strcmp(probe, "png") == 0);
	const DtkMediaImageCodec *found = dtk_media_image_find_codec("png");
	CHECK(found != NULL);
	if (found) {
		CHECK(found->backend && strcmp(found->backend, "test-core") == 0);
		CHECK(found->priority == 200);
	}
	error = NULL;
	img = dtk_media_image_decode(data, size, &error);
	CHECK(img != NULL && error == NULL);
	if (img) {
		CHECK(dtk_media_image_get_width(img) == 4);
		check_pixel(img, 1, 1, 255, 0, 255, 0, "png-test-core");
		dtk_media_image_unref(img);
	}
	CHECK(dtk_media_image_codec_unregister("png"));
	CHECK(dtk_media_image_probe(data, size) == NULL);
	CHECK(!dtk_media_image_codec_unregister("png"));
	/* Invalid registration */
	error = NULL;
	CHECK(!dtk_media_image_codec_register(NULL, &error));
	CHECK(error != NULL);
	if (error)
		g_error_free(error);
	error = NULL;
	DtkMediaImageCodec bad = { .name = "bad", .backend = "x", .decode = NULL };
	CHECK(!dtk_media_image_codec_register(&bad, &error));
	CHECK(error != NULL);
	if (error)
		g_error_free(error);
	g_free(data);

	/* Enumerate registry */
	guint count = dtk_media_image_get_codec_count();
	CHECK(count >= 7);
	for (guint i = 0; i < count; i++) {
		const DtkMediaImageCodec *c = dtk_media_image_get_codec(i);
		CHECK(c != NULL && c->name != NULL && c->backend != NULL &&
		      c->mime_type != NULL && c->decode != NULL);
	}
	CHECK(dtk_media_image_get_codec(count) == NULL);
	const DtkMediaImageCodec *jpeg = dtk_media_image_find_codec("jpeg");
	CHECK(jpeg != NULL);
	if (jpeg)
		CHECK(strcmp(jpeg->backend, "stb_image") == 0 ||
		      strcmp(jpeg->backend, "libjpeg") == 0);
}

static void test_corrupt_and_bounds(void)
{
	/* Truncated real fixtures must fail cleanly. */
	const gchar *files[] = { "fixture.jpg", "fixture.bmp", "fixture.gif",
	                         "fixture.pnm", "fixture.tga" };
	for (gsize i = 0; i < G_N_ELEMENTS(files); i++) {
		guint8 *data = NULL;
		gsize size = 0;
		CHECK(read_fixture(files[i], &data, &size));
		GError *error = NULL;
		DtkMediaImage *img = dtk_media_image_decode(data, 12, &error);
		if (img) {
			/* Unlikely but some formats may survive a tiny prefix only if
			 * padding is ignored; validate dimensions and free. */
			CHECK(dtk_media_image_get_width(img) > 0);
			dtk_media_image_unref(img);
		} else {
			CHECK(error != NULL);
			if (error)
				g_error_free(error);
		}
		if (data)
			g_free(data);
	}
	/* Garbage and empty input */
	GError *error = NULL;
	const guint8 garbage[] = "not an image, definitely not an image";
	DtkMediaImage *img = dtk_media_image_decode(garbage, sizeof(garbage) - 1, &error);
	CHECK(img == NULL);
	CHECK(error != NULL && error->code == DTK_MEDIA_ERROR_UNSUPPORTED);
	if (error)
		g_error_free(error);
	error = NULL;
	CHECK(dtk_media_image_decode(garbage, 0, &error) == NULL);
	CHECK(error != NULL && error->code == DTK_MEDIA_ERROR_INVALID_ARGUMENT);
	if (error)
		g_error_free(error);

	/* Oversized BMP dimensions must be rejected before pixel allocation. */
	guint8 bmp[54];
	memset(bmp, 0, sizeof(bmp));
	bmp[0] = 'B';
	bmp[1] = 'M';
	bmp[10] = 54;
	bmp[14] = 40; /* BITMAPINFOHEADER size */
	guint32 w = 100000, h = 100000;
	memcpy(bmp + 18, &w, 4);
	memcpy(bmp + 22, &h, 4);
	bmp[26] = 1;
	bmp[28] = 32;
	CHECK(dtk_media_image_probe(bmp, sizeof(bmp)) != NULL);
	error = NULL;
	img = dtk_media_image_decode(bmp, sizeof(bmp), &error);
	CHECK(img == NULL);
	CHECK(error != NULL && (error->code == DTK_MEDIA_ERROR_INVALID_DATA ||
	                        error->code == DTK_MEDIA_ERROR_UNSUPPORTED));
	if (error)
		g_error_free(error);

	/* Oversized PNM dimensions */
	const gchar *pnm = "P6\n100000 100000\n255\n";
	error = NULL;
	img = dtk_media_image_decode((const guint8 *)pnm, strlen(pnm), &error);
	CHECK(img == NULL);
	CHECK(error != NULL);
	if (error)
		g_error_free(error);
}

static void test_malformed_mutations(void)
{
	const gchar *files[] = { "fixture.jpg", "fixture.bmp", "fixture.gif",
	                         "fixture.pnm", "fixture.tga" };
	guint32 rng = 0x12345678u;
	for (gsize f = 0; f < G_N_ELEMENTS(files); f++) {
		guint8 *orig = NULL;
		gsize size = 0;
		if (!read_fixture(files[f], &orig, &size))
			continue;
		guint8 *mut = g_malloc(size ? size : 1);
		for (int iter = 0; iter < 60; iter++) {
			memcpy(mut, orig, size);
			rng = rng * 1664525u + 1013904223u;
			gsize msize = size;
			if (iter % 3 == 0 && size > 8)
				msize = 8 + (rng % (size - 8));
			guint flips = 1 + ((rng >> 16) % 4);
			for (guint k = 0; k < flips && msize > 0; k++) {
				rng = rng * 1664525u + 1013904223u;
				gsize pos = (rng >> 8) % msize;
				mut[pos] ^= (guint8)(1u + ((rng >> 24) & 0x7f));
			}
			GError *error = NULL;
			DtkMediaImage *img = dtk_media_image_decode(mut, msize, &error);
			if (img) {
				gsize psize = 0;
				const guint8 *px = dtk_media_image_get_pixels(img, &psize);
				CHECK(px != NULL && psize == img->pixels_size);
				CHECK(dtk_media_image_get_width(img) > 0 &&
				      dtk_media_image_get_width(img) <= 8192);
				CHECK(dtk_media_image_get_height(img) > 0 &&
				      dtk_media_image_get_height(img) <= 8192);
				dtk_media_image_unref(img);
				CHECK(error == NULL);
			} else {
				CHECK(error != NULL);
				if (error)
					g_error_free(error);
			}
		}
		g_free(mut);
		g_free(orig);
	}
}

static void test_cover_from_stream(void)
{
	gchar *path = fixture_path("test.flac");
	GError *error = NULL;
	DtkMediaStream *stream = dtk_media_stream_new_for_path(path, &error);
	CHECK(stream != NULL);
	if (stream) {
		GBytes *cover = dtk_media_stream_get_cover(stream, NULL);
		CHECK(cover != NULL);
		if (cover) {
			DtkMediaImage *img = dtk_media_image_decode_bytes(cover, &error);
			CHECK(img != NULL);
			if (img) {
				CHECK(dtk_media_image_get_width(img) == 16);
				CHECK(dtk_media_image_get_height(img) == 16);
				dtk_media_image_unref(img);
			}
			g_bytes_unref(cover);
		}
		g_object_unref(stream);
	}
	g_free(path);
}

static void test_image_constructors(void)
{
	DtkMediaImage *img = dtk_media_image_new(3, 2, DTK_MEDIA_IMAGE_FORMAT_RGB8);
	CHECK(img != NULL);
	if (img) {
		CHECK(dtk_media_image_get_width(img) == 3);
		CHECK(dtk_media_image_get_height(img) == 2);
		CHECK(dtk_media_image_get_stride(img) == 9);
		gsize psize = 0;
		const guint8 *px = dtk_media_image_get_pixels(img, &psize);
		CHECK(px != NULL && psize == 18);
		dtk_media_image_unref(img);
	}
	CHECK(dtk_media_image_new(0, 2, DTK_MEDIA_IMAGE_FORMAT_RGBA8) == NULL);
	CHECK(dtk_media_image_new(2, 2, (DtkMediaImageFormat)99) == NULL);
	guint8 src[16];
	memset(src, 0x7f, sizeof(src));
	img = dtk_media_image_new_copy(2, 2, DTK_MEDIA_IMAGE_FORMAT_RGBA8, src, sizeof(src));
	CHECK(img != NULL);
	if (img) {
		const guint8 *px = dtk_media_image_get_pixels(img, NULL);
		CHECK(px != NULL && px[0] == 0x7f && px[15] == 0x7f);
		dtk_media_image_unref(img);
	}
	guint8 *raw = g_malloc(16);
	memset(raw, 0x22, 16);
	CHECK(dtk_media_image_new_take(2, 2, DTK_MEDIA_IMAGE_FORMAT_RGBA8, raw, 15) == NULL);
	img = dtk_media_image_new_take(2, 2, DTK_MEDIA_IMAGE_FORMAT_RGBA8, raw, 16);
	CHECK(img != NULL);
	if (img)
		dtk_media_image_unref(img);
}

int main(void)
{
	test_fixture_format("fixture.jpg", "jpeg", 25, FALSE);
#ifndef DTK_MEDIA_SYSTEM_TEST
	/* System test enables libjpeg if present on the host; tolerance is safe. */
#endif
	test_fixture_format("fixture.bmp", "bmp", 0, FALSE);
	test_fixture_format("fixture.gif", "gif", 2, TRUE);
	test_fixture_format("fixture.pnm", "pnm", 0, FALSE);
	test_fixture_format("fixture.tga", "tga", 0, FALSE);
	const DtkMediaImageCodec *webp = dtk_media_image_find_codec("webp");
	if (webp)
		test_fixture_format("fixture.webp", "webp", 25, FALSE);
	const DtkMediaImageCodec *tiff = dtk_media_image_find_codec("tiff");
	if (tiff)
		test_fixture_format("fixture.tiff", "tiff", 0, FALSE);
	test_png_core_boundary_and_registry();
	test_corrupt_and_bounds();
	test_malformed_mutations();
	test_cover_from_stream();
	test_image_constructors();
	if (failures) {
		fprintf(stderr, "%d image test checks failed\n", failures);
		return 1;
	}
	printf("media-image: OK\n");
	return 0;
}
