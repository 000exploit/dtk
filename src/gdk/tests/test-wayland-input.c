/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GDK input/cursor/scroll/popup/clipboard unit tests (headless hooks).
 * Wayland-specific protocol behavior is covered by test-wayland-gdk and the
 * dtk/wayland test suite; this test validates the GDK API surface and event
 * decoding shared by the backends.
 */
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

typedef struct {
	GdkEventType type;
	guint keyval;
	guint keycode;
	guint32 unicode;
	GdkModifierType state;
	GdkModifierType consumed;
	guint layout;
	guint level;
	gboolean is_modifier;
	GdkScrollDirection direction;
	GdkScrollUnit unit;
	double dx;
	double dy;
	double x;
	double y;
	gboolean is_stop;
	GdkEventSequence *sequence;
} Recorded;
static Recorded recs[16];
static int nrecs;

static gboolean on_event(GdkEvent *event, gpointer data)
{
	(void)data;
	if (nrecs < (int)G_N_ELEMENTS(recs)) {
		Recorded *r = &recs[nrecs];
		memset(r, 0, sizeof(*r));
		r->type = gdk_event_get_event_type(event);
		r->state = gdk_event_get_modifier_state(event);
		r->keyval = gdk_key_event_get_keyval(event);
		r->keycode = gdk_key_event_get_keycode(event);
		r->unicode = gdk_key_event_get_unicode(event);
		r->consumed = gdk_key_event_get_consumed_modifiers(event);
		r->layout = gdk_key_event_get_layout(event);
		r->level = gdk_key_event_get_level(event);
		r->is_modifier = gdk_key_event_is_modifier(event);
		r->direction = gdk_scroll_event_get_direction(event);
		r->unit = gdk_scroll_event_get_unit(event);
		gdk_scroll_event_get_deltas(event, &r->dx, &r->dy);
		r->is_stop = gdk_scroll_event_is_stop(event);
		gdk_event_get_position(event, &r->x, &r->y);
		r->sequence = gdk_event_get_event_sequence(event);
	}
	nrecs++;
	return TRUE;
}

static void test_key_events(GdkDisplay *display, GdkSurface *surface)
{
	nrecs = 0;
	GdkEvent *ev = dtk_gdk_event_new_key_full(display, TRUE, surface, 'A', 38,
						  GDK_SHIFT_MASK | GDK_LOCK_MASK, 'A',
						  GDK_SHIFT_MASK, 0, 1, FALSE);
	dtk_gdk_event_emit(display, ev);
	gdk_event_unref(ev);
	CHECK(nrecs == 1);
	CHECK(recs[0].type == GDK_KEY_PRESS);
	CHECK(recs[0].keyval == 'A');
	CHECK(recs[0].keycode == 38);
	CHECK(recs[0].unicode == 'A');
	CHECK((recs[0].state & GDK_SHIFT_MASK) != 0);
	CHECK((recs[0].state & GDK_LOCK_MASK) != 0);
	CHECK(recs[0].consumed == GDK_SHIFT_MASK);
	CHECK(recs[0].layout == 0);
	CHECK(recs[0].level == 1);
	CHECK(!recs[0].is_modifier);

	ev = dtk_gdk_event_new_key_full(display, FALSE, surface, 0xffe1, 50, 0, 0, 0, 0, 0,
				       TRUE);
	guint kv = 0;
	GdkModifierType mods = 0;
	CHECK(gdk_key_event_is_modifier(ev));
	CHECK(gdk_key_event_get_match(ev, &kv, &mods));
	CHECK(kv == 0xffe1 && mods == 0);
	dtk_gdk_event_emit(display, ev);
	CHECK(nrecs == 2 && recs[1].is_modifier && recs[1].type == GDK_KEY_RELEASE);
	gdk_event_unref(ev);

	/* Plain injection still creates a valid key event. */
	gdk_headless_inject_key(surface, TRUE, 'z');
	CHECK(nrecs == 3 && recs[2].type == GDK_KEY_PRESS && recs[2].keyval == 'z');
}

static void test_scroll_events(GdkDisplay *display, GdkSurface *surface)
{
	nrecs = 0;
	GdkEvent *ev = dtk_gdk_event_new_scroll(display, surface, 10.0, 20.0, GDK_CONTROL_MASK,
						GDK_SCROLL_DOWN, 0.0, 1.5, FALSE,
						GDK_SCROLL_UNIT_WHEEL);

	dtk_gdk_event_emit(display, ev);
	gdk_event_unref(ev);
	CHECK(nrecs == 1);
	CHECK(recs[0].type == GDK_SCROLL);
	CHECK(recs[0].direction == GDK_SCROLL_DOWN);
	CHECK(recs[0].dx == 0.0 && recs[0].dy == 1.5);
	CHECK(!recs[0].is_stop && recs[0].unit == GDK_SCROLL_UNIT_WHEEL);
	CHECK(recs[0].x == 10.0 && recs[0].y == 20.0);
	CHECK((recs[0].state & GDK_CONTROL_MASK) != 0);

	ev = dtk_gdk_event_new_scroll(display, surface, 0, 0, 0, GDK_SCROLL_LEFT, 0, 0, TRUE,
				      GDK_SCROLL_UNIT_FINGER);
	dtk_gdk_event_emit(display, ev);
	gdk_event_unref(ev);
	CHECK(nrecs == 2 && recs[1].is_stop && recs[1].direction == GDK_SCROLL_LEFT);
	CHECK(recs[1].unit == GDK_SCROLL_UNIT_FINGER);

	gdk_headless_inject_scroll(surface, 0.0, -2.0);
	CHECK(nrecs == 3 && recs[2].type == GDK_SCROLL && recs[2].direction == GDK_SCROLL_UP);
	CHECK(recs[2].dy == -2.0);
}

