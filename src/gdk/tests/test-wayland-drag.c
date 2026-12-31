/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Fake-compositor test for the Wayland GDK backend interactive move/resize
 * hooks.  Verifies that pointer button press serials are captured and sent
 * as xdg_toplevel.move/resize with the bound wl_seat, that GDK edge values
 * map to xdg-shell resize edges, and that stale serials after release are
 * rejected without reaching the wire.
 */
#include "gdk-private.h"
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

#define XDG_TOPLEVEL_MOVE 5
#define XDG_TOPLEVEL_RESIZE 6
#define DTW_FIXED(v) ((int32_t)((v) * 256))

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

static int send_pointer_button(DtwConnection *conn, int fd, uint32_t pointer_id,
			       uint32_t serial, uint32_t button, uint32_t state)
{
	DtwWireBuf out;

	BEGIN(out, pointer_id, 3); /* wl_pointer.button */
	dtw_wire_put_uint32(&out, serial);
	dtw_wire_put_uint32(&out, 20);
	dtw_wire_put_uint32(&out, button);
	dtw_wire_put_uint32(&out, state);
	END(out);
	if (!send_buf(conn, fd, &out))
		return 1;
	BEGIN(out, pointer_id, 5); /* wl_pointer.frame */
	END(out);
	return send_buf(conn, fd, &out) ? 0 : 1;
}

