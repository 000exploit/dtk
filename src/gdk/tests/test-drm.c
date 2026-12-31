/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Tests for the DTK GDK DRM/KMS backend.
 *
 * The pure helper/unit tests always run without hardware (mode selection,
 * framebuffer geometry checks, placement/scaling, connector names, evdev
 * keysym mapping and event parsing, backend registration/probe errors).
 * The live modeset test is opt-in: set DTK_DRM_ALLOW_TEST=1 and
 * DTK_DRM_TEST_DEVICE=/dev/dri/cardN (optionally DTK_DRM_CONNECTOR=DP-1,
 * DTK_DRM_MODE=1920x1080@60).  It creates a window, verifies page flips and
 * destroys/closes everything so the previous CRTC state is restored.
 */
#include "gdk-private.h"
#include "backends/drm-private.h"
#include "backends/drm-kernels.h"
#include <gtk/gtk.h>

#include <errno.h>
#include <linux/input.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static void test_registration_and_probe(void)
{
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("GDK_BACKEND");
	dtk_gdk_backends_register_builtin();
	const DtkGdkBackend *drm = dtk_gdk_backend_lookup("drm");
	CHECK(drm != NULL);
	if (!drm) {
		unsetenv("DTK_DRM_DEVICE");
		return;
	}
	CHECK(strcmp(drm->name, "drm") == 0);
	CHECK(drm->probe != NULL && drm->display_open != NULL && drm->surface_create != NULL);

	setenv("DTK_DRM_DEVICE", "/nonexistent/dtk-drm-card", 1);
	GError *error = NULL;
	CHECK(!drm->probe(&error));
	CHECK(error != NULL);
	if (error) {
		CHECK(strstr(error->message, "/nonexistent/dtk-drm-card") != NULL);
		CHECK(strstr(error->message, "not found") != NULL ||
		      strstr(error->message, "No such") != NULL);
		g_clear_error(&error);
	}
	char *log = NULL;
	CHECK(g_strcmp0(dtk_gdk_backend_select_for_test("drm,headless", &log), "headless") == 0);
	CHECK(log && strstr(log, "drm") != NULL);
	CHECK(log && strstr(log, "unavailable") != NULL);
	g_free(log);
	log = NULL;

	/* /dev/null opens but is not a KMS device: probe must fail cleanly. */
	setenv("DTK_DRM_DEVICE", "/dev/null", 1);
	CHECK(!drm->probe(&error));
	CHECK(error != NULL);
	if (error) {
		CHECK(strstr(error->message, "/dev/null") != NULL);
		g_clear_error(&error);
	}
	log = NULL;
	CHECK(g_strcmp0(dtk_gdk_backend_select_for_test("drm,headless", &log), "headless") == 0);
	CHECK(log && strstr(log, "drm") != NULL && strstr(log, "unavailable") != NULL);
	g_free(log);

	unsetenv("DTK_DRM_DEVICE");
}

static void test_mode_helpers(void)
{
	DtkDrmModeRequest req;
	memset(&req, 0xAA, sizeof(req));
	CHECK(dtk_drm_parse_mode_spec("1920x1080", &req));
	CHECK(req.width == 1920 && req.height == 1080 && req.refresh == 0);
	CHECK(dtk_drm_parse_mode_spec("1280x720@60", &req));
	CHECK(req.width == 1280 && req.height == 720 && req.refresh == 60);
	CHECK(dtk_drm_parse_mode_spec(" 800X600@59 ", &req));
	CHECK(req.width == 800 && req.height == 600 && req.refresh == 59);
	CHECK(!dtk_drm_parse_mode_spec(NULL, &req));
	CHECK(!dtk_drm_parse_mode_spec("", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920x", &req));
	CHECK(!dtk_drm_parse_mode_spec("x1080", &req));
	CHECK(!dtk_drm_parse_mode_spec("0x1080", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920x0", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920x1080@", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920x1080@0", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920x1080@60x", &req));
	CHECK(!dtk_drm_parse_mode_spec("-1x1080", &req));
	CHECK(!dtk_drm_parse_mode_spec("99999999999x10", &req));
	CHECK(!dtk_drm_parse_mode_spec("1920x1080x2", &req));

	CHECK(dtk_drm_mode_vrefresh(148500, 2200, 1125) == 60);
	CHECK(dtk_drm_mode_vrefresh(0, 2200, 1125) == 0);
	CHECK(dtk_drm_mode_vrefresh(148500, 0, 1125) == 0);
	CHECK(dtk_drm_mode_vrefresh(148500, 2200, 0) == 0);

	DtkDrmModeCandidate modes[] = {
		{ 0, 0, 60, TRUE, FALSE },
		{ 800, 600, 60, TRUE, FALSE },
		{ 1024, 768, 60, FALSE, TRUE },
		{ 1920, 1080, 60, FALSE, FALSE },
		{ 1920, 1080, 50, FALSE, FALSE },
	};
	guint n = G_N_ELEMENTS(modes);
	DtkDrmModeRequest none = { 0, 0, 0 };
	CHECK(dtk_drm_choose_mode(modes, n, NULL) == 1);
	CHECK(dtk_drm_choose_mode(modes, n, &none) == 1);
	DtkDrmModeRequest r1024 = { 1024, 768, 0 };
	CHECK(dtk_drm_choose_mode(modes, n, &r1024) == 2);
	DtkDrmModeRequest r1080 = { 1920, 1080, 60 };
	CHECK(dtk_drm_choose_mode(modes, n, &r1080) == 3);
	DtkDrmModeRequest r1080_50 = { 1920, 1080, 50 };
	CHECK(dtk_drm_choose_mode(modes, n, &r1080_50) == 4);
	DtkDrmModeRequest r1080_30 = { 1920, 1080, 30 };
	CHECK(dtk_drm_choose_mode(modes, n, &r1080_30) == -1);
	DtkDrmModeRequest rmissing = { 640, 480, 0 };
	CHECK(dtk_drm_choose_mode(modes, n, &rmissing) == -1);

	DtkDrmModeCandidate only_current[] = {
		{ 0, 0, 0, FALSE, FALSE },
		{ 640, 480, 60, FALSE, TRUE },
		{ 800, 600, 60, FALSE, FALSE },
	};
	CHECK(dtk_drm_choose_mode(only_current, 3, NULL) == 1);
	DtkDrmModeCandidate no_preferred_or_current[] = {
		{ 320, 200, 60, FALSE, FALSE },
		{ 400, 300, 60, FALSE, FALSE },
	};
	CHECK(dtk_drm_choose_mode(no_preferred_or_current, 2, NULL) == 0);
	DtkDrmModeCandidate invalid[] = { { 0, 480, 60, TRUE, FALSE } };
	CHECK(dtk_drm_choose_mode(invalid, 1, NULL) == -1);
	CHECK(dtk_drm_choose_mode(NULL, 0, NULL) == -1);
}

static gboolean near_double(double a, double b, double eps)
{
	double d = a - b;
	if (d < 0)
		d = -d;
	return d <= eps;
}

static void test_scale_helpers(void)
{
	guint8 edid[128];
	memset(edid, 0, sizeof(edid));
	edid[0] = 0x00;
	for (int i = 1; i < 7; i++)
		edid[i] = 0xff;
	edid[7] = 0x00;
	edid[21] = 7;  /* 70 mm */
	edid[22] = 14; /* 140 mm */
	double edid_dpi = hypot(1080.0, 2160.0) * 25.4 / hypot(70.0, 140.0);
	CHECK(near_double(dtk_drm_dpi_from_edid(edid, sizeof(edid), 1080, 2160),
			  edid_dpi, 0.01));
	CHECK(dtk_drm_dpi_from_edid(edid, 64, 1080, 2160) == 0.0);
	CHECK(dtk_drm_dpi_from_edid(NULL, sizeof(edid), 1080, 2160) == 0.0);
	edid[0] = 0x01;
	CHECK(dtk_drm_dpi_from_edid(edid, sizeof(edid), 1080, 2160) == 0.0);
	edid[0] = 0x00;
	edid[21] = 0;
	CHECK(dtk_drm_dpi_from_edid(edid, sizeof(edid), 1080, 2160) == 0.0);

	/* No EDID DPI and no explicit override: sane 1.0 fallback. */
	DtkDrmScaleResult r = dtk_drm_resolve_scale(0.0, NULL, NULL);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_DEFAULT);
	CHECK(near_double(r.scale, 1.0, 1e-9));
	CHECK(!r.scale_env_invalid && !r.dpi_env_invalid);

	/* EDID DPI drives automatic scale, clamped 1.0..3.0. */
	r = dtk_drm_resolve_scale(400.0, NULL, NULL);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_EDID);
	CHECK(near_double(r.scale, 2.5, 1e-9));
	r = dtk_drm_resolve_scale(160.0, NULL, NULL);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_EDID);
	CHECK(near_double(r.scale, 1.0, 1e-9));
	r = dtk_drm_resolve_scale(1000.0, NULL, NULL);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_EDID);
	CHECK(near_double(r.scale, 3.0, 1e-9));
	r = dtk_drm_resolve_scale(4000.0, NULL, NULL);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_DEFAULT);
	CHECK(near_double(r.scale, 1.0, 1e-9));
	r = dtk_drm_resolve_scale(50.0, NULL, NULL);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_DEFAULT);
	CHECK(near_double(r.scale, 1.0, 1e-9));

	/* Explicit env overrides take precedence over EDID detection. */
	r = dtk_drm_resolve_scale(400.0, "2", "480");
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_ENV_SCALE);
	CHECK(near_double(r.scale, 2.0, 1e-9));
	r = dtk_drm_resolve_scale(400.0, NULL, "320");
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_ENV_DPI);
	CHECK(near_double(r.scale, 2.0, 1e-9));
	r = dtk_drm_resolve_scale(0.0, NULL, "50");
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_ENV_DPI);
	CHECK(near_double(r.scale, 0.5, 1e-9));
	r = dtk_drm_resolve_scale(0.0, NULL, "99999");
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_ENV_DPI);
	CHECK(near_double(r.scale, 4.0, 1e-9));

	/* Invalid env values warn-and-ignore, falling back to EDID/default. */
	r = dtk_drm_resolve_scale(400.0, "9", NULL);
	CHECK(r.scale_env_invalid);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_EDID);
	CHECK(near_double(r.scale, 2.5, 1e-9));
	r = dtk_drm_resolve_scale(0.0, "9", NULL);
	CHECK(r.scale_env_invalid);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_DEFAULT);
	CHECK(near_double(r.scale, 1.0, 1e-9));
	r = dtk_drm_resolve_scale(400.0, "abc", "400");
	CHECK(r.scale_env_invalid);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_ENV_DPI);
	CHECK(near_double(r.scale, 2.5, 1e-9));
	r = dtk_drm_resolve_scale(400.0, NULL, "-5");
	CHECK(r.dpi_env_invalid);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_EDID);
	CHECK(near_double(r.scale, 2.5, 1e-9));
	r = dtk_drm_resolve_scale(400.0, "", "");
	CHECK(!r.scale_env_invalid && !r.dpi_env_invalid);
	CHECK(r.source == DTK_DRM_SCALE_SOURCE_EDID);
	CHECK(near_double(r.scale, 2.5, 1e-9));

	int lw = 0, lh = 0;
	dtk_drm_logical_size(1080, 2160, 2.5, &lw, &lh);
	CHECK(lw == 432 && lh == 864);
	dtk_drm_logical_size(1080, 2160, 2.50625, &lw, &lh);
	CHECK(lw == 431 && lh == 862);
	dtk_drm_logical_size(1080, 2160, 1.0, &lw, &lh);
	CHECK(lw == 1080 && lh == 2160);
	dtk_drm_logical_size(1080, 2160, 0.0, &lw, &lh);
	CHECK(lw == 1080 && lh == 2160);
	dtk_drm_logical_size(1080, 2160, 1000.0, &lw, &lh);
	CHECK(lw == 1 && lh == 2);

	DtkDrmScaleFilter filter = DTK_DRM_SCALE_FILTER_NEAREST;
	CHECK(dtk_drm_parse_scale_filter("nearest", &filter));
	CHECK(filter == DTK_DRM_SCALE_FILTER_NEAREST);
	CHECK(dtk_drm_parse_scale_filter("BILINEAR", &filter));
	CHECK(filter == DTK_DRM_SCALE_FILTER_BILINEAR);
	CHECK(dtk_drm_parse_scale_filter(NULL, &filter));
	CHECK(filter == DTK_DRM_SCALE_FILTER_NEAREST);
	CHECK(!dtk_drm_parse_scale_filter("cubic", &filter));
	CHECK(!dtk_drm_parse_scale_filter("bilinear", NULL));
	CHECK(dtk_drm_default_scale_filter(2.507) == DTK_DRM_SCALE_FILTER_BILINEAR);
	CHECK(dtk_drm_default_scale_filter(1.0) == DTK_DRM_SCALE_FILTER_NEAREST);
	CHECK(dtk_drm_default_scale_filter(2.0) == DTK_DRM_SCALE_FILTER_NEAREST);
	CHECK(dtk_drm_default_scale_filter(0.5) == DTK_DRM_SCALE_FILTER_NEAREST);
}

