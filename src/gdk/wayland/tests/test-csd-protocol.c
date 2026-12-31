/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Fake-compositor protocol tests for CSD Wayland requests:
 * xdg_surface.set_window_geometry, wl_surface.set_opaque_region
 * (wl_compositor.create_region / wl_region.add / destroy),
 * zxdg_toplevel_decoration set_mode/configure callback and ARGB/XRGB wl_shm
 * buffer format selection.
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

#define MAX_TRACK 64
#define MAX_RECTS 32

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

typedef struct {
	int geometry_calls;
	int32_t geom_x, geom_y, geom_w, geom_h;
	bool geometry_bad;
	int region_creates;
	int region_destroys;
	int region_adds;
	int32_t rects[MAX_RECTS][4];
	int opaque_calls;
	uint32_t opaque_region;
	bool opaque_bad;
	int deco_get_calls;
	int deco_set_calls;
	uint32_t last_deco_mode;
	int maximize_calls;
	int unmaximize_calls;
	int fullscreen_calls;
	int unfullscreen_calls;
	int buffers_created;
	uint32_t formats[MAX_TRACK];
	int32_t buf_w[MAX_TRACK];
	int32_t buf_h[MAX_TRACK];
	bool configured;
	int bad_events;
} ServerRec;

static int find_id(const uint32_t *ids, int n, uint32_t id)
{
	for (int i = 0; i < n; i++)
		if (ids[i] == id)
			return i;
	return -1;
}

static void remove_id(uint32_t *ids, int *n, uint32_t id)
{
	int idx = find_id(ids, *n, id);

	if (idx >= 0)
		ids[idx] = ids[--(*n)];
}

