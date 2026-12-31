/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Fake-compositor protocol tests for the DTK Wayland transport:
 * XKB keymap/key/modifiers, pointer axis/value120, data_offer/selection and
 * receive fd transfer, data-source send callback, cursor set_cursor and
 * output global_remove hotplug.  No compositor required.
 */
#include "dtk-wayland.h"
#include "dtw-wire.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		exit(1); \
	} \
} while (0)

#define SERVER_OFFER_ID 0xff000001u

static int64_t now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void flush_conn(DtwConnection *conn, int fd)
{
	while (dtw_connection_flush(conn) == 1) {
		struct pollfd pfd = { .fd = fd, .events = POLLOUT };

		if (poll(&pfd, 1, 500) <= 0)
			break;
	}
}

static bool send_buf(DtwConnection *conn, int fd, DtwWireBuf *buf)
{
	if (dtw_connection_queue(conn, buf) < 0) {
		dtw_wire_buf_destroy(buf);
		return false;
	}
	flush_conn(conn, fd);
	dtw_wire_buf_destroy(buf);
	return true;
}

#define BEGIN(out, obj, op) do { \
	dtw_wire_buf_init(&(out)); \
	if (dtw_wire_begin(&(out), (obj), (op)) < 0) \
		return 1; \
} while (0)
#define END(out) do { \
	if (dtw_wire_end(&(out)) < 0) \
		return 1; \
} while (0)