static void test_fb_and_placement(void)
{
	CHECK(dtk_drm_validate_fb_geometry(1920, 1080, 7680, 7680ULL * 1080, 32));
	CHECK(dtk_drm_validate_fb_geometry(1920, 1080, 8192, 8192ULL * 1080, 32));
	CHECK(!dtk_drm_validate_fb_geometry(0, 1080, 7680, 7680ULL * 1080, 32));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 0, 7680, 7680ULL * 1080, 32));
	CHECK(!dtk_drm_validate_fb_geometry(20000, 1080, 80000, 80000ULL * 1080, 32));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 1080, 7679, 7680ULL * 1080, 32));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 1080, 7680, 7680ULL * 1080 - 1, 32));
	CHECK(dtk_drm_validate_fb_geometry(1920, 1080, 5760, 5760ULL * 1080, 24));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 1080, 7680, 7680ULL * 1080, 0));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 1080, 7680, 7680ULL * 1080, 7));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 1080, 7680, 7680ULL * 1080, 72));
	CHECK(!dtk_drm_validate_fb_geometry(1920, 1080, 0, 7680ULL * 1080, 32));

	int x = -1, y = -1, w = -1, h = -1;
	CHECK(dtk_drm_fit_rect(320, 240, 1920, 1080, &x, &y, &w, &h));
	CHECK(x == 240 && y == 0 && w == 1440 && h == 1080);
	CHECK(dtk_drm_fit_rect(1920, 1080, 320, 240, &x, &y, &w, &h));
	CHECK(x == 0 && y == 30 && w == 320 && h == 180);
	CHECK(dtk_drm_fit_rect(640, 480, 640, 480, &x, &y, &w, &h));
	CHECK(x == 0 && y == 0 && w == 640 && h == 480);
	CHECK(dtk_drm_fit_rect(1, 100, 100, 100, &x, &y, &w, &h));
	CHECK(x == 49 && y == 0 && w == 1 && h == 100);
	CHECK(dtk_drm_fit_rect(1000, 1, 100, 100, &x, &y, &w, &h));
	CHECK(x == 0 && y == 49 && w == 100 && h == 1);
	CHECK(!dtk_drm_fit_rect(0, 100, 100, 100, &x, &y, &w, &h));
	CHECK(!dtk_drm_fit_rect(100, 100, 100000, 100, &x, &y, &w, &h));
	CHECK(x == 0 && y == 0 && w == 0 && h == 0);

	guint32 src_pixels[4] = { 0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu };
	DtkPaintSurface src = {
		.width = 2, .height = 2, .stride = 8,
		.pixels = (guint8 *)src_pixels, .format = DTK_PAINT_ARGB8888,
	};
	guint8 dst[64];
	memset(dst, 0xAA, sizeof(dst));
	CHECK(dtk_drm_blit_surface(dst, 2, 2, 8, 16, &src));
	CHECK(memcmp(dst, src_pixels, 16) == 0);
	memset(dst, 0xAA, sizeof(dst));
	CHECK(dtk_drm_blit_surface(dst, 2, 2, 16, 32, &src));
	CHECK(memcmp(dst, src_pixels, 8) == 0);
	CHECK(memcmp(dst + 16, (guint8 *)src_pixels + 8, 8) == 0);
	CHECK(dst[8] == 0xAA && dst[15] == 0xAA);
	memset(dst, 0xAA, sizeof(dst));
	CHECK(dtk_drm_blit_surface(dst, 4, 4, 16, 64, &src));
	guint32 out_pixels[16];
	memcpy(out_pixels, dst, sizeof(out_pixels));
	CHECK(out_pixels[0] == 0xffff0000u && out_pixels[1] == 0xffff0000u &&
	      out_pixels[2] == 0xff00ff00u && out_pixels[3] == 0xff00ff00u);
	CHECK(out_pixels[4] == 0xffff0000u && out_pixels[5] == 0xffff0000u);
	CHECK(out_pixels[8] == 0xff0000ffu && out_pixels[10] == 0xffffffffu);
	guint32 src2_pixels[2] = { 0xffff0000u, 0xff00ff00u };
	DtkPaintSurface src2 = {
		.width = 2, .height = 1, .stride = 8,
		.pixels = (guint8 *)src2_pixels, .format = DTK_PAINT_ARGB8888,
	};
	memset(dst, 0xAA, sizeof(dst));
	CHECK(dtk_drm_blit_surface(dst, 4, 4, 16, 64, &src2));
	memcpy(out_pixels, dst, sizeof(out_pixels));
	CHECK(out_pixels[0] == 0 && out_pixels[3] == 0);
	CHECK(out_pixels[4] == 0xffff0000u && out_pixels[5] == 0xffff0000u &&
	      out_pixels[6] == 0xff00ff00u && out_pixels[7] == 0xff00ff00u);
	CHECK(out_pixels[12] == 0 && out_pixels[15] == 0);
	CHECK(!dtk_drm_blit_surface(NULL, 4, 4, 16, 64, &src));
	CHECK(!dtk_drm_blit_surface(dst, 4, 4, 16, 64, NULL));
	CHECK(!dtk_drm_blit_surface(dst, 4, 4, 8, 64, &src));
	CHECK(!dtk_drm_blit_surface(dst, 4, 4, 16, 32, &src));
	src2.stride = 4;
	CHECK(!dtk_drm_blit_surface(dst, 4, 4, 16, 64, &src2));

	/* Bilinear scaling: 2x2 corners blended into a 5x5 target. */
	guint32 bil_pixels[4] = { 0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu };
	DtkPaintSurface bil = {
		.width = 2, .height = 2, .stride = 8,
		.pixels = (guint8 *)bil_pixels, .format = DTK_PAINT_ARGB8888,
	};
	guint32 bil_dst[25];
	memset(bil_dst, 0, sizeof(bil_dst));
	CHECK(dtk_drm_blit_surface_filtered((guint8 *)bil_dst, 5, 5, 20, sizeof(bil_dst),
					    &bil, DTK_DRM_SCALE_FILTER_BILINEAR));
	CHECK(bil_dst[0] == 0xffff0000u);
	CHECK(bil_dst[4] == 0xff00ff00u);
	CHECK(bil_dst[20] == 0xff0000ffu);
	CHECK(bil_dst[24] == 0xffffffffu);
	CHECK((bil_dst[12] >> 24) == 0xffu);
	for (int shift = 0; shift < 24; shift += 8) {
		guint32 c = (bil_dst[12] >> shift) & 0xffu;
		CHECK(c >= 127 && c <= 128);
	}
	memset(bil_dst, 0, sizeof(bil_dst));
	CHECK(dtk_drm_blit_surface_filtered((guint8 *)bil_dst, 5, 5, 20, sizeof(bil_dst),
					    &bil, DTK_DRM_SCALE_FILTER_NEAREST));
	CHECK(bil_dst[0] == 0xffff0000u && bil_dst[4] == 0xff00ff00u);
	CHECK(bil_dst[24] == 0xffffffffu);

	/* Fractional 2.507x upscale: bilinear stays smooth across edges while
	 * producing an opaque output in the target geometry. */
	{
		const int sw = 16, sh = 16, dw = 40, dh = 40;
		guint32 small[16 * 16];
		guint32 big[40 * 40];
		for (int i = 0; i < sw * sh; i++)
			small[i] = 0xff102030u;
		DtkPaintSurface fs = {
			.width = sw, .height = sh, .stride = sw * 4,
			.pixels = (guint8 *)small, .format = DTK_PAINT_ARGB8888,
		};
		memset(big, 0, sizeof(big));
		CHECK(dtk_drm_blit_surface_filtered((guint8 *)big, dw, dh, dw * 4,
						    sizeof(big), &fs,
						    DTK_DRM_SCALE_FILTER_BILINEAR));
		for (int i = 0; i < dw * dh; i++)
			CHECK(big[i] == 0xff102030u);
	}

	/* Logical 431x862 maps exactly onto 1080x2160 physical pixels. */
	int fx = -1, fy = -1, fw = 0, fh = 0;
	CHECK(dtk_drm_fit_rect(431, 862, 1080, 2160, &fx, &fy, &fw, &fh));
	CHECK(fx == 0 && fy == 0 && fw == 1080 && fh == 2160);
	double dx = 0, dy = 0;
	dtk_drm_map_display_to_logical(100.0, 50.0, 1920, 1080, 1920, 1080, &dx, &dy);
	CHECK(dx == 100.0 && dy == 50.0);
	dtk_drm_map_display_to_logical(-10.0, 5000.0, 1920, 1080, 1920, 1080, &dx, &dy);
	CHECK(dx == 0.0 && dy == 1079.0);
	dtk_drm_map_display_to_logical(240.0, 0.0, 1920, 1080, 320, 240, &dx, &dy);
	CHECK(dx == 0.0 && dy == 0.0);
	dtk_drm_map_display_to_logical(240.0 + 1439.0, 1079.0, 1920, 1080, 320, 240, &dx,
				       &dy);
	CHECK(dx > 318.99 && dx < 319.01 && dy > 238.99 && dy < 239.01);
	dtk_drm_map_display_to_logical(960.0, 540.0, 1920, 1080, 320, 240, &dx, &dy);
	CHECK(dx > 159.5 && dx < 160.5 && dy > 119.5 && dy < 120.5);
	dtk_drm_map_display_to_logical(-100.0, 540.0, 1920, 1080, 320, 240, &dx, &dy);
	CHECK(dx == 0.0);
	dtk_drm_map_display_to_logical(0.0, 0.0, 1080, 2160, 431, 862, &dx, &dy);
	CHECK(dx == 0.0 && dy == 0.0);
	dtk_drm_map_display_to_logical(1079.0, 2159.0, 1080, 2160, 431, 862, &dx, &dy);
	CHECK(dx == 430.0 && dy == 861.0);
	dtk_drm_map_display_to_logical(540.0, 1080.0, 1080, 2160, 431, 862, &dx, &dy);
	CHECK(dx > 214.0 && dx < 216.0 && dy > 429.0 && dy < 432.0);

	char name[32];
	dtk_drm_connector_name(10, 1, name, sizeof(name));
	CHECK(strcmp(name, "DP-1") == 0);
	dtk_drm_connector_name(11, 2, name, sizeof(name));
	CHECK(strcmp(name, "HDMI-A-2") == 0);
	dtk_drm_connector_name(16, 1, name, sizeof(name));
	CHECK(strcmp(name, "DSI-1") == 0);
	dtk_drm_connector_name(14, 1, name, sizeof(name));
	CHECK(strcmp(name, "eDP-1") == 0);
	dtk_drm_connector_name(999, 3, name, sizeof(name));
	CHECK(strcmp(name, "Unknown-3") == 0);
	dtk_drm_connector_name(10, 123456, name, 8);
	CHECK(strlen(name) == 7);
	dtk_drm_connector_name(10, 1, NULL, 0);
}