static int server_run(int fd, ServerRec *rec)
{
	char err[160];
	DtwConnection *conn = dtw_connection_new_from_fd(fd, err, sizeof(err));
	uint32_t registry_id = 0, compositor_id = 0, shm_id = 0, wm_base_id = 0;
	uint32_t deco_mgr_id = 0, surface_id = 0, xdg_surface_id = 0;
	uint32_t toplevel_id = 0, decoration_id = 0;
	uint32_t region_ids[MAX_TRACK];
	uint32_t pool_ids[MAX_TRACK];
	int n_regions = 0, n_pools = 0;
	uint32_t config_serial = 0;
	int rc = 0;

	if (!conn)
		return 10;
	memset(rec, 0, sizeof(*rec));
	while (rc == 0) {
		struct pollfd pfd = { .fd = fd, .events = POLLIN };
		int pr = poll(&pfd, 1, 5000);

		if (pr < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (pr == 0) {
			fprintf(stderr, "fake-csd: timeout\n");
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
			int ridx = find_id(region_ids, n_regions, ev.object_id);
			int pidx = find_id(pool_ids, n_pools, ev.object_id);
			if (ridx >= 0) {
				if (ev.opcode == 0) {
					rec->region_destroys++;
					remove_id(region_ids, &n_regions, ev.object_id);
				} else if (ev.opcode == 1) {
					int32_t x = dtw_reader_int(&r);
					int32_t y = dtw_reader_int(&r);
					int32_t w = dtw_reader_int(&r);
					int32_t h = dtw_reader_int(&r);

					if (rec->region_adds < MAX_RECTS) {
						rec->rects[rec->region_adds][0] = x;
						rec->rects[rec->region_adds][1] = y;
						rec->rects[rec->region_adds][2] = w;
						rec->rects[rec->region_adds][3] = h;
					}
					rec->region_adds++;
				}
			} else if (pidx >= 0) {
				if (ev.opcode == 0) {
					(void)dtw_reader_uint(&r); /* buffer id */
					(void)dtw_reader_int(&r);  /* offset */
					int32_t w = dtw_reader_int(&r);
					int32_t h = dtw_reader_int(&r);
					(void)dtw_reader_int(&r); /* stride */
					uint32_t fmt = dtw_reader_uint(&r);

					if (rec->buffers_created < MAX_TRACK) {
						rec->formats[rec->buffers_created] = fmt;
						rec->buf_w[rec->buffers_created] = w;
						rec->buf_h[rec->buffers_created] = h;
					}
					rec->buffers_created++;
				}
			} else if (ev.object_id == 1 && ev.opcode == 0) {
				uint32_t cb = dtw_reader_uint(&r);
				DtwWireBuf out;

				BEGIN(out, cb, 0);
				dtw_wire_put_uint32(&out, 0);
				END(out);
				if (!send_buf(conn, fd, &out))
					rc = 12;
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
					{ 4, "zxdg_decoration_manager_v1", 1 },
				};
				for (size_t i = 0; i < sizeof(globals) / sizeof(globals[0]); i++) {
					DtwWireBuf out;

					BEGIN(out, registry_id, 0);
					dtw_wire_put_uint32(&out, globals[i].name);
					dtw_wire_put_string(&out, globals[i].iface);
					dtw_wire_put_uint32(&out, globals[i].version);
					END(out);
					if (!send_buf(conn, fd, &out))
						rc = 13;
				}
			} else if (ev.object_id == registry_id && ev.opcode == 0) {
				const char *iface;
				uint32_t new_id;
				DtwWireBuf out;

				(void)dtw_reader_uint(&r);
				iface = dtw_reader_string(&r);
				(void)dtw_reader_uint(&r);
				new_id = dtw_reader_uint(&r);
				if (!iface) {
					continue;
				} else if (strcmp(iface, "wl_compositor") == 0) {
					compositor_id = new_id;
				} else if (strcmp(iface, "wl_shm") == 0) {
					shm_id = new_id;
					BEGIN(out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_XRGB8888);
					END(out);
					if (!send_buf(conn, fd, &out))
						rc = 14;
					BEGIN(out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_ARGB8888);
					END(out);
					if (!send_buf(conn, fd, &out))
						rc = 15;
				} else if (strcmp(iface, "xdg_wm_base") == 0) {
					wm_base_id = new_id;
				} else if (strcmp(iface, "zxdg_decoration_manager_v1") == 0) {
					deco_mgr_id = new_id;
				}
			} else if (ev.object_id == compositor_id && ev.opcode == 0) {
				surface_id = dtw_reader_uint(&r);
			} else if (ev.object_id == compositor_id && ev.opcode == 1) {
				uint32_t region_id = dtw_reader_uint(&r);

				rec->region_creates++;
				if (n_regions < MAX_TRACK)
					region_ids[n_regions++] = region_id;
			} else if (ev.object_id == shm_id && ev.opcode == 0) {
				uint32_t pool_id = dtw_reader_uint(&r);
				int cfd = dtw_connection_pop_fd(conn);

				if (cfd >= 0)
					close(cfd);
				if (n_pools < MAX_TRACK)
					pool_ids[n_pools++] = pool_id;
			} else if (ev.object_id == wm_base_id && ev.opcode == 2) {
				xdg_surface_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
			} else if (ev.object_id == xdg_surface_id && ev.opcode == 1) {
				toplevel_id = dtw_reader_uint(&r);
			} else if (ev.object_id == xdg_surface_id && ev.opcode == 3) {
				rec->geometry_calls++;
				rec->geom_x = dtw_reader_int(&r);
				rec->geom_y = dtw_reader_int(&r);
				rec->geom_w = dtw_reader_int(&r);
				rec->geom_h = dtw_reader_int(&r);
				if (!dtw_reader_ok(&r) || rec->geom_w <= 0 ||
				    rec->geom_h <= 0 || rec->geom_x < 0 || rec->geom_y < 0)
					rec->geometry_bad = true;
			} else if (ev.object_id == xdg_surface_id && ev.opcode == 4) {
				/* ack_configure */
			} else if (ev.object_id == toplevel_id && ev.opcode == 9) {
				rec->maximize_calls++;
			} else if (ev.object_id == toplevel_id && ev.opcode == 10) {
				rec->unmaximize_calls++;
			} else if (ev.object_id == toplevel_id && ev.opcode == 11) {
				uint32_t output = dtw_reader_uint(&r);

				if (output != 0)
					rec->bad_events++;
				rec->fullscreen_calls++;
			} else if (ev.object_id == toplevel_id && ev.opcode == 12) {
				rec->unfullscreen_calls++;
			} else if (ev.object_id == deco_mgr_id && ev.opcode == 1) {
				decoration_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
				rec->deco_get_calls++;
			} else if (ev.object_id == decoration_id && ev.opcode == 1) {
				uint32_t mode = dtw_reader_uint(&r);
				DtwWireBuf out;

				rec->deco_set_calls++;
				rec->last_deco_mode = mode;
				BEGIN(out, decoration_id, 0); /* configure */
				dtw_wire_put_uint32(&out, mode);
				END(out);
				if (!send_buf(conn, fd, &out))
					rc = 16;
			} else if (ev.object_id == surface_id && ev.opcode == 4) {
				uint32_t region = dtw_reader_uint(&r);

				rec->opaque_calls++;
				rec->opaque_region = region;
				if (region != 0 && rec->region_adds == 0)
					rec->opaque_bad = true;
			} else if (ev.object_id == surface_id && ev.opcode == 6) {
				if (!rec->configured) {
					DtwWireBuf out;
					uint32_t st = 4; /* activated */

					rec->configured = true;
					BEGIN(out, toplevel_id, 0); /* configure */
					dtw_wire_put_int32(&out, 0);
					dtw_wire_put_int32(&out, 0);
					dtw_wire_put_array(&out, &st, 4);
					END(out);
					if (!send_buf(conn, fd, &out))
						rc = 17;
					BEGIN(out, xdg_surface_id, 0); /* configure */
					dtw_wire_put_uint32(&out, ++config_serial);
					END(out);
					if (!send_buf(conn, fd, &out))
						rc = 18;
				}
			}
			dtw_event_destroy(&ev);
		}
	}
	dtw_connection_destroy(conn);
	return rc;
}

