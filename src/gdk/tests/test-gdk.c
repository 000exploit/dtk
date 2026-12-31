/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Unit tests for GDK display/backend selection, surfaces, frame clock and events. */
#include "gdk-private.h"
#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static void test_backend_selection(void)
{
	char *log = NULL;
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("GDK_BACKEND");
	unsetenv("WAYLAND_DISPLAY");

	unsetenv("DTK_GDK_BACKEND");
	CHECK(g_strcmp0(dtk_gdk_backend_select_for_test("headless", &log), "headless") == 0);
	CHECK(log && strstr(log, "headless") != NULL);
	g_free(log);
	log = NULL;

	/* wayland is not compiled in by default: clear reason, then fallback */
	const char *sel = dtk_gdk_backend_select_for_test("wayland,headless", &log);
	CHECK(g_strcmp0(sel, "headless") == 0);
	CHECK(log && strstr(log, "wayland") != NULL);
	CHECK(log && (strstr(log, "not compiled in") != NULL || strstr(log, "unavailable") != NULL));
	g_free(log);
	log = NULL;

	sel = dtk_gdk_backend_select_for_test("drm,wayland,headless", &log);
	CHECK(g_strcmp0(sel, "headless") == 0);
	CHECK(log && strstr(log, "drm") != NULL && strstr(log, "wayland") != NULL);
	g_free(log);
	log = NULL;

	sel = dtk_gdk_backend_select_for_test("bogus,headless", &log);
	CHECK(g_strcmp0(sel, "headless") == 0);
	CHECK(log && strstr(log, "unknown") != NULL);
	g_free(log);
	log = NULL;

	CHECK(dtk_gdk_backend_select_for_test("bogus", &log) == NULL);
	CHECK(log && strstr(log, "unknown") != NULL);
	g_free(log);
	log = NULL;

#ifdef DTK_GFX_ENABLE_WAYLAND
	sel = dtk_gdk_backend_select_for_test("wayland", &log);
	CHECK(sel == NULL || g_strcmp0(sel, "headless") == 0);
	CHECK(log && strstr(log, "wayland") != NULL);
	g_free(log);
	log = NULL;
#else
	CHECK(dtk_gdk_backend_select_for_test("wayland", &log) == NULL);
	CHECK(log && strstr(log, "not compiled in") != NULL);
	g_free(log);
	log = NULL;
#endif

	/* environment selection: DTK_GDK_BACKEND overrides GDK_BACKEND */
	setenv("GDK_BACKEND", "bogus", 1);
	setenv("DTK_GDK_BACKEND", "wayland,headless", 1);
	CHECK(g_strcmp0(dtk_gdk_backend_select_for_test(NULL, &log), "headless") == 0);
	g_free(log);
	log = NULL;

	unsetenv("DTK_GDK_BACKEND");
	CHECK(dtk_gdk_backend_select_for_test(NULL, &log) == NULL);
	CHECK(log && strstr(log, "bogus") != NULL);
	g_free(log);
	log = NULL;

	unsetenv("GDK_BACKEND");
	CHECK(g_strcmp0(dtk_gdk_backend_select_for_test(NULL, &log), "headless") == 0);
	g_free(log);
}

static int ev_count;
typedef struct {
	GdkEventType type;
	double x, y;
	guint button;
	guint keyval;
	gboolean emulated;
} RecordedEvent;
static RecordedEvent recorded[32];

static gboolean on_event(GdkEvent *event, gpointer data)
{
	(void)data;
	if (ev_count < (int)G_N_ELEMENTS(recorded)) {
		RecordedEvent *r = &recorded[ev_count];
		r->type = gdk_event_get_event_type(event);
		r->x = -1;
		r->y = -1;
		gdk_event_get_position(event, &r->x, &r->y);
		r->button = gdk_button_event_get_button(event);
		r->keyval = gdk_key_event_get_keyval(event);
		r->emulated = gdk_touch_event_get_emulating_pointer(event);
	}
	ev_count++;
	return TRUE;
}

static int phases[16];
static int n_phases;
static void on_update(GdkFrameClock *c, gpointer d)
{
	(void)c;
	(void)d;
	if (n_phases < 16)
		phases[n_phases++] = 1;
}
static void on_layout(GdkFrameClock *c, gpointer d)
{
	(void)c;
	(void)d;
	if (n_phases < 16)
		phases[n_phases++] = 2;
}
static void on_paint(GdkFrameClock *c, gpointer d)
{
	(void)c;
	(void)d;
	if (n_phases < 16)
		phases[n_phases++] = 3;
}