static void test_blit_scalar_parity(void)
{
	const int sw = 47, sh = 61;
	guint32 pixels[47 * 61];
	for (int i = 0; i < sw * sh; i++) {
		guint32 v = (guint32)i * 2654435761u;
		pixels[i] = 0xff000000u | (v & 0x00ffffffu);
	}
	DtkPaintSurface src = {
		.width = sw,
		.height = sh,
		.stride = sw * 4,
		.pixels = (guint8 *)pixels,
		.format = DTK_PAINT_ARGB8888,
	};
	const struct {
		uint32_t w, h;
	} sizes[] = {
		{ 113, 149 }, /* fractional upscale, non-multiple-of-4 width */
		{ 97, 97 },   /* vertical letterbox */
		{ 127, 97 },  /* horizontal letterbox */
	};
	DtkDrmScaleFilter filters[] = { DTK_DRM_SCALE_FILTER_NEAREST,
					DTK_DRM_SCALE_FILTER_BILINEAR };
	for (gsize fi = 0; fi < G_N_ELEMENTS(filters); fi++) {
		for (gsize si = 0; si < G_N_ELEMENTS(sizes); si++) {
			uint32_t dw = sizes[si].w, dh = sizes[si].h;
			size_t bytes = (size_t)dw * dh * 4u;
			guint8 *fast = g_malloc0(bytes);
			guint8 *ref = g_malloc0(bytes);
			CHECK(dtk_drm_blit_surface_filtered(fast, dw, dh, dw * 4, bytes, &src,
							    filters[fi]));
			CHECK(dtk_drm_blit_surface_filtered_scalar(ref, dw, dh, dw * 4, bytes,
								   &src, filters[fi]));
			CHECK(memcmp(fast, ref, bytes) == 0);
			g_free(fast);
			g_free(ref);
		}
	}
}