static int server_run(int fd, int sigfd, const char *keymap, size_t keymap_len)
{
	char err[160];
	DtwConnection *conn = dtw_connection_new_from_fd(fd, err, sizeof(err));
	uint32_t registry_id = 0, compositor_id = 0, shm_id = 0, wm_base_id = 0;
	uint32_t seat_id = 0, subcompositor_id = 0, deco_id = 0, viewporter_id = 0;
	uint32_t frac_id = 0, data_mgr_id = 0, output_id = 0, pointer_id = 0;
	uint32_t keyboard_id = 0, data_device_id = 0, source_id = 0;
	uint32_t surface_id = 0;
	bool script_sent = false;
	bool cursor_received = false;
	uint32_t cursor_serial = 0;
	int32_t cursor_hx = -1, cursor_hy = -1;
	int source_pipe_r = -1;
	char source_data[64] = { 0 };
	size_t source_data_len = 0;
	bool source_selection_sent = false;
	int rc = 0;

	if (!conn)
		return 10;

	while (rc == 0) {
		struct pollfd pfds[2] = {
			{ .fd = fd, .events = POLLIN },
			{ .fd = sigfd, .events = POLLIN },
		};
		int pr = poll(pfds, 2, 5000);

		if (pr < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (pr == 0) {
			fprintf(stderr, "fake-server: timeout\n");
			rc = 11;
			break;
		}
		if (pfds[1].revents & POLLIN) {
			char c;

			ssize_t sres = read(sigfd, &c, 1);
			(void)sres;
			if (!script_sent) {
				script_sent = true;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
				if (keymap && keymap_len > 0 && keyboard_id && shm_id) {
					char path[] = "/tmp/dtk-keymap-XXXXXX";
					int kfd = mkstemp(path);
					DtwWireBuf out;

					if (kfd < 0)
						return 12;
					unlink(path);
					if (write(kfd, keymap, keymap_len) != (ssize_t)keymap_len)
						return 13;
					lseek(kfd, 0, SEEK_SET);
					BEGIN(out, keyboard_id, 0); /* keymap */
					dtw_wire_put_uint32(&out, 1);
					dtw_wire_put_uint32(&out, (uint32_t)keymap_len);
					if (dtw_wire_put_fd(&out, kfd) < 0)
						return 14;
					END(out);
					if (!send_buf(conn, fd, &out))
						return 15;
					close(kfd);
				}
#endif
				if (keyboard_id) {
					DtwWireBuf out;
					uint32_t key_a = KEY_A;
					uint32_t key_b = KEY_B;

					BEGIN(out, keyboard_id, 1); /* enter */
					dtw_wire_put_uint32(&out, 1);
					dtw_wire_put_uint32(&out, 0);
					dtw_wire_put_array(&out, NULL, 0);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 16;

					BEGIN(out, keyboard_id, 4); /* modifiers shift */
					dtw_wire_put_uint32(&out, 2);
					dtw_wire_put_uint32(&out, DTW_MOD_SHIFT);
					dtw_wire_put_uint32(&out, 0);
					dtw_wire_put_uint32(&out, 0);
					dtw_wire_put_uint32(&out, 0);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 17;

					BEGIN(out, keyboard_id, 3); /* key press A */
					dtw_wire_put_uint32(&out, 3);
					dtw_wire_put_uint32(&out, 10);
					dtw_wire_put_uint32(&out, key_a);
					dtw_wire_put_uint32(&out, DTW_KEY_STATE_PRESSED);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 18;

					BEGIN(out, keyboard_id, 3); /* key release A */
					dtw_wire_put_uint32(&out, 4);
					dtw_wire_put_uint32(&out, 11);
					dtw_wire_put_uint32(&out, key_a);
					dtw_wire_put_uint32(&out, DTW_KEY_STATE_RELEASED);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 19;

					BEGIN(out, keyboard_id, 4); /* modifiers caps */
					dtw_wire_put_uint32(&out, 5);
					dtw_wire_put_uint32(&out, 0);
					dtw_wire_put_uint32(&out, 0);
					dtw_wire_put_uint32(&out, DTW_MOD_CAPS);
					dtw_wire_put_uint32(&out, 0);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 20;

					BEGIN(out, keyboard_id, 3); /* key press B */
					dtw_wire_put_uint32(&out, 6);
					dtw_wire_put_uint32(&out, 12);
					dtw_wire_put_uint32(&out, key_b);
					dtw_wire_put_uint32(&out, DTW_KEY_STATE_PRESSED);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 21;

					BEGIN(out, keyboard_id, 5); /* repeat_info */
					dtw_wire_put_int32(&out, 25);
					dtw_wire_put_int32(&out, 400);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 22;
				}
				if (pointer_id) {
					DtwWireBuf out;

					BEGIN(out, pointer_id, 0); /* enter */
					dtw_wire_put_uint32(&out, 100);
					dtw_wire_put_uint32(&out, 0);
					dtw_wire_put_int32(&out, 256);
					dtw_wire_put_int32(&out, 512);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 23;

					BEGIN(out, pointer_id, 4); /* axis vertical 1.0 */
					dtw_wire_put_uint32(&out, 20);
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_VERTICAL_SCROLL);
					dtw_wire_put_int32(&out, 256);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 24;

					BEGIN(out, pointer_id, 8); /* axis_discrete */
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_VERTICAL_SCROLL);
					dtw_wire_put_int32(&out, 2);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 25;

					BEGIN(out, pointer_id, 9); /* axis_value120 */
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_VERTICAL_SCROLL);
					dtw_wire_put_int32(&out, 240);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 26;

					BEGIN(out, pointer_id, 6); /* axis_source wheel */
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_SOURCE_WHEEL);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 27;

					BEGIN(out, pointer_id, 5); /* frame */
					END(out);
					if (!send_buf(conn, fd, &out))
						return 28;

					BEGIN(out, pointer_id, 4); /* horizontal */
					dtw_wire_put_uint32(&out, 30);
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_HORIZONTAL_SCROLL);
					dtw_wire_put_int32(&out, -128);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 29;

					BEGIN(out, pointer_id, 9);
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_HORIZONTAL_SCROLL);
					dtw_wire_put_int32(&out, -60);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 30;

					BEGIN(out, pointer_id, 6); /* finger */
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_SOURCE_FINGER);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 31;

					BEGIN(out, pointer_id, 7); /* axis_stop horizontal */
					dtw_wire_put_uint32(&out, 31);
					dtw_wire_put_uint32(&out, DTW_POINTER_AXIS_HORIZONTAL_SCROLL);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 32;

					BEGIN(out, pointer_id, 5);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 33;
				}
				if (data_device_id) {
					DtwWireBuf out;

					BEGIN(out, data_device_id, 0); /* data_offer new id */
					dtw_wire_put_uint32(&out, SERVER_OFFER_ID);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 34;

					BEGIN(out, SERVER_OFFER_ID, 0); /* offer mime */
					dtw_wire_put_string(&out, "text/plain;utf8");
					END(out);
					if (!send_buf(conn, fd, &out))
						return 35;

					BEGIN(out, SERVER_OFFER_ID, 0);
					dtw_wire_put_string(&out, "text/uri-list");
					END(out);
					if (!send_buf(conn, fd, &out))
						return 36;

					BEGIN(out, data_device_id, 5); /* selection */
					dtw_wire_put_uint32(&out, SERVER_OFFER_ID);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 37;
				}
				if (registry_id && output_id) {
					DtwWireBuf out;

					BEGIN(out, registry_id, 1); /* global_remove */
					dtw_wire_put_uint32(&out, 10);
					END(out);
					if (!send_buf(conn, fd, &out))
						return 38;
				}
			}
		}
		if (pfds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
			int rr = dtw_connection_read(conn);

			if (rr < 0) {
				if (dtw_connection_has_event(conn)) {
					/* dispatch queued events below */
				} else {
					break; /* client disconnected */
				}
			}
		}
		for (;;) {
			DtwEvent ev;
			DtwWireReader r;

			if (dtw_connection_poll_event(conn, &ev) != 1)
				break;
			dtw_reader_init(&r, ev.args, ev.nwords);
			if (ev.object_id == 1 && ev.opcode == 0) {
				/* wl_display.sync */
				uint32_t cb = dtw_reader_uint(&r);
				DtwWireBuf out;

				BEGIN(out, cb, 0);
				dtw_wire_put_uint32(&out, 0);
				END(out);
				if (!send_buf(conn, fd, &out))
					rc = 16;
			} else if (ev.object_id == 1 && ev.opcode == 1) {
				registry_id = dtw_reader_uint(&r);
				static const struct {
					uint32_t name;
					const char *iface;
					uint32_t version;
				} globals[] = {
					{ 1, "wl_compositor", 4 },
					{ 2, "wl_shm", 2 },
					{ 3, "xdg_wm_base", 3 },
					{ 4, "wl_seat", 8 },
					{ 5, "wl_subcompositor", 1 },
					{ 6, "zxdg_decoration_manager_v1", 1 },
					{ 7, "wp_viewporter", 1 },
					{ 8, "wp_fractional_scale_manager_v1", 1 },
					{ 9, "wl_data_device_manager", 3 },
					{ 10, "wl_output", 3 },
				};

				for (size_t i = 0; i < sizeof(globals) / sizeof(globals[0]); i++) {
					DtwWireBuf out;

					BEGIN(out, registry_id, 0);
					dtw_wire_put_uint32(&out, globals[i].name);
					dtw_wire_put_string(&out, globals[i].iface);
					dtw_wire_put_uint32(&out, globals[i].version);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == registry_id && ev.opcode == 0) {
				uint32_t name = dtw_reader_uint(&r);
				const char *iface = dtw_reader_string(&r);
				uint32_t version = dtw_reader_uint(&r);
				uint32_t new_id = dtw_reader_uint(&r);
				DtwWireBuf out;

				(void)name;
				(void)version;
				if (!iface) {
					dtw_event_destroy(&ev);
					continue;
				}
				if (strcmp(iface, "wl_compositor") == 0)
					compositor_id = new_id;
				else if (strcmp(iface, "wl_shm") == 0) {
					shm_id = new_id;
					dtw_wire_buf_init(&out);
					dtw_wire_begin(&out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_XRGB8888);
					dtw_wire_end(&out);
					dtw_wire_begin(&out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_ARGB8888);
					dtw_wire_end(&out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
				} else if (strcmp(iface, "xdg_wm_base") == 0)
					wm_base_id = new_id;
				else if (strcmp(iface, "wl_seat") == 0) {
					seat_id = new_id;
					BEGIN(out, seat_id, 0); /* capabilities */
					dtw_wire_put_uint32(&out,
							    DTW_SEAT_CAPABILITY_POINTER |
							    DTW_SEAT_CAPABILITY_KEYBOARD);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, seat_id, 1); /* name */
					dtw_wire_put_string(&out, "seat0");
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
				} else if (strcmp(iface, "wl_subcompositor") == 0)
					subcompositor_id = new_id;
				else if (strcmp(iface, "zxdg_decoration_manager_v1") == 0)
					deco_id = new_id;
				else if (strcmp(iface, "wp_viewporter") == 0)
					viewporter_id = new_id;
				else if (strcmp(iface, "wp_fractional_scale_manager_v1") == 0)
					frac_id = new_id;
				else if (strcmp(iface, "wl_data_device_manager") == 0)
					data_mgr_id = new_id;
				else if (strcmp(iface, "wl_output") == 0) {
					output_id = new_id;
					(void)compositor_id;
					(void)wm_base_id;
					(void)subcompositor_id;
					(void)deco_id;
					(void)viewporter_id;
					(void)frac_id;
					(void)data_mgr_id;
					BEGIN(out, output_id, 0); /* geometry */
					dtw_wire_put_int32(&out, 0);
					dtw_wire_put_int32(&out, 0);
					dtw_wire_put_int32(&out, 300);
					dtw_wire_put_int32(&out, 200);
					dtw_wire_put_int32(&out, 0);
					dtw_wire_put_string(&out, "DTK");
					dtw_wire_put_string(&out, "FakeOutput");
					dtw_wire_put_int32(&out, 0);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, output_id, 1); /* mode */
					dtw_wire_put_uint32(&out, 1);
					dtw_wire_put_int32(&out, 1280);
					dtw_wire_put_int32(&out, 720);
					dtw_wire_put_int32(&out, 60000);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, output_id, 3); /* scale */
					dtw_wire_put_int32(&out, 2);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, output_id, 2); /* done */
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == compositor_id && ev.opcode == 0) {
				surface_id = dtw_reader_uint(&r);
			} else if (ev.object_id == seat_id && ev.opcode == 0) {
				pointer_id = dtw_reader_uint(&r);
				(void)surface_id;
			} else if (ev.object_id == seat_id && ev.opcode == 1) {
				keyboard_id = dtw_reader_uint(&r);
			} else if (ev.object_id == data_mgr_id && ev.opcode == 1) {
				data_device_id = dtw_reader_uint(&r);
			} else if (ev.object_id == data_mgr_id && ev.opcode == 0) {
				source_id = dtw_reader_uint(&r);
			} else if (ev.object_id == source_id && ev.opcode == 0) {
				/* data_source.offer */
			} else if (ev.object_id == data_device_id && ev.opcode == 1) {
				uint32_t sel = dtw_reader_uint(&r);
				uint32_t serial = dtw_reader_uint(&r);

				(void)serial;
				if (sel && source_id && !source_selection_sent &&
				    source_pipe_r < 0) {
					int p[2];

					if (pipe(p) == 0) {
						DtwWireBuf out;

						fcntl(p[0], F_SETFL, O_NONBLOCK);
						source_pipe_r = p[0];
						BEGIN(out, source_id, 1); /* send */
						dtw_wire_put_string(&out, "text/plain;utf8");
						if (dtw_wire_put_fd(&out, p[1]) < 0)
							return 40;
						END(out);
						if (!send_buf(conn, fd, &out))
							return 41;
						close(p[1]);
						source_selection_sent = true;
					}
				}
			} else if (ev.object_id == pointer_id && ev.opcode == 0) {
				uint32_t serial = dtw_reader_uint(&r);
				uint32_t surface = dtw_reader_uint(&r);
				int32_t hx = dtw_reader_int(&r);
				int32_t hy = dtw_reader_int(&r);

				if (serial == 100 && surface != 0) {
					cursor_received = true;
					cursor_serial = serial;
					cursor_hx = hx;
					cursor_hy = hy;
				}
			} else if (ev.object_id == shm_id && ev.opcode == 0) {
				/* wl_shm.create_pool carries an fd. */
				int cfd = dtw_connection_pop_fd(conn);

				if (cfd >= 0)
					close(cfd);
			} else if (ev.object_id == SERVER_OFFER_ID && ev.opcode == 1) {
				/* data_offer.receive(mime, fd) */
				int cfd = dtw_connection_pop_fd(conn);

				if (cfd >= 0) {
					const char *payload = "clipboard-from-server";
					size_t len = strlen(payload);

					ssize_t wres = write(cfd, payload, len);
					(void)wres;
					close(cfd);
				}
			}
			dtw_event_destroy(&ev);
		}
		if (source_pipe_r >= 0 && source_data_len < sizeof(source_data) - 1) {
			ssize_t n = read(source_pipe_r, source_data + source_data_len,
					 sizeof(source_data) - 1 - source_data_len);

			if (n > 0)
				source_data_len += (size_t)n;
			else if (n == 0) {
				close(source_pipe_r);
				source_pipe_r = -1;
			}
		}
	}