static void test_rgba_rect(void)
{
	GdkRGBA c;
	CHECK(gdk_rgba_parse(&c, "#ff8000"));
	CHECK(c.red == 1.0f && c.blue == 0.0f && c.alpha == 1.0f && c.green > 0.49f &&
	      c.green < 0.51f);
	GdkRGBA d;
	CHECK(gdk_rgba_parse(&d, "rgba(255, 0, 0, 0.5)"));
	CHECK(d.red == 1.0f && d.green == 0.0f && d.blue == 0.0f && d.alpha == 0.5f);
	CHECK(gdk_rgba_parse(&d, "transparent") && gdk_rgba_is_clear(&d));
	CHECK(!gdk_rgba_is_opaque(&d));
	CHECK(gdk_rgba_parse(&d, "rgb(0%,100%,0%)"));
	CHECK(d.green == 1.0f && d.red == 0.0f && d.alpha == 1.0f);
	CHECK(gdk_rgba_is_opaque(&d));
	CHECK(gdk_rgba_parse(&d, "#11223344") && d.alpha > 0.26f && d.alpha < 0.27f);
	CHECK(!gdk_rgba_parse(&d, "not-a-color"));
	GdkRGBA *copy = gdk_rgba_copy(&c);
	CHECK(gdk_rgba_equal(copy, &c));
	CHECK(gdk_rgba_hash(copy) == gdk_rgba_hash(&c));
	char *str = gdk_rgba_to_string(&c);
	CHECK(str != NULL && str[0] == 'r');
	g_free(str);
	gdk_rgba_free(copy);

	GdkRectangle a = GDK_RECTANGLE_INIT(0, 0, 10, 10);
	GdkRectangle b = GDK_RECTANGLE_INIT(5, 5, 10, 10);
	GdkRectangle out;
	CHECK(gdk_rectangle_intersect(&a, &b, &out));
	CHECK(out.x == 5 && out.y == 5 && out.width == 5 && out.height == 5);
	CHECK(gdk_rectangle_contains_point(&a, 9, 9));
	CHECK(!gdk_rectangle_contains_point(&a, 10, 9));
	gdk_rectangle_union(&a, &b, &out);
	CHECK(out.x == 0 && out.y == 0 && out.width == 15 && out.height == 15);
	GdkRectangle far = GDK_RECTANGLE_INIT(20, 20, 5, 5);
	CHECK(!gdk_rectangle_intersect(&a, &far, &out));
	CHECK(gdk_rectangle_get_type() != 0 && gdk_rgba_get_type() != 0);
}