static void test_keysyms_and_parser(void)
{
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_A, FALSE, FALSE) == 'a');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_A, TRUE, FALSE) == 'A');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_A, FALSE, TRUE) == 'A');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_A, TRUE, TRUE) == 'a');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_1, FALSE, FALSE) == '1');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_1, TRUE, FALSE) == '!');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_1, FALSE, TRUE) == '1');
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_ESC, FALSE, FALSE) == 0xff1b);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_ENTER, FALSE, FALSE) == 0xff0d);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_KPENTER, FALSE, FALSE) == 0xff8d);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_TAB, FALSE, FALSE) == 0xff09);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_BACKSPACE, FALSE, FALSE) == 0xff08);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_LEFT, FALSE, FALSE) == 0xff51);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_F1, FALSE, FALSE) == 0xffbe);
	CHECK(dtk_drm_evdev_key_to_keysym(KEY_SPACE, FALSE, FALSE) == ' ');
	CHECK(dtk_drm_evdev_key_to_keysym(0x2ff, FALSE, FALSE) == 0);
	CHECK(dtk_drm_evdev_key_to_keysym(0x10000, FALSE, FALSE) == 0);

	CHECK(dtk_drm_evdev_scale_abs(0, 0, 1000, 1000) == 0);
	CHECK(dtk_drm_evdev_scale_abs(500, 0, 1000, 1000) == 499);
	CHECK(dtk_drm_evdev_scale_abs(1000, 0, 1000, 1000) == 999);
	CHECK(dtk_drm_evdev_scale_abs(-50, 0, 1000, 1000) == 0);
	CHECK(dtk_drm_evdev_scale_abs(5000, 0, 1000, 1000) == 999);
	CHECK(dtk_drm_evdev_scale_abs(5, 5, 5, 100) == 0);
	CHECK(dtk_drm_evdev_scale_abs(50, -100, 100, 201) == 150);
	CHECK(dtk_drm_evdev_scale_abs(5, 0, 10, 0) == 0);

	struct input_event ev;
	DtkDrmEvEvent out[DTK_DRM_EVDEV_MAX_OUT];
	DtkDrmEvdevParser p;

	/* Relative mouse: motion, clamping, buttons, wheel. */
	dtk_drm_evdev_parser_init(&p, 1000, 500);
	p.has_rel = TRUE;
	p.rel_x = 500.0;
	p.rel_y = 250.0;
	memset(&ev, 0, sizeof(ev));
	ev.type = EV_REL;
	ev.code = REL_X;
	ev.value = 10;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.code = REL_Y;
	ev.value = -5;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	ev.value = 0;
	guint n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1);
	if (n == 1) {
		CHECK(out[0].kind == DTK_DRM_EV_MOTION);
		CHECK(out[0].x == 510.0 && out[0].y == 245.0);
	}
	ev.type = EV_REL;
	ev.code = REL_X;
	ev.value = 100000;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.code = REL_Y;
	ev.value = 100000;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_MOTION && out[0].x == 999.0 &&
	      out[0].y == 499.0);

	ev.type = EV_KEY;
	ev.code = BTN_LEFT;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_BUTTON && out[0].button == 1 &&
	      out[0].press && (out[0].state & GDK_BUTTON1_MASK) != 0);
	ev.type = EV_KEY;
	ev.code = BTN_LEFT;
	ev.value = 0;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_BUTTON && !out[0].press &&
	      (out[0].state & GDK_BUTTON1_MASK) == 0);
	ev.type = EV_KEY;
	ev.code = BTN_RIGHT;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.code = BTN_MIDDLE;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 2 && out[0].button == GDK_BUTTON_SECONDARY &&
	      out[1].button == GDK_BUTTON_MIDDLE);
	ev.type = EV_REL;
	ev.code = REL_WHEEL;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.code = REL_HWHEEL;
	ev.value = -1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_SCROLL && out[0].dy == -1.0 &&
	      out[0].dx == 1.0);

	/* Keyboard: shift/caps, modifier state, release, unknown key. */
	dtk_drm_evdev_parser_init(&p, 800, 600);
	p.has_keyboard = TRUE;
	ev.type = EV_KEY;
	ev.code = KEY_LEFTSHIFT;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_KEY && out[0].press &&
	      out[0].keyval == 0xffe1 && (out[0].state & GDK_SHIFT_MASK) != 0);
	ev.type = EV_KEY;
	ev.code = KEY_A;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].keyval == 'A' && out[0].press &&
	      (out[0].state & GDK_SHIFT_MASK) != 0);
	ev.type = EV_KEY;
	ev.code = KEY_A;
	ev.value = 0;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].keyval == 'A' && !out[0].press);
	ev.type = EV_KEY;
	ev.code = KEY_LEFTSHIFT;
	ev.value = 0;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	(void)dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	ev.type = EV_KEY;
	ev.code = KEY_CAPSLOCK;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].keyval == 0xffe5 && (out[0].state & GDK_LOCK_MASK) != 0);
	ev.type = EV_KEY;
	ev.code = KEY_A;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].keyval == 'A');
	ev.type = EV_KEY;
	ev.code = KEY_1;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].keyval == '1');
	ev.type = EV_KEY;
	ev.code = 0x2ff;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);

	/* Absolute touchscreen: begin/update/end, SYN_DROPPED. */
	dtk_drm_evdev_parser_init(&p, 1000, 500);
	p.has_abs = TRUE;
	p.abs_x_code = ABS_X;
	p.abs_y_code = ABS_Y;
	p.abs_xmin = 0;
	p.abs_xmax = 1000;
	p.abs_ymin = 0;
	p.abs_ymax = 500;
	ev.type = EV_ABS;
	ev.code = ABS_X;
	ev.value = 500;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.code = ABS_Y;
	ev.value = 250;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_KEY;
	ev.code = BTN_TOUCH;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_TOUCH &&
	      out[0].touch_phase == DTK_DRM_TOUCH_BEGIN && out[0].x == 499.0 &&
	      out[0].y == 249.0);
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_ABS;
	ev.code = ABS_X;
	ev.value = 1000;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].touch_phase == DTK_DRM_TOUCH_UPDATE && out[0].x == 999.0);
	ev.type = EV_KEY;
	ev.code = BTN_TOUCH;
	ev.value = 0;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].touch_phase == DTK_DRM_TOUCH_END && out[0].x == 999.0 &&
	      out[0].y == 249.0);
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);

	ev.type = EV_ABS;
	ev.code = ABS_X;
	ev.value = 100;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_KEY;
	ev.code = BTN_TOUCH;
	ev.value = 1;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_DROPPED;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.code = SYN_REPORT;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);

	/* Protocol-B MT touchscreen (RMI4 style): slots + tracking IDs without
	 * relying on BTN_TOUCH, plus interleaved inactive slots. */
	dtk_drm_evdev_parser_init(&p, 1000, 500);
	p.has_abs = TRUE;
	p.has_mt = TRUE;
	p.abs_x_code = ABS_MT_POSITION_X;
	p.abs_y_code = ABS_MT_POSITION_Y;
	p.abs_xmin = 0;
	p.abs_xmax = 1000;
	p.abs_ymin = 0;
	p.abs_ymax = 500;
	memset(&ev, 0, sizeof(ev));
#define EV_FEED0(t, c, v) \
	do { \
		ev.type = (t); \
		ev.code = (c); \
		ev.value = (v); \
		CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0); \
	} while (0)
	EV_FEED0(EV_ABS, ABS_MT_SLOT, 0);
	EV_FEED0(EV_ABS, ABS_MT_TRACKING_ID, 7);
	EV_FEED0(EV_ABS, ABS_MT_POSITION_X, 200);
	EV_FEED0(EV_ABS, ABS_MT_POSITION_Y, 100);
	/* Trailing inactive slot must not cancel the active contact. */
	EV_FEED0(EV_ABS, ABS_MT_SLOT, 1);
	EV_FEED0(EV_ABS, ABS_MT_TRACKING_ID, -1);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	ev.value = 0;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].kind == DTK_DRM_EV_TOUCH &&
	      out[0].touch_phase == DTK_DRM_TOUCH_BEGIN && out[0].x == 199.0 &&
	      out[0].y == 99.0);
	/* Drag update on slot 0 after an interleaved inactive slot 1. */
	EV_FEED0(EV_ABS, ABS_MT_SLOT, 1);
	EV_FEED0(EV_ABS, ABS_MT_TRACKING_ID, -1);
	EV_FEED0(EV_ABS, ABS_MT_SLOT, 0);
	EV_FEED0(EV_ABS, ABS_MT_POSITION_X, 600);
	EV_FEED0(EV_ABS, ABS_MT_POSITION_Y, 300);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].touch_phase == DTK_DRM_TOUCH_UPDATE &&
	      out[0].x == 599.0 && out[0].y == 299.0);
	/* BTN_TOUCH pointer emulation from the kernel is ignored while slots
	 * track contact state. */
	EV_FEED0(EV_KEY, BTN_TOUCH, 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 0);
	EV_FEED0(EV_ABS, ABS_MT_SLOT, 0);
	EV_FEED0(EV_ABS, ABS_MT_TRACKING_ID, -1);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].touch_phase == DTK_DRM_TOUCH_END && out[0].x == 599.0 &&
	      out[0].y == 299.0);
	/* SYN_DROPPED clears stuck MT slots so the next contact starts fresh. */
	EV_FEED0(EV_ABS, ABS_MT_SLOT, 0);
	EV_FEED0(EV_ABS, ABS_MT_TRACKING_ID, 11);
	EV_FEED0(EV_ABS, ABS_MT_POSITION_X, 100);
	EV_FEED0(EV_ABS, ABS_MT_POSITION_Y, 200);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].touch_phase == DTK_DRM_TOUCH_BEGIN);
	ev.type = EV_SYN;
	ev.code = SYN_DROPPED;
	CHECK(dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out)) == 0);
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n == 1 && out[0].touch_phase == DTK_DRM_TOUCH_END);
	CHECK(!p.mt_active[0]);