typedef struct {
	int configures;
	int deco_events;
	uint32_t last_deco;
} ClientRec;

static void cb_configure(void *ud, DtwSurface *surface, uint32_t width, uint32_t height,
			 uint32_t states)
{
	(void)surface;
	(void)width;
	(void)height;
	(void)states;
	((ClientRec *)ud)->configures++;
}

static void cb_decoration(void *ud, DtwSurface *surface, uint32_t mode)
{
	(void)surface;
	ClientRec *cr = ud;

	cr->deco_events++;
	cr->last_deco = mode;
}

int main(void)
{
	int sv[2];
	pid_t pid;
	char errbuf[320] = "";
	char fdstr[32];
	DtwDisplay *display;
	ClientRec cr = { 0 };

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	pid = fork();
	CHECK(pid >= 0);
	if (pid == 0) {
		int status;

		close(sv[0]);
		ServerRec rec;
		status = server_run(sv[1], &rec);
		close(sv[1]);
		if (status == 0) {
			if (rec.geometry_calls != 1 || rec.geometry_bad ||
			    rec.geom_x != 25 || rec.geom_y != 25 ||
			    rec.geom_w != 150 || rec.geom_h != 100) {
				fprintf(stderr, "fake-csd: bad geometry calls=%d %d,%d %dx%d\n",
					rec.geometry_calls, rec.geom_x, rec.geom_y,
					rec.geom_w, rec.geom_h);
				status = 40;
			} else if (rec.region_creates != 1 || rec.region_adds != 3 ||
				   rec.region_destroys != 1) {
				fprintf(stderr,
					"fake-csd: region ops creates=%d adds=%d destroys=%d\n",
					rec.region_creates, rec.region_adds,
					rec.region_destroys);
				status = 41;
			} else if (rec.rects[0][0] != 40 || rec.rects[0][1] != 25 ||
				   rec.rects[0][2] != 120 || rec.rects[0][3] != 15 ||
				   rec.rects[1][0] != 25 || rec.rects[1][1] != 40 ||
				   rec.rects[1][2] != 150 || rec.rects[1][3] != 70 ||
				   rec.rects[2][0] != 40 || rec.rects[2][1] != 110 ||
				   rec.rects[2][2] != 120 || rec.rects[2][3] != 15) {
				fprintf(stderr, "fake-csd: opaque rects wrong\n");
				status = 42;
			} else if (rec.opaque_calls != 2 || rec.opaque_bad ||
				   rec.opaque_region != 0) {
				fprintf(stderr, "fake-csd: opaque calls=%d region=%u bad=%d\n",
					rec.opaque_calls, rec.opaque_region,
					rec.opaque_bad);
				status = 43;
			} else if (rec.deco_get_calls != 1 || rec.deco_set_calls < 2) {
				fprintf(stderr, "fake-csd: deco get=%d set=%d\n",
					rec.deco_get_calls, rec.deco_set_calls);
				status = 44;
			} else if (rec.bad_events != 0) {
				fprintf(stderr, "fake-csd: bad events=%d\n", rec.bad_events);
				status = 47;
			} else if (rec.maximize_calls != 1 || rec.unmaximize_calls != 1 ||
				   rec.fullscreen_calls != 1 || rec.unfullscreen_calls != 1) {
				fprintf(stderr, "fake-csd: state ops max=%d unmax=%d fs=%d unfs=%d\n",
					rec.maximize_calls, rec.unmaximize_calls,
					rec.fullscreen_calls, rec.unfullscreen_calls);
				status = 46;
			} else if (rec.buffers_created < 3 ||
				   rec.formats[0] != DTW_FORMAT_ARGB8888 ||
				   rec.formats[1] != DTW_FORMAT_XRGB8888 ||
				   rec.formats[2] != DTW_FORMAT_ARGB8888 ||
				   rec.buf_w[0] != 170 || rec.buf_h[0] != 120) {
				fprintf(stderr,
					"fake-csd: buffers=%d fmt=%u,%u,%u size=%dx%d\n",
					rec.buffers_created, rec.formats[0],
					rec.formats[1], rec.formats[2],
					rec.buf_w[0], rec.buf_h[0]);
				status = 45;
			}
		}
		_exit(status);
	}
	close(sv[1]);
	snprintf(fdstr, sizeof(fdstr), "%d", sv[0]);
	CHECK(setenv("WAYLAND_SOCKET", fdstr, 1) == 0);
	display = dtw_display_connect(NULL, errbuf, sizeof(errbuf));
	CHECK(display != NULL);
	CHECK(dtw_display_has_format(display, DTW_FORMAT_XRGB8888));
	CHECK(dtw_display_has_format(display, DTW_FORMAT_ARGB8888));
	CHECK(!dtw_display_has_format(display, 0xdeadbeefu));

	DtwCallbacks cbs;
	memset(&cbs, 0, sizeof(cbs));
	cbs.surface_configure = cb_configure;
	cbs.surface_decoration = cb_decoration;
	dtw_display_set_callbacks(display, &cbs, &cr);

	DtwSurfaceConfig cfg = {
		.title = "CSD protocol",
		.app_id = "org.dtk.CsdTest",
		.width = 200,
		.height = 150,
		.alpha = true,
		.server_decorations = false,
	};
	DtwSurface *s = dtw_surface_new(display, &cfg, errbuf, sizeof(errbuf));
	CHECK(s != NULL);
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(dtw_surface_is_configured(s));
	CHECK(cr.configures >= 1);
	CHECK(cr.deco_events >= 1 && cr.last_deco == DTW_DECORATION_CLIENT_SIDE);
	CHECK(dtw_surface_get_decoration_mode(s) == DTW_DECORATION_CLIENT_SIDE);
	CHECK(!dtw_surface_get_decorated(s));

	/* Window geometry excludes shadow margins; invalid arguments are rejected. */
	CHECK(!dtw_surface_set_window_geometry(s, -1, 0, 10, 10));
	CHECK(!dtw_surface_set_window_geometry(s, 0, 0, 0, 10));
	CHECK(dtw_surface_set_window_geometry(s, 25, 25, 150, 100));

	/* Opaque region: three rounded-corner bands create/add/attach/destroy. */
	DtwRect rects[3] = {
		{ 40, 25, 120, 15 },
		{ 25, 40, 150, 70 },
		{ 40, 110, 120, 15 },
	};
	CHECK(dtw_surface_set_opaque_region(s, rects, 3));
	CHECK(dtw_surface_set_opaque_region(s, NULL, 0));
	CHECK(!dtw_surface_set_opaque_region(s, rects, 300)); /* capped */
	CHECK(dtw_surface_set_size(s, 170, 120));
	CHECK(!dtw_surface_set_size(s, 0, 120));
	dtw_surface_set_maximized(s, true);
	dtw_surface_set_maximized(s, false);
	dtw_surface_set_fullscreen(s, true);
	dtw_surface_set_fullscreen(s, false);

	/* Decoration mode negotiation: server-side request triggers configure. */
	dtw_surface_set_decorated(s, true);
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(cr.deco_events >= 2 && cr.last_deco == DTW_DECORATION_SERVER_SIDE);
	CHECK(dtw_surface_get_decorated(s));
	CHECK(dtw_surface_get_decoration_mode(s) == DTW_DECORATION_SERVER_SIDE);

	/* ARGB -> XRGB -> ARGB buffer formats and resize apply to wl_shm buffers. */
	DtwDrawable *d = dtw_surface_begin_paint(s);
	CHECK(d != NULL && d->format == DTW_FORMAT_ARGB8888 && d->width == 170 &&
	      d->height == 120);
	if (d)
		memset(d->data, 0, d->stride * d->height);
	CHECK(dtw_surface_present(s, NULL, 0) == 0);
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(dtw_surface_set_alpha(s, false));
	d = dtw_surface_begin_paint(s);
	CHECK(d != NULL && d->format == DTW_FORMAT_XRGB8888);
	CHECK(dtw_surface_present(s, NULL, 0) == 0);
	CHECK(dtw_display_roundtrip(display) == 0);
	CHECK(dtw_surface_set_alpha(s, true));
	d = dtw_surface_begin_paint(s);
	CHECK(d != NULL && d->format == DTW_FORMAT_ARGB8888);
	CHECK(dtw_surface_present(s, NULL, 0) == 0);
	CHECK(dtw_display_roundtrip(display) == 0);

	dtw_surface_destroy(s);
	dtw_display_disconnect(display);
	int status = 0;
	CHECK(waitpid(pid, &status, 0) == pid);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		fprintf(stderr, "fake-csd exit status 0x%x\n", status);
		return 1;
	}
	printf("test-csd-protocol: all checks passed\n");
	return 0;
}