out:
	if (source_pipe_r >= 0) {
		for (int i = 0; i < 100 && source_data_len == 0; i++) {
			struct pollfd pfd = { .fd = source_pipe_r, .events = POLLIN };
			ssize_t n;

			if (poll(&pfd, 1, 10) <= 0)
				continue;
			n = read(source_pipe_r, source_data + source_data_len,
				 sizeof(source_data) - 1 - source_data_len);
			if (n <= 0)
				break;
			source_data_len += (size_t)n;
		}
		close(source_pipe_r);
	}
	if (rc == 0) {
		if (!cursor_received || cursor_serial != 100 || cursor_hx != 3 ||
		    cursor_hy != 4) {
			fprintf(stderr, "fake-server: cursor missing/bad (%d %u %d %d)\n",
				cursor_received, cursor_serial, cursor_hx, cursor_hy);
			rc = 50;
		} else if (strncmp(source_data, "hello", 5) != 0) {
			fprintf(stderr, "fake-server: data source send '%s'\n", source_data);
			rc = 51;
		}
	}
	dtw_connection_destroy(conn);
	return rc;
}

/* --- client side -------------------------------------------------- */

typedef struct {
	DtwDisplay *display;
	int keymap_count;
	uint32_t keymap_format;
	uint32_t keymap_size;
	int key_count;
	uint32_t key_keysym[4];
	uint32_t key_utf8[4];
	uint32_t key_state[4];
	uint32_t key_led[4];
	int axis_count;
	int axis_discrete_count;
	int axis_value120_count;
	int axis_source_count;
	int axis_stop_count;
	int frame_count;
	int offer_count;
	uint32_t offer_id;
	int offer_mime_count;
	int selection_count;
	uint32_t selection_id;
	int output_removed;
	int source_send_count;
} ClientState;

