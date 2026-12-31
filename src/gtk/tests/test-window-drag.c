/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless tests for interactive window dragging/resizing requests:
 * gdk_toplevel_begin_move/begin_resize dispatch to the headless observer,
 * GtkWindowHandle pointer/touch drag with implicit grab and threshold,
 * GtkHeaderBar and AdwHeaderBar empty-area drag vs. child control clicks,
 * and touch cancel/destroyed-surface safety.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

typedef struct {
	int moves;
	int resizes;
	GdkSurface *surface;
	gboolean resize;
	GdkSurfaceEdge edge;
	GdkDevice *device;
	int button;
	double x;
	double y;
	guint32 timestamp;
} RequestRecord;

static RequestRecord last_request;

static void on_toplevel_request(GdkSurface *surface, gboolean resize, GdkSurfaceEdge edge,
				GdkDevice *device, int button, double x, double y,
				guint32 timestamp, gpointer user_data)
{
	(void)user_data;
	memset(&last_request, 0, sizeof(last_request));
	last_request.surface = surface;
	last_request.resize = resize;
	last_request.edge = edge;
	last_request.device = device;
	last_request.button = button;
	last_request.x = x;
	last_request.y = y;
	last_request.timestamp = timestamp;
	if (resize)
		last_request.resizes = 1;
	else
		last_request.moves = 1;
}

static void reset_requests(void)
{
	memset(&last_request, 0, sizeof(last_request));
}

static GtkWidget *present_window(GtkWidget *child, int width, int height, GdkSurface **out)
{
	GtkWidget *window = gtk_window_new();

	gtk_window_set_default_size(GTK_WINDOW(window), width, height);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));

	gdk_display_sync(gdk_surface_get_display(surface));
	if (out)
		*out = surface;
	return window;
}

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();

	if (display)
		gdk_display_sync(display);
}

static void bounds_in(GtkWidget *widget, GtkWidget *target, float *x, float *y, float *w,
		      float *h)
{
	graphene_rect_t b;

	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		*x = *y = *w = *h = 0;
		return;
	}
	*x = b.origin.x;
	*y = b.origin.y;
	*w = b.size.width;
	*h = b.size.height;
}

static void press(GdkSurface *surface, double x, double y)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
}

static void release(GdkSurface *surface)
{
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
}

static void test_toplevel_api(void)
{
	GtkWidget *window = present_window(NULL, 200, 100, NULL);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkSeat *seat = gdk_display_get_default_seat(gdk_surface_get_display(surface));
	GdkDevice *pointer = gdk_seat_get_pointer(seat);

	reset_requests();
	gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), pointer, 1, 12.5, 34.5, 555);
	CHECK(last_request.moves == 1 && last_request.resizes == 0);
	CHECK(last_request.surface == surface);
	CHECK(last_request.resize == FALSE);
	CHECK(last_request.device == pointer);
	CHECK(last_request.button == 1);
	CHECK(fabs(last_request.x - 12.5) < 0.001 && fabs(last_request.y - 34.5) < 0.001);
	CHECK(last_request.timestamp == 555);

	reset_requests();
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), GDK_SURFACE_EDGE_SOUTH_EAST,
				  pointer, 1, 6.0, 7.0, 556);
	CHECK(last_request.resizes == 1 && last_request.moves == 0);
	CHECK(last_request.resize == TRUE);
	CHECK(last_request.edge == GDK_SURFACE_EDGE_SOUTH_EAST);
	CHECK(last_request.device == pointer);
	CHECK(last_request.timestamp == 556);

	reset_requests();
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), (GdkSurfaceEdge)77, pointer, 1,
				  0, 0, 0);
	CHECK(last_request.moves == 0 && last_request.resizes == 0);

	/* Requests after the surface is destroyed are ignored. */
	reset_requests();
	g_object_ref(surface);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(gdk_surface_is_destroyed(surface));
	gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), pointer, 1, 1, 2, 3);
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), GDK_SURFACE_EDGE_NORTH,
				  pointer, 1, 1, 2, 3);
	CHECK(last_request.moves == 0 && last_request.resizes == 0);
	g_object_unref(surface);
}

