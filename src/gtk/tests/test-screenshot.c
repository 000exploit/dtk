/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Screenshot facility tests: GdkTexture PNG saving, offscreen window
 * snapshot/capture pixel parity with the presented headless surface, PNG
 * file output/decoding, error paths and CSD-sized capture.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include "gdk-private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
}

static GtkWidget *present_window(GtkWidget *window, int w, int h, GdkSurface **out_surface)
{
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	if (out_surface)
		*out_surface = gtk_native_get_surface(GTK_NATIVE(window));
	return window;
}

static void test_texture_png(void)
{
	/* Raw 2x2 texture: known colors saved via both PNG APIs. */
	const guint8 pixels[16] = {
		0x10, 0x20, 0x30, 0xff, /* BGRA-ish premultiplied: use B8G8R8A8 */
		0x40, 0x50, 0x60, 0xff,
		0x70, 0x80, 0x90, 0xff,
		0xa0, 0xb0, 0xc0, 0xff,
	};
	GBytes *raw = g_bytes_new(pixels, sizeof(pixels));
	GdkTexture *tex = gdk_memory_texture_new(2, 2, GDK_MEMORY_B8G8R8A8_PREMULTIPLIED, raw, 8);
	g_bytes_unref(raw);
	CHECK(tex != NULL);
	if (!tex)
		return;
	CHECK(gdk_texture_get_width(tex) == 2 && gdk_texture_get_height(tex) == 2);

	GBytes *png = gdk_texture_save_to_png_bytes(tex);
	CHECK(png != NULL);
	if (png) {
		gsize len = 0;
		const guint8 *data = g_bytes_get_data(png, &len);
		CHECK(len > 8 && data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' &&
		      data[3] == 'G');
		GdkTexture *decoded = gdk_texture_new_from_bytes(png, NULL);
		CHECK(decoded != NULL);
		if (decoded) {
			CHECK(gdk_texture_get_width(decoded) == 2);
			CHECK(gdk_texture_get_height(decoded) == 2);
			DtkPaintSurface *s = dtk_texture_get_surface(decoded);
			CHECK(s != NULL && s->pixels != NULL);
			if (s && s->pixels) {
				const guint32 *row =
					(const guint32 *)(const void *)(s->pixels +
									s->stride);
				CHECK((row[0] & 0x00ffffffu) == 0x00908070u);
			}
			g_object_unref(decoded);
		}
		g_bytes_unref(png);
	}

	char *path = NULL;
	int fd = g_file_open_tmp("dtk-shot-tex-XXXXXX", &path, NULL);
	CHECK(fd >= 0);
	if (fd >= 0) {
		close(fd);
		CHECK(gdk_texture_save_to_png(tex, path));
		char *contents = NULL;
		gsize len = 0;
		CHECK(g_file_get_contents(path, &contents, &len, NULL));
		CHECK(len > 8 && contents[0] == 0x89 && contents[1] == 'P');
		g_free(contents);
		GdkTexture *reloaded = gdk_texture_new_from_filename(path, NULL);
		CHECK(reloaded != NULL);
		if (reloaded) {
			CHECK(gdk_texture_get_width(reloaded) == 2 &&
			      gdk_texture_get_height(reloaded) == 2);
			g_object_unref(reloaded);
		}
		unlink(path);
		g_free(path);
	}
	g_object_unref(tex);
}

static guint32 surface_pixel(GdkSurface *surface, int x, int y)
{
	const guint8 *px = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &px, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(px + (gsize)y * stride + (gsize)x * 4);
}