#undef EV_FEED0

	/* Pending-event queue saturation must stay bounded. */
	dtk_drm_evdev_parser_init(&p, 100, 100);
	p.has_keyboard = TRUE;
	ev.type = EV_KEY;
	ev.code = KEY_A;
	ev.value = 1;
	for (int i = 0; i < 100; i++)
		(void)dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	ev.type = EV_SYN;
	ev.code = SYN_REPORT;
	n = dtk_drm_evdev_parser_feed(&p, &ev, out, G_N_ELEMENTS(out));
	CHECK(n > 0 && n <= DTK_DRM_EVDEV_MAX_PENDING);
}

static void test_input_module_none(void)
{
	setenv("DTK_DRM_INPUT_DEVICE", "/nonexistent/event0", 1);
	DtkDrmInput *input = dtk_drm_input_new(640, 480);
	CHECK(input != NULL);
	if (input) {
		CHECK(dtk_drm_input_get_count(input) == 0);
		CHECK(dtk_drm_input_get_fd(input, 0) == -1);
		CHECK(dtk_drm_input_get_fd(input, 99) == -1);
		CHECK(!dtk_drm_input_read_fd(input, -1, NULL, NULL));
		dtk_drm_input_free(input);
	}
	unsetenv("DTK_DRM_INPUT_DEVICE");
	setenv("DTK_DRM_NO_INPUT", "1", 1);
	input = dtk_drm_input_new(640, 480);
	CHECK(input != NULL && dtk_drm_input_get_count(input) == 0);
	dtk_drm_input_free(input);
	unsetenv("DTK_DRM_NO_INPUT");
}

static void test_4k_helpers(void)
{
	/* 3840x2160 mode selection: explicit request picks 4K over a preferred
	 * 1080p mode, while the default still follows the preferred mode. */
	DtkDrmModeRequest req;
	CHECK(dtk_drm_parse_mode_spec("3840x2160@60", &req));
	CHECK(req.width == 3840 && req.height == 2160 && req.refresh == 60);
	CHECK(dtk_drm_parse_mode_spec("3840x2160", &req) && req.refresh == 0);
	DtkDrmModeCandidate modes[] = {
		{ 1920, 1080, 60, TRUE, FALSE },
		{ 3840, 2160, 60, FALSE, FALSE },
		{ 3840, 2160, 30, FALSE, FALSE },
	};
	CHECK(dtk_drm_choose_mode(modes, G_N_ELEMENTS(modes), NULL) == 0);
	DtkDrmModeRequest r4k = { 3840, 2160, 0 };
	CHECK(dtk_drm_choose_mode(modes, G_N_ELEMENTS(modes), &r4k) == 1);
	DtkDrmModeRequest r4k60 = { 3840, 2160, 60 };
	CHECK(dtk_drm_choose_mode(modes, G_N_ELEMENTS(modes), &r4k60) == 1);
	DtkDrmModeRequest r4k30 = { 3840, 2160, 30 };
	CHECK(dtk_drm_choose_mode(modes, G_N_ELEMENTS(modes), &r4k30) == 2);
	DtkDrmModeCandidate pref4k[] = {
		{ 1920, 1080, 60, FALSE, TRUE },
		{ 3840, 2160, 60, TRUE, FALSE },
	};
	CHECK(dtk_drm_choose_mode(pref4k, G_N_ELEMENTS(pref4k), NULL) == 1);

	/* Dumb framebuffer geometry / integer checks at 4K. */
	const uint64_t size4k = 15360ULL * 2160ULL;
	CHECK(dtk_drm_validate_fb_geometry(3840, 2160, 15360, size4k, 32));
	CHECK(!dtk_drm_validate_fb_geometry(3840, 2160, 15359, size4k, 32));
	CHECK(!dtk_drm_validate_fb_geometry(3840, 2160, 15360, size4k - 1, 32));
	CHECK(dtk_drm_validate_fb_geometry(3840, 2160, 11520, size4k, 24));
	CHECK(!dtk_drm_validate_fb_geometry(3840, 2160, 11519, size4k, 24));
	CHECK(!dtk_drm_validate_fb_geometry(3840, 2160, 0, size4k, 32));

	/* Logical size and filter selection across 4K scales. */
	int lw = 0, lh = 0;
	const struct { double scale; int w, h; } scales[] = {
		{ 1.0, 3840, 2160 }, { 1.5, 2560, 1440 }, { 2.0, 1920, 1080 },
		{ 2.5, 1536, 864 }, { 2.50625, 1532, 862 },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(scales); i++) {
		dtk_drm_logical_size(3840, 2160, scales[i].scale, &lw, &lh);
		CHECK(lw == scales[i].w && lh == scales[i].h);
	}
	CHECK(dtk_drm_default_scale_filter(1.0) == DTK_DRM_SCALE_FILTER_NEAREST);
	CHECK(dtk_drm_default_scale_filter(2.0) == DTK_DRM_SCALE_FILTER_NEAREST);
	CHECK(dtk_drm_default_scale_filter(1.5) == DTK_DRM_SCALE_FILTER_BILINEAR);
	CHECK(dtk_drm_default_scale_filter(2.5) == DTK_DRM_SCALE_FILTER_BILINEAR);

	/* Placement and display->logical input mapping at 4K. */
	int x = -1, y = -1, w = 0, h = 0;
	CHECK(dtk_drm_fit_rect(3840, 2160, 3840, 2160, &x, &y, &w, &h));
	CHECK(x == 0 && y == 0 && w == 3840 && h == 2160);
	CHECK(dtk_drm_fit_rect(3840, 2160, 1920, 1080, &x, &y, &w, &h));
	CHECK(x == 0 && y == 0 && w == 1920 && h == 1080);
	CHECK(dtk_drm_fit_rect(431, 862, 3840, 2160, &x, &y, &w, &h));
	CHECK(x == 1380 && y == 0 && w == 1080 && h == 2160);
	double dx = -1, dy = -1;
	dtk_drm_map_display_to_logical(0.0, 0.0, 3840, 2160, 3840, 2160, &dx, &dy);
	CHECK(dx == 0.0 && dy == 0.0);
	dtk_drm_map_display_to_logical(3839.0, 2159.0, 3840, 2160, 3840, 2160, &dx, &dy);
	CHECK(dx == 3839.0 && dy == 2159.0);
	dtk_drm_map_display_to_logical(0.0, 0.0, 3840, 2160, 1920, 1080, &dx, &dy);
	CHECK(dx == 0.0 && dy == 0.0);
	dtk_drm_map_display_to_logical(3839.0, 2159.0, 3840, 2160, 1920, 1080, &dx, &dy);
	CHECK(dx == 1919.0 && dy == 1079.0);
	dtk_drm_map_display_to_logical(1920.0, 1080.0, 3840, 2160, 1920, 1080, &dx, &dy);
	CHECK(dx > 959.0 && dx < 961.0 && dy > 539.0 && dy < 541.0);

	/* Full 4K scanout blit from a 16x9 quadrant pattern (nearest and
	 * bilinear) exercises 4K pitch/size and the NEON/scalar scale paths. */
	guint32 src_pixels[16 * 9];
	for (int yy = 0; yy < 9; yy++)
		for (int xx = 0; xx < 16; xx++) {
			gboolean right = xx >= 8, bottom = yy >= 4;
			guint32 c = 0xff000000u;
			if (!right && !bottom)
				c |= 0x00ff0000u;
			else if (right && !bottom)
				c |= 0x0000ff00u;
			else if (!right && bottom)
				c |= 0x000000ffu;
			else
				c |= 0x00ffffffu;
			src_pixels[yy * 16 + xx] = c;
		}
	DtkPaintSurface src = {
		.width = 16, .height = 9, .stride = 16 * 4,
		.pixels = (guint8 *)src_pixels, .format = DTK_PAINT_ARGB8888,
	};
	guint32 *dst4k = g_malloc((gsize)size4k);
	CHECK(dtk_drm_blit_surface_filtered((guint8 *)dst4k, 3840, 2160, 15360, size4k,
					    &src, DTK_DRM_SCALE_FILTER_NEAREST));
	CHECK(dst4k[0] == 0xffff0000u);
	CHECK(dst4k[3839] == 0xff00ff00u);
	CHECK(dst4k[(gsize)2159 * 3840] == 0xff0000ffu);
	CHECK(dst4k[(gsize)2159 * 3840 + 3839] == 0xffffffffu);
	CHECK(dtk_drm_blit_surface_filtered((guint8 *)dst4k, 3840, 2160, 15360, size4k,
					    &src, DTK_DRM_SCALE_FILTER_BILINEAR));
	CHECK(dst4k[0] == 0xffff0000u);
	CHECK(dst4k[(gsize)2159 * 3840 + 3839] == 0xffffffffu);
	const guint32 center = dst4k[(gsize)1080 * 3840 + 1920];
	CHECK((center >> 24) == 0xffu);
	CHECK(((center >> 16) & 0xffu) >= 126 && ((center >> 16) & 0xffu) <= 129);
	CHECK(((center >> 8) & 0xffu) >= 126 && ((center >> 8) & 0xffu) <= 129);
	CHECK((center & 0xffu) >= 254);
	CHECK(!dtk_drm_blit_surface_filtered((guint8 *)dst4k, 3840, 2160, 15360,
					     size4k - 1, &src,
					     DTK_DRM_SCALE_FILTER_NEAREST));
	g_free(dst4k);
}