static void test_touch_sequences(GdkDisplay *display, GdkSurface *surface)
{
	nrecs = 0;
	static GdkEventSequence s1, s2;
	GdkEvent *t1 = dtk_gdk_event_new_touch_ex(display, GDK_TOUCH_BEGIN, surface, 1.0, 2.0,
						  0, &s1, FALSE);
	GdkEvent *t2 = dtk_gdk_event_new_touch_ex(display, GDK_TOUCH_BEGIN, surface, 3.0, 4.0,
						  0, &s2, FALSE);

	dtk_gdk_event_emit(display, t1);
	dtk_gdk_event_emit(display, t2);
	gdk_event_unref(t1);
	gdk_event_unref(t2);
	CHECK(nrecs == 2);
	CHECK(recs[0].sequence == &s1 && recs[1].sequence == &s2);
	CHECK(recs[0].sequence != recs[1].sequence);
	GdkEvent *emu = dtk_gdk_event_new_touch(display, GDK_TOUCH_BEGIN, surface, 0, 0, 0);
	CHECK(gdk_touch_event_get_emulating_pointer(emu));
	CHECK(gdk_event_get_event_sequence(emu) != NULL);
	gdk_event_unref(emu);
}

static void test_cursors(GdkSurface *surface)
{
	GdkDisplay *display = surface->display;
	GdkCursor *def = gdk_cursor_new_from_name(NULL, NULL);
	GdkCursor *ptr = gdk_cursor_new_from_name("pointer", def);

	CHECK(def != NULL && ptr != NULL);
	CHECK(g_strcmp0(gdk_cursor_get_name(def), "default") == 0);
	CHECK(g_strcmp0(gdk_cursor_get_name(ptr), "pointer") == 0);
	CHECK(gdk_cursor_get_fallback(ptr) == def);
	CHECK(gdk_cursor_get_texture(ptr) == NULL);
	CHECK(gdk_display_get_default_cursor_size(display) == 24);
	int mw = 0, mh = 0;
	gdk_display_get_maximal_cursor_size(display, &mw, &mh);
	CHECK(mw >= 24 && mh >= 24);

	const char *names[] = { "default", "pointer", "text", "crosshair", "move",
				"not-allowed", "wait", "ew-resize", "ns-resize" };
	for (size_t i = 0; i < G_N_ELEMENTS(names); i++) {
		GdkCursor *c = gdk_cursor_new_from_name(names[i], NULL);
		DtkCursorPixels pix;
		CHECK(c != NULL);
		CHECK(dtk_gdk_cursor_get_pixels(c, 24, 1, &pix));
		CHECK(pix.width == 24 && pix.height == 24 && pix.pixels != NULL);
		CHECK(pix.hotspot_x >= 0 && pix.hotspot_x < 24);
		CHECK(pix.hotspot_y >= 0 && pix.hotspot_y < 24);
		gboolean any = FALSE;
		for (int p = 0; p < 24 * 24; p++) {
			guint32 px;

			memcpy(&px, pix.pixels + (size_t)p * 4, 4);
			if (px != 0) {
				any = TRUE;
				break;
			}
		}
		CHECK(any);
		g_free(pix.pixels);
		g_object_unref(c);
	}

	gdk_surface_set_cursor(surface, ptr);
	CHECK(gdk_surface_get_cursor(surface) == ptr);
	CHECK(gdk_surface_get_device_cursor(surface, NULL) == ptr);
	g_object_unref(ptr);
	CHECK(gdk_surface_get_cursor(surface) != NULL);
	CHECK(g_strcmp0(gdk_cursor_get_name(gdk_surface_get_cursor(surface)), "pointer") == 0);
	gdk_surface_set_cursor(surface, NULL);
	CHECK(gdk_surface_get_cursor(surface) == NULL);
	g_object_unref(def);
}