static void test_display_surface_events(void)
{
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("GDK_BACKEND");
	GdkDisplay *display = gdk_display_open("headless");
	CHECK(display != NULL);
	if (!display)
		return;
	CHECK(g_strcmp0(gdk_display_get_name(display), "headless") == 0);
	CHECK(!gdk_display_is_closed(display));
	GdkSeat *seat = gdk_display_get_default_seat(display);
	CHECK(seat != NULL);
	CHECK(gdk_seat_get_display(seat) == display);
	CHECK((gdk_seat_get_capabilities(seat) & GDK_SEAT_CAPABILITY_POINTER) != 0);
	CHECK((gdk_seat_get_capabilities(seat) & GDK_SEAT_CAPABILITY_TOUCH) != 0);
	CHECK((gdk_seat_get_capabilities(seat) & GDK_SEAT_CAPABILITY_KEYBOARD) != 0);
	GdkDevice *pointer = gdk_seat_get_pointer(seat);
	GdkDevice *keyboard = gdk_seat_get_keyboard(seat);
	CHECK(pointer && gdk_device_get_source(pointer) == GDK_SOURCE_MOUSE);
	CHECK(keyboard && gdk_device_get_source(keyboard) == GDK_SOURCE_KEYBOARD);
	CHECK(gdk_device_get_display(pointer) == display);
	CHECK(gdk_device_get_seat(pointer) == seat);
	CHECK(gdk_device_get_has_cursor(pointer));
	CHECK(!gdk_device_get_has_cursor(keyboard));
	GList *devs = gdk_seat_get_devices(seat, GDK_SEAT_CAPABILITY_ALL);
	CHECK(g_list_length(devs) == 3);
	g_list_free(devs);
	GdkMonitor *monitor = gdk_display_get_monitor_at_surface(display, NULL);
	CHECK(monitor != NULL);
	GdkRectangle geom;
	gdk_monitor_get_geometry(monitor, &geom);
	CHECK(geom.width == 1280 && geom.height == 720);
	CHECK(gdk_monitor_get_scale_factor(monitor) == 1);
	GList *monitors = gdk_display_get_monitors(display);
	CHECK(g_list_length(monitors) == 1);
	g_list_free(monitors);

	dtk_gdk_display_set_event_handler(display, on_event, NULL);
	CHECK(dtk_gdk_display_has_event_handler(display));

	GdkSurface *surface = gdk_surface_new_toplevel(display);
	CHECK(surface != NULL);
	CHECK(gdk_surface_get_display(surface) == display);
	CHECK(gdk_surface_get_width(surface) == 640 && gdk_surface_get_height(surface) == 480);
	CHECK(gdk_surface_get_scale_factor(surface) == 1);
	CHECK(gdk_surface_get_scale(surface) == 1.0);
	CHECK(!gdk_surface_get_mapped(surface));
	CHECK(!gdk_surface_is_destroyed(surface));
	CHECK(gdk_toplevel_get_type() == gdk_surface_get_type());

	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	CHECK(clock != NULL);
	g_signal_connect(clock, "update", G_CALLBACK(on_update), NULL);
	g_signal_connect(clock, "layout", G_CALLBACK(on_layout), NULL);
	g_signal_connect(clock, "paint", G_CALLBACK(on_paint), NULL);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == 0);
	/* requesting phases schedules a frame in the main loop, not synchronously */
	gdk_surface_request_layout(surface);
	CHECK(gdk_display_has_pending_frames(display));
	CHECK(gdk_frame_clock_get_frame_counter(clock) == 0);
	gdk_display_sync(display);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == 1);
	CHECK(!gdk_display_has_pending_frames(display));
	CHECK(n_phases >= 3);
	CHECK(phases[0] == 1 && phases[1] == 2 && phases[2] == 3);
	CHECK(gdk_frame_clock_get_frame_time(clock) > 0);
	CHECK(gdk_frame_clock_get_fps(clock) == 60.0);
	gint64 interval = 0, present = 0;
	gdk_frame_clock_get_refresh_info(clock, 1000, &interval, &present);
	CHECK(interval == 16667 && present == 1000 + 16667);
	CHECK(gdk_frame_clock_get_current_timings(clock) == NULL);

	/* configure/resize through the internal hook used by GtkWindow */
	CHECK(dtk_gdk_surface_configure(surface, 320, 200));
	CHECK(gdk_surface_get_width(surface) == 320 && gdk_surface_get_height(surface) == 200);
	CHECK(!dtk_gdk_surface_configure(surface, 320, 200));
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	CHECK(gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride));
	CHECK(pixels != NULL && w == 320 && h == 200 && stride == 320 * 4);

	/* synthetic pointer/touch/key/delete events */
	ev_count = 0;
	gdk_headless_inject_pointer_motion(surface, 50.0, 60.0);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	CHECK(ev_count == 3);
	CHECK(recorded[0].type == GDK_MOTION_NOTIFY && recorded[0].x == 50.0 && recorded[0].y == 60.0);
	CHECK(recorded[1].type == GDK_BUTTON_PRESS && recorded[1].button == 1);
	CHECK(recorded[2].type == GDK_BUTTON_RELEASE && recorded[2].button == 1);
	double px = 0, py = 0;
	GdkModifierType mask = 0;
	CHECK(gdk_surface_get_device_position(surface, pointer, &px, &py, &mask));
	CHECK(px == 50.0 && py == 60.0);
	CHECK((mask & GDK_BUTTON1_MASK) == 0);
	gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, 70.0, 80.0);
	gdk_headless_inject_touch(surface, GDK_TOUCH_END, 70.0, 80.0);
	CHECK(recorded[3].type == GDK_TOUCH_BEGIN && recorded[3].emulated);
	CHECK(recorded[4].type == GDK_TOUCH_END);
	GdkEvent *touch_ev = dtk_gdk_event_new_touch(display, GDK_TOUCH_BEGIN, surface, 1.0, 2.0, 0);
	CHECK(gdk_touch_event_get_emulating_pointer(touch_ev));
	CHECK(gdk_event_get_event_sequence(touch_ev) != NULL);
	CHECK(gdk_event_get_seat(touch_ev) == seat);
	CHECK(gdk_event_get_device(touch_ev) != NULL);
	CHECK(gdk_event_get_time(touch_ev) > 0);
	gdk_event_unref(touch_ev);
	gdk_headless_inject_key(surface, TRUE, 'a');
	CHECK(recorded[5].type == GDK_KEY_PRESS && recorded[5].keyval == 'a');

	GdkEvent *del = dtk_gdk_event_new_delete(surface);
	CHECK(gdk_event_get_event_type(del) == GDK_DELETE);
	CHECK(gdk_event_get_surface(del) == surface);
	CHECK(gdk_event_get_display(del) == display);
	GdkEvent *del_ref = gdk_event_ref(del);
	CHECK(del_ref == del);
	gdk_display_put_event(display, del);
	CHECK(ev_count == 7 && recorded[6].type == GDK_DELETE);
	gdk_event_unref(del_ref);
	gdk_event_unref(del);

	/* draft-2: direct rendering to headless buffer */
	DtkPaintSurface *fb = dtk_gdk_surface_get_buffer(surface);
	CHECK(fb != NULL && fb->width == 320 && fb->height == 200);
	GskRenderNode *node = gsk_color_node_new(&(GdkRGBA){ 1, 0, 0, 1 },
						 &GRAPHENE_RECT_INIT(0, 0, 10, 10));
	CHECK(node != NULL && gsk_render_node_get_node_type(node) == GSK_COLOR_NODE);

	/* mapped state toggles through the toplevel API */
	GdkToplevelLayout *layout = gdk_toplevel_layout_new();
	CHECK(gdk_toplevel_layout_get_resizable(layout));
	gdk_toplevel_layout_set_maximized(layout, TRUE);
	gboolean maximized = FALSE, fullscreen = FALSE;
	CHECK(gdk_toplevel_layout_get_type() != 0);
	CHECK(gdk_toplevel_layout_get_maximized(layout, &maximized) && maximized);
	CHECK(!gdk_toplevel_layout_get_fullscreen(layout, &fullscreen) && !fullscreen);
	gdk_toplevel_layout_set_fullscreen(layout, TRUE, monitor);
	CHECK(gdk_toplevel_layout_get_fullscreen(layout, &fullscreen) && fullscreen);
	CHECK(gdk_toplevel_layout_get_fullscreen_monitor(layout) == monitor);
	GdkToplevelLayout *copy = gdk_toplevel_layout_copy(layout);
	CHECK(gdk_toplevel_layout_equal(layout, copy));
	gdk_toplevel_layout_unref(copy);
	gdk_toplevel_set_title(GDK_TOPLEVEL(surface), "hello");
	gdk_toplevel_present(GDK_TOPLEVEL(surface), layout);
	gdk_toplevel_layout_unref(layout);
	CHECK(gdk_surface_get_mapped(surface));
	CHECK((gdk_toplevel_get_state(GDK_TOPLEVEL(surface)) & GDK_TOPLEVEL_STATE_MAXIMIZED) != 0);
	gdk_surface_hide(surface);
	CHECK(!gdk_surface_get_mapped(surface));

	gsk_render_node_unref(node);
	gdk_surface_destroy(surface);
	CHECK(gdk_surface_is_destroyed(surface));
	g_object_unref(surface);
	gdk_display_close(display);
	CHECK(gdk_display_is_closed(display));
	g_object_unref(display);
}