/* ------------------------------------------------------------------ */
/* Optional live KMS test                                              */
/* ------------------------------------------------------------------ */

static uint64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void pump_main_context(void)
{
	while (g_main_context_iteration(NULL, FALSE))
		;
}

static int run_live_test(void)
{
	const char *device = getenv("DTK_DRM_TEST_DEVICE");
	setenv("DTK_DRM_DEVICE", device, 1);
	setenv("GDK_BACKEND", "drm", 1);
	unsetenv("DTK_GDK_BACKEND");
	if (!getenv("DTK_DRM_NO_INPUT"))
		setenv("DTK_DRM_NO_INPUT", "1", 1);
	gtk_init();
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display != NULL);
	if (!display)
		return 1;
	CHECK(g_strcmp0(gdk_display_get_name(display), "drm") == 0);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "DTK DRM test");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 200);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *label = gtk_label_new("DRM live");
	GtkWidget *button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(surface != NULL);
	if (!surface)
		return 1;
	CHECK(gdk_surface_get_mapped(surface));
	DtkDrmStats stats;
	memset(&stats, 0, sizeof(stats));
	dtk_gdk_drm_get_stats(surface, &stats);
	CHECK(stats.width > 0 && stats.height > 0);
	CHECK(stats.logical_width > 0 && stats.logical_height > 0);
	CHECK(stats.logical_width <= stats.width && stats.logical_height <= stats.height);
	CHECK(stats.scale >= 0.4 && stats.scale <= 4.0);
	CHECK(gdk_surface_get_width(surface) == (int)stats.logical_width);
	CHECK(gdk_surface_get_height(surface) == (int)stats.logical_height);
	CHECK(near_double(gdk_surface_get_scale(surface), stats.scale, 1e-6));
	CHECK(gdk_surface_get_scale_factor(surface) == 1);
	uint64_t deadline = now_ms() + 4000;
	while (now_ms() < deadline) {
		pump_main_context();
		dtk_gdk_drm_get_stats(surface, &stats);
		if (stats.presented >= 1 && !stats.flip_pending &&
		    (stats.flips >= 1 || stats.setcrtc_fallbacks >= 1))
			break;
		struct timespec ts = { 0, 5000000 };
		nanosleep(&ts, NULL);
	}
	fprintf(stderr, "drm-live: %ux%u presented=%u flips=%u setcrtc=%u pending=%d\n",
		stats.width, stats.height, stats.presented, stats.flips,
		stats.setcrtc_fallbacks, stats.flip_pending);
	CHECK(stats.presented >= 1);
	CHECK(stats.flips >= 1 || stats.setcrtc_fallbacks >= 1);
	CHECK(!stats.flip_pending);
	guint before = stats.presented;
	gtk_label_set_text(GTK_LABEL(label), "Updated");
	gtk_widget_queue_draw(button);
	deadline = now_ms() + 4000;
	while (now_ms() < deadline) {
		pump_main_context();
		dtk_gdk_drm_get_stats(surface, &stats);
		if (stats.presented >= before + 1 && !stats.flip_pending)
			break;
		struct timespec ts = { 0, 5000000 };
		nanosleep(&ts, NULL);
	}
	fprintf(stderr,
		"drm-live: after update presented=%u flips=%u setcrtc=%u pending=%d\n",
		stats.presented, stats.flips, stats.setcrtc_fallbacks,
		stats.flip_pending);
	CHECK(stats.presented >= before + 1);
	CHECK(!stats.flip_pending);
	gtk_window_destroy(GTK_WINDOW(window));
	gdk_display_close(display);
	unsetenv("DTK_DRM_DEVICE");
	unsetenv("GDK_BACKEND");
	return 0;
}


static guint32 drm_test_rng_state = 0x1234abcdu;
static guint32 drm_test_rng(void)
{
	guint32 x = drm_test_rng_state;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	drm_test_rng_state = x;
	return x;
}

static DtkPaintSurface *make_test_surface(int w, int h, int stride_pad)
{
	DtkPaintSurface *s = g_malloc0(sizeof(*s));
	s->width = w;
	s->height = h;
	s->stride = w * 4 + stride_pad;
	s->pixels = g_malloc0((gsize)s->stride * (gsize)h);
	s->format = DTK_PAINT_ARGB8888;
	for (int y = 0; y < h; y++) {
		guint32 *row = (guint32 *)(void *)(s->pixels + (gsize)y * s->stride);
		for (int x = 0; x < w; x++) {
			guint32 v = drm_test_rng();
			if ((x + y) % 7 == 0)
				v |= 0xff000000u;
			row[x] = v;
		}
	}
	return s;
}

static void free_test_surface(DtkPaintSurface *s)
{
	g_free(s->pixels);
	g_free(s);
}