static int server_run(int fd)
{
	char err[160];
	DtwConnection *conn = dtw_connection_new_from_fd(fd, err, sizeof(err));
	uint32_t registry_id = 0, compositor_id = 0, shm_id = 0, wm_base_id = 0;
	uint32_t seat_id = 0, pointer_id = 0, touch_id = 0;
	uint32_t surface_id = 0, xdg_surface_id = 0, toplevel_id = 0;
	bool script_sent = false;
	bool move_seen = false, resize_seen = false, touch_move_seen = false;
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
			fprintf(stderr, "fake-wayland-drag: timeout\n");
			rc = 11;
			break;
		}
		int rr = dtw_connection_read(conn);

		if (rr < 0 && !dtw_connection_has_event(conn))
			break;
		for (;;) {
			DtwEvent ev;
			DtwWireReader r;

			if (dtw_connection_poll_event(conn, &ev) != 1)
				break;
			dtw_reader_init(&r, ev.args, ev.nwords);
			if (ev.object_id == 1 && ev.opcode == 0) {
				uint32_t cb = dtw_reader_uint(&r);
				DtwWireBuf out;

				BEGIN(out, cb, 0);
				dtw_wire_put_uint32(&out, 0);
				END(out);
				if (!send_buf(conn, fd, &out)) {
					rc = 1;
					dtw_event_destroy(&ev);
					goto out;
				}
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
				};

				for (size_t i = 0; i < 4; i++) {
					DtwWireBuf out;

					BEGIN(out, registry_id, 0);
					dtw_wire_put_uint32(&out, globals[i].name);
					dtw_wire_put_string(&out, globals[i].iface);
					dtw_wire_put_uint32(&out, globals[i].version);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 1;
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == registry_id && ev.opcode == 0) {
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

					BEGIN(out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_XRGB8888);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 1;
						dtw_event_destroy(&ev);
						goto out;
					}
				} else if (strcmp(iface, "xdg_wm_base") == 0) {
					wm_base_id = new_id;
				} else if (strcmp(iface, "wl_seat") == 0) {
					seat_id = new_id;
					DtwWireBuf out;

					BEGIN(out, seat_id, 0); /* capabilities */
					dtw_wire_put_uint32(&out,
							    DTW_SEAT_CAPABILITY_POINTER |
							    DTW_SEAT_CAPABILITY_TOUCH);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 1;
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == seat_id && ev.opcode == 0) {
				pointer_id = dtw_reader_uint(&r);
			} else if (ev.object_id == seat_id && ev.opcode == 2) {
				touch_id = dtw_reader_uint(&r);
			} else if (ev.object_id == compositor_id && ev.opcode == 0) {
				surface_id = dtw_reader_uint(&r);
			} else if (ev.object_id == wm_base_id && ev.opcode == 2) {
				xdg_surface_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
			} else if (ev.object_id == xdg_surface_id && ev.opcode == 1) {
				toplevel_id = dtw_reader_uint(&r);
			} else if (ev.object_id == surface_id && ev.opcode == 6) {
				/* wl_surface.commit */
				if (!script_sent && pointer_id && toplevel_id) {
					script_sent = true;
					DtwWireBuf out;

					BEGIN(out, pointer_id, 0); /* enter */
					dtw_wire_put_uint32(&out, 0x1000);
					dtw_wire_put_uint32(&out, surface_id);
					dtw_wire_put_int32(&out, DTW_FIXED(10.0));
					dtw_wire_put_int32(&out, DTW_FIXED(10.0));
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 2;
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, pointer_id, 2); /* motion */
					dtw_wire_put_uint32(&out, 10);
					dtw_wire_put_int32(&out, DTW_FIXED(15.0));
					dtw_wire_put_int32(&out, DTW_FIXED(10.0));
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 2;
						dtw_event_destroy(&ev);
						goto out;
					}
					if (send_pointer_button(conn, fd, pointer_id, 0x1111u,
								DTW_BTN_LEFT,
								DTW_BUTTON_STATE_PRESSED) != 0) {
						rc = 2;
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, pointer_id, 2); /* motion after press */
					dtw_wire_put_uint32(&out, 11);
					dtw_wire_put_int32(&out, DTW_FIXED(60.0));
					dtw_wire_put_int32(&out, DTW_FIXED(20.0));
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 2;
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, pointer_id, 5); /* frame */
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 2;
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == toplevel_id && ev.opcode == XDG_TOPLEVEL_MOVE) {
				uint32_t seat = dtw_reader_uint(&r);
				uint32_t serial = dtw_reader_uint(&r);

				if (!dtw_reader_ok(&r) || seat != seat_id) {
					fprintf(stderr,
						"fake-wayland-drag: bad move seat=%u serial=0x%x\n",
						seat, serial);
					rc = 20;
				} else if (serial == 0x1111u && !move_seen) {
					move_seen = true;
					/* Release first button, then press again for resize. */
					if (send_pointer_button(conn, fd, pointer_id, 0x1112u,
								DTW_BTN_LEFT,
								DTW_BUTTON_STATE_RELEASED) != 0 ||
					    send_pointer_button(conn, fd, pointer_id, 0x2222u,
								DTW_BTN_LEFT,
								DTW_BUTTON_STATE_PRESSED) != 0) {
						rc = 21;
						dtw_event_destroy(&ev);
						goto out;
					}
				} else if (serial == 0x3333u && move_seen && resize_seen &&
					   !touch_move_seen) {
					DtwWireBuf out;

					touch_move_seen = true;
					/* Touchend: its serial must no longer be usable. */
					BEGIN(out, touch_id, 1); /* wl_touch.up */
					dtw_wire_put_uint32(&out, 0x3334u);
					dtw_wire_put_uint32(&out, 31);
					dtw_wire_put_int32(&out, 0);
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 25;
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, touch_id, 3); /* wl_touch.frame */
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 25;
						dtw_event_destroy(&ev);
						goto out;
					}
				} else {
					fprintf(stderr,
						"fake-wayland-drag: unexpected move serial=0x%x\n",
						serial);
					rc = 26;
				}
			} else if (ev.object_id == toplevel_id &&
				   ev.opcode == XDG_TOPLEVEL_RESIZE) {
				uint32_t seat = dtw_reader_uint(&r);
				uint32_t serial = dtw_reader_uint(&r);
				uint32_t edges = dtw_reader_uint(&r);

				if (!dtw_reader_ok(&r) || seat != seat_id || serial != 0x2222u ||
				    edges != DTW_RESIZE_EDGE_BOTTOM_RIGHT || resize_seen) {
					fprintf(stderr,
						"fake-wayland-drag: bad resize seat=%u serial=0x%x edges=%u seen=%d\n",
						seat, serial, edges, resize_seen);
					rc = 22;
				} else if (!move_seen) {
					fprintf(stderr, "fake-wayland-drag: resize before move\n");
					rc = 23;
				} else {
					DtwWireBuf out;

					resize_seen = true;
					if (send_pointer_button(conn, fd, pointer_id, 0x2223u,
								DTW_BTN_LEFT,
								DTW_BUTTON_STATE_RELEASED) != 0) {
						rc = 24;
						dtw_event_destroy(&ev);
						goto out;
					}
					/* Touch down for a touch-serial move. */
					BEGIN(out, touch_id, 0); /* wl_touch.down */
					dtw_wire_put_uint32(&out, 0x3333u);
					dtw_wire_put_uint32(&out, 30);
					dtw_wire_put_uint32(&out, surface_id);
					dtw_wire_put_int32(&out, 0);
					dtw_wire_put_int32(&out, DTW_FIXED(20.0));
					dtw_wire_put_int32(&out, DTW_FIXED(30.0));
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 25;
						dtw_event_destroy(&ev);
						goto out;
					}
					BEGIN(out, touch_id, 3); /* wl_touch.frame */
					END(out);
					if (!send_buf(conn, fd, &out)) {
						rc = 25;
						dtw_event_destroy(&ev);
						goto out;
					}
				}
			} else if (ev.object_id == shm_id && ev.opcode == 0) {
				int pfd = dtw_connection_pop_fd(conn);

				if (pfd >= 0)
					close(pfd);
			}
			dtw_event_destroy(&ev);
		}
	}
