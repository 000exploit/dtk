/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Fake-compositor protocol tests for xdg_toplevel.move/resize in the DTK
 * Wayland transport.  Verifies the wire object/opcode/seat/serial/edge
 * fields and the graceful no-seat/no-serial/invalid-edge behavior of the
 * public dtw_surface_move()/dtw_surface_resize() API.
 */
#include "dtk-wayland.h"
#include "dtw-wire.h"

#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		exit(1); \
	} \
} while (0)

#define XDG_TOPLEVEL_DESTROY 0
#define XDG_TOPLEVEL_SET_TITLE 2
#define XDG_TOPLEVEL_SET_APP_ID 3
#define XDG_TOPLEVEL_MOVE 5
#define XDG_TOPLEVEL_RESIZE 6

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

static int server_run(int fd, bool advertise_seat)
{
	char err[160];
	DtwConnection *conn = dtw_connection_new_from_fd(fd, err, sizeof(err));
	uint32_t registry_id = 0, compositor_id = 0, shm_id = 0, wm_base_id = 0;
	uint32_t seat_id = 0, surface_id = 0, xdg_surface_id = 0, toplevel_id = 0;
	int moves = 0, resizes = 0;
	uint32_t move_seat = 0, move_serial = 0;
	uint32_t resize_serials[8] = { 0 };
	uint32_t resize_edges[8] = { 0 };
	uint32_t resize_seat = 0;
	int rc = 0;

	if (!conn)
		return 10;

	while (rc == 0) {
		struct pollfd pfd = { .fd = fd, .events = POLLIN };
		int pr = poll(&pfd, 1, 5000);

		if (pr < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (pr == 0) {
			fprintf(stderr, "fake-toplevel: timeout\n");
			rc = 11;
			break;
		}
		int rr = dtw_connection_read(conn);
		if (rr < 0) {
			if (!dtw_connection_has_event(conn))
				break;
		}
		for (;;) {
			DtwEvent ev;
			DtwWireReader r;

			if (dtw_connection_poll_event(conn, &ev) != 1)
				break;
			dtw_reader_init(&r, ev.args, ev.nwords);
			if (ev.object_id == 1 && ev.opcode == 0) {
				/* wl_display.sync(new_id) */
				uint32_t cb = dtw_reader_uint(&r);
				DtwWireBuf out;

				BEGIN(out, cb, 0);
				dtw_wire_put_uint32(&out, 0);
				END(out);
				if (!send_buf(conn, fd, &out)) {
					dtw_event_destroy(&ev);
					goto out;
				}
			} else if (ev.object_id == 1 && ev.opcode == 1) {
				/* wl_display.get_registry(new_id) */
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
				};
				size_t n = advertise_seat ? 4 : 3;

				for (size_t i = 0; i < n; i++) {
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
				/* wl_registry.bind(name, interface, version, id) */
				const char *iface;
				uint32_t new_id;

				(void)dtw_reader_uint(&r);
				iface = dtw_reader_string(&r);
				(void)dtw_reader_uint(&r);
				new_id = dtw_reader_uint(&r);
				if (!iface) {
					dtw_event_destroy(&ev);
					continue;
				}
				if (strcmp(iface, "wl_compositor") == 0) {
					compositor_id = new_id;
				} else if (strcmp(iface, "wl_shm") == 0) {
					shm_id = new_id;
					DtwWireBuf out;

					BEGIN(out, shm_id, 0); /* format */
					dtw_wire_put_uint32(&out, DTW_FORMAT_XRGB8888);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
				} else if (strcmp(iface, "xdg_wm_base") == 0) {
					wm_base_id = new_id;
				} else if (strcmp(iface, "wl_seat") == 0) {
					seat_id = new_id;
					DtwWireBuf out;

					BEGIN(out, seat_id, 0); /* capabilities */
					dtw_wire_put_uint32(&out, DTW_SEAT_CAPABILITY_POINTER);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == compositor_id && ev.opcode == 0) {
				/* wl_compositor.create_surface(new_id) */
				surface_id = dtw_reader_uint(&r);
			} else if (ev.object_id == wm_base_id && ev.opcode == 2) {
				/* xdg_wm_base.get_xdg_surface(new_id, surface) */
				xdg_surface_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
			} else if (ev.object_id == xdg_surface_id && ev.opcode == 1) {
				/* xdg_surface.get_toplevel(new_id) */
				toplevel_id = dtw_reader_uint(&r);
			} else if (ev.object_id == toplevel_id && ev.opcode == XDG_TOPLEVEL_MOVE) {
				uint32_t seat = dtw_reader_uint(&r);
				uint32_t serial = dtw_reader_uint(&r);

				if (!dtw_reader_ok(&r)) {
					fprintf(stderr, "fake-toplevel: malformed move\n");
					rc = 20;
				} else if (!advertise_seat || seat != seat_id || serial == 0) {
					fprintf(stderr,
						"fake-toplevel: bad move seat=%u serial=%u\n",
						seat, serial);
					rc = 21;
				} else if (moves == 0) {
					move_seat = seat;
					move_serial = serial;
					moves++;
				} else {
					fprintf(stderr, "fake-toplevel: extra move\n");
					rc = 22;
				}
			} else if (ev.object_id == toplevel_id && ev.opcode == XDG_TOPLEVEL_RESIZE) {
				uint32_t seat = dtw_reader_uint(&r);
				uint32_t serial = dtw_reader_uint(&r);
				uint32_t edges = dtw_reader_uint(&r);

				if (!dtw_reader_ok(&r)) {
					fprintf(stderr, "fake-toplevel: malformed resize\n");
					rc = 23;
				} else if (!advertise_seat || seat != seat_id || serial == 0) {
					fprintf(stderr,
						"fake-toplevel: bad resize seat=%u serial=%u\n",
						seat, serial);
					rc = 24;
				} else if (resizes < 0 || resizes >= 8) {
					fprintf(stderr, "fake-toplevel: extra resize\n");
					rc = 25;
				} else {
					resize_seat = seat;
					resize_serials[resizes] = serial;
					resize_edges[resizes] = edges;
					resizes++;
				}
			} else if (ev.object_id == toplevel_id &&
				   ev.opcode == XDG_TOPLEVEL_DESTROY) {
				/* ignore */
			} else if (ev.object_id == toplevel_id &&
				   (ev.opcode == XDG_TOPLEVEL_SET_TITLE ||
				    ev.opcode == XDG_TOPLEVEL_SET_APP_ID)) {
				/* ignore */
			} else if (ev.object_id == wm_base_id && ev.opcode == 1) {
				/* xdg_wm_base.destroy */
			} else if (ev.object_id == 1 && ev.opcode == 0) {
				/* handled above */
			}
			dtw_event_destroy(&ev);
		}
	}
out:
	if (rc == 0) {
		if (!compositor_id || !shm_id || !wm_base_id || !surface_id ||
		    !xdg_surface_id || !toplevel_id) {
			fprintf(stderr, "fake-toplevel: missing objects\n");
			rc = 30;
		} else if (advertise_seat) {
			static const uint32_t expected[8] = {
				DTW_RESIZE_EDGE_TOP,
				DTW_RESIZE_EDGE_BOTTOM,
				DTW_RESIZE_EDGE_LEFT,
				DTW_RESIZE_EDGE_TOP_LEFT,
				DTW_RESIZE_EDGE_BOTTOM_LEFT,
				DTW_RESIZE_EDGE_RIGHT,
				DTW_RESIZE_EDGE_TOP_RIGHT,
				DTW_RESIZE_EDGE_BOTTOM_RIGHT,
			};

			if (moves != 1 || move_seat != seat_id || move_serial != 0x11111111u) {
				fprintf(stderr,
					"fake-toplevel: move mismatch count=%d seat=%u serial=0x%x\n",
					moves, move_seat, move_serial);
				rc = 31;
			} else if (resizes != 8 || resize_seat != seat_id) {
				fprintf(stderr,
					"fake-toplevel: resize count=%d seat=%u\n",
					resizes, resize_seat);
				rc = 32;
			} else {
				for (int i = 0; i < 8; i++) {
					if (resize_edges[i] != expected[i] ||
					    resize_serials[i] != (uint32_t)(0x22220000 + i)) {
						fprintf(stderr,
							"fake-toplevel: resize %d edges=%u serial=0x%x\n",
							i, resize_edges[i],
							resize_serials[i]);
						rc = 33;
						break;
					}
				}
			}
		} else if (moves != 0 || resizes != 0) {
			fprintf(stderr,
				"fake-toplevel: requests sent without seat (moves=%d resizes=%d)\n",
				moves, resizes);
			rc = 34;
		}
	}
	dtw_connection_destroy(conn);
	return rc;
}

static int run_case(bool advertise_seat)
{
	int sv[2];
	pid_t pid;
	char errbuf[320] = "";
	char fdstr[32];
	DtwDisplay *display;
	DtwSurfaceConfig cfg;
	DtwSurface *surface;
	int status = 0;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	pid = fork();
	CHECK(pid >= 0);
	if (pid == 0) {
		close(sv[0]);
		_exit(server_run(sv[1], advertise_seat));
	}
	close(sv[1]);
	snprintf(fdstr, sizeof(fdstr), "%d", sv[0]);
	CHECK(setenv("WAYLAND_SOCKET", fdstr, 1) == 0);
	display = dtw_display_connect(NULL, errbuf, sizeof(errbuf));
	if (!display) {
		fprintf(stderr, "fake-toplevel: connect failed: %s\n", errbuf);
		exit(1);
	}
	CHECK(dtw_display_has_seat(display) == advertise_seat);

	memset(&cfg, 0, sizeof(cfg));
	cfg.title = "move-resize";
	cfg.app_id = "org.dtk.Test";
	cfg.width = 200;
	cfg.height = 120;
	surface = dtw_surface_new(display, &cfg, errbuf, sizeof(errbuf));
	if (!surface) {
		fprintf(stderr, "fake-toplevel: surface_new failed: %s\n", errbuf);
		exit(1);
	}

	/* Rejected calls must not emit requests. */
	CHECK(!dtw_surface_move(NULL, 1));
	CHECK(!dtw_surface_resize(NULL, 1, DTW_RESIZE_EDGE_TOP));
	CHECK(!dtw_surface_move(surface, 0));
	CHECK(!dtw_surface_resize(surface, 0, DTW_RESIZE_EDGE_TOP));
	CHECK(!dtw_surface_resize(surface, 0x33333333u, DTW_RESIZE_EDGE_NONE));
	CHECK(!dtw_surface_resize(surface, 0x33333333u, 3));
	CHECK(!dtw_surface_resize(surface, 0x33333333u, 7));
	CHECK(!dtw_surface_resize(surface, 0x33333333u, 12));
	CHECK(!dtw_surface_resize(surface, 0x33333333u, 15));
	CHECK(!dtw_surface_resize(surface, 0x33333333u, 0xffffffffu));

	if (advertise_seat) {
		CHECK(dtw_surface_move(surface, 0x11111111u));
		static const uint32_t edges[8] = {
			DTW_RESIZE_EDGE_TOP,
			DTW_RESIZE_EDGE_BOTTOM,
			DTW_RESIZE_EDGE_LEFT,
			DTW_RESIZE_EDGE_TOP_LEFT,
			DTW_RESIZE_EDGE_BOTTOM_LEFT,
			DTW_RESIZE_EDGE_RIGHT,
			DTW_RESIZE_EDGE_TOP_RIGHT,
			DTW_RESIZE_EDGE_BOTTOM_RIGHT,
		};

		for (uint32_t i = 0; i < 8; i++)
			CHECK(dtw_surface_resize(surface, 0x22220000u + i, edges[i]));
	} else {
		CHECK(!dtw_surface_move(surface, 0x11111111u));
		CHECK(!dtw_surface_resize(surface, 0x22220000u,
					  DTW_RESIZE_EDGE_BOTTOM_RIGHT));
	}
	CHECK(dtw_display_roundtrip(display) == 0);
	dtw_surface_destroy(surface);
	CHECK(dtw_display_roundtrip(display) == 0);
	dtw_display_disconnect(display);
	CHECK(waitpid(pid, &status, 0) == pid);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		fprintf(stderr, "fake-toplevel: server failed (seat=%d status=0x%x)\n",
			advertise_seat, status);
		return 1;
	}
	return 0;
}

int main(void)
{
	if (run_case(true) != 0 || run_case(false) != 0)
		return 1;
	printf("test-wayland-toplevel: all checks passed\n");
	return 0;
}