static void test_blit_kernel_parity(void)
{
	printf("test-drm: isa=%s\n", dtk_arch_isa_name());
	printf("test-drm: selected nearest=%d bilinear=%d\n",
	       (int)dtk_drm_blit_selected_impl(DTK_DRM_BLIT_KERNEL_NEAREST),
	       (int)dtk_drm_blit_selected_impl(DTK_DRM_BLIT_KERNEL_BILINEAR));
	printf("test-drm: available NEON=%d SVE2=%d x86_64=(%d,%d,%d,%d) x86_32=(%d,%d,%d,%d,%d,%d)\n",
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_NEON),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_SVE2),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_64_SSE2),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_64_SSSE3),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_64_SSE41),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_64_AVX2),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_32),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_32_SSE),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_32_SSE2),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_32_SSSE3),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_32_SSE41),
	       dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST, DTK_DRM_BLIT_IMPL_X86_32_AVX2));
	const struct {
		int sw, sh, dw, dh;
	} pairs[] = {
		{ 1, 1, 2, 2 },
		{ 3, 5, 16, 9 },
		{ 17, 13, 113, 149 },
		{ 47, 61, 97, 97 },   /* vertical letterbox */
		{ 47, 61, 127, 97 },  /* horizontal letterbox */
		{ 431, 862, 113, 149 }, /* fractional downscale */
		{ 47, 61, 431, 862 }, /* fractional upscale */
		{ 431, 862, 1080, 2160 }, /* target resolution fractional upscale */
	};
	const DtkDrmScaleFilter filters[] = { DTK_DRM_SCALE_FILTER_NEAREST,
					      DTK_DRM_SCALE_FILTER_BILINEAR };
	const DtkDrmBlitImpl impls[] = { DTK_DRM_BLIT_IMPL_SCALAR,
					 DTK_DRM_BLIT_IMPL_NEON,
					 DTK_DRM_BLIT_IMPL_SVE2,
					 DTK_DRM_BLIT_IMPL_X86_64_SSE2,
					 DTK_DRM_BLIT_IMPL_X86_64_SSSE3,
					 DTK_DRM_BLIT_IMPL_X86_64_SSE41,
					 DTK_DRM_BLIT_IMPL_X86_64_AVX2,
					 DTK_DRM_BLIT_IMPL_X86_32,
					 DTK_DRM_BLIT_IMPL_X86_32_SSE,
					 DTK_DRM_BLIT_IMPL_X86_32_SSE2,
					 DTK_DRM_BLIT_IMPL_X86_32_SSSE3,
					 DTK_DRM_BLIT_IMPL_X86_32_SSE41,
					 DTK_DRM_BLIT_IMPL_X86_32_AVX2 };
	const gsize pad = 64;
	gboolean have_sve2 = dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST,
							   DTK_DRM_BLIT_IMPL_SVE2);
	if (have_sve2) {
		int vl = dtk_drm_sve2_vector_bytes();
		CHECK(vl >= 16 && (vl % 16) == 0);
	} else {
		CHECK(dtk_drm_sve2_vector_bytes() == 0);
	}
	for (int k = 0; k < DTK_DRM_BLIT_KERNEL_COUNT; k++) {
		DtkDrmBlitImpl sel = dtk_drm_blit_selected_impl((DtkDrmBlitKernelId)k);
		CHECK(dtk_drm_blit_kernel_available((DtkDrmBlitKernelId)k, sel));
		if (have_sve2) {
			if (dtk_drm_sve2_vector_bytes() <= 16)
				CHECK(sel != DTK_DRM_BLIT_IMPL_SVE2);
			else
				CHECK(sel == DTK_DRM_BLIT_IMPL_SVE2);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_NEON)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_NEON);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_64_AVX2)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_64_AVX2);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_64_SSE41)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_64_SSE41);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_64_SSSE3)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_64_SSSE3);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_64_SSE2)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_64_SSE2);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_32_AVX2)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_32_AVX2);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_32_SSE41)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_32_SSE41);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_32_SSSE3)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_32_SSSE3);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_32_SSE2)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_32_SSE2);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_32_SSE)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_32_SSE);
		} else if (dtk_drm_blit_kernel_available(
				   (DtkDrmBlitKernelId)k, DTK_DRM_BLIT_IMPL_X86_32)) {
			CHECK(sel == DTK_DRM_BLIT_IMPL_X86_32);
		} else {
			CHECK(sel == DTK_DRM_BLIT_IMPL_SCALAR);
		}
		DtkDrmBlitImpl sel2 = dtk_drm_blit_selected_impl((DtkDrmBlitKernelId)k);
		CHECK(sel == sel2);
	}
	for (gsize pi = 0; pi < G_N_ELEMENTS(pairs); pi++) {
		int sw = pairs[pi].sw, sh = pairs[pi].sh;
		int dw = pairs[pi].dw, dh = pairs[pi].dh;
		DtkPaintSurface *src = make_test_surface(sw, sh, (pi & 1) ? 12 : 0);
		size_t bytes = (size_t)dw * dh * 4u;
		guint8 *ref = g_malloc(bytes);
		guint8 *buf = g_malloc(bytes + 2 * pad);
		for (gsize fi = 0; fi < G_N_ELEMENTS(filters); fi++) {
			memset(ref, 0x5a, bytes);
			CHECK(dtk_drm_blit_surface_filtered_impl(ref, dw, dh, dw * 4, bytes,
								 src, filters[fi],
								 DTK_DRM_BLIT_IMPL_SCALAR));
			/* Reference wrapper must be identical to explicit scalar. */
			guint8 *ref2 = g_malloc(bytes);
			CHECK(dtk_drm_blit_surface_filtered_scalar(ref2, dw, dh, dw * 4,
								   bytes, src, filters[fi]));
			CHECK(memcmp(ref, ref2, bytes) == 0);
			g_free(ref2);
			for (gsize ii = 0; ii < G_N_ELEMENTS(impls); ii++) {
				DtkDrmBlitImpl impl = impls[ii];
				if (!dtk_drm_blit_kernel_available(
					    filters[fi] == DTK_DRM_SCALE_FILTER_BILINEAR ?
						    DTK_DRM_BLIT_KERNEL_BILINEAR :
						    DTK_DRM_BLIT_KERNEL_NEAREST,
					    impl))
					continue;
				memset(buf, 0xa5, bytes + 2 * pad);
				guint8 *dst = buf + pad;
				CHECK(dtk_drm_blit_surface_filtered_impl(dst, dw, dh,
									 dw * 4, bytes, src,
									 filters[fi], impl));
				CHECK(memcmp(dst, ref, bytes) == 0);
				for (gsize ci = 0; ci < pad; ci++) {
					CHECK(buf[ci] == 0xa5);
					CHECK(buf[pad + bytes + ci] == 0xa5);
				}
			}
			/* AUTO dispatch must match the scalar reference too. */
			memset(buf, 0xa5, bytes + 2 * pad);
			guint8 *dst = buf + pad;
			CHECK(dtk_drm_blit_surface_filtered(dst, dw, dh, dw * 4, bytes,
							    src, filters[fi]));
			CHECK(memcmp(dst, ref, bytes) == 0);
		}
		g_free(buf);
		g_free(ref);
		free_test_surface(src);
	}

	/* Direct kernel parity over subrect offsets and widths, checking that
	 * bytes outside the destination rectangle are untouched. */
	DtkPaintSurface *src = make_test_surface(47, 61, 8);
	const int dw = 36, dh = 28;
	size_t bytes = (size_t)dw * dh * 4u;
	guint32 *ref = g_malloc(bytes);
	guint32 *buf = g_malloc(bytes);
	guint32 *init = g_malloc(bytes);
	for (int filter = 0; filter < 2; filter++) {
		for (int x = 0; x <= 4; x += 2) {
			for (int y = 0; y <= 3; y += 1) {
				int widths[] = { 1, 3, 4, 5, 15, 16, 17, 31 };
				int heights[] = { 1, 2, 5 };
				for (gsize wi = 0; wi < G_N_ELEMENTS(widths); wi++) {
					int w = widths[wi];
					if (x + w > dw)
						continue;
					for (gsize hi = 0; hi < G_N_ELEMENTS(heights); hi++) {
						int h = heights[hi];
						if (y + h > dh)
							continue;
						for (gsize j = 0; j < bytes / 4u; j++)
							init[j] = drm_test_rng();
						memcpy(ref, init, bytes);
						DtkDrmBlitCall call = {
							(guint8 *)ref, dw * 4, src, x, y, w, h
						};
						DtkDrmBlitKernelId kid = filter ?
							DTK_DRM_BLIT_KERNEL_BILINEAR :
							DTK_DRM_BLIT_KERNEL_NEAREST;
						CHECK(dtk_drm_blit_kernel_run(
							kid, DTK_DRM_BLIT_IMPL_SCALAR, &call));
						for (gsize ii = 0; ii < G_N_ELEMENTS(impls); ii++) {
							if (!dtk_drm_blit_kernel_available(kid, impls[ii]))
								continue;
							memcpy(buf, init, bytes);
							DtkDrmBlitCall c2 = {
								(guint8 *)buf, dw * 4, src,
								x, y, w, h
							};
							CHECK(dtk_drm_blit_kernel_run(kid, impls[ii], &c2));
							CHECK(memcmp(buf, ref, bytes) == 0);
						}
					}
				}
			}
		}
	}
	g_free(init);
	g_free(buf);
	g_free(ref);
	free_test_surface(src);

	/* Corrupt/invalid inputs must be rejected on every implementation. */
	int sw = 8, sh = 8;
	DtkPaintSurface *valid = make_test_surface(sw, sh, 0);
	guint8 dstbuf[16 * 16 * 4];
	for (gsize ii = 0; ii < G_N_ELEMENTS(impls); ii++) {
		if (!dtk_drm_blit_kernel_available(DTK_DRM_BLIT_KERNEL_NEAREST,
						   impls[ii]))
			continue;
		CHECK(!dtk_drm_blit_surface_filtered_impl(NULL, 16, 16, 64,
							 sizeof(dstbuf), valid,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 64,
							 sizeof(dstbuf), NULL,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		DtkPaintSurface bad = *valid;
		bad.pixels = NULL;
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 64,
							 sizeof(dstbuf), &bad,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		bad = *valid;
		bad.width = 0;
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 64,
							 sizeof(dstbuf), &bad,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		bad = *valid;
		bad.height = -1;
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 64,
							 sizeof(dstbuf), &bad,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		bad = *valid;
		bad.stride = sw * 4 - 1;
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 64,
							 sizeof(dstbuf), &bad,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 0, 16, 64,
							 sizeof(dstbuf), valid,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 0, 64,
							 sizeof(dstbuf), valid,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 60,
							 sizeof(dstbuf), valid,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
		CHECK(!dtk_drm_blit_surface_filtered_impl(dstbuf, 16, 16, 64,
							 sizeof(dstbuf) - 1, valid,
							 DTK_DRM_SCALE_FILTER_NEAREST,
							 impls[ii]));
	}
	CHECK(!dtk_drm_blit_kernel_run(DTK_DRM_BLIT_KERNEL_NEAREST,
				       DTK_DRM_BLIT_IMPL_SCALAR, NULL));
	CHECK(!dtk_drm_blit_kernel_run((DtkDrmBlitKernelId)99,
				       DTK_DRM_BLIT_IMPL_SCALAR, NULL));
	CHECK(!dtk_drm_blit_kernel_available((DtkDrmBlitKernelId)99,
					     DTK_DRM_BLIT_IMPL_SCALAR));
	free_test_surface(valid);
}

static void mutate_surface_rect(DtkPaintSurface *s, const DtkRect *r)
{
	DtkRect bounds = { 0, 0, s->width, s->height };
	DtkRect c;
	if (!dtk_rect_intersect(r, &bounds, &c))
		return;
	for (int y = c.y; y < c.y + c.height; y++) {
		guint32 *row = (guint32 *)(void *)(s->pixels + (gsize)y * s->stride);
		for (int x = c.x; x < c.x + c.width; x++)
			row[x] = drm_test_rng();
	}
}

static void test_scanout_format_helpers(void)
{
	DtkDrmScanoutFormat fmt = DTK_DRM_SCANOUT_XRGB8888;
	CHECK(dtk_drm_parse_scanout_format("rgb565", &fmt));
	CHECK(fmt == DTK_DRM_SCANOUT_RGB565);
	CHECK(dtk_drm_scanout_bpp(fmt) == 16);
	CHECK(dtk_drm_parse_scanout_format("XRGB8888", &fmt));
	CHECK(fmt == DTK_DRM_SCANOUT_XRGB8888);
	CHECK(dtk_drm_scanout_bpp(fmt) == 32);
	CHECK(!dtk_drm_parse_scanout_format("rgb888", &fmt));
	CHECK(!dtk_drm_parse_scanout_format("", &fmt));
	CHECK(!dtk_drm_parse_scanout_format(NULL, &fmt));
	CHECK(!dtk_drm_parse_scanout_format("rgb565", NULL));

	CHECK(dtk_drm_rgb565_from_argb(0xff000000u) == 0x0000);
	CHECK(dtk_drm_rgb565_from_argb(0xffff0000u) == 0xf800);
	CHECK(dtk_drm_rgb565_from_argb(0xff00ff00u) == 0x07e0);
	CHECK(dtk_drm_rgb565_from_argb(0xff0000ffu) == 0x001f);
	CHECK(dtk_drm_rgb565_from_argb(0xffffffffu) == 0xffff);
	CHECK(dtk_drm_rgb565_from_argb(0x80ff0000u) == 0xf800);

	/* Format-aware full blit: solid red 4x2 ARGB -> RGB565. */
	guint32 pixels[8];
	for (int i = 0; i < 8; i++)
		pixels[i] = 0xffff0000u;
	DtkPaintSurface src = {
		.width = 4, .height = 2, .stride = 4 * 4,
		.pixels = (guint8 *)pixels, .format = DTK_PAINT_ARGB8888,
	};
	guint8 dst565[16];
	memset(dst565, 0xaa, sizeof(dst565));
	CHECK(dtk_drm_blit_surface_filtered_fmt(dst565, 4, 2, 8, sizeof(dst565),
						&src, DTK_DRM_SCALE_FILTER_NEAREST,
						DTK_DRM_SCANOUT_RGB565));
	for (int i = 0; i < 8; i++) {
		CHECK(dst565[i * 2] == 0x00 && dst565[i * 2 + 1] == 0xf8);
	}
}

static void test_scanout_damage_blit(void)
{
	struct {
		int sw, sh, dw, dh;
	} pairs[] = {
		{ 64, 48, 64, 48 },
		{ 47, 61, 97, 97 },
		{ 47, 61, 127, 97 },
		{ 113, 149, 47, 61 },
		{ 431, 862, 1080, 2160 },
	};
	const DtkDrmScaleFilter filters[] = { DTK_DRM_SCALE_FILTER_NEAREST,
					      DTK_DRM_SCALE_FILTER_BILINEAR };
	const DtkDrmScanoutFormat formats[] = { DTK_DRM_SCANOUT_XRGB8888,
						DTK_DRM_SCANOUT_RGB565 };
	for (gsize pi = 0; pi < G_N_ELEMENTS(pairs); pi++) {
		int sw = pairs[pi].sw, sh = pairs[pi].sh;
		int dw = pairs[pi].dw, dh = pairs[pi].dh;
		/* Keep the 1080x2160 case to bilinear to bound test time. */
		for (gsize fi = 0; fi < G_N_ELEMENTS(filters); fi++) {
			if (dw == 1080 && filters[fi] == DTK_DRM_SCALE_FILTER_NEAREST)
				continue;
			for (gsize fmt_i = 0; fmt_i < G_N_ELEMENTS(formats); fmt_i++) {
				DtkDrmScanoutFormat fmt = formats[fmt_i];
				uint32_t bpp = dtk_drm_scanout_bpp(fmt);
				uint32_t pitch = (uint32_t)dw * bpp;
				uint64_t bytes = (uint64_t)pitch * (uint64_t)dh;
				DtkPaintSurface *src = make_test_surface(sw, sh, 12);
				guint8 *buf0 = g_malloc(bytes);
				guint8 *buf1 = g_malloc(bytes);
				guint8 *ref = g_malloc(bytes);
				DtkRegion prev_scan;
				dtk_region_init(&prev_scan);
				CHECK(dtk_drm_blit_surface_damage_filtered(
					buf0, dw, dh, pitch, bytes, src, filters[fi], fmt,
					NULL));
				CHECK(dtk_drm_blit_surface_damage_filtered(
					buf1, dw, dh, pitch, bytes, src, filters[fi], fmt,
					NULL));
				DtkRegion full_scan;
				dtk_region_init(&full_scan);
				CHECK(dtk_drm_map_damage_to_scanout(sw, sh, dw, dh, NULL,
								   &full_scan));
				dtk_region_clear(&prev_scan);
				dtk_region_union(&prev_scan, &full_scan);
				guint8 *front = buf1, *back = buf0;
				for (int step = 0; step < 6; step++) {
					DtkRegion damage;
					dtk_region_init(&damage);
					int rw = 1 + (int)(drm_test_rng() % (guint)(sw > 8 ? sw / 2 : sw));
					int rh = 1 + (int)(drm_test_rng() % (guint)(sh > 8 ? sh / 2 : sh));
					int rx = (int)(drm_test_rng() % (guint)(sw - rw + 1));
					int ry = (int)(drm_test_rng() % (guint)(sh - rh + 1));
					DtkRect rect1 = { rx, ry, rw, rh };
					dtk_region_add(&damage, &rect1);
					mutate_surface_rect(src, &rect1);
					if (step == 3) {
						/* Multi-rect damage in one frame. */
						int rw2 = 1 + (int)(drm_test_rng() % (guint)sw);
						int rh2 = 1 + (int)(drm_test_rng() % (guint)sh);
						int rx2 = (int)(drm_test_rng() % (guint)(sw - rw2 + 1));
						int ry2 = (int)(drm_test_rng() % (guint)(sh - rh2 + 1));
						DtkRect rect2 = { rx2, ry2, rw2, rh2 };
						dtk_region_add(&damage, &rect2);
						mutate_surface_rect(src, &rect2);
					}
					DtkRegion cur_scan;
					dtk_region_init(&cur_scan);
					CHECK(dtk_drm_map_damage_to_scanout(sw, sh, dw, dh,
									   &damage, &cur_scan));
					CHECK(cur_scan.n_rects > 0);
					/* Sync the previous frame's damage from front to back. */
					for (guint i = 0; i < prev_scan.n_rects; i++)
						dtk_drm_copy_scanout_region(
							back, pitch, front, pitch, dw, dh,
							bpp, &prev_scan.rects[i]);
					CHECK(dtk_drm_blit_surface_damage_filtered(
						back, dw, dh, pitch, bytes, src,
						filters[fi], fmt, &damage));
					CHECK(dtk_drm_blit_surface_damage_filtered(
						ref, dw, dh, pitch, bytes, src,
						filters[fi], fmt, NULL));
					if (memcmp(back, ref, bytes) != 0) {
						fprintf(stderr,
							"FAIL partial scanout mismatch pair=%d "
							"filter=%d fmt=%d step=%d\n",
							(int)pi, (int)fi, (int)fmt_i, step);
						failures++;
						break;
					}
					dtk_region_clear(&prev_scan);
					dtk_region_union(&prev_scan, &cur_scan);
					dtk_region_free(&cur_scan);
					dtk_region_free(&damage);
					guint8 *tmp = front;
					front = back;
					back = tmp;
				}
				dtk_region_free(&full_scan);
				dtk_region_free(&prev_scan);
				g_free(ref);
				g_free(buf1);
				g_free(buf0);
				free_test_surface(src);
			}
		}
	}
}

int main(void)
{
	test_registration_and_probe();
	test_mode_helpers();
	test_scale_helpers();
	test_fb_and_placement();
	test_keysyms_and_parser();
	test_blit_scalar_parity();
	test_blit_kernel_parity();
	test_scanout_format_helpers();
	test_scanout_damage_blit();
	test_4k_helpers();
	test_input_module_none();

	const char *allow = getenv("DTK_DRM_ALLOW_TEST");
	const char *live_device = getenv("DTK_DRM_TEST_DEVICE");
	if (allow && strcmp(allow, "1") == 0 && live_device && *live_device) {
		int ret = run_live_test();
		if (ret != 0)
			failures++;
	} else {
		printf("test-drm: live KMS test skipped "
		       "(set DTK_DRM_ALLOW_TEST=1 DTK_DRM_TEST_DEVICE=/dev/dri/cardN)\n");
	}

	if (failures) {
		fprintf(stderr, "test-drm: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-drm: all checks passed\n");
	return 0;
}
