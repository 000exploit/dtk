/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * dtk-wayland-demo: minimal xdg-shell + wl_shm client built on the DTK
 * Wayland transport (no libwayland).  Paints a gradient with a rounded panel
 * and button-like rectangle, prints input events and exits cleanly.
 */
#include "dtk-wayland.h"

#include <errno.h>
#include <getopt.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct DemoState {
	DtwDisplay *display;
	DtwSurface *surface;
	bool configured;
	bool closed;
	bool needs_paint;
	int configures;
	int frames_presented;
	int frame_callbacks;
	int buffer_releases;
	int pointer_events;
	int key_events;
	uint32_t width;
	uint32_t height;
} DemoState;

static uint64_t now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void put_pixel(DtwDrawable *d, uint32_t x, uint32_t y, uint32_t argb)
{
	uint32_t px = argb;

	if (x >= d->width || y >= d->height)
		return;
	memcpy(d->data + (size_t)y * d->stride + (size_t)x * 4u, &px, 4);
}

static void fill_rounded_rect(DtwDrawable *d, int32_t x0, int32_t y0,
			      int32_t w, int32_t h, int32_t r, uint32_t color)
{
	int32_t x1 = x0 + w - 1;
	int32_t y1 = y0 + h - 1;
	int32_t y;

	if (w <= 0 || h <= 0)
		return;
	if (r > w / 2)
		r = w / 2;
	if (r > h / 2)
		r = h / 2;
	if (r < 0)
		r = 0;
	for (y = y0; y <= y1; y++) {
		int32_t x;

		for (x = x0; x <= x1; x++) {
			int32_t dx = 0, dy = 0;

			if (x < x0 + r)
				dx = x0 + r - x;
			else if (x > x1 - r)
				dx = x - (x1 - r);
			if (y < y0 + r)
				dy = y0 + r - y;
			else if (y > y1 - r)
				dy = y - (y1 - r);
			if (dx && dy && dx * dx + dy * dy > r * r)
				continue;
			put_pixel(d, (uint32_t)x, (uint32_t)y, color);
		}
	}
}

static void paint_drawable(DtwDrawable *d, uint32_t frame_index)
{
	uint32_t phase = (frame_index * 6u) % 48u;
	uint32_t x, y;

	/* Diagonal blue -> purple gradient with a slow colour drift. */
	for (y = 0; y < d->height; y++) {
		for (x = 0; x < d->width; x++) {
			uint32_t r = 20u + (uint32_t)((uint64_t)x * 70u / d->width) + phase;
			uint32_t g = 36u + (uint32_t)((uint64_t)y * 46u / d->height);
			uint32_t b = 110u + (uint32_t)((uint64_t)x * 90u / d->width);

			if (r > 255u)
				r = 255u;
			if (b > 255u)
				b = 255u;
			put_pixel(d, x, y, 0xff000000u | (r << 16) | (g << 8) | b);
		}
	}

	/* Rounded panel. */
	{
		int32_t panel_w = (int32_t)d->width - 48;
		int32_t panel_h = (int32_t)d->height - 48;

		if (panel_w > 32 && panel_h > 48)
			fill_rounded_rect(d, 24, 24, panel_w, panel_h, 20, 0xfff5f5f7u);
	}
	/* A few card-like rows. */
	{
		int32_t x = 48;
		int32_t w = (int32_t)d->width - 96;

		if (w > 40 && d->height > 150) {
			fill_rounded_rect(d, x, 58, w, 44, 12, 0xffd9dde6u);
			fill_rounded_rect(d, x, 114, w, 44, 12, 0xffd9dde6u);
		}
	}
	/* Button-like accent rectangle centred near the bottom. */
	{
		int32_t bw = 148, bh = 40;
		int32_t bx = ((int32_t)d->width - bw) / 2;
		int32_t by = (int32_t)d->height - 84;

		if (bx > 24 && by > 24 && by + bh < (int32_t)d->height - 24) {
			fill_rounded_rect(d, bx, by, bw, bh, 12, 0xff3584e4u);
			fill_rounded_rect(d, bx + 34, by + 16, bw - 68, 8, 4, 0xfff8fafcu);
		}
	}
}

/* --- callbacks ---------------------------------------------------- */

static void on_configure(void *ud, DtwSurface *surface, uint32_t width,
			 uint32_t height, uint32_t states)
{
	DemoState *st = ud;

	st->configured = true;
	st->needs_paint = true;
	st->configures++;
	st->width = width;
	st->height = height;
	printf("configure %ux%u states=0x%x\n", width, height, states);
	fflush(stdout);
	(void)surface;
}