static void cb_keymap(void *ud, uint32_t format, int fd, uint32_t size)
{
	ClientState *st = ud;

	(void)fd;
	st->keymap_count++;
	st->keymap_format = format;
	st->keymap_size = size;
}

static void cb_key(void *ud, DtwSurface *surface, uint32_t serial, uint32_t time_ms,
		   uint32_t keycode, uint32_t state)
{
	ClientState *st = ud;

	(void)surface;
	(void)serial;
	(void)time_ms;
	(void)keycode;
	if (st->key_count < 4) {
		st->key_keysym[st->key_count] = dtw_display_get_last_key_keysym(st->display);
		st->key_utf8[st->key_count] = dtw_display_get_last_key_utf8(st->display);
		st->key_state[st->key_count] = state;
		st->key_led[st->key_count] = dtw_display_get_led_state(st->display);
	}
	st->key_count++;
}

static void cb_axis(void *ud, DtwSurface *surface, uint32_t time_ms, uint32_t axis,
		    double value)
{
	(void)surface;
	(void)time_ms;
	(void)axis;
	(void)value;
	((ClientState *)ud)->axis_count++;
}

static void cb_axis_discrete(void *ud, DtwSurface *surface, uint32_t axis, int32_t discrete)
{
	(void)surface;
	(void)axis;
	(void)discrete;
	((ClientState *)ud)->axis_discrete_count++;
}