static void test_window_handle(void)
{
	GtkWidget *handle = gtk_window_handle_new();
	GtkWidget *label = gtk_label_new("Drag me");

	gtk_window_handle_set_child(GTK_WINDOW_HANDLE(handle), label);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(handle, 320, 120, &surface);
	float hx, hy, hw, hh;

	bounds_in(handle, window, &hx, &hy, &hw, &hh);
	CHECK(hw > 0 && hh > 0);

	/* Tiny motion stays below the drag threshold and does not move. */
	reset_requests();
	press(surface, hx + 60, hy + 30);
	gdk_headless_inject_pointer_motion(surface, hx + 64, hy + 30);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);

	/* Click without motion does not move. */
	reset_requests();
	press(surface, hx + 60, hy + 30);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);

	/* Drag beyond threshold starts a move with the press coordinates. */
	reset_requests();
	press(surface, hx + 60, hy + 30);
	gdk_headless_inject_pointer_motion(surface, hx + 120, hy + 40);
	gdk_headless_inject_pointer_motion(surface, hx + 160, hy + 50);
	sync_display();
	CHECK(last_request.moves == 1 && last_request.resizes == 0);
	CHECK(last_request.surface == surface);
	CHECK(last_request.button == 1);
	CHECK(fabs(last_request.x - (hx + 60)) < 0.001);
	CHECK(fabs(last_request.y - (hy + 30)) < 0.001);
	/* The drag is consumed once; further motion must not re-trigger. */
	CHECK(last_request.moves == 1);
	release(surface);

	/* Motion outside the widget and window still reaches the grab. */
	reset_requests();
	press(surface, hx + 20, hy + 20);
	gdk_headless_inject_pointer_motion(surface, hx - 80, hy + 20);
	sync_display();
	CHECK(last_request.moves == 1);
	CHECK(fabs(last_request.x - (hx + 20)) < 0.001);
	CHECK(fabs(last_request.y - (hy + 20)) < 0.001);
	release(surface);

	/* Insensitive handle ignores presses. */
	gtk_widget_set_sensitive(handle, FALSE);
	reset_requests();
	press(surface, hx + 60, hy + 30);
	gdk_headless_inject_pointer_motion(surface, hx + 160, hy + 30);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);
	gtk_widget_set_sensitive(handle, TRUE);

	/* Touch drag also moves once. */
	reset_requests();
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, hx + 80, hy + 30);
	gdk_headless_inject_touch(surface, GDK_TOUCH_UPDATE, hx + 150, hy + 30);
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, hx + 150, hy + 30);
	sync_display();
	CHECK(last_request.moves == 1);
	CHECK(fabs(last_request.x - (hx + 80)) < 0.001);
	CHECK(fabs(last_request.y - (hy + 30)) < 0.001);

	/* A cancelled touch must not leave a stale drag armed. */
	reset_requests();
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, hx + 80, hy + 30);
	gdk_headless_inject_touch(surface, GDK_TOUCH_CANCEL, hx + 80, hy + 30);
	gdk_headless_inject_pointer_motion(surface, hx + 180, hy + 30);
	sync_display();
	CHECK(last_request.moves == 0);

	gtk_window_destroy(GTK_WINDOW(window));
}

static int button_clicks;
static void on_button_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	(void)data;
	button_clicks++;
}