static void on_close(void *ud, DtwSurface *surface)
{
	DemoState *st = ud;

	st->closed = true;
	printf("close requested\n");
	fflush(stdout);
	(void)surface;
}

static void on_frame(void *ud, DtwSurface *surface, uint32_t time_ms)
{
	DemoState *st = ud;

	st->frame_callbacks++;
	st->needs_paint = true;
	(void)surface;
	(void)time_ms;
}

static void on_buffer_release(void *ud, DtwSurface *surface)
{
	DemoState *st = ud;

	st->buffer_releases++;
	st->needs_paint = true;
	(void)surface;
}

static void on_pointer_enter(void *ud, DtwSurface *surface, uint32_t serial,
			     uint32_t time_ms, double x, double y)
{
	DemoState *st = ud;

	st->pointer_events++;
	printf("pointer enter serial=%u time=%u x=%.2f y=%.2f\n", serial, time_ms, x, y);
	fflush(stdout);
	(void)surface;
}

static void on_pointer_leave(void *ud, DtwSurface *surface, uint32_t serial,
			     uint32_t time_ms)
{
	DemoState *st = ud;

	st->pointer_events++;
	printf("pointer leave serial=%u time=%u\n", serial, time_ms);
	fflush(stdout);
	(void)surface;
}

static void on_pointer_motion(void *ud, DtwSurface *surface, uint32_t time_ms,
			      double x, double y)
{
	DemoState *st = ud;

	st->pointer_events++;
	printf("pointer motion time=%u x=%.2f y=%.2f\n", time_ms, x, y);
	fflush(stdout);
	(void)surface;
}

static void on_pointer_button(void *ud, DtwSurface *surface, uint32_t serial,
			     uint32_t time_ms, uint32_t button, uint32_t state)
{
	DemoState *st = ud;

	st->pointer_events++;
	printf("pointer button serial=%u time=%u button=0x%x state=%u\n",
	       serial, time_ms, button, state);
	fflush(stdout);
	(void)surface;
}

static void on_pointer_axis(void *ud, DtwSurface *surface, uint32_t time_ms,
			    uint32_t axis, double value)
{
	DemoState *st = ud;

	st->pointer_events++;
	printf("pointer axis time=%u axis=%u value=%.2f\n", time_ms, axis, value);
	fflush(stdout);
	(void)surface;
}

static void on_pointer_frame(void *ud, DtwSurface *surface)
{
	(void)ud;
	(void)surface;
}

static void on_key(void *ud, DtwSurface *surface, uint32_t serial,
		   uint32_t time_ms, uint32_t keycode, uint32_t state)
{
	DemoState *st = ud;
	uint32_t keysym = dtw_keycode_to_keysym(keycode, false);
	uint32_t ascii = dtw_keysym_to_ascii(keysym);

	st->key_events++;
	printf("key serial=%u time=%u keycode=%u state=%u keysym=0x%x ascii=%c\n",
	       serial, time_ms, keycode, state, keysym, ascii ? (char)ascii : '?');
	fflush(stdout);
	(void)surface;
}

static void on_keyboard_modifiers(void *ud, DtwSurface *surface, uint32_t serial,
				  uint32_t depressed, uint32_t latched,
				  uint32_t locked, uint32_t group)
{
	printf("modifiers serial=%u depressed=0x%x latched=0x%x locked=0x%x group=%u\n",
	       serial, depressed, latched, locked, group);
	fflush(stdout);
	(void)ud;
	(void)surface;
}

static void on_touch_down(void *ud, DtwSurface *surface, uint32_t serial,
			  uint32_t time_ms, int32_t id, double x, double y)
{
	printf("touch down serial=%u time=%u id=%d x=%.2f y=%.2f\n",
	       serial, time_ms, id, x, y);
	fflush(stdout);
	(void)ud;
	(void)surface;
}

static void usage(const char *prog)
{
	printf("Usage: %s [options]\n"
	       "  --frames N       stop after N presented frames (default 60, 0 = no limit)\n"
	       "  --timeout-ms N   stop after N milliseconds (default 2000, 0 = no limit)\n"
	       "  --title TITLE    toplevel title (default \"DTK Wayland\")\n"
	       "  --app-id ID      xdg application id (default \"org.dtk.Demo\")\n"
	       "  --width N        requested width (default 480)\n"
	       "  --height N       requested height (default 320)\n"
	       "  --socket NAME    Wayland socket name/path (default $WAYLAND_DISPLAY)\n",
	       prog);
}