static void cb_axis_value120(void *ud, DtwSurface *surface, uint32_t axis, int32_t v)
{
	(void)surface;
	(void)axis;
	(void)v;
	((ClientState *)ud)->axis_value120_count++;
}

static void cb_axis_source(void *ud, DtwSurface *surface, uint32_t source)
{
	(void)surface;
	(void)source;
	((ClientState *)ud)->axis_source_count++;
}

static void cb_axis_stop(void *ud, DtwSurface *surface, uint32_t time_ms, uint32_t axis)
{
	(void)surface;
	(void)time_ms;
	(void)axis;
	((ClientState *)ud)->axis_stop_count++;
}

static void cb_frame(void *ud, DtwSurface *surface)
{
	(void)surface;
	((ClientState *)ud)->frame_count++;
}

static void cb_offer(void *ud, uint32_t offer_id)
{
	ClientState *st = ud;

	st->offer_count++;
	st->offer_id = offer_id;
}

static void cb_offer_mime(void *ud, uint32_t offer_id, const char *mime)
{
	(void)offer_id;
	(void)mime;
	((ClientState *)ud)->offer_mime_count++;
}

static void cb_selection(void *ud, uint32_t offer_id)
{
	ClientState *st = ud;

	st->selection_count++;
	st->selection_id = offer_id;
}