typedef struct {
	int moves;
	int resizes;
	GdkSurface *surface;
	GdkDevice *device;
	GdkSurfaceEdge edge;
	int button;
	double x, y;
	guint32 timestamp;
} ToplevelRequestRecord;

static ToplevelRequestRecord request_record;

static gboolean testmove_probe(GError **error)
{
	(void)error;
	return TRUE;
}

static gboolean testmove_display_open(GdkDisplay *display, const char *name, GError **error)
{
	(void)display;
	(void)name;
	(void)error;
	return TRUE;
}

static void testmove_display_close(GdkDisplay *display)
{
	(void)display;
}

static gboolean testmove_surface_create(GdkSurface *surface, GError **error)
{
	(void)surface;
	(void)error;
	return TRUE;
}

static gboolean testmove_surface_destroy_called;

static void testmove_surface_destroy(GdkSurface *surface)
{
	(void)surface;
	testmove_surface_destroy_called = TRUE;
}

static gboolean testmove_begin_move(GdkSurface *surface, GdkDevice *device, int button,
				    double x, double y, guint32 timestamp)
{
	request_record.moves++;
	request_record.surface = surface;
	request_record.device = device;
	request_record.button = button;
	request_record.x = x;
	request_record.y = y;
	request_record.timestamp = timestamp;
	return TRUE;
}