static int parse_uint(const char *s, long min, long max, long *out)
{
	char *end = NULL;
	long v;

	errno = 0;
	v = strtol(s, &end, 10);
	if (errno || !end || *end || v < min || v > max)
		return -1;
	*out = v;
	return 0;
}

int main(int argc, char **argv)
{
	static const struct option long_opts[] = {
		{ "frames", required_argument, NULL, 'f' },
		{ "timeout-ms", required_argument, NULL, 't' },
		{ "title", required_argument, NULL, 'T' },
		{ "app-id", required_argument, NULL, 'a' },
		{ "width", required_argument, NULL, 'W' },
		{ "height", required_argument, NULL, 'H' },
		{ "socket", required_argument, NULL, 's' },
		{ "help", no_argument, NULL, 'h' },
		{ NULL, 0, NULL, 0 },
	};
	DemoState st;
	DtwSurfaceConfig cfg;
	DtwCallbacks cbs;
	long frames = 60, timeout_ms = 2000, width = 480, height = 320;
	const char *title = "DTK Wayland";
	const char *app_id = "org.dtk.Demo";
	const char *socket_name = NULL;
	char errbuf[256];
	uint64_t start, deadline;
	int opt;

	memset(&st, 0, sizeof(st));
	while ((opt = getopt_long(argc, argv, "f:t:T:a:W:H:s:h", long_opts, NULL)) != -1) {
		switch (opt) {
		case 'f':
			if (parse_uint(optarg, 0, 1000000, &frames) < 0)
				goto bad_arg;
			break;
		case 't':
			if (parse_uint(optarg, 0, 86400000, &timeout_ms) < 0)
				goto bad_arg;
			break;
		case 'T':
			title = optarg;
			break;
		case 'a':
			app_id = optarg;
			break;
		case 'W':
			if (parse_uint(optarg, 1, 16384, &width) < 0)
				goto bad_arg;
			break;
		case 'H':
			if (parse_uint(optarg, 1, 16384, &height) < 0)
				goto bad_arg;
			break;
		case 's':
			socket_name = optarg;
			break;
		case 'h':
			usage(argv[0]);
			return 0;
		default:
			usage(argv[0]);
			return 2;
		}
	}

	st.display = dtw_display_connect(socket_name, errbuf, sizeof(errbuf));
	if (!st.display) {
		fprintf(stderr, "dtk-wayland-demo: cannot connect: %s\n", errbuf);
		return 1;
	}
	printf("connected: socket=%s seat=%s outputs=%zu\n",
	       dtw_display_get_socket_name(st.display),
	       dtw_display_get_seat_name(st.display) ?
	       dtw_display_get_seat_name(st.display) : "none",
	       dtw_display_get_output_count(st.display));
	fflush(stdout);

	memset(&cbs, 0, sizeof(cbs));
	cbs.surface_configure = on_configure;
	cbs.surface_close = on_close;
	cbs.surface_frame = on_frame;
	cbs.surface_buffer_release = on_buffer_release;
	cbs.pointer_enter = on_pointer_enter;
	cbs.pointer_leave = on_pointer_leave;
	cbs.pointer_motion = on_pointer_motion;
	cbs.pointer_button = on_pointer_button;
	cbs.pointer_axis = on_pointer_axis;
	cbs.pointer_frame = on_pointer_frame;
	cbs.keyboard_key = on_key;
	cbs.keyboard_modifiers = on_keyboard_modifiers;
	cbs.touch_down = on_touch_down;
	dtw_display_set_callbacks(st.display, &cbs, &st);

	memset(&cfg, 0, sizeof(cfg));
	cfg.title = title;
	cfg.app_id = app_id;
	cfg.width = (uint32_t)width;
	cfg.height = (uint32_t)height;
	cfg.alpha = false;
	st.surface = dtw_surface_new(st.display, &cfg, errbuf, sizeof(errbuf));
	if (!st.surface) {
		fprintf(stderr, "dtk-wayland-demo: cannot create surface: %s\n", errbuf);
		dtw_display_disconnect(st.display);
		return 1;
	}

	start = now_ms();
	deadline = timeout_ms > 0 ? start + (uint64_t)timeout_ms : 0;
	{
		bool limit_reached = false;
		uint64_t graceful_deadline = 0;

		while (!st.closed) {
			uint64_t now = now_ms();
			int timeout = 50;
			bool want_out = false;
			int pr, nready;
			struct pollfd pfd;

			if (deadline && now >= deadline)
				break;
			if (!limit_reached && frames > 0 &&
			    st.frames_presented >= frames) {
				/* Give the compositor a moment to deliver the final
				 * frame callback / buffer release before teardown. */
				limit_reached = true;
				graceful_deadline = now + 150;
			}
			if (limit_reached &&
			    (st.frame_callbacks >= st.frames_presented ||
			     now >= graceful_deadline))
				break;

			if (!limit_reached && st.configured && st.needs_paint) {
				DtwDrawable *drawable = dtw_surface_begin_paint(st.surface);

				if (drawable) {
					DtwRect damage;

					paint_drawable(drawable, (uint32_t)st.frames_presented);
					damage.x = 0;
					damage.y = 0;
					damage.width = (int32_t)drawable->width;
					damage.height = (int32_t)drawable->height;
					if (dtw_surface_present(st.surface, &damage, 1) < 0) {
						fprintf(stderr, "dtk-wayland-demo: present failed: %s\n",
							strerror(errno));
						goto fail;
					}
					st.frames_presented++;
				}
				st.needs_paint = false;
			}
			if (deadline) {
				uint64_t left = deadline > now_ms() ? deadline - now_ms() : 0;
				if (left < (uint64_t)timeout)
					timeout = (int)left;
			}
			if (limit_reached && graceful_deadline > now_ms()) {
				uint64_t left = graceful_deadline - now_ms();
				if (left < (uint64_t)timeout)
					timeout = (int)left;
			}
			if (timeout < 0)
				timeout = 0;

		if (dtw_display_flush(st.display) < 0) {
			if (errno != EAGAIN) {
				fprintf(stderr, "dtk-wayland-demo: flush failed: %s\n",
					dtw_display_get_error_message(st.display));
				goto fail;
			}
			want_out = true;
		}
		pr = dtw_display_prepare_read(st.display);
		if (pr < 0) {
			fprintf(stderr, "dtk-wayland-demo: prepare_read failed: %s\n",
				dtw_display_get_error_message(st.display));
			goto fail;
		}
		if (pr == 1) {
			if (dtw_display_dispatch_pending(st.display) < 0) {
				fprintf(stderr, "dtk-wayland-demo: dispatch failed: %s\n",
					dtw_display_get_error_message(st.display));
				goto fail;
			}
			continue;
		}
		pfd.fd = dtw_display_get_fd(st.display);
		pfd.events = POLLIN | (want_out ? POLLOUT : 0);
		pfd.revents = 0;
		nready = poll(&pfd, 1, timeout);
		if (nready < 0) {
			dtw_display_cancel_read(st.display);
			if (errno == EINTR)
				continue;
			fprintf(stderr, "dtk-wayland-demo: poll failed: %s\n", strerror(errno));
			goto fail;
		}
		if (nready == 0) {
			dtw_display_cancel_read(st.display);
			continue;
		}
		if (pfd.revents & POLLIN) {
			if (dtw_display_read_events(st.display) < 0) {
				fprintf(stderr, "dtk-wayland-demo: read failed: %s\n",
					dtw_display_get_error_message(st.display));
				goto fail;
			}
			if (dtw_display_dispatch_pending(st.display) < 0) {
				fprintf(stderr, "dtk-wayland-demo: dispatch failed: %s\n",
					dtw_display_get_error_message(st.display));
				goto fail;
			}
		} else {
			dtw_display_cancel_read(st.display);
		}
		if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
			fprintf(stderr, "dtk-wayland-demo: Wayland connection closed\n");
			goto fail;
		}
		}
	}

	printf("demo: presented=%d frame_callbacks=%d buffer_releases=%d configures=%d pointer_events=%d key_events=%d size=%ux%u\n",
	       st.frames_presented, st.frame_callbacks, st.buffer_releases, st.configures,
	       st.pointer_events, st.key_events, st.width, st.height);
	fflush(stdout);

	dtw_surface_destroy(st.surface);
	st.surface = NULL;
	(void)dtw_display_roundtrip(st.display);
	dtw_display_disconnect(st.display);
	return 0;

fail:
	if (st.surface)
		dtw_surface_destroy(st.surface);
	dtw_display_disconnect(st.display);
	return 1;

bad_arg:
	fprintf(stderr, "dtk-wayland-demo: invalid value for option\n");
	return 2;
}