static void test_popup_headless(GdkDisplay *display)
{
	GdkSurface *parent = gdk_surface_new_toplevel(display);

	CHECK(parent != NULL);
	GdkToplevelLayout *tl = gdk_toplevel_layout_new();

	gdk_toplevel_present(GDK_TOPLEVEL(parent), tl);
	gdk_toplevel_layout_unref(tl);
	CHECK(gdk_surface_get_mapped(parent));

	GdkSurface *pop = gdk_surface_new_popup(parent, TRUE);

	CHECK(pop != NULL);
	CHECK(pop->is_popup);
	CHECK(gdk_popup_get_parent(GDK_POPUP(pop)) == parent);
	CHECK(gdk_popup_get_autohide(GDK_POPUP(pop)));
	GdkRectangle anchor = GDK_RECTANGLE_INIT(5, 6, 10, 12);
	GdkPopupLayout *layout = gdk_popup_layout_new(&anchor, GDK_GRAVITY_NORTH_WEST,
						      GDK_GRAVITY_SOUTH_EAST);

	CHECK(layout != NULL);
	gdk_popup_layout_set_offset(layout, 3, 4);
	gdk_popup_layout_set_anchor_hints(layout, GDK_ANCHOR_FLIP | GDK_ANCHOR_SLIDE);
	GdkPopupLayout *copy = gdk_popup_layout_copy(layout);

	CHECK(gdk_popup_layout_equal(layout, copy));
	int dx = 0, dy = 0;
	gdk_popup_layout_get_offset(layout, &dx, &dy);
	CHECK(dx == 3 && dy == 4);
	CHECK(gdk_popup_layout_get_rect_anchor(layout) == GDK_GRAVITY_NORTH_WEST);
	CHECK(gdk_popup_layout_get_surface_anchor(layout) == GDK_GRAVITY_SOUTH_EAST);
	GdkAnchorHints hints = gdk_popup_layout_get_anchor_hints(copy);

	CHECK(hints == (GDK_ANCHOR_FLIP | GDK_ANCHOR_SLIDE));
	CHECK(gdk_popup_present(GDK_POPUP(pop), 180, 100, layout));
	CHECK(gdk_surface_get_mapped(pop));
	CHECK(gdk_surface_get_width(pop) == 180 && gdk_surface_get_height(pop) == 100);
	CHECK(gdk_popup_get_position_x(GDK_POPUP(pop)) == 8);
	CHECK(gdk_popup_get_position_y(GDK_POPUP(pop)) == 10);
	CHECK(gdk_popup_get_rect_anchor(GDK_POPUP(pop)) == GDK_GRAVITY_NORTH_WEST);
	CHECK(gdk_popup_get_surface_anchor(GDK_POPUP(pop)) == GDK_GRAVITY_SOUTH_EAST);
	CHECK(gdk_popup_present(GDK_POPUP(pop), 200, 120, layout));
	CHECK(gdk_surface_get_width(pop) == 200 && gdk_surface_get_height(pop) == 120);
	gdk_surface_hide(pop);
	CHECK(!gdk_surface_get_mapped(pop));
	gdk_popup_layout_unref(copy);
	gdk_popup_layout_unref(layout);
	gdk_surface_destroy(pop);
	g_object_unref(pop);

	/* Destroying a parent tears down its child popups. */
	GdkSurface *child = gdk_surface_new_popup(parent, FALSE);

	CHECK(child != NULL);
	CHECK(gdk_popup_present(GDK_POPUP(child), 60, 40, NULL));
	gdk_surface_destroy(parent);
	CHECK(gdk_surface_is_destroyed(child));
	g_object_unref(child);
	g_object_unref(parent);
}

static void test_clipboard_headless(GdkDisplay *display)
{
	GdkClipboard *cb = gdk_display_get_clipboard(display);

	CHECK(cb != NULL);
	CHECK(gdk_display_get_clipboard(display) == cb);
	CHECK(gdk_clipboard_get_display(cb) == display);
	CHECK(gdk_clipboard_get_text(cb) == NULL);
	CHECK(gdk_clipboard_set_text(cb, "hello clipboard"));
	char *text = gdk_clipboard_get_text(cb);

	CHECK(text != NULL && strcmp(text, "hello clipboard") == 0);
	g_free(text);
	CHECK(gdk_clipboard_set_text(cb, NULL));
	text = gdk_clipboard_get_text(cb);
	CHECK(text != NULL && strcmp(text, "") == 0);
	g_free(text);
}

int main(void)
{
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("GDK_BACKEND");
	GdkDisplay *display = gdk_display_open("headless");

	CHECK(display != NULL);
	if (!display)
		return 1;
	dtk_gdk_display_set_event_handler(display, on_event, NULL);
	GdkSurface *surface = gdk_surface_new_toplevel(display);

	CHECK(surface != NULL);
	test_key_events(display, surface);
	test_scroll_events(display, surface);
	test_touch_sequences(display, surface);
	test_cursors(surface);
	test_clipboard_headless(display);
	test_popup_headless(display);
	gdk_surface_destroy(surface);
	g_object_unref(surface);
	gdk_display_close(display);
	g_object_unref(display);
	if (failures) {
		fprintf(stderr, "test-wayland-input: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-wayland-input: all checks passed\n");
	return 0;
}