static void cb_output_removed(void *ud, DtwOutput *output)
{
	(void)output;
	((ClientState *)ud)->output_removed++;
}

static void cb_source_send(void *ud, uint32_t source_id, const char *mime, int fd)
{
	ClientState *st = ud;
	const char *payload = "hello";

	(void)source_id;
	(void)mime;
	if (write(fd, payload, 5) == 5)
		st->source_send_count++;
}

static int pump_display(DtwDisplay *display, int timeout_ms)
{
	struct pollfd pfd;
	int pr, wr;

	wr = dtw_display_flush(display);
	if (wr < 0 && errno != EAGAIN)
		return -1;
	pr = dtw_display_prepare_read(display);
	if (pr < 0)
		return -1;
	if (pr == 1)
		return dtw_display_dispatch_pending(display) < 0 ? -1 : 1;
	pfd.fd = dtw_display_get_fd(display);
	pfd.events = POLLIN | (wr < 0 ? POLLOUT : 0);
	pfd.revents = 0;
	pr = poll(&pfd, 1, timeout_ms);
	if (pr < 0) {
		dtw_display_cancel_read(display);
		return errno == EINTR ? 1 : -1;
	}
	if (pr == 0) {
		dtw_display_cancel_read(display);
		return 0;
	}
	if (pfd.revents & POLLIN) {
		if (dtw_display_read_events(display) < 0)
			return -1;
		return dtw_display_dispatch_pending(display) < 0 ? -1 : 1;
	}
	dtw_display_cancel_read(display);
	return (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) ? -1 : 1;
}