out:
	if (rc == 0) {
		if (!script_sent || !move_seen || !resize_seen || !touch_move_seen) {
			fprintf(stderr,
				"fake-wayland-drag: incomplete script=%d move=%d resize=%d touch=%d\n",
				script_sent, move_seen, resize_seen, touch_move_seen);
			rc = 30;
		}
	}
	dtw_connection_destroy(conn);
	return rc;
}

typedef struct {
	GdkSurface *surface;
	int presses;
	gboolean move_sent;
	gboolean resize_sent;
	gboolean touch_sent;
} DragState;

static gboolean on_event(GdkEvent *event, gpointer user_data)
{
	DragState *st = user_data;
	GdkEventType type = gdk_event_get_event_type(event);
	double x = 0, y = 0;

	gdk_event_get_position(event, &x, &y);
	if (type == GDK_BUTTON_PRESS) {
		st->presses++;
		if (st->presses == 2 && !st->resize_sent) {
			st->resize_sent = TRUE;
			gdk_toplevel_begin_resize(GDK_TOPLEVEL(st->surface),
						  GDK_SURFACE_EDGE_SOUTH_EAST,
						  gdk_event_get_device(event), 1, x, y,
						  gdk_event_get_time(event));
		}
	} else if (type == GDK_MOTION_NOTIFY) {
		if (st->presses == 1 && !st->move_sent) {
			st->move_sent = TRUE;
			/* GtkWindowHandle/AdwHeaderBar pass a NULL device. */
			gdk_toplevel_begin_move(GDK_TOPLEVEL(st->surface), NULL, 1, x, y,
						gdk_event_get_time(event));
		}
	} else if (type == GDK_BUTTON_RELEASE) {
		if (st->presses == 2 && st->resize_sent) {
			/* Serial from the released button must no longer be
			 * accepted (no extra move request on the wire). */
			gdk_toplevel_begin_move(GDK_TOPLEVEL(st->surface),
						gdk_event_get_device(event), 1, x, y,
						gdk_event_get_time(event));
		}
	} else if (type == GDK_TOUCH_BEGIN) {
		if (!st->touch_sent) {
			st->touch_sent = TRUE;
			gdk_toplevel_begin_move(GDK_TOPLEVEL(st->surface), NULL, 1, x, y,
						gdk_event_get_time(event));
		}
	} else if (type == GDK_TOUCH_END) {
		/* Touch-end serial must no longer be accepted. */
		gdk_toplevel_begin_move(GDK_TOPLEVEL(st->surface), NULL, 1, x, y,
					gdk_event_get_time(event));
	}
	return TRUE;
}

int main(void)
{
	int sv[2];
	pid_t pid;
	char fdstr[32];
	int status = 0;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	pid = fork();
	CHECK(pid >= 0);
	if (pid == 0) {
		close(sv[0]);
		_exit(server_run(sv[1]));
	}
	close(sv[1]);
	snprintf(fdstr, sizeof(fdstr), "%d", sv[0]);
	CHECK(setenv("WAYLAND_SOCKET", fdstr, 1) == 0);
	unsetenv("WAYLAND_DISPLAY");
	unsetenv("DTK_GDK_BACKEND");
	unsetenv("GDK_BACKEND");

	GdkDisplay *display = gdk_display_open("wayland");

	CHECK(display != NULL);
	if (!display) {
		close(sv[0]);
		return 1;
	}
	CHECK(g_strcmp0(gdk_display_get_name(display), "wayland") == 0);
	GdkSurface *surface = gdk_surface_new_toplevel(display);

	CHECK(surface != NULL);
	if (!surface) {
		gdk_display_close(display);
		g_object_unref(display);
		return 1;
	}
	DragState st = { .surface = surface };

	dtk_gdk_display_set_event_handler(display, on_event, &st);
	gdk_toplevel_present(GDK_TOPLEVEL(surface), NULL);
	gdk_display_sync(display);

	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	gboolean done = FALSE;

	for (int i = 0; i < 1000 && !(st.move_sent && st.resize_sent && st.touch_sent); i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(3000);
	}
	/* Pump a little longer so the compositor can process the requests and
	 * any stale-serial release attempt. */
	for (int i = 0; i < 100; i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(3000);
	}
	done = st.move_sent && st.resize_sent && st.touch_sent;
	g_main_loop_unref(loop);
	CHECK(done);

	gdk_surface_destroy(surface);
	g_object_unref(surface);
	gdk_display_close(display);
	g_object_unref(display);
	CHECK(waitpid(pid, &status, 0) == pid);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		fprintf(stderr, "fake-wayland-drag: server failed status=0x%x\n", status);
		return 1;
	}
	printf("test-wayland-drag: all checks passed\n");
	return 0;
}
