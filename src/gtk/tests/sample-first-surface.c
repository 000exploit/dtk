/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Canonical first-surface DTK sample: window + vertical GtkBox + GtkLabel +
 * GtkButton; clicking the button updates the label to "Clicked".
 *
 * The plain path uses only standard GTK 4 API and compiles unchanged
 * against upstream GTK 4.24 headers as well as DTK. In the DTK test build
 * (DTK_HEADLESS_HOOKS defined) the program drives the headless GDK backend:
 * presents the window, injects pointer motion/press/release over the button
 * allocation, checks the signal/label state, verifies the rendered pixels
 * changed and writes a PNG screenshot (--screenshot PATH).
 */
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>

#ifdef DTK_HEADLESS_HOOKS
#include <gdk/gdkheadless.h>
#include <unistd.h>
#endif

static int clicked_count;

static void on_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	clicked_count++;
	gtk_label_set_text(GTK_LABEL(user_data), "Clicked");
}

#ifndef DTK_HEADLESS_HOOKS
static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}
#endif

#ifdef DTK_HEADLESS_HOOKS
static guint32 hash_pixels(const guint8 *pixels, int height, int stride)
{
	guint32 hash = 2166136261u;
	for (int y = 0; y < height; y++) {
		const guint8 *row = pixels + (gsize)y * (gsize)stride;
		for (int x = 0; x < stride; x++) {
			hash ^= row[x];
			hash *= 16777619u;
		}
	}
	return hash;
}

static int count_non_background(const guint8 *pixels, int width, int height, int stride,
				guint32 background)
{
	int count = 0;
	for (int y = 0; y < height; y++) {
		const guint32 *row = (const guint32 *)(const void *)(pixels + (gsize)y * (gsize)stride);
		for (int x = 0; x < width; x++) {
			if (row[x] != background)
				count++;
		}
	}
	return count;
}

/* Validates PNG signature, IHDR chunk type/dimensions, IEND presence and a
 * minimum plausible size. */
static gboolean verify_png_file(const char *path, int expect_w, int expect_h)
{
	static const guint8 expected_sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	FILE *f = fopen(path, "rb");
	if (!f)
		return FALSE;
	if (fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return FALSE;
	}
	long size = ftell(f);
	rewind(f);
	guint8 header[33];
	size_t n = fread(header, 1, sizeof(header), f);
	fclose(f);
	if (n < sizeof(header) || size < 200)
		return FALSE;
	if (memcmp(header, expected_sig, 8) != 0)
		return FALSE;
	if (memcmp(header + 12, "IHDR", 4) != 0)
		return FALSE;
	guint32 w = ((guint32)header[16] << 24) | ((guint32)header[17] << 16) |
		    ((guint32)header[18] << 8) | header[19];
	guint32 h = ((guint32)header[20] << 24) | ((guint32)header[21] << 16) |
		    ((guint32)header[22] << 8) | header[23];
	if ((int)w != expect_w || (int)h != expect_h)
		return FALSE;
	/* Last 12 bytes of a PNG are: length(0), "IEND", CRC. */
	f = fopen(path, "rb");
	if (!f)
		return FALSE;
	fseek(f, -12, SEEK_END);
	guint8 tail[12];
	size_t tn = fread(tail, 1, sizeof(tail), f);
	fclose(f);
	return tn == sizeof(tail) && memcmp(tail + 4, "IEND", 4) == 0;
}
#endif

int main(int argc, char **argv)
{
	const char *screenshot_path = NULL;
	for (int i = 1; i + 1 < argc; i++) {
		if (strcmp(argv[i], "--screenshot") == 0)
			screenshot_path = argv[i + 1];
	}

	gtk_init();

	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "DTK");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");

	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);

	g_signal_connect(button, "clicked", G_CALLBACK(on_clicked), label);
	gtk_window_present(GTK_WINDOW(window));

#ifdef DTK_HEADLESS_HOOKS
	alarm(20);
	if (!gtk_is_initialized())
		return 10;
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	if (!surface)
		return 11;
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);

	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 12;
	if (w != 320 || h != 240)
		return 13;
	const guint32 window_bg = 0xff242424u;
	int non_bg_before = count_non_background(pixels, w, h, stride, window_bg);
	if (non_bg_before < 100)
		return 14;
	guint32 hash_before = hash_pixels(pixels, h, stride);

	graphene_rect_t bounds;
	if (!gtk_widget_compute_bounds(button, window, &bounds))
		return 15;
	double cx = bounds.origin.x + bounds.size.width / 2.0;
	double cy = bounds.origin.y + bounds.size.height / 2.0;

	/* Hover, press and release inside the button. */
	gdk_headless_inject_pointer_motion(surface, cx, cy);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_display_sync(display);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);

	if (clicked_count != 1)
		return 16;
	if (g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "Clicked") != 0)
		return 17;

	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 18;
	guint32 hash_after = hash_pixels(pixels, h, stride);
	if (hash_after == hash_before)
		return 19;
	int non_bg_after = count_non_background(pixels, w, h, stride, window_bg);
	if (non_bg_after < 100)
		return 20;

	const char *path = screenshot_path ? screenshot_path
					   : "/tmp/opencode/dtk-first-surface.png";
	GError *error = NULL;
	if (!gdk_headless_surface_write_png(surface, path, &error)) {
		fprintf(stderr, "sample-first-surface: PNG write failed: %s\n",
			error ? error->message : "unknown error");
		return 21;
	}
	if (!verify_png_file(path, 320, 240))
		return 22;

	/* Extra click after release: verify no duplicate/lingering press. */
	gdk_headless_inject_pointer_motion(surface, 4.0, 4.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(display);
	if (clicked_count != 1)
		return 23;

	printf("sample-first-surface: OK clicked=%d label='%s' nonbg=%d->%d png=%s\n",
	       clicked_count, gtk_label_get_text(GTK_LABEL(label)), non_bg_before,
	       non_bg_after, path);
	/* As in GTK4, gtk_window_destroy() drops the caller's window reference. */
	gtk_window_destroy(GTK_WINDOW(window));
	return 0;
#else
	(void)screenshot_path;
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(100, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
	printf("sample-first-surface: ran main loop (clicked=%d)\n", clicked_count);
	gtk_window_destroy(GTK_WINDOW(window));
	return 0;
#endif
}