static void test_adw_header_bar(void)
{
	AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
	GtkWidget *button = gtk_button_new_with_label("Action");

	adw_header_bar_set_show_start_title_buttons(hb, FALSE);
	adw_header_bar_set_show_end_title_buttons(hb, FALSE);
	adw_header_bar_set_show_back_button(hb, FALSE);
	adw_header_bar_pack_start(hb, button);
	g_signal_connect(button, "clicked", G_CALLBACK(on_button_clicked), NULL);

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(GTK_WIDGET(hb), 480, 80, &surface);
	float bx, by, bw, bh;

	bounds_in(button, window, &bx, &by, &bw, &bh);
	CHECK(bw > 0 && bh > 0);
	double empty_x = bx + bw + 120.0;
	double empty_y = 30.0;

	/* Empty titlebar area drags the window. */
	button_clicks = 0;
	reset_requests();
	press(surface, empty_x, empty_y);
	gdk_headless_inject_pointer_motion(surface, empty_x + 40, empty_y + 5);
	gdk_headless_inject_pointer_motion(surface, empty_x + 90, empty_y + 10);
	sync_display();
	CHECK(last_request.moves == 1 && last_request.resizes == 0);
	CHECK(last_request.surface == surface);
	CHECK(last_request.device == NULL);
	CHECK(last_request.button == 1);
	CHECK(fabs(last_request.x - empty_x) < 0.001);
	CHECK(fabs(last_request.y - empty_y) < 0.001);
	release(surface);

	/* Tiny motion does not move. */
	reset_requests();
	press(surface, empty_x, empty_y);
	gdk_headless_inject_pointer_motion(surface, empty_x + 3, empty_y + 2);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);

	/* Dragging beyond the headerbar bounds still grabs. */
	reset_requests();
	press(surface, empty_x, empty_y);
	gdk_headless_inject_pointer_motion(surface, empty_x, empty_y + 180);
	sync_display();
	CHECK(last_request.moves == 1);
	release(surface);

	/* Pressing/dragging a child button does not move the window and still
	 * activates on an inside release. */
	reset_requests();
	press(surface, bx + bw / 2, by + bh / 2);
	gdk_headless_inject_pointer_motion(surface, bx + bw / 2 + 60, by + bh / 2);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);
	CHECK(button_clicks == 0);

	reset_requests();
	press(surface, bx + bw / 2, by + bh / 2);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);
	CHECK(button_clicks == 1);

	/* Insensitive headerbar does not start a drag. */
	gtk_widget_set_sensitive(GTK_WIDGET(hb), FALSE);
	reset_requests();
	press(surface, empty_x, empty_y);
	gdk_headless_inject_pointer_motion(surface, empty_x + 100, empty_y);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);
	gtk_widget_set_sensitive(GTK_WIDGET(hb), TRUE);

	/* Touch cancel resets the pending headerbar drag. */
	reset_requests();
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, empty_x, empty_y);
	gdk_headless_inject_touch(surface, GDK_TOUCH_CANCEL, empty_x, empty_y);
	gdk_headless_inject_pointer_motion(surface, empty_x + 100, empty_y);
	sync_display();
	CHECK(last_request.moves == 0);

	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_gtk_header_bar(void)
{
	GtkHeaderBar *bar = GTK_HEADER_BAR(gtk_header_bar_new());
	GtkWidget *button = gtk_button_new_with_label("Action");

	gtk_header_bar_set_show_title_buttons(bar, FALSE);
	gtk_header_bar_pack_start(bar, button);
	g_signal_connect(button, "clicked", G_CALLBACK(on_button_clicked), NULL);

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(GTK_WIDGET(bar), 480, 80, &surface);
	float bx, by, bw, bh;

	bounds_in(button, window, &bx, &by, &bw, &bh);
	double empty_x = bx + bw + 120.0;

	button_clicks = 0;
	reset_requests();
	press(surface, empty_x, 30.0);
	gdk_headless_inject_pointer_motion(surface, empty_x + 60, 30.0);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 1);
	CHECK(fabs(last_request.x - empty_x) < 0.001);

	reset_requests();
	press(surface, bx + bw / 2, by + bh / 2);
	gdk_headless_inject_pointer_motion(surface, bx + bw / 2 + 60, by + bh / 2);
	release(surface);
	sync_display();
	CHECK(last_request.moves == 0);
	CHECK(button_clicks == 0);

	press(surface, bx + bw / 2, by + bh / 2);
	release(surface);
	sync_display();
	CHECK(button_clicks == 1);

	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	gdk_headless_set_toplevel_request_func(on_toplevel_request, NULL);
	test_toplevel_api();
	test_window_handle();
	test_adw_header_bar();
	test_gtk_header_bar();
	gdk_headless_set_toplevel_request_func(NULL, NULL);
	if (failures) {
		fprintf(stderr, "test-window-drag: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-window-drag: all checks passed\n");
	return 0;
}