static gboolean testmove_begin_resize(GdkSurface *surface, GdkSurfaceEdge edge,
				      GdkDevice *device, int button, double x, double y,
				      guint32 timestamp)
{
	request_record.resizes++;
	request_record.surface = surface;
	request_record.edge = edge;
	request_record.device = device;
	request_record.button = button;
	request_record.x = x;
	request_record.y = y;
	request_record.timestamp = timestamp;
	return TRUE;
}

static const DtkGdkBackend testmove_backend = {
	.name = "testmove",
	.probe = testmove_probe,
	.display_open = testmove_display_open,
	.display_close = testmove_display_close,
	.surface_create = testmove_surface_create,
	.surface_destroy = testmove_surface_destroy,
	.toplevel_begin_move = testmove_begin_move,
	.toplevel_begin_resize = testmove_begin_resize,
};

static void test_toplevel_vtable_dispatch(void)
{
	extern const DtkGdkBackend dtk_gdk_backend_headless;

	CHECK(dtk_gdk_backend_headless.toplevel_begin_move == NULL);
	CHECK(dtk_gdk_backend_headless.toplevel_begin_resize == NULL);
	dtk_gdk_backend_register(&testmove_backend);
	memset(&request_record, 0, sizeof(request_record));
	testmove_surface_destroy_called = FALSE;
	GdkDisplay *display = gdk_display_open("testmove");

	CHECK(display != NULL);
	if (!display)
		return;
	CHECK(g_strcmp0(gdk_display_get_name(display), "testmove") == 0);
	GdkSurface *surface = gdk_surface_new_toplevel(display);

	CHECK(surface != NULL);
	if (!surface) {
		gdk_display_close(display);
		g_object_unref(display);
		return;
	}
	GdkSeat *seat = gdk_display_get_default_seat(display);
	GdkDevice *pointer = seat ? gdk_seat_get_pointer(seat) : NULL;

	CHECK(pointer != NULL);
	gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), pointer, 1, 12.5, 34.5, 99);
	CHECK(request_record.moves == 1);
	CHECK(request_record.resizes == 0);
	CHECK(request_record.surface == surface);
	CHECK(request_record.device == pointer);
	CHECK(request_record.button == 1);
	CHECK(request_record.x == 12.5 && request_record.y == 34.5);
	CHECK(request_record.timestamp == 99);

	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), GDK_SURFACE_EDGE_SOUTH_EAST,
				  pointer, 1, 5.0, 6.0, 100);
	CHECK(request_record.resizes == 1);
	CHECK(request_record.moves == 1);
	CHECK(request_record.edge == GDK_SURFACE_EDGE_SOUTH_EAST);
	CHECK(request_record.x == 5.0 && request_record.y == 6.0);
	CHECK(request_record.timestamp == 100);

	/* Invalid edge values are rejected before reaching the backend. */
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), (GdkSurfaceEdge)99, pointer, 1,
				  0, 0, 0);
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), (GdkSurfaceEdge)-1, pointer, 1,
				  0, 0, 0);
	CHECK(request_record.resizes == 1);

	/* Destroyed surfaces ignore requests. */
	gdk_surface_destroy(surface);
	CHECK(testmove_surface_destroy_called);
	CHECK(gdk_surface_is_destroyed(surface));
	gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), pointer, 1, 1, 2, 3);
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), GDK_SURFACE_EDGE_NORTH,
				  pointer, 1, 1, 2, 3);
	CHECK(request_record.moves == 1 && request_record.resizes == 1);
	g_object_unref(surface);
	gdk_display_close(display);
	g_object_unref(display);
}

static void test_default_display(void)
{
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("GDK_BACKEND");
	GdkDisplay *def = gdk_display_get_default();
	CHECK(def != NULL);
	if (!def)
		return;
	CHECK(g_strcmp0(gdk_display_get_name(def), "headless") == 0);
	CHECK(gdk_display_get_default() == def);
	g_object_ref(def);
	gdk_display_close(def);
	CHECK(gdk_display_is_closed(def));
	g_object_unref(def);
	/* the next get_default() opens a fresh display */
	GdkDisplay *def2 = gdk_display_get_default();
	CHECK(def2 != NULL);
	if (def2)
		gdk_display_close(def2);
}

int main(void)
{
	test_backend_selection();
	test_rgba_rect();
	test_display_surface_events();
	test_toplevel_vtable_dispatch();
	test_default_display();
	if (failures) {
		fprintf(stderr, "test-gdk: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-gdk: all checks passed\n");
	return 0;
}