static void test_window_screenshot(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(provider,
		"box.shot-bg { background-color: #123456; }\n"
		"label.shot-fg { color: #ffffff; }\n");
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box, "shot-bg");
	gtk_widget_set_hexpand(box, TRUE);
	gtk_widget_set_vexpand(box, TRUE);
	GtkWidget *label = gtk_label_new("Screenshot");
	gtk_widget_add_css_class(label, "shot-fg");
	gtk_box_append(GTK_BOX(box), label);
	gtk_window_set_child(GTK_WINDOW(window), box);

	/* Unrealized windows report a clear error. */
	GError *error = NULL;
	CHECK(dtk_window_screenshot_texture(GTK_WINDOW(window), &error) == NULL);
	CHECK(error != NULL && g_error_matches(error, G_IO_ERROR, G_IO_ERROR_FAILED));
	g_clear_error(&error);

	GdkSurface *surface = NULL;
	present_window(window, 120, 80, &surface);
	CHECK(surface != NULL);

	GdkTexture *texture = dtk_window_screenshot_texture(GTK_WINDOW(window), &error);
	CHECK(texture != NULL && error == NULL);
	if (texture) {
		CHECK(gdk_texture_get_width(texture) == 120);
		CHECK(gdk_texture_get_height(texture) == 80);
		DtkPaintSurface *shot = dtk_texture_get_surface(texture);
		CHECK(shot != NULL && shot->width == 120 && shot->height == 80);
		const guint8 *surface_px = NULL;
		int sw = 0, sh = 0, stride = 0;
		CHECK(gdk_headless_surface_get_pixels(surface, &surface_px, &sw, &sh, &stride));
		CHECK(shot != NULL && surface_px != NULL);
		if (shot && shot->pixels && surface_px) {
			int mismatches = 0;
			for (int y = 0; y < shot->height; y++) {
				const guint32 *a = (const guint32 *)(const void *)(shot->pixels +
										   (gsize)y * shot->stride);
				const guint32 *b = (const guint32 *)(const void *)(surface_px +
										   (gsize)y * stride);
				for (int x = 0; x < shot->width; x++) {
					if (a[x] != b[x])
						mismatches++;
				}
			}
			CHECK(mismatches == 0);
			CHECK(surface_pixel(surface, 60, 40) == 0xff123456u);
			CHECK(shot->pixels[0] != 0);
		}
		char *path = NULL;
		int fd = g_file_open_tmp("dtk-shot-win-XXXXXX", &path, NULL);
		CHECK(fd >= 0);
		if (fd >= 0) {
			close(fd);
			CHECK(dtk_window_screenshot(GTK_WINDOW(window), path, &error));
			CHECK(error == NULL);
			char *contents = NULL;
			gsize len = 0;
			CHECK(g_file_get_contents(path, &contents, &len, &error));
			CHECK(contents != NULL && len > 8 && contents[0] == 0x89 &&
			      contents[1] == 'P' && contents[2] == 'N' && contents[3] == 'G');
			g_free(contents);
			GdkTexture *decoded = gdk_texture_new_from_filename(path, &error);
			CHECK(decoded != NULL && error == NULL);
			if (decoded) {
				CHECK(gdk_texture_get_width(decoded) == 120);
				CHECK(gdk_texture_get_height(decoded) == 80);
				DtkPaintSurface *ds = dtk_texture_get_surface(decoded);
				CHECK(ds != NULL);
				if (ds && ds->pixels) {
					const guint32 *p = (const guint32 *)(const void *)(
						ds->pixels + (gsize)40 * ds->stride + 60 * 4);
					CHECK(*p == 0xff123456u);
				}
				g_object_unref(decoded);
			}
			/* Saving to an invalid directory fails with an error. */
			CHECK(!dtk_window_screenshot(GTK_WINDOW(window),
						     "/nonexistent-dir-kb/shot.png", &error));
			CHECK(error != NULL);
			g_clear_error(&error);
			unlink(path);
			g_free(path);
		}
		/* Save the same texture through the public texture API. */
		char *path2 = NULL;
		int fd2 = g_file_open_tmp("dtk-shot-api-XXXXXX", &path2, NULL);
		CHECK(fd2 >= 0);
		if (fd2 >= 0) {
			close(fd2);
			CHECK(gdk_texture_save_to_png(texture, path2));
			GBytes *bytes = gdk_texture_save_to_png_bytes(texture);
			CHECK(bytes != NULL && g_bytes_get_size(bytes) > 8);
			if (bytes)
				g_bytes_unref(bytes);
			unlink(path2);
			g_free(path2);
		}
		g_object_unref(texture);
	}
	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();

	/* CSD-enabled window screenshot covers the full surface including shadow
	 * margins and stays backend-independent. */
	gdk_headless_set_csd_enabled(TRUE);
	GtkWidget *win2 = gtk_window_new();
	GtkWidget *box2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(box2, TRUE);
	gtk_widget_set_vexpand(box2, TRUE);
	gtk_window_set_child(GTK_WINDOW(win2), box2);
	GdkSurface *surf2 = NULL;
	present_window(win2, 160, 100, &surf2);
	GdkTexture *t2 = dtk_window_screenshot_texture(GTK_WINDOW(win2), &error);
	CHECK(t2 != NULL && error == NULL);
	if (t2) {
		CHECK(gdk_texture_get_width(t2) == gdk_surface_get_width(surf2));
		CHECK(gdk_texture_get_height(t2) == gdk_surface_get_height(surf2));
		CHECK(gdk_texture_get_width(t2) >= 160);
		CHECK(gdk_texture_get_height(t2) >= 100);
		g_object_unref(t2);
	}
	gtk_window_destroy(GTK_WINDOW(win2));
	sync_display();
	gdk_headless_set_csd_enabled(FALSE);

	/* 4K (3840x2160) window capture stays below the render_texture pixel
	 * guard and produces a full-resolution offscreen texture. */
	GtkWidget *win4k = gtk_window_new();
	GtkWidget *box4k = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box4k, "shot-bg");
	gtk_widget_set_hexpand(box4k, TRUE);
	gtk_widget_set_vexpand(box4k, TRUE);
	gtk_window_set_child(GTK_WINDOW(win4k), box4k);
	GdkSurface *surf4k = NULL;
	present_window(win4k, 3840, 2160, &surf4k);
	CHECK(surf4k != NULL);
	if (surf4k) {
		CHECK(gdk_surface_get_width(surf4k) == 3840);
		CHECK(gdk_surface_get_height(surf4k) == 2160);
		GdkTexture *t4k = dtk_window_screenshot_texture(GTK_WINDOW(win4k), &error);
		CHECK(t4k != NULL && error == NULL);
		if (t4k) {
			CHECK(gdk_texture_get_width(t4k) == 3840);
			CHECK(gdk_texture_get_height(t4k) == 2160);
			DtkPaintSurface *s4k = dtk_texture_get_surface(t4k);
			CHECK(s4k != NULL && s4k->width == 3840 && s4k->height == 2160);
			if (s4k && s4k->pixels) {
				const guint32 *p = (const guint32 *)(const void *)(
					s4k->pixels + (gsize)1079 * s4k->stride + 1919 * 4);
				CHECK(*p == 0xff123456u);
			}
			g_object_unref(t4k);
		}
	}
	gtk_window_destroy(GTK_WINDOW(win4k));
	sync_display();

	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_texture_png();
	test_window_screenshot();
	if (failures) {
		fprintf(stderr, "screenshot: %d failure(s)\n", failures);
		return 1;
	}
	printf("screenshot: all checks passed\n");
	return 0;
}