int main(void)
{
	int sv[2], sigp[2];
	pid_t pid;
	char errbuf[320] = "";
	char fdstr[32];
	DtwDisplay *display;
	ClientState st;
	DtwKeymap *km = NULL;
	char *keymap_str = NULL;
	size_t keymap_len = 0;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	CHECK(pipe(sigp) == 0);
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	km = dtw_keymap_new_default(NULL);
	keymap_str = dtw_keymap_get_as_string(km);
	if (keymap_str)
		keymap_len = strlen(keymap_str);
#endif
	pid = fork();
	CHECK(pid >= 0);
	if (pid == 0) {
		int status;

		close(sv[0]);
		close(sigp[1]);
		status = server_run(sv[1], sigp[0], keymap_str, keymap_len);
		close(sv[1]);
		_exit(status);
	}
	close(sv[1]);
	close(sigp[0]);
	if (km)
		dtw_keymap_unref(km);
	free(keymap_str);

	snprintf(fdstr, sizeof(fdstr), "%d", sv[0]);
	CHECK(setenv("WAYLAND_SOCKET", fdstr, 1) == 0);
	memset(&st, 0, sizeof(st));
	display = dtw_display_connect(NULL, errbuf, sizeof(errbuf));
	CHECK(display != NULL);
	st.display = display;
	CHECK(dtw_display_get_output_count(display) == 1);
	DtwOutput *out = dtw_display_get_output(display, 0);

	CHECK(out != NULL);
	CHECK(dtw_output_get_width(out) == 1280 && dtw_output_get_height(out) == 720);
	CHECK(dtw_output_get_scale(out) == 2);
	CHECK(dtw_output_get_x(out) == 0 && dtw_output_get_y(out) == 0);
	CHECK(dtw_output_get_model(out) != NULL);
	CHECK(strcmp(dtw_output_get_model(out), "FakeOutput") == 0);
	CHECK(dtw_display_has_data_device(display));
	CHECK(dtw_display_has_viewporter(display));
	CHECK(dtw_display_has_fractional_scale(display));
	CHECK(dtw_surface_has_decoration_manager(display));

	DtwCallbacks cbs;

	memset(&cbs, 0, sizeof(cbs));
	cbs.keyboard_keymap = cb_keymap;
	cbs.keyboard_key = cb_key;
	cbs.pointer_axis = cb_axis;
	cbs.pointer_axis_discrete = cb_axis_discrete;
	cbs.pointer_axis_value120 = cb_axis_value120;
	cbs.pointer_axis_source = cb_axis_source;
	cbs.pointer_axis_stop = cb_axis_stop;
	cbs.pointer_frame = cb_frame;
	cbs.data_offer = cb_offer;
	cbs.data_offer_mime = cb_offer_mime;
	cbs.data_selection = cb_selection;
	cbs.output_removed = cb_output_removed;
	cbs.data_source_send = cb_source_send;
	dtw_display_set_callbacks(display, &cbs, &st);
	/* Flush queued get_pointer/get_keyboard/get_data_device requests. */
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(write(sigp[1], "x", 1) == 1);
	close(sigp[1]);

	int64_t deadline = now_ms() + 3000;

	while ((st.key_count < 3 || st.frame_count < 2 || st.selection_count < 1 ||
		st.output_removed < 1) && now_ms() < deadline) {
		if (pump_display(display, 50) < 0)
			break;
	}
	CHECK(st.key_count == 3);
	CHECK(st.key_state[0] == DTW_KEY_STATE_PRESSED);
	CHECK(st.key_state[1] == DTW_KEY_STATE_RELEASED);
	CHECK(st.key_state[2] == DTW_KEY_STATE_PRESSED);
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	CHECK(st.keymap_count == 1);
	CHECK(st.keymap_format == 1 && st.keymap_size > 0);
	CHECK(dtw_display_has_keymap(display));
	CHECK(dtw_keymap_has_xkb(dtw_display_get_keymap(display)));
#else
	CHECK(st.keymap_count == 0);
#endif
	CHECK(st.key_keysym[0] == 'A' && st.key_utf8[0] == 'A');
	CHECK((dtw_display_get_modifiers(display) & DTW_MOD_SHIFT) == 0);
	CHECK(st.key_keysym[2] == 'B' && st.key_utf8[2] == 'B');
	CHECK((st.key_led[2] & DTW_LED_CAPS) != 0);
	CHECK(dtw_display_get_last_key_layout(display) == 0);
	CHECK(dtw_display_get_last_key_level(display) <= 1);
	uint32_t utf8 = 0;

	CHECK(dtw_display_key_get_keysym(display, KEY_A, &utf8) == 'A');
	CHECK(dtw_display_get_depressed_modifiers(display) == 0);
	CHECK(dtw_display_get_locked_modifiers(display) == DTW_MOD_CAPS);
	CHECK(dtw_display_get_last_serial(display) != 0);

	CHECK(st.axis_count == 2);
	CHECK(st.axis_discrete_count == 1);
	CHECK(st.axis_value120_count == 2);
	CHECK(st.axis_source_count == 2);
	CHECK(st.axis_stop_count == 1);
	CHECK(st.frame_count >= 2);

	CHECK(st.offer_count == 1 && st.offer_id == SERVER_OFFER_ID);
	CHECK(st.offer_mime_count == 2);
	CHECK(dtw_data_offer_get_mime_count(display, SERVER_OFFER_ID) == 2);
	CHECK(strcmp(dtw_data_offer_get_mime(display, SERVER_OFFER_ID, 0),
		     "text/plain;utf8") == 0);
	CHECK(strcmp(dtw_data_offer_get_mime(display, SERVER_OFFER_ID, 1),
		     "text/uri-list") == 0);
	CHECK(st.selection_count == 1 && st.selection_id == SERVER_OFFER_ID);
	CHECK(st.output_removed == 1);
	CHECK(dtw_display_get_output_count(display) == 0);

	/* data_offer.receive passes an fd and receives clipboard bytes. */
	int pfd[2];

	CHECK(pipe(pfd) == 0);
	CHECK(dtw_data_offer_receive(display, SERVER_OFFER_ID, "text/plain;utf8", pfd[1]) == 0);
	close(pfd[1]);
	CHECK(dtw_display_roundtrip(display) == 0);
	char received[64] = { 0 };
	ssize_t rn = read(pfd[0], received, sizeof(received) - 1);

	CHECK(rn == (ssize_t)strlen("clipboard-from-server"));
	CHECK(strcmp(received, "clipboard-from-server") == 0);
	close(pfd[0]);
	dtw_data_offer_destroy(display, SERVER_OFFER_ID);
	CHECK(dtw_data_offer_get_mime_count(display, SERVER_OFFER_ID) == 0);

	/* Cursor upload after pointer.enter triggers wl_pointer.set_cursor. */
	uint32_t pixels[16 * 16];

	for (int i = 0; i < 16 * 16; i++)
		pixels[i] = 0xffabcdefu;
	DtwCursorImage cursor = {
		.width = 16,
		.height = 16,
		.hotspot_x = 3,
		.hotspot_y = 4,
		.pixels = (const uint8_t *)pixels,
	};

	CHECK(dtw_display_set_cursor(display, &cursor));
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(dtw_display_set_cursor(display, NULL));
	CHECK(dtw_display_roundtrip(display) == 0);

	/* Owned selection data source: server sends wl_data_source.send. */
	uint32_t src = dtw_display_create_data_source(display);

	CHECK(src != 0);
	dtw_data_source_offer(display, src, "text/plain;utf8");
	dtw_data_source_set_actions(display, src, DTW_DND_ACTION_COPY);
	CHECK(dtw_display_set_selection(display, src, 42) == 0);
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(st.source_send_count == 1);
	CHECK(dtw_display_roundtrip(display) == 0);
	dtw_data_source_destroy(display, src);

	dtw_display_disconnect(display);
	int status = 0;

	CHECK(waitpid(pid, &status, 0) == pid);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		fprintf(stderr, "fake-server exit status 0x%x\n", status);
		return 1;
	}
	printf("test-wayland-protocol: all checks passed\n");
	return 0;
}
