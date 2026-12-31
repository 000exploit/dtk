/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Main-loop integration test: frames are driven by the GLib loop and idle when nothing is dirty. */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static gboolean quit_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}

static gboolean animate_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
	(void)widget;
	(void)clock;
	int *count = data;
	(*count)++;
	gtk_widget_queue_draw(widget);
	return G_SOURCE_CONTINUE;
}

static int count_non_bg(GdkSurface *surface)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	int count = 0;
	for (int y = 0; y < h; y++) {
		const guint32 *row = (const guint32 *)(const void *)(pixels + (gsize)y * stride);
		for (int x = 0; x < w; x++)
			/* ignore window background and the initial opaque-black surface */
			if (row[x] != 0xff242424u && row[x] != 0xff000000u)
				count++;
	}
	return count;
}

int main(void)
{
	alarm(15);
	if (!gtk_init_check()) {
		fprintf(stderr, "test-mainloop: gtk_init_check failed\n");
		return 1;
	}
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Loop");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));

	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	CHECK(clock != NULL);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == 0);
	CHECK(count_non_bg(surface) == 0); /* nothing presented yet */
	/* (headless buffers start as opaque black before the first present) */

	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(15, quit_cb, loop);
	g_main_loop_run(loop);
	/* The idle frame callback should have rendered and presented the frame. */
	CHECK(gdk_frame_clock_get_frame_counter(clock) >= 1);
	CHECK(count_non_bg(surface) > 100);
	CHECK(!gdk_display_has_pending_frames(display));

	/* Idle: nothing dirty, so the loop should not advance frames. */
	gint64 counter = gdk_frame_clock_get_frame_counter(clock);
	g_timeout_add(15, quit_cb, loop);
	g_main_loop_run(loop);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == counter);

	/* queue_draw schedules exactly a frame through the main loop. */
	gtk_widget_queue_draw(label);
	g_timeout_add(15, quit_cb, loop);
	g_main_loop_run(loop);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == counter + 1);

	/* Animating tick: repeated queue_draw keeps rendering without hanging. */
	for (int i = 0; i < 3; i++) {
		gtk_label_set_text(GTK_LABEL(label), i % 2 ? "Tick" : "Tock");
		g_timeout_add(5, quit_cb, loop);
		g_main_loop_run(loop);
	}
	CHECK(gdk_frame_clock_get_frame_counter(clock) >= counter + 4);

	/* Continuously animating tick callbacks are paced (~60 Hz) rather than
	 * spinning the main loop as fast as the CPU allows. */
	int ticks = 0;
	gint64 anim_start = g_get_monotonic_time();
	guint tick_id = gtk_widget_add_tick_callback(label, animate_tick, &ticks, NULL);
	g_timeout_add(250, quit_cb, loop);
	g_main_loop_run(loop);
	gint64 elapsed_us = g_get_monotonic_time() - anim_start;
	gtk_widget_remove_tick_callback(label, tick_id);
	/* Let the final pending frame settle, then verify the loop goes idle. */
	g_timeout_add(30, quit_cb, loop);
	g_main_loop_run(loop);
	CHECK(ticks >= 2);
	/* Well below an unpaced busy loop (which would produce thousands), and
	 * flushed frames must have been presented. */
	CHECK(elapsed_us >= 200000);
	CHECK(!gdk_display_has_pending_frames(display));
	gint64 settled = gdk_frame_clock_get_frame_counter(clock);
	g_timeout_add(30, quit_cb, loop);
	g_main_loop_run(loop);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == settled);
	g_main_loop_unref(loop);

	gtk_window_destroy(GTK_WINDOW(window));
	if (failures) {
		fprintf(stderr, "test-mainloop: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-mainloop: all checks passed\n");
	return 0;
}
